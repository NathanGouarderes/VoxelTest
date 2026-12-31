# Exercices — phase 11C : la société

Les chemins partent de `Source/VoxelAISimulationModule/`, sauf ceux qui commencent par `Content/`. Écris tes tests dans un fichier à toi, par exemple `Private/Test/MesExercices11CTest.cpp`, avec un nom qui
commence par `VoxelSim.Exo`. **Travaille sur une branche à part** : les exercices 4 à 6 modifient le jeu. Les solutions sont dans
`Docs/Solutions_PNJ_phase11C.md`.

## 1. Prédire (à la main)

Avec les réglages par défaut (`InterestWeight` 5, `FearOfLord` 120, `RiseYears` 3, `FleeFrom` 560). Les fonctions : `VoterStance`, `HoldVote`, `NextRank`, `FleeNote`, `MayBind`.

- a) Un foyer : intérêt 20, foi 10, courage −100. Voter oui déplaît au seigneur. Quel est son avis avant tout discours ? Lève-t-il la main ?
- b) Un orateur parle pour. Il a 60 de talent, le foyer l'estime à 50. Et maintenant ?
- c) Quelqu'un du commun a ses moyens depuis trois ans. Une place est libre, mais il n'a pas l'accord. Sa place l'an prochain ?
- d) Courage 40, dureté 50, espoir 30, deux proches à emmener, quatre ans de servitude. Fuit-il seul ? Et avec de l'aide ?

**Réussi si** un test confirme tes quatre réponses.

## 2. Expliquer une ligne

Dans `LeaveGroup` (`Private/Sim/SimGroup.cpp`) :

```cpp
if (G->Members == 0) { GrpClose(World, Group, Npc); return; }
```

**Réussi si** tu dis où part la caisse du groupe, et quel contrôle du jeu échouerait si l'on effaçait simplement le groupe.

## 3. Trouver le bug

Quelqu'un quitte tous ses groupes :

```cpp
void LeaveAllGroups(FSimWorld& World, FNpcId Npc)
{
	for (const FSimMember& M : MembershipsOf(World, Npc)) { LeaveGroup(World, Npc, M.Group); }
}
```

Il est dans les groupes 4, 7 et 9. Après l'appel, il est encore dans l'un d'eux. **Réussi si** tu dis lequel et pourquoi, et si ta version corrigée passe un test avec trois groupes.

## 4. Changer une règle : le bulletin secret

Ajoute `bool bSecretBallot = false;` à `FAssemblyRules`. Quand il est vrai, personne ne voit la main de personne : la peur du seigneur ne compte plus.

**Réussi si** le foyer de la question 1a vote oui avec un bulletin secret et non sans, et si `VoxelSim.Society.VoteIsVisibleVote` passe toujours. Combien de lignes as-tu changées, et pourquoi si peu ?

## 5. Un test qui échoue, puis qui passe

Personne ne peut se tenir soi-même. Écris le test : dans un pays barbare, un lien dont `Person` et `Holder` sont la même personne doit faire échouer `ValidateBonds`. Il échoue. Corrige `ValidateBonds`.

**Réussi si** le test échoue avant et passe après. `MayBind` refuse déjà ce cas : à quoi sert ce second contrôle ?

## 6. Un petit mécanisme complet : le cœur d'un groupe

Un groupe tient-il par quelques fidèles, ou par tout le monde ?

- `int32 MedianLoyalty(TArrayView<const uint8> Loyalties)`, pure : la valeur du milieu, une fois triées. S'il y en a un nombre pair, la plus basse des deux du milieu. 0 s'il n'y a personne. Le tableau reçu ne doit pas changer ;
- `int32 GroupHeart(const FSimWorld& World, uint32 Group)` : rassemble les loyautés des membres, puis appelle la première.

**Réussi si** un test trouve 40 pour {90, 10, 40}, 30 pour {90, 30, 40, 10} et 0 pour un groupe vide. Pourquoi la médiane plutôt que la moyenne ?
