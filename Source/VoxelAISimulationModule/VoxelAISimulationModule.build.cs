using System.IO;
using UnrealBuildTool;

public class VoxelAISimulationModule : ModuleRules
{
    public VoxelAISimulationModule(ReadOnlyTargetRules Target) : base(Target)
    {
        // Modules dont tu as besoin
        PrivateDependencyModuleNames.AddRange(
            new string[]
            {
                "Core",                  // ← OBLIGATOIRE pour Misc/PlatformMisc.h
            }
        );

        string FastNoiseLite = Path.Combine(ModuleDirectory, "../ThirdParty/FastNoiseLite");
        PublicIncludePaths.Add(FastNoiseLite);

        PublicDependencyModuleNames.AddRange(
            new string[] { "Core" }
        );

        // Configuration supplémentaire si nécessaire
    }
}