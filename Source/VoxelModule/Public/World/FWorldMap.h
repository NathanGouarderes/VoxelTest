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
 *           (FWorldMapTectonics).
 * Phase 3 : soulevement et erosion fluviale, ecoulement, bassins versants, rivieres et lacs (FWorldMapHydrology).
 * Phase 4 : climat (temperature, vent, pluie, zones), ancienne glaciation et vrai debit des rivieres (FWorldMapClimate).
 * Phase 5 : roche affleurante et epaisseur de sol (FWorldMapGeology).
 * Le terrain ne lit pas encore la carte (phase 6).
 */

/**
 * Version de l'ALGORITHME qui remplit la carte. A incrementer a chaque changement qui modifie ne serait-ce
 * qu'un octet de la carte produite : le nom du fichier de cache et la somme de controle en dependent.
 *   1 = phase 1 : relief provisoire copie de FTerrainGenerator::ComputeNaturalHeight, autres champs vides.
 *   2 = phase 2 : tectonique, contour de l'ile, bathymetrie ; la carte ne depend plus du generateur actuel.
 *   3 = phase 3 : erosion du relief des terres, ecoulement, debit, lacs ; nouveau champ Basin.
 *   4 = phase 4 : climat (temperature, vent, pluie, zones, ancienne glaciation) ; l'ancien champ Discharge
 *       (surface drainee) s'appelle DrainageArea ; nouveaux champs TemperatureRange et Discharge (vrai debit).
 *   5 = phase 5 : geologie (Rock, SoilDepth) issue de la tectonique, de l'erosion et du climat.
 */
constexpr uint32 WorldMapGeneratorVersion = 5;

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

/**
 * Zone climatique (champ ClimateZone) : classification de Koppen simplifiee. Valeurs ENREGISTREES : ajouter a la fin.
 * Ordre des tests (comme Koppen) : polaire (E), puis sec (B), puis tropical (A), tempere (C), continental (D).
 */
enum class EWorldMapClimate : uint8
{
    None = 0,               // mer
    TropicalRainforest = 1, // Af : mois le plus froid >= 18 C, tres humide
    TropicalSavanna = 2,    // Aw : mois le plus froid >= 18 C, moins humide
    HotDesert = 3,          // BWh
    ColdDesert = 4,         // BWk
    HotSteppe = 5,          // BSh
    ColdSteppe = 6,         // BSk
    Mediterranean = 7,      // Cs : tempere a ete sec (approche : voir FWorldMapClimate.cpp)
    HumidSubtropical = 8,   // Cfa : tempere, ete chaud (mois le plus chaud >= 22 C)
    Oceanic = 9,            // Cfb : tempere, ete doux
    HotContinental = 10,    // Dfa : mois le plus froid < 0 C, ete chaud
    Continental = 11,       // Dfb : mois le plus froid < 0 C, ete doux
    Subarctic = 12,         // Dfc : ete court (mois le plus chaud < 15 C)
    Tundra = 13,            // ET : mois le plus chaud entre 0 et 10 C (en montagne : pelouses alpines, rocaille)
    IceCap = 14,            // EF : mois le plus chaud < 0 C : glaciers actuels
    Count
};

/**
 * Roche affleurante (champ Rock) : la roche en place sous le sol, ou un depot meuble recent qui la recouvre.
 * Valeurs ENREGISTREES dans la carte : ajouter a la fin seulement.
 * Materiaux actuels du jeu (FTerrainGenerator::MaterialIdAt) : 5 basalte (commente "Andesite" dans le code),
 * 6 gneiss, 7 granite, 8 andesite, 9 calcaire. Les autres roches demanderont des materiaux en phase 6.
 */
enum class EWorldMapRock : uint8
{
    None = 0,           // pas encore calcule
    Basalt = 1,         // lave fluide : croute oceanique, rifts, points chauds, coulees
    Andesite = 2,       // lave des arcs volcaniques au-dessus d'une subduction
    Granite = 3,        // magma refroidi en profondeur : socles, coeurs de chaines, batholites des arcs
    Gneiss = 4,         // roche metamorphique profonde : coeurs des chaines de collision, vieux socles
    Schist = 5,         // roche metamorphique moins profonde : flancs des chaines de collision (feuillete, tendre)
    Limestone = 6,      // calcaire : anciennes mers chaudes peu profondes (karst en phase 7)
    Sandstone = 7,      // gres : sables anciens (deltas, piemonts des chaines, deserts anciens)
    Shale = 8,          // argilite et marne : boues anciennes des bassins (tendre, ravinee)
    Alluvium = 9,       // alluvions : limons et graviers des plaines d'inondation, fonds de lacs, deltas (meuble)
    Till = 10,          // moraine : depots laisses par les anciens glaciers (meuble, blocs)
    Sand = 11,          // sable : plages, dunes des deserts, fonds marins cotiers (meuble)
    Mud = 12,           // vase : fonds marins au-dela de la cote (meuble)
    Count
};

/**
 * Durete de chaque roche, 0 (meuble) a 10 (tres dure), dans l'ordre d'EWorldMapRock. Sert a l'erosion locale
 * et aux falaises (phase 7 : canyons etages, surplombs ou une roche dure surmonte une roche tendre).
 */
constexpr uint8 WorldMapRockHardness[(int32)EWorldMapRock::Count] = { 0, 8, 7, 9, 9, 5, 6, 5, 2, 1, 2, 0, 0 };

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

/**
 * Reglages de l'erosion et de l'hydrologie (phase 3). TOUS ENTIERS, comme la tectonique.
 *
 * Erosion fluviale : equation de puissance des cours d'eau dh/dt = U - K * racine(A) * pente
 * (exposants m = 1/2, n = 1, les valeurs classiques), resolue de facon IMPLICITE (Braun et Willett 2013) :
 * stable quel que soit le pas de temps, et exacte en entiers. U = soulevement tectonique, A = surface drainee.
 */
USTRUCT()
struct VOXELMODULE_API FWorldMapHydrologyParams
{
    GENERATED_BODY()

    /** Nombre de pas d'erosion. Chaque pas recalcule les ecoulements : les rivieres se reorganisent au fil des pas. */
    UPROPERTY(EditAnywhere, Category = "Erosion", meta = (ClampMin = "0", ClampMax = "200"))
    int32 ErosionSteps = 24;

    /** Duree d'un pas (annees). Le temps total (pas x duree) fixe jusqu'ou les vallees se creusent. */
    UPROPERTY(EditAnywhere, Category = "Erosion", meta = (ClampMin = "1000"))
    int32 ErosionStepYears = 50000;

    /** Erodabilite K, en 1e-7 par an : plus grand = vallees plus profondes, reliefs plus bas. */
    UPROPERTY(EditAnywhere, Category = "Erosion", meta = (ClampMin = "0"))
    int32 ErosionK = 15;

    /** Part du soulevement tectonique (positif) qui continue PENDANT l'erosion (%). 0 : on use seulement le relief de la phase 2. */
    UPROPERTY(EditAnywhere, Category = "Erosion", meta = (ClampMin = "0", ClampMax = "200"))
    int32 UpliftDuringErosionPct = 10;

    /**
     * Part de l'affaissement des RIFTS (soulevement negatif sur croute de rift) qui continue pendant l'erosion (%).
     * C'est lui qui entretient les grands lacs (comme en Afrique de l'Est) : sans affaissement, tout exutoire finit
     * par vider son lac. Ailleurs (bassins le long des fosses, souvent au bord de la mer), pas d'affaissement :
     * ils donneraient des lacs colles a la cote, au niveau de la mer.
     */
    UPROPERTY(EditAnywhere, Category = "Erosion", meta = (ClampMin = "0", ClampMax = "200"))
    int32 SubsidenceDuringErosionPct = 10;

    /**
     * Rugosite ajoutee au relief avant l'erosion (m, +-) : sans elle, sur une pente lisse, toutes les cases choisissent
     * la meme direction et les rivieres font de longues droites paralleles. Quelques metres suffisent a les ramifier.
     */
    UPROPERTY(EditAnywhere, Category = "Erosion", meta = (ClampMin = "0"))
    int32 InitialRoughnessM = 15;

    /** Lissage des versants a chaque pas (diffusion), en % : arrondit les cretes en lame de couteau. 25 au plus (stabilite). */
    UPROPERTY(EditAnywhere, Category = "Erosion", meta = (ClampMin = "0", ClampMax = "25"))
    int32 HillslopeDiffusionPct = 6;

    /** Profondeur minimale d'un lac (m) : une cuvette moins profonde est comblee (sediments). */
    UPROPERTY(EditAnywhere, Category = "Lacs", meta = (ClampMin = "0"))
    int32 LakeMinDepthM = 3;

    /** Surface minimale d'un lac (hectares) : une cuvette plus petite est comblee. 6,25 ha = une case de 250 m. */
    UPROPERTY(EditAnywhere, Category = "Lacs", meta = (ClampMin = "0"))
    int32 LakeMinAreaHa = 100;

    /** Surface drainee a partir de laquelle un cours d'eau compte comme riviere (km2), pour les bilans et WorldMap.Rivers. */
    UPROPERTY(EditAnywhere, Category = "Rivieres", meta = (ClampMin = "1"))
    int32 RiverMinAreaKm2 = 100;
};

/**
 * Reglages du climat (phase 4). TOUS ENTIERS, comme les phases precedentes.
 *
 * Climat ANNUEL moyen d'aujourd'hui (la meteo du jour sera calculee par la mission meteo, a partir de ces champs),
 * plus le climat du dernier maximum glaciaire pour l'ancienne glaciation. Les references sont dans FWorldMapClimate.h.
 */
USTRUCT()
struct VOXELMODULE_API FWorldMapClimateParams
{
    GENERATED_BODY()

    /**
     * Latitude du centre du monde, en centiemes de degre (+ = nord). +Y = nord, 111,32 km par degre.
     * DOIT rester egale a AWorldClock::CenterLatitudeDeg (soleil et saisons) tant que l'horloge ne lit pas la carte.
     */
    UPROPERTY(EditAnywhere, Category = "Climat", meta = (ClampMin = "-8900", ClampMax = "8900"))
    int32 CenterLatitudeCentiDeg = 4500;

    /** Decalage de toutes les temperatures (centiemes de degre) : monde plus chaud ou plus froid. */
    UPROPERTY(EditAnywhere, Category = "Climat")
    int32 TemperatureOffsetCentiC = 0;

    /** Refroidissement avec l'altitude, en centiemes de degre par km (6,5 C/km : atmosphere standard). */
    UPROPERTY(EditAnywhere, Category = "Climat", meta = (ClampMin = "0"))
    int32 LapseRateCentiCPerKm = 650;

    /** Distance parcourue sur terre par le vent pour un climat pleinement continental (grands ecarts ete-hiver), en km (Siberie : plusieurs milliers). */
    UPROPERTY(EditAnywhere, Category = "Climat", meta = (ClampMin = "1"))
    int32 ContinentalityKm = 2500;

    /** Ecart maximal de la direction du vent autour du regime de sa latitude, en degres (bruit lent). */
    UPROPERTY(EditAnywhere, Category = "Vent", meta = (ClampMin = "0", ClampMax = "90"))
    int32 WindNoiseDeg = 25;

    /** Taille des variations de direction du vent, en km. */
    UPROPERTY(EditAnywhere, Category = "Vent", meta = (ClampMin = "10"))
    int32 WindNoisePeriodKm = 500;

    /** Pluie de fond sur terrain plat, air sature, aux latitudes moyennes (mm/an). Multipliee par un profil de latitude. */
    UPROPERTY(EditAnywhere, Category = "Pluie", meta = (ClampMin = "0"))
    int32 BackgroundPrecipMm = 850;

    /** Pluie orographique : mm/an ajoutes par pour cent de pente montante face au vent (air sature). */
    UPROPERTY(EditAnywhere, Category = "Pluie", meta = (ClampMin = "0"))
    int32 OrographicMmPerPct = 500;

    /** Pente montante au-dela de laquelle la pluie orographique n'augmente plus (%). */
    UPROPERTY(EditAnywhere, Category = "Pluie", meta = (ClampMin = "1"))
    int32 OrographicMaxSlopePct = 6;

    /** Ombre pluviometrique : baisse de la pluie de fond (%) par pour cent de pente descendante (air qui descend et se rechauffe). */
    UPROPERTY(EditAnywhere, Category = "Pluie", meta = (ClampMin = "0"))
    int32 LeeDryingPctPerPct = 20;

    /** Distance sur terre (km) au bout de laquelle la pluie de fond a vide l'air de son humidite (l'evaporation des terres rend une part de la pluie : distance longue). */
    UPROPERTY(EditAnywhere, Category = "Pluie", meta = (ClampMin = "10"))
    int32 MoistureRangeKm = 1200;

    /** Distance au-dessus de la mer (km) pour que l'air reprenne l'essentiel de son humidite. */
    UPROPERTY(EditAnywhere, Category = "Pluie", meta = (ClampMin = "10"))
    int32 SeaRechargeKm = 250;

    /** Lissage du relief vu par le vent (km) : la pluie orographique suit les grandes pentes, pas chaque colline. */
    UPROPERTY(EditAnywhere, Category = "Pluie", meta = (ClampMin = "0"))
    int32 OrographicSmoothingKm = 8;

    /** Longueur maximale de la remontee du vent pour chaque point (km), et pas de cette remontee (m). */
    UPROPERTY(EditAnywhere, Category = "Pluie", meta = (ClampMin = "10"))
    int32 MaxTraceKm = 500;
    UPROPERTY(EditAnywhere, Category = "Pluie", meta = (ClampMin = "250"))
    int32 TraceStepM = 2000;

    /** Refroidissement du dernier maximum glaciaire au centre du monde (centiemes de degre ; environ 6 a 8 C en Europe). */
    UPROPERTY(EditAnywhere, Category = "Glaciation", meta = (ClampMin = "0"))
    int32 GlacialCoolingCentiC = 800;

    /** Refroidissement glaciaire supplementaire par degre de latitude vers le pole (centiemes de degre) : les glaces venaient du nord. */
    UPROPERTY(EditAnywhere, Category = "Glaciation", meta = (ClampMin = "0"))
    int32 GlacialCoolingPerDegCentiC = 60;

    /** Fonte d'un glacier sous sa ligne d'equilibre, relative a l'accumulation au-dessus (%) : plus haut = langues plus courtes. */
    UPROPERTY(EditAnywhere, Category = "Glaciation", meta = (ClampMin = "10"))
    int32 AblationPct = 250;
};

/**
 * Reglages de la geologie (phase 5). TOUS ENTIERS.
 *
 * Chaque point a une COLONNE de roches : une couverture sedimentaire (trois couches, dont l'ordre depend du milieu
 * de depot), puis le socle (granite et gneiss ; schistes puis gneiss sous les chaines de collision ; laves d'arc sur
 * un batholite ; basalte sous la mer). La roche affleurante est celle qui se trouve a la PROFONDEUR D'EXHUMATION :
 * ce que les vallees ont entaille sous l'enveloppe des sommets, plus ce que le soulevement a fait remonter. Puis les
 * depots recents (alluvions, moraines, sable, laves des volcans) recouvrent la roche en place.
 */
USTRUCT()
struct VOXELMODULE_API FWorldMapGeologyParams
{
    GENERATED_BODY()

    /** Epaisseur moyenne de la couverture sedimentaire sur un continent stable (m), et son ecart (+-, bruit lent). */
    UPROPERTY(EditAnywhere, Category = "Geologie", meta = (ClampMin = "0"))
    int32 CoverThicknessM = 1800;
    UPROPERTY(EditAnywhere, Category = "Geologie", meta = (ClampMin = "0"))
    int32 CoverNoiseM = 700;

    /** Taille des provinces sedimentaires (calcaires, gres, marnes), en km. */
    UPROPERTY(EditAnywhere, Category = "Geologie", meta = (ClampMin = "10"))
    int32 FaciesPeriodKm = 140;

    /** Soulevement (centiemes de mm/an) ou commence une chaine de collision, et ou elle est pleine. */
    UPROPERTY(EditAnywhere, Category = "Geologie", meta = (ClampMin = "0"))
    int32 OrogenUpliftMinCentiMm = 150;
    UPROPERTY(EditAnywhere, Category = "Geologie", meta = (ClampMin = "1"))
    int32 OrogenUpliftFullCentiMm = 500;

    /** Profondeur supplementaire mise a nu au coeur d'une chaine pleine (m) : le soulevement a deja enleve ces roches. */
    UPROPERTY(EditAnywhere, Category = "Geologie", meta = (ClampMin = "0"))
    int32 OrogenExhumationM = 6000;

    /** Epaisseur de schistes sous la couverture d'une chaine, avant le gneiss (m). */
    UPROPERTY(EditAnywhere, Category = "Geologie", meta = (ClampMin = "0"))
    int32 SchistThicknessM = 2500;

    /** Epaisseur des laves d'un arc volcanique au-dessus de son batholite de granite (m). */
    UPROPERTY(EditAnywhere, Category = "Geologie", meta = (ClampMin = "0"))
    int32 ArcLavaThicknessM = 2500;

    /** Volcanisme (0..255) a partir duquel la surface est couverte de laves recentes : les cones et leurs abords. */
    UPROPERTY(EditAnywhere, Category = "Geologie", meta = (ClampMin = "1", ClampMax = "255"))
    int32 LavaSurfaceVolcanism = 160;

    /** Rayon de l'enveloppe des sommets (km) : la profondeur d'une vallee se mesure sous cette enveloppe. */
    UPROPERTY(EditAnywhere, Category = "Geologie", meta = (ClampMin = "1"))
    int32 EnvelopeRadiusKm = 6;

    /** Alluvions : rivieres drainant au moins cette surface (km2), et cases a moins de AlluviumMaxRiseM au-dessus d'elles. */
    UPROPERTY(EditAnywhere, Category = "Depots", meta = (ClampMin = "1"))
    int32 AlluviumMinAreaKm2 = 150;
    UPROPERTY(EditAnywhere, Category = "Depots", meta = (ClampMin = "0"))
    int32 AlluviumMaxRiseM = 12;

    /** Moraines : sous cette pente (%), sur les terres anciennement englacees, sous l'ancienne ligne d'equilibre. */
    UPROPERTY(EditAnywhere, Category = "Depots", meta = (ClampMin = "0"))
    int32 TillMaxSlopePct = 12;

    /** Echelle de l'epaisseur des sols (%). */
    UPROPERTY(EditAnywhere, Category = "Sols", meta = (ClampMin = "0"))
    int32 SoilScalePct = 100;
};

/** Reglages de la carte, editables dans le panneau Details de l'AChunckManager. */
/**
 * Choix du point d'apparition (phase 6) : quel endroit de la carte tombe sur l'origine du monde (voir FWorldMapSpawn).
 * Ces reglages ne changent pas les champs de la carte (ni sa somme, ni son cache) mais ils deplacent le monde :
 * ils entrent dans l'identite du terrain enregistree dans les sauvegardes.
 */
USTRUCT()
struct VOXELMODULE_API FWorldMapSpawnParams
{
    GENERATED_BODY()

    /** Faux : l'origine du monde reste au centre du domaine (comportement des phases 1 a 5). */
    UPROPERTY(EditAnywhere, Category = "Apparition")
    bool bEnabled = true;

    /** Altitude du point, en m au-dessus de la mer : ni la cote ni la montagne. 500 m (et non plus 250) : les
     *  piemonts, au pied du relief, entrent dans la recherche. */
    UPROPERTY(EditAnywhere, Category = "Apparition", meta = (ClampMin = "0"))
    int32 MinAltitudeM = 15;
    UPROPERTY(EditAnywhere, Category = "Apparition", meta = (ClampMin = "1"))
    int32 MaxAltitudeM = 500;

    /** Pente maximale autour du point (%), mesuree sur la grille de relief. */
    UPROPERTY(EditAnywhere, Category = "Apparition", meta = (ClampMin = "1"))
    int32 MaxSlopePct = 3;

    /** Distance minimale a la mer, en km (la mer n'a pas encore d'eau : on apparait loin de ses fonds a sec). */
    UPROPERTY(EditAnywhere, Category = "Apparition", meta = (ClampMin = "0"))
    int32 MinSeaDistanceKm = 20;

    /** Une riviere drainant au moins cette surface (km2) doit couler a moins de RiverDistanceM : les villes et les
     *  rivieres du jeu (calculees autour de l'origine) naissent pres de l'eau. */
    UPROPERTY(EditAnywhere, Category = "Apparition", meta = (ClampMin = "1"))
    int32 RiverAreaKm2 = 2000;
    UPROPERTY(EditAnywhere, Category = "Apparition", meta = (ClampMin = "250"))
    int32 RiverDistanceM = 1500;

    /** Relief en vue : un point au moins MinReliefInViewM plus haut que le point d'apparition doit se trouver a moins
     *  de ReliefViewKm (montagnes ou hautes collines a l'horizon). Premiere condition relachee si rien ne passe.
     *  0 : condition desactivee. */
    UPROPERTY(EditAnywhere, Category = "Apparition", meta = (ClampMin = "0"))
    int32 MinReliefInViewM = 1200;
    UPROPERTY(EditAnywhere, Category = "Apparition", meta = (ClampMin = "1"))
    int32 ReliefViewKm = 15;
};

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

    /** Erosion, rivieres et lacs (phase 3). */
    UPROPERTY(EditAnywhere, Category = "Carte du monde")
    FWorldMapHydrologyParams Hydrology;

    /** Climat et ancienne glaciation (phase 4). */
    UPROPERTY(EditAnywhere, Category = "Carte du monde")
    FWorldMapClimateParams Climate;

    /** Roches et sols (phase 5). */
    UPROPERTY(EditAnywhere, Category = "Carte du monde")
    FWorldMapGeologyParams Geology;

    /** Point d'apparition, c'est-a-dire ancrage du monde sur la carte (phase 6). Hors de l'empreinte du cache. */
    UPROPERTY(EditAnywhere, Category = "Carte du monde")
    FWorldMapSpawnParams Spawn;
};

/**
 * Codage des champs d'ecoulement (phase 3). Valeurs ENREGISTREES dans la carte : ne jamais les changer.
 * Directions D8, de la case vers sa case aval : 0 = est (+X), puis dans le sens inverse des aiguilles d'une montre
 * (1 = nord-est, 2 = nord (+Y), 3 = nord-ouest, 4 = ouest, 5 = sud-ouest, 6 = sud, 7 = sud-est).
 */
namespace WorldMapFlow
{
    constexpr uint8 None = 255;                                   // mer : pas d'aval
    constexpr int32 DX[8] = { 1, 1, 0, -1, -1, -1, 0, 1 };
    constexpr int32 DY[8] = { 0, 1, 1, 1, 0, -1, -1, -1 };

    /**
     * Surface drainee (en cases) -> code 8 bits : 8 x partie entiere de log2, plus 3 bits de mantisse.
     * Monotone, exact en entiers, environ 9 % de precision ; 255 = 2^31 cases, bien au-dela de toute ile.
     * Le champ Discharge (phase 4) utilise le MEME codage pour un debit en litres par seconde.
     */
    inline uint8 EncodeAreaCells(int64 Cells)
    {
        if (Cells <= 1)
        {
            return 0;
        }
        int32 Log = 0;
        while ((Cells >> (Log + 1)) != 0)
        {
            ++Log;
        }
        // Les 3 bits qui suivent le bit de tete : position entre 2^Log et 2^(Log+1), en huitiemes.
        const int64 Mantissa = Log >= 3 ? ((Cells >> (Log - 3)) & 7) : ((Cells << (3 - Log)) & 7);
        return (uint8)FMath::Min<int64>(255, (int64)Log * 8 + Mantissa);
    }

    /** Inverse approchee d'EncodeAreaCells : la plus petite surface (en cases) qui donne ce code. */
    inline int64 DecodeAreaCells(uint8 Code)
    {
        const int32 Log = Code / 8;
        const int64 Mantissa = Code % 8;
        return Log >= 3 ? ((8 + Mantissa) << (Log - 3)) : FMath::Max<int64>(1, (8 + Mantissa) >> (3 - Log));
    }
}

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
    WindDir,         // uint8  : direction VERS laquelle souffle le vent dominant, 256 = un tour, 0 = est, sens inverse des aiguilles d'une montre (phase 4)
    WindSpeed,       // uint8  : vitesse du vent dominant, en 0,25 m/s (phase 4)
    Glaciation,      // uint8  : epaisseur relative de la glace du dernier maximum glaciaire (racine du flux), 0 = jamais englace (phase 4)
    Country,         // uint8  : pays, 0 = aucun (mer) (phase 9)
    ClimateZone,     // uint8  : zone climatique EWorldMapClimate (phase 4)
    // ---- Grille de relief ----
    Height,          // int16  : altitude du sol (fond des lacs compris), en unites de 25 cm (WorldMapHeightUnitCm)
    FlowDir,         // uint8  : direction d'ecoulement D8 vers la case aval (WorldMapFlow), 255 = aucune / mer (phase 3)
    DrainageArea,    // uint8  : surface drainee en cases, code logarithmique (WorldMapFlow::DecodeAreaCells) (phase 3)
    LakeId,          // uint16 : lac, 0 = aucun ; 1 = le plus grand (phase 3)
    Rock,            // uint8  : roche affleurante EWorldMapRock (phase 5)
    SoilDepth,       // uint8  : epaisseur de materiau meuble (sol, alterite, ou depot meuble), en 10 cm ; 0 en mer (phase 5)
    SpecialRelief,   // uint8  : drapeaux karst, canyon, delta, fjord, falaise (phase 7)
    Basin,           // uint16 : bassin versant, 0 = mer ; 1 = le plus grand ; 65535 = petits bassins cotiers au-dela (phase 3)
    // ---- Ajouts de la phase 4 (a la fin, voir plus haut) ----
    TemperatureRange,// uint8  (macro)  : ecart annuel, mois le plus chaud - mois le plus froid, en 0,25 degre C (phase 4)
    Discharge,       // uint8  (relief) : debit moyen annuel en litres par seconde, code logarithmique (WorldMapFlow) (phase 4)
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

/**
 * Echantillon LISSE du relief (phase 6), pour l'amplification locale de FTerrainGenerator.
 * L'altitude est interpolee par Catmull-Rom : continue ET a pente continue, donc pas d'aretes tous les 250 m
 * (l'interpolation bilineaire en fait : la pente saute a chaque ligne de la grille). Le reste est bilineaire.
 */
struct FWorldMapReliefSample
{
    int32 HeightVox256 = 0;   // altitude, en 1/256 de voxel ; bornee par les 16 echantillons lus (aucun depassement)
    int32 SlopeCm = 0;        // denivele entre deux echantillons voisins (cm par pas de relief) : mesure du relief local
    int32 Drainage256 = 0;    // code logarithmique de surface drainee (WorldMapFlow), multiplie par 256
    int32 SoilDm256 = 0;      // epaisseur de sol (SoilDepth, en dm), multipliee par 256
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
    /**
     * Ancrage (phase 6) : le point de la carte, en voxels depuis le CENTRE du domaine, qui tombe sur le voxel (0, 0)
     * du monde. Le monde du jeu (joueur, rivieres, villes) vit pres de l'origine : l'ancrage y amene un bon endroit
     * de la carte (voir FWorldMapSpawn). Calcule a partir des champs, donc identique sur toutes les machines.
     * A regler AVANT la publication : une carte publiee est const.
     */
    void SetAnchorVox(int64 InAnchorXVox, int64 InAnchorYVox) { AnchorXVox = InAnchorXVox; AnchorYVox = InAnchorYVox; }
    int64 GetAnchorXVox() const { return AnchorXVox; }
    int64 GetAnchorYVox() const { return AnchorYVox; }
    /** Coordonnee du monde (voxels) -> metres depuis le centre du domaine (latitude, longitude locales). */
    int64 WorldVoxToDomainM(int64 V, bool bAxisY) const { return (V + (bAxisY ? AnchorYVox : AnchorXVox)) * VoxelSizeCm / 100; }
    /** Indice de l'echantillon le plus proche de la coordonnee du monde V (voxels), sur l'axe X ou Y, borne au domaine. */
    int32 NearestCell(EWorldMapGrid G, int64 V, bool bAxisY) const;

    /** Altitudes extremes de la grille de relief, en voxels (arrondies vers l'exterieur). Calculees par ComputeHeightRange. */
    int32 GetMinHeightVox() const { return MinHeightVox; }
    int32 GetMaxHeightVox() const { return MaxHeightVox; }
    /** Parcourt le champ Height une fois (10 M lectures, quelques ms). A appeler apres un calcul ou une lecture du cache. */
    void ComputeHeightRange();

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
    /** Relief lisse au point (X, Y) du monde, en voxels (phase 6). Entiers seulement : meme resultat partout. */
    void SampleRelief(int64 X, int64 Y, FWorldMapReliefSample& Out) const;
    /** Valeur du champ F a l'echantillon le plus proche du point (X, Y) du monde. */
    int32 SampleNearest(EWorldMapField F, int64 X, int64 Y) const;
    /** Valeur du champ F interpolee (bilineaire, entiers) au point (X, Y) du monde, multipliee par 256. */
    int32 SampleBilinear256(EWorldMapField F, int64 X, int64 Y) const;

    // ---- Somme ----
    /** CRC32 de l'identite puis de chaque champ, dans l'ordre d'EWorldMapField. Meme carte = meme somme, partout. */
    uint32 ComputeChecksum() const;

private:

    FWorldMapParams Params;
    int32 Seed = 0;
    int32 VoxelSizeCm = 10;
    int32 SeaLevelVox = 0;
    uint32 InputFingerprint = 0;   // empreinte des donnees d'entree (voir FWorldMapBuilder)

    int32 MacroSize = 0;
    int32 ReliefSize = 0;
    int64 MacroCellVox = 0;
    int64 ReliefCellVox = 0;
    int64 OriginVox = 0;        // coin sud-ouest du domaine, en voxels depuis son centre
    int64 AnchorXVox = 0;       // voir SetAnchorVox
    int64 AnchorYVox = 0;
    int32 MinHeightVox = 0;     // voir ComputeHeightRange
    int32 MaxHeightVox = 0;

    TArray<uint8> Fields[(int32)EWorldMapField::Count];
};

using FWorldMapPtr = TSharedPtr<const FWorldMap, ESPMode::ThreadSafe>;
