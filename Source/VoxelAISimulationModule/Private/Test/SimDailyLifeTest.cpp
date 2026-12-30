#include "Misc/AutomationTest.h"
#include "Algo/Reverse.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/MemoryReader.h"
#include "Catalog/SimCatalog.h"
#include "Sim/SimWorld.h"
#include "Sim/SimDailyLife.h"
#include "Sim/SimUtility.h"
#include "Sim/SimPlayers.h"

#if WITH_DEV_AUTOMATION_TESTS

// =====================================================================
//  Tests du socle (tuto Phase 0) et de l'utilite (phase B).
//  Ils lisent le VRAI catalogue : Content/SimCatalog/*.json.
// =====================================================================
namespace
{
	// Noms prefixes "DailyTest" : uniques dans le build unity.

	bool DailyTestLoadSource(FAutomationTestBase& Test, FSimCatalogSource& Out)
	{
		TArray<FString> Errors;
		const bool bOk = LoadSimCatalogSource(GetDefaultSimCatalogDirectory(), Out, Errors);
		for (const FString& E : Errors) { Test.AddError(E); }
		return bOk;
	}

	TSharedPtr<const FSimCatalog> DailyTestCatalog(FAutomationTestBase& Test)
	{
		FSimCatalogSource Source;
		if (!DailyTestLoadSource(Test, Source)) { return nullptr; }
		TSharedPtr<FSimCatalog> Cat = MakeShared<FSimCatalog>();
		TArray<FString> Errors, Warnings;
		if (!CompileSimCatalog(Source, *Cat, Errors, Warnings))
		{
			for (const FString& E : Errors) { Test.AddError(E); }
			return nullptr;
		}
		return Cat;
	}

	FPopulationGenParams DailyTestParams(uint64 Seed)
	{
		FPopulationGenParams P;
		P.WorldSeed = Seed;
		P.TownId = 3;
		P.Culture.Value = 1;
		P.Now = 1000 * SimTime::Year;     // une origine "au milieu de l'histoire", comme les autres tests
		return P;
	}

	FSimWorldConfig DailyTestConfig(TSharedPtr<const FSimCatalog> Catalog, bool bUtility)
	{
		FSimWorldConfig Config;
		Config.Catalog = Catalog;
		Config.DailyLife.bUseUtility = bUtility;
		return Config;
	}

	void DailyTestMakeWorld(FSimWorld& World, uint64 Seed, uint32 Households, const FSimWorldConfig& Config)
	{
		CreateSimWorld(World, DailyTestParams(Seed), FSimRules(), Households, Config);
		EnableDailyLife(World);
	}

	/** Avance jour par jour ; empreinte a la fin de chaque jour ; s'arrete au premier invariant viole. */
	bool DailyTestRun(FAutomationTestBase& Test, FSimWorld& World, int32 Days, TArray<uint64>* OutFingerprints, bool bCheckInvariants)
	{
		for (int32 d = 0; d < Days; ++d)
		{
			AdvanceSimTo(World, World.Now + SimTime::Day);
			if (bCheckInvariants)
			{
				FString Error;
				if (!CheckSimInvariants(World, Error))
				{
					Test.AddError(FString::Printf(TEXT("Jour %d : %s"), d + 1, *Error));
					return false;
				}
			}
			if (OutFingerprints) { OutFingerprints->Add(ComputeSimWorldFingerprint(World)); }
		}
		return true;
	}
}

// ---------------- Catalogue : les fichiers du depot compilent, sans avertissement ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimCatalogCompilesTest, "VoxelSim.Catalog.Compiles",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSimCatalogCompilesTest::RunTest(const FString& Parameters)
{
	FSimCatalogSource Source;
	if (!DailyTestLoadSource(*this, Source)) { return false; }
	FSimCatalog Cat;
	TArray<FString> Errors, Warnings;
	TestTrue(TEXT("Compilation reussie"), CompileSimCatalog(Source, Cat, Errors, Warnings));
	for (const FString& E : Errors)   { AddError(E); }
	for (const FString& W : Warnings) { AddWarning(W); }
	TestEqual(TEXT("Aucun avertissement"), Warnings.Num(), 0);
	// Critere de sortie 0.2 : au moins 7 marchandises, 8 recettes, 4 metiers, 5 types de lieux.
	TestTrue(TEXT(">= 7 marchandises"), Cat.Goods.Num() >= 7);
	TestTrue(TEXT(">= 8 recettes"), Cat.Recipes.Num() >= 8);
	TestTrue(TEXT(">= 4 metiers"), Cat.Jobs.Num() >= 4);
	TestTrue(TEXT(">= 5 types de lieux"), Cat.PlaceTypes.Num() >= 5);
	// Index inverses et masques.
	const FGoodIndex Fer = Cat.FindGood(TEXT("Fer"));
	if (TestTrue(TEXT("Fer existe"), Fer.IsValid()))
	{
		TestTrue(TEXT("Fer produit par une recette"), Cat.Good(Fer).ProducedBy.Num() > 0);
		TestTrue(TEXT("Fer consomme par une recette"), Cat.Good(Fer).ConsumedBy.Num() > 0);
	}
	const FPlaceTypeIndex Forge = Cat.FindPlaceType(TEXT("Forge"));
	const FRecipeIndex Epee = Cat.FindRecipe(TEXT("ForgerEpee"));
	if (Forge.IsValid() && Epee.IsValid())
	{
		TestTrue(TEXT("La forge permet ForgerEpee"), Cat.PlaceType(Forge).AllowedRecipes.Contains(Epee));
	}
	AddInfo(Cat.Describe());
	return true;
}

// ---------------- Catalogue : une faute de frappe est refusee, avec table, ligne et champ ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimCatalogTypoTest, "VoxelSim.Catalog.TypoRefused",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSimCatalogTypoTest::RunTest(const FString& Parameters)
{
	FSimCatalogSource Source;
	if (!DailyTestLoadSource(*this, Source)) { return false; }
	bool bChanged = false;
	for (FSimRecipeSource& R : Source.Recipes)
	{
		if (R.Id == FName(TEXT("ForgerEpee")))
		{
			for (FSimQuantitySource& In : R.Inputs)
			{
				if (In.Good == FName(TEXT("Fer"))) { In.Good = TEXT("Fre"); bChanged = true; }
			}
		}
	}
	TestTrue(TEXT("La faute a ete introduite"), bChanged);
	FSimCatalog Cat;
	TArray<FString> Errors, Warnings;
	TestFalse(TEXT("Compilation refusee"), CompileSimCatalog(Source, Cat, Errors, Warnings));
	const bool bNamed = Errors.ContainsByPredicate([](const FString& E)
	{
		return E.Contains(TEXT("[Recipes]")) && E.Contains(TEXT("ForgerEpee")) && E.Contains(TEXT("Inputs[")) && E.Contains(TEXT("'Fre'"));
	});
	TestTrue(TEXT("Le message nomme la table, la ligne, le champ et la valeur"), bNamed);
	for (const FString& E : Errors) { AddInfo(E); }
	return true;
}

// ---------------- Catalogue : empreinte stable, independante de l'ordre des lignes ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimCatalogFingerprintTest, "VoxelSim.Catalog.FingerprintStable",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSimCatalogFingerprintTest::RunTest(const FString& Parameters)
{
	FSimCatalogSource Source;
	if (!DailyTestLoadSource(*this, Source)) { return false; }
	TArray<FString> Errors, Warnings;
	FSimCatalog A, B, C, D;
	CompileSimCatalog(Source, A, Errors, Warnings);
	CompileSimCatalog(Source, B, Errors, Warnings);
	TestTrue(TEXT("Deux compilations : meme empreinte"), A.Fingerprint == B.Fingerprint && A.Fingerprint != 0);

	FSimCatalogSource Reversed = Source;                       // ordre des lignes inverse dans le fichier
	Algo::Reverse(Reversed.Goods);
	Algo::Reverse(Reversed.Recipes);
	Algo::Reverse(Reversed.Jobs);
	Algo::Reverse(Reversed.PlaceTypes);
	CompileSimCatalog(Reversed, C, Errors, Warnings);
	TestTrue(TEXT("Ordre different : memes numeros, meme empreinte"), A.Fingerprint == C.Fingerprint);
	TestEqual(TEXT("Ordre different : meme indice de recette"), A.FindRecipe(TEXT("ForgerEpee")).Value, C.FindRecipe(TEXT("ForgerEpee")).Value);

	FSimCatalogSource Changed = Source;
	Changed.Recipes[0].DurationMinutes += 1;                   // une seule valeur change
	CompileSimCatalog(Changed, D, Errors, Warnings);
	TestTrue(TEXT("Une duree change : l'empreinte change"), A.Fingerprint != D.Fingerprint);
	TestEqual(TEXT("Aucune erreur"), Errors.Num(), 0);
	return true;
}

// ---------------- Catalogue : une boucle de deux recettes qui cree de la matiere est detectee ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimCatalogMatterLoopTest, "VoxelSim.Catalog.MatterLoop",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSimCatalogMatterLoopTest::RunTest(const FString& Parameters)
{
	FSimCatalogSource Source;
	if (!DailyTestLoadSource(*this, Source)) { return false; }

	// QS3.3 : 1 fer -> 3 clous, et 2 clous -> 1 fer. 2 x la premiere + 3 x la seconde = +1 fer a partir de rien.
	FSimGoodSource Clou;
	Clou.Id = TEXT("Clou");
	Source.Goods.Add(Clou);
	FSimRecipeSource ToNails;
	ToNails.Id = TEXT("TestClous");
	ToNails.Inputs.Add({ TEXT("Fer"), 1 });
	ToNails.Outputs.Add({ TEXT("Clou"), 3 });
	ToNails.Equipment.Add(TEXT("Equipement.Enclume"));
	ToNails.DurationMinutes = 60;
	FSimRecipeSource ToIron = ToNails;
	ToIron.Id = TEXT("TestFerDeClous");
	ToIron.Inputs = { { TEXT("Clou"), 2 } };
	ToIron.Outputs = { { TEXT("Fer"), 1 } };
	Source.Recipes.Add(ToNails);
	Source.Recipes.Add(ToIron);

	FSimCatalog Cat;
	TArray<FString> Errors, Warnings;
	TestFalse(TEXT("Boucle refusee"), CompileSimCatalog(Source, Cat, Errors, Warnings));
	TestTrue(TEXT("Le message parle de boucle"), Errors.ContainsByPredicate([](const FString& E) { return E.Contains(TEXT("boucle")); }));
	for (const FString& E : Errors) { AddInfo(E); }
	return true;
}

// ---------------- Vie quotidienne : meme graine -> memes empreintes chaque jour ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimDailyDeterministicTest, "VoxelSim.Daily.Deterministic",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSimDailyDeterministicTest::RunTest(const FString& Parameters)
{
	const TSharedPtr<const FSimCatalog> Cat = DailyTestCatalog(*this);
	if (!Cat.IsValid()) { return false; }
	for (const bool bUtility : { false, true })
	{
		FSimWorld A, B;
		DailyTestMakeWorld(A, 4242, 20, DailyTestConfig(Cat, bUtility));
		DailyTestMakeWorld(B, 4242, 20, DailyTestConfig(Cat, bUtility));
		TArray<uint64> FA, FB;
		DailyTestRun(*this, A, 30, &FA, false);
		DailyTestRun(*this, B, 30, &FB, false);
		TestTrue(*FString::Printf(TEXT("%s : memes empreintes sur 30 jours"), bUtility ? TEXT("Utilite") : TEXT("Regle bete")), FA.Num() == 30 && FA == FB);

		FSimWorld C;                                           // autre graine : doit differer
		DailyTestMakeWorld(C, 4243, 20, DailyTestConfig(Cat, bUtility));
		TArray<uint64> FC;
		DailyTestRun(*this, C, 1, &FC, false);
		TestTrue(TEXT("Autre graine : autre empreinte"), FA.Num() > 0 && FC.Num() > 0 && FA[0] != FC[0]);
	}
	return true;
}

// ---------------- Vie quotidienne : 200 jours d'un coup = 100 + sauvegarde + rechargement + 100 ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimDailySaveRoundTripTest, "VoxelSim.Daily.SaveRoundTrip",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSimDailySaveRoundTripTest::RunTest(const FString& Parameters)
{
	const TSharedPtr<const FSimCatalog> Cat = DailyTestCatalog(*this);
	if (!Cat.IsValid()) { return false; }
	for (const bool bUtility : { false, true })
	{
		const FSimWorldConfig Config = DailyTestConfig(Cat, bUtility);
		FSimWorld A;
		DailyTestMakeWorld(A, 9001, 20, Config);
		DailyTestRun(*this, A, 200, nullptr, false);
		const uint64 FingerprintA = ComputeSimWorldFingerprint(A);

		FSimWorld B;
		DailyTestMakeWorld(B, 9001, 20, Config);
		DailyTestRun(*this, B, 100, nullptr, false);
		TArray<uint8> Bytes;
		{
			FMemoryWriter Writer(Bytes, /*bIsPersistent*/ true);
			TestTrue(TEXT("Sauvegarde"), SerializeSimWorld(Writer, B));
		}
		// Monde NEUF : on reinjecte la configuration (non sauvegardee), puis on charge.
		FSimWorld Loaded;
		Loaded.Params = B.Params;
		Loaded.Rules = B.Rules;
		Loaded.Social = Config.Social;
		Loaded.Town = Config.Town;
		Loaded.Jobs = Config.Jobs;
		Loaded.DailyLife = Config.DailyLife;
		Loaded.Catalog = Config.Catalog;
		{
			FMemoryReader Reader(Bytes, /*bIsPersistent*/ true);
			TestTrue(TEXT("Rechargement"), SerializeSimWorld(Reader, Loaded));
			TestEqual(TEXT("Fichier lu jusqu'au bout"), Reader.Tell(), Reader.TotalSize());
		}
		FString Error;
		TestTrue(TEXT("Invariants apres rechargement"), CheckSimInvariants(Loaded, Error));
		if (!Error.IsEmpty()) { AddError(Error); }
		DailyTestRun(*this, Loaded, 100, nullptr, false);
		TestTrue(*FString::Printf(TEXT("%s : meme empreinte au jour 200"), bUtility ? TEXT("Utilite") : TEXT("Regle bete")),
			ComputeSimWorldFingerprint(Loaded) == FingerprintA);
	}
	return true;
}

// ---------------- Vie quotidienne : les invariants tiennent chaque jour, et l'economie tourne ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimDailyInvariantsTest, "VoxelSim.Daily.Invariants",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSimDailyInvariantsTest::RunTest(const FString& Parameters)
{
	const TSharedPtr<const FSimCatalog> Cat = DailyTestCatalog(*this);
	if (!Cat.IsValid()) { return false; }
	FSimWorld World;
	DailyTestMakeWorld(World, 1234, 20, DailyTestConfig(Cat, false));
	FString Error;
	TestTrue(TEXT("Invariants au depart"), CheckSimInvariants(World, Error));
	if (!Error.IsEmpty()) { AddError(Error); }
	TestTrue(TEXT("60 jours sans violation"), DailyTestRun(*this, World, 60, nullptr, true));

	int64 Produced = 0;
	for (const FSimGoodLedger& L : World.Ledger) { Produced += L.Produced; }
	TestTrue(TEXT("Quelque chose a ete produit"), Produced > 0);
	AddInfo(DailySummaryCsvHeader(World));
	AddInfo(DailySummaryCsvRow(World, 60));
	return true;
}

// ---------------- Utilite : une routine jour/nuit emerge, sans emploi du temps ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimUtilityDayNightTest, "VoxelSim.Utility.DayNight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSimUtilityDayNightTest::RunTest(const FString& Parameters)
{
	const TSharedPtr<const FSimCatalog> Cat = DailyTestCatalog(*this);
	if (!Cat.IsValid()) { return false; }
	FSimWorld World;
	DailyTestMakeWorld(World, 555, 20, DailyTestConfig(Cat, true));
	DailyTestRun(*this, World, 5, nullptr, true);               // mise en route : les besoins de depart s'effacent
	World.bRecordActionLog = true;
	World.ActionLog.Reset();
	DailyTestRun(*this, World, 10, nullptr, true);

	// Activites demarrees, par heure de la journee.
	int32 SleepNight = 0, SleepDay = 0, WorkDay = 0, WorkNight = 0;
	for (const FSimActionLogEntry& E : World.ActionLog)
	{
		if (E.Kind != ESimLogKind::Start) { continue; }
		const int32 Light = SimUtility::Daylight(E.Time);
		if (E.Activity == ENpcActivity::Sleep) { (Light < 500 ? SleepNight : SleepDay)++; }
		if (E.Activity == ENpcActivity::Work)  { (Light >= 500 ? WorkDay : WorkNight)++; }
	}
	AddInfo(FString::Printf(TEXT("Sommeil : %d la nuit, %d le jour. Travail : %d le jour, %d la nuit."), SleepNight, SleepDay, WorkDay, WorkNight));
	TestTrue(TEXT("On dort surtout la nuit"), SleepNight > SleepDay);
	TestTrue(TEXT("On travaille surtout le jour"), WorkDay > WorkNight);
	return true;
}

// ---------------- Utilite : deux personnalites, deux comportements ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimUtilityPersonalityTest, "VoxelSim.Utility.Personality",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSimUtilityPersonalityTest::RunTest(const FString& Parameters)
{
	const TSharedPtr<const FSimCatalog> Cat = DailyTestCatalog(*this);
	if (!Cat.IsValid()) { return false; }
	FSimWorld World;
	CreateSimWorld(World, DailyTestParams(777), FSimRules(), 20, DailyTestConfig(Cat, true));
	// Un soir a 19 h, un PNJ sans metier, un peu stresse et pas fatigue : taverne ou pas ?
	World.Now = (World.Now / SimTime::Day + 1) * SimTime::Day + 19 * SimTime::Hour;

	const FNpcRecord* Base = nullptr;
	for (const FNpcRecord& R : World.Population)
	{
		if (IsSimulatedNpc(R)) { Base = &R; break; }
	}
	if (!TestNotNull(TEXT("Un PNJ"), Base)) { return false; }

	auto CountRelax = [&](int8 Sociability)
	{
		FNpcRecord R = *Base;                                  // copie : le monde n'est pas modifie
		R.State.Job = FJobId();
		R.Identity.Personality[(int32)EPersonalityAxis::Sociability] = Sociability;
		R.Needs[(int32)ENeed::Hunger].SetValue(100, World.Now);
		R.Needs[(int32)ENeed::Fatigue].SetValue(300, World.Now);
		R.Needs[(int32)ENeed::Stress].SetValue(150, World.Now);
		R.State.Interests[(int32)EInterest::Festivity] = 0;   // seule la sociabilite differe
		int32 Relax = 0;
		for (uint64 i = 0; i < 400; ++i)
		{
			FSimRandom Rng(SimSeed::Combine(99, i));
			Relax += ChooseActivityByUtility(World, R, Rng).Type == ENpcActivity::Relax ? 1 : 0;
		}
		return Relax;
	};
	// Phase 10A : une maison neuve a des courses a faire. On prend quelqu'un que rien n'attend ce soir-la.
	for (const FNpcRecord& R : World.Population)
	{
		if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 16) { continue; }
		Base = &R;
		if (CountRelax(100) > 0) { break; }
	}
	const int32 Social = CountRelax(100);
	const int32 Shy = CountRelax(-100);
	AddInfo(FString::Printf(TEXT("Taverne sur 400 soirs : sociable %d, timide %d"), Social, Shy));
	TestTrue(TEXT("Le sociable va plus souvent a la taverne"), Social > Shy);

	// Journal des decisions : chaque choix est relisible.
	World.bRecordDecisions = true;
	FSimRandom Rng(1);
	ChooseActivityByUtility(World, *Base, Rng);
	TestEqual(TEXT("Une ligne de journal par decision"), World.DecisionLog.Num(), 1);
	if (World.DecisionLog.Num() > 0) { AddInfo(World.DecisionLog[0]); }
	return true;
}

// ---------------- Joueurs : dossier idempotent, jamais simule, sauvegarde ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimPlayersRegisterTest, "VoxelSim.Players.Register",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSimPlayersRegisterTest::RunTest(const FString& Parameters)
{
	FSimWorld World;
	CreateSimWorld(World, DailyTestParams(31337), FSimRules(), 20);
	const FGuid Guid(1, 2, 3, 4);
	const FNpcId Id = RegisterPlayerCharacter(World, Guid, ENpcSex::Male);
	TestTrue(TEXT("Dossier cree"), Id.IsValid());
	TestEqual(TEXT("Idempotent"), RegisterPlayerCharacter(World, Guid, ENpcSex::Female).Value, Id.Value);
	TestEqual(TEXT("Retrouve par son UUID"), FindPlayerCharacter(World, Guid).Value, Id.Value);
	const FNpcId Other = RegisterPlayerCharacter(World, FGuid(5, 6, 7, 8), ENpcSex::Female);
	TestTrue(TEXT("Deux joueurs, deux Id"), Other.IsValid() && Other != Id);

	SetPlayerPresence(World, Id, true, FIntVector(10, 20, 30));
	TestTrue(TEXT("Present"), World.FindNpc(Id)->State.bPresent);
	TestTrue(TEXT("Dans le monde"), IsInWorld(*World.FindNpc(Id)));
	TestFalse(TEXT("Pas simule"), IsSimulatedNpc(*World.FindNpc(Id)));

	EnableDailyLife(World);
	AdvanceSimTo(World, World.Now + 5 * SimTime::Year);
	const FNpcRecord* P = World.FindNpc(Id);
	TestTrue(TEXT("Toujours vivant"), P && P->State.bAlive);
	TestFalse(TEXT("Jamais marie par la simulation"), P && P->State.Spouse.IsValid());
	TestFalse(TEXT("Jamais de metier"), P && P->State.Job.IsValid());
	TestTrue(TEXT("Aucune activite"), P && P->State.Activity.Type == ENpcActivity::None);
	FString Error;
	TestTrue(TEXT("Lieux valides"), ValidatePlaces(World, Error));
	if (!Error.IsEmpty()) { AddError(Error); }

	TArray<uint8> Bytes;
	{
		FMemoryWriter Writer(Bytes, true);
		SerializeSimWorld(Writer, World);
	}
	FSimWorld Loaded;
	Loaded.Params = World.Params;
	{
		FMemoryReader Reader(Bytes, true);
		TestTrue(TEXT("Rechargement"), SerializeSimWorld(Reader, Loaded));
	}
	TestEqual(TEXT("UUID retrouve apres rechargement"), FindPlayerCharacter(Loaded, Guid).Value, Id.Value);
	TestTrue(TEXT("Vie quotidienne toujours allumee"), Loaded.bDailyLifeEnabled);
	TestTrue(TEXT("Position sauvegardee"), Loaded.PlayerCharacters.Num() == 2 && Loaded.PlayerCharacters[0].LastPositionMeters == FIntVector(10, 20, 30));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
