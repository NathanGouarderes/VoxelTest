#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"
#include "Sim/SimFight.h"

struct FSimWorld;

// =====================================================================
//  Phase 9A, section 9 : tuer. Un projet, pas un coup de tete.
//
//  Observer, choisir l'heure, preparer, attendre, agir, cacher. A chaque etape il refait la note de l'acte (WeighConflict)
//  et ses nerfs peuvent lacher : la plupart des projets sont abandonnes. Chaque etape est un evenement PlotStep.
//  L'acte se passe TOUJOURS en chemin : la cible marche seule, personne d'autre dans la cellule.
//  Le corps reste ou il est tombe. Personne ne sait rien avant qu'on le trouve ; et la chronique ne dit jamais qui.
//  Tuer ne donne pas le champ : la terre suit l'heritage.
// =====================================================================

// Valeurs SAUVEGARDEES.
enum class EPlotStage : uint8 { Observe = 0, Prepare = 1, Wait = 2, Count };

struct FSimPlot                        // World.Plots, tries par Author : un projet par personne
{
	FNpcId    Author, Target, Helper;
	int32     StartDay = 0;
	uint8     Motive = 0;              // EGrievanceCause
	uint8     Stage = 0;               // EPlotStage
	uint8     Hour = 0;                // l'heure ou il CROIT le trouver en chemin
	uint8     Sightings = 0;
	int32     Tries = 0;
	FSimTime  Next = 0;                // l'evenement PlotStep qui vaut encore
};

struct FSimCorpse                      // World.Corpses, par ordre de mort
{
	FNpcId    Npc;
	FIntPoint Cell = FIntPoint::ZeroValue;   // cellule des trajets (TripsByCell)
	FIntPoint CellMeters = FIntPoint::ZeroValue;
	int32     Day = 0;
	uint8     Hidden = 0;              // 0 : visible ; 1 : cache
};

struct FSimConfession { FNpcId Npc, Victim; int32 Day = 0; };   // il l'a DIT : tout le monde peut le lire

struct FPlotRules
{
	int32 Sightings = 3, MaxDays = 60;
	int32 NervePerMille = 150;         // [P] chaque jour, ses nerfs lachent ; plus s'il a de l'honneur, moins s'il est courageux
	int32 WaitStepsPerDay = 12, WaitHours = 4;   // il guette : il attend que l'autre sorte, quatre heures au plus
	int32 HidePerMille = 500;          // [P] il prend le temps de cacher
	int32 FoundVisible = 900, FoundHidden = 60;         // par passage
	int32 SearchDays = 3, SearchMax = 10, SearchVisible = 800, SearchHidden = 250;   // [P] par jour de recherche
	int32 AskFriendPerMille = 300, AskOpinion = 60;
	int32 ConfessGuilt = 800, ConfessValue = 60, ConfessPerMille = 100;   // [P] chance par jour
	int32 GuiltDays = 730;
	int32 BystanderStops = 150, MaxBystanders = 8;      // [P] chacun peut les separer, a chaque combat devant temoins
	int32 QuarrelBlowsPerMille = 100;  // [P] une dispute qui tourne mal
	int32 TavernBlowsPerMillion = 1000;  // [P] reglage 1 : a 60, 0,24 bagarre par village et par an ; par rencontre du soir a la taverne, entre deux caracteres moyens
	int32 KnifePerMille = 300;         // [P] une rixe ou l'un sort son couteau
	int32 KeepSmallCrimeDays = 730;
};

struct FPlotStats
{
	int64 Started = 0, Abandoned = 0, NoChance = 0, Attempts = 0, Murders = 0, Survived = 0;
	int64 Helped = 0, Dissuaded = 0, Found = 0, FoundBySearch = 0, FoundLate = 0, Confessed = 0, Brawls = 0, Separated = 0, Tavern = 0, WoundDeaths = 0;
	int64 RightVerdicts = 0, WrongVerdicts = 0;   // mesure seulement : la justice ne les lit jamais
	int64 WrongCheats = 0;               // dont les affaires de tromperie
	int64 MurdersByMotive[16] = {};
};

VOXELAISIMULATIONMODULE_API bool StartPlot(FSimWorld& World, FNpcId Author, FNpcId Target, uint8 Motive);
VOXELAISIMULATIONMODULE_API void ExecutePlotStep(FSimWorld& World, FNpcId Author);
VOXELAISIMULATIONMODULE_API const FSimPlot* FindPlot(const FSimWorld& World, FNpcId Author);
/** Une bagarre : poings, baton ou outil ; ceux qui sont la voient, et separent parfois. */
VOXELAISIMULATIONMODULE_API EFightEnd ExecuteBrawl(FSimWorld& World, FNpcId A, FNpcId B, FLocationId Where);
/** Un soir a la taverne : le ton monte. Vrai si l'on s'est battu. */
VOXELAISIMULATIONMODULE_API bool TavernBlows(FSimWorld& World, FNpcId A, FNpcId B, FLocationId Where);
/** Section 16.1 : la famille le tient pour coupable de cette mort. Grief de 1000, colere et chagrin tournes vers LUI : c'est le choc. */
VOXELAISIMULATIONMODULE_API void BlameForDeath(FSimWorld& World, FNpcId Dead, FNpcId Presumed);
/** Il va mourir de ses plaies : il a dit aux siens qui l'a frappe. A appeler AVANT KillNpc. */
VOXELAISIMULATIONMODULE_API void DyingOfWounds(FSimWorld& World, FNpcId Npc, int32 WoundDay);
/** Une dispute : programme une bagarre dans la minute, si le tirage le veut et si la porte le permet. */
VOXELAISIMULATIONMODULE_API void QuarrelMayTurnToBlows(FSimWorld& World, FNpcId A, FNpcId B);
/** Un trajet traverse cette cellule : y verra-t-il un corps ? */
VOXELAISIMULATIONMODULE_API void CorpsesOnTrip(FSimWorld& World, FNpcId Walker, FIntPoint Cell, FSimTime When);
VOXELAISIMULATIONMODULE_API void ExecuteCorpseFound(FSimWorld& World, FNpcId Finder, FNpcId Dead);
VOXELAISIMULATIONMODULE_API void PlotVillageDay(FSimWorld& World);
VOXELAISIMULATIONMODULE_API bool ValidatePlots(const FSimWorld& World, FString& OutError);
VOXELAISIMULATIONMODULE_API FString DescribePlots(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimPlot& P);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimCorpse& C);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimConfession& C);
