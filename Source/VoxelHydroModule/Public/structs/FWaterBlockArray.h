#pragma once

#include "CoreMinimal.h"
#include "Net/Serialization/FastArraySerializer.h"
#include "FWaterBlockArray.generated.h"

class AWaterTileActor;
struct FWaterBlockArray;

// Un bloc de 16 x 16 cellules : surface en mm relative a RefVoxZ.
// Tableau VIDE = bloc entierement sec (economise 512 octets par bloc sec).
USTRUCT()
struct FWaterBlockItem : public FFastArraySerializerItem
{
	GENERATED_BODY()

	UPROPERTY()
	int32 BlockIndex = 0;

	UPROPERTY()
	TArray<int16> SurfaceMm;

	void PostReplicatedAdd(const FWaterBlockArray& InArraySerializer);
	void PostReplicatedChange(const FWaterBlockArray& InArraySerializer);
};

USTRUCT()
struct FWaterBlockArray : public FFastArraySerializer
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<FWaterBlockItem> Items;

	// Pas d'UPROPERTY : jamais replique, rempli par l'acteur proprietaire.
	AWaterTileActor* Owner = nullptr;

	bool NetDeltaSerialize(FNetDeltaSerializeInfo& DeltaParms)
	{
		return FFastArraySerializer::FastArrayDeltaSerialize<FWaterBlockItem, FWaterBlockArray>(Items, DeltaParms, *this);
	}
};

// Obligatoire : sans ce trait, le tableau est replique comme un tableau normal (pas de delta).
template<>
struct TStructOpsTypeTraits<FWaterBlockArray> : public TStructOpsTypeTraitsBase2<FWaterBlockArray>
{
	enum { WithNetDeltaSerializer = true };
};