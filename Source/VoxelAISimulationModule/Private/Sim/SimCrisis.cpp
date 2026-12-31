#include "Sim/SimCrisis.h"
#include "Sim/SimWorld.h"
#include "Sim/SimHealth.h"
#include "Sim/SimJourney.h"
#include "Sim/SimCalendar.h"
#include "Sim/SimCraft.h"
#include "Sim/SimDailyLife.h"
#include "Sim/SimJustice.h"
#include "Random/SimSeed.h"

// Phase 10C : taxes, peur de manquer, emeute, departs. Noms prefixes "Cri".
namespace
{
	constexpr int32 CriOne = 1000;
	int32 CriToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }

	int32 CriDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
	{
		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Lord), 200 + Use);
		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
		return (int32)Rng.RangeInt(0, Max);
	}

	// L'aine de chaque maison, en un seul parcours : position dans Population, ou INDEX_NONE.
	void CriEldest(const FSimWorld& World, TArray<int32>& Out)
	{
		Out.Init(INDEX_NONE, World.Locations.Num());
		for (int32 i = 0; i < World.Population.Num(); ++i)
		{
			const FNpcRecord& R = World.Population[i];
			const int32 At = (int32)R.State.Home.Value - 1;
			if (!IsSimulatedNpc(R) || !Out.IsValidIndex(At) || R.GetAgeYears(World.Now) < 16) { continue; }
			if (Out[At] == INDEX_NONE || R.Identity.BirthTime < World.Population[Out[At]].Identity.BirthTime) { Out[At] = i; }
		}
	}

	int32 CriPriceOver(const FSimWorld& World)
	{
		const FGoodIndex Wheat = World.Eco.Crop[(int32)ECrop::Wheat];
		return (int32)FMath::Clamp<int64>((int64)GoingPrice(World, Wheat) * 1000000 / FMath::Max<int64>(1, World.Eco.BasePrice[Wheat.Value] * World.MarketLevel) - CriOne, 0, 3000);
	}

	void CriMarkHoarder(FSimWorld& World, int32 At, FNpcId Head, const TArray<int32>& Eldest)
	{
		World.Withhold[At] = 1;
		++World.CrisisStats.Hoarders;
		// Les voisins voient le grenier plein et la porte fermee.
		if (!World.NeighboursOfLocation.IsValidIndex(At)) { return; }
		int32 Told = 0;
		for (const int32 N : World.NeighboursOfLocation[At])
		{
			if (Told >= 3 || !Eldest.IsValidIndex(N) || Eldest[N] == INDEX_NONE) { continue; }
			WitnessFact(World, World.Population[Eldest[N]].Identity.Id, EFactType::HoardsGrain, Head, 0);
			++Told;
		}
	}

	// ---------------- Chaque semaine : ce que chacun craint ----------------
	void CriWorry(FSimWorld& World, const TArray<int32>& Eldest)
	{
		const FCrisisRules& Rules = World.CrisisRules;
		const int32 Num = World.Locations.Num(), Over = CriPriceOver(World), ToHarvest = DaysToNewGrain(World.Farm, World.Now);
		World.Worry.SetNumZeroed(Num);
		World.Withhold.SetNumZeroed(Num);
		const TArray<uint16> Before = World.Worry;                    // tous comparent les craintes d'hier : l'ordre des maisons ne change rien
		for (int32 k = 0; k < Num; ++k)
		{
			const FSimLocation& L = World.Locations[k];
			if (L.Kind != ELocationKind::House || L.Mouths == 0 || Eldest[k] == INDEX_NONE) { World.Worry[k] = 0; World.Withhold[k] = 0; continue; }
			const FNpcRecord& Head = World.Population[Eldest[k]];
			const FNpcId HeadId = Head.Identity.Id;
			const FHomeFood Food = CountHomeFood(World, L);
			const FSimParcel* Mine = FindParcel(World, L.Id);
			FWorryView V;
			V.StockDays = Food.DaysLeft + (Mine ? (int32)((int64)FieldGrainKg(World, *Mine) * 1000 / FMath::Max(1, Food.Mouths * World.Economy.FoodGramsPerDay)) : 0);
			V.DaysToHarvest = ToHarvest;
			V.PriceOverPerMille = Over;
			V.Courage = PersonalityAt(World, Head, EPersonalityAxis::Courage);
			int64 Sum = 0, Usual = 0;
			int32 Heard = 0, Near = 0;
			if (World.NeighboursOfLocation.IsValidIndex(k))
			{
				for (const int32 N : World.NeighboursOfLocation[k])
				{
					if (!World.Locations.IsValidIndex(N) || World.Locations[N].Mouths == 0) { continue; }
					if (Before.IsValidIndex(N)) { Heard += Before[N]; ++Near; }
					const FSimParcel* P = FindParcel(World, World.Locations[N].Id);
					if (P && P->LastHarvest > 0 && Usual < 3)
					{
						// Ce que donne une terre ordinaire de cette taille : on juge le champ du voisin a l'oeil.
						const int64 Normal = FMath::Max<int64>(1, (int64)World.Locations[N].Mouths * World.Economy.FoodGramsPerDay * SimCalendar::DaysPerYear / 1000);
						Sum += FMath::Min<int64>(CriOne, (int64)P->LastHarvest * CriOne / Normal);
						++Usual;
					}
				}
			}
			V.FieldsPerMille = Usual > 0 ? (int32)(Sum / Usual) : CriOne;
			V.Rumour = Near > 0 ? Heard / Near : 0;
			const int32 Want = WorryFrom(Rules, V);
			World.Worry[k] = (uint16)FMath::Clamp((Before[k] + Want + 1) / 2, 0, CriOne);   // la peur monte et descend par moities
			World.CrisisStats.WorstWorry = FMath::Max<int32>(World.CrisisStats.WorstWorry, World.Worry[k]);

			// Garder pour vendre plus cher : il faut du grain en trop, aimer l'argent, et voir le prix monter.
			const bool bHoard = Mine && Over >= Rules.HoardPriceOver && ValueAt(World, Head, ESimValue::Money) >= Rules.HoardMoney && V.StockDays > ToHarvest + World.Economy.HomeSafetyDays;
			if (bHoard && !World.Withhold[k]) { CriMarkHoarder(World, k, HeadId, Eldest); }
			else if (!bHoard) { World.Withhold[k] = 0; }
		}
	}

	// ---------------- Le seigneur ordonne de vendre. Il paie. ----------------
	void CriForceSale(FSimWorld& World)
	{
		const FCrisisRules& Rules = World.CrisisRules;
		const EAlmsChoice Choice = (EAlmsChoice)World.Domain.Choice;
		if (CriPriceOver(World) < Rules.ForceSaleOver || (Choice != EAlmsChoice::Give && Choice != EAlmsChoice::Cheap)) { return; }
		FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
		if (!Hall) { return; }
		for (int32 k = 0; k < World.Withhold.Num(); ++k)
		{
			if (!World.Withhold[k]) { continue; }
			World.Withhold[k] = 0;
			FSimLocation& L = World.Locations[k];
			const int32 Surplus = HomeGrainSurplus(World, L, CountHomeFood(World, L));
			if (Surplus <= 0) { continue; }
			++World.CrisisStats.Forced;
			int32 Left = Surplus;
			for (int32 c = 1; c < (int32)ECrop::Count && Left > 0; ++c)
			{
				const FGoodIndex Good = World.Eco.Crop[c];
				const int64 Unit = FMath::Max<int64>(1, World.Eco.BasePrice[Good.Value] * World.MarketLevel / CriOne * Rules.ForcePricePerMille / CriOne);
				const int32 Can = (int32)FMath::Min<int64>(FMath::Min(Left, CountHomeFood(World, L).FreeKg[c]), FMath::Max<int64>(0, Hall->Money) / Unit);
				const int32 Moved = Can > 0 ? SimStock::Move(World, L, *Hall, Good, Can) : 0;
				PayMoney(*Hall, L, Moved * Unit);
				Left -= Moved;
				World.CrisisStats.ForcedKg += Moved;
			}
		}
	}

	// ---------------- L'emeute ----------------
	void CriRiot(FSimWorld& World)
	{
		const FCrisisRules& Rules = World.CrisisRules;
		const int32 Today = CriToday(World);
		if (Today - World.Crisis.LastRiotDay < Rules.RiotRestDays) { return; }
		TArray<FNpcId> Who;
		TArray<int32> Thresholds;
		const bool bRefused = World.Domain.Choice == (uint8)EAlmsChoice::Refuse;
		for (const FNpcRecord& R : World.Population)
		{
			const int32 W = IsSimulatedNpc(R) ? WorryOf(World, R.State.Home) : 0;
			if (W < Rules.AngerFrom || IsNoble(World, R) || IsBedridden(World, R.Identity.Id)) { continue; }
			const int32 Age = R.GetAgeYears(World.Now);
			if (Age < 16 || Age > 65) { continue; }
			// Seuil = Peur + Prudence + Dependants - Faim - Grief : combien doit-il en voir debout avant de se lever ?
			const FSimLocation* Roof = FindLocation(World, R.State.Home);
			const int32 Fear = 12 - PersonalityAt(World, R, EPersonalityAxis::Courage) / 10;
			const int32 Prudence = 6 + (PersonalityAt(World, R, EPersonalityAxis::Loyalty) + PersonalityAt(World, R, EPersonalityAxis::Discipline) - PersonalityAt(World, R, EPersonalityAxis::Aggressiveness)) / 15;
			const int32 Hunger = (W - Rules.AngerFrom) / 15;
			const int32 Grief = -GetOpinion(World, R.Identity.Id, World.Domain.Head, World.Now) / 10 + (bRefused ? 6 : 0);
			Who.Add(R.Identity.Id);
			Thresholds.Add(FMath::Max(0, Fear + Prudence + FMath::Min(6, Roof ? (int32)Roof->Mouths - 1 : 0) - Hunger - Grief));
		}
		const int32 Size = RiotSize(Thresholds);
		if (Size < Rules.RiotLeast) { return; }
		TArray<int32> Order;
		for (int32 i = 0; i < Who.Num(); ++i) { Order.Add(i); }
		Order.Sort([&](int32 A, int32 B) { return Thresholds[A] != Thresholds[B] ? Thresholds[A] < Thresholds[B] : Who[A].Value < Who[B].Value; });
		Order.SetNum(Size);

		// Ou vont-ils ? Chez celui qui garde son grain s'il y en a un, sinon a la grange du seigneur.
		FLocationId Target = World.Domain.Barn;
		int32 Most = 0;
		for (int32 k = 0; k < World.Withhold.Num(); ++k)
		{
			if (!World.Withhold[k]) { continue; }
			const int32 Kg = HomeGrainSurplus(World, World.Locations[k], CountHomeFood(World, World.Locations[k]), true);
			if (Kg > Most) { Most = Kg; Target = World.Locations[k].Id; }
		}
		FSimLocation* From = SimStock::Find(World, Target);
		if (!From) { return; }
		TArray<FLocationId> Homes;
		for (const int32 i : Order) { Homes.AddUnique(World.FindNpc(Who[i])->State.Home); }
		Homes.Sort([](FLocationId A, FLocationId B) { return A.Value < B.Value; });
		Homes.Remove(Target);
		// Chez quelqu'un, ils laissent de quoi vivre a la maison. A la grange, ils prennent ce qu'il y a.
		int32 Left = Target == World.Domain.Barn ? MAX_int32 : Most;
		int64 Took = 0;
		for (const FLocationId Id : Homes)
		{
			FSimLocation* To = SimStock::Find(World, Id);
			int32 Need = To ? (int32)((int64)To->Mouths * World.Economy.FoodGramsPerDay * Rules.RiotFoodDays / 1000) : 0;
			for (int32 c = 1; To && c < (int32)ECrop::Count && Need > 0 && Left > 0; ++c)
			{
				const int32 Moved = SimStock::Move(World, *From, *To, World.Eco.Crop[c], FMath::Min(Need, Left));
				Need -= Moved; Left -= Moved; Took += Moved;
			}
		}
		const FNpcId Leader = Who[Order[0]];
		World.Crisis.LastRiotDay = Today;
		RealmReport(World, EMail::Riot, 1);                        // un messager part
		++World.Crisis.Riots;
		World.Crisis.LastSize = Size;
		World.Crisis.LastLeader = Leader;
		World.Crisis.LastTarget = Target;
		World.CrisisStats.RiotKg += Took;
		World.CrisisStats.Riot = FString::Printf(TEXT("Jour %d : %d personnes de %d foyers, menees par %u, prennent %lld kg %s. Cause : ble a %d pour mille au-dessus du prix ordinaire, et le seigneur : %s."),
			Today, Size, Homes.Num(), Leader.Value, (long long)Took, Target == World.Domain.Barn ? TEXT("a la grange du seigneur") : *FString::Printf(TEXT("a la maison %u, qui gardait son grain"), Target.Value),
			CriPriceOver(World), AlmsChoiceName((EAlmsChoice)World.Domain.Choice));

		// Tout le village le sait. Le seigneur juge le meneur : une amende, qu'il devra s'il ne peut la payer.
		const FNpcRecord* Lord = World.FindNpc(World.Domain.Head);
		for (int32 i = 1; i < Order.Num() && i <= 20; ++i) { WitnessFact(World, Who[Order[i]], EFactType::Rioted, Leader, 0); }
		if (Lord)
		{
			const FNpcId LordId = Lord->Identity.Id;
			const bool bAfraid = PersonalityAt(World, *Lord, EPersonalityAxis::Courage) < 0;
			WitnessFact(World, LordId, EFactType::Rioted, Leader, 0);
			if (bAfraid) { World.Domain.Choice = (uint8)EAlmsChoice::Give; }   // il a eu peur : il ouvre sa grange
			else { DebtFromFine(World, Leader, FNpcId(), (int64)Rules.RiotFineDays * World.Economy.TownWagePerDay * World.MarketLevel / CriOne); }
		}
		for (uint16& W : World.Worry) { W = (uint16)(W * 6 / 10); }    // la colere est passee, pas la faim
	}

	// ---------------- L'impot de la Toussaint ----------------
	void CriHomeTax(FSimWorld& World, const TArray<int32>& Eldest)
	{
		const FCrisisRules& Rules = World.CrisisRules;
		const int32 Rate = CountryOf(World).HomeTax, Today = CriToday(World);
		if (Rate <= 0) { return; }
		const FGoodIndex Wheat = World.Eco.Crop[(int32)ECrop::Wheat];
		for (int32 k = 0; k < World.Locations.Num(); ++k)
		{
			FSimLocation& L = World.Locations[k];
			if (L.Kind != ELocationKind::House || L.Mouths == 0 || Eldest[k] == INDEX_NONE || L.Id == World.Domain.Home) { continue; }
			const FNpcRecord& Head = World.Population[Eldest[k]];
			const FNpcId HeadId = Head.Identity.Id;
			auto Worth = [&World](FGoodIndex Good) { return Good.IsValid() ? World.Eco.BasePrice[Good.Value] * World.MarketLevel / CriOne : 0; };
			const FSimParcel* P = FindParcel(World, L.Id);
			int64 Value = P ? (int64)P->LastHarvest * 2 * Worth(Wheat) : 0;
			for (const FGoodIndex Beast : World.Eco.BeastGood) { if (Beast.IsValid()) { Value += SimStock::Count(L, Beast) * Worth(Beast); } }
			// Cacher une vache chez un cousin le jour ou l'on compte.
			const FGoodIndex Cow = World.Eco.BeastGood.IsValidIndex(EBeast::Cow) ? World.Eco.BeastGood[EBeast::Cow] : FGoodIndex();
			int64 Fine = 0;
			if (Cow.IsValid() && SimStock::Count(L, Cow) > 0 && PersonalityAt(World, Head, EPersonalityAxis::Honesty) < Rules.CheatHonesty)
			{
				++World.CrisisStats.Hid;
				int32 Chance = Rules.CaughtPerMille;
				FNpcId Teller;
				if (World.NeighboursOfLocation.IsValidIndex(k))
				{
					for (const int32 N : World.NeighboursOfLocation[k])
					{
						if (!Eldest.IsValidIndex(N) || Eldest[N] == INDEX_NONE) { continue; }
						const FNpcId Other = World.Population[Eldest[N]].Identity.Id;
						if (GetOpinion(World, Other, HeadId, World.Now) <= -20) { Chance += Rules.CaughtPerMille; if (!Teller.IsValid()) { Teller = Other; } }
					}
				}
				if (CriDraw(World, 1, HeadId.Value, (uint64)Today) < Chance)
				{
					++World.CrisisStats.HidCaught;
					Fine = Worth(Cow) * Rate / CriOne * Rules.FineTimes;
					for (const FNpcId Id : { FindOffice(World, EOffice::Provost), World.Domain.Head, Teller }) { if (Id.IsValid() && Id != HeadId) { WitnessFact(World, Id, EFactType::TaxCheat, HeadId, 0); } }
					if (World.CrisisStats.Tax.IsEmpty()) { World.CrisisStats.Tax = FString::Printf(TEXT("%u cachait une vache a l'impot : %lld deniers d'amende%s."), HeadId.Value, (long long)Fine, Teller.IsValid() ? TEXT(", un voisin l'a dit") : TEXT("")); }
				}
				else { Value -= Worth(Cow); }
			}
			for (const bool bFine : { false, true })
			{
				const int64 Due = bFine ? Fine : Value * Rate / CriOne;
				if (Due <= 0) { continue; }
				const int64 Paid = LordTax(World, L, bFine ? ETaxKind::Fine : ETaxKind::Home, Due);
				if (Paid < Due && DebtFromFine(World, HeadId, FNpcId(), Due - Paid)) { World.CrisisStats.TaxOwed += Due - Paid; }   // il le devra a la moisson
			}
		}
	}

	void CriMoves(FSimWorld& World, const TArray<int32>& Eldest)
	{
		const FCrisisRules& Rules = World.CrisisRules;
		const int32 Today = CriToday(World);
		int64 Sum = 0;
		int32 Homes = 0;
		FLocationId Empty;
		TArray<FLocationId> Leaving;
		for (int32 k = 0; k < World.Locations.Num(); ++k)
		{
			const FSimLocation& L = World.Locations[k];
			if (L.Kind != ELocationKind::House) { continue; }
			if (L.Mouths == 0) { if (!Empty.IsValid()) { Empty = L.Id; } continue; }
			const int32 W = WorryOf(World, L.Id);
			Sum += W; ++Homes;
			// Qui a une terre reste : elle ne s'emporte pas.
			if (W >= Rules.DespairFrom && L.Id != World.Domain.Home && !FindParcel(World, L.Id) && CriDraw(World, 2, L.Id.Value, (uint64)Today) < Rules.LeavePerMille) { Leaving.Add(L.Id); }
		}
		for (const FLocationId Id : Leaving) { FamilyLeaves(World, Id); }
		if (Leaving.Num() > 0 || !Empty.IsValid() || Homes == 0 || Sum / Homes > Rules.ComeWorryMax || CriDraw(World, 3, 0, (uint64)Today) >= Rules.ComePerMille * StrangersPerMille(World) / CriOne) { return; }
		int32 People = 0;
		if (FamilyArrives(World, Empty, People)) { ++World.CrisisStats.FamiliesCame; World.CrisisStats.PeopleCame += People; }
	}
}

// =====================================================================
//  API
// =====================================================================
int32 WorryFrom(const FCrisisRules& Rules, const FWorryView& V)
{
	// Ce qu'il voit : son coffre, le prix, les champs d'a cote.
	const int32 Short = FMath::Clamp((V.DaysToHarvest - V.StockDays) * CriOne / FMath::Max(30, V.DaysToHarvest), 0, CriOne);
	const int32 Bare = V.StockDays < 20 ? (20 - V.StockDays) * 10 : 0;
	const int32 Price = FMath::Min(350, V.PriceOverPerMille * 350 / 1500);
	const int32 Fields = FMath::Clamp((CriOne - V.FieldsPerMille) / 4, 0, 200);
	// Un coffre vide n'effraie que si le pain est cher : le village entier achete son pain chaque semaine sans y penser.
	int32 Seen = (Short * 450 / CriOne + Bare) * FMath::Min(CriOne, 100 + V.PriceOverPerMille) / CriOne + Price + Fields;
	// Moins de cinq jours devant soi : personne ne vit ainsi, meme sans terre. La, le prix n'y change plus rien.
	Seen += V.StockDays < 5 ? (5 - FMath::Max(0, V.StockDays)) * 170 : 0;
	Seen = Seen * (CriOne - 2 * FMath::Clamp(V.Courage, -100, 100)) / CriOne;
	const int32 Heard = FMath::Clamp(V.Rumour, 0, CriOne) * 6 / 10;
	const int32 Total = FMath::Max(Seen, Heard) + FMath::Min(Seen, Heard) / 4;
	return FMath::Clamp(Total, 0, Seen < 100 ? Rules.RumourCap : CriOne);
}

int32 RiotSize(TArray<int32> Thresholds)
{
	Thresholds.Sort();
	int32 Up = 0;
	while (Up < Thresholds.Num() && Thresholds[Up] <= Up) { ++Up; }   // chacun attend d'en voir assez
	return Up;
}

bool CrisisOn(const FSimWorld& World) { return World.CrisisRules.bEnabled && LordOn(World); }

int32 WorryOf(const FSimWorld& World, FLocationId Home)
{
	const int32 At = (int32)Home.Value - 1;
	return World.Worry.IsValidIndex(At) ? World.Worry[At] : 0;
}

bool WithholdsGrain(const FSimWorld& World, FLocationId Home)
{
	const int32 At = (int32)Home.Value - 1;
	return World.Withhold.IsValidIndex(At) && World.Withhold[At] != 0;
}

int64 LordTax(FSimWorld& World, FSimLocation& From, ETaxKind Kind, int64 Value)
{
	FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
	if (!CrisisOn(World) || !Hall || &From == Hall || Value <= 0) { return 0; }
	const FCountryDef& C = CountryOf(World);
	const int32 Rate = Kind == ETaxKind::Market ? C.MarketTax : Kind == ETaxKind::Mill ? C.Mill : Kind == ETaxKind::Oven ? OvenRate(World) : CriOne;   // l'impot et l'amende arrivent deja calcules
	const int64 Pay = FMath::Clamp<int64>(Value * Rate / CriOne, 0, FMath::Max<int64>(0, From.Money));
	PayMoney(From, *Hall, Pay);
	World.CrisisStats.Taxes[(int32)Kind] += Pay;
	RealmTaxed(World, Pay);                                        // phase 11B : la couronne en prendra sa part en janvier
	return Pay;
}

bool FamilyLeaves(FSimWorld& World, FLocationId HomeId)
{
	TArray<FNpcId> Who;
	bool bBound = false, bFleeing = false;                         // phase 11C : lie, il ne part pas a sa guise ; il peut fuir
	for (const FNpcRecord& R : World.Population)
	{
		if (!IsSimulatedNpc(R) || R.State.Home != HomeId) { continue; }
		if (const FSimBond* B = World.Bonds.Num() > 0 ? FindBond(World, R.Identity.Id) : nullptr) { bBound |= B->State == (uint8)EBondState::Held; bFleeing |= B->State == (uint8)EBondState::Fleeing; }
		for (const FSimOffice& O : World.Offices) { if (O.Npc == R.Identity.Id) { return false; } }   // le prevot ne deserte pas
		for (const FSimSentence& S : World.Sentences) { if (S.Npc == R.Identity.Id) { return false; } }
		if (FindOutlaw(World, R.Identity.Id) || FindJourney(World, R.Identity.Id)) { return false; }   // on attend celui qui est sur la route
		Who.Add(R.Identity.Id);
	}
	FSimLocation* Home = SimStock::Find(World, HomeId);
	if (!Home || Who.Num() == 0 || (bBound && !bFleeing)) { return false; }
	World.MoneyAway += Home->Money;                                 // leur bourse part avec eux ; le reste de la maison attend un heritier, ou la halle
	Home->Money = 0;
	for (const FNpcId Id : Who)
	{
		InterruptActivity(World, Id);
		FNpcRecord* R = World.FindNpc(Id);
		if (!R || !IsSimulatedNpc(*R)) { continue; }
		HealthOnLeave(World, R->Identity.Id);
		R->State.bPresent = false;
		R->State.Job = FJobId();
	}
	SimStock::Find(World, HomeId)->Mouths = 0;
	SumMouths(World);
	++World.CrisisStats.FamiliesLeft;
	World.CrisisStats.PeopleLeft += Who.Num();
	return true;
}

void CrisisVillageDay(FSimWorld& World, const FSimDate& Date)
{
	if (!CrisisOn(World)) { return; }
	const bool bWeek = CriToday(World) % 7 == 1, bMonth = Date.DayOfMonth == 1;
	if (!bWeek && !bMonth) { return; }
	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_Crisis);
	TArray<int32> Eldest;
	CriEldest(World, Eldest);
	if (bWeek)
	{
		CriWorry(World, Eldest);
		CriForceSale(World);
		CriRiot(World);
	}
	if (bMonth && Date.Month == 10) { CriHomeTax(World, Eldest); }
	if (bMonth) { CriMoves(World, Eldest); }
}

FString DescribeCrisis(const FSimWorld& World)
{
	const FCrisisStats& S = World.CrisisStats;
	int32 Levels[5] = {};
	const FCrisisRules& Rules = World.CrisisRules;
	for (int32 k = 0; k < World.Worry.Num(); ++k)
	{
		if (World.Locations[k].Kind != ELocationKind::House || World.Locations[k].Mouths == 0) { continue; }
		const int32 W = World.Worry[k];
		++Levels[W >= Rules.DespairFrom ? 4 : W >= Rules.AngerFrom ? 3 : W > Rules.FastFrom ? 2 : W >= Rules.BuyFrom ? 1 : 0];
	}
	return FString::Printf(TEXT("Taxes : marche %lld, moulin %lld, four %lld, impot %lld (dont %lld restes dus), amendes %lld ; %d vaches cachees, %d trouvees. Disette : %d foyers calmes, %d achetent d'avance, %d ne font qu'un repas, %d en colere, %d desesperent ; pire crainte %d ; %d greniers fermes, %d ventes ordonnees (%lld kg) ; %d emeutes (%lld kg pris) ; %d familles parties (%d personnes), %d venues (%d). %s %s"),
		(long long)S.Taxes[0], (long long)S.Taxes[1], (long long)S.Taxes[2], (long long)S.Taxes[3], (long long)S.TaxOwed, (long long)S.Taxes[4], S.Hid, S.HidCaught,
		Levels[0], Levels[1], Levels[2], Levels[3], Levels[4], S.WorstWorry, S.Hoarders, S.Forced, (long long)S.ForcedKg, World.Crisis.Riots, (long long)S.RiotKg, S.FamiliesLeft, S.PeopleLeft, S.FamiliesCame, S.PeopleCame, *S.Riot, *S.Tax);
}

bool ValidateCrisis(const FSimWorld& World, FString& OutError)
{
	if (World.Worry.Num() > World.Locations.Num() || World.Withhold.Num() > World.Locations.Num()) { OutError = TEXT("Disette : plus de craintes que de lieux"); return false; }
	for (const uint16 W : World.Worry) { if (W > CriOne) { OutError = TEXT("Disette : crainte hors de 0 a 1000"); return false; } }
	return true;
}

void SerializeCrisisBlock(FArchive& Ar, FSimWorld& World)
{
	Ar << World.Worry << World.Withhold;
	Ar << World.Crisis.LastRiotDay << World.Crisis.Riots << World.Crisis.LastSize << World.Crisis.LastLeader << World.Crisis.LastTarget;
}
