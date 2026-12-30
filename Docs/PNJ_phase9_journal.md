# Phase 9 — journal

État : **phase 9 finie**.

**Interrupteurs** : `-noconflict` redonne la 8D, `-nojustice` la 9A, `-nooutlaw` la 9B. Vérifié ligne à ligne sur neuf villages de vingt ans.

**Décision de l'utilisateur** : la cupidité peut dominer les causes de vol. La règle « la faim d'abord » du document ne bloque plus.

## 9A : conflits, vols, coups, morts

**Fait** : griefs et leurs étapes, envie qui pousse ou qui aigrit, médisance, menace, vol, sabotage, feu, bagarres, plaies et séquelles, projet de meurtre,
corps cachés, morts dont personne ne sait rien. Sauvegarde version 14 (le document disait 13, prise par la 8C).

**Mesures**, neuf villages de vingt ans, environ 117 000 années de vie :
- 9 morts de leurs blessures, soit **7,7 pour 100 000 par an. La cible était 10 à 20 : elle n'est pas atteinte.** Les trois réglages permis ont servi, aucun compteur n'a été forcé ;
- **aucun meurtre prémédité spontané**. Un projet est repesé chaque jour, et la morale et la peur l'emportent dès le lendemain. Le code marche (tests et commande `VoxelAI.Crime`), mais
  un village livré à lui-même n'en produit pas ;
- population +1,0 % par rapport à la 8D au total. Un village seul (plain1) s'en écarte de 28 % : une famine évitée, pas une règle ;
- argent constant, neuf villages sur neuf ;
- une bagarre dure environ 2,5 échanges, et non 3 à 10. Une plaie pèse 16 octets.

**Pas fait** : combat ralenti près d'un joueur, armes de guerre comme marchandises, vol à la halle, à l'atelier, sur la route ou dans la poche, butin rendu ou outil reconnu,
tueur payé, rivière comme cachette, meurtre pour faire taire un témoin, tous les choix d'un passant.

**Test ancien modifié** : `Mind.SheetScores` exigeait au plus 5 termes par choix. La limite est de 11 depuis la phase 7.

## 9B : témoins, enquête, procès

**Fait** : ce qu'un témoin voit selon la distance, la nuit et le visage, indices, guet, prévôt et juge, affaires, règle de preuve (deux témoins directs, ou un aveu répété), duel,
peines, chantage, pots-de-vin. Sauvegarde version 15.

**Mesures** : 998 verdicts dans les villages, dont **1 innocent**, soit 0,1 %. Le document espérait 5 à 20 %. Exiger deux témoins directs protège presque tout le monde.
Dans des villages d'essai plus petits, les erreurs existent et se lisent dans `VoxelAI.Case`.

**Exemple d'erreur** : graine 3004, l'aubergiste 2359552 est condamné. Deux témoins directs l'ont reconnu, de bonne foi. L'auteur était 2360416, 69 ans, vu par un seul témoin.

**Écarts** : la halle est la bourse du seigneur ; une affaire avance avec le jour du village ; pas d'indice de lame ; une plaie seule n'accuse personne.

## 9C : bannis, vengeances, joueurs

**Fait** : bannissement, camp, bande, battue, vengeance des proches, et la même loi pour les joueurs. Un joueur n'est jamais torturé ni enfermé de force. Sauvegarde version 16.

**Mesures** : neuf villages, 2 bannis et 2 exécutions en vingt ans. Population +1,9 % au total, argent constant neuf fois sur neuf. Deux villages seuls sortent des ±5 % :
plain1 (+28 %) et slope1 (−5,4 %). Suite complète de la 9C : 149 tests sur 150 ; l'échec, `Mind.SheetScores`, est corrigé (voir 9A).

**Bugs trouvés par les tests**
- un exilé pouvait hériter d'une terre, et une ferme du seigneur pouvait le réembaucher : la parcelle n'avait plus de maison valide ;
- la vengeance agissait même quand la 9C était coupée : trois villages sur neuf différaient de la 9B. Neuf sur neuf maintenant.

**Pas fait** : on ne voit pas les sergents entourer le joueur ; aucune porte ni échoppe ne se ferme ; la distance au stock se mesure jusqu'au centre de la maison ;
la part de récidive n'est pas mesurée.

**`BP_BaseCharacter` n'a pas été modifié.** Seules lignes ajoutées hors des modules des PNJ : un `#include` et un appel dans `MeleeComponent.cpp`.

## 9D : l'intérieur, le cachot

**Fait** : les habitants se voient chez eux, à la taverne et au cachot, avec leurs postures et leurs meubles ; scènes dures réglables par joueur ; pansements ; corps voxel d'un blessé,
éteint par défaut ; casier connu dans la fiche. La 9D ne sauvegarde rien.

**Dans le vrai jeu**, ville 8 :
- taverne à 19 h : 24 personnages dessinés ; prévôt à midi : 21 à 25 personnages, avec les spectateurs ;
- 0,08 à 0,14 ms par image en moyenne, 5,3 ms au pire (une image, à l'arrivée). Ce temps ne compte ni l'animation ni le dessin.

**Trouvé par les images, pas par les tests** : la prison posée dans une rivière, un village sans bâtiment de taverne, un enfant enfoncé dans un tabouret. Corrigés.

**Limites** : une pièce montre 24 personnes au plus ; un soir plein, 16 clients n'étaient pas dessinés. La prison est un décor simple, sans toit. **Pas essayé à deux joueurs en réseau.**

**Forme sombre à l'écran** : elle garde la même place sur toutes les images. Elle est donc attachée à la caméra ou au personnage du joueur, pas au ciel. Pas touchée.

**Temps de calcul de toute la phase 9**, cinq paires alternées, un village de 20 ans, médianes : 109,1 s sans, 115,9 s avec, soit **+6,2 %**. La limite était 5 % : dépassée de peu.
Part de chacune, une mesure chacune : 9A +2,1 %, 9B +3,3 %, 9C +0,7 %. Aucune optimisation essayée.


**Vérifications finales** : 151 tests sur 151 sur le code final. Interrupteurs : 27 villages identiques sur 27. La 9D redonne la 9C, neuf sur neuf.

**Banc de 200 villages de vingt ans** (2 540 900 années de vie), fait après l'envoi :
- 290 morts violentes, soit **11,4 pour 100 000 par an** (intervalle à 95 % : 10,1 à 12,7). La cible de 10 à 20 est atteinte ; les neuf villages de la 9A étaient trop peu pour le dire. 44 villages n'en ont aucune ;
- 18 588 bagarres de 1,5 échange, 54 bannis, 19 innocents condamnés, 3 morts de faim ;
- 370 369 vols : 251 461 par faim, 118 908 par cupidité ;
- toujours aucun meurtre prémédité spontané.
