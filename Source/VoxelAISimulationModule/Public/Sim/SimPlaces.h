#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"
#include "Random/SimSeed.h"
#include "Catalog/SimCatalog.h"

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
	Cemetery  = 2,                                  // phase 7 : le cimetiere (lieu simule, sans decor pour l'instant)
	Camp      = 3,                                  // phase 9C : le camp des hors-la-loi
	Cart      = 4,                                  // phase 10D : une charrette, ou un sac. Sa position en route est un calcul
	Count
};

// =====================================================================
//  LIGNE DE STOCK (tuto Phase 0.4, QS4.3)
//  Le stock vit dans le LIEU, pas dans le personnage : quand le forgeron meurt, la forge garde ses outils.
//  - Good : identifiant du catalogue. C'est LUI qui est sauvegarde (jamais l'indice, qui peut changer).
//  - GoodIndex : le meme, resolu en indice dense. Derive : recalcule au chargement.
//  - Durability : pour un OUTIL, durabilite restante de chaque unite de la ligne (meme usure = meme ligne).
//    Pour une marchandise ordinaire : 0.
// =====================================================================
struct FSimStockLine
{
	FName      Good;
	int32      Quantity = 0;
	int32      Durability = 0;
	FGoodIndex GoodIndex;          // derive, non sauvegarde
	uint8      Quality = 0;        // phase 10A : EQuality (SimTrade.h). 0 = ordinaire. Fait partie de la cle de regroupement
};

struct FSimLocation
{
	FLocationId   Id;                               // = position dans World.Locations + 1 (0 = invalide)
	ELocationKind Kind = ELocationKind::House;
	FIntVector    PositionMeters = FIntVector::ZeroValue; // en METRES : int32 couvre +-2 147 km, large pour 50 km
	FJobId        Job;                              // Workplace : le metier exerce ici. House : invalide.
	FName         PlaceType;                        // ligne de la table PlaceTypes du catalogue ("House", "Forge"...)
	TArray<FSimStockLine> Stock;                    // ce que contient le lieu (sauvegarde)
	int64         Money = 0;                        // la bourse du foyer, la caisse de l'atelier ou de la halle, en deniers. Negatif = dette
	uint16        Mouths = 0;                       // maison : habitants au dernier compte, chaque nuit (sauvegarde : les prix en dependent)

	// ---------- Derive : jamais sauvegarde ----------
	FPlaceTypeIndex PlaceTypeIndex;                 // resolu depuis PlaceType
	uint16          Errands = 0;                    // courses en cours qui finissent ici
	int32           Occupants = 0;                  // PNJ qui y travaillent / s'y detendent en ce moment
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
	int32   WorkersPerHundred = 0;                  // postes pour 100 habitants vivants : l'ancien tirage, si la phase 10A est coupee
	int32   WorkersPerThousand = 0;                 // phase 10A : postes pour 1000 habitants vivants
	int32   MinAgeYears = 16;
	int32   MaxAgeYears = 60;                       // au-dela : retraite au menage annuel suivant
	FName   CatalogJob;                             // ligne de la table Jobs du catalogue (recettes). None = pas de recette.
	FName   PlaceType;                              // type du lieu de travail cree pour ce metier
	bool    bTownPaid = false;                      // ne fabrique rien : la halle le paie a la semaine
	bool    bEssential = false;                     // phase 10A : au moins un des 300 habitants
	bool    bClergy = false;                        // phase 11A : nomme par sa foi (SimCult.cpp), jamais embauche
	bool    bLabourer = false;                      // phase 10A : celui qui n'a pas de place ailleurs
	int32   Prestige = 400;                         // phase 10A : ce que le village en pense, 0 a 1000
	int32   Risk = 50;                              // phase 10A : ce que tout le monde sait du danger, 0 a 1000
	bool    bHard = false;                          // phase 10A : un metier de force
	bool    bWorksLand = false;                     // paysan : pas d'atelier commun, chaque FOYER a son champ (SimLand.h)
	// PAS d'heures de debut et de fin : l'heure de travail est un CALCUL (tuto Phase 0, "definition / etat / calcul").
	// En phase 0, la regle bete fait travailler quand c'est possible ; en phase B, l'utilite decide.

	// ---------- Derive ----------
	FCatalogJobIndex CatalogJobIndex;               // resolu depuis CatalogJob quand un catalogue est present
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
	TArray<FIntVector> HousePositionsMeters;        // vraies maisons du village, si le jeu les donne ; la grille sert pour les suivantes
	bool       bHasCemetery = false;                // phase 7 : le plan a une eglise, le cimetiere est a cote
	FIntVector CemeteryMeters = FIntVector::ZeroValue;
};

// ---------- Configuration ----------
VOXELAISIMULATIONMODULE_API TArray<FSimJobDef> MakeDefaultJobs();

// ---------- Recherche (O(1) : Id = position + 1) ----------
VOXELAISIMULATIONMODULE_API const FSimLocation* FindLocation(const FSimWorld& World, FLocationId Id);
VOXELAISIMULATIONMODULE_API const FSimJobDef*   FindJob(const FSimWorld& World, FJobId Id);
VOXELAISIMULATIONMODULE_API FLocationId         FindWorkplace(const FSimWorld& World, FJobId Job);   // le premier lieu de ce metier
// Ou CETTE personne travaille : le champ de son foyer pour un paysan, sinon l'atelier de son metier. Invalide : un paysan sans terre.
VOXELAISIMULATIONMODULE_API FLocationId         FindWorkplaceOf(const FSimWorld& World, const FNpcRecord& Record);

// ---------- Construction et mise a jour ----------
// Cree les lieux de travail puis une maison par foyer, et attribue Home + CurrentLocation.
// Ne fait rien si des lieux existent deja.
VOXELAISIMULATIONMODULE_API void BuildPlaces(FSimWorld& World);
/** LE seul endroit ou un habitant change de maison, une fois le village bati. */
VOXELAISIMULATIONMODULE_API void SetHome(FSimWorld& World, FNpcRecord& Record, FLocationId Home);
/** Les jeunes maries : chez lui, chez elle, ou dans une maison vide. La ou il y aura le plus de terre par bouche. */
/** Phase 10A : une vieille sauvegarde n'a pas les ateliers des metiers nouveaux. Leur caisse vient de la halle. */
VOXELAISIMULATIONMODULE_API void AddMissingWorkplaces(FSimWorld& World);
/** Une maison sans champ ni metier (vieillards, orphelins) : ses habitants rejoignent un proche qui a de quoi vivre. Mouths doit etre a jour. */
VOXELAISIMULATIONMODULE_API void JoinKin(FSimWorld& World);
VOXELAISIMULATIONMODULE_API void SettleCouple(FSimWorld& World, FNpcRecord& Husband, FNpcRecord& Wife);
// Retraites puis embauches, dans l'ordre du tableau. Appelee a la creation et au menage annuel.
VOXELAISIMULATIONMODULE_API void AssignJobs(FSimWorld& World, FSimRandom& Rng);

// ---------- Verification et debug ----------
VOXELAISIMULATIONMODULE_API bool    ValidatePlaces(const FSimWorld& World, FString& OutError);
VOXELAISIMULATIONMODULE_API FString DescribePlaces(const FSimWorld& World);

// ---------- Sauvegarde ----------
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimLocation& Location);   // format v2 : sans PlaceType ni Stock
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimStockLine& Line);       // Good (nom), Quantity, Durability