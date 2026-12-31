#include "NpcLandSubsystem.h"
#include "VoxelAIModule.h"
#include "NpcFieldViewActor.h"
#include "Player/NpcTrade.h"
#include "NpcTownRoads.h"
#include "NpcGather.h"
#include "Components/InstancedStaticMeshComponent.h"   // ChunckManager.h le nomme sans le declarer
#include "ChunckManager.h"
#include "Collapse/VoxelCollapseSubsystem.h"
#include "NpcInside.h"
#include "Clock/WorldClockSubsystem.h"
#include "Settlement/FSettlementPlan.h"
#include "Settlement/SettlementGrowth.h"
#include "Structs/FTerrainGenerator.h"
#include "Structs/FTreeScatter.h"
#include "Sim/SimNpcSheet.h"
#include "Sim/SimEmotion.h"
#include "Sim/SimPlayers.h"
#include "Sim/SimTalk.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"
#include "Tasks/Task.h"

// =====================================================================
//  Reglages
// =====================================================================
static TAutoConsoleVariable<int32> CVarNpcVillage(TEXT("VoxelAI.VillageSite"), -1,
	TEXT("Site dont les habitants sont simules un par un (a regler avant la partie). -1 : le premier village. -2 : aucun."));
static TAutoConsoleVariable<FString> CVarNpcVillageSchool(TEXT("VoxelAI.VillageSchool"), TEXT(""),
	TEXT("Impose l'ecole du village simule, par sa cle dans Religions.json (a donner au lancement, pour un essai). Vide : celle du lieu."));
static TAutoConsoleVariable<float> CVarNpcVillageBudgetMs(TEXT("VoxelAI.VillageBudgetMs"), 0.5f,
	TEXT("Temps maximal par frame pour faire vivre le village simule, en ms."));

namespace
{
	// Noms prefixes "NpcLand" : uniques dans le build unity.
	constexpr int32 NpcLandMinHouses = 10;                   // en dessous, ce n'est pas un village
	constexpr FSimTime NpcLandStepSeconds = 10 * 60;         // une tranche de simulation : 10 minutes de jeu

	int32 NpcLandToMeters(int64 Vox, int32 VoxCm) { return (int32)FMath::FloorToInt64((double)Vox * VoxCm / 100.0); }

	ELandSoil NpcLandSoil(const FTerrainColumnGeology& G)
	{
		// Pas de sol meuble, ou un climat ou rien ne se cultive sans eau ni chaleur : la roche et le sable le disent.
		const EWorldMapRock Rock = (EWorldMapRock)G.Rock;
		if (Rock == EWorldMapRock::None) { return ELandSoil::Unknown; }   // ancien generateur, sans carte du monde
		if (G.SoilVox == 0) { return ELandSoil::Rock; }
		switch ((EWorldMapClimate)G.Zone)
		{
		case EWorldMapClimate::IceCap:     return ELandSoil::Rock;
		case EWorldMapClimate::HotDesert:
		case EWorldMapClimate::ColdDesert: return ELandSoil::Sand;
		default: break;
		}
		switch (Rock)
		{
		case EWorldMapRock::Alluvium:  return ELandSoil::Loam;
		case EWorldMapRock::Shale:
		case EWorldMapRock::Basalt:                          // sol volcanique : riche et argileux
		case EWorldMapRock::Mud:       return ELandSoil::Clay;
		case EWorldMapRock::Limestone: return ELandSoil::Chalk;
		case EWorldMapRock::Sandstone:
		case EWorldMapRock::Sand:      return ELandSoil::Sand;
		default:                       return ELandSoil::Stony;
		}
	}

	// Le terrain voxel, vu par la simulation. Copie tout ce qu'il lui faut sur le thread principal, puis ne touche plus
	// au jeu : la configuration du terrain et le plan des villes sont immuables une fois publies.
	class FNpcVoxelLand : public ISimLandSource
	{
	public:
		int32 VoxCm = 10;
		FTerrainGenerator Generator;                         // instance privee : aucun partage, donc aucun verrou
		FTreeScatterer Trees;                                // les memes bois que ceux que le jeu plante (meme graine, memes reglages)
		TSharedPtr<const FSettlementPlan, ESPMode::ThreadSafe> Plan;
		TArray<FSimWaterPoint> Water;                        // rivieres proches
		TMap<FIntPoint, ELandUse> Uses;                      // cellules prises par une maison ou une route (recherche seulement)

		// Rivieres a moins de ReachM du centre, un point tous les 20 m au plus.
		void CopyRivers(const TArray<FRiverTrace>& Rivers, const FIntPoint& CenterM, int32 ReachM)
		{
			const double VoxPerM = 100.0 / VoxCm;
			for (const FRiverTrace& R : Rivers)
			{
				for (int32 i = 0; i + 1 < R.Points.Num(); ++i)
				{
					const FTerrainZonePoint& A = R.Points[i];
					const FTerrainZonePoint& B = R.Points[i + 1];
					const FVector2D AM(A.X / VoxPerM, A.Y / VoxPerM), BM(B.X / VoxPerM, B.Y / VoxPerM);
					const FVector2D C(CenterM.X, CenterM.Y);
					const double Length = FVector2D::Distance(AM, BM);
					if (FMath::Min(FVector2D::Distance(AM, C), FVector2D::Distance(BM, C)) > ReachM + Length) { continue; }
					const double DepthVox = R.WaterDepthM.IsValidIndex(i) ? R.WaterDepthM[i] * VoxPerM : 0.0;
					const double WidthM = R.WidthM.IsValidIndex(i) ? R.WidthM[i] : 4.0;
					const int32 Steps = FMath::Max(1, FMath::CeilToInt(Length / SimLand::CellMeters));
					for (int32 s = 0; s < Steps; ++s)
					{
						const double T = (double)s / Steps;
						const FVector2D P = FMath::Lerp(AM, BM, T);
						FSimWaterPoint& W = Water.AddDefaulted_GetRef();
						W.X = FMath::RoundToInt(P.X);
						W.Y = FMath::RoundToInt(P.Y);
						W.SurfaceCm = FMath::RoundToInt((FMath::Lerp((double)A.Z, (double)B.Z, T) + DepthVox) * VoxCm);   // Z = fond du lit
						W.HalfWidthM = FMath::CeilToInt(WidthM * 0.5);
					}
				}
			}
		}

		// Ce qui est bati ou roule. A lancer sur le thread de calcul : un grand plan a des milliers de maisons.
		void MarkUses(const FIntPoint& CenterM, int32 ReachM)
		{
			const double VoxPerM = 100.0 / VoxCm;
			const FVector2D C(CenterM.X * VoxPerM, CenterM.Y * VoxPerM);
			const double Reach = ReachM * VoxPerM;
			auto Mark = [this](double X, double Y, ELandUse Use)
			{
				const FIntPoint Cell = SimLand::CellOfMeters(NpcLandToMeters((int64)FMath::FloorToDouble(X), VoxCm), NpcLandToMeters((int64)FMath::FloorToDouble(Y), VoxCm));
				ELandUse& U = Uses.FindOrAdd(Cell, ELandUse::Free);
				if (U != ELandUse::Building) { U = Use; }        // une maison l'emporte sur la route qui la borde
			};
			const double Half = SimLand::CellMeters * VoxPerM * 0.5;
			for (const FRoadPath& Road : Plan->Roads)
			{
				for (int32 i = 0; i + 1 < Road.PointsXY.Num(); ++i)
				{
					const FVector2D A(Road.PointsXY[i].X, Road.PointsXY[i].Y), B(Road.PointsXY[i + 1].X, Road.PointsXY[i + 1].Y);
					const double Length = FVector2D::Distance(A, B);
					if (FVector2D::Distance(A, C) > Reach + Length) { continue; }
					const int32 Steps = FMath::Max(1, FMath::CeilToInt(Length / Half));
					for (int32 s = 0; s <= Steps; ++s) { const FVector2D P = FMath::Lerp(A, B, (double)s / Steps); Mark(P.X, P.Y, ELandUse::Road); }
				}
			}
			for (const TSharedPtr<const FSettlementStreetGrid, ESPMode::ThreadSafe>& Grid : Plan->StreetGrids)
			{
				if (!Grid.IsValid() || Grid->WorldMin.X > C.X + Reach || Grid->WorldMax.X < C.X - Reach
					|| Grid->WorldMin.Y > C.Y + Reach || Grid->WorldMax.Y < C.Y - Reach) { continue; }
				for (int32 Y = 0; Y < Grid->G; ++Y)
				{
					for (int32 X = 0; X < Grid->G; ++X)
					{
						if (!Grid->IsWalkable(X, Y)) { continue; }
						const FIntPoint P = Grid->CellCenter(X, Y);
						Mark(P.X, P.Y, ELandUse::Road);
					}
				}
			}
			for (const FBuildingDesc& B : Plan->Buildings)
			{
				FIntPoint Min, Max;
				BuildingBoundsXY(B, Min, Max);
				if (Min.X > C.X + Reach || Max.X < C.X - Reach || Min.Y > C.Y + Reach || Max.Y < C.Y - Reach) { continue; }
				// Toutes les cellules que sa boite coupe : un champ ne mord jamais sur une maison.
				for (double Y = Min.Y; ; Y = FMath::Min(Y + Half, (double)Max.Y))
				{
					for (double X = Min.X; ; X = FMath::Min(X + Half, (double)Max.X))
					{
						Mark(X, Y, ELandUse::Building);
						if (X >= Max.X) { break; }
					}
					if (Y >= Max.Y) { break; }
				}
			}
		}

		virtual void SampleTile(const FIntPoint& Tile, TArray<FSimLandSample>& Out) const override
		{
			using namespace SimLand;
			const double VoxPerM = 100.0 / VoxCm;
			Out.SetNum(SampleSide * SampleSide);
			for (int32 Y = 0; Y < SampleSide; ++Y)
			{
				for (int32 X = 0; X < SampleSide; ++X)
				{
					const FIntPoint Cell(Tile.X * TileCells + X - 1, Tile.Y * TileCells + Y - 1);
					const float VX = (float)((Cell.X * CellMeters + CellMeters / 2) * VoxPerM);
					const float VY = (float)((Cell.Y * CellMeters + CellMeters / 2) * VoxPerM);
					FSimLandSample& S = Out[X + Y * SampleSide];
					// Arrondi au centimetre tout de suite : apres cette ligne, la simulation ne voit plus aucun flottant.
					S.AltitudeCm = FMath::RoundToInt(Generator.ComputeHeight(VX, VY) * VoxCm);
					const FTerrainColumnGeology G = Generator.ComputeColumnGeology(VX, VY);
					S.Soil = NpcLandSoil(G);
					S.SoilDepthDm = S.Soil == ELandSoil::Unknown ? 6 : (uint8)FMath::Min(G.SoilVox * VoxCm / 10, 255);
					const ELandUse* Use = Uses.Find(Cell);
					S.Use = Use ? *Use : ELandUse::Free;
					// Densite des arbres au milieu de la cellule, en unites du monde. Arrondie tout de suite, comme l'altitude.
					S.TreesPerMille = (uint16)FMath::Clamp(FMath::RoundToInt(Trees.ComputeForestDensity(VX * VoxCm, VY * VoxCm) * 1000.0f), 0, 1000);
				}
			}
		}

		virtual void GatherWater(const FIntPoint& Tile, int32 ReachM, TArray<FSimWaterPoint>& Out) const override
		{
			const int32 MinX = Tile.X * SimLand::TileMeters - ReachM, MaxX = (Tile.X + 1) * SimLand::TileMeters + ReachM;
			const int32 MinY = Tile.Y * SimLand::TileMeters - ReachM, MaxY = (Tile.Y + 1) * SimLand::TileMeters + ReachM;
			for (const FSimWaterPoint& W : Water)
			{
				if (W.X >= MinX && W.X <= MaxX && W.Y >= MinY && W.Y <= MaxY) { Out.Add(W); }
			}
		}
	};
}

// =====================================================================
//  Cycle de vie
// =====================================================================
UNpcLandSubsystem* UNpcLandSubsystem::Get(const UWorld* World)
{
	return World ? World->GetSubsystem<UNpcLandSubsystem>() : nullptr;
}

bool UNpcLandSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UNpcLandSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UNpcLandSubsystem, STATGROUP_Tickables);
}

void UNpcLandSubsystem::Deinitialize()
{
	if (AChunckManager* M = Manager.Get()) { M->OnBrushOpCommitted.Remove(BrushHandle); }
	Building.Reset();                                        // le thread garde sa propre reference : il finit sans nous
	Village.Reset();
	if (ANpcFieldViewActor* Actor = FieldActor.Get()) { Actor->Destroy(); }
	Super::Deinitialize();
}

void UNpcLandSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_Client) { return; }   // le serveur seul simule

	if (Village.IsValid())
	{
		AdvanceVillage();
	}
	else if (Building.IsValid())
	{
		if (Building->bDone) { FinishBuild(); }
	}
	else if (!bGivenUp)
	{
		// Une fois par seconde : le plan des villes et l'horloge arrivent pendant le chargement.
		const double Now = FPlatformTime::Seconds();
		if (Now >= NextSearchSeconds)
		{
			NextSearchSeconds = Now + 1.0;
			TryStartBuild();
		}
	}
}

// =====================================================================
//  Creation du village
// =====================================================================
bool UNpcLandSubsystem::TryStartBuild()
{
	const int32 Wanted = CVarNpcVillage.GetValueOnGameThread();
	if (Wanted == -2) { bGivenUp = true; return false; }

	AChunckManager* M = Manager.Get();
	if (!M)
	{
		for (TActorIterator<AChunckManager> It(GetWorld()); It; ++It) { M = *It; break; }
		Manager = M;
	}
	const UWorldClockSubsystem* Clock = UWorldClockSubsystem::Get(GetWorld());
	if (!M || !M->TerrainConfig.IsValid() || !M->SettlementPlan.IsValid() || M->SettlementPlan->Buildings.Num() == 0 || !Clock || !Clock->IsReady())
	{
		return false;                                        // pas encore pret
	}
	const TSharedPtr<const FSettlementPlan, ESPMode::ThreadSafe> Plan = M->SettlementPlan;
	const int32 VoxCm = FMath::Max(1, (int32)M->VoxelSize);

	// Le village : celui qu'on demande, sinon le premier du plan (meme ordre a chaque partie).
	const FSettlementSite* Site = Plan->Sites.FindByPredicate([Wanted](const FSettlementSite& S)
		{ return Wanted >= 0 ? S.Id == Wanted : S.Type == ESettlementType::Village; });
	TArray<FIntVector> Houses;
	FIntVector ChurchMeters = FIntVector::ZeroValue;
	bool bChurch = false;
	if (Site)
	{
		for (const FBuildingDesc& B : Plan->Buildings)
		{
			if (B.SettlementId == Site->Id && B.Type == EBuildingType::Church && !bChurch)
			{
				// Phase 7 : le cimetiere est a cote de l'eglise (la premiere du plan : meme ordre a chaque partie).
				const FIntPoint C = BuildingCenterXY(B);
				ChurchMeters = FIntVector(NpcLandToMeters(C.X, VoxCm), NpcLandToMeters(C.Y, VoxCm), NpcLandToMeters(B.BaseZ, VoxCm));
				bChurch = true;
			}
			if (B.SettlementId != Site->Id || (B.Type != EBuildingType::House && B.Type != EBuildingType::Farm)) { continue; }
			const FIntPoint C = BuildingCenterXY(B);
			Houses.Emplace(NpcLandToMeters(C.X, VoxCm), NpcLandToMeters(C.Y, VoxCm), NpcLandToMeters(B.BaseZ, VoxCm));
		}
	}
	if (Houses.Num() < NpcLandMinHouses)
	{
		UE_LOG(LogVoxelAI, Display, TEXT("VILLAGE SIMULE | aucun village utilisable (site demande %d, %d maisons) : pas de simulation individuelle"), Wanted, Houses.Num());
		bGivenUp = true;
		return false;
	}
	SiteId = Site->Id;

	FPopulationGenParams Params;
	Params.WorldSeed = (uint64)(uint32)M->MasterWorldSeed;
	Params.TownId = (uint32)Site->Id + 1;                    // la ville 0 est interdite (Id 0 = "aucun")
	Params.Culture.Value = 1;
	Params.Now = FMath::Max<FSimTime>(0, Clock->GetSimTime());

	FSimWorldConfig Config;
	Config.DailyLife.bUseUtility = true;
	Config.Talk.bRecordTalks = true;                         // les 20 000 dernieres paroles, pour VoxelAI.Rumour (borne, jamais sauvegarde)
	Config.Town.OriginMeters = FIntVector(NpcLandToMeters(Site->CenterVox.X, VoxCm), NpcLandToMeters(Site->CenterVox.Y, VoxCm), NpcLandToMeters(Site->GroundZ, VoxCm));
	Config.Town.HousePositionsMeters = Houses;
	Config.Faith.ForcedSchool = FName(*CVarNpcVillageSchool.GetValueOnGameThread());
	Config.Town.bHasCemetery = bChurch;
	Config.Town.CemeteryMeters = ChurchMeters;

	const FIntPoint CenterM(Config.Town.OriginMeters.X, Config.Town.OriginMeters.Y);
	Config.TownSeeds = MakeTownSeeds(*Plan, Site->Id, CenterM, VoxCm, FSettlementGrowthParams().PersonsPerHousehold);   // phase 10D : les autres villes et leurs routes
	const int32 LandRadiusM = Config.LandRules.MaxParcelDistanceM + SimLand::TileMeters;   // un peu plus : le centre des maisons n'est pas celui du site
	const int32 ReachM = LandRadiusM + SimLand::TileMeters + FMath::Max(Config.LandRules.FarWaterM, Config.LandRules.FloodReachM);
	TSharedRef<FNpcVoxelLand, ESPMode::ThreadSafe> Source = MakeShared<FNpcVoxelLand, ESPMode::ThreadSafe>();
	Source->VoxCm = VoxCm;
	Source->Plan = Plan;
	Source->Generator.SetConfig(M->TerrainConfig);
	{
		FTreeScatterParams Trees;                            // comme AChunckManager le fait pour planter ses arbres
		Trees.WorldSeed = M->TreeWorldSeed;
		Trees.CellSize = M->TreeCellSize;
		Trees.JitterRatio = M->TreeJitterRatio;
		Trees.MinDensity = M->TreeMinDensity;
		Trees.ForestWaveLength = M->TreeForestWeveLength;
		Trees.GlobalDensityScale = M->TreeGlobalDensityScale;
		Trees.VoxelSize = (int8)M->VoxelSize;
		Source->Trees.SetParams(Trees);
	}
	Source->CopyRivers(M->GetGeneratedRivers(), CenterM, ReachM);
	const int32 SeaLevelM = NpcLandToMeters(FMath::FloorToInt((float)M->TerrainConfig->Global.SeaLevel), VoxCm);
	const uint32 Households = (uint32)FMath::Min<int32>(Houses.Num(), NpcIdLayout::MaxHouseholds / 2);   // l'autre moitie sert aux enfants a naitre

	Building = MakeShared<FBuildResult, ESPMode::ThreadSafe>();
	UE::Tasks::Launch(UE_SOURCE_LOCATION, [Result = Building, Source, Config, Params, CenterM, LandRadiusM, SeaLevelM, Households]() mutable
	{
		const double T0 = FPlatformTime::Seconds();
		Source->MarkUses(CenterM, LandRadiusM + SimLand::TileMeters);
		Config.Land = MakeShared<FSimLandMap>();
		Config.Land->SeaLevelM = SeaLevelM;
		BuildLandAround(*Config.Land, *Source, Config.LandRules, CenterM, LandRadiusM);
		const double T1 = FPlatformTime::Seconds();
		Config.Catalog = LoadDefaultSimCatalog();
		TUniquePtr<FSimWorld> NewVillage = MakeUnique<FSimWorld>();
		CreateSimWorld(*NewVillage, Params, FSimRules(), Households, Config);
		EnableDailyLife(*NewVillage);
		Result->Village = MoveTemp(NewVillage);
		Result->LandMs = (T1 - T0) * 1000.0;
		Result->PeopleMs = (FPlatformTime::Seconds() - T1) * 1000.0;
		Result->bDone = true;                                // en DERNIER : le thread principal ne lit rien avant
	}, UE::Tasks::ETaskPriority::BackgroundNormal);
	return true;
}

void UNpcLandSubsystem::FinishBuild()
{
	Village = MoveTemp(Building->Village);
	LandMs = Building->LandMs;
	PeopleMs = Building->PeopleMs;
	Building.Reset();
	AChunckManager* M = Manager.Get();
	if (!Village.IsValid() || !M) { bGivenUp = true; Village.Reset(); return; }
	if (!Village->Catalog.IsValid())
	{
		UE_LOG(LogVoxelAI, Warning, TEXT("VILLAGE SIMULE | catalogue introuvable (Content/SimCatalog) : les habitants vivent, mais ne produisent rien"));
	}

	// Les trous deja dans le journal du monde : sauvegarde rechargee, ou creuses pendant le calcul. Rejouer deux fois le
	// meme trou ne change rien, donc aucun risque a tout relire.
	BrushHandle = M->OnBrushOpCommitted.AddUObject(this, &UNpcLandSubsystem::HandleBrushOp);
	if (UVoxelCollapseSubsystem* Collapse = UVoxelCollapseSubsystem::Get(this))
	{
		Collapse->Manager();
		CollapseHandle = Collapse->OnDecided.AddUObject(this, &UNpcLandSubsystem::HandleCollapse);
	}
	Village->Disaster.bVoxelsTell = CollapsesAreTold();
	int32 Touched = 0;
	for (const FVoxelEditEntry& Entry : M->EditJournal.Items) { Touched += ApplyOp(Entry.Op); }

	// La vue des champs : un acteur replique, qui la porte a toutes les machines.
	FActorSpawnParameters Params;
	Params.Name = MakeUniqueObjectName(GetWorld(), ANpcFieldViewActor::StaticClass(), TEXT("ChampsDuVillageSimule"));
	Params.ObjectFlags |= RF_Transient;                      // jamais sauvegarde avec le niveau : refait a chaque partie
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	FieldActor = GetWorld()->SpawnActor<ANpcFieldViewActor>(ANpcFieldViewActor::StaticClass(), FTransform::Identity, Params);
	RefreshFieldView();

	UE_LOG(LogVoxelAI, Display, TEXT("%s"), *DescribeVillage());
	if (Touched > 0) { UE_LOG(LogVoxelAI, Display, TEXT("VILLAGE SIMULE | %d trous du journal relus, %d cellules abimees"), M->EditJournal.Items.Num(), Touched); }

	TArray<TFunction<void(UNpcLandSubsystem&)>> Commands = MoveTemp(Pending);
	Pending.Reset();
	for (TFunction<void(UNpcLandSubsystem&)>& C : Commands) { C(*this); }
}

// =====================================================================
//  La vie du village
// =====================================================================
void UNpcLandSubsystem::AdvanceVillage()
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Npc_AdvanceVillage);
	const UWorldClockSubsystem* Clock = UWorldClockSubsystem::Get(GetWorld());
	if (!Clock || !Clock->IsReady()) { return; }
	const FSimTime Target = Clock->GetSimTime();
	// Phase 12B : un trou vient d'etre fait. La mort et l'etat des maisons sont a l'heure du trou, donc le temps attend la reponse.
	Village->Disaster.bVoxelsTell = CollapsesAreTold();
	if (UVoxelCollapseSubsystem* Collapse = Village->Disaster.bVoxelsTell ? UVoxelCollapseSubsystem::Get(this) : nullptr)
	{
		if (Village->YieldAsked.Num() > 0)
		{
			const UNpcInsideSubsystem* Inside = UNpcInsideSubsystem::Get(GetWorld());
			for (const FLocationId L : Village->YieldAsked) { if (const int32 B = Inside ? Inside->BuildingOf(L) : INDEX_NONE; B > 0) { Collapse->Yield(B); } }
			Village->YieldAsked.Reset();
		}
		if (!Collapse->IsDeciding()) { WaitSince = 0.0; }
		else
		{
			if (WaitSince == 0.0) { WaitSince = FPlatformTime::Seconds(); }
			if (FPlatformTime::Seconds() - WaitSince < 10.0) { return; }      // jamais plus de dix secondes : quelqu'un creuse sans cesse
		}
	}
	if (Target <= Village->Now) { return; }                  // horloge reculee a la main : le village attend qu'elle le rejoigne

	// Par tranches de 10 minutes de jeu, jusqu'au budget. Un saut de l'horloge (commande) se rattrape sur plusieurs frames.
	const double Start = FPlatformTime::Seconds();
	const double BudgetS = FMath::Max(0.05f, CVarNpcVillageBudgetMs.GetValueOnGameThread()) / 1000.0;
	// Phase 12A : des centaines de gens ont eu peur au meme instant. Ils choisissent sur dix images, a l'heure du danger.
	if (Village->PendingReactions.Num() > 0)
	{
		if (ReactionBatch == 0) { ReactionBatch = Village->PendingReactions.Num() > Village->Disaster.BatchAbove ? FMath::DivideAndRoundUp(Village->PendingReactions.Num(), FMath::Max(1, Village->Disaster.Batches)) : MAX_int32; }
		++EventCount;
		if (PumpReactions(*Village, ReactionBatch) > 0) { return; }
	}
	ReactionBatch = 0;
	do
	{
		EventCount += AdvanceSimTo(*Village, FMath::Min(Target, Village->Now + NpcLandStepSeconds));
	}
	while (Village->Now < Target && FPlatformTime::Seconds() - Start < BudgetS);
	// Des seances ont commence ou fini, ou un jour a passe (le ble pousse) : la vue des champs est relue.
	if (EventCount != FieldViewEvents || Village->Now / SimTime::Day != FieldViewDay) { RefreshFieldView(); }

	const double Ms = (FPlatformTime::Seconds() - Start) * 1000.0;
	TickTotalMs += Ms;
	TickWorstMs = FMath::Max(TickWorstMs, Ms);
	++TickCount;
}

int32 UNpcLandSubsystem::ApplyOp(const FVoxelBrushOp& Op)
{
	if (Op.MaterialId != 0) { return 0; }                    // on ajoute de la matiere : ce n'est pas un trou
	const AChunckManager* M = Manager.Get();
	const int32 VoxCm = M ? FMath::Max(1, (int32)M->VoxelSize) : 10;
	return ApplyCrater(*Village, FInt64Vector((int64)Op.CenterVoxel.X * VoxCm, (int64)Op.CenterVoxel.Y * VoxCm, (int64)Op.CenterVoxel.Z * VoxCm), Op.RadiusVoxels * VoxCm);
}

// Phase 12A. Le village est refait a chaque partie, les trous restent : sans ceci, on vivrait dans une maison sans toit.
// Appele quand on sait enfin quel batiment est a qui. Une seule fois : une maison reparee ne redevient pas une ruine.
void UNpcLandSubsystem::ReadOldDamage()
{
	const AChunckManager* M = Manager.Get();
	UNpcTradeSubsystem* Trade = UNpcTradeSubsystem::Get(GetWorld());
	if (bOldDamageRead || !Village.IsValid() || !M || !Trade) { return; }
	bOldDamageRead = true;
	TArray<TPair<FLocationId, int32>> Missing;                   // les trous sont dans l'ordre : la derniere mesure d'un lieu est la plus grande
	for (const FVoxelEditEntry& Entry : M->EditJournal.Items) { Trade->NoteHole(*this, Entry.Op, &Missing); }
	AskOldStates();                                              // phase 12B
	int32 Hurt = 0;
	for (int32 k = Missing.Num() - 1; k >= 0; --k) { Hurt += NoteOldDamage(*Village, Missing[k].Key, Missing[k].Value) ? 1 : 0; }
	if (Hurt > 0)
	{
		NoteVillageChanged();
		UE_LOG(LogVoxelAI, Display, TEXT("VILLAGE SIMULE | %d batiments deja abimes par d'anciens trous"), Hurt);
	}
}

bool UNpcLandSubsystem::CollapsesAreTold() const
{
	const UVoxelCollapseSubsystem* Collapse = UVoxelCollapseSubsystem::Get(this);
	return Collapse && Collapse->IsOn();
}

// Phase 12B. Un batiment en voxels peut abriter plusieurs lieux de la simulation : une boutique et un logement.
void UNpcLandSubsystem::PlacesOf(TConstArrayView<FCollapsePart> Parts, TArray<FSimFallen>& Out) const
{
	const UNpcInsideSubsystem* Inside = UNpcInsideSubsystem::Get(GetWorld());
	if (!Inside || !Village.IsValid()) { return; }
	TMultiMap<int32, FLocationId> Places;
	for (const FSimLocation& L : Village->Locations) { if (const int32 B = Inside->BuildingOf(L.Id); B > 0) { Places.Add(B, L.Id); } }
	for (const FCollapsePart& P : Parts)
	{
		if (P.Ticket.Part == 0) { continue; }
		TArray<FLocationId> Here;
		Places.MultiFind(P.Ticket.Part, Here);
		for (const FLocationId L : Here)
		{
			FSimFallen& F = Out.AddDefaulted_GetRef();
			F.Place = L;
			F.Missing = P.MissingPerMille;
			F.Margin = P.MarginPerMille;
			F.Roof = P.RoofPerMille;
			F.bFell = P.Fallen > 0 ? 1 : 0;
			F.Floors = (uint8)FMath::Clamp(P.Floors, 1, 4);
			F.WarnSeconds = (uint8)P.WarnSeconds;
			for (int32 k = 0; k < 4; ++k) { F.Under[k] = (int16)P.UnderPerMille[k]; F.DepthCm[k] = (int16)FMath::Min(P.DepthCm[k], 30000); }
		}
	}
	Out.StableSort([](const FSimFallen& A, const FSimFallen& B) { return A.Place.Value < B.Place.Value; });
}

void UNpcLandSubsystem::HandleCollapse(const FCollapseNews& News)
{
	if (!Village.IsValid() || !DisasterOn(*Village)) { return; }
	TArray<FSimFallen> Fallen;
	PlacesOf(News.Parts, Fallen);
	const FNpcId Author = News.bYield ? FNpcId() : LastStriker;
	if (!News.bYield) { LastStriker = FNpcId(); }
	if (Fallen.Num() == 0) { return; }
	const double Start = FPlatformTime::Seconds();
	const FAttackResult Hit = ApplyCollapse(*Village, Fallen, Author, News.bYield);
	ReactionBatch = 0;
	NoteVillageChanged();
	UE_LOG(LogVoxelAI, Display, TEXT("VILLAGE SIMULE | %s : %d lieux changes, %d ensevelis, %d tues net, %d foyers sans toit, %d personnes sorties a temps depuis le debut (%.2f ms)"),
		News.bYield ? TEXT("un batiment dangereux a cede") : TEXT("chutes apres un trou"), Hit.Buildings, Hit.Buried, Hit.Dead, Hit.Homes, Village->DisasterStats.GotOut, (FPlatformTime::Seconds() - Start) * 1000.0);
}

// Phase 12B. Les chutes d'une partie precedente sont dans les voxels, pas dans le village refait : on relit l'etat vrai des maisons.
void UNpcLandSubsystem::AskOldStates()
{
	AChunckManager* M = Manager.Get();
	UVoxelCollapseSubsystem* Collapse = UVoxelCollapseSubsystem::Get(this);
	const UNpcInsideSubsystem* Inside = UNpcInsideSubsystem::Get(GetWorld());
	if (!M || !Collapse || !Collapse->IsOn() || !Inside || !M->SettlementPlan.IsValid()) { return; }
	TSet<int32> Ours;
	for (const FSimLocation& L : Village->Locations) { if (const int32 B = Inside->BuildingOf(L.Id); B > 0) { Ours.Add(B); } }
	TArray<int32> Ids;
	for (const FBuildingDesc& B : M->SettlementPlan->Buildings)
	{
		if (!Ours.Contains(B.Id)) { continue; }
		const FIntPoint C = BuildingCenterXY(B);
		const double Half = FVector2D(B.SizeXY).Size() * 0.5 + 10.0;
		for (const FVoxelEditEntry& E : M->EditJournal.Items)
		{
			if (E.Op.MaterialId != 0 && E.Op.Type != EVoxelBrushType::Patch) { continue; }
			if (FVector2D::Distance(FVector2D(E.Op.CenterVoxel.X, E.Op.CenterVoxel.Y), FVector2D(C)) <= E.Op.RadiusVoxels + Half) { Ids.Add(B.Id); break; }
		}
	}
	Collapse->AskStates(MoveTemp(Ids), [Weak = TWeakObjectPtr<UNpcLandSubsystem>(this)](const TArray<FCollapsePart>& Parts)
	{
		UNpcLandSubsystem* Me = Weak.Get();
		if (!Me || !Me->Village.IsValid()) { return; }
		TArray<FSimFallen> States;
		Me->PlacesOf(Parts, States);
		int32 Hurt = 0;
		for (const FSimFallen& F : States) { Hurt += NoteOldDamage(*Me->Village, F.Place, F.Missing, StateFromVoxels(Me->Village->Disaster, F.Margin, F.Roof)) ? 1 : 0; }
		if (Hurt > 0) { Me->NoteVillageChanged(); }
		UE_LOG(LogVoxelAI, Display, TEXT("VILLAGE SIMULE | %d batiments relus dans les voxels, %d etats corriges"), Parts.Num(), Hurt);
	});
}

void UNpcLandSubsystem::HandleBrushOp(const FVoxelBrushOp& Op)
{
	if (!Village.IsValid()) { return; }
	const AChunckManager* Mgr = Manager.Get();
	const int32 Cm = Mgr ? FMath::Max(1, (int32)Mgr->VoxelSize) : 10;
	const bool bStrike = Op.MaterialId == 0 && DisasterOn(*Village) && Op.RadiusVoxels * Cm >= Village->Disaster.MinCraterCm;
	TArray<TPair<FLocationId, int32>> Missing;
	if (UNpcTradeSubsystem* Trade = UNpcTradeSubsystem::Get(GetWorld())) { Trade->NoteHole(*this, Op, bStrike ? &Missing : nullptr); }   // phase 10E : ce qui etait dans ce batiment
	if (bStrike) { StrikeVillage(Op, Cm, MoveTemp(Missing)); return; }   // phase 12A : une vraie destruction
	const int32 Touched = ApplyOp(Op);
	if (Touched > 0)
	{
		UE_LOG(LogVoxelAI, Verbose, TEXT("VILLAGE SIMULE | trou de %d voxels : %d cellules de terre touchees"), Op.RadiusVoxels, Touched);
	}
	// Un trou qui se creuse d'un coup, c'est un fracas : ceux qui l'entendent et sont trop pres fuient (phase 6).
	const AChunckManager* M = Manager.Get();
	const int32 VoxCm = M ? FMath::Max(1, (int32)M->VoxelSize) : 10;
	const FMindRules& Rules = Village->Mind;
	const int32 RadiusCm = Op.RadiusVoxels * VoxCm;
	if (Op.MaterialId == 0 && RadiusCm >= Rules.DangerMinRadiusCm)
	{
		const FIntPoint Center((int32)((int64)Op.CenterVoxel.X * VoxCm / 100), (int32)((int64)Op.CenterVoxel.Y * VoxCm / 100));
		const int32 RadiusM = FMath::Max(1, RadiusCm / 100);
		const int32 Fled = PerceiveDanger(*Village, Center, RadiusM, Rules.DangerHeardBaseMeters + Rules.DangerHeardPerMeter * RadiusM);
		if (Fled > 0)
		{
			UE_LOG(LogVoxelAI, Display, TEXT("VILLAGE SIMULE | trou de %d m en (%d m, %d m) : %d habitants fuient"), RadiusM, Center.X, Center.Y, Fled);
			++EventCount;                                      // la vue des champs doit le savoir : des paysans ont quitte leur sole
		}
	}
	if (Op.MaterialId == 0 && DigForBuried(Op, VoxCm)) { return; }   // phase 12A
	if (Op.MaterialId == 0) { AccuseDigger(FIntPoint((int32)((int64)Op.CenterVoxel.X * VoxCm / 100), (int32)((int64)Op.CenterVoxel.Y * VoxCm / 100))); }
}

// Phase 12A. Retirer les voxels au-dessus de quelqu'un suffit : le joueur devient un vrai sauveteur, avec ses temoins.
bool UNpcLandSubsystem::DigForBuried(const FVoxelBrushOp& Op, int32 VoxCm)
{
	if (!DisasterOn(*Village) || Village->BuriedPeople.Num() == 0) { return false; }
	const FIntPoint Hole(FMath::FloorToInt32((double)Op.CenterVoxel.X * VoxCm / 100.0), FMath::FloorToInt32((double)Op.CenterVoxel.Y * VoxCm / 100.0));
	FLocationId Where;
	int32 Best = 12 * 12 + 1;
	for (const FSimBuried& B : Village->BuriedPeople)
	{
		const FSimLocation* L = FindLocation(*Village, B.Building);
		const int32 D = L ? (FIntPoint(L->PositionMeters.X, L->PositionMeters.Y) - Hole).SizeSquared() : Best;
		if (D < Best) { Best = D; Where = B.Building; }
	}
	if (!Where.IsValid()) { return false; }
	FNpcId By;
	double Near = 1500.0;                                       // le joueur le plus proche du trou, a quinze metres au plus
	const FVector At = FVector(Op.CenterVoxel) * (double)VoxCm;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
		const double D = Pawn ? FVector::Dist(Pawn->GetActorLocation(), At) : Near;
		if (D < Near) { Near = D; By = NpcOfPlayer(*PC); }
	}
	// On creuse une surface : la moitie de la boule est pleine.
	const double R = Op.RadiusVoxels * VoxCm / 10.0;            // decimetres : des litres
	const int32 Litres = (int32)FMath::Min(20000.0, 2.0 / 3.0 * UE_DOUBLE_PI * R * R * R);
	const int32 Freed = ClearRubble(*Village, Where, Litres, By);
	NoteVillageChanged();
	if (Freed > 0) { UE_LOG(LogVoxelAI, Display, TEXT("VILLAGE SIMULE | %d personnes sorties vivantes des gravats par le joueur %u"), Freed, By.Value); }
	return true;
}

// Phase 12A. Un petit trou (moins d'un metre et demi) reste un petit trou : voir plus haut.
void UNpcLandSubsystem::StrikeVillage(const FVoxelBrushOp& Op, int32 VoxCm, TArray<TPair<FLocationId, int32>>&& Missing)
{
	FSimAttack A = Striking ? *Striking : FSimAttack();
	A.TimeSeconds = Village->Now;
	A.CenterCm = FInt64Vector((int64)Op.CenterVoxel.X * VoxCm, (int64)Op.CenterVoxel.Y * VoxCm, (int64)Op.CenterVoxel.Z * VoxCm);
	A.RadiusCm = Op.RadiusVoxels * VoxCm;
	A.Missing = MoveTemp(Missing);
	A.Flags |= AttackFlag::Measured | (CollapsesAreTold() ? AttackFlag::Collapses : 0);
	//                            // NoteHole a lu la forme exacte des batiments
	if (const UNpcGatherSubsystem* Gather = UNpcGatherSubsystem::Get(GetWorld())) { Gather->WhereTheyStand(A.Gathered); }   // la ou on les voit, pas ailleurs
	const FIntPoint Center(FMath::FloorToInt32(A.CenterCm.X / 100.0), FMath::FloorToInt32(A.CenterCm.Y / 100.0));
	TArray<FSimSeenPlayer> Players;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
		if (!Pawn) { continue; }
		const FVector P = Pawn->GetActorLocation() / 100.0;
		const FNpcId Id = NpcOfPlayer(*PC);
		if (Id.IsValid()) { Players.Add({ Id, FIntPoint(FMath::FloorToInt(P.X), FMath::FloorToInt(P.Y)) }); }
	}
	if (!Striking)
	{
		// Creuse a la main ou au poing : le plus proche du trou, s'il en est assez pres. Sinon, un mystere.
		int64 Best = FMath::Square<int64>(Village->Talk.HolePlayerMeters + A.RadiusCm / 100);
		for (const FSimSeenPlayer& P : Players)
		{
			const FIntPoint D = P.Meters - Center;
			const int64 Sq = (int64)D.X * D.X + (int64)D.Y * D.Y;
			if (Sq < Best) { Best = Sq; A.Author = P.Npc; }
		}
	}
	TArray<FSimSeenPlayer> Before = Village->PlayersNear;
	Village->PlayersNear = Players;                              // ou etait chacun a cette seconde : les temoins en ont besoin
	const double Start = FPlatformTime::Seconds();
	const FAttackResult Hit = ApplyAttack(*Village, A);
	Village->PlayersNear = MoveTemp(Before);
	if (A.Author.IsValid() && Hit.Dead == 0 && Hit.Homes == 0) { LastStriker = A.Author; }   // phase 12B : la chute dira s'il y a crime
	ReactionBatch = 0;
	NoteVillageChanged();
	UE_LOG(LogVoxelAI, Display, TEXT("VILLAGE SIMULE | destruction de %.1f m en (%d m, %d m) : %d morts, %d blesses, %d ensevelis, %d batiments touches, %d foyers sans toit, %d personnes choisissent quoi faire (%.2f ms)"),
		A.RadiusCm / 100.0, Center.X, Center.Y, Hit.Dead, Hit.Grave + Hit.Strong + Hit.Light, Hit.Buried, Hit.Buildings, Hit.Homes, Hit.Reacting, (FPlatformTime::Seconds() - Start) * 1000.0);
}

bool UNpcLandSubsystem::Attack(const FVector& CenterCm, float RadiusM, int32 Energy, FNpcId Author, EAttackKind Kind, bool bMasked)
{
	AChunckManager* M = Manager.Get();
	if (!M || !M->HasAuthority() || RadiusM <= 0.f) { return false; }
	FSimAttack A;
	A.Energy = FMath::Max(0, Energy);
	A.Author = Author;
	A.Kind = (uint8)Kind;
	A.Flags = bMasked ? AttackFlag::Masked : 0;
	Striking = &A;
	M->CarveSphereAt(CenterCm, RadiusM);                          // previent HandleBrushOp avant de rendre la main
	Striking = nullptr;
	return true;
}

// Phase 8C. L'evenement du terrain ne dit pas QUI a creuse : chaque habitant accuse le joueur qu'il voit le plus pres du
// trou. Il peut se tromper. Creuser longtemps au meme endroit ne pose la question qu'une fois par minute de jeu.
FNpcId UNpcLandSubsystem::NpcOfPlayer(const APlayerController& PC)
{
	const APlayerState* PS = PC.PlayerState.Get();
	if (!PS || !Village.IsValid()) { return FNpcId(); }
	// Le meme joueur garde le meme dossier : un UUID tire de son identifiant, qui n'est ecrit nulle part.
	const FUniqueNetIdRepl& Net = PS->GetUniqueId();
	const FString Key = Net.IsValid() ? Net->ToString() : FString::Printf(TEXT("local-%d"), PS->GetPlayerId());
	return RegisterPlayerCharacter(*Village, FGuid::NewDeterministicGuid(Key), ENpcSex::Male);
}

void UNpcLandSubsystem::AccuseDigger(FIntPoint HoleMeters)
{
	const int64 Minute = Village->Now / 60;
	const FIntPoint Away = HoleMeters - LastHoleMeters;
	if (!TalkOn(*Village) || (Minute == LastHoleMinute && FMath::Max(FMath::Abs(Away.X), FMath::Abs(Away.Y)) < 20)) { return; }
	LastHoleMinute = Minute;
	LastHoleMeters = HoleMeters;
	TArray<FSimSeenPlayer> Players;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
		if (!Pawn) { continue; }
		const FVector P = Pawn->GetActorLocation() / 100.0;
		const FIntPoint Meters(FMath::FloorToInt(P.X), FMath::FloorToInt(P.Y));
		const FIntPoint D = Meters - HoleMeters;
		if (FMath::Max(FMath::Abs(D.X), FMath::Abs(D.Y)) > Village->Talk.HolePlayerMeters) { continue; }
		const FNpcId Id = NpcOfPlayer(*PC);
		if (Id.IsValid()) { Players.Add({ Id, Meters }); }
	}
	// Phase 10C : un tresor oublie est a celui qui creuse. Le serveur seul sait ou il est.
	const FSimSeenPlayer* Digger = nullptr;
	for (const FSimSeenPlayer& P : Players) { if (!Digger || (P.Meters - HoleMeters).SizeSquared() < (Digger->Meters - HoleMeters).SizeSquared()) { Digger = &P; } }
	if (const int64 Found = Digger ? DigUpHoards(*Village, Digger->Npc, HoleMeters, 2) : 0; Found > 0)
	{
		UE_LOG(LogVoxelAI, Display, TEXT("VILLAGE SIMULE | tresor deterre par %u : %lld deniers"), Digger->Npc.Value, (long long)Found);
	}
	const int32 Accusers = Players.Num() > 0 ? TalkOnHole(*Village, HoleMeters, Players) : 0;
	if (Accusers > 0) { UE_LOG(LogVoxelAI, Display, TEXT("VILLAGE SIMULE | trou en (%d m, %d m) : %d habitants ont vu un joueur"), HoleMeters.X, HoleMeters.Y, Accusers); }
}

// =====================================================================
//  Debug
// =====================================================================
void UNpcLandSubsystem::RunWhenReady(TFunction<void(UNpcLandSubsystem&)> Command)
{
	if (IsReady()) { Command(*this); return; }
	UE_LOG(LogVoxelAI, Display, TEXT("VILLAGE SIMULE | %s"), bGivenUp ? TEXT("aucun village simule dans cette partie")
		: TEXT("pas encore pret : la commande s'executera des qu'il le sera"));
	if (!bGivenUp) { Pending.Add(MoveTemp(Command)); }
}

bool UNpcLandSubsystem::GetPlayerMeters(FIntPoint& OutMeters) const
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APawn* Pawn = It->Get() ? It->Get()->GetPawn() : nullptr;
		if (!Pawn) { continue; }
		const FVector P = Pawn->GetActorLocation() / 100.0;
		OutMeters = FIntPoint(FMath::FloorToInt(P.X), FMath::FloorToInt(P.Y));
		return true;
	}
	return false;
}

void UNpcLandSubsystem::RefreshFieldView()
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Npc_RefreshFieldView);
	if (!Village.IsValid()) { return; }
	const double T0 = FPlatformTime::Seconds();
	FieldViewEvents = EventCount;
	FieldViewDay = Village->Now / SimTime::Day;
	const bool bChanged = UpdateFieldView(*Village, FieldView);
	if (bChanged)
	{
		if (ANpcFieldViewActor* Actor = FieldActor.Get()) { Actor->SetView(SiteId, FieldView); }
	}
	const double Ms = (FPlatformTime::Seconds() - T0) * 1000.0;
	++FieldViewReads;
	FieldViewMsTotal += Ms;
	FieldViewMsWorst = FMath::Max(FieldViewMsWorst, Ms);
}

FString UNpcLandSubsystem::DescribeVillage() const
{
	if (!Village.IsValid()) { return TEXT("VILLAGE SIMULE | pas pret"); }
	int32 Alive = 0;
	for (const FNpcRecord& R : Village->Population) { Alive += IsSimulatedNpc(R) ? 1 : 0; }
	const FIntVector& O = Village->Town.OriginMeters;
	const UWorldClockSubsystem* Clock = UWorldClockSubsystem::Get(GetWorld());
	const double LateMinutes = Clock && Clock->IsReady() ? FMath::Max<FSimTime>(0, Clock->GetSimTime() - Village->Now) / 60.0 : 0.0;
	return FString::Printf(TEXT("VILLAGE SIMULE | site %d en (%d m, %d m) : %d habitants, %d maisons | %s | retard %.0f min de jeu\n%s\n%s\n%s\n")
		TEXT("calcul (hors thread principal) : terre %.0f ms, habitants %.0f ms | par frame : %.3f ms en moyenne, %.2f ms au pire, %lld evenements"),
		SiteId, O.X, O.Y, Alive, Village->Town.HousePositionsMeters.Num(), *SimCalendar::FormatDate(Village->Now), LateMinutes, *DescribeLand(*Village),
		*(DescribeEconomy(*Village) + TEXT("\n") + DescribeLandChoices(*Village) + TEXT("\n") + DescribeBeliefs(*Village)), *DescribeFarmYears(*Village, 5),
		LandMs, PeopleMs, TickCount > 0 ? TickTotalMs / TickCount : 0.0, TickWorstMs, EventCount)
		+ FString::Printf(TEXT("\nvue des champs : version %u, %d parcelles, %d seances au champ | relue %d fois, %.3f ms en moyenne, %.2f ms au pire"),
			FieldView.Version, FieldView.Parcels.Num(), FieldView.Workers.Num(), FieldViewReads,
			FieldViewReads > 0 ? FieldViewMsTotal / FieldViewReads : 0.0, FieldViewMsWorst);
}

namespace
{
	void NpcLandRun(UWorld* World, TFunction<void(UNpcLandSubsystem&)> Command)
	{
		UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(World);
		if (!Land || World->GetNetMode() == NM_Client)
		{
			UE_LOG(LogVoxelAI, Display, TEXT("VILLAGE SIMULE | commande du serveur seulement"));
			return;
		}
		Land->RunWhenReady(MoveTemp(Command));
	}

	void NpcLandSheetCommand(const TArray<FString>& Args, UWorld* World)
	{
		NpcLandRun(World, [Args](UNpcLandSubsystem& Land)
		{
			FSimWorld& Village = *Land.GetVillage();
			FNpcId Id;
			if (Args.Num() > 0) { Id.Value = (uint32)FCString::Strtoui64(*Args[0], nullptr, 10); }
			else { Id = FindSheetSubject(Village); }
			UE_LOG(LogVoxelAI, Display, TEXT("%s"), *BuildNpcSheet(Village, Id));
		});
	}

	void NpcLandCellCommand(const TArray<FString>& Args, UWorld* World)
	{
		NpcLandRun(World, [Args](UNpcLandSubsystem& Land)
		{
			const FSimWorld& Village = *Land.GetVillage();
			FIntPoint Meters;
			if (Args.Num() >= 2) { Meters = FIntPoint(FCString::Atoi(*Args[0]), FCString::Atoi(*Args[1])); }
			else if (!Land.GetPlayerMeters(Meters)) { UE_LOG(LogVoxelAI, Display, TEXT("VoxelAI.Land : pas de joueur, donne x et y en metres")); return; }
			UE_LOG(LogVoxelAI, Display, TEXT("%s"), *FormatLandCell(Village.LandRules, *Village.Land, SimLand::CellOfMeters(Meters.X, Meters.Y)));
		});
	}

	void NpcLandFieldsCommand(const TArray<FString>& Args, UWorld* World)
	{
		NpcLandRun(World, [Args](UNpcLandSubsystem& Land)
		{
			UE_LOG(LogVoxelAI, Display, TEXT("Parcelles, de la meilleure a la pire :\n%s"),
				*DescribeParcels(*Land.GetVillage(), Args.Num() > 0 ? FMath::Max(1, FCString::Atoi(*Args[0])) : 30));
		});
	}

	// Faire peur au village sans rien detruire : pour verifier que chacun fuit, puis reprend son travail.
	void NpcLandDangerCommand(const TArray<FString>& Args, UWorld* World)
	{
		NpcLandRun(World, [Args](UNpcLandSubsystem& Land)
		{
			FSimWorld& Village = *Land.GetVillage();
			FIntPoint Meters;
			int32 Radius = 10;
			if (Args.Num() >= 2) { Meters = FIntPoint(FCString::Atoi(*Args[0]), FCString::Atoi(*Args[1])); Radius = Args.Num() >= 3 ? FCString::Atoi(*Args[2]) : Radius; }
			else if (!Land.GetPlayerMeters(Meters)) { UE_LOG(LogVoxelAI, Display, TEXT("VoxelAI.Danger : pas de joueur, donne x et y en metres")); return; }
			else if (Args.Num() == 1) { Radius = FCString::Atoi(*Args[0]); }
			Radius = FMath::Max(1, Radius);
			const int32 Fled = PerceiveDanger(Village, Meters, Radius, Village.Mind.DangerHeardBaseMeters + Village.Mind.DangerHeardPerMeter * Radius);
			if (Fled > 0) { Land.NoteVillageChanged(); }       // les fuyards quittent les champs dessines
			UE_LOG(LogVoxelAI, Display, TEXT("VILLAGE SIMULE | danger de %d m en (%d m, %d m) : %d habitants fuient"), Radius, Meters.X, Meters.Y, Fled);
		});
	}

	// Phase 7 : faire ressentir une emotion a la main. Usage : VoxelAI.Feel id emotion [force].
	void NpcLandFeelCommand(const TArray<FString>& Args, UWorld* World)
	{
		NpcLandRun(World, [Args](UNpcLandSubsystem& Land)
		{
			FSimWorld& Village = *Land.GetVillage();
			if (Args.Num() < 2) { UE_LOG(LogVoxelAI, Display, TEXT("Usage : VoxelAI.Feel id emotion [force 0..1000]. Emotions : Joy Pride Gratitude Affection Relief Hope Grief Fear Anger Shame Guilt Loneliness")); return; }
			FNpcId Id;
			Id.Value = (uint32)FCString::Strtoui64(*Args[0], nullptr, 10);
			const EEmotion Emotion = ParseEmotion(Args[1]);
			const int32 Force = Args.Num() >= 3 ? FCString::Atoi(*Args[2]) : 700;
			if (!Village.FindNpc(Id) || Emotion == EEmotion::Count) { UE_LOG(LogVoxelAI, Display, TEXT("VoxelAI.Feel : habitant ou emotion inconnu")); return; }
			AddFeeling(Village, Id, Emotion, Force, EFeelingCause::Command, 0);
			UE_LOG(LogVoxelAI, Display, TEXT("%s"), *FormatEmotionSheet(Village, Id));
		});
	}

	// Phase 7 : forcer une rupture. Usage : VoxelAI.Breakdown id [Quarrel|Binge|RunAway|Collapse].
	void NpcLandBreakdownCommand(const TArray<FString>& Args, UWorld* World)
	{
		NpcLandRun(World, [Args](UNpcLandSubsystem& Land)
		{
			FSimWorld& Village = *Land.GetVillage();
			if (Args.Num() < 1) { UE_LOG(LogVoxelAI, Display, TEXT("Usage : VoxelAI.Breakdown id [Quarrel|Binge|RunAway|Collapse]")); return; }
			FNpcId Id;
			Id.Value = (uint32)FCString::Strtoui64(*Args[0], nullptr, 10);
			const EBreakdownKind Kind = Args.Num() >= 2 ? ParseBreakdown(Args[1]) : EBreakdownKind::None;
			const bool bStarted = StartBreakdown(Village, Id, Kind);
			if (bStarted) { Land.NoteVillageChanged(); }
			UE_LOG(LogVoxelAI, Display, TEXT("VoxelAI.Breakdown : %s\n%s"), bStarted ? TEXT("rupture commencee") : TEXT("impossible maintenant (forme impossible, ou habitant inconnu)"),
				*FormatEmotionSheet(Village, Id));
		});
	}

	// Phase 8 : les liens et la famille d'un habitant, ou le resume du village sans identifiant.
	void NpcLandBondsCommand(const TArray<FString>& Args, UWorld* World)
	{
		NpcLandRun(World, [Args](UNpcLandSubsystem& Land)
		{
			const FSimWorld& Village = *Land.GetVillage();
			if (Args.Num() == 0) { UE_LOG(LogVoxelAI, Display, TEXT("%s"), *DescribeBonds(Village)); return; }
			const FNpcId Id((uint32)FCString::Strtoui64(*Args[0], nullptr, 10));
			UE_LOG(LogVoxelAI, Display, TEXT("%s"), *FormatBondSheet(Village, Id));
		});
	}

	void NpcLandFamilyCommand(const TArray<FString>& Args, UWorld* World)
	{
		NpcLandRun(World, [Args](UNpcLandSubsystem& Land)
		{
			const FSimWorld& Village = *Land.GetVillage();
			if (Args.Num() == 0) { UE_LOG(LogVoxelAI, Display, TEXT("%s"), *DescribeCouples(Village)); return; }
			const FNpcId Id((uint32)FCString::Strtoui64(*Args[0], nullptr, 10));
			UE_LOG(LogVoxelAI, Display, TEXT("%s"), *FormatCoupleSheet(Village, Id));
		});
	}

	void NpcLandRumourCommand(const TArray<FString>& Args, UWorld* World)
	{
		NpcLandRun(World, [Args](UNpcLandSubsystem& Land)
		{
			const FSimWorld& Village = *Land.GetVillage();
			if (Args.Num() < 2) { UE_LOG(LogVoxelAI, Display, TEXT("%s\n%s"), *DescribeTalk(Village), *ListRumours(Village, 20)); return; }
			const EFactType Type = (EFactType)FMath::Clamp(FCString::Atoi(*Args[0]), 0, (int32)EFactType::Count - 1);
			const FNpcId Subject((uint32)FCString::Strtoui64(*Args[1], nullptr, 10));
			UE_LOG(LogVoxelAI, Display, TEXT("%s"), *FormatRumour(Village, Type, Subject, Args.Num() > 2 ? (uint32)FCString::Strtoui64(*Args[2], nullptr, 10) : 0));
		});
	}

	void NpcLandTellCommand(const TArray<FString>& Args, UWorld* World)
	{
		NpcLandRun(World, [Args](UNpcLandSubsystem& Land)
		{
			FSimWorld& Village = *Land.GetVillage();
			if (Args.Num() < 2) { UE_LOG(LogVoxelAI, Display, TEXT("Usage : VoxelAI.Tell <id> <id>")); return; }
			const FNpcId A((uint32)FCString::Strtoui64(*Args[0], nullptr, 10)), B((uint32)FCString::Strtoui64(*Args[1], nullptr, 10));
			const int32 Said = Converse(Village, A, B, Village.Talk.MaxItems);
			UE_LOG(LogVoxelAI, Display, TEXT("%u et %u : %d nouvelles echangees\n%u\n%s\n%u\n%s"), A.Value, B.Value, Said, A.Value, *FormatTalkSheet(Village, A), B.Value, *FormatTalkSheet(Village, B));
			Land.NoteVillageChanged();
		});
	}

	void NpcLandInfectCommand(const TArray<FString>& Args, UWorld* World)
	{
		NpcLandRun(World, [Args](UNpcLandSubsystem& Land)
		{
			FSimWorld& Village = *Land.GetVillage();
			if (Args.Num() < 2)
			{
				FString Names;
				for (int32 i = 0; i < Village.Health.Diseases.Num(); ++i) { Names += FString::Printf(TEXT(" %d=%s"), i, Village.Health.Diseases[i].Name); }
				UE_LOG(LogVoxelAI, Display, TEXT("Usage : VoxelAI.Infect <id> <maladie> ;%s\n%s"), *Names, *DescribeHealth(Village));
				return;
			}
			const FNpcId Id((uint32)FCString::Strtoui64(*Args[0], nullptr, 10));
			const int32 Disease = FCString::Atoi(*Args[1]);
			const FNpcRecord* R = Village.FindNpc(Id);
			const bool bCaught = R && IsSimulatedNpc(*R) && Village.Health.Diseases.IsValidIndex(Disease) && CatchDisease(Village, Id, Disease);
			UE_LOG(LogVoxelAI, Display, TEXT("%u : %s"), Id.Value, bCaught ? *FormatHealthSheet(Village, Id) : TEXT("rien (inconnu, immunise, ou deja plus gravement malade)"));
			Land.NoteVillageChanged();
		});
	}

	void NpcLandMoodsCommand(const TArray<FString>& Args, UWorld* World)
	{
		NpcLandRun(World, [](UNpcLandSubsystem& Land) { UE_LOG(LogVoxelAI, Display, TEXT("%s"), *DescribeMoods(*Land.GetVillage())); });
	}

	void NpcLandVillageCommand(const TArray<FString>& Args, UWorld* World)
	{
		NpcLandRun(World, [](UNpcLandSubsystem& Land) { UE_LOG(LogVoxelAI, Display, TEXT("%s"), *Land.DescribeVillage()); });
	}

	FAutoConsoleCommandWithWorldAndArgs GNpcSheetCommand(TEXT("VoxelAI.NpcSheet"),
		TEXT("Fiche d'un habitant du village simule (serveur). Usage : VoxelAI.NpcSheet [id]. Sans id : un paysan."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcLandSheetCommand));
	FAutoConsoleCommandWithWorldAndArgs GNpcLandCommand(TEXT("VoxelAI.Land"),
		TEXT("La terre sous le joueur : pente, sol, eau, soleil, crue, fertilite (serveur). Usage : VoxelAI.Land [x y] en metres."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcLandCellCommand));
	FAutoConsoleCommandWithWorldAndArgs GNpcFieldsCommand(TEXT("VoxelAI.Fields"),
		TEXT("Les parcelles du village simule, de la meilleure a la pire (serveur). Usage : VoxelAI.Fields [nombre]."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcLandFieldsCommand));
	FAutoConsoleCommandWithWorldAndArgs GNpcDangerCommand(TEXT("VoxelAI.Danger"),
		TEXT("Un danger dans le village simule, sans rien detruire : ceux qui l'entendent et sont pres fuient (serveur). Usage : VoxelAI.Danger [rayon_m] ou VoxelAI.Danger x y [rayon_m]."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcLandDangerCommand));
	FAutoConsoleCommandWithWorldAndArgs GNpcFeelCommand(TEXT("VoxelAI.Feel"),
		TEXT("Phase 7 : un habitant ressent une emotion (serveur). Usage : VoxelAI.Feel id emotion [force 0..1000]."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcLandFeelCommand));
	FAutoConsoleCommandWithWorldAndArgs GNpcBreakdownCommand(TEXT("VoxelAI.Breakdown"),
		TEXT("Phase 7 : force une rupture (serveur). Usage : VoxelAI.Breakdown id [Quarrel|Binge|RunAway|Collapse] ; sans forme : celle de son caractere."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcLandBreakdownCommand));
	FAutoConsoleCommandWithWorldAndArgs GNpcMoodsCommand(TEXT("VoxelAI.Moods"),
		TEXT("Phase 7 : les humeurs du village simule, ruptures, phobies, memoire (serveur)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcLandMoodsCommand));
	FAutoConsoleCommandWithWorldAndArgs GNpcBondsCommand(TEXT("VoxelAI.Bonds"),
		TEXT("Phase 8 : liens et amis d'un habitant (serveur). Usage : VoxelAI.Bonds [id] ; sans id : tout le village."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcLandBondsCommand));
	FAutoConsoleCommandWithWorldAndArgs GNpcFamilyCommand(TEXT("VoxelAI.Family"),
		TEXT("Phase 8 : couple, frequentation, refus et services d'un habitant (serveur). Usage : VoxelAI.Family [id] ; sans id : tout le village."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcLandFamilyCommand));
	FAutoConsoleCommandWithWorldAndArgs GNpcRumourCommand(TEXT("VoxelAI.Rumour"),
		TEXT("Phase 8 : ce qui se raconte (serveur). Usage : VoxelAI.Rumour [type sujet objet] ; sans argument : les nouvelles les plus connues."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcLandRumourCommand));
	FAutoConsoleCommandWithWorldAndArgs GNpcTellCommand(TEXT("VoxelAI.Tell"),
		TEXT("Phase 8 : fait parler deux habitants tout de suite et montre leurs carnets (serveur). Usage : VoxelAI.Tell <id> <id>"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcLandTellCommand));
	FAutoConsoleCommandWithWorldAndArgs GNpcInfectCommand(TEXT("VoxelAI.Infect"),
		TEXT("Phase 8 : rend un habitant malade (serveur). Usage : VoxelAI.Infect <id> <maladie> ; sans argument : la liste des maladies."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcLandInfectCommand));
	FAutoConsoleCommandWithWorldAndArgs GNpcVillageCommand(TEXT("VoxelAI.Village"),
		TEXT("Resume du village simule : habitants, terres, temps de calcul (serveur)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcLandVillageCommand));
}
