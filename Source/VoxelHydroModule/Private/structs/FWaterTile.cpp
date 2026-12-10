#include "Structs/FWaterTile.h"

#include "ChunckManager.h"
#include "VoxelMath.h"
#include "DrawDebugHelpers.h"

FIntPoint FWaterTile::TileCoordFromVoxel(int32 VX, int32 VY)
{
	// Deux FloorDivInt : sans eux, la tuile -1 et la tuile 0 se chevauchent.
	const int32 CellX = FloorDivInt(VX, CellVox);
	const int32 CellY = FloorDivInt(VY, CellVox);
	return FIntPoint(FloorDivInt(CellX, N), FloorDivInt(CellY, N));
}

FIntPoint FWaterTile::MirrorCell(int32 D, int32 X, int32 Y)
{
	// Cellule de la tuile voisine qui touche (X, Y) dans la direction D.
	switch (D)
	{
	case 0:  return FIntPoint(N - 1, Y);   // ouest
	case 1:  return FIntPoint(0, Y);       // est
	case 2:  return FIntPoint(X, N - 1);   // sud
	default: return FIntPoint(X, 0);       // nord
	}
}

bool FWaterTile::Init(FIntPoint InTileCoord, int32 InRefVoxZ, AChunckManager& Manager)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Hydro_TileInit);
	const double T0 = FPlatformTime::Seconds();

	VoxelSizeCm = (int32)Manager.VoxelSize;
	if (VoxelSizeCm <= 0)
	{
		UE_LOG(LogTemp, Error, TEXT("FWaterTile::Init --> VoxelSize invalide (%d)"), VoxelSizeCm);
		return false;
	}

	TileCoord = InTileCoord;
	RefVoxZ = InRefVoxZ;
	OriginVox = FIntPoint(TileCoord.X * N * CellVox, TileCoord.Y * N * CellVox);

	BedRelCm.SetNumUninitialized(N * N);
	DepthM.SetNumZeroed(N * N);
	FluxM3s.SetNumZeroed(N * N * 4);
	RingBedRelCm.SetNumUninitialized(4 * N);

	for (int32 Y = 0; Y < N; ++Y)
	{
		for (int32 X = 0; X < N; ++X)
		{
			BedRelCm[Index(X, Y)] = ComputeCellBedRelCm(Manager, X, Y);
		}
	}

	// Couronne exterieure : le fond juste au-dela de chaque bord (sert aux bords ouverts).
	for (int32 K = 0; K < N; ++K)
	{
		RingBedRelCm[0 * N + K] = ComputeCellBedRelCm(Manager, -1, K);
		RingBedRelCm[1 * N + K] = ComputeCellBedRelCm(Manager, N, K);
		RingBedRelCm[2 * N + K] = ComputeCellBedRelCm(Manager, K, -1);
		RingBedRelCm[3 * N + K] = ComputeCellBedRelCm(Manager, K, N);
	}

	bAsleep = false;
	bWakeRequested = false;
	bNetDirty = true;
	StillTimeSec = 0.f;
	LastMaxChange = 0.f;
	bHasPendingBedRect = false;

	UE_LOG(LogTemp, Log, TEXT("FWaterTile::Init --> tuile (%d, %d), RefVoxZ %d, %.1f ms"),
		TileCoord.X, TileCoord.Y, RefVoxZ, (FPlatformTime::Seconds() - T0) * 1000.0);
	return true;
}

int32 FWaterTile::FindColumnSurfaceVox(AChunckManager& Manager, int32 GX, int32 GY) const
{
	// UN seul calcul pour toute la fenetre verticale : bruit 2D une fois, une requete pinceaux, un verrou.
	const int32 ZMin = RefVoxZ - SearchDownVox;
	const int32 ZMax = RefVoxZ + SearchUpVox;
	thread_local FVoxelColumnMaterials Mats;   // garde sa memoire d'une colonne a l'autre
	Manager.ComputeColumnMaterials(GX, GY, ZMin, ZMax, Mats, nullptr);
	if (Mats.Num() != ZMax - ZMin + 1)
	{
		return RefVoxZ;   // generateur pas pret
	}
	auto IsSolid = [&](int32 Z) { return Mats[Z - ZMin] != 0; };

	if (!IsSolid(RefVoxZ))
	{
		for (int32 Z = RefVoxZ - 1; Z >= ZMin; --Z)   // air : on descend jusqu'au premier solide
		{
			if (IsSolid(Z)) return Z + 1;
		}
		return ZMin;
	}
	for (int32 Z = RefVoxZ + 1; Z <= ZMax; ++Z)       // roche : on remonte jusqu'a l'air
	{
		if (!IsSolid(Z)) return Z;
	}
	return ZMax;
}

float FWaterTile::ComputeCellBedRelCm(AChunckManager& Manager, int32 X, int32 Y) const
{
	// MAX des CellVox x CellVox colonnes : garde les murs d'un voxel. Marche aussi hors tuile (couronne).
	int32 BestVoxZ = MIN_int32;
	for (int32 DY = 0; DY < CellVox; ++DY)
	{
		for (int32 DX = 0; DX < CellVox; ++DX)
		{
			const int32 GX = OriginVox.X + X * CellVox + DX;
			const int32 GY = OriginVox.Y + Y * CellVox + DY;
			BestVoxZ = FMath::Max(BestVoxZ, FindColumnSurfaceVox(Manager, GX, GY));
		}
	}
	// Soustraction entiere AVANT la conversion en float : exacte.
	return (float)((BestVoxZ - RefVoxZ) * VoxelSizeCm);
}

float FWaterTile::NeighborSurfaceM(const FWaterTile& O, int32 CellIndex) const
{
	// La voisine a son propre zero vertical : on la ramene dans notre repere (ecart entier, exact).
	const float OffsetCm = (float)((O.RefVoxZ - RefVoxZ) * VoxelSizeCm);
	return (O.BedRelCm[CellIndex] + OffsetCm) * 0.01f + O.DepthM[CellIndex];
}

bool FWaterTile::AddVolumeAt(const FVector& PointCm, double VolumeM3)
{
	if (VolumeM3 <= 0.0)
	{
		return false;
	}

	const int32 VX = FMath::FloorToInt32(PointCm.X / VoxelSizeCm);
	const int32 VY = FMath::FloorToInt32(PointCm.Y / VoxelSizeCm);
	const int32 CX = FloorDivInt(VX - OriginVox.X, CellVox);
	const int32 CY = FloorDivInt(VY - OriginVox.Y, CellVox);

	constexpr int32 R = SplashRadiusCells;
	constexpr int32 R2 = R * R;

	int32 Count = 0;
	for (int32 DY = -R; DY <= R; ++DY)
	{
		for (int32 DX = -R; DX <= R; ++DX)
		{
			if (DX * DX + DY * DY > R2 || !IsInside(CX + DX, CY + DY)) continue;
			++Count;
		}
	}
	if (Count == 0)
	{
		return false;   // l'appelant compte la perte
	}

	const float AddDepthM = (float)(VolumeM3 / (double)Count / CellAreaM2());
	for (int32 DY = -R; DY <= R; ++DY)
	{
		for (int32 DX = -R; DX <= R; ++DX)
		{
			if (DX * DX + DY * DY > R2 || !IsInside(CX + DX, CY + DY)) continue;
			DepthM[Index(CX + DX, CY + DY)] += AddDepthM;
		}
	}
	return true;
}

double FWaterTile::ComputeStoredM3() const
{
	double Sum = 0.0;
	for (const float D : DepthM)
	{
		Sum += (double)D;
	}
	return Sum * CellAreaM2();
}

void FWaterTile::ComputeFluxes(float Dt, const FWaterTileNeighbors& Nb)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Hydro_ComputeFluxes);

	const float L = CellSizeM();
	const float CellArea = L * L;
	const float Accel = Dt * GravityMs2 * L;   // dt * g * l : m3/s par metre d'ecart

	for (int32 Y = 0; Y < N; ++Y)
	{
		for (int32 X = 0; X < N; ++X)
		{
			const int32 i = Index(X, Y);
			const float D = DepthM[i];

			// Cellule seche : elle ne donne rien (K vaudrait 0 de toute facon).
			if (D <= 0.f)
			{
				FluxM3s[i * 4 + 0] = FluxM3s[i * 4 + 1] = FluxM3s[i * 4 + 2] = FluxM3s[i * 4 + 3] = 0.f;
				continue;
			}

			const float S = BedRelCm[i] * 0.01f + D;
			float F[4] = { 0.f, 0.f, 0.f, 0.f };
			float Sum = 0.f;

			for (int32 d = 0; d < 4; ++d)
			{
				const int32 NX = X + DirX[d];
				const int32 NY = Y + DirY[d];
				float Sn = 0.f;

				if (IsInside(NX, NY))
				{
					const int32 n = Index(NX, NY);
					Sn = BedRelCm[n] * 0.01f + DepthM[n];
				}
				else if (Nb.Kind[d] == EWaterEdgeKind::Exchange)
				{
					const FWaterTile& O = *Nb.Tile[d];
					const FIntPoint M = MirrorCell(d, X, Y);
					Sn = NeighborSurfaceM(O, O.Index(M.X, M.Y));
				}
				else if (Nb.Kind[d] == EWaterEdgeKind::Wall)
				{
					// La voisine dort : on peut la lire. Si on pousse contre elle, on la reveille,
					// et le bord reste un mur PENDANT ce pas : rien ne passe, rien ne se perd.
					const FWaterTile& O = *Nb.Tile[d];
					const FIntPoint M = MirrorCell(d, X, Y);
					if (S - NeighborSurfaceM(O, O.Index(M.X, M.Y)) > WakeDhM)
					{
						Nb.Tile[d]->bWakeRequested = true;
					}
					FluxM3s[i * 4 + d] = 0.f;
					continue;   // F[d] reste a 0
				}
				else // Open
				{
					const int32 K = (d < 2) ? Y : X;
					Sn = RingBedRelCm[d * N + K] * 0.01f;   // la couronne n'a pas d'eau
				}

				// Tuyau virtuel : l'ancien flux (l'elan) + l'acceleration due a l'ecart.
				float Fd = FMath::Max(0.f, FlowDamping * FluxM3s[i * 4 + d] + Accel * (S - Sn));
				if (Fd < MinFluxM3s)
				{
					Fd = 0.f;
				}
				F[d] = Fd;
				Sum += Fd;
			}

			// Garde-fou de volume : pendant Dt, on ne peut pas sortir plus que D * aire.
			if (Sum > 0.f)
			{
				const float K = FMath::Min(1.f, (D * CellArea) / (Sum * Dt));
				for (int32 d = 0; d < 4; ++d)
				{
					F[d] *= K;
				}
			}

			for (int32 d = 0; d < 4; ++d)
			{
				FluxM3s[i * 4 + d] = F[d];
			}
		}
	}
}

float FWaterTile::ApplyFluxes(float Dt, const FWaterTileNeighbors& Nb)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Hydro_ApplyFluxes);

	const float L = CellSizeM();
	const float CellArea = L * L;
	float LeakBest[4] = { 0.f, 0.f, 0.f, 0.f };
	for (int32 d = 0; d < 4; ++d)
	{
		LeakM3[d] = 0.0;
		LeakMaxK[d] = INDEX_NONE;
	}

	float MaxChange = 0.f;

	for (int32 Y = 0; Y < N; ++Y)
	{
		for (int32 X = 0; X < N; ++X)
		{
			const int32 i = Index(X, Y);
			float NetM3s = 0.f;

			for (int32 d = 0; d < 4; ++d)
			{
				const float Out = FluxM3s[i * 4 + d];
				NetM3s -= Out;   // ce qui sort, toujours

				const int32 NX = X + DirX[d];
				const int32 NY = Y + DirY[d];

				if (IsInside(NX, NY))
				{
					NetM3s += FluxM3s[Index(NX, NY) * 4 + Opposite[d]];
				}
				else if (Nb.Kind[d] == EWaterEdgeKind::Exchange)
				{
					// Le MEME nombre que la voisine soustrait chez elle : conservation exacte.
					const FWaterTile& O = *Nb.Tile[d];
					const FIntPoint M = MirrorCell(d, X, Y);
					NetM3s += O.FluxM3s[O.Index(M.X, M.Y) * 4 + Opposite[d]];
				}
				else if (Nb.Kind[d] == EWaterEdgeKind::Open && Out > 0.f)
				{
					// Sortie du systeme : comptee, jamais perdue en silence.
					const int32 K = (d < 2) ? Y : X;
					LeakM3[d] += (double)Out * (double)Dt;
					if (Out > LeakBest[d])
					{
						LeakBest[d] = Out;
						LeakMaxK[d] = K;
					}
				}
				// Wall : rien n'entre (le flux vers une tuile endormie est 0 et ses flux a elle aussi).
			}

			const float DeltaD = NetM3s * Dt / CellArea;   // m3/s * s / m2 = m
			DepthM[i] = FMath::Max(DepthM[i] + DeltaD, 0.f);
			MaxChange = FMath::Max(MaxChange, FMath::Abs(DeltaD));
		}
	}

	LastMaxChange = MaxChange;
	return MaxChange;
}

void FWaterTile::ZeroFluxes()
{
	for (float& F : FluxM3s)
	{
		F = 0.f;
	}
}

bool FWaterTile::GetCellRectForOp(const FVoxelBrushOp& Op, FIntRect& OutRect) const
{
	// Sphere entierement hors de la fenetre verticale : rien a faire.
	if (Op.CenterVoxel.Z + Op.RadiusVoxels < RefVoxZ - SearchDownVox) return false;
	if (Op.CenterVoxel.Z - Op.RadiusVoxels > RefVoxZ + SearchUpVox) return false;

	int32 MinX = FloorDivInt(Op.CenterVoxel.X - Op.RadiusVoxels - OriginVox.X, CellVox);
	int32 MaxX = FloorDivInt(Op.CenterVoxel.X + Op.RadiusVoxels - OriginVox.X, CellVox);
	int32 MinY = FloorDivInt(Op.CenterVoxel.Y - Op.RadiusVoxels - OriginVox.Y, CellVox);
	int32 MaxY = FloorDivInt(Op.CenterVoxel.Y + Op.RadiusVoxels - OriginVox.Y, CellVox);

	// [-1, N] : on inclut la couronne.
	MinX = FMath::Max(MinX, -1);
	MinY = FMath::Max(MinY, -1);
	MaxX = FMath::Min(MaxX, N);
	MaxY = FMath::Min(MaxY, N);
	if (MinX > MaxX || MinY > MaxY)
	{
		return false;
	}

	OutRect = FIntRect(MinX, MinY, MaxX, MaxY);   // bornes INCLUSES
	return true;
}

void FWaterTile::RefreshBed(AChunckManager& Manager, const FIntRect& Rect)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Hydro_RefreshBed);
	const double T0 = FPlatformTime::Seconds();
	int32 Cells = 0;

	for (int32 Y = Rect.Min.Y; Y <= Rect.Max.Y; ++Y)
	{
		for (int32 X = Rect.Min.X; X <= Rect.Max.X; ++X)
		{
			const bool bInX = (X >= 0 && X < N);
			const bool bInY = (Y >= 0 && Y < N);

			if (bInX && bInY)
			{
				const int32 i = Index(X, Y);
				BedRelCm[i] = ComputeCellBedRelCm(Manager, X, Y);
				// DepthM ne change PAS : le volume est conserve.

				// Les debits calcules pour l'ancien fond n'ont plus de sens.
				for (int32 d = 0; d < 4; ++d)
				{
					FluxM3s[i * 4 + d] = 0.f;
					const int32 NX = X + DirX[d];
					const int32 NY = Y + DirY[d];
					if (IsInside(NX, NY))
					{
						FluxM3s[Index(NX, NY) * 4 + Opposite[d]] = 0.f;
					}
				}
				++Cells;
			}
			else if (bInX != bInY)
			{
				// Cellule de la couronne (les 4 coins exterieurs sont ignores).
				int32 D, K;
				if (!bInX) { D = (X < 0) ? 0 : 1; K = Y; }
				else { D = (Y < 0) ? 2 : 3; K = X; }
				RingBedRelCm[D * N + K] = ComputeCellBedRelCm(Manager, X, Y);
			}
		}
	}

	UE_LOG(LogTemp, Log, TEXT("FWaterTile::RefreshBed --> tuile (%d, %d), %d cellules, %.2f ms"),
		TileCoord.X, TileCoord.Y, Cells, (FPlatformTime::Seconds() - T0) * 1000.0);
}

void FWaterTile::DrawDebug(const UWorld* World) const
{
#if ENABLE_DRAW_DEBUG
	if (!World || DepthM.Num() != N * N)
	{
		return;
	}
	const double CellCm = (double)(CellVox * VoxelSizeCm);
	const double TileCm = N * CellCm;
	const FVector Corner = OriginCm();

	DrawDebugBox(World, Corner + FVector(TileCm * 0.5, TileCm * 0.5, 0.0),
		FVector(TileCm * 0.5, TileCm * 0.5, 50.0),
		bAsleep ? FColor(80, 80, 80) : FColor::White, false, -1.f, 0, 4.f);

	for (int32 Y = 0; Y < N; ++Y)
	{
		for (int32 X = 0; X < N; ++X)
		{
			const int32 i = Index(X, Y);
			if (DepthM[i] <= WetThresholdM) continue;
			const double DepthCm = (double)DepthM[i] * 100.0;
			const FVector Center(
				Corner.X + (X + 0.5) * CellCm,
				Corner.Y + (Y + 0.5) * CellCm,
				Corner.Z + BedRelCm[i] + DepthCm * 0.5);
			DrawDebugSolidBox(World, Center, FVector(CellCm * 0.45, CellCm * 0.45, DepthCm * 0.5),
				FColor(0, 100, 255), false, -1.f);
		}
	}
#endif
}