#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VoxelChunck.h"
#include "FChunckDataStructure.h"
#include "FastNoiseLite.h"
#include "Engine/World.h"
#include "HAL/RunnableThread.h"
#include "Engine/TimerHandle.h"
#include "EChunkVariant.h"
#include "FChunckGenJob.h"
#include "Structs/FChunkJobTelemetry.h"
#include "FChunkGenResult.h"
#include "FClusterGenData.h"
#include "FMask.h"
#include "Structs/FTerrainGenerator.h"
#include "Engine/StaticMesh.h"
#include "Structs/FVoxelRayHit.h"
#include "Structs/FDesiredSetBuilder.h"
#include "Structs/FVoxelEditJournal.h"
#include "Structs/FClipmapDesiredBuilder.h"
#include "Structs/FClipmapChunkGen.h"
#include "World/FWorldMapBuilder.h"   // FWorldMap, FWorldMapParams, FWorldMapBuildReport (mission terrain)
#include "Structs/FVoxelBrushIndex.h"
#include "Structs/FTerrainZoneJournal.h"
#include "Structs/FRiverGenerator.h"
#include "Settlement/FSettlementPlan.h"
#include "Settlement/SettlementJournal.h"
#include "Settlement/SettlementGrowth.h"
#include "Persistence/WorldJournalSave.h"
#include "Async/Future.h"
#include "ChunckManager.generated.h"

class ChunckGenWorker;
class AVoxelWorld;
class APawn;
class FDesiredSetBuilder;

class AClusterChunk;
DECLARE_MULTICAST_DELEGATE_OneParam(FOnBrushOpCommitted, const FVoxelBrushOp&);

struct FPendingMeshRequest { FIntVector Coord; uint64 BrickMask = 0; };

enum class EClusterBuildResult : uint8
{
	NotReady,   // un chunk de l'empreinte n'est pas encore genere : on reessaiera
	Orphan,     // aucun chunk de ce LOD dans l'empreinte : rien a afficher
	AllSolid,   // aucune cellule visible n'est de l'air : aucune face possible
	AllSolidFast,
	AllAir,
	Ready       // volume construit, a mesher
};

enum class EClusterDispatchResult : uint8
{
	NotReady,     // a garder en attente
	SkippedCheap,   // orphelin : sorti avant toute allocation
	Skipped,        // plein ou air : volume construit, ~120 us de game thread
	Dispatched    // mesh lance
};

struct FPipelineStats
{
	int64 Spawned = 0;             // chunks spawnes
	int64 GenDispatched = 0;       // jobs envoyes aux workers
	int64 GenReturned = 0;         // resultats depiles (acceptes ou non)
	int64 GenAccepted = 0;         // resultats acceptes
	int64 ChunkMeshApplied = 0;    // meshes LOD0 appliques
	int64 ClusterDispatched = 0;   // meshes de cluster lances
	int64 ClusterApplied = 0;      // meshes de cluster appliques
	int64 ClusterStale = 0;        // meshes de cluster jetes car perimes
	int64 ClusterDispatchFail = 0; // clusters pas encore prets
	int64 ClusterEmpty = 0;        // meshes calcules mais vides (ce qui reste a eviter)
	int64 ClusterOrphan = 0;       // clusters sans chunk de leur LOD (sautes)
	int64 ClusterSolid = 0;        // clusters entierement pleins (sautes)
	int64 ClusterAir = 0;
	int64 ClusterSolidFast = 0;   // pleins prouves par les drapeaux
	int64 FastSolidMiss = 0;       // mode ombre : drapeaux disaient plein, la construction dit non
	int64 ClusterBudgetHit = 0;
	int64  ClusterVisited = 0;        // entrees du tableau trie reellement parcourues
	int64  ClusterSorts = 0;          // nombre de tris
	double ClusterSortSeconds = 0.0;  // temps cumule passe a trier

};

// Charge utile d'un job de mesh par briques.
struct FBrickJobPayload
{
	FIntVector             Coord;
	int32                  MeshVersion = 0;
	uint64                 DirtyMask = 0;
	TArray<int32>          DirtyIndices;
	TArray<FVoxelDataStructure> DirtyPadded;   // plat : DirtyIndices.Num() * PB^3
	TArray<FBrickQuadsRef> Bricks;             // NumBricks, nulles pour les dirty
};

struct FClusterTierOrder
{
	TArray<FIntVector> Sorted;   // ordre de traitement ; peut contenir des entrees perimees
	bool bDirty = true;          // un cluster NOUVEAU est entre dans le set -> retrier
};

struct FClusterSlot
{
	FVoxelBuffer Voxels;
	int32 LOD = 0;
	bool bIsPresent = false;
};

struct FClusterJob
{
	FIntVector ClusterCoord = FIntVector::ZeroValue;
	FIntVector ChunkOrigin = FIntVector::ZeroValue;
	int32 LOD = 1;
	int32 NbChunks = 1;
	int32 ChunkSize = 32;
	int32 Version = 0;
	float EVS = 0.f;
	bool  bFastSaysSolid = false;
	// (NbChunk+2)^2 * 3 cases. Index : (cx+1) + (cy+1)*NW + (dz+1)*NW*NW, NW = NbChunk+2.
	TArray<FClusterSlot> Slots;
};

struct FClusterJobResult
{
	FIntVector ClusterCoord = FIntVector::ZeroValue;
	int32 LOD = 1;
	int32 Version = 0;
	bool  bFastSaysSolid = false;
	EClusterBuildResult Build = EClusterBuildResult::NotReady;
	FChunckMeshData Mesh;
};


using FClusterResultQueue = TQueue<FClusterJobResult, EQueueMode::Mpsc>;
struct FChunkPadSnapshot
{
	FVoxelBuffer Center;
	FVoxelBuffer Neighbors[6];                     // meme ordre que AChunckManager::Dirs
	int32 NeighborLOD[6] = { 0, 0, 0, 0, 0, 0 };
};

using FDesiredResultQueue = TQueue<FDesiredResult, EQueueMode::Mpsc>;

/** Materiaux d'une colonne de voxels (sol analytique). 128 en ligne : pas d'allocation dans le cas courant. */
using FVoxelColumnMaterials = TArray<uint8, TInlineAllocator<128>>;

/** Cache d'UNE colonne pour le sol analytique : la hauteur et la province (le bruit 2D) ne sont
 *  recalculees que si l'appelant change de colonne. Un par composant de mouvement. */
struct FVoxelColumnCache
{
    bool  bValid = false;
    int32 X = 0;
    int32 Y = 0;
    float Height = 0.0f;
    FTerrainColumnGeology Geology;     // roche et sol de la colonne (carte du monde), ou province (ancien generateur)
    const void* ConfigKey = nullptr;   // une autre config = un autre terrain : cache invalide
};

UCLASS()
class VOXELMODULE_API AChunckManager : public AActor
{
	GENERATED_BODY()

public:
	// Sets default values for this actor's properties
	AChunckManager();

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

public:
	// Called every frame
	virtual void Tick(float DeltaTime) override;
	void RegisterDirtyChunk(FIntVector Coord);
	void SpawnChunk(FIntVector Coord, int32 LOD, int32 GenerationId);
	void GetAllPlayerChunks(TSet<FIntVector>& GlobalChunksToKeep);
	FIntVector GetPlayerChunck(const FVector& PlayerPos) const;
	//void GenerateTerrain(FChunckDataStructure& Data, FIntVector Coord);
	void FillChunck(EChunkVariant Variant, FIntVector Coord, int32 LOD, int32 GenerationId);
	int32 GetLODForChunck(const FIntVector& Coord, const FVector& PlayerPos) const;
	FIntVector GetClusterCoord(FIntVector Coord, int LOD);
	//int32 CalculChunkLODBeforeSpawn(FIntVector Coord);
	bool BuildChunkPaddedVolumeNoLock(FIntVector Coord, int32 LOD, int32 SubSize, TArray<FVoxelDataStructure>& OutVolume);

	void GenerateAsyncGreedyMesh(FIntVector Coord/*, uint64 RequestedMask*/);
	static bool CompareMask(const FMask& M1, const FMask& M2);
	void DrawClipmapDebug();

	

	//void GenerateAsyncGreedyMeshForCluster(FIntVector Coord);
	float GetNoise(float WorldX, float WorldY);
	void MarkVisibilityClean();
	bool ShouldRebuildVisibility() const;
	bool ResolveVoxelWorldIfNeeded();
	void RebuildDesiredChunkSet(TMap <FIntVector, int32>& OutChunksToKeep);
	void BuildStreamingQueues(const TMap <FIntVector, int32>& DesiredChunks);
	void ProcessSpawnQueue();
	void ProcessGenerationQueue();
	void ProcessGenerationResults();
	void ProcessDirtyChunks();
	void ProcessMeshJobs();
	void ProcessPendingClusters();
	void ProcessUnloadQueue();
	void ProcessTransitionQueue();
	bool UpdatePlayerChunkState();

	bool SaveWorldJournals(bool bSynchronous);
	void LogWorldSaveInfo() const;
	FString GetWorldSavePath() const;
	void LoadWorldJournals();      // fin de BeginPlay
	void ShutdownWorldJournals();  // debut de EndPlay
	void PublishBrushOpToNetJournal(const FVoxelBrushOp& Op);

	// ---- [Effondrement] corps dans Private/Collapse/ChunckManagerCollapse.cpp ----
	/** SERVEUR : ajoute une ligne « resultat d'effondrement » au journal et l'applique. Rend son Seq. */
	int32 CommitPatch(FVoxelBrushOp Op);
	/** Photo du monde pour un calcul sur un autre fil. Les editions ponctuelles de la boite sont copiees. */
	void SnapshotForCollapse(const FIntVector& MinVox, const FIntVector& MaxVox, struct FCollapseWorld& Out) const;
	int32 LastBrushSeq() const { return NextBrushSeq - 1; }
	/** CLIENT : pose le contenu d'une ligne recue sans lui. */
	void SetPendingPatch(int32 Seq, const TSharedPtr<const FVoxelPatch, ESPMode::ThreadSafe>& Patch);
	static bool ApplyPatchOp(TArray<FVoxelDataStructure>& Voxels, FIntVector ChunkCoord, int32 LOD, int32 ChunkSize, const FVoxelBrushOp& Op);
	DECLARE_MULTICAST_DELEGATE_OneParam(FOnPatchNeeded, const FVoxelBrushOp&);
	FOnBrushOpCommitted OnPatchCommitted;   // une chute vient d'entrer dans le monde
	FOnPatchNeeded OnPatchNeeded;           // CLIENT : la prochaine ligne attend son contenu
	bool IsNextPatchReady();



	bool IsChunkGuaranteedEmpty(const FIntVector& Coord) const;
	bool IsChunkGuaranteedSolid(const FIntVector& Coord, const FColumnBounds& Bounds) const;

	void ProcessLODCommits();
	void ProcessLODWatchdog();
	void NotifyDisplayApplied(FIntVector Coord);
	void RequestClusterRebuild(FIntVector ClusterCoord, int32 Tier);

	EClusterBuildResult PrepareClusterJobNoLock(FIntVector ClusterCoord, int32 LOD, FClusterJob& OutJob);
	static EClusterBuildResult BuildClusterVolumeFromSnapshot(const FClusterJob& Job,
		TArray<FVoxelDataStructure>& OutVolume, TArray<uint8>& OutMask,
		int32& OutSX, int32& OutSY, int32& OutSZ);
	void ProcessClusterResults();
	TSharedPtr<FClusterResultQueue, ESPMode::ThreadSafe> ClusterResultQueue;

	UPROPERTY(EditAnywhere, Category = "Voxel | Performance")
	float ClusterApplyBudgetMs = 3.0f;   // temps max par frame pour APPLIQUER des resultats de cluster

	// --- Phase 2 ---
	static void BuildChunkPaddedVolumeFromSnapshot(const FChunkPadSnapshot& Snap, int32 LOD, int32 SubSize,
		int32 InChunkSize, TArray<FVoxelDataStructure>& OutVolume);

	// --- Phase 3 ---
	static int32 ComputeLODForChunk(const FIntVector& Coord, const FVector& PlayerPos, int32 InChunkSize,
		int32 InVoxelSize, const TArray<float>& InLODDistances, int32 InMaxLOD);
	static FColumnBounds ComputeColumnBounds(const FTerrainGenerator& Gen, const FIntPoint& Column, int32 InChunkSize);
	bool LaunchDesiredRebuild();
	void ProcessDesiredResults();
	void ApplyDesiredSet(const FDesiredResult& Res);
	TSharedPtr<FDesiredSetBuilder, ESPMode::ThreadSafe>  DesiredBuilder;
	TSharedPtr<FDesiredResultQueue, ESPMode::ThreadSafe> DesiredResultQueue;
	bool   bDesiredInFlight = false;
	bool   bDesiredRequested = false;
	double LastDesiredLogTime = 0.0;

	UFUNCTION(Exec)
	void NukeClusters();

	// === Cluster volume meshing ===
	int32 GetNbChunkForLOD(int32 LOD) const;
	uint8 SampleGlobalVoxelMaterialNoLock(int32 GX, int32 GY, int32 GZ);
	//EClusterBuildResult BuildClusterPaddedVolume(FIntVector ClusterCoord, int32 LOD, TArray<FVoxelDataStructure>& OutVolume, TArray<uint8>& OutMask, int32& OutSX, int32& OutSY, int32& OutSZ);
	static void GenerateGreedyMeshVolume(FChunckMeshData& OutMesh,
		const TArray<FVoxelDataStructure>& Pad, const TArray<uint8>& MaskVol, int32 SX, int32 SY, int32 SZ, float EffectiveVoxelSize, const FVector3f& OriginOffset = FVector3f::ZeroVector, int32* OutQuadCount = nullptr);
	/** Meme visite greedy que GenerateGreedyMeshVolume, mais chaque quad est stocke compresse (64 bits) au lieu d'etre ecrit. */
	static void GenerateGreedyQuadsPacked(const TArray<FVoxelDataStructure>& Pad, int32 SX, int32 SY, int32 SZ, TArray<uint64>& OutQuads);
	/** Ecrit dans UN mesh les quads compresses de plusieurs chunks, chacun decale de son Offset. */
	static void BuildMeshFromPackedQuads(FChunckMeshData& OutMesh, const TArray<FClipmapBlocPart>& Parts, float EffectiveVoxelSize, int32* OutQuadCount = nullptr);
	EClusterDispatchResult TryDispatchClusterMesh(FIntVector ClusterCoord, int32 LOD);
	void ApplyClusterVolumeMesh(FIntVector ClusterCoord, int32 LOD, FChunckMeshData&& MeshData);
	bool AreClusterChunksAllSolidNoLock(const FIntVector& ChunkOrigin, int32 NbChunk, int32 LOD) const;

	void TelemetryStamp(const FIntVector& Coord, double FChunkJobTelemetry::* Field, double Value);
	void TelemetryReportAndClear(const FIntVector& Coord, int32 LOD);

	FIntVector WorldToVoxelGlobal(FVector World) const;
	FIntVector VoxelGlobalToChunk(FIntVector VoxelLocation) const;
	int32 VoxelGlobalToLocalIndex0(FIntVector G, FIntVector CC) const;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	void CarveSphereAt(const FVector& WorldCenter, float RadiusMeters); //SERVEUR : Point d'entree en metres, puis délégue
	void CarveSphereVoxels(const FIntVector& CenterWorld, int32 RadiusVoxel); //SERVEUR : Décide, crée l'opération, la numérote, l'applique et l'écrit dans le journal
	void ApplyBrushOpToWorld(const FVoxelBrushOp& Op); //TOUTES LES MACHINES : Applique l'opération décidée dans CarveSphereVoxel (couche d'édition, voxels chargées, et rebuild données)
	void ReceiveReplicatedBrushOp(const FVoxelBrushOp& Op); //CLIENT : Appelee par le journal a la reception : range l'operation, ne l'applique pas encore.

	void SetVoxelAt(const FIntVector& VoxelGlobal, const FVoxelDataStructure& NewValue);
	bool SetVoxelAtNoLock(const FIntVector& VoxelGlobal, const FVoxelDataStructure& NewValue, FIntVector& OutChunkCoord, int32& OutChunkLOD);
	void SetVoxel(int32 gx, int32 gy, int32 gz, int32 MaterialId);
	void DispatchChunkRebuilds(const TMap<FIntVector, int32>& TouchedChunks);
	void TestCoords();
	static bool ApplyBrushOp(TArray<FVoxelDataStructure>& Voxels, FIntVector ChunkCoord, int32 LOD, int32 ChunkSize, const FVoxelBrushOp& Op);
	void PopulateChunkTree(FIntVector Coord);
	float GetProceduralGroundZ(const FVector& Position);

	bool IsSolidWorld(const FIntVector& VoxelGlobal, uint8& OutMaterialId);

	// --- Pinceaux : l'index est la SOURCE DE VERITE (une copie par pinceau, quelle que soit sa taille)
	TSharedPtr<FVoxelBrushIndex, ESPMode::ThreadSafe> BrushIndex;   // copie-sur-ecriture : les builds en vol gardent leur instantane
	void CollectBrushOpsForChunk(const FIntVector& ChunkCoord, TArray<FVoxelBrushOp>& OutOps) const;
	bool HasBrushOpTouchingChunk(const FIntVector& ChunkCoord, bool bAdditiveOnly) const;

	// --- Sol analytique : le sol d'apres les DONNEES (generateur + pinceaux + editions), sans aucun mesh
	/** Materiaux de la colonne (X, Y) pour Z dans [ZMin, ZMax]. Game thread. */
	void ComputeColumnMaterials(int32 X, int32 Y, int32 ZMin, int32 ZMax, FVoxelColumnMaterials& OutMaterials, FVoxelColumnCache* Cache) const;

	/** Sol sous un point. Point dans la roche : premiere case d'air au-dessus (au plus MaxUpVoxels).
	 *  Point dans l'air : premier voxel plein en dessous (au plus MaxDownVoxels). OutGroundZCm = dessus du voxel plein. */
	UFUNCTION(BlueprintCallable, Category = "Voxel | Sol")
	bool FindVoxelGroundZ(const FVector& WorldCm, int32 MaxUpVoxels, int32 MaxDownVoxels, float& OutGroundZCm) const;

	/** Meme chose, avec le cache de colonne de l'appelant ; bOutStartSolid dit si le point etait dans la roche. */
	bool FindVoxelGroundZCached(const FVector& WorldCm, int32 MaxUpVoxels, int32 MaxDownVoxels, float& OutGroundZCm,
		FVoxelColumnCache* Cache, bool* bOutStartSolid) const;
	bool VoxelRaycast(const FVector& OriginCm, const FVector& Dir, float RangeCm, FVoxelRayHit& OutHit);

	FColumnBounds GetColumnBounds(const FIntPoint& ColumnPoint);
	TMap<FIntPoint, FColumnBounds> ColumnBoundsCache;
	const TArray<FRiverTrace>& GetGeneratedRivers() const { return GeneratedRivers; }

	void GenerateSettlements();
	int32 ServerAddSettlementBuilding(FBuildingDesc Desc);   // phase 7 : point d'entree des PNJ
	bool ServerUpdateSettlementBuilding(FBuildingDesc Desc);  // [PNJ] etape de chantier, surelevation
	bool ServerRemoveSettlementBuilding(int32 BuildingId);
	void OnSettlementEditReceived(const FSettlementEditEntry& Entry);
	void SettlementDebug(float RadiusMeters);
	void SettlementGoto(int32 SiteIndex);

	/** Outils de debug des rivieres (definis dans ChunckManagerRivers.cpp). */
	void DebugRiverProbe() const;
	void DebugRiverTrace(bool bApply);
	void DebugRiverDraw(float RadiusKm, float DurationS) const;
	void DebugRiverInfo() const;
	void DebugRiverBench(int32 Runs) const;
	void DebugRiverSelfTest() const;
	void DebugGoToRiver(int32 RiverIndex);

	/** Construit un composant RMC par ruban a partir de GeneratedRivers. Game thread. Rien sur un serveur dedie. */
	void BuildRiverWater();
	/** Detruit les composants d'eau existants. */
	void ClearRiverWater();
	UFUNCTION(Exec)
	void MeshTrees(float Radius);

	UFUNCTION(Exec)
	void GotoPeak();

	UPROPERTY(EditAnywhere, Category = "Voxel | Villes")
	bool bGenerateSettlements = false;

	UPROPERTY(EditAnywhere, Category = "Voxel | Sauvegarde")
	FString WorldSaveSlot = TEXT("World");

	// Periode de la sauvegarde automatique, en secondes. 0 = seulement a l'arret et sur Voxel.Save.
	UPROPERTY(EditAnywhere, Category = "Voxel | Sauvegarde", meta = (ClampMin = "0"))
	float JournalAutosaveSeconds = 300.f;


	UPROPERTY(EditAnywhere, Category = "Voxel | Villes")
	FSettlementParams SettlementParams;

	UPROPERTY(EditAnywhere, Category = "Voxel | Villes")
	FSettlementMaterials SettlementMaterials;

	// Immuable une fois publie : les workers le lisent sans verrou.
	TSharedPtr<const FSettlementPlan, ESPMode::ThreadSafe> SettlementPlan;

	UPROPERTY(Replicated)
	FSettlementEditArray SettlementJournal;

	// Somme du plan de BASE calculee par le serveur. Chaque client la compare a la sienne :
	// un ecart = generation non deterministe (mur chez l'un, air chez l'autre).
	UPROPERTY(ReplicatedUsing = OnRep_ServerSettlementChecksum)
	uint32 ServerSettlementChecksum = 0;

	UFUNCTION()
	void OnRep_ServerSettlementChecksum();
	void CheckSettlementChecksum() const;

	// [PNJ] Croissance par les habitants. Phase 6 jouee dans GenerateSettlements (toutes machines),
	// phase 7 avancee par USettlementGrowthSubsystem (serveur). Pas d'UPROPERTY : jamais replique, recalcule.
	FSettlementGrowthSim SettlementGrowth;

	// --- Eau des rivieres (rubans de surface) ---
	UPROPERTY(EditAnywhere, Category = "Voxel | Rivieres")
	bool bRiverWater = true;

	UPROPERTY(EditAnywhere, Category = "Voxel | Rivieres")
	TObjectPtr<UMaterialInterface> RiverWaterMaterial;

	/** Marge cachee sous la berge, en m : garantit que le bord de l'eau touche le terrain. */
	UPROPERTY(EditAnywhere, Category = "Voxel | Rivieres", meta = (ClampMin = "0.0"))
	float RiverWaterBankMarginM = 1.0f;

	/** Longueur d'une repetition de texture le long de la riviere, en m. */
	UPROPERTY(EditAnywhere, Category = "Voxel | Rivieres", meta = (ClampMin = "0.1"))
	float RiverWaterUVTileM = 10.0f;

	/** UPROPERTY obligatoire : sinon le ramasse-miettes ne voit pas la reference et detruit les composants. */
	UPROPERTY()
	TArray<TObjectPtr<URealtimeMeshComponent>> RiverWaterComponents;

	// --- Rivieres de la generation du monde ---
	UPROPERTY(EditAnywhere, Category = "Voxel | Rivieres")
	bool bGenerateRivers = false;

	UPROPERTY(EditAnywhere, Category = "Voxel | Rivieres")
	FRiverParams RiverParams;

	/** Pas de UPROPERTY : recalcules a l'identique sur chaque machine, ni sauvegardes ni repliques. */
	TArray<FRiverTrace>  GeneratedRivers;
	TArray<FTerrainZone> GeneratedZones;

	UPROPERTY(EditAnywhere, Category = "Voxel | World")
	int32 MasterWorldSeed = 1338;

	// --- Carte du monde (mission terrain). Depuis la phase 6, le terrain la lit : elle est branchee dans
	//     TerrainConfig (FTerrainConfig::WorldMap), que chaque FChunkGenJob porte deja. Rien a recopier dans le job.
	UPROPERTY(EditAnywhere, Category = "Voxel | Carte du monde")
	FWorldMapParams WorldMapParams;

	/** Immuable une fois publiee : les workers la liront sans verrou. Nulle tant que le calcul n'est pas fini. */
	FWorldMapPtr WorldMap;
	FWorldMapBuildReport WorldMapReport;   // dernier chargement ou calcul (WorldMap.Info)
	uint32 WorldMapChecksum = 0;           // somme de la carte LOCALE
	bool bWorldMapBuildInFlight = false;

	// Somme de la carte du SERVEUR. Chaque client la compare a la sienne (meme principe que les villes).
	UPROPERTY(ReplicatedUsing = OnRep_ServerWorldMapChecksum)
	uint32 ServerWorldMapChecksum = 0;

	UFUNCTION()
	void OnRep_ServerWorldMapChecksum();
	void CheckWorldMapChecksum();
	/** Lance le calcul (ou la lecture du cache) sur un worker ; OnWorldMapReady publie au game thread. */
	void StartWorldMapBuild(bool bForceRebuild);
	void OnWorldMapReady(FWorldMapPtr NewMap, const FWorldMapBuildReport& Report);
	/** Client dont la somme differe : chemin du telechargement (PAS ENCORE IMPLEMENTE, voir le .cpp). */
	void RequestWorldMapFromServer();
	void WorldMapInfo();                                 // commande WorldMap.Info
	void WorldMapExportPng(const FString& FieldName);    // commande WorldMap.Export
	/**
	 * Phase 6 : lit la carte (ou la calcule, une seule fois par graine et par version) SUR LE GAME THREAD, au debut
	 * de BeginPlay, puis la branche dans TerrainConfig. Bloquant (environ 1 s depuis le cache, 11 s la premiere fois),
	 * mais tout ce qui suit (rivieres, villes, chunks, point d'apparition) voit d'emblee le terrain definitif.
	 */
	void LoadWorldMapBlocking();
	void TerrainInfo();                    // commande Terrain.Info
	/** Identite du terrain de base pour les sauvegardes (Persistence/ChunckManagerPersistence.cpp). */
	void GatherTerrainIdentity(FSavedTerrainIdentity& Out) const;
	void TerrainBench(int32 Columns);      // commande Terrain.Bench

	/** Amplification locale de la carte (relief sous 250 m, materiaux) : copiee dans TerrainConfig->MapDetail. */
	UPROPERTY(EditAnywhere, Category = "Voxel | Carte du monde")
	FTerrainMapDetail TerrainMapDetail;
	double FillStartTime = 0.0;
	bool   bFillLogged = false;
	UPROPERTY(EditAnywhere, Category = "Voxel | Debug")
	bool bJobTelemetry = false;
	UPROPERTY(Replicated)
	FVoxelEditJournal EditJournal;
	UPROPERTY(EditAnywhere, Category = "Voxel | Network", meta = (ClampMin = "1"))
	int32 MaxReplicatedOpsPerFrame = 16;

	/** Demi-côté d'une boîte, en chunks de son niveau. DOIT être pair (alignement des trous). */
	UPROPERTY(EditAnywhere, Category = "Voxel | Clipmap", meta = (ClampMin = "2"))
	int32 ClipMapRadius = 16;

	/** Portée garantie de la clipmap, en cm (5 000 000 = 50 km). */
	UPROPERTY(EditAnywhere, Category = "Voxel | Clipmap", meta = (ClampMin = "1.0"))
	double ClipMapViewDistance = 5000000.0;

	UPROPERTY(EditAnywhere, Category = "Voxel | Clipmap")
	bool bUseDebugBoxClipMap = false;

	/** Etat d'execution (derniere origine de chaque niveau) : PAS un reglage, donc pas de UPROPERTY. */
	TArray<FIntVector> LastClipMapOrigins;

	// ===================== Clipmap =====================

	/** Calcule l'ensemble desire et DESSINE les boites de debug. */
	UPROPERTY(EditAnywhere, Category = "Voxel | Clipmap")
	bool bUseClipmapDesiredDebug = false;

	/** Niveau dont on dessine les boites (-1 = aucun dessin). */
	UPROPERTY(EditAnywhere, Category = "Voxel | Clipmap", meta = (ClampMin = "-1"))
	int32 ClipMapDebugLevel = 1;

	/** Periode des logs CLIP DEBIT / CLIP JOBS, en secondes. */
	UPROPERTY(EditAnywhere, Category = "Voxel | Clipmap", meta = (ClampMin = "0.1"))
	float ClipmapRateLogPeriod = 1.0f;

	/** Genere et AFFICHE les chunks de clipmap (visuel seul, sans collision). */
	UPROPERTY(EditAnywhere, Category = "Voxel | Clipmap")
	bool bUseClipmapRender = false;

	/** Niveaux affiches. Changer en cours de jeu : desactiver puis reactiver le rendu. */
	UPROPERTY(EditAnywhere, Category = "Voxel | Clipmap", meta = (ClampMin = "0"))
	int32 ClipmapRenderMinLevel = 1;
	UPROPERTY(EditAnywhere, Category = "Voxel | Clipmap", meta = (ClampMin = "0"))
	int32 ClipmapRenderMaxLevel = 31;

	/** Jobs de generation en parallele (= nombre de generateurs alloues a l'activation). 0 = auto (coeurs).
	 *  Un slot ne sert qu'UN job par frame (le resultat est lu a la frame suivante) : debit max = slots x FPS.
	 *  Avec 6 slots a 50 FPS : 300 jobs/s, ce que tes logs montraient (attente ~3000 jobs). */
	UPROPERTY(EditAnywhere, Category = "Voxel | Clipmap", meta = (ClampMin = "0"))
	int32 ClipmapMaxJobsInFlight = 0;

	/** Nombre de slots effectif (ClipmapMaxJobsInFlight, ou les coeurs si 0). */
	int32 GetClipmapJobSlots() const;

	/** Meshes appliques au plus par frame (cout game thread). */
	UPROPERTY(EditAnywhere, Category = "Voxel | Clipmap", meta = (ClampMin = "1"))
	int32 ClipmapMaxApplyPerFrame = 32;

	/** Duree max (s) pendant laquelle un chunk retire reste affiche en attendant ses remplacants. */
	UPROPERTY(EditAnywhere, Category = "Voxel | Clipmap", meta = (ClampMin = "0.0"))
	float ClipmapReleaseTimeout = 8.0f;

	/** Releases verifiees au plus par frame (cout game thread). */
	UPROPERTY(EditAnywhere, Category = "Voxel | Clipmap", meta = (ClampMin = "1"))
	int32 ClipmapReleaseChecksPerFrame = 512;

	// --- Niveau le plus fin adaptatif a la vitesse

	/** Le niveau le plus fin affiche depend de la vitesse (loi : v_max(L) = capacite * S_L / (96 k)). */
	UPROPERTY(EditAnywhere, Category = "Voxel | Clipmap | Vitesse")
	bool bClipmapSpeedAdaptive = true;

	/** >= 0 : force le niveau le plus fin affiche (test). -1 : automatique. */
	UPROPERTY(EditAnywhere, Category = "Voxel | Clipmap | Vitesse", meta = (ClampMin = "-1"))
	int32 ClipmapForcedFinestLevel = -1;

	/** Constante de temps du lissage de la vitesse, en secondes. */
	UPROPERTY(EditAnywhere, Category = "Voxel | Clipmap | Vitesse", meta = (ClampMin = "0.05"))
	float ClipmapSpeedSmoothing = 0.5f;

	/** Au-dela (m/s, sur UNE frame), le deplacement est une teleportation, pas une vitesse : ignore.
	 *  0 = desactive. Les teleportations du code (spawn, GotoPeak) appellent NotifyPawnTeleported. */
	UPROPERTY(EditAnywhere, Category = "Voxel | Clipmap | Vitesse", meta = (ClampMin = "0.0"))
	float ClipmapTeleportSpeed = 5000.0f;

	/** A appeler apres toute teleportation (transmission instantanee...) : le saut ne compte pas comme une vitesse. */
	UFUNCTION(BlueprintCallable, Category = "Voxel | Clipmap")
	void NotifyPawnTeleported();

	/** En dessous de cette vitesse (m/s), la boite LOD0 n'est JAMAIS remplacee par un niveau grossier :
	 *  marcher, courir, sprinter et se balancer a la toile de ki (SwingMaxSpeed = 60 m/s) gardent les voxels
	 *  de 10 cm : sans eux, la toile ne touche plus le relief et le traverse. Seul le vol rapide degrade.
	 *  Sans ce seuil, v_max(L1) tombait a 1-14 m/s (FPS bas, villes) et la simple marche passait en L3/L4. */
	UPROPERTY(EditAnywhere, Category = "Voxel | Clipmap | Vitesse", meta = (ClampMin = "0.0"))
	float ClipmapMinCoarsenSpeed = 60.0f;

	/** On passe au niveau plus grossier des que v > v_max * cette marge. */
	UPROPERTY(EditAnywhere, Category = "Voxel | Clipmap | Vitesse", meta = (ClampMin = "0.1", ClampMax = "1.0"))
	float ClipmapCoarsenMargin = 0.9f;

	/** On revient au niveau plus fin seulement si v < v_max(fin) * cette marge... */
	UPROPERTY(EditAnywhere, Category = "Voxel | Clipmap | Vitesse", meta = (ClampMin = "0.1", ClampMax = "1.0"))
	float ClipmapRefineMargin = 0.6f;

	/** ... pendant au moins ce temps, en secondes. */
	UPROPERTY(EditAnywhere, Category = "Voxel | Clipmap | Vitesse", meta = (ClampMin = "0.0"))
	float ClipmapRefineDelay = 1.0f;

	/** Valeurs utilisees tant que rien n'est mesure. */
	UPROPERTY(EditAnywhere, Category = "Voxel | Clipmap | Vitesse", meta = (ClampMin = "0.01"))
	float ClipmapDefaultChunkCostMs = 2.0f;
	UPROPERTY(EditAnywhere, Category = "Voxel | Clipmap | Vitesse", meta = (ClampMin = "0.5"))
	float ClipmapDefaultK = 2.0f;

	// --- Ensemble desire
	void UpdateClipmapDesiredDebug();
	void ProcessClipmapResults();
	bool LaunchClipmapBuild(const FIntVector& P0, int32 NumLevels, int32 OpCount);
	void TickClipmapRateLog(const FVector& PlayerPos, int32 NumLevels);

	TSharedPtr<FClipmapDesiredBuilder, ESPMode::ThreadSafe> ClipmapBuilder;
	TSharedPtr<FClipmapResultQueue, ESPMode::ThreadSafe>    ClipmapResultQueue;
	FClipmapDesiredResult ClipmapDesired;          // dernier resultat APPLIQUE
	TArray<FIntVector> ClipmapRequestedOrigins;    // origines du dernier build LANCE
	int32 ClipmapRequestedRadius = INDEX_NONE;
	int32 ClipmapRequestedOpCount = INDEX_NONE;    // nombre de pinceaux au dernier build LANCE
	bool  bClipmapBuildInFlight = false;
	int32 NextClipmapRequestId = 1;
	int32 ClipmapAppliedCount = 0;

	// --- Rendu
	void SetClipmapRenderEnabled(bool bEnable);
	bool IsClipmapLevelRendered(int32 Level) const;
	void OnClipmapChunkAdded(const FClipChunkKey& Key);
	void OnClipmapChunkRemoved(const FClipChunkKey& Key, double Now);
	int32 RefreshClipmapBrushOps();
	void MarkClipmapDirtyForOp(const FVoxelBrushOp& Op);

	// ------------------------------------------------------------------------
	//  Zones d'influence (plateaux, chemins, lits de riviere) : voir FTerrainZones.h
	// ------------------------------------------------------------------------
	/** Zones nees en jeu (ville fondee, route, tests) : journal REPLIQUE, le serveur est le seul ecrivain. */
	UPROPERTY(Replicated)
	FTerrainZoneJournal ZoneJournal;

	/** Ajoute une zone, ou remplace celle de meme Id (Id <= 0 : un Id neuf est attribue).
	 *  SERVEUR seulement. Retourne l'Id, 0 si refusee (zone invalide ou pas d'autorite). */
	int32 AddTerrainZone(FTerrainZone Zone);
	/** Retire une zone par Id. SERVEUR seulement. */
	bool RemoveTerrainZone(int32 ZoneId);
	/** Retire toutes les zones du journal. SERVEUR seulement. */
	void ClearTerrainZones();
	const TArray<FTerrainZone>& GetTerrainZones() const { return TerrainZones; }

	/** Tests (commandes Voxel.Zone.*) : posent une zone sous / devant le premier joueur. */
	void DebugAddPlateauAtPlayer(float RadiusMeters, float FalloffMeters);
	void DebugAddPathFromPlayer(float LengthMeters, float WidthMeters);
	void DebugAddRiverFromPlayer(float LengthMeters, float WidthMeters, float DepthMeters);
	void DebugListZones() const;
	void DebugSurveyTerrain(int32 PointsPerSide, float SpacingMetters) const;

	/** Chunks LOD0 a regenerer apres un changement de zones, au plus N demarrages par frame. */
	UPROPERTY(EditAnywhere, Category = "Voxel | Zones", meta = (ClampMin = "1"))
	int32 ZoneRegenPerFrame = 256;

	void OnZoneJournalChanged();                       // client : ligne recue -> reconstruction au Tick
	void RebuildZonesFromJournal();                    // journal -> liste -> ApplyTerrainZoneList
	void ApplyTerrainZoneList(const TArray<FTerrainZone>& NewList);
	void ProcessZoneRegen();
	void MarkClipmapDirtyForRect(const FTerrainZoneRect& Rect);

	TArray<FTerrainZone> TerrainZones;                 // liste appliquee (serveur ET clients)
	bool  bZoneJournalDirty = false;
	int32 NextZoneId = 1;
	int32 ZoneVersion = 0;                             // +1 a chaque changement : relance la clipmap
	int32 ClipmapRequestedZoneVersion = 0;
	TArray<FTerrainZoneRect> PendingDesiredPurge;      // colonnes a oublier au prochain ensemble desire
	TArray<FTerrainZoneRect> PendingClipmapPurge;      // ... au prochain build de la clipmap
	TSet<FIntVector> ZoneRegenPending;                 // chunks LOD0 charges a regenerer
	/** Anciennes configs gardees en vie : un cache compare des ADRESSES de config ; une adresse liberee
	 *  puis reutilisee par une nouvelle config ferait croire a un cache valide (probleme ABA). */
	TArray<TSharedPtr<FTerrainConfig, ESPMode::ThreadSafe>> RetiredTerrainConfigs;
	void SortClipmapPending(const FIntVector& P0);
	void DispatchClipmapJobs();
	void ProcessClipmapJobResults();
	void ProcessClipmapReleases(double Now, const FIntVector& P0, int32 NumLevels);
	void ApplyClipmapMesh(const FClipChunkKey& Key, FChunckMeshData&& Mesh);
	URealtimeMeshComponent* AcquireClipmapComponent(const FClipChunkKey& Key);
	void ReleaseClipmapComponent(const FClipChunkKey& Key);

	UPROPERTY()
	TArray<TObjectPtr<URealtimeMeshComponent>> ClipmapAllComponents;   // reference GC de TOUS les composants
	TArray<URealtimeMeshComponent*> ClipmapFreeComponents;             // composants caches, prets a resservir
	TMap<FClipChunkKey, URealtimeMeshComponent*> ClipmapComponents;     // chunk -> composant affiche
	TSet<FClipChunkKey> ClipmapHasGroup;                                // chunks dont le mesh a un section group
	TSet<FClipChunkKey> ClipmapActive;                                  // chunks voulus a l'affichage
	TArray<FClipChunkKey> ClipmapPending;                               // a generer, priorite max a la FIN
	TSet<FClipChunkKey> ClipmapPendingSet;
	bool bClipmapPendingDirtySort = false;
	TMap<FClipChunkKey, double> ClipmapPendingRelease;                  // retires mais encore affiches
	TMap<FClipChunkKey, int32> ClipmapVersions;                         // garde d'obsolescence des jobs
	TArray<TSharedPtr<FTerrainGenerator, ESPMode::ThreadSafe>> ClipmapGenSlots;
	TArray<int32> ClipmapFreeGenSlots;
	int32 ClipmapJobsInFlight = 0;
	TSharedPtr<FClipmapChunkResultQueue, ESPMode::ThreadSafe> ClipmapChunkResultQueue;
	bool bClipmapRenderActive = false;
	// (Les pinceaux de la clipmap sont lus dans BrushIndex : plus de copie ni de rescan par frame.)

	// --- Integration avec le systeme LOD0 existant

	/** La clipmap REMPLACE les clusters LOD1-3 : l'ancien systeme ne garde que du LOD0, dans la boite
	 *  du niveau 0 de la clipmap (= le trou de l'anneau 1). Exige ClipmapRenderMinLevel = 1. */
	UPROPERTY(EditAnywhere, Category = "Voxel | Clipmap | Integration")
	bool bClipmapReplaceClusters = false;

	/** Duree max (s) d'un passage de relais LOD0 <-> clipmap avant de forcer : jamais de blocage permanent. */
	UPROPERTY(EditAnywhere, Category = "Voxel | Clipmap | Integration", meta = (ClampMin = "0.0"))
	float ClipmapHandoffTimeout = 3.0f;

	/** Boite LOD0 : ne genere PAS les chunks PROUVES pleins (sous la surface ET sans grotte possible) :
	 *  aucune face visible. Au sol, c'etait ~85 % des chunks de la boite : la cause du lag a chaque deplacement.
	 *  Les grottes, elles, sont toujours generees (preuve : FTerrainGenerator::IsBoxCaveFree). */
	UPROPERTY(EditAnywhere, Category = "Voxel | Clipmap | Integration")
	bool bClipmapLOD0CullDeepRock = true;

	/** Anneaux de la clipmap : affiche les grottes (un chunk plein par la hauteur n'est retire que s'il est
	 *  prouve sans grotte). Faux : ancien comportement, aucune grotte hors de la boite LOD0. */
	UPROPERTY(EditAnywhere, Category = "Voxel | Clipmap | Grottes")
	bool bClipmapCaveAware = true;

	/** Distance (m, de Chebyshev) jusqu'a laquelle les grottes enfouies sont affichees par les anneaux.
	 *  Cout mesure (R = 20, au sol) : 64 m -> +0 %, 150 m -> +20 a 40 %, 300 m -> +50 a 85 % de chunks de clipmap. */
	UPROPERTY(EditAnywhere, Category = "Voxel | Clipmap | Grottes", meta = (ClampMin = "0.0"))
	float ClipmapCaveViewDistance = 150.0f;

	/** Au-dela : grottes affichees a moins de N chunks (du niveau) sous la surface (entrees vues de loin).
	 *  Cher : 1 coute ~1200 chunks PAR niveau grossier (un gros chunk touche presque toujours une grotte). */
	UPROPERTY(EditAnywhere, Category = "Voxel | Clipmap | Grottes", meta = (ClampMin = "0"))
	int32 ClipmapCaveSurfaceChunks = 0;

	/** La sphere d'un pinceau touche-t-elle la boite LOD0 d'un joueur ? (redemande l'ensemble desire) */
	bool IsBrushTouchingLOD0Box(const FVoxelBrushOp& Op) const;

	bool FindClipmapCoveringKey(const FIntVector& Coord0, const FIntVector& P0, int32 NumLevels, FClipChunkKey& OutKey) const;
	bool ShouldDeferLOD0Unload(const FIntVector& Coord0, const FIntVector& P0, int32 NumLevels, double Now);
	bool IsLOD0FootprintReady(const FClipChunkKey& Key, const FIntVector& P0) const;

	/** La region du chunk (Level, Coord) est-elle couverte par des chunks AFFICHES (ou prouves vides) ?
	 *  Descend vers les niveaux fins (trou), monte vers les grossiers (hors boite), finit sur la boite LOD0.
	 *  Budget : nombre de cles visitees au plus ; epuise -> false (on attend, le delai liberera). */
	bool IsClipmapRegionCovered(int32 Level, const FIntVector& Coord, const FIntVector& P0, int32 NumLevels, int32& Budget) const;
	/** L'ensemble desire de la clipmap est-il a jour pour l'anneau Level (origines de Level et Level - 1) ? */
	bool IsClipmapDesiredUpToDate(int32 Level, const FIntVector& P0) const;

	bool bClipmapReplaceClustersApplied = false;     // dernier etat vu par Tick (detecte le basculement)
	TSet<FClipChunkKey> ClipmapReady;                // chunks de clipmap dont le mesh est applique (ou vide)
	TMap<FIntVector, double> LOD0UnloadDeferSince;   // chunks LOD0 dont le dechargement attend leur remplacant
	int32 ClipmapHandoffTimeouts = 0;                // relais forces par le delai (doit rester rare)

	// --- Jointures entre niveaux (fissures)

	/** Ferme les faces d'un chunk de clipmap dont le voisin n'est pas du meme niveau (mur = jupe voxel). */
	UPROPERTY(EditAnywhere, Category = "Voxel | Clipmap | Jointures")
	bool bClipmapSealBorders = true;

	/** Comparaison : ferme les 6 faces de TOUS les chunks. Zero remaillage quand les anneaux bougent,
	 *  mais plus de triangles. A mesurer contre le mode cible (CLIP JOBS / stat unit). */
	UPROPERTY(EditAnywhere, Category = "Voxel | Clipmap | Jointures")
	bool bClipmapSealAllFaces = false;

	bool  IsClipmapSameLevelShown(int32 Level, const FIntVector& Coord) const;
	uint8 ComputeClipmapSealMask(const FClipChunkKey& Key) const;
	void  RequeueClipmapForSeal(const FClipChunkKey& Key);
	void  SealClipmapAfterShapeChange(bool bOldValid, const FIntVector& OldP0, int32 OldFinest, bool bOldFullBox);

	TMap<FClipChunkKey, uint8> ClipmapBuiltSeal;     // faces fermees dans le mesh AFFICHE de chaque chunk
	int32 ClipmapWindowSeals = 0;                    // remaillages pour jointure, fenetre de log

	// --- Mesure du rendu : dit OU est le cout (composants, triangles, memoire) avant de choisir la suite
	void SetClipmapQuads(const FClipChunkKey& Key, int32 Quads);
	void DumpClipmapRenderStats();                   // commande console Voxel.Clipmap.Stats

	TMap<FClipChunkKey, int32> ClipmapQuads;         // quads du mesh AFFICHE, par chunk de clipmap
	int64 ClipmapTotalQuads = 0;

	// --- Regroupement des niveaux lointains : UN composant, UN buffer, donc UN draw call par passe,
	//     pour un bloc de B x B x B chunks d'un meme niveau. Chaque chunk garde ses quads compresses
	//     en cache : une modification ne regenere que SON chunk, puis le bloc est reassemble.

	UPROPERTY(EditAnywhere, Category = "Voxel | Clipmap | Regroupement")
	bool bClipmapBatchFarLevels = false;

	/** Premier niveau regroupe. La part de mises a jour du niveau L vaut ~2^-L : on regroupe la ou ca bouge peu. */
	UPROPERTY(EditAnywhere, Category = "Voxel | Clipmap | Regroupement", meta = (ClampMin = "1", ClampMax = "30"))
	int32 ClipmapBatchMinLevel = 4;

	/** Cote d'un bloc, en chunks du niveau. 4 -> jusqu'a 64 chunks par composant. */
	UPROPERTY(EditAnywhere, Category = "Voxel | Clipmap | Regroupement", meta = (ClampMin = "2", ClampMax = "8"))
	int32 ClipmapBatchSize = 4;

	/** Assemblages de blocs simultanes (threads du pool). */
	UPROPERTY(EditAnywhere, Category = "Voxel | Clipmap | Regroupement", meta = (ClampMin = "1"))
	int32 ClipmapMaxBlocJobsInFlight = 2;

	/** Meshes de blocs envoyes au rendu par frame (chaque envoi peut peser plusieurs Mo). */
	UPROPERTY(EditAnywhere, Category = "Voxel | Clipmap | Regroupement", meta = (ClampMin = "1"))
	int32 ClipmapMaxBlocApplyPerFrame = 2;

	bool          IsClipmapBatched(int32 Level) const;
	FClipChunkKey GetClipmapBlocKey(const FClipChunkKey& Key) const;
	FVector3f     GetClipmapMeshOffset(const FClipChunkKey& Key) const;
	int32         CountClipmapPrimitives() const;
	URealtimeMeshComponent* PopOrCreateClipmapComponent();
	void          ApplyClipmapBatchedQuads(const FClipChunkKey& Key, TArray<uint64>&& Quads);
	void          ReleaseClipmapBatchedChunk(const FClipChunkKey& Key);
	void          MarkClipmapBlocDirty(const FClipChunkKey& BlocKey);
	void          ProcessClipmapBlocs();

	// Reglages EN VIGUEUR : figes a l'activation du rendu (un chunk doit etre libere avec la regle qui l'a place).
	bool  bClipmapBatchApplied = false;
	int32 ClipmapBatchMinLevelApplied = 4;
	int32 ClipmapBatchSizeApplied = 4;

	TMap<FClipChunkKey, FClipmapBloc> ClipmapBlocs;                     // bloc -> composant, membres, versions
	TSet<FClipChunkKey> ClipmapDirtyBlocs;                              // blocs a reassembler
	TMap<FClipChunkKey, TSharedPtr<const TArray<uint64>, ESPMode::ThreadSafe>> ClipmapChunkQuads;   // chunk regroupe -> quads
	TSharedPtr<FClipmapBlocResultQueue, ESPMode::ThreadSafe> ClipmapBlocResultQueue;
	int32 ClipmapBlocJobsInFlight = 0;
	int32 ClipmapBlocStamp = 0;          // compteur unique : incarnations ET versions ne se repetent jamais
	int32 ClipmapBatchedChunks = 0;      // chunks affiches via un bloc (= somme des Members)
	int64 ClipmapCachedQuads = 0;        // quads en cache (8 octets chacun)

	// --- Vitesse
	void UpdateClipmapSpeed(const FVector& PlayerPos, double Now);
	double ComputeClipmapVMax(int32 Level) const;
	void UpdateClipmapFinestLevel(double Now, int32 NumLevels);

	double  ClipmapSpeedEma = 0.0;                 // m/s, lissee, 3D
	bool    bClipmapSpeedSkipNextSample = false;   // pose par NotifyPawnTeleported
	int32   ClipmapTeleportsIgnored = 0;           // sauts ignores (journal)
	FVector ClipmapSpeedLastPos = FVector::ZeroVector;
	double  ClipmapSpeedLastTime = 0.0;
	double  ClipmapChunkCostEmaMs = -1.0;          // c mesure (gen + mesh), -1 = pas encore mesure
	int32   ClipmapFinestLevel = 0;
	bool    bClipmapFinestFullBox = false;
	double  ClipmapRefineSince = 0.0;
	int32   ClipmapRequestedFinest = INDEX_NONE;   // au dernier build LANCE
	bool    bClipmapRequestedFinestFull = false;

	// --- Mesures
	double  ClipmapWindowStart = 0.0;
	FVector ClipmapWindowStartPos = FVector::ZeroVector;
	TArray<int32> ClipmapWindowAdded;
	int32  ClipmapWindowBuilds = 0;
	double ClipmapWindowMsSum = 0.0;
	double ClipmapWindowMsMax = 0.0;
	TArray<int32>  ClipmapWindowJobs;
	TArray<double> ClipmapWindowGenMs;
	TArray<double> ClipmapWindowMeshMs;

	inline static FIntVector Dirs[6] = { {-1,0,0},{1,0,0},{0,-1,0},{0,1,0},{0,0,-1},{0,0,1} };
	TQueue<FIntVector> PendingUnloadQueue;

	TQueue<FIntVector> PendingSpawnQueue;

	TSet<FIntVector> PendingSpawnSet;

	TQueue<FIntVector> PendingTransitionQueue;

	TSet<FIntVector> PendingTransitionSet;


	TSet<FIntVector> PendingUnloadSet;

	TSet<FIntVector> PendingClusterTier1;
	TSet<FIntVector> PendingClusterTier2;
	TSet<FIntVector> PendingClusterTier3;

	FClusterTierOrder ClusterOrderTier1;
	FClusterTierOrder ClusterOrderTier2;
	FClusterTierOrder ClusterOrderTier3;
	FIntVector LastClusterSortCenter = FIntVector(MAX_int32);
	//TSet<FIntVector> PendingClusterTier4;
	//TSet<FIntVector> PendingClusterTier5;

	TMap<FIntVector, int32> ClusterMeshVersionTier1;
	TMap<FIntVector, int32> ClusterMeshVersionTier2;
	TMap<FIntVector, int32> ClusterMeshVersionTier3;


	bool bVisibilityInitialized;

	bool bNeedsInitialBuild = true;

	bool bPlayerChangedChunk;

	bool bStreamingSettingsDirty;

	bool bForceVisibilityRefresh;

	UPROPERTY(EditAnywhere, Category = "Voxel | Performance")
	int32 MaxClusterDispatchPerFrame = 64;
	UPROPERTY(EditAnywhere, Category = "Voxel | Performance")
	int32 MaxClusterSkipPerFrame = 64;
	UPROPERTY(EditAnywhere, Category = "Voxel | Culling")
	bool bVerifyFastSolid = true;
	int64 FastSolidMiss = 0;

	UPROPERTY(EditAnywhere, Category = "Voxel")
	int32 BrickSize = 32; //32 voxels en LOD0


	//TMap<FIntVector, uint64>       DirtyChuncks;
	//TQueue<FPendingMeshRequest>    PendingMeshToApply;

	TSet<FIntVector> DirtyChuncks;
	TSet<FIntVector> PendingLODMesh;
	UPROPERTY(EditAnywhere, Category = "Voxel")
	TSubclassOf<AVoxelChunck> VoxelChunckClass;

	UPROPERTY()
	AVoxelWorld* VoxelWorld;
	UPROPERTY(EditAnywhere)
	int VoxelSize = 10;

	UPROPERTY(EditAnywhere)
	int ChunkSize = 32;

	//void UpdateVisibleChunks(const FVector& PlayerLocation);
	UPROPERTY(EditAnywhere, Category = "Voxel | FieldOfView")
	int32 HorizontalViewDistance = 50;
	UPROPERTY(EditAnywhere, Category = "Voxel | FieldOfView")

	int32 VerticalViewDistance = 20;

	FTimerHandle SafeSpawnTimer;
	void TrySafeSpawn();
	TSet<TWeakObjectPtr<APawn>> SafeSpawnedPawns;   // deja places : chaque pawn ne l'est qu'une fois
	/** Vrai quand le calcul des rivieres est revenu (et les villes generees dans le meme rappel) : TrySafeSpawn l'attend. */
	bool bRiversGenerated = false;
	/** Au-dela de ce delai (s) apres BeginPlay, le pawn est pose meme si les rivieres ne sont pas revenues (filet). */
	UPROPERTY(EditAnywhere, Category = "Voxel | Spawn", meta = (ClampMin = "1"))
	float SafeSpawnMaxWaitSeconds = 60.0f;
	double SafeSpawnStartTime = -1.0;

	/** Recherche du sol a l'apparition : au-dessus (structures) et en dessous (crateres) de la surface. */
	UPROPERTY(EditAnywhere, Category = "Voxel | Spawn", meta = (ClampMin = "1"))
	int32 SafeSpawnMaxUpVoxels = 4096;      // 409 m
	UPROPERTY(EditAnywhere, Category = "Voxel | Spawn", meta = (ClampMin = "1"))
	int32 SafeSpawnMaxDownVoxels = 20000;   // 2 km : cratere sous le point d'apparition

	UPROPERTY(EditAnywhere, Category = "Voxel | LOD")
	TArray<float> LODDistances = { 3000.0f, 6500.0f, 10000.0f, 144000.0f };
	UPROPERTY(EditAnywhere, Category = "Voxel | LOD")
	int MaxLOD = 3;

	UPROPERTY(EditAnywhere, Category = "Voxel | Spawn")
	float PlayerSpawnHeight = 110.0f;

	UPROPERTY(EditAnywhere, Category = "Voxel | Performance")
	int32 MaxSpawnPerFrame = 3000;
	UPROPERTY(EditAnywhere, Category = "Voxel | Performance")
	int32 MaxUnloadPerFrame = 3000;
	UPROPERTY(EditAnywhere, Category = "Voxel | Performance")
	int MaxRebuildPerFrame = 3000;
	UPROPERTY(EditAnywhere, Category = "Voxel | Performance")
	int32 MaxGenPerFrameJob = 3000;

	UPROPERTY(EditAnywhere, Category = "Voxel | Culling")
	float CaveLipschitz = 1.0f;
	int64 ShadowPredicted = 0;
	int64 ShadowMiss[4] = {};
	TMap<FIntPoint, FIntVector> ColumnHeightMap;
	float LastUpdateTime = 0.0f;
	bool bForceUpdate = true;
	FIntVector LastPlayerChunk = FIntVector::ZeroValue;
	TMap<APawn*, FIntVector> LastPlayerChunks;
	bool bNeedUpdate;
	TQueue<FIntVector, EQueueMode::Mpsc> PendingMeshToApply;
	TQueue<FIntVector> ChunckGenerationQueue;
	TQueue<FChunkGenJob, EQueueMode::Mpsc> ChunckGenerationJobQueue;
	TQueue<FChunkGenResult, EQueueMode::Mpsc> ChunckGenerationResult;
	TQueue<FIntVector, EQueueMode::Mpsc> PendingClusterCoordToApply;
	TQueue<FClusterGenResult, EQueueMode::Mpsc> ClusterGenerationResult;
	TArray<FRunnableThread*> WorkerThreads;
	TArray<ChunckGenWorker*> Workers;
	FCriticalSection DequeueMutex;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voxel")
	TObjectPtr<UMaterialInterface> ClusterMaterial;

	//TArray<TObjectPtr<AClusterChunk>> ClusterPool;

	int32 NumWorkers = 14;

	int32 NumThreads;
	int MaxGenPerFrame;

	int32 CurrentMeshJob = 0;
	int32 CurrentClusterMeshJob = 0;
	int32 MaxClusterMeshJob = 3;
	UPROPERTY(EditAnywhere, Category = "Voxel | Performance")
	int32 MaxMeshJob;
	UPROPERTY(EditAnywhere, Category = "Voxel | Performance")
	int32 MaxClusterInFlight = 128;   // places de mesh cluster, independantes du LOD0

	UPROPERTY(EditAnywhere, Category = "Voxel | Performance")
	int32 MaxChunkMeshInFlight = 32; // places de mesh LOD0
	int32 DesiredLOD;
	TMap<FIntVector, FChunkJobTelemetry> JobTelemetryMap;

	UPROPERTY() TMap<FIntVector, URealtimeMeshComponent*> ClusterPoolTier1;   // idem Tier2, Tier3
	UPROPERTY() TMap<FIntVector, URealtimeMeshComponent*> ClusterPoolTier2;
	UPROPERTY() TMap<FIntVector, URealtimeMeshComponent*> ClusterPoolTier3;
	UPROPERTY() TMap<FIntVector, TObjectPtr<UInstancedStaticMeshComponent>> ClusterPoolTreeTier0;
	TSet<FIntVector> ClusterHasGroupTier1;
	TSet<FIntVector> ClusterHasGroupTier2;
	TSet<FIntVector> ClusterHasGroupTier3;

	TMap<FIntVector, TArray<FChunckMeshData>> ClusterMapTier1;
	TMap<FIntVector, TArray<FChunckMeshData>> ClusterMapTier2;
	TMap<FIntVector, TArray<FChunckMeshData>> ClusterMapTier3;


	// Terrain : la SEULE source est TerrainConfig (lue par FTerrainGenerator). Les anciens reglages
	// (SurfaceNoise, CaveNoise, SurfaceAmplitude, CaveFrequency, CaveThreshold, SeaLevel...) n'etaient
	// lus par personne : ils faisaient croire qu'on reglait le terrain alors qu'on ne reglait rien.
	UPROPERTY(EditAnywhere)
	int   BaseHeight;               // niveau moyen du sol, recopie dans TerrainConfig au BeginPlay
	TSharedPtr<FTerrainConfig, ESPMode::ThreadSafe> TerrainConfig;
	FTerrainGenerator TerrainGenerator;

int32 NextGenerationId = 1;
TSet<FIntVector> PendingCommitSet;
TSet<FIntVector> ChunksAwaitingMesh;

UPROPERTY(EditAnywhere, Category = "Voxel | LOD")
float LODSwapWatchdogSeconds = 30.0f;

UPROPERTY(EditAnywhere, Category = "Voxel | LOD")
int32 MaxConcurrentLODTransitions = 512;

int32 NextBrushSeq = 0;
FCriticalSection TelemetryMutex;
UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Voxel")
TObjectPtr<UMaterialInterface> VoxelMaterial;
UPROPERTY(EditAnywhere) 
float TelemetryAlertThresholdSeconds = 0.25f;

// --- Semis d'arbres (debug, etape 2) --------------------------------
UPROPERTY(EditAnywhere, Category = "Trees")
int32 TreeWorldSeed = 1337;

UPROPERTY(EditAnywhere, Category = "Trees")
float TreeForestWeveLength = 200000.0f;

UPROPERTY(EditAnywhere, Category = "Trees")
float TreeGlobalDensityScale = 1.0f;

UPROPERTY(EditAnywhere, Category = "Trees")
float TreeMinDensity = 0.0f;

UPROPERTY(EditAnywhere, Category = "Trees")
float TreeCellSize = 1000.0f;

UPROPERTY(EditAnywhere, Category = "Trees")
float TreeJitterRatio = 0.5f;
UPROPERTY(EditAnywhere, Category = "Trees")
float TreeScaleMin = 0.8f;
UPROPERTY(EditAnywhere, Category = "Trees")
float TreeScaleMax = 1.3f;


UPROPERTY(EditAnywhere, Category = "Trees")
TObjectPtr<UStaticMesh> TreeMesh;
UPROPERTY(EditAnywhere, Category = "Trees")
TMap<FIntVector, TObjectPtr<UInstancedStaticMeshComponent>> TreeISMPerChunk;

/** Console : TreeDebugScatter 200 */
UFUNCTION(Exec)
void TreeDebugScatter(float RadiusMeters);
UFUNCTION(Exec)
void MeasureCaveSlope(int32 Samples);


std::atomic<bool> bIsShuttingDown;


int PendingMeshClusterCount;
int PendingClusterGenCount;
TMap<FIntVector, int32> ChunkAlreadyBuilt;
TMap<FIntVector, int32> ChunkAlreadyBuiltTier1;
TMap<FIntVector, int32> ChunkAlreadyBuiltTier2;
TMap<FIntVector, int32> ChunkAlreadyBuiltTier3;

TMap<FIntVector, uint64> LastRequestFrameClusterTier1;
TMap<FIntVector, uint64> LastRequestFrameClusterTier2;
TMap<FIntVector, uint64> LastRequestFrameClusterTier3;

TMap<FIntVector, uint64> FirstRequestFrameClusterTier1;
TMap<FIntVector, uint64> FirstRequestFrameClusterTier2;
TMap<FIntVector, uint64> FirstRequestFrameClusterTier3;

UPROPERTY(EditAnywhere, Category = "Voxel | Performance")
int32 ClusterSettleFrames = 5;      // silence requis avant dispatch

UPROPERTY(EditAnywhere, Category = "Voxel | Performance")
int32 ClusterMaxWaitFrames = 30;    // plafond de patience
UPROPERTY(EditAnywhere, Category = "Voxel | Performance")
float GenDispatchBudgetMs = 2.0f;
UPROPERTY(EditAnywhere, Category = "Voxel | Performance")
float ClusterBudgetMs = 8.0f;

FVector LastRebuildPosition = FVector::ZeroVector;

UPROPERTY(EditAnywhere, Category = "Voxel | LOD")
float LODRebuildDistance = 400.0f;

int64 LastGenCount = 0;

UPROPERTY()
int32 AbsoluteStepCeiling = 8000;

FPipelineStats PipeTotal;      // cumule depuis BeginPlay
FPipelineStats PipeLast;       // cliche de la derniere ligne de log
double PipeLastLogTime = 0.0;
int32 PipeFrames = 0;          // frames ecoulees depuis la derniere ligne
int32 LastClusterBudget = 0;
FOnBrushOpCommitted OnBrushOpCommitted;

private:
	void FlushPendingSettlementEdits();
	void ApplySettlementEdit(const FSettlementEditEntry& Entry);
	void RegenerateVoxelBox(const FIntVector& MinVox, const FIntVector& MaxVox);
	void FlushReplicatedBrushOps();	//CIENT : Applique dans l'ordre des Seq ce qui est prêt et est appélé chaque Tick
	void ApplyLoadedSettlements(const FSavedSettlementBlock& Block, const FString& LoadedPath);
	void ApplyPendingVoxelJournal();
	void GatherWorldJournals(FWorldJournalSaveData& Out);
	void StartJournalAutosave();
	void AutosaveWorldJournals();

	TUniquePtr<FWorldJournalSaveData> PendingVoxelJournal;   // voxels lus, en attente de VoxelWorld
	TUniquePtr<FSavedSettlementBlock> PendingSettlementSave; // villes lues, en attente du plan de base (GenerateSettlements)
	FString LoadedSavePath;                                  // fichier reellement lu (principal ou .bak)
	void ApplyPendingSettlementSave();                       // fin de GenerateSettlements (serveur)
	TFuture<bool> JournalSaveFuture;                         // ecriture en tache de fond en cours
	FTimerHandle JournalAutosaveTimer;
	uint32 SettlementBaselineChecksum = 0;   // somme du plan de villes AVANT la phase 7
	uint32 LastSavedBodyCrc = 0;             // pour sauter une sauvegarde identique
	uint32 InFlightBodyCrc = 0;
	bool bJournalLoadDone = false;           // aucune sauvegarde avant la fin du chargement
	bool bJournalSaveBlocked = false;        // fichier illisible au demarrage : on n'ecrase rien
	TMap<int32, FVoxelBrushOp> PendingReplicatedOps; //CLIENT : Opérations reçues mais pas encore appliquées
	int32 NextSeqToApply = 0; //Client Prochaine Seq à appliquer. DOIT valoir la vaneul initiale de NextBrushSeq sur le serveur donc si dans le header de FVoxelBrushOp NextBrushSeq = 0 ici NextSeqToApply = 0;
	int32 NextSettlementSeq = 1;
	int32 NextSettlementApplySeq = 1;
	TMap<int32, FSettlementEditEntry> PendingSettlementEdits;
};

