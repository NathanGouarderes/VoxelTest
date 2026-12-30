#include "Misc/AutomationTest.h"
#include "Player/NpcDeeds.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNpcPlayerPunchTest, "VoxelAI.Deeds.PlayerPunchServerSide", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FNpcPlayerPunchTest::RunTest(const FString&)
{
	using namespace NpcDeedsCheck;
	const FVector Me(1000.0, 1000.0, 100.0);
	bool bAsked = false;
	auto Clear = [&bAsked]() { bAsked = true; return false; };
	auto Wall = []() { return true; };
	TestTrue(TEXT("a portee"), MayStrike(Me, Me + FVector(120.0, 0.0, 20.0), 10.0, Clear) == EReason::Ok && bAsked);
	bAsked = false;
	TestTrue(TEXT("jamais a distance, et on ne trace meme pas de rayon"), MayStrike(Me, Me + FVector(400.0, 0.0, 0.0), 10.0, Clear) == EReason::TooFar && !bAsked);
	TestTrue(TEXT("un nombre absurde est refuse"), MayStrike(Me, FVector(NAN, 0.0, 0.0), 10.0, Clear) == EReason::TooFar);
	TestTrue(TEXT("pas deux coups a la fois"), MayStrike(Me, Me, 0.1, Clear) == EReason::TooSoon);
	TestTrue(TEXT("pas a travers un mur"), MayStrike(Me, Me + FVector(120.0, 0.0, 0.0), 10.0, Wall) == EReason::Wall);
	NotifyNpcHit(nullptr, Me, NAME_None, 400000);              // sans joueur : rien, et pas de plantage
	return true;
}

#endif
