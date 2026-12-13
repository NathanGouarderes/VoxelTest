#pragma once

#include "CoreMinimal.h"

/** Triangles d'un eclair, prets pour un UProceduralMeshComponent (positions relatives au point d'impact). */
struct FWeatherBoltGeometry
{
	TArray<FVector> Vertices;
	TArray<int32> Triangles;
	TArray<FLinearColor> Colors;   // a = 1 sur le tronc, 0,45 sur les branches (le materiau multiplie par a)
};

// =====================================================================
//  Forme d'un eclair : une fonction pure de sa graine. Deux machines qui recoivent le meme eclair
//  (meme graine, memes extremites) dessinent le meme trace.
// =====================================================================
namespace WeatherBolt
{
	/**
	 * Trace de Top (base du nuage) a Bottom (point d'impact), tous deux en cm du monde.
	 * ViewPos : position de la camera, pour tourner le ruban face a elle. WidthCm : largeur du tronc.
	 * Les sommets sont relatifs a Bottom : le composant est place a Bottom.
	 */
	void Build(uint16 Seed, const FVector& Top, const FVector& Bottom, const FVector& ViewPos, float WidthCm, FWeatherBoltGeometry& Out);

	/**
	 * Intensite de l'eclair (0..1) a AgeSeconds apres l'impact : 2 a 4 eclats tres brefs, le premier le plus fort,
	 * comme les arcs en retour d'un vrai eclair. Meme graine = meme scintillement.
	 */
	float Envelope(uint16 Seed, float AgeSeconds);

	/** Duree totale de l'eclair (s), au-dela de laquelle Envelope vaut 0. */
	constexpr float LifeSeconds = 0.6f;
}
