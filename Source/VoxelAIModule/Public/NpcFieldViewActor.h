#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Sim/SimFieldView.h"
#include "Sim/SimTalkView.h"
#include "NpcFieldViewActor.generated.h"

// =====================================================================
//  PNJ, phase 5 : la vue des champs du village simule (SimFieldView.h), envoyee aux clients.
//
//  Le serveur la remplit (UNpcLandSubsystem) quand elle change : une sole change d'etape, une seance commence ou finit,
//  un nouveau jour fait pousser le ble. Environ une fois toutes les trois minutes de jeu reel, et seulement ce qui a
//  change part sur le reseau (le moteur compare chaque element des tableaux).
//  Chaque machine, serveur compris s'il a un ecran, la donne a la vie des villes, qui dessine champs et paysans.
//  Toujours pertinent : un joueur qui arrive de loin trouve la vue deja la, a jour, et voit le sillon exact.
//
//  Les structures ci-dessous sont le miroir exact de celles de la simulation (le reseau ne connait que les USTRUCT).
// =====================================================================
USTRUCT()
struct FNpcFieldSoleRep
{
	GENERATED_BODY()

	UPROPERTY() int64 Since = 0;
	UPROPERTY() uint32 Base = 0;
	UPROPERTY() uint16 Growth = 0;
	UPROPERTY() uint8 Step = 0;
	UPROPERTY() uint8 Before = 0;
	UPROPERTY() uint8 After = 0;
	UPROPERTY() uint8 Crop = 0;
};

USTRUCT()
struct FNpcFieldParcelRep
{
	GENERATED_BODY()

	UPROPERTY() uint32 Place = 0;
	UPROPERTY() int32 CellX = 0;
	UPROPERTY() int32 CellY = 0;
	UPROPERTY() uint8 SizeX = 0;
	UPROPERTY() uint8 SizeY = 0;
	UPROPERTY() uint8 Flags = 0;
	UPROPERTY() FNpcFieldSoleRep Soles[3];                    // FFarmRules::NumSoles (verifie dans le .cpp)
};

USTRUCT()
struct FNpcFieldWorkerRep
{
	GENERATED_BODY()

	UPROPERTY() int64 Arrive = 0;
	UPROPERTY() int64 End = 0;
	UPROPERTY() uint32 Npc = 0;
	UPROPERTY() uint32 Place = 0;
	UPROPERTY() uint32 Look = 0;
	UPROPERTY() int32 Rate = 0;
	UPROPERTY() uint8 Step = 0;
	UPROPERTY() uint8 Sole = 0;
	UPROPERTY() uint8 Sex = 0;
	UPROPERTY() uint16 HeightCm = 0;
};

// Phase 8D : deux habitants qui se parlent (SimTalkView.h). AUCUN texte : il ne part qu'a ceux qui entendent (ANpcEarActor).
USTRUCT()
struct FNpcTalkerRep
{
	GENERATED_BODY()

	UPROPERTY() uint32 Npc = 0;
	UPROPERTY() uint32 Look = 0;
	UPROPERTY() uint8 Sex = 0;
	UPROPERTY() uint16 HeightCm = 0;
	UPROPERTY() TArray<FIntPoint> In;                        // cm
	UPROPERTY() TArray<FIntPoint> Out;
};

USTRUCT()
struct FNpcTalkRep
{
	GENERATED_BODY()

	UPROPERTY() uint32 Serial = 0;
	UPROPERTY() int64 Meet = 0;
	UPROPERTY() int64 End = 0;
	UPROPERTY() int32 Slot = 0;
	UPROPERTY() uint8 Lines = 0;
	UPROPERTY() uint8 SpokenByB = 0;
	UPROPERTY() FNpcTalkerRep Who[2];
};

UCLASS(NotPlaceable, Transient)
class VOXELAIMODULE_API ANpcFieldViewActor : public AActor
{
	GENERATED_BODY()

public:
	ANpcFieldViewActor();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	/** Serveur : la nouvelle vue du village InSiteId. Partira vers les clients a la prochaine mise a jour reseau. */
	void SetView(int32 InSiteId, const FSimFieldView& InView);
	/** Serveur, phase 8D : les conversations a montrer. */
	void SetTalks(const TArray<FSimTalkView>& InTalks);
	/** La vue telle que cette machine la connait (client : la derniere recue). */
	const FSimFieldView& GetView() const { return View; }
	int32 GetSiteId() const { return SiteId; }
	/** Une ligne : version, somme de controle, parcelles, seances, et ce qui est dessine. */
	FString Describe() const;

private:
	UPROPERTY(ReplicatedUsing = OnRep_View) int32 SiteId = INDEX_NONE;
	UPROPERTY(ReplicatedUsing = OnRep_View) uint32 Version = 0;
	UPROPERTY(ReplicatedUsing = OnRep_View) TArray<FNpcFieldParcelRep> Parcels;
	UPROPERTY(ReplicatedUsing = OnRep_View) TArray<FNpcFieldWorkerRep> Workers;

	UPROPERTY(ReplicatedUsing = OnRep_Talks) TArray<FNpcTalkRep> Talks;

	UFUNCTION() void OnRep_View();
	UFUNCTION() void OnRep_Talks();
	// Refait View a partir des tableaux recus, puis la donne a la vie des villes.
	void RebuildFromReplicated();
	void Publish();
	// VoxelAI.FieldViewLog : une ligne par nouvelle version, sur chaque machine. Sert a comparer serveur et clients.
	void LogVersion() const;

	FSimFieldView View;
	uint32 PublishedVersion = 0;                             // client : la derniere vue donnee a la vie des villes
	uint32 PublishedSum = 0;
};
