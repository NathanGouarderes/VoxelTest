#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BeamActor.generated.h"

class UStaticMeshComponent;
class UNiagaraComponent;

UCLASS()
class VOXELTEST_API ABeamActor : public AActor
{
    GENERATED_BODY()

public:

    ABeamActor();

protected:

    virtual void BeginPlay() override;

public:

    virtual void Tick(float DeltaTime) override;

    void InitializeBeam(
        float InExpansionSpeed,
        float InDiameter,
        float InMaxLength
    );

    void StopBeam();
    void UpdateBeamScale();
    bool IsFullyExtended() const;

protected:

    UPROPERTY(VisibleAnywhere, Category = "Beam")
    TObjectPtr<USceneComponent> SceneRoot;

    UPROPERTY(VisibleAnywhere, Category = "Beam")
    TObjectPtr<UStaticMeshComponent> BeamMesh;

    UPROPERTY(VisibleAnywhere, Category = "Beam")
    TObjectPtr<UNiagaraComponent> BeamNiagara;

    // Vitesse d'extension en cm/s
    UPROPERTY(EditDefaultsOnly, Category = "Beam")
    float ExpansionSpeed = 10000.f;

    // Diamètre du rayon en cm
    UPROPERTY(EditDefaultsOnly, Category = "Beam")
    float Diameter = 100.f;

    // Longueur maximale en cm
    UPROPERTY(EditDefaultsOnly, Category = "Beam")
    float MaxLength = 50000.f;

    // Longueur actuelle en cm
    UPROPERTY(VisibleAnywhere, Category = "Beam")
    float CurrentLength = 0.f;

    // Dimensions du mesh utilisé :
    // 100 cm de longueur et 100 cm de diamètre.
    UPROPERTY(EditDefaultsOnly, Category = "Beam")
    float MeshReferenceLength = 100.f;

    UPROPERTY(EditDefaultsOnly, Category = "Beam")
    float MeshReferenceDiameter = 100.f;

    bool bIsExtending = false;
};