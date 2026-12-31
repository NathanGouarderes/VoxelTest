#include "../../Public/Structs/FClipmapChunkGen.h"
#include "Collapse/VoxelCollapse.h"
#include "../../Public/ChunckManager.h"   // AChunckManager::GenerateGreedyMeshVolume (statique)

namespace
{
    /** Division entiere vers -infini, en 64 bits (B > 0). Nom prefixe : build unity. */
    FORCEINLINE int64 ClipGenFloorDiv64(int64 A, int64 B)
    {
        return (A >= 0) ? (A / B) : -((-A + B - 1) / B);
    }

    /** Division entiere vers +infini, en 64 bits (B > 0). */
    FORCEINLINE int64 ClipGenCeilDiv64(int64 A, int64 B)
    {
        return -ClipGenFloorDiv64(-A, B);
    }
}

bool FClipmapChunkGen::BrushOverlapsChunk(const FVoxelBrushOp& Op, const FClipChunkKey& Key, int32 ChunkSize)
{
    const int64 Step = (int64)1 << Key.Level;
    const int64 R = Op.RadiusVoxels;
    const int64 C[3] = { Op.CenterVoxel.X, Op.CenterVoxel.Y, Op.CenterVoxel.Z };
    const int64 K[3] = { Key.Coord.X, Key.Coord.Y, Key.Coord.Z };

    for (int32 Axis = 0; Axis < 3; ++Axis)
    {
        const int64 Min = (K[Axis] * ChunkSize - 1) * Step;           // echantillon de bordure -1
        const int64 Max = (K[Axis] * ChunkSize + ChunkSize) * Step;   // echantillon de bordure ChunkSize
        if (C[Axis] + R < Min || C[Axis] - R > Max)
        {
            return false;
        }
    }
    return true;
}

void FClipmapChunkGen::Run(const FClipmapChunkJob& Job, FTerrainGenerator& Generator, FClipmapChunkResult& Out)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_ClipmapChunkGen);

    Out.Key = Job.Key;
    Out.Version = Job.Version;
    Out.GenSlot = Job.GenSlot;
    Out.SealMask = Job.SealMask;

    Generator.SetConfig(Job.Config);   // gratuit si la config n'a pas change
    if (!Generator.IsReady())
    {
        Out.bValid = false;
        return;
    }

    const double T0 = FPlatformTime::Seconds();

    const int32 CS = Job.ChunkSize;
    const int32 PS = CS + 2;                       // volume padde : indices -1..CS -> 0..CS+1
    const int32 Level = Job.Key.Level;
    const int64 Step = (int64)1 << Level;
    const int64 O[3] = {
        (int64)Job.Key.Coord.X * CS * Step,        // premier voxel LOD0 du chunk, par axe
        (int64)Job.Key.Coord.Y * CS * Step,
        (int64)Job.Key.Coord.Z * CS * Step };
    const int32 MatLOD = FMath::Min(Level, 3);     // domaine deja valide de MaterialIdAt

    TArray<FVoxelDataStructure> Pad;
    Pad.SetNumZeroed(PS * PS * PS);

    // 0) Rues des villes (option D, phase 3) : surface imposee par colonne, bordure comprise (PS x PS colonnes
    //    a partir de O - Step), comme dans ChunckGenWorker. 0 = pas de rue : la surface de la zone s'applique.
    TArray<uint8> StreetSurf;
    if (Job.SettlementPlan.IsValid() && Level <= FClipmapChunkJob::MaxSettlementLevel)
    {
        const int64 SX = O[0] - Step, SY = O[1] - Step;
        if (SX >= (int64)MIN_int32 && SY >= (int64)MIN_int32 && SX + (PS - 1) * Step <= (int64)MAX_int32 && SY + (PS - 1) * Step <= (int64)MAX_int32)
        {
            StreetSurf.SetNumZeroed(PS * PS);
            Job.SettlementPlan->FillStreetSurfaces((int32)SX, (int32)SY, (int32)Step, PS, StreetSurf.GetData());
        }
    }

    // 1) Remplissage, bordure comprise, aux MEMES points que les bornes du builder (x * 2^L).
    //    Meme regle que ChunckGenWorker : colonne entierement sous le bas du volume = air.
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_ClipmapChunkFill);
        const int64 BottomZ = O[2] - Step;         // echantillon z = -1
        for (int32 y = -1; y <= CS; ++y)
        {
            for (int32 x = -1; x <= CS; ++x)
            {
                const int64 gx = O[0] + x * Step;
                const int64 gy = O[1] + y * Step;
                uint8 Surface = 0;   // materiau impose par une zone (chemin...), comme dans ChunckGenWorker
                const float Height = Generator.ComputeHeightAndSurface((float)gx, (float)gy, Surface);
                if (StreetSurf.Num() > 0 && StreetSurf[(x + 1) + (y + 1) * PS] != 0)
                {
                    Surface = StreetSurf[(x + 1) + (y + 1) * PS];   // la rue passe devant la zone, comme dans le worker
                }
                if (Height <= (float)BottomZ)
                {
                    continue;
                }
                const FTerrainColumnGeology Geology = Generator.ComputeColumnGeology((float)gx, (float)gy);
                for (int32 z = -1; z <= CS; ++z)
                {
                    const int64 gz = O[2] + z * Step;
                    const int32 Index = (x + 1) + (y + 1) * PS + (z + 1) * PS * PS;
                    Pad[Index].Material.Id = Generator.MaterialIdAt(Geology, Height,
                        (int32)gx, (int32)gy, (int32)gz, MatLOD, Surface);
                }
            }
        }
    }

    // 1b) Batiments, APRES le terrain et AVANT les pinceaux : meme ordre que ChunckGenWorker.
    //     Volume padde : l'echantillon d'indice 0 est a O - Step. LOD = niveau : volumes pleins simplifies.
    if (Job.SettlementPlan.IsValid() && Level <= FClipmapChunkJob::MaxSettlementLevel)
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_ClipmapChunkSettlement);
        const int64 PMin[3] = { O[0] - Step, O[1] - Step, O[2] - Step };
        const int64 PMax[3] = { PMin[0] + (PS - 1) * Step, PMin[1] + (PS - 1) * Step, PMin[2] + (PS - 1) * Step };
        bool bInRange = true;
        for (int32 Axis = 0; Axis < 3; ++Axis)
        {
            bInRange &= PMin[Axis] >= (int64)MIN_int32 && PMax[Axis] <= (int64)MAX_int32;
        }
        if (bInRange)
        {
            Job.SettlementPlan->ApplyToVolume(Pad, PS, FIntVector((int32)PMin[0], (int32)PMin[1], (int32)PMin[2]), (int32)Step, Level);
        }
    }

    // 2) Pinceaux, dans l'ordre des Seq (le dernier gagne), bordure comprise.
    //    MEME test entier que ApplyBrushOp : dx2 + dy2 + dz2 <= R2.
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_ClipmapChunkBrush);
        for (const FVoxelBrushOp& Op : Job.BrushOps)
        {
            if (Op.Type == EVoxelBrushType::Patch)
            {
                for (int32 i = 0; Op.Patch.IsValid() && i < PS * PS; ++i)   // [Effondrement] une colonne a la fois
                {
                    Op.Patch->ApplyColumn((int32)(O[0] + (i % PS - 1) * Step), (int32)(O[1] + (i / PS - 1) * Step), (int32)(O[2] - Step),
                        (int32)Step, PS, &Pad[i].Material.Id, PS * PS * (int32)sizeof(FVoxelDataStructure));
                }
                continue;
            }
            const int64 R = Op.RadiusVoxels;
            const int64 R2 = R * R;
            const int64 C[3] = { Op.CenterVoxel.X, Op.CenterVoxel.Y, Op.CenterVoxel.Z };

            int32 IMin[3], IMax[3];
            bool bEmpty = false;
            for (int32 Axis = 0; Axis < 3; ++Axis)
            {
                // Indices i tels que O + i*Step soit dans [C-R, C+R], bornes a [-1, CS].
                IMin[Axis] = (int32)FMath::Clamp(ClipGenCeilDiv64(C[Axis] - R - O[Axis], Step), (int64)-1, (int64)CS);
                IMax[Axis] = (int32)FMath::Clamp(ClipGenFloorDiv64(C[Axis] + R - O[Axis], Step), (int64)-1, (int64)CS);
                bEmpty |= (IMin[Axis] > IMax[Axis]);
            }
            if (bEmpty)
            {
                continue;
            }

            for (int32 z = IMin[2]; z <= IMax[2]; ++z)
            {
                const int64 dz = O[2] + z * Step - C[2];
                for (int32 y = IMin[1]; y <= IMax[1]; ++y)
                {
                    const int64 dy = O[1] + y * Step - C[1];
                    for (int32 x = IMin[0]; x <= IMax[0]; ++x)
                    {
                        const int64 dx = O[0] + x * Step - C[0];
                        if (dx * dx + dy * dy + dz * dz > R2)
                        {
                            continue;
                        }
                        Pad[(x + 1) + (y + 1) * PS + (z + 1) * PS * PS].Material.Id = Op.MaterialId;
                    }
                }
            }
        }
    }

    // 2b) Jointures. Sur chaque face a fermer, la bordure devient de l'air : le mesher
    //     (Solid = Id > 0) emet alors une face sur chaque voxel plein du bord. Ce mur bouche
    //     la fissure avec le niveau voisin, quelle que soit la hauteur de son terrain.
    //     Applique APRES les pinceaux : un pinceau ne peut pas reboucher la bordure.
    if (Job.SealMask != 0)
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_ClipmapChunkSeal);
        for (int32 Face = 0; Face < 6; ++Face)
        {
            if ((Job.SealMask & (1 << Face)) == 0)
            {
                continue;
            }
            const FIntVector& Dir = AChunckManager::Dirs[Face];
            const int32 Axis = (Dir.X != 0) ? 0 : (Dir.Y != 0) ? 1 : 2;
            const int32 Sign = (Axis == 0) ? Dir.X : (Axis == 1) ? Dir.Y : Dir.Z;
            const int32 A1 = (Axis + 1) % 3;
            const int32 A2 = (Axis + 2) % 3;

            int32 I[3];                                    // indices PADDES (0..PS-1)
            I[Axis] = (Sign < 0) ? 0 : (PS - 1);           // echantillon -1 ou CS
            for (I[A2] = 0; I[A2] < PS; ++I[A2])
            {
                for (I[A1] = 0; I[A1] < PS; ++I[A1])
                {
                    Pad[I[0] + I[1] * PS + I[2] * PS * PS].Material.Id = 0;
                }
            }
        }
    }

    const double T1 = FPlatformTime::Seconds();

    // 3) Maillage : le mesher des clusters. Le volume est DEJA au pas du niveau -> EVS = VoxelSize * 2^L.
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_ClipmapChunkMesh);
        if (Job.bPackedQuads)
        {
            // Niveau regroupe : quads compresses, en voxels du chunk. Le bloc appliquera EVS et decalage.
            AChunckManager::GenerateGreedyQuadsPacked(Pad, CS, CS, CS, Out.PackedQuads);
            Out.QuadCount = Out.PackedQuads.Num();
            Out.Mesh.bIsEmpty = (Out.QuadCount == 0);
        }
        else
        {
            const TArray<uint8> NoMask;   // vide : aucune frontiere fictive
            AChunckManager::GenerateGreedyMeshVolume(Out.Mesh, Pad, NoMask, CS, CS, CS,
                Job.VoxelSizeCm * (float)Step, FVector3f::ZeroVector, &Out.QuadCount);
        }
        Out.bPackedQuads = Job.bPackedQuads;
        Out.Mesh.ChunckCoord = Job.Key.Coord;
    }

    const double T2 = FPlatformTime::Seconds();
    Out.GenMs = (T1 - T0) * 1000.0;
    Out.MeshMs = (T2 - T1) * 1000.0;
    Out.bValid = true;
}
