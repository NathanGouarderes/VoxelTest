#include "Misc/AutomationTest.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/MemoryReader.h"
#include "HAL/PlatformTime.h"
#include "Sim/SimWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	// Noms propres a ce fichier (unity build).
	FPopulationGenParams WorldTestParams()
	{
		FPopulationGenParams P;
		P.WorldSeed = 77777;
		P.TownId = 5;
		P.Culture.Value = 1;
		P.Now = 1000 * SimTime::Year;
		return P;
	}

	TArray<uint8> WorldToBytes(FSimWorld& World)
	{
		TArray<uint8> Bytes;
		FMemoryWriter Writer(Bytes, /*bIsPersistent*/ true);
		SerializeSimWorld(Writer, World);
		return Bytes;
	}

	void ReportWorldErrors(FAutomationTestBase& Test, const TArray<FString>& Errors)
	{
		for (int32 i = 0; i < FMath::Min(Errors.Num(), 20); ++i)
		{
			Test.AddError(Errors[i]);
		}
		if (Errors.Num() > 20)
		{
			Test.AddError(FString::Printf(TEXT("... et %d autres violations"), Errors.Num() - 20));
		}
	}
}

// ---------------- 10 ans : une chronique plausible, une population valide ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimWorldTenYearsTest, "VoxelSim.World.TenYears",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	bool FSimWorldTenYearsTest::RunTest(const FString& Parameters)
{
	const FPopulationGenParams P = WorldTestParams();
	FSimWorld World;
	CreateSimWorld(World, P, FSimRules(), 300);

	const FSimTime Start = World.Now;
	const int32 Executed = AdvanceSimTo(World, Start + 10 * SimTime::Year);

	ReportWorldErrors(*this, ValidatePopulation(World.Population, World.Now));

	int32 Births = 0, Deaths = 0, Marriages = 0;
	FSimTime Previous = Start;
	for (const FChronicleEntry& E : World.Chronicle)
	{
		Births += (E.Type == EChronicleType::Birth) ? 1 : 0;
		Deaths += (E.Type == EChronicleType::Death) ? 1 : 0;
		Marriages += (E.Type == EChronicleType::Marriage) ? 1 : 0;
		if (E.Time < Previous || E.Time > World.Now)
		{
			AddError(FString::Printf(TEXT("Chronique hors ordre ou hors periode : %lld"), E.Time));
			break;
		}
		Previous = E.Time;
	}
	TestTrue(TEXT("Au moins une naissance"), Births > 0);
	TestTrue(TEXT("Au moins une mort"), Deaths > 0);
	TestTrue(TEXT("Au moins un mariage"), Marriages > 0);

	AddInfo(FString::Printf(TEXT("%d evenements executes : %d naissances, %d morts, %d mariages"), Executed, Births, Deaths, Marriages));
	AddInfo(FormatChronicle(World, 30));
	AddInfo(DescribePopulation(World.Population, World.Now));
	return !HasAnyErrors();
}

// ---------------- 5 ans + sauvegarde + rechargement + 5 ans == 10 ans d'une traite ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimWorldInterruptedTest, "VoxelSim.World.Interrupted",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	bool FSimWorldInterruptedTest::RunTest(const FString& Parameters)
{
	const FPopulationGenParams P = WorldTestParams();
	const FSimRules Rules;
	const FSimTime Start = P.Now;
	const FSimTime Mid = Start + 5 * SimTime::Year;
	const FSimTime End = Start + 10 * SimTime::Year;

	// A : d'une traite.
	FSimWorld A;
	CreateSimWorld(A, P, Rules, 300);
	AdvanceSimTo(A, End);
	const TArray<uint8> BytesA = WorldToBytes(A);

	// B : jusqu'a mi-parcours, puis sauvegarde.
	FSimWorld B;
	CreateSimWorld(B, P, Rules, 300);
	AdvanceSimTo(B, Mid);
	const TArray<uint8> BytesB = WorldToBytes(B);

	// C : un monde VIDE, la configuration reinjectee, l'etat recharge, puis la fin du parcours.
	FSimWorld C;
	C.Params = P;
	C.Rules = Rules;
	{
		FMemoryReader Reader(BytesB, /*bIsPersistent*/ true);
		TestTrue(TEXT("Rechargement a mi-parcours"), SerializeSimWorld(Reader, C));
		TestEqual(TEXT("Fichier lu jusqu'au bout"), Reader.Tell(), Reader.TotalSize());
	}
	AdvanceSimTo(C, End);
	const TArray<uint8> BytesC = WorldToBytes(C);

	TestTrue(TEXT("Interrompu == d'une traite, octet pour octet"), BytesA == BytesC);
	return !HasAnyErrors();
}

// ---------------- Un siecle : temps mesure, population toujours valide ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimWorldCenturyTest, "VoxelSim.World.Century",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	bool FSimWorldCenturyTest::RunTest(const FString& Parameters)
{
	const FPopulationGenParams P = WorldTestParams();
	FSimWorld World;
	CreateSimWorld(World, P, FSimRules(), 300);

	const double T0 = FPlatformTime::Seconds();
	const int32 Executed = AdvanceSimTo(World, P.Now + 100 * SimTime::Year);
	const double Elapsed = FPlatformTime::Seconds() - T0;

	ReportWorldErrors(*this, ValidatePopulation(World.Population, World.Now));
	AddInfo(FString::Printf(TEXT("Un siecle en %.3f s : %d evenements, %d dossiers, %d evenements encore en file"),
		Elapsed, Executed, World.Population.Num(), World.EventHeap.Num()));
	AddInfo(DescribePopulation(World.Population, World.Now));
	return !HasAnyErrors();
}

#endif // WITH_DEV_AUTOMATION_TESTS