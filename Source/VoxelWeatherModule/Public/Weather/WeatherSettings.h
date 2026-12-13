#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Weather/WeatherSim.h"
#include "WeatherSettings.generated.h"

// =====================================================================
//  Reglages de la meteo : Parametres du projet > Jeu > Meteo (fichier Config/DefaultGame.ini).
//  Simulation : lue par le SERVEUR au demarrage de la simulation ; un changement en cours de partie n'est pris
//  en compte qu'a la partie suivante (ou par Weather.Restart). Eclairs : relus par le serveur a chaque tirage.
//  Rendu : lu par chaque machine qui affiche, a chaque image (on peut regler en jeu dans l'editeur).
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
	 * d'affichage visee. 27 x 27 cellules x 12 octets = 8,7 Ko a chaque pas de simulation.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Reseau", meta = (ClampMin = "1", ClampMax = "40"))
	int32 SendRadiusCells = 13;

	/** Pas de rattrapage au plus par image : au-dela (Clock.Skip de plusieurs jours), la meteo repart de l'instant demande. */
	UPROPERTY(Config, EditAnywhere, Category = "General", meta = (ClampMin = "1", ClampMax = "1000"))
	int32 MaxCatchUpSteps = 36;

	UPROPERTY(Config, EditAnywhere, Category = "Simulation")
	FWeatherSimParams Sim;

	// ---------- Rendu (phase 3) : lu par chaque machine qui affiche, au demarrage du rendu ----------

	/** Faux : la meteo est simulee et envoyee, mais rien n'est dessine (ni nuages, ni pluie, ni eclairs). */
	UPROPERTY(Config, EditAnywhere, Category = "Rendu")
	bool bRenderEnabled = true;

	/** Altitude de la base des nuages (km au-dessus du sol de l'atmosphere, Z = 0) et epaisseur de la couche (km). */
	UPROPERTY(Config, EditAnywhere, Category = "Rendu", meta = (ClampMin = "0.1", ClampMax = "10"))
	float CloudLayerBottomKm = 1.2f;
	UPROPERTY(Config, EditAnywhere, Category = "Rendu", meta = (ClampMin = "0.5", ClampMax = "15"))
	float CloudLayerHeightKm = 8.0f;

	/** Opacite des nuages : extinction par metre d'un nuage plein. 0,05 = 99 % de la lumiere arretee en 100 m. */
	UPROPERTY(Config, EditAnywhere, Category = "Rendu", meta = (ClampMin = "0.001", ClampMax = "1"))
	float CloudExtinctionPerM = 0.05f;

	/** Taille d'une tuile du bruit qui decoupe les nuages (km) : plus grand = nuages plus gros. */
	UPROPERTY(Config, EditAnywhere, Category = "Rendu", meta = (ClampMin = "1", ClampMax = "100"))
	float CloudNoiseTileKm = 12.0f;

	/**
	 * Vitesse apparente des nuages = vent x ce facteur. A 1, un vent de 10 m/s deplace les nuages de 10 m/s :
	 * realiste, mais la meteo, elle, avance 24 fois plus vite (horloge) ; les deux ne collent pas. 4 = compromis :
	 * on voit les nuages filer sans que le ciel tourne comme en accelere.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Rendu", meta = (ClampMin = "0", ClampMax = "100"))
	float CloudDriftTimeScale = 4.0f;

	/**
	 * Lumiere du ciel dans les nuages, en part de l'eclairement du soleil (ou de la lune). Sans elle, la base d'un
	 * nuage epais vue de loin est noire. A regler a l'oeil : plus haut = horizon d'orage plus clair.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "Rendu", meta = (ClampMin = "0", ClampMax = "1"))
	float CloudAmbientShare = 0.08f;

	/** Luminosite des gouttes et des flocons (x l'estimation tiree de l'eclairement du soleil). */
	UPROPERTY(Config, EditAnywhere, Category = "Rendu", meta = (ClampMin = "0", ClampMax = "20"))
	float PrecipBrightness = 1.0f;

	/** Boite de pluie autour de la camera : cote (m) et hauteur (m). Plus grand = pluie visible plus loin, gouttes moins denses. */
	UPROPERTY(Config, EditAnywhere, Category = "Rendu", meta = (ClampMin = "10", ClampMax = "200"))
	float PrecipBoxM = 40.0f;
	UPROPERTY(Config, EditAnywhere, Category = "Rendu", meta = (ClampMin = "10", ClampMax = "200"))
	float PrecipBoxHeightM = 30.0f;

	/** Temps (minutes reelles) pour qu'un sol trempe seche, a 15 C sans pluie (plus vite au chaud, plus lentement au froid). */
	UPROPERTY(Config, EditAnywhere, Category = "Rendu", meta = (ClampMin = "0.5", ClampMax = "120"))
	float WetDryRealMinutes = 8.0f;

	// ---------- Brouillard (phase 4) : calcule par chaque machine qui affiche, lu a chaque image ----------

	/** Faux : le brouillard du niveau reste tel quel (ni vallees, ni mer, ni brume de pluie). */
	UPROPERTY(Config, EditAnywhere, Category = "Brouillard")
	bool bFogEnabled = true;

	/** Brouillard de vallee a pleine force : extinction par metre au fond. 0,03 = visibilite d'environ 100 m. */
	UPROPERTY(Config, EditAnywhere, Category = "Brouillard", meta = (ClampMin = "0", ClampMax = "1"))
	float ValleyFogExtinctionPerM = 0.03f;

	/** Epaisseur du brouillard de vallee a pleine force (m au-dessus du fond du creux). */
	UPROPERTY(Config, EditAnywhere, Category = "Brouillard", meta = (ClampMin = "5", ClampMax = "500"))
	float ValleyFogMaxThicknessM = 120.0f;

	/** Brouillard de mer a pleine force : extinction par metre au niveau de la mer. */
	UPROPERTY(Config, EditAnywhere, Category = "Brouillard", meta = (ClampMin = "0", ClampMax = "1"))
	float SeaFogExtinctionPerM = 0.02f;

	/** Epaisseur du brouillard de mer (m au-dessus de la mer). */
	UPROPERTY(Config, EditAnywhere, Category = "Brouillard", meta = (ClampMin = "10", ClampMax = "1000"))
	float SeaFogThicknessM = 200.0f;

	/** Brume de pluie : le brouillard du niveau est multiplie jusqu'a (1 + ce facteur) sous une forte pluie. */
	UPROPERTY(Config, EditAnywhere, Category = "Brouillard", meta = (ClampMin = "0", ClampMax = "20"))
	float RainHazeBoost = 2.0f;

	// ---------- Eclairs (phase 3) : decides par le SERVEUR ----------

	/** Eclairs par minute reelle dans une cellule d'orage a pleine force (4 x 4 km). */
	UPROPERTY(Config, EditAnywhere, Category = "Eclairs", meta = (ClampMin = "0", ClampMax = "60"))
	float LightningPerStormCellPerMinute = 2.0f;

	/** Part des eclairs qui touchent le sol ; les autres restent dans le nuage (une lueur, pas de trait). */
	UPROPERTY(Config, EditAnywhere, Category = "Eclairs", meta = (ClampMin = "0", ClampMax = "1"))
	float LightningGroundShare = 0.35f;

	/** Un joueur recoit les eclairs a moins de cette distance (km). */
	UPROPERTY(Config, EditAnywhere, Category = "Eclairs", meta = (ClampMin = "1", ClampMax = "100"))
	float LightningSendRadiusKm = 40.0f;

	/** Plafond d'eclairs par seconde reelle, toutes cellules confondues (protege le reseau sous un tres gros orage). */
	UPROPERTY(Config, EditAnywhere, Category = "Eclairs", meta = (ClampMin = "0.1", ClampMax = "50"))
	float LightningMaxPerSecond = 3.0f;

	virtual FName GetCategoryName() const override { return TEXT("Game"); }
};
