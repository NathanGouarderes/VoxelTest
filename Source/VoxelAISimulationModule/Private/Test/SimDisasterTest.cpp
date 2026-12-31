#include "Misc/AutomationTest.h"
#include "Sim/SimCalendar.h"
#include "Async/ParallelFor.h"
#include "HAL/PlatformTime.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Sim/SimWorld.h"
#include "Sim/SimDailyLife.h"
#include "Sim/SimInjury.h"
#include "Sim/SimCrimeTruth.h"
#include "Sim/SimTown.h"
#include "Sim/SimGather.h"

#if WITH_DEV_AUTOMATION_TESTS

// Phase 12A : le danger. Noms prefixes "DisTest".
namespace
{
	void DisTestWorld(FSimWorld& World, uint64 Seed, int32 Households, bool bOn = true)
	{
		FPopulationGenParams P;
		P.WorldSeed = Seed; P.TownId = 12; P.Culture.Value = 1; P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
		FSimWorldConfig Config;
		Config.Catalog = LoadDefaultSimCatalog();
		Config.DailyLife.bUseUtility = true;
		Config.TownSeeds = MakeTestTowns(Seed, FIntPoint(Config.Town.OriginMeters.X, Config.Town.OriginMeters.Y), 8);
		Config.Realm.bCourts = false;                              // ces essais parlent du village
		Config.Disaster.bEnabled = bOn;
		CreateSimWorld(World, P, FSimRules(), Households, Config);
		EnableDailyLife(World);
	}
	void DisTestDays(FSimWorld& World, int32 Days) { AdvanceSimTo(World, World.Now + (FSimTime)Days * SimTime::Day); }
	void DisTestHour(FSimWorld& World, int32 Hour) { AdvanceSimTo(World, NextTimeOfDay(World.Now, Hour * SimTime::Hour)); }
	void DisTestSave(const FSimWorld& World, TArray<uint8>& Out) { Out.Reset(); FMemoryWriter W(Out, true); SerializeSimWorld(W, const_cast<FSimWorld&>(World)); }
	bool DisTestOk(FAutomationTestBase& T, const FSimWorld& World, const TCHAR* When)
	{
		FString Error;
		const bool bOk = CheckSimInvariants(World, Error);
		return T.TestTrue(FString::Printf(TEXT("%s : monde coherent %s"), When, *Error), bOk);
	}
	FIntVector DisTestMiddle(const FSimWorld& World)
	{
		int64 X = 0, Y = 0, Z = 0, N = 0;
		for (const FSimLocation& L : World.Locations) { if (L.Kind == ELocationKind::House && L.Mouths > 0) { X += L.PositionMeters.X; Y += L.PositionMeters.Y; Z += L.PositionMeters.Z; ++N; } }
		return FIntVector((int32)(X / N), (int32)(Y / N), (int32)(Z / N));
	}
	FSimAttack DisTestAttack(FIntVector Meters, int32 RadiusM, FNpcId Author = FNpcId(), int32 Energy = 0)
	{
		FSimAttack A;
		A.CenterCm = FInt64Vector((int64)Meters.X * 100, (int64)Meters.Y * 100, (int64)Meters.Z * 100 + 100);
		A.RadiusCm = RadiusM * 100;
		A.Author = Author;
		A.Energy = Energy;
		return A;
	}
	int32 DisTestAlive(const FSimWorld& World) { int32 N = 0; for (const FNpcRecord& R : World.Population) { N += IsSimulatedNpc(R) ? 1 : 0; } return N; }
}

#define DIS_TEST(Class, Name) IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "VoxelSim.Disaster." Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

DIS_TEST(FDisTestTable, "AttackTable")
bool FDisTestTable::RunTest(const FString&)
{
	const FDisasterRules X;
	TestEqual(TEXT("au centre : mort"), AttackRow(X, 0, 1000), 0);
	TestEqual(TEXT("au bord : mort"), AttackRow(X, 1000, 1000), 0);
	TestEqual(TEXT("1,5 rayon : grave"), AttackRow(X, 1500, 1000), 1);
	TestEqual(TEXT("3 rayons : legere ou forte"), AttackRow(X, 3000, 1000), 2);
	TestEqual(TEXT("au-dela : rien"), AttackRow(X, 3001, 1000), 3);
	TestEqual(TEXT("un trou de 5 km ne deborde pas"), AttackRow(X, 499999, 500000), 0);
	// La survie sous les gravats, sur tous les tirages possibles : exactement la courbe du document.
	int32 At[4] = {};
	const int32 Hours[4] = { 6, 24, 48, 72 }, Wanted[4] = { 7000, 4500, 2000, 500 };
	for (int32 d = 0; d < 10000; ++d) { for (int32 k = 0; k < 4; ++k) { At[k] += BuriedMinutes(d, false) >= Hours[k] * 60 ? 1 : 0; } }
	for (int32 k = 0; k < 4; ++k) { TestTrue(FString::Printf(TEXT("a %d h : %d pour dix mille, attendu %d"), Hours[k], At[k], Wanted[k]), FMath::Abs(At[k] - Wanted[k]) <= 20); }
	TestTrue(TEXT("un blesse grave tient moins longtemps"), BuriedMinutes(5000, true) < BuriedMinutes(5000, false));
	return true;
}

DIS_TEST(FDisTestOff, "OffIsPhase11")
bool FDisTestOff::RunTest(const FString&)
{
	// 1) Sans danger, allumee ou coupee : le meme monde, a l'octet pres. 2) Coupee, une attaque n'est qu'un trou dans la terre.
	FSimWorld On, Off, Crater;
	DisTestWorld(On, 7001, 60, true);
	DisTestWorld(Off, 7001, 60, false);
	DisTestWorld(Crater, 7001, 60, false);
	for (FSimWorld* W : { &On, &Off, &Crater }) { DisTestDays(*W, 60); }
	TArray<uint8> A, B, C;
	DisTestSave(On, A); DisTestSave(Off, B);
	TestTrue(TEXT("sans danger, rien ne change"), A == B);
	const FSimAttack Hit = DisTestAttack(DisTestMiddle(Off), 12);
	const FAttackResult R = ApplyAttack(Off, Hit);
	ApplyCrater(Crater, Hit.CenterCm, Hit.RadiusCm);
	TestEqual(TEXT("coupee : personne n'est touche"), R.Dead + R.Buried + R.Buildings, 0);
	DisTestDays(Off, 40); DisTestDays(Crater, 40);
	DisTestSave(Off, B); DisTestSave(Crater, C);
	TestTrue(TEXT("coupee : le meme trou qu'en phase 11"), B == C);
	return true;
}

DIS_TEST(FDisTestWho, "WhoIsHit")
bool FDisTestWho::RunTest(const FString&)
{
	// L'ordre de grandeur du document : 10 m tue une personne, 30 m une dizaine, 100 m une centaine.
	// Le centre du village est plus serre que la moyenne : on tire aussi au hasard dans les 24 ha.
	for (const int32 Radius : { 10, 30, 100 })
	{
		int32 AnyDead = 0;
		int32 Dead = 0, Hurt = 0, Buried = 0, People = 0, Homes = 0;
		for (uint64 Seed = 1; Seed <= 3; ++Seed)
		{
			FSimWorld World;
			DisTestWorld(World, 7100 + Seed, 143);
			DisTestDays(World, 10);
			DisTestHour(World, 11);
			People += DisTestAlive(World);
			const FAttackResult R = ApplyAttack(World, DisTestAttack(DisTestMiddle(World), Radius));
			Dead += R.Dead; Hurt += R.Grave + R.Strong + R.Light; Buried += R.Buried; Homes += R.Homes;
			PumpReactions(World);
			DisTestOk(*this, World, TEXT("apres"));
			for (int32 k = 0; k < 4; ++k)
			{
				FSimWorld Any;
				DisTestWorld(Any, 7100 + Seed, 143);
				DisTestDays(Any, 10);
				DisTestHour(Any, 11);
				FSimRandom Rng(SimSeed::Combine(7100 + Seed, (uint64)k));
				const FIntVector M = DisTestMiddle(Any);
				const int32 X = M.X + (int32)Rng.RangeInt(-245, 245), Y = M.Y + (int32)Rng.RangeInt(-245, 245);
				const FSimLandCell* C = Any.Land.IsValid() ? Any.Land->Find(SimLand::CellOfMeters(X, Y)) : nullptr;
				AnyDead += ApplyAttack(Any, DisTestAttack(FIntVector(X, Y, C ? C->AltitudeM : M.Z), Radius)).Dead;
			}
		}
		AddInfo(FString::Printf(TEXT("%d m, tire au hasard dans 24 ha : %.1f morts en moyenne"), Radius, AnyDead / 12.0));
		AddInfo(FString::Printf(TEXT("%d m : par village de %d personnes, %d morts, %d blesses, %d ensevelis, %d foyers sans toit"), Radius, People / 3, Dead / 3, Hurt / 3, Buried / 3, Homes / 3));
		if (Radius == 100) { TestTrue(TEXT("100 m : des dizaines de morts"), Dead / 3 >= 30); }
	}
	return true;
}

DIS_TEST(FDisTestChild, "ChildBodyHasNoWound")
bool FDisTestChild::RunTest(const FString&)
{
	FSimWorld World;
	DisTestWorld(World, 7201, 143);
	DisTestDays(World, 5);
	DisTestHour(World, 22);
	const FIntVector M = DisTestMiddle(World);
	FNpcId Author;
	for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= 30) { Author = R.Identity.Id; break; } }
	for (int32 k = 0; k < 6; ++k) { ApplyAttack(World, DisTestAttack(FIntVector(M.X + (k % 3 - 1) * 60, M.Y + (k / 3) * 60, M.Z), 25, Author, 3000)); }
	int32 Children = 0;
	for (const FSimBody& B : World.Bodies)
	{
		const FNpcRecord* R = World.FindNpc(B.Npc);
		TestFalse(TEXT("un corps n'a aucune blessure"), World.Injuries.ContainsByPredicate([&B](const FSimInjury& I) { return I.Npc == B.Npc; }));
		if (R->GetAgeYears(R->State.DeathTime) < 16)
		{
			++Children;
			TestTrue(TEXT("il est couvert dans la journee"), B.CoveredMinute - B.Minute <= 24 * 60);
		}
	}
	TestTrue(TEXT("l'essai a bien vu ce cas"), Children > 0);
	// Personne ne VISE un enfant : la porte des violences dit toujours non, et personne n'en accuse un.
	for (const FNpcRecord& R : World.Population)
	{
		if (!IsSimulatedNpc(R)) { continue; }
		if (R.GetAgeYears(World.Now) < 16) { for (int32 v = 0; v < (int32)EViolenceKind::Count; ++v) { TestFalse(TEXT("un enfant n'est jamais vise"), IsAllowedTarget(World, Author, R.Identity.Id, (EViolenceKind)v)); } }
		for (const FSimFact& F : FactsOf(World, R.Identity.Id)) { if (F.Type == EFactType::Razed) { TestTrue(TEXT("un enfant n'est jamais accuse"), World.FindNpc(F.Subject)->GetAgeYears(World.Now) >= 16); } }
	}
	PumpReactions(World);
	for (const FSimReaction& Q : World.Reactions)
	{
		if (Q.Choice != (uint8)EReaction::Fight) { continue; }
		TestTrue(TEXT("seul un adulte se bat"), World.FindNpc(Q.Npc)->GetAgeYears(World.Now) >= 18);
	}
	return DisTestOk(*this, World, TEXT("apres"));
}

DIS_TEST(FDisTestLost, "NothingLost")
bool FDisTestLost::RunTest(const FString&)
{
	// Cent attaques en cent jours. Biens, argent et gens : tout se compte, a l'unite pres (CheckSimInvariants tient les registres).
	FSimWorld World;
	DisTestWorld(World, 7301, 143);
	DisTestDays(World, 5);
	const FIntVector M = DisTestMiddle(World);
	for (int32 k = 0; k < 100; ++k)
	{
		FSimRandom Rng(SimSeed::Combine(7301, (uint64)k));
		AdvanceSimTo(World, World.Now + SimTime::Day + Rng.RangeInt(-6, 6) * SimTime::Hour);
		ApplyAttack(World, DisTestAttack(FIntVector(M.X + (int32)Rng.RangeInt(-150, 150), M.Y + (int32)Rng.RangeInt(-150, 150), M.Z), (int32)Rng.RangeInt(2, 14)));
		if (!DisTestOk(*this, World, *FString::Printf(TEXT("attaque %d"), k + 1))) { return false; }
	}
	DisTestDays(World, 60);
	TestEqual(TEXT("plus personne n'attend de choisir"), World.PendingReactions.Num(), 0);
	for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R)) { TestTrue(TEXT("chacun fait quelque chose"), R.State.Activity.Type != ENpcActivity::None); } }
	AddInfo(DescribeDisasters(World));
	return DisTestOk(*this, World, TEXT("deux mois apres"));
}

DIS_TEST(FDisTestBatch, "BatchesSameResult")
bool FDisTestBatch::RunTest(const FString&)
{
	// Etaler les choix sur dix images ne change rien.
	TArray<uint8> Saved[2];
	for (int32 Way = 0; Way < 2; ++Way)
	{
		FSimWorld World;
		DisTestWorld(World, 7401, 143);
		DisTestDays(World, 5);
		DisTestHour(World, 10);
		ApplyAttack(World, DisTestAttack(DisTestMiddle(World), 60));
		const int32 Num = World.PendingReactions.Num();
		if (Way == 1) { TestTrue(FString::Printf(TEXT("plus de 200 personnes (%d)"), Num), Num > 200); int32 Images = 0; while (PumpReactions(World, FMath::DivideAndRoundUp(Num, 10)) > 0) { ++Images; } TestTrue(FString::Printf(TEXT("dix images au plus, plus une par vague (%d)"), Images), Images < 12); }
		DisTestDays(World, 10);
		DisTestSave(World, Saved[Way]);
	}
	TestTrue(TEXT("le meme monde, a l'octet pres"), Saved[0] == Saved[1]);
	return true;
}

DIS_TEST(FDisTestSave, "SaveLoadInRescue")
bool FDisTestSave::RunTest(const FString&)
{
	FSimWorld World;
	DisTestWorld(World, 7501, 143);
	DisTestDays(World, 5);
	DisTestHour(World, 21);
	const FIntVector M = DisTestMiddle(World);
	for (int32 k = 0; k < 8; ++k) { ApplyAttack(World, DisTestAttack(FIntVector(M.X + (k % 4 - 2) * 40, M.Y + (k / 4 * 2 - 1) * 40, M.Z), 9)); }
	TestTrue(TEXT("des gens attendent sous les gravats"), World.BuriedPeople.Num() > 0);
	int32 Digging = 0;
	for (int32 h = 0; h < 12 && Digging == 0; ++h)
	{
		AdvanceSimTo(World, World.Now + SimTime::Hour);
		for (const FNpcRecord& R : World.Population) { Digging += IsSimulatedNpc(R) && R.State.Activity.Type == ENpcActivity::Rescue ? 1 : 0; }
	}
	TestTrue(TEXT("on creuse"), Digging > 0);
	TArray<uint8> Mid, EndA, EndB;
	DisTestSave(World, Mid);
	FSimWorld Back;
	DisTestWorld(Back, 7501, 143);                                // les reglages viennent du monde neuf, l'etat de la sauvegarde
	{ FMemoryReader R(Mid, true); if (!TestTrue(TEXT("charger"), SerializeSimWorld(R, Back))) { return false; } }
	DisTestSave(Back, EndB);
	TestTrue(TEXT("relu, c'est le meme"), Mid == EndB);
	DisTestDays(World, 40); DisTestDays(Back, 40);
	DisTestSave(World, EndA); DisTestSave(Back, EndB);
	TestTrue(TEXT("quarante jours plus tard aussi"), EndA == EndB);
	TestEqual(TEXT("plus personne dessous apres trente jours"), World.BuriedPeople.Num(), 0);
	AddInfo(DescribeDisasters(World));
	return DisTestOk(*this, World, TEXT("apres"));
}

DIS_TEST(FDisTestOrder, "CraterOrderFree")
bool FDisTestOrder::RunTest(const FString&)
{
	// Le meme lot de trous, dans deux ordres : les memes batiments debout.
	TArray<int32> Missing[2];
	for (int32 Way = 0; Way < 2; ++Way)
	{
		FSimWorld World;
		DisTestWorld(World, 7601, 60);
		const FIntVector M = DisTestMiddle(World);
		for (int32 k = 0; k < 40; ++k)
		{
			const int32 i = Way == 0 ? k : 39 - k;
			FSimRandom Rng(SimSeed::Combine(7601, (uint64)i));
			const int32 X = M.X + (int32)Rng.RangeInt(-90, 90), Y = M.Y + (int32)Rng.RangeInt(-90, 90);
			ApplyAttack(World, DisTestAttack(FIntVector(X, Y, M.Z), (int32)Rng.RangeInt(2, 12)));
		}
		for (const FSimLocation& L : World.Locations) { const FSimBuildState* B = FindBuildState(World, L.Id); Missing[Way].Add(B ? B->Missing : 0); }
	}
	TestTrue(TEXT("les memes ruines"), Missing[0] == Missing[1]);
	TestTrue(TEXT("il y en a"), Missing[0].ContainsByPredicate([](int32 V) { return V > 300; }));
	return true;
}

DIS_TEST(FDisTestReact, "PeopleHelpMoreThanTheyFreeze")
bool FDisTestReact::RunTest(const FString&)
{
	// L'entraide domine : ceux qui vont vers les leurs, vers un blesse ou vers les gravats, contre ceux qui restent figes.
	int32 Sum[(int32)EReaction::Count] = {}, Diggers = 0, Freed = 0, Under = 0;
	FString Story;
	for (uint64 Seed = 1; Seed <= 4; ++Seed)
	{
		FSimWorld World;
		DisTestWorld(World, 7700 + Seed, 143);
		DisTestDays(World, 5);
		DisTestHour(World, Seed % 2 ? 11 : 20);
		ApplyAttack(World, DisTestAttack(DisTestMiddle(World), 22));
		PumpReactions(World);
		TSet<uint32> Dug;
		for (int32 h = 0; h < 72; ++h)
		{
			AdvanceSimTo(World, World.Now + SimTime::Hour);
			TMap<uint32, int32> PerPlace;
			for (const FNpcRecord& R : World.Population)
			{
				if (!IsSimulatedNpc(R) || R.State.Activity.Type != ENpcActivity::Rescue) { continue; }
				Dug.Add(R.Identity.Id.Value);
				TestTrue(TEXT("personne de moins de 16 ans ne creuse"), R.GetAgeYears(World.Now) >= 16);
				TestTrue(TEXT("six personnes au plus par tas"), ++PerPlace.FindOrAdd(R.State.Activity.Location.Value) <= World.Disaster.MaxDiggers);
			}
		}
		for (int32 k = 0; k < (int32)EReaction::Count; ++k) { Sum[k] += World.DisasterStats.Reactions[k]; }
		Diggers += Dug.Num(); Freed += World.DisasterStats.Freed; Under += World.DisasterStats.Buried;
		if (Story.IsEmpty()) { Story = World.DisasterStats.Parent; }
		AddInfo(DescribeDisasters(World));
	}
	const int32 Kind = Sum[(int32)EReaction::SeekKin] + Sum[(int32)EReaction::Help] + Diggers;
	AddInfo(FString::Printf(TEXT("fuir %d, se cacher %d, chercher les siens %d, aider %d, supplier %d, se battre %d, fige %d ; %d personnes creusent ; %d ensevelis, %d sortis vivants"),
		Sum[1], Sum[2], Sum[3], Sum[4], Sum[5], Sum[6], Sum[7], Diggers, Under, Freed));
	TestTrue(TEXT("l'entraide domine la stupeur"), Kind > Sum[(int32)EReaction::Freeze]);
	TestTrue(TEXT("un parent court vers le danger"), !Story.IsEmpty());
	TestTrue(TEXT("des gens sont sauves"), Freed > 0);
	return true;
}

DIS_TEST(FDisTestFalse, "FalseAlarmCostsTrust")
bool FDisTestFalse::RunTest(const FString&)
{
	FSimWorld World;
	DisTestWorld(World, 7801, 143);
	DisTestDays(World, 5);
	DisTestHour(World, 18);
	FNpcId Crier;
	FIntPoint At;
	for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= 20 && R.State.Activity.Type != ENpcActivity::Sleep) { Crier = R.Identity.Id; At = NpcPositionMeters(World, R, World.Now); break; } }
	const int32 First = FalseAlarm(World, Crier, At);
	TestTrue(FString::Printf(TEXT("on le croit (%d)"), First), First > 0);
	DisTestDays(World, 3);
	DisTestHour(World, 18);
	const int32 Again = FalseAlarm(World, Crier, At);
	TestTrue(FString::Printf(TEXT("la deuxieme fois, beaucoup moins (%d puis %d)"), First, Again), Again * 2 < First);
	AddInfo(World.DisasterStats.False);
	return DisTestOk(*this, World, TEXT("apres"));
}

DIS_TEST(FDisTestSeen, "MaskFallsToTheAura")
bool FDisTestSeen::RunTest(const FString&)
{
	auto Seen = [this](int32 Hour, uint8 Flags, int32 Energy)
	{
		FSimWorld World;
		DisTestWorld(World, 7901, 143);
		DisTestDays(World, 5);
		DisTestHour(World, Hour);
		const FIntVector M = DisTestMiddle(World);
		FNpcId Author;
		int64 Best = MAX_int64;
		for (const FNpcRecord& R : World.Population)
		{
			const FIntPoint P = NpcPositionMeters(World, R, World.Now);
			const int64 D = FMath::Square<int64>(P.X - M.X - 40) + FMath::Square<int64>(P.Y - M.Y);
			if (IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= 20 && D < Best) { Best = D; Author = R.Identity.Id; }
		}
		FSimAttack A = DisTestAttack(M, 8, Author, Energy);
		A.Flags = Flags;
		ApplyAttack(World, A);
		TestTrue(TEXT("la verite est au registre, ou il n'y a rien a dire"), FCrimeTruth::Rows(World).Num() > 0 || World.DisasterStats.Dead == 0);
		return World.DisasterStats.Recognised;
	};
	const int32 Day = Seen(11, 0, 0), Masked = Seen(11, AttackFlag::Masked, 0), Aura = Seen(11, AttackFlag::Masked, 5000), Night = Seen(23, AttackFlag::Masked, 0);
	AddInfo(FString::Printf(TEXT("reconnu par : %d de jour, %d masque, %d masque mais immense, %d masque la nuit"), Day, Masked, Aura, Night));
	TestTrue(TEXT("de jour, on le reconnait"), Day > 0);
	TestTrue(TEXT("un masque aide"), Masked < Day);
	TestTrue(TEXT("une grande energie trahit le masque"), Aura > Masked);
	TestTrue(TEXT("la nuit cache"), Night <= Masked);
	return true;
}

DIS_TEST(FDisTestRefuge, "VillageLearns")
bool FDisTestRefuge::RunTest(const FString&)
{
	// Apres une premiere attaque, l'assemblee finit par choisir un refuge ; il est debout et loin du trou.
	int32 Chosen = 0;
	for (uint64 Seed = 1; Seed <= 3; ++Seed)
	{
		FSimWorld World;
		DisTestWorld(World, 8000 + Seed, 143);
		DisTestDays(World, 5);
		DisTestHour(World, 12);
		ApplyAttack(World, DisTestAttack(DisTestMiddle(World), 15));
		for (int32 m = 0; m < 14 && !World.Refuge.Place.IsValid(); ++m) { DisTestDays(World, 30); }
		if (World.Refuge.Place.IsValid()) { ++Chosen; TestTrue(TEXT("il est debout"), IsPlaceUsable(World, World.Refuge.Place)); AddInfo(World.AssemblyStats.Vote); }
		DisTestOk(*this, World, TEXT("apres"));
	}
	TestTrue(FString::Printf(TEXT("un village au moins sur trois a choisi (%d)"), Chosen), Chosen > 0);
	return true;
}

DIS_TEST(FDisTestScene, "WhatOneSees")
bool FDisTestScene::RunTest(const FString&)
{
	// La vue ne change rien au monde, ne montre personne deux fois, et un corps d'enfant se cache si le serveur le veut.
	FSimWorld World;
	DisTestWorld(World, 8301, 143);
	DisTestDays(World, 5);
	DisTestHour(World, 21);
	FSimGatherView V;
	TestFalse(TEXT("rien a voir avant"), GatherView::CollectDanger(World, V));
	ApplyAttack(World, DisTestAttack(DisTestMiddle(World), 24));
	PumpReactions(World);
	int32 Poses[(int32)EGatherPose::Count] = {}, Bodies = 0, All = 0;
	for (int32 m = 0; m < 180; ++m)
	{
		AdvanceSimTo(World, World.Now + 60);
		TArray<uint8> A, B;
		if (m % 60 == 0) { DisTestSave(World, A); }
		if (!GatherView::CollectDanger(World, V)) { continue; }
		if (m % 60 == 0) { DisTestSave(World, B); TestTrue(TEXT("lecture seule"), A == B); }
		TSet<uint32> Seen;
		for (const FSimGatherPerson& P : V.People) { bool bTwice = false; Seen.Add(P.Npc, &bTwice); TestFalse(TEXT("chacun une fois"), bTwice); ++Poses[P.Pose]; }
		if (m == 60)
		{
			for (const FSimGatherPerson& P : V.People) { All += P.Pose == (uint8)EGatherPose::Body || P.Pose == (uint8)EGatherPose::Covered ? 1 : 0; }
			World.Disaster.bShowChildBodies = false;
			FSimGatherView Hidden;
			GatherView::CollectDanger(World, Hidden);
			for (const FSimGatherPerson& P : Hidden.People)
			{
				if (P.Pose != (uint8)EGatherPose::Body && P.Pose != (uint8)EGatherPose::Covered) { continue; }
				++Bodies;
				const FNpcRecord* R = World.FindNpc(FNpcId(P.Npc));
				TestTrue(TEXT("aucun corps d'enfant si le serveur le refuse"), R->GetAgeYears(R->State.DeathTime) >= 16);
			}
			World.Disaster.bShowChildBodies = true;
		}
	}
	FString Text;
	for (int32 k = 0; k < (int32)EGatherPose::Count; ++k) { if (Poses[k] > 0) { Text += FString::Printf(TEXT(" %s %d ;"), GatherView::PoseName((EGatherPose)k), Poses[k]); } }
	AddInfo(FString::Printf(TEXT("en trois heures, minutes vues :%s corps a une heure : %d, dont %d adultes"), *Text, All, Bodies));
	TestTrue(TEXT("on court"), Poses[(int32)EGatherPose::Run] > 0);
	TestTrue(TEXT("on couvre les corps"), Poses[(int32)EGatherPose::Covered] > 0);
	return true;
}

DIS_TEST(FDisTestCost, "HundredMetersCost")
bool FDisTestCost::RunTest(const FString&)
{
	// Limite : 5 ms, etalees. Le pire morceau est ce que le joueur sent.
	TArray<double> First, Batch;
	for (int32 k = 0; k < 5; ++k)
	{
		FSimWorld World;
		DisTestWorld(World, 8100 + k, 143);
		DisTestDays(World, 3);
		DisTestHour(World, 11);
		double T = FPlatformTime::Seconds();
		ApplyAttack(World, DisTestAttack(DisTestMiddle(World), 100));
		First.Add((FPlatformTime::Seconds() - T) * 1000.0);
		const int32 Size = FMath::DivideAndRoundUp(World.PendingReactions.Num(), 10);
		double Worst = 0.0;
		while (World.PendingReactions.Num() > 0) { T = FPlatformTime::Seconds(); PumpReactions(World, Size); Worst = FMath::Max(Worst, (FPlatformTime::Seconds() - T) * 1000.0); }
		Batch.Add(Worst);
	}
	First.Sort(); Batch.Sort();
	AddInfo(FString::Printf(TEXT("100 m : l'attaque %.2f ms (mediane), puis dix morceaux dont le pire %.2f ms (mediane)"), First[2], Batch[2]));
	TestTrue(TEXT("moins de 5 ms par morceau"), First[2] < 5.0 && Batch[2] < 5.0);
	return true;
}

DIS_TEST(FDisTestRazed, "VillageRazed")
bool FDisTestRazed::RunTest(const FString&)
{
	// Toutes les maisons, l'une apres l'autre, un matin. Puis cinq ans, sans aide. Personne ne doit rester bloque.
	constexpr int32 Seeds = 20;
	TArray<FString> Errors, Lines;
	Errors.SetNum(Seeds); Lines.SetNum(Seeds);
	ParallelFor(Seeds, [&](int32 k)
	{
		FSimWorld World;
		DisTestWorld(World, 8200 + k, 143);
		DisTestDays(World, 30);
		DisTestHour(World, 10);
		const int32 Start = DisTestAlive(World);
		TArray<FIntVector> Houses;
		for (const FSimLocation& L : World.Locations) { if (L.Kind == ELocationKind::House && L.Mouths > 0) { Houses.Add(L.PositionMeters); } }
		for (const FIntVector& H : Houses) { ApplyAttack(World, DisTestAttack(H, 6)); AdvanceSimTo(World, World.Now + 60); }
		int32 Down = 0;
		for (const FSimBuildState& B : World.BuildStates) { Down += B.State >= (uint8)EBuildState::Uninhabitable ? 1 : 0; }
		const int32 After = DisTestAlive(World);
		int32 Year1 = 0;
		for (int32 d = 0; d < 5 * 365 && Errors[k].IsEmpty(); d += 73)
		{
			DisTestDays(World, 73);
			if (d + 73 == 365) { Year1 = DisTestAlive(World); }
			if (!CheckSimInvariants(World, Errors[k])) { break; }
			for (const FNpcRecord& R : World.Population)
			{
				if (!IsSimulatedNpc(R)) { continue; }
				const FLocationId Home = EffectiveHome(World, R);
				if (R.State.Activity.Type == ENpcActivity::None) { Errors[k] = FString::Printf(TEXT("%u n'a rien a faire, jour %d"), R.Identity.Id.Value, d); }
				if (d > 0 && R.State.Activity.Type == ENpcActivity::Trapped) { Errors[k] = FString::Printf(TEXT("%u est encore dessous, jour %d"), R.Identity.Id.Value, d); }
				if (d > 730 && !IsPlaceUsable(World, Home)) { Errors[k] = FString::Printf(TEXT("%u dort dans une ruine, jour %d"), R.Identity.Id.Value, d); }
			}
		}
		int32 Hungry = 0;
		for (const FChronicleEntry& E : World.Chronicle) { Hungry += E.Type == EChronicleType::Famine ? 1 : 0; }
		Lines[k] = FString::Printf(TEXT("graine %d : %d maisons, %d par terre ; %d habitants, %d le soir, %d un an apres, %d cinq ans apres, %d morts de faim\n%s"), 8200 + k, Houses.Num(), Down, Start, After, Year1, DisTestAlive(World), Hungry, *DescribeDisasters(World));
	}, EParallelForFlags::Unbalanced);
	for (int32 k = 0; k < Seeds; ++k) { AddInfo(Lines[k]); TestTrue(FString::Printf(TEXT("graine %d : %s"), 8200 + k, *Errors[k]), Errors[k].IsEmpty()); }
	return true;
}

// =====================================================================
//  Un vieux trou : le village d'aujourd'hui sait que la maison est ouverte, et personne n'en souffre deux fois.
// =====================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDisTestOldDamage, "VoxelSim.Disaster.OldDamageHurtsNobody", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDisTestOldDamage::RunTest(const FString&)
{
	FSimWorld World;
	DisTestWorld(World, 8300, 80);
	const int32 Before = DisTestAlive(World);
	FLocationId Home, Field;
	for (const FSimLocation& L : World.Locations)
	{
		if (!Home.IsValid() && L.Kind == ELocationKind::House && L.Mouths > 0) { Home = L.Id; }
		if (!Field.IsValid() && L.Kind == ELocationKind::Workplace && FindParcel(World, L.Id)) { Field = L.Id; }
	}
	TestTrue(TEXT("la maison change d'etat"), NoteOldDamage(World, Home, 600));
	TestFalse(TEXT("une seule fois"), NoteOldDamage(World, Home, 600));
	TestFalse(TEXT("un champ n'a pas de murs"), Field.IsValid() && NoteOldDamage(World, Field, 600));
	const FSimBuildState* B = FindBuildState(World, Home);
	TestTrue(TEXT("inhabitable"), B && B->State == (uint8)EBuildState::Uninhabitable);
	TestEqual(TEXT("aucun mort"), DisTestAlive(World), Before);
	TestEqual(TEXT("aucun enseveli, aucune peur"), World.BuriedPeople.Num() + World.PendingReactions.Num() + World.Reactions.Num() + World.DisasterStats.Attacks, 0);
	DisTestOk(*this, World, TEXT("apres"));
	DisTestDays(World, 30);
	DisTestOk(*this, World, TEXT("un mois plus tard"));
	return true;
}

// =====================================================================
//  Une assemblee n'est pas un point : un petit trou ne tue ni tout le village, ni personne.
// =====================================================================
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDisTestCrowd, "VoxelSim.Disaster.CrowdIsNotAPoint", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDisTestCrowd::RunTest(const FString&)
{
	struct FCase { const TCHAR* Name; int32 OffM; int32 MovedM; };
	const FCase Cases[] = { { TEXT("au milieu"), 5, 0 }, { TEXT("au bord"), 9, 0 }, { TEXT("la ou le jeu l'a placee"), 45, 40 }, { TEXT("la ou elle n'est pas"), 0, 40 } };
	int32 Dead[4] = {}, Crowd = 0;
	for (int32 k = 0; k < 4; ++k)
	{
		FSimWorld World;
		DisTestWorld(World, 8400, 143);
		for (int32 Day = 0; Day < 120; ++Day)
		{
			DisTestHour(World, 16);
			const FSimDate Date = SimCalendar::ToDate(World.Now);
			if (Date.Month % 3 == 1 && Date.DayOfMonth == 15) { break; }
		}
		TMap<uint32, int32> At;
		for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.State.Activity.Type == ENpcActivity::Assembly && World.Now >= R.State.Activity.Arrive) { ++At.FindOrAdd(R.State.Activity.Location.Value); } }
		if (!TestEqual(TEXT("une assemblee, un lieu"), At.Num(), 1)) { return false; }
		const FLocationId Place(At.CreateConstIterator()->Key);
		Crowd = At.CreateConstIterator()->Value;
		const FIntVector P = FindLocation(World, Place)->PositionMeters;
		FSimAttack A = DisTestAttack(P + FIntVector(Cases[k].OffM, 0, 0), 3);
		if (Cases[k].MovedM > 0) { A.Gathered.Emplace(Place, FIntPoint(P.X + Cases[k].MovedM, P.Y)); }
		Dead[k] = ApplyAttack(World, A).Dead;
		DisTestOk(*this, World, Cases[k].Name);
		AddInfo(FString::Printf(TEXT("un trou de 3 m, %s : %d morts sur %d presents"), Cases[k].Name, Dead[k], Crowd));
	}
	for (int32 k = 0; k < 3; ++k) { TestTrue(FString::Printf(TEXT("%s : quelques-uns, pas tous"), Cases[k].Name), Dead[k] > 0 && Dead[k] < Crowd / 4); }
	TestTrue(TEXT("la foule a change de place"), Dead[3] < Dead[2]);
	return true;
}

#endif
