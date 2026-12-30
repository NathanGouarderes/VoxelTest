#include "Misc/AutomationTest.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Sim/SimWorld.h"
#include "Sim/SimDailyLife.h"
#include "Sim/SimCalendar.h"
#include "Sim/SimPlayers.h"
#include "Sim/SimHealth.h"

#if WITH_DEV_AUTOMATION_TESTS

// Phase 10C : le seigneur, les taxes, la disette, les pays, l'ecole, les tresors. Noms prefixes "LdT".
namespace
{
	TSharedPtr<const FCountryBook> LdTBook(int32 Country)
	{
		// Deux pays ecrits ici : l'essai ne depend pas des nombres du fichier livre.
		TSharedPtr<FCountryBook> Book = MakeShared<FCountryBook>();
		FCountryDef A;
		A.Id = TEXT("Un"); A.Name = TEXT("Un"); A.bSchoolForAll = true;
		FCountryDef B;
		B.Id = TEXT("Deux"); B.Name = TEXT("Deux"); B.bSchoolForAll = false; B.MarketTax = 60; B.Oven = 10; B.HomeTax = 60; B.Rent = 50; B.MarketDay = 4;
		Book->List.Add(Country == 0 ? A : B);
		return Book;
	}
	void LdTWorld(FSimWorld& World, uint64 Seed, int32 Households = 60, int32 Country = 0, TFunction<void(FSimWorldConfig&)> Tune = nullptr)
	{
		FPopulationGenParams P;
		P.WorldSeed = Seed; P.TownId = 10; P.Culture.Value = 1; P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
		FSimWorldConfig Config;
		Config.Catalog = LoadDefaultSimCatalog();
		Config.DailyLife.bUseUtility = true;
		Config.Countries = LdTBook(Country);
		if (Tune) { Tune(Config); }
		CreateSimWorld(World, P, FSimRules(), Households, Config);
		EnableDailyLife(World);
	}
	// Une catastrophe : tout le grain du village, sauf une semaine par foyer, disparait. Le registre le compte comme detruit.
	void LdTBurnGrain(FSimWorld& World, bool bBarnToo)
	{
		for (FSimLocation& L : World.Locations)
		{
			const bool bDomain = IsDomainPlace(World, L.Id);
			if (bDomain && !bBarnToo) { continue; }
			for (int32 c = 1; c < (int32)ECrop::Count; ++c)
			{
				const int32 Keep = bDomain || c > 1 ? 0 : L.Mouths * 5;
				SimStock::Destroy(World, L, World.Eco.Crop[c], FMath::Max(0, SimStock::Count(L, World.Eco.Crop[c]) - Keep));
			}
		}
	}
	bool LdTOk(FAutomationTestBase& T, const FSimWorld& World)
	{
		FString Error;
		const bool bOk = CheckSimInvariants(World, Error);
		T.TestTrue(FString::Printf(TEXT("monde coherent %s"), *Error), bOk);
		return bOk;
	}
}

// Trois seigneurs, la meme famine : seul leur caractere change la reponse.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLdTAlmsTest, "VoxelSim.Lord.LordAlmsByTemper", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLdTAlmsTest::RunTest(const FString&)
{
	const FLordRules Rules;
	FAlmsView V;
	V.NeedyPerMille = 250; V.MissingPerMille = 500; V.PriceOverPerMille = 800;
	int32 Give = 0, Keep = 0;
	FAlmsView Good = V, Middle = V, Hard = V;
	Good.Money = 20; Good.Faith = 80; Good.Loyalty = 50;
	Middle.Money = 50; Middle.Faith = 50;
	Hard.Money = 95; Hard.Faith = 10; Hard.Loyalty = -60; Hard.Courage = 60;
	const EAlmsChoice A = ChooseAlms(Rules, Good, Give, Keep);
	AddInfo(FString::Printf(TEXT("genereux : donner %d, garder %d : %s"), Give, Keep, AlmsChoiceName(A)));
	const EAlmsChoice B = ChooseAlms(Rules, Middle, Give, Keep);
	AddInfo(FString::Printf(TEXT("ordinaire : donner %d, garder %d : %s"), Give, Keep, AlmsChoiceName(B)));
	const EAlmsChoice C = ChooseAlms(Rules, Hard, Give, Keep);
	AddInfo(FString::Printf(TEXT("dur : donner %d, garder %d : %s"), Give, Keep, AlmsChoiceName(C)));
	TestEqual(TEXT("le genereux donne"), (int32)A, (int32)EAlmsChoice::Give);
	TestEqual(TEXT("le dur refuse"), (int32)C, (int32)EAlmsChoice::Refuse);
	TestTrue(TEXT("l'ordinaire est entre les deux"), B != A && B != C);
	// Et le dur peut avoir peur : assez d'affames, et pas de courage.
	Hard.Courage = -100; Hard.NeedyPerMille = 700; Hard.Money = 70;
	TestTrue(TEXT("la peur le fait plier"), ChooseAlms(Rules, Hard, Give, Keep) != EAlmsChoice::Refuse);
	return true;
}

// Une rumeur ne suffit pas a affoler quelqu'un qui ne voit rien de mauvais.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLdTRumourTest, "VoxelSim.Lord.RumourAloneCapped", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLdTRumourTest::RunTest(const FString&)
{
	const FCrisisRules Rules;
	int32 Worst = 0;
	for (int32 Rumour = 0; Rumour <= 1000; Rumour += 50)
	{
		for (int32 Courage = -100; Courage <= 100; Courage += 25)
		{
			FWorryView V;
			V.StockDays = 400; V.Rumour = Rumour; V.Courage = Courage;
			Worst = FMath::Max(Worst, WorryFrom(Rules, V));
		}
	}
	TestTrue(TEXT("jamais plus de 500 sans rien voir"), Worst <= Rules.RumourCap);
	FWorryView Bad;
	Bad.StockDays = 5; Bad.DaysToHarvest = 150; Bad.PriceOverPerMille = 1500; Bad.FieldsPerMille = 300; Bad.Rumour = 700; Bad.Courage = -20;
	TestTrue(TEXT("coffre vide, pain hors de prix, champs perdus : il jeune"), WorryFrom(Rules, Bad) >= Rules.FastFrom);
	FWorryView Usual;
	Usual.StockDays = 15; Usual.DaysToHarvest = 200;
	TestTrue(TEXT("sans terre, une annee ordinaire : il achete son pain, sans peur"), WorryFrom(Rules, Usual) < Rules.BuyFrom);
	AddInfo(FString::Printf(TEXT("rumeur seule : %d au plus ; famine : %d ; annee ordinaire sans terre : %d"), Worst, WorryFrom(Rules, Bad), WorryFrom(Rules, Usual)));
	return true;
}

// Un homme seul ne fait pas une emeute.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLdTRiotTest, "VoxelSim.Lord.RiotNeedsPeople", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLdTRiotTest::RunTest(const FString&)
{
	TestEqual(TEXT("un seul furieux"), RiotSize({ 0, 5, 5, 5, 9 }), 1);
	TestEqual(TEXT("personne ne commence"), RiotSize({ 1, 1, 1, 1 }), 0);
	TestEqual(TEXT("la boule de neige"), RiotSize({ 3, 0, 1, 2, 4, 20 }), 5);
	// Dans un vrai village : sans faim, trois ans sans emeute.
	FSimWorld World;
	LdTWorld(World, 7101);
	AdvanceSimTo(World, World.Now + 3 * SimTime::Year + 180 * SimTime::Day);   // la moisson vient de rentrer : la suivante est loin
	TestEqual(TEXT("pas d'emeute sans disette"), World.Crisis.Riots, 0);
	LdTOk(*this, World);
	// Tout a brule sauf chez quelques-uns, et le seigneur refuse. (Une grange pleine continue de vendre : personne n'a faim, essaye.)
	LdTBurnGrain(World, true);
	World.Lord.GiveFrom = World.Lord.CheapFrom = World.Lord.LendFrom = 100000;
	World.CrisisStats.Riot.Empty();
	for (int32 Week = 0; Week < 40 && World.Crisis.Riots == 0; ++Week) { AdvanceSimTo(World, World.Now + 7 * SimTime::Day); }
	AddInfo(DescribeCrisis(World));
	AddInfo(DescribeLord(World));
	TestTrue(TEXT("affames, et un seigneur qui refuse : l'emeute"), World.Crisis.Riots > 0);
	TestTrue(TEXT("au moins huit personnes"), World.Crisis.Riots == 0 || World.Crisis.LastSize >= World.CrisisRules.RiotLeast);
	LdTOk(*this, World);
	return true;
}

// Deux pays, le meme village : ni les memes taxes, ni la meme ecole.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLdTCountryTest, "VoxelSim.Lord.CountriesDiffer", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLdTCountryTest::RunTest(const FString&)
{
	const TSharedPtr<const FCountryBook> Real = LoadDefaultCountries();
	TestTrue(TEXT("le fichier livre a au moins deux pays"), Real.IsValid() && Real->List.Num() >= 2);
	FSimWorld W[2];
	for (int32 k = 0; k < 2; ++k)
	{
		LdTWorld(W[k], 7201, 60, k, [](FSimWorldConfig& C) { for (FSimJobDef& J : C.Jobs) { if (J.PlaceType == FName(TEXT("School"))) { J.WorkersPerThousand = 8; } } });   // un maitre partout : on compare les pays, pas la taille du village
		AdvanceSimTo(W[k], W[k].Now + 3 * SimTime::Year);
		AddInfo(DescribeMint(W[k]));
		AddInfo(DescribeSchool(W[k]));
		AddInfo(DescribeCrisis(W[k]));
		LdTOk(*this, W[k]);
		TestTrue(TEXT("on paie au marche, au four et a la Toussaint"), W[k].CrisisStats.Taxes[0] > 0 && W[k].CrisisStats.Taxes[2] > 0 && W[k].CrisisStats.Taxes[3] > 0);
		TestTrue(TEXT("il y a classe"), W[k].SchoolStats.Days > 0);
	}
	TestTrue(TEXT("l'ecole pour tous a plus d'eleves"), W[0].SchoolStats.Enrolled > W[1].SchoolStats.Enrolled);
	TestTrue(TEXT("personne ne refuse l'ecole obligatoire"), W[0].SchoolStats.Refused == 0);
	TestTrue(TEXT("elle est gratuite"), W[0].SchoolStats.Fees == 0);
	TestTrue(TEXT("les jours de marche different"), W[0].Market.MarketDay != W[1].Market.MarketDay);

	// Un fichier faux est refuse, avec un message.
	FCountryBook Out;
	TArray<FString> Errors;
	TestFalse(TEXT("une taxe de 900 est refusee"), ParseCountries(TEXT("[{\"Id\":\"X\",\"Oven\":900}]"), Out, Errors));
	TestTrue(TEXT("et le message le dit"), Errors.Num() == 1 && Errors[0].Contains(TEXT("Oven")));
	return true;
}

// L'argent enterre reste dans le sol, a sa place, et un joueur qui creuse le trouve. Pas un denier ne se perd.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLdTHoardTest, "VoxelSim.Lord.HoardStaysInGround", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLdTHoardTest::RunTest(const FString&)
{
	FSimWorld World;
	LdTWorld(World, 7301, 40);
	FNpcId Owner;
	for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && !IsNoble(World, R) && R.GetAgeYears(World.Now) >= 30) { Owner = R.Identity.Id; break; } }
	FSimLocation* Home = SimStock::Find(World, World.FindNpc(Owner)->State.Home);
	const int64 Before = TotalMoney(World);
	FSimHoard H;
	H.Owner = Owner; H.Money = (int32)FMath::Max<int64>(1, Home->Money / 2); H.MeterX = 512; H.MeterY = -333; H.Day = 1;
	Home->Money -= H.Money;
	World.Hoards.Add(H);
	TestEqual(TEXT("enterrer ne cree ni ne perd rien"), TotalMoney(World), Before);
	KillNpc(World, Owner, EChronicleType::Death, true);
	TestTrue(TEXT("mort sans le dire : il y est encore"), World.Hoards.Num() == 1 && World.Hoards[0].bLost);
	const FNpcId Player = RegisterPlayerCharacter(World, FGuid(1, 2, 3, 4), ENpcSex::Female);
	TestEqual(TEXT("a cote, rien"), DigUpHoards(World, Player, FIntPoint(530, -333), 2), (int64)0);
	TestEqual(TEXT("un habitant ne passe pas par cette porte"), DigUpHoards(World, Owner, FIntPoint(512, -333), 2), (int64)0);
	TestEqual(TEXT("au bon endroit, tout"), DigUpHoards(World, Player, FIntPoint(513, -333), 2), (int64)H.Money);
	TestEqual(TEXT("dans sa bourse"), World.FindNpc(Player)->State.Money, (int64)H.Money);
	TestEqual(TEXT("une seule fois"), DigUpHoards(World, Player, FIntPoint(512, -333), 2), (int64)0);
	TestEqual(TEXT("rien de cree"), TotalMoney(World), Before);
	return true;
}

// Une famille part, une autre arrive : l'argent, les Id et les liens tiennent.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLdTMoveTest, "VoxelSim.Lord.FamiliesComeAndGo", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLdTMoveTest::RunTest(const FString&)
{
	FSimWorld World;
	LdTWorld(World, 7401, 40);
	AdvanceSimTo(World, World.Now + 40 * SimTime::Day);
	FLocationId Home;
	FNpcId Ill;
	for (const FSimLocation& L : World.Locations)
	{
		if (L.Kind != ELocationKind::House || L.Mouths <= 2 || FindParcel(World, L.Id) || L.Id == World.Domain.Home) { continue; }
		const FLocationId Id = L.Id;
		for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.State.Home == Id && CatchDisease(World, R.Identity.Id, 0)) { Ill = R.Identity.Id; break; } }
		if (Ill.IsValid() && FamilyLeaves(World, Id)) { Home = Id; break; }
	}
	TestTrue(TEXT("il est parti avec sa maladie"), Ill.IsValid() && !World.Illnesses.ContainsByPredicate([Ill](const FSimIllness& I) { return I.Npc == Ill; }));
	if (!TestTrue(TEXT("une famille est partie"), Home.IsValid())) { return false; }
	TestEqual(TEXT("la maison est vide"), (int32)FindLocation(World, Home)->Mouths, 0);
	LdTOk(*this, World);
	const uint32 Next = World.NextBirthHousehold;
	int32 People = 0;
	TestTrue(TEXT("une autre arrive"), FamilyArrives(World, Home, People) && People > 0);
	TestTrue(TEXT("avec des numeros neufs"), World.NextBirthHousehold == Next + 2);
	TestEqual(TEXT("aucune erreur dans la population"), ValidatePopulation(World.Population, World.Now).Num(), 0);
	LdTOk(*this, World);
	AdvanceSimTo(World, World.Now + 400 * SimTime::Day);
	LdTOk(*this, World);
	AddInfo(FString::Printf(TEXT("%d personnes arrivees, il en reste %d dans cette maison apres 400 jours"), People, (int32)FindLocation(World, Home)->Mouths));
	// Plus de numeros : personne n'arrive, et rien ne casse.
	const uint32 Keep = World.NextBirthHousehold;
	World.NextBirthHousehold = World.NextPlayerHousehold - 2;
	AddExpectedError(TEXT("plus de numeros"), EAutomationExpectedErrorFlags::Contains, 0);
	TestFalse(TEXT("plus de numeros : refuse"), FamilyArrives(World, Home, People));
	World.NextBirthHousehold = Keep;
	return true;
}

// Sauver en pleine disette, recharger, continuer : le meme monde.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLdTSaveTest, "VoxelSim.Lord.SaveInFamine", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FLdTSaveTest::RunTest(const FString&)
{
	FSimWorld World;
	LdTWorld(World, 7501, 50, 1);
	AdvanceSimTo(World, World.Now + 300 * SimTime::Day);
	LdTBurnGrain(World, true);
	AdvanceSimTo(World, World.Now + 60 * SimTime::Day);
	TArray<uint8> Bytes;
	{ FMemoryWriter Writer(Bytes, true); SerializeSimWorld(Writer, World); }
	FSimWorld Loaded;
	LdTWorld(Loaded, 7501, 50, 1);
	{ FMemoryReader Reader(Bytes, true); TestTrue(TEXT("chargement"), SerializeSimWorld(Reader, Loaded)); }
	TestEqual(TEXT("le pays est sauve par son nom"), Loaded.Country, World.Country);
	TestEqual(TEXT("ses regles sont remises"), Loaded.Market.MarketDay, World.Market.MarketDay);
	TestEqual(TEXT("meme empreinte"), ComputeSimWorldFingerprint(Loaded), ComputeSimWorldFingerprint(World));
	AdvanceSimTo(World, World.Now + 200 * SimTime::Day);
	AdvanceSimTo(Loaded, World.Now);
	TestEqual(TEXT("meme empreinte deux cents jours apres"), ComputeSimWorldFingerprint(Loaded), ComputeSimWorldFingerprint(World));
	AddInfo(DescribeCrisis(World));
	LdTOk(*this, World);
	return true;
}

#endif
