#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/MemoryReader.h"
#include "Catalog/SimCatalog.h"
#include "Sim/SimWorld.h"
#include "Sim/SimFamily.h"
#include "Sim/SimHealth.h"
#include "Sim/SimBond.h"
#include "Sim/SimTalk.h"

#if WITH_DEV_AUTOMATION_TESTS

// =====================================================================
//  Tests de la phase 8B : famille, maladies, heritage.
// =====================================================================
namespace
{
	// Noms prefixes "FamTest" : uniques dans le build unity.
	void FamTestMakeWorld(FSimWorld& World, uint64 Seed, uint32 Households, TFunctionRef<void(FSimWorldConfig&)> Tune)
	{
		FPopulationGenParams P;
		P.WorldSeed = Seed;
		P.TownId = 11;
		P.Culture.Value = 1;
		P.Now = 1000 * SimTime::Year + 40 * SimTime::Day;
		FSimWorldConfig Config;
		Config.Catalog = LoadDefaultSimCatalog();
		Config.DailyLife.bUseUtility = true;
		Config.Health.bPlagueArrives = false;
		Tune(Config);
		CreateSimWorld(World, P, FSimRules(), Households, Config);
		EnableDailyLife(World);
	}

	int32 FamTestLiving(const FSimWorld& World)
	{
		int32 N = 0;
		for (const FNpcRecord& R : World.Population) { N += IsSimulatedNpc(R) ? 1 : 0; }
		return N;
	}

	bool FamTestSound(FAutomationTestBase& Test, const FSimWorld& World, const TCHAR* When)
	{
		FString Error;
		const bool bOk = CheckSimInvariants(World, Error);
		if (!bOk) { Test.AddError(FString::Printf(TEXT("%s : %s"), When, *Error)); }
		return bOk;
	}
}

// ---------------- Les tables : rendement des enfants, partage exact ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimFamilyTablesTest, "VoxelSim.Family.Tables",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimFamilyTablesTest::RunTest(const FString& Parameters)
{
	const int32 Ages[] = { 6, 7, 9, 12, 14, 16, 40 };
	const int32 Want[] = { 0, 200, 320, 500, 750, 1000, 1000 };
	for (int32 i = 0; i < UE_ARRAY_COUNT(Ages); ++i) { TestEqual(*FString::Printf(TEXT("rendement a %d ans"), Ages[i]), ChildWorkPerMille(Ages[i]), Want[i]); }

	TArray<int64> Out;
	ShareOut(100, { 1200, 1200, 1200 }, {}, Out);
	TestTrue(TEXT("100 en trois : 34, 33, 33, l'arrondi au premier"), Out[0] == 34 && Out[1] == 33 && Out[2] == 33);
	ShareOut(100, { 1200, 1200 }, { 40, 0 }, Out);
	TestTrue(TEXT("une dot de 40 : 30 et 70"), Out[0] == 30 && Out[1] == 70);
	ShareOut(100, { 1200, 1200 }, { 500, 0 }, Out);
	TestTrue(TEXT("une dot plus grande que sa part : rien, jamais moins"), Out[0] == 0 && Out[1] == 100);
	// Mille partages au hasard : la somme est toujours exacte, aucune part negative.
	FSimRandom Rng(8);
	for (int32 k = 0; k < 1000; ++k)
	{
		TArray<int32> W;
		TArray<int64> A;
		const int32 N = (int32)Rng.RangeInt(1, 9);
		for (int32 i = 0; i < N; ++i) { W.Add((int32)Rng.RangeInt(0, 1200)); A.Add(Rng.RangeInt(0, 3000)); }
		const int64 Pool = Rng.RangeInt(0, 100000);
		ShareOut(Pool, W, A, Out);
		int64 Sum = 0, Low = 0;
		for (const int64 V : Out) { Sum += V; Low = FMath::Min(Low, V); }
		if (Sum != Pool || Low < 0) { AddError(FString::Printf(TEXT("partage %d : somme %lld pour %lld, minimum %lld"), k, Sum, Pool, Low)); return false; }
	}
	return true;
}

// ---------------- Une naissance repoussee deux fois, annulee a la troisieme ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimFamilyBirthTest, "VoxelSim.Family.Births",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimFamilyBirthTest::RunTest(const FString& Parameters)
{
	FSimWorld World;
	FamTestMakeWorld(World, 4, 30, [](FSimWorldConfig&) {});
	FNpcId Mother, Father, Other;
	for (const FNpcRecord& R : World.Population)
	{
		const FNpcRecord* S = IsSimulatedNpc(R) && R.Identity.Sex == ENpcSex::Female && R.State.Spouse.IsValid() ? World.FindNpc(R.State.Spouse) : nullptr;
		if (S && IsSimulatedNpc(*S) && !Mother.IsValid()) { Mother = R.Identity.Id; Father = S->Identity.Id; }
		else if (S && IsSimulatedNpc(*S) && !Other.IsValid()) { Other = S->Identity.Id; }
	}
	if (!TestTrue(TEXT("deux couples"), Mother.IsValid() && Other.IsValid())) { return false; }
	TestTrue(TEXT("tout va bien : la naissance a lieu"), FamilyBirthNow(World, Mother, Father));
	World.FindNpc(Mother)->State.HungryDays = 10;
	const int32 Events = World.EventHeap.Num();
	TestFalse(TEXT("elle a faim : repoussee"), FamilyBirthNow(World, Mother, Father));
	TestEqual(TEXT("reprogrammee"), World.EventHeap.Num(), Events + 1);
	TestFalse(TEXT("deuxieme report"), FamilyBirthNow(World, Mother, Father));
	TestFalse(TEXT("troisieme : annulee"), FamilyBirthNow(World, Mother, Father));
	TestEqual(TEXT("une annulation ne reprogramme rien"), World.EventHeap.Num(), Events + 2);
	TestEqual(TEXT("le compteur est rendu"), World.BirthDelays.Num(), 0);

	// Filiation : l'identite ne change jamais.
	FNpcId Child;
	for (const FNpcRecord& R : World.Population) { if (R.Identity.Father == Father && IsSimulatedNpc(R)) { Child = R.Identity.Id; } }
	if (Child.IsValid())
	{
		TArray<FNpcId> Heirs;
		TArray<int32> W;
		FamilyRecognise(World, Child, Father, false);
		HeirsOf(World, Father, Heirs, W);
		TestFalse(TEXT("non reconnu : aucune part"), Heirs.Contains(Child));
		TestTrue(TEXT("le pere biologique reste ecrit"), World.FindNpc(Child)->Identity.Father == Father);
		FamilyRecognise(World, Child, Father, true);
		HeirsOf(World, Father, Heirs, W);
		TestTrue(TEXT("reconnu plus tard : il herite"), Heirs.Contains(Child));
	}
	return true;
}

// ---------------- Le metier : 20 a 30 % de changements, 2 % de passions ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimFamilyTradeTest, "VoxelSim.Family.TradeChange",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimFamilyTradeTest::RunTest(const FString& Parameters)
{
	int32 Decided = 0, Changed = 0;
	for (uint64 Seed = 1; Seed <= 4; ++Seed)
	{
		FSimWorld World;
		FamTestMakeWorld(World, Seed, 60, [](FSimWorldConfig&) {});
		if (Seed == 1)
		{
			FNpcRecord R = World.Population[0];
			int32 Passions = 0;
			for (uint64 k = 0; k < 100000; ++k) { R.Identity.Seed = SimSeed::Combine(777, k); Passions += PassionJob(World, R) != INDEX_NONE ? 1 : 0; }
			AddInfo(FString::Printf(TEXT("Passions : %d sur 100 000"), Passions));
			TestTrue(TEXT("2 pour cent de passionnes"), Passions > 1800 && Passions < 2200);
		}
		AdvanceSimTo(World, World.Now + 6 * SimTime::Year);
		if (!FamTestSound(*this, World, TEXT("apres 6 ans"))) { return false; }
		Decided += World.FamilyStats.Decided;
		Changed += World.FamilyStats.Changed;
	}
	AddInfo(FString::Printf(TEXT("Metier : %d choix, %d changements (%d pour cent)"), Decided, Changed, Decided > 0 ? Changed * 100 / Decided : 0));
	TestTrue(TEXT("assez de choix pour compter"), Decided >= 60);
	TestTrue(TEXT("20 a 30 pour cent changent de voie"), Changed * 100 >= Decided * 20 && Changed * 100 <= Decided * 30);
	return true;
}

// ---------------- L'heritage : les trois coutumes, les memes morts ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimFamilyInheritTest, "VoxelSim.Family.Inheritance",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimFamilyInheritTest::RunTest(const FString& Parameters)
{
	int32 Contested = 0;
	for (int32 Custom = 0; Custom < 3; ++Custom)
	{
		FSimWorld World;
		FamTestMakeWorld(World, 21, 80, [Custom](FSimWorldConfig& C) { C.Family.Custom = Custom; });
		AdvanceSimTo(World, World.Now + 30 * SimTime::Day);
		// Les memes morts dans les trois villages : tous les plus de 50 ans, dans l'ordre du tableau.
		TArray<FNpcId> Old;
		for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.GetAgeYears(World.Now) > 50) { Old.Add(R.Identity.Id); } }
		const int64 Money = MoneyWithoutMint(World);
		for (const FNpcId& Id : Old)
		{
			KillNpc(World, Id);
			if (!FamTestSound(*this, World, TEXT("apres une mort"))) { return false; }
		}
		TestEqual(TEXT("l'argent total n'a pas bouge"), MoneyWithoutMint(World), Money);
		TestTrue(TEXT("des heritages ont eu lieu"), World.FamilyStats.Inheritances > 5);
		AddInfo(FString::Printf(TEXT("Coutume %d, %d morts :\n%s"), Custom, Old.Num(), *DescribeFamily(World)));
		Contested += World.FamilyStats.Contested;
		AdvanceSimTo(World, World.Now + 60 * SimTime::Day);
		if (!FamTestSound(*this, World, TEXT("deux mois plus tard"))) { return false; }
	}
	AddInfo(FString::Printf(TEXT("%d heritages contestes en tout"), Contested));
	return true;
}

// ---------------- Soixante ans, trois coutumes ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimFamilyGenerationsTest, "VoxelSim.Family.ThreeGenerations",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimFamilyGenerationsTest::RunTest(const FString& Parameters)
{
	// Une rancune qui traverse trois generations est rare, et depend de qui herite de quoi : environ un village sur trois en
	// soixante ans (mesure sur les graines 60 a 65). Trois graines fixees d'avance, trois coutumes : neuf villages.
	int32 Grudges = 0;
	for (int32 Run = 0; Run < 9; ++Run)
	{
		const uint64 Seed = 60 + Run / 3;
		const int32 Custom = Run % 3;
		FSimWorld World;
		FamTestMakeWorld(World, Seed, 25, [Custom](FSimWorldConfig& C) { C.Family.Custom = Custom; C.Talk.bRecordTalks = true; C.Talk.RecordMax = 20000000; });
		const FSimTime Start = World.Now;
		for (int32 Year = 0; Year < 60; ++Year)
		{
			AdvanceSimTo(World, World.Now + SimTime::Year);
			if (!FamTestSound(*this, World, *FString::Printf(TEXT("graine %d, coutume %d, an %d"), (int32)Seed, Custom, Year + 1))) { return false; }
		}
		int32 Weddings = 0;
		for (const FChronicleEntry& E : World.Chronicle)
		{
			if (E.Type != EChronicleType::Marriage || E.Time <= Start) { continue; }
			++Weddings;
			const FNpcRecord& A = *World.FindNpc(E.A);
			const FNpcRecord& B = *World.FindNpc(E.B);
			if (A.GetAgeYears(E.Time) < 18 || B.GetAgeYears(E.Time) < 18) { AddError(TEXT("mariage avant 18 ans")); return false; }
			const bool bKin = A.Identity.Father == E.B || A.Identity.Mother == E.B || B.Identity.Father == E.A || B.Identity.Mother == E.A
				|| (A.Identity.Mother.IsValid() && A.Identity.Mother == B.Identity.Mother) || (A.Identity.Father.IsValid() && A.Identity.Father == B.Identity.Father);
			if (bKin) { AddError(TEXT("mariage entre proches")); return false; }
		}
		AddInfo(FString::Printf(TEXT("Coutume %d : %d vivants apres 60 ans, %d noces\n%s\n%s"), Custom, FamTestLiving(World), Weddings, *DescribeFamily(World), *DescribeHealth(World)));
		TestTrue(TEXT("le village vit encore"), FamTestLiving(World) > 40);
		TestTrue(TEXT("des noces, des heritages"), Weddings > 10 && World.FamilyStats.Inheritances > 5);
		// Phase 8C : une rancune de famille, du grand-parent au parent, puis du parent a l'enfant. Rien n'est plante a la main.
		auto IsParent = [&World](FNpcId Parent, FNpcId Child) { const FNpcRecord* R = World.FindNpc(Child); return R && (R->Identity.Father == Parent || R->Identity.Mother == Parent); };
		TArray<const FSimTalkRecord*> FromParent;
		int32 Here = 0;
		for (const FSimTalkRecord& L : World.TalkLog)
		{
			if (!FactDef(L.Type).bFamilyOnly || L.Outcome != ETalkOutcome::Learned || !IsParent(L.From, L.To) || L.HeardObject == L.To.Value) { continue; }
			for (const FSimTalkRecord* Before : FromParent)
			{
				if (Before->To != L.From || Before->Type != L.Type || Before->HeardSubject != L.SaidSubject || Before->HeardObject != L.SaidObject) { continue; }
				// Le parent a pu en avoir confirmation ailleurs entre-temps : on compare ce qu'il DIT a ce que l'enfant retient.
				if (L.HeardCertainty >= L.SaidCertainty) { AddError(TEXT("la rancune grandit en passant")); return false; }
				if (++Here == 1)
				{
					AddInfo(FString::Printf(TEXT("Rancune de trois generations : %u (grand-parent) dit a %u (%d pour mille), qui dit a %u (%d pour mille), %d ans plus tard : « %u %s %u »"),
						Before->From.Value, Before->To.Value, (int32)Before->HeardCertainty, L.To.Value, (int32)L.HeardCertainty, (L.Minute - Before->Minute) / (365 * 24 * 60), L.HeardSubject.Value, FactDef(L.Type).Name, L.HeardObject));
				}
				break;
			}
			FromParent.Add(&L);
		}
		AddInfo(FString::Printf(TEXT("Coutume %d : %d rancunes dites par un parent, %d arrivees jusqu'au petit-enfant\n%s"), Custom, FromParent.Num(), Here, *DescribeTalk(World)));
		Grudges += Here;
	}
	TestTrue(TEXT("une rancune se retrouve chez un petit-enfant"), Grudges > 0);
	return true;
}

// ---------------- Maladies : la table, une cinquieme ligne sans code, une fin perimee ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimHealthTableTest, "VoxelSim.Health.Table",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimHealthTableTest::RunTest(const FString& Parameters)
{
	const FHealthRules H;
	const FDiseaseDef& Flux = H.Diseases[1];
	TestEqual(TEXT("dysenterie, adulte, sans soin"), IllnessLethality(H, Flux, 30, false, 0, 20), 80);
	TestEqual(TEXT("a faim : x 1,5"), IllnessLethality(H, Flux, 30, true, 0, 20), 120);
	TestEqual(TEXT("tout petit : x 1,5"), IllnessLethality(H, Flux, 3, false, 0, 20), 120);
	TestEqual(TEXT("bien soigne : x 0,6"), IllnessLethality(H, Flux, 30, false, 20, 20), 48);
	TestEqual(TEXT("a moitie soigne : x 0,8"), IllnessLethality(H, Flux, 30, false, 10, 20), 64);
	TestEqual(TEXT("variole : la table distingue deja les ages"), IllnessLethality(H, H.Diseases[2], 3, false, 0, 36), 100);
	TestEqual(TEXT("borne a 900"), IllnessLethality(H, H.Diseases[3], 3, true, 0, 16), 900);

	FSimWorld World;
	FamTestMakeWorld(World, 5, 30, [](FSimWorldConfig& C)
	{
		for (FDiseaseDef& D : C.Health.Diseases) { D.ArrivalEveryDays = 0; }   // rien n'arrive tout seul
		FDiseaseDef Fifth;                                            // une ligne de donnees, aucun code
		Fifth.Name = TEXT("suette");
		Fifth.DurationDays = 3;
		Fifth.HomePerMille = 1000;
		Fifth.ImmunityDays = -1;
		C.Health.Diseases.Add(Fifth);
	});
	FNpcId First;
	for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.GetAgeYears(World.Now) > 20 && !First.IsValid()) { First = R.Identity.Id; } }
	TestTrue(TEXT("il attrape la grippe"), CatchDisease(World, First, 0));
	TestNull(TEXT("l'incubation ne se voit pas"), FindVisibleIllness(World, First));
	const int32 FluEnd = FindIllness(World, First)->EndMinute;
	TestTrue(TEXT("la peste, plus grave, prend sa place"), CatchDisease(World, First, 3));
	TestFalse(TEXT("la grippe ne la remplace pas"), CatchDisease(World, First, 0));
	World.FindNpc(First);
	const FSimTime Keep = World.Now;
	World.Now = (FSimTime)FluEnd * 60;
	ExecuteIllnessEnd(World, First);
	World.Now = Keep;
	TestTrue(TEXT("la fin de la grippe est perimee : il a toujours la peste"), FindIllness(World, First) && FindIllness(World, First)->Disease == 3);
	HealthOnDeath(World, First);
	TestTrue(TEXT("la cinquieme maladie marche sans une ligne de code"), CatchDisease(World, First, 4));
	AdvanceSimTo(World, World.Now + 12 * SimTime::Day);
	TestTrue(TEXT("elle s'est transmise a la maison et immunise"), World.HealthStats.Infections.Num() > 3 && IsImmune(World, First, 4));
	return FamTestSound(*this, World, TEXT("apres la suette"));
}

// ---------------- Qui soigne ? Aucun ordre n'est ecrit nulle part ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimHealthCareTest, "VoxelSim.Health.CareOrderEmerges",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimHealthCareTest::RunTest(const FString& Parameters)
{
	int64 Kin = 0, Friend = 0, All = 0;
	int64 KinPairs = 0, FriendPairs = 0, OtherPairs = 0;
	for (uint64 Seed = 1; Seed <= 3; ++Seed)
	{
		FSimWorld World;
		FamTestMakeWorld(World, Seed, 40, [](FSimWorldConfig& C) { for (FDiseaseDef& D : C.Health.Diseases) { D.ArrivalEveryDays = 0; D.MeetPerMille = 0; D.HomePerMille = 0; } });
		AdvanceSimTo(World, World.Now + 60 * SimTime::Day);        // le temps de se connaitre
		int32 K = 0;
		for (int32 i = 0; i < World.Population.Num() && K < 12; i += 5)
		{
			if (IsSimulatedNpc(World.Population[i]) && CatchDisease(World, World.Population[i].Identity.Id, 1)) { ++K; }
		}
		AdvanceSimTo(World, World.Now + 14 * SimTime::Day);
		Kin += World.HealthStats.CareByKin;
		All += World.HealthStats.CareGiven;
		Friend += World.HealthStats.CareByFriend;
		// Combien de parents, d'amis et d'autres habitants chaque malade avait-il ? On compare des soins PAR PERSONNE.
		for (const FSimInfection& I : World.HealthStats.Infections)
		{
			const FNpcRecord& S = *World.FindNpc(I.Npc);
			for (const FNpcRecord& R : World.Population)
			{
				if (!IsSimulatedNpc(R) || R.Identity.Id == I.Npc) { continue; }
				const bool bKin = R.Identity.Father == I.Npc || R.Identity.Mother == I.Npc || S.Identity.Father == R.Identity.Id || S.Identity.Mother == R.Identity.Id || R.State.Spouse == I.Npc
					|| (R.Identity.Mother.IsValid() && R.Identity.Mother == S.Identity.Mother) || (R.Identity.Father.IsValid() && R.Identity.Father == S.Identity.Father);
				++(bKin ? KinPairs : AreFriends(World, R.Identity.Id, I.Npc) ? FriendPairs : OtherPairs);
			}
		}
		if (!FamTestSound(*this, World, TEXT("apres les soins"))) { return false; }
	}
	const int64 PerKin = Kin * 10000 / FMath::Max<int64>(1, KinPairs);
	const int64 PerFriend = Friend * 10000 / FMath::Max<int64>(1, FriendPairs);
	const int64 PerOther = (All - Kin - Friend) * 10000 / FMath::Max<int64>(1, OtherPairs);
	AddInfo(FString::Printf(TEXT("%lld soins : %lld par la famille, %lld par des amis ; pour 10 000 personnes de chaque sorte : famille %lld, amis %lld, autres %lld"), All, Kin, Friend, PerKin, PerFriend, PerOther));
	TestTrue(TEXT("on soigne"), All > 20);
	TestTrue(TEXT("la famille, puis les amis, puis les autres : aucune regle ne l'ecrit"), PerKin > PerFriend && PerFriend > PerOther);
	return true;
}

// ---------------- Cent arrivees de peste ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimHealthEpidemicTest, "VoxelSim.Health.Epidemic",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimHealthEpidemicTest::RunTest(const FString& Parameters)
{
	struct FCase { uint64 Seed; int32 Cases; int32 DeathsPerMille; };
	TArray<FCase> All;
	double MetPerDay = 0.0;                                        // rencontres par personne et par jour, avant la peste
	auto Run = [this, &MetPerDay](uint64 Seed, FCase& Out, int32 ExtraYears) -> int32
	{
		FSimWorld World;
		FamTestMakeWorld(World, Seed, 100, [](FSimWorldConfig& C)
		{
			for (FDiseaseDef& D : C.Health.Diseases) { D.ArrivalEveryDays = 0; }
			FParse::Value(FCommandLine::Get(), TEXT("plaguemeet="), C.Health.Diseases[3].MeetPerMille);   // pour regler : -plaguemeet=20
		});
		AdvanceSimTo(World, World.Now + 100 * SimTime::Day);
		const int64 Met = World.EncountersMet;
		AdvanceSimTo(World, World.Now + 30 * SimTime::Day);        // en ete, avec des liens deja faits
		const int32 Before = FamTestLiving(World);
		MetPerDay += 2.0 * (double)(World.EncountersMet - Met) / 30.0 / FMath::Max(1, Before);
		for (int32 k = 0; k < World.Population.Num(); ++k)
		{
			const FNpcRecord& R = World.Population[(int32)((Seed * 37 + (uint64)k) % (uint64)World.Population.Num())];
			if (IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= 14 && CatchDisease(World, R.Identity.Id, 3)) { break; }
		}
		int32 Days = 0;
		while (World.Illnesses.Num() > 0 && Days < 1000) { AdvanceSimTo(World, World.Now + 5 * SimTime::Day); Days += 5; }
		if (World.Illnesses.Num() > 0) { AddError(FString::Printf(TEXT("graine %llu : la peste ne s'eteint pas"), Seed)); return -1; }
		// Chacun la tient de quelqu'un qui l'avait, et qui l'a eue avant lui.
		TMap<uint32, int32> Since;
		for (int32 k = 0; k < World.HealthStats.Infections.Num(); ++k)
		{
			const FSimInfection& I = World.HealthStats.Infections[k];
			const int32* From = I.From.IsValid() ? Since.Find(I.From.Value) : nullptr;
			if (k > 0 && (!From || *From + 4 * 24 * 60 > I.Minute)) { AddError(FString::Printf(TEXT("graine %llu : %u malade sans contact"), Seed, I.Npc.Value)); return -1; }
			Since.Add(I.Npc.Value, I.Minute);
		}
		int32 Dead = 0;
		for (const FChronicleEntry& E : World.Chronicle) { Dead += E.Type == EChronicleType::Illness ? 1 : 0; }
		Out = { Seed, World.HealthStats.Infections.Num(), Dead * 1000 / FMath::Max(1, Before) };
		if (ExtraYears > 0) { AdvanceSimTo(World, World.Now + ExtraYears * SimTime::Year); }
		return FamTestSound(*this, World, TEXT("apres la peste")) ? FamTestLiving(World) : -1;
	};
	for (uint64 Seed = 1; Seed <= 100; ++Seed)
	{
		FCase C;
		if (Run(Seed, C, 0) < 0) { return false; }
		All.Add(C);
	}
	AddInfo(FString::Printf(TEXT("%.2f rencontres par personne et par jour"), MetPerDay / All.Num()));
	TArray<int32> Serious;
	for (const FCase& C : All) { if (C.Cases > 20) { Serious.Add(C.DeathsPerMille); } }
	Serious.Sort();
	const int32 N = Serious.Num();
	AddInfo(FString::Printf(TEXT("Peste : %d arrivees graves sur 100 ; morts mediane %d, neuf sur dix sous %d, pire %d pour mille"),
		N, N ? Serious[N / 2] : 0, N ? Serious[FMath::Min(N - 1, N * 9 / 10)] : 0, N ? Serious.Last() : 0));
	TestTrue(TEXT("certaines arrivees sont graves"), N >= 10);
	if (N > 0)
	{
		TestTrue(TEXT("mediane sous 15 pour cent"), Serious[N / 2] < 150);
		TestTrue(TEXT("neuf sur dix sous 25 pour cent"), Serious[FMath::Min(N - 1, N * 9 / 10)] < 250);
	}
	// Dix ans plus tard : les SIX villages les plus touches. S'ils vivent, au moins 95 des 100 vivent.
	All.StableSort([](const FCase& A, const FCase& B) { return A.DeathsPerMille > B.DeathsPerMille; });
	int32 Lost = 0;
	for (int32 k = 0; k < 6; ++k)
	{
		FCase C;
		const int32 Left = Run(All[k].Seed, C, 10);
		if (Left < 0) { return false; }
		AddInfo(FString::Printf(TEXT("Graine %llu : %d pour mille de morts, %d vivants dix ans plus tard"), C.Seed, C.DeathsPerMille, Left));
		Lost += Left < 50 ? 1 : 0;
	}
	TestTrue(TEXT("au plus cinq villages perdus"), Lost <= 5);
	return true;
}

// ---------------- Sauvegarder au milieu d'une epidemie et d'un heritage ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimFamilySaveTest, "VoxelSim.Family.SaveLoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimFamilySaveTest::RunTest(const FString& Parameters)
{
	FSimWorld A;
	FamTestMakeWorld(A, 33, 40, [](FSimWorldConfig&) {});
	AdvanceSimTo(A, A.Now + 400 * SimTime::Day);
	int32 K = 0;
	for (int32 i = 0; i < A.Population.Num() && K < 6; i += 9) { if (IsSimulatedNpc(A.Population[i]) && CatchDisease(A, A.Population[i].Identity.Id, 1 + K % 3)) { ++K; } }
	int32 Killed = 0;
	for (int32 i = 0; i < A.Population.Num() && Killed < 4; ++i) { if (IsSimulatedNpc(A.Population[i]) && A.Population[i].GetAgeYears(A.Now) > 45) { KillNpc(A, A.Population[i].Identity.Id); ++Killed; } }
	AdvanceSimTo(A, A.Now + 5 * SimTime::Day);
	TestTrue(TEXT("des malades, des apprentis, des gardiens"), A.Illnesses.Num() > 0 && A.Apprentices.Num() > 0 && A.Carers.Num() > 0);

	TArray<uint8> Bytes;
	{ FMemoryWriter Writer(Bytes, true); if (!TestTrue(TEXT("sauvegarde"), SerializeSimWorld(Writer, A))) { return false; } }
	FSimWorld B;
	B.Params = A.Params; B.Rules = A.Rules; B.Catalog = A.Catalog; B.DailyLife = A.DailyLife; B.Health = A.Health; B.Family = A.Family;
	{ FMemoryReader Reader(Bytes, true); if (!TestTrue(TEXT("chargement"), SerializeSimWorld(Reader, B))) { return false; } }
	TestTrue(TEXT("meme empreinte au chargement"), ComputeSimWorldFingerprint(A) == ComputeSimWorldFingerprint(B));
	AdvanceSimTo(A, A.Now + 60 * SimTime::Day);
	AdvanceSimTo(B, B.Now + 60 * SimTime::Day);
	TestTrue(TEXT("meme empreinte soixante jours plus tard"), ComputeSimWorldFingerprint(A) == ComputeSimWorldFingerprint(B));
	return FamTestSound(*this, B, TEXT("apres chargement"));
}

#endif
