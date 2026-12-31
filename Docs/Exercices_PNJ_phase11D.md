# Exercices — phase 11D : les légendes et les fêtes

Les chemins partent de `Source/VoxelAISimulationModule/`, sauf ceux qui commencent par `Content/`. Écris tes tests dans un fichier à toi, par exemple `Private/Test/MesExercices11DTest.cpp`, avec un nom qui
commence par `VoxelSim.Exo`. **Travaille sur une branche à part** : les exercices 4 à 6 modifient le jeu. Les solutions sont dans
`Docs/Solutions_PNJ_phase11D.md`.

## 1. Prédire (à la main)

Avec les réglages par défaut (`Pull` 30, `Spread` 15, `DrainBack` 30). Les fonctions : `PrayerForce`, `BornPotential`, `LegendWorkPerMille`.

- a) La somme des prières vaut 8 000 000. Combien de force cela donne-t-il ?
- b) Elle vaut maintenant 1 000 000 000 000. Et là ?
- c) La mère a 70 d'énergie, le père 50. **Sans don**, entre quelles valeurs l'enfant peut-il naître ?
- d) Quelqu'un avait 60 d'énergie. Son « dieu » lui prend tout le jour 100. Combien en a-t-il le jour 110 ?

**Réussi si** un test confirme a, b et c. Pour d, montre la ligne de `LegRecover` qui le calcule.

## 2. Expliquer une ligne

Dans `LegendVillageDay` (`Private/Sim/SimLegend.cpp`), la chance qu'un « dieu » vide ses fidèles :

```cpp
LegDraw(World, 24, (uint64)k, (uint64)Date.Year, World.LegendRules.DrainOneIn - 1) != 0
```

**Réussi si** tu réponds à deux questions. Qu'apprendrait un joueur patient si un « dieu » fort avait plus de chances qu'un faible ? Et que se passerait-il si l'on retirait `Date.Year` ?

## 3. Trouver le bug

Une version plus courte de `DrainFaithful` :

```cpp
FSimDrained& Row = FindOrAddDrained(World, Id);
Row.Before = F.Potential;
Row.Day = Today;
F.Potential = 0;
```

Quelqu'un a 60 d'énergie. Il est vidé le jour 100, puis de nouveau le jour 110. **Réussi si** tu dis combien il aura le jour 200, combien il devrait avoir, et comment le vrai code l'évite.

## 4. Changer une règle : la courbe des fidèles

Monte le plafond des prières (`PrayerCap`) de 5 000 à 9 000, puis prouve que Julien reste au-dessus.

**Réussi si** `VoxelSim.Legend.MasterAboveGods` passe toujours. Un autre essai échoue : lequel, et a-t-il raison ? Jusqu'où pourrait-on monter ce plafond ?

## 5. Un test qui échoue, puis qui passe

Une branche ne peut pas naître demain. Écris le test : une branche dont `BornDay` est dans l'avenir doit faire échouer `ValidateLegends`. Il échoue. Corrige `ValidateLegends`.

**Réussi si** le test échoue avant et passe après, et si une branche née aujourd'hui est acceptée.

## 6. Un petit mécanisme complet : la plus longue foi

Quelle branche a duré le plus longtemps ?

- `int32 LongestBranchDays(TArrayView<const FSimBranch> Branches, int32 Today)`, pure : la plus longue vie, en jours. Une branche vivante (`EndDay` 0) compte jusqu'à aujourd'hui. 0 s'il n'y en a aucune ;
- `int32 LongestFaithDays(const FSimWorld& World)` : l'appelle avec les branches du monde.

**Réussi si** un test trouve 400 pour une branche morte (jours 100 à 500) et une vivante née le jour 700, un jour 1000 ; puis 900 le jour 1600. Pourquoi passer `Today` au lieu de le lire dans le monde ?
