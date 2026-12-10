#pragma once

#include "CoreMinimal.h"
#include "FTerrainGenerator.h"
#include "FTerrainZones.h"
#include "FRiverGenerator.generated.h"   // DOIT rester le dernier include (UnrealHeaderTool)

/**
 * Rivieres de la generation du monde (cours : claude/Tuto_Rivieres.md).
 *
 * Principe : tout se calcule depuis FTerrainGenerator::ComputeNaturalHeight (jamais les chunks),
 * dans un ordre fixe. Le serveur et chaque client obtiennent les memes rivieres sans rien
 * envoyer sur le reseau. Les zones produites ont des Id NEGATIFS (le journal utilise les positifs).
 *
 * Unites : positions et altitudes en voxels LOD0 (comme les zones), debits en m3/s, largeurs en m.
 */

/** Parametres, reglables dans le panneau Details de l'AChunckManager. */
USTRUCT()
struct FRiverParams
{
    GENERATED_BODY()

    /** Distance entre deux noeuds, en voxels (200 = 20 m). */
    UPROPERTY(EditAnywhere, Category = "Rivieres", meta = (ClampMin = "10"))
    int32 StepVoxels = 200;

    /** Garde-fou de la boucle de trace (5000 pas de 20 m = 100 km). */
    UPROPERTY(EditAnywhere, Category = "Rivieres", meta = (ClampMin = "1"))
    int32 MaxSteps = 5000;

    /** Profondeur du lit pendant le trace, en voxels (30 = 3 m). La phase 7 la remplace. */
    UPROPERTY(EditAnywhere, Category = "Rivieres", meta = (ClampMin = "0.0"))
    float BedDepth = 30.0f;

    /** Pente des berges (voxels de hauteur par voxel horizontal). DOIT etre > 0 (sinon zone refusee). */
    UPROPERTY(EditAnywhere, Category = "Rivieres", meta = (ClampMin = "0.01"))
    float BankSlope = 0.5f;

    /** Points par troncon de zone (64 x 20 m = 1,28 km). Deux troncons voisins partagent un point. */
    UPROPERTY(EditAnywhere, Category = "Rivieres", meta = (ClampMin = "2"))
    int32 MaxPointsPerZone = 64;

    /** Taille d'une cellule de source, en voxels (50000 = 5 km). Au plus une source par cellule. */
    UPROPERTY(EditAnywhere, Category = "Rivieres|Sources", meta = (ClampMin = "100"))
    int32 SourceCellSize = 50000;

    /** Chance qu'une cellule porte une source. */
    UPROPERTY(EditAnywhere, Category = "Rivieres|Sources", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float SourceProbability = 0.3f;

    /** Altitude minimale d'une source, en voxels. A regler avec Voxel.River.Survey. */
    UPROPERTY(EditAnywhere, Category = "Rivieres|Sources")
    float SourceMinHeight = 600.0f;

    /** Une riviere plus courte est jetee. */
    UPROPERTY(EditAnywhere, Category = "Rivieres|Sources", meta = (ClampMin = "2"))
    int32 MinPoints = 10;

    /** Demi-cote de la region generee, en voxels (200000 = 20 km). La MEME pour toutes les machines. */
    UPROPERTY(EditAnywhere, Category = "Rivieres|Sources", meta = (ClampMin = "1000"))
    int32 RegionHalfExtent = 200000;

    /** Ajoute a MasterSeed. Different de la graine des arbres, sinon sources et arbres se correlent. */
    UPROPERTY(EditAnywhere, Category = "Rivieres|Sources")
    int32 SeedOffset = 3000;

    /** Pas CONSECUTIFS autorises en mode cuvette (200 = 4 km). */
    UPROPERTY(EditAnywhere, Category = "Rivieres|Cuvettes", meta = (ClampMin = "0"))
    int32 MaxPitSteps = 200;

    /** Profondeur de canyon maximale, en voxels (400 = 40 m). Au-dela, la riviere s'arrete. */
    UPROPERTY(EditAnywhere, Category = "Rivieres|Cuvettes", meta = (ClampMin = "0.0"))
    float MaxCut = 400.0f;

    /** Garder les rivieres qui n'atteignent pas la mer (indispensable tant que le monde n'a pas de forme d'ile). */
    UPROPERTY(EditAnywhere, Category = "Rivieres|Cuvettes")
    bool bAcceptUnfinished = true;

    /** En cuvette : partir vers le bord d'ile le plus proche (sinon : continuer tout droit). */
    UPROPERTY(EditAnywhere, Category = "Rivieres|Cuvettes")
    bool bUseIslandBounds = false;

    /** Bornes de l'ile, en voxels. */
    UPROPERTY(EditAnywhere, Category = "Rivieres|Cuvettes")
    FVector2D IslandMin = FVector2D::ZeroVector;

    UPROPERTY(EditAnywhere, Category = "Rivieres|Cuvettes")
    FVector2D IslandMax = FVector2D::ZeroVector;

    /** Debit d'une source, en m3/s. */
    UPROPERTY(EditAnywhere, Category = "Rivieres|Hydraulique", meta = (ClampMin = "0.0"))
    float SourceFlowM3s = 0.05f;

    /** Lame d'eau ecoulee par an, en mm (300 mm/an ~ 10 L/s/km2). */
    UPROPERTY(EditAnywhere, Category = "Rivieres|Hydraulique", meta = (ClampMin = "0.0"))
    float RunoffMmPerYear = 300.0f;

    /** Largeur de terrain drainee par le cours (les deux rives), en m. */
    UPROPERTY(EditAnywhere, Category = "Rivieres|Hydraulique", meta = (ClampMin = "0.0"))
    float CatchmentBandM = 5000.0f;

    /** Largeur = WidthCoeff * Q^WidthExponent (Leopold & Maddock). */
    UPROPERTY(EditAnywhere, Category = "Rivieres|Hydraulique", meta = (ClampMin = "0.0"))
    float WidthCoeff = 3.0f;

    UPROPERTY(EditAnywhere, Category = "Rivieres|Hydraulique", meta = (ClampMin = "0.0"))
    float WidthExponent = 0.5f;

    /** Profondeur d'eau = DepthCoeff * Q^DepthExponent. */
    UPROPERTY(EditAnywhere, Category = "Rivieres|Hydraulique", meta = (ClampMin = "0.0"))
    float DepthCoeff = 0.5f;

    UPROPERTY(EditAnywhere, Category = "Rivieres|Hydraulique", meta = (ClampMin = "0.0"))
    float DepthExponent = 0.4f;

    /** Hauteur de berge au-dessus de l'eau, en m. */
    UPROPERTY(EditAnywhere, Category = "Rivieres|Hydraulique", meta = (ClampMin = "0.0"))
    float FreeboardM = 1.0f;

    /** Largeur minimale du lit, en m. */
    UPROPERTY(EditAnywhere, Category = "Rivieres|Hydraulique", meta = (ClampMin = "0.5"))
    float MinWidthM = 2.0f;

    /** Phase 9 : remplir les cuvettes (Priority-Flood) avant de tracer. false = comportement v1 exact. */
    UPROPERTY(EditAnywhere, Category = "Rivieres|Lacs")
    bool bUsePriorityFlood = true;

    /** Profondeur a partir de laquelle une cellule remplie compte comme lac, en voxels (10 = 1 m). Stats seulement. */
    UPROPERTY(EditAnywhere, Category = "Rivieres|Lacs", meta = (ClampMin = "0.0"))
    float MinLakeDepth = 10.0f;

    /**
     * Profondeur maximale de percee d'un seuil, en voxels (200 = 20 m). Une cuvette moins profonde est
     * videe : la riviere suit le fond et entaille le seuil. Une cuvette plus profonde garde un lac dont le
     * niveau baisse de cette valeur. 0 = remplissage pur (aucune entaille) ; tres grand = canyons de la v1.
     */
    UPROPERTY(EditAnywhere, Category = "Rivieres|Lacs", meta = (ClampMin = "0.0"))
    float MaxBreachDepth = 200.0f;
};

/** Pourquoi un trace s'est arrete. Count DOIT rester le dernier (taille des tableaux de stats). */
enum class ERiverEnd : uint8
{
    None,
    Sea,
    Confluence,
    IslandEdge,
    Loop,
    MaxSteps,
    PitLimit,
    CutLimit,
    SourceInPit,
    RegionEdge,     // phase 9 : sortie par le bord de la grille Priority-Flood (fin valide)
    Count
};

/** Nom lisible d'une raison de fin, pour les logs. */
VOXELMODULE_API const TCHAR* RiverEndName(ERiverEnd E);

/**
 * Un trace. INVARIANT : Nodes, Points, NaturalHeights, SurfaceHeights et PitFlags ont toujours
 * la meme longueur. Les tableaux hydrauliques (InflowM3s, FlowM3s, WidthM, WaterDepthM) sont
 * vides avant ComputeHydraulics, puis de la meme longueur.
 */
struct FRiverTrace
{
    TArray<FIntPoint>         Nodes;           // noeuds visites, dans l'ordre
    TArray<FTerrainZonePoint> Points;          // X, Y en voxels ; Z = FOND du lit
    TArray<float>             NaturalHeights;  // altitude naturelle sous chaque point (voxels)
    TArray<float>             SurfaceHeights;  // surface remplie (= naturelle hors des lacs), reference du lit (voxels)
    TArray<uint8>             PitFlags;        // 1 = pas fait en mode cuvette (v1) ou en traversee de lac/plat (v2)

    int32     PitSteps = 0;
    float     MaxCut = 0.0f;                    // naturel - fond, maximum (voxels)
    ERiverEnd EndReason = ERiverEnd::None;

    int32 JoinRiver = INDEX_NONE;              // confluence : riviere rejointe
    int32 JoinPointIndex = INDEX_NONE;         // ... et point rejoint dans cette riviere

    TArray<float> InflowM3s;                   // apports des affluents, par point
    TArray<float> FlowM3s;                     // debit, par point
    TArray<float> WidthM;                      // largeur du lit, par point
    TArray<float> WaterDepthM;                 // profondeur d'eau, par point
};

/** Resultat de la derniere construction de la grille Priority-Flood (phase 9). */
struct FRiverFloodStats
{
    int32  Width = 0;          // noeuds
    int32  Height = 0;         // noeuds
    int32  Processed = 0;      // cellules sorties des files : DOIT valoir Width * Height
    int32  LakeCells = 0;      // cellules remplies de plus de MinLakeDepth
    float  MaxDepthM = 0.0f;   // lac le plus profond, en m
    double HeightsMs = 0.0;    // temps du calcul des altitudes
    double FloodMs = 0.0;      // temps de l'inondation
};

/**
 * Generateur de rivieres. Objet pur, un seul thread a la fois (cache mutable).
 * La reference Gen doit vivre plus longtemps que cet objet : cree-le en variable locale.
 */
class VOXELMODULE_API FRiverGenerator
{
public:
    FRiverGenerator(const FTerrainGenerator& InGen, const FRiverParams& InParams, int32 InVoxelSize);

    // ---- Phase 1 (a ecrire) ----------------------------------------------------------------
    float HeightAt(FIntPoint Node) const;
    // bFilled = true : pente sur la surface remplie (phase 9). La valeur par defaut garde les appels existants.
    float SlopeTo(FIntPoint From, float HFrom, int32 DirIndex, float& OutHTo, bool bFilled = false) const;
    bool  FindSteepestDescent(FIntPoint Cur, float HCur, int32& OutDir, float& OutSlope, float& OutHNext, bool bFilled = false) const;

    /** Surface remplie (phase 9). Sans grille, ou hors grille : l'altitude naturelle. */
    float FilledAt(FIntPoint Node) const;

    // ---- Phases 2, 3, 6 (a ecrire) ---------------------------------------------------------
    bool  TraceEcoulement(FIntPoint Source, const TArray<FRiverTrace>& Accepted, FRiverTrace& Out) const;
    int32 DirectionToCoast(FIntPoint Cur, int32 PrevDir) const;

    // ---- Phase 5 (a ecrire) ----------------------------------------------------------------
    void MakeZones(const FRiverTrace& T, int32& InOutNextId, TArray<FTerrainZone>& OutZones) const;

    // ---- Phase 6 (a ecrire) ----------------------------------------------------------------
    void FindSources(FIntPoint CellMin, FIntPoint CellMax, TArray<FIntPoint>& OutNodes, TArray<float>& OutHeights) const;
    void GenerateAll(TArray<FRiverTrace>& OutRivers, TArray<FTerrainZone>& OutZones);

    // ---- Phase 7 (a ecrire) ----------------------------------------------------------------
    void ComputeHydraulics(TArray<FRiverTrace>& Rivers) const;

    // ---- Outils (fournis) ------------------------------------------------------------------
    /** Somme de controle d'entiers : identique sur deux machines si et seulement si les traces le sont. */
    static uint32 Checksum(const TArray<FRiverTrace>& Rivers);

    /** Noeud qui contient une position monde (cm). FloorToInt32 : correct pour les negatifs. */
    FIntPoint NodeFromWorldCm(const FVector& WorldCm, int32 InVoxelSize) const;

    const FRiverParams& GetParams() const { return P; }
    double GetVoxPerM() const { return VoxPerM; }
    float  GetSeaLevel() const { return SeaLevel; }

    /** Statistiques du cache d'altitudes (phase 8). Restent a 0 tant que le cache n'est pas ecrit. */
    void GetCacheStats(int64& OutHits, int64& OutMisses) const { OutHits = CacheHits; OutMisses = CacheMisses; }

    /** Statistiques de la derniere grille Priority-Flood (phase 9). Restent a 0 si bUsePriorityFlood = false. */
    const FRiverFloodStats& GetFloodStats() const { return FloodStats; }

    /** Sens trigonometrique depuis l'est. Indice impair = diagonale. L'ORDRE NE DOIT JAMAIS CHANGER. */
    static const FIntPoint Dirs[8];
    static const bool bDiagonal[8];

private:
    const FTerrainGenerator& Gen;
    FRiverParams P;
    double VoxPerM = 10.0;
    float  SeaLevel = 0.0f;
    uint32 Seed = 0;

    TMap<FIntPoint, int32> Occupied;             // noeud -> indice de la riviere acceptee (phase 6)

    mutable TMap<FIntPoint, float> HeightCache;  // phase 8
    mutable int64 CacheHits = 0;
    mutable int64 CacheMisses = 0;

    // ---- Phase 9 : grille Priority-Flood --------------------------------------------------
    /** Altitude de reference du lit : le naturel, sauf dans un lac plus profond que MaxBreachDepth. */
    float BedReference(float NaturalH, float SurfaceH) const { return FMath::Max(NaturalH, SurfaceH - P.MaxBreachDepth); }

    /** Remplit toutes les cuvettes de [NodeMin, NodeMax] (bornes INCLUSES, en noeuds). */
    void BuildFloodGrid(FIntPoint NodeMin, FIntPoint NodeMax);
    /** Libere la grille (40 Mo pour +-20 km). */
    void ReleaseFloodGrid();

    int32 GridIndex(FIntPoint Node) const;       // INDEX_NONE hors grille
    bool  IsGridBorder(FIntPoint Node) const;    // a n'appeler que si bHasGrid

    static constexpr uint8 FloodUnvisited = 0xFF; // cellule pas encore atteinte
    static constexpr uint8 FloodSeed = 0xFE;      // graine (bord ou mer) : pas de direction

    bool          bHasGrid = false;
    FIntPoint     GridMin = FIntPoint(0, 0);     // noeud de l'index 0
    int32         GridW = 0;
    int32         GridH = 0;
    TArray<float> GridNatural;                   // altitude naturelle (voxels)
    TArray<float> GridFilled;                    // surface remplie (voxels)
    TArray<uint8> GridFloodDir;                  // index de Dirs vers la cellule qui a inonde celle-ci
    FRiverFloodStats FloodStats;
};
