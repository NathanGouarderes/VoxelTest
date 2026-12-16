// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FKiWeb.h"
#include "KiWebSim.h"
#include "KiWebComponent.generated.h"

class AChunckManager;
class USkeletalMeshComponent;

UCLASS(ClassGroup = (Ki), meta = (BlueprintSpawnableComponent))
class VOXELTEST_API UKiWebComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UKiWebComponent();

protected:
	virtual void BeginPlay() override;

public:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/**
	 * Clic de tir. Origin = position de la CAMERA, Direction = direction de visee.
	 * - main vide : une toile part du poignet vers ce qui est vise (terrain, joueur, creature) ;
	 * - main qui tient une toile accrochee : le bout tenu quitte la main et va se fixer la ou l'on vise.
	 */
	bool FireWeb(EKiArm Arm, const FVector& Origin, const FVector& Direction);

	/** Detache la toile tenue par ce bras. Elle reste dans le monde si elle est ancree. */
	void ReleaseWeb(EKiArm Arm);
	void ReleaseAll();

	/** true si le socket de main existe ; sinon OutLocation n'est pas modifie. */
	bool TryGetHandSocketLocation(EKiArm Arm, FVector& OutLocation) const;

	/** Socket de main si disponible, sinon centre de l'acteur. */
	FVector GetWristLocation(EKiArm Arm) const;

	AChunckManager* GetChunkManager();
	TArray<FKiWebTether, TInlineAllocator<2>> GetActiveTethers();

	/** Molette : Notches > 0 = derouler. */
	void AdjustReelTarget(EKiArm Arm, const float Notches);

	/**
	 * Change la longueur cible de la toile tenue de DeltaCm (negatif = raccourcir).
	 * bImmediate : le dernier troncon change tout de suite (evitement du sol), sans attendre ReelSpeed.
	 */
	void AdjustHeldLength(EKiArm Arm, double DeltaCm, bool bImmediate);

	/** Le CMC rapporte la tension que le personnage impose a la toile de ce bras (Newtons), une fois par frame. */
	void ReportPawnTension(EKiArm Arm, double TensionN, const FVector& DirectionTowardPawn);

	/** Accès direct pour le CMC — pas de copie. */
	FORCEINLINE TArray<FKiWeb>& GetAllWebs() { return Webs; }
	FORCEINLINE const FKiResolveContext& GetResolveContext() const { return ResolveCtx; }
	FORCEINLINE int32 GetHeldWebIndex(EKiArm Arm) const { return HeldWebIndex[static_cast<int32>(Arm)]; }

	// --- Tir -----------------------------------------------------------------
	UPROPERTY(EditAnywhere, Category = "Ki|Web") float MaxFireDistance = 6000.f;
	UPROPERTY(EditAnywhere, Category = "Ki|Web") float AimConeHalfAngle = 12.f;
	UPROPERTY(EditAnywhere, Category = "Ki|Web") FName HandSocketLeft = TEXT("hand_l");
	UPROPERTY(EditAnywhere, Category = "Ki|Web") FName HandSocketRight = TEXT("hand_r");
	UPROPERTY(EditAnywhere, Category = "Ki|Web") TEnumAsByte<ECollisionChannel> WebTraceChanel = ECC_Visibility; // inutilise : les acteurs sont cherches par type d'objet (Pawn, PhysicsBody)
	UPROPERTY(EditAnywhere, Category = "Ki|Web", meta = (ClampMin = "100")) float TipSpeed = 6000.f;
	UPROPERTY(EditAnywhere, Category = "Ki|Web", meta = (ClampMin = "3")) int32 MaxWebs = 300;

	/** Rien sous le viseur : on cherche une ancre dans un cone autour (en preferant les points hauts). */
	UPROPERTY(EditAnywhere, Category = "Ki|Web|Visee") bool bAimAssist = true;
	/** Rayons de l'aide a la visee. Chaque rayon coute ~1 ms (VoxelRaycast sur 60 m) : seulement si le tir direct rate. */
	UPROPERTY(EditAnywhere, Category = "Ki|Web|Visee", meta = (ClampMin = "0", ClampMax = "16")) int32 AimAssistRays = 6;

	// --- Resistance ------------------------------------------------------------
	/** Tension de rupture, en Newtons. 100 kg pendus = 2 450 N (gravite x2,5) ; balancement rapide ~15 000 N. */
	UPROPERTY(EditAnywhere, Category = "Ki|Web|Resistance", meta = (ClampMin = "1")) float WebBreakForceN = 40000.f;
	UPROPERTY(EditAnywhere, Category = "Ki|Web|Resistance", meta = (ClampMin = "0")) float BreakHoldTime = 0.05f;
	/** Lissage de la tension (s) : le pic d'une frame quand la toile rattrape le personnage ne la casse pas. */
	UPROPERTY(EditAnywhere, Category = "Ki|Web|Resistance", meta = (ClampMin = "0.001")) float TensionFilterTime = 0.15f;
	/** Part de la tension renvoyee a l'acteur ancre (joueur, creature) : il est tire vers toi. */
	UPROPERTY(EditAnywhere, Category = "Ki|Web|Resistance", meta = (ClampMin = "0")) float AnchorReactionScale = 1.f;
	/** Periode de verification des ancres voxel (un cratere peut les emporter). */
	UPROPERTY(EditAnywhere, Category = "Ki|Web|Resistance", meta = (ClampMin = "0.02")) float AnchorCheckInterval = 0.25f;
	/** Une toile qui ne tient plus a rien tombe pendant ce temps, puis disparait. */
	UPROPERTY(EditAnywhere, Category = "Ki|Web|Resistance", meta = (ClampMin = "0")) float LooseLifetime = 1.f;

	// --- Simulation ------------------------------------------------------------
	UPROPERTY(EditAnywhere, Category = "Ki|Web|Simulation", meta = (ClampMin = "5")) float ParticleSpacing = 30.f;
	UPROPERTY(EditAnywhere, Category = "Ki|Web|Simulation", meta = (ClampMin = "0.001")) float FixedDt = 1.f / 120.f;
	UPROPERTY(EditAnywhere, Category = "Ki|Web|Simulation", meta = (ClampMin = "1")) int32 MaxSimStepsPerFrame = 8;
	UPROPERTY(EditAnywhere, Category = "Ki|Web|Simulation", meta = (ClampMin = "1")) int32 SolverIterations = 10;
	/** Iterations des toiles non tenues (pieges, toiles qui pendent) : elles sont nombreuses. */
	UPROPERTY(EditAnywhere, Category = "Ki|Web|Simulation", meta = (ClampMin = "1")) int32 IdleSolverIterations = 4;
	UPROPERTY(EditAnywhere, Category = "Ki|Web|Simulation", meta = (ClampMin = "0", ClampMax = "1")) float Damping = 0.99f;   // inutilise (remplace par DampingPerSecond)
	UPROPERTY(EditAnywhere, Category = "Ki|Web|Simulation") float WebGravityScale = 1.f;
	UPROPERTY(EditAnywhere, Category = "Ki|Web|Simulation", meta = (ClampMin = "0.1")) float WebRadius = 2.f;
	UPROPERTY(EditAnywhere, Category = "Ki|Web|Simulation", meta = (ClampMin = "0", ClampMax = "1")) float WebFriction = 0.5f;
	UPROPERTY(EditAnywhere, Category = "Ki|Web|Simulation", meta = (ClampMin = "0")) float WebCompliance = 0.f;
	UPROPERTY(EditAnywhere, Category = "Ki|Web|Simulation", meta = (ClampMin = "0")) double DampingPerSecond = 0.5;
	/** Amortissement des toiles NON tenues (pieges, toiles qui pendent) : elles se calment, puis s'endorment. */
	UPROPERTY(EditAnywhere, Category = "Ki|Web|Simulation", meta = (ClampMin = "0", ClampMax = "1")) double IdleDampingPerSecond = 0.3;
	/** Toile A -> B : longueur = distance A-B x (1 + AnchoredSlack). 0 = parfaitement tendue. */
	UPROPERTY(EditAnywhere, Category = "Ki|Web|Simulation", meta = (ClampMin = "0")) float AnchoredSlack = 0.02f;
	UPROPERTY(EditAnywhere, Category = "Ki|Web|Simulation", meta = (ClampMin = "0.0001")) float ParticleMassKg = 0.02f;
	/** Contact plus proche du poignet que ca : ne devient pas le pivot du balancement. */
	UPROPERTY(EditAnywhere, Category = "Ki|Web|Simulation", meta = (ClampMin = "0")) float MinWrapDistance = 200.f;

	// --- Sommeil (centaines de toiles) -----------------------------------------
	UPROPERTY(EditAnywhere, Category = "Ki|Web|Sommeil", meta = (ClampMin = "0")) float SleepSpeed = 10.f;   // cm/s
	UPROPERTY(EditAnywhere, Category = "Ki|Web|Sommeil", meta = (ClampMin = "1")) int32 SleepSteps = 60;
	UPROPERTY(EditAnywhere, Category = "Ki|Web|Sommeil", meta = (ClampMin = "0.05")) float SleepRecheckInterval = 1.5f;
	UPROPERTY(EditAnywhere, Category = "Ki|Web|Sommeil", meta = (ClampMin = "1")) int32 RecheckSteps = 12;
	UPROPERTY(EditAnywhere, Category = "Ki|Web|Sommeil", meta = (ClampMin = "0")) float RecheckWakeDistance = 2.f;   // cm

	UPROPERTY(EditAnywhere, Category = "Ki|Web|Reel", meta = (ClampMin = "0")) float ReelSpeed = 300.f;        // cm/s
	UPROPERTY(EditAnywhere, Category = "Ki|Web|Reel", meta = (ClampMin = "0")) float ReelStepPerNotch = 50.f;

	// --- Debug -----------------------------------------------------------------
	UPROPERTY(EditAnywhere, Category = "Ki|Web|Debug") bool bDrawTrace = true;

	UPROPERTY(Transient) TWeakObjectPtr<USkeletalMeshComponent> OwnerMesh;

protected:
	/** Le bout tenu quitte la main et va se fixer la ou l'on vise : toile de A vers B. */
	bool LaunchHeldEnd(EKiArm Arm, const FVector& Origin, const FVector& Direction);

	/**
	 * Cherche ce que la toile touche : voxel, ou acteur (joueur, creature, corps physique) s'il est plus pres.
	 * OutPoint est toujours rempli (portee max si rien n'est touche). false = rien d'accrochable.
	 */
	bool FindWebTarget(const FVector& Origin, const FVector& Direction, bool bAllowAimAssist, FKiEndpoint& OutEndpoint, FVector& OutPoint);
	bool TraceWebTarget(const FVector& Origin, const FVector& Direction, FKiEndpoint& OutEndpoint, FVector& OutPoint, double& OutDistance);

	FKiWebSimSettings MakeSimSettings() const;
	void CheckAnchors(float DeltaTime);
	void BreakWebAt(int32 Index);
	void ApplyAnchorReactions();
	void DrawWebsDebug() const;
	void RemoveWebAt(int32 Index);

	UPROPERTY()
	AActor* Owner = nullptr;

	// Toutes les toiles existantes (tenues, pieges, pendantes). Etat runtime : jamais serialise.
	UPROPERTY(Transient)
	TArray<FKiWeb> Webs;

	UPROPERTY(Transient)
	TObjectPtr<AChunckManager> ChunkManager;

	FKiResolveContext ResolveCtx;
	int32 ValidityFrameCounter = 0;

	// Index dans Webs de la toile tenue par chaque bras (EKiArm -> 0/1). INDEX_NONE = main vide.
	// Un INDEX, jamais une reference : un Add dans Webs peut reallouer le tableau.
	int32 HeldWebIndex[2] = { INDEX_NONE, INDEX_NONE };

	float SimAccumulator = 0.f;
};
