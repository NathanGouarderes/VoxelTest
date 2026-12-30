#include "Misc/AutomationTest.h"
#include "Sim/SimWorld.h"
#include "Sim/SimConflict.h"
#include "Sim/SimCrimeTruth.h"
#include "Sim/SimDailyLife.h"
#include "Sim/SimEconomy.h"
#include "Sim/SimEmotion.h"
#include "Sim/SimInjury.h"
#include "Sim/SimJustice.h"
#include "Sim/SimOutlaw.h"
#include "Sim/SimPlayerCrime.h"
#include "Sim/SimPlayers.h"
#include "Sim/SimPlot.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

#if WITH_DEV_AUTOMATION_TESTS

// Phase 9C : hors du village, et les joueurs. Noms prefixes "OutTest".
namespace
{
	void OutTestWorld(FSimWorld& World, uint64 Seed, uint32 Homes = 60)
	{
		FPopulationGenParams P;
		P.WorldSeed = Seed;
		P.TownId = 9;
		P.Culture.Value = 1;
		P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
		FSimWorldConfig Config;
		Config.Catalog = LoadDefaultSimCatalog();
		Config.DailyLife.bUseUtility = true;
		CreateSimWorld(World, P, FSimRules(), Homes, Config);
		EnableDailyLife(World);
	}

	TArray<FNpcId> OutTestAdults(const FSimWorld& World, int32 Count)
	{
		TArray<FNpcId> Out;
		TSet<uint32> Homes;
		for (const FNpcRecord& R : World.Population)
		{
			const int32 Age = IsSimulatedNpc(R) ? R.GetAgeYears(World.Now) : 0;
			const FNpcId Id = R.Identity.Id;
			if (Age < 20 || Age > 50 || Homes.Contains(R.State.Home.Value) || World.Offices.ContainsByPredicate([Id](const FSimOffice& O) { return O.Npc == Id; })) { continue; }
			Homes.Add(R.State.Home.Value);
			Out.Add(Id);
			if (Out.Num() == Count) { break; }
		}
		return Out;
	}

	FNpcId OutTestPlayer(FSimWorld& World, uint32 Which)
	{
		const FNpcId Id = RegisterPlayerCharacter(World, FGuid(1, 2, 3, Which), ENpcSex::Male);
		SetPlayerPresence(World, Id, true, FIntVector::ZeroValue);
		return Id;
	}

	bool OutTestCoherent(FAutomationTestBase& T, const FSimWorld& World, const TCHAR* When)
	{
		FString Error;
		const bool bOk = CheckSimInvariants(World, Error);
		return T.TestTrue(FString::Printf(TEXT("%s : monde coherent %s"), When, *Error), bOk);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimBanishTest, "VoxelSim.Outlaw.StayOrLeave", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimBanishTest::RunTest(const FString&)
{
	FOutlawStats Sum;
	int32 Alive = 0, All = 0;
	for (uint64 Seed = 1100; Seed < 1103; ++Seed)
	{
		FSimWorld World;
		OutTestWorld(World, Seed);
		AdvanceSimTo(World, World.Now + 3 * SimTime::Day);
		const int64 Money = MoneyWithoutMint(World);
		const TArray<FNpcId> P = OutTestAdults(World, 10);
		for (const FNpcId Id : P) { TestTrue(TEXT("banni"), BanishNpc(World, Id, false)); TestFalse(TEXT("une seule fois"), BanishNpc(World, Id, false)); }
		OutTestCoherent(*this, World, TEXT("juste apres"));
		for (const FSimOutlaw& O : World.Outlaws)
		{
			const FNpcRecord& R = *World.FindNpc(O.Npc);
			TestTrue(TEXT("parti : hors du monde et vivant ; reste : au camp"), R.State.bAlive && R.State.bPresent == O.Camp.IsValid() && (!O.Camp.IsValid() || R.State.Home == O.Camp));
			if (!O.Camp.IsValid()) { continue; }
			const FIntVector D = FindLocation(World, O.Camp)->PositionMeters - FindLocation(World, World.Eco.Hall)->PositionMeters;
			const int64 D2 = (int64)D.X * D.X + (int64)D.Y * D.Y;
			TestTrue(TEXT("le camp est entre 300 et 1500 m"), D2 >= 300 * 300 && D2 <= 1500 * 1500);
		}
		for (int32 m = 0; m < 6; ++m) { AdvanceSimTo(World, World.Now + 30 * SimTime::Day); OutTestCoherent(*this, World, TEXT("chaque mois")); }
		TestEqual(TEXT("l'argent, avec celui des absents, ne bouge pas"), MoneyWithoutMint(World), Money);
		for (const FNpcId Id : P) { ++All; Alive += World.FindNpc(Id)->State.bAlive ? 1 : 0; }
		Sum.Stayed += World.OutlawStats.Stayed;
		Sum.Left += World.OutlawStats.Left;
		AddInfo(DescribeOutlaws(World));
	}
	AddInfo(FString::Printf(TEXT("%d bannis, %d encore vivants six mois apres"), All, Alive));
	TestTrue(TEXT("les uns restent, les autres partent"), Sum.Stayed > 0 && Sum.Left > 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimCrimeSaveTest, "VoxelSim.Outlaw.SaveLoadInTheMiddle", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimCrimeSaveTest::RunTest(const FString&)
{
	// Un projet, une plaie, une enquete, une peine, un camp, un joueur somme : tout est en cours quand on sauvegarde.
	FSimWorld World;
	OutTestWorld(World, 1110);
	World.Conflict.Plot.TavernBlowsPerMillion = 20000;
	AdvanceSimTo(World, World.Now + 90 * SimTime::Day);
	TArray<FNpcId> P = OutTestAdults(World, 12);
	if (!TestTrue(TEXT("douze adultes"), P.Num() == 12)) { return false; }
	// La cible doit etre permise : ni un proche, ni son conjoint. On prend la premiere qui l'est.
	for (int32 k = 1; k < P.Num(); ++k) { if (IsAllowedTarget(World, P[0], P[k], EViolenceKind::Kill)) { P.Swap(1, k); break; } }
	const FNpcId Player = OutTestPlayer(World, 1);
	const int32 Today = (int32)(World.Now / SimTime::Day);
	AddGrievance(World, P[0], P[1], EGrievanceCause::KinKilled, 1000);
	TestTrue(TEXT("le projet commence"), StartPlot(World, P[0], P[1], (uint8)EGrievanceCause::KinKilled));
	AddInjury(World, P[2], EFightPart::Leg, EWoundSeverity::Grave, EFightWeapon::Knife);
	const uint32 Case = OpenCase(World, EFactType::Struck, P[2], P[2], FLocationId(), FIntPoint(100000, 100000), Today, 0, false);
	HoldNpc(World, P[3], ESentence::Jail, 60, 0);
	for (int32 k = 4; k < 12; ++k) { BanishNpc(World, P[k], false); }
	SummonPlayer(World, Player, *FindCase(World, Case));
	PlayerTakes(World, Player, World.FindNpc(P[1])->State.Home);
	TestTrue(TEXT("tout est en cours"), World.Plots.Num() > 0 && World.Injuries.Num() > 0 && World.Cases.Num() > 0 && World.Sentences.Num() > 0 && World.Outlaws.Num() > 0 && World.PlayerLaw.Num() == 1);
	TArray<uint8> Bytes;
	{ FMemoryWriter Ar(Bytes, true); SerializeSimWorld(Ar, World); }
	FSimWorld Other;
	OutTestWorld(Other, 1110);
	Other.Conflict = World.Conflict;
	{ FMemoryReader Ar(Bytes, true); TestTrue(TEXT("relu"), SerializeSimWorld(Ar, Other)); }
	TestTrue(TEXT("meme empreinte a la relecture"), ComputeSimWorldFingerprint(World) == ComputeSimWorldFingerprint(Other));
	OutTestCoherent(*this, Other, TEXT("relu"));
	AdvanceSimTo(World, World.Now + SimTime::Year);
	AdvanceSimTo(Other, Other.Now + SimTime::Year);
	TestTrue(TEXT("meme empreinte un an apres"), ComputeSimWorldFingerprint(World) == ComputeSimWorldFingerprint(Other));
	OutTestCoherent(*this, World, TEXT("un an apres"));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimPlayerPunchTest, "VoxelSim.Outlaw.PlayerPunch", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimPlayerPunchTest::RunTest(const FString&)
{
	const FPlayerRules Rules;
	TestTrue(TEXT("la table des energies"), StrikeSeverity(Rules, 0) == EWoundSeverity::None && StrikeSeverity(Rules, 2000) == EWoundSeverity::Light && StrikeSeverity(Rules, 60000) == EWoundSeverity::Strong && StrikeSeverity(Rules, 400000) == EWoundSeverity::Grave);
	FSimWorld World;
	OutTestWorld(World, 1120);
	AdvanceSimTo(World, World.Now + 2 * SimTime::Day + 5 * 3600);
	const FNpcId Player = OutTestPlayer(World, 1);
	int32 Children = 0;
	for (const FNpcRecord& R : World.Population)
	{
		if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) >= 16) { continue; }
		++Children;
		if (PlayerStrikes(World, Player, R.Identity.Id, EFightPart::Torso, EWoundSeverity::Grave, FIntPoint::ZeroValue) != EPlayerStrike::Nothing) { AddError(TEXT("un enfant a ete touche")); }
	}
	TestTrue(TEXT("des enfants, et aucune plaie"), Children > 10 && World.Injuries.Num() == 0);
	int32 Answers[5] = {};
	for (const FNpcId Id : OutTestAdults(World, 30))
	{
		const EPlayerStrike A = PlayerStrikes(World, Player, Id, EFightPart::Torso, EWoundSeverity::Light, NpcPositionMeters(World, *World.FindNpc(Id), World.Now));
		++Answers[(int32)A];
		TestTrue(TEXT("blesse, et il sait par qui"), A != EPlayerStrike::Nothing && World.Injuries.ContainsByPredicate([Id](const FSimInjury& I) { return I.Npc == Id; }) && FindFact(World, Id, EFactType::Struck, Player, Id.Value));
	}
	AddInfo(FString::Printf(TEXT("30 coups : %d s'enfuient, %d appellent, %d se defendent, %d a terre ; %d plaintes"), Answers[1], Answers[2], Answers[3], Answers[4], World.Cases.Num()));
	TestTrue(TEXT("tous ne repondent pas pareil"), (Answers[1] > 0) + (Answers[2] > 0) + (Answers[3] > 0) >= 2);
	OutTestCoherent(*this, World, TEXT("apres les coups"));
	World.Players.bEnabled = false;
	TestTrue(TEXT("coupe : rien"), PlayerStrikes(World, Player, OutTestAdults(World, 1)[0], EFightPart::Torso, EWoundSeverity::Light, FIntPoint::ZeroValue) == EPlayerStrike::Nothing);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimPlayerLawTest, "VoxelSim.Outlaw.PlayerLaw", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimPlayerLawTest::RunTest(const FString&)
{
	FSimWorld World;
	OutTestWorld(World, 1130);
	AdvanceSimTo(World, World.Now + 2 * SimTime::Day);
	const int32 Today = (int32)(World.Now / SimTime::Day);
	const int64 Money = MoneyWithoutMint(World);
	const TArray<FNpcId> P = OutTestAdults(World, 12);
	if (!TestTrue(TEXT("douze adultes"), P.Num() == 12)) { return false; }

	// 1) Deux habitants l'ont vu : condamne par la meme preuve qu'un autre. Somme, jamais enferme.
	const FNpcId A = OutTestPlayer(World, 1);
	auto Seen = [&](FNpcId Victim, FNpcId Author, FNpcId W1, FNpcId W2)
	{
		for (const FNpcId W : { W1, W2 })
		{
			DriftValue(World, W, ESimValue::Honour, 100);
			DriftValue(World, W, ESimValue::Faith, 100);
			World.FindNpc(W)->Identity.Personality[(int32)EPersonalityAxis::Courage] = 100;
			WitnessFact(World, W, EFactType::Killed, Author, Victim.Value, 1000);
		}
		const uint32 Id = OpenCase(World, EFactType::Killed, Victim, Victim, FLocationId(), FIntPoint(100000, 100000), (int32)(World.Now / SimTime::Day), 0, true);
		if (FSimCase* C = World.Cases.FindByPredicate([Id](const FSimCase& X) { return X.Id == Id; })) { C->ToAsk = { W1, W2 }; }
		return Id;
	};
	const uint32 First = Seen(P[0], A, P[1], P[2]);
	AdvanceSimTo(World, World.Now + 5 * SimTime::Day);
	const FSimPlayerLaw* L = FindPlayerLaw(World, A);
	if (!TestTrue(TEXT("somme"), L && L->State == (uint8)EPlayerLaw::Summoned && L->Case == First && L->Fine > 0)) { AddInfo(FormatCase(World, First)); return false; }
	TestTrue(TEXT("jamais enferme, meme pour un meurtre ; vivant"), FindHeld(World, A) == nullptr && World.FindNpc(A)->State.bAlive);
	TestFalse(TEXT("il ne peut pas payer ce qu'il n'a pas"), PlayerAnswers(World, A, EPlayerAnswer::Pay));
	TestTrue(TEXT("il refuse"), PlayerAnswers(World, A, EPlayerAnswer::Refuse) && FindPlayerLaw(World, A)->State == (uint8)EPlayerLaw::Outlaw);
	TestTrue(TEXT("le prevot le sait"), FindFact(World, FindOffice(World, EOffice::Provost), EFactType::Outlaw, A) != nullptr);
	FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);   // de quoi payer, pris a la halle : l'argent reste constant
	const int64 Fine = FindPlayerLaw(World, A)->Fine;
	Hall->Money -= Fine;
	World.FindNpc(A)->State.Money += Fine;
	TestTrue(TEXT("il paie et rentre dans le droit"), PlayerAnswers(World, A, EPlayerAnswer::Pay) && FindPlayerLaw(World, A) == nullptr);
	TestEqual(TEXT("argent constant"), MoneyWithoutMint(World), Money);

	// 2) Le cachot : servi, il est quitte ; quitte avant, hors-la-loi.
	SummonPlayer(World, A, *FindCase(World, First));
	TestTrue(TEXT("il se rend"), PlayerAnswers(World, A, EPlayerAnswer::Surrender));
	PlayerLeavesJail(World, A, true);
	TestTrue(TEXT("quitte"), FindPlayerLaw(World, A) == nullptr);
	SummonPlayer(World, A, *FindCase(World, First));
	PlayerAnswers(World, A, EPlayerAnswer::Surrender);
	PlayerLeavesJail(World, A, false);
	TestTrue(TEXT("evade : hors-la-loi"), FindPlayerLaw(World, A) && FindPlayerLaw(World, A)->State == (uint8)EPlayerLaw::Outlaw);

	// 3) Cinq joueurs menteurs accusent le meme innocent : personne n'est condamne sur leur seule parole.
	const uint32 Second = OpenCase(World, EFactType::Struck, P[4], P[4], FLocationId(), FIntPoint(100000, 100000), Today, 0, false);
	if (FSimCase* C = World.Cases.FindByPredicate([Second](const FSimCase& X) { return X.Id == Second; })) { C->ToAsk.Reset(); }
	int32 Heard = 0;
	for (uint32 k = 10; k < 15; ++k) { Heard += PlayerTestifies(World, OutTestPlayer(World, k), Second, P[5]) ? 1 : 0; }
	TestFalse(TEXT("une seule deposition par joueur"), PlayerTestifies(World, OutTestPlayer(World, 10), Second, P[5]));
	const FSimCase* C = FindCase(World, Second);
	const FSimSuspect* X = C ? C->Suspects.FindByPredicate([&](const FSimSuspect& S) { return S.Npc == P[5]; }) : nullptr;
	TestTrue(TEXT("cinq depositions, un seul temoin compte"), Heard == 5 && X && X->Direct <= 1 && !IsProven(X->Direct, false));

	// 4) Deux habitants prouvent que c'etait un autre : le joueur qui avait menti est somme a son tour.
	const FNpcId Liar = OutTestPlayer(World, 20);
	const uint32 Third = Seen(P[6], P[7], P[8], P[9]);
	TestTrue(TEXT("il accuse un innocent"), PlayerTestifies(World, Liar, Third, P[10]));
	AdvanceSimTo(World, World.Now + 6 * SimTime::Day);
	const FSimPlayerLaw* Caught = FindPlayerLaw(World, Liar);
	TestTrue(TEXT("faux temoignage"), Caught && Caught->Fact == (uint8)EFactType::FalseWitness);
	if (!Caught) { AddInfo(FormatCase(World, Third)); }
	OutTestCoherent(*this, World, TEXT("a la fin"));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimPlayerTheftTest, "VoxelSim.Outlaw.PlayerTakesAndReturns", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimPlayerTheftTest::RunTest(const FString&)
{
	FSimWorld World;
	OutTestWorld(World, 1140);
	AdvanceSimTo(World, World.Now + 2 * SimTime::Day + 5 * 3600);
	const FNpcId Player = OutTestPlayer(World, 1);
	const int64 Money = MoneyWithoutMint(World);
	int32 Taken = 0, Given = 0, Houses = 0;
	TArray<FLocationId> Homes;
	for (const FSimLocation& L : World.Locations) { if (L.Kind == ELocationKind::House && L.Mouths > 0 && Homes.Num() < 20) { Homes.Add(L.Id); } }
	for (const FLocationId H : Homes) { const int32 Got = PlayerTakes(World, Player, H); Taken += Got; Houses += Got > 0 ? 1 : 0; }
	OutTestCoherent(*this, World, TEXT("le sac plein"));
	TestEqual(TEXT("argent constant"), MoneyWithoutMint(World), Money);
	TestTrue(TEXT("il a pris, et la verite le note"), Taken > 0 && FCrimeTruth::Rows(World).ContainsByPredicate([Player](const FSimCrime& C) { return C.Author == Player; }));
	for (const FLocationId H : Homes) { Given += PlayerReturns(World, Player, H); }
	TestEqual(TEXT("tout est rendu"), Given, Taken);
	TestTrue(TEXT("le sac est vide"), World.PlayerGoods.Num() == 0 && World.FindNpc(Player)->State.Money == 0);
	OutTestCoherent(*this, World, TEXT("rendu"));
	AddInfo(FString::Printf(TEXT("%d prises dans %d maisons sur %d, %d rendues"), Taken, Houses, Homes.Num(), Given));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimFeudTest, "VoxelSim.Outlaw.FeudsEnd", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimFeudTest::RunTest(const FString&)
{
	// Vingt villages : une famille croit savoir qui a tue l'un des siens. Combien de morts cette mort provoque-t-elle ?
	int32 Started = 0, Revenge = 0, Others = 0, Worst = 0;
	for (uint64 Seed = 1200; Seed < 1220; ++Seed)
	{
		FSimWorld World;
		OutTestWorld(World, Seed, 30);
		AdvanceSimTo(World, World.Now + SimTime::Day);
		const TArray<FNpcId> P = OutTestAdults(World, 2);
		if (P.Num() < 2) { continue; }
		KillNpc(World, P[0], EChronicleType::Killing);
		BlameForDeath(World, P[0], P[1]);
		++Started;
		AdvanceSimTo(World, World.Now + 3 * SimTime::Year);
		int32 Here = 0;
		for (const FSimCrime& C : FCrimeTruth::Rows(World))
		{
			if (C.Kind != (uint8)ECrimeKind::Murder || World.FindNpc(C.Victim)->State.bAlive) { continue; }
			if (C.Cause == (uint8)EGrievanceCause::KinKilled) { ++Here; } else { ++Others; }
		}
		Revenge += Here;
		Worst = FMath::Max(Worst, Here);
	}
	const double PerDeath = Started + Others > 0 ? (double)Revenge / (Started + Others + Revenge) : 0.0;   // vengeances par mort violente, vengeances comprises
	AddInfo(FString::Printf(TEXT("%d morts de depart, %d autres meurtres, %d vengeances (au plus %d dans un village) : p = %.2f"), Started, Others, Revenge, Worst, PerDeath));
	TestTrue(TEXT("p au plus 0,5 : la vengeance s'eteint"), PerDeath <= 0.5);
	return true;
}

#endif
