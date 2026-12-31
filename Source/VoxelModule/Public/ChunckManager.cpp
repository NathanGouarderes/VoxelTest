#include "ChunckManager.h"
#include "Settlement/FSettlementGenerator.h"
#include "Settlement/SettlementZones.h"
#include "Settlement/SettlementSpawn.h"
#include "FChunckDataStructure.h"
#include "GameFramework/GameModeBase.h"  
#include "Kismet/GameplayStatics.h"
#include "HAL/PlatformMisc.h"
#include "RealtimeMeshComponent.h"
#include "RealtimeMeshSimple.h"
#include "Interface/Core/RealtimeMeshBuilder.h"
#include "FChunkGenResult.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "ChunckGenWorker.h"
#include "DebugMacro.h"
#include "VoxelWorld.h"
#include "Structs/FDesiredSetBuilder.h"
#include "Structs/FClipmapRings.h"
#include "Structs/FClipmapDesiredBuilder.h"
#include "Structs/FClipmapChunkGen.h"
#include "Structs/FVoxelColumnQuery.h"
#include "VoxelMath.h"
#include "Structs/FtreeScatter.h"
#include "DrawDebugHelpers.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Net/UnrealNetwork.h"
#include "EngineUtils.h"            // TActorIterator (Voxel.Clipmap.Stats)
#include "Stats/Stats.h"
#include "Misc/App.h"               // FApp::GetDeltaTime (capacite de la clipmap)
#include "Tasks/Task.h"     // UE::Tasks::Launch
#include "Async/Async.h"    // AsyncTask(ENamedThreads::GameThread, ...)


#define PI (3.1415926535897932f)

// Le padding est construit par Memcpy : la structure doit rester copiable octet a octet.
static_assert(TIsTriviallyCopyConstructible<FVoxelDataStructure>::Value,
              "FVoxelDataStructure doit rester trivialement copiable (Memcpy du padding)");

// Sets default values
AChunckManager::AChunckManager() :
    BaseHeight(408)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_AChunckManager);
    // Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
    PrimaryActorTick.bCanEverTick = true;
    VoxelWorld = nullptr;
    VoxelChunckClass = AVoxelChunck::StaticClass();
    bNeedUpdate = false;
    NumThreads = FPlatformMisc::NumberOfCoresIncludingHyperthreads();
    CurrentMeshJob = 0;
    bReplicates = true; // sans ca, aucune propriete de cet acteur ne part sur le reseau
    bAlwaysRelevant = true; // pertinent pour TOUS les clients, a toute distance (sinon coupe a 150 m)
#if WITH_EDITORONLY_DATA
    // World Partition : le manager porte TOUT le monde voxel (chunks, clipmap, villes, rivieres). Charge par cellule,
    // il etait decharge des que le joueur s'eloignait de sa cellule (EndPlay, puis plus aucun terrain ni ville).
    // Il doit rester charge en permanence. C'est la valeur par defaut : l'instance de FirstLevel n'enregistre pas cette
    // case, elle la prend donc sans etre re-sauvegardee (verifie hors ecran). Si un niveau l'a cochee a la main,
    // decocher « Is Spatially Loaded » dans les details du ChunckManager, puis sauvegarder.
    bIsSpatiallyLoaded = false;
#endif
    EditJournal.LocalChunkManager = this; // le journal saura quel manager prevenir a la reception
    ZoneJournal.OnChanged.BindUObject(this, &AChunckManager::OnZoneJournalChanged);   // zones : meme principe
    BrushIndex = MakeShared<FVoxelBrushIndex, ESPMode::ThreadSafe>();   // source de verite des pinceaux
    SettlementJournal.Owner = this;
}

// Called when the game starts or when spawned
void AChunckManager::BeginPlay()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_BeginPlay);
    Super::BeginPlay();
    SettlementJournal.Owner = this;
    GetWorld()->GetTimerManager().SetTimer(SafeSpawnTimer, this, &AChunckManager::TrySafeSpawn, 0.2f, true);
    {
        TArray<AActor*> Mgrs;
        UGameplayStatics::GetAllActorsOfClass(GetWorld(), AChunckManager::StaticClass(), Mgrs);
        AChunckManager* Keeper = nullptr;
        for (AActor* A : Mgrs)
        {
            AChunckManager* M = Cast<AChunckManager>(A);
            if (!M) continue;
            if (!Keeper) { Keeper = M; continue; }
            // On garde le manager PLACÉ (chargé du niveau => porteur de tes réglages),
            // sinon le plus ancien. Départage déterministe dans tous les cas.
            if (M->IsNetStartupActor() != Keeper->IsNetStartupActor())
            {
                if (M->IsNetStartupActor()) Keeper = M;
            }
            else if (M->GetUniqueID() < Keeper->GetUniqueID()) Keeper = M;
        }
        if (Keeper && Keeper != this)
        {
            UE_LOG(LogTemp, Error, TEXT("ChunckManager: doublon %s auto-détruit (on garde %s)."),
                *GetName(), *Keeper->GetName());
            Destroy();
            return;   // surtout PAS de workers ni d'init sur un doublon
        }

    }

    ClusterResultQueue = MakeShared<FClusterResultQueue, ESPMode::ThreadSafe>();
    DesiredResultQueue = MakeShared<FDesiredResultQueue, ESPMode::ThreadSafe>();
    DesiredBuilder = MakeShared<FDesiredSetBuilder, ESPMode::ThreadSafe>();
    bDesiredInFlight = false;
    bDesiredRequested = false;

    NumThreads = FPlatformMisc::NumberOfCoresIncludingHyperthreads();
    MaxClusterMeshJob = FMath::Max(1, MaxClusterInFlight);      // places de mesh cluster
    MaxMeshJob = FMath::Max(1, MaxChunkMeshInFlight);
    const int32 NumGenWorkers = FMath::Clamp(NumWorkers, 1, NumThreads);  // threads de generation
    MaxGenPerFrame = FMath::Max(64, MaxGenPerFrameJob);

    TerrainConfig = MakeShared<FTerrainConfig, ESPMode::ThreadSafe>();
    FTerrainConfig& Cfg = *TerrainConfig;
    // Une seule affectation par champ (avant : BaseHeight, CaveFrequency et CaveThreshold ecrits deux fois).
    // Valeurs finales IDENTIQUES a l'ancien bloc.
    Cfg.Global.MasterSeed = MasterWorldSeed;
    Cfg.Global.BaseHeight = BaseHeight;      // UPROPERTY : reglable dans l'editeur
    // Grottes : frequence REELLE (en 1/voxel). Avant la correction du 02/12, 0.038 etait applique deux fois
    // (frequence reelle 0.038^2 = 0.001444) : on garde cette valeur pour garder les MEMES grottes.
    Cfg.Global.CaveFrequency = 0.000444f;
    Cfg.Global.CaveThreshold = 0.65f;
    Cfg.Global.WarpStrength = 0.0f;

    FTerrainLayer Base;
    Base.Type = ETerrainLayerType::Fractal;
    Base.Wavelength = 2500.0f;      // taille des motifs de la couche
    Base.MaskWavelength = 0.0f;     // pas de masque : couche présente partout
    Base.Amplitude = 600.0f;
    Base.Octaves = 5;
    Base.SeedOffset = 100;
    Base.Weight = 1.0f;
    FTerrainFieldGate LowErosion;
    LowErosion.Field = FName(TEXT("Erosion"));
    LowErosion.Low = -0.15f;
    LowErosion.High = 0.15f;
    LowErosion.bInvert = true;
    Base.Gates.Add(LowErosion);
    Cfg.Layers.Add(Base);

    FTerrainLayer Ridged;
    Ridged.Type = ETerrainLayerType::Ridged;
    Ridged.Wavelength = 20000.0f;      // sommets tous les ~2 km DANS un massif
    FTerrainFieldGate OnChain;
    OnChain.Field = FName(TEXT("Mountain chains"));
    OnChain.Low = 0.55f;
    OnChain.High = 0.80f;
    Ridged.Gates.Add(OnChain);
    Ridged.Amplitude = 4000.0f;        // 400 m de dénivelé
    Ridged.Gain = 0.6f;
    Ridged.Octaves = 5;
    Ridged.SeedOffset = 200;
    Ridged.Weight = 1.0f;
    Ridged.RidgeStrength = 2.0f;
    //FTerrainFieldGate Test;
    //Test.Field = FName(TEXT("Innexistant"));
    //Ridged.Gates.Add(Test);
    Cfg.Layers.Add(Ridged);

    

    FTerrainLayer Plaine;
    Plaine.Type = ETerrainLayerType::Fractal;
    Plaine.Amplitude = 5;
    Plaine.Gain = 0.6f;
    Plaine.Octaves = 2;
    Plaine.SeedOffset = 205;
    Plaine.Weight = 0.01f;
    //Plaine.MaskLow = 0.15;
    //Plaine.MaskHigh = 0.40;
    //Plaine.MaskWavelength = 1;
    Plaine.Wavelength = 25000;
    Cfg.Layers.Add(Plaine);


    FControlFieldConfig Erosion;
    Erosion.Name = FName(TEXT("Erosion"));
    Erosion.Wavelength = 200000.0f;   // 20 km : regions d'environ 10 km
    Erosion.Octaves = 3;
    Erosion.SeedOffset = 1200;        // doit differer des autres graines
    Erosion.bRemapToUnit = false;     // sert de porte, pas de multiplicateur
    Cfg.ControlFields.Add(Erosion);

    FControlFieldConfig MountainChains;
    MountainChains.Name = FName(TEXT("Mountain chains"));
    MountainChains.Type = ETerrainLayerType::Ridged;
    MountainChains.Wavelength = 500000.0f;    // 50 km
    MountainChains.Octaves = 2;               // peu d'octaves : des lignes nettes, pas de dentelle
    MountainChains.SeedOffset = 1300;
    MountainChains.bRemapToUnit = false;
    Cfg.ControlFields.Add(MountainChains);


    // Carte du monde (mission terrain, phase 6) : lue du cache (ou calculee la premiere fois) AVANT tout le reste,
    // puis branchee dans la config. Rivieres, villes, chunks et point d'apparition voient d'emblee le terrain final.
    Cfg.MapDetail = TerrainMapDetail;
    LoadWorldMapBlocking();
    TerrainGenerator.SetConfig(TerrainConfig);
    // Rivieres de la generation du monde : meme calcul sur le serveur et chaque client (aucune replication).
    // Version SYNCHRONE : la phase 8.B du cours la deplace sur un worker (a ecrire par toi).
    if (bGenerateRivers)
    {
        // La config est immuable et partagee par compteur de references : le worker garde la sienne en vie,
        // meme si ApplyTerrainZoneList la remplace pendant le calcul. ComputeNaturalHeight ignore les zones :
        // le resultat ne depend pas de cette config-la plutot que d'une plus recente.
        TSharedPtr<const FTerrainConfig, ESPMode::ThreadSafe> RiverConfig = TerrainConfig;
        const FRiverParams RiverParamsCopy = RiverParams;   // copie : l'editeur peut changer RiverParams pendant le calcul
        const int32 RiverVoxelSize = VoxelSize;
        TWeakObjectPtr<AChunckManager> WeakThis(this);      // JAMAIS this brut : le manager peut mourir avant la fin (fin de PIE)

        UE::Tasks::Launch(UE_SOURCE_LOCATION, [RiverConfig, RiverParamsCopy, RiverVoxelSize, WeakThis]()
            {
                FTerrainGenerator LocalGen;               // instance PRIVEE au worker
                LocalGen.SetConfig(RiverConfig);
                if (!LocalGen.IsReady())
                {
                    return;
                }
                FRiverGenerator RiverGen(LocalGen, RiverParamsCopy, RiverVoxelSize);
                TArray<FRiverTrace> Rivers;
                TArray<FTerrainZone> Zones;
                const double T0 = FPlatformTime::Seconds();
                RiverGen.GenerateAll(Rivers, Zones);
                const double Ms = (FPlatformTime::Seconds() - T0) * 1000.0;

                // Retour au game thread. mutable : sans lui, les captures sont const et MoveTemp COPIERAIT en silence.
                AsyncTask(ENamedThreads::GameThread, [WeakThis, Rivers = MoveTemp(Rivers), Zones = MoveTemp(Zones), Ms]() mutable
                    {
                        AChunckManager* Manager = WeakThis.Get();
                        if (!Manager)
                        {
                            return;   // le manager a ete detruit pendant le calcul
                        }
                        UE_LOG(LogTemp, Display, TEXT("RIVER | %d riviere(s), %d troncon(s) en %.1f ms (worker), checksum %08x"),
                            Rivers.Num(), Zones.Num(), Ms, FRiverGenerator::Checksum(Rivers));
                        Manager->GeneratedRivers = MoveTemp(Rivers);
                        Manager->GeneratedZones = MoveTemp(Zones);
                        Manager->bRiversGenerated = true;   // TrySafeSpawn attendait ce moment (les villes suivent ici meme)
                        Manager->BuildRiverWater();
                        if (Manager->bGenerateSettlements)
                        {
                            Manager->GenerateSettlements();   // applique lui-meme rivieres + routes (voir point 3)
                        }
                        else
                        {
                            Manager->bZoneJournalDirty = true;   // le Tick appliquera GeneratedZones + journal
                        }
                    });
            });
    }
    // Zones deja recues (client arrive en cours de partie) ou presentes dans le journal : appliquees au Tick.
    if (ZoneJournal.Items.Num() > 0)
    {
        bZoneJournalDirty = true;
    }
    for (int32 i = 0; i < 6; ++i)
    {
        const float VX = 137.0f + i * 30000.0f;   // ~3 km entre points
        const float VY = 293.0f + i * 17000.0f;
        const float H = TerrainGenerator.ComputeHeight(VX, VY);
        //UE_LOG(LogTemp, Warning, TEXT("    (%8.0f,%8.0f)  H=%8.0f vx  (%.0f m)"), VX, VY, H, H * VoxelSize * 0.01f);
    }

    ChunckGenWorker::ResetStats();
    for (int32 i = 0; i < MaxMeshJob; i++)
    {
        ChunckGenWorker* Worker = new ChunckGenWorker(this, ChunckGenerationJobQueue);
        FRunnableThread* Thread = FRunnableThread::Create(Worker, *FString::Printf(TEXT("ChunckWorker_%d"), i));
        Workers.Add(Worker);
        WorkerThreads.Add(Thread);
    }
    // Sans rivieres, rien n'attend : les villes sont generees tout de suite (toutes les machines).
    // Avec rivieres, GenerateSettlements est appele au retour de leur calcul (plus haut).
    if (bGenerateSettlements && !bGenerateRivers)
    {
        GenerateSettlements();
    }
    LoadWorldJournals();   // rejoue les villes si le plan existe deja, sinon a la fin de GenerateSettlements

    //UE_LOG(LogTemp, Display, TEXT("BUDGETS | clusters=%d | mesh LOD0=%d | workers=%d | gen/frame=%d"),      MaxClusterMeshJob, MaxMeshJob, NumGenWorkers, MaxGenPerFrame);
}

void AChunckManager::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_EndPlay);
    ShutdownWorldJournals();   // derniere sauvegarde, synchrone

    bIsShuttingDown = true;
    for (ChunckGenWorker* Worker : Workers)
    {
        if (Worker)
        {
            Worker->Stop();
        }
    }
    for (FRunnableThread* Thread : WorkerThreads)
    {
        if (Thread)
        {
            Thread->WaitForCompletion();
            delete Thread;
        }
    }

    for (ChunckGenWorker* Worker : Workers)
    {
        if (Worker)
        {
            delete Worker;
        }
    }
    Workers.Empty();
    WorkerThreads.Empty();
    Super::EndPlay(EndPlayReason);


}

// Called every frame
void AChunckManager::Tick(float DeltaTime)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_Tick);

    Super::Tick(DeltaTime);
    if (bUseDebugBoxClipMap)
    {
        DrawClipmapDebug();
    }
    // Integration clipmap : un basculement change la forme de l'ancien ensemble desire -> recalcul force.
    if (bClipmapReplaceClusters != bClipmapReplaceClustersApplied)
    {
        bClipmapReplaceClustersApplied = bClipmapReplaceClusters;
        bStreamingSettingsDirty = true;
        LOD0UnloadDeferSince.Reset();
        UE_LOG(LogTemp, Display, TEXT("CLIP RELAIS | integration %s"), bClipmapReplaceClusters ? TEXT("ACTIVE") : TEXT("desactivee"));
        if (bClipmapReplaceClusters && ClipmapRenderMinLevel != 1)
        {
            UE_LOG(LogTemp, Warning, TEXT("CLIP RELAIS | ClipmapRenderMinLevel = %d : il faut 1, sinon trou entre la boite LOD0 et le premier anneau affiche"),
                ClipmapRenderMinLevel);
        }
    }
    // Clipmap. bClipmapRenderActive : permet de tout liberer proprement quand on decoche le rendu.
    if (bUseClipmapDesiredDebug || bUseClipmapRender || bClipmapRenderActive)
    {
        UpdateClipmapDesiredDebug();
    }
    ResolveVoxelWorldIfNeeded();
    if (PendingVoxelJournal.IsValid() && IsValid(VoxelWorld))
    {
        ApplyPendingVoxelJournal();   // VoxelWorld n'etait pas connu dans BeginPlay
    }
    FlushReplicatedBrushOps();
    if (bZoneJournalDirty && TerrainConfig.IsValid())
    {
        bZoneJournalDirty = false;
        RebuildZonesFromJournal();
    }
    UpdatePlayerChunkState();
    ProcessDesiredResults();
    bDesiredRequested |= ShouldRebuildVisibility();
    if (bDesiredRequested && !bDesiredInFlight)
    {
        if (LaunchDesiredRebuild())
        {
            MarkVisibilityClean();
            bDesiredRequested = false;
        }
    }
    /*
    TMap<FIntVector, int32> OutChunksToKeep;
    if (ShouldRebuildVisibility())
    {
        RebuildDesiredChunkSet(OutChunksToKeep);
        BuildStreamingQueues(OutChunksToKeep);
        MarkVisibilityClean();
    }
    */
    ProcessTransitionQueue();      //marque les transitions, ne détruit RIEN
    ProcessZoneRegen();            // zones changees : regeneration des chunks charges (l'ancien reste affiche)
    ProcessSpawnQueue();
    ProcessGenerationQueue();
    ProcessGenerationResults();
    ProcessLODCommits();           
    ProcessDirtyChunks();
    ProcessMeshJobs();
    ProcessClusterResults();
    ProcessPendingClusters();
    ProcessLODWatchdog();          //filet anti-superposition permanente
    ProcessUnloadQueue();
    if (FillStartTime == 0.0) FillStartTime = FPlatformTime::Seconds();

    if (!bFillLogged && PipeTotal.Spawned > 0)
    {
        const int32 Waiting = PendingClusterTier1.Num() + PendingClusterTier2.Num() + PendingClusterTier3.Num();
        const bool bIdle =
            PendingSpawnSet.Num() == 0
            && ChunckGenerationQueue.IsEmpty()
            && PipeTotal.GenDispatched == PipeTotal.GenReturned   // plus rien chez les workers
            && DirtyChuncks.Num() == 0 && PendingMeshToApply.IsEmpty() && CurrentMeshJob == 0
            && Waiting == 0 && CurrentClusterMeshJob == 0;

        if (bIdle && !bFillLogged)
        {
            bFillLogged = true;
            UE_LOG(LogTemp, Display, TEXT("FILL | monde initial affiche en %.2f s"),
                FPlatformTime::Seconds() - FillStartTime);
        }
    }
    ++PipeFrames;
    const double PipeNow = FPlatformTime::Seconds();
    if (PipeLastLogTime == 0.0)
    {
        PipeLastLogTime = PipeNow;   // premiere frame : on initialise seulement
        PipeLast = PipeTotal;
        PipeFrames = 0;
    }
    else if (PipeNow - PipeLastLogTime >= 1.0)
    {
        const double Dt = PipeNow - PipeLastLogTime;
        auto Rate = [Dt](int64 Cur, int64 Prev) { return (double)(Cur - Prev) / Dt; };
        const FPipelineStats& C = PipeTotal;
        const FPipelineStats& P = PipeLast;

        // Ce qui ATTEND entre deux etapes (cumuls, pas debits).
        const int64 GenInFlight = C.GenDispatched - C.GenReturned;          // chez les workers ou en file de resultats
        const int32 ClustersWaiting = PendingClusterTier1.Num() + PendingClusterTier2.Num() + PendingClusterTier3.Num();
        /*
        UE_LOG(LogTemp, Display,
            TEXT("PIPELINE | %.0f FPS | /s : spawn=%.0f gen envoyes=%.0f revenus=%.0f acceptes=%.0f | mesh LOD0=%.0f | clusters lances=%.0f appliques=%.0f perimes=%.0f | pas prets=%.0f | sautes : orphelins=%.0f pleins=%.0f | vides restants=%.0f, Air=%.0f, rapides=%.0f fastmiss=%.0f, BudgetCluster=%.0f, ClusterVisited=%.0f, ClusterSorts=%.0f, ClusterSortSeconds=%.2f, en vol=%d/%d"),
            PipeFrames / Dt,
            Rate(C.Spawned, P.Spawned),
            Rate(C.GenDispatched, P.GenDispatched),
            Rate(C.GenReturned, P.GenReturned),
            Rate(C.GenAccepted, P.GenAccepted),
            Rate(C.ChunkMeshApplied, P.ChunkMeshApplied),
            Rate(C.ClusterDispatched, P.ClusterDispatched),
            Rate(C.ClusterApplied, P.ClusterApplied),
            Rate(C.ClusterStale, P.ClusterStale),
            Rate(C.ClusterDispatchFail, P.ClusterDispatchFail),
            Rate(C.ClusterOrphan, P.ClusterOrphan),
            Rate(C.ClusterSolid, P.ClusterSolid),
            Rate(C.ClusterEmpty, P.ClusterEmpty),
            Rate(C.ClusterAir, P.ClusterAir),
            Rate(C.ClusterSolidFast, P.ClusterSolidFast),
            Rate(C.FastSolidMiss, P.FastSolidMiss),
            Rate(C.ClusterBudgetHit, P.ClusterBudgetHit),
            Rate(C.ClusterVisited, P.ClusterVisited),
            Rate(C.ClusterSorts, P.ClusterSorts),
            (C.ClusterSortSeconds - P.ClusterSortSeconds) * 1000.0 / FMath::Max(1, PipeFrames),
            CurrentClusterMeshJob, MaxClusterMeshJob);
            */

        PipeLast = PipeTotal;
        PipeLastLogTime = PipeNow;
        PipeFrames = 0;
    }
}

void AChunckManager::MarkVisibilityClean()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_MarkVisibilityClean);

    bNeedsInitialBuild = false;

    bPlayerChangedChunk = false;

    bStreamingSettingsDirty = false;

    bForceVisibilityRefresh = false;

    if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
        if (APawn* Pawn = PC->GetPawn())
            LastRebuildPosition = Pawn->GetActorLocation();
}

int32 AChunckManager::GetLODForChunck(const FIntVector& Coord, const FVector& PlayerPos) const
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_GetLODForChunck);

    // Integration clipmap : plus de clusters, la clipmap s'occupe de tout ce qui n'est pas LOD0.
    // Point de passage UNIQUE : spawn, transitions et dirty passent tous par ici.
    if (bClipmapReplaceClusters)
    {
        return 0;
    }

    return ComputeLODForChunk(Coord, PlayerPos, ChunkSize, VoxelSize, LODDistances, MaxLOD);
}



void AChunckManager::GetAllPlayerChunks(TSet<FIntVector>& GlobalChunksToKeep)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_GetAllPlayerChunks);

    TArray<AActor*> Players;
    UGameplayStatics::GetAllActorsOfClass(GetWorld(), APawn::StaticClass(), Players);
    float ChunkWorldSize = VoxelSize * ChunkSize;
    for (AActor* Player : Players)
    {
        APawn* Pawn = Cast<APawn>(Player);
        if (!Pawn) continue;
        FVector PlayerPos = Pawn->GetActorLocation();
        FIntVector PlayerChunk = GetPlayerChunck(PlayerPos);

        if (LastPlayerChunks.FindOrAdd(Pawn) != PlayerChunk)
        {
            //Deadzone pour éviter les micro-sauts
            if (FMath::Abs(LastPlayerChunks[Pawn].X - PlayerChunk.X) > 0 ||
                FMath::Abs(LastPlayerChunks[Pawn].Y - PlayerChunk.Y) > 0 ||
                FMath::Abs(LastPlayerChunks[Pawn].Z - PlayerChunk.Z) > 0)
            {
                LastPlayerChunks[Pawn] = PlayerChunk;
                bNeedUpdate = true;
            }
        }

        for (int32 dx = -HorizontalViewDistance; dx <= HorizontalViewDistance; dx++)
            for (int32 dy = -HorizontalViewDistance; dy <= HorizontalViewDistance; dy++)
                for (int32 dz = -VerticalViewDistance; dz <= VerticalViewDistance; dz++)
                {
                    float DistSq = dx * dx + dy * dy;

                    if (DistSq <= HorizontalViewDistance * HorizontalViewDistance)
                    {
                        GlobalChunksToKeep.Add(PlayerChunk + FIntVector(dx, dy, dz));
                    }
                }
    }
}

FIntVector AChunckManager::GetPlayerChunck(const FVector& PlayerPos) const
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_GetPlayerChunck);

    float ChunkWorldSize = VoxelSize * ChunkSize;

    return FIntVector(
        FMath::FloorToInt(PlayerPos.X / ChunkWorldSize),
        FMath::FloorToInt(PlayerPos.Y / ChunkWorldSize),
        FMath::FloorToInt(PlayerPos.Z / ChunkWorldSize)
    );
}



void AChunckManager::RegisterDirtyChunk(FIntVector Coord)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_RegisterDirtyChunk);

    if (!VoxelWorld)
    {
        UE_LOG(LogTemp, Error, TEXT("  AChunckManager::RegisterDirtyChunk(FIntVector Coord) → Impossible : VoxelWorld NULL"));
        return;
    }
    {
        FScopeLock Lock(&VoxelWorld->ChunckMutex);
        if (VoxelWorld->Chuncks.Find(Coord))
        {
            FChunkGenResult Result;
            Result.bIsAllSolid = false;
            DirtyChuncks.Add(Coord);
            //UE_LOG(LogTemp, Warning, TEXT(" RegisterDirtyChunk(FIntVector Coord)  → Chunk %s enfilé (existe dans la map)"), *Coord.ToString());
        }
        else
        {
            UE_LOG(LogTemp, Error, TEXT(" RegisterDirtyChunk(FIntVector Coord)  → Chunk %s NON ENFILÉ (pas encore créé dans VoxelWorld)"), *Coord.ToString());
        }
    }

}

/*
void AChunckManager::GenerateTerrain(FChunckDataStructure& Data, FIntVector Coord)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_GenerateTerrain);

    for (int x = 0; x < ChunkSize; x++)
        for (int y = 0; y < ChunkSize; y++)
        {
            float WorldX = (Coord.X * ChunkSize + x) * 0.08f;
            float WorldY = (Coord.Y * ChunkSize + y) * 0.08f;

            float Noise = FMath::PerlinNoise2D(FVector2D(WorldX, WorldY));

            int Surface = 12 + FMath::FloorToInt(Noise * 14.0f);

            for (int z = 0; z < ChunkSize; z++)
            {
                int index = x + y * ChunkSize + z * ChunkSize * ChunkSize;
                int GlobalZ = Coord.Z * ChunkSize + z;

                Data.Voxels[index].Material.Id = (GlobalZ < Surface) ? 1 : 0;
            }
        }
}

*/

float AChunckManager::GetNoise(float WorldX, float WorldY)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_GetNoise);

    float Noise = 0.0f;
    float Amplitude = 1.0f;
    float Frequency = 1.0f;

    for (int Octave = 0; Octave < 5; Octave++)
    {
        Noise += Amplitude * FMath::PerlinNoise2D(FVector2D(WorldX * Frequency, WorldY * Frequency));
        Amplitude *= 0.5f;      // chaque octave est 2x plus petit
        Frequency *= 2.0f;      // chaque octave est 2x plus détaillé
    }
    return Noise;
}




void AChunckManager::FillChunck(EChunkVariant Variant, FIntVector Coord, int32 LOD, int32 GenerationId)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_FillChunck);

    FChunkGenJob Job(Coord, Variant, this, LOD, GenerationId);
    //if (!ChunckData) return;
    int32 TotalSize = ChunkSize * ChunkSize * ChunkSize;
    if (IsValid(VoxelWorld))
    {
        FScopeLock Lock(&VoxelWorld->ChunckMutex);

        if (const FChunkEditLayer* Layer = VoxelWorld->EditLayers.Find(Coord))
        {
            Job.Edits = Layer->Edits;
        }
    }
    // Pinceaux : lus dans l'index (meme selection que l'ancien calque, en ordre de Seq).
    CollectBrushOpsForChunk(Coord, Job.BrushOps);
    Job.SharedFTerrainConfig = TerrainConfig;
    TelemetryStamp(Coord, &FChunkJobTelemetry::TEnqueue, FPlatformTime::Seconds());
    ChunckGenerationJobQueue.Enqueue(Job);
}

FIntVector AChunckManager::GetClusterCoord(FIntVector Coord, int LOD)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_GetClusterCoord);

    int32 NbChunk = GetNbChunkForLOD(LOD);


    FIntVector ClusterCoord(
        FMath::FloorToInt((float)Coord.X / NbChunk),
        FMath::FloorToInt((float)Coord.Y / NbChunk),
        Coord.Z
    );

    return ClusterCoord;
}

//Crée l'acteur AVoxelChunk, ajoute la coordonnée dans le voxelWorld et enqueue dans ChunckGenerationQueue la coordonnée
void AChunckManager::SpawnChunk(FIntVector Coord, int32 LOD, int32 GenerationId)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_SpawnChunk);

    if (!VoxelWorld || !VoxelChunckClass || !IsValid(VoxelWorld))
        return;

    if (IsChunkGuaranteedEmpty(Coord))
    {
        return;
    }

    { // garde : déjà présent → no-op (spawn uniquement sur le GT)
        FScopeLock Lock(&VoxelWorld->ChunckMutex);
        if (VoxelWorld->Chuncks.Contains(Coord)) return;
    }

    FVector Location = FVector(Coord) * ChunkSize * VoxelSize;
    FChunckDataStructure NewData;
    int32 SubSize = ChunkSize >> LOD;
    TArray<FVoxelDataStructure> InitialVoxelDataStructure;
    InitialVoxelDataStructure.SetNum(SubSize * SubSize * SubSize);
    NewData.Voxels = MoveTemp(InitialVoxelDataStructure);

    if (LOD == 0)
    {
        AVoxelChunck* VoxelChunck = GetWorld()->SpawnActor<AVoxelChunck>(
            VoxelChunckClass, Location, FRotator::ZeroRotator);

        if (!IsValid(VoxelChunck))
        {
            UE_LOG(LogTemp, Error, TEXT("AChunckManager::SpawnChunk --> VoxelChunck null"));
            return;
        }

        NewData.VoxelChunck = VoxelChunck;
        VoxelChunck->SetChunckManager(this);
        VoxelChunck->Coord = Coord;
    }

    {
        FScopeLock Lock(&VoxelWorld->ChunckMutex);
        NewData.GenerationId = GenerationId; // ← paramètre, pas 1
        NewData.LOD = LOD;
        VoxelWorld->Chuncks.Add(Coord, MoveTemp(NewData));
    }
    //UE_LOG(LogTemp, Warning, TEXT("AChunckManager::SpawnChunk --> ChunkLOD pour (%d, %d, %d) : %d"), NewData.Coord.X, NewData.Coord.Y, NewData.Coord.Z, LOD);
    ChunckGenerationQueue.Enqueue(Coord);
}

void AChunckManager::GenerateAsyncGreedyMesh(FIntVector Coord) // POUR LE LOD0
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_GenerateAsyncGreedyMesh);

    bool bDispatched = false;
    AVoxelChunck* VoxelChunk = nullptr;

    // Filet UNIQUE. Tout chemin de sortie qui n'a pas lance le job rend le slot ET
    // debloque l'acteur. Sans ca, un chunk sorti tot reste bIsQueued=true a vie :
    // ProcessDirtyChunks ne le re-enfilera plus jamais -> geometrie perimee permanente.
    ON_SCOPE_EXIT
    {
        if (!bDispatched)
        {
            CurrentMeshJob = FMath::Max(0, CurrentMeshJob - 1);
            if (IsValid(VoxelChunk)) VoxelChunk->bIsQueued = false;
        }
    };

    if (bIsShuttingDown || !IsValid(VoxelWorld)) return;

    int32 CapturedGenerationId = 0;
    FChunkPadSnapshot Snap;

    {
        FScopeLock Lock(&VoxelWorld->ChunckMutex);

        FChunckDataStructure* ChunkData = VoxelWorld->Chuncks.Find(Coord);
        if (!ChunkData) return;
        if (ChunkData->LOD != 0) return;
        if (!ChunkData->bIsChunckGenerated) return;

        VoxelChunk = ChunkData->VoxelChunck.Get();
        if (!IsValid(VoxelChunk) || VoxelChunk->bIsBeingDestroyed)
        {
            VoxelChunk = nullptr;
            return;
        }

        // Ancien echec de BuildChunkPaddedVolumeNoLock : on le detecte ICI, sur le game thread.
        if (ChunkData->Voxels.Num() != ChunkSize * ChunkSize * ChunkSize)
        {
            UE_LOG(LogTemp, Error, TEXT("GenerateAsyncGreedyMesh (%d,%d,%d) : taille de voxels incoherente"),
                Coord.X, Coord.Y, Coord.Z);
            return;
        }

        CapturedGenerationId = ChunkData->GenerationId;

        // Photographie : 7 copies de POINTEURS.
        Snap.Center = ChunkData->Voxels;
        for (int32 i = 0; i < 6; ++i)
        {
            if (const FChunckDataStructure* N = VoxelWorld->Chuncks.Find(Coord + Dirs[i]))
            {
                Snap.Neighbors[i] = N->Voxels;
                Snap.NeighborLOD[i] = N->LOD;
            }
        }
    }

    TWeakObjectPtr<AVoxelChunck>   WeakChunk(VoxelChunk);
    TWeakObjectPtr<AChunckManager> WeakManager(this);
    const int32 CS = ChunkSize;
    const float EVS = VoxelSize;

    bDispatched = true;

    Async(EAsyncExecution::ThreadPool,
        [WeakManager, WeakChunk, Snap = MoveTemp(Snap), CS, EVS, Coord, CapturedGenerationId]() mutable
        {
            // Plus AUCUN acces au manager sur ce thread.
            TArray<FVoxelDataStructure> Padded;
            AChunckManager::BuildChunkPaddedVolumeFromSnapshot(Snap, 0, CS, CS, Padded);
            Snap = FChunkPadSnapshot();   // rend les tableaux partages au plus tot

            FChunckMeshData MeshData;
            MeshData.ChunckCoord = Coord;
            static const TArray<uint8> EmptyMask;
            AChunckManager::GenerateGreedyMeshVolume(MeshData, Padded, EmptyMask, CS, CS, CS, EVS);
            const double TMeshed = FPlatformTime::Seconds();   // mesure ici, appliquee sur le game thread

            AsyncTask(ENamedThreads::GameThread,
                [WeakManager, WeakChunk, MeshData = MoveTemp(MeshData), Coord, CapturedGenerationId, TMeshed]() mutable
                {
                    AChunckManager* Manager = WeakManager.Get();

                    if (Manager) Manager->CurrentMeshJob = FMath::Max(0, Manager->CurrentMeshJob - 1);
                    if (WeakChunk.IsValid()) WeakChunk->bIsQueued = false;

                    if (!Manager || !IsValid(Manager->VoxelWorld)) return;
                    Manager->TelemetryStamp(Coord, &FChunkJobTelemetry::TMeshed, TMeshed);

                    bool bStale = true;
                    {
                        FScopeLock Lock(&Manager->VoxelWorld->ChunckMutex);
                        if (const FChunckDataStructure* Data = Manager->VoxelWorld->Chuncks.Find(Coord))
                            bStale = (Data->GenerationId != CapturedGenerationId) || (Data->LOD != 0);
                    }
                    if (bStale) return;

                    if (WeakChunk.IsValid() && !WeakChunk->bIsBeingDestroyed)
                    {
                        WeakChunk->ApplyMesh(MoveTemp(MeshData));
                        ++Manager->PipeTotal.ChunkMeshApplied;
                        Manager->TelemetryStamp(Coord, &FChunkJobTelemetry::TApplied, FPlatformTime::Seconds());
                        Manager->TelemetryReportAndClear(Coord, 0);
                        Manager->NotifyDisplayApplied(Coord);
                    }
                });
        });
}

int32 AChunckManager::ComputeLODForChunk(const FIntVector& Coord, const FVector& PlayerPos, int32 InChunkSize,
    int32 InVoxelSize, const TArray<float>& InLODDistances, int32 InMaxLOD)
{
    const FVector Center = FVector(Coord) * InChunkSize * InVoxelSize + FVector(InChunkSize * InVoxelSize * 0.5f);
    const float Dist = FVector::Dist(PlayerPos, Center);
    for (int32 i = 0; i < InLODDistances.Num(); ++i)
    {
        if (Dist < InLODDistances[i]) return FMath::Clamp(i, 0, InMaxLOD);
    }
    return InMaxLOD;
}

FColumnBounds AChunckManager::ComputeColumnBounds(const FTerrainGenerator& Gen, const FIntPoint& Column, int32 InChunkSize)
{
    const int32 OX = Column.X * InChunkSize - 1;
    const int32 OY = Column.Y * InChunkSize - 1;
    const int32 N = InChunkSize + 2;

    FColumnBounds Bounds;
    Bounds.MinH = TNumericLimits<float>::Max();
    Bounds.MaxH = TNumericLimits<float>::Lowest();
    for (int32 y = 0; y < N; ++y)
        for (int32 x = 0; x < N; ++x)
        {
            const float H = Gen.ComputeHeight((float)OX + x, (float)OY + y);
            Bounds.MinH = FMath::Min(Bounds.MinH, H);
            Bounds.MaxH = FMath::Max(Bounds.MaxH, H);
        }
    return Bounds;
}

int32 AChunckManager::GetNbChunkForLOD(int32 LOD) const
{
    switch (LOD) { case 1: return 1; case 2: return 4; case 3: return 8; default: return 1; }
}

uint8 AChunckManager::SampleGlobalVoxelMaterialNoLock(int32 GX, int32 GY, int32 GZ)
{
    if (!VoxelWorld) return 0;

    const FIntVector CC(FloorDivInt(GX, ChunkSize),
        FloorDivInt(GY, ChunkSize),
        FloorDivInt(GZ, ChunkSize));

    const FChunckDataStructure* D = VoxelWorld->Chuncks.Find(CC);
    if (!D || D->Voxels.Num() == 0) return 0;

    const int32 SubSize = ChunkSize >> D->LOD;
    const int32 lx = (GX - CC.X * ChunkSize) >> D->LOD;
    const int32 ly = (GY - CC.Y * ChunkSize) >> D->LOD;
    const int32 lz = (GZ - CC.Z * ChunkSize) >> D->LOD;

    const int32 idx = lx + ly * SubSize + lz * SubSize * SubSize;
    if (!D->Voxels.IsValidIndex(idx)) return 0;
    return D->Voxels[idx].Material.Id;
}

bool AChunckManager::BuildChunkPaddedVolumeNoLock(FIntVector Coord, int32 LOD, int32 SubSize,
                                                  TArray<FVoxelDataStructure>& OutVolume)
{
    if (!VoxelWorld) return false;

    const FChunckDataStructure* D = VoxelWorld->Chuncks.Find(Coord);
    if (!D) return false;

    const int32 Expected = SubSize * SubSize * SubSize;
    if (D->Voxels.Num() != Expected) return false;

    const int32 PS = SubSize + 2;
    OutVolume.Reset();
    OutVolume.SetNumZeroed(PS * PS * PS);   // memset, PAS 2M appels de constructeur

    // --- Interieur : X est contigu en memoire -> une seule Memcpy par ligne. ---
    for (int32 z = 0; z < SubSize; ++z)
        for (int32 y = 0; y < SubSize; ++y)
        {
            const int32 Src = y * SubSize + z * SubSize * SubSize;
            const int32 Dst = 1 + (y + 1) * PS + (z + 1) * PS * PS;
            FMemory::Memcpy(&OutVolume[Dst], &D->Voxels[Src],
                            SubSize * sizeof(FVoxelDataStructure));
        }

    // --- Les 6 faces de padding, chacune lue a SON PROPRE LOD. ---
    const int32 Step = 1 << LOD;
    //static const FIntVector Dirs[6] = { {-1,0,0},{1,0,0},{0,-1,0},{0,1,0},{0,0,-1},{0,0,1} };

    for (const FIntVector& Dir : Dirs)
    {
        const FChunckDataStructure* N = VoxelWorld->Chuncks.Find(Coord + Dir);
        if (!N || N->Voxels.Num() == 0) continue;               // absent -> traite comme de l'air

        const int32 NLOD = N->LOD;
        const int32 NSub = ChunkSize >> NLOD;
        if (N->Voxels.Num() != NSub * NSub * NSub) continue;    // incoherent -> air, jamais de lecture hasardeuse

        const int32 Axis = (Dir.X != 0) ? 0 : (Dir.Y != 0) ? 1 : 2;
        const int32 A1 = (Axis + 1) % 3;
        const int32 A2 = (Axis + 2) % 3;
        const int32 Sign = (Axis == 0) ? Dir.X : (Axis == 1) ? Dir.Y : Dir.Z;

        // Sur l'axe traverse : cellule -1 -> derniere couche du voisin, cellule SubSize -> premiere.
        // (ChunkSize - Step) est la coordonnee locale-monde ; >> NLOD la snappe sur la grille du voisin.
        const int32 NAxisIdx = (Sign < 0) ? ((ChunkSize - Step) >> NLOD) : 0;
        const int32 PAxisIdx = (Sign < 0) ? 0 : (PS - 1);

        for (int32 b = 0; b < SubSize; ++b)
            for (int32 a = 0; a < SubSize; ++a)
            {
                int32 NI[3], PadI[3];
                NI[Axis] = NAxisIdx;
                NI[A1]   = (a * Step) >> NLOD;   // notre grille -> monde -> grille du voisin
                NI[A2]   = (b * Step) >> NLOD;

                PadI[Axis] = PAxisIdx;
                PadI[A1]   = a + 1;
                PadI[A2]   = b + 1;

                const int32 SrcIdx = NI[0] + NI[1] * NSub + NI[2] * NSub * NSub;
                if (!N->Voxels.IsValidIndex(SrcIdx)) continue;

                OutVolume[PadI[0] + PadI[1] * PS + PadI[2] * PS * PS] = N->Voxels[SrcIdx];
            }
    }

    return true;
}

// ----------------------------------------------------------------------------
//  Mesher greedy en deux temps : VISITE (trouve les quads) puis EMISSION (ecrit les sommets).
//  La visite est l'ancien corps de GenerateGreedyMeshVolume, recopie a l'identique ; seule
//  l'ecriture des sommets en est sortie. On peut ainsi soit ecrire tout de suite (LOD0, clusters,
//  clipmap), soit stocker le quad compresse et l'ecrire plus tard dans le mesh d'un BLOC entier :
//  un bloc = un seul buffer = un seul draw call par passe.
// ----------------------------------------------------------------------------
namespace
{
    template<typename FEmitQuad>
    int32 VoxelGreedyVisit(const TArray<FVoxelDataStructure>& Pad, const TArray<uint8>& MaskVol,
        int32 SX, int32 SY, int32 SZ, FEmitQuad&& EmitQuad)
    {
        int32 QuadCount = 0;
        const int32 PX = SX + 2, PY = SY + 2, PZ = SZ + 2;
        const int32 Dims[3] = { SX, SY, SZ };

        auto Solid = [&](int32 x, int32 y, int32 z) -> bool
            {
                const int32 ix = x + 1, iy = y + 1, iz = z + 1;
                if (ix < 0 || ix >= PX || iy < 0 || iy >= PY || iz < 0 || iz >= PZ) return false;
                const int32 idx = ix + iy * PX + iz * PX * PY;
                return Pad.IsValidIndex(idx) && Pad[idx].Material.Id > 0;
            };

        auto IsMasked = [&](int32 x, int32 y, int32 z) -> bool
            {
                const int32 ix = x + 1, iy = y + 1, iz = z + 1;
                if (ix < 0 || ix >= PX || iy < 0 || iy >= PY || iz < 0 || iz >= PZ) return false;
                const int32 idx = ix + iy * PX + iz * PX * PY;
                return MaskVol.IsValidIndex(idx) && MaskVol[idx] != 0;
            };

        auto MaterialAt = [&](int32 x, int32 y, int32 z) -> uint8
            {
                const int32 ix = x + 1, iy = y + 1, iz = z + 1;
                if (ix < 0 || ix >= PX || iy < 0 || iy >= PY || iz < 0 || iz >= PZ) return 0;
                const int32 idx = ix + iy * PX + iz * PX * PY;
                if (!Pad.IsValidIndex(idx)) return 0;
                return Pad[idx].Material.Id;
            };

        for (int32 Axis = 0; Axis < 3; ++Axis)
        {
            const int32 A1 = (Axis + 1) % 3;
            const int32 A2 = (Axis + 2) % 3;
            int32 q[3] = { 0,0,0 }; q[Axis] = 1;

            TArray<FMask> Mask;
            Mask.SetNum(Dims[A1] * Dims[A2]);

            int32 Iter[3] = { 0,0,0 };
            for (Iter[Axis] = -1; Iter[Axis] < Dims[Axis]; ++Iter[Axis])
            {
                int32 N = 0;
                for (Iter[A2] = 0; Iter[A2] < Dims[A2]; ++Iter[A2])
                    for (Iter[A1] = 0; Iter[A1] < Dims[A1]; ++Iter[A1])
                    {
                        const bool a = Solid(Iter[0], Iter[1], Iter[2]);
                        const bool b = Solid(Iter[0] + q[0], Iter[1] + q[1], Iter[2] + q[2]);
                        // Un cote masque => aucune face : cette frontiere est fictive.
                        if (IsMasked(Iter[0], Iter[1], Iter[2]) ||
                            IsMasked(Iter[0] + q[0], Iter[1] + q[1], Iter[2] + q[2]))
                            Mask[N++] = FMask{ 0, 0 };
                        else if (a == b) Mask[N++] = FMask{ 0, 0 };
                        else if (a)      Mask[N++] = FMask{ MaterialAt(Iter[0], Iter[1], Iter[2] ), 1};
                        else             Mask[N++] = FMask{ MaterialAt(Iter[0] + q[0], Iter[1] + q[1], Iter[2] + q[2]), -1};
                    }

                N = 0;
                for (int32 j = 0; j < Dims[A2]; ++j)
                {
                    for (int32 i = 0; i < Dims[A1]; )
                    {
                        if (Mask[N].Normal != 0)
                        {
                            const FMask CurrentMask = Mask[N];

                            int32 W = 1;
                            while (i + W < Dims[A1] && AChunckManager::CompareMask(Mask[N + W], CurrentMask)) ++W;
                            int32 H = 1; bool Done = false;
                            for (; j + H < Dims[A2]; ++H)
                            {
                                for (int32 k = 0; k < W; ++k)
                                    if (!AChunckManager::CompareMask(Mask[N + k + H * Dims[A1]], CurrentMask)) { Done = true; break; }
                                if (Done) break;
                            }

                            int32 V1[3]; V1[Axis] = Iter[Axis] + 1; V1[A1] = i;     V1[A2] = j;
                            EmitQuad(Axis, (int32)CurrentMask.Normal, V1, W, H, CurrentMask.Block);

                            for (int32 l = 0; l < H; ++l)
                                for (int32 k = 0; k < W; ++k)
                                    Mask[N + k + l * Dims[A1]] = FMask{ 0, 0 };

                            i += W; N += W;
                            QuadCount++;
                        }
                        else { ++i; ++N; }
                    }
                }
            }
        }
        return QuadCount;
    }

    /** Ecriture d'UN quad : l'ancien code d'emission, mot pour mot (meme ordre de sommets, meme winding). */
    template<typename TBuilder>
    void VoxelEmitGreedyQuad(TBuilder& Builder, int32 Axis, int32 Dir, const int32 V1In[3], int32 W, int32 H,
        uint8 Block, float EVS, const FVector3f& OriginOffset)
    {
        const int32 A1 = (Axis + 1) % 3;
        const int32 A2 = (Axis + 2) % 3;
        int32 t[3] = { 0, 0, 0 }; t[A1] = 1;
        const FVector3f T3f((float)t[0], (float)t[1], (float)t[2]);
        int32 q[3] = { 0,0,0 }; q[Axis] = 1;

        int32 V1[3] = { V1In[0], V1In[1], V1In[2] };
        int32 V2[3] = { V1[0],V1[1],V1[2] }; V2[A1] += W;
        int32 V3[3] = { V1[0],V1[1],V1[2] }; V3[A2] += H;
        int32 V4[3] = { V2[0],V2[1],V2[2] }; V4[A2] += H;

        const FVector Normal = FVector(q[0], q[1], q[2]) * (float)Dir;
        const FVector3f N3f(Normal);
        int32 Idx[4];
        Idx[0] = Builder.AddVertex(FVector3f(V1[0], V1[1], V1[2]) * EVS + OriginOffset)
            .SetNormalAndTangent(N3f, T3f).SetColor(FColor(255, 255, 255, Block)).SetTexCoord(FVector2f(0.f, 0.f));
        Idx[1] = Builder.AddVertex(FVector3f(V2[0], V2[1], V2[2]) * EVS + OriginOffset)
            .SetNormalAndTangent(N3f, T3f).SetColor(FColor(255, 255, 255, Block)).SetTexCoord(FVector2f(W, 0.f));
        Idx[2] = Builder.AddVertex(FVector3f(V3[0], V3[1], V3[2]) * EVS + OriginOffset)
            .SetNormalAndTangent(N3f, T3f).SetColor(FColor(255, 255, 255, Block)).SetTexCoord(FVector2f(0.f, H));
        Idx[3] = Builder.AddVertex(FVector3f(V4[0], V4[1], V4[2]) * EVS + OriginOffset)
            .SetNormalAndTangent(N3f, T3f).SetColor(FColor(255, 255, 255, Block)).SetTexCoord(FVector2f(W, H));

        Builder.AddTriangle(Idx[0], Idx[2 + Dir], Idx[2 - Dir]);
        Builder.AddTriangle(Idx[3], Idx[1 - Dir], Idx[1 + Dir]);
    }

    /** Quad compresse sur 64 bits : coin 3 x 7 bits, W et H 7 bits, axe 2 bits, sens 1 bit, materiau 8 bits. */
    FORCEINLINE uint64 VoxelPackQuad(int32 Axis, int32 Dir, const int32 V1[3], int32 W, int32 H, uint8 Block)
    {
        return (uint64)(V1[0] & 127)
            | ((uint64)(V1[1] & 127) << 7)
            | ((uint64)(V1[2] & 127) << 14)
            | ((uint64)(W & 127) << 21)
            | ((uint64)(H & 127) << 28)
            | ((uint64)(Axis & 3) << 35)
            | ((uint64)(Dir > 0 ? 1 : 0) << 37)
            | ((uint64)Block << 38);
    }

    FORCEINLINE void VoxelUnpackQuad(uint64 Q, int32& Axis, int32& Dir, int32 V1[3], int32& W, int32& H, uint8& Block)
    {
        V1[0] = (int32)(Q & 127);
        V1[1] = (int32)((Q >> 7) & 127);
        V1[2] = (int32)((Q >> 14) & 127);
        W     = (int32)((Q >> 21) & 127);
        H     = (int32)((Q >> 28) & 127);
        Axis  = (int32)((Q >> 35) & 3);
        Dir   = ((Q >> 37) & 1) ? 1 : -1;
        Block = (uint8)((Q >> 38) & 255);
    }
}

// Greedy mesh sur volume de dimensions arbitraires (données déjà downsamplées -> Step interne = 1)
void AChunckManager::GenerateGreedyMeshVolume(FChunckMeshData& OutMesh,
    const TArray<FVoxelDataStructure>& Pad, const TArray<uint8>& MaskVol, int32 SX, int32 SY, int32 SZ, float EVS, const FVector3f& OriginOffset,
    int32* OutQuadCount)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_GenerateGreedyMeshVolume);

    using namespace RealtimeMesh;
    TRealtimeMeshBuilderLocal<uint32, FPackedNormal, FVector2DHalf, 1> Builder(OutMesh.Streams);
    Builder.EnableTangents();
    Builder.EnableTexCoords();
    Builder.EnableColors();

    const int32 QuadCount = VoxelGreedyVisit(Pad, MaskVol, SX, SY, SZ,
        [&](int32 Axis, int32 Dir, const int32 V1[3], int32 W, int32 H, uint8 Block)
        {
            VoxelEmitGreedyQuad(Builder, Axis, Dir, V1, W, H, Block, EVS, OriginOffset);
        });

    OutMesh.bIsEmpty = (QuadCount == 0);
    if (OutQuadCount)
    {
        *OutQuadCount = QuadCount;   // optionnel : seuls les appelants qui mesurent le demandent
    }
}

void AChunckManager::GenerateGreedyQuadsPacked(const TArray<FVoxelDataStructure>& Pad, int32 SX, int32 SY, int32 SZ,
    TArray<uint64>& OutQuads)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_GenerateGreedyQuadsPacked);

    OutQuads.Reset();
    if (SX > 127 || SY > 127 || SZ > 127)
    {
        // 7 bits par coordonnee : un chunk de plus de 127 voxels de cote ne tient pas dans le format.
        UE_LOG(LogTemp, Error, TEXT("GenerateGreedyQuadsPacked : volume %dx%dx%d trop grand (max 127)"), SX, SY, SZ);
        return;
    }
    const TArray<uint8> NoMask;   // vide : aucune frontiere fictive
    VoxelGreedyVisit(Pad, NoMask, SX, SY, SZ,
        [&](int32 Axis, int32 Dir, const int32 V1[3], int32 W, int32 H, uint8 Block)
        {
            OutQuads.Add(VoxelPackQuad(Axis, Dir, V1, W, H, Block));
        });
}

void AChunckManager::BuildMeshFromPackedQuads(FChunckMeshData& OutMesh, const TArray<FClipmapBlocPart>& Parts,
    float EVS, int32* OutQuadCount)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_BuildMeshFromPackedQuads);

    using namespace RealtimeMesh;
    TRealtimeMeshBuilderLocal<uint32, FPackedNormal, FVector2DHalf, 1> Builder(OutMesh.Streams);
    Builder.EnableTangents();
    Builder.EnableTexCoords();
    Builder.EnableColors();

    int32 QuadCount = 0;
    for (const FClipmapBlocPart& Part : Parts)
    {
        if (!Part.Quads.IsValid())
        {
            continue;
        }
        for (const uint64 Q : *Part.Quads)
        {
            int32 Axis, Dir, W, H;
            int32 V1[3];
            uint8 Block;
            VoxelUnpackQuad(Q, Axis, Dir, V1, W, H, Block);
            VoxelEmitGreedyQuad(Builder, Axis, Dir, V1, W, H, Block, EVS, Part.Offset);
            ++QuadCount;
        }
    }
    OutMesh.bIsEmpty = (QuadCount == 0);
    if (OutQuadCount)
    {
        *OutQuadCount = QuadCount;
    }
}
/*
EClusterDispatchResult AChunckManager::TryDispatchClusterMesh(FIntVector ClusterCoord, int32 LOD)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_TryDispatchClusterMesh);

    TArray<FVoxelDataStructure> Volume;
    TArray<uint8> MaskVol;
    int32 SX = 0, SY = 0, SZ = 0;
    const EClusterBuildResult Build = BuildClusterPaddedVolume(ClusterCoord, LOD, Volume, MaskVol, SX, SY, SZ);
    if (Build == EClusterBuildResult::NotReady)
    {
        return EClusterDispatchResult::NotReady;
    }

    // Ce traitement devient LE dernier etat connu de ce cluster, qu'on le meshe ou non.
    // Tout job plus ancien encore en vol sera jete a l'arrivee (garde de version du callback).
    TMap<FIntVector, int32>& VersionMap =
        (LOD == 1) ? ClusterMeshVersionTier1 :
        (LOD == 2) ? ClusterMeshVersionTier2 : ClusterMeshVersionTier3;
    const int32 MyVersion = ++VersionMap.FindOrAdd(ClusterCoord);

    // Rien a afficher : on fait TOUT DE SUITE ce que ferait le callback avec un mesh vide.
    // ApplyClusterVolumeMesh efface l'ancienne geometrie si besoin ET appelle NotifyFootprint.
    if (Build != EClusterBuildResult::Ready)
    {
        if (Build == EClusterBuildResult::AllSolid || Build == EClusterBuildResult::AllSolidFast)
        {
            ++PipeTotal.ClusterSolid;
        }
        else if (Build == EClusterBuildResult::AllAir)
        {
            ++PipeTotal.ClusterAir;
        }

        FChunckMeshData EmptyMesh;
        EmptyMesh.ChunckCoord = ClusterCoord;
        EmptyMesh.bIsEmpty = true;   // OBLIGATOIRE : ce membre n'a pas de valeur par defaut
        ApplyClusterVolumeMesh(ClusterCoord, LOD, MoveTemp(EmptyMesh));

        // Orphelin et plein prouve n'ont rien alloue : ils ne consomment pas le plafond des sautes.
        return (Build == EClusterBuildResult::Orphan || Build == EClusterBuildResult::AllSolidFast)
            ? EClusterDispatchResult::SkippedCheap
            : EClusterDispatchResult::Skipped;
    }

    const float EVS = VoxelSize * (float)(1 << LOD);
    CurrentClusterMeshJob++;
    TWeakObjectPtr<AChunckManager> WeakThis(this);

    Async(EAsyncExecution::ThreadPool,
        [WeakThis, Volume = MoveTemp(Volume), MaskVol = MoveTemp(MaskVol), SX, SY, SZ, EVS, ClusterCoord, LOD, MyVersion]() mutable
        {
            if (!WeakThis.IsValid()) return;
            FChunckMeshData Mesh;
            WeakThis->GenerateGreedyMeshVolume(Mesh, Volume, MaskVol, SX, SY, SZ, EVS);

            AsyncTask(ENamedThreads::GameThread,
                [WeakThis, Mesh = MoveTemp(Mesh), ClusterCoord, LOD, MyVersion]() mutable
                {
                    AChunckManager* M = WeakThis.Get();
                    if (!M) return;

                    // Garde d'obsolescence (GT-only : pas de lock necessaire).
                    TMap<FIntVector, int32>& VMap =
                        (LOD == 1) ? M->ClusterMeshVersionTier1 :
                        (LOD == 2) ? M->ClusterMeshVersionTier2 : M->ClusterMeshVersionTier3;

                    if (VMap.FindRef(ClusterCoord) == MyVersion)
                    {
                        if (Mesh.bIsEmpty)
                        {
                            ++M->PipeTotal.ClusterEmpty;   // ce que la detection n'a pas su eviter
                        }
                        M->ApplyClusterVolumeMesh(ClusterCoord, LOD, MoveTemp(Mesh));
                        ++M->PipeTotal.ClusterApplied;
                    }
                    else
                    {
                        ++M->PipeTotal.ClusterStale;
                    }
                    M->CurrentClusterMeshJob = FMath::Max(0, M->CurrentClusterMeshJob - 1);
                });
        });
    return EClusterDispatchResult::Dispatched;
}
*/

void AChunckManager::ApplyClusterVolumeMesh(FIntVector ClusterCoord, int32 LOD, FChunckMeshData&& MeshData)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_ApplyClusterVolumeMesh);

    TMap<FIntVector, URealtimeMeshComponent*>* Pool =
        (LOD == 1) ? &ClusterPoolTier1 : (LOD == 2) ? &ClusterPoolTier2 : &ClusterPoolTier3;

    // Create et Update ne sont pas interchangeables, et l'existence du composant ne
    // dit PAS si un groupe existe : un mesh vide le retire sans detruire le composant.
    TSet<FIntVector>* HasGroup =
        (LOD == 1) ? &ClusterHasGroupTier1 : (LOD == 2) ? &ClusterHasGroupTier2 : &ClusterHasGroupTier3;

    const int32 NbChunk = GetNbChunkForLOD(LOD);
    const float ClusterWorldSize = (float)NbChunk * ChunkSize * VoxelSize;
    const FVector ClusterOrigin(
        ClusterCoord.X * ClusterWorldSize,
        ClusterCoord.Y * ClusterWorldSize,
        ClusterCoord.Z * (float)ChunkSize * VoxelSize);

    const FRealtimeMeshSectionGroupKey GroupKey =
        FRealtimeMeshSectionGroupKey::Create(FRealtimeMeshLODKey(0), FName("Cluster"));
    

    // Les chunks de cette empreinte qui attendaient leur nouvelle representation
    // viennent de l'obtenir. DOIT etre appele sur TOUS les chemins de sortie.
    auto NotifyFootprint = [&]()
        {
            if (ChunksAwaitingMesh.Num() == 0) return;
            TArray<FIntVector> Applied;
            for (int32 cx = 0; cx < NbChunk; ++cx)
                for (int32 cy = 0; cy < NbChunk; ++cy)
                {
                    const FIntVector C(ClusterCoord.X * NbChunk + cx,
                        ClusterCoord.Y * NbChunk + cy, ClusterCoord.Z);
                    if (ChunksAwaitingMesh.Contains(C)) Applied.Add(C);
                }
            // Copie avant iteration : NotifyDisplayApplied modifie ChunksAwaitingMesh.
            for (const FIntVector& C : Applied) NotifyDisplayApplied(C);
        };

    URealtimeMeshComponent* RMC = nullptr;
    if (URealtimeMeshComponent** Found = Pool->Find(ClusterCoord)) RMC = *Found;

    // Rien a afficher et rien d'existant : ne cree pas un composant pour du vide.
    if (MeshData.bIsEmpty && !RMC)
    {
        NotifyFootprint();
        return;
    }
    

    if (!RMC)
    {
        RMC = NewObject<URealtimeMeshComponent>(this);
        // Mobility AVANT RegisterComponent : un composant Static deja enregistre
        // ne peut plus etre deplace -> le cluster resterait plante a l'origine.
        RMC->SetMobility(EComponentMobility::Movable);
        RMC->SetCollisionEnabled(ECollisionEnabled::NoCollision);   // clusters LOD>0 = visuel seul
        RMC->bVisibleInRayTracing = false;                          // evite les reconstructions de SBT
        RMC->SetCastShadow(false);                                  // evite les invalidations VSM
        RMC->RegisterComponent();
        RMC->AttachToComponent(RootComponent, FAttachmentTransformRules::KeepWorldTransform);
        RMC->SetWorldLocation(ClusterOrigin);
        RMC->SetCanEverAffectNavigation(false);

        // Le composant fabrique et possede son mesh. Un NewObject<URealtimeMeshSimple>
        // produirait un objet orphelin que le composant ignorerait.
        if (URealtimeMeshSimple* NewMesh = RMC->InitializeRealtimeMesh<URealtimeMeshSimple>())
        {
            NewMesh->SetupMaterialSlot(0, TEXT("Cluster"), ClusterMaterial);
        }

        Pool->Add(ClusterCoord, RMC);
    }

    URealtimeMeshSimple* ClusterMesh = Cast<URealtimeMeshSimple>(RMC->GetRealtimeMesh());
    if (!ClusterMesh)
    {
        NotifyFootprint();
        return;
    }

    // Cluster devenu vide : on retire le groupe plutot que de pousser un StreamSet vide
    // (crash connu en RMC 5.3.2). Le composant reste dans le pool, pret a resservir.
    if (MeshData.bIsEmpty)
    {
        if (HasGroup->Contains(ClusterCoord))
        {
            ClusterMesh->RemoveSectionGroup(GroupKey);
            HasGroup->Remove(ClusterCoord);
        }
        NotifyFootprint();
        return;
    }

    if (!HasGroup->Contains(ClusterCoord))
    {
        ClusterMesh->CreateSectionGroup(GroupKey, MoveTemp(MeshData.Streams));
        HasGroup->Add(ClusterCoord);
    }
    else
    {
        ClusterMesh->UpdateSectionGroup(GroupKey, MoveTemp(MeshData.Streams));
    }

    NotifyFootprint();
}

void AChunckManager::TrySafeSpawn()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_TrySafeSpawn);

    // L'autorite (serveur, ou partie solo) place les pawns : un client qui se deplacerait seul
    // serait corrige par le serveur. Le timer tourne en continu : chaque joueur qui arrive
    // (y compris le deuxieme, le dixieme...) est place UNE fois, sur le vrai sol.
    UWorld* World = GetWorld();
    if (!World || !HasAuthority() || !TerrainGenerator.IsReady())
    {
        return;
    }

    // Phase 6 : on ne pose un pawn que sur le terrain DEFINITIF. Avant, il etait pose des le premier passage, puis
    // le terrain changeait sous lui : lits des rivieres et plateaux des villes (zones appliquees au Tick suivant),
    // batiments (plan publie au retour des rivieres). Le pawn se retrouvait dans la roche ou dans un mur.
    // En attendant, il est immobilise (pas de chute dans le vide, ou il n'y a encore aucun chunk).
    const double Now = World->GetTimeSeconds();
    if (SafeSpawnStartTime < 0.0)
    {
        SafeSpawnStartTime = Now;
    }
    const bool bTerrainFinal = (!bGenerateRivers || bRiversGenerated) && !bZoneJournalDirty;
    const bool bGiveUpWaiting = Now - SafeSpawnStartTime > (double)SafeSpawnMaxWaitSeconds;

    // Bord de la ville principale (Settlement/SettlementSpawn) : calcule au plus une fois par passage, et seulement
    // quand un pawn est pret a etre pose. Sans plan de villes, ou avec Settlement.SpawnAtCity 0 : l'origine, comme avant.
    SettlementSpawn::FResult CitySpawn;
    bool bCitySpawnComputed = false;

    for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
    {
        APlayerController* PC = It->Get();
        APawn* Pawn = PC ? PC->GetPawn() : nullptr;
        if (!IsValid(Pawn) || SafeSpawnedPawns.Contains(Pawn))
        {
            continue;   // pas encore possede (le timer repassera), ou deja place
        }
        ACharacter* WaitingCharacter = Cast<ACharacter>(Pawn);
        if (!bTerrainFinal && !bGiveUpWaiting)
        {
            if (WaitingCharacter && WaitingCharacter->GetCharacterMovement())
            {
                WaitingCharacter->GetCharacterMovement()->DisableMovement();   // MOVE_None : ni gravite ni deplacement
            }
            continue;
        }
        if (!bTerrainFinal)
        {
            UE_LOG(LogTemp, Warning, TEXT("SPAWN SUR | rivieres toujours pas revenues apres %.0f s : %s pose quand meme"),
                SafeSpawnMaxWaitSeconds, *Pawn->GetName());
        }

        float HalfHeightCm = 0.0f;
        if (const ACharacter* Character = Cast<ACharacter>(Pawn))
        {
            HalfHeightCm = Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
        }

        // Depart juste au-dessus de la surface du generateur, puis la VRAIE colonne :
        // pinceaux (cratere sous le point d'apparition), editions, grottes.
        FVector Safe = Pawn->GetActorLocation();
        FVector2D CityDir = FVector2D::ZeroVector;   // non nul : le pawn est pose au bord de la ville, tourne vers elle
        if (bTerrainFinal && SettlementPlan.IsValid() && TerrainConfig.IsValid() && SettlementSpawn::IsEnabled())
        {
            if (!bCitySpawnComputed)
            {
                bCitySpawnComputed = true;
                CitySpawn = SettlementSpawn::FindEdgePoint(*SettlementPlan,
                    [this](int32 X, int32 Y) { return TerrainGenerator.ComputeHeight((float)X, (float)Y); },
                    (int32)VoxelSize, (int32)TerrainConfig->Global.SeaLevel);
                UE_LOG(LogTemp, Display, TEXT("SPAWN VILLE | site #%d : %s (%d points essayes, %.0f m du centre)"),
                    CitySpawn.SiteId, CitySpawn.bFound ? TEXT("point trouve au bord") : TEXT("aucun point sec et plat : origine du monde"),
                    CitySpawn.Tries, CitySpawn.DistanceToCenterM);
            }
            if (CitySpawn.bFound)
            {
                CityDir = FVector2D(CitySpawn.LookAtVox - CitySpawn.PointVox).GetSafeNormal();
                // Plusieurs joueurs : 2,5 m d'ecart de part et d'autre, perpendiculairement au regard (0, +1, -1, +2...).
                const int32 Slot = SafeSpawnedPawns.Num() % 8;
                const double SideCm = ((Slot + 1) / 2) * ((Slot % 2) ? 250.0 : -250.0);
                Safe.X = (double)CitySpawn.PointVox.X * VoxelSize - CityDir.Y * SideCm;
                Safe.Y = (double)CitySpawn.PointVox.Y * VoxelSize + CityDir.X * SideCm;
            }
        }
        Safe.Z = GetProceduralGroundZ(Safe) + 2.0f * VoxelSize;
        float GroundZ = 0.0f;
        if (!FindVoxelGroundZ(Safe, SafeSpawnMaxUpVoxels, SafeSpawnMaxDownVoxels, GroundZ))
        {
            GroundZ = GetProceduralGroundZ(Safe);   // ancien comportement : surface du generateur
        }
        Safe.Z = GroundZ + HalfHeightCm + 5.0f * VoxelSize;
        Pawn->SetActorLocation(Safe, false, nullptr, ETeleportType::TeleportPhysics);
        if (!CityDir.IsZero())
        {
            // Regard vers le centre de la ville. ClientSetRotation : la camera d'un client distant suit aussi.
            const FRotator Facing(0.0, FMath::RadiansToDegrees(FMath::Atan2(CityDir.Y, CityDir.X)), 0.0);
            Pawn->SetActorRotation(Facing);
            PC->ClientSetRotation(Facing);
        }
        if (WaitingCharacter && WaitingCharacter->GetCharacterMovement())
        {
            WaitingCharacter->GetCharacterMovement()->SetMovementMode(MOVE_Falling);   // rend la main a la physique
        }
        SafeSpawnedPawns.Add(Pawn);
        NotifyPawnTeleported();   // le saut d'apparition n'est pas une vitesse (clipmap)
        UE_LOG(LogTemp, Display, TEXT("SPAWN SUR | %s place a Z=%.0f cm (sol %.0f cm)"), *Pawn->GetName(), Safe.Z, GroundZ);
    }

    // Pawns detruits (deconnexion, mort) : on oublie.
    for (auto It = SafeSpawnedPawns.CreateIterator(); It; ++It)
    {
        if (!It->IsValid())
        {
            It.RemoveCurrent();
        }
    }
}
bool AChunckManager::CompareMask(const FMask& M1, const FMask& M2)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_CompareMask);

    return M1.Block == M2.Block && M1.Normal == M2.Normal;
}


bool AChunckManager::ShouldRebuildVisibility() const
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_ShouldRebuildVisibility);

    if(bNeedsInitialBuild || bPlayerChangedChunk || bStreamingSettingsDirty || bForceVisibilityRefresh)
    {
        return true;
    }

    APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
    APawn* Pawn = PC ? PC->GetPawn() : nullptr;
    if (!IsValid(Pawn)) return false;

    return FVector::DistSquared(Pawn->GetActorLocation(), LastRebuildPosition)
        > LODRebuildDistance * LODRebuildDistance;
}

bool AChunckManager::ResolveVoxelWorldIfNeeded()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_ResolveVoxelWorldIfNeeded);

    if (IsValid(VoxelWorld)) return true;
    TArray<AActor*> Found;
    UGameplayStatics::GetAllActorsOfClass(GetWorld(), AVoxelWorld::StaticClass(), Found);
    if (Found.Num() > 0) VoxelWorld = Cast<AVoxelWorld>(Found[0]);
    return IsValid(VoxelWorld);
}

void AChunckManager::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);    // garde les proprietes repliquees d'AActor
    DOREPLIFETIME(AChunckManager, ServerWorldMapChecksum);  // somme de la carte du monde, comparee par chaque client
    DOREPLIFETIME(AChunckManager, EditJournal);             // le journal est envoye a tous les clients
    DOREPLIFETIME(AChunckManager, ZoneJournal);             // zones d'influence nees en jeu
    DOREPLIFETIME(AChunckManager, SettlementJournal);
    DOREPLIFETIME(AChunckManager, ServerSettlementChecksum);
}

void AChunckManager::CarveSphereAt(const FVector& WorldCenter, float RadiusMeters)
{
    const FIntVector CenterVoxel = WorldToVoxelGlobal(WorldCenter);                             // cm -> voxel global
    const int32 RadiusVoxels = FMath::Max(1, FMath::CeilToInt(RadiusMeters * 100.f / VoxelSize)); // m -> cm -> voxels, une seule fois
    CarveSphereVoxels(CenterVoxel, RadiusVoxels);                                               // a partir d'ici, tout est en voxels
}

void AChunckManager::CarveSphereVoxels(const FIntVector& CenterVoxel, int32 RadiusVoxels)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_CarveSphereVoxels);    // visible dans Unreal Insights

    if (!HasAuthority())                                        // seul le serveur (ou le Standalone) decide
    {
        UE_LOG(LogTemp, Warning, TEXT("CarveSphereVoxels appele sans autorite : ignore (passe par un RPC serveur)"));
        return;                                                 // un client qui creuserait seul divergerait
    }
    if (!IsValid(VoxelWorld) || RadiusVoxels <= 0)              // monde pas pret ou rayon absurde
    {
        return;                                                 // on sort AVANT de consommer un Seq : pas de trou dans la numerotation
    }

    FVoxelBrushOp Op;                                           // l'operation qui sera appliquee ici ET chez chaque client
    Op.Type = EVoxelBrushType::Sphere;                          // forme
    Op.CenterVoxel = CenterVoxel;                               // centre en voxels globaux
    Op.RadiusVoxels = RadiusVoxels;                             // rayon en voxels
    Op.MaterialId = 0;                                          // 0 = air : on creuse
    Op.Seq = NextBrushSeq++;                                    // numero unique et croissant, donne par le serveur seul

    ApplyBrushOpToWorld(Op);                                    // le serveur applique tout de suite (collision a jour)

    FVoxelEditEntry& Entry = EditJournal.Items.AddDefaulted_GetRef();   // nouvelle ligne au journal, par reference
    Entry.Op = Op;                                              // on y copie l'operation
    EditJournal.MarkItemDirty(Entry);                           // OBLIGATOIRE : sans ca, le moteur ne voit pas la ligne
    OnBrushOpCommitted.Broadcast(Op);
}

void AChunckManager::ApplyBrushOpToWorld(const FVoxelBrushOp& Op)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_ApplyBrushOpToWorld);  // visible dans Unreal Insights

    if (!IsValid(VoxelWorld))                                   // garde : les deux appelants verifient deja, on reste prudent
    {
        return;
    }

    // 1) Verite persistante : l'index. UNE copie du pinceau, quelle que soit sa taille.
    //    (Avant : une copie dans le calque de chaque chunk de la boite, soit 244 millions de chunks
    //    parcourus sous ChunckMutex pour un cratere de 1 km.)
    //    Copie-sur-ecriture : un ensemble desire en cours de calcul garde son instantane, intact.
    if (!BrushIndex.IsValid())
    {
        BrushIndex = MakeShared<FVoxelBrushIndex, ESPMode::ThreadSafe>();
    }
    else if (!BrushIndex.IsUnique())
    {
        BrushIndex = MakeShared<FVoxelBrushIndex, ESPMode::ThreadSafe>(*BrushIndex);
    }
    if (!BrushIndex->Add(Op))
    {
        return;                                                 // meme Seq deja applique : jamais deux fois
    }

    // 1b) La boite LOD0 ne contient pas la roche profonde : un cratere qui y descend doit la faire naitre.
    //     L'ensemble desire est recalcule (asynchrone, au plus un en vol, demandes fusionnees par le drapeau).
    if (bClipmapReplaceClusters && bClipmapLOD0CullDeepRock && IsBrushTouchingLOD0Box(Op))
    {
        bDesiredRequested = true;
    }

    // 2) Chunks CHARGES touches : leurs voxels changent tout de suite (affichage, collision).
    //    Les chunks non charges n'ont rien a faire : ils naitront avec le cratere (FillChunck lit l'index).
    const FIntVector& C = Op.CenterVoxel;                       // alias court du centre
    const int32 R = Op.RadiusVoxels;                            // alias court du rayon

    // Boite englobante de la sphere, en coordonnees chunk. FloorDivInt : correct pour les negatifs.
    const FIntVector ChunkMin(FloorDivInt(C.X - R, ChunkSize), FloorDivInt(C.Y - R, ChunkSize), FloorDivInt(C.Z - R, ChunkSize));
    const FIntVector ChunkMax(FloorDivInt(C.X + R, ChunkSize), FloorDivInt(C.Y + R, ChunkSize), FloorDivInt(C.Z + R, ChunkSize));
    const double BoxChunks = (double)(ChunkMax.X - ChunkMin.X + 1) * (double)(ChunkMax.Y - ChunkMin.Y + 1)
        * (double)(ChunkMax.Z - ChunkMin.Z + 1);

    TMap<FIntVector, int32> TouchedChunks;                      // chunks reellement modifies -> leur LOD (pour le routage du rebuild)

    {
        FScopeLock Lock(&VoxelWorld->ChunckMutex);              // les workers lisent Chuncks : on verrouille

        auto TryChunk = [this, &Op, &TouchedChunks](const FIntVector& CC, FChunckDataStructure& Data)
            {
                // Meme test que l'ancien calque : la sphere touche-t-elle la boite du chunk ?
                const int64 Min[3] = { (int64)CC.X * ChunkSize, (int64)CC.Y * ChunkSize, (int64)CC.Z * ChunkSize };
                const int64 Max[3] = { Min[0] + ChunkSize - 1, Min[1] + ChunkSize - 1, Min[2] + ChunkSize - 1 };
                if (!FVoxelBrushIndex::SphereTouchesBox(Op, Min, Max) || Data.Voxels.Num() == 0)
                {
                    return;
                }
                if (ApplyBrushOp(Data.Voxels.Edit(), CC, Data.LOD, ChunkSize, Op))   // modifie ses voxels a SON LOD
                {
                    TouchedChunks.Add(CC, Data.LOD);    // a reconstruire
                    Data.bIsAllSolid = false;           // la preuve "plein" ne tient plus
                }
            };

        if (BoxChunks <= (double)VoxelWorld->Chuncks.Num())
        {
            // Petit pinceau : on parcourt sa boite.
            for (int32 cz = ChunkMin.Z; cz <= ChunkMax.Z; ++cz)
                for (int32 cy = ChunkMin.Y; cy <= ChunkMax.Y; ++cy)
                    for (int32 cx = ChunkMin.X; cx <= ChunkMax.X; ++cx)
                    {
                        const FIntVector CC(cx, cy, cz);
                        if (FChunckDataStructure* Data = VoxelWorld->Chuncks.Find(CC))
                        {
                            TryChunk(CC, *Data);
                        }
                    }
        }
        else
        {
            // Enorme cratere : on parcourt les chunks CHARGES (quelques dizaines de milliers au plus).
            for (TPair<FIntVector, FChunckDataStructure>& P : VoxelWorld->Chuncks)
            {
                const FIntVector& CC = P.Key;
                if (CC.X < ChunkMin.X || CC.X > ChunkMax.X || CC.Y < ChunkMin.Y || CC.Y > ChunkMax.Y
                    || CC.Z < ChunkMin.Z || CC.Z > ChunkMax.Z)
                {
                    continue;
                }
                TryChunk(CC, P.Value);
            }
        }
    }   // verrou relache ici : DispatchChunkRebuilds le reprend

    DispatchChunkRebuilds(TouchedChunks);                       // chunks touches + leurs voisins (padding du mesher)

    // 3) Clipmap : chunks affiches touches (avant : RefreshClipmapBrushOps, qui reparcourait tout a chaque frame).
    if (bClipmapRenderActive)
    {
        MarkClipmapDirtyForOp(Op);
    }
}

void AChunckManager::ReceiveReplicatedBrushOp(const FVoxelBrushOp& Op)
{
    if (HasAuthority())                                         // le serveur a deja applique dans CarveSphereVoxels
    {
        return;                                                 // garde de securite : ne jamais appliquer deux fois
    }
    if (Op.Seq < NextSeqToApply)                                // deja applique (ligne recue deux fois)
    {
        return;
    }
    PendingReplicatedOps.Add(Op.Seq, Op);                       // rangee par numero ; appliquee plus tard, dans l'ordre
}

void AChunckManager::FlushReplicatedBrushOps()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_FlushReplicatedBrushOps);   // visible dans Unreal Insights

    if (HasAuthority() || PendingReplicatedOps.Num() == 0)      // serveur, ou rien en attente
    {
        return;
    }
    if (!IsValid(VoxelWorld))                                   // le journal peut arriver avant que le monde soit resolu
    {
        return;                                                 // on garde tout en attente, on reessaiera a la frame suivante
    }

    int32 Applied = 0;                                          // compteur du budget de cette frame
    while (Applied < MaxReplicatedOpsPerFrame)                  // plafond : un late joiner avec 5 000 ops ne gele pas l'image
    {
        if (!IsNextPatchReady())
        {
            break;                                              // [Effondrement] son contenu se calcule sur un autre fil
        }
        FVoxelBrushOp Op;                                       // copie locale de l'operation
        if (!PendingReplicatedOps.RemoveAndCopyValue(NextSeqToApply, Op))   // la suivante dans l'ordre est-elle la ?
        {
            break;                                              // non : un trou, la ligne n'est pas encore arrivee, on attend
        }
        ApplyBrushOpToWorld(Op);                                // exactement le chemin du serveur
        if (Op.Type == EVoxelBrushType::Patch) { OnPatchCommitted.Broadcast(Op); }   // [Effondrement] ce n'est pas un trou
        else { OnBrushOpCommitted.Broadcast(Op); }
        ++NextSeqToApply;                                       // on avance d'un cran dans l'ordre global
        ++Applied;                                              // consomme le budget
    }
}


void AChunckManager::RebuildDesiredChunkSet(TMap <FIntVector, int32>& OutChunksToKeep)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_RebuildDesiredChunkSet);
    OutChunksToKeep.Reset();
    const int32 HR = FMath::Max(0, HorizontalViewDistance);
    const int32 VR = FMath::Max(0, VerticalViewDistance);
    const int32 HRSq = HR * HR;

    const int32 ColumnsBefore = ColumnBoundsCache.Num();
    const double StartTime = FPlatformTime::Seconds();
    int32 CulledAir = 0;
    FScopeLock Lock(&VoxelWorld->ChunckMutex);

    for (const TPair<APawn*, FIntVector>& Src : LastPlayerChunks)
    {
        if (!IsValid(Src.Key)) continue;
        if (!IsValid(VoxelWorld)) return;
        const FVector PlayerPos = Src.Key->GetActorLocation();
        const FIntVector& Center = Src.Value;
        for (int32 dx = -HR; dx <= HR; ++dx)
            for (int32 dy = -HR; dy <= HR; ++dy)
            {
                if (dx * dx + dy * dy > HRSq) continue;          // disque horizontal
                FIntPoint Column(Center.X + dx, Center.Y + dy);
                FColumnBounds Bounds = GetColumnBounds(Column);
                for (int32 dz = -VR; dz <= VR; ++dz)
                {
                    FIntVector Coord = Center + FIntVector(dx, dy, dz);
                    if (IsChunkGuaranteedEmpty(Coord))
                    {
                        continue;
                    }
                    const bool bIsEdited = VoxelWorld->EditLayers.Contains(Coord) || HasBrushOpTouchingChunk(Coord, true);
                    if (!bIsEdited && (float)(Coord.Z * ChunkSize) >= Bounds.MaxH)
                    {
                        ++CulledAir;
                        continue;
                    }
                    const int32 LOD = GetLODForChunck(Coord, PlayerPos);
                    if (int32* Cur = OutChunksToKeep.Find(Coord))
                        *Cur = FMath::Min(*Cur, LOD);
                    else
                        OutChunksToKeep.Add(Coord, LOD);

                }
            }
    }
    static double LastLog = 0.0;
    const double Now = FPlatformTime::Seconds();
    if (Now - LastLog > 5.0)
    {
        LastLog = Now;
        /*
        UE_LOG(LogTemp, Display,
            TEXT("DESIRED | gardes=%d | air retires=%d (%.1f%%) | colonnes calculees=%d (cache=%d) | %.1f ms"),
            OutChunksToKeep.Num(), CulledAir,
            100.0 * CulledAir / FMath::Max(1, CulledAir + OutChunksToKeep.Num()),
            ColumnBoundsCache.Num() - ColumnsBefore, ColumnBoundsCache.Num(),
            (Now - StartTime) * 1000.0);

        UE_LOG(LogTemp, Display, TEXT("SHADOW | plein predit=%lld | erreurs LOD0=%lld LOD1=%lld LOD2=%lld LOD3=%lld"),
            ShadowPredicted, ShadowMiss[0], ShadowMiss[1], ShadowMiss[2], ShadowMiss[3]);*/
    }
}

void AChunckManager::BuildStreamingQueues(const TMap <FIntVector, int32>& DesiredChunks)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_BuildStreamingQueues);

    if (!IsValid(VoxelWorld)) return;

    // Snapshot des chunks existants UNE fois (un seul lock), pas par-coord.
    TMap <FIntVector, int32> Existing;
    {
        FScopeLock Lock(&VoxelWorld->ChunckMutex);
        Existing.Reserve(VoxelWorld->Chuncks.Num());
        for (const TPair<FIntVector, FChunckDataStructure>& P : VoxelWorld->Chuncks)
            Existing.Add(P.Key, P.Value.LOD);
    }

    FIntVector PlayerChunk = FIntVector::ZeroValue;
    if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
        if (APawn* Pawn = PC->GetPawn())
            PlayerChunk = GetPlayerChunck(Pawn->GetActorLocation());

    TArray<FIntVector> ToSpawn;
    for (const TPair<FIntVector, int32>& P : DesiredChunks)
    {
        const FIntVector Coord = P.Key;
        const int32* CurrentLOD = Existing.Find(Coord);
        if (!CurrentLOD)
        {
            if (!PendingSpawnSet.Contains(Coord))
            {
                ToSpawn.Add(Coord);
            }
        }
        else if (*CurrentLOD != P.Value)
        {
            if (!PendingTransitionSet.Contains(Coord))
            {
                PendingTransitionQueue.Enqueue(Coord);
                PendingTransitionSet.Add(Coord);
            }
        }
        PendingUnloadSet.Remove(Coord);   // redevenu desire -> annule un unload en attente
    }

    // Distance au carre en unites de chunk : arithmetique entiere, pas de sqrt.
    ToSpawn.Sort([&PlayerChunk](const FIntVector& A, const FIntVector& B)
        {
            const FIntVector DA = A - PlayerChunk;
            const FIntVector DB = B - PlayerChunk;
            return (DA.X * DA.X + DA.Y * DA.Y + DA.Z * DA.Z)
                < (DB.X * DB.X + DB.Y * DB.Y + DB.Z * DB.Z);
        });

    for (const FIntVector& Coord : ToSpawn)
    {
        PendingSpawnQueue.Enqueue(Coord);
        PendingSpawnSet.Add(Coord);
    }

    // UNLOAD : Existing − Desired
    for (const TPair<FIntVector, int32> P : Existing)
    {
        FIntVector Coord = P.Key;
        if (!DesiredChunks.Contains(Coord))
        {
            if (!PendingUnloadSet.Contains(Coord))
            {
                PendingUnloadQueue.Enqueue(Coord);
                PendingUnloadSet.Add(Coord);
            }
            PendingSpawnSet.Remove(Coord);   // plus désiré → annule un spawn en attente
        }
    }
}

void AChunckManager::ProcessSpawnQueue()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_ProcessSpawnQueue);

    if (!IsValid(VoxelWorld)) return;
    int32 Spawned = 0;
    APlayerController* PC = GetWorld()->GetFirstPlayerController();
    if (!PC)
    {
        //UE_LOG(LogTemp, Warning, TEXT(" AChunckManager::ProcessSpawnQueue() --> !PC"));
        return;
    }
    APawn* Pawn = PC->GetPawn();
    if (!Pawn) return;

    FVector PlayerPos = Pawn->GetActorLocation();
    while (Spawned < MaxSpawnPerFrame)
    {
        FIntVector Coord;
        if (!PendingSpawnQueue.Dequeue(Coord)) break;
        if (!PendingSpawnSet.Contains(Coord)) continue;   // annulé
        PendingSpawnSet.Remove(Coord);
        const int32 LOD = GetLODForChunck(Coord, PlayerPos);
        SpawnChunk(Coord, LOD, 1);                          // GenId=1 pour un spawn neuf
        ++PipeTotal.Spawned;
        ++Spawned;
    }
}

void AChunckManager::ProcessGenerationQueue()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_ProcessGenerationQueue);

    if (!IsValid(VoxelWorld)) return;
    const double Deadline = FPlatformTime::Seconds() + GenDispatchBudgetMs * 0.001;
    int32 Dispatched = 0;
    while (Dispatched < MaxGenPerFrame)
    {
        if ((Dispatched & 31) == 0 && FPlatformTime::Seconds() > Deadline)
        {
            break;
        }
        FIntVector Coord;
        if (!ChunckGenerationQueue.Dequeue(Coord)) break;

        int32 ChunkLOD = 0;
        int32 GenerationId = 0;
        bool bDispatch = false;
        {
            FScopeLock Lock(&VoxelWorld->ChunckMutex);
            if (FChunckDataStructure* Data = VoxelWorld->Chuncks.Find(Coord))
            {
                if (Data->Phase == EChunkLODPhase::GeneratingData)
                {
                    ChunkLOD = Data->PendingLOD;              // le LOD CIBLE
                    GenerationId = Data->PendingGenerationId;
                    bDispatch = true;
                }
                else if (!Data->bIsChunckGenerated)
                {
                    ChunkLOD = Data->LOD;
                    GenerationId = Data->GenerationId;
                    bDispatch = true;
                }
            }
        }
        if (!bDispatch) continue;                           // déchargé ou déjà généré
        FillChunck(EChunkVariant::Full, Coord, ChunkLOD, GenerationId);   // → ChunckGenerationJobQueue
        ++PipeTotal.GenDispatched;
        ++Dispatched;
    }
}

void AChunckManager::ProcessGenerationResults()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_ProcessGenerationResults);

    if (!IsValid(VoxelWorld)) return;

    const double Deadline = FPlatformTime::Seconds() + 0.003;
    FChunkGenResult Result;
    while (ChunckGenerationResult.Dequeue(Result))
    {
        PendingClusterGenCount += 1;
        ++PipeTotal.GenReturned;

        bool bAccepted = false;
        bool bSelfDirty = false;
        bool bReadyToCommit = false;
        int32 ResultLOD = 0;
        TArray<FIntVector, TInlineAllocator<6>> ExistingNeighbors;
        if (const FColumnBounds* Bound = ColumnBoundsCache.Find(FIntPoint(Result.Coord.X, Result.Coord.Y)))
        {
            if (!VoxelWorld->EditLayers.Contains(Result.Coord)
                && !HasBrushOpTouchingChunk(Result.Coord, false)
                && IsChunkGuaranteedSolid(Result.Coord, *Bound))
            {
                ++ShadowPredicted;
                if (!Result.bIsAllSolid)
                {
                    const int32 L = FMath::Clamp(Result.LOD, 0, 3);
                    ++ShadowMiss[L];
                    if (ShadowMiss[L] <= 20)
                    {
                        UE_LOG(LogTemp, Error, TEXT("SHADOW | (%d,%d,%d) LOD%d predit PLEIN mais ne l'est pas"),
                            Result.Coord.X, Result.Coord.Y, Result.Coord.Z, Result.LOD);
                    }
                }
            }
        }
        {
            FScopeLock Lock(&VoxelWorld->ChunckMutex);
            
            FChunckDataStructure* Data = VoxelWorld->Chuncks.Find(Result.Coord);
            if (!Data) continue;
            

            if (Data->Phase == EChunkLODPhase::GeneratingData
                && Result.GenerationId == Data->PendingGenerationId)
            {
                Data->PendingVoxels = MoveTemp(Result.Voxels);
                Data->bPendingIsAllSolid = Result.bIsAllSolid;
                bReadyToCommit = true;
            }
            else if (Result.GenerationId == Data->GenerationId)
            {
                Data->Voxels = MoveTemp(Result.Voxels);
                Data->bIsAllSolid = Result.bIsAllSolid;
                Data->bIsChunckGenerated = true;
                ResultLOD = Result.LOD;

                if (Result.LOD == 0)                      // le bloc qui utilise Dirs
                {
                    bSelfDirty = !Result.bIsAllEmpty;
                    for (const FIntVector& Dir : Dirs)
                        if (const FChunckDataStructure* N = VoxelWorld->Chuncks.Find(Result.Coord + Dir))
                            if (N->LOD == 0)              // n'enfile que du LOD0 réel
                                ExistingNeighbors.Add(Result.Coord + Dir);
                }
                bAccepted = true;
            }
            else continue;
        }

        if (bReadyToCommit)
        {
            PendingCommitSet.Add(Result.Coord);
            TelemetryStamp(Result.Coord, &FChunkJobTelemetry::TCommited, FPlatformTime::Seconds());
        }

        if (bAccepted)                                    // bloc, PAS un continue
        {
            ++PipeTotal.GenAccepted;
            if (ResultLOD == 0)
            {
                TelemetryStamp(Result.Coord, &FChunkJobTelemetry::TResultConsumed, FPlatformTime::Seconds());
                if (bSelfDirty) DirtyChuncks.Add(Result.Coord);
                for (const FIntVector& N : ExistingNeighbors) DirtyChuncks.Add(N);
            }
            else
            {
                RequestClusterRebuild(GetClusterCoord(Result.Coord, ResultLOD), ResultLOD);
            }
        }

        if (FPlatformTime::Seconds() > Deadline) break;
    }
}

void AChunckManager::ProcessDirtyChunks()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_ProcessDirtyChunks);

    if (!IsValid(VoxelWorld)) return;
    APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
    APawn* Pawn = PC ? PC->GetPawn() : nullptr;
    if (!IsValid(Pawn)) return;
    const FVector PlayerPos = Pawn->GetActorLocation();

    TArray<FIntVector> DirtyToProcess = DirtyChuncks.Array();
    DirtyToProcess.Sort([&](const FIntVector& A, const FIntVector& B)
        {
            return FVector::DistSquared(PlayerPos, FVector(A) * ChunkSize * VoxelSize)
                < FVector::DistSquared(PlayerPos, FVector(B) * ChunkSize * VoxelSize);
        });

    int32 RebuildCount = 0;
    for (const FIntVector& Coord : DirtyToProcess)
    {
        if (RebuildCount >= MaxRebuildPerFrame) break;
        if (!DirtyChuncks.Contains(Coord)) continue;

        const int32 DesiredLODLocal = GetLODForChunck(Coord, PlayerPos);
        AVoxelChunck* VoxelChunck = nullptr;
        bool bRemoveDirty = false, bReady = false;
        {
            FScopeLock Lock(&VoxelWorld->ChunckMutex);
            FChunckDataStructure* Data = VoxelWorld->Chuncks.Find(Coord);
            if (!Data)                          bRemoveDirty = true;
            else if (Data->LOD != 0)            bRemoveDirty = true;   // ← plus un chunk-acteur
            else if (!Data->bIsChunckGenerated) continue;              // pas prêt → reste dirty
            else
            {
                VoxelChunck = Data->VoxelChunck.Get();
                if (!IsValid(VoxelChunck)) bRemoveDirty = true;
                else                       bReady = true;
            }
        }
        if (bRemoveDirty) { DirtyChuncks.Remove(Coord); continue; }
        if (!bReady) continue;

        VoxelChunck->CurrentLOD = DesiredLODLocal;
        if (!VoxelChunck->bIsQueued)                          // flag porté par l'ACTEUR (cf. fix #2)
        {
            VoxelChunck->bIsQueued = true;
            PendingMeshToApply.Enqueue(Coord);                // file de FIntVector
            ++RebuildCount;
            DirtyChuncks.Remove(Coord);
        }
    }
}

void AChunckManager::ProcessMeshJobs()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_ProcessMeshJobs);

    if (!IsValid(VoxelWorld)) return;
    while (CurrentMeshJob < MaxMeshJob)
    {
        FIntVector Coord;
        if (!PendingMeshToApply.Dequeue(Coord)) break;
        ++CurrentMeshJob;                 // réserve le slot ; GenerateAsyncGreedyMesh le rend sur TOUS ses chemins
        TelemetryStamp(Coord, &FChunkJobTelemetry::TMeshDispatched, FPlatformTime::Seconds());
        GenerateAsyncGreedyMesh(Coord);
    }
}

void AChunckManager::ProcessPendingClusters()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_ProcessPendingClusters);

    if (!IsValid(VoxelWorld)) return;
    APlayerController* PC = GetWorld()->GetFirstPlayerController();
    if (!PC)
    {
        //UE_LOG(LogTemp, Warning, TEXT("AChunckManager::ProcessPendingClusters() --> !GetWorld()->GetFirstPlayerController()"));
        return;
    }
    APawn* Pawn = PC->GetPawn();
    if (!Pawn)
    {
        return;
    }
    FVector PlayerPos = Pawn->GetActorLocation();
    const FIntVector PlayerChunk = GetPlayerChunck(PlayerPos);
    const bool bCenterMoved = (PlayerChunk != LastClusterSortCenter);
    LastClusterSortCenter = PlayerChunk;
    int32 Dispatched = 0;   // meshes reellement lances : consomment des places
    int32 Skipped = 0;      // traites sur place : ne consomment pas de place, mais du game thread
    const int32 EffectiveClusterBudget = MaxClusterMeshJob;
    LastClusterBudget = EffectiveClusterBudget;
    const double ClusterDeadline = FPlatformTime::Seconds() + ClusterBudgetMs * 0.001;

    bool bBudgetHitThisFrame = false;

    auto ProcessTier = [&](TSet<FIntVector>& Pending, FClusterTierOrder& Order, int32 LOD)
        {
            if (Pending.Num() == 0)
            {
                Order.Sorted.Reset();   // vide sans liberer la memoire : reutilisee au prochain remplissage
                return;
            }

            if (Order.bDirty || bCenterMoved)
            {
                TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_ClusterSort);
                const double SortStart = FPlatformTime::Seconds();
                Order.Sorted = Pending.Array();
                Order.Sorted.Sort([&](const FIntVector& A, const FIntVector& B)
                    {
                        return FVector::DistSquared(PlayerPos, FVector(A) * ChunkSize * VoxelSize)
                            < FVector::DistSquared(PlayerPos, FVector(B) * ChunkSize * VoxelSize);
                    });
                Order.bDirty = false;
                PipeTotal.ClusterSortSeconds += FPlatformTime::Seconds() - SortStart;
                ++PipeTotal.ClusterSorts;

            }
            TMap<FIntVector, uint64>& LastMap =
                (LOD == 1) ? LastRequestFrameClusterTier1 :
                (LOD == 2) ? LastRequestFrameClusterTier2 : LastRequestFrameClusterTier3;

            TMap<FIntVector, uint64>& FirstMap =
                (LOD == 1) ? FirstRequestFrameClusterTier1 :
                (LOD == 2) ? FirstRequestFrameClusterTier2 : FirstRequestFrameClusterTier3;

            bool bAnyRemoved = false;
            for (const FIntVector& CC : Order.Sorted)
            {
                if (FPlatformTime::Seconds() > ClusterDeadline) 
                {
                    bBudgetHitThisFrame = true;
                    break; 
                }
                if (Dispatched >= MaxClusterDispatchPerFrame
                    || CurrentClusterMeshJob >= EffectiveClusterBudget
                    || Skipped >= MaxClusterSkipPerFrame
                    || FPlatformTime::Seconds() > ClusterDeadline)
                {
                    break;
                }
                ++PipeTotal.ClusterVisited;
                if (!Pending.Contains(CC))
                {
                    continue;   // perimee : sortie du set par un autre chemin
                }

                const uint64 Silent = GFrameCounter - LastMap[CC];
                const uint64 Waiting = GFrameCounter - FirstMap[CC];
                if (Silent < ClusterSettleFrames && Waiting < ClusterMaxWaitFrames)
                {
                    continue;
                }

                const EClusterDispatchResult R = TryDispatchClusterMesh(CC, LOD);
                if (R == EClusterDispatchResult::NotReady)
                {
                    ++PipeTotal.ClusterDispatchFail;
                    continue;
                }

                // Traite (lance OU saute) : sort du set dans les deux cas.
                FirstMap.Remove(CC);
                Pending.Remove(CC);   // l'entree du tableau devient perimee, on n'y touche pas ici
                bAnyRemoved = true;

                if (R == EClusterDispatchResult::Dispatched)
                {
                    ++PipeTotal.ClusterDispatched;
                    ++Dispatched;
                }
                else if (R == EClusterDispatchResult::Skipped)
                {
                    ++Skipped;   // seuls les sautes COUTEUX consomment ce plafond
                }
            }
            if (bAnyRemoved)
            {
                Order.Sorted.RemoveAll([&Pending](const FIntVector& C)
                    {
                        return !Pending.Contains(C);
                    });
            }
        };
    ProcessTier(PendingClusterTier1, ClusterOrderTier1, 1);
    ProcessTier(PendingClusterTier2, ClusterOrderTier2, 2);
    ProcessTier(PendingClusterTier3, ClusterOrderTier3, 3);
    if (bBudgetHitThisFrame) ++PipeTotal.ClusterBudgetHit;
}bool AChunckManager::UpdatePlayerChunkState()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_UpdatePlayerChunkState);

    UWorld* World = GetWorld();
    if (!World)
    {
        bPlayerChangedChunk = false;
        return false;
    }

    bool bAnyChanged = false;

    // Quels pawns existent encore cette frame (pour purger les partis)
    TSet<APawn*> SeenThisFrame;
    SeenThisFrame.Reserve(LastPlayerChunks.Num() + 1);

    for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
    {
        APlayerController* PC = It->Get();
        if (!PC) continue;

        APawn* Pawn = PC->GetPawn();
        if (!Pawn) continue;

        SeenThisFrame.Add(Pawn);

        const FIntVector CurrentChunk = GetPlayerChunck(Pawn->GetActorLocation());

        if (FIntVector* Cached = LastPlayerChunks.Find(Pawn))
        {
            if (*Cached != CurrentChunk)   // a VRAIMENT franchi une frontière
            {
                *Cached = CurrentChunk;    // écrit À TRAVERS le pointeur → maj la map
                bAnyChanged = true;
            }
        }
        else
        {
            LastPlayerChunks.Add(Pawn, CurrentChunk);   // nouveau pawn
            bAnyChanged = true;
        }
    }

    // Purge des pawns disparus — APRÈS la boucle, quand SeenThisFrame est complet
    for (auto It = LastPlayerChunks.CreateIterator(); It; ++It)
    {
        if (!SeenThisFrame.Contains(It.Key()))
        {
            It.RemoveCurrent();
            bAnyChanged = true;
        }
    }

    bPlayerChangedChunk = bAnyChanged;
    return bAnyChanged;
}

void AChunckManager::ProcessTransitionQueue()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_ProcessTransitionQueue);

    if (!IsValid(VoxelWorld)) return;
    int32 Done = 0;
    APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
    APawn* Pawn = PC ? PC->GetPawn() : nullptr;
    if (!IsValid(Pawn)) return;
    const FVector PlayerPos = Pawn->GetActorLocation();

    // CORRIGE : la fonction etait appelee DEUX fois de suite dans Tick, sans rien entre les deux.
    // Un seul appel avec un budget double est strictement equivalent (meme sequence de defilements),
    // et ne divise pas par deux la vitesse des transitions comme le ferait la simple suppression.
    const int32 TransitionBudget = 2 * MaxSpawnPerFrame;
    while (Done < TransitionBudget)
    {
        // Garde mémoire : un chunk en transition détient DEUX tableaux de voxels.
        // Sans plafond, un franchissement de frontière peut en mettre des milliers
        // en vol simultanément.
        if (PendingCommitSet.Num() + ChunksAwaitingMesh.Num() >= MaxConcurrentLODTransitions)
            break;

        FIntVector Coord;
        if (!PendingTransitionQueue.Dequeue(Coord)) break;
        if (!PendingTransitionSet.Contains(Coord)) continue;
        PendingTransitionSet.Remove(Coord);

        const int32 NewLOD = GetLODForChunck(Coord, PlayerPos);

        bool bStarted = false;
        {
            FScopeLock Lock(&VoxelWorld->ChunckMutex);
            FChunckDataStructure* D = VoxelWorld->Chuncks.Find(Coord);
            if (!D) continue;
            if (D->Phase != EChunkLODPhase::Stable) continue;   // transition déjà en cours
            if (D->LOD == NewLOD)                   continue;   // rien à faire

            D->PendingLOD = NewLOD;
            D->PendingGenerationId = ++NextGenerationId;
            D->Phase = EChunkLODPhase::GeneratingData;
            D->PhaseEnteredTime = FPlatformTime::Seconds();
            bStarted = true;
            // AUCUN Remove, AUCUN Destroy, AUCUN blanchiment de cluster.
            // L'ancienne représentation continue de s'afficher, intacte.
        }

        if (!bStarted) continue;

        ChunckGenerationQueue.Enqueue(Coord);
        ++Done;
    }
}
void AChunckManager::ProcessUnloadQueue()
{
TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_ProcessUnloadQueue);

if (!IsValid(VoxelWorld)) return;

int32 UnloadedThisFrame = 0;

// --- Integration clipmap : passage de relais. Un chunk LOD0 qui sort de la boite 0 reste affiche
//     tant que le chunk de clipmap qui le remplace n'est pas affiche (ou que le delai est depasse).
const double UnloadNow = FPlatformTime::Seconds();
FIntVector ClipP0 = FIntVector::ZeroValue;
int32 ClipNumLevels = 0;
if (bClipmapReplaceClusters && bClipmapRenderActive)
{
    if (const APlayerController* ClipPC = GetWorld()->GetFirstPlayerController())
    {
        if (const APawn* ClipPawn = ClipPC->GetPawn())
        {
            const double S0 = (double)ChunkSize * (double)VoxelSize;
            ClipP0 = FClipmapRings::WorldToChunk0(ClipPawn->GetActorLocation(), S0);
            ClipNumLevels = FClipmapRings::ComputeNumLevels(ClipMapRadius, S0, ClipMapViewDistance);
        }
    }
}
TArray<FIntVector> DeferredUnloads;   // re-enfiles APRES la boucle : pas de boucle infinie dans la frame

TSet<FIntVector> ClustersTier1Touched;
TSet<FIntVector> ClustersTier2Touched;
TSet<FIntVector> ClustersTier3Touched;
while (UnloadedThisFrame < MaxUnloadPerFrame)
{
    FIntVector Coord;
    if (!PendingUnloadQueue.Dequeue(Coord)) break;
    if (!PendingUnloadSet.Contains(Coord))
    {
        LOD0UnloadDeferSince.Remove(Coord);   // redevenu desire entre-temps
        continue;
    }
    if (ClipNumLevels > 0 && ShouldDeferLOD0Unload(Coord, ClipP0, ClipNumLevels, UnloadNow))
    {
        DeferredUnloads.Add(Coord);   // reste dans PendingUnloadSet : un retour dans l'ensemble desire l'annule
        continue;
    }
    LOD0UnloadDeferSince.Remove(Coord);
    PendingUnloadSet.Remove(Coord);
    bool bDestroyed = false;
    int32 UnloadedLOD = 0;
    int32 PendingRelease = INDEX_NONE;
    FIntVector PendingReleaseCC = FIntVector::ZeroValue;
{
    FScopeLock Lock(&VoxelWorld->ChunckMutex);
    FChunckDataStructure* Data = VoxelWorld->Chuncks.Find(Coord);
    if (Data)
    {
        UnloadedLOD = Data->LOD;
                    // Le chunk part alors qu'il attendait sa nouvelle représentation :
                    // son ANCIENNE doit être libérée aussi, sinon elle reste affichée.
                    if (Data->Phase == EChunkLODPhase::AwaitingNewMesh)
                    {
                        PendingRelease = Data->ReleaseLOD;

                        PendingReleaseCC = Data->ReleaseClusterCoord;
                    }

                    if (Data->VoxelChunck.IsValid())
                    {
                        Data->VoxelChunck->bIsBeingDestroyed = true;
                        Data->VoxelChunck->Destroy();
                    }

                    VoxelWorld->Chuncks.Remove(Coord);
                    bDestroyed = true;
                }
            }

            if (!bDestroyed) continue;

            if (TObjectPtr<UInstancedStaticMeshComponent>* ISM = TreeISMPerChunk.Find(Coord))
            {
                ISM->Get()->DestroyComponent();
                TreeISMPerChunk.Remove(Coord);
            }


            // Purge des états de transition — sinon fuite permanente dans les deux sets
            // et logs watchdog en boucle sur un chunk qui n'existe plus.
            ChunksAwaitingMesh.Remove(Coord);
            PendingCommitSet.Remove(Coord);

            // Jointures LOD0 : un voisin absent est lu comme de l'air (BuildChunkPaddedVolumeFromSnapshot).
            // Les voisins LOD0 restants doivent donc etre remailles pour montrer leur mur vers la clipmap.
            // ProcessDirtyChunks ignore seul les coords absentes ou pas en LOD0.
            if (bClipmapReplaceClusters)
            {
                for (const FIntVector& D : Dirs)
                {
                    DirtyChuncks.Add(Coord + D);
                }
            }

            if (UnloadedLOD >= 1)
            {
                const FIntVector CC = GetClusterCoord(Coord, UnloadedLOD);
                if (UnloadedLOD == 1)      ClustersTier1Touched.Add(CC);
                else if (UnloadedLOD == 2) ClustersTier2Touched.Add(CC);
                else                       ClustersTier3Touched.Add(CC);
            }

            if (PendingRelease >= 1)
            {
                if (PendingRelease == 1)      ClustersTier1Touched.Add(PendingReleaseCC);
                else if (PendingRelease == 2) ClustersTier2Touched.Add(PendingReleaseCC);
                else                          ClustersTier3Touched.Add(PendingReleaseCC);
            }

            ++UnloadedThisFrame;
        }

        for (const FIntVector& C : DeferredUnloads) PendingUnloadQueue.Enqueue(C);

        for (const FIntVector& CC : ClustersTier1Touched) RequestClusterRebuild(CC, 1);
        for (const FIntVector& CC : ClustersTier2Touched) RequestClusterRebuild(CC, 2);
        for (const FIntVector& CC : ClustersTier3Touched) RequestClusterRebuild(CC, 3);
    }

bool AChunckManager::IsChunkGuaranteedEmpty(const FIntVector& Coord) const
{
    const int32 MaxSurfaceVoxel = FMath::CeilToInt(TerrainGenerator.GetMaxPossibleHeight()) + ChunkSize;
    if (Coord.Z * ChunkSize < MaxSurfaceVoxel)
    {
        return false;   // sous la surface possible : pas de preuve, inutile de regarder les batiments
    }
    if (SettlementPlan.IsValid())
    {
        const FIntVector CMin = Coord * ChunkSize;
        if (SettlementPlan->IntersectsBox(CMin, CMin + FIntVector(ChunkSize - 1)))
        {
            return false;   // une tour traverse ce chunk
        }
    }
    return true;
}

bool AChunckManager::IsChunkGuaranteedSolid(const FIntVector& Coord, const FColumnBounds& Bounds) const
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_IsChunkGuaranteedSolid);
    float TopLevel = Coord.Z * ChunkSize + ChunkSize - 1;
    if (TopLevel + 1 >= Bounds.MinH)
    {
        return false;
    }
    float Half = (ChunkSize - 1) * 0.5;
    FVector Center = FVector(Coord * ChunkSize) + Half;
    float Radius = (Half + 1) * FMath::Sqrt(3.0f);
    const bool bSolid = TerrainGenerator.CaveNoiseAt(Center.X, Center.Y, Center.Z) + CaveLipschitz * Radius
        <= TerrainGenerator.GetCaveThreshold();
    if (!bSolid || !SettlementPlan.IsValid())
    {
        return bSolid;
    }
    const FIntVector CMin = Coord * ChunkSize;
    return !SettlementPlan->IntersectsBox(CMin, CMin + FIntVector(ChunkSize - 1));   // un batiment enterre (fondations, cave) n'est pas de la roche pleine
}

void AChunckManager::ProcessLODCommits()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_ProcessLODCommits);

    if (!IsValid(VoxelWorld) || PendingCommitSet.Num() == 0) return;

    for (const FIntVector& Coord : PendingCommitSet.Array())
    {
        PendingCommitSet.Remove(Coord);

        int32 OldLOD = INDEX_NONE, NewLOD = INDEX_NONE;
        bool bNeedActor = false;
        {
            FScopeLock Lock(&VoxelWorld->ChunckMutex);
            FChunckDataStructure* ChunkDataStructure = VoxelWorld->Chuncks.Find(Coord);
            if (!ChunkDataStructure || ChunkDataStructure->Phase != EChunkLODPhase::GeneratingData) continue;

            OldLOD = ChunkDataStructure->LOD;
            NewLOD = ChunkDataStructure->PendingLOD;

            // Bascule atomique de la donnée
            ChunkDataStructure->Voxels = MoveTemp(ChunkDataStructure->PendingVoxels);
            ChunkDataStructure->bIsAllSolid = ChunkDataStructure->bPendingIsAllSolid;
            ChunkDataStructure->PendingVoxels.Empty();
            ChunkDataStructure->LOD = NewLOD;
            ChunkDataStructure->GenerationId = ChunkDataStructure->PendingGenerationId;
            ChunkDataStructure->bIsChunckGenerated = true;

            // Ce qu'il faudra libérer QUAND la nouvelle représentation sera affichée
            ChunkDataStructure->ReleaseLOD = OldLOD;
            ChunkDataStructure->ReleaseClusterCoord = (OldLOD >= 1)
                ? GetClusterCoord(Coord, OldLOD) : FIntVector::ZeroValue;

            ChunkDataStructure->Phase = EChunkLODPhase::AwaitingNewMesh;
            ChunkDataStructure->PhaseEnteredTime = FPlatformTime::Seconds();

            bNeedActor = (NewLOD == 0 && !ChunkDataStructure->VoxelChunck.IsValid());
        }

        ChunksAwaitingMesh.Add(Coord);

        if (bNeedActor)   // SpawnActor hors lock
        {
            AVoxelChunck* A = GetWorld()->SpawnActor<AVoxelChunck>(
                VoxelChunckClass, FVector(Coord) * ChunkSize * VoxelSize, FRotator::ZeroRotator);
            if (IsValid(A))
            {
                A->SetChunckManager(this);
                A->Coord = Coord;
                FScopeLock Lock(&VoxelWorld->ChunckMutex);
                if (FChunckDataStructure* D = VoxelWorld->Chuncks.Find(Coord))
                    D->VoxelChunck = A;
            }
        }

        // Construire la NOUVELLE représentation. L'ancienne reste affichée.
        if (NewLOD == 0)
        {
            DirtyChuncks.Add(Coord);
            TArray<FIntVector> NeighboorArray;
            FScopeLock Lock(&VoxelWorld->ChunckMutex);
            for (FIntVector Dir : Dirs)
            {
                if (FChunckDataStructure* D = VoxelWorld->Chuncks.Find(Coord + Dir))
                {
                    if (D->LOD == 0)
                    {
                        NeighboorArray.Add(Coord + Dir);
                    }
                }
            }
            for (FIntVector NeighboorCoord : NeighboorArray)
            {
                DirtyChuncks.Add(NeighboorCoord);
            }
        }
        else
        {
            RequestClusterRebuild(GetClusterCoord(Coord, NewLOD), NewLOD);
        }
    }
}

void AChunckManager::RequestClusterRebuild(FIntVector CC, int32 Tier)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_RequestClusterRebuild);
    int32 Count = ++ChunkAlreadyBuilt.FindOrAdd(CC);
    /*if (Count > 1)
    {
        NathanDebug(TEXT("Cluster (%d,%d,%d) rebati %d fois"), CC.X, CC.Y, CC.Z, Count);
    }
    */
    if (Tier < 1) return;
    TMap<FIntVector, int32>& VMap =
        (Tier == 1) ? ClusterMeshVersionTier1 :
        (Tier == 2) ? ClusterMeshVersionTier2 : ClusterMeshVersionTier3;
    ++VMap.FindOrAdd(CC);        // les jobs en vol deviennent périmés — ça reste nécessaire

    bool bIsAlreadyInSet = false;
    TSet<FIntVector>& PendingSet =
        (Tier == 1) ? PendingClusterTier1 :
        (Tier == 2) ? PendingClusterTier2 : PendingClusterTier3;
    FClusterTierOrder& Order =
        (Tier == 1) ? ClusterOrderTier1 :
        (Tier == 2) ? ClusterOrderTier2 : ClusterOrderTier3;
    PendingSet.Add(CC, &bIsAlreadyInSet);
    if (!bIsAlreadyInSet)
    {
        Order.bDirty = true;   // seul cas ou l'ordre devient faux
    }
    
    TMap<FIntVector, uint64>& LastMap =
        (Tier == 1) ? LastRequestFrameClusterTier1 :
        (Tier == 2) ? LastRequestFrameClusterTier2 : LastRequestFrameClusterTier3;

    TMap<FIntVector, uint64>& FirstMap =
        (Tier == 1) ? FirstRequestFrameClusterTier1 :
        (Tier == 2) ? FirstRequestFrameClusterTier2 : FirstRequestFrameClusterTier3;

    LastMap.Add(CC, GFrameCounter);

    if (!FirstMap.Contains(CC))
    {
        FirstMap.Add(CC, GFrameCounter);
    }

}

void AChunckManager::NotifyDisplayApplied(FIntVector Coord)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_NotifyDisplayApplied);

    if (!IsValid(VoxelWorld)) return;

    int32 ReleaseLOD = INDEX_NONE;
    FIntVector ReleaseCC = FIntVector::ZeroValue;
    AVoxelChunck* ActorToKill = nullptr;
    {
        FScopeLock Lock(&VoxelWorld->ChunckMutex);
        FChunckDataStructure* D = VoxelWorld->Chuncks.Find(Coord);
        if (!D || D->Phase != EChunkLODPhase::AwaitingNewMesh)
        {
            ChunksAwaitingMesh.Remove(Coord);
            return;
        }

        ReleaseLOD = D->ReleaseLOD;
        ReleaseCC = D->ReleaseClusterCoord;


        // L'ancienne représentation était un acteur LOD0, et le chunk n'est plus
        // en LOD0 : l'acteur n'affiche plus rien d'utile.
        if (ReleaseLOD == 0 && D->LOD != 0)
        {
            ActorToKill = D->VoxelChunck.Get();
            D->VoxelChunck = nullptr;
        }

        D->ReleaseLOD = INDEX_NONE;
        D->ReleaseClusterCoord = FIntVector::ZeroValue;
        D->Phase = EChunkLODPhase::Stable;
    }
    ChunksAwaitingMesh.Remove(Coord);

    // Deux décisions INDÉPENDANTES, jamais un if/else :
    // ReleaseLOD == 0 -> acteur à détruire ; ReleaseLOD >= 1 -> cluster à rebâtir.
    if (ActorToKill && IsValid(ActorToKill))
    {
        ActorToKill->bIsBeingDestroyed = true;
        ActorToKill->Destroy();
    }

    if (ReleaseLOD >= 1)
    {
        RequestClusterRebuild(ReleaseCC, ReleaseLOD);
    }
}

void AChunckManager::ProcessLODWatchdog()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_ProcessLODWatchdog);

    if (!IsValid(VoxelWorld) || ChunksAwaitingMesh.Num() == 0) return;
    const double Now = FPlatformTime::Seconds();

    TArray<FIntVector> TimedOut;
    {
        FScopeLock Lock(&VoxelWorld->ChunckMutex);
        for (const FIntVector& Coord : ChunksAwaitingMesh)
        {
            const FChunckDataStructure* D = VoxelWorld->Chuncks.Find(Coord);
            if (!D || D->Phase != EChunkLODPhase::AwaitingNewMesh
                || (Now - D->PhaseEnteredTime) > LODSwapWatchdogSeconds)

                TimedOut.Add(Coord);
        }
    }

    for (const FIntVector& Coord : TimedOut)
    {
        NotifyDisplayApplied(Coord);
        
    }
}

void AChunckManager::NukeClusters()
{
    const FRealtimeMeshSectionGroupKey GroupKey =
        FRealtimeMeshSectionGroupKey::Create(FRealtimeMeshLODKey(0), FName("Cluster"));

    int32 Cleared = 0;
    for (auto* Pool : { &ClusterPoolTier1, &ClusterPoolTier2, &ClusterPoolTier3 })
        for (auto& P : *Pool)
            if (P.Value)
                if (URealtimeMeshSimple* M = Cast<URealtimeMeshSimple>(P.Value->GetRealtimeMesh()))
                {
                    M->RemoveSectionGroup(GroupKey);
                    ++Cleared;
                }

    // Sans ca, un Apply ulterieur ferait un Update sur un groupe supprime.
    ClusterHasGroupTier1.Empty();
    ClusterHasGroupTier2.Empty();
    ClusterHasGroupTier3.Empty();
}

FIntVector AChunckManager::WorldToVoxelGlobal(FVector World) const
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_WorldToVoxelGlobal);

    return FIntVector(FMath::FloorToInt(World.X / VoxelSize),
        FMath::FloorToInt(World.Y / VoxelSize),
        FMath::FloorToInt(World.Z / VoxelSize));
}

FIntVector AChunckManager::VoxelGlobalToChunk(FIntVector VoxelLocation) const
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_VoxelGlobalToChunk);

    return FIntVector(FloorDivInt(VoxelLocation.X, ChunkSize),
        FloorDivInt(VoxelLocation.Y, ChunkSize),
        FloorDivInt(VoxelLocation.Z, ChunkSize));
}


int32 AChunckManager::VoxelGlobalToLocalIndex0(FIntVector G, FIntVector CC) const
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_VoxelGlobalToLocalIndex0);

    int32 lx = G.X - CC.X * ChunkSize;
    int32 ly = G.Y - CC.Y * ChunkSize;
    int32 lz = G.Z - CC.Z * ChunkSize;

    if (lx < 0 || lx >= ChunkSize || ly < 0  || ly >= ChunkSize || lz < 0 || lz >= ChunkSize)
    {
        UE_LOG(LogTemp, Error, TEXT("AChunckManager::VoxelGlobalToLocalIndex0 --> lx >= 0 && lx < ChunkSize || ly >= 0 && ly < ChunkSize || lz >= 0 && lz < ChunkSize"));
    }

    return lx + ly * ChunkSize + lz * ChunkSize * ChunkSize;
}


bool AChunckManager::SetVoxelAtNoLock(const FIntVector& VoxelGlobal,
    const FVoxelDataStructure& NewValue,
    FIntVector& OutChunkCoord,
    int32& OutChunkLOD)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_SetVoxelAtNoLock);

    OutChunkCoord = VoxelGlobalToChunk(VoxelGlobal);
    OutChunkLOD = INDEX_NONE;
    const FIntVector CC = OutChunkCoord;
    FChunckDataStructure* D = VoxelWorld->Chuncks.Find(CC);
    if (!D || D->Voxels.Num() == 0) return false;
    if (NewValue.Material.Id == 0) D->bIsAllSolid = false;

    const int32 LOD = D->LOD;

    if (!IsValid(VoxelWorld)) return false;

    const int32      Idx0 = VoxelGlobalToLocalIndex0(VoxelGlobal, CC);

    // --- 1) Couche d'edition : la verite persistante ---------------------

    const float Height = TerrainGenerator.ComputeHeight((float)VoxelGlobal.X, (float)VoxelGlobal.Y);
    const FTerrainColumnGeology Geology = TerrainGenerator.ComputeColumnGeology((float)VoxelGlobal.X, (float)VoxelGlobal.Y);
    uint8 BaseId = TerrainGenerator.MaterialIdAt(Geology, Height, VoxelGlobal.X, VoxelGlobal.Y, VoxelGlobal.Z, LOD);
    if (SettlementPlan.IsValid())
    {
        // La valeur generee inclut les batiments : sinon une edition dans un mur serait comparee au terrain nu
        // (gardee ou supprimee a tort, et le mur reapparait ou disparait au rechargement).
        uint8 BuildingMat = 0;
        if (SettlementPlan->MaterialAt(VoxelGlobal, 0, BuildingMat))
        {
            BaseId = BuildingMat;
        }
    }
    if (NewValue.Material.Id == BaseId)
    {
        // Retour a l'etat d'origine : on SUPPRIME l'exception au lieu d'en
        // stocker une. C'est ce qui empeche la couche de gonfler a l'infini
        // quand un joueur creuse puis rebouche.
        if (FChunkEditLayer* Layer = VoxelWorld->EditLayers.Find(CC))
        {
            Layer->Edits.Remove(Idx0);
            ++Layer->Revision;
            // Les pinceaux ne sont plus dans les calques (ils vivent dans BrushIndex) : un calque
            // sans edition ponctuelle ne porte plus rien. Le test BrushOps reste par prudence.
            if (Layer->Edits.Num() == 0 && Layer->BrushOps.Num() == 0)
            {
                VoxelWorld->EditLayers.Remove(CC);
            }
        }
    }
    else
    {
        FChunkEditLayer& Layer = VoxelWorld->EditLayers.FindOrAdd(CC);
        Layer.Edits.Add(Idx0, NewValue);   // Add ecrase si la cle existe deja FAUDRA AJOUTER DES MODIFICATIONS AUX EXTREMITES DES SPEHERES/RAYONS POUR PASSER LE SABLE EN VERRE...
        ++Layer.Revision;
    }

    // --- 2) Chunk charge : retour immediat a l'ecran ---------------------
    
    const int32 SubSize = ChunkSize >> LOD;
    if (D->Voxels.Num() != SubSize * SubSize * SubSize) return false;

    const int32 lx = VoxelGlobal.X - CC.X * ChunkSize;
    const int32 ly = VoxelGlobal.Y - CC.Y * ChunkSize;
    const int32 lz = VoxelGlobal.Z - CC.Z * ChunkSize;

    // A LOD2, seuls les voxels d'indice multiple de 4 existent dans le tableau.
    // Les autres n'ont AUCUNE representation a ce LOD : l'edition est stockee,
    // elle apparaitra quand le chunk repassera a une resolution assez fine.
    const int32 Step = 1 << LOD;
    if ((lx % Step) != 0 || (ly % Step) != 0 || (lz % Step) != 0) return false;

    const int32 Index = (lx >> LOD)
        + (ly >> LOD) * SubSize
        + (lz >> LOD) * SubSize * SubSize;
    if (!D->Voxels.IsValidIndex(Index)) return false;

    if (D->Voxels[Index].Material.Id == NewValue.Material.Id) return false;  // deja bon

    D->Voxels.Edit()[Index] = NewValue;
    if (NewValue.Material.Id == 0)
    {
        D->bIsAllSolid = false;
    }
    OutChunkLOD = LOD;
    return true;
}

bool AChunckManager::LaunchDesiredRebuild()
{
    if (!IsValid(VoxelWorld) || !DesiredBuilder.IsValid() || !DesiredResultQueue.IsValid()) return false;

    FDesiredRequest Req;
    for (const TPair<APawn*, FIntVector>& Src : LastPlayerChunks)
    {
        if (!IsValid(Src.Key)) continue;
        FDesiredPlayer P;
        P.Pos = Src.Key->GetActorLocation();   // lu ICI, sur le game thread
        P.Center = Src.Value;
        Req.Players.Add(P);
    }
    if (Req.Players.Num() == 0) return false;

    Req.HR = HorizontalViewDistance;
    Req.VR = VerticalViewDistance;
    Req.ChunkSize = ChunkSize;
    Req.VoxelSize = VoxelSize;
    Req.LODDistances = LODDistances;
    Req.MaxSurfaceVoxel = FMath::CeilToInt(TerrainGenerator.GetMaxPossibleHeight()) + ChunkSize;
    Req.SettlementPlan = SettlementPlan;   // AJOUT : copie du pointeur sur le game thread (compteur atomique +1)
    if (SettlementPlan.IsValid())
    {
        Req.MaxSurfaceVoxel = FMath::Max(Req.MaxSurfaceVoxel, SettlementPlan->MaxTopZ + 1);   // AJOUT : les tours depassent le relief
    }
    Req.Config = TerrainConfig;
    Req.MaxLOD = MaxLOD;
    Req.SortCenter = Req.Players[0].Center;
    Req.bClipmapBox0 = bClipmapReplaceClusters;   // boite du niveau 0 de la clipmap, tout en LOD0
    Req.ClipRadius = ClipMapRadius;
    Req.bBox0CullSolid = bClipmapLOD0CullDeepRock;
    Req.PurgeColumnRects = MoveTemp(PendingDesiredPurge);   // zones changees : colonnes a recalculer
    PendingDesiredPurge.Reset();
    if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
        if (APawn* Pawn = PC->GetPawn())
            Req.SortCenter = GetPlayerChunck(Pawn->GetActorLocation());
    {
        FScopeLock Lock(&VoxelWorld->ChunckMutex);
        Req.Edited.Reserve(VoxelWorld->EditLayers.Num());
        for (const auto& E : VoxelWorld->EditLayers) Req.Edited.Add(E.Key);
    }
    Req.BrushIndex = BrushIndex;   // instantane des pinceaux (copie-sur-ecriture : jamais modifie pendant le calcul)

    bDesiredInFlight = true;
    Async(EAsyncExecution::ThreadPool,
        [Builder = DesiredBuilder, Queue = DesiredResultQueue, Req = MoveTemp(Req)]() mutable
        {
            FDesiredResult Res;
            Builder->Compute(Req, Res);
            Queue->Enqueue(MoveTemp(Res));
        });

    return true;
}

// GAME THREAD. Au plus un resultat en vol.
void AChunckManager::ProcessDesiredResults()
{
    if (!DesiredResultQueue.IsValid()) return;

    FDesiredResult Res;
    if (!DesiredResultQueue->Dequeue(Res)) return;
    bDesiredInFlight = false;
    if (!Res.bValid) return;

    // Colonnes calculees avec une config PERIMEE (zones changees pendant le calcul) : on ne les garde pas.
    if (Res.ConfigKey == TerrainConfig.Get())
    {
        for (const TPair<FIntPoint, FColumnBounds>& C : Res.NewColumns)
        {
            ColumnBoundsCache.Add(C.Key, C.Value);   // garde le mode ombre SHADOW vivant
        }
    }

    const double ApplyStart = FPlatformTime::Seconds();
    ApplyDesiredSet(Res);
    const double ApplyMs = (FPlatformTime::Seconds() - ApplyStart) * 1000.0;

    const double Now = FPlatformTime::Seconds();
    if (Now - LastDesiredLogTime > 5.0)
    {
        LastDesiredLogTime = Now;
        UE_LOG(LogTemp, Display,
            TEXT("DESIRED | gardes=%d | air retires=%d | roche retiree=%d | grottes gardees=%d (preuves %d) | colonnes nouvelles=%d (cache=%d) | calcul worker %.1f ms | application GT %.1f ms"),
            Res.Desired.Num(), Res.CulledAir, Res.CulledSolid, Res.KeptCave, Res.CaveTests, Res.NewColumns.Num(), Res.ColumnCacheSize, Res.ComputeMs, ApplyMs);
        UE_LOG(LogTemp, Display, TEXT("SHADOW | plein predit=%lld | erreurs LOD0=%lld LOD1=%lld LOD2=%lld LOD3=%lld"),
            ShadowPredicted, ShadowMiss[0], ShadowMiss[1], ShadowMiss[2], ShadowMiss[3]);
    }
}

// GAME THREAD. Memes regles que l'ancien BuildStreamingQueues, sans copier les 150 000 chunks existants.
void AChunckManager::ApplyDesiredSet(const FDesiredResult& Res)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_ApplyDesiredSet);
    if (!IsValid(VoxelWorld)) return;

    TArray<FIntVector> NoLongerDesired;
    {
        FScopeLock Lock(&VoxelWorld->ChunckMutex);

        // 1) Desire : deja trie par distance -> spawn dans l'ordre.
        for (const FIntVector& Coord : Res.SortedCoords)
        {
            const int32 WantLOD = Res.Desired.FindChecked(Coord);
            if (const FChunckDataStructure* D = VoxelWorld->Chuncks.Find(Coord))
            {
                if (D->LOD != WantLOD && !PendingTransitionSet.Contains(Coord))
                {
                    PendingTransitionQueue.Enqueue(Coord);
                    PendingTransitionSet.Add(Coord);
                }
            }
            else if (!PendingSpawnSet.Contains(Coord))
            {
                PendingSpawnQueue.Enqueue(Coord);
                PendingSpawnSet.Add(Coord);
            }
            PendingUnloadSet.Remove(Coord);   // redevenu desire -> annule un unload en attente
        }

        // 2) Existant - desire.
        for (const TPair<FIntVector, FChunckDataStructure>& P : VoxelWorld->Chuncks)
        {
            if (!Res.Desired.Contains(P.Key)) NoLongerDesired.Add(P.Key);
        }
    }

    for (const FIntVector& Coord : NoLongerDesired)
    {
        if (!PendingUnloadSet.Contains(Coord))
        {
            PendingUnloadQueue.Enqueue(Coord);
            PendingUnloadSet.Add(Coord);
        }
        PendingSpawnSet.Remove(Coord);
    }
}

void AChunckManager::SetVoxelAt(const FIntVector& VoxelGlobal, const FVoxelDataStructure& NewValue)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_SetVoxelAt);

    if (!IsValid(VoxelWorld)) return;

    FIntVector CC;
    int32      LOD = INDEX_NONE;
    bool       bTouched = false;
    bool       bLayerSetChanged = false;

    {
        FScopeLock Lock(&VoxelWorld->ChunckMutex);
        const int32 LayersBefore = VoxelWorld->EditLayers.Num();
        bTouched = SetVoxelAtNoLock(VoxelGlobal, NewValue, CC, LOD);
        bLayerSetChanged = (VoxelWorld->EditLayers.Num() != LayersBefore);
    }   // <-- verrou relache AVANT le dispatch : RegisterDirtyChunk le reprendrait.

    // Un chunk vient de gagner (ou de perdre) son calque : ses 6 voisins changent de statut pour le
    // retrait de la roche profonde (creuser jusqu'au bord d'un chunk expose le chunk d'a cote).
    if (bLayerSetChanged && bClipmapReplaceClusters && bClipmapLOD0CullDeepRock)
    {
        bDesiredRequested = true;
    }

    if (bTouched)
    {
        TMap<FIntVector, int32> Touched;
        Touched.Add(CC, LOD);
        //NathanDebug(TEXT("Chunk touché par setVoxel : X : %d, Y : %d, Z : %d au LOD %d"), CC.X, CC.Y, CC.Z, LOD);
        DispatchChunkRebuilds(Touched);
    }
}

void AChunckManager::DispatchChunkRebuilds(const TMap<FIntVector, int32>& TouchedChunks)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_DispatchChunkRebuilds);

    if (!IsValid(VoxelWorld) || TouchedChunks.Num() == 0) return;

    // Le mesher lit une coque de padding d'un voxel chez ses 6 voisins.
    // Modifier une face invalide donc aussi le mesh du voisin de ce cote.
    //static const FIntVector Dirs[6] =
    //{ {-1,0,0},{1,0,0},{0,-1,0},{0,1,0},{0,0,-1},{0,0,1} };

    TMap<FIntVector, int32> ToRebuild = TouchedChunks;

    {
        FScopeLock Lock(&VoxelWorld->ChunckMutex);
        for (const TPair<FIntVector, int32>& P : TouchedChunks)
        {
            //NathanDebug(TEXT("TouchedChunks : X : %d, Y : %d, Z : %d au LOD %d"), P.Key.X, P.Key.Y, P.Key.Z, P.Value);
            for (const FIntVector& Dir : Dirs)
            {
                const FIntVector NC = P.Key + Dir;
                if (ToRebuild.Contains(NC)) continue;

                // Le LOD du voisin peut differer : on le lit, on ne le suppose pas.
                if (const FChunckDataStructure* N = VoxelWorld->Chuncks.Find(NC))
                {
                    ToRebuild.Add(NC, N->LOD);
                }
            }
        }
    }

    for (const TPair<FIntVector, int32>& P : ToRebuild)
    {

        if (P.Value == 0) RegisterDirtyChunk(P.Key);
        else              RequestClusterRebuild(GetClusterCoord(P.Key, P.Value), P.Value);
    }
}

void AChunckManager::SetVoxel(int32 gx, int32 gy, int32 gz, int32 MaterialId)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_SetVoxel);

    FVoxelDataStructure V;
    V.Material.Id = (uint8)MaterialId;
    SetVoxelAt(FIntVector(gx, gy, gz), V);

}

void AChunckManager::TestCoords()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_TestCoords);

    const FIntVector Samples[] = {
        {   0,   0,   0 }, {  127, 127, 127 }, {  128, 128, 128 },
        {  -1,  -1,  -1 }, {   -5,  -5,  -5 }, { -128,-128,-128 },
        {-129,-129,-129 }, { -300, 450,-777 }
    };

    for (const FIntVector& G : Samples)
    {
        const FIntVector CC = VoxelGlobalToChunk(G);
        const int32      Idx0 = VoxelGlobalToLocalIndex0(G, CC);
        const int32 lx = G.X - CC.X * ChunkSize;
        const int32 ly = G.Y - CC.Y * ChunkSize;
        const int32 lz = G.Z - CC.Z * ChunkSize;

    }
}

bool AChunckManager::ApplyBrushOp(TArray<FVoxelDataStructure>& Voxels,
    FIntVector ChunkCoord, int32 LOD, int32 ChunkSize,
    const FVoxelBrushOp& Op)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_ApplyBrushOp);

    if (Op.Type == EVoxelBrushType::Patch)
    {
        return ApplyPatchOp(Voxels, ChunkCoord, LOD, ChunkSize, Op);   // [Effondrement] voir ChunckManagerCollapse.cpp
    }
    bool bModified = false;
    int32 Step = 1 << LOD; 
    int32 SubSize = ChunkSize >> LOD;
    if (Voxels.Num() != (SubSize * SubSize * SubSize))
    {
        return false;
    }
    int32 OriginX = ChunkCoord.X * ChunkSize;
    int32 OriginY = ChunkCoord.Y * ChunkSize;
    int32 OriginZ = ChunkCoord.Z * ChunkSize;
    FIntVector Center = Op.CenterVoxel;
    FIntVector BoxMin(Center.X - Op.RadiusVoxels, Center.Y - Op.RadiusVoxels, Center.Z - Op.RadiusVoxels);
    FIntVector BoxMax(Center.X + Op.RadiusVoxels, Center.Y + Op.RadiusVoxels, Center.Z + Op.RadiusVoxels);
    int32 IxMin = FMath::Max(BoxMin.X - OriginX, 0) >> LOD;
    int32 IxMax = FMath::Min(BoxMax.X - OriginX, ChunkSize - 1) >> LOD;
    int32 IyMin = FMath::Max(BoxMin.Y - OriginY, 0) >> LOD;
    int32 IyMax = FMath::Min(BoxMax.Y - OriginY, ChunkSize - 1) >> LOD;
    int32 IzMin = FMath::Max(BoxMin.Z - OriginZ, 0) >> LOD;
    int32 IzMax = FMath::Min(BoxMax.Z - OriginZ, ChunkSize - 1) >> LOD;
    if (IxMin > IxMax || IyMin > IyMax || IzMin > IzMax)
    {
        return false;
    }

    for (int32 z = IzMin; z <= IzMax; ++z)
    {
        for (int32 y = IyMin; y <= IyMax; ++y)
        {
            for (int32 x = IxMin; x <= IxMax; ++x)
            {
                int64 wx = OriginX + (x << LOD);
                int64 wy = OriginY + (y << LOD);
                int64 wz = OriginZ + (z << LOD);
                int64 dx = wx - Center.X;
                int64 dy = wy - Center.Y;
                int64 dz = wz - Center.Z;
                if (dx * dx + dy * dy + dz * dz > int64(Op.RadiusVoxels) * int64(Op.RadiusVoxels))
                {
                    continue;
                }
                int32 Index = x + y * SubSize + z * SubSize * SubSize;
                if (!Voxels.IsValidIndex(Index)) continue;
                if (Voxels[Index].Material.Id == Op.MaterialId)
                {
                    continue;
                }
                Voxels[Index].Material.Id = Op.MaterialId;
                bModified = true;
            }
        }
    }
    return bModified;

}

void AChunckManager::TelemetryStamp(const FIntVector& Coord,
    double FChunkJobTelemetry::* Field,
    double Value)
{
    if (!bJobTelemetry) return;
    FScopeLock Lock(&TelemetryMutex);

    // Garde-fou : sans purge, la map gonfle indéfiniment en 40x10.
    if (JobTelemetryMap.Num() > 50000)
    {
        UE_LOG(LogTemp, Error, TEXT("TELEMETRY : purge (%d entrees)"), JobTelemetryMap.Num());
        JobTelemetryMap.Empty();
    }

    JobTelemetryMap.FindOrAdd(Coord).*Field = Value;
}

void AChunckManager::TelemetryReportAndClear(const FIntVector& Coord, int32 LOD)
{
    FChunkJobTelemetry T;
    {
        FScopeLock Lock(&TelemetryMutex);
        const FChunkJobTelemetry* Found = JobTelemetryMap.Find(Coord);
        if (!Found) return;
        T = *Found;
        JobTelemetryMap.Remove(Coord);   // entree consommee : pas de fuite
    }

    // Chaine incomplete (chunk arrive par un chemin non instrumente) : rien a dire.
    if (T.TEnqueue <= 0.0 || T.TApplied <= 0.0) return;

    const double Total = T.TApplied - T.TEnqueue;

    // Seuil : seuls les cas pathologiques nous interessent. Loguer chaque chunk
    // saturerait l'I/O et fausserait la mesure elle-meme.
    if (Total < TelemetryAlertThresholdSeconds) return;
    /*
    UE_LOG(LogTemp, Warning,
        TEXT("CHUNK (%d,%d,%d) : file=%.0fms gen=%.0fms attente-mesh=%.0fms mesh=%.0fms apply=%.0fms | TOTAL=%.0fms"),
        Coord.X, Coord.Y, Coord.Z,
        (T.TDequeue - T.TEnqueue) * 1000.0,
        (T.TGenerated - T.TDequeue) * 1000.0,
        (T.TMeshDispatched - T.TGenerated) * 1000.0,
        (T.TMeshed - T.TMeshDispatched) * 1000.0,
        (T.TApplied - T.TMeshed) * 1000.0,
        Total * 1000.0)
        */
}

// Retire les arbres dont le tronc tombe dans l'emprise d'un batiment (marge d'1 m : pas de branches dans les murs).
// Positions en cm (unites monde), comme les rend FTreeScatterer::EnumerateInBounds.
static void RemoveTreesInBuildings(const TSharedPtr<const FSettlementPlan, ESPMode::ThreadSafe>& Plan, float VoxelSizeCm, TArray<FVector>& Positions)
{
    if (!Plan.IsValid() || Plan->Buildings.Num() == 0 || VoxelSizeCm <= 0.f)
    {
        return;
    }
    const int32 MarginVox = FMath::Max(1, FMath::CeilToInt(100.f / VoxelSizeCm));
    Positions.RemoveAll([&Plan, VoxelSizeCm, MarginVox](const FVector& Pos)
    {
        const int32 VX = FMath::FloorToInt(Pos.X / VoxelSizeCm);
        const int32 VY = FMath::FloorToInt(Pos.Y / VoxelSizeCm);
        // Ni au milieu d'une rue ou d'une place (option D, phase 3) : le tronc seul suffit, sans marge.
        return !Plan->IsFootprintFree(FIntPoint(VX, VY), FIntPoint(1, 1), MarginVox) || Plan->StreetCellAt(VX, VY) != 0;
    });
}

void AChunckManager::MeshTrees(float Radius)
{
    UWorld* World = GetWorld();
    if (!World) return;

    APlayerController* PC = World->GetFirstPlayerController();
    APawn* Pawn = PC ? PC->GetPawn() : nullptr;
    if (!IsValid(Pawn))
    {
        UE_LOG(LogTemp, Error, TEXT("TreeDebugScatter : pas de pawn"));
        return;
    }
    TObjectPtr<UInstancedStaticMeshComponent> TreeISM;

    if (!TreeISM)
    {
        TreeISM = NewObject<UInstancedStaticMeshComponent>(this);
        TreeISM->SetMobility(EComponentMobility::Movable);
        TreeISM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        TreeISM->SetStaticMesh(TreeMesh);
        TreeISM->RegisterComponent();
        TreeISM->AttachToComponent(RootComponent, FAttachmentTransformRules::KeepRelativeTransform);
    }
    TreeISM->ClearInstances();

    const FVector P = Pawn->GetActorLocation();

    FTreeScatterParams SParams;
    SParams.WorldSeed = TreeWorldSeed;
    SParams.CellSize = TreeCellSize;
    SParams.JitterRatio = TreeJitterRatio;
    SParams.MinDensity = TreeMinDensity;
    SParams.ForestWaveLength = TreeForestWeveLength;
    SParams.GlobalDensityScale = TreeGlobalDensityScale;
    SParams.VoxelSize = VoxelSize;


    FTreeScatterer Scatterer;
    Scatterer.SetParams(SParams);

    const float R = FMath::Max(1.0f, Radius) * 100.0f;   // m -> unites

    const FBox Bounds(FVector(P.X - R, P.Y - R, 0.0),
        FVector(P.X + R, P.Y + R, 0.0));
        
    TArray<FVector> Positions;
    Scatterer.EnumerateInBounds(Bounds, Positions, TerrainGenerator);
    RemoveTreesInBuildings(SettlementPlan, VoxelSize, Positions);   // pas de chene au milieu d'un salon

    const FTransform CompToWorld = TreeISM->GetComponentTransform();
    TArray<FTransform> Transforms;

    Transforms.Reserve(Positions.Num());
    const uint32 Seed = (uint32)TreeWorldSeed;
    for (const FVector& Pos : Positions)
    {
        const int32 cx = FMath::FloorToInt(Pos.X / TreeCellSize);
        const int32 cy = FMath::FloorToInt(Pos.Y / TreeCellSize);

        const uint32 H4 = HashMix(HashMix(HashMix(HashCell2D(cx, cy, Seed))));
        const uint32 H5 = HashMix(H4);

        const float Scale = HashToRange(H4, TreeScaleMin, TreeScaleMax);
        const float Yaw = HashToFloat01(H5) * 360.0f;

        const FTransform WorldTransform(FRotator(0.0f, Yaw, 0.0f), Pos, FVector(Scale));
        Transforms.Add(WorldTransform.GetRelativeTransform(CompToWorld));
    }

    if (Transforms.Num() > 0)
    {
        TreeISM->AddInstances(Transforms, /*bReturnIndices*/ false,
            /*bWorldSpace*/ false, /*bUpdateNavigation*/ false);
    }

    //UE_LOG(LogTemp, Warning, TEXT("MESH TREES R=%.0fm | %d arbres | mesh=%s"), Radius, Transforms.Num(), *TreeMesh->GetName());
}
void AChunckManager::TreeDebugScatter(float RadiusMeters)
{
    UWorld* World = GetWorld();
    if (!World) return;

    APlayerController* PC = World->GetFirstPlayerController();
    APawn* Pawn = PC ? PC->GetPawn() : nullptr;
    if (!IsValid(Pawn))
    {
        UE_LOG(LogTemp, Error, TEXT("TreeDebugScatter : pas de pawn"));
        return;
    }

    const FVector P = Pawn->GetActorLocation();
    const float   R = FMath::Max(1.0f, RadiusMeters) * 100.0f;   // m -> unites

    FTreeScatterParams SParams;
    SParams.WorldSeed = TreeWorldSeed;
    SParams.CellSize = TreeCellSize;
    SParams.JitterRatio = TreeJitterRatio;
    SParams.MinDensity = TreeMinDensity;
    SParams.ForestWaveLength = TreeForestWeveLength;
    SParams.GlobalDensityScale = TreeGlobalDensityScale;
    SParams.VoxelSize = VoxelSize;


    FTreeScatterer Scatterer;
    Scatterer.SetParams(SParams);

    const FBox Bounds(FVector(P.X - R, P.Y - R, 0.0),
        FVector(P.X + R, P.Y + R, 0.0));

    TArray<FVector> Positions;
    Scatterer.EnumerateInBounds(Bounds, Positions, TerrainGenerator);
    RemoveTreesInBuildings(SettlementPlan, VoxelSize, Positions);   // pas de chene au milieu d'un salon

    // ETAPE 2 : Z fixe, a hauteur du joueur. Rien a voir avec le sol :
    // c'est la repartition XY qu'on valide ici, rien d'autre.
    const double DebugZ = P.Z;

    // Cercle de reference : montre l'emprise reelle du carre demande.
    DrawDebugCircle(World, FVector(P.X, P.Y, P.Z), R, 64,
        FColor::Yellow, false, 30.0f, 0, 10.0f,
        FVector(1, 0, 0), FVector(0, 1, 0), false);

    for (const FVector& Pos : Positions)
    {
        DrawDebugSphere(World, FVector(Pos.X, Pos.Y, Pos.Z),
            100.0f, 8, FColor::Green, false, 30.0f, 0, 5.0f);
    }

    const int32 CellsPerAxis = FMath::FloorToInt((2.0f * R) / TreeCellSize) + 1;
    const int32 CellsTotal = CellsPerAxis * CellsPerAxis;
    UE_LOG(LogTemp, Warning,TEXT("TREE SCATTER R=%.0fm | cell=%.0f jitter=%.2f wave=%.0f scale=%.2f | %d/%d retenus (%.0f%%) | joueur (%.0f, %.0f) densite ici=%.2f"),
        RadiusMeters, TreeCellSize, TreeJitterRatio,
        TreeForestWeveLength, TreeGlobalDensityScale,
        Positions.Num(), CellsTotal,
        CellsTotal > 0 ? 100.0f * Positions.Num() / CellsTotal : 0.0f,
        P.X, P.Y,
        Scatterer.ComputeForestDensity((float)P.X, (float)P.Y));
}

void AChunckManager::MeasureCaveSlope(int32 Samples)
{
    FRandomStream Rng(12345);
    float MaxAxisDelta = 0.0f;

    for (int32 i = 0; i < FMath::Max(1, Samples); ++i)
    {
        const float X = Rng.FRandRange(-500000.f, 500000.f);
        const float Y = Rng.FRandRange(-500000.f, 500000.f);
        const float Z = Rng.FRandRange(-5000.f, 5000.f);

        const float N0 = TerrainGenerator.CaveNoiseAt(X, Y, Z);
        MaxAxisDelta = FMath::Max(MaxAxisDelta, FMath::Abs(TerrainGenerator.CaveNoiseAt(X + 1.f, Y, Z) - N0));
        MaxAxisDelta = FMath::Max(MaxAxisDelta, FMath::Abs(TerrainGenerator.CaveNoiseAt(X, Y + 1.f, Z) - N0));
        MaxAxisDelta = FMath::Max(MaxAxisDelta, FMath::Abs(TerrainGenerator.CaveNoiseAt(X, Y, Z + 1.f) - N0));
    }

    const float Suggested = 2.0f * FMath::Sqrt(3.0f) * MaxAxisDelta;
    UE_LOG(LogTemp, Display,
        TEXT("CAVE SLOPE | %d echantillons | variation max par voxel et par axe=%.6f | CaveLipschitz suggere=%.6f"),
        Samples, MaxAxisDelta, Suggested);
}



void AChunckManager::PopulateChunkTree(FIntVector Coord)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_PopulateChunkTree);

    UWorld* World = GetWorld();
    if (!World) return;

    APlayerController* PC = World->GetFirstPlayerController();
    APawn* Pawn = PC ? PC->GetPawn() : nullptr;
    if (!IsValid(Pawn))
    {
        UE_LOG(LogTemp, Error, TEXT("TreeDebugScatter : pas de pawn"));
        return;
    }
    
    UInstancedStaticMeshComponent* TreeISM = nullptr;

    if (TObjectPtr<UInstancedStaticMeshComponent>* Found = TreeISMPerChunk.Find(Coord))
    {
        TreeISM = Found->Get();
    }
    if (!TreeISM)
    {
        TreeISM = NewObject<UInstancedStaticMeshComponent>(this);
        if (!TreeISM)
        {
            UE_LOG(LogTemp, Error, TEXT("TreeDebugScatter : pas de pawn"));

        }
        TreeISM->SetMobility(EComponentMobility::Movable);
        TreeISM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        TreeISM->SetStaticMesh(TreeMesh);
        TreeISM->RegisterComponent();
        TreeISM->AttachToComponent(RootComponent, FAttachmentTransformRules::KeepRelativeTransform);

        TreeISMPerChunk.Add(Coord, TreeISM);
    }
    TreeISM->ClearInstances();

    const FVector P = Pawn->GetActorLocation();

    FTreeScatterParams SParams;
    SParams.WorldSeed = TreeWorldSeed;
    SParams.CellSize = TreeCellSize;
    SParams.JitterRatio = TreeJitterRatio;
    SParams.MinDensity = TreeMinDensity;
    SParams.ForestWaveLength = TreeForestWeveLength;
    SParams.GlobalDensityScale = TreeGlobalDensityScale;
    SParams.VoxelSize = VoxelSize;


    FTreeScatterer Scatterer;
    Scatterer.SetParams(SParams);
    
    const float R = FMath::Max(1.0f, 12.5) * 100.0f;   // m -> unites

    const FBox Bounds(FVector(P.X - R, P.Y - R, 0.0),
        FVector(P.X + R, P.Y + R, 0.0));

    TArray<FVector> Positions;
    Scatterer.EnumerateInBounds(Bounds, Positions, TerrainGenerator);
    RemoveTreesInBuildings(SettlementPlan, VoxelSize, Positions);   // pas de chene au milieu d'un salon

    const FTransform CompToWorld = TreeISM->GetComponentTransform();
    TArray<FTransform> Transforms;

    Transforms.Reserve(Positions.Num());
    const uint32 Seed = (uint32)TreeWorldSeed;
    for (const FVector& Pos : Positions)
    {
        const int32 cx = FMath::FloorToInt(Pos.X / TreeCellSize);
        const int32 cy = FMath::FloorToInt(Pos.Y / TreeCellSize);

        const uint32 H4 = HashMix(HashMix(HashMix(HashCell2D(cx, cy, Seed))));
        const uint32 H5 = HashMix(H4);

        const float Scale = HashToRange(H4, TreeScaleMin, TreeScaleMax);
        const float Yaw = HashToFloat01(H5) * 360.0f;

        const FTransform WorldTransform(FRotator(0.0f, Yaw, 0.0f), Pos, FVector(Scale));
        Transforms.Add(WorldTransform.GetRelativeTransform(CompToWorld));
    }

    if (Transforms.Num() > 0)
    {
        if (!ClusterPoolTreeTier0.Find(Coord))
        {
        }
        else
        {
            ClusterPoolTreeTier0.Add(Coord, TreeISM);
            UE_LOG(LogTemp, Warning, TEXT("Entrées dans clusterPoolTreeTier0 : %d"), ClusterPoolTreeTier0.Num());
        }
        TreeISM->AddInstances(Transforms, /*bReturnIndices*/ false,
            /*bWorldSpace*/ false, /*bUpdateNavigation*/ false);
    }
}

void AChunckManager::GotoPeak()
{
    APlayerController* PC = GetWorld()->GetFirstPlayerController();
    if (!PC)   // CORRIGE : etait "if (PC)" -> sortait toujours, et plantait sans PC
    {
        UE_LOG(LogTemp, Warning, TEXT("AChunckManager::GotoPeak() --> !GetWorld()->GetFirstPlayerController()"));
        return;
    }
    APawn* Pawn = PC->GetPawn();
    if (!Pawn) return;
    SafeSpawnedPawns.Add(Pawn);   // deja place a la main : le placement automatique ne le ramenera pas

    const FVector Target(60137.0 * VoxelSize, 34293.0 * VoxelSize,
        (TerrainGenerator.ComputeHeight(60137.f, 34293.f) + 200.f) * VoxelSize);
    Pawn->SetActorLocation(Target, false, nullptr, ETeleportType::TeleportPhysics);
    NotifyPawnTeleported();
    UE_LOG(LogTemp, Warning, TEXT("GOTOPEAK : H=%.0f vx"), TerrainGenerator.ComputeHeight(60137.f, 34293.f));
}

bool AChunckManager::IsSolidWorld(const FIntVector& VoxelGlobal, uint8& OutMaterialId)
{
    // Meme verite que la generation : generateur, puis pinceaux (Seq croissant, le dernier gagne),
    // puis editions ponctuelles. Ne depend JAMAIS de ce qui est charge (chunk absent != air).
    // Une colonne d'un seul voxel : exactement le code du sol analytique, donc aucune divergence possible.
    FVoxelColumnMaterials Mats;
    ComputeColumnMaterials(VoxelGlobal.X, VoxelGlobal.Y, VoxelGlobal.Z, VoxelGlobal.Z, Mats, nullptr);
    OutMaterialId = (Mats.Num() > 0) ? Mats[0] : 0;   // villes comprises (ComputeColumnMaterials, etape 1b)
    return OutMaterialId != 0;
}

float AChunckManager::GetProceduralGroundZ(const FVector& Position)
{
    int32 GX = FMath::FloorToInt(Position.X / VoxelSize);
    int32 GY = FMath::FloorToInt(Position.Y / VoxelSize);
    float H = TerrainGenerator.ComputeHeight((float)GX, (float)GY);
    return FMath::CeilToFloat(H) * VoxelSize;
}

bool AChunckManager::VoxelRaycast(const FVector& OriginCm, const FVector& DirIn, float RangeCm, FVoxelRayHit& OutHit)
{
    const FVector Dir = DirIn.GetSafeNormal();
    if (Dir.IsNearlyZero() || RangeCm <= 0.f)
    {
        OutHit.ExitReason = EVoxelRayHitExit::OutOfRange;
        return false;
    }
    const float InvVoxel = 1.0f / (float)VoxelSize;
    const FVector O = OriginCm * InvVoxel;
    const float   MaxT = RangeCm * InvVoxel;

    int32 X = FMath::FloorToInt(O.X);
    int32 Y = FMath::FloorToInt(O.Y);
    int32 Z = FMath::FloorToInt(O.Z);

    const int32 StepX = (Dir.X >= 0.f) ? 1 : -1;
    const int32 StepY = (Dir.Y >= 0.f) ? 1 : -1;
    const int32 StepZ = (Dir.Z >= 0.f) ? 1 : -1;


    const float BIG = TNumericLimits<float>::Max();
    float tDeltaX, tDeltaY, tDeltaZ;
    float tMaxX, tMaxY, tMaxZ;

    auto InitAxis = [](float DirComp, float OComp, int32 Cell,
        float& OutDelta, float& OutMax)
        {
            if (FMath::Abs(DirComp) < 1e-8f)
            {
                // Direction parallele a cet axe : aucune frontiere ne sera jamais
                // franchie. On met l'infini pratique, jamais retenu comme minimum.
                OutDelta = TNumericLimits<float>::Max();
                OutMax = TNumericLimits<float>::Max();
                return;
            }
            OutDelta = FMath::Abs(1.0f / DirComp);
            // Frontiere visee : Cell+1 si on monte, Cell si on descend.
            const float Boundary = (DirComp > 0.f) ? (float)(Cell + 1) : (float)Cell;
            OutMax = (Boundary - OComp) / DirComp;   // toujours >= 0, les signes s'annulent
        };

    InitAxis(Dir.X, O.X, X, tDeltaX, tMaxX);
    InitAxis(Dir.Y, O.Y, Y, tDeltaY, tMaxY);
    InitAxis(Dir.Z, O.Z, Z, tDeltaZ, tMaxZ);

    // --- Voxel de depart : le rayon nait-il dans la roche ? -----------------
    uint8 MatId = 0;
    if (IsSolidWorld(FIntVector(X, Y, Z), MatId))
    {
        OutHit.bHit = true;
        OutHit.VoxelCoord = FIntVector(X, Y, Z);
        OutHit.ImpactPointCm = OriginCm;
        OutHit.Normal = -Dir;          // pas d'axe franchi : normale de secours
        OutHit.DistanceCm = 0.f;
        OutHit.MaterialId = MatId;
        OutHit.ResolvedLOD = 0;
        OutHit.StepsTaken = 0;
        OutHit.ExitReason = EVoxelRayHitExit::StartedInsideSolid;
        return true;
    }

    // --- Marche -------------------------------------------------------------
    const int32 NeededSteps = FMath::CeilToInt(MaxT * 1.7320508f) + 8;
    const int32 MaxSteps = FMath::Min(NeededSteps, AbsoluteStepCeiling);
    int32 Axis = -1;          // 0=X, 1=Y, 2=Z : dernier axe franchi
    float t = 0.f;

    for (int32 Step = 1; Step <= MaxSteps; ++Step)
    {
        // Le plus petit des trois tMax designe la frontiere la plus proche.
        if (tMaxX < tMaxY)
        {
            if (tMaxX < tMaxZ) { X += StepX; t = tMaxX; tMaxX += tDeltaX; Axis = 0; }
            else { Z += StepZ; t = tMaxZ; tMaxZ += tDeltaZ; Axis = 2; }
        }
        else
        {
            if (tMaxY < tMaxZ) { Y += StepY; t = tMaxY; tMaxY += tDeltaY; Axis = 1; }
            else { Z += StepZ; t = tMaxZ; tMaxZ += tDeltaZ; Axis = 2; }
        }

        if (t > MaxT)
        {
            OutHit.StepsTaken = Step;
            OutHit.ExitReason = EVoxelRayHitExit::OutOfRange;
            return false;
        }

        MatId = 0;
        if (IsSolidWorld(FIntVector(X, Y, Z), MatId))
        {
            OutHit.bHit = true;
            OutHit.VoxelCoord = FIntVector(X, Y, Z);
            OutHit.DistanceCm = t * VoxelSize;
            OutHit.ImpactPointCm = OriginCm + Dir * OutHit.DistanceCm;

            // La normale est l'oppose du sens de parcours sur l'axe franchi.
            OutHit.Normal = (Axis == 0) ? FVector(-StepX, 0, 0)
                : (Axis == 1) ? FVector(0, -StepY, 0)
                : FVector(0, 0, -StepZ);

            OutHit.MaterialId = MatId;
            OutHit.ResolvedLOD = 0;
            OutHit.StepsTaken = Step;
            OutHit.ExitReason = EVoxelRayHitExit::Hit;
            return true;
        }
    }

    OutHit.StepsTaken = MaxSteps;
    OutHit.ExitReason = EVoxelRayHitExit::StepBudgetExhausted;
    return false;
}

FColumnBounds AChunckManager::GetColumnBounds(const FIntPoint& ColumnPoint)
{
    if (FColumnBounds* Found = ColumnBoundsCache.Find(ColumnPoint)) return *Found;
    const FColumnBounds Bounds = ComputeColumnBounds(TerrainGenerator, ColumnPoint, ChunkSize);
    ColumnBoundsCache.Add(ColumnPoint, Bounds);
    return Bounds;
}


// Preuve qu'un cluster ne peut emettre aucune face, a partir des drapeaux de chunks.
// Doit etre appelee SOUS ChunckMutex (suffixe NoLock).
bool AChunckManager::AreClusterChunksAllSolidNoLock(const FIntVector& ChunkOrigin, int32 NbChunk, int32 LOD) const
{
    bool bAnyIncluded = false;
    for (int32 dz = -1; dz <= 1; ++dz)
        for (int32 cy = -1; cy <= NbChunk; ++cy)
            for (int32 cx = -1; cx <= NbChunk; ++cx)
            {
                const bool bInFootprint = (dz == 0 && cx >= 0 && cx < NbChunk && cy >= 0 && cy < NbChunk);
                const FIntVector CC(ChunkOrigin.X + cx, ChunkOrigin.Y + cy, ChunkOrigin.Z + dz);
                const FChunckDataStructure* D = VoxelWorld->Chuncks.Find(CC);

                if (bInFootprint)
                {
                    if (!D || D->LOD != LOD) continue;   //masque : aucune face possible contre lui
                    if (!D->bIsAllSolid) return false;
                    bAnyIncluded = true;
                }
                else
                {
                    // Anneau lu par le padding : absent ou non genere = air -> pas de preuve.
                    if (!D || !D->bIsChunckGenerated || !D->bIsAllSolid) return false;
                }
            }
    return bAnyIncluded;
}

// GAME THREAD, sous ChunckMutex. Decide, et photographie le voisinage SANS copier un seul voxel.
EClusterBuildResult AChunckManager::PrepareClusterJobNoLock(FIntVector ClusterCoord, int32 LOD, FClusterJob& OutJob)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_PrepareClusterJob);

    const int32 NbChunk = GetNbChunkForLOD(LOD);
    const FIntVector ChunkOrigin(ClusterCoord.X * NbChunk, ClusterCoord.Y * NbChunk, ClusterCoord.Z);

    // 1) Disponibilite + comptage (empreinte seule : sortie rapide si pas pret).
    int32 PresentSameLOD = 0;
    for (int32 cx = 0; cx < NbChunk; ++cx)
        for (int32 cy = 0; cy < NbChunk; ++cy)
        {
            const FChunckDataStructure* D =
                VoxelWorld->Chuncks.Find(FIntVector(ChunkOrigin.X + cx, ChunkOrigin.Y + cy, ChunkOrigin.Z));
            if (!D || D->LOD != LOD) continue;
            if (!D->bIsChunckGenerated) return EClusterBuildResult::NotReady;
            ++PresentSameLOD;
        }

    // 2) Orphelin : rien de ce tier dans l'empreinte.
    if (PresentSameLOD == 0)
    {
        ++PipeTotal.ClusterOrphan;
        return EClusterBuildResult::Orphan;
    }

    // 3) Preuve rapide (code inchange, deja valide en mode ombre).
    bool bFastSaysSolid = false;
    if (AreClusterChunksAllSolidNoLock(ChunkOrigin, NbChunk, LOD))
    {
        ++PipeTotal.ClusterSolidFast;
        if (!bVerifyFastSolid)
        {
            return EClusterBuildResult::AllSolidFast;
        }
        bFastSaysSolid = true;
    }

    // 4) Photographie du voisinage : (NbChunk+2)^2 x 3 cases, copies de POINTEURS.
    const int32 NW = NbChunk + 2;
    OutJob.ClusterCoord = ClusterCoord;
    OutJob.ChunkOrigin = ChunkOrigin;
    OutJob.LOD = LOD;
    OutJob.NbChunks = NbChunk;
    OutJob.ChunkSize = ChunkSize;
    OutJob.bFastSaysSolid = bFastSaysSolid;
    OutJob.Slots.SetNum(NW * NW * 3);

    for (int32 dz = -1; dz <= 1; ++dz)
        for (int32 cy = -1; cy <= NbChunk; ++cy)
            for (int32 cx = -1; cx <= NbChunk; ++cx)
            {
                const FChunckDataStructure* D = VoxelWorld->Chuncks.Find(
                    FIntVector(ChunkOrigin.X + cx, ChunkOrigin.Y + cy, ChunkOrigin.Z + dz));
                if (!D) continue;                                   // absent = air

                FClusterSlot& S = OutJob.Slots[(cx + 1) + (cy + 1) * NW + (dz + 1) * NW * NW];
                S.bIsPresent = true;
                S.LOD = D->LOD;

                const bool bInFootprint = (dz == 0 && cx >= 0 && cx < NbChunk && cy >= 0 && cy < NbChunk);
                if (bInFootprint && D->LOD != LOD) continue;        // masque : rien a lire
                S.Voxels = D->Voxels;                               // compteur +1, AUCUN voxel copie
            }

    return EClusterBuildResult::Ready;   // "a construire sur un worker"
}

// N'IMPORTE QUEL THREAD. Statique : le compilateur interdit tout acces au manager.
// Meme logique que l'ancien BuildClusterPaddedVolume, etapes 2 a 5.
EClusterBuildResult AChunckManager::BuildClusterVolumeFromSnapshot(const FClusterJob& Job,
    TArray<FVoxelDataStructure>& OutVolume, TArray<uint8>& OutMask, int32& OutSX, int32& OutSY, int32& OutSZ)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_BuildClusterFromSnapshot);

    const int32 LOD = Job.LOD;
    const int32 NbChunk = Job.NbChunks;
    const int32 CS = Job.ChunkSize;
    const int32 StepCluster = 1 << LOD;
    const int32 SubSize = CS >> LOD;
    const int32 NW = NbChunk + 2;

    auto SlotAt = [&](int32 cx, int32 cy, int32 dz) -> const FClusterSlot&
        {
            return Job.Slots[(cx + 1) + (cy + 1) * NW + (dz + 1) * NW * NW];
        };

    // 2) Dimensions et allocation.
    OutSX = NbChunk * SubSize;
    OutSY = NbChunk * SubSize;
    OutSZ = SubSize;
    const int32 PX = OutSX + 2, PY = OutSY + 2, PZ = OutSZ + 2;
    OutVolume.Reset();
    OutVolume.SetNumZeroed(PX * PY * PZ);
    OutMask.Reset();
    OutMask.SetNumZeroed(PX * PY * PZ);

    bool bSawAir = false;
    bool bSawSolid = false;

    // 3) Interieur : un chunk d'un autre LOD (ou absent) est MASQUE.
    for (int32 cx = 0; cx < NbChunk; ++cx)
        for (int32 cy = 0; cy < NbChunk; ++cy)
        {
            const FClusterSlot& S = SlotAt(cx, cy, 0);
            const int32 baseDX = cx * SubSize;
            const int32 baseDY = cy * SubSize;

            if (!S.bIsPresent || S.LOD != LOD)
            {
                for (int32 lz = 0; lz < SubSize; ++lz)
                    for (int32 ly = 0; ly < SubSize; ++ly)
                        for (int32 lx = 0; lx < SubSize; ++lx)
                            OutMask[(baseDX + lx + 1) + (baseDY + ly + 1) * PX + (lz + 1) * PX * PY] = 1;
                continue;
            }

            const int32 SubSizeD = CS >> S.LOD;
            for (int32 lz = 0; lz < SubSize; ++lz)
                for (int32 ly = 0; ly < SubSize; ++ly)
                    for (int32 lx = 0; lx < SubSize; ++lx)
                    {
                        const int32 vidx = ((lx * StepCluster) >> S.LOD)
                            + ((ly * StepCluster) >> S.LOD) * SubSizeD
                            + ((lz * StepCluster) >> S.LOD) * SubSizeD * SubSizeD;

                        if (!S.Voxels.IsValidIndex(vidx)) { bSawAir = true; continue; }
                        const uint8 MaterialId = S.Voxels[vidx].Material.Id;
                        if (MaterialId == 0) { bSawAir = true; continue; }

                        bSawSolid = true;
                        OutVolume[(baseDX + lx + 1) + (baseDY + ly + 1) * PX + (lz + 1) * PX * PY].Material.Id = MaterialId;
                    }
        }

    // 4) Padding : chaque voisin lu a SON LOD, depuis la photographie.
    const int32 BaseGX = Job.ChunkOrigin.X * CS;
    const int32 BaseGY = Job.ChunkOrigin.Y * CS;
    const int32 BaseGZ = Job.ChunkOrigin.Z * CS;

    auto SamplePadding = [&](int32 GX, int32 GY, int32 GZ) -> uint8
        {
            const int32 CX = FloorDivInt(GX, CS);
            const int32 CY = FloorDivInt(GY, CS);
            const int32 CZ = FloorDivInt(GZ, CS);
            const int32 ix = CX - Job.ChunkOrigin.X + 1;
            const int32 iy = CY - Job.ChunkOrigin.Y + 1;
            const int32 iz = CZ - Job.ChunkOrigin.Z + 1;

            // Prouve impossible (bornes du padding). Si ca arrive, on le VOIT au lieu de lire le monde.
            if (!ensureMsgf(ix >= 0 && ix < NW && iy >= 0 && iy < NW && iz >= 0 && iz <= 2,
                TEXT("Padding hors de la photographie")))
            {
                return 0;
            }

            const FClusterSlot& ClusterSlot = Job.Slots[ix + iy * NW + iz * NW * NW];
            if (!ClusterSlot.bIsPresent || ClusterSlot.Voxels.Num() == 0) return 0;              // absent = air

            const int32 SubSizeD = CS >> ClusterSlot.LOD;
            const int32 lx = (GX - CX * CS) >> ClusterSlot.LOD;
            const int32 ly = (GY - CY * CS) >> ClusterSlot.LOD;
            const int32 lz = (GZ - CZ * CS) >> ClusterSlot.LOD;
            const int32 idx = lx + ly * SubSizeD + lz * SubSizeD * SubSizeD;
            return ClusterSlot.Voxels.IsValidIndex(idx) ? ClusterSlot.Voxels[idx].Material.Id : 0;   // index invalide = air
        };

    for (int32 pz = 0; pz < PZ; ++pz)
        for (int32 py = 0; py < PY; ++py)
            for (int32 px = 0; px < PX; ++px)
            {
                if (px != 0 && px != PX - 1 && py != 0 && py != PY - 1 && pz != 0 && pz != PZ - 1)
                    continue;
                const uint8 Id = SamplePadding(BaseGX + (px - 1) * StepCluster,
                    BaseGY + (py - 1) * StepCluster,
                    BaseGZ + (pz - 1) * StepCluster);
                if (Id != 0)
                {
                    OutVolume[px + py * PX + pz * PX * PY].Material.Id = Id;
                    bSawSolid = true;
                }
                else
                {
                    bSawAir = true;
                }
            }

    // 5) Classification.
    return !bSawAir ? EClusterBuildResult::AllSolid
        : !bSawSolid ? EClusterBuildResult::AllAir
        : EClusterBuildResult::Ready;
}

// GAME THREAD. Decide et lance ; le travail lourd part sur le pool.
EClusterDispatchResult AChunckManager::TryDispatchClusterMesh(FIntVector ClusterCoord, int32 LOD)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_TryDispatchClusterMesh);

    FClusterJob Job;
    EClusterBuildResult Pre;
    {
        FScopeLock Lock(&VoxelWorld->ChunckMutex);
        Pre = PrepareClusterJobNoLock(ClusterCoord, LOD, Job);
    }
    if (Pre == EClusterBuildResult::NotReady)
    {
        return EClusterDispatchResult::NotReady;
    }

    // Ce traitement devient LE dernier etat connu du cluster. Tout job plus ancien sera jete.
    TMap<FIntVector, int32>& VersionMap =
        (LOD == 1) ? ClusterMeshVersionTier1 :
        (LOD == 2) ? ClusterMeshVersionTier2 : ClusterMeshVersionTier3;
    const int32 MyVersion = ++VersionMap.FindOrAdd(ClusterCoord);

    // Decide sans rien construire : on applique tout de suite (inchange).
    if (Pre == EClusterBuildResult::Orphan || Pre == EClusterBuildResult::AllSolidFast)
    {
        if (Pre == EClusterBuildResult::AllSolidFast)
        {
            ++PipeTotal.ClusterSolid;
        }
        FChunckMeshData EmptyMesh;
        EmptyMesh.ChunckCoord = ClusterCoord;
        EmptyMesh.bIsEmpty = true;
        ApplyClusterVolumeMesh(ClusterCoord, LOD, MoveTemp(EmptyMesh));
        return EClusterDispatchResult::SkippedCheap;
    }

    // A construire : le worker fera volume + classification + mesh.
    Job.Version = MyVersion;
    Job.EVS = VoxelSize * (float)(1 << LOD);
    ++CurrentClusterMeshJob;   // rendu par ProcessClusterResults, et nulle part ailleurs

    Async(EAsyncExecution::ThreadPool,
        [Queue = ClusterResultQueue, Job = MoveTemp(Job)]() mutable
        {
            FClusterJobResult R;
            R.ClusterCoord = Job.ClusterCoord;
            R.LOD = Job.LOD;
            R.Version = Job.Version;
            R.bFastSaysSolid = Job.bFastSaysSolid;
            R.Mesh.ChunckCoord = Job.ClusterCoord;
            R.Mesh.bIsEmpty = true;

            TArray<FVoxelDataStructure> Volume;
            TArray<uint8> Mask;
            int32 SX = 0, SY = 0, SZ = 0;
            R.Build = AChunckManager::BuildClusterVolumeFromSnapshot(Job, Volume, Mask, SX, SY, SZ);

            // Rend les tableaux partages AU PLUS TOT : moins de copies-sur-ecriture inutiles.
            Job.Slots.Empty();

            if (R.Build == EClusterBuildResult::Ready)
            {
                AChunckManager::GenerateGreedyMeshVolume(R.Mesh, Volume, Mask, SX, SY, SZ, Job.EVS);
            }

            Queue->Enqueue(MoveTemp(R));   // la file vit tant qu'un job la tient : arret de PIE sans risque
        });

    return EClusterDispatchResult::Dispatched;
}

// GAME THREAD. Applique les resultats dans un budget de temps.
void AChunckManager::ProcessClusterResults()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_ProcessClusterResults);

    if (!ClusterResultQueue.IsValid()) return;

    const double Deadline = FPlatformTime::Seconds() + ClusterApplyBudgetMs * 0.001;
    FClusterJobResult R;

    // Le temps est teste AVANT de retirer un resultat : on ne retire jamais un resultat qu'on n'appliquera pas.
    while (FPlatformTime::Seconds() < Deadline && ClusterResultQueue->Dequeue(R))
    {
        CurrentClusterMeshJob = FMath::Max(0, CurrentClusterMeshJob - 1);

        // Mode ombre de la preuve rapide : elle ne doit JAMAIS contredire la construction complete.
        if (R.bFastSaysSolid && R.Build != EClusterBuildResult::AllSolid)
        {
            ++PipeTotal.FastSolidMiss;
            if (PipeTotal.FastSolidMiss <= 20)
            {
                UE_LOG(LogTemp, Error, TEXT("FASTSOLID | cluster (%d,%d,%d) LOD%d : drapeaux = plein, volume = %s"),
                    R.ClusterCoord.X, R.ClusterCoord.Y, R.ClusterCoord.Z, R.LOD,
                    R.Build == EClusterBuildResult::AllAir ? TEXT("air") : TEXT("a mesher"));
            }
        }

        if (R.Build == EClusterBuildResult::AllSolid)    ++PipeTotal.ClusterSolid;
        else if (R.Build == EClusterBuildResult::AllAir) ++PipeTotal.ClusterAir;

        TMap<FIntVector, int32>& VMap =
            (R.LOD == 1) ? ClusterMeshVersionTier1 :
            (R.LOD == 2) ? ClusterMeshVersionTier2 : ClusterMeshVersionTier3;

        if (VMap.FindRef(R.ClusterCoord) != R.Version)
        {
            ++PipeTotal.ClusterStale;    // un job plus recent existe : celui-ci est perime
            continue;
        }

        if (R.Build == EClusterBuildResult::Ready && R.Mesh.bIsEmpty)
        {
            ++PipeTotal.ClusterEmpty;
        }
        ApplyClusterVolumeMesh(R.ClusterCoord, R.LOD, MoveTemp(R.Mesh));
        ++PipeTotal.ClusterApplied;
    }
}

// N'IMPORTE QUEL THREAD. Meme code que l'ancien BuildChunkPaddedVolumeNoLock, depuis une photographie.
void AChunckManager::BuildChunkPaddedVolumeFromSnapshot(const FChunkPadSnapshot& Snap, int32 LOD, int32 SubSize,
    int32 InChunkSize, TArray<FVoxelDataStructure>& OutVolume)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_BuildChunkPaddedFromSnapshot);

    const int32 PS = SubSize + 2;
    OutVolume.Reset();
    OutVolume.SetNumZeroed(PS * PS * PS);

    // Interieur : X contigu -> une Memcpy par ligne. Taille du centre verifiee par le game thread.
    for (int32 z = 0; z < SubSize; ++z)
        for (int32 y = 0; y < SubSize; ++y)
        {
            const int32 Src = y * SubSize + z * SubSize * SubSize;
            const int32 Dst = 1 + (y + 1) * PS + (z + 1) * PS * PS;
            FMemory::Memcpy(&OutVolume[Dst], &Snap.Center[Src], SubSize * sizeof(FVoxelDataStructure));
        }

    // Les 6 faces de padding, chacune lue a SON LOD.
    const int32 Step = 1 << LOD;
    for (int32 i = 0; i < 6; ++i)
    {
        const FIntVector& Dir = Dirs[i];
        const FVoxelBuffer& N = Snap.Neighbors[i];
        if (N.Num() == 0) continue;                                     // absent -> air

        const int32 NLOD = Snap.NeighborLOD[i];
        const int32 NSub = InChunkSize >> NLOD;
        if (N.Num() != NSub * NSub * NSub) continue;                    // incoherent -> air

        const int32 Axis = (Dir.X != 0) ? 0 : (Dir.Y != 0) ? 1 : 2;
        const int32 A1 = (Axis + 1) % 3;
        const int32 A2 = (Axis + 2) % 3;
        const int32 Sign = (Axis == 0) ? Dir.X : (Axis == 1) ? Dir.Y : Dir.Z;
        const int32 NAxisIdx = (Sign < 0) ? ((InChunkSize - Step) >> NLOD) : 0;
        const int32 PAxisIdx = (Sign < 0) ? 0 : (PS - 1);

        for (int32 b = 0; b < SubSize; ++b)
            for (int32 a = 0; a < SubSize; ++a)
            {
                int32 NI[3], PadI[3];
                NI[Axis] = NAxisIdx;
                NI[A1] = (a * Step) >> NLOD;
                NI[A2] = (b * Step) >> NLOD;
                PadI[Axis] = PAxisIdx;
                PadI[A1] = a + 1;
                PadI[A2] = b + 1;

                const int32 SrcIdx = NI[0] + NI[1] * NSub + NI[2] * NSub * NSub;
                if (!N.IsValidIndex(SrcIdx)) continue;
                OutVolume[PadI[0] + PadI[1] * PS + PadI[2] * PS * PS] = N[SrcIdx];
            }
    }
}

void AChunckManager::DrawClipmapDebug()
{
    if (!bUseDebugBoxClipMap)
    {
        return;
    }

    if (!ensureMsgf(ClipMapRadius >= 2 && ClipMapRadius % 2 == 0,
        TEXT("ClipMapRadius doit etre pair et >= 2 (actuel : %d)"), ClipMapRadius))
    {
        return;
    }

    // Serveur dedie : pas de PlayerController local -> sortie. La clipmap est du rendu client.
    const APlayerController* PC = GetWorld()->GetFirstPlayerController();
    if (!PC)
    {
        return;
    }
    const APawn* Pawn = PC->GetPawn();
    if (!Pawn)
    {
        return;
    }

    const FVector PlayerPos = Pawn->GetActorLocation();
    const int32   R = ClipMapRadius;
    const double  S0 = (double)ChunkSize * (double)VoxelSize;            // 320 cm

    const int32 NumLevels = FClipmapRings::ComputeNumLevels(R, S0, ClipMapViewDistance);   // 12

    // UN SEUL calcul flottant (niveau 0), tous les niveaux en derivent en entiers :
    // l'emboitement des boites est garanti, meme a la frontiere d'un chunk.
    const FIntVector P0 = FClipmapRings::WorldToChunk0(PlayerPos, S0);

    if (LastClipMapOrigins.Num() != NumLevels)
    {
        LastClipMapOrigins.Init(FIntVector(MAX_int32), NumLevels);
    }

    const float ColorDivisor = (float)FMath::Max(NumLevels - 1, 1);

    for (int32 Level = 0; Level < NumLevels; ++Level)
    {
        const double     SL = S0 * (double)(1 << Level);
        const FIntVector OL = FClipmapRings::ComputeLevelOrigin(P0, Level, R);

        if (OL != LastClipMapOrigins[Level] && LastClipMapOrigins[Level] != FIntVector(MAX_int32))
        {
            const FIntVector Delta = OL - LastClipMapOrigins[Level];
            UE_LOG(LogTemp, Display, TEXT("CLIP SAUT | Level=%d OL=(%d,%d,%d) delta=(%d,%d,%d)"),
                Level, OL.X, OL.Y, OL.Z, Delta.X, Delta.Y, Delta.Z);
        }
        LastClipMapOrigins[Level] = OL;

        // Conversion en double AVANT la multiplication : pas de debordement int32
        const FVector Center = FVector(OL + FIntVector(R)) * SL;
        const FVector Extent(R * SL);                                     // demi-taille
        const FColor  Color = FColor::MakeRedToGreenColorFromScalar((float)Level / ColorDivisor);

        DrawDebugBox(GetWorld(), Center, Extent, Color,
            /*bPersistentLines*/ false, /*LifeTime*/ -1.f,
            SDPG_Foreground, /*Thickness*/ 0.f);
    }
}

// ============================================================================
//  CLIPMAP
// ============================================================================
DECLARE_STATS_GROUP(TEXT("VoxelClipmap"), STATGROUP_VoxelClipmap, STATCAT_Advanced);
DECLARE_DWORD_ACCUMULATOR_STAT(TEXT("Composants clipmap"), STAT_VoxelClipComponents, STATGROUP_VoxelClipmap);
DECLARE_DWORD_ACCUMULATOR_STAT(TEXT("Quads clipmap (milliers)"), STAT_VoxelClipKQuads, STATGROUP_VoxelClipmap);
DECLARE_DWORD_ACCUMULATOR_STAT(TEXT("Chunks en attente"), STAT_VoxelClipPending, STATGROUP_VoxelClipmap);
DECLARE_DWORD_ACCUMULATOR_STAT(TEXT("Jobs en vol"), STAT_VoxelClipInFlight, STATGROUP_VoxelClipmap);

namespace
{
    constexpr int32 GClipMaxLevels = 32;

    FRealtimeMeshSectionGroupKey ClipmapGroupKey()
    {
        // Cle deterministe : reconstruite a chaque appel, jamais stockee.
        return FRealtimeMeshSectionGroupKey::Create(FRealtimeMeshLODKey(0), FName(TEXT("Clip")));
    }

    FORCEINLINE int64 ClipFloorDiv64(int64 A, int64 B)
    {
        return (A >= 0) ? (A / B) : -((-A + B - 1) / B);
    }
}

// ----------------------------------------------------------------------------
//  Boucle principale (game thread)
// ----------------------------------------------------------------------------
void AChunckManager::UpdateClipmapDesiredDebug()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_UpdateClipmap);

    // La clipmap est du rendu client : jamais sur un serveur dedie.
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }
    if (!ensureMsgf(ClipMapRadius >= 2 && ClipMapRadius % 2 == 0,
        TEXT("ClipMapRadius doit etre pair et >= 2 (actuel : %d)"), ClipMapRadius))
    {
        return;
    }

    // Regroupement : reglages figes pendant le rendu. S'ils changent, on coupe le rendu ;
    // le bloc ci-dessous le reactive dans la MEME frame avec les nouveaux reglages.
    {
        const bool bBatchMismatch = (bClipmapBatchFarLevels != bClipmapBatchApplied)
            || (bClipmapBatchFarLevels && (ClipmapBatchMinLevel != ClipmapBatchMinLevelApplied
                                        || ClipmapBatchSize != ClipmapBatchSizeApplied));
        if (bClipmapRenderActive && bBatchMismatch)
        {
            UE_LOG(LogTemp, Display, TEXT("CLIP BLOCS | reglages changes : rendu relance (regroupement %s, des L%d, blocs de %d)"),
                bClipmapBatchFarLevels ? TEXT("ACTIF") : TEXT("coupe"), ClipmapBatchMinLevel, ClipmapBatchSize);
            SetClipmapRenderEnabled(false);
        }
    }

    // 0) Activation / desactivation du rendu, AVANT d'appliquer de nouveaux diffs :
    //    l'amorcage part du dernier ensemble applique.
    if (bUseClipmapRender != bClipmapRenderActive)
    {
        SetClipmapRenderEnabled(bUseClipmapRender);
    }
    if (!bUseClipmapDesiredDebug && !bUseClipmapRender)
    {
        return;   // on etait seulement la pour tout liberer
    }

    if (!TerrainConfig.IsValid())
    {
        return;
    }
    const APlayerController* PC = GetWorld()->GetFirstPlayerController();
    if (!PC)
    {
        return;
    }
    const APawn* Pawn = PC->GetPawn();
    if (!Pawn)
    {
        return;
    }

    if (!ClipmapBuilder.IsValid())
    {
        ClipmapBuilder = MakeShared<FClipmapDesiredBuilder, ESPMode::ThreadSafe>();
        ClipmapResultQueue = MakeShared<FClipmapResultQueue, ESPMode::ThreadSafe>();
    }

    const double     Now = FPlatformTime::Seconds();
    const int32      R = ClipMapRadius;
    const double     S0 = (double)ChunkSize * (double)VoxelSize;
    const int32      NumLevels = FClipmapRings::ComputeNumLevels(R, S0, ClipMapViewDistance);
    const FVector    PlayerPos = Pawn->GetActorLocation();
    const FIntVector P0 = FClipmapRings::WorldToChunk0(PlayerPos, S0);

    // 1) Vitesse -> niveau le plus fin affiche.
    UpdateClipmapSpeed(PlayerPos, Now);
    UpdateClipmapFinestLevel(Now, NumLevels);

    // 2) Pinceaux : detecte les nouveaux et marque les chunks touches.
    const int32 OpCount = RefreshClipmapBrushOps();

    // 3) Diffs de l'ensemble desire.
    ProcessClipmapResults();

    // 4) Nouveau build si origine, rayon, pinceaux OU niveau le plus fin ont change.
    bool bNeedBuild = ClipmapRequestedOrigins.Num() != NumLevels
        || ClipmapRequestedRadius != R
        || ClipmapRequestedOpCount != OpCount
        || ClipmapRequestedFinest != ClipmapFinestLevel
        || bClipmapRequestedFinestFull != bClipmapFinestFullBox
        || ClipmapRequestedZoneVersion != ZoneVersion;      // zones changees : bornes et eliminations a refaire
    for (int32 Level = 0; !bNeedBuild && Level < NumLevels; ++Level)
    {
        bNeedBuild = (ClipmapRequestedOrigins[Level] != FClipmapRings::ComputeLevelOrigin(P0, Level, R));
    }
    // Un seul build en vol. Sinon on attendra : le prochain partira de la position la plus recente.
    if (bNeedBuild && !bClipmapBuildInFlight)
    {
        LaunchClipmapBuild(P0, NumLevels, OpCount);
    }

    // 5) Streaming des meshes.
    if (bClipmapRenderActive)
    {
        if (bClipmapPendingDirtySort)
        {
            SortClipmapPending(P0);
            bClipmapPendingDirtySort = false;
        }
        ProcessClipmapJobResults();
        ProcessClipmapBlocs();
        DispatchClipmapJobs();
        ProcessClipmapReleases(Now, P0, NumLevels);
    }

    // 6) Mesures.
    TickClipmapRateLog(PlayerPos, NumLevels);

    // 7) Boites de debug.
    if (!bUseClipmapDesiredDebug || !ClipmapDesired.bValid
        || !ClipmapDesired.KeptPerLevel.IsValidIndex(ClipMapDebugLevel))
    {
        return;
    }
    const double  SL = S0 * (double)(1 << ClipMapDebugLevel);
    const FVector Extent(SL * 0.5 * 0.95);   // 95 % : on voit la separation entre chunks
    const FColor  Color = FColor::MakeRedToGreenColorFromScalar(
        (float)ClipMapDebugLevel / (float)FMath::Max(NumLevels - 1, 1));
    for (const FIntVector& C : ClipmapDesired.KeptPerLevel[ClipMapDebugLevel])
    {
        DrawDebugBox(GetWorld(), (FVector(C) + 0.5) * SL, Extent, Color, false, -1.f, SDPG_World, 0.f);
    }
}

// ----------------------------------------------------------------------------
//  Ensemble desire
// ----------------------------------------------------------------------------
bool AChunckManager::LaunchClipmapBuild(const FIntVector& P0, int32 NumLevels, int32 OpCount)
{
    if (!ClipmapBuilder.IsValid() || !ClipmapResultQueue.IsValid())
    {
        return false;
    }

    FClipmapDesiredRequest Req;
    Req.RequestId = NextClipmapRequestId++;
    Req.PlayerChunk0 = P0;
    Req.Radius = ClipMapRadius;
    Req.NumLevels = NumLevels;
    Req.ChunkSize = ChunkSize;
    Req.Config = TerrainConfig;
    Req.bResetColumnCache = (ClipmapRequestedRadius != INDEX_NONE && ClipmapRequestedRadius != ClipMapRadius);
    Req.FinestLevel = ClipmapFinestLevel;
    Req.bFinestFullBox = bClipmapFinestFullBox;
    Req.BrushIndex = BrushIndex;   // pinceaux : l'index (instantane), plus la liste des chunks edites
    Req.SettlementPlan = SettlementPlan;   // les toits et les tours depassent le relief : pas de l'air
    Req.bCaveAware = bClipmapCaveAware;
    Req.CaveViewVoxels = (double)ClipmapCaveViewDistance * 100.0 / (double)FMath::Max(VoxelSize, 1);   // m -> voxels
    Req.CaveSkinChunks = ClipmapCaveSurfaceChunks;
    Req.PurgeColumnRects = MoveTemp(PendingClipmapPurge);   // zones changees : colonnes a recalculer
    PendingClipmapPurge.Reset();
    ClipmapRequestedZoneVersion = ZoneVersion;
    if (IsValid(VoxelWorld))
    {
        // EditLayers est ecrit sous ChunckMutex (ApplyBrushOpToWorld, SetVoxelAt) : on lit sous le meme.
        FScopeLock Lock(&VoxelWorld->ChunckMutex);
        Req.EditedChunks0.Reserve(VoxelWorld->EditLayers.Num());
        for (const auto& E : VoxelWorld->EditLayers)
        {
            Req.EditedChunks0.Add(E.Key);
        }
    }

    // Memorise ce qu'on a DEMANDE : evite de relancer a chaque frame pendant le calcul.
    ClipmapRequestedOrigins.SetNum(NumLevels);
    for (int32 Level = 0; Level < NumLevels; ++Level)
    {
        ClipmapRequestedOrigins[Level] = FClipmapRings::ComputeLevelOrigin(P0, Level, ClipMapRadius);
    }
    ClipmapRequestedRadius = ClipMapRadius;
    ClipmapRequestedOpCount = OpCount;
    ClipmapRequestedFinest = ClipmapFinestLevel;
    bClipmapRequestedFinestFull = bClipmapFinestFullBox;

    bClipmapBuildInFlight = true;
    // Ne capture JAMAIS this : l'acteur peut disparaitre pendant le calcul.
    Async(EAsyncExecution::ThreadPool,
        [Builder = ClipmapBuilder, Queue = ClipmapResultQueue, Req = MoveTemp(Req)]() mutable
        {
            FClipmapDesiredResult Res;
            Builder->Build(Req, Res);
            Queue->Enqueue(MoveTemp(Res));
        });
    return true;
}

// GAME THREAD. Applique les resultats DANS L'ORDRE : la chaine des diffs doit rester continue.
void AChunckManager::ProcessClipmapResults()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_ProcessClipmapResults);

    if (!ClipmapResultQueue.IsValid())
    {
        return;
    }

    FClipmapDesiredResult Res;
    while (ClipmapResultQueue->Dequeue(Res))
    {
        bClipmapBuildInFlight = false;

        if (!Res.bValid)
        {
            UE_LOG(LogTemp, Warning, TEXT("CLIP DESIRE | build %d : generateur non pret, nouvel essai"), Res.RequestId);
            ClipmapRequestedOrigins.Reset();   // force un nouveau build a la frame suivante
            continue;
        }

        const bool bFirst = !ClipmapDesired.bValid;

        // Invariant : actifs = somme des (ajoutes - retires) = nombre de chunks gardes.
        ClipmapAppliedCount += Res.Added.Num() - Res.Removed.Num();
        int32 TotalKept = 0;
        for (const TArray<FIntVector>& Kept : Res.KeptPerLevel)
        {
            TotalKept += Kept.Num();
        }
        if (ClipmapAppliedCount != TotalKept)
        {
            UE_LOG(LogTemp, Error, TEXT("CLIP DESIRE | build %d : chaine de diff ROMPUE (actifs %d, gardes %d)"),
                Res.RequestId, ClipmapAppliedCount, TotalKept);
            ClipmapAppliedCount = TotalKept;
        }

        // Rendu : retraits d'abord (un chunk retire puis re-ajoute reste coherent).
        if (bClipmapRenderActive)
        {
            const double Now = FPlatformTime::Seconds();
            for (const FClipChunkKey& K : Res.Removed)
            {
                OnClipmapChunkRemoved(K, Now);
            }
            for (const FClipChunkKey& K : Res.Added)
            {
                OnClipmapChunkAdded(K);
            }
        }

        if (bFirst)
        {
            // Premier build : detail complet par niveau. Exclu de la mesure de debit (tout y est "ajoute").
            for (int32 Level = 0; Level < Res.Stats.Num(); ++Level)
            {
                const FClipmapLevelStats& S = Res.Stats[Level];
                const float K = (S.NonEmptyColumns > 0) ? (float)S.Kept / (float)S.NonEmptyColumns : 0.f;
                UE_LOG(LogTemp, Display,
                    TEXT("CLIP DESIRE | L%2d | anneau %6d | gardes %5d (k=%.2f sur %d col.) | air %6d | plein %6d | grotte %5d | edit %3d | colonnes %4d"),
                    Level, S.RingChunks, S.Kept, K, S.NonEmptyColumns, S.CulledAir, S.CulledSolid, S.KeptCave,
                    S.ForcedByEdit, S.ColumnsComputed);
            }
        }
        else
        {
            if (ClipmapWindowAdded.Num() < Res.Stats.Num())
            {
                ClipmapWindowAdded.SetNumZeroed(Res.Stats.Num());
            }
            for (int32 Level = 0; Level < Res.Stats.Num(); ++Level)
            {
                ClipmapWindowAdded[Level] += Res.Stats[Level].Added;
            }
            ++ClipmapWindowBuilds;
            ClipmapWindowMsSum += Res.ComputeMs;
            ClipmapWindowMsMax = FMath::Max(ClipmapWindowMsMax, Res.ComputeMs);
        }

        int32 TotalCave = 0, TotalCaveTests = 0;
        for (const FClipmapLevelStats& S : Res.Stats)
        {
            TotalCave += S.KeptCave;
            TotalCaveTests += S.CaveTests;
        }
        UE_LOG(LogTemp, Display, TEXT("CLIP DESIRE | build %d | actifs %d | +%d -%d | grottes %d (preuves %d) | %.1f ms (diff %.2f ms)"),
            Res.RequestId, TotalKept, Res.Added.Num(), Res.Removed.Num(), TotalCave, TotalCaveTests, Res.ComputeMs, Res.DiffMs);

        // Jointures : forme des niveaux AVANT ce resultat, pour savoir lesquels ont change.
        const bool       bOldSealValid = ClipmapDesired.bValid;
        const FIntVector OldSealP0 = ClipmapDesired.PlayerChunk0;
        const int32      OldSealFinest = ClipmapDesired.FinestLevel;
        const bool       bOldSealFullBox = ClipmapDesired.bFinestFullBox;

        ClipmapDesired = MoveTemp(Res);

        // APRES l'affectation : les masques se calculent sur la NOUVELLE forme des niveaux.
        if (bClipmapRenderActive)
        {
            SealClipmapAfterShapeChange(bOldSealValid, OldSealP0, OldSealFinest, bOldSealFullBox);
        }
    }
}

// ----------------------------------------------------------------------------
//  Rendu : activation, entrees, sorties
// ----------------------------------------------------------------------------
bool AChunckManager::IsClipmapLevelRendered(int32 Level) const
{
    return Level >= ClipmapRenderMinLevel && Level <= ClipmapRenderMaxLevel;
}

void AChunckManager::SetClipmapRenderEnabled(bool bEnable)
{
    if (bEnable)
    {
        // Regroupement : les reglages sont figes ICI, rien n'est encore affiche.
        bClipmapBatchApplied = bClipmapBatchFarLevels;
        ClipmapBatchMinLevelApplied = ClipmapBatchMinLevel;
        ClipmapBatchSizeApplied = ClipmapBatchSize;
        if (!ClipmapBlocResultQueue.IsValid())
        {
            ClipmapBlocResultQueue = MakeShared<FClipmapBlocResultQueue, ESPMode::ThreadSafe>();
        }
        if (!ClipmapChunkResultQueue.IsValid())
        {
            ClipmapChunkResultQueue = MakeShared<FClipmapChunkResultQueue, ESPMode::ThreadSafe>();
        }
        if (ClipmapGenSlots.Num() == 0)
        {
            // Un generateur par slot : jamais partage entre deux jobs simultanes.
            const int32 NumSlots = GetClipmapJobSlots();
            for (int32 i = 0; i < NumSlots; ++i)
            {
                ClipmapGenSlots.Add(MakeShared<FTerrainGenerator, ESPMode::ThreadSafe>());
                ClipmapFreeGenSlots.Add(i);
            }
        }
        bClipmapRenderActive = true;

        // Le diff ne contient que des CHANGEMENTS : on amorce avec l'ensemble deja connu.
        if (ClipmapDesired.bValid)
        {
            for (int32 Level = 0; Level < ClipmapDesired.KeptPerLevel.Num(); ++Level)
            {
                for (const FIntVector& C : ClipmapDesired.KeptPerLevel[Level])
                {
                    OnClipmapChunkAdded(FClipChunkKey(Level, C));
                }
            }
        }
        bClipmapPendingDirtySort = true;
        UE_LOG(LogTemp, Display, TEXT("CLIP RENDU | active, niveaux %d a %d, %d chunks a generer"),
            ClipmapRenderMinLevel, ClipmapRenderMaxLevel, ClipmapPendingSet.Num());
    }
    else
    {
        bClipmapRenderActive = false;

        TArray<FClipChunkKey> Keys;
        ClipmapComponents.GenerateKeyArray(Keys);
        for (const FClipChunkKey& K : Keys)
        {
            ReleaseClipmapComponent(K);
        }
        // Les versions sont conservees : un job encore en vol reviendra perime.
        for (const FClipChunkKey& K : ClipmapActive)
        {
            ++ClipmapVersions.FindOrAdd(K);
        }
        ClipmapActive.Reset();
        ClipmapReady.Reset();
        ClipmapBuiltSeal.Reset();
        LOD0UnloadDeferSince.Reset();
        ClipmapPending.Reset();
        ClipmapPendingSet.Reset();
        ClipmapPendingRelease.Reset();

        // Tous les chunks sont liberes : chaque bloc doit etre revenu au pool.
        if (ClipmapBlocs.Num() != 0 || ClipmapBatchedChunks != 0 || ClipmapChunkQuads.Num() != 0)
        {
            UE_LOG(LogTemp, Error, TEXT("CLIP BLOCS | fuite : %d blocs, %d chunks regroupes, %d caches apres liberation"),
                ClipmapBlocs.Num(), ClipmapBatchedChunks, ClipmapChunkQuads.Num());
        }
        ClipmapBlocs.Reset();               // un assemblage encore en vol sera ignore (bloc absent)
        ClipmapDirtyBlocs.Reset();
        ClipmapChunkQuads.Reset();
        ClipmapBatchedChunks = 0;
        ClipmapCachedQuads = 0;
        UE_LOG(LogTemp, Display, TEXT("CLIP RENDU | desactive, %d composants rendus au pool"), Keys.Num());
    }
}

void AChunckManager::OnClipmapChunkAdded(const FClipChunkKey& Key)
{
    if (!IsClipmapLevelRendered(Key.Level))
    {
        return;
    }
    bool bAlreadyActive = false;
    ClipmapActive.Add(Key, &bAlreadyActive);
    if (bAlreadyActive)
    {
        return;
    }

    // Revenu avant d'avoir ete libere : son mesh est toujours valide, rien a regenerer.
    if (ClipmapPendingRelease.Remove(Key) > 0 && ClipmapComponents.Contains(Key))
    {
        ClipmapReady.Add(Key);   // son mesh est deja affiche : le relais LOD0 peut s'appuyer dessus
        return;
    }

    if (!ClipmapPendingSet.Contains(Key))
    {
        ClipmapPendingSet.Add(Key);
        ClipmapPending.Add(Key);
        bClipmapPendingDirtySort = true;
    }
}

void AChunckManager::OnClipmapChunkRemoved(const FClipChunkKey& Key, double Now)
{
    if (!IsClipmapLevelRendered(Key.Level))
    {
        return;
    }
    ClipmapActive.Remove(Key);
    ClipmapReady.Remove(Key);
    ClipmapPendingSet.Remove(Key);          // l'entree dans ClipmapPending sera sautee au Pop
    ++ClipmapVersions.FindOrAdd(Key);       // invalide un job encore en vol
    if (!ClipmapComponents.Contains(Key))
    {
        ClipmapBuiltSeal.Remove(Key);       // mesh vide : rien ne reste affiche
    }

    // Recouvrement plutot que trou : reste affiche jusqu'a l'arrivee des remplacants.
    if (ClipmapComponents.Contains(Key))
    {
        ClipmapPendingRelease.Add(Key, Now);
    }
}

// ----------------------------------------------------------------------------
//  Pinceaux
// ----------------------------------------------------------------------------
int32 AChunckManager::RefreshClipmapBrushOps()
{
    // Les pinceaux vivent dans l'index et ApplyBrushOpToWorld marque deja la clipmap.
    // Avant : a CHAQUE frame, sous ChunckMutex, parcours de tous les calques pour compter les pinceaux.
    return BrushIndex.IsValid() ? BrushIndex->Num() : 0;
}

void AChunckManager::MarkClipmapDirtyForOp(const FVoxelBrushOp& Op)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_MarkClipmapDirtyForOp);

    const int64 R = Op.RadiusVoxels;
    const int64 C[3] = { Op.CenterVoxel.X, Op.CenterVoxel.Y, Op.CenterVoxel.Z };
    const int32 MaxLevel = FMath::Min(ClipmapRenderMaxLevel, GClipMaxLevels - 1);

    TArray<FClipChunkKey> Touched;

    for (int32 Level = ClipmapRenderMinLevel; Level <= MaxLevel; ++Level)
    {
        const int64 Step = (int64)1 << Level;
        const int64 ChunkVox = (int64)ChunkSize * Step;

        // Marge d'un echantillon : la bordure du chunk voisin voit aussi le pinceau.
        int64 Min[3], Max[3];
        int64 Count = 1;
        for (int32 Axis = 0; Axis < 3; ++Axis)
        {
            Min[Axis] = ClipFloorDiv64(C[Axis] - R - Step, ChunkVox);
            Max[Axis] = ClipFloorDiv64(C[Axis] + R + Step, ChunkVox);
            Count *= (Max[Axis] - Min[Axis] + 1);
        }

        auto InBox = [&Min, &Max](const FIntVector& V)
            {
                return V.X >= Min[0] && V.X <= Max[0] && V.Y >= Min[1] && V.Y <= Max[1] && V.Z >= Min[2] && V.Z <= Max[2];
            };

        // Petit pinceau : on parcourt sa boite. Enorme cratere : on parcourt les chunks connus.
        if (Count <= (int64)(ClipmapActive.Num() + ClipmapPendingRelease.Num()))
        {
            for (int64 z = Min[2]; z <= Max[2]; ++z)
                for (int64 y = Min[1]; y <= Max[1]; ++y)
                    for (int64 x = Min[0]; x <= Max[0]; ++x)
                    {
                        const FClipChunkKey K(Level, FIntVector((int32)x, (int32)y, (int32)z));
                        if (ClipmapActive.Contains(K) || ClipmapPendingRelease.Contains(K))
                        {
                            Touched.Add(K);
                        }
                    }
        }
        else
        {
            for (const FClipChunkKey& K : ClipmapActive)
            {
                if (K.Level == Level && InBox(K.Coord)) Touched.Add(K);
            }
            for (const TPair<FClipChunkKey, double>& P : ClipmapPendingRelease)
            {
                if (P.Key.Level == Level && InBox(P.Key.Coord)) Touched.Add(P.Key);
            }
        }
    }

    for (const FClipChunkKey& K : Touched)
    {
        if (ClipmapPendingRelease.Remove(K) > 0)
        {
            // Il partait de toute facon : on le libere tout de suite plutot que d'afficher un mesh faux.
            ReleaseClipmapComponent(K);
            continue;
        }
        ++ClipmapVersions.FindOrAdd(K);   // un job en vol a ete lance AVANT le pinceau : perime
        if (!ClipmapPendingSet.Contains(K))
        {
            ClipmapPendingSet.Add(K);
            ClipmapPending.Add(K);         // a la FIN = servi en premier
        }
    }
}

// ----------------------------------------------------------------------------
//  File de generation
// ----------------------------------------------------------------------------
void AChunckManager::SortClipmapPending(const FIntVector& P0)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_SortClipmapPending);

    // Reconstruit depuis le set : elimine les entrees perimees accumulees.
    ClipmapPending = ClipmapPendingSet.Array();

    // Du MOINS prioritaire au PLUS prioritaire (Pop sert la fin) :
    // niveaux fins d'abord, puis les plus proches du joueur.
    ClipmapPending.Sort([P0](const FClipChunkKey& A, const FClipChunkKey& B)
        {
            if (A.Level != B.Level)
            {
                return A.Level > B.Level;
            }
            const FIntVector PA = FClipmapRings::Chunk0ToLevel(P0, A.Level);
            const FIntVector DA = A.Coord - PA;
            const FIntVector DB = B.Coord - PA;
            const int64 LA = (int64)DA.X * DA.X + (int64)DA.Y * DA.Y + (int64)DA.Z * DA.Z;
            const int64 LB = (int64)DB.X * DB.X + (int64)DB.Y * DB.Y + (int64)DB.Z * DB.Z;
            return LA > LB;
        });
}

void AChunckManager::DispatchClipmapJobs()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_DispatchClipmapJobs);

    if (!ClipmapChunkResultQueue.IsValid() || !TerrainConfig.IsValid())
    {
        return;
    }
    const int32 MaxInFlight = ClipmapGenSlots.Num();   // fige a l'activation (GetClipmapJobSlots)

    while (ClipmapJobsInFlight < MaxInFlight && ClipmapFreeGenSlots.Num() > 0 && ClipmapPending.Num() > 0)
    {
        const FClipChunkKey Key = ClipmapPending.Pop(EAllowShrinking::No);
        if (ClipmapPendingSet.Remove(Key) == 0)
        {
            continue;   // retire entre-temps
        }
        if (!ClipmapActive.Contains(Key))
        {
            continue;
        }

        FClipmapChunkJob Job;
        Job.Key = Key;
        Job.Version = ++ClipmapVersions.FindOrAdd(Key);
        Job.ChunkSize = ChunkSize;
        Job.VoxelSizeCm = (float)VoxelSize;
        Job.Config = TerrainConfig;
        if (Key.Level <= FClipmapChunkJob::MaxSettlementLevel)
        {
            Job.SettlementPlan = SettlementPlan;   // copie du pointeur : le job garde SA version du plan
        }
        Job.SealMask = ComputeClipmapSealMask(Key);
        Job.bPackedQuads = IsClipmapBatched(Key.Level);
        if (BrushIndex.IsValid() && BrushIndex->Num() > 0)
        {
            // Pinceaux du chunk : requete dans l'index sur la boite PADDEE (celle de BrushOverlapsChunk),
            // resultat deja en ordre de Seq. Meme filtre final qu'avant : liste identique, sans tout parcourir.
            const int64 Step = (int64)1 << Key.Level;
            const int64 CS64 = ChunkSize;
            const int64 K[3] = { Key.Coord.X, Key.Coord.Y, Key.Coord.Z };
            int64 Min[3], Max[3];
            for (int32 Axis = 0; Axis < 3; ++Axis)
            {
                Min[Axis] = (K[Axis] * CS64 - 1) * Step;
                Max[Axis] = (K[Axis] * CS64 + CS64) * Step;
            }
            TArray<int32> OpIndices;
            BrushIndex->QueryBox(Min, Max, OpIndices);
            for (const int32 OpIndex : OpIndices)
            {
                const FVoxelBrushOp& Op = BrushIndex->GetOp(OpIndex);
                if (FClipmapChunkGen::BrushOverlapsChunk(Op, Key, ChunkSize))
                {
                    Job.BrushOps.Add(Op);
                }
            }
        }

        const int32 Slot = ClipmapFreeGenSlots.Pop(EAllowShrinking::No);
        Job.GenSlot = Slot;
        TSharedPtr<FTerrainGenerator, ESPMode::ThreadSafe> Gen = ClipmapGenSlots[Slot];
        ++ClipmapJobsInFlight;

        // Ne capture JAMAIS this : l'acteur peut disparaitre pendant le job.
        Async(EAsyncExecution::ThreadPool,
            [Gen, Queue = ClipmapChunkResultQueue, Job = MoveTemp(Job)]() mutable
            {
                FClipmapChunkResult Res;
                FClipmapChunkGen::Run(Job, *Gen, Res);
                Queue->Enqueue(MoveTemp(Res));
            });
    }
}

void AChunckManager::ProcessClipmapJobResults()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_ProcessClipmapJobResults);

    if (!ClipmapChunkResultQueue.IsValid())
    {
        return;
    }
    if (ClipmapWindowJobs.Num() < GClipMaxLevels)
    {
        ClipmapWindowJobs.SetNumZeroed(GClipMaxLevels);
        ClipmapWindowGenMs.SetNumZeroed(GClipMaxLevels);
        ClipmapWindowMeshMs.SetNumZeroed(GClipMaxLevels);
    }

    FClipmapChunkResult Res;
    int32 Applied = 0;
    while (Applied < ClipmapMaxApplyPerFrame && ClipmapChunkResultQueue->Dequeue(Res))
    {
        if (Res.GenSlot != INDEX_NONE)
        {
            ClipmapFreeGenSlots.Add(Res.GenSlot);
        }
        ClipmapJobsInFlight = FMath::Max(0, ClipmapJobsInFlight - 1);

        if (!Res.bValid)
        {
            if (ClipmapActive.Contains(Res.Key) && !ClipmapPendingSet.Contains(Res.Key))
            {
                ClipmapPendingSet.Add(Res.Key);
                ClipmapPending.Insert(Res.Key, 0);   // en tete = servi en dernier
            }
            continue;
        }

        // c mesure : moyenne glissante (gen + mesh) de TOUS les jobs, meme perimes (ils ont coute).
        const double CostMs = Res.GenMs + Res.MeshMs;
        ClipmapChunkCostEmaMs = (ClipmapChunkCostEmaMs < 0.0)
            ? CostMs
            : ClipmapChunkCostEmaMs + 0.05 * (CostMs - ClipmapChunkCostEmaMs);

        if (ClipmapWindowJobs.IsValidIndex(Res.Key.Level))
        {
            ++ClipmapWindowJobs[Res.Key.Level];
            ClipmapWindowGenMs[Res.Key.Level] += Res.GenMs;
            ClipmapWindowMeshMs[Res.Key.Level] += Res.MeshMs;
        }

        // Perime : chunk retire, ou retouche par un pinceau depuis le lancement du job.
        if (!ClipmapActive.Contains(Res.Key) || ClipmapVersions.FindRef(Res.Key) != Res.Version)
        {
            continue;
        }

        // Lance sous d'autres reglages de regroupement (ne devrait pas arriver : le rendu est relance) -> refait.
        if (Res.bPackedQuads != IsClipmapBatched(Res.Key.Level))
        {
            if (!ClipmapPendingSet.Contains(Res.Key))
            {
                ClipmapPendingSet.Add(Res.Key);
                ClipmapPending.Add(Res.Key);
                bClipmapPendingDirtySort = true;
            }
            continue;
        }
        if (Res.bPackedQuads)
        {
            ApplyClipmapBatchedQuads(Res.Key, MoveTemp(Res.PackedQuads));   // affiche quand son bloc sera reassemble
        }
        else
        {
            ApplyClipmapMesh(Res.Key, MoveTemp(Res.Mesh));
        }
        SetClipmapQuads(Res.Key, ClipmapComponents.Contains(Res.Key) ? Res.QuadCount : 0);   // vide -> pas de composant
        ClipmapBuiltSeal.Add(Res.Key, Res.SealMask);
        // L'ensemble desire a pu bouger pendant le job : ce mesh manque peut-etre d'un mur.
        if ((ComputeClipmapSealMask(Res.Key) & ~Res.SealMask) != 0)
        {
            RequeueClipmapForSeal(Res.Key);
        }
        ++Applied;
    }
}

void AChunckManager::ProcessClipmapReleases(double Now, const FIntVector& P0, int32 NumLevels)
{
    if (ClipmapPendingRelease.Num() == 0)
    {
        return;
    }
    // AVANT : on ne liberait que quand TOUTE la file de la clipmap etait vide. En mouvement, elle ne
    // l'est jamais : chaque chunk retire partait au delai (3 s), remplacant pret ou non -> trou devant soi.
    // MAINTENANT : chaque chunk retire part des que SA region est couverte par des chunks affiches.
    int32 Checks = 0;
    for (auto It = ClipmapPendingRelease.CreateIterator(); It; ++It)
    {
        const bool bTimedOut = (Now - It.Value()) > (double)ClipmapReleaseTimeout;
        bool bRelease = bTimedOut;
        if (!bRelease && Checks < ClipmapReleaseChecksPerFrame)
        {
            ++Checks;
            int32 Budget = 64;
            bRelease = IsClipmapRegionCovered(It.Key().Level, It.Key().Coord, P0, NumLevels, Budget);
        }
        if (bRelease)
        {
            ReleaseClipmapComponent(It.Key());
            It.RemoveCurrent();
        }
    }
}

bool AChunckManager::IsClipmapDesiredUpToDate(int32 Level, const FIntVector& P0) const
{
    if (bClipmapBuildInFlight || !ClipmapDesired.bValid)
    {
        return false;
    }
    const int32 R = ClipMapRadius;
    const FIntVector& Pd = ClipmapDesired.PlayerChunk0;
    if (FClipmapRings::ComputeLevelOrigin(Pd, Level, R) != FClipmapRings::ComputeLevelOrigin(P0, Level, R))
    {
        return false;
    }
    return Level <= 0
        || FClipmapRings::ComputeLevelOrigin(Pd, Level - 1, R) == FClipmapRings::ComputeLevelOrigin(P0, Level - 1, R);
}

bool AChunckManager::IsClipmapRegionCovered(int32 Level, const FIntVector& Coord, const FIntVector& P0, int32 NumLevels, int32& Budget) const
{
    if (--Budget < 0)
    {
        return false;   // trop de cles a verifier : on attend (le delai liberera)
    }
    const int32 R = ClipMapRadius;
    const int32 FirstLevel = FMath::Max(ClipmapFinestLevel, ClipmapRenderMinLevel);
    const int32 LastLevel = FMath::Min(NumLevels - 1, ClipmapRenderMaxLevel);

    if (Level > LastLevel)
    {
        return true;    // au-dela de la vue : personne ne remplace, rien a attendre
    }
    if (Level < FirstLevel)
    {
        // Niveau plus fin que ceux affiches (le niveau le plus fin a grossi avec la vitesse) : son parent couvre.
        return IsClipmapRegionCovered(Level + 1, FClipmapRings::Chunk0ToLevel(Coord, 1), P0, NumLevels, Budget);
    }

    const FIntVector O = FClipmapRings::ComputeLevelOrigin(P0, Level, R);
    const bool bInBox = Coord.X >= O.X && Coord.X < O.X + 2 * R
                     && Coord.Y >= O.Y && Coord.Y < O.Y + 2 * R
                     && Coord.Z >= O.Z && Coord.Z < O.Z + 2 * R;
    const bool bFullBox = (Level == ClipmapFinestLevel && bClipmapFinestFullBox);
    const bool bInRing = bFullBox ? bInBox : FClipmapRings::IsInRing(Level, Coord, P0, R);

    if (bInRing)
    {
        // Ce niveau couvre la region : son chunk doit etre affiche (ou prouve vide par un ensemble a jour).
        const FClipChunkKey K(Level, Coord);
        if (ClipmapReady.Contains(K))
        {
            return true;
        }
        if (ClipmapActive.Contains(K))
        {
            return false;   // voulu, pas encore affiche
        }
        return IsClipmapDesiredUpToDate(Level, P0);   // elimine (air, plein) si a jour ; sinon il va arriver
    }
    if (bInBox)
    {
        // Dans le trou : les 8 enfants du niveau plus fin, ou la boite LOD0 sous le niveau le plus fin.
        if (Level - 1 < FirstLevel)
        {
            return !bClipmapReplaceClusters || IsLOD0FootprintReady(FClipChunkKey(Level, Coord), P0);
        }
        for (int32 K = 0; K < 8; ++K)
        {
            const FIntVector Child(Coord.X * 2 + (K & 1), Coord.Y * 2 + ((K >> 1) & 1), Coord.Z * 2 + ((K >> 2) & 1));
            if (!IsClipmapRegionCovered(Level - 1, Child, P0, NumLevels, Budget))
            {
                return false;
            }
        }
        return true;
    }
    // Hors de la boite : le parent (niveau plus grossier) couvre.
    return IsClipmapRegionCovered(Level + 1, FClipmapRings::Chunk0ToLevel(Coord, 1), P0, NumLevels, Budget);
}

// ----------------------------------------------------------------------------
//  Composants
// ----------------------------------------------------------------------------
void AChunckManager::ApplyClipmapMesh(const FClipChunkKey& Key, FChunckMeshData&& Mesh)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_ApplyClipmapMesh);

    URealtimeMeshComponent* RMC = ClipmapComponents.FindRef(Key);

    // Vide : ne cree pas de composant pour du vide, et rend celui qui existait.
    // Vide ou non, le resultat est "affiche" : le relais LOD0 peut s'appuyer dessus.
    ClipmapReady.Add(Key);

    if (Mesh.bIsEmpty)
    {
        if (RMC)
        {
            ReleaseClipmapComponent(Key);
        }
        return;
    }

    if (!RMC)
    {
        RMC = AcquireClipmapComponent(Key);
        if (!RMC)
        {
            return;
        }
    }

    URealtimeMeshSimple* RealtimeMesh = Cast<URealtimeMeshSimple>(RMC->GetRealtimeMesh());
    if (!RealtimeMesh)
    {
        return;
    }

    // RMC 5.3.2 : jamais de StreamSet vide (gere plus haut), Create puis Update.
    const FRealtimeMeshSectionGroupKey GroupKey = ClipmapGroupKey();
    if (!ClipmapHasGroup.Contains(Key))
    {
        RealtimeMesh->CreateSectionGroup(GroupKey, MoveTemp(Mesh.Streams));
        ClipmapHasGroup.Add(Key);
    }
    else
    {
        RealtimeMesh->UpdateSectionGroup(GroupKey, MoveTemp(Mesh.Streams));
    }
}

URealtimeMeshComponent* AChunckManager::PopOrCreateClipmapComponent()
{
    URealtimeMeshComponent* RMC = nullptr;
    while (!RMC && ClipmapFreeComponents.Num() > 0)
    {
        RMC = ClipmapFreeComponents.Pop(EAllowShrinking::No);
        if (!IsValid(RMC))
        {
            RMC = nullptr;
        }
    }

    if (!RMC)
    {
        RMC = NewObject<URealtimeMeshComponent>(this);
        // Memes reglages que tes clusters (ApplyClusterVolumeMesh).
        // Movable AVANT RegisterComponent : un composant recycle doit pouvoir etre deplace.
        RMC->SetMobility(EComponentMobility::Movable);
        RMC->SetCollisionEnabled(ECollisionEnabled::NoCollision);   // visuel seul
        RMC->bVisibleInRayTracing = false;                          // evite les reconstructions de SBT
        RMC->SetCastShadow(false);                                  // evite les invalidations VSM
        RMC->SetCanEverAffectNavigation(false);                     // 20 000 composants : jamais dans le navmesh
        RMC->RegisterComponent();
        RMC->AttachToComponent(RootComponent, FAttachmentTransformRules::KeepWorldTransform);
        if (URealtimeMeshSimple* NewMesh = RMC->InitializeRealtimeMesh<URealtimeMeshSimple>())
        {
            // Meme materiau que les clusters LOD>0 : rendu coherent entre l'ancien et le nouveau lointain.
            UMaterialInterface* Mat = ClusterMaterial ? ClusterMaterial.Get() : VoxelMaterial.Get();
            NewMesh->SetupMaterialSlot(0, TEXT("Clip"), Mat);
        }
        ClipmapAllComponents.Add(RMC);
    }
    return RMC;
}

URealtimeMeshComponent* AChunckManager::AcquireClipmapComponent(const FClipChunkKey& Key)
{
    const double ChunkWorldCm = (double)ChunkSize * (double)VoxelSize * (double)(1 << Key.Level);

    if (IsClipmapBatched(Key.Level))
    {
        // Le chunk entre dans son bloc ; le composant du bloc est cree au premier membre.
        const FClipChunkKey BlocKey = GetClipmapBlocKey(Key);
        FClipmapBloc& Bloc = ClipmapBlocs.FindOrAdd(BlocKey);
        if (!IsValid(Bloc.Component))
        {
            URealtimeMeshComponent* RMC = PopOrCreateClipmapComponent();
            if (!RMC)
            {
                if (Bloc.Members.Num() == 0)
                {
                    ClipmapBlocs.Remove(BlocKey);
                }
                return nullptr;
            }
            // Origine du BLOC (Bloc.Coord * B = premier chunk du bloc), en double jusqu'au bout.
            RMC->SetWorldLocation(FVector(BlocKey.Coord * ClipmapBatchSizeApplied) * ChunkWorldCm);
            RMC->SetVisibility(true);
            Bloc.Component = RMC;
            Bloc.bHasGroup = false;
            Bloc.bInFlight = false;
            Bloc.Incarnation = ++ClipmapBlocStamp;   // tout resultat d'une vie precedente sera ignore
        }
        bool bAlreadyMember = false;
        Bloc.Members.Add(Key, &bAlreadyMember);
        if (!bAlreadyMember)
        {
            ++ClipmapBatchedChunks;
        }
        ClipmapComponents.Add(Key, Bloc.Component);   // chunk -> composant qui l'affiche
        return Bloc.Component;
    }

    URealtimeMeshComponent* RMC = PopOrCreateClipmapComponent();
    if (!RMC)
    {
        return nullptr;
    }
    // Origine du chunk : en double jusqu'au bout (50 km = 5e6 cm).
    RMC->SetWorldLocation(FVector(Key.Coord) * ChunkWorldCm);
    RMC->SetVisibility(true);

    ClipmapComponents.Add(Key, RMC);
    return RMC;
}

void AChunckManager::ReleaseClipmapComponent(const FClipChunkKey& Key)
{
    ClipmapBuiltSeal.Remove(Key);   // plus de mesh affiche -> plus de murs
    SetClipmapQuads(Key, 0);
    URealtimeMeshComponent* RMC = nullptr;
    const bool bHadGroup = (ClipmapHasGroup.Remove(Key) > 0);
    if (!ClipmapComponents.RemoveAndCopyValue(Key, RMC))
    {
        return;
    }
    if (IsClipmapBatched(Key.Level))
    {
        ReleaseClipmapBatchedChunk(Key);   // le chunk quitte son bloc ; le composant du bloc n'est rendu que s'il est vide
        return;
    }
    if (!IsValid(RMC))
    {
        return;
    }

    if (bHadGroup)
    {
        if (URealtimeMeshSimple* RealtimeMesh = Cast<URealtimeMeshSimple>(RMC->GetRealtimeMesh()))
        {
            RealtimeMesh->RemoveSectionGroup(ClipmapGroupKey());
        }
    }
    RMC->SetVisibility(false);
    ClipmapFreeComponents.Add(RMC);
}

// ----------------------------------------------------------------------------
//  Mesures
// ----------------------------------------------------------------------------
void AChunckManager::TickClipmapRateLog(const FVector& PlayerPos, int32 NumLevels)
{
    // Compteurs en direct : "stat VoxelClipmap" dans la console.
    SET_DWORD_STAT(STAT_VoxelClipComponents, CountClipmapPrimitives());
    SET_DWORD_STAT(STAT_VoxelClipKQuads, (uint32)(ClipmapTotalQuads / 1000));
    SET_DWORD_STAT(STAT_VoxelClipPending, ClipmapPendingSet.Num());
    SET_DWORD_STAT(STAT_VoxelClipInFlight, ClipmapJobsInFlight);

    const double Now = FPlatformTime::Seconds();
    auto ResetWindow = [this, Now, &PlayerPos, NumLevels]()
        {
            ClipmapWindowStart = Now;
            ClipmapWindowStartPos = PlayerPos;
            ClipmapWindowAdded.Init(0, NumLevels);
            ClipmapWindowBuilds = 0;
            ClipmapWindowMsSum = 0.0;
            ClipmapWindowMsMax = 0.0;
            ClipmapWindowJobs.Init(0, GClipMaxLevels);
            ClipmapWindowGenMs.Init(0.0, GClipMaxLevels);
            ClipmapWindowMeshMs.Init(0.0, GClipMaxLevels);
            ClipmapWindowSeals = 0;
        };

    if (ClipmapWindowStart <= 0.0)
    {
        ResetWindow();
        return;
    }
    const double Dt = Now - ClipmapWindowStart;
    if (Dt < (double)ClipmapRateLogPeriod)
    {
        return;
    }

    // --- Ligne 1 : chunks ajoutes / s mesures vs 48*k*v/S_L predits.
    const double SpeedH = FVector::Dist2D(PlayerPos, ClipmapWindowStartPos) / Dt * 0.01;   // m/s
    int32 TotalAdded = 0;
    for (const int32 A : ClipmapWindowAdded)
    {
        TotalAdded += A;
    }
    if (TotalAdded > 0 || SpeedH > 0.5)
    {
        const double S0m = (double)ChunkSize * (double)VoxelSize * 0.01;
        FString Line = FString::Printf(TEXT("CLIP DEBIT | v=%.1f m/s | niveau fin %d | builds %d (moy %.1f ms, max %.1f ms) | %.0f chunks/s | mesure/predit :"),
            SpeedH, ClipmapFinestLevel, ClipmapWindowBuilds,
            ClipmapWindowBuilds > 0 ? ClipmapWindowMsSum / ClipmapWindowBuilds : 0.0,
            ClipmapWindowMsMax, TotalAdded / Dt);
        const int32 NumLogged = FMath::Min(NumLevels, ClipmapWindowAdded.Num());
        for (int32 Level = 0; Level < NumLogged; ++Level)
        {
            double K = 0.0;
            if (ClipmapDesired.Stats.IsValidIndex(Level) && ClipmapDesired.Stats[Level].NonEmptyColumns > 0)
            {
                K = (double)ClipmapDesired.Stats[Level].Kept / (double)ClipmapDesired.Stats[Level].NonEmptyColumns;
            }
            const double SLm = S0m * (double)(1 << Level);
            Line += FString::Printf(TEXT(" L%d %.0f/%.0f"), Level, ClipmapWindowAdded[Level] / Dt, 48.0 * K * SpeedH / SLm);
        }
        UE_LOG(LogTemp, Display, TEXT("%s"), *Line);
    }

    // --- Ligne 2 : cout reel d'un chunk par niveau (c) et etat des files.
    if (bClipmapRenderActive)
    {
        int32 TotalJobs = 0;
        FString PerLevel;
        for (int32 Level = 0; Level < ClipmapWindowJobs.Num(); ++Level)
        {
            const int32 N = ClipmapWindowJobs[Level];
            if (N <= 0)
            {
                continue;
            }
            TotalJobs += N;
            PerLevel += FString::Printf(TEXT(" | L%d n=%d gen %.2f ms mesh %.2f ms"),
                Level, N, ClipmapWindowGenMs[Level] / N, ClipmapWindowMeshMs[Level] / N);
        }
        if (TotalJobs > 0 || ClipmapPendingSet.Num() > 0 || ClipmapDirtyBlocs.Num() > 0)
        {
            UE_LOG(LogTemp, Display,
                TEXT("CLIP JOBS | %.0f jobs/s (dont joints %.0f/s) | attente %d | en vol %d | a liberer %d | primitives %d (libres %d) | blocs %d (a refaire %d, en vol %d)%s"),
                TotalJobs / Dt, ClipmapWindowSeals / Dt, ClipmapPendingSet.Num(), ClipmapJobsInFlight, ClipmapPendingRelease.Num(),
                CountClipmapPrimitives(), ClipmapFreeComponents.Num(), ClipmapBlocs.Num(), ClipmapDirtyBlocs.Num(), ClipmapBlocJobsInFlight, *PerLevel);
        }
    }

    ResetWindow();
}

// ----------------------------------------------------------------------------
//  Niveau le plus fin adaptatif a la vitesse
// ----------------------------------------------------------------------------
void AChunckManager::UpdateClipmapSpeed(const FVector& PlayerPos, double Now)
{
    if (ClipmapSpeedLastTime <= 0.0)
    {
        ClipmapSpeedLastPos = PlayerPos;
        ClipmapSpeedLastTime = Now;
        ClipmapSpeedEma = 0.0;
        return;
    }
    const double Dt = Now - ClipmapSpeedLastTime;
    if (Dt <= 1.0e-4)
    {
        return;
    }

    // 3D : une plongee verticale fait aussi glisser les boites.
    const double Instant = FVector::Dist(PlayerPos, ClipmapSpeedLastPos) * 0.01 / Dt;   // m/s

    // Teleportation (spawn sur, GotoPeak, transmission instantanee) : ce n'est PAS une vitesse.
    // L'integrer gonflait la moyenne (ex. 400 m en 16 ms = 25 000 m/s -> v lissee ~700 m/s) et
    // envoyait le niveau fin a 3 ou 4 : ~11 000 jobs de clipmap en attente pendant des secondes.
    const bool bTeleport = bClipmapSpeedSkipNextSample
        || (ClipmapTeleportSpeed > 0.0f && Instant > (double)ClipmapTeleportSpeed);
    if (bTeleport)
    {
        bClipmapSpeedSkipNextSample = false;
        ++ClipmapTeleportsIgnored;
        if (ClipmapTeleportsIgnored <= 10)
        {
            UE_LOG(LogTemp, Display, TEXT("CLIP VITESSE | saut de %.0f m ignore (teleportation, %.0f m/s sur une frame)"),
                FVector::Dist(PlayerPos, ClipmapSpeedLastPos) * 0.01, Instant);
        }
        ClipmapSpeedLastPos = PlayerPos;
        ClipmapSpeedLastTime = Now;
        return;
    }
    // Lissage exponentiel independant du framerate.
    const double Alpha = 1.0 - FMath::Exp(-Dt / FMath::Max((double)ClipmapSpeedSmoothing, 0.01));
    ClipmapSpeedEma += Alpha * (Instant - ClipmapSpeedEma);

    ClipmapSpeedLastPos = PlayerPos;
    ClipmapSpeedLastTime = Now;
}

void AChunckManager::NotifyPawnTeleported()
{
    bClipmapSpeedSkipNextSample = true;   // consomme par le prochain UpdateClipmapSpeed
}

bool AChunckManager::IsBrushTouchingLOD0Box(const FVoxelBrushOp& Op) const
{
    // Boite englobante de la sphere, +1 voxel (padding du mesher), en voxels.
    const int64 R = (int64)Op.RadiusVoxels + 1;
    const int64 SMin[3] = { (int64)Op.CenterVoxel.X - R, (int64)Op.CenterVoxel.Y - R, (int64)Op.CenterVoxel.Z - R };
    const int64 SMax[3] = { (int64)Op.CenterVoxel.X + R, (int64)Op.CenterVoxel.Y + R, (int64)Op.CenterVoxel.Z + R };
    const int64 Side = (int64)2 * FMath::Max(ClipMapRadius, 1) * ChunkSize;   // cote de la boite, en voxels

    for (const TPair<APawn*, FIntVector>& P : LastPlayerChunks)
    {
        // Meme boite que FDesiredSetBuilder (mode bClipmapBox0).
        const FIntVector OL = FClipmapRings::ComputeLevelOrigin(P.Value, 0, ClipMapRadius);
        const int64 BMin[3] = { (int64)OL.X * ChunkSize, (int64)OL.Y * ChunkSize, (int64)OL.Z * ChunkSize };
        bool bOverlap = true;
        for (int32 A = 0; A < 3; ++A)
        {
            if (SMax[A] < BMin[A] || SMin[A] > BMin[A] + Side - 1)
            {
                bOverlap = false;
                break;
            }
        }
        if (bOverlap)
        {
            return true;
        }
    }
    return false;
}

int32 AChunckManager::GetClipmapJobSlots() const
{
    if (ClipmapMaxJobsInFlight > 0)
    {
        return ClipmapMaxJobsInFlight;
    }
    return FMath::Clamp(FPlatformMisc::NumberOfCoresIncludingHyperthreads(), 4, 48);
}

double AChunckManager::ComputeClipmapVMax(int32 Level) const
{
    // Capacite = jobs en parallele / cout d'un chunk.
    const double CostMs = (ClipmapChunkCostEmaMs > 0.0)
        ? ClipmapChunkCostEmaMs
        : FMath::Max((double)ClipmapDefaultChunkCostMs, 0.01);
    // Un slot sert au plus un job par frame (resultat lu a la frame suivante) : on borne aussi par le FPS.
    const double Dt = FMath::Clamp((double)FApp::GetDeltaTime(), 1.0 / 240.0, 0.5);
    const double PerSlot = FMath::Min(1000.0 / CostMs, 1.0 / Dt);   // jobs/s par slot
    const int32  Slots = (ClipmapGenSlots.Num() > 0) ? ClipmapGenSlots.Num() : GetClipmapJobSlots();
    const double Capacity = (double)FMath::Max(Slots, 1) * PerSlot;   // chunks/s

    // k mesure au niveau L par le dernier build ; valeur par defaut si ce niveau n'est pas calcule.
    double K = (double)ClipmapDefaultK;
    if (ClipmapDesired.Stats.IsValidIndex(Level) && ClipmapDesired.Stats[Level].NonEmptyColumns > 0)
    {
        K = (double)ClipmapDesired.Stats[Level].Kept / (double)ClipmapDesired.Stats[Level].NonEmptyColumns;
    }
    K = FMath::Max(K, 0.5);

    // Demande si L est le plus fin : somme sur l >= L de 48*k*v/S_l ~ 96*k*v/S_L (serie geometrique).
    const double SLm = (double)ChunkSize * (double)VoxelSize * 0.01 * (double)(1 << Level);
    return Capacity * SLm / (96.0 * K);
}

void AChunckManager::UpdateClipmapFinestLevel(double Now, int32 NumLevels)
{
    const int32 OldFinest = ClipmapFinestLevel;
    const bool  bOldFull = bClipmapFinestFullBox;

    if (!bClipmapRenderActive)
    {
        // Debug seul : tous les niveaux calcules.
        ClipmapFinestLevel = 0;
        bClipmapFinestFullBox = false;
        ClipmapRefineSince = 0.0;
        return;
    }

    const int32 MinL = FMath::Clamp(ClipmapRenderMinLevel, 0, NumLevels - 1);
    const int32 MaxL = NumLevels - 1;

    if (ClipmapForcedFinestLevel >= 0)
    {
        ClipmapFinestLevel = FMath::Clamp(ClipmapForcedFinestLevel, MinL, MaxL);
        ClipmapRefineSince = 0.0;
    }
    else if (!bClipmapSpeedAdaptive)
    {
        ClipmapFinestLevel = MinL;
        ClipmapRefineSince = 0.0;
    }
    else
    {
        const double V = ClipmapSpeedEma;

        // Le niveau le plus fin tenable a cette vitesse.
        int32 Target = MaxL;
        for (int32 L = MinL; L <= MaxL; ++L)
        {
            if (V <= ComputeClipmapVMax(L) * (double)ClipmapCoarsenMargin)
            {
                Target = L;
                break;
            }
        }
        const bool bSlow = V < (double)ClipmapMinCoarsenSpeed;
        if (bSlow)
        {
            Target = MinL;   // a pied : la boite LOD0 reste, quoi que dise l'estimation de debit
        }

        int32 Current = FMath::Clamp(ClipmapFinestLevel, MinL, MaxL);
        if (Target > Current)
        {
            // Grossir : IMMEDIATEMENT (un retard = un trou).
            Current = Target;
            ClipmapRefineSince = 0.0;
        }
        else if (Target < Current)
        {
            // Affiner : un niveau a la fois, avec marge et delai (hysteresis anti-oscillation).
            if (bSlow || V <= ComputeClipmapVMax(Current - 1) * (double)ClipmapRefineMargin)
            {
                if (ClipmapRefineSince <= 0.0)
                {
                    ClipmapRefineSince = Now;
                }
                else if (Now - ClipmapRefineSince >= (double)ClipmapRefineDelay)
                {
                    --Current;
                    ClipmapRefineSince = 0.0;
                }
            }
            else
            {
                ClipmapRefineSince = 0.0;
            }
        }
        else
        {
            ClipmapRefineSince = 0.0;
        }
        ClipmapFinestLevel = Current;
    }

    // Au minimum, le trou est couvert par le systeme LOD0 existant : anneau.
    // Au-dessus, plus personne ne couvre le trou : boite pleine (regle de Hoppe).
    bClipmapFinestFullBox = (ClipmapFinestLevel > MinL);

    if (OldFinest != ClipmapFinestLevel || bOldFull != bClipmapFinestFullBox)
    {
        FString VMaxLine;
        for (int32 L = MinL; L <= FMath::Min(MinL + 5, MaxL); ++L)
        {
            VMaxLine += FString::Printf(TEXT(" L%d=%.0f"), L, ComputeClipmapVMax(L));
        }
        UE_LOG(LogTemp, Display,
            TEXT("CLIP VITESSE | niveau fin %d -> %d (%s) | v=%.0f m/s | c=%.2f ms%s | v_max m/s :%s"),
            OldFinest, ClipmapFinestLevel, bClipmapFinestFullBox ? TEXT("boite pleine") : TEXT("anneau"),
            ClipmapSpeedEma,
            ClipmapChunkCostEmaMs > 0.0 ? ClipmapChunkCostEmaMs : (double)ClipmapDefaultChunkCostMs,
            ClipmapChunkCostEmaMs > 0.0 ? TEXT("") : TEXT(" (defaut)"),
            *VMaxLine);
    }
}

// ============================================================================
//  INTEGRATION CLIPMAP <-> LOD0 : passage de relais sans trou
// ============================================================================
//  Regle : "recouvrement plutot que trou". Pendant un relais, les deux representations
//  peuvent etre affichees en meme temps (quelques frames), jamais aucune des deux.
//   - LOD0 -> clipmap : le chunk LOD0 qui sort de la boite 0 attend son remplacant de clipmap.
//   - clipmap -> LOD0 : le chunk de clipmap qui entre dans la boite 0 attend les LOD0 dessous.
//  Les deux attentes sont bornees par un delai : jamais de blocage permanent.
// ============================================================================

bool AChunckManager::FindClipmapCoveringKey(const FIntVector& Coord0, const FIntVector& P0, int32 NumLevels, FClipChunkKey& OutKey) const
{
    const int32 R = ClipMapRadius;
    const int32 FirstLevel = FMath::Max(ClipmapFinestLevel, ClipmapRenderMinLevel);
    const int32 LastLevel = FMath::Min(NumLevels - 1, ClipmapRenderMaxLevel);

    // Les anneaux sont disjoints : au plus UN niveau couvre un point donne. On prend le premier.
    for (int32 Level = FirstLevel; Level <= LastLevel; ++Level)
    {
        const FIntVector C = FClipmapRings::Chunk0ToLevel(Coord0, Level);
        bool bInside = false;
        if (Level == ClipmapFinestLevel && bClipmapFinestFullBox)
        {
            // Niveau le plus fin en boite pleine : pas de trou.
            const FIntVector O = FClipmapRings::ComputeLevelOrigin(P0, Level, R);
            bInside = C.X >= O.X && C.X < O.X + 2 * R
                   && C.Y >= O.Y && C.Y < O.Y + 2 * R
                   && C.Z >= O.Z && C.Z < O.Z + 2 * R;
        }
        else
        {
            bInside = FClipmapRings::IsInRing(Level, C, P0, R);
        }
        if (bInside)
        {
            OutKey = FClipChunkKey(Level, C);
            return true;
        }
    }
    return false;   // hors de la clipmap affichee (au-dela de la distance de vue) : personne ne remplace
}

bool AChunckManager::ShouldDeferLOD0Unload(const FIntVector& Coord0, const FIntVector& P0, int32 NumLevels, double Now)
{
    FClipChunkKey Key;
    if (!FindClipmapCoveringKey(Coord0, P0, NumLevels, Key))
    {
        return false;
    }

    // Debut de l'attente (premiere fois qu'on refuse de decharger ce chunk).
    double* SincePtr = LOD0UnloadDeferSince.Find(Coord0);
    if (!SincePtr)
    {
        SincePtr = &LOD0UnloadDeferSince.Add(Coord0, Now);
    }

    if (Now - *SincePtr > (double)ClipmapHandoffTimeout)
    {
        ++ClipmapHandoffTimeouts;
        if (ClipmapHandoffTimeouts <= 20 || (ClipmapHandoffTimeouts % 500) == 0)
        {
            UE_LOG(LogTemp, Warning, TEXT("CLIP RELAIS | LOD0 (%d,%d,%d) decharge par delai, remplacant L%d (%d,%d,%d) pas pret | total %d"),
                Coord0.X, Coord0.Y, Coord0.Z, Key.Level, Key.Coord.X, Key.Coord.Y, Key.Coord.Z, ClipmapHandoffTimeouts);
        }
        return false;
    }

    // Le remplacant est affiche (ou vide) : relais termine.
    if (ClipmapReady.Contains(Key))
    {
        return false;
    }
    // Le remplacant est voulu mais pas encore affiche : on attend.
    if (ClipmapActive.Contains(Key))
    {
        return true;
    }

    // Ni pret ni actif. Deux cas :
    //  a) l'ensemble desire de la clipmap n'a pas encore suivi le joueur -> le remplacant va arriver ;
    //  b) il est a jour et ce chunk a ete elimine (air ou plein garanti) -> rien a attendre.
    // L'anneau L ne depend que des origines des niveaux L et L-1 (le trou) : on compare celles-la.
    const int32 R = ClipMapRadius;
    bool bUpToDate = !bClipmapBuildInFlight && ClipmapDesired.bValid;
    if (bUpToDate)
    {
        const FIntVector& Pd = ClipmapDesired.PlayerChunk0;
        bUpToDate = FClipmapRings::ComputeLevelOrigin(Pd, Key.Level, R) == FClipmapRings::ComputeLevelOrigin(P0, Key.Level, R);
        if (bUpToDate && Key.Level > 0)
        {
            bUpToDate = FClipmapRings::ComputeLevelOrigin(Pd, Key.Level - 1, R) == FClipmapRings::ComputeLevelOrigin(P0, Key.Level - 1, R);
        }
    }
    return !bUpToDate;
}

bool AChunckManager::IsLOD0FootprintReady(const FClipChunkKey& Key, const FIntVector& P0) const
{
    if (!IsValid(VoxelWorld) || Key.Level <= 0)
    {
        return true;
    }

    // Empreinte du chunk de clipmap en chunks LOD0 : [Coord * 2^L, (Coord + 1) * 2^L[.
    const int32 Scale = 1 << Key.Level;
    const FIntVector FootMin = Key.Coord * Scale;
    const FIntVector FootMax = FootMin + FIntVector(Scale);

    // Boite 0 = la zone que l'ancien systeme couvre en LOD0 (meme calcul que FDesiredSetBuilder).
    const int32 R = ClipMapRadius;
    const FIntVector BoxMin = FClipmapRings::ComputeLevelOrigin(P0, 0, R);
    const FIntVector BoxMax = BoxMin + FIntVector(2 * R);

    const FIntVector Lo(FMath::Max(FootMin.X, BoxMin.X), FMath::Max(FootMin.Y, BoxMin.Y), FMath::Max(FootMin.Z, BoxMin.Z));
    const FIntVector Hi(FMath::Min(FootMax.X, BoxMax.X), FMath::Min(FootMax.Y, BoxMax.Y), FMath::Min(FootMax.Z, BoxMax.Z));
    if (Lo.X >= Hi.X || Lo.Y >= Hi.Y || Lo.Z >= Hi.Z)
    {
        return true;   // aucune partie dans la boite 0 : aucun LOD0 a attendre
    }

    // Gros saut (teleportation) : verifier des milliers de chunks chaque frame couterait cher,
    // et le LOD0 mettra de toute facon longtemps. On laisse le delai liberer.
    const int64 Volume = (int64)(Hi.X - Lo.X) * (int64)(Hi.Y - Lo.Y) * (int64)(Hi.Z - Lo.Z);
    if (Volume > 4096)
    {
        return false;
    }

    // L'ancien ensemble desire n'a pas encore suivi le joueur : des spawns vont arriver.
    if (bDesiredInFlight || bDesiredRequested)
    {
        return false;
    }

    FScopeLock Lock(&VoxelWorld->ChunckMutex);
    for (int32 Z = Lo.Z; Z < Hi.Z; ++Z)
    {
        for (int32 Y = Lo.Y; Y < Hi.Y; ++Y)
        {
            for (int32 X = Lo.X; X < Hi.X; ++X)
            {
                const FIntVector C(X, Y, Z);
                if (PendingSpawnSet.Contains(C))
                {
                    return false;   // voulu, pas encore cree
                }
                const FChunckDataStructure* D = VoxelWorld->Chuncks.Find(C);
                if (!D)
                {
                    continue;       // elimine par l'ensemble desire (air) : rien a afficher
                }
                if (D->LOD != 0 || !D->bIsChunckGenerated || D->Phase != EChunkLODPhase::Stable)
                {
                    return false;   // en generation ou en transition de LOD
                }
                if (DirtyChuncks.Contains(C))
                {
                    return false;   // mesh pas encore demande
                }
                const AVoxelChunck* Actor = D->VoxelChunck.Get();
                if (IsValid(Actor) && Actor->bIsQueued)
                {
                    return false;   // mesh en cours de calcul
                }
            }
        }
    }
    return true;
}

// ============================================================================
//  JOINTURES ENTRE NIVEAUX : murs de bordure (equivalent voxel des "jupes")
// ============================================================================
//  Une fissure apparait a la frontiere entre deux niveaux parce que leurs surfaces
//  n'ont pas la meme hauteur (echantillonnage 2x plus grossier d'un cote). On ferme
//  donc, de CHAQUE cote, la face de chunk tournee vers un autre niveau : quel que soit
//  le cote le plus haut, son mur bouche le vide.
// ============================================================================

bool AChunckManager::IsClipmapSameLevelShown(int32 Level, const FIntVector& Coord) const
{
    // Forme des niveaux = celle du DERNIER ensemble desire applique (celui de ClipmapActive).
    const FClipmapDesiredResult& D = ClipmapDesired;
    const int32 R = ClipMapRadius;

    if (Level < D.FinestLevel)
    {
        return false;
    }
    if (Level == D.FinestLevel && D.bFinestFullBox)
    {
        const FIntVector O = FClipmapRings::ComputeLevelOrigin(D.PlayerChunk0, Level, R);
        return Coord.X >= O.X && Coord.X < O.X + 2 * R
            && Coord.Y >= O.Y && Coord.Y < O.Y + 2 * R
            && Coord.Z >= O.Z && Coord.Z < O.Z + 2 * R;
    }
    return FClipmapRings::IsInRing(Level, Coord, D.PlayerChunk0, R);
}

uint8 AChunckManager::ComputeClipmapSealMask(const FClipChunkKey& Key) const
{
    if (!bClipmapSealBorders)
    {
        return 0;
    }
    if (bClipmapSealAllFaces || !ClipmapDesired.bValid)
    {
        return 0x3F;   // les 6 faces : sur sans connaitre la forme des niveaux
    }
    uint8 Mask = 0;
    for (int32 Face = 0; Face < 6; ++Face)
    {
        // Voisin hors de CE niveau = trou (niveau plus fin / LOD0) ou exterieur (niveau plus grossier).
        if (!IsClipmapSameLevelShown(Key.Level, Key.Coord + Dirs[Face]))
        {
            Mask |= (uint8)(1 << Face);
        }
    }
    return Mask;
}

void AChunckManager::RequeueClipmapForSeal(const FClipChunkKey& Key)
{
    if (!ClipmapActive.Contains(Key) || ClipmapPendingSet.Contains(Key))
    {
        return;
    }
    // L'ancien mesh RESTE affiche (et reste "pret" pour le relais LOD0) jusqu'au nouveau.
    // Pas d'increment de version ici : DispatchClipmapJobs le fera, et perimera un job en vol.
    ClipmapPendingSet.Add(Key);
    ClipmapPending.Add(Key);
    bClipmapPendingDirtySort = true;   // re-tri par distance : les joints proches passent d'abord
    ++ClipmapWindowSeals;
}

void AChunckManager::SealClipmapAfterShapeChange(bool bOldValid, const FIntVector& OldP0, int32 OldFinest, bool bOldFullBox)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_SealClipmapAfterShapeChange);

    if (!bOldValid || !bClipmapSealBorders || bClipmapSealAllFaces)
    {
        return;   // premier build (tout est neuf), pas de murs, ou murs deja partout
    }

    // La forme du niveau L ne depend que de : son origine, celle du niveau L-1 (le trou)
    // et son mode (vide / anneau / boite pleine). Si rien de ca n'a bouge, ses masques sont bons.
    const int32 R = ClipMapRadius;
    const FClipmapDesiredResult& D = ClipmapDesired;
    const int32 NumLevels = FMath::Min(D.KeptPerLevel.Num(), 30);   // Chunk0ToLevel exige L < 31

    auto Mode = [](int32 Level, int32 Finest, bool bFullBox) -> int32
        {
            return (Level < Finest) ? 0 : ((Level == Finest && bFullBox) ? 2 : 1);
        };

    bool bChanged[32] = {};
    bool bAnyChanged = false;
    for (int32 Level = 0; Level < NumLevels; ++Level)
    {
        bool bDiff = Mode(Level, OldFinest, bOldFullBox) != Mode(Level, D.FinestLevel, D.bFinestFullBox)
            || FClipmapRings::ComputeLevelOrigin(OldP0, Level, R) != FClipmapRings::ComputeLevelOrigin(D.PlayerChunk0, Level, R);
        if (!bDiff && Level > 0)
        {
            bDiff = FClipmapRings::ComputeLevelOrigin(OldP0, Level - 1, R) != FClipmapRings::ComputeLevelOrigin(D.PlayerChunk0, Level - 1, R);
        }
        bChanged[Level] = bDiff;
        bAnyChanged |= bDiff;
    }
    if (!bAnyChanged)
    {
        return;
    }

    // On revoit TOUS les meshes affiches des niveaux changes, et pas seulement les voisins des
    // chunks retires : un voisin elimine (air / plein garanti) n'apparait jamais dans Removed,
    // et un chunk revenu avant liberation garde un masque calcule sur une forme perimee.
    for (const TPair<FClipChunkKey, uint8>& P : ClipmapBuiltSeal)
    {
        const int32 Level = P.Key.Level;
        if (Level < 0 || Level >= NumLevels || !bChanged[Level])
        {
            continue;
        }
        if ((ComputeClipmapSealMask(P.Key) & ~P.Value) != 0)
        {
            RequeueClipmapForSeal(P.Key);   // ne modifie pas ClipmapBuiltSeal : iteration sure
        }
    }
}

// ============================================================================
//  MESURE DU RENDU : ou part le cout de la clipmap ?
// ============================================================================
//  Chaque composant = une primitive (proxy, visibilite, draw calls). Chaque quad = 2 triangles.
//  Ces deux nombres, par niveau, disent si la suite est de REGROUPER (trop de composants)
//  ou d'ALLEGER (trop de triangles), avant d'ecrire une ligne de plus.
// ============================================================================

void AChunckManager::SetClipmapQuads(const FClipChunkKey& Key, int32 Quads)
{
    if (const int32* Old = ClipmapQuads.Find(Key))
    {
        ClipmapTotalQuads -= *Old;
    }
    if (Quads > 0)
    {
        ClipmapQuads.Add(Key, Quads);
        ClipmapTotalQuads += Quads;
    }
    else
    {
        ClipmapQuads.Remove(Key);
    }
}

void AChunckManager::DumpClipmapRenderStats()
{
    constexpr int32 MaxL = 32;
    int32 Active[MaxL] = {};
    int32 Comps[MaxL] = {};     // PRIMITIVES : composants reels (chunk seul ou bloc) = draw calls par passe
    int32 Meshes[MaxL] = {};    // chunks dont le mesh est affiche
    int64 Quads[MaxL] = {};

    for (const FClipChunkKey& K : ClipmapActive)
    {
        if (K.Level >= 0 && K.Level < MaxL) ++Active[K.Level];
    }
    for (const TPair<FClipChunkKey, URealtimeMeshComponent*>& P : ClipmapComponents)
    {
        if (P.Key.Level < 0 || P.Key.Level >= MaxL) continue;
        ++Meshes[P.Key.Level];
        if (!IsClipmapBatched(P.Key.Level)) ++Comps[P.Key.Level];   // seul dans son composant
    }
    for (const TPair<FClipChunkKey, FClipmapBloc>& P : ClipmapBlocs)
    {
        if (P.Key.Level >= 0 && P.Key.Level < MaxL) ++Comps[P.Key.Level];   // un bloc = une primitive = un buffer
    }
    for (const TPair<FClipChunkKey, int32>& P : ClipmapQuads)
    {
        if (P.Key.Level >= 0 && P.Key.Level < MaxL) Quads[P.Key.Level] += P.Value;
    }

    // Format du mesher : position 12 o + tangentes 8 o + UV half 4 o + couleur 4 o = 28 o par sommet,
    // 4 sommets par quad, index uint32 : 6 par quad. Estimation GPU, hors copie CPU eventuelle de RMC.
    constexpr int64 BytesPerQuad = 4 * 28 + 6 * 4;
    const double S0m = (double)ChunkSize * (double)VoxelSize * 0.01;

    UE_LOG(LogTemp, Display, TEXT("CLIP STATS | ---- rendu de la clipmap, par niveau ----"));
    int32 TotalActive = 0, TotalComps = 0;
    int64 TotalQuads = 0;
    for (int32 L = 0; L < MaxL; ++L)
    {
        if (Active[L] == 0 && Meshes[L] == 0)
        {
            continue;
        }
        TotalActive += Active[L];
        TotalComps += Comps[L];
        TotalQuads += Quads[L];
        UE_LOG(LogTemp, Display,
            TEXT("CLIP STATS | L%2d%s | chunk %8.1f m | actifs %6d | meshes %6d | primitives %6d | quads %9lld (%6.0f / mesh) | ~%7.1f Mo"),
            L, IsClipmapBatched(L) ? TEXT("*") : TEXT(" "), S0m * (double)(1 << L), Active[L], Meshes[L], Comps[L], Quads[L],
            Meshes[L] > 0 ? (double)Quads[L] / (double)Meshes[L] : 0.0,
            (double)(Quads[L] * BytesPerQuad) / (1024.0 * 1024.0));
    }

    // Acteurs LOD0 (l'autre grande source de primitives quand la clipmap remplace les clusters).
    int32 LOD0Actors = 0;
    if (IsValid(VoxelWorld))
    {
        FScopeLock Lock(&VoxelWorld->ChunckMutex);
        for (const TPair<FIntVector, FChunckDataStructure>& P : VoxelWorld->Chuncks)
        {
            if (P.Value.LOD == 0 && P.Value.VoxelChunck.IsValid())
            {
                ++LOD0Actors;
            }
        }
    }

    UE_LOG(LogTemp, Display,
        TEXT("CLIP STATS | TOTAL (* = regroupe) | actifs %d | primitives %d (pool libre %d) | quads %lld = %.1f M triangles | ~%.1f Mo"),
        TotalActive, TotalComps, ClipmapFreeComponents.Num(), TotalQuads, (double)TotalQuads * 2.0 / 1.0e6,
        (double)(TotalQuads * BytesPerQuad) / (1024.0 * 1024.0));
    UE_LOG(LogTemp, Display,
        TEXT("CLIP STATS | primitives voxel = %d composants clipmap + %d acteurs LOD0 = %d (clusters non comptes)"),
        TotalComps, LOD0Actors, TotalComps + LOD0Actors);
    UE_LOG(LogTemp, Display,
        TEXT("CLIP STATS | blocs %d (a refaire %d, en vol %d) | cache de quads %lld = ~%.1f Mo CPU"),
        ClipmapBlocs.Num(), ClipmapDirtyBlocs.Num(), ClipmapBlocJobsInFlight, ClipmapCachedQuads,
        (double)(ClipmapCachedQuads * (int64)sizeof(uint64)) / (1024.0 * 1024.0));
}

// --- Commande console : Voxel.Clipmap.Stats (le monde est celui du viewport ou la commande est tapee)
static void ClipmapStatsFromConsole(UWorld* World)
{
    if (!World)
    {
        return;
    }
    int32 Found = 0;
    for (TActorIterator<AChunckManager> It(World); It; ++It)
    {
        It->DumpClipmapRenderStats();
        ++Found;
    }
    if (Found == 0)
    {
        UE_LOG(LogTemp, Warning, TEXT("CLIP STATS | aucun AChunckManager dans ce monde"));
    }
}

static FAutoConsoleCommandWithWorld GClipmapStatsCommand(
    TEXT("Voxel.Clipmap.Stats"),
    TEXT("Tableau par niveau : chunks actifs, composants, quads, memoire GPU estimee ; acteurs LOD0."),
    FConsoleCommandWithWorldDelegate::CreateStatic(&ClipmapStatsFromConsole));
// ============================================================================
//  REGROUPEMENT DES NIVEAUX LOINTAINS : un bloc = un composant = un buffer = un draw call
// ============================================================================
//  1) Un job de chunk regroupe rend ses quads compresses (8 octets par quad, coordonnees locales).
//  2) Ils sont gardes en cache (partages, jamais modifies) et le bloc est marque "a refaire".
//  3) Un thread du pool ecrit les quads de TOUS les membres dans UN mesh (BuildMeshFromPackedQuads).
//  4) Le game thread envoie ce mesh au composant du bloc (un seul section group).
//  Une modification ne regenere donc qu'UN chunk ; le bloc n'est que reecrit.
// ============================================================================

bool AChunckManager::IsClipmapBatched(int32 Level) const
{
    return bClipmapBatchApplied && Level >= ClipmapBatchMinLevelApplied;
}

FClipChunkKey AChunckManager::GetClipmapBlocKey(const FClipChunkKey& Key) const
{
    const int64 B = ClipmapBatchSizeApplied;
    return FClipChunkKey(Key.Level, FIntVector(
        (int32)ClipFloorDiv64(Key.Coord.X, B),
        (int32)ClipFloorDiv64(Key.Coord.Y, B),
        (int32)ClipFloorDiv64(Key.Coord.Z, B)));
}

FVector3f AChunckManager::GetClipmapMeshOffset(const FClipChunkKey& Key) const
{
    // Position du chunk DANS son bloc, en chunks (0..B-1 par axe, division vers -infini), puis en cm.
    const FIntVector Local = Key.Coord - GetClipmapBlocKey(Key).Coord * ClipmapBatchSizeApplied;
    const float ChunkCm = (float)ChunkSize * (float)VoxelSize * (float)(1 << Key.Level);
    return FVector3f((float)Local.X, (float)Local.Y, (float)Local.Z) * ChunkCm;
}

int32 AChunckManager::CountClipmapPrimitives() const
{
    // Chunks affiches seuls + blocs. (ClipmapComponents compte les CHUNKS affiches, pas les composants.)
    return ClipmapComponents.Num() - ClipmapBatchedChunks + ClipmapBlocs.Num();
}

void AChunckManager::MarkClipmapBlocDirty(const FClipChunkKey& BlocKey)
{
    if (FClipmapBloc* Bloc = ClipmapBlocs.Find(BlocKey))
    {
        Bloc->Version = ++ClipmapBlocStamp;   // un assemblage en vol est desormais un etat intermediaire
        ClipmapDirtyBlocs.Add(BlocKey);
    }
}

void AChunckManager::ApplyClipmapBatchedQuads(const FClipChunkKey& Key, TArray<uint64>&& Quads)
{
    if (Quads.Num() == 0)
    {
        // Rien a afficher : "pret" tout de suite. S'il etait dans son bloc, il en sort.
        ClipmapReady.Add(Key);
        if (ClipmapComponents.Contains(Key))
        {
            ReleaseClipmapComponent(Key);
        }
        return;
    }

    if (!ClipmapComponents.Contains(Key) && !AcquireClipmapComponent(Key))
    {
        return;
    }

    if (const TSharedPtr<const TArray<uint64>, ESPMode::ThreadSafe>* Old = ClipmapChunkQuads.Find(Key))
    {
        if (Old->IsValid())
        {
            ClipmapCachedQuads -= (*Old)->Num();
        }
    }
    ClipmapCachedQuads += Quads.Num();
    // TSharedRef<T> -> TSharedPtr<const T> : plus personne ne peut modifier ces quads, un thread peut les lire.
    TSharedPtr<const TArray<uint64>, ESPMode::ThreadSafe> Shared = MakeShared<TArray<uint64>, ESPMode::ThreadSafe>(MoveTemp(Quads));
    ClipmapChunkQuads.Add(Key, Shared);

    // "Pret" seulement quand le bloc reassemble AVEC ce contenu sera affiche (ProcessClipmapBlocs).
    MarkClipmapBlocDirty(GetClipmapBlocKey(Key));
}

void AChunckManager::ReleaseClipmapBatchedChunk(const FClipChunkKey& Key)
{
    if (const TSharedPtr<const TArray<uint64>, ESPMode::ThreadSafe>* Old = ClipmapChunkQuads.Find(Key))
    {
        if (Old->IsValid())
        {
            ClipmapCachedQuads -= (*Old)->Num();
        }
        ClipmapChunkQuads.Remove(Key);
    }

    const FClipChunkKey BlocKey = GetClipmapBlocKey(Key);
    FClipmapBloc* Bloc = ClipmapBlocs.Find(BlocKey);
    if (!Bloc)
    {
        return;
    }
    if (Bloc->Members.Remove(Key) > 0)
    {
        ClipmapBatchedChunks = FMath::Max(0, ClipmapBatchedChunks - 1);
    }
    if (Bloc->Members.Num() > 0)
    {
        // Recouvrement plutot que trou : l'ancien mesh du bloc (avec ce chunk) reste affiche jusqu'au nouveau.
        MarkClipmapBlocDirty(BlocKey);
        return;
    }

    // Dernier membre parti : le composant du bloc retourne au pool. Un assemblage en vol sera ignore.
    URealtimeMeshComponent* RMC = Bloc->Component;
    const bool bHadGroup = Bloc->bHasGroup;
    ClipmapBlocs.Remove(BlocKey);
    ClipmapDirtyBlocs.Remove(BlocKey);
    if (!IsValid(RMC))
    {
        return;
    }
    if (bHadGroup)
    {
        if (URealtimeMeshSimple* RealtimeMesh = Cast<URealtimeMeshSimple>(RMC->GetRealtimeMesh()))
        {
            RealtimeMesh->RemoveSectionGroup(ClipmapGroupKey());
        }
    }
    RMC->SetVisibility(false);
    ClipmapFreeComponents.Add(RMC);
}

void AChunckManager::ProcessClipmapBlocs()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_ProcessClipmapBlocs);

    if (!ClipmapBlocResultQueue.IsValid())
    {
        return;
    }

    // 1) Resultats : un mesh par bloc, un seul section group.
    FClipmapBlocResult Res;
    int32 Applied = 0;
    while (Applied < ClipmapMaxBlocApplyPerFrame && ClipmapBlocResultQueue->Dequeue(Res))
    {
        ClipmapBlocJobsInFlight = FMath::Max(0, ClipmapBlocJobsInFlight - 1);

        FClipmapBloc* Bloc = ClipmapBlocs.Find(Res.Bloc);
        if (!Bloc || Bloc->Incarnation != Res.Incarnation)
        {
            continue;   // bloc libere (ou recree) depuis le lancement : resultat d'une autre vie
        }
        Bloc->bInFlight = false;

        URealtimeMeshSimple* RealtimeMesh = IsValid(Bloc->Component)
            ? Cast<URealtimeMeshSimple>(Bloc->Component->GetRealtimeMesh()) : nullptr;
        if (RealtimeMesh)
        {
            // RMC 5.3.2 : jamais de StreamSet vide (on retire le groupe a la place).
            if (Res.Mesh.bIsEmpty)
            {
                if (Bloc->bHasGroup)
                {
                    RealtimeMesh->RemoveSectionGroup(ClipmapGroupKey());
                    Bloc->bHasGroup = false;
                }
            }
            else if (!Bloc->bHasGroup)
            {
                RealtimeMesh->CreateSectionGroup(ClipmapGroupKey(), MoveTemp(Res.Mesh.Streams));
                Bloc->bHasGroup = true;
            }
            else
            {
                RealtimeMesh->UpdateSectionGroup(ClipmapGroupKey(), MoveTemp(Res.Mesh.Streams));
            }
        }
        ++Applied;

        if (Res.Version == Bloc->Version)
        {
            // Rien n'a change depuis le lancement : le mesh affiche contient EXACTEMENT les membres actuels.
            for (const FClipChunkKey& K : Bloc->Members)
            {
                if (ClipmapActive.Contains(K))
                {
                    ClipmapReady.Add(K);
                }
            }
        }
        else
        {
            // Modifie pendant l'assemblage : le mesh applique est un etat intermediaire, on refait.
            ClipmapDirtyBlocs.Add(Res.Bloc);
        }
    }

    // 2) Lancements : un assemblage par bloc a la fois, sans jamais capturer this.
    if (ClipmapDirtyBlocs.Num() == 0 || ClipmapBlocJobsInFlight >= ClipmapMaxBlocJobsInFlight)
    {
        return;
    }
    TArray<FClipChunkKey> Done;
    for (const FClipChunkKey& BlocKey : ClipmapDirtyBlocs)
    {
        if (ClipmapBlocJobsInFlight >= ClipmapMaxBlocJobsInFlight)
        {
            break;
        }
        FClipmapBloc* Bloc = ClipmapBlocs.Find(BlocKey);
        if (!Bloc)
        {
            Done.Add(BlocKey);
            continue;
        }
        if (Bloc->bInFlight)
        {
            continue;   // reste "a refaire" : relance au retour du resultat en cours
        }

        TArray<FClipmapBlocPart> Parts;
        Parts.Reserve(Bloc->Members.Num());
        for (const FClipChunkKey& K : Bloc->Members)
        {
            const TSharedPtr<const TArray<uint64>, ESPMode::ThreadSafe>* Quads = ClipmapChunkQuads.Find(K);
            if (!Quads || !Quads->IsValid())
            {
                continue;
            }
            FClipmapBlocPart& Part = Parts.AddDefaulted_GetRef();
            Part.Quads = *Quads;                     // partage : aucune copie de quads
            Part.Offset = GetClipmapMeshOffset(K);
        }

        const float EVS = (float)VoxelSize * (float)(1 << BlocKey.Level);
        Bloc->bInFlight = true;
        ++ClipmapBlocJobsInFlight;
        Done.Add(BlocKey);

        Async(EAsyncExecution::ThreadPool,
            [Queue = ClipmapBlocResultQueue, BlocKey, Incarnation = Bloc->Incarnation, Version = Bloc->Version,
             EVS, Parts = MoveTemp(Parts)]() mutable
            {
                const double T0 = FPlatformTime::Seconds();
                FClipmapBlocResult Out;
                Out.Bloc = BlocKey;
                Out.Incarnation = Incarnation;
                Out.Version = Version;
                AChunckManager::BuildMeshFromPackedQuads(Out.Mesh, Parts, EVS, &Out.QuadCount);
                Out.Ms = (FPlatformTime::Seconds() - T0) * 1000.0;
                Queue->Enqueue(MoveTemp(Out));
            });
    }
    for (const FClipChunkKey& K : Done)
    {
        ClipmapDirtyBlocs.Remove(K);
    }
}
// ============================================================================
//  PINCEAUX : l'index est la source de verite
// ============================================================================

void AChunckManager::CollectBrushOpsForChunk(const FIntVector& ChunkCoord, TArray<FVoxelBrushOp>& OutOps) const
{
    OutOps.Reset();
    if (!BrushIndex.IsValid() || BrushIndex->Num() == 0)
    {
        return;
    }
    const int64 Min[3] = { (int64)ChunkCoord.X * ChunkSize, (int64)ChunkCoord.Y * ChunkSize, (int64)ChunkCoord.Z * ChunkSize };
    const int64 Max[3] = { Min[0] + ChunkSize - 1, Min[1] + ChunkSize - 1, Min[2] + ChunkSize - 1 };
    TArray<int32> Indices;
    BrushIndex->QueryBox(Min, Max, Indices);   // deja en ordre de Seq
    for (const int32 Index : Indices)
    {
        const FVoxelBrushOp& Op = BrushIndex->GetOp(Index);
        // Meme selection que l'ancien calque : la SPHERE touche la boite du chunk.
        if (FVoxelBrushIndex::SphereTouchesBox(Op, Min, Max))
        {
            OutOps.Add(Op);
        }
    }
}

bool AChunckManager::HasBrushOpTouchingChunk(const FIntVector& ChunkCoord, bool bAdditiveOnly) const
{
    if (!BrushIndex.IsValid() || BrushIndex->Num() == 0)
    {
        return false;
    }
    const int64 Min[3] = { (int64)ChunkCoord.X * ChunkSize, (int64)ChunkCoord.Y * ChunkSize, (int64)ChunkCoord.Z * ChunkSize };
    const int64 Max[3] = { Min[0] + ChunkSize - 1, Min[1] + ChunkSize - 1, Min[2] + ChunkSize - 1 };
    return BrushIndex->AnyInBox(Min, Max, bAdditiveOnly);
}

// ============================================================================
//  SOL ANALYTIQUE : le sol d'apres les DONNEES, sans aucun mesh
// ============================================================================
//  Un PNJ a 200 m, un joueur sur un serveur dont le mesh n'est pas encore construit :
//  la collision physique n'existe pas, mais le terrain, lui, existe (generateur + pinceaux + editions).
//  GAME THREAD seulement : utilise le generateur du manager.
// ============================================================================

void AChunckManager::ComputeColumnMaterials(int32 X, int32 Y, int32 ZMin, int32 ZMax,
    FVoxelColumnMaterials& OutMaterials, FVoxelColumnCache* Cache) const
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_ComputeColumnMaterials);

    OutMaterials.Reset();
    if (ZMax < ZMin)
    {
        return;
    }
    const int32 Count = ZMax - ZMin + 1;
    OutMaterials.SetNumZeroed(Count);
    if (!TerrainGenerator.IsReady())
    {
        return;
    }

    // 1) Generateur. La hauteur et la province (le bruit 2D, le gros du cout) UNE fois par colonne,
    //    et pas du tout si la colonne est la meme qu'a l'appel precedent (cache de l'appelant).
    float Height = 0.0f;
    FTerrainColumnGeology Geology;
    const void* ConfigKey = TerrainGenerator.GetConfig();
    if (Cache && Cache->bValid && Cache->X == X && Cache->Y == Y && Cache->ConfigKey == ConfigKey)
    {
        Height = Cache->Height;
        Geology = Cache->Geology;
    }
    else
    {
        Height = TerrainGenerator.ComputeHeight((float)X, (float)Y);
        Geology = TerrainGenerator.ComputeColumnGeology((float)X, (float)Y);
        if (Cache)
        {
            Cache->bValid = true;
            Cache->X = X;
            Cache->Y = Y;
            Cache->Height = Height;
            Cache->Geology = Geology;
            Cache->ConfigKey = ConfigKey;
        }
    }
    for (int32 i = 0; i < Count; ++i)
    {
        OutMaterials[i] = TerrainGenerator.MaterialIdAt(Geology, Height, X, Y, ZMin + i, 0);
    }

    // 1b) Batiments : MEME place que dans le worker (apres le terrain, AVANT les pinceaux et les editions),
    //     sinon un trou creuse dans un mur serait « mur » pour la collision et les PNJ.
    if (SettlementPlan.IsValid() && SettlementPlan->IntersectsBox(FIntVector(X, Y, ZMin), FIntVector(X, Y, ZMax)))
    {
        for (int32 i = 0; i < Count; ++i)
        {
            uint8 BuildingMat = 0;
            if (SettlementPlan->MaterialAt(FIntVector(X, Y, ZMin + i), 0, BuildingMat))
            {
                OutMaterials[i] = BuildingMat;
            }
        }
    }

    // 2) Pinceaux qui touchent la colonne, en ordre de Seq : le dernier gagne (comme le worker).
    if (BrushIndex.IsValid() && BrushIndex->Num() > 0)
    {
        const int64 Min[3] = { X, Y, ZMin };
        const int64 Max[3] = { X, Y, ZMax };
        TArray<int32> Indices;
        BrushIndex->QueryBox(Min, Max, Indices);
        VoxelColumn::ApplyBrushOps(*BrushIndex, Indices, X, Y, ZMin, Count, OutMaterials.GetData());
    }

    // 3) Editions ponctuelles : priorite maximale. EditLayers est ecrit sous ChunckMutex.
    if (IsValid(VoxelWorld))
    {
        const int32 CX = FloorDivInt(X, ChunkSize);
        const int32 CY = FloorDivInt(Y, ChunkSize);
        FScopeLock Lock(&VoxelWorld->ChunckMutex);
        for (int32 CZ = FloorDivInt(ZMin, ChunkSize); CZ <= FloorDivInt(ZMax, ChunkSize); ++CZ)
        {
            const FIntVector CC(CX, CY, CZ);
            const FChunkEditLayer* Layer = VoxelWorld->EditLayers.Find(CC);
            if (!Layer || Layer->Edits.Num() == 0)
            {
                continue;
            }
            const int32 Z0 = FMath::Max(ZMin, CZ * ChunkSize);
            const int32 Z1 = FMath::Min(ZMax, CZ * ChunkSize + ChunkSize - 1);
            for (int32 Z = Z0; Z <= Z1; ++Z)
            {
                const int32 Idx0 = VoxelGlobalToLocalIndex0(FIntVector(X, Y, Z), CC);
                if (const FVoxelDataStructure* Edit = Layer->Edits.Find(Idx0))
                {
                    OutMaterials[Z - ZMin] = Edit->Material.Id;
                }
            }
        }
    }
}

bool AChunckManager::FindVoxelGroundZ(const FVector& WorldCm, int32 MaxUpVoxels, int32 MaxDownVoxels, float& OutGroundZCm) const
{
    return FindVoxelGroundZCached(WorldCm, MaxUpVoxels, MaxDownVoxels, OutGroundZCm, nullptr, nullptr);
}

bool AChunckManager::FindVoxelGroundZCached(const FVector& WorldCm, int32 MaxUpVoxels, int32 MaxDownVoxels,
    float& OutGroundZCm, FVoxelColumnCache* Cache, bool* bOutStartSolid) const
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_FindVoxelGroundZ);

    if (bOutStartSolid)
    {
        *bOutStartSolid = false;
    }
    MaxUpVoxels = FMath::Max(0, MaxUpVoxels);
    MaxDownVoxels = FMath::Max(0, MaxDownVoxels);

    // Voxel du point, puis UNE colonne [Z - Down, Z + Up] : une seule requete de pinceaux, un seul verrou.
    const FIntVector V = WorldToVoxelGlobal(WorldCm);
    FVoxelColumnMaterials Mats;
    ComputeColumnMaterials(V.X, V.Y, V.Z - MaxDownVoxels, V.Z + MaxUpVoxels, Mats, Cache);
    if (Mats.Num() == 0)
    {
        return false;
    }

    int32 TopIdx = INDEX_NONE;
    bool bStartSolid = false;
    const bool bFound = VoxelColumn::FindTopSolid(Mats.GetData(), Mats.Num(), MaxDownVoxels,
        MaxUpVoxels, MaxDownVoxels, TopIdx, bStartSolid);
    if (bOutStartSolid)
    {
        *bOutStartSolid = bStartSolid;
    }
    if (!bFound)
    {
        return false;
    }
    // Indice -> Z voxel ; le sol est le DESSUS de ce voxel plein.
    const int32 TopZ = V.Z - MaxDownVoxels + TopIdx;
    OutGroundZCm = (float)(TopZ + 1) * (float)VoxelSize;
    return true;
}

// ============================================================================
//  ZONES D'INFLUENCE : journal replique -> liste -> config neuve -> regeneration ciblee
// ============================================================================
//  1) Le serveur ecrit le journal (AddTerrainZone...) et applique tout de suite.
//  2) Un client recoit les lignes : OnZoneJournalChanged leve un drapeau, le Tick reconstruit.
//  3) ApplyTerrainZoneList : nouvelle config (COPIE, avec le nouvel ensemble de zones), puis on ne
//     regenere QUE ce qui est sous l'influence des zones ajoutees / retirees / modifiees :
//     chunks LOD0 charges, chunks de clipmap, colonnes des caches (manager, ensemble desire, clipmap).
//     Partout, l'ancienne representation reste affichee jusqu'a l'arrivee de la nouvelle.
// ============================================================================

void AChunckManager::OnZoneJournalChanged()
{
    bZoneJournalDirty = true;   // jamais de reconstruction pendant la deserialisation reseau
}

void AChunckManager::RebuildZonesFromJournal()
{
    TArray<FTerrainZone> List;
    List.Reserve(GeneratedZones.Num() + ZoneJournal.Items.Num());
    List.Append(GeneratedZones);   // rivieres generees (Id negatifs) AVANT les lignes du journal (Id positifs)
    for (const FTerrainZoneJournalEntry& E : ZoneJournal.Items)
    {
        List.Add(E.Zone.ToZone());
        NextZoneId = FMath::Max(NextZoneId, E.Zone.Id + 1);
    }
    ApplyTerrainZoneList(List);
}

void AChunckManager::ApplyTerrainZoneList(const TArray<FTerrainZone>& NewList)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_ApplyTerrainZoneList);
    if (!TerrainConfig.IsValid())
    {
        bZoneJournalDirty = true;   // pas encore de config (avant BeginPlay) : on reessaiera
        return;
    }

    // 1) Ou le terrain change-t-il ? Empreintes des zones ajoutees, retirees ou modifiees.
    TArray<FTerrainZoneRect> Rects;
    ComputeChangedZoneRects(TerrainZones, NewList, Rects);

    // 2) Nouvelle config. Les jobs en vol gardent l'ancienne (TSharedPtr) : terrain coherent jusqu'au bout.
    int32 Rejected = 0;
    TSharedPtr<const FTerrainZoneSet, ESPMode::ThreadSafe> Set = FTerrainZoneSet::Build(NewList, &Rejected);
    TSharedPtr<FTerrainConfig, ESPMode::ThreadSafe> NewConfig = MakeShared<FTerrainConfig, ESPMode::ThreadSafe>(*TerrainConfig);
    NewConfig->Zones = (Set.IsValid() && Set->Num() > 0) ? Set : nullptr;
    RetiredTerrainConfigs.Add(TerrainConfig);
    if (RetiredTerrainConfigs.Num() > 64)
    {
        RetiredTerrainConfigs.RemoveAt(0);
    }
    TerrainConfig = NewConfig;
    TerrainGenerator.SetConfig(TerrainConfig);
    TerrainZones = NewList;
    ++ZoneVersion;

    UE_LOG(LogTemp, Display, TEXT("ZONES | %d zone(s) appliquee(s), %d refusee(s) | %d empreinte(s) a regenerer | version %d"),
        NewList.Num() - Rejected, Rejected, Rects.Num(), ZoneVersion);
    if (Rects.Num() == 0)
    {
        return;
    }

    // Marge : le padding des chunks (1 voxel) et les arrondis.
    for (FTerrainZoneRect& R : Rects)
    {
        R.MinX -= 2.0; R.MinY -= 2.0; R.MaxX += 2.0; R.MaxY += 2.0;
    }
    PendingDesiredPurge.Append(Rects);
    PendingClipmapPurge.Append(Rects);

    auto ColumnTouched = [&Rects, this](const FIntPoint& C)
        {
            const double CS = (double)ChunkSize;
            const double MinX = C.X * CS - 1.0, MinY = C.Y * CS - 1.0, MaxX = C.X * CS + CS, MaxY = C.Y * CS + CS;
            for (const FTerrainZoneRect& R : Rects)
            {
                if (R.Intersects(MinX, MinY, MaxX, MaxY))
                {
                    return true;
                }
            }
            return false;
        };

    // 3) Cache de colonnes du manager (mode SHADOW, GetColumnBounds).
    for (auto It = ColumnBoundsCache.CreateIterator(); It; ++It)
    {
        if (ColumnTouched(It.Key()))
        {
            It.RemoveCurrent();
        }
    }

    // 4) Chunks LOD0 charges sous l'influence : regeneres (budget par frame, ProcessZoneRegen).
    if (IsValid(VoxelWorld))
    {
        FScopeLock Lock(&VoxelWorld->ChunckMutex);
        for (const auto& Pair : VoxelWorld->Chuncks)
        {
            if (ColumnTouched(FIntPoint(Pair.Key.X, Pair.Key.Y)))
            {
                ZoneRegenPending.Add(Pair.Key);
            }
        }
    }

    // 5) Clipmap : chunks actifs ou en partance sous l'influence, a regenerer.
    for (const FTerrainZoneRect& R : Rects)
    {
        MarkClipmapDirtyForRect(R);
    }

    // 6) Ensemble desire : les bornes ont change (un plateau sort des chunks de l'air, un lit en vide).
    bDesiredRequested = true;
}

void AChunckManager::ProcessZoneRegen()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_ProcessZoneRegen);
    if (ZoneRegenPending.Num() == 0 || !IsValid(VoxelWorld))
    {
        return;
    }
    int32 Budget = FMath::Max(1, ZoneRegenPerFrame);
    TArray<FIntVector> ToEnqueue;
    {
        FScopeLock Lock(&VoxelWorld->ChunckMutex);
        for (auto It = ZoneRegenPending.CreateIterator(); It && Budget > 0; ++It)
        {
            const FIntVector Coord = *It;
            FChunckDataStructure* D = VoxelWorld->Chuncks.Find(Coord);
            if (!D)
            {
                It.RemoveCurrent();      // decharge entre-temps : il renaitra avec la nouvelle config
                continue;
            }
            if (PendingTransitionSet.Contains(Coord))
            {
                // Transition de LOD annoncee : on attend qu'elle demarre (ou qu'elle renonce si le LOD
                // n'a pas change). Ensuite on la rattrape par le cas GeneratingData ci-dessous.
                continue;
            }
            if (D->Phase == EChunkLODPhase::AwaitingNewMesh)
            {
                continue;                // mesh en cours : on reessaiera quand il sera Stable
            }
            if (D->Phase == EChunkLODPhase::GeneratingData)
            {
                // Generation en vol avec l'ANCIENNE config : son resultat sera rejete (Id different).
                D->PendingGenerationId = ++NextGenerationId;
            }
            else if (!D->bIsChunckGenerated)
            {
                D->GenerationId = ++NextGenerationId;   // jamais genere : le job en vol est perime
            }
            else
            {
                // Chunk affiche : meme chemin qu'une transition de LOD, vers le MEME LOD.
                // L'ancienne representation reste affichee jusqu'au nouveau mesh (NotifyDisplayApplied).
                D->PendingLOD = D->LOD;
                D->PendingGenerationId = ++NextGenerationId;
                D->Phase = EChunkLODPhase::GeneratingData;
                D->PhaseEnteredTime = FPlatformTime::Seconds();
            }
            ToEnqueue.Add(Coord);
            It.RemoveCurrent();
            --Budget;
        }
    }
    for (const FIntVector& C : ToEnqueue)
    {
        ChunckGenerationQueue.Enqueue(C);   // ProcessGenerationQueue : FillChunck avec la config COURANTE
    }
}

void AChunckManager::MarkClipmapDirtyForRect(const FTerrainZoneRect& Rect)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_MarkClipmapDirtyForRect);
    TArray<FClipChunkKey> Touched;
    auto Check = [&Touched, &Rect, this](const FClipChunkKey& K)
        {
            // Echantillons -1 .. CS au pas du niveau (le padding voit aussi la zone).
            const double Step = (double)(1 << K.Level);
            const double CS = (double)ChunkSize;
            const double MinX = ((double)K.Coord.X * CS - 1.0) * Step, MinY = ((double)K.Coord.Y * CS - 1.0) * Step;
            const double MaxX = ((double)K.Coord.X * CS + CS) * Step, MaxY = ((double)K.Coord.Y * CS + CS) * Step;
            if (Rect.Intersects(MinX, MinY, MaxX, MaxY))
            {
                Touched.Add(K);
            }
        };
    for (const FClipChunkKey& K : ClipmapActive)
    {
        Check(K);
    }
    for (const TPair<FClipChunkKey, double>& P : ClipmapPendingRelease)
    {
        Check(P.Key);
    }
    // Meme traitement que MarkClipmapDirtyForOp.
    for (const FClipChunkKey& K : Touched)
    {
        if (ClipmapPendingRelease.Remove(K) > 0)
        {
            ReleaseClipmapComponent(K);   // il partait de toute facon : pas de mesh faux affiche
            continue;
        }
        ++ClipmapVersions.FindOrAdd(K);   // un job en vol (ancienne config) est perime
        if (!ClipmapPendingSet.Contains(K))
        {
            ClipmapPendingSet.Add(K);
            ClipmapPending.Add(K);
        }
    }
}

int32 AChunckManager::AddTerrainZone(FTerrainZone Zone)
{
    if (!HasAuthority())
    {
        UE_LOG(LogTemp, Warning, TEXT("ZONES | AddTerrainZone sans autorite : ignore (le serveur decide, le journal replique)"));
        return 0;
    }
    if (Zone.Id <= 0)
    {
        Zone.Id = NextZoneId++;
    }
    NextZoneId = FMath::Max(NextZoneId, Zone.Id + 1);

    // Validation AVANT d'ecrire au journal : une zone refusee ne doit jamais partir sur le reseau.
    int32 Rejected = 0;
    TArray<FTerrainZone> One;
    One.Add(Zone);
    FTerrainZoneSet::Build(One, &Rejected);
    if (Rejected > 0)
    {
        UE_LOG(LogTemp, Warning, TEXT("ZONES | zone %d refusee (rayon, largeur, points ou valeurs invalides)"), Zone.Id);
        return 0;
    }

    const FTerrainZoneNet Net = FTerrainZoneNet::FromZone(Zone);
    bool bReplaced = false;
    for (FTerrainZoneJournalEntry& E : ZoneJournal.Items)
    {
        if (E.Zone.Id == Zone.Id)
        {
            E.Zone = Net;
            ZoneJournal.MarkItemDirty(E);
            bReplaced = true;
            break;
        }
    }
    if (!bReplaced)
    {
        FTerrainZoneJournalEntry& E = ZoneJournal.Items.AddDefaulted_GetRef();
        E.Zone = Net;
        ZoneJournal.MarkItemDirty(E);   // OBLIGATOIRE : sans ca, la ligne ne part pas
    }
    RebuildZonesFromJournal();          // le serveur applique tout de suite (collision a jour)
    return Zone.Id;
}

bool AChunckManager::RemoveTerrainZone(int32 ZoneId)
{
    if (!HasAuthority())
    {
        return false;
    }
    const int32 Index = ZoneJournal.Items.IndexOfByPredicate([ZoneId](const FTerrainZoneJournalEntry& E) { return E.Zone.Id == ZoneId; });
    if (Index == INDEX_NONE)
    {
        return false;
    }
    ZoneJournal.Items.RemoveAt(Index);
    ZoneJournal.MarkArrayDirty();
    RebuildZonesFromJournal();
    return true;
}

void AChunckManager::ClearTerrainZones()
{
    if (!HasAuthority())
    {
        return;
    }
    ZoneJournal.Items.Reset();
    ZoneJournal.MarkArrayDirty();
    RebuildZonesFromJournal();
}

// --- Zones de test, posees depuis le premier joueur ---------------------------------------------
namespace
{
    APawn* ZoneDebugFirstPawn(UWorld* World)
    {
        APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
        return PC ? PC->GetPawn() : nullptr;
    }
}

void AChunckManager::DebugAddPlateauAtPlayer(float RadiusMeters, float FalloffMeters)
{
    APawn* Pawn = ZoneDebugFirstPawn(GetWorld());
    if (!Pawn || !TerrainConfig.IsValid())
    {
        return;
    }
    const double VoxPerM = 100.0 / (double)FMath::Max(VoxelSize, 1);
    const FVector P = Pawn->GetActorLocation();
    FTerrainZone Z;
    Z.Type = ETerrainZoneType::Plateau;
    Z.CenterX = P.X / VoxelSize;
    Z.CenterY = P.Y / VoxelSize;
    Z.Radius = (float)(FMath::Max(RadiusMeters, 1.0f) * VoxPerM);
    Z.Falloff = (float)(FMath::Max(FalloffMeters, 0.0f) * VoxPerM);
    Z.TargetZ = TerrainGenerator.ComputeNaturalHeight((float)Z.CenterX, (float)Z.CenterY);   // altitude naturelle au centre
    const int32 Id = AddTerrainZone(Z);
    UE_LOG(LogTemp, Display, TEXT("ZONES | plateau %d : rayon %.0f m, raccord %.0f m, altitude %.1f m"),
        Id, RadiusMeters, FalloffMeters, Z.TargetZ / VoxPerM);
}

void AChunckManager::DebugAddPathFromPlayer(float LengthMeters, float WidthMeters)
{
    APawn* Pawn = ZoneDebugFirstPawn(GetWorld());
    if (!Pawn || !TerrainConfig.IsValid())
    {
        return;
    }
    const double VoxPerM = 100.0 / (double)FMath::Max(VoxelSize, 1);
    const FVector P = Pawn->GetActorLocation();
    FVector Dir = Pawn->GetActorForwardVector();
    Dir.Z = 0.0;
    Dir = Dir.GetSafeNormal(UE_SMALL_NUMBER, FVector(1.0, 0.0, 0.0));

    // Un point tous les 10 m. Profil : altitudes naturelles LISSEES (moyenne glissante sur 5 points),
    // la route suit le relief sans en copier les bosses (deblai la ou c'est haut, remblai la ou c'est bas).
    const int32 N = FMath::Clamp(FMath::CeilToInt(LengthMeters / 10.0f), 1, 2000) + 1;
    TArray<FVector2D> XY;
    TArray<float> Raw;
    for (int32 i = 0; i < N; ++i)
    {
        const FVector W = P + Dir * (i * 1000.0);   // 10 m en cm
        XY.Add(FVector2D(W.X / VoxelSize, W.Y / VoxelSize));
        Raw.Add(TerrainGenerator.ComputeNaturalHeight((float)(W.X / VoxelSize), (float)(W.Y / VoxelSize)));
    }
    FTerrainZone Z;
    Z.Type = ETerrainZoneType::Path;
    for (int32 i = 0; i < N; ++i)
    {
        float Sum = 0.0f;
        int32 Count = 0;
        for (int32 k = FMath::Max(0, i - 2); k <= FMath::Min(N - 1, i + 2); ++k)
        {
            Sum += Raw[k];
            ++Count;
        }
        Z.Points.Add(FTerrainZonePoint(XY[i].X, XY[i].Y, Sum / Count));
    }
    Z.HalfWidth = (float)(FMath::Max(WidthMeters, 0.5f) * 0.5 * VoxPerM);
    Z.Falloff = (float)(8.0 * VoxPerM);
    Z.SurfaceMaterial = 3;   // terre (voir MaterialIdAt)
    const int32 Id = AddTerrainZone(Z);
    UE_LOG(LogTemp, Display, TEXT("ZONES | chemin %d : %d points, longueur %.0f m, largeur %.1f m"), Id, N, LengthMeters, WidthMeters);
}

void AChunckManager::DebugAddRiverFromPlayer(float LengthMeters, float WidthMeters, float DepthMeters)
{
    APawn* Pawn = ZoneDebugFirstPawn(GetWorld());
    if (!Pawn || !TerrainConfig.IsValid())
    {
        return;
    }
    const double VoxPerM = 100.0 / (double)FMath::Max(VoxelSize, 1);
    const FVector P = Pawn->GetActorLocation();
    FVector Dir = Pawn->GetActorForwardVector();
    Dir.Z = 0.0;
    Dir = Dir.GetSafeNormal(UE_SMALL_NUMBER, FVector(1.0, 0.0, 0.0));

    // Fond du lit : jamais plus haut que le point precedent (l'eau ne remonte pas), et toujours
    // DepthMeters sous le terrain naturel. Le lit creuse donc les bosses au lieu de les escalader.
    const int32 N = FMath::Clamp(FMath::CeilToInt(LengthMeters / 10.0f), 1, 2000) + 1;
    FTerrainZone Z;
    Z.Type = ETerrainZoneType::RiverBed;
    Z.Priority = 100;   // apres les plateaux et chemins : une riviere coupe tout
    float Prev = TNumericLimits<float>::Max();
    for (int32 i = 0; i < N; ++i)
    {
        const FVector W = P + Dir * (i * 1000.0);
        const float X = (float)(W.X / VoxelSize), Y = (float)(W.Y / VoxelSize);
        const float Bed = FMath::Min(Prev, TerrainGenerator.ComputeNaturalHeight(X, Y) - (float)(DepthMeters * VoxPerM));
        Z.Points.Add(FTerrainZonePoint(X, Y, Bed));
        Prev = Bed;
    }
    Z.HalfWidth = (float)(FMath::Max(WidthMeters, 0.5f) * 0.5 * VoxPerM);
    Z.BankSlope = 0.5f;
    Z.Falloff = (float)(FMath::Max(2.0 * WidthMeters, 20.0) * VoxPerM);
    const int32 Id = AddTerrainZone(Z);
    UE_LOG(LogTemp, Display, TEXT("ZONES | lit %d : %d points, longueur %.0f m, largeur %.1f m, profondeur %.1f m"),
        Id, N, LengthMeters, WidthMeters, DepthMeters);
}

void AChunckManager::DebugListZones() const
{
    UE_LOG(LogTemp, Display, TEXT("ZONES | %d zone(s), version %d"), TerrainZones.Num(), ZoneVersion);
    for (const FTerrainZone& Z : TerrainZones)
    {
        static const TCHAR* Names[] = { TEXT("plateau"), TEXT("chemin"), TEXT("lit") };
        UE_LOG(LogTemp, Display, TEXT("ZONES |   %d %s : priorite %d, %d point(s), rayon/demi-largeur %.0f vx, raccord %.0f vx"),
            Z.Id, Names[(int32)Z.Type], Z.Priority, Z.Points.Num(),
            Z.Type == ETerrainZoneType::Plateau ? Z.Radius : Z.HalfWidth, Z.Falloff);
    }
}

void AChunckManager::DebugSurveyTerrain(int32 PointsPerSide, float SpacingMeters) const
{
    APawn* Player = ZoneDebugFirstPawn(GetWorld());
    if (!Player || !TerrainConfig.IsValid())
    {
        UE_LOG(LogTemp, Warning, TEXT("SURVEY | pas de joueur ou pas de config terrain : rien a mesurer"));
        return;
    }

    // Garde-fou : N*N appels sur le game thread, en une frame.
    // 200 -> 40 000 appels ; 2000 -> 4 millions (plusieurs secondes de gel).
    const int32 N = FMath::Clamp(PointsPerSide, 2, 2000);
    const double VoxPerMeter = 100.0 / (double)FMath::Max(VoxelSize, 1);
    const double Spacing = FMath::Max((double)SpacingMeters * VoxPerMeter, 1.0);   // en voxels

    // Position du joueur : cm -> voxels. En double : pas de troncature, pas de perte de precision.
    const FVector P = Player->GetActorLocation();
    const double CenterX = P.X / VoxelSize;
    const double CenterY = P.Y / VoxelSize;

    float MinH = TNumericLimits<float>::Max();
    float MaxH = TNumericLimits<float>::Lowest();
    double Sum = 0.0;          // double : 40 000 additions en float perdraient les decimales
    int32 BelowSea = 0;        // un compteur est un entier
    float MaxSlope = 0.0f;     // plus forte pente entre deux voisins d'une ligne (1 = 45 degres)
    const float SeaLevel = (float)TerrainConfig->Global.SeaLevel;

    const double T0 = FPlatformTime::Seconds();
    for (int32 iy = 0; iy < N; ++iy)
    {
        const double Y = CenterY + (double)(iy - N / 2) * Spacing;
        float PrevH = 0.0f;
        for (int32 ix = 0; ix < N; ++ix)
        {
            const double X = CenterX + (double)(ix - N / 2) * Spacing;
            const float H = TerrainGenerator.ComputeNaturalHeight((float)X, (float)Y);

            MinH = FMath::Min(MinH, H);
            MaxH = FMath::Max(MaxH, H);
            Sum += H;
            if (H <= SeaLevel)
            {
                ++BelowSea;
            }
            if (ix > 0)   // le premier point d'une ligne n'a pas de voisin a gauche
            {
                MaxSlope = FMath::Max(MaxSlope, FMath::Abs(H - PrevH) / (float)Spacing);
            }
            PrevH = H;
        }
    }
    const double T1 = FPlatformTime::Seconds();

    const int32 Count = N * N;
    const double ToMeters = (double)VoxelSize / 100.0;   // voxels -> metres
    UE_LOG(LogTemp, Display, TEXT("SURVEY | %d x %d points, pas %.0f m, carre de %.1f km centre sur (%.0f, %.0f) vx"),
        N, N, Spacing * ToMeters, (N - 1) * Spacing * ToMeters / 1000.0, CenterX, CenterY);
    UE_LOG(LogTemp, Display, TEXT("SURVEY | altitude min %.1f m | max %.1f m | moyenne %.1f m | denivele %.1f m"),
        MinH * ToMeters, MaxH * ToMeters, (Sum / Count) * ToMeters, (MaxH - MinH) * ToMeters);
    UE_LOG(LogTemp, Display, TEXT("SURVEY | sous la mer (%.1f m) : %.1f %% | pente max entre voisins %.3f (%.1f degres)"),
        SeaLevel * ToMeters, 100.0 * BelowSea / Count, MaxSlope, FMath::RadiansToDegrees(FMath::Atan(MaxSlope)));
    UE_LOG(LogTemp, Display, TEXT("SURVEY | %.2f us par appel | total %.1f ms"),
        (T1 - T0) * 1e6 / Count, (T1 - T0) * 1e3);
}

void AChunckManager::DebugGoToRiver(int32 RiverIndex)
{
    APlayerController* PC = GetWorld()->GetFirstPlayerController();
    if (!PC)
    {
        return;
    }
    APawn* Pawn = PC->GetPawn();
    if (!Pawn)
    {
        return;
    }
    if (!GeneratedRivers.IsValidIndex(RiverIndex) || GeneratedRivers[RiverIndex].Points.Num() == 0)
    {
        UE_LOG(LogTemp, Warning, TEXT("RIVER | Goto : riviere %d inexistante (%d riviere(s) generee(s))"), RiverIndex, GeneratedRivers.Num());
        return;
    }
    const FRiverTrace& RiverTrace = GeneratedRivers[RiverIndex];
    int32 N = RiverTrace.Points.Num();
    int32 Best = N / 2;
    if (RiverTrace.NaturalHeights.Num() == N)
    {
        for (int32 i = N / 2; i < N; i++)
        {
            if (RiverTrace.Points[i].Z < RiverTrace.NaturalHeights[i])
            {
                Best = i;
                break;
            }
        }
    }
    const float GroundZ = RiverTrace.NaturalHeights.IsValidIndex(Best) ? RiverTrace.NaturalHeights[Best] : RiverTrace.Points[Best].Z;
    const FVector Target(RiverTrace.Points[Best].X * VoxelSize, RiverTrace.Points[Best].Y * VoxelSize, (GroundZ + 300.0f) * VoxelSize);

    SafeSpawnedPawns.Add(Pawn);     // comme GotoPeak : le placement automatique ne le ramenera pas
    Pawn->SetActorLocation(Target, false, nullptr, ETeleportType::TeleportPhysics);
    NotifyPawnTeleported();         // la clipmap ne prend pas le saut pour une vitesse
    UE_LOG(LogTemp, Display, TEXT("RIVER | Goto : riviere %d, point %d / %d, noeud (%d, %d)"),
        RiverIndex, Best, N, RiverTrace.Nodes.IsValidIndex(Best) ? RiverTrace.Nodes[Best].X : 0, RiverTrace.Nodes.IsValidIndex(Best) ? RiverTrace.Nodes[Best].Y : 0);
}


// --- Commandes console : Voxel.Zone.* (meme schema que Voxel.Clipmap.Stats) ---
static void VoxelZoneCommand(const TArray<FString>& Args, UWorld* World, int32 Kind)
{
    if (!World)
    {
        return;
    }
    auto Arg = [&Args](int32 i, float Default) { return Args.IsValidIndex(i) ? FCString::Atof(*Args[i]) : Default; };
    for (TActorIterator<AChunckManager> It(World); It; ++It)
    {
        switch (Kind)
        {
        case 0: It->DebugAddPlateauAtPlayer(Arg(0, 60.0f), Arg(1, 20.0f)); break;
        case 1: It->DebugAddPathFromPlayer(Arg(0, 300.0f), Arg(1, 4.0f)); break;
        case 2: It->DebugAddRiverFromPlayer(Arg(0, 400.0f), Arg(1, 8.0f), Arg(2, 3.0f)); break;
        case 3: It->ClearTerrainZones(); break;
        default: It->DebugListZones(); break;
        }
        return;
    }
    UE_LOG(LogTemp, Warning, TEXT("ZONES | aucun AChunckManager dans ce monde"));
}

void AChunckManager::GenerateSettlements()
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Settlement_Generate);
    if (!TerrainConfig.IsValid())
    {
        return;
    }
    const double T0 = FPlatformTime::Seconds();

    // Config de GENERATION : base + zones generees seulement. Le journal (plateaux des joueurs) n'y entre JAMAIS,
    // sinon un client arrive en cours de partie ne calcule pas le meme plan que le serveur.
    auto MakeGenConfig = [this]() -> TSharedPtr<const FTerrainConfig, ESPMode::ThreadSafe>
        {
            TSharedPtr<FTerrainConfig, ESPMode::ThreadSafe> Cfg = MakeShared<FTerrainConfig, ESPMode::ThreadSafe>(*TerrainConfig);
            int32 Rejected = 0;
            TSharedPtr<const FTerrainZoneSet, ESPMode::ThreadSafe> Set = FTerrainZoneSet::Build(GeneratedZones, &Rejected);
            Cfg->Zones = (Set.IsValid() && Set->Num() > 0) ? Set : nullptr;   // meme regle que ApplyTerrainZoneList
            return Cfg;
        };

    FSettlementGenInput In;
    In.Config = MakeGenConfig();
    In.Params = SettlementParams;
    In.Materials = SettlementMaterials;
    In.VoxelSizeCm = (int32)VoxelSize;
    In.SeaLevelVox = FMath::FloorToInt((float)TerrainConfig->Global.SeaLevel);   // marche que SeaLevel soit int ou float
    for (const FRiverTrace& River : GeneratedRivers)
    {
        TArray<FVector2D>& L = In.RiversXYVox.AddDefaulted_GetRef();
        L.Reserve(River.Points.Num());
        for (const auto& Pt : River.Points)
        {
            L.Add(FVector2D(Pt.X, Pt.Y));
        }
    }

    FSettlementPlan Plan;
    FSettlementGenerator Gen;
    if (!Gen.GenerateSitesAndRoads(In, Plan))
    {
        bZoneJournalDirty = true;   // pas de villes, mais les rivieres doivent quand meme etre appliquees
        return;
    }

    // Ids NEGATIFS, sous ceux des rivieres : jamais en collision avec le journal (Ids positifs, NextZoneId).
    int32 NextId = -1;
    for (const FTerrainZone& Z : GeneratedZones)
    {
        NextId = FMath::Min(NextId, Z.Id - 1);
    }
    TArray<FTerrainZone> RoadZones;
    MakeRoadZones(Plan.Roads, NextId, 100.0 / VoxelSize, RoadZones);
    GeneratedZones.Append(RoadZones);

    // Rendu : rivieres + routes + journal, avec la regeneration ciblee des chunks deja charges (ApplyTerrainZoneList).
    RebuildZonesFromJournal();
    bZoneJournalDirty = false;      // on vient de tout appliquer : evite une 2e reconstruction (ZoneVersion++ inutile)
    In.Config = MakeGenConfig();    // generation : la NOUVELLE config, routes comprises, toujours sans journal

    Gen.GenerateLayouts(In, Plan);

    SettlementGrowth = FSettlementGrowthSim();
    SettlementGrowth.Init(Plan, SettlementParams.Growth);
    SettlementGrowth.RunHistory(Plan);

    SettlementPlan = MakeShared<FSettlementPlan, ESPMode::ThreadSafe>(MoveTemp(Plan));

    UE_LOG(LogTemp, Log, TEXT("SETTLEMENT | plan publie : %d sites, %d batiments, somme %08x, %.1f ms (game thread)"),
        SettlementPlan->Sites.Num(), SettlementPlan->Buildings.Num(), SettlementPlan->ComputeChecksum(),
        (FPlatformTime::Seconds() - T0) * 1000.0);

    // Plan de BASE (phases 1 a 6, avant toute modification en jeu) : la sauvegarde ne rejoue son journal que sur lui.
    // Puis le journal sauvegarde, s'il attendait ce plan. Les deux AVANT la regeneration ci-dessous,
    // qui verra donc directement le plan final.
    SettlementBaselineChecksum = SettlementPlan->ComputeChecksum();
    if (HasAuthority())
    {
        ServerSettlementChecksum = SettlementBaselineChecksum;   // repliquee : chaque client compare
    }
    else
    {
        CheckSettlementChecksum();   // la valeur du serveur est peut-etre deja arrivee
    }
    ApplyPendingSettlementSave();   // serveur seulement ; sans effet s'il n'y a rien en attente

    // Avec rivieres, des chunks sont charges AVANT le plan : ils n'ont aucun batiment. On les regenere.
    if (IsValid(VoxelWorld))
    {
        FScopeLock Lock(&VoxelWorld->ChunckMutex);
        for (const TPair<FIntVector, FChunckDataStructure>& Pair : VoxelWorld->Chuncks)
        {
            const FIntVector CMin = Pair.Key * ChunkSize;
            // Les rues aussi (option D, phase 3) : un chunk de chaussee entre deux maisons ne touche aucun batiment.
            if (SettlementPlan->IntersectsBox(CMin, CMin + FIntVector(ChunkSize - 1))
                || SettlementPlan->IntersectsStreets(CMin, CMin + FIntVector(ChunkSize - 1)))
            {
                ZoneRegenPending.Add(Pair.Key);
            }
        }
    }
    bDesiredRequested = true;   // les chunks d'air elimines au-dessus du relief peuvent maintenant contenir une tour

    FlushPendingSettlementEdits();
}


void AChunckManager::OnRep_ServerSettlementChecksum()
{
    CheckSettlementChecksum();   // le plan local n'existe peut-etre pas encore : GenerateSettlements refera le test
}

void AChunckManager::CheckSettlementChecksum() const
{
    if (HasAuthority() || ServerSettlementChecksum == 0u || !SettlementPlan.IsValid())
    {
        return;   // il faut les deux valeurs
    }
    if (ServerSettlementChecksum == SettlementBaselineChecksum)
    {
        UE_LOG(LogTemp, Display, TEXT("SETTLEMENT | plan de base identique au serveur (%08x)"), SettlementBaselineChecksum);
    }
    else
    {
        UE_LOG(LogTemp, Error, TEXT("SETTLEMENT | DESYNCHRONISATION : plan de base %08x ici, %08x sur le serveur. ")
            TEXT("Generation non deterministe (TMap non triee, FMath::Rand, flottants, reglages differents ?)"),
            SettlementBaselineChecksum, ServerSettlementChecksum);
    }
}

int32 AChunckManager::ServerAddSettlementBuilding(FBuildingDesc Desc)
{
    if (!HasAuthority() || !SettlementPlan.IsValid())
    {
        return 0;
    }
    // Garde-fous : ce point d'entree sera appele par l'IA, jamais confiance aveugle.
    if (Desc.SizeXY.X < 20 || Desc.SizeXY.Y < 20 || Desc.SizeXY.X > 600 || Desc.SizeXY.Y > 600
        || Desc.Floors < 1 || Desc.Floors > 8 || Desc.FloorHeightVox < 20 || Desc.FloorHeightVox > 250
        || Desc.FoundationZ > Desc.BaseZ)
    {
        UE_LOG(LogTemp, Warning, TEXT("SETTLEMENT | batiment refuse : dimensions invalides"));
        return 0;
    }
    if (!SettlementPlan->IsFootprintFree(Desc, 0))   // emprise tournee ou non (Yaw, option D phase 5)
    {
        UE_LOG(LogTemp, Warning, TEXT("SETTLEMENT | batiment refuse : emprise occupee"));
        return 0;
    }

    Desc.Id = SettlementPlan->NextBuildingId;   // l'Id voyage avec l'entree : identique partout

    // NOUVEAU : le serveur calcule l'identite (richesse, etages, style...) UNE fois.
    // Elle part dans le journal avec le reste : les clients n'ont rien a recalculer,
    // et la boite de regeneration (ApplySettlementEdit) a la bonne hauteur.
    SettlementPlan->AssignIdentity(Desc);

    FSettlementEditEntry& E = SettlementJournal.Items.AddDefaulted_GetRef();
    E.Seq = NextSettlementSeq++;
    E.Op = ESettlementEditOp::AddBuilding;
    E.Building = Desc;
    E.BuildingId = Desc.Id;
    SettlementJournal.MarkItemDirty(E);
    const FSettlementEditEntry Copy = E;
    ApplySettlementEdit(Copy);
    NextSettlementApplySeq = NextSettlementSeq;
    return Desc.Id;
}


bool AChunckManager::ServerUpdateSettlementBuilding(FBuildingDesc Desc)
{
    if (!HasAuthority() || !SettlementPlan.IsValid())
    {
        return false;
    }
    const FBuildingDesc* Old = SettlementPlan->Buildings.FindByPredicate([&Desc](const FBuildingDesc& B) { return B.Id == Desc.Id; });
    if (!Old)
    {
        return false;
    }
    // Garde-fous : une mise a jour ne deplace pas un batiment et ne change pas sa nature.
    if (Old->MinXY != Desc.MinXY || Old->SizeXY != Desc.SizeXY || !SameBuildingFrame(*Old, Desc) || Old->Type != Desc.Type
        || Desc.Floors < 1 || Desc.Floors > 8 || Desc.FloorHeightVox < 20 || Desc.FloorHeightVox > 250)
    {
        UE_LOG(LogTemp, Warning, TEXT("SETTLEMENT | mise a jour refusee pour le batiment %d"), Desc.Id);
        return false;
    }

    FSettlementEditEntry& E = SettlementJournal.Items.AddDefaulted_GetRef();
    E.Seq = NextSettlementSeq++;
    E.Op = ESettlementEditOp::UpdateBuilding;
    E.Building = Desc;
    E.BuildingId = Desc.Id;
    SettlementJournal.MarkItemDirty(E);
    const FSettlementEditEntry Copy = E;
    ApplySettlementEdit(Copy);
    NextSettlementApplySeq = NextSettlementSeq;
    return true;
}

bool AChunckManager::ServerRemoveSettlementBuilding(int32 BuildingId)
{
    if (!HasAuthority() || !SettlementPlan.IsValid())
    {
        return false;
    }
    if (!SettlementPlan->Buildings.ContainsByPredicate([BuildingId](const FBuildingDesc& B) { return B.Id == BuildingId; }))
    {
        return false;
    }
    FSettlementEditEntry& E = SettlementJournal.Items.AddDefaulted_GetRef();
    E.Seq = NextSettlementSeq++;
    E.Op = ESettlementEditOp::RemoveBuilding;
    E.BuildingId = BuildingId;
    SettlementJournal.MarkItemDirty(E);
    const FSettlementEditEntry Copy = E;
    ApplySettlementEdit(Copy);
    NextSettlementApplySeq = NextSettlementSeq;
    return true;
}

void AChunckManager::OnSettlementEditReceived(const FSettlementEditEntry& Entry)
{
    if (HasAuthority())
    {
        return;   // le serveur a deja applique
    }
    PendingSettlementEdits.Add(Entry.Seq, Entry);
    FlushPendingSettlementEdits();
}

void AChunckManager::FlushPendingSettlementEdits()
{
    if (!SettlementPlan.IsValid())
    {
        return;   // pas encore de plan de base : on attend GenerateSettlements
    }
    // Application dans l'ordre STRICT des Seq, meme si le reseau les livre dans le desordre.
    while (const FSettlementEditEntry* Next = PendingSettlementEdits.Find(NextSettlementApplySeq))
    {
        const FSettlementEditEntry Copy = *Next;
        PendingSettlementEdits.Remove(NextSettlementApplySeq);
        ++NextSettlementApplySeq;
        ApplySettlementEdit(Copy);
    }
}

void AChunckManager::ApplySettlementEdit(const FSettlementEditEntry& E)
{
    if (!SettlementPlan.IsValid())
    {
        return;
    }
    // Copie a l'ecriture : les jobs en vol gardent l'ancienne version, aucun verrou.
    // Les details (interieurs) sont des TSharedPtr : la copie ne recopie que des pointeurs.
    TSharedRef<FSettlementPlan, ESPMode::ThreadSafe> NewPlan = MakeShared<FSettlementPlan, ESPMode::ThreadSafe>(*SettlementPlan);

    FIntVector BoxMin, BoxMax;
    bool bHasBox = false;
    auto BoxOf = [&](const FBuildingDesc& B)
        {
            FIntPoint WMin, WMax;
            BuildingBoundsXY(B, WMin, WMax);   // boite monde de l'emprise (tournee : un peu plus large)
            BoxMin = FIntVector(WMin.X, WMin.Y, B.FoundationZ);
            BoxMax = FIntVector(WMax.X, WMax.Y, FSettlementPlan::GetTopZ(B));
            bHasBox = true;
        };

    if (E.Op == ESettlementEditOp::AddBuilding)
    {
        NewPlan->AddBuilding(E.Building);
        BoxOf(E.Building);
    }
    else if (E.Op == ESettlementEditOp::UpdateBuilding)
    {
        // [PNJ] Etape de chantier ou surelevation : on regenere l'union de l'ancienne et de la nouvelle boite
        // (une surelevation monte le toit, une etape de chantier fait apparaitre des murs).
        if (const FBuildingDesc* Old = NewPlan->Buildings.FindByPredicate([&E](const FBuildingDesc& B) { return B.Id == E.Building.Id; }))
        {
            BoxOf(*Old);
            const FIntVector OldMin = BoxMin, OldMax = BoxMax;
            BoxOf(E.Building);
            BoxMin = FIntVector(FMath::Min(BoxMin.X, OldMin.X), FMath::Min(BoxMin.Y, OldMin.Y), FMath::Min(BoxMin.Z, OldMin.Z));
            BoxMax = FIntVector(FMath::Max(BoxMax.X, OldMax.X), FMath::Max(BoxMax.Y, OldMax.Y), FMath::Max(BoxMax.Z, OldMax.Z));
            NewPlan->UpdateBuilding(E.Building);
        }
    }
    else if (const FBuildingDesc* Old = NewPlan->Buildings.FindByPredicate([&E](const FBuildingDesc& B) { return B.Id == E.BuildingId; }))
    {
        BoxOf(*Old);
        NewPlan->RemoveBuilding(E.BuildingId);
    }

    SettlementPlan = NewPlan;
    if (bHasBox)
    {
        RegenerateVoxelBox(BoxMin, BoxMax);
    }
}

void AChunckManager::PublishBrushOpToNetJournal(const FVoxelBrushOp& Op)
{
    FVoxelEditEntry& Item = EditJournal.Items.AddDefaulted_GetRef();
    Item.Op = Op;
    EditJournal.MarkItemDirty(Item);
}


void AChunckManager::RegenerateVoxelBox(const FIntVector& MinVox, const FIntVector& MaxVox)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(Settlement_RegenerateVoxelBox);

    const FIntVector CMin(FloorDivInt(MinVox.X, ChunkSize), FloorDivInt(MinVox.Y, ChunkSize), FloorDivInt(MinVox.Z, ChunkSize));
    const FIntVector CMax(FloorDivInt(MaxVox.X, ChunkSize), FloorDivInt(MaxVox.Y, ChunkSize), FloorDivInt(MaxVox.Z, ChunkSize));

    bool bAnyMissing = false;
    if (IsValid(VoxelWorld))
    {
        FScopeLock Lock(&VoxelWorld->ChunckMutex);   // Chuncks est lu par les workers
        for (int32 CZ = CMin.Z; CZ <= CMax.Z; ++CZ)
            for (int32 CY = CMin.Y; CY <= CMax.Y; ++CY)
                for (int32 CX = CMin.X; CX <= CMax.X; ++CX)
                {
                    const FIntVector C(CX, CY, CZ);
                    if (VoxelWorld->Chuncks.Contains(C))
                    {
                        ZoneRegenPending.Add(C);   // meme chemin qu'une zone changee : l'ancien mesh reste affiche
                    }
                    else
                    {
                        bAnyMissing = true;        // elimine comme air (ou hors de vue) : l'ensemble desire doit le revoir
                    }
                }
    }
    if (bAnyMissing)
    {
        bDesiredRequested = true;   // asynchrone, au plus un en vol, demandes fusionnees
    }
}

void AChunckManager::SettlementDebug(float RadiusMeters)
{
    if (!SettlementPlan.IsValid() || !GetWorld()) return;
    const APawn* Pawn = GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr;
    const FVector Center = Pawn ? Pawn->GetActorLocation() : FVector::ZeroVector;
    SettlementPlan->DrawDebug(GetWorld(), Center, RadiusMeters * 100.0, (int32)VoxelSize);
}

void AChunckManager::SettlementGoto(int32 SiteIndex)
{
    if (!SettlementPlan.IsValid() || !SettlementPlan->Sites.IsValidIndex(SiteIndex) || !GetWorld()) return;
    APawn* Pawn = GetWorld()->GetFirstPlayerController() ? GetWorld()->GetFirstPlayerController()->GetPawn() : nullptr;
    if (!Pawn) return;
    const FSettlementSite& S = SettlementPlan->Sites[SiteIndex];
    SafeSpawnedPawns.Add(Pawn);
    Pawn->SetActorLocation(FVector(S.CenterVox.X * VoxelSize, S.CenterVox.Y * VoxelSize, (S.GroundZ + 300) * VoxelSize),
        false, nullptr, ETeleportType::TeleportPhysics);   // 30 m au-dessus : on ne tombe pas dans un toit
    NotifyPawnTeleported();
}

static FAutoConsoleCommandWithWorldAndArgs GZonePlateauCommand(TEXT("Voxel.Zone.Plateau"),
    TEXT("Plateau sous le joueur. Args : rayon_m (60) raccord_m (20). Serveur / standalone."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { VoxelZoneCommand(A, W, 0); }));
static FAutoConsoleCommandWithWorldAndArgs GZonePathCommand(TEXT("Voxel.Zone.Path"),
    TEXT("Chemin de terre droit devant le joueur. Args : longueur_m (300) largeur_m (4)."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { VoxelZoneCommand(A, W, 1); }));
static FAutoConsoleCommandWithWorldAndArgs GZoneRiverCommand(TEXT("Voxel.Zone.River"),
    TEXT("Lit de riviere droit devant le joueur. Args : longueur_m (400) largeur_m (8) profondeur_m (3)."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { VoxelZoneCommand(A, W, 2); }));
static FAutoConsoleCommandWithWorldAndArgs GZoneClearCommand(TEXT("Voxel.Zone.Clear"),
    TEXT("Retire toutes les zones du journal (le terrain redevient naturel)."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { VoxelZoneCommand(A, W, 3); }));
static FAutoConsoleCommandWithWorldAndArgs GZoneListCommand(TEXT("Voxel.Zone.List"),
    TEXT("Liste les zones appliquees."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& A, UWorld* W) { VoxelZoneCommand(A, W, 4); }));
