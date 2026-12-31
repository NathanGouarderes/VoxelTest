# Réécrire l'effondrement toi-même

Tu vas remplacer, une par une, les cinq fonctions de `FCollapseMine`. Aujourd'hui chacune renvoie à ma version. Le jeu marche donc à chaque étape, même si tu t'arrêtes au milieu.

| Quoi | Où |
|---|---|
| Ton fichier | `Source/VoxelModule/Private/Collapse/CollapseMine.cpp` |
| Ton en-tête | `Source/VoxelModule/Public/Collapse/CollapseMine.h` |
| Les types | `Source/VoxelModule/Public/Collapse/VoxelCollapse.h` |
| Ma version, à lire **après** avoir essayé | `Source/VoxelModule/Private/Collapse/CollapseReference.cpp` |
| Les essais | `VoxelSim.Collapse.Mine.*` |
| L'essayer en jeu | `Voxel.Collapse.Impl 1` (0 = ma version) |

**Les essais sont déjà verts**, puisque tu renvoies à la référence. Ils deviennent utiles dès ta première ligne : une étape est finie quand le sien est **redevenu** vert, sans l'appel à `Reference()`.

## Les règles du jeu

- **Entiers seulement.** Pas de `float`, pas de `FMath::Rand`, pas d'horloge. Deux ordinateurs doivent trouver le même résultat au voxel près.
- **Un ordre fixe.** Parcours toujours Z, puis Y, puis X. Ne parcours jamais une `TMap` pour décider : son ordre n'est pas garanti. Chercher dedans est permis.
- **Pas d'allocation par voxel.** Réserve tes tableaux une fois au début.
- Monte `VoxelCollapse::AlgorithmVersion` quand ton résultat diffère du mien. Les anciens mondes gardent leurs voxels sauvés : ils ne changeront pas.

## Les données

`FCollapseGrid` est une boîte de cellules. `Mat[At(X, Y, Z)]` vaut 0 pour le vide, sinon le matériau. `CellVox` est le côté d'une cellule en voxels : 1 pour une maison, plus pour un grand trou. `Closed`, s'il n'est pas vide, a une case par colonne : 1 = colonne hors de l'étude, donc tenue.

`FVoxelPatch` range des **suites verticales** : « à partir de Z, `Count` voxels de `Material` ». `First[c]` et `First[c + 1]` bornent les suites de la colonne `c`.

---

## Étape 1 — `BuriedDepth`, pour s'échauffer

`virtual int32 BuriedDepth(const FVoxelPatch& Patch, const FIntVector& Feet) const override;`

- **Rôle :** combien de voxels de gravats au-dessus des pieds de quelqu'un.
- **Ordre :** vérifie que la colonne est dans la boîte. Trouve son numéro. Additionne, pour chaque suite pleine, la part située à `Feet.Z` ou plus haut.
- **Cas limites :** `First` vide ; une suite d'air (`Material == 0`) ne compte pas ; une suite coupée par les pieds ne compte qu'en partie.
- **Le cas que l'on oublie :** un tas qui commence plus haut que la tête (`VoxelCollapse::PersonVox` = 17 voxels) est posé sur un plancher qui a tenu. Il ne compte pas. Mais une deuxième matière posée juste sur la première compte : retiens jusqu'où le tas monte.
- **Piège :** `Max` est **inclus**. La largeur est `Max.X - Min.X + 1` ; `Width()` te la donne.
- **Essai :** `HowDeep`.

## Étape 2 — relier les cellules

Écris une petite fonction dans l'espace anonyme : `int32 MineRoot(TArray<int32>& Parent, int32 I)`.

- **Rôle :** retrouver le représentant d'un groupe. Au départ chaque cellule est son propre parent.
- **Ordre :** monte de parent en parent. En passant, raccourcis le chemin (`Parent[I] = Parent[Parent[I]]`).
- **Piège :** une version récursive fait déborder la pile sur une falaise. Fais une boucle.
- **Piège :** donne un nom unique. Unreal compile plusieurs fichiers ensemble, et deux fonctions `Root` se gênent.
- **Essai :** aucun encore ; l'étape 3 s'en sert.

## Étape 3 — `BuildSupport`, première règle

`virtual void BuildSupport(const FCollapseGrid& Grid, const FCollapseRules& Rules, FCollapseSupport& Out) const override;`

- **Rôle :** `Out.Falls[i] = 1` pour chaque cellule qui n'est reliée à rien de tenu.
- **Types :** `TArray<int32> Parent, Count;` et `TArray<uint8> State;`, une case par cellule. `Count` et `State` ne valent qu'au représentant.
- **Ordre :** descends de la tranche la plus haute à la plus basse. Pour chaque cellule pleine, crée-la, puis relie-la à gauche, derrière et **au-dessus**. Relier = le plus grand groupe garde son représentant ; les comptes s'ajoutent ; les états aussi.
- **Bornes :** `Z` de `Size.Z - 1` à 0 compris. Voisin de gauche seulement si `X > 0`.
- **Cas limite :** une cellule au bord de la boîte est **tenue**, comme celle d'une colonne `Closed`. On préfère oublier une chute à geler le jeu.
- **Piège :** à cette étape, un groupe sans appui ne cède pas au bon moment si tu attends la fin. Marque-le dès la tranche où rien ne le porte.
- **Essai :** `WhatStands`.

## Étape 4 — `BuildSupport`, seconde règle

- **Rôle :** un pic coupé qui tient par un seul voxel doit tomber.
- **Ordre :** à la fin de chaque tranche, pour chaque groupe non tenu, additionne la résistance de ses cellules **qui ont du plein dessous**. Compare avec `Count`, le volume du groupe.
- **La formule sans virgule :** `appui × 100 ≥ cellules × côté d'une cellule en cm`. L'appui est une somme de résistances en mètres.
- **Types :** `int64` pour les deux produits. Une falaise dépasse vite deux milliards.
- **Piège, le plus important de tout le guide :** prends la résistance de la **matière de la tranche**, pas celle du dessous. Une maison de pierre posée sur de la terre se jugerait avec 12 au lieu de 60. J'ai fait cette erreur : 1 074 maisons sur 3 600 tombaient toutes seules. La terre sera jugée à sa propre tranche.
- **Piège :** ce qui a déjà cédé ne pèse plus. Ne le relie pas à la tranche suivante.
- **À remplir :** `Fallen`, et `MarginPerMille` = le plus petit `appui × 1000 / besoin` parmi ce qui tient. C'est lui qui dit « dangereux ».
- **Essais :** `TooLittleSupport`, puis `Speed`. Pour la vitesse, garde le dernier représentant trouvé : deux voisines ont presque toujours le même.

## Étape 5 — `FindFalling`

`virtual int32 FindFalling(const FCollapseGrid& Before, const FCollapseGrid& After, const FCollapseRules& Rules, TArray<uint8>& OutFalls) const override;`

- **Rôle :** seulement ce que ce trou vient de détacher. Rend le nombre de cellules.
- **Ordre :** calcule d'abord `After`. Si rien ne cède, sors : c'est le cas courant, et tu économises la moitié du temps. Sinon calcule `Before`, et retire ce qui cédait déjà.
- **Piège :** compare cellule par cellule, pas groupe par groupe. Les groupes n'ont pas les mêmes numéros avant et après.
- **Essai :** `OnlyNewlyDetachedFalls`.

## Étape 6 — `SplitPieces`

`virtual void SplitPieces(const FCollapseGrid& Grid, const TArray<uint8>& Falls, const TArray<int32>& CutsZ, const FCollapseRules& Rules, TArray<FCollapsePiece>& Out) const override;`

- **Rôle :** un à huit gros blocs, pour l'image seulement. Une erreur ici se voit, mais ne change ni le monde ni les morts.
- **Ordre :** 1. groupes reliés, sans franchir un étage de `CutsZ` ; 2. un bloc de plus de `SplitPieceVox` voxels est coupé en deux sur son grand axe, là où la tranche a le moins de matière ; 3. les miettes rejoignent le gros bloc le plus proche.
- **Bornes :** `MaxPiecesPerPart` blocs au plus. `CutsZ` est en voxels du monde, pas en cellules.
- **À remplir :** `Min`, `Max` (inclus), `Voxels`, `Material` (le plus fréquent), `Cells`. Laisse `DropVox` et `Shape` : l'appelant s'en charge.
- **Cas limites :** un bloc d'une seule tranche ne se coupe pas. Une moitié vide n'est pas un bloc.
- **Piège :** trie les blocs avec une règle sans égalité : taille, puis premier numéro de cellule.
- **Essai :** `AFewBigPieces`.

## Étape 7 — `PlaceRubble`, la chute droite

`virtual int32 PlaceRubble(const FVoxelPatch& Falling, const FCollapseRules& Rules, FCollapseFloor& Floor, FVoxelPatch& Out) const override;`

- **Rôle :** écrire l'air laissé et les gravats posés. Rend le nombre de voxels sans place : 0 attendu.
- **Données :** `Floor.Top` = premier vide de la colonne, `MIN_int32` si elle est interdite. `Floor.Ceil` = premier plein resté debout au-dessus.
- **Ordre :** pour chaque colonne, compte ce qui tombe, par matière (`FCollapseRules::RubbleOf`). Pose-le à partir de `Top`. Écris ensuite l'air là où étaient les morceaux, **sauf** où des gravats se sont posés.
- **Avant de sortir :** monte `Floor.Top`. Le bâtiment suivant se posera dessus.
- **Piège :** l'air et les gravats d'une même colonne se croisent souvent. Rogne la suite d'air ; n'écris jamais deux fois un voxel.
- **Essai :** la première moitié de `NothingLost` (« autant de gravats que de chute »).

## Étape 8 — `PlaceRubble`, l'étalement

- **Rôle :** une pente de plus de 35° glisse.
- **Ordre :** regroupe les colonnes par cases de 5 × 5. Calcule la hauteur moyenne de chaque case en **millièmes** de voxel. Tant qu'une case dépasse sa voisine la plus basse de plus de la pente permise, elle lui donne la moitié de l'excès. Refais des passes jusqu'à ce que rien ne bouge.
- **La pente en entiers :** `SlopeNum / SlopeDen` = 7 de haut pour 10 de large.
- **Bornes :** limite le nombre de passes, 4 096 par exemple.
- **Cas limites :** une case sans colonne ouverte rend **tout** ce qu'elle a reçu. Une case sous un plafond ne dépasse pas sa place libre.
- **Piège :** donner tout l'excès au lieu de la moitié fait osciller deux cases sans fin.
- **Essais :** `RubbleSpreads`, puis tout `NothingLost`.

## Étape 9 — le même résultat partout

- Relance `CollapseSameOnClients`. S'il échoue, cherche dans cet ordre : une `TMap` parcourue, un tri avec des égalités, un `float`.
- `FVoxelPatch::Checksum()` compare deux résultats en un nombre.

## Étape 10 — en jeu

1. `Voxel.Collapse.Impl 1`
2. `Voxel.Collapse.Check` : juge tous les bâtiments proches sans rien toucher. Attendu : **0** cède.
3. `Voxel.Collapse.Check monde` : tout le monde. Compte environ un quart d'heure.
4. Creuse un trou au pied d'une maison, dans un monde d'essai.
5. À plusieurs : chaque client garde son propre réglage. S'il calcule autre chose que le serveur, la somme diffère, et le serveur lui envoie ses voxels. Le jeu reste juste, mais tu verras le nombre d'« écarts » monter dans `Voxel.Collapse.Check`.

## Pour aller plus loin

La règle ignore les **bras de levier** : un long balcon tenu d'un seul côté pèse autant qu'une tour de même volume. Une vraie poutre casserait. Pour l'ajouter, il faudrait suivre aussi le centre de chaque groupe et le comparer au centre de son appui. Fais-le seulement quand les neuf essais sont verts, et vérifie de nouveau la ville entière.
