// Commandes de console de la meteo (mission meteo, phase 2).
//   Weather.Info                       : etat de la simulation, systemes, meteo au joueur, bande passante
//   Weather.Debug <champ|off>          : carte des cellules recues autour du joueur (en haut a droite)
//   Weather.Map <champ|off>            : tout le domaine, sur la machine qui simule (en haut a gauche)
//   Weather.Spawn <low|high> [hPa] [rayon km] [jours] : pose une depression ou un anticyclone sur le joueur
//   Weather.Bench [pas]                : temps d'un pas de simulation, sur une copie
//   Weather.Restart                    : relit les reglages et repart de l'heure actuelle
// Phase 3 (rendu) :
//   Weather.Force <mm/h> [neige 0..1] [nuages 0..1] [orage 0..1] | off : impose une meteo a l'AFFICHAGE local
//   Weather.Lightning [n=1] [ciel]     : n eclairs autour du joueur, decides par le serveur ("ciel" : dans le nuage)
//   Weather.RenderInfo                 : etat du rendu (qualite, gouttes, humidite du sol, eclairs)
//   Weather.RenderBench [images=120]   : temps GPU, rendu coupe puis qualites 0 a 3, sous un orage impose
//   Weather.ShelterTest                : verifie la carte d'abri (sens de l'image, unite) contre des rayons
//   Weather.Quality 0..3, Weather.Render 0|1 : variables de console (WeatherRenderSubsystem.cpp)
// Phase 4 (brouillard) :
//   Weather.FogInfo                    : facteurs du brouillard, creux trouves, volumes affiches
//   Weather.FogForce <vallee> [mer] [brume] | off : impose la force des brouillards (0..1) a l'affichage local
//   Weather.FogTestBasin <rayon m> | 0 : un creux de test sous la camera, pour voir le brouillard de vallee partout
//   Weather.FogBench [images=120]      : temps GPU, brouillard coupe puis en marche puis camera dans un creux
//   Weather.Fog 0|1                    : variable de console (WeatherFogSubsystem.cpp)
// Champs : nuages, pluie, temperature, vent, pression, humidite, orages (ou cloud, rain, temp, wind, pressure, humidity, storm),
//          et depuis la phase 5 : neige (au sol), glace, vegetation ; sur le serveur seulement (Weather.Map) : sol, debit, recolte.
// Phase 5 (saisons) :
//   Weather.Season                     : sol, neige, glace, debit, vegetation et cultures au joueur ; recoltes de l'annee
//   Weather.SeasonBench [images=120]   : temps GPU de la neige au sol, avec captures

#include "Weather/WeatherSubsystem.h"
#include "Weather/WeatherClientComponent.h"
#include "Weather/WeatherRenderSubsystem.h"
#include "Weather/WeatherFogSubsystem.h"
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
			UE_LOG(LogVoxelWeather, Display, TEXT("METEO | simulation : grille %d x %d de %.0f km, %lld pas (%.2f ms en moyenne, dernier %.2f ms dont sol %.2f ms), %d systemes, nuages %.0f %%, pluie sur %.0f %% des terres, max %.1f mm/h, %d cellules d'orage"),
				Sim.GetSize(), Sim.GetSize(), Sim.GetCellM() / 1000.0, Sub->StepCount, Sub->StepCount > 0 ? Sub->TotalStepMs / Sub->StepCount : 0.0, St.Ms, St.SurfaceMs,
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
	TEXT("Weather.Debug <nuages|pluie|temperature|vent|pression|humidite|orages|neige|glace|vegetation|off> : cellules recues autour du joueur."),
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
	TEXT("Weather.Map <nuages|pluie|temperature|vent|pression|humidite|orages|neige|glace|vegetation|sol|debit|recolte|off> : tout le domaine (machine qui simule)."),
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
			double SurfaceMs = 0.0;
			for (int32 K = 0; K < Steps; ++K)
			{
				Copy.Step(StepSec);
				Worst = FMath::Max(Worst, Copy.GetLastStats().Ms);
				SurfaceMs += Copy.GetLastStats().SurfaceMs;
			}
			const double Ms = (FPlatformTime::Seconds() - T0) * 1000.0 / Steps;
			const double RealSecondsPerStep = StepSec / 24.0;   // a la vitesse par defaut de l'horloge
			UE_LOG(LogVoxelWeather, Display, TEXT("METEO | banc : %d pas, %.2f ms par pas (pire %.2f ms) ; un pas toutes les %.0f s reelles a la vitesse 24 = %.3f %% d'un coeur"),
				Steps, Ms, Worst, RealSecondsPerStep, 100.0 * Ms / 1000.0 / RealSecondsPerStep);
			UE_LOG(LogVoxelWeather, Display, TEXT("METEO | banc : dont %.3f ms par pas pour le sol et la saison (phase 5) ; sans eux : %.2f ms"),
				SurfaceMs / Steps, Ms - SurfaceMs / Steps);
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

// ---------------------------------------------------------------------
//  Phase 3 : rendu
// ---------------------------------------------------------------------

static FAutoConsoleCommandWithWorldAndArgs GWeatherForceCmd(
	TEXT("Weather.Force"),
	TEXT("Weather.Force <mm/h> [neige 0..1] [nuages 0..1] [orage 0..1] [neige au sol cm] [vegetation 0..1] [automne 0..1] | off : impose une meteo a l'affichage de CETTE machine (rien n'est envoye)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UWeatherRenderSubsystem* Render = UWeatherRenderSubsystem::Get(World);
			if (!Render)
			{
				return;
			}
			if (Args.Num() == 0 || Args[0].Equals(TEXT("off"), ESearchCase::IgnoreCase))
			{
				Render->ClearForced();
				UE_LOG(LogVoxelWeather, Display, TEXT("METEO | affichage : retour a la meteo recue"));
				return;
			}
			FWeatherCell C;
			C.PrecipMmH = FMath::Max(FCString::Atof(*Args[0]), 0.0f);
			C.Snow = Args.Num() > 1 ? FMath::Clamp(FCString::Atof(*Args[1]), 0.0f, 1.0f) : 0.0f;
			C.Cloud = Args.Num() > 2 ? FMath::Clamp(FCString::Atof(*Args[2]), 0.0f, 1.0f) : (C.PrecipMmH > 0.0f ? 1.0f : 0.3f);
			C.Storm = Args.Num() > 3 ? FMath::Clamp(FCString::Atof(*Args[3]), 0.0f, 1.0f) : 0.0f;
			C.TempC = C.Snow > 0.5f ? -3.0f : 14.0f;
			C.Humidity = 0.9f;
			C.WindU = 5.0f;
			C.WindV = 2.0f;
			// Phase 5 : le sol et la saison (par defaut : rien au sol, vegetation d'ete).
			C.SnowDepthCm = Args.Num() > 4 ? FMath::Max(FCString::Atof(*Args[4]), 0.0f) : 0.0f;
			C.Green = Args.Num() > 5 ? FMath::Clamp(FCString::Atof(*Args[5]), 0.0f, 1.0f) : 1.0f;
			C.Autumn = Args.Num() > 6 ? FMath::Clamp(FCString::Atof(*Args[6]), 0.0f, 1.0f) : 0.0f;
			C.IceCm = C.TempC < 0.0f ? 20.0f : 0.0f;
			Render->SetForced(C);
			UE_LOG(LogVoxelWeather, Display, TEXT("METEO | affichage impose : %.1f mm/h, neige %.0f %%, nuages %.0f %%, orage %.0f %%, %.0f cm de neige au sol, vegetation %.0f %%, automne %.0f %% (Weather.Force off pour revenir)"),
				C.PrecipMmH, C.Snow * 100.0f, C.Cloud * 100.0f, C.Storm * 100.0f, C.SnowDepthCm, C.Green * 100.0f, C.Autumn * 100.0f);
		}));

static FAutoConsoleCommandWithWorldAndArgs GWeatherLightningCmd(
	TEXT("Weather.Lightning"),
	TEXT("Weather.Lightning [n=1] [ciel] : n eclairs a 1-5 km du joueur, decides par le serveur et envoyes comme de vrais eclairs."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UWeatherSubsystem* Sub = UWeatherSubsystem::Get(World);
			const int32 Count = Args.Num() > 0 ? FMath::Clamp(FCString::Atoi(*Args[0]), 1, 20) : 1;
			const bool bGround = !(Args.Num() > 1 && Args[1].Equals(TEXT("ciel"), ESearchCase::IgnoreCase));
			const FVector Where = WeatherCommands::PlayerLocation(World);
			FRandomStream Rng((int32)(FPlatformTime::Cycles() & 0x7FFFFFFF));
			for (int32 K = 0; K < Count; ++K)
			{
				// A 1-5 km, dans une direction au hasard : assez pres pour bien voir, assez loin pour voir le trace entier.
				const float Angle = Rng.FRandRange(0.0f, 2.0f * PI);
				const float Dist = Rng.FRandRange(100000.0f, 500000.0f);
				const FVector P = Where + FVector(FMath::Cos(Angle) * Dist, FMath::Sin(Angle) * Dist, 0.0f);
				if (!Sub || !Sub->StrikeAt(P, bGround, (uint8)Rng.RandRange(150, 255)))
				{
					UE_LOG(LogVoxelWeather, Warning, TEXT("METEO | Weather.Lightning : seulement sur la machine qui simule (serveur, solo)"));
					return;
				}
			}
			UE_LOG(LogVoxelWeather, Display, TEXT("METEO | %d eclair(s) %s envoye(s) aux joueurs proches"), Count, bGround ? TEXT("au sol") : TEXT("dans le nuage"));
		}));

static FAutoConsoleCommandWithWorldAndArgs GWeatherRenderInfoCmd(
	TEXT("Weather.RenderInfo"),
	TEXT("Etat du rendu de la meteo sur cette machine."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const UWeatherRenderSubsystem* Render = UWeatherRenderSubsystem::Get(World);
			const UWeatherSubsystem* Sub = UWeatherSubsystem::Get(World);
			if (!Render)
			{
				return;
			}
			Render->LogDiagnostics();
			const FWeatherRenderStats& S = Render->GetStats();
			if (S.bAssetsMissing)
			{
				UE_LOG(LogVoxelWeather, Warning, TEXT("METEO | rendu : materiaux absents (lancer -run=WeatherAssets)"));
			}
			UE_LOG(LogVoxelWeather, Display, TEXT("METEO | rendu : qualite %d, materiau des nuages %s%s, %d gouttes dont %.0f %% affichees (neige %.0f %%), sol mouille a %.0f %%, %d envois de couverture, %d captures d'abri, %d eclairs dessines"),
				S.Quality, S.bCloudMaterialApplied ? TEXT("en place") : TEXT("pas encore"), Render->IsForced() ? TEXT(" (meteo IMPOSEE)") : TEXT(""),
				S.Drops, S.VisibleShare * 100.0f, S.SnowShare * 100.0f, S.Wetness * 100.0f, S.CoverageUploads, S.OcclusionCaptures, S.BoltsShown);
			UE_LOG(LogVoxelWeather, Display, TEXT("METEO | rendu : neige au sol %.1f cm (decal %s), collection MPC_WeatherSeason %s"),
				S.SnowDepthCm, S.SnowDepthCm > 0.3f ? TEXT("affiche") : TEXT("cache"), S.bSeasonCollection ? TEXT("en place") : TEXT("ABSENTE (relancer -run=WeatherAssets)"));
			if (const UWeatherClientComponent* Comp = Sub ? Sub->FindLocalClientComponent() : nullptr)
			{
				UE_LOG(LogVoxelWeather, Display, TEXT("METEO | rendu : %d eclairs recus du serveur"), Comp->GetReceivedStrikes());
			}
			if (Sub && Sub->IsSimulating())
			{
				UE_LOG(LogVoxelWeather, Display, TEXT("METEO | serveur : %d eclairs decides, %.1f Ko envoyes pour eux"), Sub->StrikeCount, Sub->StrikeSentBytes / 1024.0);
			}
		}));

static FAutoConsoleCommandWithWorldAndArgs GWeatherRenderBenchCmd(
	TEXT("Weather.RenderBench"),
	TEXT("Weather.RenderBench [images=120] : temps GPU moyen, rendu coupe puis qualites 0 a 3, sous un orage impose. Resultat dans le log."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (UWeatherRenderSubsystem* Render = UWeatherRenderSubsystem::Get(World))
			{
				Render->StartGpuBench(Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 120);
			}
		}));

static FAutoConsoleCommandWithWorldAndArgs GWeatherSeasonBenchCmd(
	TEXT("Weather.SeasonBench"),
	TEXT("Weather.SeasonBench [images=120] : temps GPU de la neige au sol (sans neige, 30 cm, 4 cm, sans neige), une capture par reglage. Resultat dans le log."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (UWeatherRenderSubsystem* Render = UWeatherRenderSubsystem::Get(World))
			{
				Render->StartSeasonBench(Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 120);
			}
		}));

static FAutoConsoleCommandWithWorldAndArgs GWeatherShelterTestCmd(
	TEXT("Weather.ShelterTest"),
	TEXT("Verifie la carte d'abri contre des rayons tires vers le bas (qualite 2 ou 3, pluie affichee). Resultat dans le log."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (UWeatherRenderSubsystem* Render = UWeatherRenderSubsystem::Get(World))
			{
				Render->RequestShelterTest();
				UE_LOG(LogVoxelWeather, Display, TEXT("METEO | test de l'abri : en attente d'une capture au-dessus du terrain"));
			}
		}));

static FAutoConsoleCommandWithWorldAndArgs GWeatherFogInfoCmd(
	TEXT("Weather.FogInfo"),
	TEXT("Etat du brouillard : facteurs (humidite, calme, ciel, pluie, heure, soleil), creux du relief trouves, volumes affiches."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (const UWeatherFogSubsystem* Fog = UWeatherFogSubsystem::Get(World))
			{
				Fog->LogInfo();
			}
		}));

static FAutoConsoleCommandWithWorldAndArgs GWeatherFogForceCmd(
	TEXT("Weather.FogForce"),
	TEXT("Weather.FogForce <vallee 0..1> [mer 0..1] [brume 0..1] | off : impose la force des brouillards a l'affichage de CETTE machine."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UWeatherFogSubsystem* Fog = UWeatherFogSubsystem::Get(World);
			if (!Fog)
			{
				return;
			}
			if (Args.Num() == 0 || Args[0].Equals(TEXT("off"), ESearchCase::IgnoreCase))
			{
				Fog->ClearForced();
				UE_LOG(LogVoxelWeather, Display, TEXT("METEO | brouillard : retour a la meteo recue"));
				return;
			}
			const float V = FCString::Atof(*Args[0]);
			const float S = Args.Num() > 1 ? FCString::Atof(*Args[1]) : 0.0f;
			const float H = Args.Num() > 2 ? FCString::Atof(*Args[2]) : 0.0f;
			Fog->SetForced(V, S, H);
			UE_LOG(LogVoxelWeather, Display, TEXT("METEO | brouillard impose : vallee %.2f, mer %.2f, brume %.2f"), V, S, H);
		}));

static FAutoConsoleCommandWithWorldAndArgs GWeatherFogTestBasinCmd(
	TEXT("Weather.FogTestBasin"),
	TEXT("Weather.FogTestBasin <rayon en m> | 0 : pose un creux de test sous la camera (il recoit le brouillard de vallee)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (UWeatherFogSubsystem* Fog = UWeatherFogSubsystem::Get(World))
			{
				Fog->SetTestBasin(Args.Num() > 0 ? FCString::Atod(*Args[0]) : 0.0);
			}
		}));

static FAutoConsoleCommandWithWorldAndArgs GWeatherFogBenchCmd(
	TEXT("Weather.FogBench"),
	TEXT("Weather.FogBench [images=120] : temps GPU, brouillard coupe, en marche au maximum, camera dans un creux plein. Resultat dans le log."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (UWeatherFogSubsystem* Fog = UWeatherFogSubsystem::Get(World))
			{
				Fog->StartGpuBench(Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 120);
			}
		}));

static FAutoConsoleCommandWithWorldAndArgs GWeatherSeasonCmd(
	TEXT("Weather.Season"),
	TEXT("Saison au joueur (serveur) : neige au sol, glace, sol, debit des rivieres, vegetation, cultures ; recoltes de l'annee sur tout le domaine."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const UWeatherSubsystem* Sub = UWeatherSubsystem::Get(World);
			FWeatherSurfaceCell S;
			if (!Sub || !Sub->GetSurfaceAt(WeatherCommands::PlayerLocation(World), S))
			{
				UE_LOG(LogVoxelWeather, Display, TEXT("METEO | saison : la simulation ne tourne pas sur cette machine (client) : voir Weather.Debug neige|glace|vegetation"));
				return;
			}
			const FWeatherSim& Sim = Sub->GetSim();
			double XM = 0.0, YM = 0.0;
			Sub->WorldToDomainM(WeatherCommands::PlayerLocation(World), XM, YM);
			const FIntPoint C = Sim.CellAt(XM, YM);
			const FWeatherCell Cell = Sim.GetCell(C.X, C.Y);
			UE_LOG(LogVoxelWeather, Display, TEXT("METEO | saison au joueur : neige au sol %.0f cm (%.0f mm d'eau, %.0f jours), fonte %.1f mm/jour, glace %.0f cm, moyenne de 10 jours %.1f C"),
				Cell.SnowDepthCm, S.SnowWaterMm, S.SnowAgeDays, S.MeltMmDay, S.IceCm, S.T10);
			UE_LOG(LogVoxelWeather, Display, TEXT("METEO | saison au joueur : sol plein a %.0f %%, debit des rivieres x%.2f du debit moyen (%s), vegetation %.0f %%, automne %.0f %%"),
				S.Soil * 100.0f, S.FlowFactor, S.FlowFactor > 2.0f ? TEXT("CRUE") : (S.FlowFactor < 0.5f ? TEXT("etiage") : TEXT("normal")), S.Green * 100.0f, S.Autumn * 100.0f);
			if (S.CropStage == 1)
			{
				UE_LOG(LogVoxelWeather, Display, TEXT("METEO | saison au joueur : cultures en croissance depuis %.0f jours, %.0f / %.0f degres-jours, degats %.0f %%, recolte attendue %.0f %%"),
					S.CropDays, S.CropGDD, Sim.GetParams().CropGDD, S.CropDamage * 100.0f, S.CropOutlook * 100.0f);
			}
			else
			{
				UE_LOG(LogVoxelWeather, Display, TEXT("METEO | saison au joueur : pas de culture en cours ; derniere recolte %s"),
					S.LastYield >= 0.0f ? *FString::Printf(TEXT("%.0f %% (jour %d)"), S.LastYield * 100.0f, S.LastHarvestDay) : TEXT("aucune encore"));
			}
			// Tout le domaine : neige sur les terres, et recoltes des 365 derniers jours.
			const int64 Today = (int64)FMath::FloorToDouble(Sim.GetTime() / 86400.0);
			int32 Land = 0, Snowy = 0, Growing = 0, Harvested = 0, Poor = 0;
			double YieldSum = 0.0;
			const double T0 = FPlatformTime::Seconds();
			for (int32 J = 0; J < Sim.GetSize(); ++J)
			{
				for (int32 I = 0; I < Sim.GetSize(); ++I)
				{
					if (Sim.GetWaterFraction(I, J) > 0.5f)
					{
						continue;
					}
					++Land;
					const FWeatherSurfaceCell& X = Sim.GetSurface(I, J);
					Snowy += Sim.GetCell(I, J).SnowDepthCm >= 1.0f ? 1 : 0;
					Growing += X.CropStage == 1 ? 1 : 0;
					if (X.LastYield >= 0.0f && Today - X.LastHarvestDay < 365)
					{
						++Harvested;
						YieldSum += X.LastYield;
						Poor += X.LastYield < 0.5f ? 1 : 0;
					}
				}
			}
			UE_LOG(LogVoxelWeather, Display, TEXT("METEO | saison, tout le domaine : neige sur %.0f %% des terres, cultures en croissance sur %.0f %%, %d cellules recoltees cette annee (rendement moyen %.0f %%, %d sous 50 %% : disette possible) [%.1f ms]"),
				Land > 0 ? 100.0f * Snowy / Land : 0.0f, Land > 0 ? 100.0f * Growing / Land : 0.0f, Harvested, Harvested > 0 ? 100.0 * YieldSum / Harvested : 0.0, Poor,
				(FPlatformTime::Seconds() - T0) * 1000.0);
		}));
