#include "World/FWorldMapGeology.h"
#include "World/FWorldMapClimate.h"
#include "World/WorldMapIntMath.h"
#include "WorldMapGridOps.h"

#include "Async/ParallelFor.h"
#include "HAL/PlatformTime.h"

// Espace de noms NOMME : en build unity, plusieurs .cpp partagent une unite de compilation.
namespace WorldMapGeo
{
    using namespace WorldMapInt;
    using namespace WorldMapGrid;

    constexpr int64 Km = 1000;
    // Sels du hasard de la phase 5 (phase 2 : 1000 a 2199, phase 3 : 3000 et 3001, phase 4 : 4000).
    constexpr uint32 SaltFacies = 5000;
    constexpr uint32 SaltCover = 5001;
    constexpr uint32 SaltPluton = 5002;
    constexpr uint32 SaltLava = 5003;
    constexpr uint32 SaltDitherX = 5004;
    constexpr uint32 SaltDitherY = 5005;
    constexpr uint32 SaltSoil = 5006;
    constexpr uint32 SaltBasement = 5007;
    constexpr uint32 SaltLayers = 5008;
    constexpr uint32 SaltDeposit = 5009;

    constexpr int64 DitherM = 1200;             // les champs macro sont lus a +-1,2 km pres : pas de marches de 1 km
    constexpr int64 DitherPeriodM = 4000;
    constexpr int64 OrogenSmoothKm = 40;        // portee d'une chaine sur son piemont (molasse)
    constexpr int64 MolasseQ16 = One16 / 6;     // piemont : la chaine voisine (lissee) depasse nettement le lieu meme
    constexpr int64 OrogenCoreQ16 = One16 / 4;  // au-dela, le socle est celui d'une chaine (schistes, gneiss, plutons)
    constexpr int64 RiftLavaM = 400;            // coulees de basalte dans le haut du remplissage d'un rift
    constexpr int64 CoastSandDepthM = 30;       // fond marin : sable jusqu'a 30 m de profondeur, vase au-dela
    constexpr int64 BeachMaxM = 4;              // plage : terre a moins de 4 m, au bord de la mer, pente douce
    constexpr int64 BeachMaxSlopePermil = 30;
    constexpr int64 DuneMaxSlopePermil = 20;
    constexpr int64 BareRockSlopePermil = 800;  // pente de 80 % et plus : roche nue
    constexpr int32 AlluviumRadius = 3;         // rayon (cases) de la recherche d'une grande riviere en contrebas

    /** Milieux de depot de la couverture sedimentaire. */
    enum EFacies : uint8
    {
        Carbonate = 0,   // plate-forme d'une mer chaude peu profonde
        Clastic = 1,     // deltas et rivages anciens
        Marl = 2,        // bassin plus profond (boues et marnes)
        Molasse = 3,     // debris arraches a une chaine voisine, accumules a son pied
    };

    /** Les trois couches de la couverture, de haut en bas, pour chaque milieu (ordre d'EFacies). */
    constexpr EWorldMapRock FaciesLayers[4][3] =
    {
        { EWorldMapRock::Limestone, EWorldMapRock::Shale, EWorldMapRock::Sandstone },
        { EWorldMapRock::Sandstone, EWorldMapRock::Shale, EWorldMapRock::Limestone },
        { EWorldMapRock::Shale, EWorldMapRock::Limestone, EWorldMapRock::Sandstone },
        { EWorldMapRock::Sandstone, EWorldMapRock::Shale, EWorldMapRock::Sandstone },
    };

    /**
     * Epaisseur relative du sol selon la roche en place (%), dans l'ordre d'EWorldMapRock : le calcaire se dissout
     * sans laisser grand-chose (sols minces), l'argilite et le basalte s'alterent en sols epais.
     */
    constexpr int32 SoilRockPct[(int32)EWorldMapRock::Count] = { 100, 130, 120, 100, 90, 110, 50, 110, 140, 100, 100, 100, 100 };

    FORCEINLINE int32 Read16(const uint8* Data, int64 Index)
    {
        int16 V = 0;
        FMemory::Memcpy(&V, Data + Index * 2, 2);
        return V;
    }

    FORCEINLINE uint32 ReadU16(const uint8* Data, int64 Index)
    {
        uint16 V = 0;
        FMemory::Memcpy(&V, Data + Index * 2, 2);
        return V;
    }

    /** Valeur tiree entre Lo et Hi (inclus en bas) pour la case (I, J). */
    FORCEINLINE int64 HashBetween(uint32 Seed, int64 I, int64 J, uint32 Salt, int64 Lo, int64 Hi)
    {
        return Lo + (int64)(Hash32(Seed, I, J, Salt) & 0xFFFFu) * (Hi - Lo) / 65536;
    }

    /**
     * Roche de la colonne a la profondeur DepthM (m sous l'enveloppe des sommets, exhumation comprise).
     * CoverM : epaisseur de la couverture ici ; OrogenQ16 : intensite de la chaine (0..One16) ; WX, WY : position (m).
     */
    EWorldMapRock ColumnRock(const FWorldMapGeologyParams& P, uint32 Seed, uint8 Crust, int64 DepthM, int64 CoverM,
        uint8 Facies, int64 OrogenQ16, int64 WX, int64 WY)
    {
        if (Crust == (uint8)EWorldMapCrust::Oceanic)
        {
            return EWorldMapRock::Basalt;
        }
        if (Crust == (uint8)EWorldMapCrust::VolcanicArc)
        {
            return DepthM < P.ArcLavaThicknessM ? EWorldMapRock::Andesite : EWorldMapRock::Granite;
        }
        const bool bRift = Crust == (uint8)EWorldMapCrust::Rift;
        if (DepthM < CoverM)
        {
            // Rift : coulees de basalte par plaques dans le haut du remplissage.
            if (bRift && DepthM < RiftLavaM && ValueNoiseQ15(Seed, SaltLava, WX, WY, 15 * Km) > 0)
            {
                return EWorldMapRock::Basalt;
            }
            // Limites des couches a 40 % et 72 % de la couverture, +-8 % (bruit lent) : les couches ondulent,
            // et une vallee les recoupe en bandes irregulieres.
            const int64 Jitter = (int64)FbmQ15(Seed, SaltLayers, WX, WY, 30 * Km, 2) * 16 / 100;   // +-8 % en Q16
            const int64 B1 = CoverM * (26214 + Jitter) / One16;
            const int64 B2 = CoverM * (47186 + Jitter) / One16;
            const int32 Layer = DepthM < B1 ? 0 : (DepthM < B2 ? 1 : 2);
            return FaciesLayers[bRift ? (int32)Clastic : (int32)Facies][Layer];
        }
        const int64 Below = DepthM - CoverM;
        if (OrogenQ16 > OrogenCoreQ16)
        {
            // Chaine de collision : plutons de granite (taches d'environ 25 km), sinon schistes puis gneiss.
            if (ValueNoiseQ15(Seed, SaltPluton, WX, WY, 25 * Km) > 16000)
            {
                return EWorldMapRock::Granite;
            }
            return Below < P.SchistThicknessM ? EWorldMapRock::Schist : EWorldMapRock::Gneiss;
        }
        // Socle d'un continent stable : granite et gneiss en grandes provinces.
        return FbmQ15(Seed, SaltBasement, WX, WY, 60 * Km, 2) > 0 ? EWorldMapRock::Granite : EWorldMapRock::Gneiss;
    }
}

// =====================================================================

const TCHAR* FWorldMapGeology::RockName(int32 Rock)
{
    switch ((EWorldMapRock)Rock)
    {
    case EWorldMapRock::None:      return TEXT("aucune");
    case EWorldMapRock::Basalt:    return TEXT("basalte");
    case EWorldMapRock::Andesite:  return TEXT("andesite");
    case EWorldMapRock::Granite:   return TEXT("granite");
    case EWorldMapRock::Gneiss:    return TEXT("gneiss");
    case EWorldMapRock::Schist:    return TEXT("schiste");
    case EWorldMapRock::Limestone: return TEXT("calcaire");
    case EWorldMapRock::Sandstone: return TEXT("gres");
    case EWorldMapRock::Shale:     return TEXT("argilite et marne");
    case EWorldMapRock::Alluvium:  return TEXT("alluvions");
    case EWorldMapRock::Till:      return TEXT("moraine");
    case EWorldMapRock::Sand:      return TEXT("sable");
    case EWorldMapRock::Mud:       return TEXT("vase");
    default:                       return TEXT("?");
    }
}

bool FWorldMapGeology::Build(FWorldMap& Map, FWorldMapGeologyReport& OutReport, FString& OutError)
{
    using namespace WorldMapGeo;
    TRACE_CPUPROFILER_EVENT_SCOPE(WorldMap_Geology);
    OutReport = FWorldMapGeologyReport();

    const FWorldMapParams& MP = Map.GetParams();
    const FWorldMapGeologyParams& P = MP.Geology;
    if (P.OrogenUpliftFullCentiMm <= P.OrogenUpliftMinCentiMm)
    {
        OutError = TEXT("OrogenUpliftFullCentiMm doit depasser OrogenUpliftMinCentiMm");
        return false;
    }
    const int32 N = Map.GetSize(EWorldMapGrid::Macro);
    const int32 NR = Map.GetSize(EWorldMapGrid::Relief);
    const int64 MacroM = MP.MacroCellM;
    const int64 ReliefM = MP.ReliefCellM;
    const int64 DomainM = (int64)MP.DomainSizeKm * Km;
    const int64 HalfM = DomainM / 2;                          // le coin sud-ouest est en (-HalfM, -HalfM)
    const int64 SeaLevelCm = (int64)Map.GetSeaLevelVox() * Map.GetVoxelSizeCm();
    const int32 NumMacro32 = N * N;
    const uint32 Seed = (uint32)Map.GetSeed();
    const FMacroGrid Grid{ N, MacroM, DomainM };

    const uint8* HeightData = Map.GetFieldData(EWorldMapField::Height);
    const uint8* FlowData = Map.GetFieldData(EWorldMapField::FlowDir);
    const uint8* AreaData = Map.GetFieldData(EWorldMapField::DrainageArea);
    const uint8* LakeData = Map.GetFieldData(EWorldMapField::LakeId);
    const uint8* CrustData = Map.GetFieldData(EWorldMapField::CrustType);
    const uint8* UpliftData = Map.GetFieldData(EWorldMapField::Uplift);
    const uint8* VolcanismData = Map.GetFieldData(EWorldMapField::Volcanism);
    const uint8* GlacierData = Map.GetFieldData(EWorldMapField::Glaciation);
    const uint8* ZoneData = Map.GetFieldData(EWorldMapField::ClimateZone);
    const uint8* TempData = Map.GetFieldData(EWorldMapField::Temperature);
    const uint8* PrecipData = Map.GetFieldData(EWorldMapField::Precipitation);
    uint8* RockData = Map.GetMutableFieldData(EWorldMapField::Rock);
    uint8* SoilData = Map.GetMutableFieldData(EWorldMapField::SoilDepth);

    // Altitude d'une case de relief au-dessus de la mer (m ; negative en mer et au fond des lacs profonds).
    auto AltitudeM = [HeightData, SeaLevelCm](int64 Idx) -> int64
        {
            return FloorDiv((int64)Read16(HeightData, Idx) * WorldMapHeightUnitCm - SeaLevelCm, 100);
        };

    // =================================================================
    // 1) Grille macro : enveloppe des sommets, chaines, couverture, milieux de depot, climat en int32.
    // =================================================================
    const double TMacro = FPlatformTime::Seconds();
    TArray<int32> Envelope;     // enveloppe lissee des sommets (m)
    TArray<int32> MeanH;        // altitude moyenne de la cellule (m) : reference de la temperature macro
    TArray<int32> Orogen;       // intensite de chaine (Q16)
    TArray<int32> OrogenSmooth; // la meme, lissee sur OrogenSmoothKm (influence sur le piemont)
    TArray<int32> Cover;        // epaisseur de la couverture sedimentaire (m)
    TArray<int32> Facies;       // milieu de depot (EFacies)
    TArray<int32> TempC;        // temperature (centiemes de degre) et pluie (mm/an), pour l'interpolation
    TArray<int32> RainMm;
    TArray<int32> RangeC;       // ecart ete-hiver (centiemes de degre)
    TArray<int32> Tmp;
    for (TArray<int32>* A : { &Envelope, &MeanH, &Orogen, &OrogenSmooth, &Cover, &Facies, &TempC, &RainMm, &RangeC, &Tmp })
    {
        A->SetNumUninitialized(NumMacro32);
    }
    // Pointeurs bruts : TArray s'indexe en int32, nos indices sont en int64.
    int32* EnvelopeP = Envelope.GetData();
    int32* MeanHP = MeanH.GetData();
    int32* OrogenP = Orogen.GetData();
    int32* OrogenSmoothP = OrogenSmooth.GetData();
    int32* CoverP = Cover.GetData();
    int32* FaciesP = Facies.GetData();
    int32* TempP = TempC.GetData();
    int32* RainP = RainMm.GetData();
    int32* RangeP = RangeC.GetData();
    const uint8* RangeData = Map.GetFieldData(EWorldMapField::TemperatureRange);
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(WorldMap_GeologyMacro);
        const int64 OrogenMin = P.OrogenUpliftMinCentiMm;
        const int64 OrogenFull = P.OrogenUpliftFullCentiMm;
        ParallelFor(N, [&](int32 J)
            {
                int32 R0J = 0;
                int32 R1J = 0;
                ReliefWindow(J, MacroM, ReliefM, NR, R0J, R1J);
                for (int32 I = 0; I < N; ++I)
                {
                    int32 R0I = 0;
                    int32 R1I = 0;
                    ReliefWindow(I, MacroM, ReliefM, NR, R0I, R1I);
                    int64 Highest = 0;
                    int64 Sum = 0;
                    int64 Count = 0;
                    for (int32 RJ = R0J; RJ <= R1J; ++RJ)
                    {
                        for (int32 RI = R0I; RI <= R1I; ++RI)
                        {
                            // En mer, la surface est la mer (0) : l'enveloppe ne descend pas sous l'eau.
                            const int64 Idx = (int64)RJ * NR + RI;
                            const int64 H = FlowData[Idx] == WorldMapFlow::None ? 0 : FMath::Max<int64>(AltitudeM(Idx), 0);
                            Highest = FMath::Max(Highest, H);
                            Sum += H;
                            ++Count;
                        }
                    }
                    const int64 M = (int64)J * N + I;
                    EnvelopeP[M] = (int32)Highest;
                    MeanHP[M] = (int32)FloorDiv(Sum, Count);
                    const int64 Uplift = Read16(UpliftData, M);
                    OrogenP[M] = CrustData[M] == (uint8)EWorldMapCrust::Oceanic ? 0 : (int32)RampQ16(Uplift, OrogenMin, OrogenFull);
                    TempP[M] = Read16(TempData, M);
                    RainP[M] = (int32)ReadU16(PrecipData, M);
                    RangeP[M] = (int32)RangeData[M] * 25;
                }
            });

        // Enveloppe : maximum glissant puis lissage, sur EnvelopeRadiusKm.
        const int32 RE = (int32)FMath::Max<int64>(1, (int64)P.EnvelopeRadiusKm * Km / MacroM);
        MaxFilterPass(EnvelopeP, Tmp.GetData(), N, RE, true);
        MaxFilterPass(Tmp.GetData(), EnvelopeP, N, RE, false);
        SmoothTwice(EnvelopeP, Tmp.GetData(), N, RE);

        // Influence des chaines sur leur piemont.
        FMemory::Memcpy(OrogenSmoothP, OrogenP, sizeof(int32) * NumMacro32);
        SmoothTwice(OrogenSmoothP, Tmp.GetData(), N, (int32)FMath::Max<int64>(1, OrogenSmoothKm * Km / MacroM));

        // Couverture et milieu de depot.
        const int64 FaciesPeriodM = FMath::Max<int64>((int64)P.FaciesPeriodKm * Km, 2);
        ParallelFor(N, [&](int32 J)
            {
                const int64 WY = (int64)J * MacroM - HalfM;
                for (int32 I = 0; I < N; ++I)
                {
                    const int64 M = (int64)J * N + I;
                    const int64 WX = (int64)I * MacroM - HalfM;
                    // Plus mince dans les chaines : charriee, puis erodee (-80 % au coeur d'une chaine pleine).
                    const int64 Noise = FbmQ15(Seed, SaltCover, WX, WY, FaciesPeriodM / 2, 3);
                    const int64 Base = (int64)P.CoverThicknessM + Noise * P.CoverNoiseM / 32768;
                    CoverP[M] = (int32)FMath::Max<int64>(0, Base * (One16 - 4 * (int64)OrogenP[M] / 5) / One16);

                    if ((int64)OrogenSmoothP[M] - OrogenP[M] > MolasseQ16)
                    {
                        FaciesP[M] = Molasse;
                    }
                    else
                    {
                        const int32 F = FbmQ15(Seed, SaltFacies, WX, WY, FaciesPeriodM, 3);
                        FaciesP[M] = F > 3000 ? Carbonate : (F < -5000 ? Marl : Clastic);
                    }
                }
            });
    }
    Tmp.Empty();
    OrogenSmooth.Empty();
    OutReport.MacroMs = (FPlatformTime::Seconds() - TMacro) * 1000.0;

    // =================================================================
    // 2) Grille de relief : roche en place, depots recents, sol. Chaque case est independante.
    // =================================================================
    const double TRelief = FPlatformTime::Seconds();
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(WorldMap_GeologyRelief);
        const uint8 AlluviumCode = WorldMapFlow::EncodeAreaCells(
            FMath::Max<int64>(1, (int64)P.AlluviumMinAreaKm2 * Km * Km / (ReliefM * ReliefM)));
        const int64 MaxRiseUnits = (int64)P.AlluviumMaxRiseM * 100 / WorldMapHeightUnitCm;
        const int64 TillMaxSlopePermil = (int64)P.TillMaxSlopePct * 10;
        const int64 Lapse = MP.Climate.LapseRateCentiCPerKm;

        // Temperature actuelle d'une case (macro interpolee, ramenee a l'altitude de la case).
        auto TemperatureAt = [&](int64 XM, int64 YM, int64 Hm) -> int64
            {
                return Grid.Bilinear(TempP, XM, YM) - FloorDiv(Lapse * (Hm - Grid.Bilinear(MeanHP, XM, YM)), 1000);
            };
        // Bilan glaciaire de la phase 4 en ce point (meme formule : FWorldMapClimate::GlacialBalanceCentiC).
        auto GlacialBalanceAt = [&](int64 XM, int64 YM, int64 WY, int64 Hm) -> int64
            {
                return FWorldMapClimate::GlacialBalanceCentiC(MP.Climate, FWorldMapClimate::LatitudeCentiDegAt(MP, WY),
                    TemperatureAt(XM, YM, Hm), Grid.Bilinear(RangeP, XM, YM), Grid.Bilinear(RainP, XM, YM));
            };

        // Grande riviere en contrebas, a moins de AlluviumRadius cases et AlluviumMaxRiseM : plaine d'inondation.
        auto IsFloodplain = [&](int32 I, int32 J, int64 HUnits) -> bool
            {
                for (int32 DJ = -AlluviumRadius; DJ <= AlluviumRadius; ++DJ)
                {
                    const int32 NJ = J + DJ;
                    if (NJ < 0 || NJ >= NR)
                    {
                        continue;
                    }
                    for (int32 DI = -AlluviumRadius; DI <= AlluviumRadius; ++DI)
                    {
                        const int32 NI = I + DI;
                        if (NI < 0 || NI >= NR)
                        {
                            continue;
                        }
                        const int64 NIdx = (int64)NJ * NR + NI;
                        if (FlowData[NIdx] == WorldMapFlow::None || AreaData[NIdx] < AlluviumCode)
                        {
                            continue;
                        }
                        const int64 Rise = HUnits - Read16(HeightData, NIdx);
                        if (Rise >= 0 && Rise <= MaxRiseUnits)
                        {
                            return true;
                        }
                    }
                }
                return false;
            };

        ParallelFor(NR, [&](int32 J)
            {
                const int64 YM = (int64)J * ReliefM;
                const int64 WY = YM - HalfM;
                for (int32 I = 0; I < NR; ++I)
                {
                    const int64 Idx = (int64)J * NR + I;
                    const int64 Hm = AltitudeM(Idx);
                    if (FlowData[Idx] == WorldMapFlow::None)
                    {
                        // Fond marin : sable pres de la cote, vase au-dela. Pas de sol.
                        RockData[Idx] = (uint8)(-Hm <= CoastSandDepthM ? EWorldMapRock::Sand : EWorldMapRock::Mud);
                        SoilData[Idx] = 0;
                        continue;
                    }
                    const int64 XM = (int64)I * ReliefM;
                    const int64 WX = XM - HalfM;
                    const int64 HUnits = Read16(HeightData, Idx);

                    // Champs macro categoriels, lus au plus proche avec un decalage de +-1,2 km (bruit lent) :
                    // les limites de croute et de milieu de depot ondulent au lieu de suivre la grille de 1 km.
                    const int64 DX = (int64)ValueNoiseQ15(Seed, SaltDitherX, WX, WY, DitherPeriodM) * DitherM / 32768;
                    const int64 DY = (int64)ValueNoiseQ15(Seed, SaltDitherY, WX, WY, DitherPeriodM) * DitherM / 32768;
                    const int64 M = (int64)Grid.Nearest(YM + DY) * N + Grid.Nearest(XM + DX);
                    const uint8 Crust = CrustData[M];
                    const uint8 Volcanism = VolcanismData[M];
                    const uint8 Glacier = GlacierData[M];
                    const uint8 Zone = ZoneData[M];

                    // Pente (pour mille) du sol : plus forte des deux differences centrees. Une case de mer compte
                    // au niveau de la mer (le fond marin ne fait pas la pente d'une plage).
                    const int64 SeaUnits = FloorDiv(SeaLevelCm, WorldMapHeightUnitCm);
                    auto HeightAt = [HeightData, FlowData, NR, SeaUnits](int32 CI, int32 CJ) -> int64
                        {
                            const int64 NIdx = (int64)FMath::Clamp(CJ, 0, NR - 1) * NR + FMath::Clamp(CI, 0, NR - 1);
                            const int64 H = Read16(HeightData, NIdx);
                            return FlowData[NIdx] == WorldMapFlow::None ? FMath::Max(H, SeaUnits) : H;
                        };
                    const int64 DZ = FMath::Max(FMath::Abs(HeightAt(I + 1, J) - HeightAt(I - 1, J)), FMath::Abs(HeightAt(I, J + 1) - HeightAt(I, J - 1)));
                    const int64 SlopePermil = DZ * WorldMapHeightUnitCm * 10 / (2 * ReliefM);

                    // Roche en place a la profondeur d'exhumation.
                    const int64 Orogen = Grid.Bilinear(OrogenP, XM, YM);
                    const int64 DepthM = FMath::Max<int64>(0, Grid.Bilinear(EnvelopeP, XM, YM) - Hm)
                        + Orogen * P.OrogenExhumationM / One16;
                    EWorldMapRock Rock = ColumnRock(P, Seed, Crust, DepthM, Grid.Bilinear(CoverP, XM, YM), (uint8)FaciesP[M], Orogen, WX, WY);

                    // Depots recents, du plus prioritaire au moins prioritaire. DepositDm : leur epaisseur (10 cm).
                    int64 DepositDm = -1;
                    bool bBeach = false;
                    if (HUnits <= (BeachMaxM * 100 + SeaLevelCm) / WorldMapHeightUnitCm && SlopePermil <= BeachMaxSlopePermil)
                    {
                        for (int32 D = 0; D < 8 && !bBeach; D += 2)   // quatre voisins droits
                        {
                            const int32 NI = I + WorldMapFlow::DX[D];
                            const int32 NJ = J + WorldMapFlow::DY[D];
                            bBeach = NI < 0 || NJ < 0 || NI >= NR || NJ >= NR || FlowData[(int64)NJ * NR + NI] == WorldMapFlow::None;
                        }
                    }
                    if (ReadU16(LakeData, Idx) != 0)
                    {
                        Rock = EWorldMapRock::Alluvium;                                  // fond de lac : limons
                        DepositDm = HashBetween(Seed, I, J, SaltDeposit, 40, 100);
                    }
                    else if (IsFloodplain(I, J, HUnits))
                    {
                        Rock = EWorldMapRock::Alluvium;                                  // plaine d'inondation, delta
                        DepositDm = HashBetween(Seed, I, J, SaltDeposit, 40, 120);
                    }
                    else if (bBeach)
                    {
                        Rock = EWorldMapRock::Sand;                                      // plage
                        DepositDm = HashBetween(Seed, I, J, SaltDeposit, 20, 40);
                    }
                    else if (Volcanism >= P.LavaSurfaceVolcanism)
                    {
                        // Laves recentes (cones et leurs coulees) : fluides (basalte) sur une croute mince, oceanique
                        // ou de rift ; visqueuses (andesite) sur une croute epaisse, au-dessus d'une subduction.
                        const bool bThin = Crust == (uint8)EWorldMapCrust::Oceanic || Crust == (uint8)EWorldMapCrust::Rift;
                        Rock = bThin ? EWorldMapRock::Basalt : EWorldMapRock::Andesite;
                    }
                    else if ((Zone == (uint8)EWorldMapClimate::HotDesert || Zone == (uint8)EWorldMapClimate::ColdDesert)
                        && SlopePermil <= DuneMaxSlopePermil && Rock == EWorldMapRock::Sandstone)
                    {
                        Rock = EWorldMapRock::Sand;                                      // dunes nees du gres
                        DepositDm = HashBetween(Seed, I, J, SaltDeposit, 50, 150);
                    }
                    else if (Glacier > 0 && SlopePermil <= TillMaxSlopePermil && GlacialBalanceAt(XM, YM, WY, Hm) < 0)
                    {
                        // Moraine : la ou la glace FONDAIT (sous l'ancienne ligne d'equilibre) ; plus haut, la glace
                        // s'accumulait et a decape la roche.
                        Rock = EWorldMapRock::Till;                                      // moraine des anciens glaciers
                        DepositDm = HashBetween(Seed, I, J, SaltDeposit, 20, 80);
                    }

                    int64 SoilDm = DepositDm;
                    if (DepositDm < 0)
                    {
                        // Alteration : temperature ramenee a l'altitude de la case, pluie interpolee.
                        const int64 T = TemperatureAt(XM, YM, Hm);
                        const int64 Rain = FMath::Max<int64>(0, Grid.Bilinear(RainP, XM, YM));
                        // 20 cm + pluie x (T + 10 C) / 400 : environ 65 cm en climat oceanique, 2,5 m sous les tropiques ;
                        // reduit en climat sec (moins de 400 mm), aminci par la pente.
                        int64 Cm = 20 + Rain * FMath::Max<int64>(0, T + 1000) / 40000;
                        Cm = Cm * FMath::Min<int64>(One16, Rain * One16 / 400) / One16;
                        Cm = Cm * 1000 / (1000 + 2 * SlopePermil);
                        Cm = Cm * SoilRockPct[(int32)Rock] / 100;
                        if (Glacier > 0)
                        {
                            Cm = Cm * 40 / 100;   // les glaciers ont decape le sol ; il ne s'est reforme qu'en partie
                        }
                        Cm = Cm * HashBetween(Seed, I, J, SaltSoil, 75, 125) / 100;
                        SoilDm = SlopePermil >= BareRockSlopePermil ? 0 : Cm / 10;
                    }
                    RockData[Idx] = (uint8)Rock;
                    SoilData[Idx] = (uint8)FMath::Clamp<int64>(SoilDm * P.SoilScalePct / 100, 0, 255);
                }
            });
    }
    OutReport.ReliefMs = (FPlatformTime::Seconds() - TRelief) * 1000.0;
    OutReport.bComputed = true;

    ComputeFieldStats(Map, OutReport);
    return true;
}

void FWorldMapGeology::ComputeFieldStats(const FWorldMap& Map, FWorldMapGeologyReport& InOutReport)
{
    using namespace WorldMapGeo;
    TRACE_CPUPROFILER_EVENT_SCOPE(WorldMap_GeologyStats);
    const int32 NR = Map.GetSize(EWorldMapGrid::Relief);
    const uint8* FlowData = Map.GetFieldData(EWorldMapField::FlowDir);
    const uint8* RockData = Map.GetFieldData(EWorldMapField::Rock);
    const uint8* SoilData = Map.GetFieldData(EWorldMapField::SoilDepth);

    for (int32 R = 0; R < (int32)EWorldMapRock::Count; ++R)
    {
        InOutReport.RockCells[R] = 0;
    }
    int64 Land = 0;
    int64 SoilSum = 0;
    int32 SoilMax = 0;
    for (int64 Idx = 0; Idx < (int64)NR * NR; ++Idx)
    {
        if (FlowData[Idx] == WorldMapFlow::None)
        {
            continue;
        }
        ++Land;
        if (RockData[Idx] < (uint8)EWorldMapRock::Count)
        {
            ++InOutReport.RockCells[RockData[Idx]];
        }
        SoilSum += SoilData[Idx];
        SoilMax = FMath::Max<int32>(SoilMax, SoilData[Idx]);
    }
    InOutReport.LandCells = Land;
    InOutReport.MeanSoilDm = Land > 0 ? (int32)(SoilSum / Land) : 0;
    InOutReport.MaxSoilDm = SoilMax;
}
