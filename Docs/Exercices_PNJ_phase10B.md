# Exercices — phase 10B : vendre, marchander, devoir, embaucher, tromper

Tous les chemins partent de `Source/VoxelAISimulationModule/`. Écris tes tests dans un fichier à toi, par exemple `Private/Test/MesExercices10BTest.cpp`, avec un nom qui
commence par `VoxelSim.Exo`. **Travaille sur une branche à part** : les exercices 4 à 6 modifient le jeu. Les solutions sont dans
`Docs/Solutions_PNJ_phase10B.md`.

## 1. Prédire (à la main)

Avec les règles de départ, `HaggleOver(Règles, S, L, 500, 500)` : chacun cède la moitié de l'écart à chaque tour.

- a) `S = 100`, `L = 200`
- b) `S = 100`, `L = 130`
- c) `S = 100`, `L = 90`

Donne le prix et le tour, ou « pas d'accord ». **Réussi si** trois tests confirment tes réponses.

## 2. Expliquer une ligne

Dans `BuyerLimit` (`Private/Sim/SimMarket.cpp`) :

```cpp
const int64 Normal = World.Eco.CropOf(Good) != ECrop::None ? Going : (Going + MktBase(World, Good)) / 2;
```

`Going` est le prix ordinaire au village. **Réussi si** tu dis ce qui arriverait, avec `Going` tout seul, à un village qui n'a qu'un potier.

## 3. Trouver le bug

Version modifiée de `DebtsOnDeath` (`Private/Sim/SimDebt.cpp`), raccourcie :

```cpp
for (int32 i = 0; i < World.Debts.Num(); ++i)
{
	if (World.Debts[i].Debtor != Dead) { continue; }
	DebRemove(World, i);
}
```

Le mort avait trois dettes, à la suite dans le tableau : les cases 4, 5 et 6. `DebRemove` retire la case et décale les suivantes.

**Réussi si** tu trouves combien de dettes restent, puis dis comment corriger.

## 4. Un terme de plus dans la limite du vendeur

`MktSellerLimit` plie le prix selon l'opinion : −2 ‰ par point. Ajoute la faim : s'il lui reste moins de `HungryDays = 10` jours de vivres, il accepte `HungryCut = 100` ‰ de moins.

- mets les deux réglages dans `FMarketRules` ;
- écris une fonction pure `int32 SellerBend(const FMarketRules& Rules, int32 Opinion, int32 DaysLeft)`, et appelle-la dans `MktSellerLimit`. Les jours de vivres viennent de `CountHomeFood`.

**Réussi si** un test trouve 0 (opinion 0, 60 jours), −100 (opinion 50, 60 jours) et 0 (opinion −50, 3 jours).

## 5. Un test qui échoue, puis qui passe

Personne ne devrait garantir sa propre dette, ni celle qu'il a lui-même prêtée. Écris le test : une dette avec un vrai garant passe `ValidateDebts` ; avec le débiteur ou le prêteur comme garant, elle est refusée.
Il échoue. Corrige `ValidateDebts` (`Private/Sim/SimDebt.cpp`).

**Réussi si** le test échoue avant, passe après, et si `VoxelSim.Trade` passe toujours.

## 6. Un petit mécanisme complet : le prix de gros

Celui qui achète beaucoup paie un peu moins cher l'unité.

- dans `FMarketRules` : `BulkFrom = 20`, `BulkStep = 10`, `BulkCut = 10`, `BulkMax = 100` ;
- `int32 BulkCutPerMille(const FMarketRules& Rules, int32 Quantity)`, pure : 0 sous 20 unités, 10 ‰ à partir de 20, puis 10 ‰ de plus par tranche de 10, et jamais plus de 100 ‰ ;
- dans `MktDeal`, baisse la limite du vendeur `S`. Elle reste au moins à 1.

**Réussi si** un test trouve 0 pour 19, 10 pour 20, 30 pour 45 et 100 pour 5 000, et si `VoxelSim.Trade` passe toujours. Pourquoi baisser `S`, et pas le prix final ?
