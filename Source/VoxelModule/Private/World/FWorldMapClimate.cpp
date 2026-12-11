#include "World/FWorldMapClimate.h"
#include "World/FWorldMapHydrology.h"
#include "World/WorldMapIntMath.h"

#include "Async/ParallelFor.h"
#include "HAL/PlatformTime.h"

// Espace de noms NOMME : en build unity, plusieurs .cpp partagent une unite de compilation.
namespace WorldMapClim
{
    using namespace WorldMapInt;

    constexpr int64 Km = 1000;
    constexpr int64 MetersPerDegree = 111320;   // longueur d'un degre de latitude (m), comme AWorldClock
    constexpr int64 SecondsPerYear = 31557600;  // annee julienne (365,25 jours)
    constexpr uint32 SaltWind = 4000;           // sels de la phase 4 (phase 2 : 1000 a 2199, phase 3 : 3000 et 3001)
    constexpr int64 SeaFullFactor = 2;          // remontee du vent arretee apres 2 x SeaRechargeKm de mer continue
    constexpr int64 IceThicknessDiv = 6;        // Glaciation = racine(flux de glace) / IceThicknessDiv, borne a 255
    constexpr int32 MaxIceFlux = MAX_int32 / 2; // flux de glace sature (Glaciation vaut deja 255 bien avant)
    constexpr int64 LeeFloorPct = 25;           // sous le vent, il reste au moins ce pourcentage de la pluie de fond

    // ---- Tables par latitude : une valeur tous les 10 degres de |latitude|, de 0 a 90 ----
    // Temperature moyenne annuelle au niveau de la mer (centiemes de degre) sur une cote OCEANIQUE au vent
    // (Lisbonne 17 C vers 39 degres, Brest 12 C vers 48, Bergen 8 C vers 60, Tromso 3 C vers 70).
    constexpr int32 SeaTempCentiC[10] = { 2700, 2700, 2500, 2000, 1550, 1050, 600, 100, -800, -1800 };
    // Baisse de la moyenne annuelle au coeur d'un continent (centiemes de degre) : l'hiver y pese plus que l'ete
    // (vers 50 degres : Brest 12 C, Kiev 8 C, Winnipeg 3 C). Multipliee par la continentalite.
    constexpr int32 ContinentalDropCentiC[10] = { 0, 0, 0, 200, 500, 800, 1000, 1000, 800, 500 };
    // Ecart annuel (mois le plus chaud - mois le plus froid, centiemes de degre) : cote au vent, puis coeur de continent.
    constexpr int32 RangeMaritimeCentiC[10] = { 100, 250, 400, 700, 1000, 1300, 1600, 2000, 2400, 2800 };
    constexpr int32 RangeContinentalCentiC[10] = { 300, 800, 1400, 2200, 3000, 3800, 4400, 4800, 5000, 5000 };
    // Pluie de fond relative (%) : equateur tres humide, deserts subtropicaux vers 30 degres, fronts des latitudes moyennes.
    constexpr int32 PrecipLatPct[10] = { 220, 170, 80, 45, 90, 105, 95, 60, 35, 25 };

    // sin(K x 360 / 256 degres) en Q15, K = 0..64 (un quart de tour). Constantes : aucun flottant a l'execution.
    constexpr int32 QuarterSineQ15[65] = {
        0, 804, 1608, 2410, 3212, 4011, 4808, 5602, 6393, 7179, 7962, 8739, 9512, 10278, 11039, 11793,
        12539, 13279, 14010, 14732, 15446, 16151, 16846, 17530, 18204, 18868, 19519, 20159, 20787, 21403, 22005, 22594,
        23170, 23731, 24279, 24811, 25329, 25832, 26319, 26790, 27245, 27683, 28105, 28510, 28898, 29268, 29621, 29956,
        30273, 30571, 30852, 31113, 31356, 31580, 31785, 31971, 32137, 32285, 32412, 32521, 32609, 32678, 32728, 32757,
        32767 };

    /** Sinus en Q15 de l'angle A (256 = un tour). */
    FORCEINLINE int32 SinQ15(int32 A)
    {
        A &= 255;
        if (A <= 64)
        {
            return QuarterSineQ15[A];
        }
        if (A <= 128)
        {
            return QuarterSineQ15[128 - A];
        }
        if (A <= 192)
        {
            return -QuarterSineQ15[A - 128];
        }
        return -QuarterSineQ15[256 - A];
    }

    /** Cosinus en Q15 de l'angle A (256 = un tour). */
    FORCEINLINE int32 CosQ15(int32 A)
    {
        return SinQ15(A + 64);
    }

    /**
     * Angle (256 = un tour, 0 = +X, sens inverse des aiguilles d'une montre) du vecteur (U, V), en entiers :
     * on ramene le vecteur dans le premier quadrant par quarts de tour, puis on cherche par dichotomie
     * la direction de la table la plus proche. (0, 0) donne 0.
     */
    int32 Angle256(int64 U, int64 V)
    {
        if (U == 0 && V == 0)
        {
            return 0;
        }
        int32 Base = 0;
        while (!(U > 0 && V >= 0))
        {
            // Rotation d'un quart de tour en arriere : (U, V) -> (V, -U). Au plus trois fois.
            const int64 T = U;
            U = V;
            V = -T;
            Base += 64;
        }
        // Plus grand K de [0, 64] tel que le vecteur soit a gauche de (ou sur) la direction K : produit vectoriel >= 0.
        int32 Lo = 0;
        int32 Hi = 64;
        while (Lo < Hi)
        {
            const int32 Mid = (Lo + Hi + 1) / 2;
            if ((int64)CosQ15(Mid) * V - (int64)SinQ15(Mid) * U >= 0)
            {
                Lo = Mid;
            }
            else
            {
                Hi = Mid - 1;
            }
        }
        // K ou K + 1 : le plus proche est celui qui a le plus grand produit scalaire.
        int32 K = Lo;
        if (K < 64)
        {
            const int64 D0 = (int64)CosQ15(K) * U + (int64)SinQ15(K) * V;
            const int64 D1 = (int64)CosQ15(K + 1) * U + (int64)SinQ15(K + 1) * V;
            K += D1 > D0 ? 1 : 0;
        }
        return (Base + K) & 255;
    }

    /** Interpolation lineaire dans une table par latitude (voir plus haut), a |latitude| = AbsLatCenti (centiemes de degre). */
    int64 LatTable(const int32 (&Table)[10], int64 AbsLatCenti)
    {
        const int64 L = FMath::Clamp<int64>(AbsLatCenti, 0, 9000);
        const int64 I = FMath::Min<int64>(L / 1000, 8);
        return Table[I] + FloorDiv((int64)(Table[I + 1] - Table[I]) * (L - I * 1000), 1000);
    }

    /** Rampe lineaire de 0 (V <= A) a One16 (V >= B), A < B. */
    FORCEINLINE int64 RampQ16(int64 V, int64 A, int64 B)
    {
        return ClampQ16((V - A) * One16 / (B - A));
    }

    /** Division arrondie vers le haut (B > 0). */
    FORCEINLINE int64 CeilDiv(int64 A, int64 B)
    {
        return -FloorDiv(-A, B);
    }

    FORCEINLINE void Write16(uint8* Data, int64 Index, int64 Value)
    {
        const int16 V = (int16)FMath::Clamp<int64>(Value, MIN_int16, MAX_int16);
        FMemory::Memcpy(Data + Index * 2, &V, 2);
    }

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

    FORCEINLINE void WriteU16(uint8* Data, int64 Index, int64 Value)
    {
        const uint16 V = (uint16)FMath::Clamp<int64>(Value, 0, 65535);
        FMemory::Memcpy(Data + Index * 2, &V, 2);
    }

    /** Grille macro vue en metres : N echantillons, un tous les CellM, de 0 a DomainM (coin sud-ouest = 0). */
    struct FMacroGrid
    {
        int32 N = 0;
        int64 CellM = 1000;
        int64 DomainM = 0;

        /** Indice de l'echantillon le plus proche de la coordonnee XM (m), borne a la grille. */
        int32 Nearest(int64 XM) const
        {
            return (int32)FMath::Clamp<int64>(FloorDiv(XM + CellM / 2, CellM), 0, N - 1);
        }

        /** Interpolation bilineaire (entiers) du tableau A au point (XM, YM), en m. Hors domaine : bord. */
        int64 Bilinear(const int32* A, int64 XM, int64 YM) const
        {
            const int64 FX = FMath::Clamp<int64>(XM, 0, DomainM);
            const int64 FY = FMath::Clamp<int64>(YM, 0, DomainM);
            const int32 I = (int32)FMath::Min<int64>(FX / CellM, N - 2);
            const int32 J = (int32)FMath::Min<int64>(FY / CellM, N - 2);
            const int64 TX = ClampQ16((FX - I * CellM) * One16 / CellM);
            const int64 TY = ClampQ16((FY - J * CellM) * One16 / CellM);
            const int64 V00 = A[(int64)J * N + I];
            const int64 V10 = A[(int64)J * N + I + 1];
            const int64 V01 = A[(int64)(J + 1) * N + I];
            const int64 V11 = A[(int64)(J + 1) * N + I + 1];
            const int64 Bottom = V00 + FloorDiv((V10 - V00) * TX, One16);
            const int64 Top = V01 + FloorDiv((V11 - V01) * TX, One16);
            return Bottom + FloorDiv((Top - Bottom) * TY, One16);
        }
    };

    /**
     * Moyenne glissante sur 2R + 1 echantillons, le long des lignes (bAlongX) ou des colonnes. Bords : fenetre
     * coupee. Chaque ligne est independante : parallele sans dependre de l'ordre des threads.
     */
    void BoxBlurPass(const int32* In, int32* Out, int32 N, int32 R, bool bAlongX)
    {
        ParallelFor(N, [In, Out, N, R, bAlongX](int32 Line)
            {
                auto Index = [N, Line, bAlongX](int32 K) -> int64
                    {
                        return bAlongX ? (int64)Line * N + K : (int64)K * N + Line;
                    };
                TArray<int64> Prefix;
                Prefix.SetNumUninitialized(N + 1);
                Prefix[0] = 0;
                for (int32 K = 0; K < N; ++K)
                {
                    Prefix[K + 1] = Prefix[K] + In[Index(K)];
                }
                for (int32 K = 0; K < N; ++K)
                {
                    const int32 Lo = FMath::Max(0, K - R);
                    const int32 Hi = FMath::Min(N - 1, K + R);
                    Out[Index(K)] = (int32)FloorDiv(Prefix[Hi + 1] - Prefix[Lo], Hi - Lo + 1);
                }
            });
    }

    /**
     * Vent de la circulation generale a la latitude LatCenti : vecteur (cm/s) VERS ou souffle le vent.
     * Hemisphere nord : alizes de nord-est (vers le sud-ouest), vents d'ouest-sud-ouest (vers l'est-nord-est),
     * vents d'est polaires (vers l'ouest-sud-ouest). Hemisphere sud : symetrique (angle oppose).
     * Entre deux regimes (+-5 degres autour de 30 et 60), la direction TOURNE au lieu de passer par zero : par le
     * sud vers 30 degres (flanc est de l'anticyclone subtropical), par le nord vers 60 (flanc est de la depression
     * subpolaire). Un melange de vecteurs opposes donnerait une ligne nette de calme et de pluie, qui se verrait.
     * La vitesse baisse de moitie au milieu de chaque passage (calmes). OutWestQ16 = poids des vents d'ouest (0..One16).
     */
    void ZonalWind(int64 LatCenti, int64& OutU, int64& OutV, int64& OutWestQ16)
    {
        const int64 A = FMath::Abs(LatCenti);
        // Angles deroules (256 = un tour) : alizes -96 (= 160), vents d'ouest 16, vents d'est polaires 144.
        const int64 ToWest = RampQ16(A, 2500, 3500);     // 0 : alizes, 1 : vents d'ouest
        const int64 ToPolar = RampQ16(A, 5500, 6500);    // 0 : vents d'ouest, 1 : vents d'est polaires
        const int64 Angle = A < 4500
            ? -96 + FloorDiv(112 * ToWest, One16)
            : 16 + FloorDiv(128 * ToPolar, One16);
        const int64 Speed = A < 4500
            ? 700 + FloorDiv(100 * ToWest, One16)
            : 800 - FloorDiv(200 * ToPolar, One16);
        // Creux de vitesse : 1 - 0,5 x (cloche centree au milieu du passage).
        const int64 Mid = A < 4500 ? ToWest : ToPolar;
        const int64 Calm = 4 * Mid * (One16 - Mid) / One16;      // 0 aux bords, One16 au milieu
        const int64 SpeedCm = Speed - Speed * Calm / (2 * One16);
        const int32 Signed = (int32)(LatCenti >= 0 ? Angle : -Angle);
        OutU = FloorDiv((int64)CosQ15(Signed) * SpeedCm, 32768);
        OutV = FloorDiv((int64)SinQ15(Signed) * SpeedCm, 32768);
        OutWestQ16 = A < 4500 ? ToWest : One16 - ToPolar;
    }

    /** Fenetre des cases de relief rattachees a l'echantillon macro d'indice C : celles a moins d'une demi-maille. */
    void ReliefWindow(int64 C, int64 MacroM, int64 ReliefM, int32 NR, int32& OutLo, int32& OutHi)
    {
        const int64 CenterM = C * MacroM;
        OutLo = (int32)FMath::Clamp<int64>(CeilDiv(CenterM - MacroM / 2, ReliefM), 0, NR - 1);
        OutHi = (int32)FMath::Clamp<int64>(CeilDiv(CenterM + MacroM / 2, ReliefM) - 1, 0, NR - 1);
        OutHi = FMath::Max(OutHi, OutLo);
    }

    /**
     * Zone de Koppen simplifiee. T = moyenne annuelle, Range = ecart ete-hiver (centiemes de degre), Rain = mm/an,
     * AbsLat = |latitude| (centiemes de degre), WestQ16 = poids des vents d'ouest, ContQ16 = continentalite.
     */
    uint8 ClassifyZone(int64 T, int64 Range, int64 Rain, int64 AbsLat, int64 WestQ16, int64 ContQ16)
    {
        const int64 Hot = T + Range / 2;    // moyenne du mois le plus chaud
        const int64 Cold = T - Range / 2;   // moyenne du mois le plus froid
        if (Hot < 1000)
        {
            return (uint8)(Hot < 0 ? EWorldMapClimate::IceCap : EWorldMapClimate::Tundra);
        }
        // Seuil d'aridite de Koppen pour une pluie repartie sur l'annee : 20 x T(C) + 140 mm.
        const int64 DryMm = FMath::Max<int64>(0, FloorDiv(20 * T, 100) + 140);
        if (Rain < DryMm)
        {
            const bool bHot = T >= 1800;
            if (Rain < DryMm / 2)
            {
                return (uint8)(bHot ? EWorldMapClimate::HotDesert : EWorldMapClimate::ColdDesert);
            }
            return (uint8)(bHot ? EWorldMapClimate::HotSteppe : EWorldMapClimate::ColdSteppe);
        }
        if (Cold >= 1800)
        {
            return (uint8)(Rain >= 1800 ? EWorldMapClimate::TropicalRainforest : EWorldMapClimate::TropicalSavanna);
        }
        if (Cold > 0)
        {
            // Ete sec (approche) : entre 30 et 45 degres, l'anticyclone subtropical remonte en ete et coupe la pluie
            // des cotes exposees aux vents d'ouest (Californie, Portugal, Provence). La carte n'a pas de saisons :
            // on retient les vents d'ouest, une faible continentalite et une pluie moderee, avec un seuil de pluie qui
            // baisse vers le pole (1100 mm a 38 degres, 0 a 46) : la limite suit les courbes de pluie, pas un parallele.
            const int64 SummerDryQ16 = One16 - RampQ16(AbsLat, 3800, 4600);
            if (AbsLat >= 3000 && WestQ16 > One16 / 2 && ContQ16 < One16 / 2 && Rain < 1100 * SummerDryQ16 / One16)
            {
                return (uint8)EWorldMapClimate::Mediterranean;
            }
            return (uint8)(Hot >= 2200 ? EWorldMapClimate::HumidSubtropical : EWorldMapClimate::Oceanic);
        }
        if (Hot >= 2200)
        {
            return (uint8)EWorldMapClimate::HotContinental;
        }
        return (uint8)(Hot >= 1500 ? EWorldMapClimate::Continental : EWorldMapClimate::Subarctic);
    }

    /**
     * Evaporation reelle annuelle (mm) d'apres Turc (1954) : E = P / racine(0,9 + (P / L)^2),
     * L = 300 + 25 T + 0,05 T^3 (T en degres). Ici T en centiemes de degre ; L borne a 50 mm (froid).
     */
    int64 TurcLmm(int64 TCenti)
    {
        return FMath::Max<int64>(50, 300 + FloorDiv(25 * TCenti, 100) + FloorDiv(5 * TCenti * TCenti * TCenti, 100000000));
    }

    int64 TurcEvaporationMm(int64 RainMm, int64 TCenti)
    {
        if (RainMm <= 0)
        {
            return 0;
        }
        const int64 L = TurcLmm(TCenti);
        const int64 X = RainMm * One16 / L;                  // P / L en Q16
        const int64 D = 58982 + X * X / One16;               // 0,9 + (P / L)^2 en Q16 (0,9 = 58982 / 65536)
        const int64 S = FMath::Max<int64>(1, ISqrt(D * One16));   // racine en Q16
        return FMath::Min<int64>(RainMm, RainMm * One16 / S);
    }
}

// =====================================================================

int32 FWorldMapClimate::LatitudeCentiDegAt(const FWorldMapParams& Params, int64 YM)
{
    using namespace WorldMapClim;
    return (int32)FMath::Clamp<int64>(Params.Climate.CenterLatitudeCentiDeg + FloorDiv(YM * 100, MetersPerDegree), -9000, 9000);
}

const TCHAR* FWorldMapClimate::ZoneName(int32 Zone)
{
    switch ((EWorldMapClimate)Zone)
    {
    case EWorldMapClimate::None:               return TEXT("mer");
    case EWorldMapClimate::TropicalRainforest: return TEXT("tropical humide");
    case EWorldMapClimate::TropicalSavanna:    return TEXT("savane");
    case EWorldMapClimate::HotDesert:          return TEXT("desert chaud");
    case EWorldMapClimate::ColdDesert:         return TEXT("desert froid");
    case EWorldMapClimate::HotSteppe:          return TEXT("steppe chaude");
    case EWorldMapClimate::ColdSteppe:         return TEXT("steppe froide");
    case EWorldMapClimate::Mediterranean:      return TEXT("mediterraneen");
    case EWorldMapClimate::HumidSubtropical:   return TEXT("subtropical humide");
    case EWorldMapClimate::Oceanic:            return TEXT("oceanique");
    case EWorldMapClimate::HotContinental:     return TEXT("continental a ete chaud");
    case EWorldMapClimate::Continental:        return TEXT("continental");
    case EWorldMapClimate::Subarctic:          return TEXT("subarctique");
    case EWorldMapClimate::Tundra:             return TEXT("toundra / alpin");
    case EWorldMapClimate::IceCap:             return TEXT("glaciers");
    default:                                   return TEXT("?");
    }
}

bool FWorldMapClimate::Build(FWorldMap& Map, const FWorldMapHydrologyReport& Hydro, FWorldMapClimateReport& OutReport, FString& OutError)
{
    using namespace WorldMapClim;
    TRACE_CPUPROFILER_EVENT_SCOPE(WorldMap_Climate);
    OutReport = FWorldMapClimateReport();

    const FWorldMapParams& MP = Map.GetParams();
    const FWorldMapClimateParams& P = MP.Climate;
    const int32 N = Map.GetSize(EWorldMapGrid::Macro);
    const int32 NR = Map.GetSize(EWorldMapGrid::Relief);
    const int64 MacroM = MP.MacroCellM;
    const int64 ReliefM = MP.ReliefCellM;
    const int64 DomainM = (int64)MP.DomainSizeKm * Km;
    const int64 HalfM = DomainM / 2;                          // le coin sud-ouest est en (-HalfM, -HalfM)
    const int64 SeaLevelCm = (int64)Map.GetSeaLevelVox() * Map.GetVoxelSizeCm();
    const int64 NumMacro = (int64)N * N;
    const int32 NumMacro32 = (int32)NumMacro;
    const uint32 Seed = (uint32)Map.GetSeed();
    const FMacroGrid Grid{ N, MacroM, DomainM };

    const uint8* HeightData = Map.GetFieldData(EWorldMapField::Height);
    const uint8* FlowData = Map.GetFieldData(EWorldMapField::FlowDir);
    const uint8* LakeData = Map.GetFieldData(EWorldMapField::LakeId);
    uint8* TempData = Map.GetMutableFieldData(EWorldMapField::Temperature);
    uint8* RangeData = Map.GetMutableFieldData(EWorldMapField::TemperatureRange);
    uint8* PrecipData = Map.GetMutableFieldData(EWorldMapField::Precipitation);
    uint8* WindDirData = Map.GetMutableFieldData(EWorldMapField::WindDir);
    uint8* WindSpeedData = Map.GetMutableFieldData(EWorldMapField::WindSpeed);
    uint8* ZoneData = Map.GetMutableFieldData(EWorldMapField::ClimateZone);
    uint8* GlacierData = Map.GetMutableFieldData(EWorldMapField::Glaciation);
    uint8* DischargeData = Map.GetMutableFieldData(EWorldMapField::Discharge);

    // Niveau de chaque lac (cm au-dessus de la mer), par numero : la surface de l'eau, pas le fond.
    TArray<int32> LakeLevelCm;
    {
        int32 MaxLakeId = 0;
        for (const FWorldMapLake& Lake : Hydro.Lakes)
        {
            MaxLakeId = FMath::Max(MaxLakeId, Lake.Id);
        }
        LakeLevelCm.Init(0, MaxLakeId + 1);
        for (const FWorldMapLake& Lake : Hydro.Lakes)
        {
            LakeLevelCm[Lake.Id] = Lake.LevelCm;
        }
    }
    // Altitude de la SURFACE d'une case de relief (cm au-dessus de la mer) : sol, surface d'un lac, ou 0 en mer.
    auto SurfaceCm = [&](int64 Idx) -> int64
        {
            if (FlowData[Idx] == WorldMapFlow::None)
            {
                return 0;
            }
            const uint32 Lake = ReadU16(LakeData, Idx);
            if (Lake != 0 && (int32)Lake < LakeLevelCm.Num())
            {
                return FMath::Max<int64>(LakeLevelCm[(int32)Lake], 0);
            }
            return FMath::Max<int64>((int64)Read16(HeightData, Idx) * WorldMapHeightUnitCm - SeaLevelCm, 0);
        };

    // =================================================================
    // 1) Altitude et part de terre de chaque echantillon macro, relief lisse, vent, temperature.
    // =================================================================
    const double TFields = FPlatformTime::Seconds();
    TArray<int32> SurfM;       // altitude moyenne de la surface (m)
    TArray<uint8> LandFrac;    // part de terre (lacs compris), 0..255
    TArray<int32> SmoothM;     // altitude lissee vue par le vent (m)
    TArray<int32> TempCenti;   // temperature moyenne annuelle (centiemes de degre)
    TArray<int32> WestQ16;     // poids des vents d'ouest (pour les zones)
    SurfM.SetNumUninitialized(NumMacro32);
    LandFrac.SetNumUninitialized(NumMacro32);
    SmoothM.SetNumUninitialized(NumMacro32);
    TempCenti.SetNumUninitialized(NumMacro32);
    WestQ16.SetNumUninitialized(NumMacro32);
    // Pointeurs bruts : TArray s'indexe en int32, nos indices sont en int64.
    int32* SurfP = SurfM.GetData();
    uint8* LandP = LandFrac.GetData();
    int32* TempP = TempCenti.GetData();
    int32* WestP = WestQ16.GetData();
    const int32* SmoothP = nullptr;   // pris apres le lissage (SmoothM peut etre reaffecte)
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(WorldMap_ClimateFields);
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
                    int64 SumCm = 0;
                    int64 Count = 0;
                    int64 Land = 0;
                    for (int32 RJ = R0J; RJ <= R1J; ++RJ)
                    {
                        for (int32 RI = R0I; RI <= R1I; ++RI)
                        {
                            const int64 Idx = (int64)RJ * NR + RI;
                            SumCm += SurfaceCm(Idx);
                            Land += FlowData[Idx] != WorldMapFlow::None ? 1 : 0;
                            ++Count;
                        }
                    }
                    const int64 M = (int64)J * N + I;
                    SurfP[M] = (int32)FloorDiv(SumCm, Count * 100);
                    LandP[M] = (uint8)(Land * 255 / Count);
                }
            });

        // Relief lisse : deux passes de moyenne glissante dans chaque sens (proche d'un flou en cloche).
        const int32 R = (int32)FMath::Max<int64>(0, (int64)P.OrographicSmoothingKm * Km / MacroM);
        if (R > 0)
        {
            TArray<int32> Tmp;
            Tmp.SetNumUninitialized(NumMacro32);
            BoxBlurPass(SurfM.GetData(), Tmp.GetData(), N, R, true);
            BoxBlurPass(Tmp.GetData(), SmoothM.GetData(), N, R, false);
            BoxBlurPass(SmoothM.GetData(), Tmp.GetData(), N, R, true);
            BoxBlurPass(Tmp.GetData(), SmoothM.GetData(), N, R, false);
        }
        else
        {
            SmoothM = SurfM;
        }
        SmoothP = SmoothM.GetData();

        const int64 NoisePeriodM = FMath::Max<int64>((int64)P.WindNoisePeriodKm * Km, 1);
        ParallelFor(N, [&](int32 J)
            {
                const int64 YM = (int64)J * MacroM - HalfM;
                const int64 Lat = LatitudeCentiDegAt(MP, YM);
                int64 ZU = 0;
                int64 ZV = 0;
                int64 West = 0;
                ZonalWind(Lat, ZU, ZV, West);
                const int64 SeaTemp = LatTable(SeaTempCentiC, FMath::Abs(Lat)) + P.TemperatureOffsetCentiC;
                for (int32 I = 0; I < N; ++I)
                {
                    const int64 M = (int64)J * N + I;
                    const int64 XM = (int64)I * MacroM - HalfM;

                    // Direction : regime de la latitude, tourne d'un angle tire d'un bruit lent (+-WindNoiseDeg).
                    const int64 Noise = FbmQ15(Seed, SaltWind, XM, YM, NoisePeriodM, 3);
                    const int32 Delta = (int32)FloorDiv(Noise * P.WindNoiseDeg * 256, (int64)360 * 32768);
                    const int64 U = FloorDiv(ZU * CosQ15(Delta) - ZV * SinQ15(Delta), 32768);
                    const int64 V = FloorDiv(ZU * SinQ15(Delta) + ZV * CosQ15(Delta), 32768);
                    WindDirData[M] = (uint8)Angle256(U, V);

                    // Vitesse (cm/s) : -35 % sur terre pleine (rugosite), +25 % par km d'altitude,
                    // et -40 % a +60 % selon que le point est en creux ou en crete par rapport au relief lisse.
                    int64 Speed = ISqrt(U * U + V * V);
                    Speed = Speed * (255 * 100 - 35 * (int64)LandP[M]) / (255 * 100);
                    Speed = Speed * (4000 + (int64)SurfP[M]) / 4000;
                    const int64 Exposure = FMath::Clamp<int64>((int64)SurfP[M] - SmoothP[M], -200, 300);
                    Speed = Speed * (100 + Exposure / 5) / 100;
                    WindSpeedData[M] = (uint8)FMath::Clamp<int64>(Speed / 25, 0, 255);

                    // Temperature (sans la continentalite, ajoutee au pas 2) : niveau de la mer a cette latitude,
                    // moins le gradient d'altitude.
                    TempP[M] = (int32)(SeaTemp - FloorDiv((int64)P.LapseRateCentiCPerKm * SurfP[M], 1000));
                    WestP[M] = (int32)West;
                }
            });
    }
    OutReport.FieldsMs = (FPlatformTime::Seconds() - TFields) * 1000.0;

    // =================================================================
    // 2) Pluie et continentalite : remontee du vent puis descente avec la reserve d'humidite. Puis les zones.
    // =================================================================
    const double TPrecip = FPlatformTime::Seconds();
    TArray<int32> PrecipMm;    // copie en int32 pour l'interpolation de la passe 3
    TArray<int32> RangeCenti;
    PrecipMm.SetNumUninitialized(NumMacro32);
    RangeCenti.SetNumUninitialized(NumMacro32);
    int32* PrecipP = PrecipMm.GetData();
    int32* RangeP = RangeCenti.GetData();
    TArray<int32> SeaLevelTemp;   // temperature ramenee au niveau de la mer, continentalite comprise (pour la passe 3)
    SeaLevelTemp.SetNumUninitialized(NumMacro32);
    int32* SeaLevelTempP = SeaLevelTemp.GetData();
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(WorldMap_ClimatePrecip);
        const int64 Ds = FMath::Max<int64>(P.TraceStepM, 1);
        const int32 MaxSteps = (int32)FMath::Max<int64>(1, (int64)P.MaxTraceKm * Km / Ds);
        const int64 SeaRechargeM = FMath::Max<int64>((int64)P.SeaRechargeKm * Km, 1);
        const int64 SeaFullM = SeaFullFactor * SeaRechargeM;
        const int64 MoistureRangeM = FMath::Max<int64>((int64)P.MoistureRangeKm * Km, 1);
        const int64 BackgroundMm = FMath::Max<int64>(P.BackgroundPrecipMm, 1);
        const int64 ContinentalM = FMath::Max<int64>((int64)P.ContinentalityKm * Km, 1);
        const int64 MaxSlopePermil = (int64)P.OrographicMaxSlopePct * 10;

        auto IsLandAt = [&](int64 XM, int64 YM) -> bool
            {
                return LandP[(int64)Grid.Nearest(YM) * N + Grid.Nearest(XM)] >= 128;
            };

        ParallelFor(N, [&](int32 J)
            {
                // Trajet de chaque point de la ligne (coordonnees du domaine, m) : tampon propre a la ligne.
                TArray<int64> PathX;
                TArray<int64> PathY;
                PathX.SetNumUninitialized(MaxSteps + 1);
                PathY.SetNumUninitialized(MaxSteps + 1);
                for (int32 I = 0; I < N; ++I)
                {
                    const int64 M = (int64)J * N + I;

                    // Remontee : on recule contre le vent, pas a pas, jusqu'a sortir du domaine, MaxTraceKm, ou assez
                    // de mer continue pour que l'air y soit de nouveau sature.
                    int64 X = (int64)I * MacroM;
                    int64 Y = (int64)J * MacroM;
                    int32 Count = 0;
                    PathX[Count] = X;
                    PathY[Count] = Y;
                    ++Count;
                    int64 SeaRun = 0;
                    while (Count <= MaxSteps)
                    {
                        const int32 A = WindDirData[(int64)Grid.Nearest(Y) * N + Grid.Nearest(X)];
                        X -= FloorDiv((int64)CosQ15(A) * Ds, 32768);
                        Y -= FloorDiv((int64)SinQ15(A) * Ds, 32768);
                        if (X < 0 || Y < 0 || X > DomainM || Y > DomainM)
                        {
                            break;
                        }
                        PathX[Count] = X;
                        PathY[Count] = Y;
                        ++Count;
                        SeaRun = IsLandAt(X, Y) ? 0 : SeaRun + Ds;
                        if (SeaRun >= SeaFullM)
                        {
                            break;
                        }
                    }

                    // Descente : air sature au depart (Q = 1), puis pluie et recharge a chaque pas.
                    int64 Q = One16;
                    int64 LandDistM = 0;
                    int64 Rain = 0;
                    int64 HPrev = 0;
                    for (int32 K = Count - 1; K >= 0; --K)
                    {
                        const int64 H = Grid.Bilinear(SmoothP, PathX[K], PathY[K]);
                        const int64 SlopePermil = K == Count - 1 ? 0 : FloorDiv((H - HPrev) * 1000, Ds);
                        HPrev = H;
                        const int64 Lat = LatitudeCentiDegAt(MP, PathY[K] - HalfM);
                        const int64 Background = BackgroundMm * LatTable(PrecipLatPct, FMath::Abs(Lat)) / 100;
                        // Sous le vent, l'air descend et se rechauffe : la pluie de fond baisse (LeeFloorPct % restent au moins).
                        const int64 LeePct = FMath::Max<int64>(LeeFloorPct, 100 - (int64)P.LeeDryingPctPerPct * FMath::Max<int64>(0, -SlopePermil) / 10);
                        // Face au vent, l'air monte et se refroidit : pluie orographique, proportionnelle a la pente.
                        const int64 Orographic = (int64)P.OrographicMmPerPct * FMath::Min(FMath::Max<int64>(0, SlopePermil), MaxSlopePermil) / 10;
                        const int64 Saturated = Background * LeePct / 100 + Orographic;
                        Rain = Saturated * Q / One16;
                        if (K == 0)
                        {
                            break;   // le point lui-meme : sa pluie est trouvee
                        }
                        if (IsLandAt(PathX[K], PathY[K]))
                        {
                            // La pluie vide l'air : a la pluie de fond, il est vide en MoistureRangeKm.
                            Q = FMath::Max<int64>(0, Q - Rain * One16 * Ds / (BackgroundMm * MoistureRangeM));
                            LandDistM += Ds;
                        }
                        else
                        {
                            // La mer recharge l'air et efface peu a peu l'effet continental.
                            Q += (One16 - Q) * Ds / SeaRechargeM;
                            LandDistM -= LandDistM * Ds / SeaRechargeM;
                        }
                    }
                    PrecipP[M] = (int32)FMath::Clamp<int64>(Rain, 0, 65535);
                    WriteU16(PrecipData, M, Rain);

                    // Ecart ete-hiver : entre la cote au vent et le coeur d'un continent, selon la distance faite sur terre.
                    const int64 Lat = LatitudeCentiDegAt(MP, (int64)J * MacroM - HalfM);
                    const int64 Cont = FMath::Min<int64>(One16, LandDistM * One16 / ContinentalM);
                    const int64 RMar = LatTable(RangeMaritimeCentiC, FMath::Abs(Lat));
                    const int64 RCon = LatTable(RangeContinentalCentiC, FMath::Abs(Lat));
                    const int64 Range = RMar + (RCon - RMar) * Cont / One16;
                    RangeP[M] = (int32)Range;
                    RangeData[M] = (uint8)FMath::Clamp<int64>(Range / 25, 0, 255);

                    // Moyenne annuelle : plus froide au coeur d'un continent.
                    const int64 Drop = LatTable(ContinentalDropCentiC, FMath::Abs(Lat)) * Cont / One16;
                    TempP[M] = (int32)(TempP[M] - Drop);
                    Write16(TempData, M, TempP[M]);
                    SeaLevelTempP[M] = (int32)(LatTable(SeaTempCentiC, FMath::Abs(Lat)) + P.TemperatureOffsetCentiC - Drop);

                    ZoneData[M] = LandP[M] >= 128
                        ? ClassifyZone(TempP[M], Range, Rain, FMath::Abs(Lat), WestP[M], Cont)
                        : (uint8)EWorldMapClimate::None;
                }
            });
    }
    OutReport.PrecipMs = (FPlatformTime::Seconds() - TPrecip) * 1000.0;

    // Les tableaux de la passe 1 qui ne servent plus : liberes avant la passe 3, la plus gourmande.
    SmoothM.Empty();
    SurfM.Empty();
    WestQ16.Empty();
    TempCenti.Empty();
    LandFrac.Empty();

    // =================================================================
    // 3) Grille de relief : ruissellement, bilan des glaciers, cumul le long de l'ecoulement, debit, glaciation.
    // =================================================================
    const double TRelief = FPlatformTime::Seconds();
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(WorldMap_ClimateRelief);
        // Rectangle des terres (comme la phase 3) : la mer n'a ni ruissellement ni glacier.
        int32 MinI = NR;
        int32 MinJ = NR;
        int32 MaxI = -1;
        int32 MaxJ = -1;
        for (int32 J = 0; J < NR; ++J)
        {
            for (int32 I = 0; I < NR; ++I)
            {
                if (FlowData[(int64)J * NR + I] != WorldMapFlow::None)
                {
                    MinI = FMath::Min(MinI, I);
                    MaxI = FMath::Max(MaxI, I);
                    MinJ = FMath::Min(MinJ, J);
                    MaxJ = FMath::Max(MaxJ, J);
                }
            }
        }
        if (MaxI < 0)
        {
            OutError = TEXT("aucune terre : pas de climat a calculer");
            return false;
        }
        const int32 W = MaxI - MinI + 1;
        const int32 H = MaxJ - MinJ + 1;
        const int64 Num = (int64)W * H;
        const int32 Num32 = (int32)Num;
        auto GlobalIndex = [NR, MinI, MinJ, W](int64 L) -> int64
            {
                return (int64)(MinJ + L / W) * NR + (MinI + L % W);
            };

        // Acc : ruissellement (mm/an) de la case, puis cumul (mm/an x cases). Ice : bilan de glace, puis flux cumule.
        TArray<int64> Acc;
        TArray<int32> Ice;
        TArray<uint8> InDeg;
        Acc.SetNumZeroed(Num32);
        Ice.SetNumZeroed(Num32);
        InDeg.SetNumZeroed(Num32);
        int64* AccP = Acc.GetData();
        int32* IceP = Ice.GetData();
        uint8* InDegP = InDeg.GetData();
        const int64 CenterAbsLat = FMath::Abs((int64)P.CenterLatitudeCentiDeg);
        ParallelFor(H, [&](int32 Y)
            {
                const int64 YM = (int64)(MinJ + Y) * ReliefM;                 // coordonnee du domaine
                const int64 Lat = LatitudeCentiDegAt(MP, YM - HalfM);
                // Refroidissement glaciaire : plus fort vers le pole (les grandes calottes venaient du nord).
                const int64 Cooling = FMath::Max<int64>(0, P.GlacialCoolingCentiC
                    + FloorDiv((int64)P.GlacialCoolingPerDegCentiC * (FMath::Abs(Lat) - CenterAbsLat), 100));
                for (int32 X = 0; X < W; ++X)
                {
                    const int64 L = (int64)Y * W + X;
                    const int64 Idx = GlobalIndex(L);
                    if (FlowData[Idx] == WorldMapFlow::None)
                    {
                        continue;
                    }
                    const int64 XM = (int64)(MinI + X) * ReliefM;
                    const int64 Rain = Grid.Bilinear(PrecipP, XM, YM);
                    const int64 Range = Grid.Bilinear(RangeP, XM, YM);
                    const int64 SeaTemp = Grid.Bilinear(SeaLevelTempP, XM, YM);
                    const int64 T = SeaTemp - FloorDiv((int64)P.LapseRateCentiCPerKm * SurfaceCm(Idx), 100000);
                    const bool bLake = ReadU16(LakeData, Idx) != 0;
                    // Ruissellement : pluie moins evaporation reelle (Turc) ; sur un lac, moins l'evaporation de
                    // l'eau libre (environ L de Turc) : peut etre negatif, le lac perd alors de l'eau.
                    AccP[L] = bLake ? Rain - TurcLmm(T) : Rain - TurcEvaporationMm(Rain, T);

                    // Bilan de masse glaciaire (centiemes de degre) : temperature d'ete a la ligne d'equilibre
                    // (Ohmura et al. 1992, approche lineaire : T = (P - 645) / 296) moins temperature d'ete glaciaire.
                    const int64 SummerGlacial = T + Range / 2 - Cooling;
                    const int64 EquilibriumT = FMath::Clamp<int64>(FloorDiv((Rain - 645) * 100, 296), -400, 800);
                    int64 Balance = EquilibriumT - SummerGlacial;
                    if (Balance < 0)
                    {
                        Balance = FloorDiv(Balance * P.AblationPct, 100);   // la fonte l'emporte vite sous la ligne
                    }
                    IceP[L] = (int32)FMath::Clamp<int64>(Balance, -MaxIceFlux, MaxIceFlux);
                }
            });

        // Ordre de l'ecoulement (Kahn) : une case n'est traitee qu'une fois toutes ses cases amont traitees.
        // File premier entre, premier sorti, remplie dans l'ordre de balayage : ordre fixe, resultat identique partout.
        auto Receiver = [&](int64 L) -> int64
            {
                const uint8 D = FlowData[GlobalIndex(L)];
                if (D >= 8)
                {
                    return -1;
                }
                const int32 X = (int32)(L % W) + WorldMapFlow::DX[D];
                const int32 Y = (int32)(L / W) + WorldMapFlow::DY[D];
                if (X < 0 || Y < 0 || X >= W || Y >= H)
                {
                    return -1;
                }
                const int64 R = (int64)Y * W + X;
                return FlowData[GlobalIndex(R)] == WorldMapFlow::None ? -1 : R;
            };
        int64 LandCount = 0;
        for (int64 L = 0; L < Num; ++L)
        {
            if (FlowData[GlobalIndex(L)] == WorldMapFlow::None)
            {
                continue;
            }
            ++LandCount;
            const int64 R = Receiver(L);
            if (R >= 0)
            {
                ++InDegP[R];
            }
        }
        TArray<int32> Queue;
        Queue.Reserve((int32)LandCount);
        for (int64 L = 0; L < Num; ++L)
        {
            if (InDegP[L] == 0 && FlowData[GlobalIndex(L)] != WorldMapFlow::None)
            {
                Queue.Add((int32)L);
            }
        }
        for (int32 Head = 0; Head < Queue.Num(); ++Head)
        {
            const int64 L = Queue[Head];
            AccP[L] = FMath::Max<int64>(AccP[L], 0);   // un lac qui evapore plus qu'il ne recoit ne debite plus
            const int64 R = Receiver(L);
            if (R < 0)
            {
                continue;
            }
            AccP[R] += AccP[L];
            if (IceP[L] > 0)
            {
                IceP[R] = (int32)FMath::Min<int64>((int64)IceP[R] + IceP[L], MaxIceFlux);
            }
            if (--InDegP[R] == 0)
            {
                Queue.Add((int32)R);
            }
        }
        Queue.Empty();
        InDeg.Empty();

        // Debit en litres par seconde : (mm/an x cases) x surface d'une case / secondes par an.
        const int64 CellAreaM2 = ReliefM * ReliefM;
        ParallelFor(H, [&](int32 Y)
            {
                for (int32 X = 0; X < W; ++X)
                {
                    const int64 L = (int64)Y * W + X;
                    const int64 Idx = GlobalIndex(L);
                    if (FlowData[Idx] != WorldMapFlow::None)
                    {
                        DischargeData[Idx] = WorldMapFlow::EncodeAreaCells(FloorDiv(AccP[L] * CellAreaM2, SecondsPerYear));
                    }
                }
            });
        Acc.Empty();

        // Glaciation macro : la plus forte epaisseur relative de glace (racine du flux) parmi les cases de la cellule.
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
                    int64 Best = 0;
                    for (int32 RJ = FMath::Max(R0J, MinJ); RJ <= FMath::Min(R1J, MaxJ); ++RJ)
                    {
                        for (int32 RI = FMath::Max(R0I, MinI); RI <= FMath::Min(R1I, MaxI); ++RI)
                        {
                            const int64 L = (int64)(RJ - MinJ) * W + (RI - MinI);
                            if (IceP[L] > 0 && FlowData[(int64)RJ * NR + RI] != WorldMapFlow::None)
                            {
                                Best = FMath::Max<int64>(Best, FMath::Max<int64>(1, ISqrt(IceP[L]) / IceThicknessDiv));
                            }
                        }
                    }
                    GlacierData[(int64)J * N + I] = (uint8)FMath::Min<int64>(Best, 255);
                }
            });
    }
    OutReport.ReliefMs = (FPlatformTime::Seconds() - TRelief) * 1000.0;
    OutReport.bComputed = true;

    ComputeFieldStats(Map, Hydro, OutReport);
    return true;
}

void FWorldMapClimate::ComputeFieldStats(const FWorldMap& Map, const FWorldMapHydrologyReport& Hydro, FWorldMapClimateReport& InOutReport)
{
    using namespace WorldMapClim;
    TRACE_CPUPROFILER_EVENT_SCOPE(WorldMap_ClimateStats);
    const int32 N = Map.GetSize(EWorldMapGrid::Macro);
    const int32 NR = Map.GetSize(EWorldMapGrid::Relief);
    const uint8* TempData = Map.GetFieldData(EWorldMapField::Temperature);
    const uint8* PrecipData = Map.GetFieldData(EWorldMapField::Precipitation);
    const uint8* ZoneData = Map.GetFieldData(EWorldMapField::ClimateZone);
    const uint8* GlacierData = Map.GetFieldData(EWorldMapField::Glaciation);
    const uint8* DischargeData = Map.GetFieldData(EWorldMapField::Discharge);

    int64 Land = 0;
    int64 SumT = 0;
    int64 SumP = 0;
    int32 MinT = MAX_int32;
    int32 MaxT = MIN_int32;
    int32 MinP = MAX_int32;
    int32 MaxP = MIN_int32;
    int64 Glaciated = 0;
    int64 GlaciatedCoast = 0;
    for (int64 Z = 0; Z < (int64)EWorldMapClimate::Count; ++Z)
    {
        InOutReport.ZoneCells[Z] = 0;
    }
    for (int32 J = 0; J < N; ++J)
    {
        for (int32 I = 0; I < N; ++I)
        {
            const int64 M = (int64)J * N + I;
            const uint8 Zone = ZoneData[M];
            if (Zone == (uint8)EWorldMapClimate::None)
            {
                continue;
            }
            ++Land;
            const int32 T = Read16(TempData, M);
            const int32 Rain = (int32)ReadU16(PrecipData, M);
            SumT += T;
            SumP += Rain;
            MinT = FMath::Min(MinT, T);
            MaxT = FMath::Max(MaxT, T);
            MinP = FMath::Min(MinP, Rain);
            MaxP = FMath::Max(MaxP, Rain);
            if (Zone < (uint8)EWorldMapClimate::Count)
            {
                ++InOutReport.ZoneCells[Zone];
            }
            if (GlacierData[M] > 0)
            {
                ++Glaciated;
                // Au bord de la mer : un des quatre voisins est de la mer (ou hors carte).
                const bool bCoast = I == 0 || J == 0 || I == N - 1 || J == N - 1
                    || ZoneData[M - 1] == 0 || ZoneData[M + 1] == 0 || ZoneData[M - N] == 0 || ZoneData[M + N] == 0;
                GlaciatedCoast += bCoast ? 1 : 0;
            }
        }
    }
    InOutReport.LandCells = Land;
    InOutReport.MinTempCentiC = Land > 0 ? MinT : 0;
    InOutReport.MaxTempCentiC = Land > 0 ? MaxT : 0;
    InOutReport.MeanTempCentiC = Land > 0 ? (int32)FloorDiv(SumT, Land) : 0;
    InOutReport.MinPrecipMm = Land > 0 ? MinP : 0;
    InOutReport.MaxPrecipMm = Land > 0 ? MaxP : 0;
    InOutReport.MeanPrecipMm = Land > 0 ? (int32)(SumP / Land) : 0;
    InOutReport.GlaciatedCells = Glaciated;
    InOutReport.GlaciatedCoastCells = GlaciatedCoast;

    // Plus fort debit (le plus gros fleuve, a son embouchure).
    uint8 MaxCode = 0;
    for (int64 Idx = 0; Idx < (int64)NR * NR; ++Idx)
    {
        MaxCode = FMath::Max(MaxCode, DischargeData[Idx]);
    }
    InOutReport.MaxDischargeLs = MaxCode > 0 ? WorldMapFlow::DecodeAreaCells(MaxCode) : 0;

    // Lacs fermes : leur sortie ne debite plus (code 0 = 1 litre par seconde au plus).
    int32 Endorheic = 0;
    for (const FWorldMapLake& Lake : Hydro.Lakes)
    {
        if (Lake.OutletI >= 0 && DischargeData[(int64)Lake.OutletJ * NR + Lake.OutletI] == 0)
        {
            ++Endorheic;
        }
    }
    InOutReport.EndorheicLakes = Endorheic;
}
