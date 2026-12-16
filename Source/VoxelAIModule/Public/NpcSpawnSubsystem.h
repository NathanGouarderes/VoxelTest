#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "NpcSpawnSubsystem.generated.h"

class APNJBase;
class UNpcArchetype;

/**
 * LE seul endroit qui cree des PNJ incarnes. Serveur uniquement.
 *
 * Un sous-systeme de monde : une instance par monde, creee avant le BeginPlay des acteurs,
 * detruite avec le monde. Pas besoin de le poser dans la map ni de le chercher avec GetAllActorsOfClass.
 * Acces : GetWorld()->GetSubsystem<UNpcSpawnSubsystem>().
 *
 * Commande console (Standalone, serveur d'ecoute, ou console du serveur dedie) :
 *   VoxelAI.SpawnNpcs <nombre> [espacement en cm]
 * Elle utilise la classe et l'archetype enregistres par un ANpcDebugSpawner pose dans la map.
 */
UCLASS()
class VOXELAIMODULE_API UNpcSpawnSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/**
	 * Cree un PNJ en trois temps :
	 *   1) SpawnActorDeferred : l'acteur existe, ses composants aussi, mais BeginPlay n'a PAS eu lieu ;
	 *   2) ApplyArchetype + identite : tout est en place avant que le corps voxel ne lise ses donnees ;
	 *   3) FinishSpawning : PostInitializeComponents (le controleur IA est cree ici), puis BeginPlay.
	 * La position est recalee sur le sol des DONNEES voxel (pas besoin d'attendre le mesh).
	 * Renvoie nullptr sur un client, ou si la classe est nulle.
	 */
	UFUNCTION(BlueprintCallable, Category = "PNJ")
	APNJBase* SpawnNpc(TSubclassOf<APNJBase> NpcClass, UNpcArchetype* Archetype, FVector Location, float Yaw = 0.0f, int64 SimNpcId = 0);

	/** Cree Count PNJ en grille carree autour de Center. Renvoie le nombre de PNJ crees. */
	UFUNCTION(BlueprintCallable, Category = "PNJ")
	int32 SpawnNpcGrid(TSubclassOf<APNJBase> NpcClass, UNpcArchetype* Archetype, FVector Center, int32 Count, float SpacingCm = 300.0f);

	/** Pose le point sur le sol voxel : sol + demi-hauteur + 2 cm. Faux si aucun sol trouve (manager absent...). */
	static bool FindGroundSpawnLocation(UWorld* World, const FVector& Desired, float CapsuleHalfHeight, FVector& OutLocation);

	/** Valeurs utilisees par la commande console. Enregistrees par ANpcDebugSpawner. */
	UPROPERTY()
	TSubclassOf<APNJBase> DefaultNpcClass;

	UPROPERTY()
	TObjectPtr<UNpcArchetype> DefaultArchetype;
};
