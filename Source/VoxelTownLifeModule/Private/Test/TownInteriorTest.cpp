#include "Misc/AutomationTest.h"
#include "TownLife/TownInterior.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTownInteriorTest, "TownLife.Interior.NobodyInAWall", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTownInteriorTest::RunTest(const FString&)
{
	using namespace TownInterior;
	// Une piece de 6 x 5 m, des murs de 30 cm, une porte, un pilier au milieu ; cases de 10 cm.
	auto Solid = [](int32 X, int32 Y, int32 Z)
	{
		if (X < 0 || Y < 0 || X >= 60 || Y >= 50) { return -1; }
		if (Z == 7) { return 1; }                                  // le sol
		const bool bWall = X < 3 || Y < 3 || X >= 57 || Y >= 47;
		if (bWall && !(Y < 3 && X >= 25 && X < 35 && Z < 28)) { return 1; }
		return X >= 28 && X < 32 && Y >= 23 && Y < 27 ? 1 : 0;
	};
	TArray<FRawSpot> A, B;
	FindSpots(FIntPoint(0, 0), FIntPoint(60, 50), 7, 10, Solid, A);
	FindSpots(FIntPoint(0, 0), FIntPoint(60, 50), 7, 10, Solid, B);
	int32 Lie = 0;
	for (int32 i = 0; i < A.Num(); ++i)
	{
		const FIntVector V = A[i].Vox;
		Lie += A[i].bLieX || A[i].bLieY;
		TestTrue(TEXT("sol plein, 2 m d'air"), Solid(V.X, V.Y, 7) == 1 && V.Z == 8);
		for (int32 z = 8; z <= 27; ++z) { for (int32 d = -3; d <= 3; ++d) { if (Solid(V.X + d, V.Y, z) != 0 || Solid(V.X, V.Y + d, z) != 0) { AddError(TEXT("dans un mur")); } } }
		for (int32 k = 0; k < i; ++k) { TestTrue(TEXT("80 cm entre deux"), FMath::Square(V.X - A[k].Vox.X) + FMath::Square(V.Y - A[k].Vox.Y) >= 64); }
		TestTrue(TEXT("toujours le meme ordre"), B.IsValidIndex(i) && B[i].Vox == V);
	}
	AddInfo(FString::Printf(TEXT("%d places, %d ou l'on peut s'allonger"), A.Num(), Lie));
	TestTrue(TEXT("au moins douze places"), A.Num() >= 12 && A.Num() <= MaxSpots && Lie >= 4);
	FindSpots(FIntPoint(0, 0), FIntPoint(60, 50), 7, 10, [&](int32 X, int32 Y, int32 Z) { return Z == 7 ? Solid(X, Y, Z) : Z < 20 ? 0 : 1; }, A);
	TestEqual(TEXT("plafond a 1,3 m : personne"), A.Num(), 0);
	FindSpots(FIntPoint(0, 0), FIntPoint(60, 50), 7, 10, [](int32, int32, int32 Z) { return Z == 7 ? 1 : 0; }, A);
	TestEqual(TEXT("sans mur : ce n'est pas une piece"), A.Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTownHardScenesTest, "TownLife.Interior.HardScenes", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTownHardScenesTest::RunTest(const FString&)
{
	using namespace TownInterior;
	for (const EInsidePosture P : { EInsidePosture::Questioned, EInsidePosture::Pillory, EInsidePosture::Covered, EInsidePosture::Watch })
	{
		TestTrue(TEXT("seulement si montre"), IsShown(P, EHardScenes::Shown) && !IsShown(P, EHardScenes::Suggested) && !IsShown(P, EHardScenes::Hidden));
	}
	TestTrue(TEXT("suggere : on voit le prisonnier, apres"), IsShown(EInsidePosture::Held, EHardScenes::Suggested) && !IsShown(EInsidePosture::Held, EHardScenes::Hidden));
	TestTrue(TEXT("la vie ordinaire se voit toujours"), IsShown(EInsidePosture::Eat, EHardScenes::Hidden));
	// Les cellules : quatre places distinctes ; personne dans un barreau.
	TArray<TownPrison::FPiece> Pieces;
	TownPrison::Pieces(false, Pieces);
	for (int32 r = 0; r < 8; ++r)
	{
		const FTownSpot S = TownPrison::Anchor(EInsidePosture::Held, r);
		for (const TownPrison::FPiece& B : Pieces)
		{
			const FVector D = (S.Cm + FVector(0.0, 0.0, 100.0) - B.Center).GetAbs(), H = B.Size * 0.5 + FVector(20.0, 20.0, 60.0);
			if (B.Size.Z > 100.0 && D.X < H.X && D.Y < H.Y && D.Z < H.Z) { AddError(FString::Printf(TEXT("prisonnier %d dans un mur"), r)); }
		}
	}
	return true;
}

#endif
