#include "NpcSpawnSubsystem.h"
#include "VoxelAIModule.h"
#include "PNJBase.h"
#include "NpcArchetype.h"
#include "ChunckManager.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

APNJBase* UNpcSpawnSubsystem::SpawnNpc(TSubclassOf<APNJBase> NpcClass, UNpcArchetype* Archetype, FVector Location, float Yaw, int64 SimNpcId)
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_Client)
	{
		// Un client qui fait SpawnActor cree un FANTOME local, que personne d'autre ne voit.
		UE_LOG(LogVoxelAI, Warning, TEXT("SpawnNpc : appele sur un client, ignore (seul le serveur cree les PNJ)"));
		return nullptr;
	}
	if (!NpcClass)
	{
		UE_LOG(LogVoxelAI, Error, TEXT("SpawnNpc : NpcClass nulle"));
		return nullptr;
	}

	// Demi-hauteur : celle de l'archetype, sinon celle par defaut de la classe.
	const float HalfHeight = Archetype ? Archetype->CapsuleHalfHeight : 96.0f;
	FVector SpawnLocation = Location;
	if (!FindGroundSpawnLocation(World, Location, HalfHeight, SpawnLocation))
	{
		UE_LOG(LogVoxelAI, Warning, TEXT("SpawnNpc : pas de sol voxel sous %s, position gardee telle quelle"), *Location.ToCompactString());
	}
	const FTransform SpawnTransform(FRotator(0.0f, Yaw, 0.0f), SpawnLocation);

	// 1) Spawn differe : constructeur execute, BeginPlay PAS encore.
	APNJBase* Npc = World->SpawnActorDeferred<APNJBase>(NpcClass, SpawnTransform, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Npc)
	{
		UE_LOG(LogVoxelAI, Error, TEXT("SpawnNpc : SpawnActorDeferred a echoue"));
		return nullptr;
	}

	// 2) Identite et archetype, AVANT BeginPlay.
	Npc->SetSimNpcId((uint32)SimNpcId);
	if (Archetype)
	{
		Npc->ApplyArchetype(Archetype);
	}
	else
	{
		UE_LOG(LogVoxelAI, Warning, TEXT("SpawnNpc : %s cree sans archetype (valeurs du Blueprint)"), *Npc->GetName());
	}

	// 3) Fin du spawn : PostInitializeComponents (controleur IA), puis BeginPlay.
	Npc->FinishSpawning(SpawnTransform);
	return Npc;
}

int32 UNpcSpawnSubsystem::SpawnNpcGrid(TSubclassOf<APNJBase> NpcClass, UNpcArchetype* Archetype, FVector Center, int32 Count, float SpacingCm)
{
	if (Count <= 0)
	{
		return 0;
	}
	const int32 Side = FMath::CeilToInt(FMath::Sqrt((float)Count));   // grille carree juste assez grande
	const float HalfExtent = 0.5f * (Side - 1) * SpacingCm;
	int32 Spawned = 0;
	for (int32 i = 0; i < Count; ++i)
	{
		const FVector Offset((i % Side) * SpacingCm - HalfExtent, (i / Side) * SpacingCm - HalfExtent, 0.0f);
		if (SpawnNpc(NpcClass, Archetype, Center + Offset, 0.0f, 0))
		{
			++Spawned;
		}
	}
	UE_LOG(LogVoxelAI, Log, TEXT("SpawnNpcGrid : %d/%d PNJ crees autour de %s"), Spawned, Count, *Center.ToCompactString());
	return Spawned;
}

bool UNpcSpawnSubsystem::FindGroundSpawnLocation(UWorld* World, const FVector& Desired, float CapsuleHalfHeight, FVector& OutLocation)
{
	if (!World)
	{
		return false;
	}
	// Le sol d'apres les DONNEES (generateur + pinceaux + editions) : marche meme sans mesh ni collision.
	for (TActorIterator<AChunckManager> It(World); It; ++It)
	{
		float GroundZ = 0.0f;
		// Cherche jusqu'a 64 voxels (6,4 m) au-dessus si le point est dans la roche, 4096 (409,6 m) en dessous.
		if (It->FindVoxelGroundZ(Desired, 64, 4096, GroundZ))
		{
			OutLocation = FVector(Desired.X, Desired.Y, GroundZ + CapsuleHalfHeight + 2.0f);
			return true;
		}
		return false;
	}
	return false;
}

// ---------------------------------------------------------------------
// Commande console : VoxelAI.SpawnNpcs <nombre> [espacement]
// ---------------------------------------------------------------------
namespace
{
	void SpawnNpcsCommand(const TArray<FString>& Args, UWorld* World)
	{
		if (!World)
		{
			return;
		}
		UNpcSpawnSubsystem* Spawner = World->GetSubsystem<UNpcSpawnSubsystem>();
		if (!Spawner || !Spawner->DefaultNpcClass)
		{
			UE_LOG(LogVoxelAI, Warning, TEXT("VoxelAI.SpawnNpcs : pose un NpcDebugSpawner dans la map pour choisir la classe et l'archetype"));
			return;
		}
		const int32 Count = Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 1;
		const float Spacing = Args.Num() > 1 ? FCString::Atof(*Args[1]) : 300.0f;

		// Centre : devant le premier joueur trouve (sur un serveur dedie, aucun n'est "local").
		FVector Center = FVector::ZeroVector;
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			if (const APlayerController* PC = It->Get())
			{
				if (const APawn* Pawn = PC->GetPawn())
				{
					Center = Pawn->GetActorLocation() + Pawn->GetActorForwardVector() * 500.0f;
					break;
				}
			}
		}
		Spawner->SpawnNpcGrid(Spawner->DefaultNpcClass, Spawner->DefaultArchetype, Center, Count, Spacing);
	}

	FAutoConsoleCommandWithWorldAndArgs GSpawnNpcsCommand(
		TEXT("VoxelAI.SpawnNpcs"),
		TEXT("Cree N PNJ en grille devant le premier joueur (serveur). Usage : VoxelAI.SpawnNpcs <nombre> [espacement cm]"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SpawnNpcsCommand));
}
