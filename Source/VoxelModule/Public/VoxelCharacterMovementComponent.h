#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "ChunckManager.h"   // FVoxelColumnCache
#include "VoxelCharacterMovementComponent.generated.h"

/**
 * Mouvement de personnage qui marche sur les DONNEES du terrain quand la physique n'a pas encore de mesh.
 *
 * Probleme resolu : la collision n'existe que la ou un mesh LOD0 est construit. Un joueur sur un serveur
 * a la peine, un PNJ loin des joueurs, une chute plus rapide que le streaming : pas de mesh -> pas de sol.
 * Ici, quand (et SEULEMENT quand) la physique ne trouve rien sous les pieds, on demande le sol au manager
 * (generateur + pinceaux + editions) :
 *  - FindFloor   : sol de repli -> on peut MARCHER et sauter sans mesh ;
 *  - PhysFalling : atterrissage, y compris si la chute a traverse la surface pendant la frame ;
 *  - garde-fou   : personnage enfonce dans la roche -> remonte a la premiere case d'air.
 * Pose sur un vrai mesh : rien ne change, cout nul.
 *
 * Joueurs : UKiCharacterMovement en herite. PNJ : dans le constructeur du personnage,
 *   Super(ObjectInitializer.SetDefaultSubobjectClass<UVoxelCharacterMovementComponent>(ACharacter::CharacterMovementComponentName))
 * Limite assumee : sans mesh, pas de MURS (une falaise est franchie d'un coup, comme avec l'ancien garde-fou).
 */
UCLASS(ClassGroup = (Voxel), meta = (BlueprintSpawnableComponent))
class VOXELMODULE_API UVoxelCharacterMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	virtual void FindFloor(const FVector& CapsuleLocation, FFindFloorResult& OutFloorResult, bool bCanUseCachedLocation,
		const FHitResult* DownwardSweepResult = nullptr) const override;
	virtual void PerformMovement(float DeltaTime) override;

	AChunckManager* GetChunkManager() const;

	/** Personnage enfonce dans la roche : remonte a la premiere case d'air au-dessus. */
	void ApplyVoxelGroundGuard();

	/** Vrai si le personnage marche sur le sol de repli (aucun mesh dessous). */
	UFUNCTION(BlueprintPure, Category = "Voxel|Sol")
	bool IsOnVoxelFloor() const;

	/** Coupe tout le sol analytique (comportement Unreal d'origine). */
	UPROPERTY(EditAnywhere, Category = "Voxel|Sol")
	bool bUseVoxelGround = true;

	/** Remontee maximale du garde-fou, en voxels (64 = 6,4 m : la valeur de l'ancien garde-fou). */
	UPROPERTY(EditAnywhere, Category = "Voxel|Sol", meta = (ClampMin = "1"))
	int32 MaxGroundRecoveryVoxels = 64;

	/** Si l'on est enfonce plus profond (frame tres longue, chute tres rapide) : seconde recherche, rare. */
	UPROPERTY(EditAnywhere, Category = "Voxel|Sol", meta = (ClampMin = "1"))
	int32 DeepGroundRecoveryVoxels = 4096;

	/** Apres un echec de la recherche profonde, delai (s) avant de la retenter : pas 4096 voxels par frame. */
	UPROPERTY(EditAnywhere, Category = "Voxel|Sol", meta = (ClampMin = "0.0"))
	float DeepGroundRetryInterval = 0.5f;

protected:
	virtual void PhysFalling(float deltaTime, int32 Iterations) override;

	/** Sol dans la colonne de la capsule, entre (pieds - MaxDownCm) et (pieds + MaxUpCm). */
	bool FindVoxelFloorNear(const FVector& CapsuleLocation, float MaxUpCm, float MaxDownCm, float& OutGroundZCm) const;

	/** Impact synthetique "sol plat sous la capsule" : ce que la physique aurait renvoye avec un mesh. */
	void MakeVoxelFloorHit(const FVector& CapsuleLocation, float GroundZCm, FHitResult& OutHit) const;

	float GetCapsuleHalfHeight() const;

	mutable TWeakObjectPtr<AChunckManager> ChunkManager;   // faible : pas de reference GC
	mutable FVoxelColumnCache ColumnCache;                 // bruit 2D recalcule seulement si on change de colonne
	int32 DeepRecoveryFailures = 0;
	double NextDeepRecoveryTime = 0.0;   // temps monde avant lequel la recherche profonde n'est pas retentee
};
