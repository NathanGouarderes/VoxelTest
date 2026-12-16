#include "VoxelAISimulationModule/Public/VoxelAISimulationModule .h"

DEFINE_LOG_CATEGORY(LogVoxelSim);

IMPLEMENT_MODULE(FVoxelAISimulationModule, VoxelAISimulationModule);

void FVoxelAISimulationModule::StartupModule()
{
	UE_LOG(LogVoxelSim, Log, TEXT("VoxelAISimulationModule : demarrage"));
}

void FVoxelAISimulationModule::ShutdownModule()
{
	UE_LOG(LogVoxelSim, Log, TEXT("VoxelAISimulationModule : arret"));
}
