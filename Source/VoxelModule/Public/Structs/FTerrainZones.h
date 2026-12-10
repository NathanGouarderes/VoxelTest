#pragma once

#include "CoreMinimal.h"

/**
 * Zones d'influence du terrain : ce qui modifie le relief NATUREL avant toute generation.
 *
 *   Plateau  : un disque aplani a une altitude cible (site de ville, de fort, de ferme).
 *   Chemin   : une polyligne dont la surface suit un profil d'altitude (route : deblai ET remblai).
 *   Lit      : une polyligne creusee (riviere sans eau) : fond plat, berges en pente. Ne fait que CREUSER.
 *
 * Pourquoi dans le generateur et pas en pinceaux :
 *   - une ville de 50 km2 en pinceaux = des millions d'operations a stocker, indexer, repliquer ;
 *   - une zone = quelques nombres, et TOUT ce qui lit ComputeHeight la voit pareil : chunks LOD0, anneaux
 *     de la clipmap, bornes de colonnes, sol analytique des PNJ, client et serveur.
 *
 * Regles :
 *   - un FTerrainZoneSet est IMMUABLE et partage (TSharedPtr) : on ne le modifie jamais, on en construit
 *     un nouveau (copie sur ecriture), comme l'index des pinceaux ;
 *   - application dans un ordre FIXE (Priority, puis Id) : meme resultat partout ;
 *   - CONTINUITE : chaque zone se raccorde au terrain naturel par une transition lisse (Falloff),
 *     sinon on cree des falaises d'un voxel aux bords.
 *
 * Unites : voxels LOD0 (comme ComputeHeight). Les coordonnees sont celles du monde (avant le warp).
 */

enum class ETerrainZoneType : uint8
{
    Plateau = 0,
    Path = 1,
    RiverBed = 2,
};

/** Point d'une polyligne : position et altitude (surface du chemin, ou FOND du lit). */
struct FTerrainZonePoint
{
    double X = 0.0;
    double Y = 0.0;
    float  Z = 0.0f;

    FTerrainZonePoint() = default;
    FTerrainZonePoint(double InX, double InY, float InZ) : X(InX), Y(InY), Z(InZ) {}
};

struct VOXELMODULE_API FTerrainZone
{
    ETerrainZoneType Type = ETerrainZoneType::Plateau;
    int32 Id = 0;                 // unique et stable (suppression, replication)
    int32 Priority = 0;           // plus petit = applique d'abord ; les lits passent en dernier (ils coupent tout)

    // Plateau : disque de centre (CenterX, CenterY), de rayon Radius, a l'altitude TargetZ.
    double CenterX = 0.0;
    double CenterY = 0.0;
    float  Radius = 0.0f;
    float  TargetZ = 0.0f;

    // Chemin / lit : polyligne (au moins 2 points).
    TArray<FTerrainZonePoint> Points;
    float HalfWidth = 0.0f;       // chemin : demi-largeur de la chaussee ; lit : demi-largeur du fond

    // Tous : largeur de la transition vers le terrain naturel (talus, raccord), en voxels.
    float Falloff = 100.0f;

    // Lit : pente des berges (voxels de hauteur par voxel horizontal). 1 = 45 degres.
    float BankSlope = 0.5f;

    // Materiau de surface impose dans le coeur de la zone (0 = celui du terrain). Ex. : chemin de terre.
    uint8 SurfaceMaterial = 0;

    /** Rayon d'influence au-dela du coeur (disque ou demi-largeur) : aucune modification au-dela. */
    double InfluenceRadius() const;

    /** Boite XY englobant toute l'influence. */
    void GetInfluenceBounds(double& MinX, double& MinY, double& MaxX, double& MaxY) const;

    /** Altitude maximale que la zone peut IMPOSER (lit : aucune, il ne fait que creuser). */
    bool GetMaxImposedZ(float& OutZ) const;
};

/** Rectangle XY en voxels (bornes incluses) : zone modifiee, a regenerer. */
struct FTerrainZoneRect
{
    double MinX = 0.0, MinY = 0.0, MaxX = 0.0, MaxY = 0.0;

    FTerrainZoneRect() = default;
    FTerrainZoneRect(double InMinX, double InMinY, double InMaxX, double InMaxY)
        : MinX(InMinX), MinY(InMinY), MaxX(InMaxX), MaxY(InMaxY) {}

    bool Intersects(double OMinX, double OMinY, double OMaxX, double OMaxY) const
    {
        return OMaxX >= MinX && OMinX <= MaxX && OMaxY >= MinY && OMinY <= MaxY;
    }
};

/** Deux zones identiques au bit pres (tous les champs) ? */
VOXELMODULE_API bool TerrainZonesEqual(const FTerrainZone& A, const FTerrainZone& B);

/** Rectangles d'influence des zones AJOUTEES, RETIREES ou MODIFIEES entre deux listes (appariees par Id).
 *  C'est la que le terrain change : chunks, colonnes et anneaux a regenerer. */
VOXELMODULE_API void ComputeChangedZoneRects(const TArray<FTerrainZone>& Old, const TArray<FTerrainZone>& New,
    TArray<FTerrainZoneRect>& OutRects);

/** Ce que les zones disent d'une colonne. */
struct FTerrainZoneSample
{
    float Height = 0.0f;          // altitude finale (voxels)
    uint8 SurfaceMaterial = 0;    // 0 = materiau du terrain
};

class VOXELMODULE_API FTerrainZoneSet
{
public:
    /** Construit un ensemble IMMUABLE (trie, indexe). Les zones invalides sont ignorees et comptees. */
    static TSharedPtr<const FTerrainZoneSet, ESPMode::ThreadSafe> Build(TArray<FTerrainZone> InZones, int32* OutRejected = nullptr);

    /** Altitude apres zones, a partir de l'altitude naturelle. Une recherche dans la grille par appel. */
    float ApplyHeight(double X, double Y, float NaturalHeight) const;

    /** Altitude ET materiau de surface (le worker en a besoin une fois par colonne). */
    FTerrainZoneSample Evaluate(double X, double Y, float NaturalHeight) const;

    /** Borne haute des altitudes IMPOSEES (plateaux, chemins). -inf s'il n'y en a pas. */
    float GetMaxImposedZ() const { return MaxImposedZ; }

    /** Une zone touche-t-elle la boite XY [Min, Max] (influence comprise) ? Sert a invalider les caches. */
    bool AnyInRect(double MinX, double MinY, double MaxX, double MaxY) const;

    const TArray<FTerrainZone>& GetZones() const { return Zones; }
    int32 Num() const { return Zones.Num(); }

    /** Cote d'une cellule de la grille, en voxels. */
    static constexpr int32 CellSize = 512;

private:
    struct FEntry
    {
        int32 Zone = 0;       // indice dans Zones (deja trie)
        int32 Segment = -1;   // polyligne : indice du segment ; plateau : -1
    };

    TArray<FTerrainZone> Zones;                 // triees par (Priority, Id)
    TMap<FIntPoint, TArray<FEntry>> Grid;       // cellule -> entrees, dans l'ordre d'application
    float MaxImposedZ = -TNumericLimits<float>::Max();
};
