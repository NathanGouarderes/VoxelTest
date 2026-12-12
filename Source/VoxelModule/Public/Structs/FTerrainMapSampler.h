#pragma once

#include "CoreMinimal.h"
#include "FastNoiseLite.h"
#include "FTerrainMapDetail.h"
#include "World/FWorldMap.h"

/**
 * Ce qu'une colonne de voxels sait de sa geologie, calcule UNE fois par colonne (le worker le garde en cache).
 * Remplace l'ancien flottant « Province » : avec la carte, la roche vient de la carte ; sans carte, seul Province sert.
 */
struct FTerrainColumnGeology
{
    float Province = 0.0f;       // ancien generateur (sans carte) : bruit de provinces dans [-1, 1]
    uint8 Rock = 0;              // EWorldMapRock ; 0 (None) = ancien generateur
    uint8 Zone = 0;              // EWorldMapClimate de la colonne
    uint16 SoilVox = 0;          // materiau meuble (sol ou depot) au-dessus de la roche, en voxels ; 0 = roche nue
    int32 StrataShiftVox = 0;    // ondulation des bancs sedimentaires a cet endroit, en voxels
};

/** Les trois composantes de l'altitude, pour la commande de debug Terrain.Info. */
struct FTerrainMapHeightParts
{
    float MapVox = 0.0f;         // relief de la carte, interpole
    float DetailVox = 0.0f;      // amplification locale ajoutee
    float Roughness = 0.0f;      // 0 plaine .. 1 montagne
    float Valley = 0.0f;         // 0 .. 1 fond de grande vallee
    float CoastFade = 0.0f;      // 0 au niveau de la mer .. 1 loin de la cote
};

/**
 * Lecture de la carte du monde pour FTerrainGenerator (phase 6) : altitude amplifiee et geologie d'une colonne.
 * Objet sans etat mutable apres Configure : const, appelable depuis plusieurs threads a la fois.
 * Chaque FTerrainGenerator a le sien (comme ses bruits).
 */
class VOXELMODULE_API FTerrainMapSampler
{
public:
    /** Branche la carte et les reglages. InMap vide : l'echantillonneur est inactif (IsValid faux). */
    void Configure(const TSharedPtr<const FWorldMap, ESPMode::ThreadSafe>& InMap, const FTerrainMapDetail& InDetail,
        int32 MasterSeed, int32 InSeaLevelVox);
    void Reset();
    bool IsValid() const { return Map != nullptr; }
    const FWorldMap* GetMap() const { return Map; }

    /** Altitude NATURELLE (sans les zones) en voxels : carte lissee + amplification. */
    float Height(float X, float Y) const;
    /** Idem, avec le detail de chaque composante (debug). */
    float HeightWithParts(float X, float Y, FTerrainMapHeightParts& OutParts) const;

    /** Geologie de la colonne (X, Y). */
    FTerrainColumnGeology Geology(float X, float Y) const;

    /**
     * Materiau meuble ou altere a la profondeur Depth (voxels sous la surface, >= 0) ; 0 = on est dans la roche en place.
     * Step = taille d'un voxel du LOD en voxels LOD0 : chaque couche fait au moins un voxel visible.
     */
    uint8 LooseMaterial(const FTerrainColumnGeology& G, int32 Depth, int32 GZ, int32 Step) const;
    /** Roche en place a l'altitude GZ (strates comprises). */
    uint8 BedrockMaterial(const FTerrainColumnGeology& G, int32 GZ) const;
    /** Un filon de ce minerai (identifiants de MaterialIdAt : 10 charbon, 11 fer, 12 cuivre, 13 or) peut-il naitre dans cette roche ? */
    static bool OreAllowed(uint8 Rock, uint8 OreId);

    /** Borne haute de Height partout : sommet de la carte + amplitudes maximales du detail. */
    float MaxPossibleHeight() const;

private:
    TSharedPtr<const FWorldMap, ESPMode::ThreadSafe> MapHolder;   // garde la carte en vie
    const FWorldMap* Map = nullptr;
    FTerrainMapDetail D;
    int32 Seed = 0;
    int32 SeaLevelVox = 0;
    float VoxPerM = 10.0f;        // 100 / taille du voxel en cm
    int32 ValleyCodeLo = 0;       // codes de surface drainee : debut et plein effet de l'adoucissement des vallees
    int32 ValleyCodeHi = 1;
    int32 StrataThickVox = 40;

    FastNoiseLite HillsNoise;
    FastNoiseLite RidgeNoise;
    FastNoiseLite FineNoise;
    FastNoiseLite DitherXNoise;
    FastNoiseLite DitherYNoise;
    FastNoiseLite StrataNoise;
    FastNoiseLite WarpXNoise;
    FastNoiseLite WarpYNoise;
    FastNoiseLite RollingNoise;

    /** Point ou lire la carte pour la colonne (X, Y) : deforme par MapWarpM (voir FTerrainMapDetail). */
    void MapReadPoint(float X, float Y, int64& OutX, int64& OutY) const;
};
