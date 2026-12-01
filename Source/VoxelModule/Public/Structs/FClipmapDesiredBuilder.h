#pragma once

#include "CoreMinimal.h"
#include "Containers/Queue.h"
#include "FTerrainGenerator.h"
#include "FDesiredSetBuilder.h"   // FColumnBounds
#include "FClipmapRings.h"        // FClipChunkKey
#include "FVoxelBrushIndex.h"

/** Entrees photographiees sur le game thread. Aucune reference vers un UObject. */
struct FClipmapDesiredRequest
{
    int32 RequestId = 0;
    FIntVector PlayerChunk0 = FIntVector::ZeroValue;
    int32 Radius = 16;
    int32 NumLevels = 1;
    int32 ChunkSize = 32;              // voxels par cote d'un chunk, IDENTIQUE a tous les niveaux
    bool bResetColumnCache = false;    // vrai si le rayon a change : les colonnes changent de grille
    int32 FinestLevel = 0;             // niveaux < FinestLevel : vides (trop fins pour la vitesse)
    bool bFinestFullBox = false;       // vrai : le niveau FinestLevel couvre AUSSI son trou
    TSharedPtr<const FTerrainConfig, ESPMode::ThreadSafe> Config;
    TArray<FIntVector> EditedChunks0;  // chunks LOD0 qui portent une edition PONCTUELLE (calque)
    TSharedPtr<const FVoxelBrushIndex, ESPMode::ThreadSafe> BrushIndex;   // pinceaux (instantane)
};

struct FClipmapLevelStats
{
    int32 RingChunks = 0;        // chunks candidats avant elimination
    int32 Kept = 0;              // chunks gardes
    int32 CulledAir = 0;         // elimines : entierement au-dessus de la surface
    int32 CulledSolid = 0;       // elimines : entierement sous la surface
    int32 ForcedByEdit = 0;      // gardes d'office a cause d'une edition
    int32 NonEmptyColumns = 0;   // colonnes avec au moins un chunk garde (k = Kept / NonEmptyColumns)
    int32 ColumnsComputed = 0;   // colonnes calculees PENDANT ce build
    int32 ColumnsCached = 0;     // taille du cache apres le build
    int32 Added = 0;             // chunks de ce niveau apparus depuis le build precedent
    int32 Removed = 0;           // chunks de ce niveau disparus depuis le build precedent
};

struct FClipmapDesiredResult
{
    bool bValid = false;
    int32 RequestId = 0;
    FIntVector PlayerChunk0 = FIntVector::ZeroValue;
    int32 FinestLevel = 0;                     // recopies de la requete : la forme EXACTE des niveaux
    bool bFinestFullBox = false;               // de ce resultat (le manager a pu changer depuis)
    TArray<TArray<FIntVector>> KeptPerLevel;   // index = niveau, coordonnees en chunks de ce niveau
    TArray<FClipChunkKey> Added;               // a generer
    TArray<FClipChunkKey> Removed;             // a liberer
    TArray<FClipmapLevelStats> Stats;
    double ComputeMs = 0.0;                    // build complet, diff compris
    double DiffMs = 0.0;
};

/** File resultats : produite par un thread du pool, consommee par le game thread. */
using FClipmapResultQueue = TQueue<FClipmapDesiredResult, EQueueMode::Mpsc>;

/**
 * Ensemble desire de la clipmap + diff avec le build precedent.
 * Objet pur, appele depuis UN SEUL thread a la fois (garanti par bClipmapBuildInFlight).
 * Possede SON generateur, SON cache de colonnes et SON ensemble courant : aucun verrou.
 */
class VOXELMODULE_API FClipmapDesiredBuilder
{
public:
    void Build(const FClipmapDesiredRequest& Req, FClipmapDesiredResult& Out);

    /**
     * Bornes [MinH, MaxH] (en voxels LOD0) d'une colonne du niveau L.
     * Echantillonne EXACTEMENT les points que le generateur lira a ce niveau
     * (x * 2^L), plus 1 echantillon de bordure de chaque cote.
     * Au niveau 0, identique a AChunckManager::ComputeColumnBounds.
     */
    static FColumnBounds ComputeLevelColumnBounds(const FTerrainGenerator& Gen, int32 Level,
        const FIntPoint& Column, int32 ChunkSize);

private:
    FTerrainGenerator Generator;
    TArray<TMap<FIntPoint, FColumnBounds>> ColumnCachePerLevel;   // index = niveau
    TSet<FClipChunkKey> Current;   // ensemble du dernier build REUSSI : base du diff
};
