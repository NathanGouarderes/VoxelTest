#include "Sim/SimRealm.h"
#include "Sim/SimWorld.h"
#include "Sim/SimCalendar.h"
#include "Catalog/SimCatalog.h"
#include "Random/SimSeed.h"

// Phase 11B : la cour, un petit monde a part. Aucun mecanisme nouveau : ses intrigues sont celles du village
// (griefs, projets, heritages, affaires). Noms prefixes "Crt".
namespace
{
	constexpr int32 CrtOne = 1000;
	int32 CrtToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }

	int32 CrtDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
	{
		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Realm), 100 + Use);
		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
		return (int32)Rng.RangeInt(0, FMath::Max(0, Max));
	}

	const FNpcRecord* CrtLive(const FSimWorld& World, FNpcId Id)
	{
		const FNpcRecord* R = Id.IsValid() ? World.FindNpc(Id) : nullptr;
		return R && IsSimulatedNpc(*R) ? R : nullptr;
	}

	int32 CrtPeople(const FSimWorld& World)
	{
		int32 N = 0;
		for (const FNpcRecord& R : World.Population) { N += IsSimulatedNpc(R) ? 1 : 0; }
		return N;
	}

	/** Le tresor ordinaire. Le prix de la cour en depend (PriceLevel) : un tresor qui gonfle ferait monter son propre pain. */
	int64 CrtNormal(const FSimWorld& Court) { return FMath::Max<int64>(1, (int64)CrtPeople(Court) * Court.Economy.StartHallPerMouth); }

	/** L'argent change de monde : les deux totaux de reference bougent ensemble, donc rien ne nait. */
	void CrtMove(FSimWorld& From, int64& FromBox, FSimWorld& To, int64& ToBox, int64 Deniers)
	{
		if (Deniers <= 0) { return; }
		FromBox -= Deniers; From.InitialMoneyTotal -= Deniers;
		ToBox += Deniers;   To.InitialMoneyTotal += Deniers;
	}

	// La cour mange le grain de la ville. ITownMarket fait le prix ; la marchandise, elle aussi, change de monde.
	void CrtBuy(FSimWorld& World, FSimWorld& Court, FSimLocation& Hall, int32 Town, FGoodIndex Good, int32 Want)
	{
		if (Want <= 0 || !Good.IsValid()) { return; }
		FSummaryTownMarket Summary(World, Town);
		ITownMarket& Market = Summary;
		FSimLocation Cart;
		CrtMove(Court, Hall.Money, World, Cart.Money, FMath::Clamp<int64>(Market.AskOf(Good) * Want, 0, FMath::Max<int64>(0, Hall.Money)));
		const int64 Purse = Cart.Money;
		const int32 Got = Market.BuyFrom(Cart, Good, Want);
		World.RealmStats.Spent += Purse - Cart.Money;
		CrtMove(World, Cart.Money, Court, Hall.Money, Cart.Money);
		if (Got <= 0) { return; }
		if (FSimGoodLedger* L = SimStock::Ledger(World, Good)) { L->Initial -= Got; }
		if (FSimGoodLedger* L = SimStock::Ledger(Court, Good)) { L->Initial += Got; }
		SimStock::Add(Court, Hall, Good, Got);
	}

	void CrtCrown(FSimWorld& World, int32 Country, FNpcId Who, const TCHAR* How)
	{
		FSimCountryState& S = World.Realm.States[Country];
		const int32 Today = CrtToday(World);
		if (S.Ruler.IsValid())
		{
			int32 Laws = 0;
			for (const FSimLaw& L : World.Realm.Laws) { Laws += L.Country == Country && L.Day >= S.RulerSince ? 1 : 0; }
			World.RealmStats.Reign = FString::Printf(TEXT("Un regne : %u, %s, du jour %d au jour %d (%d ans), %d lois. Lui succede %u (%s)."), S.Ruler.Value, *S.Def.Name, S.RulerSince, Today, (Today - S.RulerSince) / 365, Laws, Who.Value, How);
		}
		S.Ruler = Who;
		S.RulerSince = Today;
		S.NextVote = Today + World.RealmRules.VoteDays;
		++S.Reigns;
		++World.RealmStats.Reigns;
	}

	// Une maison se vide, une autre se remplit : des serviteurs viennent, une famille retourne en ville.
	void CrtPeopleMove(FSimWorld& World, int32 Country)
	{
		FSimWorld& Court = *World.Realm.Courts[Country]->World;
		const FSimCountryState& S = World.Realm.States[Country];
		const int32 N = CrtPeople(Court);
		const FNpcRecord* Ruler = CrtLive(Court, S.Ruler);
		if (N < World.RealmRules.CourtMin)
		{
			for (const FSimLocation& L : Court.Locations)
			{
				if (L.Kind != ELocationKind::House || L.Mouths > 0) { continue; }
				int32 People = 0;
				const FLocationId Home = L.Id;
				FamilyArrives(Court, Home, People);
				break;
			}
		}
		else if (N > World.RealmRules.CourtMax)
		{
			FLocationId Out;
			int32 Most = 0;
			for (const FSimLocation& L : Court.Locations) { if (L.Kind == ELocationKind::House && L.Mouths > Most && (!Ruler || L.Id != Ruler->State.Home)) { Most = L.Mouths; Out = L.Id; } }
			if (Out.IsValid()) { FamilyLeaves(Court, Out); }
		}
	}
}

FSimCourt::FSimCourt() = default;
FSimCourt::~FSimCourt() { Wait(); }                                // jamais detruire un monde qu'un autre fil calcule
void FSimCourt::Wait() { if (Task.IsValid()) { Task.Wait(); Task = UE::Tasks::FTask(); } }

void WaitCourts(const FSimWorld& World) { for (const TSharedPtr<FSimCourt>& C : World.Realm.Courts) { if (C.IsValid()) { C->Wait(); } } }

const FSimWorld* CourtOf(const FSimWorld& World, int32 Country)
{
	if (!World.Realm.Courts.IsValidIndex(Country) || !World.Realm.Courts[Country].IsValid()) { return nullptr; }
	World.Realm.Courts[Country]->Wait();
	return World.Realm.Courts[Country]->World.Get();
}

TArray<FSimJobDef> MakeCourtJobs()
{
	TArray<FSimJobDef> Jobs;
	auto Add = [&Jobs](const TCHAR* Name, int32 PerHundred, const TCHAR* Place, int32 MinAge, int32 MaxAge)
	{
		FSimJobDef& J = Jobs.AddDefaulted_GetRef();
		J.Id.Value = Jobs.Num();
		J.Name = Name;
		J.WorkersPerHundred = PerHundred;
		J.PlaceType = Place;
		J.MinAgeYears = MinAge;
		J.MaxAgeYears = MaxAge;
		J.bTownPaid = true;                                        // tous vivent du tresor
	};
	// ORDRE FIGE : les Id sont dans la sauvegarde.
	Add(TEXT("Councillor"), 12, TEXT("Market"), 25, 75);           // la salle du conseil : le grenier et le coffre y sont
	Add(TEXT("Guard"), 18, TEXT("Barracks"), 18, 55);
	Add(TEXT("Servant"), 24, TEXT("Stable"), 16, 65);
	Add(TEXT("Chaplain"), 3, TEXT("Church"), 25, 75);
	Add(TEXT("Healer"), 3, TEXT("Infirmary"), 20, 70);
	return Jobs;
}

void CourtRules(const FSimWorld& V, int32 Country, FSimWorld& C)
{
	const int32 Capital = V.Realm.States[Country].Capital;
	const FSimTown* Town = V.Towns.FindByPredicate([Capital](const FSimTown& T) { return T.Id == Capital; });
	C.Town = V.Town;
	if (Town) { C.Town.OriginMeters = FIntVector(Town->Meters.X, Town->Meters.Y, 0); }
	C.WorldSeed = V.WorldSeed;
	C.Params = V.Params;
	C.Params.WorldSeed = V.WorldSeed;
	// Les numeros de ville d'une cour partent du haut : ceux des villages partent du bas, ils ne se croisent jamais.
	C.Params.TownId = NpcIdLayout::MaxTowns - 1 - (uint32)Country;
	C.Rules = V.Rules; C.Social = V.Social; C.DailyLife = V.DailyLife; C.Catalog = V.Catalog;
	C.Farm = V.Farm; C.Economy = V.Economy; C.Tenure = V.Tenure; C.Belief = V.Belief; C.Mind = V.Mind; C.Emotion = V.Emotion;
	C.Bond = V.Bond; C.Service = V.Service; C.Couple = V.Couple; C.Health = V.Health; C.Family = V.Family; C.Talk = V.Talk;
	C.Conflict = V.Conflict; C.Justice = V.Justice; C.Outlaw = V.Outlaw;
	C.Countries = V.Countries; C.Schools = V.Schools; C.Weather = V.Weather;
	C.Jobs = MakeCourtJobs();
	C.Talk.bRecordTalks = false;
	// Ni marche, ni atelier, ni seigneur, ni culte, ni pays dans le pays : un monde de la phase 9.
	C.Craft.bEnabled = C.Market.bEnabled = C.Lord.bEnabled = C.TownRules.bEnabled = C.JourneyRules.bEnabled = C.Adventure.bEnabled = false;
	C.CrisisRules.bEnabled = C.MintRules.bEnabled = C.School.bEnabled = C.FaithRules.bEnabled = C.RealmRules.bEnabled = false;
}

void CreateCourt(FSimWorld& World, int32 Country)
{
	FSimTown* Town = World.Towns.FindByPredicate([&](const FSimTown& T) { return T.Id == World.Realm.States[Country].Capital; });
	if (!Town) { return; }
	TSharedPtr<FSimCourt> Court = MakeShared<FSimCourt>();
	Court->World = MakeUnique<FSimWorld>();
	FSimWorld Rules;
	CourtRules(World, Country, Rules);
	FSimWorldConfig Config;
	Config.Social = Rules.Social; Config.DailyLife = Rules.DailyLife; Config.Catalog = Rules.Catalog; Config.Jobs = Rules.Jobs;
	Config.Farm = Rules.Farm; Config.Economy = Rules.Economy; Config.Tenure = Rules.Tenure; Config.Belief = Rules.Belief; Config.Mind = Rules.Mind; Config.Emotion = Rules.Emotion;
	Config.Bond = Rules.Bond; Config.Service = Rules.Service; Config.Couple = Rules.Couple; Config.Health = Rules.Health; Config.Family = Rules.Family; Config.Talk = Rules.Talk;
	Config.Conflict = Rules.Conflict; Config.Justice = Rules.Justice; Config.Outlaw = Rules.Outlaw;
	Config.Craft = Rules.Craft; Config.Market = Rules.Market; Config.Lord = Rules.Lord; Config.OtherTowns = Rules.TownRules; Config.Journey = Rules.JourneyRules; Config.Adventure = Rules.Adventure;
	Config.Crisis = Rules.CrisisRules; Config.Mint = Rules.MintRules; Config.School = Rules.School; Config.Faith = Rules.FaithRules; Config.Realm = Rules.RealmRules;
	Config.Countries = Rules.Countries; Config.Schools = Rules.Schools; Config.Weather = Rules.Weather;
	Config.Town = Rules.Town;
	FPopulationGenParams P = Rules.Params;
	P.Now = World.Now;
	CreateSimWorld(*Court->World, P, World.Rules, (uint32)FMath::Max(3, World.RealmRules.CourtHomes), Config);
	EnableDailyLife(*Court->World);
	World.Realm.Courts[Country] = Court;
	const int64 Purse = MoneyWithoutMint(*Court->World);           // la cour vivait deja de sa ville : rien ne nait ici
	Town->Money -= Purse;
	World.InitialMoneyTotal -= Purse;
	FSimCountryState& S = World.Realm.States[Country];
	S.Ruler = ChooseRuler(*Court->World, WhoDecides(S.Def.Regime, EMatter::Sovereign), FNpcId());
	S.RulerSince = CrtToday(World) - CrtDraw(World, 1, (uint64)Country, 0, 10 * 365);   // il regnait deja
	S.NextVote = S.RulerSince + World.RealmRules.VoteDays;
	while (S.NextVote <= CrtToday(World)) { S.NextVote += World.RealmRules.VoteDays; }
}

void LaunchCourts(FSimWorld& World)
{
	const int32 Threads = World.RealmRules.Threads;
	const FSimTime Target = World.Now;
	TArray<TArray<FSimWorld*>> Groups;
	Groups.SetNum(FMath::Max(1, Threads));
	TArray<int32> GroupOf;
	GroupOf.Init(INDEX_NONE, World.Realm.Courts.Num());
	int32 Next = 0;
	for (int32 c = 0; c < World.Realm.Courts.Num(); ++c)
	{
		if (!World.Realm.Courts[c].IsValid()) { continue; }
		GroupOf[c] = Next++ % Groups.Num();
		Groups[GroupOf[c]].Add(World.Realm.Courts[c]->World.Get());
	}
	for (int32 g = 0; g < Groups.Num(); ++g)
	{
		if (Groups[g].Num() == 0) { continue; }
		if (Threads <= 0) { for (FSimWorld* W : Groups[g]) { AdvanceSimTo(*W, FMath::Max(W->Now, Target)); } continue; }
		// Le fil ne touche que ces mondes-la : rien du village ne lui est donne, donc rien ne peut dependre de l'ordre des fils.
		UE::Tasks::FTask Task = UE::Tasks::Launch(UE_SOURCE_LOCATION, [Mine = Groups[g], Target]()
		{
			TRACE_CPUPROFILER_EVENT_SCOPE(Sim_Court);
			for (FSimWorld* W : Mine) { AdvanceSimTo(*W, FMath::Max(W->Now, Target)); }
		}, UE::Tasks::ETaskPriority::BackgroundNormal);
		for (int32 c = 0; c < World.Realm.Courts.Num(); ++c) { if (GroupOf[c] == g) { World.Realm.Courts[c]->Task = Task; } }
	}
}

FNpcId ChooseRuler(const FSimWorld& Court, ERole By, FNpcId Previous)
{
	const FSimTime Now = Court.Now;
	auto Able = [&](const FNpcRecord& R, int32 MinAge, int32 MaxAge) { const int32 Age = IsSimulatedNpc(R) ? R.GetAgeYears(Now) : 0; return Age >= MinAge && Age <= MaxAge && R.Identity.Id != Previous && !FindHeld(Court, R.Identity.Id); };
	auto Highest = [&](int32 MinAge, int32 MaxAge, TFunctionRef<int32(const FNpcRecord&)> Note)
	{
		FNpcId Best;
		int32 Most = MIN_int32;
		for (const FNpcRecord& R : Court.Population)
		{
			if (!Able(R, MinAge, MaxAge)) { continue; }
			const int32 N = Note(R);
			if (N > Most) { Most = N; Best = R.Identity.Id; }      // a egalite, l'ordre du tableau
		}
		return Best;
	};
	auto Talent = [&](const FNpcRecord& R) { return (PersonalityAt(Court, R, EPersonalityAxis::Honesty) + PersonalityAt(Court, R, EPersonalityAxis::Ambition) + PersonalityAt(Court, R, EPersonalityAxis::Sociability)) / 6; };

	FNpcId Out;
	if (By == ERole::Heir)
	{
		if (Previous.IsValid())
		{
			const FNpcRecord* Eldest = nullptr;                    // l'ainee ou l'aine des enfants, puis la loi des maisons
			for (const FNpcRecord& R : Court.Population) { if ((R.Identity.Father == Previous || R.Identity.Mother == Previous) && CrtLive(Court, R.Identity.Id) && Able(R, 16, 70) && (!Eldest || R.Identity.BirthTime < Eldest->Identity.BirthTime)) { Eldest = &R; } }
			if (Eldest) { return Eldest->Identity.Id; }
			TArray<FNpcId> Heirs;
			TArray<int32> Weights;
			HeirsOf(Court, Previous, Heirs, Weights);
			for (const FNpcId H : Heirs) { const FNpcRecord* R = CrtLive(Court, H); if (R && Able(*R, 16, 70)) { return H; } }
		}
		else { Out = Highest(25, 60, [&](const FNpcRecord& R) { return -(int32)FMath::Min<uint32>(R.State.Home.Value, 100000); }); }   // au depart : la premiere maison
	}
	else if (By == ERole::Clergy) { Out = Highest(30, 80, [&](const FNpcRecord& R) { return 2 * ValueAt(Court, R, ESimValue::Faith) + PersonalityAt(Court, R, EPersonalityAxis::Discipline) + PersonalityAt(Court, R, EPersonalityAxis::Honesty) / 2; }); }
	else if (By == ERole::Elders) { Out = Highest(25, 60, [&](const FNpcRecord& R) { return 2 * PersonalityAt(Court, R, EPersonalityAxis::Courage) + PersonalityAt(Court, R, EPersonalityAxis::Discipline) + PersonalityAt(Court, R, EPersonalityAxis::Aggressiveness); }); }
	if (Out.IsValid()) { return Out; }

	// Les notables votent, chacun une voix. C'est aussi le recours quand une lignee s'eteint.
	TArray<int32> Votes;
	Votes.SetNumZeroed(Court.Population.Num());
	for (const FNpcRecord& V : Court.Population)
	{
		if (!IsSimulatedNpc(V) || V.GetAgeYears(Now) < 25) { continue; }
		int32 Best = INDEX_NONE, Most = MIN_int32;
		for (int32 i = 0; i < Court.Population.Num(); ++i)
		{
			const FNpcRecord& R = Court.Population[i];
			if (!Able(R, 25, 70)) { continue; }
			const int32 N = (R.Identity.Id == V.Identity.Id ? 20 + PersonalityAt(Court, V, EPersonalityAxis::Ambition) / 2 : GetOpinion(Court, V.Identity.Id, R.Identity.Id, Now)) + Talent(R);
			if (N > Most) { Most = N; Best = i; }
		}
		if (Best != INDEX_NONE) { ++Votes[Best]; }
	}
	int32 Win = INDEX_NONE;
	for (int32 i = 0; i < Votes.Num(); ++i) { if (Votes[i] > 0 && (Win == INDEX_NONE || Votes[i] > Votes[Win])) { Win = i; } }
	if (Win != INDEX_NONE) { return Court.Population[Win].Identity.Id; }
	return Highest(16, 90, [&](const FNpcRecord& R) { return R.GetAgeYears(Now); });
}

int32 TreasuryPerMille(const FSimWorld& Court)
{
	const FSimLocation* Hall = FindLocation(Court, Court.Eco.Hall);
	return Hall ? (int32)FMath::Clamp<int64>(Hall->Money * CrtOne / CrtNormal(Court), -100000, 100000) : 0;
}

void CourtDay(FSimWorld& World, int32 Country, const FSimDate& Date)
{
	if (!World.Realm.Courts.IsValidIndex(Country) || !World.Realm.Courts[Country].IsValid()) { return; }
	FSimWorld& Court = *World.Realm.Courts[Country]->World;
	FSimCountryState& S = World.Realm.States[Country];
	const FRealmRules& X = World.RealmRules;
	const int32 Today = CrtToday(World);
	const ERole By = WhoDecides(S.Def.Regime, EMatter::Sovereign);

	// 1) Qui regne ?
	if (!CrtLive(Court, S.Ruler) || FindHeld(Court, S.Ruler))
	{
		const FNpcId Next = ChooseRuler(Court, By, S.Ruler);
		if (Next.IsValid()) { CrtCrown(World, Country, Next, RoleName(By)); }
	}
	else if (By == ERole::Notables && Today >= S.NextVote)
	{
		++World.RealmStats.Votes;
		const FNpcId Next = ChooseRuler(Court, By, FNpcId());      // il peut se succeder a lui-meme
		if (Next.IsValid() && Next != S.Ruler) { CrtCrown(World, Country, Next, TEXT("un vote")); }
		else { S.NextVote = Today + X.VoteDays; }
	}
	else if (By == ERole::Elders && Date.DayOfYear == 60 && CrtDraw(World, 2, (uint64)Country, (uint64)Today) < 400)
	{
		const FNpcRecord* Rival = nullptr;
		int32 Most = X.DuelAmbition;
		for (const FNpcRecord& R : Court.Population)
		{
			const int32 Age = IsSimulatedNpc(R) ? R.GetAgeYears(Court.Now) : 0;
			if (Age < 20 || Age > 50 || R.Identity.Id == S.Ruler || IsBedridden(Court, R.Identity.Id) || FindHeld(Court, R.Identity.Id)) { continue; }
			const int32 N = PersonalityAt(Court, R, EPersonalityAxis::Ambition) - GetOpinion(Court, R.Identity.Id, S.Ruler, Court.Now) / 2;
			if (N > Most) { Most = N; Rival = &R; }
		}
		const FNpcId Who = Rival ? Rival->Identity.Id : FNpcId();
		if (Who.IsValid() && IsAllowedTarget(Court, Who, S.Ruler, EViolenceKind::Assault) && !IsBedridden(Court, S.Ruler))
		{
			++World.RealmStats.Duels;
			// Des batons, devant les anciens : on cherche un chef, pas un mort.
			const EFightEnd End = FightNow(Court, Who, S.Ruler, CrtLive(Court, S.Ruler)->State.Home, EFightIntent::Duel, EFightWeapon::Stick, EFightWeapon::Stick, false);
			if ((End == EFightEnd::BFled || End == EFightEnd::BYielded || End == EFightEnd::BDown || End == EFightEnd::BDead) && CrtLive(Court, Who)) { CrtCrown(World, Country, Who, TEXT("un defi gagne")); }
		}
	}
	FSimLocation* Hall = SimStock::Find(Court, Court.Eco.Hall);
	if (Hall && Today % 7 == 0)                                    // la table du palais : qui y vit y mange
	{
		for (FSimLocation& L : Court.Locations)
		{
			if (L.Kind != ELocationKind::House || L.Mouths == 0 || CountHomeFood(Court, L).DaysLeft >= 10) { continue; }
			SimStock::Move(Court, *Hall, L, Court.Eco.Crop[(int32)ECrop::Wheat], FMath::Max(1, L.Mouths * Court.Economy.FoodGramsPerDay * 14 / 1000));
		}
	}
	if (Date.DayOfMonth != 1) { return; }

	// 2) Une fois par mois : le tresor, le grain, les gens.
	const int32 Town = World.Towns.IndexOfByPredicate([&S](const FSimTown& T) { return T.Id == S.Capital; });
	if (!Hall || Town == INDEX_NONE) { return; }
	const int64 Normal = CrtNormal(Court);
	if (Court.MoneyAway > 0) { CrtMove(Court, Court.MoneyAway, World, World.Towns[Town].Money, Court.MoneyAway); }   // ceux qui sont partis vivent en ville
	int64 Payers = 0;
	for (int32 t = 0; t < World.Towns.Num(); ++t) { Payers += World.Towns[t].Country == S.Def.Id || t == Town ? FMath::Max(1, World.Towns[t].People) : 0; }
	for (int32 t = 0; t < World.Towns.Num(); ++t)                  // l'impot du pays : c'est lui que la loi change
	{
		if (World.Towns[t].Country != S.Def.Id && t != Town) { continue; }
		int64 Part = Normal * S.Def.HomeTax * X.LevyPerPoint / CrtOne * FMath::Max(1, World.Towns[t].People) / FMath::Max<int64>(1, Payers);
		if (t == Town) { Part = FMath::Max<int64>(Part, Normal * X.FloorPerMille / CrtOne - Hall->Money); }
		Part = FMath::Clamp<int64>(Part, 0, FMath::Max<int64>(0, World.Towns[t].Money / 50));
		World.RealmStats.Levy += Part;
		CrtMove(World, World.Towns[t].Money, Court, Hall->Money, Part);
	}
	if (Hall->Money > Normal * X.RichPerMille / CrtOne)
	{
		const int64 Extra = (Hall->Money - Normal * X.RichPerMille / CrtOne) / 3;   // un mur, une fete : l'argent retourne en ville
		World.RealmStats.Spent += Extra;
		CrtMove(Court, Hall->Money, World, World.Towns[Town].Money, Extra);
	}
	for (FSimLocation& L : Court.Locations)                        // les gens de la cour aussi depensent leurs gages
	{
		const int64 Keep = (int64)(L.Kind == ELocationKind::House ? Court.Economy.StartPursePerMouth * L.Mouths : Court.Economy.StartShopBox) * X.HomeRich;
		if (L.Id == Hall->Id || L.Money <= Keep) { continue; }
		const int64 Extra = (L.Money - Keep) / 3;
		World.RealmStats.Spent += Extra;
		CrtMove(Court, L.Money, World, World.Towns[Town].Money, Extra);
	}
	const int32 People = CrtPeople(Court);
	const FGoodIndex Wheat = Court.Eco.Crop[(int32)ECrop::Wheat];
	CrtBuy(World, Court, *Hall, Town, Wheat, (int32)((int64)People * Court.Economy.FoodGramsPerDay * X.GrainDays / 1000) - SimStock::Count(*Hall, Wheat));
	CrtBuy(World, Court, *Hall, Town, Court.Eco.Wood, People * Court.Economy.WoodPer100MouthsDay * X.GrainDays / 100 - SimStock::Count(*Hall, Court.Eco.Wood));
	CrtPeopleMove(World, Country);
}

FString DescribeCourt(const FSimWorld& World, FName Id)
{
	const int32 c = FindCountryState(World, Id);
	const FSimWorld* Court = CourtOf(World, c);
	if (!Court) { return TEXT("Cour : trop loin, elle n'est pas simulee"); }
	const FSimCountryState& S = World.Realm.States[c];
	const FNpcRecord* R = CrtLive(*Court, S.Ruler);
	int32 Starved = 0;
	for (const FChronicleEntry& E : Court->Chronicle) { Starved += E.Type == EChronicleType::Famine ? 1 : 0; }
	const FSimLocation* Hall = FindLocation(*Court, Court->Eco.Hall);
	FString Text = FString::Printf(TEXT("Cour : %d personnes, tresor %lld deniers (%d pour mille de l'ordinaire), grain %d kg, %d griefs, %d projets, %lld affaires, %d morts de faim"),
		CrtPeople(*Court), Hall ? (long long)Hall->Money : 0ll, Hall ? TreasuryPerMille(*Court) : 0, Hall ? SimStock::Count(*Hall, Court->Eco.Crop[(int32)ECrop::Wheat]) : 0,
		Court->Grievances.Num(), Court->Plots.Num(), (long long)Court->JusticeStats.Opened, Starved);
	if (R)
	{
		Text += FString::Printf(TEXT(" ; regne %u, %d ans, depuis %d ans (foi %d, honneur %d, argent %d, durete %+d), choisi par %s"), S.Ruler.Value, R->GetAgeYears(Court->Now), (CrtToday(World) - S.RulerSince) / 365,
			ValueAt(*Court, *R, ESimValue::Faith), ValueAt(*Court, *R, ESimValue::Honour), ValueAt(*Court, *R, ESimValue::Money), PersonalityAt(*Court, *R, EPersonalityAxis::Aggressiveness),
			RoleName(WhoDecides(S.Def.Regime, EMatter::Sovereign)));
	}
	return Text;
}
