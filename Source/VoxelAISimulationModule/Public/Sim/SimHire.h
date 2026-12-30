#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"
#include "Sim/SimPlaces.h"
#include "Sim/SimMind.h"

struct FSimWorld;

// =====================================================================
//  Travailler pour quelqu'un (phase 10B, section 15).
//
//  Le salaire n'est ecrit nulle part. Deux limites, et un marchandage :
//      le patron   : ce que cette journee lui rapporte (la recolte sauvee, ou le confort d'un riche)
//      l'employe   : ce qu'il gagnerait autrement, au moins de quoi manger
//  A la moisson, chaque champ veut des bras et chaque paysan en a besoin chez lui : les deux limites montent, le salaire aussi.
// =====================================================================
enum class EHireKind : uint8             // SAUVEGARDE : ajouter a la fin
{
	Day = 0,                             // a la journee
	Year = 1,                            // a l'annee, nourri
	Apprentice = 2,                      // plus tard
	Soldier = 3,                         // phase 10C
	Count
};

struct FHireRules
{
	int32 MinAge = 12;                   // jamais avant : la regle ne se regle pas plus bas
	int32 MaxAge = 65;
	int32 RipeDays = 10;                 // un ble mur n'attend pas
	int32 WageMax = 2500;                // pour mille du salaire ordinaire : au-dela, il attend que le voisin ait fini
	int32 MaxHands = 3;                  // par foyer et par jour
	int32 LateFrom = 120;                // pour mille des jours restants : un orage, une fievre, et il ne finirait pas
	int32 Ask = 4;                       // la veille, a ceux qu'il connait
	int32 LookAt = 16;                   // demandeurs passes en revue
	int32 SeekBelowDays = 40;            // plus riche que cela, il ne cherche pas de journees
	int32 IdlePerMille = 300;            // ce que vaut sa journee s'il n'a rien a faire
	int32 PurseShare = 3;                // un patron n'engage pas plus d'un tiers de sa bourse
	int32 KnownDraw = 8;                 // patrons regardes sur la place

	int32 ServantFromDays = 150;         // un foyer qui a cent cinquante journees d'avance
	int32 ServantPurseDays = 400;        // et ce qu'il y met : sa bourse en quatre cents jours
	int32 ServantMax = 2;
	int32 ServantMaxAge = 30;            // on sert avant de se marier ; ensuite, seulement un veuf ou une veuve sans terre

	int32 WaitFromMinute = 5 * 60, WaitToMinute = 6 * 60 + 30, WaitMinutes = 60;
	int32 LeaveUnpaidDays = 3;
	int32 ServeMinutes = 240;
	int32 ServeWood = 4;                 // fagots rapportes : le reste du menage ne se compte pas en biens
	int32 MealKg = 1;

	// ---------- Le repos : un prix social, pas une interdiction ----------
	int32 RestCost = 700;                // pour mille du score, pour un devot vu de tous
	int32 RestOpinion = -5, RestDays = 30;
	int32 RestFaith = 60;                // en dessous, cela ne le choque pas
	int32 RestSeeM = 120;
	int32 StormMm = 10;                  // la moisson est excusee si cela menace
};

struct FSimHire                          // 24 octets, tries par employe
{
	FNpcId Boss;
	FNpcId Worker;
	int32  PayPerDay = 0;
	int32  UntilDay = 0;
	int32  LastPaidDay = 0;
	uint8  Kind = 0;
	uint8  Meals = 0;
	uint8  Worked = 0;                   // aujourd'hui
	uint8  Unpaid = 0;                   // journees faites et non payees
};
static_assert(sizeof(FSimHire) == 24, "FSimHire : 24 octets");

struct FSimSeeker { FNpcId Npc; int32 Least = 0; int32 bYear = 0; };   // cherche une journee : le moins qu'il accepte. bYear : il servirait un an. Trie
struct FSimWanted { FLocationId Home; int32 Worth = 0; int32 Hands = 0; };   // veut des bras aujourd'hui

struct FHireStats                        // jamais sauvegarde
{
	int64 Asked = 0, Known = 0, AtSquare = 0, Waits = 0, NoDeal = 0, Servants = 0;
	int64 Days = 0, Paid = 0, PaidGrain = 0, Owed = 0, Left = 0;
	int64 MonthDays[12] = {}, MonthPay[12] = {};                     // les journaliers seulement
	int64 RestSeen = 0;
	int64 MonthFields[12] = {}, MonthLate[12] = {}, MonthPoor[12] = {}, MonthWorth[12] = {};   // champs a travailler, en retard, trop pauvres pour payer
	int32 YoungestHired = 1000;
	FString Story;
};

VOXELAISIMULATIONMODULE_API const FSimHire* FindHire(const FSimWorld& World, FNpcId Worker);
/** Il travaille pour ce foyer : chez lui, il fait comme chez soi, et le grain n'est pas a lui. */
VOXELAISIMULATIONMODULE_API bool  IsHiredBy(const FSimWorld& World, FNpcId Worker, FLocationId Home);
VOXELAISIMULATIONMODULE_API void  HireWorked(FSimWorld& World, FNpcId Worker);
/** Fin de l'attente sur la place : un patron le prend, ou non. */
VOXELAISIMULATIONMODULE_API bool  HireAtDawn(FSimWorld& World, FNpcId Worker);
/** Fin d'une demi-journee chez son patron. */
VOXELAISIMULATIONMODULE_API int32 ServeEnd(FSimWorld& World, FNpcId Worker, FLocationId Place);
VOXELAISIMULATIONMODULE_API void  AddHireOptions(const FSimWorld& World, const FNpcRecord& Record, FActivityOptions& Options);

/** Ce que coute de travailler un jour de repos, pour mille du score. 1000 : rien. */
VOXELAISIMULATIONMODULE_API int32 RestDayPerMille(const FSimWorld& World, const FNpcRecord& Record, const FActivityOption& Option);
/** Il a travaille un jour de repos : qui l'a vu ? */
VOXELAISIMULATIONMODULE_API void  RestDaySeen(FSimWorld& World, FNpcId Worker, FRecipeIndex Recipe, FLocationId Place);

VOXELAISIMULATIONMODULE_API void    HireVillageDay(FSimWorld& World);
VOXELAISIMULATIONMODULE_API bool    ValidateHires(const FSimWorld& World, FString& OutError);
VOXELAISIMULATIONMODULE_API FString DescribeHires(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimHire& H);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimSeeker& S);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimWanted& W);
