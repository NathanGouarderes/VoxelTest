# Les légendes à remplir

**À lire d'abord : ces fiches parlent de personnes réelles, et le dépôt est envoyé sur GitHub.**

- Pas de nom de famille.
- Pas de détail qui permettrait de reconnaître quelqu'un, sauf si cette personne est d'accord.
- La vraie force ne va jamais dans ces fiches. Elle a son propre fichier (voir plus bas).

Rien n'est obligatoire. Une fiche vide est simplement ignorée. Le jeu marche avec 0, 3 ou 12 fiches.

## 1. Les « dieux » : `Content/SimCatalog/Legends.json`

Douze fiches, de `Legend1` à `Legend12`. Tout ce que tu écris ici est **public** : les habitants peuvent le raconter, et le modèle de langage peut le citer.

| Champ | La question à te poser |
|---|---|
| `Name` | Comment les gens l'appellent-ils ? Vide : personne ne le prie |
| `Power` | De quel pouvoir se réclame-t-il ? Écris `Ki`, `Mana` ou `Fruit`. Vide : la fiche reste éteinte |
| `Domain` | On le prie pour quoi ? La pluie, les blessés, les voyages… |
| `Story` | Que raconte-t-on de lui ? Une ou deux phrases. C'est ce que les gens croient, pas forcément la vérité |
| `Place` | Où dit-on qu'il se trouve ? |
| `Symbol` | Qu'est-ce que ses fidèles portent ou dessinent ? |

Ne change pas `Key` : les sauvegardes s'en servent.

## 2. Les grands maîtres du ki : `Content/SimCatalog/Masters.json`

Julien, Franck et Thomartin y sont déjà, dans cet ordre. Les places 4 à 7 sont vides : à toi de donner les noms.

| Champ | La question à te poser |
|---|---|
| `Name` | Son nom. Vide : la place n'existe pas encore |
| `Rank` | Son rang. 1 est le plus puissant |
| `bCanFall` | Peut-il être corrompu par le hasard, une fois sur cent mille ? `false` : seule une commande de l'administrateur peut le faire tomber |

**À confirmer par toi :** Julien, Franck et Thomartin sont à `false`. Le hasard ne peut donc jamais les corrompre.

## 3. La vraie force : `Content/SimServer/LegendSecrets.json`

Ce fichier n'existe pas encore. Copie `LegendSecrets.example.json`, renomme la copie, puis remplis-la.

| Qui | Valeur acceptée |
|---|---|
| un « dieu » | de 2 000 à 8 000 |
| un grand maître | 20 000 au moins ; Julien strictement au-dessus de tous |
| pas encore choisi | 0 |

Si l'ordre n'est pas respecté, le jeu ignore tout le fichier et dit quelle fiche pose problème, sans écrire de valeur.

- **Git ne l'envoie pas** : il est dans `.gitignore`. Garde donc une copie ailleurs, car personne d'autre ne l'a.
- **Le jeu livré ne le contient pas.** Il reste sur le serveur.
- **La limite :** en solo, ou quand un joueur héberge, le fichier est sur sa machine. Un curieux peut l'ouvrir. Rien ne l'empêche vraiment.

Pour lire une force : `VoxelAI.Legend <clé>`, sur le serveur. Elle s'affiche à l'écran, jamais dans le journal.
