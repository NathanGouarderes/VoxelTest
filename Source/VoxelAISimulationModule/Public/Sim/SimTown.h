#pragma once

#include "CoreMinimal.h"
#include "Sim/SimPlaces.h"

struct FSimWorld;
struct FSimDate;

// =====================================================================
//  Les autres villes, resumees (phase 10D) : une population, une caisse, un stock et un prix par bien.
//
//  Personne n'y est simule. Une ville fabrique, mange, et commerce avec ses voisines une fois par jour.
//  Rien n'est magique : ses biens passent par le meme registre que ceux du village, son argent est compte dans TotalMoney.
//  La liste vient de la configuration (le plan du monde, ou le banc). Vide : aucune ville, exactement la phase 10C.
// =====================================================================

struct FTownSeed                         // ce que le monde sait d'une ville a la creation
{
	int32     Id = 0;
	FIntPoint Meters = FIntPoint::ZeroValue;
	int32     People = 0;                // avec sa campagne, qui n'est pas affichee
	TArray<FIntPoint> Road;              // du village a la ville, en metres. Vide : tout droit
};

struct FTownRules
{
	bool  bEnabled = true;
	int32 MoneyPerHead = 18000;          // comme le village : 13 600 000 deniers pour 750 habitants
	int32 FieldSpread = 150;             // une ville recolte de 850 a 1150 pour mille de ce qu'elle mange
	int32 YearSpread = 200;              // et chaque annee, plus ou moins
	int32 CraftSpread = 400;             // les objets : l'une en fait trop, l'autre pas assez
	int32 ReserveDays = 90;              // un stock ordinaire, pour un objet
	int32 GrainReserveDays = 120;        // du grain, en plus des jours jusqu'a la moisson
	int32 HarvestFirstDay = 212, HarvestDays = 45;
	int32 PriceMin = 400, PriceMax = 4000;
	int32 PriceStep = 100;               // il fait un dixieme du chemin par jour
	int32 LevelMin = 300, LevelMax = 2000;
	int32 Neighbours = 3;
	int32 CarryPerMilleKm = 3;           // ce que coute un kilometre, pour mille de la valeur du ble
	int32 FlowPerMille = 20;             // par jour, de l'ecart de stock
};

struct FSimTown
{
	int32     Id = 0;
	FIntPoint Meters = FIntPoint::ZeroValue;
	int32     People = 0;
	int64     Money = 0;
	FName     Country;
	int32     RoadM = 0;                 // longueur de la route jusqu'au village
	TArray<FIntPoint> Road;
	TArray<int32> Stock;                 // PARALLELE aux biens du catalogue. Sauvegarde par nom
	TArray<int32> Price;                 // pour mille du prix ordinaire
	// ---------- Derive ----------
	TArray<int32> Near;                  // les villes les plus proches
};

struct FTownStats { int64 Made = 0, Used = 0, Flows = 0, FlowMoney = 0, HungryDays = 0; };

VOXELAISIMULATIONMODULE_API bool  TownsOn(const FSimWorld& World);
/** Ce que mille habitants usent ou mangent en un an. 0 : ce bien ne voyage pas. */
VOXELAISIMULATIONMODULE_API int32 TownNeedPerThousand(FName Good);
/** Une seule fois, quand le village a ses stocks. Compte tout dans le registre et dans InitialMoneyTotal. */
/** Les villes naissent avec la vie quotidienne : leur argent et leurs greniers existaient deja. */
void TownOnDailyLifeEnabled(FSimWorld& World);
VOXELAISIMULATIONMODULE_API void  SeedTowns(FSimWorld& World, TConstArrayView<FTownSeed> Seeds);
VOXELAISIMULATIONMODULE_API void  RebuildTowns(FSimWorld& World);
VOXELAISIMULATIONMODULE_API void  TownVillageDay(FSimWorld& World, const FSimDate& Date);
VOXELAISIMULATIONMODULE_API int64 TownMoney(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API int32 TownNearest(const FSimWorld& World);

/** La porte du commerce. Une ville resumee en est une ; une vraie ville simulee en sera une autre (phase 14). Le marchand ne voit pas la difference. */
class ITownMarket
{
public:
	virtual ~ITownMarket() = default;
	virtual int64 AskOf(FGoodIndex Good) const = 0;                    // ce que l'unite coute ici
	virtual int64 BidOf(FGoodIndex Good) const = 0;                    // ce qu'on en donne ici
	/** Du lieu vers la ville, ou l'inverse. Rend ce qui a vraiment change de mains : la caisse et le stock limitent. */
	virtual int32 SellTo(FSimLocation& Cart, FGoodIndex Good, int32 Quantity) = 0;
	virtual int32 BuyFrom(FSimLocation& Cart, FGoodIndex Good, int32 Quantity) = 0;
};

class VOXELAISIMULATIONMODULE_API FSummaryTownMarket : public ITownMarket
{
public:
	FSummaryTownMarket(FSimWorld& InWorld, int32 InTown) : World(InWorld), Town(InTown) {}
	virtual int64 AskOf(FGoodIndex Good) const override;
	virtual int64 BidOf(FGoodIndex Good) const override;
	virtual int32 SellTo(FSimLocation& Cart, FGoodIndex Good, int32 Quantity) override;
	virtual int32 BuyFrom(FSimLocation& Cart, FGoodIndex Good, int32 Quantity) override;
private:
	FSimWorld& World;
	int32 Town;
};

/** Des villes inventees, pour le banc et les essais : toujours les memes pour une graine. */
VOXELAISIMULATIONMODULE_API TArray<FTownSeed> MakeTestTowns(uint64 Seed, FIntPoint Center, int32 Count);
VOXELAISIMULATIONMODULE_API FString DescribeTowns(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API bool    ValidateTowns(const FSimWorld& World, FString& OutError);
VOXELAISIMULATIONMODULE_API void    SerializeTownBlock(FArchive& Ar, FSimWorld& World);
