#include "Weather/WeatherFogSubsystem.h"

#include "Weather/WeatherClientComponent.h"
#include "Weather/WeatherRenderSubsystem.h"
#include "Weather/WeatherSettings.h"
#include "Clock/WorldClock.h"
#include "Clock/WorldClockSubsystem.h"
#include "World/FWorldMap.h"
#include "World/WorldMapRegistry.h"
#include "VoxelWeatherModule.h"

#include "Async/Async.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/LocalFogVolumeComponent.h"
#include "DynamicRHI.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"
#include "UnrealClient.h"

static TAutoConsoleVariable<int32> CVarWeatherFog(
	TEXT("Weather.Fog"), 1,
	TEXT("1 : brouillard pilote par la meteo (vallees, mer, brume de pluie) ; 0 : le brouillard du niveau, tel quel."),
	ECVF_Default);

namespace WeatherFogConfig
{
	constexpr double AnalysisRadiusM = 8000.0;   // creux cherches jusqu'a 8 km : plus loin, le brouillard de hauteur suffit
	constexpr double AnalysisStepM = 200.0;      // grille de 81 x 81 points de carte (6561 lectures du relief)
	constexpr double ReanalyzeMoveM = 2000.0;    // nouvelle recherche quand la camera s'est deplacee de 2 km
	constexpr int32 MaxVolumes = 8;
	constexpr double MinBasinRadiusM = 300.0;    // plus petit : un pli de la grille, pas une vallee
	constexpr float SmoothSeconds = 15.0f;       // temps (reel) pour suivre un changement de meteo
	const int32 VolumesPerQuality[4] = { 2, 4, 6, 8 };   // volumes affiches selon Weather.Quality
}

namespace WeatherFogDetail
{
	/** Ecart relatif au-dela duquel on renvoie une valeur au rendu (chaque envoi recree le proxy du composant). */
	bool Differs(float A, float B)
	{
		return FMath::Abs(A - B) > 0.005f * FMath::Max(FMath::Abs(A), FMath::Abs(B)) + 1e-6f;
	}

	int32 Quality()
	{
		const IConsoleVariable* Q = IConsoleManager::Get().FindConsoleVariable(TEXT("Weather.Quality"));
		return FMath::Clamp(Q ? Q->GetInt() : 2, 0, 3);
	}
}

UWeatherFogSubsystem* UWeatherFogSubsystem::Get(const UWorld* World)
{
	return World ? World->GetSubsystem<UWeatherFogSubsystem>() : nullptr;
}

bool UWeatherFogSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UWeatherFogSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UWeatherFogSubsystem, STATGROUP_Tickables);
}

void UWeatherFogSubsystem::Deinitialize()
{
	// La recherche en tache de fond tient sa propre copie de la carte (pointeur partage) : on attend juste
	// qu'elle finisse pour ne pas laisser un resultat orphelin.
	if (bAnalysisRunning)
	{
		PendingAnalysis.Wait();
		bAnalysisRunning = false;
	}
	if (bOn)
	{
		SetOn(false);
	}
	Super::Deinitialize();
}

void UWeatherFogSubsystem::SetForced(float InValley, float InSea, float InHaze)
{
	bForced = true;
	ForcedValley = FMath::Clamp(InValley, 0.0f, 1.0f);
	ForcedSea = FMath::Clamp(InSea, 0.0f, 1.0f);
	ForcedHaze = FMath::Clamp(InHaze, 0.0f, 1.0f);
}

void UWeatherFogSubsystem::SetTestBasin(double RadiusM)
{
	TestBasinRadiusM = FMath::Max(0.0, RadiusM);
	UWorld* World = GetWorld();
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	if (TestBasinRadiusM <= 0.0 || !PC || !PC->PlayerCameraManager)
	{
		TestBasinRadiusM = 0.0;
		return;
	}
	// Le fond = le sol sous la camera (rayon vers le bas), a defaut la camera moins 2 m.
	const FVector Camera = PC->PlayerCameraManager->GetCameraLocation();
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(WeatherFogTestBasin), false, PC->GetPawn());
	const bool bHit = World->LineTraceSingleByChannel(Hit, Camera, Camera - FVector(0.0, 0.0, 1000000.0), ECC_Visibility, Params);
	TestBasin = FWeatherFogBasin();
	TestBasin.CenterCm = FVector2D(Camera.X, Camera.Y);
	TestBasin.FloorCm = bHit ? Hit.ImpactPoint.Z : Camera.Z - 200.0;
	TestBasin.RadiusCm = TestBasinRadiusM * 100.0;
	TestBasin.bContainsCamera = true;
}

bool UWeatherFogSubsystem::TrySetup(UWorld* World, const FVector& Camera)
{
	// --- Le brouillard de hauteur du niveau ---
	for (TActorIterator<AExponentialHeightFog> It(World); It; ++It)
	{
		FogActor = *It;
		break;
	}
	if (!FogActor)
	{
		// Pas de brouillard dans le niveau : on en cree un, sans densite propre quand le systeme est coupe.
		FActorSpawnParameters Params;
		Params.ObjectFlags |= RF_Transient;
		const FWorldMapPtr Map = FWorldMapRegistry::Find(World);
		const double SeaCm = Map.IsValid() ? (double)Map->GetSeaLevelVox() * Map->GetVoxelSizeCm() : 0.0;
		FogActor = World->SpawnActor<AExponentialHeightFog>(AExponentialHeightFog::StaticClass(), FTransform(FVector(Camera.X, Camera.Y, SeaCm)), Params);
		bSpawnedFog = FogActor != nullptr;
	}
	UExponentialHeightFogComponent* Fog = FogActor ? FogActor->GetComponent() : nullptr;
	if (!Fog)
	{
		UE_LOG(LogVoxelWeather, Warning, TEXT("METEO | brouillard : impossible de trouver ou de creer un brouillard de hauteur, systeme coupe"));
		return false;
	}
	OriginalSecond = Fog->SecondFogData;
	if (bSpawnedFog)
	{
		OriginalDensity = 0.0f;   // coupe, il ne doit rien ajouter au niveau
		BaseDensity = 0.01f;      // en marche, une brume legere (visibilite ~30 km) que la pluie epaissit
		Fog->SetFogDensity(0.0f);
	}
	else
	{
		OriginalDensity = Fog->FogDensity;
		BaseDensity = Fog->FogDensity;
	}

	// --- Les volumes de brouillard local (un par creux), portes par un acteur local non replique ---
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Host = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, Params);
	if (!Host)
	{
		return false;
	}
	USceneComponent* Root = NewObject<USceneComponent>(Host, TEXT("Racine"));
	Host->SetRootComponent(Root);
	Root->RegisterComponent();
	for (int32 I = 0; I < WeatherFogConfig::MaxVolumes; ++I)
	{
		ULocalFogVolumeComponent* V = NewObject<ULocalFogVolumeComponent>(Host, *FString::Printf(TEXT("BrouillardVallee%d"), I));
		V->SetupAttachment(Root);
		// Position, rotation et taille en coordonnees du monde : l'acteur porteur reste a l'origine.
		V->SetUsingAbsoluteLocation(true);
		V->SetUsingAbsoluteRotation(true);
		V->SetUsingAbsoluteScale(true);
		V->SetVisibility(false);
		V->RegisterComponent();
		Volumes.Add(V);
	}
	UE_LOG(LogVoxelWeather, Display, TEXT("METEO | brouillard : en place sur %s (%s), densite du niveau %.4f, %d volumes de vallee"),
		*FogActor->GetName(), bSpawnedFog ? TEXT("cree, le niveau n'en avait pas") : TEXT("celui du niveau"), OriginalDensity, Volumes.Num());
	return true;
}

void UWeatherFogSubsystem::SetOn(bool bInOn)
{
	bOn = bInOn;
	if (bOn)
	{
		return;   // les valeurs sont appliquees au prochain Tick
	}
	if (UExponentialHeightFogComponent* Fog = FogActor ? FogActor->GetComponent() : nullptr)
	{
		Fog->SetFogDensity(OriginalDensity);
		Fog->SetSecondFogData(OriginalSecond);
	}
	for (ULocalFogVolumeComponent* V : Volumes)
	{
		if (V)
		{
			V->SetVisibility(false);
		}
	}
	VolumesShown = 0;
}

bool UWeatherFogSubsystem::SampleWeather(UWorld* World, APlayerController* PC, const FVector& Camera, double GameSeconds, FWeatherCell& Out) const
{
	// Weather.Force (phase 3) vaut aussi pour le brouillard : on teste tout l'affichage avec la meme meteo.
	if (const UWeatherRenderSubsystem* Render = UWeatherRenderSubsystem::Get(World))
	{
		if (const FWeatherCell* Forced = Render->GetForcedCell())
		{
			Out = *Forced;
			return true;
		}
	}
	const UWeatherClientComponent* Comp = PC->FindComponentByClass<UWeatherClientComponent>();
	if (!Comp || !Comp->HasData())
	{
		return false;
	}
	if (Comp->SampleAt(Camera, GameSeconds, Out))
	{
		return true;
	}
	// Camera hors de la fenetre recue (teleportation) : la cellule du centre, en attendant le prochain envoi.
	Out = Comp->GetCurrent().GetCell(Comp->GetCurrent().SizeX / 2, Comp->GetCurrent().SizeY / 2);
	return true;
}

void UWeatherFogSubsystem::UpdateAnalysis(const FVector& Camera)
{
	if (bAnalysisRunning && PendingAnalysis.IsReady())
	{
		Terrain = PendingAnalysis.Consume();
		PendingAnalysis = TFuture<FWeatherFogTerrain>();
		bAnalysisRunning = false;
		++Analyses;
		LastAnalysisMs = Terrain.Ms;
	}
	if (bAnalysisRunning)
	{
		return;   // une seule recherche a la fois ; les creux d'avant restent affiches en attendant
	}
	if (FVector2D::Distance(FVector2D(Camera), FVector2D(LastRequestCm)) < WeatherFogConfig::ReanalyzeMoveM * 100.0)
	{
		return;
	}
	const FWorldMapPtr Map = FWorldMapRegistry::Find(GetWorld());
	if (!Map.IsValid())
	{
		return;   // carte pas encore construite : pas de creux, le reste du brouillard marche deja
	}
	LastRequestCm = Camera;
	const double ThicknessM = GetDefault<UWeatherSettings>()->ValleyFogMaxThicknessM;
	// Tache de fond : la carte est en lecture seule et partagee, le resultat revient par valeur.
	PendingAnalysis = Async(EAsyncExecution::ThreadPool, [Map, Camera, ThicknessM]()
		{
			FWeatherFogTerrain Result;
			WeatherFog::AnalyzeTerrain(*Map, Camera, WeatherFogConfig::AnalysisRadiusM, WeatherFogConfig::AnalysisStepM, ThicknessM, Result);
			return Result;
		});
	bAnalysisRunning = true;
}

void UWeatherFogSubsystem::Tick(float DeltaTime)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Weather_FogTick);
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer || !FApp::CanEverRender() || bSetupFailed)
	{
		return;   // pas d'ecran : rien a dessiner
	}
	APlayerController* PC = World->GetFirstPlayerController();
	if (!PC || !PC->IsLocalController() || !PC->PlayerCameraManager)
	{
		return;
	}
	const UWorldClockSubsystem* ClockSub = UWorldClockSubsystem::Get(World);
	const AWorldClock* Clock = ClockSub ? ClockSub->GetClock() : nullptr;
	if (!Clock)
	{
		return;   // l'horloge n'est pas encore arrivee : ni heure ni soleil
	}
	const FVector Camera = PC->PlayerCameraManager->GetCameraLocation();
	const UWeatherSettings* Settings = GetDefault<UWeatherSettings>();
	if (!bSetupDone)
	{
		if (!Settings->bFogEnabled)
		{
			return;
		}
		bSetupDone = true;
		if (!TrySetup(World, Camera))
		{
			bSetupFailed = true;
			return;
		}
	}
	TickBench();

	const bool bWantOn = Settings->bFogEnabled && CVarWeatherFog.GetValueOnGameThread() != 0;
	if (bWantOn != bOn)
	{
		SetOn(bWantOn);
	}
	if (!bOn)
	{
		return;
	}
	UpdateAnalysis(Camera);

	// Heure locale (celle de l'horloge du monde) et hauteur du soleil au point de la camera.
	const FSimDate Date = ClockSub->GetDate();
	Hour = (float)Date.Hour + (float)Date.Minute / 60.0f;
	SunElevationDeg = (float)Clock->GetSunAt(Camera).ElevationDeg;

	FWeatherCell Cell;
	if (SampleWeather(World, PC, Camera, ClockSub->GetGameSeconds(), Cell))
	{
		Target = WeatherFog::Evaluate(Cell, Hour, SunElevationDeg);
	}
	// Sinon (rien recu encore) : on garde la derniere cible, tout a 0 au depart.
	if (bForced)
	{
		Target.Valley = ForcedValley;
		Target.Sea = ForcedSea;
		Target.Haze = ForcedHaze;
		Target.Burn = 0.0f;   // impose : pose au fond, pas souleve
	}

	// Lissage exponentiel : la meteo recue change par paliers (toutes les quelques secondes), le brouillard
	// suit en ~15 s reelles. Impose, il change tout de suite (debug, banc).
	const float Alpha = bForced ? 1.0f : 1.0f - FMath::Exp(-FMath::Min(DeltaTime, 1.0f) / WeatherFogConfig::SmoothSeconds);
	Valley += (Target.Valley - Valley) * Alpha;
	Sea += (Target.Sea - Sea) * Alpha;
	Haze += (Target.Haze - Haze) * Alpha;
	Lift += (Target.Burn - Lift) * Alpha;

	ApplyHeightFog();
	ApplyVolumes();
}

void UWeatherFogSubsystem::ApplyHeightFog()
{
	UExponentialHeightFogComponent* Fog = FogActor ? FogActor->GetComponent() : nullptr;
	if (!Fog)
	{
		return;
	}
	const UWeatherSettings* S = GetDefault<UWeatherSettings>();

	// Brume : le brouillard du niveau multiplie jusqu'a (1 + RainHazeBoost).
	const float Density = BaseDensity * (1.0f + S->RainHazeBoost * Haze);
	if (WeatherFogDetail::Differs(Fog->FogDensity, Density))
	{
		Fog->SetFogDensity(Density);
	}

	// Brouillard de mer : deuxieme couche du brouillard de hauteur, posee au niveau de la mer. Elle s'etend
	// partout a cette altitude (sur la mer et les cotes basses), et s'efface quand la mer est loin de la camera.
	// Unites du moteur : extinction (1/m) = densite / 10 ; densite x 2^(-chute/1000 x hauteur en cm).
	// Pour tomber a 1/8 a l'epaisseur T (m) : chute/1000 x T x 100 = 3, donc chute = 30 / T.
	const float SeaNear = Terrain.bValid ? FMath::SmoothStep(0.02f, 0.25f, Terrain.SeaShare) : 0.0f;
	const float SeaStrength = Sea * SeaNear;
	FExponentialHeightFogData Second = OriginalSecond;
	if (SeaStrength > 0.001f)
	{
		Second.FogDensity = S->SeaFogExtinctionPerM * 10.0f * SeaStrength;
		Second.FogHeightFalloff = 30.0f / FMath::Max(S->SeaFogThicknessM, 1.0f);
		Second.FogHeightOffset = (float)(Terrain.SeaLevelCm - Fog->GetComponentLocation().Z);
	}
	const FExponentialHeightFogData& Cur = Fog->SecondFogData;
	if (WeatherFogDetail::Differs(Cur.FogDensity, Second.FogDensity) || WeatherFogDetail::Differs(Cur.FogHeightFalloff, Second.FogHeightFalloff)
		|| FMath::Abs(Cur.FogHeightOffset - Second.FogHeightOffset) > 50.0f)
	{
		Fog->SetSecondFogData(Second);
	}
}

void UWeatherFogSubsystem::ApplyVolumes()
{
	const UWeatherSettings* S = GetDefault<UWeatherSettings>();
	const int32 MaxShown = FMath::Min(WeatherFogConfig::VolumesPerQuality[WeatherFogDetail::Quality()], Volumes.Num());

	// Les creux a remplir : celui de test d'abord (debug), puis les plus proches, assez grands.
	TArray<const FWeatherFogBasin*, TInlineAllocator<WeatherFogConfig::MaxVolumes + 1>> List;
	if (TestBasinRadiusM > 0.0)
	{
		List.Add(&TestBasin);
	}
	for (const FWeatherFogBasin& B : Terrain.Basins)
	{
		if (List.Num() >= MaxShown)
		{
			break;
		}
		if (B.RadiusCm >= WeatherFogConfig::MinBasinRadiusM * 100.0)
		{
			List.Add(&B);
		}
	}

	// Forme du brouillard : plus il est fort, plus il est epais (l'air froid s'accumule toute la nuit).
	// Densite au fond = extinction reglee x force ; elle est divisee par e tous les ThicknessM / 3 en montant,
	// donc a 5 % au sommet. Quand le soleil monte (Lift), il se souleve d'une demi-epaisseur et s'amincit.
	const float Strength = Valley;
	const double ThicknessM = S->ValleyFogMaxThicknessM * (0.4 + 0.6 * Strength);
	const double ScaleHeightM = ThicknessM / 3.0;
	const double LiftCm = Lift * 0.5 * ThicknessM * 100.0;
	const float Extinction = S->ValleyFogExtinctionPerM * Strength * (1.0f - 0.5f * Lift);

	VolumesShown = 0;
	for (int32 I = 0; I < Volumes.Num(); ++I)
	{
		ULocalFogVolumeComponent* V = Volumes[I];
		if (!V)
		{
			continue;
		}
		if (I >= List.Num() || Strength < 0.01f)
		{
			if (V->IsVisible())
			{
				V->SetVisibility(false);
			}
			continue;
		}
		const FWeatherFogBasin& B = *List[I];
		// Le volume est une sphere de rayon (echelle x 500 cm), centree au fond du creux : la moitie basse est
		// sous terre, la densite decroit avec la hauteur dans la moitie haute, et le bord de la sphere adoucit
		// la limite horizontale.
		V->SetWorldLocation(FVector(B.CenterCm.X, B.CenterCm.Y, B.FloorCm + LiftCm));
		V->SetWorldScale3D(FVector(B.RadiusCm / ULocalFogVolumeComponent::GetBaseVolumeSize()));
		// Unites du moteur (LocalFogVolumeCommon.ush) : le calcul se fait dans la sphere de rayon 1, puis
		// l'epaisseur optique est multipliee par le rayon en metres. L'extinction de hauteur est donc en 1/m,
		// et la chute (x 0,01) est par rayon : pour diviser par e tous les h metres, chute = 100 x rayon / h.
		const float RadiusM = (float)(B.RadiusCm / 100.0);
		const float Falloff = FMath::Clamp(100.0f * RadiusM / (float)ScaleHeightM, 1.0f, 60000.0f);
		// Le moteur MULTIPLIE la couverture de hauteur par une couverture "radiale" (densite 1 - d^2 dans la
		// sphere), calculee sur la longueur du trajet comptee en rayons et SANS le facteur d'echelle. Dans une
		// sphere de plusieurs km, 50 m ne font que 0,01 rayon : avec une valeur faible, le brouillard proche
		// disparaitrait (mesure : sol net a 100 m dans un creux plein). On la regle pour que 20 m de trajet
		// couvrent deja 90 % : ext x 0,75 x 20 / rayon >= ln(10), soit ext = 0,15 x rayon (m). La limite du
		// volume devient franche (quelques metres), mais elle tombe sur les pentes, ou le brouillard est mince.
		const float Radial = FMath::Clamp(0.15f * RadiusM, 6.0f, 60000.0f);
		if (WeatherFogDetail::Differs(V->RadialFogExtinction, Radial))
		{
			V->SetRadialFogExtinction(Radial);
		}
		if (WeatherFogDetail::Differs(V->HeightFogExtinction, Extinction))
		{
			V->SetHeightFogExtinction(Extinction);
		}
		if (WeatherFogDetail::Differs(V->HeightFogFalloff, Falloff))
		{
			V->SetHeightFogFalloff(Falloff);
		}
		if (V->HeightFogOffset != 0.0f)
		{
			V->SetHeightFogOffset(0.0f);
		}
		if (!V->IsVisible())
		{
			V->SetVisibility(true);
		}
		++VolumesShown;
	}
}

void UWeatherFogSubsystem::LogInfo() const
{
	UE_LOG(LogVoxelWeather, Display, TEXT("METEO | brouillard : %s%s, %02d h %02d, soleil a %.1f deg"),
		bOn ? TEXT("en marche") : (bSetupDone ? TEXT("coupe") : TEXT("pas encore en place")), bForced ? TEXT(" (force IMPOSEE)") : TEXT(""),
		(int32)Hour, (int32)((Hour - (int32)Hour) * 60.0f), SunElevationDeg);
	UE_LOG(LogVoxelWeather, Display, TEXT("METEO | brouillard : vallee %.2f (humide %.2f x calme %.2f x ciel clair %.2f x sec %.2f x heure %.2f), dissipe par le soleil a %.0f %%"),
		Target.Valley, Target.Humid, Target.Calm, Target.Clear, Target.Dry, Target.Time, Target.Burn * 100.0f);
	UE_LOG(LogVoxelWeather, Display, TEXT("METEO | brouillard : affiche vallee %.2f, mer %.2f (mer a %.0f %% autour), brume %.2f, souleve a %.0f %%"),
		Valley, Sea, Terrain.SeaShare * 100.0f, Haze, Lift * 100.0f);
	if (const UExponentialHeightFogComponent* Fog = FogActor ? FogActor->GetComponent() : nullptr)
	{
		UE_LOG(LogVoxelWeather, Display, TEXT("METEO | brouillard : %s, densite %.4f (niveau %.4f), couche de mer %.4f, brouillard volumetrique %s"),
			*FogActor->GetName(), Fog->FogDensity, OriginalDensity, Fog->SecondFogData.FogDensity, Fog->bEnableVolumetricFog ? TEXT("oui") : TEXT("non"));
	}
	UE_LOG(LogVoxelWeather, Display, TEXT("METEO | brouillard : %d creux trouves (%d recherches, la derniere en %.1f ms hors du thread de jeu), sol de la carte a %.0f m sous la camera, %d volumes affiches%s"),
		Terrain.Basins.Num(), Analyses, LastAnalysisMs, Terrain.CameraGroundCm / 100.0, VolumesShown, TestBasinRadiusM > 0.0 ? TEXT(" dont le creux de test") : TEXT(""));
	for (int32 I = 0; I < Volumes.Num(); ++I)
	{
		const ULocalFogVolumeComponent* V = Volumes[I];
		if (V && V->IsVisible())
		{
			const FVector P = V->GetComponentLocation();
			UE_LOG(LogVoxelWeather, Display, TEXT("METEO | brouillard :   volume %d : centre (%.1f, %.1f) km a %.0f m, rayon %.0f m, extinction %.4f /m, chute %.0f, enregistre %d"),
				I, P.X / 100000.0, P.Y / 100000.0, P.Z / 100.0, V->GetComponentScale().X * ULocalFogVolumeComponent::GetBaseVolumeSize() / 100.0,
				V->HeightFogExtinction, V->HeightFogFalloff, V->IsRegistered() ? 1 : 0);
		}
	}
	const FVector2D Cam(Terrain.CenterCm.X, Terrain.CenterCm.Y);
	for (int32 I = 0; I < FMath::Min(Terrain.Basins.Num(), 5); ++I)
	{
		const FWeatherFogBasin& B = Terrain.Basins[I];
		UE_LOG(LogVoxelWeather, Display, TEXT("METEO | brouillard :   creux %d a %.1f km : fond a %.0f m, rayon %.0f m, %d cases%s"),
			I, FVector2D::Distance(B.CenterCm, Cam) / 100000.0, B.FloorCm / 100.0, B.RadiusCm / 100.0, B.Cells,
			B.bContainsCamera ? TEXT(", camera dedans") : TEXT(""));
	}
}

void UWeatherFogSubsystem::StartGpuBench(int32 FramesPerConfig)
{
	BenchFrames = FMath::Clamp(FramesPerConfig, 10, 2000);
	BenchConfig = 0;
	BenchFrame = 0;
	BenchAccumMs = 0.0;
	BenchResults.Reset();
	// 30 s pour que le terrain se charge autour de la camera (sinon la scene change pendant la mesure).
	BenchStartRealSeconds = GetWorld()->GetRealTimeSeconds() + 30.0;
	CVarWeatherFog->Set(0, ECVF_SetByConsole);
	UE_LOG(LogVoxelWeather, Display, TEXT("METEO | banc du brouillard : debut dans 30 s, %d images par reglage"), BenchFrames);
}

void UWeatherFogSubsystem::TickBench()
{
	if (BenchConfig < 0 || GetWorld()->GetRealTimeSeconds() < BenchStartRealSeconds)
	{
		return;
	}
	// 30 images d'attente apres chaque changement, puis mesure.
	++BenchFrame;
	if (BenchFrame > 30)
	{
		BenchAccumMs += FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles(0));
	}
	if (BenchFrame == 30 + BenchFrames / 2)
	{
		// Capture au milieu de la mesure : l'image montre bien CE reglage (une capture demandee au moment du
		// changement partirait a l'image suivante, deja avec le reglage d'apres). Etat detaille dans le log.
		static const TCHAR* Names[4] = { TEXT("FogBench_coupe1"), TEXT("FogBench_marche"), TEXT("FogBench_creux"), TEXT("FogBench_coupe2") };
		FScreenshotRequest::RequestScreenshot(Names[BenchConfig], false, false);
		if (BenchConfig == 1 || BenchConfig == 2)
		{
			LogInfo();
		}
	}
	if (BenchFrame < 30 + BenchFrames)
	{
		return;
	}
	BenchResults.Add(BenchAccumMs / BenchFrames);
	++BenchConfig;
	BenchFrame = 0;
	BenchAccumMs = 0.0;
	if (BenchConfig == 1)
	{
		// En marche, toutes les forces au maximum : vallees voisines, mer, brume.
		SetForced(1.0f, 1.0f, 1.0f);
		CVarWeatherFog->Set(1, ECVF_SetByConsole);
		return;
	}
	if (BenchConfig == 2)
	{
		// Le pire cas : la camera dans un creux de 3 km rempli de brouillard (tout l'ecran le traverse).
		SetTestBasin(3000.0);
		return;
	}
	if (BenchConfig == 3)
	{
		SetTestBasin(0.0);
		ClearForced();
		CVarWeatherFog->Set(0, ECVF_SetByConsole);
		return;
	}
	const double Base = 0.5 * (BenchResults[0] + BenchResults[3]);
	UE_LOG(LogVoxelWeather, Display, TEXT("METEO | banc du brouillard : coupe %.2f ms au debut, %.2f ms a la fin%s"),
		BenchResults[0], BenchResults[3], FMath::Abs(BenchResults[0] - BenchResults[3]) > 0.1 * Base ? TEXT(" -> SCENE INSTABLE, ecarts peu fiables") : TEXT(""));
	UE_LOG(LogVoxelWeather, Display, TEXT("METEO | banc du brouillard :   en marche (vallees voisines, mer, brume au maximum) : %.2f ms, soit %+.2f ms"), BenchResults[1], BenchResults[1] - Base);
	UE_LOG(LogVoxelWeather, Display, TEXT("METEO | banc du brouillard :   camera dans un creux de 3 km plein de brouillard : %.2f ms, soit %+.2f ms"), BenchResults[2], BenchResults[2] - Base);
	BenchConfig = -1;
	CVarWeatherFog->Set(1, ECVF_SetByConsole);
}
