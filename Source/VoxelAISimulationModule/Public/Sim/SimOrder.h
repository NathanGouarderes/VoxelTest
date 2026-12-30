#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"
#include "Catalog/SimCatalog.h"

struct FSimWorld;
struct FSimLocation;

// =====================================================================
//  Une commande (phase 10B, section 13.2) : un prix, un delai, une avance.
//  Elle nait quand quelqu'un veut un bien et que l'artisan n'en a plus.
// =====================================================================
enum class EOrderState : uint8 { Open = 0, Late = 1, Ready = 2, Count };   // SAUVEGARDE

struct FOrderRules
{
	bool  bEnabled = true;
	int32 MaxPerShop = 8;
	int32 MaxQuantity = 4;
	int32 AdvanceMin = 200, AdvanceMax = 500, AdvanceBase = 350;   // pour mille
	int32 CancelDays = 30, KeepDays = 60;
	int32 Margin = 3;                    // jours d'avance qu'il se garde
	int32 CharacterPerMille = 600;       // le presse promet trop court, le prudent trop long
	int32 HonourFrom = 50;               // le successeur honore la commande
};

struct FSimOrder                         // 36 octets. Maker : pour savoir quand il meurt
{
	FNpcId      Client;
	FNpcId      Maker;
	FLocationId Workshop;
	int32       Price = 0;               // le tout
	int32       Advance = 0;
	int32       DueDay = 0;              // prete : le jour ou elle l'a ete
	FGoodIndex  Good;
	uint8       Quantity = 0;
	uint8       Quality = 0;
	uint8       State = 0;
	uint8       Material = 0;            // unites de sa propre matiere, apportees par le client
	FGoodIndex  MaterialGood;
};

struct FOrderStats { int64 Placed = 0, Done = 0, OnTime = 0, Late = 0, Cancelled = 0, Forgotten = 0, Erased = 0, Honoured = 0, OwnMaterial = 0, Debts = 0; FString Story; };

/** Il n'en a plus : on lui en commande. Vrai si l'affaire est faite. */
VOXELAISIMULATIONMODULE_API bool  PlaceOrder(FSimWorld& World, FSimLocation& Home, const FNpcRecord& Client, int32 Seller, int32 Quantity, int32 Urgency);
// Phase 10E : un joueur commande. Offered = 0 : combien ? Sinon, la commande se fait si ce prix la couvre.
struct FOrderQuote { int32 Quantity = 0, Price = 0, Advance = 0, Days = 0; };
enum class EOrderAnswer : uint8 { No, Quote, Done, Poor };
VOXELAISIMULATIONMODULE_API EOrderAnswer PlayerOrders(FSimWorld& World, FNpcRecord& Client, int32 Seller, int32 Quantity, int64 Offered, FOrderQuote& Out);
/** Il vient chercher ce qui est pret. Renvoie le nombre d'objets. */
VOXELAISIMULATIONMODULE_API int32 PlayerFetchesOrders(FSimWorld& World, FNpcId Player, FLocationId Workshop);
VOXELAISIMULATIONMODULE_API bool  PlayerOrderReady(const FSimWorld& World, FNpcId Player);
VOXELAISIMULATIONMODULE_API int32 OrdersFor(const FSimWorld& World, FLocationId Workshop, FGoodIndex Good);   // unites promises
VOXELAISIMULATIONMODULE_API bool  HasOrder(const FSimWorld& World, FLocationId Home, FGoodIndex Good);
VOXELAISIMULATIONMODULE_API FLocationId OrderToFetch(const FSimWorld& World, FLocationId Home);
VOXELAISIMULATIONMODULE_API int32 FetchOrders(FSimWorld& World, FSimLocation& Home, FLocationId Workshop);     // grammes
VOXELAISIMULATIONMODULE_API void  OrderVillageDay(FSimWorld& World);
VOXELAISIMULATIONMODULE_API bool  ValidateOrders(const FSimWorld& World, FString& OutError);
VOXELAISIMULATIONMODULE_API FString DescribeOrders(const FSimWorld& World);
