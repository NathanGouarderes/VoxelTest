# Exercices — phase 11B : le pays

Les chemins partent de `Source/VoxelAISimulationModule/`, sauf ceux qui commencent par `Content/`. Écris tes tests dans un fichier à toi, par exemple `Private/Test/MesExercices11BTest.cpp`, avec un nom qui
commence par `VoxelSim.Exo`. **Travaille sur une branche à part** : les exercices 4 à 6 modifient le jeu. Les solutions sont dans
`Docs/Solutions_PNJ_phase11B.md`.

## 1. Prédire (à la main)

- a) `WhoDecides(ERegime::Council, EMatter::HighJustice)` ?
- b) `WhoDecides(ERegime::Clans, EMatter::LocalLaw)` ?
- c) L'impôt d'un pays vaut 45. On appelle `DecideLaw(…, ELaw::Tax, 60, ELawReason::Command)`. Que vaut-il après ?
- d) Le péage d'un pays est de 40 pour mille. La relation avec lui est de −60. Que rend `TollInto` ? La formule est dans `Private/Sim/SimRealm.cpp`.

**Réussi si** quatre tests confirment tes réponses.

## 2. Expliquer une ligne

Au début de `SerializeRealmBlock` (`Private/Sim/SimRealm.cpp`) :

```cpp
WaitCourts(World);
```

**Réussi si** tu dis ce qui pourrait se trouver dans la sauvegarde sans cette ligne, et pourquoi le défaut n'apparaîtrait pas à chaque fois.

## 3. Trouver le bug

Dans `CreateCourt` (`Private/Sim/SimCourt.cpp`), la ville donne à la cour l'argent de ses habitants. Une ancienne version :

```cpp
const int64 Purse = MoneyWithoutMint(*Court->World);
Town->Money -= Purse;
```

`NothingLost` mesure la somme de tous les mondes : elle est juste. Pourtant `CheckSimInvariants` refuse le village : « Argent : total 772947443, attendu 775491443 ».

**Réussi si** tu trouves la ligne qui manque, et expliques pourquoi les deux contrôles ne disent pas la même chose.

## 4. Ajouter un pays, sans code

Dans `Content/SimCatalog/Countries.json`, ajoute `Sombreval` **à la fin** : un royaume barbare, savoir 25, tolérance 30, loi 30. Copie les autres nombres de Valbrune.

**Réussi si** un test lit le pays, son régime, et trouve `IsBarbarous` vrai. Pourquoi les villages d'essai changent-ils alors qu'aucun n'est en Sombreval ?

## 5. Un test qui échoue, puis qui passe

Une loi ne peut pas arriver au village avant d'avoir été décidée. Écris le test : une loi décidée le jour 100 et arrivée le jour 99 doit faire échouer `ValidateRealm`. Il échoue. Corrige `ValidateRealm`.

**Réussi si** le test échoue avant, passe après, et si `VoxelSim.Realm.LawTravels` passe toujours. Attention : `ArrivesDay` vaut 0 pour une loi d'un autre pays.

## 6. Un petit mécanisme complet : le plus long calme

Combien de temps un pays est-il resté sans loi nouvelle ?

- `int32 LongestCalm(TArrayView<const int32> Days)`, pure : le plus grand écart entre deux jours qui se suivent. 0 s'il y a moins de deux lois ;
- `int32 CountryCalm(const FSimWorld& World, int32 Country)` : prépare les jours des lois de ce pays, puis appelle la première.

**Réussi si** un test trouve 700 pour {100, 500, 1200, 1600}, et 0 pour {100}. Les lois sont-elles déjà triées par jour ? Trouve la ligne qui le garantit.
