# Exercices — phase 10C : le seigneur, l'impôt, la disette, la monnaie, l'école

Tous les chemins partent de `Source/VoxelAISimulationModule/`. Écris tes tests dans un fichier à toi, par exemple `Private/Test/MesExercices10CTest.cpp`, avec un nom qui
commence par `VoxelSim.Exo`. **Travaille sur une branche à part** : les exercices 4 à 6 modifient le jeu. Les solutions sont dans
`Docs/Solutions_PNJ_phase10C.md`.

## 1. Prédire (à la main)

`RiotSize` (`Public/Sim/SimCrisis.h`) reçoit un seuil par personne : « je me lève si j'en vois déjà tant debout ». Combien se lèvent ?

- a) `{ 0, 1, 2, 5, 5 }`
- b) `{ 1, 1, 2, 3 }`
- c) `{ 3, 0, 2, 0 }`

**Réussi si** trois tests confirment tes réponses.

## 2. Expliquer une ligne

À la fin de `WorryFrom` (`Private/Sim/SimCrisis.cpp`) :

```cpp
return FMath::Clamp(Total, 0, Seen < 100 ? Rules.RumourCap : CriOne);
```

**Réussi si** tu dis ce que ferait, sans ce plafond, un foyer au coffre plein qui n'entend que des voisins paniqués. Aide : regarde `Heard`, puis `FastFrom`.

## 3. Trouver le bug

Version modifiée de `LordTax` (`Private/Sim/SimCrisis.cpp`), raccourcie :

```cpp
const int64 Due = Value * Rate / CriOne;
From.Money -= FMath::Min(Due, From.Money);
Hall->Money += Due;
return Due;
```

**Réussi si** tu trouves pour quel foyer c'est faux, ce que devient l'argent du village, et quel nombre le montrerait dès le premier mois.

## 4. Ajouter des lignes de données : un pays de marchands

Ajoute `Portclair` dans `Content/SimCatalog/Countries.json` : rien sur les maisons (`HomeTax` 0), 60 ‰ sur le marché, une guilde, un marché qui ne tombe pas le jour de repos.

**Réussi si** un test le retrouve dans `LoadDefaultCountries()`, et si `VoxelSim.Lord` passe toujours. Essaie ensuite `MarketDay` égal à `RestDay` : que se passe-t-il ?

## 5. Un test qui échoue, puis qui passe

Un trésor enterré peut avoir un confident (`FSimHoard::Told`). Personne ne se confie à lui-même : à sa mort, le secret serait perdu, alors que la fiche dit le contraire. Écris le test, vois-le échouer, puis corrige `ValidateCountry`
(`Private/Sim/SimCountry.cpp`).

**Réussi si** le test échoue avant, passe après, et si `VoxelSim.Lord` passe toujours.

## 6. Un petit mécanisme complet : l'émeute, puis l'oubli

Un seigneur qui vient de voir une émeute donne plus volontiers. Puis il oublie.

- dans `FLordRules` : `RiotGive = 200`, `RiotDays = 180` ;
- `int32 RiotFear(const FLordRules& Rules, int32 DaysSince)`, pure : 200 le jour même, puis de moins en moins, jusqu'à 0 au bout de 180 jours ;
- un champ de plus dans `FAlmsView`, ajouté à « donner » dans `ChooseAlms`, et rempli à la décision de la semaine avec `World.Crisis.LastRiotDay`.

**Réussi si** un test trouve 200, 150 à 45 jours, 0 à 180 jours et 0 quand il n'y a jamais eu d'émeute. Pourquoi ne faut-il rien sauvegarder de plus ?
