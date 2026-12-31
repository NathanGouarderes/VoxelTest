#include "Sim/SimFeast.h"
#include "Sim/SimWorld.h"
#include "Sim/SimCalendar.h"
#include "Sim/SimBond.h"
#include "Sim/SimFight.h"
#include "Sim/SimPlot.h"
#include "Sim/SimUtility.h"
#include "Random/SimSeed.h"

// Phase 11D : les fetes. Noms prefixes "Fst".
namespace
{
	constexpr int32 FstOne = 1000;
	int32 FstToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
	int32 FstDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
	{
		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Legend), 1000 + Use);
		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
		return (int32)Rng.RangeInt(0, FMath::Max(0, Max));
	}
	const FNpcRecord* FstLive(const FSimWorld& World, FNpcId Id) { const FNpcRecord* R = Id.IsValid() ? World.FindNpc(Id) : nullptr; return R && IsSimulatedNpc(*R) ? R : nullptr; }
	bool FstFamily(EFeast Kind) { return Kind >= EFeast::Wedding; }

	/** Une portion de plus par personne, prise dans ce que ce lieu peut donner sans toucher aux semences. Rend les portions mangees. */
	int32 FstEat(FSimWorld& World, FSimLocation& Loc, int32 Portions)
	{
		int32 Left = Portions - SimStock::Consume(World, Loc, World.Eco.Bread, Portions);
		const FHomeFood Food = CountHomeFood(World, Loc);
		for (int32 c = 0; c < (int32)ECrop::Count && Left > 0; ++c)
		{
			const int32 PerKg = FMath::Max(1, World.Economy.PortionsPerKg);
			const int32 Kg = FMath::Min(Food.FreeKg[c], (Left + PerKg - 1) / PerKg);
			if (Kg > 0) { Left -= SimStock::Consume(World, Loc, World.Eco.Crop[c], Kg) * PerKg; }
		}
		return Portions - FMath::Max(0, Left);
	}

	/** La biere d'une fete, payee : la taverne d'abord, puis ceux qui la brassent. Pay prend l'argent et le donne au vendeur. */
	int32 FstBuyDrinks(FSimWorld& World, FLocationId Payer, int32 Wanted, int64 Purse, TFunctionRef<void(FSimLocation&, int64)> Pay)
	{
		if (Wanted <= 0 || Purse <= 0 || !World.Eco.IsReady() || !World.DrinkGood.IsValid()) { return 0; }
		int32 Got = 0;
		auto From = [&](FSimLocation& Seller, int32 Part)
		{
			const int32 Has = SimStock::Count(Seller, World.DrinkGood);
			if (Has <= 0 || Seller.Id == Payer || Got >= Wanted) { return; }
			const int64 Price = FMath::Max<int64>(1, HallPrice(World, World.DrinkGood, Has));
			const int32 N = (int32)FMath::Min3<int64>(Wanted - Got, Has * Part / 10, Purse / Price);
			if (N <= 0) { return; }
			Purse -= Price * N;
			Pay(Seller, Price * N);
			Got += SimStock::Consume(World, Seller, World.DrinkGood, N);
		};
		if (FSimLocation* Tavern = SimStock::Find(World, World.RelaxLocation)) { From(*Tavern, 6); }
		for (FSimLocation& L : World.Locations) { if (L.Kind == ELocationKind::Workplace && L.Id != World.RelaxLocation) { From(L, 8); } }
		return Got;
	}
	int32 FstDrink(FSimWorld& World, FSimLocation* Payer, int32 Wanted, int64 Purse)
	{
		return Payer ? FstBuyDrinks(World, Payer->Id, Wanted, Purse, [Payer](FSimLocation& Seller, int64 Money) { PayMoney(*Payer, Seller, Money); }) : 0;
	}

	void FstInvite(const FSimWorld& World, FNpcId For, TArray<FNpcId>& Out)
	{
		const FNpcRecord* Center = World.FindNpc(For);             // un mort aussi : sa maison le veille
		if (!Center) { return; }
		TArray<FNpcId> First, Rest;
		for (const FNpcRecord& R : World.Population)
		{
			if (!IsSimulatedNpc(R)) { continue; }
			const FNpcId Id = R.Identity.Id;
			const bool bKin = R.State.Home == Center->State.Home || Id == Center->State.Spouse || Id == Center->Identity.Mother || Id == Center->Identity.Father
				|| (R.Identity.Mother.IsValid() && (R.Identity.Mother == Center->Identity.Mother || R.Identity.Mother == For)) || R.Identity.Father == For;
			if (bKin) { First.Add(Id); }
		}
		for (const FNpcId Id : { For, Center->State.Spouse }) { if (FstLive(World, Id)) { TArray<FNpcId> F; FriendsOf(World, Id, F); for (const FNpcId N : F) { Rest.AddUnique(N); } } }
		for (const FNpcId Id : First) { if (Out.Num() < World.FeastRules.GuestsMax) { Out.AddUnique(Id); } }
		for (const FNpcId Id : Rest) { if (Out.Num() < World.FeastRules.GuestsMax && FstLive(World, Id)) { Out.AddUnique(Id); } }
		Out.Sort([](const FNpcId& A, const FNpcId& B) { return A.Value < B.Value; });
	}

	bool FstDearth(const FSimWorld& World) { return GrainPlenty(World) < World.FeastRules.DearthBelow; }

	/** Il emprunte pour paraitre : au plus aise de ses amis. De vrais deniers, une vraie dette. */
	void FstBorrow(FSimWorld& World, FNpcId Head, FSimLocation& Home, int64 Need)
	{
		if (Need <= 0 || Need > 1000000 || !DebtsOn(World)) { return; }
		TArray<FNpcId> Friends;
		FriendsOf(World, Head, Friends);
		for (const FNpcId F : Friends)
		{
			const FNpcRecord* R = FstLive(World, F);
			FSimLocation* Theirs = R && R->State.Home != Home.Id && R->GetAgeYears(World.Now) >= 18 ? SimStock::Find(World, R->State.Home) : nullptr;
			if (!Theirs || Theirs->Money < Need * 5) { continue; }
			if (!AddDebt(World, Head, F, (int32)Need, (int32)Need, EDebtUnit::Deniers, NextDueDay(World))) { return; }
			PayMoney(*SimStock::Find(World, R->State.Home), Home, Need);
			++World.FeastStats.Debts;
			World.FeastStats.Owed += Need;
			return;
		}
	}

	struct FFstDuel : public IFightListener
	{
		FNpcId A;
		int32 HitsA = 0, HitsB = 0;
		EFightEnd End = EFightEnd::None;
		virtual void OnExchange(uint32, int32, FNpcId Author, EFightPart, EWoundSeverity S) override { if (S != EWoundSeverity::None) { (Author == A ? HitsA : HitsB) += (int32)S; } }
		virtual void EndFight(uint32, EFightEnd InEnd) override { End = InEnd; }
	};

	/** Un combat regle : le calcul du combat decide, et personne n'est blesse. */
	bool FstBeats(const FSimWorld& World, FNpcId A, FNpcId B, int32 Round, bool bJoust)
	{
		const FNpcRecord* RA = World.FindNpc(A);
		const FNpcRecord* RB = World.FindNpc(B);
		auto Power = [](const FNpcRecord& R) { return (int32)R.State.Attributes[(int32)EPhysicalAttribute::Strength] + R.State.Attributes[(int32)EPhysicalAttribute::Agility]; };
		FSimFight F;
		F.Id = (uint32)SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)FstToday(World)), SimSeed::Combine(SimSeed::Combine(A.Value, B.Value), (uint64)Round));
		F.A = A;
		F.B = B;
		F.EdgeA = (int16)FMath::Clamp((Power(*RA) - Power(*RB)) * 300 / FMath::Max(1, Power(*RA) + Power(*RB)) + HeroFightEdge(World, A) - HeroFightEdge(World, B), -400, 400);
		F.CourageA = (int8)FMath::Clamp(PersonalityAt(World, *RA, EPersonalityAxis::Courage), -100, 100);
		F.CourageB = (int8)FMath::Clamp(PersonalityAt(World, *RB, EPersonalityAxis::Courage), -100, 100);
		F.Intent = (uint8)EFightIntent::Duel;
		F.WeaponA = F.WeaponB = (uint8)(bJoust ? EFightWeapon::Stick : EFightWeapon::Fists);
		FFstDuel Heard;
		Heard.A = A;
		FCalculatedFight Resolver;
		IFightResolver& Door = Resolver;
		Door.StartFight(World.Conflict.Fight, F, Heard);
		for (int32 k = 0; k < 6 && Door.Step(World.Conflict.Fight, F, Heard); ++k) {}
		if (Heard.End == EFightEnd::AFled || Heard.End == EFightEnd::AYielded || Heard.End == EFightEnd::ADown) { return false; }
		if (Heard.End == EFightEnd::BFled || Heard.End == EFightEnd::BYielded || Heard.End == EFightEnd::BDown) { return true; }
		return Heard.HitsA != Heard.HitsB ? Heard.HitsA > Heard.HitsB : A.Value < B.Value;
	}

	EContest FstBold(const FSimWorld& World, const TArray<int32>& Here, TArray<FNpcId>& Who)
	{
		const FFeastRules& X = World.FeastRules;
		TArray<TPair<int32, FNpcId>> Bold;
		const EContest C = (EContest)(1 + World.Feasts.LastContest % ((int32)EContest::Count - 1));   // un autre que la derniere fois
		for (const int32 i : Here)
		{
			const FNpcRecord& R = World.Population[i];
			const int32 Age = R.GetAgeYears(World.Now);
			if (Age < 16 || Age > (C == EContest::Riddles ? 80 : 50) || IsBedridden(World, R.Identity.Id)) { continue; }
			const int32 Will = PersonalityAt(World, R, C == EContest::Riddles ? EPersonalityAxis::Curiosity : EPersonalityAxis::Courage) + PersonalityAt(World, R, EPersonalityAxis::Ambition) + FstDraw(World, 1, R.Identity.Id.Value, (uint64)FstToday(World), 80);
			if (Will >= 50) { Bold.Add({ Will, R.Identity.Id }); }
		}
		if (Bold.Num() < X.ContestMin) { return EContest::None; }
		Bold.Sort([](const TPair<int32, FNpcId>& A, const TPair<int32, FNpcId>& B) { return A.Key != B.Key ? A.Key > B.Key : A.Value.Value < B.Value.Value; });
		for (int32 k = 0; k < FMath::Min(Bold.Num(), X.ContestMax); ++k) { Who.Add(Bold[k].Value); }
		return C;
	}

	void FstContest(FSimWorld& World, EFeast Kind, const TArray<int32>& Here)
	{
		TArray<FNpcId> Who;
		const EContest C = FstBold(World, Here, Who);
		if (C == EContest::None) { return; }
		const FNpcId Won = HoldContest(World, C, Who);
		World.Feasts.LastContest = (uint8)C;
		++World.FeastStats.Contests[(int32)C];
		if (!Won.IsValid()) { return; }
		AddFeeling(World, Won, EEmotion::Pride, 260, EFeelingCause::Feast, 0);
		int32 Told = 0;
		TArray<FNpcId> Saw;
		for (const int32 i : Here) { Saw.Add(World.Population[i].Identity.Id); }
		for (const FNpcId Id : Saw)
		{
			if (Id == Won || !FstLive(World, Id)) { continue; }
			MergeOpinion(World, Id, Won, EOpinionReason::Feast, 4, 12, 5 * SimTime::Year);
			if (Told < 12 && World.FindNpc(Id)->GetAgeYears(World.Now) >= 10) { ++Told; WitnessFact(World, Id, EFactType::WonContest, Won, (uint32)C); }
		}
		World.FeastStats.Contest = FString::Printf(TEXT("jour %d : %s, %d concurrents. %u (%d ans) l'emporte."), FstToday(World), ContestName(C), Who.Num(), Won.Value, World.FindNpc(Won)->GetAgeYears(World.Now));
	}
}

void FeastContenders(const FSimWorld& World, EContest& OutKind, TArray<FNpcId>& Out)
{
	OutKind = EContest::None;
	const EFeast Kind = (EFeast)World.Feasts.Tonight.Kind;
	if (World.Feasts.Tonight.Day != FstToday(World) || (Kind != EFeast::School && Kind != EFeast::Harvest && Kind != EFeast::Court)) { return; }
	TArray<int32> Here;
	for (int32 i = 0; i < World.Population.Num(); ++i)
	{
		const FNpcRecord& R = World.Population[i];
		if (R.State.Activity.Type == ENpcActivity::Feast && R.State.Activity.Arrive <= World.Now && IsSimulatedNpc(R)) { Here.Add(i); }
	}
	OutKind = FstBold(World, Here, Out);
}

const TCHAR* FeastName(EFeast Kind)
{
	static const TCHAR* Names[] = { TEXT("aucune"), TEXT("la grande fete de l'ecole"), TEXT("un nouveau souverain"), TEXT("la fin de la moisson"), TEXT("les semailles"), TEXT("la plus longue nuit"), TEXT("un mariage"), TEXT("un retour"), TEXT("une naissance"), TEXT("un enterrement") };
	static_assert(UE_ARRAY_COUNT(Names) == (int32)EFeast::Count, "un nom par fete");
	return Names[(int32)Kind < (int32)EFeast::Count ? (int32)Kind : 0];
}
const TCHAR* ContestName(EContest Kind)
{
	static const TCHAR* Names[] = { TEXT("aucun"), TEXT("un tournoi a mains nues"), TEXT("une joute au baton"), TEXT("des enigmes"), TEXT("une course") };
	static_assert(UE_ARRAY_COUNT(Names) == (int32)EContest::Count, "un nom par concours");
	return Names[(int32)Kind < (int32)EContest::Count ? (int32)Kind : 0];
}

FNpcId HoldContest(const FSimWorld& World, EContest Kind, TConstArrayView<FNpcId> Who)
{
	TArray<FNpcId> In(Who.GetData(), Who.Num());
	In.RemoveAll([&World](const FNpcId& Id) { return !FstLive(World, Id); });
	if (In.Num() == 0 || Kind == EContest::None) { return FNpcId(); }
	if (Kind == EContest::Tournament || Kind == EContest::Joust)
	{
		for (int32 Round = 0; In.Num() > 1; ++Round)
		{
			TArray<FNpcId> Next;
			for (int32 k = 0; k + 1 < In.Num(); k += 2) { Next.Add(FstBeats(World, In[k], In[k + 1], Round, Kind == EContest::Joust) ? In[k] : In[k + 1]); }
			if (In.Num() % 2 == 1) { Next.Add(In.Last()); }
			In = MoveTemp(Next);
		}
		return In[0];
	}
	FNpcId Best;
	int32 Most = MIN_int32;
	for (const FNpcId Id : In)
	{
		const FNpcRecord& R = *World.FindNpc(Id);
		const int32 Skill = Kind == EContest::Riddles ? LettersOf(World, Id) + PersonalityAt(World, R, EPersonalityAxis::Curiosity)
			: 2 * (int32)R.State.Attributes[(int32)EPhysicalAttribute::Agility] - R.GetAgeYears(World.Now);
		const int32 Note = Skill + FstDraw(World, 2, Id.Value, (uint64)FstToday(World), 60);
		if (Note > Most || (Note == Most && Id.Value < Best.Value)) { Most = Note; Best = Id; }
	}
	return Best;
}

bool FeastsOn(const FSimWorld& World) { return World.FeastRules.bEnabled && World.Legends.bSeeded && LegendOn(World) && World.Eco.IsReady(); }

void AskFeast(FSimWorld& World, EFeast Kind, FNpcId For)
{
	if (!FeastsOn(World) || !FstFamily(Kind) || !World.FindNpc(For) || World.Feasts.Asked.Num() >= 32) { return; }
	const int32 Today = FstToday(World);
	if (Kind == EFeast::Return && FstDraw(World, 3, For.Value, (uint64)Today) >= 150) { return; }   // un marchand rentre souvent : on ne fete pas chaque fois
	if (World.Feasts.Asked.ContainsByPredicate([For](const FSimFeastAsk& A) { return A.For == For; })) { return; }
	FSimFeastAsk A;
	A.For = For;
	A.Day = Today;
	A.Kind = (uint8)Kind;
	World.Feasts.Asked.Add(A);
}

void AddFeastOptions(const FSimWorld& World, const FNpcRecord& R, FActivityOptions& Options)
{
	const FSimFeast& T = World.Feasts.Tonight;
	const FFeastRules& X = World.FeastRules;
	const int32 Minute = (int32)((World.Now % SimTime::Day) / 60);
	if (T.Day != FstToday(World) || Minute < X.FromMinute || Minute > X.LastMinute || R.GetAgeYears(World.Now) < 5) { return; }
	const EFeast Kind = (EFeast)T.Kind;
	if (FstFamily(Kind) && Algo::BinarySearchBy(T.Guests, R.Identity.Id.Value, [](const FNpcId& G) { return G.Value; }) == INDEX_NONE) { return; }
	int32 Will = 620 + 2 * PersonalityAt(World, R, EPersonalityAxis::Sociability);
	if (Kind == EFeast::School)
	{
		const FSimFaith* F = FaithOf(World, R);
		if (F) { Will += PowerOfSchool(World, F->School) == PowerOfSchool(World, World.Cult.Dominant) ? 2 * F->Faith : -150; }
	}
	else if (FstFamily(Kind)) { Will += R.State.Home == T.Host ? 300 : 150; }
	if (Kind != EFeast::Funeral && EmotionLevel(World, R, EEmotion::Grief) >= 300) { Will -= 400; }   // il n'a pas le coeur a cela
	const int32 C[] = { FMath::Clamp(Will, 0, 960), SimUtility::InvQuadratic(R.Needs[(int32)ENeed::Fatigue].ValueAt(World.Now)) };
	FActivityOption& O = Options.AddDefaulted_GetRef();
	O.Option = EActivityOption::Feast;
	O.Choice.Type = ENpcActivity::Feast;
	O.Choice.Location = T.Place;
	O.Choice.DurationMinutes = FMath::Max(30, X.EndMinute - Minute);
	O.Score = SimUtility::Combine(C, UE_ARRAY_COUNT(C));
	O.AddTerm(EScoreTerm::Evening, C[0]);
	O.AddTerm(EScoreTerm::Fatigue, C[1]);
}

void ExecuteFeast(FSimWorld& World)
{
	const FSimFeast T = World.Feasts.Tonight;                      // copie : tout bouge ensuite
	const FFeastRules& X = World.FeastRules;
	const int32 Today = FstToday(World);
	if (!FeastsOn(World) || T.Day != Today || T.Kind == 0) { return; }
	World.Feasts.Tonight = FSimFeast();
	World.Feasts.LastDay = Today;
	World.Feasts.LastKind = T.Kind;
	const EFeast Kind = (EFeast)T.Kind;
	TArray<int32> Here;
	for (int32 i = 0; i < World.Population.Num(); ++i)
	{
		const FNpcRecord& R = World.Population[i];
		if (R.State.Activity.Type == ENpcActivity::Feast && R.State.Activity.Arrive <= World.Now && IsSimulatedNpc(R)) { Here.Add(i); }
	}
	FFeastStats& S = World.FeastStats;
	++S.Held[(int32)Kind];
	S.Present += Here.Num();
	if (Here.Num() == 0) { return; }
	const bool bDearth = FstDearth(World);
	const bool bReduced = bDearth && !FstFamily(Kind);
	S.Reduced += bReduced ? 1 : 0;

	// 1) Manger et boire, pour de vrai. Chaque foyer apporte sa part ; l'hote nourrit ses invites.
	FSimLocation* Host = SimStock::Find(World, FstFamily(Kind) ? T.Host : Kind == EFeast::School ? World.Cult.Place : World.Domain.Home);
	const FNpcId Head = FstFamily(Kind) ? HouseholdHead(World, T.Host) : FNpcId();
	int32 Adults = 0, Ate = 0, Drank = 0;
	for (const int32 i : Here) { Adults += World.Population[i].GetAgeYears(World.Now) >= 16 ? 1 : 0; }
	if (!bReduced && FstFamily(Kind) && Host)
	{
		const FNpcRecord* H = FstLive(World, Head);
		const int64 Cost = Adults * HallPrice(World, World.DrinkGood);
		const bool bProud = H && PersonalityAt(World, *H, EPersonalityAxis::Ambition) >= X.ProudFrom;
		if (bProud && Host->Money < Cost) { FstBorrow(World, Head, *Host, Cost - FMath::Max<int64>(0, Host->Money)); }
		Host = SimStock::Find(World, T.Host);
		Ate = FstEat(World, *Host, Here.Num());
		Drank = FstDrink(World, Host, Adults, bProud ? Host->Money : Host->Money / 4);
	}
	else if (!bReduced)
	{
		TMap<uint32, int32> ByHome;                                // recherche seulement ; l'ordre vient de Here
		TArray<uint32> Homes;
		for (const int32 i : Here) { int32& N = ByHome.FindOrAdd(World.Population[i].State.Home.Value); if (N++ == 0) { Homes.Add(World.Population[i].State.Home.Value); } }
		int32 Poor = 0;
		for (const uint32 V : Homes)
		{
			FLocationId At; At.Value = V;
			FSimLocation* Home = SimStock::Find(World, At);
			if (Home && CountHomeFood(World, *Home).DaysLeft >= X.HomeDays) { Ate += FstEat(World, *Home, ByHome[V]); } else { Poor += ByHome[V]; }
		}
		if (Host && Poor > 0 && CountHomeFood(World, *Host).TotalFreeKg > Poor) { Ate += FstEat(World, *Host, Poor); }
		Drank = FstDrink(World, Host, Adults, Host ? Host->Money * (Kind == EFeast::School ? 10 : 2) / 100 : 0);
		if (Kind == EFeast::School)                                // la confrerie de l'ecole offre une tournee
		{
			FSimGroup* G = World.Groups.FindByPredicate([&World](const FSimGroup& B) { return B.Kind == (uint8)EGroupKind::Brotherhood && B.School == World.Cult.Dominant; });
			if (G) { Drank += FstBuyDrinks(World, FLocationId(), Adults - Drank, G->Money / 3, [G](FSimLocation& Seller, int64 Money) { G->Money -= (int32)Money; Seller.Money += Money; }); }
		}
	}
	S.Portions += Ate;
	S.Drinks += Drank;

	// 2) La joie, la fatigue qui tombe, l'hote que l'on estime.
	TArray<FNpcId> Ids;
	for (const int32 i : Here)
	{
		FNpcRecord& R = World.Population[i];
		Ids.Add(R.Identity.Id);
		FNpcNeed& Stress = R.Needs[(int32)ENeed::Stress];
		Stress.SetValue(Stress.ValueAt(World.Now) - World.DailyLife.StressAfterBeer * (Drank > 0 ? 2 : 1), World.Now);
	}
	for (const FNpcId Id : Ids)
	{
		AddFeeling(World, Id, Kind == EFeast::Funeral ? EEmotion::Affection : EEmotion::Joy, bReduced ? 60 : 140, EFeelingCause::Feast, 0);
		if (Head.IsValid() && Id != Head && FstLive(World, Head) && World.FindNpc(Id)->GetAgeYears(World.Now) >= 12) { MergeOpinion(World, Id, Head, EOpinionReason::Feast, 4, 12, 3 * SimTime::Year); }
	}
	// 3) Il festoie pendant que d'autres comptent leurs sacs : ceux qui manquent s'en souviennent.
	if (bDearth && FstFamily(Kind) && Kind != EFeast::Funeral && FstLive(World, Head))
	{
		++S.Shamed;
		int32 Told = 0;
		for (const FNpcId Id : Ids)
		{
			const FNpcRecord* R = FstLive(World, Id);
			const FSimLocation* Home = R && R->State.Home != T.Host && R->GetAgeYears(World.Now) >= 16 ? FindLocation(World, R->State.Home) : nullptr;
			if (Home && Told < 5 && CountHomeFood(World, *Home).DaysLeft < X.HomeDays) { ++Told; WitnessFact(World, Id, EFactType::FeastedInDearth, Head, 0); }
		}
	}
	// 4) Un concours, aux fetes du village.
	if (Kind == EFeast::School || Kind == EFeast::Harvest || Kind == EFeast::Court) { FstContest(World, Kind, Here); }
	// 5) Du vin, et deux personnes qui se haissent.
	if (Drank > 0)
	{
		const TSet<FNpcId> There(Ids);                             // recherche seulement
		for (int32 g = 0; g < World.Grievances.Num(); ++g)
		{
			const FSimGrievance G = World.Grievances[g];
			if (G.Force < 400 || !There.Contains(G.Holder) || !There.Contains(G.Target) || !FstLive(World, G.Holder) || !FstLive(World, G.Target)) { continue; }
			if (FstDraw(World, 4, G.Holder.Value, SimSeed::Combine(G.Target.Value, (uint64)Today)) >= X.BrawlPerMille) { continue; }
			if (ExecuteBrawl(World, G.Holder, G.Target, T.Place) != EFightEnd::None) { ++S.Brawls; }
			break;
		}
	}
	S.Story = FString::Printf(TEXT("jour %d : %s. %d presents, %d portions, %d boissons%s."), Today, FeastName(Kind), Here.Num(), Ate, Drank, bDearth ? TEXT(", en pleine disette") : TEXT(""));
}

void FeastVillageDay(FSimWorld& World, const FSimDate& Date)
{
	if (!FeastsOn(World)) { return; }
	const FFeastRules& X = World.FeastRules;
	const int32 Today = FstToday(World);
	FSimFeasts& W = World.Feasts;
	W.Tonight = FSimFeast();
	EFeast Kind = EFeast::None;
	FNpcId For;
	const FSchoolDef* S = SchoolDef(World, World.Cult.Dominant);
	const int32 Mine = World.Realm.Mine;
	const int32 Since = World.Realm.States.IsValidIndex(Mine) ? World.Realm.States[Mine].RulerSince : 0;
	const bool bNewRuler = W.RulerSince != 0 && Since != W.RulerSince;
	W.RulerSince = Since;
	if (S && Date.Month + 1 == S->FeastMonth && Date.DayOfMonth == S->FeastDay) { Kind = EFeast::School; }
	else if (bNewRuler) { Kind = EFeast::Court; }
	else if (Date.DayOfYear == 258) { Kind = EFeast::Harvest; }
	else if (Date.DayOfYear == 304) { Kind = EFeast::Sowing; }
	else if (Date.DayOfYear == 354) { Kind = EFeast::LongNight; }
	W.Asked.RemoveAll([Today, &X](const FSimFeastAsk& A) { return Today - A.Day > X.AskDays; });
	if (Kind == EFeast::None && W.Asked.Num() > 0)
	{
		int32 Best = 0;
		for (int32 k = 1; k < W.Asked.Num(); ++k) { if (W.Asked[k].Kind < W.Asked[Best].Kind) { Best = k; } }
		Kind = (EFeast)W.Asked[Best].Kind;
		For = W.Asked[Best].For;
		W.Asked.RemoveAt(Best);
	}
	if (Kind == EFeast::None) { return; }
	FSimFeast T;
	T.Kind = (uint8)Kind;
	T.Day = Today;
	T.For = For;
	T.Place = Kind == EFeast::School && World.Cult.Place.IsValid() ? World.Cult.Place : World.Eco.Hall;
	if (FstFamily(Kind))
	{
		const FNpcRecord* R = World.FindNpc(For);
		T.Host = R ? R->State.Home : FLocationId();
		const FNpcRecord* H = FstLive(World, HouseholdHead(World, T.Host));
		if (!H || H->GetAgeYears(World.Now) < 16) { return; }
		// En disette, on renonce. Sauf celui a qui le regard des autres importe plus que le grenier. Un mort, lui, se veille toujours.
		if (Kind != EFeast::Funeral && FstDearth(World) && PersonalityAt(World, *H, EPersonalityAxis::Ambition) < X.ProudFrom) { ++World.FeastStats.Cancelled; return; }
		FstInvite(World, For, T.Guests);
		if (T.Guests.Num() < 3) { return; }
		if (T.Guests.Num() <= 12) { T.Place = T.Host; }
	}
	else if (Kind != EFeast::School && FstDearth(World)) { ++World.FeastStats.Cancelled; return; }
	W.Tonight = T;
	ScheduleEvent(World, (FSimTime)Today * SimTime::Day + (FSimTime)(X.EndMinute - 10) * 60, ESimEventType::Feast, FNpcId());
}

void SerializeFeasts(FArchive& Ar, FSimWorld& World)
{
	FSimFeasts& W = World.Feasts;
	FSimFeast& T = W.Tonight;
	Ar << T.Day; Ar << T.Place; Ar << T.Host; Ar << T.For; Ar << T.Kind;
	auto Count = [&Ar](int32 Num) { Ar << Num; if (Num < 0 || Num > 10000) { Ar.SetError(); Num = 0; } return Num; };
	T.Guests.SetNum(Count(T.Guests.Num()));
	for (FNpcId& G : T.Guests) { Ar << G; }
	W.Asked.SetNum(Count(W.Asked.Num()));
	for (FSimFeastAsk& A : W.Asked) { Ar << A.For; Ar << A.Day; Ar << A.Kind; }
	Ar << W.LastDay; Ar << W.LastKind; Ar << W.LastContest; Ar << W.RulerSince;
}

bool ValidateFeasts(const FSimWorld& World, FString& OutError)
{
	const FSimFeasts& W = World.Feasts;
	if (W.Tonight.Kind >= (uint8)EFeast::Count || W.LastContest >= (uint8)EContest::Count) { OutError = TEXT("Fetes : sorte inconnue"); return false; }
	for (int32 k = 1; k < W.Tonight.Guests.Num(); ++k) { if (W.Tonight.Guests[k - 1].Value >= W.Tonight.Guests[k].Value) { OutError = TEXT("Fetes : invites non tries"); return false; } }
	for (const FSimFeastAsk& A : W.Asked) { if (!FstFamily((EFeast)A.Kind) || A.Kind >= (uint8)EFeast::Count) { OutError = TEXT("Fetes : une demande n'est pas une fete de famille"); return false; } }
	return true;
}

FString DescribeFeasts(const FSimWorld& World)
{
	const FFeastStats& S = World.FeastStats;
	int32 All = 0;
	FString Kinds;
	for (int32 k = 1; k < (int32)EFeast::Count; ++k) { All += S.Held[k]; if (S.Held[k] > 0) { Kinds += FString::Printf(TEXT(" %s %d ;"), FeastName((EFeast)k), S.Held[k]); } }
	FString Text = FString::Printf(TEXT("Fetes : %d tenues, %d annulees, %d reduites, %d presents en moyenne ; %lld portions et %lld boissons consommees.%s"), All, S.Cancelled, S.Reduced, All > 0 ? S.Present / All : 0,
		(long long)S.Portions, (long long)S.Drinks, *Kinds);
	Text += FString::Printf(TEXT("\n  Pour paraitre : %d dettes, %lld deniers. Fetes mal vues en disette : %d. Bagarres : %d. Concours : %d tournois, %d joutes, %d enigmes, %d courses."), S.Debts, (long long)S.Owed, S.Shamed, S.Brawls,
		S.Contests[1], S.Contests[2], S.Contests[3], S.Contests[4]);
	for (const FString* Story : { &S.Story, &S.Contest }) { if (!Story->IsEmpty()) { Text += TEXT("\n  ") + *Story; } }
	return Text;
}
