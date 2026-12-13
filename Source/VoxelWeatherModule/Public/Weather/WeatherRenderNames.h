#pragma once

#include "CoreMinimal.h"

// =====================================================================
//  Noms partages entre le commandlet qui CREE les materiaux (UWeatherAssetsCommandlet) et le code qui les
//  PILOTE en jeu (UWeatherRenderSubsystem). Un nom change ici change des deux cotes : il faut alors relancer
//  le commandlet pour regenerer les materiaux.
// =====================================================================
namespace WeatherRender
{
	// ---- Materiaux generes (dossier /Game/Weather) ----
	inline const TCHAR* const AssetFolder = TEXT("/Game/Weather");
	inline const TCHAR* const CloudMaterialPath = TEXT("/Game/Weather/M_WeatherClouds.M_WeatherClouds");
	inline const TCHAR* const PrecipMaterialPath = TEXT("/Game/Weather/M_WeatherPrecip.M_WeatherPrecip");
	inline const TCHAR* const WetDecalMaterialPath = TEXT("/Game/Weather/M_WeatherWetDecal.M_WeatherWetDecal");
	inline const TCHAR* const BoltMaterialPath = TEXT("/Game/Weather/M_WeatherBolt.M_WeatherBolt");
	inline const TCHAR* const SnowDecalMaterialPath = TEXT("/Game/Weather/M_WeatherSnowDecal.M_WeatherSnowDecal");   // phase 5
	inline const TCHAR* const SeasonCollectionPath = TEXT("/Game/Weather/MPC_WeatherSeason.MPC_WeatherSeason");     // phase 5

	// ---- Ressources du moteur utilisees ----
	inline const TCHAR* const PlaneMeshPath = TEXT("/Engine/BasicShapes/Plane.Plane");                                     // carre de 1 m, UV 0..1
	inline const TCHAR* const ShapeNoisePath = TEXT("/Engine/EngineSky/VolumetricClouds/T_VolumeNoiseShape128.T_VolumeNoiseShape128");     // bruit 3D, forme
	inline const TCHAR* const ErosionNoisePath = TEXT("/Engine/EngineSky/VolumetricClouds/T_VolumeNoiseErosion32.T_VolumeNoiseErosion32"); // bruit 3D, bords
	inline const TCHAR* const WhiteTexturePath = TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture");    // valeur par defaut
	inline const TCHAR* const BlackTexturePath = TEXT("/Engine/EngineResources/Black.Black");

	// ---- Parametres des nuages ----
	inline const FName CloudCoverage(TEXT("WeatherCoverage"));      // texture : fenetre meteo (R nuages, G pluie, B orage, A neige)
	inline const FName CloudWindowOrigin(TEXT("WeatherWindowOrigin")); // double : coin (X min, Y min) de la fenetre, en cm du monde
	inline const FName CloudWindow(TEXT("WeatherWindow"));          // xy taille de la fenetre (cm), z epaisseur de la couche (cm), w extinction par m
	inline const FName CloudWind(TEXT("WeatherWind"));              // xy decalage du bruit par le vent (cm), z taille d'une tuile de bruit (cm)
	inline const FName CloudFlash(TEXT("WeatherFlash"));            // xy eclair relatif au coin de la fenetre (cm), z altitude dans la couche (cm), w intensite
	inline const FName CloudExtra(TEXT("WeatherExtra"));            // x rayon de la lueur d'un eclair (cm), y lumiere du ciel dans le nuage (cd/m2)

	// ---- Parametres de la pluie et de la neige ----
	inline const FName PrecipBox(TEXT("PrecipBox"));                // xyz taille de la boite autour de la camera (cm), w part des gouttes visibles
	inline const FName PrecipRainOffset(TEXT("PrecipRainOffset"));  // xyz decalage commun des gouttes (cm, modulo la boite), w vitesse de chute (cm/s)
	inline const FName PrecipSnowOffset(TEXT("PrecipSnowOffset"));  // xyz decalage commun des flocons, w part de flocons (0..1)
	inline const FName PrecipLook(TEXT("PrecipLook"));              // x longueur d'une goutte, y largeur, z taille d'un flocon (cm), w temps (s)
	inline const FName PrecipWind(TEXT("PrecipWind"));              // xy vent (cm/s), z abri actif (0/1), w demi-cote de la carte d'abri (cm)
	inline const FName PrecipLight(TEXT("PrecipLight"));            // rgb lumiere du ciel, a opacite d'une goutte de pluie

	// ---- Abri (carte de profondeur vue du dessus), partage par la pluie et le decal mouille ----
	inline const FName OcclusionMap(TEXT("WeatherOcclusion"));      // texture : profondeur sous la capture (cm)
	inline const FName OcclusionCenter(TEXT("WeatherOccCenter"));   // xyz centre de la capture relatif a la camera (cm)

	// ---- Decal mouille ----
	inline const FName WetParams(TEXT("WetParams"));                // x opacite (humidite), y demi-cote du decal (cm), z abri actif, w demi-cote de l'abri (cm)

	// ---- Decal de neige au sol (phase 5) ----
	inline const FName SnowParams(TEXT("SnowParams"));              // x epaisseur de neige (cm), y rayon du decal (cm), z abri actif, w demi-cote de l'abri (cm)
	inline const FName SnowNoiseOffset(TEXT("SnowNoiseOffset"));    // xy position de la camera modulo 100 m (cm) : plaques de neige fixes dans le monde

	// ---- Collection de parametres de saison (phase 5), lisible par N'IMPORTE QUEL materiau du projet ----
	//  Valeurs au point de la camera, mises a jour a chaque image. Exemple dans le materiau du terrain :
	//  noeud "Collection Parameter" -> MPC_WeatherSeason -> SeasonGreen, pour teinter l'herbe.
	inline const FName SeasonSnowDepth(TEXT("SeasonSnowDepthCm"));  // neige au sol (cm)
	inline const FName SeasonSnowCover(TEXT("SeasonSnowCover"));    // couverture de neige 0..1 (pleine des 8 cm)
	inline const FName SeasonGreen(TEXT("SeasonGreen"));            // vigueur de la vegetation 0 (dormante, seche) .. 1
	inline const FName SeasonAutumn(TEXT("SeasonAutumn"));          // jaunissement d'automne ou de secheresse 0..1
	inline const FName SeasonIce(TEXT("SeasonIceCm"));              // glace sur les lacs (cm) : marchable des 10 cm
	inline const FName SeasonWetness(TEXT("SeasonWetness"));        // sol mouille 0..1 (le meme que le decal mouille)

	// ---- Eclair ----
	inline const FName BoltParams(TEXT("BoltParams"));              // rgb couleur, a intensite
}
