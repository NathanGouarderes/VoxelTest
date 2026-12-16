#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"

struct FSimWorld;

// =====================================================================
//  FICHE D'UN PNJ (roadmap PNJ, phase 1) : le premier outil de debug.
//  Tout ce qui explique ce qu'il fait : qui il est, ses besoins, son activite, sa terre et pourquoi elle rend ce
//  qu'elle rend, les options qu'il pese en ce moment. Du texte, fabrique a la demande : rien n'est garde.
// =====================================================================

/** La fiche complete. Ne change RIEN au monde (World n'est pas const car les scores passent par son journal, remis en etat). */
VOXELAISIMULATIONMODULE_API FString BuildNpcSheet(FSimWorld& World, FNpcId Id);

/** Quelqu'un a regarder quand on ne donne pas d'Id : le premier paysan qui a une terre, sinon le premier vivant. */
VOXELAISIMULATIONMODULE_API FNpcId FindSheetSubject(const FSimWorld& World);

/** Une ligne par parcelle : position, qualite, recolte de l'annee, foyer. De la meilleure a la pire. */
VOXELAISIMULATIONMODULE_API FString DescribeParcels(const FSimWorld& World, int32 MaxLines);
