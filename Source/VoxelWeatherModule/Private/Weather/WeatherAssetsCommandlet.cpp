#include "Weather/WeatherAssetsCommandlet.h"

#include "VoxelWeatherModule.h"

#if WITH_EDITOR
#include "Weather/WeatherMaterialCode.h"
#include "Weather/WeatherRenderNames.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/Texture.h"
#include "Engine/Texture2D.h"
#include "Engine/VolumeTexture.h"
#include "MaterialEditingLibrary.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCloudLayer.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionDoubleVectorParameter.h"
#include "Materials/MaterialExpressionUtils.h"
#include "Materials/MaterialExpressionPerInstanceRandom.h"
#include "Materials/MaterialExpressionSubtract.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTextureObjectParameter.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionVertexColor.h"
#include "Materials/MaterialExpressionVolumetricAdvancedMaterialOutput.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "Materials/MaterialParameterCollection.h"
#include "Misc/PackageName.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"

namespace WeatherAssetsDetail
{
	/** Ajoute un noeud du type T au materiau, a la position (X, Y) du graphe (pour qu'il reste lisible a l'ecran). */
	template <typename T>
	T* AddNode(UMaterial* Material, int32 X, int32 Y)
	{
		return Cast<T>(UMaterialEditingLibrary::CreateMaterialExpression(Material, T::StaticClass(), X, Y));
	}

	/** Parametre vecteur (4 flottants), avec sa valeur par defaut. */
	UMaterialExpressionVectorParameter* AddVector(UMaterial* Material, FName Name, const FLinearColor& Default, int32 X, int32 Y)
	{
		UMaterialExpressionVectorParameter* Node = AddNode<UMaterialExpressionVectorParameter>(Material, X, Y);
		Node->ParameterName = Name;
		Node->DefaultValue = Default;
		return Node;
	}

	/** Parametre texture (objet, pas echantillon : le HLSL l'echantillonne lui-meme). */
	UMaterialExpressionTextureObjectParameter* AddTexture(UMaterial* Material, FName Name, UTexture* Default, int32 X, int32 Y)
	{
		UMaterialExpressionTextureObjectParameter* Node = AddNode<UMaterialExpressionTextureObjectParameter>(Material, X, Y);
		Node->ParameterName = Name;
		Node->Texture = Default;
		// Le type d'echantillonnage doit correspondre a la texture (couleur, masques, lineaire...) sinon erreur de compilation.
		Node->SamplerType = MaterialExpressionUtils::GetSamplerTypeForTexture(Default);
		return Node;
	}

	/** Position du monde, relative a la camera (float, sans probleme de precision loin de l'origine). */
	UMaterialExpressionWorldPosition* AddCameraRelativePosition(UMaterial* Material, bool bWithoutOffsets, int32 X, int32 Y)
	{
		UMaterialExpressionWorldPosition* Node = AddNode<UMaterialExpressionWorldPosition>(Material, X, Y);
		Node->WorldPositionShaderOffset = bWithoutOffsets ? WPT_CameraRelativeNoOffsets : WPT_CameraRelative;
		return Node;
	}

	/** Broche "RGBA" d'un parametre vecteur : la broche 0 ne donne que RGB (3 composantes), le HLSL lit aussi w. */
	constexpr int32 VectorRGBA = 5;

	/** Sortie supplementaire d'un noeud Custom. */
	FCustomOutput MakeOutput(const TCHAR* Name, ECustomMaterialOutputType Type)
	{
		FCustomOutput Out;
		Out.OutputName = Name;
		Out.OutputType = Type;
		return Out;
	}

	/** Un noeud Custom : son HLSL, sa sortie principale, ses entrees (nom -> noeud, sortie OutputIndex). */
	struct FCustomInputSpec
	{
		const TCHAR* Name;
		UMaterialExpression* Node;
		int32 OutputIndex = 0;
	};

	UMaterialExpressionCustom* AddCustom(UMaterial* Material, const TCHAR* Description, const TCHAR* Code, ECustomMaterialOutputType OutputType,
		const TArray<FCustomInputSpec>& Inputs, const TArray<FCustomOutput>& ExtraOutputs, int32 X, int32 Y)
	{
		UMaterialExpressionCustom* Node = AddNode<UMaterialExpressionCustom>(Material, X, Y);
		Node->Description = Description;
		Node->Code = Code;
		Node->OutputType = OutputType;
		Node->Inputs.Reset();
		for (const FCustomInputSpec& Spec : Inputs)
		{
			FCustomInput In;
			In.InputName = Spec.Name;
			In.Input.Connect(Spec.OutputIndex, Spec.Node);
			Node->Inputs.Add(In);
		}
		Node->AdditionalOutputs = ExtraOutputs;
		Node->RebuildOutputs();   // cree les broches des sorties supplementaires
		return Node;
	}

	/** Branche la sortie OutputName (vide = la principale) du noeud sur une propriete du materiau. */
	void Connect(UMaterialExpression* Node, const TCHAR* OutputName, EMaterialProperty Property)
	{
		if (!UMaterialEditingLibrary::ConnectMaterialProperty(Node, OutputName, Property))
		{
			UE_LOG(LogVoxelWeather, Error, TEXT("METEO | ressources : branchement impossible (%s -> propriete %d)"), OutputName, (int32)Property);
		}
	}

	/**
	 * Materiau vide pret a remplir, dans /Game/Weather/<Name>. S'il existe deja sur le disque, on le charge et on
	 * efface ses noeuds (le fichier garde son identite : les references depuis d'autres ressources restent bonnes).
	 */
	UMaterial* NewMaterial(const FString& Name)
	{
		const FString PackageName = FString(WeatherRender::AssetFolder) / Name;
		UPackage* Package = nullptr;
		if (FPackageName::DoesPackageExist(PackageName))
		{
			// Un paquet recree par-dessus un fichier existant sans le charger ne peut pas etre ecrit.
			Package = LoadPackage(nullptr, *PackageName, LOAD_None);
		}
		if (!Package)
		{
			Package = CreatePackage(*PackageName);
		}
		Package->FullyLoad();
		UMaterial* Material = FindObject<UMaterial>(Package, *Name);
		if (Material)
		{
			UMaterialEditingLibrary::DeleteAllMaterialExpressions(Material);
		}
		else
		{
			Material = NewObject<UMaterial>(Package, *Name, RF_Public | RF_Standalone | RF_Transactional);
		}
		Material->PreEditChange(nullptr);
		return Material;
	}

	/** Compile, range le graphe et ecrit le .uasset. Vrai si l'ecriture a reussi. */
	bool Finish(UMaterial* Material)
	{
		UMaterialEditingLibrary::LayoutMaterialExpressions(Material);
		Material->PostEditChange();
		UPackage* Package = Material->GetOutermost();
		Package->MarkPackageDirty();
		FAssetRegistryModule::AssetCreated(Material);
		const FString File = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		Args.Error = GLog;   // les raisons d'un echec d'ecriture vont dans le log
		const bool bSaved = UPackage::SavePackage(Package, Material, *File, Args);
		UE_LOG(LogVoxelWeather, Display, TEXT("METEO | ressources : %s %s"), *File, bSaved ? TEXT("ecrit") : TEXT("ECHEC D'ECRITURE"));
		return bSaved;
	}

	// -----------------------------------------------------------------
	//  Nuages : domaine Volume, utilise par le Volumetric Cloud.
	//  Albedo = BaseColor, Extinction = SubsurfaceColor, lueur = Emissive (convention du moteur pour ce domaine).
	// -----------------------------------------------------------------
	bool BuildClouds(UTexture* White, UTexture* ShapeNoise, UTexture* ErosionNoise)
	{
		using namespace WeatherRender;
		UMaterial* M = NewMaterial(TEXT("M_WeatherClouds"));
		M->MaterialDomain = MD_Volume;
		M->BlendMode = BLEND_Additive;        // impose par le domaine Volume
		M->SetUsageByFlag(MATUSAGE_VolumetricCloud, true);   // sinon le moteur refuse de l'utiliser dans les nuages (jeu sans editeur)

		// Position du monde (grand monde, double) moins le coin de la fenetre (double) : petit nombre, precis partout.
		UMaterialExpressionWorldPosition* World = AddNode<UMaterialExpressionWorldPosition>(M, -1400, -200);
		World->WorldPositionShaderOffset = WPT_Default;
		UMaterialExpressionDoubleVectorParameter* Origin = AddNode<UMaterialExpressionDoubleVectorParameter>(M, -1400, -50);
		Origin->ParameterName = CloudWindowOrigin;
		Origin->DefaultValue = FVector4d(0.0, 0.0, 0.0, 0.0);
		UMaterialExpressionSubtract* Rel = AddNode<UMaterialExpressionSubtract>(M, -1150, -150);
		Rel->A.Connect(0, World);
		Rel->B.Connect(0, Origin);

		UMaterialExpressionCloudSampleAttribute* Sample = AddNode<UMaterialExpressionCloudSampleAttribute>(M, -1400, 100);
		const int32 NormAltitudeOutput = 2;   // sorties : Altitude, AltitudeInLayer, NormAltitudeInLayer, ShadowSampleDistance

		UMaterialExpressionTextureObjectParameter* Cov = AddTexture(M, CloudCoverage, White, -1400, 250);
		UMaterialExpressionTextureObjectParameter* Shape = AddTexture(M, TEXT("WeatherShapeNoise"), ShapeNoise, -1400, 400);
		UMaterialExpressionTextureObjectParameter* Erosion = AddTexture(M, TEXT("WeatherErosionNoise"), ErosionNoise, -1400, 550);
		// Valeurs par defaut = un ciel moyen sur une fenetre de 108 km : le materiau reste montrable seul dans l'editeur.
		UMaterialExpressionVectorParameter* Win = AddVector(M, CloudWindow, FLinearColor(10800000.f, 10800000.f, 800000.f, 0.04f), -1400, 700);
		UMaterialExpressionVectorParameter* Wind = AddVector(M, CloudWind, FLinearColor(0.f, 0.f, 1200000.f, 0.f), -1400, 850);
		UMaterialExpressionVectorParameter* Flash = AddVector(M, CloudFlash, FLinearColor(0.f, 0.f, 0.f, 0.f), -1400, 1000);
		UMaterialExpressionVectorParameter* Extra = AddVector(M, CloudExtra, FLinearColor(300000.f, 0.f, 0.f, 0.f), -1400, 1150);

		const TArray<FCustomOutput> DensityOutputs = {
			MakeOutput(TEXT("Extinction"), CMOT_Float1),
			MakeOutput(TEXT("Emissive"), CMOT_Float3),
		};
		UMaterialExpressionCustom* Density = AddCustom(M, TEXT("Densite des nuages"), WeatherMaterialCode::CloudDensity, CMOT_Float3,
			{ { TEXT("Pos"), Rel }, { TEXT("NormAlt"), Sample, NormAltitudeOutput }, { TEXT("Cov"), Cov }, { TEXT("Shape"), Shape },
			  { TEXT("Erosion"), Erosion }, { TEXT("Win"), Win, VectorRGBA }, { TEXT("Wind"), Wind, VectorRGBA }, { TEXT("Flash"), Flash, VectorRGBA }, { TEXT("Extra"), Extra, VectorRGBA } },
			DensityOutputs, -800, 0);
		Connect(Density, TEXT(""), MP_BaseColor);
		Connect(Density, TEXT("Extinction"), MP_SubsurfaceColor);
		Connect(Density, TEXT("Emissive"), MP_EmissiveColor);

		UMaterialExpressionCustom* Conservative = AddCustom(M, TEXT("Densite conservatrice"), WeatherMaterialCode::CloudConservative, CMOT_Float4,
			{ { TEXT("Pos"), Rel }, { TEXT("NormAlt"), Sample, NormAltitudeOutput }, { TEXT("Cov"), Cov }, { TEXT("Win"), Win, VectorRGBA } },
			{}, -800, 500);
		UMaterialExpressionVolumetricAdvancedMaterialOutput* Advanced = AddNode<UMaterialExpressionVolumetricAdvancedMaterialOutput>(M, -300, 500);
		Advanced->ConservativeDensity.Connect(0, Conservative);
		Advanced->bGrayScaleMaterial = true;                    // albedo et extinction gris : le moteur calcule un seul canal
		Advanced->MultiScatteringApproximationOctaveCount = 2;  // diffusion multiple approchee : nuages lumineux, pas gris plats
		return Finish(M);
	}

	// -----------------------------------------------------------------
	//  Pluie et neige : translucide, sans eclairage, deux faces, pour des instances de carres.
	// -----------------------------------------------------------------
	bool BuildPrecip(UTexture* Black)
	{
		using namespace WeatherRender;
		UMaterial* M = NewMaterial(TEXT("M_WeatherPrecip"));
		M->MaterialDomain = MD_Surface;
		M->BlendMode = BLEND_Translucent;
		M->SetShadingModel(MSM_Unlit);
		M->TwoSided = true;
		M->SetUsageByFlag(MATUSAGE_InstancedStaticMeshes, true);   // dessine par des instances (une par goutte)

		UMaterialExpressionWorldPosition* VPos = AddCameraRelativePosition(M, true, -1400, -300);
		UMaterialExpressionWorldPosition* PPos = AddCameraRelativePosition(M, false, -1400, 900);
		UMaterialExpressionTextureCoordinate* UV = AddNode<UMaterialExpressionTextureCoordinate>(M, -1400, -150);
		UMaterialExpressionPerInstanceRandom* InstRand = AddNode<UMaterialExpressionPerInstanceRandom>(M, -1400, 0);
		UMaterialExpressionVectorParameter* Box = AddVector(M, PrecipBox, FLinearColor(4000.f, 4000.f, 3000.f, 0.f), -1400, 150);
		UMaterialExpressionVectorParameter* RainOff = AddVector(M, PrecipRainOffset, FLinearColor(0.f, 0.f, 0.f, 850.f), -1400, 300);
		UMaterialExpressionVectorParameter* SnowOff = AddVector(M, PrecipSnowOffset, FLinearColor(0.f, 0.f, 0.f, 0.f), -1400, 450);
		UMaterialExpressionVectorParameter* Look = AddVector(M, PrecipLook, FLinearColor(35.f, 0.8f, 1.5f, 0.f), -1400, 600);
		UMaterialExpressionVectorParameter* Wind = AddVector(M, PrecipWind, FLinearColor(0.f, 0.f, 0.f, 2000.f), -1400, 750);
		UMaterialExpressionVectorParameter* OccCenter = AddVector(M, OcclusionCenter, FLinearColor(0.f, 0.f, 3000.f, 0.f), -1400, 1050);
		UMaterialExpressionTextureObjectParameter* Occ = AddTexture(M, OcclusionMap, Black, -1400, 1200);
		UMaterialExpressionVectorParameter* Tint = AddVector(M, PrecipLight, FLinearColor(0.8f, 0.85f, 0.9f, 0.35f), -1400, 1350);

		UMaterialExpressionCustom* Offset = AddCustom(M, TEXT("Place des gouttes"), WeatherMaterialCode::PrecipOffset, CMOT_Float3,
			{ { TEXT("VPos"), VPos }, { TEXT("UV"), UV }, { TEXT("InstRand"), InstRand }, { TEXT("Box"), Box, VectorRGBA }, { TEXT("RainOff"), RainOff, VectorRGBA },
			  { TEXT("SnowOff"), SnowOff, VectorRGBA }, { TEXT("Look"), Look, VectorRGBA }, { TEXT("Wind"), Wind, VectorRGBA }, { TEXT("OccCenter"), OccCenter, VectorRGBA }, { TEXT("Occ"), Occ } },
			{}, -800, 0);
		Connect(Offset, TEXT(""), MP_WorldPositionOffset);

		UMaterialExpressionCustom* Color = AddCustom(M, TEXT("Aspect des gouttes"), WeatherMaterialCode::PrecipLook, CMOT_Float3,
			{ { TEXT("UV"), UV }, { TEXT("InstRand"), InstRand }, { TEXT("SnowOff"), SnowOff, VectorRGBA }, { TEXT("Tint"), Tint, VectorRGBA }, { TEXT("PPos"), PPos } },
			{ MakeOutput(TEXT("Opacity"), CMOT_Float1) }, -800, 700);
		Connect(Color, TEXT(""), MP_EmissiveColor);
		Connect(Color, TEXT("Opacity"), MP_Opacity);
		return Finish(M);
	}

	// -----------------------------------------------------------------
	//  Sol mouille : decal. Seules la couleur, la rugosite et l'opacite sont branchees : le moteur en deduit que
	//  le decal ne touche ni aux normales ni au reste (les normales du sol restent intactes).
	// -----------------------------------------------------------------
	bool BuildWetDecal(UTexture* Black)
	{
		using namespace WeatherRender;
		UMaterial* M = NewMaterial(TEXT("M_WeatherWetDecal"));
		M->MaterialDomain = MD_DeferredDecal;
		M->BlendMode = BLEND_Translucent;

		UMaterialExpressionWorldPosition* PPos = AddCameraRelativePosition(M, false, -1200, -100);
		UMaterialExpressionVectorParameter* Wet = AddVector(M, WetParams, FLinearColor(0.f, 3000.f, 0.f, 2000.f), -1200, 50);
		UMaterialExpressionVectorParameter* OccCenter = AddVector(M, OcclusionCenter, FLinearColor(0.f, 0.f, 3000.f, 0.f), -1200, 200);
		UMaterialExpressionTextureObjectParameter* Occ = AddTexture(M, OcclusionMap, Black, -1200, 350);
		UMaterialExpressionCustom* Opacity = AddCustom(M, TEXT("Humidite du sol"), WeatherMaterialCode::WetDecal, CMOT_Float1,
			{ { TEXT("PPos"), PPos }, { TEXT("Wet"), Wet, VectorRGBA }, { TEXT("OccCenter"), OccCenter, VectorRGBA }, { TEXT("Occ"), Occ } }, {}, -700, 100);
		Connect(Opacity, TEXT(""), MP_Opacity);

		// Sol mouille : plus sombre (on melange vers un brun presque noir) et plus lisse (reflets).
		UMaterialExpressionConstant3Vector* Dark = AddNode<UMaterialExpressionConstant3Vector>(M, -700, -150);
		Dark->Constant = FLinearColor(0.03f, 0.025f, 0.02f);
		Connect(Dark, TEXT(""), MP_BaseColor);
		UMaterialExpressionConstant* Smooth = AddNode<UMaterialExpressionConstant>(M, -700, -50);
		Smooth->R = 0.08f;
		Connect(Smooth, TEXT(""), MP_Roughness);
		return Finish(M);
	}

	// -----------------------------------------------------------------
	//  Neige au sol (phase 5) : decal translucide, blanc mat, seulement sur les faces tournees vers le ciel.
	// -----------------------------------------------------------------
	bool BuildSnowDecal(UTexture* Black)
	{
		using namespace WeatherRender;
		UMaterial* M = NewMaterial(TEXT("M_WeatherSnowDecal"));
		M->MaterialDomain = MD_DeferredDecal;
		M->BlendMode = BLEND_Translucent;

		UMaterialExpressionWorldPosition* PPos = AddCameraRelativePosition(M, false, -1200, -100);
		UMaterialExpressionVectorParameter* Snow = AddVector(M, SnowParams, FLinearColor(0.f, 30000.f, 0.f, 2000.f), -1200, 50);
		UMaterialExpressionVectorParameter* NoiseOff = AddVector(M, SnowNoiseOffset, FLinearColor(0.f, 0.f, 0.f, 0.f), -1200, 200);
		UMaterialExpressionVectorParameter* OccCenter = AddVector(M, OcclusionCenter, FLinearColor(0.f, 0.f, 3000.f, 0.f), -1200, 350);
		UMaterialExpressionTextureObjectParameter* Occ = AddTexture(M, OcclusionMap, Black, -1200, 500);
		UMaterialExpressionCustom* Opacity = AddCustom(M, TEXT("Neige au sol"), WeatherMaterialCode::SnowDecal, CMOT_Float1,
			{ { TEXT("PPos"), PPos }, { TEXT("Snow"), Snow, VectorRGBA }, { TEXT("NoiseOff"), NoiseOff, VectorRGBA },
			  { TEXT("OccCenter"), OccCenter, VectorRGBA }, { TEXT("Occ"), Occ } }, {}, -700, 150);
		Connect(Opacity, TEXT(""), MP_Opacity);

		// Neige : blanc un peu bleute (albedo ~0,85, celui d'une neige tassee), mate.
		UMaterialExpressionConstant3Vector* White = AddNode<UMaterialExpressionConstant3Vector>(M, -700, -150);
		White->Constant = FLinearColor(0.82f, 0.85f, 0.9f);
		Connect(White, TEXT(""), MP_BaseColor);
		UMaterialExpressionConstant* Rough = AddNode<UMaterialExpressionConstant>(M, -700, -50);
		Rough->R = 0.7f;
		Connect(Rough, TEXT(""), MP_Roughness);
		return Finish(M);
	}

	/**
	 * Collection de parametres de saison (phase 5). Si elle existe deja, on la garde et on ajoute seulement les
	 * parametres qui manquent : recreer un parametre changerait son identifiant et casserait les materiaux qui le lisent.
	 */
	bool BuildSeasonCollection()
	{
		using namespace WeatherRender;
		const FString Name = TEXT("MPC_WeatherSeason");
		const FString PackageName = FString(AssetFolder) / Name;
		UPackage* Package = FPackageName::DoesPackageExist(PackageName) ? LoadPackage(nullptr, *PackageName, LOAD_None) : nullptr;
		if (!Package)
		{
			Package = CreatePackage(*PackageName);
		}
		Package->FullyLoad();
		UMaterialParameterCollection* Mpc = FindObject<UMaterialParameterCollection>(Package, *Name);
		if (!Mpc)
		{
			Mpc = NewObject<UMaterialParameterCollection>(Package, *Name, RF_Public | RF_Standalone | RF_Transactional);
		}
		Mpc->PreEditChange(nullptr);
		const TPair<FName, float> Wanted[] = {
			{ SeasonSnowDepth, 0.0f }, { SeasonSnowCover, 0.0f }, { SeasonGreen, 1.0f },
			{ SeasonAutumn, 0.0f }, { SeasonIce, 0.0f }, { SeasonWetness, 0.0f } };
		for (const TPair<FName, float>& W : Wanted)
		{
			if (!Mpc->ScalarParameters.ContainsByPredicate([&W](const FCollectionScalarParameter& P) { return P.ParameterName == W.Key; }))
			{
				FCollectionScalarParameter P;   // son identifiant (Guid) est tire a la construction
				P.ParameterName = W.Key;
				P.DefaultValue = W.Value;
				Mpc->ScalarParameters.Add(P);
			}
		}
		Mpc->PostEditChange();
		Package->MarkPackageDirty();
		FAssetRegistryModule::AssetCreated(Mpc);
		const FString File = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		Args.Error = GLog;
		const bool bSaved = UPackage::SavePackage(Package, Mpc, *File, Args);
		UE_LOG(LogVoxelWeather, Display, TEXT("METEO | ressources : %s %s (%d parametres)"), *File, bSaved ? TEXT("ecrit") : TEXT("ECHEC D'ECRITURE"), Mpc->ScalarParameters.Num());
		return bSaved;
	}

	// -----------------------------------------------------------------
	//  Eclair : additif, sans eclairage, deux faces (ruban de triangles face a la camera).
	// -----------------------------------------------------------------
	bool BuildBolt()
	{
		using namespace WeatherRender;
		UMaterial* M = NewMaterial(TEXT("M_WeatherBolt"));
		M->MaterialDomain = MD_Surface;
		M->BlendMode = BLEND_Additive;
		M->SetShadingModel(MSM_Unlit);
		M->TwoSided = true;

		UMaterialExpressionVertexColor* VC = AddNode<UMaterialExpressionVertexColor>(M, -900, -100);
		UMaterialExpressionVectorParameter* Bolt = AddVector(M, BoltParams, FLinearColor(0.75f, 0.82f, 1.0f, 50.0f), -900, 100);
		UMaterialExpressionCustom* Emissive = AddCustom(M, TEXT("Lumiere de l'eclair"), WeatherMaterialCode::BoltEmissive, CMOT_Float3,
			{ { TEXT("VC"), VC }, { TEXT("Bolt"), Bolt, VectorRGBA } }, {}, -500, 0);
		Connect(Emissive, TEXT(""), MP_EmissiveColor);
		return Finish(M);
	}
}
#endif

UWeatherAssetsCommandlet::UWeatherAssetsCommandlet()
{
	IsClient = false;
	IsServer = false;
	IsEditor = true;
	LogToConsole = true;
}

int32 UWeatherAssetsCommandlet::Main(const FString& Params)
{
#if WITH_EDITOR
	using namespace WeatherAssetsDetail;
	UTexture* White = LoadObject<UTexture>(nullptr, WeatherRender::WhiteTexturePath);
	UTexture* Black = LoadObject<UTexture>(nullptr, WeatherRender::BlackTexturePath);
	UTexture* ShapeNoise = LoadObject<UTexture>(nullptr, WeatherRender::ShapeNoisePath);
	UTexture* ErosionNoise = LoadObject<UTexture>(nullptr, WeatherRender::ErosionNoisePath);
	if (!White || !Black || !Cast<UVolumeTexture>(ShapeNoise) || !Cast<UVolumeTexture>(ErosionNoise))
	{
		UE_LOG(LogVoxelWeather, Error, TEXT("METEO | ressources : textures du moteur introuvables (blanc %d, noir %d, bruit de forme %d, bruit d'erosion %d)"),
			White != nullptr, Black != nullptr, Cast<UVolumeTexture>(ShapeNoise) != nullptr, Cast<UVolumeTexture>(ErosionNoise) != nullptr);
		return 1;
	}
	int32 Failures = 0;
	Failures += BuildClouds(White, ShapeNoise, ErosionNoise) ? 0 : 1;
	Failures += BuildPrecip(Black) ? 0 : 1;
	Failures += BuildWetDecal(Black) ? 0 : 1;
	Failures += BuildBolt() ? 0 : 1;
	Failures += BuildSnowDecal(Black) ? 0 : 1;
	Failures += BuildSeasonCollection() ? 0 : 1;
	UE_LOG(LogVoxelWeather, Display, TEXT("METEO | ressources : %d ressources ecrites, %d echecs"), 6 - Failures, Failures);
	return Failures == 0 ? 0 : 1;
#else
	UE_LOG(LogVoxelWeather, Error, TEXT("METEO | ressources : le commandlet a besoin de l'editeur"));
	return 1;
#endif
}
