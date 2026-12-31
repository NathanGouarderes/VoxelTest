#include "Misc/AutomationTest.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Sim/SimWorld.h"
#include "Sim/SimDailyLife.h"
#include "Sim/SimCalendar.h"
#include "Sim/SimRealm.h"
#include "Sim/SimTown.h"

#if WITH_DEV_AUTOMATION_TESTS

// Phase 11B : les pays, les lois, les cours, la persecution. Noms prefixes "RlmTest".
namespace
{
	/** Un pays unique, choisi, et ses trois voisins ordinaires. */
	TSharedPtr<const FCountryBook> RlmTestBook(ERegime Regime, int32 Learning, int32 Tolerance)
	{
		TSharedPtr<FCountryBook> Book = MakeShared<FCountryBook>();
		for (int32 k = 0; k < 4; ++k)
		{
			FCountryDef A;
			A.Id = *FString::Printf(TEXT("Pays%d"), k); A.Name = A.Id.ToString();
			A.Learning = k == 0 ? Learning : 50; A.Tolerance = k == 0 ? Tolerance : 50;
			A.Regime = k == 0 ? Regime : (ERegime)k;
			Book->List.Add(A);
		}
		return Book;
	}

	void RlmTestWorld(FSimWorld& World, uint64 Seed, int32 Households = 50, TFunction<void(FSimWorldConfig&)> Tune = nullptr)
	{
		FPopulationGenParams P;
		P.WorldSeed = Seed; P.TownId = 11; P.Culture.Value = 1; P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
		FSimWorldConfig Config;
		Config.Catalog = LoadDefaultSimCatalog();
		Config.DailyLife.bUseUtility = true;
		Config.TownSeeds = MakeTestTowns(Seed, FIntPoint(Config.Town.OriginMeters.X, Config.Town.OriginMeters.Y), 8);
		if (Tune) { Tune(Config); }
		CreateSimWorld(World, P, FSimRules(), Households, Config);
		EnableDailyLife(World);
	}

	int32 RlmTestLiving(const FSimWorld& World)
	{
		int32 N = 0;
		for (const FNpcRecord& R : World.Population) { N += IsSimulatedNpc(R) ? 1 : 0; }
		return N;
	}

	int32 RlmTestCourts(const FSimWorld& World)
	{
		int32 N = 0;
		for (int32 c = 0; c < World.Realm.States.Num(); ++c) { N += CourtOf(World, c) ? 1 : 0; }
		return N;
	}

	void RlmTestDays(FSimWorld& World, int32 Days) { AdvanceSimTo(World, World.Now + (FSimTime)Days * SimTime::Day); }

	bool RlmTestOk(FAutomationTestBase& T, const FSimWorld& World)
	{
		FString Error;
		bool bOk = CheckSimInvariants(World, Error);
		T.TestTrue(FString::Printf(TEXT("monde coherent %s"), *Error), bOk);
		for (int32 c = 0; c < World.Realm.States.Num(); ++c)
		{
			const FSimWorld* Court = CourtOf(World, c);
			if (!Court) { continue; }
			const bool bCourt = CheckSimInvariants(*Court, Error);
			T.TestTrue(FString::Printf(TEXT("cour %d coherente %s"), c, *Error), bCourt);
			bOk &= bCourt;
		}
		return bOk;
	}

	void RlmTestSave(const FSimWorld& World, TArray<uint8>& Out)
	{
		Out.Reset();
		FMemoryWriter W(Out, true);
		SerializeSimWorld(W, const_cast<FSimWorld&>(World));
	}

	/** Le pays du village persecute la religion la plus repandue qui n'est pas la sienne. Rend le nombre de personnes visees. */
	int32 RlmTestHunt(FSimWorld& World, int32 Level)
	{
		int32 By[4] = {};
		for (const FNpcRecord& R : World.Population)
		{
			const FSimFaith* F = FaithOf(World, R);
			if (IsSimulatedNpc(R) && F && SchoolDef(World, F->School)) { ++By[FMath::Clamp((int32)PowerOfSchool(World, F->School), 0, 3)]; }
		}
		FSimCountryState& S = World.Realm.States[World.Realm.Mine];
		// L'ecole officielle : la plus suivie parmi celles qui ont le droit de commencer.
		int32 Best = -1, Most = -1;
		TArray<int32> Count;
		Count.SetNumZeroed(World.Schools->List.Num() + 1);
		for (const FSimFaith& F : World.Faiths) { if (Count.IsValidIndex(F.School)) { ++Count[F.School]; } }
		for (int32 s = 1; s < Count.Num(); ++s) { if (MayStartReligiousHostility(World, (uint8)s) && Count[s] > Most) { Best = s; Most = Count[s]; } }
		if (Best < 0) { return 0; }
		S.School = World.Schools->List[Best - 1].Id;
		const int32 His = (int32)PowerOfSchool(World, (uint8)Best);
		int32 Target = 0;
		for (int32 p = 1; p < 4; ++p) { if (p != His && (Target == 0 || By[p] > By[Target])) { Target = p; } }
		for (int32 k = 1; k <= Level; ++k) { DecideLaw(World, World.Realm.Mine, ELaw::Persecution, k, ELawReason::Command, 0, (uint8)Target); RlmTestDays(World, MessengerDays(World, S.Capital) + 2); }
		int32 N = 0;
		for (const FNpcRecord& R : World.Population) { N += IsHunted(World, R) ? 1 : 0; }
		return N;
	}
}

#define RLM_TEST(Class, Name) IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "VoxelSim.Realm." Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

// La table des regimes : une ligne par sujet, et quatre reponses differentes quelque part.
RLM_TEST(FRlmTestTable, "WhoDecidesTable")
bool FRlmTestTable::RunTest(const FString&)
{
	TestTrue(TEXT("royaume : l'heritier"), WhoDecides(ERegime::Kingdom, EMatter::Sovereign) == ERole::Heir);
	TestTrue(TEXT("cite : les notables"), WhoDecides(ERegime::Council, EMatter::Sovereign) == ERole::Notables);
	TestTrue(TEXT("pouvoir religieux : le clerge"), WhoDecides(ERegime::Theocracy, EMatter::Sovereign) == ERole::Clergy);
	TestTrue(TEXT("clans : les anciens"), WhoDecides(ERegime::Clans, EMatter::Sovereign) == ERole::Elders);
	TSharedPtr<const FCountryBook> Book = LoadDefaultCountries();
	if (!TestTrue(TEXT("quatre pays"), Book.IsValid() && Book->List.Num() >= 4)) { return false; }
	int32 Barbarous = 0;
	uint32 Regimes = 0;
	for (const FCountryDef& C : Book->List) { Barbarous += IsBarbarous(C) ? 1 : 0; Regimes |= 1u << (int32)C.Regime; }
	TestTrue(TEXT("au moins un barbare"), Barbarous >= 1);
	TestEqual(TEXT("un pays par regime"), (int32)Regimes, 15);
	return true;
}

// Coupee, la phase n'existe pas : aucun pays, aucune cour, aucune loi.
RLM_TEST(FRlmTestOff, "OffIsPhase11A")
bool FRlmTestOff::RunTest(const FString&)
{
	FSimWorld World;
	RlmTestWorld(World, 5101, 40, [](FSimWorldConfig& C) { C.Realm.bEnabled = false; });
	RlmTestDays(World, 40);
	TestTrue(TEXT("les villes, elles, sont la"), World.Towns.Num() > 0);
	TestFalse(TEXT("pas de pays"), World.Realm.bSeeded);
	TestEqual(TEXT("pas de cour"), World.Realm.Courts.Num(), 0);
	TestEqual(TEXT("une loi est refusee"), (int32)DecideLaw(World, 0, ELaw::Tax, 60, ELawReason::Command), 0);
	return RlmTestOk(*this, World);
}

// L'argent change de monde, il ne nait pas : la somme de tous les mondes ne bouge pas.
RLM_TEST(FRlmTestMoney, "NothingLost")
bool FRlmTestMoney::RunTest(const FString&)
{
	FSimWorld World;
	RlmTestWorld(World, 5102, 60);
	const int64 Birth = MoneyOfAllWorlds(World);
	RlmTestDays(World, 2);
	TestEqual(TEXT("les cours naissent avec l'argent des villes"), MoneyOfAllWorlds(World), Birth);
	int64 Worst = 0;
	for (int32 k = 0; k < 20; ++k) { RlmTestDays(World, 37); Worst = FMath::Max(Worst, FMath::Abs(MoneyOfAllWorlds(World) - Birth)); }
	AddInfo(DescribeRealm(World));
	TestEqual(TEXT("vingt mesures en deux ans"), Worst, (int64)0);
	TestTrue(TEXT("de l'argent a circule"), World.RealmStats.Levy > 0 && World.RealmStats.Spent > 0);
	int32 Courts = 0;
	for (int32 c = 0; c < World.Realm.States.Num(); ++c)
	{
		const FSimWorld* Court = CourtOf(World, c);
		if (!Court) { continue; }
		++Courts;
		int32 People = 0, Starved = 0;
		for (const FNpcRecord& R : Court->Population) { People += IsSimulatedNpc(R) ? 1 : 0; }
		for (const FChronicleEntry& E : Court->Chronicle) { Starved += E.Type == EChronicleType::Famine ? 1 : 0; }
		TestTrue(FString::Printf(TEXT("cour %d : %d personnes"), c, People), People >= 20 && People <= 80);
		TestEqual(TEXT("aucune faim a la cour"), Starved, 0);
		TestTrue(TEXT("un souverain"), World.Realm.States[c].Ruler.IsValid());
	}
	int32 WithTown = 0;                                            // un pays sans ville proche n'a pas de cour
	for (const FSimCountryState& C : World.Realm.States) { WithTown += C.Capital != 0 ? 1 : 0; }
	TestEqual(TEXT("une cour par pays qui a une capitale"), Courts, WithTown);
	TestTrue(TEXT("au moins deux cours"), Courts >= 2);
	return RlmTestOk(*this, World);
}

// Le nombre de fils ne change pas un octet.
RLM_TEST(FRlmTestThreads, "CourtThreadsSameResult")
bool FRlmTestThreads::RunTest(const FString&)
{
	TArray<uint8> First, Next;
	for (const int32 Threads : { 0, 1, 2, 8 })
	{
		FSimWorld World;
		RlmTestWorld(World, 5103, 40, [Threads](FSimWorldConfig& C) { C.Realm.Threads = Threads; });
		RlmTestDays(World, 200);
		TestTrue(TEXT("il y a des cours a comparer"), RlmTestCourts(World) >= 2);
		RlmTestSave(World, Next);
		if (First.Num() == 0) { First = Next; TestTrue(TEXT("la sauvegarde contient les cours"), First.Num() > 1000); continue; }
		TestTrue(FString::Printf(TEXT("%d fils : le meme monde, au meme octet"), Threads), First == Next);
	}
	return true;
}

// Sauver pendant qu'une loi est sur la route, recharger : la suite est la meme.
RLM_TEST(FRlmTestSave, "SaveLoad")
bool FRlmTestSave::RunTest(const FString&)
{
	FSimWorld A;
	RlmTestWorld(A, 5104, 40);
	RlmTestDays(A, 33);
	if (!TestTrue(TEXT("les pays existent"), A.Realm.bSeeded)) { return false; }
	const int32 Mine = A.Realm.Mine, Before = A.Realm.Here.Def.HomeTax;
	const uint32 Law = DecideLaw(A, Mine, ELaw::Tax, A.Realm.States[Mine].Def.HomeTax + 5, ELawReason::Command);
	TestTrue(TEXT("la loi est decidee"), Law != 0);
	TestEqual(TEXT("le village suit encore l'ancienne"), A.Realm.Here.Def.HomeTax, Before);
	RealmReport(A, EMail::Riot, 1);                                // et une lettre part dans l'autre sens
	TArray<uint8> Bytes, Right;
	RlmTestSave(A, Bytes);
	FSimWorld B;
	RlmTestWorld(B, 5104, 40);
	FMemoryReader Reader(Bytes, true);
	if (!TestTrue(TEXT("charger"), SerializeSimWorld(Reader, B))) { return false; }
	RlmTestSave(B, Right);
	TestTrue(TEXT("relue puis resauvee : les memes octets"), Bytes == Right);
	RlmTestDays(A, 45);
	RlmTestDays(B, 45);
	RlmTestSave(A, Bytes);
	RlmTestSave(B, Right);
	TestTrue(TEXT("quarante-cinq jours plus tard, les deux mondes sont identiques"), Bytes == Right);
	TestEqual(TEXT("la loi est arrivee, ou le seigneur l'a cachee"), B.Realm.Here.Def.HomeTax == Before + 5 || B.RealmStats.Hidden + B.RealmStats.Ignored + A.RealmStats.Hidden + A.RealmStats.Ignored > 0, true);
	return RlmTestOk(*this, B);
}

// Une loi voyage, ne bouge que de cinq points, et une seule est decidee par an.
RLM_TEST(FRlmTestTravel, "LawTravels")
bool FRlmTestTravel::RunTest(const FString&)
{
	FSimWorld World;
	RlmTestWorld(World, 5105, 40, [](FSimWorldConfig& C) { C.Realm.HidePerMille = 0; C.Realm.IgnorePerMille = 0; });
	RlmTestDays(World, 3);
	if (!TestTrue(TEXT("les pays existent"), World.Realm.bSeeded)) { return false; }
	const int32 Mine = World.Realm.Mine;
	FSimCountryState& S = World.Realm.States[Mine];
	const int32 Old = S.Def.Learning;
	const uint32 Id = DecideLaw(World, Mine, ELaw::School, Old + 40, ELawReason::Command);
	TestEqual(TEXT("cinq points au plus"), World.Realm.States[Mine].Def.Learning, Old + 5);
	const FSimLaw Law = *World.Realm.Laws.FindByPredicate([Id](const FSimLaw& L) { return L.Id == Id; });
	const int32 Trip = Law.ArrivesDay - Law.Day;
	AddInfo(FString::Printf(TEXT("%d jours de route"), Trip));
	TestTrue(TEXT("un messager met au moins un jour"), Trip >= 1);
	TestEqual(TEXT("le jour meme, rien n'a change au village"), CountryOf(World).Learning, Old);
	AdvanceSimTo(World, (FSimTime)Law.ArrivesDay * SimTime::Day + 8 * SimTime::Hour);
	TestEqual(TEXT("une heure avant lui, non plus"), CountryOf(World).Learning, Old);
	AdvanceSimTo(World, World.Now + 2 * SimTime::Hour);
	TestEqual(TEXT("il l'a criee"), CountryOf(World).Learning, Old + 5);
	TestEqual(TEXT("un souverain n'en decide pas deux la meme annee"), (int32)DecideLaw(World, Mine, ELaw::Tax, 90, ELawReason::Debt), 0);

	// Vingt ans de lois : jamais deux en un an, jamais plus de cinq points.
	FSimWorld Long;
	RlmTestWorld(Long, 5106, 30);
	RlmTestDays(Long, 8 * 365);
	TestTrue(TEXT("des lois sont passees"), Long.Realm.Laws.Num() >= 6);
	for (int32 i = 0; i < Long.Realm.Laws.Num(); ++i)
	{
		const FSimLaw& L = Long.Realm.Laws[i];
		TestTrue(TEXT("un petit pas"), L.To != L.From && FMath::Abs(L.To - L.From) <= (L.Subject == (uint8)ELaw::Persecution ? 1 : 5));
		TestTrue(TEXT("une raison"), L.Reason < (uint8)ELawReason::Command);
		for (int32 j = 0; j < i; ++j) { if (Long.Realm.Laws[j].Country == L.Country) { TestTrue(TEXT("un an entre deux lois"), L.Day - Long.Realm.Laws[j].Day >= 365); } }
	}
	return RlmTestOk(*this, Long);
}

// Un pays gouverne par le ki ne persecute personne, meme sur commande, et un pays tolerant non plus.
RLM_TEST(FRlmTestKi, "KiNeverStarts")
bool FRlmTestKi::RunTest(const FString&)
{
	for (int32 k = 0; k < 2; ++k)
	{
		FSimWorld World;
		RlmTestWorld(World, 5107 + k, 40, [k](FSimWorldConfig& C) { C.Countries = RlmTestBook(ERegime::Theocracy, 45, k == 0 ? 10 : 60); });
		RlmTestDays(World, 3);
		if (!TestTrue(TEXT("les pays existent"), World.Realm.bSeeded)) { return false; }
		FSimCountryState& S = World.Realm.States[World.Realm.Mine];
		int32 Tried = 0;
		for (int32 s = 0; s < World.Schools->List.Num(); ++s)
		{
			const bool bKi = PowerOfSchool(World, (uint8)(s + 1)) == EPowerSource::Ki;
			if (k == 0 && !bKi) { continue; }
			S.School = World.Schools->List[s].Id;
			for (uint8 Target = 1; Target <= 3; ++Target) { ++Tried; TestEqual(TEXT("refusee"), (int32)DecideLaw(World, World.Realm.Mine, ELaw::Persecution, 1, ELawReason::Command, 0, Target), 0); }
		}
		TestTrue(TEXT("on a essaye"), Tried >= 3);
		TestEqual(TEXT("personne n'est vise"), World.Realm.Here.Hunted, 0);
		TestEqual(TEXT("aucune par le ki"), World.RealmStats.KiHunts, 0);
	}
	return true;
}

// La persecution : des vies changees, une affaire comme les autres, jamais de torture, jamais un enfant.
RLM_TEST(FRlmTestHeresy, "HeresyIsAnOrdinaryCase")
bool FRlmTestHeresy::RunTest(const FString&)
{
	FSimWorld World;
	RlmTestWorld(World, 5110, 70, [](FSimWorldConfig& C) { C.Countries = RlmTestBook(ERegime::Theocracy, 50, 20); C.Realm.HidePerMille = 0; C.Realm.IgnorePerMille = 0; C.Realm.bCourts = false; });
	RlmTestDays(World, 3);
	if (!TestTrue(TEXT("les pays existent"), World.Realm.bSeeded)) { return false; }
	const int32 Before = RlmTestLiving(World);
	const int32 Aimed = RlmTestHunt(World, Persecute::Heresy);
	AddInfo(FString::Printf(TEXT("%d vises sur %d ; degre %d"), Aimed, Before, World.Realm.Here.Hunted));
	TestEqual(TEXT("la loi est la"), World.Realm.Here.Hunted, (int32)Persecute::Heresy);
	if (!TestTrue(TEXT("des gens sont vises"), Aimed > 3)) { return false; }
	for (const FNpcRecord& R : World.Population) { if (R.GetAgeYears(World.Now) < 16) { TestFalse(TEXT("jamais un moins de 16 ans"), IsHunted(World, R)); } }

	// Un enfant ne peut etre denonce, ni par personne.
	FNpcId Child, Adult, Zealot;
	for (const FNpcRecord& R : World.Population)
	{
		if (!IsSimulatedNpc(R)) { continue; }
		const FSimFaith* F = FaithOf(World, R);
		if (R.GetAgeYears(World.Now) < 14) { Child = R.Identity.Id; }
		else if (IsHunted(World, R) && R.GetAgeYears(World.Now) >= 20) { Adult = R.Identity.Id; }
		else if (F && R.GetAgeYears(World.Now) >= 20 && MayStartReligiousHostility(World, F->School)) { Zealot = R.Identity.Id; }
	}
	if (!TestTrue(TEXT("trois personnes"), Child.IsValid() && Adult.IsValid() && Zealot.IsValid())) { return false; }
	TestFalse(TEXT("on ne denonce pas un enfant"), Denounce(World, Zealot, Child));
	TestFalse(TEXT("un enfant ne denonce personne"), Denounce(World, Child, Adult));
	TestTrue(TEXT("un adulte, si"), Denounce(World, Zealot, Adult));

	// Sauver au milieu du proces : la suite est la meme.
	TestTrue(TEXT("le proces est ouvert"), World.Cases.ContainsByPredicate([](const FSimCase& C) { return C.Fact == EFactType::Heresy && C.Verdict == 0; }));
	TArray<uint8> Left, Right;
	RlmTestSave(World, Left);
	FSimWorld Copy;
	RlmTestWorld(Copy, 5110, 70, [](FSimWorldConfig& C) { C.Countries = RlmTestBook(ERegime::Theocracy, 50, 20); C.Realm.HidePerMille = 0; C.Realm.IgnorePerMille = 0; C.Realm.bCourts = false; });
	FMemoryReader Reader(Left, true);
	if (!TestTrue(TEXT("charger"), SerializeSimWorld(Reader, Copy))) { return false; }
	RlmTestDays(World, 60);
	RlmTestDays(Copy, 60);
	RlmTestSave(World, Left);
	RlmTestSave(Copy, Right);
	TestTrue(TEXT("soixante jours plus tard, le meme monde"), Left == Right);
	RlmTestDays(World, 3 * 365);
	AddInfo(DescribeRealm(World));
	const FRealmStats& S = World.RealmStats;
	int32 Cases = 0, Guilty = 0, Death = 0;
	for (const FSimCase& C : World.Cases)
	{
		if (C.Fact != EFactType::Heresy) { continue; }
		++Cases;
		TestEqual(TEXT("jamais grave : jamais de torture"), (int32)C.Grave, 0);
		TestTrue(TEXT("jamais de torture"), C.Means < 2);
		Guilty += C.Verdict == (uint8)EVerdict::Guilty ? 1 : 0;
		Death += C.Verdict == (uint8)EVerdict::Guilty && C.Sentence == (uint8)ESentence::Death ? 1 : 0;
		if (const FNpcRecord* A = World.FindNpc(C.Accused)) { TestTrue(TEXT("jamais un moins de 16 ans"), A->GetAgeYears((FSimTime)C.OpenDay * SimTime::Day) >= 16); }
	}
	AddInfo(FString::Printf(TEXT("%d proces, %d coupables, %d morts"), Cases, Guilty, Death));
	TestTrue(TEXT("au moins un proces"), S.Heresy >= 1);
	TestTrue(TEXT("des gens se cachent"), S.Hid > 0);
	TestTrue(TEXT("des gens tiennent bon"), S.Stood > 0);
	TestTrue(TEXT("l'impot de plus est leve"), S.HuntTax > 0);
	TestTrue(TEXT("le village n'est pas vide"), RlmTestLiving(World) > Before / 2);
	return RlmTestOk(*this, World);
}

// La note entre pays bouge les peages et l'accueil.
RLM_TEST(FRlmTestNeighbours, "RelationsMoveTrade")
bool FRlmTestNeighbours::RunTest(const FString&)
{
	FSimWorld World;
	RlmTestWorld(World, 5111, 30);
	RlmTestDays(World, 3);
	if (!TestTrue(TEXT("les pays existent"), World.Realm.bSeeded)) { return false; }
	const FSimRealm& M = World.Realm;
	const int32 Other = M.Mine == 0 ? 1 : 0;
	const FName Name = M.States[Other].Def.Id;
	auto Set = [&](int16 V) { World.Realm.States[M.Mine].Relation[Other] = V; World.Realm.States[Other].Relation[M.Mine] = V; };
	Set(-80);
	const int32 BadToll = TollInto(World, Name), BadWelcome = WelcomePerMille(World, Name);
	Set(80);
	const int32 GoodToll = TollInto(World, Name), GoodWelcome = WelcomePerMille(World, Name);
	AddInfo(FString::Printf(TEXT("peage %d contre %d, accueil %d contre %d"), BadToll, GoodToll, BadWelcome, GoodWelcome));
	TestTrue(TEXT("un ennemi paie plus"), BadToll > GoodToll);
	TestTrue(TEXT("un ami achete mieux"), GoodWelcome > BadWelcome);
	return true;
}

#endif
