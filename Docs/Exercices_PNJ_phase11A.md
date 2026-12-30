# Exercices — phase 11A : croire

Les chemins partent de `Source/VoxelAISimulationModule/`, sauf ceux qui commencent par `Content/`. Écris tes tests dans un fichier à toi, par exemple `Private/Test/MesExercices11ATest.cpp`, avec un nom qui
commence par `VoxelSim.Exo`. **Travaille sur une branche à part** : les exercices 4 à 6 modifient le jeu. Les solutions sont dans
`Docs/Solutions_PNJ_phase11A.md`.

## 1. Prédire (à la main)

`TabooCost` (`Private/Sim/SimFaith.cpp`) donne ce qu'un interdit coûte à quelqu'un. Toutes les divisions sont entières.

- a) `SeesConjuredPerMille(40, 20)` : la chance de reconnaître une pluie magique.
- b) `SeesConjuredPerMille(100, 100)` ?
- c) `TabooCost` pour s'enivrer : foi 60, école `KiMastery` (poids 350), dans un village où **une autre** école domine.
- d) La même personne, quand son école domine et que 800 habitants sur 1000 la partagent.

**Réussi si** quatre tests confirment tes réponses.

## 2. Expliquer une ligne

Dans `SerializeFaithBlock` (`Private/Sim/SimFaith.cpp`) :

```cpp
if (Ar.IsLoading()) { F.School = Now[F.School]; }
```

**Réussi si** tu dis ce qui arriverait, sans cette ligne, à un village sauvegardé hier si l'on ajoute aujourd'hui une école **au début** de `Religions.json`.

## 3. Trouver le bug

Une fois par an, chacun fait un pas vers la foi moyenne de sa maison, s'il en est à **plus de 15 points**. Version modifiée de `FthNewYear` :

```cpp
for (FSimFaith* F : Home)
{
	int32 Sum = 0;
	for (const FSimFaith* X : Home) { Sum += X->Faith; }
	const int32 Gap = Sum / Home.Num() - F->Faith;
	if (FMath::Abs(Gap) > 15) { F->Faith += Gap > 0 ? 1 : -1; }
}
```

Une maison de trois personnes : 30, 48 et 62. **Réussi si** tu trouves les trois nouvelles valeurs dans cet ordre, puis dans l'ordre 62, 48, 30, et dis comment corriger.

## 4. Ajouter une école, sans code

Dans `Content/SimCatalog/Religions.json`, ajoute l'école `ManaTide`, de puissance `Mana`, avec trois interdits : `Drink` (200), `RefuseHelp` (300) et `BatheInSea` (100). Personne ne se baigne dans le jeu : celui-là est `bInactive`.
Donne-lui ses noms dans `Names_fr.csv` et `Names_en.csv` : « la marée », « de la marée »…

**Réussi si** un test trouve l'école, sa puissance, ses trois interdits et le texte « de la marée ». Un essai du jeu échouera : lequel, et a-t-il raison ?

## 5. Un test qui échoue, puis qui passe

Le clergé forme un élève, `World.Cult.Pupil`. Il ne devrait jamais être son propre élève. Écris le test : sans élève, `ValidateFaith` est vrai ; avec `FindClergy(World)` comme élève, il doit être faux.
Il échoue. Corrige `ValidateFaith`.

**Réussi si** le test échoue avant, passe après, et si `VoxelSim.Faith.ClergySuccession` passe toujours.

## 6. Un petit mécanisme complet : l'unité d'une maison

Une maison où tous partagent la même école est unie. Mesure-le.

- `int32 UnityPerMille(TArrayView<const uint8> Schools)`, pure : la part, pour mille, de l'école la plus fréquente. 0 pour une maison vide ;
- `int32 HomeUnity(const FSimWorld& World, FLocationId Home)` : prépare la liste des habitants de 14 ans et plus, puis appelle la première.

**Réussi si** un test trouve 750 pour {1, 2, 1, 1}, 1000 pour une personne seule, 333 pour {1, 2, 3} et 0 pour une maison vide. Pourquoi deux fonctions ?
