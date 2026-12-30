#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"
#include "Catalog/SimCatalog.h"

struct FSimWorld;

// =====================================================================
//  Phase 10E, sections 25 et 26 : un joueur achete, vend, commande, porte et prete.
//
//  La simulation ne connait ni la phrase du joueur, ni le modele de langage, ni l'ecran. Elle recoit un FTradeOffer, le meme
//  qu'un bouton enverrait. Le SERVEUR du jeu a verifie la distance ; tout le reste est verifie ici.
//
//  - Le vendeur a une limite, S. Elle n'est JAMAIS dans FTradeAnswer : ce qui n'en sort pas ne peut pas fuir.
//  - Quatre propositions. A la cinquieme, il ne veut plus parler de ce bien jusqu'au lendemain.
//  - Le ton ne peut jamais faire baisser un prix.
//  - Un prix du client n'est jamais cru : c'est une OFFRE, que les regles acceptent ou non.
// =====================================================================

enum class ETradeAct : uint8 { Ask = 0, Offer = 1, Accept = 2, Refuse = 3, Order = 4, Leave = 5, Count };

struct FTradeOffer
{
	ETradeAct Act = ETradeAct::Ask;
	bool  bSell = false;                 // le JOUEUR vend
	bool  bRude = false;                 // decide par le serveur, jamais par un client
	FName Good;
	int32 Quantity = 1;
	int64 Price = 0;                     // pour le tout
};

enum class ETradeReply : uint8
{
	What = 0,          // « Que veux-tu dire ? »
	NotSold,           // il n'a pas ce bien, ou n'en veut pas
	Price,             // il annonce son prix
	Counter,           // il refuse et propose Price
	LastWord,          // pareil, mais c'est son dernier prix
	Deal,
	Closed,            // il ne veut plus en parler aujourd'hui
	Angry,             // on lui a mal parle
	Enemy,             // il ne vend pas a cette personne
	Outlaw,
	TooPoor,           // le joueur n'a pas cet argent
	TooFew,            // le joueur n'a pas ces biens
	ShopPoor,          // lui, n'a pas cet argent
	Ordered,
	Bye,
	Count
};

struct FTradeAnswer                      // tout ce que le client recevra : rien de secret
{
	ETradeReply Reply = ETradeReply::What;
	FName Good;
	int32 Quantity = 0;
	int64 Price = 0;
	int32 OffersLeft = 0;
	int32 Days = 0;                      // commande : promis dans tant de jours
	bool  bRaised = false;               // « tu me parles mal : c'est plus cher »
};

struct FPlayerTradeRules
{
	bool  bEnabled = true;
	int32 Offers = 4;                    // [D]
	int32 RudeStep = 50, RudeMax = 150;  // [D] pour mille
	int32 MaxQuantity = 5000;
	int32 ReserveTimes = 5;              // [D] un foyer vend sa reserve cinq fois plus cher
	int32 ReserveDays = 30;              // [D] et jamais ses trente derniers jours
	int32 MaxRise = 10000;               // pour mille : ce qu'un seul achat peut ajouter a la rarete
	int32 HoardPerMille = 200;           // il a pris le cinquieme du grain du village en un mois : on le regarde de travers
	int32 OutlawPerMille = 1300;         // un malhonnete vend au hors-la-loi, plus cher
	int32 RetailPerMille = 600;          // un artisan reprend ce qu'il fait lui-meme
	int32 CarryPerKg = 12, CarryBase = 60;   // deniers de reference : porter 30 kg vaut deux tiers de journee
	int32 CarryHours = 12;
	int32 LoanDays = 60, LoanMaxDays = 20;   // vingt journees de salaire au plus
	int32 GraceDays = 14;                // apres le jour dit, la plainte
	int32 AbsentDays = 72;               // [P] trois jours reels a 24 fois la vitesse : une panne ne fait pas un voleur
};

struct FSimPlayerDeal                    // World.PlayerDeals : un marchandage en cours, ou ferme jusqu'a demain
{
	FNpcId Player;
	FLocationId Place;
	FName  Good;
	int32  Day = 0;
	int32  Quantity = 0;
	int64  Ask = 0;                      // le prix annonce, pour le tout
	uint8  Offers = 0;
	uint8  Rude = 0;
	bool   bSell = false;
	bool   bClosed = false;
};

struct FSimPlayerTask                    // World.PlayerTasks : porter un chargement. Une au plus par joueur
{
	FNpcId Player;
	FLocationId From, To;
	FName  Good;
	int32  Kg = 0;
	int32  Pay = 0;
	FSimTime Until = 0;
	bool   bLoaded = false;              // il est passe au depart
};

struct FSimPlayerLoan                    // World.PlayerLoans
{
	FNpcId Player, Npc;
	int32  Amount = 0;
	int32  DueDay = 0;
	uint8  Delays = 0;
	bool   bPlayerLends = false;
};

struct FSimPlayerSeen { FNpcId Player; int32 Day = 0; int64 GrainKg = 0; int32 GrainDay = 0; };   // World.PlayerSeen

struct FPlayerTradeStats { int64 Deals = 0, Sold = 0, Closed = 0, Rude = 0, Carried = 0, Lent = 0, Borrowed = 0, Complaints = 0; FString Story; };

VOXELAISIMULATIONMODULE_API bool PlayerTradeOn(const FSimWorld& World);

/** Tout passe ici. Place : la maison, l'atelier, l'etal ou la halle a portee du joueur (verifie par le serveur du jeu). */
VOXELAISIMULATIONMODULE_API FTradeAnswer PlayerTrade(FSimWorld& World, FNpcId Player, FLocationId Place, const FTradeOffer& Offer);
/** Ce que l'on voit sur son etal en s'approchant : bien, quantite, prix annonce a l'unite. */
struct FTradeShelf { FName Good; int32 Quantity = 0; int64 Price = 0; };
VOXELAISIMULATIONMODULE_API void PlayerSees(const FSimWorld& World, FLocationId Place, TArray<FTradeShelf>& Out);
/** Un prix entendu ailleurs : l'habitant peut se tromper. 0 : il ne sait pas. */
VOXELAISIMULATIONMODULE_API int64 PriceHeard(const FSimWorld& World, FNpcId Npc, FName Good);

/** Cout de Quantity unites quand chaque achat rarefie le reste. Pure. Supply : ce qui est a vendre dans tout le village. */
VOXELAISIMULATIONMODULE_API int64 RisingCost(int64 Unit, int32 Quantity, int64 Supply, int32 MaxRisePerMille);

// --- Porter -----------------------------------------------------------------------------------------------------------
VOXELAISIMULATIONMODULE_API bool PlayerTakesTask(FSimWorld& World, FNpcId Player, FLocationId Employer);
/** Le joueur est a Where. Renvoie sa paie en deniers, 0 : il a charge, ou rien ; -1 : la tache est perdue. */
VOXELAISIMULATIONMODULE_API int32 PlayerCarries(FSimWorld& World, FNpcId Player, FLocationId Where);
VOXELAISIMULATIONMODULE_API const FSimPlayerTask* FindPlayerTask(const FSimWorld& World, FNpcId Player);

// --- Preter, emprunter ------------------------------------------------------------------------------------------------
VOXELAISIMULATIONMODULE_API bool  PlayerLends(FSimWorld& World, FNpcId Player, FNpcId Npc, int32 Deniers);
VOXELAISIMULATIONMODULE_API bool  PlayerBorrows(FSimWorld& World, FNpcId Player, FNpcId Npc, int32 Deniers);
VOXELAISIMULATIONMODULE_API int32 PlayerRepays(FSimWorld& World, FNpcId Player, FNpcId Npc);

VOXELAISIMULATIONMODULE_API void PlayerIsHere(FSimWorld& World, FNpcId Player);      // le serveur le dit tant qu'il est connecte
VOXELAISIMULATIONMODULE_API void PlayerTradeDay(FSimWorld& World);
/** Un bien sorti de terre par un joueur. Il entre dans les comptes, comme une recolte. */
VOXELAISIMULATIONMODULE_API bool PlayerExtracts(FSimWorld& World, FNpcId Player, FName Good, int32 Quantity);
/** Un cratere : cette part du stock est perdue, arrondie vers le bas. L'argent reste. Renvoie les unites detruites. */
VOXELAISIMULATIONMODULE_API int32 BreakStock(FSimWorld& World, FLocationId Place, int32 PerMille);

VOXELAISIMULATIONMODULE_API bool ValidatePlayerTrade(const FSimWorld& World, FString& OutError);
VOXELAISIMULATIONMODULE_API FString DescribePlayerTrade(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API void SerializePlayerTradeBlock(FArchive& Ar, FSimWorld& World);
