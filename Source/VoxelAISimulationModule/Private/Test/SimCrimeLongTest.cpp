#include "Misc/AutomationTest.h"
#include "Sim/SimWorld.h"
#include "Sim/SimConflict.h"
#include "Sim/SimDailyLife.h"
#include "Sim/SimEconomy.h"
#include "Sim/SimJustice.h"
#include "Sim/SimOutlaw.h"
#include "Sim/SimPlot.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimNothingLostTest, "VoxelSim.Crime.NothingLost", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimNothingLostTest::RunTest(const FString&)
{
	// Vingt ans avec vols, amendes, chantages, pots-de-vin, saisies et departs. On force les bagarres pour que tout arrive.
	FSimWorld World;
	FPopulationGenParams P;
	P.WorldSeed = 1300;
	P.TownId = 9;
	P.Culture.Value = 1;
	P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
	FSimWorldConfig Config;
	Config.Catalog = LoadDefaultSimCatalog();
	Config.DailyLife.bUseUtility = true;
	CreateSimWorld(World, P, FSimRules(), 40, Config);
	EnableDailyLife(World);
	World.Conflict.Plot.TavernBlowsPerMillion = 10000;
	AdvanceSimTo(World, World.Now + SimTime::Day);
	const int64 Money = MoneyWithoutMint(World);
	int32 Alive = 0;
	for (int32 y = 0; y < 20; ++y)
	{
		if (y % 4 == 1)                                          // un depart force : la bourse de l'exile sort du village
		{
			for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= 20 && R.GetAgeYears(World.Now) < 45 && BanishNpc(World, R.Identity.Id, false)) { break; } }
		}
		AdvanceSimTo(World, World.Now + SimTime::Year);
		FString Error;
		const bool bOk = CheckSimInvariants(World, Error);
		TestTrue(FString::Printf(TEXT("annee %d : registre exact %s"), y, *Error), bOk);
		TestEqual(FString::Printf(TEXT("annee %d : argent constant"), y), MoneyWithoutMint(World), Money);
	}
	for (const FNpcRecord& R : World.Population) { Alive += IsSimulatedNpc(R) ? 1 : 0; }
	const FJusticeStats& J = World.JusticeStats;
	AddInfo(FString::Printf(TEXT("%d vivants ; %lld affaires, %lld amendes, %lld pots-de-vin, %lld chantages ; %lld deniers partis avec les absents"), Alive, (long long)J.Opened, (long long)J.FinesPaid, (long long)J.Bribes, (long long)J.Blackmails, (long long)World.MoneyAway));
	TestTrue(TEXT("il s'est passe quelque chose"), J.Opened > 0 && J.FinesPaid > 0 && Alive > 50);
	return true;
}

#endif
