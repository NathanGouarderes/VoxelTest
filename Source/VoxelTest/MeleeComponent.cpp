// Fill out your copyright notice in the Description page of Project Settings.


#include "MeleeComponent.h"
#include "GameFramework/Character.h"
#include "BaseCharacter.h"
#include "FVoxelQueryScope.h"
#include "UVoxelBodyAsset.h"
#include "Components/UVoxelBodyComponent.h"
#include "Player/NpcDeeds.h"

// Sets default values for this component's properties
UMeleeComponent::UMeleeComponent()
{
	// Set this component to be initialized when the game starts, and to be ticked every frame.  You can turn these features
	// off to improve performance if you don't need them.
	PrimaryComponentTick.bCanEverTick = true;           // le composant PEUT tiquer
	PrimaryComponentTick.bStartWithTickEnabled = false; // mais seulement pendant un coup
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork; // après l'animation
	SetIsReplicatedByDefault(true);
	// ...
}


// Called when the game starts
void UMeleeComponent::BeginPlay()
{
	Super::BeginPlay();

	// ...
	
}


// Called every frame
void UMeleeComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	TickStrike();
	// ...
}

void UMeleeComponent::PunchRight()
{
	UE_LOG(LogTemp, Log, TEXT("UMeleeComponent::PunchRight()"));
	ACharacter* Owner = Cast<ACharacter>(GetOwner());
	if (!Owner)
	{
		UE_LOG(LogTemp, Error, TEXT("UMeleeComponent::PunchRight() --> pas d'acteur"));
		return;
	}
	if (!PunchRightMontage)
	{
		UE_LOG(LogTemp, Error, TEXT("UMeleeComponent::PunchRight() --> !PunchRightMontage"));
		return;
	}
	UAnimInstance* AnimInstance = Owner->GetMesh()->GetAnimInstance();
	if (AnimInstance && AnimInstance->Montage_IsPlaying(PunchRightMontage))
	{
		return;
	}
	FreezeAim();
	const float Duration = Owner->PlayAnimMontage(PunchRightMontage);
	FVector HandPosition = Owner->GetMesh()->GetSocketLocation("hand_r");
	if (StrikePitch != 0)
	{
		ServerPlayStike(StrikePitch);
	}
	UE_LOG(LogTemp, Log, TEXT("Punch : duree = %.2f s"), Duration);
}

void UMeleeComponent::BeginStrike(const UAnimMontage* Montage, FName SocketName, float InWindowStart, float InWindowEnd)
{
	const ACharacter* Owner = Cast<ACharacter>(GetOwner());
	if (!Owner || !Montage)
	{
		UE_LOG(LogTemp, Error, TEXT("BeginStrike : proprietaire ou Montage nul"));
		return;
	}
	Trajectory = GetOrBakeTrajectory(Montage, SocketName);
	if (!Trajectory)
	{
		return;
	}
	PivotTrajectory = GetOrBakeTrajectory(Montage, AimPivotBone);
	if (!PivotTrajectory)
	{
		UE_LOG(LogTemp, Error, TEXT("UMeleeComponent::BeginStrike : pas de trajectoire pour le pivot %s"), *AimPivotBone.ToString());
		return;
	}
	ensureMsgf(InWindowStart >= Montage->GetDefaultBlendInTime(),
		TEXT("BeginStrike : la fenetre (%.3f s) commence avant la fin du blend-in (%.3f s)"),
		InWindowStart, Montage->GetDefaultBlendInTime());
	StrikeMontage = Montage;
	WindowEnd = InWindowEnd;
	PrevTime = InWindowStart;   // on part du début EXACT de la fenêtre
	PrevMeshTransform = Owner->GetMesh()->GetComponentTransform();
	RemainingEnergy = StrikeEnergy;
	bIsStrikeActive = true;
	bTerrainHitThisStrike = false;
	bStrikeBlocked = false;
	SetComponentTickEnabled(true);
}

void UMeleeComponent::TickStrike()
{
	if (!bIsStrikeActive)
	{
		return;
	}
	const ACharacter* Owner = Cast<ACharacter>(GetOwner());
	const UAnimInstance* Anim = Owner ? Owner->GetMesh()->GetAnimInstance() : nullptr;
	if (!Anim || !Anim->Montage_IsPlaying(StrikeMontage))
	{
		return;
	}
	const float Now = Anim->Montage_GetPosition(StrikeMontage);
	const FVector Baked = Owner->GetMesh()->GetComponentTransform().TransformPosition(SampleAimed(Now));
	const FVector Real = Owner->GetMesh()->GetSocketLocation("hand_r");   // "hand_r"
	UE_LOG(LogTemp, Log, TEXT("Ecart bake/reel = %.2f cm"), FVector::Dist(Baked, Real));
	AdvanceStrike(FMath::Min(Anim->Montage_GetPosition(StrikeMontage), WindowEnd));
}

void UMeleeComponent::AdvanceStrike(float TargetTime)
{
	const ACharacter* Owner = Cast<ACharacter>(GetOwner());
	if (!Owner)
	{
		UE_LOG(LogTemp, Error, TEXT("UMeleeComponent::AdvanceStrike(float TargetTime) --> !Owner"));
		return;
	}
	if (!Trajectory)
	{
		UE_LOG(LogTemp, Error, TEXT("UMeleeComponent::AdvanceStrike(float TargetTime) --> !Trajectory"));
		return;
	}
	if (TargetTime <= PrevTime)
	{
		UE_LOG(LogTemp, Error, TEXT("UMeleeComponent::AdvanceStrike(float TargetTime) --> TargetTime <= PrevTime"));
		return;
	}
	const FTransform MeshNow = Owner->GetMesh()->GetComponentTransform();
	const float Span = TargetTime - PrevTime;
	const float Step = 1.f / Trajectory->SampleRate;

	FVector A = PrevMeshTransform.TransformPosition(SampleAimed(PrevTime));
	for (float T = PrevTime + Step; ; T += Step)
	{
		const float Tc = FMath::Min(T, TargetTime);
		FTransform Mesh;
		Mesh.Blend(PrevMeshTransform, MeshNow, (Tc - PrevTime) / Span);   // le personnage a bougé entre les deux ticks
		const FVector B = Mesh.TransformPosition(SampleAimed(Tc));
		PendingSegments.Add({A,B});
		A = B;
		if (Tc >= TargetTime)
		{
			break;
		}
	}
	PrevTime = TargetTime;
	PrevMeshTransform = MeshNow;
	ProcessSegments();
}

void UMeleeComponent::EndStrike()
{
	const ACharacter* Owner = Cast<ACharacter>(GetOwner());
	const UAnimInstance* Anim = Owner ? Owner->GetMesh()->GetAnimInstance() : nullptr;
	if (bIsStrikeActive && Anim && Anim->Montage_IsPlaying(StrikeMontage))
	{
		AdvanceStrike(WindowEnd);   // termine la fenêtre, même si le dernier tick est arrivé trop tôt
	}
	bIsStrikeActive = false;
	Trajectory.Reset();
	PivotTrajectory.Reset();
	StrikeMontage = nullptr;
	SetComponentTickEnabled(false);
	UE_LOG(LogTemp, Log, TEXT("EndStrike"));
}

void UMeleeComponent::TestSegment(const FVector& A, const FVector& B)
{
	DrawDebugLine(GetWorld(), A, B, FColor::Red, false, 10.f, SDPG_Foreground, 20.f);
	// ensuite : Sweep du terrain, puis test des corps
}


TSharedPtr<const FStrikeTrajectory> UMeleeComponent::GetOrBakeTrajectory(const UAnimMontage* Montage, FName BoneName)
{
	const TPair<const UAnimMontage*, FName> Key(Montage, BoneName);
	if (const TSharedPtr<const FStrikeTrajectory>* Found = TrajectoryCache.Find(Key))
	{
		return *Found;
	}

	// Version 1 : un Montage = une seule animation, lue depuis 0, à vitesse 1
	if (!Montage || Montage->SlotAnimTracks.Num() != 1 || Montage->SlotAnimTracks[0].AnimTrack.AnimSegments.Num() != 1)
	{
		UE_LOG(LogTemp, Error, TEXT("Bake : le Montage doit contenir exactement un segment"));
		return nullptr;
	}
	const FAnimSegment& Segment = Montage->SlotAnimTracks[0].AnimTrack.AnimSegments[0];
	const UAnimSequence* Sequence = Cast<UAnimSequence>(Segment.GetAnimReference());
	if (!Sequence || Segment.StartPos != 0.f || Segment.AnimStartTime != 0.f || Segment.AnimPlayRate != 1.f)
	{
		UE_LOG(LogTemp, Error, TEXT("Bake : segment non supporte (decalage ou vitesse differente de 1)"));
		return nullptr;
	}

	const FReferenceSkeleton& Ref = Sequence->GetSkeleton()->GetReferenceSkeleton();
	const int32 Bone = Ref.FindBoneIndex(BoneName);
	if (Bone == INDEX_NONE)
	{
		UE_LOG(LogTemp, Error, TEXT("Bake : os %s introuvable"), *BoneName.ToString());
		return nullptr;
	}

	TArray<int32> Chain;   // de la main vers la racine
	for (int32 B = Bone; B != INDEX_NONE; B = Ref.GetParentIndex(B))
	{
		Chain.Add(B);
	}

	TSharedPtr<FStrikeTrajectory> Out = MakeShared<FStrikeTrajectory>();
	Out->Duration = Sequence->GetPlayLength();
	const int32 Num = FMath::CeilToInt(Out->Duration * Out->SampleRate) + 1;
	Out->Points.SetNum(Num);

	for (int32 i = 0; i < Num; ++i)
	{
		const double Time = FMath::Min(i / static_cast<double>(Out->SampleRate), static_cast<double>(Out->Duration));
		FTransform ComponentSpace = FTransform::Identity;
		for (const int32 B : Chain)
		{
			FTransform Local;
			Sequence->GetBoneTransform(Local, FSkeletonPoseBoneIndex(B), Time, false);
			ComponentSpace = ComponentSpace * Local;   // A * B : A appliqué d'abord, puis B
		}
		Out->Points[i] = ComponentSpace.GetLocation();
	}

	UE_LOG(LogTemp, Log, TEXT("Bake : %s / %s -> %d echantillons sur %.2f s"),
		*Montage->GetName(), *BoneName.ToString(), Num, Out->Duration);
	TrajectoryCache.Add(Key, Out);
	return Out;
}

void UMeleeComponent::ProcessSegments()
{
	if (PendingSegments.IsEmpty())
	{
		UE_LOG(LogTemp, Error, TEXT("UMeleeComponent::ProcessSegments() --> PendingSegments.IsEmpty()"));
		return;
	}

	const AActor* OwnerActor = GetOwner();
	if (!OwnerActor || !OwnerActor->HasAuthority())   // seul le serveur detecte et decide
	{
		UE_LOG(LogTemp, Error, TEXT("UMeleeComponent::ProcessSegments() --> Acteur n'ayant aucune autorité"));
		PendingSegments.Reset();
		return;
	}

	// Passe 1 : terrain (inchangee)
	ABaseCharacter* Character = Cast<ABaseCharacter>(GetOwner());
	AChunckManager* Manager = Character ? Character->GetChunkManager() : nullptr;
	FIntVector HittedVoxel;
	bool bCarve = false;
	if (Manager && !bTerrainHitThisStrike)
	{
		FVoxelQueryScope Query(*Manager);
		for (const FStrikeSegment& S : PendingSegments)
		{
			const FVector Dir = (S.B - S.A).GetSafeNormal();
			const FVoxelSweepHit Hit = Query.Sweep(S.A, S.B + Dir * FistRadius);
			DrawDebugLine(GetWorld(), S.A, S.B, FColor::Red, false, 1.f, SDPG_Foreground, 2.f);
			if (Hit.bHit)
			{
				bTerrainHitThisStrike = true;
				HittedVoxel = Hit.Voxel;
				bCarve = true;
				DrawDebugPoint(GetWorld(), Hit.Point, 14.f, FColor::Green, false, 3.f, SDPG_Foreground);
				break;
			}
		}
	}
	if (bCarve)
	{
		Manager->CarveSphereVoxels(HittedVoxel, FMath::Max(1, FMath::CeilToInt(FistRadius / Manager->VoxelSize)));
	}

	// Passe 2 : corps
	for (TObjectIterator<UVoxelBodyComponent> It; It; ++It)
	{
		if (bStrikeBlocked || RemainingEnergy <= 0)
		{
			break;                                    // le poing est arrete : plus aucun corps
		}
		UVoxelBodyComponent* Target = *It;
		if (Target->GetWorld() != GetWorld() || Target->GetOwner() == GetOwner())
		{
			continue;                                 // autre monde, ou mon propre corps
		}

		FVoxelBodyEditEntry Entry;
		Target->BeginStrikeEntry(Entry, FistRadius, StrikePressure, RemainingEnergy);

		int32 NumSegments = 0;
		for (int32 i = 0; i < PendingSegments.Num(); ++i)   // i = Step
		{
			NumSegments += Target->DecideStrikeSegment(PendingSegments[i].A, PendingSegments[i].B, FistRadius, i, Entry);
		}
		if (NumSegments == 0)
		{
			continue;                                 // corps non touche : aucune ligne
		}

		int32 EnergyOut = RemainingEnergy;
		bool bBlocked = false;
		const int32 Removed = Target->SubmitStrike(Entry, EnergyOut, bBlocked);
		RemainingEnergy = EnergyOut;                  // devient l'EnergyIn du corps suivant / du tick suivant
		bStrikeBlocked = bBlocked;

		if (Removed > 0)
		{
			UE_LOG(LogTemp, Log, TEXT("ProcessSegments : corps %s, %d cellules retirees, energie restante %d"),
				*GetNameSafe(Target->GetOwner()), Removed, RemainingEnergy);
		}
	}

	NotifyNpcHit(GetOwner(), PendingSegments.Last().B, StrikeSocket, RemainingEnergy);   // PNJ, phase 9C : un habitant de la simulation est-il la ?
	PendingSegments.Reset();
}

void UMeleeComponent::FreezeAim()
{
	const ACharacter* Owner = Cast<ACharacter>(GetOwner());
	if (!Owner)
	{
		UE_LOG(LogTemp, Error, TEXT("UMeleeComponent::FreezeAim() --> !Owner"));
		return;
	}

	const float RawPitch = Owner->GetBaseAimRotation().Pitch;
	StrikePitch = FMath::Clamp(FRotator::NormalizeAxis(RawPitch), AimPitchMin, AimPitchMax);
	ApplyAimPitch(StrikePitch);
	UE_LOG(LogTemp, Log, TEXT("FreezeAim : brut=%.1f fige=%.1f"), RawPitch, StrikePitch);
}


FVector UMeleeComponent::SampleAimed(float Time) const
{
	const FVector Hand = Trajectory->SampleAt(Time);
	const FVector Pivot = PivotTrajectory->SampleAt(Time);
	return Pivot + AimQuatCS.RotateVector(Hand - Pivot);
}

void UMeleeComponent::ServerPlayStike_Implementation(float Pitch)
{
	if (Pitch < AimPitchMin || Pitch > AimPitchMax)
	{
		UE_LOG(LogTemp, Error, TEXT("UMeleeComponent::ServerPlayStike_Implementation --> Pitch < AimPitchMin || Pitch > AimPitchMax"));
		return;

	}
	ACharacter* Owner = Cast<ACharacter>(GetOwner());
	if (!Owner || !PunchRightMontage)
	{
		UE_LOG(LogTemp, Error, TEXT("UMeleeComponent::ServerPlayStike_Implementation --> !Owner || !PunchRightMontage"));
		return;
	}
	UAnimInstance* AnimInstance = Owner->GetMesh()->GetAnimInstance();
	if (AnimInstance && AnimInstance->Montage_IsPlaying(PunchRightMontage))
	{
		return;
	}
	StrikePitch = Pitch;
	ApplyAimPitch(StrikePitch);
	Owner->PlayAnimMontage(PunchRightMontage);
}

bool UMeleeComponent::ServerPlayStike_Validate(float Pitch)
{
	return FMath::IsFinite(Pitch);
}

void UMeleeComponent::ApplyAimPitch(float Pitch)
{
	const ACharacter* Owner = Cast<ACharacter>(GetOwner());
	if (!Owner)
	{
		UE_LOG(LogTemp, Error, TEXT("UMeleeComponent::FreezeAim() --> !Owner"));
		return;
	}
	FQuat PitchAchor = FRotator(Pitch, 0.0f, 0.0f).Quaternion();
	const FQuat MeshRel = Owner->GetMesh()->GetRelativeRotation().Quaternion();
	AimQuatCS = MeshRel.Inverse() * PitchAchor * MeshRel;
	AimRotationCS = AimQuatCS.Rotator();
}