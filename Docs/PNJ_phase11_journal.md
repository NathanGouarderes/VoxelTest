# Phase 11 — journal

État : **11A faite ; 11B à 11E à faire**.

## 11A : croire

**Fait** : trois religions et leurs écoles, foi de chacun, sept explications d'un malheur, conversions, foi cachée, clergé et succession, cérémonies, dîme et dons, asile, aide aux pauvres, noms des pouvoirs dans un seul fichier.
Sauvegarde version 22. Commande `VoxelAI.Faith`. Options du banc : `-nofaith`, `-country=Valbrune`.

**Vérifié** : 208 essais réussis sur 213 au premier passage. Les 5 échecs sont corrigés et ces essais, relancés seuls, passent. La suite entière n'a pas été rejouée sur la version finale
- **sans la foi** : neuf villages de vingt ans identiques à la phase 10, 70 colonnes sur 70. Cette mesure date d'avant les dernières corrections ; elle est à refaire sur la version finale ;
- **soixante ans à Valbrune, vingt villages, avec la dîme** : premier passage : population dans la fourchette (20 sur 20), mais 5 morts de faim dans un village. L'aide du lieu sacré a été corrigée ; le second passage n'est pas fini ;
- **temps de calcul** : pas encore mesuré

**Essais modifiés, et pourquoi**
- `Belief.FloodScene` : il exigeait des champs sur le coteau dans chaque village. Avec la phase 11, un village sur six prend toute la plaine. L'exigence porte maintenant sur les six ensemble. Ce que le test démontre n'a pas changé : 84 foyers noyés partent, 39 restent ;
- `Bond.Village` : l'année finit un soir de cérémonie. On compte les présents le lendemain, une fois la foule effacée ;
- `Craft.Jobs` : 25 métiers au lieu de 24 ; `Places.Valid` : pas de lieu sacré dans un monde sans catalogue.

**Une lacune de la phase 10, comblée ici.** Une ville placée à l'origine tombait toujours en Hautelande : tous les bancs de la phase 10 n'ont donc mesuré que ce pays. Valbrune l'est maintenant.

**Écarts avec le document**
- le joueur n'a pas encore de religion à lui dans une fenêtre du jeu ;
- les cérémonies n'ont pas encore d'images : c'est la 11E.

