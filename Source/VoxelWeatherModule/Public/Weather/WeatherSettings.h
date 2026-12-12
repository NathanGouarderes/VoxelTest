#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Weather/WeatherSim.h"
#include "WeatherSettings.generated.h"

// =====================================================================
//  Reglages de la meteo : Parametres du projet > Jeu > Meteo (fichier Config/DefaultGame.ini).
//  Lus par le SERVEUR au demarrage de la simulation ; un changement en cours de partie n'est pris en compte
//  qu'a la partie suivante (ou par Weather.Restart).
// =====================================================================
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Meteo"))
class VOXELWEATHERMODULE_API UWeatherSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	/** Faux : aucune simulation (le monde reste au temps "normal" de la saison, sans nuages ni pluie). */
	UPROPERTY(Config, EditAnywhere, Category = "General")
	bool bEnabled = true;

	/**
	 * Rayon (en cellules) de la fenetre envoyee a chaque joueur. 13 cellules de 4 km = 52 km : la distance
	 * d'affichage visee. 27 x 27 cellules x 8 octets = 5,8 Ko a chaque pas de simulation.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Reseau", meta = (ClampMin = "1", ClampMax = "40"))
	int32 SendRadiusCells = 13;

	/** Pas de rattrapage au plus par image : au-dela (Clock.Skip de plusieurs jours), la meteo repart de l'instant demande. */
	UPROPERTY(Config, EditAnywhere, Category = "General", meta = (ClampMin = "1", ClampMax = "1000"))
	int32 MaxCatchUpSteps = 36;

	UPROPERTY(Config, EditAnywhere, Category = "Simulation")
	FWeatherSimParams Sim;

	virtual FName GetCategoryName() const override { return TEXT("Game"); }
};
