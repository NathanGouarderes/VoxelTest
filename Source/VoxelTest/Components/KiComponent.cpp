// Fill out your copyright notice in the Description page of Project Settings.


#include "KiComponent.h"


// Sets default values for this component's properties
UKiComponent::UKiComponent()
{
	// Set this component to be initialized when the game starts, and to be ticked every frame.  You can turn these features
	// off to improve performance if you don't need them.
	PrimaryComponentTick.bCanEverTick = true;

	// ...
}


// Called when the game starts
void UKiComponent::BeginPlay()
{
	Super::BeginPlay();

	// ...
	
}


// Called every frame
void UKiComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (bIsCharging)
	{
		UE_LOG(LogTemp, Warning, TEXT("Ki : %f sur %f"), Ki, KiMax);
		ChargeKi(DeltaTime);
	}
	// ...
}

void UKiComponent::StartChargingKi()
{
	bIsCharging = true;
}

void UKiComponent::StopChargingKi()
{
	bIsCharging = false;
}

void UKiComponent::ChargeKi(float DeltaTime)
{
	Ki += ChargeKiCapacityPerSec * DeltaTime;
	Ki = FMath::Min(Ki, KiMax);
}