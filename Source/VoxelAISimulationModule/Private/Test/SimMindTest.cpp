#include "Misc/AutomationTest.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/MemoryReader.h"
#include "Catalog/SimCatalog.h"
#include "Sim/SimWorld.h"
#include "Sim/SimMind.h"
#include "Sim/SimNpcSheet.h"
#include "Sim/SimDailyLife.h"

#if WITH_DEV_AUTOMATION_TESTS

// =====================================================================
//  Tests du moteur de decision general (roadmap PNJ, phase 6) : pas d'hesitation sans fin, le danger interrompt tout
//  de suite, les scores restent lisibles, les habitudes et les projets existent et sont sauvegardes.
// =====================================================================
namespace
{
	// Noms prefixes "MindTest" : uniques dans le build unity.
	void MindTestMakeWorld(FSimWorld& World, uint64 Seed, uint32 Households)
	{
		FPopulationGenParams P;
		P.WorldSeed = Seed;
		P.TownId = 6;
		P.Culture.Value = 1;
		P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;     // fin avril : du travail aux champs
		FSimWorldConfig Config;
		Config.Catalog = LoadDefaultSimCatalog();
		Config.DailyLife.bUseUtility = true;
		CreateSimWorld(World, P, FSimRules(), Households, Config);
		EnableDailyLife(World);
	}

	// Le premier paysan au travail sur son champ, deja arrive (sinon INDEX_NONE).
	int32 MindTestFindFieldWorker(const FSimWorld& World)
	{
		for (int32 i = 0; i < World.Population.Num(); ++i)
		{
			const FNpcRecord& R = World.Population[i];
			EFarmStep Step;
			if (IsSimulatedNpc(R) && R.State.Activity.Type == ENpcActivity::Work && R.State.Activity.RecipeIndex.IsValid()
				&& FindFarmStep(World, R.State.Activity.RecipeIndex, Step) && World.Now > R.State.Activity.Arrive + 30 * 60)
			{
				return i;
			}
		}
		return INDEX_NONE;
	}

	int64 MindTestFarmDone(const FSimWorld& World)
	{
		int64 Sum = 0;
		for (const FSimParcel& P : World.Parcels) { for (const FSimSole& S : P.Soles) { Sum += S.Done + S.Sown; } }
		return Sum;
	}
}

// ---------------------------------------------------------------------
//  Le pire cas : toutes les quinze minutes, pendant vingt jours, chacun recoit une nouvelle qui le fait reconsiderer.
//  Avec la marge, il ne change que pour une vraie raison, et ne revient jamais a ce qu'il vient de quitter dans l'heure.
// ---------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimMindNoOscillationTest, "VoxelSim.Mind.NoOscillation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimMindNoOscillationTest::RunTest(const FString& Parameters)
{
	FSimWorld World;
	MindTestMakeWorld(World, 61, 20);
	struct FLastSwitch { FSimTime Time = -1; ENpcActivity From = ENpcActivity::None; ENpcActivity To = ENpcActivity::None; };
	TArray<FLastSwitch> Last;
	Last.SetNum(World.Population.Num());
	int64 Calls = 0, Switches = 0, FlipFlops = 0, Lost = 0;
	int64 Pairs[16][16] = {};
	const FSimTime Stop = World.Now + 20 * SimTime::Day;
	while (World.Now < Stop)
	{
		AdvanceSimTo(World, World.Now + 15 * 60);
		for (int32 i = 0; i < World.Population.Num(); ++i)
		{
			if (!IsSimulatedNpc(World.Population[i])) { continue; }
			const FNpcId Id = World.Population[i].Identity.Id;
			const ENpcActivity Before = World.Population[i].State.Activity.Type;
			FSimRandom Rng(SimSeed::Combine((uint64)Id.Value, (uint64)World.Now));
			++Calls;
			{
				FActivityOptions Opt;
				ScoreActivityOptions(World, World.Population[i], Opt);
				Lost += FindCurrentOption(World.Population[i], Opt) == INDEX_NONE ? 1 : 0;
			}
			if (!ReconsiderActivity(World, Id, EReconsiderReason::News, Rng)) { continue; }
			++Switches;
			const ENpcActivity After = World.Population[i].State.Activity.Type;
			++Pairs[(int32)Before][(int32)After];
			if (Last.Num() < World.Population.Num()) { Last.SetNum(World.Population.Num()); }
			const FLastSwitch& L = Last[i];
			if (L.Time >= 0 && World.Now - L.Time < SimTime::Hour && L.From == After && L.To == Before) { ++FlipFlops; }
			Last[i] = { World.Now, Before, After };
		}
	}
	AddInfo(FString::Printf(TEXT("%lld reconsiderations, %lld changements (%.2f %%), %lld retours en arriere dans l'heure"),
		Calls, Switches, Calls > 0 ? 100.0 * Switches / Calls : 0.0, FlipFlops));
	FString PairText;
	for (int32 a = 0; a < (int32)ENpcActivity::Count; ++a) { for (int32 b = 0; b < (int32)ENpcActivity::Count; ++b) { if (Pairs[a][b] > 0) { PairText += FString::Printf(TEXT("%s->%s %lld ; "), ActivityName((ENpcActivity)a), ActivityName((ENpcActivity)b), Pairs[a][b]); } } }
	AddInfo(FString::Printf(TEXT("activite courante absente des options : %lld fois | %s"), Lost, *PairText));
	TestTrue(TEXT("on reconsidere"), Calls > 10000);
	TestTrue(TEXT("on change rarement : moins de 5 % des nouvelles"), Switches * 20 < Calls);
	TestEqual(TEXT("jamais de retour a ce qu'on vient de quitter dans l'heure"), FlipFlops, (int64)0);
	FString Error;
	TestTrue(TEXT("invariants"), CheckSimInvariants(World, Error));
	if (!Error.IsEmpty()) { AddError(Error); }
	return true;
}

// ---------------------------------------------------------------------
//  Un danger sur le champ : le paysan fuit A LA SECONDE, loin du trou, et la part de travail faite reste comptee.
// ---------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimMindDangerTest, "VoxelSim.Mind.DangerInterrupts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimMindDangerTest::RunTest(const FString& Parameters)
{
	FSimWorld World;
	MindTestMakeWorld(World, 62, 20);
	int32 Index = INDEX_NONE;
	for (int32 Hours = 0; Hours < 24 * 30 && Index == INDEX_NONE; ++Hours)
	{
		AdvanceSimTo(World, World.Now + SimTime::Hour);
		Index = MindTestFindFieldWorker(World);
	}
	if (!TestTrue(TEXT("un paysan au travail sur son champ"), Index != INDEX_NONE)) { return true; }
	const FNpcId Id = World.Population[Index].Identity.Id;
	const FLocationId Field = World.Population[Index].State.Activity.Location;
	const FIntPoint Here = NpcPositionMeters(World, World.Population[Index], World.Now);
	const int64 DoneBefore = MindTestFarmDone(World);
	const int32 StressBefore = World.Population[Index].Needs[(int32)ENeed::Stress].ValueAt(World.Now);

	const int32 Fled = PerceiveDanger(World, Here, 8, 400);
	const FNpcRecord& R = World.Population[Index];
	TestTrue(TEXT("au moins lui fuit"), Fled >= 1);
	TestEqual(TEXT("il fuit"), R.State.Activity.Type, ENpcActivity::Flee);
	TestEqual(TEXT("tout de suite"), R.State.Activity.Start, World.Now);
	TestTrue(TEXT("loin du champ"), R.State.Activity.Location != Field);
	const FIntPoint Shelter = NpcPositionMeters(World, R, R.State.Activity.Arrive);
	const int64 DX = Shelter.X - Here.X, DY = Shelter.Y - Here.Y;
	TestTrue(TEXT("l'abri est hors de la zone menacee (3 x 8 m)"), DX * DX + DY * DY > 24 * 24);
	TestTrue(TEXT("la part faite du champ est comptee"), MindTestFarmDone(World) > DoneBefore);
	TestTrue(TEXT("il a peur"), R.Needs[(int32)ENeed::Stress].ValueAt(World.Now) > StressBefore);

	// Loin du danger, personne ne bouge.
	const int32 FarAway = PerceiveDanger(World, FIntPoint(Here.X + 100000, Here.Y), 8, 400);
	TestEqual(TEXT("un danger a 100 km ne fait fuir personne"), FarAway, 0);

	// Apres la fuite, la vie reprend.
	AdvanceSimTo(World, R.State.Activity.End + SimTime::Hour);
	TestTrue(TEXT("il ne fuit plus une fois a l'abri"), World.FindNpc(Id)->State.Activity.Type != ENpcActivity::Flee);
	FString Error;
	TestTrue(TEXT("invariants"), CheckSimInvariants(World, Error));
	if (!Error.IsEmpty()) { AddError(Error); }
	return true;
}

// ---------------------------------------------------------------------
//  La fiche montre chaque option avec les termes de son score, les habitudes et les projets.
// ---------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimMindSheetTest, "VoxelSim.Mind.SheetScores",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimMindSheetTest::RunTest(const FString& Parameters)
{
	FSimWorld World;
	MindTestMakeWorld(World, 63, 15);
	AdvanceSimTo(World, World.Now + 10 * SimTime::Day + 9 * SimTime::Hour);
	const FNpcId Id = FindSheetSubject(World);
	const FString Sheet = BuildNpcSheet(World, Id);
	AddInfo(Sheet);
	TestTrue(TEXT("les options"), Sheet.Contains(TEXT("Options (")));
	TestTrue(TEXT("le meilleur est marque"), Sheet.Contains(TEXT("->")));
	TestTrue(TEXT("les habitudes"), Sheet.Contains(TEXT("habitudes :")));
	TestTrue(TEXT("les projets"), Sheet.Contains(TEXT("projets actifs")));

	// Les options sont les memes que celles du choix : chaque score de la fiche est celui que le PNJ pese.
	FActivityOptions Options;
	ScoreActivityOptions(World, *World.FindNpc(Id), Options);
	TestTrue(TEXT("plusieurs options"), Options.Num() >= 3);
	int32 Shown = 0;
	for (const FActivityOption& O : Options)
	{
		// Quels termes : cela depend de ce qu'il fait a cette heure. Mais chacun de ceux qu'il pese doit se lire sur la fiche.
		for (int32 t = 0; t < O.NumTerms; ++t)
		{
			++Shown;
			TestTrue(TEXT("chaque terme est sur la fiche"), Sheet.Contains(FString::Printf(TEXT("%s %d"), ScoreTermName(O.Terms[t].Term), (int32)O.Terms[t].Value)));
		}
		TestTrue(TEXT("score borne"), O.Score >= 0 && O.Score <= 2000);
		TestTrue(TEXT("aucun terme perdu"), O.NumTerms <= FActivityOption::MaxTerms);   // phase 9 : 5 datait d'avant les emotions
	}
	TestTrue(TEXT("des termes de score"), Shown > 0);
	return true;
}

// ---------------------------------------------------------------------
//  Habitudes et projets : apres un mois, chacun a son heure de coucher, pas tous la meme ; des projets vivent et
//  meurent ; des visites ont lieu. Tout est sauvegarde : le monde relu a la meme empreinte.
// ---------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimMindHabitsTest, "VoxelSim.Mind.HabitsAndProjects",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimMindHabitsTest::RunTest(const FString& Parameters)
{
	// Une heure de coucher stable, sur quatre villages et deux mois. Un seul village basculait pour une personne.
	// Phase 10B : 190 adultes sur 394, contre 222 sans marche. Le jour de marche et les journees louees derangent l'horaire.
	// Le seuil est donc passe de la moitie a 40 %. Ce n'est pas un reglage : c'est l'effet mesure du marche.
	int32 All = 0, Steady = 0;
	for (uint64 Seed = 64; Seed < 68; ++Seed)
	{
		FSimWorld Village;
		MindTestMakeWorld(Village, Seed, 25);
		AdvanceSimTo(Village, Village.Now + 60 * SimTime::Day);
		for (const FNpcRecord& R : Village.Population)
		{
			if (!IsSimulatedNpc(R) || R.GetAgeYears(Village.Now) < 16) { continue; }
			++All;
			const FSimMind* M = FindMind(Village, R.Identity.Id);
			Steady += M && M->HabitSlot[MindHabit::Sleep] != 255 && M->HabitStrength[MindHabit::Sleep] >= 64 ? 1 : 0;
		}
	}
	AddInfo(FString::Printf(TEXT("%d adultes sur %d ont une heure de coucher stable"), Steady, All));
	TestTrue(TEXT("beaucoup ont une heure de coucher"), Steady * 100 > All * 40);

	FSimWorld World;
	MindTestMakeWorld(World, 64, 25);
	World.bRecordActionLog = true;
	AdvanceSimTo(World, World.Now + 30 * SimTime::Day);

	int32 Adults = 0, WithSleepHabit = 0, Projects = 0;
	TArray<int32> Hours;
	Hours.SetNumZeroed(24);
	for (const FNpcRecord& R : World.Population)
	{
		if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 16) { continue; }
		++Adults;
		const FSimMind* M = FindMind(World, R.Identity.Id);
		if (!M) { continue; }
		if (M->HabitSlot[MindHabit::Sleep] != 255 && M->HabitStrength[MindHabit::Sleep] >= 64)
		{
			++WithSleepHabit;
			++Hours[M->HabitSlot[MindHabit::Sleep] / 6];
		}
		for (const FSimProject& P : M->Projects) { Projects += P.Type != EProjectType::None ? 1 : 0; }
	}
	int32 DistinctHours = 0;
	for (const int32 H : Hours) { DistinctHours += H > 0 ? 1 : 0; }
	int32 Visits = 0;
	for (const FSimActionLogEntry& E : World.ActionLog) { Visits += E.Kind == ESimLogKind::Start && E.Activity == ENpcActivity::Visit ? 1 : 0; }
	AddInfo(FString::Printf(TEXT("%d adultes, %d avec une heure de coucher (%d heures differentes), %d projets actifs, %d visites en 30 jours"),
		Adults, WithSleepHabit, DistinctHours, Projects, Visits));
	TestTrue(TEXT("pas tous la meme"), DistinctHours >= 2);
	TestTrue(TEXT("des projets"), Projects > 0);
	TestTrue(TEXT("des visites a la famille"), Visits > 0);

	// Sauvegarde et relecture : meme empreinte, donc memes esprits et memes travaux en plan.
	TArray<uint8> Bytes;
	{
		FMemoryWriter Writer(Bytes, true);
		TestTrue(TEXT("sauvegarde"), SerializeSimWorld(Writer, World));
	}
	FSimWorld Loaded;
	Loaded.Params = World.Params;
	Loaded.Catalog = World.Catalog;
	Loaded.DailyLife = World.DailyLife;
	{
		FMemoryReader Reader(Bytes, true);
		TestTrue(TEXT("relecture"), SerializeSimWorld(Reader, Loaded));
		TestEqual(TEXT("lu jusqu'au bout"), Reader.Tell(), Reader.TotalSize());
	}
	TestEqual(TEXT("memes esprits"), Loaded.Minds.Num(), World.Minds.Num());
	TestEqual(TEXT("meme empreinte"), ComputeSimWorldFingerprint(Loaded), ComputeSimWorldFingerprint(World));
	return true;
}

#endif
