// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "BeamActor.h"
#include "../../../Structs/DamageTypes.h"
#include "KiBeamAbilities.generated.h"

UENUM(BlueprintType)
enum class EBeamType : uint8
{
	Kamehameha,
	FinalFlash,
	Masenko,
	Dodompa,
	Makenkosapo
};


UCLASS( ClassGroup=(Custom), meta=(BlueprintSpawnableComponent) )
class VOXELTEST_API UKiBeamAbilities : public UActorComponent
{
	GENERATED_BODY()

public:	
	// Sets default values for this component's properties
	UKiBeamAbilities();

protected:
	// Called when the game starts
	virtual void BeginPlay() override;

public:	
	// Called every frame
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	void SetBeamType(EBeamType NewBeamType);

	void FireBeam();

	void StopBeam();

	UPROPERTY(EditDefaultsOnly, Category = "Beam")
	TSubclassOf<ABeamActor> BeamClass;

	UPROPERTY()
	TObjectPtr<ABeamActor> ActiveBeam = nullptr;

	UPROPERTY(EditDefaultsOnly, Category = "Beam")
	FName HandSocketName = TEXT("hand_r");

	UPROPERTY(EditDefaultsOnly, Category = "Beam")
	EBeamType CurrentBeamType = EBeamType::Kamehameha;

	UPROPERTY(EditDefaultsOnly, Category = "Beam")
	float KiCost = 0.f;

	UPROPERTY(EditDefaultsOnly, Category = "Beam")
	float Diameter = 0.f;

	UPROPERTY(EditDefaultsOnly, Category = "Beam")
	float ExpansionSpeed = 0.f;

	UPROPERTY(EditDefaultsOnly, Category = "Beam")
	float Damage = 0.f;
		
};
