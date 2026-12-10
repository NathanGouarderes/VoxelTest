#include "Structs/FWaterBlockArray.h"
#include "WaterTileActor.h"

void FWaterBlockItem::PostReplicatedAdd(const FWaterBlockArray& InArraySerializer)
{
	if (InArraySerializer.Owner)
	{
		InArraySerializer.Owner->OnBlockReceived(BlockIndex, SurfaceMm);
	}
}

void FWaterBlockItem::PostReplicatedChange(const FWaterBlockArray& InArraySerializer)
{
	if (InArraySerializer.Owner)
	{
		InArraySerializer.Owner->OnBlockReceived(BlockIndex, SurfaceMm);
	}
}