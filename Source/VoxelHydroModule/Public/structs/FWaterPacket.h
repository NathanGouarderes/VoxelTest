#pragma once
#include "CoreMinimal.h"

struct FWaterPacket
{
	FVector Position = FVector::ZeroVector;    
	FVector Velocity = FVector::ZeroVector;   
	float Age = 0.f;                          
	double VolumeM3 = 0.0;                    
	int32 BurstId = 0;                         
	bool bDead = false;                       
};