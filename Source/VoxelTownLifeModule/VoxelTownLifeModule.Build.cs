using UnrealBuildTool;

// Vie des villes : habitants, emploi du temps, silhouettes dans les rues.
// Couche A PART de la simulation des PNJ (VoxelAISimulationModule, VoxelAIModule) : elle ne lit que le plan des villes
// (VoxelModule) et l'heure du monde (VoxelWeatherModule). Tout se calcule sur chaque machine, a partir de la graine
// des batiments et de l'horloge repliquee : rien n'est replique ici.
public class VoxelTownLifeModule : ModuleRules
{
	public VoxelTownLifeModule(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine",
			"VoxelModule",          // FSettlementPlan : batiments, rues, itineraires (AChunckManager::SettlementPlan)
		});
		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"VoxelWeatherModule",   // UWorldClockSubsystem : l'heure du monde, la meme sur toutes les machines
			"MeshDescription", "StaticMeshDescription",   // formes des cultures, construites au lancement
			"AnimationCore",        // cinematique inverse des bras (gestes des habitants)
		});
	}
}
