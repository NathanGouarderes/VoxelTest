#pragma once

#include "CoreMinimal.h"
#include "Settlement/SettlementTypes.h"

struct FSettlementPlan;

// =====================================================================
//  HABITANTS DES VILLES (vie des villes, phase 1) : qui habite ou, qui travaille ou.
//
//  Tout se DEDUIT du plan des villes, sans aucun tirage libre : chaque nombre vient d'un hachage de la graine du
//  batiment (FBuildingDesc::Seed). Deux machines qui ont le meme plan ont donc exactement la meme population, sans
//  rien s'envoyer (meme principe que le plan lui-meme). La somme ComputeChecksum() permet de le verifier.
//
//  Rien ici n'est sauvegarde : la population se reconstruit depuis le plan a chaque demarrage, et quand le plan
//  change (croissance des villes).
//
//  Point d'accroche pour la simulation des PNJ (VoxelAISimulationModule) : un habitant est decrit par des index de
//  lieux et un metier. Le jour ou un PNJ « complet » (APNJBase) doit prendre la place d'une silhouette, il suffit
//  de retrouver l'habitant par son index et de lire ses lieux.
// =====================================================================

// Metier d'un habitant. Valeurs stables (ajouter a la fin) : la couleur des silhouettes et les journaux en dependent.
enum class ETownTrade : uint8
{
	Child,       // enfant : joue dans la rue pres de chez lui
	Peasant,     // paysan : travaille aux champs, dehors
	Artisan,     // artisan : dans un atelier
	Merchant,    // marchand : a son etal, sur la place de la halle, dehors
	Innkeeper,   // aubergiste : dans sa taverne, ou il habite
	Miller,      // meunier : dans son moulin, ou il habite
	Priest,      // pretre : dans son eglise, ou il habite
	Guard,       // garde : a une porte de ville ou au donjon, dehors ; de jour ou de nuit
	Count
};

VOXELTOWNLIFEMODULE_API const TCHAR* TradeName(ETownTrade Trade);

// Un lieu ou un habitant passe du temps. Index dans FTownPopulation::Places.
struct FTownPlace
{
	FIntVector SpotVox = FIntVector::ZeroValue;   // ou l'on se tient : devant la porte (interieur) ou au poste (dehors)
	int32 BuildingId = 0;                         // FBuildingDesc::Id ; 0 : lieu de plein air sans batiment (champ)
	int32 SiteId = INDEX_NONE;
	bool bIndoor = true;                          // true : on entre et on n'est plus visible ; false : on reste dehors
	// Acces aux rues (meme regle que FSettlementPlan::FindStreetRoute : rue la plus proche a 32 m au plus) : sert a
	// estimer la longueur d'un trajet sans calculer l'itineraire. Sans rue proche : StreetVox = SpotVox, acces 0.
	FIntVector StreetVox = FIntVector::ZeroValue;
	int32 AccessVox = 0;                          // distance du lieu a sa rue, en voxels
	// Un lopin (phase 9) : numero du champ dans Fields, et du lopin dans ce champ. SpotVox est alors l'entree du lopin,
	// StreetVox le depart du chemin du champ, AccessVox la longueur de ce chemin.
	int32 Field = INDEX_NONE;
	int32 Strip = INDEX_NONE;
};

struct FTownResident
{
	uint32 Seed = 0;                       // hachage stable (batiment + rang dans le foyer) : tout le reste en decoule
	int32 SiteId = INDEX_NONE;
	int32 Home = INDEX_NONE;               // lieux (index dans Places)
	int32 Work = INDEX_NONE;               // enfant : INDEX_NONE
	int32 Tavern = INDEX_NONE;             // taverne habituelle ; INDEX_NONE : le site n'en a pas
	int32 Church = INDEX_NONE;             // eglise de la paroisse ; INDEX_NONE : le site n'en a pas
	int32 Play = INDEX_NONE;               // enfant : coin de rue devant chez lui
	int32 Market = INDEX_NONE;             // artisan : l'etal ou il fait ses courses ; INDEX_NONE : pas de marche proche
	int32 Gather = INDEX_NONE;             // paysan, artisan, marchand : coin de rue ou il retrouve ses voisins le soir
	ETownTrade Trade = ETownTrade::Child;
	bool bFemale = false;
	bool bNightShift = false;              // garde : de nuit (18 h - 6 h) au lieu de jour
	uint8 HeightCm = 170;                  // taille de la silhouette (enfant : 110 a 140)
};

struct VOXELTOWNLIFEMODULE_API FTownPopulation
{
	TArray<FTownPlace> Places;
	TArray<FTownResident> Residents;
	TArray<FSettlementField> Fields;        // les champs du plan (copie : geometrie et vote)
	TArray<TArray<int32>> PlaceOfStrip;     // champ -> lopin -> son lieu (INDEX_NONE : jachere)

	// Pour chaque lieu, les habitants qui peuvent s'y trouver (foyer, travail, taverne, jeu). Sert a trouver vite qui
	// est pres d'un joueur : on parcourt les lieux proches, pas toute la population. L'eglise n'y est PAS : toute la
	// paroisse (des milliers d'habitants en ville) deviendrait candidate des qu'un joueur passe devant. Ceux qui y
	// vont le dimanche habitent pres (trajet facultatif borne, voir TownTime) : leur foyer les rend deja candidats.
	TArray<TArray<int32>> UsersOfPlace;

	// Statistiques (journal et TownLife.Stats).
	int32 TradeCount[(int32)ETownTrade::Count] = {};
	int32 Households = 0;
	double BuildMs = 0.0;
	int32 VoxPerM = 10;   // voxels par metre (taille de voxel du monde) : distances des trajets
	// Secondes de jeu par seconde reelle (rythme de l'horloge du monde, replique : le meme partout). Mis a jour par
	// le sous-systeme a chaque image ; sert a la duree des trajets (voir TownTime).
	double TimeScale = 24.0;

	// Reconstruit tout depuis le plan. Deterministe : meme plan, meme resultat, sur toutes les machines.
	void Build(const FSettlementPlan& Plan, int32 VoxelSizeCm);
	uint32 ComputeChecksum() const;
	FString Describe(int32 ResidentIndex) const;
	// De la rue a un lieu, a pied : le chemin du champ, puis le passage jusqu'au lopin (voxels). Le lieu lui-meme est le
	// dernier point ; pour un lieu ordinaire, c'est le seul.
	void GetAccess(int32 Place, TArray<FVector2D>& OutVox) const;
	// Combien de paysans tiennent ce lopin.
	int32 WorkersOn(int32 Field, int32 Strip) const;
};
