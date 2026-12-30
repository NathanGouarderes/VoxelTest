#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"
#include "Sim/SimPlaces.h"

struct FSimWorld;
struct FSimDate;

// =====================================================================
//  Les taxes et la disette (phase 10C).
//
//  Une taxe est un transfert vers la halle : pas un denier cree ni perdu. Qui ne peut pas payer DOIT (SimDebt.h) : rien n'est pris de force.
//  La peur de manquer est a chaque foyer. Elle nait de ce qu'il voit ; ce qu'il entend seulement ne depasse jamais RumourCap.
// =====================================================================
enum class ETaxKind : uint8 { Market, Mill, Oven, Home, Fine, Count };

struct FCrisisRules
{
	bool  bEnabled = true;               // coupe : ni inquietude, ni taxes nouvelles

	// ---------- L'inquietude, 0 a 1000, une fois par semaine ----------
	int32 RumourCap = 500;               // sans rien voir soi-meme
	int32 BuyFrom = 300;                 // il achete d'avance
	int32 KeepFrom = 300;                // il vend moins
	int32 FastFrom = 500;                // au-dela, un seul repas, le soir
	int32 AngerFrom = 700;               // il emprunte, il cache, il peut se lever
	int32 DespairFrom = 850;             // il songe a partir
	int32 KeepDays = 90;                 // de reserve en plus, a 1000

	// ---------- Garder son grain pour le vendre plus cher ----------
	int32 HoardMoney = 65;               // la valeur Argent de celui qui y pense
	int32 HoardPriceOver = 300;          // le prix a deja monte de tant, pour mille
	int32 ForceSaleOver = 800;           // au-dela, le seigneur peut ordonner la vente, payee
	int32 ForcePricePerMille = 1300;     // au prix ordinaire, plus cela

	// ---------- L'emeute ----------
	int32 RiotLeast = 8;                 // en dessous, ce n'est qu'une dispute devant la grange
	int32 RiotRestDays = 180;
	int32 RiotFoodDays = 14;             // ce que chaque foyer emporte au plus
	int32 RiotFineDays = 20;             // l'amende du meneur, en journees

	// ---------- Partir, arriver ----------
	int32 LeavePerMille = 120;           // par mois, pour un foyer sans terre au desespoir
	int32 ComePerMille = 80;             // par mois, s'il y a un toit vide et du pain
	int32 ComeWorryMax = 250;

	// ---------- Tricher sur l'impot ----------
	int32 CheatHonesty = -20;            // en dessous, il cache une vache
	int32 CaughtPerMille = 200;          // et par voisin qui ne l'aime pas, autant
	int32 FineTimes = 3;
};

struct FSimCrisis
{
	int32 LastRiotDay = -100000;
	int32 Riots = 0;
	int32 LastSize = 0;
	FNpcId LastLeader;
	FLocationId LastTarget;
};

struct FCrisisStats                      // jamais sauvegarde
{
	int64 Taxes[(int32)ETaxKind::Count] = {};
	int64 TaxOwed = 0, RiotKg = 0, ForcedKg = 0;
	int32 Hid = 0, HidCaught = 0, Hoarders = 0, Forced = 0, FamiliesLeft = 0, PeopleLeft = 0, FamiliesCame = 0, PeopleCame = 0, WorstWorry = 0;
	FString Riot, Tax;
};

/** Ce qu'un foyer sait, sans le monde autour. */
struct FWorryView
{
	int32 StockDays = 365, DaysToHarvest = 180;
	int32 PriceOverPerMille = 0;
	int32 FieldsPerMille = 1000;         // les champs des trois voisins, pour mille d'une annee ordinaire
	int32 Rumour = 0;                    // l'inquietude de ceux a qui il parle
	int32 Courage = 0;
};
VOXELAISIMULATIONMODULE_API int32 WorryFrom(const FCrisisRules& Rules, const FWorryView& View);
/** Combien se levent, si chacun attend d'en voir deja assez d'autres. Les seuils n'ont pas besoin d'etre tries. */
VOXELAISIMULATIONMODULE_API int32 RiotSize(TArray<int32> Thresholds);

VOXELAISIMULATIONMODULE_API bool  CrisisOn(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API int32 WorryOf(const FSimWorld& World, FLocationId Home);
VOXELAISIMULATIONMODULE_API bool  WithholdsGrain(const FSimWorld& World, FLocationId Home);
/** De From vers la halle, dans la limite de ce qu'il a. Rend ce qui est paye. */
VOXELAISIMULATIONMODULE_API int64 LordTax(FSimWorld& World, FSimLocation& From, ETaxKind Kind, int64 Value);
VOXELAISIMULATIONMODULE_API void  CrisisVillageDay(FSimWorld& World, const FSimDate& Date);
VOXELAISIMULATIONMODULE_API bool  FamilyLeaves(FSimWorld& World, FLocationId Home);
/** Une famille s'installe dans une maison vide (SimWorld.cpp). Faux si l'espace des identifiants est plein. */
VOXELAISIMULATIONMODULE_API bool  FamilyArrives(FSimWorld& World, FLocationId Home, int32& OutPeople);
VOXELAISIMULATIONMODULE_API FString DescribeCrisis(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API bool  ValidateCrisis(const FSimWorld& World, FString& OutError);
VOXELAISIMULATIONMODULE_API void  SerializeCrisisBlock(FArchive& Ar, FSimWorld& World);
