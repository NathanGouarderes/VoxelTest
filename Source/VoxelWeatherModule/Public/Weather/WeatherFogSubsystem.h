#pragma once

#include "CoreMinimal.h"
#include "Async/Future.h"
#include "Subsystems/WorldSubsystem.h"
#include "Rendering/ExponentialHeightFogData.h"
#include "Weather/WeatherSim.h"
#include "Weather/WeatherFog.h"
#include "WeatherFogSubsystem.generated.h"

class AExponentialHeightFog;
class ULocalFogVolumeComponent;

// =====================================================================
//  Brouillard (mission meteo, phase 4), sur chaque machine qui AFFICHE (jamais sur un serveur dedie).
//  Rien ne passe par le reseau : chaque client le deduit de la cellule meteo qu'il recoit deja, de l'horloge
//  du monde et de la carte du monde. Deux joueurs au meme endroit voient donc le meme brouillard.
//
//  - Brouillard de vallee : la nuit et le matin, air humide, calme et ciel degage. Il remplit les creux du
//    relief (un volume de brouillard local par creux, jusqu'a 8 autour de la camera), s'epaissit pendant
//    la nuit, se souleve et se dissipe quand le soleil monte.
//  - Brouillard de mer : air presque sature et brise legere, pres des cotes. Deuxieme couche du brouillard de
//    hauteur du niveau, posee au niveau de la mer.
//  - Brume : la pluie et l'air humide epaississent le brouillard de hauteur du niveau.
//
//  Le brouillard de hauteur du niveau est rendu tel quel quand ce systeme est coupe (Weather.Fog 0).
//  Reglages : Parametres du projet > Jeu > Meteo > Brouillard.
// =====================================================================
UCLASS()
class VOXELWEATHERMODULE_API UWeatherFogSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UWeatherFogSubsystem* Get(const UWorld* World);

	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	/** Debug : impose la force des trois brouillards (0..1). Les creux restent ceux du relief. */
	void SetForced(float Valley, float Sea, float Haze);
	void ClearForced() { bForced = false; }

	/** Debug : un creux de test sous la camera (rayon en metres, 0 pour l'enlever), pour voir le brouillard partout. */
	void SetTestBasin(double RadiusM);

	/** Etat dans le log : facteurs, creux trouves, volumes affiches, couts. */
	void LogInfo() const;

	/** Banc GPU : brouillard coupe, puis en marche, puis avec un creux sous la camera, puis coupe. */
	void StartGpuBench(int32 FramesPerConfig);

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	/** Le brouillard du niveau (ou un cree, s'il n'y en a pas) et les volumes ; faux si impossible. */
	bool TrySetup(UWorld* World, const FVector& Camera);
	/** Coupe : le brouillard du niveau reprend ses reglages, les volumes sont caches. */
	void SetOn(bool bOn);
	/** Lance la recherche des creux en tache de fond si la camera s'est assez deplacee. */
	void UpdateAnalysis(const FVector& Camera);
	/** Meteo au point de la camera : imposee (Weather.Force), recue du serveur, ou rien. */
	bool SampleWeather(UWorld* World, APlayerController* PC, const FVector& Camera, double GameSeconds, FWeatherCell& Out) const;
	void ApplyHeightFog();
	void ApplyVolumes();
	void TickBench();

	bool bSetupDone = false;
	bool bSetupFailed = false;
	bool bOn = false;

	UPROPERTY()
	TObjectPtr<AActor> Host;   // acteur local (non replique) qui porte les volumes
	UPROPERTY()
	TArray<TObjectPtr<ULocalFogVolumeComponent>> Volumes;
	UPROPERTY()
	TObjectPtr<AExponentialHeightFog> FogActor;
	bool bSpawnedFog = false;               // vrai : il n'y en avait pas dans le niveau, on l'a cree
	float OriginalDensity = 0.02f;          // reglages du niveau, remis quand le systeme est coupe
	float BaseDensity = 0.02f;              // densite de depart de la brume (celle du niveau, ou 0,01 si cree)
	FExponentialHeightFogData OriginalSecond;

	// ---- Creux du relief ----
	TFuture<FWeatherFogTerrain> PendingAnalysis;
	bool bAnalysisRunning = false;
	FWeatherFogTerrain Terrain;
	FVector LastRequestCm = FVector(1e30);
	double TestBasinRadiusM = 0.0;
	FWeatherFogBasin TestBasin;

	// ---- Forces (lissees dans le temps : la meteo recue change par paliers, le brouillard non) ----
	FWeatherFogFactors Target;              // ce que la meteo demande
	float Valley = 0.0f;                    // ce qui est affiche
	float Sea = 0.0f;
	float Haze = 0.0f;
	float Lift = 0.0f;                      // soulevement du brouillard de vallee (0..1)
	float SunElevationDeg = 0.0f;
	float Hour = 0.0f;
	bool bForced = false;
	float ForcedValley = 0.0f;
	float ForcedSea = 0.0f;
	float ForcedHaze = 0.0f;
	int32 VolumesShown = 0;
	int32 Analyses = 0;
	double LastAnalysisMs = 0.0;

	// ---- Banc GPU ----
	int32 BenchConfig = -1;    // -1 : pas de banc ; 0 coupe, 1 en marche, 2 + creux sous la camera, 3 coupe
	int32 BenchFrame = 0;
	int32 BenchFrames = 120;
	double BenchAccumMs = 0.0;
	TArray<double> BenchResults;
	double BenchStartRealSeconds = 0.0;
};
