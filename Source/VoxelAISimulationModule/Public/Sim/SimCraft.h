#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"
#include "Sim/SimEconomy.h"

struct FSimWorld;
struct FSimJobDef;

// =====================================================================
//  Phase 10A : de quoi vivre.
//  Metiers au pour mille, savoir-faire, qualite, betes, besoins nouveaux, choix du metier.
//  Coupee (bEnabled = false) : l'ancien tirage des metiers, et tout le reste de la phase 9, au bit pres.
// =====================================================================
struct FCraftRules
{
	bool  bEnabled = true;
	int32 EssentialFrom = 300;             // des 300 habitants : au moins un meunier, un forgeron, un guerisseur

	// --- Les besoins (section 8). Aucun ne tue directement : seule la faim le fait ---
	int32 ClothDays = 700, ShoeDays = 400; // un vetement, une paire, par personne
	int32 PotDays = 200, BarrelDays = 1500, FurnitureDays = 3000;   // par foyer
	int32 HeatBelowDeciC = 50;             // sous 5 degres, on chauffe
	int32 HeatWood = 2;
	int32 ColdNights = 3;                  // a partir de la, les petits et les vieux en souffrent
	int32 ColdFrailPerMille = 1200;        // letalite d'une maladie, moins de 5 ans et plus de 60
	int32 RagsFluPerMille = 1500;          // risque de grippe sans habits ni chaussures
	int32 PoorWeeks = 4;                   // un seul groupe d'aliments pendant un mois
	int32 PoorFoodPerMille = 1050;         // letalite d'une maladie
	int32 NoPotCookPerMille = 1200;        // la cuisine dure plus longtemps
	int32 LackSadness = 60;                // une fois par mois, pour les plus de 12 ans

	// Ce que la halle aime avoir en reserve, en plus de FEconomyRules::HallTargets. Valeur : pour mille de la reference du catalogue.
	TArray<FHallTarget> HallTargets = {
		{ TEXT("Farine"), 60, 900 }, { TEXT("Pain"), 60, 233 }, { TEXT("Viande"), 40, 300 }, { TEXT("ViandeSalee"), 20, 400 }, { TEXT("Fromage"), 40, 300 },
		{ TEXT("Foin"), 100, 100 }, { TEXT("Vache"), 1, 1000 }, { TEXT("Laine"), 15, 1000 }, { TEXT("Peau"), 2, 1000 }, { TEXT("Cuir"), 3, 1000 },
		{ TEXT("Argile"), 10, 1000 }, { TEXT("Planche"), 15, 1000 }, { TEXT("Drap"), 5, 1000 }, { TEXT("Vetement"), 6, 1000 }, { TEXT("Chaussures"), 8, 1000 },
		{ TEXT("Pot"), 6, 1000 }, { TEXT("Tonneau"), 2, 1000 }, { TEXT("Meuble"), 2, 1000 }, { TEXT("Sel"), 5, 1000 },
	};
};

namespace HomeLack { constexpr uint8 Cloth = 1, Shoes = 2, Pot = 4, Barrel = 8, Furniture = 16; }
namespace FoodGroup { constexpr uint8 Grain = 1, Vegetable = 2, Meat = 4, Dairy = 8, Drink = 16; }

// Ce qui s'use et manque dans une maison habitee. 16 octets, triees par maison.
struct FSimHomeNeeds
{
	FLocationId Home;
	uint16 Cloth = 0;                      // jours-personne depuis le dernier vetement use
	uint16 Shoes = 0;
	uint16 Days = 0;                       // jours, pour les pots, les tonneaux et les meubles
	uint8  Lack = 0;                       // HomeLack : ce qu'il faudrait racheter
	uint8  Week = 0;                       // FoodGroup : ce qui a ete mange cette semaine
	uint8  LastWeek = 0;
	uint8  PoorWeeks = 0;                  // semaines de suite avec un seul groupe
	uint8  Cold = 0;                       // nuits de suite sans feu, par grand froid
	uint8  Made = 0;                       // qualite (EQuality) des quatre premiers objets, deux bits chacun
};
static_assert(sizeof(FSimHomeNeeds) == 16, "FSimHomeNeeds : 16 octets");

struct FCraftStats { int64 Worn[5] = {}, Lacked[5] = {}, HeatWood = 0, ColdHomes = 0, HeatDays = 0, PoorHomeWeeks = 0, HomeWeeks = 0; };

inline constexpr int32 CraftOldJobs = 7;   // les metiers d'avant la phase 10 : les sept premiers, ordre fige

VOXELAISIMULATIONMODULE_API bool  CraftOn(const FSimWorld& World);
/** Ce metier existe-t-il dans ce monde ? Les metiers de la phase 10 n'existent pas si elle est coupee. */
VOXELAISIMULATIONMODULE_API bool  IsJobOpen(const FSimWorld& World, int32 JobIndex);
/** Combien de metiers on peut apprendre ou rever de faire : les premiers de la table. L'aventurier (0 place) n'en est pas. */
VOXELAISIMULATIONMODULE_API int32 NumOpenJobs(const FSimWorld& World);
/** Les places de chaque metier pour ce nombre d'habitants vivants. */
VOXELAISIMULATIONMODULE_API void  CountJobPlaces(const FSimWorld& World, int32 Inhabitants, TArray<int32>& OutPlaces);
VOXELAISIMULATIONMODULE_API const FSimHomeNeeds* FindHomeNeeds(const FSimWorld& World, FLocationId Home);
/** Chaque nuit : on use, on chauffe, on compte. */
VOXELAISIMULATIONMODULE_API void  CraftVillageDay(FSimWorld& World);
/** Un repas chez soi : ce qui n'a pas encore ete mange cette semaine d'abord. Invalide : la phase est coupee, ou plus rien. */
VOXELAISIMULATIONMODULE_API FGoodIndex CraftChooseFood(const FSimWorld& World, const FSimLocation& Home);
VOXELAISIMULATIONMODULE_API void  CraftNoteFood(FSimWorld& World, FLocationId Home, uint8 Group);
VOXELAISIMULATIONMODULE_API uint8 FoodGroupOf(const FSimWorld& World, FGoodIndex Good);
/** Letalite d'une maladie, en pour mille : froid, nourriture pauvre. 1000 si la phase est coupee. */
VOXELAISIMULATIONMODULE_API int32 CraftFrailPerMille(const FSimWorld& World, const FNpcRecord& R);
/** Risque d'attraper la grippe : sans habits, plus fort. */
VOXELAISIMULATIONMODULE_API int32 CraftFluPerMille(const FSimWorld& World, const FNpcRecord& R);
VOXELAISIMULATIONMODULE_API int32 CraftCookPerMille(const FSimWorld& World, FLocationId Home);
VOXELAISIMULATIONMODULE_API FString DescribeCraft(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API bool  ValidateCraft(const FSimWorld& World, FString& OutError);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimHomeNeeds& N);
/** Le journalier : celui qui n'a pas de place ailleurs. INDEX_NONE si la phase est coupee. */
VOXELAISIMULATIONMODULE_API int32 LabourerJob(const FSimWorld& World);
