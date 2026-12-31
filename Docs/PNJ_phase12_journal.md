# Phase 12 — journal

État : **faites : 12A, 12B ; à faire : 12C, 12D, 12E, 12F**.

## 12A : le danger

**Fait** : une seule porte pour détruire, `ApplyAttack` ; sept réactions notées et gardées ; la peur qui passe d'une personne à l'autre ; les ensevelis, que les habitants et le joueur peuvent dégager ; les blessés et la mort lente ; les bâtiments abîmés, dangereux, inhabitables ou détruits ; reconnaître l'auteur ou se tromper ; un refuge choisi à l'assemblée ; la fausse alerte ; la scène visible en jeu.
Sauvegarde version 27. Commandes `VoxelAI.Attack x y z|sol rayon énergie [auteur]`, `VoxelAI.Crater`, `VoxelAI.Buried`. Option du banc : `-nodisaster`.

**Vérifié** : suite complète (VoxelSim, VoxelAI, VoxelTownLife) : **280 réussites, 0 échec**, le 31/12 à 11 h 15.
- **coupée** : neuf villages de vingt ans identiques à la phase 11, 9 sur 9
- **temps de calcul** : 35,03 s coupée, 34,89 s allumée (trois paires de cinq ans et demi, médianes). Par temps calme, cette partie ne coûte rien de mesurable
- **en jeu** : un trou de 14 m au milieu d'un village de 758 habitants : 7 morts, 10 blessés, 20 ensevelis, 6 bâtiments touchés, 5 foyers sans toit. 1,04 ms pour l'attaque. L'affichage de la scène prend 0,20 ms en moyenne et 1,49 ms au pire. Les corps sont vus au fond du trou, chacun sous un drap blanc. `VoxelAI.Gather corps` y mène ;
- **au chargement** : les trous et les maisons abîmés d'une partie précédente sont reconnus, sans nouvelle victime.

**Écarts avec le document**
- la position de chaque habitant est calculée, sans grille de 32 m : une attaque de 100 m reste sous la limite de 5 ms ;
- les numéros proposés par le document étaient déjà pris : j'ai utilisé les suivants ;
- un joueur qui creuse à la main ne déclenche une attaque qu'à partir de 1,5 m de rayon. En dessous, c'est du terrassement ;
- la famine qui suit un village rasé n'est pas réglée ici : elle dépend du camp et de l'aide, en 12D.

**À déclarer.** Un enfant peut mourir dans une destruction, et son corps peut être montré, intact puis couvert. Beaucoup de boutiques et de pays sont sévères sur ce point. `bShowChildBodies` permet de ne pas le montrer.

## 12B : l'effondrement

**Fait** : après un trou, ce qu'il vient de détacher tombe ; ce qui n'est plus assez porté cède ; les gravats sont calculés d'avance, puis posés, voxel pour voxel ; un à huit gros blocs animés par bâtiment, 64 au plus ; craquements, ensevelis, bâtiments dangereux achevés par la pluie ; une seule ligne au journal, avec somme de contrôle ; les voxels gardés dans la sauvegarde ; interface `IVoxelCollapse` avec ma version et la tienne, vide.
Journal des trous version 3, les anciens mondes se relisent. Aucune nouvelle donnée dans la sauvegarde du village.
Commandes : `Voxel.Collapse.Impl 0|1`, `Voxel.Collapse.Check [monde [km]]`, `Voxel.Collapse.Look`, `VoxelAI.Bench.HundredBuildings`. Coupure : `FCollapseRules::bEnabled`.

**Vérifié** : la suite complète passe : 308 tests, 308 réussites, aucun échec (31 décembre, code de sortie 0).
- **monde d'origine** : 27 495 bâtiments de 39 sites et 100 km² de relief, rien ne tombe tout seul
- **cent maisons d'un coup** : deux villages, +2,40 et +3,98 ms par image en moyenne pour 4 permises ; 29 et 4 chutes ; écriture 1,58 ms au pire pour 2 permises ; aucun écart de somme. **La limite de 33 ms par image n'est pas tenue** : 57 et 61 ms au pire. Le dessin du monde prend déjà 28 à 31 ms par temps calme sur ce banc
- **grand trou dans un champ** : 200 m de rayon : +1,08 ms par image en moyenne, 38,5 ms au pire, six images au-delà de 33 ms
- **en jeu** : un trou de 5,5 m au pied d'une maison. 37 881 voxels tombés et posés, 0 sans place. Recherche de 308 ms hors du jeu.

**Points d'accroche dans le cœur voxel** (sept, leur diff est dans le cours)
1. `FChunkEditLayer.h` : un nouveau type de ligne, et son contenu ;
2. `AChunckManager::ApplyBrushOp` : écrire ce contenu dans un tronçon ;
3. `FVoxelColumnQuery.h` : le lire dans une colonne ;
4. `FClipmapChunkGen.cpp` : le lire au loin ;
5. `WorldJournalSave.cpp` : le sauver, version 3 ;
6. `ChunckManager.h` : les déclarations ;
7. `FlushReplicatedBrushOps` : attendre que le contenu soit calculé.

Tout le reste est dans de nouveaux fichiers, sous `Collapse/`.

**Deux défauts trouvés en route, corrigés**
- la première règle d'appui faisait tomber 1 074 maisons sur 3 600 sans raison ;
- des gravats posés sur un plancher intact ensevelissaient les gens du dessous.

**Écarts avec le document**
- **arbres** : le jeu n'en pose aucun aujourd'hui (`PopulateChunkTree` n'est appelée nulle part). Rien ne tombe donc ;
- **la file** suit l'ordre des numéros, et non « le plus proche du joueur d'abord ». Le résultat final est le même ; seul l'ordre à l'écran change ;
- **le vent** n'achève pas les maisons : la météo du village ne connaît que la pluie et les crues ;
- un trou de plusieurs centaines de mètres est étudié avec des cellules plus grosses que 2 m, pour rester sous quatre millions ;
- les bois cassés gardent la matière « bois », faute d'une texture de débris ;
- le chaume et le calcaire partagent un numéro de matière, donc la même résistance ;
- les champs couverts de gravats ne perdent pas leur récolte.

