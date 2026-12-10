#include "HydroSubsystem.h"

#include "WaterTileActor.h"
#include "ChunckManager.h"
#include "VoxelMath.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"

bool UHydroSubsystem::HasHydroAuthority() const
{
	const UWorld* World = GetWorld();
	return World && World->GetNetMode() != NM_Client;
}

AChunckManager* UHydroSubsystem::GetChunkManager()
{
	if (CachedChunkManager.IsValid())
	{
		return CachedChunkManager.Get();
	}
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<AChunckManager> It(World); It; ++It)
	{
		CachedChunkManager = *It;
		break;
	}
	// Abonnement aux pinceaux : autorite seulement (le client ne simule pas).
	if (CachedChunkManager.IsValid() && HasHydroAuthority() && !BrushOpHandle.IsValid())
	{
		BrushOpHandle = CachedChunkManager->OnBrushOpCommitted.AddUObject(this, &UHydroSubsystem::HandleBrushOp);
	}
	return CachedChunkManager.Get();
}

void UHydroSubsystem::Deinitialize()
{
	if (AChunckManager* M = CachedChunkManager.Get())
	{
		M->OnBrushOpCommitted.Remove(BrushOpHandle);
	}
	BrushOpHandle.Reset();
	Tiles.Empty();
	TileActors.Empty();
	Super::Deinitialize();   // obligatoire
}

void UHydroSubsystem::RegisterTileActor(FIntPoint Coord, AWaterTileActor* Actor)
{
	TileActors.Add(Coord, Actor);
	// Les voisines doivent refaire leur couture.
	for (int32 d = 0; d < 4; ++d)
	{
		if (AWaterTileActor* O = FindTileActor(Coord + FIntPoint(FWaterTile::DirX[d], FWaterTile::DirY[d])))
		{
			O->MarkRenderDirty();
		}
	}
}

void UHydroSubsystem::UnregisterTileActor(FIntPoint Coord, AWaterTileActor* Actor)
{
	if (const TWeakObjectPtr<AWaterTileActor>* Found = TileActors.Find(Coord))
	{
		if (Found->Get() == Actor)
		{
			TileActors.Remove(Coord);
		}
	}
}

AWaterTileActor* UHydroSubsystem::FindTileActor(FIntPoint Coord) const
{
	const TWeakObjectPtr<AWaterTileActor>* Found = TileActors.Find(Coord);
	return Found ? Found->Get() : nullptr;
}

FWaterTile* UHydroSubsystem::GetOrCreateTile(FIntPoint Coord, int32 RefVoxZ)
{
	if (TUniquePtr<FWaterTile>* Found = Tiles.Find(Coord))
	{
		return Found->Get();
	}
	if (Tiles.Num() >= MaxTiles)
	{
		if (!bWarnedBudget)
		{
			UE_LOG(LogTemp, Warning, TEXT("UHydroSubsystem --> budget de tuiles atteint (%d)"), MaxTiles);
			bWarnedBudget = true;
		}
		return nullptr;
	}
	AChunckManager* Manager = GetChunkManager();
	if (!Manager)
	{
		return nullptr;
	}

	TUniquePtr<FWaterTile> T = MakeUnique<FWaterTile>();
	if (!T->Init(Coord, RefVoxZ, *Manager))
	{
		return nullptr;
	}
	FWaterTile* Raw = T.Get();
	Tiles.Add(Coord, MoveTemp(T));

	// Acteur cree par le SERVEUR (meme dedie : il porte la replication).
	// Spawn differe : TileCoord et RefVoxZ sont remplis AVANT le premier envoi.
	if (UWorld* World = GetWorld())
	{
		const FTransform Xf(Raw->OriginCm());
		if (AWaterTileActor* Actor = World->SpawnActorDeferred<AWaterTileActor>(AWaterTileActor::StaticClass(), Xf))
		{
			Actor->InitTileInfo(Coord, RefVoxZ, Raw->VoxelSizeCm);
			UGameplayStatics::FinishSpawningActor(Actor, Xf);   // BeginPlay -> RegisterTileActor
		}
	}

	UE_LOG(LogTemp, Log, TEXT("UHydroSubsystem --> tuile (%d, %d) creee, %d tuiles"), Coord.X, Coord.Y, Tiles.Num());
	return Raw;
}

void UHydroSubsystem::AddWater(const FVector& PointCm, double VolumeM3)
{
	if (!HasHydroAuthority() || VolumeM3 <= 0.0)
	{
		return;
	}
	TotalAddedM3 += VolumeM3;   // toujours en premier

	AChunckManager* Manager = GetChunkManager();
	if (!Manager)
	{
		LostNoTileM3 += VolumeM3;
		return;
	}
	const FIntVector ImpactVox = Manager->WorldToVoxelGlobal(PointCm);
	const FIntPoint Coord = FWaterTile::TileCoordFromVoxel(ImpactVox.X, ImpactVox.Y);

	FWaterTile* T = GetOrCreateTile(Coord, ImpactVox.Z);
	if (!T || !T->AddVolumeAt(PointCm, VolumeM3))
	{
		LostNoTileM3 += VolumeM3;
		return;
	}
	T->bAsleep = false;
	T->StillTimeSec = 0.f;
	T->bNetDirty = true;
}

void UHydroSubsystem::HandleBrushOp(const FVoxelBrushOp& Op)
{
	if (!HasHydroAuthority())
	{
		return;
	}
	// On ne fait qu'agrandir des rectangles : mille ops = mille unions, puis un seul recalcul.
	for (TPair<FIntPoint, TUniquePtr<FWaterTile>>& Pair : Tiles)
	{
		FWaterTile& T = *Pair.Value;
		FIntRect R;
		if (!T.GetCellRectForOp(Op, R))
		{
			continue;
		}
		if (!T.bHasPendingBedRect)
		{
			T.PendingBedRect = R;
			T.bHasPendingBedRect = true;
		}
		else
		{
			T.PendingBedRect.Min = T.PendingBedRect.Min.ComponentMin(R.Min);
			T.PendingBedRect.Max = T.PendingBedRect.Max.ComponentMax(R.Max);
		}
	}
}

void UHydroSubsystem::RefreshPendingBeds()
{
	AChunckManager* Manager = GetChunkManager();
	if (!Manager)
	{
		return;
	}
	for (TPair<FIntPoint, TUniquePtr<FWaterTile>>& Pair : Tiles)
	{
		FWaterTile& T = *Pair.Value;
		if (!T.bHasPendingBedRect)
		{
			continue;
		}
		T.RefreshBed(*Manager, T.PendingBedRect);
		T.bHasPendingBedRect = false;
		T.bAsleep = false;
		T.StillTimeSec = 0.f;
		T.bNetDirty = true;
	}
}

void UHydroSubsystem::StepAllTiles(TMap<FIntPoint, int32>& OutCreateRequests)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Hydro_StepAllTiles);

	// 1) Actives = eveillees + leurs voisines (une voisine endormie doit pouvoir RECEVOIR).
	TSet<FWaterTile*> ActiveSet;
	for (TPair<FIntPoint, TUniquePtr<FWaterTile>>& Pair : Tiles)
	{
		if (Pair.Value->bAsleep) continue;
		ActiveSet.Add(Pair.Value.Get());
		for (int32 d = 0; d < 4; ++d)
		{
			if (TUniquePtr<FWaterTile>* Nbr = Tiles.Find(Pair.Key + FIntPoint(FWaterTile::DirX[d], FWaterTile::DirY[d])))
			{
				ActiveSet.Add(Nbr->Get());
			}
		}
	}
	if (ActiveSet.Num() == 0)
	{
		return;
	}
	TArray<FWaterTile*> Active = ActiveSet.Array();

	// 2) Etat des bords, recalcule a chaque pas.
	TArray<FWaterTileNeighbors> Nbs;
	Nbs.SetNum(Active.Num());
	for (int32 i = 0; i < Active.Num(); ++i)
	{
		for (int32 d = 0; d < 4; ++d)
		{
			TUniquePtr<FWaterTile>* Nbr = Tiles.Find(Active[i]->TileCoord + FIntPoint(FWaterTile::DirX[d], FWaterTile::DirY[d]));
			if (!Nbr)
			{
				Nbs[i].Tile[d] = nullptr;
				Nbs[i].Kind[d] = EWaterEdgeKind::Open;
			}
			else
			{
				Nbs[i].Tile[d] = Nbr->Get();
				Nbs[i].Kind[d] = ActiveSet.Contains(Nbr->Get()) ? EWaterEdgeKind::Exchange : EWaterEdgeKind::Wall;
			}
		}
	}

	// 3) Phase 1 pour TOUTES, puis phase 2 pour TOUTES : c'est la conservation.
	for (int32 i = 0; i < Active.Num(); ++i)
	{
		Active[i]->ComputeFluxes(FlowStepSec, Nbs[i]);
	}
	for (int32 i = 0; i < Active.Num(); ++i)
	{
		FWaterTile& T = *Active[i];
		const float Change = T.ApplyFluxes(FlowStepSec, Nbs[i]);
		T.bSimulatedThisTick = true;
		if (Change > 0.f)
		{
			T.bNetDirty = true;
		}

		// 4) Fuites par les bords ouverts : comptees, et demande de tuile la ou l'eau arrive.
		for (int32 d = 0; d < 4; ++d)
		{
			if (Nbs[i].Kind[d] != EWaterEdgeKind::Open || T.LeakM3[d] <= 0.0) continue;
			ExitedM3 += T.LeakM3[d];
			if (T.LeakMaxK[d] != INDEX_NONE)
			{
				const FIntPoint NewCoord = T.TileCoord + FIntPoint(FWaterTile::DirX[d], FWaterTile::DirY[d]);
				const float RingCm = T.RingBedRelCm[d * FWaterTile::N + T.LeakMaxK[d]];
				const int32 NewRefVoxZ = T.RefVoxZ + FloorDivInt(FMath::RoundToInt(RingCm), T.VoxelSizeCm);
				OutCreateRequests.FindOrAdd(NewCoord) = NewRefVoxZ;
			}
		}
	}

	// 5) Reveils demandes par une voisine qui pousse.
	for (TPair<FIntPoint, TUniquePtr<FWaterTile>>& Pair : Tiles)
	{
		if (Pair.Value->bWakeRequested)
		{
			Pair.Value->bWakeRequested = false;
			Pair.Value->bAsleep = false;
			Pair.Value->StillTimeSec = 0.f;
		}
	}
}

void UHydroSubsystem::UpdateSleepAndCleanup(float DeltaTime)
{
	TArray<FIntPoint> ToRemove;

	for (TPair<FIntPoint, TUniquePtr<FWaterTile>>& Pair : Tiles)
	{
		FWaterTile& T = *Pair.Value;
		if (T.bSimulatedThisTick)
		{
			T.bSimulatedThisTick = false;
			if (T.LastMaxChange < SleepChangeM)
			{
				T.StillTimeSec += DeltaTime;
			}
			else
			{
				T.StillTimeSec = 0.f;
				T.bAsleep = false;   // simulee comme voisine et de l'eau est entree : elle se reveille
			}
			if (!T.bAsleep && T.StillTimeSec >= SleepAfterSec)
			{
				T.bAsleep = true;
				T.ZeroFluxes();   // OBLIGATOIRE : rend l'etat Wall exact
			}
		}

		if (T.bAsleep)
		{
			const double Stored = T.ComputeStoredM3();
			if (Stored < DiscardBelowM3)
			{
				DiscardedM3 += Stored;
				ToRemove.Add(Pair.Key);
			}
		}
	}

	// Suppression APRES la boucle : on ne modifie jamais une TMap qu'on parcourt.
	for (const FIntPoint& Coord : ToRemove)
	{
		if (AWaterTileActor* Actor = FindTileActor(Coord))
		{
			Actor->Destroy();   // destruction repliquee
		}
		Tiles.Remove(Coord);
		UE_LOG(LogTemp, Log, TEXT("UHydroSubsystem --> tuile (%d, %d) detruite (vide)"), Coord.X, Coord.Y);
	}
}

void UHydroSubsystem::PushReplication()
{
	for (TPair<FIntPoint, TUniquePtr<FWaterTile>>& Pair : Tiles)
	{
		FWaterTile& T = *Pair.Value;
		if (!T.bNetDirty) continue;
		if (AWaterTileActor* Actor = FindTileActor(Pair.Key))
		{
			Actor->PushFromTile(T);
			T.bNetDirty = false;
		}
	}
}

void UHydroSubsystem::LogBalance()
{
	double Stored = 0.0;
	for (const TPair<FIntPoint, TUniquePtr<FWaterTile>>& Pair : Tiles)
	{
		Stored += Pair.Value->ComputeStoredM3();
	}
	const double Error = TotalAddedM3 - (Stored + ExitedM3 + LostNoTileM3 + DiscardedM3);
	UE_LOG(LogTemp, Log, TEXT("HYDRO bilan | verse %.4f | stocke %.4f | sorti %.4f | perdu %.4f | jete %.6f | ecart %.6f m3 | %d tuiles"),
		TotalAddedM3, Stored, ExitedM3, LostNoTileM3, DiscardedM3, Error, Tiles.Num());
}

void UHydroSubsystem::Tick(float DeltaTime)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Hydro_SubsystemTick);

	if (!HasHydroAuthority())
	{
		return;   // client : les acteurs dessinent tout seuls a partir des blocs recus
	}

	// 1) Fond modifie : AVANT l'ecoulement, l'eau coule sur le nouveau fond des ce tick.
	RefreshPendingBeds();

	// 2) Pas fixes.
	TMap<FIntPoint, int32> CreateRequests;
	FlowAccumulator += DeltaTime;
	int32 Steps = 0;
	while (FlowAccumulator >= FlowStepSec && Steps < MaxFlowStepsPerTick)
	{
		StepAllTiles(CreateRequests);
		FlowAccumulator -= FlowStepSec;
		++Steps;
	}
	if (FlowAccumulator >= FlowStepSec)
	{
		FlowAccumulator = 0.f;   // on jette le retard apres un gel
	}

	// 3) Tuiles demandees par les debordements (APRES les pas : aucun pointeur invalide pendant les pas).
	for (const TPair<FIntPoint, int32>& Req : CreateRequests)
	{
		GetOrCreateTile(Req.Key, Req.Value);
	}

	// 4) Sommeil, destruction.
	UpdateSleepAndCleanup(DeltaTime);

	// 5) Replication a 5 Hz.
	PushAccumulator += DeltaTime;
	if (PushAccumulator >= PushIntervalSec)
	{
		PushAccumulator = 0.f;
		PushReplication();
	}

	// 6) Debug.
	if (bDrawDebugTiles && GetWorld()->GetNetMode() != NM_DedicatedServer)
	{
		for (const TPair<FIntPoint, TUniquePtr<FWaterTile>>& Pair : Tiles)
		{
			Pair.Value->DrawDebug(GetWorld());
		}
	}

	LogAccumulator += DeltaTime;
	if (LogAccumulator >= 1.f && Tiles.Num() > 0)
	{
		LogAccumulator = 0.f;
		LogBalance();
	}
}