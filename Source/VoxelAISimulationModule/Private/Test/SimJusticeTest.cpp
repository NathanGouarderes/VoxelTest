#include "Misc/AutomationTest.h"
#include "Sim/SimWorld.h"
#include "Sim/SimConflict.h"
#include "Sim/SimCrimeTruth.h"
#include "Sim/SimDailyLife.h"
#include "Sim/SimJustice.h"
#include "Sim/SimPlot.h"
#include "Sim/SimSight.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

#if WITH_DEV_AUTOMATION_TESTS

// Phase 9B : voir, prouver, juger. Noms prefixes "JstTest".
namespace
{
	void JstTestWorld(FSimWorld& World, uint64 Seed, bool bJustice = true, uint32 Homes = 60)
	{
		FPopulationGenParams P;
		P.WorldSeed = Seed;
		P.TownId = 9;
		P.Culture.Value = 1;
		P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
		FSimWorldConfig Config;
		Config.Catalog = LoadDefaultSimCatalog();
		Config.DailyLife.bUseUtility = true;
		Config.Justice.bEnabled = bJustice;
		CreateSimWorld(World, P, FSimRules(), Homes, Config);
		EnableDailyLife(World);
	}

	// Des adultes de foyers differents, sans fonction dans la justice.
	TArray<FNpcId> JstTestAdults(const FSimWorld& World, int32 Count)
	{
		TArray<FNpcId> Out;
		TSet<uint32> Homes;
		for (const FNpcRecord& R : World.Population)
		{
			const int32 Age = IsSimulatedNpc(R) ? R.GetAgeYears(World.Now) : 0;
			const FNpcId Id = R.Identity.Id;
			if (Age < 20 || Age > 50 || Homes.Contains(R.State.Home.Value) || World.Offices.ContainsByPredicate([Id](const FSimOffice& O) { return O.Npc == Id; })) { continue; }
			Homes.Add(R.State.Home.Value);
			Out.Add(Id);
			if (Out.Num() == Count) { break; }
		}
		return Out;
	}

	// Un temoin honnete, sans lien avec personne.
	void JstTestHonest(FSimWorld& World, FNpcId Id)
	{
		DriftValue(World, Id, ESimValue::Honour, 100);
		DriftValue(World, Id, ESimValue::Faith, 100);
		World.FindNpc(Id)->Identity.Personality[(int32)EPersonalityAxis::Courage] = 100;
	}

	// N temoins disent avoir vu Accused frapper Victim. Renvoie l'affaire.
	uint32 JstTestCase(FSimWorld& World, FNpcId Victim, FNpcId Accused, const TArray<FNpcId>& Witnesses, bool bHearsay)
	{
		const int32 Today = (int32)(World.Now / SimTime::Day);
		for (int32 k = 0; k < Witnesses.Num(); ++k)
		{
			JstTestHonest(World, Witnesses[k]);
			WitnessFact(World, Witnesses[k], EFactType::Struck, Accused, Victim.Value, 1000);
			if (!bHearsay) { continue; }
			TArray<FSimFact>& Book = World.Facts[(int32)(World.FindNpc(Witnesses[k]) - World.Population.GetData())];
			for (FSimFact& F : Book) { if (F.Type == EFactType::Struck && F.Object == Victim.Value) { F.Source = Accused; F.SetTrust(800, 1); } }   // on le lui a dit
		}
		const uint32 Id = OpenCase(World, EFactType::Struck, Victim, Victim, FLocationId(), FIntPoint(100000, 100000), Today, 0, false);
		if (FSimCase* C = World.Cases.FindByPredicate([Id](const FSimCase& X) { return X.Id == Id; })) { C->ToAsk = Witnesses; }
		return Id;
	}

	uint64 JstTestPrint(FSimWorld& World)
	{
		World.Crimes = FSimCrimeBook();                          // la verite mise a part
		return ComputeSimWorldFingerprint(World);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimRecogniseTest, "VoxelSim.Justice.WhoWasIt", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimRecogniseTest::RunTest(const FString&)
{
	const FSightRules R;
	TestEqual(TEXT("voisin, plein jour, 40 m"), RecognisePerMille(R, 40, 1000, 1000, false, false), 734);
	TestTrue(TEXT("connaissance, crepuscule, 15 m : 677, a un pres"), FMath::Abs(RecognisePerMille(R, 15, 600, 800, false, false) - 677) <= 1);
	TestEqual(TEXT("voisin, lune, 10 m"), RecognisePerMille(R, 10, 300, 1000, false, false), 831);
	TestEqual(TEXT("voisin, lune, 40 m"), RecognisePerMille(R, 40, 300, 1000, false, false), 323);
	TestEqual(TEXT("voisin deguise, plein jour, 10 m"), RecognisePerMille(R, 10, 1000, 1000, true, false), 280);
	TestEqual(TEXT("un indice : 16 octets"), (int32)sizeof(FSimClue), 16);

	// Deux cents actes, de nuit sous la lune : on se trompe parfois, et l'erreur ressemble au vrai.
	FSimWorld World;
	JstTestWorld(World, 951);
	const TArray<FNpcId> P = JstTestAdults(World, 12);
	if (!TestTrue(TEXT("douze adultes"), P.Num() == 12)) { return false; }
	AdvanceSimTo(World, World.Now + 5 * SimTime::Day);
	int32 Wrong = 0;
	for (int32 k = 0; k < 400; ++k)
	{
		AdvanceSimTo(World, World.Now + 37 * 60);
		const FNpcId A = P[k % 12], V = P[(k / 12 + 1 + k) % 12];
		if (A == V || !World.FindNpc(A)->State.bAlive || !World.FindNpc(V)->State.bAlive) { continue; }
		FSimAct Act;
		Act.Fact = EFactType::Struck;
		Act.Author = A;
		Act.Victim = V;
		Act.Meters = NpcPositionMeters(World, *World.FindNpc(V), World.Now);
		SightAct(World, Act);
		for (const TArray<FSimFact>& Book : World.Facts) for (const FSimFact& F : Book)
		{
			if (F.Type != EFactType::Struck || F.Object != V.Value || F.Subject == A || P.Contains(F.Subject)) { continue; }
			++Wrong;
			TestTrue(TEXT("jamais un enfant pris pour un adulte"), World.FindNpc(F.Subject)->GetAgeYears(World.Now) >= 16);
		}
	}
	AddInfo(DescribeJustice(World));
	TestTrue(TEXT("on reconnait"), World.SightStats.Recognised > 0);
	TestTrue(TEXT("on se trompe de bonne foi"), World.SightStats.Mistaken > 0 && Wrong > 0);
	TestTrue(TEXT("la plupart des noms donnes sont justes"), 2 * World.SightStats.Mistaken < World.SightStats.Recognised + World.SightStats.Believed);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimProofRuleTest, "VoxelSim.Justice.ProofRule", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimProofRuleTest::RunTest(const FString&)
{
	TestFalse(TEXT("un temoin ne suffit pas"), IsProven(1, false));
	TestTrue(TEXT("deux temoins"), IsProven(2, false));
	TestTrue(TEXT("un aveu repete"), IsProven(0, true));
	TestFalse(TEXT("un indice n'est pas une demi-preuve"), IsHalfProof(0, 1));
	TestTrue(TEXT("deux indices serieux"), IsHalfProof(0, 2));
	TestTrue(TEXT("la peur et la prison usent"), ResistanceOf(0, 0, 800, 800, 250, 5, 40) < ResistanceOf(0, 0, 0, 0, 250, 0, 40));

	int32 Two = 0, Rumour = 0, One = 0;
	for (uint64 Seed = 960; Seed < 966; ++Seed)
	{
		for (int32 Kind = 0; Kind < 3; ++Kind)                   // 0 : un temoin ; 1 : deux temoins ; 2 : deux oui-dire
		{
			FSimWorld World;
			JstTestWorld(World, Seed);
			World.Justice.LiePerMille = 0;
			World.Justice.BribePerMille = 0;
			AdvanceSimTo(World, World.Now + 2 * SimTime::Day);
			TestTrue(TEXT("un prevot et un juge"), FindOffice(World, EOffice::Provost).IsValid() && FindOffice(World, EOffice::Judge).IsValid());
			const TArray<FNpcId> P = JstTestAdults(World, 4);
			if (P.Num() < 4) { continue; }
			TArray<FNpcId> W;
			W.Add(P[2]);
			if (Kind > 0) { W.Add(P[3]); }
			const uint32 Id = JstTestCase(World, P[0], P[1], W, Kind == 2);
			AdvanceSimTo(World, World.Now + 30 * SimTime::Day);
			const FSimCase* C = FindCase(World, Id);
			if (!TestTrue(TEXT("l'affaire existe"), C != nullptr)) { return false; }
			const bool bGuilty = C->Verdict == (uint8)EVerdict::Guilty;
			if (bGuilty && Kind != 1 && C->Confessed != 2) { AddError(FString::Printf(TEXT("condamne sans preuve :\n%s"), *FormatCase(World, Id))); }
			One += Kind == 0 && bGuilty; Two += Kind == 1 && bGuilty; Rumour += Kind == 2 && bGuilty;
			if (Seed == 960) { AddInfo(FormatCase(World, Id)); }
		}
	}
	AddInfo(FString::Printf(TEXT("Condamnes sur 6 : un temoin %d (par aveu), deux temoins %d, deux oui-dire %d"), One, Two, Rumour));
	TestTrue(TEXT("deux temoins condamnent"), Two >= 4);
	TestEqual(TEXT("deux oui-dire, jamais"), Rumour, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimInnocentTest, "VoxelSim.Justice.InnocentCanFall", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimInnocentTest::RunTest(const FString&)
{
	// Deux voisins de bonne foi ont cru reconnaitre le meme homme, la nuit. Il n'a rien fait, et personne ne le sait.
	for (uint64 Seed = 970; Seed < 980; ++Seed)
	{
		FSimWorld World;
		JstTestWorld(World, Seed);
		World.Justice.LiePerMille = 0;
		AdvanceSimTo(World, World.Now + 2 * SimTime::Day);
		const TArray<FNpcId> P = JstTestAdults(World, 4);
		if (P.Num() < 4) { continue; }
		const uint32 Id = JstTestCase(World, P[0], P[1], { P[2], P[3] }, false);
		AdvanceSimTo(World, World.Now + 30 * SimTime::Day);
		const FSimCase* C = FindCase(World, Id);
		if (!C || C->Verdict != (uint8)EVerdict::Guilty || C->Accused != P[1]) { continue; }
		const FString Text = FormatCase(World, Id);
		AddInfo(Text);
		TestTrue(TEXT("la chaine se lit"), Text.Contains(FString::Printf(TEXT("%u, temoin direct, contre %u"), P[2].Value, P[1].Value)) && Text.Contains(FString::Printf(TEXT("%u, temoin direct, contre %u"), P[3].Value, P[1].Value)));
		TestFalse(TEXT("la verite ne le connait pas"), FCrimeTruth::Rows(World).ContainsByPredicate([&P](const FSimCrime& X) { return X.Author == P[1] && X.Victim == P[0]; }));
		return true;
	}
	AddError(TEXT("aucun innocent condamne en dix villages"));
	return false;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimNobodyKnowsTest, "VoxelSim.Justice.NobodyKnowsWhy", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimNobodyKnowsTest::RunTest(const FString&)
{
	// Methode forte : on echange en secret les coupables du registre. Rien d'autre au monde ne doit changer.
	int64 Opened = 0, Guilty = 0;
	int32 Swapped = 0;
	for (uint64 Seed = 981; Seed < 984; ++Seed)
	{
		FSimWorld World;
		JstTestWorld(World, Seed);
		World.Conflict.Plot.TavernBlowsPerMillion = 20000;        // beaucoup d'affaires en peu de temps
		AdvanceSimTo(World, World.Now + 120 * SimTime::Day);
		TArray<uint8> Bytes;
		{ FMemoryWriter Ar(Bytes, true); SerializeSimWorld(Ar, World); }
		FSimWorld Other;
		JstTestWorld(Other, Seed);
		Other.Conflict = World.Conflict;
		{ FMemoryReader Ar(Bytes, true); TestTrue(TEXT("relu, une enquete en cours"), SerializeSimWorld(Ar, Other)); }
		const TArray<FNpcId> P = JstTestAdults(Other, 8);
		for (FSimCrime& X : FCrimeTruth::MutableRows(Other)) { const FNpcId New = P[(int32)(X.Id % P.Num())]; Swapped += New != X.Author; X.Author = New; }
		AdvanceSimTo(World, World.Now + 120 * SimTime::Day);
		AdvanceSimTo(Other, Other.Now + 120 * SimTime::Day);
		Opened += World.JusticeStats.Opened;
		Guilty += World.JusticeStats.Guilty;
		FString Error;
		const bool bOk = CheckSimInvariants(World, Error);
		TestTrue(FString::Printf(TEXT("monde coherent %s"), *Error), bOk);
		for (const FSimCase& C : World.Cases)
		{
			for (const FSimSuspect& S : C.Suspects)
			{
				if (!C.Deposits.ContainsByPredicate([&S](const FSimDeposition& D) { return D.Against == S.Npc; })) { AddError(FString::Printf(TEXT("un suspect sans raison :\n%s"), *FormatCase(World, C.Id))); }
			}
		}
		TestTrue(TEXT("tout le reste est identique"), JstTestPrint(World) == JstTestPrint(Other));
	}
	AddInfo(FString::Printf(TEXT("%lld affaires, %lld condamnes, %d coupables echanges en secret"), (long long)Opened, (long long)Guilty, Swapped));
	TestTrue(TEXT("des affaires, des condamnes, des echanges"), Opened > 0 && Guilty > 0 && Swapped > 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimHeldTest, "VoxelSim.Justice.HeldLivesAndLeaves", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimHeldTest::RunTest(const FString&)
{
	FSimWorld World;
	JstTestWorld(World, 990);
	AdvanceSimTo(World, World.Now + 2 * SimTime::Day);
	const TArray<FNpcId> P = JstTestAdults(World, 1);
	if (!TestTrue(TEXT("un adulte"), P.Num() == 1)) { return false; }
	const int64 Money = MoneyWithoutMint(World);
	FSimSentence S;
	S.Npc = P[0];
	S.SinceDay = (int32)(World.Now / SimTime::Day);
	S.UntilDay = S.SinceDay + 30;
	S.Kind = (uint8)ESentence::Jail;
	World.Sentences.Add(S);
	AdvanceSimTo(World, World.Now + SimTime::Day);
	int32 Held = 0, Outside = 0, Hungry = 0;
	for (int32 h = 0; h < 27 * 24 && World.FindNpc(P[0])->State.bAlive; ++h)
	{
		AdvanceSimTo(World, World.Now + 3600);
		const FNpcRecord& R = *World.FindNpc(P[0]);
		Held += R.State.Activity.Type == ENpcActivity::Held;
		Outside += R.State.Activity.Type != ENpcActivity::Held && R.State.Activity.Type != ENpcActivity::Sleep;
		Hungry = FMath::Max<int32>(Hungry, R.State.HungryDays);
	}
	AddInfo(FString::Printf(TEXT("Cachot : %d heures enferme, %d ailleurs, %d jours de faim au plus"), Held, Outside, Hungry));
	TestTrue(TEXT("il vit"), World.FindNpc(P[0])->State.bAlive);
	TestTrue(TEXT("il reste enferme"), Held > 300 && Outside == 0);
	TestTrue(TEXT("on lui porte a manger"), Hungry <= 2);
	TestEqual(TEXT("l'argent ne bouge pas"), MoneyWithoutMint(World), Money);
	AdvanceSimTo(World, World.Now + 6 * SimTime::Day);
	TestTrue(TEXT("il sort"), FindHeld(World, P[0]) == nullptr && World.FindNpc(P[0])->State.Activity.Type != ENpcActivity::Held);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimAppointTest, "VoxelSim.Justice.AppointKeepsPopulation", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimAppointTest::RunTest(const FString&)
{
	FSimWorld World;
	JstTestWorld(World, 995);
	TArray<uint16> Jobs;
	for (const FNpcRecord& R : World.Population) { Jobs.Add((uint16)R.State.Job.Value); }
	AppointWatch(World);
	bool bSame = Jobs.Num() == World.Population.Num();
	for (int32 k = 0; bSame && k < Jobs.Num(); ++k) { bSame = Jobs[k] == (uint16)World.Population[k].State.Job.Value; }
	TestTrue(TEXT("aucun metier ne change"), bSame);
	int32 Provosts = 0, Judges = 0, Sergeants = 0;
	for (const FSimOffice& O : World.Offices)
	{
		Provosts += O.Office == (uint8)EOffice::Provost;
		Judges += O.Office == (uint8)EOffice::Judge;
		Sergeants += O.Office == (uint8)EOffice::Sergeant;
		TestTrue(TEXT("un adulte"), World.FindNpc(O.Npc)->GetAgeYears(World.Now) >= 20);
	}
	TestTrue(TEXT("un prevot, un juge, des sergents"), Provosts == 1 && Judges == 1 && Sergeants >= 1 && Sergeants <= World.Justice.MaxSergeants);
	const TArray<FSimOffice> Before = World.Offices;
	AppointWatch(World);
	TestEqual(TEXT("deux fois : rien de plus"), World.Offices.Num(), Before.Num());
	return true;
}

#endif
