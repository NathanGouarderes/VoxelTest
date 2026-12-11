#pragma once

#include "CoreMinimal.h"
#include "World/FWorldMap.h"

/**
 * Export d'un champ de la carte en image PNG, pour VOIR ce que chaque phase produit.
 * Orientation : un pixel par echantillon ; colonne = X croissant (de gauche a droite),
 * ligne = Y croissant (de haut en bas). Le pixel (0, 0) est le coin (Xmin, Ymin) du domaine.
 * N'importe quel thread, A CONDITION d'avoir appele PreloadOnGameThread avant : charger un module
 * n'est permis que sur le game thread, l'utiliser ensuite l'est partout.
 */
struct VOXELMODULE_API FWorldMapExport
{
    /** Charge le module ImageWrapper. GAME THREAD, une fois avant tout export. */
    static void PreloadOnGameThread();

    /** Saved/World/Export/<graine>_<version>/ */
    static FString GetExportDir(const FWorldMap& Map);

    /** Ecrit le champ F dans Path. OutInfo : taille, minimum et maximum (en unites du champ), duree. */
    static bool ExportFieldPng(const FWorldMap& Map, EWorldMapField F, const FString& Path, FString& OutInfo);
};
