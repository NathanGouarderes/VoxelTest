#include "Misc/AutomationTest.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Sim/SimWorld.h"
#include "Sim/SimDailyLife.h"
#include "Sim/SimCalendar.h"
#include "Sim/SimBond.h"
#include "Sim/SimLegendTruth.h"
#include "Sim/SimTown.h"

#if WITH_DEV_AUTOMATION_TESTS

// Phase 11D : l'energie, les legendes et leur secret, une religion qui nait, les fetes. Noms prefixes "LgdTest".
namespace
{
	/** Les vraies tables, avec des fiches d'ESSAI remplies. Les vraies restent a l'utilisateur. */
	TSharedPtr<const FLegendBook> LgdTestBook(int32 Filled)
	{
		const TSharedPtr<FLegendBook> Book = MakeShared<FLegendBook>(*LoadDefaultLegends());
		for (int32 k = 0; k < Filled && k < Book->Legends.Num(); ++k)
		{
			Book->Legends[k].Name = FString::Printf(TEXT("Essai %d"), k + 1);
			Book->Legends[k].Power = (EPowerSource)(1 + k % ((int32)EPowerSource::Count - 1));
		}
		return Book;
	}

	void LgdTestWorld(FSimWorld& World, uint64 Seed, int32 Households, int32 Filled, TFunction<void(FSimWorldConfig&)> Tune = nullptr)
	{
		FPopulationGenParams P;
		P.WorldSeed = Seed; P.TownId = 12; P.Culture.Value = 1; P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
		FSimWorldConfig Config;
		Config.Catalog = LoadDefaultSimCatalog();
		Config.DailyLife.bUseUtility = true;
		Config.TownSeeds = MakeTestTowns(Seed, FIntPoint(Config.Town.OriginMeters.X, Config.Town.OriginMeters.Y), 8);
		Config.Realm.bCourts = false;                              // ces essais parlent du village
		Config.Legends = LgdTestBook(Filled);
		if (Tune) { Tune(Config); }
		CreateSimWorld(World, P, FSimRules(), Households, Config);
		EnableDailyLife(World);
	}

	void LgdTestDays(FSimWorld& World, int32 Days) { AdvanceSimTo(World, World.Now + (FSimTime)Days * SimTime::Day); }
	void LgdTestSave(const FSimWorld& World, TArray<uint8>& Out) { Out.Reset(); FMemoryWriter W(Out, true); SerializeSimWorld(W, const_cast<FSimWorld&>(World)); }
	bool LgdTestOk(FAutomationTestBase& T, const FSimWorld& World)
	{
		FString Error;
		const bool bOk = CheckSimInvariants(World, Error);
		return T.TestTrue(FString::Printf(TEXT("monde coherent %s"), *Error), bOk);
	}
	bool LgdTestHas(const TArray<uint8>& Bytes, const void* What, int32 Size)
	{
		for (int32 i = 0; i + Size <= Bytes.Num(); ++i) { if (FMemory::Memcmp(Bytes.GetData() + i, What, Size) == 0) { return true; } }
		return false;
	}
	TSharedPtr<FLegendTruth> LgdTestTruth(TArray<TPair<const TCHAR*, int64>> Rows)
	{
		TSharedPtr<FLegendTruth> T = MakeShared<FLegendTruth>();
		for (const TPair<const TCHAR*, int64>& R : Rows) { T->Own.Add(FName(R.Key), R.Value); }
		return T;
	}
}

#define LGD_TEST(Class, Name) IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "VoxelSim.Legend." Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

LGD_TEST(FLgdTestOff, "OffIsPhase11C")
bool FLgdTestOff::RunTest(const FString&)
{
	FSimWorld World;
	LgdTestWorld(World, 6101, 40, 3, [](FSimWorldConfig& C) { C.Legend.bEnabled = false; });
	LgdTestDays(World, 200);
	TestFalse(TEXT("rien n'est seme"), World.Legends.bSeeded);
	TestEqual(TEXT("aucune fete"), World.Feasts.LastDay, 0);
	TestEqual(TEXT("aucun exploit"), World.Legends.Exploits.Num(), 0);
	return LgdTestOk(*this, World);
}

// Le don : sans lui, aucun porteur ne naitrait jamais. Soixante mille personnes, douze generations.
LGD_TEST(FLgdTestPotential, "PotentialKeepsItsShape")
bool FLgdTestPotential::RunTest(const FString&)
{
	const FLegendRules X;
	constexpr int32 N = 60000;
	TArray<int32> P, Next;
	P.Init(30, N);
	Next.SetNum(N);
	for (int32 g = 0; g < 12; ++g)
	{
		FSimRandom Rng(SimSeed::Combine(77, (uint64)g));
		for (int32 i = 0; i < N; ++i) { Next[i] = BornPotential(X, P[(int32)Rng.RangeInt(0, N - 1)], P[(int32)Rng.RangeInt(0, N - 1)], SimSeed::Combine((uint64)g + 1, (uint64)i)); }
		Swap(P, Next);
	}
	auto Measure = [this](const TArray<int32>& V, const TCHAR* Label)
	{
		int64 Sum = 0;
		int32 High = 0, Higher = 0, Top = 0;
		for (const int32 p : V) { Sum += p; High += p >= 60; Higher += p >= 80; Top += p >= 95; }
		const int32 Num = V.Num();
		AddInfo(FString::Printf(TEXT("%s : moyenne %.1f ; 60 et plus %.1f pour mille ; 80 et plus %.2f ; 95 et plus %.2f"), Label, (double)Sum / Num, High * 1000.0 / Num, Higher * 1000.0 / Num, Top * 1000.0 / Num));
		TestTrue(TEXT("moyenne pres de 34"), Sum / Num >= 32 && Sum / Num <= 37);
		TestTrue(TEXT("60 et plus : de 20 a 40 pour mille"), High * 1000 / Num >= 20 && High * 1000 / Num <= 40);
		TestTrue(TEXT("80 et plus : rares, mais il y en a"), Higher > 0 && Higher * 1000 / Num <= 5);
	};
	Measure(P, TEXT("apres douze generations"));
	TArray<int32> Settled;
	for (int32 i = 0; i < N; ++i) { Settled.Add(SettledPotential(X, SimSeed::Combine(9, (uint64)i))); }
	Measure(Settled, TEXT("au depart du monde"));
	return true;
}

LGD_TEST(FLgdTestCube, "PrayerIsACubeRoot")
bool FLgdTestCube::RunTest(const FString&)
{
	for (const int64 V : { (int64)0, (int64)1, (int64)7, (int64)8, (int64)26, (int64)27, (int64)999999, (int64)1000000, (int64)1497193984, MAX_int64 })
	{
		const int64 R = IntegerCubeRoot(V);
		TestTrue(FString::Printf(TEXT("racine de %lld = %lld"), (long long)V, (long long)R), R >= 0 && (R == 0 ? V < 1 : R * R <= V / R) && (R >= 2097151 || (R + 1) * (R + 1) * (R + 1) > V));
	}
	TestEqual(TEXT("la borne"), IntegerCubeRoot(MAX_int64), (int64)2097151);
	const TPair<int64, int64> Table[] = { { 300, 64 }, { 5000, 168 }, { 100000, 456 }, { 1000000, 984 }, { 100000000, 4576 } };
	for (const TPair<int64, int64>& T : Table) { TestEqual(FString::Printf(TEXT("%lld fideles"), (long long)T.Key), PrayerForce(T.Key * 1498 / 100), T.Value); }
	TestEqual(TEXT("jamais plus de cinq mille"), PrayerForce(MAX_int64), (int64)5000);
	return true;
}

// BLOQUANT. La vraie force n'est nulle part ou un joueur pourrait la lire, et rien dans le monde ne change avec elle.
LGD_TEST(FLgdTestSecret, "SecretKept")
bool FLgdTestSecret::RunTest(const FString&)
{
	// 1) Deux mondes, les forces echangees : vingt ans plus tard, les memes octets.
	TArray<uint8> Bytes[2];
	const int64 Mark = 7654321;
	for (int32 w = 0; w < 2; ++w)
	{
		FSimWorld World;
		LgdTestWorld(World, 6103, 30, 3, [](FSimWorldConfig& C) { C.Legend.DrainOneIn = 5; });   // on les voit agir
		World.LegendTruth = LgdTestTruth({ { TEXT("Legend1"), w == 0 ? 2000 : 8000 }, { TEXT("Legend2"), w == 0 ? 8000 : 2000 }, { TEXT("Legend3"), Mark }, { TEXT("Master1"), Mark } });
		LgdTestDays(World, 20 * 365);
		LgdTestSave(World, Bytes[w]);
		if (w == 1) { continue; }
		TestTrue(TEXT("ils ont agi"), World.LegendStats.Drains > 0);
		const FString All = DescribeLegends(World) + DescribeLegend(World, TEXT("Legend3")) + DescribeLegend(World, TEXT("Master1")) + DescribeFaith(World) + DescribeFeasts(World) + DescribeSociety(World)
			+ FormatFaithSheet(World, World.Population[0].Identity.Id);
		TestFalse(TEXT("aucun texte ne la porte"), All.Contains(TEXT("7654321")) || All.Contains(TEXT("7 654 321")));
		const int32 Short = (int32)Mark;
		TestFalse(TEXT("la sauvegarde ne la porte pas"), LgdTestHas(Bytes[w], &Short, sizeof(Short)));
		TestTrue(TEXT("la commande de l'administrateur, elle, la connait"), AdminLegendForce(World, TEXT("Master1")).Contains(TEXT("7654321")));
	}
	TestTrue(TEXT("forces echangees : le monde est identique"), Bytes[0] == Bytes[1]);

	// 2) Qui a le droit de la lire. Une liste, tenue par cet essai.
	TArray<FString> Files;
	const FString Root = FPaths::Combine(FPaths::ProjectDir(), TEXT("Source"));
	IFileManager::Get().FindFilesRecursive(Files, *Root, TEXT("*.*"), true, false);
	const TSet<FString> MayInclude = { TEXT("SimLegendTruth.cpp"), TEXT("SimLegendTest.cpp") };
	const TSet<FString> MayName = { TEXT("SimLegendTruth.h"), TEXT("SimLegendTruth.cpp"), TEXT("SimLegend.h"), TEXT("SimLegend.cpp"), TEXT("SimWorld.h"), TEXT("SimLegendTest.cpp"), TEXT("NpcTradeCommands.cpp") };
	int32 Seen = 0;
	for (const FString& F : Files)
	{
		const FString Ext = FPaths::GetExtension(F);
		FString Text;
		if ((Ext != TEXT("h") && Ext != TEXT("cpp") && Ext != TEXT("cs")) || !FFileHelper::LoadFileToString(Text, *F)) { continue; }
		++Seen;
		const FString Name = FPaths::GetCleanFilename(F);
		if (Text.Contains(TEXT("#include \"Sim/SimLegendTruth.h\""))) { TestTrue(FString::Printf(TEXT("%s n'a pas le droit d'inclure la vraie force"), *Name), MayInclude.Contains(Name)); }
		if (Text.Contains(TEXT("LegendTruth")) || Text.Contains(TEXT("AdminLegendForce"))) { TestTrue(FString::Printf(TEXT("%s n'a pas le droit de nommer la vraie force"), *Name), MayName.Contains(Name)); }
	}
	TestTrue(TEXT("les sources ont ete lues"), Seen > 100);

	// 3) Le paquet : seuls les dossiers nommes partent chez le joueur, et celui du serveur n'en est pas.
	FString Ini;
	if (TestTrue(TEXT("lire DefaultGame.ini"), FFileHelper::LoadFileToString(Ini, *FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("DefaultGame.ini")))))
	{
		TestFalse(TEXT("SimServer n'est pas empaquete"), Ini.Contains(TEXT("SimServer")));
		TestTrue(TEXT("les tables publiques le sont"), Ini.Contains(TEXT("SimCatalog")));
	}
	return true;
}

LGD_TEST(FLgdTestOrder, "MasterAboveGods")
bool FLgdTestOrder::RunTest(const FString&)
{
	FSimWorld World;
	World.LegendBook = LoadDefaultLegends();
	TestTrue(TEXT("le plus fort dieu possible reste sous le plus faible grand maitre"), LegendLimits::GodMax + PrayerForce(MAX_int64) < LegendLimits::MasterMin);
	auto Try = [&World](const TCHAR* Json, TArray<FString>& Errors) { FLegendTruth T; Errors.Reset(); return ParseLegendTruth(Json, World, T, Errors); };
	TArray<FString> E;
	TestTrue(TEXT("un ordre juste"), Try(TEXT("{\"Legends\":{\"Legend1\":7999},\"Masters\":{\"Master1\":31234,\"Master2\":24567,\"Master3\":24567}}"), E));
	TestTrue(TEXT("rien de rempli"), Try(TEXT("{\"Legends\":{\"Legend1\":0},\"Masters\":{}}"), E));
	for (const TCHAR* Bad : { TEXT("{\"Legends\":{\"Legend1\":8123}}"), TEXT("{\"Masters\":{\"Master2\":19876}}"), TEXT("{\"Masters\":{\"Master1\":31234,\"Master2\":31234}}"), TEXT("{\"Masters\":{\"Master1\":31234,\"Master3\":45678}}") })
	{
		TestFalse(TEXT("refuse"), Try(Bad, E));
		TestTrue(TEXT("et dit pourquoi"), E.Num() > 0);
		for (const FString& M : E) { for (const TCHAR* V : { TEXT("8123"), TEXT("19876"), TEXT("31234"), TEXT("45678") }) { TestFalse(TEXT("sans jamais ecrire une valeur"), M.Contains(V)); } }
	}
	return true;
}

LGD_TEST(FLgdTestNoFaith, "MastersTakeNoFaith")
bool FLgdTestNoFaith::RunTest(const FString&)
{
	FSimWorld World;
	LgdTestWorld(World, 6107, 60, 3, [](FSimWorldConfig& C) { C.Faith.ForcedSchool = TEXT("KiHarmony"); });
	LgdTestDays(World, 3);
	World.LegendTruth = LgdTestTruth({ { TEXT("Legend1"), 3000 }, { TEXT("Master1"), 30000 } });
	TestTrue(TEXT("un « dieu » du ki est prie ici"), LegendPrayer(World, 0) > 0);
	TestTrue(TEXT("et il y gagne"), LegendForce(World, TEXT("Legend1")) > 3000);
	TestEqual(TEXT("un grand maitre ne prend rien a personne"), LegendForce(World, TEXT("Master1")), (int64)30000);
	TestEqual(TEXT("une fiche sans force"), LegendForce(World, TEXT("Legend2")), (int64)-1);
	return true;
}

LGD_TEST(FLgdTestNames, "NamesAreExact")
bool FLgdTestNames::RunTest(const FString&)
{
	const TSharedPtr<const FLegendBook> Book = LoadDefaultLegends();
	if (!TestEqual(TEXT("sept places"), Book->Masters.Num(), 7)) { return false; }
	const TCHAR* Exact[] = { TEXT("Julien"), TEXT("Franck"), TEXT("Thomartin") };
	for (int32 k = 0; k < 7; ++k)
	{
		TestEqual(TEXT("dans l'ordre"), Book->Masters[k].Rank, k + 1);
		if (k < 3) { TestTrue(Exact[k], Book->Masters[k].Name.Equals(Exact[k], ESearchCase::CaseSensitive)); TestFalse(TEXT("jamais tire au sort"), Book->Masters[k].bCanFall); }
	}
	// Ces noms ne vivent que dans Masters.json : jamais dans le code, sauf ici.
	TArray<FString> Files;
	IFileManager::Get().FindFilesRecursive(Files, *FPaths::Combine(FPaths::ProjectDir(), TEXT("Source")), TEXT("*.cpp"), true, false);
	IFileManager::Get().FindFilesRecursive(Files, *FPaths::Combine(FPaths::ProjectDir(), TEXT("Source")), TEXT("*.h"), true, false, false);
	for (const FString& F : Files)
	{
		FString Text;
		if (FPaths::GetCleanFilename(F) == TEXT("SimLegendTest.cpp") || !FFileHelper::LoadFileToString(Text, *F)) { continue; }
		TestFalse(FString::Printf(TEXT("%s nomme un grand maitre"), *F), Text.Contains(TEXT("Thomartin")));
	}
	return true;
}

LGD_TEST(FLgdTestCorrupt, "CorruptionRate")
bool FLgdTestCorrupt::RunTest(const FString&)
{
	int32 Fallen = 0;
	for (uint64 k = 0; k < 100000000ull; ++k) { Fallen += MasterBornCorrupt(5, k) ? 1 : 0; }
	AddInfo(FString::Printf(TEXT("%d corrompus sur cent millions de tirages"), Fallen));
	return TestTrue(TEXT("un sur cent mille"), Fallen > 880 && Fallen < 1120);
}

LGD_TEST(FLgdTestEmpty, "EmptyLegendIsSilent")
bool FLgdTestEmpty::RunTest(const FString&)
{
	TestEqual(TEXT("douze fiches"), LoadDefaultLegends()->Legends.Num(), 12);
	FSimWorld World;
	LgdTestWorld(World, 6109, 40, 0);
	// Les fiches livrees peuvent etre remplies un jour par l'utilisateur : l'essai les vide pour lui.
	const TSharedPtr<FLegendBook> Book = MakeShared<FLegendBook>(*World.LegendBook);
	for (FLegendDef& L : Book->Legends) { L.Name.Empty(); }
	World.LegendBook = Book;
	LgdTestDays(World, 70);
	TestTrue(TEXT("la phase tourne"), World.Legends.bSeeded);
	for (const uint8 D : World.Legends.Devotion) { if (D != 0) { AddError(TEXT("quelqu'un prie une fiche vide")); break; } }
	TestEqual(TEXT("elle ne peut rien prendre"), DrainFaithful(World, 0), 0);
	TestEqual(TEXT("personne ne lui donne rien"), LegendPrayer(World, 0), (int64)0);
	TestTrue(TEXT("on le dit"), DescribeLegend(World, TEXT("Legend1")).Contains(TEXT("fiche vide")));
	return LgdTestOk(*this, World);
}

// Vides au meme instant, fatigues, puis remis. Aucun enfant n'en meurt. Et la sauvegarde coupe au milieu.
LGD_TEST(FLgdTestHarvest, "DrainedAtHarvest")
bool FLgdTestHarvest::RunTest(const FString&)
{
	// Le meme village, deux fois. Dans l'un, celui que l'on prie prend tout, le premier jour d'aout.
	FSimWorld A, B;
	for (FSimWorld* W : { &A, &B }) { LgdTestWorld(*W, 6119, 100, 1, [](FSimWorldConfig& C) { C.Legend.DrainOneIn = MAX_int32; C.Faith.ForcedSchool = TEXT("KiMastery"); }); LgdTestDays(*W, 92); }
	auto Reaped = [](const FSimWorld& W) { int64 Kg = 0; for (const FSimFarmYear& Y : W.FarmYears) { Kg += Y.HarvestKg; } return Kg; };
	auto Hungry = [](const FSimWorld& W) { int32 N = 0; for (const FSimFarmYear& Y : W.FarmYears) { N += Y.HungerDeaths; } return N; };
	const int64 Before = Reaped(A);
	TestEqual(TEXT("les deux mondes sont le meme"), Reaped(B), Before);
	const int32 Hit = DrainFaithful(A, 0);
	int64 At[2][3] = {};
	for (int32 k = 0; k < 3; ++k) { LgdTestDays(A, 10); LgdTestDays(B, 10); At[0][k] = Reaped(A) - Before; At[1][k] = Reaped(B) - Before; }
	LgdTestDays(A, 300);
	LgdTestDays(B, 300);
	AddInfo(FString::Printf(TEXT("%s : %d vides sur %d habitants. Grain rentre apres 10, 20 et 30 jours : %lld, %lld, %lld kg ; sans cela : %lld, %lld, %lld. Un an apres : %d morts d'epuisement, %d morts de faim contre %d"),
		*SimCalendar::FormatDate(B.Now - 330 * SimTime::Day), Hit, A.Population.Num(), At[0][0], At[0][1], At[0][2], At[1][0], At[1][1], At[1][2], A.LegendStats.DrainDead, Hungry(A), Hungry(B)));
	AddInfo(A.LegendStats.Drain);
	TestTrue(TEXT("beaucoup le priaient"), Hit > 50);
	TestTrue(TEXT("la moisson prend du retard"), At[0][0] < At[1][0]);
	TestEqual(TEXT("aucun moins de 16 ans"), A.LegendStats.YoungDead, 0);
	return LgdTestOk(*this, A);
}

LGD_TEST(FLgdTestDrain, "DrainAndSaveLoad")
bool FLgdTestDrain::RunTest(const FString&)
{
	auto Tune = [](FSimWorldConfig& C) { C.Legend.DrainDeath = 1000; };   // tous les fragiles meurent : on verra bien si un enfant en est
	FSimWorld A;
	LgdTestWorld(A, 6113, 80, 3, Tune);
	LgdTestDays(A, 20);
	int32 Best = 0;
	for (int32 k = 1; k < 3; ++k) { if (LegendPrayer(A, k) > LegendPrayer(A, Best)) { Best = k; } }
	TMap<uint32, uint8> Before;
	int32 Children = 0, Old = 0;
	for (int32 i = 0; i < A.Legends.Devotion.Num(); ++i)
	{
		if (A.Legends.Devotion[i] != Best + 1 || !IsSimulatedNpc(A.Population[i])) { continue; }
		Before.Add(A.Population[i].Identity.Id.Value, A.Faiths[i].Potential);
		Children += A.Population[i].GetAgeYears(A.Now) < 16;
		Old += A.Population[i].GetAgeYears(A.Now) > 70;
	}
	AddInfo(FString::Printf(TEXT("%d le prient, dont %d enfants et %d de plus de 70 ans"), Before.Num(), Children, Old));
	TestTrue(TEXT("on le prie"), Before.Num() > 10);
	TestEqual(TEXT("tous, au meme instant"), DrainFaithful(A, Best), Before.Num());
	int32 Alive = 0;
	for (const TPair<uint32, uint8>& P : Before)
	{
		const FNpcRecord* R = A.FindNpc(FNpcId(P.Key));
		if (!IsSimulatedNpc(*R)) { continue; }
		++Alive;
		TestEqual(TEXT("plus d'energie"), (int32)FaithOf(A, *R)->Potential, 0);
		TestEqual(TEXT("un tiers du travail"), LegendWorkPerMille(A, FNpcId(P.Key)), 300);
	}
	TestTrue(TEXT("seuls des fragiles sont morts"), Before.Num() - Alive >= Old && Before.Num() - Alive <= Old + 8);
	TestEqual(TEXT("aucun moins de 16 ans"), A.LegendStats.YoungDead, 0);

	LgdTestDays(A, 5);
	TArray<uint8> Bytes, Right;
	LgdTestSave(A, Bytes);
	FSimWorld B;
	LgdTestWorld(B, 6113, 80, 3, Tune);
	FMemoryReader Reader(Bytes, true);
	if (!TestTrue(TEXT("charger au milieu"), SerializeSimWorld(Reader, B))) { return false; }
	LgdTestSave(B, Right);
	TestTrue(TEXT("relue puis resauvee : les memes octets"), Bytes == Right);
	LgdTestDays(A, 40);
	LgdTestDays(B, 40);
	LgdTestSave(A, Bytes);
	LgdTestSave(B, Right);
	TestTrue(TEXT("quarante jours plus tard, les deux mondes sont identiques"), Bytes == Right);
	for (const TPair<uint32, uint8>& P : Before)
	{
		const FNpcRecord* R = A.FindNpc(FNpcId(P.Key));
		if (IsSimulatedNpc(*R)) { TestEqual(TEXT("son energie est revenue"), (int32)FaithOf(A, *R)->Potential, (int32)P.Value); }
	}
	TestEqual(TEXT("plus aucune ligne"), A.Legends.Drained.Num(), 0);
	return LgdTestOk(*this, B);
}

// Un exploit, un recit, quelqu'un qui preche, douze qui se connaissent. Puis plus personne.
LGD_TEST(FLgdTestBirth, "ReligionIsBornAndDies")
bool FLgdTestBirth::RunTest(const FString&)
{
	FSimWorld World;
	LgdTestWorld(World, 6121, 100, 0, [](FSimWorldConfig& C) { C.Legend.PreachPerMille = 1000; C.Legend.PreachFaith = 30; C.Legend.KnowPerMille = 40; C.Legend.KnowLeast = 8; });
	LgdTestDays(World, 200);                                       // le temps que l'on se connaisse
	FNpcId Hero;
	int32 Most = 0;
	for (const FNpcRecord& R : World.Population)                   // quelqu'un que beaucoup connaissent
	{
		if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 20 || R.GetAgeYears(World.Now) > 45) { continue; }
		TArray<FNpcId> F;
		FriendsOf(World, R.Identity.Id, F);
		if (F.Num() > Most) { Most = F.Num(); Hero = R.Identity.Id; }
	}
	NoteExploit(World, Hero, EExploit::SavedFromFire);
	TestTrue(TEXT("l'exploit est note"), World.Legends.Exploits.ContainsByPredicate([Hero](const FSimExploit& E) { return E.Hero == Hero; }));
	NoteExploit(World, Hero, EExploit::BeatBand);
	int32 Rows = 0;
	for (const FSimExploit& E : World.Legends.Exploits) { Rows += E.Hero == Hero; }
	TestEqual(TEXT("un par an au plus"), Rows, 1);
	const FSimBranch* B = nullptr;
	for (int32 Month = 0; Month < 48 && !B; ++Month) { LgdTestDays(World, 30); B = World.Legends.Branches.Num() > 0 ? &World.Legends.Branches[0] : nullptr; }
	AddInfo(World.LegendStats.Birth);
	if (!TestNotNull(TEXT("une branche est nee"), B)) { AddInfo(DescribeLegends(World)); return false; }
	TestTrue(TEXT("douze au moins"), B->Most >= 12);
	TestTrue(TEXT("elle change une ou deux regles"), B->Dropped != 0 || B->Added != 0);
	const FSchoolDef* S = SchoolDef(World, B->Base);
	TArray<FNpcId> Who;
	MembersOf(World, B->Group, Who);
	if (B->Dropped != 0 && Who.Num() > 0)
	{
		TestTrue(TEXT("son ecole l'interdit"), S->TabooWeight[B->Dropped] > 0);
		TestEqual(TEXT("sa branche, non"), TabooCost(World, *World.FindNpc(Who[0]), (ETaboo)B->Dropped), 0);
	}
	for (const FNpcId N : Who) { if (PowerOfSchool(World, FaithOf(World, *World.FindNpc(N))->School) != S->Power) { AddError(TEXT("une branche garde le pouvoir dont elle vient")); break; } }
	const FNpcId H = B->Hero;
	if (IsSimulatedNpc(*World.FindNpc(H)))
	{
		TestTrue(TEXT("les prieres le renforcent"), HeroForce(World, H) > 5);
		TestTrue(TEXT("et cela reste borne"), HeroForce(World, H) < 2000 && HeroFightEdge(World, H) >= 0 && HeroFightEdge(World, H) <= 300);
	}
	TestEqual(TEXT("un inconnu n'y gagne rien"), HeroFightEdge(World, FNpcId(1)), 0);
	World.LegendRules.LeavePerMille = 1000;
	World.LegendRules.JoinPerMille = 0;
	LgdTestDays(World, 400);
	TestTrue(TEXT("elle s'eteint"), World.Legends.Branches[0].EndDay != 0);
	TestNull(TEXT("son groupe aussi"), FindGroup(World, World.Legends.Branches[0].Group));
	AddInfo(World.LegendStats.End);
	return LgdTestOk(*this, World);
}

LGD_TEST(FLgdTestFall, "OnlyAnOrderFellsTheThree")
bool FLgdTestFall::RunTest(const FString&)
{
	FSimWorld World;
	LgdTestWorld(World, 6131, 60, 0, [](FSimWorldConfig& C) { C.Faith.ForcedSchool = TEXT("KiMastery"); });
	LgdTestDays(World, 5);
	int64 Before = 0, After = 0;
	for (const FSimFaith& F : World.Faiths) { Before += F.Faith; }
	TestFalse(TEXT("une place vide"), MasterFall(World, TEXT("Master5")));
	TestFalse(TEXT("une cle inconnue"), MasterFall(World, TEXT("Personne")));
	TestTrue(TEXT("une decision du serveur"), MasterFall(World, TEXT("Master2")));
	TestFalse(TEXT("on ne tombe qu'une fois"), MasterFall(World, TEXT("Master2")));
	for (const FSimFaith& F : World.Faiths) { After += F.Faith; }
	TestTrue(TEXT("la foi du ki vacille"), After < Before);
	TestTrue(TEXT("la fiche le dit"), DescribeLegend(World, TEXT("Master2")).Contains(TEXT("tombe")));
	LgdTestDays(World, 30);
	return LgdTestOk(*this, World);
}

// De la vraie nourriture, de la vraie boisson, et pas un denier qui se perd.
LGD_TEST(FLgdTestFeast, "FeastEatsRealFood")
bool FLgdTestFeast::RunTest(const FString&)
{
	FSimWorld World;
	LgdTestWorld(World, 6133, 80, 0);
	bool bSeen = false;
	AdvanceSimTo(World, World.Now + 12 * 3600);                    // a midi : la fete du soir est annoncee, et pas encore finie
	for (int32 Day = 0; Day < 365; ++Day)
	{
		LgdTestDays(World, 1);
		if (World.Feasts.Tonight.Day == 0 || bSeen) { continue; }
		AdvanceSimTo(World, (FSimTime)World.Feasts.Tonight.Day * SimTime::Day + 20 * 3600 + 1800);
		int32 There = 0;
		for (const FNpcRecord& R : World.Population) { There += IsSimulatedNpc(R) && R.State.Activity.Type == ENpcActivity::Feast; }
		bSeen |= There > 0;
	}
	AddInfo(DescribeFeasts(World));
	int32 Held = 0;
	for (const int32 H : World.FeastStats.Held) { Held += H; }
	TestTrue(TEXT("on a vu des gens a une fete"), bSeen);
	TestTrue(TEXT("plusieurs fetes dans l'annee"), Held >= 4);
	TestTrue(TEXT("on y mange"), World.FeastStats.Portions > 0);
	TestTrue(TEXT("on y boit"), World.FeastStats.Drinks > 0);
	return LgdTestOk(*this, World);
}

// Une famille qui veut paraitre emprunte vraiment. En disette, on renonce.
LGD_TEST(FLgdTestDearth, "DearthCancelsFeasts")
bool FLgdTestDearth::RunTest(const FString&)
{
	FSimWorld World;
	LgdTestWorld(World, 6137, 60, 0, [](FSimWorldConfig& C) { C.Feast.DearthBelow = 1000000; C.Feast.ProudFrom = 1000; });   // tout le monde a peur de manquer, personne n'est vaniteux
	LgdTestDays(World, 365);
	AddInfo(DescribeFeasts(World));
	TestEqual(TEXT("aucun mariage fete"), World.FeastStats.Held[(int32)EFeast::Wedding], 0);
	TestEqual(TEXT("ni moisson"), World.FeastStats.Held[(int32)EFeast::Harvest], 0);
	TestTrue(TEXT("des fetes annulees"), World.FeastStats.Cancelled > 0);
	return LgdTestOk(*this, World);
}

LGD_TEST(FLgdTestContest, "ContestHurtsNobody")
bool FLgdTestContest::RunTest(const FString&)
{
	FSimWorld World;
	LgdTestWorld(World, 6143, 60, 0);
	LgdTestDays(World, 5);
	TArray<FNpcId> Who;
	for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= 18 && R.GetAgeYears(World.Now) <= 40 && Who.Num() < 8) { Who.Add(R.Identity.Id); } }
	const int32 Wounds = World.Injuries.Num();
	for (int32 k = 1; k < (int32)EContest::Count; ++k)
	{
		const FNpcId Won = HoldContest(World, (EContest)k, Who);
		TestTrue(ContestName((EContest)k), Who.Contains(Won));
		TestTrue(TEXT("le meme vainqueur si l'on recommence"), HoldContest(World, (EContest)k, Who) == Won);
	}
	TestEqual(TEXT("personne n'est blesse"), World.Injuries.Num(), Wounds);
	TestFalse(TEXT("personne ne concourt : personne ne gagne"), HoldContest(World, EContest::Race, {}).IsValid());
	return true;
}

// Rien ne met encore en oeuvre une rencontre. Un faux montre que la porte suffit.
LGD_TEST(FLgdTestActor, "LegendActorDoor")
bool FLgdTestActor::RunTest(const FString&)
{
	struct FFake : public ILegendActor
	{
		TArray<FString> Did;
		virtual bool Appear(FName Key, const FIntPoint&) override { Did.Add(TEXT("vient ") + Key.ToString()); return true; }
		virtual void Speak(FName, const FString& Text) override { Did.Add(Text); }
		virtual bool StartFight(FName, FNpcId) override { return false; }
	};
	FFake Fake;
	ILegendActor& Door = Fake;
	TestTrue(TEXT("il vient"), Door.Appear(TEXT("Legend1"), FIntPoint(1, 2)));
	Door.Speak(TEXT("Legend1"), TEXT("bonjour"));
	TestFalse(TEXT("il ne se bat pas encore"), Door.StartFight(TEXT("Legend1"), FNpcId(1)));
	return TestEqual(TEXT("deux gestes"), Fake.Did.Num(), 2);
}

#endif
