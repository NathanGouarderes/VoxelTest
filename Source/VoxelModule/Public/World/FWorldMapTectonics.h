#pragma once

#include "CoreMinimal.h"
#include "World/FWorldMap.h"

/**
 * Phase 2 de la carte du monde : tectonique, contour de l'ile, bathymetrie.
 *
 * Inspire de Cortial et al. (Procedural Tectonic Planets, 2019), ramene a une ile plane et a UN instant :
 * on ne simule pas des millions d'annees de derive, on lit directement ce que produit chaque type de limite
 * de plaques a partir des vitesses relatives :
 *   - convergence continent / continent  -> chaine de collision (type Alpes, Himalaya) ;
 *   - convergence ocean sous continent   -> fosse cote ocean, cordillere et arc volcanique cote continent (Andes) ;
 *   - convergence ocean / ocean          -> fosse, et arc d'iles volcaniques sur la plaque qui passe dessus (Japon) ;
 *   - divergence dans un continent       -> rift : fosse d'effondrement, volcans (Afrique de l'Est) ;
 *   - divergence dans l'ocean            -> dorsale ;
 *   - glissement lateral                 -> faille transformante (San Andreas) ;
 *   - points chauds                      -> volcans isoles et leur chaine d'anciens volcans (Hawaii).
 *
 * Le CONTOUR de l'ile est un masque continental (ellipse deformee + bruit de cote), dont le seuil est choisi
 * pour obtenir exactement la surface visee. Les plaques le traversent : une meme plaque porte de l'ocean
 * et du continent, comme sur Terre. Le relief tectonique ne deplace pas la cote (limites douces : la terre reste
 * au-dessus de +1 m, la mer sous -10 m) ; seuls les volcans peuvent faire emerger une ile en mer.
 *
 * Chaque LIMITE de plaques (paire X < Y) apporte un profil fonction de la distance SIGNEE a cette limite, le meme
 * vu des deux plaques : le relief est continu de part et d'autre, sans marche le long des limites.
 *
 * Tout est en ENTIERS et en metres (WorldMapIntMath.h). Les passes paralleles calculent chaque cellule
 * independamment (fonction pure de sa position) : le resultat ne depend pas de l'ordre des threads.
 * Les passes qui propagent (distance a la cote, volcans) sont sequentielles, dans un ordre fixe.
 */

/** Une plaque : un germe (centre de la cellule de Voronoi) et une vitesse. */
struct FWorldMapPlate
{
    int64 SeedXM = 0;           // position du germe (m), dans l'espace DEFORME des plaques
    int64 SeedYM = 0;
    int32 VelXMmPerYear = 0;    // vitesse (mm/an)
    int32 VelYMmPerYear = 0;
};

/** Un volcan pose sur la carte (relief en cone, volcanisme). */
enum class EWorldMapVolcanoKind : uint8
{
    Arc,            // au-dessus d'une subduction
    Rift,           // dans un rift continental
    Hotspot,        // point chaud actif
    HotspotTrail,   // ancien volcan du meme point chaud, emporte par la plaque
};

struct FWorldMapVolcano
{
    EWorldMapVolcanoKind Kind = EWorldMapVolcanoKind::Arc;
    int64 XM = 0;               // centre (m), coordonnees du monde
    int64 YM = 0;
    int32 HeightM = 0;          // hauteur du cone au-dessus du relief qui le porte
    int32 RadiusM = 0;          // rayon de la base
    int32 Intensity = 255;      // volcanisme au centre (0 .. 255) : un ancien volcan est presque eteint
};

/** Bilan de la phase 2, pour les logs et WorldMap.Plates. */
struct FWorldMapTectonicReport
{
    bool bComputed = false;     // faux : carte relue du cache, seules les statistiques de champs sont remplies
    int32 MaskThreshold = 0;    // seuil du masque continental (valeur du masque, environ des metres)
    int64 LandKm2 = 0;          // surface au-dessus du niveau de la mer, apres relief
    int32 MinElevationM = 0;    // plus grande profondeur (negatif)
    int32 MaxElevationM = 0;    // plus haut sommet
    int32 CrustCells[4] = { 0, 0, 0, 0 };   // echantillons macro par EWorldMapCrust
    int32 FaultCells = 0;       // echantillons macro marques comme faille
    TArray<FWorldMapPlate> Plates;
    TArray<FWorldMapVolcano> Volcanoes;
    double MacroMs = 0.0;       // masque + plaques sur la grille macro
    double VolcanoMs = 0.0;
    double ReliefMaskMs = 0.0;  // masque continental fin sur la grille de relief
    double DistanceMs = 0.0;    // distance a la cote (sequentielle)
    double HeightMs = 0.0;      // altitude
};

struct VOXELMODULE_API FWorldMapTectonics
{
    /** Empreinte de tous les reglages de la tectonique (nom et valeur de chaque propriete, par reflexion). */
    static uint32 ComputeParamsFingerprint(const FWorldMapTectonicParams& Params);

    /** Les plaques : deterministes, fonction de la graine et des reglages seulement (WorldMap.Plates les recalcule). */
    static void MakePlates(const FWorldMapTectonicParams& Params, uint32 Seed, int64 DomainM, TArray<FWorldMapPlate>& OutPlates);

    /**
     * Remplit PlateId, CrustType, Uplift, Faults, Volcanism (grille macro) et Height (grille de relief).
     * Map doit etre allouee (FWorldMap::Allocate) et vierge. Faux (OutError) si les reglages sont impossibles.
     */
    static bool Build(FWorldMap& Map, FWorldMapTectonicReport& OutReport, FString& OutError);

    /** Statistiques lues dans les champs (surface emergee, extremes, croutes, failles) : sert aussi apres une lecture du cache. */
    static void ComputeFieldStats(const FWorldMap& Map, FWorldMapTectonicReport& InOutReport);
};
