#pragma once

#include "Collapse/VoxelCollapse.h"

class VOXELMODULE_API FCollapseReference : public IVoxelCollapse
{
public:
	virtual void BuildSupport(const FCollapseGrid& Grid, const FCollapseRules& Rules, FCollapseSupport& Out) const override;
	virtual int32 FindFalling(const FCollapseGrid& Before, const FCollapseGrid& After, const FCollapseRules& Rules, TArray<uint8>& OutFalls) const override;
	virtual void SplitPieces(const FCollapseGrid& Grid, const TArray<uint8>& Falls, const TArray<int32>& CutsZ, const FCollapseRules& Rules, TArray<FCollapsePiece>& Out) const override;
	virtual int32 PlaceRubble(const FVoxelPatch& Falling, const FCollapseRules& Rules, FCollapseFloor& Floor, FVoxelPatch& Out) const override;
	virtual int32 BuriedDepth(const FVoxelPatch& Patch, const FIntVector& Feet) const override;
};
