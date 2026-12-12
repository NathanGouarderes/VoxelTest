#pragma once

#include "CoreMinimal.h"
#include "FastNoiseLite.h"
#include "../../Public/VoxelMath.h"
#include "../../Public/Structs/FHeightMaxPyramid.h"
#include "FTerrainConfig.h"
#include "FTerrainMapSampler.h"

/**
 * Version du generateur de terrain, ecrite dans les sauvegardes : une sauvegarde d'une autre version est refusee
 * (le journal des destructions est relatif au terrain de base).
 *   1 = bruits en couches (avant la mission terrain) ;
 *   2 = phase 6 : relief, roches et sols lus dans la carte du monde (FTerrainMapSampler).
 */
constexpr int32 TerrainGeneratorVersion = 2;

/**
 * Generateur de terrain : objet pur, sans thread, sans UObject.
 * Possede une config immuable et SES propres instances de bruit.
 * Chaque proprietaire (worker, manager) en a une instance privee :
 * aucun partage, donc aucun verrou.
 */

 /** Porte resolue une fois pour toutes dans Reconfigure : FName -> index. */
struct FResolvedGate
{
    int32 FieldIndex = INDEX_NONE;
    float Low = 0.0f;
    float High = 0.0f;
    bool bInvert = false;
};

class VOXELMODULE_API FTerrainGenerator
{
public:
    FTerrainGenerator() = default;

    /** Memorise la config et reconfigure les bruits SI l'adresse a change.
     *  Appel gratuit en regime permanent. */
    void SetConfig(const TSharedPtr<const FTerrainConfig, ESPMode::ThreadSafe>& InConfig);

    bool IsReady() const { return Config.IsValid() && LayersNoise.Num() > 0; }

    const FTerrainConfig* GetConfig() const { return Config.Get(); }

    /** Altitude du sol en voxels-monde, zones d'influence COMPRISES. C'est elle que tout le monde lit. */
    float ComputeHeight(float WorldX, float WorldY) const;

    /** Idem, plus le materiau de surface impose par une zone (0 = celui du terrain). Une colonne, un appel. */
    float ComputeHeightAndSurface(float WorldX, float WorldY, uint8& OutSurfaceMaterial) const;

    /** Altitude NATURELLE (bruits + spline), sans les zones. Sert a placer les zones elles-memes. */
    float ComputeNaturalHeight(float WorldX, float WorldY) const;

    /** Geologie d'une colonne (roche, sol, strates ; province de l'ancien generateur). UNE fois par colonne. */
    FTerrainColumnGeology ComputeColumnGeology(float WorldX, float WorldY) const;

    /** Vrai : le terrain vient de la carte du monde (phase 6). Faux : ancien generateur en couches. */
    bool UsesWorldMap() const { return MapSampler.IsValid(); }
    /** Lecture de la carte (debug : Terrain.Info). Inactif sans carte. */
    const FTerrainMapSampler& GetMapSampler() const { return MapSampler; }

    uint8 OreIdAt(uint32 h, int32 Depth, int32 gx, int32 gy, int32 gz) const;

    float ComputeLayerPresence(int32 LayerIndex, float SX, float SY, const TArray<float, TInlineAllocator<8>>& Ctrl) const;
    void DebugLogStats(int32 HalfExtentVoxels, int32 StepVoxels) const;

    /** Test plein/vide quand la hauteur est DEJA connue.
     *  Le worker passe par ici : il calcule la hauteur une fois par colonne. */
    bool IsSolidAtHeight(float Height, int32 gx, int32 gy, int32 gz) const;

    /** Test plein/vide pour un voxel isole. Calcule la hauteur lui-meme.
     *  Ne JAMAIS appeler dans une boucle Z : utiliser IsSolidAtHeight. */
    bool IsSolid(int32 gx, int32 gy, int32 gz) const;

    /** Borne haute de toute surface possible. Sert au culling vertical. */
    float GetMaxPossibleHeight() const;

    /** SurfaceOverride != 0 : materiau impose par une zone sur les premieres couches (chemin, place...). */
    uint8 MaterialIdAt(const FTerrainColumnGeology& Geology, float Height, int32 gx, int32 gy, int32 gz, int32 LOD, uint8 SurfaceOverride = 0) const;
    float CaveNoiseAt(float gx, float gy, float gz) const;
    float GetCaveThreshold() const;

    /** La boite de voxels [MinVoxel, MaxVoxel] (bornes INCLUSES, voxels LOD0) est-elle PROUVEE sans grotte ?
     *  true = aucun voxel de la boite ne peut etre creuse par CaveNoiseAt (preuve, pas echantillonnage).
     *  false = peut-etre une grotte (ou generateur pas pret). Voir FCaveNoiseBound.h.
     *  DOIT rester synchrone avec Reconfigure (bruit des grottes) et CaveNoiseAt. */
    bool IsBoxCaveFree(const double MinVoxel[3], const double MaxVoxel[3]) const;

    bool GetBaseSpline() const;

private:
    void Reconfigure();


    TSharedPtr<const FTerrainConfig, ESPMode::ThreadSafe> Config;
    const FTerrainConfig* CachedRaw = nullptr;

    TArray<FastNoiseLite> LayersNoise;
    TArray<FastNoiseLite> ControlNoise;
    TArray<FastNoiseLite> MaskLayersNoise;
    TArray<int32>         LayerControlIndex;
    TArray<TArray<FResolvedGate, TInlineAllocator<2>>> LayerGates;
    FastNoiseLite         CaveNoiseInst;
    FastNoiseLite         WarpNoiseX;
    FastNoiseLite         WarpNoiseY;
    FastNoiseLite         ProvinceNoise;  
    FastNoiseLite         VeinNoise;
    FTerrainMapSampler    MapSampler;     // phase 6 : actif si la config porte une carte du monde
};
