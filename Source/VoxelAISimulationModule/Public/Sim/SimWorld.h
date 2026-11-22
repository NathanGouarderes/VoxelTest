#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"
#include "Npc/PopulationGenerator.h"
#include "Sim/SimEvent.h"

// Regles de la vie sociale. Configuration : NON sauvegardee.
struct FSimRules
{
	int32 MinMarriageAgeYears     = 18;
	int32 MaxMarriageAgeYears     = 50;
	int32 MaxSpouseAgeGapYears    = 10;
	int32 FirstAttemptSpreadYears = 8;    // premiere recherche entre 18 et 26 ans
	int32 RetryMinDays            = 60;   // apres un echec, nouvel essai entre 60...
	int32 RetryMaxDays            = 400;  // ...et 400 jours
	int32 MaxChildrenPerCouple    = 6;
	int32 FirstBirthDelayDays     = 280;  // pas de naissance avant ce delai apres le mariage
};

struct FSimWorld
{
	// ---------- Configuration : non sauvegardee, reinjectee avant chaque chargement ----------
	FPopulationGenParams Params;
	FSimRules            Rules;

	// ---------- Etat : sauvegarde ----------
	uint64   WorldSeed          = 0;
	FSimTime Now                = 0;       // avance par sauts, d'evenement en evenement
	uint64   NextEventSeq       = 1;
	uint32   NextBirthHousehold = 0;       // allocateur d'Id des enfants nes en simulation
	uint32   NextBirthMember    = 0;

	TArray<FNpcRecord>      Population;    // vivants ET morts, ordre stable
	TArray<FSimEvent>       EventHeap;     // tas binaire : EventHeap[0] = prochain evenement
	TArray<FChronicleEntry> Chronicle;

	// ---------- Derive : jamais sauvegarde, reconstruit ----------
	TMap<uint32, int32> IndexById;         // Id -> position dans Population

	VOXELAISIMULATIONMODULE_API FNpcRecord*       FindNpc(FNpcId Id);
	VOXELAISIMULATIONMODULE_API const FNpcRecord* FindNpc(FNpcId Id) const;
};

VOXELAISIMULATIONMODULE_API void CreateSimWorld(FSimWorld& World, const FPopulationGenParams& Params,
	const FSimRules& Rules, uint32 NumHouseholds);
VOXELAISIMULATIONMODULE_API void RebuildIndex(FSimWorld& World);
VOXELAISIMULATIONMODULE_API void ScheduleEvent(FSimWorld& World, FSimTime Time, ESimEventType Type,
	FNpcId Primary, FNpcId Secondary = FNpcId());
VOXELAISIMULATIONMODULE_API int32 AdvanceSimTo(FSimWorld& World, FSimTime Target);
VOXELAISIMULATIONMODULE_API bool SerializeSimWorld(FArchive& Ar, FSimWorld& World);
VOXELAISIMULATIONMODULE_API FString FormatChronicle(const FSimWorld& World, int32 MaxLines);