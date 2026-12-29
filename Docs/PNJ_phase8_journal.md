# Phase 8 — journal

État : **phase 8 terminée**.
Le début de ce journal décrit le noyau de la 8A (commit `c4c3d39`) ; la suite vient dessous, partie par partie.

## Où

- Code compilé dans la copie isolée `C:\Users\natha\ClaudeBuild\wt` (l'ancienne, dans `AppData\Local\Temp`, a été vidée
  par Windows pendant la phase 7). Copié dans le projet au moment du commit.
- Nouveaux fichiers : `Public/Sim/SimBond.h`, `Private/Sim/SimBond.cpp`, `Private/Test/SimBondTest.cpp`.

## Valeurs des enums avant la phase 8 (section 2, point 3)

| Enum | Dernière valeur avant | Ajout de la phase 8A |
|---|---|---|
| `ENpcActivity` | `Collapse = 13` | aucun |
| `ESimEventType` | `Shock = 6` | `Encounter = 7` (comme le document) |
| `EChronicleType` | `LandCleared = 7` | aucun |
| `EOpinionReason` | `Hosting = 9` (la phase 7 a pris 8 et 9) | `SharedTime = 10` (le document disait 8 : pris le suivant libre) |
| `EMemoryRelation` | `Child = 3` | aucun |
| `EActivityOption` | `Collapse` (sans numéro écrit) | aucun |
| `EScoreTerm` | `Grief` | `Bond` |
| `EFeelingCause` | `Contagion = 25`, `Command = 26` | aucun |
| `ESeedDomain` | `Emotion = 19` | `Bond = 20` |
| Version de sauvegarde | `SimWorldEmotion = 9` | `SimWorldBond = 10` |

Aucune raison d'opinion calculée n'est ajoutée (`Helped` et `Reputation` n'existent pas encore) : le piège
« `IsComputedReason` » n'a pas lieu d'être. Vérifié : aucune comparaison numérique sur `EOpinionReason` dans le code.

`MaxTerms` d'une option valait déjà 10 depuis la phase 7 (le document parlait de 7 à porter à 8). L'option « aider au
champ » a au plus 10 termes avec `Bond` : l'`ensure` tient.

## Ce qui est fait

1. **`Encounter`** : un seul évènement de rencontre, programmé au départ d'une activité partagée (taverne, visite,
   travail à l'atelier ou au champ). Il lit les occupants du lieu (`OccupantsOfLocation`, dérivé, trié par Id), au plus 8
   à partir d'une position tirée à clé, en tire au plus 2 (poids `1000 + 10 x lien`), et programme la rencontre à
   `max(arrivées) + 10 min` si les deux restent encore 10 minutes. À l'arrivée de l'évènement, tout est revérifié.
2. **Plafonds** : 3 rencontres programmées par personne et par jour, une par paire et par jour. Ces compteurs sont
   **sauvegardés** (version 10) : sans eux, un chargement en milieu de journée changerait la suite.
3. **Voisins** : `NeighboursOfLocation`, les 6 maisons les plus proches, calculées par une grille de 64 m. Chaque nuit,
   chaque foyer salue un voisin (`(Jour + IdMaison) % 6`), un adulte de chaque côté, tiré à clé.
4. **`MergeOpinion`** : une ligne par paire et par raison, valeur arrondie au plus proche (`(Base x Reste + Durée/2) / Durée`),
   bornée à ±30, repart de maintenant, s'efface en 2 ans. `ValueAt` n'est pas modifiée. Gains : visite +3, taverne +2,
   champ +2, atelier +1, voisin salué +1 ; divisés par deux si l'opinion mutuelle hors temps partagé est négative.
5. **16 liens au plus** par personne ; le plus faible sort, à égalité le plus grand Id. La ligne sortie est marquée
   (valeur 0, expirée) et le ménage annuel l'enlève : aucune position d'opinion ne bouge entre deux ménages.
6. **Amitié déduite** : `FriendCandidates`, `AreFriends`, `FriendsOf`, `MaxFriendsFor` (la formule du document, testée sur
   toute la table). Les candidats sont lus dans ses liens de fréquentation (voir les choix).
7. **Amorçage** au passage histoire → présent : chaque adulte reçoit 2 ou 3 liens (+10 dans les deux sens) parmi les
   adultes de ses 6 maisons voisines et ses collègues d'atelier, par tirage à clé. En régime histoire, rien ne change.
8. **`EScoreTerm::Bond`** : taverne `+100 ‰` par proche déjà là (au plus `+300 ‰`) ; aider au champ d'un foyer
   `x (1000 + 8 x lien)`, borné à 300…1800 ‰.
9. **Interrupteur** `FBondRules::bEnabled` (banc : `-nobond`).
10. **Banc** : résumé des liens (adultes liés, amitiés, répartition du nombre maximal d'amis et des amis réels, rencontres,
    octets), et la fiche des liens d'un adulte qui a au moins deux amis.

## Choix faits sans pouvoir demander

- **Les occupants d'un lieu sont nettoyés à la lecture**, pas à chaque fin d'activité : on n'inscrit qu'au départ, et
  avant de lire on retire ceux qui n'y sont plus. Le résultat est exactement l'ensemble de ceux qui y sont, que le monde
  ait été chargé entre-temps ou non (testé : même empreinte deux mois après un chargement en pleine soirée).
- **Le poids d'un occupant et le terme `Bond` lisent le temps partagé, pas l'opinion entière.** `GetOpinion` recalcule
  toutes les raisons (famille, caractères) : l'appeler pour chaque occupant et chaque décision coûtait trop cher
  (75 millions de décisions en 20 ans). Un « proche » à la taverne = un lien d'au moins 15. Pour l'aide au champ, c'est le
  plus fort lien avec quelqu'un du foyer aidé (la famille a déjà ses propres raisons d'aider, phase 6).
- **À la taverne, seuls ses 4 liens les plus forts comptent** (`CloseOfIndex`, tableau contigu parallèle à la population,
  classé par la valeur stockée à la dernière rencontre puis par Id : identique après un chargement). Le bonus étant borné
  à +300 ‰ (trois proches), lire les 16 liens à chaque décision coûtait 3 % de temps pour presque rien.
- **Cuisiner chez soi n'inscrit personne comme occupant** : on n'y croise que les siens, exclus des rencontres.
- **`GetOpinion` ne fait plus d'allocation** (`GetOpinionExcept`, mêmes lignes, même somme, même borne). Elle était
  appelée des millions de fois (phases 6 et 7 comprises). Résultat inchangé : vérifié par les bancs `-nobond`, identiques
  ligne à ligne à la phase 7.
- **Les amis sont cherchés parmi ses liens de fréquentation.** Sans temps partagé, l'opinion d'un non-parent reste sous
  40 (compatibilité ±20, plus les rares raisons stockées) : rien n'est perdu, et l'on évite de comparer tout le village.
- **Les champs ne comptent pas comme collègues pour l'amorçage** (on y travaille en famille) ; les voisins suffisent.
- **Une ancienne sauvegarde (version 9) ne reçoit pas de liens de départ** : l'amorçage n'a lieu qu'au passage
  histoire → présent. Les rencontres commencent simplement à partir du chargement.
- **Les tests de la phase 7 tournent sans la phase 8** (`Config.Bond.bEnabled = false` dans leur monde) : ils mesurent
  des choix précis (le mari qui travaille, le deuil) que les rencontres déplaceraient. Le test de lecture d'une sauvegarde
  de version 8 retire maintenant 40 octets (32 de la phase 7, 8 de la phase 8).

## Mesures

**OffIsPhase7** : 9 bancs de 20 ans avec `-nobond` : tableau annuel identique ligne à ligne à `r7` sur les 9
(vérifié deux fois, avant et après la réécriture de `GetOpinion`).

**Tests** : `VoxelSim` 85 sur 85 (80 d'avant + 5 nouveaux `VoxelSim.Bond.*`).

**Bancs `r8b` (8A active)** :

| Banc | Population finale (r7 → r8) | Morts de faim (r7 → r8) |
|---|---|---|
| none1 | 598 → 563 | 108 → 143 |
| none2 | 697 → 697 | 0 → 0 |
| none3 | 683 → 684 | 1 → 0 |
| none4 | 662 → 662 | 0 → 0 |
| none5 | 684 → 684 | 0 → 0 |
| plain1 | 411 → 427 | 293 → 276 |
| plain2 | 606 → 591 | 91 → 105 |
| plain3 | 684 → 683 | 0 → 1 |
| slope1 | 707 → 707 | 0 → 0 |
| **Total** | 5 732 → 5 698 (−0,6 %, limite ±20 %) | **493 → 525 (+6,5 %, limite +10 %)** |

Les famines (none1, plain1, plain2) sont chaotiques : une première version du code (sans les 4 proches ni l'exclusion de la
cuisine) donnait 358 morts au total. Le nombre change d'une version à l'autre sans tendance nette.

**Liens et amitiés après 20 ans** (none1 / plain1 / none2) :
- tous les adultes ont 16 liens (le plafond est atteint en moins de deux ans) ;
- amitiés : 46 / 46 / 71 paires ; adultes avec au moins un ami : 76 sur 414, 64 sur 315, 99 sur 530 (environ 18 %) ;
- nombre maximal d'amis selon la sociabilité (none2) : 3 → 3 personnes, 4 → 16, 5 → 434, 6 → 55, 7 → 18, 8 → 1, 9 → 3,
  10 → 0. Le carré rend bien 9 et 10 rares ;
- amis réels (none2) : 0 → 431, 1 → 71, 2 → 19, 3 → 4, 4 → 4, 5 → 1.
- **Les amitiés sont plus rares que le « 5 d'habitude » du document** : il manque la troisième source d'opinion, les
  services rendus (5.4), pas encore écrits. Avec temps partagé (≤ 30) et caractère (≤ 20), il faut deux caractères très
  proches et une fréquentation constante pour atteindre 40 des deux côtés.

**Rencontres** : environ 2 millions en 20 ans par village (≈ 280 par jour pour 550 à 700 habitants), et 100 voisins salués
par jour ; presque toutes les rencontres programmées ont lieu (2 seulement annulées sur 2,2 millions dans none2).

**Mémoire (village none1, fin)** : 6 624 liens de 32 octets = 212 Ko (512 octets par adulte, comme prévu par le tableau
de la section 3). Index dérivés (liens, occupants, voisins, fins de soirée) : 160 Ko, soit 385 octets par adulte ; avec les 4 proches
(32 octets par habitant, morts compris), environ 425 octets par adulte. Ce sont des tableaux reconstruits au chargement,
pas sauvegardés ; leur plus gros poste est la capacité des petits tableaux de liens (16 + 8 x 16 octets par adulte). Sauvegardé en plus : les compteurs du jour (quelques Ko).

**Temps de calcul** (20 ans, graine 1, en série, même binaire avec et sans `-nobond`) : sans 92,6 / 87,6 / 86,5 s ;
avec 94,9 / 95,3 / 94,6 s. Médianes 87,6 → 94,9 s : **+8,3 %** par rapport au même binaire sans la 8A. Par rapport au
binaire de la phase 7 (`r7`, médiane 92,1 s mesurée plus tôt dans la nuit, avec l'ancien `GetOpinion`), l'écart est
d'environ +3 % : le gain de `GetOpinionExcept` paie une partie du coût. Le document proposait 4 % pour la 8A, dans un
total de +15 % pour 8A, 8B et 8C. Le reste du coût : la mise à jour des occupants à chaque départ d'activité, le terme de
la taverne à chaque décision (75 millions en 20 ans), les 2 millions d'évènements de rencontre.

## 8A, suite : services, croisements, repas, couple

**Fait** : croisements en chemin, repas en famille, services et demandes d'aide (`Helped`, `RefusedHelp`), fréquentation, accord des
familles, dot, disputes, départ, annulation. Sauvegarde version 11. Coupures : `-nocouple -noservice -nocrossing -nomeal -nobond`.

**Noms [V] faux dans le document** : la version 10 était prise par le noyau, donc 11 (8A), 12 (8B), 13 (8C) ; les raisons
d'opinion commencent à 10 et non 8, car la phase 7 avait pris 8 et 9.

**Valeur changée** : `LeadDays = 365`. La fréquentation retarde les noces ; la recherche commence un an plus tôt, jamais avant 18 ans.

**Tests existants modifiés** (à relire, car un test que l'on change peut cacher un défaut) :
- `Farm.SeedsEaten` : un voisin donne maintenant à manger ; le foyer témoin est isolé, un quatrième village vérifie le don ;
- `Belief`, scène d'inondation : jugée sur six graines fixées d'avance (30 à 35), car dans un seul village « tout le monde part »
  arrive par hasard. Cette scène reste fragile ;
- `Land.PlainVsSlope` : mariages coupés, le fermier comparé pouvait quitter sa terre ;
- `Emotion`, lecture d'une vieille sauvegarde : les nouveaux tableaux vides sont retirés aussi.

**Vérifié** : `-nobond` redonne la phase 7, ligne à ligne, sur neuf villages.

**Limite connue** : dans les bancs, aucun couple ne se dispute assez pour se séparer. Le départ et l'annulation ne sont prouvés que par
leurs tests.

## 8B : maladies, soins, famille, héritage

**Fait** : quatre maladies en données, contagion, soins, accouchement, garde, jeu, apprentissage, orphelins, héritage selon trois
coutumes, disputes. Sauvegarde version 12. Coupures : `-nohealth -noplague -nofamily -nocare -noinherit`.

**Mesures**
- 103 tests sur 103 ; `-nobond` identique à la phase 7 sur neuf villages.
- Sans peste, neuf villages de 20 ans : 5 498 habitants (phase 7 : 5 732), 163 morts de faim (493).
- Peste, 100 arrivées : 41 graves ; médiane 7,5 % de morts (limite 15), neuf cas sur dix sous 19,3 % (limite 25), pire cas 23,8 %.
- 18 à 32 % des jeunes changent de métier selon le village.

**Simplifications** : une parcelle ne se coupe pas entre héritiers. La survie dix ans après la peste n'est simulée que pour les six
villages les plus touchés, pas pour les cent.

**Bugs trouvés par les mesures** : le soignant en visite était exposé comme s'il vivait dans la maison (la peste tuait un quart du
village) ; la vue du champ ignorait le rendement réduit d'un enfant ou d'un malade.

## 8C : savoir, parler, mentir

**Fait** : carnets de 24 faits, témoins, conversation, déformation, écho, mensonge, réputation, secret, liaisons, rancunes, pardon,
trous creusés par un joueur. Sauvegarde version 13. Coupures : `-notalk -noaffair -nolie`.

**Vérifications finales**
- 113 tests `VoxelSim` sur 113, sur le code final. Sommes de référence des anciens tests inchangées.
- Neuf villages de vingt ans : `-nobond` redonne la phase 7, `-notalk` redonne la 8B, ligne à ligne, 9 sur 9 chacun.
- Solutions des 18 exercices compilées et testées (3 tests), puis retirées du code.
- Dans le vrai jeu (copie isolée, sans fenêtre, 4 minutes) : village de 750 habitants, aucun plantage. `VoxelAI.Village`, `Bonds`,
  `Family`, `Rumour`, `Infect`, `Tell` et `NpcSheet` répondent. Au premier jour, les carnets sont vides : `Tell` n'échange rien, c'est
  normal. **Non essayé en jeu** : creuser un trou devant un témoin, et une rumeur après plusieurs jours.

**Villages** (20 ans, sans peste) : 5 635 habitants contre 5 732 en phase 7 (−1,7 %, limite ±20 %) ; 171 morts de faim contre 493, dont
165 dans le seul village `plain1`. Les famines sont chaotiques : une version précédente donnait 77, une autre 175.

**Temps de calcul : la limite de +15 % n'est pas tenue de façon sûre.** Cinq paires alternées contre le vrai binaire de la phase 7, médianes :

| Série | Phase 7 | Phase 8 | Écart |
|---|---|---|---|
| 1 | 91,89 s | 104,76 s | +14,0 % |
| 2, après le réglage des rancunes | 91,42 s | 105,29 s | +15,2 % |
| 3, code final, peste coupée : **la mesure officielle** | 90,49 s | 105,54 s | **+16,6 %** |

La troisième contient un essai anormal (120 s), que la médiane absorbe. La règle « cette série compte, quel que soit son résultat » était
fixée avant de la lancer. Première version : +28 %. Pistes : `BondRelaxPerMille`, `FamilyPlayEnd`, `BondPrune`, `TlkGather`.

**Valeurs [P] changées, avec leur mesure**
- Liaisons : affection du conjoint sous 20 (sans la ligne « conjoint » de +40), estime 40, freins 0. Le document (10 et 50) donnait zéro
  liaison en 180 années de village. Résultat : 6 à 13 pour mille des couples par an, sous la cible de 1 à 3 %.
- `GrudgeFresh` 200 → 250 : un parent moyen ne racontait jamais une vieille rancune. Le petit-enfant est atteint dans 6 villages sur 18
  au lieu de 1. `Family.ThreeGenerations` juge maintenant neuf villages (graines 60 à 62), choisies avant la mesure.
- Une rumeur touche la moitié du village en 3 à 7 jours : plus vite que le modèle du document (9 à 10).

**Bug trouvé par un test** : une partie rechargée ne suivait plus le même cours (`IsSharingPlace`, voir le cours, section 8).

**Limites connues** : l'évènement du terrain ne dit pas qui creuse, les témoins accusent le joueur visible le plus proche ; aucun
fait ne porte de quantité ; « a aidé le village » attend la phase 12 et « a tué » la phase 9.

## 8D : voir et entendre

**Fait** : conversations montrées dans la rue (marche, regard, gestes), texte au-dessus des têtes ou en sous-titres, écoute côté serveur,
habitants qui se taisent devant un joueur, phrases simples en français et en anglais, modèle de langage livré avec le jeu. La 8D ne
sauvegarde rien : la version reste 13.

**Décisions de l'utilisateur** : tout dans un seul téléchargement ; un modèle léger par défaut (Qwen3.5-2B, 1,28 Go), que le joueur peut
changer ; la carte graphique reste possible pour son serveur.

**Vérifications finales**
- 120 tests sur 120, sur le code final.
- Neuf villages de vingt ans : identiques à la 8C, ligne à ligne. `-nobond` redonne la phase 7, `-notalk` la 8B, 9 sur 9 chacun.
- Sommes `ac053dde`, `22868508` et `28955f9e` inchangées dans le vrai jeu.
- Vrai jeu, sans fenêtre, village de 750 habitants : aucun plantage. Certaines conversations prévues n'ont fait entendre aucune réplique
  au joueur d'essai (une sur trois au dernier essai) : cause non établie, l'essai déplaçait le joueur lui-même.
- Deux programmes en réseau : l'hôte entend sa conversation, le client à 20 m ne reçoit rien ; puis l'inverse.
- Modèle livré, réglage final (processeur, deux fils) : 139 répliques gardées sur 148, 4,8 s en médiane, 9,4 s au pire, 1,5 Go de mémoire.
- Solutions des exercices compilées et testées, puis retirées du code.

**Limite non tenue, après plus de trois réglages : +3 % sur la durée d'une image.** Le meilleur réglage coûte encore 15 à 20 % de durée
(environ 13 % d'images par seconde) pendant que le modèle écrit. Il est donc livré **éteint** (`Enabled=False` dans `LLM/llm.ini`).

**Test existant modifié** : aucun d'une phase précédente. Le faux modèle des tests 8D donne des phrases différentes, car il se répétait.

**Pas vérifié** : un jeu empaqueté complet. La liste des fichiers à livrer contient bien le dossier `LLM`, programme et modèle compris.

**Défaut vu, cause non cherchée** : une grande forme sombre et pointue apparaît parfois dans le ciel du village.

## À faire

- Ramener le temps de calcul sous +15 % (l'utilisateur a accepté +16,6 %).
- Créer un jeu empaqueté et l'essayer.
- Un menu pour allumer et choisir le modèle.
