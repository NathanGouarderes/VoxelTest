using UnrealBuildTool;

// Module des PNJ INCARNES : le pawn, son controleur, sa creation par le serveur.
// Regle des dependances (tuto "Faire marcher un PNJ", phase 1) :
//  - il connait VoxelModule (sol voxel, corps voxel) et la simulation (identite des PNJ) ;
//  - il ne connait JAMAIS VoxelTest ni VoxelRenderer. C'est VoxelTest qui depend de lui.
public class VoxelAIModule : ModuleRules
{
    public VoxelAIModule(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        // PUBLIQUES : leurs headers sont inclus par NOS headers publics.
        // Exemple : VoxelAIController.h inclut AIController.h (AIModule), PNJBase.h inclut Character.h (Engine).
        PublicDependencyModuleNames.AddRange(
            new string[] { "Core", "CoreUObject", "Engine", "AIModule", "GameplayTasks", "VoxelModule", "VoxelAISimulationModule" }
        );

        // PRIVEES : utilisees seulement dans nos .cpp.
        PrivateDependencyModuleNames.AddRange(
            new string[] { "NavigationSystem", "VoxelWeatherModule",   // VoxelWeatherModule : l'heure du monde (horloge)
                           "VoxelTownLifeModule" }                    // phase 5 : la vie des villes dessine les champs du village simule
        );
    }
}
