#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "Sim/SimInteriorView.h"
#include "TownLife/TownInterior.h"
#include "NpcInside.generated.h"

class APlayerController;
class ATownFighter;
class STextBlock;
class UNpcLandSubsystem;

USTRUCT()
struct FNpcInsideRep
{
	GENERATED_BODY()

	UPROPERTY() uint32 Npc = 0;
	UPROPERTY() uint32 Look = 0;
	UPROPERTY() uint16 HeightCm = 170;
	UPROPERTY() uint8 Sex = 0;
	UPROPERTY() uint8 Posture = 0;
	UPROPERTY() uint8 Wounds = 0;
	UPROPERTY() uint8 Weak = 0;
};

USTRUCT()
struct FNpcRoomRep
{
	GENERATED_BODY()

	UPROPERTY() int32 Building = 0;
	UPROPERTY() uint8 Kind = 0;
	UPROPERTY() uint8 Type = 0;
	UPROPERTY() uint8 Decor = 0;                             // phase 11E : EPowerSource, pour le lieu sacre
	UPROPERTY() TArray<FNpcInsideRep> People;
};

/** PNJ, phase 9D : ce qu'UN joueur a le droit de voir dans les batiments. Il n'existe que chez lui et sur le serveur.
 *  Un batiment a plus de 60 m n'y est pas : un client triche ne peut pas savoir qui s'y trouve. */
UCLASS(NotPlaceable, Transient)
class VOXELAIMODULE_API ANpcInsideActor : public AActor
{
	GENERATED_BODY()

public:
	ANpcInsideActor();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual bool IsNetRelevantFor(const AActor* RealViewer, const AActor* ViewTarget, const FVector& SrcLocation) const override;
	void SetRooms(const TArray<FTownRoomView>& In);          // serveur

	UPROPERTY(ReplicatedUsing = OnRep_Rooms) TArray<FNpcRoomRep> Rooms;

private:
	UFUNCTION() void OnRep_Rooms();
	void Publish();
};

/**
 * Qui est dans quel batiment, pour chaque joueur. PNJ, phase 9D.
 *
 *   VoxelAI.Interiors                 personnages affiches, temps, batiments envoyes
 *   VoxelAI.Interiors aller taverne   (ou prevot, maison) : y emmene le premier joueur, pour regarder
 *   VoxelAI.Interiors cachot n        enferme n adultes trente jours, pour regarder
 *   TownLife.HardScenes montre|suggere|masque
 *   TownLife.VoxelWounds 1            un seul blesse a la fois en corps voxel (tres cher : 25 a 70 ms par image)
 */
UCLASS()
class VOXELAIMODULE_API UNpcInsideSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UNpcInsideSubsystem* Get(const UWorld* World);
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual void Deinitialize() override;

	/** Le batiment du plan ou vit ce lieu simule. INDEX_NONE : aucun. */
	int32 BuildingOf(FLocationId Place) const;
	/** Serveur : la place de cet habitant, s'il est dans un batiment aux places connues. */
	bool SpotOf(UNpcLandSubsystem& Land, FNpcId Npc, FVector& OutFeetCm) const;
	FString Describe() const;
	bool GoTo(const FString& What);

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	struct FViewer { TWeakObjectPtr<APlayerController> PC; TWeakObjectPtr<ANpcInsideActor> Actor; };
	TArray<FViewer> Viewers;
	TMap<uint32, int32> Buildings;                          // FLocationId -> FBuildingDesc::Id
	const void* BuiltFor = nullptr;                          // le plan de cette table
	int32 BuiltPlaces = 0;
	double NextTick = 0.0;
	double WorstMs = 0.0;
	TWeakObjectPtr<ATownFighter> Wounded;                    // TownLife.VoxelWounds
	uint32 WoundedNpc = 0;
	uint8 WoundedMask = 0;
	double WoundedAt = 0.0;
	bool bCarved = false;
	TSharedPtr<STextBlock> HiddenText;

	void MapBuildings(UNpcLandSubsystem& Land);
	void TickServer(UNpcLandSubsystem& Land);
	void TickWounded(const TArray<FTownRoomView>& Rooms);
	void TickScreen();
};
