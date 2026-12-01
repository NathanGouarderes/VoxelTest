#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"
#include "Npc/PopulationGenerator.h"
#include "Sim/SimEvent.h"
#include "Sim/SimSocial.h"
#include "Sim/SimPlaces.h"
#include "Sim/SimDailyLife.h"
#include "Sim/SimPlayers.h"

// Regles de la vie sociale. Configuration : NON sauvegardee.
struct FSimRules
{
	int32 MinMarriageAgeYears = 18;
	int32 MaxMarriageAgeYears = 50;
	int32 MaxSpouseAgeGapYears = 10;
	int32 FirstAttemptSpreadYears = 8;    // premiere recherche entre 18 et 26 ans
	int32 RetryMinDays = 60;   // apres un echec, nouvel essai entre 60...
	int32 RetryMaxDays = 400;  // ...et 400 jours
	int32 MaxChildrenPerCouple = 6;
	int32 FirstBirthDelayDays = 280;  // pas de naissance avant ce delai apres le mariage
};

// Configuration optionnelle passee a CreateSimWorld. Non sauvegardee.
struct FSimWorldConfig
{
	FSocialRules       Social;
	FSimTownLayout     Town;
	TArray<FSimJobDef> Jobs = MakeDefaultJobs();
	FDailyLifeRules    DailyLife;
};

struct FSimWorld
{
	// ---------- Configuration : non sauvegardee, reinjectee avant chaque chargement ----------
	FPopulationGenParams Params;
	FSimRules            Rules;
	FSocialRules         Social;
	FSimTownLayout       Town;
	TArray<FSimJobDef>   Jobs = MakeDefaultJobs();
	FDailyLifeRules      DailyLife;

	// ---------- Etat : sauvegarde ----------
	uint64   WorldSeed = 0;
	FSimTime Now = 0;      // avance par sauts, d'evenement en evenement
	uint64   NextEventSeq = 1;
	uint32   NextBirthHousehold = 0;      // allocateur d'Id des enfants : foyers PAR LE BAS
	uint32   NextBirthMember = 0;
	bool     bDailyLifeEnabled = false;  // regime : histoire (false) ou present (true)
	uint32   NextPlayerHousehold = NpcIdLayout::MaxHouseholds - 1;   // joueurs : foyers PAR LE HAUT
	uint32   NextPlayerMember = 0;

	TArray<FNpcRecord>           Population;        // vivants ET morts, ordre stable
	TArray<FSimEvent>            EventHeap;         // tas binaire : EventHeap[0] = prochain evenement
	TArray<FChronicleEntry>      Chronicle;
	TArray<FOpinionModifier>     Opinions;          // modificateurs stockes, toutes paires confondues
	TArray<FMemoryEntry>         Memories;          // souvenirs, tous proprietaires confondus
	TArray<FSimLocation>         Locations;         // maisons et lieux de travail ; Id = position + 1
	TArray<FPlayerCharacterLink> PlayerCharacters;  // UUID de personnage -> dossier

	// ---------- Derive : jamais sauvegarde, reconstruit ----------
	TMap<uint32, int32>          IndexById;         // Id -> position dans Population
	TMap<uint64, TArray<int32>>  OpinionsByPair;    // cle de paire -> positions dans Opinions
	TMap<uint32, TArray<int32>>  MemoriesByOwner;   // Id -> positions dans Memories
	TMap<uint32, TArray<uint32>> ChildrenByParent;  // Id d'un parent -> Id de ses enfants
	TMap<FGuid, int32>           PlayerLinkByGuid;  // UUID -> position dans PlayerCharacters

	VOXELAISIMULATIONMODULE_API FNpcRecord* FindNpc(FNpcId Id);
	VOXELAISIMULATIONMODULE_API const FNpcRecord* FindNpc(FNpcId Id) const;
};

// L'argument par defaut n'est QUE dans le header : les appels a 4 arguments compilent toujours.
VOXELAISIMULATIONMODULE_API void CreateSimWorld(FSimWorld& World, const FPopulationGenParams& Params,
	const FSimRules& Rules, uint32 NumHouseholds, const FSimWorldConfig& Config = FSimWorldConfig());
VOXELAISIMULATIONMODULE_API void    RebuildIndex(FSimWorld& World);
// Renvoie le Seq attribue (64 bits) : une activite le memorise pour reconnaitre ses evenements perimes.
VOXELAISIMULATIONMODULE_API uint64  ScheduleEvent(FSimWorld& World, FSimTime Time, ESimEventType Type,
	FNpcId Primary, FNpcId Secondary = FNpcId());
VOXELAISIMULATIONMODULE_API int32   AdvanceSimTo(FSimWorld& World, FSimTime Target);
VOXELAISIMULATIONMODULE_API bool    SerializeSimWorld(FArchive& Ar, FSimWorld& World);
VOXELAISIMULATIONMODULE_API FString FormatChronicle(const FSimWorld& World, int32 MaxLines);
