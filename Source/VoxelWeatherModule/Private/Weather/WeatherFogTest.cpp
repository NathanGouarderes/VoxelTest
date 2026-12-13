// Test des regles du brouillard (mission meteo, phase 4) : WeatherFog::Evaluate, sans moteur ni carte.
// Lancer : console "Automation RunTests VoxelWeather.Fog", ou la fenetre Session Frontend > Automation.

#include "Weather/WeatherFog.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWeatherFogRulesTest, "VoxelWeather.Fog.Rules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FWeatherFogRulesTest::RunTest(const FString& Parameters)
{
	// Une nuit ideale pour le brouillard de vallee : air sature, calme, ciel degage, pas de pluie.
	FWeatherCell Ideal;
	Ideal.TempC = 8.0f;
	Ideal.Humidity = 0.95f;
	Ideal.Cloud = 0.0f;
	Ideal.PrecipMmH = 0.0f;
	Ideal.WindU = 1.0f;
	Ideal.WindV = 0.0f;

	// A l'aube (5 h, soleil sous l'horizon) : brouillard plein.
	const FWeatherFogFactors Dawn = WeatherFog::Evaluate(Ideal, 5.0f, -4.0f);
	TestTrue(TEXT("aube ideale : vallee > 0,9"), Dawn.Valley > 0.9f);

	// En debut de nuit (21 h), il commence seulement a s'installer.
	const FWeatherFogFactors Evening = WeatherFog::Evaluate(Ideal, 21.0f, -10.0f);
	TestTrue(TEXT("21 h : plus faible qu'a l'aube"), Evening.Valley < 0.5f * Dawn.Valley);

	// Le soleil le dissipe : a 20 degres il n'en reste rien, a 8 degres il est entame.
	TestTrue(TEXT("soleil a 20 deg : dissipe"), WeatherFog::Evaluate(Ideal, 9.0f, 20.0f).Valley < 0.01f);
	const float Morning = WeatherFog::Evaluate(Ideal, 7.0f, 8.0f).Valley;
	TestTrue(TEXT("soleil a 8 deg : entame"), Morning > 0.05f && Morning < 0.9f);

	// L'apres-midi, aucun brouillard de vallee meme si le soleil est bas (hiver).
	TestTrue(TEXT("15 h : rien"), WeatherFog::Evaluate(Ideal, 15.0f, 1.0f).Valley < 0.01f);

	// Le vent melange l'air froid : plus de brouillard de vallee.
	FWeatherFogFactors Windy;
	{
		FWeatherCell C = Ideal;
		C.WindU = 8.0f;
		Windy = WeatherFog::Evaluate(C, 5.0f, -4.0f);
	}
	TestTrue(TEXT("vent 8 m/s : pas de brouillard de vallee"), Windy.Valley < 0.01f);

	// L'air sec : rien.
	{
		FWeatherCell C = Ideal;
		C.Humidity = 0.5f;
		TestTrue(TEXT("air sec : rien"), WeatherFog::Evaluate(C, 5.0f, -4.0f).Valley < 0.01f);
	}

	// Sous un ciel couvert le sol garde sa chaleur : nettement moins de brouillard.
	{
		FWeatherCell C = Ideal;
		C.Cloud = 1.0f;
		TestTrue(TEXT("ciel couvert : moins de la moitie"), WeatherFog::Evaluate(C, 5.0f, -4.0f).Valley < 0.5f * Dawn.Valley);
	}

	// La pluie le chasse, mais donne de la brume.
	{
		FWeatherCell C = Ideal;
		C.PrecipMmH = 5.0f;
		const FWeatherFogFactors Rain = WeatherFog::Evaluate(C, 5.0f, -4.0f);
		TestTrue(TEXT("pluie : pas de brouillard de vallee"), Rain.Valley < 0.01f);
		TestTrue(TEXT("pluie : brume"), Rain.Haze > 0.4f);
	}

	// Brouillard de mer : air presque sature et brise legere, de jour comme de nuit ; le vent fort le dechire.
	{
		FWeatherCell C = Ideal;
		C.Humidity = 0.98f;
		C.WindU = 5.0f;
		TestTrue(TEXT("mer : brise de 5 m/s, de nuit"), WeatherFog::Evaluate(C, 3.0f, -20.0f).Sea > 0.9f);
		TestTrue(TEXT("mer : reste l'apres-midi"), WeatherFog::Evaluate(C, 15.0f, 40.0f).Sea > 0.3f);
		C.WindU = 14.0f;
		TestTrue(TEXT("mer : vent de 14 m/s, dechire"), WeatherFog::Evaluate(C, 3.0f, -20.0f).Sea < 0.01f);
	}
	return true;
}

#endif
