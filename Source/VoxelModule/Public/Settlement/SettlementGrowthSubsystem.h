#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "SettlementGrowthSubsystem.generated.h"

class AChunckManager;

// Phase 7 : fait vivre les villes en temps reel, sur le SERVEUR uniquement.
// Chaque jour de jeu : la simulation (FSettlementGrowthSim) decide ; ce sous-systeme
// pousse ses decisions dans le journal replique du ChunckManager. Les clients ne simulent rien :
// ils recoivent les batiments et leurs etapes de chantier par le journal.
//
// Commandes console (Standalone, ecoute, ou console du serveur dedie) :
//   Settlement.Growth.Speed <x>   multiplie la vitesse (3600 = 1 jour de jeu par seconde ; 0 = valeur du manager)
//   Settlement.Growth.Days <n>    avance de n jours d'un coup (etale sur quelques frames)
//   Settlement.Growth.Log         etat de chaque site
UCLASS()
class VOXELMODULE_API USettlementGrowthSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	void SetSpeed(float Multiplier) { SpeedOverride = FMath::Max(Multiplier, 0.f); }
	void AdvanceDays(int32 Days) { PendingDays = FMath::Clamp(PendingDays + Days, 0, MaxPendingDays); }
	void LogState();

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	static constexpr int32 MaxDaysPerTick = 30;      // au-dela, on etale : pas de gel de frame
	static constexpr int32 MaxPendingDays = 36500;   // 100 ans au plus en attente

	AChunckManager* FindManager();
	void RunOneDay(AChunckManager& Manager);

	TWeakObjectPtr<AChunckManager> CachedManager;
	double DayAccumulator = 0.0;
	float SpeedOverride = 0.f;
	int32 PendingDays = 0;
};
