#include "Misc/AutomationTest.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/MemoryReader.h"
#include "Catalog/SimCatalog.h"
#include "Sim/SimWorld.h"
#include "Sim/SimBond.h"
#include "Sim/SimCouple.h"
#include "Sim/SimEmotion.h"
#include "Sim/SimDailyLife.h"

#if WITH_DEV_AUTOMATION_TESTS

// =====================================================================
//  Tests de la phase 8A (suite) : services, croisements, familles, couples.
// =====================================================================
namespace
{
	// Noms prefixes "CoupleTest" : uniques dans le build unity.
	void CoupleTestMakeWorld(FSimWorld& World, uint64 Seed, uint32 Households, bool bCouple = true)
	{
		FPopulationGenParams P;
		P.WorldSeed = Seed;
		P.TownId = 9;
		P.Culture.Value = 1;
		P.Now = 1000 * SimTime::Year + 40 * SimTime::Day;
		FSimWorldConfig Config;
		Config.Catalog = LoadDefaultSimCatalog();
		Config.DailyLife.bUseUtility = true;
		Config.Couple.bEnabled = bCouple;
		CreateSimWorld(World, P, FSimRules(), Households, Config);
		EnableDailyLife(World);
	}

	// Un couple marie qui vit ensemble.
	bool CoupleTestFindMarried(const FSimWorld& World, FNpcId& A, FNpcId& B)
	{
		for (const FNpcRecord& R : World.Population)
		{
			const FNpcRecord* S = IsSimulatedNpc(R) && R.State.Spouse.IsValid() ? World.FindNpc(R.State.Spouse) : nullptr;
			if (S && IsSimulatedNpc(*S) && S->State.Spouse == R.Identity.Id && S->State.Home == R.State.Home) { A = R.Identity.Id; B = S->Identity.Id; return true; }
		}
		return false;
	}

	// Un parent vivant et son enfant adulte.
	bool CoupleTestFindParent(const FSimWorld& World, FNpcId& Parent, FNpcId& Child)
	{
		for (const FNpcRecord& R : World.Population)
		{
			const FNpcRecord* P = IsSimulatedNpc(R) ? World.FindNpc(R.Identity.Mother) : nullptr;
			if (P && IsSimulatedNpc(*P)) { Parent = P->Identity.Id; Child = R.Identity.Id; return true; }
		}
		return false;
	}
}

// ---------------- L'accord des familles : la table du document ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimCoupleVetoTest, "VoxelSim.Couple.FamilyVeto",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimCoupleVetoTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("riche, pretendant sans rien, inconnu"), FamilyAccord(0, 0, 2000, 0, 1000), -400);
	TestEqual(TEXT("meme cas, tres aime"), FamilyAccord(80, 0, 2000, 0, 1000), 0);
	TestEqual(TEXT("moyenne, sans rien, opinions 20 et 10"), FamilyAccord(20, 10, 1000, 0, 1000), 30);
	TestEqual(TEXT("pauvre, pretendant deteste"), FamilyAccord(-41, 0, 0, 0, 1000), -5);
	TestEqual(TEXT("mediane nulle : pas de division par zero"), FamilyAccord(0, 0, 0, 0, 0), 200);
	TestEqual(TEXT("fortunes immenses : pas de debordement"), FamilyAccord(0, 0, 1000000000000LL, 0, 1), -400);
	return true;
}

// ---------------- L'attirance : environ 5 %, jamais plus de 10 %, et rien d'autre que la graine ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimCoupleAttractionTest, "VoxelSim.Couple.AttractionShare",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimCoupleAttractionTest::RunTest(const FString& Parameters)
{
	FCoupleRules Rules;
	int32 Sum = 0, Allowed = 0;
	bool bRange = true;
	for (uint64 Seed = 1; Seed <= 200; ++Seed)
	{
		const int32 Rate = SameSexRatePerMille(Rules, Seed);
		bRange &= Rate >= 30 && Rate <= 70;
		Sum += Rate;
		Allowed += SameSexMarriageAllowed(Rules, Seed) ? 1 : 0;
		// La loi locale n'entre pas dans le calcul : la changer ne change pas le taux.
		FCoupleRules Other = Rules;
		Other.SameSexMarriagePerMille = 1000 - Rules.SameSexMarriagePerMille;
		bRange &= SameSexRatePerMille(Other, Seed) == Rate;
	}
	TestTrue(TEXT("entre 3 % et 7 % dans chaque region"), bRange);
	TestTrue(*FString::Printf(TEXT("moyenne pres de 5 %% (%d pour mille)"), Sum / 200), Sum / 200 >= 45 && Sum / 200 <= 55);
	TestTrue(*FString::Printf(TEXT("des regions des deux sortes (%d sur 200)"), Allowed), Allowed > 60 && Allowed < 140);
	// 100 000 graines sur 50 regions : la part reelle, region par region.
	int32 Total = 0, WorstRegion = 0;
	FNpcRecord R;
	for (uint64 Region = 1; Region <= 50; ++Region)
	{
		int32 Drawn = 0;
		for (int32 i = 0; i < 2000; ++i)
		{
			R.Identity.Seed = SimSeed::Combine(SimSeed::Combine(77, Region), (uint64)i);
			Drawn += IsDrawnToSameSex(Rules, Region, R) ? 1 : 0;
		}
		Total += Drawn;
		WorstRegion = FMath::Max(WorstRegion, Drawn);
	}
	TestTrue(*FString::Printf(TEXT("environ 5 %% (%d sur 100 000)"), Total), Total > 4300 && Total < 5700);
	TestTrue(*FString::Printf(TEXT("aucune region au-dessus de 10 %% (pire : %d sur 2 000)"), WorstRegion), WorstRegion <= 200);
	return true;
}

// ---------------- Services : la somme, l'oubli, et un service banal ne chasse jamais un deuil ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimCoupleServiceTest, "VoxelSim.Couple.Services",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimCoupleServiceTest::RunTest(const FString& Parameters)
{
	FSimWorld World;
	CoupleTestMakeWorld(World, 41, 40);
	FNpcId Parent, Child;
	if (!TestTrue(TEXT("un parent et son enfant"), CoupleTestFindParent(World, Parent, Child))) { return false; }
	TArray<FNpcId> Helpers;
	for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.Identity.Id != Parent && R.Identity.Id != Child) { Helpers.Add(R.Identity.Id); } }
	if (!TestTrue(TEXT("assez de monde"), Helpers.Num() > 80)) { return false; }

	const FNpcId Friend = Helpers[0];
	const int32 Before = GetOpinion(World, Child, Friend, World.Now);
	AddService(World, Child, Friend, EServiceKind::Harvest, 40);
	TestEqual(TEXT("poids 40 : +12"), HelpedValue(World, Child, Friend, World.Now), 12);
	AddService(World, Child, Friend, EServiceKind::Harvest, 40);
	TestEqual(TEXT("la meme moisson : une seule ligne"), World.Services.Num(), 1);
	TestEqual(TEXT("poids 80 : +24"), HelpedValue(World, Child, Friend, World.Now), 24);
	TestEqual(TEXT("l'opinion suit"), GetOpinion(World, Child, Friend, World.Now), FMath::Min(100, Before + 24));
	TestEqual(TEXT("a sens unique"), HelpedValue(World, Friend, Child, World.Now), 0);
	AddService(World, Child, Friend, EServiceKind::Food, 90);
	TestEqual(TEXT("30 au plus"), HelpedValue(World, Child, Friend, World.Now), 30);
	TestEqual(TEXT("cinq ans plus tard : oublie"), HelpedValue(World, Child, Friend, World.Now + 6 * SimTime::Year), 0);

	// Le deuil d'un parent, puis vingt ans de petits services : le deuil reste.
	KillNpc(World, Parent);
	int32 Mourning = INDEX_NONE;
	for (int32 i = 0; i < World.Memories.Num(); ++i) { if (World.Memories[i].Owner == Child && World.Memories[i].Relation == EMemoryRelation::Parent) { Mourning = i; } }
	if (!TestTrue(TEXT("il s'en souvient"), Mourning != INDEX_NONE)) { return false; }
	const FSimTime T0 = World.Now;
	int32 Max = 0;
	for (int32 k = 0; k < 400; ++k)
	{
		World.Now = T0 + (FSimTime)k * 18 * SimTime::Day;             // vingt ans
		AddService(World, Child, Helpers[1 + k % (Helpers.Num() - 1)], EServiceKind::Harvest, 10 + k % 11);
		int32 W = INDEX_NONE, I = 0, Kept = CountServices(World, Child, W, I);
		for (const FMemoryEntry& M : World.Memories) { Kept += M.Owner == Child && !M.bForgotten ? 1 : 0; }
		Max = FMath::Max(Max, Kept);
	}
	TestTrue(*FString::Printf(TEXT("30 places en tout (%d)"), Max), Max <= 30);
	TestFalse(TEXT("un service banal n'a pas chasse le deuil"), World.Memories[Mourning].bForgotten);
	World.Now = T0;
	return true;
}

// ---------------- Annulation : plus aucun lien, ni veuvage, ni naissance ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimCoupleAnnulmentTest, "VoxelSim.Couple.Annulment",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimCoupleAnnulmentTest::RunTest(const FString& Parameters)
{
	FSimWorld World;
	CoupleTestMakeWorld(World, 42, 30);
	FNpcId A, B;
	if (!TestTrue(TEXT("un couple"), CoupleTestFindMarried(World, A, B))) { return false; }
	TestTrue(TEXT("maries : ils peuvent avoir un enfant"), CoupleMayHaveChild(World, *World.FindNpc(A), *World.FindNpc(B)));
	const int32 Lines = World.Chronicle.Num();
	TestTrue(TEXT("annule"), AnnulMarriage(World, A, B));
	TestFalse(TEXT("pas deux fois"), AnnulMarriage(World, A, B));
	TestTrue(TEXT("plus de conjoint, des deux cotes"), !World.FindNpc(A)->State.Spouse.IsValid() && !World.FindNpc(B)->State.Spouse.IsValid());
	TestTrue(TEXT("dans la chronique"), World.Chronicle.Num() == Lines + 1 && World.Chronicle.Last().Type == EChronicleType::Annulment);
	bool bFormer = false;
	for (const FOpinionLine& L : ExplainOpinion(World, A, B, World.Now)) { bFormer |= L.Reason == EOpinionReason::FormerSpouse || L.Reason == EOpinionReason::Spouse; }
	TestFalse(TEXT("ni conjoint ni veuf"), bFormer);
	TestFalse(TEXT("encore maries avec personne : aucun n'est tenu"), FindCourtship(World, A) || FindCourtship(World, B));
	const FNpcRecord& RA = *World.FindNpc(A);
	const FNpcRecord& RB = *World.FindNpc(B);
	if (AreAttracted(World, RA, RB) && RA.GetAgeYears(World.Now) <= 50 && RB.GetAgeYears(World.Now) <= 50)
	{
		TestTrue(TEXT("libres : ils peuvent de nouveau etre courtises"), CanCourt(World, RA, RB));
	}
	TestFalse(TEXT("plus de naissance"), CoupleMayHaveChild(World, *World.FindNpc(A), *World.FindNpc(B)));
	FString Error;
	AdvanceSimTo(World, World.Now + 60 * SimTime::Day);
	TestTrue(*FString::Printf(TEXT("invariants : %s"), *Error), CheckSimInvariants(World, Error));
	return true;
}

// ---------------- L'amitie demande deux causes : le temps partage seul s'arrete a +30 ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimCoupleTwoCausesTest, "VoxelSim.Couple.FriendshipNeedsTwoCauses",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimCoupleTwoCausesTest::RunTest(const FString& Parameters)
{
	FSimWorld World;
	CoupleTestMakeWorld(World, 45, 20);
	FNpcId A, B;
	if (!TestTrue(TEXT("un couple"), CoupleTestFindMarried(World, A, B))) { return false; }
	for (int32 i = 0; i < 500; ++i) { BondShareTime(World, A, B, 3); }
	int32 Shared = 0;
	for (const FOpinionLine& L : ExplainOpinion(World, A, B, World.Now)) { Shared += L.Reason == EOpinionReason::SharedTime ? L.Value : 0; }
	TestEqual(TEXT("500 rencontres : +30, pas plus"), Shared, World.Bond.SharedTimeCap);
	TestTrue(TEXT("sous le seuil de l'amitie a lui seul"), World.Bond.SharedTimeCap < World.Bond.FriendOpinion);
	return true;
}

// ---------------- Cinq ans de village : que des adultes, des noces, des dots, des croisements, et aucune fuite ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimCoupleVillageTest, "VoxelSim.Couple.Village",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimCoupleVillageTest::RunTest(const FString& Parameters)
{
	FSimWorld World;
	CoupleTestMakeWorld(World, 43, 60);
	const FSimTime Start = World.Now;
	int32 Minors = 0, Kin = 0, MaxTrips = 0;
	FString Error;
	bool bOk = true;
	for (int32 Month = 0; Month < 60; ++Month)
	{
		AdvanceSimTo(World, World.Now + 30 * SimTime::Day);
		bOk &= CheckSimInvariants(World, Error);
		MaxTrips = FMath::Max(MaxTrips, World.TripsLastNight);
		for (const FSimCourtship& C : World.Courtships)
		{
			const FNpcRecord& A = *World.FindNpc(C.A);
			const FNpcRecord& B = *World.FindNpc(C.B);
			Minors += A.GetAgeYears(World.Now) < 18 || B.GetAgeYears(World.Now) < 18 ? 1 : 0;
			Kin += AreNearKin(World, A, B) ? 1 : 0;
		}
	}
	for (const FChronicleEntry& E : World.Chronicle)
	{
		if (E.Type != EChronicleType::Marriage || E.Time <= Start) { continue; }
		Minors += World.FindNpc(E.A)->GetAgeYears(E.Time) < 18 || World.FindNpc(E.B)->GetAgeYears(E.Time) < 18 ? 1 : 0;
	}
	AddInfo(DescribeBonds(World));
	AddInfo(DescribeCouples(World));
	TestTrue(*FString::Printf(TEXT("invariants : %s"), *Error), bOk);
	TestEqual(TEXT("jamais un mineur"), Minors, 0);
	TestEqual(TEXT("jamais un proche parent"), Kin, 0);
	TestTrue(TEXT("des noces"), World.CoupleStats.Married > 0);
	TestTrue(TEXT("des croisements"), World.CrossingsMet > 100);
	TestTrue(TEXT("des repas"), World.FamilyMeals > 1000);
	TestTrue(TEXT("des services"), World.CoupleStats.Services > 0);
	int32 Alive = 0;
	for (const FNpcRecord& R : World.Population) { Alive += IsSimulatedNpc(R) ? 1 : 0; }
	TestTrue(*FString::Printf(TEXT("trajets rendus chaque nuit (au plus %d pour %d habitants)"), MaxTrips, Alive), MaxTrips <= Alive);
	return true;
}

// ---------------- Sauvegarde au milieu : meme suite ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimCoupleSaveTest, "VoxelSim.Couple.SaveLoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimCoupleSaveTest::RunTest(const FString& Parameters)
{
	FSimWorld World;
	CoupleTestMakeWorld(World, 44, 40);
	AdvanceSimTo(World, World.Now + 400 * SimTime::Day + 8 * SimTime::Hour + 7 * 60);   // le matin : des gens en chemin
	AddInfo(FString::Printf(TEXT("%d trajets, %d frequentations, %d services au moment de sauver"), CountTrips(World), World.Courtships.Num(), World.Services.Num()));
	TestTrue(TEXT("des frequentations a sauver"), World.Courtships.Num() > 0);
	TArray<uint8> Bytes;
	{
		FMemoryWriter Writer(Bytes, true);
		if (!TestTrue(TEXT("ecrit"), SerializeSimWorld(Writer, World))) { return false; }
	}
	FSimWorld Loaded;
	Loaded.Params = World.Params;
	Loaded.Catalog = World.Catalog;
	Loaded.DailyLife = World.DailyLife;
	{
		FMemoryReader Reader(Bytes, true);
		if (!TestTrue(TEXT("relu"), SerializeSimWorld(Reader, Loaded))) { return false; }
		TestEqual(TEXT("lu jusqu'au bout"), Reader.Tell(), Reader.TotalSize());
	}
	TestEqual(TEXT("meme empreinte"), ComputeSimWorldFingerprint(Loaded), ComputeSimWorldFingerprint(World));
	for (int32 k = 0; k < 12; ++k)
	{
		AdvanceSimTo(World, World.Now + 15 * SimTime::Day);
		AdvanceSimTo(Loaded, Loaded.Now + 15 * SimTime::Day);
		if (!TestEqual(*FString::Printf(TEXT("%d jours plus tard : meme empreinte"), 15 * (k + 1)), ComputeSimWorldFingerprint(Loaded), ComputeSimWorldFingerprint(World))) { return false; }
	}
	return true;
}

#endif
