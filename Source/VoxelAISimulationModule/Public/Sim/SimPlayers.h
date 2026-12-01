#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"

struct FSimWorld;

// Lien entre l'identite PERSISTANTE d'un personnage joueur (UUID) et son dossier.
// Etat SAUVEGARDE.
struct FPlayerCharacterLink
{
	FGuid      CharacterGuid;
	FNpcId     NpcId;
	FIntVector LastPositionMeters = FIntVector::ZeroValue;   // ou il a disparu, ou il reapparaitra
};

// Cree le dossier s'il n'existe pas ; sinon renvoie l'existant (idempotent). Ne le rend PAS present.
VOXELAISIMULATIONMODULE_API FNpcId RegisterPlayerCharacter(FSimWorld& World, const FGuid& CharacterGuid, ENpcSex Sex);
VOXELAISIMULATIONMODULE_API FNpcId FindPlayerCharacter(const FSimWorld& World, const FGuid& CharacterGuid);
VOXELAISIMULATIONMODULE_API void   SetPlayerPresence(FSimWorld& World, FNpcId Id, bool bPresent, const FIntVector& PositionMeters);
VOXELAISIMULATIONMODULE_API void   RebuildPlayerIndex(FSimWorld& World);

VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FPlayerCharacterLink& Link);