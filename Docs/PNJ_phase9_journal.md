# Phase 9 — journal

État : **9A et 9B finies**.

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

