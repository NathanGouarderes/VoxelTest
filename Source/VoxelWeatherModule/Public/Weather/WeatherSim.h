#pragma once

#include "CoreMinimal.h"
#include "WeatherSim.generated.h"

class FWorldMap;

// =====================================================================
//  SIMULATION METEO sur une grille grossiere (mission meteo, phase 2).
//
//  Calcul PUR : aucun acteur, aucun UObject. Le serveur la fait tourner (UWeatherSubsystem), le banc de test
//  hors moteur aussi. Les clients ne la font PAS tourner : ils recoivent l'etat des cellules proches.
//
//  Grille : cellules carrees de CellKm (4 km par defaut) qui couvrent tout le domaine de la carte (800 km).
//  Pourquoi 4 km : un front fait 100 a 300 km de large, une chaine de montagnes qui force la pluie 10 a 20 km ;
//  4 km resout les deux. Et le rendu (phase 3) verra une douzaine de cellules dans ses 50 km de vue.
//  200 x 200 = 40 000 cellules : un pas coute quelques millisecondes sur un seul coeur.
//
//  Modele, en quatre etages :
//    1) Climat de la carte (phase 4 du terrain) : temperature moyenne et ecart annuel, pluie annuelle, vent dominant.
//       La saison et l'heure en deduisent la temperature "normale" du moment.
//    2) Systemes de pression : depressions et anticyclones qui naissent au bord du domaine, cote d'ou vient le vent,
//       le traversent et meurent. Ils sont une FONCTION DU TEMPS : leur liste a l'instant t se recalcule depuis
//       la graine (tirage par heure de jeu), sans etat. On peut donc la reconstruire a n'importe quelle date.
//    3) Vent = vent dominant + vent du a la pression (geostrophique reduit au sol, devie vers les basses pressions).
//       Ascendance = depressions + fronts (froid etroit et actif, chaud large) + relief (vent qui monte la pente).
//    4) Humidite (seul etat vraiment memorise, avec l'ecart de temperature) : transportee par le vent,
//       alimentee par la mer et la vegetation, condensee en pluie quand l'air (refroidi par l'ascendance)
//       est sature. Pluie au vent des montagnes, air sec sous le vent. Neige sous 1,5 C. Orages par chaleur + humidite.
//
//  Flottants : la meteo est decidee par le SERVEUR seul et envoyee aux clients ; deux machines n'ont pas besoin
//  de la recalculer a l'identique. Elle reste deterministe SUR UNE MACHINE (ordre fixe, ParallelFor par lignes
//  independantes) : meme graine + meme date de depart = meme meteo, utile pour rejouer et deboguer.
// =====================================================================

USTRUCT()
struct VOXELWEATHERMODULE_API FWeatherSimParams
{
	GENERATED_BODY()

	// ---- Grille et pas de temps ----
	UPROPERTY(EditAnywhere, Category = "Grille", meta = (ClampMin = "1", ClampMax = "32"))
	int32 CellKm = 4;

	/** Un pas de simulation toutes les StepGameMinutes minutes de JEU (10 min = 25 s reelles a la vitesse 24). */
	UPROPERTY(EditAnywhere, Category = "Grille", meta = (ClampMin = "1", ClampMax = "180"))
	int32 StepGameMinutes = 10;

	/** Au demarrage, la simulation rejoue ces heures de jeu pour que l'humidite et les nuages soient deja en place. */
	UPROPERTY(EditAnywhere, Category = "Grille", meta = (ClampMin = "0", ClampMax = "240"))
	int32 SpinUpGameHours = 36;

	// ---- Depressions : frequence par jour (hiver / ete), creux, rayon, duree de vie ----
	UPROPERTY(EditAnywhere, Category = "Systemes", meta = (ClampMin = "0"))
	float LowsPerDayWinter = 0.6f;
	UPROPERTY(EditAnywhere, Category = "Systemes", meta = (ClampMin = "0"))
	float LowsPerDaySummer = 0.25f;
	UPROPERTY(EditAnywhere, Category = "Systemes", meta = (ClampMin = "1"))
	float LowDepthMinHPa = 8.0f;
	UPROPERTY(EditAnywhere, Category = "Systemes", meta = (ClampMin = "1"))
	float LowDepthMaxHPa = 28.0f;
	UPROPERTY(EditAnywhere, Category = "Systemes", meta = (ClampMin = "50"))
	float LowRadiusMinKm = 250.0f;
	UPROPERTY(EditAnywhere, Category = "Systemes", meta = (ClampMin = "50"))
	float LowRadiusMaxKm = 600.0f;
	UPROPERTY(EditAnywhere, Category = "Systemes", meta = (ClampMin = "0.5"))
	float LowLifeDaysMin = 2.0f;
	UPROPERTY(EditAnywhere, Category = "Systemes", meta = (ClampMin = "0.5"))
	float LowLifeDaysMax = 5.0f;

	// ---- Anticyclones ----
	UPROPERTY(EditAnywhere, Category = "Systemes", meta = (ClampMin = "0"))
	float HighsPerDayWinter = 0.15f;
	UPROPERTY(EditAnywhere, Category = "Systemes", meta = (ClampMin = "0"))
	float HighsPerDaySummer = 0.3f;
	UPROPERTY(EditAnywhere, Category = "Systemes", meta = (ClampMin = "1"))
	float HighStrengthMinHPa = 6.0f;
	UPROPERTY(EditAnywhere, Category = "Systemes", meta = (ClampMin = "1"))
	float HighStrengthMaxHPa = 16.0f;
	UPROPERTY(EditAnywhere, Category = "Systemes", meta = (ClampMin = "100"))
	float HighRadiusMinKm = 600.0f;
	UPROPERTY(EditAnywhere, Category = "Systemes", meta = (ClampMin = "100"))
	float HighRadiusMaxKm = 1100.0f;
	UPROPERTY(EditAnywhere, Category = "Systemes", meta = (ClampMin = "0.5"))
	float HighLifeDaysMin = 4.0f;
	UPROPERTY(EditAnywhere, Category = "Systemes", meta = (ClampMin = "0.5"))
	float HighLifeDaysMax = 8.0f;

	/** Vitesse minimale de deplacement des systemes (m/s) : 8 m/s = 700 km par jour de jeu. */
	UPROPERTY(EditAnywhere, Category = "Systemes", meta = (ClampMin = "0"))
	float MinSteeringMs = 8.0f;

	// ---- Vent ----
	/** Part du vent geostrophique qui reste au sol (frottement). */
	UPROPERTY(EditAnywhere, Category = "Vent", meta = (ClampMin = "0", ClampMax = "1"))
	float SurfaceWindFactor = 0.35f;
	/** Angle (degres) dont le vent au sol traverse les isobares vers les basses pressions. */
	UPROPERTY(EditAnywhere, Category = "Vent", meta = (ClampMin = "0", ClampMax = "60"))
	float InflowAngleDeg = 25.0f;
	UPROPERTY(EditAnywhere, Category = "Vent", meta = (ClampMin = "5"))
	float MaxWindMs = 35.0f;

	// ---- Humidite et pluie ----
	/** Refroidissement (C) d'une masse d'air pour une ascendance de 1 (front actif, ou pente bien face au vent). */
	UPROPERTY(EditAnywhere, Category = "Pluie", meta = (ClampMin = "0"))
	float LiftCoolingC = 4.0f;
	/** Vitesse verticale (m/s) du vent qui monte une pente pour une ascendance de 1. Echelle de 4 km : pentes lissees. */
	UPROPERTY(EditAnywhere, Category = "Pluie", meta = (ClampMin = "0.05"))
	float OrographicLiftMs = 1.0f;
	/** Ascendance a partir de laquelle l'eau condensee tombe toute en pluie (en dessous : une part seulement, le reste en nuage). */
	UPROPERTY(EditAnywhere, Category = "Pluie", meta = (ClampMin = "0.01"))
	float RainLiftMin = 0.5f;
	/** Humidite (g/kg par heure) qu'apporte la convergence d'une depression ou d'un front, pour une ascendance de 1. */
	UPROPERTY(EditAnywhere, Category = "Pluie", meta = (ClampMin = "0"))
	float FrontMoistureGkgH = 0.6f;
	/** Temps (heures) pour condenser l'exces d'humidite au-dessus de la saturation. */
	UPROPERTY(EditAnywhere, Category = "Pluie", meta = (ClampMin = "0.1"))
	float CondensationHours = 1.0f;
	/**
	 * Pluie (mm) produite par g/kg d'humidite condensee : epaisseur efficace de la colonne d'air humide.
	 * Calibree sur une annee simulee (banc de test, graine 965412, pas de 10 min) : la pluie moyenne des terres
	 * egale alors celle de la carte (environ 830 mm/an).
	 */
	UPROPERTY(EditAnywhere, Category = "Pluie", meta = (ClampMin = "0.1"))
	float PrecipMmPerGkg = 0.8f;
	/** Evaporation de la mer : temps (heures) pour ramener l'air a 85 % d'humidite. */
	UPROPERTY(EditAnywhere, Category = "Pluie", meta = (ClampMin = "0.5"))
	float SeaEvapHours = 12.0f;
	/** Evapotranspiration des terres : temps (heures), vers une humidite qui suit la pluie annuelle de la carte. */
	UPROPERTY(EditAnywhere, Category = "Pluie", meta = (ClampMin = "0.5"))
	float LandEvapHours = 48.0f;
	/** Au-dessous, la pluie tombe en neige (melange jusqu'a SnowBelowC + 1,5). */
	UPROPERTY(EditAnywhere, Category = "Pluie")
	float SnowBelowC = 0.0f;

	// ---- Orages ----
	/** Temperature (C) a partir de laquelle l'air humide devient instable l'apres-midi. */
	UPROPERTY(EditAnywhere, Category = "Orages")
	float StormMinTempC = 20.0f;
	/** Pluie (mm/h) d'un orage a pleine intensite. */
	UPROPERTY(EditAnywhere, Category = "Orages", meta = (ClampMin = "0"))
	float StormPrecipMmH = 20.0f;

	/** Ajoute a la graine du monde : change la meteo sans changer le terrain. */
	UPROPERTY(EditAnywhere, Category = "Graine")
	int32 SeedOffset = 7700;
};

/** Ce qu'il fait dans une cellule. Unites "humaines" : C, %, hPa, m/s, mm/h. */
struct FWeatherCell
{
	float TempC = 0.0f;         // temperature de l'air au sol
	float Humidity = 0.0f;      // humidite relative 0 .. 1
	float Cloud = 0.0f;         // couverture nuageuse 0 .. 1
	float PrecipMmH = 0.0f;     // precipitations (pluie ou neige en equivalent eau), mm/h
	float Snow = 0.0f;          // part de la precipitation qui tombe en neige 0 .. 1
	float Storm = 0.0f;         // orage 0 .. 1
	float WindU = 0.0f;         // vent vers l'est (m/s)
	float WindV = 0.0f;         // vent vers le nord (m/s)
	float PressureHPa = 0.0f;   // ecart a la pression normale (hPa) : negatif dans une depression
	float Lift = 0.0f;          // ascendance (sans unite, ~ -1 .. 2) : debug
};

/** Une depression (Strength < 0) ou un anticyclone (Strength > 0) a un instant donne. */
struct FWeatherSystem
{
	int64 Id = 0;               // heure de jeu de naissance * 4 + type : stable, lisible dans les logs
	bool bLow = true;
	double XM = 0.0;            // centre, en metres du domaine de la carte (0 = centre de la carte)
	double YM = 0.0;
	float VelX = 0.0f;          // deplacement (m/s)
	float VelY = 0.0f;
	float RadiusM = 0.0f;
	float StrengthHPa = 0.0f;   // valeur au centre a pleine force (negative pour une depression)
	float Envelope = 0.0f;      // 0 .. 1 : naissance, maturite, comblement
	float AgeDays = 0.0f;
	float LifeDays = 0.0f;
	bool bForced = false;       // pose par une commande de debug (Weather.Spawn)
	double BornSeconds = 0.0;   // systeme pose a la main : heure de jeu de sa naissance (double : 3e10 s en l'an 1000)
};

/** Statistiques d'un pas (debug et banc de test). */
struct FWeatherStepStats
{
	double Ms = 0.0;
	int32 Systems = 0;
	float MeanCloud = 0.0f;
	float RainingPct = 0.0f;    // part des cellules de TERRE ou il pleut ou neige (> 0,1 mm/h)
	float MaxPrecipMmH = 0.0f;
	int32 StormCells = 0;
};

class VOXELWEATHERMODULE_API FWeatherSim
{
public:
	/**
	 * Prepare la grille a partir de la carte (climat, relief, mer). Une fois, sur n'importe quel thread.
	 * Ne garde AUCUN pointeur vers la carte : tout ce qui sert est copie dans la grille.
	 */
	bool Init(const FWorldMap& Map, const FWeatherSimParams& InParams, int32 WorldSeed, FString& OutError);

	bool IsReady() const { return N > 0; }

	/**
	 * Place la simulation a l'instant GameSeconds : rejoue SpinUpGameHours a pas larges (30 min) pour
	 * mettre en place l'humidite, puis s'arrete exactement sur un multiple du pas.
	 */
	void StartAt(double GameSeconds);

	/**
	 * Avance jusqu'a GameSeconds par pas entiers, au plus MaxSteps pas. Renvoie le nombre de pas faits.
	 * En retard de plus de MaxSteps (Clock.Skip de plusieurs jours), on saute : StartAt(GameSeconds).
	 */
	int32 AdvanceTo(double GameSeconds, int32 MaxSteps);

	/** Un pas de StepSeconds secondes de jeu, de LastTime a LastTime + StepSeconds. */
	void Step(double StepSeconds);

	// ---- Lecture ----
	int32 GetSize() const { return N; }
	double GetCellM() const { return CellM; }
	double GetDomainHalfM() const { return HalfM; }
	double GetTime() const { return LastTime; }
	const FWeatherSimParams& GetParams() const { return Params; }
	const FWeatherStepStats& GetLastStats() const { return Stats; }
	const TArray<FWeatherSystem>& GetSystems() const { return Systems; }

	/** Cellule qui contient le point (metres du domaine), bornee a la grille. */
	FIntPoint CellAt(double XM, double YM) const;
	/** Etat de la cellule (I, J), bornee. */
	FWeatherCell GetCell(int32 I, int32 J) const;
	/** Altitude moyenne (m) et part d'eau (0..1) de la cellule : debug. */
	float GetElevationM(int32 I, int32 J) const;
	float GetWaterFraction(int32 I, int32 J) const;
	/** Temperature "normale" de la saison et de l'heure, sans meteo (debug). */
	float GetClimateTempC(int32 I, int32 J) const;

	/** Cumul de precipitations (mm) depuis le dernier ResetAccumulation : banc de test, calibration. */
	const TArray<float>& GetAccumulatedPrecipMm() const { return AccumPrecipMm; }
	float GetMapAnnualPrecipMm(int32 I, int32 J) const;
	void ResetAccumulation();

	/** Debug : ajoute un systeme pose a la main (centre XM, YM), vivant LifeDays a partir de maintenant. */
	void AddForcedSystem(bool bLow, double XM, double YM, float StrengthHPa, float RadiusKm, float LifeDays);

private:
	// ---- Grille statique (copiee de la carte a l'Init) ----
	FWeatherSimParams Params;
	uint32 Seed = 0;
	int32 N = 0;              // cellules par cote
	double CellM = 4000.0;
	double HalfM = 400000.0;  // demi-cote du domaine
	TArray<float> ElevM;      // altitude moyenne du sol (m), 0 sur la mer
	TArray<float> Water;      // part d'eau (mer, lac) 0..1
	TArray<float> TMean;      // temperature moyenne annuelle (C)
	TArray<float> TRange;     // ecart ete - hiver (C)
	TArray<float> PrecipYear; // pluie annuelle de la carte (mm)
	TArray<float> WindU0;     // vent dominant (m/s)
	TArray<float> WindV0;
	TArray<float> LatDeg;     // latitude (degres, + = nord)
	TArray<float> GradZX;     // pente du sol (m/m), lissee par la cellule
	TArray<float> GradZY;
	TArray<float> PSurfHPa;   // pression au sol moyenne (altitude)
	float SteerX = 1.0f;      // direction et vitesse de deplacement des systemes (vent dominant moyen)
	float SteerY = 0.0f;

	// ---- Etat ----
	double LastTime = 0.0;
	TArray<float> Q;          // humidite specifique (g/kg)
	TArray<float> TAnom;      // ecart de temperature apporte par les masses d'air (C)
	TArray<float> CloudPrev;  // nuages du pas precedent (amplitude jour-nuit)
	TArray<FWeatherSystem> Systems;
	TArray<FWeatherSystem> Forced;

	// ---- Sorties du dernier pas ----
	TArray<FWeatherCell> Cells;
	TArray<float> AccumPrecipMm;
	FWeatherStepStats Stats;

	// Tampons de transport (reutilises : pas d'allocation par pas).
	TArray<float> QNext;
	TArray<float> TNext;

	void RebuildSystems(double GameSeconds);
	void SpawnSlot(int64 Hour, bool bLow, double GameSeconds);
	float ClimateTemp(int32 Index, int32 DayOfYear, float HourOfDay, float Cloud) const;
	float SampleBilinear(const TArray<float>& Field, double FX, double FY, float Outside, bool& bOutside) const;
};
