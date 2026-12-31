# Exercices — phase 11E : voir

Les chemins partent de `Source/VoxelAISimulationModule/`, sauf ceux qui commencent par `Content/`. Écris tes tests dans un fichier à toi, par exemple `Private/Test/MesExercices11ETest.cpp`, avec un nom qui
commence par `VoxelSim.Exo`. **Travaille sur une branche à part** : les exercices 4 à 6 modifient le jeu. Les solutions sont dans
`Docs/Solutions_PNJ_phase11E.md`.

## 1. Prédire (à la main)

Une assemblée : premier cercle à 4 m, les suivants tous les mètres, une personne tous les 90 cm (`RingSlot`, dans `TownGather.cpp`).

- a) Combien de personnes tiennent sur le premier cercle ?
- b) À quelle distance du centre se trouve la place numéro 30 ? Les numéros commencent à 0.
- c) Dans un village du mana, quelqu'un croit au ki et le cache. Quel geste fait-il à la cérémonie ?
- d) 565 personnes sont là, 84 foyers ont voté oui. Combien de personnes le serveur envoie-t-il, et combien de mains levées ?

**Réussi si** un test confirme a et b. Pour c et d, montre la ligne qui décide.

## 2. Expliquer une ligne

Dans `ATownCrowdActor::UpdateGather` (`TownCrowdGather.cpp`) :

```cpp
if (Fresh > 0 && (FPlatformTime::Seconds() - T0) * 1000.0 > GthBudgetMs)
```

**Réussi si** tu réponds à deux questions. Que se passerait-il sur une machine très lente si l'on retirait `Fresh > 0` ? Et pourquoi celui qui attend n'est-il pas simplement absent de l'image ?

## 3. Trouver le bug

La première version de la page « ce que j'ai entendu » :

```cpp
FString::Printf(TEXT("%s, le %d/%d/%lld"), *Name, D.DayOfMonth, D.Month, D.Year)
```

**Réussi si** tu dis ce qu'elle écrivait le 26 mars et le 5 janvier de l'an 1000, pourquoi, et comment le voir sans lancer le jeu.

## 4. Changer une règle : un nouveau geste de prière

Les fidèles des fruits cherchent la mer des yeux. Leur main droite monte au-dessus des yeux, comme pour s'abriter du soleil : à 19 cm devant, 8 cm à droite et 168 cm de haut.

**Réussi si** le test trouve la main au-dessus de 160 cm, et si le geste du mana n'a pas changé. Un enfant fait-il le même geste ?

## 5. Un test qui échoue, puis qui passe

Personne n'entend une phrase demain. Écris le test : une ligne de la page dont `Day` est dans l'avenir doit faire échouer `ValidateHeard`. Il échoue. Corrige `ValidateHeard`.

**Réussi si** le test échoue avant et passe après, et si une ligne d'aujourd'hui est acceptée.

## 6. Un petit mécanisme complet : combien de voix ?

Entendre dix fois la même personne n'est pas entendre dix personnes.

- `int32 Heard::CountSpeakers(TArrayView<const FSimHeard> Lines, FNpcId Player)`, pure : combien de personnes **différentes** ce joueur a entendues ;
- `int32 Heard::SpeakersOf(const FSimWorld& World, FNpcId Player)` : l'appelle avec les lignes du monde.

**Réussi si** un test trouve 2 pour quatre lignes : deux fois la personne 7, une fois la personne 9, et une ligne d'un autre joueur. Pourquoi ce nombre ne doit-il jamais servir à une règle de la simulation ?
