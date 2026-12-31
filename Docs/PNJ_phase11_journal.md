# Phase 11 — journal

État : **terminée**.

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

## 11D : les légendes et les fêtes

**Fait** : une énergie de naissance que l'on hérite ; des fiches pour les « dieux » et les grands maîtres, **laissées vides** quand le document ne dit rien ; des prières qui renforcent, par une racine cubique ; des exploits, des prêcheurs, des branches qui naissent et s'éteignent ; des fidèles vidés tous au même instant ; un héros que l'on prie ; neuf sortes de fête et quatre concours ; la vraie force dans un fichier du serveur, jamais envoyée.
Sauvegarde version 25. Commandes `VoxelAI.Legend`, `VoxelAI.Drain`, `VoxelAI.Master.Fall`, `VoxelAI.Feasts`. Options du banc : `-nolegend`, `-nofeast`, `-legends=N`.

**Vérifié** : 251 essais réussis sur 252. Le seul échec venait de l'essai lui-même (il commandait des chaussures à un revendeur) : corrigé, les 22 essais du commerce repassent. Avec la correction de la servitude, les 23 essais de la société et des pays passent aussi.
- **sans la phase** : neuf villages de vingt ans donnent, jour par jour, les mêmes 72 colonnes que la 11C ;
- **sur un siècle, quatre villages** : aucun mort de faim, 5 à 8 % d'habitants d'une autre religion, 0 à 4 branches nées et toutes éteintes ;
- **sur soixante ans, vingt villages** : population finale entre 1,23 et 1,79 fois celle du départ (le document accepte 0,6 à 1,8), aucun mort de faim. Un village s'était arrêté sur un vrai défaut de la 11C : il est corrigé et ce village a été refait en entier ; les dix-neuf autres ont tourné avant la correction ;
- **temps de calcul** : pas encore mesuré.

**Un défaut de la 11C, corrigé ici**
- une loi peut interdire la servitude. Le messager la lit à neuf heures, mais les personnes liées n'étaient libérées qu'à trois heures, la nuit suivante. Le document dit « le jour même » ;
- trouvé au jour 19 835 d'un village, à Rochenoire : le savoir du pays venait de passer à 35, et un lien vieux de trois ans et demi existait encore ;
- maintenant, tous sont libres à l'heure où la loi est lue. L'essai `VoxelSim.Society.LawFreesTheSameHour` le garde.

**Écarts avec le document**
- les familles changent de rang moins souvent que demandé : 1,1 à 1,6 descente pour une montée, au lieu de 2 à 4 ;
- une branche est un groupe qui garde l'école dont elle vient, pas une école de plus ;
- mourir d'épuisement est écrit comme une maladie dans la chronique ;
- « un gagnant de concours gagne parfois un maître » n'est pas fait ;
- pas de fête de victoire : il n'y a pas encore de guerre ;
- quelqu'un qui voit un signe en lui-même le prend pour une preuve : sa foi monte à 70.

**À remplir par toi** : `Docs/Legendes_a_remplir.md`. **Garde une copie de `LegendSecrets.json` ailleurs** : il n'est pas envoyé sur le dépôt.

**À confirmer par toi** : les trois grands maîtres ne peuvent pas tomber (`bCanFall` à `false`), sauf par `VoxelAI.Master.Fall`.

**Avant une publication** : les noms de pouvoirs repris d'œuvres existantes doivent être remplacés. Ils ne sont que dans `Names_fr.csv` et `Names_en.csv`.

## 11E : voir

**Fait** : les cérémonies, les assemblées et les fêtes se voient dehors ; un geste de prière par religion ; une courte prière avant le repas ou le travail ; le vrai vote à main levée ; tables, feu, danse et concours ; le lieu sacré décoré selon sa religion ; une table de tenues et d'emblèmes ; des discours écrits par le modèle de langage, avec au moins trois textes de secours ; une page « ce que j'ai entendu » (touche `N`) ; le rang dans la fiche.
Le joueur assiste seulement. Sauvegarde version 26. Réglage d'essai : `VoxelAI.VillageSchool`.

**Vérifié** : 263 essais réussis sur 263. Une correction de la 11C (la servitude s'arrête à l'heure où la loi est lue) est arrivée ensuite : les essais de la société et des pays ont été rejoués, 23 sur 23.
- **regarder ne change rien** : neuf villages de vingt ans donnent, jour par jour, les mêmes 73 colonnes que la 11D ;
- **dans le vrai jeu** : une cérémonie de chaque religion, un vote et une fête, photographiés ;
- **affichage** : 0,19 à 0,26 ms par image en moyenne, dans les cinq scènes, avec 40 personnages et 360 silhouettes, 1,8 ms au pire pour 2 permises ;
- **serveur** : 1,2 ms au pire
- **coût de calcul de toute la phase 11** : +8,9 % par rapport à la phase 10, pour 10 % permis (six paires, machine calme). Les cours des pays y comptent pour 1,6 %.

**Écarts avec le document**
- 400 personnes envoyées au plus par scène, dont 40 vrais personnages ; les autres sont des silhouettes ;
- les 40 vrais personnages portent tous le même habit, faute de modèles : `Outfits.json` attend les tiens ;
- le joueur ne prie pas, ne vote pas et ne participe pas aux concours : c'est ta décision.

