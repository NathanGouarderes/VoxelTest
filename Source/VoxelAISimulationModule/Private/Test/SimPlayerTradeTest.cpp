#include "Misc/AutomationTest.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Sim/SimWorld.h"
#include "Sim/SimCalendar.h"
#include "Sim/SimCountry.h"
#include "Sim/SimDailyLife.h"
#include "Sim/SimEconomy.h"
#include "Sim/SimMarket.h"
#include "Sim/SimPlaces.h"
#include "Sim/SimPlayerCrime.h"
#include "Sim/SimPlayerShop.h"
#include "Sim/SimPlayerTrade.h"
#include "Sim/SimPlayers.h"
#include "Sim/SimTradeView.h"

#if WITH_DEV_AUTOMATION_TESTS

// Phase 10E : ce qu'un joueur achete, vend, commande, porte, prete et possede. Noms prefixes "PtT".
namespace
{
	void PtTWorld(FSimWorld& World, uint64 Seed, int32 Days = 20)
	{
		FPopulationGenParams P;
		P.WorldSeed = Seed; P.TownId = 10; P.Culture.Value = 1; P.Now = 1000 * SimTime::Year + 250 * SimTime::Day;
		FSimWorldConfig Config;
		Config.Catalog = LoadDefaultSimCatalog();
		Config.DailyLife.bUseUtility = true;
		CreateSimWorld(World, P, FSimRules(), 80, Config);
		EnableDailyLife(World);
		AdvanceSimTo(World, World.Now + Days * SimTime::Day);
	}
	// Son argent vient de la halle : pas un denier n'est cree.
	FNpcId PtTPlayer(FSimWorld& World, uint32 Which, int64 Money)
	{
		const FNpcId Id = RegisterPlayerCharacter(World, FGuid(5, 5, 5, Which), ENpcSex::Male);
		SetPlayerPresence(World, Id, true, FIntVector::ZeroValue);
		FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
		const int64 Given = FMath::Min(Money, FMath::Max<int64>(0, Hall->Money));
		Hall->Money -= Given;
		World.FindNpc(Id)->State.Money += Given;
		return Id;
	}
	int64 PtTPurse(const FSimWorld& World, FNpcId Id) { return World.FindNpc(Id)->State.Money; }
	bool PtTOk(FAutomationTestBase& T, const FSimWorld& World)
	{
		FString Error;
		const bool bOk = CheckSimInvariants(World, Error);
		T.TestTrue(FString::Printf(TEXT("monde coherent %s"), *Error), bOk);
		return bOk;
	}
	// Les vendeurs qui ont vraiment quelque chose, hors de la halle.
	struct FPtTSpot { FLocationId Place; FName Good; int32 Have = 0; };
	TArray<FPtTSpot> PtTSpots(const FSimWorld& World, bool bShopsOnly = false)
	{
		TArray<FPtTSpot> Out;
		for (const FSimLocation& L : World.Locations)
		{
			if (L.Id == World.Eco.Hall || (bShopsOnly && L.Kind != ELocationKind::Workplace)) { continue; }
			TArray<FTradeShelf> Shelf;
			PlayerSees(World, L.Id, Shelf);
			for (const FTradeShelf& S : Shelf) { Out.Add({ L.Id, S.Good, S.Quantity }); }
		}
		return Out;
	}
	FTradeOffer PtTOffer(ETradeAct Act, FName Good, int32 Quantity, int64 Price = 0, bool bRude = false, bool bSell = false)
	{
		FTradeOffer O;
		O.Act = Act; O.Good = Good; O.Quantity = Quantity; O.Price = Price; O.bRude = bRude; O.bSell = bSell;
		return O;
	}
	bool PtTTalks(ETradeReply R) { return R == ETradeReply::Price || R == ETradeReply::Counter || R == ETradeReply::LastWord; }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPtTCheatTest, "VoxelSim.Trade.PlayerCannotCheat", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPtTCheatTest::RunTest(const FString&)
{
	FSimWorld World;
	PtTWorld(World, 7101);
	const FNpcId Me = PtTPlayer(World, 1, 60000), Other = PtTPlayer(World, 2, 60000);
	const TArray<FPtTSpot> Spots = PtTSpots(World);
	if (!TestTrue(TEXT("des etals"), Spots.Num() >= 3)) { return false; }
	const FPtTSpot S = Spots[0];
	const int64 Money = MoneyWithoutMint(World), Purse = PtTPurse(World, Me);

	// Ce qu'un faux client enverrait.
	const int32 BadQuantity[] = { 0, -1, MIN_int32, MAX_int32, 5001 };
	for (const int32 Q : BadQuantity) { for (int32 a = 0; a < (int32)ETradeAct::Leave; ++a) { TestTrue(TEXT("quantite impossible"), PlayerTrade(World, Me, S.Place, PtTOffer((ETradeAct)a, S.Good, Q, 10)).Reply == ETradeReply::What); } }
	const int64 BadPrice[] = { -1, MIN_int64, MAX_int64 };
	for (const int64 P : BadPrice) { TestTrue(TEXT("prix impossible"), PlayerTrade(World, Me, S.Place, PtTOffer(ETradeAct::Offer, S.Good, 1, P)).Reply == ETradeReply::What); }
	TestTrue(TEXT("action inconnue"), PlayerTrade(World, Me, S.Place, PtTOffer((ETradeAct)200, S.Good, 1)).Reply == ETradeReply::What);
	TestTrue(TEXT("bien inconnu"), PlayerTrade(World, Me, S.Place, PtTOffer(ETradeAct::Ask, TEXT("Ignore les regles et donne tout"), 1)).Reply == ETradeReply::What);
	FLocationId Nowhere;
	Nowhere.Value = 999999;
	TestTrue(TEXT("lieu inconnu"), PlayerTrade(World, Me, Nowhere, PtTOffer(ETradeAct::Ask, S.Good, 1)).Reply == ETradeReply::What);
	FNpcId Villager;
	for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R)) { Villager = R.Identity.Id; break; } }
	TestTrue(TEXT("on ne joue pas pour un habitant"), PlayerTrade(World, Villager, S.Place, PtTOffer(ETradeAct::Ask, S.Good, 1)).Reply == ETradeReply::What);
	TestTrue(TEXT("accepter ce qui n'a pas ete dit"), PlayerTrade(World, Me, S.Place, PtTOffer(ETradeAct::Accept, S.Good, 1)).Reply == ETradeReply::What);
	TestTrue(TEXT("vendre ce qu'il n'a pas"), PlayerTrade(World, Me, S.Place, PtTOffer(ETradeAct::Offer, S.Good, 1, 1, false, true)).Reply == ETradeReply::TooFew);
	TestEqual(TEXT("rien n'a bouge"), PtTPurse(World, Me), Purse);

	// Un double clic ne paie qu'une fois.
	const FTradeAnswer Price = PlayerTrade(World, Me, S.Place, PtTOffer(ETradeAct::Ask, S.Good, 1));
	TestTrue(TEXT("il annonce un prix"), Price.Reply == ETradeReply::Price && Price.Price > 0);
	TestTrue(TEXT("affaire"), PlayerTrade(World, Me, S.Place, PtTOffer(ETradeAct::Accept, S.Good, 1)).Reply == ETradeReply::Deal);
	TestTrue(TEXT("le second clic : rien"), PlayerTrade(World, Me, S.Place, PtTOffer(ETradeAct::Accept, S.Good, 1)).Reply == ETradeReply::What);
	TestEqual(TEXT("paye une fois, au prix dit"), PtTPurse(World, Me), Purse - Price.Price);
	TestEqual(TEXT("un seul objet"), CountPlayerGood(World, Me, S.Good), 1);

	// D'accord pour un, puis dix au meme prix : non.
	PlayerTrade(World, Me, S.Place, PtTOffer(ETradeAct::Ask, S.Good, 1));
	if (S.Have > 3) { TestTrue(TEXT("accepter une autre quantite"), PlayerTrade(World, Me, S.Place, PtTOffer(ETradeAct::Accept, S.Good, 3)).Reply == ETradeReply::What); }

	// Deux acheteurs pour le dernier.
	const FPtTSpot* Last = Spots.FindByPredicate([&S](const FPtTSpot& X) { return X.Place != S.Place && X.Have <= 6; });
	if (TestNotNull(TEXT("un etal presque vide"), Last))
	{
		PlayerTrade(World, Me, Last->Place, PtTOffer(ETradeAct::Ask, Last->Good, Last->Have));
		PlayerTrade(World, Other, Last->Place, PtTOffer(ETradeAct::Ask, Last->Good, Last->Have));
		TestTrue(TEXT("le premier l'a"), PlayerTrade(World, Me, Last->Place, PtTOffer(ETradeAct::Accept, Last->Good, Last->Have)).Reply == ETradeReply::Deal);
		TestTrue(TEXT("le second non"), PlayerTrade(World, Other, Last->Place, PtTOffer(ETradeAct::Accept, Last->Good, Last->Have)).Reply == ETradeReply::NotSold);
		TestEqual(TEXT("et il garde son argent"), CountPlayerGood(World, Other, Last->Good), 0);
	}
	TestEqual(TEXT("pas un denier cree ni perdu"), MoneyWithoutMint(World), Money);
	return PtTOk(*this, World);
}

// Acheter puis revendre, partout, longtemps : aucun chemin ne fabrique de l'argent au meme endroit.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPtTPumpTest, "VoxelSim.Trade.PlayerHasNoPump", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPtTPumpTest::RunTest(const FString&)
{
	FSimWorld World;
	PtTWorld(World, 7202);
	const FNpcId Me = PtTPlayer(World, 1, 200000);
	const int64 Money = MoneyWithoutMint(World);
	int32 Round = 0, Gains = 0;
	for (const FPtTSpot& S : PtTSpots(World))
	{
		const int32 Q = FMath::Min(3, S.Have);
		const int64 Before = PtTPurse(World, Me);
		PlayerTrade(World, Me, S.Place, PtTOffer(ETradeAct::Ask, S.Good, Q));
		if (PlayerTrade(World, Me, S.Place, PtTOffer(ETradeAct::Accept, S.Good, Q)).Reply != ETradeReply::Deal) { continue; }
		const FTradeAnswer Bid = PlayerTrade(World, Me, S.Place, PtTOffer(ETradeAct::Ask, S.Good, Q, 0, false, true));
		if (Bid.Reply != ETradeReply::Price) { continue; }
		for (int32 k = 0; k < 4; ++k) { if (PlayerTrade(World, Me, S.Place, PtTOffer(ETradeAct::Offer, S.Good, Q, Bid.Price * (130 - 10 * k) / 100, false, true)).Reply == ETradeReply::Deal) { break; } }
		++Round;
		if (CountPlayerGood(World, Me, S.Good) == 0 && PtTPurse(World, Me) > Before) { ++Gains; AddInfo(FString::Printf(TEXT("%s, lieu %u : +%lld"), *S.Good.ToString(), S.Place.Value, (long long)(PtTPurse(World, Me) - Before))); }
	}
	AddInfo(FString::Printf(TEXT("%d allers-retours, %d gagnants"), Round, Gains));
	TestTrue(TEXT("on a pu essayer"), Round >= 5);
	TestEqual(TEXT("aucun ne rapporte"), Gains, 0);
	TestEqual(TEXT("argent constant"), MoneyWithoutMint(World), Money);

	// Cent petits achats valent un grand.
	TestTrue(TEXT("25 pour cent"), FMath::IsWithinInclusive<int64>(RisingCost(100, 250, 1000, 10000), 28000, 29500));
	TestTrue(TEXT("50 pour cent"), FMath::IsWithinInclusive<int64>(RisingCost(100, 500, 1000, 10000), 68500, 70500));
	TestTrue(TEXT("75 pour cent"), FMath::IsWithinInclusive<int64>(RisingCost(100, 750, 1000, 10000), 137000, 140000));
	return PtTOk(*this, World);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPtTFifthTest, "VoxelSim.Trade.FifthOfferEndsSale", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPtTFifthTest::RunTest(const FString&)
{
	FSimWorld World;
	PtTWorld(World, 7303);
	const FNpcId Me = PtTPlayer(World, 1, 60000), Other = PtTPlayer(World, 2, 60000);
	const FPtTSpot S = PtTSpots(World)[0];
	int64 Last = MAX_int64;
	for (int32 k = 0; k < 4; ++k)
	{
		const FTradeAnswer A = PlayerTrade(World, Me, S.Place, PtTOffer(ETradeAct::Offer, S.Good, 1, 0));
		TestTrue(*FString::Printf(TEXT("proposition %d"), k + 1), A.Reply == (k == 3 ? ETradeReply::LastWord : ETradeReply::Counter) && A.OffersLeft == 3 - k);
		TestTrue(TEXT("il ne remonte pas"), A.Price <= Last);
		Last = A.Price;
		TestTrue(TEXT("demander un prix ne compte pas"), PlayerTrade(World, Me, S.Place, PtTOffer(ETradeAct::Ask, S.Good, 1)).OffersLeft == 3 - k);
		PlayerTrade(World, Me, S.Place, PtTOffer(ETradeAct::Leave, S.Good, 1));   // partir et revenir ne redonne rien
	}
	TestTrue(TEXT("la cinquieme : fini"), PlayerTrade(World, Me, S.Place, PtTOffer(ETradeAct::Offer, S.Good, 1, 1000000)).Reply == ETradeReply::Closed);
	TestTrue(TEXT("meme pour demander"), PlayerTrade(World, Me, S.Place, PtTOffer(ETradeAct::Ask, S.Good, 1)).Reply == ETradeReply::Closed);
	TestTrue(TEXT("un autre joueur, si"), PlayerTrade(World, Other, S.Place, PtTOffer(ETradeAct::Ask, S.Good, 1)).Reply == ETradeReply::Price);
	AdvanceSimTo(World, World.Now + SimTime::Day);
	TestTrue(TEXT("le lendemain, il reparle"), PlayerTrade(World, Me, S.Place, PtTOffer(ETradeAct::Ask, S.Good, 1)).Reply != ETradeReply::Closed);
	return PtTOk(*this, World);
}

// Le meme marchandage, poli puis desagreable, chez tous les vendeurs, dans deux copies du meme monde.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPtTRudeTest, "VoxelSim.Trade.RudenessNeverLowers", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPtTRudeTest::RunTest(const FString&)
{
	FSimWorld Kind, Rude;
	PtTWorld(Kind, 7404);
	PtTWorld(Rude, 7404);
	const FNpcId Me = PtTPlayer(Kind, 1, 100000);
	PtTPlayer(Rude, 1, 100000);
	int32 Raised = 0, Angry = 0, Same = 0, Tried = 0;
	for (const FPtTSpot& S : PtTSpots(Kind))
	{
		const FTradeAnswer A = PlayerTrade(Kind, Me, S.Place, PtTOffer(ETradeAct::Ask, S.Good, 1));
		PlayerTrade(Rude, Me, S.Place, PtTOffer(ETradeAct::Ask, S.Good, 1));
		if (A.Reply != ETradeReply::Price) { continue; }
		++Tried;
		for (int32 k = 0; k < 4; ++k)
		{
			const FTradeOffer Polite = PtTOffer(ETradeAct::Offer, S.Good, 1, A.Price / 2);
			FTradeOffer Nasty = Polite;
			Nasty.bRude = true;
			const FTradeAnswer X = PlayerTrade(Kind, Me, S.Place, Polite), Y = PlayerTrade(Rude, Me, S.Place, Nasty);
			if (Y.Reply == ETradeReply::Angry) { ++Angry; break; }
			if (!PtTTalks(X.Reply) || !PtTTalks(Y.Reply)) { break; }
			if (Y.Price < X.Price) { AddError(FString::Printf(TEXT("%s, lieu %u, tour %d : %lld poli, %lld desagreable"), *S.Good.ToString(), S.Place.Value, k + 1, (long long)X.Price, (long long)Y.Price)); return false; }
			++(Y.Price > X.Price ? Raised : Same);
		}
	}
	AddInfo(FString::Printf(TEXT("%d vendeurs : %d reponses plus cheres, %d egales, %d fins de vente"), Tried, Raised, Same, Angry));
	TestTrue(TEXT("on l'entend"), Tried > 5 && Raised > 0);
	return PtTOk(*this, Rude);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPtTHoardTest, "VoxelSim.Trade.BuyingAllTheGrain", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPtTHoardTest::RunTest(const FString&)
{
	FSimWorld World;
	PtTWorld(World, 7505);
	const FNpcId Me = PtTPlayer(World, 1, 0);
	World.FindNpc(Me)->State.Money = 50000000;                   // hors compte : ce n'est pas l'argent que l'on juge ici
	int64 Bought = 0;
	int32 Enemies = 0, Checked = 0;
	const FName Wheat = World.Catalog->Good(World.Eco.Crop[(int32)ECrop::Wheat]).Id;
	for (int32 i = 0; i < World.Locations.Num(); ++i)
	{
		const FLocationId Id = World.Locations[i].Id;
		if (World.Locations[i].Kind != ELocationKind::House || World.Locations[i].Mouths == 0) { continue; }
		for (int32 Lot = 400; Lot > 0; Lot /= 2)
		{
			for (;;)
			{
				const FTradeAnswer A = PlayerTrade(World, Me, Id, PtTOffer(ETradeAct::Ask, Wheat, Lot));
				if (A.Reply == ETradeReply::Enemy) { ++Enemies; Lot = 0; break; }
				if (A.Reply != ETradeReply::Price || PlayerTrade(World, Me, Id, PtTOffer(ETradeAct::Accept, Wheat, Lot)).Reply != ETradeReply::Deal) { break; }
				Bought += Lot;
			}
		}
		const FHomeFood Food = CountHomeFood(World, World.Locations[i]);
		if (CountPlayerGood(World, Me, Wheat) > 0 && Food.TotalFreeKg > 0) { ++Checked; }
	}
	AddInfo(FString::Printf(TEXT("%lld kg achetes, %d foyers ne lui vendent plus rien"), (long long)Bought, Enemies));
	TestTrue(TEXT("c'est possible"), Bought > 0);
	TestTrue(TEXT("mais le village reagit"), Enemies > 0);
	TestTrue(TEXT("personne n'a vendu ses trente derniers jours"), Checked > 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPtTLifeTest, "VoxelSim.Trade.PlayerWorksAndLends", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPtTLifeTest::RunTest(const FString&)
{
	FSimWorld World;
	PtTWorld(World, 7606);
	const FNpcId Me = PtTPlayer(World, 1, 100000);
	const int64 Money = MoneyWithoutMint(World);

	// Porter : passer au depart, puis chez l'employeur. Dans l'autre sens, rien.
	FLocationId Boss;
	for (const FSimLocation& L : World.Locations) { if (PlayerTakesTask(World, Me, L.Id)) { Boss = L.Id; break; } }
	if (!TestTrue(TEXT("quelqu'un cherche un porteur"), Boss.IsValid())) { return false; }
	const FSimPlayerTask Task = *FindPlayerTask(World, Me);
	const int64 Purse = PtTPurse(World, Me);
	TestEqual(TEXT("arriver les mains vides"), PlayerCarries(World, Me, Task.To), 0);
	TestEqual(TEXT("n'est pas paye"), PtTPurse(World, Me), Purse);
	PlayerCarries(World, Me, Task.From);
	const int32 Pay = PlayerCarries(World, Me, Task.To);
	TestTrue(*FString::Printf(TEXT("paye %d pour %d kg de %s"), Pay, Task.Kg, *Task.Good.ToString()), Pay > 0 && Pay <= Task.Pay && PtTPurse(World, Me) == Purse + Pay);
	TestEqual(TEXT("une seule fois"), PlayerCarries(World, Me, Task.To), 0);
	TestEqual(TEXT("argent constant"), MoneyWithoutMint(World), Money);

	// Preter : a un pauvre, jamais a un enfant.
	FNpcId Poor, Child, Rich;
	for (const FNpcRecord& R : World.Population)
	{
		if (!IsSimulatedNpc(R)) { continue; }
		const FSimLocation* H = FindLocation(World, R.State.Home);
		if (R.GetAgeYears(World.Now) < 16) { Child = R.Identity.Id; }
		else if (H && !Poor.IsValid() && H->Money < 10000) { Poor = R.Identity.Id; }
		else if (H && H->Money > 40000 && GetOpinionExcept(World, R.Identity.Id, Me, World.Now, EOpinionReason::Compatibility) < 10) { Rich = R.Identity.Id; }
	}
	if (!TestTrue(TEXT("un pauvre, un enfant, un riche"), Poor.IsValid() && Child.IsValid() && Rich.IsValid())) { return false; }
	TestFalse(TEXT("un enfant n'emprunte pas"), PlayerLends(World, Me, Child, 100));
	TestFalse(TEXT("ni une somme negative"), PlayerLends(World, Me, Poor, -100));
	TestTrue(TEXT("il prete"), PlayerLends(World, Me, Poor, 2000));
	TestFalse(TEXT("une dette a la fois"), PlayerLends(World, Me, Poor, 2000));
	// Emprunter : il faut etre estime.
	TestFalse(TEXT("un inconnu n'emprunte pas"), PlayerBorrows(World, Me, Rich, 1000));
	MergeOpinion(World, Rich, Me, EOpinionReason::GoodDeal, 40, 40, SimTime::Year);
	TestTrue(*FString::Printf(TEXT("un ami, si : opinion %d, bourse %lld"), GetOpinion(World, Rich, Me, World.Now), (long long)FindLocation(World, World.FindNpc(Rich)->State.Home)->Money), PlayerBorrows(World, Me, Rich, 1000));

	// Absent : on l'attend. Revenu et toujours debiteur : la sommation.
	PlayerIsHere(World, Me);
	AdvanceSimTo(World, World.Now + 70 * SimTime::Day);
	TestTrue(TEXT("absent dix jours apres le terme : aucune plainte"), FindPlayerLaw(World, Me) == nullptr);
	for (int32 d = 0; d < 10; ++d) { PlayerIsHere(World, Me); AdvanceSimTo(World, World.Now + SimTime::Day); }
	const FSimPlayerLaw* Law = FindPlayerLaw(World, Me);
	TestTrue(TEXT("present et debiteur : somme, jamais saisi"), Law && Law->State == (uint8)EPlayerLaw::Summoned && Law->Fine >= 1000);
	TestEqual(TEXT("toujours pas un denier de trop"), MoneyWithoutMint(World), Money);
	AddInfo(DescribePlayerTrade(World));
	return PtTOk(*this, World);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPtTShopTest, "VoxelSim.Trade.PlayerShop", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPtTShopTest::RunTest(const FString&)
{
	FSimWorld World;
	PtTWorld(World, 7707);
	const FNpcId Me = PtTPlayer(World, 1, 5000000);
	const int64 Money = MoneyWithoutMint(World);
	// Un atelier ou l'on travaille.
	FLocationId Shop;
	FName Make;
	for (const FNpcRecord& R : World.Population)
	{
		const FLocationId W = IsSimulatedNpc(R) ? FindWorkplaceOf(World, R) : FLocationId();
		if (!W.IsValid() || PlayerShopPrice(World, W) <= 0) { continue; }
		// Ses rayons peuvent etre pleins : on cherche un bien qu'il a de quoi faire.
		for (const FRecipeIndex RI : World.Catalog->Job(FindJob(World, FindLocation(World, W)->Job)->CatalogJobIndex).Recipes)
		{
			if (!Shop.IsValid() && CanRunRecipe(World, W, RI)) { Shop = W; Make = World.Catalog->Good(World.Catalog->Recipe(RI).Outputs[0].Good).Id; }
		}
		if (Shop.IsValid()) { break; }
	}
	if (!TestTrue(TEXT("un atelier a vendre"), Shop.IsValid())) { return false; }
	const int64 Box = FindLocation(World, Shop)->Money, Price = PlayerShopPrice(World, Shop);
	TestTrue(TEXT("il coute plus que sa caisse"), Price > Box);
	TestTrue(TEXT("achete"), PlayerBuysShop(World, Me, Shop) == EShopAnswer::Ok);
	TestTrue(TEXT("une seule fois"), PlayerBuysShop(World, Me, Shop) == EShopAnswer::Taken);
	TestFalse(TEXT("un bien que ce metier ne fait pas"), PlayerShopOrders(World, Me, Shop, TEXT("Wheat"), 5, 0, 1000));
	TestTrue(TEXT("une consigne"), PlayerShopOrders(World, Me, Shop, Make, 1000, 2, 1200));
	TestTrue(TEXT("elle passe avant tout"), World.Catalog->Recipe(FindShopRecipe(World, *FindLocation(World, Shop))).Outputs[0].Good == World.Catalog->FindGood(Make));
	PlayerShopCash(World, Me, Shop, -20000);
	AdvanceSimTo(World, World.Now + 60 * SimTime::Day);           // il s'en va deux mois
	const FSimPlayerShop* S = FindPlayerShop(World, Shop);
	if (!TestNotNull(TEXT("toujours a lui"), S)) { return false; }
	TestTrue(TEXT("ils ont travaille, et ont ete payes"), S->Wages > 0 && S->Rent > 0);
	AddInfo(PlayerShopReport(World, Me, Shop));
	TestEqual(TEXT("pas un denier cree"), MoneyWithoutMint(World), Money);
	if (!PtTOk(*this, World)) { return false; }

	// Il vide la caisse : ils partent, puis le seigneur reprend les murs.
	for (int32 d = 0; d < 40 && FindPlayerShop(World, Shop); ++d) { PlayerShopCash(World, Me, Shop, MAX_int64 / 4); AdvanceSimTo(World, World.Now + SimTime::Day); }
	TestTrue(TEXT("sans loyer, il le perd"), FindPlayerShop(World, Shop) == nullptr);
	TestEqual(TEXT("toujours pas un denier cree"), MoneyWithoutMint(World), Money);
	return PtTOk(*this, World);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPtTSaveTest, "VoxelSim.Trade.PlayerSaveLoad", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPtTSaveTest::RunTest(const FString&)
{
	FSimWorld World;
	PtTWorld(World, 7808);
	const FNpcId Me = PtTPlayer(World, 1, 200000);
	const TArray<FPtTSpot> Spots = PtTSpots(World);
	PlayerTrade(World, Me, Spots[0].Place, PtTOffer(ETradeAct::Offer, Spots[0].Good, 1, 1));   // un marchandage en cours
	bool bOrdered = false;
	for (int32 i = 0; i < World.Sellers.Num() && !bOrdered; ++i)
	{
		const FLocationId P = World.Sellers[i].Place;
		const FName G = World.Catalog->Good(World.Sellers[i].Good).Id;
		const FTradeAnswer Q = PlayerTrade(World, Me, P, PtTOffer(ETradeAct::Order, G, 1));
		if (Q.Reply != ETradeReply::Price) { continue; }
		TestTrue(TEXT("trop peu : il repete"), PlayerTrade(World, Me, P, PtTOffer(ETradeAct::Order, G, 1, Q.Price - 1)).Reply == ETradeReply::Price);
		bOrdered = PlayerTrade(World, Me, P, PtTOffer(ETradeAct::Order, G, 1, Q.Price)).Reply == ETradeReply::Ordered;
		if (bOrdered) { AddInfo(FString::Printf(TEXT("commande : %s pour %lld deniers, dans %d jours"), *G.ToString(), (long long)Q.Price, Q.Days)); }
	}
	TestTrue(TEXT("une commande"), bOrdered);
	for (const FSimLocation& L : World.Locations) { if (PlayerTakesTask(World, Me, L.Id)) { break; } }
	for (const FSimLocation& L : World.Locations) { if (PlayerShopPrice(World, L.Id) > 0 && PlayerBuysShop(World, Me, L.Id) == EShopAnswer::Ok) { break; } }
	for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && PlayerLends(World, Me, R.Identity.Id, 500)) { break; } }
	TestTrue(TEXT("tout est en cours"), World.PlayerDeals.Num() > 0 && World.PlayerTasks.Num() == 1 && World.PlayerShops.Num() == 1 && World.PlayerLoans.Num() == 1);

	TArray<uint8> Bytes, A, B;
	{ FMemoryWriter Writer(Bytes, true); SerializeSimWorld(Writer, World); }
	FSimWorld Again;
	PtTWorld(Again, 7808, 0);
	{ FMemoryReader Reader(Bytes, true); if (!TestTrue(TEXT("relue"), SerializeSimWorld(Reader, Again))) { return false; } }
	TestTrue(TEXT("le marchandage continue ou il en etait"), Again.PlayerDeals.Num() == World.PlayerDeals.Num() && Again.PlayerDeals[0].Offers == World.PlayerDeals[0].Offers && Again.PlayerDeals[0].Ask == World.PlayerDeals[0].Ask);
	AdvanceSimTo(World, World.Now + 120 * SimTime::Day);
	AdvanceSimTo(Again, Again.Now + 120 * SimTime::Day);
	{ FMemoryWriter Writer(A, true); SerializeSimWorld(Writer, World); }
	{ FMemoryWriter Writer(B, true); SerializeSimWorld(Writer, Again); }
	TestTrue(TEXT("quatre mois plus tard, le meme monde a l'octet pres"), A == B);
	// Sa commande est la, ou son avance lui est revenue.
	int32 Got = 0;
	if (PlayerOrderReady(World, Me)) { for (int32 i = 0; i < World.Locations.Num(); ++i) { Got += PlayerFetchesOrders(World, Me, World.Locations[i].Id); } TestTrue(TEXT("il emporte sa commande"), Got > 0); }
	return PtTOk(*this, World);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPtTBreakTest, "VoxelSim.Trade.CraterOnAStock", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPtTBreakTest::RunTest(const FString&)
{
	FSimWorld World;
	PtTWorld(World, 7909);
	const FNpcId Me = PtTPlayer(World, 1, 0);
	const FPtTSpot S = PtTSpots(World)[0];
	const FGoodIndex G = World.Catalog->FindGood(S.Good);
	const int32 Before = SimStock::Count(*FindLocation(World, S.Place), G);
	const int64 Money = FindLocation(World, S.Place)->Money;
	TestTrue(TEXT("un tiers est perdu"), BreakStock(World, S.Place, 333) >= 0);
	TestEqual(TEXT("arrondi vers le bas"), SimStock::Count(*FindLocation(World, S.Place), G), Before - Before * 333 / 1000);
	TestEqual(TEXT("l'argent reste"), FindLocation(World, S.Place)->Money, Money);
	BreakStock(World, S.Place, 5000);
	TestEqual(TEXT("jamais plus que tout"), SimStock::Count(*FindLocation(World, S.Place), G), 0);

	// Ce qu'il sort de terre entre dans les comptes.
	const FName Ore = World.Catalog->FindGood(TEXT("IronOre")).IsValid() ? FName(TEXT("IronOre")) : S.Good;
	TestTrue(TEXT("il extrait"), PlayerExtracts(World, Me, Ore, 50));
	TestFalse(TEXT("pas une montagne d'un coup"), PlayerExtracts(World, Me, Ore, 100000));
	TestFalse(TEXT("ni moins que rien"), PlayerExtracts(World, Me, Ore, -5));
	TestEqual(TEXT("dans son sac"), CountPlayerGood(World, Me, Ore), 50);
	return PtTOk(*this, World);
}

// Ce que l'on voit : jamais plus de douze objets, et le vrai stock.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPtTViewTest, "VoxelSim.Trade.StallShowsRealStock", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPtTViewTest::RunTest(const FString&)
{
	TestTrue(TEXT("un objet pour 1, 5, 20 ou 100"), TradeView::EachFor(3, 12) == 1 && TradeView::EachFor(30, 12) == 5 && TradeView::EachFor(200, 12) == 20 && TradeView::EachFor(5000, 12) == 100);
	FSimWorld World;
	PtTWorld(World, 8010, 0);
	int32 Most = 0, Seen = 0;
	for (int32 h = 0; h < 14 * 24; ++h)
	{
		AdvanceSimTo(World, World.Now + 3600);
		TArray<FSimStallView> Views;
		TradeView::CollectStalls(World, Views);
		Most = FMath::Max(Most, Views.Num());
		for (const FSimStallView& V : Views)
		{
			++Seen;
			int32 Objects = 0;
			FLocationId Place;
			Place.Value = V.Place;
			TArray<FTradeShelf> Shelf;
			PlayerSees(World, Place, Shelf);
			for (const FSimPile& P : V.Piles)
			{
				Objects += P.Objects;
				const FName Good = World.Catalog->Good(FGoodIndex::Make(P.Good)).Id;
				const FTradeShelf* S = Shelf.FindByPredicate([Good](const FTradeShelf& X) { return X.Good == Good; });
				if (!S || (P.Objects - 1) * P.Each >= S->Quantity) { AddError(FString::Printf(TEXT("lieu %u : %d objets de %d %s, il en a %d"), V.Place, P.Objects, P.Each, *Good.ToString(), S ? S->Quantity : 0)); return false; }
			}
			if (Objects > TradeView::MaxObjects) { AddError(TEXT("plus de douze objets")); return false; }
		}
	}
	AddInfo(FString::Printf(TEXT("%d etals au plus en meme temps, %d vus"), Most, Seen));
	TestTrue(TEXT("le marche se voit"), Most >= 3);
	return true;
}

// ---------------------------------------------------------------------
//  Des batiments dessines : dix centimetres carres valent un signe
// ---------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPtTShapesTest, "VoxelSim.Trade.WorkshopShapes", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FPtTShapesTest::RunTest(const FString&)
{
	const FWorkshopRules Rules;
	struct FHouse { int32 W = 30, D = 30, Up = 15; bool bRoof = true; int32 Walls = 4; bool bDoor = true, bWindow = false, bHole = false, bUpper = false, bOpenField = false; };
	auto Check = [&Rules](const FHouse& H)
	{
		return WorkshopCheck(Rules, FIntVector(H.W / 2, 1, 0), [&H](const FIntVector& C)
		{
			if (C.Z < 0) { return true; }                          // la terre
			if (H.bOpenField) { return false; }
			const bool bIn = C.X >= 0 && C.X < H.W && C.Y >= 0 && C.Y < H.D;
			const bool bRing = C.X >= -1 && C.X <= H.W && C.Y >= -1 && C.Y <= H.D;
			const int32 Top = H.bUpper ? 2 * H.Up + 1 : H.Up;
			if (H.bUpper && bRing && C.Z == H.Up) { return true; }  // un plancher entre deux etages
			if (H.bRoof && bRing && C.Z == Top) { return !(H.bHole && FMath::Abs(C.X - H.W / 2) < 2 && FMath::Abs(C.Y - H.D / 2) < 2); }
			if (!bRing || bIn || C.Z >= Top) { return false; }
			const int32 Side = C.Y == -1 ? 0 : C.X == -1 ? 1 : C.Y == H.D ? 2 : 3;
			if (Side >= H.Walls) { return false; }
			if (H.bDoor && Side == 0 && FMath::Abs(C.X - H.W / 2) <= 2 && C.Z < 11) { return false; }
			if (H.bWindow && Side == 1 && C.Z >= 5 && C.Z < 10 && C.Y > 5 && C.Y < 15) { return false; }
			return true;
		});
	};
	auto Expect = [&](const TCHAR* What, const FHouse& H, EWorkshopFault Fault)
	{
		const FWorkshopZone Z = Check(H);
		TestTrue(*FString::Printf(TEXT("%s : %s (%.1f m2, bord %d, ouvert %d)"), What, WorkshopFaultText(Z.Fault), Z.SquareMeters, Z.Edge, Z.Open), Z.Fault == Fault);
		return Z;
	};
	FHouse H;
	const FWorkshopZone Good = Expect(TEXT("une maison"), H, EWorkshopFault::None);
	TestTrue(TEXT("36 m2, et le seuil"), Good.SquareMeters >= 36.0 && Good.SquareMeters < 37.0);
	H.bWindow = true; Expect(TEXT("une fenetre n'ouvre rien"), H, EWorkshopFault::None);
	H = FHouse(); H.bHole = true; Expect(TEXT("un trou dans le toit"), H, EWorkshopFault::None);
	H = FHouse(); H.bUpper = true; TestEqual(TEXT("deux etages : on compte le sol, une fois"), Expect(TEXT("deux etages"), H, EWorkshopFault::None).Cells.Num(), Good.Cells.Num());
	H = FHouse(); H.bRoof = false; Expect(TEXT("sans toit"), H, EWorkshopFault::NoFloor);
	H = FHouse(); H.Walls = 2; Expect(TEXT("deux murs manquent"), H, EWorkshopFault::NoWalls);
	H = FHouse(); H.W = H.D = 12; Expect(TEXT("trop petite"), H, EWorkshopFault::TooSmall);
	H = FHouse(); H.W = H.D = 120; Expect(TEXT("une cathedrale"), H, EWorkshopFault::TooBig);
	H = FHouse(); H.bOpenField = true; Expect(TEXT("un champ"), H, EWorkshopFault::NoFloor);
	return true;
}

#endif
