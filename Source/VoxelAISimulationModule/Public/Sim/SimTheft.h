#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"
#include "Catalog/SimCatalog.h"
#include "Sim/SimMind.h"
#include "Sim/SimEconomy.h"

struct FSimWorld;

// =====================================================================
//  Phase 9A, sections 5.5 et 6 : voler et saccager.
//
//  Voler n'existe comme option QUE s'il y a un motif : la faim, l'appat du gain ou un grief. Elle est alors comparee au
//  glanage, a l'aumone, a l'aide et au travail, comme tout le reste.
//  Rien ne se cree : une chose volee passe d'une maison a l'autre (SimStock::Move, PayMoney), une chose detruite est notee
//  perdue dans le Ledger. La victime ne sait que ce qu'elle constate : FSimMissing ne porte AUCUN nom.
// =====================================================================

// Ce que le voleur garde chez lui. World.Loot, trie par Holder. Le grain mange disparait, et sa trace aussi.
struct FSimLoot
{
	FNpcId      Holder;
	FLocationId From;
	int32       Day = 0;
	int32       Quantity = 0;
	FName       Good;                  // le nom : un indice change avec le catalogue
};

// Un manque que le foyer va constater au matin. World.Missing : quelques lignes, videes chaque jour.
struct FSimMissing
{
	FLocationId Home;
	int32       Day = 0;
	int32       Quantity = 0;
	FName       Good;                  // vide : de l'argent
	uint8       bBroken = 0;           // saccage, pas vol
};

struct FTheftRules
{
	int32 MinAge = 16;
	int32 HungryBelowDays = 3;         // moins de trois jours de vivres
	int32 HungerTakeDays = 4;          // [P] un affame prend quelques jours de nourriture
	int32 GreedMoney = 70, GreedHonour = 30;
	int32 GreedPerMille = 10;          // [P] chance par jour qu'un cupide y songe : quelques fois par an. La cupidite peut dominer la faim (decision de l'utilisateur)
	int32 HabitPerTheft = 50, HabitMax = 400;   // le frein moral s'use
	int32 FearPerMille = 150;          // [P] la peur d'etre pris, courage moyen
	int32 Homes = 6;                   // maisons envisagees au plus
	int32 Minutes = 30;
	int32 WaitDays = 3;                // [P] il ne recommence pas le lendemain
	int32 FieldMinKg = 20, FieldMaxKg = 60;
	int32 WakePerMille = 80;           // [P] un dormeur se reveille. 150 avant la 10C, mais les dormeurs n'etaient alors jamais comptes
	int32 WrongPerMille = 60;          // il se trompe sur qui veille dans la maison
	int32 ScaredHungryDays = 12, ScaredDays = 90;   // surpris, il se tient tranquille
	int32 CaughtFightPerMille = 200;   // [P] surpris, il se bat
	int32 GreedMoneyPerMille = 100;    // [P] la part de la bourse qu'il ose prendre
	int32 LootDays = 60;               // apres, le butin est mange, vendu ou confondu avec le reste
	int32 SuspectOpinion = -15;        // [P] il n'accuse que quelqu'un qu'il n'aime pas ; sinon, ce sont les souris
	int32 CropMin = 50, CropMax = 200, GrainMin = 100, GrainMax = 300;   // saccage, en pour mille
};

struct FTheftStats
{
	int64 Tried = 0, Done = 0, Empty = 0, Surprised = 0, Fights = 0;
	int64 ByHunger = 0, ByGreed = 0, ByGrudge = 0;      // vols reussis, par motif
	int64 Noticed = 0, Unnoticed = 0, Blamed = 0;
	int64 GrainKg = 0, Portions = 0, Tools = 0, Money = 0;
	int64 CropSpoiledKg = 0, GrainSpoiledKg = 0, ToolsBroken = 0;
};

/** Le foyer remarque-t-il ? Un petit vol peut rester inconnu pour toujours. Pur. */
VOXELAISIMULATIONMODULE_API bool TheftNoticed(int32 Taken, int32 StockBefore, int32 Discipline);
/** Le frein moral, 0 a 1000 : honneur et foi, uses par l'habitude, divises par la faim. Pur. */
VOXELAISIMULATIONMODULE_API int32 TheftMoral(const FTheftRules& Rules, int32 Honour, int32 Faith, int32 PastThefts, bool bHungry, bool bChildHungry);

VOXELAISIMULATIONMODULE_API void AddTheftOptions(const FSimWorld& World, const FNpcRecord& Record, const FHomeFood& Food, FActivityOptions& Options);
/** Fin de l'activite Steal. bField : dans son champ (Via valide), sinon dans la maison. Renvoie ce qu'il emporte. */
VOXELAISIMULATIONMODULE_API int32 ExecuteStealEnd(FSimWorld& World, FNpcId Thief, FLocationId Where, bool bField);
/** Etape 3 d'un grief : recolte, grain ou outil, selon ce qu'il y a. Faux : rien a abimer. */
VOXELAISIMULATIONMODULE_API bool ExecuteSabotage(FSimWorld& World, FNpcId Author, FNpcId Target);
/** Chaque nuit : les foyers constatent, les vieux butins s'effacent. */
VOXELAISIMULATIONMODULE_API void TheftVillageDay(FSimWorld& World);

/** Phase 9C : le coup d'un joueur, note pour la mesure. */
VOXELAISIMULATIONMODULE_API void NotePlayerBlow(FSimWorld& World, FNpcId Player, FNpcId Victim, FLocationId Where);
VOXELAISIMULATIONMODULE_API bool ValidateTheft(const FSimWorld& World, FString& OutError);
VOXELAISIMULATIONMODULE_API FString DescribeTheft(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimLoot& L);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimMissing& M);
