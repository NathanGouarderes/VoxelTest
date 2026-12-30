# Phase 10 — journal

État : **10A à 10C faites ; 10D et 10E à faire**.

## 10A : biens, métiers, qualité, bêtes, besoins

**Fait** : 24 métiers, quatre niveaux de qualité, vitesse selon les années de pratique, grosses bêtes suivies une par une et petites comptées, pré commun, foin, usure des habits, chaussures, pots,
tonneaux et meubles, guérisseur, changement de métier, atelier chez soi, petites fonctions. Sauvegarde version 17. Interrupteur : `-nocraft`.

**Vérifié** : `-nocraft` redonne la phase 9, neuf villages sur neuf. 158 essais : 154 au premier passage, les quatre autres après correction de leur mise en scène.
Population −0,2 % au total sur neuf villages, argent constant, aucun mort de faim. Le village plain2 seul s'écarte de +9,6 %.

**Temps de calcul : +37,5 %**, six paires alternées. C'est plus que la limite de +15 % des parties A à D. Avec le marché de 10B, encore en travail, le cumul descend à +3,6 %.

**Qualité mesurée** : 12 à 28 pièces excellentes sur mille, 266 à 301 bonnes, 26 à 102 mauvaises. Changements de métier : 0,9 à 1,4 adulte sur mille par an, pour une cible de 1 à 3.

**Écarts avec le document**
- `EOffice` et `FSimOffice` existaient déjà : les petites fonctions s'appellent `TownDuty` ;
- vitesse `1000 + 150 × A / (A + 5)` ; qualité : seuils 960, 1150 et 1235, bonus d'outil 30 ; atelier 9 000 deniers ; guérisseur, 6 visites par jour ; un éleveur va jusqu'à 40 moutons ; 2 laines par drap ;
- la force et l'agilité valaient 0 pour tout le monde depuis la phase 9. Elles vont maintenant de 300 à 700.

**Une attaque tue moins souvent** : 11 morts pour 177 tentatives dans l'essai, contre 32 pour 217 en phase 9. Moins d'agresseurs ont un outil chez eux, mais cela n'explique pas tout. À remesurer sur 200 villages à la fin de la phase.

**Limites** : on ne vole pas les bêtes et elles n'entrent pas dans une dot ; celles du domaine mangent gratuitement ; sans carte, le pré commun est estimé à 353 ha ; le sel arrive tout seul jusqu'à 10D ;
rater un soin n'abîme pas la réputation du guérisseur ; l'accord du seigneur est approché jusqu'à 10C ; épargner pour l'école, une terre ou une dot reste surtout une intention ; l'atelier d'une maison n'est pas dessiné.

**À savoir avant un jeu livré** : `Content/SimCatalog` et `Countries.json` ne sont pas encore inclus dans un jeu empaqueté. Pas essayé.

## 10B : marché, marchandage, dettes, embauche

**Fait** : prix par vendeur, jour de marché avec étals, marchandage en trois tours au plus, troc, dettes et gages, usure cachée, embauche à l'aube et domestiques, tromperies, commandes avec avance, jour de repos.
Neuf faits de conversation. Commandes `VoxelAI.Market`, `Haggle`, `Debts`, `Money`, `Jobs`. Sauvegarde version 18. Interrupteurs : `-nomarket`, `-nostall`, `-nohire`, `-nobarter`, `-nofraud`, `-noorder`.

**Vérifié** : `-nomarket` redonne la 10A et `-nocraft` la phase 9, neuf villages sur neuf. Soixante ans sur vingt villages : population dans la cible vingt fois sur vingt, argent constant, aucun mort de faim.
169 essais : 168 au premier passage de cette version. Le dernier, `InjuryLife`, a été corrigé puis relancé seul : il passe. La suite complète n'a pas été relancée après cette correction, qui ne touche que l'essai.

**Mesuré** : 74 723 trocs conclus sur 100 000 essayés, personne n'y perd ; 87, 93 et 96 % d'accords en 2, 3 et 4 tours ; journée de moisson à 707 deniers contre 369 le reste de l'année ;
507 à 928 prêts entre voisins par village en vingt ans ; 12 à 23 tromperies ; 565 à 879 commandes, 0 à 6 en retard ; 18 à 29 % de foyers endettés.

**Temps de calcul** : 10A et 10B ensemble coûtent **+4,9 %** par rapport à la phase 9 (`-nocraft`), six paires alternées, un village sans terrain. La limite est de +15 % pour les parties A à D. Avec la 10A seule, on était à +37,5 %.

**Le blé vaut trop peu.** Entre 0,37 et 0,68 fois son prix normal au milieu des soixante ans, en baisse de 41 à 70 %. L'ensemble des biens, lui, reste entre −4 et +12 %. Deux réglages ont été essayés.
Le village a trop de grain et aucun client au dehors : à remesurer avec les exports de la 10D.

**Essais existants modifiés**
- `HabitsAndProjects` : **seuil abaissé.** Il demandait plus de 50 % d'adultes à heure de coucher régulière après 30 jours. Le marché dérange les soirées (48 % contre 56 %). Il demande maintenant plus de 40 %, sur quatre villages et 60 jours ;
- `InjuryLife` : il comptait aussi les plaies reçues après le début. Il ne compte plus que celles du début ;
- `HungryStealBeforeSeeds`, `TheftMovesNothingLost`, `OffIsPhase8` : mise en scène adaptée ; `SeedsEaten` a trouvé un vrai défaut, corrigé (`DebtsOn` ignorait `-nocraft`).

**Écarts avec le document**
- un habitant ordinaire ne garde aucun prix en mémoire : seuls les vendeurs en ont. Le fait « prix de X chez Y » est remplacé par « vend trop cher » ;
- le gage reste chez le débiteur ; la halle reste l'intendant du seigneur jusqu'à 10C ; les outils du colporteur arrivent seuls jusqu'à 10D ;
- le grain du troc est partagé chaque semaine entre les foyers de l'atelier, sans trajet ;
- l'événement 14 existe déjà (bagarre) : les échéances des commandes sont lues chaque nuit ;
- `FSimOrder` fait 36 octets et `FSimSellerPrice` 32 ; travailler le jour de repos change une opinion, sans créer de fait ;
- règle ajoutée : le grain de plus d'un an pourrit plus vite.

**Limites** : les apprentis ne sont pas embauchés, les soldats viennent en 10C, la qualité demandée dans une commande ne change rien, la part de grain des aides à la moisson reste à part.

## 10C : seigneur, impôts, disette, monnaie, école

**Fait** : seigneur avec une caisse, quatre décisions par semaine et des chantiers ; péages du marché, du moulin et du four, impôt par tête, fraude et contrôle ; inquiétude, rumeur de disette plafonnée, greniers fermés, familles qui partent et qui arrivent, émeutes ;
frappe, usure et trésors enterrés ; école selon le pays, lettres, maître qui peut mentir. Sauvegarde version 19. Interrupteur : `-nolord`. Commande `VoxelAI.Shortage`.

**Vérifié** : 174 essais. 172 au premier passage de cette version ; les deux autres étaient de mauvais essais, corrigés, puis relancés avec tous ceux de `Trade` et `Talk` : ils passent. La suite entière n'a pas été relancée après, seuls ces deux fichiers d'essai ayant changé.
- `FraudFoundLater` : le tricheur tiré au sort avait trop peur d'être puni et ne trichait plus. L'essai lui donne maintenant une raison de tricher ;
- `SecretHolds` : l'ami révélait la liaison en se trompant de nom. Le conjoint n'avait pas de raison d'être jaloux. L'essai vérifie maintenant de qui l'on parle.

**Soixante ans, vingt villages**
- population entre 1,30 et 1,71 fois le départ : 20 sur 20 dans la cible ; 2 morts de faim en tout, dans un seul village ;
- ensemble des prix : −13 à +12 % entre le début et la fin (limite : 15) ;
- 28 à 36 % de foyers endettés ; le dixième le plus riche a 29 à 43 % de l'argent des foyers ; le seigneur 14 à 28 % de tout l'argent ; jamais plus de 20 mois sans meunier ou forgeron ;
- 18 émeutes, soit 1,5 par siècle et par village. **Deux villages dépassent la cible de 3 par siècle** : 7 et 4 émeutes en soixante ans. Cause trouvée pour le premier : une sécheresse (168 t perdues), puis trois années de gel (139, 123 et 66 t). Les greniers tombent de 65 à 9 t et le seigneur refuse d'ouvrir le sien. Pour le second : une gelée de 144 t, blé à 2,2 fois son prix ordinaire, même refus ;
- la frappe vaut 1,7 à 2,4 fois ce qui se perd : la population grandit. L'argent moins la frappe plus la perte reste constant, c'est vérifié par les essais.

**Écarts qui restent**
- **un métier vital a manqué plus d'un an** dans un village (20 mois ; limite : 12) ;
- **le blé vaut encore trop peu** : 0,40 à 0,83 fois son prix normal au milieu des soixante ans, contre 0,37 à 0,68 en 10B, et il baisse de 21 à 65 %. La 10D ouvre l'exportation.

**Temps de calcul** : +9,3 % par rapport à la phase 9 (30,10 s contre 27,54 s pour 2000 jours, médianes de six paires alternées ; limite pour A à D : +15 %)

**Les vols, trop nombreux au départ.** Un village en a compté 4 605 en vingt ans, dont 98 % surpris : voler ne coûtait presque rien. Un voleur a maintenant plus peur des dormeurs, et un voleur surpris se tient tranquille trois mois. On est entre 237 et 561 tentatives sur vingt ans.
La cupidité domine la faim dans sept villages sur neuf, ce que l'utilisateur accepte.

**Défauts trouvés et corrigés**
- voleurs et incendies ne voyaient pas les dormeurs. **`-nocraft`, `-nomarket` et `-nolord` ne redonnent donc plus au chiffre près les anciennes références** ; l'identité avait été vérifiée neuf fois sur neuf juste avant cette correction ;
- la récolte en cours n'était pas sauvée dans un ordre stable : deux parties identiques divergeaient après un chargement ;
- un malade qui quittait le village emportait ses blessures sans qu'elles soient comptées ;
- **jeu empaqueté** : `Content/SimCatalog` n'était pas mis dans le paquet, les villages n'auraient rien produit. Corrigé dans `Config/DefaultGame.ini`. Je n'ai pas fabriqué de paquet pour le vérifier.

**Écarts avec le document**
- le loyer attend dans une seule charrette commune ; la garnison est celle des gardes existants, sans ordres ; la taille mensuelle est gardée ;
- une émeute n'a ni combat, ni gardes, ni option « grain acheté » ; celui qui garde son grain n'y perd que l'estime des autres ;
- pas de mouture cachée ; le pain cuit chez soi ne paie pas le four ;
- les arrivants n'ont pas de souvenirs ; seules les familles sans terre partent, au hasard, quand l'inquiétude est forte ;
- les lettres ne détectent pas encore un texte trompeur, et savoir lire n'est exigé par aucun métier ; l'État envoie un maître où l'école est obligatoire ;
- des chantiers du seigneur ont été ajoutés pour que l'argent ressorte de sa caisse.

**Un défaut de texte connu** : « 262212, le maître, dit à sa classe que 262212 a épousé ». Il parle de lui-même, et le nom du conjoint manque.

