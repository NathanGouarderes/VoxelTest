# Phase 12 — journal

État : **faites : 12A ; à faire : 12B, 12C, 12D, 12E, 12F**.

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

