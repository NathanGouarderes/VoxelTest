#pragma once

#include "CoreMinimal.h"
#include "Net/Serialization/FastArraySerializer.h"
#include "Settlement/SettlementTypes.h"
#include "SettlementJournal.generated.h"

class AChunckManager;
struct FSettlementEditArray;

UENUM()
enum class ESettlementEditOp : uint8
{
	AddBuilding,
	RemoveBuilding,
	UpdateBuilding   // TOUJOURS a la fin : les valeurs deja repliquees ne doivent pas changer
};

// Une modification des agglomerations apres la generation (PNJ, joueurs, sorts de restauration...).
USTRUCT()
struct VOXELMODULE_API FSettlementEditEntry : public FFastArraySerializerItem
{
	GENERATED_BODY()

	UPROPERTY() int32 Seq = 0;
	UPROPERTY() ESettlementEditOp Op = ESettlementEditOp::AddBuilding;
	UPROPERTY() FBuildingDesc Building;
	UPROPERTY() int32 BuildingId = 0;

	void PostReplicatedAdd(const FSettlementEditArray& InArraySerializer);
};

USTRUCT()
struct VOXELMODULE_API FSettlementEditArray : public FFastArraySerializer
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<FSettlementEditEntry> Items;

	AChunckManager* Owner = nullptr;   // pas d'UPROPERTY : jamais replique

	bool NetDeltaSerialize(FNetDeltaSerializeInfo& DeltaParms)
	{
		return FFastArraySerializer::FastArrayDeltaSerialize<FSettlementEditEntry, FSettlementEditArray>(Items, DeltaParms, *this);
	}
};

template<>
struct TStructOpsTypeTraits<FSettlementEditArray> : public TStructOpsTypeTraitsBase2<FSettlementEditArray>
{
	enum { WithNetDeltaSerializer = true };
};
