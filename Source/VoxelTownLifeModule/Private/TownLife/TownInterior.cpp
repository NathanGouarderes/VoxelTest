#include "TownLife/TownInterior.h"

#include "Settlement/FSettlementPlan.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
	// Noms prefixes "Inr" : uniques dans le build unity.
	const TCHAR* InrSection = TEXT("/Script/VoxelTownLifeModule.HardScenes");

	int32 InrDist2(const FIntVector& A, const FIntVector& B) { return (A.X - B.X) * (A.X - B.X) + (A.Y - B.Y) * (A.Y - B.Y); }
}

void TownInterior::FindSpots(const FIntPoint& Min, const FIntPoint& Size, int32 FloorZ, int32 VoxCm, TFunctionRef<int32(int32, int32, int32)> Solid, TArray<FRawSpot>& Out)
{
	Out.Reset();
	const int32 Head = FMath::DivideAndRoundUp(200, VoxCm);            // 2 m
	const int32 Apart = FMath::DivideAndRoundUp(80, VoxCm);            // 80 cm
	const int32 Half = FMath::DivideAndRoundUp(30, VoxCm);             // la moitie d'un corps
	const int32 Lie = FMath::DivideAndRoundUp(95, VoxCm);
	const int32 Step = FMath::Max(1, FMath::DivideAndRoundUp(40, VoxCm));
	const FIntPoint Max = Min + Size;
	// Tout ce rectangle est-il libre, sol compris ?
	auto Free = [&](int32 X, int32 Y, int32 HX, int32 HY, int32 Height)
	{
		for (int32 y = Y - HY; ; y = FMath::Min(y + 2, Y + HY))
		{
			for (int32 x = X - HX; ; x = FMath::Min(x + 2, X + HX))
			{
				if (Solid(x, y, FloorZ) != 1) { return false; }
				for (int32 z = 1; z <= Height; z += 3) { if (Solid(x, y, FloorZ + z) != 0) { return false; } }
				if (x == X + HX) { break; }
			}
			if (y == Y + HY) { break; }
		}
		return Solid(X, Y, FloorZ + Height) == 0;
	};
	// Des murs autour : au moins trois cotes sur quatre (le quatrieme peut etre une porte).
	auto Enclosed = [&](int32 X, int32 Y)
	{
		static const FIntPoint Dirs[4] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
		int32 Walls = 0;
		for (const FIntPoint& D : Dirs)
		{
			for (int32 k = 1; ; ++k)
			{
				const int32 x = X + D.X * k, y = Y + D.Y * k;
				if (x < Min.X || y < Min.Y || x >= Max.X || y >= Max.Y) { break; }
				if (Solid(x, y, FloorZ + 5) == 1) { ++Walls; break; }
			}
		}
		return Walls >= 3;
	};
	TArray<FIntVector> All;
	for (int32 y = Min.Y + Half; y < Max.Y - Half; y += Step)
	{
		for (int32 x = Min.X + Half; x < Max.X - Half; x += Step)
		{
			if (Free(x, y, Half, Half, Head) && Enclosed(x, y)) { All.Emplace(x, y, FloorZ + 1); }
		}
	}
	if (All.Num() == 0) { return; }
	// La plus centrale, puis chaque fois la plus loin de toutes celles deja prises : la piece se remplit partout.
	const FIntVector Middle(Min.X + Size.X / 2, Min.Y + Size.Y / 2, 0);
	int32 Next = 0;
	for (int32 i = 1; i < All.Num(); ++i) { if (InrDist2(All[i], Middle) < InrDist2(All[Next], Middle)) { Next = i; } }
	TArray<int32> Near;
	Near.Init(MAX_int32, All.Num());
	while (Out.Num() < MaxSpots)
	{
		FRawSpot& S = Out.AddDefaulted_GetRef();
		S.Vox = All[Next];
		S.bLieX = Free(S.Vox.X, S.Vox.Y, Lie, Half, 4);
		S.bLieY = Free(S.Vox.X, S.Vox.Y, Half, Lie, 4);
		int32 Best = INDEX_NONE;
		for (int32 i = 0; i < All.Num(); ++i)
		{
			Near[i] = FMath::Min(Near[i], InrDist2(All[i], S.Vox));
			if (Near[i] >= Apart * Apart && (Best == INDEX_NONE || Near[i] > Near[Best])) { Best = i; }
		}
		if (Best == INDEX_NONE) { break; }
		Next = Best;
	}
}

void TownInterior::BuildRoom(const FSettlementPlan& Plan, int32 BuildingIndex, int32 VoxCm, FTownRoom& Out)
{
	Out.Spots.Reset();
	if (!Plan.Buildings.IsValidIndex(BuildingIndex)) { return; }
	const FBuildingDesc& B = Plan.Buildings[BuildingIndex];
	Out.BuildingId = B.Id;
	FIntPoint Lo, Hi;
	BuildingBoundsXY(B, Lo, Hi);
	Out.BoxCm = FBox(FVector(Lo.X, Lo.Y, B.BaseZ) * VoxCm, FVector(Hi.X + 1, Hi.Y + 1, B.BaseZ + FMath::Max(1, B.Floors) * B.FloorHeightVox) * VoxCm);
	if (B.BuildStage != BuildStages::Done) { return; }                 // un chantier : personne dedans
	const auto Frame = BuildingFrame(B);
	auto Solid = [&](int32 X, int32 Y, int32 Z)
	{
		const FIntPoint W = Frame.PlanToWorld(X, Y);
		uint8 Mat = 0;
		return !Plan.MaterialAt(FIntVector(W.X, W.Y, Z), 0, Mat) ? -1 : Mat != 0 ? 1 : 0;
	};
	TArray<FRawSpot> Raw;
	FindSpots(B.MinXY, B.SizeXY, B.BaseZ, VoxCm, Solid, Raw);
	const FVector2D Middle = FVector2D(BuildingCenterXY(B)) * VoxCm;
	for (const FRawSpot& R : Raw)
	{
		const FIntPoint W = Frame.PlanToWorld(R.Vox.X, R.Vox.Y);
		FTownSpot& S = Out.Spots.AddDefaulted_GetRef();
		S.Cm = FVector((W.X + 0.5) * VoxCm, (W.Y + 0.5) * VoxCm, (double)R.Vox.Z * VoxCm);
		const FVector2D To = Middle - FVector2D(S.Cm);
		S.Yaw = To.IsNearlyZero(10.0) ? 0.f : (float)FMath::RadiansToDegrees(FMath::Atan2(To.Y, To.X));
		S.bCanLie = R.bLieX || R.bLieY;
		const FVector2D Along = Frame.DirToWorld(R.bLieX ? 1.0 : 0.0, R.bLieX ? 0.0 : 1.0);
		S.LieYaw = (float)FMath::RadiansToDegrees(FMath::Atan2(Along.Y, Along.X));
	}
}

bool TownInterior::IsShown(EInsidePosture Posture, EHardScenes Level)
{
	switch (Posture)
	{
	case EInsidePosture::Questioned:
	case EInsidePosture::Questioner:
	case EInsidePosture::Covered:
	case EInsidePosture::Pillory:
	case EInsidePosture::Watch:   return Level == EHardScenes::Shown;
	case EInsidePosture::Held:    return Level != EHardScenes::Hidden;   // suggere : son etat, apres
	default:                      return true;
	}
}

// Lu une fois : l'afficheur le demande a chaque image.
static int32 GInrLevel = -1;

EHardScenes TownInterior::GetHardScenes()
{
	if (GInrLevel < 0)
	{
		int32 Value = (int32)EHardScenes::Shown;                       // [P] montre
		if (GConfig) { GConfig->GetInt(InrSection, TEXT("Level"), Value, GGameUserSettingsIni); }
		GInrLevel = FMath::Clamp(Value, 0, 2);
	}
	return (EHardScenes)GInrLevel;
}

void TownInterior::SetHardScenes(EHardScenes Level)
{
	GInrLevel = (int32)Level;
	if (!GConfig) { return; }
	GConfig->SetInt(InrSection, TEXT("Level"), GInrLevel, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

// =====================================================================
//  Le batiment du prevot
// =====================================================================
TownPrison::FSite TownPrison::FindSite(const FSettlementPlan& Plan, int32 SiteId, int32 VoxCm, TConstArrayView<FVector> WetCm)
{
	FSite Out;
	// Le centre du village : le milieu de ses batiments. Puis des anneaux de plus en plus larges.
	int64 SX = 0, SY = 0, N = 0;
	for (const FBuildingDesc& B : Plan.Buildings) { if (B.SettlementId == SiteId) { const FIntPoint C = BuildingCenterXY(B); SX += C.X; SY += C.Y; ++N; } }
	if (N == 0) { return Out; }
	const FIntPoint Centre((int32)(SX / N), (int32)(SY / N));
	const FIntPoint Size((int32)(WidthCm / VoxCm), (int32)(DepthCm / VoxCm));
	const int32 Ring = FMath::Max(1, 400 / VoxCm);
	for (int32 r = 0; r <= 50; ++r)
	{
		for (int32 y = -r; y <= r; ++y)
		{
			for (int32 x = -r; x <= r; ++x)
			{
				if (FMath::Max(FMath::Abs(x), FMath::Abs(y)) != r) { continue; }
				const FIntPoint Min = Centre + FIntPoint(x * Ring, y * Ring) - FIntPoint(Size.X / 2, Size.Y / 2);
				if (!Plan.IsFootprintFree(Min, Size, 100 / VoxCm)) { continue; }
				const FVector2D MidCm((Min.X + Size.X / 2) * (double)VoxCm, (Min.Y + Size.Y / 2) * (double)VoxCm);
				if (WetCm.ContainsByPredicate([&MidCm](const FVector& W) { return FVector2D::DistSquared(MidCm, FVector2D(W)) < FMath::Square(W.Z); })) { continue; }
				bool bStreet = false;                              // ni sur une rue, ni sur un champ
				for (int32 sy = 0; !bStreet && sy <= Size.Y; sy += FMath::Max(1, 100 / VoxCm)) { for (int32 sx = 0; !bStreet && sx <= Size.X; sx += FMath::Max(1, 100 / VoxCm)) { bStreet = Plan.StreetCellAt(Min.X + sx, Min.Y + sy) != 0; } }
				if (bStreet) { continue; }
				Out.bFound = true;
				Out.Cm = FVector((Min.X + Size.X / 2) * (double)VoxCm, (Min.Y + Size.Y / 2) * (double)VoxCm, 0.0);   // le sol : l'afficheur le cherche
				return Out;
			}
		}
	}
	return Out;
}

FTownSpot TownPrison::Anchor(EInsidePosture Posture, int32 Rank)
{
	FTownSpot S;
	S.bCanLie = true;
	S.LieYaw = 90.f;
	switch (Posture)
	{
	case EInsidePosture::Questioned: S.Cm = FVector(250.0, -260.0, 10.0); S.Yaw = 0.f; break;
	case EInsidePosture::Questioner: S.Cm = FVector(400.0, -260.0, 10.0); S.Yaw = 180.f; break;
	case EInsidePosture::Pillory:    S.Cm = FVector(-300.0 + 180.0 * (Rank % 2), 300.0, 60.0); S.Yaw = 90.f; break;
	case EInsidePosture::Covered:    S.Cm = FVector(60.0, 300.0, 60.0); S.Yaw = 90.f; S.LieYaw = 0.f; break;
	case EInsidePosture::Watch:
	{
		const double A = FMath::DegreesToRadians(35.0 + 110.0 * (Rank % 7) / 6.0), R = 330.0 + 110.0 * (Rank / 7);
		S.Cm = FVector(-120.0 + R * FMath::Cos(A), 330.0 + R * FMath::Sin(A), 0.0);
		S.Yaw = (float)FMath::RadiansToDegrees(A) + 180.f;
		break;
	}
	default:                         // en cellule : quatre, deux personnes au plus chacune
		S.Cm = FVector(-535.0 + 180.0 * (Rank % NumCells) + (Rank / NumCells % 2) * 60.0, -330.0, 10.0);
		S.Yaw = 90.f;
		break;
	}
	return S;
}

void TownPrison::Pieces(bool bClosed, TArray<FPiece>& Out)
{
	Out.Reset();
	auto Box = [&Out](double X, double Y, double Z, double SX, double SY, double SZ, uint8 Look) { Out.Add({ FVector(X, Y, Z), FVector(SX, SY, SZ), Look }); };
	Box(0.0, -240.0, 5.0, 1200.0, 420.0, 10.0, 3);                      // la dalle
	Box(0.0, -445.0, 130.0, 1200.0, 10.0, 250.0, 3);                    // mur du fond
	for (int32 c = 0; c <= NumCells; ++c) { Box(-590.0 + 180.0 * c, -330.0, 130.0, 10.0, 220.0, 250.0, 3); }
	for (int32 c = 0; c < NumCells; ++c)
	{
		for (int32 k = 0; k < 11; ++k) { Box(-590.0 + 180.0 * c + 15.0 + 15.0 * k, -222.0, 130.0, 3.0, 3.0, 250.0, 1); }   // les barreaux
		Box(-500.0 + 180.0 * c, -385.0, 16.0, 80.0, 90.0, 12.0, 2);     // la paille
	}
	Box(590.0, -330.0, 130.0, 10.0, 220.0, 250.0, 3);                   // la salle d'interrogatoire
	Box(325.0, -260.0, 85.0, 50.0, 110.0, 6.0, 0);                      // sa table
	Box(325.0, -260.0, 45.0, 10.0, 80.0, 80.0, 0);
	if (bClosed) { Box(360.0, -222.0, 130.0, 450.0, 6.0, 250.0, 0); }   // porte fermee : on n'y voit rien
	Box(-60.0, 300.0, 30.0, 700.0, 220.0, 60.0, 0);                     // l'estrade
	for (int32 p = 0; p < 2; ++p)
	{
		Box(-300.0 + 180.0 * p, 330.0, 150.0, 14.0, 14.0, 180.0, 0);     // le pilori : un poteau et sa planche
		Box(-300.0 + 180.0 * p, 330.0, 195.0, 100.0, 8.0, 24.0, 0);
	}
}
