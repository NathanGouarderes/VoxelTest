#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "TownLife/TownPopulation.h"
#include "TownLifeSubsystem.generated.h"

class AChunckManager;
class ATownCrowdActor;
class ATownFighter;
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

	// Heure du monde (secondes de jeu, avec fraction), la meme sur toutes les machines. bOutReady = false tant que
	// l'horloge n'est pas arrivee (client qui se connecte) : 0 est alors rendu.
	double GetGameSeconds(bool* bOutReady = nullptr) const;

	// Commandes de debug lancees avant que la population existe (-ExecCmds au demarrage) : executees des qu'elle
	// existe, au lieu d'etre perdues.
	void RunWhenReady(TFunction<void(UTownLifeSubsystem&)> Command);

	// La foule visible de cette machine (nulle sur un serveur dedie, ou tant qu'il n'y a rien a montrer).
	ATownCrowdActor* GetCrowd() const { return Crowd; }
	// Points de vue des joueurs locaux (cm) : la ou il faut montrer la foule.
	void GetLocalViewers(TArray<FVector>& OutCm) const;

	// Debug : la camera du premier joueur local suit cet habitant (INDEX_NONE : arret). TownLife.Watch.
	void SetWatched(int32 Resident) { WatchedResident = Resident; bWatchFlying = false; }
	int32 GetWatched() const { return WatchedResident; }
	// Un habitant en chemin pour encore au moins une minute reelle, le plus pres du centre du site (INDEX_NONE si
	// personne) : TownLife.Watch auto.
	int32 PickBusyWalker(int32 SiteId) const;

	// Habitants sortis de la foule (ATownFighter, sur chaque machine) : la foule ne les montre plus.
	void ClaimResident(uint32 Seed) { ClaimedSeeds.Add(Seed); }
	void ReleaseResident(uint32 Seed) { ClaimedSeeds.Remove(Seed); }
	// Serveur : sort un adulte de la foule a cote du premier joueur (et met le joueur pres de lui s'il est a moins
	// de 60 m). Remplace le precedent. Faux sur un client, ou tant que le joueur ou la population manquent.
	bool PromoteNearPlayer();
	void RemoveFighter();
	ATownFighter* GetFighter() const { return Fighter.Get(); }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	AChunckManager* FindManager();
	void RebuildPopulation(const TSharedPtr<const FSettlementPlan, ESPMode::ThreadSafe>& Plan);
	void TickPopulation();
	void TickCrowd();
	void TickWatch();
	// Une fois par partie, quand le joueur a ete pose sur le terrain : PromoteNearPlayer (TownLife.FighterAtStart).
	void TickFighterAtStart();

	TWeakObjectPtr<AChunckManager> Manager;
	TSharedPtr<const FSettlementPlan, ESPMode::ThreadSafe> BuiltFrom;   // garde la version lue en vie
	FTownPopulation Population;
	int32 VoxelSizeCm = 10;
	double LastRebuildRealSeconds = -1.0e9;
	double NextManagerSearchSeconds = 0.0;
	TArray<TFunction<void(UTownLifeSubsystem&)>> PendingCommands;
	UPROPERTY() TObjectPtr<ATownCrowdActor> Crowd;
	int32 WatchedResident = INDEX_NONE;
	bool bWatchFlying = false;
	TSet<uint32> ClaimedSeeds;
	TWeakObjectPtr<ATownFighter> Fighter;
	double PawnReadySince = -1.0;
	bool bFighterAtStartDone = false;
};
