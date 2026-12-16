#include "VoxelAIModule.h"

DEFINE_LOG_CATEGORY(LogVoxelAI);

IMPLEMENT_MODULE(FVoxelAIModule, VoxelAIModule);

void FVoxelAIModule::StartupModule()
{
	UE_LOG(LogVoxelAI, Log, TEXT("VoxelAIModule : demarrage"));
}

void FVoxelAIModule::ShutdownModule()
{
	UE_LOG(LogVoxelAI, Log, TEXT("VoxelAIModule : arret"));
}
