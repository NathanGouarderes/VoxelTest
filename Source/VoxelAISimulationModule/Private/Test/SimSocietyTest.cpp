#include "Misc/AutomationTest.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Sim/SimWorld.h"
#include "Sim/SimDailyLife.h"
#include "Sim/SimCalendar.h"
#include "Sim/SimSociety.h"
#include "Sim/SimTown.h"

#if WITH_DEV_AUTOMATION_TESTS

// Phase 11C : les groupes, l'assemblee, les rangs, la servitude. Noms prefixes "SocTest".
namespace
{
	/** Quatre pays identiques sauf le savoir et la tolerance : barbares ou non, a volonte. */
	TSharedPtr<const FCountryBook> SocTestBook(bool bBarbarous)
	{
		TSharedPtr<FCountryBook> Book = MakeShared<FCountryBook>();
		for (int32 k = 0; k < 4; ++k)
		{
			FCountryDef A;
			A.Id = *FString::Printf(TEXT("Pays%d"), k); A.Name = A.Id.ToString();
			A.Learning = A.Tolerance = bBarbarous ? 20 : 60;
			A.Regime = (ERegime)k;
			Book->List.Add(A);
		}
		return Book;
	}

	void SocTestWorld(FSimWorld& World, uint64 Seed, int32 Households, bool bBarbarous, bool bOn = true, TFunction<void(FSimWorldConfig&)> Tune = nullptr)
	{
		FPopulationGenParams P;
		P.WorldSeed = Seed; P.TownId = 12; P.Culture.Value = 1; P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
		FSimWorldConfig Config;
		Config.Catalog = LoadDefaultSimCatalog();
		Config.DailyLife.bUseUtility = true;
		Config.Countries = SocTestBook(bBarbarous);
		Config.TownSeeds = MakeTestTowns(Seed, FIntPoint(Config.Town.OriginMeters.X, Config.Town.OriginMeters.Y), 8);
		Config.Society.bEnabled = bOn;
		if (Tune) { Tune(Config); }
		CreateSimWorld(World, P, FSimRules(), Households, Config);
		EnableDailyLife(World);
	}

	void SocTestDays(FSimWorld& World, int32 Days) { AdvanceSimTo(World, World.Now + (FSimTime)Days * SimTime::Day); }
	void SocTestSave(const FSimWorld& World, TArray<uint8>& Out) { Out.Reset(); FMemoryWriter W(Out, true); SerializeSimWorld(W, const_cast<FSimWorld&>(World)); }

	bool SocTestOk(FAutomationTestBase& T, const FSimWorld& World)
	{
		FString Error;
		const bool bOk = CheckSimInvariants(World, Error);
		return T.TestTrue(FString::Printf(TEXT("monde coherent %s"), *Error), bOk);
	}

	/** Des adultes de maisons differentes, ni nobles, ni en charge. */
	void SocTestAdults(const FSimWorld& World, int32 Num, TArray<FNpcId>& Out)
	{
		TSet<uint32> Homes;
		for (const FNpcRecord& R : World.Population)
		{
			const int32 Age = IsSimulatedNpc(R) ? R.GetAgeYears(World.Now) : 0;
			if (Out.Num() >= Num || Age < 20 || Age > 50 || IsNoble(World, R) || Homes.Contains(R.State.Home.Value) || FindJourney(World, R.Identity.Id)) { continue; }
			if (World.Offices.ContainsByPredicate([&R](const FSimOffice& O) { return O.Npc == R.Identity.Id; })) { continue; }
			Homes.Add(R.State.Home.Value);
			Out.Add(R.Identity.Id);
		}
	}
}

#define SOC_TEST(Class, Name) IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "VoxelSim.Society." Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

// Coupee, la phase ne laisse aucune trace : ni groupe fonde, ni assemblee, ni rang, ni lien.
SOC_TEST(FSocTestOff, "OffIsPhase11B")
bool FSocTestOff::RunTest(const FString&)
{
	FSimWorld World;
	SocTestWorld(World, 5201, 60, true, false);
	SocTestDays(World, 120);
	for (const FSimGroup& G : World.Groups) { TestTrue(TEXT("seules les bandes et les aventuriers existent"), G.Kind == (uint8)EGroupKind::Band || G.Kind == (uint8)EGroupKind::Adventurers || G.Kind == (uint8)EGroupKind::AdventurerGuild); }
	TestEqual(TEXT("aucune assemblee"), World.AssemblyStats.Held, 0);
	TestEqual(TEXT("aucun rang"), World.Ranks.Num(), 0);
	TestEqual(TEXT("aucun lien"), World.Bonds.Num(), 0);
	return SocTestOk(*this, World);
}

// Les bandes sont dans la structure commune : un membre par hors-la-loi au camp, a chaque instant.
SOC_TEST(FSocTestBands, "GroupsMatchOldBands")
bool FSocTestBands::RunTest(const FString&)
{
	FSimWorld World;
	SocTestWorld(World, 5202, 60, false, true, [](FSimWorldConfig& C) { C.Outlaw.StayBase = 5000; });   // ils restent au camp
	SocTestDays(World, 3);
	TArray<FNpcId> Who;
	SocTestAdults(World, 5, Who);
	if (!TestEqual(TEXT("cinq adultes"), Who.Num(), 5)) { return false; }
	for (const FNpcId Id : Who) { BanishNpc(World, Id, false); }
	int32 Camped = 0;
	for (const FSimOutlaw& O : World.Outlaws) { Camped += O.Camp.IsValid() ? 1 : 0; }
	if (!TestTrue(TEXT("il y a bien une bande a comparer"), Camped >= 2)) { return false; }
	for (int32 Day = 0; Day < 90; ++Day)
	{
		SocTestDays(World, 1);
		for (const FSimOutlaw& O : World.Outlaws)
		{
			const uint32 Id = GroupOf(World, O.Npc, EGroupKind::Band);
			const FSimGroup* G = FindGroup(World, Id);
			if (O.Camp.IsValid() ? !G || G->Place != O.Camp : Id != 0) { AddError(FString::Printf(TEXT("jour %d : %u et sa bande ne disent pas la meme chose"), Day, O.Npc.Value)); return false; }
		}
		if (!SocTestOk(*this, World)) { return false; }
	}
	return true;
}

// Plus un seul meunier, et une guilde qui ferme la porte : le seigneur passe outre.
SOC_TEST(FSocTestVital, "VitalTradesSurvive")
bool FSocTestVital::RunTest(const FString&)
{
	FSimWorld World;
	SocTestWorld(World, 5203, 110, false);
	SocTestDays(World, 5);
	int32 Tried = 0;
	for (int32 j = 0; j < World.Jobs.Num(); ++j)
	{
		if (!World.Jobs[j].bEssential) { continue; }
		int32 Had = 0;
		for (FNpcRecord& R : World.Population) { if (R.State.Job == World.Jobs[j].Id) { R.State.Job = FJobId(); ++Had; } }
		Tried += Had > 0 ? 1 : 0;
	}
	if (!TestTrue(TEXT("il y avait des metiers vitaux a perdre"), Tried > 0)) { return false; }
	SocTestDays(World, World.Society.Groups.VitalEmptyDays + 16);
	for (int32 j = 0; j < World.Jobs.Num(); ++j)
	{
		if (!World.Jobs[j].bEssential || !IsJobOpen(World, j)) { continue; }
		const bool bSomeone = World.Population.ContainsByPredicate([&World, j](const FNpcRecord& R) { return IsSimulatedNpc(R) && R.State.Job == World.Jobs[j].Id; });
		TestTrue(FString::Printf(TEXT("quelqu'un est au metier %s"), *World.Jobs[j].Name), bSomeone);
	}
	AddInfo(World.GroupStats.Story);
	return SocTestOk(*this, World);
}

// Douze membres, et chacun n'en connait que trois. Le lien va dans les deux sens pour ses voisins.
SOC_TEST(FSocTestCell, "SecretCellKnowsThree")
bool FSocTestCell::RunTest(const FString&)
{
	FSimWorld World;
	SocTestWorld(World, 5204, 60, false);
	SocTestDays(World, 3);
	TArray<FNpcId> Who;
	SocTestAdults(World, 12, Who);
	if (!TestEqual(TEXT("douze adultes"), Who.Num(), 12)) { return false; }
	const uint32 Id = NewGroupId(World);
	AddGroup(World, Id, EGroupKind::Secret, Who[0], FLocationId());
	for (const FNpcId N : Who) { JoinGroup(World, N, Id); }
	for (const FNpcId N : Who)
	{
		TArray<FNpcId> Mates;
		SecretMatesOf(World, N, Mates);
		TestTrue(TEXT("au moins un, trois au plus"), Mates.Num() >= 1 && Mates.Num() <= 3);
		TestFalse(TEXT("pas lui-meme"), Mates.Contains(N));
		for (const FNpcId M : Mates) { TestTrue(TEXT("un vrai membre"), Who.Contains(M)); }
	}
	TArray<FNpcId> None;
	SecretMatesOf(World, World.Domain.Head, None);
	TestEqual(TEXT("celui qui n'en est pas n'apprend rien"), None.Num(), 0);
	TestEqual(TEXT("aucun texte n'en parle"), FactDef(EFactType::JoinedSecret).Importance, (int16)0);
	return SocTestOk(*this, World);
}

// Le vote pur : l'orateur convainc, la peur retient, l'egalite ne change rien.
SOC_TEST(FSocTestVote, "VoteIsVisibleVote")
bool FSocTestVote::RunTest(const FString&)
{
	const FAssemblyRules X;
	FVoterView Shy;
	Shy.Interest = 10; Shy.Courage = -100; Shy.bAgainstLord = true;
	FVoterView Brave = Shy;
	Brave.Courage = 100;
	TestTrue(TEXT("le craintif ne vote pas contre le seigneur"), VoterStance(X, Shy, {}) <= 0);
	TestTrue(TEXT("le brave si, avec le meme interet"), VoterStance(X, Brave, {}) > 0);
	FVoterView Open;
	Open.Interest = -5; Open.SpeakerOpinion = { 80 };
	const FSpeakerView For[] = { { 80, 1 } }, Against[] = { { 80, -1 } };
	TestTrue(TEXT("un ami eloquent le fait changer d'avis"), VoterStance(X, Open, {}) <= 0 && VoterStance(X, Open, For) > 0);
	TestTrue(TEXT("le meme, dans l'autre sens, non"), VoterStance(X, Open, Against) < 0);
	const FVoteResult R = HoldVote(X, { Shy, Brave }, {});
	TestTrue(TEXT("un partout : rien ne change"), R.Yes == 1 && R.No == 1 && !R.Passed());
	TestTrue(TEXT("chaque main est connue"), R.Hands.Num() == 2 && !R.Hands[0] && R.Hands[1]);

	// Dans un vrai village : une plainte. Chaque main levee contre lui, le seigneur l'apprend.
	FSimWorld World;
	SocTestWorld(World, 5205, 80, false);
	SocTestDays(World, 3);
	const FNpcId Lord = World.Domain.Head;
	for (const FNpcRecord& N : World.Population) { if (IsSimulatedNpc(N) && N.Identity.Id != Lord && N.GetAgeYears(World.Now) >= 18) { AddOpinion(World, N.Identity.Id, Lord, EOpinionReason::BadBoss, -80, 3650 * SimTime::Day); } }
	int32 Held = 0;
	for (int32 Day = 0; Day < 130 && World.AssemblyStats.AgainstLord == 0; ++Day) { SocTestDays(World, 1); Held = World.AssemblyStats.Held; }
	AddInfo(World.AssemblyStats.Vote);
	if (!TestTrue(TEXT("une assemblee a eu lieu"), Held > 0) || !TestTrue(TEXT("des mains contre le seigneur"), World.AssemblyStats.AgainstLord > 0)) { return false; }
	int32 Knows = 0;
	for (const FSimFact& F : FactsOf(World, Lord)) { Knows += F.Type == EFactType::VotedAgainst ? 1 : 0; }
	TestTrue(TEXT("le seigneur en connait"), Knows > 0);
	return SocTestOk(*this, World);
}

// Le meme village dans deux pays : le lien n'existe que dans l'un. Et si la loi change, tous sont libres le lendemain.
// Le messager arrive a neuf heures avec une loi qui interdit la servitude : libres a neuf heures, pas la nuit suivante.
SOC_TEST(FSocTestLawHour, "LawFreesTheSameHour")
bool FSocTestLawHour::RunTest(const FString&)
{
	FSimWorld World;
	SocTestWorld(World, 5231, 50, true, true, [](FSimWorldConfig& C) { C.Realm.HidePerMille = 0; C.Realm.IgnorePerMille = 0; });
	SocTestDays(World, 3);
	World.Realm.Here.Def.Learning = World.Realm.States[World.Realm.Mine].Def.Learning = 32;      // juste sous le seuil : cinq points suffisent
	const uint32 Id = DecideLaw(World, World.Realm.Mine, ELaw::School, 80, ELawReason::Command);
	const FSimLaw* L = World.Realm.Laws.FindByPredicate([Id](const FSimLaw& O) { return O.Id == Id; });
	if (!TestTrue(TEXT("une loi est partie"), Id != 0 && L)) { return false; }
	const int32 Comes = L->ArrivesDay;
	AdvanceSimTo(World, (FSimTime)Comes * SimTime::Day + 8 * SimTime::Hour);                     // une heure avant le messager
	TArray<FNpcId> Who;
	SocTestAdults(World, 2, Who);
	if (!TestEqual(TEXT("deux adultes"), Who.Num(), 2) || !TestTrue(TEXT("liee"), BindPerson(World, Who[0], Who[1], EBondKind::Slave, EBondCause::Sentence))) { return false; }
	AdvanceSimTo(World, World.Now + 2 * SimTime::Hour);
	TestFalse(TEXT("ce pays ne le permet plus"), BondageAllowed(World));
	TestEqual(TEXT("plus aucun lien, tout de suite"), World.Bonds.Num(), 0);
	TestTrue(TEXT("compte : la loi a change"), World.BondStats.Out[(int32)EBondEnd::LawChanged] > 0);
	return SocTestOk(*this, World);
}

SOC_TEST(FSocTestBarb, "BondOnlyBarbarous")
bool FSocTestBarb::RunTest(const FString&)
{
	for (const bool bBarbarous : { false, true })
	{
		FSimWorld World;
		SocTestWorld(World, 5206, 50, bBarbarous);
		SocTestDays(World, 3);
		TArray<FNpcId> Who;
		SocTestAdults(World, 2, Who);
		if (!TestEqual(TEXT("deux adultes"), Who.Num(), 2)) { return false; }
		TestEqual(TEXT("lier quelqu'un"), BindPerson(World, Who[0], Who[1], EBondKind::Slave, EBondCause::Sentence), bBarbarous);
		TestEqual(TEXT("le lien existe"), IsThrall(World, Who[0]), bBarbarous);
		if (!bBarbarous) { continue; }
		if (!SocTestOk(*this, World)) { return false; }
		World.Realm.Here.Def.Learning = World.Realm.Here.Def.Tolerance = 60;
		World.Realm.States[World.Realm.Mine].Def.Learning = World.Realm.States[World.Realm.Mine].Def.Tolerance = 60;
		SocTestDays(World, 2);
		TestFalse(TEXT("la loi a change : libre"), IsThrall(World, Who[0]));
		if (!SocTestOk(*this, World)) { return false; }
	}
	return true;
}

// Une personne n'est ni une marchandise, ni une ligne de stock, ni de l'argent.
SOC_TEST(FSocTestGood, "PersonIsNeverGood")
bool FSocTestGood::RunTest(const FString&)
{
	FSimWorld World;
	SocTestWorld(World, 5207, 50, true);
	SocTestDays(World, 3);
	TArray<FNpcId> Who;
	SocTestAdults(World, 2, Who);
	if (Who.Num() < 2) { return false; }
	int32 Lines = 0;
	for (const FSimLocation& L : World.Locations) { Lines += L.Stock.Num(); }
	const int64 Money = TotalMoney(World);
	const int32 Liked = GetOpinion(World, Who[0], Who[1], World.Now);
	const int32 Goods = World.Ledger.Num();
	TestTrue(TEXT("lie"), BindPerson(World, Who[0], Who[1], EBondKind::Slave, EBondCause::Debt));
	int32 After = 0;
	for (const FSimLocation& L : World.Locations) { After += L.Stock.Num(); }
	TestEqual(TEXT("aucune ligne de stock"), After, Lines);
	TestEqual(TEXT("aucune marchandise de plus"), World.Ledger.Num(), Goods);
	TestEqual(TEXT("aucun denier de plus"), TotalMoney(World), Money);
	TestTrue(TEXT("il a toujours sa maison et ses pensees"), World.FindNpc(Who[0])->State.Home.IsValid() && GetOpinion(World, Who[0], Who[1], World.Now) <= Liked - 40);
	return SocTestOk(*this, World);
}

// Moins de seize ans : jamais, par aucune voie.
SOC_TEST(FSocTestMinor, "MinorNeverTraded")
bool FSocTestMinor::RunTest(const FString&)
{
	const FBondageRules X;
	for (int32 Age = 0; Age < 16; ++Age) { FBindView V; V.PersonAge = Age; V.bBarbarous = true; TestFalse(FString::Printf(TEXT("%d ans"), Age), MayBind(X, V)); }
	FSimWorld World;
	SocTestWorld(World, 5208, 60, true);
	SocTestDays(World, 3);
	TArray<FNpcId> Who;
	SocTestAdults(World, 1, Who);
	int32 Minors = 0;
	for (int32 i = 0; Who.Num() > 0 && i < World.Population.Num(); ++i)
	{
		const FNpcRecord& R = World.Population[i];
		if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) >= 16) { continue; }
		++Minors;
		for (int32 c = 0; c < (int32)EBondCause::Count; ++c) { TestFalse(TEXT("un enfant n'est jamais lie"), BindPerson(World, R.Identity.Id, Who[0], EBondKind::Slave, (EBondCause)c)); }
	}
	TestTrue(TEXT("il y avait des enfants"), Minors > 10);
	return SocTestOk(*this, World);
}

// Ni l'ecole, ni la culture, ni le sexe n'entrent dans la regle : on change tout cela, la reponse reste la meme.
SOC_TEST(FSocTestOrigin, "BondIgnoresOrigin")
bool FSocTestOrigin::RunTest(const FString&)
{
	FSimWorld World;
	SocTestWorld(World, 5209, 60, true);
	SocTestDays(World, 3);
	TArray<FNpcId> Who;
	SocTestAdults(World, 21, Who);
	if (!TestEqual(TEXT("vingt et une personnes"), Who.Num(), 21)) { return false; }
	const FNpcId Holder = Who.Pop();
	TSet<uint8> Schools, Sexes;
	for (const FNpcId Id : Who)
	{
		const FSimFaith* F = FaithOf(World, *World.FindNpc(Id));
		Schools.Add(F ? F->School : 0);
		Sexes.Add((uint8)World.FindNpc(Id)->Identity.Sex);
		TestTrue(TEXT("la meme reponse pour tous"), BindPerson(World, Id, Holder, EBondKind::Serf, EBondCause::Sentence));
		TestEqual(TEXT("le meme prix pour tous"), FindBond(World, Id)->Ransom, FindBond(World, Who[0])->Ransom);
	}
	TestTrue(TEXT("ils etaient vraiment differents"), Schools.Num() >= 2 && Sexes.Num() >= 2);
	return SocTestOk(*this, World);
}

// Fuir : la note suit le courage, l'espoir et l'aide. Et celui qui passe la frontiere est libre, avec les siens.
SOC_TEST(FSocTestFlee, "FleeAcrossBorder")
bool FSocTestFlee::RunTest(const FString&)
{
	FFleeView V;
	V.Hope = 50;
	const int32 Base = FleeNote(V);
	V.Courage = 60;      TestTrue(TEXT("le courage pousse"), FleeNote(V) > Base);
	V.bHelped = true;    const int32 Helped = FleeNote(V);
	V.Family = 3;        TestTrue(TEXT("des enfants a emmener retiennent"), FleeNote(V) < Helped);

	FSimWorld World;
	SocTestWorld(World, 5210, 60, true, true, [](FSimWorldConfig& C) { C.Society.Bond.FleeFrom = -5000; C.Society.Bond.CaughtPerMille = -5000; C.Society.Bond.FreePerMille = 0; });
	SocTestDays(World, 3);
	TArray<FNpcId> Who;
	SocTestAdults(World, 6, Who);
	if (!TestEqual(TEXT("six adultes"), Who.Num(), 6)) { return false; }
	const FNpcId Holder = Who.Pop();
	for (const FNpcId Id : Who) { TestTrue(TEXT("lie"), BindPerson(World, Id, Holder, EBondKind::Slave, EBondCause::Debt)); }
	SocTestDays(World, 45);
	TestTrue(TEXT("quelqu'un a passe la frontiere"), World.BondStats.Out[(int32)EBondEnd::Fled] > 0);
	AddInfo(World.BondStats.Escape);
	for (const FNpcId Id : Who)
	{
		const FNpcRecord* R = World.FindNpc(Id);
		if (!R || R->State.bPresent || !R->State.bAlive) { continue; }
		TestFalse(TEXT("parti : plus aucun lien"), IsThrall(World, Id));
		for (const FNpcRecord& C : World.Population) { TestFalse(TEXT("aucun enfant laisse derriere"), IsSimulatedNpc(C) && C.State.Home == R->State.Home && C.GetAgeYears(World.Now) < 16); }
	}
	return SocTestOk(*this, World);
}

// Une sauvegarde prise pendant l'assemblee, avec quelqu'un en fuite, continue exactement pareil.
SOC_TEST(FSocTestSave, "SaveLoad")
bool FSocTestSave::RunTest(const FString&)
{
	auto Tune = [](FSimWorldConfig& C) { C.Society.Bond.FleeFrom = -5000; C.Society.Bond.CaughtPerMille = -5000; C.Society.Bond.FreePerMille = 0; C.Society.Bond.FleeDays = 200; };
	FSimWorld A;
	SocTestWorld(A, 5211, 60, true, true, Tune);
	SocTestDays(A, 1);                                            // lies avant le 3 du mois : le jour ou l'on tente de partir
	TArray<FNpcId> Who;
	SocTestAdults(A, 4, Who);
	if (Who.Num() < 4) { return false; }
	for (int32 k = 0; k < 3; ++k) { BindPerson(A, Who[k], Who[3], EBondKind::Slave, EBondCause::Debt); }
	AdvanceSimTo(A, A.Now + 12 * 3600);                           // a midi : une assemblee dure de quinze a dix-sept heures
	for (int32 Day = 0; Day < 130 && A.Assembly.Day == 0; ++Day) { SocTestDays(A, 1); }
	if (!TestTrue(TEXT("une assemblee est annoncee"), A.Assembly.Day != 0)) { return false; }
	AdvanceSimTo(A, (FSimTime)A.Assembly.Day * SimTime::Day + 16 * 3600);   // les gens sont sur la place, le vote n'a pas eu lieu
	TestTrue(TEXT("une assemblee est en cours"), A.Assembly.Day != 0 && A.Assembly.Topic != 0);
	TestTrue(TEXT("quelqu'un est en fuite"), A.Bonds.ContainsByPredicate([](const FSimBond& B) { return B.State == (uint8)EBondState::Fleeing; }));
	TestTrue(TEXT("il y a des groupes"), A.Groups.Num() > 0);
	// Une confrerie de ceux qui honorent plusieurs ecoles : ce rang n'a pas de fiche, et il se perdait au chargement.
	const uint32 Many = NewGroupId(A);
	AddGroup(A, Many, EGroupKind::Brotherhood, Who[0], FLocationId()).School = FaithSchool::Many;
	for (int32 k = 0; k < 3; ++k) { JoinGroup(A, Who[k], Many); }
	TArray<uint8> Bytes, Right;
	SocTestSave(A, Bytes);
	FSimWorld B;
	SocTestWorld(B, 5211, 60, true, true, Tune);
	FMemoryReader Reader(Bytes, true);
	if (!TestTrue(TEXT("charger"), SerializeSimWorld(Reader, B))) { return false; }
	SocTestSave(B, Right);
	TestTrue(TEXT("relue puis resauvee : les memes octets"), Bytes == Right);
	for (int32 g = 0; g < A.Groups.Num() && g < B.Groups.Num(); ++g) { TestTrue(TEXT("le meme groupe en memoire"), FMemory::Memcmp(&A.Groups[g], &B.Groups[g], sizeof(FSimGroup)) == 0); }
	SocTestDays(A, 40);
	SocTestDays(B, 40);
	SocTestSave(A, Bytes);
	SocTestSave(B, Right);
	TestTrue(TEXT("quarante jours plus tard, les deux mondes sont identiques"), Bytes == Right);
	return SocTestOk(*this, B);
}

// Toutes les portes d'entree et de sortie : la peine, la route, la paie, le rachat. Et ce que le joueur y perd.
SOC_TEST(FSocTestDoors, "BondDoors")
bool FSocTestDoors::RunTest(const FString&)
{
	for (const bool bBarbarous : { false, true })
	{
		FSimWorld World;
		SocTestWorld(World, 5212, 60, bBarbarous, true, [](FSimWorldConfig& C) { C.Society.Bond.CapturePerMille = 1000; C.Society.Bond.FleeFrom = 9999; C.Society.Bond.FreePerMille = 0; });
		SocTestDays(World, 3);
		TArray<FNpcId> Who;
		SocTestAdults(World, 4, Who);
		if (!TestEqual(TEXT("quatre adultes"), Who.Num(), 4)) { return false; }
		for (const FNpcRecord& R : World.Population) { if (FSimLocation* L = IsSimulatedNpc(R) ? SimStock::Find(World, R.State.Home) : nullptr) { World.InitialMoneyTotal += 20000; L->Money += 20000; } }
		TestEqual(TEXT("vendu sur la route : dans un pays barbare seulement"), CaptureTraveller(World, Who[0], World.Eco.Hall) && IsThrall(World, Who[0]), bBarbarous);
		if (!bBarbarous) { if (!SocTestOk(*this, World)) { return false; } continue; }
		const FNpcRecord& T = *World.FindNpc(Who[0]);
		TestTrue(TEXT("sa paie va chez un autre"), PaidTo(World, T) != T.State.Home);
		TestTrue(TEXT("il peut ralentir"), ThrallWorkPerMille(World, T) < 1000 && ThrallWorkPerMille(World, T) >= 350);
		TestFalse(TEXT("sa maison ne part pas a sa guise"), FamilyLeaves(World, T.State.Home));
		if (!SocTestOk(*this, World)) { return false; }
		TestTrue(TEXT("un numero inconnu ne fait rien"), PlayerRansoms(World, Who[1], Who[0], true) == EBondDeal::Unknown);   // un habitant n'est pas un joueur
		TestTrue(TEXT("il est toujours lie"), IsThrall(World, Who[0]));
	}
	return true;
}

// Monter demande trois ans, une place et un accord. Tomber demande un an.
SOC_TEST(FSocTestRank, "RiseSlowFallFast")
bool FSocTestRank::RunTest(const FString&)
{
	const FRankRules X;
	FRankView V;
	V.bFreePlace = V.bAgreed = true;
	V.Good = 2;           TestTrue(TEXT("deux ans : pas encore"), NextRank(X, V) == ERank::Common);
	V.Good = 3;           TestTrue(TEXT("trois ans : il monte"), NextRank(X, V) == ERank::Notable);
	V.bFreePlace = false; TestTrue(TEXT("aucune place : non"), NextRank(X, V) == ERank::Common);
	V.bFreePlace = true; V.bAgreed = false; TestTrue(TEXT("aucun accord : non"), NextRank(X, V) == ERank::Common);
	FRankView N;
	N.Rank = ERank::Notable; N.Good = 10; N.Bad = 1;
	TestTrue(TEXT("un an suffit pour tomber"), NextRank(X, N) == ERank::Common);
	return true;
}

#endif
