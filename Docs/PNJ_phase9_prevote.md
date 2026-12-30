# Le bâtiment du prévôt : du décor provisoire aux vrais voxels

## Aujourd'hui

`TownPrison` (`Source/VoxelTownLifeModule/Private/TownLife/TownInterior.cpp`) pose un décor de 12 × 9 m sur un emplacement libre près du centre du village : quatre cellules, une salle avec une table,
et dehors une estrade avec deux piloris. Ce sont des cubes instanciés, **sans collision** : on passe au travers. Il n'y a ni toit, ni voxel, ni sauvegarde.

L'emplacement est trouvé dans le plan, sans hasard : le même sur chaque machine. Il évite les bâtiments et les rues.

## Ce que tu peux écrire

1. **Un type de bâtiment.** `EBuildingType::Provost`, à la fin de la liste, avec une empreinte de 12 × 9 m.
2. **Le placer** dans le générateur du village, un seul par village, près de la halle.
3. **Ses murs** dans `MaterialAt` : quatre cellules de 1,80 × 2,20 m, une salle, une porte.
4. Me dire où sont les points. `TownPrison::Anchor` les donne en centimètres dans le repère du décor ; il suffit de lire les mêmes dans le repère du bâtiment, avec
   `BuildingFrame(B).PlanToWorld`.

Après cela, `FindSite` cherchera ce type au lieu d'un terrain libre, et `Pieces` ne gardera que la paille, la table et les barreaux.

**À noter :** ajouter un type de bâtiment peut déplacer les autres dans les villages déjà générés. Fais-le avant de garder des parties longues.

## Ce qu'il faut garder

- L'estrade est dehors : le pilori et l'exécution sont publics.
- La salle d'interrogatoire a une porte pleine : c'est elle qui se ferme au niveau « suggéré ».
- Des adultes seulement, dans la scène comme parmi les spectateurs : c'est `InteriorView::CollectPrison` qui le garantit, pas le décor.
