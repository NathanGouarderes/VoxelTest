#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"
#include "Catalog/SimCatalog.h"

// =====================================================================
//  Phase 9 : le registre des crimes, FERME.
//
//  Tout le monde peut inclure ce fichier : il ne donne rien. Les lignes sont privees, et seul FCrimeTruth (SimCrimeTruth.h)
//  sait les lire. Un enqueteur, un juge ou une conversation qui voudrait tricher ne compilerait pas.
//  Qui a le droit d'inclure SimCrimeTruth.h : l'execution des actes, la sauvegarde, la fiche de debug, les essais (TruthIsLocked).
// =====================================================================

// Valeurs SAUVEGARDEES : ajouter avant Count.
enum class ECrimeKind : uint8 { None = 0, Theft = 1, Sabotage = 2, Arson = 3, Assault = 4, Murder = 5, Fraud = 6, Disaster = 7, Count };

struct FSimCrime
{
	uint32      Id = 0;
	FNpcId      Author, Helper, Victim;   // Victim : le chef du foyer vole, ou la personne frappee
	FLocationId Where;
	int32       Minute = 0;
	int32       Amount = 0;            // unites volees ou detruites, ou deniers si Good est vide
	FName       Good;                  // nom de la marchandise : un indice change avec le catalogue
	uint8       Kind = 0;              // ECrimeKind
	uint8       Cause = 0;             // EGrievanceCause, ou None
};

struct FSimThiefHabit { FNpcId Npc; int32 LastDay = 0; int32 Count = 0; };   // vols reussis : le frein moral s'use

class FSimCrimeBook
{
	friend struct FCrimeTruth;
	TArray<FSimCrime>      Rows;       // par Id croissant
	TArray<FSimThiefHabit> Habits;     // tries par Npc
	uint32                 LastId = 0;
};
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimCrimeBook& Book);
