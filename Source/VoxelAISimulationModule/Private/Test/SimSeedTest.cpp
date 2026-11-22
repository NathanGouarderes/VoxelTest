#include "Misc/AutomationTest.h"
#include "Random/SimSeed.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	// Compare deux uint64 et affiche les deux en hexadecimal en cas d'ecart.
	void ExpectU64(FAutomationTestBase& Test, const TCHAR* What, uint64 Actual, uint64 Expected)
	{
		if (Actual != Expected)
		{
			Test.AddError(FString::Printf(TEXT("%s : obtenu 0x%016llX, attendu 0x%016llX"), What, Actual, Expected));
		}
	}
}

// ---------------------------------------------------------------------
// 1) Valeurs de reference : la garantie que les villes ne changent jamais.
// ---------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimSeedKnownValuesTest, "VoxelSim.Seed.KnownValues",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	bool FSimSeedKnownValuesTest::RunTest(const FString& Parameters)
{
	ExpectU64(*this, TEXT("Mix(1)"), SimSeed::Mix(1), 0x5692161D100B05E5ull);
	ExpectU64(*this, TEXT("Combine(42, 7)"), SimSeed::Combine(42, 7), 0xD56FD4491D82A4DDull);

	const uint64 Town = SimSeed::Town(123456789, 1);
	const uint64 House = SimSeed::Household(Town, 0);
	const uint64 Member = SimSeed::Member(House, 0);
	ExpectU64(*this, TEXT("Town(123456789, 1)"), Town, 0x9E8E52441A66DBCBull);
	ExpectU64(*this, TEXT("Household(Town, 0)"), House, 0xFABD7480D1CC7760ull);
	ExpectU64(*this, TEXT("Member(House, 0)"), Member, 0xBDB9700216E34AC0ull);
	ExpectU64(*this, TEXT("Purpose(Member, Sex)"), SimSeed::Purpose(Member, ESeedPurpose::Sex), 0xBF5D36FB24A2CA2Dull);

	FSimRandom Rng(1234567);
	ExpectU64(*this, TEXT("Next64 #1"), Rng.Next64(), 0x599ED017FB08FC85ull);
	ExpectU64(*this, TEXT("Next64 #2"), Rng.Next64(), 0x2C73F08458540FA5ull);
	ExpectU64(*this, TEXT("Next64 #3"), Rng.Next64(), 0x883EBCE5A3F27C77ull);

	FSimRandom Dice(1234567);
	const int64 Expected[] = { 7, 3, 3, 1, 1 };
	for (const int64 Value : Expected)
	{
		TestEqual(TEXT("RangeInt(0, 9)"), Dice.RangeInt(0, 9), Value);
	}
	return !HasAnyErrors();
}

// ---------------------------------------------------------------------
// 2) Separation des domaines : meme parent, meme indice, graines differentes.
// ---------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimSeedDomainTest, "VoxelSim.Seed.DomainSeparation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	bool FSimSeedDomainTest::RunTest(const FString& Parameters)
{
	const uint64 Parent = SimSeed::Town(1, 1);
	const uint64 AsHousehold = SimSeed::Household(Parent, 5);
	const uint64 AsMember = SimSeed::Member(Parent, 5);
	const uint64 Raw = SimSeed::Combine(Parent, 5);
	TestNotEqual(TEXT("Foyer 5 != membre 5"), AsHousehold, AsMember);
	TestNotEqual(TEXT("Foyer 5 != Combine brut"), AsHousehold, Raw);
	TestNotEqual(TEXT("Combine non commutatif"), SimSeed::Combine(1, 2), SimSeed::Combine(2, 1));
	return !HasAnyErrors();
}

// ---------------------------------------------------------------------
// 3) Independance des usages : l'ordre des tirages ne change rien.
//    C'est ce qui permet d'ajouter un champ sans transformer les habitants existants.
// ---------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimSeedPurposeTest, "VoxelSim.Seed.PurposeIndependence",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	bool FSimSeedPurposeTest::RunTest(const FString& Parameters)
{
	const uint64 Npc = SimSeed::Member(SimSeed::Household(SimSeed::Town(99, 3), 12), 2);

	// Ordre A : taille puis personnalite.
	FSimRandom HeightA(SimSeed::Purpose(Npc, ESeedPurpose::Height));
	const int64 TallA = HeightA.RangeInt(150, 205);
	FSimRandom PersonalityA(SimSeed::Purpose(Npc, ESeedPurpose::Personality));
	const int64 CourageA = PersonalityA.RangeInt(-100, 100);

	// Ordre B : personnalite, un usage "nouveau" intercale, puis taille.
	FSimRandom PersonalityB(SimSeed::Purpose(Npc, ESeedPurpose::Personality));
	const int64 CourageB = PersonalityB.RangeInt(-100, 100);
	FSimRandom Extra(SimSeed::Purpose(Npc, ESeedPurpose::Appearance));
	Extra.Next64(); Extra.Next64();                              // simule un champ ajoute plus tard
	FSimRandom HeightB(SimSeed::Purpose(Npc, ESeedPurpose::Height));
	const int64 TallB = HeightB.RangeInt(150, 205);

	TestEqual(TEXT("Taille independante de l'ordre"), TallB, TallA);
	TestEqual(TEXT("Personnalite independante de l'ordre"), CourageB, CourageA);
	return !HasAnyErrors();
}

// ---------------------------------------------------------------------
// 4) RangeInt : bornes incluses, uniformite, intervalles negatifs.
// ---------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimRandomRangeTest, "VoxelSim.Seed.RangeInt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	bool FSimRandomRangeTest::RunTest(const FString& Parameters)
{
	FSimRandom Rng(2026);

	TestEqual(TEXT("Min == Max"), Rng.RangeInt(42, 42), (int64)42);

	int32 Buckets[10] = {};
	constexpr int32 Draws = 100000;
	for (int32 i = 0; i < Draws; ++i)
	{
		const int64 V = Rng.RangeInt(0, 9);
		if (V < 0 || V > 9)
		{
			AddError(FString::Printf(TEXT("RangeInt(0, 9) hors bornes : %lld"), V));
			return false;
		}
		++Buckets[V];
	}
	for (int32 b = 0; b < 10; ++b)                               // attendu 10 000 par case ; ecart de +/-10 % tolere
	{
		TestTrue(FString::Printf(TEXT("Case %d uniforme (%d tirages)"), b, Buckets[b]),
			Buckets[b] > 9000 && Buckets[b] < 11000);
	}

	bool bSawMin = false, bSawMax = false;
	for (int32 i = 0; i < 10000; ++i)
	{
		const int64 V = Rng.RangeInt(-5, 5);
		TestTrue(TEXT("RangeInt(-5, 5) dans les bornes"), V >= -5 && V <= 5);
		bSawMin |= (V == -5);
		bSawMax |= (V == 5);
	}
	TestTrue(TEXT("Borne basse atteinte"), bSawMin);
	TestTrue(TEXT("Borne haute atteinte"), bSawMax);
	return !HasAnyErrors();
}

// ---------------------------------------------------------------------
// 5) Collisions : 1 million de graines d'habitants, aucun doublon attendu.
// ---------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimSeedCollisionTest, "VoxelSim.Seed.NoCollision",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	bool FSimSeedCollisionTest::RunTest(const FString& Parameters)
{
	const uint64 Town = SimSeed::Town(777, 1);
	TSet<uint64> Seen;
	Seen.Reserve(1000000);
	int32 Duplicates = 0;
	for (uint32 h = 0; h < 1000; ++h)
	{
		const uint64 House = SimSeed::Household(Town, h);
		for (uint32 m = 0; m < 1000; ++m)
		{
			bool bAlreadyThere = false;
			Seen.Add(SimSeed::Member(House, m), &bAlreadyThere);
			Duplicates += bAlreadyThere ? 1 : 0;
		}
	}
	TestEqual(TEXT("Aucune graine en double sur 1 million"), Duplicates, 0);
	return !HasAnyErrors();
}

#endif // WITH_DEV_AUTOMATION_TESTS	