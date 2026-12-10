#pragma once

#include "CoreMinimal.h"
#include "Structs/FRiverGenerator.h"

/**
 * Un ruban de surface d'eau le long d'une serie de points "mouilles" d'une riviere.
 * Donnee pure : aucun UObject, aucun RMC. Peut etre construit sur n'importe quel thread.
 *
 * Le point k du ruban possede les sommets 2k (gauche) et 2k+1 (droite).
 * Les triangles se deduisent de cet ordre (voir AChunckManager::BuildRiverWater).
 */
struct FRiverWaterStrip
{
    FVector            Origin = FVector::ZeroVector;   // cm monde (double) : position du composant
    TArray<FVector3f>  Positions;                      // cm, RELATIFS a Origin ; 2 par point
    TArray<FVector3f>  Tangents;                       // sens d'ecoulement (Z = 0) ; 1 par point
    TArray<FVector2f>  UVs;                            // U = distance / UVTileM, V = 0 gauche / 1 droite ; 2 par point
};

/**
 * Decoupe la riviere en series de points ou le lit est creuse sous le sol naturel,
 * et produit un ruban par serie d'au moins 2 points. AJOUTE a OutStrips (ne vide pas).
 *
 * @param VoxelSize    cm par voxel (10)
 * @param BankMarginM  marge cachee sous la berge, en m (1)
 * @param UVTileM      longueur d'une repetition de texture le long de la riviere, en m (10)
 */
VOXELMODULE_API void BuildRiverWaterStrips(const FRiverTrace& R, const FRiverParams& P, int32 VoxelSize,
    float BankMarginM, float UVTileM, TArray<FRiverWaterStrip>& OutStrips);