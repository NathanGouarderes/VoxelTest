#include "VoxelAISimulationModule/Public/VoxelAISimulationModule .h"

DEFINE_LOG_CATEGORY_STATIC(LogVoxelAI, Log, All);


void FVoxelAISimulationModule::StartupModule()
{
	UE_LOG(LogTemp, Warning, TEXT("VoxelAIModule Module Startup"));

}

void FVoxelAISimulationModule::ShutdownModule()
{
	UE_LOG(LogTemp, Warning, TEXT("VoxelAIModule Module Shutdown"));
}

#undef LOCTEXT_NAMESPACE
