#include "Weather/WeatherRenderSubsystem.h"

#include "Weather/WeatherBolt.h"
#include "Weather/WeatherClientComponent.h"
#include "Weather/WeatherRenderNames.h"
#include "Weather/WeatherSettings.h"
#include "Weather/WeatherSubsystem.h"
#include "Clock/WorldClock.h"
#include "Clock/WorldClockSubsystem.h"
#include "VoxelWeatherModule.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/DecalComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "DynamicRHI.h"
#include "Engine/DirectionalLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "MaterialShared.h"
#include "Engine/Engine.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialParameterCollection.h"
#include "Materials/MaterialParameterCollectionInstance.h"
#include "RHIShaderPlatform.h"
#include "Misc/App.h"
#include "ProceduralMeshComponent.h"
#include "TextureResource.h"
#include "UnrealClient.h"

// ---------------------------------------------------------------------
//  Reglages de qualite (Weather.Quality). Une ligne par niveau : 0 bas ... 3 tres haut.
// ---------------------------------------------------------------------
static TAutoConsoleVariable<int32> CVarWeatherQuality(
	TEXT("Weather.Quality"), 2,
	TEXT("Qualite du rendu de la meteo : 0 bas (peu de gouttes, pas d'abri, pas de sol mouille ni de lumiere d'eclair), 1 moyen, 2 haut, 3 tres haut."),
	ECVF_Scalability);

static TAutoConsoleVariable<int32> CVarWeatherRender(
	TEXT("Weather.Render"), 1,
	TEXT("1 : la meteo est dessinee ; 0 : rien (le ciel d'origine du niveau revient)."),
	ECVF_Default);

namespace WeatherRenderQuality
{
	struct FLevel
	{
		int32 Drops;                // gouttes ou flocons (instances)
		int32 OcclusionSize;        // cote de la carte d'abri (pixels), 0 = pas d'abri
		float OcclusionHz;          // captures par seconde
		float CloudViewSamples;     // echantillons des nuages (x reglage du moteur)
		float CloudShadowSamples;
		bool bWetDecal;
		bool bBoltLight;            // lumiere ponctuelle des eclairs
	};
	static const FLevel Levels[4] = {
		{ 3000, 0, 0.0f, 0.5f, 0.5f, false, false },
		{ 6000, 0, 0.0f, 0.75f, 0.5f, true, true },
		{ 10000, 128, 4.0f, 1.0f, 1.0f, true, true },
		{ 20000, 256, 8.0f, 1.5f, 1.0f, true, true },
	};

	const FLevel& Get(int32 Quality)
	{
		return Levels[FMath::Clamp(Quality, 0, 3)];
	}
}

namespace WeatherRenderDetail
{
	/** Ramene V dans [0, Period) (modulo positif) : les decalages restent petits, donc precis en float. */
	double Wrap(double V, double Period)
	{
		const double R = FMath::Fmod(V, Period);
		return R < 0.0 ? R + Period : R;
	}

	/** Camera du joueur local (position) et son pion. Faux s'il n'y en a pas encore. */
	bool LocalView(UWorld* World, FVector& OutCamera, APawn*& OutPawn, APlayerController*& OutPC)
	{
		OutPC = World->GetFirstPlayerController();
		if (!OutPC || !OutPC->IsLocalController() || !OutPC->PlayerCameraManager)
		{
			return false;
		}
		OutCamera = OutPC->PlayerCameraManager->GetCameraLocation();
		OutPawn = OutPC->GetPawn();
		return true;
	}

	/** Demi-cote de la zone couverte par la carte d'abri (cm) et par le decal mouille. */
	constexpr double OcclusionHalfCm = 2000.0;
	constexpr double WetHalfCm = 8000.0;
	constexpr double WetHalfDepthCm = 5000.0;
	/**
	 * Decal de neige (phase 5) : bien plus grand que le mouille, la neige se voit de loin. 300 m de rayon, et
	 * 300 m de haut de part et d'autre de la camera (en montagne, la pente descend vite). Au-dela, c'est aux
	 * materiaux du terrain de lire MPC_WeatherSeason.
	 */
	constexpr double SnowHalfCm = 30000.0;
	constexpr double SnowHalfDepthCm = 30000.0;
	/** Hauteur de la capture d'abri au-dessus de la camera (cm) : au-dessus du haut de la boite de pluie. */
	constexpr double OcclusionAboveCm = 3000.0;
}

UWeatherRenderSubsystem* UWeatherRenderSubsystem::Get(const UWorld* World)
{
	return World ? World->GetSubsystem<UWeatherRenderSubsystem>() : nullptr;
}

bool UWeatherRenderSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UWeatherRenderSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UWeatherRenderSubsystem, STATGROUP_Tickables);
}

void UWeatherRenderSubsystem::Deinitialize()
{
	// Le monde s'en va : l'acteur et ses composants partent avec lui. On ne remet rien en place.
	Host = nullptr;
	Super::Deinitialize();
}

// =====================================================================
//  Mise en place
// =====================================================================

/** Phase 5 : neige au sol autour de la camera, et collection de parametres de saison pour les autres materiaux. */
void UWeatherRenderSubsystem::UpdateSnowAndSeason(const FWeatherCell& Here, const FVector& CameraCm, float DeltaTime)
{
	// L'epaisseur recue change par paliers (un etat toutes les 25 s, deja interpole) : on la suit en ~5 s
	// pour lisser les petits sauts. Imposee (debug) : tout de suite.
	SnowDepthCm = bForced ? Here.SnowDepthCm : SnowDepthCm + (Here.SnowDepthCm - SnowDepthCm) * FMath::Min(DeltaTime / 5.0f, 1.0f);
	Stats.SnowDepthCm = SnowDepthCm;

	if (SnowDecal && SnowMID)
	{
		const bool bShow = SnowDepthCm > 0.3f;
		if (SnowDecal->IsVisible() != bShow)
		{
			SnowDecal->SetVisibility(bShow);
		}
		if (bShow)
		{
			SnowDecal->SetWorldLocation(CameraCm);
			const bool bShelter = bOcclusionValid && OcclusionTarget;
			SnowMID->SetVectorParameterValue(WeatherRender::SnowParams,
				FLinearColor(SnowDepthCm, (float)WeatherRenderDetail::SnowHalfCm, bShelter ? 1.0f : 0.0f, (float)WeatherRenderDetail::OcclusionHalfCm));
			// Plaques fixes dans le monde : position de la camera modulo 100 m (la periode du bruit), calculee en double.
			const double Period = 10000.0;
			SnowMID->SetVectorParameterValue(WeatherRender::SnowNoiseOffset, FLinearColor(
				(float)WeatherRenderDetail::Wrap(CameraCm.X, Period), (float)WeatherRenderDetail::Wrap(CameraCm.Y, Period), 0.0f, 0.0f));
			if (bShelter)
			{
				SnowMID->SetTextureParameterValue(WeatherRender::OcclusionMap, OcclusionTarget);
				const FVector Rel = OcclusionCenterCm - CameraCm;
				SnowMID->SetVectorParameterValue(WeatherRender::OcclusionCenter, FLinearColor((float)Rel.X, (float)Rel.Y, (float)Rel.Z, 0.0f));
			}
		}
	}

	// Collection de saison : n'importe quel materiau du projet peut la lire (terrain, feuillage, eau).
	if (SeasonCollection)
	{
		if (UMaterialParameterCollectionInstance* Inst = GetWorld()->GetParameterCollectionInstance(SeasonCollection))
		{
			Inst->SetScalarParameterValue(WeatherRender::SeasonSnowDepth, SnowDepthCm);
			Inst->SetScalarParameterValue(WeatherRender::SeasonSnowCover, FMath::Clamp(SnowDepthCm / 8.0f, 0.0f, 1.0f));
			Inst->SetScalarParameterValue(WeatherRender::SeasonGreen, Here.Green);
			Inst->SetScalarParameterValue(WeatherRender::SeasonAutumn, Here.Autumn);
			Inst->SetScalarParameterValue(WeatherRender::SeasonIce, Here.IceCm);
			Inst->SetScalarParameterValue(WeatherRender::SeasonWetness, Wetness);
		}
	}
}

bool UWeatherRenderSubsystem::TrySetup(UWorld* World)
{
	using namespace WeatherRender;
	UMaterialInterface* CloudMat = LoadObject<UMaterialInterface>(nullptr, CloudMaterialPath);
	UMaterialInterface* PrecipMat = LoadObject<UMaterialInterface>(nullptr, PrecipMaterialPath);
	UMaterialInterface* WetMat = LoadObject<UMaterialInterface>(nullptr, WetDecalMaterialPath);
	BoltMaterial = LoadObject<UMaterialInterface>(nullptr, BoltMaterialPath);
	UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, PlaneMeshPath);
	if (!CloudMat || !PrecipMat || !WetMat || !BoltMaterial || !Plane)
	{
		Stats.bAssetsMissing = true;
		UE_LOG(LogVoxelWeather, Error,
			TEXT("METEO | rendu impossible : materiaux absents de /Game/Weather. Lancez une fois : UnrealEditor-Cmd.exe <projet>.uproject -run=WeatherAssets"));
		return false;
	}

	// Acteur local, non replique, jamais sauvegarde : il ne fait que porter les composants.
	FActorSpawnParameters Params;
	Params.ObjectFlags = RF_Transient;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Host = World->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity, Params);
	if (!Host)
	{
		return false;
	}
	USceneComponent* Root = NewObject<USceneComponent>(Host, TEXT("Root"));
	Root->SetMobility(EComponentMobility::Movable);
	Host->SetRootComponent(Root);
	Root->RegisterComponent();

	// --- Nuages : le Volumetric Cloud du niveau, ou un nouveau s'il n'y en a pas ---
	for (TActorIterator<AVolumetricCloud> It(World); It; ++It)
	{
		CloudActor = *It;
		break;
	}
	if (!CloudActor)
	{
		CloudActor = World->SpawnActor<AVolumetricCloud>(AVolumetricCloud::StaticClass(), FTransform::Identity, Params);
	}
	if (UVolumetricCloudComponent* Cloud = CloudActor ? CloudActor->FindComponentByClass<UVolumetricCloudComponent>() : nullptr)
	{
		OriginalCloudMaterial = Cloud->Material.LoadSynchronous();
		OriginalLayerBottomKm = Cloud->LayerBottomAltitude;
		OriginalLayerHeightKm = Cloud->LayerHeight;
	}
	CloudMID = UMaterialInstanceDynamic::Create(CloudMat, this);

	// Le soleil (pilote par l'horloge) : ombre des nuages au sol.
	if (const UWorldClockSubsystem* ClockSub = UWorldClockSubsystem::Get(World))
	{
		if (const AWorldClock* Clock = ClockSub->GetClock())
		{
			Sun = Clock->SunLight.Get();
		}
	}
	if (!Sun.IsValid())
	{
		for (TActorIterator<ADirectionalLight> It(World); It; ++It)
		{
			Sun = *It;
			break;
		}
	}

	// --- Texture de couverture (refaite a la taille de la fenetre a la premiere mise a jour) ---
	Coverage = nullptr;

	// --- Pluie et neige : instances d'un carre de 1 m ---
	PrecipMID = UMaterialInstanceDynamic::Create(PrecipMat, this);
	Precip = NewObject<UInstancedStaticMeshComponent>(Host, TEXT("WeatherPrecip"));
	Precip->SetMobility(EComponentMobility::Movable);
	Precip->SetUsingAbsoluteLocation(true);
	Precip->SetUsingAbsoluteRotation(true);
	Precip->SetStaticMesh(Plane);
	Precip->SetMaterial(0, PrecipMID);
	Precip->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Precip->SetCastShadow(false);
	Precip->SetReceivesDecals(false);
	Precip->InstancingRandomSeed = 1867;   // hasard de chaque goutte (PerInstanceRandom), fixe : meme pluie a chaque partie
	// Les sommets sont places par le materiau, jusqu'a la moitie de la boite : on gonfle les bornes (carre de 1 m
	// x 120 = 120 m, centre sur la camera) pour que le moteur ne croie jamais la pluie hors de l'ecran.
	Precip->SetBoundsScale(120.0f);
	Precip->SetupAttachment(Root);
	Precip->RegisterComponent();

	// --- Sol mouille : decal tourne vers le bas (un decal projette le long de son axe X) ---
	WetMID = UMaterialInstanceDynamic::Create(WetMat, this);
	WetDecal = NewObject<UDecalComponent>(Host, TEXT("WeatherWet"));
	WetDecal->SetUsingAbsoluteLocation(true);
	WetDecal->SetUsingAbsoluteRotation(true);
	WetDecal->SetWorldRotation(FRotator(-90.0f, 0.0f, 0.0f));
	WetDecal->DecalSize = FVector(WeatherRenderDetail::WetHalfDepthCm, WeatherRenderDetail::WetHalfCm, WeatherRenderDetail::WetHalfCm);
	WetDecal->SetDecalMaterial(WetMID);
	WetDecal->SetFadeScreenSize(0.0f);   // jamais efface par la distance
	WetDecal->SetupAttachment(Root);
	WetDecal->RegisterComponent();
	WetDecal->SetVisibility(false);

	// --- Phase 5 : neige au sol (decal, comme le mouille, mais dessine apres lui) et parametres de saison ---
	// Facultatifs : sans eux (commandlet pas relance), la meteo des phases precedentes marche quand meme.
	if (UMaterialInterface* SnowMat = LoadObject<UMaterialInterface>(nullptr, SnowDecalMaterialPath))
	{
		SnowMID = UMaterialInstanceDynamic::Create(SnowMat, this);
		SnowDecal = NewObject<UDecalComponent>(Host, TEXT("WeatherSnow"));
		SnowDecal->SetUsingAbsoluteLocation(true);
		SnowDecal->SetUsingAbsoluteRotation(true);
		SnowDecal->SetWorldRotation(FRotator(-90.0f, 0.0f, 0.0f));
		SnowDecal->DecalSize = FVector(WeatherRenderDetail::SnowHalfDepthCm, WeatherRenderDetail::SnowHalfCm, WeatherRenderDetail::SnowHalfCm);
		SnowDecal->SetDecalMaterial(SnowMID);
		SnowDecal->SetSortOrder(1);         // apres le sol mouille : la neige le recouvre
		SnowDecal->SetFadeScreenSize(0.0f);
		SnowDecal->SetupAttachment(Root);
		SnowDecal->RegisterComponent();
		SnowDecal->SetVisibility(false);
	}
	else
	{
		UE_LOG(LogVoxelWeather, Warning, TEXT("METEO | rendu : M_WeatherSnowDecal absent, pas de neige au sol (relancer -run=WeatherAssets)"));
	}
	SeasonCollection = LoadObject<UMaterialParameterCollection>(nullptr, SeasonCollectionPath);
	Stats.bSeasonCollection = SeasonCollection != nullptr;

	// --- Abri : capture de profondeur vue du dessus ---
	OcclusionCapture = NewObject<USceneCaptureComponent2D>(Host, TEXT("WeatherShelter"));
	OcclusionCapture->SetUsingAbsoluteLocation(true);
	OcclusionCapture->SetUsingAbsoluteRotation(true);
	OcclusionCapture->SetWorldRotation(FRotator(-90.0f, 0.0f, 0.0f));   // regarde vers le bas ; haut de l'image = +X, droite = +Y
	OcclusionCapture->ProjectionType = ECameraProjectionMode::Orthographic;
	OcclusionCapture->OrthoWidth = (float)(2.0 * WeatherRenderDetail::OcclusionHalfCm);
	OcclusionCapture->CaptureSource = ESceneCaptureSource::SCS_SceneDepth;
	OcclusionCapture->bCaptureEveryFrame = false;   // capture a la main, 4 ou 8 fois par seconde
	OcclusionCapture->bCaptureOnMovement = false;
	// Seule la profondeur compte : on coupe tout ce qui coute sans changer la profondeur.
	FEngineShowFlags& Flags = OcclusionCapture->ShowFlags;
	Flags.SetAtmosphere(false);
	Flags.SetFog(false);
	Flags.SetVolumetricFog(false);
	Flags.SetCloud(false);
	Flags.SetTranslucency(false);
	Flags.SetDecals(false);
	Flags.SetParticles(false);
	Flags.SetDynamicShadows(false);
	Flags.SetGlobalIllumination(false);
	Flags.SetLumenGlobalIllumination(false);
	Flags.SetLumenReflections(false);
	Flags.SetSkyLighting(false);
	Flags.SetPostProcessing(false);
	OcclusionCapture->HiddenActors.Add(Host);   // nos gouttes, decal et eclairs ne sont pas des toits
	OcclusionCapture->SetupAttachment(Root);
	OcclusionCapture->RegisterComponent();
	OcclusionTarget = nullptr;   // cree a la taille de la qualite (ApplyQuality)

	// --- Eclairs : 4 emplacements reutilises ---
	Bolts.SetNum(4);
	for (int32 K = 0; K < Bolts.Num(); ++K)
	{
		FWeatherBoltSlot& Slot = Bolts[K];
		Slot.Mesh = NewObject<UProceduralMeshComponent>(Host, *FString::Printf(TEXT("WeatherBolt%d"), K));
		Slot.Mesh->SetUsingAbsoluteLocation(true);
		Slot.Mesh->SetUsingAbsoluteRotation(true);
		Slot.Mesh->SetCastShadow(false);
		Slot.Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Slot.Mesh->SetupAttachment(Root);
		Slot.Mesh->RegisterComponent();
		Slot.Mesh->SetVisibility(false);
		Slot.Material = UMaterialInstanceDynamic::Create(BoltMaterial, this);

		Slot.Light = NewObject<UPointLightComponent>(Host, *FString::Printf(TEXT("WeatherBoltLight%d"), K));
		Slot.Light->SetUsingAbsoluteLocation(true);
		Slot.Light->SetMobility(EComponentMobility::Movable);
		Slot.Light->SetCastShadows(false);              // une ombre de 5 km de rayon pour 0,3 s : trop cher
		Slot.Light->SetIntensityUnits(ELightUnits::Candelas);
		Slot.Light->SetAttenuationRadius(500000.0f);    // 5 km
		Slot.Light->SetLightColor(FLinearColor(0.75f, 0.82f, 1.0f));
		Slot.Light->SetIntensity(0.0f);
		Slot.Light->SetupAttachment(Root);
		Slot.Light->RegisterComponent();
		Slot.Light->SetVisibility(false);
	}

	UE_LOG(LogVoxelWeather, Display, TEXT("METEO | rendu pret : nuages %s, soleil %s"),
		CloudActor ? *CloudActor->GetName() : TEXT("absents"), Sun.IsValid() ? *Sun->GetName() : TEXT("introuvable"));
	return true;
}

void UWeatherRenderSubsystem::ApplyQuality(int32 Quality)
{
	const WeatherRenderQuality::FLevel& L = WeatherRenderQuality::Get(Quality);
	AppliedQuality = FMath::Clamp(Quality, 0, 3);
	Stats.Quality = AppliedQuality;

	// Gouttes : toutes les instances au meme endroit (l'origine du composant) ; le materiau les disperse,
	// et la place qu'il calcule ne depend pas de la transformation de l'instance.
	if (Precip && PrecipInstances != L.Drops)
	{
		Precip->ClearInstances();
		TArray<FTransform> Transforms;
		Transforms.Init(FTransform::Identity, L.Drops);
		// Le carre est plat (hauteur nulle) : ses bornes aussi, et le moteur ecarterait la pluie quand on regarde
		// en bas. Une instance mise debout donne de la hauteur aux bornes du composant.
		Transforms[0] = FTransform(FRotator(0.0f, 0.0f, 90.0f));
		Precip->AddInstances(Transforms, false, false, false);
		PrecipInstances = L.Drops;
		Stats.Drops = L.Drops;
	}

	// Carte d'abri : cible R32f (profondeur en cm, float), ou rien.
	if (L.OcclusionSize > 0)
	{
		if (!OcclusionTarget || OcclusionTarget->SizeX != L.OcclusionSize)
		{
			OcclusionTarget = NewObject<UTextureRenderTarget2D>(this);
			OcclusionTarget->RenderTargetFormat = RTF_R32f;
			OcclusionTarget->ClearColor = FLinearColor(1.0e6f, 0.0f, 0.0f, 0.0f);   // "rien au-dessous" tant que rien n'est capture
			OcclusionTarget->Filter = TF_Nearest;   // une profondeur, pas une couleur : pas de melange entre toit et sol
			OcclusionTarget->InitAutoFormat(L.OcclusionSize, L.OcclusionSize);
			OcclusionTarget->UpdateResourceImmediate(true);
			OcclusionCapture->TextureTarget = OcclusionTarget;
			bOcclusionValid = false;
		}
	}
	else
	{
		OcclusionTarget = nullptr;
		if (OcclusionCapture)
		{
			OcclusionCapture->TextureTarget = nullptr;
		}
		bOcclusionValid = false;
	}

	if (CloudActor)
	{
		if (UVolumetricCloudComponent* Cloud = CloudActor->FindComponentByClass<UVolumetricCloudComponent>())
		{
			Cloud->SetViewSampleCountScale(L.CloudViewSamples);
			Cloud->SetReflectionViewSampleCountScale(L.CloudViewSamples * 0.5f);
			Cloud->SetShadowViewSampleCountScale(L.CloudShadowSamples);
		}
	}
	UE_LOG(LogVoxelWeather, Display, TEXT("METEO | qualite du rendu %d : %d gouttes, abri %d px a %.0f Hz, nuages x%.2f, sol mouille %s, lumiere des eclairs %s"),
		AppliedQuality, L.Drops, L.OcclusionSize, L.OcclusionHz, L.CloudViewSamples, L.bWetDecal ? TEXT("oui") : TEXT("non"), L.bBoltLight ? TEXT("oui") : TEXT("non"));
}

void UWeatherRenderSubsystem::SetRenderOn(bool bOn)
{
	bRenderOn = bOn;
	if (!bOn)
	{
		// Retour au ciel du niveau, et plus rien de dessine.
		if (CloudActor && bCloudApplied)
		{
			if (UVolumetricCloudComponent* Cloud = CloudActor->FindComponentByClass<UVolumetricCloudComponent>())
			{
				Cloud->SetMaterial(OriginalCloudMaterial);
				Cloud->SetLayerBottomAltitude(OriginalLayerBottomKm);
				Cloud->SetLayerHeight(OriginalLayerHeightKm);
			}
			if (ADirectionalLight* Light = Sun.Get())
			{
				if (UDirectionalLightComponent* DL = Cast<UDirectionalLightComponent>(Light->GetLightComponent()))
				{
					DL->bCastCloudShadows = bOriginalCloudShadows;
					DL->CloudShadowStrength = OriginalCloudShadowStrength;
					DL->MarkRenderStateDirty();
				}
			}
		}
		bCloudApplied = false;
		Stats.bCloudMaterialApplied = false;
		if (Precip)
		{
			Precip->SetVisibility(false);
		}
		if (WetDecal)
		{
			WetDecal->SetVisibility(false);
		}
		if (SnowDecal)
		{
			SnowDecal->SetVisibility(false);
		}
		for (FWeatherBoltSlot& Slot : Bolts)
		{
			Slot.StartRealSeconds = -1.0;
			Slot.Mesh->SetVisibility(false);
			Slot.Light->SetVisibility(false);
		}
	}
}

// =====================================================================
//  Chaque image
// =====================================================================

void UWeatherRenderSubsystem::Tick(float DeltaTime)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Weather_RenderTick);
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer || !FApp::CanEverRender() || bSetupFailed)
	{
		return;   // pas d'ecran : rien a dessiner
	}
	FVector Camera;
	APawn* ViewPawn = nullptr;
	APlayerController* PC = nullptr;
	if (!WeatherRenderDetail::LocalView(World, Camera, ViewPawn, PC))
	{
		return;
	}
	const UWeatherSettings* Settings = GetDefault<UWeatherSettings>();
	if (!bSetupDone)
	{
		if (!Settings->bRenderEnabled)
		{
			return;
		}
		bSetupDone = true;
		if (!TrySetup(World))
		{
			bSetupFailed = true;
			return;
		}
	}
	TickBench();
	TickSeasonBench();

	const bool bWantOn = Settings->bRenderEnabled && CVarWeatherRender.GetValueOnGameThread() != 0;
	if (bWantOn != bRenderOn)
	{
		SetRenderOn(bWantOn);
	}
	if (!bRenderOn)
	{
		return;
	}
	const int32 Quality = FMath::Clamp(CVarWeatherQuality.GetValueOnGameThread(), 0, 3);
	if (Quality != AppliedQuality)
	{
		ApplyQuality(Quality);
	}

	// Meteo au point de la camera : recue du serveur (interpolee), ou imposee par Weather.Force.
	UWeatherClientComponent* Comp = PC->FindComponentByClass<UWeatherClientComponent>();
	const UWorldClockSubsystem* Clock = UWorldClockSubsystem::Get(World);
	const double GameSeconds = Clock && Clock->IsReady() ? Clock->GetGameSeconds() : 0.0;
	FWeatherCell Here;
	bool bHaveWeather = false;
	if (bForced)
	{
		Here = Forced;
		bHaveWeather = true;
	}
	else if (Comp && Comp->HasData())
	{
		bHaveWeather = Comp->SampleAt(Camera, GameSeconds, Here);
		if (!bHaveWeather)
		{
			// Camera hors de la fenetre (teleportation) : la cellule la plus proche, en attendant le prochain envoi.
			Here = Comp->GetCurrent().GetCell(Comp->GetCurrent().SizeX / 2, Comp->GetCurrent().SizeY / 2);
			bHaveWeather = true;
		}
	}
	if (!bHaveWeather)
	{
		return;   // rien recu encore : le ciel du niveau reste tel quel
	}

	const float SkyLux = GetSkyLux();
	UpdateCoverage(Comp, GameSeconds, Camera);
	UpdateClouds(Here, DeltaTime);
	UpdateOcclusion(Camera, ViewPawn);
	UpdatePrecipitation(Here, Camera, DeltaTime, SkyLux);
	UpdateWetness(Here, Camera, DeltaTime);
	UpdateSnowAndSeason(Here, Camera, DeltaTime);

	// Eclairs recus du serveur.
	if (Comp)
	{
		TArray<FWeatherLightningNet> Strikes;
		Comp->TakeStrikes(Strikes);
		for (const FWeatherLightningNet& S : Strikes)
		{
			StartBolt(S, Camera);
		}
	}
	UpdateBolts(Camera, SkyLux);
}

float UWeatherRenderSubsystem::GetSkyLux() const
{
	// La lumiere directionnelle est tournee et dosee par l'horloge (soleil le jour, lune la nuit) : son
	// intensite (lux) dit combien il fait clair, quel que soit le reglage du niveau.
	const ADirectionalLight* Light = Sun.Get();
	const ULightComponent* LC = Light ? Light->GetLightComponent() : nullptr;
	return LC ? FMath::Max(LC->Intensity, 0.05f) : 10.0f;
}

// =====================================================================
//  Nuages
// =====================================================================

void UWeatherRenderSubsystem::UpdateCoverage(const UWeatherClientComponent* Comp, double GameSeconds, const FVector& CameraCm)
{
	// 4 mises a jour par seconde : la meteo change en minutes, pas en images.
	const double Now = GetWorld()->GetRealTimeSeconds();
	if (bHaveWindow && Now - LastCoverageRealSeconds < 0.25)
	{
		return;
	}
	LastCoverageRealSeconds = Now;

	// La grille de la texture : celle de la derniere fenetre recue, ou (meteo imposee sans rien recu)
	// une grille de 27 x 27 cellules de 4 km centree sur la camera.
	int32 W = 27, H = 27;
	double CellCm = 400000.0;
	FVector2D Origin(CameraCm.X - 13.5 * CellCm, CameraCm.Y - 13.5 * CellCm);
	const bool bReceived = Comp && Comp->HasData();
	if (bReceived)
	{
		const FWeatherNetSnapshot& S = Comp->GetCurrent();
		W = S.SizeX;
		H = S.SizeY;
		CellCm = S.CellM * 100.0;
		Origin = FVector2D(S.OriginXM * 100.0, S.OriginYM * 100.0);
	}

	if (!Coverage || Coverage->GetSizeX() != W || Coverage->GetSizeY() != H)
	{
		Coverage = UTexture2D::CreateTransient(W, H, PF_B8G8R8A8, TEXT("WeatherCoverage"));
		Coverage->SRGB = false;                    // des valeurs, pas des couleurs : lues telles quelles
		Coverage->Filter = TF_Bilinear;            // le nuage passe en douceur d'une cellule a l'autre
		Coverage->AddressX = TA_Clamp;             // au-dela de la fenetre : la valeur du bord
		Coverage->AddressY = TA_Clamp;
		Coverage->CompressionSettings = TC_VectorDisplacementmap;
		Coverage->UpdateResource();
		CloudMID->SetTextureParameterValue(WeatherRender::CloudCoverage, Coverage);
	}

	// Pixels B, G, R, A : orage, pluie (racine), nuages, neige. Chaque pixel au CENTRE de sa cellule,
	// interpole dans le temps comme tout ce que le client affiche.
	uint8* Pixels = new uint8[W * H * 4];
	for (int32 J = 0; J < H; ++J)
	{
		for (int32 I = 0; I < W; ++I)
		{
			FWeatherCell C;
			if (bForced)
			{
				C = Forced;
			}
			else
			{
				const FVector Center(Origin.X + (I + 0.5) * CellCm, Origin.Y + (J + 0.5) * CellCm, 0.0);
				if (!Comp->SampleAt(Center, GameSeconds, C))
				{
					C = Comp->GetCurrent().GetCell(I, J);
				}
			}
			uint8* P = &Pixels[(I + J * W) * 4];
			P[0] = (uint8)FMath::Clamp(FMath::RoundToInt(C.Storm * 255.0f), 0, 255);
			P[1] = (uint8)FMath::Clamp(FMath::RoundToInt(FMath::Sqrt(FMath::Max(C.PrecipMmH, 0.0f) / 10.0f) * 255.0f), 0, 255);
			P[2] = (uint8)FMath::Clamp(FMath::RoundToInt(C.Cloud * 255.0f), 0, 255);
			P[3] = (uint8)FMath::Clamp(FMath::RoundToInt(C.Snow * 255.0f), 0, 255);
		}
	}
	// Envoi a la carte graphique ; le tableau est libere par le thread de rendu, une fois copie.
	FUpdateTextureRegion2D* Region = new FUpdateTextureRegion2D(0, 0, 0, 0, W, H);
	Coverage->UpdateTextureRegions(0, 1, Region, W * 4, 4, Pixels,
		[](uint8* Data, const FUpdateTextureRegion2D* Regions)
		{
			delete[] Data;
			delete Regions;
		});
	++Stats.CoverageUploads;

	// La texture et sa fenetre changent ensemble : sinon les nuages sauteraient d'une cellule au recentrage.
	WindowOriginCm = Origin;
	WindowSizeCm = FVector2D(W * CellCm, H * CellCm);
	bHaveWindow = true;
	CloudMID->SetDoubleVectorParameterValue(WeatherRender::CloudWindowOrigin, FVector4(Origin.X, Origin.Y, 0.0, 0.0));
}

void UWeatherRenderSubsystem::UpdateClouds(const FWeatherCell& Here, float DeltaTime)
{
	const UWeatherSettings* Settings = GetDefault<UWeatherSettings>();
	UVolumetricCloudComponent* Cloud = CloudActor ? CloudActor->FindComponentByClass<UVolumetricCloudComponent>() : nullptr;
	if (!Cloud || !bHaveWindow)
	{
		return;
	}
	if (!bCloudApplied)
	{
		Cloud->SetMaterial(CloudMID);
		Cloud->SetLayerBottomAltitude(Settings->CloudLayerBottomKm);
		Cloud->SetLayerHeight(Settings->CloudLayerHeightKm);
		bCloudApplied = true;
		Stats.bCloudMaterialApplied = true;
		// Ombre des nuages au sol, portee par le soleil (reglage d'origine garde, remis si le rendu est coupe).
		if (ADirectionalLight* Light = Sun.Get())
		{
			if (UDirectionalLightComponent* DL = Cast<UDirectionalLightComponent>(Light->GetLightComponent()))
			{
				bOriginalCloudShadows = DL->bCastCloudShadows;
				OriginalCloudShadowStrength = DL->CloudShadowStrength;
				DL->bCastCloudShadows = true;
				DL->CloudShadowStrength = 1.0f;
				DL->MarkRenderStateDirty();
			}
		}
	}

	// Le bruit glisse avec le vent de la cellule de la camera (un seul vent pour tout le ciel visible).
	const double TileCm = Settings->CloudNoiseTileKm * 100000.0;
	CloudDriftCm.X = WeatherRenderDetail::Wrap(CloudDriftCm.X + Here.WindU * 100.0 * Settings->CloudDriftTimeScale * DeltaTime, TileCm);
	CloudDriftCm.Y = WeatherRenderDetail::Wrap(CloudDriftCm.Y + Here.WindV * 100.0 * Settings->CloudDriftTimeScale * DeltaTime, TileCm);
	// Le materiau lit le bruit en (position relative a la fenetre + decalage). Pour que le bruit reste attache
	// au MONDE quand la fenetre se recentre, le decalage contient aussi le coin de la fenetre (modulo une tuile).
	// Et pour qu'un vent vers +X pousse les nuages vers +X, on retranche le chemin parcouru.
	const double ShiftX = WeatherRenderDetail::Wrap(WindowOriginCm.X - CloudDriftCm.X, TileCm);
	const double ShiftY = WeatherRenderDetail::Wrap(WindowOriginCm.Y - CloudDriftCm.Y, TileCm);

	CloudMID->SetVectorParameterValue(WeatherRender::CloudWindow, FLinearColor((float)WindowSizeCm.X, (float)WindowSizeCm.Y,
		Settings->CloudLayerHeightKm * 100000.0f, Settings->CloudExtinctionPerM));
	CloudMID->SetVectorParameterValue(WeatherRender::CloudWind, FLinearColor((float)ShiftX, (float)ShiftY, (float)TileCm, 0.0f));
}

// =====================================================================
//  Pluie, neige, sol mouille, abri
// =====================================================================

void UWeatherRenderSubsystem::UpdateOcclusion(const FVector& CameraCm, APawn* ViewPawn)
{
	const WeatherRenderQuality::FLevel& L = WeatherRenderQuality::Get(AppliedQuality);
	if (!OcclusionTarget || L.OcclusionHz <= 0.0f)
	{
		return;
	}
	const double Now = GetWorld()->GetRealTimeSeconds();
	if (bOcclusionValid && Now - LastOcclusionRealSeconds < 1.0 / L.OcclusionHz)
	{
		return;
	}
	LastOcclusionRealSeconds = Now;
	// Le pion du joueur n'est pas un toit (sinon pas de pluie... sous son propre chapeau, ce qui se voit).
	OcclusionCapture->HiddenActors.Reset();
	OcclusionCapture->HiddenActors.Add(Host);
	if (ViewPawn)
	{
		OcclusionCapture->HiddenActors.Add(ViewPawn);
	}
	// Capture alignee sur une grille de 2 pixels : la carte ne "nage" pas quand on marche (pas de scintillement des bords de toit).
	const double Pixel = 2.0 * WeatherRenderDetail::OcclusionHalfCm / OcclusionTarget->SizeX;
	OcclusionCenterCm = FVector(FMath::GridSnap(CameraCm.X, 2.0 * Pixel), FMath::GridSnap(CameraCm.Y, 2.0 * Pixel), CameraCm.Z + WeatherRenderDetail::OcclusionAboveCm);
	OcclusionCapture->SetWorldLocation(OcclusionCenterCm);
	OcclusionCapture->CaptureScene();
	bOcclusionValid = true;
	++Stats.OcclusionCaptures;
	if (bShelterTestPending && Stats.OcclusionCaptures >= 3)
	{
		RunShelterTest();
	}
}

void UWeatherRenderSubsystem::RunShelterTest()
{
	UWorld* World = GetWorld();
	// Le terrain doit etre la : un rayon sous la capture doit toucher quelque chose.
	FHitResult Probe;
	FCollisionQueryParams Query(SCENE_QUERY_STAT(WeatherShelterTest), false);
	Query.AddIgnoredActor(Host);
	for (const TObjectPtr<AActor>& Hidden : OcclusionCapture->HiddenActors)
	{
		Query.AddIgnoredActor(Hidden.Get());
	}
	if (!World->LineTraceSingleByChannel(Probe, OcclusionCenterCm, OcclusionCenterCm - FVector(0, 0, 1.0e6), ECC_Visibility, Query))
	{
		return;   // pas encore de terrain : on reessaiera a la prochaine capture
	}
	bShelterTestPending = false;
	// Relecture de la carte (attend que la carte graphique ait fini la capture).
	TArray<FLinearColor> Pixels;
	FTextureRenderTargetResource* Res = OcclusionTarget->GameThread_GetRenderTargetResource();
	if (!Res || !Res->ReadLinearColorPixels(Pixels))
	{
		UE_LOG(LogVoxelWeather, Warning, TEXT("METEO | test de l'abri : relecture de la carte impossible"));
		return;
	}
	const int32 N = OcclusionTarget->SizeX;
	const double Half = WeatherRenderDetail::OcclusionHalfCm;
	// Quatre lectures possibles de l'image ; la bonne est celle du materiau (0). Les autres montrent l'ecart
	// qu'on aurait avec une erreur de sens : si l'une fait mieux que 0, le materiau lit l'image a l'envers.
	static const TCHAR* Names[4] = { TEXT("materiau (haut=+X, droite=+Y)"), TEXT("haut=-X"), TEXT("droite=-Y"), TEXT("X et Y echanges") };
	double ErrSum[4] = { 0, 0, 0, 0 };
	double ErrMax[4] = { 0, 0, 0, 0 };
	int32 Count = 0;
	for (int32 A = 0; A < 7; ++A)
	{
		for (int32 B = 0; B < 7; ++B)
		{
			const int32 Px = (int32)((A + 0.5) * N / 7);
			const int32 Py = (int32)((B + 0.5) * N / 7);
			const double U = (Px + 0.5) / N;
			const double V = (Py + 0.5) / N;
			const double Depth = Pixels[Px + Py * N].R;
			const double MapZ = OcclusionCenterCm.Z - Depth;
			const FVector2D Offsets[4] = {
				FVector2D((0.5 - V) * 2.0 * Half, (U - 0.5) * 2.0 * Half),
				FVector2D((V - 0.5) * 2.0 * Half, (U - 0.5) * 2.0 * Half),
				FVector2D((0.5 - V) * 2.0 * Half, (0.5 - U) * 2.0 * Half),
				FVector2D((U - 0.5) * 2.0 * Half, (0.5 - V) * 2.0 * Half),
			};
			double Errs[4];
			bool bAll = true;
			for (int32 K = 0; K < 4; ++K)
			{
				const FVector Start(OcclusionCenterCm.X + Offsets[K].X, OcclusionCenterCm.Y + Offsets[K].Y, OcclusionCenterCm.Z);
				FHitResult Hit;
				if (!World->LineTraceSingleByChannel(Hit, Start, Start - FVector(0, 0, 1.0e6), ECC_Visibility, Query))
				{
					bAll = false;
					break;
				}
				Errs[K] = FMath::Abs(MapZ - Hit.ImpactPoint.Z);
			}
			if (!bAll)
			{
				continue;
			}
			for (int32 K = 0; K < 4; ++K)
			{
				ErrSum[K] += Errs[K];
				ErrMax[K] = FMath::Max(ErrMax[K], Errs[K]);
			}
			++Count;
		}
	}
	if (Count == 0)
	{
		UE_LOG(LogVoxelWeather, Warning, TEXT("METEO | test de l'abri : aucun point mesurable"));
		return;
	}
	UE_LOG(LogVoxelWeather, Display, TEXT("METEO | test de l'abri : %d points, carte %d px sur %.0f m, capture a Z = %.0f cm"), Count, N, 2.0 * Half / 100.0, OcclusionCenterCm.Z);
	for (int32 K = 0; K < 4; ++K)
	{
		UE_LOG(LogVoxelWeather, Display, TEXT("METEO | test de l'abri :   lecture %-32s ecart moyen %7.1f cm, pire %7.1f cm"), Names[K], ErrSum[K] / Count, ErrMax[K]);
	}
}

void UWeatherRenderSubsystem::UpdatePrecipitation(const FWeatherCell& Here, const FVector& CameraCm, float DeltaTime, float SkyLux)
{
	const UWeatherSettings* Settings = GetDefault<UWeatherSettings>();
	// Part des gouttes affichees : racine de l'intensite (0,1 mm/h -> 10 %, 10 mm/h et plus -> toutes).
	const float Visible = FMath::Clamp(FMath::Sqrt(FMath::Max(Here.PrecipMmH, 0.0f) / 10.0f), 0.0f, 1.0f);
	Stats.VisibleShare = Visible;
	Stats.SnowShare = Here.Snow;
	const bool bShow = Visible > 0.01f && PrecipInstances > 0;
	Precip->SetVisibility(bShow);
	if (!bShow)
	{
		return;
	}
	const FVector Box(Settings->PrecipBoxM * 100.0, Settings->PrecipBoxM * 100.0, Settings->PrecipBoxHeightM * 100.0);
	// Vent reel au sol (m/s), borne : au-dela de 15 m/s la pluie serait presque horizontale.
	const FVector2D Wind = FVector2D(Here.WindU, Here.WindV).GetClampedToMaxSize(15.0f) * 100.0f;
	const float RainSpeed = 850.0f;   // 8,5 m/s : vitesse limite d'une goutte de 2 mm
	const float SnowSpeed = 100.0f;   // 1 m/s : un flocon
	RainDriftCm += FVector(Wind.X, Wind.Y, -RainSpeed) * DeltaTime;
	SnowDriftCm += FVector(Wind.X * 0.6f, Wind.Y * 0.6f, -SnowSpeed) * DeltaTime;   // la neige suit le vent, freinee
	// Decalage = chemin parcouru moins la camera, modulo la boite : les gouttes restent fixes dans le monde.
	auto Offset = [&Box](const FVector& Drift, const FVector& Cam)
	{
		return FVector(WeatherRenderDetail::Wrap(Drift.X - Cam.X, Box.X), WeatherRenderDetail::Wrap(Drift.Y - Cam.Y, Box.Y), WeatherRenderDetail::Wrap(Drift.Z - Cam.Z, Box.Z));
	};
	RainDriftCm = FVector(WeatherRenderDetail::Wrap(RainDriftCm.X, Box.X), WeatherRenderDetail::Wrap(RainDriftCm.Y, Box.Y), WeatherRenderDetail::Wrap(RainDriftCm.Z, Box.Z));
	SnowDriftCm = FVector(WeatherRenderDetail::Wrap(SnowDriftCm.X, Box.X), WeatherRenderDetail::Wrap(SnowDriftCm.Y, Box.Y), WeatherRenderDetail::Wrap(SnowDriftCm.Z, Box.Z));
	const FVector RainOff = Offset(RainDriftCm, CameraCm);
	const FVector SnowOff = Offset(SnowDriftCm, CameraCm);

	// Le composant suit la camera : ses bornes la contiennent toujours (jamais ecarte par le moteur).
	Precip->SetWorldLocation(CameraCm);
	const double Time = FMath::Fmod(GetWorld()->GetRealTimeSeconds(), 3600.0);
	PrecipMID->SetVectorParameterValue(WeatherRender::PrecipBox, FLinearColor((float)Box.X, (float)Box.Y, (float)Box.Z, Visible));
	PrecipMID->SetVectorParameterValue(WeatherRender::PrecipRainOffset, FLinearColor((float)RainOff.X, (float)RainOff.Y, (float)RainOff.Z, RainSpeed));
	PrecipMID->SetVectorParameterValue(WeatherRender::PrecipSnowOffset, FLinearColor((float)SnowOff.X, (float)SnowOff.Y, (float)SnowOff.Z, Here.Snow));
	// Goutte : 35 cm de long (le trajet pendant ~1/25 s), 1,2 cm de large (moins d'un pixel a 10 m : elle s'efface au loin).
	PrecipMID->SetVectorParameterValue(WeatherRender::PrecipLook, FLinearColor(35.0f, 1.2f, 1.5f, (float)Time));
	const bool bShelter = bOcclusionValid && OcclusionTarget;
	PrecipMID->SetVectorParameterValue(WeatherRender::PrecipWind, FLinearColor(Wind.X, Wind.Y, bShelter ? 1.0f : 0.0f, (float)WeatherRenderDetail::OcclusionHalfCm));
	// Luminance d'une goutte (cd/m2) ~ albedo x eclairement diffus / pi ; diffus = environ un quart du soleil.
	const float Nits = 0.3f * 0.25f * SkyLux / PI * Settings->PrecipBrightness;
	PrecipMID->SetVectorParameterValue(WeatherRender::PrecipLight, FLinearColor(Nits, Nits * 1.03f, Nits * 1.08f, 0.35f));
	if (bShelter)
	{
		PrecipMID->SetTextureParameterValue(WeatherRender::OcclusionMap, OcclusionTarget);
		const FVector Rel = OcclusionCenterCm - CameraCm;
		PrecipMID->SetVectorParameterValue(WeatherRender::OcclusionCenter, FLinearColor((float)Rel.X, (float)Rel.Y, (float)Rel.Z, 0.0f));
	}
}

void UWeatherRenderSubsystem::UpdateWetness(const FWeatherCell& Here, const FVector& CameraCm, float DeltaTime)
{
	const UWeatherSettings* Settings = GetDefault<UWeatherSettings>();
	const bool bRainLiquid = Here.PrecipMmH > 0.05f && Here.Snow < 0.5f && Here.TempC > 0.0f;
	if (bRainLiquid)
	{
		// Mouille en 30 s sous 2 mm/h, plus vite sous une averse.
		Wetness += DeltaTime * FMath::Min(Here.PrecipMmH / 2.0f, 4.0f) / 30.0f;
	}
	else
	{
		// Seche en WetDryRealMinutes a 15 C ; deux fois plus vite a 35 C, presque pas sous 0 C.
		const float DryFactor = FMath::Clamp(0.25f + Here.TempC / 20.0f, 0.05f, 2.0f);
		Wetness -= DeltaTime * DryFactor / (Settings->WetDryRealMinutes * 60.0f);
	}
	Wetness = FMath::Clamp(Wetness, 0.0f, 1.0f);
	Stats.Wetness = Wetness;

	const bool bShow = Wetness > 0.01f && WeatherRenderQuality::Get(AppliedQuality).bWetDecal;
	WetDecal->SetVisibility(bShow);
	if (!bShow)
	{
		return;
	}
	WetDecal->SetWorldLocation(CameraCm);
	const bool bShelter = bOcclusionValid && OcclusionTarget;
	// Opacite au plus 0,5 : un sol trempe a environ la moitie de sa clarte seche, et sa rugosite baisse
	// de moitie (reflets sans miroir). Au-dela, le sol perd sa couleur et devient un miroir gris.
	WetMID->SetVectorParameterValue(WeatherRender::WetParams, FLinearColor(0.5f * Wetness, (float)WeatherRenderDetail::WetHalfCm, bShelter ? 1.0f : 0.0f, (float)WeatherRenderDetail::OcclusionHalfCm));
	if (bShelter)
	{
		WetMID->SetTextureParameterValue(WeatherRender::OcclusionMap, OcclusionTarget);
		const FVector Rel = OcclusionCenterCm - CameraCm;
		WetMID->SetVectorParameterValue(WeatherRender::OcclusionCenter, FLinearColor((float)Rel.X, (float)Rel.Y, (float)Rel.Z, 0.0f));
	}
}

// =====================================================================
//  Eclairs
// =====================================================================

void UWeatherRenderSubsystem::StartBolt(const FWeatherLightningNet& Strike, const FVector& CameraCm)
{
	if (Bolts.Num() == 0)
	{
		return;
	}
	// Emplacement libre, sinon le plus ancien.
	int32 Best = 0;
	for (int32 K = 0; K < Bolts.Num(); ++K)
	{
		if (Bolts[K].StartRealSeconds < 0.0)
		{
			Best = K;
			break;
		}
		if (Bolts[K].StartRealSeconds < Bolts[Best].StartRealSeconds)
		{
			Best = K;
		}
	}
	FWeatherBoltSlot& Slot = Bolts[Best];
	const UWeatherSettings* Settings = GetDefault<UWeatherSettings>();
	FVector Ground(Strike.XM * 100.0, Strike.YM * 100.0, (double)Strike.GroundZCm);
	if (Strike.HitsGround())
	{
		// Le serveur donne le relief lisse de la carte ; on vise le vrai terrain s'il est charge ici (+-300 m).
		FHitResult Hit;
		FCollisionQueryParams Query(SCENE_QUERY_STAT(WeatherBoltGround), false);
		if (GetWorld()->LineTraceSingleByChannel(Hit, Ground + FVector(0, 0, 30000.0), Ground - FVector(0, 0, 30000.0), ECC_Visibility, Query))
		{
			Ground = Hit.ImpactPoint;
		}
	}
	// Base du nuage : altitude de la couche, et au moins 1 km au-dessus du sol (montagnes).
	const double CloudBaseZ = FMath::Max((double)Settings->CloudLayerBottomKm * 100000.0, Ground.Z + 100000.0);
	FRandomStream Rng(Strike.Seed);
	const FVector Top(Ground.X + Rng.FRandRange(-30000.0f, 30000.0f), Ground.Y + Rng.FRandRange(-30000.0f, 30000.0f), CloudBaseZ);

	Slot.StartRealSeconds = GetWorld()->GetRealTimeSeconds();
	Slot.Seed = Strike.Seed;
	Slot.Energy = Strike.Energy / 255.0f;
	Slot.bGround = Strike.HitsGround();
	Slot.Ground = Ground;
	// Lueur : un peu au-dessus de la base du nuage, au-dessus de l'impact.
	Slot.Glow = FVector(Top.X, Top.Y, CloudBaseZ + 0.15 * Settings->CloudLayerHeightKm * 100000.0);

	if (Slot.bGround)
	{
		FWeatherBoltGeometry Geo;
		// Largeur du ruban : grandit avec la distance pour rester visible (au moins ~2 pixels a 1080p).
		const double Dist = FVector::Dist(CameraCm, Ground);
		const float WidthCm = (float)FMath::Clamp(Dist * 0.002, 60.0, 4000.0);
		WeatherBolt::Build(Strike.Seed, Top, Ground, CameraCm, WidthCm, Geo);
		Slot.Mesh->SetWorldLocation(Ground);
		Slot.Mesh->CreateMeshSection_LinearColor(0, Geo.Vertices, Geo.Triangles, TArray<FVector>(), TArray<FVector2D>(), Geo.Colors, TArray<FProcMeshTangent>(), false);
		Slot.Mesh->SetMaterial(0, Slot.Material);
		++Stats.BoltsShown;
	}
	// Lumiere : pres du sol pour un eclair au sol (il eclaire le paysage), sous le nuage sinon.
	Slot.Light->SetWorldLocation(Slot.bGround ? FMath::Lerp(Ground, Top, 0.3) : FVector(Top.X, Top.Y, CloudBaseZ - 20000.0));
}

void UWeatherRenderSubsystem::UpdateBolts(const FVector& CameraCm, float SkyLux)
{
	const double Now = GetWorld()->GetRealTimeSeconds();
	const bool bLight = WeatherRenderQuality::Get(AppliedQuality).bBoltLight;
	float BestGlow = 0.0f;
	FVector GlowPos = FVector::ZeroVector;
	for (FWeatherBoltSlot& Slot : Bolts)
	{
		if (Slot.StartRealSeconds < 0.0)
		{
			continue;
		}
		const float Age = (float)(Now - Slot.StartRealSeconds);
		if (Age > WeatherBolt::LifeSeconds)
		{
			Slot.StartRealSeconds = -1.0;
			Slot.Mesh->SetVisibility(false);
			Slot.Light->SetVisibility(false);
			continue;
		}
		const float Env = WeatherBolt::Envelope(Slot.Seed, Age) * Slot.Energy;
		// Le canal de l'eclair est d'un eclat enorme : toujours bien plus lumineux que le ciel, jour comme nuit.
		const float BoltNits = FMath::Max(5000.0f, SkyLux * 3.0f);
		Slot.Mesh->SetVisibility(Slot.bGround && Env > 0.02f);
		Slot.Material->SetVectorParameterValue(WeatherRender::BoltParams, FLinearColor(0.75f, 0.82f, 1.0f, BoltNits * Env));
		// 20 millions de candelas : ~20 lux a 1 km, eblouissant la nuit (lune : 0,6 lux), discret en plein jour.
		Slot.Light->SetVisibility(bLight && Env > 0.02f);
		Slot.Light->SetIntensity(2.0e7f * Env * (Slot.bGround ? 1.0f : 0.3f));
		if (Env > BestGlow)
		{
			BestGlow = Env;
			GlowPos = Slot.Glow;
		}
	}
	// Lueur dans les nuages : le plus fort des eclairs en cours (un seul parametre dans le materiau).
	if (bHaveWindow)
	{
		const UWeatherSettings* Settings = GetDefault<UWeatherSettings>();
		const double LayerBottomCm = Settings->CloudLayerBottomKm * 100000.0;
		const float GlowNits = FMath::Max(300.0f, SkyLux * 0.3f) * BestGlow;
		CloudMID->SetVectorParameterValue(WeatherRender::CloudFlash, FLinearColor((float)(GlowPos.X - WindowOriginCm.X), (float)(GlowPos.Y - WindowOriginCm.Y),
			(float)(GlowPos.Z - LayerBottomCm), GlowNits));
		// Lumiere du ciel dans les nuages : ~8 % de l'eclairement du soleil, renvoye en diffus (L = E / pi).
		const float AmbientNits = Settings->CloudAmbientShare * SkyLux / PI;
		CloudMID->SetVectorParameterValue(WeatherRender::CloudExtra, FLinearColor(300000.0f, AmbientNits, 0.0f, 0.0f));
	}
}

void UWeatherRenderSubsystem::LogDiagnostics() const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	UE_LOG(LogVoxelWeather, Display, TEXT("METEO | diagnostic : eclairement du soleil (ou de la lune) %.2f lux : echelle de la luminosite des gouttes, des eclairs et de la lumiere dans les nuages"), GetSkyLux());
	// Les nuages : l'acteur, sa visibilite, sa couche, son materiau.
	const UVolumetricCloudComponent* Cloud = CloudActor ? CloudActor->FindComponentByClass<UVolumetricCloudComponent>() : nullptr;
	if (Cloud)
	{
		const UMaterialInterface* Mat = Cloud->Material.Get();
		UE_LOG(LogVoxelWeather, Display, TEXT("METEO | diagnostic : nuages %s, visible %d, cache en jeu %d, couche %.2f km + %.2f km, portee du trace %.0f km, materiau %s"),
			*CloudActor->GetName(), Cloud->IsVisible() ? 1 : 0, CloudActor->IsHidden() ? 1 : 0, Cloud->LayerBottomAltitude, Cloud->LayerHeight,
			Cloud->TracingMaxDistance, Mat ? *Mat->GetPathName() : TEXT("aucun"));
	}
	else
	{
		UE_LOG(LogVoxelWeather, Display, TEXT("METEO | diagnostic : pas de composant de nuages"));
	}
	// L'atmosphere : les nuages sont poses sur sa planete (altitude comptee depuis son sol).
	int32 Atmospheres = 0;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (const USkyAtmosphereComponent* Sky = It->FindComponentByClass<USkyAtmosphereComponent>())
		{
			++Atmospheres;
			UE_LOG(LogVoxelWeather, Display, TEXT("METEO | diagnostic : atmosphere %s, mode de placement %d, rayon de la planete %.0f km, acteur a Z = %.0f cm"),
				*It->GetName(), (int32)Sky->TransformMode, Sky->BottomRadius, It->GetActorLocation().Z);
		}
	}
	if (Atmospheres == 0)
	{
		UE_LOG(LogVoxelWeather, Display, TEXT("METEO | diagnostic : aucune atmosphere (Sky Atmosphere) dans le niveau"));
	}
	// Les materiaux : compilation finie ? erreurs ?
	const UMaterialInterface* Mats[4] = { CloudMID ? CloudMID->GetMaterial() : nullptr, PrecipMID ? PrecipMID->GetMaterial() : nullptr,
		WetMID ? WetMID->GetMaterial() : nullptr, BoltMaterial.Get() };
	for (const UMaterialInterface* M : Mats)
	{
		const FMaterialResource* Res = M ? M->GetMaterialResource(GMaxRHIShaderPlatform) : nullptr;
		if (!Res)
		{
			UE_LOG(LogVoxelWeather, Display, TEXT("METEO | diagnostic : materiau %s sans ressource de rendu"), M ? *M->GetName() : TEXT("absent"));
			continue;
		}
		UE_LOG(LogVoxelWeather, Display, TEXT("METEO | diagnostic : materiau %s, compilation %s, %d erreur(s)"),
			*M->GetName(), Res->IsCompilationFinished() ? TEXT("finie") : TEXT("en cours"), Res->GetCompileErrors().Num());
		for (const FString& E : Res->GetCompileErrors())
		{
			UE_LOG(LogVoxelWeather, Warning, TEXT("METEO | diagnostic :   %s"), *E);
		}
	}
}

void UWeatherRenderSubsystem::PlayLocalStrike(const FVector& GroundCm, uint16 Seed, uint8 Energy, bool bGround)
{
	UWorld* World = GetWorld();
	FVector Camera;
	APawn* Pawn = nullptr;
	APlayerController* PC = nullptr;
	if (!bSetupDone || bSetupFailed || !World || !WeatherRenderDetail::LocalView(World, Camera, Pawn, PC))
	{
		return;
	}
	FWeatherLightningNet Net;
	Net.XM = (int32)FMath::RoundToDouble(GroundCm.X / 100.0);
	Net.YM = (int32)FMath::RoundToDouble(GroundCm.Y / 100.0);
	Net.GroundZCm = (int32)GroundCm.Z;
	Net.Seed = Seed;
	Net.Energy = Energy;
	Net.Flags = bGround ? 1 : 0;
	StartBolt(Net, Camera);
}

// =====================================================================
//  Debug : meteo imposee, banc GPU
// =====================================================================

void UWeatherRenderSubsystem::SetForced(const FWeatherCell& Cell)
{
	Forced = Cell;
	bForced = true;
	LastCoverageRealSeconds = -1.0;   // texture refaite a l'image suivante
}

void UWeatherRenderSubsystem::ClearForced()
{
	bForced = false;
	LastCoverageRealSeconds = -1.0;
}

void UWeatherRenderSubsystem::ForceSeasonBenchCell(float SnowCm)
{
	FWeatherCell C;
	C.TempC = -2.0f;
	C.Humidity = 0.6f;
	C.Cloud = 0.2f;
	C.WindU = 2.0f;
	C.SnowDepthCm = SnowCm;
	C.Green = 0.1f;
	C.Autumn = 0.6f;
	SetForced(C);
}

void UWeatherRenderSubsystem::StartSeasonBench(int32 FramesPerConfig)
{
	if (SeasonBenchConfig >= 0 || BenchConfig >= 0)
	{
		return;   // un banc a la fois
	}
	SeasonBenchFrames = FMath::Clamp(FramesPerConfig, 30, 2000);
	SeasonBenchConfig = 0;
	SeasonBenchFrame = 0;
	SeasonBenchAccumMs = 0.0;
	SeasonBenchResults.Reset();
	// 30 s pour que le terrain se charge autour de la camera (sinon la scene change pendant la mesure).
	SeasonBenchStartRealSeconds = GetWorld()->GetRealTimeSeconds() + 30.0;
	ForceSeasonBenchCell(0.0f);
	UE_LOG(LogVoxelWeather, Display, TEXT("METEO | banc de la neige au sol : debut dans 30 s, %d images par reglage"), SeasonBenchFrames);
}

void UWeatherRenderSubsystem::TickSeasonBench()
{
	if (SeasonBenchConfig < 0 || GetWorld()->GetRealTimeSeconds() < SeasonBenchStartRealSeconds)
	{
		return;
	}
	if (SeasonBenchConfig == 0 && SeasonBenchFrame == 0)
	{
		// Le materiau de la neige doit etre compile, sinon on mesurerait un decal vide.
		const UMaterialInterface* M = SnowMID ? SnowMID->GetMaterial() : nullptr;
		const FMaterialResource* Res = M ? M->GetMaterialResource(GMaxRHIShaderPlatform) : nullptr;
		if (!M)
		{
			UE_LOG(LogVoxelWeather, Warning, TEXT("METEO | banc de la neige au sol : M_WeatherSnowDecal absent"));
			SeasonBenchConfig = -1;
			ClearForced();
			return;
		}
		if (Res && !Res->IsCompilationFinished())
		{
			SeasonBenchStartRealSeconds = GetWorld()->GetRealTimeSeconds() + 2.0;
			return;
		}
	}
	// 30 images d'attente apres chaque changement, puis mesure ; capture au milieu de la mesure.
	++SeasonBenchFrame;
	if (SeasonBenchFrame > 30)
	{
		SeasonBenchAccumMs += FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles(0));
	}
	if (SeasonBenchFrame == 30 + SeasonBenchFrames / 2)
	{
		static const TCHAR* Names[4] = { TEXT("SeasonBench_sec1"), TEXT("SeasonBench_neige30"), TEXT("SeasonBench_neige4"), TEXT("SeasonBench_sec2") };
		FScreenshotRequest::RequestScreenshot(Names[SeasonBenchConfig], false, false);
	}
	if (SeasonBenchFrame < 30 + SeasonBenchFrames)
	{
		return;
	}
	SeasonBenchResults.Add(SeasonBenchAccumMs / SeasonBenchFrames);
	++SeasonBenchConfig;
	SeasonBenchFrame = 0;
	SeasonBenchAccumMs = 0.0;
	static const float Snow[4] = { 0.0f, 30.0f, 4.0f, 0.0f };
	if (SeasonBenchConfig <= 3)
	{
		ForceSeasonBenchCell(Snow[SeasonBenchConfig]);
		return;
	}
	const double Base = 0.5 * (SeasonBenchResults[0] + SeasonBenchResults[3]);
	UE_LOG(LogVoxelWeather, Display, TEXT("METEO | banc de la neige au sol : sans neige %.2f ms au debut, %.2f ms a la fin%s"),
		SeasonBenchResults[0], SeasonBenchResults[3], FMath::Abs(SeasonBenchResults[0] - SeasonBenchResults[3]) > 0.1 * Base ? TEXT(" -> SCENE INSTABLE, ecarts peu fiables") : TEXT(""));
	UE_LOG(LogVoxelWeather, Display, TEXT("METEO | banc de la neige au sol :   30 cm (couverture pleine) : %.2f ms, soit %+.2f ms"), SeasonBenchResults[1], SeasonBenchResults[1] - Base);
	UE_LOG(LogVoxelWeather, Display, TEXT("METEO | banc de la neige au sol :   4 cm (plaques) : %.2f ms, soit %+.2f ms"), SeasonBenchResults[2], SeasonBenchResults[2] - Base);
	SeasonBenchConfig = -1;
	ClearForced();
	// Sur la machine qui simule, l'etat des saisons au joueur et le cout du modele, dans le meme log.
	GEngine->Exec(GetWorld(), TEXT("Weather.Season"));
	GEngine->Exec(GetWorld(), TEXT("Weather.Bench 50"));
}

void UWeatherRenderSubsystem::StartGpuBench(int32 FramesPerConfig)
{
	if (BenchConfig >= 0)
	{
		return;
	}
	BenchFrames = FMath::Clamp(FramesPerConfig, 30, 2000);
	BenchConfig = 0;
	BenchFrame = 0;
	BenchAccumMs = 0.0;
	BenchResults.Reset();
	// Sous un orage : nuages pleins, forte pluie, eclairs reguliers. On garde l'etat d'avant pour le remettre.
	BenchStartRealSeconds = GetWorld()->GetRealTimeSeconds() + 30.0;
	bBenchSavedForced = bForced;
	BenchSavedCell = Forced;
	BenchSavedQuality = CVarWeatherQuality.GetValueOnGameThread();
	BenchSavedRender = CVarWeatherRender.GetValueOnGameThread();
	FWeatherCell Storm;
	Storm.TempC = 18.0f;
	Storm.Humidity = 0.95f;
	Storm.Cloud = 1.0f;
	Storm.PrecipMmH = 12.0f;
	Storm.Storm = 1.0f;
	Storm.WindU = 6.0f;
	Storm.WindV = 2.0f;
	Storm.PressureHPa = -12.0f;
	SetForced(Storm);
	CVarWeatherRender->Set(0, ECVF_SetByConsole);
	UE_LOG(LogVoxelWeather, Display, TEXT("METEO | banc GPU : %d images par reglage (rendu coupe, puis qualites 0 a 3), sous un orage impose"), BenchFrames);
}

void UWeatherRenderSubsystem::TickBench()
{
	if (BenchConfig < 0 || GetWorld()->GetRealTimeSeconds() < BenchStartRealSeconds)
	{
		return;
	}
	if (BenchConfig == 0 && BenchFrame == 0)
	{
		// Un materiau encore en compilation est remplace par celui par defaut (ou rien, pour les nuages) :
		// on mesurerait un ciel vide. On attend donc que les quatre soient prets.
		const UMaterialInterface* Mats[4] = { CloudMID->GetMaterial(), PrecipMID->GetMaterial(), WetMID->GetMaterial(), BoltMaterial.Get() };
		for (const UMaterialInterface* M : Mats)
		{
			const FMaterialResource* Res = M ? M->GetMaterialResource(GMaxRHIShaderPlatform) : nullptr;
			if (Res && !Res->IsCompilationFinished())
			{
				BenchStartRealSeconds = GetWorld()->GetRealTimeSeconds() + 2.0;
				return;
			}
		}
	}
	// 30 images d'attente apres chaque changement (compilation, captures, adaptation de l'exposition), puis mesure.
	++BenchFrame;
	if (BenchFrame > 30)
	{
		BenchAccumMs += FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles(0));
		// Un eclair toutes les 30 images, pour que leur cout soit dans la moyenne.
		FVector Camera;
		APawn* Pawn = nullptr;
		APlayerController* PC = nullptr;
		if (BenchConfig > 0 && BenchFrame % 30 == 0 && WeatherRenderDetail::LocalView(GetWorld(), Camera, Pawn, PC))
		{
			PlayLocalStrike(Camera + FVector(150000.0, 50000.0, -Camera.Z), (uint16)BenchFrame, 220, true);
		}
	}
	if (BenchFrame < 30 + BenchFrames)
	{
		return;
	}
	BenchResults.Add(BenchAccumMs / BenchFrames);
	// Une image par reglage, pour comparer a l'oeil (Saved/Screenshots/<plateforme>/).
	const bool bOffConfig = BenchConfig == 0 || BenchConfig == 5;
	FScreenshotRequest::RequestScreenshot(bOffConfig ? FString::Printf(TEXT("WeatherBench_coupe%d"), BenchConfig == 0 ? 1 : 2) : FString::Printf(TEXT("WeatherBench_qualite%d"), BenchConfig - 1), false, false);
	++BenchConfig;
	BenchFrame = 0;
	BenchAccumMs = 0.0;
	if (BenchConfig <= 4)
	{
		CVarWeatherRender->Set(1, ECVF_SetByConsole);
		CVarWeatherQuality->Set(BenchConfig - 1, ECVF_SetByConsole);
		return;
	}
	if (BenchConfig == 5)
	{
		// "Coupe" une seconde fois a la fin : si les deux mesures different, la scene a change pendant le banc
		// (terrain qui se charge, shaders qui compilent) et les ecarts ne sont pas fiables.
		CVarWeatherRender->Set(0, ECVF_SetByConsole);
		return;
	}
	// Fini : resultat, puis retour a l'etat d'avant.
	const double Base = 0.5 * (BenchResults[0] + BenchResults[5]);
	UE_LOG(LogVoxelWeather, Display, TEXT("METEO | banc GPU : image entiere, rendu coupe (nuages d'origine du niveau) : %.2f ms au debut, %.2f ms a la fin%s"),
		BenchResults[0], BenchResults[5], FMath::Abs(BenchResults[0] - BenchResults[5]) > 0.1 * Base ? TEXT(" -> SCENE INSTABLE, ecarts peu fiables") : TEXT(""));
	for (int32 Q = 0; Q < 4; ++Q)
	{
		UE_LOG(LogVoxelWeather, Display, TEXT("METEO | banc GPU :   qualite %d : %.2f ms, soit %+.2f ms pour la meteo"), Q, BenchResults[Q + 1], BenchResults[Q + 1] - Base);
	}
	BenchConfig = -1;
	LogDiagnostics();
	CVarWeatherQuality->Set(BenchSavedQuality, ECVF_SetByConsole);
	CVarWeatherRender->Set(BenchSavedRender, ECVF_SetByConsole);
	if (bBenchSavedForced)
	{
		SetForced(BenchSavedCell);
	}
	else
	{
		ClearForced();
	}
}
