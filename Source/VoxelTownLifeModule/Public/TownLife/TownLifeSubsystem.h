#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "TownLife/TownPopulation.h"
#include "Sim/SimFieldView.h"
#include "Sim/SimTalkView.h"
#include "TownLife/TownGather.h"
#include "TownLife/TownInterior.h"
#include "TownLifeSubsystem.generated.h"

class AChunckManager;
class ATownCrowdActor;
class ATownFieldsActor;
class ATownFighter;
struct FSettlementPlan;
struct FVoxelBrushOp;
enum class ETownActivity : uint8;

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
	virtual void Deinitialize() override;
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
	// Les cultures visibles de cette machine (memes reserves).
	ATownFieldsActor* GetFields() const { return FieldsView; }
	// Points de vue des joueurs locaux (cm) : la ou il faut montrer la foule.
	void GetLocalViewers(TArray<FVector>& OutCm) const;
	// Les personnages de tous les joueurs connus de cette machine (cm), y compris les distants.
	void GetPlayerPawns(TArray<FVector>& OutCm) const;
	// Un danger a cet endroit : la foule de cette machine s'en eloigne (explosion, coup qui creuse).
	void ReportDanger(const FVector& Cm, float RadiusCm);

	// Debug : la camera du premier joueur local suit cet habitant (INDEX_NONE : arret). TownLife.Watch.
	// bFixedView : la camera garde sa direction (dans l'axe de la rue) au lieu de rester dans le dos de l'habitant ; pour
	// regarder quelqu'un qui tourne sur place (un enfant qui joue, un garde).
	void SetWatched(int32 Resident, bool bFixedView = false) { WatchedResident = Resident; WatchedSimNpc = 0; bWatchFlying = false; bWatchFixed = bFixedView; }
	// La camera suit un paysan du village simule au travail ; quand il a fini, un autre. TownLife.Watch simule.
	void SetWatchedSim() { WatchedResident = INDEX_NONE; WatchedSimNpc = MAX_uint32; bWatchFlying = false; bWatchFixed = false; }
	int32 GetWatched() const { return WatchedResident; }
	// Un habitant en chemin pour encore au moins une minute reelle, le plus pres du centre du site (INDEX_NONE si
	// personne) : TownLife.Watch auto.
	int32 PickBusyWalker(int32 SiteId) const;
	// Un habitant arrete dehors, occupe a cette activite (Work : de ce metier), le plus pres du centre du site.
	int32 PickOccupied(int32 SiteId, ETownActivity Activity, ETownTrade Trade) const;

	// Habitants sortis de la foule (ATownFighter, sur chaque machine) : la foule ne les montre plus.
	void ClaimResident(uint32 Seed) { ClaimedSeeds.Add(Seed); }
	void ReleaseResident(uint32 Seed) { ClaimedSeeds.Remove(Seed); }
	// Serveur : sort un adulte de la foule a cote du premier joueur (et met le joueur pres de lui s'il est a moins
	// de 60 m). Remplace le precedent. Faux sur un client, ou tant que le joueur ou la population manquent.
	bool PromoteNearPlayer();
	void RemoveFighter();
	ATownFighter* GetFighter() const { return Fighter.Get(); }

	// PNJ, phase 5 : la vue des champs du village simule, donnee par VoxelAIModule (ANpcFieldViewActor) a chaque nouvelle
	// version, sur chaque machine qui a un ecran. Pour ce site, les champs et les paysans de la vie des villes ne sont plus
	// dessines : ce sont ceux de la simulation, a leur place. Les autres sites ne changent pas.
	void SetSimVillage(int32 SiteId, const FSimFieldView& View);
	void ClearSimVillage();
	// Phase 8D : les conversations a montrer (sans texte), donnees par VoxelAIModule a chaque changement.
	void SetSimTalks(const TArray<FSimTalkView>& Talks) { SimTalks = Talks; }
	int32 GetSimSiteId() const { return SimSiteId; }
	// Phase 9D : les batiments proches de CE joueur et ceux qui y sont (ANpcInsideActor).
	void SetSimRooms(const TArray<FTownRoomView>& Rooms) { SimRooms = Rooms; }
	const TArray<FTownRoomView>& GetSimRooms() const { return SimRooms; }
	// Les places d'un batiment. Nul tant qu'elles se calculent (hors du fil principal, un batiment a la fois). Marche aussi
	// sur un serveur sans ecran : c'est la qu'il choisit qui se parle ou.
	const FTownRoom* GetRoom(int32 BuildingId);
	const TownPrison::FSite& GetPrison(int32 SiteId);
	// Phase 11E : les rassemblements proches de CE joueur (ANpcGatherActor).
	void SetSimGathers(const TArray<FTownGatherView>& Views) { SimGathers = Views; }
	const TArray<FTownGatherView>& GetSimGathers() const { return SimGathers; }
	// Serveur : ou se rassembler pres de ce batiment. Garde en memoire : le meme endroit a chaque fois. Searching : redemander un peu plus tard.
	EGatherSite GetGatherSite(const FVector2D& NearCm, double RadiusCm, FVector2D& OutCm);
	const FSimFieldView& GetSimView() const { return SimView; }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	AChunckManager* FindManager();
	void RebuildPopulation(const TSharedPtr<const FSettlementPlan, ESPMode::ThreadSafe>& Plan);
	void TickPopulation();
	void TickCrowd();
	void TickWatch();
	// TickWatch : la camera derriere ce point, le regard sur lui (en vol, sans collision).
	void PlaceWatchCamera(APlayerController* PC, APawn* Pawn, const FVector& Feet, float Yaw);
	// Le paysan simule suivi : ou il est. Faux si personne n'est au champ en ce moment.
	bool SimWatchSpot(FVector& OutFeet, float& OutYaw);
	// Une fois par partie, quand le joueur a ete pose sur le terrain : PromoteNearPlayer (TownLife.FighterAtStart).
	void TickFighterAtStart();

	// Le terrain vient d'etre creuse (sur chaque machine, dans le meme ordre) : les habitants proches ont peur.
	void HandleBrushOp(const FVoxelBrushOp& Op);

	TWeakObjectPtr<AChunckManager> Manager;
	FDelegateHandle BrushOpHandle;
	TSharedPtr<const FSettlementPlan, ESPMode::ThreadSafe> BuiltFrom;   // garde la version lue en vie
	FTownPopulation Population;
	int32 VoxelSizeCm = 10;
	double LastRebuildRealSeconds = -1.0e9;
	double NextManagerSearchSeconds = 0.0;
	TArray<TFunction<void(UTownLifeSubsystem&)>> PendingCommands;
	UPROPERTY() TObjectPtr<ATownCrowdActor> Crowd;
	UPROPERTY() TObjectPtr<ATownFieldsActor> FieldsView;
	int32 WatchedResident = INDEX_NONE;
	uint32 WatchedSimNpc = 0;                                // 0 : personne ; MAX_uint32 : le premier au travail
	bool bWatchFlying = false;
	bool bWatchFixed = false;
	TSet<uint32> ClaimedSeeds;
	TWeakObjectPtr<ATownFighter> Fighter;
	double PawnReadySince = -1.0;
	bool bFighterAtStartDone = false;

	// Village simule (phase 5).
	FSimFieldView SimView;
	TArray<FSimTalkView> SimTalks;
	int32 SimSiteId = INDEX_NONE;
	TArray<FTownRoomView> SimRooms;
	TArray<FTownGatherView> SimGathers;
	struct FGatherSite { FIntVector Key; bool bFound = false; FVector2D Cm = FVector2D::ZeroVector; TAtomic<bool> bDone{ false }; };
	TArray<TSharedPtr<FGatherSite, ESPMode::ThreadSafe>> GatherSites;
	const FSettlementPlan* GatherPlan = nullptr;
	void CollectWet(double ExtraCm, TArray<FVector>& Out) const;
	struct FRoomJob { FTownRoom Room; double Ms = 0.0; TAtomic<bool> bDone{ false }; };
	TSharedPtr<FRoomJob, ESPMode::ThreadSafe> RoomJob;
	TMap<int32, FTownRoom> RoomCache;
	const FSettlementPlan* RoomPlan = nullptr;               // le plan d'ou viennent ces places
	TownPrison::FSite PrisonSite;
	int32 PrisonFor = INDEX_NONE;
	TArray<uint32> SimClaimed;                               // paysans du site caches par nous (pas ceux d'un combattant)
	int32 SimClaimedSite = INDEX_NONE;
	const FSettlementPlan* SimClaimedPlan = nullptr;         // la population d'ou viennent ces graines
	// Cache les paysans de la vie des villes du site simule ; a refaire si le site ou la population change.
	void RefreshSimClaims();
};
