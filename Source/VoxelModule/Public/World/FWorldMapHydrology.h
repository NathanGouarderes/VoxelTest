#pragma once

#include "CoreMinimal.h"
#include "World/FWorldMap.h"

/**
 * Phase 3 de la carte du monde : soulevement et erosion fluviale, ecoulement, bassins versants, rivieres, lacs.
 *
 * References : Cordonnier et al., "Large Scale Terrain Generation from Tectonic Uplift and Fluvial Erosion"
 * (Eurographics 2016) pour le principe ; Braun et Willett (2013) pour le solveur implicite en O(n).
 *
 * Avant tout : une RUGOSITE de quelques metres sur le relief de la phase 2 (sans elle, sur une pente lisse, toutes
 * les cases choisissent la meme direction : longues rivieres droites et paralleles).
 *
 * Un pas d'erosion, sur la grille de relief (terres seulement, la mer est le niveau de base) :
 *   1. INONDATION PRIORITAIRE (priority-flood, Barnes 2014) depuis la mer : chaque case de terre recoit sa
 *      case aval (la premiere voisine atteinte, donc la plus basse), et l'ordre de visite range chaque case
 *      APRES sa case aval. Les cuvettes sont traversees a leur niveau de debordement. Les petites cuvettes
 *      (sous les seuils de lac) sont COMBLEES aussitot, comme par des sediments.
 *   2. SURFACE DRAINEE : on parcourt l'ordre a l'envers, chaque case donne sa surface a sa case aval.
 *   3. EROSION IMPLICITE dans l'ordre (la case aval est deja a jour) :
 *        h' = (h + U dt + F b) / (1 + F),  F = K dt racine(A) / distance,
 *      ou b est le NIVEAU D'EAU de la case aval (son altitude, ou la surface du lac). Une case sous ce niveau
 *      est sous l'eau : pas d'erosion. U : soulevement (part UpliftDuringErosionPct) ; dans les rifts, un
 *      affaissement (part SubsidenceDuringErosionPct) creuse le fond des lacs, qui peut passer sous la mer.
 *   4. LISSAGE DES VERSANTS (diffusion), en parallele sur deux tampons.
 * Puis une derniere inondation donne les directions finales, les debits, les bassins et les lacs.
 *
 * DETERMINISME : etapes 1 a 3 SEQUENTIELLES dans un ordre fixe (file par paquets d'altitude, premier entre
 * premier sorti dans chaque paquet) ; etape 4 parallele mais chaque case ne lit que l'ancien tampon.
 * Hauteurs de travail en mm (int32), au-dessus du niveau de la mer ; aucun flottant.
 */

/** Un lac : relu des champs (LakeId, FlowDir, Height), donc identique apres un calcul ou une lecture du cache. */
struct FWorldMapLake
{
    int32 Id = 0;
    int32 LevelCm = 0;          // surface de l'eau, en cm au-dessus du niveau de la mer
    int32 Cells = 0;            // nombre de cases de relief
    int32 MaxDepthCm = 0;       // profondeur au point le plus bas
    int32 OutletI = -1;         // case du lac par ou l'eau sort (-1 : aucune trouvee)
    int32 OutletJ = -1;
};

/** Une riviere : son embouchure et son cours principal (calcules seulement apres un calcul complet). */
struct FWorldMapRiver
{
    int32 MouthI = 0;           // derniere case de terre avant la mer
    int32 MouthJ = 0;
    int32 SourceI = 0;          // source du cours principal (la plus eloignee en remontant les plus gros affluents)
    int32 SourceJ = 0;
    int64 AreaCells = 0;        // surface drainee a l'embouchure
    int32 LengthM = 0;          // longueur du cours principal
    int32 BasinId = 0;
};

/** Bilan de la phase 3, pour les logs, WorldMap.Info et WorldMap.Rivers. */
struct FWorldMapHydrologyReport
{
    bool bComputed = false;     // faux : carte relue du cache, seules les statistiques de champs sont remplies
    int32 Steps = 0;
    int64 LandCells = 0;
    int64 ErodedVolumeKm3x100 = 0;  // volume enleve (centiemes de km3), apres soulevement
    int32 MaxHeightBeforeM = 0;     // plus haut sommet avant / apres l'erosion
    int32 MaxHeightAfterM = 0;
    int32 NumBasins = 0;            // bassins numerotes (debouchant a la mer)
    int64 RiverCells = 0;           // cases drainant au moins RiverMinAreaKm2
    int32 NumLakes = 0;
    int64 LakeCells = 0;
    int32 FilledCells = 0;          // cases de petites cuvettes comblees
    TArray<FWorldMapLake> Lakes;    // tous les lacs, du plus grand au plus petit
    TArray<FWorldMapRiver> Rivers;  // les plus grandes rivieres (embouchures), de la plus grande a la plus petite
    double FloodMs = 0.0;           // cumul des inondations
    double ErosionMs = 0.0;         // cumul surface drainee + erosion
    double DiffusionMs = 0.0;
    double FinalMs = 0.0;           // derniere passe : directions, debits, bassins, lacs, rivieres
};

struct VOXELMODULE_API FWorldMapHydrology
{
    /**
     * Erode le relief des terres (Height), puis remplit FlowDir, DrainageArea, LakeId et Basin.
     * Lit Uplift (grille macro). Map doit sortir de la phase 2. Faux (OutError) si la carte n'a pas de terre.
     */
    static bool Build(FWorldMap& Map, FWorldMapHydrologyReport& OutReport, FString& OutError);

    /** Lacs et comptages relus des champs : sert apres un calcul ET apres une lecture du cache. */
    static void ComputeFieldStats(const FWorldMap& Map, FWorldMapHydrologyReport& InOutReport);

    /**
     * Suit l'ecoulement depuis la case (I, J) jusqu'a la mer (ou MaxSteps cases). OutPath recoit les cases
     * traversees, (I, J) compris. Renvoie la longueur parcourue en m. Sert a WorldMap.Info, puis aux rivieres (phase 6).
     */
    static int64 TraceDownstream(const FWorldMap& Map, int32 I, int32 J, int32 MaxSteps, TArray<FIntPoint>& OutPath);
};
