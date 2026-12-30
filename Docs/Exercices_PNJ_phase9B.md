# Exercices — phase 9B : voir, enquêter, prouver, juger

Tous les chemins partent de `Source/VoxelAISimulationModule/`. Écris tes tests dans un fichier à toi, par exemple `Private/Test/MesExercices9BTest.cpp`, avec un nom qui
commence par `VoxelSim.Exo`. **Travaille sur une branche à part** : les exercices 4 à 6 modifient le jeu. Les solutions sont dans
`Docs/Solutions_PNJ_phase9B.md`.

## 1. Prédire (à la main)

`RecognisePerMille(Rules, Distance, Lumière, Habitude, Caché, Cicatrice)` (`Private/Sim/SimSight.cpp`), avec les réglages de départ. La portée vaut 20 + 130 × lumière / 1000.

- a) `(R, 30, 1000, 800, false, false)` : à 30 m, en plein jour, un visage bien connu.
- b) `(R, 30, 50, 800, false, false)` : la même chose par nuit noire.
- c) `(R, 30, 1000, 800, true, false)` : en plein jour, le visage couvert.

**Réussi si** trois `TestEqual` confirment tes réponses, et si tu dis pour chacun : sûr, il croit, ou une silhouette ?

## 2. Expliquer une ligne

Dans `SightAct` :

```cpp
WitnessFact(World, W.Id, Act.Fact, Named, Act.Victim.Value, FMath::Max(Rec, 400));
```

`Named` peut être un voisin innocent. **Réussi si** tu dis pourquoi la certitude ne baisse pas quand le témoin se trompe.

## 3. Trouver le bug

Extrait modifié de `Private/Sim/SimJustice.cpp` :

```cpp
if (IsHalfProof(Best->Direct, Best->Clues)) { ++S.ByWitness; JstSentence(World, CaseId); }
```

**Réussi si** tu dis qui serait condamné à tort, et quel essai le dirait.

## 4. Régler une donnée

Un masque ne cache pas assez : à 10 m en plein jour, un ami te reconnaît à 280 ‰. Trouve le réglage de `FSightRules` à changer, et une valeur qui le rend inconnu.

**Réussi si** `RecognisePerMille(R, 10, 1000, 1000, true, false)` passe sous `R.Believes`, sans changer un visage découvert.

## 5. Un test qui échoue, puis qui passe

Une distance négative ne devrait pas exister, mais une erreur ailleurs pourrait en donner une. Écris le test : à −20 m, on ne reconnaît pas mieux qu'à 0 m (habitude 500). Il échoue.
Corrige `RecognisePerMille`.

**Réussi si** le test échoue avant, passe après, et si `VoxelSim.Justice` passe toujours.

## 6. Un petit mécanisme complet : le cheveu

Un nouvel indice, retrouvé sur place :

- `EClueKind::Hair`, à la bonne place dans la liste ;
- `int32 HairColour(World, Npc)` : cinq couleurs, tirées de `AppearanceSeed`, **sans rapport** avec la teinture de `ClothColour` ;
- dans `SightAct`, laissé avec `HairPerMille = 80`, force 40 (tirage numéro 8) ;
- dans `JstCompareClues`, +100 si la couleur est la même, −50 sinon.

**Réussi si**, avec `HairPerMille = 1000`, un acte laisse un indice dont `Value` est la couleur de son auteur.
