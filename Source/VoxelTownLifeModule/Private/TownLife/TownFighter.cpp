#include "TownLife/TownFighter.h"

#include "VoxelTownLifeModule.h"
#include "TownLife/TownCharacterSet.h"
#include "TownLife/TownCrowd.h"
#include "TownLife/TownLifeSubsystem.h"
#include "Components/UVoxelBodyComponent.h"
#include "UVoxelBodyAsset.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr float CapsuleRadiusCm = 30.f;
	const FLinearColor SkinColor(0.80f, 0.60f, 0.45f);

	// Os qui restent couleur peau ; tous les autres prennent la couleur du metier.
	bool IsSkinBone(const FString& Bone)
	{
		static const TCHAR* Parts[] = { TEXT("head"), TEXT("neck"), TEXT("hand"), TEXT("thumb"), TEXT("index"),
			TEXT("middle"), TEXT("ring"), TEXT("pinky") };
		for (const TCHAR* Part : Parts)
		{
			if (Bone.Contains(Part)) return true;
		}
		return false;
	}
}

ATownFighter::ATownFighter()
{
	bReplicates = true;
	AutoPossessAI = EAutoPossessAI::Disabled;   // pas de cerveau : il reste sur place (le combat viendra ensuite)
	GetCapsuleComponent()->InitCapsuleSize(CapsuleRadiusCm, 85.f);

	VoxelBody = CreateDefaultSubobject<UVoxelBodyComponent>(TEXT("CorpsVoxel"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	VoxelBody->MeshCube = Cube.Object;
}

void ATownFighter::InitResident(const FTownResident& Resident)
{
	ResidentSeed = Resident.Seed;
	TradeIndex = (uint8)Resident.Trade;
	bFemale = Resident.bFemale;
	HeightCm = Resident.HeightCm;
	GetCapsuleComponent()->InitCapsuleSize(CapsuleRadiusCm, HeightCm * 0.5f);
}

void ATownFighter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ATownFighter, ResidentSeed, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ATownFighter, TradeIndex, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ATownFighter, bFemale, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ATownFighter, HeightCm, COND_InitialOnly);
}

void ATownFighter::BeginPlay()
{
	ApplyLook();   // AVANT Super : c'est Super::BeginPlay qui lance le BeginPlay du corps voxel
	Super::BeginPlay();
	PaintCubesAndHideMesh();   // APRES : les cubes existent

	if (UTownLifeSubsystem* Sub = UTownLifeSubsystem::Get(GetWorld()))
	{
		Sub->ClaimResident(ResidentSeed);
	}
}

void ATownFighter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UTownLifeSubsystem* Sub = UTownLifeSubsystem::Get(GetWorld()))
	{
		Sub->ReleaseResident(ResidentSeed);   // il retourne dans la foule
	}
	Super::EndPlay(EndPlayReason);
}

void ATownFighter::ApplyLook()
{
	const UTownCharacterSet* Set = UTownCharacterSet::LoadDefault();
	if (!Set)
	{
		UE_LOG(LogTownLife, Error, TEXT("VIE DES VILLES | habitant : DA_TownCharacters introuvable"));
		return;
	}
	const FTownBodyLook& Look = bFemale ? Set->Female : Set->Male;
	ClothMaterial = Set->ClothMaterial;

	const float HalfHeight = HeightCm * 0.5f;
	GetCapsuleComponent()->SetCapsuleSize(CapsuleRadiusCm, HalfHeight);

	USkeletalMeshComponent* Body = GetMesh();
	Body->SetSkeletalMeshAsset(Look.Mesh);
	float Scale = 1.f;
	if (Look.Mesh)
	{
		const FBoxSphereBounds Bounds = Look.Mesh->GetBounds();
		Scale = HeightCm / FMath::Max((float)(Bounds.Origin.Z + Bounds.BoxExtent.Z), 1.f);
	}
	// Pieds du maillage au bas de la capsule, regard du maillage aligne sur celui de l'acteur.
	Body->SetRelativeTransform(FTransform(FRotator(0.f, Set->MeshYaw, 0.f), FVector(0.f, 0.f, -HalfHeight), FVector(Scale)));
	Body->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	if (Look.Idle) Body->PlayAnimation(Look.Idle, /*bLooping*/ true);

	// Le point cle du corps voxel (voir l'en-tete) : sur le serveur aussi, le coup de poing lit la position des os.
	Body->bEnableUpdateRateOptimizations = false;
	SetRefreshBonesWhenHidden(true);

	if (!Look.VoxelBody)
	{
		UE_LOG(LogTownLife, Error, TEXT("VIE DES VILLES | habitant : pas de corps voxel pour ce sexe dans DA_TownCharacters"));
		return;
	}
	VoxelBody->SetBody(Look.VoxelBody);
}

void ATownFighter::PaintCubesAndHideMesh()
{
	TInlineComponentArray<UInstancedStaticMeshComponent*> Cubes(this);
	// Aucun cube (serveur dedie, ou corps voxel en echec, deja signale) : le maillage reste visible.
	if (Cubes.Num() == 0) return;

	UMaterialInstanceDynamic* Cloth = nullptr;
	UMaterialInstanceDynamic* Skin = nullptr;
	if (ClothMaterial)
	{
		Cloth = UMaterialInstanceDynamic::Create(ClothMaterial, this);
		Cloth->SetVectorParameterValue(TEXT("Color"), ATownCrowdActor::GetTradeColor((ETownTrade)TradeIndex));
		Skin = UMaterialInstanceDynamic::Create(ClothMaterial, this);
		Skin->SetVectorParameterValue(TEXT("Color"), SkinColor);
	}
	for (UInstancedStaticMeshComponent* Cube : Cubes)
	{
		if (!Cloth) break;
		// Chaque ISM du corps voxel est attache a son os : son « socket » donne le nom de l'os.
		Cube->SetMaterial(0, IsSkinBone(Cube->GetAttachSocketName().ToString()) ? Skin : Cloth);
	}
	// false : ne pas cacher les enfants, c'est-a-dire les cubes attaches aux os.
	GetMesh()->SetVisibility(false, /*bPropagateToChildren*/ false);
}

int32 ATownFighter::CountCubes() const
{
	TInlineComponentArray<UInstancedStaticMeshComponent*> Cubes(this);
	int32 Total = 0;
	for (const UInstancedStaticMeshComponent* Cube : Cubes) Total += Cube->GetInstanceCount();
	return Total;
}

void ATownFighter::SetRefreshBonesWhenHidden(bool bRefresh)
{
	// AlwaysTickPose est la valeur posee par ACharacter : le temps de l'animation avance, mais les os ne sont
	// recalcules que si le maillage a ete rendu recemment. Un maillage cache n'est jamais rendu.
	GetMesh()->VisibilityBasedAnimTickOption = bRefresh
		? EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones
		: EVisibilityBasedAnimTickOption::AlwaysTickPose;
}
