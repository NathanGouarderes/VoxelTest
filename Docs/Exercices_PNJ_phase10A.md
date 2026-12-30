# Exercices — phase 10A : biens, métiers, qualité, bêtes, besoins

Tous les chemins partent de `Source/VoxelAISimulationModule/`. Écris tes tests dans un fichier à toi, par exemple `Private/Test/MesExercices10ATest.cpp`, avec un nom qui
commence par `VoxelSim.Exo`. **Travaille sur une branche à part** : les exercices 4 à 6 modifient le jeu. Les solutions sont dans
`Docs/Solutions_PNJ_phase10A.md`.

## 1. Prédire (à la main)

Avec les réglages de départ de `FTradeRules` (`Public/Sim/SimTrade.h`) :

- a) `TradeSpeed(T, 15 * T.MinutesPerYear, false)` ? La division est entière.
- b) `TradeSpeed(T, 2 * T.MinutesPerYear, true)` : deux ans après un changement de métier.
- c) `QualityFromNote(T, 1149)` ?

**Réussi si** trois tests confirment tes réponses.

## 2. Expliquer une ligne

Dans `Public/Sim/SimTrade.h` :

```cpp
enum class EQuality : uint8 { Common = 0, Poor = 1, Good = 2, Excellent = 3, Count };
```

Il serait plus naturel d'écrire `Poor` en premier. **Réussi si** tu dis ce qui arriverait à un village sauvegardé avant la phase 10.

## 3. Trouver le bug

Version modifiée de `SeedAnimals` (`Private/Sim/SimAnimals.cpp`), qui donne une fiche aux bœufs d'une vieille sauvegarde :

```cpp
for (int32 i = L.Stock.Num() - 1; i >= 0; --i)
{
	const FSimStockLine Line = L.Stock[i];
	if (BeastOf(World, Line.GoodIndex) == INDEX_NONE) { continue; }
	L.Stock.RemoveAt(i);
	SimStock::AddWorn(World, L, Line.GoodIndex, Line.Quantity, Line.Durability);
}
```

Une maison a deux lignes : un bœuf neuf, puis un bœuf à moitié usé. `AddWorn` remet toujours la bête **à l'usure maximale** et regroupe les lignes pareilles.

**Réussi si** tu déroules la boucle et trouves combien de fiches sont créées, puis dis comment corriger.

## 4. Ajouter des lignes de données : la grande fournée

Un potier peut remplir son four davantage. Dans `Content/SimCatalog/Recipes.json`, copie `CuirePots` sous le nom `GrandeFournee` : 20 argiles et 8 bois donnent 16 pots, en 720 minutes.
Donne-la au métier `Potter` dans `Jobs.json`.

Avant de tester, calcule à la main le gain d'une journée de 408 minutes : `(valeur des sorties − valeur des entrées) × 408 / minutes`. Argile 1, bois 2, pot 6.

**Réussi si** un test trouve 22 pour `CuirePots` et 34 pour `GrandeFournee`, et si `VoxelSim.Catalog.Compiles` passe toujours. Pourquoi gagne-t-il plus, alors que le four est plus long ?

## 5. Un test qui échoue, puis qui passe

Une personne ne devrait pas être à la fois crieur et bourreau. Écris le test : mets deux `FSimTownDuty` au même `Holder` dans `World.TownDuties`, puis `ValidateTrades` doit être faux.
Il échoue. Corrige `ValidateTrades` (`Private/Sim/SimTrade.cpp`). Attention : `ETownDuty::HealerDay` n'est pas une fonction, c'est le compteur des visites d'un guérisseur.

**Réussi si** le test échoue avant, passe après, et si `VoxelSim.Craft` passe toujours.

## 6. Un petit mécanisme complet : le maître corrige

Un débutant fait de meilleures pièces s'il y a un ancien du même métier au village.

- dans `FTradeRules` : `MasterYears = 10`, `PupilYears = 5`, `MasterBonus = 20` ;
- `bool HasMaster(const FSimWorld& World, const FNpcRecord& Maker)`, pure : lui a moins de 5 ans de pratique, et quelqu'un d'**autre** en a au moins 10 dans le même métier. `TradeYears` compte les années ;
- dans `CraftQuality`, ajoute le bonus à la note.

**Réussi si** un potier seul n'a pas de maître, en a un quand un potier de 12 ans de pratique existe, et si l'ancien n'en a pas.
