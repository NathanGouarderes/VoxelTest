// Commandes de console de la meteo (mission meteo, phase 2).
//   Weather.Info                       : etat de la simulation, systemes, meteo au joueur, bande passante
//   Weather.Debug <champ|off>          : carte des cellules recues autour du joueur (en haut a droite)
//   Weather.Map <champ|off>            : tout le domaine, sur la machine qui simule (en haut a gauche)
//   Weather.Spawn <low|high> [hPa] [rayon km] [jours] : pose une depression ou un anticyclone sur le joueur
//   Weather.Bench [pas]                : temps d'un pas de simulation, sur une copie
//   Weather.Restart                    : relit les reglages et repart de l'heure actuelle
// Champs : nuages, pluie, temperature, vent, pression, humidite, orages (ou cloud, rain, temp, wind, pressure, humidity, storm).

#include "Weather/WeatherSubsystem.h"
#include "Weather/WeatherClientComponent.h"
#include "Clock/WorldClockSubsystem.h"
#include "VoxelWeatherModule.h"

#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"

namespace WeatherCommands
{
	FVector PlayerLocation(UWorld* World)
	{
		const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
		if (!PC)
		{
			return FVector::ZeroVector;
		}
		const APawn* Pawn = PC->GetPawn();
		return Pawn ? Pawn->GetActorLocation() : PC->GetFocalLocation();
	}

	FString Describe(const FWeatherCell& C)
	{
		const float Speed = FMath::Sqrt(C.WindU * C.WindU + C.WindV * C.WindV);
		// Direction d'ou vient le vent (convention meteo) : 0 = nord, 90 = est.
		const float From = FMath::Fmod(FMath::RadiansToDegrees(FMath::Atan2(-C.WindU, -C.WindV)) + 360.0f, 360.0f);
		return FString::Printf(TEXT("%.1f C, humidite %.0f %%, nuages %.0f %%, %s %.2f mm/h (neige %.0f %%), orage %.0f %%, vent de %.0f degres a %.1f m/s, pression %+.1f hPa"),
			C.TempC, C.Humidity * 100.0f, C.Cloud * 100.0f, C.Snow > 0.5f ? TEXT("neige") : TEXT("pluie"), C.PrecipMmH, C.Snow * 100.0f,
			C.Storm * 100.0f, From, Speed, C.PressureHPa);
	}

	void Info(UWorld* World)
	{
		UWeatherSubsystem* Sub = UWeatherSubsystem::Get(World);
		if (!Sub)
		{
			return;
		}
		const FVector Where = PlayerLocation(World);
		if (Sub->IsSimulating())
		{
			const FWeatherSim& Sim = Sub->GetSim();
			const FWeatherStepStats& St = Sim.GetLastStats();
			UE_LOG(LogVoxelWeather, Display, TEXT("METEO | simulation : grille %d x %d de %.0f km, %lld pas (%.2f ms en moyenne, dernier %.2f ms), %d systemes, nuages %.0f %%, pluie sur %.0f %% des terres, max %.1f mm/h, %d cellules d'orage"),
				Sim.GetSize(), Sim.GetSize(), Sim.GetCellM() / 1000.0, Sub->StepCount, Sub->StepCount > 0 ? Sub->TotalStepMs / Sub->StepCount : 0.0, St.Ms,
				St.Systems, St.MeanCloud * 100.0f, St.RainingPct, St.MaxPrecipMmH, St.StormCells);
			for (const FWeatherSystem& S : Sim.GetSystems())
			{
				UE_LOG(LogVoxelWeather, Display, TEXT("METEO |   %s %lld%s : centre (%.0f, %.0f) km, %+.1f hPa (pleine force %+.0f), rayon %.0f km, %.1f / %.1f jours, %.0f km/h"),
					S.bLow ? TEXT("depression") : TEXT("anticyclone"), S.Id, S.bForced ? TEXT(" (posee a la main)") : TEXT(""),
					S.XM / 1000.0, S.YM / 1000.0, S.StrengthHPa * S.Envelope, S.StrengthHPa, S.RadiusM / 1000.0f, S.AgeDays, S.LifeDays,
					FMath::Sqrt(S.VelX * S.VelX + S.VelY * S.VelY) * 3.6f);
			}
			double XM = 0.0, YM = 0.0;
			if (Sub->WorldToDomainM(Where, XM, YM))
			{
				const FIntPoint C = Sim.CellAt(XM, YM);
				const FWeatherCell Cell = Sim.GetCell(C.X, C.Y);
				UE_LOG(LogVoxelWeather, Display, TEXT("METEO |   cellule du joueur (%d, %d) : %s | ascendance %.2f"), C.X, C.Y, *Describe(Cell), Cell.Lift);
				UE_LOG(LogVoxelWeather, Display, TEXT("METEO |   normale de la saison a cette heure %.1f C, altitude moyenne %.0f m, eau %.0f %%, pluie annuelle de la carte %.0f mm"),
					Sim.GetClimateTempC(C.X, C.Y), Sim.GetElevationM(C.X, C.Y), Sim.GetWaterFraction(C.X, C.Y) * 100.0f, Sim.GetMapAnnualPrecipMm(C.X, C.Y));
			}
			const double Elapsed = Sub->FirstSendRealSeconds > 0.0 ? FPlatformTime::Seconds() - Sub->FirstSendRealSeconds : 0.0;
			UE_LOG(LogVoxelWeather, Display, TEXT("METEO |   envoye : %d etats, %.1f Ko, soit %.0f octets/s pour tous les joueurs"),
				Sub->SentSnapshots, Sub->SentBytes / 1024.0, Elapsed > 1.0 ? Sub->SentBytes / Elapsed : 0.0);
		}
		else
		{
			UE_LOG(LogVoxelWeather, Display, TEXT("METEO | pas de simulation sur cette machine (client, ou carte et horloge pas encore pretes)"));
		}
		const UWeatherClientComponent* Comp = Sub->FindLocalClientComponent();
		const UWorldClockSubsystem* Clock = UWorldClockSubsystem::Get(World);
		FWeatherCell Here;
		if (Comp && Comp->HasData() && Clock && Clock->IsReady() && Comp->SampleAt(Where, Clock->GetGameSeconds(), Here))
		{
			UE_LOG(LogVoxelWeather, Display, TEXT("METEO |   recu par ce joueur (interpole) : %s | %d etats, %.1f Ko"),
				*Describe(Here), Comp->GetReceivedCount(), Comp->GetReceivedBytes() / 1024.0);
		}
		else
		{
			UE_LOG(LogVoxelWeather, Display, TEXT("METEO |   ce joueur n'a encore rien recu"));
		}
	}
}

static FAutoConsoleCommandWithWorldAndArgs GWeatherInfoCmd(
	TEXT("Weather.Info"),
	TEXT("Meteo : simulation, systemes de pression, meteo au joueur, bande passante."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			WeatherCommands::Info(World);
		}));

static FAutoConsoleCommandWithWorldAndArgs GWeatherDebugCmd(
	TEXT("Weather.Debug"),
	TEXT("Weather.Debug <nuages|pluie|temperature|vent|pression|humidite|orages|off> : cellules recues autour du joueur."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UWeatherSubsystem* Sub = UWeatherSubsystem::Get(World);
			EWeatherDebugField F = EWeatherDebugField::Cloud;
			if (!Sub || (Args.Num() > 0 && !UWeatherSubsystem::ParseField(Args[0], F)))
			{
				UE_LOG(LogVoxelWeather, Warning, TEXT("METEO | champ inconnu. Choix : nuages pluie temperature vent pression humidite orages off"));
				return;
			}
			Sub->LocalDebugField = F;
		}));

static FAutoConsoleCommandWithWorldAndArgs GWeatherMapCmd(
	TEXT("Weather.Map"),
	TEXT("Weather.Map <nuages|pluie|temperature|vent|pression|humidite|orages|off> : tout le domaine (machine qui simule)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UWeatherSubsystem* Sub = UWeatherSubsystem::Get(World);
			EWeatherDebugField F = EWeatherDebugField::Pressure;
			if (!Sub || (Args.Num() > 0 && !UWeatherSubsystem::ParseField(Args[0], F)))
			{
				UE_LOG(LogVoxelWeather, Warning, TEXT("METEO | champ inconnu. Choix : nuages pluie temperature vent pression humidite orages off"));
				return;
			}
			Sub->MapDebugField = F;
		}));

static FAutoConsoleCommandWithWorldAndArgs GWeatherSpawnCmd(
	TEXT("Weather.Spawn"),
	TEXT("Weather.Spawn <low|high> [hPa=20] [rayon km=400] [jours=2] : pose une depression ou un anticyclone sur le joueur (serveur)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UWeatherSubsystem* Sub = UWeatherSubsystem::Get(World);
			const bool bLow = Args.Num() == 0 || !Args[0].Equals(TEXT("high"), ESearchCase::IgnoreCase);
			const float HPa = Args.Num() > 1 ? FCString::Atof(*Args[1]) : 20.0f;
			const float RadiusKm = Args.Num() > 2 ? FCString::Atof(*Args[2]) : 400.0f;
			const float Days = Args.Num() > 3 ? FCString::Atof(*Args[3]) : 2.0f;
			if (!Sub || !Sub->SpawnSystemAt(WeatherCommands::PlayerLocation(World), bLow, HPa, RadiusKm, Days))
			{
				UE_LOG(LogVoxelWeather, Warning, TEXT("METEO | Weather.Spawn : seulement sur la machine qui simule (serveur, solo)"));
				return;
			}
			UE_LOG(LogVoxelWeather, Display, TEXT("METEO | %s de %.0f hPa, rayon %.0f km, %.1f jours, posee sur le joueur (visible au prochain pas)"),
				bLow ? TEXT("depression") : TEXT("anticyclone"), HPa, RadiusKm, Days);
		}));

static FAutoConsoleCommandWithWorldAndArgs GWeatherBenchCmd(
	TEXT("Weather.Bench"),
	TEXT("Weather.Bench [pas=50] : temps d'un pas de simulation, mesure sur une copie (la vraie meteo n'avance pas)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UWeatherSubsystem* Sub = UWeatherSubsystem::Get(World);
			if (!Sub || !Sub->IsSimulating())
			{
				UE_LOG(LogVoxelWeather, Warning, TEXT("METEO | Weather.Bench : seulement sur la machine qui simule"));
				return;
			}
			const int32 Steps = Args.Num() > 0 ? FMath::Clamp(FCString::Atoi(*Args[0]), 1, 10000) : 50;
			FWeatherSim Copy = Sub->GetSim();
			const double StepSec = Copy.GetParams().StepGameMinutes * 60.0;
			const double T0 = FPlatformTime::Seconds();
			double Worst = 0.0;
			for (int32 K = 0; K < Steps; ++K)
			{
				Copy.Step(StepSec);
				Worst = FMath::Max(Worst, Copy.GetLastStats().Ms);
			}
			const double Ms = (FPlatformTime::Seconds() - T0) * 1000.0 / Steps;
			const double RealSecondsPerStep = StepSec / 24.0;   // a la vitesse par defaut de l'horloge
			UE_LOG(LogVoxelWeather, Display, TEXT("METEO | banc : %d pas, %.2f ms par pas (pire %.2f ms) ; un pas toutes les %.0f s reelles a la vitesse 24 = %.3f %% d'un coeur"),
				Steps, Ms, Worst, RealSecondsPerStep, 100.0 * Ms / 1000.0 / RealSecondsPerStep);
		}));

static FAutoConsoleCommandWithWorldAndArgs GWeatherRestartCmd(
	TEXT("Weather.Restart"),
	TEXT("Relit les reglages de la meteo (Parametres du projet > Jeu > Meteo) et repart de l'heure actuelle."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (UWeatherSubsystem* Sub = UWeatherSubsystem::Get(World))
			{
				Sub->Restart();
			}
		}));
