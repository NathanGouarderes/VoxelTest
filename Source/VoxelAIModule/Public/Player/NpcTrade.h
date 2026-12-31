#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "Npc/NpcRecord.h"
#include "Player/TradeWords.h"
#include "NpcTrade.generated.h"

class ANpcMarketActor;
class APlayerController;
class FLlamaServer;
class SNpcTrade;
class UNpcLandSubsystem;
struct FVoxelBrushOp;

// =====================================================================
//  PNJ, phase 10E : le commerce d'un joueur, cote jeu. Tout est ici et dans NpcTrade.cpp.
//
//  LE SERVEUR DECIDE. Un client envoie une phrase, ou l'equivalent d'un bouton. Il n'envoie jamais son ton, sa position, ni un
//  prix qui serait cru : un prix est une offre, que les regles de la simulation acceptent ou non (SimPlayerTrade.h).
//  Une phrase ne compte pas tant que le joueur n'a pas confirme ce qui en a ete compris.
// =====================================================================
USTRUCT()
struct FNpcShelfRow
{
	GENERATED_BODY()
	UPROPERTY() FName Good;
	UPROPERTY() FString Text;
	UPROPERTY() int32 Quantity = 0;
	UPROPERTY() int32 Price = 0;         // l'unite ; 0 : inconnu
	UPROPERTY() bool bMine = false;      // dans le sac du joueur
};

/** Ce que l'on peut faire ici, en dehors du marchandage. */
UENUM()
enum class ENpcTradeWish : uint8 { Carry, Lend, Borrow, Repay, BuyShop, ShopOrders, ShopCash, ShopReport, LeaveShop, AskPrice, Count };

UCLASS(NotPlaceable, Transient)
class VOXELAIMODULE_API ANpcTradeActor : public AActor
{
	GENERATED_BODY()

public:
	ANpcTradeActor();
	virtual bool IsNetRelevantFor(const AActor* RealViewer, const AActor* ViewTarget, const FVector& SrcLocation) const override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;

	UPROPERTY(Replicated) FString Near;                  // a qui il peut parler ; vide : personne
	UPROPERTY(Replicated) FString Reminder;              // une commande prete, un chargement a porter, ce qu'on lui doit
	UPROPERTY(Replicated) int32 Money = 0;

	UFUNCTION(Server, Reliable) void ServerOpen();
	UFUNCTION(Server, Reliable) void ServerClose();
	UFUNCTION(Server, Reliable) void ServerAct(uint8 Act, FName Good, int32 Quantity, int64 Price, bool bSell);
	UFUNCTION(Server, Reliable) void ServerSay(const FString& Text, FName Current, bool bSelling);
	UFUNCTION(Server, Reliable) void ServerConfirm();
	UFUNCTION(Server, Reliable) void ServerWish(ENpcTradeWish Wish, FName Good, int32 Quantity, int64 Price);

	UFUNCTION(Client, Reliable) void ClientShelf(const FString& Title, const TArray<FNpcShelfRow>& Rows, uint8 Shop, int32 Day);   // Shop : 0 non, 1 a vendre, 2 a lui
	UFUNCTION(Client, Reliable) void ClientSaid(const FString& Text);
	UFUNCTION(Client, Reliable) void ClientUnderstood(const FString& Text);
	UFUNCTION(Client, Reliable) void ClientClosed(const FString& Why);

	// Serveur seulement.
	FNpcId Player;
	FLocationId Place;                                   // le vendeur ouvert
	FTradeOffer Pending;
	bool bPending = false;
	bool bRude = false;                                  // entendu, pas encore compte. Seul un acte l'efface : se taire n'y change rien
	double LastAsk = -100.0, LastUse = -100.0;
	uint32 SaySerial = 0;
	bool MayAsk();
};

/**
 *   T   commercer avec le vendeur a portee : une fenetre, des boutons et une phrase
 *   VoxelAI.TradeDesk            etat du guichet et du marche affiche
 *   VoxelAI.TradeDesk aller      (serveur) devant un etal ou un atelier ouvert
 *   VoxelAI.TradeDesk dire ...   (serveur) comme si le premier joueur parlait, puis confirmait
 *   VoxelAI.CheckWorkshop        le batiment autour du joueur ferait-il un atelier ? Dit ce qui manque et le montre
 */
UCLASS()
class VOXELAIMODULE_API UNpcTradeSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UNpcTradeSubsystem* Get(const UWorld* World);
	virtual void Tick(float DeltaTime) override;
	virtual void Deinitialize() override;
	virtual TStatId GetStatId() const override;

	void Open(ANpcTradeActor& Desk);
	void Close(ANpcTradeActor& Desk, const FString& Why);
	void Act(ANpcTradeActor& Desk, FTradeOffer Offer);
	void Say(ANpcTradeActor& Desk, const FString& Text, FName Current, bool bSelling);
	void Wish(ANpcTradeActor& Desk, ENpcTradeWish What, FName Good, int32 Quantity, int64 Price);
	/** Serveur : un trou dans un batiment abime ce qui s'y trouve. */
	/** Avec Missing : ne casse rien, dit seulement ce qui manque a chaque batiment (phase 12A). */
	void NoteHole(UNpcLandSubsystem& Land, const FVoxelBrushOp& Op, TArray<TPair<FLocationId, int32>>* Missing = nullptr);
	/** Serveur : ce vendeur est dessine dehors, derriere son etal. */
	bool IsOutside(uint32 Npc) const { return Outside.Contains(Npc); }

	// Chez le joueur.
	struct FScreen
	{
		bool bOpen = false;
		FString Title, Said, Understood;
		TArray<FNpcShelfRow> Rows;
		uint8 Shop = 0;
		int32 Day = 0;
		double SaidUntil = 0.0;                          // une phrase reste un moment, fenetre fermee
		uint32 Version = 0;                              // +1 a chaque changement : la fenetre se refait
	};
	FScreen Screen;
	struct FSeenPrice { FString Where, Good; int32 Price = 0; int32 Day = 0; };
	TArray<FSeenPrice> Notebook;                         // les prix deja vus, avec lieu et date
	ANpcTradeActor* MyDesk() const;
	void CloseWindow();

	FString Describe() const;
	bool GoToSeller(bool bStall);
	bool GoToCart();                                         // essais : a neuf metres de la premiere charrette en route
	bool SayAsFirst(const FString& Text);
	FString CheckWorkshop();

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	TArray<TWeakObjectPtr<ANpcTradeActor>> Desks;
	TWeakObjectPtr<ANpcMarketActor> Market;
	TSet<uint32> Outside;
	TMap<int32, TBitArray<>> Holes;                      // batiment -> les morceaux deja detruits
	TSharedPtr<FLlamaServer> Reader;
	TSharedPtr<SNpcTrade> Window;
	TSharedPtr<class STextBlock> Hint;
	TSharedPtr<class SBox> HintBox;
	double NextTick = 0.0, NextMarket = 0.0;

	void TickServer(UNpcLandSubsystem& Land, double Now);
	void TickScreen();
	ANpcTradeActor* FindDesk(const APlayerController* PC) const;
	FLocationId SellerNear(const ANpcTradeActor& Desk) const;
	bool IsNear(const ANpcTradeActor& Desk, FLocationId Place, double Extra) const;
	FString PlaceName(FLocationId Place) const;
	void SendShelf(ANpcTradeActor& Desk);
	void Heard(ANpcTradeActor& Desk, const FTradeHeard& H);
	void GoodsHere(const ANpcTradeActor& Desk, TArray<FTradeGoodName>& Out) const;
};
