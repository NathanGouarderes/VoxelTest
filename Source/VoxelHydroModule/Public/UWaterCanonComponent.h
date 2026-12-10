#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Structs/FWaterPacket.h"
#include "Structs/FWaterImpact.h"
#include "Structs/FWaterCanonFireState.h"
#include "UWaterCanonComponent.generated.h"

class UHydroSubsystem;

// Canon a eau. Le meme code tourne partout :
//  - serveur : la verite (collisions + AddWater) ;
//  - tireur : jet cosmetique immediat ;
//  - autres clients : jet cosmetique depuis l'etat replique.
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class VOXELHYDROMODULE_API UWaterCanonComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UWaterCanonComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// Appeles par ABaseCharacter.
	void RequestStartFiring();
	void RequestStopFiring();

	UPROPERTY(EditAnywhere, Category = "Water|Canon") float EmitRateHz = 30.f;
	UPROPERTY(EditAnywhere, Category = "Water|Canon") float SpeedCmPerSec = 3000.f;
	UPROPERTY(EditAnywhere, Category = "Water|Canon") float JetDiameterCm = 10.f;
	UPROPERTY(EditAnywhere, Category = "Water|Canon") float MaxLifetimeSec = 5.f;
	UPROPERTY(EditAnywhere, Category = "Water|Canon") float MuzzleOffsetCm = 100.f;
	UPROPERTY(EditAnywhere, Category = "Water|Canon") float GravityScale = 1.f;
	UPROPERTY(EditAnywhere, Category = "Water|Canon") int32 MaxPackets = 512;
	UPROPERTY(EditAnywhere, Category = "Water|Canon") int32 MaxEmitsPerTick = 8;

protected:
	UPROPERTY(ReplicatedUsing = OnRep_FireState)
	FWaterCanonFireState FireState;

	UFUNCTION()
	void OnRep_FireState();

	UFUNCTION(Server, Reliable)
	void ServerStartFiring();

	UFUNCTION(Server, Reliable)
	void ServerStopFiring();

	UFUNCTION(Client, Reliable)
	void ClientForceStopFiring();

private:
	TArray<FWaterPacket> WaterPackets;
	TArray<FWaterImpact> PendingImpacts;
	bool bIsFiring = false;
	float EmitAccumulator = 0.f;
	int32 CurrentBurstId = 0;
	double LostInAirM3 = 0.0;
	bool bWarnedNoManager = false;

	void BeginBurstLocal(int32 InBurstId);
	void EndBurstLocal();
	void ServerForceStop();

	UHydroSubsystem* GetHydro() const;
	void UpdatePackets(float DeltaTime);
	void FlushImpacts();
	void EmitPackets(float DeltaTime);
	void DrawDebugPackets();
};