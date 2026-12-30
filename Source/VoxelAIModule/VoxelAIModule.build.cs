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
                           "VoxelTownLifeModule",                     // phase 5 : la vie des villes dessine les champs du village simule
                           "Slate", "SlateCore",                      // phase 8D : le texte au-dessus des tetes
                           "InputCore",                               // phase 9C : les touches du joueur (EKeys)
                           "HTTP", "Json", "Sockets" }                // phase 8D : parler a llama-server, sur cette machine seulement
        );

        // Phase 8D : le modele de langage part AVEC le jeu, en fichiers ordinaires a cote des .pak (NonUFS) : le joueur ne
        // telecharge rien d'autre, et peut changer de modele plus tard. Voir LLM/README.md. Les gros fichiers ne sont pas
        // dans git : s'ils manquent, le jeu se compile quand meme et les habitants gardent leurs phrases simples.
        if (Target.Platform == UnrealTargetPlatform.Win64)
        {
            string Llm = System.IO.Path.Combine(ModuleDirectory, "..", "..", "LLM");
            if (System.IO.File.Exists(System.IO.Path.Combine(Llm, "bin", "llama-server.exe")))
            {
                RuntimeDependencies.Add("$(ProjectDir)/LLM/llm.ini", StagedFileType.NonUFS);
                RuntimeDependencies.Add("$(ProjectDir)/LLM/README.md", StagedFileType.NonUFS);
                RuntimeDependencies.Add("$(ProjectDir)/LLM/bin/...", StagedFileType.NonUFS);
                RuntimeDependencies.Add("$(ProjectDir)/LLM/models/...", StagedFileType.NonUFS);
                RuntimeDependencies.Add("$(ProjectDir)/LLM/licences/...", StagedFileType.NonUFS);
            }
        }
    }
}
