using UnrealBuildTool;

// Module de la meteo, des saisons et des catastrophes.
// Phase 1 : l'horloge du monde. Phase 2 : la simulation meteo, qui lit la carte du monde (VoxelModule).
// Phase 3 : le rendu (nuages, pluie, neige, sol mouille, eclairs).
// VoxelHydroModule (eau) sera ajoute dans la phase qui en a besoin (remplissage des crateres), pas avant.
public class VoxelWeatherModule : ModuleRules
{
	public VoxelWeatherModule(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine",
			"VoxelAISimulationModule",   // FSimTime et SimCalendar : la simulation des PNJ lit le meme calendrier
			"DeveloperSettings",         // UWeatherSettings (en-tete public) : Parametres du projet > Jeu > Meteo
		});
		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"VoxelModule",               // FWorldMap et FWorldMapRegistry : climat, relief et mer de la carte (phase 2)
			"ProceduralMeshComponent",   // trace des eclairs (phase 3)
			"RHI",                       // RHIGetGPUFrameCycles : banc GPU du rendu (Weather.RenderBench)
			"RenderCore",                // FUpdateTextureRegion2D, cibles de rendu
		});
		// Le commandlet qui cree les materiaux de la meteo (WeatherAssetsCommandlet) a besoin des outils de
		// l'editeur ; dans le jeu seul, ce code n'est pas compile (#if WITH_EDITOR).
		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.AddRange(new string[] { "UnrealEd", "MaterialEditor", "AssetRegistry" });
		}
	}
}
