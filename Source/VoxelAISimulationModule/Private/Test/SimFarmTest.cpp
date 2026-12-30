#include "Misc/AutomationTest.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/MemoryReader.h"
#include "Catalog/SimCatalog.h"
#include "Sim/SimWorld.h"
#include "Sim/SimNpcSheet.h"
#include "Sim/SimCalendar.h"

#if WITH_DEV_AUTOMATION_TESTS

// =====================================================================
//  Tests de l'annee agricole (roadmap PNJ, phase 2) : champs, meteo, greniers, transports, argent, foyers.
// =====================================================================
namespace
{
	// Noms prefixes "FarmTest" : uniques dans le build unity.

	// Une meteo ecrite a la main : toujours douce. Prouve au passage que la source de meteo se remplace.
	class FFarmTestMildWeather : public ISimWeather
	{
	public:
		virtual FSimWeatherDay DayAt(int64 Day) const override
		{
			FSimWeatherDay W;
			W.MinTempDeciC = 80;
			W.RainMm = Day % 2 == 0 ? 8 : 0;
			return W;
		}
	};

	void FarmTestMakeWorld(FSimWorld& World, uint64 Seed, uint32 Households, bool bMild, TSharedPtr<FSimLandMap> Land = nullptr, int32 FloodExposedDm = -1, bool bCraft = true)
	{
		FPopulationGenParams P;
		P.WorldSeed = Seed;
		P.TownId = 5;
		P.Culture.Value = 1;
		P.Now = 1000 * SimTime::Year;
		FSimWorldConfig Config;
		Config.Catalog = LoadDefaultSimCatalog();
		Config.DailyLife.bUseUtility = true;
		Config.Land = Land;
		if (bMild) { Config.Weather = MakeShared<FFarmTestMildWeather>(); }
		if (FloodExposedDm >= 0)
		{
			Config.Belief.InitialFloodLineDm = FloodExposedDm;     // tous croient que l'eau monte jusque-la, ni plus ni moins
			Config.Belief.InitialFloodSpreadPerMille = 0;
		}
		Config.Craft.bEnabled = bCraft;
		CreateSimWorld(World, P, FSimRules(), Households, Config);
		EnableDailyLife(World);
	}

	// Avance par pas, et verifie a chaque pas : stocks, argent, places, courses.
	bool FarmTestRun(FAutomationTestBase& Test, FSimWorld& World, int32 Days, int32 Step)
	{
		for (int32 d = 0; d < Days; d += Step)
		{
			AdvanceSimTo(World, World.Now + FMath::Min(Step, Days - d) * SimTime::Day);
			FString Error;
			if (!CheckSimInvariants(World, Error))
			{
				Test.AddError(FString::Printf(TEXT("%s : %s"), *SimCalendar::FormatDate(World.Now), *Error));
				return false;
			}
		}
		return true;
	}

	int32 FarmTestAlive(const FSimWorld& World)
	{
		int32 Alive = 0;
		for (const FNpcRecord& R : World.Population) { Alive += IsSimulatedNpc(R) ? 1 : 0; }
		return Alive;
	}

	TArray<uint8> FarmTestSave(FSimWorld& World)
	{
		TArray<uint8> Bytes;
		FMemoryWriter Writer(Bytes, true);
		SerializeSimWorld(Writer, World);
		return Bytes;
	}
}

// ---------------- LE test de la phase : une ville normale tient vingt ans, sans creer ni perdre un denier ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimFarmTwentyYearsTest, "VoxelSim.Farm.TwentyYears",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSimFarmTwentyYearsTest::RunTest(const FString& Parameters)
{
	FSimWorld World;
	FarmTestMakeWorld(World, 4, 40, /*bMild*/ false);             // la vraie meteo simulee, accidents compris
	const int32 Start = FarmTestAlive(World);
	const int64 Money = MoneyWithoutMint(World);
	if (!FarmTestRun(*this, World, 20 * SimCalendar::DaysPerYear, 10)) { return false; }

	const int32 End = FarmTestAlive(World);
	int32 HungerDeaths = 0, Accidents = 0;
	for (const FSimFarmYear& Y : World.FarmYears)
	{
		if (Y.Year == World.FarmYears.Last().Year) { continue; }   // l'annee qui commence n'a pas encore moissonne
		TestTrue(*FString::Printf(TEXT("An %d : une moisson"), Y.Year), Y.HarvestKg > 0);
		HungerDeaths += Y.HungerDeaths;
		for (const int32 Lost : Y.LostKg) { Accidents += Lost > 0 ? 1 : 0; }
	}
	AddInfo(FString::Printf(TEXT("40 foyers, 20 ans : %d habitants au depart, %d a la fin, %d morts de faim, %d accidents"), Start, End, HungerDeaths, Accidents));
	AddInfo(DescribeFarmYears(World, 20));
	TestTrue(TEXT("La ville est toujours la"), End >= Start * 3 / 4);
	TestTrue(TEXT("La faim reste l'exception : moins d'un habitant sur cinq en vingt ans"), HungerDeaths < Start / 5);
	TestTrue(TEXT("Il y a eu de vrais accidents"), Accidents >= 5);
	TestEqual(TEXT("Argent total inchange"), MoneyWithoutMint(World), Money);

	// La jachere et le fumier tiennent la terre : elle n'est ni morte ni neuve.
	int64 Soil = 0;
	for (const FSimParcel& P : World.Parcels) { for (const FSimSole& S : P.Soles) { Soil += S.Soil; } }
	Soil /= FMath::Max(1, World.Parcels.Num() * FFarmRules::NumSoles);
	AddInfo(FString::Printf(TEXT("Force moyenne de la terre : %lld pour mille"), Soil));
	TestTrue(TEXT("La terre ne s'epuise pas"), Soil > 500);
	return true;
}

// ---------------- Manger les semences reduit la recolte suivante ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimFarmSeedsEatenTest, "VoxelSim.Farm.SeedsEaten",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSimFarmSeedsEatenTest::RunTest(const FString& Parameters)
{
	// Quatre villages jumeaux, meteo douce. Dans B, C et D, un seul foyer perd tout sauf ses semences, et n'a plus ni argent ni credit.
	// B est seul au monde : ni aumone de la halle, ni don des voisins (phase 8). La halle de C fait l'aumone. D n'a que ses voisins.
	FSimWorld A, B, C, D;
	// Sans la phase 10A : l'essai compare deux moissons a 10 % pres, et ses betes, son foin et ses metiers font bouger les bras d'un village a l'autre.
	for (FSimWorld* W : { &A, &B, &C, &D }) { FarmTestMakeWorld(*W, 2026, 20, true, nullptr, -1, false); }
	B.Economy.AlmsFromPerMille = MAX_int32;
	D.Economy.AlmsFromPerMille = MAX_int32;
	B.Bond.bServices = false;
	for (FSimWorld* W : { &A, &B, &C, &D }) { W->Conflict.bEnabled = false; }   // phase 9 : ni vol non plus. Sinon il vole avant de manger ses semences (essai Crime.HungryStealBeforeSeeds)
	const FLocationId HomeId = A.Parcels[0].Home;
	for (FSimWorld* W : { &B, &C, &D })
	{
		FSimLocation& Home = *SimStock::Find(*W, HomeId);
		const FHomeFood Food = CountHomeFood(*W, Home);
		for (int32 c = 1; c < (int32)ECrop::Count; ++c) { SimStock::Destroy(*W, Home, W->Eco.Crop[c], Food.FreeKg[c]); }
		for (const FGoodIndex Good : W->Eco.Foods) { SimStock::Destroy(*W, Home, Good, MAX_int32); }
		PayMoney(Home, *SimStock::Find(*W, W->Eco.Hall), Home.Money + 2 * HomeCredit(*W, Home.Mouths));   // une dette qu'un petit gain n'efface pas
		TestTrue(TEXT("Il lui reste ses semences"), CountHomeFood(*W, Home).ReservedKg > 50);
	}
	TestEqual(TEXT("Halle fermee : pas d'aumone"), AlmsKg(B, *SimStock::Find(B, HomeId), CountHomeFood(B, *SimStock::Find(B, HomeId))), 0);
	TestTrue(TEXT("Halle pleine : l'aumone"), AlmsKg(C, *SimStock::Find(C, HomeId), CountHomeFood(C, *SimStock::Find(C, HomeId))) > 0);

	if (!FarmTestRun(*this, A, 300, 5) || !FarmTestRun(*this, B, 300, 5) || !FarmTestRun(*this, C, 300, 5) || !FarmTestRun(*this, D, 300, 5)) { return false; }   // apres les deux moissons
	AddInfo(DescribeFarmYears(B, 2));
	for (const FNpcRecord& R : B.Population) { if (IsSimulatedNpc(R) && R.State.Home == HomeId) { AddInfo(BuildNpcSheet(B, R.Identity.Id)); break; } }
	const FSimParcel* PA = FindParcel(A, HomeId);
	const FSimParcel* PB = FindParcel(B, HomeId);
	if (!TestTrue(TEXT("Le champ existe des deux cotes"), PA && PB)) { return false; }
	const int32 Eaten = B.FarmYears[0].SeedEatenKg - A.FarmYears[0].SeedEatenKg;
	AddInfo(FString::Printf(TEXT("Semences mangees : %d kg. Moisson du foyer : %d kg, contre %d chez son jumeau"), Eaten, (int32)PB->YearHarvest, (int32)PA->YearHarvest));
	TestTrue(TEXT("Affame et sans un sou, il a mange ses semences"), Eaten > 0);
	TestTrue(TEXT("Sa moisson suivante est plus petite"), PB->YearHarvest < PA->YearHarvest * 9 / 10);
	const int32 EatenD = D.FarmYears[0].SeedEatenKg - A.FarmYears[0].SeedEatenKg;
	AddInfo(FString::Printf(TEXT("Avec ses voisins seulement : %d kg de semences mangees, %d dons"), EatenD, D.CoupleStats.FoodGiven));
	TestTrue(TEXT("Nourri par ses voisins, il en mange bien moins"), D.CoupleStats.FoodGiven > 0 && EatenD < Eaten / 2);
	TestEqual(TEXT("Nourri par la halle, il garde ses semences"), C.FarmYears[0].SeedEatenKg, A.FarmYears[0].SeedEatenKg);
	return true;
}

// ---------------- Les accidents : chacun a sa cause, sa place et sa victime ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimFarmAccidentsTest, "VoxelSim.Farm.Accidents",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSimFarmAccidentsTest::RunTest(const FString& Parameters)
{
	// Une riviere nord-sud en x = 0, son eau a 98 m. La plaine est a 100 m au bord et monte de 2 % vers l'est.
	FSimUniformLand Valley;
	Valley.RiseEastPerMille = 20;
	for (int32 Y = -3000; Y <= 3000; Y += 20) { FSimWaterPoint W; W.Y = Y; W.SurfaceCm = 9800; W.HalfWidthM = 10; Valley.Water.Add(W); }
	const TSharedPtr<FSimLandMap> Map = MakeShared<FSimLandMap>();
	BuildLandAround(*Map, Valley, FLandRules(), FIntPoint(160, 100), 2600);
	FSimWorld World;
	// Les foyers ne voient pas la crue (phase 3 : sinon personne ne cultive la berge) : ce test regarde ce qu'elle fait aux champs.
	FarmTestMakeWorld(World, 12, 40, true, Map, 0);
	AdvanceSimTo(World, World.Now + 170 * SimTime::Day);          // 20 juin : tout est sur pied, rien n'est coupe

	auto Lost = [&World](ECropLoss Cause) { return CurrentFarmYear(World).LostKg[(int32)Cause]; };
	auto Standing = [&World](const FSimParcel& P)
	{
		int32 Kg = 0;
		for (int32 s = 0; s < FFarmRules::NumSoles; ++s) { Kg += SoleYieldKg(World.Farm, P, s); }
		return Kg;
	};
	for (int32 c = 0; c < (int32)ECropLoss::Count; ++c) { TestEqual(TEXT("Meteo douce : aucune perte"), Lost((ECropLoss)c), 0); }

	// 1) Grele : un disque. Le champ touche perd, celui d'a cote non.
	const FSimParcel& Hit = World.Parcels[0];
	const FSimParcel* Far = nullptr;
	for (const FSimParcel& P : World.Parcels)
	{
		const FIntPoint D = P.CenterMeters() - Hit.CenterMeters();
		if (FMath::Abs(D.X) > 200 || FMath::Abs(D.Y) > 200) { Far = &P; break; }
	}
	if (!TestNotNull(TEXT("Un champ plus loin"), Far)) { return false; }
	const int32 HitBefore = Standing(Hit), FarBefore = Standing(*Far);
	TestTrue(TEXT("Il y a du grain sur pied"), HitBefore > 0 && FarBefore > 0);
	FSimWeatherDay Hail;
	Hail.HailPerMille = 500;
	Hail.HailRadiusM = 100;
	Hail.HailOffsetM = Hit.CenterMeters() - World.VillageCenterMeters;
	ApplyWeatherToCrops(World, Hail);
	TestTrue(TEXT("Grele : la moitie est hachee"), FMath::Abs(Standing(Hit) * 2 - HitBefore) <= HitBefore / 20);
	TestEqual(TEXT("Grele : rien a 200 m"), Standing(*Far), FarBefore);
	TestTrue(TEXT("Grele : comptee a part"), Lost(ECropLoss::Hail) > 0 && Lost(ECropLoss::Frost) == 0);

	// 2) Crue : les cellules basses seulement.
	TArray<int32> Before;
	for (const FSimParcel& P : World.Parcels) { Before.Add(Standing(P)); }
	FSimWeatherDay Flood;
	Flood.FloodDm = 40;                                           // l'eau monte a 102 m : jusqu'a 100 m du lit
	ApplyWeatherToCrops(World, Flood);
	int32 Wet = 0, Dry = 0;
	for (int32 p = 0; p < World.Parcels.Num(); ++p)
	{
		const bool bLost = Standing(World.Parcels[p]) < Before[p];
		Wet += bLost ? 1 : 0;
		Dry += bLost ? 0 : 1;
		if (bLost) { TestTrue(TEXT("Crue : seulement pres de la riviere"), World.Parcels[p].CellX * SimLand::CellMeters < 200); }
	}
	AddInfo(FString::Printf(TEXT("Crue de 4 m : %d champs touches, %d au sec"), Wet, Dry));
	TestTrue(TEXT("Crue : des champs noyes, les autres non"), Wet > 0 && Dry > 0);

	// 3) Secheresse : il faut d'abord que le sol se vide. Un jour sans pluie ne fait rien, deux mois si.
	FSimWeatherDay Sun;
	ApplyWeatherToCrops(World, Sun);
	TestEqual(TEXT("Un jour sec : rien"), Lost(ECropLoss::Drought), 0);
	for (int32 d = 0; d < 60; ++d) { ApplyWeatherToCrops(World, Sun); }
	TestTrue(TEXT("Deux mois secs : la recolte souffre"), Lost(ECropLoss::Drought) > 0);

	// 4) Gel : le seigle resiste mieux que le ble.
	TestTrue(TEXT("Le seigle craint moins le gel"), World.Farm.Crops[(int32)ECrop::Rye].FrostPerMille < World.Farm.Crops[(int32)ECrop::Wheat].FrostPerMille);
	FSimWeatherDay Frost;
	Frost.MinTempDeciC = -200;
	Frost.RainMm = 100;                                           // sol plein d'eau : la perte vient du gel, pas de la soif
	const int32 DroughtBefore = Lost(ECropLoss::Drought);
	ApplyWeatherToCrops(World, Frost);
	TestTrue(TEXT("Gel : compte a part"), Lost(ECropLoss::Frost) > 0 && Lost(ECropLoss::Drought) == DroughtBefore);
	return true;
}

// ---------------- La meteo simple : meme jour, meme reponse ; chaque accident arrive, aucun n'est la regle ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimFarmWeatherTest, "VoxelSim.Farm.Weather",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSimFarmWeatherTest::RunTest(const FString& Parameters)
{
	const FSimSimpleWeather W(99), Same(99), Other(100);
	const int64 First = 1000 * (int64)SimCalendar::DaysPerYear;
	const int32 Years = 100;
	int32 Hail = 0, Flood = 0, SpringFrost = 0, Different = 0;
	int64 Rain = 0;
	for (int64 k = 0; k < Years * SimCalendar::DaysPerYear; ++k)
	{
		const FSimWeatherDay D = W.DayAt(First + k);
		Rain += D.RainMm;
		Hail += D.HailPerMille > 0 ? 1 : 0;
		Flood += D.FloodDm > 0 ? 1 : 0;
		const int32 DayOfYear = (int32)(k % SimCalendar::DaysPerYear);
		SpringFrost += DayOfYear >= 90 && DayOfYear < 151 && D.MinTempDeciC < -20 ? 1 : 0;
		Different += D.RainMm != Other.DayAt(First + k).RainMm ? 1 : 0;
	}
	AddInfo(FString::Printf(TEXT("Par an : %lld mm de pluie ; en cent ans : %d greles, %d jours de crue, %d gelees de printemps"), Rain / Years, Hail, Flood, SpringFrost));
	TestTrue(TEXT("Grele : de temps en temps"), Hail > 20 && Hail < 300);
	TestTrue(TEXT("Crue : de temps en temps"), Flood > 5 && Flood < 1500);
	TestTrue(TEXT("Gelee de printemps : de temps en temps"), SpringFrost > 5 && SpringFrost < 400);
	TestTrue(TEXT("Une autre graine, un autre temps"), Different > 1000);
	for (int64 k = 2000; k > 0; k -= 7)                           // a rebours : l'ordre de lecture ne compte pas
	{
		const FSimWeatherDay X = W.DayAt(First + k), Y = Same.DayAt(First + k);
		if (X.RainMm != Y.RainMm || X.MinTempDeciC != Y.MinTempDeciC || X.FloodDm != Y.FloodDm || X.HailPerMille != Y.HailPerMille || X.HailOffsetM != Y.HailOffsetM)
		{
			AddError(TEXT("Le meme jour a donne deux reponses"));
			break;
		}
	}
	return true;
}

// ---------------- Les transports : le grain va du champ a la maison sur le dos de quelqu'un, et rien ne se perd en route ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimFarmTransportTest, "VoxelSim.Farm.Transport",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSimFarmTransportTest::RunTest(const FString& Parameters)
{
	FSimWorld World;
	FarmTestMakeWorld(World, 31, 20, true);
	const FSimParcel& P = World.Parcels[0];
	FSimLocation& Place = *SimStock::Find(World, P.Place);
	FSimLocation& Home = *SimStock::Find(World, P.Home);
	const FGoodIndex Wheat = World.Eco.Crop[(int32)ECrop::Wheat];

	// 1) La fonction : une charge, pas plus, et la somme ne change pas.
	SimStock::Produce(World, Place, Wheat, 1000);
	const int32 Both = SimStock::Count(Place, Wheat) + SimStock::Count(Home, Wheat);
	const int32 HomeBefore = SimStock::Count(Home, Wheat);
	const bool bCart = SimStock::Count(Home, World.Eco.Team) > 0;
	const int32 Grams = ExecuteErrand(World, P.Place, P.Home);
	TestEqual(TEXT("Une charge"), Grams, bCart ? World.Economy.CartLoadG : World.Economy.PersonLoadG);
	TestEqual(TEXT("Arrivee a la maison"), SimStock::Count(Home, Wheat) - HomeBefore, Grams / 1000);
	TestEqual(TEXT("Rien de perdu"), SimStock::Count(Place, Wheat) + SimStock::Count(Home, Wheat), Both);

	// 2) La vie : sans que personne le demande, le foyer vide son champ.
	int32 Carrying = 0;
	for (int32 h = 0; h < 20 * 24; ++h)
	{
		AdvanceSimTo(World, World.Now + SimTime::Hour);
		for (const FNpcRecord& R : World.Population)
		{
			Carrying += IsSimulatedNpc(R) && R.State.Activity.Type == ENpcActivity::Carry && R.State.Activity.Via == P.Place ? 1 : 0;
		}
	}
	TestTrue(TEXT("On a vu des porteurs"), Carrying > 0);
	TestTrue(TEXT("Le champ est vide, ou presque"), SimStock::Count(Place, Wheat) < 40);
	FString Error;
	if (!CheckSimInvariants(World, Error)) { AddError(Error); }
	return true;
}

// ---------------- Les foyers : un jeune couple part si la maison est pleine ; un vieillard sans rien rejoint les siens ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimFarmHouseholdsTest, "VoxelSim.Farm.Households",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSimFarmHouseholdsTest::RunTest(const FString& Parameters)
{
	FSimWorld World;
	FarmTestMakeWorld(World, 7, 60, true);
	const int64 Money = MoneyWithoutMint(World);

	// Tout un village sans maison vide : on vide la derniere en envoyant ses habitants chez un voisin.
	const FLocationId Host = World.Parcels[0].Home;
	FLocationId Empty;
	for (const FSimLocation& L : World.Locations) { if (L.Kind == ELocationKind::House && L.Id != Host && FindParcel(World, L.Id) && L.Mouths > 0) { Empty = L.Id; } }
	FNpcRecord* Man = nullptr;
	FNpcRecord* Woman = nullptr;
	for (FNpcRecord& R : World.Population)
	{
		if (!IsSimulatedNpc(R) || R.State.Home != Empty) { continue; }
		SetHome(World, R, Host);
	}
	CountMouths(World);
	for (FNpcRecord& R : World.Population)
	{
		const int32 Age = R.GetAgeYears(World.Now);
		if (!IsSimulatedNpc(R) || R.State.Home != Host || Age < 18) { continue; }
		if (R.Identity.Sex == ENpcSex::Male && !Man) { Man = &R; }
		if (R.Identity.Sex != ENpcSex::Male && !Woman) { Woman = &R; }
	}
	if (!TestTrue(TEXT("Une maison pleine, une vide, un couple"), Empty.IsValid() && Man && Woman)) { return false; }
	const int32 Crowd = FindLocation(World, Host)->Mouths;
	SettleCouple(World, *Man, *Woman);
	AddInfo(FString::Printf(TEXT("Ils etaient %d dans la maison %u ; le couple vit en %u"), Crowd, Host.Value, Man->State.Home.Value));
	TestTrue(TEXT("Le couple a pris une ferme vide"), Man->State.Home != Host && Man->State.Home == Woman->State.Home);
	TestTrue(TEXT("Avec sa part du grenier"), CountHomeFood(World, *FindLocation(World, Man->State.Home)).TotalFreeKg > 0);
	TestEqual(TEXT("Argent inchange"), MoneyWithoutMint(World), Money);

	// Plus personne ne vit dans une maison sans terre ni metier s'il a un proche qui a de quoi.
	CountMouths(World);
	JoinKin(World);
	TArray<uint8> Living;
	Living.SetNumZeroed(World.Locations.Num());
	for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.State.Job.IsValid()) { Living[(int32)R.State.Home.Value - 1] = 1; } }
	for (const FSimParcel& P : World.Parcels) { Living[(int32)P.Home.Value - 1] = 1; }
	for (const FNpcRecord& R : World.Population)
	{
		if (!IsSimulatedNpc(R) || Living[(int32)R.State.Home.Value - 1]) { continue; }
		const TArray<uint32>* Children = World.ChildrenByParent.Find(R.Identity.Id.Value);
		for (int32 k = 0; Children && k < Children->Num(); ++k)
		{
			FNpcId Id;
			Id.Value = (*Children)[k];
			const FNpcRecord* Child = World.FindNpc(Id);
			TestFalse(TEXT("Un enfant qui a de quoi vivre laisse son parent seul"), Child && IsSimulatedNpc(*Child) && Living[(int32)Child->State.Home.Value - 1] != 0);
		}
	}
	return true;
}

// ---------------- Sauver en pleine moisson, recharger : la suite est la meme, octet pour octet ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimFarmSaveTest, "VoxelSim.Farm.SaveDuringHarvest",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSimFarmSaveTest::RunTest(const FString& Parameters)
{
	FSimWorld World;
	FarmTestMakeWorld(World, 55, 20, false);
	AdvanceSimTo(World, World.Now + 215 * SimTime::Day + 11 * SimTime::Hour);   // debut aout, onze heures : des gens au champ et sur la route
	TArray<uint8> Bytes = FarmTestSave(World);

	FSimWorld Loaded;
	Loaded.Params = World.Params;
	Loaded.DailyLife = World.DailyLife;
	Loaded.Catalog = World.Catalog;
	{
		FMemoryReader Reader(Bytes, true);
		if (!TestTrue(TEXT("Rechargement"), SerializeSimWorld(Reader, Loaded))) { return false; }
		TestEqual(TEXT("Fichier lu jusqu'au bout"), Reader.Tell(), Reader.TotalSize());
	}
	TestTrue(TEXT("Sauver ce qu'on vient de charger rend le meme fichier"), FarmTestSave(Loaded) == Bytes);
	if (!FarmTestRun(*this, World, 200, 10) || !FarmTestRun(*this, Loaded, 200, 10)) { return false; }
	TestTrue(TEXT("200 jours plus tard : meme monde, octet pour octet"), FarmTestSave(Loaded) == FarmTestSave(World));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
