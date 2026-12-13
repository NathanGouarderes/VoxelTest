#pragma once

#include "CoreMinimal.h"
#include "Settlement/SettlementTypes.h"
#include "Structs/FTerrainZones.h"   // ADAPTER : le fichier qui declare FTerrainZone

// Routes -> zones « chemin », decoupees en troncons comme les rivieres (partage du point de jonction).
// SurfaceMaterial : sol de la route sur sa demi-largeur (terre battue par defaut, comme FSettlementMaterials::Earth) ;
// 0 : la route garde l'herbe du terrain (comportement d'avant la phase D3).
VOXELMODULE_API void MakeRoadZones(const TArray<FRoadPath>& Roads, int32& InOutNextId, double VoxPerM, TArray<FTerrainZone>& OutZones,
	uint8 SurfaceMaterial = 3);
