#pragma once

#include "CoreMinimal.h"
#include "World/FWorldMap.h"

struct FWorldMapHydrologyReport;

/**
 * Climat de la carte du monde (mission terrain, phase 4). Lit le relief erode et les lacs (phase 3) et remplit :
 *   - grille macro : Temperature, TemperatureRange, Precipitation, WindDir, WindSpeed, ClimateZone, Glaciation ;
 *   - grille de relief : Discharge (vrai debit, pluie moins evaporation, cumule le long de l'ecoulement).
 *
 * C'est un climat ANNUEL MOYEN, pas une meteo : la mission meteo partira de ces champs.
 *
 * 1. TEMPERATURE : profil de latitude au niveau de la mer (moyennes annuelles des cotes oceaniques terrestres),
 *    moins 6,5 C par km d'altitude (atmosphere standard). L'ecart ete-hiver croit avec la latitude et avec la
 *    CONTINENTALITE : la distance que le vent a parcourue sur terre (Brest : 10 C d'ecart, Montreal : 30 C).
 * 2. VENT DOMINANT : regimes de la circulation generale selon la latitude (alizes sous 30 degres, vents d'ouest
 *    entre 30 et 60, vents d'est polaires au-dela), melanges en vecteurs pres des limites (calmes subtropicaux),
 *    tournes par un bruit lent. Plus faible sur terre (rugosite), plus fort en altitude et sur les cretes.
 * 3. PLUIE : pour chaque point, on REMONTE le vent jusqu'a la mer (ou MaxTraceKm), puis on redescend en suivant
 *    une reserve d'humidite q (1 = air marin sature). A chaque pas : pluie = q x (pluie de fond x profil de
 *    latitude x sechage sous le vent + pluie orographique proportionnelle a la pente montante) ; sur terre, la pluie
 *    vide q ; sur la mer, q se recharge. D'ou la pluie au vent des montagnes et l'OMBRE PLUVIOMETRIQUE derriere
 *    (modele de Lagrange simplifie, dans l'esprit de Smith et Barstad 2004, "A linear theory of orographic
 *    precipitation"). Chaque point est calcule seul : parallele SANS dependre de l'ordre des threads.
 * 4. ZONES : classification de Koppen simplifiee (EWorldMapClimate) a partir de la temperature, de l'ecart
 *    ete-hiver et de la pluie. La saison seche des climats mediterraneens est approchee (latitude 30 a 45 degres,
 *    cote au vent, pluie moderee) : la carte ne connait pas les saisons.
 * 5. ANCIENNE GLACIATION (dernier maximum glaciaire) : climat refroidi (plus vers le pole), ligne d'equilibre des
 *    glaciers donnee par la temperature d'ete et la neige (relation d'Ohmura et al. 1992 : plus il neige, plus le
 *    glacier tient au chaud). Bilan de masse de chaque case de relief, cumule le long de l'ecoulement : la glace
 *    accumulee en altitude descend les vallees jusqu'a ce que la fonte l'ait consommee (langues glaciaires).
 *    Glaciation = epaisseur relative de la glace, maximum sur la cellule macro (0 = jamais englacee).
 * 6. DEBIT : ruissellement = pluie - evaporation reelle (formule de Turc 1954), evaporation de surface sur les lacs ;
 *    cumule dans l'ordre de l'ecoulement (chaque case apres toutes ses cases amont). Un lac dont l'evaporation
 *    depasse les apports n'a plus d'ecoulement : lac sale ferme (endoreique).
 *
 * DETERMINISME : entiers seulement (sinus et cosinus par table, angle par dichotomie), etapes paralleles
 * independantes de l'ordre, cumul sequentiel dans un ordre fixe.
 */

/** Bilan de la phase 4, pour les logs et WorldMap.Info / WorldMap.Climate. */
struct FWorldMapClimateReport
{
    bool bComputed = false;           // faux : carte relue du cache (seules les statistiques de champs sont remplies)
    int64 LandCells = 0;              // echantillons macro de terre (zone climatique != None)
    int32 MinTempCentiC = 0;          // temperatures moyennes annuelles sur terre
    int32 MaxTempCentiC = 0;
    int32 MeanTempCentiC = 0;
    int32 MinPrecipMm = 0;            // pluie annuelle sur terre
    int32 MaxPrecipMm = 0;
    int32 MeanPrecipMm = 0;
    int64 ZoneCells[(int32)EWorldMapClimate::Count] = {};
    int64 GlaciatedCells = 0;         // echantillons macro de terre anciennement englaces
    int64 GlaciatedCoastCells = 0;    // dont au bord de la mer (cotes a fjords possibles, phase 7)
    int64 MaxDischargeLs = 0;         // plus fort debit (litres par seconde, a 9 % pres : code logarithmique)
    int32 EndorheicLakes = 0;         // lacs dont l'exutoire ne coule plus (evaporation >= apports)
    double FieldsMs = 0.0;            // altitude macro, lissage, vent, temperature
    double PrecipMs = 0.0;            // remontee du vent, pluie, zones
    double ReliefMs = 0.0;            // ruissellement, glaciers, debit (grille de relief)
};

struct VOXELMODULE_API FWorldMapClimate
{
    /**
     * Remplit les champs du climat (voir plus haut). Map doit sortir de la phase 3 ; Hydro donne le niveau des lacs.
     * Toute combinaison de pas acceptee par FWorldMap::Allocate convient. Faux (OutError) si la carte n'a pas de terre.
     */
    static bool Build(FWorldMap& Map, const FWorldMapHydrologyReport& Hydro, FWorldMapClimateReport& OutReport, FString& OutError);

    /** Statistiques relues des champs : apres un calcul ET apres une lecture du cache. */
    static void ComputeFieldStats(const FWorldMap& Map, const FWorldMapHydrologyReport& Hydro, FWorldMapClimateReport& InOutReport);

    /** Latitude (centiemes de degre) a l'ordonnee YM (m, origine au centre du monde, +Y = nord). */
    static int32 LatitudeCentiDegAt(const FWorldMapParams& Params, int64 YM);

    /**
     * Bilan glaciaire du dernier maximum glaciaire en un point, en centiemes de degre : temperature d'ete a la ligne
     * d'equilibre (Ohmura et al. 1992, approche lineaire : T = (P - 645) / 296) moins la temperature d'ete refroidie.
     * Positif : la neige s'accumule (zone d'accumulation) ; negatif : la glace fond (zone d'ablation, ou se deposent
     * les moraines). TCenti = moyenne annuelle actuelle au point, RangeCenti = ecart ete-hiver, RainMm = pluie annuelle.
     */
    static int64 GlacialBalanceCentiC(const FWorldMapClimateParams& Params, int64 LatCenti, int64 TCenti, int64 RangeCenti, int64 RainMm);

    /** Nom francais d'une zone climatique (EWorldMapClimate), pour les logs. */
    static const TCHAR* ZoneName(int32 Zone);
};
