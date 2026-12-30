#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Sim/SimTradeView.h"
#include "NpcMarketActor.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UNpcLandSubsystem;
class UStaticMesh;

// =====================================================================
//  PNJ, phase 10E, section 29 : ce que l'on VOIT du commerce. Les etals et leurs tas, les charrettes, les enseignes, la place
//  d'embauche. Formes de base du moteur, une table de couleurs : l'utilisateur mettra ses modeles dans Look().
//
//  Le serveur choisit les places et lit SimTradeView toutes les deux secondes ; il n'envoie que ce qui change. Chaque ecran pose
//  des instances fusionnees. Une charrette n'est pas envoyee a chaque instant : son depart et son arrivee suffisent.
// =====================================================================
USTRUCT()
struct FNpcPileRep
{
	GENERATED_BODY()
	UPROPERTY() uint8 Shape = 0;
	UPROPERTY() uint8 Good = 0;
	UPROPERTY() uint8 Objects = 0;
	UPROPERTY() uint8 Each = 0;
};

USTRUCT()
struct FNpcStallRep
{
	GENERATED_BODY()
	UPROPERTY() uint32 Place = 0;
	UPROPERTY() FIntVector Cm = FIntVector::ZeroValue;       // le milieu de la table, au sol
	UPROPERTY() int16 Yaw = 0;
	UPROPERTY() uint8 Seller = 0;                            // 0 : son vendeur est deja dessine ; 1 une femme, 2 un homme
	UPROPERTY() TArray<FNpcPileRep> Piles;
};

USTRUCT()
struct FNpcCartRep
{
	GENERATED_BODY()
	UPROPERTY() uint32 Npc = 0;
	UPROPERTY() int64 Depart = 0;
	UPROPERTY() int64 Arrive = 0;
	UPROPERTY() int32 RoadM = 0;
	UPROPERTY() uint8 Sacks = 0;
	UPROPERTY() uint8 Guards = 0;
	UPROPERTY() uint8 Flags = 0;                             // 1 : retour ; 2 : un cheval
	UPROPERTY() TArray<FIntPoint> Road;                      // metres : la route, pres du village seulement
};

USTRUCT()
struct FNpcSignRep
{
	GENERATED_BODY()
	UPROPERTY() FIntVector Cm = FIntVector::ZeroValue;
	UPROPERTY() int16 Yaw = 0;
	UPROPERTY() uint8 Kind = 0;                              // 0 un atelier ouvert, 1 celui d'un joueur, 2 la place d'embauche
};

UCLASS(NotPlaceable, Transient)
class VOXELAIMODULE_API ANpcMarketActor : public AActor
{
	GENERATED_BODY()

public:
	ANpcMarketActor();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
	virtual void Tick(float DeltaSeconds) override;

	/** Serveur : relit la simulation. */
	void Refresh(UNpcLandSubsystem& Land);
	/** Le vendeur dont l'etal est a portee. Lu sur le serveur. */
	uint32 StallNear(const FVector& Cm, double MaxCm) const;
	const TArray<FNpcStallRep>& GetStalls() const { return Stalls; }
	FString Describe() const;
	/** Essais : ou est la premiere charrette en route, et vers ou elle va. */
	bool FirstCart(FVector& OutCm, FVector2D& OutWay) const;

private:
	UPROPERTY(ReplicatedUsing = OnRep_Things) TArray<FNpcStallRep> Stalls;
	UPROPERTY(ReplicatedUsing = OnRep_Things) TArray<FNpcSignRep> Signs;
	UPROPERTY(Replicated) TArray<FNpcCartRep> Carts;

	UFUNCTION() void OnRep_Things() { bDirty = true; }

	enum class EForm : uint8 { Box, Tube, Ball, Cone };
	UPROPERTY(Transient) TArray<TObjectPtr<UInstancedStaticMeshComponent>> Fixed;    // etals et enseignes : poses une fois
	UPROPERTY(Transient) TArray<TObjectPtr<UInstancedStaticMeshComponent>> Moving;   // charrettes : chaque image
	TArray<TArray<FTransform>> FixedXf, MovingXf;
	TMap<uint32, FIntVector> SlotOf;                         // Place -> sa place du jour, la meme toute la journee
	int32 SlotDay = -1;
	bool bDirty = true;
	bool bBuilt = false;
	double DrawMs = 0.0, WorstMs = 0.0;

	void Build();
	void DrawFixed();
	bool CartAt(const FNpcCartRep& C, double Now, FVector& OutCm, FVector2D& OutWay) const;
	void DrawCarts();
	void Put(TArray<TArray<FTransform>>& Into, EForm Form, int32 Color, const FTransform& Base, const FVector& At, const FVector& SizeCm, const FRotator& Turn = FRotator::ZeroRotator);
	void Pile(const FTransform& Base, const FNpcPileRep& P, int32& Slot);
	void Figure(TArray<TArray<FTransform>>& Into, const FTransform& Base, const FVector& At, bool bWoman);
};
