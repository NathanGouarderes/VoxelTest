#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Weather/WeatherSim.h"
#include "WeatherRenderSubsystem.generated.h"

class ADirectionalLight;
class APawn;
class AVolumetricCloud;
class UDecalComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UMaterialParameterCollection;
class UPointLightComponent;
class UProceduralMeshComponent;
class USceneCaptureComponent2D;
class UTexture2D;
class UTextureRenderTarget2D;
class UWeatherClientComponent;
struct FWeatherLightningNet;

/** Un emplacement d'eclair (on en garde 4, reutilises : pas de creation de composant pendant un orage). */
USTRUCT()
struct FWeatherBoltSlot
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> Mesh;
	UPROPERTY()
	TObjectPtr<UPointLightComponent> Light;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> Material;

	double StartRealSeconds = -1.0;   // < 0 : libre
	uint16 Seed = 0;
	float Energy = 0.0f;              // 0..1
	bool bGround = false;
	FVector Ground = FVector::ZeroVector;   // point d'impact (cm du monde)
	FVector Glow = FVector::ZeroVector;     // centre de la lueur dans le nuage (cm du monde)
};

/** Mesures du rendu (Weather.RenderInfo). */
struct FWeatherRenderStats
{
	int32 Quality = 0;
	int32 Drops = 0;            // instances de gouttes allouees
	float VisibleShare = 0.0f;  // part affichee (intensite de la pluie)
	float SnowShare = 0.0f;
	float Wetness = 0.0f;
	float SnowDepthCm = 0.0f;   // neige au sol affichee (phase 5)
	bool bSeasonCollection = false;   // la collection MPC_WeatherSeason est en place
	int32 BoltsShown = 0;       // depuis le debut
	int32 CoverageUploads = 0;
	int32 OcclusionCaptures = 0;
	bool bCloudMaterialApplied = false;
	bool bAssetsMissing = false;
};

// =====================================================================
//  Rendu de la meteo (mission meteo, phase 3), sur chaque machine qui AFFICHE (client, solo, serveur
//  d'ecoute ; jamais sur un serveur dedie). Il ne lit que le UWeatherClientComponent du joueur local et
//  les eclairs qu'il recoit : aucun echange reseau de plus.
//
//  - Nuages : le Volumetric Cloud du niveau recoit M_WeatherClouds ; une petite texture (une case par
//    cellule meteo de la fenetre recue) lui dit ou sont les nuages, la pluie et les orages. 4 mises a jour/s.
//  - Pluie et neige : des milliers de petits carres (un seul appel de dessin, instances) que le materiau
//    place dans une boite autour de la camera. Le C++ ne fait que calculer un decalage commun par image.
//  - Sol mouille : un decal autour de la camera, opacite = humidite (monte sous la pluie, seche ensuite).
//  - Abri : une capture de profondeur vue du dessus (40 m) dit ou il y a un toit ; ni pluie ni sol mouille dessous.
//  - Eclairs : trace genere de la graine recue, lumiere breve, lueur dans les nuages.
//
//  Reglages : Weather.Quality 0..3, Weather.Render 0|1 ; Parametres du projet > Jeu > Meteo > Rendu.
// =====================================================================
UCLASS()
class VOXELWEATHERMODULE_API UWeatherRenderSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UWeatherRenderSubsystem* Get(const UWorld* World);

	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	/** Debug : impose une meteo a l'affichage local (rien n'est envoye, la simulation n'est pas touchee). */
	void SetForced(const FWeatherCell& Cell);
	void ClearForced();
	bool IsForced() const { return bForced; }
	/** La meteo imposee par Weather.Force, ou nul. Le brouillard (phase 4) s'en sert aussi. */
	const FWeatherCell* GetForcedCell() const { return bForced ? &Forced : nullptr; }

	/** Debug : un eclair dessine localement, sans passer par le serveur (banc de mesure). */
	void PlayLocalStrike(const FVector& GroundCm, uint16 Seed, uint8 Energy, bool bGround);

	/**
	 * Banc GPU : temps GPU moyen, rendu coupe puis chaque qualite, sous un orage impose. Attend 20 s (terrain
	 * charge) avant de mesurer. Resultat dans le log, et une capture d'ecran par reglage (Saved/Screenshots).
	 */
	void StartGpuBench(int32 FramesPerConfig);
	/**
	 * Phase 5 : banc GPU de la neige au sol. Ciel clair impose, sans neige, puis 30 cm, puis 4 cm (plaques), puis
	 * de nouveau sans neige. Une capture par reglage (SeasonBench_*), resultat dans le log.
	 */
	void StartSeasonBench(int32 FramesPerConfig);

	/**
	 * Test de la carte d'abri : des que le terrain est la sous la camera, relit la carte et compare chaque
	 * hauteur qu'elle donne a un rayon tire vers le bas au meme point. Verifie l'orientation de l'image et
	 * l'unite de la profondeur (une erreur de sens donnerait des ecarts de plusieurs metres sur un terrain en pente).
	 */
	void RequestShelterTest() { bShelterTestPending = true; }

	const FWeatherRenderStats& GetStats() const { return Stats; }

	/** Diagnostic dans le log : etat de l'acteur des nuages et compilation de chaque materiau de la meteo. */
	void LogDiagnostics() const;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	// ---- Mise en place (une fois, quand le joueur local et sa camera existent) ----
	bool bSetupDone = false;
	bool bSetupFailed = false;

	UPROPERTY()
	TObjectPtr<AActor> Host;   // acteur local (non replique) qui porte les composants ci-dessous

	UPROPERTY()
	TObjectPtr<UMaterialInterface> BoltMaterial;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> CloudMID;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> PrecipMID;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> WetMID;

	UPROPERTY()
	TObjectPtr<AVolumetricCloud> CloudActor;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> OriginalCloudMaterial;   // remis quand le rendu est coupe
	float OriginalLayerBottomKm = 5.0f;                     // idem : la couche du niveau
	float OriginalLayerHeightKm = 10.0f;
	bool bOriginalCloudShadows = false;                     // idem : l'ombre des nuages du soleil
	float OriginalCloudShadowStrength = 1.0f;
	bool bCloudApplied = false;
	TWeakObjectPtr<ADirectionalLight> Sun;

	UPROPERTY()
	TObjectPtr<UTexture2D> Coverage;
	double LastCoverageRealSeconds = -1.0;
	// Fenetre que decrit la texture : coin (cm du monde), taille (cm). Changee en meme temps que la texture.
	FVector2D WindowOriginCm = FVector2D::ZeroVector;
	FVector2D WindowSizeCm = FVector2D(1.0, 1.0);
	bool bHaveWindow = false;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Precip;
	int32 PrecipInstances = 0;

	UPROPERTY()
	TObjectPtr<UDecalComponent> WetDecal;

	// ---- Phase 5 : neige au sol et parametres de saison ----
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> SnowMID;
	UPROPERTY()
	TObjectPtr<UDecalComponent> SnowDecal;
	UPROPERTY()
	TObjectPtr<UMaterialParameterCollection> SeasonCollection;   // nul si absente : le reste marche sans elle

	UPROPERTY()
	TObjectPtr<USceneCaptureComponent2D> OcclusionCapture;
	UPROPERTY()
	TObjectPtr<UTextureRenderTarget2D> OcclusionTarget;
	double LastOcclusionRealSeconds = -1.0;
	FVector OcclusionCenterCm = FVector::ZeroVector;   // ou la derniere capture a ete prise
	bool bOcclusionValid = false;

	UPROPERTY()
	TArray<FWeatherBoltSlot> Bolts;

	// ---- Etat qui evolue ----
	int32 AppliedQuality = -1;
	bool bRenderOn = false;
	float Wetness = 0.0f;
	float SnowDepthCm = 0.0f;         // neige au sol affichee (cm), lissee (phase 5)
	FVector2D CloudDriftCm = FVector2D::ZeroVector;   // decalage du bruit des nuages par le vent
	FVector RainDriftCm = FVector::ZeroVector;        // deplacement cumule de la pluie (chute + vent)
	FVector SnowDriftCm = FVector::ZeroVector;
	bool bForced = false;
	FWeatherCell Forced;
	FWeatherRenderStats Stats;

	// ---- Banc GPU ----
	int32 BenchConfig = -1;      // -1 : pas de banc ; 0 = rendu coupe, 1..4 = qualite 0..3
	int32 BenchFrame = 0;
	int32 BenchFrames = 120;
	double BenchAccumMs = 0.0;
	TArray<double> BenchResults;
	bool bBenchSavedForced = false;
	FWeatherCell BenchSavedCell;
	int32 BenchSavedQuality = 2;
	int32 BenchSavedRender = 1;
	double BenchStartRealSeconds = 0.0;

	bool bShelterTestPending = false;
	void RunShelterTest();

	bool TrySetup(UWorld* World);
	void ApplyQuality(int32 Quality);
	void SetRenderOn(bool bOn);
	void UpdateCoverage(const UWeatherClientComponent* Comp, double GameSeconds, const FVector& CameraCm);
	void UpdateClouds(const FWeatherCell& Here, float DeltaTime);
	void UpdatePrecipitation(const FWeatherCell& Here, const FVector& CameraCm, float DeltaTime, float SkyLux);
	void UpdateWetness(const FWeatherCell& Here, const FVector& CameraCm, float DeltaTime);
	/** Phase 5 : decal de neige au sol autour de la camera, et collection de parametres de saison. */
	void UpdateSnowAndSeason(const FWeatherCell& Here, const FVector& CameraCm, float DeltaTime);
	void UpdateOcclusion(const FVector& CameraCm, APawn* ViewPawn);
	void StartBolt(const FWeatherLightningNet& Strike, const FVector& CameraCm);
	void UpdateBolts(const FVector& CameraCm, float SkyLux);
	void TickBench();

	// ---- Banc de la neige au sol (phase 5) ----
	int32 SeasonBenchConfig = -1;   // -1 : pas de banc ; 0 sans neige, 1 30 cm, 2 4 cm, 3 sans neige
	int32 SeasonBenchFrame = 0;
	int32 SeasonBenchFrames = 120;
	double SeasonBenchAccumMs = 0.0;
	TArray<double> SeasonBenchResults;
	double SeasonBenchStartRealSeconds = 0.0;
	void TickSeasonBench();
	/** Meteo imposee pendant le banc : ciel clair, -2 C, sans pluie, SnowCm de neige au sol. */
	void ForceSeasonBenchCell(float SnowCm);
	/** Eclairement actuel du soleil (ou de la lune) en lux : sert d'echelle a la luminosite des gouttes et des eclairs. */
	float GetSkyLux() const;
};
