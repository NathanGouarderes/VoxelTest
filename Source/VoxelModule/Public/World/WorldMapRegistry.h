#pragma once

#include "CoreMinimal.h"
#include "World/FWorldMap.h"

class UWorld;

/**
 * Ou trouver la carte du monde d'un UWorld, sans connaitre AChunckManager.
 * La meteo (module VoxelWeatherModule) et plus tard les catastrophes la lisent ici : elles n'ont pas a inclure
 * ChunckManager.h (lourd, et qui ferait dependre ces modules de tout le pipeline des chunks).
 * Publiee par AChunckManager::LoadWorldMapBlocking. En PIE, chaque fenetre a son UWorld, donc sa propre entree.
 * GAME THREAD seulement (les lecteurs gardent ensuite le pointeur partage, utilisable partout).
 */
struct VOXELMODULE_API FWorldMapRegistry
{
    static void Publish(const UWorld* World, const FWorldMapPtr& Map);
    /** Carte de ce monde, ou nul si elle n'est pas (encore) publiee. */
    static FWorldMapPtr Find(const UWorld* World);
};
