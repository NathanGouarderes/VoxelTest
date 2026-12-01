#include "../../Public/Structs/FClipmapRings.h"
#include "../../Public/VoxelMath.h"
#include "HAL/IConsoleManager.h"
#include "Math/RandomStream.h"

DEFINE_LOG_CATEGORY_STATIC(LogClipmap, Log, All);

namespace
{
    /** Vrai si V est dans [Min, Min + Size[. Nom prefixe : build unity (voir README). */
    FORCEINLINE bool ClipInRange(int32 V, int32 Min, int32 Size)
    {
        return V >= Min && V < Min + Size;
    }
}

int32 FClipmapRings::ComputeNumLevels(int32 Radius, double ChunkWorldSizeCm, double ViewDistanceCm)
{
    const double Level0Range = (double)(Radius - 1) * ChunkWorldSizeCm;   // portee garantie du niveau 0
    if (Radius < 2 || ChunkWorldSizeCm <= 0.0 || ViewDistanceCm <= Level0Range)
    {
        return 1;
    }
    const uint32 Ratio = (uint32)FMath::CeilToInt32(ViewDistanceCm / Level0Range);
    return (int32)FMath::CeilLogTwo(Ratio) + 1;
}

FIntVector FClipmapRings::WorldToChunk0(const FVector& WorldCm, double ChunkWorldSizeCm)
{
    // Division en double puis Floor : arrondi vers -infini, correct pour les negatifs.
    return FIntVector(
        FMath::FloorToInt32(WorldCm.X / ChunkWorldSizeCm),
        FMath::FloorToInt32(WorldCm.Y / ChunkWorldSizeCm),
        FMath::FloorToInt32(WorldCm.Z / ChunkWorldSizeCm));
}

FIntVector FClipmapRings::Chunk0ToLevel(const FIntVector& Chunk0, int32 Level)
{
    check(Level >= 0 && Level < 31);
    const int32 Div = 1 << Level;
    return FIntVector(
        FloorDivInt(Chunk0.X, Div),
        FloorDivInt(Chunk0.Y, Div),
        FloorDivInt(Chunk0.Z, Div));
}

FIntVector FClipmapRings::ComputeLevelOrigin(const FIntVector& PlayerChunk0, int32 Level, int32 Radius)
{
    const FIntVector PL = Chunk0ToLevel(PlayerChunk0, Level);

    // Coin minimal force pair : la boite L tombe alors sur des chunks entiers du niveau L+1,
    // ce qui permet au trou du niveau L+1 de s'aligner exactement dessus.
    return FIntVector(
        FloorDivInt(PL.X - Radius + 1, 2) * 2,
        FloorDivInt(PL.Y - Radius + 1, 2) * 2,
        FloorDivInt(PL.Z - Radius + 1, 2) * 2);
}

FIntVector FClipmapRings::ComputeHoleOrigin(const FIntVector& PlayerChunk0, int32 Level, int32 Radius)
{
    check(Level >= 1);
    // La boite L-1 commence a OPrev (en chunks L-1). Un chunk L = 2 chunks L-1,
    // OPrev etant pair, la division est exacte.
    const FIntVector OPrev = ComputeLevelOrigin(PlayerChunk0, Level - 1, Radius);
    return FIntVector(
        FloorDivInt(OPrev.X, 2),
        FloorDivInt(OPrev.Y, 2),
        FloorDivInt(OPrev.Z, 2));
}

bool FClipmapRings::IsInRing(int32 Level, const FIntVector& Coord, const FIntVector& PlayerChunk0, int32 Radius)
{
    const FIntVector OL = ComputeLevelOrigin(PlayerChunk0, Level, Radius);
    const int32 Side = 2 * Radius;

    const bool bInBox = ClipInRange(Coord.X, OL.X, Side)
        && ClipInRange(Coord.Y, OL.Y, Side)
        && ClipInRange(Coord.Z, OL.Z, Side);
    if (!bInBox)
    {
        return false;
    }
    if (Level == 0)
    {
        return true;   // le niveau 0 est une boite pleine
    }

    // Le trou est en 3D : un chunk n'y est que s'il y est sur les TROIS axes.
    const FIntVector H = ComputeHoleOrigin(PlayerChunk0, Level, Radius);
    const bool bInHole = ClipInRange(Coord.X, H.X, Radius)
        && ClipInRange(Coord.Y, H.Y, Radius)
        && ClipInRange(Coord.Z, H.Z, Radius);
    return !bInHole;
}

void FClipmapRings::GetChunksInRing(int32 Level, const FIntVector& PlayerChunk0, int32 Radius, TArray<FIntVector>& OutCoords)
{
    OutCoords.Reset();
    OutCoords.Reserve(ExpectedRingCount(Level, Radius));

    const FIntVector OL = ComputeLevelOrigin(PlayerChunk0, Level, Radius);
    const int32 Side = 2 * Radius;
    const bool bHasHole = (Level > 0);
    const FIntVector H = bHasHole ? ComputeHoleOrigin(PlayerChunk0, Level, Radius) : FIntVector::ZeroValue;

    // Coordonnees ENTIERES : chaque chunk est calcule depuis son indice, jamais depuis son voisin.
    for (int32 Z = OL.Z; Z < OL.Z + Side; ++Z)
    {
        const bool bHoleZ = bHasHole && ClipInRange(Z, H.Z, Radius);
        for (int32 Y = OL.Y; Y < OL.Y + Side; ++Y)
        {
            const bool bHoleYZ = bHoleZ && ClipInRange(Y, H.Y, Radius);
            for (int32 X = OL.X; X < OL.X + Side; ++X)
            {
                if (bHoleYZ && ClipInRange(X, H.X, Radius))
                {
                    continue;   // dans le trou : couvert par le niveau L-1
                }
                OutCoords.Emplace(X, Y, Z);
            }
        }
    }
}

int32 FClipmapRings::ExpectedRingCount(int32 Level, int32 Radius)
{
    const int32 Side = 2 * Radius;
    const int32 Box = Side * Side * Side;
    return (Level == 0) ? Box : Box - Radius * Radius * Radius;
}

bool FClipmapRings::RunSelfTest(int32 Radius, double ChunkWorldSizeCm, double ViewDistanceCm,
    int32 NumPlayers, int32 NumPointsPerPlayer)
{
    const double StartTime = FPlatformTime::Seconds();
    const int32 NumLevels = ComputeNumLevels(Radius, ChunkWorldSizeCm, ViewDistanceCm);
    FRandomStream Stream(1337);   // graine fixe : un echec est reproductible

    int32 Failures = 0;
    auto Fail = [&Failures](const FString& Msg)
        {
            if (Failures < 20)
            {
                UE_LOG(LogClipmap, Error, TEXT("CLIPMAP TEST | %s"), *Msg);
            }
            ++Failures;
        };

    TArray<int32> MinMargin;
    MinMargin.Init(MAX_int32, NumLevels);
    TArray<int64> PointsPerLevel;
    PointsPerLevel.Init(0, NumLevels);
    TArray<FIntVector> Coords;
    TSet<FIntVector> Unique;

    for (int32 p = 0; p < NumPlayers; ++p)
    {
        // Joueur dans +/-1000 km (negatifs compris), +/-10 km en Z.
        FVector PlayerPos(
            (Stream.FRand() * 2.0 - 1.0) * 1.0e8,
            (Stream.FRand() * 2.0 - 1.0) * 1.0e8,
            (Stream.FRand() * 2.0 - 1.0) * 1.0e6);
        if (p == 0) { PlayerPos = FVector::ZeroVector; }          // cas limite : origine
        if (p == 1) { PlayerPos = FVector(-1.0, -1.0, -1.0); }    // cas limite : juste sous zero

        const FIntVector P0 = WorldToChunk0(PlayerPos, ChunkWorldSizeCm);

        for (int32 Level = 0; Level < NumLevels; ++Level)
        {
            // 1) Comptage, doublons, coherence avec IsInRing (couteux : 10 premiers joueurs).
            if (p < 10)
            {
                GetChunksInRing(Level, P0, Radius, Coords);
                const int32 Expected = ExpectedRingCount(Level, Radius);
                if (Coords.Num() != Expected)
                {
                    Fail(FString::Printf(TEXT("Joueur %d Level %d : %d chunks, attendu %d"),
                        p, Level, Coords.Num(), Expected));
                }
                Unique.Reset();
                Unique.Append(Coords);
                if (Unique.Num() != Coords.Num())
                {
                    Fail(FString::Printf(TEXT("Joueur %d Level %d : %d doublons"),
                        p, Level, Coords.Num() - Unique.Num()));
                }
                for (const FIntVector& C : Coords)
                {
                    if (!IsInRing(Level, C, P0, Radius))
                    {
                        Fail(FString::Printf(TEXT("Joueur %d Level %d : (%d,%d,%d) enumere mais refuse par IsInRing"),
                            p, Level, C.X, C.Y, C.Z));
                        break;
                    }
                }
            }

            // 2) Le trou doit etre strictement dans la boite : on mesure la marge.
            if (Level >= 1)
            {
                const FIntVector OL = ComputeLevelOrigin(P0, Level, Radius);
                const FIntVector H = ComputeHoleOrigin(P0, Level, Radius);
                for (int32 Axis = 0; Axis < 3; ++Axis)
                {
                    const int32 Low = H[Axis] - OL[Axis];
                    const int32 High = (OL[Axis] + 2 * Radius) - (H[Axis] + Radius);
                    if (Low < 0 || High < 0)
                    {
                        Fail(FString::Printf(TEXT("Joueur %d Level %d axe %d : trou hors boite (Low=%d High=%d)"),
                            p, Level, Axis, Low, High));
                    }
                    MinMargin[Level] = FMath::Min(MinMargin[Level], FMath::Min(Low, High));
                }
            }
        }

        // 3) Couverture : chaque point a portee doit appartenir a EXACTEMENT un anneau.
        //    Distance tiree en echelle log pour tester aussi les niveaux fins.
        for (int32 i = 0; i < NumPointsPerPlayer; ++i)
        {
            const double Dist = ViewDistanceCm * FMath::Pow(2.0, -(double)Stream.FRand() * (double)(NumLevels + 1));
            const FVector Point = PlayerPos + Stream.GetUnitVector() * Dist;
            const FIntVector Point0 = WorldToChunk0(Point, ChunkWorldSizeCm);

            int32 Hits = 0;
            int32 HitLevel = INDEX_NONE;
            for (int32 Level = 0; Level < NumLevels; ++Level)
            {
                if (IsInRing(Level, Chunk0ToLevel(Point0, Level), P0, Radius))
                {
                    ++Hits;
                    HitLevel = Level;
                }
            }
            if (Hits != 1)
            {
                Fail(FString::Printf(TEXT("Joueur %d : point a %.0f m dans %d anneaux (attendu 1)"),
                    p, Dist * 0.01, Hits));
            }
            else
            {
                ++PointsPerLevel[HitLevel];
            }
        }
    }

    // Bilan
    UE_LOG(LogClipmap, Display, TEXT("CLIPMAP TEST | R=%d S0=%.0f cm Portee=%.1f km -> %d niveaux"),
        Radius, ChunkWorldSizeCm, ViewDistanceCm * 1.0e-5, NumLevels);
    for (int32 Level = 0; Level < NumLevels; ++Level)
    {
        const double SL = ChunkWorldSizeCm * (double)(1 << Level);
        const int32 Margin = (Level >= 1) ? MinMargin[Level] : 0;
        UE_LOG(LogClipmap, Display,
            TEXT("  Level %2d | chunk %9.1f m | anneau %6d chunks | marge min du trou %d chunks (%.1f m) | points %lld"),
            Level, SL * 0.01, ExpectedRingCount(Level, Radius), Margin, Margin * SL * 0.01, PointsPerLevel[Level]);
    }
    UE_LOG(LogClipmap, Display, TEXT("CLIPMAP TEST | %s : %d echec(s) en %.2f s"),
        Failures == 0 ? TEXT("REUSSI") : TEXT("ECHEC"), Failures, FPlatformTime::Seconds() - StartTime);

    return Failures == 0;
}

// --- Commande console : Voxel.Clipmap.Test [Radius=16] [ViewDistanceCm=5000000] [ChunkWorldSizeCm=320]
static void ClipmapTestFromConsole(const TArray<FString>& Args)
{
    const int32  Radius = (Args.Num() > 0) ? FCString::Atoi(*Args[0]) : 16;
    const double ViewDistanceCm = (Args.Num() > 1) ? FCString::Atod(*Args[1]) : 5000000.0;
    const double ChunkWorldSizeCm = (Args.Num() > 2) ? FCString::Atod(*Args[2]) : 320.0;

    if (Radius < 2 || Radius % 2 != 0)
    {
        UE_LOG(LogClipmap, Error, TEXT("CLIPMAP TEST | Radius doit etre pair et >= 2 (recu %d)"), Radius);
        return;
    }
    FClipmapRings::RunSelfTest(Radius, ChunkWorldSizeCm, ViewDistanceCm, 200, 2000);
}

static FAutoConsoleCommand GClipmapTestCommand(
    TEXT("Voxel.Clipmap.Test"),
    TEXT("Teste les anneaux de la clipmap. Args : [Radius=16] [ViewDistanceCm=5000000] [ChunkWorldSizeCm=320]"),
    FConsoleCommandWithArgsDelegate::CreateStatic(&ClipmapTestFromConsole));
