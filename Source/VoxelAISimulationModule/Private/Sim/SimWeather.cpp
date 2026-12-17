#include "Sim/SimWeather.h"
#include "Sim/SimCalendar.h"
#include "Random/SimSeed.h"

namespace
{
	// Un flux par USAGE et par date : ajouter un tirage a la grele ne change pas la pluie. Valeurs definitives.
	enum class EWeatherDraw : uint64 { YearWetness = 1, WetWeek = 2, Rain = 3, WeekTemp = 4, DayTemp = 5, Hail = 6 };

	FSimRandom WeatherStream(uint64 Seed, EWeatherDraw Draw, int64 When)
	{
		return FSimRandom(SimSeed::Combine(SimSeed::Combine(Seed, (uint64)Draw), (uint64)When));
	}
}

int32 FSimSimpleWeather::RainAt(int64 Day) const
{
	FSimRandom YearRng = WeatherStream(Seed, EWeatherDraw::YearWetness, Day / SimCalendar::DaysPerYear);
	const int32 Wetness = (int32)FMath::Clamp<int64>(YearRng.BellInt(1000, Rules.YearWetnessSigma), 350, 1650);
	FSimRandom WeekRng = WeatherStream(Seed, EWeatherDraw::WetWeek, Day / 7);
	const bool bWetWeek = WeekRng.ChancePerMille(Rules.WetWeekPerMille * Wetness / 1000);

	FSimRandom Rng = WeatherStream(Seed, EWeatherDraw::Rain, Day);
	const int32 Chance = bWetWeek ? 900 : Rules.RainChancePerMille * Wetness / 1000;
	const int32 Storm = bWetWeek ? 400 : Rules.StormPerMille;
	if (!Rng.ChancePerMille(Chance)) { return 0; }
	if (Rng.ChancePerMille(Storm)) { return (int32)Rng.RangeInt(Rules.StormMinMm, Rules.StormMaxMm); }
	return (int32)Rng.RangeInt(1, Rules.RainMaxMm);
}

FSimWeatherDay FSimSimpleWeather::DayAt(int64 Day) const
{
	const FSimDate Date = SimCalendar::ToDate(Day * SimTime::Day);
	FSimWeatherDay Out;
	Out.RainMm = RainAt(Day);

	FSimRandom WeekTemp = WeatherStream(Seed, EWeatherDraw::WeekTemp, Day / 7);
	FSimRandom DayTemp = WeatherStream(Seed, EWeatherDraw::DayTemp, Day);
	Out.MinTempDeciC = Rules.MinTempDeciC[Date.Month] + (int32)WeekTemp.BellInt(0, Rules.WeekSigmaDeciC) + (int32)DayTemp.BellInt(0, Rules.DaySigmaDeciC);

	int32 Sum = 0;
	for (int32 d = 0; d < Rules.FloodSumDays; ++d) { Sum += RainAt(Day - d); }
	Out.FloodDm = FMath::Clamp((Sum - Rules.FloodFromMm) / FMath::Max(1, Rules.FloodMmPerDm), 0, Rules.FloodMaxDm);

	if (Date.Month >= 4 && Date.Month <= 7)                    // de mai a aout : la grele tombe des orages d'ete
	{
		FSimRandom Hail = WeatherStream(Seed, EWeatherDraw::Hail, Day);
		if (Hail.ChancePerMille(Rules.HailPerMilleDay))
		{
			Out.HailPerMille = (int32)Hail.RangeInt(Rules.HailMinPerMille, Rules.HailMaxPerMille);
			Out.HailRadiusM = (int32)Hail.RangeInt(Rules.HailRadiusMinM, Rules.HailRadiusMaxM);
			Out.HailOffsetM.X = (int32)Hail.RangeInt(-Rules.HailOffsetMaxM, Rules.HailOffsetMaxM);
			Out.HailOffsetM.Y = (int32)Hail.RangeInt(-Rules.HailOffsetMaxM, Rules.HailOffsetMaxM);
		}
	}
	return Out;
}
