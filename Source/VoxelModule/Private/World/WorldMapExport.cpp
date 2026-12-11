#include "World/WorldMapExport.h"

#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"

// Les couleurs ne servent qu'a l'affichage : les flottants sont permis ici (rien n'entre dans la somme).
namespace WorldMapExportColors
{
    /** Melange lineaire de deux couleurs, T dans [0, 1]. */
    FColor Mix(const FColor& A, const FColor& B, float T)
    {
        T = FMath::Clamp(T, 0.0f, 1.0f);
        return FColor(
            (uint8)FMath::RoundToInt(FMath::Lerp((float)A.R, (float)B.R, T)),
            (uint8)FMath::RoundToInt(FMath::Lerp((float)A.G, (float)B.G, T)),
            (uint8)FMath::RoundToInt(FMath::Lerp((float)A.B, (float)B.B, T)),
            255);
    }

    /** Teintes hypsometriques : bleus sous la mer (plus fonce = plus profond), puis vert, ocre, brun, blanc. */
    FColor Altitude(int32 V, int32 SeaQ, int32 Min, int32 Max)
    {
        if (V <= SeaQ)
        {
            const float Depth = (float)(SeaQ - V) / (float)FMath::Max(SeaQ - Min, 1);
            return Mix(FColor(110, 170, 230), FColor(10, 30, 90), Depth);
        }
        const float T = (float)(V - SeaQ) / (float)FMath::Max(Max - SeaQ, 1);
        if (T < 0.4f)  return Mix(FColor(70, 140, 60), FColor(200, 190, 110), T / 0.4f);
        if (T < 0.75f) return Mix(FColor(200, 190, 110), FColor(130, 90, 60), (T - 0.4f) / 0.35f);
        return Mix(FColor(130, 90, 60), FColor(250, 250, 250), (T - 0.75f) / 0.25f);
    }

    /** Une couleur vive et stable par valeur ; 0 = noir (aucune plaque, aucun lac...). */
    FColor Category(int32 V)
    {
        if (V == 0)
        {
            return FColor(0, 0, 0, 255);
        }
        // Multiplication de Knuth : deux valeurs voisines donnent des couleurs tres differentes.
        const uint32 H = (uint32)V * 2654435761u;
        // | 0x40 : jamais trop sombre, pour ne pas confondre avec le noir de la valeur 0.
        return FColor((uint8)((H >> 24) | 0x40), (uint8)((H >> 16) | 0x40), (uint8)((H >> 8) | 0x40), 255);
    }
}

void FWorldMapExport::PreloadOnGameThread()
{
    check(IsInGameThread());
    FModuleManager::LoadModuleChecked<IImageWrapperModule>(FName(TEXT("ImageWrapper")));
}

FString FWorldMapExport::GetExportDir(const FWorldMap& Map)
{
    return FPaths::ProjectSavedDir() / TEXT("World") / TEXT("Export")
        / FString::Printf(TEXT("%d_%u"), Map.GetSeed(), WorldMapGeneratorVersion);
}

bool FWorldMapExport::ExportFieldPng(const FWorldMap& Map, EWorldMapField F, const FString& Path, FString& OutInfo)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(WorldMap_ExportPng);
    if (!Map.IsAllocated())
    {
        OutInfo = TEXT("carte vide");
        return false;
    }
    const double T0 = FPlatformTime::Seconds();
    const FWorldMapFieldInfo& Info = GetWorldMapFieldInfo(F);
    const int32 N = Map.GetSize(Info.Grid);

    // 1) Plage des valeurs (pour etirer les degrades et pour l'afficher).
    int32 Min = MAX_int32;
    int32 Max = MIN_int32;
    for (int32 y = 0; y < N; ++y)
    {
        for (int32 x = 0; x < N; ++x)
        {
            const int32 V = Map.GetValue(F, x, y);
            Min = FMath::Min(Min, V);
            Max = FMath::Max(Max, V);
        }
    }

    // Niveau de la mer en unites de hauteur (25 cm), arrondi vers le bas.
    const int32 SeaQ = FMath::FloorToInt((float)Map.GetSeaLevelVox() * (float)Map.GetVoxelSizeCm() / (float)WorldMapHeightUnitCm);

    // 2) Pixels. FColor est range B, G, R, A en memoire : c'est le format BGRA attendu plus bas.
    TArray<FColor> Pixels;
    Pixels.SetNumUninitialized(N * N);
    for (int32 y = 0; y < N; ++y)
    {
        for (int32 x = 0; x < N; ++x)
        {
            const int32 V = Map.GetValue(F, x, y);
            FColor C;
            switch (Info.Kind)
            {
            case EWorldMapFieldKind::Altitude:
                C = WorldMapExportColors::Altitude(V, SeaQ, Min, Max);
                break;
            case EWorldMapFieldKind::Category:
                C = WorldMapExportColors::Category(V);
                break;
            case EWorldMapFieldKind::Angle:
                // 256 = un tour : la valeur est directement la teinte sur 8 bits.
                C = FLinearColor::MakeFromHSV8((uint8)(V & 0xFF), 200, 230).ToFColor(true);
                break;
            default:
            {
                const uint8 G = (Max > Min) ? (uint8)(((int64)(V - Min) * 255) / (Max - Min)) : 128;
                C = FColor(G, G, G, 255);
                break;
            }
            }
            Pixels[x + y * N] = C;
        }
    }

    // 3) Compression PNG et ecriture.
    // GetModulePtr ne charge rien : utilisable hors du game thread (voir PreloadOnGameThread).
    IImageWrapperModule* Module = FModuleManager::GetModulePtr<IImageWrapperModule>(FName(TEXT("ImageWrapper")));
    if (!Module)
    {
        OutInfo = TEXT("module ImageWrapper non charge (PreloadOnGameThread oublie)");
        return false;
    }
    TSharedPtr<IImageWrapper> Wrapper = Module->CreateImageWrapper(EImageFormat::PNG);
    if (!Wrapper.IsValid()
        || !Wrapper->SetRaw(Pixels.GetData(), (int64)Pixels.Num() * (int64)sizeof(FColor), N, N, ERGBFormat::BGRA, 8))
    {
        OutInfo = TEXT("ImageWrapper PNG indisponible");
        return false;
    }
    const TArray64<uint8> Png = Wrapper->GetCompressed();
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), /*Tree*/ true);
    if (Png.Num() == 0 || Png.Num() > (int64)MAX_int32
        || !FFileHelper::SaveArrayToFile(TArrayView<const uint8>(Png.GetData(), (int32)Png.Num()), *Path))
    {
        OutInfo = FString::Printf(TEXT("ecriture de %s impossible"), *Path);
        return false;
    }

    OutInfo = FString::Printf(TEXT("%s : %d x %d, min %d, max %d, %.0f ms"),
        Info.Name, N, N, Min, Max, (FPlatformTime::Seconds() - T0) * 1000.0);
    return true;
}
