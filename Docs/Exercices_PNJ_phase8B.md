# Exercices — phase 8B

Tous les chemins partent de `Source/VoxelAISimulationModule/`. Écris tes tests dans un fichier à toi, par exemple
`Private/Test/MesExercicesTest.cpp`, avec un nom qui commence par `VoxelSim.Exo`. **Travaille sur une branche à part** : les
exercices 4 à 6 modifient la simulation. Les solutions sont dans `Docs/Solutions_PNJ_phase8B.md`.

## 1. Prédire (à la main)

Fonction : `void ShareOut(int64 Pool, const TArray<int32>& Weights, const TArray<int64>& Advances, TArray<int64>& Out)`
(`Private/Sim/SimFamily.cpp`). Unité : le denier.

Un père laisse 1000 deniers. L'aînée a un poids de 2 et a déjà reçu 300 de dot. Le cadet a un poids de 1, sans dot.
Combien reçoit chacun ? Attention à l'arrondi.

**Réussi si** un test sur `ShareOut(1000, { 2, 1 }, { 300, 0 }, Out)` donne tes deux nombres.

## 2. Expliquer une ligne

`CatchDisease` écrit `I.EndMinute` **et** programme un évènement à la même minute. Quand l'évènement arrive, `ExecuteIllnessEnd`
compare les deux et ne fait rien s'ils diffèrent.

**Réussi si** tu décris une suite d'évènements où, sans cette comparaison, quelqu'un guérirait de la peste en trois jours.

## 3. Trouver le bug

La fin de `ShareOut`, modifiée :

```cpp
int64 Given = 0;
for (int64& V : Out) { V = Wanted > 0 ? (Wanted <= Pool ? V : V * Pool / Wanted) : 0; Given += V; }
// fin de la fonction
```

**Réussi si** tu donnes un appel où de l'argent disparaît, et le nom du test qui s'en plaindrait.

## 4. Ajouter une ligne de données

Ajoute la rougeole dans `FHealthRules::FHealthRules` (`Private/Sim/SimHealth.cpp`) : incubation 10 jours, durée 7, contagion 150 ‰
par jour dans la maison et 90 ‰ par rencontre, létalité 30 ‰ enfant et 5 ‰ adulte, immunité à vie (-1), une arrivée tous les 8 ans,
toute l'année. **Un piège** : regarde bien la dernière ligne du constructeur.

**Réussi si** elle est la dernière du tableau, et si `Diseases[3].bPlague` est toujours vrai.

## 5. Un test qui échoue, puis qui passe

Écris `int32 CountImmune(const FSimWorld& World, int32 Disease)` : le nombre d'habitants **vivants** immunisés contre cette maladie.
Une immunité peut avoir expiré : utilise `IsImmune`, ne compte pas les lignes de `World.Immunities`.

**Prédis d'abord** : combien d'habitants sont immunisés contre la rougeole au tout premier jour ? Pourquoi pas zéro ?

**Réussi si** : le compte de départ est positif ; 0 après avoir retiré ces immunités de `World.Immunities` ; 1 après une immunité ajoutée
à la main.

## 6. Un petit mécanisme complet

Quelqu'un qui a déjà eu la maladie ne risque rien : il vient veiller plus volontiers. Dans `AddHealthOptions`, multiplie l'attirance
`Pull` par `CareImmunePerMille = 1300` (un nouveau réglage) si le soignant est immunisé contre **cette** maladie. `Pull` reste borné à `One`.

**Réussi si** la note de l'option `Care` est plus haute après l'immunité, tout le reste étant égal.
