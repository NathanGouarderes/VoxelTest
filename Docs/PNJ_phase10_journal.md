# Phase 10 — journal

État : **terminée**.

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

**Les vols, trop nombreux au départ.** Un village en a compté 4 605 en vingt ans, dont 98 % surpris : voler ne coûtait presque rien. Un voleur a maintenant plus peur des dormeurs, et un voleur surpris se tient tranquille trois mois. On est entre 237 et 558 tentatives sur vingt ans.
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

## 10D : villes voisines, voyages, aventuriers

**Fait** : villes résumées avec population, caisse, stock et prix ; prix crus et oubliés ; voyages réels sur les routes du monde, péages, pluie, camps au bord du chemin ; aventuriers, contrats, guilde.
Sauvegarde version 20. Interrupteurs : `-notown` (tout), `-nojourney`, `-noadventure`. Commandes `VoxelAI.Towns` et `VoxelAI.Trips`.

**Vérifié** : 185 essais, 184 au premier passage. `Emotion.SaveLoad` échouait : il fabrique à la main une vieille sauvegarde et ne connaissait pas les nouveaux blocs. Complété, relancé seul : il passe.
- **identité** : sans villes, les neuf villages de vingt ans sont identiques à la 10C, 70 colonnes sur 70 ;
- 2 267 à 3 170 voyages par village en vingt ans, tous rentrés ; 337 à 602 t emportées, 284 à 370 t rapportées ;
- 1 à 8 aventuriers à la fin, 267 à 951 escortes ;
- **dans le vrai jeu** : 24 villes lues dans le plan du monde ; en deux mois, 13 départs. « Jour 367022 : 2359299 arrive à la ville 8 après 13 km et vend 22 Charrue pour 86658 deniers. »

**Soixante ans, vingt villages**
- population entre 1,36 et 1,73 fois le départ (20 sur 20) ;
- 0 mort de faim ;
- blé entre 0,55 et 0,95 fois son prix normal (0,40 à 0,83 en 10C) ;
- 7 émeutes en tout, soit 0,6 par siècle et par village ;
- **un meunier a manqué 25 mois** dans un village (limite : 12), comme en 10C : un métier vide n'est repourvu qu'une fois par an. À corriger avec les guildes, en 11C ;
- **les prix paraissent baisser** de 3 à 30 % quand on les compare à la richesse du village, et dix villages dépassent les 15 % que je m'étais fixés. En deniers, ils ne baissent pas : −4 à +26 %. La cause : l'exportation fait entrer de l'argent (jusqu'à 1,7 fois le départ), et les marchandises des villes empêchent les prix de suivre.

**Trois vies tirées des données** (la somme est celle de tout le foyer)
- **enrichi** : 2622050, marchand, passe de 36 000 à 179 192 deniers en deux ans et demi et vingt-sept voyages ;
- **ruiné** : 2621987 possède 411 979 deniers au bout de deux ans et demi. Trois ans plus tard, après 58 voyages, il n'a plus rien. Il prend un sac et devient colporteur. À la fin des dix ans, il est remonté à 138 060 ;
- **un groupe** : 2621641 se fait aventurier à 24 ans, au 153e jour. 2622756, 22 ans, le rejoint un an et demi plus tard. En dix ans, le premier tient 594 contrats sans en manquer un.

**Temps de calcul** : +10,8 % par rapport à la phase 9 (30,60 s contre 27,61 s pour 2000 jours, médianes de six paires alternées ; limite pour A à D : +15 %)

**Le camp au bord de la route.** Aucun des neuf villages n'a de banni, donc aucun camp : l'embuscade n'y arrive jamais. Un essai à part en installe un : 389 passages, 50 laissés tranquilles, 291 paient, 48 se battent.

**Une référence fausse.** Ma première comparaison donnait quatre villages identiques sur neuf. L'ancienne référence 10C datait d'avant la dernière correction de cette partie (un malade qui quitte le village). Refaite avec les sources exactes de la 10C : neuf sur neuf.

**Écarts avec le document**
- l'étape de voyage porte le numéro 15 dans la liste des événements, pas 13 ;
- `FSimTrip` existait déjà : la structure s'appelle `FSimJourney` ;
- pas de détour pour éviter un péage ; on ne se fait pas voler un objet que l'on recherche : seule une personne disparue se cherche ;
- les colporteurs ne portent pas de nouvelles, et un charretier ne travaille pas pour un autre ;
- pas de bâtiment de guilde au village : elle est dans la plus grande ville du pays ;
- en rentrant, le voyageur passe de sa charrette à sa maison sans marcher.

## 10E : le joueur

**Fait** : fenêtre de commerce (touche **T**), phrases libres ou boutons, marchandage, commandes, portage payé, prêts, carnet de prix, atelier à soi ; étals, enseignes et charrettes visibles ; cratère qui abîme une réserve.
Sauvegarde version 21. Commandes `VoxelAI.TradeDesk` et `VoxelAI.CheckWorkshop`.

**Vérifié** : 200 essais, 200 réussis, en un seul passage
- **vrai jeu, solo** : la fenêtre s'ouvre avec les vrais rayons ; « combien coute ceci » est compris ; sans argent, « C'est 8 deniers. Tu ne les as pas. » ;
- **vrai jeu, deux joueurs** : un hôte et un client sur la même machine. Le client ouvre la fenêtre et reçoit 23 lignes. Je n'ai pas conclu d'achat depuis le client dans le vrai jeu ; ce sont les essais qui le couvrent ;
- **jour de marché** : 38 étals, 46 objets, 0,009 ms par image. La première image coûte jusqu'à 2,9 ms, au-dessus des 2 ms permis, une seule fois ;
- **cratère** : 169 ‰ d'une réserve détruits, 20 villageois s'enfuient ; le même trou une seconde fois n'enlève rien ;
- **sans joueur** : les neuf villages de vingt ans sont identiques à la 10D, 70 colonnes sur 70

**Temps de calcul** : +12,1 % par rapport à la phase 9, toute la phase 10 comprise et sans joueur (31,01 s contre 27,65 s pour 2000 jours, médianes de six paires alternées)

**Un défaut trouvé dans le cœur voxel, non corrigé.** Quand un joueur rejoint une partie, `AChunckManager` lui envoie ses journaux d'un seul bloc : 164 à 178 Ko, alors qu'Unreal refuse au-delà de 64 Ko (« Attempted to send bunch exceeding max allowed size »). Le client peut donc ne jamais recevoir les trous et les bâtiments ajoutés.
Correction conseillée : envoyer `EditJournal`, `ZoneJournal` et `SettlementJournal` par morceaux de moins de 60 Ko, avec des appels RPC fiables, au lieu de propriétés répliquées. C'est ton code : je n'y ai pas touché.

**Écarts avec le document**
- les prêts d'un joueur ont leur propre liste au lieu de `FSimDebt` ;
- on ne construit pas encore un atelier reconnu par la simulation : `CheckWorkshop` juge un bâtiment, et l'on achète un atelier existant ;
- aucun habitant ne triche avec un joueur ; la qualité ne compte pas pour lui ; il n'achète pas de bêtes ;
- pas d'embauche à la journée par un joueur, pas d'employé malhonnête ;
- ce qu'un joueur extrait des voxels n'arrive pas encore dans sa réserve : la fonction existe (`PlayerExtracts`), il manque l'appel ;
- le modèle de langage lit la phrase, mais n'écrit pas la réponse ; le prix d'une commande ne se discute pas ;
- les étals sont dehors, autour de la halle ; peu de gestes nouveaux ;
- un nouveau joueur a 0 denier : il commence en portant des sacs.

**Banc de 200 villages de vingt ans** (2 418 040 années de vie, Hautelande seulement), fait après l'envoi :
- 306 morts violentes, soit **12,7 pour 100 000 par an** (intervalle à 95 % : 11,2 à 14,1 ; phase 9 : 11,4 ; cible : 10 à 20). 49 villages n'en ont aucune ;
- 43 186 vols réussis : 30 157 par cupidité, 13 029 par faim. En phase 9, la faim dominait ;
- aucune mort de faim ;
- 567 verdicts sur 7 481 comptés comme condamnant un innocent. Ce chiffre est trop haut : le compteur ne reconnaissait pas les tricheurs jugés longtemps après la vente. Il est corrigé en 11A, mais ce banc n'a pas été refait.
