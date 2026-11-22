#include "../../Public/Structs/FVoxelEditJournal.h"
#include "ChunckManager.h"

void FVoxelEditJournal::PostReplicatedAdd(const TArrayView<int32> AddedIndices, int32 FinalSize)
{
	if (!LocalChunkManager)
	{
		return;
	}
	for (const int32 Index : AddedIndices)
	{
		if (Items.IsValidIndex(Index))
		{
			LocalChunkManager->ReceiveReplicatedBrushOp(Items[Index].Op);
		}
	}
}

