#include "Misc/AutomationTest.h"
#include "Sim/SimCalendar.h"

#if WITH_DEV_AUTOMATION_TESTS

// Calendrier : dates, saisons, soleil. Lancer depuis Session Frontend > Automation, filtre "VoxelSim.Calendar".
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimCalendarDatesTest, "VoxelSim.Calendar.Dates",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSimCalendarDatesTest::RunTest(const FString& Parameters)
{
	// 1) Aller-retour date -> temps -> date, y compris AVANT l'origine (temps negatifs).
	const FSimTime Samples[] =
	{
		0, 1, SimTime::Day - 1, SimTime::Day, SimTime::Year - 1, SimTime::Year,
		1000 * SimTime::Year + 78 * SimTime::Day + 8 * SimTime::Hour + 59,
		-1, -SimTime::Day, -SimTime::Year - 3601
	};
	for (const FSimTime T : Samples)
	{
		const FSimDate D = SimCalendar::ToDate(T);
		const FSimTime Back = SimCalendar::FromDate(D.Year, D.DayOfYear, D.Hour, D.Minute) + D.Second;
		TestEqual(FString::Printf(TEXT("aller-retour de %lld"), T), Back, T);
		TestTrue(FString::Printf(TEXT("jour de l'annee de %lld dans 0..364"), T), D.DayOfYear >= 0 && D.DayOfYear < 365);
	}

	// 2) La seconde -1 est le 31 decembre de l'an -1 a 23:59:59.
	{
		const FSimDate D = SimCalendar::ToDate(-1);
		TestEqual(TEXT("an de -1"), D.Year, (int64)-1);
		TestEqual(TEXT("mois de -1"), D.Month, 11);
		TestEqual(TEXT("jour de -1"), D.DayOfMonth, 31);
		TestEqual(TEXT("heure de -1"), D.Hour, 23);
		TestEqual(TEXT("seconde de -1"), D.Second, 59);
	}

	// 3) Dates connues : le jour 78 est le 20 mars, premier jour du printemps.
	{
		const FSimDate D = SimCalendar::ToDate(SimCalendar::FromDate(1000, 78, 8, 0));
		TestEqual(TEXT("20 mars : mois"), D.Month, 2);
		TestEqual(TEXT("20 mars : jour"), D.DayOfMonth, 20);
		TestTrue(TEXT("20 mars : printemps"), D.Season == ESimSeason::Spring);
		TestEqual(TEXT("20 mars : premier jour de la saison"), D.DayOfSeason, 0);
	}

	// 4) Les saisons couvrent l'annee exactement, et chaque jour tombe dans la bonne.
	{
		int32 Total = 0;
		for (int32 S = 0; S < (int32)ESimSeason::Count; ++S)
		{
			Total += SimCalendar::SeasonLengthDays((ESimSeason)S);
		}
		TestEqual(TEXT("somme des saisons"), Total, 365);
		TestTrue(TEXT("19 mars = hiver"), SimCalendar::SeasonOfDay(77) == ESimSeason::Winter);
		TestTrue(TEXT("21 juin = ete"), SimCalendar::SeasonOfDay(171) == ESimSeason::Summer);
		TestTrue(TEXT("21 septembre = ete"), SimCalendar::SeasonOfDay(263) == ESimSeason::Summer);
		TestTrue(TEXT("22 septembre = automne"), SimCalendar::SeasonOfDay(264) == ESimSeason::Autumn);
		TestTrue(TEXT("21 decembre = hiver"), SimCalendar::SeasonOfDay(354) == ESimSeason::Winter);
		TestTrue(TEXT("1er janvier = hiver"), SimCalendar::SeasonOfDay(0) == ESimSeason::Winter);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimCalendarSunTest, "VoxelSim.Calendar.Sun",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSimCalendarSunTest::RunTest(const FString& Parameters)
{
	// Valeurs de reference calculees avec les memes formules (script Python), tolerance large.
	auto At = [](int32 Day, double Hour) { return (double)SimCalendar::FromDate(1000, Day, 0, 0) + Hour * 3600.0; };

	// 45 degres nord, solstice d'ete, midi : hauteur ~68.4, plein sud, jour de ~15.6 h.
	{
		const FSimSunState S = SimCalendar::ComputeSun(At(171, 12.0), 45.0);
		TestTrue(TEXT("ete midi : hauteur"), FMath::IsNearlyEqual(S.ElevationDeg, 68.4, 0.5));
		TestTrue(TEXT("ete midi : plein sud"), FMath::IsNearlyEqual(S.AzimuthDeg, 180.0, 0.5));
		TestTrue(TEXT("ete : duree du jour"), FMath::IsNearlyEqual(S.DayLengthHours, 15.6, 0.2));
		const double Len = FMath::Sqrt(S.DirEast * S.DirEast + S.DirNorth * S.DirNorth + S.DirUp * S.DirUp);
		TestTrue(TEXT("direction unitaire"), FMath::IsNearlyEqual(Len, 1.0, 1e-9));
	}
	// Meme lieu, solstice d'hiver : hauteur ~21.6, jour de ~8.8 h.
	{
		const FSimSunState S = SimCalendar::ComputeSun(At(354, 12.0), 45.0);
		TestTrue(TEXT("hiver midi : hauteur"), FMath::IsNearlyEqual(S.ElevationDeg, 21.6, 0.5));
		TestTrue(TEXT("hiver : duree du jour"), FMath::IsNearlyEqual(S.DayLengthHours, 8.8, 0.2));
	}
	// Ete, 8 h du matin : le soleil est a l'est (azimut ~93), au-dessus de l'horizon.
	{
		const FSimSunState S = SimCalendar::ComputeSun(At(171, 8.0), 45.0);
		TestTrue(TEXT("matin : a l'est"), S.DirEast > 0.0 && FMath::IsNearlyEqual(S.AzimuthDeg, 93.1, 1.0));
		TestTrue(TEXT("matin : leve"), S.ElevationDeg > 30.0);
	}
	// 80 degres nord : jour polaire en juin, nuit polaire en decembre.
	TestEqual(TEXT("jour polaire"), SimCalendar::ComputeSun(At(171, 0.0), 80.0).DayLengthHours, 24.0);
	TestEqual(TEXT("nuit polaire"), SimCalendar::ComputeSun(At(354, 12.0), 80.0).DayLengthHours, 0.0);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
