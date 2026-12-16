#pragma once

#include "CoreMinimal.h"
#include "Containers/Queue.h"
#include "FClipmapRings.h"
#include "FTerrainGenerator.h"
#include "FChunkEditLayer.h"        // FVoxelBrushOp
#include "../FChunckMeshData.h"
#include "../Settlement/FSettlementPlan.h"

class URealtimeMeshComponent;

/** Tout ce dont un thread a besoin pour produire le mesh d'un chunk de clipmap. Aucun UObject. */
struct FClipmapChunkJob
{
    FClipChunkKey Key;
    int32 Version = 0;
    int32 GenSlot = INDEX_NONE;
    int32 ChunkSize = 32;          // voxels par cote, identique a tous les niveaux
    float VoxelSizeCm = 10.f;      // taille d'un voxel LOD0
    TSharedPtr<const FTerrainConfig, ESPMode::ThreadSafe> Config;
    TArray<FVoxelBrushOp> BrushOps;   // deja filtres sur l'AABB du chunk, tries par Seq croissant

    /** Villes (immuable, partage). Nul si aucune ville ou si le niveau est trop grossier pour qu'une maison compte. */
    TSharedPtr<const FSettlementPlan, ESPMode::ThreadSafe> SettlementPlan;

    /** Au-dela de ce niveau (pas de 25,6 m), un batiment est plus petit qu'un echantillon : inutile de le chercher. */
    static constexpr int32 MaxSettlementLevel = 8;

    /** Faces a fermer, bit i = AChunckManager::Dirs[i]. La bordure de ces faces est forcee a l'air :
     *  le mesher y emet un mur. Pose sur les faces dont le voisin n'est PAS du meme niveau. */
    uint8 SealMask = 0;

    /** Vrai : niveau regroupe. Le job rend ses quads COMPRESSES (coordonnees locales au chunk) ;
     *  le mesh sera ecrit plus tard, avec ceux des autres chunks du bloc, dans UN seul buffer. */
    bool bPackedQuads = false;
};

struct FClipmapChunkResult
{
    FClipChunkKey Key;
    int32 Version = 0;
    int32 GenSlot = INDEX_NONE;
    uint8 SealMask = 0;            // recopie du job : les murs que CE mesh contient vraiment
    bool bValid = false;
    FChunckMeshData Mesh;
    int32 QuadCount = 0;           // quads du mesh (2 triangles, 4 sommets chacun)
    bool bPackedQuads = false;     // recopie du job : Mesh est vide, le resultat est dans PackedQuads
    TArray<uint64> PackedQuads;    // un quad = 64 bits (voir VoxelPackQuad)
    double GenMs = 0.0;
    double MeshMs = 0.0;

    FClipmapChunkResult() = default;
    FClipmapChunkResult(FClipmapChunkResult&&) = default;
    FClipmapChunkResult& operator=(FClipmapChunkResult&&) = default;
};

using FClipmapChunkResultQueue = TQueue<FClipmapChunkResult, EQueueMode::Mpsc>;

/** Morceau d'un mesh de bloc : les quads d'un chunk (partages, jamais modifies) et son decalage dans le bloc. */
struct FClipmapBlocPart
{
    TSharedPtr<const TArray<uint64>, ESPMode::ThreadSafe> Quads;
    FVector3f Offset = FVector3f::ZeroVector;
};

/** Un bloc de la clipmap : UN composant, UN section group, UN buffer pour tous ses chunks. Game thread seul. */
struct FClipmapBloc
{
    URealtimeMeshComponent* Component = nullptr;   // reference GC : AChunckManager::ClipmapAllComponents
    TSet<FClipChunkKey> Members;                   // chunks affiches par ce bloc (quads en cache)
    int32 Incarnation = 0;                         // unique par vie du bloc : un vieux resultat ne s'applique jamais
    int32 Version = 0;                             // change a chaque modification du contenu
    bool bHasGroup = false;
    bool bInFlight = false;                        // un assemblage est en cours (un seul a la fois)
};

/** Mesh assemble d'un bloc, produit par un thread du pool. */
struct FClipmapBlocResult
{
    FClipChunkKey Bloc;
    int32 Incarnation = 0;
    int32 Version = 0;
    FChunckMeshData Mesh;
    int32 QuadCount = 0;
    double Ms = 0.0;

    FClipmapBlocResult() = default;
    FClipmapBlocResult(FClipmapBlocResult&&) = default;
    FClipmapBlocResult& operator=(FClipmapBlocResult&&) = default;
};

using FClipmapBlocResultQueue = TQueue<FClipmapBlocResult, EQueueMode::Mpsc>;

/** Generation + maillage d'un chunk de clipmap. Pur, sans etat : appelable depuis n'importe quel thread. */
struct VOXELMODULE_API FClipmapChunkGen
{
    /** Generator : celui du slot du job, JAMAIS partage entre deux jobs simultanes. */
    static void Run(const FClipmapChunkJob& Job, FTerrainGenerator& Generator, FClipmapChunkResult& Out);

    /** Vrai si la sphere du pinceau touche le volume PADDE du chunk (bordure comprise). */
    static bool BrushOverlapsChunk(const FVoxelBrushOp& Op, const FClipChunkKey& Key, int32 ChunkSize);
};
