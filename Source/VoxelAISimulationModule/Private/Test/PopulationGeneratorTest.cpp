#include "Misc/AutomationTest.h"
#include "Serialization/MemoryWriter.h"
#include "Npc/NpcRecord.h"
#include "Npc/PopulationGenerator.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr FSimTime TestYears(int64 N) { return N * SimTime::Year; }

	FPopulationGenParams MakeParams()
	{
		FPopulationGenParams P;
		P.WorldSeed = 20261121;
		P.TownId = 3;
		P.Culture.Value = 1;
		P.Now = TestYears(1000);                       // an 1000 : toutes les dates restent positives
		return P;
	}

	// Copie volontaire : SerializeNpcPopulation demande un tableau modifiable (il sert aussi au chargement).
	TArray<uint8> ToBytes(TArray<FNpcRecord> Population)
	{
		TArray<uint8> Bytes;
		FMemoryWriter Writer(Bytes, /*bIsPersistent*/ true);
		SerializeNpcPopulation(Writer, Population);
		return Bytes;
	}

	void ReportErrors(FAutomationTestBase& Test, const TArray<FString>& Errors)
	{
		for (int32 i = 0; i < FMath::Min(Errors.Num(), 20); ++i)   // les 20 premieres suffisent a diagnostiquer
		{
			Test.AddError(Errors[i]);
		}
		if (Errors.Num() > 20)
		{
			Test.AddError(FString::Printf(TEXT("... et %d autres violations"), Errors.Num() - 20));
		}
	}

	FNpcRecord MakeRecord(uint32 Member, ENpcSex Sex, FSimTime Birth)
	{
		FNpcRecord R;
		R.Identity.Id = MakeNpcId(1, 0, Member);
		R.Identity.Sex = Sex;
		R.Identity.BirthTime = Birth;
		R.Identity.AdultHeightCm = 170;                          // sinon le validateur refuse 0 cm
		return R;
	}
}

// ---------------- 2a : identifiants ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNpcIdLayoutTest, "VoxelSim.Population.IdLayout",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	bool FNpcIdLayoutTest::RunTest(const FString& Parameters)
{
	const FNpcIdParts A = DecodeNpcId(MakeNpcId(3, 12, 2));
	TestEqual(TEXT("Ville"), (int32)A.Town, 3);
	TestEqual(TEXT("Foyer"), (int32)A.Household, 12);
	TestEqual(TEXT("Membre"), (int32)A.Member, 2);

	const uint32 MaxT = NpcIdLayout::MaxTowns - 1;
	const uint32 MaxH = NpcIdLayout::MaxHouseholds - 1;
	const uint32 MaxM = NpcIdLayout::MaxMembers - 1;
	const FNpcIdParts B = DecodeNpcId(MakeNpcId(MaxT, MaxH, MaxM));   // les bornes ne debordent pas sur le voisin
	TestEqual(TEXT("Ville max"), B.Town, MaxT);
	TestEqual(TEXT("Foyer max"), B.Household, MaxH);
	TestEqual(TEXT("Membre max"), B.Member, MaxM);

	TestTrue(TEXT("Le plus petit Id valide n'est pas 0"), MakeNpcId(1, 0, 0).IsValid());
	return !HasAnyErrors();
}

// ---------------- Critere 2 : une ville de 300 foyers passe le validateur ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTownValidTest, "VoxelSim.Population.TownIsValid",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	bool FTownValidTest::RunTest(const FString& Parameters)
{
	const FPopulationGenParams P = MakeParams();
	TArray<FNpcRecord> Town;
	GenerateTown(P, 300, Town);

	TestTrue(TEXT("Au moins les 600 fondateurs"), Town.Num() >= 600);
	ReportErrors(*this, ValidatePopulation(Town, P.Now));
	AddInfo(DescribePopulation(Town, P.Now));                    // critere 4 : la pyramide, lisible dans les resultats
	return !HasAnyErrors();
}

// ---------------- Critere 1 : meme graine, memes octets ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTownDeterministicTest, "VoxelSim.Population.Deterministic",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	bool FTownDeterministicTest::RunTest(const FString& Parameters)
{
	const FPopulationGenParams P = MakeParams();
	TArray<FNpcRecord> First, Second;
	GenerateTown(P, 300, First);
	GenerateTown(P, 300, Second);
	TestTrue(TEXT("Deux generations identiques octet pour octet"), ToBytes(First) == ToBytes(Second));
	return !HasAnyErrors();
}

// ---------------- Critere 3 : le foyer 137 seul == le foyer 137 dans la ville ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHouseholdAloneTest, "VoxelSim.Population.HouseholdAlone",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	bool FHouseholdAloneTest::RunTest(const FString& Parameters)
{
	const FPopulationGenParams P = MakeParams();

	TArray<FNpcRecord> Town;
	GenerateTown(P, 300, Town);
	TArray<FNpcRecord> FromTown;
	for (const FNpcRecord& R : Town)
	{
		if (DecodeNpcId(R.Identity.Id).Household == 137)        // l'Id suffit a retrouver son foyer
		{
			FromTown.Add(R);
		}
	}

	TArray<FNpcRecord> Alone;
	GenerateHousehold(P, 137, Alone);

	TestTrue(TEXT("Le foyer contient ses deux fondateurs"), Alone.Num() >= 2);
	TestTrue(TEXT("Foyer seul == foyer dans la ville"), ToBytes(Alone) == ToBytes(FromTown));
	return !HasAnyErrors();
}

// ---------------- Le validateur sait detecter : on lui donne des populations fausses ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FValidatorDetectsTest, "VoxelSim.Population.ValidatorDetects",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	bool FValidatorDetectsTest::RunTest(const FString& Parameters)
{
	const FSimTime Now = TestYears(1000);

	// Reference : une famille correcte ne doit produire AUCUNE violation.
	{
		FNpcRecord Dad = MakeRecord(0, ENpcSex::Male, TestYears(950));
		FNpcRecord Mom = MakeRecord(1, ENpcSex::Female, TestYears(952));
		FNpcRecord Kid = MakeRecord(2, ENpcSex::Male, TestYears(980));
		Dad.State.Spouse = Mom.Identity.Id;
		Mom.State.Spouse = Dad.Identity.Id;
		Kid.Identity.Father = Dad.Identity.Id;
		Kid.Identity.Mother = Mom.Identity.Id;
		const TArray<FString> Errors = ValidatePopulation({ Dad, Mom, Kid }, Now);
		ReportErrors(*this, Errors);
	}
	// Pere trop jeune (5 ans d'ecart).
	{
		FNpcRecord Dad = MakeRecord(0, ENpcSex::Male, TestYears(975));
		FNpcRecord Kid = MakeRecord(2, ENpcSex::Male, TestYears(980));
		Kid.Identity.Father = Dad.Identity.Id;
		TestTrue(TEXT("Detecte un pere trop jeune"), ValidatePopulation({ Dad, Kid }, Now).Num() > 0);
	}
	// Mere de sexe masculin.
	{
		FNpcRecord Mom = MakeRecord(1, ENpcSex::Male, TestYears(950));
		FNpcRecord Kid = MakeRecord(2, ENpcSex::Male, TestYears(980));
		Kid.Identity.Mother = Mom.Identity.Id;
		TestTrue(TEXT("Detecte une mere du mauvais sexe"), ValidatePopulation({ Mom, Kid }, Now).Num() > 0);
	}
	// Mariage non reciproque.
	{
		FNpcRecord A = MakeRecord(0, ENpcSex::Male, TestYears(950));
		FNpcRecord B = MakeRecord(1, ENpcSex::Female, TestYears(952));
		A.State.Spouse = B.Identity.Id;                          // B ne pointe pas vers A
		TestTrue(TEXT("Detecte un mariage non reciproque"), ValidatePopulation({ A, B }, Now).Num() > 0);
	}
	// Identifiant en double.
	{
		FNpcRecord A = MakeRecord(0, ENpcSex::Male, TestYears(950));
		FNpcRecord B = MakeRecord(0, ENpcSex::Female, TestYears(952));
		TestTrue(TEXT("Detecte un identifiant en double"), ValidatePopulation({ A, B }, Now).Num() > 0);
	}
	// Enfant ne apres la mort de sa mere.
	{
		FNpcRecord Mom = MakeRecord(1, ENpcSex::Female, TestYears(950));
		Mom.State.bAlive = false;
		Mom.State.DeathTime = TestYears(970);
		FNpcRecord Kid = MakeRecord(2, ENpcSex::Male, TestYears(975));
		Kid.Identity.Mother = Mom.Identity.Id;
		TestTrue(TEXT("Detecte une naissance posthume"), ValidatePopulation({ Mom, Kid }, Now).Num() > 0);
	}
	return !HasAnyErrors();
}

#endif // WITH_DEV_AUTOMATION_TESTS