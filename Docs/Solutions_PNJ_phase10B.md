# Solutions — phase 10B

Chaque solution a été compilée et essayée avec le test de la fin. Les lignes `-` sont remplacées par les lignes `+`.

## 1. Prédire

a) Il demande 140, l'autre offre 120. 140 est sous 85 % de 200 : **140, au premier tour**. b) 140 contre 78, puis 122 contre 104, puis 118 : c'est le dernier tour et 118 tient sous 130, donc **118, au troisième tour**. c) **Pas d'accord** : l'acheteur ne va jamais jusqu'à 100, et le vendeur n'ira jamais dessous.

## 2. Expliquer

Le potier est seul : son prix **est** le prix ordinaire. S'il monte, l'acheteur croit que le pot vaut plus, donc accepte plus, donc il monte encore. C'est le prix qui ne regarde que lui-même du chapitre 2. La moitié de coût de fabrication est l'ancre. Le grain n'en a pas besoin : il a beaucoup de vendeurs.

## 3. Le bug

`i = 4` : on retire la première, la deuxième glisse en case 4, et `i` passe à 5. On y trouve la troisième, on la retire. **Une dette reste**, au nom d'un mort. On parcourt depuis la fin, `for (int32 i = World.Debts.Num() - 1; i >= 0; --i)` : ce qui glisse a déjà été vu.

## 4. Celui qui a faim

La règle est pure : trois nombres suffisent pour l'essayer. L'ennemi affamé paie comme un inconnu, +100 et −100.

Dans `Public/Sim/SimMarket.h` :

```diff
-	int32 RefuseOpinion = -60;
+	int32 HungryDays = 10, HungryCut = 100;   // exercice 4 : il n'a presque plus a manger, il brade
+	int32 RefuseOpinion = -60;
```

```diff
-/** Le plus qu'il donnerait, selon son besoin.
+/** De combien il plie sa limite, pour mille : l'ami paie moins, l'ennemi plus, et celui qui a faim brade. Pur. */
+VOXELAISIMULATIONMODULE_API int32   SellerBend(const FMarketRules& Rules, int32 Opinion, int32 DaysLeft);
+
+/** Le plus qu'il donnerait, selon son besoin.
```

Dans `Private/Sim/SimMarket.cpp` :

```diff
-{ Bend = -FMath::Clamp(GetOpinion(World, Seller->Identity.Id, Buyer->Identity.Id, World.Now), -100, 100) * 2; }
+
+		{
+			const FSimLocation* Home = FindLocation(World, Seller->State.Home);
+			Bend = SellerBend(World.Market, GetOpinion(World, Seller->Identity.Id, Buyer->Identity.Id, World.Now), Home ? (int32)CountHomeFood(World, *Home).DaysLeft : 1000);
+		}
```

```diff
-int64 BuyerLimit(const FSimWorld& World, FGoodIndex Good, int32 Urgency)
+int32 SellerBend(const FMarketRules& Rules, int32 Opinion, int32 DaysLeft)
+{
+	return -2 * FMath::Clamp(Opinion, -100, 100) - (DaysLeft < Rules.HungryDays ? Rules.HungryCut : 0);
+}
+
+int64 BuyerLimit(const FSimWorld& World, FGoodIndex Good, int32 Urgency)
```

## 5. Le garant

Une seule ligne, dans la boucle qui regarde déjà chaque dette.

Dans `Private/Sim/SimDebt.cpp` :

```diff
-		if (i >= Max && World.Debts[i - Max].Debtor == D.Debtor)
+		if (D.Guarantor.IsValid() && (D.Guarantor == D.Debtor || D.Guarantor == D.Creditor)) { OutError = FString::Printf(TEXT("%u garantit sa propre dette"), D.Guarantor.Value); return false; }
+		if (i >= Max && World.Debts[i - Max].Debtor == D.Debtor)
```

## 6. Le prix de gros

On baisse `S`, car le prix final doit rester entre les deux limites. Une remise après l'accord pourrait descendre sous ce que le vendeur accepte.

Dans `Public/Sim/SimMarket.h` :

```diff
-	int32 DearPerMille = 1500;
+	int32 BulkFrom = 20, BulkStep = 10, BulkCut = 10, BulkMax = 100;   // exercice 6 : le prix de gros
+	int32 DearPerMille = 1500;
```

```diff
-/** S : le moins que le vendeur accepte.
+/** Exercice 6 : la remise pour une grosse quantite, pour mille. Pure. */
+VOXELAISIMULATIONMODULE_API int32 BulkCutPerMille(const FMarketRules& Rules, int32 Quantity);
+/** S : le moins que le vendeur accepte.
```

Dans `Private/Sim/SimMarket.cpp` :

```diff
-		const int32 S = MktSellerLimit(World, P, Seller, Buyer);
-		const int64 Value
+		const int32 S = FMath::Max(1, (int32)((int64)MktSellerLimit(World, P, Seller, Buyer) * (MktOne - BulkCutPerMille(Rules, Q)) / MktOne));
+		const int64 Value
```

```diff
-FHaggle HaggleOver(const FMarketRules& Rules,
+int32 BulkCutPerMille(const FMarketRules& Rules, int32 Quantity)
+{
+	if (Quantity < Rules.BulkFrom) { return 0; }
+	return FMath::Min(Rules.BulkMax, (1 + (Quantity - Rules.BulkFrom) / Rules.BulkStep) * Rules.BulkCut);
+}
+
+FHaggle HaggleOver(const FMarketRules& Rules,
```

## Le test complet

```cpp
namespace
{
	void ExoWorld(FSimWorld& World, uint64 Seed)
	{
		FPopulationGenParams P;
		P.WorldSeed = Seed; P.TownId = 10; P.Culture.Value = 1; P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
		FSimWorldConfig Config;
		Config.Catalog = LoadDefaultSimCatalog();
		Config.DailyLife.bUseUtility = true;
		CreateSimWorld(World, P, FSimRules(), 60, Config);
		EnableDailyLife(World);
	}
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FExo10BTest, "VoxelSim.Exo.Phase10B", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FExo10BTest::RunTest(const FString&)
{
	// 1. Predire
	const FMarketRules M;
	const FHaggle A = HaggleOver(M, 100, 200, 500, 500);
	TestTrue(TEXT("1a : au premier tour, a 140"), A.bDeal && A.Price == 140 && A.Rounds == 1);
	const FHaggle B = HaggleOver(M, 100, 130, 500, 500);
	TestTrue(TEXT("1b : au troisieme tour, a 118"), B.bDeal && B.Price == 118 && B.Rounds == 3);
	TestFalse(TEXT("1c : jamais"), HaggleOver(M, 100, 90, 500, 500).bDeal);

	// 4. Celui qui a faim brade
	TestEqual(TEXT("4 : un inconnu, l'armoire pleine"), SellerBend(M, 0, 60), 0);
	TestEqual(TEXT("4 : un ami"), SellerBend(M, 50, 60), -100);
	TestEqual(TEXT("4 : un ennemi, mais il a faim"), SellerBend(M, -50, 3), 0);

	// 5. Garantir sa propre dette
	FSimWorld World;
	ExoWorld(World, 4101);
	FString Error;
	TArray<FNpcId> Adults;
	for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= 20) { Adults.Add(R.Identity.Id); } }
	AddDebt(World, Adults[0], Adults[1], 1000, 1000, EDebtUnit::Deniers, NextDueDay(World), Adults[2]);
	TestTrue(TEXT("5 : un vrai garant"), ValidateDebts(World, Error));
	World.Debts[0].Guarantor = Adults[0];
	TestFalse(TEXT("5 : le debiteur ne se garantit pas"), ValidateDebts(World, Error));
	World.Debts[0].Guarantor = Adults[1];
	TestFalse(TEXT("5 : le preteur non plus"), ValidateDebts(World, Error));

	// 6. Le prix de gros
	TestEqual(TEXT("6 : 19"), BulkCutPerMille(M, 19), 0);
	TestEqual(TEXT("6 : 20"), BulkCutPerMille(M, 20), 10);
	TestEqual(TEXT("6 : 45"), BulkCutPerMille(M, 45), 30);
	TestEqual(TEXT("6 : 5000"), BulkCutPerMille(M, 5000), 100);
	return true;
}
```
