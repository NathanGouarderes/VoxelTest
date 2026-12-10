#pragma once

#include "CoreMinimal.h"

// Source d'eau persistante : son debit est applique a chaque sous-pas,
// jusqu'a ce qu'on la retire.
struct FSweSource
{
	int32 Cell = INDEX_NONE;   // indice 1D de la cellule (X + Y * N)
	float FlowM3s = 0.0f;      // debit en m3/s, toujours > 0
};

// Tuile d'eau peu profonde (schema des tuyaux virtuels). C++ pur : ni UObject, ni monde.
// Grille 2D de N x N colonnes, stockee ligne par ligne (indice X + Y * N).
// Unites internes : m, m3/s, s. Aucune conversion voxel/cm ici.
struct VOXELHYDROMODULE_API FSweTile
{
	// --- Parametres de grille ---
	int32 N = 128;            // cellules par cote
	float CellM = 0.2f;       // cote d'une cellule en m (2 voxels)
	double BaseZM = 0.0;      // altitude monde du zero de la tuile, en m

	// --- Grille : N * N elements chacun ---
	TArray<float> Bed;        // fond en m, RELATIF a BaseZM
	TArray<float> Depth;      // hauteur d'eau en m, >= 0
	TArray<float> FluxXP;     // debit sortant vers +X, en m3/s, >= 0
	TArray<float> FluxXN;     // debit sortant vers -X
	TArray<float> FluxYP;     // debit sortant vers +Y
	TArray<float> FluxYN;     // debit sortant vers -Y

	// --- Etat de simulation ---
	TArray<FSweSource> Sources;
	float FrictionPerS = 0.5f;   // amortissement des flux, en 1/s (reglage, pas un etat)
	double Accumulator = 0.0;    // temps pas encore simule, en s
	float LastMaxDepth = 0.0f;   // profondeur max du dernier sous-pas, en m (pour la CFL)

	// --- Bilans ---
	double AddedM3 = 0.0;        // volume injecte par les sources
	double ClampedM3 = 0.0;      // volume perdu en ramenant des profondeurs negatives a 0

	// Inline dans le header : appelee dans les boucles chaudes, y compris depuis d'autres modules.
	FORCEINLINE int32 Index(int32 X, int32 Y) const { return X + Y * N; }

	void Init(int32 InN, float InCellM, double InBaseZM);
	void AddSource(int32 X, int32 Y, float FlowM3s);
	void ClearSources();
	void Advance(double FrameDt);
	void SubStep(float Dt);
	double TotalVolumeM3() const;
};