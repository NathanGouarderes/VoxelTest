// Tests du modele de surface (mission meteo, phase 5) : WeatherSurface::StepCell, sans moteur ni carte.
// Chaque test fait vivre UNE cellule jour par jour avec une meteo fabriquee, et verifie un comportement
// attendu : la neige tient puis fond, la fonte sur sol gele fait une crue, un ete sec fait un etiage, les lacs
// gelent et degelent, une bonne annee donne une bonne recolte et une secheresse une mauvaise.
// Lancer : console "Automation RunTests VoxelWeather.Surface", ou la fenetre Session Frontend > Automation.

#include "Weather/WeatherSim.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace WeatherSurfaceTest
{
	/** Un jour de meteo : temperature, pluie et neige du jour (mm d'eau), nuages, orage. */
	FWeatherSurfaceInput Day(int32 SeasonDay, int64 AbsDay, float TempC, float RainMm, float SnowMm, float Cloud = 0.5f, float Storm = 0.0f)
	{
		FWeatherSurfaceInput In;
		In.TempC = TempC;
		In.RainMm = RainMm;
		In.SnowMm = SnowMm;
		In.Cloud = Cloud;
		In.Storm = Storm;
		In.DtDays = 1.0f;
		In.SeasonDay = SeasonDay;
		In.AbsDay = AbsDay;
		return In;
	}

	/** Temperature d'un climat tempere au jour de saison D : 2 C mi-janvier, 20 C mi-juillet (moyenne 11 C). */
	float TemperateTemp(int32 D)
	{
		return 11.0f - 9.0f * FMath::Cos(2.0f * PI * (float)(D - 20) / 365.0f);
	}

	/**
	 * Une annee entiere en climat tempere (jour 0 a 364), pluie RainMmDay par jour, sauf apres DroughtFromDay
	 * (plus une goutte). Rend le rendement de la recolte de l'annee (-1 s'il n'y en a pas eu).
	 */
	float RunYear(FWeatherSurfaceCell& S, const FWeatherSurfaceSite& Site, const FWeatherSimParams& Params, int64 Year, float RainMmDay, int32 DroughtFromDay)
	{
		float Yield = -1.0f;
		for (int32 D = 0; D < 365; ++D)
		{
			const float Rain = D >= DroughtFromDay ? 0.0f : RainMmDay;
			bool bHarvested = false;
			WeatherSurface::StepCell(S, Site, Params, Day(D, Year * 365 + D, TemperateTemp(D), Rain, 0.0f, D >= DroughtFromDay ? 0.1f : 0.5f), bHarvested);
			if (bHarvested)
			{
				Yield = S.LastYield;
			}
		}
		return Yield;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWeatherSurfaceRulesTest, "VoxelWeather.Surface.Rules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FWeatherSurfaceRulesTest::RunTest(const FString& Parameters)
{
	using namespace WeatherSurfaceTest;
	const FWeatherSimParams Params;   // valeurs par defaut du projet
	const FWeatherSurfaceSite Land;   // plaine a 100 m, 800 mm de pluie par an, 10 C de moyenne

	// ---------------------------------------------------------------
	// 1) Neige : 60 jours a -5 C avec 3 mm d'eau par jour, puis le redoux a +5 C.
	// ---------------------------------------------------------------
	{
		FWeatherSurfaceCell S;
		S.T10 = -5.0f;
		bool bH = false;
		for (int32 D = 0; D < 60; ++D)
		{
			WeatherSurface::StepCell(S, Land, Params, Day(10 + D, D, -5.0f, 0.0f, 3.0f), bH);
		}
		const float Depth = WeatherSurface::SnowDepthCm(S);
		AddInfo(FString::Printf(TEXT("neige apres 60 jours de gel : %.0f mm d'eau, %.0f cm"), S.SnowWaterMm, Depth));
		TestTrue(TEXT("toute la neige tient sous le gel"), FMath::IsNearlyEqual(S.SnowWaterMm, 180.0f, 1.0f));
		// 180 mm d'eau tasses (densite entre 0,10 et 0,35) : entre 51 et 180 cm ; apres 60 jours, pres du bas.
		TestTrue(TEXT("epaisseur plausible (45 a 180 cm)"), Depth > 45.0f && Depth < 180.0f);

		// Redoux : la fonte (3 mm/C/jour a +5 C = 15 mm/jour) vide le manteau en 12 jours environ.
		float MaxFlow = 0.0f;
		int32 GoneDay = -1;
		for (int32 D = 0; D < 40; ++D)
		{
			WeatherSurface::StepCell(S, Land, Params, Day(70 + D, 60 + D, 5.0f, 0.0f, 0.0f), bH);
			MaxFlow = FMath::Max(MaxFlow, S.FlowFactor);
			if (GoneDay < 0 && S.SnowWaterMm <= 0.0f)
			{
				GoneDay = D;
			}
		}
		AddInfo(FString::Printf(TEXT("fonte : neige partie au jour %d, debit des rivieres jusqu'a x%.1f du debit moyen"), GoneDay, MaxFlow));
		TestTrue(TEXT("la neige fond en 10 a 16 jours a +5 C"), GoneDay >= 10 && GoneDay <= 16);
		// 2) Crue de printemps : 15 mm/jour de fonte sur un sol encore gele, c'est 20 fois le debit moyen
		// (0,77 mm/jour pour 800 mm de pluie par an) : la riviere doit depasser 3 fois son debit moyen.
		TestTrue(TEXT("crue de printemps a la fonte (debit > x3)"), MaxFlow > 3.0f);
	}

	// ---------------------------------------------------------------
	// 3) Etiage : 60 jours d'ete chaud (25 C), ciel clair, sans pluie, depuis un sol a moitie plein.
	// ---------------------------------------------------------------
	{
		FWeatherSurfaceCell S;
		S.T10 = 22.0f;
		S.Green = 1.0f;
		S.RunoffStoreMm = 0.77f * Params.RunoffDays;   // riviere a son debit moyen au depart
		bool bH = false;
		for (int32 D = 0; D < 60; ++D)
		{
			WeatherSurface::StepCell(S, Land, Params, Day(180 + D, D, 25.0f, 0.0f, 0.0f, 0.0f), bH);
		}
		AddInfo(FString::Printf(TEXT("ete sec : sol %.0f %%, debit x%.2f, vegetation %.0f %%, jaunissement %.0f %%"),
			S.Soil * 100.0f, S.FlowFactor, S.Green * 100.0f, S.Autumn * 100.0f));
		TestTrue(TEXT("rivieres basses en ete sec (debit < x0,5)"), S.FlowFactor < 0.5f);
		TestTrue(TEXT("sol presque sec"), S.Soil < 0.15f);
		TestTrue(TEXT("vegetation fanee"), S.Green < 0.5f);
		TestTrue(TEXT("jaunissement de secheresse"), S.Autumn > 0.5f);
	}

	// ---------------------------------------------------------------
	// 4) Lacs : 30 jours a -10 C puis degel a +5 C. Loi de Stefan : h^2 = 7 x 10 x 30 = 2100, h ~ 46 cm.
	// ---------------------------------------------------------------
	{
		FWeatherSurfaceSite Lake;
		Lake.Water = 1.0f;
		FWeatherSurfaceSite Sea = Lake;
		Sea.ElevM = 0.0f;
		FWeatherSurfaceCell L;
		FWeatherSurfaceCell M;
		bool bH = false;
		// Premiere nuit froide, avec une chute de neige : sur l'eau libre, elle disparait.
		WeatherSurface::StepCell(L, Lake, Params, Day(0, 0, -1.0f, 0.0f, 10.0f), bH);
		TestTrue(TEXT("la neige ne tient pas sur l'eau libre"), L.SnowWaterMm <= 0.0f);
		for (int32 D = 1; D < 30; ++D)
		{
			WeatherSurface::StepCell(L, Lake, Params, Day(D, D, -10.0f, 0.0f, 0.0f), bH);
			WeatherSurface::StepCell(M, Sea, Params, Day(D, D, -10.0f, 0.0f, 0.0f), bH);
		}
		AddInfo(FString::Printf(TEXT("glace apres un mois a -10 C : lac %.0f cm, mer %.0f cm"), L.IceCm, M.IceCm));
		TestTrue(TEXT("glace du lac 35 a 55 cm"), L.IceCm > 35.0f && L.IceCm < 55.0f);
		TestTrue(TEXT("la mer gele bien moins (moins de la moitie du lac)"), M.IceCm < 0.6f * L.IceCm);
		// Sur une glace epaisse, la neige tient.
		WeatherSurface::StepCell(L, Lake, Params, Day(30, 30, -5.0f, 0.0f, 10.0f), bH);
		TestTrue(TEXT("la neige tient sur un lac gele"), L.SnowWaterMm > 9.0f);
		int32 MeltDay = -1;
		for (int32 D = 0; D < 40 && MeltDay < 0; ++D)
		{
			WeatherSurface::StepCell(L, Lake, Params, Day(90 + D, 31 + D, 5.0f, 0.0f, 0.0f), bH);
			if (L.IceCm <= 0.0f)
			{
				MeltDay = D;
			}
		}
		AddInfo(FString::Printf(TEXT("degel du lac a +5 C : %d jours"), MeltDay));
		TestTrue(TEXT("le lac degele en 10 a 25 jours a +5 C"), MeltDay >= 10 && MeltDay <= 25);
	}

	// ---------------------------------------------------------------
	// 5) Cultures : une annee normale, puis la meme annee avec une secheresse des le jour 110.
	// ---------------------------------------------------------------
	{
		FWeatherSurfaceCell Good;
		RunYear(Good, Land, Params, 0, 2.2f, 1000);   // une annee pour mettre le sol a l'equilibre
		const float GoodYield = RunYear(Good, Land, Params, 1, 2.2f, 1000);
		FWeatherSurfaceCell Dry;
		RunYear(Dry, Land, Params, 0, 2.2f, 1000);
		const float DryYield = RunYear(Dry, Land, Params, 1, 2.2f, 110);
		AddInfo(FString::Printf(TEXT("recolte : annee normale %.0f %% (jour %d), secheresse %.0f %% (jour %d)"),
			GoodYield * 100.0f, Good.LastHarvestDay - 365, DryYield * 100.0f, Dry.LastHarvestDay - 365));
		TestTrue(TEXT("une recolte par an"), GoodYield >= 0.0f && DryYield >= 0.0f);
		TestTrue(TEXT("annee normale : bonne recolte (> 70 %)"), GoodYield > 0.7f);
		TestTrue(TEXT("secheresse : mauvaise recolte (< 60 %, disette possible)"), DryYield < 0.6f);
		TestTrue(TEXT("secheresse nettement pire"), DryYield < GoodYield - 0.25f);
		// Moisson en ete ou au debut de l'automne, pas en hiver.
		const int32 HarvestSeasonDay = Good.LastHarvestDay - 365;
		TestTrue(TEXT("moisson entre juin et octobre"), HarvestSeasonDay >= 160 && HarvestSeasonDay <= 300);
	}

	// ---------------------------------------------------------------
	// 6) Grele et gel tardif sur une culture levee.
	// ---------------------------------------------------------------
	{
		FWeatherSurfaceCell S;
		S.T10 = 12.0f;
		S.Soil = 0.6f;
		bool bH = false;
		WeatherSurface::StepCell(S, Land, Params, Day(120, 120, 14.0f, 2.0f, 0.0f), bH);   // semis
		TestEqual(TEXT("semis au printemps"), (int32)S.CropStage, 1);
		for (int32 D = 1; D < 10; ++D)
		{
			WeatherSurface::StepCell(S, Land, Params, Day(120 + D, 120 + D, 14.0f, 2.0f, 0.0f), bH);
		}
		const float Before = S.CropOutlook;
		// Un orage violent de 6 heures (pas de 0,25 jour) : 3 %/h x 6 h = ~17 % de perte.
		FWeatherSurfaceInput Hail = Day(130, 130, 14.0f, 10.0f, 0.0f, 1.0f, 1.0f);
		Hail.DtDays = 0.25f;
		WeatherSurface::StepCell(S, Land, Params, Hail, bH);
		AddInfo(FString::Printf(TEXT("grele : recolte attendue %.0f %% -> %.0f %% (degats %.0f %%)"), Before * 100.0f, S.CropOutlook * 100.0f, S.CropDamage * 100.0f));
		TestTrue(TEXT("la grele abime la culture (10 a 25 %)"), S.CropDamage > 0.10f && S.CropDamage < 0.25f);
		// Une nuit de gel a -6 C : 4 %/C/jour x 5 C x 1 jour = 20 % de plus.
		const float DamageBefore = S.CropDamage;
		WeatherSurface::StepCell(S, Land, Params, Day(131, 131, -6.0f, 0.0f, 0.0f), bH);
		TestTrue(TEXT("le gel tardif abime aussi"), S.CropDamage > DamageBefore + 0.1f);
	}

	// ---------------------------------------------------------------
	// 7) Pas de cultures en haute montagne ni dans le grand froid.
	// ---------------------------------------------------------------
	{
		FWeatherSurfaceSite Mountain;
		Mountain.ElevM = 2600.0f;
		FWeatherSurfaceSite Tundra;
		Tundra.TMeanC = 0.0f;
		FWeatherSurfaceCell A;
		FWeatherSurfaceCell B;
		const float YA = RunYear(A, Mountain, Params, 0, 2.2f, 1000);
		const float YB = RunYear(B, Tundra, Params, 0, 2.2f, 1000);
		TestTrue(TEXT("pas de recolte en haute montagne"), YA < 0.0f);
		TestTrue(TEXT("pas de recolte dans la toundra"), YB < 0.0f);
	}

	// ---------------------------------------------------------------
	// 8) Tassement : 100 mm d'eau de neige fraiche font ~1 m ; au bout de deux mois, moins de 35 cm.
	// ---------------------------------------------------------------
	{
		FWeatherSurfaceCell S;
		S.SnowWaterMm = 100.0f;
		S.SnowAgeDays = 0.0f;
		TestTrue(TEXT("neige fraiche ~1 m pour 100 mm d'eau"), FMath::IsNearlyEqual(WeatherSurface::SnowDepthCm(S), 100.0f, 1.0f));
		S.SnowAgeDays = 60.0f;
		TestTrue(TEXT("neige tassee < 35 cm"), WeatherSurface::SnowDepthCm(S) < 35.0f);
	}
	return true;
}

#endif
