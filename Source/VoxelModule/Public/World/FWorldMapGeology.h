#pragma once

#include "CoreMinimal.h"
#include "World/FWorldMap.h"

/**
 * Geologie de la carte du monde (mission terrain, phase 5) : remplit Rock et SoilDepth (grille de relief).
 * La geologie devient une CONSEQUENCE de la tectonique, de l'erosion et du climat ; elle remplacera le bruit de
 * provinces de FTerrainGenerator en phase 6.
 *
 * 1. COLONNE DE ROCHES de chaque point (de haut en bas) :
 *    - croute oceanique : basalte ;
 *    - arc volcanique   : laves (andesite) sur ArcLavaThicknessM, puis le batholite de granite ;
 *    - rift             : remplissage de gres et d'argilites, coulees de basalte par endroits, puis le socle ;
 *    - continent        : couverture sedimentaire en trois couches, dont l'ordre depend du milieu de depot
 *                         (plate-forme calcaire, gres, marnes, ou molasse au pied des chaines), puis le socle :
 *                         granite et gneiss sur un continent stable ; schistes puis gneiss sous une chaine de
 *                         collision, perces de plutons de granite.
 *    Dans les chaines (fort soulevement), la couverture est amincie : elle a ete charriee et erodee.
 * 2. PROFONDEUR D'EXHUMATION : enveloppe lissee des sommets (maximum sur EnvelopeRadiusKm) moins l'altitude, plus
 *    OrogenExhumationM dans une chaine pleine. Une vallee profonde entaille donc les couches : les flancs montrent
 *    des bandes de roches, et le coeur des grandes chaines montre le gneiss jusqu'aux sommets (comme dans les Alpes).
 * 3. DEPOTS RECENTS, qui recouvrent la roche en place (du plus prioritaire au moins prioritaire) : fonds de lacs et
 *    plaines d'inondation (alluvions), plages (sable), laves des volcans actifs, dunes des deserts (sable), moraines
 *    des anciens glaciers (sur les pentes douces). En mer : sable pres de la cote, vase au-dela.
 * 4. SOL : alteration d'autant plus profonde qu'il fait chaud et humide, amincie par la pente, plus mince sur le
 *    calcaire, decapee par les anciens glaciers ; un depot meuble compte de toute son epaisseur.
 *
 * DETERMINISME : entiers seulement ; chaque case ne lit que des donnees deja calculees : parallele sans dependre
 * de l'ordre des threads.
 */

/** Bilan de la phase 5, pour les logs, WorldMap.Info et WorldMap.Geology. */
struct FWorldMapGeologyReport
{
    bool bComputed = false;           // faux : carte relue du cache (seules les statistiques de champs sont remplies)
    int64 LandCells = 0;              // cases de relief de terre (lacs compris)
    int64 RockCells[(int32)EWorldMapRock::Count] = {};   // cases de terre par roche affleurante
    int32 MeanSoilDm = 0;             // epaisseur moyenne de materiau meuble sur terre (10 cm)
    int32 MaxSoilDm = 0;
    double MacroMs = 0.0;             // enveloppe, chaines, couverture, milieux de depot (grille macro)
    double ReliefMs = 0.0;            // roche et sol de chaque case de relief
};

struct VOXELMODULE_API FWorldMapGeology
{
    /** Remplit Rock et SoilDepth. Map doit sortir de la phase 4. Faux (OutError) si un reglage est incoherent. */
    static bool Build(FWorldMap& Map, FWorldMapGeologyReport& OutReport, FString& OutError);

    /** Statistiques relues des champs : apres un calcul ET apres une lecture du cache. */
    static void ComputeFieldStats(const FWorldMap& Map, FWorldMapGeologyReport& InOutReport);

    /** Nom francais d'une roche (EWorldMapRock), pour les logs. */
    static const TCHAR* RockName(int32 Rock);
};
