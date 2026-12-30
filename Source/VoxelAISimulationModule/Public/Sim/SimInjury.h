#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"
#include "Sim/SimFight.h"
#include "Sim/SimMind.h"

struct FSimWorld;

// =====================================================================
//  Phase 9A, section 8 : les blessures et ce qu'elles laissent.
//
//  Une blessure ne sait pas QUI l'a faite : FSimInjury ne porte aucun nom. Celui qui veut le savoir doit l'apprendre.
//  Tout est rare : les tableaux sont creux, tries par habitant, et vides dans un village paisible.
// =====================================================================

// 16 octets. Trois par personne au plus. World.Injuries, triees par Npc (a egalite : ordre d'arrivee).
struct FSimInjury
{
	FNpcId Npc;
	uint8  Part = 0;                   // EFightPart
	uint8  Severity = 0;               // EWoundSeverity
	uint8  Weapon = 0;                 // EFightWeapon : ce que dit la plaie
	uint8  Care = 0;                   // seances de soin recues
	int32  StartMinute = 0;
	int32  EndMinute = 0;
};
static_assert(sizeof(FSimInjury) == 16, "FSimInjury : 16 octets");

// Ce qui reste sur le corps. Bits SAUVEGARDES : ne jamais renumeroter.
namespace BodyMark
{
	enum : uint32
	{
		Limp = 1 << 0, WeakArm = 1 << 1, LostHand = 1 << 2, LostEye = 1 << 3,
		ScarFace = 1 << 4, ScarArm = 1 << 5, JudicialBrand = 1 << 6, Reserved = 1 << 7,
	};
}
struct FSimBodyMarks { FNpcId Npc; uint32 Bits = 0; };   // World.BodyMarks, triees par Npc

struct FInjuryDef { int32 Days; int32 WorkPerMille; int32 WalkPerMille; bool bBed; };
VOXELAISIMULATIONMODULE_API const FInjuryDef& InjuryDef(EFightPart Part, EWoundSeverity Severity);

// Reglages. Configuration : non sauvegardee.
struct FInjuryRules
{
	int32 MaxPerNpc = 3;
	int32 LethalGrave = 250, LethalGraveCared = 120, LethalStrong = 20;   // pour mille
	int32 LethalBladePerMille = 2500;  // [P] reglage 3 : une plaie profonde s'infecte. Couteau et epee : 50 pour mille (forte), 625 (grave)
	int32 MarkGrave = 200, MarkStrong = 30;
	int32 CareSessions = 3;            // [P] trois visites de deux heures : la plaie est soignee
	int32 LimpWalk = 850, WeakArmWork = 850, LostHandWork = 600, LostEyeWork = 900;
};

struct FInjuryStats
{
	int64 Fights = 0, Exchanges = 0;
	int64 ByEnd[(int32)EFightEnd::Count] = {};
	int64 Wounds[4] = {};              // par gravite
	int64 KilledOnSpot = 0, DiedOfWounds = 0, Healed = 0, Marks = 0, CareGiven = 0;
};

/** Blesse. Faux : il est mort, inconnu, ou deja blesse trois fois plus gravement. */
VOXELAISIMULATIONMODULE_API bool AddInjury(FSimWorld& World, FNpcId Npc, EFightPart Part, EWoundSeverity Severity, EFightWeapon Weapon);
/** ESimEventType::InjuryEnd : guerison, sequelle ou mort. Perime si aucune blessure ne finit a cette minute. */
VOXELAISIMULATIONMODULE_API void ExecuteInjuryEnd(FSimWorld& World, FNpcId Npc);
VOXELAISIMULATIONMODULE_API void InjuryOnDeath(FSimWorld& World, FNpcId Npc);

VOXELAISIMULATIONMODULE_API int32 InjuryWorkPerMille(const FSimWorld& World, FNpcId Npc);
VOXELAISIMULATIONMODULE_API int32 InjuryWalkPerMille(const FSimWorld& World, FNpcId Npc);
VOXELAISIMULATIONMODULE_API bool  IsBedridden(const FSimWorld& World, FNpcId Npc);
/** Ce qu'un autre voit sur lui : BodyMark. En attendant le corps voxel, le jeu n'affiche que la boiterie. */
VOXELAISIMULATIONMODULE_API uint32 GetVisibleMarks(const FSimWorld& World, FNpcId Npc);

/** Au lit s'il est alite ; sinon, veiller un blesse (la meme activite Care que pour un malade). */
VOXELAISIMULATIONMODULE_API void AddInjuryOptions(const FSimWorld& World, const FNpcRecord& Record, FActivityOptions& Options);
/** Fin d'une veille, quand la maison n'a pas de malade a soigner. */
VOXELAISIMULATIONMODULE_API bool InjuryCareEnd(FSimWorld& World, FNpcId Carer, FLocationId Where);

/** Un combat entier, tout de suite. None : la porte des actes interdits a refuse, ou l'un des deux ne peut pas se battre.
 *  ATTENTION : l'un des deux peut etre mort au retour ; aucune reference vers Population ne doit survivre a cet appel. */
VOXELAISIMULATIONMODULE_API EFightEnd FightNow(FSimWorld& World, FNpcId A, FNpcId B, FLocationId Where, EFightIntent Intent, EFightWeapon WeaponA, EFightWeapon WeaponB, bool bSurprise, int32 MaxExchanges = MAX_int32);   // MaxExchanges : on les separe apres

VOXELAISIMULATIONMODULE_API bool ValidateInjuries(const FSimWorld& World, FString& OutError);
VOXELAISIMULATIONMODULE_API FString DescribeInjuries(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API FString FormatInjurySheet(const FSimWorld& World, FNpcId Npc);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimInjury& I);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimBodyMarks& M);
