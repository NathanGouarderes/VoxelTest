#include "Misc/AutomationTest.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Sim/SimWorld.h"
#include "Sim/SimDailyLife.h"
#include "Sim/SimCalendar.h"
#include "Sim/SimCountry.h"
#include "Sim/SimCraft.h"
#include "Sim/SimHealth.h"
#include "Sim/SimMarket.h"
#include "Sim/SimInjury.h"
#include "Sim/SimOutlaw.h"
#include "Sim/SimRealm.h"

#if WITH_DEV_AUTOMATION_TESTS

// Phase 10D : les villes, les voyages, les aventuriers. Noms prefixes "JnT".
namespace
{
	void JnTWorld(FSimWorld& World, uint64 Seed, int32 Households = 80, int32 Towns = 6, TFunction<void(FSimWorldConfig&)> Tune = nullptr)
	{
		FPopulationGenParams P;
		P.WorldSeed = Seed; P.TownId = 10; P.Culture.Value = 1; P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
		FSimWorldConfig Config;
		Config.Catalog = LoadDefaultSimCatalog();
		Config.DailyLife.bUseUtility = true;
		Config.TownSeeds = MakeTestTowns(Seed, FIntPoint(Config.Town.OriginMeters.X, Config.Town.OriginMeters.Y), Towns);
		if (Tune) { Tune(Config); }
		CreateSimWorld(World, P, FSimRules(), Households, Config);
		EnableDailyLife(World);
	}
	bool JnTOk(FAutomationTestBase& T, const FSimWorld& World)
	{
		FString Error;
		const bool bOk = CheckSimInvariants(World, Error);
		T.TestTrue(FString::Printf(TEXT("monde coherent %s"), *Error), bOk);
		return bOk;
	}
	FNpcId JnTJob(FSimWorld& World, const TCHAR* Name, int32 MinAge = 20)
	{
		const FSimJobDef* Job = World.Jobs.FindByPredicate([Name](const FSimJobDef& J) { return J.Name == Name; });
		for (FNpcRecord& R : World.Population)
		{
			if (!Job || !IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < MinAge || R.GetAgeYears(World.Now) > 45 || FindJourney(World, R.Identity.Id) || FindAdventurer(World, R.Identity.Id)) { continue; }
			R.State.Job = Job->Id;
			return R.Identity.Id;
		}
		return FNpcId();
	}
	class FJnTSite : public IAdventureSite                         // un faux donjon : l'interface suffit
	{
	public:
		virtual FIntPoint EntranceMeters() const override { return FIntPoint(300, 400); }
		virtual int32 Danger() const override { return 600; }
		virtual int64 TreasureLeft() const override { return 50000; }
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FJnTPureTest, "VoxelSim.Trips.TripPositionIsPure", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FJnTPureTest::RunTest(const FString&)
{
	const FJourneyRules Rules;
	const TArray<FIntPoint> Road = { FIntPoint(0, 0), FIntPoint(3000, 4000), FIntPoint(3000, 45000) };   // 5 km puis 41 km
	const FSimTime Depart = 6 * 3600, Arrive = Depart + SimTime::Day + 7 * 3600;
	TestTrue(TEXT("au premier coude"), PointOnRoad(Road, 5000) == FIntPoint(3000, 4000));
	TestTrue(TEXT("au milieu du premier troncon"), PointOnRoad(Road, 2500) == FIntPoint(1500, 2000));
	TestTrue(TEXT("jamais plus loin que la ville"), PointOnRoad(Road, 999999) == FIntPoint(3000, 45000));
	int32 Before = 0;
	for (FSimTime T = 0; T < 3 * SimTime::Day; T += 600)
	{
		const int32 M = JourneyMeters(Rules, Depart, Arrive, 46000, T);
		if (M < Before || M > 46000 || M != JourneyMeters(Rules, Depart, Arrive, 46000, T)) { AddError(FString::Printf(TEXT("minute %lld : %d m apres %d"), (long long)(T / 60), M, Before)); return false; }
		const int32 Hour = (int32)(T % SimTime::Day / 3600);
		if ((Hour >= 19 || Hour < 6) && T > 600) { TestEqual(TEXT("la nuit, elle ne bouge pas"), M, JourneyMeters(Rules, Depart, Arrive, 46000, T - 600)); }
		Before = M;
	}
	TestEqual(TEXT("elle arrive"), Before, 46000);

	// Le monde ne garde rien : lire la position ne change rien, et deux lectures sont egales.
	FSimWorld World;
	JnTWorld(World, 2401);
	const FNpcId Man = JnTJob(World, TEXT("Merchant"));
	if (!TestTrue(TEXT("il part"), SendWalker(World, Man, World.Towns[0].Id))) { return false; }
	const FSimJourney& J = *FindJourney(World, Man);
	const FSimTime Noon = J.Depart + 5 * 3600;
	TestTrue(TEXT("deux lectures, un seul endroit"), JourneyPosition(World, J, Noon) == JourneyPosition(World, J, Noon));
	TestTrue(TEXT("il est sorti du village"), JourneyPosition(World, J, Noon) != JourneyPosition(World, J, J.Depart));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FJnTTradeTest, "VoxelSim.Trips.MerchantsTrade", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FJnTTradeTest::RunTest(const FString&)
{
	FSimWorld World;
	JnTWorld(World, 2402, 100);
	const int64 Money = MoneyOfAllWorlds(World);
	for (int32 m = 0; m < 24; ++m)
	{
		AdvanceSimTo(World, World.Now + 30 * SimTime::Day);
		if (!JnTOk(*this, World)) { return false; }
		TestEqual(FString::Printf(TEXT("mois %d : l'argent, villes comprises"), m), MoneyOfAllWorlds(World), Money);
	}
	AddInfo(DescribeTowns(World));
	AddInfo(DescribeJourneys(World));
	AddInfo(DescribeAdventure(World));
	const FJourneyStats& S = World.JourneyStats;
	TestTrue(TEXT("des marchands sont partis"), S.Left > 0);
	TestTrue(TEXT("et rentres"), S.Returned > 0 && S.Returned <= S.Left);
	TestTrue(TEXT("ils ont vendu la-bas"), S.OutKg > 0);
	TestTrue(TEXT("et rapporte quelque chose"), S.BackKg > 0);
	TestTrue(TEXT("les villes ne meurent pas de faim"), !World.Towns.ContainsByPredicate([](const FSimTown& T) { return T.People <= 0; }));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FJnTSaveTest, "VoxelSim.Trips.SaveOnTheRoad", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FJnTSaveTest::RunTest(const FString&)
{
	FSimWorld World;
	JnTWorld(World, 2403);
	const FNpcId Man = JnTJob(World, TEXT("Merchant"));
	if (!TestTrue(TEXT("il part"), SendWalker(World, Man, World.Towns[0].Id))) { return false; }
	AdvanceSimTo(World, FindJourney(World, Man)->Depart + 3 * 3600);   // au milieu de la route
	if (!TestTrue(TEXT("il est en route"), IsTravelling(World, Man))) { return false; }
	TArray<uint8> Bytes, A, B;
	{ FMemoryWriter Writer(Bytes, true); SerializeSimWorld(Writer, World); }
	FSimWorld Again;
	JnTWorld(Again, 2403);
	{ FMemoryReader Reader(Bytes, true); if (!TestTrue(TEXT("relue"), SerializeSimWorld(Reader, Again))) { return false; } }
	TestTrue(TEXT("au meme endroit"), IsTravelling(Again, Man) && JourneyPosition(Again, *FindJourney(Again, Man), Again.Now) == JourneyPosition(World, *FindJourney(World, Man), World.Now));
	AdvanceSimTo(World, World.Now + 40 * SimTime::Day);
	AdvanceSimTo(Again, Again.Now + 40 * SimTime::Day);
	{ FMemoryWriter Writer(A, true); SerializeSimWorld(Writer, World); }
	{ FMemoryWriter Writer(B, true); SerializeSimWorld(Writer, Again); }
	TestTrue(TEXT("quarante jours plus tard, le meme monde a l'octet pres"), A == B);
	return JnTOk(*this, Again);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FJnTSickTest, "VoxelSim.Trips.EpidemicRateUnchanged", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FJnTSickTest::RunTest(const FString&)
{
	// La meme graine, les memes jours : chaque date tiree par la phase 8 doit se retrouver, ni plus ni moins.
	FSimWorld With, Without;
	JnTWorld(With, 2404, 40);
	JnTWorld(Without, 2404, 40, 0);
	int32 Drawn = 0, Seen = 0, Late = 0;
	for (int32 d = 0; d < 30 * SimCalendar::DaysPerYear; ++d)
	{
		With.Now += SimTime::Day;                                  // sans vivre la journee : seul le tirage nous interesse
		Without.Now += SimTime::Day;
		const int32 Waits = With.SickWaits.Num();
		const int64 Lost = With.JourneyStats.SickLost, Brought = With.JourneyStats.SickBrought;
		const int32 Outbreaks = Without.HealthStats.Outbreaks.Num();
		HealthVillageDay(With);
		HealthVillageDay(Without);
		Without.Illnesses.Empty();
		Without.Immunities.Empty();
		Seen += Without.HealthStats.Outbreaks.Num() - Outbreaks;
		Drawn += With.SickWaits.Num() - Waits + (int32)(With.JourneyStats.SickLost - Lost) + (int32)(With.JourneyStats.SickBrought - Brought);
		for (const FSimSickWait& W : With.SickWaits) { Late = FMath::Max(Late, (int32)(With.Now / SimTime::Day) - W.Day); }
	}
	AddInfo(FString::Printf(TEXT("30 ans : %d maladies tirees avec les voyages, %d sans"), Drawn, Seen));
	TestTrue(TEXT("il y a eu des tirages"), Seen > 3);
	TestEqual(TEXT("la frequence de la phase 8 n'a pas change"), Drawn, Seen);
	TestTrue(TEXT("aucune n'attend plus de soixante jours"), Late <= With.JourneyRules.SickWaitDays);
	TestEqual(TEXT("sans voyageur, personne ne l'apporte"), (int32)With.JourneyStats.SickBrought, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FJnTOffTest, "VoxelSim.Trips.NoTownNoTrip", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FJnTOffTest::RunTest(const FString&)
{
	FSimWorld World;
	JnTWorld(World, 2405, 40, 0);
	AdvanceSimTo(World, World.Now + 120 * SimTime::Day);
	TestTrue(TEXT("aucune ville : ni voyage, ni prix cru, ni aventurier"), World.Towns.Num() == 0 && World.Journeys.Num() == 0 && World.PriceBeliefs.Num() == 0 && World.Adventurers.Num() == 0 && World.SickWaits.Num() == 0);
	TestFalse(TEXT("aucune charrette"), World.Locations.ContainsByPredicate([](const FSimLocation& L) { return L.Kind == ELocationKind::Cart; }));
	return JnTOk(*this, World);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FJnTAdventureTest, "VoxelSim.Trips.Adventurers", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FJnTAdventureTest::RunTest(const FString&)
{
	FSimWorld World;
	JnTWorld(World, 2406, 100, 6, [](FSimWorldConfig& C) { C.Adventure.JoinPerMille = 0; });   // personne ne s'engage de lui-meme : l'essai choisit
	const int64 Money = MoneyOfAllWorlds(World);
	const FJobId Labourer = World.Jobs[LabourerJob(World)].Id;
	int32 Children = 0, Joined = 0;
	TArray<FNpcId> All;
	for (const FNpcRecord& R : World.Population) { All.Add(R.Identity.Id); }
	for (const FNpcId Id : All)
	{
		FNpcRecord* R = World.FindNpc(Id);
		const int32 Age = R->GetAgeYears(World.Now);
		if (Age < 18) { Children += BecomeAdventurer(World, Id) ? 1 : 0; continue; }
		if (Joined >= 4) { continue; }
		const FJobId Old = R->State.Job;
		R->State.Job = Labourer;
		if (BecomeAdventurer(World, Id)) { ++Joined; } else { R->State.Job = Old; }
	}
	TestEqual(TEXT("aucun enfant"), Children, 0);
	if (!TestTrue(TEXT("des adultes sans terre s'engagent"), Joined >= 2)) { return false; }
	const uint32 OneGroup = World.Adventurers[0].Npc.Value;
	AddGroup(World, OneGroup, EGroupKind::Adventurers, World.Adventurers[0].Npc, FLocationId());
	for (const FSimAdventurer& A : World.Adventurers)
	{
		const uint32 Was = GroupOf(World, A.Npc, EGroupKind::Adventurers);
		if (Was != OneGroup) { LeaveGroup(World, A.Npc, Was); JoinGroup(World, A.Npc, OneGroup); }
	}

	// Une lettre : payee en deux fois, portee pour de vrai sur la route.
	World.Adventure.LettersPerMille = 1000;
	AdvanceSimTo(World, World.Now + 90 * SimTime::Day);
	AddInfo(DescribeAdventure(World));
	TestTrue(TEXT("des lettres confiees"), World.AdventureStats.Offered[(int32)EContract::Letter] > 0);
	TestTrue(TEXT("et portees"), World.AdventureStats.Kept[(int32)EContract::Letter] > 0);
	TestTrue(TEXT("contre de l'argent"), World.AdventureStats.Paid > 0);
	TestEqual(TEXT("aucun denier cree, caisse de la guilde comprise"), MoneyOfAllWorlds(World), Money);

	const FJnTSite Site;
	TestEqual(TEXT("un donjon, plus tard : sa distance"), Site.DistanceM(FIntPoint::ZeroValue), 500);
	return JnTOk(*this, World);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FJnTGuildTest, "VoxelSim.Trips.GuildNeedsTwenty", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FJnTGuildTest::RunTest(const FString&)
{
	for (int32 Case = 0; Case < 3; ++Case)                         // le pays refuse ; trop peu ; assez
	{
		FSimWorld World;
		JnTWorld(World, 2407, 40, 6, [Case](FSimWorldConfig& C)
		{
			TSharedPtr<FCountryBook> Book = MakeShared<FCountryBook>();
			FCountryDef One;
			One.Id = TEXT("Un"); One.Name = TEXT("Un");
			One.bAdventurerGuild = Case > 0;
			Book->List.Add(One);
			C.Countries = Book;
		});
		for (FSimTown& T : World.Towns) { T.Country = World.Country; }
		World.Adventure.GuildFrom = Case == 1 ? MAX_int32 : 1;
		AdvanceSimTo(World, World.Now + 15 * SimTime::Day);
		TestEqual(FString::Printf(TEXT("cas %d : une guilde ?"), Case), !World.Guild.Country.IsNone(), Case == 2);
		if (!JnTOk(*this, World)) { return false; }
	}
	TestEqual(TEXT("vingt, comme demande"), FAdventureRules().GuildFrom, 20);
	return true;
}

// Les camps de la phase 9 sont rares : cet essai en met un au bord de la route. Sinon, la regle ne tournerait jamais.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FJnTCampTest, "VoxelSim.Trips.CampOnTheRoad", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FJnTCampTest::RunTest(const FString&)
{
	FJourneyStats All;
	int32 Bands = 0;
	for (uint64 Seed = 2601; Seed < 2605; ++Seed)
	{
		FSimWorld World;
		JnTWorld(World, Seed, 80, 1);                              // une seule ville : une seule route
		for (int32 k = 0; k < 3; ++k) { JnTJob(World, TEXT("Merchant")); }
		AdvanceSimTo(World, World.Now + 30 * SimTime::Day);
		const int64 Money = MoneyOfAllWorlds(World);
		TArray<FNpcId> Men;
		for (const FNpcRecord& R : World.Population)
		{
			if (Men.Num() < 8 && IsSimulatedNpc(R) && R.Identity.Sex == ENpcSex::Male && R.GetAgeYears(World.Now) >= 20 && R.GetAgeYears(World.Now) <= 45 && !FindJourney(World, R.Identity.Id) && !FindAdventurer(World, R.Identity.Id) && !IsBedridden(World, R.Identity.Id) && !World.Jobs.ContainsByPredicate([&R](const FSimJobDef& J) { return J.Id == R.State.Job && J.Name == TEXT("Merchant"); })) { Men.Add(R.Identity.Id); }
		}
		for (const FNpcId Id : Men) { BanishNpc(World, Id, false); }
		const FIntPoint Spot = PointOnRoad(World.Towns[0].Road, 1500);
		int32 Band = 0;
		for (FSimLocation& L : World.Locations) { if (L.Kind == ELocationKind::Camp) { L.PositionMeters.X = Spot.X + 50; L.PositionMeters.Y = Spot.Y; } }
		for (const FSimOutlaw& O : World.Outlaws) { Band += O.Camp.IsValid() ? 1 : 0; }
		Bands += Band;
		AdvanceSimTo(World, World.Now + 200 * SimTime::Day);
		if (!JnTOk(*this, World)) { return false; }
		TestEqual(TEXT("le butin change de mains, il ne disparait pas"), MoneyOfAllWorlds(World), Money);
		const FJourneyStats& S = World.JourneyStats;
		All.Ambushes += S.Ambushes; All.LetPass += S.LetPass; All.Paid += S.Paid; All.Fought += S.Fought; All.Escaped += S.Escaped; All.Robbed += S.Robbed;
		AddInfo(FString::Printf(TEXT("graine %llu : bande de %d ; %s"), Seed, Band, *S.RobStory));
	}
	AddInfo(FString::Printf(TEXT("croises %lld, laisse passer %lld, paye %lld, battu %lld, echappe %lld, depouille %lld"), (long long)All.Ambushes, (long long)All.LetPass, (long long)All.Paid, (long long)All.Fought, (long long)All.Escaped, (long long)All.Robbed));
	TestTrue(TEXT("des bandes se sont formees"), Bands > 0);
	TestTrue(TEXT("elles voient passer des marchands"), All.Ambushes > 0);
	TestTrue(TEXT("elles attaquent quelquefois, pas toujours"), All.Paid + All.Fought > 0 && All.LetPass > 0);
	TestEqual(TEXT("chaque rencontre a une fin"), All.LetPass + All.Paid + All.Fought, All.Ambushes);
	TestEqual(TEXT("chaque combat aussi"), All.Escaped + All.Robbed, All.Fought);
	return true;
}

#endif
