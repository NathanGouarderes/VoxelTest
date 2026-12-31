# Phase 11 — journal

État : **11A à 11C faites ; 11D et 11E à faire**.

## 11A : croire

**Fait** : trois religions et leurs écoles, foi de chacun, sept explications d'un malheur, conversions, foi cachée, clergé et succession, cérémonies, dîme et dons, asile, aide aux pauvres, noms des pouvoirs dans un seul fichier.
Sauvegarde version 22. Commande `VoxelAI.Faith`. Options du banc : `-nofaith`, `-country=Valbrune`.

**Vérifié** : 208 essais réussis sur 213 au premier passage. Les 5 échecs sont corrigés et ces essais, relancés seuls, passent. La suite entière a été rejouée avec la 11B : aucun échec ne venait de la 11A
- **sans la foi** : neuf villages de vingt ans identiques à la phase 10, 70 colonnes sur 70. Mesuré sur la version finale ;
- **soixante ans à Valbrune, vingt villages, avec la dîme** : population dans la fourchette (20 sur 20, de 1,36 à 1,72 fois le départ), aucun mort de faim. Un défaut reste : jusqu'à 32 mois sans meunier dans un village, 12 dans deux autres. La 11C doit le corriger ;
- **temps de calcul** : pas encore mesuré

**Essais modifiés, et pourquoi**
- `Belief.FloodScene` : il exigeait des champs sur le coteau dans chaque village. Avec la phase 11, un village sur six prend toute la plaine. L'exigence porte maintenant sur les six ensemble. Ce que le test démontre n'a pas changé : 84 foyers noyés partent, 39 restent ;
- `Bond.Village` : l'année finit un soir de cérémonie. On compte les présents le lendemain, une fois la foule effacée ;
- `Craft.Jobs` : 25 métiers au lieu de 24 ; `Places.Valid` : pas de lieu sacré dans un monde sans catalogue.

**Une lacune de la phase 10, comblée ici.** Une ville placée à l'origine tombait toujours en Hautelande : tous les bancs de la phase 10 n'ont donc mesuré que ce pays. Valbrune l'est maintenant.

**Écarts avec le document**
- le joueur n'a pas encore de religion à lui dans une fenêtre du jeu ;
- les cérémonies n'ont pas encore d'images : c'est la 11E.

## 11B : le pays

**Fait** : quatre pays, quatre régimes dans un seul tableau, une cour par pays (30 à 60 personnes simulées comme un petit village), lois et messagers, seigneur qui annonce, cache ou refuse, voisins et péages, impôt qui remonte à la couronne, persécution religieuse, fuite et asile.
Sauvegarde version 23. Commandes `VoxelAI.Country`, `VoxelAI.Court`, `VoxelAI.Decree`. Options du banc : `-norealm`, `-nocourt`, `-nohunt`, `-courtthreads=N`.

**Vérifié** : 222 essais, 218 réussis au premier passage. Les 4 échecs sont corrigés ; la suite complète, relancée, passe : 222 sur 222. Trois comptaient l'argent sans la cour ; le quatrième a trouvé un défaut de la 10E (un transport de foin confié au joueur, puis refusé)
- **sans les pays** : neuf villages de vingt ans identiques à la 11A, 71 colonnes sur 71 ;
- **avec les pays** : neuf villages sur neuf au bout, aucun mort de faim au village ni dans les cours ;
- **temps de calcul** : pas encore mesuré.

**Écarts avec le document**
- la commande des lois s'appelle `VoxelAI.Decree` : `VoxelAI.Law` était prise depuis la phase 9 ;
- les autres villes d'un pays restent des résumés : seule la cour est simulée personne par personne ;
- les scènes de la cour ne sont pas montrées dans le jeu.

**À déclarer.** Une boutique demande de déclarer les scènes de persécution et de servitude. Cela peut relever l'âge conseillé.

## 11C : la société

**Fait** : une seule donnée pour huit sortes de groupe (les bandes et les aventuriers y ont été déplacés) ; fonder, inviter, cotiser, s'entraider, partir ; guildes qui surveillent prix, qualité et ateliers ; société secrète où l'on ne connaît que trois membres ; maire et assemblée avec orateurs et vote à main levée ; plainte, grève, révolte, complot contre un seigneur ; cinq places ; servitude dans les pays barbares ; le joueur peut racheter, aider à fuir, ou tenir quelqu'un.
Sauvegarde version 24. Commandes `VoxelAI.Assembly`, `VoxelAI.Groups`, `VoxelAI.Ranks`, `VoxelAI.Bonds`. Option du banc : `-nosociety`. Touches devant quelqu'un que l'on tient : `R` racheter et libérer, `F` aider à fuir, `U` tenir soi-même (à confirmer deux fois).

**Vérifié** : 233 essais réussis sur 235 au premier passage. Les deux échecs sont corrigés et rejoués avec les essais voisins : 23 sur 23. La suite complète de la 11B, relancée sur ses sources finales, passe aussi : 222 sur 222.
- **sans la société** : neuf villages de vingt ans identiques à la 11B ;
- **avec la société** : neuf villages de vingt ans, aucun mort de faim ;
- **sur soixante ans** : vingt villages, population finale entre 1,27 et 1,78 fois celle du départ (le document accepte 0,6 à 1,8), aucun mort de faim ;
- **sur un siècle** : trois siècles à Rochenoire : 38, 53 et 50 montées (0,75, 1,02 et 0,89 pour 1000 communs et par an ; le document demande 0,3 à 1), 55, 68 et 62 chutes, aucun mort de faim ;
- **temps de calcul** : pas encore mesuré.

**Écarts avec le document**
- pas de sujet « réparations » à l'assemblée : le jeu ne connaît aucun bâtiment abîmé, le vote n'aurait aucun effet ;
- une bande ne capture un voyageur que dans un pays barbare. Ailleurs, personne n'achète : elle le laisse ;
- changer de métier n'est pas encore interdit à un serf ;
- l'entretien d'un esclave vaut un tiers d'un salaire ;
- **les chutes ne sont pas deux à quatre fois plus nombreuses que les montées.** Le document prévoit que cela dépend du surplus d'enfants des familles aisées : il compte +17 pour mille par an, le village en montre 0 à 9. Il demande alors moins de chutes, « sinon le haut se vide ». C'est ce qui se passe. J'ai utilisé les trois réglages permis.

**À déclarer.** Ce contenu (servitude) doit être déclaré à une boutique avant une publication, et peut relever l'âge conseillé.

