#pragma once
#include "CoreMinimal.h"
#include "Net/Serialization/FastArraySerializer.h"              // FFastArraySerializer
#include "FVoxelBodyEditJournal.generated.h"                        // toujours le dernier include

class UVoxelBodyComponent;
USTRUCT()
struct FVoxelBodySegment
{
	GENERATED_BODY()
	UPROPERTY()
	FIntVector A = FIntVector::ZeroValue;
	UPROPERTY()
	FIntVector B = FIntVector::ZeroValue;
	UPROPERTY()
	int32 Slot = 0;
	UPROPERTY()
	int32 Step = 0;
};

USTRUCT()
struct FVoxelBodyEditEntry : public FFastArraySerializerItem
{
	GENERATED_BODY()
	UPROPERTY()
	TArray<FVoxelBodySegment> VoxelBodySegments;
	UPROPERTY()
	int32 HitRadius = 0;
	UPROPERTY()
	int32 EnergyIn = 0;
	UPROPERTY()
	int32 StrikePressure = 0;
	UPROPERTY()
	int32 Seq = 0;
};
USTRUCT()
struct FVoxelBodyEditJournal : public FFastArraySerializer
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<FVoxelBodyEditEntry> Items;                              // les lignes du journal (repliquees)

	UPROPERTY(NotReplicated)
	TObjectPtr<UVoxelBodyComponent> TargetVoxelBody = nullptr; 

	void PostReplicatedAdd(const TArrayView<int32> AddedIndices, int32 FinalSize);

	// Point d'entree de la serialisation delta : le moteur l'appelle a la place de la serialisation normale.
	bool NetDeltaSerialize(FNetDeltaSerializeInfo& DeltaParms)
	{
		// Compare l'etat connu du client a l'etat actuel et n'ecrit que la difference.
		return FFastArraySerializer::FastArrayDeltaSerialize<FVoxelBodyEditEntry, FVoxelBodyEditJournal>(Items, DeltaParms, *this);
	}
};

// Trait : dit au moteur "cette struct fournit son propre NetDeltaSerialize, utilise-le".
// Sans lui, le tableau serait replique en entier a chaque changement.
template<>
struct TStructOpsTypeTraits<FVoxelBodyEditJournal> : public TStructOpsTypeTraitsBase2<FVoxelBodyEditJournal>
{
	enum { WithNetDeltaSerializer = true };                     // active NetDeltaSerialize
};