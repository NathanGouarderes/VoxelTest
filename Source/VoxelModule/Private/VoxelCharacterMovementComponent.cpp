#include "../Public/VoxelCharacterMovementComponent.h"
#include "GameFramework/Character.h"
#include "Components/CapsuleComponent.h"
#include "EngineUtils.h"

AChunckManager* UVoxelCharacterMovementComponent::GetChunkManager() const
{
	if (!ChunkManager.IsValid() && GetWorld())
	{
		for (TActorIterator<AChunckManager> It(GetWorld()); It; ++It)
		{
			ChunkManager = *It;
			break;
		}
	}
	return ChunkManager.Get();
}

float UVoxelCharacterMovementComponent::GetCapsuleHalfHeight() const
{
	return (CharacterOwner && CharacterOwner->GetCapsuleComponent())
		? CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()
		: 0.0f;
}

bool UVoxelCharacterMovementComponent::IsOnVoxelFloor() const
{
	// Un sol de repli n'a pas de composant : c'est ce qui le distingue d'un vrai mesh.
	return IsMovingOnGround() && CurrentFloor.IsWalkableFloor() && CurrentFloor.HitResult.GetComponent() == nullptr;
}

bool UVoxelCharacterMovementComponent::FindVoxelFloorNear(const FVector& CapsuleLocation, float MaxUpCm, float MaxDownCm,
	float& OutGroundZCm) const
{
	const AChunckManager* Manager = GetChunkManager();
	if (!Manager || Manager->VoxelSize <= 0)
	{
		return false;
	}
	const float VoxelCm = (float)Manager->VoxelSize;
	const float FeetZ = CapsuleLocation.Z - GetCapsuleHalfHeight();

	// Depart : le voxel juste SOUS les pieds (le sol lui-meme quand on est pose dessus).
	const FVector Probe(CapsuleLocation.X, CapsuleLocation.Y, FeetZ - 0.1f);
	const int32 UpVoxels = FMath::CeilToInt(FMath::Max(MaxUpCm, 0.0f) / VoxelCm) + 1;
	const int32 DownVoxels = FMath::CeilToInt(FMath::Max(MaxDownCm, 0.0f) / VoxelCm) + 1;

	float GroundZ = 0.0f;
	if (!Manager->FindVoxelGroundZCached(Probe, UpVoxels, DownVoxels, GroundZ, &ColumnCache, nullptr))
	{
		return false;
	}
	// La recherche se fait au voxel pres : on reverifie les bornes exactes en cm.
	if (GroundZ - FeetZ > MaxUpCm || FeetZ - GroundZ > MaxDownCm)
	{
		return false;
	}
	OutGroundZCm = GroundZ;
	return true;
}

void UVoxelCharacterMovementComponent::MakeVoxelFloorHit(const FVector& CapsuleLocation, float GroundZCm, FHitResult& OutHit) const
{
	const float HalfHeight = GetCapsuleHalfHeight();
	OutHit = FHitResult(1.0f);
	OutHit.bBlockingHit = true;
	OutHit.bStartPenetrating = false;
	OutHit.TraceStart = CapsuleLocation;
	OutHit.TraceEnd = FVector(CapsuleLocation.X, CapsuleLocation.Y, GroundZCm + HalfHeight);
	OutHit.Location = OutHit.TraceEnd;
	OutHit.ImpactPoint = FVector(CapsuleLocation.X, CapsuleLocation.Y, GroundZCm);
	OutHit.Normal = FVector::UpVector;          // le dessus d'un voxel est toujours plat
	OutHit.ImpactNormal = FVector::UpVector;
	OutHit.Distance = FMath::Max(0.0f, (CapsuleLocation.Z - HalfHeight) - GroundZCm);
	// Component nul : pas de base de mouvement (rien ne bouge sous nos pieds) et IsOnVoxelFloor le reconnait.
}

void UVoxelCharacterMovementComponent::FindFloor(const FVector& CapsuleLocation, FFindFloorResult& OutFloorResult,
	bool bCanUseCachedLocation, const FHitResult* DownwardSweepResult) const
{
	Super::FindFloor(CapsuleLocation, OutFloorResult, bCanUseCachedLocation, DownwardSweepResult);

	// Repli UNIQUEMENT si la physique n'a rien touche du tout : aucune geometrie sous les pieds.
	// (Une pente jugee non marchable par la physique reste non marchable : comportement inchange.)
	if (!bUseVoxelGround || OutFloorResult.bBlockingHit || !UpdatedComponent || !CharacterOwner)
	{
		return;
	}

	// Meme portee que la physique (CharacterMovementComponent::FindFloor).
	const float HeightCheckAdjust = IsMovingOnGround() ? MAX_FLOOR_DIST + UE_KINDA_SMALL_NUMBER : -MAX_FLOOR_DIST;
	const float SweepDist = FMath::Max(MAX_FLOOR_DIST, MaxStepHeight + HeightCheckAdjust);

	float GroundZ = 0.0f;
	if (!FindVoxelFloorNear(CapsuleLocation, MaxStepHeight, SweepDist, GroundZ))
	{
		return;   // rien dans la portee : le personnage tombera (et atterrira via PhysFalling)
	}

	// Distance pieds -> sol (negative si on s'enfonce d'une marche : AdjustFloorHeight remonte).
	const float FloorDist = (CapsuleLocation.Z - GetCapsuleHalfHeight()) - GroundZ;
	FHitResult Hit;
	MakeVoxelFloorHit(CapsuleLocation, GroundZ, Hit);
	OutFloorResult.SetFromSweep(Hit, FloorDist, /*bIsWalkableFloor*/ true);
}

void UVoxelCharacterMovementComponent::PhysFalling(float deltaTime, int32 Iterations)
{
	const FVector Start = UpdatedComponent ? UpdatedComponent->GetComponentLocation() : FVector::ZeroVector;

	Super::PhysFalling(deltaTime, Iterations);

	// La physique a atterri (mesh), ou on n'est plus en chute : rien a faire.
	if (!bUseVoxelGround || !UpdatedComponent || !CharacterOwner || MovementMode != MOVE_Falling)
	{
		return;
	}
	const FVector End = UpdatedComponent->GetComponentLocation();
	const float Drop = Start.Z - End.Z;
	if (Drop < 0.0f || Velocity.Z > 0.0f)
	{
		return;   // on monte (saut) : pas d'atterrissage
	}

	// Anti-traversee : le sol peut etre n'importe ou entre les pieds du debut et ceux de la fin de frame.
	float GroundZ = 0.0f;
	if (!FindVoxelFloorNear(End, Drop + MAX_FLOOR_DIST, MAX_FLOOR_DIST, GroundZ))
	{
		return;   // toujours en l'air
	}

	// Pose sur le sol, a la hauteur que la physique vise en marche, puis atterrissage normal
	// (evenement Landed, passage en Walking, recalcul du sol par FindFloor).
	const float HalfHeight = GetCapsuleHalfHeight();
	FVector Landed = End;
	Landed.Z = GroundZ + HalfHeight + 0.5f * (MIN_FLOOR_DIST + MAX_FLOOR_DIST);
	UpdatedComponent->SetWorldLocation(Landed, false, nullptr, ETeleportType::None);
	FHitResult Hit;
	MakeVoxelFloorHit(Landed, GroundZ, Hit);
	ProcessLanded(Hit, 0.0f, Iterations);
}

void UVoxelCharacterMovementComponent::PerformMovement(float DeltaTime)
{
	Super::PerformMovement(DeltaTime);
	ApplyVoxelGroundGuard();
}

void UVoxelCharacterMovementComponent::ApplyVoxelGroundGuard()
{
	if (!bUseVoxelGround || !UpdatedComponent || !CharacterOwner)
	{
		return;
	}
	// Pose sur un vrai mesh : la physique fait le travail. Cout nul dans le cas courant.
	if (IsMovingOnGround() && CurrentFloor.IsWalkableFloor() && CurrentFloor.HitResult.GetComponent() != nullptr)
	{
		return;
	}
	const AChunckManager* Manager = GetChunkManager();
	if (!Manager)
	{
		return;
	}

	const float HalfHeight = GetCapsuleHalfHeight();
	const FVector Location = UpdatedComponent->GetComponentLocation();
	// Pieds + 1 cm : le voxel juste au-dessus du sol quand on est pose dessus (de l'air). Comme l'ancien garde-fou.
	const FVector Feet(Location.X, Location.Y, Location.Z - HalfHeight + 1.0f);

	float GroundZ = 0.0f;
	bool bStartSolid = false;
	bool bFound = Manager->FindVoxelGroundZCached(Feet, MaxGroundRecoveryVoxels, 0, GroundZ, &ColumnCache, &bStartSolid);
	if (!bStartSolid)
	{
		return;   // pieds dans l'air : rien a corriger
	}
	if (!bFound)
	{
		// Enfonce plus profond que MaxGroundRecoveryVoxels (l'ancien garde-fou abandonnait ici,
		// et le personnage tombait dans la roche pour toujours).
		// Recherche couteuse (jusqu'a 4096 voxels) : apres un echec, on attend avant de la retenter.
		// Cas typique : le pawn n'est pas encore place par TrySafeSpawn (timer de 0,2 s).
		const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
		if (Now < NextDeepRecoveryTime)
		{
			return;
		}
		bFound = Manager->FindVoxelGroundZCached(Feet, DeepGroundRecoveryVoxels, 0, GroundZ, &ColumnCache, &bStartSolid);
		if (!bFound)
		{
			NextDeepRecoveryTime = Now + (double)DeepGroundRetryInterval;
		}
	}
	if (!bFound)
	{
		if (++DeepRecoveryFailures <= 5)
		{
			UE_LOG(LogTemp, Warning, TEXT("SOL VOXEL | %s enfonce de plus de %d voxels : non corrige"),
				*GetNameSafe(CharacterOwner), DeepGroundRecoveryVoxels);
		}
		return;
	}

	const FVector Corrected(Location.X, Location.Y, GroundZ + HalfHeight + 0.5f);
	UpdatedComponent->SetWorldLocation(Corrected, false, nullptr, ETeleportType::TeleportPhysics);
	if (Velocity.Z < 0.0f)
	{
		Velocity.Z = 0.0f;
	}
}
