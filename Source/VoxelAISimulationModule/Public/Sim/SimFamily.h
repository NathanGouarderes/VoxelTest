#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"
#include "Sim/SimMind.h"

struct FSimWorld;

// =====================================================================
//  Phase 8B : la famille.
//  Naissances repoussees, accouchement, filiation, garde des petits, petites taches, jeu, apprentissage,
//  transmission des valeurs, orphelins, heritage et ses disputes.
//  Coupee (bEnabled = false) ou pendant l'histoire : rien ne change.
// =====================================================================

enum class EInheritanceCustom : uint8 { EqualShares = 0, EldestFirst = 1, YoungestFirst = 2, Count };

struct FFamilyRules
{
	bool bEnabled = true;
	bool bCare = true;                     // la garde des petits, coupee seule pour mesurer son effet
	bool bInheritance = true;
	int32 Custom = -1;                     // EInheritanceCustom, ou -1 : tiree de la graine de la region

	// --- Naissances ---
	int32 DelayMinDays = 30, DelayMaxDays = 120, MaxDelays = 3;
	int32 MotherDeathPerMille = 12;        // Cambridge : 120 pour 10 000 naissances
	int32 MotherHungryPerMille = 1500;
	int32 MidwifePerMille = 700;           // une parente ou une amie qui a deja eu un enfant
	int32 NewbornDays = 28;                // une mort naturelle avant : cause affichee, l'accouchement
	// Part des morts naturelles annulees, par decennie d'age : elle compense les accouchements et les maladies (mesuree).
	int32 SparedPerMille[11] = { 680, 900, 900, 900, 900, 370, 340, 130, 65, 40, 0 };   // mesure sur neuf bancs, sans variole ni peste

	// --- Petits et grands ---
	int32 CareBelowAge = 7, CareSiblingAge = 10;
	int32 CarerWorkPerMille = 700;         // un parent qui garde
	int32 ChildWorkFromHour = 8, ChildWorkHours = 4;   // de 7 a 11 ans : quatre heures, le matin
	int32 PlayMinAge = 3, PlayMaxAge = 14, PlayAgeGap = 4, PlayFromHour = 15, PlayHours = 3, PlayMinutes = 60, PlayGain = 3, PlayJoy = 100, PlayScore = 500;

	// --- Metier ---
	int32 PassionPerMille = 20;
	int32 TasteThreshold = 400;            // sous ce gout, il cherche mieux a 14 ans (regle pour 20 a 30 % de changements)
	int32 MasterMeters = 3000, PassionMasterMeters = 10000, MaxApprentices = 2;
	int32 PassionGrief = 300, PassionGriefDays = 60;

	// --- Transmission ---
	int32 ValueGap = 10, ValueStep = 1;

	// --- Orphelins ---
	int32 OrphanAge = 14, OrphanMaxHomes = 12, OrphanAccept = 500, OrphanRetryDays = 30;

	// --- Heritage ---
	int32 HeirGrudge = -40, HeirGrudgeYears = 15;
	int32 ContestScore = 1000;             // [P] a 700, presque tous les heritages etaient contestes (28 a 59 par village)
	int32 LogYears = 20;
};

// Naissance repoussee. 8 octets.
struct FSimBirthDelay { FNpcId Mother; uint8 Count = 0; uint8 Pad[3] = {}; };

// Seulement les cas particuliers : l'identite garde le pere BIOLOGIQUE, toujours.
struct FSimFiliation
{
	FNpcId Child;
	FNpcId LegalFather;                    // invalide : personne ne l'a reconnu
	uint8  Flags = 0;                      // 1 : le pere biologique a refuse
	uint8  Pad[3] = {};
};
static_assert(sizeof(FSimFiliation) == 12, "FSimFiliation : 12 octets");

// Qui garde quelle maison aujourd'hui. Sauvegarde : choisi le matin, valable jusqu'au soir.
struct FSimCarer { FNpcId Npc; FLocationId Home; };

struct FSimApprentice
{
	FNpcId Npc;
	FNpcId Master;
	int32  SinceDay = 0;
	uint8  Job = 0;                        // FJobId
	uint8  Flags = 0;                      // ApprenticeFlag
	uint8  Pad[2] = {};
};
static_assert(sizeof(FSimApprentice) == 16, "FSimApprentice : 16 octets");

namespace ApprenticeFlag { constexpr uint8 Decided = 1, Changed = 2, Passion = 4; }

// Un heritage et ses raisons, garde pour la fiche.
struct FSimInheritance
{
	FNpcId Dead;
	FNpcId LandHeir;                       // invalide : pas de terre, ou elle reste a la maison
	FNpcId Contester;                      // le dernier qui a conteste
	int32  Day = 0;
	int32  Money = 0;
	int32  GrainKg = 0;
	uint8  Heirs = 0;
	uint8  Custom = 0;
	uint8  Pad[2] = {};
};

struct FFamilyStats
{
	int32 Delayed = 0, Cancelled = 0, MothersDead = 0, NewbornDead = 0;
	int32 Spared = 0;
	int32 NaturalByDecade[11] = {}, AddedByDecade[11] = {};   // morts naturelles, et morts nouvelles (accouchement, maladie)
	int32 Decided = 0, Changed = 0, Passionate = 0, Refused = 0;
	int32 Orphans = 0, Adopted = 0, Played = 0;
	int32 Inheritances = 0, ToLord = 0, Contested = 0, LandMoved = 0;
	int64 MoneyShared = 0, GrainShared = 0;
	int64 CareByElder = 0, CareBySibling = 0, CareByFriend = 0, CareByParent = 0;
};

VOXELAISIMULATIONMODULE_API bool  FamilyOn(const FSimWorld& World);

// --- Naissances ---
/** Faux : la naissance est repoussee (et reprogrammee) ou annulee. */
VOXELAISIMULATIONMODULE_API bool  FamilyBirthNow(FSimWorld& World, FNpcId Mother, FNpcId Father);
/** Apres la naissance : filiation, puis le risque de la mere. */
VOXELAISIMULATIONMODULE_API void  FamilyAfterBirth(FSimWorld& World, FNpcId Child);
VOXELAISIMULATIONMODULE_API bool  FamilyIsRecognised(const FSimWorld& World, FNpcId Child, FNpcId Father);
VOXELAISIMULATIONMODULE_API void  FamilyRecognise(FSimWorld& World, FNpcId Child, FNpcId Father, bool bAccept);
/** Une mort naturelle arrive. Vrai : elle est annulee et reprogrammee. OutCause : la cause a afficher sinon. */
VOXELAISIMULATIONMODULE_API bool  FamilySpare(FSimWorld& World, FNpcId Id, uint8& OutCause);

// --- Chaque jour, chaque annee ---
VOXELAISIMULATIONMODULE_API void  FamilyVillageDay(FSimWorld& World);
VOXELAISIMULATIONMODULE_API void  FamilyNewYear(FSimWorld& World);          // AVANT AssignJobs
/** Fonction pure : le rendement selon l'age. 0 avant 7 ans, 1000 a 16. */
VOXELAISIMULATIONMODULE_API int32 ChildWorkPerMille(int32 AgeYears);
/** Rendement d'une personne : age, garde, formation, maladie. 1000 si la phase est coupee. */
VOXELAISIMULATIONMODULE_API int32 FamilyWorkPerMille(const FSimWorld& World, const FNpcRecord& R);
/** De 7 a 11 ans : glaner, le matin seulement. */
VOXELAISIMULATIONMODULE_API bool  IsLightWorker(const FSimWorld& World, const FNpcRecord& R);
VOXELAISIMULATIONMODULE_API void  AddFamilyOptions(const FSimWorld& World, const FNpcRecord& R, FActivityOptions& Options);
VOXELAISIMULATIONMODULE_API void  FamilyPlayEnd(FSimWorld& World, FNpcId Child, FLocationId Where);

// --- Metier ---
VOXELAISIMULATIONMODULE_API int32 TradeTaste(const FSimWorld& World, const FNpcRecord& R, int32 JobIndex);
/** Le metier de sa passion, ou INDEX_NONE (98 % des gens). */
VOXELAISIMULATIONMODULE_API int32 PassionJob(const FSimWorld& World, const FNpcRecord& R);
VOXELAISIMULATIONMODULE_API const FSimApprentice* FindApprentice(const FSimWorld& World, FNpcId Id);

// --- Heritage ---
VOXELAISIMULATIONMODULE_API EInheritanceCustom RegionCustom(const FSimWorld& World);
/** Les heritiers, dans l'ordre de la coutume. Weights : le poids de chacun (un petit-enfant a une part de celle de son parent mort). */
VOXELAISIMULATIONMODULE_API void  HeirsOf(const FSimWorld& World, FNpcId Dead, TArray<FNpcId>& Heirs, TArray<int32>& Weights);
/** Fonction pure : partage Pool selon les poids, moins les avances. Le reste va au premier. La somme vaut Pool. */
VOXELAISIMULATIONMODULE_API void  ShareOut(int64 Pool, const TArray<int32>& Weights, const TArray<int64>& Advances, TArray<int64>& Out);
VOXELAISIMULATIONMODULE_API void  FamilyOnDeath(FSimWorld& World, FNpcId Dead, uint8 Cause);

VOXELAISIMULATIONMODULE_API bool    ValidateFamily(const FSimWorld& World, FString& OutError);
VOXELAISIMULATIONMODULE_API FString DescribeFamily(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API FString FormatFamilySheet(const FSimWorld& World, FNpcId Id);

VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimBirthDelay& D);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimFiliation& F);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimCarer& C);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimApprentice& A);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimInheritance& I);
