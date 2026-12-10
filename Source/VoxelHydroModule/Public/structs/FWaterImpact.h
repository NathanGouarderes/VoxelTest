#pragma once
#include "CoreMinimal.h"

// Impact d'un paquet sur le terrain : boite aux lettres entre le canon et l'hydro.
struct FWaterImpact
{
	FVector PointCm = FVector::ZeroVector;
	FVector Normal = FVector::UpVector;
	int32 MaterialId = 0;
	double VolumeM3 = 0.0;
};