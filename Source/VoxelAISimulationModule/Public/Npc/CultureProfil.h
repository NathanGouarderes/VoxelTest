#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"

// Profil statistique d'une culture. Plus tard : un Data Asset par culture.
// Heritabilites en pour mille (entiers) : 800 = 0,8.
struct FCultureProfile
{
	// --- Taille adulte ---
	int32 MeanHeightCm[(int32)ENpcSex::Count] = { 165, 178 };    // indice = ENpcSex : Female, Male
	int32 HeightSigmaCm              = 7;                         // ecart-type dans la population
	int32 HeightHeritabilityPerMille = 800;
	int32 MinHeightCm                = 140;                       // bornes de securite
	int32 MaxHeightCm                = 215;

	// --- Personnalite (axes de -100 a +100) ---
	int8  PersonalityMean[(int32)EPersonalityAxis::Count] = {};  // 0 partout : culture "neutre"
	int32 PersonalitySigma                = 30;
	int32 PersonalityHeritabilityPerMille = 400;

	// --- Passions (poids de 0 a 255) ---
	int32 InterestMean                 = 128;
	int32 InterestSigma                = 50;
	int32 InterestHeritabilityPerMille = 300;
};