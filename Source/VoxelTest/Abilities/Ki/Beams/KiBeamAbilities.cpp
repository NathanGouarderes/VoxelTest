// Fill out your copyright notice in the Description page of Project Settings.


#include "../../VoxelTest/Abilities/Ki/Beams/KiBeamAbilities.h"
#include "GameFramework/Character.h"
#include "Components/SkeletalMeshComponent.h"
// Sets default values for this component's properties
UKiBeamAbilities::UKiBeamAbilities()
{
	// Set this component to be initialized when the game starts, and to be ticked every frame.  You can turn these features
	// off to improve performance if you don't need them.
	PrimaryComponentTick.bCanEverTick = true;

	// ...
}


// Called when the game starts
void UKiBeamAbilities::BeginPlay()
{
	Super::BeginPlay();

	// ...
	
}


// Called every frame
void UKiBeamAbilities::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// ...
}

void UKiBeamAbilities::FireBeam()
{
    if (ActiveBeam || !BeamClass)
        return;

    ACharacter* Character = Cast<ACharacter>(GetOwner());

    if (!Character)
        return;

    USkeletalMeshComponent* CharacterMesh =
        Character->GetMesh();

    if (!CharacterMesh)
        return;

    if (!CharacterMesh->DoesSocketExist(HandSocketName))
        return;

    // Récupération de la position et rotation du socket.
    const FTransform SocketTransform =
        CharacterMesh->GetSocketTransform(HandSocketName);

    // Spawn du rayon.
    FActorSpawnParameters SpawnParams;

    SpawnParams.Owner = Character;
    SpawnParams.Instigator = Character;

    ActiveBeam = GetWorld()->SpawnActor<ABeamActor>(
        BeamClass,
        SocketTransform,
        SpawnParams
    );

    if (!ActiveBeam)
        return;

    // Attachement à la main.
    ActiveBeam->AttachToComponent(
        CharacterMesh,
        FAttachmentTransformRules::SnapToTargetNotIncludingScale,
        HandSocketName
    );

    // Initialisation.
    ActiveBeam->InitializeBeam(
        ExpansionSpeed,
        Diameter,
        50000.f
    );
}

void UKiBeamAbilities::StopBeam()
{
    if (!ActiveBeam)
        return;

    ActiveBeam->Destroy();
    ActiveBeam = nullptr;
}


