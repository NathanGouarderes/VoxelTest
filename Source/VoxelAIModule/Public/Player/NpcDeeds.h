#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "UObject/Interface.h"
#include "Npc/NpcRecord.h"
#include "NpcDeeds.generated.h"

class APawn;
class APlayerController;
class SNpcLaw;
class UNpcLandSubsystem;

// =====================================================================
//  PNJ, phase 9C, section 17 : ce qu'un JOUEUR fait aux habitants, et ce que la loi lui repond.
//
//  TOUT est dans ce fichier et dans NpcDeeds.cpp : le jour ou le vrai combat existera, il remplacera NotifyNpcHit et
//  IPlayerHitReceiver, et rien d'autre.
//
//  LE SERVEUR DECIDE. Un client n'envoie que des intentions (« je prends », « je paie ») ; jamais une position, une cible
//  de coup, une quantite ou un degat.
// =====================================================================

UINTERFACE(MinimalAPI)
class UPlayerHitReceiver : public UInterface
{
	GENERATED_BODY()
};

/** Un habitant se defend et touche un joueur. Un pion qui a cette interface recoit le coup ; sinon : un recul, et deux
 *  secondes de marche plus lente. Le vrai combat se branche ici. Appele sur le serveur. */
class VOXELAIMODULE_API IPlayerHitReceiver
{
	GENERATED_BODY()
public:
	virtual void OnNpcHit(uint32 Npc, const FVector& FromCm) = 0;
};

namespace NpcDeedsCheck
{
	constexpr double ReachCm = 250.0;        // du joueur au point d'impact
	constexpr double BodyCm = 100.0;         // du point d'impact a la personne
	constexpr double StockCm = 200.0;        // du joueur au stock
	constexpr double MinDelay = 0.4;         // secondes entre deux coups
	enum class EReason : uint8 { Ok, TooFar, TooSoon, Wall };
	/** Pur : le serveur accepte-t-il ce coup ? bWall n'est demande que si le reste est bon. */
	VOXELAIMODULE_API EReason MayStrike(const FVector& PlayerCm, const FVector& HitCm, double SinceLast, TFunctionRef<bool()> Wall);
}

/** Le SEUL appel ajoute au coup de poing (UMeleeComponent). Ignore si l'on n'est pas le serveur. */
VOXELAIMODULE_API void NotifyNpcHit(AActor* Player, const FVector& HitLocation, FName Bone, int32 Energy);

/** Le guichet d'un joueur : n'existe que chez lui et sur le serveur. */
UCLASS(NotPlaceable, Transient)
class VOXELAIMODULE_API ANpcLawActor : public AActor
{
	GENERATED_BODY()

public:
	ANpcLawActor();
	virtual bool IsNetRelevantFor(const AActor* RealViewer, const AActor* ViewTarget, const FVector& SrcLocation) const override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;

	// Ce que le joueur a le droit de savoir de lui-meme.
	UPROPERTY(Replicated) uint8 State = 255;             // EPlayerLaw ; 255 : rien
	UPROPERTY(Replicated) uint8 Fact = 0;                // EFactType
	UPROPERTY(Replicated) int32 Fine = 0;
	UPROPERTY(Replicated) int32 Money = 0;
	UPROPERTY(Replicated) int32 SecondsLeft = 0;
	UPROPERTY(Replicated) bool bInCell = false;          // il y est arrive
	UPROPERTY(Replicated) bool bNearStock = false;
	UPROPERTY(Replicated) bool bCanReturn = false;
	UPROPERTY(Replicated) bool bNearProvost = false;
	// Phase 11C : quelqu'un que l'on tient en servitude est devant lui.
	UPROPERTY(Replicated) FString ThrallName;            // vide : personne
	UPROPERTY(Replicated) int32 ThrallRansom = 0;
	UPROPERTY(Replicated) bool bThrallMine = false;      // c'est lui qui le tient
	UPROPERTY(Replicated) bool bMayHold = false;         // ce serveur le permet

	UFUNCTION(Server, Reliable) void ServerTake();
	UFUNCTION(Server, Reliable) void ServerReturn();
	UFUNCTION(Server, Reliable) void ServerAnswer(uint8 Answer);
	UFUNCTION(Server, Reliable) void ServerAskWitness(uint8 Page);
	UFUNCTION(Server, Reliable) void ServerTestify(uint32 Case, uint32 Npc);
	/** 1 racheter sa liberte (ou la rendre), 2 l'aider a fuir, 3 le tenir soi-meme. De qui : le serveur le sait. */
	UFUNCTION(Server, Reliable) void ServerBond(uint8 What);

	UFUNCTION(Client, Reliable) void ClientNote(const FString& Text);
	UFUNCTION(Client, Reliable) void ClientWitness(uint32 Case, const FString& About, const TArray<uint32>& Ids, const TArray<FString>& Names, uint8 Page, bool bMore);
	UFUNCTION(Client, Reliable) void ClientStruck(FVector_NetQuantize FromCm);

	// Serveur seulement.
	FNpcId Player;
	double LastHit = -100.0, LastAsk = -100.0;
	double JailLeft = 0.0, WalkLeft = 0.0;
	FNpcId Thrall;                                       // celui que le serveur voit devant lui
	double HoldAsked = -100.0;                           // tenir quelqu'un se demande deux fois
	TMap<uint32, int32> Met;                             // habitant -> dernier jour ou il l'a croise
	void ServerSlow(float Seconds);

private:
	bool MayAsk();                                       // deux demandes par seconde au plus
	void SlowDown(float Seconds);
	FTimerHandle SlowTimer;
	float SpeedBefore = 0.f;
};

/**
 * Serveur : un guichet par joueur, les verifications, l'horloge du cachot. Chez chaque joueur : la petite fenetre.
 *   G prendre, H rendre, J temoigner, 1 a 6 choisir ; R racheter une liberte, F aider a fuir, U tenir. Libres dans les IMC du projet.
 *   VoxelAI.Law [fine]   ma situation ; avec un montant : une sommation d'essai (serveur)
 */
UCLASS()
class VOXELAIMODULE_API UNpcDeedsSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UNpcDeedsSubsystem* Get(const UWorld* World);
	virtual void Tick(float DeltaTime) override;
	virtual void Deinitialize() override;
	virtual TStatId GetStatId() const override;

	void Strike(APawn& Pawn, const FVector& HitCm, FName Bone, int32 Energy);
	void Take(ANpcLawActor& Desk);
	void GiveBack(ANpcLawActor& Desk);
	void Answer(ANpcLawActor& Desk, uint8 Choice);
	void AskWitness(ANpcLawActor& Desk, uint8 Page);
	void Testify(ANpcLawActor& Desk, uint32 Case, uint32 Npc);
	void Bond(ANpcLawActor& Desk, uint8 What);
	/** L'habitant le plus proche de ce point, selon la simulation et ce que l'on en montre. */
	FNpcId FindPersonAt(const FVector& Cm, double MaxCm, FVector* OutCm = nullptr) const;
	ANpcLawActor* FindDesk(const APlayerController* PC) const;

	// Chez le joueur.
	void ShowNote(const FString& Text);
	struct FWitnessPage { uint32 Case = 0; FString About; TArray<uint32> Ids; TArray<FString> Names; uint8 Page = 0; bool bMore = false; double Until = 0.0; };
	FWitnessPage Page;
	FString Note;
	double NoteUntil = 0.0;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	TArray<TWeakObjectPtr<ANpcLawActor>> Desks;
	TSharedPtr<SNpcLaw> Window;
	double NextSlow = 0.0;

	void TickServer(UNpcLandSubsystem& Land, double Now);
	void TickKeys();
	FLocationId StockNear(const ANpcLawActor& Desk) const;
	bool NearProvost(const ANpcLawActor& Desk) const;
};
