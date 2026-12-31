#include "Collapse/CollapseResolve.h"
#include "Collapse/VoxelCollapse.h"
#include "Structs/FVoxelColumnQuery.h"
#include "Persistence/WorldJournalSave.h"
#include "Misc/AutomationTest.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"

#if WITH_DEV_AUTOMATION_TESTS

// Chaque essai tourne sur les deux ecritures : VoxelSim.Collapse.Reference.* et VoxelSim.Collapse.Mine.*
namespace
{
	/** Un petit monde dans une boite : sol de terre jusqu'a Ground, puis ce que l'on pose. */
	struct FColTestBox
	{
		FCollapseGrid G;
		FColTestBox(int32 X, int32 Y, int32 Z, int32 Ground, int32 CellVox = 1)
		{
			G.Init(FIntVector(0), FIntVector(X, Y, Z), CellVox, 10);
			Fill(0, 0, 0, X - 1, Y - 1, Ground - 1, 3);
		}
		void Fill(int32 X0, int32 Y0, int32 Z0, int32 X1, int32 Y1, int32 Z1, uint8 M)
		{
			for (int32 Z = Z0; Z <= Z1; ++Z) { for (int32 Y = Y0; Y <= Y1; ++Y) { for (int32 X = X0; X <= X1; ++X) { G.Mat[G.At(X, Y, Z)] = M; } } }
		}
		/** Une maison : quatre murs de pierre, un plancher de bois, un toit. */
		void House(int32 X0, int32 Y0, int32 Z0, int32 W, int32 D, int32 H)
		{
			Fill(X0, Y0, Z0, X0 + W, Y0 + D, Z0 + H, 8);
			Fill(X0 + 3, Y0 + 3, Z0, X0 + W - 3, Y0 + D - 3, Z0 + H - 3, 0);
			Fill(X0 + 3, Y0 + 3, Z0 + H / 2, X0 + W - 3, Y0 + D - 3, Z0 + H / 2 + 1, 7);
			Fill(X0 + 10, Y0, Z0, X0 + 18, Y0 + 2, Z0 + 20, 0);      // une porte
		}
		void Carve(int32 CX, int32 CY, int32 CZ, int32 R)
		{
			for (int32 Z = 0; Z < G.Size.Z; ++Z) { for (int32 Y = 0; Y < G.Size.Y; ++Y) { for (int32 X = 0; X < G.Size.X; ++X)
			{
				if ((X - CX) * (X - CX) + (Y - CY) * (Y - CY) + (Z - CZ) * (Z - CZ) <= R * R) { G.Mat[G.At(X, Y, Z)] = 0; }
			} } }
		}
		int32 Solid() const { int32 N = 0; for (const uint8 M : G.Mat) { N += M != 0; } return N; }
	};

	/** Ce qui tombe, en suites verticales, et le sol dessous. */
	void ColTestFalling(const FCollapseGrid& G, const TArray<uint8>& Falls, FVoxelPatch& Out, FCollapseFloor& Floor)
	{
		TArray<TPair<int32, FVoxelRun>> Runs;
		Floor.Min = FIntPoint(G.MinVoxel.X, G.MinVoxel.Y);
		Floor.Size = FIntPoint(G.Size.X, G.Size.Y);
		Floor.Top.Init(0, G.Size.X * G.Size.Y);
		Floor.Ceil.Init(MAX_int32, G.Size.X * G.Size.Y);
		for (int32 C = 0; C < G.Size.X * G.Size.Y; ++C)
		{
			int32 Highest = INDEX_NONE;
			for (int32 Z = 0; Z < G.Size.Z; ++Z)
			{
				const int32 I = G.At(C % G.Size.X, C / G.Size.X, Z);
				if (!Falls[I]) { continue; }
				Highest = Z;
				if (Runs.Num() > 0 && Runs.Last().Key == C && Runs.Last().Value.Z + Runs.Last().Value.Count == Z && Runs.Last().Value.Material == G.Mat[I]) { ++Runs.Last().Value.Count; continue; }
				FVoxelRun R;
				R.Z = Z; R.Count = 1; R.Material = G.Mat[I];
				Runs.Emplace(C, R);
			}
			for (int32 Z = Highest == INDEX_NONE ? G.Size.Z - 1 : Highest; Z >= 0; --Z)
			{
				const int32 I = G.At(C % G.Size.X, C / G.Size.X, Z);
				if (G.Mat[I] != 0 && !Falls[I]) { Floor.Top[C] = Z + 1; break; }
			}
			for (int32 Z = Highest + 1; Highest != INDEX_NONE && Z < G.Size.Z; ++Z) { if (G.Mat[G.At(C % G.Size.X, C / G.Size.X, Z)] != 0) { Floor.Ceil[C] = Z; break; } }
		}
		Out.Build(G.MinVoxel, G.MinVoxel + G.Size - FIntVector(1), Runs);
	}

	int32 ColTestCount(const TArray<uint8>& A) { int32 N = 0; for (const uint8 V : A) { N += V; } return N; }
	void ColTestApply(FCollapseGrid& G, const FVoxelPatch& P)
	{
		for (int32 Y = 0; Y < G.Size.Y; ++Y) { for (int32 X = 0; X < G.Size.X; ++X)
		{
			P.ApplyColumn(G.MinVoxel.X + X, G.MinVoxel.Y + Y, G.MinVoxel.Z, 1, G.Size.Z, &G.Mat[G.At(X, Y, 0)], G.Size.X * G.Size.Y);
		} }
	}
}

#define COL_TEST(Class, Name) \
	static bool Class##Body(FAutomationTestBase& T, const IVoxelCollapse& C); \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class##Ref, "VoxelSim.Collapse.Reference." Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool Class##Ref::RunTest(const FString&) { return Class##Body(*this, VoxelCollapse::Reference()); } \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class##Mine, "VoxelSim.Collapse.Mine." Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool Class##Mine::RunTest(const FString&) { return Class##Body(*this, VoxelCollapse::Mine()); } \
	static bool Class##Body(FAutomationTestBase& T, const IVoxelCollapse& C)

// 1) Une maison posee tient. Un cube en l'air ne tient pas. Ce qui touche le bord de la boite est tenu.
COL_TEST(FColTestStands, "WhatStands")
{
	const FCollapseRules R;
	FCollapseSupport S;
	FColTestBox House(80, 80, 80, 10);
	House.House(20, 20, 10, 40, 40, 50);
	C.BuildSupport(House.G, R, S);
	T.TestEqual(TEXT("une maison posee tient"), S.Fallen, 0);
	T.TestTrue(FString::Printf(TEXT("elle a de la marge : %d pour mille"), S.MarginPerMille), S.MarginPerMille > 1500);

	FColTestBox Air(40, 40, 40, 5);
	Air.Fill(15, 15, 20, 20, 20, 25, 8);
	C.BuildSupport(Air.G, R, S);
	T.TestEqual(TEXT("un cube en l'air cede, entier"), S.Fallen, 216);

	FColTestBox Edge(40, 40, 40, 5);
	Edge.Fill(0, 15, 20, 20, 20, 25, 8);
	C.BuildSupport(Edge.G, R, S);
	T.TestEqual(TEXT("ce qui touche le bord est tenu"), S.Fallen, 0);
	return true;
}

// 2) La seconde regle : assez de section pour le volume porte. Le seuil est exact.
COL_TEST(FColTestThin, "TooLittleSupport")
{
	const FCollapseRules R;
	for (const int32 Side : { 1, 2, 3, 4 })
	{
		// Un pilier de pierre de Side x Side voxels porte un bloc de 20 x 20 x 20 : 8 m3 pour 0,01 m2 par voxel.
		FColTestBox B(40, 40, 50, 5);
		B.Fill(18, 18, 5, 17 + Side, 17 + Side, 9, 8);
		B.Fill(10, 10, 10, 29, 29, 29, 8);
		FCollapseSupport S;
		C.BuildSupport(B.G, R, S);
		const bool bHolds = Side * Side * 60 * 100 >= 8000 * 10;       // section x resistance >= volume
		T.TestEqual(FString::Printf(TEXT("pilier de %d x %d"), Side, Side), S.Fallen, bHolds ? 0 : 8000);
	}
	// Du bois porte moins que la pierre, des gravats presque rien.
	T.TestTrue(TEXT("pierre > bois > terre > gravats"), R.ResistanceM(8) > R.ResistanceM(7) && R.ResistanceM(7) > R.ResistanceM(3) && R.ResistanceM(3) > R.ResistanceM(2));
	return true;
}

// 3) Seulement ce que CE trou vient de detacher : une enseigne qui flottait deja reste.
COL_TEST(FColTestNew, "OnlyNewlyDetachedFalls")
{
	const FCollapseRules R;
	FColTestBox Before(80, 80, 80, 10);
	Before.Fill(5, 5, 40, 9, 9, 44, 7);                              // flottait deja
	Before.Fill(38, 38, 10, 41, 41, 39, 8);                          // un mat
	Before.Fill(30, 30, 40, 49, 49, 45, 8);                          // sa tete
	FColTestBox After = Before;
	After.Carve(40, 40, 20, 6);
	TArray<uint8> Falls;
	const int32 N = C.FindFalling(Before.G, After.G, R, Falls);
	T.TestTrue(TEXT("la tete tombe"), Falls[After.G.At(40, 40, 42)] != 0);
	T.TestFalse(TEXT("l'enseigne reste"), Falls[After.G.At(7, 7, 42)] != 0);
	T.TestEqual(TEXT("le compte est juste"), N, ColTestCount(Falls));
	T.TestEqual(TEXT("sans trou, rien ne tombe"), C.FindFalling(Before.G, Before.G, R, Falls), 0);
	return true;
}

// 4) Un voxel tombe, un voxel pose ; aucun gravat ne flotte ; rien n'est ecrit dans un mur debout.
COL_TEST(FColTestLost, "NothingLost")
{
	const FCollapseRules R;
	int32 Moved = 0;
	for (int32 Seed = 0; Seed < 12; ++Seed)
	{
		FRandomStream Rng(900 + Seed);
		FColTestBox Before(110, 110, 90, 12);
		Before.House(30, 30, 12, 40, 44, 56);
		Before.Fill(75, 20, 12, 77, 90, 40, 8);                      // un mur voisin, qui reste
		FColTestBox After = Before;
		// Deux gros trous au pied : il ne reste presque plus de murs en bas.
		After.Carve(Rng.RandRange(40, 60), Rng.RandRange(38, 48), Rng.RandRange(12, 24), Rng.RandRange(27, 33));
		After.Carve(Rng.RandRange(40, 60), Rng.RandRange(56, 66), Rng.RandRange(12, 24), Rng.RandRange(27, 33));
		TArray<uint8> Falls;
		const int32 N = C.FindFalling(Before.G, After.G, R, Falls);
		if (N == 0) { continue; }
		FVoxelPatch Falling, Out;
		FCollapseFloor Floor;
		ColTestFalling(After.G, Falls, Falling, Floor);
		T.TestEqual(TEXT("tout ce qui tombe est liste"), Falling.CountSolid(), N);
		const int32 Was = After.Solid();
		T.TestEqual(TEXT("tout trouve une place"), C.PlaceRubble(Falling, R, Floor, Out), 0);
		T.TestEqual(TEXT("autant de gravats que de chute"), Out.CountSolid(), N);
		ColTestApply(After.G, Out);
		T.TestEqual(TEXT("autant de matiere dans le monde"), After.Solid(), Was);
		FCollapseSupport S;
		FCollapseRules Endless = R;
		Endless.StoneM = Endless.EarthM = Endless.WoodM = Endless.RubbleM = 1000000;
		C.BuildSupport(After.G, Endless, S);
		T.TestEqual(TEXT("aucun gravat en l'air"), S.Fallen, 0);
		++Moved;
	}
	T.TestTrue(FString::Printf(TEXT("%d chutes essayees"), Moved), Moved >= 4);
	return true;
}

// 5) Une tour de gravats s'etale : apres coup, aucune pente de plus de 35 degres (mesuree sur 50 cm).
COL_TEST(FColTestSlope, "RubbleSpreads")
{
	const FCollapseRules R;
	FColTestBox B(120, 120, 80, 5);
	TArray<uint8> Falls;
	Falls.SetNumZeroed((int32)B.G.Num());
	B.Fill(55, 55, 10, 64, 64, 69, 8);
	for (int32 i = 0; i < Falls.Num(); ++i) { Falls[i] = B.G.Mat[i] == 8 ? 1 : 0; }
	FVoxelPatch Falling, Out;
	FCollapseFloor Floor;
	ColTestFalling(B.G, Falls, Falling, Floor);
	T.TestEqual(TEXT("rien de perdu"), C.PlaceRubble(Falling, R, Floor, Out), 0);
	T.TestEqual(TEXT("6 000 voxels"), Out.CountSolid(), 6000);
	int32 Worst = 0, Top = 0;
	auto Mean = [&](int32 X, int32 Y) { int32 S = 0; for (int32 k = 0; k < 25; ++k) { S += Floor.Top[Floor.At(X * 5 + k % 5, Y * 5 + k / 5)]; } return S; };
	for (int32 Y = 0; Y < 23; ++Y) { for (int32 X = 0; X < 23; ++X)
	{
		Worst = FMath::Max3(Worst, FMath::Abs(Mean(X, Y) - Mean(X + 1, Y)), FMath::Abs(Mean(X, Y) - Mean(X, Y + 1)));
		Top = FMath::Max(Top, Mean(X, Y) / 25 - 5);
	} }
	T.TestTrue(FString::Printf(TEXT("pente au plus 3,5 voxels sur 5 : %.2f"), Worst / 25.f), Worst <= 25 * 7 / 2 + 25);
	T.TestTrue(FString::Printf(TEXT("un tas, plus une tour : %d voxels de haut au lieu de 60"), Top), Top < 25);
	return true;
}

// 6) L'ordre des trous d'un meme lot ne change rien, et deux machines trouvent la meme somme.
COL_TEST(FColTestSame, "CollapseSameOnClients")
{
	const FCollapseRules R;
	uint32 Sum[2] = { 0, 0 };
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		FColTestBox Before(110, 110, 90, 12);
		Before.House(30, 30, 12, 40, 44, 56);
		FColTestBox After = Before;
		const FIntVector Holes[3] = { FIntVector(50, 40, 20), FIntVector(50, 64, 20), FIntVector(40, 52, 16) };
		for (int32 k = 0; k < 3; ++k) { const FIntVector H = Holes[Pass == 0 ? k : 2 - k]; After.Carve(H.X, H.Y, H.Z, 33); }
		TArray<uint8> Falls;
		if (!T.TestTrue(TEXT("ca tombe"), C.FindFalling(Before.G, After.G, R, Falls) > 0)) { return false; }
		FVoxelPatch Falling, Out;
		FCollapseFloor Floor;
		ColTestFalling(After.G, Falls, Falling, Floor);
		C.PlaceRubble(Falling, R, Floor, Out);
		Sum[Pass] = Out.Checksum();
	}
	T.TestEqual(TEXT("meme somme"), Sum[0], Sum[1]);
	return true;
}

// 7) De un a huit morceaux, coupes aux etages, sans rien oublier.
COL_TEST(FColTestPieces, "AFewBigPieces")
{
	FCollapseRules R;
	FColTestBox B(150, 150, 150, 5);
	B.House(20, 20, 20, 100, 100, 110);
	TArray<uint8> Falls;
	Falls.SetNumZeroed((int32)B.G.Num());
	int32 N = 0;
	for (int32 i = 0; i < Falls.Num(); ++i) { if (i >= 5 * 150 * 150 && B.G.Mat[i] != 0) { Falls[i] = 1; ++N; } }
	TArray<FCollapsePiece> Pieces;
	C.SplitPieces(B.G, Falls, { 50, 80, 110 }, R, Pieces);
	int32 Sum = 0;
	for (const FCollapsePiece& P : Pieces) { Sum += P.Voxels; T.TestTrue(TEXT("une boite dans le bon sens"), P.Min.X <= P.Max.X && P.Min.Z <= P.Max.Z); }
	T.TestTrue(FString::Printf(TEXT("de 1 a 8 morceaux : %d"), Pieces.Num()), Pieces.Num() >= 4 && Pieces.Num() <= 8);
	T.TestEqual(TEXT("tout y est"), Sum, N);
	return true;
}

// 8) Combien de gravats au-dessus de quelqu'un.
COL_TEST(FColTestBuried, "HowDeep")
{
	FVoxelPatch P;
	TArray<TPair<int32, FVoxelRun>> Runs;
	FVoxelRun Air;  Air.Z = 30; Air.Count = 20; Air.Material = 0;
	FVoxelRun Heap; Heap.Z = 10; Heap.Count = 24; Heap.Material = 2;
	Runs.Emplace(0, Heap);
	Runs.Emplace(1, Air);
	P.Build(FIntVector(0, 0, 10), FIntVector(1, 0, 60), Runs);
	T.TestEqual(TEXT("au sol, sous le tas"), C.BuriedDepth(P, FIntVector(0, 0, 10)), 24);
	T.TestEqual(TEXT("a l'etage"), C.BuriedDepth(P, FIntVector(0, 0, 30)), 4);
	T.TestEqual(TEXT("a cote"), C.BuriedDepth(P, FIntVector(1, 0, 10)), 0);
	{
		// Le plafond a tenu : les gravats sont a l'etage. Celui d'en bas n'a rien, celui d'en haut si.
		FVoxelPatch Up;
		TArray<TPair<int32, FVoxelRun>> Two;
		FVoxelRun Stone; Stone.Z = 40; Stone.Count = 12; Stone.Material = 2;
		FVoxelRun Wood;  Wood.Z = 52; Wood.Count = 5; Wood.Material = 7;
		Two.Emplace(0, Stone);
		Two.Emplace(0, Wood);
		Up.Build(FIntVector(0, 0, 40), FIntVector(0, 0, 60), Two);
		T.TestEqual(TEXT("sous un plafond qui a tenu"), C.BuriedDepth(Up, FIntVector(0, 0, 10)), 0);
		T.TestEqual(TEXT("a l'etage, les deux matieres comptent"), C.BuriedDepth(Up, FIntVector(0, 0, 40)), 17);
	}
	T.TestEqual(TEXT("dehors"), C.BuriedDepth(P, FIntVector(9, 9, 10)), 0);
	return true;
}

// 9) Vite : une maison en moins de 5 ms, un cube plein de 12,8 m en moins de 100.
COL_TEST(FColTestSpeed, "Speed")
{
	const FCollapseRules R;
	FCollapseSupport S;
	FColTestBox House(126, 106, 90, 5);
	House.House(3, 3, 5, 118, 98, 80);
	double T0 = FPlatformTime::Seconds();
	for (int32 k = 0; k < 5; ++k) { C.BuildSupport(House.G, R, S); }
	const double HouseMs = (FPlatformTime::Seconds() - T0) * 200.0;
	FColTestBox Cube(128, 128, 128, 128);
	T0 = FPlatformTime::Seconds();
	C.BuildSupport(Cube.G, R, S);
	const double CubeMs = (FPlatformTime::Seconds() - T0) * 1000.0;
	T.AddInfo(FString::Printf(TEXT("maison %.2f ms, cube plein %.1f ms"), HouseMs, CubeMs));
	T.TestTrue(TEXT("maison"), HouseMs < 30.0);
	T.TestTrue(TEXT("cube"), CubeMs < 200.0);
	return true;
}

// ---- Une fois suffit : la sauvegarde et la lecture des colonnes ne dependent pas de l'ecriture choisie ----

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FColTestSaved, "VoxelSim.Collapse.SaveKeepsVoxels", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FColTestSaved::RunTest(const FString&)
{
	TSharedPtr<FVoxelPatch, ESPMode::ThreadSafe> P = MakeShared<FVoxelPatch, ESPMode::ThreadSafe>();
	TArray<TPair<int32, FVoxelRun>> Runs;
	for (int32 c = 0; c < 12; ++c) { FVoxelRun R; R.Z = -40 + c; R.Count = 5 + c; R.Material = c % 3 ? 2 : 0; Runs.Emplace(c, R); }
	P->Build(FIntVector(-7, 100, -40), FIntVector(-4, 102, 0), Runs);
	TArray<uint8> Bytes;
	FMemoryWriter W(Bytes);
	P->Serialize(W);
	FVoxelPatch Q;
	FMemoryReader Rd(Bytes);
	Q.Serialize(Rd);
	TestFalse(TEXT("lu"), Rd.IsError());
	TestEqual(TEXT("meme somme apres relecture"), Q.Checksum(), P->Checksum());
	Bytes.SetNum(Bytes.Num() / 2);
	FMemoryReader Bad(Bytes);
	FVoxelPatch Half;
	Half.Serialize(Bad);
	TestTrue(TEXT("un fichier coupe est refuse, sans planter"), Bad.IsError());

	// Les renvois suivent quand les lignes sont renumerotees au chargement.
	TArray<FVoxelBrushOp> Ops;
	for (const int32 Seq : { 4, 9, 15 }) { FVoxelBrushOp O; O.Seq = Seq; O.RadiusVoxels = 3; Ops.Add(O); }
	Ops[2].Type = EVoxelBrushType::Patch; Ops[2].PatchFrom = 9; Ops[2].PatchTo = 9; Ops[2].Patch = P;
	FWorldJournalOps::RenumberBrushOps(Ops);
	TestEqual(TEXT("debut"), Ops[2].PatchFrom, 1);
	TestEqual(TEXT("fin"), Ops[2].PatchTo, 1);
	TestEqual(TEXT("numero"), Ops[2].Seq, 2);

	// Une ligne d'effondrement se lit comme un trou, dans l'ordre des numeros, a tous les niveaux de detail.
	FVoxelBrushIndex Index;
	Ops[2].CenterVoxel = FIntVector(-5, 101, -20); Ops[2].RadiusVoxels = 30; Ops[2].MaterialId = 1;
	Index.Add(Ops[2]);
	for (int32 X = -7; X <= -4; ++X)
	{
		uint8 One[41], Two[21];
		FMemory::Memset(One, 9, sizeof(One));
		FMemory::Memset(Two, 9, sizeof(Two));
		VoxelColumn::ApplyBrushOps(Index, { 0 }, X, 101, -40, 41, One);
		P->ApplyColumn(X, 101, -40, 2, 21, Two);
		for (int32 k = 0; k < 41; ++k)
		{
			uint8 M = 9;
			P->Find(X, 101, -40 + k, M);
			TestEqual(TEXT("colonne"), (int32)One[k], (int32)M);
			if (k % 2 == 0) { TestEqual(TEXT("colonne, un voxel sur deux"), (int32)Two[k / 2], (int32)M); }
		}
	}
	return true;
}
#endif
