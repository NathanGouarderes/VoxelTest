// =====================================================================
//  AChunckManager : sauvegarde et chargement des journaux du monde.
//
//  Ces fonctions sont des MEMBRES de AChunckManager (declares dans ChunckManager.h),
//  ecrits dans un fichier a part pour ne pas alourdir ChunckManager.cpp.
//  Tout se passe sur le SERVEUR (ou en Standalone) : un client ne sauve rien,
//  il recoit l'etat par les journaux repliques.
//
//  Chronologie :
//    BeginPlay (fin)  -> LoadWorldJournals : lecture du fichier ;
//                        voxels des que VoxelWorld est connu (BeginPlay ou 1er Tick) ;
//                        villes des que le plan de BASE existe : tout de suite sans rivieres,
//                        sinon a la fin de GenerateSettlements (ApplyPendingSettlementSave).
//    toutes les N s   -> SaveWorldJournals(false) : photo sur le game thread, ecriture en tache de fond.
//    EndPlay (debut)  -> ShutdownWorldJournals : derniere sauvegarde, SYNCHRONE.
// =====================================================================

#include "ChunckManager.h"
#include "VoxelWorld.h"
#include "VoxelMath.h"
#include "Persistence/WorldJournalSave.h"
#include "Settlement/SettlementJournal.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Async/Async.h"
#include "Misc/Crc.h"
#include "Misc/Paths.h"
#include "Misc/DateTime.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

static TAutoConsoleVariable<int32> CVarVoxelSaveEnabled(
	TEXT("voxel.Save.Enabled"),
	1,
	TEXT("0 = aucune sauvegarde des journaux (tests destructifs que l'on ne veut pas garder)."),
	ECVF_Default);

void AChunckManager::GatherTerrainIdentity(FSavedTerrainIdentity& Out) const
{
	// Le terrain REELLEMENT utilise : sans carte branchee, c'est l'ancien generateur (version 1).
	const FTerrainConfig* Cfg = TerrainGenerator.GetConfig();
	const FWorldMap* Map = Cfg ? Cfg->WorldMap.Get() : nullptr;
	Out = FSavedTerrainIdentity();
	Out.bPresent = true;
	Out.TerrainGeneratorVersion = (Map && TerrainGenerator.UsesWorldMap()) ? TerrainGeneratorVersion : 1;
	if (Out.TerrainGeneratorVersion >= 2)
	{
		Out.WorldMapGeneratorVersion = (uint32)WorldMapGeneratorVersion;
		Out.WorldMapChecksum = WorldMapChecksum;
		Out.AnchorXVox = Map->GetAnchorXVox();
		Out.AnchorYVox = Map->GetAnchorYVox();
	}
}

FString AChunckManager::GetWorldSavePath() const
{
	// Saved/VoxelWorld/<slot>.vxsave : dans le dossier du projet en editeur, a cote du .exe en jeu package.
	const FString Slot = FPaths::MakeValidFileName(WorldSaveSlot.IsEmpty() ? FString(TEXT("World")) : WorldSaveSlot);
	return FPaths::ProjectSavedDir() / TEXT("VoxelWorld") / (Slot + TEXT(".vxsave"));
}

// =====================================================================
//  Chargement
// =====================================================================

void AChunckManager::LoadWorldJournals()
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_LoadWorldJournals);
	if (!HasAuthority() || bJournalLoadDone)
	{
		return;
	}
	const double T0 = FPlatformTime::Seconds();

	const FString Path = GetWorldSavePath();
	FWorldJournalSaveData Data;
	FString LoadedPath;
	FString Report;
	const EWorldJournalLoad Result = FWorldJournalSaveFile::LoadWithBackup(Path, Data, LoadedPath, Report);

	if (Result == EWorldJournalLoad::NoFile)
	{
		UE_LOG(LogTemp, Display, TEXT("SAVE | aucune sauvegarde (%s) : nouveau monde"), *Path);
		bJournalLoadDone = true;
		StartJournalAutosave();
		return;
	}
	if (Result == EWorldJournalLoad::Unreadable)
	{
		// On NE sauvegarde plus : ecraser un fichier abime detruirait peut-etre la seule copie recuperable.
		UE_LOG(LogTemp, Error, TEXT("SAVE | sauvegarde ILLISIBLE, sauvegarde desactivee pour cette session.\n%s")
			TEXT("Deplace ou supprime ces fichiers pour repartir d'un monde neuf, puis relance."), *Report);
		bJournalSaveBlocked = true;
		bJournalLoadDone = true;
		return;
	}
	if (Result == EWorldJournalLoad::LoadedBackup)
	{
		UE_LOG(LogTemp, Warning, TEXT("SAVE | fichier principal inutilisable, chargement du .bak.\n%s"), *Report);
	}

	// Terrain de base (phase 6) : un journal ne vaut que sur le terrain ou il a ete ecrit. Autre generateur ou
	// autre carte = refus PROPRE : le fichier est mis de cote (renomme, jamais efface) et on part d'un monde neuf.
	{
		FSavedTerrainIdentity Now;
		GatherTerrainIdentity(Now);
		const FSavedTerrainIdentity& Was = Data.Terrain;   // absente = version 1 (valeurs par defaut)
		const bool bSame = Was.TerrainGeneratorVersion == Now.TerrainGeneratorVersion
			&& (Now.TerrainGeneratorVersion < 2 || (Was.WorldMapGeneratorVersion == Now.WorldMapGeneratorVersion
				&& Was.WorldMapChecksum == Now.WorldMapChecksum && Was.AnchorXVox == Now.AnchorXVox && Was.AnchorYVox == Now.AnchorYVox));
		if (!bSame)
		{
			const FString Suffix = FString::Printf(TEXT(".terrain_v%d_%08x.old"), Was.TerrainGeneratorVersion, Was.WorldMapChecksum);
			IFileManager& FM = IFileManager::Get();
			bool bMoved = FM.Move(*(Path + Suffix), *Path, /*bReplace*/ true);
			const FString Bak = Path + TEXT(".bak");
			if (FM.FileExists(*Bak))
			{
				bMoved = FM.Move(*(Bak + Suffix), *Bak, true) && bMoved;
			}
			UE_LOG(LogTemp, Error, TEXT("SAVE | sauvegarde REFUSEE : terrain v%d (carte %08x, version %u, origine %lld, %lld) dans le fichier, v%d (carte %08x, version %u, origine %lld, %lld) dans le jeu. %s"),
				Was.TerrainGeneratorVersion, Was.WorldMapChecksum, Was.WorldMapGeneratorVersion, Was.AnchorXVox, Was.AnchorYVox,
				Now.TerrainGeneratorVersion, Now.WorldMapChecksum, Now.WorldMapGeneratorVersion, Now.AnchorXVox, Now.AnchorYVox,
				bMoved ? *FString::Printf(TEXT("Fichier mis de cote (%s) : nouveau monde."), *Suffix)
				       : TEXT("Impossible de le mettre de cote : sauvegarde desactivee pour ne pas l'ecraser."));
			bJournalSaveBlocked = !bMoved;
			bJournalLoadDone = true;
			if (bMoved)
			{
				StartJournalAutosave();
			}
			return;
		}
	}

	// Empreinte : les positions sont en voxels MONDE, elles restent valides si ChunkSize change ;
	// mais un autre VoxelSize ou une autre graine posent les crateres sur un autre terrain.
	if (Data.VoxelSizeCm != (int32)VoxelSize)
	{
		UE_LOG(LogTemp, Warning, TEXT("SAVE | VoxelSize %d cm dans la sauvegarde, %d cm dans le jeu : les modifications seront a la mauvaise echelle"),
			Data.VoxelSizeCm, (int32)VoxelSize);
	}
	// ADAPTER : TerrainConfig = le TSharedPtr<FTerrainConfig> qui porte la graine (renomme-le si besoin).
	if (TerrainConfig.IsValid() && Data.MasterSeed != (int64)TerrainConfig->Global.MasterSeed)
	{
		UE_LOG(LogTemp, Warning, TEXT("SAVE | graine %lld dans la sauvegarde, %lld dans le jeu : le terrain a change sous les crateres"),
			Data.MasterSeed, (int64)TerrainConfig->Global.MasterSeed);
	}

	UE_LOG(LogTemp, Display, TEXT("SAVE | %s (du %s UTC) : %d pinceaux, %d editions ponctuelles, %d lignes de villes"),
		*LoadedPath, *FDateTime::FromUnixTimestamp(Data.SavedUnixTime).ToString(),
		Data.BrushOps.Num(), Data.PointEdits.Num(), Data.Settlements.Edits.Num());

	// 1) Villes : le journal ne se rejoue que sur le plan de BASE. Avec les rivieres, ce plan nait plus tard
	//    (GenerateSettlements, au retour du calcul des rivieres) : on garde le bloc en attente jusque-la.
	//    Tant qu'il attend, une sauvegarde le reecrit tel quel (GatherWorldJournals) : rien n'est perdu.
	LoadedSavePath = LoadedPath;
	if (Data.Settlements.bPresent)
	{
		PendingSettlementSave = MakeUnique<FSavedSettlementBlock>(MoveTemp(Data.Settlements));
		if (SettlementPlan.IsValid())
		{
			ApplyPendingSettlementSave();   // plan deja genere (pas de rivieres : generation synchrone)
		}
		else if (!bGenerateSettlements)
		{
			UE_LOG(LogTemp, Warning, TEXT("SAVE | la sauvegarde contient %d lignes de villes mais bGenerateSettlements est faux : conservees telles quelles"),
				PendingSettlementSave->Edits.Num());
		}
	}
	Data.Settlements = FSavedSettlementBlock();   // libere la memoire : seuls les voxels restent en attente

	// 2) Voxels : il faut VoxelWorld (les couches d'edition y vivent).
	PendingVoxelJournal = MakeUnique<FWorldJournalSaveData>(MoveTemp(Data));
	ResolveVoxelWorldIfNeeded();
	if (IsValid(VoxelWorld))
	{
		ApplyPendingVoxelJournal();
	}
	else
	{
		UE_LOG(LogTemp, Display, TEXT("SAVE | VoxelWorld pas encore trouve : voxels appliques au premier Tick"));
	}

	bJournalLoadDone = true;
	StartJournalAutosave();
	UE_LOG(LogTemp, Display, TEXT("SAVE | chargement (villes + lecture) en %.1f ms"), (FPlatformTime::Seconds() - T0) * 1000.0);
}

void AChunckManager::ApplyPendingSettlementSave()
{
	if (!HasAuthority() || !PendingSettlementSave.IsValid() || !SettlementPlan.IsValid())
	{
		return;
	}
	const TUniquePtr<FSavedSettlementBlock> Block = MoveTemp(PendingSettlementSave);
	ApplyLoadedSettlements(*Block, LoadedSavePath.IsEmpty() ? GetWorldSavePath() : LoadedSavePath);
}

void AChunckManager::ApplyLoadedSettlements(const FSavedSettlementBlock& Block, const FString& LoadedPath)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_ApplyLoadedSettlements);
	if (!Block.bPresent)
	{
		return;
	}

	// Rejouer un journal sur une AUTRE base (graine, reglages ou code des villes changes) poserait des
	// maisons au milieu d'autres maisons. On garde une copie du fichier et on repart de la generation.
	auto KeepCopyAndGiveUp = [&LoadedPath](const FString& Why)
	{
		const FString CopyPath = LoadedPath + TEXT(".villes-") + FDateTime::Now().ToString(TEXT("%Y%m%d-%H%M%S"));
		IFileManager::Get().Copy(*CopyPath, *LoadedPath);
		UE_LOG(LogTemp, Error, TEXT("SAVE | journal des villes NON applique : %s. Copie gardee dans %s ; les villes repartent de la generation."),
			*Why, *CopyPath);
	};

	if (!SettlementPlan.IsValid())
	{
		KeepCopyAndGiveUp(TEXT("pas de plan de villes dans ce monde (bGenerateSettlements ?)"));
		return;
	}
	if (Block.BaselineChecksum != SettlementBaselineChecksum)
	{
		KeepCopyAndGiveUp(FString::Printf(TEXT("plan de base different (sauvegarde %08x, jeu %08x)"),
			Block.BaselineChecksum, SettlementBaselineChecksum));
		return;
	}
	if (SettlementJournal.Items.Num() > 0)
	{
		// Impossible si LoadWorldJournals est bien a la fin de BeginPlay : le sous-systeme de croissance
		// ne tourne qu'au premier Tick du monde.
		KeepCopyAndGiveUp(TEXT("le journal des villes n'est pas vide au chargement"));
		return;
	}

	const double T0 = FPlatformTime::Seconds();
	FSettlementPlan NewPlan;
	TArray<FSavedSettlementEdit> Compacted;
	int32 Ignored = 0;
	FWorldJournalOps::ReplaySettlements(*SettlementPlan, Block, NewPlan, Compacted, Ignored);
	const uint32 NewChecksum = NewPlan.ComputeChecksum();

	// Publication unique, AVANT la regeneration des chunks charges que fait GenerateSettlements.
	SettlementPlan = MakeShared<FSettlementPlan, ESPMode::ThreadSafe>(MoveTemp(NewPlan));

	// Le journal replique repart COMPACTE : un client qui se connecte recoit une ligne par batiment
	// change, pas toute l'histoire. Les Seq repartent de 1 (aucun client n'est connecte a ce stade).
	for (const FSavedSettlementEdit& C : Compacted)
	{
		FSettlementEditEntry& E = SettlementJournal.Items.AddDefaulted_GetRef();
		E.Seq = C.Seq;
		E.Op = (ESettlementEditOp)C.Op;
		E.BuildingId = C.BuildingId;
		E.Building = C.Building;
		SettlementJournal.MarkItemDirty(E);   // attribue le ReplicationID : obligatoire pour chaque nouvel element
	}
	NextSettlementSeq = Compacted.Num() + 1;
	NextSettlementApplySeq = NextSettlementSeq;
	PendingSettlementEdits.Reset();

	// La croissance reprend ou elle en etait (foyers, chantiers en cours, jour).
	bool bGrowthRestored = false;
	if (Block.GrowthState.Num() > 0 && SettlementGrowth.IsInitialized())
	{
		FMemoryReader Reader(Block.GrowthState, /*bIsPersistent*/ true);
		bGrowthRestored = SettlementGrowth.SerializeState(Reader);
		if (!bGrowthRestored)
		{
			UE_LOG(LogTemp, Warning, TEXT("SAVE | etat de croissance illisible : la croissance repart de la fin de l'histoire (chantiers en cours figes)"));
		}
	}

	UE_LOG(LogTemp, Display, TEXT("SAVE | villes : %d lignes rejouees (%d ignorees) -> %d lignes compactees, %d batiments, somme %08x, croissance %s, %.1f ms"),
		Block.Edits.Num(), Ignored, Compacted.Num(), SettlementPlan->Buildings.Num(), NewChecksum,
		bGrowthRestored ? TEXT("reprise") : TEXT("non reprise"), (FPlatformTime::Seconds() - T0) * 1000.0);
	if (Ignored > 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("SAVE | %d lignes du journal des villes ne s'appliquaient pas : a examiner"), Ignored);
	}
}

void AChunckManager::ApplyPendingVoxelJournal()
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_ApplyPendingVoxelJournal);
	if (!PendingVoxelJournal.IsValid() || !IsValid(VoxelWorld))
	{
		return;
	}
	const double T0 = FPlatformTime::Seconds();
	FWorldJournalSaveData& Data = *PendingVoxelJournal;

	// Seq contigus 0..N-1, meme ordre : un client qui attend les Seq dans l'ordre ne bloque pas sur un trou.
	const int32 NumOps = FWorldJournalOps::RenumberBrushOps(Data.BrushOps);

	int32 ChunksAlreadyThere = 0;
	int32 LayersBefore = 0;
	int32 LayersAfter = 0;
	const int32 BrushesBefore = BrushIndex.IsValid() ? BrushIndex->Num() : 0;
	{
		// Ordre des verrous : ChunckMutex PUIS EditMutex. A respecter partout ou les deux sont pris,
		// sinon deux threads qui les prennent dans l'ordre inverse peuvent s'attendre pour toujours.
		FScopeLock ChunkLock(&VoxelWorld->ChunckMutex);
		FScopeLock EditLock(&VoxelWorld->EditMutex);
		ChunksAlreadyThere = VoxelWorld->Chuncks.Num();
		LayersBefore = VoxelWorld->EditLayers.Num();

		for (const FSavedPointEdit& E : Data.PointEdits)
		{
			const FIntVector CC = VoxelGlobalToChunk(E.GlobalVoxel);
			const int32 Idx0 = VoxelGlobalToLocalIndex0(E.GlobalVoxel, CC);
			FChunkEditLayer& Layer = VoxelWorld->EditLayers.FindOrAdd(CC);
			Layer.Edits.Add(Idx0, E.Value);
			++Layer.Revision;
		}
		LayersAfter = VoxelWorld->EditLayers.Num();
	}

	// Pinceaux : MEME chemin qu'un cratere en jeu. Leur verite est BrushIndex (lu par le worker via
	// CollectBrushOpsForChunk, par ComputeColumnMaterials et par l'ensemble desire), pas les calques.
	// ApplyBrushOpToWorld prend lui-meme ChunckMutex : appele HORS du bloc verrouille ci-dessus.
	for (const FVoxelBrushOp& Op : Data.BrushOps)
	{
		ApplyBrushOpToWorld(Op);
	}

	NextBrushSeq = FMath::Max(NextBrushSeq, NumOps);

	// Les clients qui se connecteront recevront ces pinceaux par le journal replique.
	for (const FVoxelBrushOp& Op : Data.BrushOps)
	{
		PublishBrushOpToNetJournal(Op);
	}

	UE_LOG(LogTemp, Display, TEXT("SAVE | voxels : %d pinceaux, %d editions ponctuelles -> %d couches d'edition, NextBrushSeq=%d, %.1f ms"),
		NumOps, Data.PointEdits.Num(), LayersAfter, NextBrushSeq, (FPlatformTime::Seconds() - T0) * 1000.0);
	if (LayersBefore > 0 || BrushesBefore > 0)
	{
		UE_LOG(LogTemp, Error, TEXT("SAVE | %d couches d'edition et %d pinceaux existaient AVANT le chargement : leurs Seq se melangent aux Seq charges"),
			LayersBefore, BrushesBefore);
	}
	if (ChunksAlreadyThere > 0 && Data.PointEdits.Num() > 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("SAVE | %d chunks deja en memoire : ils n'afficheront les editions ponctuelles chargees qu'apres regeneration"), ChunksAlreadyThere);
	}

	PendingVoxelJournal.Reset();
}

// =====================================================================
//  Sauvegarde
// =====================================================================

void AChunckManager::GatherWorldJournals(FWorldJournalSaveData& Out)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_GatherWorldJournals);
	Out.ChunkSize = ChunkSize;
	Out.VoxelSizeCm = (int32)VoxelSize;
	Out.MasterSeed = TerrainConfig.IsValid() ? (int64)TerrainConfig->Global.MasterSeed : 0;   // ADAPTER : meme remarque qu'au chargement
	Out.VoxelBytes = (int32)sizeof(FVoxelDataStructure);
	GatherTerrainIdentity(Out.Terrain);
	Out.NextBrushSeq = NextBrushSeq;

	if (IsValid(VoxelWorld))
	{
		FScopeLock ChunkLock(&VoxelWorld->ChunckMutex);   // meme ordre qu'au chargement
		FScopeLock EditLock(&VoxelWorld->EditMutex);
		FWorldJournalOps::CollectFromLayers(VoxelWorld->EditLayers, ChunkSize, Out.BrushOps, Out.PointEdits);
	}
	// Les pinceaux ne sont plus recopies dans les calques : leur seule verite est BrushIndex
	// (une copie par pinceau, voir ApplyBrushOpToWorld). Lu sur le game thread, comme il est ecrit.
	if (BrushIndex.IsValid())
	{
		TSet<int32> SeenSeq;
		for (const FVoxelBrushOp& Op : Out.BrushOps)
		{
			SeenSeq.Add(Op.Seq);
		}
		Out.BrushOps.Reserve(Out.BrushOps.Num() + BrushIndex->Num());
		for (int32 i = 0; i < BrushIndex->Num(); ++i)
		{
			const FVoxelBrushOp& Op = BrushIndex->GetOp(i);
			if (!SeenSeq.Contains(Op.Seq))
			{
				SeenSeq.Add(Op.Seq);
				Out.BrushOps.Add(Op);
			}
		}
	}
	FWorldJournalOps::SortForSave(Out.BrushOps, Out.PointEdits);   // hors verrou

	if (PendingSettlementSave.IsValid())
	{
		// Le plan de base n'est pas encore la (ou les villes sont desactivees) : on reecrit le bloc lu, intact.
		Out.Settlements = *PendingSettlementSave;
		return;
	}
	FSavedSettlementBlock& B = Out.Settlements;
	B.bPresent = SettlementPlan.IsValid();
	if (B.bPresent)
	{
		B.BaselineChecksum = SettlementBaselineChecksum;
		B.NextBuildingId = SettlementPlan->NextBuildingId;
		B.Edits.Reserve(SettlementJournal.Items.Num());
		for (const FSettlementEditEntry& E : SettlementJournal.Items)
		{
			FSavedSettlementEdit& S = B.Edits.AddDefaulted_GetRef();
			S.Seq = E.Seq;
			S.Op = (uint8)E.Op;
			S.BuildingId = E.BuildingId;
			S.Building = E.Building;
		}
		if (SettlementGrowth.IsInitialized())
		{
			FMemoryWriter Writer(B.GrowthState, /*bIsPersistent*/ true);
			SettlementGrowth.SerializeState(Writer);
		}
	}
}

bool AChunckManager::SaveWorldJournals(bool bSynchronous)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_SaveWorldJournals);
	if (!HasAuthority())
	{
		return false;
	}
	if (!bJournalLoadDone || PendingVoxelJournal.IsValid())
	{
		// Sauver maintenant ecrirait un monde SANS les modifications pas encore chargees : on les perdrait.
		UE_LOG(LogTemp, Warning, TEXT("SAVE | chargement pas termine : sauvegarde refusee"));
		return false;
	}
	if (bJournalSaveBlocked)
	{
		UE_LOG(LogTemp, Error, TEXT("SAVE | sauvegarde bloquee (fichier illisible au demarrage, voir plus haut)"));
		return false;
	}
	if (CVarVoxelSaveEnabled.GetValueOnGameThread() == 0)
	{
		return false;
	}

	// Ecriture precedente : finie ? en cours ?
	if (JournalSaveFuture.IsValid())
	{
		if (!JournalSaveFuture.IsReady())
		{
			if (!bSynchronous)
			{
				UE_LOG(LogTemp, Display, TEXT("SAVE | ecriture precedente pas finie : sauvegarde reportee"));
				return false;
			}
			JournalSaveFuture.Wait();
		}
		if (JournalSaveFuture.Get())
		{
			LastSavedBodyCrc = InFlightBodyCrc;
		}
		JournalSaveFuture = TFuture<bool>();   // on oublie l'ecriture terminee
	}

	// 1) Photo + encodage : GAME THREAD (les journaux bougent sur ce thread, et la reflexion de FBuildingDesc aussi).
	const double T0 = FPlatformTime::Seconds();
	FWorldJournalSaveData Data;
	GatherWorldJournals(Data);
	TArray<uint8> Body;
	if (!FWorldJournalSaveFile::EncodeBody(Data, Body))
	{
		UE_LOG(LogTemp, Error, TEXT("SAVE | encodage impossible (%d octets)"), Body.Num());
		return false;
	}
	const uint32 Crc = FCrc::MemCrc32(Body.GetData(), Body.Num());
	const double EncodeMs = (FPlatformTime::Seconds() - T0) * 1000.0;

	if (Crc == LastSavedBodyCrc && LastSavedBodyCrc != 0u)
	{
		UE_LOG(LogTemp, Verbose, TEXT("SAVE | rien n'a change depuis la derniere sauvegarde"));
		return true;
	}

	const FString Path = GetWorldSavePath();
	const int64 Now = FDateTime::UtcNow().ToUnixTimestamp();
	const int32 NumOps = Data.BrushOps.Num();
	const int32 NumEdits = Data.PointEdits.Num();
	const int32 NumSettlementEdits = Data.Settlements.Edits.Num();

	if (bSynchronous)
	{
		FString Error;
		const double T1 = FPlatformTime::Seconds();
		const bool bOk = FWorldJournalSaveFile::CompressAndWriteAtomic(Path, Body, Crc, Now, Error);
		if (bOk)
		{
			LastSavedBodyCrc = Crc;
			UE_LOG(LogTemp, Display, TEXT("SAVE | %s : %d pinceaux, %d editions, %d lignes de villes, corps %d Ko | photo %.1f ms, ecriture %.1f ms"),
				*Path, NumOps, NumEdits, NumSettlementEdits, Body.Num() / 1024, EncodeMs, (FPlatformTime::Seconds() - T1) * 1000.0);
		}
		else
		{
			UE_LOG(LogTemp, Error, TEXT("SAVE | ECHEC : %s"), *Error);
		}
		return bOk;
	}

	// 2) Compression + disque : tache de fond. Le lambda ne touche PAS a l'acteur (il peut etre detruit entre-temps).
	InFlightBodyCrc = Crc;
	JournalSaveFuture = Async(EAsyncExecution::ThreadPool,
		[Path, Body = MoveTemp(Body), Crc, Now, NumOps, NumEdits, NumSettlementEdits, EncodeMs]() -> bool
		{
			FString Error;
			const double T1 = FPlatformTime::Seconds();
			const bool bOk = FWorldJournalSaveFile::CompressAndWriteAtomic(Path, Body, Crc, Now, Error);
			if (bOk)
			{
				UE_LOG(LogTemp, Display, TEXT("SAVE | %s : %d pinceaux, %d editions, %d lignes de villes, corps %d Ko | photo %.1f ms (game thread), ecriture %.1f ms (tache de fond)"),
					*Path, NumOps, NumEdits, NumSettlementEdits, Body.Num() / 1024, EncodeMs, (FPlatformTime::Seconds() - T1) * 1000.0);
			}
			else
			{
				UE_LOG(LogTemp, Error, TEXT("SAVE | ECHEC : %s"), *Error);
			}
			return bOk;
		});
	return true;
}

void AChunckManager::StartJournalAutosave()
{
	if (JournalAutosaveSeconds > 0.f && GetWorld())
	{
		GetWorldTimerManager().SetTimer(JournalAutosaveTimer, this, &AChunckManager::AutosaveWorldJournals,
			JournalAutosaveSeconds, /*bLoop*/ true);
	}
}

void AChunckManager::AutosaveWorldJournals()
{
	SaveWorldJournals(/*bSynchronous*/ false);
}

void AChunckManager::ShutdownWorldJournals()
{
	// bJournalLoadDone protege aussi le DOUBLON detruit dans BeginPlay : il n'a rien charge, il ne sauve rien.
	if (HasAuthority() && bJournalLoadDone)
	{
		if (GetWorld())
		{
			GetWorldTimerManager().ClearTimer(JournalAutosaveTimer);
		}
		SaveWorldJournals(/*bSynchronous*/ true);
	}
	if (JournalSaveFuture.IsValid())
	{
		JournalSaveFuture.Wait();   // jamais quitter avec une ecriture a moitie faite
	}
}

void AChunckManager::LogWorldSaveInfo() const
{
	const FString Path = GetWorldSavePath();
	const int64 Size = IFileManager::Get().FileSize(*Path);
	int32 NumLayers = 0;
	if (IsValid(VoxelWorld))
	{
		FScopeLock ChunkLock(&VoxelWorld->ChunckMutex);
		NumLayers = VoxelWorld->EditLayers.Num();
	}
	UE_LOG(LogTemp, Display, TEXT("SAVE | fichier %s : %s | couches d'edition %d, pinceaux %d, NextBrushSeq %d, journal des villes %d lignes | chargement %s, sauvegarde %s"),
		*Path,
		Size >= 0 ? *FString::Printf(TEXT("%lld Ko, du %s"), Size / 1024, *IFileManager::Get().GetTimeStamp(*Path).ToString()) : TEXT("absent"),
		NumLayers, BrushIndex.IsValid() ? BrushIndex->Num() : 0, NextBrushSeq, SettlementJournal.Items.Num(),
		bJournalLoadDone ? (PendingVoxelJournal.IsValid() ? TEXT("voxels en attente") : TEXT("fait")) : TEXT("pas fait"),
		bJournalSaveBlocked ? TEXT("BLOQUEE") : (CVarVoxelSaveEnabled.GetValueOnGameThread() ? TEXT("active") : TEXT("desactivee (voxel.Save.Enabled 0)")));
}

// ---------- Commandes console (serveur, Standalone ou serveur d'ecoute) ----------

static FAutoConsoleCommandWithWorldAndArgs GVoxelSaveCmd(
	TEXT("Voxel.Save"),
	TEXT("Voxel.Save : sauvegarde les journaux du monde maintenant (ecriture en tache de fond)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
	{
		if (!World) return;
		for (TActorIterator<AChunckManager> It(World); It; ++It)
		{
			if (It->HasAuthority())
			{
				It->SaveWorldJournals(/*bSynchronous*/ false);
			}
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs GVoxelSaveInfoCmd(
	TEXT("Voxel.Save.Info"),
	TEXT("Voxel.Save.Info : chemin, taille et etat de la sauvegarde des journaux."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
	{
		if (!World) return;
		for (TActorIterator<AChunckManager> It(World); It; ++It)
		{
			It->LogWorldSaveInfo();
		}
	}));
