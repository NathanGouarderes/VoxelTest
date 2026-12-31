#include "Collapse/CollapseReference.h"

namespace
{
	int32 ColRoot(TArray<int32>& Parent, int32 I)
	{
		while (Parent[I] != I) { Parent[I] = Parent[Parent[I]]; I = Parent[I]; }
		return I;
	}
}

// Du haut vers le bas. A la tranche Z, chaque groupe de cellules reliees situees en Z ou plus haut est un bloc.
// Son appui = ses cellules de la tranche Z qui ont du plein dessous, chacune avec la resistance de sa matiere. Appui nul : detache. Appui trop faible : il cede.
void FCollapseReference::BuildSupport(const FCollapseGrid& G, const FCollapseRules& Rules, FCollapseSupport& Out) const
{
	const int32 N = (int32)G.Num(), SX = G.Size.X, SY = G.Size.Y, SZ = G.Size.Z, Layer = SX * SY;
	Out.Falls.Reset();
	Out.Falls.SetNumZeroed(N);
	Out.Fallen = 0;
	Out.MarginPerMille = MAX_int32;
	if (N == 0) { return; }

	TArray<int32> Parent, Count;            // Count : au representant, nombre de cellules du bloc
	TArray<uint8> State;                    // au representant : 1 = tenu par le bord, 2 = a cede
	Parent.SetNumUninitialized(N);
	Count.SetNumUninitialized(N);
	State.SetNumZeroed(N);
	TArray<int64> Hold;                     // appui de la tranche, range par numero de groupe local
	TArray<int32> Roots;                    // representants vus dans la tranche
	TMap<int32, int32> Slot;

	int32 Resist[256];
	for (int32 i = 0; i < 256; ++i) { Resist[i] = Rules.ResistanceM((uint8)i); }
	const int64 CellCm = (int64)G.CellVox * G.VoxelCm;
	const bool bClosed = G.Closed.Num() == Layer;

	auto Join = [&](int32 A, int32 B)
	{
		A = ColRoot(Parent, A);
		B = ColRoot(Parent, B);
		if (A == B) { return; }
		if (Count[A] < Count[B]) { Swap(A, B); }
		Parent[B] = A;
		Count[A] += Count[B];
		State[A] |= State[B];
	};

	for (int32 Z = SZ - 1; Z >= 0; --Z)
	{
		const int32 Base = Z * Layer;
		for (int32 Y = 0; Y < SY; ++Y)
		{
			for (int32 X = 0; X < SX; ++X)
			{
				const int32 C = X + Y * SX, I = Base + C;
				if (G.Mat[I] == 0) { continue; }
				Parent[I] = I;
				Count[I] = 1;
				const bool bEdge = X == 0 || Y == 0 || X == SX - 1 || Y == SY - 1 || Z == 0 || Z == SZ - 1 || (bClosed && G.Closed[C]);
				State[I] = bEdge ? 1 : 0;
				if (X > 0 && G.Mat[I - 1] != 0) { Join(I, I - 1); }
				if (Y > 0 && G.Mat[I - SX] != 0) { Join(I, I - SX); }
				if (Z < SZ - 1 && G.Mat[I + Layer] != 0)
				{
					const int32 Up = ColRoot(Parent, I + Layer);
					if (State[Up] != 2) { Join(I, Up); }        // ce qui a deja cede ne pese plus
				}
			}
		}
		if (Z == 0) { break; }

		Roots.Reset();
		Hold.Reset();
		Slot.Reset();
		int32 LastRoot = INDEX_NONE, LastSlot = 0;
		for (int32 C = 0; C < Layer; ++C)
		{
			const int32 I = Base + C;
			if (G.Mat[I] == 0) { continue; }
			const int32 R = ColRoot(Parent, I);
			if (State[R] == 1) { continue; }
			if (R != LastRoot)
			{
				if (const int32* S = Slot.Find(R)) { LastSlot = *S; }
				else { LastSlot = Roots.Add(R); Hold.Add(0); Slot.Add(R, LastSlot); }
				LastRoot = R;
			}
			const uint8 Below = G.Mat[I - Layer];
			if (Below != 0) { Hold[LastSlot] += Resist[G.Mat[I]]; }      // la matiere de la tranche ; celle du dessous aura son tour
		}
		for (int32 S = 0; S < Roots.Num(); ++S)
		{
			// Section x Resistance >= Volume  <=>  appui x 100 >= cellules x cote en cm
			const int64 Have = Hold[S] * 100, Need = (int64)Count[Roots[S]] * CellCm;
			if (Have < Need) { State[Roots[S]] = 2; }
			else { Out.MarginPerMille = (int32)FMath::Min<int64>(Out.MarginPerMille, Have * 1000 / Need); }
		}
	}
	for (int32 I = 0; I < N; ++I)
	{
		if (G.Mat[I] != 0 && State[ColRoot(Parent, I)] == 2) { Out.Falls[I] = 1; ++Out.Fallen; }
	}
}

int32 FCollapseReference::FindFalling(const FCollapseGrid& Before, const FCollapseGrid& After, const FCollapseRules& Rules, TArray<uint8>& OutFalls) const
{
	FCollapseSupport Now;
	BuildSupport(After, Rules, Now);
	OutFalls = MoveTemp(Now.Falls);
	if (Now.Fallen == 0) { return 0; }                  // le cas courant : une seule passe
	FCollapseSupport Then;
	BuildSupport(Before, Rules, Then);
	int32 N = 0;
	for (int32 I = 0; I < OutFalls.Num(); ++I)
	{
		if (OutFalls[I] && Then.Falls[I]) { OutFalls[I] = 0; }     // flottait deja : ce trou n'y est pour rien
		N += OutFalls[I];
	}
	return N;
}

void FCollapseReference::SplitPieces(const FCollapseGrid& G, const TArray<uint8>& Falls, const TArray<int32>& CutsZ, const FCollapseRules& Rules, TArray<FCollapsePiece>& Out) const
{
	Out.Reset();
	const int32 N = (int32)G.Num(), SX = G.Size.X, Layer = G.Size.X * G.Size.Y;
	const int32 CellVolume = G.CellVox * G.CellVox * G.CellVox;
	auto FloorOf = [&](int32 I)
	{
		const int32 Z = G.MinVoxel.Z + (I / Layer) * G.CellVox;
		int32 F = 0;
		for (const int32 Cut : CutsZ) { F += Z >= Cut ? 1 : 0; }
		return F;
	};
	auto PosOf = [&](int32 I) { return FIntVector(I % SX, (I / SX) % G.Size.Y, I / Layer); };

	// 1) Groupes relies, coupes aux etages.
	TArray<uint8> Seen;
	Seen.SetNumZeroed(N);
	TArray<TArray<int32>> Groups;
	TArray<int32> Stack;
	for (int32 I = 0; I < N; ++I)
	{
		if (!Falls[I] || Seen[I]) { continue; }
		TArray<int32>& Cells = Groups.AddDefaulted_GetRef();
		const int32 F = FloorOf(I);
		Stack.Reset();
		Stack.Add(I);
		Seen[I] = 1;
		while (Stack.Num() > 0)
		{
			const int32 C = Stack.Pop(EAllowShrinking::No);
			Cells.Add(C);
			const FIntVector P = PosOf(C);
			const int32 Next[6] = { P.X > 0 ? C - 1 : -1, P.X < SX - 1 ? C + 1 : -1, P.Y > 0 ? C - SX : -1,
				P.Y < G.Size.Y - 1 ? C + SX : -1, P.Z > 0 ? C - Layer : -1, P.Z < G.Size.Z - 1 ? C + Layer : -1 };
			for (const int32 M : Next)
			{
				if (M >= 0 && Falls[M] && !Seen[M] && FloorOf(M) == F) { Seen[M] = 1; Stack.Add(M); }
			}
		}
		Cells.Sort();
	}
	auto Order = [](const TArray<int32>& A, const TArray<int32>& B) { return A.Num() != B.Num() ? A.Num() > B.Num() : A[0] < B[0]; };
	Groups.Sort(Order);

	// 2) Trop gros : coupe en deux sur le grand axe, la ou il y a le moins de matiere (une ouverture).
	for (int32 i = 0; i < Groups.Num() && Groups.Num() < Rules.MaxPiecesPerPart; )
	{
		if ((int64)Groups[i].Num() * CellVolume <= Rules.SplitPieceVox) { ++i; continue; }
		FIntVector Lo(MAX_int32, MAX_int32, MAX_int32), Hi(MIN_int32, MIN_int32, MIN_int32);
		for (const int32 C : Groups[i])
		{
			const FIntVector P = PosOf(C);
			for (int32 A = 0; A < 3; ++A) { Lo[A] = FMath::Min(Lo[A], P[A]); Hi[A] = FMath::Max(Hi[A], P[A]); }
		}
		int32 Axis = 0;
		for (int32 A = 1; A < 3; ++A) { if (Hi[A] - Lo[A] > Hi[Axis] - Lo[Axis]) { Axis = A; } }
		const int32 Len = Hi[Axis] - Lo[Axis] + 1;
		if (Len < 2) { ++i; continue; }
		TArray<int32> Slice;
		Slice.SetNumZeroed(Len);
		for (const int32 C : Groups[i]) { ++Slice[PosOf(C)[Axis] - Lo[Axis]]; }
		int32 Best = FMath::Max(1, Len / 2);
		for (int32 K = FMath::Max(1, Len / 4); K <= Len * 3 / 4 && K < Len; ++K)
		{
			if (Slice[K] < Slice[Best] || (Slice[K] == Slice[Best] && FMath::Abs(K - Len / 2) < FMath::Abs(Best - Len / 2))) { Best = K; }
		}
		TArray<int32> A, B;
		for (const int32 C : Groups[i]) { (PosOf(C)[Axis] - Lo[Axis] < Best ? A : B).Add(C); }
		if (A.Num() == 0 || B.Num() == 0) { ++i; continue; }
		Groups[i] = MoveTemp(A);
		Groups.Add(MoveTemp(B));
		Groups.Sort(Order);
		i = 0;
	}

	// 3) Trop de miettes : chacune rejoint le gros morceau le plus proche.
	auto Mid = [&](const TArray<int32>& Cells)
	{
		int64 S[3] = { 0, 0, 0 };
		for (const int32 C : Cells) { const FIntVector P = PosOf(C); S[0] += P.X; S[1] += P.Y; S[2] += P.Z; }
		return FIntVector((int32)(S[0] / Cells.Num()), (int32)(S[1] / Cells.Num()), (int32)(S[2] / Cells.Num()));
	};
	const int32 Keep = FMath::Min(Groups.Num(), FMath::Max(1, Rules.MaxPiecesPerPart));
	TArray<FIntVector> Mids;
	for (int32 i = 0; i < Keep; ++i) { Mids.Add(Mid(Groups[i])); }
	for (int32 i = Keep; i < Groups.Num(); ++i)
	{
		const FIntVector P = PosOf(Groups[i][0]);
		int32 Best = 0;
		int64 BestD = MAX_int64;
		for (int32 k = 0; k < Keep; ++k)
		{
			const FIntVector D = P - Mids[k];
			const int64 L = (int64)D.X * D.X + (int64)D.Y * D.Y + (int64)D.Z * D.Z;
			if (L < BestD) { BestD = L; Best = k; }
		}
		Groups[Best].Append(Groups[i]);
	}
	for (int32 i = 0; i < Keep; ++i)
	{
		FCollapsePiece& P = Out.AddDefaulted_GetRef();
		int32 ByMat[256] = {};
		FIntVector Lo(MAX_int32, MAX_int32, MAX_int32), Hi(MIN_int32, MIN_int32, MIN_int32);
		for (const int32 C : Groups[i])
		{
			const FIntVector Q = PosOf(C);
			for (int32 A = 0; A < 3; ++A) { Lo[A] = FMath::Min(Lo[A], Q[A]); Hi[A] = FMath::Max(Hi[A], Q[A]); }
			++ByMat[G.Mat[C]];
		}
		for (int32 m = 1; m < 256; ++m) { if (ByMat[m] > ByMat[P.Material]) { P.Material = (uint8)m; } }
		P.Min = G.MinVoxel + Lo * G.CellVox;
		P.Max = G.MinVoxel + Hi * G.CellVox + FIntVector(G.CellVox - 1);
		P.Voxels = Groups[i].Num() * CellVolume;
		P.Cells = MoveTemp(Groups[i]);
	}
}

// Chute droite dans chaque colonne, puis etalement sur des cases de 5 x 5 colonnes (50 cm) : tant qu'une case depasse
// sa voisine la plus basse de plus de la pente permise, elle lui donne la moitie de l'exces. Ordre fixe, entiers.
int32 FCollapseReference::PlaceRubble(const FVoxelPatch& Falling, const FCollapseRules& Rules, FCollapseFloor& Floor, FVoxelPatch& Out) const
{
	constexpr int32 S = 5;
	const uint8 Kinds[3] = { 3, 2, 7 };                 // du bas vers le haut : terre, pierre, bois
	const int32 W = Floor.Size.X, H = Floor.Size.Y;
	const int32 CW = (W + S - 1) / S, CH = (H + S - 1) / S;
	struct FCase { int32 Have[3] = { 0, 0, 0 }; int64 Base = 0; int64 Room = 0; int32 Cols = 0; int32 Sum() const { return Have[0] + Have[1] + Have[2]; } };
	TArray<FCase> Cases;
	Cases.SetNum(CW * CH);
	auto Open = [&](int32 C) { return Floor.Top[C] != MIN_int32 && Floor.Ceil[C] > Floor.Top[C]; };
	for (int32 Y = 0; Y < H; ++Y)
	{
		for (int32 X = 0; X < W; ++X)
		{
			const int32 C = Floor.At(X, Y);
			if (!Open(C)) { continue; }
			FCase& K = Cases[X / S + (Y / S) * CW];
			++K.Cols;
			K.Base += Floor.Top[C];
			K.Room += FMath::Min<int64>((int64)Floor.Ceil[C] - Floor.Top[C], 100000);
		}
	}
	int32 Lost = 0;
	for (int32 Y = Falling.Min.Y; Y <= Falling.Max.Y; ++Y)
	{
		for (int32 X = Falling.Min.X; X <= Falling.Max.X; ++X)
		{
			const int32 C = (X - Falling.Min.X) + (Y - Falling.Min.Y) * Falling.Width();
			for (int32 i = Falling.First[C]; i < Falling.First[C + 1]; ++i)
			{
				const FVoxelRun& R = Falling.Runs[i];
				if (R.Material == 0) { continue; }
				const int32 FX = X - Floor.Min.X, FY = Y - Floor.Min.Y;
				if (FX < 0 || FY < 0 || FX >= W || FY >= H) { Lost += R.Count; continue; }
				const uint8 Kind = FCollapseRules::RubbleOf(R.Material);
				Cases[FX / S + (FY / S) * CW].Have[Kind == 3 ? 0 : (Kind == 2 ? 1 : 2)] += R.Count;
			}
		}
	}

	// Hauteur moyenne d'une case, en milliemes de voxel. Une case fermee est infiniment haute.
	auto Height = [&](const FCase& K) { return K.Cols == 0 ? MAX_int64 / 4 : (K.Base + K.Sum()) * 1000 / K.Cols; };
	const int64 Slope = (int64)S * 1000 * Rules.SlopeNum / FMath::Max(1, Rules.SlopeDen);
	auto Give = [](FCase& From, FCase& To, int32 Amount)
	{
		while (Amount > 0)
		{
			int32 k = 0;
			for (int32 j = 1; j < 3; ++j) { if (From.Have[j] > From.Have[k]) { k = j; } }
			const int32 M = FMath::Min(Amount, FMath::Max(1, From.Have[k] / 2));
			if (From.Have[k] == 0) { break; }
			From.Have[k] -= M;
			To.Have[k] += M;
			Amount -= M;
		}
	};
	for (int32 Pass = 0; Pass < 4096; ++Pass)
	{
		bool bMoved = false;
		for (int32 Y = 0; Y < CH; ++Y)
		{
			for (int32 X = 0; X < CW; ++X)
			{
				FCase& K = Cases[X + Y * CW];
				const int32 Sum = K.Sum();
				if (Sum == 0) { continue; }
				const int32 Around[4] = { X > 0 ? X - 1 + Y * CW : -1, X < CW - 1 ? X + 1 + Y * CW : -1, Y > 0 ? X + (Y - 1) * CW : -1, Y < CH - 1 ? X + (Y + 1) * CW : -1 };
				int32 Low = INDEX_NONE;
				for (const int32 A : Around)
				{
					if (A < 0 || Cases[A].Cols == 0 || Cases[A].Sum() >= Cases[A].Room) { continue; }
					if (Low == INDEX_NONE || Height(Cases[A]) < Height(Cases[Low])) { Low = A; }
				}
				if (Low == INDEX_NONE) { continue; }
				FCase& T = Cases[Low];
				const int64 Free = T.Room - T.Sum();
				int64 Move = 0;
				if (K.Cols == 0 || Sum > K.Room) { Move = K.Cols == 0 ? Sum : Sum - K.Room; }      // rien ne tient ici : tout sort
				else
				{
					const int64 Over = Height(K) - Height(T) - Slope;
					if (Over > 0) { Move = Over * K.Cols * T.Cols / ((K.Cols + T.Cols) * 1000); }
				}
				Move = FMath::Min3<int64>(Move, Free, Sum);
				if (Move <= 0) { continue; }
				Give(K, T, (int32)Move);
				bMoved = true;
			}
		}
		if (!bMoved) { break; }
	}

	// Pose : dans une case, la colonne la plus basse d'abord.
	TArray<int32> Add;
	Add.SetNumZeroed(W * H);
	TArray<TPair<int32, FVoxelRun>> Rubble;             // (colonne de Floor, suite)
	for (int32 K = 0; K < Cases.Num(); ++K)
	{
		FCase& Case = Cases[K];
		int32 Left = Case.Sum();
		if (Left == 0) { continue; }
		TArray<int32, TInlineAllocator<S * S>> Cols;
		for (int32 Y = (K / CW) * S; Y < FMath::Min(H, (K / CW) * S + S); ++Y)
		{
			for (int32 X = (K % CW) * S; X < FMath::Min(W, (K % CW) * S + S); ++X) { if (Open(Floor.At(X, Y))) { Cols.Add(Floor.At(X, Y)); } }
		}
		while (Left > 0)
		{
			int32 Low = MAX_int32, Next = MAX_int32, NumLow = 0;
			for (const int32 C : Cols)
			{
				const int32 T = Floor.Top[C] + Add[C];
				if (T >= Floor.Ceil[C]) { continue; }
				if (T < Low) { Next = Low; Low = T; NumLow = 1; }
				else if (T == Low) { ++NumLow; }
				else { Next = FMath::Min(Next, T); }
				Next = FMath::Min(Next, Floor.Ceil[C]);
			}
			if (NumLow == 0) { Lost += Left; break; }
			const int32 Rise = FMath::Max(1, FMath::Min(Next - Low, Left / NumLow));
			for (const int32 C : Cols)
			{
				const int32 T = Floor.Top[C] + Add[C];
				if (T != Low || T >= Floor.Ceil[C] || Left == 0) { continue; }
				const int32 M = FMath::Min3(Rise, Left, Floor.Ceil[C] - T);
				Add[C] += M;
				Left -= M;
			}
		}
		// Matieres : tranche par tranche, du bas vers le haut.
		int32 Lo = MAX_int32, Hi = MIN_int32, Kind = 0;
		for (const int32 C : Cols) { if (Add[C] > 0) { Lo = FMath::Min(Lo, Floor.Top[C]); Hi = FMath::Max(Hi, Floor.Top[C] + Add[C]); } }
		TMap<int32, int32> LastRun;
		for (int32 Z = Lo; Z < Hi; ++Z)
		{
			for (const int32 C : Cols)
			{
				if (Z < Floor.Top[C] || Z >= Floor.Top[C] + Add[C]) { continue; }
				while (Kind < 2 && Case.Have[Kind] == 0) { ++Kind; }
				--Case.Have[Kind];
				int32* L = LastRun.Find(C);
				if (L && Rubble[*L].Value.Material == Kinds[Kind] && Rubble[*L].Value.Z + Rubble[*L].Value.Count == Z) { ++Rubble[*L].Value.Count; continue; }
				FVoxelRun R;
				R.Z = Z;
				R.Count = 1;
				R.Material = Kinds[Kind];
				LastRun.Add(C, Rubble.Emplace(C, R));
			}
		}
	}

	// Resultat : l'air laisse par la chute, puis les gravats (qui l'emportent).
	TMap<int32, TArray<FVoxelRun>> Columns;
	for (int32 Y = Falling.Min.Y; Y <= Falling.Max.Y; ++Y)
	{
		for (int32 X = Falling.Min.X; X <= Falling.Max.X; ++X)
		{
			const int32 FX = X - Floor.Min.X, FY = Y - Floor.Min.Y;
			if (FX < 0 || FY < 0 || FX >= W || FY >= H) { continue; }
			const int32 C = (X - Falling.Min.X) + (Y - Falling.Min.Y) * Falling.Width();
			for (int32 i = Falling.First[C]; i < Falling.First[C + 1]; ++i)
			{
				FVoxelRun R = Falling.Runs[i];
				if (R.Material == 0) { continue; }
				R.Material = 0;
				Columns.FindOrAdd(Floor.At(FX, FY)).Add(R);
			}
		}
	}
	for (const TPair<int32, FVoxelRun>& P : Rubble) { Columns.FindOrAdd(P.Key).Add(P.Value); }
	TArray<int32> Keys;
	Columns.GetKeys(Keys);
	Keys.Sort();
	FIntVector Lo(MAX_int32, MAX_int32, MAX_int32), Hi(MIN_int32, MIN_int32, MIN_int32);
	TArray<TPair<int32, FVoxelRun>> Flat;
	for (const int32 C : Keys)
	{
		// Les gravats forment un seul tas continu [T, T + n[ : l'air est rogne autour.
		const int32 T = Floor.Top[C], E = T + Add[C];
		TArray<FVoxelRun> Line;
		for (const FVoxelRun& R : Columns[C])
		{
			if (R.Material != 0 || Add[C] == 0) { Line.Add(R); continue; }
			FVoxelRun Low = R, High = R;
			Low.Count = FMath::Min(R.Z + R.Count, T) - R.Z;
			High.Z = FMath::Max(R.Z, E);
			High.Count = R.Z + R.Count - High.Z;
			if (Low.Count > 0) { Line.Add(Low); }
			if (High.Count > 0) { Line.Add(High); }
		}
		Line.Sort([](const FVoxelRun& A, const FVoxelRun& B) { return A.Z < B.Z; });
		const int32 X = Floor.Min.X + C % W, Y = Floor.Min.Y + C / W;
		for (const FVoxelRun& R : Line)
		{
			if (Flat.Num() > 0 && Flat.Last().Key == C && Flat.Last().Value.Material == R.Material && Flat.Last().Value.Z + Flat.Last().Value.Count == R.Z)
			{
				Flat.Last().Value.Count += R.Count;
			}
			else { Flat.Emplace(C, R); }
			Lo = FIntVector(FMath::Min(Lo.X, X), FMath::Min(Lo.Y, Y), FMath::Min(Lo.Z, R.Z));
			Hi = FIntVector(FMath::Max(Hi.X, X), FMath::Max(Hi.Y, Y), FMath::Max(Hi.Z, R.Z + R.Count - 1));
		}
		Floor.Top[C] += Add[C];
	}
	Out = FVoxelPatch();
	if (Flat.Num() == 0) { return Lost; }
	for (TPair<int32, FVoxelRun>& P : Flat) { P.Key = (Floor.Min.X + P.Key % W - Lo.X) + (Floor.Min.Y + P.Key / W - Lo.Y) * (Hi.X - Lo.X + 1); }
	Out.Build(Lo, Hi, Flat);
	return Lost;
}

int32 FCollapseReference::BuriedDepth(const FVoxelPatch& Patch, const FIntVector& Feet) const
{
	if (Patch.First.Num() == 0 || Feet.X < Patch.Min.X || Feet.Y < Patch.Min.Y || Feet.X > Patch.Max.X || Feet.Y > Patch.Max.Y) { return 0; }
	const int32 C = (Feet.X - Patch.Min.X) + (Feet.Y - Patch.Min.Y) * Patch.Width();
	// Un tas pose plus haut que sa tete est sur un plancher qui a tenu : il ne le recouvre pas.
	int32 Depth = 0, Reach = Feet.Z + VoxelCollapse::PersonVox;
	for (int32 i = Patch.First[C]; i < Patch.First[C + 1]; ++i)
	{
		const FVoxelRun& R = Patch.Runs[i];
		if (R.Material == 0 || R.Z > Reach) { continue; }
		Depth += FMath::Max(0, R.Z + R.Count - FMath::Max(R.Z, Feet.Z));
		Reach = FMath::Max(Reach, R.Z + R.Count);
	}
	return Depth;
}
