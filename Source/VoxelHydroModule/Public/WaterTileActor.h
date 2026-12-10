#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Structs/FWaterBlockArray.h"
#include "Structs/FWaterTile.h"
#include "WaterTileActor.generated.h"

class URealtimeMeshComponent;
class UMaterialInterface;

// Representation d'une tuile : porte l'etat reseau (blocs) et le maillage.
// Cree par le SERVEUR, replique aux clients. Ne simule rien.
UCLASS()
class VOXELHYDROMODULE_API AWaterTileActor : public AActor
{
	GENERATED_BODY()

public:
	AWaterTileActor();

	static constexpr int32 BlockSize = 16;
	static constexpr int32 BlocksPerSide = FWaterTile::N / BlockSize;   // 8
	static constexpr int32 CellsPerBlock = BlockSize * BlockSize;       // 256
	static constexpr int16 DryMm = MIN_int16;                           // cellule seche
	static constexpr int32 ChangeThresholdMm = 5;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

	// Serveur, AVANT FinishSpawning.
	void InitTileInfo(FIntPoint InTileCoord, int32 InRefVoxZ, int32 InVoxelSizeCm);
	// Serveur : quantifie la tuile et marque les blocs changes.
	void PushFromTile(const FWaterTile& Tile);
	// Client (rappel du fast array).
	void OnBlockReceived(int32 BlockIndex, const TArray<int16>& Data);

	void MarkRenderDirty() { bRenderDirty = true; }
	FIntPoint GetTileCoord() const { return TileCoord; }

protected:
	UPROPERTY(Replicated)
	FIntPoint TileCoord = FIntPoint::ZeroValue;

	UPROPERTY(Replicated)
	int32 RefVoxZ = 0;

	UPROPERTY(Replicated)
	int32 VoxelSizeCm = 10;

	UPROPERTY(Replicated)
	FWaterBlockArray Blocks;

	UPROPERTY(VisibleAnywhere, Category = "Water")
	TObjectPtr<URealtimeMeshComponent> MeshComponent;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> WaterMaterial;

private:
	TArray<int16> RenderSurfaceMm;   // N*N, non replique : la grille que l'on dessine
	bool bRenderDirty = false;
	bool bHasSectionGroup = false;
	bool bBlocksInitialized = false;
	float RebuildAccumulator = 0.f;

	void EnsureRenderGrid();
	void ApplyBlockToRenderGrid(int32 BlockIndex, const TArray<int16>& Data);
	void MarkNeighborDirty(int32 D) const;
	AWaterTileActor* FindNeighborActor(int32 D) const;
	bool GetCellSurfaceCm(int32 X, int32 Y, float& OutCm) const;
	void RebuildFromRenderGrid();
};