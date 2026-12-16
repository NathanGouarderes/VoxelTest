#pragma once

#include "CoreMinimal.h"
#include "Settlement/FSettlementPlan.h"
#include "Settlement/SettlementCapital.h"
#include "Structs/FTerrainGenerator.h"
#include "Structs/FTerrainConfig.h"

struct FSettlementGenInput
{
	TSharedPtr<const FTerrainConfig, ESPMode::ThreadSafe> Config;
	FSettlementParams Params;
	FSettlementMaterials Materials;
	int32 VoxelSizeCm = 10;
	int32 SeaLevelVox = 0;
	TArray<TArray<FVector2D>> RiversXYVox;   // polylignes des rivieres, en voxels
};

// Generateur pur : sa propre instance de FTerrainGenerator (regle du projet), aucun etat partage.
class VOXELMODULE_API FSettlementGenerator
{
public:
	// Etape A : phases 1 (sites) et 2 (routes). La config ne contient PAS encore les routes.
	bool GenerateSitesAndRoads(const FSettlementGenInput& In, FSettlementPlan& OutPlan);
	// Etape B : phases 3, 4 et 5, puis identite et interieurs. La config CONTIENT les routes.
	bool GenerateLayouts(const FSettlementGenInput& In, FSettlementPlan& InOutPlan);

private:
	FTerrainGenerator Generator;

	// Option D, phase 6 : carte de la capitale, lue a l'etape A (AssignForms) et posee a l'etape B (BuildSite) sur le
	// site de forme Capital. Nulle : capitale procedurale (choix, carte manquante ou invalide).
	TSharedPtr<const FCapitalMap, ESPMode::ThreadSafe> Capital;
	// Choisit la capitale (mode, carte, site) avant la boucle des formes. Rend l'Id du site, INDEX_NONE si aucun.
	int32 ResolveCapital(const FSettlementGenInput& In, const FSettlementPlan& Plan);

	// Cellules interdites aux lots de croissance : routes et rivieres (grille de 16 vox = 1,6 m).
	static constexpr int32 GrowthBlockCellVox = 16;
	TSet<FIntPoint> GrowthBlocked;

	void BuildGrowthBlockers(const FSettlementGenInput& In, const FSettlementPlan& Plan);
	bool IsLotBlocked(const FBuildingDesc& D) const;
	void AddGrowthLot(FSettlementPlan& Plan, const FSettlementSite& Site, FBuildingDesc D, uint8 Kind, int64 Priority) const;
	// Faubourgs / village-rue : lots de part et d'autre des routes qui sortent du site.
	void AddRoadLots(const FSettlementGenInput& In, const FSettlementSite& Site, int32 MinDistVox, FSettlementPlan& Plan);

	void FindSites(const FSettlementGenInput& In, FSettlementPlan& Plan);
	void BuildRoads(const FSettlementGenInput& In, FSettlementPlan& Plan);
	// Option D, phase 4 : forme de chaque site (apres les routes : le village-rue en a besoin).
	void AssignForms(const FSettlementGenInput& In, FSettlementPlan& Plan);
	bool FindRoadPath(const FSettlementGenInput& In, const FIntPoint& FromVox, const FIntPoint& ToVox, TArray<FIntPoint>& OutPointsVox);
	void BuildSite(const FSettlementGenInput& In, const FSettlementSite& Site, FSettlementPlan& Plan);

	// Vie des villes, phase 9 : les foyers de chaque site votent pour les terres a cultiver (SettlementFields.cpp).
	void ChooseFields(const FSettlementGenInput& In, FSettlementPlan& Plan) const;

	float HeightAt(int32 X, int32 Y) const { return Generator.ComputeHeight((float)X, (float)Y); }
};
