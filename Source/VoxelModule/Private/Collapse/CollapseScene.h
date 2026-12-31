#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Tasks/Task.h"
#include "FChunckMeshData.h"
#include "CollapseScene.generated.h"

struct FCollapsePart;
class AChunckManager;
class URealtimeMeshComponent;
class UBoxComponent;
class UParticleSystem;
class UParticleSystemComponent;

/** Un morceau en train de tomber. Seulement une image : les voxels sont deja decides. */
USTRUCT()
struct FCollapseBlock
{
	GENERATED_BODY()
	UPROPERTY(Transient) TObjectPtr<URealtimeMeshComponent> Mesh;
	UPROPERTY(Transient) TObjectPtr<UBoxComponent> Box;
	FVector Start = FVector::ZeroVector;            // coin bas
	FVector Half = FVector::ZeroVector;
	FRotator Tilt = FRotator::ZeroRotator;
	double Drop = 0.0;                              // cm
	double Born = 0.0;
	bool bBusy = false;
	bool bHasGroup = false;
	TSharedPtr<FChunckMeshData, ESPMode::ThreadSafe> Ready;
	UE::Tasks::FTask Task;
};

/** Chacun chez soi, jamais replique : 64 morceaux au plus, et de la poussiere. */
UCLASS(NotPlaceable, Transient)
class ACollapseSceneActor : public AActor
{
	GENERATED_BODY()
public:
	ACollapseSceneActor();
	void Show(const FCollapsePart& Part, AChunckManager& Manager);
	void Crack(const FCollapsePart& Part, AChunckManager& Manager);
	virtual void Tick(float DeltaTime) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	int32 NumMoving() const;
	int32 Shown = 0, Direct = 0;                    // tombes sous nos yeux ; poses tout de suite
	double WorstMs = 0.0;

private:
	static constexpr int32 MaxBlocks = 64, MaxDust = 24;
	static constexpr double SeeCm = 30000.0;        // 300 m
	FCollapseBlock* Free();
	void Dust(const FVector& At, double SizeCm);
	bool IsNear(const FVector& At) const;

	UPROPERTY(Transient) TArray<FCollapseBlock> Blocks;
	UPROPERTY(Transient) TArray<TObjectPtr<UParticleSystemComponent>> Dusts;
	TArray<double> DustEnds;
	UPROPERTY() TObjectPtr<UParticleSystem> Smoke;
};
