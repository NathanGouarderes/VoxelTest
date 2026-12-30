# Exercices — phase 10D : les villes voisines, les voyages, les aventuriers

Tous les chemins partent de `Source/VoxelAISimulationModule/`. Écris tes tests dans un fichier à toi, par exemple `Private/Test/MesExercices10DTest.cpp`, avec un nom qui
commence par `VoxelSim.Exo`. **Travaille sur une branche à part** : les exercices 4 à 6 modifient le jeu. Les solutions sont dans
`Docs/Solutions_PNJ_phase10D.md`.

## 1. Prédire (à la main)

Une route de 56 000 m. Départ le jour 0 à 6 h, arrivée le jour 1 à 18 h. On ne roule que de 6 h à 18 h. Que rend `JourneyMeters` (`Public/Sim/SimJourney.h`) :

- a) le jour 0 à midi ?
- b) le jour 0 à minuit moins une ?
- c) le jour 1 à 9 h ?

**Réussi si** trois tests confirment tes réponses.

## 2. Expliquer une ligne

Dans `JnyBelieve` (`Private/Sim/SimJourney.cpp`), quand le marchand a déjà une idée de ce prix :

```cpp
if (JnySure(World, World.PriceBeliefs[At]) <= Sure) { World.PriceBeliefs[At] = New; }
```

**Réussi si** tu dis ce qui arriverait sans ce `if` à un marchand revenu hier de la ville, qui passe ce soir à l'auberge. Et pourquoi, un mois et demi plus tard, l'auberge finit quand même par gagner.

## 3. Trouver le bug

Version modifiée du début de `StartJourney` (`Private/Sim/SimJourney.cpp`), raccourcie :

```cpp
FSimLocation* Home = SimStock::Find(World, R->State.Home);
const FLocationId CartId = JnyFreeCart(World, Home->PositionMeters);
FSimLocation* Cart = SimStock::Find(World, CartId);
PayMoney(*Home, *Cart, Stake);
```

**Réussi si** tu dis quand c'est faux, pourquoi les essais peuvent passer cent fois de suite, et ce qu'il faut changer. Aide : que fait `JnyFreeCart` quand aucune charrette n'est libre ?

## 4. Ajouter une ligne de données : des planches qui voyagent

Les villes n'achètent pas de `Planche`. Ajoute-la à la liste de `TownNeedPerThousand` (`Private/Sim/SimTown.cpp`) : 2000 par an pour mille habitants.

**Réussi si** un test trouve 2000 pour `Planche` et 0 pour `Foin`, et si `VoxelSim.Trips` passe toujours. Pourquoi laisser le foin à 0 ?

## 5. Un test qui échoue, puis qui passe

Un marchand peut avoir deux gardes. Le même homme ne peut pas être payé deux fois pour le même voyage. Écris le test, vois-le échouer, puis corrige `ValidateJourneys` (`Private/Sim/SimJourney.cpp`).

**Réussi si** le test échoue avant, passe après, et accepte toujours un voyage sans aucun garde.

## 6. Un petit mécanisme complet : la roue cassée

Une charrette trop lourde casse parfois une roue. Le voyage dure plus longtemps.

- dans `FJourneyRules` : `WheelPerMille = 20` (la chance par tranche de 10 km, à pleine charge) et `WheelHours = 5` ;
- `int32 WheelRisk(const FJourneyRules& Rules, int32 RoadM, int32 Kg)`, pure : la chance pour mille sur toute la route, proportionnelle à la charge, 500 au plus ;
- dans `StartJourney`, avant d'inscrire le voyage : un tirage. S'il casse, il part `WheelHours` plus tard. Il arrive donc plus tard aussi.

**Réussi si** un test trouve 0 à vide, 20 pour 10 km à pleine charge, 100 pour 50 km, 500 pour 1000 km. Et si `VoxelSim.Trips` passe toujours. Pourquoi retarder le départ, plutôt que d'ajouter cinq heures à l'arrivée ?
