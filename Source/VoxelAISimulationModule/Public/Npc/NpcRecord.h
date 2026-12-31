#pragma once

#include "CoreMinimal.h"
#include "Catalog/SimCatalog.h"   // FRecipeIndex

// =====================================================================
//  IDENTIFIANTS TYPES
//  Un FNpcId ne peut pas etre passe la ou un FLocationId est attendu :
//  le compilateur refuse le melange. Avec des uint32 nus, il l'accepterait.
// =====================================================================
template <typename TTag>
struct TSimId
{
	uint32 Value = 0;                                            // 0 = "aucun" : jamais attribue a une entite
	bool IsValid() const { return Value != 0; }

	friend bool operator==(TSimId A, TSimId B) { return A.Value == B.Value; }
	friend bool operator!=(TSimId A, TSimId B) { return A.Value != B.Value; }
	friend uint32 GetTypeHash(TSimId Id) { return ::GetTypeHash(Id.Value); }   // cle de TMap / TSet
	friend FArchive& operator<<(FArchive& Ar, TSimId& Id) { return Ar << Id.Value; }  // sauvegarde
};

// Les "tags" ne sont jamais definis : ils servent seulement a distinguer les types.
struct FNpcTag; struct FLocationTag; struct FFactionTag; struct FCultureTag; struct FJobTag;
struct FSkillTag; struct FItemTypeTag; struct FItemInstanceTag; struct FAmbitionTag;

using FNpcId = TSimId<FNpcTag>;           // un personnage (PNJ ou personnage joueur)
using FLocationId = TSimId<FLocationTag>;      // maison, forge, taverne, caserne...
using FFactionId = TSimId<FFactionTag>;       // royaume, clan, guilde
using FCultureId = TSimId<FCultureTag>;       // donne la liste de noms, les coutumes
using FJobId = TSimId<FJobTag>;           // pointe vers une DEFINITION de metier
using FSkillId = TSimId<FSkillTag>;         // pointe vers une DEFINITION de competence (qui porte son domaine)
using FItemTypeId = TSimId<FItemTypeTag>;      // objet en vrac : "pain", "minerai de fer"
using FItemInstanceId = TSimId<FItemInstanceTag>;  // objet UNIQUE : une epee forgee par un joueur
using FAmbitionId = TSimId<FAmbitionTag>;      // pointe vers une DEFINITION d'ambition

// =====================================================================
//  TEMPS DE SIMULATION
//  Entier : exact, deterministe, sauvegarde sans perte. Independant des frames.
// =====================================================================
using FSimTime = int64;                                          // secondes de jeu depuis l'origine du monde

namespace SimTime
{
	constexpr FSimTime Hour = 3600;
	constexpr FSimTime Day = 24 * Hour;
	constexpr FSimTime Year = 365 * Day;                         // calendrier simplifie, a affiner plus tard
}

// =====================================================================
//  ENUMERATIONS
//  "Count" en dernier : sert de taille aux tableaux fixes.
//  Pas de UENUM : ce module n'a pas besoin du reflet d'Unreal.
// =====================================================================
enum class ENpcSex : uint8 { Female, Male, Count };

// Nature du dossier. Valeurs SAUVEGARDEES : ajouter a la fin.
enum class ENpcKind : uint8
{
	Npc = 0,     // simule : evenements de vie, activites, metier
	PlayerCharacter = 1,     // personnage d'un joueur : jamais simule, ne vieillit pas
	Count
};

enum class EPersonalityAxis : uint8   // axes continus, de -100 a +100
{
	Courage, Ambition, Sociability, Aggressiveness, Honesty, Curiosity, Discipline, Loyalty,
	Count
};

enum class ENeed : uint8              // besoins calcules a la demande
{
	Hunger, Thirst, Fatigue, Stress,
	Count
};

enum class EInterest : uint8          // passions : poids sur des categories d'activites (phase B)
{
	Combat, Craft, Trade, Knowledge, Festivity, Nature, Art, Faith,
	Count
};

enum class ESkillDomain : uint8       // le DOMAINE seulement ; les competences sont des donnees
{
	MartialArts, Ki, Magic, Fruit, KiSpirit, Craft,
	Count
};

enum class EPhysicalAttribute : uint8 // la PUISSANCE, distincte du savoir-faire
{
	Strength, Endurance, Agility,
	Count
};

// Activite en cours. Valeurs SAUVEGARDEES : ajouter a la fin.
enum class ENpcActivity : uint8
{
	None = 0,               // pas d'activite (histoire, mort, joueur)
	Idle = 1,               // a la maison, sans rien de particulier
	Sleep = 2,
	Work = 3,
	Eat = 4,                 // a la maison : consomme du pain s'il y en a
	Relax = 5,               // a la taverne : consomme une biere s'il y en a
	Carry = 6,               // une course : passe par Via (le champ, la halle), finit a Location (la maison, l'atelier)
	Visit = 7,               // chez un parent ou un enfant d'une autre maison (phase 6 : temps libre)
	Flee = 8,                // a l'abri d'un danger (phase 6 : interruption)
	Mourn = 9,               // au cimetiere (phase 7 : le chagrin)
	Binge = 10,              // rupture : boire a la taverne (phase 7)
	Quarrel = 11,            // rupture : une dispute, sans coups (phase 7)
	RunAway = 12,            // rupture : partir quelques jours chez un parent, ou s'isoler au bord du village (phase 7)
	Collapse = 13,           // rupture : effondre a la maison, il ne travaille plus (phase 7)
	Play = 14,               // un enfant joue chez un camarade (phase 8)
	Care = 15,               // au chevet d'un malade (phase 8)
	Steal = 16,              // chez un autre, ou dans son champ (phase 9). Ne jamais l'envoyer tel quel a un client
	Held = 17,               // au cachot ou au pilori (phase 9B)
	Forage = 18,             // un hors-la-loi cherche a manger dans les bois (phase 9C)
	Trade = 19,              // au marche ; Via : la maison ou l'atelier pour qui il vend et achete (phase 10B)
	HireWait = 20,           // a l'aube, sur la place : il attend qu'un patron le prenne (phase 10B)
	Travel = 21,             // sur la route (phase 10D)
	School = 22,             // phase 10C
	Serve = 23,              // domestique, dans la maison de son patron (phase 10B)
	Ceremony = 24,           // phase 11A : au lieu sacre, le jour de repos
	Assembly = 25,           // phase 11C : sur la place, une fois par saison
	Feast = 26,              // phase 11D : a une fete
	React = 27,              // phase 12A : au danger. Laquelle : World.Reactions
	Rescue = 28,             // phase 12A : il creuse dans les gravats
	Trapped = 29,            // phase 12A : il est dessous
	Count
};

// =====================================================================
//  BESOIN : valeur + date + rythme. Jamais mis a jour a chaque tick.
// =====================================================================
struct FNpcNeed
{
	int32    ValueAtStamp = 0;                                   // pour mille : 0 = satisfait, 1000 = critique
	int32    Fraction = 0;                                       // reste non encore compte, en 1/3600 de point (0..3599)
	int32    RatePerHour = 0;                                   // variation par heure de jeu (negatif = redescend)
	FSimTime Stamp = 0;                                   // date de la derniere ecriture

	VOXELAISIMULATIONMODULE_API int32 ValueAt(FSimTime Now) const;              // valeur a l'instant Now, bornee a [0, 1000]
	VOXELAISIMULATIONMODULE_API void  SetValue(int32 NewValue, FSimTime Now);   // ex. : il vient de manger
	VOXELAISIMULATIONMODULE_API void  SetRate(int32 NewRate, FSimTime Now);     // ex. : il commence a travailler a la forge
};

// =====================================================================
//  IDENTITE : tout ce que la graine sait regenerer.
//  Phase E : ces champs ne seront plus stockes, seulement recalcules.
// =====================================================================
struct FNpcIdentity
{
	FNpcId     Id;                                               // stable a vie, reference par tout le reste
	uint64     Seed = 0;                                         // ex. : hash(id de la ville, numero de l'habitant)
	FSimTime   BirthTime = 0;                                    // l'age se DEDUIT de l'horloge
	ENpcSex    Sex = ENpcSex::Female;
	FCultureId Culture;                                          // choisit les listes de noms
	uint16     FirstNameIndex = 0;                               // indice dans la liste de prenoms de la culture
	uint16     FamilyNameIndex = 0;                              // herite du pere a la generation
	uint16     AdultHeightCm = 0;                                // la taille actuelle se deduit de l'age
	FNpcId     Father;                                           // l'arbre genealogique se DEDUIT de ces deux liens
	FNpcId     Mother;
	int8       Personality[(int32)EPersonalityAxis::Count] = {}; // -100..+100 ; les traits lisibles se deduisent par seuil
	uint32     AppearanceSeed = 0;                               // meme visage a chaque visite
	ENpcKind   Kind = ENpcKind::Npc;                             // PNJ ou personnage joueur : ne change jamais
};

// =====================================================================
//  ETAT LENT : change par evenements. Phase E : ira dans le journal.
// =====================================================================
struct FNpcSkill
{
	FSkillId Skill;                                              // la definition porte le domaine et ses regles
	uint16   Mastery = 0;                                        // niveau atteint
	uint32   Experience = 0;                                     // pratique accumulee vers le niveau suivant
};

struct FNpcItemStack                                             // objet en vrac
{
	FItemTypeId Type;
	int32       Quantity = 0;
};

// Activite en cours : ou, quand, avec qui. Place ICI : tous les types qu'elle utilise sont declares.
struct FNpcActivity
{
	ENpcActivity Type = ENpcActivity::None;
	FLocationId  Via;                      // Carry : ou il charge et marchande. Invalide sinon.
	FLocationId  From;                     // lieu de depart du trajet
	FLocationId  Location;                 // lieu de l'activite (destination)
	FSimTime     Start = 0;               // depart
	FSimTime     Arrive = 0;               // arrivee = Start + trajet
	FSimTime     End = 0;               // fin de l'activite (>= Arrive)
	FNpcId       Partner;                  // B6 : avec qui. Invalide pour l'instant.
	uint64       EndEventSeq = 0;          // Seq de l'evenement "fin" programme : sert a ignorer les perimes
	FName        Recipe;                   // Work : la recette du catalogue (sauvegardee PAR SON NOM)
	FRecipeIndex RecipeIndex;              // derive : resolu depuis Recipe au chargement, jamais sauvegarde
};

struct FNpcState
{
	bool        bAlive = true;
	FSimTime    DeathTime = 0;                                   // un mort reste dans l'arbre et la chronique
	FJobId      Job;
	FLocationId Home;                                            // domicile : change en cas de demenagement
	FLocationId CurrentLocation;                                 // ou il se trouve maintenant : change toute la journee
	FNpcId      Spouse;
	FFactionId  Faction;
	uint8       FactionRank = 0;
	int64       Money = 0;                                       // separe de l'inventaire : conserve exactement (QE.2)
	uint16      Attributes[(int32)EPhysicalAttribute::Count] = {};
	int32       DomainCapacity[(int32)ESkillDomain::Count] = {}; // reserve de ki, mana... par domaine
	uint8       Interests[(int32)EInterest::Count] = {};         // poids 0..255 ; initialises par la graine, peuvent evoluer
	TArray<FNpcSkill>       Skills;                              // courte : 0 a 3 pour un civil
	TArray<FNpcItemStack>   Stacks;
	TArray<FItemInstanceId> UniqueItems;                         // references : l'objet vit dans la table du monde
	FAmbitionId  Ambition;                                       // moteur des histoires a long terme
	FNpcActivity Activity;                                       // B1 : ce qu'il fait maintenant
	bool         bPresent = true;                                // joueurs : connecte ou non. PNJ : faux s'il a quitte la region (phase 9C).
	uint16       HungryDays = 0;                                 // reveils le ventre vide, moins les bons : au bout, la mort
};

// =====================================================================
//  DOSSIER COMPLET
//  Phase 0 : un dossier par PNJ, range dans un tableau indexe par Id.
//  Simple a faire marcher et a MESURER ; on decoupera en phase E.
//  Volontairement PAS un UObject : le ramasse-miettes ne doit pas le voir.
// =====================================================================
struct FNpcRecord
{
	FNpcIdentity Identity;
	FNpcState    State;
	FNpcNeed     Needs[(int32)ENeed::Count];

	VOXELAISIMULATIONMODULE_API int32            GetAgeYears(FSimTime Now) const;
	VOXELAISIMULATIONMODULE_API int32            GetHeightCm(FSimTime Now) const;   // croissance jusqu'a la taille adulte
	VOXELAISIMULATIONMODULE_API const FNpcSkill* FindSkill(FSkillId Skill) const;   // nullptr s'il ne la possede pas
	VOXELAISIMULATIONMODULE_API FNpcSkill* FindSkill(FSkillId Skill);
};

// Sauvegarde / rechargement.
// Une seule fonction par type sert aux deux sens : l'ordre des champs est donc identique.
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FNpcNeed& Need);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FNpcIdentity& Identity);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FNpcSkill& Skill);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FNpcItemStack& Stack);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FNpcActivity& Activity);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FNpcState& State);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FNpcRecord& Record);

VOXELAISIMULATIONMODULE_API bool SerializeNpcPopulation(FArchive& Ar, TArray<FNpcRecord>& Records);
