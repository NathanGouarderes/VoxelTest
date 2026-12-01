#include "../../Public/Structs/FVoxelBrushIndex.h"

namespace
{
    /** Division entiere vers -infini, en 64 bits (B > 0). Nom prefixe : build unity. */
    FORCEINLINE int64 BrushIdxFloorDiv64(int64 A, int64 B)
    {
        return (A >= 0) ? (A / B) : -((-A + B - 1) / B);
    }
}

int32 FVoxelBrushIndex::LevelForRadius(int64 Radius)
{
    // Diametre en voxels ; niveau = plus petit g tel que la cellule (32 << g) le contienne.
    const int64 Diameter = 2 * FMath::Max<int64>(Radius, 0) + 1;
    int32 Level = 0;
    while (Level < MaxGridLevels - 1 && ((int64)BaseCellVoxels << Level) < Diameter)
    {
        ++Level;
    }
    return Level;
}

bool FVoxelBrushIndex::BoxTouchesBox(const FVoxelBrushOp& Op, const int64 Min[3], const int64 Max[3])
{
    const int64 R = FMath::Max<int64>(Op.RadiusVoxels, 0);
    const int64 C[3] = { Op.CenterVoxel.X, Op.CenterVoxel.Y, Op.CenterVoxel.Z };
    for (int32 Axis = 0; Axis < 3; ++Axis)
    {
        if (C[Axis] + R < Min[Axis] || C[Axis] - R > Max[Axis])
        {
            return false;
        }
    }
    return true;
}

bool FVoxelBrushIndex::SphereTouchesBox(const FVoxelBrushOp& Op, const int64 Min[3], const int64 Max[3])
{
    const int64 R = FMath::Max<int64>(Op.RadiusVoxels, 0);
    const int64 C[3] = { Op.CenterVoxel.X, Op.CenterVoxel.Y, Op.CenterVoxel.Z };
    int64 D2 = 0;
    for (int32 Axis = 0; Axis < 3; ++Axis)
    {
        // Distance du centre a la boite sur cet axe (0 si le centre est dedans sur cet axe).
        const int64 D = (C[Axis] < Min[Axis]) ? (Min[Axis] - C[Axis]) : (C[Axis] > Max[Axis] ? C[Axis] - Max[Axis] : 0);
        D2 += D * D;
    }
    return D2 <= R * R;
}

bool FVoxelBrushIndex::Add(const FVoxelBrushOp& Op)
{
    bool bAlreadyKnown = false;
    KnownSeqs.Add(Op.Seq, &bAlreadyKnown);
    if (bAlreadyKnown)
    {
        return false;
    }

    const int32 Index = Ops.Add(Op);
    const int64 R = FMath::Max<int64>(Op.RadiusVoxels, 0);
    const int32 Level = LevelForRadius(R);
    const int64 CellSize = (int64)BaseCellVoxels << Level;
    const int64 C[3] = { Op.CenterVoxel.X, Op.CenterVoxel.Y, Op.CenterVoxel.Z };

    // Cellules couvertes par la boite du pinceau : au plus 2 par axe, puisque CellSize >= diametre.
    int64 Lo[3], Hi[3];
    for (int32 Axis = 0; Axis < 3; ++Axis)
    {
        Lo[Axis] = BrushIdxFloorDiv64(C[Axis] - R, CellSize);
        Hi[Axis] = BrushIdxFloorDiv64(C[Axis] + R, CellSize);
    }
    for (int64 Z = Lo[2]; Z <= Hi[2]; ++Z)
    {
        for (int64 Y = Lo[1]; Y <= Hi[1]; ++Y)
        {
            for (int64 X = Lo[0]; X <= Hi[0]; ++X)
            {
                const FVoxelBrushCellKey Key(Level, FIntVector((int32)X, (int32)Y, (int32)Z));
                Cells.FindOrAdd(Key).Add(Index);
            }
        }
    }
    LevelOps[Level].Add(Index);
    return true;
}

template<typename FVisit>
bool FVoxelBrushIndex::VisitCandidates(const int64 Min[3], const int64 Max[3], FVisit&& Visit) const
{
    for (int32 Level = 0; Level < MaxGridLevels; ++Level)
    {
        const TArray<int32>& OpsAtLevel = LevelOps[Level];
        if (OpsAtLevel.Num() == 0)
        {
            continue;
        }

        const int64 CellSize = (int64)BaseCellVoxels << Level;
        int64 Lo[3], Hi[3];
        double CellCount = 1.0;   // en double : une boite de la taille du monde deborderait un int64
        for (int32 Axis = 0; Axis < 3; ++Axis)
        {
            Lo[Axis] = BrushIdxFloorDiv64(Min[Axis], CellSize);
            Hi[Axis] = BrushIdxFloorDiv64(Max[Axis], CellSize);
            CellCount *= (double)(Hi[Axis] - Lo[Axis] + 1);
        }

        if (CellCount <= (double)OpsAtLevel.Num())
        {
            // Petite boite : on lit ses cellules.
            for (int64 Z = Lo[2]; Z <= Hi[2]; ++Z)
            {
                for (int64 Y = Lo[1]; Y <= Hi[1]; ++Y)
                {
                    for (int64 X = Lo[0]; X <= Hi[0]; ++X)
                    {
                        const FVoxelBrushCellKey Key(Level, FIntVector((int32)X, (int32)Y, (int32)Z));
                        if (const TArray<int32>* InCell = Cells.Find(Key))
                        {
                            for (const int32 Index : *InCell)
                            {
                                if (Visit(Index))
                                {
                                    return true;
                                }
                            }
                        }
                    }
                }
            }
        }
        else
        {
            // Enorme boite (ou peu de pinceaux a ce niveau) : on lit la liste du niveau.
            for (const int32 Index : OpsAtLevel)
            {
                if (Visit(Index))
                {
                    return true;
                }
            }
        }
    }
    return false;
}

void FVoxelBrushIndex::QueryBox(const int64 Min[3], const int64 Max[3], TArray<int32>& OutIndices) const
{
    OutIndices.Reset();
    VisitCandidates(Min, Max, [this, Min, Max, &OutIndices](int32 Index) -> bool
        {
            if (BoxTouchesBox(Ops[Index], Min, Max))
            {
                OutIndices.Add(Index);
            }
            return false;   // on veut tout
        });

    // Ordre d'application = Seq croissant. Un pinceau vu dans plusieurs cellules donne des doublons
    // CONSECUTIFS apres le tri (Seq unique par pinceau) : on les retire en une passe.
    OutIndices.Sort([this](int32 A, int32 B) { return Ops[A].Seq < Ops[B].Seq; });
    int32 Write = 0;
    for (int32 Read = 0; Read < OutIndices.Num(); ++Read)
    {
        if (Write == 0 || OutIndices[Read] != OutIndices[Write - 1])
        {
            OutIndices[Write++] = OutIndices[Read];
        }
    }
    OutIndices.SetNum(Write, EAllowShrinking::No);
}

bool FVoxelBrushIndex::AnyInBox(const int64 Min[3], const int64 Max[3], bool bAdditiveOnly) const
{
    return VisitCandidates(Min, Max, [this, Min, Max, bAdditiveOnly](int32 Index) -> bool
        {
            const FVoxelBrushOp& Op = Ops[Index];
            if (bAdditiveOnly && Op.MaterialId == 0)
            {
                return false;
            }
            return BoxTouchesBox(Op, Min, Max);
        });
}
