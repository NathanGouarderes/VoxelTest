#include "UWaterCanonComponent.h"

#include "HydroSubsystem.h"
#include "ChunckManager.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Controller.h"
#include "Net/UnrealNetwork.h"
#include "DrawDebugHelpers.h"

UWaterCanonComponent::UWaterCanonComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicatedByDefault(true);   // sans ca : RPC et replication ignores en silence
}

void UWaterCanonComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	// Le tireur a deja lance son jet localement : on ne lui renvoie pas l'etat.
	DOREPLIFETIME_CONDITION(UWaterCanonComponent, FireState, COND_SkipOwner);
}

UHydroSubsystem* UWaterCanonComponent::GetHydro() const
{
	return GetWorld() ? GetWorld()->GetSubsystem<UHydroSubsystem>() : nullptr;
}

// ---------- Commandes ----------

void UWaterCanonComponent::RequestStartFiring()
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}
	if (Owner->HasAuthority())
	{
		ServerStartFiring_Implementation();   // serveur d'ecoute / standalone
		return;
	}
	BeginBurstLocal(CurrentBurstId + 1);   // jet cosmetique tout de suite
	ServerStartFiring();
}

void UWaterCanonComponent::RequestStopFiring()
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}
	if (Owner->HasAuthority())
	{
		ServerStopFiring_Implementation();
		return;
	}
	EndBurstLocal();
	ServerStopFiring();
}

void UWaterCanonComponent::ServerStartFiring_Implementation()
{
	// Plus tard : verification du mana (GAS) ici.
	++FireState.BurstId;
	FireState.bIsFiring = true;
	BeginBurstLocal(FireState.BurstId);
}

void UWaterCanonComponent::ServerStopFiring_Implementation()
{
	FireState.bIsFiring = false;
	EndBurstLocal();
}

void UWaterCanonComponent::ClientForceStopFiring_Implementation()
{
	EndBurstLocal();
}

void UWaterCanonComponent::ServerForceStop()
{
	FireState.bIsFiring = false;
	EndBurstLocal();
	ClientForceStopFiring();   // COND_SkipOwner : le tireur ne le saurait pas autrement
}

void UWaterCanonComponent::OnRep_FireState()
{
	// N'arrive que chez les AUTRES clients.
	if (FireState.bIsFiring)
	{
		BeginBurstLocal(FireState.BurstId);
	}
	else
	{
		EndBurstLocal();
	}
}

void UWaterCanonComponent::BeginBurstLocal(int32 InBurstId)
{
	CurrentBurstId = InBurstId;
	bIsFiring = true;
	EmitAccumulator = 1.f / FMath::Max(EmitRateHz, 1.f);   // premier paquet au tick suivant
	UE_LOG(LogTemp, Log, TEXT("UWaterCanonComponent --> debut de rafale %d"), CurrentBurstId);
}

void UWaterCanonComponent::EndBurstLocal()
{
	bIsFiring = false;
	UE_LOG(LogTemp, Log, TEXT("UWaterCanonComponent --> fin de rafale, %d paquets en vol, perdu en l'air %.4f m3"),
		WaterPackets.Num(), LostInAirM3);
}

// ---------- Tick ----------

void UWaterCanonComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	UpdatePackets(DeltaTime);   // avancer + collisions
	FlushImpacts();             // verser (autorite seulement)
	EmitPackets(DeltaTime);     // emettre APRES avoir avance
	DrawDebugPackets();         // dessiner (pas sur serveur dedie)
	PendingImpacts.Reset();
}

void UWaterCanonComponent::UpdatePackets(float DeltaTime)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(WaterCanon_Update);
	if (WaterPackets.Num() == 0 || !GetWorld())
	{
		return;
	}

	UHydroSubsystem* Hydro = GetHydro();
	AChunckManager* Manager = Hydro ? Hydro->GetChunkManager() : nullptr;
	if (!Manager && !bWarnedNoManager)
	{
		UE_LOG(LogTemp, Warning, TEXT("UWaterCanonComponent --> pas de ChunkManager : pas de collision"));
		bWarnedNoManager = true;
	}

	const bool bAuthority = GetOwner() && GetOwner()->HasAuthority();
	const float GravityZ = GetWorld()->GetGravityZ() * GravityScale;   // cm/s2, negatif

	for (FWaterPacket& P : WaterPackets)
	{
		P.Velocity.Z += GravityZ * DeltaTime;          // Euler semi-implicite : vitesse d'abord
		const FVector Start = P.Position;
		const FVector Delta = P.Velocity * DeltaTime;  // trajet de ce tick
		const double DistCm = Delta.Size();

		if (Manager && DistCm > KINDA_SMALL_NUMBER)
		{
			FVoxelRayHit Hit;
			const FVector Dir = Delta / DistCm;
			const bool bHit = Manager->VoxelRaycast(Start, Dir, (float)DistCm, Hit);

			if (Hit.ExitReason == EVoxelRayHitExit::StartedInsideSolid)
			{
				FWaterImpact I;
				I.PointCm = Start;
				I.Normal = -Dir;
				I.VolumeM3 = P.VolumeM3;
				PendingImpacts.Add(I);
				P.bDead = true;
				continue;
			}
			if (bHit)
			{
				FWaterImpact I;
				I.PointCm = Hit.ImpactPointCm;
				I.Normal = Hit.Normal;
				I.MaterialId = Hit.MaterialId;
				I.VolumeM3 = P.VolumeM3;
				PendingImpacts.Add(I);
				P.Position = Hit.ImpactPointCm;
				P.bDead = true;
				continue;
			}
		}

		P.Position += Delta;
		P.Age += DeltaTime;
		if (P.Age >= MaxLifetimeSec)
		{
			P.bDead = true;
			if (bAuthority)
			{
				LostInAirM3 += P.VolumeM3;
			}
		}
	}

	// Une seule passe, ordre conserve (le dessin en a besoin).
	WaterPackets.RemoveAll([](const FWaterPacket& P) { return P.bDead; });
}

void UWaterCanonComponent::FlushImpacts()
{
	// SEUL le serveur verse de l'eau. Les clients gardent leurs impacts pour le dessin.
	if (PendingImpacts.Num() == 0 || !GetOwner() || !GetOwner()->HasAuthority())
	{
		return;
	}
	if (UHydroSubsystem* Hydro = GetHydro())
	{
		for (const FWaterImpact& I : PendingImpacts)
		{
			Hydro->AddWater(I.PointCm, I.VolumeM3);
		}
	}
}

void UWaterCanonComponent::EmitPackets(float DeltaTime)
{
	if (!bIsFiring)
	{
		return;
	}

	APawn* OwnerPawn = Cast<APawn>(GetOwner());
	if (!OwnerPawn)
	{
		EndBurstLocal();
		return;
	}
	// Sans controller, seule l'AUTORITE arrete le tir. Sur un autre client, c'est normal.
	if (OwnerPawn->HasAuthority() && !OwnerPawn->GetController())
	{
		ServerForceStop();
		return;
	}

	// Valable partout : controller sur le tireur et le serveur, RemoteViewPitch ailleurs.
	const FVector ViewLoc = OwnerPawn->GetPawnViewLocation();
	const FVector Dir = OwnerPawn->GetBaseAimRotation().Vector();
	const FVector Origin = ViewLoc + Dir * MuzzleOffsetCm;

	const float Interval = 1.f / FMath::Max(EmitRateHz, 1.f);
	const double DiameterM = JetDiameterCm / 100.0;
	const double SpeedMps = SpeedCmPerSec / 100.0;
	const double FlowM3s = UE_DOUBLE_PI * FMath::Square(DiameterM * 0.5) * SpeedMps;   // Q = section * vitesse
	const double PacketVolumeM3 = FlowM3s * Interval;

	EmitAccumulator += DeltaTime;
	int32 Emitted = 0;
	while (EmitAccumulator >= Interval && Emitted < MaxEmitsPerTick && WaterPackets.Num() < MaxPackets)
	{
		EmitAccumulator -= Interval;
		FWaterPacket P;
		P.Velocity = Dir * SpeedCmPerSec;
		P.Age = EmitAccumulator;
		P.Position = Origin + P.Velocity * EmitAccumulator;   // ne en cours de frame
		P.VolumeM3 = PacketVolumeM3;
		P.BurstId = CurrentBurstId;
		WaterPackets.Add(P);
		++Emitted;
	}
	if (EmitAccumulator >= Interval)
	{
		EmitAccumulator = 0.f;
	}
}

void UWaterCanonComponent::DrawDebugPackets()
{
#if ENABLE_DRAW_DEBUG
	if (!GetWorld() || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	for (int32 i = 1; i < WaterPackets.Num(); ++i)
	{
		if (WaterPackets[i - 1].BurstId != WaterPackets[i].BurstId) continue;
		DrawDebugLine(GetWorld(), WaterPackets[i - 1].Position, WaterPackets[i].Position, FColor::Cyan, false, -1.f, 0, 4.f);
	}
	for (const FWaterImpact& I : PendingImpacts)
	{
		DrawDebugPoint(GetWorld(), I.PointCm, 8.f, FColor::Blue, false, 2.f);
	}
#endif
}