#include "Misc/AutomationTest.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/MemoryReader.h"
#include "Catalog/SimCatalog.h"
#include "Sim/SimWorld.h"
#include "Sim/SimTalk.h"
#include "Sim/SimBond.h"
#include "Sim/SimCouple.h"
#include "Sim/SimMind.h"
#include "Sim/SimPlayers.h"

#if WITH_DEV_AUTOMATION_TESTS

// =====================================================================
//  Tests de la phase 8C : ce que l'on sait, ce que l'on dit.
// =====================================================================
namespace
{
	// Noms prefixes "TlkTest" : uniques dans le build unity.
	void TlkTestMakeWorld(FSimWorld& World, uint64 Seed, uint32 Households)
	{
		FPopulationGenParams P;
		P.WorldSeed = Seed;
		P.TownId = 12;
		P.Culture.Value = 1;
		P.Now = 1000 * SimTime::Year + 40 * SimTime::Day;
		FSimWorldConfig Config;
		Config.Catalog = LoadDefaultSimCatalog();
		Config.DailyLife.bUseUtility = true;
		Config.Health.bPlagueArrives = false;
		Config.Talk.bRecordTalks = true;
		Config.Talk.RecordMax = 5000000;
		CreateSimWorld(World, P, FSimRules(), Households, Config);
		EnableDailyLife(World);
	}

	bool TlkTestAdult(const FSimWorld& World, const FNpcRecord& R) { return IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= 18; }

	// Les N premiers adultes de maisons differentes, sans parente.
	TArray<FNpcId> TlkTestStrangers(const FSimWorld& World, int32 N)
	{
		TArray<FNpcId> Out;
		TArray<uint32> Homes;
		for (const FNpcRecord& R : World.Population)
		{
			if (Out.Num() >= N || !TlkTestAdult(World, R) || Homes.Contains(R.State.Home.Value)) { continue; }
			bool bFar = true;
			for (const FNpcId& O : Out) { bFar &= !AreNearKin(World, R, *World.FindNpc(O)); }
			if (!bFar) { continue; }
			Homes.Add(R.State.Home.Value);
			Out.Add(R.Identity.Id);
		}
		return Out;
	}

	void TlkTestLike(FSimWorld& World, FNpcId A, FNpcId B, int32 Value)
	{
		const int32 Delta = Value - GetOpinion(World, A, B, World.Now);
		MergeOpinion(World, A, B, EOpinionReason::FamilyAlliance, Delta, Delta, 200 * SimTime::Year);
	}

	bool TlkTestSound(FAutomationTestBase& Test, const FSimWorld& World, const TCHAR* When)
	{
		FString Error;
		const bool bOk = CheckSimInvariants(World, Error);
		if (!bOk) { Test.AddError(FString::Printf(TEXT("%s : %s"), When, *Error)); }
		return bOk;
	}

	FSimFact TlkTestFact(const FSimWorld& World, FNpcId Holder, EFactType Type, FNpcId Subject, uint32 Object)
	{
		const FSimFact* F = FindFact(World, Holder, Type, Subject, Object);
		return F ? *F : FSimFact();
	}
}

// ---------------- BLOQUANT : le trajet d'une rumeur ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimTalkRumourTest, "VoxelSim.Talk.RumourPath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimTalkRumourTest::RunTest(const FString& Parameters)
{
	int32 Relayed = 0, Changed = 0;
	for (uint64 Seed = 1; Seed <= 5; ++Seed)
	{
		FSimWorld World;
		TlkTestMakeWorld(World, Seed, 60);
		AdvanceSimTo(World, World.Now + 60 * SimTime::Day);
		// Un seul temoin voit un trou, creuse par un habitant.
		const TArray<FNpcId> S = TlkTestStrangers(World, 2);
		if (!TestEqual(TEXT("deux inconnus"), S.Num(), 2)) { return false; }
		const FNpcId Witness = S[0], Digger = S[1];
		const uint32 Cell = PackFactCell(FIntPoint(100, -340));
		World.TalkLog.Reset();
		const int32 Start = (int32)(World.Now / 60);
		WitnessFact(World, Witness, EFactType::DugHole, Digger, Cell);
		int32 Adults = 0, HalfDay = -1;
		for (const FNpcRecord& R : World.Population) { Adults += TlkTestAdult(World, R) ? 1 : 0; }
		for (int32 Day = 1; Day <= 60; ++Day)
		{
			AdvanceSimTo(World, World.Now + SimTime::Day);
			int32 Know = 0;
			for (const FNpcRecord& R : World.Population)
			{
				bool bKnows = false;
				for (const FSimFact& F : FactsOf(World, R.Identity.Id)) { bKnows |= F.Type == EFactType::DugHole; }
				Know += bKnows && TlkTestAdult(World, R) ? 1 : 0;
			}
			if (HalfDay < 0 && Know * 2 >= Adults) { HalfDay = Day; }
		}

		// Tout se verifie sur le journal : qui savait quoi, et depuis quand.
		TMap<uint32, int32> Since;                                   // porteur -> minute ou il l'a su
		int32 Roots = 0, Holders = 0;
		for (const FSimTalkRecord& L : World.TalkLog)
		{
			if (L.SaidType != L.Type) { AddError(TEXT("l'acte a change")); return false; }
			if (L.Type != EFactType::DugHole) { continue; }
			if (L.Outcome == ETalkOutcome::Witnessed) { ++Roots; Since.Add(L.To.Value, L.Minute); continue; }
			++Relayed;
			const int32* From = Since.Find(L.From.Value);
			if (!From || *From > L.Minute) { AddError(FString::Printf(TEXT("%u en parle sans l'avoir su"), L.From.Value)); return false; }
			const int32 Diff = (L.SaidSubject != L.HeardSubject ? 1 : 0) + (L.SaidObject != L.HeardObject ? 1 : 0) + (L.SaidDay != L.HeardDay ? 1 : 0);
			if (Diff != (L.Distortion == EDistortion::None ? 0 : 1)) { AddError(FString::Printf(TEXT("%d details changes, deformation %d"), Diff, (int32)L.Distortion)); return false; }
			Changed += Diff;
			if (L.Outcome == ETalkOutcome::Learned || L.Outcome == ETalkOutcome::Doubted)
			{
				if (L.HeardCertainty > L.SaidCertainty) { AddError(TEXT("la certitude monte par un simple relais")); return false; }
				if (!Since.Contains(L.To.Value)) { Since.Add(L.To.Value, L.Minute); }
			}
		}
		TestEqual(TEXT("un seul temoin"), Roots, 1);
		// Chaque porteur remonte au temoin, sans boucle.
		for (const FNpcRecord& R : World.Population)
		{
			for (const FSimFact& F : FactsOf(World, R.Identity.Id))
			{
				if (F.Type != EFactType::DugHole) { continue; }
				++Holders;
				FNpcId At = R.Identity.Id;
				int32 Time = MAX_int32, Hops = 0;
				while (At != Witness && Hops <= World.Population.Num())
				{
					// La premiere fois qu'il l'a su : de quelqu'un qui le savait avant lui.
					const FSimTalkRecord* First = World.TalkLog.FindByPredicate([At](const FSimTalkRecord& L)
						{ return L.To == At && L.Type == EFactType::DugHole && (L.Outcome == ETalkOutcome::Learned || L.Outcome == ETalkOutcome::Doubted); });
					if (!First || First->Minute > Time || First->Minute < Start) { AddError(FString::Printf(TEXT("%u : chaine rompue"), At.Value)); return false; }
					Time = First->Minute;
					At = First->From;
					++Hops;
				}
				if (At != Witness) { AddError(TEXT("une boucle")); return false; }
			}
		}
		AddInfo(FString::Printf(TEXT("Graine %llu : %d adultes, %d faits portes apres 60 jours, la moitie du village au jour %d"), Seed, Adults, Holders, HalfDay));
		TestTrue(TEXT("la nouvelle circule"), Holders > 5);
		if (!TlkTestSound(*this, World, TEXT("apres la rumeur"))) { return false; }
	}
	AddInfo(FString::Printf(TEXT("%d relais, %d details changes (%d pour mille)"), Relayed, Changed, Changed * 1000 / FMath::Max(1, Relayed)));
	TestTrue(TEXT("des details changent, pas trop"), Changed > 0 && Changed * 1000 / FMath::Max(1, Relayed) < 200);
	return true;
}

// ---------------- BLOQUANT : le secret tient ----------------
namespace
{
	struct FTlkTestSecret { FNpcId Cheater, Spouse, Lover, Friend; };

	bool TlkTestSecretWorld(FSimWorld& World, uint64 Seed, bool bFriendKnows, bool bLoyal, FTlkTestSecret& Out)
	{
		TlkTestMakeWorld(World, Seed, 30);
		World.Talk.AffairSeenPerMille = 0;                           // personne d'autre ne les verra
		World.Talk.bAffairs = false;                                 // et aucune autre liaison ne commence
		World.bRecordActionLog = true;
		AdvanceSimTo(World, World.Now + 60 * SimTime::Day);
		for (const FNpcRecord& R : World.Population)
		{
			const FNpcRecord* S = R.State.Spouse.IsValid() ? World.FindNpc(R.State.Spouse) : nullptr;
			if (!S || !TlkTestAdult(World, R) || !TlkTestAdult(World, *S) || FindCourtship(World, R.Identity.Id)) { continue; }
			Out.Cheater = R.Identity.Id;
			Out.Spouse = S->Identity.Id;
			break;
		}
		const FNpcRecord* C = World.FindNpc(Out.Cheater);
		const FNpcRecord* S = World.FindNpc(Out.Spouse);
		if (!C || !S) { return false; }
		const TArray<int32>& Near = World.NeighboursOfLocation[(int32)C->State.Home.Value - 1];
		for (const FNpcRecord& R : World.Population)
		{
			if (!TlkTestAdult(World, R) || R.State.Home == C->State.Home || AreNearKin(World, R, *C) || AreNearKin(World, R, *S) || FindCourtship(World, R.Identity.Id)) { continue; }
			// L'ami : un voisin direct du couple. Il les croise souvent. L'amant : quelqu'un d'une autre maison.
			if (!Out.Friend.IsValid() && Near.Contains((int32)R.State.Home.Value - 1)) { Out.Friend = R.Identity.Id; continue; }
			if (!Out.Lover.IsValid() && R.Identity.Sex != C->Identity.Sex && !Near.Contains((int32)R.State.Home.Value - 1)) { Out.Lover = R.Identity.Id; }
		}
		if (!Out.Lover.IsValid() || !Out.Friend.IsValid()) { return false; }
		TlkTestLike(World, Out.Cheater, Out.Lover, 80);
		TlkTestLike(World, Out.Lover, Out.Cheater, 80);
		TlkTestLike(World, Out.Friend, Out.Cheater, bLoyal ? 90 : -20);
		TlkTestLike(World, Out.Friend, Out.Spouse, bLoyal ? 20 : 95);
		TlkTestLike(World, Out.Spouse, Out.Friend, 60);
		FSimCourtship Affair;
		Affair.A = Out.Cheater;
		Affair.B = Out.Lover;
		Affair.StartDay = (int32)(World.Now / SimTime::Day);
		Affair.Kind = (uint8)ECourtshipKind::Affair;
		int32 At = 0;
		while (At < World.Courtships.Num() && World.Courtships[At].A.Value < Affair.A.Value) { ++At; }
		World.Courtships.Insert(Affair, At);
		World.TalkLog.Reset();
		World.ActionLog.Reset();
		if (bFriendKnows) { WitnessFact(World, Out.Friend, EFactType::Affair, Out.Cheater, Out.Lover.Value); World.TalkLog.Reset(); }
		return true;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimTalkSecretTest, "VoxelSim.Talk.SecretHolds",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimTalkSecretTest::RunTest(const FString& Parameters)
{
	int32 Tried = 0, ToldByFriend = 0, Tellers = 0;
	for (uint64 Seed = 1; Seed <= 6; ++Seed)
	{
		FTlkTestSecret S, S2, S3;
		FSimWorld Loyal, Blank, Teller;
		if (!TlkTestSecretWorld(Loyal, Seed, true, true, S) || !TlkTestSecretWorld(Blank, Seed, false, true, S2)) { continue; }
		++Tried;
		const FSimTime From = Loyal.Now;
		TestTrue(TEXT("les deux mondes ont les memes acteurs"), S.Friend == S2.Friend && S.Spouse == S2.Spouse);
		AdvanceSimTo(Loyal, From + SimTime::Year);
		AdvanceSimTo(Blank, From + SimTime::Year);
		TestTrue(TEXT("un ami loyal : le conjoint ne sait rien apres un an"), FindFact(Loyal, S.Spouse, EFactType::Affair, S.Cheater) == nullptr);
		for (const FSimTalkRecord& L : Loyal.TalkLog) { if (L.To == S.Spouse && L.Type == EFactType::Affair) { AddError(FString::Printf(TEXT("graine %llu : %u en a parle au conjoint"), Seed, L.From.Value)); } }

		// Avant le premier geste de l'ami, ou la premiere conversation, qui differe, tout le village fait les memes choix.
		int32 Split = 0;
		const int32 N = FMath::Min(Loyal.ActionLog.Num(), Blank.ActionLog.Num());
		while (Split < N && Loyal.ActionLog[Split].Npc == Blank.ActionLog[Split].Npc && Loyal.ActionLog[Split].Activity == Blank.ActionLog[Split].Activity
			&& Loyal.ActionLog[Split].Time == Blank.ActionLog[Split].Time) { ++Split; }
		FSimTime TalkSplit = MAX_int64;
		for (int32 i = 0; i < FMath::Min(Loyal.TalkLog.Num(), Blank.TalkLog.Num()); ++i)
		{
			const FSimTalkRecord& A = Loyal.TalkLog[i];
			const FSimTalkRecord& B = Blank.TalkLog[i];
			if (A.From != B.From || A.To != B.To || A.Type != B.Type || A.Minute != B.Minute || A.HeardCertainty != B.HeardCertainty) { TalkSplit = (FSimTime)FMath::Min(A.Minute, B.Minute) * 60; break; }
		}
		if (Split < N)
		{
			const FSimActionLogEntry& E = Loyal.ActionLog[Split];
			const FSimActionLogEntry& G = Blank.ActionLog[Split];
			const FSimTime When = FMath::Min(E.Time, G.Time);
			AddInfo(FString::Printf(TEXT("Graine %llu : premier choix different par %u ou %u (ami %u, conjoint %u), %.1f jours apres ; premiere conversation differente : %.1f"), Seed, E.Npc.Value, G.Npc.Value,
				S.Friend.Value, S.Spouse.Value, (double)(When - From) / SimTime::Day, TalkSplit == MAX_int64 ? -1.0 : (double)(TalkSplit - From) / SimTime::Day));
			TestTrue(TEXT("rien ne change avant que l'ami agisse ou parle"), E.Npc == S.Friend || G.Npc == S.Friend || TalkSplit <= When);
		}

		// L'ami qui prefere nettement le conjoint finit par le lui dire.
		if (!TlkTestSecretWorld(Teller, Seed, true, false, S3)) { continue; }
		++Tellers;
		// Il finit par le dire : on attend l'occasion, un an au plus.
		const FSimTime Known = Teller.Now;
		while (Teller.Now < Known + SimTime::Year && !FindFact(Teller, S3.Spouse, EFactType::Affair, S3.Cheater)) { AdvanceSimTo(Teller, Teller.Now + SimTime::Day); }
		const FSimTalkRecord* Told = Teller.TalkLog.FindByPredicate([&S3](const FSimTalkRecord& L) { return L.To == S3.Spouse && L.Type == EFactType::Affair && L.Outcome == ETalkOutcome::Learned && (L.HeardSubject == S3.Cheater || L.HeardObject == S3.Cheater.Value); });   // un nom deforme en route accuse un autre : il n'y a pas de quoi etre jaloux
		if (Told)
		{
			TestTrue(TEXT("la source est cet ami"), Told->From == S3.Friend);
			TestTrue(TEXT("le conjoint est jaloux"), EmotionLevel(Teller, *Teller.FindNpc(S3.Spouse), EEmotion::Jealousy) > 0);
			AddInfo(FString::Printf(TEXT("Graine %llu : le conjoint l'apprend au jour %d, certitude %d"), Seed, (int32)((Teller.Now - Known) / SimTime::Day), (int32)Told->HeardCertainty));
			++ToldByFriend;
		}
		else { AddInfo(FString::Printf(TEXT("Graine %llu : l'ami n'a rien dit en un an"), Seed)); }
	}
	AddInfo(FString::Printf(TEXT("%d villages essayes ; l'ami qui prefere le conjoint le lui dit dans %d cas sur %d"), Tried, ToldByFriend, Tellers));
	TestTrue(TEXT("assez de villages"), Tried >= 4);
	TestTrue(TEXT("l'ami du conjoint finit en general par parler"), ToldByFriend * 2 > Tellers);
	return true;
}

// ---------------- Deux voisins ne font pas une certitude ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimTalkEchoTest, "VoxelSim.Talk.NoEcho",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimTalkEchoTest::RunTest(const FString& Parameters)
{
	FSimWorld World;
	TlkTestMakeWorld(World, 21, 30);
	World.Talk.DistortPerMille = 0;
	const TArray<FNpcId> P = TlkTestStrangers(World, 5);
	if (!TestEqual(TEXT("cinq inconnus"), P.Num(), 5)) { return false; }
	for (const FNpcId& A : P) { for (const FNpcId& B : P) { if (A != B) { TlkTestLike(World, A, B, 60); } } }
	const EFactType Type = EFactType::RefusedHelp;
	auto Pass = [&World, Type, &P](int32 From, int32 To) { const FSimFact F = TlkTestFact(World, P[From], Type, P[4], 0); return F.Type != EFactType::None && TellFact(World, P[From], P[To], F); };

	const uint32 Asker = World.FindNpc(P[4])->State.Spouse.IsValid() ? World.FindNpc(P[4])->State.Spouse.Value : P[4].Value;
	WitnessFact(World, P[0], Type, P[4], Asker);
	TestTrue(TEXT("A le dit a B"), Pass(0, 1));
	const int32 First = TlkTestFact(World, P[1], Type, P[4], 0).Certainty();
	AddInfo(FString::Printf(TEXT("un fait vu, dit par un ami a 60 : certitude %d (le document donne 703)"), First));
	TestTrue(TEXT("la formule : environ 703"), FMath::Abs(First - 703) <= 32);
	for (int32 k = 0; k < 20; ++k) { Pass(1, 0); Pass(0, 1); Pass(1, 2); Pass(2, 1); Pass(2, 0); }
	TestEqual(TEXT("B n'est pas plus sur apres vingt aller-retour"), TlkTestFact(World, P[1], Type, P[4], 0).Certainty(), First);
	TestEqual(TEXT("A l'a vu : toujours 1000"), TlkTestFact(World, P[0], Type, P[4], 0).Certainty(), 1000);
	const int32 Lone = TlkTestFact(World, P[2], Type, P[4], 0).Certainty();
	TestTrue(TEXT("C, au deuxieme relais, est moins sur que B"), Lone > 0 && Lone < First);
	// Une DEUXIEME source, elle, confirme. Sans jamais depasser 900.
	WitnessFact(World, P[3], Type, P[4], Asker);
	Pass(3, 1);
	const int32 Two = TlkTestFact(World, P[1], Type, P[4], 0).Certainty();
	AddInfo(FString::Printf(TEXT("deux sources : %d puis %d"), First, Two));
	TestTrue(TEXT("deux sources se renforcent, 900 au plus"), Two > First && Two <= 912);
	return true;
}

// ---------------- Un menteur decouvert perd la confiance ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimTalkLiarTest, "VoxelSim.Talk.LiarLosesTrust",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimTalkLiarTest::RunTest(const FString& Parameters)
{
	FSimWorld World;
	TlkTestMakeWorld(World, 22, 30);
	World.Talk.DistortPerMille = 0;
	const TArray<FNpcId> P = TlkTestStrangers(World, 4);
	if (!TestEqual(TEXT("quatre inconnus"), P.Num(), 4)) { return false; }
	const FNpcId Liar = P[0], Saw = P[1], Naive = P[2], Victim = P[3];
	TlkTestLike(World, Saw, Liar, 40);
	TlkTestLike(World, Naive, Liar, 40);
	WitnessFact(World, Saw, EFactType::RefusedHelp, Liar, Victim.Value);
	WitnessFact(World, Liar, EFactType::RefusedHelp, Liar, Victim.Value);
	FSimFact Lie = TlkTestFact(World, Liar, EFactType::RefusedHelp, Liar, 0);
	Lie.Type = EFactType::Helped;                                    // « moi ? je l'ai aide ! »
	const int32 SawBefore = TrustPerMille(World, Saw, Liar), NaiveBefore = TrustPerMille(World, Naive, Liar);
	TestTrue(TEXT("celui qui ne savait rien le croit"), TellFact(World, Liar, Naive, Lie, true) && FindFact(World, Naive, EFactType::Helped, Liar) != nullptr);
	TestFalse(TEXT("celui qui a vu ne le croit pas"), TellFact(World, Liar, Saw, Lie, true));
	TestTrue(TEXT("il sait maintenant que l'autre ment"), FindFact(World, Saw, EFactType::Lied, Liar) != nullptr);
	TestTrue(TEXT("sa parole pese moins"), TrustPerMille(World, Saw, Liar) <= FMath::Max(World.Talk.TrustMin, SawBefore - World.Talk.LiarPenalty));
	TestTrue(TEXT("rien ne dit au naif que c'est faux"), FindFact(World, Naive, EFactType::Lied, Liar) == nullptr && TrustPerMille(World, Naive, Liar) >= NaiveBefore);
	// Et cela se sait : « il a menti » circule comme le reste.
	TlkTestLike(World, Naive, Saw, 80);
	TestTrue(TEXT("le temoin previent le naif"), TellFact(World, Saw, Naive, TlkTestFact(World, Saw, EFactType::Lied, Liar, 0)));
	TestTrue(TEXT("le naif se mefie a son tour"), TrustPerMille(World, Naive, Liar) < NaiveBefore);
	return TlkTestSound(*this, World, TEXT("apres le mensonge"));
}

// ---------------- Une fausse rumeur suffit a la jalousie ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimTalkJealousyTest, "VoxelSim.Talk.FalseJealousy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimTalkJealousyTest::RunTest(const FString& Parameters)
{
	FSimWorld World;
	TlkTestMakeWorld(World, 23, 30);
	World.Talk.DistortPerMille = 0;
	FNpcId Spouse, Accused;
	for (const FNpcRecord& R : World.Population)
	{
		const FNpcRecord* S = R.State.Spouse.IsValid() ? World.FindNpc(R.State.Spouse) : nullptr;
		if (S && TlkTestAdult(World, R) && TlkTestAdult(World, *S)) { Spouse = R.Identity.Id; Accused = S->Identity.Id; break; }
	}
	if (!TestTrue(TEXT("un couple"), Spouse.IsValid())) { return false; }
	FNpcId Other, Gossip;
	for (const FNpcId& P : TlkTestStrangers(World, 8))
	{
		if (World.FindNpc(P)->State.Home == World.FindNpc(Spouse)->State.Home) { continue; }
		if (!Other.IsValid()) { Other = P; } else if (!Gossip.IsValid()) { Gossip = P; }
	}
	if (!TestTrue(TEXT("les acteurs"), Gossip.IsValid())) { return false; }
	TestTrue(TEXT("aucune liaison en verite"), FindCourtship(World, Accused) == nullptr);
	TlkTestLike(World, Spouse, Gossip, 60);
	const int32 Before = GetOpinion(World, Spouse, Accused, World.Now);
	TestEqual(TEXT("pas jaloux"), EmotionLevel(World, *World.FindNpc(Spouse), EEmotion::Jealousy), 0);
	WitnessFact(World, Gossip, EFactType::Affair, Accused, Other.Value, 600);   // il s'est trompe, la nuit
	TellFact(World, Gossip, Spouse, TlkTestFact(World, Gossip, EFactType::Affair, Accused, 0));
	const int32 Jealousy = EmotionLevel(World, *World.FindNpc(Spouse), EEmotion::Jealousy);
	AddInfo(FString::Printf(TEXT("une fausse rumeur : jalousie %d, opinion %d -> %d"), Jealousy, Before, GetOpinion(World, Spouse, Accused, World.Now)));
	TestTrue(TEXT("jaloux d'une chose fausse"), Jealousy > 200);
	TestTrue(TEXT("et il en veut a son conjoint"), GetOpinion(World, Spouse, Accused, World.Now) < Before);
	TestEqual(TEXT("compte comme une erreur"), World.TalkStats.FalseJealousy, 1);
	return TlkTestSound(*this, World, TEXT("apres la rumeur"));
}

// ---------------- Une emotion recue ne repart jamais ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimTalkEmotionTest, "VoxelSim.Talk.EmotionDoesNotLoop",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimTalkEmotionTest::RunTest(const FString& Parameters)
{
	FSimWorld World;
	TlkTestMakeWorld(World, 24, 30);
	const TArray<FNpcId> P = TlkTestStrangers(World, 3);
	if (!TestEqual(TEXT("trois inconnus"), P.Num(), 3)) { return false; }
	for (const FNpcId& A : P) { for (const FNpcId& B : P) { if (A != B) { TlkTestLike(World, A, B, 60); } } }
	auto Level = [&World](FNpcId Id) { return EmotionLevel(World, *World.FindNpc(Id), EEmotion::Grief); };
	AddFeeling(World, P[0], EEmotion::Grief, 900, EFeelingCause::Command, 0);
	const int32 Sad = Level(P[0]);
	Converse(World, P[0], P[1], 5);
	const int32 Passed = Level(P[1]);
	AddInfo(FString::Printf(TEXT("chagrin %d, l'ami qui ecoute : %d"), Sad, Passed));
	TestTrue(TEXT("un cinquieme passe"), Passed > 0 && Passed <= Sad * World.Talk.PassEmotionPerMille / 1000 + 5);
	for (int32 k = 0; k < 10; ++k) { Converse(World, P[0], P[1], 5); Converse(World, P[1], P[2], 5); Converse(World, P[2], P[0], 5); }
	TestTrue(TEXT("dix conversations n'ajoutent rien a B"), Level(P[1]) <= Passed + 5);
	TestTrue(TEXT("A n'est pas plus triste d'avoir parle"), Level(P[0]) <= Sad);
	const FSimMoodRecord* C = FindMood(World, P[2]);
	int32 FromB = 0;
	if (C) { for (const FSimFeeling& F : C->Slots) { FromB += F.Peak > 0 && F.Cause == EFeelingCause::Talk && F.CauseId == P[1].Value ? 1 : 0; } }
	TestEqual(TEXT("B ne retransmet rien a C"), FromB, 0);
	return true;
}

// ---------------- Une rancune sur trois generations, pour une terre et pour un meurtre ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimTalkGrudgeTest, "VoxelSim.Talk.Grudges",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimTalkGrudgeTest::RunTest(const FString& Parameters)
{
	int32 Found = 0;
	for (uint64 Seed = 1; Seed <= 12 && Found < 3; ++Seed)
	{
		FSimWorld World;
		TlkTestMakeWorld(World, Seed, 40);
		World.Talk.DistortPerMille = 0;
		FNpcId Old, Parent, Child, Enemy;
		for (const FNpcRecord& G : World.Population)
		{
			if (!IsSimulatedNpc(G) || G.GetAgeYears(World.Now) < 14 || Child.IsValid()) { continue; }
			const FNpcId Parents[2] = { G.Identity.Father, G.Identity.Mother };
			for (const FNpcId& P : Parents)
			{
				const FNpcRecord* RP = P.IsValid() ? World.FindNpc(P) : nullptr;
				if (!RP || !IsSimulatedNpc(*RP)) { continue; }
				const FNpcId Grand[2] = { RP->Identity.Father, RP->Identity.Mother };
				for (const FNpcId& O : Grand)
				{
					const FNpcRecord* RO = O.IsValid() ? World.FindNpc(O) : nullptr;
					if (RO && IsSimulatedNpc(*RO) && !Child.IsValid()) { Child = G.Identity.Id; Parent = P; Old = O; }
				}
			}
		}
		if (!Child.IsValid()) { continue; }
		for (const FNpcRecord& R : World.Population)
		{
			if (TlkTestAdult(World, R) && !Enemy.IsValid() && R.State.Home != World.FindNpc(Child)->State.Home && !AreNearKin(World, R, *World.FindNpc(Old))
				&& !AreNearKin(World, R, *World.FindNpc(Parent)) && !AreNearKin(World, R, *World.FindNpc(Child))) { Enemy = R.Identity.Id; }
		}
		if (!Enemy.IsValid()) { continue; }
		++Found;
		FNpcId Victim;                                                // le meurtre, simule a la main
		for (const FNpcRecord& R : World.Population) { if (!R.State.bAlive && !Victim.IsValid()) { Victim = R.Identity.Id; } }
		const EFactType Acts[2] = { EFactType::TookLand, EFactType::Killed };
		for (const EFactType Act : Acts)
		{
			const uint32 Object = Act == EFactType::Killed && Victim.IsValid() ? Victim.Value : Old.Value;
			WitnessFact(World, Old, Act, Enemy, Object);
			TellFact(World, Old, Parent, TlkTestFact(World, Old, Act, Enemy, 0));
			TellFact(World, Parent, Child, TlkTestFact(World, Parent, Act, Enemy, 0));
			const FSimFact FP = TlkTestFact(World, Parent, Act, Enemy, 0), FC = TlkTestFact(World, Child, Act, Enemy, 0);
			const int32 RP = ReputationValue(World, *World.FindNpc(Parent), Enemy, World.Now), RC = ReputationValue(World, *World.FindNpc(Child), Enemy, World.Now);
			AddInfo(FString::Printf(TEXT("Graine %llu, « %s » : certitude 1000, %d, %d ; reputation chez le parent %d, chez le petit-enfant %d (la seconde ligne compte les deux actes)"),
				Seed, FactDef(Act).Name, FP.Certainty(), FC.Certainty(), RP, RC));
			TestTrue(TEXT("elle passe"), FC.Type == Act);
			TestTrue(TEXT("avec son trajet"), FP.Source == Old && FC.Source == Parent && FC.Relays() == 2);
			TestTrue(TEXT("de plus en plus faible"), FP.Certainty() < 1000 && FC.Certainty() < FP.Certainty());
			TestTrue(TEXT("le petit-enfant lui en veut, moins que le parent"), RC < 0 && RC >= RP);
		}
		// Pardonner : une part, jamais tout. Un meurtre trois fois moins vite.
		const int32 Was = ReputationValue(World, *World.FindNpc(Parent), Enemy, World.Now);
		Forgive(World, Parent, Enemy, World.Talk.ForgiveAlliance);
		TestEqual(TEXT("un meurtre : 40 % / 3"), PardonOf(World, Parent, Enemy), World.Talk.ForgiveAlliance / 3);
		TestTrue(TEXT("la rancune baisse"), ReputationValue(World, *World.FindNpc(Parent), Enemy, World.Now) >= Was);
		WitnessFact(World, Parent, EFactType::AteSeeds, Enemy, World.FindNpc(Enemy)->State.Home.Value);
		TestEqual(TEXT("un nouvel acte ravive tout"), PardonOf(World, Parent, Enemy), 0);
		if (!TlkTestSound(*this, World, TEXT("apres les rancunes"))) { return false; }
	}
	TestTrue(TEXT("des familles de trois generations"), Found > 0);
	return true;
}

// ---------------- Le trou d'un joueur : on accuse celui que l'on voit ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimTalkHoleTest, "VoxelSim.Talk.PlayerHole",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimTalkHoleTest::RunTest(const FString& Parameters)
{
	FSimWorld World;
	TlkTestMakeWorld(World, 25, 30);
	AdvanceSimTo(World, World.Now + SimTime::Day - World.Now % SimTime::Day + 12 * SimTime::Hour);   // midi
	const FNpcId Digger = RegisterPlayerCharacter(World, FGuid(1, 2, 3, 4), ENpcSex::Male);
	const FNpcId Passer = RegisterPlayerCharacter(World, FGuid(5, 6, 7, 8), ENpcSex::Female);
	FNpcId Witness;
	for (const FNpcRecord& R : World.Population) { if (TlkTestAdult(World, R) && R.State.Activity.Type != ENpcActivity::Sleep && !Witness.IsValid()) { Witness = R.Identity.Id; } }
	if (!TestTrue(TEXT("quelqu'un d'eveille"), Witness.IsValid())) { return false; }
	const FIntPoint Me = NpcPositionMeters(World, *World.FindNpc(Witness), World.Now);
	const FIntPoint Hole = Me + FIntPoint(30, 0);
	TArray<FSimSeenPlayer> Players;
	Players.Add({ Digger, Hole + FIntPoint(0, 70) });
	TestEqual(TEXT("un joueur trop loin du trou : personne n'est accuse"), TalkOnHole(World, Hole, Players), 0);
	Players[0].Meters = Hole + FIntPoint(3, 0);
	Players.Add({ Passer, Hole + FIntPoint(-20, 0) });
	const int32 Liked = GetOpinion(World, Witness, Digger, World.Now);
	TestTrue(TEXT("on accuse"), TalkOnHole(World, Hole, Players) > 0);
	const FSimFact F = TlkTestFact(World, Witness, EFactType::DugHole, Digger, PackFactCell(Hole));
	TestTrue(TEXT("le plus proche du trou"), F.Type == EFactType::DugHole && FindFact(World, Witness, EFactType::DugHole, Passer) == nullptr);
	TestTrue(TEXT("moins sur de loin"), F.Certainty() > 300 && F.Certainty() < 1000);
	TestTrue(TEXT("son opinion du joueur baisse"), GetOpinion(World, Witness, Digger, World.Now) < Liked);
	// Le vrai creuseur est parti : c'est le passant que l'on voit. Erreur voulue.
	const FIntPoint Second = Me + FIntPoint(-60, 400);
	Players.Reset();
	Players.Add({ Passer, Second + FIntPoint(10, -30) });
	World.Talk.HoleSightMeters = 1000;
	TalkOnHole(World, Second, Players);
	TestTrue(TEXT("on accuse le mauvais joueur"), FindFact(World, Witness, EFactType::DugHole, Passer) != nullptr);
	return TlkTestSound(*this, World, TEXT("apres les trous"));
}

// ---------------- Eteinte, la 8C ne laisse aucune trace ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimTalkOffTest, "VoxelSim.Talk.Off",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimTalkOffTest::RunTest(const FString& Parameters)
{
	FSimWorld World;
	TlkTestMakeWorld(World, 26, 30);
	World.Talk.bEnabled = false;
	AdvanceSimTo(World, World.Now + 200 * SimTime::Day);
	int32 Facts = 0;
	for (const TArray<FSimFact>& B : World.Facts) { Facts += B.Num(); }
	TestTrue(TEXT("rien"), Facts == 0 && World.Pardons.Num() == 0 && World.Told.Num() == 0 && World.TalkLog.Num() == 0);
	return true;
}

// ---------------- Sauvegarder au milieu d'une rumeur ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimTalkSaveTest, "VoxelSim.Talk.SaveLoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimTalkSaveTest::RunTest(const FString& Parameters)
{
	FSimWorld A;
	TlkTestMakeWorld(A, 27, 40);
	AdvanceSimTo(A, A.Now + 400 * SimTime::Day);
	const TArray<FNpcId> P = TlkTestStrangers(A, 2);
	WitnessFact(A, P[0], EFactType::DugHole, P[1], PackFactCell(FIntPoint(50, 50)));
	Forgive(A, P[0], P[1], 200);
	AdvanceSimTo(A, A.Now + 6 * SimTime::Day);
	int32 Facts = 0;
	for (const TArray<FSimFact>& B : A.Facts) { Facts += B.Num(); }
	TestTrue(TEXT("des carnets, des nouvelles deja dites"), Facts > 100 && A.Told.Num() > 0);
	TArray<uint8> Bytes;
	{ FMemoryWriter Writer(Bytes, true); if (!TestTrue(TEXT("sauvegarde"), SerializeSimWorld(Writer, A))) { return false; } }
	FSimWorld B;
	B.Params = A.Params; B.Rules = A.Rules; B.Catalog = A.Catalog; B.DailyLife = A.DailyLife; B.Health = A.Health; B.Family = A.Family; B.Talk = A.Talk;
	{ FMemoryReader Reader(Bytes, true); if (!TestTrue(TEXT("chargement"), SerializeSimWorld(Reader, B))) { return false; } }
	TestTrue(TEXT("meme empreinte au chargement"), ComputeSimWorldFingerprint(A) == ComputeSimWorldFingerprint(B));
	AdvanceSimTo(A, A.Now + 60 * SimTime::Day);
	AdvanceSimTo(B, B.Now + 60 * SimTime::Day);
	TestTrue(TEXT("meme empreinte soixante jours plus tard"), ComputeSimWorldFingerprint(A) == ComputeSimWorldFingerprint(B));
	return TlkTestSound(*this, B, TEXT("apres chargement"));
}

// ---------------- Phase 8D : noter ce qui se dit ne change rien a l'histoire ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimTalkScenesTest, "VoxelSim.Dialogue.ScenesChangeNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimTalkScenesTest::RunTest(const FString& Parameters)
{
	FSimWorld Plain, Noted;
	TlkTestMakeWorld(Plain, 7, 60);
	TlkTestMakeWorld(Noted, 7, 60);
	Noted.Talk.bRecordScenes = true;
	// Un village neuf n'a rien a raconter : on lui donne une nouvelle, la meme des deux cotes.
	for (FSimWorld* W : { &Plain, &Noted })
	{
		const TArray<FNpcId> S = TlkTestStrangers(*W, 2);
		if (!TestEqual(TEXT("deux inconnus"), S.Num(), 2)) { return false; }
		WitnessFact(*W, S[0], EFactType::DugHole, S[1], PackFactCell(FIntPoint(100, -340)));
	}
	int32 Scenes = 0, Lines = 0, Bad = 0;
	uint32 Last = 0;
	for (int32 Day = 0; Day < 60; ++Day)
	{
		AdvanceSimTo(Plain, Plain.Now + SimTime::Day);
		for (int32 h = 0; h < 24; ++h)
		{
			AdvanceSimTo(Noted, Noted.Now + SimTime::Hour);
			for (const FSimScene& S : Noted.Scenes)
			{
				++Scenes;
				Lines += S.Lines.Num();
				Bad += S.Serial <= Last || S.A == S.B || !Noted.FindNpc(S.A) || !Noted.FindNpc(S.B) ? 1 : 0;
				Last = S.Serial;
				for (const FSimSceneLine& L : S.Lines) { Bad += L.Fact.Type == EFactType::None || L.Day > (int32)(Noted.Now / SimTime::Day) ? 1 : 0; }
			}
			Noted.Scenes.Reset();
		}
	}
	TestEqual(TEXT("scenes bien formees"), Bad, 0);
	TestTrue(TEXT("des conversations"), Scenes > 100 && Lines > 20);
	TestTrue(TEXT("empreinte identique"), ComputeSimWorldFingerprint(Plain) == ComputeSimWorldFingerprint(Noted));
	AddInfo(FString::Printf(TEXT("DIALOGUE SCENES | 60 jours : %d rencontres, %d nouvelles dites en scene, %lld dites en tout, %lld conversations"), Scenes, Lines, Noted.TalkStats.Told, Noted.TalkStats.Talks));

	// Un joueur inconnu tout pres : une liaison ne se dit pas devant lui, une naissance si.
	const TArray<FNpcId> S = TlkTestStrangers(Noted, 4);
	const FNpcId Player = RegisterPlayerCharacter(Noted, FGuid(1, 2, 3, 4), ENpcSex::Male);
	if (!TestTrue(TEXT("quatre inconnus et un joueur"), S.Num() == 4 && Player.IsValid())) { return false; }
	FSimFact Affair, Birth;
	Affair.Type = EFactType::Affair;
	Affair.Subject = S[1];
	Affair.Object = S[2].Value;
	Affair.Source = S[0];
	Affair.SetTrust(1000, 0);
	Birth = Affair;
	Birth.Type = EFactType::Birth;
	TestFalse(TEXT("un secret devant un inconnu"), MaySayBefore(Noted, S[0], Player, Affair));
	TestTrue(TEXT("une naissance devant un inconnu"), MaySayBefore(Noted, S[0], Player, Birth));
	return TlkTestSound(*this, Noted, TEXT("apres 60 jours"));
}

#endif
