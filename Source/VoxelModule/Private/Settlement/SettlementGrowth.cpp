#include "Settlement/SettlementGrowth.h"

#include "UObject/Class.h"
#include "HAL/PlatformTime.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

int32 FSettlementGrowthSim::CapacityOf(const FBuildingDesc& B, int32 PersonsPerHousehold)
{
	// Un foyer par etage dans les maisons de ville (location des etages), une famille elargie a la ferme.
	switch (B.Type)
	{
	case EBuildingType::House:
	case EBuildingType::Tavern:
	case EBuildingType::Workshop:
		return FMath::Max(B.Floors, 1) * PersonsPerHousehold;
	case EBuildingType::Farm:
		return PersonsPerHousehold + 2;      // valets, vieux parents
	case EBuildingType::Mill:
		return 4;                            // le meunier et les siens
	case EBuildingType::Keep:
		return 20;                           // garnison et maisonnee du seigneur
	case EBuildingType::Church:
		return 2;                            // le cure et son clerc
	default:
		return 0;
	}
}

void FSettlementGrowthSim::Init(const FSettlementPlan& Plan, const FSettlementGrowthParams& Params)
{
	P = Params;
	Sites.Reset();
	Day = 0;

	TMap<int32, int32> SlotBySiteId;
	for (int32 i = 0; i < Plan.Sites.Num(); ++i)
	{
		const FSettlementSite& Site = Plan.Sites[i];
		FSiteGrowth S;
		S.SiteIndex = i;
		S.SiteId = Site.Id;
		S.Type = Site.Type;
		S.bUrban = IsUrbanSettlement(Site.Type);
		S.bWalled = Site.bFortified && S.bUrban;   // meme regle que le generateur (BuildSite)

		// Prosperite : l'eau (moulins, commerce), le nombre de routes (carrefour) et les grandes routes.
		int32 NumRoads = 0;
		bool bMajor = false;
		for (const FRoadPath& Rd : Plan.Roads)
		{
			if (Rd.SiteA == Site.Id || Rd.SiteB == Site.Id)
			{
				++NumRoads;
				bMajor |= Rd.bMajor;
			}
		}
		S.Prosperity = FMath::Clamp(300 + FMath::RoundToInt(300.f * Site.Water) + 100 * FMath::Min(NumRoads, 3) + (bMajor ? 100 : 0), 0, 1000);

		SlotBySiteId.Add(Site.Id, Sites.Num());
		Sites.Add(MoveTemp(S));
	}

	for (const FBuildingDesc& B : Plan.Buildings)
	{
		if (const int32* Slot = SlotBySiteId.Find(B.SettlementId))
		{
			Sites[*Slot].CapacityDone += CapacityOf(B, P.PersonsPerHousehold);
		}
	}
	for (int32 l = 0; l < Plan.GrowthLots.Num(); ++l)
	{
		const FGrowthLot& L = Plan.GrowthLots[l];
		const int32* Slot = SlotBySiteId.Find(L.SiteId);
		if (Slot && L.Kind < GrowthLotKind::Count)
		{
			Sites[*Slot].Lots[L.Kind].Add(l);   // GrowthLots est deja trie : l'ordre est la priorite
		}
	}
	for (FSiteGrowth& S : Sites)
	{
		// En milliemes de personne : Capacite x occupation (pour mille) donne directement des milliemes.
		S.PopMilli = (int64)S.CapacityDone * (int64)P.InitialOccupancyPerMille;
	}
	bInit = true;
}

int32 FSettlementGrowthSim::MigrationPerMille(const FSiteGrowth& S) const
{
	int32 Base = 0;
	switch (S.Type)
	{
	case ESettlementType::Hamlet:  Base = P.MigrationHamletPerMille;  break;
	case ESettlementType::Village: Base = P.MigrationVillagePerMille; break;
	case ESettlementType::Town:    Base = P.MigrationTownPerMille;    break;
	case ESettlementType::City:    Base = P.MigrationCityPerMille;    break;
	default:                       Base = P.MigrationCastlePerMille;  break;
	}
	// Prosperite 500 = la valeur de base, de x0,5 (0) a x1,5 (1000). Un site prospere attire plus, et se vide moins.
	return (Base >= 0) ? Base * (500 + S.Prosperity) / 1000 : Base * (1500 - S.Prosperity) / 1000;
}

int32 FSettlementGrowthSim::MaxBuildsPerYear(ESettlementType T) const
{
	switch (T)
	{
	case ESettlementType::Hamlet:  return P.MaxBuildsPerYearHamlet;
	case ESettlementType::Village: return P.MaxBuildsPerYearVillage;
	case ESettlementType::Town:    return P.MaxBuildsPerYearTown;
	case ESettlementType::City:    return P.MaxBuildsPerYearCity;
	default:                       return P.MaxBuildsPerYearCastle;
	}
}

int32 FSettlementGrowthSim::MaxProjects(ESettlementType T) const
{
	switch (T)
	{
	case ESettlementType::Hamlet:  return P.MaxProjectsHamlet;
	case ESettlementType::Village: return P.MaxProjectsVillage;
	case ESettlementType::Town:    return P.MaxProjectsTown;
	case ESettlementType::City:    return P.MaxProjectsCity;
	default:                       return P.MaxProjectsCastle;
	}
}

int32 FSettlementGrowthSim::StageDays(uint8 Stage) const
{
	switch (Stage)
	{
	case BuildStages::Foundations: return FMath::Max(P.FoundationDays, 1);
	case BuildStages::GroundFloor: return FMath::Max(P.GroundFloorDays, 1);
	default:                       return FMath::Max(P.WallsAndRoofDays, 1);
	}
}

uint8 FSettlementGrowthSim::NextStage(uint8 Stage)
{
	switch (Stage)
	{
	case BuildStages::Foundations: return BuildStages::GroundFloor;
	case BuildStages::GroundFloor: return BuildStages::Walls;
	default:                       return BuildStages::Done;
	}
}

void FSettlementGrowthSim::GrowPopulation(FSiteGrowth& S, int32 Days) const
{
	const int64 Cap = FMath::Max<int64>((int64)S.CapacityDone + S.CapacityPlanned, 1);
	const int64 OccupancyPerMille = S.PopMilli / Cap;   // PopMilli = personnes x 1000 : le quotient est deja en pour mille

	int32 Rate = MigrationPerMille(S);
	if (OccupancyPerMille < P.OvercrowdingStopPerMille)
	{
		Rate += P.NaturalGrowthPerMille;
	}
	else
	{
		// Entassement : la natalite ne compense plus les epidemies, et on part ailleurs.
		Rate = FMath::Min(Rate, 0) - 2;
	}

	// delta = Pop x Rate / 1000 par an, soit Pop x Rate x Days / 365 000. Le reste est garde pour le jour suivant.
	S.GrowthRemainder += S.PopMilli * (int64)Rate * (int64)Days;
	const int64 Delta = S.GrowthRemainder / 365000;
	S.GrowthRemainder -= Delta * 365000;
	S.PopMilli = FMath::Max<int64>(S.PopMilli + Delta, 0);
}

bool FSettlementGrowthSim::NeedsHousing(const FSiteGrowth& S) const
{
	// Personnes x 1000 > places x seuil (pour mille)  <=>  occupation > seuil.
	return S.PopMilli > (int64)(S.CapacityDone + S.CapacityPlanned) * (int64)P.BuildTriggerPerMille;
}

bool FSettlementGrowthSim::IsInProject(const FSiteGrowth& S, int32 BuildingId) const
{
	return S.Projects.ContainsByPredicate([BuildingId](const FGrowthProject& Pr) { return Pr.BuildingId == BuildingId; });
}

bool FSettlementGrowthSim::PickLot(const FSettlementPlan& Plan, FSiteGrowth& S, uint8 Kind, FBuildingDesc& OutDesc) const
{
	TArray<int32>& List = S.Lots[Kind];
	while (S.Cursor[Kind] < List.Num())
	{
		const int32 LotIndex = List[S.Cursor[Kind]++];   // un lot essaye est consomme, qu'il serve ou non
		if (!Plan.GrowthLots.IsValidIndex(LotIndex)) continue;
		const FGrowthLot& L = Plan.GrowthLots[LotIndex];
		// Les lots se chevauchent (plusieurs facons de decouper un meme jardin) : le premier batit, les autres tombent ici.
		if (!Plan.IsFootprintFree(L.Desc, 0)) continue;   // emprise tournee ou non (phase 5)
		OutDesc = L.Desc;
		OutDesc.Id = 0;
		return true;
	}
	return false;
}

bool FSettlementGrowthSim::PickSurelevation(const FSettlementPlan& Plan, const FSiteGrowth& S, FBuildingDesc& OutDesc) const
{
	// La maison la plus centrale qui peut encore prendre un etage. Egalite : le plus petit Id.
	int32 Best = INDEX_NONE;
	for (int32 i = 0; i < Plan.Buildings.Num(); ++i)
	{
		const FBuildingDesc& B = Plan.Buildings[i];
		if (B.SettlementId != S.SiteId || B.BuildStage != BuildStages::Done) continue;
		if (B.Type != EBuildingType::House && B.Type != EBuildingType::Workshop && B.Type != EBuildingType::Tavern) continue;
		if (B.Floors >= P.MaxFloors || B.Centrality < P.SurelevationMinCentrality) continue;
		if (IsInProject(S, B.Id)) continue;
		if (Best == INDEX_NONE)
		{
			Best = i;
			continue;
		}
		const FBuildingDesc& C = Plan.Buildings[Best];
		if (B.Centrality > C.Centrality || (B.Centrality == C.Centrality && B.Id < C.Id))
		{
			Best = i;
		}
	}
	if (Best == INDEX_NONE)
	{
		return false;
	}
	OutDesc = Plan.Buildings[Best];
	OutDesc.Floors += 1;   // l'identite est deja attribuee : AssignIdentity ne touchera plus aux etages
	return true;
}

bool FSettlementGrowthSim::PickNext(const FSettlementPlan& Plan, FSiteGrowth& S, FBuildingDesc& OutDesc, bool& bOutSurelevation) const
{
	bOutSurelevation = false;

	// 1) On comble d'abord les dents creuses a l'abri des murs : c'est la que tout le monde veut habiter.
	if (PickLot(Plan, S, GrowthLotKind::IntraMuros, OutDesc))
	{
		return true;
	}
	// 2) Ville close et pleine : les riches surelevent au centre (1 chantier sur 3), les autres partent en faubourg.
	if (S.bWalled && S.bUrban && (S.SurelevationTurn++ % 3) == 0 && PickSurelevation(Plan, S, OutDesc))
	{
		bOutSurelevation = true;
		return true;
	}
	// 3) Jardins du site hors enceinte, puis faubourg ou village-rue le long des routes.
	if (PickLot(Plan, S, GrowthLotKind::Open, OutDesc) || PickLot(Plan, S, GrowthLotKind::RoadSide, OutDesc))
	{
		return true;
	}
	// 4) Plus aucun terrain : une ville monte en hauteur.
	if (S.bUrban && PickSurelevation(Plan, S, OutDesc))
	{
		bOutSurelevation = true;
		return true;
	}
	return false;
}

// =====================================================================
//  Phase 6 : histoire acceleree
// =====================================================================

void FSettlementGrowthSim::RunHistory(FSettlementPlan& Plan)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Settlement_RunHistory);
	if (!bInit)
	{
		return;
	}
	const double T0 = FPlatformTime::Seconds();
	const int32 BuildingsBefore = Plan.Buildings.Num();
	int32 Surelevations = 0;

	for (int32 Year = 0; Year < P.HistoryYears; ++Year)
	{
		for (FSiteGrowth& S : Sites)   // ordre fixe : deterministe
		{
			GrowPopulation(S, 365);
			const int32 MaxBuilds = MaxBuildsPerYear(S.Type);
			for (int32 Built = 0; Built < MaxBuilds && NeedsHousing(S); ++Built)
			{
				FBuildingDesc D;
				bool bSur = false;
				if (!PickNext(Plan, S, D, bSur))
				{
					break;   // plus de place : la population s'entasse (et sa croissance s'arretera)
				}
				D.BuildStage = BuildStages::Done;   // en histoire, on ne voit que le resultat
				if (bSur)
				{
					if (Plan.UpdateBuilding(D))
					{
						S.CapacityDone += P.PersonsPerHousehold;
						++S.SurelevationsTotal;
						++Surelevations;
					}
				}
				else
				{
					// AddBuilding attribue l'identite (centralite, richesse, etages) au moment de batir.
					Plan.AddBuilding(D);
					S.CapacityDone += CapacityOf(Plan.Buildings.Last(), P.PersonsPerHousehold);
					++S.BuiltTotal;
				}
			}
		}
	}

	int32 PopTotal = 0;
	for (const FSiteGrowth& S : Sites) PopTotal += S.Population();
	UE_LOG(LogTemp, Log, TEXT("SETTLEMENT | phase 6 : %d ans d'histoire, %d maisons baties, %d surelevations, %d habitants, somme %08x, %.1f ms"),
		P.HistoryYears, Plan.Buildings.Num() - BuildingsBefore, Surelevations, PopTotal, Plan.ComputeChecksum(),
		(FPlatformTime::Seconds() - T0) * 1000.0);
}

// =====================================================================
//  Phase 7 : temps reel (serveur)
// =====================================================================

void FSettlementGrowthSim::StepDay(const FSettlementPlan& Plan, TArray<FGrowthRequest>& OutRequests)
{
	OutRequests.Reset();
	if (!bInit)
	{
		return;
	}
	++Day;

	for (int32 s = 0; s < Sites.Num(); ++s)
	{
		FSiteGrowth& S = Sites[s];
		GrowPopulation(S, 1);

		// 1) Les chantiers avancent.
		for (int32 i = S.Projects.Num() - 1; i >= 0; --i)
		{
			FGrowthProject& Pr = S.Projects[i];
			if (--Pr.DaysLeft > 0) continue;

			const int32 Index = Plan.FindBuildingIndex(Pr.BuildingId);
			if (Index == INDEX_NONE)
			{
				// Le batiment a disparu (retire du plan) : chantier abandonne.
				S.CapacityPlanned -= Pr.Capacity;
				S.Projects.RemoveAt(i);
				continue;
			}
			FBuildingDesc D = Plan.Buildings[Index];
			const uint8 Next = NextStage(Pr.Stage);
			D.BuildStage = Next;

			FGrowthRequest R;
			R.Op = EGrowthRequestOp::Update;
			R.SiteSlot = s;
			R.Desc = D;
			R.bSurelevation = Pr.bSurelevation;
			OutRequests.Add(R);

			if (Next == BuildStages::Done)
			{
				S.CapacityPlanned -= Pr.Capacity;
				S.CapacityDone += Pr.Capacity;
				if (Pr.bSurelevation) ++S.SurelevationsTotal; else ++S.BuiltTotal;
				S.Projects.RemoveAt(i);
			}
			else
			{
				Pr.Stage = Next;
				Pr.DaysLeft = StageDays(Next);
			}
		}

		// 2) Au plus un nouveau chantier par semaine et par site (les sites ne decident pas tous le meme jour).
		if (((Day + s) % 7) != 0) continue;
		if (S.Projects.Num() >= MaxProjects(S.Type) || !NeedsHousing(S)) continue;

		FBuildingDesc D;
		bool bSur = false;
		if (!PickNext(Plan, S, D, bSur)) continue;

		FGrowthRequest R;
		R.SiteSlot = s;
		R.bSurelevation = bSur;
		if (bSur)
		{
			// On retire le toit, on monte un etage : la maison reste en "murs" le temps des travaux.
			D.BuildStage = BuildStages::Walls;
			R.Op = EGrowthRequestOp::Update;
			R.Desc = D;
			OutRequests.Add(R);

			FGrowthProject Pr;
			Pr.BuildingId = D.Id;
			Pr.Stage = BuildStages::Walls;
			Pr.DaysLeft = StageDays(BuildStages::Walls);
			Pr.Capacity = P.PersonsPerHousehold;
			Pr.bSurelevation = true;
			S.Projects.Add(Pr);
			S.CapacityPlanned += Pr.Capacity;
		}
		else
		{
			D.BuildStage = BuildStages::Foundations;
			R.Op = EGrowthRequestOp::Add;
			R.Desc = D;
			OutRequests.Add(R);   // le chantier sera cree dans OnAddResult, avec l'Id donne par le serveur
		}
	}
}

void FSettlementGrowthSim::OnAddResult(const FSettlementPlan& Plan, const FGrowthRequest& Request, int32 NewBuildingId)
{
	if (!Sites.IsValidIndex(Request.SiteSlot) || NewBuildingId <= 0)
	{
		return;   // refuse (emprise prise entre-temps) : le lot est perdu, un autre sera choisi la semaine prochaine
	}
	FSiteGrowth& S = Sites[Request.SiteSlot];
	const int32 Index = Plan.FindBuildingIndex(NewBuildingId);
	// L'identite (etages) n'est connue qu'apres l'ajout : on lit la capacite sur le batiment reel.
	const int32 Cap = (Index != INDEX_NONE) ? CapacityOf(Plan.Buildings[Index], P.PersonsPerHousehold)
		: CapacityOf(Request.Desc, P.PersonsPerHousehold);

	FGrowthProject Pr;
	Pr.BuildingId = NewBuildingId;
	Pr.Stage = BuildStages::Foundations;
	Pr.DaysLeft = StageDays(BuildStages::Foundations);
	Pr.Capacity = Cap;
	S.Projects.Add(Pr);
	S.CapacityPlanned += Cap;
}

void FSettlementGrowthSim::GetConstructionSites(const FSettlementPlan& Plan, TArray<FIntVector>& OutCentersVox) const
{
	OutCentersVox.Reset();
	for (const FSiteGrowth& S : Sites)
	{
		for (const FGrowthProject& Pr : S.Projects)
		{
			const int32 Index = Plan.FindBuildingIndex(Pr.BuildingId);
			if (Index == INDEX_NONE) continue;
			const FBuildingDesc& B = Plan.Buildings[Index];
			const FIntPoint C = BuildingCenterXY(B);   // centre monde, meme pour une emprise tournee
			OutCentersVox.Add(FIntVector(C.X, C.Y, B.BaseZ));
		}
	}
}

void FSettlementGrowthSim::DebugLog(const FSettlementPlan& Plan) const
{
	UE_LOG(LogTemp, Log, TEXT("SETTLEMENT | croissance, jour %lld"), Day);
	for (const FSiteGrowth& S : Sites)
	{
		const int64 Cap = FMath::Max<int64>((int64)S.CapacityDone + S.CapacityPlanned, 1);
		UE_LOG(LogTemp, Log, TEXT("  site #%d %-28s pop %6d / places %6d (+%d en chantier) occupation %4lld pm | prosperite %d, migration %+d pm | chantiers %d | baties %d, surelevations %d | lots restants %d/%d/%d"),
			S.SiteId, *UEnum::GetValueAsString(S.Type), S.Population(), S.CapacityDone, S.CapacityPlanned, S.PopMilli / Cap,
			S.Prosperity, MigrationPerMille(S), S.Projects.Num(), S.BuiltTotal, S.SurelevationsTotal,
			S.Lots[0].Num() - S.Cursor[0], S.Lots[1].Num() - S.Cursor[1], S.Lots[2].Num() - S.Cursor[2]);
	}
	(void)Plan;
}

// =====================================================================
//  Sauvegarde
// =====================================================================

bool FSettlementGrowthSim::SerializeState(FArchive& Ar)
{
	if (!bInit)
	{
		return false;
	}

	int32 Version = 1;
	Ar << Version;
	if (Version != 1)
	{
		Ar.SetError();
		return false;
	}

	int64 SavedDay = Day;
	Ar << SavedDay;
	int32 NumSites = Sites.Num();
	Ar << NumSites;
	if (Ar.IsError() || NumSites != Sites.Num())
	{
		Ar.SetError();   // un autre plan de base (autre nombre de sites) : rien a reprendre
		return false;
	}

	// A l'ecriture on lit les vrais sites ; a la lecture on remplit une COPIE, validee avant d'etre gardee.
	TArray<FSiteGrowth> Loaded;
	TArray<FSiteGrowth>* Target = &Sites;
	if (Ar.IsLoading())
	{
		Loaded = Sites;
		Target = &Loaded;
	}

	for (FSiteGrowth& S : *Target)
	{
		int32 SiteId = S.SiteId;
		Ar << SiteId;
		if (SiteId != S.SiteId)
		{
			Ar.SetError();
			return false;
		}
		Ar << S.PopMilli;
		Ar << S.GrowthRemainder;
		Ar << S.CapacityDone;
		Ar << S.CapacityPlanned;
		for (int32 k = 0; k < GrowthLotKind::Count; ++k)
		{
			Ar << S.Cursor[k];
			// Les listes de lots viennent d'Init : un curseur au-dela trahit un autre plan de base.
			if (S.Cursor[k] < 0 || S.Cursor[k] > S.Lots[k].Num())
			{
				Ar.SetError();
				return false;
			}
		}
		Ar << S.SurelevationTurn;
		Ar << S.BuiltTotal;
		Ar << S.SurelevationsTotal;

		int32 NumProjects = S.Projects.Num();
		Ar << NumProjects;
		if (NumProjects < 0 || NumProjects > 100000)
		{
			Ar.SetError();
			return false;
		}
		if (Ar.IsLoading())
		{
			S.Projects.SetNum(NumProjects);
		}
		for (FGrowthProject& Pr : S.Projects)
		{
			Ar << Pr.BuildingId;
			Ar << Pr.Stage;
			Ar << Pr.DaysLeft;
			Ar << Pr.Capacity;
			uint8 bSur = Pr.bSurelevation ? 1 : 0;
			Ar << bSur;
			Pr.bSurelevation = (bSur != 0);
		}
		if (Ar.IsError())
		{
			return false;
		}
	}

	if (Ar.IsLoading())
	{
		Sites = MoveTemp(Loaded);
		Day = SavedDay;
	}
	return !Ar.IsError();
}
