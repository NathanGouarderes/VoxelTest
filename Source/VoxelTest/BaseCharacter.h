// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Components/CapsuleComponent.h"
#include "InputMappingContext.h"
#include "EnhancedInputSubsystems.h"
#include "KiWebComponent.h"
#include "InputAction.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "../VoxelModule/Public/Components/UVoxelBodyComponent.h"
#include "MeleeComponent.h"
#include "../VoxelHydroModule/Public/UWaterCanonComponent.h"
#include "Components/KiComponent.h"

#include "BaseCharacter.generated.h"

class UInputMappingContext;
class UInputAction;
struct FInputActionValue;

UCLASS()
class VOXELTEST_API ABaseCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	// Sets default values for this character's properties
	ABaseCharacter(const FObjectInitializer& ObjectInitializer);

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

public:	
	// Called every frame
	virtual void Tick(float DeltaTime) override;

	// Called to bind functionality to input
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

	UFUNCTION(BlueprintCallable, Category = "Ki")
	UKiCharacterMovement* GetKiMovement() const;



	UEnhancedInputLocalPlayerSubsystem* GetInputSubsystem() const;

	void SetKiWebSkillActive(bool Active);
	void OnFireKiWeb(EKiArm Arm);
	void OnReleaseKiWeb(EKiArm Arm);
	void OnFireKiWebRight();
	void OnFireKiWebLeft();
	void OnReleaseKiWebLeft();
	void OnReleaseKiWebRight();
	void OnChargeKi();
	void OnReleaseChargeKi();
	/** Espace : lache la toile si on se balance, sinon saute. */
	void OnJumpPressed();
	void OnPunch();
	void OnReel(const FInputActionValue& Value);
	void OnWaterCanonPressed();
	void OnWaterCanonReleased();
	FVector GetCenterEyesLooking() const;
	AChunckManager* GetChunkManager();
	void UpdateWebVisual(const FVector& HandCm, const FVector& AnchorCm);
	void HideWebVisual();
	FKiWeb GetCurrentKiWeb();
	UFUNCTION(Exec)
	void CarveSphere(float Radius);
	UFUNCTION(Server, Reliable, WithValidation)
	void CarveSphereServer(float Radius);
	UFUNCTION(Exec)
	void TreeDebugScatter(float RadiusMeters);
	UFUNCTION(Exec)
	void MeshTrees(float RadiusMeters);
	UFUNCTION(Exec)
	void CallMeasureCaveSlope(float RadiusMeters);

	UFUNCTION(Exec)
	void GotoPeak();
	UFUNCTION(Exec) 
	void SettlementDebug(float RadiusMeters);
	UFUNCTION(Exec) 
	void SettlementGoto(int32 SiteIndex);




protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ki")
	TObjectPtr<UKiWebComponent> WebComponent;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Magic|Water|Canon")
	TObjectPtr<UWaterCanonComponent> WaterCanonComponent;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Melee")
	TObjectPtr<UMeleeComponent> MeleeComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Voxel")
	TObjectPtr<UVoxelBodyComponent> VoxelBodyComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Voxel")
	TObjectPtr<UKiComponent> KiComponent;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> DefaultMappingContext;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> KiWebMappingContext;
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> MeleeMappingContext;

	UPROPERTY(EditDefaultsOnly, Category = "Input|Ki")
	TObjectPtr<UInputMappingContext> KiMappingContext;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> MagicMappingContext;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> MoveAction;
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> JumpAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input|Ki")
	TObjectPtr<UInputAction> ChargeKiActionAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input|Ki")
	TObjectPtr<UInputAction> FireKiWebLeftArmAction;
	UPROPERTY(EditDefaultsOnly, Category = "Input|Ki")
	TObjectPtr<UInputAction> FireKiWebRightArmAction;
	UPROPERTY(EditDefaultsOnly, Category = "Input|Ki")
	TObjectPtr<UInputAction> ReelAction;
	UPROPERTY(EditDefaultsOnly, Category = "Input|Melee")
	TObjectPtr<UInputAction> PunchRightArmAction;
	UPROPERTY(EditDefaultsOnly, Category = "Input|Water")
	TObjectPtr<UInputAction> WaterCanonAction;

	UPROPERTY(EditDefaultsOnly, Category = "Abilities|Ki|Web")
	UStaticMeshComponent* CylinderComponent;
	UPROPERTY(EditDefaultsOnly, Category = "Ki|Web")
	TObjectPtr<UStaticMesh> WebMesh;



	bool bIsKiWebSkillActive = false;
	bool bIsWebLauched = false;
	UPROPERTY()
	TObjectPtr<AChunckManager> ChunkManager = nullptr;


	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
};
