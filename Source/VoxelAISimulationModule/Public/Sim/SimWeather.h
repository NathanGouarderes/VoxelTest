#pragma once

#include "CoreMinimal.h"

// =====================================================================
//  LA METEO, VUE PAR LES CHAMPS (roadmap PNJ, phase 2)
//
//  La simulation ne demande que ce qui abime ou nourrit une recolte, un jour a la fois.
//  ISimWeather est une INTERFACE : FSimSimpleWeather suffit aujourd'hui ; le jour ou la vraie meteo du jeu
//  sera branchee, il suffira d'une autre classe, sans toucher aux champs.
//  Contrat : le meme jour donne TOUJOURS la meme reponse, dans n'importe quel ordre de lecture. Rien a sauvegarder.
// =====================================================================

// Phase 11A : d'ou vient ce temps. Rien ne le fabrique encore : seuls les essais creent une tempete magique.
enum class EWeatherCause : uint8 { Natural = 0, Conjured = 1 };

struct FSimWeatherDay
{
	int32 MinTempDeciC = 100;            // temperature la plus basse du jour, en dixiemes de degre
	int32 RainMm = 0;
	int32 FloodDm = 0;                   // montee des rivieres au-dessus de leur niveau normal, en decimetres
	int32 HailPerMille = 0;              // part de la recolte hachee sous l'orage. 0 = pas de grele
	int32 HailRadiusM = 0;               // la grele est LOCALE : un disque, pas tout le village
	FIntPoint HailOffsetM = FIntPoint::ZeroValue;   // centre du disque, depuis le centre du village
	EWeatherCause Cause = EWeatherCause::Natural;
};

class ISimWeather
{
public:
	virtual ~ISimWeather() = default;
	virtual FSimWeatherDay DayAt(int64 Day) const = 0;   // Day = FSimTime / SimTime::Day
};

// Reglages de la source simple. Allure d'un climat de plaine francaise ; AUCUN releve historique derriere ces nombres.
struct FSimpleWeatherRules
{
	int32 MinTempDeciC[12] = { -10, -5, 15, 45, 80, 115, 135, 130, 100, 65, 25, 0 };   // moyenne des nuits, par mois
	int32 WeekSigmaDeciC = 30;           // une semaine froide ou douce
	int32 DaySigmaDeciC = 18;            // puis chaque nuit un peu differente

	int32 RainChancePerMille = 340;      // un jour sur trois
	int32 RainMaxMm = 10;                // pluie ordinaire : 1 a 10 mm
	int32 StormPerMille = 60;            // parmi les jours de pluie, les gros orages
	int32 StormMinMm = 15, StormMaxMm = 40;
	int32 YearWetnessSigma = 220;        // annees seches et annees humides, en pour mille de la pluie normale
	int32 WetWeekPerMille = 35;          // semaine ou il pleut sans arret : c'est d'elle que viennent les crues
	int32 FloodSumDays = 5;              // la riviere monte avec la pluie des derniers jours
	int32 FloodFromMm = 85;
	int32 FloodMmPerDm = 3;
	int32 FloodMaxDm = 40;

	int32 HailPerMilleDay = 8;           // chance par jour, de mai a aout
	int32 HailRadiusMinM = 250, HailRadiusMaxM = 700;
	int32 HailOffsetMaxM = 1500;
	int32 HailMinPerMille = 250, HailMaxPerMille = 900;
};

class VOXELAISIMULATIONMODULE_API FSimSimpleWeather : public ISimWeather
{
public:
	explicit FSimSimpleWeather(uint64 InSeed, const FSimpleWeatherRules& InRules = FSimpleWeatherRules()) : Seed(InSeed), Rules(InRules) {}
	virtual FSimWeatherDay DayAt(int64 Day) const override;

private:
	int32 RainAt(int64 Day) const;       // a part : la crue relit la pluie des jours precedents

	uint64 Seed;
	FSimpleWeatherRules Rules;
};
