#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"

struct FSimWorld;

// =====================================================================
//  Phase 9A, section 5.6 : le feu. SIMULATION SEULEMENT : aucun voxel n'est modifie.
//
//  Une maison brulee est inutilisable un temps ; une part du stock est perdue (notee dans le Ledger) ; l'argent, en metal,
//  survit. Le foyer dort et mange chez un hote, et mange donc le stock de son HOTE (comme une fuite de la phase 7).
//  Les accidents existent : sans eux, tout feu serait un crime evident.
//  Un incendie volontaire n'a lieu que dans une maison VIDE : personne, et surtout aucun enfant, n'en est la cible.
//
//  Pour le coeur voxel (Docs/PNJ_phase9_feu.md) : World.BurntHouses dit ou, depuis quand et jusqu'a quand.
// =====================================================================

struct FSimBurntHouse                  // World.BurntHouses, triees par Home
{
	FLocationId Home, Host;
	int32       StartMinute = 0;
	int32       UntilDay = 0;
	int32       LossPerMille = 0;      // ce que le feu a pris, une fois les seaux passes
};

struct FFireRules
{
	bool  bAccidents = true;
	int32 AccidentPerHouseYear = 1000; // [P] par million : une maison sur mille chaque annee
	int32 MinDays = 30, MaxDays = 120;
	int32 LossMin = 200, LossMax = 800;
	int32 HelpMeters = 120, MaxHelpers = 10, HelpOpinion = -20;
	int32 HelpPerMille = 60;           // [P] chaque paire de bras sauve 6 % de ce qui brulerait
	int32 SpreadMeters = 12, SpreadPerMille = 150, MaxSpread = 3;
	int32 BurnPerMille = 120, BurnFrailPerMille = 300;   // [P] endormi ; malade, alite ou moins de 7 ans
	int32 KillFrailPerMille = 60;      // [P]
	int32 ArsonPerMille = 80;          // [P] un sabotage sur douze, au plus, quand la maison est vide
	int32 ArsonForce = 600;
};

struct FFireStats { int64 Accidents = 0, Arsons = 0, Spread = 0, Burnt = 0, Dead = 0, Helpers = 0, LostUnits = 0, HomelessDays = 0; };

/** Met le feu. Renvoie faux si la maison brule deja ou n'en est pas une. */
VOXELAISIMULATIONMODULE_API bool StartFire(FSimWorld& World, FLocationId Home, bool bPeopleInside);
VOXELAISIMULATIONMODULE_API bool IsHouseEmpty(const FSimWorld& World, FLocationId Home);
VOXELAISIMULATIONMODULE_API const FSimBurntHouse* FindBurntHouse(const FSimWorld& World, FLocationId Home);
/** Phase 12A : une maison n'est plus habitable, sans incendie. Meme chemin : un hote, jusqu'a UntilDay. */
VOXELAISIMULATIONMODULE_API void LoseHome(FSimWorld& World, FLocationId Home, int32 UntilDay, int32 LossPerMille);
/** Chaque nuit : accidents, maisons reparees, hotes disparus. */
VOXELAISIMULATIONMODULE_API void FireVillageDay(FSimWorld& World);
VOXELAISIMULATIONMODULE_API bool ValidateFires(const FSimWorld& World, FString& OutError);
VOXELAISIMULATIONMODULE_API FString DescribeFires(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimBurntHouse& H);
