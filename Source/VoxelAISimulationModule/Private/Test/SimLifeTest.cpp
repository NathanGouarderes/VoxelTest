#include "Misc/AutomationTest.h"
#include "Sim/SimWorld.h"
#include "Sim/SimSocial.h"
#include "Sim/SimPlaces.h"
#include "Sim/SimCraft.h"
#include "Npc/NpcRecord.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	// Noms prefixes "LifeTest" : uniques dans le build unity.

	// Meme monde que SocialTestMakeWorld (copie : l'autre est prive a son fichier).
	// Si un test ne trouve pas de cas (aucun remarie...), augmente le nombre de foyers.
	FSimWorld LifeTestMakeWorld()
	{
		FPopulationGenParams Params;
		Params.WorldSeed = 0x50C1A1ull;
		Params.TownId = 1;
		FSimRules Rules;

		FSimWorld World;
		CreateSimWorld(World, Params, Rules, 40);
		return World;
	}

	int32 LifeTestCountLiving(const FSimWorld& World, FNpcId Owner)
	{
		int32 Count = 0;
		for (const FMemoryEntry& Memory : World.Memories)
		{
			if (Memory.Owner == Owner && !Memory.bForgotten)
			{
				++Count;
			}
		}
		return Count;
	}

	bool LifeTestHasLine(const TArray<FOpinionLine>& Lines, EOpinionReason Reason, bool bComputed)
	{
		for (const FOpinionLine& Line : Lines)
		{
			if (Line.Reason == Reason && Line.bComputed == bComputed)
			{
				return true;
			}
		}
		return false;
	}

	bool LifeTestAreMarried(const FSimWorld& World, FNpcId A, FNpcId B)
	{
		const FNpcRecord* RecordA = World.FindNpc(A);
		const FNpcRecord* RecordB = World.FindNpc(B);
		return RecordA && RecordB && RecordA->State.bAlive && RecordB->State.bAlive
			&& RecordA->State.Spouse == B && RecordB->State.Spouse == A;
	}
}

// =====================================================================
//  1. Capacite de la memoire, sans simulation.
// =====================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVoxelSimLifeMemoryCapacityTest, "VoxelSim.Social.MemoryCapacity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	bool FVoxelSimLifeMemoryCapacityTest::RunTest(const FString& Parameters)
{
	FSimWorld World = LifeTestMakeWorld();
	World.Social.MemoryCapacity = 3;
	World.Memories.Empty();                                     // part d'une memoire vide, quoi qu'ait fait la creation
	RebuildSocialIndex(World);

	// Cinq lignes de chronique fictives, a la suite de l'existant.
	const int32 Base = World.Chronicle.Num();
	for (int32 i = 0; i < 5; ++i)
	{
		FChronicleEntry Entry;
		Entry.Time = World.Now;
		Entry.Type = EChronicleType::Birth;
		World.Chronicle.Add(Entry);
	}
	const FNpcId Owner = World.Population[0].Identity.Id;

	// FadeDuration = 0 (inoubliables) : seul l'ordre d'importance compte.
	AddMemory(World, Owner, Base + 0, EMemoryRelation::Self, 500, 0);   // position 0
	AddMemory(World, Owner, Base + 1, EMemoryRelation::Self, 300, 0);   // position 1
	AddMemory(World, Owner, Base + 2, EMemoryRelation::Self, 700, 0);   // position 2
	TestEqual(TEXT("Trois souvenirs vivants"), LifeTestCountLiving(World, Owner), 3);

	AddMemory(World, Owner, Base + 3, EMemoryRelation::Self, 400, 0);   // position 3 : chasse le 300
	TestEqual(TEXT("Toujours trois apres un 4e"), LifeTestCountLiving(World, Owner), 3);
	TestTrue(TEXT("Le 300 est oublie"), World.Memories[1].bForgotten);

	AddMemory(World, Owner, Base + 4, EMemoryRelation::Self, 100, 0);   // trop faible : refuse
	TestEqual(TEXT("Un 100 n'est pas ajoute"), World.Memories.Num(), 4);

	AddMemory(World, Owner, Base + 4, EMemoryRelation::Self, 400, 0);   // egalite avec le plus faible : le nouveau gagne
	TestTrue(TEXT("Egalite : l'ancien 400 est oublie"), World.Memories[3].bForgotten);
	TestEqual(TEXT("Egalite : le nouveau est ajoute"), World.Memories.Num(), 5);

	AddExpectedError(TEXT("ChronicleIndex invalide"), EAutomationExpectedErrorFlags::Contains, 1);
	AddMemory(World, Owner, 999999, EMemoryRelation::Self, 900, 0);
	TestEqual(TEXT("Index de chronique invalide : refuse"), World.Memories.Num(), 5);

	// GetMemories : du plus important au moins important.
	TArray<FMemoryEntry> Memories;
	GetMemories(World, Owner, World.Now, Memories);
	if (TestEqual(TEXT("GetMemories : trois souvenirs"), Memories.Num(), 3))
	{
		TestEqual(TEXT("1er : 700"), (int32)Memories[0].BaseImportance, 700);
		TestEqual(TEXT("2e : 500"), (int32)Memories[1].BaseImportance, 500);
		TestEqual(TEXT("3e : 400"), (int32)Memories[2].BaseImportance, 400);
	}

	// Menage : les oublies disparaissent, les index suivent.
	CompactSocial(World);
	TestEqual(TEXT("Apres menage : trois souvenirs dans la table"), World.Memories.Num(), 3);
	GetMemories(World, Owner, World.Now, Memories);
	TestEqual(TEXT("Apres menage : GetMemories inchange"), Memories.Num(), 3);
	return true;
}

// =====================================================================
//  2. Un mariage simule : Spouse (calculee) + Married (stockee) + souvenir.
// =====================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVoxelSimLifeSpouseExplainedTest, "VoxelSim.Social.SpouseExplained",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	bool FVoxelSimLifeSpouseExplainedTest::RunTest(const FString& Parameters)
{
	FSimWorld World = LifeTestMakeWorld();
	AdvanceSimTo(World, World.Now + 10 * SimTime::Year);

	for (int32 Index = 0; Index < World.Chronicle.Num(); ++Index)
	{
		const FChronicleEntry& Entry = World.Chronicle[Index];
		if (Entry.Type != EChronicleType::Marriage || !LifeTestAreMarried(World, Entry.A, Entry.B))
		{
			continue;
		}
		const TArray<FOpinionLine> Lines = ExplainOpinion(World, Entry.A, Entry.B, World.Now);
		TestTrue(TEXT("Spouse calculee"), LifeTestHasLine(Lines, EOpinionReason::Spouse, true));
		TestTrue(TEXT("Married stockee"), LifeTestHasLine(Lines, EOpinionReason::Married, false));
		for (const FOpinionLine& Line : Lines)
		{
			if (Line.Reason == EOpinionReason::Married)
			{
				TestTrue(TEXT("Married entre 1 et 30"), Line.Value >= 1 && Line.Value <= 30);
			}
		}

		TArray<FMemoryEntry> Memories;
		GetMemories(World, Entry.A, World.Now, Memories);
		bool bRemembers = false;
		for (const FMemoryEntry& Memory : Memories)
		{
			bRemembers |= (Memory.ChronicleIndex == Index && Memory.Relation == EMemoryRelation::Self);
		}
		TestTrue(TEXT("L'epoux se souvient de son mariage"), bRemembers);

		AddInfo(FormatOpinion(World, Entry.A, Entry.B, World.Now));
		return true;
	}
	AddError(TEXT("Aucun couple marie pendant la simulation et encore uni"));
	return false;
}

// =====================================================================
//  3. Veuf remarie : FormerSpouse sur le defunt, Spouse sur le nouveau conjoint.
// =====================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVoxelSimLifeFormerSpouseTest, "VoxelSim.Social.FormerSpouse",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	bool FVoxelSimLifeFormerSpouseTest::RunTest(const FString& Parameters)
{
	FSimWorld World = LifeTestMakeWorld();
	AdvanceSimTo(World, World.Now + 100 * SimTime::Year);

	// Premier conjoint de chacun, dans l'ordre de la chronique. La TMap ne sert qu'a la recherche.
	TMap<uint32, FNpcId> FirstPartner;
	for (const FChronicleEntry& Entry : World.Chronicle)
	{
		if (Entry.Type != EChronicleType::Marriage)
		{
			continue;
		}
		const FNpcId Sides[2][2] = { { Entry.A, Entry.B }, { Entry.B, Entry.A } };
		for (const auto& Side : Sides)
		{
			const FNpcId Person = Side[0];
			const FNpcId NewPartner = Side[1];
			const FNpcId* First = FirstPartner.Find(Person.Value);
			if (First == nullptr)
			{
				FirstPartner.Add(Person.Value, NewPartner);
				continue;
			}
			const FNpcRecord* FirstRecord = World.FindNpc(*First);
			if (*First == NewPartner || FirstRecord == nullptr || FirstRecord->State.bAlive
				|| !LifeTestAreMarried(World, Person, NewPartner))
			{
				continue;
			}
			const TArray<FOpinionLine> OnFormer = ExplainOpinion(World, Person, *First, World.Now);
			const TArray<FOpinionLine> OnCurrent = ExplainOpinion(World, Person, NewPartner, World.Now);
			TestTrue(TEXT("Sur le defunt : FormerSpouse"), LifeTestHasLine(OnFormer, EOpinionReason::FormerSpouse, true));
			TestFalse(TEXT("Sur le defunt : pas Spouse"), LifeTestHasLine(OnFormer, EOpinionReason::Spouse, true));
			TestTrue(TEXT("Sur le nouveau : Spouse"), LifeTestHasLine(OnCurrent, EOpinionReason::Spouse, true));
			TestFalse(TEXT("Sur le nouveau : pas FormerSpouse"), LifeTestHasLine(OnCurrent, EOpinionReason::FormerSpouse, true));
			AddInfo(FormatOpinion(World, Person, *First, World.Now));
			AddInfo(FormatOpinion(World, Person, NewPartner, World.Now));
			return true;
		}
	}
	AddError(TEXT("Aucun veuf remarie en un siecle : augmente le nombre de foyers du monde de test"));
	return false;
}

// =====================================================================
//  4. Un siecle : la memoire reste bornee et pointe toujours dans la chronique.
// =====================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVoxelSimLifeMemoryBoundedTest, "VoxelSim.Social.MemoryBounded",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	bool FVoxelSimLifeMemoryBoundedTest::RunTest(const FString& Parameters)
{
	FSimWorld World = LifeTestMakeWorld();
	AdvanceSimTo(World, World.Now + 100 * SimTime::Year);

	TArray<FMemoryEntry> Memories;
	int32 MaxHeld = 0;
	for (const FNpcRecord& Record : World.Population)
	{
		if (!Record.State.bAlive)
		{
			continue;
		}
		GetMemories(World, Record.Identity.Id, World.Now, Memories);
		MaxHeld = FMath::Max(MaxHeld, Memories.Num());
		if (Memories.Num() > World.Social.MemoryCapacity)
		{
			AddError(FString::Printf(TEXT("%u : %d souvenirs pour une capacite de %d"),
				Record.Identity.Id.Value, Memories.Num(), World.Social.MemoryCapacity));
			return false;
		}
	}
	for (const FMemoryEntry& Memory : World.Memories)
	{
		if (!World.Chronicle.IsValidIndex(Memory.ChronicleIndex))
		{
			AddError(FString::Printf(TEXT("Souvenir de %u : index de chronique invalide %d"), Memory.Owner.Value, Memory.ChronicleIndex));
			return false;
		}
	}
	AddInfo(FString::Printf(TEXT("Un siecle : %d modificateurs (%d octets), %d souvenirs (%d octets), max %d souvenirs par personne"),
		World.Opinions.Num(), (int32)(World.Opinions.Num() * sizeof(FOpinionModifier)),
		World.Memories.Num(), (int32)(World.Memories.Num() * sizeof(FMemoryEntry)), MaxHeld));
	return true;
}

// =====================================================================
//  5. Lieux et metiers : valides a la creation et apres 30 ans.
// =====================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FVoxelSimLifePlacesTest, "VoxelSim.Places.Valid",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	bool FVoxelSimLifePlacesTest::RunTest(const FString& Parameters)
{
	FSimWorld World = LifeTestMakeWorld();
	FString Error;

	TestTrue(TEXT("Creation : lieux valides"), ValidatePlaces(World, Error));
	if (!Error.IsEmpty()) AddError(Error);
	TestTrue(TEXT("Creation : des maisons en plus des lieux de travail"), World.Locations.Num() > World.Jobs.Num());

	int32 Employed = 0;
	for (const FNpcRecord& Record : World.Population)
	{
		Employed += (Record.State.bAlive && Record.State.Job.IsValid()) ? 1 : 0;
	}
	TestTrue(TEXT("Creation : des PNJ ont un metier"), Employed > 0);
	AddInfo(DescribePlaces(World));

	// Chaque lieu de travail se retrouve depuis son metier.
	for (const FSimJobDef& Job : World.Jobs)
	{
		// Phase 10A : le colporteur, le soldat, le journalier et l'aventurier n'ont pas d'atelier, par choix.
		// Phase 11A : ce monde n'a pas de catalogue, donc pas de foi, donc pas de lieu sacre.
		if (Job.PlaceType.IsNone() || !IsJobOpen(World, (int32)(&Job - World.Jobs.GetData())))
		{
			TestFalse(*FString::Printf(TEXT("%s : pas de lieu a lui"), *Job.Name), FindWorkplace(World, Job.Id).IsValid());
			continue;
		}
		const FSimLocation* Workplace = FindLocation(World, FindWorkplace(World, Job.Id));
		TestTrue(*FString::Printf(TEXT("Lieu de travail de %s"), *Job.Name),
			Workplace != nullptr && Workplace->Kind == ELocationKind::Workplace);
	}

	AdvanceSimTo(World, World.Now + 30 * SimTime::Year);
	Error.Reset();
	TestTrue(TEXT("30 ans : lieux valides"), ValidatePlaces(World, Error));
	if (!Error.IsEmpty()) AddError(Error);
	AddInfo(DescribePlaces(World));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS