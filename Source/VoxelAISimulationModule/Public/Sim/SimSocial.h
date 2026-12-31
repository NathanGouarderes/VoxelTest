#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"

struct FSimWorld;                                  // declaration anticipee : le monde inclut ce header

// =====================================================================
//  RAISONS D'OPINION
//  Une seule enum pour les raisons CALCULEES et STOCKEES :
//  l'explication les affiche cote a cote.
//  Valeurs SAUVEGARDEES : ne jamais renumeroter, ajouter a la fin.
// =====================================================================
enum class EOpinionReason : uint8
{
	// --- Calculees (jamais stockees) ---
	Parent        = 0,   // B est mon pere ou ma mere
	Child         = 1,   // B est mon enfant
	Sibling       = 2,   // B est mon frere ou ma soeur (un parent en commun suffit)
	Spouse        = 3,   // conjoint actuel : lien reciproque, tous deux vivants
	FormerSpouse  = 4,   // ancien conjoint : lien a sens unique, ou l'un est mort
	Compatibility = 5,   // accord ou desaccord des caracteres
	// --- Stockees (ecrites par des evenements) ---
	Married       = 6,   // "m'a epouse" : s'estompe avec les annees
	LandDispute   = 7,   // "le village lui a donne la terre que je voulais" : rancune
	Quarrel       = 8,   // phase 7 : "on s'est disputes"
	Hosting       = 9,   // phase 7 : "il est reste chez moi et a mange mon pain"
	SharedTime    = 10,  // phase 8 : le temps passe ensemble, FUSIONNE en une ligne par paire (MergeOpinion, SimBond.h)
	Helped        = 11,  // phase 8 : CALCULEE depuis les services recus (HelpedValue, SimCouple.h) ; jamais stockee
	RefusedHelp   = 12,  // phase 8 : "il pouvait m'aider, il a dit non"
	Defiance      = 13,  // phase 8 : "il s'est marie contre mon avis"
	Separation    = 14,  // phase 8 : "il a quitte la maison"
	FamilyAlliance = 15, // phase 8 : nos familles sont liees par un mariage
	Inheritance   = 16,  // phase 8 : "il a eu ma part"
	Reputation    = 17,  // phase 8 : CALCULEE sur le carnet de celui qui juge (ReputationValue, SimTalk.h) ; jamais stockee
	Envy          = 18,  // phase 9 : "il a tout, et moi rien"
	Slander       = 19,  // phase 9 : "on m'en a dit du mal"
	Blows         = 20,  // phase 9 : "il m'a frappe"
	GoodDeal      = 21,  // phase 10 : "il m'a fait un bon prix"
	CheatedMe     = 22,  // phase 10 : "il m'a trompe"
	UnpaidDebt    = 23,  // phase 10 : une dette pas rendue, vue des deux cotes
	DebtPaid      = 24,  // phase 10 : "il a rendu ce qu'il devait"
	GoodBoss      = 25,  // phase 10
	BadBoss       = 26,  // phase 10
	WorkedHoliday = 27,  // phase 10 : "il a travaille un jour saint"
	OrderLate     = 28,  // phase 10B : "sa commande n'arrive pas"
	FaithGap      = 29,  // phase 11A : "son pouvoir est une insulte a ma foi"
	Blamed        = 30,  // phase 11A : "mon malheur vient de lui"
	Sermon        = 31,  // phase 11A : "on nous a demande de l'aider"
	Feast         = 32,  // phase 11D : "il nous a bien recus", ou "il a gagne"
	Count
};

// Calculee a la lecture, donc jamais stockee. A utiliser au lieu de comparer les numeros : Helped est apres des raisons stockees.
inline bool IsComputedReason(EOpinionReason Reason)
{
	return Reason <= EOpinionReason::Compatibility || Reason == EOpinionReason::Helped || Reason == EOpinionReason::Reputation;
}

// Lien du proprietaire d'un souvenir avec le sujet de l'evenement.
// Valeurs SAUVEGARDEES : ne jamais renumeroter.
enum class EMemoryRelation : uint8
{
	Self   = 0,   // c'est moi (mon mariage)
	Spouse = 1,   // mon conjoint (la mort de mon mari)
	Parent = 2,   // mon pere ou ma mere
	Child  = 3,   // mon enfant (sa naissance, sa mort)
	Count
};

// =====================================================================
//  MODIFICATEUR STOCKE : l'opinion de Holder sur Target, pour une raison.
//  Unilateral : l'opinion de B sur A est un AUTRE modificateur.
// =====================================================================
struct FOpinionModifier
{
	FNpcId         Holder;                         // celui qui a l'opinion
	FNpcId         Target;                         // celui sur qui elle porte
	EOpinionReason Reason    = EOpinionReason::Married;
	int16          BaseValue = 0;                  // valeur a la creation, de -100 a +100
	FSimTime       Start     = 0;                  // date de creation
	FSimTime       Duration  = 0;                  // duree de vie ; 0 = permanent

	// Decroissance LINEAIRE : BaseValue au depart, 0 a Start + Duration. Calculee a la demande.
	VOXELAISIMULATIONMODULE_API int32 ValueAt(FSimTime Now) const;
	VOXELAISIMULATIONMODULE_API bool  IsExpired(FSimTime Now) const;   // jamais vrai pour un permanent
};

// =====================================================================
//  SOUVENIR : une REFERENCE vers une ligne de la chronique, pas une copie.
// =====================================================================
struct FMemoryEntry
{
	FNpcId          Owner;                         // celui qui se souvient
	int32           ChronicleIndex = INDEX_NONE;   // la chronique ne se compacte JAMAIS : cet index reste valide
	EMemoryRelation Relation       = EMemoryRelation::Self;
	int16           BaseImportance = 0;            // de 0 a 1000
	FSimTime        Start          = 0;
	FSimTime        FadeDuration   = 0;            // duree avant l'oubli complet ; 0 = inoubliable
	bool            bForgotten     = false;        // oubli PARESSEUX : marque ici, retire au menage annuel

	VOXELAISIMULATIONMODULE_API int32 ImportanceAt(FSimTime Now) const;   // meme decroissance que les opinions
};

// Une ligne de l'explication d'une opinion : ce que verra l'infobulle du joueur.
struct FOpinionLine
{
	EOpinionReason Reason    = EOpinionReason::Compatibility;
	int32          Value     = 0;                  // contribution ACTUELLE
	FSimTime       Since     = 0;                  // origine (0 pour une raison calculee)
	bool           bComputed = true;               // calculee ou stockee
};

// Regles sociales. Configuration : NON sauvegardee, comme FSimRules.
struct FSocialRules
{
	// --- Valeurs des raisons calculees ---
	int32 ParentValue       = 40;
	int32 ChildValue        = 50;
	int32 SiblingValue      = 20;
	int32 SpouseValue       = 40;
	int32 FormerSpouseValue = 15;
	int32 CompatibilityScale = 20;                 // l'accord des caracteres vaut de -20 a +20
	// Poids de chaque axe dans la compatibilite, dans l'ordre de EPersonalityAxis :
	// Courage, Ambition, Sociability, Aggressiveness, Honesty, Curiosity, Discipline, Loyalty.
	int32 CompatibilityWeights[(int32)EPersonalityAxis::Count] = { 1, 1, 1, 1, 3, 1, 1, 2 };

	// --- Modificateurs stockes ---
	int32 MarriedValue         = 30;
	int32 MarriedDurationYears = 30;

	// --- Memoire ---
	int32 MemoryCapacity = 16;                     // souvenirs NON oublies par personnage
	int32 MarriageImportance      = 700;  int32 MarriageFadeYears      = 40;
	int32 ChildBirthImportance    = 600;  int32 ChildBirthFadeYears    = 30;
	int32 DeathOfSpouseImportance = 900;  int32 DeathOfSpouseFadeYears = 40;
	int32 DeathOfChildImportance  = 1000; int32 DeathOfChildFadeYears  = 50;
	int32 DeathOfParentImportance = 800;  int32 DeathOfParentFadeYears = 30;
};

// Cle d'une paire ORIENTEE (Holder, Target) : deux Id de 32 bits dans 64 bits.
inline uint64 MakeOpinionPairKey(FNpcId Holder, FNpcId Target)
{
	return ((uint64)Holder.Value << 32) | (uint64)Target.Value;
}

// ---------- Opinions ----------
VOXELAISIMULATIONMODULE_API void  AddOpinion(FSimWorld& World, FNpcId Holder, FNpcId Target,
	EOpinionReason Reason, int32 BaseValue, FSimTime Duration);
// L'opinion sans une raison (Count : toutes, comme GetOpinion), bornee a +-100. Sans allocation.
VOXELAISIMULATIONMODULE_API int32 GetOpinionExcept(const FSimWorld& World, FNpcId Holder, FNpcId Target, FSimTime Now, EOpinionReason Skip);
VOXELAISIMULATIONMODULE_API int32 GetOpinion(const FSimWorld& World, FNpcId Holder, FNpcId Target, FSimTime Now);
VOXELAISIMULATIONMODULE_API TArray<FOpinionLine> ExplainOpinion(const FSimWorld& World, FNpcId Holder, FNpcId Target, FSimTime Now);
VOXELAISIMULATIONMODULE_API FString FormatOpinion(const FSimWorld& World, FNpcId Holder, FNpcId Target, FSimTime Now);

// ---------- Memoire ----------
VOXELAISIMULATIONMODULE_API void AddMemory(FSimWorld& World, FNpcId Owner, int32 ChronicleIndex,
	EMemoryRelation Relation, int32 BaseImportance, FSimTime FadeDuration);
// Les souvenirs non oublies d'Owner, du plus important au moins important a l'instant Now.
VOXELAISIMULATIONMODULE_API void GetMemories(const FSimWorld& World, FNpcId Owner, FSimTime Now, TArray<FMemoryEntry>& Out);

// ---------- Index et menage ----------
VOXELAISIMULATIONMODULE_API void RebuildSocialIndex(FSimWorld& World);
VOXELAISIMULATIONMODULE_API void CompactSocial(FSimWorld& World);   // retire expires et oublies, puis reconstruit les index

// ---------- Sauvegarde ----------
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FOpinionModifier& Modifier);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FMemoryEntry& Memory);