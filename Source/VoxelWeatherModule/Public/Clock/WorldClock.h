#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Sim/SimCalendar.h"
#include "WorldClock.generated.h"

class ADirectionalLight;

// =====================================================================
//  HORLOGE DU MONDE : la seule source de l'heure de jeu.
//
//  Principe : on ne replique PAS l'heure a chaque frame. On replique un "point d'ancrage" :
//      heure de jeu = AnchorGameSeconds + (heure serveur - AnchorServerSeconds) * Rate
//  ou "heure serveur" est GetServerWorldTimeSeconds() du GameState, que chaque client connait deja
//  (Unreal le synchronise tout seul). Chaque machine calcule donc l'heure elle-meme ; le reseau
//  ne transporte l'etat que lorsqu'il CHANGE (vitesse modifiee, pause, saut dans le temps).
//
//  Autorite : le serveur. Un client ne fait que lire.
//  Precision chez un client : l'ecart d'horloge serveur estime par Unreal (environ la moitie du ping),
//  multiplie par Rate. A 24x et 100 ms de ping : environ 1 seconde de jeu. Sans importance pour le rendu.
//  Les DECISIONS (meteo, catastrophes, PNJ) se prennent sur le serveur avec GetSimTime() : entier.
//
//  Qui cree l'horloge : UWorldClockSubsystem, au demarrage du monde, sur le serveur, si aucune n'est
//  posee dans le niveau. Pour changer les reglages, pose un AWorldClock dans le niveau.
// =====================================================================

// Etat replique : un seul bloc, pour que l'ancrage et la vitesse arrivent toujours ensemble.
USTRUCT()
struct FWorldClockState
{
	GENERATED_BODY()

	UPROPERTY() double AnchorGameSeconds = 0.0;     // heure de jeu (secondes) a l'instant d'ancrage
	UPROPERTY() double AnchorServerSeconds = 0.0;   // heure SERVEUR (GetServerWorldTimeSeconds) de ce meme instant
	UPROPERTY() double Rate = 24.0;                 // secondes de jeu par seconde reelle
	UPROPERTY() bool bPaused = false;               // en pause, l'heure reste AnchorGameSeconds
	UPROPERTY() uint32 Revision = 0;                // +1 a chaque changement (pour les logs et le debug)
};

// Previent d'un changement d'etat (vitesse, pause, saut). Appele sur le serveur ET chez les clients.
DECLARE_MULTICAST_DELEGATE_OneParam(FOnWorldClockChanged, const FWorldClockState& /*NewState*/);

UCLASS()
class VOXELWEATHERMODULE_API AWorldClock : public AActor
{
	GENERATED_BODY()

public:
	AWorldClock();

	// ---------- Reglages ----------

	// Duree d'un jour de jeu en minutes REELLES. 60 = 1 jour par heure (vitesse 24). 180 = 1 jour en 3 heures (vitesse 8).
	UPROPERTY(EditAnywhere, Category = "Horloge", meta = (ClampMin = "1"))
	double RealMinutesPerGameDay = 60.0;

	// Date de depart d'un monde neuf (sans sauvegarde d'horloge). An 1000 : meme origine que les tests des PNJ.
	UPROPERTY(EditAnywhere, Category = "Horloge")
	int32 StartYear = 1000;

	// Jour de l'annee, 1 .. 365. 79 = 20 mars, premier jour du printemps.
	UPROPERTY(EditAnywhere, Category = "Horloge", meta = (ClampMin = "1", ClampMax = "365"))
	int32 StartDayOfYear = 79;

	UPROPERTY(EditAnywhere, Category = "Horloge", meta = (ClampMin = "0", ClampMax = "23"))
	int32 StartHour = 8;

	// Sauvegarde de l'heure (serveur) : Saved/VoxelWorld/<SaveSlot>.vxclock.
	// SaveSlot DOIT etre le meme que WorldSaveSlot du ChunckManager, pour que l'heure suive le bon monde.
	UPROPERTY(EditAnywhere, Category = "Horloge|Sauvegarde")
	bool bSaveToDisk = true;

	UPROPERTY(EditAnywhere, Category = "Horloge|Sauvegarde")
	FString SaveSlot = TEXT("World");

	UPROPERTY(EditAnywhere, Category = "Horloge|Sauvegarde", meta = (ClampMin = "5"))
	float SaveIntervalRealSeconds = 30.f;

	// Le soleil : l'horloge tourne la lumiere directionnelle du niveau (chez chaque machine qui affiche).
	UPROPERTY(EditAnywhere, Category = "Horloge|Soleil")
	bool bDriveSunLight = true;

	// Lumiere a piloter. Vide = la premiere ADirectionalLight trouvee dans le niveau. Elle doit etre "Movable".
	UPROPERTY(EditInstanceOnly, Category = "Horloge|Soleil")
	TObjectPtr<ADirectionalLight> SunLight;

	// Latitude du centre du monde (Y = 0). +Y = nord : 111.32 km vers +Y = +1 degre.
	// Provisoire : la carte du monde portera sa latitude en phase 4 du terrain (climat) et l'horloge la lira.
	UPROPERTY(EditAnywhere, Category = "Horloge|Soleil", meta = (ClampMin = "-89", ClampMax = "89"))
	double CenterLatitudeDeg = 45.0;

	// Le soleil n'est tourne que s'il a bouge d'au moins cet angle. Chaque rotation invalide le cache des
	// ombres virtuelles (VSM) : tourner a chaque frame couterait du GPU. 0.1 degre = environ 1 rotation par seconde a 24x.
	UPROPERTY(EditAnywhere, Category = "Horloge|Soleil", meta = (ClampMin = "0.01"))
	double SunUpdateMinDeltaDeg = 0.1;

	// La nuit : sans autre lumiere, un soleil sous l'horizon n'eclaire plus rien et l'ecran devient noir.
	// La MEME lumiere devient alors la lune : direction opposee au soleil (pleine lune chaque nuit, simplification
	// en attendant les phases de la lune), faible intensite, teinte froide. Elle prend le relais au milieu du
	// crepuscule, quand le soleil est a TwilightDeg / 2 sous l'horizon : a cet instant les deux eclairent zero.
	UPROPERTY(EditAnywhere, Category = "Horloge|Nuit")
	bool bMoonLight = true;

	// Eclairement de la lune (lux). La vraie pleine lune donne 0.1 a 0.3 lux ; un peu plus, pour que l'adaptation
	// de l'oeil (exposition automatique) rende la nuit jouable.
	UPROPERTY(EditAnywhere, Category = "Horloge|Nuit", meta = (ClampMin = "0"))
	float MoonIntensityLux = 0.6f;

	UPROPERTY(EditAnywhere, Category = "Horloge|Nuit")
	FLinearColor MoonColor = FLinearColor(0.55f, 0.65f, 1.0f);

	// Profondeur du crepuscule (degres sous l'horizon) : de 0 a TwilightDeg / 2 le soleil s'eteint,
	// puis la lune monte jusqu'a son plein eclat a TwilightDeg.
	UPROPERTY(EditAnywhere, Category = "Horloge|Nuit", meta = (ClampMin = "0.5", ClampMax = "18"))
	double TwilightDeg = 6.0;

	// ---------- Lecture : toutes les machines ----------

	double GetGameSeconds() const;              // avec fraction : pour le rendu
	FSimTime GetSimTime() const;                // entier (arrondi vers le bas) : pour les decisions
	FSimDate GetDate() const { return SimCalendar::ToDate(GetSimTime()); }
	const FWorldClockState& GetState() const { return State; }

	double GetLatitudeAt(const FVector& WorldCm) const;
	FSimSunState GetSunAt(const FVector& WorldCm) const;

	// ---------- Ecriture : serveur seulement (renvoie false ailleurs, sans rien changer) ----------

	bool SetRate(double NewRate);                                // secondes de jeu par seconde reelle, 0 .. 100000
	bool SetPaused(bool bNewPaused);
	bool SkipGameSeconds(int64 Seconds);                         // en avant seulement : Seconds > 0
	bool JumpToNext(int32 DayOfYear0, int32 Hour, int32 Minute); // prochaine occurrence STRICTEMENT future
	bool SaveNow(bool bSynchronous, FString& OutMessage) const;

	FOnWorldClockChanged OnClockChanged;

	static FString GetSavePath(const FString& Slot);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	UPROPERTY(ReplicatedUsing = OnRep_State)
	FWorldClockState State;

	UFUNCTION()
	void OnRep_State();

	double GetServerSeconds() const;
	void Reanchor(double NewAnchorGameSeconds);   // nouvel ancrage a "maintenant", sans publier
	void CommitState(const TCHAR* Why);           // Revision + 1, envoi aux clients, delegue, log
	void InitializeOnServer();                    // lit la sauvegarde ou part de la date de depart
	bool LoadFromDisk(int64& OutGameSeconds, FString& OutMessage) const;
	void UpdateSunLight();
	ADirectionalLight* ResolveSunLight();

	double LastSaveRealSeconds = 0.0;
	TWeakObjectPtr<ADirectionalLight> CachedSun;
	FQuat LastSunRotation = FQuat::Identity;
	bool bHasSunRotation = false;
	bool bWarnedSunMobility = false;
	bool bWarnedNoSun = false;
	// Reglages de jour de la lumiere, lus une fois : la lune les remplace la nuit, le soleil les reprend le matin.
	bool bHasDayLight = false;
	float DayIntensity = 0.0f;
	FLinearColor DayColor = FLinearColor::White;
	float LastIntensity = -1.0f;
	bool bLoggedFirstState = false;
};
