#include "Weather/WeatherBolt.h"

#include "Math/RandomStream.h"

namespace WeatherBoltDetail
{
	/**
	 * Chemin brise de A a B par subdivisions successives : chaque milieu est deplace de cote d'une quantite
	 * aleatoire, divisee par deux a chaque niveau (deplacement du point milieu). Levels niveaux = 2^Levels segments.
	 * Le deplacement est horizontal : un eclair zigzague de cote mais descend toujours.
	 */
	void Subdivide(FRandomStream& Rng, const FVector& A, const FVector& B, int32 Levels, float DisplaceCm, TArray<FVector>& OutPoints)
	{
		OutPoints.Reset();
		OutPoints.Add(A);
		OutPoints.Add(B);
		float Amp = DisplaceCm;
		for (int32 L = 0; L < Levels; ++L)
		{
			TArray<FVector> Next;
			Next.Reserve(OutPoints.Num() * 2);
			for (int32 K = 0; K + 1 < OutPoints.Num(); ++K)
			{
				const FVector Mid = 0.5 * (OutPoints[K] + OutPoints[K + 1]);
				const FVector Side(Rng.FRandRange(-1.0f, 1.0f), Rng.FRandRange(-1.0f, 1.0f), 0.0f);
				Next.Add(OutPoints[K]);
				Next.Add(Mid + Side * Amp);
			}
			Next.Add(OutPoints.Last());
			OutPoints = MoveTemp(Next);
			Amp *= 0.5f;
		}
	}

	/** Ajoute un ruban le long des points : un quadrilatere par segment, tourne vers la camera. */
	void AddRibbon(const TArray<FVector>& Points, const FVector& Origin, const FVector& ViewPos, float WidthCm, float Alpha, FWeatherBoltGeometry& Out)
	{
		const FLinearColor Color(1.0f, 1.0f, 1.0f, Alpha);
		for (int32 K = 0; K + 1 < Points.Num(); ++K)
		{
			const FVector P0 = Points[K];
			const FVector P1 = Points[K + 1];
			// Cote du ruban : perpendiculaire au segment ET a la direction de vue -> le ruban fait face a la camera.
			FVector Side = FVector::CrossProduct(P1 - P0, 0.5 * (P0 + P1) - ViewPos).GetSafeNormal();
			if (Side.IsNearlyZero())
			{
				Side = FVector(1.0, 0.0, 0.0);
			}
			Side *= 0.5 * WidthCm;
			const int32 Base = Out.Vertices.Num();
			Out.Vertices.Add(P0 - Side - Origin);
			Out.Vertices.Add(P0 + Side - Origin);
			Out.Vertices.Add(P1 - Side - Origin);
			Out.Vertices.Add(P1 + Side - Origin);
			for (int32 V = 0; V < 4; ++V)
			{
				Out.Colors.Add(Color);
			}
			// Deux triangles ; le materiau est a deux faces, l'ordre des sommets n'importe pas.
			Out.Triangles.Append({ Base, Base + 1, Base + 2, Base + 2, Base + 1, Base + 3 });
		}
	}
}

void WeatherBolt::Build(uint16 Seed, const FVector& Top, const FVector& Bottom, const FVector& ViewPos, float WidthCm, FWeatherBoltGeometry& Out)
{
	using namespace WeatherBoltDetail;
	Out = FWeatherBoltGeometry();
	FRandomStream Rng((int32)Seed * 7919 + 17);
	const float HeightCm = (float)FVector::Dist(Top, Bottom);

	// Tronc : 64 segments, ecart lateral de l'ordre de 8 % de la hauteur.
	TArray<FVector> Trunk;
	Subdivide(Rng, Top, Bottom, 6, 0.08f * HeightCm, Trunk);
	AddRibbon(Trunk, Bottom, ViewPos, WidthCm, 1.0f, Out);

	// Branches : 3 a 6, partant du tiers haut et du milieu du tronc, vers le bas et de cote, plus fines.
	const int32 NumBranches = Rng.RandRange(3, 6);
	TArray<FVector> Branch;
	for (int32 B = 0; B < NumBranches; ++B)
	{
		const int32 From = Rng.RandRange(Trunk.Num() / 6, Trunk.Num() * 2 / 3);
		const float Length = Rng.FRandRange(0.12f, 0.3f) * HeightCm;
		const FVector Dir = FVector(Rng.FRandRange(-1.0f, 1.0f), Rng.FRandRange(-1.0f, 1.0f), -1.2f).GetSafeNormal();
		Subdivide(Rng, Trunk[From], Trunk[From] + Dir * Length, 4, 0.1f * Length, Branch);
		AddRibbon(Branch, Bottom, ViewPos, 0.5f * WidthCm, 0.45f, Out);
	}
}

float WeatherBolt::Envelope(uint16 Seed, float AgeSeconds)
{
	if (AgeSeconds < 0.0f || AgeSeconds > LifeSeconds)
	{
		return 0.0f;
	}
	FRandomStream Rng((int32)Seed * 104729 + 3);
	const int32 Strokes = Rng.RandRange(2, 4);
	float Value = 0.0f;
	float Start = 0.0f;
	for (int32 S = 0; S < Strokes; ++S)
	{
		// Chaque arc en retour : montee immediate, extinction en 40 ms ; les suivants plus faibles.
		const float Strength = S == 0 ? 1.0f : Rng.FRandRange(0.35f, 0.8f);
		const float T = AgeSeconds - Start;
		if (T >= 0.0f)
		{
			Value = FMath::Max(Value, Strength * FMath::Exp(-T / 0.04f));
		}
		Start += Rng.FRandRange(0.05f, 0.14f);
	}
	return FMath::Clamp(Value, 0.0f, 1.0f);
}
