#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "WeatherAssetsCommandlet.generated.h"

/**
 * Cree (ou recree) les materiaux de la meteo dans /Game/Weather, a partir du HLSL de WeatherMaterialCode.h :
 *   M_WeatherClouds   (Volumetric Cloud)   M_WeatherPrecip  (pluie et neige)
 *   M_WeatherWetDecal (sol mouille)        M_WeatherBolt    (eclair)
 * Pourquoi un commandlet plutot que des materiaux faits a la main : le code du rendu reste du texte, lisible,
 * versionne et relu comme le reste ; les .uasset ne sont que le resultat.
 *
 * Lancement (editeur ferme ou non) :
 *   UnrealEditor-Cmd.exe "<projet>.uproject" -run=WeatherAssets -unattended -nopause
 * Dans un jeu sans editeur, il ne fait rien (il a besoin des outils de l'editeur).
 */
UCLASS()
class UWeatherAssetsCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	UWeatherAssetsCommandlet();
	virtual int32 Main(const FString& Params) override;
};
