#include "Sim/SimHire.h"
#include "Sim/SimWorld.h"
#include "Sim/SimCalendar.h"
#include "Sim/SimDailyLife.h"
#include "Sim/SimUtility.h"
#include "Algo/BinarySearch.h"

// =====================================================================
//  Outils prives. Noms prefixes "Hir" : uniques dans le build unity.
// =====================================================================
namespace
{
	constexpr int32 HirOne = 1000;

	int32 HirToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
	int64 HirWage(const FSimWorld& World) { return FMath::Max<int64>(1, (int64)World.Economy.TownWagePerDay * World.MarketLevel / HirOne); }
	int32 HirAt(const FSimWorld& World, FNpcId Worker)
	{
		return Algo::BinarySearchBy(World.Hires, Worker.Value, [](const FSimHire& H) { return H.Worker.Value; });
	}
	int32 HirSeeker(const FSimWorld& World, FNpcId Npc)
	{
		return Algo::BinarySearchBy(World.Seekers, Npc.Value, [](const FSimSeeker& S) { return S.Npc.Value; });
	}
	const FNpcRecord* HirLive(const FSimWorld& World, FNpcId Id)
	{
		const FNpcRecord* R = Id.IsValid() ? World.FindNpc(Id) : nullptr;
		return R && IsSimulatedNpc(*R) && !FindOutlaw(World, Id) ? R : nullptr;
	}

	// Le patron et l'employe discutent. Le nombre de tours et les concessions sont ceux du marche.
	bool HirDeal(FSimWorld& World, const FNpcRecord& Boss, const FNpcRecord& Worker, int32 Least, int64 Worth, EHireKind Kind)
	{
		FHireStats& Stats = World.HireStats;
		const int32 Opinion = FMath::Clamp(GetOpinion(World, Boss.Identity.Id, Worker.Identity.Id, World.Now), -100, 100);
		if (Opinion <= World.Market.RefuseOpinion || GetOpinion(World, Worker.Identity.Id, Boss.Identity.Id, World.Now) <= World.Market.RefuseOpinion) { return false; }
		// Un bras fort et quelqu'un que l'on estime valent un peu plus.
		const int32 Strong = (int32)Worker.State.Attributes[(int32)EPhysicalAttribute::Strength] - 500;
		const int64 L = FMath::Min<int64>(Worth * (HirOne + Opinion * 2 + FMath::Clamp(Strong, -500, 500) / 4) / HirOne, MAX_int32 / 4);
		++Stats.Asked;
		if (L < Least) { ++Stats.NoDeal; return false; }
		const FHaggle H = HaggleOver(World.Market, FMath::Max(1, Least), (int32)L, 450, 400);
		if (!H.bDeal) { ++Stats.NoDeal; return false; }

		const int32 Today = HirToday(World);
		FSimHire Hire;
		Hire.Boss = Boss.Identity.Id;
		Hire.Worker = Worker.Identity.Id;
		Hire.PayPerDay = H.Price;
		Hire.UntilDay = Today + (Kind == EHireKind::Year ? SimCalendar::DaysPerYear : 0);
		Hire.LastPaidDay = Today;
		Hire.Kind = (uint8)Kind;
		Hire.Meals = Kind == EHireKind::Year ? 1 : 0;
		Stats.YoungestHired = FMath::Min(Stats.YoungestHired, Worker.GetAgeYears(World.Now));
		if (Stats.Story.IsEmpty() && H.Rounds > 1)
		{
			Stats.Story = FString::Printf(TEXT("%u embauche %u pour %d deniers par jour. Il en voulait au moins %d, le patron pouvait aller a %lld. "), Hire.Boss.Value, Hire.Worker.Value, H.Price, Least, (long long)L);
		}
		World.Hires.Insert(Hire, Algo::LowerBoundBy(World.Hires, Hire.Worker.Value, [](const FSimHire& X) { return X.Worker.Value; }));
		if (Kind == EHireKind::Year) { ++Stats.Servants; }
		return true;
	}

	// La paie du soir : de l'argent, sinon du grain, sinon une dette.
	void HirPay(FSimWorld& World, FSimHire& Hire)
	{
		FHireStats& Stats = World.HireStats;
		const FNpcRecord* Boss = HirLive(World, Hire.Boss);
		const FNpcRecord* Worker = HirLive(World, Hire.Worker);
		FSimLocation* From = Boss ? SimStock::Find(World, Boss->State.Home) : nullptr;
		FSimLocation* To = Worker ? SimStock::Find(World, PaidTo(World, *Worker)) : nullptr;   // phase 11C : la paie d'un esclave ne va pas chez lui
		Hire.Worked = 0;
		if (!From || !To || From == To) { return; }
		const int32 Month = FMath::Clamp(SimCalendar::ToDate(World.Now - SimTime::Day).Month, 0, 11);
		++Stats.Days;
		if (Hire.Kind == (uint8)EHireKind::Day) { ++Stats.MonthDays[Month]; Stats.MonthPay[Month] += Hire.PayPerDay; }

		int64 Left = Hire.PayPerDay;
		const int64 Coins = FMath::Clamp<int64>(From->Money, 0, Left);
		PayMoney(*From, *To, Coins);
		Stats.Paid += Coins;
		Left -= Coins;
		const FHomeFood Food = CountHomeFood(World, *From);
		for (int32 c = 1; c < (int32)ECrop::Count && (Left > 0 || Hire.Meals); ++c)
		{
			const FGoodIndex Grain = World.Eco.Crop[c];
			const int64 Price = FMath::Max<int64>(1, GoingPrice(World, Grain));
			const int32 Meal = Hire.Meals && c == (int32)ECrop::Wheat ? World.Hire.MealKg : 0;   // nourri : un kilo de plus
			const int32 Kg = (int32)FMath::Min<int64>(FMath::Max(0, Food.FreeKg[c]), FMath::DivideAndRoundUp<int64>(Left, Price) + Meal);
			const int32 Given = SimStock::Move(World, *From, *To, Grain, Kg);
			Stats.PaidGrain += Given;
			Left -= FMath::Max(0, Given - Meal) * Price;
		}
		if (Left <= 0) { Hire.LastPaidDay = HirToday(World) - 1; Hire.Unpaid = 0; return; }
		Hire.Unpaid = (uint8)FMath::Min(255, Hire.Unpaid + 1);
		if (AddDebt(World, Hire.Boss, Hire.Worker, (int32)Left, (int32)Left, EDebtUnit::Deniers, NextDueDay(World))) { ++Stats.Owed; }
	}
}

const FSimHire* FindHire(const FSimWorld& World, FNpcId Worker)
{
	const int32 At = World.Hires.Num() > 0 ? HirAt(World, Worker) : INDEX_NONE;
	return At != INDEX_NONE ? &World.Hires[At] : nullptr;
}

bool IsHiredBy(const FSimWorld& World, FNpcId Worker, FLocationId Home)
{
	const FSimHire* H = FindHire(World, Worker);
	const FNpcRecord* Boss = H ? World.FindNpc(H->Boss) : nullptr;
	return Boss && Boss->State.bAlive && Home.IsValid() && Boss->State.Home == Home;
}

void HireWorked(FSimWorld& World, FNpcId Worker)
{
	if (const int32 At = HirAt(World, Worker); At != INDEX_NONE) { World.Hires[At].Worked = 1; }
}

bool HireAtDawn(FSimWorld& World, FNpcId Worker)
{
	const int32 At = HirSeeker(World, Worker);
	const FNpcRecord* R = HirLive(World, Worker);
	++World.HireStats.Waits;
	if (!HiresOn(World) || At == INDEX_NONE || !R || FindHire(World, Worker) || World.Wanted.Num() == 0) { return false; }
	// Les patrons passent. Il parle d'abord a celui qui a le plus besoin de lui.
	const int32 N = World.Wanted.Num();
	const int32 Start = (int32)(SimSeed::Combine(Worker.Value, (uint64)HirToday(World)) % (uint64)N);
	int32 Best = INDEX_NONE;
	for (int32 k = 0; k < FMath::Min(N, World.Hire.KnownDraw); ++k)
	{
		const int32 i = (Start + k) % N;
		const FSimWanted& W = World.Wanted[i];
		if (W.Hands > 0 && W.Home != R->State.Home && (Best == INDEX_NONE || W.Worth > World.Wanted[Best].Worth)) { Best = i; }
	}
	const FNpcRecord* Boss = Best != INDEX_NONE ? HirLive(World, HouseholdHead(World, World.Wanted[Best].Home)) : nullptr;
	if (!Boss || !HirDeal(World, *Boss, *R, World.Seekers[At].Least, World.Wanted[Best].Worth, EHireKind::Day)) { return false; }
	--World.Wanted[Best].Hands;
	++World.HireStats.AtSquare;
	World.Seekers.RemoveAt(HirSeeker(World, Worker));
	return true;
}

int32 ServeEnd(FSimWorld& World, FNpcId Worker, FLocationId Place)
{
	FSimLocation* L = SimStock::Find(World, Place);
	if (!L || !IsHiredBy(World, Worker, Place)) { return 0; }
	SimStock::Produce(World, *L, World.Eco.Wood, World.Hire.ServeWood);
	HireWorked(World, Worker);
	return 1;
}

void AddHireOptions(const FSimWorld& World, const FNpcRecord& R, FActivityOptions& Options)
{
	const FHireRules& Rules = World.Hire;
	const int32 Minute = (int32)((World.Now % SimTime::Day) * 1440 / SimTime::Day);
	const int32 Fatigue = R.Needs[(int32)ENeed::Fatigue].ValueAt(World.Now);
	if (const FSimHire* H = FindHire(World, R.Identity.Id))
	{
		// Les champs du patron passent par FindFarmTask. Ici, le domestique : le bois, l'eau, le menage.
		const FNpcRecord* Boss = HirLive(World, H->Boss);
		if (!Boss || H->Kind != (uint8)EHireKind::Year || H->Worked || Minute < 6 * 60 || Minute > 16 * 60) { return; }
		const int32 C[] = { 750, SimUtility::InvQuadratic(Fatigue) };
		FActivityOption& O = Options.AddDefaulted_GetRef();
		O.Option = EActivityOption::Serve;
		O.Choice.Type = ENpcActivity::Serve;
		O.Choice.Location = Boss->State.Home;
		O.Choice.DurationMinutes = Rules.ServeMinutes;
		O.Score = SimUtility::Combine(C, UE_ARRAY_COUNT(C));
		O.AddTerm(EScoreTerm::Urgency, C[0]);
		O.AddTerm(EScoreTerm::Fatigue, C[1]);
		return;
	}
	if (Minute < Rules.WaitFromMinute || Minute > Rules.WaitToMinute || World.Wanted.Num() == 0 || HirSeeker(World, R.Identity.Id) == INDEX_NONE) { return; }
	const FSimLocation* Home = FindLocation(World, R.State.Home);
	const int32 Poor = Home ? (int32)FMath::Clamp<int64>(HirOne - Home->Money * HirOne / (HirWage(World) * Rules.SeekBelowDays), 0, HirOne) : 0;
	const int32 C[] = { 450 + Poor * 4 / 10, SimUtility::InvQuadratic(Fatigue) };
	FActivityOption& O = Options.AddDefaulted_GetRef();
	O.Option = EActivityOption::HireWait;
	O.Choice.Type = ENpcActivity::HireWait;
	O.Choice.Location = World.Eco.Hall;
	O.Choice.DurationMinutes = Rules.WaitMinutes;
	O.Score = SimUtility::Combine(C, UE_ARRAY_COUNT(C));
	O.AddTerm(EScoreTerm::Urgency, C[0]);
	O.AddTerm(EScoreTerm::Fatigue, C[1]);
}

// =====================================================================
//  Le repos : personne n'interdit rien. On vous regarde.
// =====================================================================
namespace
{
	bool HirExcused(const FSimWorld& World, FRecipeIndex Recipe)
	{
		EFarmStep Step;
		if (!Recipe.IsValid() || !FindFarmStep(World, Recipe, Step) || Step != EFarmStep::Harvest) { return false; }
		return World.Weather.IsValid() && World.Weather->DayAt(HirToday(World) + 1).RainMm >= World.Hire.StormMm;   // l'orage menace
	}
}

int32 RestDayPerMille(const FSimWorld& World, const FNpcRecord& R, const FActivityOption& O)
{
	if (!HiresOn(World) || !IsRestDay(World, HirToday(World))) { return HirOne; }
	int32 Seen;                                                  // les temoins attendus : beaucoup au bourg, peu aux champs
	switch (O.Option)
	{
	case EActivityOption::Craft: Seen = 1000; break;
	case EActivityOption::Field:
	case EActivityOption::Help:  Seen = 500; break;
	case EActivityOption::Serve: Seen = 700; break;
	default: return HirOne;                                      // les betes, les soins, la garde, la cuisine : excuses
	}
	if (HirExcused(World, O.Choice.Recipe)) { return HirOne; }
	const int32 Weight = RestDayWeight(World, R);                // phase 11A : le jour saint de certaines ecoles
	return FMath::Max(100, HirOne - (int32)((int64)World.Hire.RestCost * FMath::Clamp(ValueAt(World, R, ESimValue::Faith), 0, 100) / 100 * Seen / HirOne * Weight / HirOne));
}

void RestDaySeen(FSimWorld& World, FNpcId Worker, FRecipeIndex Recipe, FLocationId Place)
{
	if (!HiresOn(World) || !IsRestDay(World, HirToday(World)) || HirExcused(World, Recipe)) { return; }
	const FSimLocation* L = FindLocation(World, Place);
	const FNpcRecord* Me = World.FindNpc(Worker);
	if (!L || !Me || World.Population.Num() == 0) { return; }
	if (L->Kind == ELocationKind::House) { return; }             // la cuisine, chez soi
	TabooBroken(World, Worker, ETaboo::WorkRestDay);
	const FIntPoint At(L->PositionMeters.X, L->PositionMeters.Y);
	const FLocationId MyHome = Me->State.Home;
	const int32 N = World.Population.Num();
	const int32 Start = (int32)(SimSeed::Combine(Worker.Value, (uint64)HirToday(World)) % (uint64)N);
	for (int32 k = 0; k < FMath::Min(N, World.Hire.LookAt); ++k)
	{
		const FNpcRecord& W = World.Population[(Start + k * 7) % N];
		if (!IsSimulatedNpc(W) || W.State.Home == MyHome || W.Identity.Id == Worker || W.GetAgeYears(World.Now) < 12 || ValueAt(World, W, ESimValue::Faith) < World.Hire.RestFaith) { continue; }
		const FIntPoint D = NpcPositionMeters(World, W, World.Now) - At;
		if ((int64)D.X * D.X + (int64)D.Y * D.Y > (int64)World.Hire.RestSeeM * World.Hire.RestSeeM) { continue; }
		MergeOpinion(World, W.Identity.Id, Worker, EOpinionReason::WorkedHoliday, World.Hire.RestOpinion, -World.Hire.RestOpinion * 3, World.Hire.RestDays * SimTime::Day);
		++World.HireStats.RestSeen;
	}
}

// =====================================================================
//  Chaque nuit : la paie, puis qui cherche et qui veut
// =====================================================================
void HireVillageDay(FSimWorld& World)
{
	if (!HiresOn(World))
	{
		World.Hires.Reset();
		World.Seekers.Reset();
		World.Wanted.Reset();
		return;
	}
	const FHireRules& Rules = World.Hire;
	const int32 Today = HirToday(World);

	// 1) La paie d'hier, et les contrats finis.
	for (FSimHire& H : World.Hires) { if (H.Worked) { HirPay(World, H); } }
	for (int32 i = World.Hires.Num() - 1; i >= 0; --i)
	{
		const FSimHire H = World.Hires[i];
		const FNpcRecord* Boss = HirLive(World, H.Boss);
		const FNpcRecord* Worker = HirLive(World, H.Worker);
		const bool bUnpaid = H.Unpaid >= Rules.LeaveUnpaidDays;
		if (Boss && Worker && !bUnpaid && Boss->State.Home != Worker->State.Home && H.UntilDay >= Today) { continue; }
		if (Boss && Worker && Boss->State.Home != Worker->State.Home)
		{
			if (H.Unpaid > 0) { MergeOpinion(World, H.Worker, H.Boss, EOpinionReason::BadBoss, bUnpaid ? -12 : -5, 30, 2 * SimTime::Year); }
			else if (H.Kind == (uint8)EHireKind::Year) { MergeOpinion(World, H.Worker, H.Boss, EOpinionReason::GoodBoss, 10, 20, 2 * SimTime::Year); }
			else if (H.LastPaidDay == Today - 1) { MergeOpinion(World, H.Worker, H.Boss, EOpinionReason::GoodBoss, 1, 8, SimTime::Year); }
		}
		World.HireStats.Left += bUnpaid ? 1 : 0;
		World.Hires.RemoveAt(i);
	}
	World.Seekers.Reset();
	World.Wanted.Reset();
	if (IsRestDay(World, Today)) { return; }

	// 2) Combien de bras dans chaque maison ?
	TArray<int32> Hands;
	Hands.SetNumZeroed(World.Locations.Num() + 1);
	for (const FNpcRecord& R : World.Population)
	{
		if (!IsSimulatedNpc(R) || !Hands.IsValidIndex((int32)R.State.Home.Value)) { continue; }
		const int32 Age = R.GetAgeYears(World.Now);
		Hands[(int32)R.State.Home.Value] += Age >= World.Farm.MinWorkAge && Age <= World.Farm.MaxWorkAge && !FindHire(World, R.Identity.Id) ? 1 : 0;
	}

	// 3) Ce que vaut une journee chez soi, et chez qui le travail deborde.
	const int64 Wage = HirWage(World);
	TMap<uint32, int32> OwnField;                                // recherche seulement
	for (const FSimParcel& P : World.Parcels)
	{
		if (!P.Home.IsValid() || !Hands.IsValidIndex((int32)P.Home.Value)) { continue; }
		int32 Late = 0, Need = 0;
		const int64 Worth = FarmDayWorth(World, P, FMath::Max(1, Hands[(int32)P.Home.Value]), Late, Need);
		if (Worth <= 0) { continue; }
		const int32 Month = FMath::Clamp(SimCalendar::ToDate(World.Now).Month, 0, 11);   // 0 : janvier
		++World.HireStats.MonthFields[Month];
		World.HireStats.MonthWorth[Month] += Worth;
		OwnField.Add(P.Home.Value, (int32)FMath::Min<int64>(Worth * FMath::Min(HirOne, Late) / HirOne, MAX_int32 / 4));
		const FSimLocation* Home = FindLocation(World, P.Home);
		if (!Home || Late < Rules.LateFrom) { continue; }
		++World.HireStats.MonthLate[Month];
		const int64 L = FMath::Min3(Worth * FMath::Min(HirOne, Late) / HirOne, Home->Money / Rules.PurseShare, Wage * Rules.WageMax / HirOne);
		if (L < Wage * Rules.IdlePerMille / HirOne) { ++World.HireStats.MonthPoor[Month]; continue; }
		FSimWanted& W = World.Wanted.AddDefaulted_GetRef();
		W.Home = P.Home;
		W.Worth = (int32)FMath::Min<int64>(L, MAX_int32 / 4);
		W.Hands = FMath::Clamp(Need, 1, Rules.MaxHands);
	}
	const bool bServants = Today % 7 == (World.Market.RestDay + 1) % 7;
	if (World.Wanted.Num() == 0 && !bServants) { return; }

	// 4) Qui cherche ? Pas le garde ni le guerisseur, pas l'artisan qui a de l'ouvrage, pas le riche.
	TMap<uint32, bool> ShopBusy;
	const int64 Bread = FMath::Max<int64>(1, GoingPrice(World, World.Eco.Crop[(int32)ECrop::Wheat]));
	for (const FNpcRecord& R : World.Population)
	{
		if (!IsSimulatedNpc(R)) { continue; }
		const int32 Age = R.GetAgeYears(World.Now);
		if (Age < FMath::Max(12, Rules.MinAge) || Age > Rules.MaxAge) { continue; }
		const FSimLocation* Home = FindLocation(World, R.State.Home);
		if (!Home || Home->Money > Wage * Rules.SeekBelowDays) { continue; }
		const FSimJobDef* Job = FindJob(World, R.State.Job);
		if ((Job && (Job->bTownPaid || Job->bClergy)) || IsNoble(World, R) || FindHire(World, R.Identity.Id) || FindHeld(World, R.Identity.Id) || FindOutlaw(World, R.Identity.Id) || IsTravelling(World, R.Identity.Id) || IsBedridden(World, R.Identity.Id)) { continue; }
		int64 Otherwise = Wage * Rules.IdlePerMille / HirOne;
		const bool bCraft = Job && !Job->bWorksLand && !Job->bLabourer && !FindAdventurer(World, R.Identity.Id);   // entre deux contrats, un aventurier fait des journees
		const bool bFree = !R.State.Spouse.IsValid() && !bCraft && (Age <= Rules.ServantMaxAge || !FindParcel(World, R.State.Home));
		if (Job && !Job->bWorksLand && !Job->bLabourer)
		{
			const FSimLocation* Shop = FindLocation(World, FindWorkplaceOf(World, R));
			if (Shop)
			{
				bool* Busy = ShopBusy.Find(Shop->Id.Value);
				if (!Busy) { Busy = &ShopBusy.Add(Shop->Id.Value, FindShopRecipe(World, *Shop).IsValid()); }
				if (*Busy) { Otherwise = Wage; }
			}
		}
		if (const int32* Own = OwnField.Find(R.State.Home.Value)) { Otherwise = FMath::Max<int64>(Otherwise, *Own); }
		FSimSeeker& S = World.Seekers.AddDefaulted_GetRef();
		S.Npc = R.Identity.Id;
		S.bYear = bFree ? 1 : 0;
		S.Least = (int32)FMath::Clamp<int64>(FMath::Max<int64>(Otherwise, 3 * Bread), 1, MAX_int32 / 4);
	}
	World.Seekers.Sort([](const FSimSeeker& A, const FSimSeeker& B) { return A.Npc.Value < B.Npc.Value; });

	// Ceux qu'il connait, le plus estime d'abord. Seize regardes, quatre interroges.
	auto AskKnown = [&World, &Rules, Today](const FNpcRecord& Boss, int64 Worth, EHireKind Kind) -> bool
	{
		const int32 N = World.Seekers.Num();
		if (N == 0) { return false; }
		const int32 Start = (int32)(SimSeed::Combine(Boss.Identity.Id.Value, (uint64)Today) % (uint64)N);
		TArray<TPair<int32, int32>, TInlineAllocator<16>> Known;
		for (int32 k = 0; k < FMath::Min(N, Rules.LookAt); ++k)
		{
			const int32 i = (Start + k) % N;
			const FNpcRecord* W = HirLive(World, World.Seekers[i].Npc);
			if (!W || (Kind == EHireKind::Year && !World.Seekers[i].bYear) || W->State.Home == Boss.State.Home || FindHire(World, W->Identity.Id)) { continue; }
			const int32 Opinion = GetOpinion(World, Boss.Identity.Id, W->Identity.Id, World.Now);
			if (Opinion > 0 || Kind == EHireKind::Year) { Known.Emplace(-Opinion, i); }
		}
		Known.Sort([](const TPair<int32, int32>& A, const TPair<int32, int32>& B) { return A.Key != B.Key ? A.Key < B.Key : A.Value < B.Value; });
		for (int32 k = 0; k < FMath::Min(Known.Num(), Rules.Ask); ++k)
		{
			const FSimSeeker S = World.Seekers[Known[k].Value];
			if (HirDeal(World, Boss, *World.FindNpc(S.Npc), S.Least, Worth, Kind)) { World.Seekers.RemoveAt(Known[k].Value); return true; }
		}
		return false;
	};

	// 5) La veille : il demande a ceux qu'il connait. Les autres attendront sur la place.
	for (FSimWanted& W : World.Wanted)
	{
		const FNpcRecord* Boss = HirLive(World, HouseholdHead(World, W.Home));
		while (Boss && W.Hands > 0 && AskKnown(*Boss, W.Worth, EHireKind::Day)) { --W.Hands; ++World.HireStats.Known; }
	}
	World.Wanted.RemoveAll([](const FSimWanted& W) { return W.Hands <= 0; });

	// 6) Le riche prend quelqu'un a l'annee : du confort contre de l'argent qui dormait.
	if (bServants)
	{
		TMap<uint32, int32> Serving;
		for (const FSimHire& H : World.Hires) { if (const FNpcRecord* B = World.FindNpc(H.Boss); B && H.Kind == (uint8)EHireKind::Year) { ++Serving.FindOrAdd(B->State.Home.Value); } }
		for (int32 i = 0; i < World.Locations.Num(); ++i)
		{
			const FSimLocation& L = World.Locations[i];
			if (L.Kind != ELocationKind::House || L.Mouths == 0 || L.Money < Wage * Rules.ServantFromDays || Serving.FindRef(L.Id.Value) >= Rules.ServantMax) { continue; }
			if (const FNpcRecord* Boss = HirLive(World, HouseholdHead(World, L.Id))) { AskKnown(*Boss, L.Money / Rules.ServantPurseDays, EHireKind::Year); }
		}
	}
}

// =====================================================================
//  Sauvegarde, controle, texte
// =====================================================================
FArchive& operator<<(FArchive& Ar, FSimHire& H) { return Ar << H.Boss << H.Worker << H.PayPerDay << H.UntilDay << H.LastPaidDay << H.Kind << H.Meals << H.Worked << H.Unpaid; }
FArchive& operator<<(FArchive& Ar, FSimSeeker& S) { return Ar << S.Npc << S.Least << S.bYear; }
FArchive& operator<<(FArchive& Ar, FSimWanted& W) { return Ar << W.Home << W.Worth << W.Hands; }

bool ValidateHires(const FSimWorld& World, FString& OutError)
{
	for (int32 i = 0; i < World.Hires.Num(); ++i)
	{
		const FSimHire& H = World.Hires[i];
		const FNpcRecord* W = World.FindNpc(H.Worker);
		if (!H.Boss.IsValid() || H.Boss == H.Worker || H.PayPerDay <= 0 || H.Kind >= (uint8)EHireKind::Count || (i > 0 && World.Hires[i - 1].Worker.Value >= H.Worker.Value))
		{
			OutError = FString::Printf(TEXT("Embauche de %u par %u : impossible, ou hors d'ordre"), H.Worker.Value, H.Boss.Value);
			return false;
		}
		if (W && W->GetAgeYears(World.Now) < 12) { OutError = FString::Printf(TEXT("Embauche de %u : un enfant"), H.Worker.Value); return false; }
	}
	return true;
}

FString DescribeHires(const FSimWorld& World)
{
	if (!HiresOn(World)) { return TEXT("Embauche : coupee"); }
	const FHireStats& S = World.HireStats;
	int32 Year = 0;
	for (const FSimHire& H : World.Hires) { Year += H.Kind == (uint8)EHireKind::Year ? 1 : 0; }
	FString T = FString::Printf(TEXT("Embauche : %d contrats (%d a l'annee) ; %lld discussions, %lld sans accord ; trouves par relation %lld, sur la place %lld pour %lld attentes, domestiques %lld ; %lld journees, %lld deniers et %lld kg payes, %lld paies dues, %lld departs sans paie ; plus jeune embauche %d ans ; travail un jour de repos vu %lld fois\nSalaire du journalier par mois (journees) :"),
		World.Hires.Num(), Year, (long long)S.Asked, (long long)S.NoDeal, (long long)S.Known, (long long)S.AtSquare, (long long)S.Waits, (long long)S.Servants, (long long)S.Days, (long long)S.Paid, (long long)S.PaidGrain, (long long)S.Owed, (long long)S.Left, S.YoungestHired, (long long)S.RestSeen);
	for (int32 m = 0; m < 12; ++m) { T += FString::Printf(TEXT(" %d:%lld (%lld)"), m + 1, (long long)(S.MonthDays[m] > 0 ? S.MonthPay[m] / S.MonthDays[m] : 0), (long long)S.MonthDays[m]); }
	T += TEXT("\nChamps par mois (a faire, en retard, trop pauvres, valeur d'une journee) :");
	for (int32 m = 0; m < 12; ++m) { T += FString::Printf(TEXT(" %d:%lld %lld %lld %lld"), m + 1, (long long)S.MonthFields[m], (long long)S.MonthLate[m], (long long)S.MonthPoor[m], (long long)(S.MonthFields[m] > 0 ? S.MonthWorth[m] / S.MonthFields[m] : 0)); }
	if (!S.Story.IsEmpty()) { T += TEXT("\nUne embauche : ") + S.Story; }
	return T;
}
