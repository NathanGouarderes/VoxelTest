#include "PNJBase.h"
#include "VoxelAIModule.h"
#include "VoxelAIController.h"
#include "NpcArchetype.h"
#include "VoxelCharacterMovementComponent.h"
#include "Components/UVoxelBodyComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Net/UnrealNetwork.h"

namespace
{
	// Texte lisible du role reseau, pour les logs ("qui parle : serveur ou client ?").
	const TCHAR* NetRoleName(ENetRole Role)
	{
		switch (Role)
		{
		case ROLE_Authority:       return TEXT("Authority");
		case ROLE_AutonomousProxy: return TEXT("AutonomousProxy");
		case ROLE_SimulatedProxy:  return TEXT("SimulatedProxy");
		default:                   return TEXT("None");
		}
	}
}

APNJBase::APNJBase(const FObjectInitializer& ObjectInitializer)
	// Remplace le mouvement standard par le mouvement voxel AVANT sa creation :
	// c'est la seule facon de changer la classe d'un sous-objet herite d'ACharacter.
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UVoxelCharacterMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	// Aucune logique par frame dans l'acteur : 300 acteurs qui tiquent a vide coutent pour rien.
	// Le PNJ marche quand meme : le composant de mouvement et le mesh ont leur PROPRE tick.
	PrimaryActorTick.bCanEverTick = false;

	// Le controleur IA est cree par le moteur, sur le serveur seulement.
	// PlacedInWorldOrSpawned : sinon un PNJ cree par SpawnActor ne serait jamais possede.
	AIControllerClass = AVoxelAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	// Le corps se tourne dans le sens de la marche, pas dans celui du controleur.
	bUseControllerRotationYaw = false;
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->bOrientRotationToMovement = true;
		Move->RotationRate = FRotator(0.0f, 360.0f, 0.0f);
		Move->MaxWalkSpeed = 200.0f;                     // valeur de test ; l'archetype la remplace
	}

	// Memes dimensions que le personnage joueur (ABaseCharacter) et que l'agent de nav "Default".
	GetCapsuleComponent()->InitCapsuleSize(42.0f, 96.0f);
	GetMesh()->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, -96.0f), FRotator(0.0f, -90.0f, 0.0f));

	// Aucun asset en C++ (ni mesh, ni anim, ni corps) : ils viennent de l'archetype ou du Blueprint.
	// Un chemin d'asset ecrit ici casserait au premier renommage.
	VoxelBody = CreateDefaultSubobject<UVoxelBodyComponent>(TEXT("VoxelBody"));
}

void APNJBase::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(APNJBase, Archetype, COND_InitialOnly);
}

bool APNJBase::ApplyArchetype(UNpcArchetype* NewArchetype)
{
	if (!NewArchetype)
	{
		UE_LOG(LogVoxelAI, Error, TEXT("%s : ApplyArchetype(nullptr)"), *GetName());
		return false;
	}
	if (HasActorBegunPlay() && Archetype != NewArchetype)
	{
		// Trop tard : le corps voxel a deja tout lu dans son BeginPlay. L'ordre compte.
		UE_LOG(LogVoxelAI, Error, TEXT("%s : ApplyArchetype(%s) apres BeginPlay, refuse"),
			*GetName(), *GetNameSafe(NewArchetype));
		return false;
	}
	Archetype = NewArchetype;                 // c'est CETTE valeur qui sera repliquee aux clients
	return PushArchetypeToComponents();
}

void APNJBase::OnRep_Archetype()
{
	UE_LOG(LogVoxelAI, Log, TEXT("%s [%s] : OnRep_Archetype (%s), BeginPlay deja passe : %s"),
		*GetName(), NetRoleName(GetLocalRole()), *GetNameSafe(Archetype), HasActorBegunPlay() ? TEXT("oui") : TEXT("non"));
	PushArchetypeToComponents();
}

bool APNJBase::PushArchetypeToComponents()
{
	const UNpcArchetype* A = Archetype;
	if (!A)
	{
		return false;
	}

	// 1) Apparence : mesh et animation, sur le skeletal mesh fourni par ACharacter (pas un second).
	USkeletalMeshComponent* MeshComp = GetMesh();
	if (MeshComp)
	{
		if (A->SkeletalMesh && MeshComp->GetSkeletalMeshAsset() != A->SkeletalMesh)
		{
			MeshComp->SetSkeletalMeshAsset(A->SkeletalMesh);
		}
		if (A->AnimClass && MeshComp->GetAnimClass() != A->AnimClass)
		{
			MeshComp->SetAnimInstanceClass(A->AnimClass);
		}
	}

	// 2) Dimensions : capsule, puis mesh descendu d'une demi-hauteur (pieds au sol), tourne de -90 en lacet.
	GetCapsuleComponent()->SetCapsuleSize(A->CapsuleRadius, A->CapsuleHalfHeight);
	if (MeshComp)
	{
		MeshComp->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, -A->CapsuleHalfHeight), FRotator(0.0f, -90.0f, 0.0f));
	}
	UpdateNavAgent();   // le systeme de nav choisit l'agent (la navmesh) d'apres la capsule

	// 3) Mouvement.
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->MaxWalkSpeed = A->WalkSpeed;
	}

	// 4) Corps voxel : refuse apres son BeginPlay (il le logue lui-meme).
	bool bOk = true;
	if (VoxelBody && A->VoxelBody)
	{
		bOk = VoxelBody->SetBody(A->VoxelBody);
	}
	return bOk;
}

void APNJBase::BeginPlay()
{
	// Log AVANT Super::BeginPlay : Super declenche le BeginPlay du corps voxel, qui logue a son tour.
	// L'ordre attendu chez un client : OnRep_Archetype, puis ce log, puis les logs du corps voxel.
	UE_LOG(LogVoxelAI, Log, TEXT("%s [%s] : BeginPlay, archetype %s, Id sim %u"),
		*GetName(), NetRoleName(GetLocalRole()), *GetNameSafe(Archetype), SimNpcId);
	Super::BeginPlay();
}
