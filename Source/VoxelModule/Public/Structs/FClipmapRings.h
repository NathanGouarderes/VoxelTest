#pragma once

#include "CoreMinimal.h"

/**
 * Cle d'un chunk de clipmap : niveau + coordonnee SUR LA GRILLE DE CE NIVEAU.
 * Ne jamais utiliser un FIntVector seul pour un chunk de clipmap : sans le
 * niveau, (3,0,0) au niveau 0 et (3,0,0) au niveau 5 seraient confondus.
 */
struct FClipChunkKey
{
    FIntVector Coord = FIntVector::ZeroValue;
    int32      Level = 0;

    FClipChunkKey() = default;
    FClipChunkKey(int32 InLevel, const FIntVector& InCoord) : Coord(InCoord), Level(InLevel) {}

    bool operator==(const FClipChunkKey& Other) const
    {
        return Level == Other.Level && Coord == Other.Coord;
    }

    friend uint32 GetTypeHash(const FClipChunkKey& Key)
    {
        return HashCombine(GetTypeHash(Key.Coord), ::GetTypeHash(Key.Level));
    }
};

/**
 * Geometrie pure de la clipmap : aucun UObject, aucun monde, aucun etat.
 * Toutes les fonctions partent du chunk du joueur AU NIVEAU 0 (P0), en entiers.
 *
 * Convention : un niveau L est une boite de 2R chunks de cote (R = ClipMapRadius),
 * chaque chunk mesurant S0 * 2^L. L'anneau L = boite L moins le trou, le trou
 * etant la boite L-1 exprimee en chunks du niveau L. Le niveau 0 n'a pas de trou.
 */
struct VOXELMODULE_API FClipmapRings
{
    /** Nombre de niveaux pour garantir ViewDistanceCm (meme formule que l'ancien debug). */
    static int32 ComputeNumLevels(int32 Radius, double ChunkWorldSizeCm, double ViewDistanceCm);

    /** Position monde (cm) -> chunk au niveau 0. */
    static FIntVector WorldToChunk0(const FVector& WorldCm, double ChunkWorldSizeCm);

    /** Chunk au niveau 0 -> chunk au niveau L (FloorDivInt : correct pour les negatifs). */
    static FIntVector Chunk0ToLevel(const FIntVector& Chunk0, int32 Level);

    /** Coin minimal (inclus) de la boite du niveau L, en chunks du niveau L. Toujours pair. */
    static FIntVector ComputeLevelOrigin(const FIntVector& PlayerChunk0, int32 Level, int32 Radius);

    /** Coin minimal (inclus) du trou du niveau L (Level >= 1), en chunks du niveau L. Taille : R. */
    static FIntVector ComputeHoleOrigin(const FIntVector& PlayerChunk0, int32 Level, int32 Radius);

    /** Vrai si Coord (en chunks du niveau L) appartient a l'anneau L. */
    static bool IsInRing(int32 Level, const FIntVector& Coord, const FIntVector& PlayerChunk0, int32 Radius);

    /** Enumere les chunks de l'anneau L. OutCoords est vide puis rempli (memoire conservee). */
    static void GetChunksInRing(int32 Level, const FIntVector& PlayerChunk0, int32 Radius, TArray<FIntVector>& OutCoords);

    /** (2R)^3 au niveau 0, (2R)^3 - R^3 ensuite. */
    static int32 ExpectedRingCount(int32 Level, int32 Radius);

    /** Tests automatiques : comptage, doublons, marges du trou, couverture sans trou ni recouvrement. */
    static bool RunSelfTest(int32 Radius, double ChunkWorldSizeCm, double ViewDistanceCm,
        int32 NumPlayers, int32 NumPointsPerPlayer);
};
