#pragma once

#include "CoreMinimal.h"
#include "TownLife/TownPopulation.h"

// =====================================================================
//  EMPLOI DU TEMPS DES HABITANTS (vie des villes, phase 2).
//
//  Une FONCTION PURE de (habitant, jour) : aucun etat, rien a sauvegarder, rien a envoyer. La journee d'un habitant
//  est tiree d'un hachage de sa graine et du numero du jour ; l'heure vient de l'horloge du monde, deja repliquee.
//  Toutes les machines savent donc ou est chaque habitant a chaque instant, sans jamais se le dire.
//
//  Une journee = une suite d'arrets (lieu, heure d'arrivee, heure de depart, activite). Entre deux arrets a des lieux
//  differents, l'habitant marche : il part a la fin du premier et arrive au debut du second. La duree du trajet est
//  ESTIMEE (distance a vol d'oiseau x detour des rues, a la vitesse de la marche) : on ne cherche l'itineraire exact
//  que pour les habitants affiches (phase 3), qui reglent alors leur pas pour arriver a l'heure.
//
//  Le temps du monde va plus vite que le temps reel (24x par defaut : une journee dure une heure). Un passant qui
//  marcherait a 1,4 m/s « de jeu » filerait a 34 m/s a l'ecran. On fait l'inverse, comme la plupart des jeux : il
//  marche a 1,4 m/s REELS, et son trajet coute donc 24 fois plus de temps de jeu (200 m = 1 h 05 de jeu). Les
//  journees en tiennent compte : on part plus tot, et les sorties lointaines (taverne, messe) sont abandonnees.
//
//  La semaine : 7 jours, le dernier est dimanche (jour % 7 == 6). Le calendrier du monde n'a pas encore de semaine ;
//  cette convention est la seule ici, a changer le jour ou il en aura une.
// =====================================================================

enum class ETownActivity : uint8
{
	Home,      // chez soi (dont la nuit)
	Work,
	Tavern,
	Church,
	Play,      // enfants : dans la rue devant chez eux
	Market,    // courses a un etal
	Chat,      // veillee : debout dans la rue avec les voisins
	Count
};

VOXELTOWNLIFEMODULE_API const TCHAR* ActivityName(ETownActivity Activity);

namespace TownTime
{
	constexpr int32 Day = 24 * 3600;
	constexpr double WalkSpeedMps = 1.4;     // pas d'un passant, en metres par seconde REELLE
	constexpr double MaxWalkSpeedMps = 2.5;  // a l'ecran, jamais plus vite : un itineraire plus long que prevu arrive en retard
	constexpr double StreetDetour = 1.35;    // longueur par les rues / distance a vol d'oiseau, entre les deux rues d'acces
	constexpr int32 MinStaySeconds = 600;    // on reste au moins 10 minutes (de jeu) la ou l'on va
	constexpr int32 MaxOptionalTrip = 2 * 3600;   // sortie facultative (taverne, messe, dejeuner) : au plus 2 h de trajet
}

struct FTownStop
{
	int32 Place = INDEX_NONE;
	int32 Start = 0;       // secondes depuis minuit : arrivee
	int32 End = 0;         // depart (TownTime::Day pour le dernier arret)
	ETownActivity Activity = ETownActivity::Home;
};

struct FTownDay
{
	TArray<FTownStop, TInlineAllocator<10>> Stops;   // dans l'ordre ; le premier commence a 0, le dernier finit a minuit
};

// Ou est un habitant a un instant donne.
struct FTownWhere
{
	ETownActivity Activity = ETownActivity::Home;   // en chemin : l'activite qui l'attend a l'arrivee
	int32 Place = INDEX_NONE;                       // lieu ou il est, ou vers lequel il va
	int32 FromPlace = INDEX_NONE;                   // d'ou il vient (arrete : d'ou venait le dernier trajet ; aucun : INDEX_NONE)
	bool bTraveling = false;
	double TripStart = 0.0;                         // trajet en cours, ou le dernier : depart et arrivee prevus, en
	double TripEnd = 0.0;                           // secondes de jeu absolues (l'affichage s'en sert pour les retards)
};

namespace TownSchedule
{
	// Vrai si ce client de la taverne reste boire devant la porte (visible) au lieu d'entrer : environ un sur quatre.
	// Fixe pour (habitant, jour) : tout le monde voit la meme terrasse.
	VOXELTOWNLIFEMODULE_API bool DrinksOutside(const FTownPopulation& Pop, int32 Resident, int64 DayIndex);
	// Duree estimee du trajet entre deux lieux, en secondes (0 si c'est le meme endroit).
	VOXELTOWNLIFEMODULE_API int32 TravelSeconds(const FTownPopulation& Pop, int32 FromPlace, int32 ToPlace);
	// Journee d'un habitant. DayIndex = secondes de jeu / 86 400, arrondi vers le bas.
	VOXELTOWNLIFEMODULE_API void BuildDay(const FTownPopulation& Pop, int32 Resident, int64 DayIndex, FTownDay& Out);
	// Ou il est a GameSeconds (secondes de jeu, avec fraction, de l'horloge du monde).
	VOXELTOWNLIFEMODULE_API FTownWhere WhereAt(const FTownPopulation& Pop, int32 Resident, double GameSeconds);
	VOXELTOWNLIFEMODULE_API FString FormatClock(int32 SecondsOfDay);   // "07:45"
}
