using UnrealBuildTool;

// Module de la meteo, des saisons et des catastrophes.
// Phase 1 : seulement l'horloge du monde. Les dependances vers VoxelModule (terrain, carte du monde)
// et VoxelHydroModule (eau) seront ajoutees dans les phases qui en ont besoin, pas avant.
public class VoxelWeatherModule : ModuleRules
{
	public VoxelWeatherModule(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine",
			"VoxelAISimulationModule",   // FSimTime et SimCalendar : la simulation des PNJ lit le meme calendrier
		});
	}
}
