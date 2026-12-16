#include "NpcDebugSpawner.h"
#include "NpcSpawnSubsystem.h"
#include "PNJBase.h"
#include "NpcArchetype.h"
#include "Engine/World.h"
#include "TimerManager.h"

ANpcDebugSpawner::ANpcDebugSpawner()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;   // rien a montrer aux clients : ce sont les PNJ qui sont repliques
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ANpcDebugSpawner::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority())
	{
		return;   // client : le serveur s'en occupe
	}

	if (UNpcSpawnSubsystem* Spawner = GetWorld()->GetSubsystem<UNpcSpawnSubsystem>())
	{
		Spawner->DefaultNpcClass = NpcClass;
		Spawner->DefaultArchetype = Archetype;
	}

	if (Count > 0)
	{
		GetWorldTimerManager().SetTimer(SpawnTimer, this, &ANpcDebugSpawner::SpawnNow, FMath::Max(DelaySeconds, 0.01f), false);
	}
}

void ANpcDebugSpawner::SpawnNow()
{
	if (UNpcSpawnSubsystem* Spawner = GetWorld()->GetSubsystem<UNpcSpawnSubsystem>())
	{
		Spawner->SpawnNpcGrid(NpcClass, Archetype, GetActorLocation(), Count, SpacingCm);
	}
}
