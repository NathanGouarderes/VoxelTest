#include "Collapse/CollapseResolve.h"
#include "Async/ParallelFor.h"
#include "Structs/FVoxelColumnQuery.h"

namespace
{
	/** Avec une resistance sans fin, seul ce qui ne touche rien « cede » : c'est ce qui flottait deja. */
	FCollapseRules ClpEndless(FCollapseRules R) { R.StoneM = R.EarthM = R.WoodM = R.RubbleM = 1000000; return R; }

	enum : uint8 { ReadPlan = 1, ReadBrushes = 2, SkipHoles = 4, Thin = 8 };

	int32 ClpDiv(int32 A, int32 B) { return A >= 0 ? A / B : -((-A + B - 1) / B); }

	/** Lit des colonnes du monde. Les pinceaux utiles sont cherches une fois pour toute la boite. */
	class FClpReader
	{
	public:
		FClpReader(const FCollapseWorld& InWorld, const FCollapseTicket& T, uint8 InFlags, const TArray<const FVoxelPatch*>& InExtra, const FIntVector& Min, const FIntVector& Max)
			: World(InWorld), Extra(InExtra), Flags(InFlags)
		{
			Generator.SetConfig(World.Terrain);
			if ((Flags & ReadPlan) && World.Plan.IsValid() && World.Plan->IntersectsBox(Min, Max)) { bPlan = true; }
			if ((Flags & ReadBrushes) && World.Brushes.IsValid())
			{
				const int64 A[3] = { Min.X, Min.Y, Min.Z }, B[3] = { Max.X, Max.Y, Max.Z };
				TArray<int32> All;
				World.Brushes->QueryBox(A, B, All);
				for (const int32 i : All)
				{
					const FVoxelBrushOp& Op = World.Brushes->GetOp(i);
					if (Op.Seq > T.ToSeq) { continue; }
					if ((Flags & SkipHoles) && Op.Seq >= T.FromSeq && Op.MaterialId == 0) { continue; }    // « avant » : sans ces trous
					Ops.Add(i);
				}
			}
		}

		/** Colonne (X, Y), voxels ZMin + k * Step. */
		void Read(int32 X, int32 Y, int32 ZMin, int32 Step, int32 Count, uint8* Out)
		{
			if (X != HX || Y != HY)
			{
				HX = X;
				HY = Y;
				if (Generator.IsReady())
				{
					Height = Generator.ComputeHeight((float)X, (float)Y);
					Geology = Generator.ComputeColumnGeology((float)X, (float)Y);
				}
			}
			for (int32 k = 0; k < Count; ++k)
			{
				const int32 Z = ZMin + k * Step;
				Out[k] = Generator.IsReady() && (float)Z < Height + 1.f ? Generator.MaterialIdAt(Geology, Height, X, Y, Z, 0) : 0;
				uint8 M = 0;
				if (bPlan && World.Plan->MaterialAt(FIntVector(X, Y, Z), 0, M)) { Out[k] = M; }
			}
			Edit(X, Y, ZMin, Step, Count, Out);
		}

		bool HasEdits() const { return Ops.Num() > 0 || World.Edits.Num() > 0 || Extra.Num() > 0; }

		/** Ce qui a ete change depuis la naissance du monde : trous, chutes, editions. */
		void Edit(int32 X, int32 Y, int32 ZMin, int32 Step, int32 Count, uint8* Out)
		{
			if (Ops.Num() > 0)
			{
				if (Step == 1) { VoxelColumn::ApplyBrushOps(*World.Brushes, Ops, X, Y, ZMin, Count, Out); }
				else { for (int32 k = 0; k < Count; ++k) { VoxelColumn::ApplyBrushOps(*World.Brushes, Ops, X, Y, ZMin + k * Step, 1, Out + k); } }
			}
			if ((Flags & ReadBrushes) && World.Edits.Num() > 0)
			{
				const int32 CS = World.ChunkSize, CX = ClpDiv(X, CS), CY = ClpDiv(Y, CS);
				for (int32 k = 0; k < Count; ++k)
				{
					const int32 Z = ZMin + k * Step, CZ = ClpDiv(Z, CS);
					if (const TMap<int32, FVoxelDataStructure>* L = World.Edits.Find(FIntVector(CX, CY, CZ)))
					{
						if (const FVoxelDataStructure* E = L->Find((X - CX * CS) + (Y - CY * CS) * CS + (Z - CZ * CS) * CS * CS)) { Out[k] = E->Material.Id; }
					}
				}
			}
			for (const FVoxelPatch* P : Extra) { P->ApplyColumn(X, Y, ZMin, Step, Count, Out); }
		}

	private:
		const FCollapseWorld& World;
		const TArray<const FVoxelPatch*>& Extra;
		uint8 Flags;
		bool bPlan = false;
		TArray<int32> Ops;
		FTerrainGenerator Generator;
		FTerrainColumnGeology Geology;
		float Height = 0.f;
		int32 HX = MIN_int32, HY = MIN_int32;
	};

	const TArray<const FVoxelPatch*>& ClpNothing() { static const TArray<const FVoxelPatch*> Nothing; return Nothing; }

	FIntVector ClpMax(const FCollapseGrid& G) { return G.MinVoxel + G.Size * G.CellVox - FIntVector(1); }

	/** Remplit la grille. Une cellule de plus d'un voxel est lue en 8 points : pleine si plus de la moitie l'est. */
	void ClpFill(FCollapseGrid& G, const FCollapseWorld& World, const FCollapseTicket& T, uint8 Flags, const TArray<const FVoxelPatch*>& Extra)
	{
		const int32 SX = G.Size.X, SY = G.Size.Y, SZ = G.Size.Z, C = G.CellVox;
		if (C == 1 && (Flags & ReadPlan) && World.Plan.IsValid())
		{
			// A l'echelle du voxel, les batiments sont ecrits par blocs, comme dans un troncon : bien plus rapide que voxel par voxel.
			ClpFill(G, World, T, Flags & Thin, ClpNothing());                                  // le terrain seul
			constexpr int32 B = 32;
			const int32 NX = FMath::DivideAndRoundUp(SX, B), NY = FMath::DivideAndRoundUp(SY, B), NZ = FMath::DivideAndRoundUp(SZ, B);
			ParallelFor(TEXT("Voxel.Collapse.Buildings"), NX * NY * NZ, 1, [&](int32 k)
			{
				const FIntVector O((k % NX) * B, ((k / NX) % NY) * B, (k / (NX * NY)) * B);
				TArray<FVoxelDataStructure> Block;
				Block.SetNumZeroed(B * B * B);
				const FIntVector E(FMath::Min(B, SX - O.X), FMath::Min(B, SY - O.Y), FMath::Min(B, SZ - O.Z));
				for (int32 z = 0; z < E.Z; ++z) { for (int32 y = 0; y < E.Y; ++y) { for (int32 x = 0; x < E.X; ++x) { Block[x + B * (y + B * z)].Material.Id = G.Mat[G.At(O.X + x, O.Y + y, O.Z + z)]; } } }
				World.Plan->ApplyToVolume(Block, B, G.MinVoxel + O, 1, 0);
				for (int32 z = 0; z < E.Z; ++z) { for (int32 y = 0; y < E.Y; ++y) { for (int32 x = 0; x < E.X; ++x) { G.Mat[G.At(O.X + x, O.Y + y, O.Z + z)] = Block[x + B * (y + B * z)].Material.Id; } } }
			}, EParallelForFlags::Unbalanced);
			if ((Flags & ReadBrushes) == 0 && Extra.Num() == 0) { return; }
			ParallelFor(TEXT("Voxel.Collapse.Holes"), SY, 8, [&](int32 Y)
			{
				FClpReader R(World, T, Flags & ~ReadPlan, Extra, FIntVector(G.MinVoxel.X, G.MinVoxel.Y + Y, G.MinVoxel.Z), FIntVector(ClpMax(G).X, G.MinVoxel.Y + Y, ClpMax(G).Z));
				if (!R.HasEdits()) { return; }
				TArray<uint8> Col;
				Col.SetNumUninitialized(SZ);
				for (int32 X = 0; X < SX; ++X)
				{
					for (int32 Z = 0; Z < SZ; ++Z) { Col[Z] = G.Mat[G.At(X, Y, Z)]; }
					R.Edit(G.MinVoxel.X + X, G.MinVoxel.Y + Y, G.MinVoxel.Z, 1, SZ, Col.GetData());
					for (int32 Z = 0; Z < SZ; ++Z) { G.Mat[G.At(X, Y, Z)] = Col[Z]; }
				}
			}, EParallelForFlags::Unbalanced);
			return;
		}
		ParallelFor(TEXT("Voxel.Collapse.Fill"), SY, 8, [&](int32 Y)
		{
			FClpReader R(World, T, Flags, Extra, FIntVector(G.MinVoxel.X, G.MinVoxel.Y + Y * C, G.MinVoxel.Z), FIntVector(ClpMax(G).X, G.MinVoxel.Y + Y * C + C - 1, ClpMax(G).Z));
			TArray<uint8> Col;
			Col.SetNumUninitialized(SZ);
			TArray<uint8> Many;
			Many.SetNumUninitialized(SZ * 8);
			const int32 O[2] = { C / 4, C - 1 - C / 4 };
			for (int32 X = 0; X < SX; ++X)
			{
				if (G.Closed.Num() > 0 && G.Closed[X + Y * SX]) { continue; }
				const int32 WX = G.MinVoxel.X + X * C, WY = G.MinVoxel.Y + Y * C;
				if (C == 1)
				{
					R.Read(WX, WY, G.MinVoxel.Z, 1, SZ, Col.GetData());
					for (int32 Z = 0; Z < SZ; ++Z) { G.Mat[G.At(X, Y, Z)] = Col[Z]; }
					continue;
				}
				for (int32 i = 0; i < 8; ++i)
				{
					R.Read(WX + O[i & 1], WY + O[(i >> 1) & 1], G.MinVoxel.Z + O[i >> 2], C, SZ, Many.GetData() + i * SZ);
				}
				for (int32 Z = 0; Z < SZ; ++Z)
				{
					int32 Full = 0;
					uint8 M = 0;
					for (int32 i = 0; i < 8; ++i) { const uint8 V = Many[i * SZ + Z]; if (V) { ++Full; M = FMath::Max(M, V); } }
					if (Full > ((Flags & Thin) ? 1 : 4)) { G.Mat[G.At(X, Y, Z)] = M; }     // batiment : un mur mince reste un mur
				}
			}
		}, EParallelForFlags::Unbalanced);
	}

	/** La plus petite cellule qui tient dans la limite. */
	void ClpFit(FCollapseGrid& G, const FIntVector& Min, const FIntVector& Max, int32 CellVox, int32 VoxelCm, int32 MaxCells)
	{
		for (int32 C = FMath::Max(1, CellVox); ; ++C)
		{
			const FIntVector S((Max.X - Min.X) / C + 1, (Max.Y - Min.Y) / C + 1, (Max.Z - Min.Z) / C + 1);
			if ((int64)S.X * S.Y * S.Z <= MaxCells) { G.Init(Min, S, C, VoxelCm); return; }
		}
	}

	const FBuildingDesc* ClpBuilding(const FCollapseWorld& World, int32 Id)
	{
		const int32 i = World.Plan.IsValid() ? World.Plan->FindBuildingIndex(Id) : INDEX_NONE;
		return i == INDEX_NONE ? nullptr : &World.Plan->Buildings[i];
	}

	void ClpBuildingBox(const FBuildingDesc& B, FIntVector& Min, FIntVector& Max)
	{
		FIntPoint A, C;
		BuildingBoundsXY(B, A, C);
		Min = FIntVector(A.X - 3, A.Y - 3, B.FoundationZ - 4);
		Max = FIntVector(C.X + 3, C.Y + 3, FSettlementPlan::GetTopZ(B) + 4);
	}

	/** Boite du sol : autour des trous, a l'echelle de leur taille. */
	void ClpGroundGrid(FCollapseGrid& G, const TArray<VoxelCollapse::FHole>& Holes, const FCollapseRules& Rules, int32 VoxelCm)
	{
		int32 R = 0;
		FIntVector Lo(MAX_int32, MAX_int32, MAX_int32), Hi(MIN_int32, MIN_int32, MIN_int32);
		for (const VoxelCollapse::FHole& H : Holes)
		{
			R = FMath::Max(R, H.Radius);
			for (int32 A = 0; A < 3; ++A) { Lo[A] = FMath::Min(Lo[A], H.Center[A] - H.Radius); Hi[A] = FMath::Max(Hi[A], H.Center[A] + H.Radius); }
		}
		const int32 Cell = R <= Rules.SmallHoleVox ? 1 : (R <= Rules.MediumHoleVox ? 5 : 20);
		const int32 Margin = R <= Rules.SmallHoleVox ? 28 : (R <= Rules.MediumHoleVox ? 90 : 240);
		ClpFit(G, Lo - FIntVector(Margin), Hi + FIntVector(Margin), Cell, VoxelCm, Rules.MaxCells);
		if (R <= Rules.MediumHoleVox) { return; }
		// Grand trou : seulement une bande autour de chaque bord. Ailleurs, tenu.
		G.Closed.SetNumZeroed(G.Size.X * G.Size.Y);
		for (int32 Y = 0; Y < G.Size.Y; ++Y)
		{
			for (int32 X = 0; X < G.Size.X; ++X)
			{
				const int64 WX = G.MinVoxel.X + X * G.CellVox, WY = G.MinVoxel.Y + Y * G.CellVox;
				bool bNear = false;
				for (const VoxelCollapse::FHole& H : Holes)
				{
					const int64 DX = WX - H.Center.X, DY = WY - H.Center.Y, D2 = DX * DX + DY * DY;
					const int64 In = FMath::Max(0, H.Radius - Margin), Ex = H.Radius + Margin;
					bNear |= D2 >= In * In && D2 <= Ex * Ex;
				}
				G.Closed[X + Y * G.Size.X] = bNear ? 0 : 1;
			}
		}
	}

	/** Ce qui tombe, en voxels. Grosse cellule : tout son plein, plus le mince reste accroche autour d'elle. */
	void ClpFalling(const FCollapseGrid& G, const TArray<uint8>& Falls, const FCollapseWorld& World, const FCollapseTicket& T, uint8 Flags, const TArray<const FVoxelPatch*>& Extra, FVoxelPatch& Out)
	{
		const int32 C = G.CellVox;
		FIntVector Lo = G.Size, Hi(-1, -1, -1);
		for (int32 i = 0; i < Falls.Num(); ++i)
		{
			if (!Falls[i]) { continue; }
			const FIntVector P(i % G.Size.X, (i / G.Size.X) % G.Size.Y, i / (G.Size.X * G.Size.Y));
			for (int32 A = 0; A < 3; ++A) { Lo[A] = FMath::Min(Lo[A], P[A]); Hi[A] = FMath::Max(Hi[A], P[A]); }
		}
		if (C > 1) { for (int32 A = 0; A < 3; ++A) { Lo[A] = FMath::Max(0, Lo[A] - 1); Hi[A] = FMath::Min(G.Size[A] - 1, Hi[A] + 1); } }
		auto Goes = [&](int32 X, int32 Y, int32 Z)
		{
			const int32 I = G.At(X, Y, Z);
			if (Falls[I]) { return true; }
			if (C == 1 || G.Mat[I] != 0) { return false; }
			bool bBy = false;
			for (int32 k = 0; k < 6; ++k)
			{
				const int32 QX = X + (k == 0) - (k == 1), QY = Y + (k == 2) - (k == 3), QZ = Z + (k == 4) - (k == 5);
				if (!G.Inside(QX, QY, QZ)) { continue; }
				const int32 Q = G.At(QX, QY, QZ);
				if (Falls[Q]) { bBy = true; }
				else if (G.Mat[Q] != 0) { return false; }       // encore accroche a quelque chose qui tient
			}
			return bBy;
		};
		const FIntVector Min = G.MinVoxel + Lo * C, Max = G.MinVoxel + Hi * C + FIntVector(C - 1);
		const int32 W = Max.X - Min.X + 1, H = Max.Y - Min.Y + 1, D = Max.Z - Min.Z + 1;
		TArray<TArray<TPair<int32, FVoxelRun>>> Rows;
		Rows.SetNum(H);
		ParallelFor(TEXT("Voxel.Collapse.Falling"), H, 16, [&](int32 Y)
		{
			FClpReader R(World, T, Flags, Extra, FIntVector(Min.X, Min.Y + Y, Min.Z), FIntVector(Max.X, Min.Y + Y, Max.Z));
			TArray<uint8> Col;
			Col.SetNumUninitialized(D);
			for (int32 X = 0; X < W; ++X)
			{
				const int32 GX = Lo.X + X / C, GY = Lo.Y + Y / C;
				bool bAny = false, bRead = C == 1;
				for (int32 GZ = Lo.Z; GZ <= Hi.Z; ++GZ)
				{
					if (!Goes(GX, GY, GZ)) { bAny = false; continue; }
					if (!bRead) { R.Read(Min.X + X, Min.Y + Y, Min.Z, 1, D, Col.GetData()); bRead = true; }
					for (int32 k = 0; k < C; ++k)
					{
						const int32 Z = (GZ - Lo.Z) * C + k;
						const uint8 M = C == 1 ? G.Mat[G.At(GX, GY, GZ)] : Col[Z];
						if (M == 0) { bAny = false; continue; }
						if (bAny && Rows[Y].Last().Value.Material == M) { ++Rows[Y].Last().Value.Count; continue; }
						FVoxelRun Run;
						Run.Z = Min.Z + Z;
						Run.Count = 1;
						Run.Material = M;
						Rows[Y].Emplace(X + Y * W, Run);
						bAny = true;
					}
				}
			}
		}, EParallelForFlags::Unbalanced);
		TArray<TPair<int32, FVoxelRun>> Flat;
		for (TArray<TPair<int32, FVoxelRun>>& Row : Rows) { Flat.Append(Row); }
		Out.Build(Min, Max, Flat);
	}

	/** Le sol sous la chute, avec tout ce qui est deja decide et sans ce qui tombe. */
	void ClpFloor(const FVoxelPatch& Falling, const FCollapseWorld& World, const FCollapseTicket& T, const TArray<const FVoxelPatch*>& Extra, FCollapseFloor& Out)
	{
		const int32 Margin = FMath::Clamp((Falling.Max.Z - Falling.Min.Z) / 2, 20, 80);
		Out.Min = FIntPoint(Falling.Min.X - Margin, Falling.Min.Y - Margin);
		Out.Size = FIntPoint(Falling.Width() + 2 * Margin, Falling.Max.Y - Falling.Min.Y + 1 + 2 * Margin);
		Out.Top.Init(MIN_int32, Out.Size.X * Out.Size.Y);
		Out.Ceil.Init(MAX_int32, Out.Size.X * Out.Size.Y);
		constexpr int32 Slab = 64, Deep = 4096;             // au plus 400 m de chute
		ParallelFor(TEXT("Voxel.Collapse.Floor"), Out.Size.Y, 16, [&](int32 Y)
		{
			const int32 WY = Out.Min.Y + Y;
			FClpReader R(World, T, ReadPlan | ReadBrushes, Extra, FIntVector(Out.Min.X, WY, Falling.Min.Z - Deep), FIntVector(Out.Min.X + Out.Size.X - 1, WY, Falling.Max.Z + Slab));
			uint8 Col[Slab];
			for (int32 X = 0; X < Out.Size.X; ++X)
			{
				const int32 WX = Out.Min.X + X, C = Out.At(X, Y);
				const FVoxelRun* Runs = nullptr;
				int32 NumRuns = 0;
				if (WX >= Falling.Min.X && WX <= Falling.Max.X && WY >= Falling.Min.Y && WY <= Falling.Max.Y)
				{
					const int32 F = (WX - Falling.Min.X) + (WY - Falling.Min.Y) * Falling.Width();
					Runs = Falling.Runs.GetData() + Falling.First[F];
					NumRuns = Falling.First[F + 1] - Falling.First[F];
				}
				auto Falls = [&](int32 Z) { for (int32 i = 0; i < NumRuns; ++i) { if (Z >= Runs[i].Z && Z < Runs[i].Z + Runs[i].Count) { return true; } } return false; };
				const int32 Start = NumRuns > 0 ? Runs[NumRuns - 1].Z + Runs[NumRuns - 1].Count - 1 : Falling.Max.Z;
				for (int32 Hi = Start; Hi > Start - Deep && Out.Top[C] == MIN_int32; Hi -= Slab)
				{
					R.Read(WX, WY, Hi - Slab + 1, 1, Slab, Col);
					for (int32 k = Slab - 1; k >= 0; --k)
					{
						const int32 Z = Hi - Slab + 1 + k;
						if (Col[k] != 0 && !Falls(Z)) { Out.Top[C] = Z + 1; break; }
					}
				}
				if (NumRuns > 0)
				{
					if (Out.Top[C] == MIN_int32) { Out.Top[C] = Start - Deep; }
					R.Read(WX, WY, Start + 1, 1, Slab, Col);
					for (int32 k = 0; k < Slab; ++k) { if (Col[k] != 0) { Out.Ceil[C] = Start + 1 + k; break; } }
				}
				else if (Out.Top[C] > Falling.Max.Z) { Out.Top[C] = MIN_int32; }       // un mur debout plus haut que la chute
			}
		}, EParallelForFlags::Unbalanced);
	}
}

void VoxelCollapse::HolesOf(const FCollapseWorld& World, const FCollapseTicket& Ticket, TArray<FHole>& Out)
{
	Out.Reset();
	if (!World.Brushes.IsValid()) { return; }
	TArray<TPair<int32, FHole>> Found;
	for (int32 i = 0; i < World.Brushes->Num(); ++i)
	{
		const FVoxelBrushOp& Op = World.Brushes->GetOp(i);
		if (Op.Seq < Ticket.FromSeq || Op.Seq > Ticket.ToSeq || Op.MaterialId != 0) { continue; }
		FHole H;
		H.Center = Op.CenterVoxel;
		H.Radius = Op.RadiusVoxels;
		Found.Emplace(Op.Seq, H);
	}
	Found.Sort([](const TPair<int32, FHole>& A, const TPair<int32, FHole>& B) { return A.Key < B.Key; });
	for (const TPair<int32, FHole>& P : Found) { Out.Add(P.Value); }
}

void VoxelCollapse::BuildingsTouched(const FCollapseWorld& World, const TArray<FHole>& Holes, const FVoxelPatch* Ground, TArray<int32>& OutIds)
{
	OutIds.Reset();
	if (!World.Plan.IsValid()) { return; }
	for (const FBuildingDesc& B : World.Plan->Buildings)
	{
		FIntVector Min, Max;
		ClpBuildingBox(B, Min, Max);
		bool bHit = false;
		for (const FHole& H : Holes)
		{
			int64 D2 = 0;
			for (int32 A = 0; A < 3; ++A)
			{
				const int64 D = H.Center[A] < Min[A] ? Min[A] - H.Center[A] : (H.Center[A] > Max[A] ? H.Center[A] - Max[A] : 0);
				D2 += D * D;
			}
			bHit |= D2 <= (int64)H.Radius * H.Radius;
		}
		if (Ground && !Ground->IsEmpty())
		{
			bHit |= Min.X <= Ground->Max.X && Max.X >= Ground->Min.X && Min.Y <= Ground->Max.Y && Max.Y >= Ground->Min.Y && Min.Z <= Ground->Max.Z && Max.Z >= Ground->Min.Z;
		}
		if (bHit) { OutIds.Add(B.Id); }
	}
	OutIds.Sort();
}

namespace
{
	/** La forme d'un morceau, assez fine pour l'image. */
	void ClpShape(const FCollapseGrid& G, FCollapsePiece& P)
	{
		const FIntVector Lo = FIntVector((P.Min.X - G.MinVoxel.X) / G.CellVox, (P.Min.Y - G.MinVoxel.Y) / G.CellVox, (P.Min.Z - G.MinVoxel.Z) / G.CellVox);
		const FIntVector N = FIntVector((P.Max.X - P.Min.X) / G.CellVox + 1, (P.Max.Y - P.Min.Y) / G.CellVox + 1, (P.Max.Z - P.Min.Z) / G.CellVox + 1);
		const int32 Step = FMath::Max(1, FMath::DivideAndRoundUp(FMath::Max3(N.X, N.Y, N.Z), 96));
		P.ShapeVox = Step * G.CellVox;
		P.ShapeSize = FIntVector(FMath::DivideAndRoundUp(N.X, Step), FMath::DivideAndRoundUp(N.Y, Step), FMath::DivideAndRoundUp(N.Z, Step));
		P.Shape.SetNumZeroed(P.ShapeSize.X * P.ShapeSize.Y * P.ShapeSize.Z);
		for (const int32 I : P.Cells)
		{
			const int32 X = (I % G.Size.X - Lo.X) / Step, Y = ((I / G.Size.X) % G.Size.Y - Lo.Y) / Step, Z = (I / (G.Size.X * G.Size.Y) - Lo.Z) / Step;
			const int32 At = X + P.ShapeSize.X * (Y + P.ShapeSize.Y * Z);
			if (P.Shape.IsValidIndex(At)) { P.Shape[At] = G.Mat[I]; }
		}
	}

	/** Premiere moitie : qu'est-ce qui tombe ? Independante des autres batiments, donc faisable en parallele. */
	void ClpDecide(const FCollapseWorld& World, const FCollapseTicket& T, const TArray<const FVoxelPatch*>& Ground, const FCollapseRules& Rules, const IVoxelCollapse& Impl, FCollapsePart& Out, FVoxelPatch& Falling)
	{
		Out.Ticket = T;
		FCollapseGrid After;
		uint8 Flags = ReadBrushes;
		TArray<int32> Cuts;
		TArray<VoxelCollapse::FHole> Holes;
		if (T.Part == 0)
		{
			VoxelCollapse::HolesOf(World, T, Holes);
			if (Holes.Num() == 0) { return; }
			ClpGroundGrid(After, Holes, Rules, World.VoxelCm);
		}
		else
		{
			const FBuildingDesc* B = ClpBuilding(World, T.Part);
			if (!B) { return; }
			FIntVector Min, Max;
			ClpBuildingBox(*B, Min, Max);
			ClpFit(After, Min, Max, 1, World.VoxelCm, Rules.MaxCells);
			Flags |= ReadPlan | Thin;
			for (int32 F = 1; F < B->Floors; ++F) { Cuts.Add(B->BaseZ + F * B->FloorHeightVox); }
		}
		Out.Cells = (int32)After.Num();
		Out.CellVox = After.CellVox;
		FCollapseGrid Before = After;
		ClpFill(After, World, T, Flags, Ground);
		static const TArray<const FVoxelPatch*> Nothing;
		ClpFill(Before, World, T, Flags | SkipHoles, Nothing);

		TArray<uint8> Falls;
		int32 N = 0;
		if (T.WeakPerMille > 0)
		{
			// La pluie : rien n'a ete creuse. Tombe ce qui tenait, et ne tient plus avec une matiere plus faible.
			FCollapseRules Weak = Rules;
			for (int32* M : { &Weak.StoneM, &Weak.EarthM, &Weak.WoodM, &Weak.RubbleM }) { *M = FMath::Max(1, *M * T.WeakPerMille / 1000); }
			FCollapseSupport Was, Now;
			Impl.BuildSupport(After, Rules, Was);
			Impl.BuildSupport(After, Weak, Now);
			Falls = MoveTemp(Now.Falls);
			for (int32 i = 0; i < Falls.Num(); ++i) { if (Falls[i] && Was.Falls[i]) { Falls[i] = 0; } N += Falls[i]; }
		}
		else { N = Impl.FindFalling(Before, After, Rules, Falls); }
		if (T.Part != 0)
		{
			// Etat du batiment : ce qui manque par rapport a l'origine, et le point le plus faible.
			FCollapseGrid Born = After;
			FMemory::Memzero(Born.Mat.GetData(), Born.Mat.Num());
			ClpFill(Born, World, T, ReadPlan | Thin, Nothing);
			FCollapseGrid Left = After;
			const int32 BaseCell = FMath::Max(0, (ClpBuilding(World, T.Part)->BaseZ - After.MinVoxel.Z) / After.CellVox);
			int64 Was = 0, Now = 0;
			for (int32 i = 0; i < Born.Mat.Num(); ++i)
			{
				if (Falls[i]) { Left.Mat[i] = 0; }
				if (Born.Mat[i] == 0 || i / (After.Size.X * After.Size.Y) < BaseCell) { continue; }
				++Was;
				Now += Left.Mat[i] != 0;
			}
			// Le toit : la plus haute cellule pleine de chaque colonne d'origine est-elle encore la ?
			const int32 Layer = After.Size.X * After.Size.Y;
			int32 Tops = 0, Open = 0;
			for (int32 c = 0; c < Layer; ++c)
			{
				for (int32 z = After.Size.Z - 1; z >= BaseCell; --z)
				{
					if (Born.Mat[c + z * Layer] == 0) { continue; }
					++Tops;
					Open += Left.Mat[c + z * Layer] == 0;
					break;
				}
			}
			Out.RoofPerMille = Tops > 0 ? (int32)((int64)Open * 1000 / Tops) : 0;
			Out.MissingPerMille = Was > 0 ? (int32)((Was - Now) * 1000 / Was) : 0;
			FCollapseSupport S;
			Impl.BuildSupport(Left, Rules, S);
			Out.MarginPerMille = S.MarginPerMille;
		}
		if (N == 0) { return; }
		const int32 OneUp = After.Size.X * After.Size.Y;
		for (int32 i = OneUp; i < Falls.Num() && !Out.bHeld; ++i) { Out.bHeld = Falls[i] && !Falls[i - OneUp] && After.Mat[i - OneUp] != 0; }
		Impl.SplitPieces(After, Falls, Cuts, Rules, Out.Pieces);
		for (FCollapsePiece& P : Out.Pieces) { ClpShape(After, P); }
		ClpFalling(After, Falls, World, T, Flags, Ground, Falling);
		Out.Fallen = Falling.CountSolid();
	}

	/** Qui serait dessous ? Douze points sur douze par etage, la ou l'on peut se tenir debout. */
	void ClpUnder(const FCollapseWorld& World, const IVoxelCollapse& Impl, FCollapsePart& Out)
	{
		// Il craque parfois avant de ceder : tire du numero de la ligne, donc pareil partout.
		uint32 H = HashCombineFast((uint32)Out.Ticket.ToSeq * 2654435761u, (uint32)Out.Ticket.Part * 40503u);
		H ^= H >> 15;
		Out.WarnSeconds = Out.Ticket.Part != 0 && Out.bHeld && H % 1000 < 400 ? 2 + (int32)((H >> 12) % 5) : 0;
		const FBuildingDesc* B = Out.Ticket.Part != 0 ? ClpBuilding(World, Out.Ticket.Part) : nullptr;
		if (!B || !Out.Patch.IsValid()) { return; }
		const auto Frame = BuildingFrame(*B);
		Out.Floors = FMath::Clamp(B->Floors, 1, 4);
		for (int32 F = 0; F < Out.Floors; ++F)
		{
			const int32 Z = B->BaseZ + F * B->FloorHeightVox + 2;
			int32 Points = 0, Under = 0;
			int64 Depth = 0;
			for (int32 k = 0; k < 144; ++k)
			{
				const FIntPoint P = Frame.PlanToWorld(B->MinXY.X + (2 * (k % 12) + 1) * B->SizeXY.X / 24, B->MinXY.Y + (2 * (k / 12) + 1) * B->SizeXY.Y / 24);
				uint8 M = 0;
				if (World.Plan->MaterialAt(FIntVector(P.X, P.Y, Z + 8), 0, M) && M != 0) { continue; }     // un mur, une cheminee
				++Points;
				int32 Over = Impl.BuriedDepth(*Out.Patch, FIntVector(P.X, P.Y, Z)) * World.VoxelCm;
				if (F > 0 && Out.Patch->Find(P.X, P.Y, Z - 3, M) && M == 0)
				{
					// Le plancher est parti : il tombe avec, au milieu du tas.
					Over = FMath::Max(Over, Impl.BuriedDepth(*Out.Patch, FIntVector(P.X, P.Y, B->BaseZ + 2)) * World.VoxelCm / 2);
				}
				if (Over >= 50) { ++Under; Depth += Over; }
			}
			Out.UnderPerMille[F] = Points > 0 ? Under * 1000 / Points : 0;
			Out.DepthCm[F] = Under > 0 ? (int32)(Depth / Under) : 0;
		}
	}

	/** Seconde moitie : ou vont les gravats ? Dans l'ordre fixe, chacun voit les precedents. */
	void ClpDeposit(const FCollapseWorld& World, const TArray<const FVoxelPatch*>& Earlier, const FCollapseRules& Rules, const IVoxelCollapse& Impl, FCollapsePart& Out, const FVoxelPatch& Falling)
	{
		if (Falling.IsEmpty()) { return; }
		FCollapseFloor Floor;
		ClpFloor(Falling, World, Out.Ticket, Earlier, Floor);
		for (FCollapsePiece& P : Out.Pieces)
		{
			int32 Top = MIN_int32;
			for (int32 Y = P.Min.Y; Y <= P.Max.Y; Y += 5)
			{
				for (int32 X = P.Min.X; X <= P.Max.X; X += 5)
				{
					const int32 FX = X - Floor.Min.X, FY = Y - Floor.Min.Y;
					if (FX >= 0 && FY >= 0 && FX < Floor.Size.X && FY < Floor.Size.Y) { const int32 V = Floor.Top[Floor.At(FX, FY)]; if (V <= P.Min.Z) { Top = FMath::Max(Top, V); } }
				}
			}
			P.DropVox = Top == MIN_int32 ? 0 : P.Min.Z - Top;
			P.Cells.Empty();
		}
		TSharedPtr<FVoxelPatch, ESPMode::ThreadSafe> Patch = MakeShared<FVoxelPatch, ESPMode::ThreadSafe>();
		Out.Lost = Impl.PlaceRubble(Falling, Rules, Floor, *Patch);
		Out.Patch = Patch;
		ClpUnder(World, Impl, Out);
	}
}

void VoxelCollapse::ResolvePart(const FCollapseWorld& World, const FCollapseTicket& Ticket, const TArray<FCollapsePart>& Earlier, const FCollapseRules& Rules, const IVoxelCollapse& Impl, FCollapsePart& Out)
{
	const double T0 = FPlatformTime::Seconds();
	TArray<const FVoxelPatch*> Ground, All;
	for (const FCollapsePart& P : Earlier)
	{
		if (!P.Patch.IsValid()) { continue; }
		All.Add(P.Patch.Get());
		if (P.Ticket.Part == 0) { Ground.Add(P.Patch.Get()); }
	}
	FVoxelPatch Falling;
	ClpDecide(World, Ticket, Ground, Rules, Impl, Out, Falling);
	ClpDeposit(World, All, Rules, Impl, Out, Falling);
	Out.Ms = (FPlatformTime::Seconds() - T0) * 1000.0;
}

void VoxelCollapse::ResolveYield(const FCollapseWorld& World, int32 BuildingId, int32 AtSeq, int32 WeakPerMille, const FCollapseRules& Rules, const IVoxelCollapse& Impl, FCollapsePart& Out)
{
	FCollapseTicket T;
	T.FromSeq = T.ToSeq = AtSeq;
	T.Part = BuildingId;
	T.WeakPerMille = WeakPerMille;
	ResolvePart(World, T, TArray<FCollapsePart>(), Rules, Impl, Out);
}

void VoxelCollapse::ResolveAll(const FCollapseWorld& World, int32 FromSeq, int32 ToSeq, const FCollapseRules& Rules, const IVoxelCollapse& Impl, TArray<FCollapsePart>& Out)
{
	Out.Reset();
	if (!Rules.bEnabled) { return; }
	FCollapseTicket T;
	T.FromSeq = FromSeq;
	T.ToSeq = ToSeq;
	FCollapsePart Soil;
	ResolvePart(World, T, Out, Rules, Impl, Soil);
	const TSharedPtr<const FVoxelPatch, ESPMode::ThreadSafe> SoilPatch = Soil.Patch;
	if (SoilPatch.IsValid()) { Out.Add(MoveTemp(Soil)); }

	TArray<FHole> Holes;
	HolesOf(World, T, Holes);
	TArray<int32> Ids;
	BuildingsTouched(World, Holes, SoilPatch.Get(), Ids);
	TArray<const FVoxelPatch*> Ground;
	if (SoilPatch.IsValid()) { Ground.Add(SoilPatch.Get()); }

	// Par paquets de quatre : une grande grille prend une cinquantaine de megaoctets.
	constexpr int32 Batch = 4;
	TArray<TSharedPtr<const FVoxelPatch, ESPMode::ThreadSafe>> Done;
	if (SoilPatch.IsValid()) { Done.Add(SoilPatch); }
	for (int32 First = 0; First < Ids.Num(); First += Batch)
	{
		const int32 N = FMath::Min(Batch, Ids.Num() - First);
		TArray<FCollapsePart> Parts;
		TArray<FVoxelPatch> Falling;
		Parts.SetNum(N);
		Falling.SetNum(N);
		ParallelFor(TEXT("Voxel.Collapse.Decide"), N, 1, [&](int32 i)
		{
			const double T0 = FPlatformTime::Seconds();
			FCollapseTicket Mine = T;
			Mine.Part = Ids[First + i];
			ClpDecide(World, Mine, Ground, Rules, Impl, Parts[i], Falling[i]);
			Parts[i].Ms = (FPlatformTime::Seconds() - T0) * 1000.0;
		});
		for (int32 i = 0; i < N; ++i)
		{
			const double T0 = FPlatformTime::Seconds();
			TArray<const FVoxelPatch*> All;
			for (const TSharedPtr<const FVoxelPatch, ESPMode::ThreadSafe>& P : Done) { All.Add(P.Get()); }
			ClpDeposit(World, All, Rules, Impl, Parts[i], Falling[i]);
			if (Parts[i].Patch.IsValid()) { Done.Add(Parts[i].Patch); }
			Parts[i].Ms += (FPlatformTime::Seconds() - T0) * 1000.0;
			Out.Add(MoveTemp(Parts[i]));
		}
	}
}

int32 VoxelCollapse::CheckBuilding(const FCollapseWorld& World, int32 BuildingId, const FCollapseRules& Rules, const IVoxelCollapse& Impl, FCollapsePart& Out)
{
	const FBuildingDesc* B = ClpBuilding(World, BuildingId);
	if (!B) { return 0; }
	FIntVector Min, Max;
	ClpBuildingBox(*B, Min, Max);
	FCollapseGrid G;
	ClpFit(G, Min, Max, 1, World.VoxelCm, Rules.MaxCells);
	static const TArray<const FVoxelPatch*> Nothing;
	ClpFill(G, World, FCollapseTicket(), ReadPlan | Thin, Nothing);
	FCollapseSupport S;
	Impl.BuildSupport(G, Rules, S);
	Out.Cells = (int32)G.Num();
	Out.CellVox = G.CellVox;
	Out.MarginPerMille = S.MarginPerMille;
	if (S.Fallen > 0)
	{
		FCollapseSupport Loose;
		Impl.BuildSupport(G, ClpEndless(Rules), Loose);
		Out.Loose = Loose.Fallen;
		for (int32 i = 0; i < S.Falls.Num(); ++i) { if (S.Falls[i] && Loose.Falls[i]) { S.Falls[i] = 0; --S.Fallen; } }
		if (S.Fallen > 0) { Impl.SplitPieces(G, S.Falls, TArray<int32>(), Rules, Out.Pieces); }
	}
	Out.Fallen = S.Fallen;
	return S.Fallen;
}

int32 VoxelCollapse::CheckRelief(const FCollapseWorld& World, const FIntVector& Min, const FIntVector& SizeCells, int32 CellVox, const FCollapseRules& Rules, const IVoxelCollapse& Impl, int32& OutMargin, int32& OutLoose)
{
	FCollapseGrid G;
	G.Init(Min, SizeCells, CellVox, World.VoxelCm);
	static const TArray<const FVoxelPatch*> Nothing;
	ClpFill(G, World, FCollapseTicket(), 0, Nothing);
	FCollapseSupport S;
	Impl.BuildSupport(G, Rules, S);
	OutMargin = S.MarginPerMille;
	OutLoose = 0;
	if (S.Fallen > 0)
	{
		FCollapseSupport Loose;
		Impl.BuildSupport(G, ClpEndless(Rules), Loose);
		OutLoose = Loose.Fallen;
	}
	return S.Fallen - OutLoose;
}
