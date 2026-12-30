#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"

struct FSimWorld;
struct FSimActivityChoice;

// =====================================================================
//  Phase 9C, sections 15 et 16 : hors du village.
//
//  Un banni CHOISIT. Rester : il vit dans un camp, un lieu de type Camp ajoute a la fin de World.Locations, il glane, il vole,
//  les siens l'aident en cachette. Partir : son dossier reste, vivant, avec State.bPresent = false ; plus rien ne le simule.
//  Sa bourse part avec lui : World.MoneyAway. TotalMoney la compte, donc l'argent reste constant.
//
//  Une bande n'est pas un objet : c'est l'ensemble de ceux qui partagent le meme camp.
// =====================================================================

struct FSimOutlaw                      // World.Outlaws, par ordre d'arrivee
{
	FNpcId      Npc;
	FLocationId Camp;                  // invalide : parti pour de bon
	FLocationId OldHome;
	int32       SinceDay = 0;
	int32       SeenDay = -1;          // reconnu au village ce jour-la : on le poursuivra
	uint8       bKilled = 0;           // condamne pour un meurtre
	uint8       SeenCount = 0;         // ce mois-ci
};

struct FOutlawRules
{
	bool  bEnabled = true;             // faux : le bannissement devient quatre-vingt-dix jours de cachot (9B)
	int32 BandMax = 6;
	int32 CampMin = 300, CampMax = 1500, CampTries = 40;
	int32 StayBase = 400, StayPerKin = 30, LeaveBase = 400;
	int32 ForageMinutes = 240, ForageSummer = 2, ForageWinter = 1;   // [P] rations par sortie, au plus
	int32 NightTheft = 150;            // [P] par nuit, quand le camp n'a plus deux jours de vivres
	int32 HelpPerMille = 500, HelpOpinion = 40, HelpPortions = 10;   // [P] par semaine
	int32 ChaseBase = 300, ChasePerSergeant = 100;
	int32 HuntSeen = 2;                // vus deux fois dans le mois : une battue
	int32 AnnulDays = 360;             // parti depuis un an : son conjoint est libre
};

struct FOutlawStats
{
	int64 Banished = 0, Stayed = 0, Left = 0, LeftLater = 0, Joined = 0, Surrendered = 0, Betrayed = 0, Caught = 0, Escaped = 0, Hunts = 0, Helped = 0, Foraged = 0, DiedOut = 0, Pardoned = 0;
};

VOXELAISIMULATIONMODULE_API bool OutlawsOn(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API const FSimOutlaw* FindOutlaw(const FSimWorld& World, FNpcId Npc);   // au camp ; nullptr s'il est parti
/** Faux : impossible (les hors-la-loi sont coupes) ; a l'appelant de trouver une autre peine. */
VOXELAISIMULATIONMODULE_API bool BanishNpc(FSimWorld& World, FNpcId Npc, bool bKilled);
VOXELAISIMULATIONMODULE_API FSimActivityChoice OutlawActivity(const FSimWorld& World, const FNpcRecord& R);
VOXELAISIMULATIONMODULE_API int32 OutlawForageEnd(FSimWorld& World, FNpcId Npc);
VOXELAISIMULATIONMODULE_API void OutlawSeen(FSimWorld& World, FNpcId Npc);      // quelqu'un l'a reconnu
VOXELAISIMULATIONMODULE_API void OutlawCaught(FSimWorld& World, FNpcId Npc);    // phase 10D : des aventuriers le ramenent, au cachot
VOXELAISIMULATIONMODULE_API void OutlawVillageDay(FSimWorld& World);
VOXELAISIMULATIONMODULE_API bool ValidateOutlaws(const FSimWorld& World, FString& OutError);
VOXELAISIMULATIONMODULE_API FString DescribeOutlaws(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimOutlaw& O);
