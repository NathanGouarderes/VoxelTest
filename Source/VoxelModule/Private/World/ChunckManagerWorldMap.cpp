// Carte du monde (mission terrain, phase 1) : construction, publication, somme de controle, commandes de debug.
// Fichier separe de ChunckManager.cpp, comme ChunckManagerRivers.cpp : ce sont des fonctions MEMBRES
// de AChunckManager, definies ici pour ne pas alourdir le coeur du manager.
// Le terrain NE LIT PAS encore la carte : rien ici n'est sur le chemin de generation des chunks.

#include "ChunckManager.h"
#include "World/FWorldMap.h"
#include "World/FWorldMapBuilder.h"
#include "World/WorldMapExport.h"

#include "Async/Async.h"
#include "Engine/World.h"
#include "EngineUtils.h"                  // TActorIterator
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Tasks/Task.h"

namespace WorldMapDebug
{
    /** Role de cette machine, pour que les logs du serveur et des clients se lisent cote a cote. */
    const TCHAR* NetRoleName(const AActor& Actor)
    {
        switch (Actor.GetNetMode())
        {
        case NM_DedicatedServer: return TEXT("serveur dedie");
        case NM_ListenServer:    return TEXT("serveur");
        case NM_Client:          return TEXT("client");
        default:                 return TEXT("solo");
        }
    }

    /** Le manager du monde de la console (en PIE, chaque fenetre a son monde). */
    AChunckManager* FindManager(UWorld* World)
    {
        if (!World)
        {
            return nullptr;
        }
        TActorIterator<AChunckManager> It(World);   // le premier suffit : les doublons s'autodetruisent (BeginPlay)
        return It ? *It : nullptr;
    }

    double ToMo(int64 Bytes)
    {
        return (double)Bytes / (1024.0 * 1024.0);
    }
}

void AChunckManager::StartWorldMapBuild(bool bForceRebuild)
{
    if (!WorldMapParams.bEnabled)
    {
        UE_LOG(LogTemp, Display, TEXT("WORLDMAP | %s : carte desactivee (WorldMapParams.bEnabled)"), WorldMapDebug::NetRoleName(*this));
        return;
    }
    if (!TerrainConfig.IsValid())
    {
        return;
    }
    if (bWorldMapBuildInFlight)
    {
        UE_LOG(LogTemp, Warning, TEXT("WORLDMAP | calcul deja en cours : demande ignoree"));
        return;
    }
    bWorldMapBuildInFlight = true;

    // Tout est COPIE avant de partir sur un worker : l'editeur peut changer les reglages pendant le calcul,
    // et le worker ne doit jamais lire un membre de l'acteur (il peut mourir avant la fin, fin de PIE).
    const FWorldMapParams Params = WorldMapParams;
    const int32 Seed = TerrainConfig->Global.MasterSeed;      // la graine qui fait le terrain
    const int32 VoxelSizeCm = (int32)VoxelSize;
    const int32 SeaLevelVox = (int32)TerrainConfig->Global.SeaLevel;
    const TSharedPtr<const FTerrainConfig, ESPMode::ThreadSafe> Config = TerrainConfig;   // immuable, garde en vie par le compteur
    TWeakObjectPtr<AChunckManager> WeakThis(this);

    UE::Tasks::Launch(UE_SOURCE_LOCATION, [Params, Seed, VoxelSizeCm, SeaLevelVox, Config, bForceRebuild, WeakThis]()
        {
            TSharedPtr<FWorldMap, ESPMode::ThreadSafe> Map = MakeShared<FWorldMap, ESPMode::ThreadSafe>();
            FWorldMapBuildReport Report;
            FWorldMapBuilder::LoadOrBuild(Params, Seed, VoxelSizeCm, SeaLevelVox, Config, bForceRebuild, *Map, Report);

            // Publication au game thread. La carte passe en const : plus personne ne la modifiera.
            FWorldMapPtr Published = Report.bOk ? FWorldMapPtr(Map) : FWorldMapPtr();
            AsyncTask(ENamedThreads::GameThread, [WeakThis, Published, Report]()
                {
                    if (AChunckManager* Manager = WeakThis.Get())
                    {
                        Manager->OnWorldMapReady(Published, Report);
                    }
                });
        });
}

void AChunckManager::OnWorldMapReady(FWorldMapPtr NewMap, const FWorldMapBuildReport& Report)
{
    bWorldMapBuildInFlight = false;
    WorldMapReport = Report;
    const TCHAR* Role = WorldMapDebug::NetRoleName(*this);
    if (!NewMap.IsValid())
    {
        UE_LOG(LogTemp, Error, TEXT("WORLDMAP | %s : carte NON construite : %s"), Role, *Report.Message);
        return;
    }

    const uint32 Previous = WorldMapChecksum;
    // Publication : un lecteur qui tient encore l'ancienne carte la garde jusqu'au bout (compteur de references).
    WorldMap = NewMap;
    WorldMapChecksum = Report.Checksum;

    UE_LOG(LogTemp, Display,
        TEXT("WORLDMAP | %s : somme %08x | %s en %.0f ms (empreinte %.0f, lecture %.0f, calcul %.0f, somme %.0f, ecriture %.0f) | %.1f Mo en memoire, fichier %.1f Mo | %s"),
        Role, WorldMapChecksum, Report.bFromCache ? TEXT("relue du cache") : TEXT("calculee"),
        Report.TotalMs, Report.FingerprintMs, Report.LoadMs, Report.BuildMs, Report.ChecksumMs, Report.SaveMs,
        WorldMapDebug::ToMo(Report.MemoryBytes), WorldMapDebug::ToMo(Report.FileBytes), *Report.Message);

    // Second calcul (WorldMap.Rebuild) : meme machine, meme entrees -> la somme DOIT etre la meme.
    if (Previous != 0)
    {
        if (Previous == WorldMapChecksum)
        {
            UE_LOG(LogTemp, Display, TEXT("WORLDMAP | %s : meme somme que la carte precedente : calcul deterministe sur cette machine"), Role);
        }
        else
        {
            UE_LOG(LogTemp, Warning, TEXT("WORLDMAP | %s : la somme a CHANGE (%08x -> %08x) : reglages modifies, ou calcul non deterministe"),
                Role, Previous, WorldMapChecksum);
        }
    }

    if (HasAuthority())
    {
        ServerWorldMapChecksum = WorldMapChecksum;   // repliquee : chaque client compare a la sienne
    }
    else
    {
        CheckWorldMapChecksum();   // la valeur du serveur est peut-etre deja arrivee
    }
}

void AChunckManager::OnRep_ServerWorldMapChecksum()
{
    CheckWorldMapChecksum();   // la carte locale n'existe peut-etre pas encore : OnWorldMapReady refera le test
}

void AChunckManager::CheckWorldMapChecksum()
{
    if (HasAuthority() || ServerWorldMapChecksum == 0u || WorldMapChecksum == 0u)
    {
        return;   // il faut les deux valeurs
    }
    if (ServerWorldMapChecksum == WorldMapChecksum)
    {
        UE_LOG(LogTemp, Display, TEXT("WORLDMAP | client : carte identique au serveur (%08x)"), WorldMapChecksum);
        return;
    }
    UE_LOG(LogTemp, Error, TEXT("WORLDMAP | client : DESYNCHRONISATION, carte %08x ici, %08x sur le serveur. ")
        TEXT("Version du jeu, reglages ou calcul non deterministe (flottants, ordre d'iteration) ?"),
        WorldMapChecksum, ServerWorldMapChecksum);
    RequestWorldMapFromServer();
}

void AChunckManager::RequestWorldMapFromServer()
{
    // Chemin PREVU, pas encore implemente :
    //   1) le client demande la carte par un RPC serveur (fiable) ;
    //   2) le serveur la serialise avec FWorldMapFile::SaveToBytes (le meme format que le cache disque,
    //      environ 40 a 60 Mo compresses en fin de mission) et l'envoie par morceaux de quelques dizaines de Ko,
    //      a debit limite : la replication normale ne transporte pas un tel volume ;
    //   3) le client la relit avec FWorldMapFile::LoadFromBytes, verifie la somme, l'ecrit dans son cache
    //      et la publie avec OnWorldMapReady.
    // D'ici la, le client garde SA carte : son monde peut differer de celui du serveur.
    UE_LOG(LogTemp, Warning, TEXT("WORLDMAP | client : telechargement de la carte pas encore implemente, la carte locale est gardee"));
}

void AChunckManager::WorldMapInfo()
{
    const TCHAR* Role = WorldMapDebug::NetRoleName(*this);
    if (!WorldMap.IsValid())
    {
        UE_LOG(LogTemp, Warning, TEXT("WORLDMAP | %s : pas de carte (%s)"), Role,
            bWorldMapBuildInFlight ? TEXT("calcul en cours") : *WorldMapReport.Message);
        return;
    }
    const FWorldMap& Map = *WorldMap;
    const FWorldMapParams& P = Map.GetParams();
    UE_LOG(LogTemp, Display, TEXT("WORLDMAP | %s : version %u, graine %d, somme %08x (serveur %08x), empreinte des entrees %08x"),
        Role, WorldMapGeneratorVersion, Map.GetSeed(), WorldMapChecksum, ServerWorldMapChecksum, Map.GetInputFingerprint());
    UE_LOG(LogTemp, Display, TEXT("WORLDMAP |   domaine %d km, macro %d x %d au pas de %d m, relief %d x %d au pas de %d m, %.1f Mo"),
        P.DomainSizeKm, Map.GetSize(EWorldMapGrid::Macro), Map.GetSize(EWorldMapGrid::Macro), P.MacroCellM,
        Map.GetSize(EWorldMapGrid::Relief), Map.GetSize(EWorldMapGrid::Relief), P.ReliefCellM,
        WorldMapDebug::ToMo(Map.GetAllocatedBytes()));
    UE_LOG(LogTemp, Display, TEXT("WORLDMAP |   %s en %.0f ms, cache %s (%s)"),
        WorldMapReport.bFromCache ? TEXT("relue") : TEXT("calculee"), WorldMapReport.TotalMs, *WorldMapReport.CachePath, *WorldMapReport.Message);

    // Au point du joueur : la carte (interpolee) contre le generateur actuel. L'ecart est le detail plus fin
    // que 250 m que la carte ne porte pas ; a la phase 6, c'est l'amplification locale qui le rendra.
    const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
    const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
    if (!Pawn)
    {
        return;
    }
    const FIntVector V = WorldToVoxelGlobal(Pawn->GetActorLocation());
    const double MapH = (double)Map.SampleHeightVox256(V.X, V.Y) / 256.0;
    const double GenH = (double)TerrainGenerator.ComputeNaturalHeight((float)V.X, (float)V.Y);
    // Pixel du joueur dans les PNG (WorldMap.Export) : echantillon le plus proche.
    auto Pixel = [&Map](EWorldMapGrid G, int32 C) -> int64
        {
            const int64 Cell = Map.GetCellVox(G);
            return FMath::Clamp<int64>(((int64)C - Map.GetOriginVox() + Cell / 2) / Cell, 0, Map.GetSize(G) - 1);
        };
    UE_LOG(LogTemp, Display, TEXT("WORLDMAP |   joueur en voxel (%d, %d) : carte %.1f vox, generateur %.1f vox (ecart %.1f m) | pixel relief (%lld, %lld), macro (%lld, %lld)"),
        V.X, V.Y, MapH, GenH, (MapH - GenH) * (double)VoxelSize / 100.0,
        Pixel(EWorldMapGrid::Relief, V.X), Pixel(EWorldMapGrid::Relief, V.Y),
        Pixel(EWorldMapGrid::Macro, V.X), Pixel(EWorldMapGrid::Macro, V.Y));
}

void AChunckManager::WorldMapExportPng(const FString& FieldName)
{
    if (!WorldMap.IsValid())
    {
        UE_LOG(LogTemp, Warning, TEXT("WORLDMAP | export : pas de carte"));
        return;
    }
    TArray<EWorldMapField> Fields;
    if (FieldName.IsEmpty() || FieldName.Equals(TEXT("all"), ESearchCase::IgnoreCase))
    {
        for (int32 i = 0; i < (int32)EWorldMapField::Count; ++i)
        {
            Fields.Add((EWorldMapField)i);
        }
    }
    else
    {
        EWorldMapField F;
        if (!FindWorldMapField(FieldName, F))
        {
            FString Names;
            for (int32 i = 0; i < (int32)EWorldMapField::Count; ++i)
            {
                Names += FString(TEXT(" ")) + GetWorldMapFieldInfo((EWorldMapField)i).Name;
            }
            UE_LOG(LogTemp, Warning, TEXT("WORLDMAP | champ '%s' inconnu. Champs :%s, ou all"), *FieldName, *Names);
            return;
        }
        Fields.Add(F);
    }

    FWorldMapExport::PreloadOnGameThread();
    // Sur un worker : 19 PNG de 3201 x 3201 prendraient plusieurs secondes sur le game thread.
    // Le pointeur partage garde la carte en vie meme si une nouvelle est publiee entre-temps.
    const FWorldMapPtr Map = WorldMap;
    UE::Tasks::Launch(UE_SOURCE_LOCATION, [Map, Fields]()
        {
            const FString Dir = FWorldMapExport::GetExportDir(*Map);
            for (const EWorldMapField F : Fields)
            {
                const FString Path = Dir / (FString(GetWorldMapFieldInfo(F).Name) + TEXT(".png"));
                FString Info;
                if (FWorldMapExport::ExportFieldPng(*Map, F, Path, Info))
                {
                    UE_LOG(LogTemp, Display, TEXT("WORLDMAP | export %s -> %s"), *Info, *Path);
                }
                else
                {
                    UE_LOG(LogTemp, Warning, TEXT("WORLDMAP | export %s echoue : %s"), GetWorldMapFieldInfo(F).Name, *Info);
                }
            }
        });
}

// ---- Commandes de console ----

static FAutoConsoleCommandWithWorldAndArgs GWorldMapInfoCommand(
    TEXT("WorldMap.Info"),
    TEXT("Carte du monde : somme (locale et serveur), taille, temps de calcul, et au point du joueur carte contre generateur."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
        {
            if (AChunckManager* Manager = WorldMapDebug::FindManager(World))
            {
                Manager->WorldMapInfo();
            }
        }));

static FAutoConsoleCommandWithWorldAndArgs GWorldMapExportCommand(
    TEXT("WorldMap.Export"),
    TEXT("WorldMap.Export [champ|all] : ecrit chaque champ en PNG dans Saved/World/Export/<graine>_<version>/ (sur un worker)."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
        {
            if (AChunckManager* Manager = WorldMapDebug::FindManager(World))
            {
                Manager->WorldMapExportPng(Args.Num() > 0 ? Args[0] : FString());
            }
        }));

static FAutoConsoleCommandWithWorldAndArgs GWorldMapRebuildCommand(
    TEXT("WorldMap.Rebuild"),
    TEXT("Recalcule la carte sans lire le cache, mesure le temps, et compare la somme a la carte precedente (test de determinisme)."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
        {
            if (AChunckManager* Manager = WorldMapDebug::FindManager(World))
            {
                Manager->StartWorldMapBuild(/*bForceRebuild*/ true);
            }
        }));
