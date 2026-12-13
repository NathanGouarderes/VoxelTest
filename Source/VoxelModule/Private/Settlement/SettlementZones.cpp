#include "Settlement/SettlementZones.h"

void MakeRoadZones(const TArray<FRoadPath>& Roads, int32& InOutNextId, double VoxPerM, TArray<FTerrainZone>& OutZones, uint8 SurfaceMaterial)
{
	constexpr int32 MaxPointsPerZone = 64;
	for (const FRoadPath& Road : Roads)
	{
		const int32 N = Road.PointsXY.Num();
		if (N < 2 || Road.PointsZ.Num() != N) continue;

		int32 Start = 0;
		while (Start < N - 1)
		{
			const int32 End = FMath::Min(Start + MaxPointsPerZone - 1, N - 1);
			FTerrainZone Z;
			Z.Type = ETerrainZoneType::Path;   // ADAPTER : nom exact de ton type « chemin »
			Z.Priority = 50;                   // sous les rivieres (100) : une riviere coupe la route
			Z.Id = InOutNextId--;              // Id NEGATIF : zone generee, jamais dans le journal
			Z.Points.Reserve(End - Start + 1);
			for (int32 i = Start; i <= End; ++i)
			{
				// ADAPTER : type des points de FTerrainZone (ici FVector en voxels : X, Y, Z)
				Z.Points.Add(FTerrainZonePoint((double)Road.PointsXY[i].X, (double)Road.PointsXY[i].Y, (float)Road.PointsZ[i]));
			}
			Z.HalfWidth = (float)Road.HalfWidthVox;
			Z.BankSlope = 1.0f;
			// Phase D3 : la route se voit. Avant, la zone aplanissait le sol mais gardait l'herbe : on ne la
			// distinguait pas d'un pre. En ville, les rues du plan (paves) passent par-dessus (FillStreetSurfaces).
			Z.SurfaceMaterial = SurfaceMaterial;
			Z.Falloff = (float)(FMath::Max(4.0, 2.0 * Road.HalfWidthVox / VoxPerM) * VoxPerM);
			OutZones.Add(MoveTemp(Z));
			Start = End;
		}
	}
}
