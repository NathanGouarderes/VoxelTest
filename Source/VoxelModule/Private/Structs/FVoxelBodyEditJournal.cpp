#include "../../Public/Structs/FVoxelBodyEditJournal.h"
#include "../../VoxelModule/Public/Components/UVoxelBodyComponent.h"

void FVoxelBodyEditJournal::PostReplicatedAdd(const TArrayView<int32> AddedIndices, int32 FinalSize)
{
	if (!TargetVoxelBody)
	{
		return;
	}
	for (const int32 Index : AddedIndices)
	{
		TargetVoxelBody->ReceiveReplicatedStrike(Items[Index]);
	}
}