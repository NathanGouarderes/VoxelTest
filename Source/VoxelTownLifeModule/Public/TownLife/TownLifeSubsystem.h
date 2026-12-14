#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "TownLife/TownPopulation.h"
#include "TownLifeSubsystem.generated.h"

class AChunckManager;
struct FSettlementPlan;

// =====================================================================
//  VIE DES VILLES : le sous-systeme du monde, sur CHAQUE machine (serveur, clients), jamais replique.
//
//  Phase 1 : surveille le plan des villes (AChunckManager::SettlementPlan) et en reconstruit la population quand il
//  change. Le plan est un pointeur partage vers une version CONSTANTE : la croissance des villes publie une nouvelle
//  version au lieu de modifier l'ancienne. Comparer les pointeurs suffit donc a savoir s'il a change.
// =====================================================================
UCLASS()
class VOXELTOWNLIFEMODULE_API UTownLifeSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UTownLifeSubsystem* Get(const UWorld* World);

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	const FTownPopulation& GetPopulation() const { return Population; }
	bool HasPopulation() const { return Population.Residents.Num() > 0; }
	// Le plan dont la population est tiree (nul avant la generation des villes).
	const FSettlementPlan* GetPlan() const { return BuiltFrom.Get(); }
	int32 GetVoxelSizeCm() const { return VoxelSizeCm; }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	AChunckManager* FindManager();
	void RebuildPopulation(const TSharedPtr<const FSettlementPlan, ESPMode::ThreadSafe>& Plan);

	TWeakObjectPtr<AChunckManager> Manager;
	TSharedPtr<const FSettlementPlan, ESPMode::ThreadSafe> BuiltFrom;   // garde la version lue en vie
	FTownPopulation Population;
	int32 VoxelSizeCm = 10;
	double LastRebuildRealSeconds = -1.0e9;
	double NextManagerSearchSeconds = 0.0;
};
