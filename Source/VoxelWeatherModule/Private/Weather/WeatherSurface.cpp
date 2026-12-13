// =====================================================================
//  Modele de surface (mission meteo, phase 5) : ce que la meteo laisse au sol, d'un pas a l'autre.
//  Partie de FWeatherSim (meme grille, memes cellules de 4 km), sur le SERVEUR seulement.
//
//  Par cellule, chaque pas de simulation (10 min de jeu) :
//    - Neige au sol : la neige qui tombe s'accumule (en mm d'eau), fond au-dessus de 0 C (degres-jours) et
//      sous la pluie ; elle se tasse en vieillissant (densite 0,10 -> 0,35), ce qui donne son epaisseur.
//    - Sol : un reservoir de SoilCapacityMm. La pluie et la fonte le remplissent, l'evaporation le vide ;
//      ce qui deborde (et une part quand il est deja humide, ou gele) ruisselle.
//    - Rivieres : le ruissellement passe par un reservoir lineaire de RunoffDays jours (le temps de rejoindre
//      les rivieres). Son debit, divise par le debit moyen de la cellule, donne FlowFactor :
//      crue de printemps quand la neige fond sur un sol gele, etiage a la fin d'un ete sec.
//    - Glace des lacs : loi de Stefan (epaisseur^2 proportionnelle aux degres-jours de gel), fonte au-dessus de 0.
//    - Vegetation : vigueur qui suit la temperature des 10 derniers jours et l'eau du sol ; jaunissement en
//      automne (et en secheresse).
//    - Cultures : semis au printemps, croissance en degres-jours, recolte a maturite (ou au plus tard a
//      l'automne). Le rendement tient compte de l'eau, du gel, des inondations et de la grele.
//
//  Calcul en flottants, comme la meteo : decide par le serveur seul, deterministe sur une machine.
// =====================================================================

#include "Weather/WeatherSim.h"
#include "Async/ParallelFor.h"

namespace WeatherSurfaceDetail
{
	constexpr double DaySeconds = 86400.0;
	constexpr int32 DaysPerYear = 365;

	/** 0 sous A, 1 au-dessus de B, transition douce. */
	FORCEINLINE float Smooth(float A, float B, float X)
	{
		return FMath::SmoothStep(A, B, X);
	}

	/** Jour depuis l'an 0 (peut etre negatif avant), et jour de l'annee 0..364. */
	FORCEINLINE void Days(double GameSeconds, int64& OutAbsDay, int32& OutDayOfYear)
	{
		OutAbsDay = (int64)FMath::FloorToDouble(GameSeconds / DaySeconds);
		OutDayOfYear = (int32)(((OutAbsDay % DaysPerYear) + DaysPerYear) % DaysPerYear);
	}

	/**
	 * Jour "de saison" : le jour de l'annee dans l'hemisphere nord, decale d'une demi-annee au sud. Ainsi
	 * 0..90 = hiver-debut du printemps, 172 = solstice d'ete, 265 = equinoxe d'automne, partout.
	 */
	FORCEINLINE int32 SeasonDay(int32 DayOfYear, float LatDeg)
	{
		return LatDeg >= 0.0f ? DayOfYear : (DayOfYear + 182) % DaysPerYear;
	}

	/** Densite de la neige (g/cm3) selon son age : 0,10 fraiche, 0,35 apres quelques semaines. */
	FORCEINLINE float SnowDensity(float AgeDays)
	{
		return 0.10f + 0.25f * (1.0f - FMath::Exp(-AgeDays / 8.0f));
	}
}

const FWeatherSurfaceCell& FWeatherSim::GetSurface(int32 I, int32 J) const
{
	static const FWeatherSurfaceCell Empty;
	if (!IsReady() || Surface.Num() != N * N)
	{
		return Empty;
	}
	return Surface[FMath::Clamp(I, 0, N - 1) + FMath::Clamp(J, 0, N - 1) * N];
}

float WeatherSurface::SnowDepthCm(const FWeatherSurfaceCell& S)
{
	return S.SnowWaterMm > 0.0f ? (S.SnowWaterMm / 10.0f) / WeatherSurfaceDetail::SnowDensity(S.SnowAgeDays) : 0.0f;
}

void FWeatherSim::StepSurfaceCell(int32 Idx, const FWeatherSurfaceInput& In, bool& bOutHarvested)
{
	FWeatherSurfaceSite Site;
	Site.ElevM = ElevM[Idx];
	Site.Water = Water[Idx];
	Site.TMeanC = TMean[Idx];
	Site.PrecipYearMm = PrecipYear[Idx];
	WeatherSurface::StepCell(Surface[Idx], Site, Params, In, bOutHarvested);
}

void WeatherSurface::StepCell(FWeatherSurfaceCell& S, const FWeatherSurfaceSite& Site, const FWeatherSimParams& Params, const FWeatherSurfaceInput& In, bool& bOutHarvested)
{
	using namespace WeatherSurfaceDetail;
	// Noms courts : la suite se lit comme les formules.
	const float TempC = In.TempC;
	const float RainMm = In.RainMm;
	const float SnowMm = In.SnowMm;
	const float Cloud = In.Cloud;
	const float Storm = In.Storm;
	const float DtDays = In.DtDays;
	const int32 Season = In.SeasonDay;
	bOutHarvested = false;
	const bool bSea = Site.ElevM <= 0.0f;          // la grille met 0 m sur la mer
	const bool bMostlyWater = Site.Water > 0.5f;

	// --- Temperature moyenne glissante sur 10 jours (saison "ressentie" par le sol et les plantes) ---
	S.T10 += (TempC - S.T10) * FMath::Min(DtDays / 10.0f, 1.0f);

	// --- Glace des lacs (la mer gele bien moins vite : sel, vagues, courants) ---
	if (Site.Water > 0.02f)
	{
		if (TempC < 0.0f)
		{
			// Stefan : d(h^2) = k x degres-jours de gel, donc dh = k x (-T) x dt / (2h). On borne h a 2 cm
			// en dessous pour que la premiere glace prenne en une nuit froide, pas instantanement.
			const float K = bSea ? 0.25f * Params.IceGrowthCm2PerCDay : Params.IceGrowthCm2PerCDay;
			S.IceCm += K * (-TempC) * DtDays / (2.0f * FMath::Max(S.IceCm, 2.0f));
		}
		else
		{
			// Fonte par le dessus et par l'eau qui se rechauffe : ~0,6 cm par degre et par jour, plus la pluie.
			S.IceCm -= (0.6f * TempC * DtDays + 0.05f * RainMm);
		}
		S.IceCm = FMath::Clamp(S.IceCm, 0.0f, 200.0f);
	}
	else
	{
		S.IceCm = 0.0f;
	}

	// --- Neige au sol (en mm d'eau) ---
	// Sur l'eau libre, la neige tombe dans l'eau ; sur une glace d'au moins 5 cm, elle reste.
	const bool bSnowCanLie = !bMostlyWater || S.IceCm >= 5.0f;
	float MeltMm = 0.0f;
	if (bSnowCanLie)
	{
		if (SnowMm > 0.0f)
		{
			// Age moyen pondere par la masse : la neige fraiche rajeunit le manteau.
			const float Total = S.SnowWaterMm + SnowMm;
			S.SnowAgeDays = Total > 0.0f ? S.SnowAgeDays * (S.SnowWaterMm / Total) : 0.0f;
			S.SnowWaterMm = Total;
		}
		if (S.SnowWaterMm > 0.0f)
		{
			S.SnowAgeDays += DtDays;
			// Degres-jours, plus la chaleur apportee par la pluie (1 mm de pluie a T fond ~T/80 mm de neige).
			const float Potential = Params.SnowMeltMmPerCDay * FMath::Max(TempC, 0.0f) * DtDays + RainMm * FMath::Max(TempC, 0.0f) / 80.0f;
			MeltMm = FMath::Min(S.SnowWaterMm, Potential);
			S.SnowWaterMm -= MeltMm;
			if (S.SnowWaterMm < 0.01f)
			{
				S.SnowWaterMm = 0.0f;
				S.SnowAgeDays = 0.0f;
			}
		}
	}
	else
	{
		S.SnowWaterMm = 0.0f;
		S.SnowAgeDays = 0.0f;
	}
	S.MeltMmDay = DtDays > 0.0f ? MeltMm / DtDays : 0.0f;

	// --- Sol et ruissellement (terres seulement : sur l'eau, tout "ruisselle") ---
	const float Input = RainMm + MeltMm;   // la neige qui tombe attend de fondre
	float Runoff = 0.0f;
	if (bMostlyWater)
	{
		Runoff = Input;
		S.Soil = 1.0f;
	}
	else
	{
		// Sol gele (moyenne de 10 jours sous -1 C) : l'eau ne s'infiltre presque plus, d'ou les crues de fonte.
		const float Frozen = 1.0f - Smooth(-3.0f, -1.0f, S.T10);
		// Part qui ruisselle tout de suite : forte sur sol gele ou deja humide.
		const float Quick = FMath::Clamp(0.8f * Frozen + (1.0f - Frozen) * S.Soil * S.Soil * S.Soil, 0.0f, 1.0f);
		Runoff = Input * Quick;
		S.Soil += (Input - Runoff) / Params.SoilCapacityMm;
		if (S.Soil > 1.0f)
		{
			Runoff += (S.Soil - 1.0f) * Params.SoilCapacityMm;   // debordement
			S.Soil = 1.0f;
		}
		// Evaporation et transpiration : ~4 mm/jour a 20 C par ciel clair, rien sous la neige ni par le gel,
		// et de moins en moins quand le sol s'asseche (les plantes ferment leurs stomates).
		if (S.SnowWaterMm <= 0.0f)
		{
			const float PetMmDay = FMath::Max(0.0f, 0.5f + 0.17f * TempC) * (1.0f - 0.5f * Cloud);
			S.Soil -= PetMmDay * DtDays * Smooth(0.0f, 0.5f, S.Soil) / Params.SoilCapacityMm;
			S.Soil = FMath::Max(S.Soil, 0.0f);
		}
	}

	// --- Rivieres : reservoir lineaire, compare au debit moyen de la cellule ---
	S.RunoffStoreMm += Runoff;
	const float OutMm = S.RunoffStoreMm * FMath::Min(DtDays / Params.RunoffDays, 1.0f);
	S.RunoffStoreMm -= OutMm;
	// Debit moyen : environ 35 % de la pluie annuelle de la carte finit dans les rivieres (le reste s'evapore).
	const float MeanMmDay = FMath::Max(0.35f * Site.PrecipYearMm / (float)DaysPerYear, 0.05f);
	const float OutMmDay = DtDays > 0.0f ? OutMm / DtDays : 0.0f;
	S.FlowFactor = FMath::Clamp(OutMmDay / MeanMmDay, 0.0f, 50.0f);

	// --- Vegetation ---
	const bool bSecondHalf = Season >= 182 && Season < 350;   // de la mi-ete au debut de l'hiver
	const float Water01 = Smooth(0.05f, 0.30f, S.Soil);
	const float GreenTarget = Smooth(3.0f, 12.0f, S.T10) * Water01;
	S.Green += (GreenTarget - S.Green) * FMath::Min(DtDays / 10.0f, 1.0f);
	// Jaunissement : l'automne (moyenne qui descend sous 14 C apres l'ete), ou la secheresse en pleine saison.
	const float AutumnTarget = FMath::Max(bSecondHalf ? 1.0f - Smooth(6.0f, 14.0f, S.T10) : 0.0f, 1.0f - Smooth(0.05f, 0.20f, S.Soil));
	S.Autumn += (AutumnTarget - S.Autumn) * FMath::Min(DtDays / 7.0f, 1.0f);

	// --- Cultures (terres basses et assez chaudes seulement) ---
	const bool bArable = !bMostlyWater && Site.ElevM < 2200.0f && Site.TMeanC > 2.0f;
	if (!bArable)
	{
		S.CropStage = 0;
		S.CropOutlook = 0.0f;
		return;
	}
	if (S.CropStage == 0)
	{
		// Semis : au printemps (jours de saison 60 a 170), quand la moyenne de 10 jours atteint CropSowT10.
		if (Season >= 60 && Season <= 170 && S.T10 >= Params.CropSowT10 && S.SnowWaterMm <= 0.0f)
		{
			S.CropStage = 1;
			S.CropGDD = 0.0f;
			S.CropDays = 0.0f;
			S.CropWaterSum = 0.0f;
			S.CropDamage = 0.0f;
		}
		S.CropOutlook = 0.0f;
		return;
	}
	// En croissance.
	S.CropDays += DtDays;
	S.CropGDD += FMath::Max(TempC - 5.0f, 0.0f) * DtDays;
	S.CropWaterSum += Smooth(0.08f, 0.30f, S.Soil) * DtDays;
	// Degats (multiplicatifs, bornes a 1) :
	//  - gel : -1 C et moins sur une culture levee, 4 % par degre et par jour (une nuit a -5 C : ~5 %) ;
	//  - inondation : sol sature sous une forte pluie, 10 % par jour ;
	//  - grele : orage violent, 3 % par heure.
	float Damage = 0.0f;
	if (TempC < -1.0f)
	{
		Damage += 0.04f * (-1.0f - TempC) * DtDays;
	}
	if (S.Soil >= 0.98f && RainMm / FMath::Max(DtDays * 24.0f, 1e-3f) > 2.0f)
	{
		Damage += 0.10f * DtDays;
	}
	if (Storm > 0.6f)
	{
		Damage += 0.03f * Storm * DtDays * 24.0f;
	}
	S.CropDamage = FMath::Clamp(1.0f - (1.0f - S.CropDamage) * (1.0f - FMath::Min(Damage, 1.0f)), 0.0f, 1.0f);
	const float WaterScore = S.CropDays > 0.0f ? S.CropWaterSum / S.CropDays : 1.0f;
	S.CropOutlook = FMath::Clamp(WaterScore * (1.0f - S.CropDamage), 0.0f, 1.2f);

	// Recolte : a maturite, ou forcee a la fin de l'automne (jour de saison 300) avec ce qui a pousse.
	const bool bMature = S.CropGDD >= Params.CropGDD;
	if (bMature || Season >= 300)
	{
		const float Maturity = FMath::Min(S.CropGDD / Params.CropGDD, 1.0f);
		S.LastYield = FMath::Clamp(Maturity * S.CropOutlook, 0.0f, 1.2f);
		S.LastHarvestDay = (int32)In.AbsDay;
		S.CropStage = 0;
		S.CropOutlook = 0.0f;
		bOutHarvested = true;
	}
}

void FWeatherSim::StepSurface(double Now, double StepSeconds)
{
	using namespace WeatherSurfaceDetail;
	TRACE_CPUPROFILER_EVENT_SCOPE(Weather_StepSurface);
	if (Surface.Num() != N * N)
	{
		return;
	}
	int64 AbsDay = 0;
	int32 DayOfYear = 0;
	Days(Now, AbsDay, DayOfYear);
	const float DtDays = (float)(StepSeconds / DaySeconds);
	const float Hours = (float)(StepSeconds / 3600.0);

	// Une ligne par tache : chaque cellule n'ecrit que chez elle. Recoltes comptees par ligne puis additionnees
	// dans l'ordre (resultat identique quel que soit l'ordre d'execution des lignes).
	TArray<int32> HarvestByRow;
	TArray<float> YieldByRow;
	HarvestByRow.SetNumZeroed(N);
	YieldByRow.SetNumZeroed(N);
	ParallelFor(N, [&](int32 J)
		{
			for (int32 I = 0; I < N; ++I)
			{
				const int32 Idx = I + J * N;
				FWeatherCell& C = Cells[Idx];
				const float WaterMm = FMath::Max(C.PrecipMmH, 0.0f) * Hours;
				const float SnowMm = WaterMm * C.Snow;
				FWeatherSurfaceInput In;
				In.TempC = C.TempC;
				In.RainMm = WaterMm - SnowMm;
				In.SnowMm = SnowMm;
				In.Cloud = C.Cloud;
				In.Storm = C.Storm;
				In.DtDays = DtDays;
				In.SeasonDay = SeasonDay(DayOfYear, LatDeg[Idx]);
				In.AbsDay = AbsDay;
				bool bHarvested = false;
				StepSurfaceCell(Idx, In, bHarvested);
				if (bHarvested)
				{
					++HarvestByRow[J];
					YieldByRow[J] += Surface[Idx].LastYield;
				}
				// Ce que voient les clients.
				const FWeatherSurfaceCell& S = Surface[Idx];
				C.SnowDepthCm = WeatherSurface::SnowDepthCm(S);
				C.IceCm = S.IceCm;
				C.Green = S.Green;
				C.Autumn = S.Autumn;
			}
		});
	for (int32 J = 0; J < N; ++J)
	{
		HarvestCellsTotal += HarvestByRow[J];
		HarvestYieldTotal += YieldByRow[J];
	}
}

void FWeatherSim::SpinUpSurface(double GameSeconds)
{
	using namespace WeatherSurfaceDetail;
	TRACE_CPUPROFILER_EVENT_SCOPE(Weather_SpinUpSurface);
	if (Surface.Num() != N * N)
	{
		return;
	}
	const int32 SpinDays = Params.SurfaceSpinUpDays;
	const double Start = GameSeconds - (double)SpinDays * DaySeconds;
	// Depart : un sol a moitie plein, rien au sol, la moyenne de 10 jours a la temperature normale du jour.
	{
		int64 AbsDay = 0;
		int32 DayOfYear = 0;
		Days(Start, AbsDay, DayOfYear);
		for (int32 Idx = 0; Idx < N * N; ++Idx)
		{
			FWeatherSurfaceCell& S = Surface[Idx];
			S = FWeatherSurfaceCell();
			S.T10 = ClimateTemp(Idx, DayOfYear, 9.0f, 0.5f);
		}
	}
	// Un pas par jour de climat moyen : temperature normale du jour (9 h : l'ecart jour-nuit y est nul), pluie
	// annuelle de la carte repartie egalement, en neige quand il fait froid. Pas de grele, nuages a moitie.
	ParallelFor(N, [&](int32 J)
		{
			for (int32 I = 0; I < N; ++I)
			{
				const int32 Idx = I + J * N;
				const float DayMm = PrecipYear[Idx] / (float)DaysPerYear;
				for (int32 D = 0; D < SpinDays; ++D)
				{
					int64 AbsDay = 0;
					int32 DayOfYear = 0;
					Days(Start + (double)D * DaySeconds, AbsDay, DayOfYear);
					const float T = ClimateTemp(Idx, DayOfYear, 9.0f, 0.5f);
					const float SnowShare = FMath::Clamp((Params.SnowBelowC + 1.5f - T) / 1.5f, 0.0f, 1.0f);
					FWeatherSurfaceInput In;
					In.TempC = T;
					In.RainMm = DayMm * (1.0f - SnowShare);
					In.SnowMm = DayMm * SnowShare;
					In.Cloud = 0.5f;
					In.Storm = 0.0f;
					In.DtDays = 1.0f;
					In.SeasonDay = SeasonDay(DayOfYear, LatDeg[Idx]);
					In.AbsDay = AbsDay;
					bool bHarvested = false;
					StepSurfaceCell(Idx, In, bHarvested);
				}
				// Valeurs vues par les clients, jusqu'au premier vrai pas.
				const FWeatherSurfaceCell& S = Surface[Idx];
				FWeatherCell& C = Cells[Idx];
				C.SnowDepthCm = WeatherSurface::SnowDepthCm(S);
				C.IceCm = S.IceCm;
				C.Green = S.Green;
				C.Autumn = S.Autumn;
			}
		});
}
