#include "Misc/AutomationTest.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/MemoryReader.h"
#include "Catalog/SimCatalog.h"
#include "Sim/SimWorld.h"
#include "Sim/SimNpcSheet.h"
#include "Sim/SimCalendar.h"

#if WITH_DEV_AUTOMATION_TESTS

// =====================================================================
//  Tests de la phase 3 : choisir et tenir une terre.
// =====================================================================
namespace
{
	// Noms prefixes "TenureTest" : uniques dans le build unity.

	FPopulationGenParams TenureTestParams(uint64 Seed)
	{
		FPopulationGenParams P;
		P.WorldSeed = Seed;
		P.TownId = 5;
		P.Culture.Value = 1;
		P.Now = 1000 * SimTime::Year;
		return P;
	}

	TSharedPtr<FSimLandMap> TenureTestMap(const FSimUniformLand& Source, const FIntPoint& Center = FIntPoint(160, 100), int32 RadiusM = 3200)
	{
		TSharedPtr<FSimLandMap> Map = MakeShared<FSimLandMap>();
		BuildLandAround(*Map, Source, FLandRules(), Center, RadiusM);
		return Map;
	}

	void TenureTestMakeWorld(FSimWorld& World, uint64 Seed, uint32 Households, TSharedPtr<FSimLandMap> Land, const FTenureRules& Tenure, bool bPresent,
		const FBeliefRules& Belief = FBeliefRules())
	{
		FSimWorldConfig Config;
		Config.Belief = Belief;
		Config.Catalog = LoadDefaultSimCatalog();
		Config.DailyLife.bUseUtility = true;
		Config.Land = Land;
		Config.Tenure = Tenure;
		CreateSimWorld(World, TenureTestParams(Seed), FSimRules(), Households, Config);
		if (bPresent) { EnableDailyLife(World); }
	}

	// Le premier foyer paysan du tableau : sa maison.
	FLocationId TenureTestPeasantHome(const FSimWorld& World)
	{
		const FSimJobDef* Land = World.Jobs.FindByPredicate([](const FSimJobDef& J) { return J.bWorksLand; });
		for (const FNpcRecord& R : World.Population)
		{
			if (Land && IsSimulatedNpc(R) && R.State.Job == Land->Id) { return R.State.Home; }
		}
		return FLocationId();
	}

	// La terre etait toute batie a la creation : personne n'a rien eu. On l'ouvre maintenant, a l'est de MinCellX seulement.
	void TenureTestOpenLand(FSimWorld& World, int32 MinCellX)
	{
		for (FSimLandTile& T : World.Land->Tiles)
		{
			for (int32 i = 0; i < SimLand::TileCells * SimLand::TileCells; ++i)
			{
				const int32 CellX = T.Tile.X * SimLand::TileCells + i % SimLand::TileCells;
				if (T.Cells[i].Use == ELandUse::Building && CellX >= MinCellX) { T.Cells[i].Use = ELandUse::Free; }
			}
		}
	}

	int32 TenureTestExposed(const FSimWorld& World, const FSimParcel& P)
	{
		int32 Exposed = 0;
		for (int32 Y = P.CellY; Y < P.CellY + P.SizeY; ++Y)
		{
			for (int32 X = P.CellX; X < P.CellX + P.SizeX; ++X)
			{
				const FSimLandCell* C = World.Land->Find(FIntPoint(X, Y));
				Exposed += C && C->AboveWaterDm != SimLand::WaterFar && C->AboveWaterDm < World.Tenure.FloodExposedDm ? 1 : 0;
			}
		}
		return Exposed * 1000 / FMath::Max(1, (int32)P.SizeX * P.SizeY);
	}

	int32 TenureTestCount(const FSimWorld& World, EChronicleType Type)
	{
		int32 N = 0;
		for (const FChronicleEntry& E : World.Chronicle) { N += E.Type == Type ? 1 : 0; }
		return N;
	}
}

// ---------------- Deux caracteres opposes choisissent differemment ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimTenureCharacterTest, "VoxelSim.Tenure.Character",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSimTenureCharacterTest::RunTest(const FString& Parameters)
{
	// A la creation, tout est bati : personne n'a de terre. On regarde ou est la maison, puis on pose la vallee autour d'elle.
	FSimUniformLand Built;
	Built.Uses.Add({ FIntRect(-100000, -100000, 100000, 100000), ELandUse::Building });
	FSimWorld Probe;
	TenureTestMakeWorld(Probe, 31, 30, TenureTestMap(Built), FTenureRules(), false);
	// Le foyer paysan le plus a l'ouest : la riviere passe a l'ouest de chez lui, donc hors du village. Au centre, le limon serait sous les maisons.
	const FSimJobDef* LandJob = Probe.Jobs.FindByPredicate([](const FSimJobDef& J) { return J.bWorksLand; });
	FLocationId Home;
	for (const FNpcRecord& R : Probe.Population)
	{
		const FSimLocation* L = LandJob && IsSimulatedNpc(R) && R.State.Job == LandJob->Id ? FindLocation(Probe, R.State.Home) : nullptr;
		if (L && (!Home.IsValid() || L->PositionMeters.X < FindLocation(Probe, Home)->PositionMeters.X)) { Home = L->Id; }
	}
	if (!TestTrue(TEXT("Un foyer paysan"), Home.IsValid())) { return false; }
	const FIntVector HomeM = FindLocation(Probe, Home)->PositionMeters;

	// Une riviere nord-sud a l'ouest de sa maison. Sur ses bords, un limon riche mais noye par les crues ; plus loin, du sable sec.
	FSimUniformLand Valley;
	// Tout est cale sur les blocs de 9 cellules : la bande de limon est exactement la rangee de blocs a l'ouest de la maison.
	const int32 BlockX = SimLand::FloorDiv(SimLand::CellOfMeters(HomeM.X, HomeM.Y).X, 9) * 9;   // premiere cellule du bloc de la maison
	const int32 LoamCellX = BlockX - 9;
	const int32 RiverX = LoamCellX * SimLand::CellMeters - 30;     // 30 m a l'ouest du limon : la berge n'est pas dans l'eau
	Valley.RiseEastPerMille = 10;                                  // 1 % : le limon est a moins de 2 m au-dessus de l'eau, le sable au-dessus
	Valley.BaseAltitudeCm = 9900 - RiverX;                         // 99 m au bord de l'eau (1 cm par metre)
	Valley.EastSoilFromM = BlockX * SimLand::CellMeters;
	Valley.EastSoil = ELandSoil::Sand;
	for (int32 Y = HomeM.Y - 4000; Y <= HomeM.Y + 4000; Y += 20) { FSimWaterPoint W; W.X = RiverX; W.Y = Y; W.SurfaceCm = 9900; W.HalfWidthM = 10; Valley.Water.Add(W); }
	Valley.Uses = Built.Uses;
	AddInfo(FString::Printf(TEXT("Maison en (%d, %d) m, riviere en x = %d m, limon jusqu'a x = %d m"), HomeM.X, HomeM.Y, RiverX, Valley.EastSoilFromM));

	// Ici on compare deux CARACTERES : les croyances sont exactes et les memes pour tous (la crue ordinaire monte a 2 m).
	FBeliefRules Exact;
	Exact.QualityErrorPerMille = 0;
	Exact.InitialFloodLineDm = 20;
	Exact.InitialFloodSpreadPerMille = 0;
	Exact.InitialBadHeardMax = 0;
	Exact.InitialYearsKnown = 0;                                  // un village neuf : risque de depart (1 + 0) / (5 + 0), comme en phase 3
	int32 Exposed[2] = {};
	int32 TopExposed[2] = {};
	FIntPoint Chosen[2];
	for (int32 k = 0; k < 2; ++k)
	{
		FSimWorld World;
		TenureTestMakeWorld(World, 31, 30, TenureTestMap(Built), FTenureRules(), true, Exact);
		TestEqual(TEXT("Tout etait bati : aucune parcelle"), World.Parcels.Num(), 0);
		TestTrue(TEXT("La meme maison au meme endroit"), FindLocation(World, Home) && FindLocation(World, Home)->PositionMeters == HomeM);
		World.Land = TenureTestMap(Valley, FIntPoint(HomeM.X, HomeM.Y));   // la vallee, toute batie elle aussi : rien ne change pour le village
		TenureTestOpenLand(World, LoamCellX);   // l'autre rive n'est pas a ce village
		const FNpcId Head = HouseholdHead(World, Home);
		World.FindNpc(Head)->Identity.Personality[(int32)EPersonalityAxis::Courage] = k == 0 ? 100 : -100;
		TestEqual(TEXT("Prudence du chef"), HouseholdPrudence(World, Home), k == 0 ? 0 : World.Tenure.PrudenceMaxPerMille);
		TArray<FLandOption> Options;
		EvaluateLandOptions(World, Home, Options);
		if (!TestTrue(TEXT("Des options"), Options.Num() > 1)) { return false; }
		TopExposed[k] = Options[0].ExposedPerMille;
		for (int32 o = 0; o < Options.Num() && o < 4; ++o) { AddInfo(FString::Printf(TEXT("%s : %s"), k == 0 ? TEXT("hardi") : TEXT("prudent"), *FormatLandOption(Options[o]))); }

		const int64 Money = MoneyWithoutMint(World);
		ReconsiderLand(World, ELandTrigger::Landless);
		TestEqual(TEXT("L'argent ne se cree pas en partageant la terre"), MoneyWithoutMint(World), Money);
		const FSimParcel* P = FindParcel(World, Home);
		if (!TestNotNull(TEXT("Le foyer a une terre"), P)) { return false; }
		Exposed[k] = TenureTestExposed(World, *P);
		Chosen[k] = FIntPoint(P->CellX, P->CellY);
		const FSimLandChoice* C = FindLandChoice(World, Home);
		if (TestNotNull(TEXT("Raisons gardees"), C))
		{
			AddInfo(FormatLandChoice(World, *C));
			TestTrue(TEXT("Les raisons disent ce qui a ete choisi"), C->Chosen == Chosen[k] && C->Term[0] != ELandTerm::None && C->Options > 1);
		}
		AddInfo(DescribeLandChoices(World));
		FString Error;
		TestTrue(TEXT("Parcelles valides"), ValidateParcels(World, Error) && ValidateTenure(World, Error));
		if (!Error.IsEmpty()) { AddError(Error); }
	}
	AddInfo(FString::Printf(TEXT("Hardi : champ en (%d, %d), expose a %d pour mille ; prudent : (%d, %d), expose a %d pour mille"),
		Chosen[0].X, Chosen[0].Y, Exposed[0], Chosen[1].X, Chosen[1].Y, Exposed[1]));
	// Ce que chacun prefere, seul devant ses options ; puis ce qu'il obtient, ses voisins ayant choisi aussi.
	TestTrue(TEXT("Le hardi prefere le limon expose, le prudent la terre sure"), TopExposed[0] > 500 && TopExposed[1] == 0);
	TestTrue(TEXT("Deux caracteres opposes obtiennent deux terres differentes"), Chosen[0] != Chosen[1]);
	TestTrue(TEXT("Le hardi cultive le limon expose, le prudent la terre sure"), Exposed[0] > 500 && Exposed[1] == 0);
	return true;
}

// ---------------- Jamais deux fois la meme terre ; jamais un champ sur une maison, une route ou la riviere ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimTenureNoOverlapTest, "VoxelSim.Tenure.NoOverlap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSimTenureNoOverlapTest::RunTest(const FString& Parameters)
{
	// Une riviere, deux routes, des batiments et un bois a l'est. 80 foyers : la terre proche ne suffit pas a tous.
	FSimUniformLand Source;
	for (int32 Y = -4000; Y <= 4000; Y += 20) { FSimWaterPoint W; W.X = 480; W.Y = Y; W.SurfaceCm = 9800; W.HalfWidthM = 15; Source.Water.Add(W); }
	Source.Uses.Add({ FIntRect(-200, 4, 200, 5), ELandUse::Road });       // une route est-ouest
	Source.Uses.Add({ FIntRect(-6, -200, -5, 200), ELandUse::Road });     // une route nord-sud
	Source.Uses.Add({ FIntRect(30, -10, 34, -6), ELandUse::Building });   // une grange au milieu des champs
	Source.ForestFromEastM = 1500;
	const TSharedPtr<FSimLandMap> Map = TenureTestMap(Source);
	const TSharedPtr<FSimLandMap> Pristine = TenureTestMap(Source);   // la meme terre, jamais touchee : ce qu'elle etait avant les champs

	FSimWorld World;
	TenureTestMakeWorld(World, 77, 80, Map, FTenureRules(), true);
	const int64 Money = MoneyWithoutMint(World);
	auto Check = [this, &World, &Pristine](const TCHAR* When)
	{
		FString Error;
		if (!CheckSimInvariants(World, Error)) { AddError(FString::Printf(TEXT("%s : %s"), When, *Error)); return; }   // une terre par foyer, aucune cellule a deux
		for (const FSimParcel& P : World.Parcels)
		{
			for (int32 Y = P.CellY; Y < P.CellY + P.SizeY; ++Y)
			{
				for (int32 X = P.CellX; X < P.CellX + P.SizeX; ++X)
				{
					const FSimLandCell* C = Pristine->Find(FIntPoint(X, Y));
					if (!C || C->Use == ELandUse::Building || C->Use == ELandUse::Road || C->Use == ELandUse::Water)
					{
						AddError(FString::Printf(TEXT("%s : un champ sur %s en (%d, %d)"), When, C ? LandUseName(C->Use) : TEXT("rien"), X, Y));
						return;
					}
				}
			}
			for (const FSimLocation& L : World.Locations)
			{
				const FIntPoint C = SimLand::CellOfMeters(L.PositionMeters.X, L.PositionMeters.Y);
				if (L.Id != P.Place && P.Contains(C.X, C.Y)) { AddError(FString::Printf(TEXT("%s : un champ recouvre le lieu %u"), When, L.Id.Value)); return; }
			}
		}
	};
	Check(TEXT("Depart"));
	const int32 AtStart = World.Parcels.Num();
	for (int32 Season = 0; Season < 8; ++Season)                 // deux ans : huit reconsiderations
	{
		for (int32 d = 0; d < 91; d += 7)
		{
			AdvanceSimTo(World, World.Now + 7 * SimTime::Day);
			FString Error;
			if (!CheckSimInvariants(World, Error)) { AddError(FString::Printf(TEXT("%s : %s"), *SimCalendar::FormatDate(World.Now), *Error)); return false; }
		}
		Check(*SimCalendar::FormatDate(World.Now));
	}
	TestEqual(TEXT("Argent constant"), MoneyWithoutMint(World), Money);
	AddInfo(FString::Printf(TEXT("80 foyers : %d parcelles au depart, %d apres deux ans, %d friches"), AtStart, World.Parcels.Num(), World.WildPlots.Num()));
	AddInfo(DescribeLandChoices(World));
	AddInfo(DescribeLand(World));
	return true;
}

// ---------------- La meme terre pour deux : negociation, sinon arbitrage, sans violence ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimTenureDisputeTest, "VoxelSim.Tenure.Dispute",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSimTenureDisputeTest::RunTest(const FString& Parameters)
{
	// Tout est bati, sauf deux blocs que l'on ouvre : tous les foyers paysans veulent le meilleur.
	FSimUniformLand Source;
	Source.Uses.Add({ FIntRect(-100000, -100000, 100000, 100000), ELandUse::Building });
	FSimWorld World;
	TenureTestMakeWorld(World, 5, 40, TenureTestMap(Source), FTenureRules(), true);
	const FIntPoint Block(World.LandRules.ParcelCellsX, World.LandRules.ParcelCellsY);
	const FIntPoint Center = SimLand::CellOfMeters(World.VillageCenterMeters.X, World.VillageCenterMeters.Y);
	// Deux blocs vides de tout lieu, a l'est du village.
	TArray<FIntPoint> Open;
	for (int32 bx = SimLand::FloorDiv(Center.X, Block.X) + 4; Open.Num() < 2; ++bx)
	{
		const FIntPoint Origin(bx * Block.X, SimLand::FloorDiv(Center.Y, Block.Y) * Block.Y);
		bool bEmpty = true;
		for (const FSimLocation& L : World.Locations)
		{
			const FIntPoint C = SimLand::CellOfMeters(L.PositionMeters.X, L.PositionMeters.Y);
			bEmpty &= !(C.X >= Origin.X && C.X < Origin.X + Block.X && C.Y >= Origin.Y && C.Y < Origin.Y + Block.Y);
		}
		if (bEmpty) { Open.Add(Origin); }
	}
	for (const FIntPoint& O : Open) { MarkLandCells(World, O.X, O.Y, Block.X, Block.Y, ELandUse::Free); }

	const int64 Money = MoneyWithoutMint(World);
	const int32 Opinions = World.Opinions.Num();
	ReconsiderLand(World, ELandTrigger::Landless);
	TestEqual(TEXT("Deux blocs, deux parcelles"), World.Parcels.Num(), 2);
	TestEqual(TEXT("L'argent change de main sans se creer"), MoneyWithoutMint(World), Money);
	const int32 Deals = TenureTestCount(World, EChronicleType::LandDeal);
	const int32 Arbitrations = TenureTestCount(World, EChronicleType::LandArbitration);
	AddInfo(FString::Printf(TEXT("%d accords, %d arbitrages ; %d rancunes"), Deals, Arbitrations, World.Opinions.Num() - Opinions));
	TestTrue(TEXT("Plusieurs foyers pour une terre : on negocie ou le village tranche"), Deals + Arbitrations > 0);
	TestEqual(TEXT("Chaque arbitrage laisse une rancune"), World.Opinions.Num() - Opinions, Arbitrations);
	int32 Outcomes[(int32)ELandOutcome::Count] = {};
	for (const FSimLandChoice& C : World.LandChoices) { ++Outcomes[(int32)C.Outcome]; }
	TestEqual(TEXT("Deux foyers ont une terre"), Outcomes[(int32)ELandOutcome::Take], 2);
	TestTrue(TEXT("Les autres savent pourquoi ils n'ont rien"), Outcomes[(int32)ELandOutcome::Yield] + Outcomes[(int32)ELandOutcome::Lost] > 0);
	AddInfo(DescribeLandChoices(World));
	AddInfo(FormatChronicle(World, 12));
	FString Error;
	TestTrue(TEXT("Parcelles valides"), ValidateParcels(World, Error) && ValidateTenure(World, Error));
	if (!Error.IsEmpty()) { AddError(Error); }

	// Les raisons et la tenure passent une sauvegarde : meme suite ensuite.
	TArray<uint8> Bytes;
	{
		FMemoryWriter Writer(Bytes, true);
		TestTrue(TEXT("Sauvegarde"), SerializeSimWorld(Writer, World));
	}
	FSimWorld Loaded;
	Loaded.Params = World.Params;
	Loaded.DailyLife = World.DailyLife;
	Loaded.Catalog = World.Catalog;
	Loaded.Land = TenureTestMap(Source);
	{
		FMemoryReader Reader(Bytes, true);
		TestTrue(TEXT("Rechargement"), SerializeSimWorld(Reader, Loaded));
		TestEqual(TEXT("Fichier lu jusqu'au bout"), Reader.Tell(), Reader.TotalSize());
	}
	TestEqual(TEXT("Raisons relues"), Loaded.LandChoices.Num(), World.LandChoices.Num());
	TestTrue(TEXT("Meme monde apres rechargement"), ComputeSimWorldFingerprint(World) == ComputeSimWorldFingerprint(Loaded));
	return true;
}

// ---------------- Defricher : l'accord du seigneur, des semaines de travail, du bois ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimTenureClearingTest, "VoxelSim.Tenure.Clearing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSimTenureClearingTest::RunTest(const FString& Parameters)
{
	// Tout est bois. A la creation, tout est bati : on ouvre ensuite, en pleine vie du village.
	FSimUniformLand Woods;
	Woods.ForestFromEastM = MIN_int32;
	Woods.Uses.Add({ FIntRect(-100000, -100000, 100000, 100000), ELandUse::Building });
	FTenureRules Rules;
	Rules.MaxClearings = 0;                                       // le seigneur refuse tout
	FSimWorld World;
	TenureTestMakeWorld(World, 9, 20, TenureTestMap(Woods), Rules, true);
	for (FSimLandTile& T : World.Land->Tiles)
	{
		for (FSimLandCell& C : T.Cells) { if (C.Use == ELandUse::Building) { C.Use = ELandUse::Forest; } }
	}
	ReconsiderLand(World, ELandTrigger::Landless);
	TestEqual(TEXT("Sans l'accord du seigneur, aucun bois ne se defriche"), World.Parcels.Num(), 0);
	const FLocationId Home = TenureTestPeasantHome(World);
	const FSimLandChoice* C = FindLandChoice(World, Home);
	TestTrue(TEXT("Le refus est garde comme raison"), C && C->Outcome == ELandOutcome::Refused);

	World.Tenure.MaxClearings = 1;                                // il en permet un
	ReconsiderLand(World, ELandTrigger::Landless);
	if (!TestEqual(TEXT("Un seul defrichement permis"), World.Parcels.Num(), 1)) { return false; }
	const FSimParcel& P = World.Parcels[0];
	const int32 Prep = P.PrepMinutesLeft;
	AddInfo(FString::Printf(TEXT("A defricher : %d heures de travail"), Prep / 60));
	TestTrue(TEXT("Des semaines de travail"), P.HasFlag(ParcelFlag::Clearing) && Prep / 60 >= 7 * 5 * 8);
	const FLocationId Place = P.Place;
	const int32 Parcel = 0;
	for (int32 d = 0; d < 300 && World.Parcels[Parcel].PrepMinutesLeft > 0; d += 5)
	{
		AdvanceSimTo(World, World.Now + 5 * SimTime::Day);
		FString Error;
		if (!CheckSimInvariants(World, Error)) { AddError(Error); return false; }
	}
	const int32 Wood = SimStock::Count(*FindLocation(World, Place), World.Eco.Wood) + SimStock::Count(*FindLocation(World, World.Parcels[Parcel].Home), World.Eco.Wood);
	AddInfo(FString::Printf(TEXT("Apres : %d heures restantes, %d de bois au champ et a la maison ; %s"), World.Parcels[Parcel].PrepMinutesLeft / 60, Wood, *FormatChronicle(World, 4)));
	TestTrue(TEXT("Le travail avance"), World.Parcels[Parcel].PrepMinutesLeft < Prep);
	TestTrue(TEXT("Le defrichement donne du bois"), Wood > 0);
	TestTrue(TEXT("Fini : inscrit dans la chronique"), World.Parcels[Parcel].PrepMinutesLeft > 0 || TenureTestCount(World, EChronicleType::LandCleared) == 1);

	// Une friche devient un bois apres quelques annees.
	FSimWildPlot Young, Old;
	Young.CellX = 1000; Young.CellY = 1000; Young.SizeX = 9; Young.SizeY = 12;
	Young.SinceDay = (int32)(World.Now / SimTime::Day) - SimCalendar::DaysPerYear;
	Old = Young;
	Old.CellX = 1100;
	Old.SinceDay = (int32)(World.Now / SimTime::Day) - World.Tenure.FallowToForestYears * SimCalendar::DaysPerYear;
	World.Land = TenureTestMap(FSimUniformLand(), FIntPoint(21000, 20000), 2000);
	World.WildPlots = { Young, Old };
	RefreshWildPlots(World);
	TestEqual(TEXT("Un an d'abandon : friche"), LandUseName(World.Land->Find(FIntPoint(1004, 1005))->Use), LandUseName(ELandUse::Fallow));
	TestEqual(TEXT("Huit ans : bois"), LandUseName(World.Land->Find(FIntPoint(1104, 1005))->Use), LandUseName(ELandUse::Forest));
	return true;
}

// ---------------- Sur une pente : bandes le long des courbes de niveau, terrasses a batir ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimTenureTerracesTest, "VoxelSim.Tenure.Terraces",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSimTenureTerracesTest::RunTest(const FString& Parameters)
{
	FSimUniformLand Hill;
	Hill.BaseAltitudeCm = 60000;
	Hill.RiseNorthPerMille = 200;                                 // 20 % vers le nord : un versant sud
	FSimWorld World;
	TenureTestMakeWorld(World, 4, 20, TenureTestMap(Hill), FTenureRules(), true);
	// La creation suppose une terre travaillee depuis longtemps : terrasses deja la. Un foyer qui arrive maintenant doit les batir.
	if (!TestTrue(TEXT("Des parcelles"), World.Parcels.Num() > 0)) { return false; }
	const FSimParcel& Old = World.Parcels[0];
	TestTrue(TEXT("Pente nord-sud : bandes est-ouest"), Old.HasFlag(ParcelFlag::RowSoles) && SoleCells(Old, 0).Height() == Old.SizeY / FFarmRules::NumSoles);
	TestTrue(TEXT("Terrasses, deja baties"), Old.IsTerraced());

	FSimParcel Bare = Old;
	Bare.Flags &= (uint8)~ParcelFlag::Terraces;
	RefreshParcelQuality(World, Bare);
	AddInfo(FString::Printf(TEXT("Qualite sans terrasses %d, avec %d"), (int32)Bare.QualityPerMille, (int32)Old.QualityPerMille));
	TestTrue(TEXT("Les terrasses rendent la pente cultivable"), Old.QualityPerMille > Bare.QualityPerMille);

	// Une terre neuve sur la meme pente : le travail des terrasses est dans son prix.
	TArray<FLandOption> Options;
	EvaluateLandOptions(World, Old.Home, Options);
	const FLandOption* New = Options.FindByPredicate([](const FLandOption& O) { return O.Origin != ELandOrigin::Own; });
	if (TestNotNull(TEXT("Une autre terre regardee"), New))
	{
		AddInfo(FormatLandOption(*New));
		TestTrue(TEXT("Terrasses a batir sur une terre neuve"), (New->Flags & ParcelFlag::Terraces) != 0 && New->PrepMinutes > 0 && New->Terms[(int32)ELandTerm::Work] > 0);
	}
	return true;
}

// ---------------- Un champ sans paysan qui ne vaut rien ne ferme pas les terres neuves (correctif de la phase 7, 2.2) ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimTenureWorthlessVacantTest, "VoxelSim.Tenure.WorthlessVacant",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSimTenureWorthlessVacantTest::RunTest(const FString& Parameters)
{
	// Tout est bati. On ouvre deux blocs a l'est du village : deux foyers paysans y prennent une terre.
	FSimUniformLand Source;
	Source.Uses.Add({ FIntRect(-100000, -100000, 100000, 100000), ELandUse::Building });
	FSimWorld World;
	TenureTestMakeWorld(World, 5, 40, TenureTestMap(Source), FTenureRules(), true);
	const FIntPoint Block(World.LandRules.ParcelCellsX, World.LandRules.ParcelCellsY);
	const FIntPoint Center = SimLand::CellOfMeters(World.VillageCenterMeters.X, World.VillageCenterMeters.Y);
	TArray<FIntPoint> Open;
	for (int32 bx = SimLand::FloorDiv(Center.X, Block.X) + 4; Open.Num() < 3; ++bx)
	{
		const FIntPoint Origin(bx * Block.X, SimLand::FloorDiv(Center.Y, Block.Y) * Block.Y);
		bool bEmpty = true;
		for (const FSimLocation& L : World.Locations)
		{
			const FIntPoint C = SimLand::CellOfMeters(L.PositionMeters.X, L.PositionMeters.Y);
			bEmpty &= !(C.X >= Origin.X && C.X < Origin.X + Block.X && C.Y >= Origin.Y && C.Y < Origin.Y + Block.Y);
		}
		if (bEmpty) { Open.Add(Origin); }
	}
	MarkLandCells(World, Open[0].X, Open[0].Y, Block.X, Block.Y, ELandUse::Free);
	ReconsiderLand(World, ELandTrigger::Landless);
	if (!TestEqual(TEXT("Une terre prise"), World.Parcels.Num(), 1)) { return false; }

	// Son foyer change de metier : le champ n'a plus de paysan. Puis un trou l'emporte tout entier.
	const FSimJobDef* Craft = World.Jobs.FindByPredicate([](const FSimJobDef& J) { return !J.bWorksLand && J.CatalogJobIndex.IsValid(); });
	if (!TestNotNull(TEXT("Un metier d'atelier"), Craft)) { return false; }
	const FLocationId VacantHome = World.Parcels[0].Home;
	for (FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.State.Home == VacantHome) { R.State.Job = Craft->Id; } }
	const FSimParcel& P = World.Parcels[0];
	const FInt64Vector Mid((int64)(P.CellX * 2 + P.SizeX) * SimLand::CellMeters * 50, (int64)(P.CellY * 2 + P.SizeY) * SimLand::CellMeters * 50, 0);
	ApplyCrater(World, Mid, 300 * 100);
	// Des cultures exigeantes : sans sol, rien ne pousse (sinon la part « sol pauvre » garde une recolte a un champ detruit).
	for (FCropRule& C : World.Farm.Crops) { C.PoorSoilPerMille = 0; }

	// Une terre neuve correcte, plus loin a l'est.
	MarkLandCells(World, Open[2].X, Open[2].Y, Block.X, Block.Y, ELandUse::Free);

	// Ce que voit un foyer sans terre : le champ vacant ne vaut rien a ses yeux.
	const FSimJobDef* LandJob = World.Jobs.FindByPredicate([](const FSimJobDef& J) { return J.bWorksLand; });
	FLocationId Landless;
	for (const FNpcRecord& R : World.Population)
	{
		if (IsSimulatedNpc(R) && LandJob && R.State.Job == LandJob->Id && R.State.Home != VacantHome && !FindParcel(World, R.State.Home)) { Landless = R.State.Home; break; }
	}
	if (!TestTrue(TEXT("Un foyer paysan sans terre"), Landless.IsValid())) { return false; }
	TArray<FLandOption> Options;
	EvaluateLandOptions(World, Landless, Options);
	const FLandOption* Vacant = Options.FindByPredicate([](const FLandOption& O) { return O.Origin == ELandOrigin::Vacant; });
	for (const FLandOption& O : Options) { UE_LOG(LogTemp, Display, TEXT("WorthlessVacant : %s"), *FormatLandOption(O)); }
	if (!TestNotNull(TEXT("Le champ vacant est vu"), Vacant)) { return false; }
	TestTrue(TEXT("Le champ vacant ne vaut rien"), Vacant->Value <= 0);
	TestTrue(TEXT("La terre neuve reste une option"), Options.ContainsByPredicate([](const FLandOption& O) { return O.Origin == ELandOrigin::Free && O.Value > 0; }));

	// Les sans-terre y repensent : l'un d'eux prend la terre neuve.
	ReconsiderLand(World, ELandTrigger::Landless);
	const bool bTaken = World.Parcels.ContainsByPredicate([&](const FSimParcel& Q) { return Q.CellX == Open[2].X && Q.CellY == Open[2].Y; });
	TestTrue(TEXT("Un foyer sans terre obtient la terre neuve"), bTaken);
	FString Error;
	TestTrue(TEXT("Parcelles valides"), ValidateParcels(World, Error) && ValidateTenure(World, Error));
	if (!Error.IsEmpty()) { AddError(Error); }
	return true;
}

#endif
