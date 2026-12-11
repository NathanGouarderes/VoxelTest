using System.IO;
using UnrealBuildTool;

public class VoxelModule : ModuleRules
{
    public VoxelModule(ReadOnlyTargetRules Target) : base(Target)
    {
        // Modules dont tu as besoin
        PrivateDependencyModuleNames.AddRange(
            new string[]
            {
                "Core",                  // ← OBLIGATOIRE pour Misc/PlatformMisc.h
                "CoreUObject",
                "Engine",
                "ImageWrapper"           // export PNG de la carte du monde (WorldMap.Export)
            }
        );

        string FastNoiseLite = Path.Combine(ModuleDirectory, "../ThirdParty/FastNoiseLite");
        PublicIncludePaths.Add(FastNoiseLite);

        // Si ton module doit exposer des API à l’extérieur :
        PublicDependencyModuleNames.AddRange(
            new string[] { "Core", "NetCore", "CoreUObject", "Engine", "ProceduralMeshComponent", "GeometryFramework", "MeshDescription", "StaticMeshDescription", "RealtimeMeshComponent", "GameplayTags", "Niagara" }
        );

        // Configuration supplémentaire si nécessaire
    }
}