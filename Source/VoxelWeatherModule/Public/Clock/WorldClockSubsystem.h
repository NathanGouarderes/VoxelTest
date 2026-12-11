#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Sim/SimCalendar.h"
#include "WorldClockSubsystem.generated.h"

class AWorldClock;

// =====================================================================
//  Point d'acces UNIQUE a l'heure du monde : meteo, catastrophes, simulation des PNJ, rendu.
//      UWorldClockSubsystem* Clock = UWorldClockSubsystem::Get(GetWorld());
//      if (Clock && Clock->IsReady()) { const FSimTime Now = Clock->GetSimTime(); }
//
//  Serveur : au debut de la partie, cree l'AWorldClock si le niveau n'en contient pas.
//  Client : attend que l'horloge arrive par le reseau (IsReady() = false jusque-la, quelques
//  centaines de millisecondes apres la connexion).
// =====================================================================
UCLASS()
class VOXELWEATHERMODULE_API UWorldClockSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UWorldClockSubsystem* Get(const UWorld* World);

	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	bool IsReady() const { return Clock.IsValid(); }
	AWorldClock* GetClock() const { return Clock.Get(); }

	// Valeurs neutres (0) tant que l'horloge n'est pas prete : tester IsReady() avant une decision.
	double GetGameSeconds() const;
	FSimTime GetSimTime() const;
	FSimDate GetDate() const { return SimCalendar::ToDate(GetSimTime()); }

	// Appeles par AWorldClock::BeginPlay / EndPlay.
	void RegisterClock(AWorldClock* InClock);
	void UnregisterClock(AWorldClock* InClock);

	// Previent quand l'horloge devient disponible (utile chez un client, ou elle arrive en retard).
	DECLARE_MULTICAST_DELEGATE_OneParam(FOnClockReady, AWorldClock* /*Clock*/);
	FOnClockReady OnClockReady;

protected:
	// Seulement les mondes de jeu (partie, PIE) : pas d'horloge dans le niveau ouvert dans l'editeur.
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	TWeakObjectPtr<AWorldClock> Clock;
};
