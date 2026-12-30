#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Sim/SimWorld.h"
#include "Sim/SimPlot.h"
#include "Sim/SimConflict.h"
#include "Sim/SimCrimeTruth.h"
#include "Sim/SimEmotion.h"
#include "Sim/SimTalk.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

#if WITH_DEV_AUTOMATION_TESTS

// Phase 9A : le meurtre, de l'idee au corps retrouve. Noms prefixes "PltTest".
namespace
{
	void PltTestWorld(FSimWorld& World, uint64 Seed)
	{
		FPopulationGenParams P;
		P.WorldSeed = Seed;
		P.TownId = 9;
		P.Culture.Value = 1;
		P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
		FSimWorldConfig Config;
		Config.Catalog = LoadDefaultSimCatalog();
		Config.DailyLife.bUseUtility = true;
		Config.Craft.bEnabled = !FParse::Param(FCommandLine::Get(), TEXT("nocraft"));   // -nocraft : pour comparer avec la phase 9
		CreateSimWorld(World, P, FSimRules(), 60, Config);
		EnableDailyLife(World);
	}

	// Un homme que rien ne retient, et sa cible.
	bool PltTestPair(FSimWorld& World, FNpcId& A, FNpcId& B)
	{
		for (const FNpcRecord& X : World.Population) for (const FNpcRecord& Y : World.Population)
		{
			if (!IsSimulatedNpc(X) || !IsSimulatedNpc(Y) || X.State.Home == Y.State.Home) { continue; }
			const int32 AX = X.GetAgeYears(World.Now), AY = Y.GetAgeYears(World.Now);
			if (AX < 20 || AX > 45 || AY < 20 || AY > 45 || !IsAllowedTarget(World, X.Identity.Id, Y.Identity.Id, EViolenceKind::Kill)) { continue; }
			A = X.Identity.Id; B = Y.Identity.Id;
			FNpcRecord* R = World.FindNpc(A);
			R->Identity.Personality[(int32)EPersonalityAxis::Aggressiveness] = 100;
			R->Identity.Personality[(int32)EPersonalityAxis::Courage] = 100;
			R->Identity.Personality[(int32)EPersonalityAxis::Loyalty] = -100;
			R->Identity.Personality[(int32)EPersonalityAxis::Sociability] = 0;
			R->Identity.Personality[(int32)EPersonalityAxis::Discipline] = -100;
			DriftValue(World, A, ESimValue::Honour, -100);
			DriftValue(World, A, ESimValue::Faith, -100);
			World.Conflict.DependantMax = 0;
			World.Conflict.Plot.NervePerMille = -1000;
			return true;
		}
		return false;
	}

	// Fait tuer B par A, de bout en bout, par les vrais evenements. Faux s'il n'a pas pu.
	bool PltTestMurder(FSimWorld& World, FNpcId A, FNpcId B)
	{
		AddGrievance(World, A, B, EGrievanceCause::KinKilled, 1000);
		for (FSimGrievance& G : World.Grievances) { if (G.Holder == A && G.Target == B) { G.Stage = 5; } }
		if (!StartPlot(World, A, B, (uint8)EGrievanceCause::KinKilled)) { return false; }
		for (int32 d = 0; d < 40 && World.FindNpc(B)->State.bAlive && FindPlot(World, A); ++d)
		{
			for (FSimGrievance& G : World.Grievances) { if (G.Holder == A && G.Target == B) { G.Force = 1000; } }
			AdvanceSimTo(World, World.Now + SimTime::Day);
		}
		return true;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimMurderTest, "VoxelSim.Crime.UnseenStaysUnknown", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimMurderTest::RunTest(const FString&)
{
	int32 Attempts = 0, Dead = 0, Hidden = 0, Found = 0;
	for (uint64 Seed = 2000; Seed < 2200 && Dead < 4; ++Seed)
	{
		FSimWorld World;
		PltTestWorld(World, Seed);
		FNpcId A, B;
		if (!TestTrue(TEXT("deux adultes"), PltTestPair(World, A, B))) { return false; }
		const int64 Money = MoneyWithoutMint(World);
		World.Conflict.Plot.ConfessPerMille = 0;                 // sans aveu, personne ne peut savoir
		World.Conflict.Plot.AskFriendPerMille = 0;
		World.Justice.Sight.RangeDark = -1;                      // sans temoin : c'est le sujet de cet essai. A 0, celui qui est au metre pres voit encore
		World.Justice.Sight.RangeDay = 0;
		if (!TestTrue(TEXT("le projet commence"), PltTestMurder(World, A, B))) { return false; }
		Attempts += (int32)World.PlotStats.Attempts;
		if (const FSimGrievance* G = FindGrievance(World, A, B))
		{
			const FSimConflictChoice W = WeighConflict(World, *G);
			AddInfo(FString::Printf(TEXT("PLOT %llu : acte %d essaye %d attrait %d morale %d peur %d siens %d calme %d ; mediateur %d eviter %d rien %d ; %s"), (unsigned long long)Seed, (int32)W.Act, (int32)W.Tried, W.Attraction, W.Morale, W.Fear, W.Dependants, W.Calm, W.Mediate, W.Avoid, W.Nothing, *DescribePlots(World)));
		}
		TestEqual(TEXT("l'argent ne bouge pas"), MoneyWithoutMint(World), Money);
		FString Error;
		if (!CheckSimInvariants(World, Error)) { AddError(Error); return false; }
		const bool bCorpse = World.PlotStats.Murders > 0;
		if (!bCorpse) { continue; }
		++Dead;
		Hidden += IsDeathHidden(World, B) ? 1 : 0;

		// Sauvegarde au milieu : la suite est la meme.
		TArray<uint8> Bytes;
		{ FMemoryWriter Ar(Bytes, true); SerializeSimWorld(Ar, World); }
		FSimWorld Again;
		PltTestWorld(Again, Seed);
		Again.Conflict = World.Conflict;
		{ FMemoryReader Ar(Bytes, true); TestTrue(TEXT("relu"), SerializeSimWorld(Ar, Again)); }
		TArray<uint8> Bytes2;
		{ FMemoryWriter Ar(Bytes2, true); SerializeSimWorld(Ar, Again); }
		TestTrue(TEXT("projets, corps et verite survivent a la sauvegarde"), Bytes == Bytes2);

		AdvanceSimTo(World, World.Now + 60 * SimTime::Day);
		Found += (int32)World.PlotStats.Found;
		for (const TArray<FSimFact>& Book : World.Facts) for (const FSimFact& F : Book)
		{
			if (F.Type == EFactType::Killed && F.Object == B.Value && F.Subject == A) { AddError(FString::Printf(TEXT("graine %llu : quelqu'un connait le coupable, sans temoin ni aveu"), (unsigned long long)Seed)); }
		}
		for (const FChronicleEntry& E : World.Chronicle) { if (E.Type == EChronicleType::Killing && (E.A == A || E.B == A)) { AddError(TEXT("la chronique nomme le tueur")); } }
	}
	AddInfo(FString::Printf(TEXT("Meurtre : %d tentatives, %d morts, %d d'abord caches, %d corps retrouves"), Attempts, Dead, Hidden, Found));
	TestTrue(TEXT("des meurtres ont eu lieu"), Dead >= 2);
	TestTrue(TEXT("des corps retrouves"), Found >= 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimPlotAbandonTest, "VoxelSim.Crime.MostGiveUp", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimPlotAbandonTest::RunTest(const FString&)
{
	FSimWorld World;
	PltTestWorld(World, 930);
	FNpcId A, B;
	if (!TestTrue(TEXT("deux adultes"), PltTestPair(World, A, B))) { return false; }
	TestFalse(TEXT("jamais soi-meme"), StartPlot(World, A, A, 1));
	for (const FNpcRecord& R : World.Population)
	{
		if (!IsSimulatedNpc(R)) { continue; }
		if (R.GetAgeYears(World.Now) < 16) { TestFalse(TEXT("jamais un enfant"), StartPlot(World, A, R.Identity.Id, 1)); TestFalse(TEXT("jamais par un enfant"), StartPlot(World, R.Identity.Id, B, 1)); }
		if (R.State.Spouse.IsValid()) { TestFalse(TEXT("jamais son conjoint"), StartPlot(World, R.Identity.Id, R.State.Spouse, 1)); }
	}
	// Le grief a disparu : au premier pas, il renonce.
	TestTrue(TEXT("projet"), StartPlot(World, A, B, (uint8)EGrievanceCause::Theft));
	TestFalse(TEXT("un seul projet a la fois"), StartPlot(World, A, B, (uint8)EGrievanceCause::Theft));
	AdvanceSimTo(World, World.Now + 3 * SimTime::Day);
	TestTrue(TEXT("sans grief, il renonce"), FindPlot(World, A) == nullptr && World.PlotStats.Abandoned >= 1);
	return true;
}

#endif
