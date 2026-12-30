#include "Misc/AutomationTest.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Sim/SimWorld.h"
#include "Sim/SimConflict.h"

#if WITH_DEV_AUTOMATION_TESTS

// =====================================================================
//  Phase 9A : envie, griefs, escalade, et la porte de tout acte violent.
// =====================================================================
namespace
{
	void CflTestConfig(FSimWorldConfig& Config, bool bOn)
	{
		Config.Catalog = LoadDefaultSimCatalog();
		Config.DailyLife.bUseUtility = true;
		Config.Conflict.bEnabled = bOn;
	}

	void CflTestMakeWorld(FSimWorld& World, uint64 Seed, uint32 Households, bool bOn = true)
	{
		FPopulationGenParams P;
		P.WorldSeed = Seed;
		P.TownId = 9;
		P.Culture.Value = 1;
		P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
		FSimWorldConfig Config;
		CflTestConfig(Config, bOn);
		CreateSimWorld(World, P, FSimRules(), Households, Config);
		EnableDailyLife(World);
	}

	// Deux adultes de deux maisons, sans lien de couple.
	bool CflTestPair(const FSimWorld& World, FNpcId& OutA, FNpcId& OutB)
	{
		for (const FNpcRecord& A : World.Population)
		{
			if (!IsSimulatedNpc(A) || A.GetAgeYears(World.Now) < 20 || A.GetAgeYears(World.Now) > 50) { continue; }
			for (const FNpcRecord& B : World.Population)
			{
				if (!IsSimulatedNpc(B) || B.State.Home == A.State.Home || B.GetAgeYears(World.Now) < 20) { continue; }
				if (!IsAllowedTarget(World, A.Identity.Id, B.Identity.Id, EViolenceKind::Assault)) { continue; }
				OutA = A.Identity.Id;
				OutB = B.Identity.Id;
				return true;
			}
		}
		return false;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimForbiddenTargetsTest, "VoxelSim.Crime.ForbiddenTargets", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimForbiddenTargetsTest::RunTest(const FString&)
{
	FSimWorld World;
	CflTestMakeWorld(World, 901, 120);
	FSimRandom Rng(77);
	int32 Allowed = 0, Bad = 0, Spouses = 0, Young = 0;
	auto Check = [&](const FNpcRecord& A, const FNpcRecord& T, EViolenceKind Kind)
	{
		const bool bSpouse = A.State.Spouse == T.Identity.Id || T.State.Spouse == A.Identity.Id;
		const bool bYoung = A.GetAgeYears(World.Now) < 16 || T.GetAgeYears(World.Now) < 16;
		Spouses += bSpouse ? 1 : 0;
		Young += bYoung ? 1 : 0;
		if (!IsAllowedTarget(World, A.Identity.Id, T.Identity.Id, Kind)) { return; }
		++Allowed;
		Bad += bSpouse || bYoung || &A == &T || !A.State.bAlive || !T.State.bAlive ? 1 : 0;
	};
	for (int32 i = 0; i < 100000; ++i)
	{
		const FNpcRecord& A = World.Population[(int32)Rng.RangeInt(0, World.Population.Num() - 1)];
		const FNpcRecord& T = World.Population[(int32)Rng.RangeInt(0, World.Population.Num() - 1)];
		Check(A, T, (EViolenceKind)Rng.RangeInt(0, (int32)EViolenceKind::Count - 1));
	}
	// Au hasard, deux conjoints se croisent rarement : on les essaie tous, dans les deux sens, pour chaque sorte d'acte.
	for (const FNpcRecord& A : World.Population)
	{
		for (int32 k = 0; k < (int32)EViolenceKind::Count; ++k)
		{
			if (const FNpcRecord* S = A.State.Spouse.IsValid() ? World.FindNpc(A.State.Spouse) : nullptr) { Check(A, *S, (EViolenceKind)k); }
			Check(A, A, (EViolenceKind)k);                      // contre soi : jamais
		}
	}
	TestEqual(TEXT("aucun acte interdit ne passe"), Bad, 0);
	TestTrue(FString::Printf(TEXT("l'essai a vu des conjoints (%d) et des moins de 16 ans (%d)"), Spouses, Young), Spouses > 100 && Young > 1000);
	TestTrue(FString::Printf(TEXT("la porte laisse passer le reste (%d)"), Allowed), Allowed > 1000);

	// Un amant n'est pas un conjoint, mais la personne aimee, si.
	FNpcId A, B;
	if (!TestTrue(TEXT("deux adultes libres"), CflTestPair(World, A, B))) { return false; }
	World.FindNpc(A)->State.Spouse = B;
	World.FindNpc(B)->State.Spouse = A;
	TestFalse(TEXT("maries a l'instant : interdit"), IsAllowedTarget(World, A, B, EViolenceKind::Threat));
	AddGrievance(World, A, B, EGrievanceCause::Command, 1000);
	TestTrue(TEXT("et aucun grief ne nait entre eux"), FindGrievance(World, A, B) == nullptr);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimEnvyFormulaTest, "VoxelSim.Crime.EnvyFormula", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimEnvyFormulaTest::RunTest(const FString&)
{
	TestEqual(TEXT("moitie plus que moi : 500"), EnvyFrom(300, 200, 0, 0, 0), 500);
	TestEqual(TEXT("moins que moi : rien"), EnvyFrom(100, 200, 0, 0, 0), 0);
	TestEqual(TEXT("un ambitieux envie plus"), EnvyFrom(300, 200, 100, 0, 0), 650);
	TestEqual(TEXT("un loyal envie moins"), EnvyFrom(300, 200, 0, 100, 0), 400);
	TestEqual(TEXT("on envie moins un ami"), EnvyFrom(300, 200, 0, 0, 60), 350);
	TestEqual(TEXT("celui qu'on deteste n'augmente rien"), EnvyFrom(300, 200, 0, 0, -60), 500);
	TestEqual(TEXT("sans rien, l'ecart est borne"), EnvyFrom(40000, 0, 0, 0, 0), 1000);
	int8 P[(int32)EPersonalityAxis::Count] = {};
	TestTrue(TEXT("caractere neutre : elan"), EnvySpurs(P));
	P[(int32)EPersonalityAxis::Aggressiveness] = 50;
	TestFalse(TEXT("agressif : aigreur"), EnvySpurs(P));
	P[(int32)EPersonalityAxis::Discipline] = 60;
	TestTrue(TEXT("agressif mais discipline : elan"), EnvySpurs(P));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimLadderTest, "VoxelSim.Crime.LadderRespected", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimLadderTest::RunTest(const FString&)
{
	FSimWorld World;
	CflTestMakeWorld(World, 902, 60);
	FNpcId A, B;
	if (!TestTrue(TEXT("deux adultes"), CflTestPair(World, A, B))) { return false; }
	FNpcRecord* R = World.FindNpc(A);
	// Un caractere qui ose tout : seuls les etages de l'echelle le retiennent.
	R->Identity.Personality[(int32)EPersonalityAxis::Aggressiveness] = 100;
	R->Identity.Personality[(int32)EPersonalityAxis::Courage] = 100;
	R->Identity.Personality[(int32)EPersonalityAxis::Loyalty] = -100;
	R->Identity.Personality[(int32)EPersonalityAxis::Sociability] = 0;
	R->Identity.Personality[(int32)EPersonalityAxis::Discipline] = -100;
	DriftValue(World, A, ESimValue::Honour, -100);
	DriftValue(World, A, ESimValue::Faith, -100);
	World.Conflict.MaxStage = 5;
	World.Conflict.DependantMax = 0;

	FSimGrievance G;
	G.Holder = A;
	G.Target = B;
	G.Force = 1000;
	G.CauseBits = (uint8)EGrievanceCause::Theft;
	const int32 Today = (int32)(World.Now / SimTime::Day);
	for (int32 Stage = 0; Stage < 5; ++Stage)
	{
		G.Stage = (uint8)Stage;
		G.LastDay = Today - 31;
		TestTrue(FString::Printf(TEXT("etape %d : pas plus d'un pas"), Stage), (int32)WeighConflict(World, G).Tried <= Stage + 1);
		if (Stage > 0)
		{
			G.LastDay = Today - 10;
			TestTrue(FString::Printf(TEXT("etape %d essayee il y a dix jours : on ne monte pas"), Stage), (int32)WeighConflict(World, G).Tried <= Stage);
		}
	}
	G.Stage = 0;
	TestEqual(TEXT("depuis rien, il medit"), (int32)WeighConflict(World, G).Act, (int32)EConflictAct::Slander);
	G.Stage = 4;
	G.LastDay = Today - 60;
	TestEqual(TEXT("apres une agression, il peut penser a tuer"), (int32)WeighConflict(World, G).Tried, (int32)EConflictAct::Murder);
	G.CauseBits = (uint8)EGrievanceCause::Envy;
	TestTrue(TEXT("mais jamais par envie seule"), (int32)WeighConflict(World, G).Tried <= 4);

	// Un choc : chagrin et colere dus a cette personne.
	G.CauseBits = (uint8)EGrievanceCause::KinKilled;
	G.Stage = 0;
	AddFeeling(World, A, EEmotion::Grief, 900, EFeelingCause::DeathOfChild, B.Value);
	TestFalse(TEXT("le chagrin seul ne suffit pas"), WeighConflict(World, G).bShock);
	AddFeeling(World, A, EEmotion::Anger, 900, EFeelingCause::Quarrel, B.Value);
	const FSimConflictChoice Shock = WeighConflict(World, G);
	TestTrue(TEXT("avec la colere, c'est un choc"), Shock.bShock);
	TestTrue(TEXT("il peut sauter des etapes"), (int32)Shock.Tried > 1);
	G.CauseBits = (uint8)EGrievanceCause::Envy;
	TestFalse(TEXT("une envie n'est jamais un choc"), WeighConflict(World, G).bShock);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimGrievanceLifeTest, "VoxelSim.Crime.GrievanceLife", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimGrievanceLifeTest::RunTest(const FString&)
{
	FSimWorld World;
	CflTestMakeWorld(World, 903, 100);
	FNpcId A, B;
	if (!TestTrue(TEXT("deux adultes"), CflTestPair(World, A, B))) { return false; }
	AddGrievance(World, A, B, EGrievanceCause::Envy, 100);
	AddGrievance(World, A, B, EGrievanceCause::Land, 300);
	const FSimGrievance* G = FindGrievance(World, A, B);
	if (!TestNotNull(TEXT("le grief existe"), G)) { return false; }
	TestEqual(TEXT("les forces s'ajoutent"), (int32)G->Force, 400);
	TestEqual(TEXT("la terre l'emporte sur l'envie"), (int32)G->Cause(), (int32)EGrievanceCause::Land);
	TestTrue(TEXT("l'autre ne lui en veut pas"), FindGrievance(World, B, A) == nullptr);

	// L'envie aigrie grandit de mois en mois. Un grief de vingt mourait le jour de sa naissance : personne n'en voulait a personne.
	{
		int32 Force = 0;
		for (int32 Month = 0; Month < 12; ++Month)
		{
			Force += World.Conflict.SourPerMonth;
			Force -= FMath::Max(1, Force * World.Conflict.FadePerMille / 1000);
			if (Force < World.Conflict.ForgetBelow) { Force = 0; }
		}
		TestTrue(FString::Printf(TEXT("un an d'envie mene a la medisance (%d)"), Force), Force >= World.Conflict.StageForce[1]);
	}

	// Deux ans de vie, sauvegarde au milieu : meme monde.
	AdvanceSimTo(World, World.Now + 200 * SimTime::Day);
	TArray<uint8> Bytes;
	{ FMemoryWriter W(Bytes, true); SerializeSimWorld(W, World); }
	FSimWorld Loaded;
	{
		FPopulationGenParams P = World.Params;
		FSimWorldConfig Config;
		CflTestConfig(Config, true);
		CreateSimWorld(Loaded, P, FSimRules(), 1, Config);
		FMemoryReader Reader(Bytes, true);
		if (!TestTrue(TEXT("chargement"), SerializeSimWorld(Reader, Loaded))) { return false; }
	}
	TestTrue(TEXT("il y a des griefs a sauver"), World.Grievances.Num() > 0);
	TestEqual(TEXT("autant de griefs"), Loaded.Grievances.Num(), World.Grievances.Num());
	const FSimTime Until = World.Now + 500 * SimTime::Day;
	AdvanceSimTo(World, Until);
	AdvanceSimTo(Loaded, Until);
	TestEqual(TEXT("meme empreinte 500 jours apres"), ComputeSimWorldFingerprint(Loaded), ComputeSimWorldFingerprint(World));
	FString Error;
	TestTrue(FString::Printf(TEXT("monde coherent %s"), *Error), CheckSimInvariants(World, Error));
	AddInfo(DescribeConflicts(World));
	const FConflictStats& S = World.ConflictStats;
	TestTrue(FString::Printf(TEXT("au moins la moitie des envies font travailler (%lld sur %lld)"), (long long)S.EnvySpur, (long long)S.EnvyRaised), S.EnvyRaised > 0 && 2 * S.EnvySpur >= S.EnvyRaised);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimConflictOffTest, "VoxelSim.Crime.OffIsPhase8", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimConflictOffTest::RunTest(const FString&)
{
	FSimWorld World;
	CflTestMakeWorld(World, 904, 80, false);
	AdvanceSimTo(World, World.Now + SimTime::Year);
	TestEqual(TEXT("aucun grief"), World.Grievances.Num(), 0);
	int32 Envy = 0;
	for (const FSimMoodRecord& M : World.Moods) { for (const FSimFeeling& F : M.Slots) { Envy += F.Peak > 0 && F.Type == EEmotion::Envy ? 1 : 0; } }
	TestEqual(TEXT("aucune envie"), Envy, 0);
	for (const FOpinionModifier& O : World.Opinions) { if ((int32)O.Reason >= (int32)EOpinionReason::Envy && (int32)O.Reason <= (int32)EOpinionReason::Blows) { AddError(TEXT("une opinion de la phase 9")); return false; } }
	return true;
}

#endif
