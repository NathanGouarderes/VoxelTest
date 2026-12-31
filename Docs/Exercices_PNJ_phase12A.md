# Exercices — phase 12A : le danger

Les chemins partent de `Source/VoxelAISimulationModule/`, sauf indication contraire. Écris tes tests dans un fichier à toi, par exemple `Private/Test/MesExercices12ATest.cpp`, avec un nom qui commence par `VoxelSim.Exo`.
**Travaille sur une branche à part** : les exercices 4 à 6 modifient le jeu. Les solutions sont dans `Docs/Solutions_PNJ_phase12A.md`.

## 1. Prédire (à la main)

Avec les réglages par défaut de `FDisasterRules`. Les fonctions sont pures : `AttackRow`, `BuildStateOf`, `BuriedMinutes`.

- a) Un trou de 20 m de rayon. Quelqu'un est à 29 m du centre, sans abri. Quelle ligne du tableau ? (0 mort, 1 grave, 2 légère ou forte, 3 rien)
- b) Il manque 300 pour mille à une maison. Dans quel état est-elle ? Et à 299 ?
- c) Quelqu'un est sous les gravats, sans blessure grave. Son tirage vaut 4500. Combien d'heures peut-il tenir ?
- d) Le même tirage, avec une blessure grave ?

**Réussi si** quatre tests confirment tes réponses.

## 2. Expliquer une ligne

Dans `PumpReactions` (`Private/Sim/SimDisaster.cpp`), les voix calmes ne sont lues que si la première ligne de la file ne l'a pas encore été :

```cpp
if (World.PendingReactions[0].Voice > 0)
```

**Réussi si** tu dis ce qui changerait, sans cette ligne, entre un serveur qui fait choisir 400 personnes d'un coup et un autre qui les fait choisir par paquets de 40. Pense au maire : que fait-il après avoir choisi ?

## 3. Trouver le bug

Rester figé dure une minute, puis on choisit autre chose. Une ancienne version empêchait de rester figé deux fois ainsi :

```cpp
const bool bJustFroze = Before && Before->Choice == (uint8)EReaction::Freeze && Before->Minute >= Now - 5;
```

Et l'activité commençait ainsi :

```cpp
const int32 Minutes = FMath::Max(Choice.DurationMinutes, W.DailyLife.MinActivityMinutes);   // au moins 15
```

Dans quatre villages, on comptait 2407 stupeurs pour 3200 personnes, souvent plusieurs pour la même. **Réussi si** tu expliques comment ces deux lignes, justes chacune de leur côté, produisent une boucle, et si tu dis laquelle des deux il fallait changer.

## 4. Ajouter une huitième réaction

Ajoute `Warn` : donner l'alerte. Quelqu'un de 14 ans ou plus, dont la peur est sous 600, crie pendant deux minutes. À la fin, ceux qui sont à 40 m et qui n'ont encore rien fait choisissent à leur tour, avec une peur de 450.

1. Ajoute la valeur **à la fin** de l'énumération, avant `Count`. Compile : que te dit le compilateur ?
2. Donne-lui un nom, une note, une durée, et un effet dans `ReactionEnd`.

**Réussi si** des gens crient dans au moins un village sur trois, si personne ne crie sans fin, et si `VoxelSim.Disaster.OffIsPhase11` passe toujours. Que se passe-t-il si tu oublies de vérifier que l'autre n'a « encore rien fait » ? Et que devient une sauvegarde d'hier ? Regarde comment `Score` est écrit.

## 5. Un test qui échoue, puis qui passe

`World.Bodies` garde les corps que l'on voit pendant une journée. Un vivant ne doit jamais s'y trouver. Écris le test : dans un monde neuf, `ValidateDisasters` est vrai ; avec le corps de quelqu'un qui vit, il doit être faux.
Il échoue. Corrige `ValidateDisasters`.

**Réussi si** le test échoue avant, passe après, et si `VoxelSim.Disaster.NothingLost` passe toujours.

## 6. Un petit mécanisme complet : le trou le plus proche

- `int32 NearestCraterMeters(TConstArrayView<FSimCrater> Craters, FIntPoint At)`, pure : les mètres jusqu'au **bord** du trou le plus proche. 0 si l'on est dedans, −1 s'il n'y a aucun trou ;
- `int32 HomeToCrater(const FSimWorld& World, FNpcId Npc)` : trouve la maison de cette personne, puis appelle la première.

**Réussi si**, avec un trou de 10 m de rayon en (0, 0) et un trou de 30 m en (100, 0), un test trouve 20 pour le point (50, 0), 0 pour (3, 4), et −1 sans aucun trou. Pourquoi le trou le plus proche n'est-il pas celui dont le centre est le plus proche ?
