#pragma once

#include "Collapse/VoxelCollapse.h"
#include "Structs/FTerrainGenerator.h"
#include "Structs/FVoxelBrushIndex.h"
#include "Settlement/FSettlementPlan.h"

/** Photo du monde, lisible depuis un autre fil. Meme ordre que la generation : terrain, batiments, pinceaux, editions. */
struct VOXELMODULE_API FCollapseWorld
{
	TSharedPtr<const FTerrainConfig, ESPMode::ThreadSafe>   Terrain;
	TSharedPtr<const FSettlementPlan, ESPMode::ThreadSafe>  Plan;
	TSharedPtr<const FVoxelBrushIndex, ESPMode::ThreadSafe> Brushes;
	TMap<FIntVector, TMap<int32, FVoxelDataStructure>>      Edits;      // par troncon
	int32 ChunkSize = 32;
	int32 VoxelCm = 10;
};

/** Ce qu'il faut pour refaire le calcul, chez n'importe qui. */
struct VOXELMODULE_API FCollapseTicket
{
	int32 FromSeq = 0;                              // premier trou
	int32 ToSeq = 0;                                // dernier pinceau lu
	int32 Part = 0;                                 // 0 = le sol, sinon numero du batiment
	int32 Version = VoxelCollapse::AlgorithmVersion;
	int32 WeakPerMille = 0;                         // 0 = a cause d'un trou. Sinon la pluie : la matiere ne porte plus que cette part

	/** Une seule case dans la ligne du journal : version, puis faiblesse. */
	int32 Packed() const { return Version + WeakPerMille * 256; }
	static int32 VersionOf(int32 Packed) { return Packed & 255; }
	static int32 WeakOf(int32 Packed) { return Packed >> 8; }
};

struct VOXELMODULE_API FCollapsePart
{
	FCollapseTicket Ticket;
	TSharedPtr<const FVoxelPatch, ESPMode::ThreadSafe> Patch;   // vide : rien ne tombe
	TArray<FCollapsePiece> Pieces;
	int32 Fallen = 0;                               // voxels
	int32 Lost = 0;                                 // 0 attendu
	int32 MissingPerMille = 0;                      // batiment : part de matiere partie (trou + chute)
	int32 MarginPerMille = MAX_int32;               // appui / besoin du plus faible point qui tient
	int32 RoofPerMille = 0;                         // batiment : part du toit partie
	bool  bHeld = false;                            // ce qui tombe touchait encore quelque chose : il a pu craquer
	int32 WarnSeconds = 0;                          // il craque avant de ceder : 0, ou 2 a 6 secondes
	int32 Floors = 0;                               // etages decrits ci-dessous, 4 au plus
	int32 UnderPerMille[4] = {};                    // part de l'etage couverte de gravats, ou partie avec eux
	int32 DepthCm[4] = {};                          // hauteur moyenne au-dessus de qui s'y trouve
	int32 Loose = 0;                                // controle : cellules deja detachees, sans aucun appui (decor)
	int32 Cells = 0;
	int32 CellVox = 1;
	double Ms = 0.0;
};

namespace VoxelCollapse
{
	/** Un trou, ou plusieurs regroupes. */
	struct FHole { FIntVector Center = FIntVector::ZeroValue; int32 Radius = 0; };

	VOXELMODULE_API void HolesOf(const FCollapseWorld& World, const FCollapseTicket& Ticket, TArray<FHole>& Out);
	/** Batiments touches par ces trous ou par la chute du sol, tries par numero. */
	VOXELMODULE_API void BuildingsTouched(const FCollapseWorld& World, const TArray<FHole>& Holes, const FVoxelPatch* Ground, TArray<int32>& OutIds);
	/** Une partie. Earlier : parties deja resolues du meme lot, dans l'ordre. */
	VOXELMODULE_API void ResolvePart(const FCollapseWorld& World, const FCollapseTicket& Ticket, const TArray<FCollapsePart>& Earlier, const FCollapseRules& Rules, const IVoxelCollapse& Impl, FCollapsePart& Out);
	/** Un batiment dangereux cede sous la pluie : sa matiere ne porte plus que WeakPerMille. */
	VOXELMODULE_API void ResolveYield(const FCollapseWorld& World, int32 BuildingId, int32 AtSeq, int32 WeakPerMille, const FCollapseRules& Rules, const IVoxelCollapse& Impl, FCollapsePart& Out);
	/** Tout le lot : le sol, puis les batiments. Ne rend que ce qui tombe, plus l'etat de chaque batiment touche. */
	VOXELMODULE_API void ResolveAll(const FCollapseWorld& World, int32 FromSeq, int32 ToSeq, const FCollapseRules& Rules, const IVoxelCollapse& Impl, TArray<FCollapsePart>& Out);
	/** Monde d'origine : combien de cellules cedent faute d'appui sans que personne n'ait rien touche ? 0 attendu.
	 *  Ce qui flottait deja est compte a part : la comparaison avant / apres le protege. */
	VOXELMODULE_API int32 CheckBuilding(const FCollapseWorld& World, int32 BuildingId, const FCollapseRules& Rules, const IVoxelCollapse& Impl, FCollapsePart& Out);
	VOXELMODULE_API int32 CheckRelief(const FCollapseWorld& World, const FIntVector& Min, const FIntVector& SizeCells, int32 CellVox, const FCollapseRules& Rules, const IVoxelCollapse& Impl, int32& OutMargin, int32& OutLoose);
}
