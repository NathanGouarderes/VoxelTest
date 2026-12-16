#pragma once

#include "CoreMinimal.h"
#include "Settlement/SettlementTypes.h"
#include "Settlement/FBuildingDetail.h"
#include "FVoxelDataStructure.h"

class UWorld;

// Le plan de toutes les agglomerations. Une fois publie (TSharedPtr<const>), il est IMMUABLE :
// les workers le lisent sans verrou. Une modification (phase 7) cree une copie.
struct VOXELMODULE_API FSettlementPlan
{
	static constexpr int32 IndexCellVox = 128;    // 12,8 m : cellule de l'index spatial
	static constexpr int32 CrenelVox = 8;         // hauteur des creneaux
	static constexpr int32 ChimneyExtraVox = 6;   // la cheminee depasse du toit
	static constexpr int32 RoadCellVox = 16;      // grille des grandes routes (1,6 m)

	TArray<FSettlementSite> Sites;
	TArray<FRoadPath> Roads;
	TArray<FBuildingDesc> Buildings;      // ordre = priorite (le plus grand index gagne)
	TArray<FBuildingDetailPtr> Details;   // parallele a Buildings ; partage : copier le plan ne copie que des pointeurs
	TArray<FGrowthLot> GrowthLots;        // ou les habitants pourront batir (phases 6 et 7), tries par site, type, priorite
	// Rues de chaque site (option D, phase 3), par ordre de site. Partagees et immuables comme Details.
	TArray<TSharedPtr<const FSettlementStreetGrid, ESPMode::ThreadSafe>> StreetGrids;
	// Champs des villages et des villes (vie des villes, phase 9), par ordre de site. Choisis une fois a la generation :
	// la croissance copie le plan, donc les garde.
	TArray<FSettlementField> Fields;
	FSettlementMaterials Materials;
	FSettlementIdentityParams IdentityParams;
	int32 NextBuildingId = 1;
	int32 MaxTopZ = MIN_int32;

	// Vide les batiments et les lots (garde Sites, Roads, Materials, IdentityParams).
	void Reset();

	// Generation en lot : pas d'identite ni de detail avant EndBatch (la mairie n'existe peut-etre pas encore).
	void BeginBatch();
	void EndBatch();

	void RebuildIndex();
	int32 AddBuilding(const FBuildingDesc& Desc);   // garde Desc.Id s'il est > 0
	bool RemoveBuilding(int32 BuildingId);
	// Remplace un batiment existant (meme Id, meme rang de priorite) : etape de chantier, surelevation.
	bool UpdateBuilding(const FBuildingDesc& Desc);
	int32 FindBuildingIndex(int32 BuildingId) const;

	// Remplit les champs d'identite de B. Sans effet si deja attribuee. Deterministe.
	void AssignIdentity(FBuildingDesc& B) const;

	// Emprise alignee sur les axes du monde.
	bool IsFootprintFree(const FIntPoint& MinXY, const FIntPoint& SizeXY, int32 MarginVox) const;
	// Emprise d'un batiment, tournee ou non (Yaw, PivotXY : option D, phase 5).
	bool IsFootprintFree(const FBuildingDesc& Footprint, int32 MarginVox) const;
	bool IntersectsBox(const FIntVector& MinVox, const FIntVector& MaxVox) const;   // bornes incluses

	// Verite d'un voxel : true si un batiment impose ce voxel (OutMaterial peut valoir 0 = air).
	bool MaterialAt(const FIntVector& VoxelGlobal, int32 LOD, uint8& OutMaterial) const;
	// Ecrit les batiments dans un chunk deja rempli par le terrain (meme grille que le worker).
	void ApplyToChunk(TArray<FVoxelDataStructure>& Voxels, const FIntVector& ChunkCoord, int32 LOD, int32 ChunkSize) const;
	// Ecrit les batiments dans un cube de Size^3 echantillons : echantillon (i,j,k) = Origin + (i,j,k) * Step (voxels LOD0).
	// Sert au worker (via ApplyToChunk) et a la clipmap (volume padde, Step = 2^niveau). LOD > 0 : volumes pleins simplifies.
	void ApplyToVolume(TArray<FVoxelDataStructure>& Voxels, int32 Size, const FIntVector& Origin, int32 Step, int32 LOD) const;

	// ---- Rues (option D, phase 3) ----
	// Code StreetCell de la colonne (GX, GY) ; 0 hors des rues.
	uint8 StreetCellAt(int32 GX, int32 GY) const;
	// Surface imposee aux colonnes de rue d'un carre de N x N colonnes : colonne (x, y) = (OX + x*Step, OY + y*Step),
	// valeur dans Surfaces[x + y*N]. N'ECRIT que les colonnes de rue (paves ou terre battue) : les autres gardent la
	// surface du terrain (chemin, rien). Meme mecanisme que les zones « chemin » : MaterialIdAt pose ce materiau sur
	// les 4 premiers echantillons sous la surface, sans toucher a l'altitude.
	void FillStreetSurfaces(int32 OX, int32 OY, int32 Step, int32 N, uint8* Surfaces) const;
	// Meme principe pour les champs : terre retournee des lopins, terre tassee du passage et du chemin d'acces.
	// Appelee par FillStreetSurfaces, AVANT les rues.
	void FillFieldSurfaces(int32 OX, int32 OY, int32 Step, int32 N, uint8* Surfaces) const;
	// Une rue ou un champ dont le sol (+- 6,4 m) coupe cette boite ? Sert a regenerer les chunks charges avant le plan.
	bool IntersectsStreets(const FIntVector& MinVox, const FIntVector& MaxVox) const;
	// Centre de la cellule de rue la plus proche (sol compris), a MaxDistVox au plus. Faux hors des sites.
	bool FindNearestStreet(const FIntPoint& FromVox, int32 MaxDistVox, FIntVector& OutVox) const;
	// Vue de rue (debug, camera) : comme FindNearestStreet, plus la direction MONDE de l'axe de la grille ou la rue
	// continue le plus loin (MaxRunCells cellules au plus). Les rues d'un site tourne ne suivent pas les axes du monde.
	bool StreetViewAt(const FIntPoint& FromVox, int32 MaxDistVox, int32 MaxRunCells, FIntVector& OutVox, FVector2D& OutDir) const;
	// Itineraire par les rues entre deux points du MEME site (PNJ, debug) : centres de cellules aux changements de
	// direction, sol compris, du depart a l'arrivee. Chaque bout est d'abord ramene a la rue la plus proche (32 m au
	// plus). Faux si un bout est hors des rues ou si aucun chemin n'existe. OutExpanded : cellules visitees (cout).
	bool FindStreetRoute(const FIntPoint& FromVox, const FIntPoint& ToVox, TArray<FIntVector>& OutPoints, int32* OutExpanded = nullptr) const;

	uint32 ComputeChecksum() const;
	uint32 ComputeFieldsChecksum() const;
	void DrawDebug(const UWorld* World, const FVector& CenterCm, double RadiusCm, int32 VoxelSizeCm) const;

	static int32 GetTopZ(const FBuildingDesc& B);

private:
	TMap<FIntPoint, TArray<int32>> CellIndex;   // cellule d'index -> indices dans Buildings (croissants)
	TMap<int32, int32> SiteIndexById;           // Id de site -> index dans Sites
	TMap<int32, FIntPoint> CivicCenters;        // Id de site -> centre civique (voxels)
	TSet<FIntPoint> MajorRoadCells;             // cellules de RoadCellVox traversees par une grande route
	bool bBatch = false;

	void BuildIdentityCaches();
	void LogIdentityStats() const;
	void AddToIndex(int32 BuildingIndex);
	void GatherCandidates(int32 MinX, int32 MinY, int32 MaxX, int32 MaxY, TArray<int32>& Out) const;
	// Grille de rues qui contient ce point (nullptr sinon). Les sites ne se chevauchent pas : la premiere suffit.
	const FSettlementStreetGrid* FindStreetGrid(int32 GX, int32 GY) const;
	// Cellule de rue la plus proche de (CX, CY) dans la grille, en anneaux, a MaxRing cellules au plus.
	static bool NearestStreetCell(const FSettlementStreetGrid& S, int32 CX, int32 CY, int32 MaxRing, FIntPoint& OutCell);
};
