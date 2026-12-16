#include "../../Public/Structs/FClipmapDesiredBuilder.h"
#include "Async/ParallelFor.h"
#include "../../Public/Structs/FClipmapChunkGen.h"   // FClipmapChunkJob::MaxSettlementLevel

namespace
{
    const FIntVector GClipNeighbors6[6] = { {-1,0,0},{1,0,0},{0,-1,0},{0,1,0},{0,0,-1},{0,0,1} };

    /** Boite COMPLETE du niveau (trou compris) : utilisee pour le niveau le plus fin a grande vitesse. */
    void ClipGetChunksInFullBox(int32 Level, const FIntVector& PlayerChunk0, int32 Radius, TArray<FIntVector>& Out)
    {
        const int32 Side = 2 * Radius;
        const FIntVector OL = FClipmapRings::ComputeLevelOrigin(PlayerChunk0, Level, Radius);
        Out.Reset();
        Out.Reserve(Side * Side * Side);
        for (int32 Z = OL.Z; Z < OL.Z + Side; ++Z)
            for (int32 Y = OL.Y; Y < OL.Y + Side; ++Y)
                for (int32 X = OL.X; X < OL.X + Side; ++X)
                {
                    Out.Emplace(X, Y, Z);
                }
    }

    /** Un pinceau touche-t-il la boite PADDEE du chunk C du niveau L (echantillons -1..CS, comme les jobs) ?
     *  bAdditiveOnly : seulement les pinceaux qui AJOUTENT de la matiere. */
    bool ClipLevelChunkHasBrush(const FClipmapDesiredRequest& Req, int32 Level, const FIntVector& C, bool bAdditiveOnly)
    {
        if (!Req.BrushIndex.IsValid() || Req.BrushIndex->Num() == 0)
        {
            return false;
        }
        const int64 Step = (int64)1 << Level;
        const int64 CS = Req.ChunkSize;
        const int64 K[3] = { C.X, C.Y, C.Z };
        int64 Min[3], Max[3];
        for (int32 Axis = 0; Axis < 3; ++Axis)
        {
            Min[Axis] = (K[Axis] * CS - 1) * Step;
            Max[Axis] = (K[Axis] * CS + CS) * Step;
        }
        return Req.BrushIndex->AnyInBox(Min, Max, bAdditiveOnly);
    }

    /** Un batiment touche-t-il la boite PADDEE du chunk C du niveau L ? (meme boite que le job) */
    bool ClipLevelChunkHasBuilding(const FClipmapDesiredRequest& Req, int32 Level, const FIntVector& C)
    {
        if (!Req.SettlementPlan.IsValid() || Level > FClipmapChunkJob::MaxSettlementLevel)
        {
            return false;
        }
        const int64 Step = (int64)1 << Level;
        const int64 CS = Req.ChunkSize;
        const int64 K[3] = { C.X, C.Y, C.Z };
        int64 Min[3], Max[3];
        for (int32 Axis = 0; Axis < 3; ++Axis)
        {
            Min[Axis] = (K[Axis] * CS - 1) * Step;
            Max[Axis] = (K[Axis] * CS + CS) * Step;
            if (Min[Axis] < (int64)MIN_int32 || Max[Axis] > (int64)MAX_int32)
            {
                return false;
            }
        }
        return Req.SettlementPlan->IntersectsBox(FIntVector((int32)Min[0], (int32)Min[1], (int32)Min[2]),
            FIntVector((int32)Max[0], (int32)Max[1], (int32)Max[2]));
    }
}

FColumnBounds FClipmapDesiredBuilder::ComputeLevelColumnBounds(const FTerrainGenerator& Gen, int32 Level,
    const FIntPoint& Column, int32 ChunkSize)
{
    const int64 Step = (int64)1 << Level;
    const int64 OX = (int64)Column.X * ChunkSize * Step;   // premier voxel LOD0 de la colonne
    const int64 OY = (int64)Column.Y * ChunkSize * Step;

    FColumnBounds Bounds;
    Bounds.MinH = TNumericLimits<float>::Max();
    Bounds.MaxH = TNumericLimits<float>::Lowest();

    // -1 et ChunkSize : la bordure, lue au MEME pas que l'interieur.
    for (int32 y = -1; y <= ChunkSize; ++y)
    {
        for (int32 x = -1; x <= ChunkSize; ++x)
        {
            const float H = Gen.ComputeHeight((float)(OX + x * Step), (float)(OY + y * Step));
            Bounds.MinH = FMath::Min(Bounds.MinH, H);
            Bounds.MaxH = FMath::Max(Bounds.MaxH, H);
        }
    }
    return Bounds;
}

void FClipmapDesiredBuilder::Build(const FClipmapDesiredRequest& Req, FClipmapDesiredResult& Out)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_ClipmapDesiredBuild);
    const double Start = FPlatformTime::Seconds();

    Out.RequestId = Req.RequestId;
    Out.PlayerChunk0 = Req.PlayerChunk0;
    Out.FinestLevel = Req.FinestLevel;
    Out.bFinestFullBox = Req.bFinestFullBox;

    Generator.SetConfig(Req.Config);
    Out.bValid = Generator.IsReady();
    if (!Out.bValid)
    {
        return;   // Current reste intact : la chaine des diffs n'est pas rompue
    }

    if (Req.bResetColumnCache)
    {
        ColumnCachePerLevel.Reset();   // fait ICI, sur le thread du build : aucune course
        CaveFreePerLevel.Reset();      // meme grille de chunks par niveau : memes regles
    }

    const int32 R = Req.Radius;
    const int32 Side = 2 * R;
    const int32 CS = Req.ChunkSize;

    if (ColumnCachePerLevel.Num() != Req.NumLevels)
    {
        ColumnCachePerLevel.SetNum(Req.NumLevels);   // garde les niveaux existants
    }
    if (CaveFreePerLevel.Num() != Req.NumLevels)
    {
        CaveFreePerLevel.SetNum(Req.NumLevels);
    }
    // Position du joueur en voxels LOD0 (centre de son chunk) : distance de vue des grottes.
    const double PlayerVoxel[3] = {
        ((double)Req.PlayerChunk0.X + 0.5) * CS, ((double)Req.PlayerChunk0.Y + 0.5) * CS, ((double)Req.PlayerChunk0.Z + 0.5) * CS };
    TArray<FIntVector> CavePending;
    Out.KeptPerLevel.SetNum(Req.NumLevels);
    Out.Stats.SetNum(Req.NumLevels);

    TArray<FIntVector> RingCoords;
    TArray<FIntPoint> Missing;
    TArray<FColumnBounds> Computed;
    TSet<FIntVector> EditedAtLevel;
    TSet<FIntPoint> NonEmpty;

    // Zones changees : colonnes touchees oubliees, A TOUS LES NIVEAUX (meme ceux sautes ce build :
    // leur cache resservira quand le joueur ralentira). Colonne = echantillons -1 .. CS au pas du niveau.
    if (Req.PurgeColumnRects.Num() > 0)
    {
        for (int32 Level = 0; Level < ColumnCachePerLevel.Num(); ++Level)
        {
            const double LStep = (double)(1 << Level);
            for (auto It = ColumnCachePerLevel[Level].CreateIterator(); It; ++It)
            {
                const FIntPoint& C = It.Key();
                const double MinX = ((double)C.X * CS - 1.0) * LStep, MinY = ((double)C.Y * CS - 1.0) * LStep;
                const double MaxX = ((double)C.X * CS + CS) * LStep, MaxY = ((double)C.Y * CS + CS) * LStep;
                for (const FTerrainZoneRect& Rect : Req.PurgeColumnRects)
                {
                    if (Rect.Intersects(MinX, MinY, MaxX, MaxY))
                    {
                        It.RemoveCurrent();
                        break;
                    }
                }
            }
        }
    }

    for (int32 Level = 0; Level < Req.NumLevels; ++Level)
    {
        FClipmapLevelStats& S = Out.Stats[Level];
        S = FClipmapLevelStats();
        TArray<FIntVector>& Kept = Out.KeptPerLevel[Level];
        Kept.Reset();

        // Trop fin pour la vitesse actuelle : niveau vide. Son cache de colonnes est CONSERVE
        // (il resservira quand le joueur ralentira).
        if (Level < Req.FinestLevel)
        {
            continue;
        }

        TMap<FIntPoint, FColumnBounds>& Cache = ColumnCachePerLevel[Level];

        const FIntVector OL = FClipmapRings::ComputeLevelOrigin(Req.PlayerChunk0, Level, R);
        const double Step = (double)(1 << Level);
        const double ChunkHeightVoxels = (double)CS * Step;   // hauteur d'un chunk de ce niveau, en voxels LOD0

        // 1) Purge : colonnes sorties de la boite (sinon le cache grossit sans fin).
        for (auto It = Cache.CreateIterator(); It; ++It)
        {
            const FIntPoint& C = It.Key();
            if (C.X < OL.X || C.X >= OL.X + Side || C.Y < OL.Y || C.Y >= OL.Y + Side)
            {
                It.RemoveCurrent();
            }
        }
        TMap<FIntVector, bool>& CaveCache = CaveFreePerLevel[Level];
        for (auto It = CaveCache.CreateIterator(); It; ++It)
        {
            const FIntVector& C = It.Key();
            if (C.X < OL.X || C.X >= OL.X + Side || C.Y < OL.Y || C.Y >= OL.Y + Side || C.Z < OL.Z || C.Z >= OL.Z + Side)
            {
                It.RemoveCurrent();
            }
        }

        // 2) Colonnes manquantes : TOUTE la boite en XY. Le trou est en 3D, donc
        //    les colonnes du trou ont encore des chunks d'anneau au-dessus / en dessous.
        Missing.Reset();
        for (int32 Y = OL.Y; Y < OL.Y + Side; ++Y)
        {
            for (int32 X = OL.X; X < OL.X + Side; ++X)
            {
                const FIntPoint Col(X, Y);
                if (!Cache.Contains(Col))
                {
                    Missing.Add(Col);
                }
            }
        }

        // 3) Calcul en parallele : chaque iteration ecrit dans SA case, aucune ecriture partagee.
        Computed.SetNum(Missing.Num());
        const FTerrainGenerator& Gen = Generator;
        ParallelFor(Missing.Num(), [&Gen, &Missing, &Computed, Level, CS](int32 i)
            {
                Computed[i] = ComputeLevelColumnBounds(Gen, Level, Missing[i], CS);
            });
        for (int32 i = 0; i < Missing.Num(); ++i)
        {
            Cache.Add(Missing[i], Computed[i]);
        }
        S.ColumnsComputed = Missing.Num();
        S.ColumnsCached = Cache.Num();

        // 4) Editions projetees sur ce niveau, + 6 voisins : le fond d'un cratere
        //    (voxels pleins juste hors de la sphere) peut tomber dans le chunk d'a cote.
        EditedAtLevel.Reset();
        for (const FIntVector& E0 : Req.EditedChunks0)
        {
            const FIntVector E = FClipmapRings::Chunk0ToLevel(E0, Level);
            EditedAtLevel.Add(E);
            for (const FIntVector& D : GClipNeighbors6)
            {
                EditedAtLevel.Add(E + D);
            }
        }

        // 5) Candidats : anneau, ou boite pleine si c'est le niveau le plus fin et qu'il doit couvrir son trou.
        if (Level == Req.FinestLevel && Req.bFinestFullBox)
        {
            ClipGetChunksInFullBox(Level, Req.PlayerChunk0, R, RingCoords);
        }
        else
        {
            FClipmapRings::GetChunksInRing(Level, Req.PlayerChunk0, R, RingCoords);
        }
        S.RingChunks = RingCoords.Num();
        NonEmpty.Reset();

        // 6) Filtre conservatif, marge d'un echantillon de chaque cote :
        //    garder un chunk de trop ne coute qu'un peu de temps, en perdre un fait un trou.
        for (const FIntVector& C : RingCoords)
        {
            if (EditedAtLevel.Contains(C))
            {
                Kept.Add(C);
                NonEmpty.Add(FIntPoint(C.X, C.Y));
                ++S.ForcedByEdit;
                continue;
            }

            const FColumnBounds& B = Cache.FindChecked(FIntPoint(C.X, C.Y));
            const double Bottom = (double)C.Z * ChunkHeightVoxels;   // premier echantillon Z du chunk
            const double Top = Bottom + (double)(CS - 1) * Step;     // dernier echantillon Z du chunk

            const bool bAir = Bottom > (double)B.MaxH + Step;
            const bool bSolid = !bAir && (Top + Step < (double)B.MinH);
            if (bAir || bSolid)
            {
                // Pinceau sur la boite PADDEE du chunk (celle des jobs) : un cratere dans du plein garanti
                // doit etre vu, une construction dans de l'air garanti aussi. Creuser de l'air : rien a voir.
                if (ClipLevelChunkHasBrush(Req, Level, C, /*bAdditiveOnly*/ bAir)
                    || (bAir && ClipLevelChunkHasBuilding(Req, Level, C)))   // toit, tour au-dessus du relief
                {
                    Kept.Add(C);
                    NonEmpty.Add(FIntPoint(C.X, C.Y));
                    ++S.ForcedByEdit;
                    continue;
                }
                if (bAir)
                {
                    ++S.CulledAir;
                    continue;
                }

                // Plein par la hauteur. Une grotte peut pourtant s'y trouver : on ne le retire sans preuve
                // que s'il est loin du joueur ET profond (une grotte enfouie au loin ne se voit pas).
                if (Req.bCaveAware)
                {
                    const double BoxMin[3] = { ((double)C.X * CS - 1.0) * Step, ((double)C.Y * CS - 1.0) * Step, Bottom - Step };
                    const double BoxMax[3] = { ((double)C.X * CS + CS) * Step, ((double)C.Y * CS + CS) * Step, Top + Step };
                    double Dist = 0.0;   // Chebyshev, joueur -> boite, en voxels LOD0
                    for (int32 Axis = 0; Axis < 3; ++Axis)
                    {
                        Dist = FMath::Max(Dist, FMath::Max(BoxMin[Axis] - PlayerVoxel[Axis], PlayerVoxel[Axis] - BoxMax[Axis]));
                    }
                    const bool bNear = Dist <= Req.CaveViewVoxels;
                    const bool bSkin = !(Top + Step + (double)FMath::Max(0, Req.CaveSkinChunks) * ChunkHeightVoxels < (double)B.MinH);
                    if (bNear || bSkin)
                    {
                        if (const bool* bFree = CaveCache.Find(C))
                        {
                            if (!*bFree)
                            {
                                Kept.Add(C);
                                NonEmpty.Add(FIntPoint(C.X, C.Y));
                                ++S.KeptCave;
                                continue;
                            }
                        }
                        else
                        {
                            CavePending.Add(C);   // preuve calculee en parallele apres la boucle
                            continue;
                        }
                    }
                }
                ++S.CulledSolid;
                continue;
            }
            Kept.Add(C);
            NonEmpty.Add(FIntPoint(C.X, C.Y));
        }

        // 6b) Preuves de grotte manquantes, en parallele : boite PADDEE (echantillons -1 .. CS, au pas du niveau).
        if (CavePending.Num() > 0)
        {
            TArray<uint8> Free;
            Free.SetNumZeroed(CavePending.Num());
            const FTerrainGenerator& CaveGen = Generator;
            ParallelFor(CavePending.Num(), [&CaveGen, &CavePending, &Free, Step, CS](int32 i)
                {
                    const FIntVector& C = CavePending[i];
                    const double Mn[3] = { ((double)C.X * CS - 1.0) * Step, ((double)C.Y * CS - 1.0) * Step, ((double)C.Z * CS - 1.0) * Step };
                    const double Mx[3] = { ((double)C.X * CS + CS) * Step, ((double)C.Y * CS + CS) * Step, ((double)C.Z * CS + CS) * Step };
                    Free[i] = CaveGen.IsBoxCaveFree(Mn, Mx) ? 1 : 0;
                });
            S.CaveTests = CavePending.Num();
            for (int32 i = 0; i < CavePending.Num(); ++i)
            {
                const FIntVector& C = CavePending[i];
                CaveCache.Add(C, Free[i] != 0);
                if (Free[i])
                {
                    ++S.CulledSolid;
                }
                else
                {
                    Kept.Add(C);
                    NonEmpty.Add(FIntPoint(C.X, C.Y));
                    ++S.KeptCave;
                }
            }
            CavePending.Reset();
        }

        S.Kept = Kept.Num();
        S.NonEmptyColumns = NonEmpty.Num();
    }

    // 7) Diff avec le build precedent. Cle = (niveau, coord) : jamais de confusion entre niveaux.
    const double DiffStart = FPlatformTime::Seconds();

    int32 Total = 0;
    for (const TArray<FIntVector>& Kept : Out.KeptPerLevel)
    {
        Total += Kept.Num();
    }

    TSet<FClipChunkKey> NewSet;
    NewSet.Reserve(Total);
    for (int32 Level = 0; Level < Out.KeptPerLevel.Num(); ++Level)
    {
        for (const FIntVector& C : Out.KeptPerLevel[Level])
        {
            NewSet.Add(FClipChunkKey(Level, C));
        }
    }

    Out.Added.Reset();
    Out.Removed.Reset();
    for (const FClipChunkKey& K : NewSet)
    {
        if (!Current.Contains(K))
        {
            Out.Added.Add(K);
            ++Out.Stats[K.Level].Added;
        }
    }
    for (const FClipChunkKey& K : Current)
    {
        if (!NewSet.Contains(K))
        {
            Out.Removed.Add(K);
            if (Out.Stats.IsValidIndex(K.Level))   // un niveau peut disparaitre si NumLevels baisse
            {
                ++Out.Stats[K.Level].Removed;
            }
        }
    }
    Current = MoveTemp(NewSet);

    const double End = FPlatformTime::Seconds();
    Out.DiffMs = (End - DiffStart) * 1000.0;
    Out.ComputeMs = (End - Start) * 1000.0;
}
