#pragma once

#include "CoreMinimal.h"

// =====================================================================
//  Calcul pur d'un sous-pas de balancement (sans collision, sans UObject).
//  Utilise par UKiCharacterMovement::PhysSwing, et teste tel quel sur le banc d'essai.
// =====================================================================

struct FKiSwingTether
{
	FVector Pivot = FVector::ZeroVector;   // pivot ramene au centre de la capsule (Pivot - WristOffset)
	double MaxDistance = 0.0;              // longueur de toile disponible depuis ce pivot
};

struct FKiSwingParams
{
	double DragPerSecond = 0.02;       // fraction de vitesse perdue par seconde (frottement de l'air)
	double InputScale = 0.6;           // part de l'acceleration d'entree qui pousse le balancement
	double MaxSpeed = 6000.0;          // cm/s
	double MaxCorrectionSpeed = 1000.0;// cm/s : vitesse max a laquelle une toile raccourcie ramene le personnage
	int32 Iterations = 6;
};

namespace KiSwing
{
	/**
	 * Fait avancer la vitesse (gravite, entree, frottement, plafond) puis projette la position
	 * predite dans la sphere de chaque toile. OutCorrectionCm[t] (optionnel) recoit la longueur
	 * de correction de la toile t : tension = masse * correction / SubDt^2.
	 */
	inline FVector PredictSubstep(const FVector& Old, FVector& Velocity, const FVector& Gravity, const FVector& InputAccel,
		const FKiSwingTether* Tethers, int32 NumTethers, const FKiSwingParams& P, double SubDt, double* OutCorrectionCm)
	{
		Velocity += Gravity * SubDt;

		// Entree du joueur : seule la composante TANGENTE a la toile compte. Pousser vers l'ancre ou
		// s'en eloigner ne fait que tirer sur la toile ; pousser le long de l'arc fait prendre de l'elan.
		FVector Input = InputAccel * P.InputScale;
		if (NumTethers > 0)
		{
			FVector RopeDir = FVector::ZeroVector;
			for (int32 t = 0; t < NumTethers; ++t)
			{
				RopeDir += (Old - Tethers[t].Pivot).GetSafeNormal();
			}
			RopeDir = RopeDir.GetSafeNormal();
			if (!RopeDir.IsNearlyZero())
			{
				Input -= FVector::DotProduct(Input, RopeDir) * RopeDir;
			}
		}
		Velocity += Input * SubDt;
		Velocity *= FMath::Pow(FMath::Clamp(1.0 - P.DragPerSecond, 0.0, 1.0), SubDt);

		const double SpeedSq = Velocity.SizeSquared();
		if (SpeedSq > P.MaxSpeed * P.MaxSpeed && SpeedSq > KINDA_SMALL_NUMBER)
		{
			Velocity *= P.MaxSpeed / FMath::Sqrt(SpeedSq);
		}

		FVector Predicted = Old + Velocity * SubDt;

		for (int32 t = 0; t < NumTethers; ++t)
		{
			if (OutCorrectionCm)
			{
				OutCorrectionCm[t] = 0.0;
			}
		}

		for (int32 It = 0; It < FMath::Max(1, P.Iterations); ++It)
		{
			for (int32 t = 0; t < NumTethers; ++t)
			{
				const FKiSwingTether& Tether = Tethers[t];
				// Toile raccourcie (molette, evitement du sol) : le rayon ne retrecit que de
				// MaxCorrectionSpeed par seconde, sinon le personnage serait teleporte vers l'ancre.
				const double DistAtStart = FVector::Dist(Old, Tether.Pivot);
				const double AllowedRadius = FMath::Max(Tether.MaxDistance, DistAtStart - P.MaxCorrectionSpeed * SubDt);

				const FVector FromPivot = Predicted - Tether.Pivot;
				const double Dist = FromPivot.Size();
				if (Dist > AllowedRadius && Dist > KINDA_SMALL_NUMBER)
				{
					Predicted = Tether.Pivot + FromPivot / Dist * AllowedRadius;
					if (OutCorrectionCm)
					{
						OutCorrectionCm[t] += Dist - AllowedRadius;
					}
				}
			}
		}
		return Predicted;
	}
}
