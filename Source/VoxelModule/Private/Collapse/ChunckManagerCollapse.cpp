#include "ChunckManager.h"
#include "VoxelWorld.h"
#include "Collapse/CollapseResolve.h"

static_assert(sizeof(FVoxelMaterial) == 1, "ApplyColumn ecrit un octet par voxel");

bool AChunckManager::ApplyPatchOp(TArray<FVoxelDataStructure>& Voxels, FIntVector ChunkCoord, int32 LOD, int32 ChunkSize, const FVoxelBrushOp& Op)
{
	const int32 Step = 1 << LOD, Sub = ChunkSize >> LOD;
	if (!Op.Patch.IsValid() || Voxels.Num() != Sub * Sub * Sub) { return false; }
	const FVoxelPatch& P = *Op.Patch;
	const FIntVector O = ChunkCoord * ChunkSize;
	if (P.Min.X > O.X + ChunkSize - 1 || P.Min.Y > O.Y + ChunkSize - 1 || P.Min.Z > O.Z + ChunkSize - 1 || P.Max.X < O.X || P.Max.Y < O.Y || P.Max.Z < O.Z) { return false; }
	bool bModified = false;
	const int32 Width = P.Width();
	for (int32 y = 0; y < Sub; ++y)
	{
		for (int32 x = 0; x < Sub; ++x)
		{
			const int32 WX = O.X + x * Step, WY = O.Y + y * Step;
			if (WX < P.Min.X || WY < P.Min.Y || WX > P.Max.X || WY > P.Max.Y) { continue; }
			// Seulement les voxels ecrits par la chute : sur le fil du jeu, relire toute la colonne coutait cinq fois plus.
			const int32 C = (WX - P.Min.X) + (WY - P.Min.Y) * Width;
			for (int32 r = P.First[C]; r < P.First[C + 1]; ++r)
			{
				const FVoxelRun& R = P.Runs[r];
				const int32 Lo = FMath::Max(0, FMath::DivideAndRoundUp(FMath::Max(0, R.Z - O.Z), Step)), Hi = R.Z + R.Count - 1 - O.Z < 0 ? -1 : FMath::Min(Sub - 1, (R.Z + R.Count - 1 - O.Z) / Step);
				for (int32 z = Lo; z <= Hi; ++z)
				{
					uint8& M = Voxels[x + y * Sub + z * Sub * Sub].Material.Id;
					if (M != R.Material) { M = R.Material; bModified = true; }
				}
			}
		}
	}
	return bModified;
}

int32 AChunckManager::CommitPatch(FVoxelBrushOp Op)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_CommitPatch);
	if (!HasAuthority() || !IsValid(VoxelWorld) || !Op.Patch.IsValid() || Op.Patch->IsEmpty()) { return INDEX_NONE; }
	Op.Type = EVoxelBrushType::Patch;
	Op.MaterialId = 1;                                  // pas 0 : ceux qui cherchent des trous n'en voient pas un
	const FIntVector Size = Op.Patch->Max - Op.Patch->Min;
	Op.CenterVoxel = Op.Patch->Min + Size / 2;
	Op.RadiusVoxels = FMath::CeilToInt(FMath::Sqrt((double)Size.X * Size.X + (double)Size.Y * Size.Y + (double)Size.Z * Size.Z) * 0.5) + 2;
	Op.PatchCheck = Op.Patch->Checksum();
	Op.Seq = NextBrushSeq++;
	ApplyBrushOpToWorld(Op);
	PublishBrushOpToNetJournal(Op);
	OnPatchCommitted.Broadcast(Op);
	return Op.Seq;
}

void AChunckManager::SnapshotForCollapse(const FIntVector& MinVox, const FIntVector& MaxVox, FCollapseWorld& Out) const
{
	Out.Terrain = TerrainConfig;
	Out.Plan = SettlementPlan;
	Out.Brushes = BrushIndex;                           // copie-sur-ecriture : cet instantane ne bougera plus
	Out.ChunkSize = ChunkSize;
	Out.VoxelCm = (int32)VoxelSize;
	Out.Edits.Reset();
	if (!IsValid(VoxelWorld)) { return; }
	const FIntVector A(FloorDivInt(MinVox.X, ChunkSize), FloorDivInt(MinVox.Y, ChunkSize), FloorDivInt(MinVox.Z, ChunkSize));
	const FIntVector B(FloorDivInt(MaxVox.X, ChunkSize), FloorDivInt(MaxVox.Y, ChunkSize), FloorDivInt(MaxVox.Z, ChunkSize));
	FScopeLock Lock(&VoxelWorld->ChunckMutex);
	for (const TPair<FIntVector, FChunkEditLayer>& P : VoxelWorld->EditLayers)
	{
		const FIntVector& C = P.Key;
		if (P.Value.Edits.Num() == 0 || C.X < A.X || C.Y < A.Y || C.Z < A.Z || C.X > B.X || C.Y > B.Y || C.Z > B.Z) { continue; }
		Out.Edits.Add(C, P.Value.Edits);
	}
}

bool AChunckManager::IsNextPatchReady()
{
	const FVoxelBrushOp* Next = PendingReplicatedOps.Find(NextSeqToApply);
	if (!Next || Next->Type != EVoxelBrushType::Patch || Next->Patch.IsValid()) { return true; }
	OnPatchNeeded.Broadcast(*Next);
	Next = PendingReplicatedOps.Find(NextSeqToApply);   // l'ecouteur a pu poser le contenu tout de suite
	return Next && Next->Patch.IsValid();
}

void AChunckManager::SetPendingPatch(int32 Seq, const TSharedPtr<const FVoxelPatch, ESPMode::ThreadSafe>& Patch)
{
	if (FVoxelBrushOp* Op = PendingReplicatedOps.Find(Seq)) { Op->Patch = Patch; }
}
