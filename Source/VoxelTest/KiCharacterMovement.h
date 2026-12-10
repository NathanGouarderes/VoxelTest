// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "../VoxelModule/Public/VoxelCharacterMovementComponent.h"   // sol analytique : remplace l ancien garde-fou
#include "../VoxelModule/Public/ChunckManager.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "Components/CapsuleComponent.h"
#include "KiCharacterMovement.generated.h"
class AChunckManager;


/**
 *
 */
class UKiWebComponent;

UENUM()
enum class EKiMovementMode : uint8 {
	None = 0,
	Swinging = 1
};


/**
 * Herite de UVoxelCharacterMovementComponent : GetChunkManager, PerformMovement, ApplyVoxelGroundGuard,
 * MaxGroundRecoveryVoxels et ChunkManager y ont ete deplaces (memes noms), avec en plus le sol de repli
 * (marcher sans mesh) et l'atterrissage anti-traversee.
 */
UCLASS()
class VOXELTEST_API UKiCharacterMovement : public UVoxelCharacterMovementComponent
{
	GENERATED_BODY()
public:

	virtual void PhysCustom(float Deltatime, int32 Iterations) override;
	//virtual float GetMaxSpeed() const override;
    //virtual void OnMovementModeChanged(EMovementMode PrevMode, uint8 PrevCustomMode) override;
	virtual void BeginPlay() override;
	virtual void UpdateCharacterStateBeforeMovement(float DeltaSeconds) override;
	//void EnterSwinging();
	//void ExitSwinging();

	UPROPERTY(EditAnywhere, Category = "Ki|Swing") float SwingSubstepHz = 120.f;
	UPROPERTY(EditAnywhere, Category = "Ki|Swing") int32 ConstraintIterations = 6;
	UPROPERTY(EditAnywhere, Category = "Ki|Swing") float SwingDrag = 0.02f;
	UPROPERTY(EditAnywhere, Category = "Ki|Swing") float MaxCorrectionSpeed = 300.f;

protected:
	void PhysSwing(float dt, int32 Iterations);
	//void SolveTether(float dt, int32 SubstepIndex);

	UPROPERTY(Transient) TWeakObjectPtr<UKiWebComponent> WebComp;

};
