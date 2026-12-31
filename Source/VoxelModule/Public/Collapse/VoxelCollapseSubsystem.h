#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Tasks/Task.h"
#include "Collapse/CollapseResolve.h"
#include "VoxelCollapseSubsystem.generated.h"

class AChunckManager;

/** Un lot termine : un ou plusieurs trous, et tout ce qu'ils ont fait tomber. */
struct FCollapseNews
{
	TArray<VoxelCollapse::FHole> Holes;
	TArray<FCollapsePart> Parts;        // sans patch : batiment touche mais debout
	bool   bYield = false;              // aucun trou : un batiment dangereux a cede tout seul
	double Ms = 0.0;
};
DECLARE_MULTICAST_DELEGATE_OneParam(FOnCollapseDecided, const FCollapseNews&);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnCollapsePieces, const FCollapsePart&);

/**
 * Surveille les trous. SERVEUR : cherche ce qui tombe sur un autre fil, puis ajoute une ligne au journal par partie.
 * CLIENT : refait le calcul a partir de la ligne, et compare la somme.
 */
UCLASS()
class VOXELMODULE_API UVoxelCollapseSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()
public:
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UVoxelCollapseSubsystem, STATGROUP_Tickables); }
	virtual void Deinitialize() override;

	FCollapseRules Rules;
	FOnCollapseDecided OnDecided;       // SERVEUR : victimes et etats, a l'heure du trou
	FOnCollapsePieces  OnPieces;        // chacun chez soi : l'image
	FOnCollapsePieces  OnCrack;         // SERVEUR : il craque, la chute suit

	bool IsIdle() const { return PendingFrom < 0 && !Running.IsValid() && Queue.Num() == 0; }
	/** SERVEUR. Des trous sont faits, on ne sait pas encore ce qu'ils font tomber : la simulation attend. */
	bool IsDeciding() const { return PendingFrom >= 0 || Running.IsValid() || YieldIds.Num() > 0; }
	/** SERVEUR. Dans quel etat sont ces batiments, trous et chutes compris ? La reponse arrive plus tard, sur le fil du jeu. */
	void AskStates(TArray<int32> BuildingIds, TFunction<void(const TArray<FCollapsePart>&)> Then);
	bool IsOn() const;
	class ACollapseSceneActor* Scene();
	/** SERVEUR. La pluie acheve ce batiment. */
	void Yield(int32 BuildingId) { YieldIds.AddUnique(BuildingId); }
	/** CLIENT : contenu envoye par le serveur apres un ecart. */
	void ReceivePatch(int32 Seq, const TArray<uint8>& Bytes);
	TFunction<void(int32 Seq)> AskServer;   // pose par le lien reseau

	/** Mesure : dix secondes de calme, puis Buildings maisons percees au pied d'un coup (ou un trou de RadiusM metres), jusqu'au retour au calme. */
	void StartBench(int32 Buildings, double RadiusM, const FVector2D& AtM);

	int32 NumSearches = 0, NumFalls = 0, NumMismatch = 0;
	double WorstCommitMs = 0.0, WorstSearchMs = 0.0;

	static UVoxelCollapseSubsystem* Get(const UObject* WorldContext);
	AChunckManager* Manager();

private:
	void HandleHole(const struct FVoxelBrushOp& Op);
	void HandleNeeded(const struct FVoxelBrushOp& Op);
	void Start();
	void StartYield();
	void Commit(double BudgetMs);

	TWeakObjectPtr<class ACollapseSceneActor> ScenePtr;
	TWeakObjectPtr<AChunckManager> ManagerPtr;
	int32 PendingFrom = -1;             // premier trou pas encore etudie
	TSharedPtr<FCollapseNews, ESPMode::ThreadSafe> Running;
	UE::Tasks::FTask Task;
	TArray<int32> YieldIds;
	UE::Tasks::FTask StateTask;
	TSharedPtr<TArray<FCollapsePart>, ESPMode::ThreadSafe> States;
	TFunction<void(const TArray<FCollapsePart>&)> StatesThen;
	double DecidedAt = 0.0;
	struct FBench
	{
		int32 Stage = 0;                // 0 : rien, 1 : calme, 2 : apres
		int32 Buildings = 0;
		TArray<TPair<FVector, float>> Holes;   // a creuser, deux par image : une attaque n'en fait jamais cent dans la meme
		double RadiusM = 0.0, Began = 0.0, Quiet = 0.0;
		FVector2D AtM = FVector2D::ZeroVector;
		int32 Frames[2] = {}, Over33[2] = {};
		double Sum[2] = {}, Worst[2] = {};
	} Bench;
	void TickBench();
	double HoldUntil = 0.0;             // il craque : la chute attend quelques secondes
	TArray<FCollapsePart> Queue;        // parties decidees, pas encore ecrites

	int32 NeededSeq = -1;               // CLIENT
	TSharedPtr<FCollapsePart, ESPMode::ThreadSafe> Redo;
	UE::Tasks::FTask RedoTask;
	bool bAsked = false;
};
