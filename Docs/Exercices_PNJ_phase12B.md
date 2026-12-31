# Exercices — phase 12B : l'effondrement

Les chemins partent de `Source/VoxelAISimulationModule/`, sauf indication contraire. Écris tes tests dans un fichier à toi, par exemple `Private/Test/MesExercices12BTest.cpp`, avec un nom qui commence par `VoxelSim.Exo`.
**Travaille sur une branche à part** : les exercices 4 à 6 modifient le jeu. Les solutions sont dans `Docs/Solutions_PNJ_phase12B.md`.

Pour cette partie, les chemins qui commencent par `VoxelModule/` partent de `Source/`. Tes tests vont dans `Source/VoxelAIModule/Private/Test/`, qui voit les voxels et le village.

## 1. Prédire (à la main)

Avec les réglages par défaut de `FCollapseRules` et de `FDisasterRules`. La formule est `appui × 100 ≥ cellules × côté en cm`, avec des cellules de 10 cm.

- a) Un bloc de pierre de 20 × 20 × 20 voxels repose sur un poteau de **bois** de 4 × 4 voxels, haut de 5. Tient-il ? Compte aussi le poteau.
- b) Et sur un poteau de bois de 5 × 5 ?
- c) Une maison a une marge de 1 499 pour mille et un toit entier. Dans quel état est-elle ? Et avec 150 pour mille du toit parti ?
- d) Un tas va de Z = 10 à Z = 33 compris. Quelqu'un a les pieds à Z = 30. Combien de voxels a-t-il au-dessus de lui ?

**Réussi si** quatre tests confirment tes réponses.

## 2. Expliquer une ligne

Dans `BuildSupport` (`VoxelModule/Private/Collapse/CollapseReference.cpp`) :

```cpp
if (State[Up] != 2) { Join(I, Up); }        // ce qui a deja cede ne pese plus
```

**Réussi si** tu dis ce qui arriverait à un mur épais et sain, sans ce contrôle, quand la tour qu'il porte cède plus haut. Dessine trois tranches.

## 3. Trouver le bug

Voici la première version de `BuriedDepth` :

```cpp
for (int32 i = Patch.First[C]; i < Patch.First[C + 1]; ++i)
{
	const FVoxelRun& R = Patch.Runs[i];
	if (R.Material != 0) { Depth += FMath::Max(0, R.Z + R.Count - FMath::Max(R.Z, Feet.Z)); }
}
```

Ses quatre premiers essais étaient verts. **Réussi si** tu décris une maison à deux étages où cette fonction ensevelit quelqu'un qui n'a pas un grain de poussière sur lui, et si tu écris l'essai qui le montre.

## 4. Ajouter une matière

Aujourd'hui, la tuile et la brique (numéro 5) portent autant que la pierre. Donne à la brique sa propre résistance : **45 m**.

1. Ajoute le réglage dans `FCollapseRules`, puis son cas dans `ResistanceM`.
2. Le résultat change : que dois-tu faire à `AlgorithmVersion`, et pourquoi ?

**Réussi si** un poteau de brique de 4 × 4 cède sous le bloc de l'exercice 1, alors qu'un poteau de pierre tient. Quel contrôle faut-il relancer **avant** de garder ce réglage ?

## 5. Un test qui échoue, puis qui passe

Un même bâtiment ne doit être traité qu'une fois par lot. Écris le test : dans deux mondes identiques, `ApplyCollapse` reçoit la même chute une fois dans l'un, deux fois dans l'autre. `World.DisasterStats.GotOut` doit être égal.
Il échoue. Corrige `ApplyCollapse` (`Private/Sim/SimDisaster.cpp`).

**Réussi si** le test échoue avant, passe après, et si `VoxelSim.Disaster.CollapseOrderFree` passe toujours.

## 6. Un petit mécanisme complet : sortir avec les petits

Pendant les craquements, un adulte éveillé qui atteint la porte emmène les enfants de moins de 8 ans qui sont avec lui.

- cherche d'abord si un adulte de la maison sort à temps ;
- si oui, les moins de 8 ans qui ne dorment pas sortent aussi, et comptent dans `GotOut`.

**Réussi si** des gens sortent, si le monde reste cohérent, et si `VoxelSim.Disaster.CollapseOrderFree` passe toujours. Pourquoi faut-il deux passages ?
