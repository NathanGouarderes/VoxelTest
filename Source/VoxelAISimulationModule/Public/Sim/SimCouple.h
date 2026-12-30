#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"

struct FSimWorld;
struct FSimLocation;
struct FSimRandom;

// =====================================================================
//  Phase 8A (suite) : les services, les demandes d'aide, et le couple.
//
//  SERVICES : « il a rentre mon ble l'annee de la grele ». Une donnee a part (FSimService, 16 octets), jamais la chronique,
//  qui ne se compacte pas. L'opinion Helped s'en deduit (HelpedValue) ; souvenirs et services partagent les 30 memes places.
//
//  COUPLE : en regime present, l'evenement MarriageAttempt ne marie plus, il cherche quelqu'un a frequenter. Une fois par mois,
//  chaque frequentation continue, demande ou s'arrete ; les familles peuvent refuser ; les amoureux choisissent alors entre
//  renoncer, attendre, insister et passer outre. Puis dot, disputes, depart, annulation.
//  REGLE ABSOLUE : tout ce qui concerne le couple ne concerne que des adultes de 18 ans et plus (check dans CoupleStart).
//
//  L'histoire (bDailyLifeEnabled = false) n'appelle rien de ce fichier : elle marie comme avant.
//  Tout est en entiers, sans hasard cache ; les tableaux sauvegardes sont tries ou dans l'ordre des evenements.
// =====================================================================

// ---------- Services ----------
// Valeurs SAUVEGARDEES : ajouter a la fin.
enum class EServiceKind : uint8
{
	Harvest = 0, Food = 1, Care = 2, Hosting = 3, Mediation = 4, ChildCare = 5,
	Defence = 6,         // inactive jusqu'a la phase 9 : aucun combat n'existe
	Search = 7,          // inactive : aucun objet ne peut se perdre
	Count
};

struct FSimService
{
	FNpcId Owner;        // celui qui se souvient (il a recu)
	FNpcId Helper;
	int32  Day = 0;      // la grele de cette annee-la se retrouve par FarmYears
	uint8  Kind = 0;     // EServiceKind
	uint8  Weight = 0;   // effort, 0..100 ; 0 = oublie (enleve au menage annuel)
	uint8  Fade = 5;     // duree, en annees
	uint8  Pad = 0;
};
static_assert(sizeof(FSimService) == 16, "FSimService : 16 octets");

// Une demande d'aide vue ce matin. Derivee : refaite chaque nuit, jamais sauvegardee.
struct FSimHelpRequest
{
	EServiceKind Kind = EServiceKind::Food;
	FNpcId       Asker;
	FLocationId  Place;
	int32        Urgency = 0;   // 0..1000
};

/** Les maisons a qui l'on peut demander quelque chose : famille, amis, voisins. Jamais tout le village. */
VOXELAISIMULATIONMODULE_API void HomesToAsk(const FSimWorld& World, const FNpcRecord& Asker, TArray<FLocationId>& Out);

// ---------- Couple ----------
// Valeurs SAUVEGARDEES.
enum class ECourtshipKind : uint8 { Courting = 0, Unrecognised = 1, Affair = 2, Count };   // Affair : phase 8C
enum class ECourtshipStage : uint8 { Courting = 0, Waiting = 1, Insisted = 2, Count };     // Insisted : l'ami commun a deja parle
enum class ECoupleOption : uint8 { GiveUp = 0, Wait = 1, Insist = 2, Defy = 3, Count };
enum class EStrainStage : uint8 { Strained = 0, Left = 1, Asked = 2, Count };
enum class EAuthority : uint8 { Mayor = 0, Church = 1, Count };                             // l'eglise : phase 11

// Trie par A. A est celui qui a commence. Une personne n'est que dans une seule ligne.
struct FSimCourtship
{
	FNpcId A;
	FNpcId B;
	int32  StartDay = 0;
	uint8  Kind = 0;
	uint8  Stage = 0;
	uint8  Refusals = 0;
	uint8  Wait = 0;       // mois a attendre avant la prochaine demande
};
static_assert(sizeof(FSimCourtship) == 16, "FSimCourtship : 16 octets");

// La dot est une avance sur l'heritage (8B la deduit). Trie par Npc.
struct FSimAdvance
{
	FNpcId Npc;
	int32  Money = 0;
	int32  GrainKg = 0;
};

// Un couple qui va mal. Npc = celui qui souffre, puis celui qui est parti. Trie par Npc.
struct FSimCoupleStrain
{
	FNpcId Npc;
	FNpcId Other;
	int32  SinceDay = 0;   // debut de l'etape
	uint8  Stage = 0;      // EStrainStage
};

// Pourquoi ce choix apres un refus : les quatre notes, gardees comme pour tous les grands choix.
struct FSimCoupleChoice
{
	FNpcId Npc;
	FNpcId Other;
	int32  Day = 0;
	int16  Accord = 0;
	int16  Scores[(int32)ECoupleOption::Count] = {};   // -1 = impossible
	uint8  Option = 0;
};

// Reglages. Configuration : non sauvegardee.
struct FCoupleRules
{
	bool  bEnabled = true;

	// --- Attirance ---
	int32 SameSexPerMille = 50;            // part de la population, plus ou moins 20 selon la region
	int32 SameSexSpread = 20;
	bool  bUnderFive = false;              // phase 11A : de 30 a 50 pour mille, quelle que soit la foi
	int32 SameSexMax = 100;                // jamais plus de 10 %
	int32 SameSexMarriagePerMille = 500;   // [P] part des regions qui reconnaissent ce mariage ; la phase 11 (cultes) le remplacera

	// --- Chercher ---
	int32 MaxStrangers = 12;               // celibataires tires de l'index par sexe et age
	int32 MaxStrangerReads = 64;           // cases lues au plus pour les trouver
	int32 MaxAgeGapYears = 10;
	int32 DistanceWeight = 2;              // -2 par metre entre les maisons...
	int32 DistanceMax = 300;               // ...au plus -300
	int32 LeadDays = 365;                  // la recherche commence plus tot : la frequentation retarde les noces (mesure)
	int32 WidowGrief = 200;                // au-dessus de ce chagrin, un veuf ne cherche pas
	int32 LoneHomePerMille = 300;          // foyer sans autre adulte : il cherche 30 % plus souvent

	// --- Frequenter ---
	int32 VisitEveryDays = 3;              // chacun va chez l'autre un jour sur trois
	int32 VisitBonus = 400;                // [P] +400 pour mille a la visite
	int32 MinCourtDays = 60;               // [P]
	int32 MaxCourtDays = 300;
	int32 AskOpinion = 35;
	int32 LoveLostGrief = 200;
	int32 GiveUpGrief = 400;
	int32 LoveLostDays = 40;

	// --- Refus ---
	int32 WaitMonths = 3;
	int32 DefianceValue = -40;
	int32 DefianceYears = 15;
	int32 AllianceValue = 15;
	int32 AllianceYears = 20;

	// --- Dot ---
	int32 DowryPerMille = 100;             // [P] 10 % de la bourse, et du grain au-dela de la prochaine moisson

	// --- Disputes et depart ---
	int32 QuarrelAnger = 300;
	int32 QuarrelOpinion = -10;
	int32 StrainOpinion = -30;
	int32 StrainDays = 180;
	int32 SeparationValue = -30;
	int32 SeparationYears = 10;
	int32 SeparationGrief = 400;
	int32 SeparationGriefDays = 90;
	int32 AnnulAfterDays = 90;             // [P]
};

// Reglages des services et des demandes d'aide (FBondRules::bServices les coupe).
struct FServiceRules
{
	int32 MemoryCapacity = 30;             // places communes : souvenirs + services
	int32 WeightPerHour = 5;
	int32 DangerWeight = 30;               // le beneficiaire avait faim ou etait gravement malade
	int32 FadeYears = 5;
	int32 MergeDays = 30;                  // plusieurs journees de la meme moisson : un seul souvenir
	int32 HelpedMax = 30;
	int32 DangerFoodDays = 3;
	// --- Donner a manger ---
	int32 FoodRequestDays = 5;             // moins de 5 jours de vivres, et pas de quoi acheter : on demande
	int32 GiftKgPerMouth = 5;
	int32 GiverKeepsDays = 60;             // on ne donne que si l'on garde deux mois
	int32 AskAgainDays = 30;               // on ne redemande pas avant un mois a qui a refuse
	int32 RefusedValue = -8;
	int32 RefusedCap = 24;
	int32 RefusedYears = 3;
};

// Compteurs du banc : transitoires, ni sauvegardes ni dans l'empreinte.
struct FCoupleStats
{
	int32 Started = 0, Ended = 0, Asked = 0, Refused = 0, Married = 0, Defied = 0, Quarrels = 0, Left = 0, Returned = 0, Annulled = 0, Unrecognised = 0;
	int32 Options[(int32)ECoupleOption::Count] = {};
	int64 DowryMoney = 0, DowryKg = 0;
	int32 Services = 0, FoodAsked = 0, FoodGiven = 0, FoodRefused = 0;
	int64 FoodKg = 0;
	TArray<int32> CourtDays;                // duree de chaque frequentation qui a mene a un mariage
};

// ---------- Services ----------
VOXELAISIMULATIONMODULE_API bool  ServicesOn(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API void  AddService(FSimWorld& World, FNpcId Owner, FNpcId Helper, EServiceKind Kind, int32 Weight);
/** Ce que valent dans l'opinion les services recus : somme des Poids x 3 / 10, chacun s'effacant en 5 ans, 30 au plus. */
VOXELAISIMULATIONMODULE_API int32 HelpedValue(const FSimWorld& World, FNpcId Owner, FNpcId Helper, FSimTime Now);
/** Importance d'un service parmi les souvenirs : Poids x 4 au depart. */
VOXELAISIMULATIONMODULE_API int32 ServiceImportance(const FSimService& Service, FSimTime Now);
/** Nombre de services dont il se souvient, et le plus faible (position dans World.Services, INDEX_NONE sinon). */
VOXELAISIMULATIONMODULE_API int32 CountServices(const FSimWorld& World, FNpcId Owner, int32& OutWeakest, int32& OutImportance);
VOXELAISIMULATIONMODULE_API void  ForgetService(FSimWorld& World, int32 Position);
VOXELAISIMULATIONMODULE_API void  CompactServices(FSimWorld& World);
VOXELAISIMULATIONMODULE_API void  RebuildServiceIndex(FSimWorld& World);
/** Il a travaille Minutes au champ de ce foyer : son chef s'en souviendra. */
VOXELAISIMULATIONMODULE_API void  ServiceFieldHelp(FSimWorld& World, FLocationId FieldHome, FNpcId Helper, int32 Minutes);
/** Chaque nuit : les demandes d'aide du village, et les dons de nourriture. */
VOXELAISIMULATIONMODULE_API void  ServicesVillageDay(FSimWorld& World);

// ---------- Couple ----------
VOXELAISIMULATIONMODULE_API bool  CoupleOn(const FSimWorld& World);
/** Part, pour mille, des gens attires par le meme sexe dans cette region : ne depend QUE de la graine de la region. */
VOXELAISIMULATIONMODULE_API int32 SameSexRatePerMille(const FCoupleRules& Rules, uint64 RegionSeed);
VOXELAISIMULATIONMODULE_API bool  IsDrawnToSameSex(const FCoupleRules& Rules, uint64 RegionSeed, const FNpcRecord& Record);
VOXELAISIMULATIONMODULE_API bool  SameSexMarriageAllowed(const FCoupleRules& Rules, uint64 RegionSeed);
VOXELAISIMULATIONMODULE_API bool  AreAttracted(const FSimWorld& World, const FNpcRecord& A, const FNpcRecord& B);
/** Parents, enfants, freres et soeurs, oncles, tantes, neveux, nieces, cousins germains. */
/** Lui-meme, ses parents et ses grands-parents. A garder quand on compare UNE personne a beaucoup d'autres. */
VOXELAISIMULATIONMODULE_API void NearAncestors(const FSimWorld& World, const FNpcRecord& R, TArray<FNpcId, TInlineAllocator<7>>& Out);
VOXELAISIMULATIONMODULE_API bool  AreNearKin(const FSimWorld& World, const FNpcRecord& A, const FNpcRecord& B);
VOXELAISIMULATIONMODULE_API const FSimCourtship* FindCourtship(const FSimWorld& World, FNpcId Id);
VOXELAISIMULATIONMODULE_API bool  CanCourt(const FSimWorld& World, const FNpcRecord& A, const FNpcRecord& B);
VOXELAISIMULATIONMODULE_API bool  CoupleStart(FSimWorld& World, FNpcId A, FNpcId B);
/** L'evenement MarriageAttempt en regime present. */
VOXELAISIMULATIONMODULE_API void  CoupleSeek(FSimWorld& World, FNpcId Seeker, FSimRandom& Rng);
/** 200 + 5 x opinion sur le pretendant + 3 x opinion sur son chef de foyer - 600 x enjeu x ecart. Refus si < 0. */
VOXELAISIMULATIONMODULE_API int32 FamilyAccord(int32 OpinionOnSuitor, int32 OpinionOnHead, int64 MyWealth, int64 TheirWealth, int64 MedianWealth);
/** Celui qui peut refuser : un parent vivant, sinon le chef du foyer ; invalide s'il decide pour lui-meme. */
VOXELAISIMULATIONMODULE_API FNpcId FamilyDecider(const FSimWorld& World, FNpcId Id);
/** Chaque nuit : disputes, revue mensuelle des frequentations et des couples qui vont mal. */
VOXELAISIMULATIONMODULE_API void  CoupleVillageDay(FSimWorld& World);
VOXELAISIMULATIONMODULE_API void  CoupleMonthly(FSimWorld& World);
VOXELAISIMULATIONMODULE_API void  CoupleOnDailyLifeEnabled(FSimWorld& World);
/** La maison ou aller faire sa cour aujourd'hui, invalide sinon. */
VOXELAISIMULATIONMODULE_API FLocationId CourtshipVisitTarget(const FSimWorld& World, const FNpcRecord& Record);
VOXELAISIMULATIONMODULE_API void  CoupleVisitEnd(FSimWorld& World, FNpcId Visitor, FLocationId Where);
/** Faux si ce couple vit separe ou n'existe plus : la naissance prevue n'a pas lieu. */
VOXELAISIMULATIONMODULE_API bool  CoupleMayHaveChild(const FSimWorld& World, const FNpcRecord& Mother, const FNpcRecord& Father);
/** Une mort : sa frequentation s'arrete, son veuf ou sa veuve pourra chercher de nouveau. */
VOXELAISIMULATIONMODULE_API void  CoupleOnDeath(FSimWorld& World, FNpcId Dead, FNpcId Spouse);
/** Fin d'un mariage par l'autorite : Spouse redevient invalide DES DEUX COTES. */
VOXELAISIMULATIONMODULE_API bool  AnnulMarriage(FSimWorld& World, FNpcId A, FNpcId B);
VOXELAISIMULATIONMODULE_API void  RebuildCoupleDerived(FSimWorld& World);
VOXELAISIMULATIONMODULE_API void  CoupleNoteBorn(FSimWorld& World, int32 PopIndex);
VOXELAISIMULATIONMODULE_API bool  ValidateCouples(const FSimWorld& World, FString& OutError);

// ---------- Debug ----------
VOXELAISIMULATIONMODULE_API const TCHAR* ServiceKindName(EServiceKind Kind);
VOXELAISIMULATIONMODULE_API FString DescribeCouples(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API FString FormatCoupleSheet(const FSimWorld& World, FNpcId Id);

VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimService& S);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimCourtship& C);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimAdvance& A);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimCoupleStrain& S);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimCoupleChoice& C);
