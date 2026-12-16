#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "NpcArchetype.generated.h"

class USkeletalMesh;
class UAnimInstance;
class UVoxelBodyAsset;

/**
 * ARCHETYPE DE PNJ : tout ce qui differe d'un type de PNJ a l'autre, sous forme de DONNEE.
 *
 * Pourquoi pas une sous-classe par type (AHumanoidPNJ, AGoblinPNJ...) ?
 * Un humain et un gobelin executent le meme code : seuls leurs assets et reglages changent.
 * Donc UN Blueprint de PNJ, et autant d'assets d'archetype que de types.
 * Le serveur choisit l'archetype au moment de creer le pawn (UNpcSpawnSubsystem),
 * puis le replique aux clients (APNJBase::Archetype).
 *
 * Creer un archetype : Content Browser > clic droit > Miscellaneous > Data Asset > NpcArchetype.
 * References directes pour l'instant : charger l'archetype charge aussi son mesh et son corps.
 * Avec des dizaines de types, il faudra passer a des references souples (Asset Manager).
 */
UCLASS(BlueprintType)
class VOXELAIMODULE_API UNpcArchetype : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Le skeletal mesh affiche (et dont les os portent le corps voxel). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Apparence")
	TObjectPtr<USkeletalMesh> SkeletalMesh;

	/** Le Blueprint d'animation du mesh. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Apparence")
	TSubclassOf<UAnimInstance> AnimClass;

	/** Le corps voxel. Son squelette doit etre EXACTEMENT celui du mesh (verifie a l'enregistrement). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Apparence")
	TObjectPtr<UVoxelBodyAsset> VoxelBody;

	/** Rayon de la capsule, en cm. Doit correspondre a un agent de navigation declare (Project Settings). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Corps", meta = (ClampMin = "1.0"))
	float CapsuleRadius = 42.0f;

	/** Demi-hauteur de la capsule, en cm. Le mesh est descendu d'autant pour avoir les pieds au sol. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Corps", meta = (ClampMin = "1.0"))
	float CapsuleHalfHeight = 96.0f;

	/** Vitesse de marche, en cm/s (140 = 1,4 m/s, un pas humain). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Mouvement", meta = (ClampMin = "0.0"))
	float WalkSpeed = 200.0f;

#if WITH_EDITOR
	/** Refuse a l'enregistrement un archetype dont le mesh et le corps voxel n'ont pas le meme squelette.
	 *  C'est la condition qui faisait echouer UVoxelBodyComponent::ResolveSkeletalTarget en jeu. */
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
