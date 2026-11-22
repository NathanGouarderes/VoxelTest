#include "Misc/AutomationTest.h"
#include "Npc/PopulationGenerator.h"
#include "Random/SimSeed.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	FPopulationGenParams MakeInheritanceParams()
	{
		FPopulationGenParams P;
		P.WorldSeed = 42424242;
		P.TownId = 7;
		P.Culture.Value = 1;
		P.Now = 1000 * SimTime::Year;
		return P;
	}

	// Moyenne et ecart-type. Flottants autorises ici : c'est une MESURE, pas la simulation.
	struct FStats
	{
		double Sum = 0.0;
		double SumSq = 0.0;
		int32  N = 0;
		void   Add(double V) { Sum += V; SumSq += V * V; ++N; }
		double Mean() const { return N ? Sum / N : 0.0; }
		double Sigma() const { return N ? FMath::Sqrt(FMath::Max(0.0, SumSq / N - Mean() * Mean())) : 0.0; }
	};

	bool IsFounderOrInLaw(const FNpcRecord& R)                   // parents inconnus : tires dans la culture
	{
		const uint32 M = DecodeNpcId(R.Identity.Id).Member;
		return M == HouseholdLayout::FounderMale || M == HouseholdLayout::FounderFemale || M == HouseholdLayout::InLawSpouse;
	}

	bool IsGrandchild(const FNpcRecord& R)                       // deux generations d'heritage
	{
		return DecodeNpcId(R.Identity.Id).Member >= HouseholdLayout::FirstGrandchild;
	}

	double HeightDeviation(const FNpcRecord& R, const FCultureProfile& C)
	{
		return (double)R.Identity.AdultHeightCm - C.MeanHeightCm[(int32)R.Identity.Sex];
	}
}

// ---------------- La diversite ne s'effondre pas au fil des generations ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInheritanceDiversityTest, "VoxelSim.Population.InheritanceDiversity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	bool FInheritanceDiversityTest::RunTest(const FString& Parameters)
{
	const FPopulationGenParams P = MakeInheritanceParams();
	const FCultureProfile& C = P.Profile;
	TArray<FNpcRecord> Town;
	GenerateTown(P, 3000, Town);

	FStats FounderHeight, GrandHeight, FounderAxis, GrandAxis;
	for (const FNpcRecord& R : Town)
	{
		const double Axis0 = (double)R.Identity.Personality[0] - C.PersonalityMean[0];
		if (IsFounderOrInLaw(R))
		{
			FounderHeight.Add(HeightDeviation(R, C));
			FounderAxis.Add(Axis0);
		}
		else if (IsGrandchild(R))
		{
			GrandHeight.Add(HeightDeviation(R, C));
			GrandAxis.Add(Axis0);
		}
	}

	AddInfo(FString::Printf(TEXT("Taille   : fondateurs %.2f +/- %.2f (n=%d) | petits-enfants %.2f +/- %.2f (n=%d)"),
		FounderHeight.Mean(), FounderHeight.Sigma(), FounderHeight.N, GrandHeight.Mean(), GrandHeight.Sigma(), GrandHeight.N));
	AddInfo(FString::Printf(TEXT("Axe 0    : fondateurs %.2f +/- %.2f | petits-enfants %.2f +/- %.2f"),
		FounderAxis.Mean(), FounderAxis.Sigma(), GrandAxis.Mean(), GrandAxis.Sigma()));

	TestTrue(TEXT("Echantillon de petits-enfants suffisant"), GrandHeight.N > 500);

	// Moyennes proches de la culture, ecarts-types dans +/-20 % de la cible : aucune derive, aucun effondrement.
	TestTrue(TEXT("Taille moyenne des fondateurs"), FMath::Abs(FounderHeight.Mean()) < 2.0);
	TestTrue(TEXT("Taille moyenne des petits-enfants"), FMath::Abs(GrandHeight.Mean()) < 2.0);
	TestTrue(TEXT("Diversite de taille conservee"),
		GrandHeight.Sigma() > 0.8 * C.HeightSigmaCm && GrandHeight.Sigma() < 1.2 * C.HeightSigmaCm);
	TestTrue(TEXT("Diversite de personnalite conservee"),
		GrandAxis.Sigma() > 0.8 * C.PersonalitySigma && GrandAxis.Sigma() < 1.2 * C.PersonalitySigma);
	return !HasAnyErrors();
}

// ---------------- Un enfant ressemble a ses parents ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FInheritanceResemblanceTest, "VoxelSim.Population.InheritanceResemblance",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	bool FInheritanceResemblanceTest::RunTest(const FString& Parameters)
{
	const FPopulationGenParams P = MakeInheritanceParams();
	const FCultureProfile& C = P.Profile;
	TArray<FNpcRecord> Town;
	GenerateTown(P, 3000, Town);

	TMap<uint32, const FNpcRecord*> ById;
	for (const FNpcRecord& R : Town)
	{
		ById.Add(R.Identity.Id.Value, &R);
	}

	FSimRandom Picker(123);                                      // choix d'un "inconnu" reproductible
	FStats ToParents, ToStranger;
	for (const FNpcRecord& R : Town)
	{
		const FNpcRecord* const* Father = ById.Find(R.Identity.Father.Value);
		const FNpcRecord* const* Mother = ById.Find(R.Identity.Mother.Value);
		if (!Father || !Mother)
		{
			continue;                                            // fondateurs et conjoints : pas de parents
		}
		const double Child = HeightDeviation(R, C);
		const double Mid = (HeightDeviation(**Father, C) + HeightDeviation(**Mother, C)) / 2.0;
		const double Stranger = HeightDeviation(Town[(int32)Picker.RangeInt(0, Town.Num() - 1)], C);
		ToParents.Add(FMath::Abs(Child - Mid));
		ToStranger.Add(FMath::Abs(Child - Stranger));
	}

	AddInfo(FString::Printf(TEXT("Ecart moyen a ses parents : %.2f cm | a un inconnu : %.2f cm (n=%d)"),
		ToParents.Mean(), ToStranger.Mean(), ToParents.N));
	TestTrue(TEXT("Plus proche de ses parents que d'un inconnu"), ToParents.Mean() < 0.85 * ToStranger.Mean());
	return !HasAnyErrors();
}

#endif // WITH_DEV_AUTOMATION_TESTS