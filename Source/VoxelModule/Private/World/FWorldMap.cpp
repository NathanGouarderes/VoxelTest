#include "World/FWorldMap.h"

#include "Misc/Crc.h"

// Espace de noms NOMME (pas anonyme) : en build unity, plusieurs .cpp partagent une unite de compilation,
// et deux aides anonymes du meme nom entreraient en collision.
namespace WorldMapMath
{
    /** Division entiere arrondie vers -infini (C++ arrondit vers 0 : -5 / 4 == -1, ici -2). B > 0. */
    FORCEINLINE int64 FloorDiv64(int64 A, int64 B)
    {
        const int64 Q = A / B;
        return (A % B != 0 && A < 0) ? Q - 1 : Q;
    }
}

// Une ligne par champ, dans l'ORDRE d'EWorldMapField (verifie par le static_assert).
// { Nom, Grille, Octets, Signe, Octet par defaut, Affichage }
static const FWorldMapFieldInfo GWorldMapFieldInfos[] =
{
    { TEXT("PlateId"),       EWorldMapGrid::Macro,  1, false, 0,    EWorldMapFieldKind::Category },
    { TEXT("CrustType"),     EWorldMapGrid::Macro,  1, false, 0,    EWorldMapFieldKind::Category },
    { TEXT("Uplift"),        EWorldMapGrid::Macro,  2, true,  0,    EWorldMapFieldKind::Scalar   },
    { TEXT("Faults"),        EWorldMapGrid::Macro,  1, false, 0,    EWorldMapFieldKind::Category },
    { TEXT("Volcanism"),     EWorldMapGrid::Macro,  1, false, 0,    EWorldMapFieldKind::Scalar   },
    { TEXT("Temperature"),   EWorldMapGrid::Macro,  2, true,  0,    EWorldMapFieldKind::Scalar   },
    { TEXT("Precipitation"), EWorldMapGrid::Macro,  2, false, 0,    EWorldMapFieldKind::Scalar   },
    { TEXT("WindDir"),       EWorldMapGrid::Macro,  1, false, 0,    EWorldMapFieldKind::Angle    },
    { TEXT("WindSpeed"),     EWorldMapGrid::Macro,  1, false, 0,    EWorldMapFieldKind::Scalar   },
    { TEXT("Glaciation"),    EWorldMapGrid::Macro,  1, false, 0,    EWorldMapFieldKind::Scalar   },
    { TEXT("Country"),       EWorldMapGrid::Macro,  1, false, 0,    EWorldMapFieldKind::Category },
    { TEXT("ClimateZone"),   EWorldMapGrid::Macro,  1, false, 0,    EWorldMapFieldKind::Category },
    { TEXT("Height"),        EWorldMapGrid::Relief, 2, true,  0,    EWorldMapFieldKind::Altitude },
    { TEXT("FlowDir"),       EWorldMapGrid::Relief, 1, false, 0xFF, EWorldMapFieldKind::Category },
    { TEXT("DrainageArea"),  EWorldMapGrid::Relief, 1, false, 0,    EWorldMapFieldKind::Scalar   },
    { TEXT("LakeId"),        EWorldMapGrid::Relief, 2, false, 0,    EWorldMapFieldKind::Category },
    { TEXT("Rock"),          EWorldMapGrid::Relief, 1, false, 0,    EWorldMapFieldKind::Category },
    { TEXT("SoilDepth"),     EWorldMapGrid::Relief, 1, false, 0,    EWorldMapFieldKind::Scalar   },
    { TEXT("SpecialRelief"), EWorldMapGrid::Relief, 1, false, 0,    EWorldMapFieldKind::Category },
    { TEXT("Basin"),         EWorldMapGrid::Relief, 2, false, 0,    EWorldMapFieldKind::Category },
    { TEXT("TemperatureRange"), EWorldMapGrid::Macro, 1, false, 0,  EWorldMapFieldKind::Scalar   },
    { TEXT("Discharge"),     EWorldMapGrid::Relief, 1, false, 0,    EWorldMapFieldKind::Scalar   },
};
static_assert(UE_ARRAY_COUNT(GWorldMapFieldInfos) == (int32)EWorldMapField::Count,
    "GWorldMapFieldInfos doit avoir une ligne par valeur d'EWorldMapField, dans le meme ordre");

const FWorldMapFieldInfo& GetWorldMapFieldInfo(EWorldMapField F)
{
    check((int32)F >= 0 && (int32)F < (int32)EWorldMapField::Count);
    return GWorldMapFieldInfos[(int32)F];
}

bool FindWorldMapField(const FString& Name, EWorldMapField& OutField)
{
    for (int32 i = 0; i < (int32)EWorldMapField::Count; ++i)
    {
        if (Name.Equals(GWorldMapFieldInfos[i].Name, ESearchCase::IgnoreCase))
        {
            OutField = (EWorldMapField)i;
            return true;
        }
    }
    return false;
}

bool FWorldMap::Allocate(const FWorldMapParams& InParams, int32 InSeed, int32 InVoxelSizeCm, int32 InSeaLevelVox, FString& OutError)
{
    // Tout en int64 : 2000 km = 2e8 cm deborderait presque un int32 une fois multiplie.
    const int64 DomainM = (int64)InParams.DomainSizeKm * 1000;
    if (InVoxelSizeCm <= 0 || InParams.MacroCellM <= 0 || InParams.ReliefCellM <= 0 || DomainM <= 0)
    {
        OutError = TEXT("reglages nuls ou negatifs");
        return false;
    }
    if (DomainM % InParams.MacroCellM != 0 || DomainM % InParams.ReliefCellM != 0)
    {
        OutError = FString::Printf(TEXT("les pas (%d m, %d m) doivent diviser le domaine (%lld m)"),
            InParams.MacroCellM, InParams.ReliefCellM, DomainM);
        return false;
    }
    // Un pas doit tomber sur un nombre ENTIER de voxels : l'interpolation travaille en voxels entiers.
    if (((int64)InParams.MacroCellM * 100) % InVoxelSizeCm != 0 || ((int64)InParams.ReliefCellM * 100) % InVoxelSizeCm != 0)
    {
        OutError = FString::Printf(TEXT("un voxel de %d cm ne divise pas les pas (%d m, %d m)"),
            InVoxelSizeCm, InParams.MacroCellM, InParams.ReliefCellM);
        return false;
    }

    Params = InParams;
    Seed = InSeed;
    VoxelSizeCm = InVoxelSizeCm;
    SeaLevelVox = InSeaLevelVox;
    InputFingerprint = 0;

    // Echantillons sur les COINS : N cellules demandent N + 1 echantillons pour couvrir tout le domaine.
    MacroSize = (int32)(DomainM / InParams.MacroCellM) + 1;
    ReliefSize = (int32)(DomainM / InParams.ReliefCellM) + 1;
    MacroCellVox = (int64)InParams.MacroCellM * 100 / InVoxelSizeCm;
    ReliefCellVox = (int64)InParams.ReliefCellM * 100 / InVoxelSizeCm;
    // Domaine centre sur l'origine : le coin sud-ouest est a -moitie du cote.
    OriginVox = -((DomainM * 100 / InVoxelSizeCm) / 2);

    for (int32 i = 0; i < (int32)EWorldMapField::Count; ++i)
    {
        const FWorldMapFieldInfo& Info = GWorldMapFieldInfos[i];
        const int64 Size = (int64)GetSize(Info.Grid);
        const int64 Bytes = Size * Size * Info.Bytes;
        // TArray compte en int32 : au-dela de 2 Gio, on refuse proprement plutot que de deborder.
        if (Bytes > (int64)MAX_int32)
        {
            OutError = FString::Printf(TEXT("champ %s trop gros (%lld octets) : augmente le pas"), Info.Name, Bytes);
            for (TArray<uint8>& F : Fields)
            {
                F.Empty();
            }
            return false;
        }
        Fields[i].Init(Info.DefaultByte, (int32)Bytes);
    }
    return true;
}

int32 FWorldMap::GetValue(EWorldMapField F, int32 CX, int32 CY) const
{
    const FWorldMapFieldInfo& Info = GWorldMapFieldInfos[(int32)F];
    const int64 Index = (int64)CY * GetSize(Info.Grid) + CX;
    const uint8* Data = Fields[(int32)F].GetData();
    if (Info.Bytes == 1)
    {
        const uint8 V = Data[Index];
        return Info.bSigned ? (int32)(int8)V : (int32)V;
    }
    // memcpy : lecture de 2 octets sans supposer l'alignement (le compilateur en fait une seule instruction).
    uint16 V = 0;
    FMemory::Memcpy(&V, Data + Index * 2, 2);
    return Info.bSigned ? (int32)(int16)V : (int32)V;
}

int64 FWorldMap::GetAllocatedBytes() const
{
    int64 Total = 0;
    for (const TArray<uint8>& F : Fields)
    {
        Total += F.Num();
    }
    return Total;
}

int32 FWorldMap::NearestCell(EWorldMapGrid G, int64 V, bool bAxisY) const
{
    const int64 Cell = GetCellVox(G);
    // Position dans le domaine (ancrage compris), relative au coin sud-ouest ;
    // + Cell / 2 puis division vers -infini = arrondi au plus proche echantillon.
    const int64 Local = V + (bAxisY ? AnchorYVox : AnchorXVox) - OriginVox;
    const int64 I = WorldMapMath::FloorDiv64(Local + Cell / 2, Cell);
    return (int32)FMath::Clamp<int64>(I, 0, GetSize(G) - 1);
}

int32 FWorldMap::SampleNearest(EWorldMapField F, int64 X, int64 Y) const
{
    if (!IsAllocated())
    {
        return 0;
    }
    const EWorldMapGrid G = GWorldMapFieldInfos[(int32)F].Grid;
    return GetValue(F, NearestCell(G, X, false), NearestCell(G, Y, true));
}

int32 FWorldMap::SampleBilinear256(EWorldMapField F, int64 X, int64 Y) const
{
    if (!IsAllocated())
    {
        return 0;
    }
    const EWorldMapGrid G = GWorldMapFieldInfos[(int32)F].Grid;
    const int64 C = GetCellVox(G);
    const int32 N = GetSize(G);
    const int64 RX = FMath::Clamp<int64>(X + AnchorXVox - OriginVox, 0, (int64)(N - 1) * C);
    const int64 RY = FMath::Clamp<int64>(Y + AnchorYVox - OriginVox, 0, (int64)(N - 1) * C);
    const int32 IX = (int32)(RX / C);
    const int32 IY = (int32)(RY / C);
    const int32 IX1 = FMath::Min(IX + 1, N - 1);
    const int32 IY1 = FMath::Min(IY + 1, N - 1);
    const int64 FX = RX - (int64)IX * C;
    const int64 FY = RY - (int64)IY * C;
    const int64 Bottom = (int64)GetValue(F, IX, IY) * (C - FX) + (int64)GetValue(F, IX1, IY) * FX;
    const int64 Top = (int64)GetValue(F, IX, IY1) * (C - FX) + (int64)GetValue(F, IX1, IY1) * FX;
    return (int32)WorldMapMath::FloorDiv64((Bottom * (C - FY) + Top * FY) * 256, C * C);
}

void FWorldMap::ComputeHeightRange()
{
    if (!IsAllocated())
    {
        return;
    }
    const uint8* Data = Fields[(int32)EWorldMapField::Height].GetData();
    const int64 Num = (int64)ReliefSize * ReliefSize;
    int32 Lo = MAX_int32;
    int32 Hi = MIN_int32;
    for (int64 Idx = 0; Idx < Num; ++Idx)
    {
        int16 H = 0;
        FMemory::Memcpy(&H, Data + Idx * 2, 2);
        Lo = FMath::Min<int32>(Lo, H);
        Hi = FMath::Max<int32>(Hi, H);
    }
    // Unites de 25 cm -> voxels, arrondis vers l'exterieur (bas vers -infini, haut vers +infini).
    MinHeightVox = (int32)WorldMapMath::FloorDiv64((int64)Lo * WorldMapHeightUnitCm, VoxelSizeCm);
    MaxHeightVox = (int32)-WorldMapMath::FloorDiv64(-(int64)Hi * WorldMapHeightUnitCm, VoxelSizeCm);
}

int32 FWorldMap::SampleHeightVox256(int64 X, int64 Y) const
{
    if (!IsAllocated())
    {
        return 0;
    }
    const int64 C = ReliefCellVox;
    const int32 N = ReliefSize;

    // Position relative au coin du domaine (ancrage compris), bornee : hors du domaine, on prolonge le bord.
    const int64 RX = FMath::Clamp<int64>(X + AnchorXVox - OriginVox, 0, (int64)(N - 1) * C);
    const int64 RY = FMath::Clamp<int64>(Y + AnchorYVox - OriginVox, 0, (int64)(N - 1) * C);

    // RX, RY >= 0 : la division ordinaire est deja une division vers -infini.
    const int32 IX0 = (int32)(RX / C);
    const int32 IY0 = (int32)(RY / C);
    const int64 FX = RX - (int64)IX0 * C;    // 0 <= FX < C (ou FX == 0 sur le dernier bord)
    const int64 FY = RY - (int64)IY0 * C;
    const int32 IX1 = FMath::Min(IX0 + 1, N - 1);
    const int32 IY1 = FMath::Min(IY0 + 1, N - 1);

    const int64 H00 = GetValue(EWorldMapField::Height, IX0, IY0);
    const int64 H10 = GetValue(EWorldMapField::Height, IX1, IY0);
    const int64 H01 = GetValue(EWorldMapField::Height, IX0, IY1);
    const int64 H11 = GetValue(EWorldMapField::Height, IX1, IY1);

    // Bilineaire en entiers : resultat en unites de hauteur multipliees par C^2.
    // Pire cas : 32767 * 2500^2 = 2e11, largement dans un int64.
    const int64 Bottom = H00 * (C - FX) + H10 * FX;
    const int64 Top = H01 * (C - FX) + H11 * FX;
    const int64 HeightTimesC2 = Bottom * (C - FY) + Top * FY;

    // Unites de 25 cm -> 1/256 de voxel : * 25 * 256 / VoxelSizeCm. Pire cas 2e11 * 6400 = 1,3e15 : tient dans un int64.
    const int64 Num = HeightTimesC2 * (int64)WorldMapHeightUnitCm * 256;
    const int64 Den = C * C * (int64)VoxelSizeCm;
    return (int32)WorldMapMath::FloorDiv64(Num, Den);
}

FWorldMapColumn FWorldMap::SampleColumn(int64 X, int64 Y) const
{
    FWorldMapColumn Out;
    if (!IsAllocated())
    {
        return Out;
    }
    Out.HeightVox256 = SampleHeightVox256(X, Y);

    const int32 MX = NearestCell(EWorldMapGrid::Macro, X, false);
    const int32 MY = NearestCell(EWorldMapGrid::Macro, Y, true);
    Out.Temperature = (int16)GetValue(EWorldMapField::Temperature, MX, MY);
    Out.Precipitation = (uint16)GetValue(EWorldMapField::Precipitation, MX, MY);
    Out.ClimateZone = (uint8)GetValue(EWorldMapField::ClimateZone, MX, MY);
    Out.Country = (uint8)GetValue(EWorldMapField::Country, MX, MY);

    const int32 RX = NearestCell(EWorldMapGrid::Relief, X, false);
    const int32 RY = NearestCell(EWorldMapGrid::Relief, Y, true);
    Out.Rock = (uint8)GetValue(EWorldMapField::Rock, RX, RY);
    Out.SoilDepth = (uint8)GetValue(EWorldMapField::SoilDepth, RX, RY);
    Out.SpecialRelief = (uint8)GetValue(EWorldMapField::SpecialRelief, RX, RY);
    Out.LakeId = (uint16)GetValue(EWorldMapField::LakeId, RX, RY);
    return Out;
}

namespace WorldMapMath
{
    /**
     * Poids de Catmull-Rom MULTIPLIES PAR 2, en Q16, pour une fraction T en Q16 (0..65536).
     * Catmull-Rom : w0 = (-t^3 + 2t^2 - t) / 2, w1 = (3t^3 - 5t^2 + 2) / 2, w2 = (-3t^3 + 4t^2 + t) / 2, w3 = (t^3 - t^2) / 2.
     * Sans la division par 2, la somme vaut EXACTEMENT 2 * 65536 quel que soit l'arrondi de t^2 et t^3
     * (les termes en t^3, t^2 et t s'annulent deux a deux) : pas de derive de l'altitude d'une colonne a l'autre.
     */
    FORCEINLINE void CatmullRomWeights2(int64 T, int64 W[4])
    {
        const int64 T2 = (T * T) >> 16;
        const int64 T3 = (T2 * T) >> 16;
        W[0] = -T3 + 2 * T2 - T;
        W[1] = 3 * T3 - 5 * T2 + 2 * 65536;
        W[2] = -3 * T3 + 4 * T2 + T;
        W[3] = T3 - T2;
    }

    /** Bilineaire entiere : V00 en (0, 0), V10 en (C, 0), V01 en (0, C), V11 en (C, C) ; FX, FY dans 0..C. */
    FORCEINLINE int64 Bilinear(int64 V00, int64 V10, int64 V01, int64 V11, int64 FX, int64 FY, int64 C)
    {
        const int64 Bottom = V00 * (C - FX) + V10 * FX;
        const int64 Top = V01 * (C - FX) + V11 * FX;
        return FloorDiv64(Bottom * (C - FY) + Top * FY, C * C);
    }
}

void FWorldMap::SampleRelief(int64 X, int64 Y, FWorldMapReliefSample& Out) const
{
    Out = FWorldMapReliefSample();
    if (!IsAllocated())
    {
        return;
    }
    const int64 C = ReliefCellVox;
    const int32 N = ReliefSize;

    // Cellule et fraction, comme SampleHeightVox256 (hors domaine : le bord est prolonge).
    const int64 RX = FMath::Clamp<int64>(X + AnchorXVox - OriginVox, 0, (int64)(N - 1) * C);
    const int64 RY = FMath::Clamp<int64>(Y + AnchorYVox - OriginVox, 0, (int64)(N - 1) * C);
    const int32 IX = (int32)(RX / C);
    const int32 IY = (int32)(RY / C);
    const int64 FX = RX - (int64)IX * C;
    const int64 FY = RY - (int64)IY * C;

    // Les 4 x 4 echantillons autour de la cellule : colonnes IX-1 .. IX+2, lignes IY-1 .. IY+2 (bornees).
    const uint8* HeightData = Fields[(int32)EWorldMapField::Height].GetData();
    int64 H[4][4];
    int64 Lo = MAX_int64;
    int64 Hi = MIN_int64;
    for (int32 J = 0; J < 4; ++J)
    {
        const int64 Row = (int64)FMath::Clamp(IY - 1 + J, 0, N - 1) * N;
        for (int32 I = 0; I < 4; ++I)
        {
            int16 V = 0;
            FMemory::Memcpy(&V, HeightData + (Row + FMath::Clamp(IX - 1 + I, 0, N - 1)) * 2, 2);
            H[J][I] = V;
            Lo = FMath::Min<int64>(Lo, V);
            Hi = FMath::Max<int64>(Hi, V);
        }
    }

    // 1) Altitude : Catmull-Rom en X sur chaque ligne, puis en Y. Les poids sont doubles (somme 2^17) :
    //    le resultat vaut l'altitude (unites de 25 cm) multipliee par 2^34. Pire cas : 2^15 * 1,25 * 2^17 * 1,25 * 2^17 < 2^50.
    int64 WX[4];
    int64 WY[4];
    WorldMapMath::CatmullRomWeights2(FX * 65536 / C, WX);
    WorldMapMath::CatmullRomWeights2(FY * 65536 / C, WY);
    int64 Acc = 0;
    for (int32 J = 0; J < 4; ++J)
    {
        const int64 Row = WX[0] * H[J][0] + WX[1] * H[J][1] + WX[2] * H[J][2] + WX[3] * H[J][3];
        Acc += WY[J] * Row;
    }
    // Catmull-Rom peut depasser legerement ses echantillons pres d'un sommet ou d'un creux : on borne aux 16 valeurs lues.
    // Le haut de la carte reste ainsi le vrai maximum (GetMaxHeightVox), sans marge a deviner.
    Acc = FMath::Clamp<int64>(Acc, Lo * ((int64)1 << 34), Hi * ((int64)1 << 34));   // produit, pas decalage : Lo peut etre negatif
    // Altitude en Q16 (unites de 25 cm * 65536), puis en 1/256 de voxel : * 25 * 256 / (65536 * VoxelSizeCm).
    const int64 HeightQ16 = WorldMapMath::FloorDiv64(Acc, (int64)1 << 18);
    Out.HeightVox256 = (int32)WorldMapMath::FloorDiv64(HeightQ16 * WorldMapHeightUnitCm * 256, (int64)65536 * VoxelSizeCm);

    // 2) Pente aux 4 echantillons de la cellule : plus forte des deux differences centrees, puis bilineaire.
    //    Difference centree sur deux pas -> denivele par pas = moitie ; unites de 25 cm -> cm.
    auto SlopeAt = [&H](int32 J, int32 I) -> int64
        {
            const int64 DX = FMath::Abs(H[J][I + 1] - H[J][I - 1]);
            const int64 DY = FMath::Abs(H[J + 1][I] - H[J - 1][I]);
            return FMath::Max(DX, DY) * WorldMapHeightUnitCm / 2;
        };
    Out.SlopeCm = (int32)WorldMapMath::Bilinear(SlopeAt(1, 1), SlopeAt(1, 2), SlopeAt(2, 1), SlopeAt(2, 2), FX, FY, C);

    // 3) Surface drainee et sol : bilineaires sur les 4 echantillons de la cellule.
    const int32 IX1 = FMath::Min(IX + 1, N - 1);
    const int32 IY1 = FMath::Min(IY + 1, N - 1);
    const int64 I00 = (int64)IY * N + IX;
    const int64 I10 = (int64)IY * N + IX1;
    const int64 I01 = (int64)IY1 * N + IX;
    const int64 I11 = (int64)IY1 * N + IX1;
    const uint8* Area = Fields[(int32)EWorldMapField::DrainageArea].GetData();
    const uint8* Soil = Fields[(int32)EWorldMapField::SoilDepth].GetData();
    Out.Drainage256 = (int32)WorldMapMath::Bilinear((int64)Area[I00] * 256, (int64)Area[I10] * 256, (int64)Area[I01] * 256, (int64)Area[I11] * 256, FX, FY, C);
    Out.SoilDm256 = (int32)WorldMapMath::Bilinear((int64)Soil[I00] * 256, (int64)Soil[I10] * 256, (int64)Soil[I01] * 256, (int64)Soil[I11] * 256, FX, FY, C);
}

uint32 FWorldMap::ComputeChecksum() const
{
    // 1) Identite : deux cartes de reglages differents n'ont jamais la meme somme, meme si leurs octets coincident.
    const int32 Identity[] = {
        (int32)WorldMapGeneratorVersion, Seed, VoxelSizeCm, SeaLevelVox,
        Params.DomainSizeKm, Params.MacroCellM, Params.ReliefCellM,
        (int32)InputFingerprint, (int32)EWorldMapField::Count };
    uint32 Crc = FCrc::MemCrc32(Identity, sizeof(Identity));

    // 2) Les champs, dans l'ordre fixe d'EWorldMapField. Les octets sont en petit-boutiste sur toutes nos
    //    plateformes (Windows et Linux x64) : la meme carte donne les memes octets, donc la meme somme.
    for (const TArray<uint8>& F : Fields)
    {
        Crc = FCrc::MemCrc32(F.GetData(), F.Num(), Crc);
    }
    return Crc;
}
