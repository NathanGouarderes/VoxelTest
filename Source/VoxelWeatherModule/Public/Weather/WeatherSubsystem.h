#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Weather/WeatherSim.h"
#include "WeatherSubsystem.generated.h"

class APlayerController;
class FWorldMap;
class UCanvas;
class UWeatherClientComponent;
struct FWeatherLightningNet;

/** Ce que la vue de debug affiche (Weather.Debug, Weather.Map). */
enum class EWeatherDebugField : uint8
{
	None,
	Cloud,
	Rain,
	Temperature,
	Wind,
	Pressure,
	Humidity,
	Storm,
	// Phase 5 : les trois premiers sont envoyes aux joueurs ; sol, debit et recolte ne sont que sur le serveur
	// (vue Weather.Map).
	SnowGround,
	Ice,
	Vegetation,
	Soil,
	Flow,
	Crop,
	Count
};

// =====================================================================
//  Meteo du monde (mission meteo, phase 2).
//
//  SERVEUR (et partie solo) : fait tourner FWeatherSim au rythme de l'horloge du monde, un pas toutes les
//  StepGameMinutes de jeu, et envoie a chaque joueur la fenetre de cellules autour de lui
//  (UWeatherClientComponent, pose sur son PlayerController).
//  CLIENT : ne simule rien ; il lit son UWeatherClientComponent.
//  Les deux : la vue de debug (Weather.Debug, Weather.Map), dessinee sur l'ecran.
//
//  Demarrage : il faut l'horloge (UWorldClockSubsystem) et la carte (FWorldMapRegistry, publiee par le
//  ChunckManager au debut de sa BeginPlay). Le sous-systeme essaie a chaque image jusqu'a ce que les deux soient la.
// =====================================================================
UCLASS()
class VOXELWEATHERMODULE_API UWeatherSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UWeatherSubsystem* Get(const UWorld* World);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	/** Vrai sur la machine qui simule (serveur, solo), une fois la simulation demarree. */
	bool IsSimulating() const { return bStarted && Sim.IsReady(); }
	const FWeatherSim& GetSim() const { return Sim; }

	/** Position du monde (cm) -> metres du domaine de la carte, et inverse. Faux tant que la carte n'est pas lue. */
	bool WorldToDomainM(const FVector& WorldCm, double& OutXM, double& OutYM) const;
	FVector DomainMToWorld(double XM, double YM) const;

	/**
	 * Phase 5 (serveur) : sol, neige, debit des rivieres et cultures au point du monde. C'est l'interface que liront
	 * l'eau dynamique (debit), la simulation des PNJ (recoltes) et les catastrophes (crues). Faux hors simulation.
	 */
	bool GetSurfaceAt(const FVector& WorldCm, FWeatherSurfaceCell& Out) const;

	/** Debug (serveur) : pose une depression ou un anticyclone au point du monde. */
	bool SpawnSystemAt(const FVector& WorldCm, bool bLow, float StrengthHPa, float RadiusKm, float LifeDays);
	/** Debug (serveur) : relit les reglages et repart de l'heure actuelle. */
	void Restart();
	/**
	 * Debug (serveur) : un eclair au point du monde (altitude du sol lue sur la carte), envoye aux joueurs proches
	 * comme un vrai. Faux si la simulation ne tourne pas sur cette machine.
	 */
	bool StrikeAt(const FVector& WorldCm, bool bGround, uint8 Energy);

	/** Le composant de meteo du joueur local (client comme serveur). Nul tant qu'il n'est pas arrive. */
	UWeatherClientComponent* FindLocalClientComponent() const;

	// Vue de debug : champ affiche dans la fenetre du joueur (tous) et sur tout le domaine (simulateur seulement).
	EWeatherDebugField LocalDebugField = EWeatherDebugField::None;
	EWeatherDebugField MapDebugField = EWeatherDebugField::None;

	// Mesures (Weather.Info).
	double TotalStepMs = 0.0;
	int64 StepCount = 0;
	// Phase 5 : recoltes deja annoncees dans le journal (totaux de la simulation au dernier message).
	int64 LoggedHarvestCells = 0;
	double LoggedHarvestYield = 0.0;
	int64 LastHarvestLogDay = MIN_int64;
	void LogHarvests();
	int64 SentBytes = 0;
	int32 SentSnapshots = 0;
	double FirstSendRealSeconds = -1.0;
	int32 StrikeCount = 0;        // eclairs decides
	int64 StrikeSentBytes = 0;    // octets envoyes pour eux (tous joueurs)

	static const TCHAR* FieldName(EWeatherDebugField F);
	static bool ParseField(const FString& Name, EWeatherDebugField& Out);

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	FWeatherSim Sim;
	bool bStarted = false;
	bool bInitFailed = false;
	bool bAnchorKnown = false;
	double AnchorXM = 0.0;   // decalage monde -> domaine (m) : l'origine du monde est posee sur la carte (terrain phase 6)
	double AnchorYM = 0.0;
	int32 SendRadiusCells = 13;
	int32 MaxCatchUpSteps = 36;
	FDelegateHandle DebugDrawHandle;

	// Eclairs (phase 3) : tirage 4 fois par seconde dans les cellules d'orage proches d'un joueur.
	TSharedPtr<const FWorldMap, ESPMode::ThreadSafe> WorldMap;   // pour l'altitude du sol au point d'impact
	double LightningAccumSeconds = 0.0;
	double LightningTokens = 0.0;   // seau a jetons : plafonne le nombre d'eclairs par seconde
	FRandomStream LightningRng;

	void TryStart();
	/** Envoie a un joueur la fenetre autour de son pion (ou de sa camera). */
	void SendTo(APlayerController* PC, UWeatherClientComponent* Comp);
	void SendToAll(bool bOnlyNewcomers);
	UWeatherClientComponent* EnsureComponent(APlayerController* PC, bool& bOutCreated);
	/** Position qui compte pour un joueur : son pion, sinon sa camera. */
	static FVector PlayerPoint(const APlayerController* PC);

	void TickLightning(float DeltaSeconds);
	/** Construit l'evenement d'un eclair au point du monde (cm) et l'envoie aux joueurs assez proches. */
	void EmitStrike(double WorldXCm, double WorldYCm, bool bGround, uint8 Energy);
	/** Altitude du sol (cm du monde) selon le relief de la carte ; 0 sans carte. */
	int32 GroundZFromMap(double WorldXCm, double WorldYCm) const;

	void DrawDebug(UCanvas* Canvas, APlayerController* PC);
	void DrawLocalWindow(UCanvas* Canvas, APlayerController* PC);
	void DrawWholeMap(UCanvas* Canvas, APlayerController* PC);
};
