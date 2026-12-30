#include "Misc/AutomationTest.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Sim/SimWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

// =====================================================================
//  Phase 9, section 2.1 : mourir n'est pas etre su mort.
// =====================================================================
namespace
{
	void HidTestMakeWorld(FSimWorld& World, uint64 Seed, uint32 Households)
	{
		FPopulationGenParams P;
		P.WorldSeed = Seed;
		P.TownId = 7;
		P.Culture.Value = 1;
		P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
		FSimWorldConfig Config;
		Config.Catalog = LoadDefaultSimCatalog();
		Config.DailyLife.bUseUtility = true;
		CreateSimWorld(World, P, FSimRules(), Households, Config);
		EnableDailyLife(World);
	}

	// Un marie dont le conjoint vit, et qui a un enfant vivant.
	FNpcId HidTestVictim(const FSimWorld& World)
	{
		for (const FNpcRecord& R : World.Population)
		{
			const FNpcRecord* S = R.State.Spouse.IsValid() ? World.FindNpc(R.State.Spouse) : nullptr;
			if (!IsSimulatedNpc(R) || !S || !IsSimulatedNpc(*S) || S->State.Spouse != R.Identity.Id) { continue; }
			const TArray<uint32>* Children = World.ChildrenByParent.Find(R.Identity.Id.Value);
			if (!Children) { continue; }
			for (const uint32 C : *Children) { const FNpcRecord* Child = World.FindNpc(FNpcId(C)); if (Child && IsSimulatedNpc(*Child)) { return R.Identity.Id; } }
		}
		return FNpcId();
	}

	// Combien de carnets disent cette personne morte ?
	int32 HidTestKnow(const FSimWorld& World, FNpcId Dead)
	{
		int32 Count = 0;
		for (const FNpcRecord& R : World.Population) { Count += IsSimulatedNpc(R) && FindFact(World, R.Identity.Id, EFactType::Death, Dead) ? 1 : 0; }
		return Count;
	}

	bool HidTestGrieves(const FSimWorld& World, FNpcId Who, FNpcId Dead)
	{
		for (const FSimMoodRecord& M : World.Moods)
		{
			if (M.Npc != Who) { continue; }
			for (const FSimFeeling& F : M.Slots) { if (F.Peak > 0 && F.Type == EEmotion::Grief && F.CauseId == Dead.Value) { return true; } }
		}
		return false;
	}

	int32 HidTestDeathLines(const FSimWorld& World, FNpcId Dead)
	{
		int32 Count = 0;
		for (const FChronicleEntry& E : World.Chronicle) { Count += E.A == Dead && E.Type == EChronicleType::Death ? 1 : 0; }
		return Count;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimHiddenDeathTest, "VoxelSim.Crime.HiddenDeathStaysHidden", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimHiddenDeathTest::RunTest(const FString&)
{
	FSimWorld World;
	HidTestMakeWorld(World, 91, 25);
	AdvanceSimTo(World, World.Now + 20 * SimTime::Day);
	const FNpcId Dead = HidTestVictim(World);
	if (!TestTrue(TEXT("une victime"), Dead.IsValid())) { return false; }
	const FNpcId Spouse = World.FindNpc(Dead)->State.Spouse;
	const FLocationId Home = World.FindNpc(Dead)->State.Home;
	const int32 Heirs = World.Inheritances.Num(), Memories = World.Memories.Num();

	TestTrue(TEXT("il meurt"), KillNpc(World, Dead, EChronicleType::Death, false));
	TestFalse(TEXT("mort pour le monde"), World.FindNpc(Dead)->State.bAlive);
	TestTrue(TEXT("vivant pour les autres"), IsBelievedAlive(World, *World.FindNpc(Dead)));
	TestEqual(TEXT("aucun souvenir"), World.Memories.Num(), Memories);
	TestFalse(TEXT("on ne meurt pas deux fois"), KillNpc(World, Dead));

	// Onze mois : personne ne l'apprend, personne ne le pleure, le conjoint ne cherche personne.
	for (int32 m = 0; m < 11; ++m)
	{
		AdvanceSimTo(World, World.Now + 30 * SimTime::Day);
		if (!TestEqual(TEXT("aucun carnet ne le dit"), HidTestKnow(World, Dead), 0)) { return false; }
		TestFalse(TEXT("le conjoint ne pleure pas"), HidTestGrieves(World, Spouse, Dead));
		TestEqual(TEXT("rien dans la chronique"), HidTestDeathLines(World, Dead), 0);
	}
	if (World.FindNpc(Spouse)->State.bAlive) { TestTrue(TEXT("toujours marie, a ses yeux"), World.FindNpc(Spouse)->State.Spouse == Dead); }
	TestFalse(TEXT("pas d'heritage"), World.Inheritances.ContainsByPredicate([Dead](const FSimInheritance& I) { return I.Dead == Dead; }));
	FString Error;
	const bool bValid = CheckSimInvariants(World, Error);
	TestTrue(*FString::Printf(TEXT("monde valide : %s"), *Error), bValid);

	// Un an : declare mort, une seule fois.
	AdvanceSimTo(World, World.Now + 60 * SimTime::Day);
	TestFalse(TEXT("plus personne ne le croit vivant"), IsBelievedAlive(World, *World.FindNpc(Dead)));
	TestEqual(TEXT("une ligne de chronique"), HidTestDeathLines(World, Dead), 1);
	AddInfo(FString::Printf(TEXT("MORT CACHEE | heritages avant %d, apres %d ; %d carnets le savent"), Heirs, World.Inheritances.Num(), HidTestKnow(World, Dead)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimRevealOnceTest, "VoxelSim.Crime.RevealOnce", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimRevealOnceTest::RunTest(const FString&)
{
	// Deux mondes jumeaux : une mort connue tout de suite, et une mort cachee puis decouverte dans la meme minute. Meme suite.
	FSimWorld Known, Hidden;
	HidTestMakeWorld(Known, 92, 25);
	HidTestMakeWorld(Hidden, 92, 25);
	AdvanceSimTo(Known, Known.Now + 20 * SimTime::Day);
	AdvanceSimTo(Hidden, Hidden.Now + 20 * SimTime::Day);
	const FNpcId Dead = HidTestVictim(Known);
	const FNpcId Spouse = Known.FindNpc(Dead)->State.Spouse;
	KillNpc(Known, Dead);
	KillNpc(Hidden, Dead, EChronicleType::Death, false);
	TestTrue(TEXT("decouvert"), RevealDeath(Hidden, Dead));
	TestFalse(TEXT("une seule fois"), RevealDeath(Hidden, Dead));
	TestFalse(TEXT("un vivant ne se decouvre pas"), RevealDeath(Hidden, Spouse));
	TestEqual(TEXT("meme empreinte"), ComputeSimWorldFingerprint(Hidden), ComputeSimWorldFingerprint(Known));
	AdvanceSimTo(Known, Known.Now + 60 * SimTime::Day);
	AdvanceSimTo(Hidden, Hidden.Now + 60 * SimTime::Day);
	TestEqual(TEXT("deux mois apres : meme empreinte"), ComputeSimWorldFingerprint(Hidden), ComputeSimWorldFingerprint(Known));
	TestTrue(TEXT("le conjoint le sait"), !Known.FindNpc(Spouse)->State.bAlive || HidTestKnow(Known, Dead) > 0);

	// Sauver pendant que la mort est cachee.
	FSimWorld World;
	HidTestMakeWorld(World, 93, 25);
	AdvanceSimTo(World, World.Now + 20 * SimTime::Day);
	const FNpcId Other = HidTestVictim(World);
	KillNpc(World, Other, EChronicleType::Death, false);
	AdvanceSimTo(World, World.Now + 30 * SimTime::Day);
	TArray<uint8> Bytes;
	{ FMemoryWriter Writer(Bytes, true); if (!TestTrue(TEXT("ecrit"), SerializeSimWorld(Writer, World))) { return false; } }
	FSimWorld Loaded;
	Loaded.Params = World.Params;
	Loaded.Catalog = World.Catalog;
	Loaded.DailyLife = World.DailyLife;
	{ FMemoryReader Reader(Bytes, true); if (!TestTrue(TEXT("relu"), SerializeSimWorld(Reader, Loaded))) { return false; } }
	TestTrue(TEXT("toujours cachee"), IsDeathHidden(Loaded, Other));
	AdvanceSimTo(World, World.Now + 380 * SimTime::Day);
	AdvanceSimTo(Loaded, Loaded.Now + 380 * SimTime::Day);
	TestEqual(TEXT("un an apres : meme empreinte"), ComputeSimWorldFingerprint(Loaded), ComputeSimWorldFingerprint(World));
	TestFalse(TEXT("declaree"), IsDeathHidden(World, Other));

	// Celui qui trouve le corps le sait de ses yeux.
	const FNpcId Last = HidTestVictim(World);
	FNpcId Finder;
	for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.GetAgeYears(World.Now) > 20 && R.State.Home != World.FindNpc(Last)->State.Home) { Finder = R.Identity.Id; break; } }
	KillNpc(World, Last, EChronicleType::Death, false);
	RevealDeath(World, Last, Finder);
	const FSimFact* F = FindFact(World, Finder, EFactType::Death, Last);
	TestTrue(TEXT("le passant l'a vu lui-meme"), F && F->Source == Finder);
	return true;
}

#endif
