# Solutions — phase 10E

Chaque solution a été compilée et essayée avec le test de la fin. Les lignes `-` sont remplacées par les lignes `+`.

## 1. Prédire

a) 100 / 10 = 10, puis 100 / 9 = 11,1 donc 12, puis 100 / 8 = 12,5 donc 13 : **35**. b) La hausse s'arrête à 11 : 10 + 11 + 11 = **32**. c) Le plafond est 20 : 10, puis 20 / 1 = 20, puis il n'y en a plus et l'on paie le plafond : **50**.

## 2. Expliquer

« Combien pour une hache ? » Il annonce 500, et ce prix est écrit dans le marchandage en cours. Puis « d'accord », avec la quantité 100. Sans la ligne, le vendeur céderait cent haches pour 500. On n'accepte que ce qui a été dit.

## 3. Le bug

**0** : il prend les objets gratuitement. **−1000** : il prend les objets **et** 1000 deniers dans la caisse du vendeur. Le test `Money < Total` est vrai pour personne dans les deux cas. Interdire les prix négatifs ne suffit pas : 1 denier passerait. Le bon prix est celui que le **vendeur** a accepté, et l'offre n'est qu'une question.

## 4. Le sel

Une ligne. La forme est calculée par le serveur et envoyée avec l'étal. Le nom du bien, lui, ne change pas : la sauvegarde ne sait même pas qu'une forme existe.

Dans `Private/Sim/SimTradeView.cpp` :

```diff
-	if (In({ TEXT("Biere"), TEXT("Tonneau") }))
+	if (In({ TEXT("Biere"), TEXT("Tonneau"), TEXT("Sel") }))
```

## 5. Deux chargements

Une double boucle sur une liste d'une ou deux lignes. On compare les joueurs, pas les chargements : deux joueurs peuvent porter le même bien.

Dans `Private/Sim/SimPlayerTrade.cpp` :

```diff
-	for (const FSimPlayerLoan& X : World.PlayerLoans) { if (!IsPlayerCharacter(
+	for (int32 i = 0; i < World.PlayerTasks.Num(); ++i)
+	{
+		for (int32 k = 0; k < i; ++k) { if (World.PlayerTasks[k].Player == World.PlayerTasks[i].Player) { OutError = TEXT("un joueur porte deux chargements"); return false; } }
+	}
+	for (const FSimPlayerLoan& X : World.PlayerLoans) { if (!IsPlayerCharacter(
```

## 6. Le prix rond

S'il refuse d'arrondir 127 à 120, c'est que sa limite est au-dessus de 120. Le joueur vient d'apprendre un morceau du secret. Avec une question gratuite, il recommencerait jusqu'à tout savoir. Quatre essais par jour, et chacun compte : c'est ce qui rend le secret solide.

Dans `Public/Sim/SimPlayerTrade.h` :

```diff
-Order = 4, Leave = 5, Count };
+Order = 4, Leave = 5, Round = 6, Count };
```

```diff
-// --- Porter ---
+/** Exercice 6 : la dizaine juste en dessous, sans passer sous Floor. Pure. */
+VOXELAISIMULATIONMODULE_API int64 RoundPrice(int64 Ask, int64 Floor);
+
+// --- Porter ---
```

Dans `Private/Sim/SimPlayerTrade.cpp` :

```diff
-FTradeAnswer PlayerTrade(FSimWorld& World,
+int64 RoundPrice(int64 Ask, int64 Floor)
+{
+	const int64 Round = Ask / 10 * 10;
+	return Round > 0 && Round >= Floor ? Round : Ask;
+}
+
+FTradeAnswer PlayerTrade(FSimWorld& World,
```

```diff
-	int64 Total = 0;
-	Answer.Reply = ETradeReply::Price; 
+	if (Offer.Act == ETradeAct::Round && !Offer.bSell && D.Offers < Rules.Offers) { ++D.Offers; D.Ask = RoundPrice(D.Ask, S); }   // exercice 6
+
+	int64 Total = 0;
+	Answer.Reply = ETradeReply::Price; 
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


#include "Sim/SimPlayerTrade.h"
#include "Sim/SimPlayers.h"
#include "Sim/SimTradeView.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FExo10ETest, "VoxelSim.Exo.Phase10E", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FExo10ETest::RunTest(const FString&)
{
	// 1. Predire
	TestEqual(TEXT("1a"), RisingCost(10, 3, 10, 10000), (int64)35);
	TestEqual(TEXT("1b"), RisingCost(10, 3, 10, 100), (int64)32);
	TestEqual(TEXT("1c"), RisingCost(10, 3, 2, 1000), (int64)50);

	// 4. Le sel en tonneau
	TestTrue(TEXT("4 : le sel"), TradeView::ShapeOf(TEXT("Sel")) == EPileShape::Barrel);
	TestTrue(TEXT("4 : pas le ble"), TradeView::ShapeOf(TEXT("Ble")) == EPileShape::Sack);

	// 5. Un seul chargement par joueur
	FSimWorld World;
	ExoWorld(World, 4005);
	FSimPlayerTask T;
	T.Player = RegisterPlayerCharacter(World, FGuid(1, 1, 1, 1), ENpcSex::Male);
	T.From = World.Locations[0].Id;
	T.To = World.Locations[1].Id;
	T.Good = TEXT("Ble");
	T.Kg = 30;
	T.Pay = 100;
	World.PlayerTasks.Add(T);
	FString Error;
	TestTrue(TEXT("5 : un sac"), ValidatePlayerTrade(World, Error));
	World.PlayerTasks.Add(T);
	TestFalse(TEXT("5 : deux sacs"), ValidatePlayerTrade(World, Error));
	World.PlayerTasks[1].Player = RegisterPlayerCharacter(World, FGuid(2, 2, 2, 2), ENpcSex::Female);
	TestTrue(TEXT("5 : deux joueurs, un sac chacun"), ValidatePlayerTrade(World, Error));

	// 6. Un prix rond
	TestEqual(TEXT("6 : 127"), RoundPrice(127, 100), (int64)120);
	TestEqual(TEXT("6 : sa limite est au-dessus"), RoundPrice(127, 125), (int64)127);
	TestEqual(TEXT("6 : deja rond"), RoundPrice(120, 100), (int64)120);
	TestEqual(TEXT("6 : jamais gratuit"), RoundPrice(7, 0), (int64)7);
	return true;
}
```
