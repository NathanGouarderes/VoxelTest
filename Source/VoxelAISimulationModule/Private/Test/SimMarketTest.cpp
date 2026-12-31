#include "Misc/AutomationTest.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Sim/SimWorld.h"
#include "Sim/SimDailyLife.h"
#include "Sim/SimCalendar.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	void MktTestWorld(FSimWorld& World, uint64 Seed, int32 Households = 60, bool bMarket = true)
	{
		FPopulationGenParams P;
		P.WorldSeed = Seed; P.TownId = 10; P.Culture.Value = 1; P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
		FSimWorldConfig Config;
		Config.Catalog = LoadDefaultSimCatalog();
		Config.DailyLife.bUseUtility = true;
		Config.Market.bEnabled = bMarket;
		CreateSimWorld(World, P, FSimRules(), Households, Config);
		EnableDailyLife(World);
	}
	// Des foyers differents, chacun avec un chef adulte.
	TArray<FNpcId> MktTestHeads(const FSimWorld& World, int32 Count, bool bLand)
	{
		TArray<FNpcId> Out;
		for (const FSimLocation& L : World.Locations)
		{
			if (Out.Num() >= Count) { break; }
			if (L.Kind != ELocationKind::House || L.Mouths == 0 || (FindParcel(World, L.Id) != nullptr) != bLand) { continue; }
			const FNpcId Head = HouseholdHead(World, L.Id);
			if (Head.IsValid() && World.FindNpc(Head)->GetAgeYears(World.Now) >= 20) { Out.Add(Head); }
		}
		return Out;
	}
	FSimLocation& MktTestHome(FSimWorld& World, FNpcId Id) { return *SimStock::Find(World, World.FindNpc(Id)->State.Home); }
}

// Une bourse ne passe jamais sous zero, et une vieille sauvegarde endettee se charge sans creer un denier.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMktNoNegativeTest, "VoxelSim.Trade.NoNegativePurse", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMktNoNegativeTest::RunTest(const FString&)
{
	FString Error;
	FSimWorld World;
	MktTestWorld(World, 5101);
	const int64 Money = MoneyWithoutMint(World);
	for (int32 Day = 0; Day < 400; ++Day)
	{
		AdvanceSimTo(World, World.Now + SimTime::Day);
		if (!ValidateDebts(World, Error) || MoneyWithoutMint(World) != Money) { AddError(FString::Printf(TEXT("Jour %d : %s, argent %lld pour %lld"), Day, *Error, MoneyWithoutMint(World), Money)); return false; }
	}
	AddInfo(DescribeDebts(World));

	// L'ancien monde s'endette vraiment, puis on lui donne les contrats. Une bourse est meme plus vide que la halle n'est pleine.
	FSimWorld Old;
	MktTestWorld(Old, 5102, 60, false);
	AdvanceSimTo(Old, Old.Now + 300 * SimTime::Day);
	const TArray<FNpcId> Poor = MktTestHeads(Old, 4, false);
	FSimLocation& Hall = *SimStock::Find(Old, Old.Eco.Hall);
	for (const FNpcId Id : Poor) { PayMoney(MktTestHome(Old, Id), Hall, 9000 + MktTestHome(Old, Id).Money); }
	FSimLocation& Rich = *SimStock::Find(Old, Old.FindNpc(MktTestHeads(Old, 1, true)[0])->State.Home);
	PayMoney(Hall, Rich, FMath::Max<int64>(0, Hall.Money - 5000));   // la halle a deja depense cet argent
	const int64 Before = MoneyWithoutMint(Old);
	int64 Negative = 0;
	for (const FSimLocation& L : Old.Locations) { Negative -= FMath::Min<int64>(0, L.Money); }
	TestTrue(TEXT("l'ancien monde a des bourses negatives"), Negative >= 36000);
	Old.Market.bEnabled = true;
	AdoptNegativePurses(Old);
	TestEqual(TEXT("pas un denier cree ni perdu"), MoneyWithoutMint(Old), Before);
	TestTrue(*FString::Printf(TEXT("tout est sain : %s"), *Error), ValidateDebts(Old, Error));
	int64 Written = Old.DebtStats.Written;
	bool bRich = false;
	for (const FSimDebt& D : Old.Debts) { Written += D.Amount; bRich |= D.Creditor.IsValid(); }
	TestEqual(TEXT("chaque denier negatif est devenu un contrat"), Written, Negative);
	TestTrue(TEXT("la halle vide : un riche est creancier"), bRich);

	// Une sauvegarde au milieu, et la meme empreinte un mois apres.
	TArray<uint8> Bytes;
	{ FMemoryWriter Writer(Bytes, true); TestTrue(TEXT("ecrit"), SerializeSimWorld(Writer, World)); }
	FSimWorld Again;
	MktTestWorld(Again, 5101);
	{ FMemoryReader Reader(Bytes, true); TestTrue(TEXT("relu"), SerializeSimWorld(Reader, Again)); }
	TestEqual(TEXT("autant de contrats"), Again.Debts.Num(), World.Debts.Num());
	AdvanceSimTo(World, World.Now + 30 * SimTime::Day);
	AdvanceSimTo(Again, Again.Now + 30 * SimTime::Day);
	TestEqual(TEXT("meme empreinte"), ComputeSimWorldFingerprint(Again), ComputeSimWorldFingerprint(World));
	return true;
}

// Ce que l'on ne saisit jamais, qui ne doit jamais rien, et ce qui meurt avec un homme.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMktDebtRulesTest, "VoxelSim.Trade.DebtRules", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMktDebtRulesTest::RunTest(const FString&)
{
	FSimWorld World;
	MktTestWorld(World, 5201);
	const TArray<FNpcId> Heads = MktTestHeads(World, 6, true);
	if (!TestTrue(TEXT("six paysans"), Heads.Num() == 6)) { return false; }

	// SeedsNeverSeized : on lui prend tout ce que la loi permet.
	FSimLocation& Home = MktTestHome(World, Heads[0]);
	const FHomeFood Before = CountHomeFood(World, Home);
	int32 Tools = 0;
	for (const FGoodIndex Tool : World.Eco.FarmTools) { Tools += SimStock::Count(Home, Tool) > 0 ? 1 : 0; }
	const int64 Money = MoneyWithoutMint(World);
	const int64 Got = SeizeGoods(World, Home.Id, World.Eco.Hall, 100000000);
	const FHomeFood After = CountHomeFood(World, Home);
	TestTrue(TEXT("on a pris quelque chose"), Got > 0);
	TestTrue(TEXT("les semences sont la"), After.ReservedKg >= Before.ReservedKg);
	TestTrue(TEXT("et une semaine a manger"), After.DaysLeft >= 7);
	int32 Left = 0;
	for (const FGoodIndex Tool : World.Eco.FarmTools) { Left += SimStock::Count(Home, Tool) > 0 ? 1 : 0; }
	TestEqual(TEXT("un outil de chaque reste"), Left, Tools);
	TestEqual(TEXT("argent constant"), MoneyWithoutMint(World), Money);

	// ChildNeverOwes, et trois dettes au plus.
	for (const FNpcRecord& R : World.Population)
	{
		if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) >= 16) { continue; }
		TestFalse(TEXT("un enfant ne doit rien"), AddDebt(World, R.Identity.Id, Heads[1], 100, 100, EDebtUnit::Deniers, 0));
		break;
	}
	World.Debts.Reset();
	const int32 Due = NextDueDay(World);
	for (int32 k = 1; k <= 4; ++k) { TestEqual(TEXT("trois au plus"), AddDebt(World, Heads[0], Heads[k], 1000, 900, EDebtUnit::Deniers, Due), k <= 3); }
	TestTrue(TEXT("le meme preteur ajoute a son livre"), AddDebt(World, Heads[0], Heads[1], 500, 500, EDebtUnit::Deniers, Due));
	TestEqual(TEXT("une seule ligne, plus grosse"), DebtsOf(World, Heads[0]).Num(), 3);
	TestEqual(TEXT("1500"), DebtOfHome(World, Home.Id, false), (int64)3500);

	// DebtsNotInherited : la dette et la creance meurent avec lui.
	AddDebt(World, Heads[5], Heads[0], 700, 700, EDebtUnit::Deniers, Due);
	KillNpc(World, Heads[0], EChronicleType::Death);
	for (const FSimDebt& D : World.Debts) { TestTrue(TEXT("plus rien a son nom"), D.Debtor != Heads[0] && D.Creditor != Heads[0]); }
	TestEqual(TEXT("argent constant apres la mort"), MoneyWithoutMint(World), Money);

	// Le jour dit. Cinquante mondes : le meme debiteur, cinquante preteurs differents. Les quatre issues existent.
	int64 Outcomes[(int32)EDebtOutcome::Count] = {};
	for (uint64 Seed = 5300; Seed < 5325; ++Seed)
	{
		FSimWorld W;
		MktTestWorld(W, Seed, 30);
		const TArray<FNpcId> P = MktTestHeads(W, 8, true);
		for (int32 k = 1; k < P.Num(); ++k)
		{
			FSimLocation& Purse = MktTestHome(W, P[k]);
			PayMoney(Purse, *SimStock::Find(W, W.Eco.Hall), Purse.Money);
			AddDebt(W, P[k], P[0], 6000, 5000, EDebtUnit::Deniers, (int32)(W.Now / SimTime::Day));
			MergeOpinion(W, P[0], P[k], EOpinionReason::Quarrel, 30 * (k - 4), 90, SimTime::Year);
		}
		const int64 Total = MoneyWithoutMint(W);
		DebtVillageDay(W, SimCalendar::ToDate(W.Now));
		TestEqual(TEXT("argent constant au jour dit"), MoneyWithoutMint(W), Total);
		for (int32 o = 0; o < (int32)EDebtOutcome::Count; ++o) { Outcomes[o] += W.DebtStats.Outcomes[o]; }
	}
	AddInfo(FString::Printf(TEXT("Au jour dit : rendues %lld, delais %lld, travail %lld, gage %lld, justice %lld, effacees %lld"), Outcomes[0], Outcomes[1], Outcomes[2], Outcomes[3], Outcomes[4], Outcomes[5]));
	TestTrue(TEXT("des delais"), Outcomes[(int32)EDebtOutcome::Delay] > 0);
	TestTrue(TEXT("des dettes effacees"), Outcomes[(int32)EDebtOutcome::Forgiven] > 0);
	TestTrue(TEXT("la justice"), Outcomes[(int32)EDebtOutcome::Court] > 0);
	return true;
}

// 200 000 marchandages : jamais un accord impossible, et presque tous les possibles.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMktHaggleTest, "VoxelSim.Trade.HaggleBounds", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMktHaggleTest::RunTest(const FString&)
{
	FMarketRules Rules;
	FSimRandom Rng(777);
	for (int32 Rounds = 2; Rounds <= 4; ++Rounds)
	{
		Rules.Rounds = Rounds;
		int64 Possible = 0, Deals = 0, Bad = 0, Share = 0;
		for (int32 i = 0; i < 200000; ++i)
		{
			const int32 S = (int32)Rng.RangeInt(200, 5000), L = (int32)((int64)S * Rng.RangeInt(600, 2200) / 1000);
			const FHaggle H = HaggleOver(Rules, S, L, (int32)Rng.RangeInt(250, 600), (int32)Rng.RangeInt(250, 600));
			Possible += L >= S ? 1 : 0;
			if (!H.bDeal) { continue; }
			++Deals;
			Bad += H.Price < S || H.Price > L ? 1 : 0;
			Share += L > S ? (int64)(H.Price - S) * 1000 / (L - S) : 500;
		}
		AddInfo(FString::Printf(TEXT("%d tours : %lld accords sur %lld possibles (%lld pour mille), part du vendeur %lld pour mille"), Rounds, Deals, Possible, Deals * 1000 / Possible, Share / Deals));
		TestEqual(TEXT("aucun accord impossible"), Bad, (int64)0);
		if (Rounds == 3) { TestTrue(TEXT("au moins 80 accords possibles sur 100"), Deals * 10 >= Possible * 8); }
	}
	return true;
}

// Un an de marche : rien ne se perd, personne ne sort du total, et une sauvegarde au milieu d'un marche se rejoue pareil.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMktYearTest, "VoxelSim.Trade.NothingLost", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMktYearTest::RunTest(const FString&)
{
	FSimWorld World;
	MktTestWorld(World, 5401);
	const int64 Money = MoneyWithoutMint(World);
	FString Error;
	int32 MarketDays = 0;
	for (int32 Day = 0; Day < 365; ++Day)
	{
		AdvanceSimTo(World, World.Now + SimTime::Day);
		if (!CheckSimInvariants(World, Error) || MoneyWithoutMint(World) != Money) { AddError(FString::Printf(TEXT("Jour %d : %s"), Day, *Error)); return false; }
	}
	AddInfo(DescribeMarket(World));
	TestTrue(TEXT("on vend"), World.MarketStats.AtMarket > 100);
	TestTrue(TEXT("on marchande"), World.MarketStats.Agreed > 100);
	while (!IsMarketDay(World, World.Now / SimTime::Day) && MarketDays++ < 8) { AdvanceSimTo(World, World.Now + SimTime::Day); }
	AdvanceSimTo(World, World.Now + 11 * SimTime::Day / 24);
	TestTrue(TEXT("onze heures, jour de marche : des etals"), World.Stalls.Num() > 5);
	TArray<uint8> Bytes;
	{ FMemoryWriter Writer(Bytes, true); SerializeSimWorld(Writer, World); }
	FSimWorld Again;
	MktTestWorld(Again, 5401);
	{ FMemoryReader Reader(Bytes, true); TestTrue(TEXT("relu"), SerializeSimWorld(Reader, Again)); }
	TestEqual(TEXT("autant d'etals"), Again.Stalls.Num(), World.Stalls.Num());
	TestTrue(*FString::Printf(TEXT("tout est la : %s"), *Error), CheckSimInvariants(Again, Error));
	AdvanceSimTo(World, World.Now + 20 * SimTime::Day);
	AdvanceSimTo(Again, Again.Now + 20 * SimTime::Day);
	TestEqual(TEXT("meme empreinte"), ComputeSimWorldFingerprint(Again), ComputeSimWorldFingerprint(World));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMktTestFairs, "VoxelSim.Trade.FairsFallOnTime", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FMktTestFairs::RunTest(const FString&)
{
	// Les mois se comptent a partir de zero. La foire tombait en juin et en octobre, un mois trop tard.
	FSimWorld World;
	MktTestWorld(World, 5402);
	World.Market.MarketDay = World.Market.RestDay = -1;           // il ne reste que les foires
	TArray<int32> Days;
	for (int32 d = 0; d < 365; ++d) { if (IsMarketDay(World, 1000 * 365 + d)) { Days.Add(d + 1); } }
	TestEqual(TEXT("deux semaines dans l'annee"), Days.Num(), 14);
	if (Days.Num() != 14) { return false; }
	TestEqual(TEXT("du 1er mai"), Days[0], 121);
	TestEqual(TEXT("au 7 mai"), Days[6], 127);
	TestEqual(TEXT("du 24 septembre"), Days[7], 267);
	TestEqual(TEXT("au 30 septembre"), Days[13], 273);
	return true;
}

#endif
