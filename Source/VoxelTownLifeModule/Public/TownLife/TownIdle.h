#pragma once

#include "CoreMinimal.h"
#include "TownLife/TownPopulation.h"

struct FSettlementPlan;

// =====================================================================
//  VIE DES VILLES, phase 7 : ce que fait un habitant ARRETE a un lieu (garde qui fait sa ronde, paysan qui change de
//  rang, client qui va d'etal en etal, enfants qui se poursuivent, voisins qui discutent).
//
//  Comme l'emploi du temps, c'est une FONCTION PURE du temps : aucun etat, donc la meme chose sur toutes les machines,
//  sans rien s'envoyer. Deux temps :
//   1) BuildSpots : les points ou il peut se tenir a ce lieu (hors des murs). Calcule une fois, puis garde par la foule.
//   2) Evaluate   : ou il est parmi ces points a cet instant, et vers ou il regarde. Appele a chaque image.
//
//  Le temps ici est le temps REEL (secondes de jeu / rythme de l'horloge), comme la marche : un geste dure quelques
//  secondes a l'ecran, quel que soit le rythme du monde.
// =====================================================================

enum class ETownIdleStyle : uint8
{
	Stand,    // reste sur place, change parfois de direction
	Wander,   // va d'un point a un autre (paysan, client du marche, marchand autour de son etal)
	Beat,     // fait les cent pas entre deux points (garde)
	Chase,    // court en boucle avec ses freres et soeurs (enfant)
	Talk,     // debout en cercle, regarde les autres (terrasse de taverne, veillee)
};

struct FTownIdleSpots
{
	ETownIdleStyle Style = ETownIdleStyle::Stand;
	TArray<FVector2D, TInlineAllocator<6>> Points;   // cm, monde
	FVector2D Center = FVector2D::ZeroVector;        // cm : milieu du lieu (l'etal, le cercle, le centre du jeu)
	bool bFaceCenter = false;                        // Wander : a l'arret, regarde le milieu (un client regarde l'etal)
	float PeriodS = 20.f;                            // duree d'un cycle : une etape (Wander), une pause (Beat), un regard
	float PhaseS = 0.f;                              // decalage propre a l'habitant : la foule ne bouge pas a l'unisson
	float SpeedCmS = 100.f;                          // vitesse de ses deplacements sur place
	float LoopCm = 200.f;                            // Chase : demi-grand axe de la boucle
	uint32 Seed = 0;
};

struct FTownIdlePose
{
	FVector2D Cm = FVector2D::ZeroVector;
	float Yaw = 0.f;
	float SpeedCmS = 0.f;   // 0 : arrete
};

namespace TownIdle
{
	// bTalk : il est la pour parler (taverne, veillee), quel que soit son metier.
	VOXELTOWNLIFEMODULE_API FTownIdleSpots BuildSpots(const FTownPopulation& Pop, const FSettlementPlan& Plan, double VoxCm,
		int32 Resident, int32 Place, bool bTalk);
	VOXELTOWNLIFEMODULE_API FTownIdlePose Evaluate(const FTownIdleSpots& Spots, double RealSeconds);

	// Vrai si l'on peut se tenir la : aucun batiment a moins de MarginCm.
	VOXELTOWNLIFEMODULE_API bool IsOutside(const FSettlementPlan& Plan, double VoxCm, const FVector2D& Cm, double MarginCm = 30.0);
	// Vrai si l'on peut aller d'un point a l'autre en ligne droite sans traverser un batiment. SkipEndCm : on ne regarde
	// pas les derniers centimetres (arrivee devant une porte, forcement contre la facade).
	VOXELTOWNLIFEMODULE_API bool IsClearLine(const FSettlementPlan& Plan, double VoxCm, const FVector2D& A, const FVector2D& B, double SkipEndCm = 0.0);
}
