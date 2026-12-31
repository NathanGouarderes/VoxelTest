#include "Sim/SimTrade.h"
#include "Sim/SimWorld.h"
#include "Sim/SimCalendar.h"
#include "Sim/SimBond.h"
#include "Sim/SimFamily.h"
#include "Sim/SimInjury.h"
#include "Sim/SimTalk.h"
#include "Sim/SimTenure.h"
#include "Sim/SimOutlaw.h"
#include "Random/SimSeed.h"
#include "Algo/BinarySearch.h"

// =====================================================================
//  Outils prives. Noms prefixes "Trd".
// =====================================================================
namespace
{
	constexpr int32 TrdOne = 1000;

	int32 TrdToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }

	int32 TrdDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
	{
		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Trade), Use);
		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
		return (int32)Rng.RangeInt(0, Max);
	}

	int32 TrdJobIndex(const FNpcRecord& R) { return (int32)R.State.Job.Value - 1; }

	FSkillId TrdSkill(FJobId Job)                               // la competence d'un metier porte le numero du metier
	{
		FSkillId S;
		S.Value = Job.Value;
		return S;
	}

	bool TrdKnows(const FSimWorld& World, const FNpcRecord& Me, const FNpcRecord& Other)
	{
		return Me.State.Home == Other.State.Home || SharedTimeOf(World, Me.Identity.Id, Other.Identity.Id) > 0
			|| GetOpinion(World, Me.Identity.Id, Other.Identity.Id, World.Now) != 0;
	}

	// Ce que l'on voit d'une maison de l'exterieur : des betes, une table garnie ou non. Jamais la bourse.
	int32 TrdLooksRich(const FSimWorld& World, const FNpcRecord& R)
	{
		const FSimLocation* Home = FindLocation(World, R.State.Home);
		if (!Home) { return 0; }
		int32 Score = 450;
		Score += 80 * FMath::Min(4, AnimalsOn(World) ? ManureBeasts(World, *Home) : 0);
		Score -= FMath::Min(400, 40 * (int32)R.State.HungryDays);
		if (const FSimHomeNeeds* N = FindHomeNeeds(World, Home->Id)) { Score -= 50 * FMath::CountBits((uint64)N->Lack); }   // des haillons, pas de chaussures
		return FMath::Clamp(Score, 0, TrdOne);
	}

	// Force et agilite : jamais remplies avant la phase 10A, donc le plus fort n'avait aucun avantage dans un combat.
	void TrdGiveBodies(FSimWorld& World)
	{
		for (FNpcRecord& R : World.Population)
		{
			uint16& Strength = R.State.Attributes[(int32)EPhysicalAttribute::Strength];
			uint16& Agility = R.State.Attributes[(int32)EPhysicalAttribute::Agility];
			if (Strength != 0 || !IsSimulatedNpc(R)) { continue; }
			// Deux tirages chacun : beaucoup de gens moyens, peu de colosses. De 300 a 700.
			Strength = (uint16)(300 + TrdDraw(World, 40, R.Identity.Seed, 0, 200) + TrdDraw(World, 40, R.Identity.Seed, 1, 200));
			Agility = (uint16)(300 + TrdDraw(World, 41, R.Identity.Seed, 0, 200) + TrdDraw(World, 41, R.Identity.Seed, 1, 200));
		}
	}

	// L'attrait d'un metier aux yeux d'une personne. Ne lit que des gens qu'elle connait.
	struct FTrdPull { int32 Total = 0, Income = 0, Prestige = 0, Taste = 0, Body = 0, Risk = 0; };
	FTrdPull TrdAttraction(const FSimWorld& World, const FNpcRecord& R, int32 J, int32 Fallback)
	{
		const FTradeRules& T = World.Trade;
		const FSimJobDef& Job = World.Jobs[J];
		FTrdPull P;
		int32 Seen = 0, Sum = 0, Hurt = 0;
		const int32 N = World.Population.Num();
		const int32 Start = TrdDraw(World, 1, R.Identity.Id.Value, (uint64)J, FMath::Max(1, N) - 1);
		for (int32 k = 0; k < N && Seen < T.Samples; ++k)
		{
			const FNpcRecord& O = World.Population[(Start + k) % N];
			if (TrdJobIndex(O) != J || O.Identity.Id == R.Identity.Id || !IsSimulatedNpc(O) || !TrdKnows(World, R, O)) { continue; }
			++Seen;
			Sum += TrdLooksRich(World, O);
			Hurt += InjuryWorkPerMille(World, O.Identity.Id) < TrdOne ? 1 : 0;
		}
		P.Income = Seen > 0 ? Sum / Seen : Fallback;
		P.Prestige = Job.Prestige;
		P.Taste = FMath::Min(TrdOne, TradeTaste(World, R, J) * (PassionJob(World, R) == J ? 3 : 1));
		const int32 Age = R.GetAgeYears(World.Now);
		const int32 Build = 500 + (R.State.Attributes[(int32)EPhysicalAttribute::Strength] + R.State.Attributes[(int32)EPhysicalAttribute::Agility]) / 2;   // 1000 : quelqu'un de moyen
		const int32 Fit = FMath::Min(TrdOne, FMath::Clamp(TrdOne - 15 * FMath::Max(0, Age - 35), 300, TrdOne) * Build / TrdOne) * InjuryWorkPerMille(World, R.Identity.Id) / TrdOne;
		P.Body = Job.bHard ? Fit : (TrdOne + Fit) / 2;
		P.Risk = FMath::Min(TrdOne, Job.Risk + (Seen > 0 ? 500 * Hurt / Seen : 0));
		const int32 Courage = PersonalityAt(World, R, EPersonalityAxis::Courage);
		const int32 Caution = FMath::Clamp(T.MaxCaution / 2 - Courage * T.MaxCaution / 200, 0, T.MaxCaution);
		P.Total = (P.Income * T.WeightIncome + P.Prestige * T.WeightPrestige + P.Taste * T.WeightTaste + P.Body * T.WeightBody - P.Risk * Caution) / TrdOne;
		return P;
	}

	int32 TrdPlanAt(const FSimWorld& World, FLocationId Home)
	{
		return Algo::LowerBoundBy(World.HousePlans, Home.Value, [](const FSimHousePlan& P) { return P.Home.Value; });
	}

	int64 TrdRef(const FSimWorld& World, int64 Reference) { return Reference * PriceLevel(World) / TrdOne; }

	// ---------- Les ateliers ----------
	bool TrdHomeShop(const FSimWorld& World, FLocationId Home)
	{
		for (const FSimShop& S : World.Shops)
		{
			const FNpcRecord* O = S.Owner.IsValid() ? World.FindNpc(S.Owner) : nullptr;
			if (O && O->State.Home == Home) { return true; }
		}
		return false;
	}

	// Vrai : l'atelier est ouvert. Le village decide (le seigneur le fera en 10C) : une place manque, et l'on pense du bien de lui.
	bool TrdOpenShop(FSimWorld& World, FNpcRecord& R)
	{
		const FTradeRules& T = World.Trade;
		const FSimJobDef* Job = FindJob(World, R.State.Job);
		FSimLocation* Home = SimStock::Find(World, R.State.Home);
		FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
		if (!Job || Job->bWorksLand || Job->PlaceType.IsNone() || !Job->CatalogJobIndex.IsValid() || !Home || !Hall) { return false; }
		const int64 Cost = TrdRef(World, T.ShopCost);
		if (TradeYears(World, R, Job->Id) < T.ShopYears || Home->Money < 3 * Cost || TrdHomeShop(World, Home->Id)) { return false; }
		int32 Open = 0, Vacant = INDEX_NONE, Workers = 0, Liked = 0, Asked = 0;
		for (int32 i = 0; i < World.Shops.Num(); ++i)
		{
			const FSimLocation* L = FindLocation(World, World.Shops[i].Place);
			if (!L || L->Job != Job->Id) { continue; }
			if (World.Shops[i].Owner.IsValid()) { ++Open; } else if (Vacant == INDEX_NONE) { Vacant = i; }
		}
		for (const FNpcRecord& O : World.Population)
		{
			if (!IsSimulatedNpc(O) || O.Identity.Id == R.Identity.Id) { continue; }
			Workers += O.State.Job == Job->Id ? 1 : 0;
			const int32 Opinion = Asked < 40 ? GetOpinion(World, O.Identity.Id, R.Identity.Id, World.Now) : 0;
			if (Opinion != 0) { ++Asked; Liked += Opinion; }
		}
		if (Open >= T.MaxShopsPerJob || Workers < 2 * (Open + 1) || Liked < 0 || !GuildAllowsShop(World, R, *Job)) { ++World.TradeStats.ShopsRefused; return false; }

		const FIntVector At = Home->PositionMeters;
		const FLocationId HomeId = Home->Id;
		FLocationId Place;
		if (Vacant != INDEX_NONE)
		{
			Place = World.Shops[Vacant].Place;
			SimStock::Find(World, Place)->PositionMeters = At;
		}
		else
		{
			// Un lieu de plus : les pointeurs vers World.Locations ne valent plus rien apres cette ligne.
			FSimLocation& L = World.Locations.AddDefaulted_GetRef();
			L.Id.Value = (uint32)World.Locations.Num();
			L.Kind = ELocationKind::Workplace;
			L.PositionMeters = At;                                  // chez lui : la forge est dans la cour
			L.Job = Job->Id;
			L.PlaceType = Job->PlaceType;
			L.PlaceTypeIndex = World.Catalog.IsValid() ? World.Catalog->FindPlaceType(Job->PlaceType) : FPlaceTypeIndex();
			Place = L.Id;
			Vacant = World.Shops.AddDefaulted();
		}
		FSimShop& S = World.Shops[Vacant];
		S.Place = Place;
		S.Owner = R.Identity.Id;
		S.SinceDay = S.LastGainDay = TrdToday(World);
		// Le bois et le droit de s'installer vont a la halle, le reste est la caisse du nouvel atelier.
		PayMoney(*SimStock::Find(World, HomeId), *SimStock::Find(World, World.Eco.Hall), Cost);
		PayMoney(*SimStock::Find(World, HomeId), *SimStock::Find(World, Place), Cost);
		++World.TradeStats.ShopsOpened;
		return true;
	}

	void TrdCloseShops(FSimWorld& World)
	{
		for (FSimShop& S : World.Shops)
		{
			if (!S.Owner.IsValid()) { continue; }
			const FNpcRecord* O = World.FindNpc(S.Owner);
			FSimLocation* Place = SimStock::Find(World, S.Place);
			const bool bKeeps = O && IsSimulatedNpc(*O) && Place && O->State.Job == Place->Job;
			if (bKeeps && TrdToday(World) - S.LastGainDay < World.Trade.ShopIdleDays) { continue; }
			if (Place && Place->Occupants > 0) { continue; }        // quelqu'un y finit son travail : on verra demain
			FSimLocation* Home = O ? SimStock::Find(World, O->State.Home) : nullptr;
			FSimLocation* To = Home && Home->Kind == ELocationKind::House && Home->Mouths > 0 ? Home : SimStock::Find(World, World.Eco.Hall);
			while (Place && To && Place->Stock.Num() > 0)
			{
				const FSimStockLine Line = Place->Stock[0];
				if (!Line.GoodIndex.IsValid() || SimStock::Move(World, *Place, *To, Line.GoodIndex, Line.Quantity) == 0) { break; }
			}
			if (Place && To) { To->Money += Place->Money; Place->Money = 0; }
			S.Owner = FNpcId();
			++World.TradeStats.ShopsClosed;
		}
	}

	// ---------- Une fois par saison ----------
	void TrdHardship(FSimWorld& World)
	{
		TSet<uint32> Hungry;
		for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.State.HungryDays > 0) { Hungry.Add(R.State.Home.Value); } }
		World.HousePlans.RemoveAll([&](const FSimHousePlan& P) { const FSimLocation* L = FindLocation(World, P.Home); return !L || L->Mouths == 0; });
		for (const FSimLocation& L : World.Locations)
		{
			if (L.Kind != ELocationKind::House || L.Mouths == 0) { continue; }
			const int32 Purse = (int32)FMath::Clamp<int64>(L.Money, MIN_int32, MAX_int32);
			const int32 At = TrdPlanAt(World, L.Id);
			if (!World.HousePlans.IsValidIndex(At) || World.HousePlans[At].Home != L.Id)
			{
				FSimHousePlan New;
				New.Home = L.Id;
				New.Purse = Purse;
				World.HousePlans.Insert(New, At);
				continue;
			}
			FSimHousePlan& P = World.HousePlans[At];
			// Perdre de l'argent quand on en a beaucoup n'est pas un malheur.
			const bool bBad = Hungry.Contains(L.Id.Value) || (Purse < P.Purse && Purse < TrdRef(World, World.Trade.PoorPerMouth) * L.Mouths);
			P.BadSeasons = bBad ? (uint8)FMath::Min(255, P.BadSeasons + 1) : 0;
			P.Purse = Purse;
		}
	}

	void TrdChangeJobs(FSimWorld& World)
	{
		const FTradeRules& T = World.Trade;
		TArray<int32> Capacity, Workers;
		int32 Inhabitants = 0;
		Workers.SetNumZeroed(World.Jobs.Num());
		for (const FNpcRecord& R : World.Population)
		{
			if (!R.State.bAlive || R.Identity.Kind != ENpcKind::Npc) { continue; }
			++Inhabitants;
			if (Workers.IsValidIndex(TrdJobIndex(R))) { ++Workers[TrdJobIndex(R)]; }
		}
		CountJobPlaces(World, Inhabitants, Capacity);
		const int32 Labourer = LabourerJob(World), Today = TrdToday(World), NumJobs = NumOpenJobs(World);
		for (FNpcRecord& R : World.Population)
		{
			const int32 Mine = TrdJobIndex(R), Age = R.GetAgeYears(World.Now);
			if (!IsSimulatedNpc(R) || !World.Jobs.IsValidIndex(Mine) || Mine == Labourer || FindOutlaw(World, R.Identity.Id)) { continue; }
			World.TradeStats.AdultDays += SimCalendar::DaysPerYear / 4;
			if (Age < T.MinAge || Age > T.MaxAge) { continue; }
			const FSimHousePlan* Plan = FindHousePlan(World, R.State.Home);
			ETradeCause Cause = ETradeCause::None;
			if (InjuryWorkPerMille(World, R.Identity.Id) < T.InjuredBelow && World.Jobs[Mine].bHard) { Cause = ETradeCause::Injury; }
			else if (Plan && Plan->BadSeasons >= T.BadSeasons) { Cause = ETradeCause::Hardship; }
			else if (TrdDraw(World, 2, R.Identity.Id.Value, (uint64)Today) < T.OfferPerMille) { Cause = ETradeCause::Offer; }
			if (Cause == ETradeCause::None) { continue; }
			++World.TradeStats.Thought;
			const FTrdPull Old = TrdAttraction(World, R, Mine, 450);
			FTrdPull Best;
			int32 To = INDEX_NONE;
			for (int32 J = 0; J < NumJobs; ++J)
			{
				if (J == Mine || Workers[J] >= Capacity[J] || World.Jobs[J].WorkersPerThousand <= 0) { continue; }
				if (World.Jobs[J].bWorksLand && !FindParcel(World, R.State.Home)) { continue; }   // pas de terre : pas de paysan
				const FTrdPull P = TrdAttraction(World, R, J, Old.Income);   // il ne connait personne : il croit que c'est comme chez lui
				if (To == INDEX_NONE || P.Total > Best.Total) { Best = P; To = J; }
			}
			if (To == INDEX_NONE) { continue; }
			// Ce qu'il perd : son savoir-faire, ses annees, et la paix a la maison.
			const FNpcSkill* Before = R.FindSkill(TrdSkill(World.Jobs[To].Id));
			const int32 Start = Before ? TradeSpeed(T, Before->Experience, Before->Mastery != 0) : T.LateStart;
			const int32 Cost = FMath::Max(0, TradeSpeedOf(World, R) - Start) / FMath::Max(1, T.LostSkillShare) + T.CostPerYearOver20 * (Age - T.MinAge)
				+ (HouseholdHead(World, R.State.Home) != R.Identity.Id ? T.FamilyCost : 0);
			if ((Best.Total - Cost) * TrdOne <= Old.Total * T.MustBeat) { continue; }

			if (!Before)
			{
				FNpcSkill& New = R.State.Skills.AddDefaulted_GetRef();
				New.Skill = TrdSkill(World.Jobs[To].Id);
				New.Mastery = 1;                                    // venu sur le tard
			}
			FSimTradeChange C;
			C.Npc = R.Identity.Id;
			C.Day = Today;
			C.From = (uint8)Mine;
			C.To = (uint8)To;
			C.Cause = Cause;
			C.Old = (int16)Old.Total;
			C.New = (int16)Best.Total;
			C.Cost = (int16)Cost;
			C.Income = (int16)Best.Income;
			C.Prestige = (int16)Best.Prestige;
			C.Taste = (int16)Best.Taste;
			C.Body = (int16)Best.Body;
			C.Risk = (int16)Best.Risk;
			if (World.TradeStats.Log.Num() < 20) { World.TradeStats.Log.Add(C); }
			++World.TradeStats.Changes;
			++World.TradeStats.ByCause[(int32)Cause];
			--Workers[Mine];
			++Workers[To];
			RemovePausedWork(World, R.Identity.Id);
			R.State.Job = World.Jobs[To].Id;                        // l'ancien savoir reste : s'il y revient, il ne repart pas de zero
		}
	}

	// Le surplus. Le projet le plus fort l'emporte ; son poids vient des valeurs du chef de maison.
	void TrdSavings(FSimWorld& World)
	{
		const FTradeRules& T = World.Trade;
		const int32 Today = TrdToday(World);
		const int32 Existing = World.HousePlans.Num();
		for (int32 i = 0; i < Existing; ++i)
		{
			const FLocationId Id = World.HousePlans[i].Home;
			FSimLocation* L = SimStock::Find(World, Id);
			FNpcRecord* Head = World.FindNpc(HouseholdHead(World, Id));
			const int64 Floor = TrdRef(World, T.SaveFromPerMouth) * (L ? L->Mouths : 0);
			if (!L || !Head || L->Money <= Floor) { World.HousePlans[i].Saving = ESaving::None; continue; }
			const int64 Surplus = L->Money - Floor;

			bool bGrown = false, bChild = false;
			for (const FNpcRecord& R : World.Population)
			{
				if (R.State.Home != Id || !IsSimulatedNpc(R)) { continue; }
				const int32 Age = R.GetAgeYears(World.Now);
				bGrown |= Age >= 14 && Age < 25 && !R.State.Spouse.IsValid();
				bChild |= Age >= 7 && Age < 12;
			}
			const int32 Honour = ValueAt(World, *Head, ESimValue::Honour), Faith = ValueAt(World, *Head, ESimValue::Faith);
			const int32 Family = ValueAt(World, *Head, ESimValue::Family), Money = ValueAt(World, *Head, ESimValue::Money);
			const bool bLand = FindParcel(World, Id) != nullptr;
			int32 W[(int32)ESaving::Count] = {};
			uint8 Why[(int32)ESaving::Count] = {};
			auto Put = [&](ESaving S, int32 Weight, int32 Value) { W[(int32)S] = Weight; Why[(int32)S] = (uint8)Value; };
			Put(ESaving::Reserve, 250 + HouseholdPrudence(World, Id) / 5, 0);
			if (bLand && AnimalsOn(World) && SimStock::Count(*L, World.Eco.BeastGood[EBeast::Cow]) == 0) { Put(ESaving::Beast, 600, 0); }
			if (!bLand) { Put(ESaving::Land, 200 + 4 * Family, (int32)ESimValue::Family + 1); }
			const FSimJobDef* Job = FindJob(World, Head->State.Job);
			if (Job && !Job->bWorksLand && !Job->PlaceType.IsNone() && Job->CatalogJobIndex.IsValid() && !TrdHomeShop(World, Id) && TradeYears(World, *Head, Job->Id) >= T.ShopYears)
			{
				Put(ESaving::Workshop, 300 + 5 * Money, (int32)ESimValue::Money + 1);
			}
			if (bGrown) { Put(ESaving::Dowry, 250 + 4 * Family, (int32)ESimValue::Family + 1); }
			if (bChild) { Put(ESaving::School, 100 + 4 * Family, (int32)ESimValue::Family + 1); }
			Put(ESaving::Gift, 7 * Faith, (int32)ESimValue::Faith + 1);
			Put(ESaving::Feast, 3 * Honour + 3 * PersonalityAt(World, *Head, EPersonalityAxis::Sociability), (int32)ESimValue::Honour + 1);
			Put(ESaving::Treasure, 7 * Money, (int32)ESimValue::Money + 1);
			int32 Best = 0;
			for (int32 s = 1; s < (int32)ESaving::Count; ++s)
			{
				if (W[s] <= 0) { continue; }
				W[s] += TrdDraw(World, 10 + s, Id.Value, (uint64)Today, 200) - 100;
				if (Best == 0 || W[s] > W[Best]) { Best = s; }
			}
			FSimHousePlan& P = World.HousePlans[i];
			if (P.Saving != (ESaving)Best) { P.Saving = (ESaving)Best; P.SinceDay = Today; }
			P.Reason = Why[Best];
			++World.TradeStats.Saving[Best];

			if (P.Saving == ESaving::Workshop) { TrdOpenShop(World, *Head); }
			else if (P.Saving == ESaving::Gift)
			{
				// Au plus pauvre de ceux qu'il connait.
				FLocationId Poor;
				int64 Least = 0;
				for (const FNpcRecord& O : World.Population)
				{
					const FSimLocation* H = IsSimulatedNpc(O) && O.State.Home != Id ? FindLocation(World, O.State.Home) : nullptr;
					if (H && H->Kind == ELocationKind::House && H->Money < Least && TrdKnows(World, *Head, O)) { Least = H->Money; Poor = H->Id; }
				}
				if (FSimLocation* To = Poor.IsValid() ? SimStock::Find(World, Poor) : nullptr)
				{
					PayMoney(*L, *To, Surplus * T.SpendPerMille / TrdOne);
					const FNpcId Thankful = HouseholdHead(World, Poor);
					if (Thankful.IsValid()) { AddFeeling(World, Thankful, EEmotion::Gratitude, 300, EFeelingCause::HelpReceived, Head->Identity.Id.Value); }
					++World.TradeStats.Gifts;
				}
			}
			else if (P.Saving == ESaving::Feast)
			{
				FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
				const int64 Price = Hall && World.DrinkGood.IsValid() ? FMath::Max<int64>(1, HallPrice(World, World.DrinkGood)) : 0;
				const int32 Mugs = Price > 0 ? (int32)FMath::Min<int64>(SimStock::Count(*Hall, World.DrinkGood), Surplus * T.SpendPerMille / TrdOne / Price) : 0;
				if (Mugs >= L->Mouths)
				{
					SimStock::Consume(World, *Hall, World.DrinkGood, Mugs);
					PayMoney(*L, *Hall, Mugs * Price);
					for (FNpcRecord& R : World.Population)
					{
						if (R.State.Home == Id && IsSimulatedNpc(R)) { R.Needs[(int32)ENeed::Stress].SetValue(R.Needs[(int32)ENeed::Stress].ValueAt(World.Now) / 2, World.Now); }
					}
					++World.TradeStats.Feasts;
				}
			}
		}
	}

	// ---------- Les petites fonctions ----------
	void TrdOffices(FSimWorld& World)
	{
		World.TownDuties.RemoveAll([&](const FSimTownDuty& O)
		{
			const FNpcRecord* R = World.FindNpc(O.Holder);
			return O.Kind == ETownDuty::HealerDay || !R || !IsSimulatedNpc(*R) || R->GetAgeYears(World.Now) > 65 || FindOutlaw(World, O.Holder);
		});
		if (World.MouthsTotal < World.Craft.EssentialFrom) { return; }
		for (int32 k = 0; k <= (int32)ETownDuty::Crier; ++k)
		{
			const ETownDuty Kind = (ETownDuty)k;
			FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
			if (!DutyHolder(World, Kind).IsValid())
			{
				// Le crieur aime le monde ; le bourreau est celui que cela derange le moins ; le fossoyeur a besoin d'argent.
				const FNpcRecord* Best = nullptr;
				int32 BestScore = MIN_int32;
				for (const FNpcRecord& R : World.Population)
				{
					const int32 Age = R.GetAgeYears(World.Now);
					if (!IsSimulatedNpc(R) || Age < 20 || Age > 60 || FindOutlaw(World, R.Identity.Id)) { continue; }
					if (World.TownDuties.ContainsByPredicate([&](const FSimTownDuty& O) { return O.Holder == R.Identity.Id; })) { continue; }
					const FSimLocation* Home = FindLocation(World, R.State.Home);
					int32 Score = Home && Home->Money < 0 ? 100 : 0;
					if (Kind == ETownDuty::Crier) { Score += 2 * PersonalityAt(World, R, EPersonalityAxis::Sociability); }
					else if (Kind == ETownDuty::Executioner) { Score += 2 * PersonalityAt(World, R, EPersonalityAxis::Aggressiveness); }
					else { Score += PersonalityAt(World, R, EPersonalityAxis::Discipline); }
					if (Score > BestScore) { BestScore = Score; Best = &R; }
				}
				if (!Best) { continue; }
				FSimTownDuty O;
				O.Holder = Best->Identity.Id;
				O.Day = TrdToday(World);
				O.Kind = Kind;
				World.TownDuties.Add(O);
			}
			const FNpcRecord* R = World.FindNpc(DutyHolder(World, Kind));
			FSimLocation* Home = R ? SimStock::Find(World, R->State.Home) : nullptr;
			if (Hall && Home) { PayMoney(*Hall, *Home, FMath::Clamp<int64>(TrdRef(World, (int64)World.Economy.TownWagePerDay * World.Trade.OfficePayDays), 0, FMath::Max<int64>(0, Hall->Money))); }
		}
	}
}

// =====================================================================
//  Le savoir-faire
// =====================================================================
bool TradeOn(const FSimWorld& World) { return CraftOn(World) && World.Trade.bEnabled; }

int32 TradeSpeed(const FTradeRules& T, int64 Minutes, bool bLate)
{
	const int64 Year = FMath::Max(1, T.MinutesPerYear);
	if (bLate)
	{
		// Venu sur le tard : 700, puis 100 par an, jusqu'au niveau d'un debutant forme.
		const int64 Behind = (int64)(TrdOne - T.LateStart) * Year / FMath::Max(1, T.LateYearly);
		if (Minutes < Behind) { return T.LateStart + (int32)(Minutes * T.LateYearly / Year); }
		Minutes -= Behind;
	}
	return TrdOne + (int32)(T.GainPerMille * Minutes / (Minutes + T.HalfYears * Year));
}

int32 TradeSpeedOf(const FSimWorld& World, const FNpcRecord& R)
{
	const FNpcSkill* S = TradeOn(World) && R.State.Job.IsValid() ? R.FindSkill(TrdSkill(R.State.Job)) : nullptr;
	return S ? TradeSpeed(World.Trade, S->Experience, S->Mastery != 0) : TrdOne;
}

int32 FieldSkillPerMille(const FSimWorld& World, const FNpcRecord& R)
{
	const FSimJobDef* Job = FindJob(World, R.State.Job);
	return Job && Job->bWorksLand ? TradeSpeedOf(World, R) : TrdOne;
}

int32 TradeYears(const FSimWorld& World, const FNpcRecord& R, FJobId Job)
{
	const FNpcSkill* S = Job.IsValid() ? R.FindSkill(TrdSkill(Job)) : nullptr;
	return S ? (int32)(S->Experience / (uint32)FMath::Max(1, World.Trade.MinutesPerYear)) : 0;
}

void TradePractice(FSimWorld& World, FNpcRecord& R, int32 Minutes)
{
	if (!TradeOn(World) || !R.State.Job.IsValid() || Minutes <= 0) { return; }
	FNpcSkill* S = R.FindSkill(TrdSkill(R.State.Job));
	if (!S)
	{
		S = &R.State.Skills.AddDefaulted_GetRef();
		S->Skill = TrdSkill(R.State.Job);
	}
	S->Experience = (uint32)FMath::Min<uint64>((uint64)S->Experience + (uint64)Minutes, MAX_int32);
}

void SeedTrades(FSimWorld& World)
{
	if (!TradeOn(World) || World.bTradesSeeded) { return; }
	World.bTradesSeeded = true;
	TrdGiveBodies(World);
	for (FNpcRecord& R : World.Population)
	{
		if (!IsSimulatedNpc(R) || !R.State.Job.IsValid()) { continue; }
		const int32 Years = FMath::Clamp(R.GetAgeYears(World.Now) - 16, 0, 44);
		if (FNpcSkill* Old = R.FindSkill(TrdSkill(R.State.Job))) { Old->Experience = 0; }   // l'histoire recommence
		TradePractice(World, R, Years * World.Trade.MinutesPerYear);
	}
}

// =====================================================================
//  La qualite
// =====================================================================
EQuality QualityFromNote(const FTradeRules& T, int32 Note)
{
	return Note >= T.ExcellentFrom ? EQuality::Excellent : Note >= T.GoodFrom ? EQuality::Good : Note < T.PoorBelow ? EQuality::Poor : EQuality::Common;
}

EQuality CraftQuality(FSimWorld& World, const FSimLocation& Shop, const FNpcRecord& Maker, const FSimRecipeDef& Recipe, FGoodIndex Good)
{
	if (!TradeOn(World) || !Good.IsValid() || BeastOf(World, Good) != INDEX_NONE) { return EQuality::Common; }
	// Ce qui s'use porte une qualite : les outils, et ce qu'une maison remplace. Le grain, le bois et la farine jamais.
	bool bMade = World.Catalog->Good(Good).MaxDurability > 0;
	for (const FGoodIndex G : World.Eco.LackGood) { bMade |= G == Good; }
	if (!bMade) { return EQuality::Common; }

	const FTradeRules& T = World.Trade;
	int32 Tool = 0;
	for (const FSimToolNeed& Need : Recipe.Tools)
	{
		const int32 Line = SimStock::FindTool(World, Shop, Need.TagBit);
		if (Line != INDEX_NONE) { Tool += T.Quality[Shop.Stock[Line].Quality].ToolBonus; }
	}
	Tool = Recipe.Tools.Num() > 0 ? Tool / Recipe.Tools.Num() : 0;
	const int32 Today = TrdToday(World);
	const uint64 Piece = SimSeed::Combine(SimSeed::Combine(Good.Value, (uint64)World.Now), Maker.Identity.Id.Value);
	const int32 Stuff = TrdDraw(World, 30, Shop.Id.Value, (uint64)(Today / 7), 2 * T.Stuff) - T.Stuff;   // le lot de la semaine
	const int32 Luck = TrdDraw(World, 31, Shop.Id.Value, Piece, 2 * T.Luck) - T.Luck;
	const EQuality Q = QualityFromNote(T, TradeSpeedOf(World, Maker) + Tool + Stuff + Luck + GuildQualityPerMille(World, Maker) - TrdOne);   // phase 11C : la guilde surveille l'ouvrage
	++World.TradeStats.Made[(int32)Q];
	return Q;
}

int32 QualityPricePerMille(const FSimWorld& World, const FSimLocation& Location, FGoodIndex Good, int32 Quantity)
{
	if (!TradeOn(World) || Quantity <= 0) { return TrdOne; }
	int64 Sum = 0;
	int32 Left = Quantity;
	for (const FSimStockLine& Line : Location.Stock)
	{
		if (Line.GoodIndex != Good || Left <= 0) { continue; }
		const int32 Part = FMath::Min(Left, Line.Quantity);
		Sum += (int64)Part * World.Trade.Quality[Line.Quality].PricePerMille;
		Left -= Part;
	}
	return (int32)((Sum + (int64)Left * TrdOne) / Quantity);
}

const TCHAR* QualityName(EQuality Quality)
{
	switch (Quality)
	{
	case EQuality::Poor:      return TEXT("mauvais");
	case EQuality::Good:      return TEXT("bon");
	case EQuality::Excellent: return TEXT("excellent");
	default:                  return TEXT("ordinaire");
	}
}

// =====================================================================
//  Atelier, foyer, guerisseur
// =====================================================================
const FSimShop* FindShopOf(const FSimWorld& World, const FNpcRecord& R)
{
	for (const FSimShop& S : World.Shops)
	{
		if (!S.Owner.IsValid()) { continue; }
		const FSimLocation* L = FindLocation(World, S.Place);
		if (!L || L->Job != R.State.Job) { continue; }
		const FNpcRecord* Owner = S.Owner == R.Identity.Id ? &R : World.FindNpc(S.Owner);
		if (Owner && Owner->State.Home == R.State.Home) { return &S; }
	}
	return nullptr;
}

const FSimHousePlan* FindHousePlan(const FSimWorld& World, FLocationId Home)
{
	const int32 At = TrdPlanAt(World, Home);
	return World.HousePlans.IsValidIndex(At) && World.HousePlans[At].Home == Home ? &World.HousePlans[At] : nullptr;
}

void TradeShopGain(FSimWorld& World, FLocationId Shop)
{
	for (FSimShop& S : World.Shops) { if (S.Place == Shop) { S.LastGainDay = TrdToday(World); return; } }
}

bool IsHealer(const FSimWorld& World, const FNpcRecord& R)
{
	const FSimJobDef* Job = TradeOn(World) ? FindJob(World, R.State.Job) : nullptr;
	return Job && Job->Name == TEXT("Healer");
}

bool HealerCanVisit(const FSimWorld& World, const FNpcRecord& R)
{
	if (!IsHealer(World, R)) { return true; }
	if (FindVisibleIllness(World, R.Identity.Id)) { return false; }   // malade lui-meme : il ne porte pas la grippe de maison en maison
	for (const FSimTownDuty& O : World.TownDuties)
	{
		if (O.Kind == ETownDuty::HealerDay && O.Holder == R.Identity.Id && O.Day == TrdToday(World)) { return O.Count < World.Trade.HealerVisits; }
	}
	return true;
}

bool HasHealer(const FSimWorld& World)
{
	if (!TradeOn(World)) { return false; }
	for (const FNpcRecord& R : World.Population)
	{
		if (IsSimulatedNpc(R) && IsHealer(World, R) && !FindVisibleIllness(World, R.Identity.Id) && !IsBedridden(World, R.Identity.Id)) { return true; }
	}
	return false;
}

void NoteHealerVisit(FSimWorld& World, const FNpcRecord& R, FLocationId PatientHome)
{
	if (!IsHealer(World, R)) { return; }
	++World.TradeStats.HealerVisits;
	if (PatientHome != R.State.Home)
	{
		FSimLocation* From = SimStock::Find(World, PatientHome);
		FSimLocation* To = SimStock::Find(World, R.State.Home);
		const int64 Fee = TrdRef(World, World.Trade.HealerFee);
		if (From && To && From->Money >= 3 * Fee) { PayMoney(*From, *To, Fee); ++World.TradeStats.HealerPaid; }
		else if (From && To)
		{
			for (const FGoodIndex Food : World.Eco.Foods) { if (SimStock::Move(World, *From, *To, Food, 1) > 0) { ++World.TradeStats.HealerFed; break; } }
		}
	}
	const int32 Today = TrdToday(World);
	for (FSimTownDuty& O : World.TownDuties)
	{
		if (O.Kind != ETownDuty::HealerDay || O.Holder != R.Identity.Id) { continue; }
		O.Count = O.Day == Today ? (uint8)(O.Count + 1) : 1;
		O.Day = Today;
		return;
	}
	FSimTownDuty New;
	New.Holder = R.Identity.Id;
	New.Day = Today;
	New.Kind = ETownDuty::HealerDay;
	New.Count = 1;
	World.TownDuties.Add(New);
}

FNpcId DutyHolder(const FSimWorld& World, ETownDuty Kind)
{
	for (const FSimTownDuty& O : World.TownDuties) { if (O.Kind == Kind) { return O.Holder; } }
	return FNpcId();
}

void TradeVillageDay(FSimWorld& World, const FSimDate& Date)
{
	if (!TradeOn(World) || !World.Eco.IsReady()) { return; }
	if (!World.bTradesSeeded)                                   // une vieille sauvegarde : ni savoir-faire, ni ateliers des metiers nouveaux
	{
		AddMissingWorkplaces(World);
		SeedTrades(World);
	}
	TrdCloseShops(World);
	if (Date.DayOfMonth == 1) { TrdOffices(World); }
	if (Date.DayOfSeason != 0) { return; }
	TrdGiveBodies(World);                                      // les nouveau-nes et les nouveaux venus de la saison
	TrdHardship(World);
	TrdChangeJobs(World);
	TrdSavings(World);
}

// =====================================================================
//  Bilan, controle, sauvegarde
// =====================================================================
const TCHAR* SavingName(ESaving Saving)
{
	static const TCHAR* Names[] = { TEXT("rien"), TEXT("une reserve"), TEXT("une bete"), TEXT("de la terre"), TEXT("un atelier"), TEXT("une dot"),
		TEXT("des dons"), TEXT("l'ecole d'un enfant"), TEXT("une fete"), TEXT("un tresor cache") };
	static_assert(UE_ARRAY_COUNT(Names) == (int32)ESaving::Count, "un nom par projet");
	return Saving < ESaving::Count ? Names[(int32)Saving] : TEXT("?");
}

namespace
{
	const TCHAR* TrdCauseName(ETradeCause C)
	{
		switch (C)
		{
		case ETradeCause::Hardship: return TEXT("deux mauvaises saisons");
		case ETradeCause::Injury:   return TEXT("une sequelle");
		case ETradeCause::Offer:    return TEXT("une place libre");
		default:                    return TEXT("?");
		}
	}

	FString TrdFormatChange(const FSimWorld& World, const FSimTradeChange& C)
	{
		return FString::Printf(TEXT("%u quitte %s pour %s le jour %d (%s) : attrait %d contre %d, cout %d ; revenu cru %d, prestige %d, gout %d, corps %d, risque %d"),
			C.Npc.Value, *World.Jobs[C.From].Name, *World.Jobs[C.To].Name, C.Day, TrdCauseName(C.Cause), C.New, C.Old, C.Cost, C.Income, C.Prestige, C.Taste, C.Body, C.Risk);
	}
}

FString DescribeTrades(const FSimWorld& World)
{
	if (!TradeOn(World)) { return TEXT("Metiers : coupes"); }
	const FTradeStats& S = World.TradeStats;
	const int64 Years = FMath::Max<int64>(1, S.AdultDays / SimCalendar::DaysPerYear);
	const int32 Made = FMath::Max(1, S.Made[0] + S.Made[1] + S.Made[2] + S.Made[3]);
	FString T = FString::Printf(TEXT("Metiers : %d changements (%lld pour 100 000 adultes par an ; malheur %d, sequelle %d, place %d), %d y ont pense ; ateliers ouverts %d, fermes %d, refuses %d ; visites du guerisseur %d, %d payees, %d nourries"),
		S.Changes, (long long)(S.Changes * 100000LL / Years), S.ByCause[1], S.ByCause[2], S.ByCause[3], S.Thought, S.ShopsOpened, S.ShopsClosed, S.ShopsRefused, S.HealerVisits, S.HealerPaid, S.HealerFed);
	T += FString::Printf(TEXT("\nQualite : %d pieces, pour mille : mauvais %lld, ordinaire %lld, bon %lld, excellent %lld ; dons %d, fetes %d ; projets :"), Made,
		(long long)S.Made[(int32)EQuality::Poor] * 1000 / Made, (long long)S.Made[(int32)EQuality::Common] * 1000 / Made,
		(long long)S.Made[(int32)EQuality::Good] * 1000 / Made, (long long)S.Made[(int32)EQuality::Excellent] * 1000 / Made, S.Gifts, S.Feasts);
	for (int32 s = 1; s < (int32)ESaving::Count; ++s) { T += FString::Printf(TEXT(" %s %d ;"), SavingName((ESaving)s), S.Saving[s]); }
	for (int32 i = 0; i < FMath::Min(3, S.Log.Num()); ++i) { T += TEXT("\nMetier : ") + TrdFormatChange(World, S.Log[i]); }
	return T;
}

FString FormatTradeSheet(const FSimWorld& World, FNpcId Id)
{
	const FNpcRecord* R = World.FindNpc(Id);
	if (!R || !TradeOn(World)) { return FString(); }
	FString T;
	if (const FSimJobDef* Job = FindJob(World, R->State.Job))
	{
		const FTrdPull P = TrdAttraction(World, *R, TrdJobIndex(*R), 450);
		T += FString::Printf(TEXT("Metier : %s, %d ans de pratique, vitesse %d ; attrait %d (revenu cru %d, prestige %d, gout %d, corps %d, risque %d)\n"),
			*Job->Name, TradeYears(World, *R, Job->Id), TradeSpeedOf(World, *R), P.Total, P.Income, P.Prestige, P.Taste, P.Body, P.Risk);
	}
	if (const FSimShop* S = FindShopOf(World, *R)) { T += FString::Printf(TEXT("Atelier a la maison : lieu %u, ouvert le jour %d\n"), S->Place.Value, S->SinceDay); }
	for (const FSimTownDuty& O : World.TownDuties)
	{
		if (O.Holder != Id || O.Kind == ETownDuty::HealerDay) { continue; }
		T += FString::Printf(TEXT("Fonction : %s\n"), O.Kind == ETownDuty::Gravedigger ? TEXT("fossoyeur") : O.Kind == ETownDuty::Executioner ? TEXT("bourreau") : TEXT("crieur"));
	}
	if (const FSimHousePlan* P = FindHousePlan(World, R->State.Home))
	{
		static const TCHAR* Values[] = { TEXT("par prudence ou par besoin"), TEXT("par honneur"), TEXT("par foi"), TEXT("pour la famille"), TEXT("par gout de l'argent") };
		if (P->Saving != ESaving::None) { T += FString::Printf(TEXT("Le foyer met de cote pour %s, %s, depuis le jour %d\n"), SavingName(P->Saving), Values[FMath::Min<int32>(P->Reason, 4)], P->SinceDay); }
		if (P->BadSeasons > 0) { T += FString::Printf(TEXT("Mauvaises saisons de suite : %d\n"), P->BadSeasons); }
	}
	if (const FSimHomeNeeds* N = FindHomeNeeds(World, R->State.Home))
	{
		T += FString::Printf(TEXT("Maison : manque%s%s%s%s%s%s ; nuits sans feu %d ; semaines de nourriture pauvre %d\n"), N->Lack == 0 ? TEXT(" rien") : TEXT(""),
			N->Lack & HomeLack::Cloth ? TEXT(" des habits") : TEXT(""), N->Lack & HomeLack::Shoes ? TEXT(" des chaussures") : TEXT(""), N->Lack & HomeLack::Pot ? TEXT(" un pot") : TEXT(""),
			N->Lack & HomeLack::Barrel ? TEXT(" un tonneau") : TEXT(""), N->Lack & HomeLack::Furniture ? TEXT(" un meuble") : TEXT(""), N->Cold, N->PoorWeeks);
	}
	return T;
}

bool ValidateTrades(const FSimWorld& World, FString& OutError)
{
	for (int32 i = 1; i < World.HousePlans.Num(); ++i)
	{
		if (World.HousePlans[i - 1].Home.Value >= World.HousePlans[i].Home.Value) { OutError = TEXT("Projets des foyers hors d'ordre"); return false; }
	}
	for (const FSimShop& S : World.Shops)
	{
		const FSimLocation* L = FindLocation(World, S.Place);
		if (!L || L->Kind != ELocationKind::Workplace) { OutError = FString::Printf(TEXT("Atelier sans lieu : %u"), S.Place.Value); return false; }
	}
	for (const FSimLocation& L : World.Locations)
	{
		for (const FSimStockLine& Line : L.Stock) { if (Line.Quality >= (uint8)EQuality::Count) { OutError = TEXT("Qualite inconnue"); return false; } }
	}
	return true;
}

FArchive& operator<<(FArchive& Ar, FSimHousePlan& P) { return Ar << P.Home << P.Purse << P.SinceDay << P.Saving << P.BadSeasons << P.Reason; }
FArchive& operator<<(FArchive& Ar, FSimShop& S) { return Ar << S.Place << S.Owner << S.SinceDay << S.LastGainDay; }
FArchive& operator<<(FArchive& Ar, FSimTownDuty& O) { return Ar << O.Holder << O.Day << O.Kind << O.Count; }
