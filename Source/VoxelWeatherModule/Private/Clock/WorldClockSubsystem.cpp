#include "Clock/WorldClockSubsystem.h"
#include "Clock/WorldClock.h"
#include "VoxelWeatherModule.h"

#include "Engine/World.h"
#include "EngineUtils.h"

UWorldClockSubsystem* UWorldClockSubsystem::Get(const UWorld* World)
{
	return World ? World->GetSubsystem<UWorldClockSubsystem>() : nullptr;
}

bool UWorldClockSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UWorldClockSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	// Un client ne cree rien : l'horloge du serveur lui arrive par le reseau.
	if (InWorld.GetNetMode() == NM_Client)
	{
		return;
	}

	// Appele AVANT les BeginPlay des acteurs : une horloge posee dans le niveau existe deja,
	// mais ne s'est pas encore enregistree. On la cherche donc parmi les acteurs.
	TActorIterator<AWorldClock> It(&InWorld);
	if (It)
	{
		return;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.ObjectFlags |= RF_Transient;     // cree en jeu : jamais enregistre dans le niveau
	AWorldClock* Spawned = InWorld.SpawnActor<AWorldClock>(AWorldClock::StaticClass(), FTransform::Identity, Params);
	UE_LOG(LogVoxelWeather, Log, TEXT("HORLOGE | aucune horloge dans le niveau : %s avec les reglages par defaut"),
		Spawned ? TEXT("creee") : TEXT("ECHEC de la creation"));
}

void UWorldClockSubsystem::RegisterClock(AWorldClock* InClock)
{
	if (!InClock)
	{
		return;
	}
	if (Clock.IsValid() && Clock.Get() != InClock)
	{
		// Deux horloges : on garde la premiere, la seconde est ignoree (elle tourne pour rien).
		UE_LOG(LogVoxelWeather, Warning, TEXT("HORLOGE | deux horloges dans le monde (%s et %s) : seule la premiere compte, retire l'autre du niveau"),
			*Clock->GetName(), *InClock->GetName());
		return;
	}
	Clock = InClock;
	OnClockReady.Broadcast(InClock);
}

void UWorldClockSubsystem::UnregisterClock(AWorldClock* InClock)
{
	if (Clock.Get() == InClock)
	{
		Clock.Reset();
	}
}

double UWorldClockSubsystem::GetGameSeconds() const
{
	const AWorldClock* C = Clock.Get();
	return C ? C->GetGameSeconds() : 0.0;
}

FSimTime UWorldClockSubsystem::GetSimTime() const
{
	const AWorldClock* C = Clock.Get();
	return C ? C->GetSimTime() : 0;
}
