#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"
#include "Sim/SimMind.h"

struct FSimWorld;
struct FSimDate;
struct FSimLocation;

// =====================================================================
//  Phase 12A : le danger.
//
//  UNE SEULE PORTE : ApplyAttack. Le systeme de combat de l'auteur du projet n'aura qu'a l'appeler.
//  Ici, rien n'est anime et aucun voxel n'est lu : la simulation raisonne sur la FORME du trou, en entiers, sur le serveur,
//  meme quand personne ne regarde. Aucun scenario n'est ecrit : chacun choisit, d'apres ce qu'il CROIT.
//
//  Un moins de 16 ans peut etre victime d'une ZONE. Personne ne le VISE jamais : IsAllowedTarget ne change pas, et cette
//  porte ne prend pas de cible, seulement un lieu.
//  Coupee (bEnabled = false) : la simulation est identique a la phase 11.
// =====================================================================

enum class EAttackKind : uint8 { Blast = 0, Cut = 1, Fire = 2, Wave = 3, Count };                        // SAUVEGARDE
/** SAUVEGARDE. Ce que quelqu'un fait dans la seconde. */
enum class EReaction : uint8 { None = 0, Flee = 1, Hide = 2, SeekKin = 3, Help = 4, Beg = 5, Fight = 6, Freeze = 7, Count };
/** SAUVEGARDE. */
enum class EBuildState : uint8 { Intact = 0, Damaged = 1, Dangerous = 2, Uninhabitable = 3, Destroyed = 4, Count };
/** SAUVEGARDE. Ce qui a pese dans la reaction. */
enum class EReactTerm : uint8 { Fear = 0, Exit = 1, Shelter = 2, Bond = 3, Supposed = 4, Courage = 5, Kindness = 6, FirstTime = 7, School = 8, Chance = 9, Count };

struct FSimAttack
{
	int64        TimeSeconds = 0;        // pour le journal ; l'attaque a lieu maintenant
	FInt64Vector CenterCm = FInt64Vector(0, 0, 0);
	int32        RadiusCm = 0;
	int32        Energy = 0;             // lue par les indices : une grande energie se reconnait de loin
	FNpcId       Author;                 // joueur, PNJ, ou personne
	uint8        Kind = 0;               // EAttackKind
	uint8        Flags = 0;
	/** Avec Measured : ce qui manque VRAIMENT a chaque batiment, pour mille, lu dans les voxels. Sinon la simulation l'estime. */
	TArray<TPair<FLocationId, int32>> Missing;
	/** Ou se tient VRAIMENT une foule, en metres, quand le jeu lui a choisi une place libre. Sinon : au lieu de la reunion. */
	TArray<TPair<FLocationId, FIntPoint>> Gathered;
};
namespace AttackFlag { enum : uint8 { Masked = 1, OnlyHole = 2, Measured = 4, Collapses = 8 }; }   // Collapses : la chute sera dite par ApplyCollapse, on n'ensevelit personne ici   // OnlyHole : la terre seule, personne n'est touche. Measured : voir FSimAttack::Missing

// ---------- Phase 12B : ce qui est tombe ----------
/** Un batiment apres une chute, lu dans les voxels par le jeu. Quatre etages au plus. Des entiers seulement. */
struct FSimFallen
{
	FLocationId Place;
	int32 Missing = 0;                   // pour mille, trou et chute ensemble
	int32 Margin = MAX_int32;            // appui / besoin du point le plus faible encore debout
	int32 Roof = 0;                      // pour mille du toit parti
	uint8 Floors = 1;
	uint8 WarnSeconds = 0;               // il a craque avant de ceder : 0, ou 2 a 6
	uint8 bFell = 0;                     // quelque chose est tombe ; sinon, seulement un etat
	int16 Under[4] = {};                 // par etage : part de la surface couverte, pour mille
	int16 DepthCm[4] = {};               // et hauteur moyenne de gravats au-dessus de celui qui s'y trouve
};

struct FAttackResult
{
	int32 Dead = 0, Grave = 0, Strong = 0, Light = 0, Buried = 0, Reacting = 0, Heard = 0;
	int32 Buildings = 0, Homes = 0;      // touches ; foyers sans toit
	uint32 Crater = 0;
};

// ---------- Etat, sauvegarde ----------
struct FSimCrater                        // 40 octets. World.Craters, par numero
{
	int64  X = 0, Y = 0;                 // cm
	int32  Z = 0;
	int32  RadiusCm = 0;
	int32  Minute = 0;
	uint32 Id = 0;
	int32  FilledCm = 0;                 // phase 12D : terre remise, depuis le fond
	uint8  Kind = 0, Flags = 0;
	uint16 Pad = 0;
};
static_assert(sizeof(FSimCrater) == 40, "FSimCrater : 40 octets");

struct FSimBuildState                    // 16 octets. World.BuildStates, par lieu : les batiments abimes, et ceux que l'on a repares
{
	FLocationId Place;
	uint16 Missing = 0;                  // pour mille
	uint8  State = 0;                    // EBuildState
	uint8  Flags = 0;
	int32  ReadyDay = 0;                 // quand il resservira ; 0 : il sert deja
	uint32 Repaired = 0;                 // les trous jusqu'a celui-ci sont rebouches ici
};
static_assert(sizeof(FSimBuildState) == 16, "FSimBuildState : 16 octets");

struct FSimBuried                        // World.BuriedPeople, tries par personne
{
	FNpcId      Npc;
	FLocationId Building;
	int32       SinceMinute = 0;
	int32       DeathMinute = 0;         // tire UNE fois, a l'instant ou il est enseveli
	int32       NeedLitres = 0, DugLitres = 0;
	uint16      DepthCm = 0;
	uint8       Severity = 0;            // EWoundSeverity
	uint8       bDead = 0;
};
struct FSimBody { FNpcId Npc; int32 X = 0, Y = 0; int32 Minute = 0, CoveredMinute = 0; };   // un corps immobile, intact. Jamais une plaie
struct FSimReaction                      // World.Reactions, tries par personne : la derniere fois qu'il a eu a choisir
{
	FNpcId      Npc;
	int32       Minute = 0;
	FLocationId Where;
	FNpcId      For;                     // celui qu'il cherche ou qu'il aide
	int16       Score[(int32)EReaction::Count] = {};
	int16       Terms[(int32)EReactTerm::Count] = {};   // ceux du choix retenu
	uint8       Choice = 0;              // EReaction
	uint8       Times = 0;               // combien de fois dans sa vie, 255 au plus
	uint8       bFalse = 0;              // une fausse alerte
	uint8       Pad = 0;
	int32       FrozeMinute = 0;         // 0 : jamais. On ne reste pas fige deux fois dans l'heure
	int32       DeafUntil = 0;           // sourd un moment, apres un bruit trop proche
};
struct FSimPendingReaction
{
	FNpcId Npc; int32 X = 0, Y = 0; int32 RadiusM = 0; int32 Fear = 0; FNpcId Author; uint8 bFalse = 0;
	int16  Voice = 1;                    // ce qu'une voix calme retire ; 1 : pas encore lu
};
struct FSimRefuge { FLocationId Place; int32 Day = 0; uint8 bWatch = 0; };   // ce que le village a decide a froid

// ---------- Reglages : non sauvegardes ----------
struct FDisasterRules
{
	bool  bEnabled = true;
	bool  bShowChildBodies = true;       // pour un serveur ou une version vendue
	int32 MaxAttackRadiusCm = 0;         // 0 : aucune limite
	int32 FieldSpreadM = 8;                // des gens au meme champ ne sont pas au meme point
	int32 MinCraterCm = 150;             // en dessous, le trou n'est pas retenu
	int32 KeepCraters = 4096;
	// ---------- Qui est touche ----------
	int32 GraveUpTo = 1500, WoundUpTo = 3000;          // en pour mille du rayon
	int32 GraveDies = 300;               // pour mille, entre 1 et 1,5 rayon
	int32 StrongPerMille = 350;          // sinon, une blessure legere
	int32 MaxProtectionCm = 300, WallCm = 35, CellarFactor = 2;
	int32 DeafMinutes = 120;             // sourd : il n'entend ni un cri, ni une voix qui calme
	// ---------- Batiments ----------
	int32 HouseHalfCm[3] = { 500, 400, 600 };          // demi-largeur, demi-profondeur, hauteur
	int32 WorkHalfCm[3] = { 600, 500, 600 };
	int32 DamagedFrom = 20, UninhabitableFrom = 300, DestroyedFrom = 700;
	int32 DangerousMargin = 1500;        // phase 12B : moins de 1,5 fois l'appui necessaire
	int32 RoofOpenFrom = 150;            // un toit ouvert : inhabitable
	int32 YieldPerMille = 10;            // par jour de pluie ou de crue, un batiment dangereux cede
	int32 YieldRainMm = 5;
	int32 YieldMissing = 500;            // sans voxels pour le dire (banc, village jamais visite)
	bool  bVoxelsTell = false;           // le jeu le met : c'est lui qui dit ce qui tombe
	int32 StepCmPerSecond = 150;         // pour sortir pendant les craquements
	int32 ExitCm = 900, StairsCm = 450;  // le plus long chemin jusqu'a la porte, et par etage
	int32 RepairDays = 20, RepairDaysPerMille = 250;   // avant la phase 12D : un batiment se repare avec le temps
	// ---------- Ensevelis ----------
	int32 BuryPerMille = 1300;           // x la part manquante du batiment
	int32 DepthMinCm = 60, DepthMaxCm = 320;
	int32 LitresPerMetre = 2000;
	int32 DigLitresPerHour = 300;        // 3 m3 par personne et par jour de dix heures
	int32 MaxDiggers = 6, DigMinutes = 120, SearchMeters = 250;
	int32 MissingDays = 30;              // puis le deuil, sans corps
	// ---------- Reagir ----------
	int32 SightMeters = 60, SecondHand = 500;          // voir trois personnes fuir : un danger de moitie
	int32 FleersNeeded = 3, FleersMax = 12, CrowdCell = 16, CrowdMinutes = 5;
	int32 CalmMeters = 20, CalmFear = -300;
	int32 AuthorMeters = 25, HelpMeters = 40;
	int32 FarFear = 150;                 // il entend, il ne voit rien : assez pour penser aux siens
	int32 FreezeRestMinutes = 60;
	int32 BatchAbove = 200, Batches = 10;
	int32 KeepReactionDays = 365;
	// ---------- Fausses alertes ----------
	int32 FalsePerMille = 25;            // par jour d'orage, dans l'annee qui suit un vrai danger
	int32 FalseMinutes = 240;
	// ---------- Reconnaitre ----------
	int32 RecogniseFrom = 500;
	int32 HealerPatients = 6;            // plaies graves ou fortes qu'un guerisseur suit en un jour
};
struct FDisasterStats                    // jamais sauvegarde
{
	int32 Attacks = 0, Dead = 0, Buried = 0, Freed = 0, DiedUnder = 0, Missing = 0, Contagion = 0, Calmed = 0;
	int32 Yielded = 0, GotOut = 0;       // phase 12B
	int32 FalseAlarms = 0, FalseFled = 0, Recognised = 0, Wrong = 0, WrongPlace = 0, Untreated = 0, Trampled = 0;
	int32 Reactions[(int32)EReaction::Count] = {}, FreeingHours = 0;
	FString Parent, False, Freeing;      // des recits, pour le rapport
};

// ---------- Fonctions pures ----------
/** La ligne du tableau : 0 mort, 1 grave, 2 legere ou forte, 3 rien. */
VOXELAISIMULATIONMODULE_API int32 AttackRow(const FDisasterRules& Rules, int64 DistanceCm, int32 RadiusCm);
/** Minutes de vie sous les gravats : 70 % a 6 h, 45 % a 24 h, 20 % a 48 h, 5 % a 72 h. Draw : 0 a 9999. */
VOXELAISIMULATIONMODULE_API int32 BuriedMinutes(int32 Draw, bool bGrave);
/** Ce qui manque a un batiment, pour mille : 120 points de sa boite, ceux qui tombent dans une boule. L'ordre des trous ne compte pas. */
VOXELAISIMULATIONMODULE_API int32 MissingPerMille(const FSimWorld& World, const FSimLocation& Place, uint32 AfterCrater = 0);
VOXELAISIMULATIONMODULE_API EBuildState BuildStateOf(const FDisasterRules& Rules, int32 Missing);

// ---------- Agir ----------
VOXELAISIMULATIONMODULE_API bool DisasterOn(const FSimWorld& World);
/** LA porte. Ordre : trou, victimes, batiments, ensevelis, temoins, peur. Une seule transaction. */
VOXELAISIMULATIONMODULE_API FAttackResult ApplyAttack(FSimWorld& World, const FSimAttack& Attack);
/** Phase 12B. Ce qui vient de tomber : l'etat des batiments, et qui est dessous. Jamais par le contact d'un morceau anime.
 *  bAlarm : personne n'avait encore eu peur (un batiment qui cede tout seul). */
VOXELAISIMULATIONMODULE_API FAttackResult ApplyCollapse(FSimWorld& World, TConstArrayView<FSimFallen> Fallen, FNpcId Author, bool bAlarm);
/** Un degat ancien, d'avant ce village : le batiment prend son etat, ceux qui y vivaient ont deja un hote. Ni victime, ni perte, ni peur. Vrai si l'etat change. */
VOXELAISIMULATIONMODULE_API bool NoteOldDamage(FSimWorld& World, FLocationId Place, int32 MissingPerMille, EBuildState AtLeast = EBuildState::Intact);
/** Ce que vaut un batiment lu dans les voxels, au-dela de la matiere qui manque : toit ouvert, appui trop faible. */
VOXELAISIMULATIONMODULE_API EBuildState StateFromVoxels(const FDisasterRules& Rules, int32 Margin, int32 Roof);
/** Fait choisir au plus Max personnes. AdvanceSimTo les fait toutes choisir d'abord : etaler ne change aucun resultat. Rend ce qui reste. */
VOXELAISIMULATIONMODULE_API int32 PumpReactions(FSimWorld& World, int32 Max = MAX_int32);
/** Un cri, un orage, un menteur. Rend le nombre de ceux qui y croient. */
VOXELAISIMULATIONMODULE_API int32 FalseAlarm(FSimWorld& World, FNpcId Crier, FIntPoint Meters);
/** ESimEventType::Rescue. Avec quelqu'un : sa vie sous les gravats finit. Sans personne : la minute suivante d'une foule qui court. */
VOXELAISIMULATIONMODULE_API void ExecuteRescue(FSimWorld& World, FNpcId Buried);
/** Il est mort dessous, de faim ou d'age : le tas doit le savoir. KillNpc l'appelle. */
VOXELAISIMULATIONMODULE_API void BuriedDied(FSimWorld& World, FNpcId Npc);
VOXELAISIMULATIONMODULE_API void ReactionEnd(FSimWorld& World, FNpcId Id, FLocationId Where);
VOXELAISIMULATIONMODULE_API int32 RescueEnd(FSimWorld& World, FNpcId Id, FLocationId Where, int32 Minutes);
VOXELAISIMULATIONMODULE_API void AddRescueOptions(const FSimWorld& World, const FNpcRecord& Record, FActivityOptions& Options);
/** Quelqu'un (un joueur, un mage) retire des gravats ici. Rend le nombre de personnes degagees. */
VOXELAISIMULATIONMODULE_API int32 ClearRubble(FSimWorld& World, FLocationId Building, int32 Litres, FNpcId By);
/** Le lieu le plus sur du village, vu ses trous. Invalide : aucun. */
VOXELAISIMULATIONMODULE_API FLocationId PickRefuge(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API void DisasterVillageDay(FSimWorld& World, const FSimDate& Date);

// ---------- Lire ----------
VOXELAISIMULATIONMODULE_API const FSimBuildState* FindBuildState(const FSimWorld& World, FLocationId Place);
/** On peut y travailler ou y dormir. */
VOXELAISIMULATIONMODULE_API bool IsPlaceUsable(const FSimWorld& World, FLocationId Place);
VOXELAISIMULATIONMODULE_API const FSimBuried* FindBuried(const FSimWorld& World, FNpcId Npc);
VOXELAISIMULATIONMODULE_API FSimActivityChoice TrappedActivity(const FSimWorld& World, const FNpcRecord& Record);
VOXELAISIMULATIONMODULE_API const FSimReaction* FindReaction(const FSimWorld& World, FNpcId Npc);
VOXELAISIMULATIONMODULE_API const TCHAR* ReactionName(EReaction Reaction);
VOXELAISIMULATIONMODULE_API const TCHAR* BuildStateName(EBuildState State);
VOXELAISIMULATIONMODULE_API FString FormatDisasterSheet(const FSimWorld& World, FNpcId Npc);
VOXELAISIMULATIONMODULE_API FString DescribeDisasters(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API bool ValidateDisasters(const FSimWorld& World, FString& OutError);
VOXELAISIMULATIONMODULE_API void SerializeDisasters(FArchive& Ar, FSimWorld& World);
