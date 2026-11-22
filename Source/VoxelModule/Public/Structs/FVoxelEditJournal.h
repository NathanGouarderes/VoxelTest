#pragma once                                                    // OBLIGATOIRE : une seule inclusion par unite de compilation

#include "CoreMinimal.h"                                        // types de base
#include "Net/Serialization/FastArraySerializer.h"              // FFastArraySerializer
#include "Structs/FChunkEditLayer.h"                            // FVoxelBrushOp
#include "FVoxelEditJournal.generated.h"                        // toujours le dernier include

class AChunckManager;                                           // declaration anticipee : pointeurs OK, appels interdits ici

// Quantification des segments et du rayon : 16 unites par cellule (erreur max 1/32 de cellule).
// UNE seule definition : la decision (serveur) et l'application (partout) doivent utiliser la meme.
inline constexpr int32 VoxelBodyQuant = 16;

USTRUCT()
struct FVoxelEditEntry : public FFastArraySerializerItem        // une ligne du journal
{
	GENERATED_BODY()

	UPROPERTY()
	FVoxelBrushOp Op;                                           // l'operation qui voyage
};

USTRUCT()
struct FVoxelEditJournal : public FFastArraySerializer          // le journal replique
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<FVoxelEditEntry> Items;                              // "Items" partout, nulle part "Item"

	UPROPERTY(NotReplicated)
	TObjectPtr<AChunckManager> LocalChunkManager = nullptr;     // manager local a prevenir

	// DECLARATION seulement : le corps est dans ChunckManager.cpp, qui connait AChunckManager en entier.
	void PostReplicatedAdd(const TArrayView<int32> AddedIndices, int32 FinalSize);

	bool NetDeltaSerialize(FNetDeltaSerializeInfo& DeltaParams)
	{
		// Serializer avec un Z : c'est le nom de la classe moteur.
		return FFastArraySerializer::FastArrayDeltaSerialize<FVoxelEditEntry, FVoxelEditJournal>(Items, DeltaParams, *this);
	}
};

// SANS CE BLOC : aucune erreur de compilation, mais PostReplicatedAdd n'est jamais appele.
template<>
struct TStructOpsTypeTraits<FVoxelEditJournal> : public TStructOpsTypeTraitsBase2<FVoxelEditJournal>
{
	enum { WithNetDeltaSerializer = true };                     // "utilise mon NetDeltaSerialize"
};