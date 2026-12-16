#include "VoxelAIController.h"
#include "VoxelAIModule.h"
#include "NavigationSystem.h"
#include "Navigation/PathFollowingComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "TimerManager.h"

AVoxelAIController::AVoxelAIController()
{
	// Le controleur n'a rien a faire par frame : tout passe par des timers et des evenements.
	PrimaryActorTick.bCanEverTick = false;
}

void AVoxelAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	// Doit apparaitre UNE fois par PNJ, et seulement dans le log du serveur.
	UE_LOG(LogVoxelAI, Log, TEXT("%s possede %s (netmode %d)"), *GetName(), *GetNameSafe(InPawn), (int32)GetNetMode());
	if (bWanderOnPossess)
	{
		StartWandering();
	}
}

void AVoxelAIController::OnUnPossess()
{
	StopWandering();
	Super::OnUnPossess();
}

void AVoxelAIController::StartWandering()
{
	bWandering = true;
	ConsecutiveFailures = 0;
	ScheduleWander(1.0f);   // une seconde : laisse le temps au sol et a la nav d'arriver apres le spawn
}

void AVoxelAIController::StopWandering()
{
	bWandering = false;
	GetWorldTimerManager().ClearTimer(WanderTimer);
	StopMovement();
}

void AVoxelAIController::ScheduleWander(float Delay)
{
	if (!bWandering)
	{
		return;
	}
	// SetTimer sur le MEME handle remplace l'ancien : jamais deux errances en parallele.
	GetWorldTimerManager().SetTimer(WanderTimer, this, &AVoxelAIController::WanderStep, FMath::Max(Delay, 0.01f), false);
}

void AVoxelAIController::ScheduleRetry(const TCHAR* Why)
{
	++ConsecutiveFailures;
	// 0,5 s, 1 s, 2 s, 4 s, 8 s, 8 s... (le decalage est borne pour ne pas deborder).
	const float Delay = FMath::Min(MaxRetrySeconds, FirstRetrySeconds * (float)(1 << FMath::Min(ConsecutiveFailures - 1, 10)));
	UE_LOG(LogVoxelAI, Verbose, TEXT("%s : %s -> nouvel essai dans %.2f s (echec n%d)"),
		*GetNameSafe(GetPawn()), Why, Delay, ConsecutiveFailures);
	ScheduleWander(Delay);
}

void AVoxelAIController::WanderStep()
{
	APawn* MyPawn = GetPawn();
	if (!bWandering || !MyPawn)
	{
		return;
	}

	// En pleine chute (terrain creuse sous lui, spawn en l'air) : le suivi de chemin n'a pas de sens.
	// On attend l'atterrissage au lieu de compter un echec.
	if (const ACharacter* Char = Cast<ACharacter>(MyPawn))
	{
		if (Char->GetCharacterMovement() && Char->GetCharacterMovement()->IsFalling())
		{
			ScheduleWander(0.5f);
			return;
		}
	}

	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (!NavSys)
	{
		ScheduleRetry(TEXT("pas de systeme de navigation (client ?)"));
		return;
	}

	// "Atteignable" et pas seulement "navigable" : un point sur un pilier isole par un cratere
	// est navigable mais inaccessible. Plus cher (recherche dans le graphe), mais jamais un but impossible.
	FNavLocation Destination;
	if (!NavSys->GetRandomReachablePointInRadius(MyPawn->GetActorLocation(), WanderRadius, Destination))
	{
		ScheduleRetry(TEXT("aucun point atteignable (pas de navmesh sous le PNJ ?)"));
		return;
	}

	FAIMoveRequest Request(Destination.Location);
	Request.SetAcceptanceRadius(AcceptanceRadius);
	Request.SetAllowPartialPath(true);   // au plus pres plutot que fige ; a surveiller au bord des crateres

	// Premier resultat : la requete a-t-elle pu etre LANCEE ? (le second arrive dans OnMoveCompleted)
	// bIssuingMove : si un ancien deplacement est annule PENDANT cet appel, OnMoveCompleted saura
	// que c'est nous qui le remplacons (et ne programmera rien en double).
	bIssuingMove = true;
	const FPathFollowingRequestResult RequestResult = MoveTo(Request);
	bIssuingMove = false;
	switch (RequestResult.Code)
	{
	case EPathFollowingRequestResult::RequestSuccessful:
		UE_LOG(LogVoxelAI, Verbose, TEXT("%s : en route vers %s"), *GetNameSafe(MyPawn), *Destination.Location.ToCompactString());
		break;   // la suite viendra par OnMoveCompleted
	case EPathFollowingRequestResult::AlreadyAtGoal:
		ScheduleWander(FMath::FRandRange(PauseMinSeconds, PauseMaxSeconds));
		break;
	case EPathFollowingRequestResult::Failed:
	default:
		ScheduleRetry(TEXT("MoveTo refuse (pas de chemin)"));
		break;
	}
}

void AVoxelAIController::OnMoveCompleted(FAIRequestID RequestID, const FPathFollowingResult& Result)
{
	Super::OnMoveCompleted(RequestID, Result);

	UE_LOG(LogVoxelAI, Verbose, TEXT("%s : fin de deplacement, %s"), *GetNameSafe(GetPawn()), *Result.ToString());

	switch (Result.Code)
	{
	case EPathFollowingResult::Success:
		ConsecutiveFailures = 0;
		ScheduleWander(FMath::FRandRange(PauseMinSeconds, PauseMaxSeconds));
		break;
	case EPathFollowingResult::Blocked:
	case EPathFollowingResult::OffPath:
		// Terrain creuse devant lui, ou pousse hors de la navmesh : on repart vite vers ailleurs.
		ScheduleWander(0.25f);
		break;
	case EPathFollowingResult::Aborted:
		// Remplace par NOTRE MoveTo (bIssuingMove) ou arrete par StopWandering : rien a faire.
		// Annule par quelqu'un d'autre : sans relance, le PNJ resterait fige pour toujours.
		if (!bIssuingMove)
		{
			ScheduleWander(FMath::FRandRange(PauseMinSeconds, PauseMaxSeconds));
		}
		break;
	case EPathFollowingResult::Invalid:
	default:
		ScheduleRetry(TEXT("deplacement invalide"));
		break;
	}
}
