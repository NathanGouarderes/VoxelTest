#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"
#include "Sim/SimPlaces.h"
#include "Sim/SimMind.h"
#include "Sim/SimEconomy.h"
#include "Sim/SimDebt.h"
#include "Sim/SimFraud.h"
#include "Sim/SimOrder.h"

struct FSimWorld;

// =====================================================================
//  Le marche (phase 10B). Chaque partie a son interrupteur, dans l'ordre ou elles ont ete construites :
//  dettes, vendeurs et prix, troc, tromperie, commandes, embauche. Tout coupe : exactement la phase 10A.
//
//  Il n'y a plus UN prix, mais un prix par vendeur et par bien :
//      Prix = Base x Rarete x Ajustement
//  La base (ce que cela coute) et la rarete (ce qu'il me reste) sont des raisons exterieures. L'ajustement est l'experience,
//  bornee a 30 %. Sans ancre, un prix qui ne regarde que lui-meme derive pour toujours (voir le cours).
// =====================================================================
struct FMarketRules
{
	bool bEnabled = true;
	bool bStalls = true;                 // vendeurs, prix, etals, marchandage. Demande la phase 10A
	bool bHire = true;                   // embauche, et prix social du repos. Demande les etals
	FDebtRules Debt;
	FFraudRules Fraud;
	FOrderRules Order;

	// ---------- Le calendrier ----------
	int32 MarketDay = 2;                 // jour de la semaine, 0 a 6
	int32 RestDay = 6;
	int32 FairMonths[2] = { 4, 8 };      // 0 : janvier. La premiere semaine de mai, la derniere de septembre
	int32 LeaveFromMinute = 5 * 60 + 30; // on part entre ces deux heures
	int32 LeaveToMinute = 9 * 60 + 30;
	int32 CloseMinute = 12 * 60;
	int32 MinAge = 16;
	int32 DoorUrgency = 600;             // en dessous, cela attend le prochain marche

	// ---------- Les prix ----------
	int32 AbundanceMin = 250, AbundanceMax = 2500;   // donc une rarete de 4000 a 400
	int32 CharacterBias = 250;           // l'inquiet voit la penurie, l'optimiste non
	int32 AdjustMin = 700, AdjustMax = 1300;
	int32 AdjustStep = 30;               // LE MEME vers le haut et vers le bas
	int32 LaborMargin = 100;             // pour mille, sur le prix de revient
	int32 LevelMin = 300, LevelMax = 2000;

	// ---------- Le vieux grain ----------
	int32 OldGrainDays = 120;            // ce qui depasse la prochaine moisson de quatre mois a deja passe un ete : charancons, il chauffe
	int32 OldGrainHallDays = 120;        // le domaine compte pour tout le village
	int32 OldGrainLoss = 50;             // pour mille et par mois, au lieu de 8

	// ---------- Marchander ----------
	int32 AskPerMille = 1400, BidPerMille = 600;
	int32 Rounds = 3;
	int32 SmallDeal = 150;               // un quart de journee : un seul tour, au milieu
	int32 Stalls = 4;                    // vendeurs regardes, par bien
	int32 Look = 16;                     // etals devant lesquels on passe
	int32 RefuseOpinion = -60;           // on ne vend pas a un ennemi
	int32 DearPerMille = 1500;           // au-dela, cela se raconte

	// ---------- Troquer ----------
	bool  bBarter = true;
	int32 BarterGain = 50;               // chacun doit y gagner au moins cela, selon sa propre estimation
	int32 NeedMin = 300;                 // il en a trop

	// ---------- L'intendant du domaine ----------
	int32 DomainFloor = 600;             // on lui laisse l'invendu s'il en donne au moins cela, pour mille de son propre prix
};

/** Le reglage d'un vendeur pour un bien. 32 octets, tries par (bien, lieu). Le bien est sauvegarde par son nom. */
struct FSimSellerPrice
{
	FLocationId Place;
	int32      Price = 0;                // deniers l'unite : ce qu'il lui faut, avant de marchander
	int32      Offer = 0;                // ce qu'il a a vendre, au dernier compte
	FGoodIndex Good;
	uint16     Adjust = 1000;            // son experience, 700 a 1300
	uint16     Expect[4] = {};           // ce qu'il pense vendre par semaine, par saison, en SEIZIEMES
	uint16     Sold = 0;                 // cette semaine
	uint16     Refused = 0;              // on lui en a demande, il n'en avait pas
};
static_assert(sizeof(FSimSellerPrice) == 32, "FSimSellerPrice : 32 octets");

/** Un etal, et un panier. Les biens y sont VRAIMENT : ils ont quitte la maison, et ils y reviendront a pied. */
struct FSimStall
{
	FLocationId Place;                   // la maison ou l'atelier
	FNpcId      Who;
	int32       Day = 0;
	TArray<FSimStockLine> Stock;         // a vendre
	TArray<FSimStockLine> Basket;        // achete
};

struct FMarketStats                      // jamais sauvegarde
{
	int64 Days = 0, Visits = 0, Stalls = 0;
	int64 Haggles = 0, Agreed = 0, Failed = 0, Small = 0, RefusedEnemy = 0;
	int64 Sales = 0, SalesMoney = 0, DomainMoney = 0, DomainKg = 0, ShareSum = 0;
	int64 AtDoor = 0, AtMarket = 0, Pedlar = 0, Barters = 0, BarterCoins = 0, NoStock = 0, Dear = 0;
	FFraudStats Fraud;
	TMap<FName, TArray<int32>> Idle;     // par type d'atelier, les jours : etageres pleines, pas rentable, au travail, matiere introuvable, trop chere, caisse vide, pas encore cherchee
	FString Story;                       // un marchandage complet, pour le rapport
	FString BarterStory;
};

// ---------- Marchander : une fonction pure ----------
struct FHaggle
{
	bool  bDeal = false;
	int32 Price = 0;
	int32 Rounds = 0;
	int32 Ask[4] = {}, Bid[4] = {};      // ce qui s'est dit, tour par tour
};
/** S : le moins que le vendeur accepte. L : le plus que l'acheteur donne. Jamais dit a l'autre. */
VOXELAISIMULATIONMODULE_API FHaggle HaggleOver(const FMarketRules& Rules, int32 S, int32 L, int32 SellerYields, int32 BuyerYields);

// ---------- Troquer : une fonction pure aussi ----------
struct FBarterGood
{
	FGoodIndex Good;
	int64 ToBuyer = 0;                   // ce que l'unite vaut pour celui qui la donne
	int64 ToSeller = 0;                  // et pour celui qui la recoit
	int32 Max = 0;
};
struct FBarter
{
	bool  bDeal = false;
	int32 Quantity[3] = {};
	int64 Coins = 0;                     // l'argent complete la difference
};
/** Least : ce qu'il faut au vendeur. Worth : ce que le tout vaut pour l'acheteur. Trois biens au plus, le plus en trop d'abord. */
VOXELAISIMULATIONMODULE_API FBarter BarterOver(const FMarketRules& Rules, int64 Least, int64 Worth, int64 Purse, TConstArrayView<FBarterGood> Goods);

VOXELAISIMULATIONMODULE_API bool MarketOn(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API bool HiresOn(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API bool IsRestDay(const FSimWorld& World, int64 Day);
VOXELAISIMULATIONMODULE_API bool IsMarketDay(const FSimWorld& World, int64 Day);

/** Ce qu'un bien coute a faire, en deniers : matieres, temps, marge. Derive du catalogue. */
VOXELAISIMULATIONMODULE_API void    RebuildBasePrices(FSimWorld& World);
/** Le prix ordinaire d'un bien au village : la moyenne des vendeurs, la semaine passee. Sert a estimer, jamais a vendre. */
VOXELAISIMULATIONMODULE_API int64   GoingPrice(const FSimWorld& World, FGoodIndex Good);
VOXELAISIMULATIONMODULE_API int32   FindSeller(const FSimWorld& World, FLocationId Place, FGoodIndex Good);

struct FMarketFind { FLocationId Place; int32 Ask = 0; int32 Offer = 0; };
/** Chez qui aller pour ce bien ? Quatre vendeurs au plus. bStalls : sur la place, aujourd'hui. */
VOXELAISIMULATIONMODULE_API FMarketFind MarketFind(const FSimWorld& World, FLocationId Buyer, FGoodIndex Good, bool bStalls);

/** Le plus qu'il donnerait, selon son besoin. Secret : jamais dit au vendeur. */
VOXELAISIMULATIONMODULE_API int64   BuyerLimit(const FSimWorld& World, FGoodIndex Good, int32 Urgency);

/** 0 : vide. 1000 : quatre semaines de ventes d'avance, inutile d'en refaire. */
VOXELAISIMULATIONMODULE_API int32   ShopFillPerMille(const FSimWorld& World, const FSimLocation& Shop, const FSimJobCatalogDef& Job, const FSimRecipeDef& Recipe);

VOXELAISIMULATIONMODULE_API void    AddMarketOptions(const FSimWorld& World, const FNpcRecord& Record, const FHomeFood& Food, FActivityOptions& Options);
/** Depart : il charge. Fin : il achete. */
VOXELAISIMULATIONMODULE_API void    MarketLeave(FSimWorld& World, FNpcId Npc, FLocationId Place);
VOXELAISIMULATIONMODULE_API int32   MarketShop(FSimWorld& World, FNpcId Npc, FLocationId Place);
VOXELAISIMULATIONMODULE_API const FSimStall* StallToFetch(const FSimWorld& World, FLocationId Place);
/** Une course : rapporter l'etal, ou acheter chez quelqu'un. Renvoie les grammes portes. */
VOXELAISIMULATIONMODULE_API int32   MarketErrand(FSimWorld& World, FLocationId Via, FLocationId Destination, int32 LoadG);

VOXELAISIMULATIONMODULE_API void    MarketVillageDay(FSimWorld& World);
VOXELAISIMULATIONMODULE_API void    ResolveMarketGoods(FSimWorld& World);
VOXELAISIMULATIONMODULE_API bool    ValidateMarket(const FSimWorld& World, FString& OutError);
VOXELAISIMULATIONMODULE_API FString DescribeMarket(const FSimWorld& World);
/** Ou est l'argent : foyers, ateliers, domaine, etals. */
VOXELAISIMULATIONMODULE_API FString DescribeMoney(const FSimWorld& World);
/** Debug : un marchandage complet, limites comprises. Rien n'est vendu. */
VOXELAISIMULATIONMODULE_API FString DescribeHaggle(const FSimWorld& World, FNpcId Seller, FNpcId Buyer, FGoodIndex Good, int32 Urgency = 700);

VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimSellerPrice& P);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimStall& S);
