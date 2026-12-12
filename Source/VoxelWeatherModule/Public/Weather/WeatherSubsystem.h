#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Weather/WeatherSim.h"
#include "WeatherSubsystem.generated.h"

class APlayerController;
class UCanvas;
class UWeatherClientComponent;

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

	/** Debug (serveur) : pose une depression ou un anticyclone au point du monde. */
	bool SpawnSystemAt(const FVector& WorldCm, bool bLow, float StrengthHPa, float RadiusKm, float LifeDays);
	/** Debug (serveur) : relit les reglages et repart de l'heure actuelle. */
	void Restart();

	/** Le composant de meteo du joueur local (client comme serveur). Nul tant qu'il n'est pas arrive. */
	UWeatherClientComponent* FindLocalClientComponent() const;

	// Vue de debug : champ affiche dans la fenetre du joueur (tous) et sur tout le domaine (simulateur seulement).
	EWeatherDebugField LocalDebugField = EWeatherDebugField::None;
	EWeatherDebugField MapDebugField = EWeatherDebugField::None;

	// Mesures (Weather.Info).
	double TotalStepMs = 0.0;
	int64 StepCount = 0;
	int64 SentBytes = 0;
	int32 SentSnapshots = 0;
	double FirstSendRealSeconds = -1.0;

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

	void TryStart();
	/** Envoie a un joueur la fenetre autour de son pion (ou de sa camera). */
	void SendTo(APlayerController* PC, UWeatherClientComponent* Comp);
	void SendToAll(bool bOnlyNewcomers);
	UWeatherClientComponent* EnsureComponent(APlayerController* PC, bool& bOutCreated);

	void DrawDebug(UCanvas* Canvas, APlayerController* PC);
	void DrawLocalWindow(UCanvas* Canvas, APlayerController* PC);
	void DrawWholeMap(UCanvas* Canvas, APlayerController* PC);
};
