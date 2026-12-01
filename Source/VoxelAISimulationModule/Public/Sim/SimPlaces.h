#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"
#include "Random/SimSeed.h"

struct FSimWorld;                                   // declaration anticipee : SimWorld.h inclut ce header

// =====================================================================
//  LIEUX
//  Un lieu = un point du monde ou un PNJ peut etre : une maison, un lieu de travail.
//  Les lieux sont de l'ETAT (sauvegardes) : une maison existe meme si plus personne n'y vit.
//  Valeurs SAUVEGARDEES : ne jamais renumeroter, ajouter a la fin.
// =====================================================================
enum class ELocationKind : uint8
{
	House     = 0,                                  // maison d'un foyer
	Workplace = 1,                                  // lieu de travail d'un metier
	Count
};

struct FSimLocation
{
	FLocationId   Id;                               // = position dans World.Locations + 1 (0 = invalide)
	ELocationKind Kind = ELocationKind::House;
	FIntVector    PositionMeters = FIntVector::ZeroValue; // en METRES : int32 couvre +-2 147 km, large pour 50 km
	FJobId        Job;                              // Workplace : le metier exerce ici. House : invalide.
};

// =====================================================================
//  METIERS
//  CONFIGURATION (non sauvegardee), mais leurs Id SONT sauvegardes dans les dossiers.
//  => l'ordre de MakeDefaultJobs est fige : on ajoute a la FIN, on ne supprime jamais.
// =====================================================================
struct FSimJobDef
{
	FJobId  Id;                                     // = position dans World.Jobs + 1
	FString Name;
	int32   WorkersPerHundred = 0;                  // postes pour 100 habitants vivants
	int32   MinAgeYears = 16;
	int32   MaxAgeYears = 60;                       // au-dela : retraite au menage annuel suivant
	int32   StartHour = 8;                          // utilises par la Phase B (emploi du temps)
	int32   EndHour = 18;                           // EndHour < StartHour = travail de nuit (traverse minuit)
};

// Disposition PROVISOIRE des lieux, en attendant la generation de villes.
// Configuration : non sauvegardee (les positions, elles, le sont dans les lieux).
struct FSimTownLayout
{
	FIntVector OriginMeters = FIntVector::ZeroValue; // coin de la ville
	int32 HouseColumns = 16;                        // maisons par rangee
	int32 HouseSpacingMeters = 20;                  // distance entre deux maisons
	int32 WorkplaceRowOffsetMeters = -60;           // rangee des lieux de travail, devant les maisons
	int32 WorkplaceSpacingMeters = 40;
};

// ---------- Configuration ----------
VOXELAISIMULATIONMODULE_API TArray<FSimJobDef> MakeDefaultJobs();

// ---------- Recherche (O(1) : Id = position + 1) ----------
VOXELAISIMULATIONMODULE_API const FSimLocation* FindLocation(const FSimWorld& World, FLocationId Id);
VOXELAISIMULATIONMODULE_API const FSimJobDef*   FindJob(const FSimWorld& World, FJobId Id);
VOXELAISIMULATIONMODULE_API FLocationId         FindWorkplace(const FSimWorld& World, FJobId Job);

// ---------- Construction et mise a jour ----------
// Cree les lieux de travail puis une maison par foyer, et attribue Home + CurrentLocation.
// Ne fait rien si des lieux existent deja.
VOXELAISIMULATIONMODULE_API void BuildPlaces(FSimWorld& World);
// Retraites puis embauches, dans l'ordre du tableau. Appelee a la creation et au menage annuel.
VOXELAISIMULATIONMODULE_API void AssignJobs(FSimWorld& World, FSimRandom& Rng);

// ---------- Verification et debug ----------
VOXELAISIMULATIONMODULE_API bool    ValidatePlaces(const FSimWorld& World, FString& OutError);
VOXELAISIMULATIONMODULE_API FString DescribePlaces(const FSimWorld& World);

// ---------- Sauvegarde ----------
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimLocation& Location);