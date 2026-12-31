#include "Misc/AutomationTest.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Sim/SimWorld.h"
#include "Sim/SimConflict.h"
#include "Sim/SimEmotion.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#if WITH_DEV_AUTOMATION_TESTS

// Phase 9A, sections 7 et 8 : le combat calcule et les blessures.
namespace
{
	struct FFgtTestLog : IFightListener
	{
		TArray<uint32> Lines;
		int32 Ends = 0;
		virtual void OnExchange(uint32, int32 Index, FNpcId Author, EFightPart Part, EWoundSeverity Severity) override { Lines.Add((uint32)Index << 24 | Author.Value << 16 | (uint32)Part << 8 | (uint32)Severity); }
		virtual void EndFight(uint32, EFightEnd End) override { ++Ends; Lines.Add(0xFF000000u | (uint32)End); }
	};

	void FgtTestWorld(FSimWorld& World, uint64 Seed)
	{
		FPopulationGenParams P;
		P.WorldSeed = Seed;
		P.TownId = 9;
		P.Culture.Value = 1;
		P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
		FSimWorldConfig Config;
		Config.Catalog = LoadDefaultSimCatalog();
		Config.DailyLife.bUseUtility = true;
		CreateSimWorld(World, P, FSimRules(), 60, Config);
		EnableDailyLife(World);
	}

	bool FgtTestPair(const FSimWorld& World, FNpcId& A, FNpcId& B)
	{
		for (const FNpcRecord& X : World.Population)
		{
			for (const FNpcRecord& Y : World.Population)
			{
				if (!IsSimulatedNpc(X) || !IsSimulatedNpc(Y) || X.State.Home == Y.State.Home || X.GetAgeYears(World.Now) > 45 || Y.GetAgeYears(World.Now) > 45) { continue; }
				if (IsAllowedTarget(World, X.Identity.Id, Y.Identity.Id, EViolenceKind::Assault)) { A = X.Identity.Id; B = Y.Identity.Id; return true; }
			}
		}
		return false;
	}
}

// ---------------- Les taux du calcul, contre ceux du petit modele du cahier des charges ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimFightRatesTest, "VoxelSim.Crime.FightRates", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimFightRatesTest::RunTest(const FString&)
{
	struct FCase { const TCHAR* Name; EFightIntent Intent; EFightWeapon A, B; bool bSurprise; double Exchanges, Strong, Dead; };
	const FCase Cases[] =
	{
		{ TEXT("poings"), EFightIntent::Brawl, EFightWeapon::Fists, EFightWeapon::Fists, false, 2.2, 38, 0.01 },
		{ TEXT("baton"),  EFightIntent::Brawl, EFightWeapon::Stick, EFightWeapon::Stick, false, 2.1, 47, 0.5 },
		{ TEXT("outils"), EFightIntent::Brawl, EFightWeapon::Tool,  EFightWeapon::Tool,  false, 2.0, 58, 1.8 },
		{ TEXT("epee"),   EFightIntent::Brawl, EFightWeapon::Blade, EFightWeapon::Blade, false, 1.9, 68, 4 },
		{ TEXT("meurtre au couteau"), EFightIntent::Kill, EFightWeapon::Knife, EFightWeapon::Fists, true, 3.5, 72, 18 },
	};
	FCalculatedFight Fight;
	const FFightRules Rules;
	for (const FCase& C : Cases)
	{
		const FFightMeasure M = MeasureFights(Fight, Rules, C.Intent, C.A, C.B, C.bSurprise, 60000);
		AddInfo(FString::Printf(TEXT("%s : %.2f echanges (modele %.1f), blesse fort %.1f %% (modele %.0f), graves %.1f %%, tue sur place %.2f %% (modele, tout compris : %.2f) ; fuite %.0f, reddition %.0f, a terre %.0f, epuises %.1f"),
			C.Name, (double)M.Exchanges / M.Fights, C.Exchanges, 100.0 * M.StrongWounded / M.Fights, C.Strong, 100.0 * M.Grave / M.Fights, 100.0 * M.Killed / M.Fights, C.Dead,
			100.0 * M.Fled / M.Fights, 100.0 * M.Yielded / M.Fights, 100.0 * M.Down / M.Fights, 100.0 * M.Spent / M.Fights));
		TestTrue(FString::Printf(TEXT("%s : deux a quatre echanges"), C.Name), M.Exchanges >= 1.5 * M.Fights && M.Exchanges <= 4 * (int64)M.Fights);
		if (C.Intent == EFightIntent::Brawl) { TestEqual(FString::Printf(TEXT("%s : une rixe ne tue personne sur place"), C.Name), M.Killed, 0); }
		else { TestTrue(TEXT("tuer echoue le plus souvent"), M.Killed > 0 && 100 * M.Killed <= 30 * M.Fights); }
	}
	return true;
}

// ---------------- Montre ou non, le meme combat ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimFightSameTest, "VoxelSim.Crime.FightIsSame", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimFightSameTest::RunTest(const FString&)
{
	FCalculatedFight Resolver;
	const FFightRules Rules;
	int32 Different = 0;
	TSet<uint32> Shapes;
	for (uint32 Id = 1; Id <= 2000; ++Id)
	{
		FSimFight F;
		F.Id = Id;
		F.A.Value = 11;
		F.B.Value = 22;
		F.Intent = (uint8)(Id % 2 ? EFightIntent::Brawl : EFightIntent::Kill);
		F.WeaponA = (uint8)(Id % (uint32)EFightWeapon::Count);
		FSimFight Slow = F;
		Slow.StartMinute = 987654;                               // une autre heure : cela ne doit rien changer
		FFgtTestLog A, B;
		Resolver.Run(Rules, F, A);
		Resolver.StartFight(Rules, Slow, B);
		for (;;)                                                 // echange par echange, sauvegarde entre chaque
		{
			if (!Resolver.Step(Rules, Slow, B)) { break; }
			TArray<uint8> Bytes;
			{ FMemoryWriter W(Bytes, true); W << Slow; }
			FMemoryReader R(Bytes, true);
			FSimFight Back;
			R << Back;
			Slow = Back;
		}
		Different += A.Lines != B.Lines ? 1 : 0;
		if (A.Ends != 1 || B.Ends != 1) { AddError(TEXT("un combat finit une fois, et une seule")); return false; }
		Shapes.Add(GetTypeHash(A.Lines.Num() * 100 + (int32)F.End));
	}
	TestEqual(TEXT("aucun combat ne change quand il est montre"), Different, 0);
	TestTrue(TEXT("les combats ne se ressemblent pas tous"), Shapes.Num() > 8);
	return true;
}

// ---------------- Une plaie : travail, marche, lit, fin ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimInjuryLifeTest, "VoxelSim.Crime.InjuryLife", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimInjuryLifeTest::RunTest(const FString&)
{
	FSimWorld World;
	FgtTestWorld(World, 911);
	FNpcId A, B;
	if (!TestTrue(TEXT("deux adultes"), FgtTestPair(World, A, B))) { return false; }
	TestEqual(TEXT("indemne : il travaille"), InjuryWorkPerMille(World, A), 1000);
	TestTrue(TEXT("bras blesse"), AddInjury(World, A, EFightPart::Arm, EWoundSeverity::Strong, EFightWeapon::Knife));
	TestEqual(TEXT("bras blesse : 400"), InjuryWorkPerMille(World, A), 400);
	TestEqual(TEXT("mais il marche"), InjuryWalkPerMille(World, A), 1000);
	TestFalse(TEXT("et il est debout"), IsBedridden(World, A));
	AddInjury(World, A, EFightPart::Leg, EWoundSeverity::Grave, EFightWeapon::Tool);
	TestTrue(TEXT("jambe cassee : au lit"), IsBedridden(World, A));
	AddInjury(World, A, EFightPart::Torso, EWoundSeverity::Light, EFightWeapon::Fists);
	TestFalse(TEXT("une quatrieme egratignure ne compte pas"), AddInjury(World, A, EFightPart::Head, EWoundSeverity::Light, EFightWeapon::Fists));
	TestTrue(TEXT("une plaie plus grave chasse l'egratignure"), AddInjury(World, A, EFightPart::Head, EWoundSeverity::Strong, EFightWeapon::Fists));
	TestEqual(TEXT("trois au plus"), World.Injuries.Num(), 3);
	FString Error;
	TestTrue(TEXT("monde coherent"), CheckSimInvariants(World, Error));

	// Beaucoup de blesses graves : combien meurent, combien gardent une marque ? Et la sauvegarde au milieu.
	int32 Hurt = 0;
	for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= 16 && R.Identity.Id != A) { Hurt += AddInjury(World, R.Identity.Id, (EFightPart)(Hurt % 4), EWoundSeverity::Grave, EFightWeapon::Knife) ? 1 : 0; } }
	const int32 WoundedAt = (int32)(World.Now / 60);               // les plaies posees par l'essai datent de cette minute au plus tard
	AdvanceSimTo(World, World.Now + 30 * SimTime::Day);
	TArray<uint8> Bytes;
	{ FMemoryWriter W(Bytes, true); SerializeSimWorld(W, World); }
	FSimWorld Loaded;
	FgtTestWorld(Loaded, 911);
	{ FMemoryReader Reader(Bytes, true); TestTrue(TEXT("chargement"), SerializeSimWorld(Reader, Loaded)); }
	TestEqual(TEXT("les plaies sont sauvees"), Loaded.Injuries.Num(), World.Injuries.Num());
	AdvanceSimTo(World, World.Now + 60 * SimTime::Day);
	AdvanceSimTo(Loaded, World.Now);
	TestEqual(TEXT("meme empreinte soixante jours apres"), ComputeSimWorldFingerprint(Loaded), ComputeSimWorldFingerprint(World));
	TestTrue(FString::Printf(TEXT("monde coherent %s"), *Error), CheckSimInvariants(World, Error));
	// Le village continue de vivre : une bagarre peut faire une plaie NEUVE pendant ces quatre-vingt-dix jours. Seules les anciennes doivent etre finies.
	int32 StillOpen = 0;
	for (const FSimInjury& I : World.Injuries)
	{
		StillOpen += I.StartMinute <= WoundedAt ? 1 : 0;
		AddInfo(FString::Printf(TEXT("plaie ouverte : %u, gravite %d, ouverte %d jours apres le debut, finit dans %d jours"), I.Npc.Value, (int32)I.Severity, (I.StartMinute - WoundedAt) / 1440, (I.EndMinute - (int32)(World.Now / 60)) / 1440));
	}
	TestEqual(TEXT("plus aucune des plaies du debut"), StillOpen, 0);
	AddInfo(FString::Printf(TEXT("%d blesses graves ; %s"), Hurt, *DescribeInjuries(World)));
	TestTrue(TEXT("des morts, mais pas la moitie"), World.InjuryStats.DiedOfWounds > 0 && 2 * World.InjuryStats.DiedOfWounds < Hurt);
	TestTrue(TEXT("des marques"), World.InjuryStats.Marks > 0);
	return true;
}

// ---------------- Un combat dans le monde ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimFightWorldTest, "VoxelSim.Crime.FightInWorld", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimFightWorldTest::RunTest(const FString&)
{
	FSimWorld World;
	FgtTestWorld(World, 912);
	int32 Married = 0, Refused = 0;
	for (int32 i = 0; i < World.Population.Num(); ++i)
	{
		const FNpcRecord& R = World.Population[i];
		if (!IsSimulatedNpc(R) || !R.State.Spouse.IsValid()) { continue; }
		++Married;
		const FNpcId Me = R.Identity.Id, Spouse = R.State.Spouse;
		Refused += FightNow(World, Me, Spouse, FLocationId(), EFightIntent::Brawl, EFightWeapon::Fists, EFightWeapon::Fists, false) == EFightEnd::None ? 1 : 0;
	}
	TestTrue(TEXT("des couples"), Married > 0);
	TestEqual(TEXT("jamais entre conjoints"), Refused, Married);
	TestEqual(TEXT("aucune plaie"), World.Injuries.Num(), 0);

	for (int32 k = 0; k < 40; ++k)
	{
		FNpcId A, B;
		if (!FgtTestPair(World, A, B)) { break; }
		FightNow(World, A, B, FLocationId(), EFightIntent::Kill, EFightWeapon::Knife, EFightWeapon::Fists, true);
	}
	AddInfo(DescribeInjuries(World));
	TestTrue(TEXT("des morts sur place"), World.InjuryStats.KilledOnSpot > 0);
	TestEqual(TEXT("et personne ne le sait encore"), (int64)World.HiddenDeaths.Num(), World.InjuryStats.KilledOnSpot);
	FString Error;
	const bool bOk = CheckSimInvariants(World, Error);
	TestTrue(FString::Printf(TEXT("monde coherent %s"), *Error), bOk);
	return true;
}

// ---------------- Voler : les formules, les comptes, la verite fermee ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimSmallTheftTest, "VoxelSim.Crime.SmallTheftUnseen", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimSmallTheftTest::RunTest(const FString&)
{
	// Sur 400 kg : un rigoureux remarque 20 kg, un homme ordinaire 40, un negligent 60.
	TestTrue(TEXT("rigoureux, 20 kg"), TheftNoticed(20, 400, 100));
	TestFalse(TEXT("rigoureux, 19 kg"), TheftNoticed(19, 400, 100));
	TestTrue(TEXT("ordinaire, 40 kg"), TheftNoticed(40, 400, 0));
	TestFalse(TEXT("ordinaire, 39 kg"), TheftNoticed(39, 400, 0));
	TestTrue(TEXT("negligent, 60 kg"), TheftNoticed(60, 400, -100));
	TestFalse(TEXT("negligent, 59 kg"), TheftNoticed(59, 400, -100));
	const FTheftRules T;
	const int32 Calm = TheftMoral(T, 60, 60, 0, false, false);
	TestEqual(TEXT("la faim divise le frein par deux"), TheftMoral(T, 60, 60, 0, true, false), Calm / 2);
	TestEqual(TEXT("un enfant affame, par trois"), TheftMoral(T, 60, 60, 0, true, true), Calm / 3);
	TestEqual(TEXT("l'habitude use, 40 % au plus"), TheftMoral(T, 60, 60, 100, false, false), Calm * 600 / 1000);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimTheftMovesTest, "VoxelSim.Crime.TheftMovesNothingLost", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimTheftMovesTest::RunTest(const FString&)
{
	FSimWorld World;
	FgtTestWorld(World, 913);
	const int64 Money = MoneyWithoutMint(World);
	FString Error;
	int32 Done = 0, Debts = 0;
	for (int32 i = 0; i < World.Population.Num() && Done < 60; ++i)
	{
		const FNpcRecord& R = World.Population[i];
		if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 16) { continue; }
		const FNpcId Me = R.Identity.Id;
		const FLocationId Mine = R.State.Home;
		const FLocationId Other = World.Locations[(i * 7) % World.Locations.Num()].Id;
		FSimLocation* Victim = SimStock::Find(World, Other);
		if (Other == Mine || Victim->Kind != ELocationKind::House) { continue; }
		if (Done % 5 == 0) { FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall); PayMoney(*Victim, *Hall, FMath::Max<int64>(0, Victim->Money)); ++Debts; }   // une bourse vide : il n'y a pas d'argent a prendre
		const int64 Before = Victim->Money;
		ExecuteStealEnd(World, Me, Other, false);
		const int64 After = SimStock::Find(World, Other)->Money;
		if (Before <= 0) { TestEqual(TEXT("une bourse vide ne se vole pas"), After, Before); }
		++Done;
		if (!CheckSimInvariants(World, Error)) { AddError(Error); return false; }
	}
	TestTrue(TEXT("des vols"), World.TheftStats.Done > 0 && Debts > 0);
	TestEqual(TEXT("pas un denier cree ni perdu"), MoneyWithoutMint(World), Money);
	AddInfo(DescribeTheft(World));

	// Saccager, bruler : le compteur de chaque marchandise reste exact, et l'argent survit au feu.
	FNpcId A, B;
	if (!TestTrue(TEXT("deux adultes"), FgtTestPair(World, A, B))) { return false; }
	for (int32 k = 0; k < 12; ++k) { AdvanceSimTo(World, World.Now + SimTime::Day); ExecuteSabotage(World, A, B); }
	const FLocationId House = World.FindNpc(B)->State.Home;
	const int64 Purse = SimStock::Find(World, House)->Money;
	TestTrue(TEXT("le feu prend"), StartFire(World, House, true));
	TestFalse(TEXT("une maison brulee ne brule pas deux fois"), StartFire(World, House, true));
	TestEqual(TEXT("l'argent survit"), SimStock::Find(World, House)->Money, Purse);
	TestTrue(TEXT("les betes sont comptees"), MoneyWithoutMint(World) == Money);
	AddInfo(DescribeFires(World));
	if (const FSimBurntHouse* H = FindBurntHouse(World, House); TestNotNull(TEXT("maison inutilisable"), H))
	{
		for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.State.Home == House) { TestEqual(TEXT("il loge chez son hote"), EffectiveHome(World, R).Value, H->Host.Value); } }
	}
	if (!CheckSimInvariants(World, Error)) { AddError(Error); return false; }
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimTruthLockedTest, "VoxelSim.Crime.TruthIsLocked", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimTruthLockedTest::RunTest(const FString&)
{
	const FString Root = FPaths::Combine(FPaths::ProjectDir(), TEXT("Source"));
	TArray<FString> Files;
	IFileManager::Get().FindFilesRecursive(Files, *Root, TEXT("*.*"), true, false);
	const TArray<FString> Allowed = { TEXT("SimCrimeTruth.cpp"), TEXT("SimTheft.cpp"), TEXT("SimPlot.cpp"), TEXT("SimFraud.cpp"), TEXT("SimDisaster.cpp"), TEXT("NpcCrimeCommands.cpp") };   // l'acte et la sauvegarde ; les essais sont dans Test/
	int32 Seen = 0;
	for (const FString& F : Files)
	{
		if (!F.EndsWith(TEXT(".cpp")) && !F.EndsWith(TEXT(".h"))) { continue; }
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *F) || !Text.Contains(TEXT("#include \"Sim/SimCrimeTruth.h\""))) { continue; }
		++Seen;
		if (!F.Contains(TEXT("/Test/")) && !Allowed.Contains(FPaths::GetCleanFilename(F))) { AddError(FString::Printf(TEXT("%s lit la verite des crimes"), *F)); }
	}
	TestTrue(TEXT("l'essai a bien lu les sources"), Seen >= 2);
	return true;
}

// ---------------- Affame et sans secours : il vole avant de manger ses semences ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimHungryStealTest, "VoxelSim.Crime.HungryStealBeforeSeeds", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimHungryStealTest::RunTest(const FString&)
{
	FSimWorld World;
	FgtTestWorld(World, 914);
	World.Economy.AlmsFromPerMille = MAX_int32;
	World.Bond.bServices = false;
	World.Lord.bEnabled = false;                                   // phase 10C : ni aumone du seigneur
	const FLocationId HomeId = World.Parcels[0].Home;
	FSimLocation& Home = *SimStock::Find(World, HomeId);
	const FHomeFood Food = CountHomeFood(World, Home);
	for (int32 c = 1; c < (int32)ECrop::Count; ++c) { SimStock::Destroy(World, Home, World.Eco.Crop[c], Food.FreeKg[c]); }
	for (const FGoodIndex Good : World.Eco.Foods) { SimStock::Destroy(World, Home, Good, MAX_int32); }
	World.Market.Debt.AskHomes = 0;                                // ni pret de voisin, ni troc, ni journee payee : vraiment sans secours
	World.Market.bBarter = false;
	World.Market.bHire = false;
	World.Economy.CreditKgPerMouth = 0;                            // phase 10B : une bourse ne descend plus sous zero, c'est le credit qui se ferme
	PayMoney(Home, *SimStock::Find(World, World.Eco.Hall), FMath::Max<int64>(0, Home.Money));
	AdvanceSimTo(World, World.Now + 40 * SimTime::Day);
	AddInfo(DescribeTheft(World));
	TestTrue(TEXT("la faim fait voler"), World.TheftStats.ByHunger > 0);
	FString Error;
	const bool bOk = CheckSimInvariants(World, Error);
	TestTrue(FString::Printf(TEXT("monde coherent %s"), *Error), bOk);
	return true;
}

#endif
