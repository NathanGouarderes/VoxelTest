#pragma once

#include "CoreMinimal.h"
#include "World/FWorldMap.h"

/**
 * Phase 6 de la carte du monde : ou le monde du jeu se pose sur la carte.
 *
 * Le jeu vit pres de l'origine : le joueur y apparait, les rivieres locales (FRiverGenerator, +-20 km) et les villes
 * (FSettlementGenerator, +-10 km) s'y calculent. Le centre du domaine peut tomber en mer ou sur un glacier : on choisit
 * donc un point de la carte, et on le pose sur le voxel (0, 0) du monde (FWorldMap::SetAnchorVox).
 *
 * Le point choisi est l'echantillon de relief ADMISSIBLE le plus proche du centre de l'ile (barycentre des terres) :
 *   - terre ferme, hors lac, hors lit de la grande riviere elle-meme ;
 *   - altitude entre MinAltitudeM et MaxAltitudeM, pente sous MaxSlopePct ;
 *   - a plus de MinSeaDistanceKm de la mer ;
 *   - une riviere drainant RiverAreaKm2 a moins de RiverDistanceM ;
 *   - climat tempere (mediterraneen, subtropical humide, oceanique, continental) ;
 *   - du relief en vue : un point au moins MinReliefInViewM plus haut a moins de ReliefViewKm (sinon le joueur
 *     apparait dans une plaine plate jusqu'a l'horizon).
 * Si aucun point ne passe, on relache les conditions dans cet ordre : relief en vue, riviere, climat, puis mer ; en
 * dernier recours, la terre la plus proche du centre. Le niveau de relachement est rapporte.
 *
 * Tout est en entiers, et la meilleure case de chaque ligne est retenue puis comparee dans l'ordre des lignes :
 * le resultat ne depend ni des threads ni de la machine.
 */
struct FWorldMapSpawnReport
{
    bool bFound = false;
    int32 RelaxLevel = 0;        // 0 : toutes les conditions ; 1 : sans relief en vue ; 2 : sans riviere ; 3 : sans climat ; 4 : sans distance a la mer ; 5 : terre la plus proche
    int32 CellI = 0;             // echantillon de relief choisi
    int32 CellJ = 0;
    int64 AnchorXVox = 0;        // sa position en voxels depuis le centre du domaine (FWorldMap::SetAnchorVox)
    int64 AnchorYVox = 0;
    int32 AltitudeM = 0;
    int32 SeaDistanceKm = 0;
    int32 ReliefInViewM = 0;     // le plus haut point a moins de ReliefViewKm, au-dessus du point choisi (m)
    int32 ClimateZone = 0;
    double Ms = 0.0;
};

struct VOXELMODULE_API FWorldMapSpawn
{
    /** Cherche le point (voir plus haut) et l'ecrit dans la carte (SetAnchorVox). Faux si la carte n'a aucune terre. */
    static bool FindAndApplyAnchor(FWorldMap& Map, FWorldMapSpawnReport& OutReport);
};
