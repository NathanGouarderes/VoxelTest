#include "TownLife/TownCrowd.h"

#include "TownLife/TownSchedule.h"
#include "TownLife/TownFields.h"
#include "TownLife/TownCharacterSet.h"
#include "TownLife/TownResidentActor.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "VoxelTownLifeModule.h"
#include "ChunckManager.h"
#include "Settlement/FSettlementPlan.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/CollisionProfile.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Algo/BinarySearch.h"
#include "Algo/Reverse.h"
#include "HAL/IConsoleManager.h"

using namespace SettlementHash;

static TAutoConsoleVariable<int32> CVarTownLifeMaxShown(
	TEXT("TownLife.MaxShown"), 300,
	TEXT("Vie des villes : silhouettes affichees au plus (les plus proches des joueurs de cette machine)."));
static TAutoConsoleVariable<float> CVarTownLifeRadius(
	TEXT("TownLife.Radius"), 150.f,
	TEXT("Vie des villes : rayon d'affichage des silhouettes autour de chaque joueur (metres)."));
static TAutoConsoleVariable<int32> CVarTownLifeMaxAnimated(
	TEXT("TownLife.MaxAnimated"), 40,
	TEXT("Vie des villes : habitants montres en personnages animes au plus (les plus proches). 0 = silhouettes seules."));
static TAutoConsoleVariable<float> CVarTownLifeAnimRadius(
	TEXT("TownLife.AnimRadius"), 60.f,
	TEXT("Vie des villes : distance sous laquelle un habitant devient un personnage anime (metres)."));
static TAutoConsoleVariable<int32> CVarTownLifeTradeClothes(
	TEXT("TownLife.TradeClothes"), 1,
	TEXT("Vie des villes : 1 = vetements des personnages animes a la couleur du metier, 0 = materiaux d'origine."));
static TAutoConsoleVariable<float> CVarTownLifeRouteBudgetMs(
	TEXT("TownLife.RouteBudgetMs"), 1.0f,
	TEXT("Vie des villes : temps maximal par image pour calculer des itineraires (ms). Au moins un par image."));

namespace
{
	constexpr int32 NumTrades = (int32)ETownTrade::Count;
	constexpr double CandidateMarginM = 100.0;   // lieux un peu plus loin que le rayon : ceux qui en viennent
	constexpr double RefreshRealSeconds = 0.5;   // candidats et actifs : deux fois par seconde
	constexpr double RouteSampleM = 3.0;         // un point d'itineraire tous les 3 m (le sol suit le terrain)
	constexpr int32 MaxRoutesCached = 4096;
	constexpr int32 MaxGroundCached = 60000;     // noeuds de sol (grille de 1 m)
	constexpr int32 MaxSpotsCached = 8000;
	constexpr double SpotBudgetS = 0.002;        // preparer des places : 2 ms par image (arrivee dans une ville pleine)
	constexpr float TooFarMarginCm = 400.f;      // personne ne fait 4 m en une demi-seconde (entre deux releves)
	constexpr int32 MaxTripsKept = 20000;
	constexpr float LaneMinCm = 10.f;          // ecart des marcheurs par rapport au milieu de la rue
	constexpr float LaneMaxCm = 90.f;
	constexpr float LaneRampCm = 200.f;
	constexpr float LaneChordCm = 300.f;
	constexpr float AnimKeepFactor = 1.15f;   // un personnage le reste jusqu'a 15 % au-dela du rayon (pas de clignotement)
	const TCHAR* CharacterSetPath = TEXT("/Game/TownLife/DA_TownCharacters.DA_TownCharacters");

	FLinearColor TradeColor(ETownTrade Trade)
	{
		switch (Trade)
		{
		case ETownTrade::Child:     return FLinearColor(0.85f, 0.75f, 0.25f);   // jaune
		case ETownTrade::Peasant:   return FLinearColor(0.40f, 0.26f, 0.12f);   // brun
		case ETownTrade::Artisan:   return FLinearColor(0.15f, 0.30f, 0.70f);   // bleu
		case ETownTrade::Merchant:  return FLinearColor(0.15f, 0.55f, 0.20f);   // vert
		case ETownTrade::Innkeeper: return FLinearColor(0.85f, 0.40f, 0.08f);   // orange
		case ETownTrade::Miller:    return FLinearColor(0.85f, 0.85f, 0.80f);   // blanc de farine
		case ETownTrade::Priest:    return FLinearColor(0.05f, 0.05f, 0.05f);   // noir
		case ETownTrade::Guard:     return FLinearColor(0.65f, 0.08f, 0.08f);   // rouge
		default:                    return FLinearColor::Gray;
		}
	}

	// Distance horizontale (cm) au point de vue le plus proche.
	float NearestViewer2D(const FVector2D& P, const TArray<FVector>& ViewersCm)
	{
		double Best = TNumericLimits<double>::Max();
		for (const FVector& V : ViewersCm)
		{
			Best = FMath::Min(Best, FVector2D::DistSquared(P, FVector2D(V.X, V.Y)));
		}
		return (float)FMath::Sqrt(Best);
	}
}

ATownCrowdActor::ATownCrowdActor()
{
	PrimaryActorTick.bCanEverTick = false;   // c'est le sous-systeme qui appelle UpdateCrowd, une fois par image
	bReplicates = false;                     // chaque machine a sa foule (calculee de la meme facon partout)
	SetCanBeDamaged(false);
	SetActorEnableCollision(false);
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Racine"));
	Root->SetMobility(EComponentMobility::Movable);
	RootComponent = Root;
}

void ATownCrowdActor::EnsureComponents()
{
	if (Heads) return;
	// Formes de base du moteur : toujours presentes dans l'editeur. En jeu empaquete, le dossier doit etre cuit
	// (DirectoriesToAlwaysCook, Config/DefaultGame.ini).
	UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UStaticMesh* Cone = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone"));
	UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (!Cylinder || !Cone || !Sphere)
	{
		UE_LOG(LogTownLife, Error, TEXT("VIE DES VILLES | formes de base introuvables (/Engine/BasicShapes) : pas de silhouettes"));
		return;
	}

	auto Make = [this, Base](UStaticMesh* Mesh, const FLinearColor& Color, const FString& Name) -> UInstancedStaticMeshComponent*
	{
		UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this, FName(*Name));
		C->SetMobility(EComponentMobility::Movable);
		C->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);   // fantomes : ni collision ni requetes
		C->SetGenerateOverlapEvents(false);
		C->SetCanEverAffectNavigation(false);
		C->SetCastShadow(true);
		C->SetStaticMesh(Mesh);
		if (Base)
		{
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, this);
			MID->SetVectorParameterValue(TEXT("Color"), Color);
			C->SetMaterial(0, MID);
		}
		C->SetupAttachment(RootComponent);
		C->RegisterComponent();
		return C;
	};

	Bodies.Reset();
	for (int32 t = 0; t < NumTrades; ++t)
	{
		const FLinearColor Color = TradeColor((ETownTrade)t);
		Bodies.Add(Make(Cylinder, Color, FString::Printf(TEXT("Corps_%d_homme"), t)));
		Bodies.Add(Make(Cone, Color, FString::Printf(TEXT("Corps_%d_femme"), t)));
	}
	Heads = Make(Sphere, FLinearColor(0.80f, 0.60f, 0.45f), TEXT("Tetes"));

	// Outils des personnages animes : memes formes, bois et fer.
	auto Tint = [this, Base](const FLinearColor& Color) -> UMaterialInterface*
	{
		if (!Base) return nullptr;
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, this);
		MID->SetVectorParameterValue(TEXT("Color"), Color);
		return MID;
	};
	PropLook.Cylinder = Cylinder;
	PropLook.Cone = Cone;
	PropLook.Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	PropLook.Wood = Tint(FLinearColor(0.055f, 0.026f, 0.010f));
	PropLook.Metal = Tint(FLinearColor(0.07f, 0.075f, 0.085f));
	PropLook.Cloth = Tint(FLinearColor(0.30f, 0.23f, 0.13f));
	PropLook.Straw = Tint(FLinearColor(0.46f, 0.31f, 0.08f));
	PropAssets = { PropLook.Cylinder, PropLook.Cone, PropLook.Cube, PropLook.Wood, PropLook.Metal, PropLook.Cloth, PropLook.Straw };
	BodyXf.SetNum(Bodies.Num());
}

void ATownCrowdActor::ForgetPopulation()
{
	Routes.Empty();
	Candidates.Reset();
	Active.Reset();
	Mark.Reset();
	PlaceCells.Reset();
	PlaceCellsBuiltFor = -1;
	GroundCache.Reset();
	SpotCache.Reset();
	Reacts.Reset();
	NextShelterTry.Reset();
	Greetings.Reset();
	LastSeen.Reset();
	LastSeenReal = 0.0;
	Trips.Reset();
	ReleaseAllAnimated();
	NextRefreshReal = 0.0;
	HideAll();
}

void ATownCrowdActor::HideAll()
{
	Shown.Reset();
	ReleaseAllAnimated();
	ReleaseSimWorkers();
	for (const TPair<uint32, TObjectPtr<ATownResidentActor>>& Pair : TalkBodies) GiveBack(Pair.Value);
	TalkBodies.Reset();
	TalkFeet.Reset();
	for (UInstancedStaticMeshComponent* C : Bodies)
	{
		if (C && C->GetInstanceCount() > 0) C->ClearInstances();
	}
	if (Heads && Heads->GetInstanceCount() > 0) Heads->ClearInstances();
	Stats.Shown = Stats.Walking = Stats.WaitingRoute = 0;
}

void ATownCrowdActor::RefreshCandidates(const FTownPopulation& Pop, const AChunckManager& Manager, double GameSeconds, const TArray<FVector>& ViewersCm)
{
	const double T0 = FPlatformTime::Seconds();
	const double VoxCm = FMath::Max((double)Manager.VoxelSize, 1.0);
	const double R = (FMath::Max((double)CVarTownLifeRadius.GetValueOnGameThread(), 1.0) + CandidateMarginM) * 100.0;
	const double R2 = R * R;

	// Marques remises a zero (seulement celles posees la derniere fois : pas un balayage de toute la population).
	if (Mark.Num() != Pop.Residents.Num())
	{
		Mark.Init(0, Pop.Residents.Num());
	}
	else
	{
		for (const int32 r : Candidates) Mark[r] = 0;
	}
	Candidates.Reset();

	// Index des lieux par cellule de 64 m, fait une fois par population : on ne regarde que les cellules autour des
	// joueurs, pas les dizaines de milliers de lieux du monde.
	const double CellVox = PlaceCellSizeM * FMath::Max(Pop.VoxPerM, 1);
	if (PlaceCellsBuiltFor != Pop.Places.Num())
	{
		PlaceCells.Reset();
		for (int32 p = 0; p < Pop.Places.Num(); ++p)
		{
			const FIntVector& S = Pop.Places[p].SpotVox;
			PlaceCells.FindOrAdd(FIntPoint(FMath::FloorToInt(S.X / CellVox), FMath::FloorToInt(S.Y / CellVox))).Add(p);
		}
		PlaceCellsBuiltFor = Pop.Places.Num();
	}
	const double RVox = R / VoxCm;
	for (const FVector& V : ViewersCm)
	{
		const double VX = V.X / VoxCm, VY = V.Y / VoxCm;
		const int32 X0 = FMath::FloorToInt((VX - RVox) / CellVox), X1 = FMath::FloorToInt((VX + RVox) / CellVox);
		const int32 Y0 = FMath::FloorToInt((VY - RVox) / CellVox), Y1 = FMath::FloorToInt((VY + RVox) / CellVox);
		for (int32 cy = Y0; cy <= Y1; ++cy)
		{
			for (int32 cx = X0; cx <= X1; ++cx)
			{
				const TArray<int32>* Cell = PlaceCells.Find(FIntPoint(cx, cy));
				if (!Cell) continue;
				for (const int32 p : *Cell)
				{
					const FIntVector& S = Pop.Places[p].SpotVox;
					if (FVector2D::DistSquared(FVector2D(S.X * VoxCm, S.Y * VoxCm), FVector2D(V.X, V.Y)) > R2) continue;
					for (const int32 r : Pop.UsersOfPlace[p])
					{
						if (Mark[r]) continue;
						Mark[r] = 1;
						Candidates.Add(r);
					}
				}
			}
		}
	}

	// Actifs : dehors ou en chemin entre maintenant et la fin de la prochaine demi-seconde (celui qui sort de chez
	// lui d'ici la est deja pris : il apparait sur le pas de sa porte, pas une demi-seconde trop tard). Une seule
	// journee calculee par candidat : on regarde ses arrets dehors et ses trajets qui touchent cet intervalle.
	const double Look = (RefreshRealSeconds + 0.2) * FMath::Max(Pop.TimeScale, 1.0);
	const int64 DayIndex = (int64)FMath::FloorToDouble(GameSeconds / TownTime::Day);
	const double From = GameSeconds - (double)DayIndex * TownTime::Day;   // secondes depuis minuit
	const double To = From + Look;                                       // peut depasser minuit : sans gravite
	FTownDay Day;
	Active.Reset();
	TooFar.Reset();
	for (const int32 r : Candidates)
	{
		TownSchedule::BuildDay(Pop, r, DayIndex, Day);
		bool bActive = false;
		for (int32 k = 0; k < Day.Stops.Num() && !bActive; ++k)
		{
			const FTownStop& St = Day.Stops[k];
			// Le trajet qui mene a cet arret : de la fin du precedent au debut de celui-ci, prolonge d'autant (un
			// marcheur en retard, voir MaxWalkSpeedMps, est encore dehors apres l'heure prevue).
			if (k > 0 && Day.Stops[k - 1].End < St.Start)
			{
				const int32 Leave = Day.Stops[k - 1].End;
				const int32 LateEnd = St.Start + FMath::Max(St.Start - Leave, TownTime::MinStaySeconds);
				if (Leave <= To && LateEnd >= From) bActive = true;
			}
			// L'arret lui-meme, s'il est dehors.
			const bool bSeen = Pop.Places.IsValidIndex(St.Place) && (!Pop.Places[St.Place].bIndoor
				|| (St.Activity == ETownActivity::Tavern && TownSchedule::DrinksOutside(Pop, r, DayIndex)));
			if (bSeen && St.Start <= To && St.End >= From) bActive = true;
		}
		// Arrete en chemin par une reaction : son trajet finit plus tard que prevu.
		if (!bActive && Reacts.Contains(r)) bActive = true;
		if (!bActive)
		{
			const FTrip* Trip = Trips.Find(r);
			if (Trip && Trip->Pause > 0.0 && GameSeconds >= Trip->Start && GameSeconds < Trip->Arrive) bActive = true;
		}
		if (bActive) Active.Add(r);
	}
	// Reactions de ceux qui ne sont plus dans les parages : oubliees.
	for (auto It = Reacts.CreateIterator(); It; ++It)
	{
		if (!Mark[It.Key()]) It.RemoveCurrent();
	}
	if (GroundCache.Num() > MaxGroundCached) GroundCache.Reset();
	if (SpotCache.Num() > MaxSpotsCached) SpotCache.Reset();
	if (NextShelterTry.Num() > MaxSpotsCached) NextShelterTry.Reset();
	Stats.Candidates = Candidates.Num();
	Stats.Active = Active.Num();
	Stats.RefreshMs = (FPlatformTime::Seconds() - T0) * 1000.0;
}

FVector ATownCrowdActor::PointAlong(const FRoute& Route, float Along, int32& OutSegment)
{
	OutSegment = FMath::Clamp((int32)Algo::UpperBound(Route.Cum, Along) - 1, 0, Route.Points.Num() - 2);
	const float Seg = Route.Cum[OutSegment + 1] - Route.Cum[OutSegment];
	const float F = Seg > 0.f ? FMath::Clamp((Along - Route.Cum[OutSegment]) / Seg, 0.f, 1.f) : 0.f;
	return FMath::Lerp(Route.Points[OutSegment], Route.Points[OutSegment + 1], F);
}

ATownCrowdActor::FRoute* ATownCrowdActor::GetRoute(int32 FromPlace, int32 ToPlace, bool& bOutReversed)
{
	FRoute* R = Routes.Find(RouteKey(FromPlace, ToPlace));
	if (!R) return nullptr;
	// Stockee du plus petit indice de lieu vers le plus grand : dans l'autre sens, on la parcourt a l'envers.
	bOutReversed = FromPlace > ToPlace;
	return R;
}

void ATownCrowdActor::BuildRoute(const FTownPopulation& Pop, const FSettlementPlan& Plan, const AChunckManager& Manager, int32 PlaceA, int32 PlaceB)
{
	const int32 A = FMath::Min(PlaceA, PlaceB);
	const int32 B = FMath::Max(PlaceA, PlaceB);
	const uint64 Key = RouteKey(A, B);
	if (Routes.Contains(Key)) return;
	const double T0 = FPlatformTime::Seconds();
	const double VoxCm = FMath::Max((double)Manager.VoxelSize, 1.0);
	const double StepVox = RouteSampleM * FMath::Max(Pop.VoxPerM, 1);

	// Les coins de l'itineraire par les rues ; les deux bouts (portes) y sont relies en ligne droite.
	TArray<FIntVector> Corners;
	// Un champ est loin des rues : par les rues jusqu'au depart de son chemin, puis par ce chemin (GetAccess).
	auto OnStreet = [&Pop](int32 P) { const FIntVector& V = Pop.Places[P].Field != INDEX_NONE ? Pop.Places[P].StreetVox : Pop.Places[P].SpotVox; return FIntPoint(V.X, V.Y); };
	const bool bStreet = Plan.FindStreetRoute(OnStreet(A), OnStreet(B), Corners);
	TArray<FVector2D> Poly, AccessB;
	Pop.GetAccess(A, Poly);
	Algo::Reverse(Poly);
	Pop.GetAccess(B, AccessB);
	if (bStreet)
	{
		for (const FIntVector& C : Corners) Poly.Add(FVector2D(C.X, C.Y));
	}
	Poly.Append(AccessB);
	// Deux fois le meme point (le chemin d'un champ part d'une cellule de rue) : une seule suffit.
	for (int32 k = Poly.Num() - 1; k > 0 && Poly.Num() > 2; --k)
	{
		if (FVector2D::DistSquared(Poly[k], Poly[k - 1]) < 1.0) Poly.RemoveAt(k);
	}

	// Points tous les ~3 m, au sol du terrain (les rues suivent le terrain : la surface de rue ne change pas
	// l'altitude). Le premier point de chaque segment est le dernier du precedent : on ne le repete pas.
	FRoute& R = Routes.Add(Key);
	for (int32 k = 0; k + 1 < Poly.Num(); ++k)
	{
		const FVector2D P0 = Poly[k];
		const FVector2D P1 = Poly[k + 1];
		const int32 N = FMath::Max(1, FMath::CeilToInt(FVector2D::Distance(P0, P1) / StepVox));
		for (int32 j = (k == 0 ? 0 : 1); j <= N; ++j)
		{
			const FVector2D P = FMath::Lerp(P0, P1, (double)j / N);
			const double Ground = Manager.TerrainGenerator.ComputeHeight((float)P.X, (float)P.Y);
			R.Points.Add(FVector(P.X * VoxCm, P.Y * VoxCm, Ground * VoxCm));
		}
	}
	// Distances cumulees, a l'horizontale : le pas ne change pas dans une montee.
	R.Cum.SetNum(R.Points.Num());
	R.Cum[0] = 0.f;
	for (int32 k = 1; k < R.Points.Num(); ++k)
	{
		R.Cum[k] = R.Cum[k - 1] + (float)FVector::Dist2D(R.Points[k - 1], R.Points[k]);
	}
	R.Length = R.Cum.Last();
	R.LastUsed = FPlatformTime::Seconds();

	const double Ms = (R.LastUsed - T0) * 1000.0;
	++Stats.RoutesBuilt;
	if (!bStreet) ++Stats.RoutesFailed;
	Stats.RouteMsTotal += Ms;
	Stats.RouteMsMax = FMath::Max(Stats.RouteMsMax, Ms);
}

bool ATownCrowdActor::IsSeenAt(const FTownPopulation& Pop, int32 Resident, int32 Place, int64 DayIndex)
{
	if (!Pop.Places[Place].bIndoor) return true;
	// A l'interieur : seuls les clients de leur taverne qui boivent dehors ce jour-la (pas l'aubergiste, qui y travaille).
	const FTownResident& R = Pop.Residents[Resident];
	return Place == R.Tavern && R.Trade != ETownTrade::Innkeeper && TownSchedule::DrinksOutside(Pop, Resident, DayIndex);
}

void ATownCrowdActor::ReadDigs(const AChunckManager& Manager)
{
	const TArray<FVoxelEditEntry>& Items = Manager.EditJournal.Items;
	if (Items.Num() < DigsRead) { DigsRead = 0; Digs.Reset(); GroundCache.Reset(); }   // un autre monde
	const double VoxCm = FMath::Max((double)Manager.VoxelSize, 1.0);
	for (; DigsRead < Items.Num(); ++DigsRead)
	{
		const FVoxelBrushOp& Op = Items[DigsRead].Op;
		const FDig D{ FVector(Op.CenterVoxel) * VoxCm, Op.RadiusVoxels * VoxCm };
		if (Op.MaterialId != 0 || D.RadiusCm < 60.0) { continue; }
		Digs.Add(D);
		const int32 X0 = FMath::FloorToInt32((D.Cm.X - D.RadiusCm) / 100.0), X1 = FMath::CeilToInt32((D.Cm.X + D.RadiusCm) / 100.0);
		const int32 Y0 = FMath::FloorToInt32((D.Cm.Y - D.RadiusCm) / 100.0), Y1 = FMath::CeilToInt32((D.Cm.Y + D.RadiusCm) / 100.0);
		if ((int64)(X1 - X0 + 1) * (Y1 - Y0 + 1) > GroundCache.Num()) { for (auto It = GroundCache.CreateIterator(); It; ++It) { const FIntPoint K = It.Key(); if (K.X >= X0 && K.X <= X1 && K.Y >= Y0 && K.Y <= Y1) { It.RemoveCurrent(); } } }
		else { for (int32 y = Y0; y <= Y1; ++y) { for (int32 x = X0; x <= X1; ++x) { GroundCache.Remove(FIntPoint(x, y)); } } }
	}
}

double ATownCrowdActor::GroundZ(const AChunckManager& Manager, const FVector2D& Cm)
{
	if (Manager.EditJournal.Items.Num() != DigsRead) { ReadDigs(Manager); }
	const double VoxCm = FMath::Max((double)Manager.VoxelSize, 1.0);
	const double GX = Cm.X / 100.0, GY = Cm.Y / 100.0;
	const int32 X0 = FMath::FloorToInt32(GX), Y0 = FMath::FloorToInt32(GY);
	auto Node = [&](int32 X, int32 Y) -> double
	{
		const FIntPoint Key(X, Y);
		if (const float* Z = GroundCache.Find(Key)) return *Z;
		double Z = Manager.TerrainGenerator.ComputeHeight((float)(X * 100.0 / VoxCm), (float)(Y * 100.0 / VoxCm)) * VoxCm;
		for (const FDig& D : Digs)                                 // dans l'ordre des trous : chacun ote ce qui reste
		{
			const double R2 = D.RadiusCm * D.RadiusCm - FMath::Square(X * 100.0 - D.Cm.X) - FMath::Square(Y * 100.0 - D.Cm.Y);
			if (R2 <= 0.0) { continue; }
			const double Half = FMath::Sqrt(R2);
			if (Z > D.Cm.Z - Half && Z <= D.Cm.Z + Half) { Z = D.Cm.Z - Half; }
		}
		return GroundCache.Add(Key, (float)Z);
	};
	const double FX = GX - X0, FY = GY - Y0;
	return FMath::Lerp(FMath::Lerp(Node(X0, Y0), Node(X0 + 1, Y0), FX), FMath::Lerp(Node(X0, Y0 + 1), Node(X0 + 1, Y0 + 1), FX), FY);
}

void ATownCrowdActor::StandingSpot(const FTownPopulation& Pop, const FSettlementPlan& Plan, const AChunckManager& Manager, int32 Resident, int32 Place,
	double GameSeconds, FVector& OutFeet, float& OutYaw, float* OutSpeedCmS, ETownGesture* OutGesture)
{
	const FTownPlace& At = Pop.Places[Place];
	if (At.Field != INDEX_NONE)
	{
		// Au champ, sa place depend de l'avancement du travail : elle se calcule, rien a garder en cache.
		const TArray<int32>& Users = Pop.UsersOfPlace[Place];
		const FTownFieldPose Pose = TownFields::WorkerPose(Pop.Fields[At.Field], At.Strip, Users.IndexOfByKey(Resident), Users.Num(),
			Pop.Residents[Resident].Seed, FMath::Max((double)Manager.VoxelSize, 1.0), GameSeconds, Pop.TimeScale);
		OutFeet = FVector(Pose.Cm.X, Pose.Cm.Y, GroundZ(Manager, Pose.Cm));
		OutYaw = Pose.Yaw;
		if (OutSpeedCmS) *OutSpeedCmS = Pose.SpeedCmS;
		if (OutGesture) *OutGesture = Pose.Gesture;
		return;
	}
	// Chacun a ses places a lui autour du lieu (sinon tous les paysans d'un champ seraient les uns dans les autres), et
	// s'y occupe selon son metier : voir TownIdle.
	const int64 Key = ((int64)Resident << 32) | (uint32)Place;
	const FTownIdleSpots* Spots = SpotCache.Find(Key);
	if (!Spots)
	{
		const bool bTalk = Pop.Places[Place].bIndoor || Place == Pop.Residents[Resident].Gather;
		const double T0 = FPlatformTime::Seconds();
		Spots = &SpotCache.Add(Key, TownIdle::BuildSpots(Pop, Plan, FMath::Max((double)Manager.VoxelSize, 1.0), Resident, Place, bTalk));
		SpotSeconds += FPlatformTime::Seconds() - T0;
	}
	const FTownIdlePose Pose = TownIdle::Evaluate(*Spots, GameSeconds / FMath::Max(Pop.TimeScale, 1.0));
	OutFeet = FVector(Pose.Cm.X, Pose.Cm.Y, GroundZ(Manager, Pose.Cm));
	OutYaw = Pose.Yaw;
	if (OutSpeedCmS) *OutSpeedCmS = Pose.SpeedCmS;
}

bool ATownCrowdActor::IdealPose(const FTownPopulation& Pop, const FSettlementPlan& Plan, const AChunckManager& Manager, int32 r, double GameSeconds,
	double DtGame, const TArray<FVector>& ViewersCm, TMap<uint64, FWant>& Want, int32& Waiting, ETownActivity& OutActivity, FShown& S)
{
	const double VoxCm = FMath::Max((double)Manager.VoxelSize, 1.0);
	const float Radius = FMath::Max(CVarTownLifeRadius.GetValueOnGameThread(), 1.f) * 100.f;
	const double Scale = FMath::Max(Pop.TimeScale, 1.0);
	const double T0 = FPlatformTime::Seconds();
	const FTownWhere W = TownSchedule::WhereAt(Pop, r, GameSeconds);
	const bool bPaused = Reacts.Contains(r);
	OutActivity = W.Activity;
	bool bPlaced = false;
	// Le trajet en cours, ou le dernier s'il vient d'arriver (il peut etre en retard : voir plus bas).
	if (Pop.Places.IsValidIndex(W.FromPlace) && Pop.Places.IsValidIndex(W.Place) && W.FromPlace != W.Place)
	{
		FTrip Trip;
		Trip.From = W.FromPlace;
		Trip.To = W.Place;
		Trip.PlannedStart = W.TripStart;
		Trip.PlannedEnd = W.TripEnd;
		Trip.Start = W.TripStart;
		// Ce qu'on le voyait faire a l'image precedente.
		if (const FTrip* Old = Trips.Find(r))
		{
			// Perime apres un saut d'horloge (retour en arriere, ou bien plus tard).
			const bool bStale = GameSeconds < Old->Start - Scale || GameSeconds > Old->Arrive + TownTime::MinStaySeconds * 4.0;
			const bool bSameTrip = Old->From == Trip.From && Old->To == Trip.To && Old->PlannedStart == Trip.PlannedStart;
			if (!bStale && bSameTrip) { Trip.Start = Old->Start; Trip.Pause = Old->Pause; }
			else if (!bStale && GameSeconds < Old->Arrive) Trip = *Old;          // il finit d'abord l'ancien
			else if (!bStale) Trip.Start = FMath::Max(Trip.Start, Old->Arrive);  // puis repart de son arrivee
		}
		bool bReversed = false;
		FRoute* Route = GetRoute(Trip.From, Trip.To, bReversed);
		// En chemin sans itineraire : cache en attendant le calcul. (Deja arrive selon l'emploi du temps, sans
		// itineraire calcule : on ne peut pas savoir s'il serait en retard, on le croit a l'heure, a son arret.)
		if (!Route && W.bTraveling)
		{
			// Pas encore d'itineraire : position estimee en ligne droite, seulement pour savoir s'il est pres.
			const double Alpha = (Trip.PlannedEnd > Trip.Start) ? FMath::Clamp((GameSeconds - Trip.Start) / (Trip.PlannedEnd - Trip.Start), 0.0, 1.0) : 1.0;
			const FIntVector& A = Pop.Places[Trip.From].SpotVox;
			const FIntVector& B = Pop.Places[Trip.To].SpotVox;
			const FVector2D P = FMath::Lerp(FVector2D(A.X, A.Y), FVector2D(B.X, B.Y), Alpha) * VoxCm;
			const float D = NearestViewer2D(P, ViewersCm);
			if (D > Radius) return false;
			++Waiting;
			FWant& Wt = Want.FindOrAdd(RouteKey(Trip.From, Trip.To));
			if (Wt.A == INDEX_NONE || D < Wt.Dist) { Wt.A = Trip.From; Wt.B = Trip.To; Wt.Dist = D; }
			return false;
		}
		if (Route)
		{
			Route->LastUsed = T0;
			// Une reaction l'occupe ailleurs : son trajet attend, et reprendra ou il en est.
			if (bPaused) Trip.Pause += DtGame;
			// Duree du trajet a l'ecran : celle de l'emploi du temps, sauf s'il faudrait marcher plus vite que
			// MaxWalkSpeedMps (itineraire bien plus long que l'estimation) : il arrive alors en retard, et l'on
			// continue de le montrer en chemin apres l'heure prevue.
			const double Elapsed = (GameSeconds - Trip.Start - Trip.Pause) / Scale;   // secondes reelles depuis son depart
			const double Planned = FMath::Max(Trip.PlannedEnd - Trip.Start, 0.0) / Scale;
			// L'itineraire va d'un lieu a l'autre et sert a tous ceux qui font ce trajet. Chacun a en plus sa
			// propre place a chaque bout (devant son etal, sa table) : il en part et il y arrive a pied, sinon il
			// sauterait de la fin de l'itineraire a sa place.
			const int64 TripDay = (int64)FMath::FloorToDouble(Trip.PlannedStart / TownTime::Day);
			const FVector RouteStart = bReversed ? Route->Points.Last() : Route->Points[0];
			const FVector RouteEnd = bReversed ? Route->Points[0] : Route->Points.Last();
			FVector Start = RouteStart;
			FVector End = RouteEnd;
			float UnusedYaw = 0.f;
			// La-bas, sa place bouge (il y fera sa ronde) : la longueur du trajet se mesure jusqu'a celle de l'heure
			// prevue, qui est fixe, et les derniers pas visent celle du moment (plus bas).
			const bool bSeenAtEnd = IsSeenAt(Pop, r, Trip.To, TripDay);
			if (IsSeenAt(Pop, r, Trip.From, TripDay)) StandingSpot(Pop, Plan, Manager, r, Trip.From, Trip.Start, Start, UnusedYaw);
			if (bSeenAtEnd) StandingSpot(Pop, Plan, Manager, r, Trip.To, Trip.PlannedEnd, End, UnusedYaw);
			const float LegIn = (float)FVector::Dist2D(Start, RouteStart);
			const float LegOut = (float)FVector::Dist2D(RouteEnd, End);
			const float Total = LegIn + Route->Length + LegOut;
			const double Needed = Total / 100.0 / TownTime::MaxWalkSpeedMps;
			const double Duration = FMath::Max(Planned, Needed);
			Trip.Arrive = Trip.Start + Trip.Pause + Duration * Scale;
			Trips.Add(r, Trip);
			if (Elapsed >= 0.0 && Elapsed < Duration)
			{
				const float Walked = (float)(Total * (Elapsed / Duration));
				FVector Dir;
				if (Walked < LegIn)
				{
					S.Feet = FMath::Lerp(Start, RouteStart, Walked / LegIn);
					Dir = RouteStart - Start;
				}
				else if (Walked < LegIn + Route->Length)
				{
					const float Done = Walked - LegIn;
					const float Along = bReversed ? Route->Length - Done : Done;
					int32 i = 0;
					S.Feet = PointAlong(*Route, Along, i);
					Dir = Route->Points[i + 1] - Route->Points[i];
					if (bReversed) Dir = -Dir;
					// Chacun sa ligne, a droite de son sens de marche (sinon tous en file au milieu de la rue). L'ecart
					// s'ouvre et se referme sur les 2 premiers et derniers metres : pas de decalage brusque aux bouts.
					const float Lane = LaneMinCm + (LaneMaxCm - LaneMinCm) * ToFloat01(Hash3(Pop.Residents[r].Seed, 0x1A9Eu, 0u));
					const float Open = FMath::Clamp(FMath::Min(Done, Route->Length - Done) / LaneRampCm, 0.f, 1.f);
					// La droite est prise sur une corde de 3 m, et non sur le segment : dans un angle elle tourne peu a peu au
					// lieu de basculer (et l'ecart se resserre dans un virage, puisque la corde y est plus courte).
					int32 Unused = 0;
					FVector Chord = PointAlong(*Route, Along + LaneChordCm * 0.5f, Unused) - PointAlong(*Route, Along - LaneChordCm * 0.5f, Unused);
					if (bReversed) Chord = -Chord;
					S.Feet += FVector(-Chord.Y, Chord.X, 0.f) * (Lane * Open / LaneChordCm);
				}
				else
				{
					const float F = LegOut > 0.f ? FMath::Clamp((Walked - LegIn - Route->Length) / LegOut, 0.f, 1.f) : 1.f;
					if (bSeenAtEnd) StandingSpot(Pop, Plan, Manager, r, Trip.To, GameSeconds, End, UnusedYaw);
					S.Feet = FMath::Lerp(RouteEnd, End, F);
					Dir = End - RouteEnd;
				}
				S.Yaw = Dir.IsNearlyZero() ? 0.f : (float)FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X));
				// Le pas : un rebond et un balancement par pas de 70 cm (silhouettes).
				S.Step = Walked / 70.f * UE_PI;
				S.SpeedCmS = Duration > 0.0 ? (float)(Total / Duration) : 0.f;
				S.bWalking = true;
				S.TripFrom = Trip.From;
				S.TripTo = Trip.To;
				bPlaced = true;
				S.bLate = GameSeconds > Trip.PlannedEnd;
			}
		}
	}
	if (!bPlaced)
	{
		if (W.bTraveling) return false;   // (ne devrait pas arriver : Elapsed < Planned <= Duration)
		// Dedans : invisible, sauf les clients qui boivent devant la taverne (pas l'aubergiste, qui y travaille).
		if (!Pop.Places.IsValidIndex(W.Place)) return false;
		if (Pop.Places[W.Place].bIndoor && !(W.Activity == ETownActivity::Tavern
			&& TownSchedule::DrinksOutside(Pop, r, (int64)FMath::FloorToDouble(GameSeconds / TownTime::Day)))) return false;
		// Arrivee dans une ville pleine : les places se preparent en quelques images, les gens apparaissent a mesure.
		if (SpotSeconds > SpotBudgetS && !LastSeen.Contains(r) && !bPaused && !SpotCache.Contains(((int64)r << 32) | (uint32)W.Place)
			&& Pop.Places[W.Place].Field == INDEX_NONE) return false;
		StandingSpot(Pop, Plan, Manager, r, W.Place, GameSeconds, S.Feet, S.Yaw, &S.SpeedCmS, &S.FieldGesture);
		S.Place = W.Place;
		S.Step = S.SpeedCmS > 0.f ? (float)FMath::Fmod(GameSeconds / Scale * S.SpeedCmS / 70.0 * UE_DOUBLE_PI, UE_DOUBLE_TWO_PI) : 0.f;
	}
	return true;
}

void ATownCrowdActor::UpdateCrowd(const FTownPopulation& Pop, const FSettlementPlan& Plan, const AChunckManager& Manager,
	double GameSeconds, const TArray<FVector>& ViewersCm, const TArray<FVector>& PlayersCm, const TSet<uint32>& ClaimedSeeds)
{
	const double T0 = FPlatformTime::Seconds();
	EnsureComponents();
	if (!Heads || ViewersCm.Num() == 0 || Pop.Residents.Num() == 0)
	{
		HideAll();
		return;
	}
	if (T0 >= NextRefreshReal)
	{
		RefreshCandidates(Pop, Manager, GameSeconds, ViewersCm);
		NextRefreshReal = T0 + RefreshRealSeconds;
	}

	const double VoxCm = FMath::Max((double)Manager.VoxelSize, 1.0);
	const float Radius = FMath::Max(CVarTownLifeRadius.GetValueOnGameThread(), 1.f) * 100.f;
	const double Scale = FMath::Max(Pop.TimeScale, 1.0);
	// Duree de l'image (bornee : un a-coup ne doit pas faire courir les gens a travers les murs), et la meme en temps de jeu.
	const float Dt = LastSeenReal > 0.0 ? (float)FMath::Clamp(T0 - LastSeenReal, 0.0, 0.25) : 0.f;
	const double DtGame = LastSeenReal > 0.0 ? GameSeconds - LastSeenGame : 0.0;
	// L'horloge a saute (dormir, Clock.Set) : les reactions en cours n'ont plus de sens.
	if (DtGame < 0.0 || DtGame > 5.0 * Scale)
	{
		Reacts.Reset();
		Dangers.Reset();
	}
	UpdateRain(T0, GameSeconds, ViewersCm[0]);
	PathSeconds = SpotSeconds = 0.0;

	// Itineraires manquants, avec la distance du plus proche qui l'attend (on commence par les plus proches).
	TMap<uint64, FWant> Want;
	int32 Waiting = 0;
	TArray<float> Speeds;
	Shown.Reset();
	if (Trips.Num() > MaxTripsKept) Trips.Reset();

	for (const int32 r : Active)
	{
		// Sorti de la foule : c'est un vrai acteur (ATownFighter) qui le montre.
		if (ClaimedSeeds.Contains(Pop.Residents[r].Seed))
		{
			Reacts.Remove(r);
			continue;
		}
		if (TooFar.Contains(r)) continue;
		FShown S;
		S.Resident = r;
		ETownActivity Activity = ETownActivity::Home;
		const bool bVisible = IdealPose(Pop, Plan, Manager, r, GameSeconds, DtGame, ViewersCm, Want, Waiting, Activity, S);
		if (!ApplyReaction(Pop, Plan, Manager, r, Activity, T0, Dt, bVisible, S)) continue;
		if (S.bWalking && !S.bReacting) Speeds.Add(S.SpeedCmS / 100.f);
		S.Dist = NearestViewer2D(FVector2D(S.Feet.X, S.Feet.Y), ViewersCm);
		if (S.Dist > Radius)
		{
			if (S.Dist > Radius + TooFarMarginCm && !S.bReacting) TooFar.Add(r);
			continue;
		}
		Shown.Add(S);
	}
	SettleShown(Plan, VoxCm, Dt, PlayersCm);

	CheckJumps(Pop, T0, GameSeconds);

	// Les plus proches seulement.
	const int32 MaxShown = FMath::Max(0, CVarTownLifeMaxShown.GetValueOnGameThread());
	if (Shown.Num() > MaxShown)
	{
		Shown.Sort([](const FShown& A, const FShown& B) { return A.Dist < B.Dist; });
		Shown.SetNum(MaxShown);
	}

	// Itineraires a calculer, du plus proche au plus loin, dans le budget (au moins un par image).
	if (Want.Num() > 0)
	{
		TArray<FWant> List;
		Want.GenerateValueArray(List);
		List.Sort([](const FWant& A, const FWant& B) { return A.Dist < B.Dist; });
		const double Budget = FMath::Max(CVarTownLifeRouteBudgetMs.GetValueOnGameThread(), 0.f) / 1000.0;
		const double RT0 = FPlatformTime::Seconds();
		for (const FWant& Wt : List)
		{
			BuildRoute(Pop, Plan, Manager, Wt.A, Wt.B);
			if (FPlatformTime::Seconds() - RT0 >= Budget) break;
		}
	}
	// Cache plein : on oublie les itineraires inutilises depuis 30 s, ou tout s'il le faut.
	if (Routes.Num() > MaxRoutesCached)
	{
		for (auto It = Routes.CreateIterator(); It; ++It)
		{
			if (It.Value().LastUsed < T0 - 30.0) It.RemoveCurrent();
		}
		if (Routes.Num() > MaxRoutesCached) Routes.Empty();
	}

	ChooseActs(Pop, GameSeconds / Scale, T0, PlayersCm);
	UpdateAnimated(Pop, GameSeconds / Scale, Dt);
	ApplyInstances(Pop);

	// Statistiques.
	if (LastFrameReal > 0.0)
	{
		const double FrameMs = (T0 - LastFrameReal) * 1000.0;
		Stats.GameFrameMs = (Stats.GameFrameMs <= 0.0) ? FrameMs : Stats.GameFrameMs * 0.98 + FrameMs * 0.02;
	}
	LastFrameReal = T0;
	Stats.Animated = Animated.Num();
	Stats.NearestM = -1.f;
	for (const FShown& S : Shown)
	{
		if (Stats.NearestM < 0.f || S.Dist / 100.f < Stats.NearestM) Stats.NearestM = S.Dist / 100.f;
	}
	int32 Walking = 0;
	int32 Late = 0;
	for (const FShown& S : Shown)
	{
		Walking += S.bWalking ? 1 : 0;
		Late += S.bLate ? 1 : 0;
	}
	Stats.LateWalkers = Late;
	Stats.Reacting = Stats.Indoors = 0;
	for (const FShown& S : Shown) Stats.Reacting += S.bReacting ? 1 : 0;
	for (const TPair<int32, FReact>& X : Reacts) Stats.Indoors += (X.Value.Mode == EReactMode::Wait && X.Value.bDoor) ? 1 : 0;
	Stats.Shown = Shown.Num();
	Stats.Walking = Walking;
	Stats.WaitingRoute = Waiting;
	Stats.RoutesCached = Routes.Num();
	if (Speeds.Num() > 0)
	{
		Speeds.Sort();
		double Sum = 0.0;
		for (const float V : Speeds) Sum += V;
		Stats.SpeedMin = Speeds[0];
		Stats.SpeedMax = Speeds.Last();
		Stats.SpeedAvg = Sum / Speeds.Num();
	}
	const double Ms = (FPlatformTime::Seconds() - T0) * 1000.0;
	Stats.FrameMsAvg = (Stats.FrameMsAvg <= 0.0) ? Ms : Stats.FrameMsAvg * 0.95 + Ms * 0.05;
	Stats.FrameMsMax = FMath::Max(Stats.FrameMsMax, Ms);
	if (T0 >= NextLogReal)
	{
		// Un releve toutes les 10 s dans le journal (mesures de la phase 3, sans commande a taper).
		if (NextLogReal > 0.0) UE_LOG(LogTownLife, Log, TEXT("VIE DES VILLES | foule : %s"), *DescribeStats());
		NextLogReal = T0 + 10.0;
		Stats.FrameMsMax = 0.0;
	}
}

void ATownCrowdActor::CheckJumps(const FTownPopulation& Pop, double Now, double GameSeconds)
{
	const double Dt = Now - LastSeenReal;
	// Un saut d'horloge (Clock.Set, dormir) deplace tout le monde : ce n'est pas un defaut.
	const bool bClockJumped = FMath::Abs((GameSeconds - LastSeenGame) - Dt * FMath::Max(Pop.TimeScale, 1.0)) > 5.0 * FMath::Max(Pop.TimeScale, 1.0);
	if (!bClockJumped && LastSeenReal > 0.0)
	{
		const double Limit = 60.0 + 100.0 * TownTime::MaxWalkSpeedMps * Dt * 3.0;   // cm
		for (const FShown& S : Shown)
		{
			const FSeen* P = LastSeen.Find(S.Resident);
			if (!P || !P->bValid) continue;
			const double D = FVector2D::Distance(P->Pos, FVector2D(S.Feet.X, S.Feet.Y));
			if (D <= Limit) continue;
			if (Stats.Jumps < 8)
			{
				UE_LOG(LogTownLife, Log, TEXT("VIE DES VILLES | saut : habitant #%d (%s), %.1f m, %s -> %s"), S.Resident,
					TradeName(Pop.Residents[S.Resident].Trade), D / 100.0,
					P->bWalking ? TEXT("marche") : TEXT("arret"), S.bWalking ? TEXT("marche") : TEXT("arret"));
			}
			++Stats.Jumps;
			Stats.JumpMaxCm = FMath::Max(Stats.JumpMaxCm, (float)D);
		}
	}
	LastSeen.Reset();
	for (const FShown& S : Shown) LastSeen.Add(S.Resident, { FVector2D(S.Feet.X, S.Feet.Y), S.bWalking, S.Yaw, S.Offset, true });
	LastSeenReal = Now;
	LastSeenGame = GameSeconds;
}

void ATownCrowdActor::UpdateAnimated(const FTownPopulation& Pop, double Real, float Dt)
{
	if (!bCharactersLoaded)
	{
		bCharactersLoaded = true;
		Characters = UTownCharacterSet::LoadDefault();
		if (!Characters || !Characters->Male.Mesh || !Characters->Female.Mesh)
		{
			UE_LOG(LogTownLife, Warning, TEXT("VIE DES VILLES | %s absent ou incomplet : silhouettes seulement"), CharacterSetPath);
			Characters = nullptr;
		}
	}

	// Qui doit etre un personnage : les plus proches sous le rayon (un peu plus loin pour ceux qui le sont deja).
	const int32 Max = Characters ? FMath::Max(0, CVarTownLifeMaxAnimated.GetValueOnGameThread()) : 0;
	const float Radius = FMath::Max(CVarTownLifeAnimRadius.GetValueOnGameThread(), 0.f) * 100.f;
	TArray<TPair<float, int32>> Near;   // (distance ressentie, indice dans Shown)
	for (int32 i = 0; i < Shown.Num() && Max > 0; ++i)
	{
		const bool bAlready = Animated.Contains(Shown[i].Resident);
		if (Shown[i].Dist > Radius * (bAlready ? AnimKeepFactor : 1.f)) continue;
		// Ceux qui le sont deja passent devant a distance comparable : pas d'echange a chaque image.
		Near.Emplace(bAlready ? Shown[i].Dist / AnimKeepFactor : Shown[i].Dist, i);
	}
	Near.Sort([](const TPair<float, int32>& A, const TPair<float, int32>& B) { return A.Key < B.Key; });
	if (Near.Num() > Max) Near.SetNum(Max);

	TSet<int32> Keep;
	for (const TPair<float, int32>& N : Near) Keep.Add(Shown[N.Value].Resident);
	// D'abord rendre les personnages devenus inutiles, pour pouvoir les reprendre aussitot.
	for (auto It = Animated.CreateIterator(); It; ++It)
	{
		if (Keep.Contains(It.Key())) continue;
		if (ATownResidentActor* A = It.Value())
		{
			A->Release();
			(Pop.Residents.IsValidIndex(It.Key()) && Pop.Residents[It.Key()].bFemale ? FreeWomen : FreeMen).Add(A);
		}
		It.RemoveCurrent();
	}

	const bool bTradeClothes = CVarTownLifeTradeClothes.GetValueOnGameThread() != 0;
	for (int32& N : Stats.Gestures) N = 0;
	Stats.Looking = 0;
	for (const TPair<float, int32>& N : Near)
	{
		FShown& S = Shown[N.Value];
		const FTownResident& R = Pop.Residents[S.Resident];
		ATownResidentActor* A = Animated.FindRef(S.Resident);
		if (!A)
		{
			A = TakeActor(R.bFemale);
			if (!A) continue;   // il reste en silhouette
			A->Assign(S.Resident, R.Seed, FMath::Max((float)R.HeightCm, 80.f),
				bTradeClothes ? ClothFor(R.Trade) : nullptr, Characters->ClothSlot);
			Animated.Add(S.Resident, A);
		}
		A->Place(S.Feet, S.Yaw, S.SpeedCmS, S.Act, Real, Dt);
		++Stats.Gestures[(int32)S.Act.Gesture];
		Stats.Looking += S.Act.bLook ? 1 : 0;
		S.bAnimated = true;
	}
}

ATownResidentActor* ATownCrowdActor::TakeActor(bool bFemale)
{
	TArray<TObjectPtr<ATownResidentActor>>& Free = bFemale ? FreeWomen : FreeMen;
	while (Free.Num() > 0)
	{
		if (ATownResidentActor* A = Free.Pop()) return A;
	}
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Params.Owner = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ATownResidentActor* A = GetWorld()->SpawnActor<ATownResidentActor>(ATownResidentActor::StaticClass(), FTransform::Identity, Params);
	if (A) A->SetLook(bFemale ? Characters->Female : Characters->Male, Characters->MeshYaw, PropLook);
	return A;
}

UMaterialInstanceDynamic* ATownCrowdActor::ClothFor(ETownTrade Trade)
{
	if (!Characters->ClothMaterial) return nullptr;
	if (Cloths.Num() != NumTrades) Cloths.SetNum(NumTrades);
	TObjectPtr<UMaterialInstanceDynamic>& MID = Cloths[(int32)Trade];
	if (!MID)
	{
		MID = UMaterialInstanceDynamic::Create(Characters->ClothMaterial, this);
		MID->SetVectorParameterValue(TEXT("Color"), TradeColor(Trade));
	}
	return MID;
}

void ATownCrowdActor::ReleaseAllAnimated()
{
	for (const TPair<int32, TObjectPtr<ATownResidentActor>>& Pair : Animated)
	{
		ATownResidentActor* A = Pair.Value;
		if (!A) continue;
		// Le sexe d'un personnage se lit a son maillage (la population a pu changer : l'indice ne suffit plus).
		const bool bFemale = Characters && A->GetBody()->GetSkeletalMeshAsset() == Characters->Female.Mesh;
		A->Release();
		(bFemale ? FreeWomen : FreeMen).Add(A);
	}
	Animated.Reset();
}

void ATownCrowdActor::ApplyInstances(const FTownPopulation& Pop)
{
	for (TArray<FTransform>& X : BodyXf) X.Reset();
	HeadXf.Reset();
	for (const FShown& S : Shown)
	{
		if (S.bAnimated) continue;   // deja montre en personnage
		const FTownResident& R = Pop.Residents[S.Resident];
		const bool bChild = R.Trade == ETownTrade::Child;
		// Les formes de base font 100 cm : l'echelle est la taille en metres. Pivot au centre de la forme.
		const float Height = FMath::Max((float)R.HeightCm, 80.f);
		const float HeadD = bChild ? 20.f : 25.f;
		const float BodyH = Height - HeadD + 2.f;   // la tete s'enfonce de 2 cm dans le corps
		const float Thin = bChild ? 0.75f : 1.f;
		// Homme : cylindre de 50 x 36 cm ; femme : cone (robe) de 62 x 56 cm a la base. Enfant : trois quarts.
		const FVector BodyScale(R.bFemale ? 0.62f * Thin : 0.50f * Thin, R.bFemale ? 0.56f * Thin : 0.36f * Thin, BodyH / 100.f);
		// Le balancement tourne autour des pieds : on tourne les decalages, puis on les ajoute aux pieds.
		const FQuat Rot = FRotator(0.f, S.Yaw, S.SpeedCmS > 5.f ? 3.f * FMath::Sin(S.Step) : 0.f).Quaternion();
		const FVector Feet = S.Feet + FVector(0.f, 0.f, S.SpeedCmS > 5.f ? 3.f * FMath::Abs(FMath::Sin(S.Step)) : 0.f);
		const FVector BodyCenter = Feet + Rot.RotateVector(FVector(0.f, 0.f, BodyH * 0.5f));
		const FVector HeadCenter = Feet + Rot.RotateVector(FVector(0.f, 0.f, BodyH - 2.f + HeadD * 0.5f));
		BodyXf[(int32)R.Trade * 2 + (R.bFemale ? 1 : 0)].Add(FTransform(Rot, BodyCenter, BodyScale));
		HeadXf.Add(FTransform(Rot, HeadCenter, FVector(HeadD / 100.f)));
	}

	// Meme nombre d'instances qu'a l'image precedente : simple mise a jour. Sinon on reconstruit le composant
	// (moins de 20 composants, quelques centaines d'instances : peu couteux).
	auto Push = [](UInstancedStaticMeshComponent* C, const TArray<FTransform>& X)
	{
		if (!C) return;
		if (C->GetInstanceCount() == X.Num())
		{
			if (X.Num() > 0) C->BatchUpdateInstancesTransforms(0, X, /*bWorldSpace*/ true, /*bMarkRenderStateDirty*/ true, /*bTeleport*/ true);
		}
		else
		{
			C->ClearInstances();
			if (X.Num() > 0) C->AddInstances(X, /*bShouldReturnIndices*/ false, /*bWorldSpace*/ true, /*bUpdateNavigation*/ false);
		}
	};
	for (int32 k = 0; k < Bodies.Num(); ++k) Push(Bodies[k], BodyXf[k]);
	Push(Heads, HeadXf);
}

int32 ATownCrowdActor::FindShownNear(const FVector& Cm) const
{
	int32 Best = INDEX_NONE;
	double BestD = TNumericLimits<double>::Max();
	for (const FShown& S : Shown)
	{
		const double D = FVector::DistSquared(S.Feet, Cm);
		if (D < BestD) { BestD = D; Best = S.Resident; }
	}
	return Best;
}

int32 ATownCrowdActor::FindShownAdultNear(const FTownPopulation& Pop, const FVector& Cm) const
{
	int32 Best = INDEX_NONE;
	double BestD = TNumericLimits<double>::Max();
	for (const FShown& S : Shown)
	{
		if (!Pop.Residents.IsValidIndex(S.Resident) || Pop.Residents[S.Resident].Trade == ETownTrade::Child) continue;
		const double D = FVector::DistSquared(S.Feet, Cm);
		if (D < BestD) { BestD = D; Best = S.Resident; }
	}
	return Best;
}

FLinearColor ATownCrowdActor::GetTradeColor(ETownTrade Trade)
{
	return TradeColor(Trade);
}

bool ATownCrowdActor::GetShown(int32 Resident, FVector& OutFeet, float& OutYaw) const
{
	for (const FShown& S : Shown)
	{
		if (S.Resident != Resident) continue;
		OutFeet = S.Feet;
		OutYaw = S.Yaw;
		return true;
	}
	return false;
}

FString ATownCrowdActor::DescribeStats() const
{
	const FTownCrowdStats& S = Stats;
	FString Acts;
	for (int32 k = 0; k < UE_ARRAY_COUNT(S.Gestures); ++k)
	{
		if (S.Gestures[k] > 0) Acts += FString::Printf(TEXT("%s%s %d"), Acts.IsEmpty() ? TEXT("") : TEXT(", "), TownGesture::Name((ETownGesture)k), S.Gestures[k]);
	}
	return FString::Printf(TEXT("%d affiches (%d marchent dont %d en retard, %d attendent leur itineraire) | %d candidats, %d actifs (releve %.2f ms) | itineraires : %d en cache, %d calcules (%d sans rue), %.2f ms en moyenne, %.2f ms au pire | image %.3f ms en moyenne, %.3f ms au pire | vitesse a l'ecran %.2f / %.2f / %.2f m/s (min / moy / max) | sauts : %d (%.1f m au plus) | animes : %d (le plus proche a %.0f m) | image du jeu %.1f ms | reactions : %d en cours, %d caches derriere une porte (depuis le debut : %d abrites, %d en fuite, %d gardes en alerte) | joueur : le plus proche a %.2f m | gestes : %s ; %d regardent quelqu'un, %d saluts au joueur"),
		S.Shown, S.Walking, S.LateWalkers, S.WaitingRoute, S.Candidates, S.Active, S.RefreshMs,
		S.RoutesCached, S.RoutesBuilt, S.RoutesFailed, S.RoutesBuilt > 0 ? S.RouteMsTotal / S.RoutesBuilt : 0.0, S.RouteMsMax,
		S.FrameMsAvg, S.FrameMsMax, S.SpeedMin, S.SpeedAvg, S.SpeedMax, S.Jumps, S.JumpMaxCm / 100.f, S.Animated, S.NearestM, S.GameFrameMs,
		S.Reacting, S.Indoors, S.Sheltered, S.Fled, S.Alerted, S.NearPlayerM, *Acts, S.Looking, S.Waved);
}
