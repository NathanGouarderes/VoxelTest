# Montrer un incendie : ce que le cœur voxel devrait faire

**Aucun voxel ne change aujourd'hui.** La simulation sait qu'une maison a brûlé, combien de temps, et ce qui est perdu. À l'écran, la maison reste intacte. Cette page décrit ce que tu
peux écrire : je ne touche pas à `VoxelModule`.

## Ce que la simulation donne

`FSimWorld::BurntHouses`, trié par maison. Un `FSimBurntHouse` contient :

| Champ | Sens |
|---|---|
| `Home` | le lieu simulé ; `UNpcInsideSubsystem::BuildingOf(Home)` donne l'identifiant du bâtiment dans le plan |
| `StartMinute` | la minute de jeu du départ du feu |
| `UntilDay` | le jour où la famille revient : 30 à 120 jours plus tard |
| `LossPerMille` | ce que le feu a pris, seaux compris : 0 à 800 |

Le serveur seul a `FSimWorld`. Un client doit recevoir la liste par un acteur répliqué, comme `ANpcFieldViewActor` pour les champs.

## Trois solutions, de la moins chère à la plus chère

1. **Une teinte.** Le mesh du bâtiment lit une liste courte (identifiant, usure) et assombrit la paille et le bois. Aucun voxel, aucune sauvegarde. *C'est ma recommandation pour commencer.*
2. **Un état du plan.** `FBuildingDesc::BuildStage` existe déjà pour les chantiers. Un état « brûlé » enlèverait le toit dans `MaterialAt`. Il faut régénérer les chunks touchés, deux fois :
   au feu et à la réparation.
3. **De vrais trous**, avec `FVoxelBrushOp`. Ils entrent dans la sauvegarde des joueurs, et il faut les reboucher ensuite. À éviter : un trou creusé par un joueur dans la même maison
   serait rebouché aussi.

## Pièges

- Les voisins éteignent parfois tout : `LossPerMille` peut être très bas. Ne montre rien sous 200.
- La maison est **vide** pendant ce temps : la famille dort chez `Host`. Les pièces (9D) sont donc vides aussi, sans rien faire.
- Un départ de feu entre deux images de simulation peut être vieux de plusieurs heures quand le joueur arrive. Ne joue pas l'explosion : montre l'état.
