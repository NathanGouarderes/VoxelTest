# Exercices — phase 9A : l'envie, les coups, le vol, le feu, le meurtre

Tous les chemins partent de `Source/VoxelAISimulationModule/`. Écris tes tests dans un fichier à toi, par exemple `Private/Test/MesExercices9ATest.cpp`, avec un nom qui
commence par `VoxelSim.Exo`. **Travaille sur une branche à part** : les exercices 4 à 6 modifient le jeu. Les solutions sont dans
`Docs/Solutions_PNJ_phase9A.md`.

## 1. Prédire (à la main)

`FightHitPerMille(Rules, Plaies, Avantage, Surprise)` et `FightGoOnPerMille(Rules, Courage, PlaiesReçues, PlaiesDonnées)` (`Private/Sim/SimFight.cpp`), avec les réglages de
départ de `FFightRules`. Résultats en pour mille.

- a) `FightHitPerMille(F, 1, 100, false)`
- b) `FightHitPerMille(F, 0, 400, true)` : attention aux deux limites.
- c) `FightGoOnPerMille(F, -50, 2, 0)`

**Réussi si** trois `TestEqual` confirment tes réponses.

## 2. Expliquer une ligne

Dans `WeighConflict` (`Private/Sim/SimConflict.cpp`) :

```cpp
if (Stage == 5 && G.Cause() == EGrievanceCause::Envy) { Stage = 4; }
```

**Réussi si** tu dis ce qu'un envieux ne peut jamais faire, et ce qu'il peut encore faire.

## 3. Trouver le bug

Extrait modifié de `FgtDraw` (`Private/Sim/SimFight.cpp`) :

```cpp
uint64 Key = SimSeed::Combine(SimSeed::Combine((uint64)ESeedDomain::Fight, F.Id), World.Now);
```

**Réussi si** tu dis quel essai échoue, et ce qu'un joueur changerait en s'approchant d'une bagarre.

## 4. Ajouter une ligne de données

Ajoute l'arme « hache » : 400 ‰ de plaies fortes, 80 ‰ de graves. Deux fichiers : `Public/Sim/SimFight.h` (la liste est sauvegardée : où ajouter ?) et `Private/Sim/SimFight.cpp`.

**Réussi si** `MeasureFights` sur 4000 bagarres donne `StrongWounded` plus haut qu'avec `Tool` et plus bas qu'avec `Blade`.

## 5. Un test qui échoue, puis qui passe

Personne ne devrait agresser un blessé cloué au lit. Écris d'abord le test : `AddInjury(World, B, EFightPart::Leg, EWoundSeverity::Grave, EFightWeapon::Tool)`, puis
`IsAllowedTarget(World, A, B, EViolenceKind::Assault)` doit être faux. Il échoue. Change **une** ligne pour le faire passer.

**Réussi si** le test échoue avant, passe après, et si `VoxelSim.Crime` passe toujours.

## 6. Un petit mécanisme complet : la prudence de l'âge

Un vieux réfléchit plus avant de frapper. Ajoute un frein à la note d'un acte :

- réglages dans `FConflictRules` : `OldFrom = 50`, `OldPerYear = 15`, `OldMax = 300` ;
- un champ `Prudence` dans `FSimConflictChoice` ;
- dans `WeighConflict`, pour les étapes 3 et plus : (âge − 50) × 15, entre 0 et 300, soustrait comme les autres freins.

**Réussi si** le même grief (terre, force 700, étape 3) donne `Prudence` 0 à trente ans et 150 à soixante ans.
