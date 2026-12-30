#pragma once

#include "CoreMinimal.h"
#include "Sim/SimTown.h"

struct FSettlementPlan;

/** Phase 10D : les autres villes du plan, vues du village simule.
 *  La route de chacune est le plus court chemin sur les VRAIES routes du generateur, copiee une fois en metres.
 *  Une ville sans route jusqu'au village (une ile) est laissee de cote. Lit le plan, ne le change jamais. */
VOXELAIMODULE_API TArray<FTownSeed> MakeTownSeeds(const FSettlementPlan& Plan, int32 HomeSiteId, FIntPoint HomeMeters, int32 VoxCm, int32 PersonsPerHousehold, int32 MaxTowns = 24, int32 MaxRoadM = 150000);
