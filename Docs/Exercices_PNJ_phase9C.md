# Exercices — phase 9C : hors du village, et les joueurs

Tous les chemins partent de `Source/VoxelAISimulationModule/`. Écris tes tests dans un fichier à toi, par exemple `Private/Test/MesExercices9CTest.cpp`, avec un nom qui
commence par `VoxelSim.Exo`. **Travaille sur une branche à part** : les exercices 4 à 6 modifient le jeu. Les solutions sont dans
`Docs/Solutions_PNJ_phase9C.md`.

## 1. Prédire (à la main)

`StrikeSeverity(Rules, Énergie)` (`Private/Sim/SimPlayerCrime.cpp`), avec les réglages de départ.

- a) 59 999 ? b) 60 000 ? c) 0 ?

**Réussi si** trois tests confirment tes réponses.

## 2. Expliquer une ligne

Dans `PlayerTestifies` :

```cpp
if (!bOther && Trust >= 400) { C->Suspects[At].Direct = (uint8)FMath::Min(250, C->Suspects[At].Direct + 1); }
```

`bOther` : un autre joueur a déjà parlé. **Réussi si** tu dis ce que cinq amis en ligne pourraient faire sans `!bOther`.

## 3. Trouver le bug

Extrait modifié de `OutDepart` (`Private/Sim/SimOutlaw.cpp`) :

```cpp
const int64 Share = Purse->Money / FMath::Max<int64>(1, Purse->Mouths);
Purse->Money -= Share;
```

**Réussi si** tu dis quelle ligne manque et quel nombre baisserait.

## 4. Régler une donnée

Fais des bandes de trois personnes au plus, sans écrire de code dans la simulation : le réglage est dans `FOutlawRules`.

**Réussi si**, après dix bannissements avec `StayBase = 5000`, aucun camp n'a plus de trois personnes.

## 5. Un test qui échoue, puis qui passe

Un joueur qui a refusé la justice est hors-la-loi, mais le prévôt écoute encore son témoignage. Écris le test : `SummonPlayer`, puis `PlayerAnswers(…, EPlayerAnswer::Refuse)`, puis
`PlayerTestifies` doit rendre faux. Il échoue. Corrige.

**Réussi si** le test échoue avant, passe après, et si `VoxelSim.Outlaw` passe toujours.

## 6. Un petit mécanisme complet : le chef de bande

Aujourd'hui, un seul membre qui déteste l'arrivant suffit pour le refuser. Donne un chef à la bande :

- `FNpcId BandLeader(World, Camp)` : le plus ancien du camp (`SinceDay`), et à égalité le plus petit numéro ; invalide si le camp est vide ;
- dans `OutCamp`, seule l'opinion entre le chef et l'arrivant compte.

**Réussi si** vieillir un membre de dix jours en fait le chef, et si `VoxelSim.Outlaw.StayOrLeave` passe toujours.
