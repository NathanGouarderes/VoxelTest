#include "Misc/AutomationTest.h"
#include "../NpcTownRoads.h"
#include "Settlement/FSettlementPlan.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNpcTownRoadsTest, "VoxelSim.Trips.RealRoads", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FNpcTownRoadsTest::RunTest(const FString&)
{
	// Quatre sites, voxels de 20 cm. 7 est le village ; 3 en est loin par la route directe, plus pres en passant par 5 ; 9 est une ile.
	FSettlementPlan Plan;
	auto Site = [&Plan](int32 Id, FIntPoint At) { FSettlementSite S; S.Id = Id; S.CenterVox = At; Plan.Sites.Add(S); FBuildingDesc B; B.SettlementId = Id; B.Type = EBuildingType::House; B.Floors = 2; Plan.Buildings.Add(B); };
	Site(3, FIntPoint(100000, 0));
	Site(5, FIntPoint(50000, 0));
	Site(7, FIntPoint(0, 0));
	Site(9, FIntPoint(0, 90000));
	auto Road = [&Plan](int32 A, int32 B, TArray<FIntPoint> Points) { FRoadPath R; R.SiteA = A; R.SiteB = B; R.PointsXY = MoveTemp(Points); Plan.Roads.Add(R); };
	Road(7, 3, { FIntPoint(0, 0), FIntPoint(50000, 90000), FIntPoint(100000, 0) });
	Road(5, 7, { FIntPoint(50000, 0), FIntPoint(25000, 1000), FIntPoint(0, 0) });   // ecrite dans l'autre sens
	Road(5, 3, { FIntPoint(50000, 0), FIntPoint(100000, 0) });

	const TArray<FTownSeed> Towns = MakeTownSeeds(Plan, 7, FIntPoint(0, 0), 20, 5);
	if (!TestEqual(TEXT("deux villes ; l'ile n'a pas de route"), Towns.Num(), 2)) { return false; }
	TestEqual(TEXT("la plus proche d'abord"), Towns[0].Id, 6);
	TestEqual(TEXT("puis l'autre"), Towns[1].Id, 4);
	TestEqual(TEXT("ses habitants viennent de ses maisons"), Towns[1].People, 10);
	TestTrue(TEXT("en metres"), Towns[1].Meters == FIntPoint(20000, 0) && Towns[1].Road.Last() == FIntPoint(20000, 0));
	TestTrue(TEXT("par la route la plus courte, relue dans le bon sens"), Towns[1].Road.Contains(FIntPoint(5000, 200)) && Towns[1].Road.Contains(FIntPoint(10000, 0)));
	TestTrue(TEXT("elle part du village"), Towns[1].Road[0] == FIntPoint(0, 0));
	TestEqual(TEXT("un village inconnu : aucune ville"), MakeTownSeeds(Plan, 99, FIntPoint(0, 0), 20, 5).Num(), 0);
	return true;
}

#endif
