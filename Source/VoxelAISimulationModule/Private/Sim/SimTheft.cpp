#include "Sim/SimTheft.h"
#include "Sim/SimWorld.h"
#include "Sim/SimConflict.h"
#include "Sim/SimCrimeTruth.h"          // permis : ce fichier EXECUTE les actes
#include "Sim/SimBond.h"
#include "Sim/SimEmotion.h"
#include "Sim/SimFarm.h"
#include "Sim/SimFire.h"
#include "Sim/SimTenure.h"
#include "Sim/SimUtility.h"
#include "Sim/SimArchive.h"
#include "Sim/SimCalendar.h"
#include "Random/SimSeed.h"
#include "Algo/BinarySearch.h"

// Phase 9A : voler et saccager. Noms prefixes "Thf".
namespace
{
	constexpr int32 ThfOne = 1000;
	int32 ThfToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }

	int32 ThfDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
	{
		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Conflict), 200 + Use);
		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
		return (int32)Rng.RangeInt(0, Max);
	}

	bool ThfIsField(const FSimWorld& World, FLocationId Where)
	{
		const FSimParcel* P = FindParcel(World, Where);
		return P && P->Home != Where;
	}

	// Une sole mure dont personne n'a encore rien rentre : la seule que l'on puisse couper sans fausser les comptes.
	int32 ThfRipeSole(const FSimWorld& World, const FSimParcel& P, bool bGreenToo)
	{
		int32 Best = INDEX_NONE, BestKg = 0;
		for (int32 s = 0; s < UE_ARRAY_COUNT(P.Soles); ++s)
		{
			const FSimSole& S = P.Soles[s];
			const EFarmStep Step = World.Farm.Year[S.Stage].Step;
			if (S.Crop == ECrop::None || S.Done != 0 || !(Step == EFarmStep::Harvest || (bGreenToo && Step == EFarmStep::Weed))) { continue; }
			const int32 Kg = SoleYieldKg(World.Farm, P, s);
			if (Kg > BestKg) { BestKg = Kg; Best = s; }
		}
		return Best;
	}

	// Coupe une part de ce qui est debout ; renvoie les kilos en moins. Le Ledger ne connait pas encore ce grain : il n'a jamais ete rentre.
	int32 ThfCut(FSimWorld& World, FSimParcel& P, int32 Sole, int32 PerMille)
	{
		const int32 Before = SoleYieldKg(World.Farm, P, Sole);
		P.Soles[Sole].Sown = (uint16)((int32)P.Soles[Sole].Sown * (ThfOne - FMath::Clamp(PerMille, 0, ThfOne)) / ThfOne);
		return FMath::Max(0, Before - SoleYieldKg(World.Farm, P, Sole));
	}

	FSimParcel* ThfParcel(FSimWorld& World, FLocationId Where) { return const_cast<FSimParcel*>(FindParcel(World, Where)); }

	// Quelqu'un de la maison y est, et ne dort pas ?
	FNpcId ThfSomeoneHome(const FSimWorld& World, FLocationId Where, FNpcId Thief, int32& OutSleepers)
	{
		OutSleepers = 0;
		FNpcId Awake;
		// Tout le monde, dormeurs compris. La liste des rencontres ne les contient pas : avant la phase 10C, toute maison endormie paraissait vide.
		for (const FNpcRecord& X : World.Population)
		{
			if (X.Identity.Id == Thief || !IsInPlace(X, Where, World.Now) || X.GetAgeYears(World.Now) < 7) { continue; }
			if (X.State.Activity.Type == ENpcActivity::Sleep) { ++OutSleepers; continue; }
			if (!Awake.IsValid() || X.Identity.Id.Value < Awake.Value) { Awake = X.Identity.Id; }
		}
		return Awake;
	}

	void ThfLoot(FSimWorld& World, FNpcId Holder, FLocationId From, FName Good, int32 Quantity)
	{
		FSimLoot L;
		L.Holder = Holder;
		L.From = From;
		L.Day = ThfToday(World);
		L.Quantity = Quantity;
		L.Good = Good;
		World.Loot.Insert(L, Algo::UpperBoundBy(World.Loot, Holder.Value, [](const FSimLoot& X) { return X.Holder.Value; }));
	}

	// Ce que le chef du foyer pourra constater. Decide ici, dit au matin.
	void ThfMissing(FSimWorld& World, FLocationId Home, FNpcId Head, FName Good, int32 Taken, int32 Before, bool bBroken)
	{
		const FNpcRecord* H = World.FindNpc(Head);
		if (!H || !TheftNoticed(Taken, Before, PersonalityAt(World, *H, EPersonalityAxis::Discipline))) { ++World.TheftStats.Unnoticed; return; }
		++World.TheftStats.Noticed;
		FSimMissing M;
		M.Home = Home;
		M.Day = ThfToday(World);
		M.Quantity = Taken;
		M.Good = Good;
		M.bBroken = bBroken ? 1 : 0;
		World.Missing.Add(M);
	}

	void ThfRecord(FSimWorld& World, ECrimeKind Kind, EGrievanceCause Cause, FNpcId Author, FNpcId Victim, FLocationId Where, FName Good, int32 Amount)
	{
		FSimCrime C;
		C.Author = Author;
		C.Victim = Victim;
		C.Where = Where;
		C.Amount = Amount;
		C.Good = Good;
		C.Kind = (uint8)Kind;
		C.Cause = (uint8)Cause;
		FCrimeTruth::Record(World, C);
	}

	FName ThfGoodName(const FSimLocation& L, FGoodIndex Good)
	{
		for (const FSimStockLine& S : L.Stock) { if (S.GoodIndex == Good) { return S.Good; } }
		return FName();
	}
}

static void ThfComplain(FSimWorld& World, EFactType Fact, FNpcId Victim, FLocationId Where, int32 Day, int32 Value, bool bGrave, int32 PerMille)
{
	const FSimLocation* L = FindLocation(World, Where);
	if (L) { Complain(World, Fact, Victim, Victim, Where, FIntPoint(L->PositionMeters.X, L->PositionMeters.Y), Day, Value, bGrave, PerMille); }
}

bool TheftNoticed(int32 Taken, int32 StockBefore, int32 Discipline)
{
	if (Taken <= 0 || StockBefore <= 0) { return false; }
	return (int64)Taken * ThfOne >= (int64)(100 - Discipline / 2) * StockBefore;
}

int32 TheftMoral(const FTheftRules& Rules, int32 Honour, int32 Faith, int32 PastThefts, bool bHungry, bool bChildHungry)
{
	int32 Moral = ThfOne * (FMath::Clamp(Honour, 0, 100) + FMath::Clamp(Faith, 0, 100)) / 200;
	Moral = Moral * (ThfOne - FMath::Min(Rules.HabitMax, Rules.HabitPerTheft * PastThefts)) / ThfOne;
	return bChildHungry ? Moral / 3 : bHungry ? Moral / 2 : Moral;
}

void AddTheftOptions(const FSimWorld& World, const FNpcRecord& R, const FHomeFood& Food, FActivityOptions& Options)
{
	using namespace SimUtility;
	const FTheftRules& T = World.Conflict.Theft;
	if (!ConflictOn(World) || !World.Eco.IsReady() || R.GetAgeYears(World.Now) < T.MinAge) { return; }
	const bool bHungry = R.State.HungryDays >= 1 || Food.DaysLeft < T.HungryBelowDays;
	const int32 Honour = ValueAt(World, R, ESimValue::Honour);
	const bool bGreedy = !bHungry && ValueAt(World, R, ESimValue::Money) >= T.GreedMoney && Honour <= T.GreedHonour
		&& ThfDraw(World, 1, R.Identity.Id.Value, (uint64)ThfToday(World)) < T.GreedPerMille;
	if (!bHungry && !bGreedy) { return; }                        // sans motif, l'option n'existe pas
	if (ThfToday(World) - FCrimeTruth::ThiefLastDay(World, R.Identity.Id) < T.WaitDays) { return; }   // il se souvient de ce qu'il a fait
	const int32 h = (int32)R.State.Home.Value - 1;
	const int32 Me = (int32)(&R - World.Population.GetData());
	if (!World.NeighboursOfLocation.IsValidIndex(h) || !World.Population.IsValidIndex(Me)) { return; }

	// Six maisons au plus, parmi celles qu'il connait. Il CROIT savoir s'il y a quelqu'un : il se trompe parfois.
	const bool bNight = Daylight(World.Now) < 300;
	FLocationId Where;
	int32 BestPull = 0;
	int32 Reads = 0;
	auto Look = [&](int32 L)
	{
		if (Reads >= T.Homes || L == h || !World.Locations.IsValidIndex(L) || World.Locations[L].Kind != ELocationKind::House || World.Locations[L].Mouths == 0) { return; }
		++Reads;
		const FSimLocation& Home = World.Locations[L];
		// La nuit, un champ mur : personne n'y dort.
		const FSimParcel* P = bNight && bHungry ? FindParcel(World, Home.Id) : nullptr;
		if (P && ThfRipeSole(World, *P, false) != INDEX_NONE && P->Place.IsValid())
		{
			if (700 > BestPull) { BestPull = 700; Where = P->Place; }
			return;
		}
		int32 Worth = 0;
		if (bHungry)
		{
			int32 Kg = 0;
			for (const FGoodIndex F : World.Eco.Foods) { Kg += SimStock::Count(Home, F) / FMath::Max(1, World.Economy.PortionsPerKg); }
			for (int32 c = 1; c < (int32)ECrop::Count; ++c) { Kg += SimStock::Count(Home, World.Eco.Crop[c]); }
			Worth = Ramp(Kg, 0, 200);                            // un tas de grain se voit
		}
		else { Worth = Ramp((int32)FMath::Clamp<int64>(Home.Money, 0, 100000), 0, 400); }
		int32 Sleepers = 0;
		const bool bAwake = ThfSomeoneHome(World, Home.Id, R.Identity.Id, Sleepers).IsValid();
		const bool bWrong = ThfDraw(World, 2, SimSeed::Combine(R.Identity.Id.Value, Home.Id.Value), (uint64)ThfToday(World)) < T.WrongPerMille;
		if (bAwake != bWrong) { return; }                        // on y veille, croit-il : pas celle-la
		if (!bAwake) { Worth = Worth * FMath::Max(100, ThfOne - T.WakePerMille * Sleepers) / ThfOne; }   // des dormeurs : a pas de loup
		if (Worth > BestPull) { BestPull = Worth; Where = Home.Id; }
	};
	if (World.CloseOfIndex.IsValidIndex(Me))
	{
		for (const FSimLinkRef& L : World.CloseOfIndex[Me].Link) { if (World.Population.IsValidIndex(L.Target) && !bHungry) { Look((int32)World.Population[L.Target].State.Home.Value - 1); } }
	}
	for (const int32 N : World.NeighboursOfLocation[h]) { Look(N); }
	if (!Where.IsValid()) { return; }

	bool bChild = false;
	if (bHungry && R.State.HungryDays >= 1)
	{
		for (const uint32 C : World.ChildrenByParent.FindRef(R.Identity.Id.Value))
		{
			FNpcId Id;
			Id.Value = C;
			const FNpcRecord* K = World.FindNpc(Id);
			bChild |= K && K->State.bAlive && K->State.Home == R.State.Home && K->GetAgeYears(World.Now) < 16 && K->State.HungryDays >= 1;
		}
	}
	const int32 Moral = TheftMoral(T, Honour, ValueAt(World, R, ESimValue::Faith), FCrimeTruth::ThiefCount(World, R.Identity.Id), bHungry, bChild);
	const int32 Fear = T.FearPerMille * PersonalityWeight((int8)FMath::Clamp(-PersonalityAt(World, R, EPersonalityAxis::Courage), -100, 100)) / One;
	const int32 Need = bHungry ? FMath::Max(Ramp(R.State.HungryDays, 0, 10), InvQuadratic(Ramp(Food.DaysLeft, 0, T.HungryBelowDays))) : 500;
	const int32 Brake = FMath::Max(0, One - Moral - Fear);
	const int32 C[] = { Need, BestPull, Brake };
	FActivityOption& O = Options.AddDefaulted_GetRef();
	O.Option = EActivityOption::Steal;
	O.Choice.Type = ENpcActivity::Steal;
	O.Choice.Location = Where;
	O.Choice.DurationMinutes = T.Minutes;
	O.Score = Combine(C, UE_ARRAY_COUNT(C));
	O.AddTerm(bHungry ? EScoreTerm::Hunger : EScoreTerm::Project, Need);
	O.AddTerm(EScoreTerm::FreePlace, BestPull);
	O.AddTerm(EScoreTerm::Moral, Brake);
}

int32 ExecuteStealEnd(FSimWorld& World, FNpcId Thief, FLocationId Where, bool)
{
	const FTheftRules& T = World.Conflict.Theft;
	FTheftStats& S = World.TheftStats;
	const FNpcRecord* R = World.FindNpc(Thief);
	if (!R || !ConflictOn(World)) { return 0; }
	const FLocationId Mine = R->State.Home;
	const bool bHungry = R->State.HungryDays >= 1 || CountHomeFood(World, *FindLocation(World, Mine)).DaysLeft < T.HungryBelowDays;
	const EGrievanceCause Cause = EGrievanceCause::None;
	const int32 Mouths = FMath::Max<int32>(1, FindLocation(World, Mine)->Mouths);
	const int32 WantKg = FMath::Clamp(Mouths * T.HungerTakeDays * World.Economy.FoodGramsPerDay / 1000, 1, World.Economy.PersonLoadG / 1000);
	++S.Tried;

	if (ThfIsField(World, Where))
	{
		FSimParcel* P = ThfParcel(World, Where);
		const int32 Sole = ThfRipeSole(World, *P, false);
		if (Sole == INDEX_NONE) { ++S.Empty; return 0; }
		const int32 Yield = SoleYieldKg(World.Farm, *P, Sole);
		const FGoodIndex Good = World.Eco.Crop[(int32)P->Soles[Sole].Crop];
		const FLocationId Owner = P->Home;
		const int32 Kg = ThfCut(World, *P, Sole, FMath::DivideAndRoundUp(FMath::Clamp(WantKg, T.FieldMinKg, T.FieldMaxKg) * ThfOne, FMath::Max(1, Yield)));
		if (Kg <= 0) { ++S.Empty; return 0; }
		FSimLocation* Home = SimStock::Find(World, Mine);
		SimStock::Produce(World, *Home, Good, Kg);               // coupe et battu par lui : ce grain entre au compte ici, pas chez l'autre
		const FNpcId Head = HouseholdHead(World, Owner);
		const FName Name = ThfGoodName(*Home, Good);
		ThfRecord(World, ECrimeKind::Theft, Cause, Thief, Head, Where, Name, Kg);
		ThfMissing(World, Owner, Head, Name, Kg, Yield, false);
		FCrimeTruth::ThiefSucceeded(World, Thief);
		++S.Done; ++S.ByHunger; S.GrainKg += Kg;
		SightAt(World, EFactType::Stole, Thief, Head, Where);
		return Kg;
	}

	// Quelqu'un est la, ou se reveille ?
	int32 Sleepers = 0;
	FNpcId Seen = ThfSomeoneHome(World, Where, Thief, Sleepers);
	if (Seen.IsValid() || (Sleepers > 0 && ThfDraw(World, 3, Thief.Value, (uint64)(World.Now / 60)) < T.WakePerMille * Sleepers))
	{
		++S.Surprised;
		FCrimeTruth::ThiefScared(World, Thief, ThfToday(World) + (bHungry ? T.ScaredHungryDays : T.ScaredDays) - T.WaitDays);
		if (Seen.IsValid())
		{
			WitnessFact(World, Seen, EFactType::Stole, Thief, Seen.Value);
			AddGrievance(World, Seen, Thief, EGrievanceCause::Theft, World.Conflict.TheftForce / 2);   // il l'a trouve chez lui, les mains vides
			const int32 Fights = T.CaughtFightPerMille * SimUtility::PersonalityWeight((int8)FMath::Clamp(PersonalityAt(World, *R, EPersonalityAxis::Aggressiveness), -100, 100)) / ThfOne;
			if (ThfDraw(World, 4, Thief.Value, (uint64)(World.Now / 60)) < Fights && FightNow(World, Thief, Seen, Where, EFightIntent::Rob, EFightWeapon::Fists, EFightWeapon::Stick, false) != EFightEnd::None)
			{
				++S.Fights;
				AddGrievance(World, Seen, Thief, EGrievanceCause::Blows, World.Conflict.BlowsForce);
			}
			ThfComplain(World, EFactType::Stole, Seen, Where, ThfToday(World), 0, false, World.Justice.ComplainTheft);
		}
		return 0;                                                // il s'enfuit
	}

	const FNpcId Head = HouseholdHead(World, Where);
	FSimLocation* From = SimStock::Find(World, Where);
	FSimLocation* To = SimStock::Find(World, Mine);
	if (!From || !To || From == To) { ++S.Empty; return 0; }
	int32 Taken = 0;
	if (bHungry)
	{
		auto Take = [&](FGoodIndex Good, int32 Want, int64& Stat)
		{
			const int32 Before = SimStock::Count(*From, Good);
			const FName Name = ThfGoodName(*From, Good);
			const int32 Got = Before > 0 && Want > 0 ? SimStock::Move(World, *From, *To, Good, FMath::Min(Want, Before)) : 0;
			if (Got <= 0) { return 0; }
			Stat += Got;
			ThfRecord(World, ECrimeKind::Theft, Cause, Thief, Head, Where, Name, Got);
			ThfMissing(World, Where, Head, Name, Got, Before, false);
			ThfLoot(World, Thief, Where, Name, Got);
			return Got;
		};
		const int32 PerKg = FMath::Max(1, World.Economy.PortionsPerKg);
		int32 Left = WantKg * PerKg;                             // en portions : le pain d'abord, puis UN tas de grain
		for (const FGoodIndex F : World.Eco.Foods) { const int32 Got = Take(F, Left, S.Portions); Taken += Got; Left -= Got; }
		FGoodIndex Most;
		int32 MostKg = 0;
		for (int32 c = 1; c < (int32)ECrop::Count; ++c) { const int32 Kg = SimStock::Count(*From, World.Eco.Crop[c]); if (Kg > MostKg) { MostKg = Kg; Most = World.Eco.Crop[c]; } }
		if (Most.IsValid()) { Taken += Take(Most, Left / PerKg, S.GrainKg); }
		if (Taken > 0) { ++S.ByHunger; }
	}
	else if (const int64 Purse = FMath::Max<int64>(0, From->Money); Purse > 0)   // une bourse negative est une dette : rien a voler
	{
		const int64 Coins = FMath::Max<int64>(1, Purse * T.GreedMoneyPerMille / ThfOne);
		PayMoney(*From, *To, Coins);
		Taken = (int32)FMath::Min<int64>(Coins, MAX_int32);
		S.Money += Coins;
		++S.ByGreed;
		ThfRecord(World, ECrimeKind::Theft, Cause, Thief, Head, Where, FName(), Taken);
		ThfMissing(World, Where, Head, FName(), Taken, (int32)FMath::Min<int64>(Purse, MAX_int32), false);
	}
	if (Taken <= 0) { ++S.Empty; return 0; }
	++S.Done;
	FCrimeTruth::ThiefSucceeded(World, Thief);
	SightAt(World, EFactType::Stole, Thief, Head, Where);
	return Taken;
}

void NotePlayerBlow(FSimWorld& World, FNpcId Player, FNpcId Victim, FLocationId Where) { ThfRecord(World, ECrimeKind::Assault, EGrievanceCause::None, Player, Victim, Where, FName(), 1); }

// Phase 9C : un joueur prend. Memes temoins, meme decouverte et meme trace que pour un habitant.
int32 PlayerTakes(FSimWorld& World, FNpcId Player, FLocationId Where)
{
	FSimLocation* From = SimStock::Find(World, Where);
	FNpcRecord* R = World.FindNpc(Player);
	const FNpcId Head = HouseholdHead(World, Where);
	if (!PlayersOn(World) || !From || !R || R->Identity.Kind != ENpcKind::PlayerCharacter || From->Kind != ELocationKind::House || !Head.IsValid()) { return 0; }
	int32 Sleepers = 0;
	const FNpcId Seen = ThfSomeoneHome(World, Where, Player, Sleepers);
	const FPlayerRules& P = World.Players;
	FName Name;
	int32 Taken = 0, Before = 0;
	auto Try = [&](FGoodIndex Good, int32 Want)
	{
		if (Taken > 0 || !Good.IsValid() || (Before = SimStock::Count(*From, Good)) <= 0) { return; }
		Name = ThfGoodName(*From, Good);
		Taken = SimStock::Take(*From, Good, FMath::Min(Want, Before));
		AddPlayerGood(World, Player, Name, Taken);               // rien ne sort du compte : c'est dans son sac
	};
	for (const FGoodIndex F : World.Eco.Foods) { Try(F, P.TakePortions); }
	for (int32 c = 1; c < (int32)ECrop::Count; ++c) { Try(World.Eco.Crop[c], P.TakeKg); }
	if (Taken <= 0 && From->Money > 0)
	{
		Before = (int32)FMath::Min<int64>(From->Money, MAX_int32);
		Taken = FMath::Max(1, (int32)((int64)Before * P.TakeMoneyPerMille / ThfOne));
		Name = FName();
		From->Money -= Taken;
		R->State.Money += Taken;
	}
	if (Taken <= 0) { return 0; }
	ThfRecord(World, ECrimeKind::Theft, EGrievanceCause::None, Player, Head, Where, Name, Taken);
	ThfMissing(World, Where, Head, Name, Taken, Before, false);
	ThfLoot(World, Player, Where, Name, Taken);
	SightAt(World, EFactType::Stole, Player, Head, Where);
	if (Seen.IsValid())                                          // quelqu'un est la, et le regarde faire
	{
		WitnessFact(World, Seen, EFactType::Stole, Player, Head.Value);
		AddGrievance(World, Seen, Player, EGrievanceCause::Theft, World.Conflict.TheftForce);
		ThfComplain(World, EFactType::Stole, Head, Where, ThfToday(World), Taken, false, World.Justice.ComplainTheft);
	}
	return Taken;
}

int32 PlayerReturns(FSimWorld& World, FNpcId Player, FLocationId Where)
{
	FSimLocation* To = SimStock::Find(World, Where);
	FNpcRecord* R = World.FindNpc(Player);
	int32 Given = 0;
	for (int32 k = World.Loot.Num() - 1; To && R && k >= 0; --k)
	{
		const FSimLoot L = World.Loot[k];
		if (L.Holder != Player || L.From != Where) { continue; }
		int32 Back = 0;
		if (L.Good.IsNone())
		{
			Back = (int32)FMath::Min<int64>(L.Quantity, R->State.Money);
			R->State.Money -= Back;
			To->Money += Back;
		}
		else
		{
			const FGoodIndex Good = World.Catalog.IsValid() ? World.Catalog->FindGood(L.Good) : FGoodIndex();
			Back = Good.IsValid() ? FMath::Min(L.Quantity, CountPlayerGood(World, Player, L.Good)) : 0;
			if (Back > 0) { AddPlayerGood(World, Player, L.Good, -Back); SimStock::Add(World, *To, Good, Back); }
		}
		if (Back <= 0) { continue; }
		Given += Back;
		if (Back >= L.Quantity) { World.Loot.RemoveAt(k); } else { World.Loot[k].Quantity -= Back; }
	}
	const FNpcId Head = HouseholdHead(World, Where);
	if (Given > 0 && Head.IsValid()) { for (FSimGrievance& G : World.Grievances) { if (G.Holder == Head && G.Target == Player) { G.Force = (int16)(G.Force / 2); } } }
	return Given;
}

bool ExecuteSabotage(FSimWorld& World, FNpcId Author, FNpcId Target)
{
	const FTheftRules& T = World.Conflict.Theft;
	const FNpcRecord* A = World.FindNpc(Author);
	const FNpcRecord* V = World.FindNpc(Target);
	if (!A || !V || !A->State.bAlive || A->State.Home == V->State.Home) { return false; }   // on ne ruine pas sa propre maison
	const FLocationId Home = V->State.Home;
	const FNpcId Head = HouseholdHead(World, Home);
	const uint64 Key = SimSeed::Combine(Author.Value, Target.Value), Day = (uint64)ThfToday(World);
	const FSimGrievance* G = FindGrievance(World, Author, Target);
	const EGrievanceCause Cause = G ? G->Cause() : EGrievanceCause::None;

	// Le feu : rare, tres en colere, et seulement si la maison est VIDE.
	const FFireRules& Fire = World.Conflict.Fire;
	if (G && G->Force >= Fire.ArsonForce && ThfDraw(World, 9, Key, Day) < Fire.ArsonPerMille && IsHouseEmpty(World, Home) && StartFire(World, Home, false))
	{
		++World.FireStats.Arsons;
		ThfRecord(World, ECrimeKind::Arson, Cause, Author, Head, Home, FName(), 1);
		ThfMissing(World, Home, Head, FName(), 1, 1, true);
		SightAt(World, EFactType::SetFire, Author, Head, Home);
		return true;
	}

	// La recolte sur pied d'abord : elle est seule la nuit.
	if (FSimParcel* P = ThfParcel(World, Home))
	{
		if (const int32 Sole = ThfRipeSole(World, *P, true); Sole != INDEX_NONE)
		{
			const int32 Yield = SoleYieldKg(World.Farm, *P, Sole);
			const FGoodIndex Good = World.Eco.Crop[(int32)P->Soles[Sole].Crop];
			const int32 Kg = ThfCut(World, *P, Sole, T.CropMin + ThfDraw(World, 5, Key, Day, T.CropMax - T.CropMin));
			if (Kg > 0)
			{
				const FName Name = World.Catalog->Good(Good).Id;
				World.TheftStats.CropSpoiledKg += Kg;
				ThfRecord(World, ECrimeKind::Sabotage, Cause, Author, Head, Home, Name, Kg);
				ThfMissing(World, Home, Head, Name, Yield, Yield, true);   // un champ pietine se voit toujours
				SightAt(World, EFactType::Sabotaged, Author, Head, P->Place.IsValid() ? P->Place : Home);
				return true;
			}
		}
	}
	FSimLocation* L = SimStock::Find(World, Home);
	if (!L) { return false; }
	if (ThfDraw(World, 6, Key, Day) < 500)
	{
		for (int32 k = 0; k < L->Stock.Num(); ++k)
		{
			if (L->Stock[k].Quantity <= 0 || L->Stock[k].Durability <= 0 || L->Stock[k].GoodIndex == World.Eco.Team) { continue; }   // jamais les betes
			const FName Name = L->Stock[k].Good;
			SimStock::Wear(World, *L, k, L->Stock[k].Durability);   // casse net, et le Ledger le note
			++World.TheftStats.ToolsBroken;
			ThfRecord(World, ECrimeKind::Sabotage, Cause, Author, Head, Home, Name, 1);
			ThfMissing(World, Home, Head, Name, 1, 1, true);
			SightAt(World, EFactType::Sabotaged, Author, Head, Home);
			return true;
		}
	}
	FGoodIndex Most;
	int32 MostKg = 0;
	for (int32 c = 1; c < (int32)ECrop::Count; ++c) { const int32 Kg = SimStock::Count(*L, World.Eco.Crop[c]); if (Kg > MostKg) { MostKg = Kg; Most = World.Eco.Crop[c]; } }
	if (MostKg < 10) { return false; }
	const FName Name = ThfGoodName(*L, Most);
	const int32 Kg = SimStock::Destroy(World, *L, Most, FMath::Max(1, MostKg * (T.GrainMin + ThfDraw(World, 7, Key, Day, T.GrainMax - T.GrainMin)) / ThfOne));
	World.TheftStats.GrainSpoiledKg += Kg;
	ThfRecord(World, ECrimeKind::Sabotage, Cause, Author, Head, Home, Name, Kg);
	if (ThfDraw(World, 8, Key, Day) < 400) { ThfMissing(World, Home, Head, Name, Kg, MostKg, true); }   // souvent pris pour l'humidite
	else { ++World.TheftStats.Unnoticed; }
	SightAt(World, EFactType::Sabotaged, Author, Head, Home);
	return Kg > 0;
}

void TheftVillageDay(FSimWorld& World)
{
	const FTheftRules& T = World.Conflict.Theft;
	const int32 Today = ThfToday(World);
	World.Loot.RemoveAll([Today, &T](const FSimLoot& L) { return Today - L.Day >= T.LootDays; });
	if (World.Missing.Num() == 0) { return; }
	const TArray<FSimMissing> Found = MoveTemp(World.Missing);
	World.Missing.Reset();
	for (const FSimMissing& M : Found)
	{
		const FNpcId Head = HouseholdHead(World, M.Home);
		const FNpcRecord* H = World.FindNpc(Head);
		if (!H || !IsSimulatedNpc(*H)) { continue; }
		AddFeeling(World, Head, EEmotion::Anger, M.bBroken ? 400 : 250, EFeelingCause::Wronged, 0);
		// Il va voir le prevot, ou non. Il ne dit que ce qui manque : personne n'est nomme.
		{
			const bool bFire = M.bBroken && M.Good.IsNone();
			ThfComplain(World, bFire ? EFactType::SetFire : M.bBroken ? EFactType::Sabotaged : EFactType::Stole, Head, M.Home, M.Day, M.Good.IsNone() && !bFire ? M.Quantity : 1, bFire, bFire ? World.Justice.ComplainGrave : World.Justice.ComplainTheft);
		}
		// A qui en veut-il ? A quelqu'un qu'il connait et n'aime pas. Il peut se tromper : il n'a rien vu.
		FNpcId Suspect;
		int32 Worst = T.SuspectOpinion;
		for (const FSimGrievance& G : World.Grievances)
		{
			if (G.Holder != Head) { continue; }
			const int32 O = FMath::Min(GetOpinion(World, Head, G.Target, World.Now), -G.Force / 10);
			if (O < Worst) { Worst = O; Suspect = G.Target; }
		}
		if (!Suspect.IsValid()) { continue; }                    // les souris, l'humidite, un enfant
		++World.TheftStats.Blamed;
		AddGrievance(World, Head, Suspect, M.bBroken ? EGrievanceCause::Sabotage : EGrievanceCause::Theft, M.bBroken ? World.Conflict.SabotageForce : World.Conflict.TheftForce);
	}
}

int64 EmbezzleBox(FSimWorld& World, FNpcId Thief, FLocationId Place, int64 Deniers)
{
	const FNpcRecord* R = World.FindNpc(Thief);
	FSimLocation* Box = SimStock::Find(World, Place);
	FSimLocation* Home = R ? SimStock::Find(World, R->State.Home) : nullptr;
	const FNpcId Lord = HouseholdHead(World, World.Domain.Home);
	const int64 Took = Box && Home && ConflictOn(World) ? FMath::Clamp<int64>(Deniers, 0, FMath::Max<int64>(0, Box->Money)) : 0;
	if (Took <= 0 || !Lord.IsValid() || Lord == Thief) { return 0; }
	PayMoney(*Box, *Home, Took);
	ThfRecord(World, ECrimeKind::Theft, EGrievanceCause::None, Thief, Lord, Place, FName(), (int32)FMath::Min<int64>(Took, MAX_int32));
	const FNpcId Pupil = World.Cult.Pupil;                          // celui qui balaie voit la caisse
	if (Pupil.IsValid() && World.FindNpc(Pupil) && ThfDraw(World, 40, Pupil.Value, (uint64)ThfToday(World)) < 200)
	{
		WitnessFact(World, Pupil, EFactType::Stole, Thief, Lord.Value);
		ThfComplain(World, EFactType::Stole, Lord, Place, ThfToday(World), (int32)FMath::Min<int64>(Took, MAX_int32), false, 500);
	}
	return Took;
}

bool ValidateTheft(const FSimWorld& World, FString& OutError)
{
	for (int32 k = 0; k < World.Loot.Num(); ++k)
	{
		if (World.Loot[k].Quantity <= 0 || (k > 0 && World.Loot[k - 1].Holder.Value > World.Loot[k].Holder.Value)) { OutError = TEXT("butin vide ou mal trie"); return false; }
	}
	for (const FSimMissing& M : World.Missing) { if (M.Quantity <= 0 || !FindLocation(World, M.Home)) { OutError = TEXT("manque sans maison"); return false; } }
	return true;
}

FString DescribeTheft(const FSimWorld& World)
{
	const FTheftStats& S = World.TheftStats;
	return FString::Printf(TEXT("Vols : %lld tentes, %lld reussis (faim %lld, cupidite %lld, rancune %lld), %lld surpris, %lld bagarres, %lld pour rien ; %lld kg de grain, %lld portions, %lld deniers ; remarques %lld, ignores %lld, quelqu'un accuse %lld ; saccages : %lld kg sur pied, %lld kg en grenier, %lld outils"),
		(long long)S.Tried, (long long)S.Done, (long long)S.ByHunger, (long long)S.ByGreed, (long long)S.ByGrudge, (long long)S.Surprised, (long long)S.Fights, (long long)S.Empty,
		(long long)S.GrainKg, (long long)S.Portions, (long long)S.Money, (long long)S.Noticed, (long long)S.Unnoticed, (long long)S.Blamed,
		(long long)S.CropSpoiledKg, (long long)S.GrainSpoiledKg, (long long)S.ToolsBroken);
}

FArchive& operator<<(FArchive& Ar, FSimLoot& L) { Ar << L.Holder; Ar << L.From; Ar << L.Day; Ar << L.Quantity; SimArchive::SerializeName(Ar, L.Good); return Ar; }
FArchive& operator<<(FArchive& Ar, FSimMissing& M) { Ar << M.Home; Ar << M.Day; Ar << M.Quantity; SimArchive::SerializeName(Ar, M.Good); Ar << M.bBroken; return Ar; }
