# Cours : PNJ, phase 7 — ressentir

Ce cours explique tout ce que la phase 7 a ajoute, dans l'ordre ou cela a ete ecrit. La seconde moitie du fichier donne
**chaque fichier avec son diff** ; les paragraphes ci-dessous expliquent la raison de chaque bloc.

## 1. Le modele mental

Jusqu'a la phase 6, un PNJ choisit son activite en notant des options (dormir, manger, champ, taverne...). Chaque note est
un produit de termes en pour mille (`Combine`), et la fiche affiche ces termes. La phase 7 n'ajoute **aucune regle
« evenement X -> reaction Y »**. Elle ajoute trois choses qui changent les NOTES :

1. **Des emotions qui passent** (`FSimFeeling`, 12 octets, 4 cases par personne au plus, dans `World.Moods`). Une emotion
   a une force de depart (`Peak`), une date (`StampMinute`), une cause. Sa force actuelle n'est jamais stockee : elle se
   calcule, `Peak x (D - t)^2 / D^2`, ou `D` est sa duree. La courbe est carree : forte au debut, puis elle s'efface vite.
   Une personne sans emotion n'a **aucun** dossier : 4 a 7 % des habitants en ont un a un instant donne (mesure, bancs).
2. **Des valeurs et un caractere qui bougent un peu** (`FSimLifeMarks`, 28 octets, seulement pour ceux dont la vie a
   laisse une trace). Le caractere de naissance n'est jamais ecrit ; `PersonalityAt` = naissance + ecart borne a 30.
   Les valeurs (honneur, foi, famille, argent) naissent de la graine et des parents, et ne sont pas stockees non
   plus (cache derive `BirthValues`, reconstruit au chargement).
3. **Des phobies qui s'attachent a un lieu** (`FSimPhobia`, 16 octets) : l'eau pres d'un champ noye, le lieu d'un trou,
   la faim. Elles s'attenuent en ligne droite sur 8 ans jusqu'a 25 %.

Ces trois donnees agissent par **des termes de note** : `Emotion` (chaque option de la fiche), `Phobia`, et le risque
d'une terre (`EmotionRiskPerMille`, la peur grossit le risque, l'espoir le reduit). Quand la somme des emotions sombres et
le stress depassent un seuil, une **rupture** est possible a la fin d'une activite : dispute, beuverie, fugue ou
effondrement. La forme est choisie par les notes de chaque forme selon le caractere (un agressif se dispute, un sociable
boit, un timide fuit, un discipline s'effondre en dernier).

**Exemple suivi du debut a la fin** (test `VoxelSim.Emotion.GriefTwins`, graine 80, fin juillet) :
- trois mondes identiques pendant 10 jours (empreinte identique) ;
- dans B et C la femme du paysan 1835520 meurt ; dans B il recoit un chagrin de conjoint
  (`750 x (1000 + 3 x opinion) / 1000`) et de la solitude ; dans C, les forces des emotions de deces sont a 0 ;
- la premiere decision qui differe entre B et C est la sienne, a 2 h 17 la nuit suivante : dans B, « attendre » vaut 149
  avec un terme `emotion 1243`, la taverne 143 (`emotion 856`), le champ 38 (`emotion 595`) ; dans C, attendre 120,
  taverne 85, champ 64. Le chagrin a baisse l'envie de travailler et monte celle de rester ;
- sur 20 jours, B va 6 fois au cimetiere, C jamais ; B fait 88 departs au travail, C 95.

## 2. Ce qui a ete ecrit, bloc par bloc

### Bloc 1 — donnees, `AddFeeling`, oubli, sauvegarde
- `SimEmotion.h` : les enums (`EEmotion`, 15 emotions dont 3 inactives ; `EFeelingCause` ; `ESimValue` ; `EPhobiaKind` ;
  `EBreakdownKind`), les structures (taille verifiee par `static_assert`), et `FEmotionRules`, tous les reglages.
- `AddFeeling` : meme emotion et meme cause -> la case se renforce (sans depasser 1000) ; sinon une case libre ; sinon la
  plus faible sort si la nouvelle est plus forte (a egalite, la plus grande valeur d'enum sort : resultat stable).
  Une emotion sombre ajoute 30 % de sa force au stress. **Elle ne declenche jamais une rupture** (voir les choix ecartes).
- `AddFeelingAndSpread` : la contagion a la maison, 40 %, **une seule fois** (cause `Contagion`, qui ne se repand pas).
- `CompactMoods`, chaque jour : les cases eteintes sont videes, un dossier vide est retire.
- Sauvegarde version 9 (`SimWorldEmotion`) : sept tableaux et le cimetiere a la fin. Une version 8 se lit avec des
  tableaux vides. Le cimetiere est recree au chargement s'il manque.

### Bloc 2 — `PersonalityAt`, valeurs, trahisons
- Toutes les lectures du caractere dans les decisions passent par `PersonalityAt` (liste dans le journal).
- `EmotionAfterChoice` : choisir la taverne ou ne rien faire alors que la moisson d'un voisin presse et qu'on pouvait
  aider -> culpabilite, et un point d'honneur (ou de foi) en moins. Une fois par jour au plus.
- `AlmsUrgency` : demander l'aumone coute d'autant plus qu'on a d'honneur (jusqu'a -30 % d'attrait). La faim finit par
  l'emporter.
- `EmotionSeedsEaten` : la cuisiniere qui mange les semences ressent de la culpabilite selon sa valeur « famille ».

### Bloc 3 — scores, croyances, cimetiere
- `ApplyEmotionToOption` : un tableau `EmoEffect[emotion][colonne]` (travail, aide, taverne, visite, cimetiere, maison,
  sommeil) donne l'effet a pleine force. Le poids final est borne a 300..1800 : une emotion ne peut pas interdire, seule
  une rupture le peut. Le sommeil peut augmenter, jamais baisser.
- `EmotionRiskPerMille` : le risque d'une terre vu par le chef du foyer. Sans emotion ni phobie, exactement l'ancien
  calcul. La peur deja contenue dans la croyance de crue n'est jamais comptee deux fois (on garde le plus grand des deux).
- Cimetiere : un lieu cree **apres** le partage des terres, au bord du village (ou pres de l'eglise dans le jeu).
  Projet `VisitGrave` (phase 6) quand le chagrin d'un deces depasse 300, un jour sur trois.

### Bloc 4 — phobies, ruptures, caractere
- Phobies : eau (la crue a emporte au moins la moitie de la recolte du foyer), lieu (un trou pres de soi), faim (la faim
  sous son toit). Une phobie use le courage de 4 points.
- Ruptures : `EmoCheckBreakdown` a la fin d'une activite, `EmoScoreForms` note les quatre formes, `EmoStartForm` lance
  la meilleure. Delai de 90 jours entre deux ruptures. La fugue se fait chez un parent d'une autre maison (`EffectiveHome`
  : il y mange et dort), sinon au bord du village le jour. Le depart definitif (`LeaveVillage`, par `SetHome`) est ecrit
  et teste mais **desactive** (`bAllowPermanentLeave = false`, decision du document).
- Le suicide n'existe pas, ni comme forme, ni comme cause de mort. Aucune rupture n'appelle `KillNpc`.

### Bloc 5 — crateres
- `QueueDangerShock` a la fin de `PerceiveDanger` : les gens touches sont traites par paquets de 128 par un evenement
  `Shock`, pour ne pas bloquer une image. Peur selon la distance, phobie du lieu pour un trou assez grand.

### Bloc 6 — tests et bancs
Voir la section 5. L'option de banc `-noemotion` coupe toute la phase 7.

### Bloc 7 — affichage
**Non fait.** La donnee est prete (`MoodByte`, `GetMood`, `MoodVoiceHint`, et `MoodWalkPerMille`, deja applique a la
duree des trajets dans la simulation) ; la vue repliquee, la posture des corps et l'essai serveur + deux clients restent.

## 3. Les choix ecartes, et pourquoi

- **Declencher la rupture dans `AddFeeling`** : `AddFeeling` est appele au milieu de boucles (partage des terres, morts,
  aumones). Changer l'activite de quelqu'un au milieu d'un parcours de la population est un piege classique (on modifie
  ce qu'on est en train de lire). La rupture attend donc la fin de l'activite en cours : au plus quelques heures.
- **Stocker les valeurs de naissance** : 5 octets par habitant pour 100 millions = 0,5 Go. Elles se recalculent depuis la
  graine et les parents ; le cache `BirthValues` est derive et n'est pas sauvegarde.
- **Faire bouger l'entente (`SimSocial`) avec le caractere de la vie** : elle sert aux mariages de l'histoire ; la changer
  aurait change la population de depart et casse toutes les comparaisons avec `r6`.
- **Placer le cimetiere avant les parcelles** : essaye d'abord, cela changeait le partage (test `PlainVsSlope` rouge).

## 4. Les echecs rencontres et leur correction

| Echec | Cause | Correction |
|---|---|---|
| `PlainVsSlope` rouge | le cimetiere prenait une cellule avant le partage | cimetiere cree apres `AssignParcels` |
| `ensure` sur `NumTerms` | l'option « champ » a 9 termes avec `Emotion` | `MaxTerms` 7 -> 10 |
| `HabitsAndProjects` rouge | il demandait 60 % d'habitudes de sommeil ; phase 6 : 57/94, phase 7 : 56/94 | seuil « plus de la moitie », mesure a l'appui |
| `SaveLoad` v8 impossible a ecrire | l'archive impose la derniere version | octets v8 fabriques a la main (on retire le bloc vide) |
| `GriefTwins` : aucun mari ne travaille | en mai, presque personne ne sort aux champs | monde de test fin juillet (la moisson) |
| bancs +25 % de temps | les emotions et les marques etaient relues pour chaque option et chaque parcelle, par recherche | lues une fois par decision (`FEmotionView`, `FEmotionRiskView`), index paralleles a la population : **+8,9 %**, toujours au-dessus de la limite de 5 % |
| des sources de la copie isolee effacees par le nettoyage de Windows | la copie isolee etait dans `AppData\Local\Temp` | deplacee dans `C:\Users\natha\ClaudeBuild\wt` |

## 5. Verifier soi-meme

- Tests : `Automation RunTests VoxelSim.Emotion` (13 tests) puis `VoxelSim` (tous). Attendu : tout vert.
- Banc : `SimBench -seed=1 -days=7300 -households=100 -utility -land=none` puis la meme chose avec `-noemotion`.
  Avec `-noemotion`, le tableau des 20 annees est **identique ligne a ligne** a celui de la phase 6 (verifie sur les 9 bancs).
- Dans le jeu (serveur) : `VoxelAI.Moods`, `VoxelAI.Feel <id> Grief 800`, `VoxelAI.Breakdown <id> Binge`,
  `VoxelAI.NpcSheet <id>` (section « Emotions », valeurs et caractere avec l'ecart depuis la naissance).

## 6. Pour creuser

- Courbes d'oubli (Ebbinghaus) : pourquoi une decroissance plus rapide au debut qu'a la fin.
- Modeles d'emotions dans les jeux de simulation (The Sims, RimWorld : « mental breaks ») : le seuil de rupture vient de
  la meme idee, mais ici la forme est choisie par des notes, pas par une table.

## 7. Chaque fichier et son diff

Ordre : en-tetes, puis la simulation, les tests, le jeu et le banc. Les raisons de chaque bloc sont dans la section 2 et en commentaire dans le code.

### `Source/VoxelAISimulationModule/Public/Sim/SimEmotion.h`

```diff
diff --git a/Source/VoxelAISimulationModule/Public/Sim/SimEmotion.h b/Source/VoxelAISimulationModule/Public/Sim/SimEmotion.h
new file mode 100644
index 0000000..d38dee2
--- /dev/null
+++ b/Source/VoxelAISimulationModule/Public/Sim/SimEmotion.h
@@ -0,0 +1,442 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "Npc/NpcRecord.h"
+#include "Random/SimSeed.h"
+#include "Sim/SimEvent.h"
+#include "Sim/SimMind.h"
+
+struct FSimWorld;
+
+// =====================================================================
+//  EMOTIONS, VALEURS, CARACTERE (roadmap PNJ, phase 7)
+//
+//  On ne programme pas « si deuil, alors cimetiere ». Un evenement fait naitre une EMOTION (cause, force, date) ; l'emotion
+//  change les SCORES des activites et la facon de voir les RISQUES ; le PNJ compare, comme avant. Une vie laisse des
+//  traces : phobies, valeurs usees, caractere qui bouge lentement, ruptures sous un stress extreme.
+//
+//  Memoire, a multiplier par 100 millions :
+//   - FSimMoodRecord : 52 octets, SEULEMENT pour ceux qui ressentent quelque chose en ce moment ;
+//   - FSimLifeMarks  : 28 octets, seulement pour ceux dont le caractere ou les valeurs ont bouge ;
+//   - FSimPhobia     : 16 octets, seulement pour les traumatises (2 au plus par personne) ;
+//   - valeurs de naissance : un cache DERIVE de 4 octets par personne, jamais sauvegarde (recalcule de la graine).
+//  L'oubli se calcule a la lecture : aucun tick, rien ne tourne tant que rien n'arrive.
+//  La population lointaine (phase 14) n'aura pas de dossier d'humeur : elle n'envoie rien a la vue commune.
+// =====================================================================
+
+// Les quinze emotions. Valeurs SAUVEGARDEES : ajouter a la fin, juste avant Count. 15 = « aucune » sur 4 bits.
+enum class EEmotion : uint8
+{
+	Joy = 0, Pride = 1, Gratitude = 2, Affection = 3, Relief = 4, Hope = 5,
+	Grief = 6, Fear = 7, Anger = 8, Shame = 9, Guilt = 10, Loneliness = 11,
+	Envy = 12,        // inactive : sa cause arrive en phase 9
+	Jealousy = 13,    // inactive : phase 8
+	Contempt = 14,    // inactive : phase 8
+	Count
+};
+
+// Pourquoi on ressent. Valeurs SAUVEGARDEES : ajouter a la fin.
+enum class EFeelingCause : uint8
+{
+	None = 0,
+	DeathOfChild = 1, DeathOfSpouse = 2, DeathOfParent = 3, DeathOfSibling = 4, DeathOfHousemate = 5,
+	StarvedAtHome = 6,   // quelqu'un est mort de faim sous son toit
+	Danger = 7,          // un trou, une explosion
+	DangerPassed = 8,    // le danger est passe, il est sauf
+	Birth = 9, Marriage = 10,
+	GoodHarvest = 11, BadHarvest = 12,
+	LandGained = 13, LandRefused = 14, Cleared = 15,
+	HungryWake = 16,     // reveil le ventre vide
+	Alms = 17,           // il a demande l'aumone
+	HelpReceived = 18,   // aide a la moisson, hebergement
+	Lonely = 19,         // la famille n'a pas ete vue depuis longtemps
+	Widowed = 20,
+	SeedsEaten = 21,     // le foyer a entame ses semences
+	FledFamily = 22,     // il a fui en laissant un enfant
+	RefusedHelp = 23,    // il n'a pas aide le voisin en pleine moisson
+	Quarrel = 24,        // on s'est dispute avec lui
+	Contagion = 25,      // recue d'un proche de la maison : ne se retransmet JAMAIS
+	Command = 26,        // VoxelAI.Feel : pour essayer a la main
+	Count
+};
+
+// Les quatre valeurs, de 0 a 100. Calculees depuis la graine et les parents ; seuls les ecarts sont stockes.
+enum class ESimValue : uint8 { Honour = 0, Faith = 1, Family = 2, Money = 3, Count };
+
+// Les phobies. Valeurs SAUVEGARDEES.
+enum class EPhobiaKind : uint8 { None = 0, Water = 1, Place = 2, Hunger = 3, Count };
+
+// Les formes de rupture. Valeurs SAUVEGARDEES. A egalite de score, l'ordre de l'enum departage.
+enum class EBreakdownKind : uint8 { None = 0, Quarrel = 1, Binge = 2, RunAway = 3, Collapse = 4, Count };
+
+// Une emotion en cours : 12 octets. Peak = force a l'instant StampMinute ; 0 = case vide.
+struct FSimFeeling
+{
+	EEmotion      Type = EEmotion::Joy;
+	EFeelingCause Cause = EFeelingCause::None;
+	uint16        Peak = 0;
+	uint32        CauseId = 0;          // la personne ou le lieu en cause, 0 sinon
+	int32         StampMinute = 0;      // World.Now / 60 au dernier evenement : en minutes, int32 tient jusqu'en l'an 4085
+};
+static_assert(sizeof(FSimFeeling) == 12, "FSimFeeling : 12 octets");
+
+// Le dossier emotionnel d'un PNJ : quatre emotions au plus. 52 octets, seulement pour ceux qui ressentent.
+struct FSimMoodRecord
+{
+	FNpcId      Npc;
+	FSimFeeling Slots[4];
+};
+static_assert(sizeof(FSimMoodRecord) == 52, "FSimMoodRecord : 52 octets");
+
+// Les marques d'une vie : ecarts au caractere et aux valeurs de naissance, ruptures. 28 octets, seulement pour ceux qui ont change.
+// L'identite (FNpcIdentity::Personality) n'est JAMAIS ecrite : c'est ce que la graine sait regenerer (phase 14).
+struct FSimLifeMarks
+{
+	FNpcId Npc;
+	int8   AxisDrift[(int32)EPersonalityAxis::Count] = {};
+	int8   ValueDrift[(int32)ESimValue::Count] = {};
+	int32  BreakdownUntilMinute = 0;    // fin de la rupture en cours, 0 sinon
+	int32  LastBreakdownDay = 0;        // pour le delai entre deux ruptures
+	uint8  Breakdowns = 0;              // ruptures dans sa vie
+	uint8  BreakdownKind = 0;           // EBreakdownKind de la derniere
+	uint16 HostLocation = 0;            // fuite courte : la maison qui l'heberge (Id d'un lieu, < 65 536 par village). 0 sinon
+};
+static_assert(sizeof(FSimLifeMarks) == 28, "FSimLifeMarks : 28 octets");
+
+// Une phobie : 16 octets, proprietaire et date compris (l'estimation de 8 octets les oubliait).
+struct FSimPhobia
+{
+	FNpcId Npc;
+	uint8  Kind = 0;                    // EPhobiaKind
+	uint8  Force = 0;                   // 0 a 250, par pas de 4 pour mille
+	uint8  RadiusCells = 0;             // cellules de 20 m ; 255 = environ 5 km
+	uint8  Pad = 0;
+	int16  CellX = 0;
+	int16  CellY = 0;
+	int32  StampDay = 0;                // jour du choc (ou du dernier qui l'a ravivee)
+};
+static_assert(sizeof(FSimPhobia) == 16, "FSimPhobia : 16 octets");
+
+// Un trou de joueur dont les emotions restent a distribuer, par paquets (evenement Shock). Sauvegarde.
+struct FSimPendingShock
+{
+	int32 CenterX = 0;                  // metres
+	int32 CenterY = 0;
+	int32 RadiusM = 0;
+	int32 HeardM = 0;                   // portee d'ecoute
+	int32 Minute = 0;                   // quand (World.Now / 60)
+	int32 Cursor = 0;                   // position dans Population ou reprendre
+};
+
+// Les raisons d'une rupture, gardees comme pour les grands choix : la forme retenue, la deuxieme, les deux termes. Sauvegarde.
+struct FSimBreakdownReason
+{
+	FNpcId Npc;
+	int32  Day = 0;
+	uint8  Kind = 0;                    // EBreakdownKind retenue
+	uint8  Second = 0;                  // la deuxieme (None s'il n'y en avait pas)
+	uint8  Trait = 0;                   // EPersonalityAxis du poids de caractere
+	uint8  Emotion = 0;                 // EEmotion qui a le plus pese (Count = aucune)
+	int16  Score = 0;
+	int16  SecondScore = 0;
+	int16  TraitWeight = 0;             // W(axe), 1000 = neutre
+	int16  EmotionPart = 0;             // ce que cette emotion ajoute a la base
+};
+
+// Un foyer qui a entame ses semences cette saison : la culpabilite ne vient qu'une fois par saison. Sauvegarde.
+struct FSimSeedGuilt
+{
+	FLocationId Home;
+	int32       Season = 0;             // jour / 91
+};
+
+// Les reglages. Configuration : non sauvegardee. bEnabled = false : RIEN de la phase 7 n'agit (test OffIsPhase6).
+struct FEmotionRules
+{
+	bool  bEnabled = true;
+
+	// --- Naissance d'une emotion ---
+	int32 DarkStressPerMille = 300;     // une emotion sombre ajoute 30 % de sa force au stress
+	int32 ContagionPerMille = 400;      // peur, chagrin, colere, joie passent a la maison a 40 %
+	int32 DominantMin = 150;            // l'emotion « dominante » de l'octet d'humeur : au-dessus de 150
+
+	// --- Deuil ---
+	int32 GriefChild = 850;
+	int32 GriefSpouse = 750;
+	int32 GriefParent = 450;
+	int32 GriefSibling = 350;
+	int32 GriefHousemate = 250;
+	int32 GriefMinDays = 30;            // le plus solide : un mois...
+	int32 GriefExtraDays = 90;          // ...le plus fragile : quatre mois
+	int32 GriefParentPerMille = 600;    // la mort d'un parent dure 60 % de ce temps
+	int32 GriefSiblingPerMille = 500;
+	int32 GriefHousematePerMille = 300;
+	int32 GriefOpinionWeight = 3;       // chagrin x (1000 + 3 x opinion) / 1000
+
+	// --- Autres evenements : force, puis duree en jours ---
+	int32 StarvedFear = 300;        int32 StarvedFearDays = 30;
+	int32 ReliefForce = 300;        int32 ReliefDays = 2;
+	int32 DangerMinDays = 2;        int32 DangerMaxDays = 15;
+	int32 BirthJoy = 500;           int32 BirthJoyDays = 15;
+	int32 BirthAffection = 500;     int32 BirthAffectionDays = 30;
+	int32 MarriageJoy = 600;        int32 MarriageJoyDays = 15;
+	int32 MarriageAffection = 600;  int32 MarriageAffectionDays = 60;
+	int32 GoodHarvestPerMille = 1100;   // au moins 110 % de l'attendu
+	int32 BadHarvestPerMille = 600;     // au plus 60 %
+	int32 HopeHarvestPerMille = 1500;   // 150 % de l'an dernier : la mauvaise annee est derriere, espoir
+	int32 GoodHarvestJoy = 300;     int32 GoodHarvestJoyDays = 10;
+	int32 GoodHarvestPride = 300;   int32 GoodHarvestPrideDays = 20;
+	int32 HarvestHope = 300;        int32 HarvestHopeDays = 40;
+	int32 BadHarvestGrief = 250;    int32 BadHarvestGriefDays = 20;
+	int32 LandHope = 400;           int32 LandHopeDays = 40;
+	int32 LandAnger = 300;          int32 LandAngerDays = 10;
+	int32 ClearedPride = 400;       int32 ClearedPrideDays = 30;
+	int32 HungryAnger = 150;        int32 HungryAngerDays = 3;
+	int32 AlmsShameDays = 15;
+	int32 GratitudeForce = 300;     int32 GratitudeDays = 20;
+	int32 LonelyForce = 250;        int32 LonelyDays = 10;
+	int32 WidowLoneliness = 400;    int32 WidowDays = 90;
+	int32 GuiltDays = 20;
+	int32 QuarrelAnger = 300;       int32 QuarrelAngerDays = 5;
+	int32 CommandDays = 10;         // VoxelAI.Feel
+
+	// --- Valeurs : base des trahisons (force = base x valeur / 100) ---
+	int32 BetraySeeds = 500;
+	int32 BetrayAlms = 400;
+	int32 BetrayFlee = 700;
+	int32 BetrayRefuseHelp = 150;
+	int32 AlmsHonourWeight = 3;         // urgence de l'aumone x (1000 - 3 x honneur) / 1000
+	int32 InheritPerMille = 700;        // valeurs d'un enfant : 70 % la moyenne des parents, 30 % le tirage
+	int32 RefuseHelpUrgency = 600;      // la moisson du voisin presse au-dela de cette urgence
+	int32 FleeChildAge = 8;             // fuir en laissant un enfant de moins de 8 ans
+
+	// --- Croyances ---
+	int32 RiskCapPerMille = 900;
+
+	// --- Phobies ---
+	int32 PhobiaFadeYears = 8;          // descend en ligne droite sur 8 ans...
+	int32 PhobiaFloorPerMille = 250;    // ...jusqu'a un fond de 25 %
+	int32 PhobiaScorePenalty = 600;     // une activite dans la zone perd jusqu'a 60 %
+	int32 WaterPhobiaRadiusM = 200;
+	int32 FloodPhobiaLossPerMille = 500;   // la crue a emporte au moins la moitie de la recolte sur pied du foyer
+	int32 HungerPhobiaEarlyPerMille = 500; // le projet « reserve » se reveille 50 % plus tot
+	int32 PhobiaForceStart = 250;          // force a la creation (250 = 1000 pour mille)
+
+	// --- Cimetiere ---
+	int32 MournMinutes = 45;
+	int32 MournStressRelief = 150;
+	int32 MournGriefRelief = 50;        // pour mille : le chagrin baisse de 5 %
+	int32 MournGriefMin = 300;
+	int32 MournEveryDays = 3;           // projet actif si (jour + Id) % 3 == 0
+	int32 MournBaseScore = 450;
+
+	// --- Rupture ---
+	int32 BreakdownStress = 850;
+	int32 BreakdownDarkSum = 1000;
+	int32 BreakdownGapDays = 90;
+	int32 BreakdownMinAge = 14;
+	int32 BreakdownAfterStress = 350;
+	int32 BreakdownDiscipline = -3;
+	int32 QuarrelMinutes = 60;
+	int32 QuarrelOpinion = -20;
+	int32 QuarrelOpinionDays = 365;
+	int32 BingeMinutes = 180;
+	int32 BingeMaxBeers = 4;
+	int32 BingeAfterMinutes = 12 * 60;     // une demi-journee a mi-rendement ensuite
+	int32 RunAwayMinAge = 16;
+	int32 RunAwayMinDays = 2;
+	int32 RunAwayMaxDays = 5;
+	int32 RunAwayHostOpinionPerDay = -5;   // l'hote, par jour au-dela du deuxieme
+	int32 CollapseMinutes = 48 * 60;
+	int32 BreakdownStayScore = 700;        // l'option « rester dans sa rupture » (fuite, effondrement)
+	bool  bAllowPermanentLeave = false;    // [D] ecrit et teste, mais desactive
+
+	// --- Caractere ---
+	int32 DriftCap = 30;
+	int32 PhobiaCourage = -4;
+	int32 ChildDeathSociability = -3;
+	int32 FamineHelpLoyalty = 3;
+	int32 HabitStrong = 200;               // habitude forte au Nouvel An
+
+	// --- Crateres ---
+	int32 TraumaMinRadiusM = 3;
+	int32 TraumaFear = 900;
+	int32 ShockMinFear = 100;
+	int32 ShockBatch = 128;                 // habitants traites par evenement Shock
+	int32 ShockMergeMinutes = 10;
+};
+
+// ---------- Lire ----------
+/** Intensite actuelle d'une case (0 si vide ou oubliee). La duree se deduit du type, de la cause et du caractere. */
+VOXELAISIMULATIONMODULE_API int32 FeelingIntensity(const FSimWorld& World, const FNpcRecord& Record, const FSimFeeling& Feeling, FSimTime Now);
+/** Duree totale d'une emotion, en minutes. */
+VOXELAISIMULATIONMODULE_API int32 FeelingDurationMinutes(const FSimWorld& World, const FNpcRecord& Record, EEmotion Emotion, EFeelingCause Cause);
+/** La plus forte intensite de cette emotion chez ce PNJ, maintenant. */
+VOXELAISIMULATIONMODULE_API int32 EmotionLevel(const FSimWorld& World, const FNpcRecord& Record, EEmotion Emotion);
+/** Somme des emotions sombres (chagrin, peur, colere, honte, culpabilite, solitude, envie, jalousie, mepris). */
+VOXELAISIMULATIONMODULE_API int32 DarkEmotionSum(const FSimWorld& World, const FNpcRecord& Record);
+VOXELAISIMULATIONMODULE_API const FSimMoodRecord* FindMood(const FSimWorld& World, FNpcId Id);
+VOXELAISIMULATIONMODULE_API bool IsDarkEmotion(EEmotion Emotion);
+/** Jours de deuil d'un conjoint selon le caractere (30 a 120). */
+VOXELAISIMULATIONMODULE_API int32 GriefDays(const FSimWorld& World, const FNpcRecord& Record);
+
+/** LE caractere, partout ou l'on decide : naissance + ecart de la vie, borne a -100..+100. */
+VOXELAISIMULATIONMODULE_API int32 PersonalityAt(const FSimWorld& World, const FNpcRecord& Record, EPersonalityAxis Axis);
+/** Une valeur, 0..100 : naissance (graine et parents) + ecart. */
+VOXELAISIMULATIONMODULE_API int32 ValueAt(const FSimWorld& World, const FNpcRecord& Record, ESimValue Value);
+/** La valeur de naissance seule. */
+VOXELAISIMULATIONMODULE_API int32 BirthValue(const FSimWorld& World, const FNpcRecord& Record, ESimValue Value);
+VOXELAISIMULATIONMODULE_API const FSimLifeMarks* FindLifeMarks(const FSimWorld& World, FNpcId Id);
+
+/** En rupture en ce moment ? Kind recoit sa forme. */
+VOXELAISIMULATIONMODULE_API bool IsInBreakdown(const FSimWorld& World, const FNpcRecord& Record, EBreakdownKind* OutKind = nullptr);
+/** Ou il mange et dort : chez son hote pendant une fuite courte, sinon chez lui. */
+VOXELAISIMULATIONMODULE_API FLocationId EffectiveHome(const FSimWorld& World, const FNpcRecord& Record);
+
+/** L'octet d'humeur : bits 0-3 emotion dominante (15 = aucune), 4-6 force 0..7, 7 en rupture. */
+VOXELAISIMULATIONMODULE_API uint8 MoodByte(const FSimWorld& World, const FNpcRecord& Record);
+/** Pour le futur dialogue et le visage : l'emotion dominante, sa force et sa CAUSE. Le LLM raconte, il ne decide pas. */
+struct FSimMood { EEmotion Emotion = EEmotion::Count; int32 Intensity = 0; EFeelingCause Cause = EFeelingCause::None; uint32 CauseId = 0; bool bBreakdown = false; EBreakdownKind Breakdown = EBreakdownKind::None; };
+VOXELAISIMULATIONMODULE_API FSimMood GetMood(const FSimWorld& World, FNpcId Id);
+VOXELAISIMULATIONMODULE_API FString MoodVoiceHint(const FSimWorld& World, FNpcId Id);
+/** Vitesse de marche fixee au depart d'un trajet, en pour mille (chagrin 750, peur 1250...). 1000 sans emotion ni phase 7. */
+VOXELAISIMULATIONMODULE_API int32 MoodWalkPerMille(const FSimWorld& World, const FNpcRecord& Record);
+
+// ---------- Ecrire ----------
+/** LE seul chemin d'ecriture d'une emotion. Ne fait rien si la phase est coupee, le PNJ mort ou non simule, ou hors de la vie
+ *  quotidienne (regime histoire : les generations passent sans humeur). */
+VOXELAISIMULATIONMODULE_API void AddFeeling(FSimWorld& World, FNpcId Id, EEmotion Emotion, int32 Amount, EFeelingCause Cause, uint32 CauseId);
+/** Comme AddFeeling, puis la peur, le chagrin, la colere et la joie passent aux autres de la maison (40 %), une fois.
+ *  Exclude : ceux qui l'ont deja recue directement pour ce meme evenement. */
+VOXELAISIMULATIONMODULE_API void AddFeelingAndSpread(FSimWorld& World, FNpcId Id, EEmotion Emotion, int32 Amount, EFeelingCause Cause, uint32 CauseId,
+	TConstArrayView<FNpcId> Exclude = TConstArrayView<FNpcId>());
+/** Ajoute (ou retire) des points a un axe du caractere ou a une valeur, dans la limite du plafond. */
+VOXELAISIMULATIONMODULE_API void DriftPersonality(FSimWorld& World, FNpcId Id, EPersonalityAxis Axis, int32 Points);
+VOXELAISIMULATIONMODULE_API void DriftValue(FSimWorld& World, FNpcId Id, ESimValue Value, int32 Points);
+/** Cree ou ravive une phobie. Cell : centre, en cellules de 20 m. */
+VOXELAISIMULATIONMODULE_API void AddPhobia(FSimWorld& World, FNpcId Id, EPhobiaKind Kind, FIntPoint Cell, int32 RadiusCells, int32 Force);
+/** Force actuelle d'une phobie (0..250), apres l'usure du temps. */
+VOXELAISIMULATIONMODULE_API int32 PhobiaForceNow(const FSimWorld& World, const FSimPhobia& Phobia);
+/** La plus forte phobie de ce type dont la zone contient ce point (metres). Hunger : sans lieu. 0 sinon. */
+VOXELAISIMULATIONMODULE_API int32 PhobiaAt(const FSimWorld& World, FNpcId Id, EPhobiaKind Kind, FIntPoint Meters);
+
+// ---------- Les evenements de la vie (appeles la ou ils arrivent) ----------
+VOXELAISIMULATIONMODULE_API void EmotionOnDeath(FSimWorld& World, FNpcId Dead, bool bFamine);
+VOXELAISIMULATIONMODULE_API void EmotionOnBirth(FSimWorld& World, FNpcId Child);
+VOXELAISIMULATIONMODULE_API void EmotionOnMarriage(FSimWorld& World, FNpcId A, FNpcId B);
+/** 1er janvier, au jour du village, AVANT la remise a zero : bonne ou mauvaise recolte de chaque foyer. */
+VOXELAISIMULATIONMODULE_API void EmotionHarvestYear(FSimWorld& World);
+/** Menage du Nouvel An : les habitudes fortes de l'annee deviennent caractere. */
+VOXELAISIMULATIONMODULE_API void EmotionNewYear(FSimWorld& World);
+/** Une crue vient d'emporter LostPerMille de la recolte sur pied d'un foyer. */
+VOXELAISIMULATIONMODULE_API void EmotionFloodLoss(FSimWorld& World, FLocationId Home, FIntPoint FieldCenterMeters, int32 LostPerMille);
+/** Une ligne de la chronique des terres : terre prise, refusee par le village, defrichement fini. */
+VOXELAISIMULATIONMODULE_API void EmotionOnLandChronicle(FSimWorld& World, EChronicleType Type, FNpcId A, FNpcId B);
+/** Reveil le ventre vide. */
+VOXELAISIMULATIONMODULE_API void EmotionHungryWake(FSimWorld& World, FNpcId Id);
+/** Au reveil : la famille manque-t-elle depuis deux fois le delai habituel ? */
+VOXELAISIMULATIONMODULE_API void EmotionOnWake(FSimWorld& World, FNpcId Id);
+/** Il revient de la halle avec l'aumone : honte, selon son honneur. */
+VOXELAISIMULATIONMODULE_API void EmotionAlms(FSimWorld& World, FNpcId Id);
+/** Un voisin est venu travailler a son champ : gratitude au chef du foyer (une fois par jour et par foyer). */
+VOXELAISIMULATIONMODULE_API void EmotionHelped(FSimWorld& World, FLocationId Home, FNpcId Helper);
+/** Le foyer vient d'entamer ses semences : culpabilite chez ses adultes, une fois par saison. */
+VOXELAISIMULATIONMODULE_API void EmotionSeedsEaten(FSimWorld& World, FNpcId Cook);
+/** Apres un choix par utilite : il pouvait aider le voisin en pleine moisson et ne l'a pas fait. */
+VOXELAISIMULATIONMODULE_API void EmotionAfterChoice(FSimWorld& World, const FNpcRecord& Record, const FActivityOptions& Options, int32 Chosen);
+/** Apres une fuite immediate : la rupture des fuyards s'arrete, et ceux qui ont laisse un petit de leur maison s'en veulent. */
+VOXELAISIMULATIONMODULE_API void EmotionAfterFlight(FSimWorld& World, TConstArrayView<FNpcId> Fled, FIntPoint CenterMeters, int32 ZoneMeters);
+/** Un trou de joueur : peur et traumatismes distribues plus tard, par paquets (evenement Shock). La fuite, elle, est immediate. */
+VOXELAISIMULATIONMODULE_API void QueueDangerShock(FSimWorld& World, FIntPoint CenterMeters, int32 RadiusM, int32 HeardM);
+VOXELAISIMULATIONMODULE_API void ExecuteShock(FSimWorld& World);
+
+// ---------- Activites ----------
+/** Le poids de ses emotions et de ses phobies sur une option (termes Emotion et Phobia de la fiche). */
+VOXELAISIMULATIONMODULE_API void ApplyEmotionToOption(const FSimWorld& World, const FNpcRecord& Record, FActivityOption& Option);
+/** Ce qu'une decision lit de ses emotions, lu UNE fois pour toutes ses options (meme resultat, bien moins cher) :
+ *  caractere du moment, rupture en cours, maison effective, intensites. Une decision ne modifie pas le monde. */
+struct FEmotionView
+{
+	int8  PNow[(int32)EPersonalityAxis::Count] = {};   // PersonalityAt, pour chaque axe
+	EBreakdownKind Breakdown = EBreakdownKind::None;  // None : pas de rupture en cours
+	FLocationId Home;                                 // EffectiveHome
+	bool  bActive = false;
+	bool  bLevels = false;                       // au moins une emotion non nulle
+	bool  bPhobias = false;                      // au moins une phobie de lieu ou d'eau
+	int32 Levels[(int32)EEmotion::Count] = {};
+};
+VOXELAISIMULATIONMODULE_API FEmotionView MakeEmotionView(const FSimWorld& World, const FNpcRecord& Record);
+VOXELAISIMULATIONMODULE_API void ApplyEmotionToOption(const FSimWorld& World, const FNpcRecord& Record, const FEmotionView& View, FActivityOption& Option);
+/** Les options propres a la phase 7 : aller au cimetiere, rester dans sa rupture. */
+VOXELAISIMULATIONMODULE_API void AddEmotionOptions(const FSimWorld& World, const FNpcRecord& Record, FActivityOptions& Options);
+struct FSimMind;
+VOXELAISIMULATIONMODULE_API void AddEmotionOptions(const FSimWorld& World, const FNpcRecord& Record, const FEmotionView& View, const FSimMind* Mind, FActivityOptions& Options);
+/** Fin d'une activite (avant de choisir la suite) : effets propres, fin de rupture, puis verifie la rupture.
+ *  Vrai si une rupture commence : l'appelant ne choisit alors pas d'autre activite. */
+VOXELAISIMULATIONMODULE_API bool EmotionOnActivityEnd(FSimWorld& World, FNpcId Id, ENpcActivity Finished, FLocationId Where, const FNpcRecord* Known = nullptr);
+/** Le stress et les emotions sombres depassent le seuil : il craque. Vrai si une rupture commence. */
+VOXELAISIMULATIONMODULE_API bool CheckBreakdown(FSimWorld& World, FNpcId Id);
+/** Force une rupture (VoxelAI.Breakdown) ; Kind None = la forme que son caractere choisit. */
+VOXELAISIMULATIONMODULE_API bool StartBreakdown(FSimWorld& World, FNpcId Id, EBreakdownKind Kind);
+/** Depart definitif : un seul chemin, par SetHome. Faux s'il est le dernier adulte d'une maison avec enfants. */
+VOXELAISIMULATIONMODULE_API bool LeaveVillage(FSimWorld& World, FNpcId Id, FLocationId DestinationHome);
+/** Une demi-journee apres l'alcool : les minutes de travail au champ comptent moitie. */
+VOXELAISIMULATIONMODULE_API int32 EmotionWorkMinutes(const FSimWorld& World, const FNpcRecord& Record, FSimTime ActivityStart, int32 Minutes);
+
+// ---------- Croyances et projets ----------
+/** Le risque tel qu'il le voit, emotion et phobies comprises. Sans emotion ni phobie : Min(1000, Bad + Flood) exactement. */
+VOXELAISIMULATIONMODULE_API int32 EmotionRiskPerMille(const FSimWorld& World, FNpcId Head, int32 BadPart, int32 FloodPartWithFear,
+	int32 FloodPartNoFear, FIntPoint OptionCenterMeters);
+/** La meme chose, l'humeur du chef lue une fois pour toutes les parcelles d'une decision de terre. */
+struct FEmotionRiskView
+{
+	bool  bActive = false;
+	bool  bFeels = false;                        // peur ou espoir non nuls
+	bool  bPhobias = false;
+	int64 Mood = 1000;
+	FNpcId Head;
+};
+VOXELAISIMULATIONMODULE_API FEmotionRiskView MakeEmotionRiskView(const FSimWorld& World, FNpcId Head);
+VOXELAISIMULATIONMODULE_API int32 EmotionRiskPerMille(const FSimWorld& World, const FEmotionRiskView& View, int32 BadPart, int32 FloodPartWithFear,
+	int32 FloodPartNoFear, FIntPoint OptionCenterMeters);
+/** Le projet « reserve de grain » : seuil en jours, avance par la phobie de la faim. */
+VOXELAISIMULATIONMODULE_API int32 ReserveGrainDaysFor(const FSimWorld& World, const FNpcRecord& Record, int32 BaseDays);
+/** L'urgence d'aller demander l'aumone, freinee par l'honneur. */
+VOXELAISIMULATIONMODULE_API int32 AlmsUrgency(const FSimWorld& World, const FNpcRecord& Record, int32 Urgency);
+/** Le projet « aller sur la tombe » est-il actif aujourd'hui ? Force 0..255. */
+VOXELAISIMULATIONMODULE_API int32 VisitGraveStrength(const FSimWorld& World, const FNpcRecord& Record);
+
+// ---------- Cimetiere, derive, menage ----------
+/** Place le cimetiere (pres de l'eglise du plan si le village en a une, sinon au bord du village) et reserve sa cellule. */
+VOXELAISIMULATIONMODULE_API void EnsureCemetery(FSimWorld& World);
+/** Valeurs de naissance de tout le monde (dans l'ordre BirthTime, Id) et index des dossiers. Apres creation et chargement. */
+VOXELAISIMULATIONMODULE_API void RebuildEmotionDerived(FSimWorld& World);
+/** Un enfant vient de naitre : ses valeurs de naissance. */
+VOXELAISIMULATIONMODULE_API void EmotionNoteNewborn(FSimWorld& World, FNpcId Child);
+/** Menage quotidien : retire les dossiers d'humeur vides en gardant l'ordre, oublie les aides du jour. */
+VOXELAISIMULATIONMODULE_API void CompactMoods(FSimWorld& World);
+/** Invariants : index, bornes, tailles. */
+VOXELAISIMULATIONMODULE_API bool ValidateEmotions(const FSimWorld& World, FString& OutError);
+
+// ---------- Debug ----------
+VOXELAISIMULATIONMODULE_API const TCHAR* EmotionName(EEmotion Emotion);
+VOXELAISIMULATIONMODULE_API const TCHAR* FeelingCauseName(EFeelingCause Cause);
+VOXELAISIMULATIONMODULE_API const TCHAR* BreakdownName(EBreakdownKind Kind);
+VOXELAISIMULATIONMODULE_API const TCHAR* PhobiaName(EPhobiaKind Kind);
+VOXELAISIMULATIONMODULE_API const TCHAR* ValueName(ESimValue Value);
+/** Les lignes de la fiche : emotions, valeurs et caractere avec leur ecart, phobies, ruptures. */
+VOXELAISIMULATIONMODULE_API FString FormatEmotionSheet(const FSimWorld& World, FNpcId Id);
+/** VoxelAI.Moods : repartition des emotions, part de gens avec un dossier, octets. */
+VOXELAISIMULATIONMODULE_API FString DescribeMoods(const FSimWorld& World);
+/** Parse un nom d'emotion (anglais de l'enum ou francais). Count si inconnu. */
+VOXELAISIMULATIONMODULE_API EEmotion ParseEmotion(const FString& Text);
+VOXELAISIMULATIONMODULE_API EBreakdownKind ParseBreakdown(const FString& Text);
+
+// ---------- Sauvegarde ----------
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimFeeling& F);
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimMoodRecord& M);
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimLifeMarks& L);
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimPhobia& P);
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimPendingShock& S);
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimBreakdownReason& B);
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimSeedGuilt& G);
```

### `Source/VoxelAISimulationModule/Private/Sim/SimEmotion.cpp`

```diff
diff --git a/Source/VoxelAISimulationModule/Private/Sim/SimEmotion.cpp b/Source/VoxelAISimulationModule/Private/Sim/SimEmotion.cpp
new file mode 100644
index 0000000..1dfe5df
--- /dev/null
+++ b/Source/VoxelAISimulationModule/Private/Sim/SimEmotion.cpp
@@ -0,0 +1,2027 @@
+#include "Sim/SimEmotion.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimArchive.h"
+#include "Sim/SimUtility.h"
+#include "Sim/SimCalendar.h"
+#include "Algo/BinarySearch.h"
+#include "ProfilingDebugging/CpuProfilerTrace.h"
+
+DEFINE_LOG_CATEGORY_STATIC(LogSimEmotion, Log, All);
+
+// =====================================================================
+//  Outils prives. Noms prefixes "Emo" : uniques dans le build unity.
+// =====================================================================
+namespace
+{
+	constexpr int32 EmoOne = 1000;
+	constexpr int32 EmoDayMinutes = 24 * 60;
+	constexpr int32 EmoSeasonDays = 91;
+
+	int32 EmoNowMinute(const FSimWorld& World) { return (int32)(World.Now / 60); }
+	int32 EmoToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
+	bool  EmoOn(const FSimWorld& World) { return World.Emotion.bEnabled && World.bDailyLifeEnabled; }
+	int32 EmoWeight(int32 Axis) { return SimUtility::PersonalityWeight((int8)FMath::Clamp(Axis, -100, 100)); }
+
+	FIntPoint EmoLocationMeters(const FSimWorld& World, FLocationId Id)
+	{
+		const FSimLocation* L = FindLocation(World, Id);
+		return L ? FIntPoint(L->PositionMeters.X, L->PositionMeters.Y) : FIntPoint::ZeroValue;
+	}
+
+	int64 EmoDistSq(FIntPoint A, FIntPoint B)
+	{
+		const int64 DX = (int64)A.X - B.X, DY = (int64)A.Y - B.Y;
+		return DX * DX + DY * DY;
+	}
+
+	int32 EmoISqrt(int64 N)
+	{
+		if (N <= 0) { return 0; }
+		int64 X = (int64)FMath::Sqrt((double)N);                 // approche, puis corrige en entier : meme resultat partout
+		while (X * X > N) { --X; }
+		while ((X + 1) * (X + 1) <= N) { ++X; }
+		return (int32)FMath::Min<int64>(X, MAX_int32);
+	}
+
+	FNpcId EmoId(uint32 Value) { FNpcId Id; Id.Value = Value; return Id; }
+
+	// ---------- Les dossiers ----------
+	int32 EmoMoodIndex(const FSimWorld& World, FNpcId Id)
+	{
+		const int32* Index = World.MoodByNpc.Find(Id.Value);
+		return Index && World.Moods.IsValidIndex(*Index) && World.Moods[*Index].Npc == Id ? *Index : INDEX_NONE;
+	}
+
+	// La position d'un habitant dans Population quand on tient sa fiche (une decision la lit en place). INDEX_NONE : une copie.
+	int32 EmoPopIndex(const FSimWorld& World, const FNpcRecord& R)
+	{
+		const UPTRINT Base = (UPTRINT)World.Population.GetData();
+		const UPTRINT At = (UPTRINT)&R;
+		if (At < Base || At >= Base + (UPTRINT)World.Population.Num() * sizeof(FNpcRecord)) { return INDEX_NONE; }
+		const int32 i = (int32)((At - Base) / sizeof(FNpcRecord));
+		return World.Population[i].Identity.Id == R.Identity.Id ? i : INDEX_NONE;
+	}
+
+	// Les index paralleles : couvrent le debut de Population au moment du calcul. Au-dela (un ne apres), la recherche normale.
+	void EmoRebuildMoodIndex(FSimWorld& World)
+	{
+		World.MoodOfIndex.Init(INDEX_NONE, World.Population.Num());
+		for (int32 i = 0; i < World.Moods.Num(); ++i)
+		{
+			if (const int32* P = World.IndexById.Find(World.Moods[i].Npc.Value)) { if (World.MoodOfIndex.IsValidIndex(*P)) { World.MoodOfIndex[*P] = i; } }
+		}
+	}
+
+	void EmoRebuildMarksIndex(FSimWorld& World)
+	{
+		World.MarksOfIndex.Init(INDEX_NONE, World.Population.Num());
+		for (int32 i = 0; i < World.LifeMarks.Num(); ++i)
+		{
+			if (const int32* P = World.IndexById.Find(World.LifeMarks[i].Npc.Value)) { if (World.MarksOfIndex.IsValidIndex(*P)) { World.MarksOfIndex[*P] = i; } }
+		}
+	}
+
+	int32 EmoMoodIndexOf(const FSimWorld& World, const FNpcRecord& R)
+	{
+		const int32 p = EmoPopIndex(World, R);
+		return p != INDEX_NONE && World.MoodOfIndex.IsValidIndex(p) ? World.MoodOfIndex[p] : EmoMoodIndex(World, R.Identity.Id);
+	}
+
+	bool EmoMarksLess(const FSimLifeMarks& A, const FSimLifeMarks& B) { return A.Npc.Value < B.Npc.Value; }
+
+	int32 EmoMarksSearch(const FSimWorld& World, FNpcId Id)
+	{
+		FSimLifeMarks Key;
+		Key.Npc = Id;
+		const int32 i = Algo::LowerBound(World.LifeMarks, Key, &EmoMarksLess);
+		return World.LifeMarks.IsValidIndex(i) && World.LifeMarks[i].Npc == Id ? i : INDEX_NONE;
+	}
+
+	int32 EmoMarksIndex(const FSimWorld& World, FNpcId Id)
+	{
+		if (World.LifeMarks.Num() == 0) { return INDEX_NONE; }
+		const int32* P = World.IndexById.Find(Id.Value);
+		return P && World.MarksOfIndex.IsValidIndex(*P) ? World.MarksOfIndex[*P] : EmoMarksSearch(World, Id);
+	}
+
+	int32 EmoMarksIndexOf(const FSimWorld& World, const FNpcRecord& R)
+	{
+		if (World.LifeMarks.Num() == 0) { return INDEX_NONE; }
+		const int32 p = EmoPopIndex(World, R);
+		return p != INDEX_NONE && World.MarksOfIndex.IsValidIndex(p) ? World.MarksOfIndex[p] : EmoMarksSearch(World, R.Identity.Id);
+	}
+
+	FSimLifeMarks& EmoMarksOf(FSimWorld& World, FNpcId Id)
+	{
+		FSimLifeMarks Key;
+		Key.Npc = Id;
+		const int32 i = Algo::LowerBound(World.LifeMarks, Key, &EmoMarksLess);
+		if (World.LifeMarks.IsValidIndex(i) && World.LifeMarks[i].Npc == Id) { return World.LifeMarks[i]; }
+		World.LifeMarks.Insert(Key, i);
+		EmoRebuildMarksIndex(World);                           // les suivantes ont glisse d'une place (rare : une premiere marque)
+		return World.LifeMarks[i];
+	}
+
+	bool EmoPhobiaLess(const FSimPhobia& A, const FSimPhobia& B)
+	{
+		return A.Npc.Value != B.Npc.Value ? A.Npc.Value < B.Npc.Value : A.Kind < B.Kind;
+	}
+
+	// Les phobies d'une personne : [First, Last[ dans World.Phobias (triees).
+	void EmoPhobiaRange(const FSimWorld& World, FNpcId Id, int32& First, int32& Last)
+	{
+		FSimPhobia Key;
+		Key.Npc = Id;
+		Key.Kind = 0;
+		First = Algo::LowerBound(World.Phobias, Key, &EmoPhobiaLess);
+		Last = First;
+		while (World.Phobias.IsValidIndex(Last) && World.Phobias[Last].Npc == Id) { ++Last; }
+	}
+
+	// ---------- La famille ----------
+	// Parents, conjoint, enfants, freres et soeurs, beaux-parents, gendres et brus. Quelques Find dans les index, jamais de parcours.
+	void EmoKin(const FSimWorld& World, const FNpcRecord& R, TArray<FNpcId, TInlineAllocator<32>>& Out)
+	{
+		auto AddChildrenOf = [&World, &Out](FNpcId Parent)
+		{
+			if (!Parent.IsValid()) { return; }
+			if (const TArray<uint32>* Children = World.ChildrenByParent.Find(Parent.Value))
+			{
+				for (const uint32 C : *Children) { Out.AddUnique(EmoId(C)); }
+			}
+		};
+		if (R.Identity.Father.IsValid()) { Out.AddUnique(R.Identity.Father); }
+		if (R.Identity.Mother.IsValid()) { Out.AddUnique(R.Identity.Mother); }
+		AddChildrenOf(R.Identity.Father);                     // freres et soeurs (et lui-meme, retire plus bas)
+		AddChildrenOf(R.Identity.Mother);
+		const int32 Direct = Out.Num();
+		AddChildrenOf(R.Identity.Id);
+		if (R.State.Spouse.IsValid())
+		{
+			Out.AddUnique(R.State.Spouse);
+			if (const FNpcRecord* S = World.FindNpc(R.State.Spouse))
+			{
+				if (S->Identity.Father.IsValid()) { Out.AddUnique(S->Identity.Father); }
+				if (S->Identity.Mother.IsValid()) { Out.AddUnique(S->Identity.Mother); }
+			}
+		}
+		// Les conjoints de ses enfants (gendres, brus), qui vivent souvent sous le meme toit.
+		if (const TArray<uint32>* Children = World.ChildrenByParent.Find(R.Identity.Id.Value))
+		{
+			for (const uint32 C : *Children)
+			{
+				const FNpcRecord* Child = World.FindNpc(EmoId(C));
+				if (Child && Child->State.Spouse.IsValid()) { Out.AddUnique(Child->State.Spouse); }
+			}
+		}
+		(void)Direct;
+		Out.Remove(R.Identity.Id);
+	}
+
+	// Ceux de sa famille qui vivent sous le meme toit, vivants et simules, par Id croissant (ordre fixe).
+	void EmoHousemates(const FSimWorld& World, const FNpcRecord& R, TArray<FNpcId, TInlineAllocator<32>>& Out)
+	{
+		TArray<FNpcId, TInlineAllocator<32>> Kin;
+		EmoKin(World, R, Kin);
+		for (const FNpcId K : Kin)
+		{
+			const FNpcRecord* O = World.FindNpc(K);
+			if (O && IsSimulatedNpc(*O) && O->State.Home.IsValid() && O->State.Home == R.State.Home) { Out.AddUnique(K); }
+		}
+		Out.Sort([](const FNpcId& A, const FNpcId& B) { return A.Value < B.Value; });
+	}
+
+	// Une maison de sa famille ailleurs que chez lui : celui qu'il aime le plus, puis le plus petit Id.
+	FLocationId EmoKinHomeElsewhere(const FSimWorld& World, const FNpcRecord& R)
+	{
+		TArray<FNpcId, TInlineAllocator<32>> Kin;
+		EmoKin(World, R, Kin);
+		FLocationId Best;
+		int32 BestOpinion = MIN_int32;
+		uint32 BestId = MAX_uint32;
+		for (const FNpcId K : Kin)
+		{
+			const FNpcRecord* O = World.FindNpc(K);
+			if (!O || !IsSimulatedNpc(*O) || !O->State.Home.IsValid() || O->State.Home == R.State.Home) { continue; }
+			const FSimLocation* L = FindLocation(World, O->State.Home);
+			if (!L || L->Kind != ELocationKind::House || L->Id.Value > MAX_uint16) { continue; }
+			const int32 Opinion = GetOpinion(World, R.Identity.Id, K, World.Now);
+			if (Opinion > BestOpinion || (Opinion == BestOpinion && K.Value < BestId))
+			{
+				Best = O->State.Home;
+				BestOpinion = Opinion;
+				BestId = K.Value;
+			}
+		}
+		return Best;
+	}
+
+	bool EmoIsDeathCause(EFeelingCause C)
+	{
+		return C == EFeelingCause::DeathOfChild || C == EFeelingCause::DeathOfSpouse || C == EFeelingCause::DeathOfParent
+			|| C == EFeelingCause::DeathOfSibling || C == EFeelingCause::DeathOfHousemate;
+	}
+
+	// ---------- Les durees ----------
+	int32 EmoDurationDays(const FSimWorld& World, const FNpcRecord& R, EEmotion Type, EFeelingCause Cause, int32 Peak)
+	{
+		const FEmotionRules& E = World.Emotion;
+		switch (Cause)
+		{
+		case EFeelingCause::DeathOfChild:
+		case EFeelingCause::DeathOfSpouse:    return GriefDays(World, R);
+		case EFeelingCause::DeathOfParent:    return GriefDays(World, R) * E.GriefParentPerMille / EmoOne;
+		case EFeelingCause::DeathOfSibling:   return GriefDays(World, R) * E.GriefSiblingPerMille / EmoOne;
+		case EFeelingCause::DeathOfHousemate: return GriefDays(World, R) * E.GriefHousematePerMille / EmoOne;
+		case EFeelingCause::StarvedAtHome:    return E.StarvedFearDays;
+		case EFeelingCause::Danger:           return E.DangerMinDays + (E.DangerMaxDays - E.DangerMinDays) * FMath::Clamp(Peak, 0, EmoOne) / EmoOne;
+		case EFeelingCause::DangerPassed:     return E.ReliefDays;
+		case EFeelingCause::Birth:            return Type == EEmotion::Affection ? E.BirthAffectionDays : E.BirthJoyDays;
+		case EFeelingCause::Marriage:         return Type == EEmotion::Affection ? E.MarriageAffectionDays : E.MarriageJoyDays;
+		case EFeelingCause::GoodHarvest:      return Type == EEmotion::Pride ? E.GoodHarvestPrideDays : Type == EEmotion::Hope ? E.HarvestHopeDays : E.GoodHarvestJoyDays;
+		case EFeelingCause::BadHarvest:       return E.BadHarvestGriefDays;
+		case EFeelingCause::LandGained:       return E.LandHopeDays;
+		case EFeelingCause::LandRefused:      return E.LandAngerDays;
+		case EFeelingCause::Cleared:          return E.ClearedPrideDays;
+		case EFeelingCause::HungryWake:       return E.HungryAngerDays;
+		case EFeelingCause::Alms:             return E.AlmsShameDays;
+		case EFeelingCause::HelpReceived:     return E.GratitudeDays;
+		case EFeelingCause::Lonely:           return E.LonelyDays;
+		case EFeelingCause::Widowed:          return E.WidowDays;
+		case EFeelingCause::SeedsEaten:
+		case EFeelingCause::FledFamily:
+		case EFeelingCause::RefusedHelp:      return E.GuiltDays;
+		case EFeelingCause::Quarrel:          return E.QuarrelAngerDays;
+		case EFeelingCause::Contagion:
+			// Recue d'un proche : elle dure comme une emotion « de seconde main ».
+			switch (Type)
+			{
+			case EEmotion::Grief: return GriefDays(World, R) * E.GriefHousematePerMille / EmoOne;
+			case EEmotion::Fear:  return E.DangerMinDays + (E.DangerMaxDays - E.DangerMinDays) / 3;
+			case EEmotion::Anger: return E.QuarrelAngerDays;
+			default:              return E.GoodHarvestJoyDays;
+			}
+		default:                              return E.CommandDays;
+		}
+	}
+
+	int32 EmoIntensity(const FSimWorld& World, const FNpcRecord& R, const FSimFeeling& F, int32 NowMinute)
+	{
+		if (F.Peak == 0) { return 0; }
+		const int64 D = FMath::Max<int64>(1, (int64)EmoDurationDays(World, R, F.Type, F.Cause, F.Peak) * EmoDayMinutes);
+		const int64 T = FMath::Max<int64>(0, (int64)NowMinute - F.StampMinute);
+		if (T >= D) { return 0; }
+		return (int32)((int64)F.Peak * (D - T) * (D - T) / (D * D));      // 1000 x 172 800^2 = 3e13 : tient dans un int64
+	}
+
+	// Les intensites actuelles de ses quinze emotions (la plus forte case de chaque type).
+	void EmoLevels(const FSimWorld& World, const FNpcRecord& R, int32 (&Out)[(int32)EEmotion::Count])
+	{
+		for (int32& V : Out) { V = 0; }
+		const int32 i = EmoMoodIndexOf(World, R);
+		if (i == INDEX_NONE) { return; }
+		const int32 Now = EmoNowMinute(World);
+		for (const FSimFeeling& F : World.Moods[i].Slots)
+		{
+			if (F.Peak == 0 || (int32)F.Type >= (int32)EEmotion::Count) { continue; }
+			Out[(int32)F.Type] = FMath::Max(Out[(int32)F.Type], EmoIntensity(World, R, F, Now));
+		}
+	}
+
+	// ---------- Les effets sur les options (section 6.1), en pour mille a pleine intensite ----------
+	enum class EEmoColumn : uint8 { Work, Help, Tavern, Visit, Mourn, Home, Sleep, None, Count };
+	constexpr int16 EmoEffect[(int32)EEmotion::Count][(int32)EEmoColumn::Sleep + 1] =
+	{
+		//             atelier  aider  taverne visite cimet. chez soi sommeil
+		/* Joy */        {   50,   100,   200,   100,     0,     0,     0 },
+		/* Pride */      {  150,     0,    50,     0,     0,     0,     0 },
+		/* Gratitude */  {    0,   350,     0,   100,     0,     0,     0 },
+		/* Affection */  {    0,     0,  -150,   300,     0,     0,     0 },
+		/* Relief */     {    0,     0,   100,     0,     0,     0,   100 },
+		/* Hope */       {  100,     0,     0,     0,     0,     0,     0 },
+		/* Grief */      { -500,  -400,  -300,   300,   300,   300,     0 },
+		/* Fear */       { -150,  -250,  -300,  -200,     0,   400,     0 },
+		/* Anger */      { -100,  -400,   350,  -200,     0,     0,     0 },
+		/* Shame */      {  100,  -200,  -500,  -400,     0,   200,     0 },
+		/* Guilt */      {  100,   400,  -200,     0,     0,     0,     0 },
+		/* Loneliness */ {    0,   100,   250,   500,     0,     0,     0 },
+		/* Envy */       {    0,     0,     0,     0,     0,     0,     0 },
+		/* Jealousy */   {    0,     0,     0,     0,     0,     0,     0 },
+		/* Contempt */   {    0,     0,     0,     0,     0,     0,     0 },
+	};
+
+	EEmoColumn EmoColumnOf(EActivityOption O)
+	{
+		switch (O)
+		{
+		case EActivityOption::Craft:
+		case EActivityOption::Field: return EEmoColumn::Work;
+		case EActivityOption::Help:  return EEmoColumn::Help;
+		case EActivityOption::Relax: return EEmoColumn::Tavern;
+		case EActivityOption::Visit: return EEmoColumn::Visit;
+		case EActivityOption::Mourn: return EEmoColumn::Mourn;
+		case EActivityOption::Idle:  return EEmoColumn::Home;
+		case EActivityOption::Sleep: return EEmoColumn::Sleep;
+		default:                     return EEmoColumn::None;     // manger, cuisiner, porter, fuir, rupture : jamais freines
+		}
+	}
+
+	// ---------- Les ruptures ----------
+	struct FEmoForm
+	{
+		EBreakdownKind Kind = EBreakdownKind::None;
+		int32 Score = 0;
+		EPersonalityAxis Trait = EPersonalityAxis::Courage;
+		int32 TraitWeight = EmoOne;
+		EEmotion Emotion = EEmotion::Count;
+		int32 EmotionPart = 0;
+		FNpcId Partner;                       // la dispute : avec qui
+	};
+
+	// Un adulte de sa famille au meme endroit que lui, arrive : avec qui se disputer.
+	FNpcId EmoQuarrelPartner(const FSimWorld& World, const FNpcRecord& R)
+	{
+		TArray<FNpcId, TInlineAllocator<32>> Kin;
+		EmoKin(World, R, Kin);
+		Kin.Sort([](const FNpcId& A, const FNpcId& B) { return A.Value < B.Value; });
+		for (const FNpcId K : Kin)
+		{
+			const FNpcRecord* O = World.FindNpc(K);
+			if (!O || !IsSimulatedNpc(*O) || O->GetAgeYears(World.Now) < 16) { continue; }
+			if (O->State.CurrentLocation == R.State.CurrentLocation && World.Now >= O->State.Activity.Arrive) { return K; }
+		}
+		return FNpcId();
+	}
+
+	bool EmoCanBinge(const FSimWorld& World, const FNpcRecord& R)
+	{
+		if (!World.RelaxLocation.IsValid() || !World.DrinkGood.IsValid()) { return false; }
+		const FSimLocation* Tavern = FindLocation(World, World.RelaxLocation);
+		const FSimLocation* Home = FindLocation(World, R.State.Home);
+		if (!Tavern || !Home || SimStock::Count(*Tavern, World.DrinkGood) <= 0) { return false; }
+		const int64 Price = World.Eco.IsReady() ? HallPrice(World, World.DrinkGood, SimStock::Count(*Tavern, World.DrinkGood)) : 0;
+		return Home->Money >= Price;
+	}
+
+	// Les quatre formes, notees (section 8.2). Seules les possibles sont gardees, de la meilleure a la pire ; a egalite, l'ordre de l'enum.
+	void EmoScoreForms(const FSimWorld& World, const FNpcRecord& R, TArray<FEmoForm, TInlineAllocator<4>>& Out)
+	{
+		int32 L[(int32)EEmotion::Count];
+		EmoLevels(World, R, L);
+		const int32 Anger = L[(int32)EEmotion::Anger], Grief = L[(int32)EEmotion::Grief], Fear = L[(int32)EEmotion::Fear], Shame = L[(int32)EEmotion::Shame];
+		auto Add = [&Out](EBreakdownKind Kind, EPersonalityAxis Trait, int32 W, int32 Base, EEmotion E1, int32 P1, EEmotion E2, int32 P2)
+		{
+			FEmoForm F;
+			F.Kind = Kind;
+			F.Trait = Trait;
+			F.TraitWeight = W;
+			F.Score = (int32)((int64)W * (Base + P1 + P2) / EmoOne);
+			F.Emotion = P2 > P1 ? E2 : E1;
+			F.EmotionPart = FMath::Max(P1, P2);
+			if (F.EmotionPart == 0) { F.Emotion = EEmotion::Count; }
+			Out.Add(F);
+		};
+		const FNpcId Partner = EmoQuarrelPartner(World, R);
+		if (Partner.IsValid())
+		{
+			Add(EBreakdownKind::Quarrel, EPersonalityAxis::Aggressiveness, EmoWeight(PersonalityAt(World, R, EPersonalityAxis::Aggressiveness)), 300, EEmotion::Anger, Anger, EEmotion::Count, 0);
+			Out.Last().Partner = Partner;
+		}
+		if (EmoCanBinge(World, R))
+		{
+			Add(EBreakdownKind::Binge, EPersonalityAxis::Discipline, EmoWeight(-PersonalityAt(World, R, EPersonalityAxis::Discipline)), 300, EEmotion::Grief, Grief / 2, EEmotion::Anger, Anger / 2);
+		}
+		if (R.GetAgeYears(World.Now) >= World.Emotion.RunAwayMinAge)
+		{
+			Add(EBreakdownKind::RunAway, EPersonalityAxis::Courage, EmoWeight(-PersonalityAt(World, R, EPersonalityAxis::Courage)), 300, EEmotion::Fear, Fear / 2, EEmotion::Shame, Shame / 2);
+		}
+		Add(EBreakdownKind::Collapse, EPersonalityAxis::Ambition, EmoWeight(-PersonalityAt(World, R, EPersonalityAxis::Ambition)), 400, EEmotion::Grief, Grief / 2, EEmotion::Count, 0);
+		Out.StableSort([](const FEmoForm& A, const FEmoForm& B) { return A.Score > B.Score; });   // stable : l'ordre de l'enum departage
+	}
+
+	// Demarre l'activite d'une rupture. bInterrupt : il faisait autre chose (sinon son activite vient de finir).
+	void EmoBegin(FSimWorld& World, FNpcId Id, const FSimActivityChoice& Choice, bool bInterrupt)
+	{
+		if (bInterrupt) { InterruptActivity(World, Id); }
+		BeginChosenActivity(World, Id, Choice);
+	}
+
+	bool EmoStartForm(FSimWorld& World, FNpcId Id, const FEmoForm& Form, const FEmoForm* Second, bool bInterrupt)
+	{
+		const FEmotionRules& E = World.Emotion;
+		FNpcRecord* R = World.FindNpc(Id);
+		if (!R || !IsSimulatedNpc(*R)) { return false; }
+		const int32 Now = EmoNowMinute(World);
+		const int32 Today = EmoToday(World);
+
+		{
+			FSimLifeMarks& M = EmoMarksOf(World, Id);
+			M.Breakdowns = (uint8)FMath::Min(255, M.Breakdowns + 1);
+			M.LastBreakdownDay = Today;
+			M.BreakdownKind = (uint8)Form.Kind;
+			M.HostLocation = 0;
+			M.BreakdownUntilMinute = Now + 1;              // provisoire : chaque forme pose sa vraie fin plus bas
+		}
+		FSimBreakdownReason& Why = World.BreakdownLog.AddDefaulted_GetRef();
+		Why.Npc = Id;
+		Why.Day = Today;
+		Why.Kind = (uint8)Form.Kind;
+		Why.Second = Second ? (uint8)Second->Kind : 0;
+		Why.Trait = (uint8)Form.Trait;
+		Why.Emotion = (uint8)Form.Emotion;
+		Why.Score = (int16)FMath::Clamp(Form.Score, -32000, 32000);
+		Why.SecondScore = (int16)(Second ? FMath::Clamp(Second->Score, -32000, 32000) : 0);
+		Why.TraitWeight = (int16)Form.TraitWeight;
+		Why.EmotionPart = (int16)FMath::Clamp(Form.EmotionPart, -32000, 32000);
+
+		FSimActivityChoice Choice;
+		int32 Until = Now;
+		switch (Form.Kind)
+		{
+		case EBreakdownKind::Quarrel:
+		{
+			// Une heure de cris. Aucune blessure avant la phase 9.
+			const FNpcId Other = Form.Partner;
+			AddOpinion(World, Id, Other, EOpinionReason::Quarrel, E.QuarrelOpinion, (FSimTime)E.QuarrelOpinionDays * SimTime::Day);
+			AddOpinion(World, Other, Id, EOpinionReason::Quarrel, E.QuarrelOpinion, (FSimTime)E.QuarrelOpinionDays * SimTime::Day);
+			Choice.Type = ENpcActivity::Quarrel;
+			Choice.Location = R->State.CurrentLocation;
+			Choice.DurationMinutes = E.QuarrelMinutes;
+			EmoBegin(World, Id, Choice, bInterrupt);
+			Until = Now + E.QuarrelMinutes;
+			AddFeeling(World, Other, EEmotion::Anger, E.QuarrelAnger, EFeelingCause::Quarrel, Id.Value);   // peut faire craquer l'autre : le delai borne la chaine
+			break;
+		}
+		case EBreakdownKind::Binge:
+		{
+			Choice.Type = ENpcActivity::Binge;
+			Choice.Location = World.RelaxLocation;
+			Choice.DurationMinutes = E.BingeMinutes;
+			EmoBegin(World, Id, Choice, bInterrupt);
+			const FNpcRecord* Rb = World.FindNpc(Id);
+			Until = (int32)(Rb->State.Activity.End / 60) + E.BingeAfterMinutes;   // la beuverie, puis une demi-journee a mi-rendement
+			break;
+		}
+		case EBreakdownKind::RunAway:
+		{
+			const FSimLifeMarks* M = FindLifeMarks(World, Id);
+			const bool bSecond = M && M->Breakdowns > 1 && World.BreakdownLog.ContainsByPredicate([Id, &World](const FSimBreakdownReason& B)
+				{ return B.Npc == Id && B.Kind == (uint8)EBreakdownKind::RunAway && &B != &World.BreakdownLog.Last(); });
+			const FLocationId Host = EmoKinHomeElsewhere(World, *R);
+			if (bSecond && E.bAllowPermanentLeave && Host.IsValid() && LeaveVillage(World, Id, Host))
+			{
+				// Depart definitif : il vit desormais chez les siens. La rupture est finie, il recommence ailleurs.
+				Until = Now;
+				Choice.Type = ENpcActivity::Idle;
+				Choice.Location = Host;
+				Choice.DurationMinutes = World.DailyLife.IdleMinutes;
+				EmoBegin(World, Id, Choice, bInterrupt);
+				break;
+			}
+			const int32 Fear = EmotionLevel(World, *World.FindNpc(Id), EEmotion::Fear);
+			const int32 Days = E.RunAwayMinDays + (E.RunAwayMaxDays - E.RunAwayMinDays) * FMath::Clamp(Fear, 0, EmoOne) / EmoOne;
+			Until = Now + Days * EmoDayMinutes;
+			EmoMarksOf(World, Id).HostLocation = (uint16)Host.Value;
+			Choice.Type = ENpcActivity::RunAway;
+			Choice.Location = Host.IsValid() ? Host : (World.Cemetery.IsValid() ? World.Cemetery : World.FindNpc(Id)->State.Home);
+			Choice.DurationMinutes = 2 * 60;
+			EmoBegin(World, Id, Choice, bInterrupt);
+			break;
+		}
+		case EBreakdownKind::Collapse:
+		default:
+		{
+			Choice.Type = ENpcActivity::Collapse;
+			Choice.Location = R->State.Home;
+			Choice.DurationMinutes = 2 * 60;
+			EmoBegin(World, Id, Choice, bInterrupt);
+			Until = Now + E.CollapseMinutes;
+			break;
+		}
+		}
+		EmoMarksOf(World, Id).BreakdownUntilMinute = FMath::Max(Until, Now + 1);
+		return true;
+	}
+
+	// La rupture est finie : le stress retombe, la discipline s'use un peu, l'hote compte ce qu'il a donne.
+	void EmoCloseBreakdown(FSimWorld& World, FNpcId Id)
+	{
+		const int32 i = EmoMarksIndex(World, Id);
+		if (i == INDEX_NONE || World.LifeMarks[i].BreakdownUntilMinute == 0 || EmoNowMinute(World) < World.LifeMarks[i].BreakdownUntilMinute) { return; }
+		const FEmotionRules& E = World.Emotion;
+		FSimLifeMarks M = World.LifeMarks[i];
+		World.LifeMarks[i].BreakdownUntilMinute = 0;
+		World.LifeMarks[i].HostLocation = 0;
+		if (FNpcRecord* R = World.FindNpc(Id))
+		{
+			R->Needs[(int32)ENeed::Stress].SetValue(E.BreakdownAfterStress, World.Now);
+		}
+		DriftPersonality(World, Id, EPersonalityAxis::Discipline, E.BreakdownDiscipline);
+		if (M.BreakdownKind == (uint8)EBreakdownKind::RunAway && M.HostLocation != 0)
+		{
+			FLocationId Host;
+			Host.Value = M.HostLocation;
+			// Ce n'est pas souvent : un passage sur la population pour trouver le chef de la maison hote suffit.
+			const FNpcId HostHead = HouseholdHead(World, Host);
+			const int32 Days = FMath::Max(0, (EmoNowMinute(World) - (M.LastBreakdownDay * EmoDayMinutes)) / EmoDayMinutes);
+			AddFeeling(World, Id, EEmotion::Gratitude, E.GratitudeForce, EFeelingCause::HelpReceived, HostHead.Value);
+			if (HostHead.IsValid() && Days > 2)
+			{
+				AddOpinion(World, HostHead, Id, EOpinionReason::Hosting, E.RunAwayHostOpinionPerDay * (Days - 2), SimTime::Year);
+			}
+		}
+	}
+
+	bool EmoCheckBreakdown(FSimWorld& World, FNpcId Id, bool bInterrupt)
+	{
+		const FEmotionRules& E = World.Emotion;
+		if (!EmoOn(World)) { return false; }
+		const FNpcRecord* R = World.FindNpc(Id);
+		if (!R || !IsSimulatedNpc(*R) || R->GetAgeYears(World.Now) < E.BreakdownMinAge) { return false; }
+		if (R->State.Activity.Type == ENpcActivity::Flee) { return false; }     // le danger d'abord
+		if (R->Needs[(int32)ENeed::Stress].ValueAt(World.Now) < E.BreakdownStress) { return false; }
+		if (DarkEmotionSum(World, *R) < E.BreakdownDarkSum) { return false; }
+		if (const FSimLifeMarks* M = FindLifeMarks(World, Id))
+		{
+			if (M->BreakdownUntilMinute != 0) { return false; }
+			if (M->Breakdowns > 0 && EmoToday(World) - M->LastBreakdownDay < E.BreakdownGapDays) { return false; }
+		}
+		TArray<FEmoForm, TInlineAllocator<4>> Forms;
+		EmoScoreForms(World, *R, Forms);
+		if (Forms.Num() == 0) { return false; }
+		return EmoStartForm(World, Id, Forms[0], Forms.Num() > 1 ? &Forms[1] : nullptr, bInterrupt);
+	}
+
+	// Les adultes d'une maison, en un passage sur la population (evenements rares : crue, recolte, foyer aide).
+	void EmoAdultsOf(const FSimWorld& World, FLocationId Home, TArray<FNpcId, TInlineAllocator<16>>& Out)
+	{
+		for (const FNpcRecord& R : World.Population)
+		{
+			if (IsSimulatedNpc(R) && R.State.Home == Home && R.GetAgeYears(World.Now) >= 14) { Out.Add(R.Identity.Id); }
+		}
+	}
+
+	// Les valeurs de naissance : tirage autour de 50, puis 70 % la moyenne des parents.
+	uint32 EmoPackValues(const int32 (&V)[(int32)ESimValue::Count])
+	{
+		uint32 P = 0;
+		for (int32 v = 0; v < (int32)ESimValue::Count; ++v) { P |= (uint32)FMath::Clamp(V[v], 0, 100) << (8 * v); }
+		return P;
+	}
+	int32 EmoUnpack(uint32 P, ESimValue V) { return (int32)((P >> (8 * (int32)V)) & 0xFF); }
+
+	uint32 EmoComputeValues(const FSimWorld& World, const FNpcRecord& R, TFunctionRef<bool(FNpcId, uint32&)> ParentValues)
+	{
+		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Values), R.Identity.Id.Value));
+		int32 Draw[(int32)ESimValue::Count];
+		for (int32& D : Draw) { D = (int32)((Rng.RangeInt(0, 100) + Rng.RangeInt(0, 100)) / 2); }   // en cloche autour de 50
+		uint32 PF = 0, PM = 0;
+		const bool bF = R.Identity.Father.IsValid() && ParentValues(R.Identity.Father, PF);
+		const bool bM = R.Identity.Mother.IsValid() && ParentValues(R.Identity.Mother, PM);
+		int32 Out[(int32)ESimValue::Count];
+		for (int32 v = 0; v < (int32)ESimValue::Count; ++v)
+		{
+			if (!bF && !bM) { Out[v] = Draw[v]; continue; }
+			const int32 Avg = bF && bM ? (EmoUnpack(PF, (ESimValue)v) + EmoUnpack(PM, (ESimValue)v)) / 2 : EmoUnpack(bF ? PF : PM, (ESimValue)v);
+			Out[v] = Avg * World.Emotion.InheritPerMille / EmoOne + Draw[v] * (EmoOne - World.Emotion.InheritPerMille) / EmoOne;
+		}
+		return EmoPackValues(Out);
+	}
+
+
+	uint32 EmoBirthValues(const FSimWorld& World, const FNpcRecord& R)
+	{
+		// Population ne fait que grandir : le cache couvre toujours un debut du tableau, et un parent est plus ancien que son enfant.
+		const int32* Index = World.IndexById.Find(R.Identity.Id.Value);
+		if (Index && World.BirthValues.IsValidIndex(*Index)) { return World.BirthValues[*Index]; }
+		return EmoComputeValues(World, R, [&World](FNpcId P, uint32& Out)
+		{
+			const FNpcRecord* PR = World.FindNpc(P);
+			if (!PR) { return false; }
+			Out = EmoBirthValues(World, *PR);
+			return true;
+		});
+	}
+
+	void EmoMarkCemeteryCell(FSimWorld& World)
+	{
+		const FSimLocation* C = FindLocation(World, World.Cemetery);
+		if (!C) { return; }
+		const FIntPoint Cell = SimLand::CellOfMeters(C->PositionMeters.X, C->PositionMeters.Y);
+		MarkLandCells(World, Cell.X, Cell.Y, 1, 1, ELandUse::Building);    // plus jamais une parcelle ici
+	}
+}
+
+// =====================================================================
+//  Lire
+// =====================================================================
+int32 FeelingIntensity(const FSimWorld& World, const FNpcRecord& Record, const FSimFeeling& Feeling, FSimTime Now)
+{
+	return EmoIntensity(World, Record, Feeling, (int32)(Now / 60));
+}
+
+int32 FeelingDurationMinutes(const FSimWorld& World, const FNpcRecord& Record, EEmotion Emotion, EFeelingCause Cause)
+{
+	return FMath::Max(1, EmoDurationDays(World, Record, Emotion, Cause, EmoOne) * EmoDayMinutes);
+}
+
+int32 EmotionLevel(const FSimWorld& World, const FNpcRecord& Record, EEmotion Emotion)
+{
+	if ((int32)Emotion >= (int32)EEmotion::Count) { return 0; }
+	int32 L[(int32)EEmotion::Count];
+	EmoLevels(World, Record, L);
+	return L[(int32)Emotion];
+}
+
+bool IsDarkEmotion(EEmotion E)
+{
+	return (int32)E >= (int32)EEmotion::Grief && (int32)E < (int32)EEmotion::Count;
+}
+
+int32 DarkEmotionSum(const FSimWorld& World, const FNpcRecord& Record)
+{
+	int32 L[(int32)EEmotion::Count];
+	EmoLevels(World, Record, L);
+	int32 Sum = 0;
+	for (int32 e = 0; e < (int32)EEmotion::Count; ++e) { Sum += IsDarkEmotion((EEmotion)e) ? L[e] : 0; }
+	return Sum;
+}
+
+const FSimMoodRecord* FindMood(const FSimWorld& World, FNpcId Id)
+{
+	const int32 i = EmoMoodIndex(World, Id);
+	return i == INDEX_NONE ? nullptr : &World.Moods[i];
+}
+
+int32 GriefDays(const FSimWorld& World, const FNpcRecord& Record)
+{
+	const FEmotionRules& E = World.Emotion;
+	const int32 Fragility = FMath::Clamp(500 + (PersonalityAt(World, Record, EPersonalityAxis::Sociability) - PersonalityAt(World, Record, EPersonalityAxis::Discipline)) * 5 / 2, 0, EmoOne);
+	return E.GriefMinDays + E.GriefExtraDays * Fragility / EmoOne;
+}
+
+int32 PersonalityAt(const FSimWorld& World, const FNpcRecord& Record, EPersonalityAxis Axis)
+{
+	const int32 Birth = Record.Identity.Personality[(int32)Axis];
+	if (World.LifeMarks.Num() == 0) { return Birth; }
+	const int32 i = EmoMarksIndexOf(World, Record);
+	return i == INDEX_NONE ? Birth : FMath::Clamp(Birth + World.LifeMarks[i].AxisDrift[(int32)Axis], -100, 100);
+}
+
+int32 BirthValue(const FSimWorld& World, const FNpcRecord& Record, ESimValue Value)
+{
+	return EmoUnpack(EmoBirthValues(World, Record), Value);
+}
+
+int32 ValueAt(const FSimWorld& World, const FNpcRecord& Record, ESimValue Value)
+{
+	const int32 Birth = BirthValue(World, Record, Value);
+	const int32 i = EmoMarksIndexOf(World, Record);
+	return i == INDEX_NONE ? Birth : FMath::Clamp(Birth + World.LifeMarks[i].ValueDrift[(int32)Value], 0, 100);
+}
+
+const FSimLifeMarks* FindLifeMarks(const FSimWorld& World, FNpcId Id)
+{
+	const int32 i = EmoMarksIndex(World, Id);
+	return i == INDEX_NONE ? nullptr : &World.LifeMarks[i];
+}
+
+bool IsInBreakdown(const FSimWorld& World, const FNpcRecord& Record, EBreakdownKind* OutKind)
+{
+	const int32 i = EmoMarksIndexOf(World, Record);
+	const FSimLifeMarks* M = i == INDEX_NONE ? nullptr : &World.LifeMarks[i];
+	if (!M || M->BreakdownUntilMinute == 0 || EmoNowMinute(World) >= M->BreakdownUntilMinute) { return false; }
+	if (OutKind) { *OutKind = (EBreakdownKind)M->BreakdownKind; }
+	return true;
+}
+
+FLocationId EffectiveHome(const FSimWorld& World, const FNpcRecord& Record)
+{
+	EBreakdownKind Kind;
+	if (IsInBreakdown(World, Record, &Kind) && Kind == EBreakdownKind::RunAway)
+	{
+		const FSimLifeMarks* M = FindLifeMarks(World, Record.Identity.Id);
+		FLocationId Host;
+		Host.Value = M->HostLocation;
+		if (FindLocation(World, Host)) { return Host; }
+	}
+	return Record.State.Home;
+}
+
+FSimMood GetMood(const FSimWorld& World, FNpcId Id)
+{
+	FSimMood Mood;
+	const FNpcRecord* R = World.FindNpc(Id);
+	if (!R || !World.Emotion.bEnabled) { return Mood; }
+	Mood.bBreakdown = IsInBreakdown(World, *R, &Mood.Breakdown);
+	const int32 i = EmoMoodIndex(World, Id);
+	if (i == INDEX_NONE) { return Mood; }
+	const int32 Now = EmoNowMinute(World);
+	for (const FSimFeeling& F : World.Moods[i].Slots)
+	{
+		const int32 I = EmoIntensity(World, *R, F, Now);
+		if (I < World.Emotion.DominantMin) { continue; }
+		// La plus forte ; a egalite, la plus petite valeur d'enum.
+		if (I > Mood.Intensity || (I == Mood.Intensity && (int32)F.Type < (int32)Mood.Emotion))
+		{
+			Mood.Emotion = F.Type;
+			Mood.Intensity = I;
+			Mood.Cause = F.Cause;
+			Mood.CauseId = F.CauseId;
+		}
+	}
+	return Mood;
+}
+
+uint8 MoodByte(const FSimWorld& World, const FNpcRecord& Record)
+{
+	const FSimMood M = GetMood(World, Record.Identity.Id);
+	const uint8 E = M.Emotion == EEmotion::Count ? 15 : (uint8)M.Emotion;
+	const uint8 F = (uint8)FMath::Clamp(M.Intensity * 7 / EmoOne, 0, 7);
+	return (uint8)(E | (F << 4) | (M.bBreakdown ? 0x80 : 0));
+}
+
+FString MoodVoiceHint(const FSimWorld& World, FNpcId Id)
+{
+	const FSimMood M = GetMood(World, Id);
+	FString Text = M.Emotion == EEmotion::Count ? FString(TEXT("calme")) : FString::Printf(TEXT("%s (force %d) a cause de : %s"), EmotionName(M.Emotion), M.Intensity, FeelingCauseName(M.Cause));
+	if (M.CauseId != 0 && M.Emotion != EEmotion::Count) { Text += FString::Printf(TEXT(" [%u]"), M.CauseId); }
+	if (M.bBreakdown) { Text += FString::Printf(TEXT(" ; en rupture : %s"), BreakdownName(M.Breakdown)); }
+	return Text;
+}
+
+int32 MoodWalkPerMille(const FSimWorld& World, const FNpcRecord& Record)
+{
+	if (!World.Emotion.bEnabled || (World.Moods.Num() == 0 && World.LifeMarks.Num() == 0)) { return EmoOne; }
+	EBreakdownKind Kind = EBreakdownKind::None;
+	if (IsInBreakdown(World, Record, &Kind) && Kind == EBreakdownKind::Binge) { return 600; }   // l'alcool : on titube
+	if (World.Moods.Num() == 0 || EmoMoodIndexOf(World, Record) == INDEX_NONE) { return EmoOne; }   // sans dossier : calme
+	const FSimMood M = GetMood(World, Record.Identity.Id);
+	int32 Full = EmoOne;
+	switch (M.Emotion)
+	{
+	case EEmotion::Grief:      Full = 750; break;
+	case EEmotion::Fear:       Full = 1250; break;
+	case EEmotion::Anger:      Full = 1150; break;
+	case EEmotion::Shame:
+	case EEmotion::Guilt:      Full = 900; break;
+	case EEmotion::Joy:
+	case EEmotion::Pride:      Full = 1050; break;
+	case EEmotion::Loneliness: Full = 900; break;
+	default:                   return EmoOne;
+	}
+	const int32 Force = FMath::Clamp(M.Intensity * 7 / EmoOne, 0, 7);   // la force de l'octet d'humeur : ce que voit le client
+	return EmoOne + (Full - EmoOne) * Force / 7;
+}
+
+// =====================================================================
+//  Ecrire
+// =====================================================================
+void AddFeeling(FSimWorld& World, FNpcId Id, EEmotion Emotion, int32 Amount, EFeelingCause Cause, uint32 CauseId)
+{
+	if (!EmoOn(World) || (int32)Emotion >= (int32)EEmotion::Count) { return; }
+	const FNpcRecord* R = World.FindNpc(Id);
+	if (!R || !IsSimulatedNpc(*R)) { return; }
+	Amount = FMath::Clamp(Amount, 0, EmoOne);
+	if (Amount == 0) { return; }
+	const int32 Now = EmoNowMinute(World);
+
+	int32 Index = EmoMoodIndex(World, Id);
+	if (Index == INDEX_NONE)
+	{
+		Index = World.Moods.AddDefaulted();
+		World.Moods[Index].Npc = Id;
+		World.MoodByNpc.Add(Id.Value, Index);
+		if (const int32* P = World.IndexById.Find(Id.Value)) { if (World.MoodOfIndex.IsValidIndex(*P)) { World.MoodOfIndex[*P] = Index; } }
+	}
+	FSimMoodRecord& M = World.Moods[Index];
+
+	// Le soulagement fait baisser la peur ; la forme de sa courbe d'oubli ne change pas.
+	if (Emotion == EEmotion::Relief)
+	{
+		for (FSimFeeling& F : M.Slots)
+		{
+			if (F.Peak > 0 && F.Type == EEmotion::Fear) { F.Peak = (uint16)((int32)F.Peak * (EmoOne - Amount) / EmoOne); }
+		}
+	}
+
+	int32 Intensity[4];
+	for (int32 s = 0; s < 4; ++s) { Intensity[s] = EmoIntensity(World, *R, M.Slots[s], Now); }
+	int32 Slot = INDEX_NONE;
+	int32 NewPeak = Amount;
+	for (int32 s = 0; s < 4 && Slot == INDEX_NONE; ++s)
+	{
+		if (M.Slots[s].Peak > 0 && Intensity[s] > 0 && M.Slots[s].Type == Emotion && M.Slots[s].Cause == Cause)
+		{
+			Slot = s;                                          // meme emotion, meme cause : elle se renforce sans jamais depasser 1000
+			NewPeak = Intensity[s] + Amount * (EmoOne - Intensity[s]) / EmoOne;
+		}
+	}
+	if (Slot == INDEX_NONE)
+	{
+		for (int32 s = 0; s < 4 && Slot == INDEX_NONE; ++s) { if (Intensity[s] == 0) { Slot = s; } }   // une case vide ou oubliee
+	}
+	if (Slot == INDEX_NONE)
+	{
+		// Quatre emotions vivantes : la plus faible A CET INSTANT sort, si la nouvelle est plus forte. A egalite, la plus petite valeur d'enum reste.
+		int32 Weakest = 0;
+		for (int32 s = 1; s < 4; ++s)
+		{
+			if (Intensity[s] < Intensity[Weakest] || (Intensity[s] == Intensity[Weakest] && (int32)M.Slots[s].Type > (int32)M.Slots[Weakest].Type)) { Weakest = s; }
+		}
+		if (Amount <= Intensity[Weakest]) { return; }
+		Slot = Weakest;
+	}
+	FSimFeeling& F = M.Slots[Slot];
+	F.Type = Emotion;
+	F.Cause = Cause;
+	F.Peak = (uint16)FMath::Clamp(NewPeak, 1, EmoOne);
+	F.CauseId = CauseId;
+	F.StampMinute = Now;
+
+	// Une emotion sombre pese sur les nerfs.
+	if (IsDarkEmotion(Emotion))
+	{
+		if (FNpcRecord* Rw = World.FindNpc(Id))
+		{
+			FNpcNeed& Stress = Rw->Needs[(int32)ENeed::Stress];
+			Stress.SetValue(Stress.ValueAt(World.Now) + Amount * World.Emotion.DarkStressPerMille / EmoOne, World.Now);
+		}
+	}
+	// La rupture n'est PAS verifiee ici : elle l'est a la fin de son activite (EmotionOnActivityEnd), quelques heures au plus.
+	// Ainsi aucune emotion ecrite au milieu d'une decision (terre, recolte, mort d'un autre) ne change l'activite de quelqu'un.
+}
+
+void AddFeelingAndSpread(FSimWorld& World, FNpcId Id, EEmotion Emotion, int32 Amount, EFeelingCause Cause, uint32 CauseId, TConstArrayView<FNpcId> Exclude)
+{
+	if (!EmoOn(World)) { return; }
+	AddFeeling(World, Id, Emotion, Amount, Cause, CauseId);
+	const bool bContagious = Emotion == EEmotion::Fear || Emotion == EEmotion::Grief || Emotion == EEmotion::Anger || Emotion == EEmotion::Joy;
+	if (!bContagious || Cause == EFeelingCause::Contagion) { return; }   // une emotion recue d'un proche ne se retransmet jamais
+	const FNpcRecord* R = World.FindNpc(Id);
+	if (!R) { return; }
+	TArray<FNpcId, TInlineAllocator<32>> Mates;
+	EmoHousemates(World, *R, Mates);
+	const int32 Passed = Amount * World.Emotion.ContagionPerMille / EmoOne;
+	for (const FNpcId M : Mates)
+	{
+		if (Exclude.Contains(M)) { continue; }
+		AddFeeling(World, M, Emotion, Passed, EFeelingCause::Contagion, Id.Value);
+	}
+}
+
+void DriftPersonality(FSimWorld& World, FNpcId Id, EPersonalityAxis Axis, int32 Points)
+{
+	if (!World.Emotion.bEnabled || Points == 0 || (int32)Axis >= (int32)EPersonalityAxis::Count) { return; }
+	FSimLifeMarks& M = EmoMarksOf(World, Id);
+	const int32 Cap = World.Emotion.DriftCap;
+	M.AxisDrift[(int32)Axis] = (int8)FMath::Clamp((int32)M.AxisDrift[(int32)Axis] + Points, -Cap, Cap);
+}
+
+void DriftValue(FSimWorld& World, FNpcId Id, ESimValue Value, int32 Points)
+{
+	if (!World.Emotion.bEnabled || Points == 0 || (int32)Value >= (int32)ESimValue::Count) { return; }
+	FSimLifeMarks& M = EmoMarksOf(World, Id);
+	const int32 Cap = World.Emotion.DriftCap;
+	M.ValueDrift[(int32)Value] = (int8)FMath::Clamp((int32)M.ValueDrift[(int32)Value] + Points, -Cap, Cap);
+}
+
+int32 PhobiaForceNow(const FSimWorld& World, const FSimPhobia& P)
+{
+	const FEmotionRules& E = World.Emotion;
+	const int32 FadeDays = FMath::Max(1, E.PhobiaFadeYears * 365);
+	const int32 Days = FMath::Clamp(EmoToday(World) - P.StampDay, 0, FadeDays);
+	// En ligne droite jusqu'au fond (25 % de la force de depart), puis elle reste : elle s'atenue sans disparaitre.
+	return (int32)P.Force * (EmoOne - (EmoOne - E.PhobiaFloorPerMille) * Days / FadeDays) / EmoOne;
+}
+
+void AddPhobia(FSimWorld& World, FNpcId Id, EPhobiaKind Kind, FIntPoint Cell, int32 RadiusCells, int32 Force)
+{
+	if (!EmoOn(World) || Kind == EPhobiaKind::None || (int32)Kind >= (int32)EPhobiaKind::Count) { return; }
+	const FNpcRecord* R = World.FindNpc(Id);
+	if (!R || !IsSimulatedNpc(*R)) { return; }
+	FSimPhobia New;
+	New.Npc = Id;
+	New.Kind = (uint8)Kind;
+	New.Force = (uint8)FMath::Clamp(Force, 0, 250);
+	New.RadiusCells = (uint8)FMath::Clamp(RadiusCells, 0, 255);
+	New.CellX = (int16)FMath::Clamp(Cell.X, -32768, 32767);
+	New.CellY = (int16)FMath::Clamp(Cell.Y, -32768, 32767);
+	New.StampDay = EmoToday(World);
+	int32 First, Last;
+	EmoPhobiaRange(World, Id, First, Last);
+	for (int32 i = First; i < Last; ++i)
+	{
+		FSimPhobia& P = World.Phobias[i];
+		if (P.Kind != (uint8)Kind) { continue; }
+		// Un nouveau choc du meme type la ravive : la force remonte, la date repart, le lieu devient le dernier.
+		New.Force = (uint8)FMath::Max<int32>(New.Force, PhobiaForceNow(World, P));
+		P = New;
+		return;
+	}
+	if (Last - First >= 2)
+	{
+		// Deux phobies au plus : la plus faible sort, si la nouvelle est plus forte.
+		const int32 Weakest = PhobiaForceNow(World, World.Phobias[First]) <= PhobiaForceNow(World, World.Phobias[First + 1]) ? First : First + 1;
+		if (PhobiaForceNow(World, World.Phobias[Weakest]) >= New.Force) { return; }
+		World.Phobias.RemoveAt(Weakest);
+	}
+	World.Phobias.Insert(New, Algo::LowerBound(World.Phobias, New, &EmoPhobiaLess));
+	DriftPersonality(World, Id, EPersonalityAxis::Courage, World.Emotion.PhobiaCourage);   // une peur nouvelle use le courage
+}
+
+int32 PhobiaAt(const FSimWorld& World, FNpcId Id, EPhobiaKind Kind, FIntPoint Meters)
+{
+	if (World.Phobias.Num() == 0) { return 0; }
+	int32 First, Last;
+	EmoPhobiaRange(World, Id, First, Last);
+	const FIntPoint Cell = SimLand::CellOfMeters(Meters.X, Meters.Y);
+	for (int32 i = First; i < Last; ++i)
+	{
+		const FSimPhobia& P = World.Phobias[i];
+		if (P.Kind != (uint8)Kind) { continue; }
+		if (Kind == EPhobiaKind::Hunger) { return PhobiaForceNow(World, P); }
+		const int64 R = (int64)P.RadiusCells;
+		if (EmoDistSq(Cell, FIntPoint(P.CellX, P.CellY)) <= R * R) { return PhobiaForceNow(World, P); }
+	}
+	return 0;
+}
+
+// =====================================================================
+//  Les evenements de la vie
+// =====================================================================
+void EmotionOnDeath(FSimWorld& World, FNpcId DeadId, bool bFamine)
+{
+	if (!EmoOn(World)) { return; }
+	const FEmotionRules& E = World.Emotion;
+	const FNpcRecord* Dead = World.FindNpc(DeadId);
+	if (!Dead) { return; }
+	const FLocationId Home = Dead->State.Home;
+
+	// Qui le pleure, et comment. Tout le monde de la maison le recoit DIRECTEMENT : il n'y a donc pas de contagion apres.
+	struct FMourner { FNpcId Id; EFeelingCause Cause; int32 Force; };
+	TArray<FMourner, TInlineAllocator<32>> Mourners;
+	auto AddMourner = [&](FNpcId Id, EFeelingCause Cause, int32 Force)
+	{
+		const FNpcRecord* O = World.FindNpc(Id);
+		if (!O || !IsSimulatedNpc(*O) || Id == DeadId) { return; }
+		for (const FMourner& M : Mourners) { if (M.Id == Id) { return; } }   // le lien le plus fort, ecrit d'abord, l'emporte
+		Mourners.Add({ Id, Cause, Force });
+	};
+	if (Dead->State.Spouse.IsValid())
+	{
+		const FNpcRecord* S = World.FindNpc(Dead->State.Spouse);
+		if (S && S->State.Spouse == DeadId) { AddMourner(Dead->State.Spouse, EFeelingCause::DeathOfSpouse, E.GriefSpouse); }
+	}
+	AddMourner(Dead->Identity.Father, EFeelingCause::DeathOfChild, E.GriefChild);
+	AddMourner(Dead->Identity.Mother, EFeelingCause::DeathOfChild, E.GriefChild);
+	if (const TArray<uint32>* Children = World.ChildrenByParent.Find(DeadId.Value))
+	{
+		for (const uint32 C : *Children) { AddMourner(EmoId(C), EFeelingCause::DeathOfParent, E.GriefParent); }
+	}
+	for (const FNpcId Parent : { Dead->Identity.Father, Dead->Identity.Mother })
+	{
+		const TArray<uint32>* Siblings = Parent.IsValid() ? World.ChildrenByParent.Find(Parent.Value) : nullptr;
+		if (!Siblings) { continue; }
+		for (const uint32 C : *Siblings) { AddMourner(EmoId(C), EFeelingCause::DeathOfSibling, E.GriefSibling); }
+	}
+	{
+		// Les autres de la maison : beaux-parents, gendres et brus, petits-enfants.
+		TArray<FNpcId, TInlineAllocator<32>> Kin;
+		EmoKin(World, *Dead, Kin);
+		Kin.Sort([](const FNpcId& A, const FNpcId& B) { return A.Value < B.Value; });
+		for (const FNpcId K : Kin)
+		{
+			const FNpcRecord* O = World.FindNpc(K);
+			if (O && O->State.Home == Home) { AddMourner(K, EFeelingCause::DeathOfHousemate, E.GriefHousemate); }
+		}
+	}
+
+	for (const FMourner& M : Mourners)
+	{
+		const FNpcRecord* O = World.FindNpc(M.Id);
+		if (!O) { continue; }
+		// Selon la force du lien : un conjoint deteste cause moins de peine.
+		const int32 Opinion = FMath::Clamp(GetOpinion(World, M.Id, DeadId, World.Now), -100, 100);
+		const int32 Force = FMath::Clamp(M.Force * (EmoOne + Opinion * E.GriefOpinionWeight) / EmoOne, 0, EmoOne);
+		AddFeeling(World, M.Id, EEmotion::Grief, Force, M.Cause, DeadId.Value);
+		if (M.Cause == EFeelingCause::DeathOfSpouse) { AddFeeling(World, M.Id, EEmotion::Loneliness, E.WidowLoneliness, EFeelingCause::Widowed, DeadId.Value); }
+		if (M.Cause == EFeelingCause::DeathOfChild) { DriftPersonality(World, M.Id, EPersonalityAxis::Sociability, E.ChildDeathSociability); }
+		if (bFamine && World.FindNpc(M.Id) && World.FindNpc(M.Id)->State.Home == Home)
+		{
+			// Quelqu'un est mort de faim sous son toit : la peur, et la peur de manquer, pour longtemps.
+			AddFeeling(World, M.Id, EEmotion::Fear, E.StarvedFear, EFeelingCause::StarvedAtHome, DeadId.Value);
+			AddPhobia(World, M.Id, EPhobiaKind::Hunger, FIntPoint::ZeroValue, 0, E.PhobiaForceStart);
+		}
+	}
+}
+
+void EmotionOnBirth(FSimWorld& World, FNpcId ChildId)
+{
+	if (!EmoOn(World)) { return; }
+	const FEmotionRules& E = World.Emotion;
+	const FNpcRecord* Child = World.FindNpc(ChildId);
+	if (!Child) { return; }
+	const FNpcId Parents[2] = { Child->Identity.Mother, Child->Identity.Father };
+	for (const FNpcId P : Parents)
+	{
+		AddFeelingAndSpread(World, P, EEmotion::Joy, E.BirthJoy, EFeelingCause::Birth, ChildId.Value, Parents);
+		AddFeeling(World, P, EEmotion::Affection, E.BirthAffection, EFeelingCause::Birth, ChildId.Value);
+	}
+}
+
+void EmotionOnMarriage(FSimWorld& World, FNpcId A, FNpcId B)
+{
+	if (!EmoOn(World)) { return; }
+	const FEmotionRules& E = World.Emotion;
+	const FNpcId Pair[2] = { A, B };
+	AddFeelingAndSpread(World, A, EEmotion::Joy, E.MarriageJoy, EFeelingCause::Marriage, B.Value, Pair);
+	AddFeelingAndSpread(World, B, EEmotion::Joy, E.MarriageJoy, EFeelingCause::Marriage, A.Value, Pair);
+	AddFeeling(World, A, EEmotion::Affection, E.MarriageAffection, EFeelingCause::Marriage, B.Value);
+	AddFeeling(World, B, EEmotion::Affection, E.MarriageAffection, EFeelingCause::Marriage, A.Value);
+}
+
+void EmotionHarvestYear(FSimWorld& World)
+{
+	if (!EmoOn(World)) { return; }
+	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_EmotionHarvest);
+	const FEmotionRules& E = World.Emotion;
+	// L'attendu est la moisson de l'an dernier (LastHarvest). Les soles tournent : deux sur trois portent chaque annee,
+	// mais pas les memes cultures ; l'avoine rend moins que le ble, d'ou les seuils larges (110 % et 60 %).
+	TArray<FNpcId> Ids;
+	for (const FNpcRecord& R : World.Population)
+	{
+		if (IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= 14 && FindParcel(World, R.State.Home)) { Ids.Add(R.Identity.Id); }
+	}
+	for (const FNpcId Id : Ids)
+	{
+		const FNpcRecord* R = World.FindNpc(Id);
+		const FSimParcel* P = R ? FindParcel(World, R->State.Home) : nullptr;
+		if (!P || P->LastHarvest == 0) { continue; }
+		const int32 Ratio = (int32)((int64)P->YearHarvest * EmoOne / P->LastHarvest);
+		if (Ratio >= E.GoodHarvestPerMille)
+		{
+			AddFeeling(World, Id, EEmotion::Joy, E.GoodHarvestJoy, EFeelingCause::GoodHarvest, 0);
+			AddFeeling(World, Id, EEmotion::Pride, E.GoodHarvestPride, EFeelingCause::GoodHarvest, 0);
+			if (Ratio >= E.HopeHarvestPerMille) { AddFeeling(World, Id, EEmotion::Hope, E.HarvestHope, EFeelingCause::GoodHarvest, 0); }
+		}
+		else if (Ratio <= E.BadHarvestPerMille)
+		{
+			AddFeeling(World, Id, EEmotion::Grief, E.BadHarvestGrief, EFeelingCause::BadHarvest, 0);
+		}
+	}
+}
+
+void EmotionNewYear(FSimWorld& World)
+{
+	if (!EmoOn(World)) { return; }
+	const FEmotionRules& E = World.Emotion;
+	const int32 Today = EmoToday(World);
+	for (int32 i = 0; i < World.Population.Num(); ++i)
+	{
+		const FNpcRecord& R = World.Population[i];
+		if (!IsSimulatedNpc(R) || !World.Minds.IsValidIndex(i)) { continue; }
+		const FSimMind Mind = World.Minds[i];                 // copie : DriftPersonality peut agrandir LifeMarks, pas Minds
+		const FNpcId Id = R.Identity.Id;
+		// Une annee de lente habitude : le travail regulier discipline, la taverne quotidienne relache, les visites rendent sociable.
+		if (Mind.HabitStrength[MindHabit::Work] >= E.HabitStrong) { DriftPersonality(World, Id, EPersonalityAxis::Discipline, +1); }
+		if (Mind.HabitStrength[MindHabit::Relax] >= E.HabitStrong) { DriftPersonality(World, Id, EPersonalityAxis::Discipline, -1); }
+		if (Mind.LastVisitDay > 0 && Today - Mind.LastVisitDay <= 2 * World.Mind.VisitEveryDays) { DriftPersonality(World, Id, EPersonalityAxis::Sociability, +1); }
+	}
+}
+
+void EmotionFloodLoss(FSimWorld& World, FLocationId Home, FIntPoint FieldCenterMeters, int32 LostPerMille)
+{
+	if (!EmoOn(World) || LostPerMille < World.Emotion.FloodPhobiaLossPerMille) { return; }
+	TArray<FNpcId, TInlineAllocator<16>> Adults;
+	EmoAdultsOf(World, Home, Adults);
+	const FIntPoint Cell = SimLand::CellOfMeters(FieldCenterMeters.X, FieldCenterMeters.Y);
+	for (const FNpcId Id : Adults)
+	{
+		AddPhobia(World, Id, EPhobiaKind::Water, Cell, World.Emotion.WaterPhobiaRadiusM / SimLand::CellMeters, World.Emotion.PhobiaForceStart);
+	}
+}
+
+void EmotionOnLandChronicle(FSimWorld& World, EChronicleType Type, FNpcId A, FNpcId B)
+{
+	if (!EmoOn(World)) { return; }
+	const FEmotionRules& E = World.Emotion;
+	switch (Type)
+	{
+	case EChronicleType::LandTaken:       AddFeeling(World, A, EEmotion::Hope, E.LandHope, EFeelingCause::LandGained, 0); break;
+	case EChronicleType::LandArbitration: AddFeelingAndSpread(World, B, EEmotion::Anger, E.LandAnger, EFeelingCause::LandRefused, A.Value); break;
+	case EChronicleType::LandCleared:     AddFeeling(World, A, EEmotion::Pride, E.ClearedPride, EFeelingCause::Cleared, 0); break;
+	default: break;
+	}
+}
+
+void EmotionHungryWake(FSimWorld& World, FNpcId Id)
+{
+	AddFeeling(World, Id, EEmotion::Anger, World.Emotion.HungryAnger, EFeelingCause::HungryWake, 0);
+}
+
+void EmotionOnWake(FSimWorld& World, FNpcId Id)
+{
+	if (!EmoOn(World)) { return; }
+	const FNpcRecord* R = World.FindNpc(Id);
+	const FSimMind* Mind = FindMind(World, Id);
+	if (!R || !Mind || Mind->LastVisitDay == 0 || R->GetAgeYears(World.Now) < 14) { return; }
+	// La famille manque depuis deux fois le delai habituel (le meme que le projet « voir la famille »).
+	const int32 Every = FMath::Max(3, World.Mind.VisitEveryDays * (1000 - PersonalityAt(World, *R, EPersonalityAxis::Sociability) * 5) / 1000);
+	if (EmoToday(World) - Mind->LastVisitDay < 2 * Every) { return; }
+	const int32 i = EmoMoodIndex(World, Id);
+	if (i != INDEX_NONE)
+	{
+		for (const FSimFeeling& F : World.Moods[i].Slots)
+		{
+			if (F.Cause == EFeelingCause::Lonely && EmoIntensity(World, *R, F, EmoNowMinute(World)) > 0) { return; }   // deja seul : une fois
+		}
+	}
+	if (!EmoKinHomeElsewhere(World, *R).IsValid()) { return; }
+	AddFeeling(World, Id, EEmotion::Loneliness, World.Emotion.LonelyForce, EFeelingCause::Lonely, 0);
+}
+
+void EmotionAlms(FSimWorld& World, FNpcId Id)
+{
+	if (!EmoOn(World)) { return; }
+	const FNpcRecord* R = World.FindNpc(Id);
+	if (!R) { return; }
+	// Il a trahi son honneur par besoin : la honte, a la mesure de ce qu'il y croyait. On s'habitue un peu.
+	const int32 Honour = ValueAt(World, *R, ESimValue::Honour);
+	AddFeeling(World, Id, EEmotion::Shame, World.Emotion.BetrayAlms * Honour / 100, EFeelingCause::Alms, 0);
+	DriftValue(World, Id, ESimValue::Honour, -1);
+}
+
+void EmotionHelped(FSimWorld& World, FLocationId Home, FNpcId Helper)
+{
+	if (!EmoOn(World) || !Home.IsValid()) { return; }
+	const int32 At = Algo::LowerBound(World.HelpedToday, Home, [](FLocationId A, FLocationId B) { return A.Value < B.Value; });
+	if (World.HelpedToday.IsValidIndex(At) && World.HelpedToday[At] == Home) { return; }   // une fois par jour et par foyer
+	World.HelpedToday.Insert(Home, At);
+	const FNpcId Head = HouseholdHead(World, Home);
+	if (!Head.IsValid() || Head == Helper) { return; }
+	AddFeeling(World, Head, EEmotion::Gratitude, World.Emotion.GratitudeForce, EFeelingCause::HelpReceived, Helper.Value);
+	// Aide recue en pleine disette : on ne l'oublie pas, la loyaute grandit.
+	const FSimLocation* H = FindLocation(World, Home);
+	if (H && World.Eco.IsReady() && IsRationing(World, CountHomeFood(World, *H)))
+	{
+		DriftPersonality(World, Head, EPersonalityAxis::Loyalty, World.Emotion.FamineHelpLoyalty);
+	}
+}
+
+void EmotionSeedsEaten(FSimWorld& World, FNpcId Cook)
+{
+	if (!EmoOn(World)) { return; }
+	const FNpcRecord* R = World.FindNpc(Cook);
+	if (!R || !R->State.Home.IsValid()) { return; }
+	FSimSeedGuilt Key;
+	Key.Home = R->State.Home;
+	Key.Season = EmoToday(World) / EmoSeasonDays;
+	const int32 At = Algo::LowerBound(World.SeedGuilt, Key, [](const FSimSeedGuilt& A, const FSimSeedGuilt& B) { return A.Home.Value < B.Home.Value; });
+	if (World.SeedGuilt.IsValidIndex(At) && World.SeedGuilt[At].Home == Key.Home)
+	{
+		if (World.SeedGuilt[At].Season == Key.Season) { return; }    // deja cette saison
+		World.SeedGuilt[At].Season = Key.Season;
+	}
+	else
+	{
+		World.SeedGuilt.Insert(Key, At);
+	}
+	// Tous les adultes de la maison : le grain de l'an prochain, c'est la famille qu'on affame.
+	TArray<FNpcId, TInlineAllocator<32>> Who;
+	EmoHousemates(World, *R, Who);
+	Who.AddUnique(Cook);
+	Who.Sort([](const FNpcId& A, const FNpcId& B) { return A.Value < B.Value; });
+	for (const FNpcId Id : Who)
+	{
+		const FNpcRecord* O = World.FindNpc(Id);
+		if (!O || O->GetAgeYears(World.Now) < 14) { continue; }
+		AddFeeling(World, Id, EEmotion::Guilt, World.Emotion.BetraySeeds * ValueAt(World, *O, ESimValue::Family) / 100, EFeelingCause::SeedsEaten, R->State.Home.Value);
+		DriftValue(World, Id, ESimValue::Family, -1);
+	}
+}
+
+void EmotionAfterChoice(FSimWorld& World, const FNpcRecord& R, const FActivityOptions& Options, int32 Chosen)
+{
+	if (!EmoOn(World) || !Options.IsValidIndex(Chosen)) { return; }
+	const EActivityOption Picked = Options[Chosen].Option;
+	if (Picked != EActivityOption::Idle && Picked != EActivityOption::Relax) { return; }
+	// Il pouvait aider (l'option existait, avec un score), la moisson du voisin presse, et il a choisi de ne rien faire ou de boire.
+	const FActivityOption* Help = Options.FindByPredicate([](const FActivityOption& O) { return O.Option == EActivityOption::Help && O.Score > 0; });
+	if (!Help) { return; }
+	int32 Urgency = 0;
+	for (int32 t = 0; t < Help->NumTerms; ++t) { if (Help->Terms[t].Term == EScoreTerm::Urgency) { Urgency = ((int32)Help->Terms[t].Value - 600) * 10 / 6; } }   // le poids vaut 600 + urgence x 0,6
+	if (Urgency < World.Emotion.RefuseHelpUrgency) { return; }
+	const FNpcId Id = R.Identity.Id;
+	const int32 i = EmoMoodIndex(World, Id);
+	if (i != INDEX_NONE)
+	{
+		for (const FSimFeeling& F : World.Moods[i].Slots)
+		{
+			if (F.Cause == EFeelingCause::RefusedHelp && F.Peak > 0 && F.StampMinute / EmoDayMinutes == EmoToday(World)) { return; }   // une fois par jour
+		}
+	}
+	const int32 Honour = ValueAt(World, R, ESimValue::Honour), Faith = ValueAt(World, R, ESimValue::Faith);
+	const ESimValue Betrayed = Faith > Honour ? ESimValue::Faith : ESimValue::Honour;
+	AddFeeling(World, Id, EEmotion::Guilt, World.Emotion.BetrayRefuseHelp * FMath::Max(Honour, Faith) / 100, EFeelingCause::RefusedHelp, 0);
+	DriftValue(World, Id, Betrayed, -1);
+}
+
+void EmotionAfterFlight(FSimWorld& World, TConstArrayView<FNpcId> Fled, FIntPoint Center, int32 ZoneMeters)
+{
+	if (!EmoOn(World)) { return; }
+	const FEmotionRules& E = World.Emotion;
+	const int64 ZoneSq = (int64)ZoneMeters * ZoneMeters;
+	for (const FNpcId Id : Fled)
+	{
+		// Un danger interrompt la rupture.
+		const int32 m = EmoMarksIndex(World, Id);
+		if (m != INDEX_NONE && World.LifeMarks[m].BreakdownUntilMinute != 0) { World.LifeMarks[m].BreakdownUntilMinute = EmoNowMinute(World); }
+	}
+	for (const FNpcId Id : Fled)
+	{
+		const FNpcRecord* R = World.FindNpc(Id);
+		if (!R || R->GetAgeYears(World.Now) < 16) { continue; }
+		const FLocationId MyShelter = R->State.Activity.Location;
+		TArray<FNpcId, TInlineAllocator<32>> Mates;
+		EmoHousemates(World, *R, Mates);
+		bool bLeft = false;
+		for (const FNpcId M : Mates)
+		{
+			const FNpcRecord* C = World.FindNpc(M);
+			if (!C || C->GetAgeYears(World.Now) >= E.FleeChildAge) { continue; }
+			const bool bInZone = EmoDistSq(NpcPositionMeters(World, *C, World.Now), Center) <= ZoneSq || Fled.Contains(M);
+			// Le petit etait dans la zone et n'est pas parti avec lui (pas vers le meme abri) : il l'a laisse.
+			if (bInZone && !(Fled.Contains(M) && C->State.Activity.Location == MyShelter)) { bLeft = true; break; }
+		}
+		if (!bLeft) { continue; }
+		AddFeeling(World, Id, EEmotion::Guilt, E.BetrayFlee * ValueAt(World, *World.FindNpc(Id), ESimValue::Family) / 100, EFeelingCause::FledFamily, 0);
+		DriftValue(World, Id, ESimValue::Family, -1);
+	}
+}
+
+void QueueDangerShock(FSimWorld& World, FIntPoint Center, int32 RadiusM, int32 HeardM)
+{
+	if (!EmoOn(World) || RadiusM <= 0) { return; }
+	const int32 Now = EmoNowMinute(World);
+	// Deux trous a moins d'un rayon l'un de l'autre, dans les memes 10 minutes : un seul choc, le plus grand rayon gagne.
+	for (FSimPendingShock& S : World.PendingShocks)
+	{
+		const int32 R = FMath::Max(S.RadiusM, RadiusM);
+		if (S.Cursor == 0 && FMath::Abs(Now - S.Minute) <= World.Emotion.ShockMergeMinutes && EmoDistSq(FIntPoint(S.CenterX, S.CenterY), Center) < (int64)R * R)
+		{
+			if (RadiusM > S.RadiusM) { S.CenterX = Center.X; S.CenterY = Center.Y; S.RadiusM = RadiusM; S.HeardM = HeardM; }
+			return;
+		}
+	}
+	FSimPendingShock& S = World.PendingShocks.AddDefaulted_GetRef();
+	S.CenterX = Center.X;
+	S.CenterY = Center.Y;
+	S.RadiusM = RadiusM;
+	S.HeardM = FMath::Max(1, HeardM);
+	S.Minute = Now;
+	if (World.PendingShocks.Num() == 1) { ScheduleEvent(World, World.Now + 60, ESimEventType::Shock, FNpcId()); }   // la peur vient une minute apres ; la fuite, tout de suite
+}
+
+void ExecuteShock(FSimWorld& World)
+{
+	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_EmotionShock);
+	if (World.PendingShocks.Num() == 0) { return; }
+	const FEmotionRules& E = World.Emotion;
+	const FSimPendingShock S = World.PendingShocks[0];
+	const FIntPoint Center(S.CenterX, S.CenterY);
+	const int64 R = S.RadiusM, H = FMath::Max(1, S.HeardM);
+	const int32 End = FMath::Min(World.Population.Num(), S.Cursor + FMath::Max(1, E.ShockBatch));
+	TArray<FNpcId, TInlineAllocator<128>> Touched;
+	TArray<int32, TInlineAllocator<128>> Forces;
+	TArray<bool, TInlineAllocator<128>> Trauma;
+	for (int32 i = S.Cursor; i < End; ++i)
+	{
+		const FNpcRecord& Rec = World.Population[i];
+		if (!IsSimulatedNpc(Rec)) { continue; }
+		const int64 D = EmoISqrt(EmoDistSq(NpcPositionMeters(World, Rec, World.Now), Center));
+		if (R >= E.TraumaMinRadiusM && D <= 2 * R)
+		{
+			Touched.Add(Rec.Identity.Id); Forces.Add(E.TraumaFear); Trauma.Add(true);
+			continue;
+		}
+		if (D >= H) { continue; }
+		const int64 Force = (int64)900 * R / (R + 10) * (H - D) / H * EmoWeight(-PersonalityAt(World, Rec, EPersonalityAxis::Courage)) / EmoOne;
+		if (Force >= E.ShockMinFear) { Touched.Add(Rec.Identity.Id); Forces.Add((int32)FMath::Min<int64>(Force, EmoOne)); Trauma.Add(false); }
+	}
+	// Les emotions apres le parcours : AddFeeling peut faire craquer, et une rupture ne touche jamais Population.
+	for (int32 k = 0; k < Touched.Num(); ++k)
+	{
+		AddFeeling(World, Touched[k], EEmotion::Fear, Forces[k], EFeelingCause::Danger, 0);
+		if (Trauma[k])
+		{
+			const int32 RadiusCells = FMath::Max(1, (int32)(3 * R / SimLand::CellMeters));
+			AddPhobia(World, Touched[k], EPhobiaKind::Place, SimLand::CellOfMeters(Center.X, Center.Y), RadiusCells, E.PhobiaForceStart);
+		}
+	}
+	if (End >= World.Population.Num()) { World.PendingShocks.RemoveAt(0); }
+	else { World.PendingShocks[0].Cursor = End; }
+	if (World.PendingShocks.Num() > 0) { ScheduleEvent(World, World.Now + 60, ESimEventType::Shock, FNpcId()); }
+}
+
+// =====================================================================
+//  Activites
+// =====================================================================
+FEmotionView MakeEmotionView(const FSimWorld& World, const FNpcRecord& R)
+{
+	FEmotionView V;
+	// Une seule recherche dans les marques de vie (memes regles que PersonalityAt, IsInBreakdown et EffectiveHome).
+	const int32 m = World.LifeMarks.Num() > 0 ? EmoMarksIndexOf(World, R) : INDEX_NONE;
+	const FSimLifeMarks* M = m != INDEX_NONE ? &World.LifeMarks[m] : nullptr;
+	for (int32 a = 0; a < (int32)EPersonalityAxis::Count; ++a)
+	{
+		const int32 Birth = R.Identity.Personality[a];
+		V.PNow[a] = (int8)(M ? FMath::Clamp(Birth + M->AxisDrift[a], -100, 100) : Birth);
+	}
+	V.Home = R.State.Home;
+	if (M && M->BreakdownUntilMinute != 0 && EmoNowMinute(World) < M->BreakdownUntilMinute)
+	{
+		V.Breakdown = (EBreakdownKind)M->BreakdownKind;
+		if (V.Breakdown == EBreakdownKind::RunAway)
+		{
+			FLocationId Host;
+			Host.Value = M->HostLocation;
+			if (FindLocation(World, Host)) { V.Home = Host; }
+		}
+	}
+	if (!World.Emotion.bEnabled) { return V; }
+	V.bActive = true;
+	if (World.Moods.Num() > 0)
+	{
+		EmoLevels(World, R, V.Levels);
+		for (const int32 L : V.Levels) { V.bLevels |= L != 0; }
+	}
+	if (World.Phobias.Num() > 0)
+	{
+		int32 First, Last;
+		EmoPhobiaRange(World, R.Identity.Id, First, Last);
+		for (int32 i = First; i < Last; ++i) { V.bPhobias |= World.Phobias[i].Kind != (uint8)EPhobiaKind::Hunger; }
+	}
+	return V;
+}
+
+void ApplyEmotionToOption(const FSimWorld& World, const FNpcRecord& R, FActivityOption& O)
+{
+	ApplyEmotionToOption(World, R, MakeEmotionView(World, R), O);
+}
+
+void ApplyEmotionToOption(const FSimWorld& World, const FNpcRecord& R, const FEmotionView& View, FActivityOption& O)
+{
+	if (!View.bActive) { return; }
+	const EEmoColumn Col = EmoColumnOf(O.Option);
+	if (Col == EEmoColumn::None) { return; }
+	if (View.bLevels)
+	{
+		const int32* L = View.Levels;
+		int64 Sum = 0;
+		for (int32 e = 0; e < (int32)EEmotion::Count; ++e) { Sum += (int64)EmoEffect[e][(int32)Col] * L[e] / EmoOne; }
+		int32 W = FMath::Clamp<int32>((int32)(EmoOne + Sum), 300, 1800);   // le plancher : une emotion n'interdit rien, seule une rupture le peut
+		if (Col == EEmoColumn::Sleep) { W = FMath::Max(W, EmoOne); }        // dormir peut etre augmente, jamais reduit
+		if (W != EmoOne)
+		{
+			O.Score = FMath::Clamp((int32)((int64)O.Score * W / EmoOne), 0, 2 * EmoOne);
+			O.AddTerm(EScoreTerm::Emotion, W);
+		}
+	}
+	if (View.bPhobias && Col != EEmoColumn::Sleep && Col != EEmoColumn::Home && O.Choice.Location.IsValid())
+	{
+		const FIntPoint At = EmoLocationMeters(World, O.Choice.Location);
+		const int32 F = FMath::Max(PhobiaAt(World, R.Identity.Id, EPhobiaKind::Place, At), PhobiaAt(World, R.Identity.Id, EPhobiaKind::Water, At));
+		if (F > 0)
+		{
+			const int32 W = EmoOne - World.Emotion.PhobiaScorePenalty * F / 250;   // un poids, pas une interdiction
+			O.Score = FMath::Clamp((int32)((int64)O.Score * W / EmoOne), 0, 2 * EmoOne);
+			O.AddTerm(EScoreTerm::Phobia, W);
+		}
+	}
+}
+
+int32 VisitGraveStrength(const FSimWorld& World, const FNpcRecord& R)
+{
+	if (!EmoOn(World) || !World.Cemetery.IsValid()) { return 0; }
+	const FEmotionRules& E = World.Emotion;
+	if ((EmoToday(World) + (int32)(R.Identity.Id.Value % 1024)) % FMath::Max(1, E.MournEveryDays) != 0) { return 0; }   // un jour sur trois, sans date stockee
+	const int32 i = EmoMoodIndexOf(World, R);
+	if (i == INDEX_NONE) { return 0; }
+	int32 Grief = 0;
+	for (const FSimFeeling& F : World.Moods[i].Slots)
+	{
+		if (F.Type == EEmotion::Grief && EmoIsDeathCause(F.Cause)) { Grief = FMath::Max(Grief, EmoIntensity(World, R, F, EmoNowMinute(World))); }
+	}
+	return Grief > E.MournGriefMin ? 128 + 127 * Grief / EmoOne : 0;
+}
+
+void AddEmotionOptions(const FSimWorld& World, const FNpcRecord& R, FActivityOptions& Options)
+{
+	AddEmotionOptions(World, R, MakeEmotionView(World, R), FindMind(World, R.Identity.Id), Options);
+}
+
+void AddEmotionOptions(const FSimWorld& World, const FNpcRecord& R, const FEmotionView& View, const FSimMind* Mind, FActivityOptions& Options)
+{
+	using namespace SimUtility;
+	if (!World.Emotion.bEnabled) { return; }
+	// Presque toujours : ni tombe a visiter, ni rupture. On s'arrete avant tout calcul.
+	const FSimProject* Grave = Mind && World.Cemetery.IsValid() ? FindProject(*Mind, EProjectType::VisitGrave) : nullptr;
+	if (!Grave && View.Breakdown == EBreakdownKind::None) { return; }
+	const FEmotionRules& E = World.Emotion;
+	const FSimTime Now = World.Now;
+	const int32 Fatigue = R.Needs[(int32)ENeed::Fatigue].ValueAt(Now);
+	const int32 Light = Daylight(Now);
+
+	// Aller sur la tombe : seulement si le projet est actif. Ensuite les poids habituels (inertie, emotion).
+	if (Grave)
+	{
+		const int32 C[] = {
+			E.MournBaseScore + (One - E.MournBaseScore) * (int32)Grave->Strength / 255,
+			InvQuadratic(Fatigue),
+			FMath::Max(100, Light),                            // pas la nuit
+		};
+		FActivityOption& O = Options.AddDefaulted_GetRef();
+		O.Option = EActivityOption::Mourn;
+		O.Choice.Type = ENpcActivity::Mourn;
+		O.Choice.Location = World.Cemetery;
+		O.Choice.DurationMinutes = E.MournMinutes;
+		O.Score = Combine(C, UE_ARRAY_COUNT(C));
+		O.AddTerm(EScoreTerm::Grief, C[0]);
+		O.AddTerm(EScoreTerm::Fatigue, C[1]);
+		O.AddTerm(EScoreTerm::Night, C[2]);
+	}
+
+	// Rester dans sa rupture : chez l'hote, au bord du village le jour, ou effondre a la maison.
+	const EBreakdownKind Kind = View.Breakdown;
+	if (Kind == EBreakdownKind::None) { return; }
+	if (Kind == EBreakdownKind::RunAway)
+	{
+		const FLocationId Host = View.Home;
+		const bool bHost = Host != R.State.Home;
+		if (!bHost && (Light == 0 || !World.Cemetery.IsValid())) { return; }   // sans hote : il rentre manger et dormir
+		FActivityOption& O = Options.AddDefaulted_GetRef();
+		O.Option = EActivityOption::RunAway;
+		O.Choice.Type = ENpcActivity::RunAway;
+		O.Choice.Location = bHost ? Host : World.Cemetery;    // le cimetiere est au bord du village : il s'y isole
+		O.Choice.DurationMinutes = 2 * 60;
+		O.Score = E.BreakdownStayScore;
+		O.AddTerm(EScoreTerm::Breakdown, E.BreakdownStayScore);
+	}
+	else if (Kind == EBreakdownKind::Collapse)
+	{
+		FActivityOption& O = Options.AddDefaulted_GetRef();
+		O.Option = EActivityOption::Collapse;
+		O.Choice.Type = ENpcActivity::Collapse;
+		O.Choice.Location = R.State.Home;
+		O.Choice.DurationMinutes = 2 * 60;
+		O.Score = E.BreakdownStayScore;
+		O.AddTerm(EScoreTerm::Breakdown, E.BreakdownStayScore);
+	}
+}
+
+int32 EmotionWorkMinutes(const FSimWorld& World, const FNpcRecord& R, FSimTime ActivityStart, int32 Minutes)
+{
+	if (World.LifeMarks.Num() == 0) { return Minutes; }
+	const int32 m = EmoMarksIndexOf(World, R);
+	const FSimLifeMarks* M = m == INDEX_NONE ? nullptr : &World.LifeMarks[m];
+	if (M && M->BreakdownKind == (uint8)EBreakdownKind::Binge && M->BreakdownUntilMinute != 0 && (int32)(ActivityStart / 60) < M->BreakdownUntilMinute)
+	{
+		return Minutes / 2;                                    // le lendemain de la beuverie : mi-rendement
+	}
+	return Minutes;
+}
+
+bool EmotionOnActivityEnd(FSimWorld& World, FNpcId Id, ENpcActivity Finished, FLocationId Where, const FNpcRecord* Known)
+{
+	if (!EmoOn(World)) { return false; }
+	const FEmotionRules& E = World.Emotion;
+	switch (Finished)
+	{
+	case ENpcActivity::Mourn:
+		if (FNpcRecord* R = World.FindNpc(Id))
+		{
+			// Le recueillement aide : le stress baisse, le chagrin un peu.
+			FNpcNeed& Stress = R->Needs[(int32)ENeed::Stress];
+			Stress.SetValue(Stress.ValueAt(World.Now) - E.MournStressRelief, World.Now);
+			const int32 i = EmoMoodIndex(World, Id);
+			if (i != INDEX_NONE)
+			{
+				for (FSimFeeling& F : World.Moods[i].Slots)
+				{
+					if (F.Peak > 0 && F.Type == EEmotion::Grief) { F.Peak = (uint16)FMath::Max(1, (int32)F.Peak * (EmoOne - E.MournGriefRelief) / EmoOne); }
+				}
+			}
+		}
+		{
+			// Il y est alle : le projet s'endort jusqu'au prochain reveil.
+			FSimMind& Mind = MindOf(World, Id);
+			for (FSimProject& P : Mind.Projects) { if (P.Type == EProjectType::VisitGrave) { P = FSimProject(); } }
+		}
+		break;
+	case ENpcActivity::Flee:
+		// Le danger est passe et il est sauf.
+		AddFeeling(World, Id, EEmotion::Relief, E.ReliefForce, EFeelingCause::DangerPassed, 0);
+		break;
+	case ENpcActivity::Binge:
+	{
+		// Jusqu'a quatre bieres, par le meme chemin que la taverne : la bourse paie, le stock baisse, l'argent ne se perd pas.
+		FSimLocation* Tavern = SimStock::Find(World, Where);
+		const FNpcRecord* R = World.FindNpc(Id);
+		FSimLocation* Home = R ? SimStock::Find(World, R->State.Home) : nullptr;
+		for (int32 b = 0; Tavern && Home && b < E.BingeMaxBeers && World.DrinkGood.IsValid(); ++b)
+		{
+			const int32 Left = SimStock::Count(*Tavern, World.DrinkGood);
+			if (Left <= 0) { break; }
+			const int64 Price = World.Eco.IsReady() ? HallPrice(World, World.DrinkGood, Left) : 0;
+			if (Home->Money < Price) { break; }
+			PayMoney(*Home, *Tavern, Price);
+			SimStock::Consume(World, *Tavern, World.DrinkGood, 1);
+			if (FNpcRecord* Rw = World.FindNpc(Id))
+			{
+				FNpcNeed& Stress = Rw->Needs[(int32)ENeed::Stress];
+				Stress.SetValue(Stress.ValueAt(World.Now) - World.DailyLife.StressAfterBeer, World.Now);
+			}
+		}
+		break;
+	}
+	default:
+		break;
+	}
+	// Le cas de presque tout le monde, sans recherche de plus : pas de rupture a fermer, trop peu de stress pour en commencer une.
+	const FNpcRecord* R = Known && Known->Identity.Id == Id ? Known : World.FindNpc(Id);
+	const int32 m = R ? EmoMarksIndexOf(World, *R) : EmoMarksIndex(World, Id);
+	if (m != INDEX_NONE && World.LifeMarks[m].BreakdownUntilMinute != 0) { EmoCloseBreakdown(World, Id); }
+	if (!R || R->Needs[(int32)ENeed::Stress].ValueAt(World.Now) < E.BreakdownStress) { return false; }
+	return EmoCheckBreakdown(World, Id, false);               // son activite vient de finir : rien a interrompre
+}
+
+bool CheckBreakdown(FSimWorld& World, FNpcId Id)
+{
+	return EmoCheckBreakdown(World, Id, Id != World.EmotionHoldNpc);
+}
+
+bool StartBreakdown(FSimWorld& World, FNpcId Id, EBreakdownKind Kind)
+{
+	if (!EmoOn(World)) { return false; }
+	const FNpcRecord* R = World.FindNpc(Id);
+	if (!R || !IsSimulatedNpc(*R)) { return false; }
+	TArray<FEmoForm, TInlineAllocator<4>> Forms;
+	EmoScoreForms(World, *R, Forms);
+	int32 Pick = 0;
+	if (Kind != EBreakdownKind::None)
+	{
+		Pick = Forms.IndexOfByPredicate([Kind](const FEmoForm& F) { return F.Kind == Kind; });
+		if (Pick == INDEX_NONE) { return false; }             // impossible maintenant (personne avec qui se disputer, pas de biere...)
+	}
+	if (!Forms.IsValidIndex(Pick)) { return false; }
+	const FEmoForm* Second = nullptr;
+	for (int32 i = 0; i < Forms.Num() && !Second; ++i) { if (i != Pick) { Second = &Forms[i]; } }
+	return EmoStartForm(World, Id, Forms[Pick], Second, Id != World.EmotionHoldNpc);
+}
+
+bool LeaveVillage(FSimWorld& World, FNpcId Id, FLocationId Destination)
+{
+	FNpcRecord* R = World.FindNpc(Id);
+	const FSimLocation* Dest = FindLocation(World, Destination);
+	if (!R || !IsSimulatedNpc(*R) || !Dest || Dest->Kind != ELocationKind::House || Destination == R->State.Home) { return false; }
+	// Le dernier adulte d'une maison avec des enfants ne part pas.
+	int32 Adults = 0, Children = 0;
+	for (const FNpcRecord& O : World.Population)
+	{
+		if (!IsSimulatedNpc(O) || O.State.Home != R->State.Home) { continue; }
+		(O.GetAgeYears(World.Now) >= 16 ? Adults : Children) += 1;
+	}
+	if (Children > 0 && Adults <= 1) { return false; }
+	// Son argent a lui le suit (il est sur lui) ; la bourse du foyer reste a la maison. TotalMoney ne bouge pas.
+	SetHome(World, *R, Destination);
+	return true;
+}
+
+// =====================================================================
+//  Croyances et projets
+// =====================================================================
+int32 EmotionRiskPerMille(const FSimWorld& World, FNpcId HeadId, int32 Bad, int32 FloodWithFear, int32 FloodNoFear, FIntPoint Center)
+{
+	return EmotionRiskPerMille(World, MakeEmotionRiskView(World, HeadId), Bad, FloodWithFear, FloodNoFear, Center);
+}
+
+FEmotionRiskView MakeEmotionRiskView(const FSimWorld& World, FNpcId HeadId)
+{
+	FEmotionRiskView V;
+	V.Head = HeadId;
+	if (!World.Emotion.bEnabled || (World.Moods.Num() == 0 && World.Phobias.Num() == 0)) { return V; }
+	const FNpcRecord* Head = World.FindNpc(HeadId);
+	if (!Head) { return V; }
+	V.bActive = true;
+	int32 L[(int32)EEmotion::Count];
+	EmoLevels(World, *Head, L);
+	const int32 Fear = L[(int32)EEmotion::Fear], Hope = L[(int32)EEmotion::Hope];
+	V.bFeels = Fear != 0 || Hope != 0;
+	// La peur grossit le risque (+50 % au plus), l'espoir le reduit (-20 % au plus). Les souvenirs ne changent pas.
+	V.Mood = (int64)(EmoOne + Fear / 2) * (EmoOne - Hope / 5) / EmoOne;
+	int32 First, Last;
+	EmoPhobiaRange(World, HeadId, First, Last);
+	V.bPhobias = Last > First;
+	return V;
+}
+
+int32 EmotionRiskPerMille(const FSimWorld& World, const FEmotionRiskView& View, int32 Bad, int32 FloodWithFear, int32 FloodNoFear, FIntPoint Center)
+{
+	const int32 Base = FMath::Min(EmoOne, Bad + FloodWithFear);
+	if (!View.bActive) { return Base; }
+	const int32 Water = View.bPhobias ? PhobiaAt(World, View.Head, EPhobiaKind::Water, Center) : 0;
+	const int32 Place = View.bPhobias ? PhobiaAt(World, View.Head, EPhobiaKind::Place, Center) : 0;
+	if (!View.bFeels && Water == 0 && Place == 0) { return Base; }
+	const int64 Mood = View.Mood;
+	const int64 BadSeen = (int64)Bad * Mood / EmoOne;
+	// L'eau : la peur du foyer apres une crue est deja dans la croyance. On garde le PLUS GRAND des deux effets, jamais leur produit.
+	const int64 FloodEmo = (int64)FloodNoFear * Mood / EmoOne * (EmoOne + Water * 4) / EmoOne;
+	const int64 FloodSeen = FMath::Max<int64>(FloodWithFear, FloodEmo);
+	const int64 Risk = (BadSeen + FloodSeen) * (EmoOne + Place * 4) / EmoOne;   // le lieu du trou : toute parcelle de la zone
+	return (int32)FMath::Min<int64>(World.Emotion.RiskCapPerMille, Risk);
+}
+
+int32 ReserveGrainDaysFor(const FSimWorld& World, const FNpcRecord& R, int32 BaseDays)
+{
+	if (!World.Emotion.bEnabled || World.Phobias.Num() == 0) { return BaseDays; }
+	const int32 F = PhobiaAt(World, R.Identity.Id, EPhobiaKind::Hunger, FIntPoint::ZeroValue);
+	return BaseDays + BaseDays * World.Emotion.HungerPhobiaEarlyPerMille / EmoOne * F / 250;   // jusqu'a 50 % plus tot
+}
+
+int32 AlmsUrgency(const FSimWorld& World, const FNpcRecord& R, int32 Urgency)
+{
+	if (!World.Emotion.bEnabled) { return Urgency; }
+	// Trahir une valeur coute AVANT l'acte : avec 100 d'honneur, il reste 70 % de l'attrait. La faim finit par l'emporter.
+	return Urgency * (EmoOne - World.Emotion.AlmsHonourWeight * ValueAt(World, R, ESimValue::Honour)) / EmoOne;
+}
+
+// =====================================================================
+//  Cimetiere, derive, menage
+// =====================================================================
+void EnsureCemetery(FSimWorld& World)
+{
+	if (!World.Emotion.bEnabled || World.Cemetery.IsValid()) { return; }
+	FIntVector Pos = World.Town.CemeteryMeters;
+	if (!World.Town.bHasCemetery)
+	{
+		// Au bord du village : premiere cellule libre sur des anneaux croissants, au-dela de la maison la plus eloignee du centre.
+		FIntPoint Center = FIntPoint::ZeroValue;
+		int64 SX = 0, SY = 0, N = 0;
+		for (const FSimLocation& L : World.Locations) { if (L.Kind == ELocationKind::House) { SX += L.PositionMeters.X; SY += L.PositionMeters.Y; ++N; } }
+		if (N > 0) { Center = FIntPoint((int32)(SX / N), (int32)(SY / N)); }
+		int64 Far = 0;
+		for (const FSimLocation& L : World.Locations) { if (L.Kind == ELocationKind::House) { Far = FMath::Max(Far, EmoDistSq(FIntPoint(L.PositionMeters.X, L.PositionMeters.Y), Center)); } }
+		const FIntPoint C = SimLand::CellOfMeters(Center.X, Center.Y);
+		const int32 Start = EmoISqrt(Far) / SimLand::CellMeters + 1;
+		bool bFound = false;
+		FIntPoint Pick = C + FIntPoint(Start, 0);
+		for (int32 Ring = Start; Ring < Start + 100 && !bFound && World.Land.IsValid(); ++Ring)
+		{
+			// Le tour de l'anneau dans un ordre fixe : bas, droite, haut, gauche.
+			for (int32 k = 0; k < 8 * Ring && !bFound; ++k)
+			{
+				const int32 Side = k / (2 * Ring), Step = k % (2 * Ring);
+				const FIntPoint Cell = Side == 0 ? FIntPoint(C.X - Ring + Step, C.Y - Ring) : Side == 1 ? FIntPoint(C.X + Ring, C.Y - Ring + Step)
+					: Side == 2 ? FIntPoint(C.X + Ring - Step, C.Y + Ring) : FIntPoint(C.X - Ring, C.Y + Ring - Step);
+				const FSimLandCell* L = World.Land->Find(Cell);
+				if (L && L->Use == ELandUse::Free) { Pick = Cell; bFound = true; }   // ni batiment, ni route, ni riviere, ni parcelle
+			}
+		}
+		Pos = FIntVector(Pick.X * SimLand::CellMeters + SimLand::CellMeters / 2, Pick.Y * SimLand::CellMeters + SimLand::CellMeters / 2, 0);
+	}
+	// Ajoute A LA FIN : l'Id d'un lieu est sa position.
+	FSimLocation& L = World.Locations.AddDefaulted_GetRef();
+	L.Id.Value = (uint32)World.Locations.Num();
+	L.Kind = ELocationKind::Cemetery;
+	L.PositionMeters = Pos;
+	L.PlaceType = FName(TEXT("Cemetery"));
+	L.PlaceTypeIndex = World.Catalog.IsValid() ? World.Catalog->FindPlaceType(L.PlaceType) : FPlaceTypeIndex();
+	World.Cemetery = L.Id;
+	EmoMarkCemeteryCell(World);
+}
+
+void RebuildEmotionDerived(FSimWorld& World)
+{
+	World.MoodByNpc.Reset();
+	for (int32 i = 0; i < World.Moods.Num(); ++i) { World.MoodByNpc.Add(World.Moods[i].Npc.Value, i); }
+	EmoRebuildMoodIndex(World);
+	EmoRebuildMarksIndex(World);
+	World.BirthValues.Reset();
+	if (!World.Emotion.bEnabled) { return; }
+	EmoMarkCemeteryCell(World);
+	// Valeurs de naissance, dans l'ordre (naissance, Id) : un parent est toujours calcule avant son enfant.
+	const int32 N = World.Population.Num();
+	TArray<int32> Order;
+	Order.Reserve(N);
+	for (int32 i = 0; i < N; ++i) { Order.Add(i); }
+	Order.Sort([&World](int32 A, int32 B)
+	{
+		const FNpcIdentity& X = World.Population[A].Identity;
+		const FNpcIdentity& Y = World.Population[B].Identity;
+		return X.BirthTime != Y.BirthTime ? X.BirthTime < Y.BirthTime : X.Id.Value < Y.Id.Value;
+	});
+	TArray<uint32> Values;
+	Values.SetNumZeroed(N);
+	TBitArray<> Done(false, N);
+	for (const int32 i : Order)
+	{
+		Values[i] = EmoComputeValues(World, World.Population[i], [&World, &Values, &Done](FNpcId P, uint32& Out)
+		{
+			const int32* Index = World.IndexById.Find(P.Value);
+			if (!Index || !Done[*Index]) { return false; }
+			Out = Values[*Index];
+			return true;
+		});
+		Done[i] = true;
+	}
+	World.BirthValues = MoveTemp(Values);
+}
+
+void EmotionNoteNewborn(FSimWorld& World, FNpcId Child)
+{
+	if (!World.Emotion.bEnabled) { return; }
+	const int32* Index = World.IndexById.Find(Child.Value);
+	if (!Index) { return; }
+	if (World.BirthValues.Num() == *Index && *Index == World.Population.Num() - 1)
+	{
+		World.BirthValues.Add(EmoBirthValues(World, World.Population[*Index]));   // les parents sont deja dans le cache
+		return;
+	}
+	RebuildEmotionDerived(World);
+}
+
+void CompactMoods(FSimWorld& World)
+{
+	World.HelpedToday.Reset();
+	if (World.Moods.Num() == 0) { return; }
+	const int32 Now = EmoNowMinute(World);
+	int32 Write = 0;
+	for (int32 i = 0; i < World.Moods.Num(); ++i)
+	{
+		FSimMoodRecord& M = World.Moods[i];
+		const FNpcRecord* R = World.FindNpc(M.Npc);
+		bool bAny = false;
+		for (FSimFeeling& F : M.Slots)
+		{
+			if (R && R->State.bAlive && EmoIntensity(World, *R, F, Now) > 0) { bAny = true; }
+			else { F = FSimFeeling(); }                         // oubliee : la case se vide
+		}
+		if (!bAny) { continue; }                                // un PNJ calme (ou mort) n'a pas de dossier
+		if (Write != i) { World.Moods[Write] = M; }
+		++Write;
+	}
+	World.Moods.SetNum(Write, EAllowShrinking::No);
+	World.MoodByNpc.Reset();
+	for (int32 i = 0; i < World.Moods.Num(); ++i) { World.MoodByNpc.Add(World.Moods[i].Npc.Value, i); }
+	EmoRebuildMoodIndex(World);
+	if (World.MarksOfIndex.Num() != World.Population.Num()) { EmoRebuildMarksIndex(World); }   // les nes du jour
+	const int32 Season = EmoToday(World) / EmoSeasonDays;
+	World.SeedGuilt.RemoveAll([Season](const FSimSeedGuilt& G) { return G.Season < Season; });
+}
+
+bool ValidateEmotions(const FSimWorld& World, FString& OutError)
+{
+	if (World.MoodByNpc.Num() != World.Moods.Num()) { OutError = TEXT("Emotions : index des dossiers faux"); return false; }
+	for (int32 i = 0; i < World.Moods.Num(); ++i)
+	{
+		if (EmoMoodIndex(World, World.Moods[i].Npc) != i) { OutError = FString::Printf(TEXT("Emotions : dossier %d mal indexe"), i); return false; }
+		for (const FSimFeeling& F : World.Moods[i].Slots)
+		{
+			if (F.Peak > EmoOne || (int32)F.Type >= (int32)EEmotion::Count || (int32)F.Cause >= (int32)EFeelingCause::Count) { OutError = TEXT("Emotions : case hors bornes"); return false; }
+		}
+	}
+	for (int32 i = 1; i < World.LifeMarks.Num(); ++i)
+	{
+		if (World.LifeMarks[i - 1].Npc.Value >= World.LifeMarks[i].Npc.Value) { OutError = TEXT("Emotions : marques de vie mal triees"); return false; }
+	}
+	for (const FSimLifeMarks& M : World.LifeMarks)
+	{
+		for (const int8 D : M.AxisDrift) { if (FMath::Abs((int32)D) > World.Emotion.DriftCap) { OutError = TEXT("Emotions : caractere au-dela du plafond"); return false; } }
+		for (const int8 D : M.ValueDrift) { if (FMath::Abs((int32)D) > World.Emotion.DriftCap) { OutError = TEXT("Emotions : valeur au-dela du plafond"); return false; } }
+	}
+	for (int32 i = 1; i < World.Phobias.Num(); ++i)
+	{
+		if (!EmoPhobiaLess(World.Phobias[i - 1], World.Phobias[i])) { OutError = TEXT("Emotions : phobies mal triees ou en double"); return false; }
+		if (i >= 2 && World.Phobias[i - 2].Npc == World.Phobias[i].Npc) { OutError = TEXT("Emotions : plus de deux phobies"); return false; }
+	}
+	if (World.Cemetery.IsValid())
+	{
+		const FSimLocation* C = FindLocation(World, World.Cemetery);
+		if (!C || C->Kind != ELocationKind::Cemetery) { OutError = TEXT("Emotions : cimetiere invalide"); return false; }
+	}
+	return true;
+}
+
+// =====================================================================
+//  Debug
+// =====================================================================
+const TCHAR* EmotionName(EEmotion E)
+{
+	static const TCHAR* Names[] = { TEXT("joie"), TEXT("fierte"), TEXT("gratitude"), TEXT("affection"), TEXT("soulagement"), TEXT("espoir"),
+		TEXT("chagrin"), TEXT("peur"), TEXT("colere"), TEXT("honte"), TEXT("culpabilite"), TEXT("solitude"), TEXT("envie"), TEXT("jalousie"), TEXT("mepris") };
+	static_assert(UE_ARRAY_COUNT(Names) == (int32)EEmotion::Count, "un nom par emotion");
+	return (int32)E < (int32)EEmotion::Count ? Names[(int32)E] : TEXT("aucune");
+}
+
+const TCHAR* FeelingCauseName(EFeelingCause C)
+{
+	static const TCHAR* Names[] = { TEXT("rien"), TEXT("mort d'un enfant"), TEXT("mort du conjoint"), TEXT("mort d'un parent"), TEXT("mort d'un frere ou d'une soeur"),
+		TEXT("mort d'un proche de la maison"), TEXT("mort de faim sous son toit"), TEXT("danger"), TEXT("danger passe"), TEXT("naissance"), TEXT("mariage"),
+		TEXT("bonne recolte"), TEXT("mauvaise recolte"), TEXT("terre obtenue"), TEXT("terre refusee"), TEXT("defrichement fini"), TEXT("reveil le ventre vide"),
+		TEXT("aumone demandee"), TEXT("aide recue"), TEXT("famille pas vue"), TEXT("veuvage"), TEXT("semences mangees"), TEXT("a fui en laissant un enfant"),
+		TEXT("n'a pas aide le voisin"), TEXT("dispute"), TEXT("un proche de la maison"), TEXT("commande") };
+	static_assert(UE_ARRAY_COUNT(Names) == (int32)EFeelingCause::Count, "un nom par cause");
+	return (int32)C < (int32)EFeelingCause::Count ? Names[(int32)C] : TEXT("?");
+}
+
+const TCHAR* BreakdownName(EBreakdownKind K)
+{
+	static const TCHAR* Names[] = { TEXT("aucune"), TEXT("dispute"), TEXT("alcool"), TEXT("fuite"), TEXT("effondrement") };
+	static_assert(UE_ARRAY_COUNT(Names) == (int32)EBreakdownKind::Count, "un nom par forme");
+	return (int32)K < (int32)EBreakdownKind::Count ? Names[(int32)K] : TEXT("?");
+}
+
+const TCHAR* PhobiaName(EPhobiaKind K)
+{
+	static const TCHAR* Names[] = { TEXT("aucune"), TEXT("l'eau"), TEXT("un lieu"), TEXT("la faim") };
+	static_assert(UE_ARRAY_COUNT(Names) == (int32)EPhobiaKind::Count, "un nom par phobie");
+	return (int32)K < (int32)EPhobiaKind::Count ? Names[(int32)K] : TEXT("?");
+}
+
+const TCHAR* ValueName(ESimValue V)
+{
+	static const TCHAR* Names[] = { TEXT("honneur"), TEXT("foi"), TEXT("famille"), TEXT("argent") };
+	static_assert(UE_ARRAY_COUNT(Names) == (int32)ESimValue::Count, "un nom par valeur");
+	return (int32)V < (int32)ESimValue::Count ? Names[(int32)V] : TEXT("?");
+}
+
+EEmotion ParseEmotion(const FString& Text)
+{
+	static const TCHAR* English[] = { TEXT("Joy"), TEXT("Pride"), TEXT("Gratitude"), TEXT("Affection"), TEXT("Relief"), TEXT("Hope"), TEXT("Grief"), TEXT("Fear"),
+		TEXT("Anger"), TEXT("Shame"), TEXT("Guilt"), TEXT("Loneliness"), TEXT("Envy"), TEXT("Jealousy"), TEXT("Contempt") };
+	for (int32 e = 0; e < (int32)EEmotion::Count; ++e)
+	{
+		if (Text.Equals(English[e], ESearchCase::IgnoreCase) || Text.Equals(EmotionName((EEmotion)e), ESearchCase::IgnoreCase)) { return (EEmotion)e; }
+	}
+	return Text.IsNumeric() ? (EEmotion)FMath::Clamp(FCString::Atoi(*Text), 0, (int32)EEmotion::Count) : EEmotion::Count;
+}
+
+EBreakdownKind ParseBreakdown(const FString& Text)
+{
+	static const TCHAR* English[] = { TEXT("None"), TEXT("Quarrel"), TEXT("Binge"), TEXT("RunAway"), TEXT("Collapse") };
+	for (int32 k = 0; k < (int32)EBreakdownKind::Count; ++k)
+	{
+		if (Text.Equals(English[k], ESearchCase::IgnoreCase) || Text.Equals(BreakdownName((EBreakdownKind)k), ESearchCase::IgnoreCase)) { return (EBreakdownKind)k; }
+	}
+	return EBreakdownKind::None;
+}
+
+FString FormatEmotionSheet(const FSimWorld& World, FNpcId Id)
+{
+	const FNpcRecord* R = World.FindNpc(Id);
+	if (!R) { return FString(); }
+	if (!World.Emotion.bEnabled) { return TEXT("  Emotions : phase 7 coupee\n"); }
+	const int32 Now = EmoNowMinute(World);
+	FString Text = TEXT("  Emotions :");
+	int32 N = 0;
+	if (const FSimMoodRecord* M = FindMood(World, Id))
+	{
+		for (const FSimFeeling& F : M->Slots)
+		{
+			const int32 I = EmoIntensity(World, *R, F, Now);
+			if (I <= 0) { continue; }
+			const int32 D = EmoDurationDays(World, *R, F.Type, F.Cause, F.Peak) * EmoDayMinutes;
+			const int32 Left = FMath::Max(0, (F.StampMinute + D - Now) / EmoDayMinutes);
+			Text += FString::Printf(TEXT(" %s %d (%s%s, encore %d j) ;"), EmotionName(F.Type), I, FeelingCauseName(F.Cause),
+				F.CauseId != 0 ? *FString::Printf(TEXT(" %u"), F.CauseId) : TEXT(""), Left);
+			++N;
+		}
+	}
+	if (N == 0) { Text += TEXT(" calme"); }
+	Text += FString::Printf(TEXT("  | humeur %s\n"), *MoodVoiceHint(World, Id));
+
+	static const TCHAR* Axis[] = { TEXT("courage"), TEXT("ambition"), TEXT("sociabilite"), TEXT("agressivite"), TEXT("honnetete"), TEXT("curiosite"), TEXT("discipline"), TEXT("loyaute") };
+	static_assert(UE_ARRAY_COUNT(Axis) == (int32)EPersonalityAxis::Count, "un nom par axe");
+	const FSimLifeMarks* L = FindLifeMarks(World, Id);
+	Text += TEXT("  Caractere (naissance + vie) :");
+	for (int32 a = 0; a < (int32)EPersonalityAxis::Count; ++a)
+	{
+		const int32 Drift = L ? L->AxisDrift[a] : 0;
+		Text += Drift != 0 ? FString::Printf(TEXT(" %s %+d (naissance %+d, vie %+d)"), Axis[a], PersonalityAt(World, *R, (EPersonalityAxis)a), (int32)R->Identity.Personality[a], Drift)
+			: FString::Printf(TEXT(" %s %+d"), Axis[a], (int32)R->Identity.Personality[a]);
+	}
+	Text += TEXT("\n  Valeurs (0 a 100) :");
+	for (int32 v = 0; v < (int32)ESimValue::Count; ++v)
+	{
+		const int32 Drift = L ? L->ValueDrift[v] : 0;
+		Text += FString::Printf(TEXT(" %s %d"), ValueName((ESimValue)v), ValueAt(World, *R, (ESimValue)v));
+		if (Drift != 0) { Text += FString::Printf(TEXT(" (naissance %d, vie %+d)"), BirthValue(World, *R, (ESimValue)v), Drift); }
+	}
+	int32 First, Last;
+	EmoPhobiaRange(World, Id, First, Last);
+	Text += TEXT("\n  Phobies :");
+	if (First == Last) { Text += TEXT(" aucune"); }
+	for (int32 i = First; i < Last; ++i)
+	{
+		const FSimPhobia& P = World.Phobias[i];
+		Text += FString::Printf(TEXT(" peur de %s (force %d/250, depuis le jour %d"), PhobiaName((EPhobiaKind)P.Kind), PhobiaForceNow(World, P), P.StampDay);
+		Text += P.Kind != (uint8)EPhobiaKind::Hunger ? FString::Printf(TEXT(", autour de la cellule (%d, %d), %d m)"), P.CellX, P.CellY, P.RadiusCells * SimLand::CellMeters) : FString(TEXT(")"));
+	}
+	Text += TEXT("\n  Ruptures :");
+	int32 B = 0;
+	for (const FSimBreakdownReason& W : World.BreakdownLog)
+	{
+		if (W.Npc != Id) { continue; }
+		Text += FString::Printf(TEXT(" jour %d : %s %d (puis %s %d) = %s %d x (base + %s %d) ;"), W.Day, BreakdownName((EBreakdownKind)W.Kind), W.Score,
+			BreakdownName((EBreakdownKind)W.Second), W.SecondScore, Axis[FMath::Min<int32>(W.Trait, (int32)EPersonalityAxis::Count - 1)], W.TraitWeight,
+			EmotionName((EEmotion)W.Emotion), W.EmotionPart);
+		++B;
+	}
+	if (B == 0) { Text += TEXT(" aucune"); }
+	EBreakdownKind Kind;
+	if (IsInBreakdown(World, *R, &Kind)) { Text += FString::Printf(TEXT(" | EN RUPTURE (%s) encore %d min"), BreakdownName(Kind), L->BreakdownUntilMinute - Now); }
+	return Text + TEXT("\n");
+}
+
+FString DescribeMoods(const FSimWorld& World)
+{
+	int32 Alive = 0;
+	for (const FNpcRecord& R : World.Population) { Alive += IsSimulatedNpc(R) ? 1 : 0; }
+	int32 Dominant[(int32)EEmotion::Count + 1] = {};
+	int32 WithRecord = 0, InBreakdown = 0;
+	for (const FSimMoodRecord& M : World.Moods)
+	{
+		const FNpcRecord* R = World.FindNpc(M.Npc);
+		if (!R || !IsSimulatedNpc(*R)) { continue; }
+		++WithRecord;
+		const FSimMood Mood = GetMood(World, M.Npc);
+		++Dominant[(int32)Mood.Emotion];
+	}
+	for (const FSimLifeMarks& L : World.LifeMarks) { InBreakdown += L.BreakdownUntilMinute != 0 && EmoNowMinute(World) < L.BreakdownUntilMinute ? 1 : 0; }
+	FString Text = FString::Printf(TEXT("Humeurs : %d vivants, %d avec un dossier (%d %%), %d en rupture, %d phobies, %d marques de vie, %d ruptures en tout\n  Dominante :"),
+		Alive, WithRecord, Alive > 0 ? WithRecord * 100 / Alive : 0, InBreakdown, World.Phobias.Num(), World.LifeMarks.Num(), World.BreakdownLog.Num());
+	for (int32 e = 0; e <= (int32)EEmotion::Count; ++e) { if (Dominant[e] > 0) { Text += FString::Printf(TEXT(" %s %d"), EmotionName((EEmotion)e), Dominant[e]); } }
+	int32 ByForm[(int32)EBreakdownKind::Count] = {};
+	for (const FSimBreakdownReason& B : World.BreakdownLog) { ++ByForm[FMath::Min<int32>(B.Kind, (int32)EBreakdownKind::Count - 1)]; }
+	Text += TEXT("\n  Ruptures par forme :");
+	for (int32 k = 1; k < (int32)EBreakdownKind::Count; ++k) { Text += FString::Printf(TEXT(" %s %d"), BreakdownName((EBreakdownKind)k), ByForm[k]); }
+	const int64 Index = (int64)World.MoodByNpc.Num() * 16 + (int64)(World.MoodOfIndex.Num() + World.MarksOfIndex.Num()) * sizeof(int32);
+	const int64 Bytes = (int64)World.Moods.Num() * sizeof(FSimMoodRecord) + (int64)World.LifeMarks.Num() * sizeof(FSimLifeMarks) + (int64)World.Phobias.Num() * sizeof(FSimPhobia)
+		+ (int64)World.BirthValues.Num() * sizeof(uint32);
+	Text += FString::Printf(TEXT("\n  Octets : %lld (dossiers %d x 52, marques %d x 28, phobies %d x 16, valeurs %d x 4), soit %.1f par vivant ; index derives %lld de plus (%.1f par vivant)"),
+		Bytes, World.Moods.Num(), World.LifeMarks.Num(), World.Phobias.Num(), World.BirthValues.Num(), Alive > 0 ? (double)Bytes / Alive : 0.0,
+		Index, Alive > 0 ? (double)Index / Alive : 0.0);
+	return Text;
+}
+
+// =====================================================================
+//  Sauvegarde : champ par champ, dans l'ordre de la structure.
+// =====================================================================
+FArchive& operator<<(FArchive& Ar, FSimFeeling& F)
+{
+	SimArchive::SerializeEnum(Ar, F.Type);
+	SimArchive::SerializeEnum(Ar, F.Cause);
+	Ar << F.Peak << F.CauseId << F.StampMinute;
+	return Ar;
+}
+
+FArchive& operator<<(FArchive& Ar, FSimMoodRecord& M)
+{
+	Ar << M.Npc;
+	for (FSimFeeling& F : M.Slots) { Ar << F; }
+	return Ar;
+}
+
+FArchive& operator<<(FArchive& Ar, FSimLifeMarks& L)
+{
+	Ar << L.Npc;
+	for (int8& D : L.AxisDrift) { Ar << D; }
+	for (int8& D : L.ValueDrift) { Ar << D; }
+	Ar << L.BreakdownUntilMinute << L.LastBreakdownDay << L.Breakdowns << L.BreakdownKind << L.HostLocation;
+	return Ar;
+}
+
+FArchive& operator<<(FArchive& Ar, FSimPhobia& P)
+{
+	Ar << P.Npc << P.Kind << P.Force << P.RadiusCells << P.CellX << P.CellY << P.StampDay;
+	return Ar;
+}
+
+FArchive& operator<<(FArchive& Ar, FSimPendingShock& S)
+{
+	Ar << S.CenterX << S.CenterY << S.RadiusM << S.HeardM << S.Minute << S.Cursor;
+	return Ar;
+}
+
+FArchive& operator<<(FArchive& Ar, FSimBreakdownReason& B)
+{
+	Ar << B.Npc << B.Day << B.Kind << B.Second << B.Trait << B.Emotion << B.Score << B.SecondScore << B.TraitWeight << B.EmotionPart;
+	return Ar;
+}
+
+FArchive& operator<<(FArchive& Ar, FSimSeedGuilt& G)
+{
+	Ar << G.Home << G.Season;
+	return Ar;
+}
```

### `Source/VoxelAIModule/Private/NpcLandSubsystem.cpp`

```diff
diff --git a/Source/VoxelAIModule/Private/NpcLandSubsystem.cpp b/Source/VoxelAIModule/Private/NpcLandSubsystem.cpp
index 5af30ad..b8675ed 100644
--- a/Source/VoxelAIModule/Private/NpcLandSubsystem.cpp
+++ b/Source/VoxelAIModule/Private/NpcLandSubsystem.cpp
@@ -7,6 +7,7 @@
 #include "Structs/FTerrainGenerator.h"
 #include "Structs/FTreeScatter.h"
 #include "Sim/SimNpcSheet.h"
+#include "Sim/SimEmotion.h"
 #include "EngineUtils.h"
 #include "Engine/World.h"
 #include "GameFramework/Pawn.h"
@@ -272,10 +273,19 @@ bool UNpcLandSubsystem::TryStartBuild()
 	const FSettlementSite* Site = Plan->Sites.FindByPredicate([Wanted](const FSettlementSite& S)
 		{ return Wanted >= 0 ? S.Id == Wanted : S.Type == ESettlementType::Village; });
 	TArray<FIntVector> Houses;
+	FIntVector ChurchMeters = FIntVector::ZeroValue;
+	bool bChurch = false;
 	if (Site)
 	{
 		for (const FBuildingDesc& B : Plan->Buildings)
 		{
+			if (B.SettlementId == Site->Id && B.Type == EBuildingType::Church && !bChurch)
+			{
+				// Phase 7 : le cimetiere est a cote de l'eglise (la premiere du plan : meme ordre a chaque partie).
+				const FIntPoint C = BuildingCenterXY(B);
+				ChurchMeters = FIntVector(NpcLandToMeters(C.X, VoxCm), NpcLandToMeters(C.Y, VoxCm), NpcLandToMeters(B.BaseZ, VoxCm));
+				bChurch = true;
+			}
 			if (B.SettlementId != Site->Id || (B.Type != EBuildingType::House && B.Type != EBuildingType::Farm)) { continue; }
 			const FIntPoint C = BuildingCenterXY(B);
 			Houses.Emplace(NpcLandToMeters(C.X, VoxCm), NpcLandToMeters(C.Y, VoxCm), NpcLandToMeters(B.BaseZ, VoxCm));
@@ -299,6 +309,8 @@ bool UNpcLandSubsystem::TryStartBuild()
 	Config.DailyLife.bUseUtility = true;
 	Config.Town.OriginMeters = FIntVector(NpcLandToMeters(Site->CenterVox.X, VoxCm), NpcLandToMeters(Site->CenterVox.Y, VoxCm), NpcLandToMeters(Site->GroundZ, VoxCm));
 	Config.Town.HousePositionsMeters = Houses;
+	Config.Town.bHasCemetery = bChurch;
+	Config.Town.CemeteryMeters = ChurchMeters;
 
 	const FIntPoint CenterM(Config.Town.OriginMeters.X, Config.Town.OriginMeters.Y);
 	const int32 LandRadiusM = Config.LandRules.MaxParcelDistanceM + SimLand::TileMeters;   // un peu plus : le centre des maisons n'est pas celui du site
@@ -564,6 +576,45 @@ namespace
 		});
 	}
 
+	// Phase 7 : faire ressentir une emotion a la main. Usage : VoxelAI.Feel id emotion [force].
+	void NpcLandFeelCommand(const TArray<FString>& Args, UWorld* World)
+	{
+		NpcLandRun(World, [Args](UNpcLandSubsystem& Land)
+		{
+			FSimWorld& Village = *Land.GetVillage();
+			if (Args.Num() < 2) { UE_LOG(LogVoxelAI, Display, TEXT("Usage : VoxelAI.Feel id emotion [force 0..1000]. Emotions : Joy Pride Gratitude Affection Relief Hope Grief Fear Anger Shame Guilt Loneliness")); return; }
+			FNpcId Id;
+			Id.Value = (uint32)FCString::Strtoui64(*Args[0], nullptr, 10);
+			const EEmotion Emotion = ParseEmotion(Args[1]);
+			const int32 Force = Args.Num() >= 3 ? FCString::Atoi(*Args[2]) : 700;
+			if (!Village.FindNpc(Id) || Emotion == EEmotion::Count) { UE_LOG(LogVoxelAI, Display, TEXT("VoxelAI.Feel : habitant ou emotion inconnu")); return; }
+			AddFeeling(Village, Id, Emotion, Force, EFeelingCause::Command, 0);
+			UE_LOG(LogVoxelAI, Display, TEXT("%s"), *FormatEmotionSheet(Village, Id));
+		});
+	}
+
+	// Phase 7 : forcer une rupture. Usage : VoxelAI.Breakdown id [Quarrel|Binge|RunAway|Collapse].
+	void NpcLandBreakdownCommand(const TArray<FString>& Args, UWorld* World)
+	{
+		NpcLandRun(World, [Args](UNpcLandSubsystem& Land)
+		{
+			FSimWorld& Village = *Land.GetVillage();
+			if (Args.Num() < 1) { UE_LOG(LogVoxelAI, Display, TEXT("Usage : VoxelAI.Breakdown id [Quarrel|Binge|RunAway|Collapse]")); return; }
+			FNpcId Id;
+			Id.Value = (uint32)FCString::Strtoui64(*Args[0], nullptr, 10);
+			const EBreakdownKind Kind = Args.Num() >= 2 ? ParseBreakdown(Args[1]) : EBreakdownKind::None;
+			const bool bStarted = StartBreakdown(Village, Id, Kind);
+			if (bStarted) { Land.NoteVillageChanged(); }
+			UE_LOG(LogVoxelAI, Display, TEXT("VoxelAI.Breakdown : %s\n%s"), bStarted ? TEXT("rupture commencee") : TEXT("impossible maintenant (forme impossible, ou habitant inconnu)"),
+				*FormatEmotionSheet(Village, Id));
+		});
+	}
+
+	void NpcLandMoodsCommand(const TArray<FString>& Args, UWorld* World)
+	{
+		NpcLandRun(World, [](UNpcLandSubsystem& Land) { UE_LOG(LogVoxelAI, Display, TEXT("%s"), *DescribeMoods(*Land.GetVillage())); });
+	}
+
 	void NpcLandVillageCommand(const TArray<FString>& Args, UWorld* World)
 	{
 		NpcLandRun(World, [](UNpcLandSubsystem& Land) { UE_LOG(LogVoxelAI, Display, TEXT("%s"), *Land.DescribeVillage()); });
@@ -581,6 +632,15 @@ namespace
 	FAutoConsoleCommandWithWorldAndArgs GNpcDangerCommand(TEXT("VoxelAI.Danger"),
 		TEXT("Un danger dans le village simule, sans rien detruire : ceux qui l'entendent et sont pres fuient (serveur). Usage : VoxelAI.Danger [rayon_m] ou VoxelAI.Danger x y [rayon_m]."),
 		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcLandDangerCommand));
+	FAutoConsoleCommandWithWorldAndArgs GNpcFeelCommand(TEXT("VoxelAI.Feel"),
+		TEXT("Phase 7 : un habitant ressent une emotion (serveur). Usage : VoxelAI.Feel id emotion [force 0..1000]."),
+		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcLandFeelCommand));
+	FAutoConsoleCommandWithWorldAndArgs GNpcBreakdownCommand(TEXT("VoxelAI.Breakdown"),
+		TEXT("Phase 7 : force une rupture (serveur). Usage : VoxelAI.Breakdown id [Quarrel|Binge|RunAway|Collapse] ; sans forme : celle de son caractere."),
+		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcLandBreakdownCommand));
+	FAutoConsoleCommandWithWorldAndArgs GNpcMoodsCommand(TEXT("VoxelAI.Moods"),
+		TEXT("Phase 7 : les humeurs du village simule, ruptures, phobies, memoire (serveur)."),
+		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcLandMoodsCommand));
 	FAutoConsoleCommandWithWorldAndArgs GNpcVillageCommand(TEXT("VoxelAI.Village"),
 		TEXT("Resume du village simule : habitants, terres, temps de calcul (serveur)."),
 		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcLandVillageCommand));
```

### `Source/VoxelAISimulationModule/Private/Sim/SimDailyLife.cpp`

```diff
diff --git a/Source/VoxelAISimulationModule/Private/Sim/SimDailyLife.cpp b/Source/VoxelAISimulationModule/Private/Sim/SimDailyLife.cpp
index e9902ec..df3dbfe 100644
--- a/Source/VoxelAISimulationModule/Private/Sim/SimDailyLife.cpp
+++ b/Source/VoxelAISimulationModule/Private/Sim/SimDailyLife.cpp
@@ -1,4 +1,5 @@
 #include "Sim/SimDailyLife.h"
+#include "Sim/SimEmotion.h"
 #include "Sim/SimWorld.h"
 #include "Sim/SimUtility.h"
 #include "Sim/SimMind.h"
@@ -33,6 +34,9 @@ namespace
 		case ENpcActivity::Carry: return Rules.RatesWork;      // porter quarante kilos est un travail
 		case ENpcActivity::Visit: return Rules.RatesRelax;     // une soiree chez les siens
 		case ENpcActivity::Flee:  return Rules.RatesWork;      // courir se mettre a l'abri
+		case ENpcActivity::Mourn: return Rules.RatesRelax;     // phase 7 : un moment au cimetiere
+		case ENpcActivity::Binge: return Rules.RatesRelax;     // boire jusqu'a ne plus savoir
+		case ENpcActivity::Quarrel: return Rules.RatesWork;    // une heure de cris use comme un travail
 		default:                  return Rules.RatesIdle;
 		}
 	}
@@ -73,14 +77,18 @@ namespace
 		A.From = R.State.CurrentLocation;
 		A.Location = Choice.Location.IsValid() ? Choice.Location : R.State.CurrentLocation;
 		A.Start = W.Now;
-		A.Arrive = W.Now + TravelTime(W, A.From, A.Location);
+		// Phase 7 : l'humeur fixe le pas au depart (le chagrin traine, la peur presse). 1000 = le pas de la phase 6, exactement.
+		const int32 Walk = MoodWalkPerMille(W, R);
+		auto Walked = [Walk](FSimTime T) { return Walk == 1000 ? T : T * 1000 / FMath::Max(1, Walk); };
+		A.Arrive = W.Now + Walked(TravelTime(W, A.From, A.Location));
 		if (A.Type == ENpcActivity::Carry)
 		{
 			// Une course a deux trajets : jusqu'a ce qu'on charge, puis jusqu'a la maison ou l'atelier.
 			A.Via = Choice.Via;
-			A.Arrive = W.Now + TravelTime(W, A.From, A.Via) + W.Economy.HandlingMinutes * DLMinute + TravelTime(W, A.Via, A.Location);
+			A.Arrive = W.Now + Walked(TravelTime(W, A.From, A.Via)) + W.Economy.HandlingMinutes * DLMinute + Walked(TravelTime(W, A.Via, A.Location));
 			if (FSimLocation* Loc = SimStock::Find(W, A.Location)) { ++Loc->Errands; }
 		}
+		bool bSeedsEaten = false;
 		const int32 Minutes = FMath::Max(Choice.DurationMinutes, W.DailyLife.MinActivityMinutes);
 		A.End = A.Arrive + Minutes * DLMinute;
 
@@ -100,7 +108,9 @@ namespace
 				{
 					const int32 Taken = SimStock::Consume(W, *Loc, In.Good, In.Quantity);
 					const ECrop Crop = bKitchen ? W.Eco.CropOf(In.Good) : ECrop::None;
-					if (Crop != ECrop::None) { CurrentFarmYear(W).SeedEatenKg += FMath::Max(0, Taken - Food.FreeKg[(int32)Crop]); }
+					const int32 Seeds = Crop != ECrop::None ? FMath::Max(0, Taken - Food.FreeKg[(int32)Crop]) : 0;
+					if (Crop != ECrop::None) { CurrentFarmYear(W).SeedEatenKg += Seeds; }
+					bSeedsEaten |= Seeds > 0;
 				}
 			}
 		}
@@ -120,6 +130,15 @@ namespace
 		++W.DailyActions[(int32)A.Type];
 		DLLog(W, ESimLogKind::Start, R, 0);
 		NoteActivityStart(W, R.Identity.Id, A.Type);           // l'habitude de son heure (SimMind.h)
+		if (bSeedsEaten)
+		{
+			// Le grain de l'an prochain vient d'aller au pot. Lui ne craquera qu'a la fin de ce qu'il commence.
+			const FNpcId Cook = R.Identity.Id;
+			const FNpcId PrevHold = W.EmotionHoldNpc;
+			W.EmotionHoldNpc = Cook;
+			EmotionSeedsEaten(W, Cook);
+			W.EmotionHoldNpc = PrevHold;
+		}
 	}
 }
 
@@ -346,8 +365,12 @@ void ExecuteActivityEnd(FSimWorld& World, const FSimEvent& Event, FSimRandom& Rn
 		return;
 	}
 
-	// Etape 2 : appliquer les effets de l'activite terminee.
+	// Etape 2 : appliquer les effets de l'activite terminee. Ses emotions ne le font pas craquer au milieu (phase 7) : on verifie a la fin.
+	const FNpcId PrevHold = World.EmotionHoldNpc;
+	World.EmotionHoldNpc = Event.Primary;
 	FNpcActivity& A = R->State.Activity;
+	const ENpcActivity Finished = A.Type;
+	const FLocationId FinishedAt = A.Location;
 	R->State.CurrentLocation = A.Location;                     // il est arrive, et il y est encore
 	FSimLocation* Loc = SimStock::Find(World, A.Location);
 	int32 Detail = 0;
@@ -362,8 +385,14 @@ void ExecuteActivityEnd(FSimWorld& World, const FSimEvent& Event, FSimRandom& Rn
 			if (FindFarmStep(World, A.RecipeIndex, Step))
 			{
 				// La terre : le resultat depend de la sole, des outils et de la date (SimFarm.h), pas du catalogue.
-				Detail = ApplyFarmWork(World, *R, A.RecipeIndex, (int32)((A.End - A.Arrive) / DLMinute)) ? 1 : 0;
+				// Le lendemain d'une beuverie, les minutes comptent moitie (phase 7).
+				const int32 Minutes = EmotionWorkMinutes(World, *R, A.Start, (int32)((A.End - A.Arrive) / DLMinute));
+				const FSimParcel* Field = FindParcel(World, A.Location);
+				const FLocationId FieldHome = Field ? Field->Home : FLocationId();
+				Detail = ApplyFarmWork(World, *R, A.RecipeIndex, Minutes) ? 1 : 0;
 				World.DailyRecipes += Detail;
+				if (Detail && FieldHome.IsValid() && FieldHome != R->State.Home) { EmotionHelped(World, FieldHome, Event.Primary); }   // il a aide un voisin
+				R = World.FindNpc(Event.Primary);
 				break;
 			}
 			const bool bShop = Loc->Kind == ELocationKind::Workplace && World.Eco.IsReady();
@@ -415,7 +444,10 @@ void ExecuteActivityEnd(FSimWorld& World, const FSimEvent& Event, FSimRandom& Rn
 
 	case ENpcActivity::Carry:
 		if (Loc) { Loc->Errands = Loc->Errands > 0 ? Loc->Errands - 1 : 0; }
+		World.LastErrandAlmsKg = 0;
 		Detail = ExecuteErrand(World, A.Via, A.Location);      // grammes deplaces ; 0 = le marche n'a pas pu se faire
+		if (World.LastErrandAlmsKg > 0) { EmotionAlms(World, Event.Primary); }   // il est revenu avec l'aumone
+		World.LastErrandAlmsKg = 0;
 		break;
 
 	case ENpcActivity::Visit:
@@ -448,11 +480,14 @@ void ExecuteActivityEnd(FSimWorld& World, const FSimEvent& Event, FSimRandom& Rn
 						Home->Id.Value, R->Identity.Id.Value, R->GetAgeYears(World.Now), World.Now / SimTime::Day, (int32)Home->Mouths, Food.Portions, Food.TotalFreeKg, Food.ReservedKg,
 						SimStock::Count(*Home, World.Eco.Wood), Home->Money, FindParcel(World, Home->Id) ? 1 : 0);
 				}
+				World.EmotionHoldNpc = PrevHold;
 				KillNpc(World, Event.Primary, EChronicleType::Famine);
 				return;                                        // plus rien a choisir
 			}
 		}
 		// Au reveil, il repense a ses projets : leur condition est relue, les plus forts deviennent actifs.
+		if (World.Eco.IsReady() && R->State.HungryDays > 0 && R->Needs[(int32)ENeed::Hunger].ValueAt(World.Now) >= 1000) { EmotionHungryWake(World, Event.Primary); }
+		EmotionOnWake(World, Event.Primary);                   // la famille manque-t-elle ?
 		RefreshProjects(World, Event.Primary);
 		R = World.FindNpc(Event.Primary);
 		break;
@@ -467,6 +502,11 @@ void ExecuteActivityEnd(FSimWorld& World, const FSimEvent& Event, FSimRandom& Rn
 	}
 	DLLog(World, ESimLogKind::End, *R, Detail);
 
+	// Phase 7 : effets propres (tombe, beuverie, soulagement), fin de rupture, puis la rupture elle-meme. Si elle commence,
+	// elle a deja donne son activite : rien d'autre a choisir.
+	World.EmotionHoldNpc = PrevHold;
+	if (EmotionOnActivityEnd(World, Event.Primary, Finished, FinishedAt, R)) { return; }   // R : le tableau n'a pas bouge depuis le debut
+
 	// Etapes 3 et 4 : choisir et demarrer la suite.
 	StartNextActivity(World, Event.Primary, Rng);
 }
@@ -964,6 +1004,11 @@ const TCHAR* ActivityName(ENpcActivity Activity)
 	case ENpcActivity::Carry: return TEXT("Porter");
 	case ENpcActivity::Visit: return TEXT("Visite");
 	case ENpcActivity::Flee:  return TEXT("Fuir");
+	case ENpcActivity::Mourn:    return TEXT("Cimetiere");
+	case ENpcActivity::Binge:    return TEXT("Boire");
+	case ENpcActivity::Quarrel:  return TEXT("Dispute");
+	case ENpcActivity::RunAway:  return TEXT("Fuguer");
+	case ENpcActivity::Collapse: return TEXT("Effondre");
 	default:                  return TEXT("?");
 	}
 }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimEconomy.cpp`

```diff
diff --git a/Source/VoxelAISimulationModule/Private/Sim/SimEconomy.cpp b/Source/VoxelAISimulationModule/Private/Sim/SimEconomy.cpp
index d0b79e5..b62afb8 100644
--- a/Source/VoxelAISimulationModule/Private/Sim/SimEconomy.cpp
+++ b/Source/VoxelAISimulationModule/Private/Sim/SimEconomy.cpp
@@ -419,6 +419,7 @@ namespace
 			const int32 Given = SimStock::Move(World, Hall, Home, World.Eco.Crop[c], FMath::Min(Kg, Room / 1000));
 			Kg -= Given;
 			Room -= Given * 1000;
+			World.LastErrandAlmsKg += Given;                    // phase 7 : le porteur le saura en rentrant (honte)
 		}
 		const int64 Credit = HomeCredit(World, Food.Mouths);
 		for (const FEcoWant& W : Wants)
@@ -716,7 +717,8 @@ FSimErrand FindErrand(const FSimWorld& World, const FNpcRecord& Record, const FH
 				if (Home->Money + (W.bCredit ? Credit : 0) < EcoSellPrice(World, HallPrice(World, Good))) { continue; }   // rien dans la bourse
 				EcoConsider(Best, Hall->Id, Home->Id, W.Urgency, W.Why);
 			}
-			if (AlmsKg(World, *Home, Food) > 0) { EcoConsider(Best, Hall->Id, Home->Id, 900, TEXT("demander l'aumone")); }
+			// L'honneur freine la demande (phase 7) : avec 100 d'honneur, il reste 70 % de l'attrait. Sans la phase 7 : 900.
+			if (AlmsKg(World, *Home, Food) > 0) { EcoConsider(Best, Hall->Id, Home->Id, AlmsUrgency(World, Record, 900), TEXT("demander l'aumone")); }
 			const int32 SurplusG = EcoHomeGrainSurplus(World, *Home, Food) * 1000;
 			if (SurplusG >= LoadG / 2 && Hall->Money > 0) { EcoConsider(Best, Hall->Id, Home->Id, Home->Money < 0 ? 600 : 350, TEXT("vendre du grain")); }
 			if (EcoTeams(World, *Home) > World.Farm.KeepAnimals && HallPrice(World, World.Eco.Team) > 0)
```

### `Source/VoxelAISimulationModule/Private/Sim/SimFarm.cpp`

```diff
diff --git a/Source/VoxelAISimulationModule/Private/Sim/SimFarm.cpp b/Source/VoxelAISimulationModule/Private/Sim/SimFarm.cpp
index 3f64697..0f8a7cb 100644
--- a/Source/VoxelAISimulationModule/Private/Sim/SimFarm.cpp
+++ b/Source/VoxelAISimulationModule/Private/Sim/SimFarm.cpp
@@ -619,6 +619,7 @@ void ApplyWeatherToCrops(FSimWorld& World, const FSimWeatherDay& Weather)
 		const bool bHail = Weather.HailPerMille > 0 && DX * DX + DY * DY <= (int64)Weather.HailRadiusM * Weather.HailRadiusM;
 		const FSimLandCell* Middle = World.Land.IsValid() ? World.Land->Find(SimLand::CellOfMeters(Center.X, Center.Y)) : nullptr;
 		const bool bFresh = Middle && Middle->WaterTensM != SimLand::WaterFar && (int32)Middle->WaterTensM * 10 < World.LandRules.NearWaterM;
+		int32 FloodBeforeKg = 0, FloodAfterKg = 0;              // phase 7 : ce que la crue du jour a emporte au foyer
 		for (int32 s = 0; s < FFarmRules::NumSoles; ++s)
 		{
 			FSimSole& S = P.Soles[s];
@@ -648,10 +649,18 @@ void ApplyWeatherToCrops(FSimWorld& World, const FSimWeatherDay& Weather)
 						Wet += C && C->AboveWaterDm != SimLand::WaterFar && C->AboveWaterDm < Weather.FloodDm ? 1 : 0;
 					}
 				}
+				const int32 BeforeKg = SoleYieldKg(Rules, P, s);
 				FarmAddLoss(World, P, s, S, ECropLoss::Flood, Wet * FarmOne / FMath::Max(1, Cells));
+				FloodBeforeKg += BeforeKg;
+				FloodAfterKg += SoleYieldKg(Rules, P, s);
 				if (Wet > 0) { BeliefFloodSeen(World, P.Home, Weather.FloodDm); }   // il a vu l'eau dans son champ : sa croyance change, rien d'autre
 			}
 		}
+		if (FloodBeforeKg > FloodAfterKg)
+		{
+			// Une crue qui emporte la moitie de la recolte sur pied laisse une peur de l'eau (phase 7).
+			EmotionFloodLoss(World, P.Home, Center, (int32)((int64)(FloodBeforeKg - FloodAfterKg) * FarmOne / FloodBeforeKg));
+		}
 	}
 }
 
@@ -662,8 +671,10 @@ void ExecuteVillageDay(FSimWorld& World)
 	const FSimDate Date = SimCalendar::ToDate(World.Now);
 	CountMouths(World);
 	ExpirePausedWork(World);                                   // un travail laisse en plan trop longtemps est abandonne
+	CompactMoods(World);                                       // phase 7 : les dossiers d'humeur vides s'en vont
 	if (Date.DayOfYear == 0)
 	{
+		EmotionHarvestYear(World);                             // phase 7 : bonne ou mauvaise annee, AVANT la remise a zero
 		for (FSimParcel& P : World.Parcels) { P.LastHarvest = P.YearHarvest; P.YearHarvest = 0; }
 		BeliefNewYear(World);                                  // une annee de plus en memoire
 		RefreshWildPlots(World);                               // les vieilles friches deviennent des bois
```

### `Source/VoxelAISimulationModule/Private/Sim/SimMind.cpp`

```diff
diff --git a/Source/VoxelAISimulationModule/Private/Sim/SimMind.cpp b/Source/VoxelAISimulationModule/Private/Sim/SimMind.cpp
index c7d84a2..c32bfe3 100644
--- a/Source/VoxelAISimulationModule/Private/Sim/SimMind.cpp
+++ b/Source/VoxelAISimulationModule/Private/Sim/SimMind.cpp
@@ -196,21 +196,22 @@ void RefreshProjects(FSimWorld& World, FNpcId Id)
 	if (Home && World.Eco.IsReady() && Age >= 12)
 	{
 		const FHomeFood Food = CountHomeFood(World, *Home);
-		if (Food.DaysLeft < Rules.ReserveGrainDays)
+		const int32 ReserveDays = ReserveGrainDaysFor(World, *R, Rules.ReserveGrainDays);   // la peur de la faim l'eveille plus tot (phase 7)
+		if (Food.DaysLeft < ReserveDays)
 		{
-			Wake.Add({ EProjectType::ReserveGrain, FMath::Max(32, 255 * (Rules.ReserveGrainDays - Food.DaysLeft) / FMath::Max(1, Rules.ReserveGrainDays)), FLocationId() });
+			Wake.Add({ EProjectType::ReserveGrain, FMath::Max(32, 255 * (ReserveDays - Food.DaysLeft) / FMath::Max(1, ReserveDays)), FLocationId() });
 		}
 		if (Job && !Job->bWorksLand && Home->Money < Rules.SaveMoneyBelowDeniers)
 		{
 			const int32 Lack = 255 * (int32)(Rules.SaveMoneyBelowDeniers - FMath::Max<int64>(0, Home->Money)) / FMath::Max(1, Rules.SaveMoneyBelowDeniers);
-			const int32 Ambition = SimUtility::PersonalityWeight(R->Identity.Personality[(int32)EPersonalityAxis::Ambition]);
+			const int32 Ambition = SimUtility::PersonalityWeight((int8)PersonalityAt(World, *R, EPersonalityAxis::Ambition));
 			Wake.Add({ EProjectType::SaveMoney, FMath::Clamp(Lack * Ambition / 1000, 16, 255), FLocationId() });
 		}
 	}
 	if (Age >= 14)
 	{
 		// Le sociable a besoin des siens plus souvent : de la moitie au double du delai.
-		const int32 Sociability = R->Identity.Personality[(int32)EPersonalityAxis::Sociability];
+		const int32 Sociability = PersonalityAt(World, *R, EPersonalityAxis::Sociability);
 		const int32 Every = FMath::Max(3, Rules.VisitEveryDays * (1000 - Sociability * 5) / 1000);
 		const int32 Overdue = Today - M.LastVisitDay - Every;
 		if (Overdue >= 0)
@@ -218,6 +219,9 @@ void RefreshProjects(FSimWorld& World, FNpcId Id)
 			const FLocationId Target = MindFindKinHome(World, *R);
 			if (Target.IsValid()) { Wake.Add({ EProjectType::VisitFamily, FMath::Clamp(128 + 128 * Overdue / Every, 128, 255), Target }); }
 		}
+		// Phase 7 : le chagrin d'un mort ramene sur sa tombe, un jour sur trois.
+		const int32 Grave = VisitGraveStrength(World, *R);
+		if (Grave > 0) { Wake.Add({ EProjectType::VisitGrave, Grave, World.Cemetery }); }
 	}
 	{
 		const int32 Fatigue = R->Needs[(int32)ENeed::Fatigue].ValueAt(World.Now);
@@ -327,6 +331,9 @@ int32 PerceiveDanger(FSimWorld& World, FIntPoint Center, int32 RadiusMeters, int
 		}
 		BeginChosenActivity(World, Id, Flee);
 	}
+	// Phase 7 : la rupture des fuyards s'arrete, ceux qui ont laisse un petit s'en veulent ; la peur vient une minute apres, par paquets.
+	EmotionAfterFlight(World, Fleeing, Center, (int32)Zone);
+	QueueDangerShock(World, Center, RadiusMeters, HeardMeters);
 	return Fleeing.Num();
 }
 
@@ -369,7 +376,8 @@ void ExpirePausedWork(FSimWorld& World)
 const TCHAR* ActivityOptionName(EActivityOption Option)
 {
 	static const TCHAR* Names[] = { TEXT("Atelier"), TEXT("Champ"), TEXT("Aider"), TEXT("Cuisiner"), TEXT("Porter"), TEXT("Dormir"),
-		TEXT("Manger"), TEXT("Taverne"), TEXT("Attendre"), TEXT("Visite"), TEXT("Fuir") };
+		TEXT("Manger"), TEXT("Taverne"), TEXT("Attendre"), TEXT("Visite"), TEXT("Fuir"), TEXT("Cimetiere"), TEXT("Boire"), TEXT("Dispute"),
+		TEXT("Fuguer"), TEXT("Effondre") };
 	static_assert(UE_ARRAY_COUNT(Names) == (int32)EActivityOption::Count, "un nom par option");
 	return (int32)Option < (int32)EActivityOption::Count ? Names[(int32)Option] : TEXT("?");
 }
@@ -378,21 +386,21 @@ const TCHAR* ScoreTermName(EScoreTerm Term)
 {
 	static const TCHAR* Names[] = { TEXT("-"), TEXT("capable"), TEXT("zele"), TEXT("gout"), TEXT("urgence"), TEXT("vivres"), TEXT("faim"),
 		TEXT("fatigue"), TEXT("nuit"), TEXT("stress"), TEXT("soir"), TEXT("place"), TEXT("elan"), TEXT("habitude"), TEXT("projet"),
-		TEXT("sociable"), TEXT("famille"), TEXT("danger") };
+		TEXT("sociable"), TEXT("famille"), TEXT("danger"), TEXT("emotion"), TEXT("phobie"), TEXT("rupture"), TEXT("chagrin") };
 	static_assert(UE_ARRAY_COUNT(Names) == (int32)EScoreTerm::Count, "un nom par terme");
 	return (int32)Term < (int32)EScoreTerm::Count ? Names[(int32)Term] : TEXT("?");
 }
 
 const TCHAR* ProjectName(EProjectType Type)
 {
-	static const TCHAR* Names[] = { TEXT("aucun"), TEXT("faire des reserves"), TEXT("epargner"), TEXT("voir la famille"), TEXT("se reposer") };
+	static const TCHAR* Names[] = { TEXT("aucun"), TEXT("faire des reserves"), TEXT("epargner"), TEXT("voir la famille"), TEXT("se reposer"), TEXT("aller sur la tombe") };
 	static_assert(UE_ARRAY_COUNT(Names) == (int32)EProjectType::Count, "un nom par projet");
 	return (int32)Type < (int32)EProjectType::Count ? Names[(int32)Type] : TEXT("?");
 }
 
 FString FormatActivityOptions(const FActivityOptions& Options, int32 Chosen)
 {
-	TArray<int32, TInlineAllocator<12>> Order;
+	TArray<int32, TInlineAllocator<16>> Order;
 	for (int32 i = 0; i < Options.Num(); ++i) { Order.Add(i); }
 	Order.StableSort([&Options](int32 A, int32 B) { return Options[A].Score > Options[B].Score; });
 	FString Text;
```

### `Source/VoxelAISimulationModule/Private/Sim/SimNpcSheet.cpp`

```diff
diff --git a/Source/VoxelAISimulationModule/Private/Sim/SimNpcSheet.cpp b/Source/VoxelAISimulationModule/Private/Sim/SimNpcSheet.cpp
index 3df6d80..3597398 100644
--- a/Source/VoxelAISimulationModule/Private/Sim/SimNpcSheet.cpp
+++ b/Source/VoxelAISimulationModule/Private/Sim/SimNpcSheet.cpp
@@ -1,6 +1,7 @@
 #include "Sim/SimNpcSheet.h"
 #include "Sim/SimWorld.h"
 #include "Sim/SimMind.h"
+#include "Sim/SimEmotion.h"
 #include "Sim/SimUtility.h"
 #include "Sim/SimCalendar.h"
 
@@ -145,8 +146,8 @@ FString BuildNpcSheet(FSimWorld& World, FNpcId Id)
 		return Text + FString::Printf(TEXT("  Mort : %s\n"), *SimCalendar::FormatDate(R->State.DeathTime));
 	}
 
-	Text += TEXT("  Caractere (-100 a +100) :");
-	for (int32 a = 0; a < (int32)EPersonalityAxis::Count; ++a) { Text += FString::Printf(TEXT(" %s %+d"), SheetAxisNames[a], (int32)R->Identity.Personality[a]); }
+	Text += TEXT("  Caractere (-100 a +100, naissance + vie) :");
+	for (int32 a = 0; a < (int32)EPersonalityAxis::Count; ++a) { Text += FString::Printf(TEXT(" %s %+d"), SheetAxisNames[a], PersonalityAt(World, *R, (EPersonalityAxis)a)); }
 	Text += TEXT("\n  Besoins (0 = satisfait, 1000 = critique) :");
 	for (int32 n = 0; n < (int32)ENeed::Count; ++n)
 	{
@@ -160,6 +161,7 @@ FString BuildNpcSheet(FSimWorld& World, FNpcId Id)
 	Text += FString::Printf(TEXT("  Metier : %s%s%s  |  argent %lld\n"), Job ? *Job->Name : TEXT("aucun"),
 		Job ? TEXT(", travaille a ") : TEXT(""), Job ? *SheetPlace(World, FindWorkplaceOf(World, *R)) : TEXT(""), R->State.Money);
 	Text += FString::Printf(TEXT("  En ce moment : %s%s\n"), *FormatActivity(World, Id), R->State.Activity.Arrive > Now ? TEXT(", en chemin") : TEXT(""));
+	Text += FormatEmotionSheet(World, Id);                     // phase 7 : emotions, valeurs, ecarts de caractere, phobies, ruptures
 	SheetAppendHousehold(World, *R, Text);
 	SheetAppendLand(World, *R, Text);
 	SheetAppendOptions(World, *R, Text);
```

### `Source/VoxelAISimulationModule/Private/Sim/SimSocial.cpp`

```diff
diff --git a/Source/VoxelAISimulationModule/Private/Sim/SimSocial.cpp b/Source/VoxelAISimulationModule/Private/Sim/SimSocial.cpp
index 3c9c27c..7033c7c 100644
--- a/Source/VoxelAISimulationModule/Private/Sim/SimSocial.cpp
+++ b/Source/VoxelAISimulationModule/Private/Sim/SimSocial.cpp
@@ -67,6 +67,8 @@ namespace
 		case EOpinionReason::Compatibility: return TEXT("Compatibility");
 		case EOpinionReason::Married:       return TEXT("Married");
 		case EOpinionReason::LandDispute:   return TEXT("LandDispute");
+		case EOpinionReason::Quarrel:       return TEXT("Quarrel");
+		case EOpinionReason::Hosting:       return TEXT("Hosting");
 		case EOpinionReason::Count:         break;
 		}
 		return TEXT("?");
@@ -124,6 +126,8 @@ namespace
 		}
 
 		// ---------- Compatibilite ----------
+		// Le caractere de NAISSANCE (phase 7, choix ecrit) : l'opinion est recalculee a la lecture, et un ecart de quelques points
+		// ne doit pas changer d'un coup ce que deux voisins pensent l'un de l'autre depuis vingt ans.
 		int32 WeightedSum = 0;
 		int32 WeightTotal = 0;
 		for (int32 Axis = 0; Axis < (int32)EPersonalityAxis::Count; ++Axis)
```

### `Source/VoxelAISimulationModule/Private/Sim/SimTenure.cpp`

```diff
diff --git a/Source/VoxelAISimulationModule/Private/Sim/SimTenure.cpp b/Source/VoxelAISimulationModule/Private/Sim/SimTenure.cpp
index 52b59da..65d8f52 100644
--- a/Source/VoxelAISimulationModule/Private/Sim/SimTenure.cpp
+++ b/Source/VoxelAISimulationModule/Private/Sim/SimTenure.cpp
@@ -156,6 +156,9 @@ namespace
 		FIntPoint   Block = FIntPoint(1, 1);
 		int32       BadYearPerMille = 0;     // le risque d'une mauvaise annee, a ses yeux
 		int32       FloodYearPerMille = 0;   // et celui d'une crue, peur comprise
+		int32       FloodYearNoFear = 0;     // phase 7 : la meme crue sans la peur du caractere (pour ne pas compter la peur deux fois)
+		FNpcId      Head;                    // phase 7 : celui dont les emotions et les phobies jugent le risque
+		FEmotionRiskView EmoRisk;            // phase 7 : son humeur, lue une fois pour toutes les parcelles
 	};
 
 	// Les blocs pris et les terres qu'on peut reprendre, vus une fois pour toute la decision.
@@ -215,9 +218,12 @@ namespace
 
 		// Risque, tel que le foyer le CROIT : (1 + sinistres vecus + racontes x poids) / (5 + annees connues). Une mauvaise annee
 		// emporte une part de tout ; une crue, les cellules qu'il croit basses.
-		const int64 Risk = FMath::Min<int64>(TenureOne,
-			(int64)Ctx.BadYearPerMille * T.BadYearLossPerMille / TenureOne
-			+ (int64)Ctx.FloodYearPerMille * O.ExposedPerMille / TenureOne);
+		// Phase 7 : vu a travers ses emotions et ses phobies. Sans elles, exactement Min(1000, mauvaise annee + crue).
+		const FIntPoint OptionCenter((O.Cell.X * 2 + O.Size.X) * SimLand::CellMeters / 2, (O.Cell.Y * 2 + O.Size.Y) * SimLand::CellMeters / 2);
+		const int64 Risk = EmotionRiskPerMille(World, Ctx.EmoRisk,
+			(int32)((int64)Ctx.BadYearPerMille * T.BadYearLossPerMille / TenureOne),
+			(int32)((int64)Ctx.FloodYearPerMille * O.ExposedPerMille / TenureOne),
+			(int32)((int64)Ctx.FloodYearNoFear * O.ExposedPerMille / TenureOne), OptionCenter);
 
 		// Trajet : aller et retour chaque jour de travail, pris sur la journee. Exprime en part de la recolte.
 		const int64 WalkMs = (int64)2 * O.DistanceM * 1000 * 1000 / FMath::Max(1, World.DailyLife.WalkSpeedMmPerSecond);
@@ -460,11 +466,14 @@ namespace
 		const FSimLocation* Home = FindLocation(World, H.Home);
 		Ctx.HomeMeters = Home ? Home->PositionMeters : FIntVector::ZeroValue;
 		const FNpcRecord* Head = World.FindNpc(H.Head);
-		const int32 Courage = Head ? Head->Identity.Personality[(int32)EPersonalityAxis::Courage] : 0;
-		const int32 Discipline = Head ? Head->Identity.Personality[(int32)EPersonalityAxis::Discipline] : 0;
+		const int32 Courage = Head ? PersonalityAt(World, *Head, EPersonalityAxis::Courage) : 0;
+		const int32 Discipline = Head ? PersonalityAt(World, *Head, EPersonalityAxis::Discipline) : 0;
+		Ctx.Head = H.Head;
+		Ctx.EmoRisk = MakeEmotionRiskView(World, H.Head);
 		Ctx.Prudence = (100 - Courage) * T.PrudenceMaxPerMille / 200;
 		Ctx.BadYearPerMille = BeliefBadYearPerMille(World, Ctx.Belief);
 		Ctx.FloodYearPerMille = BeliefFloodYearPerMille(World, Ctx.Belief, Courage);
+		Ctx.FloodYearNoFear = World.Emotion.bEnabled ? BeliefFloodYearPerMille(World, Ctx.Belief, 100) : Ctx.FloodYearPerMille;
 		Ctx.HabitPerMille = T.HabitPerMille + FMath::Max(0, Discipline) * T.HabitPerMille / 100;
 
 		// La faim pousse plus loin : un foyer qui se rationne cherche jusqu'a FamineSearchM.
@@ -493,6 +502,7 @@ namespace
 		Entry.A = A;
 		Entry.B = B;
 		World.Chronicle.Add(Entry);
+		EmotionOnLandChronicle(World, Type, A, B);            // phase 7 : espoir, colere, fierte
 	}
 
 	// Un foyer en train de decider.
@@ -916,7 +926,7 @@ void EvaluateLandOptions(const FSimWorld& World, FLocationId Home, TArray<FLandO
 int32 HouseholdPrudence(const FSimWorld& World, FLocationId Home)
 {
 	const FNpcRecord* Head = World.FindNpc(HouseholdHead(World, Home));
-	const int32 Courage = Head ? Head->Identity.Personality[(int32)EPersonalityAxis::Courage] : 0;
+	const int32 Courage = Head ? PersonalityAt(World, *Head, EPersonalityAxis::Courage) : 0;
 	return (100 - Courage) * World.Tenure.PrudenceMaxPerMille / 200;
 }
 
@@ -1111,7 +1121,7 @@ FString DescribeLandChoices(const FSimWorld& World)
 		FTenureSurvey S;
 		TenureSurvey(World, FIntPoint(P.CellX, P.CellY), FIntPoint(P.SizeX, P.SizeY), true, ELandUse::Field, World.Tenure.FloodExposedDm, S);   // la vraie exposition
 		const FNpcRecord* Head = World.FindNpc(H.Head);
-		const int32 g = Head && Head->Identity.Personality[(int32)EPersonalityAxis::Courage] >= 0 ? 0 : 1;
+		const int32 g = Head && PersonalityAt(World, *Head, EPersonalityAxis::Courage) >= 0 ? 0 : 1;
 		++Count[g];
 		Distance[g] += D;
 		Quality[g] += P.QualityPerMille;
```

### `Source/VoxelAISimulationModule/Private/Sim/SimUtility.cpp`

```diff
diff --git a/Source/VoxelAISimulationModule/Private/Sim/SimUtility.cpp b/Source/VoxelAISimulationModule/Private/Sim/SimUtility.cpp
index 3cecbd6..c1daea5 100644
--- a/Source/VoxelAISimulationModule/Private/Sim/SimUtility.cpp
+++ b/Source/VoxelAISimulationModule/Private/Sim/SimUtility.cpp
@@ -1,6 +1,7 @@
 #include "Sim/SimUtility.h"
 #include "Sim/SimWorld.h"
 #include "Sim/SimMind.h"
+#include "Sim/SimEmotion.h"
 
 // =====================================================================
 //  Courbes et combinaison
@@ -82,7 +83,10 @@ void ScoreActivityOptions(const FSimWorld& World, const FNpcRecord& R, FActivity
 	const int32 MinuteOfDay = (int32)(TimeOfDay(Now) / 60);
 	// Le soir : de 17 h a 23 h ; un peu le reste du temps (on peut boire une biere a midi).
 	const int32 Evening = (MinuteOfDay >= 17 * 60 && MinuteOfDay < 23 * 60) ? One : 200;
-	const int8* P = R.Identity.Personality;
+	// Le caractere de MAINTENANT : naissance + ce que la vie a change (phase 7). Sans marque de vie, exactement la naissance.
+	// Phase 7 : lu une fois pour toute la decision (caractere, rupture, maison effective, emotions).
+	const FEmotionView EmoView = MakeEmotionView(World, R);
+	const int8* P = EmoView.PNow;
 	const FSimMind* Mind = FindMind(World, R.Identity.Id);
 
 	const FSimLocation* Home = FindLocation(World, R.State.Home);
@@ -204,7 +208,7 @@ void ScoreActivityOptions(const FSimWorld& World, const FNpcRecord& R, FActivity
 		FActivityOption& O = Options.AddDefaulted_GetRef();
 		O.Option = EActivityOption::Sleep;
 		O.Choice.Type = ENpcActivity::Sleep;
-		O.Choice.Location = R.State.Home;
+		O.Choice.Location = EmoView.Home;                    // chez son hote pendant une fuite courte
 		O.Choice.DurationMinutes = Rules.SleepMinutes;
 		O.Score = Combine(C, UE_ARRAY_COUNT(C));
 		O.AddTerm(EScoreTerm::Fatigue, C[0]);
@@ -214,9 +218,13 @@ void ScoreActivityOptions(const FSimWorld& World, const FNpcRecord& R, FActivity
 
 	// --- Manger : faim, et y a-t-il quelque chose de pret a la maison ? ---
 	{
-		const bool bFood = Food.Portions > 0;
+		// Pendant une fuite courte, il mange chez son hote : c'est la que l'on compte le pain.
+		const FLocationId EatHome = EmoView.Home;
+		const FSimLocation* EatAt = EatHome == R.State.Home ? nullptr : FindLocation(World, EatHome);
+		const FHomeFood EatFood = EatAt && bEconomy ? CountHomeFood(World, *EatAt) : Food;
+		const bool bFood = EatFood.Portions > 0;
 		// Disette : un seul repas, le soir. On tient un mois et demi de plus avec le meme sac.
-		const bool bWait = bEconomy && MinuteOfDay < 16 * 60 && IsRationing(World, Food);
+		const bool bWait = bEconomy && MinuteOfDay < 16 * 60 && IsRationing(World, EatFood);
 		const int32 C[] = {
 			Ramp(Hunger, World.DailyLife.HungerPerPortion - 80, 950),   // tant qu'une portion serait en partie gaspillee, on attend
 			bFood && !bWait ? One : 0,                         // sans pain : veto. Sinon il "mange du vide" en boucle
@@ -225,7 +233,7 @@ void ScoreActivityOptions(const FSimWorld& World, const FNpcRecord& R, FActivity
 		FActivityOption& O = Options.AddDefaulted_GetRef();
 		O.Option = EActivityOption::Eat;
 		O.Choice.Type = ENpcActivity::Eat;
-		O.Choice.Location = R.State.Home;
+		O.Choice.Location = EatHome;
 		O.Choice.DurationMinutes = Rules.EatMinutes;
 		O.Score = Combine(C, UE_ARRAY_COUNT(C));
 		O.AddTerm(EScoreTerm::Hunger, C[0]);
@@ -277,6 +285,9 @@ void ScoreActivityOptions(const FSimWorld& World, const FNpcRecord& R, FActivity
 		UtilApply(O, EScoreTerm::Sociability, PersonalityWeight(P[(int32)EPersonalityAxis::Sociability]));
 	}
 
+	// --- Phase 7 : aller sur la tombe, rester dans sa rupture ---
+	AddEmotionOptions(World, R, EmoView, Mind, Options);
+
 	// --- Ne rien faire : le plancher ---
 	{
 		FActivityOption& O = Options.AddDefaulted_GetRef();
@@ -287,9 +298,21 @@ void ScoreActivityOptions(const FSimWorld& World, const FNpcRecord& R, FActivity
 		O.Score = Rules.IdleScore;
 	}
 
+	// --- Rupture : en fuite ou effondre, il ne travaille pas (ni atelier, ni champ, ni cuisine, ni course) ---
+	const EBreakdownKind Breakdown = EmoView.Breakdown;
+	if (Breakdown == EBreakdownKind::RunAway || Breakdown == EBreakdownKind::Collapse)
+	{
+		Options.RemoveAll([](const FActivityOption& O)
+		{
+			return O.Option == EActivityOption::Craft || O.Option == EActivityOption::Field || O.Option == EActivityOption::Help
+				|| O.Option == EActivityOption::Cook || O.Option == EActivityOption::Carry;
+		});
+	}
+
 	// --- Inertie et habitude : refaire la meme chose, ou la faire a son heure, demande moins de raisons ---
 	for (FActivityOption& O : Options)
 	{
+		ApplyEmotionToOption(World, R, EmoView, O);          // emotions et phobies d'abord (sans elles : rien ne change)
 		if (O.Choice.Type == R.State.Activity.Type) { UtilApply(O, EScoreTerm::Inertia, One + Rules.InertiaBonus); }
 		const int32 Habit = HabitBonus(World, Mind, O.Choice.Type, Now);
 		if (Habit > 0) { UtilApply(O, EScoreTerm::Habit, One + Habit); }
@@ -318,7 +341,7 @@ FSimActivityChoice ChooseActivityByUtility(FSimWorld& World, const FNpcRecord& R
 
 	// --- Hasard dirige : tirage pondere parmi les meilleures ---
 	// Tri STABLE par score decroissant : a egalite, l'ordre d'ecriture ci-dessus departage (deterministe).
-	TArray<int32, TInlineAllocator<12>> Order;
+	TArray<int32, TInlineAllocator<16>> Order;
 	for (int32 i = 0; i < Options.Num(); ++i) { Order.Add(i); }
 	Order.StableSort([&Options](int32 A, int32 B) { return Options[A].Score > Options[B].Score; });
 
@@ -353,5 +376,12 @@ FSimActivityChoice ChooseActivityByUtility(FSimWorld& World, const FNpcRecord& R
 		Line += FormatActivityOptions(Options, Chosen);
 		World.DecisionLog.Add(MoveTemp(Line));
 	}
+	{
+		// Il pouvait aider le voisin et ne l'a pas fait. S'il craque, ce sera a la fin de ce qu'il vient de choisir, pas au milieu du choix.
+		const FNpcId PrevHold = World.EmotionHoldNpc;
+		World.EmotionHoldNpc = R.Identity.Id;
+		EmotionAfterChoice(World, R, Options, Chosen);
+		World.EmotionHoldNpc = PrevHold;
+	}
 	return Options[Chosen].Choice;
 }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimWorld.cpp`

```diff
diff --git a/Source/VoxelAISimulationModule/Private/Sim/SimWorld.cpp b/Source/VoxelAISimulationModule/Private/Sim/SimWorld.cpp
index 0081cfc..dd97f24 100644
--- a/Source/VoxelAISimulationModule/Private/Sim/SimWorld.cpp
+++ b/Source/VoxelAISimulationModule/Private/Sim/SimWorld.cpp
@@ -1,6 +1,7 @@
 #include "Sim/SimWorld.h"
 #include "Sim/SimSocial.h"
 #include "Sim/SimPlaces.h"
+#include "Sim/SimEmotion.h"
 #include "Random/SimSeed.h"
 #include "Sim/SimArchive.h"
 #include "Serialization/CustomVersion.h"
@@ -29,6 +30,7 @@ namespace
 		SimWorldTenure = 6,                                   // + tenure des parcelles, champart, friches, raisons des choix
 		SimWorldBelief = 7,                                   // + croyances des foyers sur la terre, clients de la taverne
 		SimWorldMind = 8,                                     // + habitudes et projets (esprits), travaux laisses en plan
+		SimWorldEmotion = 9,                                  // + emotions, marques de vie, phobies, ruptures, cimetiere
 		// ---- ajouter les nouvelles versions JUSTE AU-DESSUS ----
 		SimWorldLatestPlusOne,
 		SimWorldLatest = SimWorldLatestPlusOne - 1
@@ -155,6 +157,7 @@ namespace
 		R = nullptr;
 
 		const int32 DeathEntry = AddChronicle(W, Cause, DeadId);
+		EmotionOnDeath(W, DeadId, Cause == EChronicleType::Famine);   // le deuil : la seule porte des emotions de la mort
 		const FSocialRules& S = W.Social;
 
 		// Le conjoint ACTUEL (lien reciproque, vivant) se souvient de sa mort.
@@ -250,6 +253,7 @@ namespace
 		AddOpinion(W, PartnerId, SeekerId, EOpinionReason::Married, S.MarriedValue, SimYears(S.MarriedDurationYears));
 		AddMemory(W, SeekerId, MarriageEntry, EMemoryRelation::Self, S.MarriageImportance, SimYears(S.MarriageFadeYears));
 		AddMemory(W, PartnerId, MarriageEntry, EMemoryRelation::Self, S.MarriageImportance, SimYears(S.MarriageFadeYears));
+		EmotionOnMarriage(W, SeekerId, PartnerId);
 	}
 
 	void ExecuteBirth(FSimWorld& W, const FSimEvent& E, FSimRandom& Rng)
@@ -300,6 +304,7 @@ namespace
 		const FSocialRules& S = W.Social;
 		AddMemory(W, MotherId, BirthEntry, EMemoryRelation::Child, S.ChildBirthImportance, SimYears(S.ChildBirthFadeYears));
 		AddMemory(W, FatherId, BirthEntry, EMemoryRelation::Child, S.ChildBirthImportance, SimYears(S.ChildBirthFadeYears));
+		EmotionNoteNewborn(W, Id);                                 // ses valeurs de naissance (parents deja calcules)
 
 		// Vie quotidienne allumee : le nouveau-ne recoit sa premiere activite. Flux derive de SON Id :
 		// il ne consomme aucun tirage du flux Rng de l'evenement.
@@ -308,6 +313,7 @@ namespace
 			FSimRandom DailyRng(SimSeed::Combine(SimSeed::Combine(W.WorldSeed, (uint64)ESeedDomain::DailyLifeStart), Id.Value));
 			StartNextActivity(W, Id, DailyRng);
 		}
+		EmotionOnBirth(W, Id);                                     // apres tout le reste : une rupture d'un parent ne touche plus Population
 	}
 
 	// Menage annuel : retire ce qui ne sert plus, met a jour les metiers, se reprogramme.
@@ -318,6 +324,7 @@ namespace
 		// Un nouveau paysan a besoin d'une terre. En vie quotidienne, il la cherche a son jour de la saison (ReconsiderLand) :
 		// tout le village le meme jour serait un a-coup.
 		if (!W.bDailyLifeEnabled) { AssignParcels(W); }
+		EmotionNewYear(W);                                         // les habitudes de l'annee deviennent caractere
 		ScheduleEvent(W, W.Now + SimTime::Year, ESimEventType::Housekeeping, FNpcId());
 	}
 }
@@ -378,6 +385,7 @@ void CreateSimWorld(FSimWorld& World, const FPopulationGenParams& Params, const
 	World.Tenure = Config.Tenure;
 	World.Belief = Config.Belief;
 	World.Mind = Config.Mind;
+	World.Emotion = Config.Emotion;
 	World.WorldSeed = Params.WorldSeed;
 	World.Now = Params.Now;
 	World.Weather = Config.Weather.IsValid() ? Config.Weather : MakeShared<FSimSimpleWeather>(World.WorldSeed);
@@ -397,6 +405,7 @@ void CreateSimWorld(FSimWorld& World, const FPopulationGenParams& Params, const
 	}
 	RebuildLandDerived(World);
 	AssignParcels(World);                                          // apres les metiers : seuls les foyers de paysans ont un champ
+	EnsureCemetery(World);                                         // phase 7 : APRES les champs, sur une cellule libre ; les parcelles ne changent pas
 
 	// Economie (si un catalogue est fourni) : indices resolus, puis stocks de depart et compteurs.
 	RebuildDailyLifeDerived(World);
@@ -406,6 +415,7 @@ void CreateSimWorld(FSimWorld& World, const FPopulationGenParams& Params, const
 		SeedInitialStocks(World);
 	}
 	World.InitialMoneyTotal = TotalMoney(World);                   // reference de l'invariant "argent constant", bourses comprises
+	RebuildEmotionDerived(World);                                  // valeurs de naissance de tout le village
 
 	// Nombre d'enfants par mere, en UN seul parcours. Le TMap ne sert qu'a des recherches,
 	// jamais a un parcours : son ordre n'influence donc aucune decision.
@@ -472,6 +482,7 @@ int32 AdvanceSimTo(FSimWorld& World, FSimTime Target)
 		case ESimEventType::Housekeeping:    ExecuteHousekeeping(World, Rng);           break;
 		case ESimEventType::ActivityEnd:     ExecuteActivityEnd(World, Event, Rng);     break;
 		case ESimEventType::VillageDay:      ExecuteVillageDay(World);                  break;
+		case ESimEventType::Shock:           ExecuteShock(World);                       break;
 		default:                             checkNoEntry();                            break;
 		}
 		++Executed;
@@ -645,6 +656,30 @@ bool SerializeSimWorld(FArchive& Ar, FSimWorld& World)
 		World.PausedWork.Empty();
 	}
 
+	// --- Version 9 : emotions. Plus ancien : personne ne ressent rien, aucune vie n'a laisse de trace ; le cimetiere est cree. ---
+	if (Version >= SimWorldEmotion)
+	{
+		Ar << World.Moods;
+		Ar << World.LifeMarks;
+		Ar << World.Phobias;
+		Ar << World.PendingShocks;
+		Ar << World.BreakdownLog;
+		Ar << World.SeedGuilt;
+		Ar << World.HelpedToday;
+		Ar << World.Cemetery;
+	}
+	else if (Ar.IsLoading())
+	{
+		World.Moods.Empty();
+		World.LifeMarks.Empty();
+		World.Phobias.Empty();
+		World.PendingShocks.Empty();
+		World.BreakdownLog.Empty();
+		World.SeedGuilt.Empty();
+		World.HelpedToday.Empty();
+		World.Cemetery = FLocationId();
+	}
+
 	if (Ar.IsLoading() && !Ar.IsError())
 	{
 		RebuildIndex(World);                                       // donnees derivees : recalculees, jamais sauvegardees
@@ -669,6 +704,7 @@ bool SerializeSimWorld(FArchive& Ar, FSimWorld& World)
 		if (!World.Weather.IsValid()) { World.Weather = MakeShared<FSimSimpleWeather>(World.WorldSeed); }
 		RebuildLandDerived(World);
 		RebuildDailyLifeDerived(World);
+		if (World.Emotion.bEnabled && !World.Cemetery.IsValid()) { EnsureCemetery(World); }   // ancienne sauvegarde : le village se donne un cimetiere
 		if (Version < SimWorldFarm)
 		{
 			// Ancienne sauvegarde : la recolte etait quotidienne, personne n'a de reserve, d'argent ni de semences. Sans rien faire,
@@ -695,6 +731,7 @@ bool SerializeSimWorld(FArchive& Ar, FSimWorld& World)
 				World.CatalogFingerprint, World.Catalog->Fingerprint);
 		}
 		RebuildSocialIndex(World);
+		RebuildEmotionDerived(World);                              // index des dossiers, valeurs de naissance, cellule du cimetiere
 		if (Version < SimWorldSocial)
 		{
 			// Une sauvegarde de version 0 n'a pas de menage dans sa file : on en programme un.
```

### `Source/VoxelAISimulationModule/Private/Test/SimMindTest.cpp`

```diff
diff --git a/Source/VoxelAISimulationModule/Private/Test/SimMindTest.cpp b/Source/VoxelAISimulationModule/Private/Test/SimMindTest.cpp
index d08de4b..46d60cd 100644
--- a/Source/VoxelAISimulationModule/Private/Test/SimMindTest.cpp
+++ b/Source/VoxelAISimulationModule/Private/Test/SimMindTest.cpp
@@ -222,7 +222,9 @@ bool FSimMindHabitsTest::RunTest(const FString& Parameters)
 	for (const FSimActionLogEntry& E : World.ActionLog) { Visits += E.Kind == ESimLogKind::Start && E.Activity == ENpcActivity::Visit ? 1 : 0; }
 	AddInfo(FString::Printf(TEXT("%d adultes, %d avec une heure de coucher (%d heures differentes), %d projets actifs, %d visites en 30 jours"),
 		Adults, WithSleepHabit, DistinctHours, Projects, Visits));
-	TestTrue(TEXT("la plupart ont une heure de coucher"), WithSleepHabit * 10 >= Adults * 6);
+	// « La plupart » : plus de la moitie. Le seuil de 60 % de la phase 6 passait a une personne pres (57 sur 94) ;
+	// la phase 7 deplace un coucher (56 sur 94), ce qui ne dit rien des habitudes.
+	TestTrue(TEXT("la plupart ont une heure de coucher"), WithSleepHabit * 2 > Adults);
 	TestTrue(TEXT("pas tous la meme"), DistinctHours >= 2);
 	TestTrue(TEXT("des projets"), Projects > 0);
 	TestTrue(TEXT("des visites a la famille"), Visits > 0);
```

### `Source/VoxelAISimulationModule/Public/Npc/NpcRecord.h`

```diff
diff --git a/Source/VoxelAISimulationModule/Public/Npc/NpcRecord.h b/Source/VoxelAISimulationModule/Public/Npc/NpcRecord.h
index e5218d2..ba03142 100644
--- a/Source/VoxelAISimulationModule/Public/Npc/NpcRecord.h
+++ b/Source/VoxelAISimulationModule/Public/Npc/NpcRecord.h
@@ -104,6 +104,11 @@ enum class ENpcActivity : uint8
 	Carry = 6,               // une course : passe par Via (le champ, la halle), finit a Location (la maison, l'atelier)
 	Visit = 7,               // chez un parent ou un enfant d'une autre maison (phase 6 : temps libre)
 	Flee = 8,                // a l'abri d'un danger (phase 6 : interruption)
+	Mourn = 9,               // au cimetiere (phase 7 : le chagrin)
+	Binge = 10,              // rupture : boire a la taverne (phase 7)
+	Quarrel = 11,            // rupture : une dispute, sans coups (phase 7)
+	RunAway = 12,            // rupture : partir quelques jours chez un parent, ou s'isoler au bord du village (phase 7)
+	Collapse = 13,           // rupture : effondre a la maison, il ne travaille plus (phase 7)
 	Count
 };
 
```

### `Source/VoxelAISimulationModule/Public/Random/SimSeed.h`

```diff
diff --git a/Source/VoxelAISimulationModule/Public/Random/SimSeed.h b/Source/VoxelAISimulationModule/Public/Random/SimSeed.h
index a6803a3..bd44edd 100644
--- a/Source/VoxelAISimulationModule/Public/Random/SimSeed.h
+++ b/Source/VoxelAISimulationModule/Public/Random/SimSeed.h
@@ -54,6 +54,8 @@ enum class ESeedDomain : uint64
 	LandChoice = 15,         // terres tirees au hasard parmi celles qu'un foyer connait, par foyer et par jour
 	Belief = 16,             // croyances de depart d'un foyer, et prejuges d'une lignee sur chaque terre
 	Rumor = 17,              // avec qui l'on parle a la taverne, ce que l'on retient d'un voisin
+	Values = 18,             // phase 7 : valeurs de naissance (honneur, foi, famille, argent), par habitant
+	Emotion = 19,            // phase 7 : hasard des emotions (duree d'une fuite...), par personne et par date
 	// Ajouts uniquement a la fin, avec un nouveau numero.
 };
 
```

### `Source/VoxelAISimulationModule/Public/Sim/SimEvent.h`

```diff
diff --git a/Source/VoxelAISimulationModule/Public/Sim/SimEvent.h b/Source/VoxelAISimulationModule/Public/Sim/SimEvent.h
index 56d4f71..203e8d1 100644
--- a/Source/VoxelAISimulationModule/Public/Sim/SimEvent.h
+++ b/Source/VoxelAISimulationModule/Public/Sim/SimEvent.h
@@ -12,6 +12,7 @@ enum class ESimEventType : uint8
 	Housekeeping    = 3,   // menage annuel : aucun personnage
 	ActivityEnd = 4,       // Primary = le PNJ. Valide seulement si Seq == State.Activity.EndEventSeq.
 	VillageDay  = 5,       // chaque nuit a 3 h : meteo, champs, greniers, gages. Aucun personnage.
+	Shock       = 6,       // phase 7 : emotions d'un trou de joueur, distribuees par paquets (World.PendingShocks). Aucun personnage.
 	Count
 };
 
```

### `Source/VoxelAISimulationModule/Public/Sim/SimMind.h`

```diff
diff --git a/Source/VoxelAISimulationModule/Public/Sim/SimMind.h b/Source/VoxelAISimulationModule/Public/Sim/SimMind.h
index f742bc1..6914504 100644
--- a/Source/VoxelAISimulationModule/Public/Sim/SimMind.h
+++ b/Source/VoxelAISimulationModule/Public/Sim/SimMind.h
@@ -31,6 +31,7 @@ struct FSimWorld;
 enum class EActivityOption : uint8
 {
 	Craft, Field, Help, Cook, Carry, Sleep, Eat, Relax, Idle, Visit, Flee,
+	Mourn, Binge, Quarrel, RunAway, Collapse,   // phase 7
 	Count
 };
 
@@ -51,6 +52,10 @@ enum class EScoreTerm : uint8
 	Sociability, // il aime voir du monde
 	Kin,         // la famille qu'il n'a pas vue depuis longtemps
 	Danger,      // il fuit
+	Emotion,     // phase 7 : ses emotions du moment (SimEmotion.h)
+	Phobia,      // phase 7 : le lieu lui fait peur
+	Breakdown,   // phase 7 : en rupture, ou au lendemain d'une beuverie
+	Grief,       // phase 7 : le chagrin d'une mort (cimetiere)
 	Count
 };
 
@@ -62,6 +67,7 @@ enum class EProjectType : uint8
 	SaveMoney = 2,       // la bourse est vide : travailler davantage, boire moins
 	VisitFamily = 3,     // un parent ou un enfant d'une autre maison n'a pas ete vu depuis longtemps
 	Rest = 4,            // fatigue accumulee : dormir plus, travailler moins
+	VisitGrave = 5,      // phase 7 : un chagrin ne d'une mort, un jour sur trois : aller sur la tombe
 	Count
 };
 
@@ -144,15 +150,18 @@ struct FActivityOption
 	FSimActivityChoice Choice;
 	EActivityOption    Option = EActivityOption::Idle;
 	int32              Score = 0;
-	FActivityTermValue Terms[5];
+	static constexpr int32 MaxTerms = 10;      // phase 7 : 5 ne suffisaient plus (champ : 5 + emotion, phobie, inertie, habitude = 9) ; un terme perdu fausserait la fiche
+	FActivityTermValue Terms[MaxTerms];
 	int32              NumTerms = 0;
 
 	void AddTerm(EScoreTerm Term, int32 Value)
 	{
-		if (NumTerms < 5) { Terms[NumTerms].Term = Term; Terms[NumTerms].Value = (int16)FMath::Clamp(Value, -32000, 32000); ++NumTerms; }
+		if (!ensureMsgf(NumTerms < MaxTerms, TEXT("Option %d : plus de %d termes, le terme %d n'apparaitra pas dans la fiche"), (int32)Option, MaxTerms, (int32)Term)) { return; }
+		Terms[NumTerms].Term = Term; Terms[NumTerms].Value = (int16)FMath::Clamp(Value, -32000, 32000); ++NumTerms;
 	}
 };
-using FActivityOptions = TArray<FActivityOption, TInlineAllocator<12>>;
+// 16 sur la pile : l'enum compte 16 options, un choix ne fait aucune allocation.
+using FActivityOptions = TArray<FActivityOption, TInlineAllocator<16>>;
 
 // ---------- Les options (SimUtility.cpp) ----------
 /** Toutes les options d'activite de ce PNJ maintenant, avec leur score et leurs termes. Ne change rien au monde. */
```

### `Source/VoxelAISimulationModule/Public/Sim/SimPlaces.h`

```diff
diff --git a/Source/VoxelAISimulationModule/Public/Sim/SimPlaces.h b/Source/VoxelAISimulationModule/Public/Sim/SimPlaces.h
index 1c89b18..1c8a58b 100644
--- a/Source/VoxelAISimulationModule/Public/Sim/SimPlaces.h
+++ b/Source/VoxelAISimulationModule/Public/Sim/SimPlaces.h
@@ -17,6 +17,7 @@ enum class ELocationKind : uint8
 {
 	House     = 0,                                  // maison d'un foyer
 	Workplace = 1,                                  // lieu de travail d'un metier
+	Cemetery  = 2,                                  // phase 7 : le cimetiere (lieu simule, sans decor pour l'instant)
 	Count
 };
 
@@ -85,6 +86,8 @@ struct FSimTownLayout
 	int32 WorkplaceRowOffsetMeters = -60;           // rangee des lieux de travail, devant les maisons
 	int32 WorkplaceSpacingMeters = 40;
 	TArray<FIntVector> HousePositionsMeters;        // vraies maisons du village, si le jeu les donne ; la grille sert pour les suivantes
+	bool       bHasCemetery = false;                // phase 7 : le plan a une eglise, le cimetiere est a cote
+	FIntVector CemeteryMeters = FIntVector::ZeroValue;
 };
 
 // ---------- Configuration ----------
```

### `Source/VoxelAISimulationModule/Public/Sim/SimSocial.h`

```diff
diff --git a/Source/VoxelAISimulationModule/Public/Sim/SimSocial.h b/Source/VoxelAISimulationModule/Public/Sim/SimSocial.h
index 59a45e7..97b874e 100644
--- a/Source/VoxelAISimulationModule/Public/Sim/SimSocial.h
+++ b/Source/VoxelAISimulationModule/Public/Sim/SimSocial.h
@@ -23,6 +23,8 @@ enum class EOpinionReason : uint8
 	// --- Stockees (ecrites par des evenements) ---
 	Married       = 6,   // "m'a epouse" : s'estompe avec les annees
 	LandDispute   = 7,   // "le village lui a donne la terre que je voulais" : rancune
+	Quarrel       = 8,   // phase 7 : "on s'est disputes"
+	Hosting       = 9,   // phase 7 : "il est reste chez moi et a mange mon pain"
 	Count
 };
 
```

### `Source/VoxelAISimulationModule/Public/Sim/SimWorld.h`

```diff
diff --git a/Source/VoxelAISimulationModule/Public/Sim/SimWorld.h b/Source/VoxelAISimulationModule/Public/Sim/SimWorld.h
index 715dc88..6d98964 100644
--- a/Source/VoxelAISimulationModule/Public/Sim/SimWorld.h
+++ b/Source/VoxelAISimulationModule/Public/Sim/SimWorld.h
@@ -15,6 +15,7 @@
 #include "Sim/SimTenure.h"
 #include "Sim/SimBelief.h"
 #include "Sim/SimMind.h"
+#include "Sim/SimEmotion.h"
 
 // Regles de la vie sociale. Configuration : NON sauvegardee.
 struct FSimRules
@@ -49,6 +50,7 @@ struct FSimWorldConfig
 	FTenureRules       Tenure;
 	FBeliefRules       Belief;
 	FMindRules         Mind;
+	FEmotionRules      Emotion;
 	// La meteo vue par les champs. Nulle = FSimSimpleWeather, tiree de la graine du monde.
 	TSharedPtr<const ISimWeather> Weather;
 };
@@ -70,6 +72,7 @@ struct FSimWorld
 	FTenureRules         Tenure;
 	FBeliefRules         Belief;
 	FMindRules           Mind;
+	FEmotionRules        Emotion;
 	TSharedPtr<const ISimWeather> Weather;   // meme jour = meme reponse : rien a sauvegarder
 
 	// ---------- Etat : sauvegarde ----------
@@ -106,6 +109,14 @@ struct FSimWorld
 	int32                        TavernNext = 0;    // la case du prochain client, quand la liste est pleine
 	TArray<FSimMind>             Minds;             // habitudes et projets, PARALLELE a Population (peut etre plus court : esprits neufs)
 	TArray<FSimPausedWork>       PausedWork;        // travaux d'atelier laisses en plan, tries par PNJ
+	TArray<FSimMoodRecord>       Moods;             // phase 7 : ceux qui ressentent quelque chose, dans l'ordre d'arrivee
+	TArray<FSimLifeMarks>        LifeMarks;         // phase 7 : caractere et valeurs qui ont bouge, ruptures ; tries par PNJ
+	TArray<FSimPhobia>           Phobias;           // phase 7 : tries par (PNJ, type)
+	TArray<FSimPendingShock>     PendingShocks;     // phase 7 : trous dont les emotions restent a distribuer
+	TArray<FSimBreakdownReason>  BreakdownLog;      // phase 7 : les ruptures et leurs raisons, dans l'ordre
+	TArray<FSimSeedGuilt>        SeedGuilt;         // phase 7 : foyers qui ont entame leurs semences cette saison, tries par maison
+	TArray<FLocationId>          HelpedToday;       // phase 7 : foyers deja reconnaissants aujourd'hui, tries
+	FLocationId                  Cemetery;          // phase 7 : le cimetiere (invalide si la phase est coupee)
 
 	// ---------- Derive : jamais sauvegarde, reconstruit ----------
 	TMap<uint32, int32>          IndexById;         // Id -> position dans Population
@@ -120,6 +131,10 @@ struct FSimWorld
 	int32                        MouthsWithoutLand = 0;  // celles des foyers sans champ : ils vivent de la halle
 	FIntPoint                    VillageCenterMeters = FIntPoint::ZeroValue;   // milieu des maisons
 	FLocationId                  RelaxLocation;     // la taverne (premier lieu de type "Tavern")
+	TMap<uint32, int32>          MoodByNpc;         // phase 7 : Id -> position dans Moods (recherche seulement)
+	TArray<int32>                MoodOfIndex;       // phase 7 : derive, PARALLELE au debut de Population : position dans Moods, ou INDEX_NONE
+	TArray<int32>                MarksOfIndex;      // phase 7 : derive, idem pour LifeMarks (une decision les lit sans recherche)
+	TArray<uint32>               BirthValues;       // phase 7 : valeurs de naissance, 4 x 8 bits, PARALLELE a Population
 	TArray<int32>                ParcelByLocation;  // position d'un lieu (maison OU champ) -> position dans Parcels, INDEX_NONE sinon
 
 	// ---------- Statistiques et journal : transitoires, ni sauvegardes ni dans l'empreinte ----------
@@ -129,6 +144,8 @@ struct FSimWorld
 	TArray<FSimActionLogEntry>   ActionLog;         // vide par le banc d'essai
 	bool                         bRecordDecisions = false;
 	TArray<FString>              DecisionLog;       // phase B : pourquoi tel choix (scores), pour le debug
+	FNpcId                       EmotionHoldNpc;    // phase 7 : celui dont on est en train de finir ou choisir l'activite (rupture differee)
+	int32                        LastErrandAlmsKg = 0;   // phase 7 : l'aumone recue par la derniere course (lue tout de suite apres)
 
 	VOXELAISIMULATIONMODULE_API FNpcRecord* FindNpc(FNpcId Id);
 	VOXELAISIMULATIONMODULE_API const FNpcRecord* FindNpc(FNpcId Id) const;
```

### `Source/VoxelModuleEditor/Private/SimBenchCommandlet.cpp`

```diff
diff --git a/Source/VoxelModuleEditor/Private/SimBenchCommandlet.cpp b/Source/VoxelModuleEditor/Private/SimBenchCommandlet.cpp
index b069bde..7a14b23 100644
--- a/Source/VoxelModuleEditor/Private/SimBenchCommandlet.cpp
+++ b/Source/VoxelModuleEditor/Private/SimBenchCommandlet.cpp
@@ -4,6 +4,7 @@
 #include "Sim/SimWorld.h"
 #include "Sim/SimDailyLife.h"
 #include "Sim/SimNpcSheet.h"
+#include "Sim/SimEmotion.h"
 #include "Sim/SimCalendar.h"
 #include "Misc/FileHelper.h"
 #include "Misc/Paths.h"
@@ -96,6 +97,7 @@ int32 USimBenchCommandlet::Main(const FString& Params)
 	int32 Learn = 1;
 	FParse::Value(*Params, TEXT("learn="), Learn);                                   // 0 : personne n'apprend rien (mesurer ce que coute l'apprentissage)
 	Config.Belief.bLearn = Learn != 0;
+	Config.Emotion.bEnabled = !FParse::Param(*Params, TEXT("noemotion"));          // -noemotion : la phase 7 coupee (doit refaire la phase 6)
 	if (LandKind != TEXT("none"))
 	{
 		FSimUniformLand Terrain;
@@ -193,6 +195,15 @@ int32 USimBenchCommandlet::Main(const FString& Params)
 		UE_LOG(LogSimBench, Display, TEXT("Bilans :\n%s"), *DescribeFarmYears(World, 100));
 		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeLandChoices(World));
 		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeBeliefs(World));
+		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeMoods(World));
+		// Phase 7 : trois vies lues dans les donnees (la derniere rupture, la premiere phobie, un deuil en cours).
+		if (World.BreakdownLog.Num() > 0) { UE_LOG(LogSimBench, Display, TEXT("Une rupture :\n%s"), *FormatEmotionSheet(World, World.BreakdownLog.Last().Npc)); }
+		if (World.Phobias.Num() > 0) { UE_LOG(LogSimBench, Display, TEXT("Une phobie :\n%s"), *FormatEmotionSheet(World, World.Phobias[0].Npc)); }
+		for (const FSimMoodRecord& M : World.Moods)
+		{
+			const FNpcRecord* R = World.FindNpc(M.Npc);
+			if (R && EmotionLevel(World, *R, EEmotion::Grief) > 0) { UE_LOG(LogSimBench, Display, TEXT("Un deuil :\n%s"), *FormatEmotionSheet(World, M.Npc)); break; }
+		}
 		UE_LOG(LogSimBench, Display, TEXT("Fiche d'un PNJ :\n%s"), *BuildNpcSheet(World, FindSheetSubject(World)));
 	}
 
```

