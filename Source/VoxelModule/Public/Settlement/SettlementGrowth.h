#pragma once

#include "CoreMinimal.h"
#include "Settlement/FSettlementPlan.h"

// =====================================================================
//  Croissance des agglomerations par leurs habitants.
//
//  Ce n'est PAS l'IA d'un PNJ (deplacement, combat...) : c'est la couche "societe".
//  Des FOYERS (5 personnes en moyenne) naissent, meurent, migrent ; quand ils manquent
//  de toit, ils ouvrent un CHANTIER sur un lot libre, ou surelevent une maison du centre.
//
//  Phase 6 : RunHistory  -> N annees jouees a la generation, sur TOUTES les machines.
//            Entiers uniquement, ordre fixe : resultat identique partout, rien n'est replique.
//  Phase 7 : StepDay     -> un jour de jeu, sur le SERVEUR. Produit des requetes
//            (ajout, etape de chantier) que le sous-systeme envoie au journal replique.
//
//  Plus tard, les PNJ incarnes (APNJBase) iront travailler sur les chantiers :
//  GetConstructionSites leur dit ou aller. Ce sont eux qui donneront vie a la ville ;
//  la decision de batir reste ici, pour qu'une ville grandisse meme loin des joueurs.
// =====================================================================

struct FGrowthProject
{
	int32 BuildingId = 0;
	uint8 Stage = BuildStages::Foundations;
	int32 DaysLeft = 0;
	int32 Capacity = 0;          // personnes logees une fois acheve
	bool bSurelevation = false;
};

struct FSiteGrowth
{
	int32 SiteIndex = INDEX_NONE;   // dans Plan.Sites
	int32 SiteId = INDEX_NONE;
	ESettlementType Type = ESettlementType::Village;
	bool bUrban = false;
	bool bWalled = false;
	int32 Prosperity = 500;         // 0..1000 : eau, routes, carrefour ; module l'exode et l'attraction
	int64 PopMilli = 0;             // population en milliemes de personne (entiers : deterministe)
	int64 GrowthRemainder = 0;      // reste de la division, pour ne rien perdre jour apres jour
	int32 CapacityDone = 0;         // places dans les logis acheves
	int32 CapacityPlanned = 0;      // places dans les chantiers en cours
	int32 Cursor[GrowthLotKind::Count] = { 0, 0, 0 };
	TArray<int32> Lots[GrowthLotKind::Count];   // indices dans Plan.GrowthLots, deja tries par priorite
	int32 SurelevationTurn = 0;
	int32 BuiltTotal = 0;
	int32 SurelevationsTotal = 0;
	TArray<FGrowthProject> Projects;

	int32 Population() const { return (int32)(PopMilli / 1000); }
};

enum class EGrowthRequestOp : uint8
{
	Add,
	Update
};

struct FGrowthRequest
{
	EGrowthRequestOp Op = EGrowthRequestOp::Add;
	int32 SiteSlot = INDEX_NONE;   // dans GetSites()
	FBuildingDesc Desc;
	bool bSurelevation = false;
};

class VOXELMODULE_API FSettlementGrowthSim
{
public:
	// A appeler sur le plan genere (phases 1 a 5), AVANT RunHistory.
	void Init(const FSettlementPlan& Plan, const FSettlementGrowthParams& Params);
	bool IsInitialized() const { return bInit; }

	// Phase 6 : modifie le plan directement (batiments acheves). Toutes les machines, meme resultat.
	void RunHistory(FSettlementPlan& Plan);

	// Phase 7 : un jour de jeu. Ne modifie PAS le plan : renvoie des requetes a passer au journal.
	void StepDay(const FSettlementPlan& Plan, TArray<FGrowthRequest>& OutRequests);
	// A appeler apres chaque requete Add, avec le plan A JOUR et l'Id obtenu (0 si refuse).
	void OnAddResult(const FSettlementPlan& Plan, const FGrowthRequest& Request, int32 NewBuildingId);

	// Pour les PNJ incarnes, plus tard : le centre de chaque chantier (voxels).
	void GetConstructionSites(const FSettlementPlan& Plan, TArray<FIntVector>& OutCentersVox) const;

	void DebugLog(const FSettlementPlan& Plan) const;

	// Sauvegarde : ecrit (Ar.IsSaving) ou relit (Ar.IsLoading) ce qui evolue en jeu -- foyers, chantiers, jour.
	// Le reste (prosperite, listes de lots, type de site) est recalcule a l'identique par Init : il n'est pas sauve.
	// A la lecture : Init (et RunHistory) doivent avoir tourne sur le MEME plan de base. Tout ou rien :
	// en cas d'incoherence, renvoie false et ne touche a rien.
	bool SerializeState(FArchive& Ar);

	int64 GetDay() const { return Day; }
	const TArray<FSiteGrowth>& GetSites() const { return Sites; }

	static int32 CapacityOf(const FBuildingDesc& B, int32 PersonsPerHousehold);

private:
	FSettlementGrowthParams P;
	TArray<FSiteGrowth> Sites;
	int64 Day = 0;
	bool bInit = false;

	int32 MigrationPerMille(const FSiteGrowth& S) const;
	int32 MaxBuildsPerYear(ESettlementType T) const;
	int32 MaxProjects(ESettlementType T) const;
	int32 StageDays(uint8 Stage) const;
	static uint8 NextStage(uint8 Stage);

	void GrowPopulation(FSiteGrowth& S, int32 Days) const;
	bool NeedsHousing(const FSiteGrowth& S) const;
	bool IsInProject(const FSiteGrowth& S, int32 BuildingId) const;

	// Choisit la prochaine construction selon l'ordre medieval. Ne modifie pas le plan.
	bool PickNext(const FSettlementPlan& Plan, FSiteGrowth& S, FBuildingDesc& OutDesc, bool& bOutSurelevation) const;
	bool PickLot(const FSettlementPlan& Plan, FSiteGrowth& S, uint8 Kind, FBuildingDesc& OutDesc) const;
	bool PickSurelevation(const FSettlementPlan& Plan, const FSiteGrowth& S, FBuildingDesc& OutDesc) const;
};
