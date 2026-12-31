#include "Misc/AutomationTest.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Sim/SimCalendar.h"
#include "Sim/SimWorld.h"
#include "Sim/SimDailyLife.h"
#include "Sim/SimInjury.h"
#include "Sim/SimTown.h"

#if WITH_DEV_AUTOMATION_TESTS

// Phase 12B, cote village : ce que la chute d'un batiment fait aux gens. Noms prefixes "FalTest".
namespace
{
	void FalTestWorld(FSimWorld& World, uint64 Seed, bool bOn = true)
	{
		FPopulationGenParams P;
		P.WorldSeed = Seed; P.TownId = 12; P.Culture.Value = 1; P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
		FSimWorldConfig Config;
		Config.Catalog = LoadDefaultSimCatalog();
		Config.DailyLife.bUseUtility = true;
		Config.TownSeeds = MakeTestTowns(Seed, FIntPoint(Config.Town.OriginMeters.X, Config.Town.OriginMeters.Y), 8);
		Config.Realm.bCourts = false;
		Config.Disaster.bEnabled = bOn;
		CreateSimWorld(World, P, FSimRules(), 143, Config);
		EnableDailyLife(World);
		AdvanceSimTo(World, World.Now + 5 * SimTime::Day);
	}
	void FalTestHour(FSimWorld& World, int32 Hour) { AdvanceSimTo(World, NextTimeOfDay(World.Now, Hour * SimTime::Hour)); }
	TArray<uint8> FalTestSave(const FSimWorld& World) { TArray<uint8> Out; FMemoryWriter W(Out, true); SerializeSimWorld(W, const_cast<FSimWorld&>(World)); return Out; }
	bool FalTestOk(FAutomationTestBase& T, const FSimWorld& World, const TCHAR* When)
	{
		FString Error;
		const bool bOk = CheckSimInvariants(World, Error);
		return T.TestTrue(FString::Printf(TEXT("%s : monde coherent %s"), When, *Error), bOk);
	}
	/** Les premieres maisons habitees. */
	TArray<FLocationId> FalTestHouses(const FSimWorld& World, int32 Max)
	{
		TArray<FLocationId> Out;
		for (const FSimLocation& L : World.Locations) { if (L.Kind == ELocationKind::House && L.Mouths > 0 && Out.Num() < Max) { Out.Add(L.Id); } }
		return Out;
	}
	FSimFallen FalTestFall(FLocationId Place, int32 Under, int32 DepthCm, int32 Warn = 0)
	{
		FSimFallen F;
		F.Place = Place;
		F.Missing = 900;
		F.bFell = 1;
		F.Floors = 2;
		F.WarnSeconds = (uint8)Warn;
		for (int32 k = 0; k < 4; ++k) { F.Under[k] = (int16)Under; F.DepthCm[k] = (int16)DepthCm; }
		return F;
	}
	int32 FalTestAlive(const FSimWorld& World) { int32 N = 0; for (const FNpcRecord& R : World.Population) { N += IsSimulatedNpc(R) ? 1 : 0; } return N; }
}

#define FAL_TEST(Class, Name) IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "VoxelSim.Disaster." Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

FAL_TEST(FFalTestStates, "CollapseStates")
bool FFalTestStates::RunTest(const FString&)
{
	const FDisasterRules X;
	TestTrue(TEXT("bien tenu, toit ferme : rien"), StateFromVoxels(X, 5000, 0) == EBuildState::Intact);
	TestTrue(TEXT("juste a la limite : rien"), StateFromVoxels(X, X.DangerousMargin, 0) == EBuildState::Intact);
	TestTrue(TEXT("a peine tenu : dangereux"), StateFromVoxels(X, X.DangerousMargin - 1, 0) == EBuildState::Dangerous);
	TestTrue(TEXT("toit ouvert : inhabitable"), StateFromVoxels(X, 5000, X.RoofOpenFrom) == EBuildState::Uninhabitable);
	TestTrue(TEXT("les deux : le pire des deux"), StateFromVoxels(X, 1000, X.RoofOpenFrom) == EBuildState::Uninhabitable);
	return true;
}

FAL_TEST(FFalTestOrder, "CollapseOrderFree")
bool FFalTestOrder::RunTest(const FString&)
{
	TArray<uint8> Saves[2];
	for (int32 Way = 0; Way < 2; ++Way)
	{
		FSimWorld World;
		FalTestWorld(World, 7601);
		FalTestHour(World, 23);
		TArray<FSimFallen> Falls;
		for (const FLocationId Id : FalTestHouses(World, 12)) { Falls.Add(FalTestFall(Id, 600, 150, Id.Value % 3 == 0 ? 4 : 0)); }
		if (Way == 1) { Algo::Reverse(Falls); }
		const FAttackResult R = ApplyCollapse(World, Falls, FNpcId(), true);
		TestTrue(TEXT("l'essai a bien enseveli du monde"), R.Buried > 0);
		AdvanceSimTo(World, World.Now + 20 * SimTime::Day);
		Saves[Way] = FalTestSave(World);
	}
	TestTrue(TEXT("douze chutes, dans un sens ou dans l'autre : le meme village vingt jours plus tard"), Saves[0] == Saves[1]);
	return true;
}

FAL_TEST(FFalTestUnder, "CollapseWhoIsUnder")
bool FFalTestUnder::RunTest(const FString&)
{
	// Rien n'est tombe : l'etat change, personne n'est touche.
	FSimWorld World;
	FalTestWorld(World, 7602);
	FalTestHour(World, 23);
	const TArray<FLocationId> Houses = FalTestHouses(World, 10);
	const int32 Before = FalTestAlive(World);
	TArray<FSimFallen> Falls;
	for (const FLocationId Id : Houses) { Falls.Add(FalTestFall(Id, 1000, 100)); Falls.Last().bFell = 0; }
	FAttackResult R = ApplyCollapse(World, Falls, FNpcId(), false);
	TestEqual(TEXT("rien n'est tombe : personne dessous"), R.Buried + R.Dead, 0);
	TestEqual(TEXT("ni mort"), FalTestAlive(World), Before);

	// Aucun gravat la ou ils sont : personne non plus.
	FSimWorld Dry;
	FalTestWorld(Dry, 7602);
	FalTestHour(Dry, 23);
	for (FSimFallen& F : Falls) { F.bFell = 1; for (int32 k = 0; k < 4; ++k) { F.Under[k] = 0; } }
	R = ApplyCollapse(Dry, Falls, FNpcId(), false);
	TestEqual(TEXT("tombe a cote : personne dessous"), R.Buried + R.Dead, 0);

	// Tout est couvert : tous ceux qui dorment la sont dessous. Plus c'est haut, plus on en meurt.
	int32 Dead[2] = {}, All[2] = {};
	for (int32 Way = 0; Way < 2; ++Way)
	{
		FSimWorld Full;
		FalTestWorld(Full, 7602);
		FalTestHour(Full, 23);
		TArray<FSimFallen> F2;
		for (const FLocationId Id : FalTestHouses(Full, 60)) { F2.Add(FalTestFall(Id, 1000, Way == 0 ? 40 : 300)); }
		R = ApplyCollapse(Full, F2, FNpcId(), false);
		Dead[Way] = R.Dead;
		All[Way] = R.Dead + R.Buried;
		TestEqual(TEXT("chacun est mort ou enseveli, jamais les deux ni aucun"), Full.BuriedPeople.Num(), All[Way]);
		FalTestOk(*this, Full, TEXT("soixante maisons"));
	}
	TestEqual(TEXT("les memes gens dessous dans les deux cas"), All[0], All[1]);
	TestTrue(FString::Printf(TEXT("40 cm : %d morts net sur %d ; 300 cm : %d"), Dead[0], All[0], Dead[1]), Dead[1] > Dead[0] && Dead[1] < All[1]);
	return true;
}

FAL_TEST(FFalTestWarn, "CrackingLetsSomeOut")
bool FFalTestWarn::RunTest(const FString&)
{
	int32 Out[2] = {}, Asleep = 0;
	for (int32 Way = 0; Way < 2; ++Way)
	{
		FSimWorld World;
		FalTestWorld(World, 7603);
		FalTestHour(World, Way == 0 ? 19 : 2);                    // a table, puis au lit
		TArray<FSimFallen> Falls;
		for (const FLocationId Id : FalTestHouses(World, 80)) { Falls.Add(FalTestFall(Id, 1000, 120, 6)); }
		const FAttackResult R = ApplyCollapse(World, Falls, FNpcId(), false);
		Out[Way] = World.DisasterStats.GotOut;
		if (Way == 0) { TestTrue(FString::Printf(TEXT("eveilles : %d sortis, %d dessous"), Out[0], R.Buried + R.Dead), Out[0] > 0 && R.Buried + R.Dead > 0); }
		else { for (const FNpcRecord& N : World.Population) { Asleep += IsSimulatedNpc(N) && N.State.Activity.Type == ENpcActivity::Sleep ? 1 : 0; } }
	}
	TestTrue(FString::Printf(TEXT("la nuit, presque personne n'entend craquer : %d sortis"), Out[1]), Out[1] < Out[0]);
	return true;
}

FAL_TEST(FFalTestRain, "RainFinishesWeakHouses")
bool FFalTestRain::RunTest(const FString&)
{
	for (const bool bVoxels : { false, true })
	{
		FSimWorld World;
		FalTestWorld(World, 7604);
		World.Disaster.bVoxelsTell = bVoxels;
		World.Disaster.YieldPerMille = 100;                        // dix fois plus vite : l'essai dure moins longtemps
		TArray<FSimFallen> Weak;
		for (const FLocationId Id : FalTestHouses(World, 40)) { FSimFallen& F = Weak.AddDefaulted_GetRef(); F.Place = Id; F.Missing = 100; F.Margin = 1200; }
		ApplyCollapse(World, Weak, FNpcId(), false);
		int32 Dangerous = 0;
		for (const FSimBuildState& B : World.BuildStates) { Dangerous += B.State == (uint8)EBuildState::Dangerous; }
		TestEqual(TEXT("quarante maisons a peine tenues"), Dangerous, 40);
		AdvanceSimTo(World, World.Now + 15 * SimTime::Day);
		if (bVoxels) { TestEqual(TEXT("avec des voxels : on demande, on n'invente pas"), World.YieldAsked.Num() > 0, World.DisasterStats.Yielded > 0); TestEqual(TEXT("et personne n'est enseveli d'avance"), World.DisasterStats.Buried + World.DisasterStats.Dead, 0); }
		TestTrue(FString::Printf(TEXT("%s : %d ont cede"), bVoxels ? TEXT("voxels") : TEXT("sans voxels"), World.DisasterStats.Yielded), World.DisasterStats.Yielded > 0);
		FalTestOk(*this, World, TEXT("apres la pluie"));
	}
	return true;
}

FAL_TEST(FFalTestSave, "SaveLoadInCollapse")
bool FFalTestSave::RunTest(const FString&)
{
	FSimWorld World, Back;
	FalTestWorld(World, 7605);
	FalTestHour(World, 22);
	TArray<FSimFallen> Falls;
	for (const FLocationId Id : FalTestHouses(World, 15)) { Falls.Add(FalTestFall(Id, 700, 160, 3)); }
	ApplyCollapse(World, Falls, FNpcId(), true);
	TestTrue(TEXT("des gens dessous, et des gens qui n'ont pas encore choisi"), World.BuriedPeople.Num() > 0 && World.PendingReactions.Num() > 0);
	const TArray<uint8> Mid = FalTestSave(World);
	FalTestWorld(Back, 7605);
	{ FMemoryReader R(Mid, true); if (!TestTrue(TEXT("charger"), SerializeSimWorld(R, Back))) { return false; } }
	TestTrue(TEXT("relu, c'est le meme"), Mid == FalTestSave(Back));
	AdvanceSimTo(World, World.Now + 40 * SimTime::Day);
	AdvanceSimTo(Back, Back.Now + 40 * SimTime::Day);
	TestTrue(TEXT("quarante jours plus tard aussi"), FalTestSave(World) == FalTestSave(Back));
	return FalTestOk(*this, World, TEXT("apres"));
}

FAL_TEST(FFalTestChild, "CollapseChildHasNoWound")
bool FFalTestChild::RunTest(const FString&)
{
	FSimWorld World;
	FalTestWorld(World, 7606);
	FalTestHour(World, 23);
	TArray<FSimFallen> Falls;
	for (const FLocationId Id : FalTestHouses(World, 143)) { Falls.Add(FalTestFall(Id, 1000, 300)); }
	ApplyCollapse(World, Falls, FNpcId(), false);
	int32 Children = 0;
	for (const FNpcRecord& R : World.Population)
	{
		if (R.State.bAlive || R.State.DeathTime != World.Now || R.GetAgeYears(R.State.DeathTime) >= 16) { continue; }
		++Children;
		TestFalse(TEXT("un enfant mort n'a aucune blessure"), World.Injuries.ContainsByPredicate([&R](const FSimInjury& I) { return I.Npc == R.Identity.Id; }));
	}
	TestTrue(TEXT("l'essai a bien vu ce cas"), Children > 0);
	return FalTestOk(*this, World, TEXT("apres"));
}

FAL_TEST(FFalTestOff, "CollapseOffChangesNothing")
bool FFalTestOff::RunTest(const FString&)
{
	FSimWorld World;
	FalTestWorld(World, 7607, false);
	const TArray<uint8> Before = FalTestSave(World);
	TArray<FSimFallen> Falls;
	for (const FLocationId Id : FalTestHouses(World, 10)) { Falls.Add(FalTestFall(Id, 1000, 200)); }
	ApplyCollapse(World, Falls, FNpcId(), true);
	TestTrue(TEXT("partie coupee : pas un octet"), Before == FalTestSave(World));
	return true;
}

FAL_TEST(FFalTestDoor, "AttackLeavesTheFallToVoxels")
bool FFalTestDoor::RunTest(const FString&)
{
	// Avec des voxels, l'attaque tue ce qu'elle touche, et n'ensevelit personne : la chute le dira, une seule fois.
	int32 Buried[2] = {}, Dead[2] = {};
	for (int32 Way = 0; Way < 2; ++Way)
	{
		FSimWorld World;
		FalTestWorld(World, 7608);
		FalTestHour(World, 23);
		const FSimLocation& L = World.Locations[(int32)FalTestHouses(World, 30).Last().Value - 1];
		FSimAttack A;
		A.CenterCm = FInt64Vector((int64)L.PositionMeters.X * 100, (int64)L.PositionMeters.Y * 100, (int64)L.PositionMeters.Z * 100 + 100);
		A.RadiusCm = 2500;
		if (Way == 1) { A.Flags = AttackFlag::Collapses; }
		const FAttackResult R = ApplyAttack(World, A);
		Buried[Way] = R.Buried;
		Dead[Way] = R.Dead;
	}
	TestTrue(TEXT("sans voxels, l'attaque ensevelit"), Buried[0] > 0);
	TestEqual(TEXT("avec, elle attend la chute"), Buried[1], 0);
	TestTrue(TEXT("les victimes directes restent"), Dead[1] > 0);
	return true;
}

#endif
