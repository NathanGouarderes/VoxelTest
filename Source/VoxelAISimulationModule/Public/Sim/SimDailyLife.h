#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"
#include "Random/SimSeed.h"

struct FSimWorld;

// Regles de la vie quotidienne. Configuration : non sauvegardee.
struct FDailyLifeRules
{
	int32 SleepHours            = 8;
	int32 DefaultWakeHour       = 6;     // sans metier
	int32 WakeBeforeWorkHours   = 1;     // avec metier : lever = debut du travail - 1 h
	int32 WakeJitterMinutes     = 30;    // habitude personnelle : +- 30 min, FIXE pour une personne
	int32 WalkSpeedMmPerSecond  = 1400;  // 1,4 m/s, en entier
	int32 MinActivityMinutes    = 15;    // une activite dure au moins ca apres l'arrivee
};

// ---------- Temps ----------
VOXELAISIMULATIONMODULE_API FSimTime TimeOfDay(FSimTime Time);                       // 0 .. Day-1
VOXELAISIMULATIONMODULE_API FSimTime NextTimeOfDay(FSimTime Now, FSimTime TimeOfDaySeconds); // STRICTEMENT apres Now
VOXELAISIMULATIONMODULE_API bool     IsInDailyWindow(FSimTime TimeOfDaySeconds, FSimTime WindowStart, FSimTime WindowEnd);

// ---------- Qui est concerne ----------
VOXELAISIMULATIONMODULE_API bool IsSimulatedNpc(const FNpcRecord& Record);   // vivant ET PNJ
VOXELAISIMULATIONMODULE_API bool IsInWorld(const FNpcRecord& Record);        // vivant ET (PNJ ou joueur connecte)

// ---------- Deplacements ----------
VOXELAISIMULATIONMODULE_API FSimTime TravelTime(const FSimWorld& World, FLocationId From, FLocationId To);

// ---------- Activites ----------
VOXELAISIMULATIONMODULE_API void EnableDailyLife(FSimWorld& World);
// Choisit l'activite suivante d'un PNJ, remplit State.Activity, programme sa fin.
VOXELAISIMULATIONMODULE_API void StartNextActivity(FSimWorld& World, FNpcId Id, FSimRandom& Rng);

// ---------- Debug ----------
VOXELAISIMULATIONMODULE_API const TCHAR* ActivityName(ENpcActivity Activity);
VOXELAISIMULATIONMODULE_API FString      FormatActivity(const FSimWorld& World, FNpcId Id);