// Fill out your copyright notice in the Description page of Project Settings.


#include "KiCharacterMovement.h"
#include "KiWebComponent.h"
#include "KiSwingMath.h"
#include "DebugMacro.h"

void UKiCharacterMovement::BeginPlay()
{
	Super::BeginPlay();
	WebComp = GetOwner()->FindComponentByClass<UKiWebComponent>();
	if (!WebComp.IsValid())
	{
		UE_LOG(LogTemp, Error, TEXT("UKiCharacterMovement::BeginPlay() --> Pas de WebComp"));
	}
}

// PerformMovement, ApplyVoxelGroundGuard et GetChunkManager : dans UVoxelCharacterMovementComponent
// (VoxelModule), pour que les PNJ aient le meme sol que les joueurs.

bool UKiCharacterMovement::IsSwinging() const
{
	return MovementMode == MOVE_Custom && CustomMovementMode == static_cast<uint8>(EKiMovementMode::Swinging);
}

void UKiCharacterMovement::ReleaseSwing()
{
	if (!IsSwinging())
	{
		return;
	}

	// L'impulsion suit la vitesse : en bas de l'arc elle allonge le vol, en haut elle fait gagner de la hauteur.
	const FVector Dir = Velocity.GetSafeNormal();
	Velocity += Dir * SwingReleaseBoostForward + FVector::UpVector * SwingReleaseBoostUp;

	if (WebComp.IsValid())
	{
		WebComp->ReleaseAll();   // les toiles restent accrochees a leur ancre et pendent
	}
	SetMovementMode(MOVE_Falling);
}

void UKiCharacterMovement::PhysCustom(float Deltatime, int32 Iterations)
{
	if (CustomMovementMode != static_cast<uint8>(EKiMovementMode::Swinging))
	{
		Super::PhysCustom(Deltatime, Iterations);
		return;
	}

	if (!WebComp.IsValid() || WebComp->GetActiveTethers().Num() <= 0)
	{
		// Plus de toile tenue et accrochee (lachee, rompue, ancre detruite) : on tombe.
		SetMovementMode(MOVE_Falling);
		StartNewPhysics(Deltatime, Iterations);
		return;
	}

	PhysSwing(Deltatime, Iterations);
}

void UKiCharacterMovement::PhysSwing(float Dt, int32 Iterations)
{
	if (Dt < MIN_TICK_TIME || !WebComp.IsValid())
	{
		return;
	}
	++Iterations;

	const TArray<FKiWebTether, TInlineAllocator<2>> WebTethers = WebComp->GetActiveTethers();
	const int32 NumTethers = FMath::Min(WebTethers.Num(), 2);

	// Pivots ramenes au centre de la capsule : la toile tient la MAIN, pas le centre du personnage.
	FKiSwingTether SwingTethers[2];
	for (int32 t = 0; t < NumTethers; ++t)
	{
		SwingTethers[t].Pivot = WebTethers[t].Pivot - WebTethers[t].WristOffset;
		SwingTethers[t].MaxDistance = WebTethers[t].MaxDistance;
	}

	FKiSwingParams Params;
	Params.DragPerSecond = SwingDrag;
	Params.InputScale = SwingInputScale;
	Params.MaxSpeed = SwingMaxSpeed;
	Params.MaxCorrectionSpeed = MaxCorrectionSpeed;
	Params.Iterations = ConstraintIterations;

	const int32 NumSubSteps = FMath::Clamp(FMath::CeilToInt(Dt * SwingSubstepHz), 1, 16);
	const float SubDt = Dt / NumSubSteps;
	const FVector Gravity(0.0, 0.0, GetGravityZ());

	double CorrectionSum[2] = { 0.0, 0.0 };
	int32 SubStepsDone = 0;

	// Tension = masse * correction / SubDt^2 (kg.cm/s^2), / 100 -> Newtons. Moyenne sur les sous-pas faits.
	auto ReportTensions = [&]()
	{
		if (SubStepsDone <= 0 || !WebComp.IsValid())
		{
			return;
		}
		const FVector Here = UpdatedComponent->GetComponentLocation();
		for (int32 t = 0; t < NumTethers; ++t)
		{
			const double AvgCorrection = CorrectionSum[t] / SubStepsDone;
			const double TensionN = Mass * AvgCorrection / (static_cast<double>(SubDt) * SubDt) / 100.0;
			WebComp->ReportPawnTension(WebTethers[t].Arm, TensionN, (Here - SwingTethers[t].Pivot).GetSafeNormal());
		}
	};

	for (int32 Sub = 0; Sub < NumSubSteps; Sub++)
	{
		const FVector OldLocation = UpdatedComponent->GetComponentLocation();

		double Corrections[2] = { 0.0, 0.0 };
		const FVector Predicted = KiSwing::PredictSubstep(OldLocation, Velocity, Gravity, Acceleration,
			SwingTethers, NumTethers, Params, SubDt, Corrections);
		CorrectionSum[0] += Corrections[0];
		CorrectionSum[1] += Corrections[1];
		++SubStepsDone;

		const FVector Delta = Predicted - OldLocation;
		FHitResult Hit(1.f);
		SafeMoveUpdatedComponent(Delta, UpdatedComponent->GetComponentQuat(), true, Hit);
		if (Hit.IsValidBlockingHit())
		{
			if (IsValidLandingSpot(UpdatedComponent->GetComponentLocation(), Hit))
			{
				ReportTensions();
				const float RemainingTime = SubDt * (1.f - Hit.Time) + SubDt * (NumSubSteps - Sub - 1);
				SetMovementMode(MOVE_Falling);
				ProcessLanded(Hit, RemainingTime, Iterations);
				return;
			}
			HandleImpact(Hit, SubDt, Delta);
			SlideAlongSurface(Delta, 1.f - Hit.Time, Hit.Normal, Hit, true);
		}
		// Vitesse PBD : ce que la contrainte a retire (composante qui tirait sur la toile) disparait.
		Velocity = (UpdatedComponent->GetComponentLocation() - OldLocation) / SubDt;
	}

	ReportTensions();
	AvoidGroundWhileSwinging(Dt, WebTethers);
}

void UKiCharacterMovement::AvoidGroundWhileSwinging(float Dt, const TArray<FKiWebTether, TInlineAllocator<2>>& Tethers)
{
	if (!bSwingGroundAvoidance || !WebComp.IsValid() || !CharacterOwner || Velocity.Z >= 0.0)
	{
		return;   // seulement en descente : en montee, le sol s'eloigne de toute facon
	}
	AChunckManager* Manager = GetChunkManager();
	if (!Manager)
	{
		return;
	}

	const float HalfHeight = CharacterOwner->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Feet = UpdatedComponent->GetComponentLocation() - FVector(0.0, 0.0, HalfHeight);

	// Verite voxel, pas les meshes : le sol peut ne pas encore etre meshe sous un joueur rapide.
	FVoxelRayHit Hit;
	if (Manager->VoxelRaycast(Feet, FVector::DownVector, SwingGroundClearance, Hit) && Hit.bHit)
	{
		for (const FKiWebTether& Tether : Tethers)
		{
			WebComp->AdjustHeldLength(Tether.Arm, -static_cast<double>(SwingGroundReelSpeed) * Dt, /*bImmediate*/ true);
		}
	}
}

void UKiCharacterMovement::UpdateCharacterStateBeforeMovement(float DeltaSeconds)
{
	Super::UpdateCharacterStateBeforeMovement(DeltaSeconds);

	if (IsFalling() && WebComp.IsValid() && WebComp->GetActiveTethers().Num() > 0)
	{
		SetMovementMode(MOVE_Custom, static_cast<uint8>(EKiMovementMode::Swinging));
	}
}
