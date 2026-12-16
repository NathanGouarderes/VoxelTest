#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleInterface.h"
#include "Modules/ModuleManager.h"

// Categorie de log des PNJ incarnes. DECLAREE ici (extern, exportee), DEFINIE dans VoxelAIModule.cpp.
// C'est le schema qui evite le LNK2001 : une seule definition, visible des autres modules.
VOXELAIMODULE_API DECLARE_LOG_CATEGORY_EXTERN(LogVoxelAI, Log, All);

class VOXELAIMODULE_API FVoxelAIModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
};
// IMPLEMENT_MODULE est dans le .cpp : dans un header, il serait recopie par chaque fichier qui l'inclut.
