#include "World/FWorldMapBuilder.h"

#include "Structs/FTerrainGenerator.h"
#include "Structs/FTerrainConfig.h"

#include "Async/ParallelFor.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/Compression.h"
#include "Misc/Crc.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

// =====================================================================
//  Fichier de cache
// =====================================================================

FString FWorldMapFile::GetCachePath(int32 Seed)
{
    // Saved/World/<graine>_<version>.vxmap : une nouvelle version de l'algorithme n'ecrase jamais l'ancien fichier.
    return FPaths::ProjectSavedDir() / TEXT("World") / FString::Printf(TEXT("%d_%u.vxmap"), Seed, WorldMapGeneratorVersion);
}

bool FWorldMapFile::SaveToBytes(const FWorldMap& Map, uint32 Checksum, TArray<uint8>& OutBytes, FString& OutError)
{
    OutBytes.Reset();
    FMemoryWriter Writer(OutBytes);

    // FArchive << prend des references non const : copies locales.
    uint32 M = Magic;
    uint32 Fmt = FormatVersion;
    uint32 Gen = WorldMapGeneratorVersion;
    int32 Seed = Map.GetSeed();
    int32 VoxelSize = Map.GetVoxelSizeCm();
    int32 Sea = Map.GetSeaLevelVox();
    int32 Domain = Map.GetParams().DomainSizeKm;
    int32 MacroM = Map.GetParams().MacroCellM;
    int32 ReliefM = Map.GetParams().ReliefCellM;
    uint32 Fingerprint = Map.GetInputFingerprint();
    uint32 Sum = Checksum;
    int32 FieldCount = (int32)EWorldMapField::Count;
    Writer << M << Fmt << Gen << Seed << VoxelSize << Sea << Domain << MacroM << ReliefM << Fingerprint << Sum << FieldCount;

    TArray<uint8> Compressed;   // reutilise d'un champ a l'autre
    for (int32 i = 0; i < (int32)EWorldMapField::Count; ++i)
    {
        const EWorldMapField F = (EWorldMapField)i;
        int32 RawSize = (int32)Map.GetFieldBytes(F);   // < 2 Gio, garanti par FWorldMap::Allocate
        const int32 Bound = FCompression::CompressMemoryBound(NAME_Zlib, RawSize);
        Compressed.SetNumUninitialized(Bound, EAllowShrinking::No);
        int32 CompSize = Bound;
        if (!FCompression::CompressMemory(NAME_Zlib, Compressed.GetData(), CompSize, Map.GetFieldData(F), RawSize))
        {
            OutError = FString::Printf(TEXT("compression du champ %s impossible"), GetWorldMapFieldInfo(F).Name);
            return false;
        }
        Writer << RawSize << CompSize;
        Writer.Serialize(Compressed.GetData(), CompSize);
    }
    return !Writer.IsError();
}

bool FWorldMapFile::LoadFromBytes(const TArray<uint8>& Bytes, const FWorldMapParams& Params, int32 Seed, int32 VoxelSizeCm,
    int32 SeaLevelVox, uint32 InputFingerprint, FWorldMap& OutMap, uint32& OutChecksum, FString& OutError)
{
    FMemoryReader Reader(Bytes);
    uint32 M = 0, Fmt = 0, Gen = 0, Fingerprint = 0, Sum = 0;
    int32 FileSeed = 0, VoxelSize = 0, Sea = 0, Domain = 0, MacroM = 0, ReliefM = 0, FieldCount = 0;
    Reader << M << Fmt << Gen << FileSeed << VoxelSize << Sea << Domain << MacroM << ReliefM << Fingerprint << Sum << FieldCount;
    if (Reader.IsError() || M != Magic)
    {
        OutError = TEXT("pas un fichier de carte (en-tete illisible)");
        return false;
    }
    // Chaque ecart a son message : c'est ce qui permet de comprendre pourquoi le cache est recalcule.
    if (Fmt != FormatVersion)               { OutError = FString::Printf(TEXT("format %u, attendu %u"), Fmt, FormatVersion); return false; }
    if (Gen != WorldMapGeneratorVersion)    { OutError = FString::Printf(TEXT("version de generateur %u, attendue %u"), Gen, WorldMapGeneratorVersion); return false; }
    if (FileSeed != Seed)                   { OutError = FString::Printf(TEXT("graine %d, attendue %d"), FileSeed, Seed); return false; }
    if (VoxelSize != VoxelSizeCm || Sea != SeaLevelVox)
    {
        OutError = FString::Printf(TEXT("voxel %d cm / mer %d vox, attendus %d cm / %d vox"), VoxelSize, Sea, VoxelSizeCm, SeaLevelVox);
        return false;
    }
    if (Domain != Params.DomainSizeKm || MacroM != Params.MacroCellM || ReliefM != Params.ReliefCellM)
    {
        OutError = FString::Printf(TEXT("grilles %d km / %d m / %d m, attendues %d km / %d m / %d m"),
            Domain, MacroM, ReliefM, Params.DomainSizeKm, Params.MacroCellM, Params.ReliefCellM);
        return false;
    }
    if (Fingerprint != InputFingerprint)
    {
        OutError = FString::Printf(TEXT("empreinte des entrees %08x, attendue %08x (reglages du terrain changes ?)"), Fingerprint, InputFingerprint);
        return false;
    }
    if (FieldCount != (int32)EWorldMapField::Count)
    {
        OutError = FString::Printf(TEXT("%d champs, attendus %d"), FieldCount, (int32)EWorldMapField::Count);
        return false;
    }

    if (!OutMap.Allocate(Params, Seed, VoxelSizeCm, SeaLevelVox, OutError))
    {
        return false;
    }
    OutMap.SetInputFingerprint(InputFingerprint);

    for (int32 i = 0; i < (int32)EWorldMapField::Count; ++i)
    {
        const EWorldMapField F = (EWorldMapField)i;
        int32 RawSize = 0, CompSize = 0;
        Reader << RawSize << CompSize;
        const int64 Pos = Reader.Tell();
        if (Reader.IsError() || RawSize != (int32)OutMap.GetFieldBytes(F) || CompSize <= 0 || Pos + CompSize > (int64)Bytes.Num())
        {
            OutError = FString::Printf(TEXT("champ %s : tailles incoherentes (fichier tronque ?)"), GetWorldMapFieldInfo(F).Name);
            return false;
        }
        // Decompression DIRECTEMENT dans le champ : aucune copie intermediaire.
        if (!FCompression::UncompressMemory(NAME_Zlib, OutMap.GetMutableFieldData(F), RawSize, Bytes.GetData() + Pos, CompSize))
        {
            OutError = FString::Printf(TEXT("champ %s : decompression impossible (fichier abime)"), GetWorldMapFieldInfo(F).Name);
            return false;
        }
        Reader.Seek(Pos + CompSize);
    }

    // Derniere preuve : la somme recalculee sur ce qu'on vient de lire.
    OutChecksum = OutMap.ComputeChecksum();
    if (OutChecksum != Sum)
    {
        OutError = FString::Printf(TEXT("somme %08x, l'en-tete annonce %08x (fichier abime)"), OutChecksum, Sum);
        return false;
    }
    return true;
}

bool FWorldMapFile::WriteAtomic(const FString& Path, const TArray<uint8>& Bytes, FString& OutError)
{
    IFileManager& FM = IFileManager::Get();
    // Nom temporaire UNIQUE : en PIE, le serveur et le client peuvent ecrire la meme carte au meme moment.
    const FString TmpPath = Path + TEXT(".") + FGuid::NewGuid().ToString(EGuidFormats::Digits) + TEXT(".tmp");
    FM.MakeDirectory(*FPaths::GetPath(Path), /*Tree*/ true);   // Saved/World n'existe pas au premier lancement
    if (!FFileHelper::SaveArrayToFile(Bytes, *TmpPath))
    {
        FM.Delete(*TmpPath, false, true, true);
        OutError = FString::Printf(TEXT("ecriture de %s impossible"), *TmpPath);
        return false;
    }
    // Remplacement : le lecteur voit l'ancien fichier entier ou le nouveau entier, jamais un melange.
    if (!FM.Move(*Path, *TmpPath, /*Replace*/ true, /*EvenIfReadOnly*/ true))
    {
        FM.Delete(*TmpPath, false, true, true);
        OutError = FString::Printf(TEXT("renommage vers %s impossible"), *Path);
        return false;
    }
    return true;
}

// =====================================================================
//  Construction
// =====================================================================

uint32 FWorldMapBuilder::ComputeInputFingerprint(const FTerrainGenerator& Gen, const FWorldMap& Map)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(WorldMap_Fingerprint);
    // 8 x 8 points repartis sur le domaine, decales d'un nombre impair de voxels pour ne pas tomber
    // tous sur des noeuds du reseau de bruit (ou certains bruits valent 0 quels que soient les reglages).
    const int64 Span = Map.GetCellVox(EWorldMapGrid::Relief) * (int64)(Map.GetSize(EWorldMapGrid::Relief) - 1);
    int32 Samples[64];
    for (int32 j = 0; j < 8; ++j)
    {
        for (int32 i = 0; i < 8; ++i)
        {
            const int64 X = Map.GetOriginVox() + Span * (2 * i + 1) / 16 + 37;
            const int64 Y = Map.GetOriginVox() + Span * (2 * j + 1) / 16 + 53;
            // Seizieme de voxel : assez fin pour voir un reglage change, assez gros pour ignorer le bruit d'arrondi.
            Samples[i + j * 8] = FMath::FloorToInt(Gen.ComputeNaturalHeight((float)X, (float)Y) * 16.0f);
        }
    }
    return FCrc::MemCrc32(Samples, sizeof(Samples));
}

void FWorldMapBuilder::BuildProvisional(const TSharedPtr<const FTerrainConfig, ESPMode::ThreadSafe>& Config, FWorldMap& Map)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(WorldMap_BuildProvisional);
    const int32 N = Map.GetSize(EWorldMapGrid::Relief);
    const int64 Cell = Map.GetCellVox(EWorldMapGrid::Relief);
    const int64 Origin = Map.GetOriginVox();
    const float VoxelToUnit = (float)Map.GetVoxelSizeCm() / (float)WorldMapHeightUnitCm;   // 10 cm / 25 cm = 0,4
    uint8* HeightData = Map.GetMutableFieldData(EWorldMapField::Height);

    // Decoupage en blocs de lignes. Chaque bloc a SON generateur (regle du projet : jamais de partage de bruit)
    // et n'ecrit que SES lignes : aucun verrou, et le resultat ne depend pas de l'ordre d'execution des blocs.
    constexpr int32 NumBlocks = 128;
    const int32 RowsPerBlock = (N + NumBlocks - 1) / NumBlocks;
    ParallelFor(NumBlocks, [&](int32 Block)
        {
            const int32 Y0 = Block * RowsPerBlock;
            const int32 Y1 = FMath::Min(Y0 + RowsPerBlock, N);
            if (Y0 >= Y1)
            {
                return;
            }
            FTerrainGenerator Gen;
            Gen.SetConfig(Config);
            if (!Gen.IsReady())
            {
                return;
            }
            for (int32 y = Y0; y < Y1; ++y)
            {
                const float WY = (float)(Origin + (int64)y * Cell);   // < 2^24 voxels : exact en float
                for (int32 x = 0; x < N; ++x)
                {
                    const float WX = (float)(Origin + (int64)x * Cell);
                    // NATUREL : sans rivieres ni routes (ce sont des consommateurs de la carte, pas des entrees).
                    const float H = Gen.ComputeNaturalHeight(WX, WY);
                    const int32 Q = FMath::Clamp(FMath::RoundToInt(H * VoxelToUnit), (int32)MIN_int16, (int32)MAX_int16);
                    const int16 V = (int16)Q;
                    FMemory::Memcpy(HeightData + ((int64)y * N + x) * 2, &V, 2);
                }
            }
        });
}

bool FWorldMapBuilder::LoadOrBuild(const FWorldMapParams& Params, int32 Seed, int32 VoxelSizeCm, int32 SeaLevelVox,
    const TSharedPtr<const FTerrainConfig, ESPMode::ThreadSafe>& Config, bool bForceRebuild,
    FWorldMap& OutMap, FWorldMapBuildReport& Report)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(WorldMap_LoadOrBuild);
    const double T0 = FPlatformTime::Seconds();
    Report = FWorldMapBuildReport();
    Report.CachePath = FWorldMapFile::GetCachePath(Seed);

    FString Error;
    if (!OutMap.Allocate(Params, Seed, VoxelSizeCm, SeaLevelVox, Error))
    {
        Report.Message = TEXT("reglages refuses : ") + Error;
        return false;
    }

    // 1) Empreinte des entrees (un generateur PRIVE a cet appel).
    uint32 Fingerprint = 0;
    {
        const double T = FPlatformTime::Seconds();
        FTerrainGenerator Gen;
        Gen.SetConfig(Config);
        if (!Gen.IsReady())
        {
            Report.Message = TEXT("config de terrain absente");
            return false;
        }
        Fingerprint = ComputeInputFingerprint(Gen, OutMap);
        OutMap.SetInputFingerprint(Fingerprint);
        Report.FingerprintMs = (FPlatformTime::Seconds() - T) * 1000.0;
    }

    // 2) Cache disque.
    if (Params.bUseDiskCache && !bForceRebuild)
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(WorldMap_LoadCache);
        const double T = FPlatformTime::Seconds();
        TArray<uint8> Bytes;
        if (FFileHelper::LoadFileToArray(Bytes, *Report.CachePath, FILEREAD_Silent))
        {
            uint32 Sum = 0;
            if (FWorldMapFile::LoadFromBytes(Bytes, Params, Seed, VoxelSizeCm, SeaLevelVox, Fingerprint, OutMap, Sum, Error))
            {
                Report.bOk = true;
                Report.bFromCache = true;
                Report.Checksum = Sum;
                Report.FileBytes = Bytes.Num();
                Report.MemoryBytes = OutMap.GetAllocatedBytes();
                Report.LoadMs = (FPlatformTime::Seconds() - T) * 1000.0;
                Report.TotalMs = (FPlatformTime::Seconds() - T0) * 1000.0;
                return true;
            }
            Report.Message = TEXT("cache ecarte : ") + Error;
            // La lecture a pu remplir la carte a moitie : on repart d'une carte vierge.
            if (!OutMap.Allocate(Params, Seed, VoxelSizeCm, SeaLevelVox, Error))
            {
                Report.Message += TEXT(" ; reallocation impossible : ") + Error;
                return false;
            }
            OutMap.SetInputFingerprint(Fingerprint);
        }
        else
        {
            Report.Message = TEXT("pas de cache");
        }
        Report.LoadMs = (FPlatformTime::Seconds() - T) * 1000.0;
    }
    else
    {
        Report.Message = bForceRebuild ? TEXT("recalcul force") : TEXT("cache desactive");
    }

    // 3) Calcul.
    {
        const double T = FPlatformTime::Seconds();
        BuildProvisional(Config, OutMap);
        Report.BuildMs = (FPlatformTime::Seconds() - T) * 1000.0;
    }
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(WorldMap_Checksum);
        const double T = FPlatformTime::Seconds();
        Report.Checksum = OutMap.ComputeChecksum();
        Report.ChecksumMs = (FPlatformTime::Seconds() - T) * 1000.0;
    }
    Report.MemoryBytes = OutMap.GetAllocatedBytes();
    Report.bOk = true;

    // 4) Ecriture du cache. Un echec n'empeche pas de jouer : on le dit, c'est tout.
    if (Params.bUseDiskCache)
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(WorldMap_SaveCache);
        const double T = FPlatformTime::Seconds();
        TArray<uint8> Bytes;
        if (FWorldMapFile::SaveToBytes(OutMap, Report.Checksum, Bytes, Error) && FWorldMapFile::WriteAtomic(Report.CachePath, Bytes, Error))
        {
            Report.bCacheWritten = true;
            Report.FileBytes = Bytes.Num();
        }
        else
        {
            Report.Message += TEXT(" ; ecriture du cache impossible : ") + Error;
        }
        Report.SaveMs = (FPlatformTime::Seconds() - T) * 1000.0;
    }
    Report.TotalMs = (FPlatformTime::Seconds() - T0) * 1000.0;
    return true;
}
