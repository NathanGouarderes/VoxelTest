# Exercices — phase 8C

Tous les chemins partent de `Source/VoxelAISimulationModule/`. Écris tes tests dans un fichier à toi, par exemple
`Private/Test/MesExercicesTest.cpp`, avec un nom qui commence par `VoxelSim.Exo`. **Travaille sur une branche à part** : les
exercices 4 à 6 modifient la simulation. Les solutions sont dans `Docs/Solutions_PNJ_phase8C.md`.

## 1. Prédire (à la main)

Un habitant a **vu** un fait (certitude 1000). Il le dit à un ami, qui le dit à un ami. À chaque fois, celui qui écoute pense +60 de
celui qui parle. Quelles certitudes sont écrites dans les deux carnets ?

- Confiance : `500 + 4 x opinion`, bornée entre 50 et 950.
- Entendu : `certitude dite x confiance / 1000 x 950 / 1000`, en divisions entières.
- Rangé : au multiple de 32 le plus proche (`FSimFact::SetTrust`).

**Réussi si** un test avec `TellFact` (et `World.Talk.DistortPerMille = 0`) donne tes deux nombres.

## 2. Expliquer une ligne

Dans `TlkHear` (`Private/Sim/SimTalk.cpp`), la condition de l'écho contient `Mine.Source == From`.

**Réussi si** tu racontes ce qui arriverait, sans elle, entre deux voisins qui se parlent tous les soirs, et si tu nommes le test.

## 3. Trouver le bug

Extrait modifié de la recherche des témoins, dans `TalkOnEncounter` :

```cpp
for (const FSimOccupant& O : World.OccupantsOfLocation[L])
{
	const FNpcActivity& Act = World.Population[O.Index].State.Activity;
	if (Act.Location == Where && Act.Arrive <= World.Now && Act.End > World.Now) { Around.Add(O.Id); }
}
```

Indice : `OccupantsOfLocation` peut contenir des gens dont l'activité a changé. (Ce bug a vraiment existé.)

**Réussi si** tu expliques pourquoi il ne se voit qu'**après un chargement**.

## 4. Ajouter une ligne de données

Ajoute le fait « a soigné » : `EFactType::CaredSick = 20` (`Public/Sim/SimTalk.h`), et sa ligne dans `TlkDefs`
(`Private/Sim/SimTalk.cpp`) : opinion +15, sensibilité 0, importance 500, mémoire 1825 jours, aucune valeur blessée (`ESimValue::Count`),
les trois booléens à faux.

**Réussi si** ça compile, et si quelqu'un qui l'apprend estime davantage le soignant. Tu n'as écrit aucun code pour cela : où est-il ?

## 5. Un test qui échoue, puis qui passe

Écris `int32 CountKnowers(const FSimWorld& World, EFactType Type, FNpcId Subject, uint32 Object = 0)` : combien d'habitants vivants
connaissent ce fait. Sers-toi de `FindFact`.

**Réussi si** : 0 avant, la maisonnée après une veille, puis exactement deux de plus après deux `TellFact`.

## 6. Un petit mécanisme complet

Fais naître le fait de l'exercice 4. À la fin d'une veille (`HealthCareEnd`, `Private/Sim/SimHealth.cpp`), toute la maison du malade l'a
vu. Seulement si le soignant vient d'**ailleurs** : veiller son propre enfant n'est pas une nouvelle. Fonction utile : `WitnessHome`.

**Réussi si** le malade connaît le fait, et si un voisin à qui il le raconte pense plus de bien du soignant.
