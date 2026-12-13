#include "Weather/WeatherSubsystem.h"

#include "Weather/WeatherClientComponent.h"
#include "Weather/WeatherSettings.h"
#include "Clock/WorldClockSubsystem.h"
#include "VoxelWeatherModule.h"
#include "World/FWorldMap.h"
#include "World/WorldMapRegistry.h"

#include "Debug/DebugDrawService.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformTime.h"

namespace WeatherDebugDraw
{
	/**
	 * Couleur d'une cellule pour le champ F. Surface : l'etat du sol (serveur seulement, nul cote client) ;
	 * sans lui, les champs sol, debit et recolte sont noirs.
	 */
	FLinearColor CellColor(const FWeatherCell& C, EWeatherDebugField F, const FWeatherSurfaceCell* Surface = nullptr)
	{
		switch (F)
		{
		case EWeatherDebugField::SnowGround:
		{
			// Racine : 2 cm se voient, 1 m sature. Brun sans neige.
			const float S = FMath::Clamp(FMath::Sqrt(C.SnowDepthCm / 100.0f), 0.0f, 1.0f);
			return C.SnowDepthCm > 0.5f ? FMath::Lerp(FLinearColor(0.45f, 0.55f, 0.75f), FLinearColor(1.0f, 1.0f, 1.0f), S) : FLinearColor(0.25f, 0.2f, 0.12f);
		}
		case EWeatherDebugField::Ice:
			return C.IceCm > 0.5f ? FMath::Lerp(FLinearColor(0.5f, 0.8f, 1.0f), FLinearColor(1.0f, 1.0f, 1.0f), FMath::Clamp(C.IceCm / 50.0f, 0.0f, 1.0f))
				: FLinearColor(0.08f, 0.08f, 0.08f);
		case EWeatherDebugField::Vegetation:
		{
			// Vert vif en pleine saison, jaune-orange a l'automne, brun l'hiver.
			const FLinearColor Live = FMath::Lerp(FLinearColor(0.1f, 0.7f, 0.15f), FLinearColor(0.9f, 0.6f, 0.1f), C.Autumn);
			return FMath::Lerp(FLinearColor(0.35f, 0.25f, 0.15f), Live, C.Green);
		}
		case EWeatherDebugField::Soil:
			return Surface ? FMath::Lerp(FLinearColor(0.75f, 0.55f, 0.25f), FLinearColor(0.1f, 0.3f, 0.9f), Surface->Soil) : FLinearColor::Black;
		case EWeatherDebugField::Flow:
		{
			// Debit / debit moyen, en echelle logarithmique : rouge = etiage (1/4), gris = normal, bleu = crue (x4 et plus).
			if (!Surface)
			{
				return FLinearColor::Black;
			}
			const float L = FMath::Clamp(FMath::Loge(FMath::Max(Surface->FlowFactor, 0.01f)) / FMath::Loge(4.0f), -1.0f, 1.0f);
			return L < 0.0f ? FMath::Lerp(FLinearColor(0.4f, 0.4f, 0.4f), FLinearColor(0.9f, 0.2f, 0.1f), -L)
				: FMath::Lerp(FLinearColor(0.4f, 0.4f, 0.4f), FLinearColor(0.1f, 0.3f, 1.0f), L);
		}
		case EWeatherDebugField::Crop:
		{
			// Cultures en cours : rendement attendu (rouge = perdu, vert = plein). Jachere : derniere recolte, en sombre.
			if (!Surface)
			{
				return FLinearColor::Black;
			}
			const float Y = Surface->CropStage == 1 ? Surface->CropOutlook : Surface->LastYield;
			if (Y < 0.0f)
			{
				return FLinearColor(0.08f, 0.08f, 0.08f);
			}
			const FLinearColor Col = FMath::Lerp(FLinearColor(0.9f, 0.1f, 0.05f), FLinearColor(0.2f, 0.85f, 0.2f), FMath::Clamp(Y, 0.0f, 1.0f));
			return Surface->CropStage == 1 ? Col : Col * 0.45f;
		}
		case EWeatherDebugField::Cloud:
			return FMath::Lerp(FLinearColor(0.05f, 0.1f, 0.3f), FLinearColor(0.95f, 0.95f, 0.95f), C.Cloud);
		case EWeatherDebugField::Rain:
		{
			// Racine : 0,2 mm/h se voit deja, 10 mm/h sature. Neige en violet.
			const float R = FMath::Clamp(FMath::Sqrt(C.PrecipMmH / 10.0f), 0.0f, 1.0f);
			const FLinearColor Wet = FMath::Lerp(FLinearColor(0.1f, 0.4f, 1.0f), FLinearColor(0.8f, 0.3f, 1.0f), C.Snow);
			return FMath::Lerp(FLinearColor(0.08f, 0.08f, 0.08f), Wet, R);
		}
		case EWeatherDebugField::Temperature:
		{
			// Teinte : bleu a -25 C, vert vers 5 C, rouge a 35 C.
			const float T = FMath::Clamp((C.TempC + 25.0f) / 60.0f, 0.0f, 1.0f);
			return FLinearColor::MakeFromHSV8((uint8)FMath::RoundToInt(170.0f * (1.0f - T)), 220, 230);
		}
		case EWeatherDebugField::Wind:
		{
			const float S = FMath::Clamp(FMath::Sqrt(C.WindU * C.WindU + C.WindV * C.WindV) / 25.0f, 0.0f, 1.0f);
			return FMath::Lerp(FLinearColor(0.1f, 0.15f, 0.1f), FLinearColor(1.0f, 0.9f, 0.2f), S);
		}
		case EWeatherDebugField::Pressure:
		{
			const float P = FMath::Clamp(C.PressureHPa / 25.0f, -1.0f, 1.0f);
			return P < 0.0f ? FMath::Lerp(FLinearColor(0.5f, 0.5f, 0.5f), FLinearColor(0.1f, 0.2f, 1.0f), -P)
				: FMath::Lerp(FLinearColor(0.5f, 0.5f, 0.5f), FLinearColor(1.0f, 0.2f, 0.1f), P);
		}
		case EWeatherDebugField::Humidity:
			return FMath::Lerp(FLinearColor(0.6f, 0.4f, 0.15f), FLinearColor(0.1f, 0.4f, 1.0f), C.Humidity);
		case EWeatherDebugField::Storm:
			if (C.Storm > 0.0f)
			{
				return FMath::Lerp(FLinearColor(1.0f, 0.6f, 0.1f), FLinearColor(1.0f, 0.0f, 0.0f), C.Storm);
			}
			return FMath::Lerp(FLinearColor(0.08f, 0.08f, 0.08f), FLinearColor(0.2f, 0.3f, 0.6f), FMath::Clamp(C.PrecipMmH / 5.0f, 0.0f, 1.0f));
		default:
			return FLinearColor::Black;
		}
	}

	void Tile(UCanvas* Canvas, float X, float Y, float W, float H, const FLinearColor& Color)
	{
		Canvas->SetDrawColor(Color.ToFColor(true));
		Canvas->DrawTile(Canvas->DefaultTexture, X, Y, W, H, 0.0f, 0.0f, 1.0f, 1.0f, BLEND_Opaque);
	}

	void Text(UCanvas* Canvas, const FString& S, float X, float Y, const FColor& Color = FColor::White)
	{
		Canvas->SetDrawColor(Color);
		Canvas->DrawText(GEngine->GetSmallFont(), S, X, Y);
	}

	/** Une ligne de valeurs lisibles pour une cellule. */
	FString Describe(const FWeatherCell& C)
	{
		const float Speed = FMath::Sqrt(C.WindU * C.WindU + C.WindV * C.WindV);
		return FString::Printf(TEXT("%.1f C | humidite %.0f %% | nuages %.0f %% | %s %.2f mm/h%s | vent %.1f m/s | pression %+.1f hPa"),
			C.TempC, C.Humidity * 100.0f, C.Cloud * 100.0f, C.Snow > 0.5f ? TEXT("neige") : TEXT("pluie"), C.PrecipMmH,
			C.Storm > 0.0f ? TEXT(" | ORAGE") : TEXT(""), Speed, C.PressureHPa);
	}
}

UWeatherSubsystem* UWeatherSubsystem::Get(const UWorld* World)
{
	return World ? World->GetSubsystem<UWeatherSubsystem>() : nullptr;
}

bool UWeatherSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UWeatherSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	// Vue de debug : dessinee sur le canevas de chaque vue de jeu (rien sur un serveur dedie, sans ecran).
	DebugDrawHandle = UDebugDrawService::Register(TEXT("Game"), FDebugDrawDelegate::CreateUObject(this, &UWeatherSubsystem::DrawDebug));
}

void UWeatherSubsystem::Deinitialize()
{
	UDebugDrawService::Unregister(DebugDrawHandle);
	Super::Deinitialize();
}

TStatId UWeatherSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UWeatherSubsystem, STATGROUP_Tickables);
}

// =====================================================================
//  Simulation (serveur)
// =====================================================================

void UWeatherSubsystem::TryStart()
{
	UWorld* World = GetWorld();
	const UWeatherSettings* Settings = GetDefault<UWeatherSettings>();
	if (bInitFailed || !World)
	{
		return;
	}
	if (!Settings->bEnabled)
	{
		bInitFailed = true;
		UE_LOG(LogVoxelWeather, Display, TEXT("METEO | desactivee (Parametres du projet > Jeu > Meteo)"));
		return;
	}
	const UWorldClockSubsystem* Clock = UWorldClockSubsystem::Get(World);
	const FWorldMapPtr Map = FWorldMapRegistry::Find(World);
	if (!Clock || !Clock->IsReady() || !Map.IsValid())
	{
		return;   // horloge ou carte pas encore la : on reessaie a l'image suivante
	}

	const double T0 = FPlatformTime::Seconds();
	FString Error;
	if (!Sim.Init(*Map, Settings->Sim, Map->GetSeed(), Error))
	{
		bInitFailed = true;
		UE_LOG(LogVoxelWeather, Error, TEXT("METEO | simulation impossible : %s"), *Error);
		return;
	}
	const double T1 = FPlatformTime::Seconds();
	// Monde -> carte : l'origine du monde (voxel 0, 0) est posee sur la carte au point d'ancrage.
	AnchorXM = (double)Map->GetAnchorXVox() * Map->GetVoxelSizeCm() / 100.0;
	AnchorYM = (double)Map->GetAnchorYVox() * Map->GetVoxelSizeCm() / 100.0;
	bAnchorKnown = true;
	WorldMap = Map;
	// Graine des eclairs : celle du monde. Ils ne sont pas rejoues a l'identique (ils dependent du moment ou
	// les joueurs sont la) ; c'est le serveur qui decide et les clients recoivent.
	LightningRng.Initialize(Map->GetSeed() ^ 0x5EED);
	SendRadiusCells = Settings->SendRadiusCells;
	MaxCatchUpSteps = Settings->MaxCatchUpSteps;
	Sim.StartAt(Clock->GetGameSeconds());
	bStarted = true;
	LoggedHarvestCells = Sim.GetHarvestCellsTotal();
	LoggedHarvestYield = Sim.GetHarvestYieldTotal();

	const FWeatherStepStats& S = Sim.GetLastStats();
	UE_LOG(LogVoxelWeather, Display,
		TEXT("METEO | simulation demarree : grille %d x %d de %d km, pas de %d min de jeu | preparation %.0f ms, mise en route (%d h) %.0f ms | %d systemes, nuages %.0f %%, pluie sur %.0f %% des terres"),
		Sim.GetSize(), Sim.GetSize(), Settings->Sim.CellKm, Settings->Sim.StepGameMinutes, (T1 - T0) * 1000.0,
		Settings->Sim.SpinUpGameHours, (FPlatformTime::Seconds() - T1) * 1000.0, S.Systems, S.MeanCloud * 100.0f, S.RainingPct);
	UE_LOG(LogVoxelWeather, Display, TEXT("METEO | saison reconstituee (%d jours de climat moyen) en %.0f ms"),
		Settings->Sim.SurfaceSpinUpDays, Sim.GetSurfaceSpinUpMs());
}

void UWeatherSubsystem::Restart()
{
	if (!GetWorld() || GetWorld()->GetNetMode() == NM_Client)
	{
		return;   // un client ne simule jamais
	}
	bStarted = false;
	bInitFailed = false;
	Sim = FWeatherSim();
	WorldMap.Reset();
	TryStart();
}

void UWeatherSubsystem::Tick(float DeltaTime)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Weather_SubsystemTick);
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_Client)
	{
		return;   // un client ne simule pas : il recoit
	}
	if (!bStarted)
	{
		TryStart();
		if (!bStarted)
		{
			return;
		}
	}
	const UWorldClockSubsystem* Clock = UWorldClockSubsystem::Get(World);
	if (!Clock || !Clock->IsReady())
	{
		return;
	}
	const double T0 = FPlatformTime::Seconds();
	const int32 Steps = Sim.AdvanceTo(Clock->GetGameSeconds(), MaxCatchUpSteps);
	if (Steps > 0)
	{
		TotalStepMs += (FPlatformTime::Seconds() - T0) * 1000.0;
		StepCount += Steps;
		SendToAll(false);   // nouvel etat : a tout le monde
		LogHarvests();
	}
	else
	{
		SendToAll(true);    // seulement les joueurs qui viennent d'arriver
	}
	TickLightning(DeltaTime);
}

void UWeatherSubsystem::LogHarvests()
{
	// Les cultures d'une region murissent a quelques jours d'ecart : on regroupe en un message par jour de jeu
	// au plus (sinon un message toutes les 25 s pendant les moissons).
	const int64 Cells = Sim.GetHarvestCellsTotal() - LoggedHarvestCells;
	if (Cells <= 0)
	{
		return;
	}
	const int64 Today = (int64)FMath::FloorToDouble(Sim.GetTime() / 86400.0);
	if (Today == LastHarvestLogDay)
	{
		return;
	}
	LastHarvestLogDay = Today;
	const double Mean = (Sim.GetHarvestYieldTotal() - LoggedHarvestYield) / (double)Cells;
	UE_LOG(LogVoxelWeather, Display, TEXT("METEO | recoltes : %lld cellules de 4 km moissonnees depuis le dernier message, rendement moyen %.0f %%%s"),
		Cells, Mean * 100.0, Mean < 0.5 ? TEXT(" : MAUVAISE RECOLTE, disette possible") : TEXT(""));
	LoggedHarvestCells = Sim.GetHarvestCellsTotal();
	LoggedHarvestYield = Sim.GetHarvestYieldTotal();
}

// =====================================================================
//  Eclairs (serveur)
// =====================================================================

FVector UWeatherSubsystem::PlayerPoint(const APlayerController* PC)
{
	const APawn* Pawn = PC->GetPawn();
	return Pawn ? Pawn->GetActorLocation() : PC->GetFocalLocation();
}

void UWeatherSubsystem::TickLightning(float DeltaSeconds)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Weather_Lightning);
	// Tirage 4 fois par seconde : assez pour que les eclairs ne tombent pas "en rafale", sans parcourir les
	// cellules a chaque image.
	LightningAccumSeconds += DeltaSeconds;
	if (LightningAccumSeconds < 0.25)
	{
		return;
	}
	const double Dt = LightningAccumSeconds;
	LightningAccumSeconds = 0.0;
	const UWeatherSettings* Settings = GetDefault<UWeatherSettings>();
	if (Settings->LightningPerStormCellPerMinute <= 0.0f)
	{
		return;
	}
	// Seau a jetons : se remplit de LightningMaxPerSecond par seconde, garde au plus une seconde de reserve.
	LightningTokens = FMath::Min(LightningTokens + Settings->LightningMaxPerSecond * Dt, (double)FMath::Max(Settings->LightningMaxPerSecond, 1.0f));

	// Cellules a moins de LightningSendRadiusKm d'au moins un joueur, chacune une seule fois.
	const int32 N = Sim.GetSize();
	const double CellM = Sim.GetCellM();
	const int32 R = FMath::CeilToInt(Settings->LightningSendRadiusKm * 1000.0 / CellM);
	TSet<int32> Seen;
	UWorld* World = GetWorld();
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		double XM = 0.0, YM = 0.0;
		if (!PC || !WorldToDomainM(PlayerPoint(PC), XM, YM))
		{
			continue;
		}
		const FIntPoint C = Sim.CellAt(XM, YM);
		for (int32 J = FMath::Max(C.Y - R, 0); J <= FMath::Min(C.Y + R, N - 1); ++J)
		{
			for (int32 I = FMath::Max(C.X - R, 0); I <= FMath::Min(C.X + R, N - 1); ++I)
			{
				bool bAlready = false;
				Seen.Add(I + J * N, &bAlready);
				if (bAlready)
				{
					continue;
				}
				const FWeatherCell& Cell = Sim.GetCell(I, J);
				if (Cell.Storm <= 0.0f)
				{
					continue;
				}
				// Probabilite d'un eclair dans cette cellule pendant Dt : taux x force de l'orage x duree.
				const double P = Cell.Storm * Settings->LightningPerStormCellPerMinute / 60.0 * Dt;
				if (LightningRng.FRand() >= P || LightningTokens < 1.0)
				{
					continue;
				}
				LightningTokens -= 1.0;
				// Point au hasard dans la cellule, en metres du domaine puis en cm du monde.
				const double DXM = -Sim.GetDomainHalfM() + (I + LightningRng.FRand()) * CellM;
				const double DYM = -Sim.GetDomainHalfM() + (J + LightningRng.FRand()) * CellM;
				const FVector W = DomainMToWorld(DXM, DYM);
				const bool bGround = LightningRng.FRand() < Settings->LightningGroundShare;
				// Puissance : au hasard, plus forte dans un orage violent.
				const uint8 Energy = (uint8)FMath::Clamp(FMath::RoundToInt((0.4f + 0.6f * LightningRng.FRand()) * (0.5f + 0.5f * Cell.Storm) * 255.0f), 1, 255);
				EmitStrike(W.X, W.Y, bGround, Energy);
			}
		}
	}
}

int32 UWeatherSubsystem::GroundZFromMap(double WorldXCm, double WorldYCm) const
{
	if (!WorldMap.IsValid())
	{
		return 0;
	}
	// Le relief lisse de la carte, sans le detail du generateur (collines, cretes) : a quelques metres pres.
	// Le client vise ensuite le vrai terrain s'il est charge.
	const int32 VoxelCm = WorldMap->GetVoxelSizeCm();
	FWorldMapReliefSample Relief;
	WorldMap->SampleRelief((int64)FMath::FloorToDouble(WorldXCm / VoxelCm), (int64)FMath::FloorToDouble(WorldYCm / VoxelCm), Relief);
	return (int32)FMath::Clamp((double)Relief.HeightVox256 / 256.0 * VoxelCm, -2.0e9, 2.0e9);
}

void UWeatherSubsystem::EmitStrike(double WorldXCm, double WorldYCm, bool bGround, uint8 Energy)
{
	FWeatherLightningNet Net;
	Net.GameSeconds = Sim.GetTime();
	if (const UWorldClockSubsystem* Clock = UWorldClockSubsystem::Get(GetWorld()))
	{
		Net.GameSeconds = Clock->GetGameSeconds();
	}
	Net.XM = (int32)FMath::RoundToDouble(WorldXCm / 100.0);
	Net.YM = (int32)FMath::RoundToDouble(WorldYCm / 100.0);
	Net.GroundZCm = GroundZFromMap(WorldXCm, WorldYCm);
	Net.Seed = (uint16)LightningRng.RandRange(0, 65535);
	Net.Energy = Energy;
	Net.Flags = bGround ? 1 : 0;
	++StrikeCount;

	const UWeatherSettings* Settings = GetDefault<UWeatherSettings>();
	const double RadiusCm = Settings->LightningSendRadiusKm * 100000.0;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		UWeatherClientComponent* Comp = PC ? PC->FindComponentByClass<UWeatherClientComponent>() : nullptr;
		if (!Comp || !Comp->bServerSentOnce)
		{
			continue;   // composant pas encore cree chez ce client
		}
		const FVector P = PlayerPoint(PC);
		if (FVector2D(P.X - WorldXCm, P.Y - WorldYCm).SizeSquared() > RadiusCm * RadiusCm)
		{
			continue;
		}
		Comp->ClientLightning(Net);
		StrikeSentBytes += 24;   // 8 (heure) + 3 x 4 (position) + 2 (graine) + 1 + 1, en-tete du RPC non compte
	}
}

bool UWeatherSubsystem::StrikeAt(const FVector& WorldCm, bool bGround, uint8 Energy)
{
	if (!IsSimulating())
	{
		return false;
	}
	EmitStrike(WorldCm.X, WorldCm.Y, bGround, Energy);
	return true;
}

UWeatherClientComponent* UWeatherSubsystem::EnsureComponent(APlayerController* PC, bool& bOutCreated)
{
	bOutCreated = false;
	UWeatherClientComponent* Comp = PC->FindComponentByClass<UWeatherClientComponent>();
	if (!Comp)
	{
		// Cree par le serveur, replique vers le client proprietaire (SetIsReplicatedByDefault dans le constructeur).
		Comp = NewObject<UWeatherClientComponent>(PC, TEXT("WeatherClient"));
		Comp->RegisterComponent();
		PC->AddInstanceComponent(Comp);
		Comp->ServerCreatedRealSeconds = FPlatformTime::Seconds();
		bOutCreated = true;
	}
	return Comp;
}

void UWeatherSubsystem::SendToAll(bool bOnlyNewcomers)
{
	UWorld* World = GetWorld();
	const double Now = FPlatformTime::Seconds();
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (!PC)
		{
			continue;
		}
		bool bCreated = false;
		UWeatherClientComponent* Comp = EnsureComponent(PC, bCreated);
		// Premier envoi une seconde apres la creation : le composant doit d'abord exister chez le client.
		const bool bReadyForFirst = Now - Comp->ServerCreatedRealSeconds > 1.0;
		if (!bReadyForFirst)
		{
			continue;
		}
		if (!bOnlyNewcomers || !Comp->bServerSentOnce)
		{
			SendTo(PC, Comp);
		}
	}
}

void UWeatherSubsystem::SendTo(APlayerController* PC, UWeatherClientComponent* Comp)
{
	double XM = 0.0, YM = 0.0;
	if (!WorldToDomainM(PlayerPoint(PC), XM, YM))
	{
		return;
	}
	const int32 N = Sim.GetSize();
	const FIntPoint Center = Sim.CellAt(XM, YM);
	const int32 I0 = FMath::Max(Center.X - SendRadiusCells, 0);
	const int32 J0 = FMath::Max(Center.Y - SendRadiusCells, 0);
	const int32 I1 = FMath::Min(Center.X + SendRadiusCells, N - 1);
	const int32 J1 = FMath::Min(Center.Y + SendRadiusCells, N - 1);

	FWeatherNetSnapshot Snap;
	Snap.GameSeconds = Sim.GetTime();
	Snap.StepSeconds = (float)Sim.GetParams().StepGameMinutes * 60.0f;
	Snap.CellM = (int32)Sim.GetCellM();
	// Coin de la fenetre en metres du MONDE : metres du domaine moins le decalage de l'origine.
	Snap.OriginXM = (int32)FMath::RoundToDouble(-Sim.GetDomainHalfM() + I0 * Sim.GetCellM() - AnchorXM);
	Snap.OriginYM = (int32)FMath::RoundToDouble(-Sim.GetDomainHalfM() + J0 * Sim.GetCellM() - AnchorYM);
	Snap.SizeX = (uint8)(I1 - I0 + 1);
	Snap.SizeY = (uint8)(J1 - J0 + 1);
	Snap.Bytes.SetNumUninitialized(Snap.SizeX * Snap.SizeY * WeatherNet::BytesPerCell);
	for (int32 J = J0; J <= J1; ++J)
	{
		for (int32 I = I0; I <= I1; ++I)
		{
			WeatherNet::EncodeCell(Sim.GetCell(I, J), &Snap.Bytes[((I - I0) + (J - J0) * Snap.SizeX) * WeatherNet::BytesPerCell]);
		}
	}
	SentBytes += Snap.Bytes.Num() + 32;
	++SentSnapshots;
	if (FirstSendRealSeconds < 0.0)
	{
		FirstSendRealSeconds = FPlatformTime::Seconds();
	}
	Comp->bServerSentOnce = true;
	Comp->ClientReceiveWeather(Snap);
}

bool UWeatherSubsystem::WorldToDomainM(const FVector& WorldCm, double& OutXM, double& OutYM) const
{
	if (!bAnchorKnown)
	{
		return false;
	}
	OutXM = WorldCm.X / 100.0 + AnchorXM;
	OutYM = WorldCm.Y / 100.0 + AnchorYM;
	return true;
}

bool UWeatherSubsystem::GetSurfaceAt(const FVector& WorldCm, FWeatherSurfaceCell& Out) const
{
	double XM = 0.0, YM = 0.0;
	if (!IsSimulating() || !WorldToDomainM(WorldCm, XM, YM))
	{
		return false;
	}
	const FIntPoint C = Sim.CellAt(XM, YM);
	Out = Sim.GetSurface(C.X, C.Y);
	return true;
}

FVector UWeatherSubsystem::DomainMToWorld(double XM, double YM) const
{
	return FVector((XM - AnchorXM) * 100.0, (YM - AnchorYM) * 100.0, 0.0);
}

bool UWeatherSubsystem::SpawnSystemAt(const FVector& WorldCm, bool bLow, float StrengthHPa, float RadiusKm, float LifeDays)
{
	double XM = 0.0, YM = 0.0;
	if (!IsSimulating() || !WorldToDomainM(WorldCm, XM, YM))
	{
		return false;
	}
	Sim.AddForcedSystem(bLow, XM, YM, StrengthHPa, RadiusKm, LifeDays);
	return true;
}

UWeatherClientComponent* UWeatherSubsystem::FindLocalClientComponent() const
{
	const UWorld* World = GetWorld();
	const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	return PC ? PC->FindComponentByClass<UWeatherClientComponent>() : nullptr;
}

// =====================================================================
//  Noms des champs (commandes)
// =====================================================================

const TCHAR* UWeatherSubsystem::FieldName(EWeatherDebugField F)
{
	switch (F)
	{
	case EWeatherDebugField::Cloud:       return TEXT("nuages");
	case EWeatherDebugField::Rain:        return TEXT("pluie");
	case EWeatherDebugField::Temperature: return TEXT("temperature");
	case EWeatherDebugField::Wind:        return TEXT("vent");
	case EWeatherDebugField::Pressure:    return TEXT("pression");
	case EWeatherDebugField::Humidity:    return TEXT("humidite");
	case EWeatherDebugField::Storm:       return TEXT("orages");
	case EWeatherDebugField::SnowGround:  return TEXT("neige");
	case EWeatherDebugField::Ice:         return TEXT("glace");
	case EWeatherDebugField::Vegetation:  return TEXT("vegetation");
	case EWeatherDebugField::Soil:        return TEXT("sol");
	case EWeatherDebugField::Flow:        return TEXT("debit");
	case EWeatherDebugField::Crop:        return TEXT("recolte");
	default:                              return TEXT("off");
	}
}

bool UWeatherSubsystem::ParseField(const FString& Name, EWeatherDebugField& Out)
{
	// Noms francais (ceux de l'affichage) et anglais, au choix.
	static const TCHAR* English[] = { TEXT("off"), TEXT("cloud"), TEXT("rain"), TEXT("temp"), TEXT("wind"), TEXT("pressure"), TEXT("humidity"), TEXT("storm"),
		TEXT("snow"), TEXT("ice"), TEXT("vegetation"), TEXT("soil"), TEXT("flow"), TEXT("crop") };
	static_assert(UE_ARRAY_COUNT(English) == (int32)EWeatherDebugField::Count, "un nom anglais par champ");
	for (int32 K = 0; K < (int32)EWeatherDebugField::Count; ++K)
	{
		if (Name.Equals(FieldName((EWeatherDebugField)K), ESearchCase::IgnoreCase) || Name.Equals(English[K], ESearchCase::IgnoreCase))
		{
			Out = (EWeatherDebugField)K;
			return true;
		}
	}
	return false;
}

// =====================================================================
//  Vue de debug
// =====================================================================

void UWeatherSubsystem::DrawDebug(UCanvas* Canvas, APlayerController* PC)
{
	if (!Canvas || !PC || PC->GetWorld() != GetWorld())
	{
		return;   // le service dessine toutes les vues : on ne dessine que dans celles de NOTRE monde
	}
	if (LocalDebugField != EWeatherDebugField::None)
	{
		DrawLocalWindow(Canvas, PC);
	}
	if (MapDebugField != EWeatherDebugField::None)
	{
		DrawWholeMap(Canvas, PC);
	}
}

void UWeatherSubsystem::DrawLocalWindow(UCanvas* Canvas, APlayerController* PC)
{
	using namespace WeatherDebugDraw;
	const UWeatherClientComponent* Comp = PC->FindComponentByClass<UWeatherClientComponent>();
	const float Left = Canvas->ClipX - 20.0f - 27.0f * 9.0f;
	const float Top = 60.0f;
	if (!Comp || !Comp->HasData())
	{
		Text(Canvas, TEXT("METEO : en attente du serveur"), Left, Top);
		return;
	}
	const FWeatherNetSnapshot& S = Comp->GetCurrent();
	const float Px = 9.0f;   // pixels par cellule
	// Nord en haut : la ligne J est dessinee de bas en haut.
	for (int32 J = 0; J < S.SizeY; ++J)
	{
		for (int32 I = 0; I < S.SizeX; ++I)
		{
			Tile(Canvas, Left + I * Px, Top + (S.SizeY - 1 - J) * Px, Px - 1.0f, Px - 1.0f, CellColor(S.GetCell(I, J), LocalDebugField));
		}
	}
	if (LocalDebugField == EWeatherDebugField::Wind)
	{
		// Une fleche toutes les deux cellules : longueur proportionnelle a la vitesse (1 cellule pour 10 m/s).
		for (int32 J = 0; J < S.SizeY; J += 2)
		{
			for (int32 I = 0; I < S.SizeX; I += 2)
			{
				const FWeatherCell C = S.GetCell(I, J);
				const FVector2D A(Left + (I + 0.5f) * Px, Top + (S.SizeY - 0.5f - J) * Px);
				const FVector2D B = A + FVector2D(C.WindU, -C.WindV) * (Px / 10.0f);
				Canvas->K2_DrawLine(A, B, 1.0f, FLinearColor::White);
			}
		}
	}
	// Le joueur : une croix.
	const APawn* Pawn = PC->GetPawn();
	const FVector Where = Pawn ? Pawn->GetActorLocation() : PC->GetFocalLocation();
	const float FX = (float)((Where.X / 100.0 - S.OriginXM) / S.CellM);
	const float FY = (float)((Where.Y / 100.0 - S.OriginYM) / S.CellM);
	const FVector2D P(Left + FX * Px, Top + (S.SizeY - FY) * Px);
	Canvas->K2_DrawLine(P - FVector2D(5, 5), P + FVector2D(5, 5), 2.0f, FLinearColor::Red);
	Canvas->K2_DrawLine(P - FVector2D(5, -5), P + FVector2D(5, -5), 2.0f, FLinearColor::Red);

	// Valeurs au joueur, interpolees comme le rendu les lira.
	const UWorldClockSubsystem* Clock = UWorldClockSubsystem::Get(GetWorld());
	FWeatherCell Here;
	float Y = Top + S.SizeY * Px + 6.0f;
	Text(Canvas, FString::Printf(TEXT("METEO (%s) : fenetre %d x %d cellules de %d km, %d etats recus (%.1f Ko)"),
		FieldName(LocalDebugField), S.SizeX, S.SizeY, S.CellM / 1000, Comp->GetReceivedCount(), Comp->GetReceivedBytes() / 1024.0), Left - 260.0f, Y);
	Y += 14.0f;
	if (Clock && Clock->IsReady() && Comp->SampleAt(Where, Clock->GetGameSeconds(), Here))
	{
		Text(Canvas, Describe(Here), Left - 260.0f, Y);
	}
}

void UWeatherSubsystem::DrawWholeMap(UCanvas* Canvas, APlayerController* PC)
{
	using namespace WeatherDebugDraw;
	if (!IsSimulating())
	{
		Text(Canvas, TEXT("METEO : Weather.Map ne marche que sur la machine qui simule (serveur, solo)"), 20.0f, 60.0f);
		return;
	}
	// Une case pour 2 x 2 cellules (8 km) : 10 000 cases de 4 pixels au lieu de 40 000.
	const int32 N = Sim.GetSize();
	const int32 Stride = 2;
	const float Px = 4.0f;
	const float Left = 20.0f;
	const float Top = 60.0f;
	const int32 Cols = N / Stride;
	for (int32 J = 0; J < Cols; ++J)
	{
		for (int32 I = 0; I < Cols; ++I)
		{
			const int32 CI = I * Stride;
			const int32 CJ = J * Stride;
			FLinearColor Color = CellColor(Sim.GetCell(CI, CJ), MapDebugField, &Sim.GetSurface(CI, CJ));
			// Les cotes : la mer est assombrie, pour reconnaitre l'ile.
			if (Sim.GetWaterFraction(CI, CJ) > 0.5f)
			{
				Color *= 0.6f;
				Color.A = 1.0f;
			}
			Tile(Canvas, Left + I * Px, Top + (Cols - 1 - J) * Px, Px, Px, Color);
		}
	}
	// Systemes : L (depression) ou H (anticyclone) a leur centre, avec leur force actuelle.
	const double CellM = Sim.GetCellM() * Stride;
	const double Half = Sim.GetDomainHalfM();
	for (const FWeatherSystem& S : Sim.GetSystems())
	{
		const float X = Left + (float)((S.XM + Half) / CellM) * Px;
		const float Y = Top + Cols * Px - (float)((S.YM + Half) / CellM) * Px;
		if (X < Left || Y < Top || X > Left + Cols * Px || Y > Top + Cols * Px)
		{
			continue;   // hors du domaine (en approche, ou deja passe)
		}
		Text(Canvas, FString::Printf(TEXT("%s %+.0f"), S.bLow ? TEXT("D") : TEXT("A"), S.StrengthHPa * S.Envelope), X - 8.0f, Y - 6.0f,
			S.bLow ? FColor(120, 160, 255) : FColor(255, 140, 120));
	}
	// Le joueur.
	const APawn* Pawn = PC->GetPawn();
	double XM = 0.0, YM = 0.0;
	if (WorldToDomainM(Pawn ? Pawn->GetActorLocation() : PC->GetFocalLocation(), XM, YM))
	{
		const FVector2D P(Left + (float)((XM + Half) / CellM) * Px, Top + Cols * Px - (float)((YM + Half) / CellM) * Px);
		Canvas->K2_DrawLine(P - FVector2D(6, 6), P + FVector2D(6, 6), 2.0f, FLinearColor::Red);
		Canvas->K2_DrawLine(P - FVector2D(6, -6), P + FVector2D(6, -6), 2.0f, FLinearColor::Red);
	}
	const FWeatherStepStats& St = Sim.GetLastStats();
	Text(Canvas, FString::Printf(TEXT("METEO, tout le domaine (%s) : %d systemes, nuages %.0f %%, pluie sur %.0f %% des terres, %d cellules d'orage, pas %.2f ms"),
		FieldName(MapDebugField), St.Systems, St.MeanCloud * 100.0f, St.RainingPct, St.StormCells, St.Ms), Left, Top + Cols * Px + 6.0f);
}
