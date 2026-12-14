#include "TownLife/TownResidentActor.h"

#include "TownLife/TownCharacterSet.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	// Cadence de marche gardee dans des bornes credibles (un enfant qui joue tourne tres lentement).
	constexpr float MinWalkRate = 0.35f;
	constexpr float MaxWalkRate = 1.8f;
	constexpr float MovingSpeedCmS = 5.f;
}

ATownResidentActor::ATownResidentActor()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;
	SetCanBeDamaged(false);

	Body = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Corps"));
	RootComponent = Body;
	Body->SetMobility(EComponentMobility::Movable);
	Body->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetGenerateOverlapEvents(false);
	Body->SetCanEverAffectNavigation(false);
	// Economies d'animation : rien hors champ, et moins souvent quand le personnage est petit a l'ecran.
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	Body->bEnableUpdateRateOptimizations = true;
	Body->SetAnimationMode(EAnimationMode::AnimationSingleNode);
}

void ATownResidentActor::SetLook(const FTownBodyLook& Look, float InMeshYaw)
{
	Body->SetSkeletalMesh(Look.Mesh);
	Idle = Look.Idle;
	Walk = Look.Walk;
	WalkAnimSpeed = FMath::Max(Look.WalkAnimSpeed, 1.f);
	MeshYaw = InMeshYaw;
	if (Look.Mesh)
	{
		const FBoxSphereBounds Bounds = Look.Mesh->GetBounds();
		MeshHeight = FMath::Max((float)(Bounds.Origin.Z + Bounds.BoxExtent.Z), 1.f);
	}
}

void ATownResidentActor::Assign(int32 InResident, uint32 Seed, float HeightCm, UMaterialInstanceDynamic* Cloth, FName ClothSlot)
{
	ResidentIndex = InResident;
	Scale = HeightCm / MeshHeight;
	Start01 = (float)(Seed % 1000u) / 1000.f;
	bPlaying = false;
	const int32 Slot = Body->GetMaterialIndex(ClothSlot);
	if (Slot != INDEX_NONE) Body->SetMaterial(Slot, Cloth);   // Cloth nul : retour au materiau du maillage
	Body->SetComponentTickEnabled(true);
	SetActorHiddenInGame(false);
}

void ATownResidentActor::Release()
{
	ResidentIndex = INDEX_NONE;
	bPlaying = false;
	SetActorHiddenInGame(true);
	Body->Stop();
	Body->SetComponentTickEnabled(false);
}

void ATownResidentActor::Place(const FVector& Feet, float Yaw, float SpeedCmS)
{
	SetActorTransform(FTransform(FRotator(0.f, Yaw + MeshYaw, 0.f), Feet, FVector(Scale)), false, nullptr, ETeleportType::TeleportPhysics);

	const bool bMoving = SpeedCmS > MovingSpeedCmS;
	if (!bPlaying || bMoving != bWalking)
	{
		bWalking = bMoving;
		bPlaying = true;
		UAnimSequence* Anim = bWalking ? Walk.Get() : Idle.Get();
		if (Anim)
		{
			Body->PlayAnimation(Anim, /*bLooping*/ true);
			Body->SetPosition(Start01 * Anim->GetPlayLength(), false);
		}
	}
	// Un petit personnage fait de plus petits pas : sa cadence est plus rapide pour la meme vitesse.
	const float Rate = bWalking ? FMath::Clamp(SpeedCmS / (WalkAnimSpeed * FMath::Max(Scale, 0.1f)), MinWalkRate, MaxWalkRate) : 1.f;
	Body->SetPlayRate(Rate);
}
