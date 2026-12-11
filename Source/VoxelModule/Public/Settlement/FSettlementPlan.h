#pragma once

#include "CoreMinimal.h"
#include "Settlement/SettlementTypes.h"
#include "Settlement/FBuildingDetail.h"
#include "FVoxelDataStructure.h"

class UWorld;

// Le plan de toutes les agglomerations. Une fois publie (TSharedPtr<const>), il est IMMUABLE :
// les workers le lisent sans verrou. Une modification (phase 7) cree une copie.
struct VOXELMODULE_API FSettlementPlan
{
	static constexpr int32 IndexCellVox = 128;    // 12,8 m : cellule de l'index spatial
	static constexpr int32 CrenelVox = 8;         // hauteur des creneaux
	static constexpr int32 ChimneyExtraVox = 6;   // la cheminee depasse du toit
	static constexpr int32 RoadCellVox = 16;      // grille des grandes routes (1,6 m)

	TArray<FSettlementSite> Sites;
	TArray<FRoadPath> Roads;
	TArray<FBuildingDesc> Buildings;      // ordre = priorite (le plus grand index gagne)
	TArray<FBuildingDetailPtr> Details;   // parallele a Buildings ; partage : copier le plan ne copie que des pointeurs
	TArray<FGrowthLot> GrowthLots;        // ou les habitants pourront batir (phases 6 et 7), tries par site, type, priorite
	FSettlementMaterials Materials;
	FSettlementIdentityParams IdentityParams;
	int32 NextBuildingId = 1;
	int32 MaxTopZ = MIN_int32;

	// Vide les batiments et les lots (garde Sites, Roads, Materials, IdentityParams).
	void Reset();

	// Generation en lot : pas d'identite ni de detail avant EndBatch (la mairie n'existe peut-etre pas encore).
	void BeginBatch();
	void EndBatch();

	void RebuildIndex();
	int32 AddBuilding(const FBuildingDesc& Desc);   // garde Desc.Id s'il est > 0
	bool RemoveBuilding(int32 BuildingId);
	// Remplace un batiment existant (meme Id, meme rang de priorite) : etape de chantier, surelevation.
	bool UpdateBuilding(const FBuildingDesc& Desc);
	int32 FindBuildingIndex(int32 BuildingId) const;

	// Remplit les champs d'identite de B. Sans effet si deja attribuee. Deterministe.
	void AssignIdentity(FBuildingDesc& B) const;

	bool IsFootprintFree(const FIntPoint& MinXY, const FIntPoint& SizeXY, int32 MarginVox) const;
	bool IntersectsBox(const FIntVector& MinVox, const FIntVector& MaxVox) const;   // bornes incluses

	// Verite d'un voxel : true si un batiment impose ce voxel (OutMaterial peut valoir 0 = air).
	bool MaterialAt(const FIntVector& VoxelGlobal, int32 LOD, uint8& OutMaterial) const;
	// Ecrit les batiments dans un chunk deja rempli par le terrain (meme grille que le worker).
	void ApplyToChunk(TArray<FVoxelDataStructure>& Voxels, const FIntVector& ChunkCoord, int32 LOD, int32 ChunkSize) const;
	// Ecrit les batiments dans un cube de Size^3 echantillons : echantillon (i,j,k) = Origin + (i,j,k) * Step (voxels LOD0).
	// Sert au worker (via ApplyToChunk) et a la clipmap (volume padde, Step = 2^niveau). LOD > 0 : volumes pleins simplifies.
	void ApplyToVolume(TArray<FVoxelDataStructure>& Voxels, int32 Size, const FIntVector& Origin, int32 Step, int32 LOD) const;

	uint32 ComputeChecksum() const;
	void DrawDebug(const UWorld* World, const FVector& CenterCm, double RadiusCm, int32 VoxelSizeCm) const;

	static int32 GetTopZ(const FBuildingDesc& B);

private:
	TMap<FIntPoint, TArray<int32>> CellIndex;   // cellule d'index -> indices dans Buildings (croissants)
	TMap<int32, int32> SiteIndexById;           // Id de site -> index dans Sites
	TMap<int32, FIntPoint> CivicCenters;        // Id de site -> centre civique (voxels)
	TSet<FIntPoint> MajorRoadCells;             // cellules de RoadCellVox traversees par une grande route
	bool bBatch = false;

	void BuildIdentityCaches();
	void LogIdentityStats() const;
	void AddToIndex(int32 BuildingIndex);
	void GatherCandidates(int32 MinX, int32 MinY, int32 MaxX, int32 MaxY, TArray<int32>& Out) const;
};
