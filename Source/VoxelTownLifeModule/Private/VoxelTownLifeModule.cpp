#include "VoxelTownLifeModule.h"
#include "Modules/ModuleManager.h"

DEFINE_LOG_CATEGORY(LogTownLife);

// Aucun travail au chargement : le sous-systeme du monde (UTownLifeSubsystem) fait tout.
IMPLEMENT_MODULE(FDefaultModuleImpl, VoxelTownLifeModule);
