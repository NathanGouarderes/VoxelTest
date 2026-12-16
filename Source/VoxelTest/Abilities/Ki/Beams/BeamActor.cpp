#include "BeamActor.h"

#include "Components/StaticMeshComponent.h"
#include "NiagaraComponent.h"

ABeamActor::ABeamActor()
{
    PrimaryActorTick.bCanEverTick = true;

    SceneRoot = CreateDefaultSubobject<USceneComponent>(
        TEXT("SceneRoot")
    );

    SetRootComponent(SceneRoot);

    BeamMesh = CreateDefaultSubobject<UStaticMeshComponent>(
        TEXT("BeamMesh")
    );

    BeamMesh->SetupAttachment(SceneRoot);

    // Le rayon ne gère pas lui-même les collisions.
    // Elles seront gérées par ton système de gameplay.
    BeamMesh->SetCollisionEnabled(
        ECollisionEnabled::NoCollision
    );

    BeamNiagara = CreateDefaultSubobject<UNiagaraComponent>(
        TEXT("BeamNiagara")
    );

    BeamNiagara->SetupAttachment(SceneRoot);
}

void ABeamActor::BeginPlay()
{
    Super::BeginPlay();
}

void ABeamActor::InitializeBeam(
    float InExpansionSpeed,
    float InDiameter,
    float InMaxLength
)
{
    ExpansionSpeed = InExpansionSpeed;
    Diameter = InDiameter;
    MaxLength = InMaxLength;

    CurrentLength = 0.f;

    bIsExtending = true;

    // Active le Tick uniquement pendant l'extension.
    SetActorTickEnabled(true);

    UpdateBeamScale();
}

void ABeamActor::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    if (!bIsExtending)
        return;

    // Extension proportionnelle au temps.
    CurrentLength += ExpansionSpeed * DeltaTime;

    // Empêche de dépasser la longueur maximale.
    CurrentLength = FMath::Min(CurrentLength, MaxLength);

    UpdateBeamScale();

    if (CurrentLength >= MaxLength)
    {
        bIsExtending = false;
        SetActorTickEnabled(false);
    }
}

void ABeamActor::UpdateBeamScale()
{
    const float LengthScale =
        CurrentLength / MeshReferenceLength;

    const float DiameterScale =
        Diameter / MeshReferenceDiameter;

    BeamMesh->SetRelativeScale3D(
        FVector(
            LengthScale,
            DiameterScale,
            DiameterScale
        )
    );
}

void ABeamActor::StopBeam()
{
    bIsExtending = false;
    SetActorTickEnabled(false);
}

bool ABeamActor::IsFullyExtended() const
{
    return CurrentLength >= MaxLength;
}
