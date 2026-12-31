#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"

struct FSimWorld;

// =====================================================================
//  Phase 9A, section 7 : se battre.
//
//  UNE SEULE PORTE : IFightResolver. Le crime, les blessures et la justice ne connaissent que ce que le combat leur dit :
//  un coup (OnExchange) et une issue (EndFight). Ils ne savent pas COMMENT on s'est battu.
//
//  FCalculatedFight est la premiere version : un calcul, loin comme pres des joueurs. Le vrai systeme de combat sera ecrit
//  plus tard par l'auteur du projet et prendra sa place, pres d'un joueur, avec la geometrie reelle des coups.
//  ATTENTION, ce jour-la : loin des joueurs, on gardera ce calcul. Il faudra alors regler FFightRules pour qu'il donne les
//  MEMES taux de blessures et de morts que le vrai combat, sinon un village observe et un village lointain vivront deux
//  histoires differentes. MeasureFights donne ces taux : comparer les deux avec lui.
//
//  Les tirages ont une cle : (numero du combat, numero de l'echange, personne). JAMAIS l'heure : un combat etale sur
//  quinze secondes devant un joueur donne la meme issue que le meme combat calcule d'un coup.
// =====================================================================

// Valeurs SAUVEGARDEES : ajouter a la fin de chaque liste.
enum class EFightIntent : uint8 { Brawl = 0, Rob = 1, Kill = 2, Duel = 3, Arrest = 4, Count };
enum class EFightWeapon : uint8 { Fists = 0, Stick = 1, Tool = 2, Knife = 3, Blade = 4, Bow = 5, Fire = 6, Blast = 7, Rubble = 8, Count };   // Fire, Blast, Rubble : jamais une arme
enum class EFightPart   : uint8 { Head = 0, Torso = 1, Arm = 2, Leg = 3, Count };
enum class EWoundSeverity : uint8 { None = 0, Light = 1, Strong = 2, Grave = 3 };
enum class EFightEnd : uint8
{
	None = 0,          // il dure encore
	AFled = 1, BFled = 2,
	AYielded = 3, BYielded = 4,
	ADown = 5, BDown = 6,          // a terre, blesse grave
	ADead = 7, BDead = 8,          // tue sur place : seulement avec l'intention Kill
	Spent = 9,                     // dix echanges : ils n'en peuvent plus
	Stopped = 10,                  // on les a separes
	Count
};

struct FFightWeaponDef { const TCHAR* Name; int32 StrongPerMille; int32 GravePerMille; };
VOXELAISIMULATIONMODULE_API const FFightWeaponDef& FightWeaponDef(EFightWeapon Weapon);

// Reglages. Configuration : non sauvegardee.
struct FFightRules
{
	int32 MaxExchanges = 10;
	int32 HitBase = 450, HitPerWound = 60, HitEdgeMax = 150, HitSurprise = 250, HitMin = 100, HitMax = 850;
	int32 HeroEdgeMax = 300;           // phase 11D : ce que des prieres ajoutent a un heros, au plus. FightNow borne la force ordinaire a HitEdgeMax
	int32 GoOnBase = 800, GoOnPerCourage = 2, GoOnPerWound = 130, GoOnPerDealt = 60, GoOnMax = 950;
	int32 FleePerMille = 500;          // celui qui arrete fuit une fois sur deux ; sinon il se rend
	int32 DownDiesPerMille = 250;      // intention Kill : un vaincu a terre ou qui s'est rendu
	int32 ExchangeSeconds = 20;        // loin des joueurs, en temps de jeu
	int32 PartPerMille[(int32)EFightPart::Count] = { 200, 350, 300, 150 };   // [P]
};

// Un combat : tout ce que le calcul lit est fige ici au depart. 32 octets. World.Fights : ceux qui durent encore.
struct FSimFight
{
	uint32 Id = 0;
	FNpcId A, B;                       // A : celui qui commence
	FLocationId Where;                 // invalide : en chemin
	int32  StartMinute = 0;
	int16  EdgeA = 0;                  // avantage de A en force et agilite, -150 a 150 (B a l'oppose)
	int8   CourageA = 0, CourageB = 0;
	uint8  Intent = 0;                 // EFightIntent
	uint8  WeaponA = 0, WeaponB = 0;   // EFightWeapon
	uint8  Index = 0;                  // echanges deja faits
	uint8  WoundsA = 0, WoundsB = 0;   // blessures fortes ou graves RECUES dans ce combat
	uint8  Surprise = 0;               // A frappe avant que B ait compris
	uint8  End = 0;                    // EFightEnd
};
static_assert(sizeof(FSimFight) == 32, "FSimFight : 32 octets");

/** Celui qui recoit les nouvelles d'un combat. La simulation en est une (SimInjury.cpp) ; un essai en est une autre. */
class IFightListener
{
public:
	virtual ~IFightListener() = default;
	/** Author a touche l'autre. Severity : None = le coup n'a pas porte. */
	virtual void OnExchange(uint32 FightId, int32 Index, FNpcId Author, EFightPart Part, EWoundSeverity Severity) = 0;
	virtual void EndFight(uint32 FightId, EFightEnd End) = 0;
};

/** Celui qui decide ce qui se passe entre deux personnes qui se battent. A remplacer par le vrai combat.
 *  Contrat : StartFight une fois ; puis autant d'OnExchange que l'on veut, Index croissant ; puis UN EndFight, toujours,
 *  meme si l'un disparait (Stopped). Tout se passe sur le serveur. */
class IFightResolver
{
public:
	virtual ~IFightResolver() = default;
	virtual void StartFight(const FFightRules& Rules, FSimFight& Fight, IFightListener& Listener) = 0;
	/** Fait avancer le combat d'un echange. Faux : il est fini. */
	virtual bool Step(const FFightRules& Rules, FSimFight& Fight, IFightListener& Listener) = 0;
};

/** Le combat calcule. Sans etat : tout est dans FSimFight. */
class VOXELAISIMULATIONMODULE_API FCalculatedFight : public IFightResolver
{
public:
	virtual void StartFight(const FFightRules& Rules, FSimFight& Fight, IFightListener& Listener) override;
	virtual bool Step(const FFightRules& Rules, FSimFight& Fight, IFightListener& Listener) override;
	/** Jusqu'au bout. */
	void Run(const FFightRules& Rules, FSimFight& Fight, IFightListener& Listener);
};

// Fonctions pures : les deux formules du combat, en pour mille.
VOXELAISIMULATIONMODULE_API int32 FightHitPerMille(const FFightRules& Rules, int32 AttackerWounds, int32 Edge, bool bSurprise);
VOXELAISIMULATIONMODULE_API int32 FightGoOnPerMille(const FFightRules& Rules, int32 Courage, int32 WoundsTaken, int32 WoundsDealt);

/** Les taux de N combats entre gens de force egale : la mesure a comparer quand le vrai combat existera. */
struct FFightMeasure { int32 Fights = 0; int64 Exchanges = 0; int32 StrongWounded = 0; int32 Grave = 0; int32 Killed = 0; int32 Fled = 0, Yielded = 0, Down = 0, Spent = 0; };
VOXELAISIMULATIONMODULE_API FFightMeasure MeasureFights(IFightResolver& Resolver, const FFightRules& Rules, EFightIntent Intent, EFightWeapon WeaponA, EFightWeapon WeaponB, bool bSurprise, int32 Count);

VOXELAISIMULATIONMODULE_API const TCHAR* FightEndName(EFightEnd End);
VOXELAISIMULATIONMODULE_API const TCHAR* FightPartName(EFightPart Part);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimFight& F);
