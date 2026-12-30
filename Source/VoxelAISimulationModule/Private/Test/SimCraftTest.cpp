#include "Misc/AutomationTest.h"
#include "Sim/SimWorld.h"
#include "Sim/SimCalendar.h"
#include "Sim/SimFamily.h"
#include "Sim/SimHealth.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

#if WITH_DEV_AUTOMATION_TESTS

// Phase 10A : besoins, betes, savoir-faire, qualite, changements de metier, ateliers. Noms prefixes "CrfTest".
namespace
{
	void CrfTestWorld(FSimWorld& World, uint64 Seed, int32 Homes, bool bCraft = true)
	{
		FPopulationGenParams P;
		P.WorldSeed = Seed;
		P.TownId = 10;
		P.Culture.Value = 1;
		P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
		FSimWorldConfig Config;
		Config.Catalog = LoadDefaultSimCatalog();
		Config.DailyLife.bUseUtility = true;
		Config.Craft.bEnabled = bCraft;
		CreateSimWorld(World, P, FSimRules(), Homes, Config);
		EnableDailyLife(World);
	}

	void CrfTestSave(FSimWorld& World, TArray<uint8>& Bytes)
	{
		FMemoryWriter Ar(Bytes, true);
		SerializeSimWorld(Ar, World);
	}

	int64 CrfTestBeasts(const FSimWorld& World)
	{
		int64 N = 0;
		for (const FSimLocation& L : World.Locations) { for (const FSimStockLine& S : L.Stock) { N += BeastOf(World, S.GoodIndex) != INDEX_NONE ? S.Quantity : 0; } }
		return N;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimCraftSpeedTest, "VoxelSim.Craft.Speed", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimCraftSpeedTest::RunTest(const FString&)
{
	// Le tableau du brief, section 6.1.
	const FTradeRules T;
	const int32 Years[] = { 0, 1, 5, 10, 20, 30 }, Want[] = { 1000, 1025, 1075, 1100, 1120, 1128 };
	for (int32 i = 0; i < 6; ++i) { TestEqual(*FString::Printf(TEXT("%d ans"), Years[i]), TradeSpeed(T, (int64)Years[i] * T.MinutesPerYear, false), Want[i]); }
	// Venu sur le tard : 700, 800 au bout d'un an, 1000 au bout de trois.
	TestEqual(TEXT("tard, premier jour"), TradeSpeed(T, 0, true), 700);
	TestEqual(TEXT("tard, un an"), TradeSpeed(T, T.MinutesPerYear, true), 800);
	TestEqual(TEXT("tard, trois ans"), TradeSpeed(T, 3 * (int64)T.MinutesPerYear, true), 1000);
	int32 Last = 0;
	for (int64 M = 0; M < 40 * (int64)T.MinutesPerYear; M += 20000)
	{
		const int32 S = TradeSpeed(T, M, true);
		if (S < Last || S > 1150) { AddError(TEXT("la vitesse ne monte pas toujours, ou depasse le plafond")); break; }
		Last = S;
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimCraftQualityTest, "VoxelSim.Craft.Quality", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimCraftQualityTest::RunTest(const FString&)
{
	FSimWorld World;
	CrfTestWorld(World, 1001, 20);
	const FTradeRules& T = World.Trade;
	TestTrue(TEXT("mauvais"), QualityFromNote(T, T.PoorBelow - 1) == EQuality::Poor);
	TestTrue(TEXT("ordinaire"), QualityFromNote(T, T.PoorBelow) == EQuality::Common && QualityFromNote(T, T.GoodFrom - 1) == EQuality::Common);
	TestTrue(TEXT("bon"), QualityFromNote(T, T.GoodFrom) == EQuality::Good);
	TestTrue(TEXT("excellent"), QualityFromNote(T, T.ExcellentFrom) == EQuality::Excellent);

	const FGoodIndex Axe = World.Catalog->FindGood(TEXT("Hache"));
	if (!TestTrue(TEXT("la hache existe"), Axe.IsValid())) { return false; }
	FSimLocation& Shop = *SimStock::Find(World, FindWorkplace(World, World.Jobs[2].Id));
	FSimLocation& Home = *SimStock::Find(World, World.Population[0].State.Home);
	SimStock::Take(Shop, Axe, 1000000);
	SimStock::Take(Home, Axe, 1000000);
	const int32 Lines = Shop.Stock.Num();
	SimStock::ProduceMade(World, Shop, Axe, 1, (uint8)EQuality::Common);
	SimStock::ProduceMade(World, Shop, Axe, 1, (uint8)EQuality::Excellent);
	SimStock::ProduceMade(World, Shop, Axe, 1, (uint8)EQuality::Excellent);
	TestEqual(TEXT("deux qualites, deux lignes"), Shop.Stock.Num(), Lines + 2);
	TestEqual(TEXT("prix moyen des deux premieres"), QualityPricePerMille(World, Shop, Axe, 2), (1000 + 2200) / 2);
	const FSimStockLine& Best = Shop.Stock.Last();
	TestEqual(TEXT("une excellente hache dure 1,7 fois plus"), Best.Durability, World.Catalog->Good(Axe).MaxDurability * 1700 / 1000);
	TestEqual(TEXT("tout part"), SimStock::Move(World, Shop, Home, Axe, 3), 3);
	int32 Excellent = 0;
	for (const FSimStockLine& L : Home.Stock) { Excellent += L.GoodIndex == Axe && L.Quality == (uint8)EQuality::Excellent ? L.Quantity : 0; }
	TestEqual(TEXT("la qualite voyage avec la chose"), Excellent, 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimCraftJobsTest, "VoxelSim.Craft.Jobs", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimCraftJobsTest::RunTest(const FString&)
{
	FSimWorld World, Old;
	CrfTestWorld(World, 1002, 60);
	CrfTestWorld(Old, 1002, 60, false);
	// 22 metiers s'apprennent. Le journalier (faute de mieux), l'aventurier (on le devient) et le clerge (l'ecole le nomme, phase 11A) ne s'apprennent pas.
	TestEqual(TEXT("25 metiers"), World.Jobs.Num(), 25);
	TestEqual(TEXT("22 s'apprennent"), NumOpenJobs(World), 22);
	TestEqual(TEXT("coupee : les sept metiers d'avant"), NumOpenJobs(Old), CraftOldJobs);
	TArray<int32> Places;
	CountJobPlaces(World, 600, Places);
	for (int32 J = 0; J < World.Jobs.Num(); ++J)
	{
		if (World.Jobs[J].bEssential) { TestTrue(*FString::Printf(TEXT("%s : au moins un"), *World.Jobs[J].Name), Places[J] >= 1); }
	}
	for (const FNpcRecord& R : Old.Population) { if ((int32)R.State.Job.Value > CraftOldJobs) { AddError(TEXT("phase coupee : un metier nouveau est donne")); break; } }
	TestTrue(TEXT("phase coupee : aucune donnee nouvelle"), Old.HomeNeeds.Num() == 0 && Old.Animals.Num() == 0 && Old.HousePlans.Num() == 0 && Old.TownDuties.Num() == 0 && !Old.bTradesSeeded);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimCraftYearTest, "VoxelSim.Craft.YearAndSave", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimCraftYearTest::RunTest(const FString&)
{
	FSimWorld World;
	CrfTestWorld(World, 1003, 60);
	const int64 Money = MoneyWithoutMint(World);
	FString Error;
	for (int32 m = 0; m < 14; ++m)
	{
		AdvanceSimTo(World, World.Now + 30 * SimTime::Day);
		if (!CheckSimInvariants(World, Error)) { AddError(FString::Printf(TEXT("mois %d : %s"), m, *Error)); return false; }
	}
	TestEqual(TEXT("l'argent ne bouge pas"), MoneyWithoutMint(World), Money);
	TestTrue(TEXT("les maisons usent des choses"), World.HomeNeeds.Num() > 0);
	TestTrue(TEXT("il y a des betes"), CrfTestBeasts(World) > 0 && World.Animals.Num() > 0);
	TestTrue(TEXT("chaque foyer a sa bourse en memoire"), World.HousePlans.Num() > 30);
	int32 Strong = 0;
	for (const FNpcRecord& R : World.Population) { Strong += IsSimulatedNpc(R) && R.State.Attributes[(int32)EPhysicalAttribute::Strength] >= 300 ? 1 : 0; }
	TestTrue(TEXT("les gens ont une force"), Strong > 100);
	AddInfo(DescribeTrades(World));

	TArray<uint8> Bytes, Bytes2;
	CrfTestSave(World, Bytes);
	FSimWorld Again;
	CrfTestWorld(Again, 1003, 60);
	{ FMemoryReader Ar(Bytes, true); TestTrue(TEXT("relu"), SerializeSimWorld(Ar, Again)); TestEqual(TEXT("jusqu'au bout"), Ar.Tell(), Ar.TotalSize()); }
	CrfTestSave(Again, Bytes2);
	TestTrue(TEXT("la sauvegarde relue est la meme"), Bytes == Bytes2);
	AdvanceSimTo(World, World.Now + 100 * SimTime::Day);
	AdvanceSimTo(Again, Again.Now + 100 * SimTime::Day);
	TestEqual(TEXT("cent jours plus tard : meme empreinte"), ComputeSimWorldFingerprint(Again), ComputeSimWorldFingerprint(World));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimCraftOldSaveTest, "VoxelSim.Craft.OldSave", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimCraftOldSaveTest::RunTest(const FString&)
{
	// Un village de la phase 9 : la phase 10A n'existe pas encore. On retire son bloc et on remet le numero 16.
	FSimWorld Before;
	CrfTestWorld(Before, 1004, 60, false);
	AdvanceSimTo(Before, Before.Now + 40 * SimTime::Day);
	const int64 Money = MoneyWithoutMint(Before);
	TArray<uint8> Bytes, Tail;
	CrfTestSave(Before, Bytes);
	{ FMemoryWriter Ar(Tail, true); SerializeCraftBlock(Ar, Before); }
	Bytes.SetNum(Bytes.Num() - Tail.Num());
	const int32 V16 = 16;
	FMemory::Memcpy(Bytes.GetData() + 4, &V16, sizeof(int32));

	FSimWorld World;
	CrfTestWorld(World, 1004, 60);
	{ FMemoryReader Ar(Bytes, true); if (!TestTrue(TEXT("version 16 relue"), SerializeSimWorld(Ar, World))) { return false; } }
	TestEqual(TEXT("le meme argent"), MoneyWithoutMint(World), Money);
	FString Error;
	AdvanceSimTo(World, World.Now + 60 * SimTime::Day);
	if (!CheckSimInvariants(World, Error)) { AddError(Error); }
	TestEqual(TEXT("les ateliers neufs ne creent pas d'argent"), MoneyWithoutMint(World), Money);
	int32 Missing = 0;
	for (int32 J = 0; J < World.Jobs.Num(); ++J)
	{
		Missing += IsJobOpen(World, J) && !World.Jobs[J].bWorksLand && !World.Jobs[J].PlaceType.IsNone() && !FindWorkplace(World, World.Jobs[J].Id).IsValid() ? 1 : 0;
	}
	TestEqual(TEXT("chaque metier a son lieu"), Missing, 0);
	TestTrue(TEXT("les betes ont une fiche"), World.Animals.Num() > 0);
	TestTrue(TEXT("les savoir-faire viennent de l'age"), World.bTradesSeeded);
	AdvanceSimTo(World, World.Now + 380 * SimTime::Day);
	TestEqual(TEXT("un an apres : le meme argent"), MoneyWithoutMint(World), Money);
	int32 Fresh = 0;
	for (const FNpcRecord& R : World.Population) { Fresh += IsSimulatedNpc(R) && (int32)R.State.Job.Value > CraftOldJobs ? 1 : 0; }
	TestTrue(TEXT("les metiers nouveaux trouvent preneur"), Fresh > 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimCraftChangeTest, "VoxelSim.Craft.ChangeJob", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimCraftChangeTest::RunTest(const FString&)
{
	// Personne n'y pense : personne ne change. Tout le monde y pense et le nouveau n'a pas a valoir mieux : on change.
	int32 Changes[2] = {};
	for (int32 k = 0; k < 2; ++k)
	{
		FSimWorld World;
		CrfTestWorld(World, 1005, 60);
		World.Trade.OfferPerMille = k == 0 ? 0 : 1000;
		World.Trade.BadSeasons = k == 0 ? 1000 : 2;
		World.Trade.InjuredBelow = k == 0 ? 0 : 700;
		if (k == 1)
		{
			World.Trade.MustBeat = 700;
			for (FSimJobDef& J : World.Jobs) { if (J.Name == TEXT("Weaver") || J.Name == TEXT("Miller")) { J.WorkersPerThousand = 200; } }   // des places libres
		}
		const int64 Money = MoneyWithoutMint(World);
		AdvanceSimTo(World, World.Now + 200 * SimTime::Day);
		Changes[k] = World.TradeStats.Changes;
		TestEqual(TEXT("l'argent ne bouge pas"), MoneyWithoutMint(World), Money);
		if (k == 0) { continue; }
		int32 Kept = 0, Late = 0;
		for (const FSimTradeChange& C : World.TradeStats.Log)
		{
			const FNpcRecord* R = World.FindNpc(C.Npc);
			if (!R) { continue; }
			FSkillId OldSkill, NewSkill;
			OldSkill.Value = World.Jobs[C.From].Id.Value;
			NewSkill.Value = World.Jobs[C.To].Id.Value;
			const FNpcSkill* A = R->FindSkill(OldSkill);
			const FNpcSkill* B = R->FindSkill(NewSkill);
			Kept += A && A->Experience > 0 ? 1 : 0;
			Late += B && B->Mastery == 1 ? 1 : 0;
		}
		TestTrue(TEXT("l'ancien savoir reste"), Kept > 0);
		TestTrue(TEXT("le nouveau part de 700"), Late > 0);
	}
	TestEqual(TEXT("sans raison d'y penser, aucun changement"), Changes[0], 0);
	TestTrue(TEXT("avec une raison, des changements"), Changes[1] > 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimCraftHealerTest, "VoxelSim.Craft.Healer", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimCraftHealerTest::RunTest(const FString&)
{
	FSimWorld World;
	CrfTestWorld(World, 1006, 60);
	FNpcRecord* Healer = nullptr;
	for (FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.GetAgeYears(World.Now) > 20) { Healer = &R; break; } }
	for (const FSimJobDef& J : World.Jobs) { if (J.Name == TEXT("Healer")) { Healer->State.Job = J.Id; } }
	const FNpcRecord* Patient = nullptr;
	for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.State.Home != Healer->State.Home) { Patient = &R; break; } }
	const int64 Money = MoneyWithoutMint(World);
	for (int32 k = 0; k < World.Trade.HealerVisits; ++k)
	{
		TestTrue(TEXT("encore une visite"), HealerCanVisit(World, *Healer));
		NoteHealerVisit(World, *Healer, Patient->State.Home);
	}
	TestFalse(TEXT("six, pas sept"), HealerCanVisit(World, *Healer));
	TestEqual(TEXT("payee ou nourrie, sans creer d'argent"), MoneyWithoutMint(World), Money);
	World.Now += SimTime::Day;
	TestTrue(TEXT("demain, il recommence"), HealerCanVisit(World, *Healer));
	return true;
}

#endif
