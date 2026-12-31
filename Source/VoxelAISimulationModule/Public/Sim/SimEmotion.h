#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"
#include "Random/SimSeed.h"
#include "Sim/SimEvent.h"
#include "Sim/SimMind.h"

struct FSimWorld;

// =====================================================================
//  EMOTIONS, VALEURS, CARACTERE (roadmap PNJ, phase 7)
//
//  On ne programme pas « si deuil, alors cimetiere ». Un evenement fait naitre une EMOTION (cause, force, date) ; l'emotion
//  change les SCORES des activites et la facon de voir les RISQUES ; le PNJ compare, comme avant. Une vie laisse des
//  traces : phobies, valeurs usees, caractere qui bouge lentement, ruptures sous un stress extreme.
//
//  Memoire, a multiplier par 100 millions :
//   - FSimMoodRecord : 52 octets, SEULEMENT pour ceux qui ressentent quelque chose en ce moment ;
//   - FSimLifeMarks  : 28 octets, seulement pour ceux dont le caractere ou les valeurs ont bouge ;
//   - FSimPhobia     : 16 octets, seulement pour les traumatises (2 au plus par personne) ;
//   - valeurs de naissance : un cache DERIVE de 4 octets par personne, jamais sauvegarde (recalcule de la graine).
//  L'oubli se calcule a la lecture : aucun tick, rien ne tourne tant que rien n'arrive.
//  La population lointaine (phase 14) n'aura pas de dossier d'humeur : elle n'envoie rien a la vue commune.
// =====================================================================

// Les quinze emotions. Valeurs SAUVEGARDEES : ajouter a la fin, juste avant Count. 15 = « aucune » sur 4 bits.
enum class EEmotion : uint8
{
	Joy = 0, Pride = 1, Gratitude = 2, Affection = 3, Relief = 4, Hope = 5,
	Grief = 6, Fear = 7, Anger = 8, Shame = 9, Guilt = 10, Loneliness = 11,
	Envy = 12,        // phase 9 : un voisin reussit mieux, ou l'a emporte sur lui
	Jealousy = 13,    // phase 8 : suit la croyance, pas la verite
	Contempt = 14,    // phase 8
	Count
};

// Pourquoi on ressent. Valeurs SAUVEGARDEES : ajouter a la fin.
enum class EFeelingCause : uint8
{
	None = 0,
	DeathOfChild = 1, DeathOfSpouse = 2, DeathOfParent = 3, DeathOfSibling = 4, DeathOfHousemate = 5,
	StarvedAtHome = 6,   // quelqu'un est mort de faim sous son toit
	Danger = 7,          // un trou, une explosion
	DangerPassed = 8,    // le danger est passe, il est sauf
	Birth = 9, Marriage = 10,
	GoodHarvest = 11, BadHarvest = 12,
	LandGained = 13, LandRefused = 14, Cleared = 15,
	HungryWake = 16,     // reveil le ventre vide
	Alms = 17,           // il a demande l'aumone
	HelpReceived = 18,   // aide a la moisson, hebergement
	Lonely = 19,         // la famille n'a pas ete vue depuis longtemps
	Widowed = 20,
	SeedsEaten = 21,     // le foyer a entame ses semences
	FledFamily = 22,     // il a fui en laissant un enfant
	RefusedHelp = 23,    // il n'a pas aide le voisin en pleine moisson
	Quarrel = 24,        // on s'est dispute avec lui
	Contagion = 25,      // recue d'un proche de la maison : ne se retransmet JAMAIS
	Command = 26,        // VoxelAI.Feel : pour essayer a la main
	LoveLost = 27,       // phase 8 : une frequentation finie
	Separated = 28,      // phase 8 : son conjoint a quitte la maison
	Play = 29,           // phase 8 : une heure de jeu
	DreamRefused = 30,   // phase 8 : aucun maitre pour le metier de sa passion
	Talk = 31,           // phase 8 : recue en parlant : ne se retransmet JAMAIS
	Betrayed = 32,       // phase 8 : il croit a une liaison de son conjoint
	Despised = 33,       // phase 8 : il a appris un acte contraire a ses valeurs
	Envied = 34,         // phase 9 : CauseId a mieux reussi
	Threatened = 35,     // phase 9 : CauseId l'a menace
	Wronged = 36,        // phase 9 : on l'a vole ou saccage. Sans CauseId : il ne sait pas qui
	HouseBurnt = 37,     // phase 9 : sa maison a brule
	TookLife = 38,       // phase 9 : il a tue CauseId
	Lacking = 39,        // phase 10A : froid, haillons ou toujours le meme pain
	Sin = 40,            // phase 11A : il a brise un interdit de sa foi
	Prayed = 41,         // phase 11A : une ceremonie
	Feast = 42,          // phase 11D
	Emptied = 43,        // phase 11D : celui qu'il prie lui a tout pris. Il ne comprend pas
	MasterFell = 44,     // phase 11D : un grand maitre du ki est tombe
	Buried = 45,         // phase 12A : il a attendu sous les gravats
	HomeLost = 46,       // phase 12A : sa maison n'est plus debout
	Count
};

// Les quatre valeurs, de 0 a 100. Calculees depuis la graine et les parents ; seuls les ecarts sont stockes.
enum class ESimValue : uint8 { Honour = 0, Faith = 1, Family = 2, Money = 3, Count };

// Les phobies. Valeurs SAUVEGARDEES.
enum class EPhobiaKind : uint8 { None = 0, Water = 1, Place = 2, Hunger = 3, Count };

// Les formes de rupture. Valeurs SAUVEGARDEES. A egalite de score, l'ordre de l'enum departage.
enum class EBreakdownKind : uint8 { None = 0, Quarrel = 1, Binge = 2, RunAway = 3, Collapse = 4, Count };

// Une emotion en cours : 12 octets. Peak = force a l'instant StampMinute ; 0 = case vide.
struct FSimFeeling
{
	EEmotion      Type = EEmotion::Joy;
	EFeelingCause Cause = EFeelingCause::None;
	uint16        Peak = 0;
	uint32        CauseId = 0;          // la personne ou le lieu en cause, 0 sinon
	int32         StampMinute = 0;      // World.Now / 60 au dernier evenement : en minutes, int32 tient jusqu'en l'an 4085
};
static_assert(sizeof(FSimFeeling) == 12, "FSimFeeling : 12 octets");

// Le dossier emotionnel d'un PNJ : quatre emotions au plus. 52 octets, seulement pour ceux qui ressentent.
struct FSimMoodRecord
{
	FNpcId      Npc;
	FSimFeeling Slots[4];
};
static_assert(sizeof(FSimMoodRecord) == 52, "FSimMoodRecord : 52 octets");

// Les marques d'une vie : ecarts au caractere et aux valeurs de naissance, ruptures. 28 octets, seulement pour ceux qui ont change.
// L'identite (FNpcIdentity::Personality) n'est JAMAIS ecrite : c'est ce que la graine sait regenerer (phase 14).
struct FSimLifeMarks
{
	FNpcId Npc;
	int8   AxisDrift[(int32)EPersonalityAxis::Count] = {};
	int8   ValueDrift[(int32)ESimValue::Count] = {};
	int32  BreakdownUntilMinute = 0;    // fin de la rupture en cours, 0 sinon
	int32  LastBreakdownDay = 0;        // pour le delai entre deux ruptures
	uint8  Breakdowns = 0;              // ruptures dans sa vie
	uint8  BreakdownKind = 0;           // EBreakdownKind de la derniere
	uint16 HostLocation = 0;            // fuite courte : la maison qui l'heberge (Id d'un lieu, < 65 536 par village). 0 sinon
};
static_assert(sizeof(FSimLifeMarks) == 28, "FSimLifeMarks : 28 octets");

// Une phobie : 16 octets, proprietaire et date compris (l'estimation de 8 octets les oubliait).
struct FSimPhobia
{
	FNpcId Npc;
	uint8  Kind = 0;                    // EPhobiaKind
	uint8  Force = 0;                   // 0 a 250, par pas de 4 pour mille
	uint8  RadiusCells = 0;             // cellules de 20 m ; 255 = environ 5 km
	uint8  Pad = 0;
	int16  CellX = 0;
	int16  CellY = 0;
	int32  StampDay = 0;                // jour du choc (ou du dernier qui l'a ravivee)
};
static_assert(sizeof(FSimPhobia) == 16, "FSimPhobia : 16 octets");

// Un trou de joueur dont les emotions restent a distribuer, par paquets (evenement Shock). Sauvegarde.
struct FSimPendingShock
{
	int32 CenterX = 0;                  // metres
	int32 CenterY = 0;
	int32 RadiusM = 0;
	int32 HeardM = 0;                   // portee d'ecoute
	int32 Minute = 0;                   // quand (World.Now / 60)
	int32 Cursor = 0;                   // position dans Population ou reprendre
};

// Les raisons d'une rupture, gardees comme pour les grands choix : la forme retenue, la deuxieme, les deux termes. Sauvegarde.
struct FSimBreakdownReason
{
	FNpcId Npc;
	int32  Day = 0;
	uint8  Kind = 0;                    // EBreakdownKind retenue
	uint8  Second = 0;                  // la deuxieme (None s'il n'y en avait pas)
	uint8  Trait = 0;                   // EPersonalityAxis du poids de caractere
	uint8  Emotion = 0;                 // EEmotion qui a le plus pese (Count = aucune)
	int16  Score = 0;
	int16  SecondScore = 0;
	int16  TraitWeight = 0;             // W(axe), 1000 = neutre
	int16  EmotionPart = 0;             // ce que cette emotion ajoute a la base
};

// Un foyer qui a entame ses semences cette saison : la culpabilite ne vient qu'une fois par saison. Sauvegarde.
struct FSimSeedGuilt
{
	FLocationId Home;
	int32       Season = 0;             // jour / 91
};

// Les reglages. Configuration : non sauvegardee. bEnabled = false : RIEN de la phase 7 n'agit (test OffIsPhase6).
struct FEmotionRules
{
	bool  bEnabled = true;

	// --- Naissance d'une emotion ---
	int32 DarkStressPerMille = 300;     // une emotion sombre ajoute 30 % de sa force au stress
	int32 ContagionPerMille = 400;      // peur, chagrin, colere, joie passent a la maison a 40 %
	int32 DominantMin = 150;            // l'emotion « dominante » de l'octet d'humeur : au-dessus de 150

	// --- Deuil ---
	int32 GriefChild = 850;
	int32 GriefSpouse = 750;
	int32 GriefParent = 450;
	int32 GriefSibling = 350;
	int32 GriefHousemate = 250;
	int32 GriefMinDays = 30;            // le plus solide : un mois...
	int32 GriefExtraDays = 90;          // ...le plus fragile : quatre mois
	int32 GriefParentPerMille = 600;    // la mort d'un parent dure 60 % de ce temps
	int32 GriefSiblingPerMille = 500;
	int32 GriefHousematePerMille = 300;
	int32 GriefOpinionWeight = 3;       // chagrin x (1000 + 3 x opinion) / 1000

	// --- Autres evenements : force, puis duree en jours ---
	int32 StarvedFear = 300;        int32 StarvedFearDays = 30;
	int32 ReliefForce = 300;        int32 ReliefDays = 2;
	int32 DangerMinDays = 2;        int32 DangerMaxDays = 15;
	int32 BirthJoy = 500;           int32 BirthJoyDays = 15;
	int32 BirthAffection = 500;     int32 BirthAffectionDays = 30;
	int32 MarriageJoy = 600;        int32 MarriageJoyDays = 15;
	int32 MarriageAffection = 600;  int32 MarriageAffectionDays = 60;
	int32 GoodHarvestPerMille = 1100;   // au moins 110 % de l'attendu
	int32 BadHarvestPerMille = 600;     // au plus 60 %
	int32 HopeHarvestPerMille = 1500;   // 150 % de l'an dernier : la mauvaise annee est derriere, espoir
	int32 GoodHarvestJoy = 300;     int32 GoodHarvestJoyDays = 10;
	int32 GoodHarvestPride = 300;   int32 GoodHarvestPrideDays = 20;
	int32 HarvestHope = 300;        int32 HarvestHopeDays = 40;
	int32 BadHarvestGrief = 250;    int32 BadHarvestGriefDays = 20;
	int32 LandHope = 400;           int32 LandHopeDays = 40;
	int32 LandAnger = 300;          int32 LandAngerDays = 10;
	int32 ClearedPride = 400;       int32 ClearedPrideDays = 30;
	int32 HungryAnger = 150;        int32 HungryAngerDays = 3;
	int32 AlmsShameDays = 15;
	int32 GratitudeForce = 300;     int32 GratitudeDays = 20;
	int32 LonelyForce = 250;        int32 LonelyDays = 10;
	int32 WidowLoneliness = 400;    int32 WidowDays = 90;
	int32 GuiltDays = 20;
	int32 QuarrelAnger = 300;       int32 QuarrelAngerDays = 5;
	int32 CommandDays = 10;         // VoxelAI.Feel

	// --- Valeurs : base des trahisons (force = base x valeur / 100) ---
	int32 BetraySeeds = 500;
	int32 BetrayAlms = 400;
	int32 BetrayFlee = 700;
	int32 BetrayRefuseHelp = 150;
	int32 AlmsHonourWeight = 3;         // urgence de l'aumone x (1000 - 3 x honneur) / 1000
	int32 InheritPerMille = 700;        // valeurs d'un enfant : 70 % la moyenne des parents, 30 % le tirage
	int32 RefuseHelpUrgency = 600;      // la moisson du voisin presse au-dela de cette urgence
	int32 FleeChildAge = 8;             // fuir en laissant un enfant de moins de 8 ans

	// --- Croyances ---
	int32 RiskCapPerMille = 900;

	// --- Phobies ---
	int32 PhobiaFadeYears = 8;          // descend en ligne droite sur 8 ans...
	int32 PhobiaFloorPerMille = 250;    // ...jusqu'a un fond de 25 %
	int32 PhobiaScorePenalty = 600;     // une activite dans la zone perd jusqu'a 60 %
	int32 WaterPhobiaRadiusM = 200;
	int32 FloodPhobiaLossPerMille = 500;   // la crue a emporte au moins la moitie de la recolte sur pied du foyer
	int32 HungerPhobiaEarlyPerMille = 500; // le projet « reserve » se reveille 50 % plus tot
	int32 PhobiaForceStart = 250;          // force a la creation (250 = 1000 pour mille)

	// --- Cimetiere ---
	int32 MournMinutes = 45;
	int32 MournStressRelief = 150;
	int32 MournGriefRelief = 50;        // pour mille : le chagrin baisse de 5 %
	int32 MournGriefMin = 300;
	int32 MournEveryDays = 3;           // projet actif si (jour + Id) % 3 == 0
	int32 MournBaseScore = 450;

	// --- Rupture ---
	int32 BreakdownStress = 850;
	int32 BreakdownDarkSum = 1000;
	int32 BreakdownGapDays = 90;
	int32 BreakdownMinAge = 14;
	int32 BreakdownAfterStress = 350;
	int32 BreakdownDiscipline = -3;
	int32 QuarrelMinutes = 60;
	int32 QuarrelOpinion = -20;
	int32 QuarrelOpinionDays = 365;
	int32 BingeMinutes = 180;
	int32 BingeMaxBeers = 4;
	int32 BingeAfterMinutes = 12 * 60;     // une demi-journee a mi-rendement ensuite
	int32 RunAwayMinAge = 16;
	int32 RunAwayMinDays = 2;
	int32 RunAwayMaxDays = 5;
	int32 RunAwayHostOpinionPerDay = -5;   // l'hote, par jour au-dela du deuxieme
	int32 CollapseMinutes = 48 * 60;
	int32 BreakdownStayScore = 700;        // l'option « rester dans sa rupture » (fuite, effondrement)
	bool  bAllowPermanentLeave = false;    // [D] ecrit et teste, mais desactive

	// --- Caractere ---
	int32 DriftCap = 30;
	int32 PhobiaCourage = -4;
	int32 ChildDeathSociability = -3;
	int32 FamineHelpLoyalty = 3;
	int32 HabitStrong = 200;               // habitude forte au Nouvel An

	// --- Crateres ---
	int32 TraumaMinRadiusM = 3;
	int32 TraumaFear = 900;
	int32 ShockMinFear = 100;
	int32 ShockBatch = 128;                 // habitants traites par evenement Shock
	int32 ShockMergeMinutes = 10;
};

// ---------- Lire ----------
/** Intensite actuelle d'une case (0 si vide ou oubliee). La duree se deduit du type, de la cause et du caractere. */
VOXELAISIMULATIONMODULE_API int32 FeelingIntensity(const FSimWorld& World, const FNpcRecord& Record, const FSimFeeling& Feeling, FSimTime Now);
/** Duree totale d'une emotion, en minutes. */
VOXELAISIMULATIONMODULE_API int32 FeelingDurationMinutes(const FSimWorld& World, const FNpcRecord& Record, EEmotion Emotion, EFeelingCause Cause);
/** La plus forte intensite de cette emotion chez ce PNJ, maintenant. */
VOXELAISIMULATIONMODULE_API int32 EmotionLevel(const FSimWorld& World, const FNpcRecord& Record, EEmotion Emotion);
/** Somme des emotions sombres (chagrin, peur, colere, honte, culpabilite, solitude, envie, jalousie, mepris). */
VOXELAISIMULATIONMODULE_API int32 DarkEmotionSum(const FSimWorld& World, const FNpcRecord& Record);
VOXELAISIMULATIONMODULE_API const FSimMoodRecord* FindMood(const FSimWorld& World, FNpcId Id);
VOXELAISIMULATIONMODULE_API bool IsDarkEmotion(EEmotion Emotion);
/** Jours de deuil d'un conjoint selon le caractere (30 a 120). */
VOXELAISIMULATIONMODULE_API int32 GriefDays(const FSimWorld& World, const FNpcRecord& Record);

/** LE caractere, partout ou l'on decide : naissance + ecart de la vie, borne a -100..+100. */
VOXELAISIMULATIONMODULE_API int32 PersonalityAt(const FSimWorld& World, const FNpcRecord& Record, EPersonalityAxis Axis);
/** Une valeur, 0..100 : naissance (graine et parents) + ecart. */
VOXELAISIMULATIONMODULE_API int32 ValueAt(const FSimWorld& World, const FNpcRecord& Record, ESimValue Value);
/** La valeur de naissance seule. */
VOXELAISIMULATIONMODULE_API int32 BirthValue(const FSimWorld& World, const FNpcRecord& Record, ESimValue Value);
VOXELAISIMULATIONMODULE_API const FSimLifeMarks* FindLifeMarks(const FSimWorld& World, FNpcId Id);

/** En rupture en ce moment ? Kind recoit sa forme. */
VOXELAISIMULATIONMODULE_API bool IsInBreakdown(const FSimWorld& World, const FNpcRecord& Record, EBreakdownKind* OutKind = nullptr);
/** Ou il mange et dort : chez son hote pendant une fuite courte, sinon chez lui. */
VOXELAISIMULATIONMODULE_API FLocationId EffectiveHome(const FSimWorld& World, const FNpcRecord& Record);

/** L'octet d'humeur : bits 0-3 emotion dominante (15 = aucune), 4-6 force 0..7, 7 en rupture. */
VOXELAISIMULATIONMODULE_API uint8 MoodByte(const FSimWorld& World, const FNpcRecord& Record);
/** Pour le futur dialogue et le visage : l'emotion dominante, sa force et sa CAUSE. Le LLM raconte, il ne decide pas. */
struct FSimMood { EEmotion Emotion = EEmotion::Count; int32 Intensity = 0; EFeelingCause Cause = EFeelingCause::None; uint32 CauseId = 0; bool bBreakdown = false; EBreakdownKind Breakdown = EBreakdownKind::None; };
VOXELAISIMULATIONMODULE_API FSimMood GetMood(const FSimWorld& World, FNpcId Id);
VOXELAISIMULATIONMODULE_API FString MoodVoiceHint(const FSimWorld& World, FNpcId Id);
/** Vitesse de marche fixee au depart d'un trajet, en pour mille (chagrin 750, peur 1250...). 1000 sans emotion ni phase 7. */
VOXELAISIMULATIONMODULE_API int32 MoodWalkPerMille(const FSimWorld& World, const FNpcRecord& Record);

// ---------- Ecrire ----------
/** LE seul chemin d'ecriture d'une emotion. Ne fait rien si la phase est coupee, le PNJ mort ou non simule, ou hors de la vie
 *  quotidienne (regime histoire : les generations passent sans humeur). */
VOXELAISIMULATIONMODULE_API void AddFeeling(FSimWorld& World, FNpcId Id, EEmotion Emotion, int32 Amount, EFeelingCause Cause, uint32 CauseId);
/** Comme AddFeeling, puis la peur, le chagrin, la colere et la joie passent aux autres de la maison (40 %), une fois.
 *  Exclude : ceux qui l'ont deja recue directement pour ce meme evenement. */
VOXELAISIMULATIONMODULE_API void AddFeelingAndSpread(FSimWorld& World, FNpcId Id, EEmotion Emotion, int32 Amount, EFeelingCause Cause, uint32 CauseId,
	TConstArrayView<FNpcId> Exclude = TConstArrayView<FNpcId>());
/** Ajoute (ou retire) des points a un axe du caractere ou a une valeur, dans la limite du plafond. */
VOXELAISIMULATIONMODULE_API void DriftPersonality(FSimWorld& World, FNpcId Id, EPersonalityAxis Axis, int32 Points);
VOXELAISIMULATIONMODULE_API void DriftValue(FSimWorld& World, FNpcId Id, ESimValue Value, int32 Points);
/** Cree ou ravive une phobie. Cell : centre, en cellules de 20 m. */
VOXELAISIMULATIONMODULE_API void AddPhobia(FSimWorld& World, FNpcId Id, EPhobiaKind Kind, FIntPoint Cell, int32 RadiusCells, int32 Force);
/** Force actuelle d'une phobie (0..250), apres l'usure du temps. */
VOXELAISIMULATIONMODULE_API int32 PhobiaForceNow(const FSimWorld& World, const FSimPhobia& Phobia);
/** La plus forte phobie de ce type dont la zone contient ce point (metres). Hunger : sans lieu. 0 sinon. */
VOXELAISIMULATIONMODULE_API int32 PhobiaAt(const FSimWorld& World, FNpcId Id, EPhobiaKind Kind, FIntPoint Meters);

// ---------- Les evenements de la vie (appeles la ou ils arrivent) ----------
VOXELAISIMULATIONMODULE_API void EmotionOnDeath(FSimWorld& World, FNpcId Dead, bool bFamine);
VOXELAISIMULATIONMODULE_API void EmotionOnBirth(FSimWorld& World, FNpcId Child);
VOXELAISIMULATIONMODULE_API void EmotionOnMarriage(FSimWorld& World, FNpcId A, FNpcId B);
/** 1er janvier, au jour du village, AVANT la remise a zero : bonne ou mauvaise recolte de chaque foyer. */
VOXELAISIMULATIONMODULE_API void EmotionHarvestYear(FSimWorld& World);
/** Menage du Nouvel An : les habitudes fortes de l'annee deviennent caractere. */
VOXELAISIMULATIONMODULE_API void EmotionNewYear(FSimWorld& World);
/** Une crue vient d'emporter LostPerMille de la recolte sur pied d'un foyer. */
VOXELAISIMULATIONMODULE_API void EmotionFloodLoss(FSimWorld& World, FLocationId Home, FIntPoint FieldCenterMeters, int32 LostPerMille);
/** Une ligne de la chronique des terres : terre prise, refusee par le village, defrichement fini. */
VOXELAISIMULATIONMODULE_API void EmotionOnLandChronicle(FSimWorld& World, EChronicleType Type, FNpcId A, FNpcId B);
/** Reveil le ventre vide. */
VOXELAISIMULATIONMODULE_API void EmotionHungryWake(FSimWorld& World, FNpcId Id);
/** Au reveil : la famille manque-t-elle depuis deux fois le delai habituel ? */
VOXELAISIMULATIONMODULE_API void EmotionOnWake(FSimWorld& World, FNpcId Id);
/** Il revient de la halle avec l'aumone : honte, selon son honneur. */
VOXELAISIMULATIONMODULE_API void EmotionAlms(FSimWorld& World, FNpcId Id);
/** Un voisin est venu travailler a son champ : gratitude au chef du foyer (une fois par jour et par foyer). */
VOXELAISIMULATIONMODULE_API void EmotionHelped(FSimWorld& World, FLocationId Home, FNpcId Helper);
/** Le foyer vient d'entamer ses semences : culpabilite chez ses adultes, une fois par saison. */
VOXELAISIMULATIONMODULE_API void EmotionSeedsEaten(FSimWorld& World, FNpcId Cook);
/** Apres un choix par utilite : il pouvait aider le voisin en pleine moisson et ne l'a pas fait. */
VOXELAISIMULATIONMODULE_API void EmotionAfterChoice(FSimWorld& World, const FNpcRecord& Record, const FActivityOptions& Options, int32 Chosen);
/** Apres une fuite immediate : la rupture des fuyards s'arrete, et ceux qui ont laisse un petit de leur maison s'en veulent. */
VOXELAISIMULATIONMODULE_API void EmotionAfterFlight(FSimWorld& World, TConstArrayView<FNpcId> Fled, FIntPoint CenterMeters, int32 ZoneMeters);
/** Un trou de joueur : peur et traumatismes distribues plus tard, par paquets (evenement Shock). La fuite, elle, est immediate. */
VOXELAISIMULATIONMODULE_API void QueueDangerShock(FSimWorld& World, FIntPoint CenterMeters, int32 RadiusM, int32 HeardM);
VOXELAISIMULATIONMODULE_API void ExecuteShock(FSimWorld& World);

// ---------- Activites ----------
/** Le poids de ses emotions et de ses phobies sur une option (termes Emotion et Phobia de la fiche). */
VOXELAISIMULATIONMODULE_API void ApplyEmotionToOption(const FSimWorld& World, const FNpcRecord& Record, FActivityOption& Option);
/** Ce qu'une decision lit de ses emotions, lu UNE fois pour toutes ses options (meme resultat, bien moins cher) :
 *  caractere du moment, rupture en cours, maison effective, intensites. Une decision ne modifie pas le monde. */
struct FEmotionView
{
	int8  PNow[(int32)EPersonalityAxis::Count] = {};   // PersonalityAt, pour chaque axe
	EBreakdownKind Breakdown = EBreakdownKind::None;  // None : pas de rupture en cours
	FLocationId Home;                                 // EffectiveHome
	bool  bActive = false;
	bool  bLevels = false;                       // au moins une emotion non nulle
	bool  bPhobias = false;                      // au moins une phobie de lieu ou d'eau
	int32 Levels[(int32)EEmotion::Count] = {};
};
VOXELAISIMULATIONMODULE_API FEmotionView MakeEmotionView(const FSimWorld& World, const FNpcRecord& Record);
VOXELAISIMULATIONMODULE_API void ApplyEmotionToOption(const FSimWorld& World, const FNpcRecord& Record, const FEmotionView& View, FActivityOption& Option);
/** Les options propres a la phase 7 : aller au cimetiere, rester dans sa rupture. */
VOXELAISIMULATIONMODULE_API void AddEmotionOptions(const FSimWorld& World, const FNpcRecord& Record, FActivityOptions& Options);
struct FSimMind;
VOXELAISIMULATIONMODULE_API void AddEmotionOptions(const FSimWorld& World, const FNpcRecord& Record, const FEmotionView& View, const FSimMind* Mind, FActivityOptions& Options);
/** Fin d'une activite (avant de choisir la suite) : effets propres, fin de rupture, puis verifie la rupture.
 *  Vrai si une rupture commence : l'appelant ne choisit alors pas d'autre activite. */
VOXELAISIMULATIONMODULE_API bool EmotionOnActivityEnd(FSimWorld& World, FNpcId Id, ENpcActivity Finished, FLocationId Where, const FNpcRecord* Known = nullptr);
/** Le stress et les emotions sombres depassent le seuil : il craque. Vrai si une rupture commence. */
VOXELAISIMULATIONMODULE_API bool CheckBreakdown(FSimWorld& World, FNpcId Id);
/** Force une rupture (VoxelAI.Breakdown) ; Kind None = la forme que son caractere choisit. */
VOXELAISIMULATIONMODULE_API bool StartBreakdown(FSimWorld& World, FNpcId Id, EBreakdownKind Kind);
/** Depart definitif : un seul chemin, par SetHome. Faux s'il est le dernier adulte d'une maison avec enfants. */
VOXELAISIMULATIONMODULE_API bool LeaveVillage(FSimWorld& World, FNpcId Id, FLocationId DestinationHome);
/** Une demi-journee apres l'alcool : les minutes de travail au champ comptent moitie. */
VOXELAISIMULATIONMODULE_API int32 EmotionWorkMinutes(const FSimWorld& World, const FNpcRecord& Record, FSimTime ActivityStart, int32 Minutes);

// ---------- Croyances et projets ----------
/** Le risque tel qu'il le voit, emotion et phobies comprises. Sans emotion ni phobie : Min(1000, Bad + Flood) exactement. */
VOXELAISIMULATIONMODULE_API int32 EmotionRiskPerMille(const FSimWorld& World, FNpcId Head, int32 BadPart, int32 FloodPartWithFear,
	int32 FloodPartNoFear, FIntPoint OptionCenterMeters);
/** La meme chose, l'humeur du chef lue une fois pour toutes les parcelles d'une decision de terre. */
struct FEmotionRiskView
{
	bool  bActive = false;
	bool  bFeels = false;                        // peur ou espoir non nuls
	bool  bPhobias = false;
	int64 Mood = 1000;
	FNpcId Head;
};
VOXELAISIMULATIONMODULE_API FEmotionRiskView MakeEmotionRiskView(const FSimWorld& World, FNpcId Head);
VOXELAISIMULATIONMODULE_API int32 EmotionRiskPerMille(const FSimWorld& World, const FEmotionRiskView& View, int32 BadPart, int32 FloodPartWithFear,
	int32 FloodPartNoFear, FIntPoint OptionCenterMeters);
/** Le projet « reserve de grain » : seuil en jours, avance par la phobie de la faim. */
VOXELAISIMULATIONMODULE_API int32 ReserveGrainDaysFor(const FSimWorld& World, const FNpcRecord& Record, int32 BaseDays);
/** L'urgence d'aller demander l'aumone, freinee par l'honneur. */
VOXELAISIMULATIONMODULE_API int32 AlmsUrgency(const FSimWorld& World, const FNpcRecord& Record, int32 Urgency);
/** Le projet « aller sur la tombe » est-il actif aujourd'hui ? Force 0..255. */
VOXELAISIMULATIONMODULE_API int32 VisitGraveStrength(const FSimWorld& World, const FNpcRecord& Record);

// ---------- Cimetiere, derive, menage ----------
/** Place le cimetiere (pres de l'eglise du plan si le village en a une, sinon au bord du village) et reserve sa cellule. */
VOXELAISIMULATIONMODULE_API void EnsureCemetery(FSimWorld& World);
/** Valeurs de naissance de tout le monde (dans l'ordre BirthTime, Id) et index des dossiers. Apres creation et chargement. */
VOXELAISIMULATIONMODULE_API void RebuildEmotionDerived(FSimWorld& World);
/** Un enfant vient de naitre : ses valeurs de naissance. */
VOXELAISIMULATIONMODULE_API void EmotionNoteNewborn(FSimWorld& World, FNpcId Child);
/** Menage quotidien : retire les dossiers d'humeur vides en gardant l'ordre, oublie les aides du jour. */
VOXELAISIMULATIONMODULE_API void CompactMoods(FSimWorld& World);
/** Invariants : index, bornes, tailles. */
VOXELAISIMULATIONMODULE_API bool ValidateEmotions(const FSimWorld& World, FString& OutError);

// ---------- Debug ----------
VOXELAISIMULATIONMODULE_API const TCHAR* EmotionName(EEmotion Emotion);
VOXELAISIMULATIONMODULE_API const TCHAR* FeelingCauseName(EFeelingCause Cause);
VOXELAISIMULATIONMODULE_API const TCHAR* BreakdownName(EBreakdownKind Kind);
VOXELAISIMULATIONMODULE_API const TCHAR* PhobiaName(EPhobiaKind Kind);
VOXELAISIMULATIONMODULE_API const TCHAR* ValueName(ESimValue Value);
/** Les lignes de la fiche : emotions, valeurs et caractere avec leur ecart, phobies, ruptures. */
VOXELAISIMULATIONMODULE_API FString FormatEmotionSheet(const FSimWorld& World, FNpcId Id);
/** VoxelAI.Moods : repartition des emotions, part de gens avec un dossier, octets. */
VOXELAISIMULATIONMODULE_API FString DescribeMoods(const FSimWorld& World);
/** Parse un nom d'emotion (anglais de l'enum ou francais). Count si inconnu. */
VOXELAISIMULATIONMODULE_API EEmotion ParseEmotion(const FString& Text);
VOXELAISIMULATIONMODULE_API EBreakdownKind ParseBreakdown(const FString& Text);

// ---------- Sauvegarde ----------
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimFeeling& F);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimMoodRecord& M);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimLifeMarks& L);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimPhobia& P);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimPendingShock& S);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimBreakdownReason& B);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimSeedGuilt& G);
