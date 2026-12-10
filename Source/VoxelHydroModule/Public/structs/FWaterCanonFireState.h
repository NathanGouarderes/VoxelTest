#pragma once
#include "CoreMinimal.h"
#include "FWaterCanonFireState.generated.h"

// Etat du tir replique aux AUTRES clients. Une struct : les deux champs arrivent ensemble dans un seul OnRep.
USTRUCT()
struct FWaterCanonFireState
{
	GENERATED_BODY()

	UPROPERTY()
	bool bIsFiring = false;

	UPROPERTY()
	int32 BurstId = 0;
};