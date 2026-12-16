// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "../VoxelModule/Public/VoxelCharacterMovementComponent.h"   // sol analytique : remplace l ancien garde-fou
#include "../VoxelModule/Public/ChunckManager.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "Components/CapsuleComponent.h"
#include "FKiWeb.h"
#include "KiCharacterMovement.generated.h"
class AChunckManager;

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
	virtual void BeginPlay() override;
	virtual void UpdateCharacterStateBeforeMovement(float DeltaSeconds) override;

	/** true pendant un balancement (mode Custom / Swinging). */
	bool IsSwinging() const;

	/** Espace pendant le balancement : lache les toiles avec une impulsion, comme dans les Spider-Man. */
	void ReleaseSwing();

	UPROPERTY(EditAnywhere, Category = "Ki|Swing") float SwingSubstepHz = 120.f;
	UPROPERTY(EditAnywhere, Category = "Ki|Swing") int32 ConstraintIterations = 6;
	UPROPERTY(EditAnywhere, Category = "Ki|Swing") float SwingDrag = 0.02f;
	/** cm/s : vitesse a laquelle une toile raccourcie (molette, sol) ramene le personnage. Ancien defaut : 300. */
	UPROPERTY(EditAnywhere, Category = "Ki|Swing") float MaxCorrectionSpeed = 1000.f;

	/** Part de l'acceleration d'entree (ZQSD) qui pousse le long de l'arc. 0 = pendule pur. */
	UPROPERTY(EditAnywhere, Category = "Ki|Swing", meta = (ClampMin = "0")) float SwingInputScale = 0.6f;
	UPROPERTY(EditAnywhere, Category = "Ki|Swing", meta = (ClampMin = "100")) float SwingMaxSpeed = 6000.f;

	/** Impulsion au lacher (Espace) : vers l'avant le long de la vitesse, et vers le haut. */
	UPROPERTY(EditAnywhere, Category = "Ki|Swing|Lacher", meta = (ClampMin = "0")) float SwingReleaseBoostForward = 400.f;
	UPROPERTY(EditAnywhere, Category = "Ki|Swing|Lacher", meta = (ClampMin = "0")) float SwingReleaseBoostUp = 600.f;

	/** La toile se raccourcit quand le sol approche par-dessous, pour ne pas racler le decor. */
	UPROPERTY(EditAnywhere, Category = "Ki|Swing|Sol") bool bSwingGroundAvoidance = true;
	UPROPERTY(EditAnywhere, Category = "Ki|Swing|Sol", meta = (ClampMin = "0")) float SwingGroundClearance = 250.f;
	UPROPERTY(EditAnywhere, Category = "Ki|Swing|Sol", meta = (ClampMin = "0")) float SwingGroundReelSpeed = 900.f;

protected:
	void PhysSwing(float dt, int32 Iterations);
	void AvoidGroundWhileSwinging(float Dt, const TArray<FKiWebTether, TInlineAllocator<2>>& Tethers);

	UPROPERTY(Transient) TWeakObjectPtr<UKiWebComponent> WebComp;
};
