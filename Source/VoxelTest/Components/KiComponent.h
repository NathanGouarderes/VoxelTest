// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "../Abilities/Ki/Beams/BeamActor.h"
#include "KiComponent.generated.h"


UCLASS( ClassGroup=(Custom), meta=(BlueprintSpawnableComponent) )
class VOXELTEST_API UKiComponent : public UActorComponent
{
	GENERATED_BODY()

public:	
	// Sets default values for this component's properties
	UKiComponent();

protected:
	// Called when the game starts
	virtual void BeginPlay() override;

public:	
	// Called every frame
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	void StartFiring();
	void StopFiring();
	void StartChargingKi();
	void StopChargingKi();
	void ConsumeKi(float KiCost);
	void ChargeKi(float DeltaTime);

	bool bIsCharging = false;
	bool bIsFiring = false;
	float KiMax = 10.0f;
	float Ki = 0.0f;
	float ChargeKiCapacityPerSec = 5.0f;

		
	
};
