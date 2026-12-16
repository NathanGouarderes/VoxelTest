// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "FChunckDataStructure.h"
#include "EChunkVariant.h"
#include "../../VoxelModule/Public/Structs/FChunkEditLayer.h"
#include "Settlement/FSettlementPlan.h"
#include "../../VoxelModule/Public/Structs/FTerrainConfig.h"
class AChunckManager;

/**
 * Un job de generation de chunk. Le worker ne lit QUE : Coord, RenderLOD, GenerationId, ChunkSize,
 * Edits, BrushOps et SharedFTerrainConfig (le terrain vient entierement de FTerrainGenerator).
 * Les anciens champs (SurfaceAmplitude, CaveFrequency, SurfaceNoise, CaveNoise...) etaient recopies
 * a chaque job sans jamais etre lus : retires.
 */
struct FChunkGenJob
{
	int32 RenderLOD = 0;
	int32 CollisionLOD = 0;
	bool  bNeedsCollision = false;
	int32 GenerationId = 0;
	FIntVector Coord;
	EChunkVariant Variant;
	int32 ChunkSize = 32; // Valeur par défaut de sécurité
	TMap<int32, FVoxelDataStructure> Edits;
	TArray<FVoxelBrushOp> BrushOps;

	TSharedPtr<const FSettlementPlan, ESPMode::ThreadSafe> SettlementPlan;

	TSharedPtr<const FTerrainConfig, ESPMode::ThreadSafe> SharedFTerrainConfig;

	FChunkGenJob() : Coord(FIntVector::ZeroValue), Variant(EChunkVariant::Full){}
	FChunkGenJob(FIntVector InCoord, EChunkVariant InVariant, AChunckManager* Manager, int32 InLOD, int32 InGenerationId);

};
