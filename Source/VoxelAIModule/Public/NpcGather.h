#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "Sim/SimHeard.h"
#include "Talk/TalkScene.h"
#include "TownLife/TownGather.h"
#include "NpcGather.generated.h"

class APlayerController;
class SNpcHeard;
class UNpcLandSubsystem;

USTRUCT()
struct FNpcGatherRep
{
	GENERATED_BODY()

	UPROPERTY() uint32 Npc = 0;
	UPROPERTY() uint32 Look = 0;
	UPROPERTY() uint16 HeightCm = 170;
	UPROPERTY() uint16 Slot = 0;
	UPROPERTY() uint8 Sex = 0;
	UPROPERTY() uint8 Pose = 0;
	UPROPERTY() uint8 Cloth = 0;
	UPROPERTY() uint8 Badge = 0;
	UPROPERTY() int16 X = 0;                                 // phase 12A : un danger, autour de son centre
	UPROPERTY() int16 Y = 0;
	UPROPERTY() int16 FromX = 0;
	UPROPERTY() int16 FromY = 0;
};

USTRUCT()
struct FNpcGatherScene
{
	GENERATED_BODY()

	UPROPERTY() uint8 Kind = 0;
	UPROPERTY() uint8 Sub = 0;
	UPROPERTY() uint8 Power = 0;
	UPROPERTY() uint8 Contest = 0;
	UPROPERTY() bool bMourn = false;
	UPROPERTY() bool bVoted = false;
	UPROPERTY() uint16 Yes = 0;
	UPROPERTY() uint16 No = 0;
	UPROPERTY() int32 Total = 0;
	UPROPERTY() FVector2D Center = FVector2D::ZeroVector;
	UPROPERTY() TArray<FNpcGatherRep> People;
};

/** Une ligne de la page « ce que j'ai entendu ». Le texte se fait chez le joueur, dans sa langue. */
USTRUCT()
struct FNpcHeardRow
{
	GENERATED_BODY()

	UPROPERTY() FTalkName Who;
	UPROPERTY() FTalkName About;
	UPROPERTY() int32 Day = 0;
	UPROPERTY() FString School;
	UPROPERTY() uint8 Kind = 0;
	UPROPERTY() uint8 Subject = 0;
	UPROPERTY() uint8 Variant = 0;
	UPROPERTY() uint8 Degree = 0;
	UPROPERTY() int8 Side = 0;

	FSimHeard Sim() const;
	FString Text(ETalkLanguage Language) const;
};

/** PNJ, phase 11E : ce qu'UN joueur a le droit de voir et d'entendre des rassemblements. Il n'existe que chez lui et sur le serveur.
 *  Rien n'y dit la vraie foi de quelqu'un, ni une force. */
UCLASS(NotPlaceable, Transient)
class VOXELAIMODULE_API ANpcGatherActor : public AActor
{
	GENERATED_BODY()

public:
	ANpcGatherActor();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual bool IsNetRelevantFor(const AActor* RealViewer, const AActor* ViewTarget, const FVector& SrcLocation) const override;
	void SetScenes(const TArray<FTownGatherView>& In);       // serveur

	UPROPERTY(ReplicatedUsing = OnRep_Scenes) TArray<FNpcGatherScene> Scenes;

	/** Une phrase d'un discours. Written vide : le joueur prend le texte simple, dans sa langue. */
	UFUNCTION(Client, Reliable) void ClientSpeech(const FTalkScene& Speech, uint8 Line, uint32 Npc, const FString& Written, float Seconds);
	/** La page, par paquets. La seule demande que ce joueur peut faire : revoir ce que LUI a entendu. */
	UFUNCTION(Server, Reliable) void ServerAskPage();
	UFUNCTION(Client, Reliable) void ClientPage(bool bFirst, bool bLast, const TArray<FNpcHeardRow>& Rows);

private:
	UFUNCTION() void OnRep_Scenes();
	void Publish();
	double NextPage = 0.0;
};

/**
 * Les ceremonies, les assemblees et les fetes, pour chaque joueur, et ce qui s'y dit. PNJ, phase 11E.
 *
 *   VoxelAI.Gather             les scenes en cours, le temps passe, ce qui est envoye
 *   VoxelAI.Gather aller       emmene le premier joueur au bord de la premiere scene, pour regarder
 *   VoxelAI.Heard              ouvre ou ferme la page « ce que j'ai entendu » (touche N)
 */
UCLASS()
class VOXELAIMODULE_API UNpcGatherSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static constexpr double SpeechCm = 2500.0;               // on entend celui qui parle devant tous
	static constexpr double BehindWallCm = 800.0;

	static UNpcGatherSubsystem* Get(const UWorld* World);
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual void Deinitialize() override;

	FString Describe() const;
	void WhereTheyStand(TArray<TPair<FLocationId, FIntPoint>>& Out) const;   // le centre de chaque foule, en metres
	bool GoTo(bool bBody = false);     // bBody : pres d'un corps, pour verifier qu'il est intact et couvert
	void SendPage(ANpcGatherActor& Actor);                   // serveur
	void TakePage(bool bFirst, bool bLast, const TArray<FNpcHeardRow>& Rows);
	void TogglePage();
	const TArray<FNpcHeardRow>& GetPage() const { return Page; }

	/** La place de chacun, gardee tant qu'il fait la meme chose. Slots : numero -> (sorte de place, rang). Public pour les tests. */
	static void GiveSlots(TMap<uint32, uint32>& Slots, TArray<FTownGatherPerson>& People);

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	struct FViewer { TWeakObjectPtr<APlayerController> PC; TWeakObjectPtr<ANpcGatherActor> Actor; double Since = 0.0; int32 NoticedDay = -1; };
	struct FStage
	{
		EGatherKind Kind = EGatherKind::None;
		int32  Day = 0;
		uint32 Place = 0;
		bool   bMourn = false;
		bool   bFound = false;
		bool   bReady = false;                               // l'endroit est choisi
		FVector2D Near = FVector2D::ZeroVector;
		FVector2D Center = FVector2D::ZeroVector;
		double RadiusCm = 0.0;
		TMap<uint32, uint32> Slots;
		FTownGatherView View;
		// Ce qui se dit en ce moment
		int32  Turn = INDEX_NONE;
		double TurnAt = 0.0;
		uint32 Speaker = 0;
		double MouthZ = 0.0;
		FTalkScene Speech;
		TArray<FSimHeard> Lines;                             // ce que la page gardera
		TMap<ETalkLanguage, TArray<FString>> Written;
		TSet<ETalkLanguage> Asked;
		TSet<TPair<uint32, uint8>> Served;                   // joueur, ligne
	};
	TArray<FViewer> Viewers;
	TArray<FStage> Stages;
	double NextTick = 0.0, WorstMs = 0.0;
	int32 Sent = 0;

	TArray<FNpcHeardRow> Page, Coming;
	TSharedPtr<SNpcHeard> Window;

	void TickServer(UNpcLandSubsystem& Land);
	void PlanSpeech(UNpcLandSubsystem& Land, FStage& Stage, int32 Minute, double Now);
	void Speak(UNpcLandSubsystem& Land, FStage& Stage, double Now);
	void TickScreen();
	void ClosePage();
};
