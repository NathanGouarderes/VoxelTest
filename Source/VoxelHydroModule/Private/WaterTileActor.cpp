#include "WaterTileActor.h"

#include "HydroSubsystem.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"
#include "Materials/MaterialInterface.h"
#include "RealtimeMeshComponent.h"
#include "RealtimeMeshSimple.h"
#include "Interface/Core/RealtimeMeshBuilder.h"

AWaterTileActor::AWaterTileActor()
{
	PrimaryActorTick.bCanEverTick = true;

	bReplicates = true;
	SetReplicateMovement(false);             // la tuile ne bouge jamais
	SetNetUpdateFrequency(5.f);              // 5 envois/s au plus
	SetNetCullDistanceSquared(FMath::Square(30000.f));   // 300 m

	MeshComponent = CreateDefaultSubobject<URealtimeMeshComponent>(TEXT("WaterMesh"));
	SetRootComponent(MeshComponent);
	MeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);   // sinon on marche sur l'eau
	MeshComponent->SetCastShadow(false);
	MeshComponent->bVisibleInRayTracing = false;

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MatFinder(TEXT("/Game/Material/M_WaterRiver.M_WaterRiver"));
	if (MatFinder.Succeeded())
	{
		WaterMaterial = MatFinder.Object;
	}

	Blocks.Owner = this;
}

void AWaterTileActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AWaterTileActor, TileCoord);
	DOREPLIFETIME(AWaterTileActor, RefVoxZ);
	DOREPLIFETIME(AWaterTileActor, VoxelSizeCm);
	DOREPLIFETIME(AWaterTileActor, Blocks);
}

void AWaterTileActor::InitTileInfo(FIntPoint InTileCoord, int32 InRefVoxZ, int32 InVoxelSizeCm)
{
	TileCoord = InTileCoord;
	RefVoxZ = InRefVoxZ;
	VoxelSizeCm = InVoxelSizeCm;
}

void AWaterTileActor::BeginPlay()
{
	Super::BeginPlay();
	Blocks.Owner = this;

	if (GetNetMode() == NM_DedicatedServer)
	{
		SetActorTickEnabled(false);   // pas d'ecran, pas de maillage
	}
	else if (URealtimeMeshSimple* Mesh = MeshComponent->InitializeRealtimeMesh<URealtimeMeshSimple>())
	{
		Mesh->SetupMaterialSlot(0, TEXT("Water"), WaterMaterial);
		if (!WaterMaterial)
		{
			UE_LOG(LogTemp, Error, TEXT("AWaterTileActor --> /Game/Material/M_WaterRiver.M_WaterRiver"));
		}
	}

	if (UHydroSubsystem* Hydro = GetWorld() ? GetWorld()->GetSubsystem<UHydroSubsystem>() : nullptr)
	{
		Hydro->RegisterTileActor(TileCoord, this);
	}
}

void AWaterTileActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UHydroSubsystem* Hydro = GetWorld() ? GetWorld()->GetSubsystem<UHydroSubsystem>() : nullptr)
	{
		Hydro->UnregisterTileActor(TileCoord, this);
	}
	Super::EndPlay(EndPlayReason);
}

void AWaterTileActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	RebuildAccumulator += DeltaSeconds;
	if (bRenderDirty && RebuildAccumulator >= 0.1f)   // 10 Hz max
	{
		RebuildAccumulator = 0.f;
		bRenderDirty = false;
		RebuildFromRenderGrid();
	}
}

void AWaterTileActor::EnsureRenderGrid()
{
	if (RenderSurfaceMm.Num() != FWaterTile::N * FWaterTile::N)
	{
		RenderSurfaceMm.Init(DryMm, FWaterTile::N * FWaterTile::N);
	}
}

AWaterTileActor* AWaterTileActor::FindNeighborActor(int32 D) const
{
	const UHydroSubsystem* Hydro = GetWorld() ? GetWorld()->GetSubsystem<UHydroSubsystem>() : nullptr;
	return Hydro ? Hydro->FindTileActor(TileCoord + FIntPoint(FWaterTile::DirX[D], FWaterTile::DirY[D])) : nullptr;
}

void AWaterTileActor::MarkNeighborDirty(int32 D) const
{
	if (AWaterTileActor* O = FindNeighborActor(D))
	{
		O->MarkRenderDirty();
	}
}

void AWaterTileActor::ApplyBlockToRenderGrid(int32 BlockIndex, const TArray<int16>& Data)
{
	// Jamais confiance aux donnees reseau : on verifie tout.
	if (BlockIndex < 0 || BlockIndex >= BlocksPerSide * BlocksPerSide)
	{
		return;
	}
	if (Data.Num() != 0 && Data.Num() != CellsPerBlock)
	{
		UE_LOG(LogTemp, Warning, TEXT("AWaterTileActor --> bloc %d de taille invalide (%d)"), BlockIndex, Data.Num());
		return;
	}

	EnsureRenderGrid();
	const int32 BX = BlockIndex % BlocksPerSide;
	const int32 BY = BlockIndex / BlocksPerSide;

	for (int32 LY = 0; LY < BlockSize; ++LY)
	{
		for (int32 LX = 0; LX < BlockSize; ++LX)
		{
			const int32 X = BX * BlockSize + LX;
			const int32 Y = BY * BlockSize + LY;
			RenderSurfaceMm[Y * FWaterTile::N + X] = (Data.Num() == 0) ? DryMm : Data[LY * BlockSize + LX];
		}
	}
	bRenderDirty = true;

	// Un bloc au bord change aussi la couture de la voisine.
	if (BX == 0)                 MarkNeighborDirty(0);
	if (BX == BlocksPerSide - 1) MarkNeighborDirty(1);
	if (BY == 0)                 MarkNeighborDirty(2);
	if (BY == BlocksPerSide - 1) MarkNeighborDirty(3);
}

void AWaterTileActor::OnBlockReceived(int32 BlockIndex, const TArray<int16>& Data)
{
	ApplyBlockToRenderGrid(BlockIndex, Data);
}

void AWaterTileActor::PushFromTile(const FWaterTile& Tile)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Hydro_PushFromTile);
	constexpr int32 N = FWaterTile::N;
	const bool bRenderLocally = (GetNetMode() != NM_DedicatedServer);

	if (!bBlocksInitialized)
	{
		Blocks.Items.SetNum(BlocksPerSide * BlocksPerSide);
		for (int32 b = 0; b < Blocks.Items.Num(); ++b)
		{
			Blocks.Items[b].BlockIndex = b;
			Blocks.Items[b].SurfaceMm.Reset();   // vide = sec
			Blocks.MarkItemDirty(Blocks.Items[b]);
		}
		bBlocksInitialized = true;
	}

	int16 NewData[CellsPerBlock];

	for (int32 b = 0; b < Blocks.Items.Num(); ++b)
	{
		FWaterBlockItem& Item = Blocks.Items[b];
		const int32 BX = b % BlocksPerSide;
		const int32 BY = b / BlocksPerSide;

		bool bAllDry = true;
		for (int32 LY = 0; LY < BlockSize; ++LY)
		{
			for (int32 LX = 0; LX < BlockSize; ++LX)
			{
				const int32 X = BX * BlockSize + LX;
				const int32 Y = BY * BlockSize + LY;
				int16 V = DryMm;
				if (Tile.IsWet(X, Y))
				{
					// Clamp a -32767 : -32768 est reserve a "sec".
					V = (int16)FMath::Clamp(FMath::RoundToInt(Tile.SurfaceRelCm(X, Y) * 10.f), -32767, 32767);
					bAllDry = false;
				}
				NewData[LY * BlockSize + LX] = V;
			}
		}

		// Le bloc a-t-il change de facon visible ?
		bool bChanged = false;
		const bool bOldAllDry = (Item.SurfaceMm.Num() == 0);
		if (bAllDry != bOldAllDry)
		{
			bChanged = true;
		}
		else if (!bAllDry)
		{
			for (int32 c = 0; c < CellsPerBlock && !bChanged; ++c)
			{
				const int16 OldV = Item.SurfaceMm[c];
				const int16 NewV = NewData[c];
				if ((OldV == DryMm) != (NewV == DryMm))
				{
					bChanged = true;
				}
				else if (NewV != DryMm && FMath::Abs((int32)NewV - (int32)OldV) > ChangeThresholdMm)
				{
					bChanged = true;
				}
			}
		}

		if (!bChanged)
		{
			continue;
		}

		if (bAllDry)
		{
			Item.SurfaceMm.Reset();
		}
		else
		{
			Item.SurfaceMm.SetNumUninitialized(CellsPerBlock);
			FMemory::Memcpy(Item.SurfaceMm.GetData(), NewData, sizeof(NewData));
		}
		Blocks.MarkItemDirty(Item);

		// Serveur d'ecoute : meme chemin de rendu que les clients.
		if (bRenderLocally)
		{
			ApplyBlockToRenderGrid(b, Item.SurfaceMm);
		}
	}
}

bool AWaterTileActor::GetCellSurfaceCm(int32 X, int32 Y, float& OutCm) const
{
	constexpr int32 N = FWaterTile::N;
	const bool bInX = (X >= 0 && X < N);
	const bool bInY = (Y >= 0 && Y < N);

	if (bInX && bInY)
	{
		if (RenderSurfaceMm.Num() != N * N) return false;
		const int16 V = RenderSurfaceMm[Y * N + X];
		if (V == DryMm) return false;
		OutCm = (float)V * 0.1f;
		return true;
	}
	if (bInX == bInY)
	{
		return false;   // diagonale : ignoree
	}

	const int32 D = !bInX ? ((X < 0) ? 0 : 1) : ((Y < 0) ? 2 : 3);
	const AWaterTileActor* O = FindNeighborActor(D);
	if (!O || O->RenderSurfaceMm.Num() != N * N)
	{
		return false;
	}
	const FIntPoint M = FWaterTile::MirrorCell(D, X, Y);
	const int16 V = O->RenderSurfaceMm[M.Y * N + M.X];
	if (V == DryMm) return false;
	OutCm = (float)V * 0.1f + (float)((O->RefVoxZ - RefVoxZ) * VoxelSizeCm);
	return true;
}

void AWaterTileActor::RebuildFromRenderGrid()
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Hydro_RebuildWaterMesh);
	const double T0 = FPlatformTime::Seconds();

	URealtimeMeshSimple* Mesh = Cast<URealtimeMeshSimple>(MeshComponent->GetRealtimeMesh());
	if (!Mesh)
	{
		return;
	}
	EnsureRenderGrid();

	constexpr int32 N = FWaterTile::N;
	constexpr int32 NC = N + 1;
	const float CellCm = (float)(FWaterTile::CellVox * VoxelSizeCm);
	const FRealtimeMeshSectionGroupKey GroupKey =
		FRealtimeMeshSectionGroupKey::Create(FRealtimeMeshLODKey(0), FName("Water"));

	// 1) Hauteur des coins = moyenne des surfaces des cellules mouillees qui les touchent,
	//    y compris celles des tuiles voisines (couture).
	TArray<float> CornerZ;
	TArray<uint8> CornerCount;
	CornerZ.SetNumZeroed(NC * NC);
	CornerCount.SetNumZeroed(NC * NC);
	int32 WetCells = 0;

	for (int32 Y = -1; Y <= N; ++Y)
	{
		for (int32 X = -1; X <= N; ++X)
		{
			float SCm = 0.f;
			if (!GetCellSurfaceCm(X, Y, SCm)) continue;
			if (X >= 0 && X < N && Y >= 0 && Y < N) ++WetCells;

			for (int32 CY = Y; CY <= Y + 1; ++CY)
			{
				for (int32 CX = X; CX <= X + 1; ++CX)
				{
					if (CX < 0 || CX > N || CY < 0 || CY > N) continue;
					const int32 c = CY * NC + CX;
					CornerZ[c] += SCm;
					++CornerCount[c];
				}
			}
		}
	}

	// 2) Rien a afficher : on retire le groupe (StreamSet vide = crash RMC 5.3.2).
	if (WetCells == 0)
	{
		if (bHasSectionGroup)
		{
			Mesh->RemoveSectionGroup(GroupKey);
			bHasSectionGroup = false;
		}
		return;
	}

	for (int32 c = 0; c < NC * NC; ++c)
	{
		if (CornerCount[c] > 0)
		{
			CornerZ[c] /= (float)CornerCount[c];
		}
	}

	// 3) Construction, meme builder que le greedy mesher.
	RealtimeMesh::FRealtimeMeshStreamSet Streams;
	RealtimeMesh::TRealtimeMeshBuilderLocal<uint32, FPackedNormal, FVector2DHalf, 1> Builder(Streams);
	Builder.EnableTangents();
	Builder.EnableTexCoords();

	TArray<int32> CornerVertex;
	CornerVertex.Init(INDEX_NONE, NC * NC);
	int32 NumVerts = 0;

	auto CornerZOr = [&](int32 CX, int32 CY, float Fallback) -> float
		{
			if (CX < 0 || CX > N || CY < 0 || CY > N) return Fallback;
			const int32 c = CY * NC + CX;
			return (CornerCount[c] > 0) ? CornerZ[c] : Fallback;
		};

	auto GetVertex = [&](int32 CX, int32 CY) -> int32
		{
			const int32 c = CY * NC + CX;
			if (CornerVertex[c] != INDEX_NONE)
			{
				return CornerVertex[c];
			}
			const float Z = CornerZ[c];
			const float ZL = CornerZOr(CX - 1, CY, Z);
			const float ZR = CornerZOr(CX + 1, CY, Z);
			const float ZD = CornerZOr(CX, CY - 1, Z);
			const float ZU = CornerZOr(CX, CY + 1, Z);
			const float DhDx = (ZR - ZL) / (2.f * CellCm);
			const float DhDy = (ZU - ZD) / (2.f * CellCm);
			const FVector3f Normal = FVector3f(-DhDx, -DhDy, 1.f).GetSafeNormal();
			const FVector3f Tangent = FVector3f(1.f, 0.f, DhDx).GetSafeNormal();

			const int32 V = Builder.AddVertex(FVector3f(CX * CellCm, CY * CellCm, Z))
				.SetNormalAndTangent(Normal, Tangent)
				.SetTexCoord(FVector2f(CX * CellCm / 100.f, CY * CellCm / 100.f));   // UV en metres
			CornerVertex[c] = V;
			++NumVerts;
			return V;
		};

	for (int32 Y = 0; Y < N; ++Y)
	{
		for (int32 X = 0; X < N; ++X)
		{
			if (RenderSurfaceMm[Y * N + X] == DryMm) continue;
			const int32 V00 = GetVertex(X, Y);
			const int32 V10 = GetVertex(X + 1, Y);
			const int32 V01 = GetVertex(X, Y + 1);
			const int32 V11 = GetVertex(X + 1, Y + 1);
			// Meme ordre que la face du dessus de ton greedy mesher.
			// Si la surface n'est visible que par en dessous : inverse les 2 derniers indices.
			Builder.AddTriangle(V00, V01, V11);
			Builder.AddTriangle(V00, V11, V10);
		}
	}

	// 4) Envoi, meme schema que AVoxelChunck.
	if (!bHasSectionGroup)
	{
		Mesh->CreateSectionGroup(GroupKey, MoveTemp(Streams));
		Mesh->UpdateSectionConfig(FRealtimeMeshSectionKey::CreateForPolyGroup(GroupKey, 0), FRealtimeMeshSectionConfig(), true);
		bHasSectionGroup = true;
	}
	else
	{
		Mesh->UpdateSectionGroup(GroupKey, MoveTemp(Streams));
	}

	UE_LOG(LogTemp, Verbose, TEXT("AWaterTileActor::Rebuild --> tuile (%d, %d) %d cellules, %d sommets, %.2f ms"),
		TileCoord.X, TileCoord.Y, WetCells, NumVerts, (FPlatformTime::Seconds() - T0) * 1000.0);
}