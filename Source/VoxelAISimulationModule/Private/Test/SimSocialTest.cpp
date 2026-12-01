#include "Misc/AutomationTest.h"
#include "Sim/SimWorld.h"
#include "Sim/SimSocial.h"
#include "Npc/NpcRecord.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	// Noms prefixes "SocialTest" : uniques dans le build unity.

	// =================================================================
	//  A ADAPTER : copie ici EXACTEMENT la creation de monde de SimWorldTest.cpp
	//  (memes parametres que WorldTestParams, meme graine).
	//  CreateSimWorld ne prend pas encore de FSocialRules : World.Social garde
	//  ses valeurs par defaut, ce que les tests ci-dessous supposent.
	// =================================================================
	FSimWorld SocialTestMakeWorld()
	{
		FPopulationGenParams Params;              // reprends les memes reglages que WorldTestParams
		Params.WorldSeed = 0x50C1A1ull;           // graine fixe : le test est reproductible
		Params.TownId = 1;                     // une ville valide commence a 1 (l'Id 0 est invalide)
		FSimRules Rules;

		FSimWorld World;
		CreateSimWorld(World, Params, Rules, 40); // 40 foyers : assez de familles pour trouver
		// un parent, des freres et soeurs et un couple
		return World;                             // renvoi par valeur : deplace (TArray/TMap), pas copie
	}

	int32 SocialTestCountLines(const TArray<FOpinionLine>& Lines, EOpinionReason Reason)
	{
		int32 Count = 0;
		for (const FOpinionLine& Line : Lines)
		{
			if (Line.Reason == Reason)
			{
				++Count;
			}
		}
		return Count;
	}

	// La premiere ligne qui a cette raison ET cette origine, ou nullptr.
	const FOpinionLine* SocialTestFindLine(const TArray<FOpinionLine>& Lines, EOpinionReason Reason, bool bComputed)
	{
		for (const FOpinionLine& Line : Lines)
		{
			if (Line.Reason == Reason && Line.bComputed == bComputed)
			{
				return &Line;
			}
		}
		return nullptr;
	}

	bool SocialTestHasLine(const TArray<FOpinionLine>& Lines, EOpinionReason Reason, bool bComputed)
	{
		return SocialTestFindLine(Lines, Reason, bComputed) != nullptr;
	}

	// Vrai si A et B n'ont AUCUN lien calcule autre que la compatibilite.
	bool SocialTestAreStrangers(const FSimWorld& World, FNpcId A, FNpcId B)
	{
		const TArray<FOpinionLine> Lines = ExplainOpinion(World, A, B, World.Now);
		for (const FOpinionLine& Line : Lines)
		{
			if (Line.Reason != EOpinionReason::Compatibility)
			{
				return false;
			}
		}
		return true;
	}

	// Deux personnes sans lien, choisies dans l'ORDRE du tableau (deterministe).
	bool SocialTestFindStrangers(const FSimWorld& World, FNpcId& OutA, FNpcId& OutB)
	{
		if (World.Population.Num() < 2)
		{
			return false;
		}
		OutA = World.Population[0].Identity.Id;
		for (int32 Index = 1; Index < World.Population.Num(); ++Index)
		{
			const FNpcId Candidate = World.Population[Index].Identity.Id;
			if (SocialTestAreStrangers(World, OutA, Candidate) && SocialTestAreStrangers(World, Candidate, OutA))
			{
				OutB = Candidate;
				return true;
			}
		}
		return false;
	}
}

// =====================================================================
//  1. Decroissance : sans monde.
// =====================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVoxelSimSocialDecayTest, "VoxelSim.Social.Decay",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	bool FVoxelSimSocialDecayTest::RunTest(const FString& Parameters)
{
	const FSimTime Year = SimTime::Year;

	// --- Modificateur temporaire : 30 points sur 30 ans ---
	FOpinionModifier Temporary;
	Temporary.BaseValue = 30;
	Temporary.Start = 0;
	Temporary.Duration = 30 * Year;

	TestEqual(TEXT("Temporaire : valeur de depart"), Temporary.ValueAt(0), 30);
	TestEqual(TEXT("Temporaire : moitie a mi-duree"), Temporary.ValueAt(15 * Year), 15);
	TestEqual(TEXT("Temporaire : zero a la fin"), Temporary.ValueAt(30 * Year), 0);
	TestFalse(TEXT("Temporaire : pas expire a 29 ans"), Temporary.IsExpired(29 * Year));
	TestTrue(TEXT("Temporaire : expire a 30 ans"), Temporary.IsExpired(30 * Year));

	// --- Modificateur permanent : le bug corrige ne doit jamais revenir ---
	FOpinionModifier Permanent;
	Permanent.BaseValue = 30;
	Permanent.Start = 0;
	Permanent.Duration = 0;

	TestEqual(TEXT("Permanent : garde sa valeur a 100 ans"), Permanent.ValueAt(100 * Year), 30);
	TestFalse(TEXT("Permanent : jamais expire"), Permanent.IsExpired(100 * Year));

	// --- Valeur negative : la division entiere tronque vers zero ---
	FOpinionModifier Negative = Temporary;
	Negative.BaseValue = -30;
	TestEqual(TEXT("Negatif : moitie a mi-duree"), Negative.ValueAt(15 * Year), -15);

	// --- Souvenirs : meme decroissance, plus l'oubli ---
	FMemoryEntry Memory;
	Memory.BaseImportance = 600;
	Memory.Start = 0;
	Memory.FadeDuration = 30 * Year;

	TestEqual(TEXT("Souvenir : importance de depart"), Memory.ImportanceAt(0), 600);
	TestEqual(TEXT("Souvenir : moitie a mi-duree"), Memory.ImportanceAt(15 * Year), 300);
	TestEqual(TEXT("Souvenir : zero a la fin"), Memory.ImportanceAt(30 * Year), 0);

	FMemoryEntry Unforgettable = Memory;
	Unforgettable.FadeDuration = 0;
	TestEqual(TEXT("Souvenir inoubliable : intact a 100 ans"), Unforgettable.ImportanceAt(100 * Year), 600);

	FMemoryEntry Forgotten = Unforgettable;
	Forgotten.bForgotten = true;
	TestEqual(TEXT("Souvenir oublie : importance nulle"), Forgotten.ImportanceAt(0), 0);

	return true;
}

// =====================================================================
//  2. Famille et conjoint : calcules, jamais stockes.
// =====================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVoxelSimSocialKinComputedTest, "VoxelSim.Social.KinComputed",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	bool FVoxelSimSocialKinComputedTest::RunTest(const FString& Parameters)
{
	const FSimWorld World = SocialTestMakeWorld();
	const FSimTime  Now = World.Now;

	// --- Parent / enfant : le premier enfant dont le pere existe ---
	const FNpcRecord* Child = nullptr;
	const FNpcRecord* Father = nullptr;
	for (const FNpcRecord& Record : World.Population)
	{
		if (Record.Identity.Father.IsValid())
		{
			const FNpcRecord* FoundFather = World.FindNpc(Record.Identity.Father);
			if (FoundFather != nullptr)
			{
				Child = &Record;
				Father = FoundFather;
				break;
			}
		}
	}
	if (!TestTrue(TEXT("Un enfant avec un pere connu existe"), Child != nullptr))
	{
		return false;
	}
	const FNpcId ChildId = Child->Identity.Id;
	const FNpcId FatherId = Father->Identity.Id;

	const TArray<FOpinionLine> ChildOnFather = ExplainOpinion(World, ChildId, FatherId, Now);
	const TArray<FOpinionLine> FatherOnChild = ExplainOpinion(World, FatherId, ChildId, Now);
	TestTrue(TEXT("Enfant sur pere : Parent calculee"), SocialTestHasLine(ChildOnFather, EOpinionReason::Parent, true));
	TestTrue(TEXT("Pere sur enfant : Child calculee"), SocialTestHasLine(FatherOnChild, EOpinionReason::Child, true));
	TestTrue(TEXT("Au plus une ligne Compatibility"),
		SocialTestCountLines(ChildOnFather, EOpinionReason::Compatibility) <= 1);
	TestFalse(TEXT("Pere sur enfant : pas de ligne Parent"), SocialTestHasLine(FatherOnChild, EOpinionReason::Parent, true));
	TestTrue(TEXT("Famille jamais stockee (enfant -> pere)"),
		World.OpinionsByPair.Find(MakeOpinionPairKey(ChildId, FatherId)) == nullptr);
	TestTrue(TEXT("Famille jamais stockee (pere -> enfant)"),
		World.OpinionsByPair.Find(MakeOpinionPairKey(FatherId, ChildId)) == nullptr);

	AddInfo(FormatOpinion(World, ChildId, FatherId, Now));
	AddInfo(FormatOpinion(World, FatherId, ChildId, Now));

	// --- Freres et soeurs : deux dossiers qui partagent un pere valide ---
	// La TMap ne sert qu'a la RECHERCHE ; on parcourt le TArray dans l'ordre.
	TMap<uint32, FNpcId> FirstChildByFather;
	FNpcId SiblingA, SiblingB;
	for (const FNpcRecord& Record : World.Population)
	{
		if (!Record.Identity.Father.IsValid())
		{
			continue;
		}
		if (const FNpcId* Elder = FirstChildByFather.Find(Record.Identity.Father.Value))
		{
			SiblingA = *Elder;
			SiblingB = Record.Identity.Id;
			break;
		}
		FirstChildByFather.Add(Record.Identity.Father.Value, Record.Identity.Id);
	}
	if (TestTrue(TEXT("Deux freres ou soeurs existent"), SiblingA.IsValid() && SiblingB.IsValid()))
	{
		TestTrue(TEXT("Sibling dans un sens"),
			SocialTestHasLine(ExplainOpinion(World, SiblingA, SiblingB, Now), EOpinionReason::Sibling, true));
		TestTrue(TEXT("Sibling dans l'autre sens"),
			SocialTestHasLine(ExplainOpinion(World, SiblingB, SiblingA, Now), EOpinionReason::Sibling, true));
		AddInfo(FormatOpinion(World, SiblingA, SiblingB, Now));
	}

	// --- Conjoints : un couple reciproque et vivant ---
	FNpcId Husband, Wife;
	for (const FNpcRecord& Record : World.Population)
	{
		if (!Record.State.bAlive || !Record.State.Spouse.IsValid())
		{
			continue;
		}
		const FNpcRecord* Partner = World.FindNpc(Record.State.Spouse);
		if (Partner != nullptr && Partner->State.bAlive && Partner->State.Spouse == Record.Identity.Id)
		{
			Husband = Record.Identity.Id;
			Wife = Partner->Identity.Id;
			break;
		}
	}
	if (TestTrue(TEXT("Un couple vivant et reciproque existe"), Husband.IsValid()))
	{
		const TArray<FOpinionLine> OneWay = ExplainOpinion(World, Husband, Wife, Now);
		const TArray<FOpinionLine> OtherWay = ExplainOpinion(World, Wife, Husband, Now);
		TestTrue(TEXT("Spouse dans un sens"), SocialTestHasLine(OneWay, EOpinionReason::Spouse, true));
		TestTrue(TEXT("Spouse dans l'autre sens"), SocialTestHasLine(OtherWay, EOpinionReason::Spouse, true));
		TestFalse(TEXT("Pas de FormerSpouse en plus"), SocialTestHasLine(OneWay, EOpinionReason::FormerSpouse, true));
		AddInfo(FormatOpinion(World, Husband, Wife, Now));
	}

	return true;
}

// =====================================================================
//  3. Modificateur stocke : ajoute a la main, decroissance, orientation.
// =====================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVoxelSimSocialStoredOpinionTest, "VoxelSim.Social.StoredOpinion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	bool FVoxelSimSocialStoredOpinionTest::RunTest(const FString& Parameters)
{
	FSimWorld World = SocialTestMakeWorld();
	const FSimTime T0 = World.Now;
	const FSimTime Year = SimTime::Year;

	FNpcId A, B;
	if (!TestTrue(TEXT("Deux inconnus existent"), SocialTestFindStrangers(World, A, B)))
	{
		return false;
	}

	// Le total AVANT tout modificateur : uniquement la compatibilite.
	const int32 OpinionBefore = GetOpinion(World, A, B, T0);

	AddOpinion(World, A, B, EOpinionReason::Married, 30, 30 * Year);
	TestEqual(TEXT("Un modificateur ajoute"), World.Opinions.Num(), 1);

	// --- A T0 : pleine valeur, origine stockee, date correcte ---
	{
		const TArray<FOpinionLine> Lines = ExplainOpinion(World, A, B, T0);
		const FOpinionLine* Married = SocialTestFindLine(Lines, EOpinionReason::Married, false);
		if (TestTrue(TEXT("T0 : ligne Married stockee"), Married != nullptr))
		{
			TestEqual(TEXT("T0 : valeur 30"), Married->Value, 30);
			TestTrue(TEXT("T0 : Since = T0"), Married->Since == T0);
		}
		TestFalse(TEXT("T0 : pas de Married calculee"), SocialTestHasLine(Lines, EOpinionReason::Married, true));
		AddInfo(FormatOpinion(World, A, B, T0));
	}

	// --- A T0 + 15 ans : moitie ---
	{
		const FOpinionLine* Married = SocialTestFindLine(ExplainOpinion(World, A, B, T0 + 15 * Year), EOpinionReason::Married, false);
		if (TestTrue(TEXT("15 ans : ligne Married presente"), Married != nullptr))
		{
			TestEqual(TEXT("15 ans : valeur 15"), Married->Value, 15);
		}
	}

	// --- A T0 + 30 ans : disparue ---
	TestFalse(TEXT("30 ans : ligne Married disparue"),
		SocialTestHasLine(ExplainOpinion(World, A, B, T0 + 30 * Year), EOpinionReason::Married, false));

	// --- Source unique : seule la ligne stockee depend du temps ---
	TestEqual(TEXT("GetOpinion(T0) = avant + 30"), GetOpinion(World, A, B, T0), OpinionBefore + 30);
	TestEqual(TEXT("GetOpinion(T0+30 ans) = avant"), GetOpinion(World, A, B, T0 + 30 * Year), OpinionBefore);

	// --- Orientation : B sur A n'a rien recu ---
	TestFalse(TEXT("B sur A : aucune ligne Married"),
		SocialTestHasLine(ExplainOpinion(World, B, A, T0), EOpinionReason::Married, false));

	// --- Refus : pas d'opinion stockee sur soi-meme ---
	AddExpectedError(TEXT("Holder == Target"), EAutomationExpectedErrorFlags::Contains, 1);
	AddOpinion(World, A, A, EOpinionReason::Married, 30, 30 * Year);
	TestEqual(TEXT("Soi-meme refuse : toujours un seul modificateur"), World.Opinions.Num(), 1);

	return true;
}

// =====================================================================
//  4. Borne du total : [-100, +100], et l'explication le signale.
// =====================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVoxelSimSocialClampTest, "VoxelSim.Social.Clamp",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	bool FVoxelSimSocialClampTest::RunTest(const FString& Parameters)
{
	FSimWorld World = SocialTestMakeWorld();
	const FSimTime Now = World.Now;

	FNpcId A, B;
	if (!TestTrue(TEXT("Deux inconnus existent"), SocialTestFindStrangers(World, A, B)))
	{
		return false;
	}

	// --- Borne haute : deux +100 permanents sur A -> B ---
	AddOpinion(World, A, B, EOpinionReason::Married, 100, 0);
	AddOpinion(World, A, B, EOpinionReason::Married, 100, 0);
	TestEqual(TEXT("Borne haute : total = 100"), GetOpinion(World, A, B, Now), 100);
	const FString HighText = FormatOpinion(World, A, B, Now);
	TestTrue(TEXT("Borne haute : l'explication le signale"), HighText.Contains(TEXT("somme brute")));
	AddInfo(HighText);

	// --- Borne basse : deux -100 permanents sur B -> A ---
	AddOpinion(World, B, A, EOpinionReason::Married, -100, 0);
	AddOpinion(World, B, A, EOpinionReason::Married, -100, 0);
	TestEqual(TEXT("Borne basse : total = -100"), GetOpinion(World, B, A, Now), -100);
	const FString LowText = FormatOpinion(World, B, A, Now);
	TestTrue(TEXT("Borne basse : l'explication le signale"), LowText.Contains(TEXT("somme brute")));
	AddInfo(LowText);

	// --- BaseValue borne a la creation : +500 devient +100 ---
	AddOpinion(World, A, B, EOpinionReason::Married, 500, 0);
	TestEqual(TEXT("BaseValue borne a +100"), (int32)World.Opinions.Last().BaseValue, 100);

	return true;
}


#endif // WITH_DEV_AUTOMATION_TESTS