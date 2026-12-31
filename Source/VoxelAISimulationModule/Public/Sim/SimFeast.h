#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"
#include "Sim/SimMind.h"

struct FSimWorld;
struct FSimDate;

// =====================================================================
//  Les fetes (phase 11D, 21). De la vraie nourriture et de la vraie boisson, prises chez ceux qui paient.
//  Une fete est UN calcul de groupe, comme la ceremonie : chacun choisit d'y venir, puis tout se regle en une boucle.
// =====================================================================
enum class EFeast : uint8                    // SAUVEGARDE. L'ordre est aussi la priorite, du plus grand au plus petit
{
	None = 0, School = 1, Court = 2, Harvest = 3, Sowing = 4, LongNight = 5, Wedding = 6, Return = 7, Birth = 8, Funeral = 9, Count
};
enum class EContest : uint8 { None = 0, Tournament = 1, Joust = 2, Riddles = 3, Race = 4, Count };

struct FSimFeast
{
	int32       Day = 0;                     // 0 : aucune ce soir
	FLocationId Place;
	FLocationId Host;                        // le foyer qui paie ; invalide : le lieu sacre
	FNpcId      For;                         // le marie, l'enfant, le mort, celui qui revient
	uint8       Kind = 0;
	TArray<FNpcId> Guests;                   // une fete de famille : les invites, tries. Vide : tout le village
};
struct FSimFeastAsk { FNpcId For; int32 Day = 0; uint8 Kind = 0; };

struct FSimFeasts
{
	FSimFeast Tonight;
	TArray<FSimFeastAsk> Asked;              // les fetes de famille qui attendent leur soir
	int32 LastDay = 0;
	uint8 LastKind = 0, LastContest = 0;
	int32 RulerSince = 0;                    // pour voir qu'un souverain a change
};

struct FFeastRules
{
	bool  bEnabled = true;
	int32 FromMinute = 16 * 60 + 30, LastMinute = 19 * 60 + 30, EndMinute = 21 * 60 + 30;
	int32 DearthBelow = 350;                 // GrainPlenty : en dessous, on reduit ou on annule
	int32 HomeDays = 45;                     // un foyer qui a moins de vivres ne donne rien
	int32 GuestsMax = 40;
	int32 AskDays = 10;                      // au-dela, la fete n'a plus de sens
	int32 ProudFrom = 45;                    // d'ambition : il fete quand meme, et il emprunte
	int32 BrawlPerMille = 60;                // deux personnes qui se haissent, et du vin
	int32 ContestMin = 4, ContestMax = 8;
};

struct FFeastStats
{
	int32 Held[(int32)EFeast::Count] = {};
	int32 Cancelled = 0, Reduced = 0, Present = 0, Debts = 0, Shamed = 0, Brawls = 0, Contests[(int32)EContest::Count] = {};
	int64 Portions = 0, Drinks = 0, Owed = 0;
	FString Story, Contest;
};

VOXELAISIMULATIONMODULE_API bool FeastsOn(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API void AskFeast(FSimWorld& World, EFeast Kind, FNpcId For);
VOXELAISIMULATIONMODULE_API void AddFeastOptions(const FSimWorld& World, const FNpcRecord& Record, FActivityOptions& Options);
VOXELAISIMULATIONMODULE_API void ExecuteFeast(FSimWorld& World);
VOXELAISIMULATIONMODULE_API void FeastVillageDay(FSimWorld& World, const FSimDate& Date);
/** Le vainqueur parmi ceux-ci. Les combats regles passent par IFightResolver : personne n'y est blesse. */
VOXELAISIMULATIONMODULE_API FNpcId HoldContest(const FSimWorld& World, EContest Kind, TConstArrayView<FNpcId> Who);
/** Ceux qui se mesureront ce soir, du plus hardi au moins hardi, et a quoi. None : pas de concours. Lecture seule. */
VOXELAISIMULATIONMODULE_API void FeastContenders(const FSimWorld& World, EContest& OutKind, TArray<FNpcId>& Out);
VOXELAISIMULATIONMODULE_API void SerializeFeasts(FArchive& Ar, FSimWorld& World);
VOXELAISIMULATIONMODULE_API bool ValidateFeasts(const FSimWorld& World, FString& OutError);
VOXELAISIMULATIONMODULE_API FString DescribeFeasts(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API const TCHAR* FeastName(EFeast Kind);
VOXELAISIMULATIONMODULE_API const TCHAR* ContestName(EContest Kind);
