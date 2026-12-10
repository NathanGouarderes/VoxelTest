// Outils de debug, banc de mesure et auto-test des rivieres (cours : claude/Tuto_Rivieres.md).
// Fichier separe de ChunckManager.cpp : ce sont des fonctions MEMBRES de AChunckManager,
// definies ici pour ne pas alourdir le coeur du manager. Rien ici n'est sur le chemin critique.

#include "ChunckManager.h"
#include "Structs/FRiverGenerator.h"
#include "VoxelMath.h"                    // HashCell2D, HashMix (noeuds de l'auto-test)

#include "DrawDebugHelpers.h"
#include "EngineUtils.h"                  // TActorIterator
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"

namespace
{
    /** Premier pion joueur du monde (meme role que ZoneDebugFirstPawn, prive a ce fichier). */
    APawn* RiverDebugPawn(UWorld* World)
    {
        APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
        return PC ? PC->GetPawn() : nullptr;
    }

    /** Resultat de l'auto-test : compte et logue chaque verification. */
    struct FRiverTestReport
    {
        int32 Passed = 0;
        int32 Failed = 0;

        void Check(bool bOk, const FString& What)
        {
            if (bOk)
            {
                ++Passed;
                return;
            }
            ++Failed;
            if (Failed <= 30)   // au-dela, le log devient illisible
            {
                UE_LOG(LogTemp, Error, TEXT("RIVER TEST | ECHEC : %s"), *What);
            }
        }
    };

    bool AreNeighbors8(const FIntPoint& A, const FIntPoint& B)
    {
        const int32 DX = FMath::Abs(A.X - B.X);
        const int32 DY = FMath::Abs(A.Y - B.Y);
        return DX <= 1 && DY <= 1 && (DX + DY) > 0;
    }
}

// ============================================================================================
//  Voxel.River.Probe : les 8 pentes sous le joueur (phase 1)
// ============================================================================================
void AChunckManager::DebugRiverProbe() const
{
    APawn* Pawn = RiverDebugPawn(GetWorld());
    if (!Pawn || !TerrainGenerator.IsReady())
    {
        return;
    }
    const FRiverGenerator RG(TerrainGenerator, RiverParams, VoxelSize);
    const FIntPoint Node = RG.NodeFromWorldCm(Pawn->GetActorLocation(), VoxelSize);
    const float H = RG.HeightAt(Node);

    static const TCHAR* DirNames[8] = { TEXT("E"), TEXT("NE"), TEXT("N"), TEXT("NO"), TEXT("O"), TEXT("SO"), TEXT("S"), TEXT("SE") };
    UE_LOG(LogTemp, Display, TEXT("RIVER | Probe noeud (%d, %d) : altitude %.1f m"), Node.X, Node.Y, H / RG.GetVoxPerM());
    for (int32 d = 0; d < 8; ++d)
    {
        float HTo = 0.0f;
        const float S = RG.SlopeTo(Node, H, d, HTo);
        UE_LOG(LogTemp, Display, TEXT("RIVER |   %d %-2s : pente %+.4f (%+.2f %%), voisin %.1f m"),
            d, DirNames[d], S, S * 100.0f, HTo / RG.GetVoxPerM());
    }
    int32 Dir = INDEX_NONE;
    float Slope = 0.0f;
    float HNext = 0.0f;
    if (RG.FindSteepestDescent(Node, H, Dir, Slope, HNext))
    {
        UE_LOG(LogTemp, Display, TEXT("RIVER |   => descend vers %d (%s), pente %.4f"), Dir, DirNames[Dir], Slope);
    }
    else
    {
        UE_LOG(LogTemp, Display, TEXT("RIVER |   => cuvette (aucun voisin plus bas)"));
    }
}

// ============================================================================================
//  Voxel.River.Trace [apply] : trace depuis le joueur, dessin, application optionnelle (phases 2 a 5)
// ============================================================================================
void AChunckManager::DebugRiverTrace(bool bApply)
{
    APawn* Pawn = RiverDebugPawn(GetWorld());
    if (!Pawn || !TerrainGenerator.IsReady())
    {
        return;
    }
    const FRiverGenerator RG(TerrainGenerator, RiverParams, VoxelSize);
    const FIntPoint Node = RG.NodeFromWorldCm(Pawn->GetActorLocation(), VoxelSize);
    const double VoxPerM = RG.GetVoxPerM();

    FRiverTrace T;
    const TArray<FRiverTrace> NoRivers;   // pas de confluence possible en test isole
    const double T0 = FPlatformTime::Seconds();
    const bool bOk = RG.TraceEcoulement(Node, NoRivers, T);
    const double Ms = (FPlatformTime::Seconds() - T0) * 1000.0;

    // Dessin : cyan = descente, rouge = mode cuvette. 2 m au-dessus du terrain naturel.
    const int32 N = FMath::Min(T.Points.Num(), FMath::Min(T.NaturalHeights.Num(), T.PitFlags.Num()));
    for (int32 i = 0; i + 1 < N; ++i)
    {
        const FVector A(T.Points[i].X * VoxelSize, T.Points[i].Y * VoxelSize, (T.NaturalHeights[i] + 20.0f) * VoxelSize);
        const FVector B(T.Points[i + 1].X * VoxelSize, T.Points[i + 1].Y * VoxelSize, (T.NaturalHeights[i + 1] + 20.0f) * VoxelSize);
        DrawDebugLine(GetWorld(), A, B, T.PitFlags[i] ? FColor::Red : FColor::Cyan, false, 60.0f, 0, 30.0f);
    }
    if (N > 0)
    {
        const FVector S(T.Points[0].X * VoxelSize, T.Points[0].Y * VoxelSize, (T.NaturalHeights[0] + 20.0f) * VoxelSize);
        DrawDebugSphere(GetWorld(), S, 300.0f, 12, FColor::Green, false, 60.0f, 0, 20.0f);
    }

    const double LengthKm = N > 1 ? (N - 1) * (double)RG.GetParams().StepVoxels / VoxPerM / 1000.0 : 0.0;
    UE_LOG(LogTemp, Display,
        TEXT("RIVER | Trace depuis (%d, %d) : %d points, %.2f km, canyon max %.1f m, %d pas en cuvette, fin : %s, %s, %.2f ms"),
        Node.X, Node.Y, N, LengthKm, T.MaxCut / VoxPerM, T.PitSteps, RiverEndName(T.EndReason),
        bOk ? TEXT("acceptee") : TEXT("refusee"), Ms);

    if (!bApply)
    {
        return;
    }
    if (!bOk)
    {
        UE_LOG(LogTemp, Warning, TEXT("RIVER | Trace refusee : rien a appliquer"));
        return;
    }
    if (!HasAuthority())
    {
        UE_LOG(LogTemp, Warning, TEXT("RIVER | apply : serveur ou standalone seulement (AddTerrainZone)"));
        return;
    }

    TArray<FTerrainZone> Zones;
    int32 UnusedId = -1;
    RG.MakeZones(T, UnusedId, Zones);

    // Chaque AddTerrainZone reconstruit la config : N troncons = N reconstructions dans cette frame.
    // Acceptable pour un test ; la generation du monde (GeneratedZones) ne passe pas par ici.
    const double TA = FPlatformTime::Seconds();
    int32 Added = 0;
    for (FTerrainZone& Z : Zones)
    {
        Z.Id = 0;   // 0 = "donne-moi un Id" : positif, ecrit au journal, donc replique
        if (AddTerrainZone(Z) != 0)
        {
            ++Added;
        }
    }
    UE_LOG(LogTemp, Display, TEXT("RIVER | apply : %d / %d troncon(s) ajoute(s) au journal en %.1f ms (Voxel.Zone.Clear pour retirer)"),
        Added, Zones.Num(), (FPlatformTime::Seconds() - TA) * 1000.0);
}

// ============================================================================================
//  Voxel.River.Draw : dessine les rivieres generees autour du joueur (phases 6 et 7)
// ============================================================================================
void AChunckManager::DebugRiverDraw(float RadiusKm, float DurationS) const
{
    APawn* Pawn = RiverDebugPawn(GetWorld());
    if (!Pawn)
    {
        return;
    }
    if (GeneratedRivers.Num() == 0)
    {
        UE_LOG(LogTemp, Warning, TEXT("RIVER | Draw : aucune riviere generee (bGenerateRivers ? GenerateAll ecrit ?)"));
        return;
    }

    const double VoxPerM = 100.0 / (double)FMath::Max((int32)VoxelSize, 1);
    const FVector P = Pawn->GetActorLocation();
    const double RadiusCm = FMath::Max((double)RadiusKm, 0.1) * 100000.0;
    const double RadiusCmSq = RadiusCm * RadiusCm;
    constexpr int32 MaxLines = 20000;   // le line batcher souffre au-dela
    int32 Lines = 0;

    for (int32 r = 0; r < GeneratedRivers.Num() && Lines < MaxLines; ++r)
    {
        const FRiverTrace& R = GeneratedRivers[r];
        const bool bHydro = R.FlowM3s.Num() == R.Points.Num() && R.WaterDepthM.Num() == R.Points.Num();
        for (int32 i = 0; i + 1 < R.Points.Num() && Lines < MaxLines; ++i)
        {
            // Surface de l'eau si la phase 7 est faite, sinon 2 m au-dessus du terrain naturel.
            const float ZA = bHydro ? (float)(R.Points[i].Z + R.WaterDepthM[i] * VoxPerM) : R.NaturalHeights[i] + 20.0f;
            const float ZB = bHydro ? (float)(R.Points[i + 1].Z + R.WaterDepthM[i + 1] * VoxPerM) : R.NaturalHeights[i + 1] + 20.0f;
            const FVector A(R.Points[i].X * VoxelSize, R.Points[i].Y * VoxelSize, (ZA + 5.0f) * VoxelSize);
            const FVector B(R.Points[i + 1].X * VoxelSize, R.Points[i + 1].Y * VoxelSize, (ZB + 5.0f) * VoxelSize);
            if (FVector::DistSquared2D(A, P) > RadiusCmSq && FVector::DistSquared2D(B, P) > RadiusCmSq)
            {
                continue;
            }
            // Couleur : rouge = petit debit, vert = gros (echelle log, 0,01 a 100 m3/s). Sans phase 7 : cyan.
            FColor Color = FColor::Cyan;
            float ThicknessCm = 30.0f;
            if (bHydro)
            {
                const float T = FMath::Clamp((FMath::LogX(10.0f, FMath::Max(R.FlowM3s[i], 0.01f)) + 2.0f) / 4.0f, 0.0f, 1.0f);
                Color = FColor::MakeRedToGreenColorFromScalar(T);
                ThicknessCm = FMath::Clamp(R.WidthM.IsValidIndex(i) ? R.WidthM[i] * 100.0f : 30.0f, 30.0f, 3000.0f);
            }
            DrawDebugLine(GetWorld(), A, B, Color, false, DurationS, 0, ThicknessCm);
            ++Lines;
        }
        if (R.Points.Num() > 0)
        {
            const FVector S(R.Points[0].X * VoxelSize, R.Points[0].Y * VoxelSize, (R.NaturalHeights[0] + 25.0f) * VoxelSize);
            if (FVector::DistSquared2D(S, P) <= RadiusCmSq)
            {
                DrawDebugSphere(GetWorld(), S, 400.0f, 12, FColor::Blue, false, DurationS, 0, 30.0f);
            }
        }
    }
    UE_LOG(LogTemp, Display, TEXT("RIVER | Draw : %d segment(s) dessine(s) dans %.1f km%s"),
        Lines, RadiusKm, Lines >= MaxLines ? TEXT(" (plafond atteint, reduis le rayon)") : TEXT(""));
}

// ============================================================================================
//  Voxel.River.Info : bilan des rivieres generees (phases 6 et 7)
// ============================================================================================
void AChunckManager::DebugRiverInfo() const
{
    if (GeneratedRivers.Num() == 0)
    {
        UE_LOG(LogTemp, Display, TEXT("RIVER | Info : aucune riviere generee (bGenerateRivers = %s)"), bGenerateRivers ? TEXT("vrai") : TEXT("faux"));
        return;
    }
    const double VoxPerM = 100.0 / (double)FMath::Max((int32)VoxelSize, 1);

    int32 Counts[(int32)ERiverEnd::Count] = {};
    int32 TotalPoints = 0;
    int32 TotalPit = 0;
    float WorstCut = 0.0f;
    int32 Biggest = 0;
    for (int32 r = 0; r < GeneratedRivers.Num(); ++r)
    {
        const FRiverTrace& R = GeneratedRivers[r];
        const int32 E = (int32)R.EndReason;
        if (E >= 0 && E < (int32)ERiverEnd::Count)
        {
            ++Counts[E];
        }
        TotalPoints += R.Points.Num();
        TotalPit += R.PitSteps;
        WorstCut = FMath::Max(WorstCut, R.MaxCut);
        if (R.Points.Num() > GeneratedRivers[Biggest].Points.Num())
        {
            Biggest = r;
        }
    }

    UE_LOG(LogTemp, Display, TEXT("RIVER | Info : %d riviere(s), %d troncon(s) de zone, %d points, %d pas en cuvette, canyon max %.1f m, checksum %08x"),
        GeneratedRivers.Num(), GeneratedZones.Num(), TotalPoints, TotalPit, WorstCut / VoxPerM, FRiverGenerator::Checksum(GeneratedRivers));
    for (int32 e = 0; e < (int32)ERiverEnd::Count; ++e)
    {
        if (Counts[e] > 0)
        {
            UE_LOG(LogTemp, Display, TEXT("RIVER |   fin %-22s : %d"), RiverEndName((ERiverEnd)e), Counts[e]);
        }
    }

    // La plus longue : source, milieu, embouchure.
    const FRiverTrace& R = GeneratedRivers[Biggest];
    const int32 N = R.Points.Num();
    const bool bHydro = R.FlowM3s.Num() == N && R.WidthM.Num() == N && R.WaterDepthM.Num() == N;
    UE_LOG(LogTemp, Display, TEXT("RIVER | La plus longue : #%d, %d points (%.2f km)"),
        Biggest, N, N > 1 ? (N - 1) * (double)RiverParams.StepVoxels / VoxPerM / 1000.0 : 0.0);
    if (N == 0)
    {
        return;
    }
    const int32 Samples[3] = { 0, N / 2, N - 1 };
    const TCHAR* Labels[3] = { TEXT("source"), TEXT("milieu"), TEXT("embouchure") };
    for (int32 s = 0; s < 3; ++s)
    {
        const int32 i = Samples[s];
        if (bHydro)
        {
            UE_LOG(LogTemp, Display, TEXT("RIVER |   %-10s : Q %.3f m3/s, largeur %.1f m, eau %.2f m, fond %.1f m, terrain %.1f m"),
                Labels[s], R.FlowM3s[i], R.WidthM[i], R.WaterDepthM[i], R.Points[i].Z / VoxPerM, R.NaturalHeights[i] / VoxPerM);
        }
        else
        {
            UE_LOG(LogTemp, Display, TEXT("RIVER |   %-10s : fond %.1f m, terrain %.1f m (phase 7 pas encore faite)"),
                Labels[s], R.Points[i].Z / VoxPerM, R.NaturalHeights[i] / VoxPerM);
        }
    }
}

// ============================================================================================
//  Voxel.River.Bench [runs] : GenerateAll N fois, temps et cache (phase 8)
// ============================================================================================
void AChunckManager::DebugRiverBench(int32 Runs) const
{
    if (!TerrainGenerator.IsReady())
    {
        return;
    }
    Runs = FMath::Clamp(Runs, 1, 20);
    double MinMs = TNumericLimits<double>::Max();
    double MaxMs = 0.0;
    double SumMs = 0.0;
    uint32 FirstSum = 0;
    bool bStable = true;
    int32 Rivers = 0;
    int32 Zones = 0;

    for (int32 k = 0; k < Runs; ++k)
    {
        // Generateur NEUF a chaque tour : on mesure aussi le remplissage du cache.
        FRiverGenerator RG(TerrainGenerator, RiverParams, VoxelSize);
        TArray<FRiverTrace> OutRivers;
        TArray<FTerrainZone> OutZones;
        const double T0 = FPlatformTime::Seconds();
        RG.GenerateAll(OutRivers, OutZones);
        const double Ms = (FPlatformTime::Seconds() - T0) * 1000.0;

        MinMs = FMath::Min(MinMs, Ms);
        MaxMs = FMath::Max(MaxMs, Ms);
        SumMs += Ms;
        const uint32 Sum = FRiverGenerator::Checksum(OutRivers);
        if (k == 0)
        {
            FirstSum = Sum;
            Rivers = OutRivers.Num();
            Zones = OutZones.Num();
            int64 Hits = 0, Misses = 0;
            RG.GetCacheStats(Hits, Misses);
            const int64 Total = Hits + Misses;
            UE_LOG(LogTemp, Display, TEXT("RIVER | Bench : cache %lld succes / %lld appels (%.1f %%)"),
                Hits, Total, Total > 0 ? 100.0 * (double)Hits / (double)Total : 0.0);
        }
        bStable &= (Sum == FirstSum);
    }
    UE_LOG(LogTemp, Display, TEXT("RIVER | Bench %d tour(s) : min %.1f ms, moyenne %.1f ms, max %.1f ms | %d riviere(s), %d troncon(s) | checksum %08x %s"),
        Runs, MinMs, SumMs / Runs, MaxMs, Rivers, Zones, FirstSum, bStable ? TEXT("STABLE") : TEXT("INSTABLE (non deterministe !)"));
}

// ============================================================================================
//  Voxel.River.SelfTest : verifie TON code (phases 1 a 7) contre les invariants du cours
// ============================================================================================
void AChunckManager::DebugRiverSelfTest() const
{
    APawn* Pawn = RiverDebugPawn(GetWorld());
    if (!Pawn || !TerrainGenerator.IsReady())
    {
        UE_LOG(LogTemp, Warning, TEXT("RIVER TEST | pas de joueur ou generateur pas pret"));
        return;
    }
    FRiverTestReport Rep;
    const FRiverGenerator RG(TerrainGenerator, RiverParams, VoxelSize);
    const FRiverParams& P = RG.GetParams();
    const FIntPoint Center = RG.NodeFromWorldCm(Pawn->GetActorLocation(), VoxelSize);

    // ---- 1) HeightAt lit le terrain NATUREL, et FindSteepestDescent est coherente avec SlopeTo ----
    int32 ZoneDiffers = 0;
    for (int32 k = 0; k < 200; ++k)
    {
        // Noeuds pseudo-aleatoires mais deterministes, a +-50 noeuds du joueur.
        const uint32 H = HashCell2D(k, 7, 0xC0FFEEu);
        const FIntPoint Node(Center.X + (int32)(HashMix(H) % 101u) - 50, Center.Y + (int32)(HashMix(HashMix(H)) % 101u) - 50);
        const double X = (double)Node.X * P.StepVoxels;
        const double Y = (double)Node.Y * P.StepVoxels;

        const float HNode = RG.HeightAt(Node);
        const float Natural = TerrainGenerator.ComputeNaturalHeight((float)X, (float)Y);
        Rep.Check(FMath::IsNearlyEqual(HNode, Natural, 1.0e-3f),
            FString::Printf(TEXT("HeightAt(%d,%d) = %.3f, attendu ComputeNaturalHeight = %.3f"), Node.X, Node.Y, HNode, Natural));
        if (!FMath::IsNearlyEqual(TerrainGenerator.ComputeHeight((float)X, (float)Y), Natural, 1.0e-3f))
        {
            ++ZoneDiffers;   // des zones existent ici : si HeightAt lisait ComputeHeight, le test du dessus echouerait
        }

        // Reference : le max de SlopeTo, premier indice en cas d'egalite (> strict).
        float Best = 0.0f;
        int32 BestDir = INDEX_NONE;
        float BestH = HNode;
        for (int32 d = 0; d < 8; ++d)
        {
            float HTo = 0.0f;
            const float S = RG.SlopeTo(Node, HNode, d, HTo);
            const FIntPoint To = Node + FRiverGenerator::Dirs[d];
            Rep.Check(FMath::IsNearlyEqual(HTo, RG.HeightAt(To), 1.0e-3f),
                FString::Printf(TEXT("SlopeTo : OutHTo faux en (%d,%d) dir %d"), Node.X, Node.Y, d));
            const double Dist = (double)P.StepVoxels * (FRiverGenerator::bDiagonal[d] ? UE_SQRT_2 : 1.0);
            Rep.Check(FMath::IsNearlyEqual((double)S, ((double)HNode - (double)HTo) / Dist, 1.0e-4),
                FString::Printf(TEXT("SlopeTo : pente fausse en (%d,%d) dir %d (diagonale divisee par racine de 2 ?)"), Node.X, Node.Y, d));
            if (S > Best)
            {
                Best = S;
                BestDir = d;
                BestH = HTo;
            }
        }
        int32 Dir = INDEX_NONE;
        float Slope = 0.0f;
        float HNext = 0.0f;
        const bool bDown = RG.FindSteepestDescent(Node, HNode, Dir, Slope, HNext);
        Rep.Check(bDown == (BestDir != INDEX_NONE), FString::Printf(TEXT("FindSteepestDescent : cuvette mal detectee en (%d,%d)"), Node.X, Node.Y));
        if (bDown && BestDir != INDEX_NONE)
        {
            Rep.Check(Dir == BestDir, FString::Printf(TEXT("FindSteepestDescent : direction %d, attendue %d en (%d,%d) (> strict, ordre de Dirs ?)"), Dir, BestDir, Node.X, Node.Y));
            Rep.Check(FMath::IsNearlyEqual(HNext, BestH, 1.0e-3f), TEXT("FindSteepestDescent : OutHNext faux"));
        }
    }

    // ---- 2) Determinisme : deux generations completes, deux generateurs neufs ----
    TArray<FRiverTrace> RiversA, RiversB;
    TArray<FTerrainZone> ZonesA, ZonesB;
    {
        FRiverGenerator G1(TerrainGenerator, RiverParams, VoxelSize);
        G1.GenerateAll(RiversA, ZonesA);

        // Phase 9 : la grille doit couvrir la region et chaque cellule doit avoir ete inondee une fois.
        if (P.bUsePriorityFlood)
        {
            const FRiverFloodStats& FS = G1.GetFloodStats();
            Rep.Check(FS.Width >= 3 && FS.Height >= 3, TEXT("Priority-Flood : grille absente (bornes refusees ?)"));
            Rep.Check(FS.Processed == FS.Width * FS.Height,
                FString::Printf(TEXT("Priority-Flood : %d cellules traitees sur %d"), FS.Processed, FS.Width * FS.Height));
        }
        FRiverGenerator G2(TerrainGenerator, RiverParams, VoxelSize);
        G2.GenerateAll(RiversB, ZonesB);
    }
    Rep.Check(RiversA.Num() == RiversB.Num() && ZonesA.Num() == ZonesB.Num(), TEXT("GenerateAll : nombre de rivieres ou de troncons different entre deux appels"));
    Rep.Check(FRiverGenerator::Checksum(RiversA) == FRiverGenerator::Checksum(RiversB), TEXT("GenerateAll : checksum different entre deux appels (ordre non deterministe ?)"));
    if (RiversA.Num() == 0)
    {
        UE_LOG(LogTemp, Warning, TEXT("RIVER TEST | GenerateAll ne produit aucune riviere : les tests 3 a 5 sont vides (SourceMinHeight trop haut ? GenerateAll pas ecrite ?)"));
    }

    // ---- 3) Invariants de chaque trace ----
    TMap<FIntPoint, int32> NodeOwner;
    for (int32 r = 0; r < RiversA.Num(); ++r)
    {
        const FRiverTrace& R = RiversA[r];
        const int32 N = R.Points.Num();
        const FString Tag = FString::Printf(TEXT("riviere #%d"), r);

        Rep.Check(R.Nodes.Num() == N && R.NaturalHeights.Num() == N && R.SurfaceHeights.Num() == N && R.PitFlags.Num() == N, Tag + TEXT(" : tableaux de longueurs differentes"));

        // Phase 9 : sur la grille, boucle, cuvette trop longue et source dans un creux sont impossibles (preuve du cours).
        if (P.bUsePriorityFlood)
        {
            Rep.Check(R.EndReason != ERiverEnd::Loop && R.EndReason != ERiverEnd::PitLimit && R.EndReason != ERiverEnd::SourceInPit,
                FString::Printf(TEXT("%s : fin '%s' impossible avec Priority-Flood"), *Tag, RiverEndName(R.EndReason)));
            if (R.SurfaceHeights.Num() == N && R.NaturalHeights.Num() == N)
            {
                for (int32 i = 0; i < N; ++i)
                {
                    Rep.Check(R.SurfaceHeights[i] >= R.NaturalHeights[i] - 1.0e-3f,
                        FString::Printf(TEXT("%s point %d : surface remplie SOUS le terrain naturel"), *Tag, i));
                }
            }
        }
        Rep.Check(N >= P.MinPoints, Tag + TEXT(" : moins de MinPoints points"));
        Rep.Check(R.EndReason != ERiverEnd::None, Tag + TEXT(" : EndReason jamais rempli"));
        if (R.Nodes.Num() != N || R.NaturalHeights.Num() != N)
        {
            continue;   // la suite indexerait hors bornes
        }

        for (int32 i = 0; i < N; ++i)
        {
            const double X = (double)R.Nodes[i].X * P.StepVoxels;
            const double Y = (double)R.Nodes[i].Y * P.StepVoxels;
            Rep.Check(R.Points[i].X == X && R.Points[i].Y == Y, FString::Printf(TEXT("%s point %d : X/Y ne correspondent pas au noeud"), *Tag, i));
            if (i > 0)
            {
                Rep.Check(AreNeighbors8(R.Nodes[i - 1], R.Nodes[i]), FString::Printf(TEXT("%s : noeuds %d et %d pas voisins"), *Tag, i - 1, i));
                Rep.Check(R.Points[i].Z <= R.Points[i - 1].Z + 1.0e-3f, FString::Printf(TEXT("%s : le fond REMONTE au point %d"), *Tag, i));
            }
        }

        // Un noeud n'appartient qu'a une riviere, sauf le dernier point d'une confluence.
        const int32 OwnedCount = (R.EndReason == ERiverEnd::Confluence) ? N - 1 : N;
        for (int32 i = 0; i < OwnedCount; ++i)
        {
            if (const int32* Prev = NodeOwner.Find(R.Nodes[i]))
            {
                Rep.Check(false, FString::Printf(TEXT("%s : noeud (%d,%d) deja pris par la riviere #%d"), *Tag, R.Nodes[i].X, R.Nodes[i].Y, *Prev));
            }
            else
            {
                NodeOwner.Add(R.Nodes[i], r);
            }
        }

        if (R.EndReason == ERiverEnd::Confluence)
        {
            const bool bValid = RiversA.IsValidIndex(R.JoinRiver) && R.JoinRiver < r
                && RiversA[R.JoinRiver].Nodes.IsValidIndex(R.JoinPointIndex);
            Rep.Check(bValid, Tag + TEXT(" : confluence avec JoinRiver / JoinPointIndex invalides (ou riviere rejointe acceptee APRES)"));
            if (bValid && N > 0)
            {
                Rep.Check(RiversA[R.JoinRiver].Nodes[R.JoinPointIndex] == R.Nodes.Last(), Tag + TEXT(" : le dernier noeud n'est pas le point de jonction"));
            }
        }

        // Phase 7, si elle est faite.
        if (R.FlowM3s.Num() > 0)
        {
            Rep.Check(R.FlowM3s.Num() == N && R.WidthM.Num() == N && R.WaterDepthM.Num() == N && R.InflowM3s.Num() == N,
                Tag + TEXT(" : tableaux hydrauliques de mauvaise longueur"));
            if (R.FlowM3s.Num() == N && R.WidthM.Num() == N && R.WaterDepthM.Num() == N)
            {
                for (int32 i = 0; i < N; ++i)
                {
                    Rep.Check(R.FlowM3s[i] > 0.0f && (i == 0 || R.FlowM3s[i] >= R.FlowM3s[i - 1]), FString::Printf(TEXT("%s : debit nul ou decroissant au point %d"), *Tag, i));
                    Rep.Check(R.WidthM[i] >= P.MinWidthM - 1.0e-3f, FString::Printf(TEXT("%s : largeur < MinWidthM au point %d"), *Tag, i));
                    Rep.Check(R.WaterDepthM[i] > 0.0f, FString::Printf(TEXT("%s : profondeur d'eau nulle au point %d"), *Tag, i));
                }
            }
        }
    }

    // ---- 4) Troncons : valides, Id negatifs uniques, acceptes par FTerrainZoneSet::Build ----
    TSet<int32> Ids;
    for (const FTerrainZone& Z : ZonesA)
    {
        Rep.Check(Z.Type == ETerrainZoneType::RiverBed, FString::Printf(TEXT("zone %d : pas un RiverBed"), Z.Id));
        Rep.Check(Z.Id < 0, FString::Printf(TEXT("zone %d : Id non negatif (collision avec le journal)"), Z.Id));
        Rep.Check(!Ids.Contains(Z.Id), FString::Printf(TEXT("zone %d : Id en double"), Z.Id));
        Ids.Add(Z.Id);
        Rep.Check(Z.Points.Num() >= 2 && Z.Points.Num() <= P.MaxPointsPerZone, FString::Printf(TEXT("zone %d : %d point(s)"), Z.Id, Z.Points.Num()));
        Rep.Check(Z.BankSlope > 0.0f && Z.HalfWidth > 0.0f && Z.Falloff > 0.0f, FString::Printf(TEXT("zone %d : BankSlope, HalfWidth ou Falloff <= 0"), Z.Id));
    }
    if (ZonesA.Num() > 0)
    {
        int32 Rejected = 0;
        FTerrainZoneSet::Build(ZonesA, &Rejected);
        Rep.Check(Rejected == 0, FString::Printf(TEXT("FTerrainZoneSet::Build refuse %d troncon(s)"), Rejected));
    }
    else if (RiversA.Num() > 0)
    {
        Rep.Check(false, TEXT("des rivieres mais aucun troncon : MakeZones pas ecrite ou pas appelee dans GenerateAll ?"));
    }

    // ---- 5) Les troncons couvrent chaque riviere sans trou : nombre de points attendu ----
    int32 ExpectedPoints = 0;
    for (const FRiverTrace& R : RiversA)
    {
        const int32 N = R.Points.Num();
        if (N >= 2)
        {
            // Chaque troncon ajoute (MaxPointsPerZone - 1) points neufs, plus le point partage du debut.
            const int32 Segments = N - 1;
            const int32 Troncons = FMath::DivideAndRoundUp(Segments, P.MaxPointsPerZone - 1);
            ExpectedPoints += Segments + Troncons;
        }
    }
    int32 ZonePoints = 0;
    for (const FTerrainZone& Z : ZonesA)
    {
        ZonePoints += Z.Points.Num();
    }
    if (ZonesA.Num() > 0)
    {
        Rep.Check(ZonePoints == ExpectedPoints, FString::Printf(TEXT("troncons : %d points au total, %d attendus (Start = End, pas End + 1 ?)"), ZonePoints, ExpectedPoints));
    }

    UE_LOG(LogTemp, Display, TEXT("RIVER TEST | %d verification(s) reussie(s), %d echec(s) | %d riviere(s), %d troncon(s), checksum %08x | %d noeud(s) testes sous des zones"),
        Rep.Passed, Rep.Failed, RiversA.Num(), ZonesA.Num(), FRiverGenerator::Checksum(RiversA), ZoneDiffers);
}

// ============================================================================================
//  Commandes console Voxel.River.* (meme schema que Voxel.Zone.*)
// ============================================================================================
static void VoxelRiverCommand(const TArray<FString>& Args, UWorld* World, int32 Kind)
{
    if (!World)
    {
        return;
    }
    auto Arg = [&Args](int32 i, float Default) { return Args.IsValidIndex(i) ? FCString::Atof(*Args[i]) : Default; };
    auto ArgInt = [&Args](int32 i, int32 Default) { return Args.IsValidIndex(i) ? FCString::Atoi(*Args[i]) : Default; };
    for (TActorIterator<AChunckManager> It(World); It; ++It)
    {
        switch (Kind)
        {
        case 0: It->DebugSurveyTerrain(ArgInt(0, 200), Arg(1, 50.0f)); break;   // ta fonction (ChunckManager.cpp)
        case 1: It->DebugRiverProbe(); break;
        case 2: It->DebugRiverTrace(Args.IsValidIndex(0) && Args[0].Equals(TEXT("apply"), ESearchCase::IgnoreCase)); break;
        case 3: It->DebugRiverDraw(Arg(0, 10.0f), Arg(1, 60.0f)); break;
        case 4: It->DebugRiverInfo(); break;
        case 5: It->DebugRiverBench(FMath::RoundToInt32(Arg(0, 3.0f))); break;
        case 7: It->DebugGoToRiver(1);
        default: It->DebugRiverSelfTest(); break;
        }
        return;
    }
    UE_LOG(LogTemp, Warning, TEXT("RIVER | aucun AChunckManager dans ce monde"));
}

static FAutoConsoleCommandWithWorldAndArgs GRiverSurveyCommand(TEXT("Voxel.River.Survey"),
    TEXT("Mesure le terrain naturel autour du joueur. Args : points_par_cote (200) espacement_m (50)."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { VoxelRiverCommand(A, W, 0); }));
static FAutoConsoleCommandWithWorldAndArgs GRiverProbeCommand(TEXT("Voxel.River.Probe"),
    TEXT("Les 8 pentes sous le joueur et la direction de descente."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { VoxelRiverCommand(A, W, 1); }));
static FAutoConsoleCommandWithWorldAndArgs GRiverTraceCommand(TEXT("Voxel.River.Trace"),
    TEXT("Trace une riviere depuis le joueur. Arg optionnel : apply (ajoute les troncons au journal, serveur/standalone)."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { VoxelRiverCommand(A, W, 2); }));
static FAutoConsoleCommandWithWorldAndArgs GRiverDrawCommand(TEXT("Voxel.River.Draw"),
    TEXT("Dessine les rivieres generees. Args : rayon_km (10) duree_s (60)."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { VoxelRiverCommand(A, W, 3); }));
static FAutoConsoleCommandWithWorldAndArgs GRiverInfoCommand(TEXT("Voxel.River.Info"),
    TEXT("Bilan des rivieres generees : raisons de fin, debit et largeur de la plus longue, checksum."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { VoxelRiverCommand(A, W, 4); }));
static FAutoConsoleCommandWithWorldAndArgs GRiverBenchCommand(TEXT("Voxel.River.Bench"),
    TEXT("Mesure GenerateAll sur le game thread (gel volontaire). Arg : tours (3, max 20)."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { VoxelRiverCommand(A, W, 5); }));
static FAutoConsoleCommandWithWorldAndArgs GRiverSelfTestCommand(TEXT("Voxel.River.SelfTest"),
    TEXT("Verifie HeightAt, SlopeTo, FindSteepestDescent, le determinisme, les traces, l'hydraulique et les troncons."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { VoxelRiverCommand(A, W, 6); }));
static FAutoConsoleCommandWithWorldAndArgs GRiverGotoCommand(TEXT("Voxel.River.Goto"),
    TEXT("Teleporte le joueur au-dessus d'un point mouille d'une riviere generee. Arg : index (0)."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { VoxelRiverCommand(A, W, 7); }));