#include "Misc/AutomationTest.h"
#include "Sim/SimWorld.h"
#include "Sim/SimDailyLife.h"
#include "Sim/SimInjury.h"
#include "Sim/SimInteriorView.h"
#include "Sim/SimJustice.h"
#include "Sim/SimOutlaw.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimInteriorTest, "VoxelSim.Interior.WhoIsInside", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimInteriorTest::RunTest(const FString&)
{
	FSimWorld World;
	FPopulationGenParams P;
	P.WorldSeed = 1400;
	P.TownId = 9;
	P.Culture.Value = 1;
	P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
	FSimWorldConfig Config;
	Config.Catalog = LoadDefaultSimCatalog();
	Config.DailyLife.bUseUtility = true;
	CreateSimWorld(World, P, FSimRules(), 60, Config);
	EnableDailyLife(World);
	AdvanceSimTo(World, (World.Now / SimTime::Day + 3) * SimTime::Day + 2 * 3600);
	const uint64 Before = ComputeSimWorldFingerprint(World);

	// La nuit : chacun est quelque part, une seule fois, et presque tous dorment.
	int32 In = 0, Asleep = 0, Living = 0, Travelling = 0;
	TSet<uint32> Seen;
	TArray<FSimInsideView> People;
	for (const FSimLocation& L : World.Locations)
	{
		InteriorView::CollectInside(World, L.Id, People);
		uint32 Last = 0;
		for (const FSimInsideView& V : People)
		{
			bool bTwice = false;
			Seen.Add(V.Npc, &bTwice);
			TestTrue(TEXT("une seule maison, dans l'ordre des numeros"), !bTwice && V.Npc > Last);
			Last = V.Npc;
			++In;
			Asleep += V.Posture == (uint8)EInsidePosture::Sleep;
		}
	}
	for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R)) { ++Living; Travelling += R.State.Activity.Arrive > World.Now; } }
	AddInfo(FString::Printf(TEXT("a 2 h : %d vivants, %d dans un lieu dont %d endormis, %d en chemin"), Living, In, Asleep, Travelling));
	TestTrue(TEXT("tous comptes"), In + Travelling >= Living - 2 && Asleep * 10 >= In * 8);

	// Un prisonnier n'est plus chez lui ; il est au cachot. Jamais un enfant, ni parmi les prisonniers, ni parmi ceux qui regardent.
	FNpcId Jailed, Shamed;
	for (const FNpcRecord& R : World.Population)
	{
		if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 20) { continue; }
		if (!Jailed.IsValid()) { Jailed = R.Identity.Id; } else if (!Shamed.IsValid()) { Shamed = R.Identity.Id; }
	}
	AddInjury(World, Jailed, EFightPart::Arm, EWoundSeverity::Strong, EFightWeapon::Knife);
	HoldNpc(World, Jailed, ESentence::Jail, 30, 0);
	HoldNpc(World, Shamed, ESentence::Pillory, 5, 0);
	AdvanceSimTo(World, World.Now + 10 * 3600);                  // midi
	InteriorView::CollectPrison(World, People);
	int32 Held = 0, Pillory = 0, Watching = 0;
	for (const FSimInsideView& V : People)
	{
		TestTrue(TEXT("adultes seulement"), World.FindNpc(FNpcId{ V.Npc })->GetAgeYears(World.Now) >= 16);
		Held += V.Posture == (uint8)EInsidePosture::Held;
		Pillory += V.Posture == (uint8)EInsidePosture::Pillory;
		Watching += V.Posture == (uint8)EInsidePosture::Watch;
		if (V.Npc == Jailed.Value) { TestEqual(TEXT("sa plaie se voit"), (int32)InteriorView::WoundAt(V.Wounds, (int32)EFightPart::Arm), 2); }
	}
	AddInfo(FString::Printf(TEXT("a midi : %d en cellule, %d au pilori, %d qui regardent"), Held, Pillory, Watching));
	TestTrue(TEXT("un en cellule, un au pilori, du monde"), Held == 1 && Pillory == 1 && Watching > 0);
	for (const FSimLocation& L : World.Locations) { InteriorView::CollectInside(World, L.Id, People); TestFalse(TEXT("pas a deux endroits"), People.ContainsByPredicate([&](const FSimInsideView& V) { return V.Npc == Jailed.Value; })); }
	const uint64 Now = ComputeSimWorldFingerprint(World);
	InteriorView::CollectPrison(World, People);
	TestTrue(TEXT("regarder ne change rien"), Now == ComputeSimWorldFingerprint(World) && Before != Now);
	return true;
}

#endif
