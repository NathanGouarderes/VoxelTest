#include "Structs/FTerrainMapSampler.h"
#include "World/WorldMapIntMath.h"

// Espace de noms NOMME : en build unity, plusieurs .cpp partagent une unite de compilation.
namespace TerrainMapSampling
{
    // Moyenne de max(0, ridged)^2 pour le bruit ridged de FastNoiseLite (mesuree hors moteur sur 4 M points) :
    // retiree pour que les cretes ne surelevent pas la montagne entiere (la carte porte deja son altitude).
    constexpr float RidgeMean = 0.30f;
    // Sels des tirages des strates.
    constexpr uint32 SaltStrata = 6000;

    /** Rampe lissee 0..1 (3t^2 - 2t^3) de A a B. */
    FORCEINLINE float Smooth01(float A, float B, float V)
    {
        const float T = FMath::Clamp((V - A) / FMath::Max(B - A, 1.0e-6f), 0.0f, 1.0f);
        return T * T * (3.0f - 2.0f * T);
    }

    FORCEINLINE bool IsSedimentary(EWorldMapRock Rock)
    {
        return Rock == EWorldMapRock::Limestone || Rock == EWorldMapRock::Sandstone || Rock == EWorldMapRock::Shale;
    }

    /** Depots meubles de la carte : ce sont des sols epais, sous lesquels on suppose une serie sedimentaire. */
    FORCEINLINE bool IsDeposit(EWorldMapRock Rock)
    {
        return Rock == EWorldMapRock::Alluvium || Rock == EWorldMapRock::Till || Rock == EWorldMapRock::Sand
            || Rock == EWorldMapRock::Mud || Rock == EWorldMapRock::None;
    }

    void SetupNoise(FastNoiseLite& N, int32 Seed, FastNoiseLite::FractalType Fractal, int32 Octaves, float WavelengthVox)
    {
        N.SetSeed(Seed);
        N.SetNoiseType(FastNoiseLite::NoiseType_Perlin);
        N.SetFractalType(Fractal);
        N.SetFractalOctaves(FMath::Max(1, Octaves));
        // La frequence est dans l'instance : on ne multiplie JAMAIS les coordonnees en plus (piege connu du projet).
        N.SetFrequency(1.0f / FMath::Max(1.0f, WavelengthVox));
    }
}

void FTerrainMapSampler::Reset()
{
    MapHolder.Reset();
    Map = nullptr;
}

void FTerrainMapSampler::Configure(const TSharedPtr<const FWorldMap, ESPMode::ThreadSafe>& InMap, const FTerrainMapDetail& InDetail,
    int32 MasterSeed, int32 InSeaLevelVox)
{
    using namespace TerrainMapSampling;
    Reset();
    if (!InMap.IsValid() || !InMap->IsAllocated())
    {
        return;
    }
    MapHolder = InMap;
    Map = InMap.Get();
    D = InDetail;
    Seed = MasterSeed + D.SeedOffset;
    SeaLevelVox = InSeaLevelVox;
    VoxPerM = 100.0f / (float)FMath::Max(1, Map->GetVoxelSizeCm());

    // Surface drainee : codes logarithmiques. Plein effet a ValleyAreaKm2, debut a un huitieme (3 octaves de code plus bas).
    const int64 CellM = Map->GetParams().ReliefCellM;
    const int64 CellsHi = FMath::Max<int64>(1, (int64)(D.ValleyAreaKm2 * 1.0e6f) / (CellM * CellM));
    ValleyCodeHi = WorldMapFlow::EncodeAreaCells(CellsHi);
    ValleyCodeLo = WorldMapFlow::EncodeAreaCells(FMath::Max<int64>(1, CellsHi / 8));
    if (ValleyCodeHi <= ValleyCodeLo)
    {
        ValleyCodeHi = ValleyCodeLo + 1;
    }
    StrataThickVox = FMath::Max(1, FMath::RoundToInt(D.StrataThicknessM * VoxPerM));

    SetupNoise(HillsNoise, Seed + 1, FastNoiseLite::FractalType_FBm, D.HillsOctaves, D.HillsWavelengthM * VoxPerM);
    SetupNoise(RidgeNoise, Seed + 2, FastNoiseLite::FractalType_Ridged, D.RidgeOctaves, D.RidgeWavelengthM * VoxPerM);
    SetupNoise(FineNoise, Seed + 3, FastNoiseLite::FractalType_FBm, D.FineOctaves, D.FineWavelengthM * VoxPerM);
    // Deux graines DIFFERENTES pour X et Y : sinon le decalage serait le meme sur les deux axes (translation diagonale).
    SetupNoise(DitherXNoise, Seed + 4, FastNoiseLite::FractalType_FBm, 2, D.RockDitherWavelengthM * VoxPerM);
    SetupNoise(DitherYNoise, Seed + 5, FastNoiseLite::FractalType_FBm, 2, D.RockDitherWavelengthM * VoxPerM);
    SetupNoise(StrataNoise, Seed + 6, FastNoiseLite::FractalType_FBm, 2, D.StrataWavelengthM * VoxPerM);
    SetupNoise(WarpXNoise, Seed + 7, FastNoiseLite::FractalType_FBm, 2, D.MapWarpWavelengthM * VoxPerM);
    SetupNoise(WarpYNoise, Seed + 8, FastNoiseLite::FractalType_FBm, 2, D.MapWarpWavelengthM * VoxPerM);
    SetupNoise(RollingNoise, Seed + 9, FastNoiseLite::FractalType_FBm, D.RollingOctaves, D.RollingWavelengthM * VoxPerM);
}

void FTerrainMapSampler::MapReadPoint(float X, float Y, int64& OutX, int64& OutY) const
{
    const float WarpVox = D.MapWarpM * VoxPerM;
    // Arrondi a l'entier : la carte se lit en voxels entiers (arithmetique entiere ensuite).
    OutX = (int64)FMath::FloorToInt(X) + (int64)FMath::RoundToInt(WarpXNoise.GetNoise(X, Y) * WarpVox);
    OutY = (int64)FMath::FloorToInt(Y) + (int64)FMath::RoundToInt(WarpYNoise.GetNoise(X, Y) * WarpVox);
}

float FTerrainMapSampler::Height(float X, float Y) const
{
    FTerrainMapHeightParts Parts;
    return HeightWithParts(X, Y, Parts);
}

float FTerrainMapSampler::HeightWithParts(float X, float Y, FTerrainMapHeightParts& Out) const
{
    using namespace TerrainMapSampling;
    Out = FTerrainMapHeightParts();
    if (!Map)
    {
        return 0.0f;
    }
    // 1) Relief de la carte : Catmull-Rom en entiers (meme valeur sur toutes les machines).
    int64 MX = 0;
    int64 MY = 0;
    MapReadPoint(X, Y, MX, MY);
    FWorldMapReliefSample S;
    Map->SampleRelief(MX, MY, S);
    const float BaseVox = (float)S.HeightVox256 / 256.0f;
    Out.MapVox = BaseVox;

    // 2) Ce que la carte dit de l'endroit.
    const float AltM = (BaseVox - (float)SeaLevelVox) / VoxPerM;                     // au-dessus (ou au-dessous) de la mer
    Out.CoastFade = Smooth01(0.0f, D.CoastFadeM, FMath::Abs(AltM));                 // 0 sur la ligne de cote
    Out.Roughness = FMath::Clamp((float)S.SlopeCm / (100.0f * D.RoughSlopeM), 0.0f, 1.0f);
    Out.Valley = FMath::Clamp(((float)S.Drainage256 / 256.0f - (float)ValleyCodeLo) / (float)(ValleyCodeHi - ValleyCodeLo), 0.0f, 1.0f);
    const float Keep = FMath::Lerp(1.0f, D.ValleyKeepPct / 100.0f, Out.Valley);

    // 3) Amplification. Collines : amplitude entre plaine et montagne. Cretes : au carre du relief (rien en plaine).
    const float HillsAmp = FMath::Lerp(D.HillsFlatAmplitudeM, D.HillsRoughAmplitudeM, Out.Roughness);
    const float Hills = HillsNoise.GetNoise(X, Y) * HillsAmp;
    float Ridge = 0.0f;
    if (Out.Roughness > 0.0f && D.RidgeAmplitudeM > 0.0f)
    {
        const float R = FMath::Max(0.0f, RidgeNoise.GetNoise(X, Y));
        Ridge = (R * R - RidgeMean) * D.RidgeAmplitudeM * Out.Roughness * Out.Roughness;
    }
    const float Rolling = RollingNoise.GetNoise(X, Y) * D.RollingAmplitudeM;
    const float Fine = FineNoise.GetNoise(X, Y) * D.FineAmplitudeM;
    // Keep (fond de vallee) attenue tout sauf le grain fin : les lits des rivieres restent au fond.
    Out.DetailVox = ((Rolling + Hills + Ridge) * Keep + Fine) * Out.CoastFade * VoxPerM;
    return BaseVox + Out.DetailVox;
}

FTerrainColumnGeology FTerrainMapSampler::Geology(float X, float Y) const
{
    FTerrainColumnGeology G;
    if (!Map)
    {
        return G;
    }
    const float DitherVox = D.RockDitherM * VoxPerM;
    const int64 IX = (int64)FMath::FloorToInt(X);
    const int64 IY = (int64)FMath::FloorToInt(Y);
    // Roche : echantillon le plus proche d'un point legerement deplace -> limites ondulees, pas de carres de 250 m.
    const int64 RX = IX + (int64)FMath::RoundToInt(DitherXNoise.GetNoise(X, Y) * DitherVox);
    const int64 RY = IY + (int64)FMath::RoundToInt(DitherYNoise.GetNoise(X, Y) * DitherVox);
    G.Rock = (uint8)Map->SampleNearest(EWorldMapField::Rock, RX, RY);
    G.Zone = (uint8)Map->SampleNearest(EWorldMapField::ClimateZone, IX, IY);

    // Sol : bilineaire (il varie doucement), lu au meme point deforme que l'altitude (il suit les memes vallees).
    // dm * 256 -> cm (* 10 / 256) -> voxels (/ taille du voxel).
    int64 MX = 0;
    int64 MY = 0;
    MapReadPoint(X, Y, MX, MY);
    const int64 SoilCm = (int64)Map->SampleBilinear256(EWorldMapField::SoilDepth, MX, MY) * 10 / 256;
    G.SoilVox = (uint16)FMath::Clamp<int64>(SoilCm / FMath::Max(1, Map->GetVoxelSizeCm()), 0, MAX_uint16);
    G.StrataShiftVox = FMath::RoundToInt(StrataNoise.GetNoise(X, Y) * D.StrataUndulationM * VoxPerM);
    return G;
}

uint8 FTerrainMapSampler::LooseMaterial(const FTerrainColumnGeology& G, int32 Depth, int32 GZ, int32 Step) const
{
    using namespace TerrainMapSampling;
    const EWorldMapRock Rock = (EWorldMapRock)G.Rock;
    if (G.SoilVox == 0)
    {
        return 0;   // roche nue (falaise, sommet) : la roche affleure directement
    }
    const int32 Soil = FMath::Max<int32>(G.SoilVox, Step);           // au moins un voxel visible a ce LOD
    const int32 Weathered = FMath::Max(D.WeatheredVox, Step);
    if (Depth >= Soil + Weathered)
    {
        return 0;
    }
    if (Depth >= Soil)
    {
        return D.WeatheredMaterial;
    }
    if (Depth < Step)
    {
        // Surface : sable sur les plages, les dunes et sous la mer ; terre nue dans les deserts froids et les glaces ;
        // herbe ailleurs.
        if (Rock == EWorldMapRock::Sand || GZ <= SeaLevelVox || G.Zone == (uint8)EWorldMapClimate::HotDesert)
        {
            return D.SandMaterial;
        }
        if (G.Zone == (uint8)EWorldMapClimate::ColdDesert || G.Zone == (uint8)EWorldMapClimate::IceCap)
        {
            return D.DirtMaterial;
        }
        return D.GrassMaterial;
    }
    return Rock == EWorldMapRock::Sand ? D.SandMaterial : D.DirtMaterial;
}

uint8 FTerrainMapSampler::BedrockMaterial(const FTerrainColumnGeology& G, int32 GZ) const
{
    using namespace TerrainMapSampling;
    EWorldMapRock Rock = (EWorldMapRock)G.Rock;
    // Sous un depot meuble (alluvions, moraine, sable), la carte ne dit pas quelle roche se cache : on suppose
    // une serie sedimentaire tendre (les vallees et les plaines s'y creusent le plus souvent).
    if (IsDeposit(Rock))
    {
        Rock = EWorldMapRock::Shale;
    }
    if (IsSedimentary(Rock))
    {
        // Strates : bancs horizontaux d'epaisseur fixe, qui ondulent doucement (StrataShiftVox). Chaque banc tire
        // sa roche : 60 % la roche de la carte, 25 % et 15 % les deux autres de la serie. Une falaise montre des bandes.
        const int32 Band = (int32)WorldMapInt::FloorDiv((int64)GZ + G.StrataShiftVox, (int64)StrataThickVox);
        const uint32 H = WorldMapInt::Hash32((uint32)Seed, Band, (int64)Rock, SaltStrata) % 100u;
        static constexpr EWorldMapRock Series[3][3] =
        {
            { EWorldMapRock::Limestone, EWorldMapRock::Shale, EWorldMapRock::Sandstone },   // calcaire
            { EWorldMapRock::Sandstone, EWorldMapRock::Shale, EWorldMapRock::Limestone },   // gres
            { EWorldMapRock::Shale, EWorldMapRock::Sandstone, EWorldMapRock::Limestone },   // argilite
        };
        const int32 S = Rock == EWorldMapRock::Limestone ? 0 : (Rock == EWorldMapRock::Sandstone ? 1 : 2);
        Rock = Series[S][H < 60u ? 0 : (H < 85u ? 1 : 2)];
    }
    switch (Rock)
    {
    case EWorldMapRock::Basalt:    return D.BasaltMaterial;
    case EWorldMapRock::Andesite:  return D.AndesiteMaterial;
    case EWorldMapRock::Granite:   return D.GraniteMaterial;
    case EWorldMapRock::Gneiss:    return D.GneissMaterial;
    case EWorldMapRock::Schist:    return D.SchistMaterial;
    case EWorldMapRock::Limestone: return D.LimestoneMaterial;
    case EWorldMapRock::Sandstone: return D.SandstoneMaterial;
    case EWorldMapRock::Shale:     return D.ShaleMaterial;
    default:                       return D.WeatheredMaterial;
    }
}

bool FTerrainMapSampler::OreAllowed(uint8 Rock, uint8 OreId)
{
    using namespace TerrainMapSampling;
    const EWorldMapRock R = (EWorldMapRock)Rock;
    if (R == EWorldMapRock::None)
    {
        return true;   // ancien generateur : pas de filtre
    }
    switch (OreId)
    {
    case 10:   // charbon : forets fossiles, donc roches sedimentaires (et ce qui dort sous les depots)
        return IsSedimentary(R) || IsDeposit(R);
    case 11:   // fer : partout (gisements sedimentaires, magmatiques, metamorphiques)
        return true;
    case 12:   // cuivre : laves et plutons des arcs (porphyres), schistes
        return R == EWorldMapRock::Andesite || R == EWorldMapRock::Basalt || R == EWorldMapRock::Granite || R == EWorldMapRock::Schist;
    case 13:   // or : filons de quartz des socles et des arcs
        return R == EWorldMapRock::Granite || R == EWorldMapRock::Gneiss || R == EWorldMapRock::Schist || R == EWorldMapRock::Andesite;
    default:
        return true;
    }
}

float FTerrainMapSampler::MaxPossibleHeight() const
{
    using namespace TerrainMapSampling;
    if (!Map)
    {
        return 0.0f;
    }
    // Chaque bruit est dans [-1, 1] ; les cretes ajoutent au plus (1 - RidgeMean) * amplitude ; Keep et CoastFade <= 1.
    const float DetailM = D.HillsRoughAmplitudeM + FMath::Max(D.HillsFlatAmplitudeM - D.HillsRoughAmplitudeM, 0.0f)
        + (1.0f - RidgeMean) * D.RidgeAmplitudeM + D.FineAmplitudeM + D.RollingAmplitudeM;
    return (float)Map->GetMaxHeightVox() + DetailM * VoxPerM + 1.0f;
}
