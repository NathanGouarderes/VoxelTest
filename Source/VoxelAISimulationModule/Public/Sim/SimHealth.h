#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"
#include "Sim/SimMind.h"

struct FSimWorld;

// =====================================================================
//  Phase 8B : les maladies et les soins.
//
//  Une maladie est une LIGNE de donnees (FHealthRules::Diseases) : en ajouter une ne demande aucun code.
//  Seuls les malades ont une ligne en memoire. Personne dans le jeu ne connait la contagion : l'incubation ne se voit pas,
//  on evite ceux que l'on VOIT malades.
// =====================================================================

enum class EIllnessSeverity : uint8 { Light = 0, Strong = 1, Grave = 2 };

struct FDiseaseDef
{
	const TCHAR* Name = TEXT("");
	int32 IncubationDays = 2;
	int32 DurationDays = 6;            // apres l'incubation
	int32 HomePerMille = 0;            // contagion par jour, meme maison
	int32 MeetPerMille = 0;            // contagion par rencontre
	int32 LethalChildPerMille = 0;     // moins de 15 ans, sans soin
	int32 LethalAdultPerMille = 0;
	bool  bLethalityByAge = false;     // la table distingue deja les ages : pas de majoration en plus
	int32 ImmunityDays = 0;            // 0 : aucune ; -1 : a vie
	int32 ArrivalEveryDays = 0;        // un voyageur l'apporte, en moyenne tous les N jours
	int32 SeasonFirstDay = 0;          // jours de l'annee ou elle arrive ET se transmet ; First > Last : a cheval sur le nouvel an
	int32 SeasonLastDay = 364;
	bool  bPlague = false;             // eteinte par bPlagueArrives = false (bancs de comparaison)
};

struct FHealthRules
{
	bool bEnabled = true;
	bool bPlagueArrives = true;
	// ORDRE FIGE : la position est sauvegardee. Ajouter a la fin. Grippe et dysenterie : aucune source, a documenter en phase 15.
	TArray<FDiseaseDef> Diseases;

	int32 StartImmunePerMille = 800;   // variole : part des plus de 15 ans deja immunises au debut
	int32 HungryPerMille = 1500;       // letalite si le malade a faim
	int32 FrailPerMille = 1500;        // moins de 5 ans, plus de 60
	int32 CaredPerMille = 600;         // letalite d'un malade nourri et veille deux heures par jour
	int32 LethalMaxPerMille = 900;
	int32 AvoidPerMille = 300;         // [P] on evite un malade que l'on voit : la rencontre n'a pas lieu
	int32 CareHoursPerDay = 2;
	int32 CareMinutes = 120;
	int32 CareMaxReads = 12;           // malades lus par decision
	int32 CarePerOpinion = 12;         // [P] envie de veiller : 12 par point d'opinion. Un parent (40 et plus) passe devant, un inconnu ne vient pas
	int32 CareDistanceMeters = 150;    // [P] a cette distance, l'envie d'y aller est divisee par deux
	int32 WorkPerMille[3] = { 700, 300, 0 };   // rendement : leger, fort, grave

	VOXELAISIMULATIONMODULE_API FHealthRules();
};

// Un malade. 16 octets.
struct FSimIllness
{
	FNpcId Npc;
	uint8  Disease = 0;                // position dans FHealthRules::Diseases
	uint8  Severity = 0;               // EIllnessSeverity
	uint8  CareHours = 0;              // heures de soin recues en tout
	uint8  CareToday = 0;              // heures promises aujourd'hui (remis a zero chaque nuit)
	int32  StartMinute = 0;            // la contagion ; la maladie se voit apres l'incubation
	int32  EndMinute = 0;              // l'evenement IllnessEnd qui vaut encore
};
static_assert(sizeof(FSimIllness) == 16, "FSimIllness : 16 octets");

struct FSimImmunity
{
	FNpcId Npc;
	uint8  Disease = 0;
	uint8  Pad[3] = {};
	int32  UntilDay = 0;               // MAX_int32 : a vie
};
static_assert(sizeof(FSimImmunity) == 12, "FSimImmunity : 12 octets");

// Une arrivee et ce qu'elle a fait : pour l'essai des epidemies et le rapport. Transitoire.
struct FSimOutbreak
{
	int32 Disease = 0;
	int32 Day = 0;
	int32 Cases = 0;
	int32 Deaths = 0;
};

// Qui a contamine qui. Transitoire : pour l'essai des epidemies.
struct FSimInfection { FNpcId Npc; FNpcId From; int32 Minute = 0; int32 Disease = 0; };

struct FHealthStats
{
	TArray<FSimInfection> Infections;  // From invalide : apportee par un voyageur
	TArray<FSimOutbreak> Outbreaks;
	int64 CareGiven = 0;
	int64 CareByKin = 0;               // dont un parent, un enfant, un frere, une soeur ou le conjoint
	int64 CareByHousemate = 0;
	int64 CareByFriend = 0;            // ni parent, mais ami
	int64 Avoided = 0;
};

VOXELAISIMULATIONMODULE_API bool  HealthOn(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API const FSimIllness* FindIllness(const FSimWorld& World, FNpcId Id);
/** Malade ET visible : l'incubation est passee. Nul sinon. */
VOXELAISIMULATIONMODULE_API const FSimIllness* FindVisibleIllness(const FSimWorld& World, FNpcId Id);
VOXELAISIMULATIONMODULE_API bool  IsImmune(const FSimWorld& World, FNpcId Id, int32 Disease);
/** Faux si deja malade d'aussi grave, ou immunise. */
VOXELAISIMULATIONMODULE_API bool  CatchDisease(FSimWorld& World, FNpcId Id, int32 Disease, FNpcId From = FNpcId());
/** Fonction pure : la letalite, pour mille. CareHours / NeedHours : la part de soin recue. */
VOXELAISIMULATIONMODULE_API int32 IllnessLethality(const FHealthRules& Rules, const FDiseaseDef& Def, int32 AgeYears, bool bHungry, int32 CareHours, int32 NeedHours);
/** Rendement au travail : 1000 en bonne sante. */
VOXELAISIMULATIONMODULE_API int32 HealthWorkPerMille(const FSimWorld& World, FNpcId Id);

/** Vrai : la rencontre n'a pas lieu, l'un des deux evite l'autre. */
VOXELAISIMULATIONMODULE_API bool  HealthAvoids(FSimWorld& World, FNpcId A, FNpcId B);
VOXELAISIMULATIONMODULE_API void  HealthOnEncounter(FSimWorld& World, FNpcId A, FNpcId B);
/** Vrai si quelqu'un de visiblement malade vit la : on n'y va pas en visite. */
VOXELAISIMULATIONMODULE_API bool  IsSickHome(const FSimWorld& World, FLocationId Home);
VOXELAISIMULATIONMODULE_API void  HealthVillageDay(FSimWorld& World);
VOXELAISIMULATIONMODULE_API void  HealthOnDailyLifeEnabled(FSimWorld& World);
VOXELAISIMULATIONMODULE_API void  ExecuteIllnessEnd(FSimWorld& World, FNpcId Id);
VOXELAISIMULATIONMODULE_API void  HealthOnDeath(FSimWorld& World, FNpcId Id);
/** Il quitte le village : sa maladie part avec lui, il garde ses defenses s'il revient. */
VOXELAISIMULATIONMODULE_API void  HealthOnLeave(FSimWorld& World, FNpcId Id);

VOXELAISIMULATIONMODULE_API void  AddHealthOptions(const FSimWorld& World, const FNpcRecord& R, FActivityOptions& Options);
/** Il part soigner : la veille du jour est prise, un autre n'ira pas pour rien. */
VOXELAISIMULATIONMODULE_API void  HealthCareStart(FSimWorld& World, FNpcId Carer, FLocationId Where);
VOXELAISIMULATIONMODULE_API bool  HealthCareEnd(FSimWorld& World, FNpcId Carer, FLocationId Where);

VOXELAISIMULATIONMODULE_API bool    ValidateHealth(const FSimWorld& World, FString& OutError);
VOXELAISIMULATIONMODULE_API FString DescribeHealth(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API FString FormatHealthSheet(const FSimWorld& World, FNpcId Id);

VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimIllness& I);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimImmunity& I);
