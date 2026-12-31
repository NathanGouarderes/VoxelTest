#include "Misc/AutomationTest.h"
#include "Serialization/MemoryWriter.h"
#include "Serialization/MemoryReader.h"
#include "Catalog/SimCatalog.h"
#include "Sim/SimWorld.h"
#include "Sim/SimBond.h"
#include "Sim/SimEmotion.h"
#include "Sim/SimDailyLife.h"

#if WITH_DEV_AUTOMATION_TESTS

// =====================================================================
//  Tests de la phase 8A (rencontres, temps partage, amitie) : la fusion arrondit, le plafond tient, les amis se deduisent,
//  les rencontres ont lieu et se sauvegardent, coupee la phase ne laisse aucune trace.
// =====================================================================
namespace
{
	// Noms prefixes "BondTest" : uniques dans le build unity.
	void BondTestMakeWorld(FSimWorld& World, uint64 Seed, uint32 Households, bool bBond = true)
	{
		FPopulationGenParams P;
		P.WorldSeed = Seed;
		P.TownId = 7;
		P.Culture.Value = 1;
		P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
		FSimWorldConfig Config;
		Config.Catalog = LoadDefaultSimCatalog();
		Config.DailyLife.bUseUtility = true;
		Config.Bond.bEnabled = bBond;
		CreateSimWorld(World, P, FSimRules(), Households, Config);
		EnableDailyLife(World);
	}

	// Les deux premiers adultes simules de maisons differentes.
	bool BondTestTwoAdults(const FSimWorld& World, FNpcId& A, FNpcId& B)
	{
		const FNpcRecord* First = nullptr;
		for (const FNpcRecord& R : World.Population)
		{
			if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 16) { continue; }
			if (!First) { First = &R; continue; }
			if (R.State.Home != First->State.Home && R.State.Spouse != First->Identity.Id)
			{
				A = First->Identity.Id;
				B = R.Identity.Id;
				return true;
			}
		}
		return false;
	}

	int32 BondTestLinesFor(const FSimWorld& World, FNpcId Holder, FNpcId Target, EOpinionReason Reason)
	{
		int32 N = 0;
		for (const FOpinionModifier& M : World.Opinions) { N += M.Holder == Holder && M.Target == Target && M.Reason == Reason && M.BaseValue != 0 ? 1 : 0; }
		return N;
	}
}

// ---------------- Le nombre maximal d'amis suit la table du document ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimBondMaxFriendsTest, "VoxelSim.Bond.MaxFriends",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimBondMaxFriendsTest::RunTest(const FString& Parameters)
{
	const int32 S[] = { -100, -50, 0, 50, 80, 90, 100 };
	const int32 Want[] = { 2, 4, 5, 6, 8, 9, 10 };
	for (int32 i = 0; i < UE_ARRAY_COUNT(S); ++i)
	{
		TestEqual(*FString::Printf(TEXT("sociabilite %d"), S[i]), MaxFriendsFor(S[i]), Want[i]);
	}
	return true;
}

// ---------------- Fusion : une ligne par paire, +1 par jour progresse grace a l'arrondi, plafond 30 ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimBondMergeTest, "VoxelSim.Bond.MergeRounding",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimBondMergeTest::RunTest(const FString& Parameters)
{
	FSimWorld World;
	BondTestMakeWorld(World, 31, 10, false);                      // coupee : aucune rencontre ne s'en mele, on fusionne a la main
	FNpcId A, B;
	if (!TestTrue(TEXT("deux adultes"), BondTestTwoAdults(World, A, B))) { return false; }
	World.LinksOfIndex.SetNum(World.Population.Num());
	const FSimTime Duration = 730 * SimTime::Day;
	const FSimTime T0 = World.Now;
	for (int32 d = 0; d < 40; ++d)
	{
		World.Now = T0 + d * SimTime::Day;
		MergeOpinion(World, A, B, EOpinionReason::SharedTime, 1, 30, Duration);
	}
	TestEqual(TEXT("une seule ligne"), BondTestLinesFor(World, A, B, EOpinionReason::SharedTime), 1);
	TestEqual(TEXT("un seul lien"), CountLinks(World, A), 1);
	const int32 V = SharedTimeOf(World, A, B);
	TestTrue(*FString::Printf(TEXT("+1 par jour pendant 40 jours : plafond atteint (%d)"), V), V == 30);
	World.Now += 365 * SimTime::Day;
	const int32 Half = SharedTimeOf(World, A, B);
	TestTrue(*FString::Printf(TEXT("un an sans se voir : a peu pres la moitie (%d)"), Half), Half >= 14 && Half <= 15);
	World.Now += 400 * SimTime::Day;
	TestEqual(TEXT("deux ans sans se voir : plus rien"), SharedTimeOf(World, A, B), 0);

	// Troncature : la meme suite avec AddOpinion empilerait 40 lignes.
	TestEqual(TEXT("valeur arrondie : 10 reste 10 le lendemain"),
		[&]() { FOpinionModifier M; M.BaseValue = 10; M.Start = 0; M.Duration = Duration; return RoundedOpinionValue(M, SimTime::Day); }(), 10);
	return true;
}

// ---------------- Plafond : 16 liens, le plus faible sort, a egalite le plus grand Id ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimBondCapTest, "VoxelSim.Bond.LinkCap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimBondCapTest::RunTest(const FString& Parameters)
{
	FSimWorld World;
	BondTestMakeWorld(World, 32, 30, false);
	World.LinksOfIndex.SetNum(World.Population.Num());
	FNpcId Holder;
	TArray<FNpcId> Others;
	for (const FNpcRecord& R : World.Population)
	{
		if (!IsSimulatedNpc(R)) { continue; }
		if (!Holder.IsValid()) { Holder = R.Identity.Id; continue; }
		if (Others.Num() < 20) { Others.Add(R.Identity.Id); }
	}
	if (!TestEqual(TEXT("vingt autres"), Others.Num(), 20)) { return false; }
	const FSimTime Duration = 730 * SimTime::Day;
	// Valeurs 5,5,6,6,...,14,14 : les quatre plus faibles sont 5,5,6,6.
	for (int32 i = 0; i < 20; ++i) { MergeOpinion(World, Holder, Others[i], EOpinionReason::SharedTime, 5 + i / 2, 30, Duration); }
	TestEqual(TEXT("16 liens au plus"), CountLinks(World, Holder), 16);
	TestEqual(TEXT("le plus faible est sorti"), SharedTimeOf(World, Holder, Others[0]), 0);
	TestEqual(TEXT("son egal aussi"), SharedTimeOf(World, Holder, Others[1]), 0);
	TestEqual(TEXT("les deux suivants aussi"), SharedTimeOf(World, Holder, Others[2]) + SharedTimeOf(World, Holder, Others[3]), 0);
	TestTrue(TEXT("les forts restent"), SharedTimeOf(World, Holder, Others[19]) > 0 && SharedTimeOf(World, Holder, Others[4]) > 0);
	// A egalite avec le plus faible, un nouveau d'Id plus grand n'entre pas.
	MergeOpinion(World, Holder, Others[0], EOpinionReason::SharedTime, 7, 30, Duration);
	const bool bEntered = SharedTimeOf(World, Holder, Others[0]) > 0;
	const bool bSmallerId = Others[0].Value < FMath::Max(Others[4].Value, Others[5].Value);
	TestEqual(TEXT("egalite : le plus grand Id sort"), bEntered, bSmallerId);
	TestEqual(TEXT("toujours 16"), CountLinks(World, Holder), 16);
	// Le menage annuel retire les lignes sorties, et les liens restent justes.
	CompactSocial(World);
	TestEqual(TEXT("apres le menage : 16"), CountLinks(World, Holder), 16);
	TestEqual(TEXT("apres le menage : meme valeur"), SharedTimeOf(World, Holder, Others[19]), 14);
	return true;
}

// ---------------- Un an de village : des rencontres, des amis, et aucune amitie de famille ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimBondVillageTest, "VoxelSim.Bond.Village",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimBondVillageTest::RunTest(const FString& Parameters)
{
	FSimWorld World;
	BondTestMakeWorld(World, 33, 40);
	int32 Adults = 0, Seeded = 0;
	for (const FNpcRecord& R : World.Population)
	{
		if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 16) { continue; }
		++Adults;
		Seeded += CountLinks(World, R.Identity.Id) >= 2 ? 1 : 0;
	}
	TestTrue(*FString::Printf(TEXT("amorcage : presque tous les adultes ont 2 liens (%d / %d)"), Seeded, Adults), Seeded * 10 >= Adults * 9);

	AdvanceSimTo(World, World.Now + SimTime::Year);
	AddInfo(DescribeBonds(World));
	TestTrue(TEXT("des rencontres"), World.EncountersMet > 1000);
	TestTrue(TEXT("des voisins salues"), World.NeighbourGreetings > 1000);
	int32 OverDay = 0;
	for (const FSimEncounterCount& C : World.EncountersToday) { OverDay += C.All() > World.Bond.MaxEncountersPerDay || C.Crossings() > World.Bond.MaxCrossingsPerDay ? 1 : 0; }
	TestEqual(TEXT("plafond par jour"), OverDay, 0);

	int32 Pairs = 0, Bad = 0, Asym = 0, Over = 0;
	TArray<FNpcId> Friends, Back;
	for (const FNpcRecord& R : World.Population)
	{
		if (!IsSimulatedNpc(R)) { continue; }
		FriendsOf(World, R.Identity.Id, Friends);
		Over += Friends.Num() > MaxFriendsFor(PersonalityAt(World, R, EPersonalityAxis::Sociability)) ? 1 : 0;
		Over += CountLinks(World, R.Identity.Id) > World.Bond.MaxLinks ? 1 : 0;
		for (const FNpcId F : Friends)
		{
			++Pairs;
			const FNpcRecord* O = World.FindNpc(F);
			Bad += !O || O->State.Home == R.State.Home || O->State.Spouse == R.Identity.Id || R.Identity.Father == F || R.Identity.Mother == F
				|| O->Identity.Father == R.Identity.Id || O->Identity.Mother == R.Identity.Id ? 1 : 0;
			Bad += GetOpinion(World, R.Identity.Id, F, World.Now) < World.Bond.FriendOpinion ? 1 : 0;
			Asym += AreFriends(World, F, R.Identity.Id) ? 0 : 1;
		}
	}
	TestTrue(*FString::Printf(TEXT("des amities (%d)"), Pairs / 2), Pairs >= 20);
	TestEqual(TEXT("aucune amitie de famille ni sous 40"), Bad, 0);
	TestEqual(TEXT("l'amitie est reciproque"), Asym, 0);
	TestEqual(TEXT("ni trop d'amis ni trop de liens"), Over, 0);

	// Les occupants inscrits : ceux qui n'y sont plus partent a la prochaine lecture du lieu, la liste ne grossit pas sans fin.
	// Phases 11A a 11D : une ceremonie, une assemblee ou une fete laisse sa foule inscrite jusqu'au menage de trois heures. On compte donc juste apres.
	AdvanceSimTo(World, World.Now + SimTime::Day + 4 * 3600);
	int32 Alive = 0, Listed = 0;
	for (const FNpcRecord& R : World.Population) { Alive += IsSimulatedNpc(R) ? 1 : 0; }
	for (const TArray<FSimOccupant>& L : World.OccupantsOfLocation) { Listed += L.Num(); }
	AddInfo(FString::Printf(TEXT("occupants inscrits : %d pour %d vivants"), Listed, Alive));
	for (int32 i = 0; i < World.OccupantsOfLocation.Num(); ++i)
	{
		const TArray<FSimOccupant>& L = World.OccupantsOfLocation[i];
		if (L.Num() < 12) { continue; }
		int32 Here = 0;
		for (const FSimOccupant& O : L) { Here += World.Population.IsValidIndex(O.Index) && IsSharingPlace(World.Population[O.Index], World.Locations[i].Id, World.Now) ? 1 : 0; }
		AddInfo(FString::Printf(TEXT("lieu %d, %s : %d inscrits, %d presents"), i + 1, *World.Locations[i].PlaceType.ToString(), L.Num(), Here));
	}
	TestTrue(TEXT("occupants inscrits bornes"), Listed <= Alive);
	return true;
}

// ---------------- Sauvegarde au milieu : meme suite ; coupee, aucune trace ----------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimBondSaveTest, "VoxelSim.Bond.SaveLoad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FSimBondSaveTest::RunTest(const FString& Parameters)
{
	FSimWorld World;
	BondTestMakeWorld(World, 34, 25);
	AdvanceSimTo(World, World.Now + 40 * SimTime::Day + 19 * SimTime::Hour);   // le soir : des rencontres programmees en attente
	TestTrue(TEXT("des rencontres aujourd'hui"), World.EncountersToday.Num() > 0);
	TArray<uint8> Bytes;
	{
		FMemoryWriter Writer(Bytes, true);
		if (!TestTrue(TEXT("ecrit"), SerializeSimWorld(Writer, World))) { return false; }
	}
	FSimWorld Loaded;
	Loaded.Params = World.Params;
	Loaded.Catalog = World.Catalog;
	Loaded.DailyLife = World.DailyLife;
	Loaded.Bond = World.Bond;
	{
		FMemoryReader Reader(Bytes, true);
		if (!TestTrue(TEXT("relu"), SerializeSimWorld(Reader, Loaded))) { return false; }
		TestEqual(TEXT("lu jusqu'au bout"), Reader.Tell(), Reader.TotalSize());
	}
	TestEqual(TEXT("meme empreinte"), ComputeSimWorldFingerprint(Loaded), ComputeSimWorldFingerprint(World));
	AdvanceSimTo(World, World.Now + 60 * SimTime::Day);
	AdvanceSimTo(Loaded, Loaded.Now + 60 * SimTime::Day);
	TestEqual(TEXT("deux mois plus tard : meme empreinte"), ComputeSimWorldFingerprint(Loaded), ComputeSimWorldFingerprint(World));
	TestEqual(TEXT("memes rencontres faites depuis le chargement"), World.Opinions.Num(), Loaded.Opinions.Num());

	// Coupee : aucun lien, aucune rencontre, rien dans les compteurs.
	FSimWorld Off;
	BondTestMakeWorld(Off, 34, 25, false);
	AdvanceSimTo(Off, Off.Now + 40 * SimTime::Day);
	int32 Links = 0;
	for (const FOpinionModifier& M : Off.Opinions) { Links += M.Reason == EOpinionReason::SharedTime ? 1 : 0; }
	TestEqual(TEXT("coupee : aucun temps partage"), Links, 0);
	TestEqual(TEXT("coupee : aucune rencontre"), Off.EncountersScheduled + Off.NeighbourGreetings, (int64)0);
	TestEqual(TEXT("coupee : aucun compteur"), Off.EncountersToday.Num() + Off.PairsMetToday.Num(), 0);
	return true;
}

#endif
