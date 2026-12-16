// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleInterface.h"
#include "Modules/ModuleManager.h"

// Categorie de log du module de simulation (avant, elle s'appelait LogVoxelAI, comme celle du module
// VoxelAIModule : les deux etaient echangees). Les fichiers Sim/ gardent aussi leurs categories locales.
VOXELAISIMULATIONMODULE_API DECLARE_LOG_CATEGORY_EXTERN(LogVoxelSim, Log, All);

class VOXELAISIMULATIONMODULE_API FVoxelAISimulationModule  : public  IModuleInterface
{
	public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
};
// IMPLEMENT_MODULE est dans le .cpp : dans un header, il serait compile par chaque fichier qui l'inclut.
