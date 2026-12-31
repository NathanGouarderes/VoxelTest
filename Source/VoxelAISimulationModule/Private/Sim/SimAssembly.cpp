#include "Sim/SimAssembly.h"
#include "Sim/SimSociety.h"
#include "Sim/SimWorld.h"
#include "Sim/SimCalendar.h"
#include "Sim/SimCrisis.h"
#include "Sim/SimInjury.h"
#include "Sim/SimJustice.h"
#include "Sim/SimLord.h"
#include "Sim/SimPlot.h"
#include "Sim/SimRealm.h"
#include "Sim/SimTalk.h"
#include "Sim/SimUtility.h"
#include "Random/SimSeed.h"

// Phase 11C : le maire et l'assemblee. Noms prefixes "Asm".
namespace
{
	constexpr int32 AsmOne = 1000;
	int32 AsmToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
	int32 AsmDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
	{
		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Society), 200 + Use);
		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
		return (int32)Rng.RangeInt(0, FMath::Max(0, Max));
	}
	const FNpcRecord* AsmLive(const FSimWorld& World, FNpcId Id) { const FNpcRecord* R = World.FindNpc(Id); return R && IsSimulatedNpc(*R) ? R : nullptr; }
	int64 AsmPurse(const FSimWorld& World, const FSimLocation& L) { return (int64)World.Economy.StartPursePerMouth * FMath::Max(1, (int32)L.Mouths) * PriceLevel(World) / AsmOne; }
	bool AsmFit(const FSimWorld& World, const FNpcRecord& R) { return IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= 18 && !FindOutlaw(World, R.Identity.Id) && !FindHeld(World, R.Identity.Id) && !IsBedridden(World, R.Identity.Id); }

	/** Ce que le village pense de lui, en moyenne, parmi ceux qui en pensent quelque chose. */
	int32 AsmAnger(const FSimWorld& World)
	{
		int64 Sum = 0; int32 N = 0;
		for (const FNpcRecord& R : World.Population)
		{
			if (!AsmFit(World, R) || IsNoble(World, R)) { continue; }
			Sum += GetOpinion(World, R.Identity.Id, World.Domain.Head, World.Now); ++N;
		}
		return N > 0 ? (int32)(Sum / N) : 0;
	}
	int32 AsmWorry(const FSimWorld& World)
	{
		int64 Sum = 0; int32 N = 0;
		for (const FSimLocation& L : World.Locations) { if (L.Kind == ELocationKind::House && L.Mouths > 0) { Sum += WorryOf(World, L.Id); ++N; } }
		return N > 0 ? (int32)(Sum / N) : 0;
	}
	int32 AsmThefts(const FSimWorld& World)
	{
		int32 N = 0;
		for (const FSimCase& C : World.Cases) { N += C.Fact == EFactType::Stole && AsmToday(World) - C.OpenDay < 120 ? 1 : 0; }
		return N;
	}

	/** Le maire : nomme par le seigneur, le clerge ou les anciens, ou choisi par le village. La table decide, pas ce fichier. */
	void AsmMayor(FSimWorld& World)
	{
		FSimAssembly& A = World.Assembly;
		const FNpcRecord* Now = AsmLive(World, A.Mayor);
		if (Now && AsmFit(World, *Now) && Now->GetAgeYears(World.Now) <= 75 && AsmToday(World) - A.MayorDay < World.Society.Assembly.MayorDays) { return; }
		const FNpcId By = RoleHolder(World, WhoDecides(CountryOf(World).Regime, EMatter::Mayor));
		const FNpcRecord* Best = nullptr;
		int32 Most = MIN_int32;
		for (const FNpcRecord& R : World.Population)
		{
			const FNpcId Id = R.Identity.Id;
			if (!AsmFit(World, R) || IsNoble(World, R) || R.GetAgeYears(World.Now) < 30 || R.GetAgeYears(World.Now) > 70) { continue; }
			// Celui qui nomme choisit qui lui plait. Sans personne pour nommer, la reputation de chacun aupres de ses voisins.
			int32 Liked = By.IsValid() ? 3 * GetOpinion(World, By, Id, World.Now) : 0;
			const FSimLocation* Home = FindLocation(World, R.State.Home);
			const int32 At = Home ? (int32)Home->Id.Value - 1 : INDEX_NONE;
			if (!By.IsValid() && World.NeighboursOfLocation.IsValidIndex(At))
			{
				for (const int32 N : World.NeighboursOfLocation[At]) { Liked += GetOpinion(World, HouseholdHead(World, World.Locations[N].Id), Id, World.Now); }
			}
			const int32 Note = Liked + PersonalityAt(World, R, EPersonalityAxis::Ambition) + PersonalityAt(World, R, EPersonalityAxis::Sociability) + AsmDraw(World, 1, Id.Value, (uint64)AsmToday(World), 60);
			if (Note > Most) { Most = Note; Best = &R; }
		}
		if (Best) { A.Mayor = Best->Identity.Id; A.MayorDay = AsmToday(World); }
	}

	/** Le sujet le plus pressant. Aucun : pas d'assemblee, on ne derange pas les gens pour rien. */
	ETopic AsmTopic(const FSimWorld& World)
	{
		const FAssemblyRules& X = World.Society.Assembly;
		const FSimAssembly& A = World.Assembly;
		const int32 Today = AsmToday(World);
		const int32 Anger = AsmAnger(World), Worry = AsmWorry(World);
		int32 Score[(int32)ETopic::Count] = {};
		Score[(int32)ETopic::Complaint] = RealmOn(World) && Anger <= X.AngerFrom && Today - A.ComplaintDay >= X.ComplaintRestDays && Today - A.OverthrowDay >= X.OverthrowRestDays ? 400 - 10 * Anger : 0;
		Score[(int32)ETopic::Aid] = Worry >= 150 ? 200 + Worry : 0;
		Score[(int32)ETopic::Watch] = Today >= A.WatchUntil ? FMath::Min(600, AsmThefts(World) * 60) : 0;
		Score[(int32)ETopic::Strangers] = Today >= FMath::Max(A.WelcomeUntil, A.ClosedUntil) ? 100 + AsmDraw(World, 2, (uint64)Today, 0, 100) : 0;
		Score[(int32)ETopic::Refuge] = DisasterOn(World) && World.Craters.Num() > 0 && !World.Refuge.Place.IsValid() && AsmToday(World) - World.Craters.Last().Minute / (24 * 60) < 2 * 365 ? 700 : 0;   // phase 12A
		if (A.LastTopic < (uint8)ETopic::Count) { Score[A.LastTopic] = Score[A.LastTopic] * 6 / 10; }
		int32 Best = 0;
		for (int32 k = 1; k < (int32)ETopic::Count; ++k) { if (Score[k] > Score[Best]) { Best = k; } }
		return (ETopic)Best;
	}

	/** Ce que SA maison y gagne, -100 a 100. */
	int32 AsmInterest(const FSimWorld& World, const FNpcRecord& R, ETopic Topic)
	{
		const FSimLocation* Home = FindLocation(World, R.State.Home);
		if (!Home) { return 0; }
		const int64 Purse = FMath::Max<int64>(1, AsmPurse(World, *Home));
		const int32 Rich = (int32)FMath::Clamp<int64>(Home->Money * 100 / Purse - 100, -100, 200);    // -100 : rien ; 0 : ordinaire
		switch (Topic)
		{
		case ETopic::Aid:       return FMath::Clamp(-Rich / 2 + (ValueAt(World, R, ESimValue::Faith) + ValueAt(World, R, ESimValue::Honour) - ValueAt(World, R, ESimValue::Money) - 40) / 2, -100, 100);
		case ETopic::Watch:     return FMath::Clamp(Rich / 3 + AsmThefts(World) * 5 - PersonalityAt(World, R, EPersonalityAxis::Courage) / 5 - 10, -100, 100);
		case ETopic::Complaint: return FMath::Clamp(-GetOpinion(World, R.Identity.Id, World.Domain.Head, World.Now), -100, 100);
		case ETopic::Strangers: return FMath::Clamp((PersonalityAt(World, R, EPersonalityAxis::Curiosity) + PersonalityAt(World, R, EPersonalityAxis::Sociability)) / 3 - WorryOf(World, Home->Id) / 8, -100, 100);
		case ETopic::Refuge:    return FMath::Clamp(30 + EmotionLevel(World, R, EEmotion::Fear) / 8 - PersonalityAt(World, R, EPersonalityAxis::Courage) / 3, -100, 100);
		default: return 0;
		}
	}

	/** Une part de ce qui depasse la bourse ordinaire de chaque foyer. Personne ne paie de sa necessite. */
	int64 AsmCollect(FSimWorld& World, int32 PerMille)
	{
		int64 Sum = 0;
		for (FSimLocation& L : World.Locations)
		{
			if (L.Kind != ELocationKind::House || L.Mouths == 0) { continue; }
			const int64 Part = FMath::Max<int64>(0, L.Money - AsmPurse(World, L)) * PerMille / AsmOne;
			L.Money -= Part; Sum += Part;
		}
		return Sum;
	}

	void AsmGive(FSimWorld& World, int64 Pot)
	{
		TArray<int32> Poor;
		for (int32 i = 0; i < World.Locations.Num(); ++i) { const FSimLocation& L = World.Locations[i]; if (L.Kind == ELocationKind::House && L.Mouths > 0 && L.Money < AsmPurse(World, L) / 2) { Poor.Add(i); } }
		Poor.StableSort([&World](int32 A, int32 B) { return World.Locations[A].Money < World.Locations[B].Money; });
		if (Poor.Num() == 0) { SimStock::Find(World, World.Eco.Hall)->Money += Pot; return; }
		const int64 Each = Pot / Poor.Num();
		for (const int32 i : Poor) { World.Locations[i].Money += Each; }
		World.Locations[Poor[0]].Money += Pot - Each * Poor.Num();     // les deniers qui restent : au plus pauvre
	}

	// ---------- Contre le seigneur ----------
	void AsmStrike(FSimWorld& World)
	{
		FSimAssembly& A = World.Assembly;
		const FAssemblyRules& X = World.Society.Assembly;
		TArray<uint32> Homes;
		TArray<int32> Thresholds;
		for (const FSimParcel& P : World.Parcels)
		{
			const FNpcRecord* H = AsmLive(World, HouseholdHead(World, P.Home));
			if (!H || IsNoble(World, *H) || Homes.Contains(P.Home.Value)) { continue; }
			// Combien doit-il en voir avant d'oser ? Le courage, la rancune et la loyaute.
			const int32 Opinion = GetOpinion(World, H->Identity.Id, World.Domain.Head, World.Now);
			Homes.Add(P.Home.Value);
			Thresholds.Add(FMath::Max(0, 14 - PersonalityAt(World, *H, EPersonalityAxis::Courage) / 8 + PersonalityAt(World, *H, EPersonalityAxis::Loyalty) / 10 + Opinion / 3));
		}
		const int32 Size = RiotSize(Thresholds);
		if (Homes.Num() == 0 || Size * AsmOne < Homes.Num() * X.StrikeLeastPerMille) { return; }
		TArray<int32> Order;
		for (int32 i = 0; i < Homes.Num(); ++i) { Order.Add(i); }
		Order.Sort([&](int32 L, int32 R) { return Thresholds[L] != Thresholds[R] ? Thresholds[L] < Thresholds[R] : Homes[L] < Homes[R]; });
		A.Strikers.Reset();
		for (int32 i = 0; i < Size; ++i) { A.Strikers.Add(Homes[Order[i]]); }
		A.Strikers.Sort();
		A.StrikeUntil = AsmToday(World) + X.StrikeDays;
		++World.AssemblyStats.Strikes;
	}

	bool AsmRevolt(FSimWorld& World)
	{
		TArray<int32> Thresholds;
		TArray<FNpcId> Who;
		for (const FNpcRecord& R : World.Population)
		{
			const int32 Opinion = AsmFit(World, R) && !IsNoble(World, R) && R.GetAgeYears(World.Now) <= 60 ? GetOpinion(World, R.Identity.Id, World.Domain.Head, World.Now) : 0;
			if (Opinion > -30) { continue; }
			Who.Add(R.Identity.Id);
			Thresholds.Add(FMath::Max(0, 22 - PersonalityAt(World, R, EPersonalityAxis::Courage) / 8 - PersonalityAt(World, R, EPersonalityAxis::Aggressiveness) / 12 + Opinion / 5));
		}
		const int32 Size = RiotSize(Thresholds);
		if (Size < World.Society.Assembly.RevoltLeast) { return false; }
		++World.AssemblyStats.Revolts;
		RealmReport(World, EMail::Riot, Size);
		return OverthrowLord(World, EOverthrow::Revolt);
	}

	/** Le souverain n'a que la lettre. Il ne sait pas ce qui s'est vraiment passe. */
	void AsmAnswer(FSimWorld& World)
	{
		FSimAssembly& A = World.Assembly;
		A.AnswerDay = 0;
		if (!RealmOn(World)) { return; }
		const int32 Note = A.ComplaintWeight + AsmDraw(World, 3, (uint64)A.ComplaintDay, 0, 400) - 200;
		const EVerdictOnLord V = Note >= 750 ? EVerdictOnLord::Replaces : Note >= 500 ? EVerdictOnLord::Punishes : Note >= 250 ? EVerdictOnLord::Supports : EVerdictOnLord::SendsSoldiers;
		++World.AssemblyStats.Answers[(int32)V];
		if (V == EVerdictOnLord::Replaces) { OverthrowLord(World, EOverthrow::Complaint); }
		else if (V == EVerdictOnLord::Punishes)                       // une amende au domaine, rendue aux plus pauvres du village
		{
			FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
			const int64 Fine = Hall ? FMath::Max<int64>(0, Hall->Money / 10) : 0;
			if (Fine > 0) { Hall->Money -= Fine; AsmGive(World, Fine); }
			World.Domain.Choice = (uint8)EAlmsChoice::Give;
		}
		else if (V == EVerdictOnLord::SendsSoldiers) { A.StrikeUntil = 0; A.Strikers.Reset(); }   // personne ne tient tete a une troupe
	}
}

// =====================================================================
//  Le vote
// =====================================================================
int32 VoterStance(const FAssemblyRules& Rules, const FVoterView& V, TConstArrayView<FSpeakerView> Speakers)
{
	int32 Words = 0;
	for (int32 i = 0; i < Speakers.Num() && i < V.SpeakerOpinion.Num(); ++i) { Words += V.SpeakerOpinion[i] * Speakers[i].Talent * (Speakers[i].Side >= 0 ? 1 : -1); }
	// La main se voit : voter contre le seigneur coute d'autant plus qu'on est craintif. Un brave n'a pas peur.
	const int32 Fear = V.bAgainstLord ? -Rules.FearOfLord * FMath::Clamp(100 - V.Courage, 0, 200) / 200 : 0;
	return V.Interest * Rules.InterestWeight + Words / 100 + V.School + Fear;
}

FVoteResult HoldVote(const FAssemblyRules& Rules, TConstArrayView<FVoterView> Voters, TConstArrayView<FSpeakerView> Speakers)
{
	FVoteResult R;
	R.Hands.Reserve(Voters.Num());
	for (const FVoterView& V : Voters)
	{
		const bool bBefore = VoterStance(Rules, V, {}) > 0;
		const bool bAfter = VoterStance(Rules, V, Speakers) > 0;
		R.Changed += bBefore != bAfter ? 1 : 0;
		(bAfter ? R.Yes : R.No) += 1;
		R.Hands.Add(bAfter);
	}
	return R;
}

// =====================================================================
//  La reunion
// =====================================================================
void AddAssemblyOptions(const FSimWorld& World, const FNpcRecord& R, FActivityOptions& Options)
{
	const FAssemblyRules& X = World.Society.Assembly;
	const int32 Minute = (int32)((World.Now % SimTime::Day) / 60);
	if (World.Assembly.Day != AsmToday(World) || World.Assembly.Topic == 0 || Minute < X.StartMinute || Minute > X.EndMinute - 20 || !SocietyOn(World) || !AsmFit(World, R)) { return; }
	const int32 Stake = FMath::Abs(AsmInterest(World, R, (ETopic)World.Assembly.Topic));
	const int32 Will = FMath::Clamp(520 + 3 * Stake + PersonalityAt(World, R, EPersonalityAxis::Sociability) + (R.Identity.Id == World.Assembly.Mayor ? 400 : 0), 0, 950);
	const int32 C[] = { Will, SimUtility::InvQuadratic(R.Needs[(int32)ENeed::Fatigue].ValueAt(World.Now)) };
	FActivityOption& O = Options.AddDefaulted_GetRef();
	O.Option = EActivityOption::Assembly;
	O.Choice.Type = ENpcActivity::Assembly;
	O.Choice.Location = World.Eco.Hall;
	O.Choice.DurationMinutes = FMath::Max(20, X.EndMinute - Minute);
	O.Score = SimUtility::Combine(C, UE_ARRAY_COUNT(C));
	O.AddTerm(EScoreTerm::Urgency, C[0]);
	O.AddTerm(EScoreTerm::Fatigue, C[1]);
}

namespace
{
	/** Une voix par foyer : l'adulte present le plus age. Trie par maison, donc toujours le meme ordre. */
	void AsmVoters(const FSimWorld& World, TArray<int32>& Voters)
	{
		TMap<uint32, int32> Eldest;                                // recherche seulement
		for (int32 i = 0; i < World.Population.Num(); ++i)
		{
			const FNpcRecord& R = World.Population[i];
			if (R.State.Activity.Type != ENpcActivity::Assembly || R.State.Activity.Arrive > World.Now || !AsmFit(World, R) || IsNoble(World, R)) { continue; }
			int32* Had = Eldest.Find(R.State.Home.Value);
			if (!Had) { Eldest.Add(R.State.Home.Value, Voters.Add(i)); }
			else if (R.Identity.BirthTime < World.Population[Voters[*Had]].Identity.BirthTime) { Voters[*Had] = i; }
		}
		Voters.Sort([&World](int32 L, int32 R) { return World.Population[L].State.Home.Value < World.Population[R].State.Home.Value; });
	}
	/** Trois a cinq orateurs : l'audace et ce qu'ils ont a y gagner. */
	void AsmTalkers(const FSimWorld& World, ETopic Topic, const TArray<int32>& Voters, TArray<int32>& Out)
	{
		const FAssemblyRules& X = World.Society.Assembly;
		TArray<TPair<int32, int32>> Bold;
		for (const int32 i : Voters)
		{
			const FNpcRecord& R = World.Population[i];
			const int32 Note = PersonalityAt(World, R, EPersonalityAxis::Courage) + PersonalityAt(World, R, EPersonalityAxis::Ambition) / 2 + FMath::Abs(AsmInterest(World, R, Topic)) + (R.Identity.Id == World.Assembly.Mayor ? 60 : 0);
			if (Note > 40) { Bold.Add({ Note, i }); }
		}
		Bold.Sort([](const TPair<int32, int32>& L, const TPair<int32, int32>& R) { return L.Key != R.Key ? L.Key > R.Key : L.Value < R.Value; });
		const int32 Talkers = FMath::Min(Bold.Num(), FMath::Clamp(Voters.Num() / 15, X.SpeakersMin, X.SpeakersMax));
		for (int32 k = 0; k < Talkers; ++k) { Out.Add(Bold[k].Value); }
	}
}

void AssemblySpeakers(const FSimWorld& World, TArray<FNpcId>& Out, TArray<int32>* Sides)
{
	const ETopic Topic = (ETopic)World.Assembly.Topic;
	if (!SocietyOn(World) || World.Assembly.Day != AsmToday(World) || Topic == ETopic::None) { return; }
	TArray<int32> Voters, Talkers;
	AsmVoters(World, Voters);
	AsmTalkers(World, Topic, Voters, Talkers);
	for (const int32 i : Talkers)
	{
		Out.Add(World.Population[i].Identity.Id);
		if (Sides) { Sides->Add(AsmInterest(World, World.Population[i], Topic) >= 0 ? 1 : -1); }
	}
}

void ExecuteAssembly(FSimWorld& World)
{
	FSimAssembly& A = World.Assembly;
	const FAssemblyRules& X = World.Society.Assembly;
	const ETopic Topic = (ETopic)A.Topic;
	const int32 Today = AsmToday(World);
	if (!SocietyOn(World) || A.Day != Today || Topic == ETopic::None) { return; }
	A.Day = 0; A.Topic = 0; A.LastDay = Today; A.LastTopic = (uint8)Topic;
	// 1) Une voix par foyer.
	TArray<int32> Voters;
	AsmVoters(World, Voters);
	if (Voters.Num() < 5) { return; }                              // trop peu : on se reverra a la saison prochaine
	// 2) Trois a cinq orateurs : l'audace et ce qu'ils ont a y gagner.
	TArray<int32> Bold;
	AsmTalkers(World, Topic, Voters, Bold);
	const int32 Talkers = Bold.Num();
	TArray<FSpeakerView> Speakers;
	for (int32 k = 0; k < Talkers; ++k)
	{
		const FNpcRecord& R = World.Population[Bold[k]];
		FSpeakerView& S = Speakers.AddDefaulted_GetRef();
		S.Talent = FMath::Clamp(50 + PersonalityAt(World, R, EPersonalityAxis::Sociability) / 2, 5, 100);
		S.Side = AsmInterest(World, R, Topic) >= 0 ? 1 : -1;
	}
	// 3) Chacun ecoute, revise une fois, puis leve la main.
	TArray<FVoterView> Views;
	for (const int32 i : Voters)
	{
		const FNpcRecord& R = World.Population[i];
		FVoterView& V = Views.AddDefaulted_GetRef();
		V.Interest = AsmInterest(World, R, Topic);
		V.Courage = PersonalityAt(World, R, EPersonalityAxis::Courage);
		V.bAgainstLord = Topic == ETopic::Complaint;
		V.School = Topic == ETopic::Aid ? (ValueAt(World, R, ESimValue::Faith) - 50) / 2 : 0;
		for (int32 k = 0; k < Talkers; ++k) { const FNpcId S = World.Population[Bold[k]].Identity.Id; V.SpeakerOpinion.Add(S == R.Identity.Id ? 0 : GetOpinion(World, R.Identity.Id, S, World.Now)); }
	}
	const FVoteResult Vote = HoldVote(X, Views, Speakers);
	A.Yes = (uint16)Vote.Yes; A.No = (uint16)Vote.No; A.bPassed = Vote.Passed() ? 1 : 0;
	FAssemblyStats& S = World.AssemblyStats;
	++S.Held; S.Passed += A.bPassed; S.Present += Voters.Num(); S.Changed += Vote.Changed; ++S.Topics[(int32)Topic];
	S.ShownDay = Today;
	S.Hands.Reset();
	for (int32 v = 0; v < Voters.Num(); ++v) { if (Vote.Hands[v]) { S.Hands.Add(World.Population[Voters[v]].Identity.Id.Value); } }
	S.Hands.Sort();
	// 4) La main se voit. Le prevot regarde pour le seigneur.
	if (Topic == ETopic::Complaint)
	{
		const FNpcId Eyes = FindOffice(World, EOffice::Provost);
		for (int32 v = 0; v < Voters.Num(); ++v)
		{
			if (!Vote.Hands[v]) { continue; }
			const FNpcId Id = World.Population[Voters[v]].Identity.Id;
			++S.AgainstLord;
			for (const FNpcId W : { World.Domain.Head, Eyes }) { if (W.IsValid() && W != Id && AsmLive(World, W)) { WitnessFact(World, W, EFactType::VotedAgainst, Id, World.Domain.Head.Value); } }
		}
	}
	const FNpcId First = Talkers > 0 ? World.Population[Bold[0]].Identity.Id : FNpcId();
	S.Vote = FString::Printf(TEXT("jour %d, sujet : %s. %d foyers, %d orateurs (le premier : %u, %s). Pour %d, contre %d, %d ont change d'avis en ecoutant."), Today, TopicName(Topic), Voters.Num(), Talkers, First.Value,
		Speakers.Num() > 0 && Speakers[0].Side > 0 ? TEXT("pour") : TEXT("contre"), Vote.Yes, Vote.No, Vote.Changed);
	// 5) Une decision a un effet, tout de suite. Fermer la porte est aussi une decision.
	if (Topic == ETopic::Strangers) { (Vote.Passed() ? A.WelcomeUntil : A.ClosedUntil) = Today + X.DecisionDays; return; }
	if (!Vote.Passed()) { return; }
	switch (Topic)
	{
	case ETopic::Aid:   { const int64 Pot = AsmCollect(World, X.AidPerMille); S.Aid += Pot; AsmGive(World, Pot); break; }
	case ETopic::Watch: A.WatchMoney += AsmCollect(World, X.WatchPerMille); A.WatchUntil = Today + X.DecisionDays; break;
	case ETopic::Refuge: World.Refuge.Place = PickRefuge(World); World.Refuge.Day = Today; World.Refuge.bWatch = 1; break;
	case ETopic::Complaint:
		A.ComplaintDay = Today;
		A.ComplaintWeight = FMath::Clamp(-8 * AsmAnger(World) + 400 * Vote.Yes / FMath::Max(1, Vote.Yes + Vote.No) + (World.Domain.ToldChoice == (uint8)EAlmsChoice::Refuse ? 150 : 0), 0, 1000);
		A.AnswerDay = Today + 2 * FMath::Max(1, MessengerDays(World, World.Realm.States[World.Realm.Mine].Capital));
		RealmReport(World, EMail::Complaint, A.ComplaintWeight);
		++S.Complaints;
		break;
	default: break;
	}
}

// =====================================================================
//  Chaque nuit
// =====================================================================
void AssemblyVillageDay(FSimWorld& World, const FSimDate& Date)
{
	if (!SocietyOn(World)) { return; }
	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_Assembly);
	FSimAssembly& A = World.Assembly;
	const FAssemblyRules& X = World.Society.Assembly;
	const int32 Today = AsmToday(World);
	AsmMayor(World);
	if (A.AnswerDay != 0 && Today >= A.AnswerDay) { AsmAnswer(World); }
	// Le guet paye : une journee de soldat par veilleur, chaque semaine. Caisse vide, plus de guet.
	if (Today < A.WatchUntil && Today % 7 == 5)
	{
		const int64 Wage = (int64)World.Economy.TownWagePerDay * PriceLevel(World) / AsmOne;
		for (int32 k = 0; k < X.WatchExtra; ++k)
		{
			const FNpcRecord* W = AsmLive(World, NightWatch(World, 2 + k));
			FSimLocation* Home = W ? SimStock::Find(World, W->State.Home) : nullptr;
			const int64 Pay = Home ? FMath::Min(A.WatchMoney, Wage) : 0;
			A.WatchMoney -= Pay;
			if (Home) { Home->Money += Pay; }
			World.AssemblyStats.WatchPaid += Pay;
		}
		if (A.WatchMoney <= 0) { A.WatchUntil = Today; }
	}
	if (Today >= A.WatchUntil && A.WatchMoney > 0) { SimStock::Find(World, World.Eco.Hall)->Money += A.WatchMoney; A.WatchMoney = 0; }
	if (Today >= A.StrikeUntil && A.Strikers.Num() > 0)
	{
		// La greve a tenu jusqu'au bout. Un seigneur sans grain et sans amis peut ceder ; c'est rare.
		TSet<uint32> Homes;
		for (const FSimParcel& P : World.Parcels) { if (P.Home.IsValid()) { Homes.Add(P.Home.Value); } }
		const bool bMost = A.Strikers.Num() * 2 >= Homes.Num();
		A.Strikers.Reset();
		if (bMost && Today - A.OverthrowDay >= X.OverthrowRestDays && AsmDraw(World, 5, (uint64)Today, 0) < 300) { OverthrowLord(World, EOverthrow::Strike); }
	}

	// Une par saison, et en crise.
	const bool bSeason = Date.Month % 3 == 1 && Date.DayOfMonth == 15;
	const bool bCrisis = !bSeason && Today % 7 == 4 && Today - A.LastDay >= X.CrisisRestDays && Today - A.LastCrisis >= 3 * X.CrisisRestDays && AsmWorry(World) >= 450;
	if (A.Day < Today && (bSeason || bCrisis))
	{
		const ETopic Topic = AsmTopic(World);
		if (Topic != ETopic::None)
		{
			A.Day = Today; A.Topic = (uint8)Topic; A.bCrisis = bCrisis ? 1 : 0;
			if (bCrisis) { A.LastCrisis = Today; }
			ScheduleEvent(World, (FSimTime)Today * SimTime::Day + (FSimTime)(X.EndMinute - 10) * 60, ESimEventType::Assembly, FNpcId());
		}
	}

	// Une fois par mois : la colere contre le seigneur. La plupart du temps, il n'y en a pas assez.
	if (Date.DayOfMonth != 20 || !World.Domain.Head.IsValid() || Today - A.OverthrowDay < X.OverthrowRestDays) { return; }
	const int32 Anger = AsmAnger(World);
	if (Anger > X.AngerFrom) { return; }
	if (Date.Month == 5 && A.Strikers.Num() == 0) { AsmStrike(World); }         // juste avant la moisson
	if (A.Strikers.Num() > 0 && Anger <= X.AngerFrom - 10 && AsmRevolt(World)) { return; }
	// Un seul homme ou une seule femme, a bout. Le projet suit les regles de la phase 9.
	const FNpcRecord* Worst = nullptr;
	int32 Hate = -60;
	for (const FNpcRecord& R : World.Population)
	{
		if (!AsmFit(World, R) || IsNoble(World, R) || PersonalityAt(World, R, EPersonalityAxis::Aggressiveness) < 40) { continue; }
		const int32 O = GetOpinion(World, R.Identity.Id, World.Domain.Head, World.Now);
		if (O < Hate) { Hate = O; Worst = &R; }
	}
	if (Worst && AsmDraw(World, 4, Worst->Identity.Id.Value, (uint64)Today, 11999) < X.PlotPerMille) { StartPlot(World, Worst->Identity.Id, World.Domain.Head, (uint8)EGrievanceCause::Threat); }
}

bool IsOnStrike(const FSimWorld& World, FLocationId Home) { return AsmToday(World) < World.Assembly.StrikeUntil && Algo::BinarySearch(World.Assembly.Strikers, Home.Value) != INDEX_NONE; }
int32 WatchersTonight(const FSimWorld& World) { return 2 + (SocietyOn(World) && AsmToday(World) < World.Assembly.WatchUntil ? World.Society.Assembly.WatchExtra : 0); }

int32 StrangersPerMille(const FSimWorld& World)
{
	if (!SocietyOn(World)) { return AsmOne; }
	const int32 Today = AsmToday(World);
	return Today < World.Assembly.ClosedUntil ? World.Society.Assembly.ClosedPerMille : Today < World.Assembly.WelcomeUntil ? World.Society.Assembly.WelcomePerMille : AsmOne;
}

bool OverthrowLord(FSimWorld& World, EOverthrow How)
{
	const FNpcId Old = World.Domain.Head;
	const FNpcId Named = RoleHolder(World, WhoDecides(CountryOf(World).Regime, EMatter::LandAndTax));
	if (!ReplaceLord(World, Named != Old ? Named : FNpcId())) { return false; }
	FSimAssembly& A = World.Assembly;
	A.OverthrowDay = AsmToday(World);
	++A.Overthrows[(int32)How];
	A.Strikers.Reset(); A.StrikeUntil = 0; A.AnswerDay = 0;
	static const TCHAR* Ways[] = { TEXT("?"), TEXT("la plainte du village au souverain"), TEXT("la greve"), TEXT("la revolte"), TEXT("un assassinat") };
	World.AssemblyStats.Fall = FString::Printf(TEXT("jour %d : le seigneur %u tombe par %s. Lui succede %u."), A.OverthrowDay, Old.Value, Ways[FMath::Min((int32)How, 4)], World.Domain.Head.Value);
	return true;
}

const TCHAR* TopicName(ETopic Topic)
{
	static const TCHAR* Names[(int32)ETopic::Count] = { TEXT("aucun"), TEXT("aider les plus pauvres"), TEXT("payer un guet"), TEXT("se plaindre du seigneur"), TEXT("accueillir des etrangers"), TEXT("choisir un refuge et des guetteurs") };
	return Names[(int32)Topic < (int32)ETopic::Count ? (int32)Topic : 0];
}

void SerializeAssembly(FArchive& Ar, FSimAssembly& A)
{
	Ar << A.Mayor << A.MayorDay << A.Day << A.LastDay << A.LastCrisis << A.Topic << A.LastTopic << A.bPassed << A.bCrisis << A.Yes << A.No;
	Ar << A.WatchUntil << A.WelcomeUntil << A.ClosedUntil << A.WatchMoney << A.ComplaintDay << A.AnswerDay << A.ComplaintWeight << A.StrikeUntil << A.Strikers << A.OverthrowDay;
	for (int32 k = 0; k < (int32)EOverthrow::Count; ++k) { Ar << A.Overthrows[k]; }
}

bool ValidateAssembly(const FSimWorld& World, FString& OutError)
{
	const FSimAssembly& A = World.Assembly;
	if (A.Topic >= (uint8)ETopic::Count || A.LastTopic >= (uint8)ETopic::Count) { OutError = TEXT("Assemblee : sujet inconnu"); return false; }
	if (A.WatchMoney < 0) { OutError = TEXT("Assemblee : caisse du guet negative"); return false; }
	for (int32 i = 1; i < A.Strikers.Num(); ++i) { if (A.Strikers[i - 1] >= A.Strikers[i]) { OutError = TEXT("Assemblee : grevistes non tries"); return false; } }
	return true;
}

FString DescribeAssembly(const FSimWorld& World)
{
	const FSimAssembly& A = World.Assembly;
	const FAssemblyStats& S = World.AssemblyStats;
	FString Text = FString::Printf(TEXT("Maire %u. %d assemblees (%d oui), %d foyers presents en moyenne, %d avis changes. Sujets :"), A.Mayor.Value, S.Held, S.Passed, S.Held > 0 ? S.Present / S.Held : 0, S.Changed);
	for (int32 k = 1; k < (int32)ETopic::Count; ++k) { Text += FString::Printf(TEXT(" %s %d ;"), TopicName((ETopic)k), S.Topics[k]); }
	Text += FString::Printf(TEXT(" aide %lld, guet paye %lld. Contre le seigneur : colere %d, %d plaintes, %d greves, %d revoltes ; tombes : plainte %d, greve %d, revolte %d, assassinat %d.\n  Dernier vote : %s\n  %s"), (long long)S.Aid, (long long)S.WatchPaid,
		AsmAnger(World), S.Complaints, S.Strikes, S.Revolts, A.Overthrows[1], A.Overthrows[2], A.Overthrows[3], A.Overthrows[4], *S.Vote, *S.Fall);
	return Text;
}
