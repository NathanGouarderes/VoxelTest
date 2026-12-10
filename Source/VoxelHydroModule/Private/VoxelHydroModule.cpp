#include "VoxelHydroModule.h"

DEFINE_LOG_CATEGORY_STATIC(LogVoxelHydro, Log, All);

IMPLEMENT_MODULE(FVoxelHydroModule, VoxelHydroModule);

void FVoxelHydroModule::StartupModule()
{
	UE_LOG(LogVoxelHydro, Log, TEXT("FVoxelHydroModule charge"));
}

void FVoxelHydroModule::ShutdownModule()
{
	UE_LOG(LogVoxelHydro, Log, TEXT("FVoxelHydroModule décharge"));
}
#undef LOCTEXT_NAMESPACE
