#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"
#include "Catalog/SimCatalog.h"

struct FSimWorld;
struct FSimLocation;

// =====================================================================
//  Phase 10E, section 27 : l'atelier d'un joueur.
//
//  Il achete un atelier qui existe : ses murs, ses outils, son stock et sa caisse. Ceux qui y travaillent restent. Ils suivent ses
//  consignes quand il n'est pas la, jusqu'a la fin des matieres ou de la caisse. Sans paie pendant deux semaines, ils partent.
//  L'atelier paie la taxe du marche, du moulin et du four comme les autres, et un loyer au seigneur chaque semaine.
//
//  WorkshopCheck lit un batiment construit en voxels. Il est pur : une fonction lui dit ce qui est plein. Le jeu lui donne le
//  vrai monde, les essais lui donnent un dessin.
// =====================================================================

struct FSimPlayerShop                    // World.PlayerShops, une ligne par atelier
{
	FNpcId Player;
	FLocationId Place;
	FName  Make;                         // consigne : quoi fabriquer. Vide : comme avant
	int32  UpTo = 0;                     // et jusqu'a combien en rayon. 0 : sans limite
	int32  Reserve = 0;                  // ce que l'on ne vend pas, par bien
	int32  PricePerMille = 1000;         // son prix, autour de celui de l'atelier
	int32  SinceDay = 0;
	int32  UnpaidDays = 0;               // jours de suite sans un salaire en caisse
	int32  RentLate = 0;                 // semaines
	int64  Wages = 0, Sales = 0, Rent = 0;   // depuis sa derniere visite
	int32  Left = 0;                     // employes partis depuis sa derniere visite
};

struct FPlayerShopRules
{
	int32 GoodwillDays = 30;             // journees de salaire, en plus de ce que l'atelier contient
	int32 RentDays = 1;                  // par semaine
	int32 RentLateMax = 4;
	int32 UnpaidMax = 14;
	int32 PriceMin = 500, PriceMax = 2000;
	int32 LordOpinion = -20;             // en dessous, le seigneur dit non
};

enum class EShopAnswer : uint8 { Ok = 0, NotAShop, Taken, Outlaw, LordRefuses, TooPoor, Count };

VOXELAISIMULATIONMODULE_API int64 PlayerShopPrice(const FSimWorld& World, FLocationId Place);          // 0 : pas a vendre
VOXELAISIMULATIONMODULE_API EShopAnswer PlayerBuysShop(FSimWorld& World, FNpcId Player, FLocationId Place);
VOXELAISIMULATIONMODULE_API bool  PlayerLeavesShop(FSimWorld& World, FNpcId Player, FLocationId Place);
VOXELAISIMULATIONMODULE_API bool  PlayerShopOrders(FSimWorld& World, FNpcId Player, FLocationId Place, FName Make, int32 UpTo, int32 Reserve, int32 PricePerMille);
/** Positif : il prend dans la caisse ; negatif : il y met. Renvoie ce qui a vraiment bouge. */
VOXELAISIMULATIONMODULE_API int64 PlayerShopCash(FSimWorld& World, FNpcId Player, FLocationId Place, int64 Deniers);
/** Le resume a son retour, puis les compteurs repartent de zero. */
VOXELAISIMULATIONMODULE_API FString PlayerShopReport(FSimWorld& World, FNpcId Player, FLocationId Place);

VOXELAISIMULATIONMODULE_API const FSimPlayerShop* FindPlayerShop(const FSimWorld& World, FLocationId Place);
VOXELAISIMULATIONMODULE_API void  PlayerShopSold(FSimWorld& World, FLocationId Place, int64 Deniers);
VOXELAISIMULATIONMODULE_API void  PlayerShopPaid(FSimWorld& World, FLocationId Place, int64 Wage);
VOXELAISIMULATIONMODULE_API void  PlayerShopDay(FSimWorld& World);
VOXELAISIMULATIONMODULE_API bool  ValidatePlayerShops(const FSimWorld& World, FString& OutError);
VOXELAISIMULATIONMODULE_API FString DescribePlayerShops(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API void  SerializePlayerShop(FArchive& Ar, FSimPlayerShop& S);

// ---------------------------------------------------------------------
//  Reconnaitre un batiment construit : au SOL, a partir de l'enseigne
// ---------------------------------------------------------------------
enum class EWorkshopFault : uint8 { None = 0, NoFloor, TooBig, NoWalls, TooSmall, Count };

struct FWorkshopRules
{
	int32 CellCm = 20;
	int32 HeadCells = 10;                // 2 m libres
	int32 RoofCells = 30;                // un toit a moins de 6 m
	int32 MaxCells = 10000;              // 400 m2
	int32 MinCells = 300;                // 12 m2
	int32 OpenPerMille = 200;            // au bord, la part qui donne dehors
};

struct FWorkshopZone
{
	EWorkshopFault Fault = EWorkshopFault::NoFloor;
	TArray<FIntVector> Cells;            // le sol trouve, trie
	int32 Edge = 0, Open = 0;            // cellules de bord ; celles qui donnent sur un sol sans toit
	FIntVector Where = FIntVector::ZeroValue;   // ou regarder, quand quelque chose manque
	double SquareMeters = 0.0;
};

/** Solid(x, y, z) : cette cellule de 20 cm est-elle pleine ? Start : une cellule libre, sous l'enseigne, vers l'interieur. */
VOXELAISIMULATIONMODULE_API FWorkshopZone WorkshopCheck(const FWorkshopRules& Rules, const FIntVector& Start, TFunctionRef<bool(const FIntVector&)> Solid);
VOXELAISIMULATIONMODULE_API const TCHAR* WorkshopFaultText(EWorkshopFault Fault);
