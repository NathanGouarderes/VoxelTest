# Exercices — phase 10E : le joueur achète, vend, commande et tient boutique

Tous les chemins partent de `Source/VoxelAISimulationModule/`. Écris tes tests dans un fichier à toi, par exemple `Private/Test/MesExercices10ETest.cpp`, avec un nom qui
commence par `VoxelSim.Exo`. **Travaille sur une branche à part** : les exercices 4 à 6 modifient le jeu. Les solutions sont dans
`Docs/Solutions_PNJ_phase10E.md`.

## 1. Prédire (à la main)

`RisingCost(Unit, Quantity, Supply, MaxRise)` (`Public/Sim/SimPlayerTrade.h`) : la première unité coûte `Unit`, la suivante `Unit × Supply / ce qui reste`, arrondi au-dessus. `MaxRise` est la hausse permise, pour mille.

- a) `RisingCost(10, 3, 10, 10000)` ?
- b) `RisingCost(10, 3, 10, 100)` ?
- c) `RisingCost(10, 3, 2, 1000)` ? Il n'y en a que deux à vendre.

**Réussi si** trois tests confirment tes réponses.

## 2. Expliquer une ligne

Dans `PlayerTrade` (`Private/Sim/SimPlayerTrade.cpp`), quand la quantité demandée n'est plus la même :

```cpp
if (Offer.Act == ETradeAct::Accept) { return Answer; }
```

**Réussi si** tu donnes la suite de deux clics qui, sans cette ligne, achèterait cent haches au prix d'une.

## 3. Trouver le bug

Version modifiée de la fin d'un achat :

```cpp
const int64 Total = Offer.Price;
if (Me->State.Money < Total) { return TooPoor; }
Me->State.Money -= Total;
L->Money += Total;
AddPlayerGood(World, Player, Offer.Good, Q);
```

**Réussi si** tu trouves **deux** prix qu'un client truqué peut envoyer, et ce que gagne le joueur avec chacun. Quelle vérification laisserait passer les deux ?

## 4. Changer une ligne de données : le sel en tonneau

Sur un étal, le sel est montré en sac. Il voyageait en tonneau. Change `TradeView::ShapeOf` (`Private/Sim/SimTradeView.cpp`).

**Réussi si** un test trouve un tonneau pour `Sel` et toujours un sac pour `Ble`. Pourquoi aucun joueur n'a-t-il besoin de recharger quoi que ce soit ?

## 5. Un test qui échoue, puis qui passe

Un joueur porte un seul chargement à la fois. Le contrôle de la sauvegarde ne le vérifie pas. Écris le test, vois-le échouer, puis corrige `ValidatePlayerTrade` (`Private/Sim/SimPlayerTrade.cpp`).

**Réussi si** le test échoue avant, passe après, et accepte toujours deux joueurs qui portent chacun un sac.

## 6. Une nouvelle action de conversation : « Fais-moi un prix rond »

- `Round`, juste avant `Count` dans `ETradeAct` ;
- `int64 RoundPrice(int64 Ask, int64 Floor)`, pure : la dizaine juste en dessous de `Ask`, si elle ne passe pas sous `Floor`. Sinon, `Ask` ;
- dans `PlayerTrade` : à l'achat seulement, l'action **compte comme une proposition**, et le vendeur annonce le prix rond.

**Réussi si** un test trouve 120 pour (127, 100), 127 pour (127, 125), 120 pour (120, 100) et 7 pour (7, 0). Puis explique : qu'apprend le joueur quand le vendeur refuse d'arrondir ? Pourquoi faut-il que cela lui coûte un essai ?
