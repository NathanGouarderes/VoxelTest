#include "Clock/WorldClock.h"
#include "Clock/WorldClockSubsystem.h"
#include "VoxelWeatherModule.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

// =====================================================================
//  Commandes de debug de l'horloge (console : touche ²).
//    Clock.Info                       date, saison, vitesse, soleil a la camera, ecart client / serveur
//    Clock.Rate <x>                   x secondes de jeu par seconde reelle (24 = 1 jour par heure)
//    Clock.Pause [0|1]                arrete ou relance le temps (sans argument : bascule)
//    Clock.Skip <heures>              avance de N heures de jeu (decimales permises, jamais en arriere)
//    Clock.Set <jour> <heure> [min]   va a la PROCHAINE occurrence du jour (1 .. 365) et de l'heure
//    Clock.Save                       ecrit l'heure tout de suite
//  Les commandes qui MODIFIENT agissent sur le serveur. En PIE (un seul processus), elles trouvent
//  le monde serveur meme si on les tape dans la fenetre d'un client. Sur un vrai client distant :
//  refusees, a taper dans la console du serveur.
// =====================================================================
namespace WorldClockCommands
{
	AWorldClock* FindClockIn(const UWorld* World)
	{
		const UWorldClockSubsystem* Subsystem = UWorldClockSubsystem::Get(World);
		return Subsystem ? Subsystem->GetClock() : nullptr;
	}

	// L'horloge qui fait autorite : celle de ce monde s'il est serveur, sinon celle d'un monde serveur
	// du meme processus (PIE).
	AWorldClock* FindAuthorityClock(const UWorld* From)
	{
		if (From && From->GetNetMode() != NM_Client)
		{
			return FindClockIn(From);
		}
		if (!GEngine)
		{
			return nullptr;
		}
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			const UWorld* World = Context.World();
			if (World && World != From
				&& (Context.WorldType == EWorldType::PIE || Context.WorldType == EWorldType::Game)
				&& World->GetNetMode() != NM_Client)
			{
				if (AWorldClock* Clock = FindClockIn(World))
				{
					return Clock;
				}
			}
		}
		return nullptr;
	}

	AWorldClock* RequireAuthorityClock(const UWorld* From)
	{
		AWorldClock* Clock = FindAuthorityClock(From);
		if (!Clock)
		{
			UE_LOG(LogVoxelWeather, Warning, TEXT("HORLOGE | pas d'horloge serveur dans ce processus : tape la commande dans la console du serveur"));
		}
		return Clock;
	}

	FString FormatHour(double Hour)
	{
		const int32 TotalMinutes = FMath::RoundToInt(Hour * 60.0);
		return FString::Printf(TEXT("%02d:%02d"), TotalMinutes / 60, TotalMinutes % 60);
	}

	void Info(const TArray<FString>& Args, UWorld* World)
	{
		const AWorldClock* Clock = FindClockIn(World);
		if (!Clock)
		{
			UE_LOG(LogVoxelWeather, Display, TEXT("HORLOGE | pas encore d'horloge dans ce monde (client : elle arrive par le reseau)"));
			return;
		}
		const FWorldClockState& S = Clock->GetState();
		UE_LOG(LogVoxelWeather, Display, TEXT("HORLOGE | %s | vitesse %.2f s de jeu/s (1 jour = %.1f min reelles)%s | revision %u"),
			*SimCalendar::FormatDate(Clock->GetSimTime()), S.Rate, S.Rate > 0.0 ? 1440.0 / S.Rate : 0.0,
			S.bPaused ? TEXT(" | EN PAUSE") : TEXT(""), S.Revision);

		// Soleil a la camera du joueur local (comme le pilotage de la lumiere).
		FVector ViewCm = FVector::ZeroVector;
		if (APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr)
		{
			FRotator ViewRotation;
			PC->GetPlayerViewPoint(ViewCm, ViewRotation);
		}
		const FSimSunState Sun = Clock->GetSunAt(ViewCm);
		UE_LOG(LogVoxelWeather, Display, TEXT("HORLOGE | soleil a la latitude %.2f : hauteur %.1f deg, azimut %.0f deg (0 nord, 90 est) | lever %s, coucher %s, jour de %.1f h"),
			Clock->GetLatitudeAt(ViewCm), Sun.ElevationDeg, Sun.AzimuthDeg,
			*FormatHour(Sun.SunriseHour), *FormatHour(Sun.SunsetHour), Sun.DayLengthHours);

		// Test de synchronisation : en PIE, on compare avec l'horloge du serveur du meme processus.
		if (World && World->GetNetMode() == NM_Client)
		{
			if (const AWorldClock* ServerClock = FindAuthorityClock(World))
			{
				const double Gap = Clock->GetGameSeconds() - ServerClock->GetGameSeconds();
				UE_LOG(LogVoxelWeather, Display, TEXT("HORLOGE | ecart client - serveur : %+.2f s de jeu (%+.3f s reelles)"),
					Gap, S.Rate > 0.0 ? Gap / S.Rate : 0.0);
			}
		}
	}

	void Rate(const TArray<FString>& Args, UWorld* World)
	{
		if (Args.Num() < 1)
		{
			UE_LOG(LogVoxelWeather, Display, TEXT("HORLOGE | usage : Clock.Rate <secondes de jeu par seconde reelle>  (24 = 1 jour par heure, 8 = 1 jour en 3 h)"));
			return;
		}
		if (AWorldClock* Clock = RequireAuthorityClock(World))
		{
			Clock->SetRate(FCString::Atod(*Args[0]));
		}
	}

	void Pause(const TArray<FString>& Args, UWorld* World)
	{
		if (AWorldClock* Clock = RequireAuthorityClock(World))
		{
			const bool bPause = Args.Num() >= 1 ? (FCString::Atoi(*Args[0]) != 0) : !Clock->GetState().bPaused;
			Clock->SetPaused(bPause);
		}
	}

	void Skip(const TArray<FString>& Args, UWorld* World)
	{
		const double Hours = Args.Num() >= 1 ? FCString::Atod(*Args[0]) : 0.0;
		const int64 Seconds = (int64)FMath::RoundToDouble(Hours * 3600.0);
		if (Seconds <= 0)
		{
			UE_LOG(LogVoxelWeather, Display, TEXT("HORLOGE | usage : Clock.Skip <heures>, positif (le temps ne recule jamais)"));
			return;
		}
		if (AWorldClock* Clock = RequireAuthorityClock(World))
		{
			Clock->SkipGameSeconds(Seconds);
		}
	}

	void Set(const TArray<FString>& Args, UWorld* World)
	{
		if (Args.Num() < 2)
		{
			UE_LOG(LogVoxelWeather, Display, TEXT("HORLOGE | usage : Clock.Set <jour 1..365> <heure 0..23> [minute]  (ex. : Clock.Set 172 12 = 21 juin a midi)"));
			return;
		}
		const int32 Day1 = FCString::Atoi(*Args[0]);
		const int32 Hour = FCString::Atoi(*Args[1]);
		const int32 Minute = Args.Num() >= 3 ? FCString::Atoi(*Args[2]) : 0;
		if (AWorldClock* Clock = RequireAuthorityClock(World))
		{
			if (!Clock->JumpToNext(Day1 - 1, Hour, Minute))
			{
				UE_LOG(LogVoxelWeather, Warning, TEXT("HORLOGE | date refusee : jour 1..365, heure 0..23, minute 0..59"));
			}
		}
	}

	void Save(const TArray<FString>& Args, UWorld* World)
	{
		if (const AWorldClock* Clock = RequireAuthorityClock(World))
		{
			FString Message;
			const bool bOk = Clock->SaveNow(/*bSynchronous*/ true, Message);
			UE_LOG(LogVoxelWeather, Display, TEXT("HORLOGE | %s%s"), bOk ? TEXT("") : TEXT("ECHEC : "), *Message);
		}
	}

	FAutoConsoleCommandWithWorldAndArgs InfoCmd(TEXT("Clock.Info"),
		TEXT("Date, saison, vitesse, soleil a la camera, ecart client / serveur"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Info));
	FAutoConsoleCommandWithWorldAndArgs RateCmd(TEXT("Clock.Rate"),
		TEXT("Clock.Rate <x> : x secondes de jeu par seconde reelle (serveur)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Rate));
	FAutoConsoleCommandWithWorldAndArgs PauseCmd(TEXT("Clock.Pause"),
		TEXT("Clock.Pause [0|1] : arrete ou relance le temps du monde (serveur)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Pause));
	FAutoConsoleCommandWithWorldAndArgs SkipCmd(TEXT("Clock.Skip"),
		TEXT("Clock.Skip <heures> : avance le temps (serveur)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Skip));
	FAutoConsoleCommandWithWorldAndArgs SetCmd(TEXT("Clock.Set"),
		TEXT("Clock.Set <jour 1..365> <heure> [minute] : prochaine occurrence de cette date (serveur)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Set));
	FAutoConsoleCommandWithWorldAndArgs SaveCmd(TEXT("Clock.Save"),
		TEXT("Ecrit l'heure du monde sur le disque tout de suite (serveur)"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Save));
}
