#include "NpcTownRoads.h"
#include "Settlement/FSettlementPlan.h"
#include "Settlement/SettlementGrowth.h"

namespace
{
	constexpr int32 RoadsStepM = 100;                              // un point tous les cent metres suffit pour suivre une route

	FIntPoint RoadsToMeters(FIntPoint Vox, int32 VoxCm) { return FIntPoint((int32)FMath::FloorToInt64((double)Vox.X * VoxCm / 100.0), (int32)FMath::FloorToInt64((double)Vox.Y * VoxCm / 100.0)); }
	double RoadsApart(FIntPoint A, FIntPoint B) { const double X = (double)A.X - B.X, Y = (double)A.Y - B.Y; return FMath::Sqrt(X * X + Y * Y); }

	struct FRoadsLink { int32 A = INDEX_NONE, B = INDEX_NONE, Road = INDEX_NONE; double Meters = 0.0; };
}

TArray<FTownSeed> MakeTownSeeds(const FSettlementPlan& Plan, int32 HomeSiteId, FIntPoint HomeMeters, int32 VoxCm, int32 PersonsPerHousehold, int32 MaxTowns, int32 MaxRoadM)
{
	TArray<FTownSeed> Out;
	TMap<int32, int32> SiteAt;                                     // lecture seulement : jamais parcourue
	for (int32 i = 0; i < Plan.Sites.Num(); ++i) { SiteAt.Add(Plan.Sites[i].Id, i); }
	const int32* Home = SiteAt.Find(HomeSiteId);
	if (!Home || VoxCm <= 0) { return Out; }

	TArray<int32> People;
	People.SetNumZeroed(Plan.Sites.Num());
	for (const FBuildingDesc& B : Plan.Buildings) { if (const int32* At = SiteAt.Find(B.SettlementId)) { People[*At] += FSettlementGrowthSim::CapacityOf(B, PersonsPerHousehold); } }

	TArray<FRoadsLink> Links;
	for (int32 r = 0; r < Plan.Roads.Num(); ++r)
	{
		const FRoadPath& Road = Plan.Roads[r];
		const int32* A = SiteAt.Find(Road.SiteA);
		const int32* B = SiteAt.Find(Road.SiteB);
		if (!A || !B || *A == *B || Road.PointsXY.Num() < 2) { continue; }
		FRoadsLink& L = Links.AddDefaulted_GetRef();
		L.A = *A;
		L.B = *B;
		L.Road = r;
		for (int32 i = 1; i < Road.PointsXY.Num(); ++i) { L.Meters += RoadsApart(Road.PointsXY[i - 1], Road.PointsXY[i]) * VoxCm / 100.0; }
	}

	// Le plus court chemin (Dijkstra), depuis le village. A egalite, le premier du plan : toujours le meme resultat.
	TArray<double> Far;
	TArray<int32> Via;
	TArray<bool> bDone;
	Far.Init(TNumericLimits<double>::Max(), Plan.Sites.Num());
	Via.Init(INDEX_NONE, Plan.Sites.Num());
	bDone.Init(false, Plan.Sites.Num());
	Far[*Home] = 0.0;
	TArray<int32> Order;
	while (true)
	{
		int32 At = INDEX_NONE;
		for (int32 i = 0; i < Far.Num(); ++i) { if (!bDone[i] && Far[i] <= MaxRoadM && (At == INDEX_NONE || Far[i] < Far[At])) { At = i; } }
		if (At == INDEX_NONE) { break; }
		bDone[At] = true;
		if (At != *Home && People[At] > 0) { Order.Add(At); }
		if (Order.Num() >= MaxTowns) { break; }
		for (int32 l = 0; l < Links.Num(); ++l)
		{
			const int32 To = Links[l].A == At ? Links[l].B : Links[l].B == At ? Links[l].A : INDEX_NONE;
			if (To != INDEX_NONE && Far[At] + Links[l].Meters < Far[To]) { Far[To] = Far[At] + Links[l].Meters; Via[To] = l; }
		}
	}

	for (const int32 Town : Order)
	{
		TArray<int32> Steps;                                       // de la ville au village, puis on relit a l'envers
		for (int32 At = Town; At != *Home; At = Links[Via[At]].A == At ? Links[Via[At]].B : Links[Via[At]].A) { Steps.Add(Via[At]); }
		FTownSeed& T = Out.AddDefaulted_GetRef();
		T.Id = Plan.Sites[Town].Id + 1;                            // comme le village : 0 veut dire « aucune »
		T.Meters = RoadsToMeters(Plan.Sites[Town].CenterVox, VoxCm);
		T.People = People[Town];
		T.Road.Add(HomeMeters);
		int32 From = *Home;
		for (int32 s = Steps.Num() - 1; s >= 0; --s)
		{
			const FRoadsLink& L = Links[Steps[s]];
			const TArray<FIntPoint>& Points = Plan.Roads[L.Road].PointsXY;
			const bool bForward = L.A == From;
			for (int32 i = 0; i < Points.Num(); ++i)
			{
				const FIntPoint P = RoadsToMeters(Points[bForward ? i : Points.Num() - 1 - i], VoxCm);
				if (RoadsApart(T.Road.Last(), P) >= RoadsStepM || i + 1 == Points.Num()) { T.Road.Add(P); }
			}
			From = bForward ? L.B : L.A;
		}
		T.Road.Add(T.Meters);
	}
	return Out;
}
