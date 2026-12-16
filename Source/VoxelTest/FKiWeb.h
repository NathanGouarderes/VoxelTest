#pragma once
#include "CoreMinimal.h"
#include "ChunckManager.h"
#include "FKiWeb.generated.h"

class USceneComponent;

UENUM(BlueprintType)
enum class EKiWebBindingType : uint8
{
    None,
    VoxelField,      // ancre dans le champ voxel : survit aux transitions LOD
    SceneComponent,  // os de squelette, plateforme mobile, dragon, joueur, creature
    PhysicsBody,     // corps simule (arbre deracine, morceau de facade)
    HandSocket       // main du porteur
};

UENUM(BlueprintType)
enum class EKiArm : uint8 { Left, Right };

UENUM(BlueprintType)
enum class EKiWebState : uint8
{
    Inactive,
    Traveling,   // la pointe (index 0) vole, la toile se deroule depuis le poignet
    Attached,    // la pointe est epinglee sur son ancre
    Brocke,      // garde pour compatibilite (non utilise : une toile rompue devient deux toiles)
    Loose        // la pointe n'est accrochee a rien : elle est libre et retombe
};

struct FKiResolveContext
{
    AChunckManager* ChunckManager = nullptr;
    double VoxelSize = 10.0;
    uint32 FieldSerial = 0;
};

USTRUCT()
struct FKiEndpoint
{
    GENERATED_BODY()

    UPROPERTY()
    EKiWebBindingType Type = EKiWebBindingType::None;
    FIntVector GlobalVoxelCoord = FIntVector::ZeroValue;
    FVector    SubVoxelOffset = FVector::ZeroVector;
    FVector    SurfaceNormal = FVector::UpVector;
    FVector Location = FVector::ZeroVector;         // derniere position monde connue (cible pendant le vol)
    UPROPERTY() TWeakObjectPtr<USceneComponent> Component;
    UPROPERTY() FName BoneOrSocket = NAME_None;
    FVector LocalOffset = FVector::ZeroVector;      // dans l'espace de l'os (ou du composant)

    uint32 ValiditySerial = 0;

    /** Position monde actuelle de l'ancre. false = ancre perdue (acteur detruit, type sans position). */
    bool ResolveWorld(const FKiResolveContext& Ctx, FVector& OutWorld) const;

    /** false = l'ancre n'existe plus (voxel detruit par un cratere, composant detruit). */
    bool IsStillValid(const FKiResolveContext& Ctx) const;

    /** Accroche ce bout a un composant (ou a l'un de ses os) au point monde WorldPoint. */
    void BindToComponent(USceneComponent* InComponent, FName InBone, const FVector& WorldPoint, bool bPhysicsBody);

    FORCEINLINE bool IsPinnedType() const
    {
        return Type == EKiWebBindingType::VoxelField || Type == EKiWebBindingType::SceneComponent || Type == EKiWebBindingType::PhysicsBody;
    }
    FORCEINLINE bool IsMovingType() const
    {
        return Type == EKiWebBindingType::SceneComponent || Type == EKiWebBindingType::PhysicsBody;
    }
};

struct FKiWebParticle
{
    FVector PreviousLocationOfParticle = FVector::ZeroVector;
    FVector CurrentLocationOfParticle = FVector::ZeroVector;
    float InvMass = 1.0f;   // 0 = epinglee / cinematique (rien ne la deplace)

    bool bHasContact = false;
    FVector ContactPoint = FVector::ZeroVector;
    FVector ContactNormal = FVector::UpVector;

    FVector SleepLocation = FVector::ZeroVector;   // position au moment de l'endormissement
};

struct FKiWebTether
{
    FVector Pivot = FVector::ZeroVector;        // point ou la toile quitte le decor (ancre, ou arete ou elle s'enroule)
    FVector WristOffset = FVector::ZeroVector;
    float MaxDistance = 600000.0f;              // longueur de toile entre Pivot et le poignet
    EKiArm Arm = EKiArm::Left;
};

USTRUCT()
struct FKiWeb
{
    GENERATED_BODY()

    UPROPERTY() FKiEndpoint Start;   // cote poignet (dernier index)
    UPROPERTY() FKiEndpoint End;     // cote ancre (index 0 ; Location = cible de la pointe)

    double RestLength = 0;
    double MinLength = 120;
    FVector LastTensionDir = FVector::ZeroVector;
    double LastTensionMag = 0;       // tension mesuree au dernier pas, en Newtons

    // L0 capture au tir : modifier ParticleSpacing en jeu ne deforme pas les toiles existantes.
    double ParticleRestLength = 30.0;

    // Longueur du dernier troncon (derniere particule -> poignet).
    double WristRestLength = 0.0;

    // Longueur cible quand on deroule ou rembobine la toile.
    double TargetLength = 0.0;

    // Vitesse de la pointe pendant le vol (cm/s).
    FVector TipVelocity = FVector::ZeroVector;

    int32 MaxParticleNumber = 500;
    TArray<FKiWebParticle> WebParticles;   // index 0 = pointe (End), dernier = cote poignet (Start)

    EKiArm Arm = EKiArm::Left;
    EKiWebState WebState = EKiWebState::Inactive;
    double TravelAlpha = 0;
    TArray<double> SegmentLambdas;

    // ---- Toile de A vers B : le bout tenu part se fixer ailleurs ----
    bool bStartTraveling = false;               // le bout cote poignet vole vers Start.Location
    FVector StartTipVelocity = FVector::ZeroVector;

    // ---- Resistance ----
    double BreakForceN = 40000.0;   // capture au tir : un personnage plus fort pourra tisser plus solide
    double PawnTensionN = 0.0;      // rapportee par le CMC pendant le balancement (remise a 0 chaque frame)
    double FilteredTensionN = 0.0;  // tension lissee : c'est elle qui decide de la rupture
    double OverloadTime = 0.0;      // temps passe au-dessus de BreakForceN
    bool bBreakRequested = false;

    // ---- Sommeil : une toile immobile ne coute (presque) rien ----
    bool bSleeping = false;
    int32 CalmSteps = 0;
    double SleepRecheckTimer = 0.0;
    int32 RecheckStepsLeft = 0;     // > 0 : pas de controle en cours (la toile dormait)

    // ---- Entretien ----
    double AnchorCheckTimer = 0.0;  // verification periodique des ancres voxel (cratere)
    double FreeTime = 0.0;          // temps passe sans aucune attache (supprimee au-dela d'une duree)

    FORCEINLINE bool IsAttached() const { return WebState == EKiWebState::Attached; }
    FORCEINLINE bool IsHeld() const { return Start.Type == EKiWebBindingType::HandSocket; }
    FORCEINLINE bool ConstrainsPawn() const { return IsAttached() && IsHeld(); }
    FORCEINLINE bool IsStartPinned() const { return !bStartTraveling && Start.IsPinnedType(); }
    FORCEINLINE bool IsDoublyAnchored() const { return IsAttached() && IsStartPinned(); }
    /** Ni tenue, ni accrochee, ni en vol : elle tombe, et finira supprimee. */
    FORCEINLINE bool IsFree() const
    {
        return !IsHeld() && !IsAttached() && !IsStartPinned() && !bStartTraveling && WebState != EKiWebState::Traveling;
    }
};
