#pragma once

#include "CoreMinimal.h"
#include "Weather/WeatherSim.h"

class FWorldMap;

// =====================================================================
//  Brouillard (mission meteo, phase 4) : fonctions pures, sans moteur.
//  UWeatherFogSubsystem les appelle et applique le resultat au brouillard de hauteur et aux volumes locaux.
//  Tout se calcule chez chaque client a partir de ce qu'il a deja (cellule meteo recue, horloge, carte du
//  monde) : aucun octet de plus sur le reseau, et deux clients au meme endroit voient le meme brouillard.
// =====================================================================

/** Force de chaque brouillard (0..1) et les facteurs qui la composent (pour le debug). */
struct FWeatherFogFactors
{
	float Valley = 0.0f;   // brouillard de rayonnement : nuit et matin, air humide et calme, dans les creux
	float Sea = 0.0f;      // brouillard d'advection : air tres humide pousse par une brise legere, sur les cotes
	float Haze = 0.0f;     // brume generale (pluie, air humide) : renforce le brouillard du niveau

	// Facteurs du brouillard de vallee, chacun 0..1 :
	float Humid = 0.0f;    // l'air est presque sature
	float Calm = 0.0f;     // pas de vent pour melanger l'air froid du fond
	float Clear = 0.0f;    // ciel degage : le sol se refroidit (sous les nuages, il garde sa chaleur)
	float Dry = 0.0f;      // pas de pluie en cours
	float Time = 0.0f;     // s'installe dans la nuit, culmine a l'aube, se dissipe quand le soleil monte
	float Burn = 0.0f;     // 0 la nuit, 1 quand le soleil l'a dissipe : le brouillard se souleve en s'amincissant
};

/** Un creux du relief ou l'air froid s'accumule : ce que le brouillard de vallee remplit. */
struct FWeatherFogBasin
{
	FVector2D CenterCm = FVector2D::ZeroVector;   // centre de la zone remplie (cm du monde)
	double FloorCm = 0.0;                         // altitude du fond (cm du monde)
	double RadiusCm = 0.0;                        // rayon du volume : un peu plus que la zone remplie, mais
	                                              // jamais jusqu'a un terrain plus bas que le fond (voir AnalyzeTerrain)
	int32 Cells = 0;                              // cases de la grille d'analyse dans la zone
	bool bContainsCamera = false;                 // la camera est au-dessus de cette zone
};

/** Ce que la carte dit du terrain autour de la camera. */
struct FWeatherFogTerrain
{
	TArray<FWeatherFogBasin> Basins;   // tries du plus proche au plus lointain
	double SeaLevelCm = 0.0;
	float SeaShare = 0.0f;             // part de mer a moins de 5 km
	double CameraGroundCm = 0.0;       // altitude de la carte sous la camera
	FVector CenterCm = FVector::ZeroVector;   // ou l'analyse a ete faite
	double ThicknessM = 0.0;           // epaisseur de brouillard utilisee pour delimiter les creux
	double Ms = 0.0;                   // temps de calcul
	bool bValid = false;
};

namespace WeatherFog
{
	/**
	 * Force des brouillards pour une cellule meteo, a l'heure locale Hour (0..24, avec fraction) et pour un
	 * soleil a SunElevationDeg au-dessus de l'horizon.
	 */
	FWeatherFogFactors Evaluate(const FWeatherCell& Cell, float Hour, float SunElevationDeg);

	/**
	 * Cherche les creux du relief autour de la camera, sur une grille de StepM metres jusqu'a RadiusM metres.
	 * Un creux = un minimum local de la carte ; sa zone = les cases reliees au minimum et plus basses que le
	 * fond + ThicknessM (la ou un brouillard de cette epaisseur s'etale). La mer n'est jamais un creux.
	 * Le rayon de chaque creux s'arrete avant tout terrain plus bas que son fond : le brouillard du moteur devient
	 * plus dense sous son altitude de reference, il serait opaque sur une vallee voisine plus basse ou sur la mer.
	 */
	void AnalyzeTerrain(const FWorldMap& Map, const FVector& CameraCm, double RadiusM, double StepM, double ThicknessM, FWeatherFogTerrain& Out);
}
