#include "Settlement/SettlementSpawn.h"

#include "HAL/IConsoleManager.h"

// Espace de noms NOMME : en build unity, plusieurs .cpp partagent une unite de compilation.
namespace SettlementSpawnPrivate
{
	TAutoConsoleVariable<int32> CVarSpawnAtCity(
		TEXT("Settlement.SpawnAtCity"),
		1,
		TEXT("1 : le joueur apparait au bord de la plus grande ville. 0 : a l'origine du monde (comme avant)."),
		ECVF_Default);

	/** Rang d'un type de site : la plus grande agglomeration gagne. Le chateau isole passe apres le village. */
	int32 TypeRank(ESettlementType T)
	{
		switch (T)
		{
		case ESettlementType::City:    return 4;
		case ESettlementType::Town:    return 3;
		case ESettlementType::Village: return 2;
		case ESettlementType::Castle:  return 1;
		default:                       return 0;   // hameau
		}
	}
}

bool SettlementSpawn::IsEnabled()
{
	return SettlementSpawnPrivate::CVarSpawnAtCity.GetValueOnGameThread() != 0;
}

SettlementSpawn::FResult SettlementSpawn::FindEdgePoint(const FSettlementPlan& Plan, TFunctionRef<float(int32, int32)> HeightVox,
	int32 VoxelSizeCm, int32 SeaLevelVox)
{
	using namespace SettlementSpawnPrivate;
	FResult R;
	if (Plan.Sites.Num() == 0 || VoxelSizeCm <= 0)
	{
		return R;
	}

	// 1) La plus grande agglomeration : type, puis rayon, puis le plus petit Id (ordre total : meme choix partout).
	const FSettlementSite* Best = nullptr;
	for (const FSettlementSite& S : Plan.Sites)
	{
		if (!Best)
		{
			Best = &S;
			continue;
		}
		const int32 RS = TypeRank(S.Type), RB = TypeRank(Best->Type);
		if (RS != RB ? RS > RB : (S.RadiusVox != Best->RadiusVox ? S.RadiusVox > Best->RadiusVox : S.Id < Best->Id))
		{
			Best = &S;
		}
	}
	R.SiteId = Best->Id;
	R.LookAtVox = Best->CenterVox;

	// Longueurs en voxels.
	const double VoxPerM = 100.0 / (double)VoxelSizeCm;
	auto Vox = [VoxPerM](double Meters) { return FMath::RoundToInt(Meters * VoxPerM); };
	const int32 DryMinVox = SeaLevelVox + Vox(2.0);      // 2 m au-dessus de la mer : pas les pieds dans l'eau
	const int32 FlatProbeVox = Vox(8.0);                 // pente mesuree a 8 m du point...
	const float FlatMaxVox = (float)Vox(1.5);            // ...au plus 1,5 m de denivele (~19 %) : pas un talus, pas un lit de riviere
	const int32 ClearVox = Vox(15.0);                    // aucun batiment a moins de 15 m
	const int32 ClearUpVox = Vox(40.0);

	// 2) Direction de depart : du centre de la ville vers l'origine du monde (le cote par lequel on « arrive »).
	//    Si la ville est sur l'origine, on part vers +X. Puis 16 directions, de 22,5 degres en 22,5 degres.
	const FVector2D ToOrigin(-(double)Best->CenterVox.X, -(double)Best->CenterVox.Y);
	const double StartAngle = ToOrigin.IsNearlyZero() ? 0.0 : FMath::Atan2(ToOrigin.Y, ToOrigin.X);
	static constexpr int32 NumAngles = 16;
	static constexpr double ExtraM[4] = { 60.0, 100.0, 160.0, 240.0 };   // marge au-dela du rayon du site

	for (double Extra : ExtraM)
	{
		const double DistVox = (double)Best->RadiusVox + Extra * VoxPerM;
		for (int32 A = 0; A < NumAngles; ++A)
		{
			// Alternance gauche / droite autour de la direction de depart : 0, +1, -1, +2, -2...
			const int32 Step = (A + 1) / 2 * ((A % 2) ? 1 : -1);
			const double Angle = StartAngle + Step * (2.0 * PI / NumAngles);
			const int32 X = Best->CenterVox.X + FMath::RoundToInt(FMath::Cos(Angle) * DistVox);
			const int32 Y = Best->CenterVox.Y + FMath::RoundToInt(FMath::Sin(Angle) * DistVox);
			++R.Tries;

			const float H = HeightVox(X, Y);
			if (H < (float)DryMinVox)
			{
				continue;
			}
			bool bFlat = true;
			const int32 DX[4] = { FlatProbeVox, -FlatProbeVox, 0, 0 };
			const int32 DY[4] = { 0, 0, FlatProbeVox, -FlatProbeVox };
			for (int32 K = 0; K < 4 && bFlat; ++K)
			{
				bFlat = FMath::Abs(HeightVox(X + DX[K], Y + DY[K]) - H) <= FlatMaxVox;
			}
			if (!bFlat)
			{
				continue;
			}
			const int32 Z = FMath::FloorToInt(H);
			if (Plan.IntersectsBox(FIntVector(X - ClearVox, Y - ClearVox, Z - ClearVox), FIntVector(X + ClearVox, Y + ClearVox, Z + ClearUpVox)))
			{
				continue;   // une ferme, un moulin ou un lot de croissance hors des murs
			}
			R.bFound = true;
			R.PointVox = FIntPoint(X, Y);
			R.DistanceToCenterM = DistVox / VoxPerM;
			return R;
		}
	}
	return R;
}
