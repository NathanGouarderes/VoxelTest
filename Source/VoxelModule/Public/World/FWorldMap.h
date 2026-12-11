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
 * Phase 1 : le conteneur, son cache disque et sa somme.
 * Phase 2 : tectonique (plaques, soulevement, failles, volcanisme), contour de l'ile et bathymetrie
 *           (FWorldMapTectonics). Le relief des terres est celui d'AVANT l'erosion (phase 3).
 * Le terrain ne lit pas encore la carte (phase 6).
 */

/**
 * Version de l'ALGORITHME qui remplit la carte. A incrementer a chaque changement qui modifie ne serait-ce
 * qu'un octet de la carte produite : le nom du fichier de cache et la somme de controle en dependent.
 *   1 = phase 1 : relief provisoire copie de FTerrainGenerator::ComputeNaturalHeight, autres champs vides.
 *   2 = phase 2 : tectonique, contour de l'ile, bathymetrie ; la carte ne depend plus du generateur actuel.
 */
constexpr uint32 WorldMapGeneratorVersion = 2;

/** Hauteur stockee : 1 unite = 25 cm. Un int16 couvre donc -8,19 km a +8,19 km. */
constexpr int32 WorldMapHeightUnitCm = 25;

/** Type de croute (champ CrustType). Valeurs ENREGISTREES dans la carte : ajouter a la fin seulement. */
enum class EWorldMapCrust : uint8
{
    Oceanic = 0,        // croute oceanique : basalte, gabbro (fond de la mer)
    Continental = 1,    // croute continentale ordinaire : granite, gneiss, sediments
    VolcanicArc = 2,    // arc volcanique au-dessus d'une subduction : andesite
    Rift = 3,           // continent etire et aminci, en train de se dechirer : basalte, fosse d'effondrement
};

/** Drapeaux du champ Faults (combinables). Valeurs ENREGISTREES : ne jamais changer un bit existant. */
namespace WorldMapFaultFlags
{
    constexpr uint8 Boundary   = 1 << 0;   // a moins de FaultBandKm d'une limite de plaques
    constexpr uint8 Convergent = 1 << 1;   // chevauchement (collision ou cote de la plaque qui passe dessus)
    constexpr uint8 Divergent  = 1 << 2;   // rift ou dorsale
    constexpr uint8 Transform  = 1 << 3;   // decrochement : les plaques glissent l'une contre l'autre
    constexpr uint8 Subduction = 1 << 4;   // cote de la plaque qui plonge (fosse)
}

/**
 * Reglages de la tectonique et du contour de l'ile (phase 2).
 * TOUS ENTIERS : la carte est calculee en entiers pour etre identique partout. Les unites sont dans les noms.
 * Chaque valeur entre dans l'empreinte de la carte : en changer une invalide le cache et la somme.
 * Les valeurs par defaut ont ete reglees sur un prototype (meme calcul, resolution reduite).
 */
USTRUCT()
struct VOXELMODULE_API FWorldMapTectonicParams
{
    GENERATED_BODY()

    // ---------- Contour de l'ile ----------

    /** Surface de croute continentale visee (km2). 300 000 = environ 600 km de cote. Le relief final s'en ecarte un peu. */
    UPROPERTY(EditAnywhere, Category = "Ile", meta = (ClampMin = "1000"))
    int32 TargetLandKm2 = 300000;

    /** Bande au bord du domaine forcee en mer profonde (km) : l'ile ne touche jamais le bord. */
    UPROPERTY(EditAnywhere, Category = "Ile", meta = (ClampMin = "0"))
    int32 EdgeMarginKm = 50;

    /** Amplitude du bruit qui decoupe la cote (km) : plus grand = caps et golfes plus marques. */
    UPROPERTY(EditAnywhere, Category = "Ile", meta = (ClampMin = "0"))
    int32 CoastNoiseKm = 300;

    /** Deformation du domaine avant le bruit de cote (km) : casse la symetrie de l'ellipse de base. */
    UPROPERTY(EditAnywhere, Category = "Ile", meta = (ClampMin = "0"))
    int32 CoastWarpKm = 100;

    /** Plus grande periode du bruit de cote (km) ; les octaves descendent jusqu'a deux pas de grille. */
    UPROPERTY(EditAnywhere, Category = "Ile", meta = (ClampMin = "10"))
    int32 CoastPeriodKm = 380;

    // ---------- Plaques ----------

    /** Nombre de plaques (2 .. 32). Placees sur une grille reguliere avec un decalage aleatoire. */
    UPROPERTY(EditAnywhere, Category = "Plaques", meta = (ClampMin = "2", ClampMax = "32"))
    int32 NumPlates = 9;

    /** Deformation des limites de plaques (km) : sans elle, les limites seraient des droites (diagramme de Voronoi). */
    UPROPERTY(EditAnywhere, Category = "Plaques", meta = (ClampMin = "0"))
    int32 PlateWarpKm = 60;

    /** Vitesse maximale d'une plaque sur chaque axe (mm/an). */
    UPROPERTY(EditAnywhere, Category = "Plaques", meta = (ClampMin = "0"))
    int32 PlateSpeedMaxMmPerYear = 50;

    /** Distance (km, en valeur du masque de cote) sur laquelle on passe d'un regime ocean a un regime continent. */
    UPROPERTY(EditAnywhere, Category = "Plaques", meta = (ClampMin = "1"))
    int32 RegimeBlendKm = 150;

    /** Les effets d'une limite s'eteignent sur cette distance avant un point triple (km). */
    UPROPERTY(EditAnywhere, Category = "Plaques", meta = (ClampMin = "1"))
    int32 JunctionFadeKm = 40;

    /** Au-dela de cette distance d'une limite, elle n'a plus aucun effet (km). */
    UPROPERTY(EditAnywhere, Category = "Plaques", meta = (ClampMin = "1"))
    int32 MaxBoundaryInfluenceKm = 260;

    /** Largeur de la bande marquee comme faille de part et d'autre d'une limite (km). */
    UPROPERTY(EditAnywhere, Category = "Plaques", meta = (ClampMin = "1"))
    int32 FaultBandKm = 6;

    // ---------- Soulevement (centiemes de mm/an de soulevement par mm/an de convergence) ----------

    UPROPERTY(EditAnywhere, Category = "Soulevement") int32 CollisionGain = 12;
    /** Demi-largeur de la chaine de collision (km). */
    UPROPERTY(EditAnywhere, Category = "Soulevement", meta = (ClampMin = "1")) int32 CollisionWidthKm = 70;

    /** Arc volcanique : distance a la fosse et demi-largeur (km), cote de la plaque qui passe dessus. */
    UPROPERTY(EditAnywhere, Category = "Soulevement", meta = (ClampMin = "0")) int32 ArcVolcanismDistanceKm = 110;
    UPROPERTY(EditAnywhere, Category = "Soulevement", meta = (ClampMin = "1")) int32 ArcVolcanismWidthKm = 45;
    /** Cordillere de l'arc (type Andes) : distance, demi-largeur (km) et gain. */
    UPROPERTY(EditAnywhere, Category = "Soulevement", meta = (ClampMin = "0")) int32 ArcMountainDistanceKm = 60;
    UPROPERTY(EditAnywhere, Category = "Soulevement", meta = (ClampMin = "1")) int32 ArcMountainWidthKm = 60;
    UPROPERTY(EditAnywhere, Category = "Soulevement") int32 ArcMountainGain = 9;

    /** Fosse de subduction : gain (enfoncement) et demi-largeur (km). */
    UPROPERTY(EditAnywhere, Category = "Soulevement") int32 TrenchGain = 10;
    UPROPERTY(EditAnywhere, Category = "Soulevement", meta = (ClampMin = "1")) int32 TrenchWidthKm = 35;

    /** Rift continental : gain (effondrement) et demi-largeur (km). */
    UPROPERTY(EditAnywhere, Category = "Soulevement") int32 RiftGain = 6;
    UPROPERTY(EditAnywhere, Category = "Soulevement", meta = (ClampMin = "1")) int32 RiftWidthKm = 35;

    /** Dorsale oceanique : gain et demi-largeur (km). */
    UPROPERTY(EditAnywhere, Category = "Soulevement") int32 RidgeGain = 6;
    UPROPERTY(EditAnywhere, Category = "Soulevement", meta = (ClampMin = "1")) int32 RidgeWidthKm = 80;

    /** Plafond d'une contribution (centiemes de mm/an) : 1000 = 10 mm/an, l'ordre de l'Himalaya. */
    UPROPERTY(EditAnywhere, Category = "Soulevement", meta = (ClampMin = "1")) int32 MaxUpliftCentiMmPerYear = 1000;

    /** Soulevement de fond des continents (plateaux, boucliers), centiemes de mm/an au maximum. */
    UPROPERTY(EditAnywhere, Category = "Soulevement", meta = (ClampMin = "0")) int32 BackgroundUpliftCentiMm = 90;

    // ---------- Points chauds ----------

    UPROPERTY(EditAnywhere, Category = "Points chauds", meta = (ClampMin = "0", ClampMax = "8")) int32 NumHotspots = 2;
    /** Anciens volcans laisses derriere par la plaque qui glisse sur le point chaud (comme Hawaii). */
    UPROPERTY(EditAnywhere, Category = "Points chauds", meta = (ClampMin = "0", ClampMax = "6")) int32 HotspotTrailCount = 3;
    UPROPERTY(EditAnywhere, Category = "Points chauds", meta = (ClampMin = "1")) int32 HotspotTrailSpacingKm = 45;
    /** Bombement de la croute autour du point chaud : rayon (km) et soulevement au centre (centiemes de mm/an). */
    UPROPERTY(EditAnywhere, Category = "Points chauds", meta = (ClampMin = "1")) int32 HotspotSwellKm = 120;
    UPROPERTY(EditAnywhere, Category = "Points chauds", meta = (ClampMin = "0")) int32 HotspotSwellGain = 150;
    /** Volcan du point chaud : hauteur (m) et rayon (km). */
    UPROPERTY(EditAnywhere, Category = "Points chauds", meta = (ClampMin = "0")) int32 HotspotConeM = 2600;
    UPROPERTY(EditAnywhere, Category = "Points chauds", meta = (ClampMin = "1")) int32 HotspotConeRadiusKm = 16;

    // ---------- Volcans d'arc et de rift ----------

    /** Au plus un volcan par carre de ce cote (km), tire au hasard dans la bande volcanique ; jamais deux a moins des 2/3. */
    UPROPERTY(EditAnywhere, Category = "Volcans", meta = (ClampMin = "5")) int32 VolcanoSpacingKm = 50;
    UPROPERTY(EditAnywhere, Category = "Volcans", meta = (ClampMin = "0", ClampMax = "100")) int32 ArcVolcanoChancePct = 70;
    UPROPERTY(EditAnywhere, Category = "Volcans", meta = (ClampMin = "0")) int32 ArcConeMinM = 1200;
    UPROPERTY(EditAnywhere, Category = "Volcans", meta = (ClampMin = "0")) int32 ArcConeMaxM = 2800;
    UPROPERTY(EditAnywhere, Category = "Volcans", meta = (ClampMin = "1")) int32 ArcConeRadiusMinKm = 9;
    UPROPERTY(EditAnywhere, Category = "Volcans", meta = (ClampMin = "1")) int32 ArcConeRadiusMaxKm = 15;
    UPROPERTY(EditAnywhere, Category = "Volcans", meta = (ClampMin = "0", ClampMax = "100")) int32 RiftVolcanoChancePct = 30;
    UPROPERTY(EditAnywhere, Category = "Volcans", meta = (ClampMin = "0")) int32 RiftConeMinM = 500;
    UPROPERTY(EditAnywhere, Category = "Volcans", meta = (ClampMin = "0")) int32 RiftConeMaxM = 1300;
    UPROPERTY(EditAnywhere, Category = "Volcans", meta = (ClampMin = "1")) int32 RiftConeRadiusMinKm = 5;
    UPROPERTY(EditAnywhere, Category = "Volcans", meta = (ClampMin = "1")) int32 RiftConeRadiusMaxKm = 9;

    // ---------- Bathymetrie ----------

    /** Plateau continental : largeur moyenne (km, +-50 % selon un bruit) et profondeur a son bord (m). */
    UPROPERTY(EditAnywhere, Category = "Bathymetrie", meta = (ClampMin = "1")) int32 ShelfWidthKm = 45;
    UPROPERTY(EditAnywhere, Category = "Bathymetrie", meta = (ClampMin = "0")) int32 ShelfDepthM = 140;
    /** Talus continental : largeur (km) sur laquelle on descend jusqu'a la plaine abyssale. */
    UPROPERTY(EditAnywhere, Category = "Bathymetrie", meta = (ClampMin = "1")) int32 SlopeWidthKm = 35;
    UPROPERTY(EditAnywhere, Category = "Bathymetrie", meta = (ClampMin = "0")) int32 AbyssDepthM = 4200;
    /** Relief sous-marin par mm/an de soulevement (m) : dorsales vers le haut, fosses vers le bas. */
    UPROPERTY(EditAnywhere, Category = "Bathymetrie", meta = (ClampMin = "0")) int32 OceanReliefPerUpliftM = 250;

    // ---------- Terres (relief AVANT erosion : la phase 3 le remplacera) ----------

    /** Les plaines montent depuis la cote de tant de m par km, jusqu'a PlainMaxM. */
    UPROPERTY(EditAnywhere, Category = "Terres", meta = (ClampMin = "0")) int32 CoastRiseMPerKm = 3;
    UPROPERTY(EditAnywhere, Category = "Terres", meta = (ClampMin = "0")) int32 PlainMaxM = 250;
    /** Altitude gagnee par mm/an de soulevement (m), et perdue par mm/an d'effondrement. */
    UPROPERTY(EditAnywhere, Category = "Terres", meta = (ClampMin = "0")) int32 LandReliefPerUpliftM = 380;
    UPROPERTY(EditAnywhere, Category = "Terres", meta = (ClampMin = "0")) int32 LandSubsidencePerUpliftM = 120;
    /** Bosses et creux de fond (m), plus 30 % du relief tectonique la ou il y en a. */
    UPROPERTY(EditAnywhere, Category = "Terres", meta = (ClampMin = "0")) int32 LandNoiseM = 80;
};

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

    /** Tectonique et contour de l'ile (phase 2). */
    UPROPERTY(EditAnywhere, Category = "Carte du monde")
    FWorldMapTectonicParams Tectonics;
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
    PlateId,         // uint8  : numero de plaque, 1 .. NumPlates (phase 2)
    CrustType,       // uint8  : EWorldMapCrust (phase 2)
    Uplift,          // int16  : soulevement, en 0,01 mm/an (phase 2)
    Faults,          // uint8  : drapeaux WorldMapFaultFlags (phase 2)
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
