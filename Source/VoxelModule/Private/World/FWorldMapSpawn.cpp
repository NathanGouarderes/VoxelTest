#include "World/FWorldMapSpawn.h"
#include "World/WorldMapIntMath.h"

#include "Async/ParallelFor.h"
#include "HAL/PlatformTime.h"

// Espace de noms NOMME : en build unity, plusieurs .cpp partagent une unite de compilation.
namespace WorldMapSpawn
{
    using namespace WorldMapInt;

    /** Maximum glissant d'un champ d'octets sur 2R + 1 echantillons, le long des lignes ou des colonnes. Une ligne par tache. */
    void MaxFilterBytes(const uint8* In, uint8* Out, int32 N, int32 R, bool bAlongX)
    {
        ParallelFor(N, [In, Out, N, R, bAlongX](int32 Line)
            {
                for (int32 K = 0; K < N; ++K)
                {
                    uint8 Best = 0;
                    for (int32 Q = FMath::Max(0, K - R); Q <= FMath::Min(N - 1, K + R); ++Q)
                    {
                        const int64 Idx = bAlongX ? (int64)Line * N + Q : (int64)Q * N + Line;
                        Best = FMath::Max(Best, In[Idx]);
                    }
                    Out[bAlongX ? (int64)Line * N + K : (int64)K * N + Line] = Best;
                }
            });
    }

    /** Meme maximum glissant, sur des altitudes (int16). Sert au « relief en vue » : le plus haut point a R cases. */
    void MaxFilterInt16(const int16* In, int16* Out, int32 N, int32 R, bool bAlongX)
    {
        ParallelFor(N, [In, Out, N, R, bAlongX](int32 Line)
            {
                for (int32 K = 0; K < N; ++K)
                {
                    int16 Best = MIN_int16;
                    for (int32 Q = FMath::Max(0, K - R); Q <= FMath::Min(N - 1, K + R); ++Q)
                    {
                        const int64 Idx = bAlongX ? (int64)Line * N + Q : (int64)Q * N + Line;
                        Best = FMath::Max(Best, In[Idx]);
                    }
                    Out[bAlongX ? (int64)Line * N + K : (int64)K * N + Line] = Best;
                }
            });
    }

    /** Climats ou l'on peut apparaitre et batir sans lutter : temperes. */
    bool IsTemperate(uint8 Zone)
    {
        switch ((EWorldMapClimate)Zone)
        {
        case EWorldMapClimate::Mediterranean:
        case EWorldMapClimate::HumidSubtropical:
        case EWorldMapClimate::Oceanic:
        case EWorldMapClimate::HotContinental:
        case EWorldMapClimate::Continental:
            return true;
        default:
            return false;
        }
    }
}

bool FWorldMapSpawn::FindAndApplyAnchor(FWorldMap& Map, FWorldMapSpawnReport& OutReport)
{
    using namespace WorldMapSpawn;
    TRACE_CPUPROFILER_EVENT_SCOPE(WorldMap_Spawn);
    const double T0 = FPlatformTime::Seconds();
    OutReport = FWorldMapSpawnReport();

    const FWorldMapParams& MP = Map.GetParams();
    const FWorldMapSpawnParams& P = MP.Spawn;
    if (!P.bEnabled || !Map.IsAllocated())
    {
        Map.SetAnchorVox(0, 0);   // centre du domaine, comme avant la phase 6
        OutReport.Ms = (FPlatformTime::Seconds() - T0) * 1000.0;
        return Map.IsAllocated();
    }

    const int32 N = Map.GetSize(EWorldMapGrid::Macro);
    const int32 NR = Map.GetSize(EWorldMapGrid::Relief);
    const int64 ReliefM = MP.ReliefCellM;
    const int64 MacroM = MP.MacroCellM;
    const int64 SeaLevelCm = (int64)Map.GetSeaLevelVox() * Map.GetVoxelSizeCm();
    const uint8* HeightData = Map.GetFieldData(EWorldMapField::Height);
    const uint8* FlowData = Map.GetFieldData(EWorldMapField::FlowDir);
    const uint8* AreaData = Map.GetFieldData(EWorldMapField::DrainageArea);
    const uint8* LakeData = Map.GetFieldData(EWorldMapField::LakeId);
    const uint8* ZoneData = Map.GetFieldData(EWorldMapField::ClimateZone);

    auto HeightAt = [HeightData](int64 Idx) -> int64
        {
            int16 V = 0;
            FMemory::Memcpy(&V, HeightData + Idx * 2, 2);
            return V;
        };

    // 1) Distance a la mer sur la grille macro (1 km) : distance de chanfrein 3-4 (3 par pas droit, 4 en diagonale),
    //    deux balayages. Une cellule macro est en mer si l'echantillon de relief au meme endroit l'est.
    const int64 NumMacro = (int64)N * N;
    TArray<int32> SeaDist;
    SeaDist.SetNumUninitialized((int32)NumMacro);
    int32* SeaP = SeaDist.GetData();
    for (int32 J = 0; J < N; ++J)
    {
        for (int32 I = 0; I < N; ++I)
        {
            const int64 RI = FMath::Min<int64>((int64)I * MacroM / ReliefM, NR - 1);
            const int64 RJ = FMath::Min<int64>((int64)J * MacroM / ReliefM, NR - 1);
            SeaP[(int64)J * N + I] = FlowData[RJ * NR + RI] == WorldMapFlow::None ? 0 : MAX_int32 / 2;
        }
    }
    // Balayage direct (haut-gauche vers bas-droite), puis inverse : sequentiels, l'ordre est fixe.
    for (int32 J = 0; J < N; ++J)
    {
        for (int32 I = 0; I < N; ++I)
        {
            int32& D = SeaP[(int64)J * N + I];
            if (I > 0) D = FMath::Min(D, SeaP[(int64)J * N + I - 1] + 3);
            if (J > 0) D = FMath::Min(D, SeaP[(int64)(J - 1) * N + I] + 3);
            if (I > 0 && J > 0) D = FMath::Min(D, SeaP[(int64)(J - 1) * N + I - 1] + 4);
            if (I < N - 1 && J > 0) D = FMath::Min(D, SeaP[(int64)(J - 1) * N + I + 1] + 4);
        }
    }
    for (int32 J = N - 1; J >= 0; --J)
    {
        for (int32 I = N - 1; I >= 0; --I)
        {
            int32& D = SeaP[(int64)J * N + I];
            if (I < N - 1) D = FMath::Min(D, SeaP[(int64)J * N + I + 1] + 3);
            if (J < N - 1) D = FMath::Min(D, SeaP[(int64)(J + 1) * N + I] + 3);
            if (I < N - 1 && J < N - 1) D = FMath::Min(D, SeaP[(int64)(J + 1) * N + I + 1] + 4);
            if (I > 0 && J < N - 1) D = FMath::Min(D, SeaP[(int64)(J + 1) * N + I - 1] + 4);
        }
    }
    // Unites : 3 par pas macro -> km = D * MacroM / (3 * 1000).
    auto SeaKmAt = [SeaP, N, MacroM, ReliefM](int32 RI, int32 RJ) -> int64
        {
            const int64 MI = FMath::Min<int64>(((int64)RI * ReliefM + MacroM / 2) / MacroM, N - 1);
            const int64 MJ = FMath::Min<int64>(((int64)RJ * ReliefM + MacroM / 2) / MacroM, N - 1);
            return (int64)SeaP[MJ * N + MI] * MacroM / 3000;
        };

    // 2) Grande riviere a proximite : maximum glissant du code de surface drainee, sur RiverDistanceM.
    const int64 NumRelief = (int64)NR * NR;
    const int32 RiverR = (int32)FMath::Max<int64>(1, (int64)P.RiverDistanceM / ReliefM);
    const uint8 RiverCode = WorldMapFlow::EncodeAreaCells(FMath::Max<int64>(1, (int64)P.RiverAreaKm2 * 1000000 / (ReliefM * ReliefM)));
    TArray<uint8> NearRiver;
    TArray<uint8> Tmp;
    NearRiver.SetNumUninitialized((int32)NumRelief);
    Tmp.SetNumUninitialized((int32)NumRelief);
    MaxFilterBytes(AreaData, Tmp.GetData(), NR, RiverR, true);
    MaxFilterBytes(Tmp.GetData(), NearRiver.GetData(), NR, RiverR, false);
    Tmp.Empty();
    const uint8* NearP = NearRiver.GetData();

    // 2b) Relief en vue : altitude du plus haut point a moins de ReliefViewKm, sur la grille macro (1 km).
    //     Chaque case macro prend le maximum des echantillons de relief qu'elle couvre, puis maximum glissant
    //     (lignes, puis colonnes : un carre de cote 2R + 1, assez proche d'un cercle pour ce critere).
    TArray<int16> MacroMax;
    TArray<int16> InView;
    MacroMax.Init(MIN_int16, (int32)NumMacro);
    InView.SetNumUninitialized((int32)NumMacro);
    for (int32 J = 0; J < NR; ++J)
    {
        const int64 MJ = FMath::Min<int64>((int64)J * ReliefM / MacroM, N - 1);
        for (int32 I = 0; I < NR; ++I)
        {
            const int64 MI = FMath::Min<int64>((int64)I * ReliefM / MacroM, N - 1);
            int16& M = MacroMax[(int32)(MJ * N + MI)];
            M = FMath::Max<int16>(M, (int16)HeightAt((int64)J * NR + I));
        }
    }
    const int32 ViewR = (int32)FMath::Max<int64>(1, (int64)P.ReliefViewKm * 1000 / MacroM);
    {
        TArray<int16> TmpView;
        TmpView.SetNumUninitialized((int32)NumMacro);
        MaxFilterInt16(MacroMax.GetData(), TmpView.GetData(), N, ViewR, true);
        MaxFilterInt16(TmpView.GetData(), InView.GetData(), N, ViewR, false);
    }
    MacroMax.Empty();
    const int16* InViewP = InView.GetData();
    // Denivele demande, en unites de la carte (WorldMapHeightUnitCm) : arrondi au-dessus.
    const int64 MinReliefUnits = ((int64)P.MinReliefInViewM * 100 + WorldMapHeightUnitCm - 1) / WorldMapHeightUnitCm;

    // 3) Centre de l'ile : barycentre des echantillons de terre (sommes entieres, ordre fixe).
    int64 SumI = 0;
    int64 SumJ = 0;
    int64 Land = 0;
    for (int32 J = 0; J < NR; ++J)
    {
        for (int32 I = 0; I < NR; ++I)
        {
            if (FlowData[(int64)J * NR + I] != WorldMapFlow::None)
            {
                SumI += I;
                SumJ += J;
                ++Land;
            }
        }
    }
    if (Land == 0)
    {
        Map.SetAnchorVox(0, 0);
        OutReport.Ms = (FPlatformTime::Seconds() - T0) * 1000.0;
        return false;
    }
    const int64 CI = SumI / Land;
    const int64 CJ = SumJ / Land;

    // 4) Recherche, en relachant les conditions tant que rien ne passe.
    const int64 MinCm = (int64)P.MinAltitudeM * 100 + SeaLevelCm;
    const int64 MaxCm = (int64)P.MaxAltitudeM * 100 + SeaLevelCm;
    const int64 MaxStepCm = (int64)P.MaxSlopePct * ReliefM;   // pente (%) * pas (m) = denivele par pas (cm)
    TArray<int64> RowBest;
    TArray<int32> RowBestI;
    RowBest.SetNumUninitialized(NR);
    RowBestI.SetNumUninitialized(NR);
    // Niveaux : 0 = tout + relief en vue ; 1 = sans relief en vue ; 2 = sans riviere ; 3 = sans climat ;
    // 4 = sans distance a la mer ; 5 = la terre la plus proche du centre.
    for (int32 Level = 0; Level <= 5; ++Level)
    {
        ParallelFor(NR, [&](int32 J)
            {
                int64 Best = MAX_int64;
                int32 BestI = -1;
                for (int32 I = 1; I < NR - 1; ++I)
                {
                    const int64 Idx = (int64)J * NR + I;
                    if (FlowData[Idx] == WorldMapFlow::None || J == 0 || J == NR - 1)
                    {
                        continue;
                    }
                    if (Level < 5)
                    {
                        uint16 Lake = 0;
                        FMemory::Memcpy(&Lake, LakeData + Idx * 2, 2);
                        const int64 H = HeightAt(Idx);
                        const int64 HCm = H * WorldMapHeightUnitCm;
                        if (Lake != 0 || AreaData[Idx] >= RiverCode || HCm < MinCm || HCm > MaxCm)
                        {
                            continue;
                        }
                        const int64 Step = FMath::Max(
                            FMath::Max(FMath::Abs(HeightAt(Idx + 1) - H), FMath::Abs(HeightAt(Idx - 1) - H)),
                            FMath::Max(FMath::Abs(HeightAt(Idx + NR) - H), FMath::Abs(HeightAt(Idx - NR) - H)));
                        if (Step * WorldMapHeightUnitCm > MaxStepCm)
                        {
                            continue;
                        }
                        if (Level < 4 && SeaKmAt(I, J) < P.MinSeaDistanceKm)
                        {
                            continue;
                        }
                        if (Level < 3)
                        {
                            const int64 MI = FMath::Min<int64>(((int64)I * ReliefM + MacroM / 2) / MacroM, N - 1);
                            const int64 MJ = FMath::Min<int64>(((int64)J * ReliefM + MacroM / 2) / MacroM, N - 1);
                            if (!IsTemperate(ZoneData[MJ * N + MI]))
                            {
                                continue;
                            }
                        }
                        if (Level < 2 && NearP[Idx] < RiverCode)
                        {
                            continue;
                        }
                        if (Level < 1)
                        {
                            // Une montagne ou de hautes collines a l'horizon : sans elles, une plaine de la carte
                            // est plate jusqu'au bout de la vue.
                            const int64 MI = FMath::Min<int64>(((int64)I * ReliefM + MacroM / 2) / MacroM, N - 1);
                            const int64 MJ = FMath::Min<int64>(((int64)J * ReliefM + MacroM / 2) / MacroM, N - 1);
                            if ((int64)InViewP[MJ * N + MI] - H < MinReliefUnits)
                            {
                                continue;
                            }
                        }
                    }
                    const int64 D = (I - CI) * (I - CI) + (J - CJ) * (J - CJ);
                    if (D < Best)   // strict : a egalite, la premiere case de la ligne
                    {
                        Best = D;
                        BestI = I;
                    }
                }
                RowBest[J] = Best;
                RowBestI[J] = BestI;
            });
        // Reduction SEQUENTIELLE, dans l'ordre des lignes : meme gagnant quel que soit le nombre de threads.
        int64 Best = MAX_int64;
        for (int32 J = 0; J < NR; ++J)
        {
            if (RowBestI[J] >= 0 && RowBest[J] < Best)
            {
                Best = RowBest[J];
                OutReport.CellI = RowBestI[J];
                OutReport.CellJ = J;
                OutReport.bFound = true;
            }
        }
        if (OutReport.bFound)
        {
            OutReport.RelaxLevel = Level;
            break;
        }
    }
    if (!OutReport.bFound)
    {
        Map.SetAnchorVox(0, 0);
        OutReport.Ms = (FPlatformTime::Seconds() - T0) * 1000.0;
        return false;
    }

    // 5) Ancrage : position de l'echantillon depuis le centre du domaine, en voxels (pile sur un noeud de la grille).
    const int64 Cell = Map.GetCellVox(EWorldMapGrid::Relief);
    const int64 HalfVox = (int64)(NR - 1) * Cell / 2;
    OutReport.AnchorXVox = (int64)OutReport.CellI * Cell - HalfVox;
    OutReport.AnchorYVox = (int64)OutReport.CellJ * Cell - HalfVox;
    Map.SetAnchorVox(OutReport.AnchorXVox, OutReport.AnchorYVox);

    const int64 Idx = (int64)OutReport.CellJ * NR + OutReport.CellI;
    OutReport.AltitudeM = (int32)((HeightAt(Idx) * WorldMapHeightUnitCm - SeaLevelCm) / 100);
    OutReport.SeaDistanceKm = (int32)SeaKmAt(OutReport.CellI, OutReport.CellJ);
    OutReport.ClimateZone = Map.SampleNearest(EWorldMapField::ClimateZone, 0, 0);
    {
        const int64 MI = FMath::Min<int64>(((int64)OutReport.CellI * ReliefM + MacroM / 2) / MacroM, N - 1);
        const int64 MJ = FMath::Min<int64>(((int64)OutReport.CellJ * ReliefM + MacroM / 2) / MacroM, N - 1);
        OutReport.ReliefInViewM = (int32)(((int64)InViewP[MJ * N + MI] - HeightAt(Idx)) * WorldMapHeightUnitCm / 100);
    }
    OutReport.Ms = (FPlatformTime::Seconds() - T0) * 1000.0;
    return true;
}
