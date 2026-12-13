#pragma once

#include "CoreMinimal.h"
#include "FTerrainMapDetail.generated.h"

/**
 * Amplification locale de la carte du monde (mission terrain, phase 6).
 *
 * La carte donne le relief tous les 250 m (chaines, vallees, cotes) ; ces bruits ajoutent ce qu'elle ne peut pas
 * porter : collines, cretes, grain du sol. Leur force suit la carte elle-meme :
 *   - le RELIEF LOCAL (denivele entre deux echantillons voisins de la carte) : plat -> presque rien, montagne -> cretes ;
 *   - les FONDS DE GRANDES VALLEES (surface drainee) sont adoucis : la riviere garde un lit qui descend ;
 *   - la COTE : tout s'eteint pres du niveau de la mer, sinon le bruit dessinerait des ilots et des lagunes que
 *     la carte n'a pas prevus.
 * Puis la colonne de materiaux : sol de la carte, roche alteree, roche en place de la carte (strates pour les
 * roches sedimentaires), filons selon la roche.
 *
 * Longueurs en METRES (comme la carte) ; le generateur les convertit en voxels avec la taille du voxel de la carte.
 * Ces reglages vivent dans FTerrainConfig : chaque job de generation les recoit avec la config, rien a recopier.
 */
USTRUCT()
struct FTerrainMapDetail
{
    GENERATED_BODY()

    // ---- Ondulations : fBm lent, partout sur terre, meme force en plaine et en montagne ----
    // La carte (pas de 250 m) lisse tout ce qui est plus petit qu'environ 1 km : sans ce bruit, une plaine de la
    // carte est vraiment plate a hauteur d'homme. Pentes moyennes ~ 2 pi x amplitude / longueur d'onde (~13 %).
    // 30 m (et non plus 18) : a 18 m, une plaine restait plate a perte de vue a hauteur d'homme.
    UPROPERTY(EditAnywhere, Category = "Relief", meta = (ClampMin = "50"))
    float RollingWavelengthM = 1400.0f;
    UPROPERTY(EditAnywhere, Category = "Relief", meta = (ClampMin = "1", ClampMax = "8"))
    int32 RollingOctaves = 3;
    UPROPERTY(EditAnywhere, Category = "Relief", meta = (ClampMin = "0"))
    float RollingAmplitudeM = 30.0f;

    // ---- Collines : fBm, partout, plus forte en relief accidente ----
    UPROPERTY(EditAnywhere, Category = "Relief", meta = (ClampMin = "10"))
    float HillsWavelengthM = 320.0f;
    UPROPERTY(EditAnywhere, Category = "Relief", meta = (ClampMin = "1", ClampMax = "8"))
    int32 HillsOctaves = 4;
    /** Amplitude en plaine (m). 10 m (et non plus 6) : des buttes qu'on voit, et qui cachent un peu l'horizon. */
    UPROPERTY(EditAnywhere, Category = "Relief", meta = (ClampMin = "0"))
    float HillsFlatAmplitudeM = 10.0f;
    /** Amplitude en relief accidente (m). */
    UPROPERTY(EditAnywhere, Category = "Relief", meta = (ClampMin = "0"))
    float HillsRoughAmplitudeM = 14.0f;

    // ---- Cretes : bruit "ridged", en montagne seulement (force au carre du relief local) ----
    UPROPERTY(EditAnywhere, Category = "Relief", meta = (ClampMin = "10"))
    float RidgeWavelengthM = 220.0f;
    UPROPERTY(EditAnywhere, Category = "Relief", meta = (ClampMin = "1", ClampMax = "8"))
    int32 RidgeOctaves = 4;
    UPROPERTY(EditAnywhere, Category = "Relief", meta = (ClampMin = "0"))
    float RidgeAmplitudeM = 45.0f;

    // ---- Grain fin : partout sur terre ----
    UPROPERTY(EditAnywhere, Category = "Relief", meta = (ClampMin = "1"))
    float FineWavelengthM = 30.0f;
    UPROPERTY(EditAnywhere, Category = "Relief", meta = (ClampMin = "1", ClampMax = "8"))
    int32 FineOctaves = 2;
    UPROPERTY(EditAnywhere, Category = "Relief", meta = (ClampMin = "0"))
    float FineAmplitudeM = 0.6f;

    // ---- Modulation par la carte ----
    /** Denivele entre deux echantillons voisins de la carte (m pour 250 m) a partir duquel le relief compte comme
     *  montagne : 60 m = 24 % de pente moyenne. */
    UPROPERTY(EditAnywhere, Category = "Relief", meta = (ClampMin = "1"))
    float RoughSlopeM = 60.0f;
    /** Le detail s'eteint a moins de cette hauteur (m) au-dessus ou au-dessous du niveau de la mer. */
    UPROPERTY(EditAnywhere, Category = "Relief", meta = (ClampMin = "0"))
    float CoastFadeM = 12.0f;
    /** Surface drainee (km2) au-dela de laquelle un fond de vallee est adouci, et part du detail qu'il garde (%). */
    UPROPERTY(EditAnywhere, Category = "Relief", meta = (ClampMin = "1"))
    float ValleyAreaKm2 = 200.0f;
    UPROPERTY(EditAnywhere, Category = "Relief", meta = (ClampMin = "0", ClampMax = "100"))
    float ValleyKeepPct = 30.0f;

    /**
     * Deformation des coordonnees de LECTURE de la carte (m) et sa longueur d'onde (m). Le reseau de rivieres de la
     * carte suit sa grille (8 directions, pas de 250 m) : sans elle, les fonds de vallee dessinent des marches de 250 m.
     * Un decalage lent de 0,4 case les fait serpenter. Le detail, lui, est calcule au point non deforme.
     */
    UPROPERTY(EditAnywhere, Category = "Relief", meta = (ClampMin = "0"))
    float MapWarpM = 90.0f;
    UPROPERTY(EditAnywhere, Category = "Relief", meta = (ClampMin = "10"))
    float MapWarpWavelengthM = 700.0f;

    // ---- Geologie locale ----
    /** Les limites de roche de la carte (cases de 250 m) sont decalees d'au plus cette distance (m), par un bruit
     *  lent : elles ondulent au lieu de suivre la grille. */
    UPROPERTY(EditAnywhere, Category = "Geologie", meta = (ClampMin = "0"))
    float RockDitherM = 160.0f;
    UPROPERTY(EditAnywhere, Category = "Geologie", meta = (ClampMin = "10"))
    float RockDitherWavelengthM = 140.0f;
    /** Roche alteree sous le sol, en voxels (comme l'ancienne bande « roche alteree »). */
    UPROPERTY(EditAnywhere, Category = "Geologie", meta = (ClampMin = "0"))
    int32 WeatheredVox = 12;
    /** Strates des roches sedimentaires : epaisseur d'un banc (m), ondulation des bancs (m) et sa longueur d'onde (m). */
    UPROPERTY(EditAnywhere, Category = "Geologie", meta = (ClampMin = "0.5"))
    float StrataThicknessM = 4.0f;
    UPROPERTY(EditAnywhere, Category = "Geologie", meta = (ClampMin = "0"))
    float StrataUndulationM = 6.0f;
    UPROPERTY(EditAnywhere, Category = "Geologie", meta = (ClampMin = "10"))
    float StrataWavelengthM = 900.0f;

    /** Decalage des graines de ces bruits par rapport a MasterSeed. */
    UPROPERTY(EditAnywhere, Category = "Relief")
    int32 SeedOffset = 9000;

    // ---- Materiaux : indices de ta UVoxelMaterialLibrary ----
    // Le jeu n'a pas encore de materiau pour le schiste, le gres ni l'argilite : ils prennent des materiaux voisins.
    // Cree les entrees dans la bibliotheque puis change ces indices dans l'editeur (ChunckManager > TerrainMapDetail).
    UPROPERTY(EditAnywhere, Category = "Materiaux") uint8 GrassMaterial = 1;
    UPROPERTY(EditAnywhere, Category = "Materiaux") uint8 SandMaterial = 2;
    UPROPERTY(EditAnywhere, Category = "Materiaux") uint8 DirtMaterial = 3;
    UPROPERTY(EditAnywhere, Category = "Materiaux") uint8 WeatheredMaterial = 4;
    UPROPERTY(EditAnywhere, Category = "Materiaux") uint8 BasaltMaterial = 5;
    UPROPERTY(EditAnywhere, Category = "Materiaux") uint8 GneissMaterial = 6;
    UPROPERTY(EditAnywhere, Category = "Materiaux") uint8 GraniteMaterial = 7;
    UPROPERTY(EditAnywhere, Category = "Materiaux") uint8 AndesiteMaterial = 8;
    UPROPERTY(EditAnywhere, Category = "Materiaux") uint8 LimestoneMaterial = 9;
    UPROPERTY(EditAnywhere, Category = "Materiaux") uint8 SchistMaterial = 6;      // provisoire : gneiss
    UPROPERTY(EditAnywhere, Category = "Materiaux") uint8 SandstoneMaterial = 4;   // provisoire : roche alteree
    UPROPERTY(EditAnywhere, Category = "Materiaux") uint8 ShaleMaterial = 4;       // provisoire : roche alteree
};
