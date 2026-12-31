#include "Collapse/CollapseMine.h"

// Ta version. Chaque fonction renvoie a la reference : remplace-les une par une.
// Guide : Docs/Reecriture_Effondrement.md. Essai en jeu : Voxel.Collapse.Impl 1. Tests : VoxelSim.Collapse.Mine

void FCollapseMine::BuildSupport(const FCollapseGrid& Grid, const FCollapseRules& Rules, FCollapseSupport& Out) const
{
	VoxelCollapse::Reference().BuildSupport(Grid, Rules, Out);
}

int32 FCollapseMine::FindFalling(const FCollapseGrid& Before, const FCollapseGrid& After, const FCollapseRules& Rules, TArray<uint8>& OutFalls) const
{
	return VoxelCollapse::Reference().FindFalling(Before, After, Rules, OutFalls);
}

void FCollapseMine::SplitPieces(const FCollapseGrid& Grid, const TArray<uint8>& Falls, const TArray<int32>& CutsZ, const FCollapseRules& Rules, TArray<FCollapsePiece>& Out) const
{
	VoxelCollapse::Reference().SplitPieces(Grid, Falls, CutsZ, Rules, Out);
}

int32 FCollapseMine::PlaceRubble(const FVoxelPatch& Falling, const FCollapseRules& Rules, FCollapseFloor& Floor, FVoxelPatch& Out) const
{
	return VoxelCollapse::Reference().PlaceRubble(Falling, Rules, Floor, Out);
}

int32 FCollapseMine::BuriedDepth(const FVoxelPatch& Patch, const FIntVector& Feet) const
{
	return VoxelCollapse::Reference().BuriedDepth(Patch, Feet);
}
