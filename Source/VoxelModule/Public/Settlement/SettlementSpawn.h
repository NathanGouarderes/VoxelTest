#pragma once

#include "CoreMinimal.h"
#include "Settlement/FSettlementPlan.h"

/**
 * Point d'apparition au bord de la ville principale.
 *
 * Le joueur apparaissait a l'origine du monde : une plaine choisie par la carte, ou la plus grande ville pouvait
 * etre a plusieurs km, cachee par le relief. On le pose maintenant juste a l'exterieur de la plus grande
 * agglomeration du plan, sur un sol sec et plat, hors de tout batiment, le regard tourne vers son centre.
 *
 * Tout est calcule a partir du plan et du generateur (aucun chunk charge necessaire) : le meme point sur le serveur
 * et en solo. Seule l'autorite place les pawns (AChunckManager::TrySafeSpawn).
 * Desactivable : Settlement.SpawnAtCity 0 (retour a l'origine du monde).
 */
namespace SettlementSpawn
{
	struct FResult
	{
		bool bFound = false;
		int32 SiteId = INDEX_NONE;
		FIntPoint PointVox = FIntPoint::ZeroValue;    // point d'apparition (voxels globaux)
		FIntPoint LookAtVox = FIntPoint::ZeroValue;   // centre de la ville
		double DistanceToCenterM = 0.0;
		int32 Tries = 0;                              // points essayes avant le bon
	};

	/** Vrai si la console demande l'apparition en ville (Settlement.SpawnAtCity, 1 par defaut). */
	VOXELMODULE_API bool IsEnabled();

	/**
	 * Cherche le point. HeightVox(X, Y) : hauteur du sol en voxels (generateur, zones comprises).
	 * Faux si le plan n'a aucun site ou si aucun point ne convient (l'appelant garde alors l'origine).
	 */
	VOXELMODULE_API FResult FindEdgePoint(const FSettlementPlan& Plan, TFunctionRef<float(int32, int32)> HeightVox,
		int32 VoxelSizeCm, int32 SeaLevelVox);
}
