#pragma once

#include "CoreMinimal.h"
#include "Sim/SimDailyLife.h"

struct FSimWorld;

// =====================================================================
//  IA PAR UTILITE (doc "IA emergente", phase B)
//
//  Chaque action possible recoit un score entre 0 et 1, calcule a partir de plusieurs CONSIDERATIONS.
//  Chaque consideration = une entree (faim, fatigue, heure...) passee dans une COURBE DE REPONSE.
//  Les considerations se MULTIPLIENT : une seule a zero tue l'action (un veto). Une correction
//  (Dave Mark) compense le nombre de facteurs, sinon une action a 4 considerations perdrait toujours
//  contre une action a 1.
//  Ensuite : poids de PERSONNALITE, bonus d'INERTIE pour l'activite qu'on vient de faire, et tirage
//  pondere parmi les MEILLEURES (pas toujours la premiere : sinon tous les forgerons font pareil).
//
//  Tout est en ENTIERS, en pour mille (0..1000) : meme resultat sur toutes les machines.
//  Aucun emploi du temps n'est ecrit : la routine jour/nuit EMERGE de la fatigue et de la lumiere.
// =====================================================================

namespace SimUtility
{
	constexpr int32 One = 1000;                          // 1,0 en pour mille

	// ---------- Courbes de reponse : entree 0..1000 -> sortie 0..1000 ----------
	inline int32 Linear(int32 X)        { return FMath::Clamp(X, 0, One); }
	inline int32 Inverse(int32 X)       { return One - Linear(X); }
	inline int32 Quadratic(int32 X)     { const int64 C = Linear(X); return (int32)(C * C / One); }          // lent puis rapide
	inline int32 InvQuadratic(int32 X)  { return One - Quadratic(X); }                                      // reste haut longtemps
	inline int32 SmoothStep(int32 X)                                                                       // en S (proche d'une logistique)
	{
		const int64 C = Linear(X);
		return (int32)((3 * C * C * One - 2 * C * C * C) / (int64(One) * One));
	}
	/** Rampe de A (sortie 0) a B (sortie 1000), bornee. A > B donne une rampe descendante. */
	inline int32 Ramp(int32 X, int32 A, int32 B)
	{
		if (A == B) { return X >= B ? One : 0; }
		return Linear((int32)((int64)(X - A) * One / (B - A)));
	}

	/** Lumiere du jour selon l'heure (0 la nuit, 1000 en plein jour). Un FAIT du monde, pas un horaire. */
	VOXELAISIMULATIONMODULE_API int32 Daylight(FSimTime TimeOfDaySeconds);
	/** Combinaison multiplicative avec correction du nombre de facteurs (Game AI Pro, ch. 9). */
	VOXELAISIMULATIONMODULE_API int32 Combine(const int32* Considerations, int32 Count);
	/** Poids de personnalite : axe -100..+100 -> 0,6 .. 1,4 (en pour mille). */
	inline int32 PersonalityWeight(int8 Axis) { return One + int32(Axis) * 4; }
}

// Les reglages (inertie, part des meilleurs...) sont dans FDailyLifeRules (SimDailyLife.h).

/** Choisit l'activite suivante par utilite. Ecrit le tableau des scores dans World.DecisionLog si demande. */
VOXELAISIMULATIONMODULE_API FSimActivityChoice ChooseActivityByUtility(FSimWorld& World, const FNpcRecord& Record, FSimRandom& Rng);
