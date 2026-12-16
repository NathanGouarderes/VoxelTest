#include "../../Public/Structs/FDesiredSetBuilder.h"
#include "Async/ParallelFor.h"
#include "../../Public/ChunckManager.h"
#include "../../Public/Structs/FClipmapRings.h"

namespace
{
    /** Un pinceau qui AJOUTE de la matiere touche-t-il ce chunk LOD0 ? Nom prefixe : build unity. */
    bool DesiredChunkHasAdditiveBrush(const FDesiredRequest& Req, const FIntVector& Coord)
    {
        if (!Req.BrushIndex.IsValid() || Req.BrushIndex->Num() == 0)
        {
            return false;
        }
        const int64 Min[3] = { (int64)Coord.X * Req.ChunkSize, (int64)Coord.Y * Req.ChunkSize, (int64)Coord.Z * Req.ChunkSize };
        const int64 Max[3] = { Min[0] + Req.ChunkSize - 1, Min[1] + Req.ChunkSize - 1, Min[2] + Req.ChunkSize - 1 };
        return Req.BrushIndex->AnyInBox(Min, Max, true);
    }

    /** Un pinceau QUELCONQUE touche-t-il la boite PADDEE du chunk (echantillons -1..CS, ceux du mesher) ?
     *  Un cratere qui s'arrete juste au-dessus du chunk expose sa face du haut : il faut le garder. */
    bool DesiredChunkHasAnyBrushPadded(const FDesiredRequest& Req, const FIntVector& Coord)
    {
        if (!Req.BrushIndex.IsValid() || Req.BrushIndex->Num() == 0)
        {
            return false;
        }
        const int64 Min[3] = { (int64)Coord.X * Req.ChunkSize - 1, (int64)Coord.Y * Req.ChunkSize - 1, (int64)Coord.Z * Req.ChunkSize - 1 };
        const int64 Max[3] = { Min[0] + Req.ChunkSize + 1, Min[1] + Req.ChunkSize + 1, Min[2] + Req.ChunkSize + 1 };
        return Req.BrushIndex->AnyInBox(Min, Max, false);
    }

    const FIntVector GDesiredNeighbors6[6] = { {-1,0,0},{1,0,0},{0,-1,0},{0,1,0},{0,0,-1},{0,0,1} };
}


void FDesiredSetBuilder::Compute(const FDesiredRequest& Req, FDesiredResult& Out)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_DesiredCompute);
    const double Start = FPlatformTime::Seconds();

    Generator.SetConfig(Req.Config);
    Out.bValid = Generator.IsReady();
    if (!Out.bValid) return;   // JAMAIS d'ensemble vide applique : il dechargerait tout le monde
    Out.ConfigKey = Req.Config.Get();

    // Zones changees : les bornes des colonnes touchees sont fausses -> on les oublie (recalcul a la demande).
    // Colonne = echantillons -1 .. CS du chunk, en voxels.
    if (Req.PurgeColumnRects.Num() > 0)
    {
        const double CS = (double)Req.ChunkSize;
        for (auto It = ColumnCache.CreateIterator(); It; ++It)
        {
            const FIntPoint& C = It.Key();
            const double MinX = C.X * CS - 1.0, MinY = C.Y * CS - 1.0, MaxX = C.X * CS + CS, MaxY = C.Y * CS + CS;
            for (const FTerrainZoneRect& R : Req.PurgeColumnRects)
            {
                if (R.Intersects(MinX, MinY, MaxX, MaxY))
                {
                    It.RemoveCurrent();
                    break;
                }
            }
        }
    }

    const int32 HR = FMath::Max(0, Req.HR);
    const int32 VR = FMath::Max(0, Req.VR);
    const int32 HRSq = HR * HR;
    const int32 ClipSide = 2 * FMath::Max(Req.ClipRadius, 1);

    // 0) Zone voulue par joueur. Deux formes :
    //    - classique : disque de rayon HR, Z dans [Centre-VR, Centre+VR], LOD selon la distance ;
    //    - clipmap   : EXACTEMENT la boite du niveau 0 (meme fonction que la clipmap -> meme boite),
    //                  tout en LOD0. Le bord de cette boite est le bord interieur de l'anneau 1.
    struct FPlayerZone
    {
        FIntVector Center = FIntVector::ZeroValue;
        FVector    Pos = FVector::ZeroVector;
        FIntPoint  Min = FIntPoint::ZeroValue;   // colonnes, bornes incluses
        FIntPoint  Max = FIntPoint::ZeroValue;
        int32      ZMin = 0;
        int32      ZMax = 0;
        bool       bDisc = true;
    };
    TArray<FPlayerZone> Zones;
    Zones.Reserve(Req.Players.Num());
    for (const FDesiredPlayer& P : Req.Players)
    {
        FPlayerZone Z;
        Z.Center = P.Center;
        Z.Pos = P.Pos;
        if (Req.bClipmapBox0)
        {
            const FIntVector OL = FClipmapRings::ComputeLevelOrigin(P.Center, 0, Req.ClipRadius);
            Z.Min = FIntPoint(OL.X, OL.Y);
            Z.Max = FIntPoint(OL.X + ClipSide - 1, OL.Y + ClipSide - 1);
            Z.ZMin = OL.Z;
            Z.ZMax = OL.Z + ClipSide - 1;
            Z.bDisc = false;
        }
        else
        {
            Z.Min = FIntPoint(P.Center.X - HR, P.Center.Y - HR);
            Z.Max = FIntPoint(P.Center.X + HR, P.Center.Y + HR);
            Z.ZMin = P.Center.Z - VR;
            Z.ZMax = P.Center.Z + VR;
            Z.bDisc = true;
        }
        Zones.Add(Z);
    }

    auto InZone = [HRSq](const FPlayerZone& Z, int32 X, int32 Y) -> bool
        {
            if (!Z.bDisc) return true;   // boite : toute la plage XY est voulue
            const int32 dx = X - Z.Center.X;
            const int32 dy = Y - Z.Center.Y;
            return dx * dx + dy * dy <= HRSq;   // disque horizontal
        };

    // 1) Colonnes manquantes.
    TSet<FIntPoint> MissingSet;
    for (const FPlayerZone& Z : Zones)
        for (int32 X = Z.Min.X; X <= Z.Max.X; ++X)
            for (int32 Y = Z.Min.Y; Y <= Z.Max.Y; ++Y)
            {
                if (!InZone(Z, X, Y)) continue;
                const FIntPoint Column(X, Y);
                if (!ColumnCache.Contains(Column)) MissingSet.Add(Column);
            }
    TArray<FIntPoint> Missing = MissingSet.Array();

    // 2) Calcule-les en parallele. Chaque iteration ecrit dans SA case : aucune ecriture partagee.
    TArray<FColumnBounds> Computed;
    Computed.SetNum(Missing.Num());
    ParallelFor(Missing.Num(), [&](int32 i)
        {
            Computed[i] = AChunckManager::ComputeColumnBounds(Generator, Missing[i], Req.ChunkSize);
        });

    // 3) Range les resultats dans le cache (sequentiel de nouveau).
    for (int32 i = 0; i < Missing.Num(); ++i)
    {
        ColumnCache.Add(Missing[i], Computed[i]);
        Out.NewColumns.Add(TPair<FIntPoint, FColumnBounds>(Missing[i], Computed[i]));
    }

    // 3b) Retrait de la roche PROUVEE pleine (mode boite LOD0 seulement).
    //     Un chunk n'a aucune face si TOUS ses echantillons, padding du mesher compris, sont pleins.
    //     Plein = sous la surface (z < H) ET hors grotte (CaveNoiseAt <= seuil). Deux preuves :
    //       - hauteur : (CZ + 1) * CS < MinH (meme critere que la clipmap, etape 6, Step = 1) ;
    //       - grotte  : FTerrainGenerator::IsBoxCaveFree sur la boite paddee (borne GARANTIE du bruit).
    //     La v5 ne faisait que la premiere : les grottes sous la surface disparaissaient.
    //     On garde aussi le chunk si lui ou un voisin porte une edition, ou si un pinceau touche sa boite paddee.
    const bool  bCullSolid = Req.bClipmapBox0 && Req.bBox0CullSolid;
    TSet<FIntVector> EditedNear;
    if (bCullSolid)
    {
        EditedNear.Reserve(Req.Edited.Num() * 7);
        for (const FIntVector& E : Req.Edited)
        {
            EditedNear.Add(E);
            for (const FIntVector& D : GDesiredNeighbors6)
            {
                EditedNear.Add(E + D);
            }
        }
    }

    // Cache des preuves de grotte : purge des chunks sortis de toutes les boites (sinon il grossit sans fin).
    if (bCullSolid && Box0CaveFree.Num() > 4 * ClipSide * ClipSide * ClipSide * FMath::Max(1, Zones.Num()))
    {
        for (auto It = Box0CaveFree.CreateIterator(); It; ++It)
        {
            const FIntVector& K = It.Key();
            bool bInside = false;
            for (const FPlayerZone& Z : Zones)
            {
                if (K.X >= Z.Min.X && K.X <= Z.Max.X && K.Y >= Z.Min.Y && K.Y <= Z.Max.Y && K.Z >= Z.ZMin && K.Z <= Z.ZMax)
                {
                    bInside = true;
                    break;
                }
            }
            if (!bInside)
            {
                It.RemoveCurrent();
            }
        }
    }
    TArray<FIntVector> CavePending;   // pleins par la hauteur, preuve de grotte pas encore calculee
    TSet<FIntVector>   CavePendingSet;

    // 4) Ensemble desire.
    for (const FPlayerZone& Z : Zones)
    {
        for (int32 X = Z.Min.X; X <= Z.Max.X; ++X)
            for (int32 Y = Z.Min.Y; Y <= Z.Max.Y; ++Y)
            {
                if (!InZone(Z, X, Y)) continue;

                const FIntPoint Column(X, Y);
                FColumnBounds Bounds;
                if (const FColumnBounds* Found = ColumnCache.Find(Column))
                {
                    Bounds = *Found;
                }
                else
                {
                    Bounds = AChunckManager::ComputeColumnBounds(Generator, Column, Req.ChunkSize);
                    ColumnCache.Add(Column, Bounds);
                    Out.NewColumns.Add(TPair<FIntPoint, FColumnBounds>(Column, Bounds));
                }

                for (int32 CZ = Z.ZMin; CZ <= Z.ZMax; ++CZ)
                {
                    const FIntVector Coord(X, Y, CZ);
                    if (Coord.Z * Req.ChunkSize >= Req.MaxSurfaceVoxel) continue;          // IsChunkGuaranteedEmpty

                    // Au-dessus de la surface : de l'air, sauf edition, ou pinceau qui AJOUTE de la matiere
                    // (creuser de l'air ne change rien : inutile de generer ces chunks).

                    // Un batiment (tour, toit, cave) traverse-t-il ce chunk ? Calcule seulement si un test en a besoin.
                    auto HasBuilding = [&Req, &Coord]()
                    {
                        if (!Req.SettlementPlan.IsValid()) return false;
                        const FIntVector CMin = Coord * Req.ChunkSize;
                        return Req.SettlementPlan->IntersectsBox(CMin, CMin + FIntVector(Req.ChunkSize - 1));
                    };

                    if (!Req.Edited.Contains(Coord) && (float)(Coord.Z * Req.ChunkSize) >= Bounds.MaxH
                        && !DesiredChunkHasAdditiveBrush(Req, Coord) && !HasBuilding())
                    {
                        ++Out.CulledAir;
                        continue;
                    }

                    // Roche prouvee pleine (voir 3b). Tests du moins cher au plus cher.
                    // La decision ne depend PAS du joueur : deux zones qui se chevauchent decident pareil.
                    if (bCullSolid
                        && (double)(((int64)CZ + 1) * Req.ChunkSize) < (double)Bounds.MinH
                        && !EditedNear.Contains(Coord)
                        && !DesiredChunkHasAnyBrushPadded(Req, Coord)
                        && !HasBuilding())   // meme regle que IsChunkGuaranteedSolid : un batiment enterre n'est pas de la roche
                    {
                        if (const bool* bFree = Box0CaveFree.Find(Coord))
                        {
                            if (*bFree)
                            {
                                ++Out.CulledSolid;
                                continue;
                            }
                            ++Out.KeptCave;   // grotte possible : garde (tombe dans l'ajout ci-dessous)
                        }
                        else
                        {
                            // Preuve a calculer : en parallele apres la boucle.
                            bool bAlready = false;
                            CavePendingSet.Add(Coord, &bAlready);
                            if (!bAlready)
                            {
                                CavePending.Add(Coord);
                            }
                            continue;
                        }
                    }

                    const int32 LOD = Req.bClipmapBox0
                        ? 0
                        : AChunckManager::ComputeLODForChunk(Coord, Z.Pos, Req.ChunkSize,
                            Req.VoxelSize, Req.LODDistances, Req.MaxLOD);
                    if (int32* Cur = Out.Desired.Find(Coord)) *Cur = FMath::Min(*Cur, LOD);
                    else Out.Desired.Add(Coord, LOD);
                }
            }
    }

    // 4b) Preuves de grotte manquantes, en parallele (chaque iteration ecrit dans SA case).
    if (CavePending.Num() > 0)
    {
        TArray<uint8> Free;
        Free.SetNumZeroed(CavePending.Num());
        const int32 CS = Req.ChunkSize;
        ParallelFor(CavePending.Num(), [&](int32 i)
            {
                const FIntVector& C = CavePending[i];
                // Boite PADDEE : echantillons -1 .. CS du mesher, en voxels LOD0.
                const double Mn[3] = { (double)((int64)C.X * CS - 1), (double)((int64)C.Y * CS - 1), (double)((int64)C.Z * CS - 1) };
                const double Mx[3] = { (double)((int64)C.X * CS + CS), (double)((int64)C.Y * CS + CS), (double)((int64)C.Z * CS + CS) };
                Free[i] = Generator.IsBoxCaveFree(Mn, Mx) ? 1 : 0;
            });
        Out.CaveTests = CavePending.Num();
        for (int32 i = 0; i < CavePending.Num(); ++i)
        {
            const FIntVector& C = CavePending[i];
            Box0CaveFree.Add(C, Free[i] != 0);
            if (Free[i])
            {
                ++Out.CulledSolid;
            }
            else
            {
                ++Out.KeptCave;
                if (!Out.Desired.Contains(C))
                {
                    Out.Desired.Add(C, 0);   // mode boite : tout en LOD0
                }
            }
        }
    }

    // Tri par distance : le game thread spawnera dans cet ordre, sans trier lui-meme.
    Out.Desired.GenerateKeyArray(Out.SortedCoords);
    const FIntVector C = Req.SortCenter;
    Out.SortedCoords.Sort([C](const FIntVector& A, const FIntVector& B)
        {
            const FIntVector DA = A - C;
            const FIntVector DB = B - C;
            return (DA.X * DA.X + DA.Y * DA.Y + DA.Z * DA.Z) < (DB.X * DB.X + DB.Y * DB.Y + DB.Z * DB.Z);
        });

    Out.ColumnCacheSize = ColumnCache.Num();
    Out.ComputeMs = (FPlatformTime::Seconds() - Start) * 1000.0;
}
