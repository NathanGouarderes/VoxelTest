// Fill out your copyright notice in the Description page of Project Settings.

#include "BaseCharacter.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "KiCharacterMovement.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputComponent.h"
#include "Kismet/GameplayStatics.h"
#include "EnhancedInputSubsystems.h"
#include "../VoxelModule/Public/DebugMacro.h"
#include "InputActionValue.h"
#include "../VoxelHydroModule/Public/UWaterCanonComponent.h"
#include "EngineUtils.h"
#include "ChunckManager.h"

// Sets default values
ABaseCharacter::ABaseCharacter(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer.SetDefaultSubobjectClass<UKiCharacterMovement>(
	ACharacter::CharacterMovementComponentName))
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.f);
	GetMesh()->SetRelativeLocationAndRotation(FVector(0, 0, -96), FRotator(0, -90, 0));
	bUseControllerRotationYaw = true;
	GetCharacterMovement()->bOrientRotationToMovement = false;
	GetCharacterMovement()->RotationRate = FRotator(0.f, 500.f, 0.f);

	WebComponent = CreateDefaultSubobject<UKiWebComponent>(TEXT("KiWebComponent"));
	MeleeComponent = CreateDefaultSubobject<UMeleeComponent>(TEXT("MeleeComponent"));
	VoxelBodyComponent = CreateDefaultSubobject<UVoxelBodyComponent>(TEXT("VoxelBodyComponent"));
	KiComponent = CreateDefaultSubobject<UKiComponent>(TEXT("KiComponent"));
	WaterCanonComponent = CreateDefaultSubobject<UWaterCanonComponent>(TEXT("WaterCanonComponent"));
}

// Called when the game starts or when spawned
void ABaseCharacter::BeginPlay()
{
	Super::BeginPlay();
	GetCharacterMovement()->JumpZVelocity = 1500;
	GetCharacterMovement()->AirControl = 1;
	GetCharacterMovement()->GravityScale = 2.5;
	GetCharacterMovement()->Velocity *= 2;
	GetCharacterMovement()->MaxWalkSpeed = 1000;

	const APlayerController* PC = Cast<APlayerController>(Controller);
	if (!PC)
	{
		UE_LOG(LogTemp, Error, TEXT("ABaseCharacter::BeginPlay() --> Pas de PlayerController"));
		return;
	}

	auto* SubSystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer());
	if (!SubSystem || !DefaultMappingContext || !KiWebMappingContext || !MeleeMappingContext || !MagicMappingContext || !KiMappingContext)
	{
		UE_LOG(LogTemp, Error, TEXT("ABaseCharacter::BeginPlay() --> Subsystem ou IMC manquant"));
		return;
	}

	SubSystem->AddMappingContext(DefaultMappingContext, 0);
	SubSystem->AddMappingContext(KiWebMappingContext, 0);
	SubSystem->AddMappingContext(MeleeMappingContext, 1);
	SubSystem->AddMappingContext(MagicMappingContext, 1);
	SubSystem->AddMappingContext(KiMappingContext, 1);


}

// Called every frame
void ABaseCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	// Les toiles sont simulees et dessinees par UKiWebComponent : rien a faire ici.
}

AChunckManager* ABaseCharacter::GetChunkManager()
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

UKiCharacterMovement* ABaseCharacter::GetKiMovement() const
{
	return CastChecked<UKiCharacterMovement>(GetCharacterMovement());
}

// Called to bind functionality to input
void ABaseCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!EIC) { UE_LOG(LogTemp, Error, TEXT(" ABaseCharacter::SetupPlayerInputComponent --> InputComponent pas Enhanced")); return; }

	if (MoveAction) EIC->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ABaseCharacter::Move);
	if (LookAction) EIC->BindAction(LookAction, ETriggerEvent::Triggered, this, &ABaseCharacter::Look);
	if (JumpAction)
	{
		// Started : saute, ou lache la toile pendant un balancement.
		EIC->BindAction(JumpAction, ETriggerEvent::Started, this, &ABaseCharacter::OnJumpPressed);
		EIC->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("ABaseCharacter::SetupPlayerInputComponent --> JumpAction non assignee dans le Blueprint"));
	}
	if (MeleeComponent)
	{
		EIC->BindAction(PunchRightArmAction, ETriggerEvent::Started, MeleeComponent.Get(), &UMeleeComponent::PunchRight);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("ABaseCharacter::SetupPlayerInputComponent --> PunchRightArmAction ou  MeleeComponent non assignee dans le Blueprint"));
	}
	if (WaterCanonComponent)
	{
		EIC->BindAction(WaterCanonAction, ETriggerEvent::Started, this, &ABaseCharacter::OnWaterCanonPressed);
		EIC->BindAction(WaterCanonAction, ETriggerEvent::Completed, this, &ABaseCharacter::OnWaterCanonReleased);
		EIC->BindAction(WaterCanonAction, ETriggerEvent::Canceled, this, &ABaseCharacter::OnWaterCanonReleased);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("ABaseCharacter::SetupPlayerInputComponent --> WaterCanonComponent ou  MeleeComponent non assignee dans le Blueprint"));
	}

	if (KiComponent)
	{
		EIC->BindAction(ChargeKiActionAction, ETriggerEvent::Started, this, &ABaseCharacter::OnChargeKi);
		EIC->BindAction(ChargeKiActionAction, ETriggerEvent::Completed, this, &ABaseCharacter::OnReleaseChargeKi);
		EIC->BindAction(ChargeKiActionAction, ETriggerEvent::Canceled, this, &ABaseCharacter::OnReleaseChargeKi);
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("ABaseCharacter::SetupPlayerInputComponent --> WaterCanonComponent ou  MeleeComponent non assignee dans le Blueprint"));
	}

	// Clic = tirer. Deuxieme clic avec une toile accrochee = le bout tenu part la ou l'on vise (toile A -> B).
	// On ne lie PLUS Completed / Canceled : relacher le bouton ne lache pas la toile (c'est Espace qui lache).
	if (FireKiWebLeftArmAction)
	{
		EIC->BindAction(FireKiWebLeftArmAction, ETriggerEvent::Started, this, &ABaseCharacter::OnFireKiWebLeft);
	}
	if (FireKiWebRightArmAction)
	{
		EIC->BindAction(FireKiWebRightArmAction, ETriggerEvent::Started, this, &ABaseCharacter::OnFireKiWebRight);
	}
	if (ReelAction)
	{
		EIC->BindAction(ReelAction, ETriggerEvent::Triggered, this, &ABaseCharacter::OnReel);
	}
}

void ABaseCharacter::OnFireKiWeb(EKiArm Arm)
{
	if (!WebComponent || !Controller)
	{
		return;
	}

	FVector ViewLoc;
	FRotator ViewRot;
	Controller->GetPlayerViewPoint(ViewLoc, ViewRot);
	const FVector AimDir = ViewRot.Vector();   // deja normalise

	// La VISEE part de la camera : le point touche est celui sous le reticule.
	// La toile, elle, part toujours du poignet (FireWeb place le bout tenu sur la main).
	if (!WebComponent->FireWeb(Arm, ViewLoc, AimDir))
	{
		NathanDebug(TEXT("Tir de toile %d impossible"), static_cast<int32>(Arm));
	}
}

void ABaseCharacter::OnReleaseKiWeb(EKiArm Arm)
{
	if (WebComponent)
	{
		WebComponent->ReleaseWeb(Arm);
	}
}

void ABaseCharacter::OnJumpPressed()
{
	UKiCharacterMovement* KiMove = GetKiMovement();
	if (KiMove && KiMove->IsSwinging())
	{
		// Lacher en plein balancement : impulsion vers l'avant et vers le haut, les toiles restent accrochees.
		KiMove->ReleaseSwing();
		return;
	}
	Jump();
}

void ABaseCharacter::Move(const FInputActionValue& Value)
{
	if (!Controller) return;

	const FVector2D Axis = Value.Get<FVector2D>();
	const FRotator YawOnly(0.f, Controller->GetControlRotation().Yaw, 0.f);

	AddMovementInput(YawOnly.RotateVector(FVector::ForwardVector), Axis.Y);
	AddMovementInput(YawOnly.RotateVector(FVector::RightVector), Axis.X);
}

void ABaseCharacter::Look(const FInputActionValue& Value)
{
	const FVector Axis = Value.Get<FVector>();
	AddControllerYawInput(Axis.X);
	AddControllerPitchInput(Axis.Y);
}

UEnhancedInputLocalPlayerSubsystem* ABaseCharacter::GetInputSubsystem() const
{
	const APlayerController* PC = Cast<APlayerController>(Controller);
	return PC ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()) : nullptr;
}

void ABaseCharacter::SetKiWebSkillActive(bool bActive)
{
	if (bIsKiWebSkillActive == bActive || !KiWebMappingContext)
	{
		return;
	}

	bIsKiWebSkillActive = bActive;
	if (auto* Subsystem = GetInputSubsystem())
	{
		if (bActive)
		{
			Subsystem->AddMappingContext(KiWebMappingContext, 1);
		}
		else
		{
			Subsystem->RemoveMappingContext(KiWebMappingContext);
		}
	}

	if (!bActive && WebComponent)
	{
		WebComponent->ReleaseAll();
	}
}

void ABaseCharacter::OnFireKiWebLeft()
{
	OnFireKiWeb(EKiArm::Left);
}

void ABaseCharacter::OnFireKiWebRight()
{
	OnFireKiWeb(EKiArm::Right);
}

void ABaseCharacter::OnReleaseKiWebLeft()
{
	OnReleaseKiWeb(EKiArm::Left);
}

void ABaseCharacter::OnReleaseKiWebRight()
{
	OnReleaseKiWeb(EKiArm::Right);
}
void ABaseCharacter::OnPunch()
{
	MeleeComponent->PunchRight();
}

void ABaseCharacter::OnChargeKi()
{
	KiComponent->StartChargingKi();
}

void ABaseCharacter::OnReleaseChargeKi()
{
	KiComponent->StopChargingKi();
}


void ABaseCharacter::OnReel(const FInputActionValue& Value)
{
	if (!WebComponent)
	{
		return;
	}

	const float Notches = Value.Get<float>();   // +1 / -1 par cran
	NathanDebug(TEXT("Notche = %f"), Notches);
	if (FMath::IsNearlyZero(Notches))
	{
		return;
	}

	// Pour l'instant, la molette pilote les deux bras.
	// AdjustReelTarget ignore d'elle-meme un bras vide ou une toile non accrochee.
	WebComponent->AdjustReelTarget(EKiArm::Left, Notches);
	WebComponent->AdjustReelTarget(EKiArm::Right, Notches);
}


FVector ABaseCharacter::GetCenterEyesLooking() const
{
	FVector  OutLocation;
	FRotator OutRotation;
	GetActorEyesViewPoint(OutLocation, OutRotation);
	return OutLocation + OutRotation.Vector() * 2000.0f;
}

void ABaseCharacter::CarveSphere(float Radius)
{
	CarveSphereServer(Radius);
}

void ABaseCharacter::CarveSphereServer_Implementation(float Radius)
{
	if (Radius > 200)
	{
		return;
	}
	const FVector Target = GetCenterEyesLooking();
	TArray<AActor*> Found;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), AChunckManager::StaticClass(), Found);
	if (Found.Num() == 0)
	{
		UE_LOG(LogTemp, Error, TEXT("CarveSphere : aucun ChunckManager trouve"));
		return;
	}

	if (AChunckManager* Manager = Cast<AChunckManager>(Found[0]))
	{
		Manager->CarveSphereAt(Target, Radius);
	}
}

bool ABaseCharacter::CarveSphereServer_Validate(float Radius)
{
	if (Radius > 0 && Radius <= 200)
	{
		return true;
	}
	else
	{
		return false;
	}
}

void ABaseCharacter::TreeDebugScatter(float Radius)
{
	TArray<AActor*> Found;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), AChunckManager::StaticClass(), Found);
	if (Found.Num() == 0)
	{
		UE_LOG(LogTemp, Error, TEXT("TreeDebugScatter : aucun ChunckManager trouve"));
		return;
	}
	if (AChunckManager* Manager = Cast<AChunckManager>(Found[0]))
	{
		Manager->TreeDebugScatter(Radius);
	}
}

void ABaseCharacter::MeshTrees(float RadiusMeters)
{
	TArray<AActor*> Found;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), AChunckManager::StaticClass(), Found);
	if (Found.Num() == 0) return;
	Cast<AChunckManager>(Found[0])->MeshTrees(RadiusMeters);
}

void ABaseCharacter::CallMeasureCaveSlope(float RadiusMeters)
{
	TArray<AActor*> Found;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), AChunckManager::StaticClass(), Found);
	if (Found.Num() == 0)
	{
		UE_LOG(LogTemp, Error, TEXT("ABaseCharacter::CallMeasureCaveSlope(float RadiusMeters) : aucun ChunckManager trouve"));
		return;
	}
	if (AChunckManager* Manager = Cast<AChunckManager>(Found[0]))
	{
		Manager->MeasureCaveSlope(RadiusMeters);
	}
}


void ABaseCharacter::GotoPeak()
{
	TArray<AActor*> Found;
	UGameplayStatics::GetAllActorsOfClass(GetWorld(), AChunckManager::StaticClass(), Found);
	if (Found.Num() > 0)
	{
		Cast<AChunckManager>(Found[0])->GotoPeak();
	}
}

void ABaseCharacter::OnWaterCanonPressed()
{
	if (WaterCanonComponent) { WaterCanonComponent->RequestStartFiring(); }
}

void ABaseCharacter::OnWaterCanonReleased()
{
	if (WaterCanonComponent) { WaterCanonComponent->RequestStopFiring(); }
}

void ABaseCharacter::SettlementDebug(float RadiusMeters)
{
	for (TActorIterator<AChunckManager> It(GetWorld()); It; ++It)
	{
		It->SettlementDebug(RadiusMeters);
		return;
	}
}

void ABaseCharacter::SettlementGoto(int32 SiteIndex)
{
	for (TActorIterator<AChunckManager> It(GetWorld()); It; ++It)
	{
		It->SettlementGoto(SiteIndex);
		return;
	}
}