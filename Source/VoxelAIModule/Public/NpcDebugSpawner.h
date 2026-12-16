#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "NpcDebugSpawner.generated.h"

class APNJBase;
class UNpcArchetype;

/**
 * Acteur de TEST a poser dans une map : cree des PNJ autour de lui au debut de la partie.
 * Il teste l'autorite : chez un client, il ne fait rien (le serveur cree, la replication montre).
 * Il enregistre aussi sa classe et son archetype pour la commande console VoxelAI.SpawnNpcs.
 */
UCLASS()
class VOXELAIMODULE_API ANpcDebugSpawner : public AActor
{
	GENERATED_BODY()

public:
	ANpcDebugSpawner();

	/** Le Blueprint enfant de APNJBase (il porte MeshCube et les reglages visuels). */
	UPROPERTY(EditAnywhere, Category = "PNJ")
	TSubclassOf<APNJBase> NpcClass;

	/** L'archetype applique a chaque PNJ cree. */
	UPROPERTY(EditAnywhere, Category = "PNJ")
	TObjectPtr<UNpcArchetype> Archetype;

	/** Nombre de PNJ crees au debut de la partie (0 = aucun, seulement la commande console). */
	UPROPERTY(EditAnywhere, Category = "PNJ", meta = (ClampMin = "0"))
	int32 Count = 1;

	UPROPERTY(EditAnywhere, Category = "PNJ", meta = (ClampMin = "50.0"))
	float SpacingCm = 300.0f;

	/** Attente avant la creation, en secondes : laisse le temps aux chunks autour du point de se generer. */
	UPROPERTY(EditAnywhere, Category = "PNJ", meta = (ClampMin = "0.0"))
	float DelaySeconds = 2.0f;

protected:
	virtual void BeginPlay() override;

private:
	void SpawnNow();
	FTimerHandle SpawnTimer;
};
