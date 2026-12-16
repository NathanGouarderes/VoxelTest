#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "VoxelAIController.generated.h"

/**
 * CONTROLEUR des PNJ incarnes. N'existe que sur le serveur (chez un client, GetController() d'un PNJ = nullptr).
 *
 * Il ne connait que APawn / ACharacter, jamais ABaseCharacter ni APNJBase :
 * le meme controleur pilotera un titan ou un dragon.
 *
 * Pour l'instant une seule decision : l'ERRANCE (tuto "Faire marcher un PNJ", phase 5).
 *   choisir un point ATTEIGNABLE sur la navmesh -> MoveTo -> fin du deplacement -> pause -> recommencer.
 * Les pauses et les nouvelles tentatives passent par un timer, jamais par Tick.
 *
 * Tableau de decision (resultat -> reaction), voir OnMoveCompleted et WanderStep :
 *   requete : echec            -> la tuile n'est peut-etre pas construite : nouvel essai, attente qui DOUBLE
 *   requete : deja au but      -> petite pause, nouvelle destination
 *   final   : succes           -> pause normale, compteur d'echecs remis a zero
 *   final   : bloque / hors chemin (terrain creuse, poussee) -> nouvel essai court
 *   final   : annule           -> rien si c'est nous (nouveau MoveTo, arret) ; sinon relance apres une pause
 *   final   : invalide         -> nouvel essai, attente qui double
 */
UCLASS()
class VOXELAIMODULE_API AVoxelAIController : public AAIController
{
	GENERATED_BODY()

public:
	AVoxelAIController();

	/** Errance automatique des la possession. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Errance")
	bool bWanderOnPossess = true;

	/** Rayon de recherche d'une destination, en cm (15 m par defaut). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Errance", meta = (ClampMin = "100.0"))
	float WanderRadius = 1500.0f;

	/** Distance au but en dessous de laquelle le deplacement est reussi, en cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Errance", meta = (ClampMin = "0.0"))
	float AcceptanceRadius = 50.0f;

	/** Pause apres une arrivee : tiree entre ces deux valeurs, en secondes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Errance", meta = (ClampMin = "0.0"))
	float PauseMinSeconds = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Errance", meta = (ClampMin = "0.0"))
	float PauseMaxSeconds = 4.0f;

	/** Attente apres un premier echec ; elle double a chaque echec suivant, jusqu'a MaxRetrySeconds.
	 *  Sans ca : une requete par frame et par PNJ tant que la tuile n'existe pas (x300 PNJ). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Errance", meta = (ClampMin = "0.05"))
	float FirstRetrySeconds = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Errance", meta = (ClampMin = "0.05"))
	float MaxRetrySeconds = 8.0f;

	UFUNCTION(BlueprintCallable, Category = "Errance")
	void StartWandering();

	UFUNCTION(BlueprintCallable, Category = "Errance")
	void StopWandering();

protected:
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;
	virtual void OnMoveCompleted(FAIRequestID RequestID, const FPathFollowingResult& Result) override;

private:
	/** Choisit une destination et lance le deplacement. Appele par le timer uniquement. */
	void WanderStep();

	/** (Re)programme WanderStep dans Delay secondes. Un seul timer : un nouvel appel remplace l'ancien. */
	void ScheduleWander(float Delay);

	/** Echec : log, puis nouvel essai avec une attente qui double. */
	void ScheduleRetry(const TCHAR* Why);

	FTimerHandle WanderTimer;
	bool bWandering = false;
	bool bIssuingMove = false;   // vrai pendant notre propre appel a MoveTo
	int32 ConsecutiveFailures = 0;
};
