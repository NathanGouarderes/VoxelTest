#pragma once
#include "CoreMinimal.h"
#include "Math/IntVector.h"
#include "../FVoxelDataStructure.h"
#include "FChunkEditLayer.generated.h"


UENUM()
enum class EVoxelBrushType : int8
{
	Sphere,
	Cone,
	Laser,
	Patch,    // [Effondrement] resultat en voxels (FVoxelPatch) ; CenterVoxel et RadiusVoxels = sphere englobante
};

struct FVoxelPatch;

USTRUCT()
struct FVoxelBrushOp
{
	GENERATED_BODY()
	UPROPERTY()
	EVoxelBrushType Type = EVoxelBrushType::Sphere;
	UPROPERTY()
	FIntVector CenterVoxel = FIntVector::ZeroValue;
	UPROPERTY()
	int32 RadiusVoxels = 0;
	UPROPERTY()
	int8 MaterialId = 0;
	UPROPERTY()
	int32 Seq = 0;
	// [Effondrement] Type == Patch : de quoi refaire le calcul chez un client, et la somme attendue.
	UPROPERTY()
	int32 PatchFrom = 0;
	UPROPERTY()
	int32 PatchTo = 0;
	UPROPERTY()
	int32 PatchPart = 0;
	UPROPERTY()
	int32 PatchVersion = 0;
	UPROPERTY()
	uint32 PatchCheck = 0;
	TSharedPtr<const FVoxelPatch, ESPMode::ThreadSafe> Patch;   // jamais replique : recalcule, ou envoye en cas d'ecart
};

USTRUCT()
struct FChunkEditLayer
{
	GENERATED_BODY()
	TMap<int32, FVoxelDataStructure> Edits; // la clef est l'index local du voxel édité (de 0 à 127)
	UPROPERTY()
	uint32 Revision = 0;
	UPROPERTY()
	TArray<FVoxelBrushOp> BrushOps;
};