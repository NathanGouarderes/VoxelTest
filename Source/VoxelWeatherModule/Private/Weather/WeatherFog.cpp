#include "Weather/WeatherFog.h"

#include "World/FWorldMap.h"
#include "HAL/PlatformTime.h"

namespace WeatherFogDetail
{
	/** 0 avant A, 1 apres B, transition douce entre les deux. */
	float Smooth(float A, float B, float X)
	{
		return FMath::SmoothStep(A, B, X);
	}

	/**
	 * Installation du brouillard de vallee selon l'heure : nul de midi a 20 h, il monte de 20 h a 2 h du matin
	 * (l'air froid descend et s'accumule toute la nuit), reste plein jusqu'au matin.
	 */
	float NightBuild(float Hour)
	{
		if (Hour >= 20.0f)
		{
			return (Hour - 20.0f) / 6.0f;
		}
		if (Hour < 2.0f)
		{
			return (Hour + 4.0f) / 6.0f;
		}
		return Hour < 12.0f ? 1.0f : 0.0f;
	}
}

FWeatherFogFactors WeatherFog::Evaluate(const FWeatherCell& Cell, float Hour, float SunElevationDeg)
{
	using namespace WeatherFogDetail;
	FWeatherFogFactors F;
	const float Wind = FMath::Sqrt(Cell.WindU * Cell.WindU + Cell.WindV * Cell.WindV);

	// ---- Brouillard de vallee (rayonnement) ----
	F.Humid = Smooth(0.70f, 0.92f, Cell.Humidity);
	F.Calm = 1.0f - Smooth(2.0f, 6.0f, Wind);
	F.Clear = 1.0f - 0.7f * Cell.Cloud;
	F.Dry = 1.0f - Smooth(0.2f, 2.0f, Cell.PrecipMmH);
	// Le soleil le dissipe : intact jusqu'a 2 degres au-dessus de l'horizon, parti a 15 degres (en general
	// 1 a 2 heures apres le lever). La nuit (soleil sous l'horizon), rien ne le dissipe.
	F.Burn = Smooth(2.0f, 15.0f, SunElevationDeg);
	F.Time = NightBuild(Hour) * (1.0f - F.Burn);
	F.Valley = F.Humid * F.Calm * F.Clear * F.Dry * F.Time;

	// ---- Brouillard de mer (advection) ----
	// Air presque sature, brise legere (au-dela de 12 m/s le vent le dechire), pas de pluie. Il se moque de
	// la nuit : le soleil l'amincit un peu l'apres-midi sans le faire disparaitre.
	const float SeaHumid = Smooth(0.80f, 0.97f, Cell.Humidity);
	const float Breeze = 1.0f - Smooth(7.0f, 12.0f, Wind);
	const float SeaSun = 1.0f - 0.6f * Smooth(10.0f, 40.0f, SunElevationDeg);
	F.Sea = SeaHumid * Breeze * F.Dry * SeaSun;

	// ---- Brume generale : la pluie et l'air humide reduisent la visibilite partout ----
	F.Haze = FMath::Clamp(0.6f * FMath::Sqrt(FMath::Max(Cell.PrecipMmH, 0.0f) / 10.0f) + 0.4f * Smooth(0.75f, 1.0f, Cell.Humidity), 0.0f, 1.0f);
	return F;
}

void WeatherFog::AnalyzeTerrain(const FWorldMap& Map, const FVector& CameraCm, double RadiusM, double StepM, double ThicknessM, FWeatherFogTerrain& Out)
{
	const double T0 = FPlatformTime::Seconds();
	Out = FWeatherFogTerrain();
	const int32 VoxelCm = Map.GetVoxelSizeCm();
	const int32 Half = FMath::Max(1, FMath::RoundToInt(RadiusM / StepM));
	const int32 N = 2 * Half + 1;
	const double StepCm = StepM * 100.0;
	const double ThicknessCm = ThicknessM * 100.0;
	Out.SeaLevelCm = (double)Map.GetSeaLevelVox() * VoxelCm;
	Out.CenterCm = CameraCm;
	Out.ThicknessM = ThicknessM;

	// 1) Altitudes de la carte (relief lisse) aux noeuds de la grille, centree sur la camera.
	TArray<double> H;
	H.SetNumUninitialized(N * N);
	auto WorldX = [&](int32 I) { return CameraCm.X + (I - Half) * StepCm; };
	auto WorldY = [&](int32 J) { return CameraCm.Y + (J - Half) * StepCm; };
	for (int32 J = 0; J < N; ++J)
	{
		for (int32 I = 0; I < N; ++I)
		{
			FWorldMapReliefSample S;
			Map.SampleRelief((int64)FMath::FloorToDouble(WorldX(I) / VoxelCm), (int64)FMath::FloorToDouble(WorldY(J) / VoxelCm), S);
			H[I + J * N] = (double)S.HeightVox256 / 256.0 * VoxelCm;
		}
	}
	Out.CameraGroundCm = H[Half + Half * N];
	auto IsSea = [&](int32 K) { return H[K] < Out.SeaLevelCm; };

	// Part de mer a moins de 5 km (brouillard de mer).
	const int32 SeaR = FMath::Min(Half, FMath::Max(1, FMath::RoundToInt(5000.0 / StepM)));
	int32 SeaCount = 0, SeaTotal = 0;
	for (int32 J = Half - SeaR; J <= Half + SeaR; ++J)
	{
		for (int32 I = Half - SeaR; I <= Half + SeaR; ++I)
		{
			++SeaTotal;
			SeaCount += IsSea(I + J * N) ? 1 : 0;
		}
	}
	Out.SeaShare = SeaTotal > 0 ? (float)SeaCount / SeaTotal : 0.0f;

	// 2) Minimums locaux (hors bord de grille et hors mer), du plus bas au plus haut.
	TArray<int32> Minima;
	for (int32 J = 1; J < N - 1; ++J)
	{
		for (int32 I = 1; I < N - 1; ++I)
		{
			const int32 K = I + J * N;
			if (IsSea(K))
			{
				continue;
			}
			bool bMin = true;
			for (int32 DJ = -1; DJ <= 1 && bMin; ++DJ)
			{
				for (int32 DI = -1; DI <= 1; ++DI)
				{
					if ((DI != 0 || DJ != 0) && H[(I + DI) + (J + DJ) * N] < H[K])
					{
						bMin = false;   // un voisin plus bas : l'air froid continuerait de descendre
						break;
					}
				}
			}
			if (bMin)
			{
				Minima.Add(K);
			}
		}
	}
	Minima.Sort([&H](int32 A, int32 B) { return H[A] < H[B]; });

	// 3) Remplissage : depuis chaque minimum, les cases reliees (4 voisins) plus basses que fond + epaisseur.
	//    Un minimum deja dans la zone d'un creux plus bas n'en fait pas un nouveau (fond plat, cuvettes voisines).
	TArray<int32> Label;
	Label.Init(-1, N * N);
	TArray<int32> Stack;
	const int32 CameraK = Half + Half * N;
	for (const int32 Seed : Minima)
	{
		if (Label[Seed] >= 0)
		{
			continue;
		}
		const int32 Id = Out.Basins.Num();
		const double Limit = H[Seed] + ThicknessCm;
		FWeatherFogBasin B;
		B.FloorCm = H[Seed];
		double SumX = 0.0, SumY = 0.0;
		Stack.Reset();
		Stack.Add(Seed);
		Label[Seed] = Id;
		while (Stack.Num() > 0)
		{
			const int32 K = Stack.Pop(EAllowShrinking::No);
			const int32 I = K % N;
			const int32 J = K / N;
			++B.Cells;
			SumX += WorldX(I);
			SumY += WorldY(J);
			B.bContainsCamera |= (K == CameraK);
			const int32 Next[4][2] = { { I + 1, J }, { I - 1, J }, { I, J + 1 }, { I, J - 1 } };
			for (const auto& P : Next)
			{
				if (P[0] < 0 || P[1] < 0 || P[0] >= N || P[1] >= N)
				{
					continue;
				}
				const int32 NK = P[0] + P[1] * N;
				if (Label[NK] < 0 && !IsSea(NK) && H[NK] < Limit)
				{
					Label[NK] = Id;
					Stack.Add(NK);
				}
			}
		}
		B.CenterCm = FVector2D(SumX / B.Cells, SumY / B.Cells);
		// Rayon : celui du disque de meme surface (une case = StepCm x StepCm), agrandi de 30 % et d'une case
		// pour que le bord adouci du volume tombe sur les pentes et pas au milieu du creux.
		double Radius = FMath::Sqrt(B.Cells / PI) * StepCm * 1.3 + StepCm;
		// ... mais il s'arrete avant le premier terrain nettement plus bas que le fond (mer comprise).
		const double TooLowCm = B.FloorCm - 0.15 * ThicknessCm;
		const int32 Reach = FMath::CeilToInt(Radius / StepCm);
		const int32 CI = FMath::Clamp(FMath::RoundToInt((B.CenterCm.X - CameraCm.X) / StepCm) + Half, 0, N - 1);
		const int32 CJ = FMath::Clamp(FMath::RoundToInt((B.CenterCm.Y - CameraCm.Y) / StepCm) + Half, 0, N - 1);
		for (int32 J = FMath::Max(0, CJ - Reach); J <= FMath::Min(N - 1, CJ + Reach); ++J)
		{
			for (int32 I = FMath::Max(0, CI - Reach); I <= FMath::Min(N - 1, CI + Reach); ++I)
			{
				const int32 K = I + J * N;
				if (IsSea(K) || H[K] < TooLowCm)
				{
					const double D = FVector2D::Distance(B.CenterCm, FVector2D(WorldX(I), WorldY(J)));
					Radius = FMath::Min(Radius, D * 0.9);
				}
			}
		}
		B.RadiusCm = Radius;
		Out.Basins.Add(B);
	}

	// 4) Du plus proche au plus lointain de la camera.
	const FVector2D Cam(CameraCm.X, CameraCm.Y);
	Out.Basins.Sort([&Cam](const FWeatherFogBasin& A, const FWeatherFogBasin& B)
		{
			return FVector2D::DistSquared(A.CenterCm, Cam) < FVector2D::DistSquared(B.CenterCm, Cam);
		});
	Out.Ms = (FPlatformTime::Seconds() - T0) * 1000.0;
	Out.bValid = true;
}
