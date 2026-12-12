#include "Clock/WorldClock.h"
#include "Clock/WorldClockSubsystem.h"
#include "VoxelWeatherModule.h"

#include "Components/LightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Misc/Crc.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "Net/UnrealNetwork.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "Tasks/Task.h"

// =====================================================================
//  Fichier de l'heure : Saved/VoxelWorld/<slot>.vxclock, 20 octets, petit-boutiste.
//      uint32 Magic 'VXCK' | uint32 Version | int64 secondes de jeu | uint32 CRC32 des 16 octets precedents
//  Fichier SEPARE du .vxsave : la persistance du monde (ChunckManagerPersistence) n'est pas encore
//  commitee, je n'y touche pas. Quand elle le sera, ce bloc deviendra une section 'CLCK' du .vxsave.
//  La vitesse n'est PAS sauvegardee : c'est un reglage ; une acceleration de debug ne survit pas au redemarrage.
// =====================================================================
namespace WorldClockSave
{
	constexpr uint32 Magic = 0x4B435856u;    // octets 'V','X','C','K' dans le fichier
	constexpr uint32 Version = 1;
	constexpr int32 FileBytes = 4 + 4 + 8 + 4;

	void Encode(int64 GameSeconds, TArray<uint8>& OutBytes)
	{
		OutBytes.Reset();
		FMemoryWriter Writer(OutBytes, /*bIsPersistent*/ true);
		uint32 M = Magic;
		uint32 V = Version;
		int64 S = GameSeconds;
		Writer << M << V << S;
		uint32 Crc = FCrc::MemCrc32(OutBytes.GetData(), OutBytes.Num());
		Writer << Crc;
	}

	bool Decode(const TArray<uint8>& Bytes, int64& OutGameSeconds, FString& OutError)
	{
		if (Bytes.Num() != FileBytes)
		{
			OutError = FString::Printf(TEXT("taille %d octets, %d attendus"), Bytes.Num(), FileBytes);
			return false;
		}
		FMemoryReader Reader(Bytes, /*bIsPersistent*/ true);
		uint32 M = 0, V = 0, Crc = 0;
		int64 S = 0;
		Reader << M << V << S << Crc;
		if (M != Magic)
		{
			OutError = TEXT("ce n'est pas un fichier d'horloge (signature)");
			return false;
		}
		if (V != Version)
		{
			OutError = FString::Printf(TEXT("version %u, ce jeu ne lit que la %u"), V, Version);
			return false;
		}
		// Le CRC couvre les 16 premiers octets : signature, version, heure.
		if (Crc != FCrc::MemCrc32(Bytes.GetData(), FileBytes - 4))
		{
			OutError = TEXT("somme de controle fausse (fichier abime)");
			return false;
		}
		OutGameSeconds = S;
		return true;
	}

	// Ecrit un fichier temporaire au nom unique puis le renomme : un arret brutal laisse l'ancien
	// fichier intact, et deux ecritures simultanees ne melangent jamais leurs octets.
	bool WriteAtomic(const FString& Path, const TArray<uint8>& Bytes, FString& OutError)
	{
		IFileManager& FileManager = IFileManager::Get();
		FileManager.MakeDirectory(*FPaths::GetPath(Path), /*Tree*/ true);
		const FString TempPath = Path + TEXT(".") + FGuid::NewGuid().ToString(EGuidFormats::Digits) + TEXT(".tmp");
		if (!FFileHelper::SaveArrayToFile(Bytes, *TempPath))
		{
			OutError = FString::Printf(TEXT("ecriture de %s impossible"), *TempPath);
			return false;
		}
		if (!FileManager.Move(*Path, *TempPath, /*bReplace*/ true))
		{
			FileManager.Delete(*TempPath);
			OutError = FString::Printf(TEXT("renommage vers %s impossible"), *Path);
			return false;
		}
		return true;
	}

	// Meme interrupteur que les journaux du monde : voxel.Save.Enabled 0 = rien n'est ecrit.
	// Lu par son NOM : ce module ne depend pas de VoxelModule. Variable absente = sauvegarde permise.
	bool IsSavingAllowed()
	{
		const IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(TEXT("voxel.Save.Enabled"));
		return Var == nullptr || Var->GetInt() != 0;
	}
}

namespace WorldClockDebug
{
	const TCHAR* NetRoleName(ENetMode Mode)
	{
		switch (Mode)
		{
		case NM_Standalone:      return TEXT("solo");
		case NM_DedicatedServer: return TEXT("serveur dedie");
		case NM_ListenServer:    return TEXT("serveur");
		case NM_Client:          return TEXT("client");
		default:                 return TEXT("?");
		}
	}
}

AWorldClock::AWorldClock()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;

	bReplicates = true;
	bAlwaysRelevant = true;      // l'heure concerne tous les joueurs, ou qu'ils soient
	SetNetUpdateFrequency(1.f);  // l'etat change rarement ; CommitState appelle ForceNetUpdate() quand il change

	// Une simple racine : l'acteur n'a ni rendu ni collision.
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AWorldClock::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AWorldClock, State);
}

FString AWorldClock::GetSavePath(const FString& Slot)
{
	const FString Clean = FPaths::MakeValidFileName(Slot.IsEmpty() ? FString(TEXT("World")) : Slot);
	return FPaths::ProjectSavedDir() / TEXT("VoxelWorld") / (Clean + TEXT(".vxclock"));
}

// ---------------------------------------------------------------------
//  Lecture
// ---------------------------------------------------------------------

double AWorldClock::GetServerSeconds() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return 0.0;
	}
	// Sur le serveur, GetServerWorldTimeSeconds() = l'heure du monde. Chez un client, Unreal la corrige
	// de l'ecart mesure avec le serveur. Sans GameState (tout debut de connexion) : heure locale.
	if (const AGameStateBase* GameState = World->GetGameState())
	{
		return GameState->GetServerWorldTimeSeconds();
	}
	return World->GetTimeSeconds();
}

double AWorldClock::GetGameSeconds() const
{
	if (State.bPaused)
	{
		return State.AnchorGameSeconds;
	}
	// Max(0) : chez un client, l'estimation de l'heure serveur peut etre un peu en retard sur l'ancrage
	// juste apres un changement ; on ne remonte jamais avant l'ancrage.
	const double Elapsed = FMath::Max(0.0, GetServerSeconds() - State.AnchorServerSeconds);
	return State.AnchorGameSeconds + Elapsed * State.Rate;
}

FSimTime AWorldClock::GetSimTime() const
{
	return (FSimTime)FMath::FloorToDouble(GetGameSeconds());
}

double AWorldClock::GetLatitudeAt(const FVector& WorldCm) const
{
	constexpr double KmPerDegree = 111.32;    // longueur d'un degre de latitude
	return CenterLatitudeDeg + (WorldCm.Y / 100000.0) / KmPerDegree;
}

FSimSunState AWorldClock::GetSunAt(const FVector& WorldCm) const
{
	return SimCalendar::ComputeSun(GetGameSeconds(), GetLatitudeAt(WorldCm));
}

// ---------------------------------------------------------------------
//  Ecriture (serveur)
// ---------------------------------------------------------------------

void AWorldClock::Reanchor(double NewAnchorGameSeconds)
{
	State.AnchorGameSeconds = NewAnchorGameSeconds;
	State.AnchorServerSeconds = GetServerSeconds();
}

void AWorldClock::CommitState(const TCHAR* Why)
{
	++State.Revision;
	ForceNetUpdate();                   // envoie l'etat au prochain passage reseau, sans attendre 1 s
	OnClockChanged.Broadcast(State);

	UE_LOG(LogVoxelWeather, Log, TEXT("HORLOGE | %s : %s | %s | vitesse %.2f s de jeu/s (1 jour = %.1f min reelles)%s | revision %u"),
		WorldClockDebug::NetRoleName(GetNetMode()), Why, *SimCalendar::FormatDate(GetSimTime()),
		State.Rate, State.Rate > 0.0 ? 1440.0 / State.Rate : 0.0,
		State.bPaused ? TEXT(" | EN PAUSE") : TEXT(""), State.Revision);
}

bool AWorldClock::SetRate(double NewRate)
{
	if (!HasAuthority())
	{
		return false;
	}
	Reanchor(GetGameSeconds());          // AVANT de changer la vitesse : l'heure ne saute pas
	State.Rate = FMath::Clamp(NewRate, 0.0, 100000.0);
	CommitState(TEXT("nouvelle vitesse"));
	return true;
}

bool AWorldClock::SetPaused(bool bNewPaused)
{
	if (!HasAuthority())
	{
		return false;
	}
	Reanchor(GetGameSeconds());
	State.bPaused = bNewPaused;
	CommitState(bNewPaused ? TEXT("pause") : TEXT("reprise"));
	return true;
}

bool AWorldClock::SkipGameSeconds(int64 Seconds)
{
	// En avant seulement : la meteo et les catastrophes supposeront un temps qui ne recule jamais.
	if (!HasAuthority() || Seconds <= 0)
	{
		return false;
	}
	Reanchor(GetGameSeconds() + (double)Seconds);
	CommitState(TEXT("saut dans le temps"));
	return true;
}

bool AWorldClock::JumpToNext(int32 DayOfYear0, int32 Hour, int32 Minute)
{
	if (!HasAuthority()
		|| DayOfYear0 < 0 || DayOfYear0 >= SimCalendar::DaysPerYear
		|| Hour < 0 || Hour > 23 || Minute < 0 || Minute > 59)
	{
		return false;
	}
	const FSimTime Now = GetSimTime();
	const FSimDate Today = SimCalendar::ToDate(Now);
	FSimTime Target = SimCalendar::FromDate(Today.Year, DayOfYear0, Hour, Minute);
	if (Target <= Now)
	{
		Target = SimCalendar::FromDate(Today.Year + 1, DayOfYear0, Hour, Minute);   // deja passe cette annee
	}
	Reanchor((double)Target);
	CommitState(TEXT("saut a une date"));
	return true;
}

// ---------------------------------------------------------------------
//  Sauvegarde
// ---------------------------------------------------------------------

bool AWorldClock::SaveNow(bool bSynchronous, FString& OutMessage) const
{
	if (!HasAuthority())
	{
		OutMessage = TEXT("seul le serveur sauvegarde l'heure");
		return false;
	}
	if (!bSaveToDisk || !WorldClockSave::IsSavingAllowed())
	{
		OutMessage = TEXT("sauvegarde desactivee (bSaveToDisk ou voxel.Save.Enabled 0)");
		return false;
	}

	TArray<uint8> Bytes;
	WorldClockSave::Encode(GetSimTime(), Bytes);
	const FString Path = GetSavePath(SaveSlot);

	if (bSynchronous)
	{
		FString Error;
		const bool bOk = WorldClockSave::WriteAtomic(Path, Bytes, Error);
		OutMessage = bOk ? FString::Printf(TEXT("heure ecrite dans %s"), *Path) : Error;
		return bOk;
	}

	// 20 octets, mais un disque lent peut bloquer : on ecrit hors du game thread.
	// Le lambda copie le chemin et les octets : il ne touche jamais l'acteur.
	UE::Tasks::Launch(UE_SOURCE_LOCATION, [Path, Bytes = MoveTemp(Bytes)]()
	{
		FString Error;
		if (!WorldClockSave::WriteAtomic(Path, Bytes, Error))
		{
			UE_LOG(LogVoxelWeather, Warning, TEXT("HORLOGE | sauvegarde de l'heure ratee : %s"), *Error);
		}
	});
	OutMessage = FString::Printf(TEXT("ecriture lancee vers %s"), *Path);
	return true;
}

bool AWorldClock::LoadFromDisk(int64& OutGameSeconds, FString& OutMessage) const
{
	const FString Path = GetSavePath(SaveSlot);
	IFileManager& FileManager = IFileManager::Get();
	if (!FileManager.FileExists(*Path))
	{
		OutMessage = FString::Printf(TEXT("pas de fichier %s"), *Path);
		return false;
	}

	TArray<uint8> Bytes;
	FString Error;
	if (FFileHelper::LoadFileToArray(Bytes, *Path) && WorldClockSave::Decode(Bytes, OutGameSeconds, Error))
	{
		OutMessage = FString::Printf(TEXT("relue de %s"), *Path);
		return true;
	}

	// Fichier abime : on le met de cote (pour l'examiner) au lieu de l'ecraser a la prochaine sauvegarde.
	const FString Aside = Path + TEXT(".illisible-") + FDateTime::Now().ToString(TEXT("%Y%m%d-%H%M%S"));
	FileManager.Move(*Aside, *Path, /*bReplace*/ true);
	OutMessage = FString::Printf(TEXT("%s illisible (%s), mis de cote sous %s"),
		*Path, Error.IsEmpty() ? TEXT("lecture impossible") : *Error, *Aside);
	UE_LOG(LogVoxelWeather, Error, TEXT("HORLOGE | %s : on repart de la date de depart"), *OutMessage);
	return false;
}

void AWorldClock::InitializeOnServer()
{
	int64 LoadedSeconds = 0;
	FString LoadMessage;
	// Absent : monde neuf. Illisible : LoadFromDisk a deja signale l'erreur et mis le fichier de cote.
	const bool bLoaded = bSaveToDisk && LoadFromDisk(LoadedSeconds, LoadMessage);

	const FSimTime StartSeconds = bLoaded
		? LoadedSeconds
		: SimCalendar::FromDate(StartYear, FMath::Clamp(StartDayOfYear, 1, 365) - 1, FMath::Clamp(StartHour, 0, 23), 0);

	State = FWorldClockState();
	State.Rate = 1440.0 / FMath::Max(1.0, RealMinutesPerGameDay);   // 86400 s de jeu / (minutes * 60 s reelles)
	Reanchor((double)StartSeconds);

	if (const UWorld* World = GetWorld())
	{
		LastSaveRealSeconds = World->GetRealTimeSeconds();
	}
	CommitState(bLoaded ? TEXT("heure relue de la sauvegarde") : TEXT("monde neuf, date de depart"));
}

// ---------------------------------------------------------------------
//  Cycle de vie
// ---------------------------------------------------------------------

void AWorldClock::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority())
	{
		InitializeOnServer();
	}
	if (UWorldClockSubsystem* Subsystem = UWorldClockSubsystem::Get(GetWorld()))
	{
		Subsystem->RegisterClock(this);
	}
}

void AWorldClock::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Derniere sauvegarde, SYNCHRONE : le processus peut se terminer juste apres.
	if (HasAuthority())
	{
		FString Message;
		if (SaveNow(/*bSynchronous*/ true, Message))
		{
			UE_LOG(LogVoxelWeather, Log, TEXT("HORLOGE | fin de partie : %s (%s)"), *Message, *SimCalendar::FormatDate(GetSimTime()));
		}
	}
	if (UWorldClockSubsystem* Subsystem = UWorldClockSubsystem::Get(GetWorld()))
	{
		Subsystem->UnregisterClock(this);
	}
	Super::EndPlay(EndPlayReason);
}

void AWorldClock::OnRep_State()
{
	// Chez un client : premier etat recu, ou changement decide par le serveur.
	UE_LOG(LogVoxelWeather, Log, TEXT("HORLOGE | client : %s, %s | vitesse %.2f%s | revision %u"),
		bLoggedFirstState ? TEXT("changement recu") : TEXT("horloge recue"),
		*SimCalendar::FormatDate(GetSimTime()), State.Rate,
		State.bPaused ? TEXT(" | EN PAUSE") : TEXT(""), State.Revision);
	bLoggedFirstState = true;
	OnClockChanged.Broadcast(State);
}

void AWorldClock::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// 1) Sauvegarde periodique, cadencee en temps REEL : ni la pause ni une vitesse x1000 n'en changent le rythme.
	if (HasAuthority() && bSaveToDisk)
	{
		const double RealNow = GetWorld()->GetRealTimeSeconds();
		if (RealNow - LastSaveRealSeconds >= (double)SaveIntervalRealSeconds)
		{
			LastSaveRealSeconds = RealNow;
			FString Message;
			SaveNow(/*bSynchronous*/ false, Message);
		}
	}

	// 2) Le soleil : seulement la ou quelqu'un regarde l'ecran.
	if (bDriveSunLight && GetNetMode() != NM_DedicatedServer)
	{
		UpdateSunLight();
	}
}

// ---------------------------------------------------------------------
//  Soleil
// ---------------------------------------------------------------------

ADirectionalLight* AWorldClock::ResolveSunLight()
{
	if (SunLight)
	{
		return SunLight;
	}
	if (CachedSun.IsValid())
	{
		return CachedSun.Get();
	}
	if (bWarnedNoSun)
	{
		return nullptr;              // deja cherche en vain : on ne parcourt pas les acteurs a chaque frame
	}
	TActorIterator<ADirectionalLight> It(GetWorld());
	if (It)
	{
		CachedSun = *It;
		return *It;
	}
	bWarnedNoSun = true;
	UE_LOG(LogVoxelWeather, Warning, TEXT("HORLOGE | aucune ADirectionalLight dans le niveau : le soleil n'est pas pilote"));
	return nullptr;
}

void AWorldClock::UpdateSunLight()
{
	ADirectionalLight* Light = ResolveSunLight();
	ULightComponent* LightComponent = Light ? Light->GetLightComponent() : nullptr;
	if (!LightComponent)
	{
		return;
	}
	if (LightComponent->Mobility != EComponentMobility::Movable)
	{
		// Une lumiere Static ou Stationary refuse de tourner en jeu (et Unreal le signale a chaque essai).
		if (!bWarnedSunMobility)
		{
			bWarnedSunMobility = true;
			UE_LOG(LogVoxelWeather, Warning, TEXT("HORLOGE | la lumiere %s n'est pas Movable : le soleil ne bouge pas. Passe-la en Movable dans l'editeur."),
				*Light->GetName());
		}
		return;
	}

	// La latitude est celle de ce que l'on regarde : la camera du joueur local.
	FVector ViewCm = FVector::ZeroVector;
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		FRotator ViewRotation;
		PC->GetPlayerViewPoint(ViewCm, ViewRotation);
	}

	const FSimSunState Sun = GetSunAt(ViewCm);
	// La lumiere voyage DU soleil VERS le sol : son axe avant est l'oppose de la direction du soleil.
	// Repere : +X = est, +Y = nord, +Z = haut.
	FVector ToLight(Sun.DirEast, Sun.DirNorth, Sun.DirUp);

	// Jour, crepuscule, nuit : une seule lumiere, soleil ou lune selon la hauteur du soleil.
	if (!bHasDayLight)
	{
		bHasDayLight = true;
		DayIntensity = LightComponent->Intensity;          // le reglage du niveau, garde pour le jour
		DayColor = LightComponent->GetLightColor();
	}
	float Intensity = DayIntensity;
	FLinearColor Color = DayColor;
	if (bMoonLight && Sun.ElevationDeg < 0.0)
	{
		// T : 0 au coucher, 1 a TwilightDeg sous l'horizon (et au-dela).
		const double T = FMath::Clamp(-Sun.ElevationDeg / TwilightDeg, 0.0, 1.0);
		if (T < 0.5)
		{
			// Premiere moitie : le soleil, sous l'horizon, n'eclaire plus le sol mais colore encore le ciel.
			Intensity = DayIntensity * (float)(1.0 - 2.0 * T);
		}
		else
		{
			// Seconde moitie : la lune, a l'oppose du soleil (donc au-dessus de l'horizon), monte de 0 a son plein eclat.
			ToLight = -ToLight;
			Intensity = MoonIntensityLux * (float)(2.0 * T - 1.0);
			Color = MoonColor;
		}
	}
	// Intensite : seulement si elle a change de plus de 1 % (chaque appel marque le rendu de la lumiere comme sale).
	if (LastIntensity < 0.0f || FMath::Abs(Intensity - LastIntensity) > 0.01f * FMath::Max(LastIntensity, 0.01f))
	{
		LightComponent->SetIntensity(Intensity);
		LightComponent->SetLightColor(Color);
		LastIntensity = Intensity;
	}
	const FQuat Wanted = (-ToLight).ToOrientationQuat();

	if (bHasSunRotation && FMath::RadiansToDegrees(Wanted.AngularDistance(LastSunRotation)) < SunUpdateMinDeltaDeg)
	{
		return;                      // pas assez bouge : on epargne le cache des ombres
	}
	Light->SetActorRotation(Wanted);
	LastSunRotation = Wanted;
	bHasSunRotation = true;
}
