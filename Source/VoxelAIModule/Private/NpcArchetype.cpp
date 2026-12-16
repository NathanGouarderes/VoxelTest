#include "NpcArchetype.h"
#include "Engine/SkeletalMesh.h"
#include "UVoxelBodyAsset.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"

#define LOCTEXT_NAMESPACE "NpcArchetype"

EDataValidationResult UNpcArchetype::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);

	if (!SkeletalMesh)
	{
		Context.AddError(LOCTEXT("NoMesh", "SkeletalMesh n'est pas assigne."));
		Result = EDataValidationResult::Invalid;
	}

	// Pas de corps voxel = PNJ sans voxels : permis (utile pour mesurer le cout d'ACharacter seul).
	if (SkeletalMesh && VoxelBody)
	{
		const USkeleton* MeshSkeleton = SkeletalMesh->GetSkeleton();
		if (MeshSkeleton != VoxelBody->Skeleton)
		{
			Context.AddError(FText::Format(
				LOCTEXT("SkeletonMismatch", "Le mesh utilise le squelette {0}, le corps voxel {1} : ils doivent etre identiques."),
				FText::FromString(GetNameSafe(MeshSkeleton)),
				FText::FromString(GetNameSafe(VoxelBody->Skeleton))));
			Result = EDataValidationResult::Invalid;
		}
	}

	if (Result == EDataValidationResult::NotValidated)
	{
		Result = EDataValidationResult::Valid;
	}
	return Result;
}

#undef LOCTEXT_NAMESPACE
#endif
