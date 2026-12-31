#include "Misc/AutomationTest.h"
#include "TownLife/TownGather.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTownGatherTest, "TownLife.Gather.EveryoneHasRoom", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTownGatherTest::RunTest(const FString&)
{
	using namespace TownGather;
	struct FCase { EGatherKind Kind; bool bMourn; EGatherSeat Seat; int32 People; const TCHAR* Name; };
	for (const FCase& C : { FCase{ EGatherKind::Ceremony, false, EGatherSeat::Crowd, 300, TEXT("ceremonie") }, FCase{ EGatherKind::Assembly, false, EGatherSeat::Crowd, 120, TEXT("assemblee") },
		FCase{ EGatherKind::Feast, false, EGatherSeat::Crowd, 300, TEXT("tables") }, FCase{ EGatherKind::Feast, false, EGatherSeat::Dance, 60, TEXT("danse") }, FCase{ EGatherKind::Feast, true, EGatherSeat::Crowd, 60, TEXT("deuil") } })
	{
		const double Radius = RadiusFor(C.Kind, C.bMourn, C.People);
		TArray<FVector2D> At;
		double Closest = 1.0e9, Farthest = 0.0;
		for (int32 k = 0; k < C.People; ++k)
		{
			const FTownGatherSpot S = Spot(C.Kind, C.bMourn, C.Seat, k, 12.0);
			TestTrue(TEXT("la meme place partout"), Spot(C.Kind, C.bMourn, C.Seat, k, 12.0).Cm == S.Cm);
			for (const FVector2D& O : At) { Closest = FMath::Min(Closest, FVector2D::Distance(O, S.Cm)); }
			At.Add(S.Cm);
			Farthest = FMath::Max(Farthest, S.Cm.Size());
		}
		AddInfo(FString::Printf(TEXT("%s, %d personnes : %.0f cm entre les deux plus proches, la plus loin a %.1f m, rayon annonce %.1f m"), C.Name, C.People, Closest, Farthest / 100.0, Radius / 100.0));
		TestTrue(FString::Printf(TEXT("%s : personne l'un dans l'autre"), C.Name), Closest >= 70.0);
		TestTrue(FString::Printf(TEXT("%s : tous dans le rayon"), C.Name), Farthest <= Radius);
	}
	return true;
}

#endif
