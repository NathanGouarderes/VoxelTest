using UnrealBuildTool;

// Vie des villes : habitants, emploi du temps, silhouettes dans les rues.
// Couche A PART de la simulation des PNJ : elle lit le plan des villes (VoxelModule) et l'heure du monde
// (VoxelWeatherModule). Tout se calcule sur chaque machine, a partir de la graine des batiments et de l'horloge
// repliquee : rien n'est replique ici. Seule exception (PNJ, phase 5) : pour le village simule, elle dessine la vue des
// champs (Sim/SimFieldView.h) que VoxelAIModule recoit du serveur et lui donne (UTownLifeSubsystem::SetSimVillage).
public class VoxelTownLifeModule : ModuleRules
{
	public VoxelTownLifeModule(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine",
			"VoxelModule",          // FSettlementPlan : batiments, rues, itineraires (AChunckManager::SettlementPlan)
			"VoxelAISimulationModule",   // FSimFieldView : la vue des champs du village simule (C++ pur, sans voxels)
		});
		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"VoxelWeatherModule",   // UWorldClockSubsystem : l'heure du monde, la meme sur toutes les machines
			"MeshDescription", "StaticMeshDescription",   // formes des cultures, construites au lancement
			"AnimationCore",        // cinematique inverse des bras (gestes des habitants)
		});
	}
}
