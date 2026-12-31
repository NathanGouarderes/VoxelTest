#include "Sim/SimBond.h"
#include "Sim/SimWorld.h"
#include "Sim/SimEmotion.h"
#include "Sim/SimArchive.h"
#include "Random/SimSeed.h"
#include "Algo/BinarySearch.h"

DEFINE_LOG_CATEGORY_STATIC(LogSimBond, Log, All);

namespace
{
	constexpr FSimTime BondMinute = 60;

	bool BondOn(const FSimWorld& World) { return World.Bond.bEnabled && World.bDailyLifeEnabled; }

	// Position dans Population : par l'adresse si le dossier en fait partie, sinon par l'index des Id.
	int32 BondPopIndex(const FSimWorld& World, const FNpcRecord& R)
	{
		const FNpcRecord* Base = World.Population.GetData();
		if (&R >= Base && &R < Base + World.Population.Num()) { return (int32)(&R - Base); }
		const int32* Found = World.IndexById.Find(R.Identity.Id.Value);
		return Found ? *Found : INDEX_NONE;
	}

	int32 BondPopIndexOf(const FSimWorld& World, FNpcId Id)
	{
		const int32* Found = World.IndexById.Find(Id.Value);
		return Found ? *Found : INDEX_NONE;
	}

	const TArray<FSimLinkRef>* BondLinksOf(const FSimWorld& World, int32 PopIndex)
	{
		return World.LinksOfIndex.IsValidIndex(PopIndex) ? &World.LinksOfIndex[PopIndex] : nullptr;
	}

	bool BondIsLink(const FOpinionModifier& M) { return M.Reason == EOpinionReason::SharedTime && M.BaseValue != 0; }

	// Une activite ou l'on peut se rencontrer, et ce que la rencontre y vaut.
	bool BondShareable(ENpcActivity Type)
	{
		return Type == ENpcActivity::Relax || Type == ENpcActivity::Visit || Type == ENpcActivity::Work || Type == ENpcActivity::Ceremony || Type == ENpcActivity::Assembly || Type == ENpcActivity::Feast;
	}

	bool BondIsField(const FSimWorld& World, FLocationId Location)
	{
		const int32 L = (int32)Location.Value - 1;
		const FSimLocation* Loc = World.Locations.IsValidIndex(L) ? &World.Locations[L] : nullptr;
		return Loc && Loc->Kind == ELocationKind::Workplace && World.ParcelByLocation.IsValidIndex(L) && World.ParcelByLocation[L] != INDEX_NONE;
	}

	int32 BondGain(const FSimWorld& World, ENpcActivity TypeA, ENpcActivity TypeB, FLocationId Location)
	{
		const FBondRules& B = World.Bond;
		if (TypeA == ENpcActivity::Visit || TypeB == ENpcActivity::Visit) { return B.GainVisit; }
		if (TypeA == ENpcActivity::Relax || TypeB == ENpcActivity::Relax) { return B.GainRelax; }
		if (TypeA == ENpcActivity::Ceremony || TypeB == ENpcActivity::Ceremony || TypeA == ENpcActivity::Assembly || TypeB == ENpcActivity::Assembly || TypeA == ENpcActivity::Feast || TypeB == ENpcActivity::Feast) { return B.GainRelax; }
		return BondIsField(World, Location) ? B.GainField : B.GainWork;
	}

	// Il est en train de faire, a ce lieu, une activite ou l'on se rencontre.
	bool BondIsThere(const FNpcRecord& R, FLocationId Location, FSimTime Now)
	{
		const FNpcActivity& A = R.State.Activity;
		return IsSimulatedNpc(R) && A.Location == Location && BondShareable(A.Type) && A.End > Now;
	}

	uint64 BondPairKey(FNpcId A, FNpcId B)
	{
		return A.Value < B.Value ? MakeOpinionPairKey(A, B) : MakeOpinionPairKey(B, A);
	}

	FSimRandom BondRng(const FSimWorld& World, uint64 A, uint64 B, uint64 C)
	{
		uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Bond), A);
		return FSimRandom(SimSeed::Combine(SimSeed::Combine(Key, B), C));
	}

	// --- Compteurs du jour (sauvegardes, tries) ---
	int32 BondCountToday(const FSimWorld& World, FNpcId Id)
	{
		const int32 At = Algo::LowerBoundBy(World.EncountersToday, Id.Value, [](const FSimEncounterCount& C) { return C.Npc.Value; });
		return World.EncountersToday.IsValidIndex(At) && World.EncountersToday[At].Npc == Id ? World.EncountersToday[At].All() : 0;
	}

	int32 BondCrossingsToday(const FSimWorld& World, FNpcId Id)
	{
		const int32 At = Algo::LowerBoundBy(World.EncountersToday, Id.Value, [](const FSimEncounterCount& C) { return C.Npc.Value; });
		return World.EncountersToday.IsValidIndex(At) && World.EncountersToday[At].Npc == Id ? World.EncountersToday[At].Crossings() : 0;
	}

	void BondCountUp(FSimWorld& World, FNpcId Id, bool bCrossing = false)
	{
		const uint8 One = bCrossing ? 17 : 1;
		const int32 At = Algo::LowerBoundBy(World.EncountersToday, Id.Value, [](const FSimEncounterCount& C) { return C.Npc.Value; });
		if (World.EncountersToday.IsValidIndex(At) && World.EncountersToday[At].Npc == Id) { World.EncountersToday[At].Count += One; return; }
		FSimEncounterCount C;
		C.Npc = Id;
		C.Count = One;
		World.EncountersToday.Insert(C, At);
	}

	bool BondMetToday(const FSimWorld& World, FNpcId A, FNpcId B)
	{
		const uint64 Key = BondPairKey(A, B);
		const int32 At = Algo::LowerBound(World.PairsMetToday, Key);
		return World.PairsMetToday.IsValidIndex(At) && World.PairsMetToday[At] == Key;
	}

	void BondMarkMet(FSimWorld& World, FNpcId A, FNpcId B)
	{
		const uint64 Key = BondPairKey(A, B);
		const int32 At = Algo::LowerBound(World.PairsMetToday, Key);
		if (!(World.PairsMetToday.IsValidIndex(At) && World.PairsMetToday[At] == Key)) { World.PairsMetToday.Insert(Key, At); }
	}

	// --- Occupants d'un lieu : derive, trie par Id, nettoye a la lecture ---
	// Le nettoyage garde exactement ceux qui y sont encore : la liste lue ne depend donc pas d'un chargement entre-temps.
	TArray<FSimOccupant>* BondOccupants(FSimWorld& World, FLocationId Location)
	{
		const int32 L = (int32)Location.Value - 1;
		if (L < 0) { return nullptr; }
		if (World.OccupantsOfLocation.Num() < World.Locations.Num()) { World.OccupantsOfLocation.SetNum(World.Locations.Num()); }
		return World.OccupantsOfLocation.IsValidIndex(L) ? &World.OccupantsOfLocation[L] : nullptr;
	}

	// Inscrit dans la liste d'un lieu ? LA MEME regle a l'inscription, au nettoyage et au chargement : la liste ne depend
	// que de l'instant present. (Phase 10C : le chargement ajoutait ceux qui travaillent chez eux, et le monde relu divergeait.)
	bool BondIsListed(const FNpcRecord& R, FLocationId Location, FSimTime Now)
	{
		return BondIsThere(R, Location, Now) && BondShareable(R.State.Activity.Type) && !(R.State.Activity.Type == ENpcActivity::Work && Location == R.State.Home);
	}

	void BondPrune(FSimWorld& World, TArray<FSimOccupant>& List, FLocationId Location)
	{
		const FSimTime Now = World.Now;
		List.RemoveAll([&World, Location, Now](const FSimOccupant& O)
			{
				return !World.Population.IsValidIndex(O.Index) || !BondIsListed(World.Population[O.Index], Location, Now);
			});
	}

	void BondInsertSorted(TArray<FSimOccupant>& List, FNpcId Id, int32 Index)
	{
		const int32 At = Algo::LowerBoundBy(List, Id.Value, [](const FSimOccupant& X) { return X.Id.Value; });
		if (!(List.IsValidIndex(At) && List[At].Id == Id)) { List.Insert({ Id, Index }, At); }
	}

	// Le lien stocke de Holder vers Target (position dans Opinions), ou INDEX_NONE.
	int32 BondFindLink(const FSimWorld& World, int32 HolderIndex, FNpcId Target)
	{
		if (const TArray<FSimLinkRef>* Links = BondLinksOf(World, HolderIndex))
		{
			for (const FSimLinkRef& L : *Links)
			{
				if (World.Opinions[L.Opinion].Target == Target) { return L.Opinion; }
			}
		}
		return INDEX_NONE;
	}

	// Ses 4 liens les plus forts : valeur stockee a la derniere rencontre (donc la meme apres un chargement), puis plus petit Id.
	void BondRefreshClose(FSimWorld& World, int32 HolderIndex)
	{
		if (HolderIndex < 0) { return; }
		if (World.CloseOfIndex.Num() <= HolderIndex) { World.CloseOfIndex.SetNum(World.Population.Num()); }
		if (!World.CloseOfIndex.IsValidIndex(HolderIndex)) { return; }
		FSimCloseLinks& Close = World.CloseOfIndex[HolderIndex];
		Close = FSimCloseLinks();
		const TArray<FSimLinkRef>* Links = BondLinksOf(World, HolderIndex);
		if (!Links) { return; }
		int32 Num = 0;
		for (const FSimLinkRef& L : *Links)
		{
			const FOpinionModifier& M = World.Opinions[L.Opinion];
			// Insertion dans les 4 premiers, tries par (valeur decroissante, Id croissant).
			int32 At = Num;
			while (At > 0)
			{
				const FOpinionModifier& P = World.Opinions[Close.Link[At - 1].Opinion];
				const bool bBefore = M.BaseValue > P.BaseValue || (M.BaseValue == P.BaseValue && M.Target.Value < P.Target.Value);
				if (!bBefore) { break; }
				--At;
			}
			if (At >= FSimCloseLinks::Max) { continue; }
			for (int32 k = FMath::Min(Num, FSimCloseLinks::Max - 1); k > At; --k) { Close.Link[k] = Close.Link[k - 1]; }
			Close.Link[At] = L;
			Num = FMath::Min(Num + 1, FSimCloseLinks::Max);
		}
	}

	bool BondSameFamily(const FNpcRecord& A, const FNpcRecord& B)
	{
		const FNpcId IdA = A.Identity.Id, IdB = B.Identity.Id;
		return A.State.Home == B.State.Home || A.State.Spouse == IdB || B.State.Spouse == IdA
			|| A.Identity.Father == IdB || A.Identity.Mother == IdB || B.Identity.Father == IdA || B.Identity.Mother == IdA;
	}

	bool BondIsAdult(const FSimWorld& World, const FNpcRecord& R)
	{
		return IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= World.Bond.AdultAgeYears;
	}

	// Gain d'une rencontre, divise par deux si les deux se detestent deja (hors temps partage) : se croiser ne reconcilie pas.
	int32 BondAdjustedGain(const FSimWorld& World, FNpcId A, FNpcId B, int32 Gain)
	{
		const int32 Mutual = GetOpinionExcept(World, A, B, World.Now, EOpinionReason::SharedTime)
			+ GetOpinionExcept(World, B, A, World.Now, EOpinionReason::SharedTime);
		return Mutual < 0 ? Gain / 2 : Gain;
	}

	void BondMeet(FSimWorld& World, FNpcId A, FNpcId B, int32 Gain)
	{
		const FBondRules& R = World.Bond;
		const int32 G = BondAdjustedGain(World, A, B, Gain);
		if (G <= 0) { return; }
		const FSimTime Duration = (FSimTime)R.SharedTimeDays * SimTime::Day;
		MergeOpinion(World, A, B, EOpinionReason::SharedTime, G, R.SharedTimeCap, Duration);
		MergeOpinion(World, B, A, EOpinionReason::SharedTime, G, R.SharedTimeCap, Duration);
	}

	// --- Trajets en cours, par cellule ---
	struct FBondStep { FIntPoint Cell; FSimTime In; FSimTime Out; };
	// Le segment droit, coupe en pas de la taille d'une cellule ; les TripMaxCells premiers seulement.
	void BondTripSteps(const FSimWorld& World, const FNpcActivity& A, TArray<FBondStep, TInlineAllocator<8>>& Out)
	{
		const FSimLocation* From = FindLocation(World, A.From);
		const FSimLocation* To = FindLocation(World, A.Location);
		if (!From || !To || From == To || A.Arrive <= A.Start) { return; }
		const int32 Cell = FMath::Max(8, World.Bond.TripCellMeters);
		const int64 DX = To->PositionMeters.X - From->PositionMeters.X, DY = To->PositionMeters.Y - From->PositionMeters.Y;
		const int64 N = FMath::Max<int64>(1, FMath::DivideAndRoundUp<int64>(FMath::Max(FMath::Abs(DX), FMath::Abs(DY)), Cell));
		const FSimTime Total = A.Arrive - A.Start;
		auto Floor = [Cell](int64 V) { return (int32)(V >= 0 ? V / Cell : -((-V + Cell - 1) / Cell)); };
		for (int64 k = 0; k < FMath::Min<int64>(N, World.Bond.TripMaxCells); ++k)
		{
			// Le milieu du pas dit dans quelle cellule on est.
			Out.Add({ FIntPoint(Floor(From->PositionMeters.X + DX * (2 * k + 1) / (2 * N)), Floor(From->PositionMeters.Y + DY * (2 * k + 1) / (2 * N))),
				A.Start + Total * k / N, A.Start + Total * (k + 1) / N });
		}
	}

	bool BondTripAlive(const FSimWorld& World, const FSimTrip& T)
	{
		if (!World.Population.IsValidIndex(T.Index)) { return false; }
		const FNpcRecord& R = World.Population[T.Index];
		return IsSimulatedNpc(R) && R.State.Activity.Start == T.Start && R.State.Activity.Arrive > World.Now && R.State.Activity.Type != ENpcActivity::None;
	}

	void BondPruneTrips(const FSimWorld& World, TArray<FSimTrip>& List)
	{
		List.RemoveAll([&World](const FSimTrip& T) { return !BondTripAlive(World, T); });   // stable
	}

	void BondAddTrip(TArray<FSimTrip>& List, const FSimTrip& T)
	{
		int32 At = Algo::LowerBoundBy(List, T.Id.Value, [](const FSimTrip& X) { return X.Id.Value; });
		while (List.IsValidIndex(At) && List[At].Id == T.Id && List[At].In < T.In) { ++At; }
		List.Insert(T, At);
	}

	// Il part : qui croisera-t-il ? Un seul, celui qu'il connait le mieux, puis le plus petit Id.
	void BondCrossings(FSimWorld& World, const FNpcRecord& Me, int32 MyIndex)
	{
		const FBondRules& R = World.Bond;
		const FNpcActivity& A = Me.State.Activity;
		if (A.Arrive <= A.Start || A.From == A.Location) { return; }   // il reste sur place : le cas de loin le plus courant
		TArray<FBondStep, TInlineAllocator<8>> Steps;
		BondTripSteps(World, A, Steps);
		if (Steps.Num() == 0 || MyIndex == INDEX_NONE) { return; }
		const FNpcId MyId = Me.Identity.Id;
		const bool bLook = BondCountToday(World, MyId) < R.MaxEncountersPerDay && BondCrossingsToday(World, MyId) < R.MaxCrossingsPerDay;
		FNpcId Best;
		FSimTime BestWhen = 0;
		int32 BestLink = -1;
		FSimRandom Rng = BondRng(World, 4, MyId.Value, (uint64)World.Now);
		for (const FBondStep& S : Steps)
		{
			if (World.Corpses.Num() > 0) { CorpsesOnTrip(World, MyId, S.Cell, S.In); }   // phase 9
			TArray<FSimTrip>& List = World.TripsByCell.FindOrAdd(S.Cell);
			BondPruneTrips(World, List);
			if (bLook && List.Num() > 0)
			{
				const int32 From = (int32)Rng.RangeInt(0, List.Num() - 1);
				for (int32 k = 0; k < FMath::Min(R.TripMaxReads, List.Num()); ++k)
				{
					const FSimTrip& T = List[(From + k) % List.Num()];
					const FSimTime When = FMath::Max(S.In, T.In);
					if (T.Id == MyId || When >= FMath::Min(S.Out, T.Out) || When < World.Now) { continue; }
					if (World.Population[T.Index].State.Home == Me.State.Home || BondMetToday(World, MyId, T.Id)
						|| BondCountToday(World, T.Id) >= R.MaxEncountersPerDay || BondCrossingsToday(World, T.Id) >= R.MaxCrossingsPerDay) { continue; }
					const int32 P = BondFindLink(World, MyIndex, T.Id);
					const int32 Link = P != INDEX_NONE ? FMath::Max(0, RoundedOpinionValue(World.Opinions[P], World.Now)) : 0;
					if (Link > BestLink || (Link == BestLink && T.Id.Value < Best.Value)) { Best = T.Id; BestWhen = When; BestLink = Link; }
				}
			}
			BondAddTrip(List, { MyId, MyIndex, A.Start, S.In, S.Out });
		}
		if (!Best.IsValid()) { return; }
		ScheduleEvent(World, BestWhen, ESimEventType::Encounter, MyId, Best);
		BondCountUp(World, MyId, true);
		BondCountUp(World, Best, true);
		BondMarkMet(World, MyId, Best);
		++World.EncountersScheduled;
	}

	// --- Voisins : les 6 maisons les plus proches, par une grille ---
	void BondBuildNeighbours(FSimWorld& World)
	{
		const FBondRules& R = World.Bond;
		const int32 Cell = FMath::Max(8, R.NeighbourCellMeters);
		World.NeighboursOfLocation.Reset();
		World.NeighboursOfLocation.SetNum(World.Locations.Num());
		World.NeighboursBuiltFor = World.Locations.Num();
		TMap<FIntPoint, TArray<int32>> Grid;                       // recherches seulement, jamais parcouru
		auto CellOf = [Cell](const FIntVector& P) { return FIntPoint(FMath::FloorToInt((float)P.X / Cell), FMath::FloorToInt((float)P.Y / Cell)); };
		for (int32 i = 0; i < World.Locations.Num(); ++i)
		{
			if (World.Locations[i].Kind == ELocationKind::House) { Grid.FindOrAdd(CellOf(World.Locations[i].PositionMeters)).Add(i); }
		}
		struct FCand { int64 D2; uint32 Id; int32 Index; };
		TArray<FCand> Cands;
		for (int32 i = 0; i < World.Locations.Num(); ++i)
		{
			const FSimLocation& H = World.Locations[i];
			if (H.Kind != ELocationKind::House) { continue; }
			const FIntPoint C = CellOf(H.PositionMeters);
			Cands.Reset();
			for (int32 Ring = 0; Ring < 64; ++Ring)
			{
				for (int32 dy = -Ring; dy <= Ring; ++dy)
				{
					for (int32 dx = -Ring; dx <= Ring; ++dx)
					{
						if (FMath::Max(FMath::Abs(dx), FMath::Abs(dy)) != Ring) { continue; }
						const TArray<int32>* In = Grid.Find(FIntPoint(C.X + dx, C.Y + dy));
						if (!In) { continue; }
						for (const int32 j : *In)
						{
							if (j == i) { continue; }
							const FIntVector D = World.Locations[j].PositionMeters - H.PositionMeters;
							Cands.Add({ (int64)D.X * D.X + (int64)D.Y * D.Y, World.Locations[j].Id.Value, j });
						}
					}
				}
				if (Cands.Num() >= R.NeighbourCount)
				{
					Cands.Sort([](const FCand& A, const FCand& B) { return A.D2 != B.D2 ? A.D2 < B.D2 : A.Id < B.Id; });
					const int64 Reach = (int64)Ring * Cell;              // tout ce qui reste est au moins a cette distance
					if (Cands[R.NeighbourCount - 1].D2 <= Reach * Reach) { break; }
				}
			}
			Cands.Sort([](const FCand& A, const FCand& B) { return A.D2 != B.D2 ? A.D2 < B.D2 : A.Id < B.Id; });
			TArray<int32>& Out = World.NeighboursOfLocation[i];
			for (int32 k = 0; k < FMath::Min(R.NeighbourCount, Cands.Num()); ++k) { Out.Add(Cands[k].Index); }
		}
	}

	// Adultes simules de chaque maison (position de lieu -> Id), dans l'ordre de Population.
	void BondAdultsByHouse(const FSimWorld& World, TArray<TArray<FNpcId>>& Out)
	{
		Out.Reset();
		Out.SetNum(World.Locations.Num());
		for (const FNpcRecord& R : World.Population)
		{
			const int32 L = (int32)R.State.Home.Value - 1;
			if (Out.IsValidIndex(L) && BondIsAdult(World, R)) { Out[L].Add(R.Identity.Id); }
		}
	}
}

// =====================================================================
//  Opinions fusionnees
// =====================================================================
int32 RoundedOpinionValue(const FOpinionModifier& M, FSimTime Now)
{
	if (M.Duration == 0) { return M.BaseValue; }
	const FSimTime Elapsed = Now - M.Start;
	if (Elapsed < 0 || Elapsed >= M.Duration) { return 0; }
	// Arrondi au plus proche : avec une troncature, 10 devient 9 des le lendemain et +1 par jour ne progresserait jamais.
	const int64 Abs = FMath::Abs((int64)M.BaseValue);
	const int64 V = (Abs * (M.Duration - Elapsed) + M.Duration / 2) / M.Duration;
	return (int32)(M.BaseValue < 0 ? -V : V);
}

int32 SharedTimeOf(const FSimWorld& World, FNpcId Holder, FNpcId Target)
{
	const int32 P = BondFindLink(World, BondPopIndexOf(World, Holder), Target);
	return P != INDEX_NONE && !World.Opinions[P].IsExpired(World.Now) ? World.Opinions[P].ValueAt(World.Now) : 0;
}

int32 CountLinks(const FSimWorld& World, FNpcId Holder)
{
	const TArray<FSimLinkRef>* Links = BondLinksOf(World, BondPopIndexOf(World, Holder));
	return Links ? Links->Num() : 0;
}

void MergeOpinion(FSimWorld& World, FNpcId Holder, FNpcId Target, EOpinionReason Reason, int32 Delta, int32 Cap, FSimTime Duration)
{
	if (!Holder.IsValid() || !Target.IsValid() || Holder == Target) { return; }
	const FSimTime Now = World.Now;
	const bool bLink = Reason == EOpinionReason::SharedTime;
	const int32 HolderIndex = BondPopIndexOf(World, Holder);

	// 1. La ligne existante (meme paire, meme raison) : on la met a jour sur place.
	int32 Existing = INDEX_NONE;
	if (bLink) { Existing = BondFindLink(World, HolderIndex, Target); }
	else if (const TArray<int32>* Positions = World.OpinionsByPair.Find(MakeOpinionPairKey(Holder, Target)))
	{
		for (const int32 P : *Positions) { if (World.Opinions.IsValidIndex(P) && World.Opinions[P].Reason == Reason) { Existing = P; } }
	}
	if (Existing != INDEX_NONE)
	{
		FOpinionModifier& M = World.Opinions[Existing];
		const int32 New = FMath::Clamp(RoundedOpinionValue(M, Now) + Delta, -Cap, Cap), Old = M.BaseValue;
		M.BaseValue = (int16)New;
		M.Start = Now;
		M.Duration = FMath::Max<FSimTime>(0, Duration);
		if (bLink && New == 0 && World.LinksOfIndex.IsValidIndex(HolderIndex))
		{
			World.LinksOfIndex[HolderIndex].RemoveAll([Existing](const FSimLinkRef& L) { return L.Opinion == Existing; });   // stable
		}
		if (bLink && (New != Old || New == 0)) { BondRefreshClose(World, HolderIndex); }   // le classement ne lit que BaseValue
		return;
	}
	const int32 Value = FMath::Clamp(Delta, -Cap, Cap);
	if (Value == 0) { return; }

	// 2. Un nouveau lien : au-dela du plafond, le plus faible sort (a egalite, le plus grand Id).
	if (bLink && HolderIndex != INDEX_NONE)
	{
		if (World.LinksOfIndex.Num() <= HolderIndex) { World.LinksOfIndex.SetNum(World.Population.Num()); }
		TArray<FSimLinkRef>& Links = World.LinksOfIndex[HolderIndex];
		if (Links.Num() >= World.Bond.MaxLinks)
		{
			int32 Weakest = INDEX_NONE, WeakValue = MAX_int32;
			uint32 WeakId = 0;
			for (int32 k = 0; k < Links.Num(); ++k)
			{
				const FOpinionModifier& M = World.Opinions[Links[k].Opinion];
				const int32 V = RoundedOpinionValue(M, Now);
				if (V < WeakValue || (V == WeakValue && M.Target.Value > WeakId)) { Weakest = k; WeakValue = V; WeakId = M.Target.Value; }
			}
			if (Weakest == INDEX_NONE || Value < WeakValue || (Value == WeakValue && Target.Value > WeakId)) { return; }   // le nouveau est le plus faible
			FOpinionModifier& Out = World.Opinions[Links[Weakest].Opinion];
			Out.BaseValue = 0;                                      // marque : expire, le menage annuel l'enlevera
			Out.Start = 0;
			Out.Duration = 1;
			Links.RemoveAt(Weakest);
		}
	}
	FOpinionModifier M;
	M.Holder = Holder;
	M.Target = Target;
	M.Reason = Reason;
	M.BaseValue = (int16)Value;
	M.Start = Now;
	M.Duration = FMath::Max<FSimTime>(0, Duration);
	const int32 Position = World.Opinions.Add(M);
	World.OpinionsByPair.FindOrAdd(MakeOpinionPairKey(Holder, Target)).Add(Position);
	if (bLink && World.LinksOfIndex.IsValidIndex(HolderIndex))
	{
		World.LinksOfIndex[HolderIndex].Add({ Position, BondPopIndexOf(World, Target) });
		BondRefreshClose(World, HolderIndex);
	}
}

// =====================================================================
//  Amitie
// =====================================================================
int32 MaxFriendsFor(int32 S)
{
	S = FMath::Clamp(S, -100, 100);
	return FMath::Clamp(5 + S * FMath::Abs(S) * 5 / 10000, 2, 10);
}

void FriendCandidates(const FSimWorld& World, FNpcId Id, TArray<FNpcId>& Out)
{
	Out.Reset();
	const int32 Index = BondPopIndexOf(World, Id);
	const TArray<FSimLinkRef>* Links = BondLinksOf(World, Index);
	if (!Links || Links->Num() == 0) { return; }
	const FNpcRecord& Me = World.Population[Index];
	struct FC { int32 Opinion; uint32 Id; };
	TArray<FC, TInlineAllocator<16>> C;
	for (const FSimLinkRef& L : *Links)
	{
		const FNpcId T = World.Opinions[L.Opinion].Target;
		const FNpcRecord* Other = World.Population.IsValidIndex(L.Target) ? &World.Population[L.Target] : nullptr;
		if (!Other || !IsSimulatedNpc(*Other) || BondSameFamily(Me, *Other)) { continue; }
		const int32 Op = GetOpinion(World, Id, T, World.Now);
		if (Op >= World.Bond.FriendOpinion) { C.Add({ Op, T.Value }); }
	}
	C.Sort([](const FC& A, const FC& B) { return A.Opinion != B.Opinion ? A.Opinion > B.Opinion : A.Id < B.Id; });
	const int32 Max = MaxFriendsFor(PersonalityAt(World, Me, EPersonalityAxis::Sociability));
	for (int32 k = 0; k < FMath::Min(Max, C.Num()); ++k) { Out.Add(FNpcId(C[k].Id)); }
}

bool AreFriends(const FSimWorld& World, FNpcId A, FNpcId B)
{
	if (A == B) { return false; }
	TArray<FNpcId> ListA, ListB;
	FriendCandidates(World, A, ListA);
	if (!ListA.Contains(B)) { return false; }
	FriendCandidates(World, B, ListB);
	return ListB.Contains(A);
}

void FriendsOf(const FSimWorld& World, FNpcId Id, TArray<FNpcId>& Out)
{
	TArray<FNpcId> Mine, Theirs;
	FriendCandidates(World, Id, Mine);
	Out.Reset();
	for (const FNpcId Other : Mine)
	{
		FriendCandidates(World, Other, Theirs);
		if (Theirs.Contains(Id)) { Out.Add(Other); }
	}
}

// =====================================================================
//  Branchements
// =====================================================================
bool IsSharingPlace(const FNpcRecord& R, FLocationId Location, FSimTime Now) { return BondIsListed(R, Location, Now); }
bool IsInPlace(const FNpcRecord& R, FLocationId Location, FSimTime Now)
{
	const FNpcActivity& A = R.State.Activity;
	return IsSimulatedNpc(R) && A.Type != ENpcActivity::None && A.Location == Location && A.Arrive <= Now;
}

void TidyOccupants(FSimWorld& World, FLocationId Place)
{
	const int32 L = (int32)Place.Value - 1;
	if (World.OccupantsOfLocation.IsValidIndex(L)) { BondPrune(World, World.OccupantsOfLocation[L], Place); }
}

void RebuildBondLinks(FSimWorld& World)
{
	World.LinksOfIndex.Reset();
	World.LinksOfIndex.SetNum(World.Population.Num());
	for (int32 P = 0; P < World.Opinions.Num(); ++P)                // ordre du tableau = ordre des ajouts
	{
		const FOpinionModifier& M = World.Opinions[P];
		if (!BondIsLink(M)) { continue; }
		const int32 Index = BondPopIndexOf(World, M.Holder);
		if (World.LinksOfIndex.IsValidIndex(Index)) { World.LinksOfIndex[Index].Add({ P, BondPopIndexOf(World, M.Target) }); }
	}
	World.CloseOfIndex.Reset();
	World.CloseOfIndex.SetNum(World.Population.Num());
	for (int32 i = 0; i < World.Population.Num(); ++i) { BondRefreshClose(World, i); }
}

void RebuildBondDerived(FSimWorld& World)
{
	RebuildBondLinks(World);
	World.OccupantsOfLocation.Reset();
	World.OccupantsOfLocation.SetNum(World.Locations.Num());
	World.RelaxUntil.Reset();
	World.RelaxUntil.SetNumZeroed(World.Population.Num());
	World.RelaxMaxEnd = 0;
	for (int32 i = 0; i < World.Population.Num(); ++i)              // ordre de Population, puis tri par Id
	{
		const FNpcRecord& R = World.Population[i];
		const FNpcActivity& A = R.State.Activity;
		const int32 L = (int32)A.Location.Value - 1;
		if (World.OccupantsOfLocation.IsValidIndex(L) && World.Bond.MaxScan > 0 && BondOn(World) && BondIsListed(R, A.Location, World.Now)) { World.OccupantsOfLocation[L].Add({ R.Identity.Id, i }); }
		if (A.Type == ENpcActivity::Relax && A.Location == World.RelaxLocation) { World.RelaxUntil[i] = A.End; World.RelaxMaxEnd = FMath::Max(World.RelaxMaxEnd, A.End); }
	}
	for (TArray<FSimOccupant>& List : World.OccupantsOfLocation) { List.Sort([](const FSimOccupant& A, const FSimOccupant& B) { return A.Id.Value < B.Id.Value; }); }
	World.TripsByCell.Reset();
	if (World.Bond.bCrossings && BondOn(World))
	{
		for (int32 i = 0; i < World.Population.Num(); ++i)          // les trajets en cours : la meme liste triee qu'avant la sauvegarde
		{
			const FNpcRecord& R = World.Population[i];
			if (!IsSimulatedNpc(R) || R.State.Activity.Type == ENpcActivity::None || R.State.Activity.Arrive <= World.Now) { continue; }
			TArray<FBondStep, TInlineAllocator<8>> Steps;
			BondTripSteps(World, R.State.Activity, Steps);
			for (const FBondStep& S : Steps) { BondAddTrip(World.TripsByCell.FindOrAdd(S.Cell), { R.Identity.Id, i, R.State.Activity.Start, S.In, S.Out }); }
		}
	}
	BondBuildNeighbours(World);
}

void BondOnDailyLifeEnabled(FSimWorld& World)
{
	if (!BondOn(World)) { return; }
	RebuildBondDerived(World);
	const FBondRules& R = World.Bond;

	// Collegues : par lieu de travail (hors champs : on y travaille en famille, et les voisins suffisent).
	TArray<FLocationId> WorkplaceOfJob;
	for (const FSimLocation& L : World.Locations)
	{
		const int32 J = (int32)L.Job.Value;
		if (L.Kind != ELocationKind::Workplace || J <= 0) { continue; }
		if (WorkplaceOfJob.Num() <= J) { WorkplaceOfJob.SetNum(J + 1); }
		if (!WorkplaceOfJob[J].IsValid()) { WorkplaceOfJob[J] = L.Id; }
	}
	TArray<TArray<FNpcId>> Workers;
	Workers.SetNum(World.Locations.Num());
	TArray<int32> WorkIndexOf;
	WorkIndexOf.Init(INDEX_NONE, World.Population.Num());
	for (int32 i = 0; i < World.Population.Num(); ++i)
	{
		const FNpcRecord& P = World.Population[i];
		const int32 J = (int32)P.State.Job.Value;
		if (!BondIsAdult(World, P) || !WorkplaceOfJob.IsValidIndex(J) || !WorkplaceOfJob[J].IsValid()) { continue; }
		const int32 L = (int32)WorkplaceOfJob[J].Value - 1;
		if (BondIsField(World, WorkplaceOfJob[J])) { continue; }
		Workers[L].Add(P.Identity.Id);
		WorkIndexOf[i] = L;
	}
	TArray<TArray<FNpcId>> Adults;
	BondAdultsByHouse(World, Adults);

	const FSimTime Duration = (FSimTime)R.SharedTimeDays * SimTime::Day;
	TArray<FNpcId> Cands;
	for (int32 i = 0; i < World.Population.Num(); ++i)
	{
		const FNpcRecord& P = World.Population[i];
		if (!BondIsAdult(World, P)) { continue; }
		const FNpcId Me = P.Identity.Id;
		Cands.Reset();
		const int32 H = (int32)P.State.Home.Value - 1;
		if (World.NeighboursOfLocation.IsValidIndex(H))
		{
			for (const int32 N : World.NeighboursOfLocation[H]) { Cands.Append(Adults[N]); }
		}
		if (WorkIndexOf[i] != INDEX_NONE)
		{
			for (const FNpcId W : Workers[WorkIndexOf[i]])
			{
				const FNpcRecord* O = World.FindNpc(W);
				if (W != Me && O && O->State.Home != P.State.Home) { Cands.Add(W); }
			}
		}
		Cands.Sort([](FNpcId A, FNpcId B) { return A.Value < B.Value; });
		for (int32 k = Cands.Num() - 1; k > 0; --k) { if (Cands[k] == Cands[k - 1]) { Cands.RemoveAt(k); } }
		if (Cands.Num() == 0) { continue; }
		FSimRandom Rng = BondRng(World, 1, Me.Value, (uint64)World.Now);
		const int32 Want = FMath::Min(Cands.Num(), (int32)Rng.RangeInt(R.SeedLinksMin, R.SeedLinksMax));
		for (int32 k = 0; k < Want; ++k)                             // tirage sans remise
		{
			const int32 Pick = k + (int32)Rng.RangeInt(0, Cands.Num() - 1 - k);
			Cands.Swap(k, Pick);
			if (SharedTimeOf(World, Me, Cands[k]) > 0) { continue; }   // deja lie par l'autre : on ne double pas
			MergeOpinion(World, Me, Cands[k], EOpinionReason::SharedTime, R.SeedLinkValue, R.SharedTimeCap, Duration);
			MergeOpinion(World, Cands[k], Me, EOpinionReason::SharedTime, R.SeedLinkValue, R.SharedTimeCap, Duration);
		}
	}
}

void BondOnActivityStart(FSimWorld& World, FNpcRecord& Me)
{
	if (!BondOn(World)) { return; }
	const FNpcActivity& A = Me.State.Activity;
	const int32 MyIndex = BondPopIndex(World, Me);
	if (World.RelaxUntil.Num() < World.Population.Num()) { World.RelaxUntil.SetNumZeroed(World.Population.Num()); }
	if (World.RelaxUntil.IsValidIndex(MyIndex))
	{
		// Seulement une indication : la lecture verifie l'activite (une interruption ne passe pas par ici).
		const bool bRelax = A.Type == ENpcActivity::Relax && A.Location == World.RelaxLocation;
		if (bRelax || World.RelaxUntil[MyIndex] != 0) { World.RelaxUntil[MyIndex] = bRelax ? A.End : 0; }
		if (bRelax) { World.RelaxMaxEnd = FMath::Max(World.RelaxMaxEnd, A.End); }
	}
	if (World.Bond.bCrossings) { BondCrossings(World, Me, MyIndex); }
	if (!BondShareable(A.Type) || !A.Location.IsValid() || World.Bond.MaxScan <= 0) { return; }
	// Cuisiner chez soi : on n'y croise que les siens (exclus) ; inutile de tenir la liste des occupants d'une maison.
	if (A.Type == ENpcActivity::Work && A.Location == Me.State.Home) { return; }
	TArray<FSimOccupant>* List = BondOccupants(World, A.Location);
	if (!List) { return; }
	BondPrune(World, *List, A.Location);
	const FBondRules& R = World.Bond;
	const FNpcId MyId = Me.Identity.Id;
	const int32 Num = List->Num();                                  // ceux qui y sont deja (lui pas encore inscrit)
	BondInsertSorted(*List, MyId, MyIndex);
	if (Num == 0 || BondCountToday(World, MyId) >= R.MaxEncountersPerDay) { return; }

	// Lire au plus MaxScan occupants, a partir d'une position tiree a cle, en boucle.
	FSimRandom Rng = BondRng(World, 2, MyId.Value, (uint64)World.Now);
	const int32 Start = (int32)Rng.RangeInt(0, FMath::Max(0, List->Num() - 1));
	const FSimTime Delay = (FSimTime)R.EncounterDelayMinutes * BondMinute;
	struct FPick { FNpcId Id; FSimTime When; int32 Weight; };
	TArray<FPick, TInlineAllocator<8>> Picks;
	for (int32 k = 0; k < FMath::Min(R.MaxScan, List->Num()); ++k)
	{
		const FSimOccupant& Occ = (*List)[(Start + k) % List->Num()];
		const FNpcId Other = Occ.Id;
		if (Other == MyId) { continue; }
		const FNpcRecord* O = World.Population.IsValidIndex(Occ.Index) ? &World.Population[Occ.Index] : nullptr;
		if (!O || O->State.Home == Me.State.Home || BondMetToday(World, MyId, Other) || BondCountToday(World, Other) >= R.MaxEncountersPerDay) { continue; }
		const FSimTime When = FMath::Max(A.Arrive, O->State.Activity.Arrive) + Delay;
		if (A.End < When + Delay || O->State.Activity.End < When + Delay) { continue; }
		const int32 P = BondFindLink(World, MyIndex, Other);
		const int32 Link = P != INDEX_NONE ? FMath::Max(0, RoundedOpinionValue(World.Opinions[P], World.Now)) : 0;
		Picks.Add({ Other, When, 1000 + R.WeightPerOpinion * Link });
	}
	for (int32 n = 0; n < R.MaxPicks && Picks.Num() > 0 && BondCountToday(World, MyId) < R.MaxEncountersPerDay; ++n)
	{
		int64 Total = 0;
		for (const FPick& P : Picks) { Total += P.Weight; }
		int64 Roll = Rng.RangeInt(0, Total - 1);
		int32 Chosen = 0;
		for (; Chosen < Picks.Num() - 1; ++Chosen) { Roll -= Picks[Chosen].Weight; if (Roll < 0) { break; } }
		const FPick P = Picks[Chosen];
		Picks.RemoveAt(Chosen);
		ScheduleEvent(World, P.When, ESimEventType::Encounter, MyId, P.Id);
		BondCountUp(World, MyId);
		BondCountUp(World, P.Id);
		BondMarkMet(World, MyId, P.Id);
		++World.EncountersScheduled;
	}
}

void ExecuteEncounter(FSimWorld& World, const FSimEvent& Event)
{
	if (!BondOn(World)) { return; }
	const FNpcRecord* A = World.FindNpc(Event.Primary);
	const FNpcRecord* B = World.FindNpc(Event.Secondary);
	if (!A || !B) { return; }
	const FLocationId Where = A->State.Activity.Location;
	if (World.Bond.bCrossings && IsSimulatedNpc(*A) && IsSimulatedNpc(*B) && A->State.Activity.Arrive > World.Now && B->State.Activity.Arrive > World.Now)
	{
		// En chemin tous les deux : encore pres l'un de l'autre ? (une interruption a pu les envoyer ailleurs)
		const FIntPoint D = NpcPositionMeters(World, *A, World.Now) - NpcPositionMeters(World, *B, World.Now);
		if (FMath::Max(FMath::Abs(D.X), FMath::Abs(D.Y)) > 2 * World.Bond.TripCellMeters) { return; }
		if (HealthAvoids(World, Event.Primary, Event.Secondary)) { return; }
		BondMeet(World, Event.Primary, Event.Secondary, World.Bond.GainCrossing);
		HealthOnEncounter(World, Event.Primary, Event.Secondary);
		TalkOnEncounter(World, Event.Primary, Event.Secondary, FLocationId());   // en chemin : une nouvelle au plus
		ConflictOnEncounter(World, Event.Primary, Event.Secondary, FLocationId());
		++World.EncountersMet;
		++World.CrossingsMet;
		return;
	}
	// Ils doivent y etre encore, arrives, et l'activite ne doit pas avoir ete interrompue.
	if (!BondIsThere(*A, Where, World.Now) || !BondIsThere(*B, Where, World.Now)) { return; }
	if (A->State.Activity.Arrive > World.Now || B->State.Activity.Arrive > World.Now) { return; }
	const int32 Gain = BondGain(World, A->State.Activity.Type, B->State.Activity.Type, Where);
	if (HealthAvoids(World, Event.Primary, Event.Secondary)) { return; }   // phase 8 : on evite celui que l'on voit malade
	BondMeet(World, Event.Primary, Event.Secondary, Gain);
	HealthOnEncounter(World, Event.Primary, Event.Secondary);
	TalkOnEncounter(World, Event.Primary, Event.Secondary, Where);
	ConflictOnEncounter(World, Event.Primary, Event.Secondary, Where);
	SocietyMeeting(World, Event.Primary, Event.Secondary);        // phase 11C : fonder, inviter
	++World.EncountersMet;
}

void BondVillageDay(FSimWorld& World)
{
	World.EncountersToday.Reset();
	World.PairsMetToday.Reset();
	if (!BondOn(World)) { return; }
	if (World.NeighboursBuiltFor != World.Locations.Num()) { BondBuildNeighbours(World); }
	// Les trajets finis sortent de toutes leurs cellules. Le parcours du TMap ne decide de rien : il ne fait qu'enlever.
	World.TripsLastNight = 0;
	for (auto It = World.TripsByCell.CreateIterator(); It; ++It)
	{
		BondPruneTrips(World, It.Value());
		World.TripsLastNight += It.Value().Num();
		if (It.Value().Num() == 0) { It.RemoveCurrent(); }
	}
	if (World.Bond.GainNeighbour <= 0) { return; }

	// Chaque foyer salue UN voisin : le numero (Jour + IdMaison) % 6. Un adulte de chaque cote, tire a cle.
	TArray<TArray<FNpcId>> Adults;
	BondAdultsByHouse(World, Adults);
	const int64 Day = World.Now / SimTime::Day;
	for (int32 h = 0; h < World.Locations.Num(); ++h)
	{
		if (Adults[h].Num() == 0 || !World.NeighboursOfLocation.IsValidIndex(h) || World.NeighboursOfLocation[h].Num() == 0) { continue; }
		const TArray<int32>& Near = World.NeighboursOfLocation[h];
		const int32 N = Near[(int32)((Day + World.Locations[h].Id.Value) % Near.Num())];
		if (Adults[N].Num() == 0) { continue; }
		FSimRandom Rng = BondRng(World, 3, World.Locations[h].Id.Value, (uint64)Day);
		const FNpcId Mine = Adults[h][(int32)Rng.RangeInt(0, Adults[h].Num() - 1)];
		const FNpcId Theirs = Adults[N][(int32)Rng.RangeInt(0, Adults[N].Num() - 1)];
		BondMeet(World, Mine, Theirs, World.Bond.GainNeighbour);
		Converse(World, Mine, Theirs, World.Talk.MaxItems);
		++World.NeighbourGreetings;
	}
	if (!World.Bond.bMeals) { return; }
	// Le repas du soir : une paire du foyer se parle, a tour de role.
	for (int32 h = 0; h < World.Locations.Num(); ++h)
	{
		const int32 N = Adults[h].Num();
		if (N < 2) { continue; }
		int32 Pair = (int32)((Day + World.Locations[h].Id.Value) % (N * (N - 1) / 2));
		int32 First = 0;
		while (Pair >= N - 1 - First) { Pair -= N - 1 - First; ++First; }
		BondMeet(World, Adults[h][First], Adults[h][First + 1 + Pair], World.Bond.GainMeal);
		Converse(World, Adults[h][First], Adults[h][First + 1 + Pair], World.Talk.MaxItems, Adults[h]);   // toute la table entend
		++World.FamilyMeals;
	}
}

void BondShareTime(FSimWorld& World, FNpcId A, FNpcId B, int32 Gain) { if (BondOn(World)) { BondMeet(World, A, B, Gain); } }

int32 CountTrips(const FSimWorld& World)
{
	int32 N = 0;
	for (const TPair<FIntPoint, TArray<FSimTrip>>& Cell : World.TripsByCell) { N += Cell.Value.Num(); }   // une somme : l'ordre ne compte pas
	return N;
}

// =====================================================================
//  Ce que les liens changent dans les choix
// =====================================================================
int32 BondRelaxPerMille(const FSimWorld& World, const FNpcRecord& Me)
{
	if (!BondOn(World) || !World.RelaxLocation.IsValid() || World.Bond.TavernFriendBonus <= 0) { return 1000; }
	const int32 L = (int32)World.RelaxLocation.Value - 1;
	// Filtre rapide, jamais faux dans le mauvais sens : apres la plus tardive des fins de soiree, personne n'y boit.
	if (World.RelaxMaxEnd <= World.Now || !World.Locations.IsValidIndex(L) || World.Locations[L].Occupants <= 0) { return 1000; }
	const int32 MyIndex = BondPopIndex(World, Me);
	if (!World.CloseOfIndex.IsValidIndex(MyIndex)) { return 1000; }
	const FSimCloseLinks& Close = World.CloseOfIndex[MyIndex];
	const FBondRules& R = World.Bond;
	const FSimTime Now = World.Now;
	int32 Bonus = 0;
	for (const FSimLinkRef& Link : Close.Link)
	{
		if (Link.Opinion == INDEX_NONE) { break; }
		// RelaxUntil n'est qu'un filtre rapide : on confirme sur l'activite elle-meme.
		if (!World.RelaxUntil.IsValidIndex(Link.Target) || World.RelaxUntil[Link.Target] <= Now) { continue; }
		const FNpcRecord& O = World.Population[Link.Target];
		if (O.State.Activity.Type != ENpcActivity::Relax || !BondIsThere(O, World.RelaxLocation, Now)) { continue; }
		if (World.Opinions[Link.Opinion].ValueAt(Now) < R.TavernFriendLink) { continue; }
		Bonus = FMath::Min(R.TavernFriendMax, Bonus + R.TavernFriendBonus);
	}
	return 1000 + Bonus;
}

int32 BondHelpPerMille(const FSimWorld& World, const FNpcRecord& Me, FLocationId OwnerHome)
{
	if (!BondOn(World) || !OwnerHome.IsValid()) { return 1000; }
	const TArray<FSimLinkRef>* Links = BondLinksOf(World, BondPopIndex(World, Me));
	if (!Links) { return 1000; }
	// Le lien le plus fort avec quelqu'un de ce foyer (le temps partage : la famille a deja ses propres raisons d'aider).
	int32 Best = 0;
	for (const FSimLinkRef& Link : *Links)
	{
		if (World.Population.IsValidIndex(Link.Target) && World.Population[Link.Target].State.Home == OwnerHome)
		{
			Best = FMath::Max(Best, World.Opinions[Link.Opinion].ValueAt(World.Now));
		}
	}
	const FBondRules& R = World.Bond;
	return FMath::Clamp((1000 + R.HelpPerOpinion * Best) * ContemptPerMille(World, Me, OwnerHome) / 1000, R.HelpMin, R.HelpMax);
}

// =====================================================================
//  Debug
// =====================================================================
FString DescribeBonds(const FSimWorld& World)
{
	int32 Adults = 0, Links = 0, WithLink = 0, Live = 0;
	int32 MaxHist[11] = {}, FriendHist[11] = {};
	int32 FriendPairs = 0;
	TArray<FNpcId> Friends;
	for (int32 i = 0; i < World.Population.Num(); ++i)
	{
		const FNpcRecord& R = World.Population[i];
		if (!BondIsAdult(World, R)) { continue; }
		++Adults;
		const TArray<FSimLinkRef>* L = BondLinksOf(World, i);
		const int32 N = L ? L->Num() : 0;
		Links += N;
		WithLink += N > 0 ? 1 : 0;
		if (L) { for (const FSimLinkRef& K : *L) { Live += World.Opinions[K.Opinion].IsExpired(World.Now) ? 0 : 1; } }
		++MaxHist[MaxFriendsFor(PersonalityAt(World, R, EPersonalityAxis::Sociability))];
		FriendsOf(World, R.Identity.Id, Friends);
		++FriendHist[FMath::Min(10, Friends.Num())];
		FriendPairs += Friends.Num();
	}
	int64 Index = 0;
	for (const TArray<FSimLinkRef>& L : World.LinksOfIndex) { Index += 16 + (int64)L.Max() * sizeof(FSimLinkRef); }
	for (const TArray<FSimOccupant>& L : World.OccupantsOfLocation) { Index += 16 + (int64)L.Max() * sizeof(FSimOccupant); }
	Index += (int64)World.RelaxUntil.Max() * sizeof(FSimTime);
	Index += (int64)World.CloseOfIndex.Max() * sizeof(FSimCloseLinks);
	for (const TArray<int32>& L : World.NeighboursOfLocation) { Index += 16 + (int64)L.Max() * sizeof(int32); }
	FString Text = FString::Printf(TEXT("Liens : %d adultes, %d avec au moins un lien, %d liens (%d encore vivants), %.1f par adulte ; %d amities (paires)\n"),
		Adults, WithLink, Links, Live, Adults > 0 ? (double)Links / Adults : 0.0, FriendPairs / 2);
	Text += TEXT("  Amis au plus (selon la sociabilite) :");
	for (int32 k = 2; k <= 10; ++k) { Text += FString::Printf(TEXT(" %d:%d"), k, MaxHist[k]); }
	Text += TEXT("\n  Amis reels :");
	for (int32 k = 0; k <= 10; ++k) { Text += FString::Printf(TEXT(" %d:%d"), k, FriendHist[k]); }
	Text += FString::Printf(TEXT("\n  Rencontres : %lld programmees, %lld faites, %lld voisins salues ; aujourd'hui %d compteurs, %d paires"),
		(long long)World.EncountersScheduled, (long long)World.EncountersMet, (long long)World.NeighbourGreetings, World.EncountersToday.Num(), World.PairsMetToday.Num());
	Text += FString::Printf(TEXT("\n  Dont %lld croisements en chemin ; %lld repas en famille ; %d trajets encore inscrits cette nuit, dans %d cellules"),
		(long long)World.CrossingsMet, (long long)World.FamilyMeals, World.TripsLastNight, World.TripsByCell.Num());
	Text += FString::Printf(TEXT("\n  Octets : opinions %d x %d ; index derives %lld (%.1f par adulte)"),
		World.Opinions.Num(), (int32)sizeof(FOpinionModifier), Index, Adults > 0 ? (double)Index / Adults : 0.0);
	return Text;
}

FString FormatBondSheet(const FSimWorld& World, FNpcId Id)
{
	const FNpcRecord* R = World.FindNpc(Id);
	if (!R) { return TEXT("  Liens : inconnu"); }
	FString Text = FString::Printf(TEXT("  Liens (amis au plus %d) :"), MaxFriendsFor(PersonalityAt(World, *R, EPersonalityAxis::Sociability)));
	if (const TArray<FSimLinkRef>* Links = BondLinksOf(World, BondPopIndexOf(World, Id)))
	{
		for (const FSimLinkRef& L : *Links)
		{
			const FOpinionModifier& M = World.Opinions[L.Opinion];
			Text += FString::Printf(TEXT(" %u (temps %d, opinion %+d%s)"), M.Target.Value, M.ValueAt(World.Now), GetOpinion(World, Id, M.Target, World.Now),
				AreFriends(World, Id, M.Target) ? TEXT(", ami") : TEXT(""));
		}
	}
	return Text;
}

FArchive& operator<<(FArchive& Ar, FSimEncounterCount& C)
{
	Ar << C.Npc;
	Ar << C.Count;
	return Ar;
}
