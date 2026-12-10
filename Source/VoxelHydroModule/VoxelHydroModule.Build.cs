     using UnrealBuildTool;
	 
	     public class VoxelHydroModule: ModuleRules
	     {
	          public VoxelHydroModule(ReadOnlyTargetRules Target) : base(Target)
	          {
	                PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
					PublicDependencyModuleNames.AddRange(new string[]
					{
						"Core", "CoreUObject", "Engine", "NetCore",   // NetCore : FFastArraySerializer (etape 7)
						"VoxelModule",                                // le terrain ; JAMAIS l'inverse
						"RealtimeMeshComponent",                      // le rendu de l'eau
						"VoxelModule",
                        "RealtimeMeshComponent"
                    });
	          }
	     }