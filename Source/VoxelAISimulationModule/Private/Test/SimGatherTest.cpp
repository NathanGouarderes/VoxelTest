#include "Misc/AutomationTest.h"
#include "Algo/BinarySearch.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Sim/SimWorld.h"
#include "Sim/SimAssembly.h"
#include "Sim/SimCalendar.h"
#include "Sim/SimDailyLife.h"
#include "Sim/SimFaith.h"
#include "Sim/SimFeast.h"
#include "Sim/SimGather.h"
#include "Sim/SimHeard.h"
#include "Sim/SimNames.h"
#include "Sim/SimPlayers.h"
#include "Sim/SimTalk.h"
#include "Sim/SimTown.h"

#if WITH_DEV_AUTOMATION_TESTS

// Phase 11E : ce que l'on voit et ce que l'on entend. Noms prefixes "GthTest".
namespace
{
	void GthTestWorld(FSimWorld& World, uint64 Seed, int32 Households)
	{
		FPopulationGenParams P;
		P.WorldSeed = Seed; P.TownId = 12; P.Culture.Value = 1; P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
		FSimWorldConfig Config;
		Config.Catalog = LoadDefaultSimCatalog();
		Config.DailyLife.bUseUtility = true;
		Config.TownSeeds = MakeTestTowns(Seed, FIntPoint(Config.Town.OriginMeters.X, Config.Town.OriginMeters.Y), 8);
		Config.Realm.bCourts = false;
		CreateSimWorld(World, P, FSimRules(), Households, Config);
		EnableDailyLife(World);
	}
	void GthTestSave(const FSimWorld& World, TArray<uint8>& Out) { Out.Reset(); FMemoryWriter W(Out, true); SerializeSimWorld(W, const_cast<FSimWorld&>(World)); }
	const FSimGatherView* GthTestFind(const TArray<FSimGatherView>& Views, EGatherKind Kind) { return Views.FindByPredicate([Kind](const FSimGatherView& V) { return V.Kind == Kind; }); }
	int32 GthTestCount(const FSimGatherView& V, EGatherPose Pose) { int32 N = 0; for (const FSimGatherPerson& P : V.People) { N += P.Pose == (uint8)Pose ? 1 : 0; } return N; }

	/** Jusqu'a la prochaine assemblee, a cette minute du jour. */
	bool GthTestToAssembly(FSimWorld& World, int32 Minute)
	{
		auto When = [&World, Minute]() { return (FSimTime)World.Assembly.Day * SimTime::Day + Minute * 60; };
		for (int32 Day = 0; Day < 300 && (World.Assembly.Day == 0 || When() < World.Now); ++Day) { AdvanceSimTo(World, (World.Now / SimTime::Day + 1) * SimTime::Day + 4 * 3600); }
		if (World.Assembly.Day == 0 || When() < World.Now) { return false; }
		AdvanceSimTo(World, When());
		return true;
	}

	FNpcId GthTestPlayer(FSimWorld& World) { return RegisterPlayerCharacter(World, FGuid(1, 2, 3, 4), ENpcSex::Male); }
}

#define GTH_TEST(Class, Name) IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "VoxelSim.Gather." Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

GTH_TEST(FGthTestVote, "VoteIsVisibleVote")
bool FGthTestVote::RunTest(const FString&)
{
	FSimWorld World;
	GthTestWorld(World, 6203, 150);      // plus de quatre cents personnes : la liste est coupee, les mains doivent rester
	const FAssemblyRules& X = World.Society.Assembly;
	if (!TestTrue(TEXT("une assemblee est annoncee"), GthTestToAssembly(World, X.EndMinute - 30))) { return false; }
	TArray<FSimGatherView> Views;
	GatherView::Collect(World, Views);
	const FSimGatherView* Before = GthTestFind(Views, EGatherKind::Assembly);
	if (!TestNotNull(TEXT("on la voit"), Before)) { return false; }
	TestFalse(TEXT("pas encore votee"), Before->bVoted);
	TestEqual(TEXT("aucune main avant le vote"), GthTestCount(*Before, EGatherPose::HandUp), 0);
	TestEqual(TEXT("un seul parle"), GthTestCount(*Before, EGatherPose::Lead), 1);
	AdvanceSimTo(World, (World.Now / SimTime::Day) * SimTime::Day + (X.EndMinute - 5) * 60);
	GatherView::Collect(World, Views);
	const FSimGatherView* After = GthTestFind(Views, EGatherKind::Assembly);
	if (!TestNotNull(TEXT("ils sont encore la"), After)) { return false; }
	TestTrue(TEXT("votee"), After->bVoted);
	AddInfo(FString::Printf(TEXT("%d presents, %d mains levees ; vote de la simulation : %d pour, %d contre"), After->Total, GthTestCount(*After, EGatherPose::HandUp), World.Assembly.Yes, World.Assembly.No));
	TestTrue(TEXT("il en vient plus que l'on n'en montre"), After->Total > GatherView::MaxPeople && After->People.Num() == GatherView::MaxPeople);
	TestEqual(TEXT("autant de mains que de voix pour"), GthTestCount(*After, EGatherPose::HandUp), (int32)World.Assembly.Yes);
	for (const FSimGatherPerson& P : After->People) { if (P.Pose == (uint8)EGatherPose::HandUp && Algo::BinarySearch(World.AssemblyStats.Hands, P.Npc) == INDEX_NONE) { AddError(TEXT("une main qui n'a pas vote oui")); } }
	return true;
}

GTH_TEST(FGthTestLead, "SomeoneLeads")
bool FGthTestLead::RunTest(const FString&)
{
	// Cinq cents personnes devant personne : il arrive parfois en retard, mais a dix heures moins le quart il doit etre la.
	int32 Seen = 0, Led = 0, Late = 0;
	FString Why;
	for (int32 k = 0; k < 6; ++k)
	{
		FSimWorld World;
		GthTestWorld(World, 6220 + k, 90);
		for (int32 Day = 0; Day < 70; ++Day)
		{
			const FSimTime Dawn = (World.Now / SimTime::Day + 1) * SimTime::Day;
			AdvanceSimTo(World, Dawn + (9 * 60 + 45) * 60);
			TArray<FSimGatherView> Views;
			GatherView::Collect(World, Views);
			const FSimGatherView* V = GthTestFind(Views, EGatherKind::Ceremony);
			if (!V || V->Total < 40) { continue; }
			++Seen;
			if (GthTestCount(*V, EGatherPose::Lead) > 0) { ++Led; continue; }
			const FNpcRecord* R = World.FindNpc(FindClergy(World));
			Why += R ? FString::Printf(TEXT(" [%d activite %d du %lld au %lld min, la-bas %d]"), k, (int32)R->State.Activity.Type, (R->State.Activity.Start - Dawn) / 60, (R->State.Activity.End - Dawn) / 60, V->Total) : TEXT(" [personne]");
			AdvanceSimTo(World, Dawn + (10 * 60) * 60);
			GatherView::Collect(World, Views);
			V = GthTestFind(Views, EGatherKind::Ceremony);
			Late += V && GthTestCount(*V, EGatherPose::Lead) > 0 ? 1 : 0;
		}
	}
	AddInfo(FString::Printf(TEXT("%d ceremonies vues a 9 h 45, %d menees ; %d fois il n'arrive qu'avant 10 h.%s"), Seen, Led, Late, *Why));
	TestTrue(TEXT("presque toujours, quelqu'un mene"), Seen > 20 && Led * 100 >= Seen * 95);
	return true;
}

GTH_TEST(FGthTestRead, "SeeingChangesNothing")
bool FGthTestRead::RunTest(const FString&)
{
	FSimWorld World;
	GthTestWorld(World, 6204, 60);
	TArray<uint8> Before, After;
	int32 Seen[(int32)EGatherKind::Count] = {};
	for (int32 Hour = 0; Hour < 24 * 45; ++Hour)
	{
		AdvanceSimTo(World, World.Now + 3600);
		const int32 H = (int32)((World.Now % SimTime::Day) / 3600);
		if (H < 8 || H > 21) { continue; }
		TArray<FSimGatherView> Views;
		const bool bCheck = Hour % 50 == 0;
		if (bCheck) { GthTestSave(World, Before); }
		GatherView::Collect(World, Views);
		if (bCheck) { GthTestSave(World, After); TestTrue(TEXT("lecture seule"), Before == After); }
		for (const FSimGatherView& V : Views)
		{
			++Seen[(int32)V.Kind];
			TestTrue(TEXT("jamais plus de gens que de presents"), V.People.Num() <= V.Total && V.People.Num() <= GatherView::MaxPeople);
			// Qui fait semblant porte l'embleme de tout le monde : rien ne le trahit.
			for (const FSimGatherPerson& P : V.People)
			{
				const FNpcRecord* R = World.FindNpc(FNpcId(P.Npc));
				const FSimFaith* F = R ? FaithOf(World, *R) : nullptr;
				const FSchoolDef* Main = F && F->Has(FaithFlag::Pretends) ? SchoolDef(World, World.Cult.Dominant) : nullptr;
				if (Main) { TestEqual(TEXT("embleme de tout le monde"), (int32)P.Badge, FindOutfit(Main->Id)); }
			}
		}
	}
	AddInfo(FString::Printf(TEXT("heures vues : %d de ceremonie, %d d'assemblee, %d de fete"), Seen[1], Seen[2], Seen[3]));
	TestTrue(TEXT("des ceremonies"), Seen[(int32)EGatherKind::Ceremony] > 0);
	TestTrue(TEXT("des fetes"), Seen[(int32)EGatherKind::Feast] > 0);
	return true;
}

GTH_TEST(FGthTestSpeech, "ThreeTextsEach")
bool FGthTestSpeech::RunTest(const FString&)
{
	TSet<FString> All[2];
	auto Three = [&](const FString& Stem)
	{
		for (int32 l = 0; l < 2; ++l) for (int32 v = 1; v <= 3; ++v)
		{
			const TCHAR* Language = l == 0 ? TEXT("fr") : TEXT("en");
			const FString Key = FString::Printf(TEXT("%s.%d"), *Stem, v);
			if (!HasSimName(Language, Key)) { AddError(FString::Printf(TEXT("%s manque en %s"), *Key, Language)); continue; }
			const FString Text = SimNameTextIn(Language, Key);
			TestTrue(FString::Printf(TEXT("%s : 160 caracteres au plus"), *Key), Text.Len() >= 20 && Text.Len() <= 160);
			bool bNumber = false;
			for (const TCHAR C : Text) { bNumber |= FChar::IsDigit(C) != 0; }
			TestFalse(FString::Printf(TEXT("%s : aucun chiffre"), *Key), bNumber);
			bool bTwice = false;
			All[l].Add(Text, &bTwice);
			TestFalse(FString::Printf(TEXT("%s : deja dit ailleurs"), *Key), bTwice);
		}
	};
	const TSharedPtr<const FSchoolBook> Book = LoadDefaultSchools();
	for (const FSchoolDef& S : Book->List) { Three(TEXT("Speech.Open.") + S.Id.ToString()); Three(TEXT("Speech.Pray.") + S.Id.ToString()); }
	for (int32 k = 0; k < 4; ++k) { Three(FString::Printf(TEXT("Speech.Sermon.%d"), k)); }
	for (int32 t = 1; t < (int32)ETopic::Count; ++t) { Three(FString::Printf(TEXT("Speech.Assembly.%d.For"), t)); Three(FString::Printf(TEXT("Speech.Assembly.%d.Against"), t)); }
	AddInfo(FString::Printf(TEXT("%d textes par langue"), All[0].Num()));
	return true;
}

GTH_TEST(FGthTestHeard, "HeardPageKeepsWhoAndWhen")
bool FGthTestHeard::RunTest(const FString&)
{
	FSimWorld World;
	GthTestWorld(World, 6205, 30);
	const FNpcId Me = GthTestPlayer(World);
	const FNpcId A = World.Population[0].Identity.Id, B = World.Population[1].Identity.Id;
	FSimHeard H;
	H.Player = Me; H.Who = A; H.About = B; H.School = TEXT("KiHarmony"); H.Kind = (uint8)EHeard::Fact; H.Subject = (uint8)EFactType::SawSign; H.Side = 1;
	Heard::Keep(World, H);
	AdvanceSimTo(World, World.Now + 3 * SimTime::Day);
	Heard::Keep(World, H);
	TArray<FSimHeard> Mine;
	Heard::Of(World, Me, Mine);
	if (!TestEqual(TEXT("la meme chose de la meme personne : une ligne"), Mine.Num(), 1)) { return false; }
	TestEqual(TEXT("avec la date du jour"), Mine[0].Day, (int32)(World.Now / SimTime::Day));
	FSimHeard Other = H;
	Other.Who = B; Other.Side = -1;
	Heard::Keep(World, Other);
	Heard::Of(World, Me, Mine);
	TestEqual(TEXT("les deux versions restent"), Mine.Num(), 2);
	TestTrue(TEXT("et sont reconnues contraires"), Heard::Contrary(Mine[0], Mine[1]));
	FSimHeard Npc = H;
	Npc.Player = A;
	Heard::Keep(World, Npc);
	TestEqual(TEXT("un habitant n'a pas de page"), World.Heard.Num(), 2);
	for (int32 k = 0; k < 300; ++k) { FSimHeard X = H; X.Kind = (uint8)EHeard::Opening; X.Subject = (uint8)(k % 250); X.Variant = (uint8)(k / 250); Heard::Keep(World, X); }
	Heard::Of(World, Me, Mine);
	TestEqual(TEXT("bornee"), Mine.Num(), Heard::MaxPerPlayer);

	TArray<uint8> Bytes, Again;
	GthTestSave(World, Bytes);
	FSimWorld Back;
	GthTestWorld(Back, 6205, 30);
	{ FMemoryReader R(Bytes, true); TestTrue(TEXT("relu"), SerializeSimWorld(R, Back)); }
	GthTestSave(Back, Again);
	TestTrue(TEXT("sauvegarde identique"), Bytes == Again);

	// Personne d'autre que le joueur ne la lit : deux villages, l'un avec une page pleine, vivent la meme vie.
	FSimWorld Plain;
	GthTestWorld(Plain, 6205, 30);
	{ FMemoryReader R(Bytes, true); SerializeSimWorld(R, Plain); }
	Plain.Heard.Empty();
	AdvanceSimTo(Plain, Plain.Now + 60 * SimTime::Day);
	AdvanceSimTo(Back, Back.Now + 60 * SimTime::Day);
	Back.Heard.Empty();
	GthTestSave(Plain, Bytes);
	GthTestSave(Back, Again);
	TestTrue(TEXT("aucune regle ne lit la page"), Bytes == Again);
	return true;
}

GTH_TEST(FGthTestStranger, "StrangerIsNoticed")
bool FGthTestStranger::RunTest(const FString&)
{
	FSimWorld World;
	GthTestWorld(World, 6206, 60);
	const FNpcId Me = GthTestPlayer(World);
	TestEqual(TEXT("hors d'une ceremonie, personne"), Heard::NoticeStranger(World, Me), 0);
	int32 There = 0;
	for (int32 Day = 0; Day < 30 && There < 10; ++Day)
	{
		AdvanceSimTo(World, (World.Now / SimTime::Day + 1) * SimTime::Day + 9 * 3600 + 1800);
		There = 0;
		for (const FNpcRecord& R : World.Population) { There += IsSimulatedNpc(R) && R.State.Activity.Type == ENpcActivity::Ceremony && R.State.Activity.Arrive <= World.Now ? 1 : 0; }
	}
	if (!TestTrue(TEXT("une ceremonie"), There >= 10)) { return false; }
	TArray<int32> Before;
	for (const FNpcRecord& R : World.Population) { Before.Add(GetOpinion(World, R.Identity.Id, Me, World.Now)); }
	TestEqual(TEXT("trois le remarquent"), Heard::NoticeStranger(World, Me), 3);
	int32 Know = 0;
	for (int32 i = 0; i < World.Population.Num(); ++i)
	{
		for (const FSimFact& F : FactsOf(World, World.Population[i].Identity.Id)) { Know += F.Type == EFactType::StrangerAtPrayer && F.Subject == Me ? 1 : 0; }
		TestEqual(TEXT("sans jugement"), GetOpinion(World, World.Population[i].Identity.Id, Me, World.Now), Before[i]);
	}
	TestEqual(TEXT("trois carnets"), Know, 3);
	return true;
}

GTH_TEST(FGthTestSave, "SaveMidEverything")
bool FGthTestSave::RunTest(const FString&)
{
	// Au milieu d'une ceremonie, d'une assemblee, d'une fete : la partie relue vit la meme suite.
	int32 Done = 0;
	for (const EGatherKind Kind : { EGatherKind::Ceremony, EGatherKind::Assembly, EGatherKind::Feast })
	{
		FSimWorld A;
		GthTestWorld(A, 6207, 60);
		bool bThere = false;
		for (int32 Half = 0; Half < 48 * 160 && !bThere; ++Half)
		{
			AdvanceSimTo(A, A.Now + 1800);
			TArray<FSimGatherView> Views;
			GatherView::Collect(A, Views);
			bThere = GthTestFind(Views, Kind) != nullptr;
		}
		if (!TestTrue(FString::Printf(TEXT("%s trouvee"), GatherView::KindName(Kind)), bThere)) { continue; }
		TArray<uint8> Bytes, After, Same;
		GthTestSave(A, Bytes);
		FSimWorld B;
		GthTestWorld(B, 6207, 60);
		{ FMemoryReader R(Bytes, true); if (!TestTrue(TEXT("relu"), SerializeSimWorld(R, B))) { continue; } }
		AdvanceSimTo(A, A.Now + 20 * SimTime::Day);
		AdvanceSimTo(B, B.Now + 20 * SimTime::Day);
		GthTestSave(A, After);
		GthTestSave(B, Same);
		TestTrue(FString::Printf(TEXT("meme suite apres %s"), GatherView::KindName(Kind)), After == Same);
		++Done;
	}
	TestEqual(TEXT("les trois"), Done, 3);
	return true;
}

#endif
