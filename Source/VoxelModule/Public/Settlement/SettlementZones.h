#pragma once

#include "CoreMinimal.h"
#include "Settlement/SettlementTypes.h"
#include "Structs/FTerrainZones.h"   // ADAPTER : le fichier qui declare FTerrainZone

// Routes -> zones « chemin », decoupees en troncons comme les rivieres (partage du point de jonction).
VOXELMODULE_API void MakeRoadZones(const TArray<FRoadPath>& Roads, int32& InOutNextId, double VoxPerM, TArray<FTerrainZone>& OutZones);
