#include "Misc/AutomationTest.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/MemoryReader.h"
#include "Catalog/SimCatalog.h"
#include "Sim/SimWorld.h"
#include "Sim/SimNpcSheet.h"
#include "Sim/SimCalendar.h"

#if WITH_DEV_AUTOMATION_TESTS

// =====================================================================
//  Tests de la terre (roadmap PNJ, phase 1) et du hasard a cle stable.
// =====================================================================
namespace
{
	// Noms prefixes "LandTest" : uniques dans le build unity.

	TSharedPtr<FSimLandMap> LandTestMap(const FSimUniformLand& Source, int32 RadiusM = 2600)
	{
		TSharedPtr<FSimLandMap> Map = MakeShared<FSimLandMap>();
		BuildLandAround(*Map, Source, FLandRules(), FIntPoint(160, 100), RadiusM);
		return Map;
	}

	FPopulationGenParams LandTestParams(uint64 Seed)
	{
		FPopulationGenParams P;
		P.WorldSeed = Seed;
		P.TownId = 5;
		P.Culture.Value = 1;
		P.Now = 1000 * SimTime::Year;
		return P;
	}

	void LandTestMakeWorld(FSimWorld& World, uint64 Seed, uint32 Households, TSharedPtr<FSimLandMap> Land, bool bUtility)
	{
		FSimWorldConfig Config;
		Config.Catalog = LoadDefaultSimCatalog();
		Config.DailyLife.bUseUtility = bUtility;
		Config.Land = Land;
		CreateSimWorld(World, LandTestParams(Seed), FSimRules(), Households, Config);
		EnableDailyLife(World);
	}

	bool LandTestRun(FAutomationTestBase& Test, FSimWorld& World, int32 Days)
	{
		for (int32 d = 0; d < Days; ++d)
		{
			AdvanceSimTo(World, World.Now + SimTime::Day);
			FString Error;
			if (!CheckSimInvariants(World, Error))
			{
				Test.AddError(FString::Printf(TEXT("Jour %d : %s"), d + 1, *Error));
				return false;
			}
		}
		return true;
	}

	int64 LandTestProduced(const FSimWorld& World, const TCHAR* Good)
	{
		for (const FSimGoodLedger& L : World.Ledger) { if (L.Good == FName(Good)) { return L.Produced; } }
		return 0;
	}
}

// ---------------- Les cellules : terrain plat, coordonnees negatives ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimLandCellsTest, "VoxelSim.Land.Cells",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSimLandCellsTest::RunTest(const FString& Parameters)
{
	const FLandRules Rules;
	TestEqual(TEXT("Division vers le bas"), SimLand::FloorDiv(-1, 20), -1);
	TestEqual(TEXT("Division exacte negative"), SimLand::FloorDiv(-40, 20), -2);

	FSimUniformLand Flat;
	const TSharedPtr<FSimLandMap> FlatMap = LandTestMap(Flat, 600);
	const FSimLandCell* C = FlatMap->Find(FIntPoint(3, -2));        // une tuile de coordonnee negative
	if (!TestNotNull(TEXT("Cellule plate"), C)) { return false; }
	TestEqual(TEXT("Plat : pente"), (int32)C->SlopePercent, 0);
	TestEqual(TEXT("Plat : soleil"), (int32)C->SunPercent, 100);
	TestEqual(TEXT("Plat : altitude"), (int32)C->AltitudeM, 100);
	TestEqual(TEXT("Plat, limon, sans eau : fertilite = facteur de l'eau"), C->FertilityPerMille(), Rules.FarWaterPerMille);
	return true;
}

// ---------------- Les cellules : versants, riviere (cartes gardees en vie) ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimLandFactorsTest, "VoxelSim.Land.Factors",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSimLandFactorsTest::RunTest(const FString& Parameters)
{
	const FLandRules Rules;
	FSimUniformLand South;
	South.RiseNorthPerMille = 300;
	FSimUniformLand North;
	North.RiseNorthPerMille = -300;
	const TSharedPtr<FSimLandMap> SouthMap = LandTestMap(South, 600);
	const TSharedPtr<FSimLandMap> NorthMap = LandTestMap(North, 600);
	const FSimLandCell& S = *SouthMap->Find(FIntPoint(3, 2));
	const FSimLandCell& N = *NorthMap->Find(FIntPoint(3, 2));
	TestEqual(TEXT("30 % de pente, versant sud"), (int32)S.SlopePercent, 30);
	TestEqual(TEXT("30 % de pente, versant nord"), (int32)N.SlopePercent, 30);
	TestTrue(TEXT("Le versant sud a plus de soleil que le plat, le nord moins"), S.SunPercent > 100 && N.SunPercent < 100);
	TestTrue(TEXT("Le versant sud est plus fertile"), S.FertilityPerMille() > N.FertilityPerMille());
	AddInfo(FormatLandCell(Rules, *SouthMap, FIntPoint(3, 2)));
	AddInfo(FormatLandCell(Rules, *NorthMap, FIntPoint(3, 2)));

	// Une riviere nord-sud en x = 0, surface a 98 m ; la plaine est a 100 m et monte doucement vers l'est.
	FSimUniformLand Valley;
	Valley.RiseEastPerMille = 20;
	for (int32 Y = -1500; Y <= 1500; Y += 20) { FSimWaterPoint W; W.Y = Y; W.SurfaceCm = 9800; W.HalfWidthM = 10; Valley.Water.Add(W); }
	const TSharedPtr<FSimLandMap> ValleyMap = LandTestMap(Valley, 600);
	const FSimLandCell& Bed = *ValleyMap->Find(FIntPoint(0, 2));
	const FSimLandCell& Bank = *ValleyMap->Find(FIntPoint(4, 2));
	const FSimLandCell& Hill = *ValleyMap->Find(FIntPoint(30, 2));
	TestEqual(TEXT("Dans le lit : de l'eau"), LandUseName(Bed.Use), LandUseName(ELandUse::Water));
	TestTrue(TEXT("La berge est exposee a la crue, le coteau moins"), Bank.AboveWaterDm < 50 && Hill.AboveWaterDm > 100);
	TestTrue(TEXT("La berge est plus pres de l'eau"), Bank.WaterTensM < Hill.WaterTensM);
	AddInfo(FormatLandCell(Rules, *ValleyMap, FIntPoint(4, 2)));
	AddInfo(FormatLandCell(Rules, *ValleyMap, FIntPoint(30, 2)));
	return true;
}

// ---------------- Les reglages : saisons equilibrees, un hectare fait vivre un foyer ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimLandRulesTest, "VoxelSim.Land.Rules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSimLandRulesTest::RunTest(const FString& Parameters)
{
	const FLandRules Rules;
	FSimParcel P;
	P.SizeX = P.SizeY = (uint8)Rules.ParcelCells;
	P.QualityPerMille = 1000;
	TestEqual(TEXT("Une parcelle = un hectare"), P.AreaM2(), 10000);

	int64 Season = 0, Micro = 0;
	for (int32 Day = 0; Day < SimCalendar::DaysPerYear; ++Day)
	{
		const int32 S = SeasonPerMilleAt(Rules, (FSimTime)Day * SimTime::Day);
		Season += S;
		Micro += HarvestMicro(Rules, P, S, ParcelDailyMinutes(Rules, P));
	}
	TestEqual(TEXT("Les saisons font 1000 en moyenne"), Season, (int64)1000 * SimCalendar::DaysPerYear);
	TestTrue(TEXT("Terre parfaite, travail complet : le rendement annuel"), FMath::Abs(Micro / 1000000 - Rules.YieldPerHectareYear) <= 1);
	TestEqual(TEXT("Demi-journee : moitie moins"), HarvestMicro(Rules, P, 1000, 240) * 2, HarvestMicro(Rules, P, 1000, 480) / 2 * 2);

	// Le foyer moyen : 5 personnes, environ 1,3 repas par jour, un pain par repas, un demi-ble par pain.
	P.QualityPerMille = (uint16)Rules.ReferencePerMille;
	int64 Good = 0;
	for (int32 Day = 0; Day < SimCalendar::DaysPerYear; ++Day) { Good += HarvestMicro(Rules, P, SeasonPerMilleAt(Rules, (FSimTime)Day * SimTime::Day), 480); }
	AddInfo(FString::Printf(TEXT("Un hectare de terre ordinaire : %lld de ble par an"), Good / 1000000));
	TestTrue(TEXT("Un hectare ordinaire nourrit cinq personnes"), Good / 1000000 >= 5 * 365 * 13 / 20);
	return true;
}

// ---------------- LE test de la phase : deux fermiers identiques, plaine contre forte pente ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimLandPlainVsSlopeTest, "VoxelSim.Land.PlainVsSlope",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSimLandPlainVsSlopeTest::RunTest(const FString& Parameters)
{
	// Deux villages JUMEAUX : meme graine, memes habitants, memes outils. Seule la pente change (30 % vers l'est : soleil egal).
	FSimUniformLand Plain;
	FSimUniformLand Slope;
	Slope.RiseEastPerMille = 300;
	Slope.BaseAltitudeCm = 100000;                                // assez haut pour que le bas du versant ne soit pas sous la mer
	Plain.BaseAltitudeCm = 100000;                                // meme altitude au centre : elle ne doit pas expliquer l'ecart
	FSimWorld A, B;
	LandTestMakeWorld(A, 2026, 20, LandTestMap(Plain), true);
	LandTestMakeWorld(B, 2026, 20, LandTestMap(Slope), true);
	if (!TestTrue(TEXT("Des parcelles des deux cotes"), A.Parcels.Num() > 0 && A.Parcels.Num() == B.Parcels.Num())) { return false; }

	const FNpcId Farmer = FindSheetSubject(A);
	TestEqual(TEXT("Le meme fermier dans les deux villages"), Farmer.Value, FindSheetSubject(B).Value);
	const FNpcRecord& FA = *A.FindNpc(Farmer);
	const FNpcRecord& FB = *B.FindNpc(Farmer);
	TestTrue(TEXT("Meme graine, meme caractere"), FA.Identity.Seed == FB.Identity.Seed
		&& FMemory::Memcmp(FA.Identity.Personality, FB.Identity.Personality, sizeof(FA.Identity.Personality)) == 0);

	// 1) La meme journee de travail, sans rien d'autre.
	const FSimParcel& PA = *FindParcel(A, FA.State.Home);
	const FSimParcel& PB = *FindParcel(B, FB.State.Home);
	const int64 DayA = HarvestMicro(A.LandRules, PA, 1000, 480);
	const int64 DayB = HarvestMicro(B.LandRules, PB, 1000, 480);
	TestTrue(TEXT("A travail egal, la plaine rend plus"), DayA > DayB && DayB > 0);

	// 2) Une annee vecue : chacun mange, dort, travaille selon ses besoins.
	if (!LandTestRun(*this, A, 364) || !LandTestRun(*this, B, 364)) { return false; }
	const int32 YearA = FindParcel(A, A.FindNpc(Farmer)->State.Home)->YearHarvest;
	const int32 YearB = FindParcel(B, B.FindNpc(Farmer)->State.Home)->YearHarvest;
	AddInfo(FString::Printf(TEXT("Fermier %u : plaine %d de ble en un an (qualite %d), forte pente %d (qualite %d)"),
		Farmer.Value, YearA, (int32)PA.QualityPerMille, YearB, (int32)PB.QualityPerMille));
	TestTrue(TEXT("En un an, la plaine a rendu plus"), YearA > YearB && YearB > 0);
	AddInfo(FString::Printf(TEXT("Village : plaine %lld de ble produit, forte pente %lld"), LandTestProduced(A, TEXT("Ble")), LandTestProduced(B, TEXT("Ble"))));
	AddInfo(TEXT("Fiche, plaine :\n") + BuildNpcSheet(A, Farmer));
	AddInfo(TEXT("Fiche, pente :\n") + BuildNpcSheet(B, Farmer));
	return true;
}

// ---------------- La saison et le travail comptent ; travailler plus que la terre ne demande ne sert a rien ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimLandHarvestTest, "VoxelSim.Land.WorkAndSeason",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSimLandHarvestTest::RunTest(const FString& Parameters)
{
	FSimWorld World;
	LandTestMakeWorld(World, 11, 20, nullptr, true);             // sans grille : qualite de reference
	if (!TestTrue(TEXT("Des parcelles"), World.Parcels.Num() > 0)) { return false; }
	FSimParcel& P = World.Parcels[0];
	TestEqual(TEXT("Sans grille : qualite de reference"), (int32)P.QualityPerMille, World.LandRules.ReferencePerMille);

	auto DayOf = [&World, &P](int64 DayOfYear, int32 Minutes)     // ble d'un jour, en millioniemes, reste compris
	{
		World.Now = 1000 * SimTime::Year + DayOfYear * SimTime::Day + 18 * SimTime::Hour;
		P.WorkedDay = -1;
		P.WorkedMinutes = 0;
		P.RemainderMicro = 0;
		const int64 Units = HarvestParcel(World, P.Place, Minutes);
		return Units * 1000000 + P.RemainderMicro;
	};
	const int64 January = DayOf(10, 480);
	const int64 July = DayOf(195, 480);
	TestTrue(TEXT("Juillet rend bien plus que janvier"), July > 5 * January && January > 0);
	TestTrue(TEXT("Deux fois moins de travail, deux fois moins de ble"), FMath::Abs(DayOf(195, 240) * 2 - July) <= 2);
	TestEqual(TEXT("Travailler au-dela de ce que la terre demande ne rapporte rien"), DayOf(195, 2000), July);
	TestFalse(TEXT("La terre n'a plus besoin de personne aujourd'hui"), HasParcelWork(World, P, 480));

	// Rien ne se perd a l'arrondi : 960 petites seances valent 20 journees. Du 6 au 25 juillet : la saison ne change pas.
	World.Now = 1000 * SimTime::Year + 186 * SimTime::Day;
	P.RemainderMicro = 0;
	int64 Units = 0;
	for (int32 d = 0; d < 20; ++d)
	{
		for (int32 i = 0; i < 48; ++i) { Units += HarvestParcel(World, P.Place, 10); }
		World.Now += SimTime::Day / 2;                            // deux demi-pas : le deuxieme tombe le meme jour et ne rapporte rien
		Units += HarvestParcel(World, P.Place, 10);
		World.Now += SimTime::Day / 2;
	}
	const int64 Total = Units * 1000000 + P.RemainderMicro;
	TestTrue(TEXT("Dix minutes par dix minutes : le meme total"), FMath::Abs(Total - 20 * July) <= 20 * 48);
	return true;
}

// ---------------- Un cratere n'abime que les cellules touchees, une seule fois, et survit a une sauvegarde ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimLandCraterTest, "VoxelSim.Land.Crater",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSimLandCraterTest::RunTest(const FString& Parameters)
{
	FSimWorld World;
	LandTestMakeWorld(World, 2026, 20, LandTestMap(FSimUniformLand()), true);
	if (!TestTrue(TEXT("Au moins deux parcelles"), World.Parcels.Num() >= 2)) { return false; }
	const FIntPoint Center = World.Parcels[0].CenterMeters();
	TArray<int32> Before;
	for (const FSimParcel& P : World.Parcels) { Before.Add(P.QualityPerMille); }
	const int64 X = (int64)Center.X * 100, Y = (int64)Center.Y * 100, Ground = 10000;

	TestEqual(TEXT("Explosion en l'air : rien"), ApplyCrater(World, FInt64Vector(X, Y, Ground + 3000), 2500), 0);
	TestEqual(TEXT("Galerie profonde : rien"), ApplyCrater(World, FInt64Vector(X, Y, Ground - 3000), 2500), 0);
	const int32 Touched = ApplyCrater(World, FInt64Vector(X, Y, Ground), 2500);   // 25 m de rayon, au milieu du champ
	TestTrue(TEXT("Cratere de 25 m : quelques cellules"), Touched >= 4 && Touched <= 16);
	TestEqual(TEXT("Une ligne sauvegardee par cellule touchee"), World.LandDamage.Num(), Touched);
	TestEqual(TEXT("Le meme trou une seconde fois : rien de neuf"), ApplyCrater(World, FInt64Vector(X, Y, Ground), 2500), 0);

	// 25 m de rayon = 1963 m2 sur 10 000 : le champ perd un cinquieme.
	const int32 Lost = (Before[0] - World.Parcels[0].QualityPerMille) * 1000 / Before[0];
	AddInfo(FString::Printf(TEXT("Cratere de 25 m : %d cellules, qualite %d -> %d (-%d pour mille)"), Touched, Before[0], (int32)World.Parcels[0].QualityPerMille, Lost));
	TestTrue(TEXT("Le champ perd la surface du trou"), Lost > 150 && Lost < 250);
	for (int32 p = 1; p < World.Parcels.Num(); ++p)
	{
		TestEqual(*FString::Printf(TEXT("Parcelle %d intacte"), p), (int32)World.Parcels[p].QualityPerMille, Before[p]);
	}

	// Sauvegarde, puis chargement sur une grille NEUVE : le terrain de base ne connait pas le trou, la sauvegarde si.
	LandTestRun(*this, World, 30);
	TArray<uint8> Bytes;
	{
		FMemoryWriter Writer(Bytes, true);
		TestTrue(TEXT("Sauvegarde"), SerializeSimWorld(Writer, World));
	}
	FSimWorld Loaded;
	Loaded.Params = World.Params;
	Loaded.DailyLife = World.DailyLife;
	Loaded.Catalog = World.Catalog;
	Loaded.Land = LandTestMap(FSimUniformLand());
	{
		FMemoryReader Reader(Bytes, true);
		TestTrue(TEXT("Rechargement"), SerializeSimWorld(Reader, Loaded));
		TestEqual(TEXT("Fichier lu jusqu'au bout"), Reader.Tell(), Reader.TotalSize());
	}
	TestEqual(TEXT("Le champ est toujours troue"), (int32)Loaded.Parcels[0].QualityPerMille, (int32)World.Parcels[0].QualityPerMille);
	LandTestRun(*this, World, 60);
	LandTestRun(*this, Loaded, 60);
	TestTrue(TEXT("Meme suite apres rechargement"), ComputeSimWorldFingerprint(World) == ComputeSimWorldFingerprint(Loaded));
	return true;
}

// ---------------- Les parcelles : une par foyer, jamais sur une maison, l'eau ou le champ d'un autre, meme apres 30 ans ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimLandParcelsTest, "VoxelSim.Land.Parcels",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSimLandParcelsTest::RunTest(const FString& Parameters)
{
	FSimUniformLand Source;
	for (int32 Y = -3000; Y <= 3000; Y += 20) { FSimWaterPoint W; W.X = 480; W.Y = Y; W.SurfaceCm = 9800; W.HalfWidthM = 15; Source.Water.Add(W); }
	FSimWorld World;
	LandTestMakeWorld(World, 77, 60, LandTestMap(Source), true);
	FString Error;
	TestTrue(TEXT("Parcelles valides"), ValidateParcels(World, Error));
	if (!Error.IsEmpty()) { AddError(Error); }

	auto CheckAll = [this, &World](const TCHAR* When)
	{
		for (const FSimParcel& P : World.Parcels)
		{
			for (const FSimLocation& L : World.Locations)
			{
				const FIntPoint C = SimLand::CellOfMeters(L.PositionMeters.X, L.PositionMeters.Y);
				if (L.Id != P.Place && P.Contains(C.X, C.Y)) { AddError(FString::Printf(TEXT("%s : un champ recouvre le lieu %u"), When, L.Id.Value)); }
			}
			for (int32 X = P.CellX; X < P.CellX + P.SizeX; ++X)
			{
				const int32 Middle = X * SimLand::CellMeters + SimLand::CellMeters / 2;
				if (FMath::Abs(Middle - 480) < 25) { AddError(FString::Printf(TEXT("%s : un champ dans la riviere"), When)); }
			}
		}
	};
	CheckAll(TEXT("Depart"));
	const int32 AtStart = World.Parcels.Num();
	AddInfo(DescribeLand(World));

	// 30 ans d'histoire sans vie quotidienne (rapide) : les foyers changent, les terres passent de l'un a l'autre.
	FSimWorld History;
	{
		FSimWorldConfig Config;
		Config.Land = LandTestMap(Source);
		CreateSimWorld(History, LandTestParams(77), FSimRules(), 60, Config);
	}
	AdvanceSimTo(History, History.Now + 30 * SimTime::Year);
	Error.Reset();
	TestTrue(TEXT("30 ans : parcelles valides"), ValidateParcels(History, Error));
	if (!Error.IsEmpty()) { AddError(Error); }
	AddInfo(FString::Printf(TEXT("60 foyers : %d parcelles au depart, %d apres 30 ans"), AtStart, History.Parcels.Num()));
	TestTrue(TEXT("Les terres se transmettent au lieu de s'accumuler"), History.Parcels.Num() <= AtStart * 2);
	return true;
}

// ---------------- Le hasard d'un evenement ne depend plus du nombre d'evenements des autres ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimRandomStableKeyTest, "VoxelSim.World.StableRandom",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSimRandomStableKeyTest::RunTest(const FString& Parameters)
{
	FSimWorld A, B;
	LandTestMakeWorld(A, 31415, 20, nullptr, true);
	LandTestMakeWorld(B, 31415, 20, nullptr, true);
	// Dans B, des evenements sans effet (la mort de personne) decalent le compteur commun : c'est ce que ferait un habitant de plus.
	for (int32 i = 0; i < 37; ++i) { ScheduleEvent(B, B.Now + (i + 1) * SimTime::Hour, ESimEventType::Death, FNpcId()); }
	AdvanceSimTo(A, A.Now + 400 * SimTime::Day);
	AdvanceSimTo(B, B.Now + 400 * SimTime::Day);

	TestTrue(TEXT("Les compteurs different bien"), A.NextEventSeq != B.NextEventSeq);
	TestEqual(TEXT("Meme nombre d'habitants"), A.Population.Num(), B.Population.Num());
	TestEqual(TEXT("Meme chronique"), FormatChronicle(A, 1000), FormatChronicle(B, 1000));
	int32 Different = 0;
	for (int32 i = 0; i < FMath::Min(A.Population.Num(), B.Population.Num()); ++i)
	{
		const FNpcActivity& X = A.Population[i].State.Activity;
		const FNpcActivity& Y = B.Population[i].State.Activity;
		Different += X.Type != Y.Type || X.Location != Y.Location || X.End != Y.End || A.Population[i].State.Job != B.Population[i].State.Job ? 1 : 0;
	}
	TestEqual(TEXT("Chacun fait exactement la meme chose au meme moment"), Different, 0);
	return true;
}

// ---------------- La fiche ne change rien au monde ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimNpcSheetTest, "VoxelSim.Land.SheetIsReadOnly",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSimNpcSheetTest::RunTest(const FString& Parameters)
{
	for (const bool bUtility : { false, true })
	{
		FSimWorld World;
		LandTestMakeWorld(World, 8, 20, LandTestMap(FSimUniformLand()), bUtility);
		AdvanceSimTo(World, World.Now + 3 * SimTime::Day + 10 * SimTime::Hour);
		const uint64 Before = ComputeSimWorldFingerprint(World);
		const FNpcId Id = FindSheetSubject(World);
		const FString Sheet = BuildNpcSheet(World, Id);
		TestTrue(TEXT("La fiche parle de sa terre"), Sheet.Contains(TEXT("Terre du foyer")) && Sheet.Contains(TEXT("fertilite")));
		TestTrue(TEXT("Monde inchange"), ComputeSimWorldFingerprint(World) == Before);
		TestEqual(TEXT("Journal des decisions rendu vide"), World.DecisionLog.Num(), 0);
		TestFalse(TEXT("Journal eteint comme avant"), World.bRecordDecisions);
		AddInfo(Sheet);
		BuildNpcSheet(World, FNpcId());                           // un Id inconnu ne plante pas
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
