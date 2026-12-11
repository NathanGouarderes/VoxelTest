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

int32 FWorldMap::NearestIndex(EWorldMapGrid G, int64 V) const
{
    const int64 Cell = GetCellVox(G);
    // + Cell / 2 puis division vers -infini = arrondi au plus proche echantillon.
    const int64 I = WorldMapMath::FloorDiv64(V - OriginVox + Cell / 2, Cell);
    return (int32)FMath::Clamp<int64>(I, 0, GetSize(G) - 1);
}

int32 FWorldMap::SampleHeightVox256(int64 X, int64 Y) const
{
    if (!IsAllocated())
    {
        return 0;
    }
    const int64 C = ReliefCellVox;
    const int32 N = ReliefSize;

    // Position relative au coin du domaine, bornee : hors du domaine, on prolonge le bord.
    const int64 RX = FMath::Clamp<int64>(X - OriginVox, 0, (int64)(N - 1) * C);
    const int64 RY = FMath::Clamp<int64>(Y - OriginVox, 0, (int64)(N - 1) * C);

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

    const int32 MX = NearestIndex(EWorldMapGrid::Macro, X);
    const int32 MY = NearestIndex(EWorldMapGrid::Macro, Y);
    Out.Temperature = (int16)GetValue(EWorldMapField::Temperature, MX, MY);
    Out.Precipitation = (uint16)GetValue(EWorldMapField::Precipitation, MX, MY);
    Out.ClimateZone = (uint8)GetValue(EWorldMapField::ClimateZone, MX, MY);
    Out.Country = (uint8)GetValue(EWorldMapField::Country, MX, MY);

    const int32 RX = NearestIndex(EWorldMapGrid::Relief, X);
    const int32 RY = NearestIndex(EWorldMapGrid::Relief, Y);
    Out.Rock = (uint8)GetValue(EWorldMapField::Rock, RX, RY);
    Out.SoilDepth = (uint8)GetValue(EWorldMapField::SoilDepth, RX, RY);
    Out.SpecialRelief = (uint8)GetValue(EWorldMapField::SpecialRelief, RX, RY);
    Out.LakeId = (uint16)GetValue(EWorldMapField::LakeId, RX, RY);
    return Out;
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
