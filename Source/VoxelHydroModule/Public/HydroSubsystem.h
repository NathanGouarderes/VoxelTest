#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Structs/FWaterTile.h"
#include "HydroSubsystem.generated.h"

class AChunckManager;
class AWaterTileActor;
struct FVoxelBrushOp;

// Chef d'orchestre de l'eau. Un par monde. Autorite : simule. Client : ne garde que la table des acteurs.
UCLASS()
class VOXELHYDROMODULE_API UHydroSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UHydroSubsystem, STATGROUP_Tickables); }

	// Autorite seulement (ignore sur un client).
	void AddWater(const FVector& PointCm, double VolumeM3);

	AChunckManager* GetChunkManager();

	void RegisterTileActor(FIntPoint Coord, AWaterTileActor* Actor);
	void UnregisterTileActor(FIntPoint Coord, AWaterTileActor* Actor);
	AWaterTileActor* FindTileActor(FIntPoint Coord) const;

	bool HasHydroAuthority() const;

	int32 MaxTiles = 16;
	bool bDrawDebugTiles = false;

private:
	static constexpr float FlowStepSec = 1.f / 60.f;   // stabilite des tuyaux jusqu'a ~14 m d'eau
	static constexpr int32 MaxFlowStepsPerTick = 8;
	static constexpr float PushIntervalSec = 0.2f;     // replication a 5 Hz
	static constexpr float SleepChangeM = 1e-5f;
	static constexpr float SleepAfterSec = 3.f;
	static constexpr double DiscardBelowM3 = 1e-6;     // 1 mL

	TMap<FIntPoint, TUniquePtr<FWaterTile>> Tiles;     // TUniquePtr : adresse stable des tuiles
	TMap<FIntPoint, TWeakObjectPtr<AWaterTileActor>> TileActors;

	TWeakObjectPtr<AChunckManager> CachedChunkManager;
	FDelegateHandle BrushOpHandle;

	float FlowAccumulator = 0.f;
	float PushAccumulator = 0.f;
	float LogAccumulator = 0.f;

	double TotalAddedM3 = 0.0;
	double ExitedM3 = 0.0;
	double LostNoTileM3 = 0.0;
	double DiscardedM3 = 0.0;
	bool bWarnedBudget = false;

	FWaterTile* GetOrCreateTile(FIntPoint Coord, int32 RefVoxZ);
	void HandleBrushOp(const FVoxelBrushOp& Op);
	void RefreshPendingBeds();
	void StepAllTiles(TMap<FIntPoint, int32>& OutCreateRequests);
	void UpdateSleepAndCleanup(float DeltaTime);
	void PushReplication();
	void LogBalance();
};