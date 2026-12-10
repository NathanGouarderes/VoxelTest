#pragma once

#include "CoreMinimal.h"

class AChunckManager;
class UWorld;
struct FVoxelBrushOp;
struct FWaterTile;

// Etat d'un bord de tuile pour un pas de simulation.
enum class EWaterEdgeKind : uint8
{
	Exchange,   // voisine simulee ce pas : l'eau passe
	Wall,       // voisine existante mais endormie : bord bloque ce pas, on la reveille
	Open        // pas de voisine : l'eau sort du systeme (comptee)
};

// Voisines d'une tuile, reconstruites a CHAQUE pas (jamais gardees d'un tick a l'autre).
struct FWaterTileNeighbors
{
	FWaterTile* Tile[4] = { nullptr, nullptr, nullptr, nullptr };
	EWaterEdgeKind Kind[4] = { EWaterEdgeKind::Open, EWaterEdgeKind::Open, EWaterEdgeKind::Open, EWaterEdgeKind::Open };
};

// Tuile d'eau : grille 2D N x N posee sur le terrain, simulee par tuyaux virtuels.
// Directions : 0 = ouest (-X), 1 = est (+X), 2 = sud (-Y), 3 = nord (+Y).
struct FWaterTile
{
	// --- Constantes ---
	static constexpr int32 N = 128;
	static constexpr int32 CellVox = 2;
	static constexpr int32 SearchUpVox = 300;
	static constexpr int32 SearchDownVox = 300;
	static constexpr int32 SplashRadiusCells = 2;

	static constexpr float WetThresholdM = 0.001f;   // 1 mm : en dessous, cellule seche (rendu, reseau)
	static constexpr float GravityMs2 = 9.81f;
	static constexpr float FlowDamping = 0.99f;      // perte d'elan par pas
	static constexpr float MinFluxM3s = 1e-7f;       // flux negligeable -> 0
	static constexpr float WakeDhM = 1e-5f;          // ecart minimal pour reveiller une voisine

	static constexpr int32 DirX[4] = { -1, 1, 0, 0 };
	static constexpr int32 DirY[4] = { 0, 0, -1, 1 };
	static constexpr int32 Opposite[4] = { 1, 0, 3, 2 };

	// --- Identite ---
	FIntPoint TileCoord = FIntPoint::ZeroValue;   // position dans la grille globale de tuiles
	int32 VoxelSizeCm = 0;
	FIntPoint OriginVox = FIntPoint::ZeroValue;   // voxel global du coin de la cellule (0, 0)
	int32 RefVoxZ = 0;                            // zero vertical PROPRE a cette tuile

	// --- Donnees ---
	TArray<float> BedRelCm;       // N*N : fond relatif a RefVoxZ (cm)
	TArray<float> DepthM;         // N*N : hauteur d'eau (m)
	TArray<float> FluxM3s;        // N*N*4 : debit sortant persistant (m3/s), index i*4+d
	TArray<float> RingBedRelCm;   // 4*N : fond de la couronne exterieure, index d*N+k

	// --- Etat de simulation ---
	bool bAsleep = false;
	bool bWakeRequested = false;      // une voisine pousse contre nous
	bool bSimulatedThisTick = false;
	bool bNetDirty = true;            // a pousser vers la replication
	float StillTimeSec = 0.f;
	float LastMaxChange = 0.f;

	double LeakM3[4] = { 0.0, 0.0, 0.0, 0.0 };   // sorti par chaque bord ouvert pendant le pas
	int32 LeakMaxK[4] = { INDEX_NONE, INDEX_NONE, INDEX_NONE, INDEX_NONE };

	FIntRect PendingBedRect;           // rectangle sale, bornes INCLUSES, dans [-1, N]
	bool bHasPendingBedRect = false;

	// --- Fonctions ---
	static FIntPoint TileCoordFromVoxel(int32 VX, int32 VY);
	static FIntPoint MirrorCell(int32 D, int32 X, int32 Y);

	bool Init(FIntPoint InTileCoord, int32 InRefVoxZ, AChunckManager& Manager);
	bool AddVolumeAt(const FVector& PointCm, double VolumeM3);   // false si rien n'a pu etre verse
	double ComputeStoredM3() const;

	void ComputeFluxes(float Dt, const FWaterTileNeighbors& Nb);   // phase 1
	float ApplyFluxes(float Dt, const FWaterTileNeighbors& Nb);    // phase 2, renvoie la variation max (m)
	void ZeroFluxes();

	bool GetCellRectForOp(const FVoxelBrushOp& Op, FIntRect& OutRect) const;
	void RefreshBed(AChunckManager& Manager, const FIntRect& Rect);

	void DrawDebug(const UWorld* World) const;

	FORCEINLINE int32 Index(int32 X, int32 Y) const { return Y * N + X; }
	FORCEINLINE bool IsInside(int32 X, int32 Y) const { return X >= 0 && X < N && Y >= 0 && Y < N; }
	FORCEINLINE float CellSizeM() const { return (float)(CellVox * VoxelSizeCm) / 100.f; }
	FORCEINLINE double CellAreaM2() const { const double L = (double)(CellVox * VoxelSizeCm) / 100.0; return L * L; }
	FORCEINLINE bool IsWet(int32 X, int32 Y) const { return DepthM[Index(X, Y)] > WetThresholdM; }
	FORCEINLINE float SurfaceRelCm(int32 X, int32 Y) const { const int32 i = Index(X, Y); return BedRelCm[i] + DepthM[i] * 100.f; }
	FORCEINLINE FVector OriginCm() const
	{
		return FVector((double)OriginVox.X * VoxelSizeCm, (double)OriginVox.Y * VoxelSizeCm, (double)RefVoxZ * VoxelSizeCm);
	}

private:
	int32 FindColumnSurfaceVox(AChunckManager& Manager, int32 GX, int32 GY) const;
	float ComputeCellBedRelCm(AChunckManager& Manager, int32 X, int32 Y) const;
	float NeighborSurfaceM(const FWaterTile& O, int32 CellIndex) const;
};