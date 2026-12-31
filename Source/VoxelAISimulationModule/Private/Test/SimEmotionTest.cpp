#include "Misc/AutomationTest.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/MemoryReader.h"
#include "Catalog/SimCatalog.h"
#include "Sim/SimWorld.h"
#include "Sim/SimMind.h"
#include "Sim/SimEmotion.h"
#include "Sim/SimNpcSheet.h"
#include "Sim/SimDailyLife.h"
#include "Sim/SimUtility.h"
#include "Sim/SimEconomy.h"
#include "Sim/SimAdventure.h"
#include "Sim/SimJourney.h"
#include "Sim/SimTown.h"
#include "Sim/SimPlayerTrade.h"
#include "Sim/SimDisaster.h"

#if WITH_DEV_AUTOMATION_TESTS

// =====================================================================
//  Tests de la phase 7 (emotions, valeurs, caractere) : une emotion nait d'un evenement, change des scores, s'oublie ;
//  la contagion ne boucle pas ; une phobie reste locale ; deux caracteres opposes craquent differemment ; rien ne spirale ;
//  tout se sauvegarde ; coupee, la phase 7 ne laisse aucune trace.
// =====================================================================
namespace
{
	// Noms prefixes "EmoTest" : uniques dans le build unity.
	void EmoTestMakeWorld(FSimWorld& World, uint64 Seed, uint32 Households, bool bEmotion = true, int32 DayOfYear = 120,
		TFunction<void(FEmotionRules&)> Tune = nullptr)
	{
		FPopulationGenParams P;
		P.WorldSeed = Seed;
		P.TownId = 7;
		P.Culture.Value = 1;
		P.Now = 1000 * SimTime::Year + DayOfYear * SimTime::Day;
		FSimWorldConfig Config;
		Config.Catalog = LoadDefaultSimCatalog();
		Config.DailyLife.bUseUtility = true;
		Config.Emotion.bEnabled = bEmotion;
		Config.Bond.bEnabled = false;                                  // la phase 7 seule : les rencontres de la phase 8 changeraient les choix mesures ici
		Config.Health.bEnabled = Config.Family.bEnabled = false;       // ni maladies, ni famille
		if (Tune) { Tune(Config.Emotion); }
		CreateSimWorld(World, P, FSimRules(), Households, Config);
		EnableDailyLife(World);
	}

	// Le premier adulte simule (16 a 50 ans) qui verifie Pred, par ordre du tableau.
	template <typename TPred>
	FNpcId EmoTestFindAdult(const FSimWorld& World, TPred Pred)
	{
		for (const FNpcRecord& R : World.Population)
		{
			const int32 Age = R.GetAgeYears(World.Now);
			if (IsSimulatedNpc(R) && Age >= 16 && Age <= 50 && Pred(R)) { return R.Identity.Id; }
		}
		return FNpcId();
	}

	// Un adulte (16 ans et plus) dont un parent, un enfant ou un frere vivant habite une AUTRE maison : il a ou fuir.
	// Le plus petit Id d'abord ; OutHome recoit cette maison.
	FNpcId EmoTestFindWithKinElsewhere(const FSimWorld& World, FLocationId* OutHome = nullptr, TFunction<bool(const FNpcRecord&)> Extra = nullptr)
	{
		auto KinHome = [&World](const FNpcRecord& R) -> FLocationId
		{
			TArray<FNpcId, TInlineAllocator<16>> Kin = { R.Identity.Father, R.Identity.Mother };
			for (const FNpcId Parent : { R.Identity.Id, R.Identity.Mother, R.Identity.Father })
			{
				if (const TArray<uint32>* C = Parent.IsValid() ? World.ChildrenByParent.Find(Parent.Value) : nullptr)
				{
					for (const uint32 V : *C) { FNpcId K; K.Value = V; Kin.Add(K); }
				}
			}
			for (const FNpcId K : Kin)
			{
				const FNpcRecord* O = K.IsValid() && K != R.Identity.Id ? World.FindNpc(K) : nullptr;
				const FSimLocation* L = O ? FindLocation(World, O->State.Home) : nullptr;
				if (O && IsSimulatedNpc(*O) && L && L->Kind == ELocationKind::House && O->State.Home != R.State.Home) { return O->State.Home; }
			}
			return FLocationId();
		};
		for (const FNpcRecord& R : World.Population)
		{
			if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 16 || (Extra && !Extra(R))) { continue; }
			const FLocationId H = KinHome(R);
			if (H.IsValid())
			{
				if (OutHome) { *OutHome = H; }
				return R.Identity.Id;
			}
		}
		return FNpcId();
	}

	// Un couple marie vivant sous le meme toit, le mari d'abord.
	bool EmoTestFindCouple(const FSimWorld& World, FNpcId& OutA, FNpcId& OutB)
	{
		for (const FNpcRecord& R : World.Population)
		{
			if (!IsSimulatedNpc(R) || R.Identity.Sex != ENpcSex::Male || !R.State.Spouse.IsValid() || R.GetAgeYears(World.Now) > 50) { continue; }
			const FNpcRecord* S = World.FindNpc(R.State.Spouse);
			if (S && IsSimulatedNpc(*S) && S->State.Spouse == R.Identity.Id && S->State.Home == R.State.Home)
			{
				OutA = R.Identity.Id;
				OutB = S->Identity.Id;
				return true;
			}
		}
		return false;
	}

	int32 EmoTestCount(const FSimWorld& World, FNpcId Id, ENpcActivity Type)
	{
		int32 N = 0;
		for (const FSimActionLogEntry& E : World.ActionLog) { N += E.Kind == ESimLogKind::Start && E.Npc == Id && E.Activity == Type ? 1 : 0; }
		return N;
	}

	// Le vrai travail : atelier, champ, aide (pas la cuisine de la maison).
	int32 EmoTestOutsideWork(const FSimWorld& World, FNpcId Id)
	{
		const FNpcRecord* R = World.FindNpc(Id);
		int32 N = 0;
		for (const FSimActionLogEntry& E : World.ActionLog)
		{
			N += E.Kind == ESimLogKind::Start && E.Npc == Id && E.Activity == ENpcActivity::Work && R && E.Location != R->State.Home ? 1 : 0;
		}
		return N;
	}

	bool EmoTestSaveLoad(FAutomationTestBase& Test, FSimWorld& World, FSimWorld& Loaded)
	{
		TArray<uint8> Bytes;
		{
			FMemoryWriter Writer(Bytes, true);
			if (!SerializeSimWorld(Writer, World)) { return false; }
		}
		Loaded.Params = World.Params;
		Loaded.Catalog = World.Catalog;
		Loaded.DailyLife = World.DailyLife;
		Loaded.Emotion = World.Emotion;
		Loaded.Mind = World.Mind;
		Loaded.Bond = World.Bond; Loaded.Health.bEnabled = Loaded.Family.bEnabled = false;
		FMemoryReader Reader(Bytes, true);
		const bool bOk = SerializeSimWorld(Reader, Loaded);
		Test.TestEqual(TEXT("lu jusqu'au bout"), Reader.Tell(), Reader.TotalSize());
		return bOk;
	}
}

// ---------------- L'oubli : une courbe qui descend vite puis lentement, jusqu'a zero ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimEmotionDecayTest, "VoxelSim.Emotion.Decay",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimEmotionDecayTest::RunTest(const FString& Parameters)
{
	FSimWorld World;
	EmoTestMakeWorld(World, 71, 8);
	const FNpcId X = EmoTestFindAdult(World, [](const FNpcRecord&) { return true; });
	if (!TestTrue(TEXT("un adulte"), X.IsValid())) { return false; }
	AddFeeling(World, X, EEmotion::Joy, 800, EFeelingCause::Command, 0);
	const FNpcRecord& R = *World.FindNpc(X);
	const FSimFeeling F = FindMood(World, X)->Slots[0];
	const int32 Days = World.Emotion.CommandDays;
	TestEqual(TEXT("au debut : la force donnee"), FeelingIntensity(World, R, F, World.Now), 800);
	TestEqual(TEXT("a 25 % : 800 x 0,75^2"), FeelingIntensity(World, R, F, World.Now + Days * SimTime::Day / 4), 450);
	TestEqual(TEXT("a mi-chemin : le quart (courbe carree)"), FeelingIntensity(World, R, F, World.Now + Days * SimTime::Day / 2), 200);
	TestEqual(TEXT("au bout : rien"), FeelingIntensity(World, R, F, World.Now + Days * SimTime::Day), 0);
	TestTrue(TEXT("toujours en descente"), FeelingIntensity(World, R, F, World.Now + SimTime::Day) > FeelingIntensity(World, R, F, World.Now + 2 * SimTime::Day));
	// Le deuil d'un conjoint : 30 jours pour le plus solide, 75 au milieu, 120 pour le plus fragile. Copies locales : la
	// simulation n'ecrit jamais le caractere de naissance, le test le fait sur une copie hors du monde (Id inconnu).
	{
		FNpcRecord Copy = R;
		Copy.Identity.Id.Value = 0xFFFFFFF0u;
		const int32 Cases[3][3] = { { -100, 100, 30 }, { 0, 0, 75 }, { 100, -100, 120 } };   // sociabilite, discipline, jours
		for (const auto& Case : Cases)
		{
			Copy.Identity.Personality[(int32)EPersonalityAxis::Sociability] = (int8)Case[0];
			Copy.Identity.Personality[(int32)EPersonalityAxis::Discipline] = (int8)Case[1];
			TestEqual(FString::Printf(TEXT("deuil, sociabilite %d et discipline %d"), Case[0], Case[1]), GriefDays(World, Copy), Case[2]);
		}
	}
	// Meme emotion, meme cause : elle se renforce sans depasser 1000.
	AddFeeling(World, X, EEmotion::Joy, 800, EFeelingCause::Command, 0);
	TestEqual(TEXT("renforcee : 800 + 800 x 20 %"), EmotionLevel(World, *World.FindNpc(X), EEmotion::Joy), 960);
	AddFeeling(World, X, EEmotion::Joy, 1000, EFeelingCause::Command, 0);
	TestEqual(TEXT("jamais plus de 1000"), EmotionLevel(World, *World.FindNpc(X), EEmotion::Joy), 1000);
	// Le menage retire le dossier une fois l'emotion oubliee.
	AdvanceSimTo(World, World.Now + (Days + 2) * SimTime::Day);
	TestNull(TEXT("dossier vide retire"), FindMood(World, X));
	FString Error;
	TestTrue(TEXT("invariants"), ValidateEmotions(World, Error));
	return true;
}

// ---------------- Une cinquieme emotion : la plus faible sort, si la nouvelle est plus forte ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimEmotionFifthTest, "VoxelSim.Emotion.FifthFeeling",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimEmotionFifthTest::RunTest(const FString& Parameters)
{
	FSimWorld World;
	EmoTestMakeWorld(World, 72, 8);
	const FNpcId X = EmoTestFindAdult(World, [](const FNpcRecord&) { return true; });
	AddFeeling(World, X, EEmotion::Joy, 500, EFeelingCause::Command, 0);
	AddFeeling(World, X, EEmotion::Pride, 400, EFeelingCause::Command, 0);
	AddFeeling(World, X, EEmotion::Hope, 300, EFeelingCause::Command, 0);
	AddFeeling(World, X, EEmotion::Gratitude, 200, EFeelingCause::Command, 0);
	AddFeeling(World, X, EEmotion::Affection, 100, EFeelingCause::Command, 0);   // plus faible que toutes : refusee
	const FNpcRecord& R = *World.FindNpc(X);
	TestEqual(TEXT("la plus faible n'entre pas"), EmotionLevel(World, R, EEmotion::Affection), 0);
	TestEqual(TEXT("la gratitude reste"), EmotionLevel(World, R, EEmotion::Gratitude), 200);
	AddFeeling(World, X, EEmotion::Relief, 350, EFeelingCause::Command, 0);      // plus forte que la gratitude : elle la remplace
	TestEqual(TEXT("le soulagement entre"), EmotionLevel(World, *World.FindNpc(X), EEmotion::Relief), 350);
	TestEqual(TEXT("la gratitude sort"), EmotionLevel(World, *World.FindNpc(X), EEmotion::Gratitude), 0);
	TestEqual(TEXT("la joie reste"), EmotionLevel(World, *World.FindNpc(X), EEmotion::Joy), 500);
	// Egalite : une nouvelle aussi forte que la plus faible n'entre pas ; deux plus faibles egales : la plus grande valeur d'enum sort.
	AddFeeling(World, X, EEmotion::Affection, 300, EFeelingCause::Command, 0);        // espoir 300 : egalite, refusee
	TestEqual(TEXT("egalite : refusee"), EmotionLevel(World, *World.FindNpc(X), EEmotion::Affection), 0);
	FSimWorld W2;
	EmoTestMakeWorld(W2, 72, 8);
	AddFeeling(W2, X, EEmotion::Joy, 500, EFeelingCause::Command, 0);
	AddFeeling(W2, X, EEmotion::Pride, 300, EFeelingCause::Command, 0);
	AddFeeling(W2, X, EEmotion::Hope, 300, EFeelingCause::Command, 0);
	AddFeeling(W2, X, EEmotion::Gratitude, 600, EFeelingCause::Command, 0);
	AddFeeling(W2, X, EEmotion::Relief, 400, EFeelingCause::Command, 0);
	TestEqual(TEXT("egales : la fierte (enum plus petit) reste"), EmotionLevel(W2, *W2.FindNpc(X), EEmotion::Pride), 300);
	TestEqual(TEXT("egales : l'espoir sort"), EmotionLevel(W2, *W2.FindNpc(X), EEmotion::Hope), 0);
	return true;
}

// ---------------- La contagion : une fois, a 40 %, jamais en retour ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimEmotionContagionTest, "VoxelSim.Emotion.NoContagionLoop",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimEmotionContagionTest::RunTest(const FString& Parameters)
{
	FSimWorld World;
	EmoTestMakeWorld(World, 73, 12);
	FNpcId A, B;
	if (!TestTrue(TEXT("un couple"), EmoTestFindCouple(World, A, B))) { return false; }
	AddFeelingAndSpread(World, A, EEmotion::Fear, 800, EFeelingCause::Command, 0);
	const FNpcRecord& RA = *World.FindNpc(A);
	const FNpcRecord& RB = *World.FindNpc(B);
	TestEqual(TEXT("lui : 800"), EmotionLevel(World, RA, EEmotion::Fear), 800);
	TestEqual(TEXT("son conjoint : 40 %"), EmotionLevel(World, RB, EEmotion::Fear), 320);
	TestEqual(TEXT("cause : un proche"), FindMood(World, B)->Slots[0].Cause, EFeelingCause::Contagion);
	// Le conjoint retransmet-il ? Non : la contagion ne se retransmet jamais, donc pas d'echo chez A.
	AddFeelingAndSpread(World, B, EEmotion::Fear, EmotionLevel(World, RB, EEmotion::Fear), EFeelingCause::Contagion, A.Value);
	TestEqual(TEXT("pas d'echo"), EmotionLevel(World, *World.FindNpc(A), EEmotion::Fear), 800);
	// Une emotion non contagieuse (la honte) reste chez lui.
	AddFeelingAndSpread(World, A, EEmotion::Shame, 600, EFeelingCause::Command, 0);
	TestEqual(TEXT("la honte ne passe pas"), EmotionLevel(World, *World.FindNpc(B), EEmotion::Shame), 0);
	// Exclude : ceux qui l'ont recue directement ne la recoivent pas une seconde fois.
	const FNpcId Both[2] = { A, B };
	AddFeelingAndSpread(World, A, EEmotion::Joy, 500, EFeelingCause::Command, 0, Both);
	TestEqual(TEXT("exclu : pas de part en plus"), EmotionLevel(World, *World.FindNpc(B), EEmotion::Joy), 0);

	// Une grande maison : chacun prend peur et la repand. Personne ne depasse sa peur directe + une part, et tout se calme.
	TMap<uint32, int32> PerHome;
	for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R)) { ++PerHome.FindOrAdd(R.State.Home.Value); } }
	uint32 BigHome = 0;
	int32 Big = 0;
	for (const FNpcRecord& R : World.Population)   // ordre du tableau : le premier des plus grands
	{
		const int32 N = IsSimulatedNpc(R) ? PerHome.FindRef(R.State.Home.Value) : 0;
		if (N > Big) { Big = N; BigHome = R.State.Home.Value; }
	}
	AddInfo(FString::Printf(TEXT("la plus grande maison : %d personnes"), Big));
	TArray<FNpcId> House;
	for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.State.Home.Value == BigHome) { House.Add(R.Identity.Id); } }
	for (int32 Round = 0; Round < 3; ++Round)
	{
		for (const FNpcId Id : House) { AddFeelingAndSpread(World, Id, EEmotion::Fear, 300, EFeelingCause::Danger, 0); }
	}
	int32 MaxFear = 0;
	for (const FNpcId Id : House) { MaxFear = FMath::Max(MaxFear, EmotionLevel(World, *World.FindNpc(Id), EEmotion::Fear)); }
	TestTrue(TEXT("la peur reste bornee"), MaxFear <= 1000);
	AdvanceSimTo(World, World.Now + 40 * SimTime::Day);
	int32 StillAfraid = 0;
	for (const FNpcId Id : House) { const FNpcRecord* R = World.FindNpc(Id); StillAfraid += R && EmotionLevel(World, *R, EEmotion::Fear) > 0 ? 1 : 0; }
	TestEqual(TEXT("40 jours apres : la maison s'est calmee"), StillAfraid, 0);
	return true;
}

// ---------------- Toute emotion active agit sur quelque chose ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimEmotionActsTest, "VoxelSim.Emotion.EveryActiveEmotionActs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimEmotionActsTest::RunTest(const FString& Parameters)
{
	for (int32 e = 0; e < (int32)EEmotion::Count; ++e)
	{
		const EEmotion Emotion = (EEmotion)e;
		if (Emotion == EEmotion::Envy || Emotion == EEmotion::Jealousy || Emotion == EEmotion::Contempt) { continue; }   // phases 8 et 9
		FSimWorld World;
		EmoTestMakeWorld(World, 74, 8);
		const FNpcId X = EmoTestFindAdult(World, [](const FNpcRecord&) { return true; });
		const int32 RiskBefore = EmotionRiskPerMille(World, X, 200, 100, 100, FIntPoint::ZeroValue);
		const int32 WalkBefore = MoodWalkPerMille(World, *World.FindNpc(X));
		AddFeeling(World, X, Emotion, 1000, EFeelingCause::Command, 0);
		bool bActs = EmotionRiskPerMille(World, X, 200, 100, 100, FIntPoint::ZeroValue) != RiskBefore || MoodWalkPerMille(World, *World.FindNpc(X)) != WalkBefore;
		// Chaque option possible, notee 500 : l'emotion en change-t-elle au moins une ?
		for (int32 o = 0; o < (int32)EActivityOption::Count; ++o)
		{
			FActivityOption O;
			O.Option = (EActivityOption)o;
			O.Score = 500;
			ApplyEmotionToOption(World, *World.FindNpc(X), O);
			bActs |= O.Score != 500;
		}
		TestTrue(FString::Printf(TEXT("%s agit sur un score, un risque ou le pas"), EmotionName(Emotion)), bActs);
	}
	return true;
}

// ---------------- Une phobie de lieu ne pese que dans sa zone ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimEmotionPhobiaTest, "VoxelSim.Emotion.PhobiaIsLocal",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimEmotionPhobiaTest::RunTest(const FString& Parameters)
{
	FSimWorld World;
	EmoTestMakeWorld(World, 75, 12);
	const FNpcId X = EmoTestFindAdult(World, [](const FNpcRecord&) { return true; });
	if (!TestTrue(World.RelaxLocation.IsValid() ? TEXT("une taverne") : TEXT("pas de taverne"), World.RelaxLocation.IsValid())) { return false; }
	const FSimLocation& Tavern = *FindLocation(World, World.RelaxLocation);
	const FIntPoint Near(Tavern.PositionMeters.X, Tavern.PositionMeters.Y);
	AddPhobia(World, X, EPhobiaKind::Place, SimLand::CellOfMeters(Near.X, Near.Y), 3, 250);
	TestTrue(TEXT("dans la zone"), PhobiaAt(World, X, EPhobiaKind::Place, Near) == 250);
	TestEqual(TEXT("a 400 m : rien"), PhobiaAt(World, X, EPhobiaKind::Place, Near + FIntPoint(400, 0)), 0);
	TestEqual(TEXT("un autre : rien"), PhobiaAt(World, EmoTestFindAdult(World, [X](const FNpcRecord& R) { return R.Identity.Id != X; }), EPhobiaKind::Place, Near), 0);
	FActivityOption Option;
	Option.Option = EActivityOption::Relax;
	Option.Choice.Type = ENpcActivity::Relax;
	Option.Choice.Location = World.RelaxLocation;
	Option.Score = 800;
	ApplyEmotionToOption(World, *World.FindNpc(X), Option);
	TestEqual(TEXT("la taverne perd 60 %"), Option.Score, 320);
	// L'eau : pres de la riviere (ici, n'importe quel point), le risque d'une crue pese plus ; ailleurs, rien ne change.
	{
		const FNpcId Y = EmoTestFindAdult(World, [X](const FNpcRecord& R) { return R.Identity.Id != X; });
		const FIntPoint River(5000, 5000);
		const int32 Before = EmotionRiskPerMille(World, Y, 100, 50, 40, River);
		const int32 FarBefore = EmotionRiskPerMille(World, Y, 100, 50, 40, River + FIntPoint(2000, 0));
		AddPhobia(World, Y, EPhobiaKind::Water, SimLand::CellOfMeters(River.X, River.Y), 10, 250);
		TestTrue(TEXT("pres de l'eau : le risque grandit"), EmotionRiskPerMille(World, Y, 100, 50, 40, River) > Before);
		TestEqual(TEXT("loin de l'eau : inchange"), EmotionRiskPerMille(World, Y, 100, 50, 40, River + FIntPoint(2000, 0)), FarBefore);
		FActivityOption Far;
		Far.Option = EActivityOption::Relax;
		Far.Choice.Type = ENpcActivity::Relax;
		Far.Choice.Location = World.RelaxLocation;
		Far.Score = 800;
		ApplyEmotionToOption(World, *World.FindNpc(Y), Far);
		TestEqual(TEXT("la taverne, loin de son eau : inchangee"), Far.Score, 800);
	}
	// Huit ans plus tard, elle s'est attenuee, sans disparaitre.
	World.Now += 8 * SimTime::Year;
	TestEqual(TEXT("le fond : 25 %"), PhobiaAt(World, X, EPhobiaKind::Place, Near), 62);
	// Les courages : une phobie nouvelle use le courage de 4 points.
	TestEqual(TEXT("courage use"), (int32)FindLifeMarks(World, X)->AxisDrift[(int32)EPersonalityAxis::Courage], -4);
	return true;
}

// ---------------- Deux caracteres opposes, la meme detresse : deux ruptures differentes ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimEmotionOppositeTest, "VoxelSim.Emotion.OppositeBreakdowns",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimEmotionOppositeTest::RunTest(const FString& Parameters)
{
	FSimWorld World;
	EmoTestMakeWorld(World, 76, 30);
	World.bRecordActionLog = true;
	// Le plus agressif et le plus doux des adultes qui ont de la famille a la maison.
	FNpcId Hot, Cold;
	int32 HotA = -1000, ColdA = 1000;
	for (const FNpcRecord& R : World.Population)
	{
		const int32 Age = R.GetAgeYears(World.Now);
		if (!IsSimulatedNpc(R) || Age < 18 || Age > 50 || !R.State.Spouse.IsValid()) { continue; }
		const int32 A = PersonalityAt(World, R, EPersonalityAxis::Aggressiveness);
		if (A > HotA) { HotA = A; Hot = R.Identity.Id; }
		if (A < ColdA) { ColdA = A; Cold = R.Identity.Id; }
	}
	if (!TestTrue(TEXT("deux adultes maries"), Hot.IsValid() && Cold.IsValid() && Hot != Cold)) { return false; }
	AddInfo(FString::Printf(TEXT("agressivite : %d contre %d"), HotA, ColdA));
	// La meme detresse : colere et chagrin, stress au plafond. On les met chez eux, avec leur conjoint.
	for (const FNpcId Id : { Hot, Cold })
	{
		AddFeeling(World, Id, EEmotion::Anger, 900, EFeelingCause::Command, 0);
		AddFeeling(World, Id, EEmotion::Grief, 600, EFeelingCause::Command, 0);
		FNpcRecord& R = *World.FindNpc(Id);
		R.Needs[(int32)ENeed::Stress].SetValue(950, World.Now);
		const FNpcId Spouse = R.State.Spouse;
		for (const FNpcId Who : { Id, Spouse })
		{
			InterruptActivity(World, Who);
			FSimActivityChoice Stay;
			Stay.Type = ENpcActivity::Idle;
			Stay.Location = World.FindNpc(Who)->State.Home;
			Stay.DurationMinutes = 120;
			BeginChosenActivity(World, Who, Stay);
		}
	}
	AdvanceSimTo(World, World.Now + 3 * SimTime::Hour);      // ils arrivent, l'attente finit, la rupture se decide
	const FSimLifeMarks* MH = FindLifeMarks(World, Hot);
	const FSimLifeMarks* MC = FindLifeMarks(World, Cold);
	if (!TestTrue(TEXT("les deux ont craque"), MH && MC && MH->Breakdowns == 1 && MC->Breakdowns == 1)) { return false; }
	AddInfo(FormatEmotionSheet(World, Hot));
	AddInfo(FormatEmotionSheet(World, Cold));
	TestEqual(TEXT("l'agressif se dispute"), (int32)MH->BreakdownKind, (int32)EBreakdownKind::Quarrel);
	TestNotEqual(TEXT("le doux ne se dispute pas"), (int32)MC->BreakdownKind, (int32)EBreakdownKind::Quarrel);
	TestEqual(TEXT("les raisons sont gardees"), World.BreakdownLog.Num(), 2);
	// Pas deux ruptures de suite : le delai de 90 jours (la detresse est toujours la).
	AdvanceSimTo(World, World.Now + 10 * SimTime::Day);
	TestEqual(TEXT("une seule rupture en 10 jours"), (int32)FindLifeMarks(World, Hot)->Breakdowns, 1);
	TestTrue(TEXT("fini : plus en rupture"), !IsInBreakdown(World, *World.FindNpc(Hot)) && !IsInBreakdown(World, *World.FindNpc(Cold)));
	TestTrue(TEXT("la discipline s'use"), FindLifeMarks(World, Hot)->AxisDrift[(int32)EPersonalityAxis::Discipline] < 0);

	// Les quatre formes existent : chacune peut etre forcee chez quelqu'un qui le peut.
	FSimWorld W2;
	EmoTestMakeWorld(W2, 77, 30);
	int32 Reached = 0;
	for (const EBreakdownKind Kind : { EBreakdownKind::Quarrel, EBreakdownKind::Binge, EBreakdownKind::RunAway, EBreakdownKind::Collapse })
	{
		bool bDone = false;
		for (int32 i = 0; i < W2.Population.Num() && !bDone; ++i)
		{
			const FNpcRecord& R = W2.Population[i];
			const int32 Age = R.GetAgeYears(W2.Now);
			if (!IsSimulatedNpc(R) || Age < 18 || IsInBreakdown(W2, R) || FindLifeMarks(W2, R.Identity.Id)) { continue; }
			const FNpcId Id = R.Identity.Id;
			if (Kind == EBreakdownKind::Binge)
			{
				// La taverne doit avoir de la biere, et lui de quoi payer.
				if (FSimLocation* Home = SimStock::Find(W2, R.State.Home)) { if (Home->Money <= 0) { continue; } }
			}
			bDone = StartBreakdown(W2, Id, Kind);
			if (bDone)
			{
				const ENpcActivity Want = Kind == EBreakdownKind::Quarrel ? ENpcActivity::Quarrel : Kind == EBreakdownKind::Binge ? ENpcActivity::Binge
					: Kind == EBreakdownKind::RunAway ? ENpcActivity::RunAway : ENpcActivity::Collapse;
				TestEqual(FString::Printf(TEXT("%s : son activite"), BreakdownName(Kind)), (int32)W2.FindNpc(Id)->State.Activity.Type, (int32)Want);
			}
		}
		Reached += bDone ? 1 : 0;
		AddInfo(FString::Printf(TEXT("%s : %s"), BreakdownName(Kind), bDone ? TEXT("atteinte") : TEXT("impossible dans ce village")));
	}
	TestTrue(TEXT("au moins trois formes atteintes (la biere depend du stock)"), Reached >= 3);
	FString Error;
	TestTrue(TEXT("invariants"), ValidateEmotions(W2, Error) && CheckSimInvariants(W2, Error));
	AdvanceSimTo(W2, W2.Now + 6 * SimTime::Day);
	TestTrue(*FString::Printf(TEXT("invariants apres 6 jours %s"), *Error), ValidateEmotions(W2, Error) && CheckSimInvariants(W2, Error));
	return true;
}

// ---------------- La fuite courte : il mange et dort chez les siens, puis revient ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimEmotionRunawayTest, "VoxelSim.Emotion.RunawayEats",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimEmotionRunawayTest::RunTest(const FString& Parameters)
{
	FSimWorld World;
	EmoTestMakeWorld(World, 78, 30);
	World.bRecordActionLog = true;
	const FNpcId X = EmoTestFindWithKinElsewhere(World);
	if (!TestTrue(TEXT("quelqu'un qui a de la famille ailleurs"), X.IsValid())) { return false; }
	const FLocationId Home = World.FindNpc(X)->State.Home;
	const uint16 HungryBefore = World.FindNpc(X)->State.HungryDays;
	if (!TestTrue(TEXT("il fugue"), StartBreakdown(World, X, EBreakdownKind::RunAway))) { return false; }
	const FLocationId Host = EffectiveHome(World, *World.FindNpc(X));
	TestNotEqual(TEXT("il dort ailleurs"), Host.Value, Home.Value);
	AdvanceSimTo(World, World.Now + 36 * SimTime::Hour);
	const FNpcRecord& R = *World.FindNpc(X);
	TestTrue(TEXT("toujours en fuite au bout d'un jour et demi"), IsInBreakdown(World, R));
	TestTrue(TEXT("il a mange"), EmoTestCount(World, X, ENpcActivity::Eat) > 0);
	TestTrue(TEXT("pas affame"), R.Needs[(int32)ENeed::Hunger].ValueAt(World.Now) < 900);
	TestEqual(TEXT("HungryDays ne monte pas"), (int32)R.State.HungryDays, (int32)HungryBefore);
	bool bAteAtHost = false, bWorked = false;
	for (const FSimActionLogEntry& E : World.ActionLog)
	{
		if (E.Npc != X || E.Kind != ESimLogKind::Start) { continue; }
		bAteAtHost |= E.Activity == ENpcActivity::Eat && E.Location == Host;
		bWorked |= E.Activity == ENpcActivity::Work || E.Activity == ENpcActivity::Carry;
	}
	TestTrue(TEXT("chez son hote"), bAteAtHost);
	TestFalse(TEXT("il ne travaille pas"), bWorked);
	AdvanceSimTo(World, World.Now + 5 * SimTime::Day);
	TestFalse(TEXT("revenu"), IsInBreakdown(World, *World.FindNpc(X)));
	TestEqual(TEXT("il dort chez lui"), EffectiveHome(World, *World.FindNpc(X)).Value, Home.Value);
	TestEqual(TEXT("toujours de la maison"), World.FindNpc(X)->State.Home.Value, Home.Value);
	TestTrue(TEXT("reconnaissant"), EmotionLevel(World, *World.FindNpc(X), EEmotion::Gratitude) > 0);
	return true;
}

// ---------------- Le depart definitif : ecrit, teste, coupe par defaut ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimEmotionLeaveTest, "VoxelSim.Emotion.PermanentLeave",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimEmotionLeaveTest::RunTest(const FString& Parameters)
{
	FSimWorld World;
	EmoTestMakeWorld(World, 79, 30);
	TestFalse(TEXT("coupe par defaut"), World.Emotion.bAllowPermanentLeave);
	FLocationId Dest;
	// Marie, son conjoint vivant a la maison : il n'est pas le dernier adulte d'une maison avec enfants.
	const FNpcId X = EmoTestFindWithKinElsewhere(World, &Dest, [&World](const FNpcRecord& R)
	{
		const FNpcRecord* S = R.State.Spouse.IsValid() ? World.FindNpc(R.State.Spouse) : nullptr;
		return S && IsSimulatedNpc(*S) && S->State.Home == R.State.Home && S->GetAgeYears(World.Now) >= 16;
	});
	if (!TestTrue(TEXT("quelqu'un qui a de la famille ailleurs"), X.IsValid())) { return false; }
	const FLocationId Home0 = World.FindNpc(X)->State.Home;
	const int64 Money = MoneyWithoutMint(World);
	World.Emotion.bAllowPermanentLeave = true;
	// Premiere fuite : courte. Seconde : il part pour de bon (s'il n'est pas le dernier adulte d'une maison avec enfants).
	TestTrue(TEXT("premiere fuite"), StartBreakdown(World, X, EBreakdownKind::RunAway));
	AdvanceSimTo(World, World.Now + 6 * SimTime::Day);
	TestEqual(TEXT("revenu apres la premiere"), World.FindNpc(X)->State.Home.Value, Home0.Value);
	TestTrue(TEXT("seconde fuite"), StartBreakdown(World, X, EBreakdownKind::RunAway));
	const FLocationId NewHome = World.FindNpc(X)->State.Home;
	TestTrue(TEXT("il habite chez les siens"), NewHome != Home0 && FindLocation(World, NewHome) && FindLocation(World, NewHome)->Kind == ELocationKind::House);
	TestEqual(TEXT("l'argent ne se perd pas"), MoneyWithoutMint(World), Money);
	FString Error;
	TestTrue(*FString::Printf(TEXT("invariants %s"), *Error), CheckSimInvariants(World, Error));
	// Le dernier adulte d'une maison avec des enfants ne part pas.
	for (const FNpcRecord& O : World.Population)
	{
		if (!IsSimulatedNpc(O) || O.GetAgeYears(World.Now) < 16) { continue; }
		int32 Adults = 0, Kids = 0;
		for (const FNpcRecord& Q : World.Population)
		{
			if (IsSimulatedNpc(Q) && Q.State.Home == O.State.Home) { (Q.GetAgeYears(World.Now) >= 16 ? Adults : Kids) += 1; }
		}
		if (Adults == 1 && Kids > 0)
		{
			TestFalse(TEXT("seul adulte avec des enfants : il reste"), LeaveVillage(World, O.Identity.Id, Dest));
			break;
		}
	}
	return true;
}

// ---------------- Les jumeaux en deuil : trois mondes de meme graine ----------------
// A : personne ne meurt. B : sa femme meurt, avec les emotions. C : elle meurt aussi, mais les emotions nees d'une mort ont
// une force nulle (chagrin, peur, solitude, phobie). Un mort, ce sont aussi deux bras et une bouche en moins : l'effet de
// l'EMOTION est l'ecart entre B et C, pas entre A et B.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimEmotionGriefTwinsTest, "VoxelSim.Emotion.GriefTwins",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimEmotionGriefTwinsTest::RunTest(const FString& Parameters)
{
	auto NoDeathFeelings = [](FEmotionRules& E)
	{
		E.GriefChild = E.GriefSpouse = E.GriefParent = E.GriefSibling = E.GriefHousemate = 0;
		E.WidowLoneliness = 0;
		E.StarvedFear = 0;
		E.PhobiaForceStart = 0;                                  // les phobies ne naissent ici que de la faim sous son toit
	};
	FSimWorld A, B, C;
	// Fin juillet : la moisson, tout le monde travaille aux champs (en mai, presque personne ne sort travailler).
	EmoTestMakeWorld(A, 80, 30, true, 200);
	EmoTestMakeWorld(B, 80, 30, true, 200);
	EmoTestMakeWorld(C, 80, 30, true, 200, NoDeathFeelings);
	// Dix jours ensemble, sans rien de particulier : les trois mondes doivent rester identiques.
	for (FSimWorld* W : { &A, &B, &C }) { AdvanceSimTo(*W, W->Now + 10 * SimTime::Day); }
	const uint64 FA = ComputeSimWorldFingerprint(A);
	TestTrue(TEXT("avant le deces, A, B et C sont identiques"), FA == ComputeSimWorldFingerprint(B) && FA == ComputeSimWorldFingerprint(C));

	// L'homme : le mari qui travaille le plus dehors pendant 20 jours dans un monde d'essai (copie de A, ou rien n'arrive).
	FNpcId Man, Wife;
	{
		FSimWorld Probe;
		EmoTestMakeWorld(Probe, 80, 30, true, 200);
		AdvanceSimTo(Probe, Probe.Now + 10 * SimTime::Day);
		Probe.bRecordActionLog = true;
		AdvanceSimTo(Probe, Probe.Now + 20 * SimTime::Day);
		int32 Most = 0;
		for (const FNpcRecord& R : Probe.Population)
		{
			const FNpcRecord* S = R.State.Spouse.IsValid() ? Probe.FindNpc(R.State.Spouse) : nullptr;
			if (!IsSimulatedNpc(R) || R.Identity.Sex != ENpcSex::Male || !S || !IsSimulatedNpc(*S) || S->State.Home != R.State.Home) { continue; }
			const int32 Work = EmoTestOutsideWork(Probe, R.Identity.Id);
			if (Work > Most) { Most = Work; Man = R.Identity.Id; Wife = S->Identity.Id; }
		}
		int32 Hist[32] = {};
		int32 Husbands = 0;
		for (const FSimActionLogEntry& E : Probe.ActionLog) { if (E.Kind == ESimLogKind::Start) { ++Hist[FMath::Clamp((int32)E.Activity, 0, 31)]; } }
		for (const FNpcRecord& R : Probe.Population) { Husbands += IsSimulatedNpc(R) && R.Identity.Sex == ENpcSex::Male && R.State.Spouse.IsValid() ? 1 : 0; }
		FString H;
		for (int32 k = 0; k < 32; ++k) { if (Hist[k]) { H += FString::Printf(TEXT(" %d:%d"), k, Hist[k]); } }
		UE_LOG(LogTemp, Display, TEXT("GriefTwins : %d lignes de journal, %d maris, mari choisi %u (%d travaux) ;%s"), Probe.ActionLog.Num(), Husbands, Man.Value, Most, *H);
	}
	if (!TestTrue(TEXT("un mari qui travaille"), Man.IsValid() && B.FindNpc(Wife) && B.FindNpc(Wife)->State.bAlive)) { return false; }
	for (FSimWorld* W : { &A, &B, &C }) { W->bRecordActionLog = true; W->bRecordDecisions = true; }
	KillNpc(B, Wife);
	KillNpc(C, Wife);
	const FNpcRecord& RB = *B.FindNpc(Man);
	TestEqual(TEXT("B : chagrin de conjoint, selon l'opinion"), EmotionLevel(B, RB, EEmotion::Grief),
		FMath::Clamp(B.Emotion.GriefSpouse * (1000 + FMath::Clamp(GetOpinion(B, Man, Wife, B.Now), -100, 100) * 3) / 1000, 0, 1000));
	TestTrue(TEXT("B : seul"), EmotionLevel(B, RB, EEmotion::Loneliness) > 0);
	TestEqual(TEXT("C : aucun chagrin"), EmotionLevel(C, *C.FindNpc(Man), EEmotion::Grief), 0);
	for (FSimWorld* W : { &A, &B, &C }) { AdvanceSimTo(*W, W->Now + 20 * SimTime::Day); }

	// La premiere decision qui differe entre B et C : un proche de la morte, avec un terme Emotion.
	FString FirstB, FirstC;
	for (int32 i = 0; i < FMath::Min(B.DecisionLog.Num(), C.DecisionLog.Num()); ++i)
	{
		if (B.DecisionLog[i] != C.DecisionLog[i]) { FirstB = B.DecisionLog[i]; FirstC = C.DecisionLog[i]; break; }
	}
	TArray<FString> Tokens;
	FirstB.ParseIntoArrayWS(Tokens);
	const uint32 Who = Tokens.Num() >= 3 ? (uint32)FCString::Strtoui64(*Tokens[2], nullptr, 10) : 0;
	const FNpcRecord* WhoR = nullptr;
	{
		FNpcId W;
		W.Value = Who;
		WhoR = B.FindNpc(W);
	}
	const FNpcRecord& Dead = *B.FindNpc(Wife);
	const bool bKin = WhoR && (WhoR->Identity.Id == Man || WhoR->State.Home == Dead.State.Home || WhoR->Identity.Mother == Wife
		|| WhoR->Identity.Id == Dead.Identity.Father || WhoR->Identity.Id == Dead.Identity.Mother
		|| (WhoR->Identity.Mother.IsValid() && WhoR->Identity.Mother == Dead.Identity.Mother));
	UE_LOG(LogTemp, Display, TEXT("GriefTwins : premiere decision differente (B) : %s"), *FirstB.Left(600));
	UE_LOG(LogTemp, Display, TEXT("GriefTwins : la meme dans C : %s"), *FirstC.Left(600));
	TestTrue(TEXT("une decision differe"), !FirstB.IsEmpty());
	TestTrue(TEXT("elle concerne un proche de la morte"), bKin);
	TestTrue(TEXT("son terme Emotion n'est pas neutre"), FirstB.Contains(TEXT("emotion ")));

	const int32 WorkA = EmoTestOutsideWork(A, Man), WorkB = EmoTestOutsideWork(B, Man), WorkC = EmoTestOutsideWork(C, Man);
	const int32 GraveB = EmoTestCount(B, Man, ENpcActivity::Mourn), GraveC = EmoTestCount(C, Man, ENpcActivity::Mourn);
	UE_LOG(LogTemp, Display, TEXT("GriefTwins : travail dehors en 20 jours : A (marie) %d, B (veuf, emotions) %d, C (veuf sans emotions) %d ; cimetiere : B %d, C %d"),
		WorkA, WorkB, WorkC, GraveB, GraveC);
	UE_LOG(LogTemp, Display, TEXT("%s"), *FormatEmotionSheet(B, Man));
	TestTrue(TEXT("B va sur la tombe"), GraveB > 0);
	TestEqual(TEXT("C n'y va pas"), GraveC, 0);
	// L'effet sur le travail est reel, mais petit (3 a 4 % la premiere semaine) : sur un veuf ou sur huit, le hasard d'une journee pese davantage.
	// Douze villages, douze veufs chacun, par quatre : les memes hommes avec et sans chagrin.
	int32 Widowers = 0;
	double HoursB = 0.0, HoursC = 0.0;
	for (uint64 Seed = 80; Seed < 92; ++Seed)
	{
		TArray<FNpcId> Husbands;
		{
			FSimWorld P;
			EmoTestMakeWorld(P, Seed, 30, true, 200);
			AdvanceSimTo(P, P.Now + 10 * SimTime::Day);
			for (const FNpcRecord& R : P.Population)
			{
				const FNpcRecord* S = R.State.Spouse.IsValid() ? P.FindNpc(R.State.Spouse) : nullptr;
				if (Husbands.Num() < 12 && IsSimulatedNpc(R) && R.Identity.Sex == ENpcSex::Male && S && IsSimulatedNpc(*S) && S->State.Home == R.State.Home && R.GetAgeYears(P.Now) < 60) { Husbands.Add(R.Identity.Id); }
			}
		}
		for (int32 First = 0; First < Husbands.Num(); First += 4)
		{
			for (int32 w = 0; w < 2; ++w)
			{
				FSimWorld W;
				if (w == 0) { EmoTestMakeWorld(W, Seed, 30, true, 200); } else { EmoTestMakeWorld(W, Seed, 30, true, 200, NoDeathFeelings); }
				AdvanceSimTo(W, W.Now + 10 * SimTime::Day);
				W.bRecordActionLog = true;
				for (int32 k = First; k < FMath::Min(First + 4, Husbands.Num()); ++k)
				{
					const FNpcRecord* H = W.FindNpc(Husbands[k]);
					if (H && H->State.Spouse.IsValid()) { KillNpc(W, H->State.Spouse); }
				}
				AdvanceSimTo(W, W.Now + 7 * SimTime::Day);
				for (int32 k = First; k < FMath::Min(First + 4, Husbands.Num()); ++k)
				{
					Widowers += w == 0 ? 1 : 0;
					FSimTime Began = 0;
					for (const FSimActionLogEntry& E : W.ActionLog)
					{
						if (E.Npc != Husbands[k]) { continue; }
						if (Began != 0) { (w == 0 ? HoursB : HoursC) += (E.Time - Began) / 3600.0; Began = 0; }
						if (E.Kind == ESimLogKind::Start && E.Activity == ENpcActivity::Work) { Began = E.Time; }
					}
				}
			}
		}
	}
	UE_LOG(LogTemp, Display, TEXT("GriefTwins : %d veufs, heures de travail la premiere semaine : avec emotions %.1f chacun, sans %.1f"), Widowers, HoursB / FMath::Max(1, Widowers), HoursC / FMath::Max(1, Widowers));
	TestTrue(TEXT("assez de veufs"), Widowers >= 100);
	TestTrue(TEXT("le chagrin freine le travail (B < C)"), HoursB < HoursC);
	TestTrue(TEXT("le chagrin baisse avec le temps"), EmotionLevel(B, *B.FindNpc(Man), EEmotion::Grief) < B.Emotion.GriefSpouse / 2);
	return true;
}

// ---------------- Coupee, la phase 7 ne laisse aucune trace, et le monde reste deterministe ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimEmotionOffTest, "VoxelSim.Emotion.OffIsPhase6",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimEmotionOffTest::RunTest(const FString& Parameters)
{
	FSimWorld A, B;
	EmoTestMakeWorld(A, 81, 20, false);
	EmoTestMakeWorld(B, 81, 20, false);
	AdvanceSimTo(A, A.Now + 60 * SimTime::Day);
	AdvanceSimTo(B, B.Now + 60 * SimTime::Day);
	TestEqual(TEXT("meme monde"), ComputeSimWorldFingerprint(A), ComputeSimWorldFingerprint(B));
	TestTrue(TEXT("aucune trace"), A.Moods.Num() == 0 && A.LifeMarks.Num() == 0 && A.Phobias.Num() == 0 && A.BreakdownLog.Num() == 0 && !A.Cemetery.IsValid());
	bool bNoNew = true;
	for (const FSimActionLogEntry& E : A.ActionLog) { bNoNew &= (int32)E.Activity < (int32)ENpcActivity::Mourn; }
	TestTrue(TEXT("aucune activite nouvelle"), bNoNew);
	// Les ecritures directes ne font rien non plus.
	const FNpcId X = EmoTestFindAdult(A, [](const FNpcRecord&) { return true; });
	AddFeeling(A, X, EEmotion::Grief, 900, EFeelingCause::Command, 0);
	DriftPersonality(A, X, EPersonalityAxis::Courage, 10);
	AddPhobia(A, X, EPhobiaKind::Water, FIntPoint::ZeroValue, 5, 250);
	TestTrue(TEXT("toujours rien"), A.Moods.Num() == 0 && A.LifeMarks.Num() == 0 && A.Phobias.Num() == 0);
	TestEqual(TEXT("risque inchange"), EmotionRiskPerMille(A, X, 300, 200, 150, FIntPoint::ZeroValue), 500);
	return true;
}

// ---------------- Sauvegarde : tout revient, et une sauvegarde de la phase 6 se lit ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimEmotionSaveTest, "VoxelSim.Emotion.SaveLoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimEmotionSaveTest::RunTest(const FString& Parameters)
{
	FSimWorld World;
	EmoTestMakeWorld(World, 82, 20);
	AdvanceSimTo(World, World.Now + 5 * SimTime::Day);
	FNpcId A, B;
	if (!TestTrue(TEXT("un couple"), EmoTestFindCouple(World, A, B))) { return false; }
	AddFeeling(World, A, EEmotion::Hope, 700, EFeelingCause::Command, 0);
	DriftPersonality(World, A, EPersonalityAxis::Courage, -7);
	DriftValue(World, A, ESimValue::Honour, -3);
	AddPhobia(World, B, EPhobiaKind::Water, FIntPoint(3, 4), 10, 200);
	QueueDangerShock(World, FIntPoint(0, 0), 5, 300);                 // un choc en attente : sauvegarde au milieu
	KillNpc(World, B);                                                // A est en deuil
	const FNpcId Runner = EmoTestFindAdult(World, [A](const FNpcRecord& R) { return R.Identity.Id != A; });
	TestTrue(TEXT("une rupture en cours"), StartBreakdown(World, Runner, EBreakdownKind::Collapse));
	TestTrue(TEXT("un choc en attente"), World.PendingShocks.Num() > 0);
	FSimWorld Loaded;
	if (!TestTrue(TEXT("relu"), EmoTestSaveLoad(*this, World, Loaded))) { return false; }
	TestEqual(TEXT("memes dossiers"), Loaded.Moods.Num(), World.Moods.Num());
	TestEqual(TEXT("memes marques"), Loaded.LifeMarks.Num(), World.LifeMarks.Num());
	TestEqual(TEXT("memes phobies"), Loaded.Phobias.Num(), World.Phobias.Num());
	TestEqual(TEXT("meme cimetiere"), Loaded.Cemetery.Value, World.Cemetery.Value);
	TestEqual(TEXT("meme espoir"), EmotionLevel(Loaded, *Loaded.FindNpc(A), EEmotion::Hope), EmotionLevel(World, *World.FindNpc(A), EEmotion::Hope));
	TestEqual(TEXT("meme courage"), PersonalityAt(Loaded, *Loaded.FindNpc(A), EPersonalityAxis::Courage), PersonalityAt(World, *World.FindNpc(A), EPersonalityAxis::Courage));
	TestEqual(TEXT("memes valeurs"), ValueAt(Loaded, *Loaded.FindNpc(A), ESimValue::Honour), ValueAt(World, *World.FindNpc(A), ESimValue::Honour));
	TestEqual(TEXT("meme empreinte"), ComputeSimWorldFingerprint(Loaded), ComputeSimWorldFingerprint(World));
	AdvanceSimTo(World, World.Now + SimTime::Year);
	AdvanceSimTo(Loaded, Loaded.Now + SimTime::Year);
	TestEqual(TEXT("un an plus tard : meme empreinte"), ComputeSimWorldFingerprint(Loaded), ComputeSimWorldFingerprint(World));

	// Une sauvegarde de version 8 (phase 6). L'archive impose la derniere version a l'ecriture : on la fabrique a la main.
	// Un monde sans phase 7 ecrit, a la fin, sept tableaux vides et un cimetiere invalide (32 octets nuls), puis les
	// trente tableaux vides et deux compteurs des phases 8 et 9 (204 octets avec la phase 7) : on retire les 204 et on ecrit 8 a la place du numero de version (apres le nombre magique).
	FSimWorld P6;
	EmoTestMakeWorld(P6, 82, 20, false);
	P6.Society.bEnabled = false;                                  // aucun groupe, donc aucune caisse, dans une partie de la phase 6
	AdvanceSimTo(P6, P6.Now + 5 * SimTime::Day);
	TArray<uint8> Bytes;
	{
		FMemoryWriter Writer(Bytes, true);
		TestTrue(TEXT("sauvegarde phase 6"), SerializeSimWorld(Writer, P6));
	}
	{
		TArray<uint8> Tail;                                       // d'abord la phase 10A : sa taille depend du nombre de lignes de stock
		FMemoryWriter Writer(Tail, true);
		SerializeCraftBlock(Writer, P6);
		SerializeMarketBlock(Writer, P6);
		Writer << P6.Domain;                                      // et la 10C
		SerializeCrisisBlock(Writer, P6);
		SerializeCountryBlock(Writer, P6);
		SerializeTownBlock(Writer, P6);                           // la 10D
		SerializeJourneyBlock(Writer, P6);
		SerializeAdventureBlock(Writer, P6);
		SerializePlayerTradeBlock(Writer, P6);                    // la 10E
		SerializeFaithBlock(Writer, P6);                          // la 11A
		SerializeRealmBlock(Writer, P6);                          // la 11B
		SerializeSocietyBlock(Writer, P6);                        // la 11C
		SerializeLegendBlock(Writer, P6);                         // la 11D
		SerializeFeasts(Writer, P6);
		SerializeHeard(Writer, P6);                               // la 11E
		SerializeDisasters(Writer, P6);                           // la 12A
		Bytes.SetNum(Bytes.Num() - Tail.Num());
	}
	bool bZeros = Bytes.Num() > 204;
	for (int32 i = Bytes.Num() - 204; i < Bytes.Num() && bZeros; ++i) { bZeros &= Bytes[i] == 0; }
	if (!TestTrue(TEXT("les blocs des phases 7 et 8 sont vides et a la fin"), bZeros)) { return false; }
	Bytes.SetNum(Bytes.Num() - 204);
	const int32 V8 = 8;
	FMemory::Memcpy(Bytes.GetData() + 4, &V8, sizeof(int32));
	FSimWorld Old;
	Old.Params = P6.Params;
	Old.Catalog = P6.Catalog;
	Old.DailyLife = P6.DailyLife;
	{
		FMemoryReader Reader(Bytes, true);
		TestTrue(TEXT("version 8 relue"), SerializeSimWorld(Reader, Old));
		TestEqual(TEXT("v8 lue jusqu'au bout"), Reader.Tell(), Reader.TotalSize());
	}
	TestTrue(TEXT("v8 : la phase 7 est allumee"), Old.Emotion.bEnabled);
	TestTrue(TEXT("v8 : aucune emotion"), Old.Moods.Num() == 0 && Old.LifeMarks.Num() == 0);
	TestTrue(TEXT("v8 : un cimetiere"), Old.Cemetery.IsValid());
	AdvanceSimTo(Old, Old.Now + 10 * SimTime::Day);
	FString Error;
	TestTrue(*FString::Printf(TEXT("v8 : invariants %s"), *Error), CheckSimInvariants(Old, Error) && ValidateEmotions(Old, Error));
	return true;
}

// ---------------- Pas de spirale : vingt ans de village, des emotions, peu de ruptures ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimEmotionNoSpiralTest, "VoxelSim.Emotion.NoSpiral",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimEmotionNoSpiralTest::RunTest(const FString& Parameters)
{
	FSimWorld World;
	EmoTestMakeWorld(World, 83, 40, true, 0);
	int32 MaxMoods = 0, MaxDark = 0, StartAlive = 0, MinAlive = MAX_int32;
	for (const FNpcRecord& R : World.Population) { StartAlive += IsSimulatedNpc(R) ? 1 : 0; }
	int64 PersonMonths = 0;
	FString Error;
	bool bValid = true;
	for (int32 Month = 0; Month < 240; ++Month)
	{
		AdvanceSimTo(World, World.Now + 30 * SimTime::Day + SimTime::Day / 2);
		int32 Alive = 0, Dark = 0;
		for (const FNpcRecord& R : World.Population)
		{
			if (!IsSimulatedNpc(R)) { continue; }
			++Alive;
			Dark += DarkEmotionSum(World, R) >= World.Emotion.BreakdownDarkSum ? 1 : 0;
		}
		PersonMonths += Alive;
		MinAlive = FMath::Min(MinAlive, Alive);
		MaxMoods = FMath::Max(MaxMoods, World.Moods.Num() * 100 / FMath::Max(1, Alive));
		MaxDark = FMath::Max(MaxDark, Dark * 100 / FMath::Max(1, Alive));
		if (Month % 12 == 11) { bValid &= ValidateEmotions(World, Error) && CheckSimInvariants(World, Error); }
	}
	// Ruptures par an et par forme.
	int32 ByForm[(int32)EBreakdownKind::Count] = {};
	TArray<int32> ByYear;
	ByYear.SetNumZeroed(21);
	const int32 FirstDay = World.BreakdownLog.Num() > 0 ? World.BreakdownLog[0].Day : 0;
	for (const FSimBreakdownReason& B : World.BreakdownLog)
	{
		++ByForm[FMath::Min<int32>(B.Kind, (int32)EBreakdownKind::Count - 1)];
		++ByYear[FMath::Clamp((int32)((int64)B.Day * SimTime::Day / SimTime::Year) - 1000, 0, 20)];
	}
	(void)FirstDay;
	FString Years, Forms;
	for (int32 y = 0; y < 20; ++y) { Years += FString::Printf(TEXT(" %d"), ByYear[y]); }
	for (int32 k = 1; k < (int32)EBreakdownKind::Count; ++k) { Forms += FString::Printf(TEXT(" %s %d"), BreakdownName((EBreakdownKind)k), ByForm[k]); }
	// Personne n'enchaine : deux ruptures d'une meme personne sont separees d'au moins le delai.
	bool bGap = true;
	for (int32 i = 0; i < World.BreakdownLog.Num(); ++i)
	{
		for (int32 j = i + 1; j < World.BreakdownLog.Num(); ++j)   // quelques dizaines au plus : le double parcours ne coute rien
		{
			const FSimBreakdownReason& P = World.BreakdownLog[i];
			const FSimBreakdownReason& Q = World.BreakdownLog[j];
			if (P.Npc == Q.Npc && Q.Day - P.Day < World.Emotion.BreakdownGapDays) { bGap = false; }
		}
	}
	const int64 PersonYears = PersonMonths / 12;
	UE_LOG(LogTemp, Display, TEXT("NoSpiral : %d -> %d habitants (au plus bas %d), %lld annees-personnes, %d ruptures ; par an :%s ; par forme :%s ; dossiers au plus %d %%, sombres au plus %d %%, %d phobies\n%s"),
		StartAlive, World.Population.FilterByPredicate([](const FNpcRecord& R) { return IsSimulatedNpc(R); }).Num(), MinAlive, PersonYears,
		World.BreakdownLog.Num(), *Years, *Forms, MaxMoods, MaxDark, World.Phobias.Num(), *DescribeMoods(World));
	TestTrue(*FString::Printf(TEXT("invariants %s"), *Error), bValid);
	TestTrue(TEXT("des emotions vivent"), MaxMoods > 0);
	TestTrue(TEXT("la population ne s'effondre pas"), MinAlive * 2 >= StartAlive);
	TestTrue(TEXT("personne n'enchaine les ruptures plus vite que le delai"), bGap);
	TestTrue(TEXT("au plus une rupture pour 20 annees-personnes"), World.BreakdownLog.Num() * 20 <= PersonYears);
	TestTrue(TEXT("jamais plus d'un quart du village au bord de la rupture"), MaxDark <= 25);
	for (int32 k = 1; k < (int32)EBreakdownKind::Count; ++k)
	{
		TestTrue(FString::Printf(TEXT("aucune forme au-dela de 80 %% (%s)"), BreakdownName((EBreakdownKind)k)), World.BreakdownLog.Num() < 5 || ByForm[k] * 10 <= World.BreakdownLog.Num() * 8);
	}
	return true;
}

// ---------------- Diagnostic : la phase 7 et les habitudes de la phase 6 ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimEmotionDiagTest, "VoxelSim.Emotion.Diag",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimEmotionDiagTest::RunTest(const FString& Parameters)
{
	for (const bool bOn : { false, true })
	{
		FSimWorld World;
		FPopulationGenParams P;
		P.WorldSeed = 64;
		P.TownId = 6;
		P.Culture.Value = 1;
		P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
		FSimWorldConfig Config;
		Config.Catalog = LoadDefaultSimCatalog();
		Config.DailyLife.bUseUtility = true;
		Config.Emotion.bEnabled = bOn;
		CreateSimWorld(World, P, FSimRules(), 25, Config);
		EnableDailyLife(World);
		World.bRecordActionLog = true;
		AdvanceSimTo(World, World.Now + 30 * SimTime::Day);
		int32 Adults = 0, WithSleepHabit = 0;
		for (const FNpcRecord& R : World.Population)
		{
			if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 16) { continue; }
			++Adults;
			const FSimMind* M = FindMind(World, R.Identity.Id);
			WithSleepHabit += M && M->HabitSlot[MindHabit::Sleep] != 255 && M->HabitStrength[MindHabit::Sleep] >= 64 ? 1 : 0;
		}
		int32 Count[(int32)ENpcActivity::Count] = {};
		for (const FSimActionLogEntry& E : World.ActionLog) { if (E.Kind == ESimLogKind::Start && (int32)E.Activity < (int32)ENpcActivity::Count) { ++Count[(int32)E.Activity]; } }
		FString Acts;
		for (int32 a = 0; a < (int32)ENpcActivity::Count; ++a) { if (Count[a]) { Acts += FString::Printf(TEXT(" %s %d"), ActivityName((ENpcActivity)a), Count[a]); } }
		UE_LOG(LogTemp, Display, TEXT("Diag phase 7 %s : %d adultes, %d avec heure de coucher ; activites :%s ; ruptures %d\n%s"), bOn ? TEXT("ON") : TEXT("OFF"),
			Adults, WithSleepHabit, *Acts, World.BreakdownLog.Num(), *DescribeMoods(World));
	}
	return true;
}

#endif
