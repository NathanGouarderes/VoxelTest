#pragma once
#include "CoreMinimal.h"
#include "FTerrainGenerator.h"
#include "Settlement/FSettlementPlan.h"
#include "FVoxelBrushIndex.h"

struct FColumnBounds
{
	float MinH = 0.0f;
	float MaxH = 0.0f;
};
struct FDesiredPlayer
{
	FVector    Pos = FVector::ZeroVector;
	FIntVector Center = FIntVector::ZeroValue;
};
struct FDesiredRequest
{
	TArray<FDesiredPlayer> Players;
	int32 HR = 0;
	int32 VR = 0;
	int32 ChunkSize = 32;
	int32 VoxelSize = 10;
	TArray<float> LODDistances;
	int32 MaxLOD = 3;
	int32 MaxSurfaceVoxel = 0;
	TSet<FIntVector> Edited;                          // chunks portant une edition PONCTUELLE (calque)
	TSharedPtr<const FVoxelBrushIndex, ESPMode::ThreadSafe> BrushIndex;   // pinceaux (instantane)
	TSharedPtr<const FTerrainConfig, ESPMode::ThreadSafe> Config;
	FIntVector SortCenter = FIntVector::ZeroValue;

	/** Integration clipmap : chaque joueur garde EXACTEMENT la boite du niveau 0 de la clipmap,
	 *  tout en LOD0 (le trou de l'anneau 1). HR, VR et LODDistances sont alors ignores. */
	bool  bClipmapBox0 = false;
	int32 ClipRadius = 16;

	/** Mode boite : retire les chunks PROUVES pleins (sous la surface ET sans grotte possible) :
	 *  aucune face, donc rien a afficher. Les editions et pinceaux les gardent. */
	bool  bBox0CullSolid = true;

	/** Zones d'influence changees depuis le calcul precedent : colonnes du cache a recalculer (voxels XY). */
	TArray<FTerrainZoneRect> PurgeColumnRects;
	TSharedPtr<const FSettlementPlan, ESPMode::ThreadSafe> SettlementPlan;
};
struct FDesiredResult
{
	bool bValid = false;
	TMap<FIntVector, int32> Desired;                  // coord -> LOD
	TArray<FIntVector> SortedCoords;                  // les memes, triees par distance a SortCenter
	TArray<TPair<FIntPoint, FColumnBounds>> NewColumns;
	int32  CulledAir = 0;
	int32  CulledSolid = 0;                           // roche prouvee pleine retiree (mode boite)
	int32  KeptCave = 0;                              // sous la surface mais grotte possible : garde
	int32  CaveTests = 0;                             // preuves de grotte calculees pendant ce Compute
	int32  ColumnCacheSize = 0;
	double ComputeMs = 0.0;
	const void* ConfigKey = nullptr;                  // config utilisee : le GT rejette des colonnes d'une config perimee
};

/** Un seul Compute a la fois (garanti par bDesiredInFlight). */
class FDesiredSetBuilder
{
public:
	void Compute(const FDesiredRequest& Req, FDesiredResult & Out);
private:
	FTerrainGenerator Generator;
	TMap<FIntPoint, FColumnBounds> ColumnCache;
	TMap<FIntVector, bool> Box0CaveFree;   // chunk LOD0 -> prouve sans grotte (ne depend que du generateur)
};
