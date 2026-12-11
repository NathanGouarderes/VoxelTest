#pragma once

#include "CoreMinimal.h"
#include "FWorldMap.generated.h"   // DOIT rester le dernier include (UnrealHeaderTool)

/**
 * Carte du monde (mission terrain) : la SOURCE DE VERITE grossiere du monde, calculee une fois a la creation.
 *
 * Meme architecture que les villes :
 *   - construite une fois (sur un worker), puis PUBLIEE dans un TSharedPtr<const FWorldMap> ;
 *   - une fois publiee, plus personne ne la modifie : les workers la lisent sans verrou ;
 *   - identique au bit pres sur le serveur et chaque client (somme de controle comparee au demarrage).
 *
 * Deux grilles carrees, centrees sur l'origine du monde :
 *   - MACRO  (1 km par defaut)   : tectonique, climat, pays ;
 *   - RELIEF (250 m par defaut)  : altitude, ecoulement, lacs, roche, reliefs speciaux.
 * Un echantillon est pose sur un COIN de cellule : l'echantillon (i, j) est au point
 * (Origine + i * Pas, Origine + j * Pas), en voxels. Entre quatre echantillons, on interpole.
 *
 * Stockage : un tableau d'octets par champ (structure de tableaux). Lire un seul champ ne charge
 * que ce champ dans le cache du processeur, et la serialisation est une simple copie memoire.
 *
 * Phase 1 : le conteneur, son cache disque et sa somme. Le relief est une COPIE PROVISOIRE du generateur
 * actuel (FWorldMapBuilder) ; tous les autres champs sont a leur valeur par defaut. Le terrain ne lit pas encore la carte.
 */

/**
 * Version de l'ALGORITHME qui remplit la carte. A incrementer a chaque changement qui modifie ne serait-ce
 * qu'un octet de la carte produite : le nom du fichier de cache et la somme de controle en dependent.
 *   1 = phase 1 : relief provisoire copie de FTerrainGenerator::ComputeNaturalHeight, autres champs vides.
 */
constexpr uint32 WorldMapGeneratorVersion = 1;

/** Hauteur stockee : 1 unite = 25 cm. Un int16 couvre donc -8,19 km a +8,19 km. */
constexpr int32 WorldMapHeightUnitCm = 25;

/** Reglages de la carte, editables dans le panneau Details de l'AChunckManager. */
USTRUCT()
struct VOXELMODULE_API FWorldMapParams
{
    GENERATED_BODY()

    /** Faux : aucune carte (ni calcul, ni memoire, ni somme). */
    UPROPERTY(EditAnywhere, Category = "Carte du monde")
    bool bEnabled = true;

    /** Cote du domaine carre (terre ET mer), en km. Centre sur l'origine du monde. */
    UPROPERTY(EditAnywhere, Category = "Carte du monde", meta = (ClampMin = "8", ClampMax = "2000"))
    int32 DomainSizeKm = 800;

    /** Pas de la grille macro (tectonique, climat, pays), en m. Doit diviser DomainSizeKm * 1000. */
    UPROPERTY(EditAnywhere, Category = "Carte du monde", meta = (ClampMin = "250"))
    int32 MacroCellM = 1000;

    /** Pas de la grille de relief, en m. Doit diviser DomainSizeKm * 1000, et (en cm) la taille d'un voxel doit le diviser. */
    UPROPERTY(EditAnywhere, Category = "Carte du monde", meta = (ClampMin = "50"))
    int32 ReliefCellM = 250;

    /** Vrai : relit Saved/World/<graine>_<version>.vxmap s'il correspond, et l'ecrit apres un calcul. */
    UPROPERTY(EditAnywhere, Category = "Carte du monde")
    bool bUseDiskCache = true;
};

/** Les deux grilles. */
enum class EWorldMapGrid : uint8
{
    Macro,
    Relief,
};

/**
 * Les champs. L'ORDRE EST CELUI DU FICHIER ET DE LA SOMME : on n'ajoute qu'A LA FIN (avant Count),
 * on ne renumerote ni ne supprime jamais (un champ abandonne garde sa place). Tout ajout = WorldMapGeneratorVersion + 1.
 */
enum class EWorldMapField : uint8
{
    // ---- Grille macro ----
    PlateId,         // uint8  : numero de plaque (phase 2)
    CrustType,       // uint8  : 0 ocean, 1 continent, 2 arc volcanique... (phase 2)
    Uplift,          // int16  : soulevement, en 0,01 mm/an (phase 2)
    Faults,          // uint8  : drapeaux de failles et de rifts (phase 2)
    Volcanism,       // uint8  : intensite volcanique 0..255 (phase 2)
    Temperature,     // int16  : temperature moyenne annuelle au niveau du sol, en 0,01 degre C (phase 4)
    Precipitation,   // uint16 : precipitations, en mm/an (phase 4)
    WindDir,         // uint8  : direction du vent dominant, 256 = un tour (phase 4)
    WindSpeed,       // uint8  : vitesse du vent dominant, en 0,25 m/s (phase 4)
    Glaciation,      // uint8  : intensite de l'ancienne glaciation 0..255 (phase 4)
    Country,         // uint8  : pays, 0 = aucun (mer) (phase 9)
    ClimateZone,     // uint8  : zone climatique (phase 4)
    // ---- Grille de relief ----
    Height,          // int16  : altitude du sol, en unites de 25 cm (WorldMapHeightUnitCm)
    FlowDir,         // uint8  : direction d'ecoulement D8 (0..7), 255 = aucune / mer (phase 3)
    Discharge,       // uint8  : debit, code logarithmique (phase 3)
    LakeId,          // uint16 : lac, 0 = aucun (phase 3)
    Rock,            // uint8  : type de roche (phase 5)
    SoilDepth,       // uint8  : epaisseur de sol et d'alterite, en 10 cm (phase 5)
    SpecialRelief,   // uint8  : drapeaux karst, canyon, delta, fjord, falaise (phase 7)
    Count
};

/** Comment afficher un champ (export PNG). N'influence ni le fichier ni la somme. */
enum class EWorldMapFieldKind : uint8
{
    Scalar,      // degrade de gris entre le minimum et le maximum
    Category,    // une couleur par valeur (0 = noir)
    Angle,       // teinte : la valeur fait le tour du cercle des couleurs
    Altitude,    // teintes hypsometriques (bleus sous la mer, verts, bruns, blancs)
};

/** Description fixe d'un champ. */
struct FWorldMapFieldInfo
{
    const TCHAR* Name = TEXT("");
    EWorldMapGrid Grid = EWorldMapGrid::Macro;
    uint8 Bytes = 1;             // octets par cellule : 1 ou 2
    bool bSigned = false;
    uint8 DefaultByte = 0;       // octet de remplissage a l'allocation (FlowDir : 0xFF = aucune direction)
    EWorldMapFieldKind Kind = EWorldMapFieldKind::Scalar;
};

/** Description du champ F (tableau constant, voir FWorldMap.cpp). */
VOXELMODULE_API const FWorldMapFieldInfo& GetWorldMapFieldInfo(EWorldMapField F);

/** Champ dont le nom (insensible a la casse) est Name. Faux si aucun. */
VOXELMODULE_API bool FindWorldMapField(const FString& Name, EWorldMapField& OutField);

/** Tout ce qu'une colonne peut demander a la carte, en un appel. */
struct FWorldMapColumn
{
    int32 HeightVox256 = 0;     // altitude interpolee, en 1/256 de voxel
    int16 Temperature = 0;      // plus proche echantillon macro
    uint16 Precipitation = 0;
    uint8 ClimateZone = 0;
    uint8 Country = 0;
    uint8 Rock = 0;             // plus proche echantillon de relief
    uint8 SoilDepth = 0;
    uint8 SpecialRelief = 0;
    uint16 LakeId = 0;
};

class VOXELMODULE_API FWorldMap
{
public:
    /**
     * Prepare une carte vide : verifie les reglages, alloue chaque champ et le remplit de sa valeur par defaut.
     * Faux (OutError rempli) si les pas ne divisent pas le domaine ou si un pas n'est pas un nombre entier de voxels.
     */
    bool Allocate(const FWorldMapParams& InParams, int32 InSeed, int32 InVoxelSizeCm, int32 InSeaLevelVox, FString& OutError);

    bool IsAllocated() const { return Fields[0].Num() > 0; }

    // ---- Identite (entre dans la somme et dans l'en-tete du cache) ----
    const FWorldMapParams& GetParams() const { return Params; }
    int32 GetSeed() const { return Seed; }
    int32 GetVoxelSizeCm() const { return VoxelSizeCm; }
    int32 GetSeaLevelVox() const { return SeaLevelVox; }
    uint32 GetInputFingerprint() const { return InputFingerprint; }
    void SetInputFingerprint(uint32 InFingerprint) { InputFingerprint = InFingerprint; }

    // ---- Geometrie ----
    /** Nombre d'echantillons par cote de la grille G. */
    int32 GetSize(EWorldMapGrid G) const { return G == EWorldMapGrid::Macro ? MacroSize : ReliefSize; }
    /** Pas de la grille G, en voxels. */
    int64 GetCellVox(EWorldMapGrid G) const { return G == EWorldMapGrid::Macro ? MacroCellVox : ReliefCellVox; }
    /** Position (X et Y) de l'echantillon 0, en voxels : le coin sud-ouest du domaine. */
    int64 GetOriginVox() const { return OriginVox; }

    // ---- Champs bruts ----
    const uint8* GetFieldData(EWorldMapField F) const { return Fields[(int32)F].GetData(); }
    uint8* GetMutableFieldData(EWorldMapField F) { return Fields[(int32)F].GetData(); }
    int64 GetFieldBytes(EWorldMapField F) const { return Fields[(int32)F].Num(); }
    /** Valeur de l'echantillon (CX, CY) du champ F, convertie en int32 (signe respecte). Bornes NON verifiees. */
    int32 GetValue(EWorldMapField F, int32 CX, int32 CY) const;
    /** Memoire occupee par les champs, en octets. */
    int64 GetAllocatedBytes() const;

    // ---- Lecture (thread-safe une fois publiee : tout est const) ----
    /** Altitude interpolee (bilineaire, entiers seulement) au point (X, Y) en voxels, en 1/256 de voxel. Hors domaine : bord. */
    int32 SampleHeightVox256(int64 X, int64 Y) const;
    /** Tous les champs utiles a une colonne : altitude interpolee, le reste au plus proche echantillon. */
    FWorldMapColumn SampleColumn(int64 X, int64 Y) const;

    // ---- Somme ----
    /** CRC32 de l'identite puis de chaque champ, dans l'ordre d'EWorldMapField. Meme carte = meme somme, partout. */
    uint32 ComputeChecksum() const;

private:
    /** Indice de l'echantillon le plus proche de la coordonnee V (voxels) sur la grille G, borne au domaine. */
    int32 NearestIndex(EWorldMapGrid G, int64 V) const;

    FWorldMapParams Params;
    int32 Seed = 0;
    int32 VoxelSizeCm = 10;
    int32 SeaLevelVox = 0;
    uint32 InputFingerprint = 0;   // empreinte des donnees d'entree (voir FWorldMapBuilder)

    int32 MacroSize = 0;
    int32 ReliefSize = 0;
    int64 MacroCellVox = 0;
    int64 ReliefCellVox = 0;
    int64 OriginVox = 0;

    TArray<uint8> Fields[(int32)EWorldMapField::Count];
};

using FWorldMapPtr = TSharedPtr<const FWorldMap, ESPMode::ThreadSafe>;
