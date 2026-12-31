#include "Collapse/VoxelCollapse.h"
#include "Collapse/CollapseReference.h"
#include "Collapse/CollapseMine.h"
#include "HAL/IConsoleManager.h"
#include "Misc/Crc.h"

static TAutoConsoleVariable<int32> CVarCollapseImpl(TEXT("Voxel.Collapse.Impl"), 0,
	TEXT("Effondrement : 0 = version de reference, 1 = la tienne (FCollapseMine)."), ECVF_Default);

int32 FCollapseRules::ResistanceM(uint8 Material) const
{
	switch (Material)
	{
	case 0: return 0;
	case 1: case 3: return EarthM;      // herbe, terre, torchis
	case 2: return RubbleM;             // gravier, gravats
	case 7: return WoodM;
	default: return StoneM;             // pierre, tuile, ardoise, calcaire (9 = aussi le chaume : meme numero)
	}
}

uint8 FCollapseRules::RubbleOf(uint8 Material)
{
	switch (Material)
	{
	case 0: return 0;
	case 1: case 3: return 3;
	case 7: return 7;
	default: return 2;
	}
}

void FCollapseGrid::Init(const FIntVector& InMin, const FIntVector& InSize, int32 InCellVox, int32 InVoxelCm)
{
	MinVoxel = InMin;
	Size = InSize;
	CellVox = FMath::Max(1, InCellVox);
	VoxelCm = FMath::Max(1, InVoxelCm);
	Closed.Reset();
	Mat.Reset();
	Mat.SetNumZeroed((int32)Num());
}

bool FVoxelPatch::Find(int32 X, int32 Y, int32 Z, uint8& OutMaterial) const
{
	if (X < Min.X || Y < Min.Y || Z < Min.Z || X > Max.X || Y > Max.Y || Z > Max.Z || First.Num() == 0) { return false; }
	const int32 C = (X - Min.X) + (Y - Min.Y) * Width();
	for (int32 i = First[C]; i < First[C + 1]; ++i)
	{
		if (Z >= Runs[i].Z && Z < Runs[i].Z + Runs[i].Count) { OutMaterial = Runs[i].Material; return true; }
	}
	return false;
}

void FVoxelPatch::ApplyColumn(int32 X, int32 Y, int32 ZMin, int32 Step, int32 Count, uint8* Mats, int32 Stride) const
{
	if (X < Min.X || Y < Min.Y || X > Max.X || Y > Max.Y || First.Num() == 0 || Step <= 0) { return; }
	const int32 C = (X - Min.X) + (Y - Min.Y) * Width();
	for (int32 i = First[C]; i < First[C + 1]; ++i)
	{
		const FVoxelRun& R = Runs[i];
		// Premier echantillon >= R.Z, dernier < R.Z + R.Count.
		const int64 Lo = (int64)R.Z - ZMin, Hi = Lo + R.Count - 1;
		if (Hi < 0) { continue; }
		const int64 K0 = Lo <= 0 ? 0 : (Lo + Step - 1) / Step;
		const int64 K1 = FMath::Min<int64>(Hi / Step, Count - 1);
		for (int64 K = K0; K <= K1; ++K) { Mats[K * Stride] = R.Material; }
	}
}

uint32 FVoxelPatch::Checksum() const
{
	uint32 Crc = FCrc::MemCrc32(&Min, sizeof(Min));
	Crc = FCrc::MemCrc32(&Max, sizeof(Max), Crc);
	Crc = FCrc::MemCrc32(First.GetData(), First.Num() * sizeof(int32), Crc);
	for (const FVoxelRun& R : Runs)
	{
		const int32 V[3] = { R.Z, R.Count, R.Material };     // champ par champ : jamais les octets de bourrage
		Crc = FCrc::MemCrc32(V, sizeof(V), Crc);
	}
	return Crc;
}

int32 FVoxelPatch::CountSolid() const
{
	int32 N = 0;
	for (const FVoxelRun& R : Runs) { if (R.Material != 0) { N += R.Count; } }
	return N;
}

void FVoxelPatch::Build(const FIntVector& InMin, const FIntVector& InMax, const TArray<TPair<int32, FVoxelRun>>& Sorted)
{
	Min = InMin;
	Max = InMax;
	const int32 Columns = Width() * (Max.Y - Min.Y + 1);
	First.Reset();
	First.SetNumZeroed(Columns + 1);
	Runs.Reset(Sorted.Num());
	for (const TPair<int32, FVoxelRun>& P : Sorted) { ++First[P.Key + 1]; Runs.Add(P.Value); }
	for (int32 i = 0; i < Columns; ++i) { First[i + 1] += First[i]; }
}

void FVoxelPatch::Serialize(FArchive& Ar)
{
	Ar << Min << Max;
	int32 N = Runs.Num();
	Ar << N;
	const int64 Columns = (int64)(Max.X - Min.X + 1) * (Max.Y - Min.Y + 1);
	if (Ar.IsLoading())
	{
		// Un fichier ou un paquet abime ne doit jamais faire reserver des gigaoctets.
		if (N < 0 || Columns < 0 || Columns > 16 * 1024 * 1024 || (int64)N * 7 > Ar.TotalSize() - Ar.Tell()) { Ar.SetError(); return; }
		First.SetNumZeroed((int32)Columns + 1);
		Runs.SetNum(N);
	}
	int32 At = 0;
	for (int32 C = 0; C < (int32)Columns && !Ar.IsError(); ++C)
	{
		uint16 K = Ar.IsLoading() ? 0 : (uint16)(First[C + 1] - First[C]);
		Ar << K;
		if (Ar.IsLoading() && At + K > N) { Ar.SetError(); return; }
		for (int32 i = 0; i < K; ++i, ++At)
		{
			FVoxelRun& R = Runs[At];
			uint16 Count = (uint16)FMath::Min(R.Count, 65535);
			Ar << R.Z << Count << R.Material;
			R.Count = Count;
		}
		if (Ar.IsLoading()) { First[C + 1] = At; }
	}
}

const IVoxelCollapse& VoxelCollapse::Reference() { static FCollapseReference I; return I; }
const IVoxelCollapse& VoxelCollapse::Mine() { static FCollapseMine I; return I; }
const IVoxelCollapse& VoxelCollapse::Current() { return CVarCollapseImpl.GetValueOnAnyThread() == 1 ? Mine() : Reference(); }
