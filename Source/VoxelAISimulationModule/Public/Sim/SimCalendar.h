#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"      // FSimTime, SimTime::Day, SimTime::Year

// =====================================================================
//  CALENDRIER DU MONDE (calcul pur, aucun acteur, aucun etat)
//
//  Une date se DEDUIT d'un FSimTime (secondes de jeu depuis l'origine) : rien a sauvegarder ici.
//  L'horloge qui fait avancer le temps (AWorldClock, module VoxelWeatherModule) et la simulation
//  des PNJ lisent toutes les deux ces fonctions : une seule definition du jour, du mois, de la saison.
//
//  Conventions :
//    - FSimTime 0 = 1er janvier de l'an 0, minuit. Un temps negatif est accepte (date avant l'origine).
//    - Annee de 365 jours, sans annee bissextile (SimTime::Year = 365 jours).
//    - Jour de l'annee : 0 .. 364 (0 = 1er janvier). Les commandes de debug affichent 1 .. 365.
//    - Saisons astronomiques de l'hemisphere nord, aux dates d'une annee de 365 jours :
//      printemps le 20 mars, ete le 21 juin, automne le 22 septembre, hiver le 21 decembre.
//    - Tout est ENTIER sauf le soleil : le soleil ne sert qu'au rendu et a l'affichage, jamais a une
//      decision de simulation (sinon un serveur Linux et un client Windows pourraient diverger).
// =====================================================================

// Valeurs stables : pourront etre sauvegardees (recoltes, chronique). Ajouter a la fin seulement.
enum class ESimSeason : uint8
{
	Winter = 0,
	Spring = 1,
	Summer = 2,
	Autumn = 3,
	Count
};

// Une date decomposee. Construite par SimCalendar::ToDate, jamais stockee.
struct FSimDate
{
	int64      Year = 0;
	int32      DayOfYear = 0;      // 0 .. 364
	int32      Month = 0;          // 0 = janvier .. 11 = decembre
	int32      DayOfMonth = 1;     // 1 .. 31
	int32      Hour = 0;           // 0 .. 23
	int32      Minute = 0;         // 0 .. 59
	int32      Second = 0;         // 0 .. 59
	ESimSeason Season = ESimSeason::Winter;
	int32      DayOfSeason = 0;    // 0 = premier jour de la saison
	int32      SeasonLength = 0;   // nombre de jours de cette saison (89 a 93)
};

// Position du soleil vue d'un point du monde. FLOTTANT : rendu et affichage seulement.
// Repere local du projet : +X = est, +Y = nord, +Z = haut (meme convention que VoxelHydro).
struct FSimSunState
{
	double DirEast = 0.0;          // vecteur UNITAIRE du sol VERS le soleil
	double DirNorth = 0.0;
	double DirUp = 0.0;
	double ElevationDeg = 0.0;     // hauteur au-dessus de l'horizon (negative la nuit)
	double AzimuthDeg = 0.0;       // 0 = nord, 90 = est, 180 = sud, 270 = ouest
	double DeclinationDeg = 0.0;   // -23.44 (hiver) .. +23.44 (ete)
	double SunriseHour = 0.0;      // heure solaire locale du lever (0 .. 24)
	double SunsetHour = 0.0;       // heure solaire locale du coucher
	double DayLengthHours = 0.0;   // 0 en nuit polaire, 24 en jour polaire
};

namespace SimCalendar
{
	constexpr int32 DaysPerYear = 365;

	// Date complete a l'instant T.
	VOXELAISIMULATIONMODULE_API FSimDate ToDate(FSimTime T);

	// Instant correspondant a une date. DayOfYear0 : 0 .. 364. Aucune verification : l'appelant borne.
	VOXELAISIMULATIONMODULE_API FSimTime FromDate(int64 Year, int32 DayOfYear0, int32 Hour, int32 Minute);

	// Saison d'un jour de l'annee (0 .. 364), et premier jour de chaque saison.
	VOXELAISIMULATIONMODULE_API ESimSeason SeasonOfDay(int32 DayOfYear0);
	VOXELAISIMULATIONMODULE_API int32      SeasonStartDay(ESimSeason Season);
	VOXELAISIMULATIONMODULE_API int32      SeasonLengthDays(ESimSeason Season);

	// Noms pour les logs et le debug (sans accents, comme le reste du code).
	VOXELAISIMULATIONMODULE_API const TCHAR* SeasonName(ESimSeason Season);
	VOXELAISIMULATIONMODULE_API const TCHAR* MonthName(int32 Month0);

	// "an 1000, 21 mars, 08:00:00 (printemps, jour 1/93)"
	VOXELAISIMULATIONMODULE_API FString FormatDate(FSimTime T);

	// Soleil a l'instant GameSeconds (secondes de jeu, avec fraction) et a la latitude donnee.
	// L'heure de l'horloge est prise comme heure solaire locale : midi = soleil au plus haut.
	// Formules classiques (declinaison en cosinus, angle horaire de 15 degres par heure), refraction
	// de l'horizon comprise dans le lever et le coucher. Precision : quelques minutes, suffisant au rendu.
	VOXELAISIMULATIONMODULE_API FSimSunState ComputeSun(double GameSeconds, double LatitudeDeg);
}
