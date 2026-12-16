#include "FChunckGenJob.h"
#include "ChunckManager.h"

FChunkGenJob::FChunkGenJob(FIntVector InCoord, EChunkVariant InVariant, AChunckManager* Manager, int32 InLOD, int32 InGenerationId)
	: RenderLOD(InLOD), GenerationId(InGenerationId), Coord(InCoord), Variant(InVariant)
{
    if (Manager)
    {
        ChunkSize = Manager->ChunkSize;
        SettlementPlan = Manager->SettlementPlan;
    }
}
