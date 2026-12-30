#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/MemoryReader.h"
#include "Catalog/SimCatalog.h"
#include "Sim/SimWorld.h"
#include "Sim/SimNpcSheet.h"
#include "Sim/SimCalendar.h"

#if WITH_DEV_AUTOMATION_TESTS

// =====================================================================
//  Tests de la phase 4 : croire, se tromper, apprendre.
// =====================================================================
namespace
{
	// Noms prefixes "BeliefTest" : uniques dans le build unity.

	FPopulationGenParams BeliefTestParams(uint64 Seed)
	{
		FPopulationGenParams P;
		P.WorldSeed = Seed;
		P.TownId = 5;
		P.Culture.Value = 1;
		P.Now = 1000 * SimTime::Year;
		return P;
	}

	TSharedPtr<FSimLandMap> BeliefTestMap(const FSimUniformLand& Source, const FIntPoint& Center, int32 RadiusM = 3200)
	{
		TSharedPtr<FSimLandMap> Map = MakeShared<FSimLandMap>();
		BuildLandAround(*Map, Source, FLandRules(), Center, RadiusM);
		return Map;
	}

	// La meteo du pays, tiree de la graine, mais sans ses crues : une seule, a un jour choisi, ou aucune.
	class FBeliefTestWeather : public ISimWeather
	{
	public:
		FBeliefTestWeather(uint64 Seed, int64 InFloodDay, int32 InFloodDm) : Base(Seed), FloodDay(InFloodDay), FloodDm(InFloodDm) {}
		virtual FSimWeatherDay DayAt(int64 Day) const override
		{
			FSimWeatherDay W = Base.DayAt(Day);
			W.FloodDm = Day == FloodDay ? FloodDm : 0;
			return W;
		}
	private:
		FSimSimpleWeather Base;
		int64 FloodDay;
		int32 FloodDm;
	};

	// bLive faux : la vie au jour le jour n'est pas encore lancee ; les champs pris ensuite sont deja cultives (le village existait avant).
	void BeliefTestMakeWorld(FSimWorld& World, uint64 Seed, uint32 Households, TSharedPtr<FSimLandMap> Land, TSharedPtr<const ISimWeather> Weather,
		const FBeliefRules& Belief, bool bLive = true)
	{
		FSimWorldConfig Config;
		Config.Catalog = LoadDefaultSimCatalog();
		Config.DailyLife.bUseUtility = true;
		Config.Land = Land;
		Config.Weather = Weather;
		Config.Belief = Belief;
		CreateSimWorld(World, BeliefTestParams(Seed), FSimRules(), Households, Config);
		if (bLive) { EnableDailyLife(World); }
	}

	// Ouvre la terre batie a l'est de MinCellX : le village s'y installe maintenant, en pleine vie.
	void BeliefTestOpenLand(FSimWorld& World, int32 MinCellX)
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

	// Ou est le champ de chaque foyer : (maison, coin). L'ordre des parcelles peut changer, pas cette liste triee.
	TArray<FIntVector> BeliefTestLayout(const FSimWorld& World)
	{
		TArray<FIntVector> Out;
		for (const FSimParcel& P : World.Parcels) { Out.Add(FIntVector((int32)P.Home.Value, P.CellX, P.CellY)); }
		Out.Sort([](const FIntVector& A, const FIntVector& B) { return A.X != B.X ? A.X < B.X : (A.Y != B.Y ? A.Y < B.Y : A.Z < B.Z); });
		return Out;
	}

	// Les foyers dont le champ a change de place entre deux releves. OutLeftPlain : ceux qui ont quitte la plaine pour le coteau
	// (HillCellX : la premiere colonne du coteau).
	int32 BeliefTestMoves(const TArray<FIntVector>& Before, const TArray<FIntVector>& After, int32 HillCellX, int32& OutLeftPlain,
		TArray<uint32>* OutHomes = nullptr)
	{
		int32 Moves = 0;
		for (const FIntVector& A : After)
		{
			const FIntVector* B = Before.FindByPredicate([&A](const FIntVector& X) { return X.X == A.X; });
			if (B && (B->Y != A.Y || B->Z != A.Z))
			{
				++Moves;
				OutLeftPlain += B->Y < HillCellX && A.Y >= HillCellX ? 1 : 0;
				if (OutHomes) { OutHomes->AddUnique((uint32)A.X); }
			}
		}
		return Moves;
	}

	// Un village de la premiere scene : une plaine de limon le long de la riviere, inondable ; a l'est, un coteau de sable.
	struct FBeliefScene
	{
		FSimWorld World;
		TArray<TArray<FIntVector>> Layouts;          // un releve par semaine
		TMap<uint32, FString> Lives;                 // la vie de chaque foyer paysan, saison par saison (recherche seulement)
		TArray<uint32> LifeOrder;                    // l'ordre d'arrivee des foyers dans Lives : on ne parcourt que lui
	};
}

// ---------------- Une terre estimee, jamais lue : l'erreur depend des prejuges et diminue avec l'experience ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimBeliefEstimateTest, "VoxelSim.Belief.Estimate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSimBeliefEstimateTest::RunTest(const FString& Parameters)
{
	FSimWorld World;
	World.WorldSeed = 42;
	FSimHouseBelief Novice;
	Novice.Lineage = 1234;
	Novice.SkillYears = 0;
	FSimHouseBelief Old = Novice;
	Old.SkillYears = 30;
	FSimHouseBelief Other = Novice;
	Other.Lineage = 98765;

	int64 ErrNovice = 0, ErrOld = 0, ErrOwn = 0;
	int32 Exact = 0, SameLineage = 0, Different = 0;
	for (int32 b = 0; b < 200; ++b)
	{
		const FIntPoint Block(b % 20, b / 20);
		const int32 N = BeliefQualityPerMille(World, Novice, Block, 600, 0);
		ErrNovice += FMath::Abs(N - 600);
		ErrOld += FMath::Abs(BeliefQualityPerMille(World, Old, Block, 600, 0) - 600);
		ErrOwn += FMath::Abs(BeliefQualityPerMille(World, Novice, Block, 600, 5) - 600);
		Exact += N == 600 ? 1 : 0;
		SameLineage += N == BeliefQualityPerMille(World, Novice, Block, 600, 0) ? 1 : 0;
		Different += N != BeliefQualityPerMille(World, Other, Block, 600, 0) ? 1 : 0;
	}
	AddInfo(FString::Printf(TEXT("Erreur moyenne sur 200 terres : novice %lld, 30 ans de metier %lld, sa propre terre depuis 5 ans %lld (pour mille de 600)"),
		ErrNovice / 200, ErrOld / 200, ErrOwn / 200));
	TestTrue(TEXT("Il ne lit pas la vraie valeur"), Exact < 10);
	TestTrue(TEXT("L'experience reduit l'erreur"), ErrOld * 2 < ErrNovice);
	TestTrue(TEXT("Sa propre terre, il la connait mieux chaque annee"), ErrOwn * 5 < ErrNovice);
	TestEqual(TEXT("Un prejuge est toujours le meme pour une lignee"), SameLineage, 200);
	TestTrue(TEXT("Deux lignees se trompent differemment"), Different > 150);

	// Le risque : (1 + vecus + racontes x poids) / (5 + annees). Un temoignage pese moins qu'un fait vecu.
	FSimHouseBelief Lived = Novice, Heard = Novice;
	Lived.YearsKnown = Heard.YearsKnown = 5;
	Lived.FloodLived = 1;
	Heard.FloodHeard = 1;
	TestEqual(TEXT("Crue vecue : (1 + 1) / (5 + 5)"), BeliefFloodYearPerMille(World, Lived), 200);
	TestEqual(TEXT("Crue racontee : (1 + 0,5) / (5 + 5)"), BeliefFloodYearPerMille(World, Heard), 150);
	return true;
}

// ---------------- Parents, rumeurs, confiance : ce qui passe d'une maison a l'autre ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimBeliefTransmissionTest, "VoxelSim.Belief.Transmission",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSimBeliefTransmissionTest::RunTest(const FString& Parameters)
{
	FSimWorldConfig Config;
	FSimWorld World;
	CreateSimWorld(World, BeliefTestParams(8), FSimRules(), 20, Config);
	TArray<FNpcId> Adults;
	TArray<FLocationId> Homes;
	for (const FNpcRecord& R : World.Population)
	{
		if (IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= 20 && !Homes.Contains(R.State.Home)) { Adults.Add(R.Identity.Id); Homes.Add(R.State.Home); }
		if (Adults.Num() == 4) { break; }
	}
	if (!TestEqual(TEXT("Quatre adultes de quatre maisons"), Adults.Num(), 4)) { return false; }

	// 1) Un pere qui a vu la crue : son fils fonde un foyer, il emporte la mise en garde et les prejuges de la lignee.
	BeliefFloodSeen(World, Homes[0], 30);
	BeliefFloodSeen(World, Homes[0], 30);                         // le meme jour, la meme annee : une seule crue
	const FSimHouseBelief Father = BeliefOf(World, Homes[0]);
	TestEqual(TEXT("Une crue par an, pas une par jour d'eau"), (int32)Father.FloodLived, 1);
	TestEqual(TEXT("Il croit que l'eau monte un peu plus haut que ce qu'il a vu"), (int32)Father.FloodLineDm, 30 + World.Belief.FloodMarginDm);
	FLocationId Empty;
	for (const FSimLocation& L : World.Locations) { if (L.Kind == ELocationKind::House && L.Mouths == 0 && !Homes.Contains(L.Id)) { Empty = L.Id; break; } }
	if (!TestTrue(TEXT("Une maison vide"), Empty.IsValid())) { return false; }
	BeliefFoundHousehold(World, Empty, Homes[0], Homes[1]);
	const FSimHouseBelief Son = BeliefOf(World, Empty);
	TestEqual(TEXT("Les prejuges du pere"), Son.Lineage, Father.Lineage);
	TestEqual(TEXT("Sa mise en garde"), (int32)Son.FloodLineDm, (int32)Father.FloodLineDm);
	TestTrue(TEXT("La moitie de son oeil"), Son.SkillYears <= Father.SkillYears);

	// 2) A la taverne : un voisin en qui il a confiance le convainc a moitie ; quelqu'un qu'il deteste, pas du tout.
	const int32 LineBefore = BeliefOf(World, Homes[2]).FloodLineDm;
	BeliefTalk(World, Adults[2], Adults[0]);
	const FSimHouseBelief Listener = BeliefOf(World, Homes[2]);
	AddInfo(FString::Printf(TEXT("Hauteur crue : %d dm avant, %d apres avoir ecoute celui qui a vu %d dm"), LineBefore, (int32)Listener.FloodLineDm, (int32)Father.FloodLineDm));
	TestTrue(TEXT("Il croit le recit, a moitie"), Listener.FloodLineDm > LineBefore && Listener.FloodLineDm < Father.FloodLineDm);
	TestEqual(TEXT("La crue entendue compte comme racontee"), (int32)Listener.FloodHeard, 1);
	TestEqual(TEXT("Il n'en a vecu aucune"), (int32)Listener.FloodLived, 0);
	AddOpinion(World, Adults[3], Adults[0], EOpinionReason::LandDispute, -100, 10 * SimTime::Year);
	const int32 HaterBefore = BeliefOf(World, Homes[3]).FloodLineDm;
	BeliefTalk(World, Adults[3], Adults[0]);
	TestEqual(TEXT("On n'ecoute pas celui qu'on deteste"), (int32)BeliefOf(World, Homes[3]).FloodLineDm, HaterBefore);

	// 3) Tout passe la sauvegarde, ensuite meme suite.
	TArray<uint8> Bytes;
	{
		FMemoryWriter Writer(Bytes, true);
		TestTrue(TEXT("Sauvegarde"), SerializeSimWorld(Writer, World));
	}
	FSimWorld Loaded;
	Loaded.Params = World.Params;
	{
		FMemoryReader Reader(Bytes, true);
		TestTrue(TEXT("Rechargement"), SerializeSimWorld(Reader, Loaded));
		TestEqual(TEXT("Fichier lu jusqu'au bout"), Reader.Tell(), Reader.TotalSize());
	}
	TestEqual(TEXT("Croyances relues"), Loaded.HouseBeliefs.Num(), World.HouseBeliefs.Num());
	TestTrue(TEXT("Memes croyances"), Loaded.HouseBeliefs.Num() == World.HouseBeliefs.Num()
		&& FMemory::Memcmp(Loaded.HouseBeliefs.GetData(), World.HouseBeliefs.GetData(), World.HouseBeliefs.Num() * sizeof(FSimHouseBelief)) == 0);
	FString Error;
	TestTrue(TEXT("Croyances valides"), ValidateBeliefs(World, Error));
	if (!Error.IsEmpty()) { AddError(Error); }
	return true;
}

// ---------------- La premiere scene : 30 foyers, une plaine inondable, un coteau, dix ans, avec et sans crue ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimBeliefFloodSceneTest, "VoxelSim.Belief.FloodScene",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace
{
	// La scene pour une graine. bTwins : les quatre villages jumeaux et le recit ; sinon le seul village inonde qui apprend.
	bool BeliefTestFloodScene(FAutomationTestBase& Test, uint64 Seed, bool bTwins, int32& OutMoved, int32& OutStayed);
	int32 BeliefTestHill = 0;                                              // champs sur le coteau, au depart, dans les six villages
}

bool FSimBeliefFloodSceneTest::RunTest(const FString& Parameters)
{
	// Partir ou rester est un choix de chaque foyer. Dans UN village de trente foyers, il arrive que tous partent (phase 7 : trois
	// graines sur six ; phase 8 : quatre sur six). La question se pose donc sur six villages, choisis d'avance : 30 a 35.
	int32 Moved = 0, Stayed = 0;
	BeliefTestHill = 0;
	for (uint64 Seed = 30; Seed <= 35; ++Seed) { if (!BeliefTestFloodScene(*this, Seed, Seed == 30, Moved, Stayed)) { return false; } }
	AddInfo(FString::Printf(TEXT("Six villages : %d foyers noyes sont partis, %d sont restes"), Moved, Stayed));
	TestTrue(TEXT("Parmi les noyes, certains partent et d'autres restent"), Moved > 0 && Stayed > 0);
	TestTrue(TEXT("Au depart, des champs sur le coteau"), BeliefTestHill > 0);   // phase 11A : un village sur six choisit toute la plaine
	return true;
}

namespace
{
bool BeliefTestFloodScene(FAutomationTestBase& Test, uint64 Seed, bool bTwins, int32& OutMoved, int32& OutStayed)
{
	const int32 NumScenes = bTwins ? 4 : 1;
	constexpr int32 Years = 10;
	const int64 FirstDay = 1000 * (int64)SimCalendar::DaysPerYear;
	const int64 FloodDay = FirstDay + 2 * SimCalendar::DaysPerYear + 110;   // 20 avril de la troisieme annee : le ble est leve
	constexpr int32 FloodDm = 30;                                           // la riviere monte de 3 m

	// Ou sont les maisons ? Un monde ou tout est bati le dit : elles ne bougent pas quand on ouvre la terre ensuite.
	FSimUniformLand Built;
	Built.Uses.Add({ FIntRect(-100000, -100000, 100000, 100000), ELandUse::Building });
	FSimWorld Probe;
	BeliefTestMakeWorld(Probe, Seed, 30, BeliefTestMap(Built, FIntPoint(160, 100)), nullptr, FBeliefRules());
	const FIntPoint Center = Probe.VillageCenterMeters;

	// La vallee, calee sur les blocs de parcelles : la riviere a 900 m a l'ouest du village, puis 540 m de limon a peine en pente
	// (inondable sur presque toute sa largeur), puis le coteau caillouteux, plus pauvre, qui monte de 3 %.
	const int32 BlockX = SimLand::FloorDiv(SimLand::CellOfMeters(Center.X, Center.Y).X, 9) * 9;
	const int32 PlainCellX = BlockX - 5 * 9;                                // cinq blocs a l'ouest du bloc du centre
	const int32 RiverX = PlainCellX * SimLand::CellMeters - 30;
	FSimUniformLand Valley;
	Valley.RiseEastPerMille = 4;                                           // 0,4 % : 2,4 m sur les 600 m de la plaine
	Valley.BaseAltitudeCm = 9900 - RiverX * 4 / 10;                        // 1 m au-dessus de l'eau au bord
	Valley.EastSoilFromM = (PlainCellX + 3 * 9) * SimLand::CellMeters;     // trois blocs de limon, puis le sable
	Valley.EastSoil = ELandSoil::Stony;
	Valley.EastSoilExtraRisePerMille = 30;
	for (int32 Y = Center.Y - 5000; Y <= Center.Y + 5000; Y += 20) { FSimWaterPoint W; W.X = RiverX; W.Y = Y; W.SurfaceCm = 9800; W.HalfWidthM = 12; Valley.Water.Add(W); }
	Valley.Uses = Built.Uses;

	// Quatre villages jumeaux : avec ou sans crue, avec ou sans apprentissage.
	FBeliefScene Scenes[4];
	const TCHAR* Names[4] = { TEXT("crue, apprend"), TEXT("sans crue, apprend"), TEXT("crue, n'apprend rien"), TEXT("sans crue, n'apprend rien") };
	for (int32 k = 0; k < NumScenes; ++k)
	{
		const bool bFlood = k == 0 || k == 2;
		FBeliefRules Rules;
		Rules.bLearn = k < 2;
		BeliefTestMakeWorld(Scenes[k].World, Seed, 30, BeliefTestMap(Built, FIntPoint(160, 100)),
			MakeShared<FBeliefTestWeather>(Seed, bFlood ? FloodDay : -1, FloodDm), Rules, false);
		FSimWorld& W = Scenes[k].World;
		W.Land = BeliefTestMap(Valley, Center);
		BeliefTestOpenLand(W, PlainCellX);
		ReconsiderLand(W, ELandTrigger::Landless);                         // les champs que le village cultive depuis toujours
		EnableDailyLife(W);
		Scenes[k].Layouts.Add(BeliefTestLayout(W));
	}
	Test.AddInfo(FString::Printf(TEXT("Village au centre (%d, %d) m ; riviere en x = %d m ; limon de %d a %d m ; crue le jour %lld"),
		Center.X, Center.Y, RiverX, PlainCellX * SimLand::CellMeters, Valley.EastSoilFromM, FloodDay));
	Test.AddInfo(TEXT("Premiers choix :\n") + DescribeLandChoices(Scenes[0].World) + TEXT("\n") + DescribeBeliefs(Scenes[0].World));
	Test.TestTrue(TEXT("Des champs dans la plaine"), [&]()
	{
		int32 Plain = 0, Hill = 0;
		for (const FSimParcel& P : Scenes[0].World.Parcels) { (P.CellX * SimLand::CellMeters < Valley.EastSoilFromM ? Plain : Hill) += 1; }
		Test.AddInfo(FString::Printf(TEXT("Au depart : %d champs en plaine, %d sur le coteau"), Plain, Hill));
		BeliefTestHill += Hill;
		return Plain > 0;
	}());

	// Dix ans, une semaine a la fois. Chaque debut de saison, la vie de chaque foyer paysan s'allonge d'une ligne.
	int32 FloodStep = INDEX_NONE;
	bool bSameBefore = true;
	for (int32 Step = 0; Step * 7 < Years * SimCalendar::DaysPerYear; ++Step)
	{
		for (int32 k = 0; k < NumScenes; ++k)
		{
			FBeliefScene& S = Scenes[k];
			AdvanceSimTo(S.World, S.World.Now + 7 * SimTime::Day);
			FString Error;
			if (!CheckSimInvariants(S.World, Error)) { Test.AddError(FString::Printf(TEXT("%s, %s : %s"), Names[k], *SimCalendar::FormatDate(S.World.Now), *Error)); return false; }
			S.Layouts.Add(BeliefTestLayout(S.World));
			const FSimDate Date = SimCalendar::ToDate(S.World.Now);
			if (k != 0 || Date.DayOfSeason >= 7) { continue; }
			for (const FSimParcel& P : S.World.Parcels)
			{
				const FSimLandChoice* C = FindLandChoice(S.World, P.Home);
				if (!S.Lives.Contains(P.Home.Value)) { S.LifeOrder.Add(P.Home.Value); }
				FString& Life = S.Lives.FindOrAdd(P.Home.Value);
				Life += FString::Printf(TEXT("  %s : champ en (%d, %d), %s, recolte %d kg l'an dernier\n      %s\n      %s\n"),
					*SimCalendar::FormatDate(S.World.Now), P.CellX, P.CellY,
					P.CellX * SimLand::CellMeters < Valley.EastSoilFromM ? TEXT("en plaine") : TEXT("sur le coteau"), (int32)P.LastHarvest,
					*FormatBelief(S.World, BeliefOf(S.World, P.Home)), C ? *FormatLandChoice(S.World, *C) : TEXT("aucune decision gardee"));
			}
		}
		const bool bBeforeFlood = Scenes[0].World.Now / SimTime::Day <= FloodDay;
		if (bBeforeFlood)
		{
			// Avant la crue, rien ne distingue les jumeaux : la meme sauvegarde, octet pour octet.
			if (!bTwins) { continue; }
			bSameBefore &= ComputeSimWorldFingerprint(Scenes[0].World) == ComputeSimWorldFingerprint(Scenes[1].World);
			bSameBefore &= ComputeSimWorldFingerprint(Scenes[2].World) == ComputeSimWorldFingerprint(Scenes[3].World);
		}
		else if (FloodStep == INDEX_NONE) { FloodStep = Step; }
	}
	Test.TestTrue(TEXT("Avant la crue, chaque paire de jumeaux est identique"), bSameBefore);
	if (!Test.TestTrue(TEXT("La crue a eu lieu pendant les dix ans"), FloodStep != INDEX_NONE)) { return false; }

	// Les changements de champ AVANT et APRES la crue (le releve FloodStep est le premier apres elle).
	int32 MovesBefore[4] = {}, MovesAfter[4] = {}, LeftBefore[4] = {}, LeftAfter[4] = {};
	TArray<uint32> Movers[4];
	const int32 HillCellX = Valley.EastSoilFromM / SimLand::CellMeters;
	for (int32 k = 0; k < NumScenes; ++k)
	{
		const TArray<TArray<FIntVector>>& L = Scenes[k].Layouts;
		for (int32 s = 1; s < L.Num(); ++s)
		{
			(s <= FloodStep ? MovesBefore[k] : MovesAfter[k]) += BeliefTestMoves(L[s - 1], L[s], HillCellX, s <= FloodStep ? LeftBefore[k] : LeftAfter[k],
				s > FloodStep ? &Movers[k] : nullptr);
		}
		Test.AddInfo(FString::Printf(TEXT("%s : %d changements de champ avant la crue (%d de la plaine au coteau), %d apres (%d de la plaine au coteau, %d foyers) ; %d habitants a la fin"),
			Names[k], MovesBefore[k], LeftBefore[k], MovesAfter[k], LeftAfter[k], Movers[k].Num(), Scenes[k].World.MouthsTotal));
	}
	const FSimWorld& A = Scenes[0].World;
	if (bTwins)
	{
	Test.TestTrue(TEXT("Apres la crue, le village qui apprend change plus de champs que son jumeau sans crue"), MovesAfter[0] > MovesAfter[1]);
	Test.TestTrue(TEXT("Apres la crue, le village qui apprend quitte la plaine plus que son jumeau sans crue"), LeftAfter[0] > LeftAfter[1]);
	Test.TestTrue(TEXT("Sans croyances, la crue seule ne fait pas quitter la plaine"), LeftAfter[2] <= LeftAfter[3]);
	}

	// Tous ne reagissent pas pareil : parmi ceux qui ont vu l'eau dans leur champ, certains partent, d'autres restent.
	int32 FloodedMoved = 0, FloodedStayed = 0, Readable = 0;
	uint32 Example[3] = {};
	for (const FSimHouseBelief& B : A.HouseBeliefs)
	{
		if (B.FloodLived == 0 || !FindParcel(A, B.Home)) { continue; }
		const bool bMoved = Movers[0].Contains(B.Home.Value);
		(bMoved ? FloodedMoved : FloodedStayed) += 1;
		if (bMoved && !Example[0]) { Example[0] = B.Home.Value; }
		if (!bMoved && !Example[1]) { Example[1] = B.Home.Value; }
	}
	OutMoved += FloodedMoved;
	OutStayed += FloodedStayed;
	if (!bTwins) { return true; }
	for (const uint32 Home : Movers[0])
	{
		FLocationId Id;
		Id.Value = Home;
		const FSimLandChoice* C = FindLandChoice(A, Id);
		Readable += C && C->Term[0] != ELandTerm::None && C->Options > 1 && C->OwnTerm != ELandTerm::None ? 1 : 0;
	}
	for (const uint32 Home : Scenes[0].LifeOrder)
	{
		FLocationId Id;
		Id.Value = Home;
		if (!Example[2] && BeliefOf(A, Id).FloodLived == 0 && Home != Example[0] && Home != Example[1]) { Example[2] = Home; }
	}
	Test.AddInfo(FString::Printf(TEXT("Noyes par la crue : %d sont partis, %d sont restes ; %d departs sur %d ont leurs raisons gardees"),
		FloodedMoved, FloodedStayed, Readable, Movers[0].Num()));
	Test.TestEqual(TEXT("Chaque depart a ses raisons"), Readable, Movers[0].Num());

	// La chronique des dix ans et la vie de trois foyers : un noye parti, un noye reste, un foyer que l'eau n'a pas touche.
	FString Report = FString::Printf(TEXT("PREMIERE SCENE : 30 foyers, une plaine inondable, un coteau, dix ans (graine %llu, crue de %d dm le jour %lld)\n\n"), Seed, FloodDm, FloodDay);
	for (int32 k = 0; k < NumScenes; ++k)
	{
		Report += FString::Printf(TEXT("%s : %d changements de champ avant la crue (%d de la plaine au coteau), %d apres (%d de la plaine au coteau)\n"),
			Names[k], MovesBefore[k], LeftBefore[k], MovesAfter[k], LeftAfter[k]);
	}
	Report += TEXT("\n") + DescribeLandChoices(A) + TEXT("\n") + DescribeBeliefs(A) + TEXT("\n\nCHRONIQUE (village avec crue)\n") + FormatChronicle(A, 400) + TEXT("\n");
	// Chaque foyer noye : ce qu'il a fait, et pourquoi, avec le caractere de son chef.
	Report += TEXT("\nLES NOYES DE LA CRUE (village qui apprend)\n");
	for (const FSimHouseBelief& B : A.HouseBeliefs)
	{
		if (B.FloodLived == 0 || !FindParcel(A, B.Home)) { continue; }
		const FNpcRecord* Head = A.FindNpc(HouseholdHead(A, B.Home));
		const FSimLandChoice* C = FindLandChoice(A, B.Home);
		Report += FString::Printf(TEXT("  foyer %u, chef au courage %d : %s\n      %s\n"), B.Home.Value,
			Head ? (int32)Head->Identity.Personality[(int32)EPersonalityAxis::Courage] : 0,
			Movers[0].Contains(B.Home.Value) ? TEXT("change de champ") : TEXT("reste"), C ? *FormatLandChoice(A, *C) : TEXT("aucune decision gardee"));
	}
	const TCHAR* Titles[3] = { TEXT("noye par la crue, il change de champ"), TEXT("noye par la crue, il reste"), TEXT("l'eau ne l'a pas touche") };
	for (int32 e = 0; e < 3; ++e)
	{
		const FString* Life = Example[e] ? Scenes[0].Lives.Find(Example[e]) : nullptr;
		Report += FString::Printf(TEXT("\nFOYER %u : %s\n%s"), Example[e], Titles[e], Life ? **Life : TEXT("  (aucun)\n"));
	}
	const FString Path = FPaths::ProjectSavedDir() / TEXT("SimScenes") / TEXT("crue_10ans.txt");
	FFileHelper::SaveStringToFile(Report, *Path, FFileHelper::EEncodingOptions::ForceUTF8);
	Test.AddInfo(FString::Printf(TEXT("Chronique et vies ecrites dans %s"), *Path));
	return true;
}
}

#endif
