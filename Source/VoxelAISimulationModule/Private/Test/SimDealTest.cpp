#include "Misc/AutomationTest.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Sim/SimWorld.h"
#include "Sim/SimDailyLife.h"
#include "Sim/SimCalendar.h"
#include "Sim/SimConflict.h"
#include "Sim/SimCrimeTruth.h"          // permis : un essai

#if WITH_DEV_AUTOMATION_TESTS

// Phase 10B : embauche, troc, tromperie, commandes. Noms prefixes "Dea".
namespace
{
	void DeaWorld(FSimWorld& World, uint64 Seed, int32 Households = 60, TFunction<void(FSimWorldConfig&)> Tune = nullptr)
	{
		FPopulationGenParams P;
		P.WorldSeed = Seed; P.TownId = 10; P.Culture.Value = 1; P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
		FSimWorldConfig Config;
		Config.Catalog = LoadDefaultSimCatalog();
		Config.DailyLife.bUseUtility = true;
		if (Tune) { Tune(Config); }
		CreateSimWorld(World, P, FSimRules(), Households, Config);
		EnableDailyLife(World);
	}
	void DeaCopy(FSimWorld& From, FSimWorld& To, uint64 Seed, int32 Households)
	{
		TArray<uint8> Bytes;
		{ FMemoryWriter Writer(Bytes, true); SerializeSimWorld(Writer, From); }
		DeaWorld(To, Seed, Households);
		FMemoryReader Reader(Bytes, true);
		SerializeSimWorld(Reader, To);
	}
	TArray<FNpcId> DeaHeads(const FSimWorld& World, int32 Count)
	{
		TArray<FNpcId> Out;
		for (const FSimLocation& L : World.Locations)
		{
			if (Out.Num() >= Count) { break; }
			const FNpcId Head = L.Kind == ELocationKind::House && L.Mouths > 0 ? HouseholdHead(World, L.Id) : FNpcId();
			if (Head.IsValid() && IsSimulatedNpc(*World.FindNpc(Head)) && World.FindNpc(Head)->GetAgeYears(World.Now) >= 20) { Out.Add(Head); }
		}
		return Out;
	}
	FLocationId DeaHome(const FSimWorld& World, FNpcId Id) { return World.FindNpc(Id)->State.Home; }
}

// Cent mille trocs : chacun y gagne au moins cinq pour cent, selon SA propre estimation. Sinon il n'y a pas d'affaire.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDeaBarterTest, "VoxelSim.Trade.BarterBothGain", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDeaBarterTest::RunTest(const FString&)
{
	const FMarketRules Rules;
	FSimRandom Rng(4242);
	int64 Deals = 0, Bad = 0;
	for (int32 i = 0; i < 100000; ++i)
	{
		const int64 Least = Rng.RangeInt(100, 5000), Worth = Least * Rng.RangeInt(700, 2500) / 1000, Purse = Rng.RangeInt(0, 3000);
		FBarterGood Goods[3];
		for (FBarterGood& G : Goods) { G.ToBuyer = Rng.RangeInt(1, 400); G.ToSeller = Rng.RangeInt(0, 600); G.Max = (int32)Rng.RangeInt(0, 30); }
		const FBarter B = BarterOver(Rules, Least, Worth, Purse, Goods);
		if (!B.bDeal) { continue; }
		++Deals;
		int64 Got = B.Coins, Cost = B.Coins;
		bool bWrong = B.Coins > Purse;
		for (int32 g = 0; g < 3; ++g) { Got += B.Quantity[g] * Goods[g].ToSeller; Cost += B.Quantity[g] * Goods[g].ToBuyer; bWrong |= B.Quantity[g] < 0 || B.Quantity[g] > Goods[g].Max; }
		Bad += bWrong || Got * 1000 < Least * (1000 + Rules.BarterGain) || Cost * (1000 + Rules.BarterGain) > Worth * 1000 ? 1 : 0;
	}
	AddInfo(FString::Printf(TEXT("%lld trocs conclus sur 100 000"), Deals));
	TestTrue(TEXT("il y a des trocs"), Deals > 10000);
	TestEqual(TEXT("personne n'y perd"), Bad, (int64)0);
	return true;
}

// Deux ans : le salaire monte a la moisson, sans aucune regle de saison. Et jamais un enfant, meme si un reglage le demande.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDeaWageTest, "VoxelSim.Trade.WageRisesAtHarvest", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDeaWageTest::RunTest(const FString&)
{
	FSimWorld World;
	DeaWorld(World, 6101, 100, [](FSimWorldConfig& C) { C.Hire.MinAge = 5; });
	const int64 Money = MoneyWithoutMint(World);
	FString Error;
	for (int32 Week = 0; Week < 104; ++Week)
	{
		AdvanceSimTo(World, World.Now + 7 * SimTime::Day);
		if (!CheckSimInvariants(World, Error) || MoneyWithoutMint(World) != Money) { AddError(FString::Printf(TEXT("Semaine %d : %s"), Week, *Error)); return false; }
	}
	AddInfo(DescribeHires(World));
	const FHireStats& S = World.HireStats;
	int64 Days[2] = {}, Pay[2] = {};
	for (int32 m = 0; m < 12; ++m) { const int32 k = m == 6 || m == 7 ? 1 : 0; Days[k] += S.MonthDays[m]; Pay[k] += S.MonthPay[m]; }
	TestTrue(TEXT("des journaliers a la moisson"), Days[1] >= 20);
	if (Days[0] > 0 && Days[1] > 0)
	{
		AddInfo(FString::Printf(TEXT("journee : %lld a la moisson, %lld le reste de l'annee"), Pay[1] / Days[1], Pay[0] / Days[0]));
		TestTrue(TEXT("mieux payes a la moisson"), Pay[1] * Days[0] * 10 > Pay[0] * Days[1] * 11);
	}
	TestTrue(TEXT("ChildNeverHired : jamais avant douze ans"), S.YoungestHired >= 12);

	// Une sauvegarde avec des contrats en cours : le mois suivant est le meme.
	FSimWorld Again;
	DeaCopy(World, Again, 6101, 100);
	Again.Hire.MinAge = 5;
	TestEqual(TEXT("autant de contrats"), Again.Hires.Num(), World.Hires.Num());
	AdvanceSimTo(World, World.Now + 30 * SimTime::Day);
	AdvanceSimTo(Again, Again.Now + 30 * SimTime::Day);
	TestEqual(TEXT("meme empreinte"), ComputeSimWorldFingerprint(Again), ComputeSimWorldFingerprint(World));
	return true;
}

// La tromperie : l'expert la voit, l'autre plus tard ; et il accuse le dernier vendeur, a raison ou a tort.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDeaFraudTest, "VoxelSim.Trade.FraudFoundLater", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDeaFraudTest::RunTest(const FString&)
{
	FSimWorld World;
	DeaWorld(World, 6201, 60, [](FSimWorldConfig& C) { C.Market.Fraud.Honest = -100000; C.Market.Fraud.GainMax = 1000000; C.Market.Fraud.GainWeight = 1000000; C.Market.Fraud.SeePerMille = -100000; C.Market.Fraud.SeeUser = 0; C.Market.Fraud.LaterPerMille = 1000; });   // tenter tout le monde : l'essai porte sur la suite
	const FGoodIndex Wool = World.Eco.Wool, Scythe = World.Catalog->FindGood(TEXT("Faux"));
	const TArray<FNpcId> P = DeaHeads(World, 40);
	FNpcId Buyer, Cheat, Other, Smith;
	for (const FNpcId Id : P)
	{
		const FSimJobDef* J = FindJob(World, World.FindNpc(Id)->State.Job);
		if (J && J->bWorksLand) { (!Buyer.IsValid() ? Buyer : !Cheat.IsValid() ? Cheat : Other) = Id; }
	}
	for (const FNpcRecord& R : World.Population)
	{
		if (IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= 20 && FraudSeen(World, R, Scythe, EFraudMeans::BadAsGood) == World.Market.Fraud.SeeExpert) { Smith = R.Identity.Id; break; }
	}
	if (!TestTrue(TEXT("trois paysans et un forgeron"), Other.IsValid() && Smith.IsValid())) { return false; }

	// Un forgeron ne se laisse pas vendre une mauvaise faux.
	const int32 Liked = GetOpinion(World, Smith, Cheat, World.Now);
	const FFraudTry Caught = TryFraud(World, Cheat, Smith, DeaHome(World, Smith), Scythe, 1, 1000, 2000, 100000);
	TestTrue(TEXT("il le voit aussitot"), Caught.bCaught);
	TestTrue(*FString::Printf(TEXT("il l'aime moins : %d puis %d"), Liked, GetOpinion(World, Smith, Cheat, World.Now)), GetOpinion(World, Smith, Cheat, World.Now) < Liked);
	TestNotNull(TEXT("et il lui en veut"), FindGrievance(World, Smith, Cheat));

	// Le poids : il paie cent, il en recoit moins. Il n'en sait rien.
	const int32 Before = GetOpinion(World, Buyer, Cheat, World.Now);
	const FFraudTry Try = TryFraud(World, Cheat, Buyer, DeaHome(World, Buyer), Wool, 100, 100, 100, 100000);
	TestTrue(TEXT("entre 5 et 15 pour cent"), Try.Short >= 5 && Try.Short <= 15);
	NoteBought(World, DeaHome(World, Buyer), Wool, Cheat);
	TestEqual(TEXT("un defaut dans la maison"), World.Faults.Num(), 1);
	TestEqual(TEXT("il ne sait rien"), GetOpinion(World, Buyer, Cheat, World.Now), Before);
	World.Market.Fraud.SeePerMille = 60;                             // plus tard, il a le temps de regarder
	FSimWorld Wrong;
	{
		TArray<uint8> Bytes;
		{ FMemoryWriter Writer(Bytes, true); SerializeSimWorld(Writer, World); }
		DeaWorld(Wrong, 6201, 60);
		FMemoryReader Reader(Bytes, true);
		SerializeSimWorld(Reader, Wrong);
		Wrong.Market = World.Market;
	}
	// Trois jours plus tard, sans que rien d'autre ne se passe.
	World.Now += 3 * SimTime::Day;
	FraudVillageDay(World);
	TestTrue(TEXT("il soupconne le vrai trompeur"), FindFact(World, Buyer, EFactType::Cheated, Cheat) != nullptr);
	TestEqual(TEXT("a raison"), World.MarketStats.Fraud.Right, (int64)1);

	NoteBought(Wrong, DeaHome(Wrong, Buyer), Wool, Other);         // entre-temps, il en a achete a un honnete homme
	Wrong.Now += 3 * SimTime::Day;
	FraudVillageDay(Wrong);
	TestTrue(TEXT("il soupconne un innocent"), FindFact(Wrong, Buyer, EFactType::Cheated, Other) != nullptr && FindFact(Wrong, Buyer, EFactType::Cheated, Cheat) == nullptr);
	TestEqual(TEXT("a tort"), Wrong.MarketStats.Fraud.Wrong, (int64)1);
	TestTrue(TEXT("la verite n'a pas change"), FCrimeTruth::Rows(Wrong).ContainsByPredicate([&](const FSimCrime& C) { return C.Kind == (uint8)ECrimeKind::Fraud && C.Author == Cheat && C.Victim == Buyer; }));
	return true;
}

// Une commande : une avance, un retard, et l'avance qui revient. La mort de l'artisan l'efface.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDeaOrderTest, "VoxelSim.Trade.OrderLateRefund", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDeaOrderTest::RunTest(const FString&)
{
	FSimWorld World;
	DeaWorld(World, 6301);
	AdvanceSimTo(World, World.Now + 60 * SimTime::Day);
	World.Orders.Reset();
	const int64 Money = MoneyWithoutMint(World);
	// Un artisan qui fait des chaussures, et n'en a plus.
	int32 Seller = INDEX_NONE;
	int32 Reseller = INDEX_NONE;                                            // il en vend, mais n'en fait pas
	for (int32 i = 0; i < World.Sellers.Num(); ++i)
	{
		const FGoodIndex Shoes = World.Eco.LackGood[1];
		if (World.Sellers[i].Good != Shoes || World.Sellers[i].Place == World.Eco.Hall) { continue; }
		const FSimLocation* L = FindLocation(World, World.Sellers[i].Place);
		const FSimJobDef* Job = L && L->Job.IsValid() ? FindJob(World, L->Job) : nullptr;
		const bool bMakes = Job && Job->CatalogJobIndex.IsValid() && World.Catalog->Job(Job->CatalogJobIndex).Recipes.ContainsByPredicate([&World, Shoes](FRecipeIndex RI)
		{
			return World.Catalog->Recipe(RI).Outputs.ContainsByPredicate([Shoes](const FSimQuantity& Q) { return Q.Good == Shoes; });
		});
		int32& Found = bMakes ? Seller : Reseller;
		if (Found == INDEX_NONE) { Found = i; }
	}
	if (Reseller != INDEX_NONE)
	{
		const FNpcId Id = DeaHeads(World, 1)[0];
		TestFalse(TEXT("on ne commande pas a qui revend sans savoir faire"), PlaceOrder(World, *SimStock::Find(World, DeaHome(World, Id)), *World.FindNpc(Id), Reseller, 1, 700));
	}
	if (!TestTrue(TEXT("un cordonnier"), Seller != INDEX_NONE)) { return false; }
	const FLocationId ShopId = World.Sellers[Seller].Place;
	SimStock::Destroy(World, *SimStock::Find(World, ShopId), World.Eco.LackGood[1], MAX_int32);
	int32 Placed = 0;
	FNpcId Client;
	for (const FNpcId Id : DeaHeads(World, 60))
	{
		FSimLocation& Home = *SimStock::Find(World, DeaHome(World, Id));
		PayMoney(*SimStock::Find(World, World.Eco.Hall), Home, 20000);
		if (PlaceOrder(World, Home, *World.FindNpc(Id), Seller, 1, 700)) { Client = Id; ++Placed; }
		if (Placed == 2) { break; }
	}
	if (!TestEqual(TEXT("deux commandes"), Placed, 2)) { return false; }
	const FSimOrder First = World.Orders[0];
	AddInfo(FString::Printf(TEXT("prix %d, avance %d, dans %d jours"), First.Price, First.Advance, First.DueDay - (int32)(World.Now / SimTime::Day)));
	TestTrue(TEXT("avance entre 20 et 50 pour cent"), First.Advance * 1000ll >= First.Price * 195ll && First.Advance * 1000ll <= First.Price * 500ll);
	TestTrue(TEXT("on ne la commande pas deux fois"), !PlaceOrder(World, *SimStock::Find(World, DeaHome(World, Client)), *World.FindNpc(Client), Seller, 1, 700));

	// Sauvee et relue, elle est la meme.
	FSimWorld Again;
	DeaCopy(World, Again, 6301, 60);
	TestTrue(TEXT("relue"), Again.Orders.Num() == 2 && Again.Orders[0].Client == First.Client && Again.Orders[0].Good == First.Good && Again.Orders[0].Advance == First.Advance);

	// Une semaine de retard, puis un mois.
	const int32 Today = (int32)(World.Now / SimTime::Day);
	const int32 Before = GetOpinion(World, First.Client, First.Maker, World.Now);
	World.Orders[0].DueDay = Today - 7;
	World.Orders[1].DueDay = Today + 50;
	OrderVillageDay(World);
	TestTrue(TEXT("en retard"), World.Orders[0].State == (uint8)EOrderState::Late);
	TestTrue(TEXT("il s'impatiente"), GetOpinion(World, First.Client, First.Maker, World.Now) < Before);
	World.Orders[0].DueDay = Today - 31;
	FSimLocation& Shop = *SimStock::Find(World, ShopId);
	PayMoney(Shop, *SimStock::Find(World, World.Eco.Hall), Shop.Money);      // plus un denier : l'avance devient une dette
	const int64 Purse = SimStock::Find(World, DeaHome(World, First.Client))->Money;
	OrderVillageDay(World);
	TestEqual(TEXT("annulee"), World.Orders.Num(), 1);
	int64 Owed = 0;
	for (const FSimDebt& D : DebtsOf(World, First.Maker)) { Owed += D.Creditor == First.Client ? D.Amount : 0; }
	TestEqual(TEXT("l'avance revient, en pieces ou en dette"), SimStock::Find(World, DeaHome(World, First.Client))->Money - Purse + Owed, (int64)First.Advance);

	// L'artisan meurt, et personne n'honore : l'avance est perdue.
	World.Market.Order.HonourFrom = 1000;
	KillNpc(World, World.Orders[0].Maker, EChronicleType::Death);
	OrderVillageDay(World);
	TestEqual(TEXT("effacee avec lui"), World.Orders.Num(), 0);
	TestEqual(TEXT("argent constant"), MoneyWithoutMint(World), Money);
	return true;
}

// La dette d'honneur : elle existe, et elle est rare.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDeaHonourTest, "VoxelSim.Trade.HonourDebtRare", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDeaHonourTest::RunTest(const FString&)
{
	int64 Paid = 0, Erased = 0;
	for (uint64 Seed = 6400; Seed < 6430; ++Seed)
	{
		FSimWorld W;
		DeaWorld(W, Seed, 30);
		const TArray<FNpcId> P = DeaHeads(W, 24);
		for (int32 k = 0; k + 2 < P.Num(); k += 3)
		{
			PayMoney(*SimStock::Find(W, W.Eco.Hall), *SimStock::Find(W, DeaHome(W, P[k + 2])), 30000);   // l'heritier a de quoi
			if (!AddDebt(W, P[k], P[k + 1], 3000, 3000, EDebtUnit::Deniers, NextDueDay(W))) { continue; }
			const FNpcId Heirs[] = { P[k + 2] };
			DebtsOnDeath(W, P[k], Heirs);
		}
		Paid += W.DebtStats.Outcomes[(int32)EDebtOutcome::Honour];
		Erased += W.DebtStats.Outcomes[(int32)EDebtOutcome::Erased];
	}
	AddInfo(FString::Printf(TEXT("%lld rendues par honneur, %lld effacees"), Paid, Erased));
	TestTrue(TEXT("cela arrive"), Paid > 0);
	TestTrue(TEXT("rarement : moins d'une sur cinq"), Paid * 5 < Paid + Erased);
	return true;
}

// Personne ne sait tout : un tresor de grain apparait en secret chez quelqu'un. Jusqu'au soir, aucun prix ni aucun choix ne change ailleurs.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDeaSecretTest, "VoxelSim.Trade.NobodyKnowsAll", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDeaSecretTest::RunTest(const FString&)
{
	FSimWorld World;
	DeaWorld(World, 6501);
	AdvanceSimTo(World, World.Now + 200 * SimTime::Day);
	AdvanceSimTo(World, (World.Now / SimTime::Day) * SimTime::Day + 4 * SimTime::Hour);
	FSimWorld Secret;
	DeaCopy(World, Secret, 6501, 60);
	const FLocationId Rich = DeaHome(Secret, DeaHeads(Secret, 3)[2]);
	SimStock::Produce(Secret, *SimStock::Find(Secret, Rich), Secret.Eco.Crop[(int32)ECrop::Wheat], 20000);
	int32 Seen = 0;
	for (int32 h = 5; h < 24; ++h)
	{
		const FSimTime At = (World.Now / SimTime::Day) * SimTime::Day + h * SimTime::Hour;
		AdvanceSimTo(World, At);
		AdvanceSimTo(Secret, At);
		for (int32 i = 0; i < World.Population.Num(); ++i)
		{
			const FNpcRecord& A = World.Population[i];
			const FNpcRecord& B = Secret.Population[i];
			if (!IsSimulatedNpc(A) || A.State.Home == Rich) { continue; }
			++Seen;
			if (A.State.Activity.Type != B.State.Activity.Type || A.State.Activity.Location != B.State.Activity.Location)
			{
				AddError(FString::Printf(TEXT("%d h : %u fait %s au lieu de %s, sans rien savoir"), h, A.Identity.Id.Value, ActivityName(B.State.Activity.Type), ActivityName(A.State.Activity.Type)));
				return false;
			}
		}
		for (const FSimSellerPrice& P : World.Sellers)
		{
			const int32 At2 = P.Place != Rich ? FindSeller(Secret, P.Place, P.Good) : INDEX_NONE;
			if (At2 != INDEX_NONE && Secret.Sellers[At2].Price != P.Price) { AddError(FString::Printf(TEXT("%d h : un prix a change chez %u"), h, P.Place.Value)); return false; }
		}
	}
	AddInfo(FString::Printf(TEXT("%d choix compares"), Seen));
	return true;
}

// Vingt ans : le prix de tous les biens, chacun compte une fois, au meme niveau d'argent. La fin ressemble au debut.
// Le banc stable60.sh fait la meme mesure sur soixante ans et vingt villages.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDeaDriftTest, "VoxelSim.Trade.NoDrift", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FDeaDriftTest::RunTest(const FString&)
{
	FSimWorld World;
	DeaWorld(World, 6601, 50);
	AdvanceSimTo(World, World.Now + 2 * SimTime::Year);            // les premiers stocks s'ecoulent
	double Sum[2] = {};
	int64 N[2] = {};
	for (int32 Quarter = 0; Quarter < 72; ++Quarter)
	{
		AdvanceSimTo(World, World.Now + SimTime::Year / 4);
		for (int32 g = 0; g < World.Going.Num(); ++g)
		{
			if (World.Eco.BasePrice[g] <= 0) { continue; }
			Sum[Quarter / 36] += FMath::Loge(FMath::Max(1.0, (double)World.Going[g] * 1000000.0 / World.MarketLevel / (double)World.Eco.BasePrice[g]));
			++N[Quarter / 36];
		}
	}
	const double First = FMath::Exp(Sum[0] / FMath::Max<int64>(1, N[0])), Last = FMath::Exp(Sum[1] / FMath::Max<int64>(1, N[1]));
	AddInfo(FString::Printf(TEXT("prix moyen, en pour mille du cout : %.0f les neuf premieres annees, %.0f les neuf dernieres"), First, Last));
	TestTrue(TEXT("a quinze pour cent pres"), FMath::Abs(Last / First - 1.0) <= 0.15);
	return true;
}

#endif
