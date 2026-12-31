#include "Sim/SimFaith.h"
#include "Sim/SimWorld.h"
#include "Sim/SimCalendar.h"
#include "Sim/SimUtility.h"
#include "Catalog/SimCatalog.h"
#include "Random/SimSeed.h"

// Phase 11A : le clerge, le lieu sacre, la ceremonie, l'argent du culte, l'asile. Noms prefixes "Clt".
namespace
{
	constexpr int32 CltOne = 1000;
	int32 CltToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }

	int32 CltDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
	{
		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Faith), 100 + Use);
		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
		return (int32)Rng.RangeInt(0, FMath::Max(0, Max));
	}

	const FSimJobDef* CltJob(const FSimWorld& World) { return World.Jobs.FindByPredicate([](const FSimJobDef& J) { return J.bClergy; }); }
	bool CltIs(const FSimWorld& World, const FNpcRecord& R) { const FSimJobDef* J = FindJob(World, R.State.Job); return J && J->bClergy; }
	int64 CltDayWage(const FSimWorld& World) { return (int64)World.Economy.TownWagePerDay * PriceLevel(World) / CltOne; }

	const FNpcRecord* CltLive(const FSimWorld& World, FNpcId Id)
	{
		const FNpcRecord* R = Id.IsValid() ? World.FindNpc(Id) : nullptr;
		return R && IsSimulatedNpc(*R) ? R : nullptr;
	}

	int32 CltZeal(const FSimWorld& World, const FNpcRecord& R)
	{
		return PersonalityAt(World, R, EPersonalityAxis::Aggressiveness) + ValueAt(World, R, ESimValue::Faith) - CountryOf(World).Tolerance;
	}

	// Le plus croyant d'une ecole. Un metier dont le village depend ne se quitte pas.
	FNpcId CltBest(const FSimWorld& World, uint8 School, int32 MinAge, int32 MaxAge, int32 MinFaith)
	{
		FNpcId Best;
		int32 Note = MIN_int32;
		for (int32 i = 0; i < World.Population.Num() && i < World.Faiths.Num(); ++i)
		{
			const FNpcRecord& R = World.Population[i];
			const FSimFaith& F = World.Faiths[i];
			if (F.School != School || F.Faith < MinFaith || !IsSimulatedNpc(R)) { continue; }
			const int32 Age = R.GetAgeYears(World.Now);
			const FSimJobDef* Job = FindJob(World, R.State.Job);
			const FNpcId Id = R.Identity.Id;
			if (Age < MinAge || Age > MaxAge || (Job && (Job->bEssential || Job->bClergy)) || IsNoble(World, R) || FindHeld(World, Id) || FindOutlaw(World, Id) || IsTravelling(World, Id)) { continue; }
			const int32 N = 4 * F.Faith + LettersOf(World, Id) + PersonalityAt(World, R, EPersonalityAxis::Discipline) + (!Job || Job->bLabourer ? 300 : 0);
			if (N > Note) { Note = N; Best = Id; }
		}
		return Best;
	}

	// L'ecole que le village suit vraiment. Une autre ne s'installe que quand la place est vide.
	uint8 CltMajority(const FSimWorld& World)
	{
		int32 By[256] = {};
		for (int32 i = 0; i < World.Faiths.Num() && i < World.Population.Num(); ++i) { if (IsSimulatedNpc(World.Population[i])) { ++By[World.Faiths[i].School]; } }
		uint8 Best = World.Cult.Dominant;
		for (int32 s = 1; World.Schools.IsValid() && s <= World.Schools->List.Num(); ++s) { if (By[s] > By[Best]) { Best = (uint8)s; } }
		return Best;
	}

	void CltSuccession(FSimWorld& World, const FSimDate& Date)
	{
		FSimCult& C = World.Cult;
		const FFaithRules& X = World.FaithRules;
		const int32 Today = CltToday(World);
		const FNpcId Priest = FindClergy(World);
		if (Priest.IsValid())
		{
			C.EmptySince = -1;
			// Il forme un jeune, tant qu'il en a le temps.
			const FNpcRecord* P = CltLive(World, C.Pupil);
			const FSimFaith* F = P ? FaithOf(World, *P) : nullptr;
			if (Date.DayOfMonth == 1 && (!F || F->School != C.Dominant || F->Faith < 40))
			{
				for (FSimFaith& Any : World.Faiths) { Any.Flags &= (uint8)~FaithFlag::Pupil; }
				C.Pupil = CltBest(World, C.Dominant, 14, 26, 60);
				const int32* i = C.Pupil.IsValid() ? World.IndexById.Find(C.Pupil.Value) : nullptr;
				if (i) { World.Faiths[*i].Flags |= FaithFlag::Pupil; }
			}
			return;
		}
		if (World.MouthsTotal < 150) { return; }
		if (C.EmptySince < 0)
		{
			C.EmptySince = Today;
			C.EnvoyDay = Today + X.EnvoyMin + CltDraw(World, 1, (uint64)Today, 0, X.EnvoySpread);
			C.Dominant = CltMajority(World);
		}
		// Un eleve prend la suite ; sinon l'ecole envoie quelqu'un former un habitant ; en attendant, la foi baisse.
		const FNpcRecord* P = CltLive(World, C.Pupil);
		const FSimFaith* F = P ? FaithOf(World, *P) : nullptr;
		if (F && F->School == C.Dominant && P->GetAgeYears(World.Now) >= 18 && !FindHeld(World, C.Pupil) && !IsTravelling(World, C.Pupil))
		{
			++World.FaithStats.Successions;
			World.FaithStats.Clergy = FString::Printf(TEXT("jour %d : %u, %d ans, prend la suite du clerge qui l'a forme."), Today, C.Pupil.Value, P->GetAgeYears(World.Now));
			const FNpcId Next = C.Pupil;
			AppointClergy(World, Next);
			return;
		}
		if (Today >= C.EnvoyDay)
		{
			const FNpcId Next = CltBest(World, C.Dominant, 20, 60, 30);
			if (!Next.IsValid()) { C.EnvoyDay = Today + X.EnvoyMin; return; }
			++World.FaithStats.Envoys;
			World.FaithStats.Clergy = FString::Printf(TEXT("jour %d : apres %d jours sans clerge, l'ecole forme %u."), Today, Today - C.EmptySince, Next.Value);
			AppointClergy(World, Next);
			return;
		}
		if (Date.DayOfSeason == 0)
		{
			for (int32 i = 0; i < World.Faiths.Num(); ++i) { FSimFaith& Any = World.Faiths[i]; if (Any.School == C.Dominant && Any.Faith > 0) { --Any.Faith; } }
		}
	}

	// Le grenier et la caisse, pour ceux qui n'ont rien. Selon le coeur du clerge.
	// bUrgent : chaque semaine, le grain seulement, a ceux dont le grenier est vide. Avoir des pieces ne nourrit pas quand plus rien n'est a vendre.
	void CltAid(FSimWorld& World, const FNpcRecord& Priest, bool bUrgent)
	{
		FSimLocation* Place = SimStock::Find(World, World.Cult.Place);
		if (!Place || !World.Eco.IsReady()) { return; }
		const FFaithRules& X = World.FaithRules;
		const int32 Heart = FMath::Clamp(700 + 3 * PersonalityAt(World, Priest, EPersonalityAxis::Loyalty) - 3 * (ValueAt(World, Priest, ESimValue::Money) - 50), 200, CltOne);
		struct FNeedy { FLocationId Home; int32 Days; };
		TArray<FNeedy> Needy;
		for (const FSimLocation& L : World.Locations)
		{
			if (L.Kind != ELocationKind::House || L.Mouths == 0) { continue; }
			const bool bPoor = !bUrgent && L.Money <= 2 * CltDayWage(World);
			const FHomeFood Food = CountHomeFood(World, L);
			if (Food.DaysLeft < (bPoor ? 25 : 7)) { Needy.Add({ L.Id, Food.DaysLeft }); }
		}
		Needy.Sort([](const FNeedy& A, const FNeedy& B) { return A.Days != B.Days ? A.Days < B.Days : A.Home.Value < B.Home.Value; });
		for (const FNeedy& N : Needy)
		{
			FSimLocation* Home = SimStock::Find(World, N.Home);
			int32 Want = X.AidKgPerMouth * Home->Mouths * Heart / CltOne, Given = 0;
			for (int32 c = 1; c < (int32)ECrop::Count && Want > 0; ++c)
			{
				const int32 Moved = SimStock::Move(World, *Place, *Home, World.Eco.Crop[c], Want);
				Want -= Moved;
				Given += Moved;
			}
			int64 Coins = 0;
			if (Want > 0 && !bUrgent)                                  // plus de grain : quelques pieces, tant que la caisse tient
			{
				Coins = FMath::Clamp<int64>(5 * CltDayWage(World) * Heart / CltOne, 0, FMath::Max<int64>(0, Place->Money - 14 * CltDayWage(World)) / 5);
				PayMoney(*Place, *Home, Coins);
			}
			if (Given == 0 && Coins == 0) { break; }
			++World.FaithStats.Aided;
			World.FaithStats.AidKg += Given;
			World.FaithStats.AidMoney += Coins;
			const FNpcId Head = HouseholdHead(World, N.Home);
			if (Head.IsValid() && Head != Priest.Identity.Id) { AddService(World, Head, Priest.Identity.Id, EServiceKind::Food, FMath::Max(1, Given / 2)); }
		}
		if (bUrgent) { return; }
		// Le grain de trop se vend a la halle : il nourrit le village, et la caisse nourrit le clerge.
		FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
		for (int32 c = 1; Hall && c < (int32)ECrop::Count; ++c)
		{
			const FGoodIndex Crop = World.Eco.Crop[c];
			const int64 Price = FMath::Max<int64>(1, GoingPrice(World, Crop));
			const int32 Extra = (int32)FMath::Min<int64>((SimStock::Count(*Place, Crop) - X.KeepKg) / 4, FMath::Max<int64>(0, Hall->Money) / 10 / Price);
			if (Extra <= 0) { continue; }
			const int32 Moved = SimStock::Move(World, *Place, *Hall, Crop, Extra);
			PayMoney(*Hall, *Place, (int64)Moved * Price);
		}
	}

	// Toit, murs, chemin : ce qui depasse la reserve redevient des journees. Sans terre d'abord. Sinon tout l'argent du village dormirait ici.
	void CltWorks(FSimWorld& World, const FNpcRecord& Priest)
	{
		FSimLocation* Place = SimStock::Find(World, World.Cult.Place);
		if (!Place) { return; }
		const FFaithRules& X = World.FaithRules;
		const int64 Day = CltDayWage(World);
		const int32 Miser = 500 + 10 * ValueAt(World, Priest, ESimValue::Money);   // l'avare garde trois fois plus que le genereux
		int64 Budget = FMath::Max<int64>(0, Place->Money - Day * X.WorksKeepDays * Miser / CltOne) * X.WorksPerMille / CltOne;
		TArray<int32> Hands[2];
		Hands[0].SetNumZeroed(World.Locations.Num());
		Hands[1].SetNumZeroed(World.Locations.Num());
		int64 Total[2] = {};
		for (const FNpcRecord& R : World.Population)
		{
			const int32 At = (int32)R.State.Home.Value - 1, Age = R.GetAgeYears(World.Now);
			const FSimJobDef* Job = FindJob(World, R.State.Job);
			if (!IsSimulatedNpc(R) || !World.Locations.IsValidIndex(At) || IsNoble(World, R) || Age < 16 || Age > 60 || (Job && (Job->bTownPaid || Job->bClergy)) || IsBedridden(World, R.Identity.Id)) { continue; }
			const int32 k = FindParcel(World, R.State.Home) ? 1 : 0;
			++Hands[k][At];
			++Total[k];
		}
		for (int32 k = 0; k < 2; ++k)
		{
			if (Total[k] == 0 || Budget < Total[k]) { continue; }
			const int64 Each = FMath::Min<int64>(Budget / Total[k], Day * X.WorksDays);
			for (int32 L = 0; L < Hands[k].Num(); ++L)
			{
				if (Hands[k][L] > 0) { PayMoney(*Place, World.Locations[L], Each * Hands[k][L]); }
			}
			Budget -= Each * Total[k];
			World.FaithStats.Works += Each * Total[k];
		}
	}

	// Une peine d'asile : le violer est possible, et cela se sait.
	void CltAsylum(FSimWorld& World)
	{
		const FNpcId Judge = FindOffice(World, EOffice::Judge);
		const FNpcRecord* J = CltLive(World, Judge);
		if (!J) { return; }
		const int32 Hard = PersonalityAt(World, *J, EPersonalityAxis::Aggressiveness) - ValueAt(World, *J, ESimValue::Faith);
		const TArray<FSimSentence> Held = World.Sentences;             // copie : une peine peut tuer
		for (const FSimSentence& S : Held)
		{
			if (S.Kind != (uint8)ESentence::Asylum || CltDraw(World, 2, S.Npc.Value, (uint64)CltToday(World)) >= 3 * Hard) { continue; }
			++World.FaithStats.AsylumBroken;
			TArray<FNpcId> Shocked;                                    // ceux qui etaient a la derniere ceremonie : les plus croyants
			for (int32 i = 0; i < World.Population.Num() && i < World.Faiths.Num(); ++i)
			{
				const FNpcRecord& R = World.Population[i];
				if (IsSimulatedNpc(R) && World.Faiths[i].School == World.Cult.Dominant && World.Faiths[i].Faith >= 60 && R.Identity.Id != Judge && R.GetAgeYears(World.Now) >= 16) { Shocked.Add(R.Identity.Id); }
			}
			for (const FNpcId Id : Shocked)
			{
				WitnessFact(World, Id, EFactType::BrokeAsylum, Judge, S.Npc.Value, 900);
				DriftFaith(World, Id, 2);
			}
			CarryOutSentence(World, S.Case);
		}
	}
}

// =====================================================================
//  Le clerge
// =====================================================================
FNpcId FindClergy(const FSimWorld& World)
{
	const FSimJobDef* Job = CltJob(World);
	if (!Job) { return FNpcId(); }
	for (const FNpcRecord& R : World.Population) { if (R.State.Job == Job->Id && IsSimulatedNpc(R)) { return R.Identity.Id; } }
	return FNpcId();
}

void AppointClergy(FSimWorld& World, FNpcId Npc)
{
	const FSimJobDef* Job = CltJob(World);
	FNpcRecord* R = World.FindNpc(Npc);
	const int32* i = World.IndexById.Find(Npc.Value);
	if (!Job || !R || !i || !World.Faiths.IsValidIndex(*i)) { return; }
	R->State.Job = Job->Id;
	FSimFaith& F = World.Faiths[*i];
	F.School = World.Cult.Dominant;
	F.Faith = (uint8)FMath::Max<int32>(F.Faith, World.FaithRules.BearerFaith);
	F.Flags &= (uint8)~(FaithFlag::Pupil | FaithFlag::Pretends);
	World.Cult.EmptySince = -1;
	if (World.Cult.Pupil == Npc) { World.Cult.Pupil = FNpcId(); }
}

void PayTithe(FSimWorld& World, FGoodIndex Crop, int32 Kg)
{
	FSimLocation* Place = SimStock::Find(World, World.Cult.Place);
	if (!Place || Kg <= 0) { return; }
	SimStock::Produce(World, *Place, Crop, Kg);                    // la gerbe n'existait pas encore dans les comptes : elle nait ici
	World.FaithStats.TitheKg += Kg;
}

// Une journee de travail, et seulement pour qui en a trois devant lui.
void CultFee(FSimWorld& World, FNpcId Payer)
{
	const FNpcRecord* R = CltLive(World, Payer);
	FSimLocation* Home = R ? SimStock::Find(World, R->State.Home) : nullptr;
	FSimLocation* Place = SimStock::Find(World, World.Cult.Place);
	const int64 Fee = CltDayWage(World);
	if (!Home || !Place || !FindClergy(World).IsValid() || Home->Money < 3 * Fee) { return; }
	PayMoney(*Home, *Place, Fee);
	World.FaithStats.Fees += Fee;
}

void FaithOnBurial(FSimWorld& World, FNpcId Dead)
{
	if (!FaithOn(World)) { return; }
	const FNpcRecord* D = World.FindNpc(Dead);
	const FNpcId Head = D ? HouseholdHead(World, D->State.Home) : FNpcId();
	if (Head.IsValid() && Head != Dead) { CultFee(World, Head); }
}

// =====================================================================
//  La ceremonie : une seule boucle sur les presents, jamais sur les paires
// =====================================================================
void AddFaithOptions(const FSimWorld& World, const FNpcRecord& R, FActivityOptions& Options)
{
	const FFaithRules& X = World.FaithRules;
	const int32 Minute = (int32)((World.Now % SimTime::Day) / 60);
	if (Minute < X.CeremonyFrom || Minute > X.CeremonyTo || !FaithOn(World) || !World.Cult.Place.IsValid() || !IsRestDay(World, World.Now / SimTime::Day)) { return; }
	const FSimFaith* F = FaithOf(World, R);
	if (!F || R.GetAgeYears(World.Now) < 7) { return; }
	const bool bPriest = CltIs(World, R);
	const bool bMine = F->School == World.Cult.Dominant || F->School == FaithSchool::Many || PowerOfSchool(World, F->School) == PowerOfSchool(World, World.Cult.Dominant);
	// La foi, ou la peur du regard. Celui d'une autre religion prie chez lui.
	const int32 Gaze = IsCivilised(World) ? 0 : World.Cult.DominantShare / 2;
	const int32 Will = bPriest ? CltOne : F->Has(FaithFlag::Pretends) ? 300 + Gaze : bMine ? 200 + 6 * F->Faith + Gaze / 3 : 0;
	if (Will < 350) { return; }
	const int32 C[] = { FMath::Min(Will, 950), SimUtility::InvQuadratic(R.Needs[(int32)ENeed::Fatigue].ValueAt(World.Now)) };
	FActivityOption& O = Options.AddDefaulted_GetRef();
	O.Option = EActivityOption::Ceremony;
	O.Choice.Type = ENpcActivity::Ceremony;
	O.Choice.Location = World.Cult.Place;
	O.Choice.DurationMinutes = FMath::Max(30, X.CeremonyEnd - Minute);
	O.Score = SimUtility::Combine(C, UE_ARRAY_COUNT(C));
	O.AddTerm(EScoreTerm::Faith, C[0]);
	O.AddTerm(EScoreTerm::Fatigue, C[1]);
}

FSermonPlan PlanSermon(const FSimWorld& World)
{
	FSermonPlan Out;
	const FNpcId Priest = FindClergy(World);
	const FNpcRecord* P = CltLive(World, Priest);
	if (!P) { return Out; }
	const uint8 School = World.Faiths[*World.IndexById.Find(Priest.Value)].School;
	const int32 Zeal = CltZeal(World, *P);
	int32 Best = 0;
	for (const FSimFact& F : FactsOf(World, Priest))
	{
		const FFactDef& D = FactDef(F.Type);
		const FNpcRecord* Who = World.FindNpc(F.Subject);
		if (!Who || F.Subject == Priest || D.Sensitivity > 500 || F.Certainty() < 600 || CltToday(World) - FactDay(*P, F) > 40) { continue; }
		const bool bBad = D.Opinion < 0;
		const FSimFaith* Theirs = FaithOf(World, *Who);
		const bool bOther = Theirs && PowerOfSchool(World, Theirs->School) != PowerOfSchool(World, School);
		// Designer quelqu'un d'une autre foi est une hostilite religieuse : le ki ne le fait jamais.
		if (bBad && Zeal < World.FaithRules.ZealFrom) { continue; }
		if (bBad && bOther && !MayStartReligiousHostility(World, School)) { ++Out.PassedOver; continue; }
		const int32 Note = D.Importance + (bBad && bOther ? 200 : 0);
		if (Note > Best) { Best = Note; Out.Said = &F; Out.Kind = bBad ? 3 : 0; Out.bOther = bBad && bOther; }
	}
	if (Out.Kind == 3) { return Out; }
	Out.bOther = false;
	if (World.HelpRequests.Num() > 0) { Out.Kind = 2; return Out; }
	int32 Hot = 0;                                                 // de vraies haines dans le village : il appelle au calme
	for (const FSimGrievance& G : World.Grievances) { Hot += G.Force >= 500 ? 1 : 0; }
	Out.Kind = Hot > World.MouthsTotal / 60 ? 1 : 0;
	return Out;
}

void ExecuteCeremony(FSimWorld& World)
{
	const FNpcId Priest = FindClergy(World);
	const FNpcRecord* P = CltLive(World, Priest);
	FSimLocation* Place = SimStock::Find(World, World.Cult.Place);
	if (!FaithOn(World) || !Place) { return; }
	TArray<int32> Here;
	for (int32 i = 0; i < World.Population.Num() && i < World.Faiths.Num(); ++i)
	{
		const FNpcActivity& A = World.Population[i].State.Activity;
		if (A.Type == ENpcActivity::Ceremony && A.Arrive <= World.Now && IsSimulatedNpc(World.Population[i])) { Here.Add(i); }
	}
	FFaithStats& S = World.FaithStats;
	++S.Ceremonies;
	S.Present += Here.Num();
	if (Here.Num() == 0) { return; }

	// Les dons : un par foyer, selon la foi, les moyens et l'avarice.
	TSet<uint32> Gave;                                             // recherche seulement
	const int32 Rate = TitheRate(World) > 0 ? World.FaithRules.GiftWithTithe : World.FaithRules.GiftPerMilleWeek;
	for (const int32 i : Here)
	{
		const FNpcRecord& R = World.Population[i];
		FSimLocation* Home = SimStock::Find(World, R.State.Home);
		if (!Home || R.Identity.Id == Priest || Gave.Contains(Home->Id.Value) || R.GetAgeYears(World.Now) < 16) { continue; }
		Gave.Add(Home->Id.Value);
		const int64 Gift = FMath::Max<int64>(0, Home->Money) * Rate * World.Faiths[i].Faith / 100 * (150 - ValueAt(World, R, ESimValue::Money)) / 100 / CltOne;
		PayMoney(*Home, *Place, Gift);
		S.Gifts += Gift;
	}

	// Le sermon : un VRAI fait du village, pris dans le carnet du clerge.
	const FSermonPlan Sermon = PlanSermon(World);
	const FSimFact* Said = Sermon.Said;
	const int32 Kind = Sermon.Kind;
	S.KiPassedOver += Sermon.PassedOver;
	if (Kind == 3 && Sermon.bOther)
	{
		int32& Count = PowerOfSchool(World, World.Faiths[*World.IndexById.Find(Priest.Value)].School) == EPowerSource::Ki ? S.KiHostile : S.OtherHostile;   // KiHostile mesure la regle : doit rester a zero
		++Count;
	}
	++S.Sermons[Kind];
	const bool bSaid = Said != nullptr;
	const FSimFact Fact = bSaid ? *Said : FSimFact();               // copie : TellFact deplace les carnets
	TArray<FNpcId> Ids;
	for (const int32 i : Here) { Ids.Add(World.Population[i].Identity.Id); }
	const bool bCalm = Kind == 1;
	for (const FNpcId Id : Ids)
	{
		if (FNpcRecord* R = World.FindNpc(Id))
		{
			FNpcNeed& Stress = R->Needs[(int32)ENeed::Stress];
			Stress.SetValue(Stress.ValueAt(World.Now) - 150, World.Now);
			if (bCalm) { for (FSimGrievance& G : World.Grievances) { if (G.Holder == Id) { G.Force = (int16)(G.Force * 98 / 100); } } }
		}
		if (Id == Priest) { continue; }
		AddFeeling(World, Id, Kind == 0 ? EEmotion::Hope : EEmotion::Affection, 80, EFeelingCause::Prayed, 0);
		if (bSaid && Fact.Subject != Id) { TellFact(World, Priest, Id, Fact); }
	}
	if (Kind == 2)                                                 // « aidez-les » : ceux qui ecoutent y pensent davantage
	{
		const FNpcId Asker = World.HelpRequests[0].Asker;
		for (const FNpcId Id : Ids) { if (Id != Asker) { MergeOpinion(World, Id, Asker, EOpinionReason::Sermon, 5, 10, SimTime::Year); } }
	}
}

// =====================================================================
//  L'asile
// =====================================================================
bool SeekAsylum(FSimWorld& World, FNpcId Accused, uint32 Case)
{
	if (!FaithOn(World) || !World.Cult.Place.IsValid()) { return false; }
	const FNpcId Priest = FindClergy(World);
	const FNpcRecord* P = CltLive(World, Priest);
	const FNpcRecord* A = CltLive(World, Accused);
	if (!P || !A || Priest == Accused) { return false; }
	// Il court jusqu'au lieu sacre s'il en a l'idee ; on le laisse entrer, ou non.
	const int32 Run = 300 + 3 * ValueAt(World, *A, ESimValue::Faith) - 2 * PersonalityAt(World, *A, EPersonalityAxis::Discipline);
	const int32 Open = 500 + 3 * PersonalityAt(World, *P, EPersonalityAxis::Loyalty) + 3 * GetOpinion(World, Priest, Accused, World.Now);
	if (CltDraw(World, 3, Accused.Value, Case) >= Run || CltDraw(World, 4, Accused.Value, Case) >= Open) { return false; }
	++World.FaithStats.Asylum;
	HoldNpc(World, Accused, ESentence::Asylum, AsylumDays(World), Case);
	return true;
}

void AsylumEnd(FSimWorld& World, FNpcId Npc, uint32 Case)
{
	const FNpcRecord* A = CltLive(World, Npc);
	if (!A) { return; }
	const int32 Leave = 300 + 3 * PersonalityAt(World, *A, EPersonalityAxis::Courage) - 3 * ValueAt(World, *A, ESimValue::Family);
	if (CltDraw(World, 5, Npc.Value, Case) < Leave && BanishNpc(World, Npc, false)) { ++World.FaithStats.AsylumExile; return; }
	++World.FaithStats.AsylumSurrender;
	CarryOutSentence(World, Case);
}

// =====================================================================
//  Chaque nuit
// =====================================================================
void CultVillageDay(FSimWorld& World, const FSimDate& Date)
{
	const int32 Today = CltToday(World);
	CltSuccession(World, Date);
	if (World.Sentences.Num() > 0) { CltAsylum(World); }
	const FNpcId Priest = FindClergy(World);
	const FNpcRecord* P = CltLive(World, Priest);
	FSimLocation* Place = SimStock::Find(World, World.Cult.Place);
	if (!Place) { return; }
	if (IsRestDay(World, Today) && World.Cult.GoneDay != Today)
	{
		World.Cult.GoneDay = Today;
		ScheduleEvent(World, (FSimTime)Today * SimTime::Day + (FSimTime)(World.FaithRules.CeremonyEnd - 10) * 60, ESimEventType::Ceremony, FNpcId());
		if (FSimLocation* Home = P ? SimStock::Find(World, P->State.Home) : nullptr)
		{
			const int64 Wage = FMath::Clamp<int64>(7 * CltDayWage(World) * World.FaithRules.WagePerMille / CltOne, 0, FMath::Max<int64>(0, Place->Money));
			PayMoney(*Place, *Home, Wage);
			World.FaithStats.Wages += Wage;
		}
	}
	for (const FSimLocation& L : World.Locations) { TidyOccupants(World, L.Id); }   // la foule d'hier est repartie : ceremonie, assemblee, fete
	if (P && Date.DayOfMonth != 1 && IsRestDay(World, Today)) { CltAid(World, *P, true); }
	if (Date.DayOfMonth != 1 || !P) { return; }
	CltAid(World, *P, false);
	CltWorks(World, *P);
	// Sincere ou corrompu. Le vol lui-meme appartient a la phase 9.
	const int32 Greed = ValueAt(World, *P, ESimValue::Money) - PersonalityAt(World, *P, EPersonalityAxis::Honesty) - ValueAt(World, *P, ESimValue::Faith) / 2;
	if (Greed > 30 && CltDraw(World, 6, Priest.Value, (uint64)Today) < World.FaithRules.EmbezzlePerMille)
	{
		const int64 Took = EmbezzleBox(World, Priest, World.Cult.Place, Place->Money / 10);
		if (Took > 0) { ++World.FaithStats.Embezzled; World.FaithStats.Stolen += Took; }
	}
}
