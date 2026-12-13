#include "Weather/WeatherSim.h"

#include "World/FWorldMap.h"
#include "World/FWorldMapClimate.h"
#include "Async/ParallelFor.h"
#include "HAL/PlatformTime.h"

// Espace de noms NOMME : en build unity, plusieurs .cpp partagent une unite de compilation.
namespace WeatherSimDetail
{
	constexpr double Pi = 3.14159265358979323846;
	constexpr double DaySeconds = 86400.0;
	constexpr int32 DaysPerYear = 365;
	constexpr float AirDensity = 1.2f;            // kg/m3 au sol
	constexpr float EarthOmega = 7.292e-5f;       // rotation de la Terre (rad/s)
	constexpr float MinCoriolis = 2.0e-5f;        // pres de l'equateur, le vent geostrophique n'a plus de sens
	constexpr float HeightUnitM = 0.25f;          // champ Height de la carte : unites de 25 cm

	/** Melangeur 64 bits (splitmix64) : tirages reproductibles sans etat. */
	FORCEINLINE uint64 Mix(uint64 X)
	{
		X += 0x9E3779B97F4A7C15ull;
		X = (X ^ (X >> 30)) * 0xBF58476D1CE4E5B9ull;
		X = (X ^ (X >> 27)) * 0x94D049BB133111EBull;
		return X ^ (X >> 31);
	}

	/** Tirage dans [0, 1[ a cle (graine, A, B, C) : le meme partout, a chaque fois. */
	FORCEINLINE float Hash01(uint32 Seed, int64 A, int64 B, int64 C)
	{
		const uint64 H = Mix((uint64)Seed ^ Mix((uint64)A ^ Mix((uint64)B ^ Mix((uint64)C))));
		return (float)(H >> 40) / 16777216.0f;   // 24 bits : assez pour une probabilite
	}

	/** Humidite specifique a saturation (g/kg), formule de Magnus, pression en hPa. */
	FORCEINLINE float QSat(float TempC, float PressureHPa)
	{
		const float Es = 6.112f * FMath::Exp(17.67f * TempC / (TempC + 243.5f));
		return 622.0f * Es / FMath::Max(PressureHPa - 0.378f * Es, 100.0f);
	}

	/** Jour de l'annee 0..364 et heure 0..24 d'un instant (FSimTime 0 = 1er janvier, minuit). */
	FORCEINLINE void DayAndHour(double GameSeconds, int32& OutDay, float& OutHour)
	{
		const double Days = FMath::FloorToDouble(GameSeconds / DaySeconds);
		const int64 D = (int64)Days;
		OutDay = (int32)(((D % DaysPerYear) + DaysPerYear) % DaysPerYear);
		OutHour = (float)((GameSeconds - Days * DaySeconds) / 3600.0);
	}

	/** Part "hiver" de la saison (1 a la mi-janvier, 0 a la mi-juillet, hemisphere nord). */
	FORCEINLINE float WinterWeight(int32 DayOfYear, bool bNorth)
	{
		const float W = 0.5f + 0.5f * FMath::Cos(2.0f * (float)Pi * (float)(DayOfYear - 15) / (float)DaysPerYear);
		return bNorth ? W : 1.0f - W;
	}

	/** Distance au carre du point P au segment [A, B]. */
	FORCEINLINE float SegmentDist2(float PX, float PY, float AX, float AY, float BX, float BY)
	{
		const float DX = BX - AX;
		const float DY = BY - AY;
		const float L2 = FMath::Max(DX * DX + DY * DY, 1.0f);
		const float T = FMath::Clamp(((PX - AX) * DX + (PY - AY) * DY) / L2, 0.0f, 1.0f);
		const float QX = AX + T * DX - PX;
		const float QY = AY + T * DY - PY;
		return QX * QX + QY * QY;
	}

	FORCEINLINE void Normalize2(float& X, float& Y)
	{
		const float L = FMath::Sqrt(X * X + Y * Y);
		if (L > 1.0e-6f)
		{
			X /= L;
			Y /= L;
		}
		else
		{
			X = 1.0f;
			Y = 0.0f;
		}
	}
}

// =====================================================================
//  Initialisation : la grille copie le climat et le relief de la carte
// =====================================================================

bool FWeatherSim::Init(const FWorldMap& Map, const FWeatherSimParams& InParams, int32 WorldSeed, FString& OutError)
{
	using namespace WeatherSimDetail;
	TRACE_CPUPROFILER_EVENT_SCOPE(Weather_Init);
	N = 0;
	if (!Map.IsAllocated())
	{
		OutError = TEXT("carte absente");
		return false;
	}
	Params = InParams;
	Seed = (uint32)(WorldSeed + Params.SeedOffset);
	const FWorldMapParams& MP = Map.GetParams();
	const int32 CellMInt = Params.CellKm * 1000;
	if ((MP.DomainSizeKm % Params.CellKm) != 0 || (CellMInt % MP.MacroCellM) != 0 || (CellMInt % MP.ReliefCellM) != 0)
	{
		OutError = FString::Printf(TEXT("CellKm %d doit diviser le domaine (%d km) et etre un multiple des pas de la carte (%d m, %d m)"),
			Params.CellKm, MP.DomainSizeKm, MP.MacroCellM, MP.ReliefCellM);
		return false;
	}
	const int32 Size = MP.DomainSizeKm / Params.CellKm;
	CellM = (double)CellMInt;
	HalfM = (double)MP.DomainSizeKm * 500.0;
	const int32 Num = Size * Size;
	for (TArray<float>* A : { &ElevM, &Water, &TMean, &TRange, &PrecipYear, &WindU0, &WindV0, &LatDeg, &GradZX, &GradZY, &PSurfHPa,
		&Q, &TAnom, &CloudPrev, &QNext, &TNext, &AccumPrecipMm })
	{
		A->SetNumZeroed(Num);
	}
	Cells.SetNum(Num);
	Surface.SetNum(Num);

	const int32 KM = CellMInt / MP.MacroCellM;           // echantillons macro par cellule et par axe
	const int32 KR = CellMInt / MP.ReliefCellM;          // echantillons de relief par cellule et par axe
	const int32 MacroN = Map.GetSize(EWorldMapGrid::Macro);
	const int32 ReliefN = Map.GetSize(EWorldMapGrid::Relief);
	const float SeaM = (float)Map.GetSeaLevelVox() * (float)Map.GetVoxelSizeCm() / 100.0f;
	const int32 SeaH = Map.GetSeaLevelVox() * Map.GetVoxelSizeCm() / 25;   // niveau de la mer en unites de Height

	// Chaque cellule ne lit que ses propres echantillons : lignes independantes, resultat sans ordre de threads.
	ParallelFor(Size, [&](int32 J)
		{
			for (int32 I = 0; I < Size; ++I)
			{
				const int32 Idx = I + J * Size;
				// Climat : moyenne des echantillons macro de la cellule.
				double SumT = 0.0, SumR = 0.0, SumP = 0.0, SumU = 0.0, SumV = 0.0;
				int32 Count = 0;
				for (int32 B = 0; B < KM; ++B)
				{
					for (int32 A = 0; A < KM; ++A)
					{
						const int32 MI = FMath::Min(I * KM + A, MacroN - 1);
						const int32 MJ = FMath::Min(J * KM + B, MacroN - 1);
						SumT += Map.GetValue(EWorldMapField::Temperature, MI, MJ) / 100.0;
						SumR += Map.GetValue(EWorldMapField::TemperatureRange, MI, MJ) * 0.25;
						SumP += Map.GetValue(EWorldMapField::Precipitation, MI, MJ);
						// Vent dominant : direction VERS laquelle il souffle, 256 = un tour, 0 = est, sens trigonometrique.
						const double Angle = Map.GetValue(EWorldMapField::WindDir, MI, MJ) * (2.0 * Pi / 256.0);
						const double Speed = Map.GetValue(EWorldMapField::WindSpeed, MI, MJ) * 0.25;
						SumU += FMath::Cos(Angle) * Speed;
						SumV += FMath::Sin(Angle) * Speed;
						++Count;
					}
				}
				TMean[Idx] = (float)(SumT / Count);
				TRange[Idx] = (float)(SumR / Count);
				PrecipYear[Idx] = (float)(SumP / Count);
				WindU0[Idx] = (float)(SumU / Count);
				WindV0[Idx] = (float)(SumV / Count);

				// Relief : altitude moyenne (la mer et les lacs comptent au niveau de l'eau) et part d'eau.
				double SumZ = 0.0;
				int32 WaterCount = 0;
				for (int32 B = 0; B < KR; ++B)
				{
					for (int32 A = 0; A < KR; ++A)
					{
						const int32 RI = FMath::Min(I * KR + A, ReliefN - 1);
						const int32 RJ = FMath::Min(J * KR + B, ReliefN - 1);
						const int32 H = Map.GetValue(EWorldMapField::Height, RI, RJ);
						const bool bWater = H < SeaH || Map.GetValue(EWorldMapField::LakeId, RI, RJ) != 0;
						WaterCount += bWater ? 1 : 0;
						SumZ += FMath::Max((float)H * HeightUnitM, SeaM) - SeaM;
					}
				}
				ElevM[Idx] = (float)(SumZ / (KR * KR));
				Water[Idx] = (float)WaterCount / (float)(KR * KR);
				PSurfHPa[Idx] = 1013.0f * FMath::Exp(-ElevM[Idx] / 8400.0f);

				const double YM = -HalfM + (J + 0.5) * CellM;
				LatDeg[Idx] = FWorldMapClimate::LatitudeCentiDegAt(MP, (int64)YM) / 100.0f;
			}
		});

	// Pente du sol (differences centrees) : sert a l'ascendance orographique.
	double MeanU = 0.0, MeanV = 0.0;
	for (int32 J = 0; J < Size; ++J)
	{
		for (int32 I = 0; I < Size; ++I)
		{
			const int32 Idx = I + J * Size;
			const int32 I0 = FMath::Max(I - 1, 0), I1 = FMath::Min(I + 1, Size - 1);
			const int32 J0 = FMath::Max(J - 1, 0), J1 = FMath::Min(J + 1, Size - 1);
			GradZX[Idx] = (ElevM[I1 + J * Size] - ElevM[I0 + J * Size]) / (float)((I1 - I0) * CellM);
			GradZY[Idx] = (ElevM[I + J1 * Size] - ElevM[I + J0 * Size]) / (float)((J1 - J0) * CellM);
			MeanU += WindU0[Idx];
			MeanV += WindV0[Idx];
		}
	}
	// Les systemes suivent le vent dominant MOYEN du domaine, plus rapide en altitude qu'au sol (x2).
	SteerX = (float)(MeanU / Num);
	SteerY = (float)(MeanV / Num);
	const float SteerSpeed = FMath::Max(2.0f * FMath::Sqrt(SteerX * SteerX + SteerY * SteerY), Params.MinSteeringMs);
	Normalize2(SteerX, SteerY);
	SteerX *= SteerSpeed;
	SteerY *= SteerSpeed;

	N = Size;
	LastTime = 0.0;
	return true;
}

// =====================================================================
//  Systemes de pression : fonction pure du temps
// =====================================================================

void FWeatherSim::SpawnSlot(int64 Hour, bool bLow, double GameSeconds)
{
	using namespace WeatherSimDetail;
	const int64 Kind = bLow ? 0 : 1;
	int32 BirthDay = 0;
	float BirthHour = 0.0f;
	DayAndHour((double)Hour * 3600.0, BirthDay, BirthHour);
	const bool bNorth = LatDeg.Num() > 0 && LatDeg[(N / 2) + (N / 2) * N] >= 0.0f;
	const float W = WinterWeight(BirthDay, bNorth);
	const float PerDay = bLow ? FMath::Lerp(Params.LowsPerDaySummer, Params.LowsPerDayWinter, W)
		: FMath::Lerp(Params.HighsPerDaySummer, Params.HighsPerDayWinter, W);
	// Une chance par heure de jeu : PerDay / 24.
	if (Hash01(Seed, Hour, Kind, 0) >= PerDay / 24.0f)
	{
		return;
	}
	const double Born = (double)Hour * 3600.0 + Hash01(Seed, Hour, Kind, 1) * 3600.0;
	const float LifeDays = bLow ? FMath::Lerp(Params.LowLifeDaysMin, Params.LowLifeDaysMax, Hash01(Seed, Hour, Kind, 2))
		: FMath::Lerp(Params.HighLifeDaysMin, Params.HighLifeDaysMax, Hash01(Seed, Hour, Kind, 2));
	const double Age = GameSeconds - Born;
	if (Age < 0.0 || Age > (double)LifeDays * DaySeconds)
	{
		return;   // pas encore ne, ou deja mort
	}

	FWeatherSystem S;
	S.Id = Hour * 4 + Kind;
	S.bLow = bLow;
	S.LifeDays = LifeDays;
	S.AgeDays = (float)(Age / DaySeconds);
	S.RadiusM = 1000.0f * (bLow ? FMath::Lerp(Params.LowRadiusMinKm, Params.LowRadiusMaxKm, Hash01(Seed, Hour, Kind, 3))
		: FMath::Lerp(Params.HighRadiusMinKm, Params.HighRadiusMaxKm, Hash01(Seed, Hour, Kind, 3)));
	S.StrengthHPa = bLow ? -FMath::Lerp(Params.LowDepthMinHPa, Params.LowDepthMaxHPa, Hash01(Seed, Hour, Kind, 4))
		: FMath::Lerp(Params.HighStrengthMinHPa, Params.HighStrengthMaxHPa, Hash01(Seed, Hour, Kind, 4));

	// Deplacement : le vent dominant moyen, devie de +-20 degres, vitesse 80 a 120 % ; les anticyclones a moitie.
	const float Turn = (Hash01(Seed, Hour, Kind, 5) - 0.5f) * (40.0f * (float)Pi / 180.0f);
	const float SpeedScale = (0.8f + 0.4f * Hash01(Seed, Hour, Kind, 6)) * (bLow ? 1.0f : 0.5f);
	S.VelX = (SteerX * FMath::Cos(Turn) - SteerY * FMath::Sin(Turn)) * SpeedScale;
	S.VelY = (SteerX * FMath::Sin(Turn) + SteerY * FMath::Cos(Turn)) * SpeedScale;

	// Position : a mi-vie, le systeme passe par un point tire dans le domaine. Sa maturite tombe donc sur
	// le monde au lieu de se produire au large, et on deduit sa position a tout instant.
	const double MidX = (Hash01(Seed, Hour, Kind, 7) * 2.0 - 1.0) * HalfM * 0.9;
	const double MidY = (Hash01(Seed, Hour, Kind, 8) * 2.0 - 1.0) * HalfM * 0.9;
	const double SinceMid = Age - 0.5 * (double)LifeDays * DaySeconds;
	S.XM = MidX + S.VelX * SinceMid;
	S.YM = MidY + S.VelY * SinceMid;

	// Enveloppe : se creuse pendant le premier quart de sa vie, se comble pendant les 40 derniers pour cent.
	const float A = S.AgeDays / LifeDays;
	const float Rise = FMath::Clamp(A / 0.25f, 0.0f, 1.0f);
	const float Fall = FMath::Clamp((1.0f - A) / 0.4f, 0.0f, 1.0f);
	S.Envelope = Rise * Rise * (3.0f - 2.0f * Rise) * Fall * Fall * (3.0f - 2.0f * Fall);
	Systems.Add(S);
}

void FWeatherSim::RebuildSystems(double GameSeconds)
{
	using namespace WeatherSimDetail;
	Systems.Reset();
	const int64 HourNow = (int64)FMath::FloorToDouble(GameSeconds / 3600.0);
	const int64 Window = (int64)(FMath::Max(Params.LowLifeDaysMax, Params.HighLifeDaysMax) * 24.0f) + 2;
	// Ordre FIXE (heures croissantes, depression puis anticyclone) : meme liste a chaque reconstruction.
	for (int64 H = HourNow - Window; H <= HourNow; ++H)
	{
		SpawnSlot(H, true, GameSeconds);
		SpawnSlot(H, false, GameSeconds);
	}
	// Systemes poses a la main : meme deplacement, meme enveloppe ; oublies une fois morts.
	for (int32 K = Forced.Num() - 1; K >= 0; --K)
	{
		FWeatherSystem S = Forced[K];
		const double Age = GameSeconds - S.BornSeconds;
		if (Age > (double)S.LifeDays * DaySeconds)
		{
			Forced.RemoveAt(K);
			continue;
		}
		const double Clamped = FMath::Max(Age, 0.0);
		S.XM += S.VelX * Clamped;
		S.YM += S.VelY * Clamped;
		S.AgeDays = (float)(Clamped / DaySeconds);
		const float A = S.AgeDays / S.LifeDays;
		const float Rise = FMath::Clamp(A / 0.1f, 0.0f, 1.0f);   // pleine force presque tout de suite : on veut la voir
		const float Fall = FMath::Clamp((1.0f - A) / 0.3f, 0.0f, 1.0f);
		S.Envelope = Rise * Fall;
		Systems.Add(S);
	}
}

void FWeatherSim::AddForcedSystem(bool bLow, double XM, double YM, float StrengthHPa, float RadiusKm, float LifeDays)
{
	FWeatherSystem S;
	S.Id = -1 - Forced.Num();
	S.bLow = bLow;
	S.bForced = true;
	S.XM = XM;
	S.YM = YM;
	S.VelX = SteerX * (bLow ? 1.0f : 0.5f);
	S.VelY = SteerY * (bLow ? 1.0f : 0.5f);
	S.RadiusM = RadiusKm * 1000.0f;
	S.StrengthHPa = bLow ? -FMath::Abs(StrengthHPa) : FMath::Abs(StrengthHPa);
	S.LifeDays = FMath::Max(LifeDays, 0.1f);
	S.BornSeconds = LastTime;   // instant de naissance (voir RebuildSystems)
	Forced.Add(S);
}

// =====================================================================
//  Temps
// =====================================================================

float FWeatherSim::ClimateTemp(int32 Idx, int32 DayOfYear, float HourOfDay, float Cloud) const
{
	using namespace WeatherSimDetail;
	// Saison : maximum vers le 19 juillet dans l'hemisphere nord (un mois apres le solstice), 17 janvier au sud.
	const float PeakDay = LatDeg[Idx] >= 0.0f ? 200.0f : 17.0f;
	const float Season = 0.5f * TRange[Idx] * FMath::Cos(2.0f * (float)Pi * ((float)DayOfYear - PeakDay) / (float)DaysPerYear);
	// Jour et nuit : maximum vers 15 h. Fort sur les terres par ciel clair, faible sur la mer et sous les nuages.
	const float Amplitude = FMath::Lerp(5.5f, 0.8f, Water[Idx]) * (1.0f - 0.6f * Cloud);
	const float Diurnal = Amplitude * FMath::Cos(2.0f * (float)Pi * (HourOfDay - 15.0f) / 24.0f);
	return TMean[Idx] + Season + Diurnal;
}

void FWeatherSim::StartAt(double GameSeconds)
{
	using namespace WeatherSimDetail;
	if (!IsReady())
	{
		return;
	}
	const double StepSec = (double)Params.StepGameMinutes * 60.0;
	const double Target = FMath::FloorToDouble(GameSeconds / StepSec) * StepSec;
	const double Start = Target - (double)Params.SpinUpGameHours * 3600.0;

	// Etat de depart : air a 75 % d'humidite (85 % sur l'eau) a la temperature normale, aucun ecart de temperature.
	int32 Day = 0;
	float Hour = 0.0f;
	DayAndHour(Start, Day, Hour);
	for (int32 Idx = 0; Idx < N * N; ++Idx)
	{
		const float T = ClimateTemp(Idx, Day, Hour, 0.5f);
		Q[Idx] = FMath::Lerp(0.75f, 0.85f, Water[Idx]) * QSat(T, PSurfHPa[Idx]);
		TAnom[Idx] = 0.0f;
		CloudPrev[Idx] = 0.5f;
		Cells[Idx] = FWeatherCell();
		Cells[Idx].WindU = WindU0[Idx];
		Cells[Idx].WindV = WindV0[Idx];
	}
	// Phase 5 : le sol, la neige, la glace et les cultures ont une memoire de plusieurs mois. On les reconstitue
	// en rejouant le climat moyen des mois passes (sans meteo), puis la mise en route ci-dessous les fait vivre.
	const double TSpin = FPlatformTime::Seconds();
	SpinUpSurface(Start);
	SurfaceSpinUpMs = (FPlatformTime::Seconds() - TSpin) * 1000.0;
	LastTime = Start;
	// Mise en route a pas de 30 min (le transport est stable a tout pas : il remonte le vent, voir Step).
	while (LastTime < Target - 1.0)
	{
		Step(FMath::Min(1800.0, Target - LastTime));
	}
	LastTime = Target;
	ResetAccumulation();
}

int32 FWeatherSim::AdvanceTo(double GameSeconds, int32 MaxSteps)
{
	if (!IsReady())
	{
		return 0;
	}
	const double StepSec = (double)Params.StepGameMinutes * 60.0;
	const int64 Needed = (int64)FMath::FloorToDouble((GameSeconds - LastTime) / StepSec);
	if (Needed <= 0)
	{
		return 0;   // pas encore l'heure (ou retour en arriere : on attend que l'horloge nous rattrape)
	}
	if (Needed > MaxSteps)
	{
		StartAt(GameSeconds);   // gros saut de l'horloge : on repart de l'instant demande
		return 1;
	}
	for (int64 K = 0; K < Needed; ++K)
	{
		Step(StepSec);
	}
	return (int32)Needed;
}

void FWeatherSim::ResetAccumulation()
{
	for (float& V : AccumPrecipMm)
	{
		V = 0.0f;
	}
}

float FWeatherSim::SampleBilinear(const TArray<float>& Field, double FX, double FY, float Outside, bool& bOutside) const
{
	// Hors de la grille : l'air vient de l'exterieur du domaine, avec la valeur Outside.
	bOutside = FX < 0.0 || FY < 0.0 || FX > (double)(N - 1) || FY > (double)(N - 1);
	if (bOutside)
	{
		return Outside;
	}
	const int32 X0 = FMath::Min((int32)FX, N - 2);
	const int32 Y0 = FMath::Min((int32)FY, N - 2);
	const float TX = (float)(FX - X0);
	const float TY = (float)(FY - Y0);
	const float A = FMath::Lerp(Field[X0 + Y0 * N], Field[X0 + 1 + Y0 * N], TX);
	const float B = FMath::Lerp(Field[X0 + (Y0 + 1) * N], Field[X0 + 1 + (Y0 + 1) * N], TX);
	return FMath::Lerp(A, B, TY);
}

// =====================================================================
//  Un pas
// =====================================================================

void FWeatherSim::Step(double StepSeconds)
{
	using namespace WeatherSimDetail;
	TRACE_CPUPROFILER_EVENT_SCOPE(Weather_Step);
	if (!IsReady() || StepSeconds <= 0.0)
	{
		return;
	}
	const double T0 = FPlatformTime::Seconds();
	const double Now = LastTime + StepSeconds;
	const float Hours = (float)(StepSeconds / 3600.0);
	int32 Day = 0;
	float Hour = 0.0f;
	DayAndHour(Now, Day, Hour);
	RebuildSystems(Now);
	const int64 StormBlock = (int64)FMath::FloorToDouble(Now / 10800.0);   // les cellules d'orage changent toutes les 3 h
	const bool bNorth = LatDeg[(N / 2) + (N / 2) * N] >= 0.0f;
	const float Winter = WinterWeight(Day, bNorth);

	// 1) Transport : chaque cellule va chercher l'air la ou il etait il y a StepSeconds (on remonte le vent du
	//    pas precedent). Stable quel que soit le pas, meme si le vent franchit plusieurs cellules.
	ParallelFor(N, [&](int32 J)
		{
			for (int32 I = 0; I < N; ++I)
			{
				const int32 Idx = I + J * N;
				const FWeatherCell& C = Cells[Idx];
				const double FX = (double)I - (double)C.WindU * StepSeconds / CellM;
				const double FY = (double)J - (double)C.WindV * StepSeconds / CellM;
				// Air venu du large : humidite "normale" d'une masse d'air oceanique a la temperature du bord.
				const float Inflow = 0.8f * QSat(ClimateTemp(Idx, Day, Hour, 0.5f), PSurfHPa[Idx]);
				bool bOut = false;
				QNext[Idx] = SampleBilinear(Q, FX, FY, Inflow, bOut);
				TNext[Idx] = SampleBilinear(TAnom, FX, FY, 0.0f, bOut);
			}
		});
	Swap(Q, QNext);
	Swap(TAnom, TNext);

	// 2) Physique, cellule par cellule (aucune ne lit sa voisine : resultat independant de l'ordre des threads).
	const TArray<FWeatherSystem>& Sys = Systems;
	ParallelFor(N, [&](int32 J)
		{
			const float YM = (float)(-HalfM + (J + 0.5) * CellM);
			for (int32 I = 0; I < N; ++I)
			{
				const int32 Idx = I + J * N;
				const float XM = (float)(-HalfM + (I + 0.5) * CellM);
				const float Lat = LatDeg[Idx];
				const float EqX = 0.0f;
				const float EqY = Lat >= 0.0f ? -1.0f : 1.0f;   // direction de l'equateur

				// --- Systemes : pression, gradient, ascendance des depressions et des fronts, masses d'air ---
				float P = 0.0f, GX = 0.0f, GY = 0.0f, LowSum = 0.0f, HighSum = 0.0f, FrontLift = 0.0f, ColdFront = 0.0f, TTarget = 0.0f;
				for (const FWeatherSystem& S : Sys)
				{
					const float DX = XM - (float)S.XM;
					const float DY = YM - (float)S.YM;
					const float R2 = S.RadiusM * S.RadiusM;
					const float D2 = DX * DX + DY * DY;
					if (D2 > 9.0f * R2)
					{
						continue;   // au-dela de 3 rayons, la gaussienne vaut moins de 1/8000
					}
					const float G = FMath::Exp(-D2 / R2);
					const float V = S.StrengthHPa * S.Envelope * G;
					P += V;
					GX += V * (-2.0f * DX / R2);   // derivee de la gaussienne (hPa/m)
					GY += V * (-2.0f * DY / R2);
					if (S.bLow)
					{
						LowSum += V;
						// Fronts : le froid, etroit et actif, part vers l'equateur et en arriere ; le chaud, large, vers l'avant.
						float FX = S.VelX, FY = S.VelY;
						Normalize2(FX, FY);
						const float Force = S.Envelope * FMath::Clamp(-S.StrengthHPa / 20.0f, 0.0f, 1.5f);
						float CX = EqX - 0.6f * FX, CY = EqY - 0.6f * FY;
						Normalize2(CX, CY);
						const float ColdW = 0.15f * S.RadiusM;
						const float DCold = SegmentDist2(XM, YM, (float)S.XM, (float)S.YM,
							(float)S.XM + 1.6f * S.RadiusM * CX, (float)S.YM + 1.6f * S.RadiusM * CY);
						const float Cold = Force * FMath::Exp(-DCold / (ColdW * ColdW));
						float WX = FX + 0.5f * EqX, WY = FY + 0.5f * EqY;
						Normalize2(WX, WY);
						const float WarmW = 0.3f * S.RadiusM;
						const float DWarm = SegmentDist2(XM, YM, (float)S.XM, (float)S.YM,
							(float)S.XM + 1.1f * S.RadiusM * WX, (float)S.YM + 1.1f * S.RadiusM * WY);
						FrontLift += Cold + 0.6f * Force * FMath::Exp(-DWarm / (WarmW * WarmW));
						ColdFront += Cold;
						// Masses d'air : secteur chaud entre les deux fronts (cote equateur, a l'avant du front froid),
						// air froid derriere le front froid, air frais du cote du pole.
						const float A = (DX * FX + DY * FY) / S.RadiusM;
						const float B = (DX * EqX + DY * EqY) / S.RadiusM;
						const float GW = FMath::Exp(-D2 / (1.69f * R2));
						TTarget += Force * GW * (B > 0.0f ? (A > -0.2f ? 3.0f : -3.0f) : -1.5f);
					}
					else
					{
						HighSum += V;
						// Anticyclone : ciel clair, donc froid en hiver et chaud en ete sur les terres.
						TTarget += S.Envelope * G * (S.StrengthHPa / 12.0f) * (1.0f - Water[Idx]) * (2.0f - 4.0f * Winter);
					}
				}

				// --- Vent : dominant + geostrophique reduit, devie vers les basses pressions ---
				const float F = 2.0f * EarthOmega * FMath::Sin(Lat * (float)Pi / 180.0f);
				const float FSafe = F >= 0.0f ? FMath::Max(F, MinCoriolis) : FMath::Min(F, -MinCoriolis);
				const float UG = -GY * 100.0f / (AirDensity * FSafe);   // hPa/m -> Pa/m : x 100
				const float VG = GX * 100.0f / (AirDensity * FSafe);
				const float Angle = (FSafe > 0.0f ? 1.0f : -1.0f) * Params.InflowAngleDeg * (float)Pi / 180.0f;
				float U = WindU0[Idx] + Params.SurfaceWindFactor * (UG * FMath::Cos(Angle) - VG * FMath::Sin(Angle));
				float V = WindV0[Idx] + Params.SurfaceWindFactor * (UG * FMath::Sin(Angle) + VG * FMath::Cos(Angle));
				const float Speed = FMath::Sqrt(U * U + V * V);
				if (Speed > Params.MaxWindMs)
				{
					U *= Params.MaxWindMs / Speed;
					V *= Params.MaxWindMs / Speed;
				}

				// --- Ascendance : depressions (convergence), anticyclones (subsidence), fronts, relief ---
				const float Synoptic = 0.6f * FMath::Clamp(-LowSum / 20.0f, 0.0f, 1.0f) - 0.6f * FMath::Clamp(HighSum / 12.0f, 0.0f, 1.0f);
				const float Vertical = U * GradZX[Idx] + V * GradZY[Idx];            // m/s vers le haut
				const float Orographic = FMath::Clamp(Vertical / Params.OrographicLiftMs, -1.0f, 1.5f);
				const float Lift = FMath::Clamp(Synoptic + FrontLift + Orographic, -1.0f, 2.5f);

				// --- Temperature : normale de la saison et de l'heure + masse d'air (qui rejoint sa cible en 12 h) ---
				TAnom[Idx] += (TTarget - TAnom[Idx]) * FMath::Min(1.0f, Hours / 12.0f);
				const float TAir = ClimateTemp(Idx, Day, Hour, CloudPrev[Idx]) + TAnom[Idx];
				const float Ps = PSurfHPa[Idx];
				const float QsAir = QSat(TAir, Ps);

				// --- Evaporation : la mer vers 85 %, les terres vers une humidite qui suit leur pluie annuelle ---
				const float WaterPart = Water[Idx];
				const float PeakDay = Lat >= 0.0f ? 245.0f : 62.0f;   // la mer est la plus chaude 6 semaines apres l'air
				const float TSea = TMean[Idx] + 0.25f * TRange[Idx] * FMath::Cos(2.0f * (float)Pi * ((float)Day - PeakDay) / (float)DaysPerYear);
				const float LandRH = FMath::Clamp(0.35f + PrecipYear[Idx] / 2500.0f, 0.35f, 0.8f);
				const float Target = FMath::Lerp(LandRH * QsAir, 0.85f * QSat(TSea, Ps), WaterPart);
				const float Tau = FMath::Lerp(Params.LandEvapHours, Params.SeaEvapHours, WaterPart);
				float Qc = Q[Idx];
				if (Target > Qc)
				{
					Qc += (Target - Qc) * FMath::Min(1.0f, Hours / Tau);
				}

				// --- Convergence : une depression aspire l'air humide de toute sa region. Une cellule de 4 km ne voit
				//     pas ce flux ; on l'ajoute la ou les systemes font monter l'air (pas sur le relief : la, c'est
				//     le vent lui-meme qui apporte l'humidite, deja transportee plus haut). Sans lui, un front ne
				//     donnait qu'une averse avant de s'epuiser.
				const float SystemLift = FMath::Max(0.0f, Synoptic + FrontLift);
				Qc += Params.FrontMoistureGkgH * SystemLift * Hours;

				// --- Condensation : l'air qui monte se refroidit ; celui qui descend se rechauffe et s'asseche ---
				// Temperature de la JOURNEE (sans le cycle jour-nuit) : la pluie se forme dans toute la colonne d'air,
				// pas dans les quelques metres refroidis la nuit au ras du sol (ceux-la font la rosee et le brouillard,
				// phase 4). Sans ce choix, chaque nuit claire faisait pleuvoir.
				const float TDay = ClimateTemp(Idx, Day, 15.0f - 6.0f, 1.0f) + TAnom[Idx];   // 9 h : la moyenne du cycle
				const float QsLift = QSat(TDay - Params.LiftCoolingC * Lift, Ps);
				float PrecipMmH = 0.0f;
				if (Qc > QsLift)
				{
					const float Dq = (Qc - QsLift) * FMath::Min(1.0f, Hours / Params.CondensationHours);
					Qc -= Dq;
					// Sans ascendance, l'eau condensee reste en nuage bas (stratus) : il ne pleut que si l'air monte.
					PrecipMmH += Dq * Params.PrecipMmPerGkg / Hours * FMath::Clamp(Lift / Params.RainLiftMin, 0.0f, 1.0f);
				}

				// --- Orages : air chaud et humide l'apres-midi sur les terres, ou front froid sur de l'air doux ---
				const float Afternoon = FMath::Clamp(1.5f * FMath::Cos(2.0f * (float)Pi * (Hour - 16.0f) / 24.0f) - 0.3f, 0.0f, 1.0f);
				// Humidite : on juge l'air de la journee (le matin), pas l'apres-midi ou la chaleur fait baisser l'humidite relative.
				const float RHDay = FMath::Clamp(Qc / QSat(TDay, Ps), 0.0f, 1.0f);
				const float Instability = FMath::Clamp((TAir - Params.StormMinTempC) / 8.0f, 0.0f, 1.5f)
					* FMath::Clamp((RHDay - 0.45f) / 0.3f, 0.0f, 1.0f) * Afternoon * (1.0f - WaterPart)
					+ 0.5f * ColdFront * FMath::Clamp((TAir - 12.0f) / 8.0f, 0.0f, 1.0f);
				float Storm = 0.0f;
				// Les orages sont epars : une "case" de 12 km tire sa chance toutes les 3 h.
				if (Instability > 0.3f && Hash01(Seed, StormBlock, I / 3, J / 3 + 100000) < 0.35f * Instability)
				{
					Storm = FMath::Clamp(Instability, 0.0f, 1.0f);
					const float Available = FMath::Max(0.0f, Qc - 0.5f * QsAir);
					const float Dq = FMath::Min(Params.StormPrecipMmH * Storm * Hours / Params.PrecipMmPerGkg, Available);
					Qc -= Dq;
					PrecipMmH += Dq * Params.PrecipMmPerGkg / Hours;
				}
				Q[Idx] = FMath::Max(Qc, 0.05f);

				// --- Nuages : l'air (souleve) approche de la saturation ; toujours couvert quand il pleut ---
				float Cloud = FMath::Clamp((Qc / QsLift - 0.75f) / 0.25f, 0.0f, 1.0f);
				if (PrecipMmH > 0.1f)
				{
					Cloud = FMath::Max(Cloud, 0.9f);
				}
				if (Storm > 0.0f)
				{
					Cloud = 1.0f;
				}
				CloudPrev[Idx] = Cloud;

				FWeatherCell& Out = Cells[Idx];
				Out.TempC = TAir;
				Out.Humidity = FMath::Clamp(Qc / QsAir, 0.0f, 1.0f);
				Out.Cloud = Cloud;
				Out.PrecipMmH = PrecipMmH;
				Out.Snow = FMath::Clamp((Params.SnowBelowC + 1.5f - TAir) / 1.5f, 0.0f, 1.0f);
				Out.Storm = Storm;
				Out.WindU = U;
				Out.WindV = V;
				Out.PressureHPa = P;
				Out.Lift = Lift;
				AccumPrecipMm[Idx] += PrecipMmH * Hours;
			}
		});

	// 2b) Phase 5 : le sol et la saison suivent la meteo de ce pas (neige, fonte, sol, rivieres, glace, cultures).
	const double TSurf = FPlatformTime::Seconds();
	StepSurface(Now, StepSeconds);
	const double SurfaceMs = (FPlatformTime::Seconds() - TSurf) * 1000.0;

	// 3) Statistiques (sequentiel, ordre fixe).
	double SumCloud = 0.0;
	int32 Land = 0, Raining = 0, Storms = 0;
	float MaxP = 0.0f;
	for (int32 Idx = 0; Idx < N * N; ++Idx)
	{
		const FWeatherCell& C = Cells[Idx];
		SumCloud += C.Cloud;
		MaxP = FMath::Max(MaxP, C.PrecipMmH);
		Storms += C.Storm > 0.0f ? 1 : 0;
		if (Water[Idx] < 0.5f)
		{
			++Land;
			Raining += C.PrecipMmH > 0.1f ? 1 : 0;
		}
	}
	LastTime = Now;
	Stats.Ms = (FPlatformTime::Seconds() - T0) * 1000.0;
	Stats.SurfaceMs = SurfaceMs;
	Stats.Systems = Systems.Num();
	Stats.MeanCloud = (float)(SumCloud / (N * N));
	Stats.RainingPct = Land > 0 ? 100.0f * Raining / Land : 0.0f;
	Stats.MaxPrecipMmH = MaxP;
	Stats.StormCells = Storms;
}

// =====================================================================
//  Lecture
// =====================================================================

FIntPoint FWeatherSim::CellAt(double XM, double YM) const
{
	const int32 I = FMath::Clamp((int32)FMath::FloorToDouble((XM + HalfM) / CellM), 0, FMath::Max(N - 1, 0));
	const int32 J = FMath::Clamp((int32)FMath::FloorToDouble((YM + HalfM) / CellM), 0, FMath::Max(N - 1, 0));
	return FIntPoint(I, J);
}

FWeatherCell FWeatherSim::GetCell(int32 I, int32 J) const
{
	if (!IsReady())
	{
		return FWeatherCell();
	}
	return Cells[FMath::Clamp(I, 0, N - 1) + FMath::Clamp(J, 0, N - 1) * N];
}

float FWeatherSim::GetElevationM(int32 I, int32 J) const
{
	return IsReady() ? ElevM[FMath::Clamp(I, 0, N - 1) + FMath::Clamp(J, 0, N - 1) * N] : 0.0f;
}

float FWeatherSim::GetWaterFraction(int32 I, int32 J) const
{
	return IsReady() ? Water[FMath::Clamp(I, 0, N - 1) + FMath::Clamp(J, 0, N - 1) * N] : 0.0f;
}

float FWeatherSim::GetMapAnnualPrecipMm(int32 I, int32 J) const
{
	return IsReady() ? PrecipYear[FMath::Clamp(I, 0, N - 1) + FMath::Clamp(J, 0, N - 1) * N] : 0.0f;
}

float FWeatherSim::GetClimateTempC(int32 I, int32 J) const
{
	using namespace WeatherSimDetail;
	if (!IsReady())
	{
		return 0.0f;
	}
	int32 Day = 0;
	float Hour = 0.0f;
	DayAndHour(LastTime, Day, Hour);
	const int32 Idx = FMath::Clamp(I, 0, N - 1) + FMath::Clamp(J, 0, N - 1) * N;
	return ClimateTemp(Idx, Day, Hour, CloudPrev[Idx]);
}
