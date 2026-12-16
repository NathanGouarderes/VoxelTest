// Fill out your copyright notice in the Description page of Project Settings.

#include "KiWebComponent.h"
#include "KiWebSim.h"
#include "ChunckManager.h"
#include "FVoxelQueryScope.h"
#include "EngineUtils.h"
#include "DebugMacro.h"
#include "DrawDebugHelpers.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Kismet/GameplayStatics.h"
#include "CollisionQueryParams.h"

// =====================================================================
//  Le monde vu par la simulation : poignet, vitesse du porteur, voxels, acteurs.
// =====================================================================
namespace
{
	class FKiWebComponentEnv final : public IKiWebEnvironment
	{
	public:
		FKiWebComponentEnv(const UKiWebComponent& InComp, AChunckManager* InManager, const FVector& InHolderVelocity)
			: Comp(InComp), Manager(InManager), HolderVelocity(InHolderVelocity)
		{
		}

		virtual void DetectContacts(FKiWeb& Web) override
		{
			TRACE_CPUPROFILER_EVENT_SCOPE(KiWeb_DetectContacts);
			for (FKiWebParticle& P : Web.WebParticles)
			{
				P.bHasContact = false;
			}
			if (!Manager)
			{
				return;
			}
			FVoxelQueryScope Query(*Manager);   // verrou ChunckMutex le temps de la toile
			if (!Query.IsValid())
			{
				return;
			}

			for (FKiWebParticle& P : Web.WebParticles)
			{
				if (P.InvMass <= 0.f)
				{
					continue;   // pointe cinematique / epinglee : pas de collision
				}
				const FVoxelSweepHit Hit = Query.Sweep(P.PreviousLocationOfParticle, P.CurrentLocationOfParticle);

				// Zone inconnue (chunk jamais cree, souvent parce que c'est de l'AIR au-dessus du relief) :
				// pas de contact pour CETTE particule, et c'est tout. L'ancien code remettait TOUTE la toile
				// a x_prev, ce qui annulait sa vitesse a chaque pas : les toiles en l'air restaient figees.
				if (Hit.bUnknown || !Hit.bHit)
				{
					continue;
				}

				if (Hit.bStartedInside)
				{
					// x_prev deja dans la roche : le balayage ne sait pas par ou elle est entree.
					FVector ExitPoint, ExitNormal;
					if (Query.FindNearestExit(P.PreviousLocationOfParticle, ExitPoint, ExitNormal))
					{
						P.bHasContact = true;
						P.ContactPoint = ExitPoint;
						P.ContactNormal = ExitNormal;
					}
					continue;
				}
				P.bHasContact = true;
				P.ContactPoint = Hit.Point;
				P.ContactNormal = Hit.Normal;
			}
		}

		virtual bool ResolveEndpoint(const FKiEndpoint& Endpoint, FVector& OutWorld) override
		{
			return Endpoint.ResolveWorld(Comp.GetResolveContext(), OutWorld);
		}

		virtual FVector GetWristLocation(EKiArm Arm) const override
		{
			return Comp.GetWristLocation(Arm);
		}

		virtual FVector GetHolderVelocity() const override
		{
			return HolderVelocity;
		}

	private:
		const UKiWebComponent& Comp;
		AChunckManager* Manager = nullptr;
		FVector HolderVelocity = FVector::ZeroVector;
	};

	/** Un acteur auquel une toile peut s'accrocher : un pion (joueur, creature, PNJ) ou un corps physique. */
	bool IsWebAnchorHit(const FHitResult& Hit, const AActor* Shooter)
	{
		const AActor* HitActor = Hit.GetActor();
		const UPrimitiveComponent* HitComp = Hit.GetComponent();
		if (!HitActor || !HitComp || HitActor == Shooter)
		{
			return false;
		}
		return HitActor->IsA<APawn>() || HitComp->IsSimulatingPhysics(Hit.BoneName);
	}
}

// =====================================================================
//  Cycle de vie
// =====================================================================

UKiWebComponent::UKiWebComponent()
{
	PrimaryComponentTick.bCanEverTick = true;

	// Simulation APRES le CMC et l'animation : le poignet lu ici est celui de CETTE frame,
	// et la tension rapportee par le CMC (ReportPawnTension) est celle de cette frame.
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

void UKiWebComponent::BeginPlay()
{
	Super::BeginPlay();

	Webs.Reset();
	HeldWebIndex[0] = INDEX_NONE;
	HeldWebIndex[1] = INDEX_NONE;
	SimAccumulator = 0.f;

	Owner = GetOwner();
	if (!Owner)
	{
		NathanDebug(TEXT("Owner NULL"));
		return;
	}

	if (ACharacter* Character = Cast<ACharacter>(Owner))
	{
		OwnerMesh = Character->GetMesh();
	}

	// Sockets absents = avertissement, PAS un abandon : GetWristLocation se replie sur le centre de l'acteur.
	if (!OwnerMesh.IsValid())
	{
		NathanDebug(TEXT("Pas de SkeletalMesh : les toiles partiront du centre de l'acteur"));
	}
	else
	{
		if (!OwnerMesh->DoesSocketExist(HandSocketLeft))
		{
			NathanDebug(TEXT("Socket %s absent : toile gauche depuis le centre de l'acteur"), *HandSocketLeft.ToString());
		}
		if (!OwnerMesh->DoesSocketExist(HandSocketRight))
		{
			NathanDebug(TEXT("Socket %s absent : toile droite depuis le centre de l'acteur"), *HandSocketRight.ToString());
		}
	}

	GetChunkManager();
}

FKiWebSimSettings UKiWebComponent::MakeSimSettings() const
{
	FKiWebSimSettings S;
	S.SolverIterations = SolverIterations;
	S.IdleSolverIterations = IdleSolverIterations;
	S.DampingPerSecond = DampingPerSecond;
	S.IdleDampingPerSecond = IdleDampingPerSecond;
	S.AnchoredSlack = AnchoredSlack;
	S.TensionFilterTime = TensionFilterTime;
	S.RecheckSteps = RecheckSteps;
	S.RecheckWakeDistance = RecheckWakeDistance;
	S.WebRadius = WebRadius;
	S.WebFriction = WebFriction;
	S.WebCompliance = WebCompliance;
	S.ReelSpeed = ReelSpeed;
	S.ParticleMassKg = ParticleMassKg;
	S.BreakHoldTime = BreakHoldTime;
	S.SleepSpeed = SleepSpeed;
	S.SleepSteps = SleepSteps;
	S.SleepRecheckInterval = SleepRecheckInterval;
	S.MinWrapDistance = MinWrapDistance;
	return S;
}

void UKiWebComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(KiWeb_Tick);
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (Webs.Num() == 0)
	{
		SimAccumulator = 0.f;
		return;
	}

	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	AChunckManager* Manager = GetChunkManager();
	ResolveCtx.ChunckManager = Manager;
	ResolveCtx.VoxelSize = Manager ? static_cast<double>(Manager->VoxelSize) : 10.0;

	const FKiWebSimSettings Settings = MakeSimSettings();
	const AActor* OwnerActor = Owner ? Owner : GetOwner();
	FKiWebComponentEnv Env(*this, Manager, OwnerActor ? OwnerActor->GetVelocity() : FVector::ZeroVector);

	// Ancres voxel emportees par un cratere : verifiees periodiquement, toiles endormies comprises.
	CheckAnchors(DeltaTime);

	const float Step = FMath::Max(FixedDt, 0.001f);
	const FVector Gravity(0.0, 0.0, World->GetGravityZ() * WebGravityScale);

	// Pas fixe : la raideur de la toile ne depend pas du framerate.
	// DeltaTime borne : un pic de lag ne devient pas un pas geant (explosion).
	SimAccumulator += FMath::Min(DeltaTime, 0.1f);

	int32 StepsDone = 0;
	while (SimAccumulator >= Step && StepsDone < MaxSimStepsPerFrame)
	{
		for (FKiWeb& Web : Webs)
		{
			KiWebSim::StepWeb(Web, Env, Settings, Step, Gravity);
		}
		SimAccumulator -= Step;
		++StepsDone;
	}

	// Budget de pas epuise : on jette le retard au lieu de l'accumuler (spirale de la mort).
	if (StepsDone >= MaxSimStepsPerFrame)
	{
		SimAccumulator = 0.f;
	}

	// Ruptures APRES les pas : couper ajoute une toile au tableau, jamais pendant qu'on le parcourt.
	for (int32 i = Webs.Num() - 1; i >= 0; --i)
	{
		if (Webs[i].bBreakRequested)
		{
			BreakWebAt(i);
		}
	}

	ApplyAnchorReactions();

	// La tension du personnage est rapportee a chaque frame par le CMC : on l'oublie apres usage.
	for (FKiWeb& Web : Webs)
	{
		Web.PawnTensionN = 0.0;
	}

	// Toiles qui ne tiennent plus a rien : elles tombent LooseLifetime secondes, puis disparaissent.
	// Parcours a l'envers : RemoveAt decale les elements SUIVANTS, pas ceux deja visites.
	for (int32 i = Webs.Num() - 1; i >= 0; --i)
	{
		FKiWeb& Web = Webs[i];
		if (Web.WebParticles.Num() == 0)
		{
			RemoveWebAt(i);
			continue;
		}
		Web.FreeTime = Web.IsFree() ? Web.FreeTime + DeltaTime : 0.0;
		if (Web.FreeTime > LooseLifetime)
		{
			RemoveWebAt(i);
		}
	}

#if ENABLE_DRAW_DEBUG
	if (bDrawTrace)
	{
		DrawWebsDebug();
	}
#endif
}

// =====================================================================
//  Poignet
// =====================================================================

bool UKiWebComponent::TryGetHandSocketLocation(EKiArm Arm, FVector& OutLocation) const
{
	if (!OwnerMesh.IsValid())
	{
		return false;
	}
	const FName Socket = (Arm == EKiArm::Left) ? HandSocketLeft : HandSocketRight;
	if (!OwnerMesh->DoesSocketExist(Socket))
	{
		return false;
	}
	OutLocation = OwnerMesh->GetSocketLocation(Socket);
	return true;
}

FVector UKiWebComponent::GetWristLocation(EKiArm Arm) const
{
	FVector Hand;
	if (TryGetHandSocketLocation(Arm, Hand))
	{
		return Hand;
	}
	const AActor* OwnerActor = Owner ? Owner : GetOwner();
	return OwnerActor ? OwnerActor->GetActorLocation() : FVector::ZeroVector;
}

AChunckManager* UKiWebComponent::GetChunkManager()
{
	if (IsValid(ChunkManager))
	{
		return ChunkManager;
	}
	TArray<AActor*> Found;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), AChunckManager::StaticClass(), Found);
	ChunkManager = (Found.Num() > 0) ? Cast<AChunckManager>(Found[0]) : nullptr;
	if (!ChunkManager)
	{
		NathanDebug(TEXT("Aucun AChunckManager trouve dans le monde"));
	}
	return ChunkManager;
}

// =====================================================================
//  Visee
// =====================================================================

bool UKiWebComponent::TraceWebTarget(const FVector& Origin, const FVector& Dir, FKiEndpoint& OutEndpoint, FVector& OutPoint, double& OutDistance)
{
	OutEndpoint = FKiEndpoint();
	OutPoint = Origin + Dir * MaxFireDistance;
	OutDistance = TNumericLimits<double>::Max();
	bool bFound = false;

	// 1) Le terrain : la verite voxel (IsSolidWorld), chargee ou non.
	if (AChunckManager* Manager = GetChunkManager())
	{
		FVoxelRayHit Hit;
		Manager->VoxelRaycast(Origin, Dir, MaxFireDistance, Hit);
		// StartedInsideSolid exclu : main dans la roche = pas d'ancre exploitable.
		if (Hit.bHit && Hit.ExitReason == EVoxelRayHitExit::Hit)
		{
			OutDistance = Hit.DistanceCm;
			OutPoint = Hit.ImpactPointCm;   // sur la surface, pas au centre du voxel
			OutEndpoint.Type = EKiWebBindingType::VoxelField;
			OutEndpoint.GlobalVoxelCoord = Hit.VoxelCoord;
			OutEndpoint.SurfaceNormal = Hit.Normal;
			OutEndpoint.SubVoxelOffset = Hit.ImpactPointCm - FVector(Hit.VoxelCoord) * Manager->VoxelSize;
			OutEndpoint.Location = OutPoint;
			bFound = true;
		}
	}

	// 2) Les acteurs : par TYPE d'objet (Pawn, PhysicsBody), pour ne jamais toucher les meshes de chunks.
	if (UWorld* World = GetWorld())
	{
		const AActor* Shooter = Owner ? Owner : GetOwner();
		FCollisionQueryParams Params(FName(TEXT("KiWebTrace")), /*bTraceComplex*/ false, Shooter);
		if (Shooter)
		{
			TArray<AActor*> Attached;
			Shooter->GetAttachedActors(Attached, /*bResetArray*/ true, /*bRecursivelyIncludeAttachedActors*/ true);
			Params.AddIgnoredActors(Attached);
		}
		FCollisionObjectQueryParams ObjectParams;
		ObjectParams.AddObjectTypesToQuery(ECC_Pawn);
		ObjectParams.AddObjectTypesToQuery(ECC_PhysicsBody);

		FHitResult ActorHit;
		const FVector End = Origin + Dir * MaxFireDistance;
		if (World->LineTraceSingleByObjectType(ActorHit, Origin, End, ObjectParams, Params)
			&& IsWebAnchorHit(ActorHit, Shooter)
			&& ActorHit.Distance < OutDistance)
		{
			UPrimitiveComponent* HitComp = ActorHit.GetComponent();
			OutDistance = ActorHit.Distance;
			OutPoint = ActorHit.ImpactPoint;
			OutEndpoint = FKiEndpoint();
			OutEndpoint.BindToComponent(HitComp, ActorHit.BoneName, OutPoint, HitComp->IsSimulatingPhysics(ActorHit.BoneName));
			bFound = true;
		}
	}
	return bFound;
}

bool UKiWebComponent::FindWebTarget(const FVector& Origin, const FVector& Direction, bool bAllowAimAssist, FKiEndpoint& OutEndpoint, FVector& OutPoint)
{
	double Distance = 0.0;
	if (TraceWebTarget(Origin, Direction, OutEndpoint, OutPoint, Distance))
	{
		return true;
	}
	if (!bAllowAimAssist || !bAimAssist || AimAssistRays <= 0 || AimConeHalfAngle <= 0.f)
	{
		return false;
	}

	// Aide a la visee : AimAssistRays rayons sur le bord d'un cone autour de la visee.
	// Comme dans les Spider-Man, on garde l'ancre la plus HAUTE : c'est elle qui donne le plus beau balancement.
	TRACE_CPUPROFILER_EVENT_SCOPE(KiWeb_AimAssist);
	const FVector Forward = Direction.GetSafeNormal();
	FVector Right = FVector::CrossProduct(Forward, FVector::UpVector);
	if (Right.IsNearlyZero())
	{
		Right = FVector::CrossProduct(Forward, FVector::ForwardVector);   // visee verticale
	}
	Right.Normalize();
	const FVector Up = FVector::CrossProduct(Right, Forward);

	const double ConeRad = FMath::DegreesToRadians(static_cast<double>(AimConeHalfAngle));
	bool bFound = false;
	double BestZ = TNumericLimits<double>::Lowest();
	for (int32 r = 0; r < AimAssistRays; ++r)
	{
		const double Phi = 2.0 * UE_DOUBLE_PI * r / AimAssistRays;
		const FVector Ray = (Forward * FMath::Cos(ConeRad)
			+ (Right * FMath::Cos(Phi) + Up * FMath::Sin(Phi)) * FMath::Sin(ConeRad)).GetSafeNormal();

		FKiEndpoint Candidate;
		FVector Point;
		double CandidateDistance = 0.0;
		if (TraceWebTarget(Origin, Ray, Candidate, Point, CandidateDistance) && Point.Z > BestZ)
		{
			BestZ = Point.Z;
			OutEndpoint = Candidate;
			OutPoint = Point;
			bFound = true;
		}
	}
	if (!bFound)
	{
		OutEndpoint = FKiEndpoint();
		OutPoint = Origin + Forward * MaxFireDistance;
	}
	return bFound;
}

// =====================================================================
//  Commandes
// =====================================================================

bool UKiWebComponent::FireWeb(EKiArm Arm, const FVector& Origin, const FVector& Direction)
{
	if (!Owner)
	{
		Owner = GetOwner();
		if (!Owner)
		{
			return false;
		}
	}

	const FVector Dir = Direction.GetSafeNormal();
	if (Dir.IsNearlyZero())
	{
		NathanDebug(TEXT("FireWeb : direction nulle"));
		return false;
	}

	// Deuxieme clic avec une toile accrochee en main : le bout tenu part se fixer la ou l'on vise.
	const int32 HeldIndex = HeldWebIndex[static_cast<int32>(Arm)];
	if (Webs.IsValidIndex(HeldIndex) && Webs[HeldIndex].IsAttached() && Webs[HeldIndex].IsHeld())
	{
		return LaunchHeldEnd(Arm, Origin, Dir);
	}

	// Un bras ne tient qu'une toile : l'ancienne (ratee, ou encore en vol) est lachee.
	ReleaseWeb(Arm);

	// Plafond : on retire la plus ancienne toile NON tenue.
	if (Webs.Num() >= FMath::Max(3, MaxWebs))
	{
		for (int32 i = 0; i < Webs.Num(); ++i)
		{
			if (!Webs[i].IsHeld())
			{
				RemoveWebAt(i);
				break;
			}
		}
	}

	FKiEndpoint Target;
	FVector TargetPoint;
	FindWebTarget(Origin, Dir, /*bAllowAimAssist*/ true, Target, TargetPoint);

	FKiWeb NewWeb;
	NewWeb.Arm = Arm;
	NewWeb.WebState = EKiWebState::Traveling;
	NewWeb.ParticleRestLength = FMath::Max(5.0, static_cast<double>(ParticleSpacing));
	NewWeb.MaxParticleNumber = FMath::CeilToInt(MaxFireDistance / NewWeb.ParticleRestLength) + 2;
	NewWeb.BreakForceN = WebBreakForceN;
	NewWeb.AnchorCheckTimer = FMath::FRandRange(0.0, static_cast<double>(AnchorCheckInterval));   // etale les verifications

	const FVector Wrist = GetWristLocation(Arm);
	NewWeb.Start.Type = EKiWebBindingType::HandSocket;
	NewWeb.Start.BoneOrSocket = (Arm == EKiArm::Left) ? HandSocketLeft : HandSocketRight;
	NewWeb.Start.Location = Wrist;

	NewWeb.End = Target;   // Type None si rien n'est touche : toile ratee
	NewWeb.End.Location = TargetPoint;

	// La pointe vise la cible DEPUIS LE POIGNET : elle arrive exactement sur TargetPoint.
	const FVector ToTarget = TargetPoint - Wrist;
	const double Distance = ToTarget.Size();
	if (Distance < KINDA_SMALL_NUMBER)
	{
		return false;
	}
	NewWeb.TipVelocity = (ToTarget / Distance) * TipSpeed;

	// Reserve : aucune reallocation pendant le vol.
	NewWeb.WebParticles.Reserve(NewWeb.MaxParticleNumber);

	// Pointe : cinematique (InvMass = 0), les contraintes ne peuvent pas la freiner.
	FKiWebParticle Tip;
	Tip.CurrentLocationOfParticle = Wrist;
	Tip.PreviousLocationOfParticle = Wrist - NewWeb.TipVelocity * FixedDt;
	Tip.InvMass = 0.f;
	NewWeb.WebParticles.Add(Tip);

	const int32 NewIndex = Webs.Add(MoveTemp(NewWeb));
	HeldWebIndex[static_cast<int32>(Arm)] = NewIndex;
	return true;
}

bool UKiWebComponent::LaunchHeldEnd(EKiArm Arm, const FVector& Origin, const FVector& Dir)
{
	const int32 ArmIndex = static_cast<int32>(Arm);
	const int32 Index = HeldWebIndex[ArmIndex];
	if (!Webs.IsValidIndex(Index))
	{
		return false;
	}

	// Visee precise : pas d'aide a la visee pour poser le bout B.
	FKiEndpoint Target;
	FVector TargetPoint;
	FindWebTarget(Origin, Dir, /*bAllowAimAssist*/ false, Target, TargetPoint);

	const FVector Wrist = GetWristLocation(Arm);
	const FVector ToTarget = TargetPoint - Wrist;
	const double Distance = ToTarget.Size();
	if (Distance < 1.0)
	{
		return false;
	}

	FKiWeb& Web = Webs[Index];

	// Un nouveau bout part du poignet : c'est lui qui vole, et la toile se deroule derriere lui.
	FKiWebParticle StartTip;
	Web.StartTipVelocity = (ToTarget / Distance) * TipSpeed;
	StartTip.CurrentLocationOfParticle = Wrist;
	StartTip.PreviousLocationOfParticle = Wrist - Web.StartTipVelocity * FixedDt;
	StartTip.InvMass = 0.f;   // cinematique pendant le vol
	Web.WebParticles.Add(StartTip);

	Web.Start = Target;                  // None si rien n'est vise : le bout retombera
	Web.Start.Location = TargetPoint;
	Web.bStartTraveling = true;
	Web.WristRestLength = 0.0;
	Web.TargetLength = 0.0;
	Web.MaxParticleNumber = FMath::Max(Web.MaxParticleNumber,
		Web.WebParticles.Num() + FMath::CeilToInt(Distance / Web.ParticleRestLength) + 4);
	KiWebSim::WakeWeb(Web);

	HeldWebIndex[ArmIndex] = INDEX_NONE;   // la main est libre pour la toile suivante
	return true;
}

void UKiWebComponent::ReleaseWeb(EKiArm Arm)
{
	const int32 ArmIndex = static_cast<int32>(Arm);
	const int32 Index = HeldWebIndex[ArmIndex];
	HeldWebIndex[ArmIndex] = INDEX_NONE;

	if (!Webs.IsValidIndex(Index))
	{
		return;
	}

	// La toile n'est plus au poignet. Ancree : elle pend. En vol : elle finira son trajet.
	// Ratee : elle tombe LooseLifetime secondes puis disparait (Tick).
	Webs[Index].Start = FKiEndpoint();
	KiWebSim::WakeWeb(Webs[Index]);
}

void UKiWebComponent::ReleaseAll()
{
	ReleaseWeb(EKiArm::Left);
	ReleaseWeb(EKiArm::Right);
}

void UKiWebComponent::RemoveWebAt(int32 Index)
{
	if (!Webs.IsValidIndex(Index))
	{
		return;
	}

	Webs.RemoveAt(Index);

	// RemoveAt decale tout ce qui suit : les index tenus doivent suivre.
	for (int32& Held : HeldWebIndex)
	{
		if (Held == Index)
		{
			Held = INDEX_NONE;
		}
		else if (Held > Index)
		{
			--Held;
		}
	}
}

void UKiWebComponent::AdjustReelTarget(EKiArm Arm, const float Notches)
{
	AdjustHeldLength(Arm, static_cast<double>(Notches) * ReelStepPerNotch, /*bImmediate*/ false);
}

void UKiWebComponent::AdjustHeldLength(EKiArm Arm, double DeltaCm, bool bImmediate)
{
	const int32 WebIndex = HeldWebIndex[static_cast<int32>(Arm)];
	if (!Webs.IsValidIndex(WebIndex))
	{
		return;
	}
	FKiWeb& Web = Webs[WebIndex];
	if (!Web.IsAttached())
	{
		return;
	}

	// Bornes appliquees ICI : on ne peut pas demander l'impossible.
	const double MaxLength = Web.MaxParticleNumber * Web.ParticleRestLength;
	const double OldTarget = Web.TargetLength;
	Web.TargetLength = FMath::Clamp(Web.TargetLength + DeltaCm, Web.MinLength, MaxLength);

	if (bImmediate)
	{
		// Le dernier troncon suit tout de suite ; ReelWebParticles retire les particules en trop au pas suivant.
		Web.WristRestLength += Web.TargetLength - OldTarget;
	}
}

void UKiWebComponent::ReportPawnTension(EKiArm Arm, double TensionN, const FVector& DirectionTowardPawn)
{
	const int32 WebIndex = HeldWebIndex[static_cast<int32>(Arm)];
	if (!Webs.IsValidIndex(WebIndex))
	{
		return;
	}
	FKiWeb& Web = Webs[WebIndex];
	Web.PawnTensionN = FMath::Max(Web.PawnTensionN, TensionN);
	Web.LastTensionDir = DirectionTowardPawn;
}

TArray<FKiWebTether, TInlineAllocator<2>> UKiWebComponent::GetActiveTethers()
{
	TArray<FKiWebTether, TInlineAllocator<2>> Tethers;
	const AActor* OwnerActor = Owner ? Owner : GetOwner();
	if (!OwnerActor)
	{
		return Tethers;
	}
	const FKiWebSimSettings Settings = MakeSimSettings();

	for (int32 ArmIndex = 0; ArmIndex < 2; ArmIndex++)
	{
		const int32 WebIndex = HeldWebIndex[ArmIndex];
		if (!Webs.IsValidIndex(WebIndex))
		{
			continue;
		}
		FVector Pivot;
		double Length = 0.0;
		if (!KiWebSim::ComputeTether(Webs[WebIndex], Settings, Pivot, Length))
		{
			continue;
		}
		FKiWebTether WebTether;
		WebTether.Arm = static_cast<EKiArm>(ArmIndex);
		WebTether.Pivot = Pivot;
		WebTether.MaxDistance = static_cast<float>(Length);
		WebTether.WristOffset = GetWristLocation(WebTether.Arm) - OwnerActor->GetActorLocation();
		Tethers.Add(WebTether);
	}
	return Tethers;
}

// =====================================================================
//  Entretien : ancres, ruptures, reactions
// =====================================================================

void UKiWebComponent::CheckAnchors(float DeltaTime)
{
	for (FKiWeb& Web : Webs)
	{
		Web.AnchorCheckTimer -= DeltaTime;
		if (Web.AnchorCheckTimer > 0.0)
		{
			continue;
		}
		Web.AnchorCheckTimer = AnchorCheckInterval;

		// Seules les ancres VOXEL se verifient ici : un acteur detruit est detecte a chaque pas (ResolveEndpoint).
		if (Web.End.Type == EKiWebBindingType::VoxelField && !Web.End.IsStillValid(ResolveCtx))
		{
			if (Web.IsAttached())
			{
				KiWebSim::DetachEnd(Web);   // le cratere a emporte l'ancre : la toile tombe
			}
			else
			{
				Web.End.Type = EKiWebBindingType::None;   // en vol vers un voxel qui n'existe plus : tir rate
			}
		}
		if (Web.Start.Type == EKiWebBindingType::VoxelField && !Web.Start.IsStillValid(ResolveCtx))
		{
			if (Web.IsStartPinned())
			{
				KiWebSim::DetachStart(Web);
			}
			else
			{
				Web.Start.Type = EKiWebBindingType::None;
			}
		}
	}
}

void UKiWebComponent::BreakWebAt(int32 Index)
{
	if (!Webs.IsValidIndex(Index))
	{
		return;
	}
	FKiWeb& Web = Webs[Index];
	Web.bBreakRequested = false;

	const int32 Segment = KiWebSim::ChooseBreakSegment(Web);
	if (Segment == INDEX_NONE)
	{
		// Toile d'une seule particule : rien a couper, l'ancre lache.
		KiWebSim::DetachEnd(Web);
		return;
	}

	const bool bWasHeld = Web.IsHeld();
	const int32 ArmIndex = static_cast<int32>(Web.Arm);
	const double Tension = Web.LastTensionMag;

	FKiWeb HandPiece;
	KiWebSim::SplitAt(Web, Segment, HandPiece);

	// ATTENTION : Add peut reallouer Webs. La reference Web n'est plus utilisee apres cette ligne.
	const int32 NewIndex = Webs.Add(MoveTemp(HandPiece));
	if (bWasHeld)
	{
		HeldWebIndex[ArmIndex] = NewIndex;   // la main tient maintenant le bout coupe
	}
	NathanDebug(TEXT("Toile rompue : %.0f N, troncon %d"), Tension, Segment);
}

void UKiWebComponent::ApplyAnchorReactions()
{
	if (AnchorReactionScale <= 0.f)
	{
		return;
	}
	for (const FKiWeb& Web : Webs)
	{
		if (!Web.ConstrainsPawn() || Web.PawnTensionN <= 0.0 || !Web.End.IsMovingType() || Web.WebParticles.Num() == 0)
		{
			continue;
		}
		USceneComponent* AnchorComp = Web.End.Component.Get();
		AActor* AnchorActor = AnchorComp ? AnchorComp->GetOwner() : nullptr;
		if (!AnchorActor || AnchorActor == Owner)
		{
			continue;
		}

		// Direction de la toile AU NIVEAU de l'ancre (elle peut s'enrouler sur le decor) : vers la particule suivante.
		const FVector AnchorPos = Web.WebParticles[0].CurrentLocationOfParticle;
		const FVector Next = (Web.WebParticles.Num() > 1)
			? Web.WebParticles[1].CurrentLocationOfParticle
			: GetWristLocation(Web.Arm);
		const FVector Dir = (Next - AnchorPos).GetSafeNormal();

		// Newtons -> kg.cm/s^2 (unite d'Unreal) : x100.
		const FVector Force = Dir * (Web.PawnTensionN * 100.0 * AnchorReactionScale);

		if (ACharacter* AnchorCharacter = Cast<ACharacter>(AnchorActor))
		{
			if (UCharacterMovementComponent* Move = AnchorCharacter->GetCharacterMovement())
			{
				Move->AddForce(Force);   // la creature est tiree vers toi, toi vers elle
			}
		}
		else if (UPrimitiveComponent* Prim = Cast<UPrimitiveComponent>(AnchorComp))
		{
			if (Prim->IsSimulatingPhysics(Web.End.BoneOrSocket))
			{
				Prim->AddForce(Force, Web.End.BoneOrSocket);
			}
		}
	}
}

// =====================================================================
//  Debug
// =====================================================================

void UKiWebComponent::DrawWebsDebug() const
{
#if ENABLE_DRAW_DEBUG
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	int32 NumSleeping = 0;
	for (const FKiWeb& Web : Webs)
	{
		const TArray<FKiWebParticle>& P = Web.WebParticles;
		const int32 Num = P.Num();
		if (Num == 0)
		{
			continue;
		}

		FColor Color = FColor::Red;
		switch (Web.WebState)
		{
		case EKiWebState::Traveling: Color = FColor::Yellow; break;
		case EKiWebState::Attached:  Color = FColor::Cyan;   break;
		case EKiWebState::Loose:     Color = FColor::Orange; break;
		default: break;
		}
		if (Web.bStartTraveling)
		{
			Color = FColor::Yellow;
		}
		if (Web.bSleeping)
		{
			Color = FColor::Blue;
			++NumSleeping;
		}

		double CurrentLength = 0.0;
		for (int32 i = 0; i < Num - 1; ++i)
		{
			DrawDebugLine(World, P[i].CurrentLocationOfParticle, P[i + 1].CurrentLocationOfParticle, Color, false, -1.f, 0, 2.f);
			CurrentLength += FVector::Dist(P[i].CurrentLocationOfParticle, P[i + 1].CurrentLocationOfParticle);
		}

		if (Web.IsHeld())
		{
			const FVector Wrist = GetWristLocation(Web.Arm);
			DrawDebugLine(World, P[Num - 1].CurrentLocationOfParticle, Wrist, Color, false, -1.f, 0, 2.f);
			CurrentLength += FVector::Dist(P[Num - 1].CurrentLocationOfParticle, Wrist);
		}

		DrawDebugPoint(World, P[0].CurrentLocationOfParticle, 10.f, FColor::Red, false, -1.f);

		// Etirement et tension (toiles tenues, apres le vol).
		if (GEngine && Web.IsHeld() && Web.WebState != EKiWebState::Traveling)
		{
			const double RestTotal = (Num - 1) * Web.ParticleRestLength + Web.WristRestLength;
			if (RestTotal > KINDA_SMALL_NUMBER)
			{
				GEngine->AddOnScreenDebugMessage(-1, 0.f, Color,
					FString::Printf(TEXT("Toile %s : %d particules | etirement x%.2f | tension %.0f N / %.0f N"),
						Web.Arm == EKiArm::Left ? TEXT("G") : TEXT("D"), Num, CurrentLength / RestTotal,
						Web.LastTensionMag, Web.BreakForceN));
			}
		}
	}

	if (GEngine && Webs.Num() > 2)
	{
		GEngine->AddOnScreenDebugMessage(-1, 0.f, FColor::White,
			FString::Printf(TEXT("Toiles : %d (%d endormies)"), Webs.Num(), NumSleeping));
	}
#endif
}
