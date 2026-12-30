# Exercices — phase 9D : l'intérieur des bâtiments

Tous les chemins partent de `Source/VoxelTownLifeModule/`. Écris tes tests dans un fichier à toi, par exemple `Private/Test/MesExercices9DTest.cpp`, avec un nom qui
commence par `TownLife.Exo`. **Travaille sur une branche à part** : les exercices 4 à 6 modifient le jeu. Les solutions sont dans
`Docs/Solutions_PNJ_phase9D.md`.

## 1. Prédire (à la main)

- a) `IsShown(EInsidePosture::Pillory, EHardScenes::Suggested)` ?
- b) `IsShown(EInsidePosture::Held, EHardScenes::Suggested)` ?
- c) Une pièce carrée de 1,20 m, murs de 10 cm compris, cases de 10 cm, sans plafond : combien de places donne `FindSpots` ? (`Private/TownLife/TownInterior.cpp`)

**Réussi si** trois tests confirment tes réponses.

## 2. Expliquer une ligne

Dans `UpdateInside` (`Private/TownLife/TownCrowdInside.cpp`) :

```cpp
Spot = P.Room->Spots[i];
```

Le serveur n'envoie aucune position. **Réussi si** tu dis les deux raisons pour lesquelles deux joueurs voient quand même la même personne au même endroit.

## 3. Trouver le bug

Dans le constructeur de `ANpcInsideActor` (`Source/VoxelAIModule/Private/NpcInside.cpp`), quelqu'un a effacé `bOnlyRelevantToOwner = true;` et la fonction `IsNetRelevantFor`. Rien ne change à l'écran.

**Réussi si** tu dis ce qu'un client reçoit en plus, et quelle protection reste.

## 4. Ajouter une ligne de données

Mets un seau dans chaque cellule : 26 × 26 × 30 cm, en bois (`Look` 0), centre à x = −440 + 180 × cellule, y = −425, z = 25. Une seule ligne dans `TownPrison::Pieces`.

**Réussi si** un test compte `NumCells` pièces de cette taille, et si `TownLife.Interior.HardScenes` passe toujours.

## 5. Un test qui échoue, puis qui passe

Le neuvième prisonnier est posé exactement sur le premier. Écris le test : les places `Anchor(EInsidePosture::Held, 0 à 11)` sont à 50 cm au moins l'une de l'autre. Il échoue. Corrige la formule.

**Réussi si** le test échoue avant, passe après, et si personne n'est dans un mur (`TownLife.Interior.HardScenes`).

## 6. Un petit mécanisme complet : la marmite

Pose une marmite dans chaque pièce habitée, à la première place libre :

- `bool TownInterior::PotSpot(const FTownRoom& Room, int32 People, FVector& Out)`, pure : la place numéro `People`. Faux s'il n'y a personne, ou s'il ne reste que les deux dernières
  places, qui servent au tonneau et au coffre ;
- dans `UpdateInside`, un cylindre en bois de 48 × 48 × 44 cm posé là.

**Réussi si**, avec six places, trois personnes donnent la quatrième place, et quatre personnes ne donnent rien.
