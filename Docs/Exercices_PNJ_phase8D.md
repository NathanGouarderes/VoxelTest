# Exercices — phase 8D

Tous les chemins partent de `Source/VoxelAIModule/`. Écris tes tests dans un fichier à toi, par exemple `Private/Test/MesExercices8DTest.cpp`, avec un
nom qui commence par `VoxelSim.Exo`. **Travaille sur une branche à part.** Aucun exercice n'a besoin du modèle de langage. Les solutions sont dans
`Docs/Solutions_PNJ_phase8D.md`.

## 1. Prédire (à la main)

Fonctions : `TalkHearing::CanHear(Bouche, Oreille, Voix, Mur)` et `TalkHearing::IsNoticed(A, B, Joueur)` (`Public/Talk/NpcTalkSubsystem.h`). Unités :
centimètres. Pas de mur. A est en (0, 0), B en (150, 0), ils se regardent.

- a) Bouche (0, 0, 155), oreille (400, 0, 155), voix normale : entendu ?
- b) Pareil, à voix basse ?
- c) Joueur en (−400, 0), dans le dos de A : remarqué ?
- d) Joueur en (75, −400), sur le côté : remarqué ?

**Réussi si** quatre `TestTrue` ou `TestFalse` confirment tes réponses.

## 2. Expliquer une ligne

Dans `CheckAnswer` (`Private/Talk/TalkPrompt.cpp`) :

```cpp
if (!SimpleLine(S, i, Language).Contains(FirstName(*N))) { continue; }
```

**Réussi si** tu dis quelle bonne réplique serait refusée sans cette ligne. Indice : le fait `FledFamily`.

## 3. Trouver le bug

Extrait modifié de `SpeakLine` (`Private/Talk/NpcTalkSubsystem.cpp`) :

```cpp
else if (Written && Written->IsValidIndex(Line)) { Text = (*Written)[Line]; }
else { Text = TalkText::SimpleLine(Talk.Scene, Line, Ear->Language); }
```

**Réussi si** tu dis ce que le joueur voit, et quand. Indice : que contient `OutLines` pour une réplique refusée ?

## 4. Ajouter une ligne de données

Fais refuser « ampoule » et « lightbulb » (`Private/Talk/TalkPrompt.cpp`), sans écrire de code.

**Réussi si** la réplique « Tiens, une ampoule. » est refusée, avec une raison qui contient « mot moderne ».

## 5. Un test qui échoue, puis qui passe

Un petit modèle perdu redit la même phrase deux fois dans la conversation. Écris d'abord le test : dans `TalkSamples::Make(19)`, la réplique 3 (position 2)
reçoit exactement le texte de la première. Puis fais refuser cette réplique, avec une raison qui contient « deja dit ».

**Attention :** deux phrases *simples* identiques sont permises.

**Réussi si** le test échoue avant, passe après, et si `VoxelSim.Dialogue` passe toujours.

## 6. Un petit mécanisme complet : l'acte inventé

Étiennette, aubergiste, devait dire qu'elle avait refusé d'aider. Le modèle lui a fait raconter une dispute, qui n'a jamais eu lieu. Refuse les mots
d'un acte qu'aucun fait de la scène ne porte :

| Mots | Faits qui les permettent (`EFactType`) |
|---|---|
| mort, morte, tué, tuée, enterré | `Death`, `Killed` |
| marié, mariée, mariés, mariage, noces | `Marriage`, `DefiedFamily`, `UnrecognisedCouple` |
| disputé, disputée, disputés, dispute, fâché, fâchée, querelle | `HeirQuarrel` |

**Réussi si** « On s'est disputé avec Édouard Cordier. » est refusé dans la scène 19 (raison : « acte invente »), et si les phrases simples des vingt scènes
de `TalkSamples` passent toutes. Laisse de côté les scènes où figure un joueur : la réponse du modèle y contient `JOUEUR_1`, pas son vrai nom.
