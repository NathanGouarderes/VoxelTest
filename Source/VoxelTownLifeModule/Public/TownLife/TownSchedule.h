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
	Count
};

VOXELTOWNLIFEMODULE_API const TCHAR* ActivityName(ETownActivity Activity);

namespace TownTime
{
	constexpr int32 Day = 24 * 3600;
	constexpr double WalkSpeedMps = 1.3;     // pas d'un passant
	constexpr double StreetDetour = 1.3;     // longueur par les rues / distance a vol d'oiseau (mesure D3 : x1,6 a x2 en ville)
	constexpr int32 MinStaySeconds = 600;    // on reste au moins 10 minutes la ou l'on va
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
	int32 FromPlace = INDEX_NONE;                   // en chemin : d'ou il vient
	bool bTraveling = false;
	double TripStart = 0.0;                         // en chemin : depart et arrivee, en secondes de jeu (absolues)
	double TripEnd = 0.0;
};

namespace TownSchedule
{
	// Duree estimee du trajet entre deux lieux, en secondes (0 si c'est le meme endroit).
	VOXELTOWNLIFEMODULE_API int32 TravelSeconds(const FTownPopulation& Pop, int32 FromPlace, int32 ToPlace);
	// Journee d'un habitant. DayIndex = secondes de jeu / 86 400, arrondi vers le bas.
	VOXELTOWNLIFEMODULE_API void BuildDay(const FTownPopulation& Pop, int32 Resident, int64 DayIndex, FTownDay& Out);
	// Ou il est a GameSeconds (secondes de jeu, avec fraction, de l'horloge du monde).
	VOXELTOWNLIFEMODULE_API FTownWhere WhereAt(const FTownPopulation& Pop, int32 Resident, double GameSeconds);
	VOXELTOWNLIFEMODULE_API FString FormatClock(int32 SecondsOfDay);   // "07:45"
}
