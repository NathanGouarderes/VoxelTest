#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"

struct FSimWorld;
struct FSimDate;

// Phase 11C : cinq places. Monter demande trois ans, une place libre et un accord. Tomber demande un an.
// Le mariage n'eleve pas. Une seule ligne par personne qui n'est PAS du commun : les autres n'en ont pas.

/** SAUVEGARDE. Common n'est jamais ecrit. */
enum class ERank : uint8 { Destitute = 0, Common = 1, Notable = 2, Ruling = 3, Sovereign = 4, Count };
/** SAUVEGARDE. */
enum class ERankPath : uint8 { None = 0, Fortune = 1, Merit = 2, Service = 3, Birth = 4, Count };   // Service : clerge ou armee
enum class EFallCause : uint8 { None = 0, Debt = 1, Sentence = 2, Ruin = 3, Disgrace = 4, NoInheritance = 5, Count };

struct FSimRank
{
	FNpcId Npc;
	int32  SinceDay = 0;
	uint8  Rank = (uint8)ERank::Common;
	uint8  Path = 0;
	uint8  Good = 0;                     // annees de suite ou il a eu les moyens
	uint8  Bad = 0;                      // annees de suite ou il ne les a plus
};
static_assert(sizeof(FSimRank) == 12, "FSimRank : 12 octets");

struct FRankRules
{
	int32 NotablePerMille = 80;          // des adultes : les places
	int32 RiseYears = 3, FallYears = 1;
	int32 RichTimes = 6;                 // tant de fois la bourse ordinaire (4 au depart : trop de montees sur un siecle)
	int32 PoorPerMille = 100;            // en dessous de cette part de la bourse : sans rien
	int32 PoorFoodDays = 30;             // et moins de vivres que cela, et pas de terre
	int32 RuinFoodDays = 30;             // un notable est ruine sans argent NI reserves : une bourse vide apres un achat n'est pas une ruine
	int32 YoungestAt = 25;               // les cadets sans heritage glissent d'une place
	int32 Scorn = -15, ScornDays = 3650; // le mepris des anciens notables
};

struct FRankStats { int32 Rises = 0, Falls = 0, Born = 0, Died = 0, NotableFallBy[(int32)EFallCause::Count] = {}; int32 FallBy[(int32)EFallCause::Count] = {}; int64 CommonYears = 0, NotableYears = 0; FString Rise, Fall; };

/** Ce qu'il en est cette annee. Une fonction pure : trois ans de moyens pour monter, un an sans pour tomber. */
struct FRankView { ERank Rank = ERank::Common; int32 Good = 0, Bad = 0; bool bFreePlace = false, bAgreed = false; };
VOXELAISIMULATIONMODULE_API ERank NextRank(const FRankRules& Rules, const FRankView& View);

VOXELAISIMULATIONMODULE_API ERank RankOf(const FSimWorld& World, const FNpcRecord& Record);
VOXELAISIMULATIONMODULE_API void RankNewYear(FSimWorld& World);
VOXELAISIMULATIONMODULE_API const TCHAR* RankName(const FSimWorld& World, ERank Rank);
/** Phase 11E, pour la fiche : ses groupes, sa loyaute, son rang et ce qui lui manque pour monter. */
VOXELAISIMULATIONMODULE_API FString FormatRankSheet(const FSimWorld& World, FNpcId Id);
VOXELAISIMULATIONMODULE_API FString DescribeRanks(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API bool ValidateRanks(const FSimWorld& World, FString& OutError);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimRank& R);
