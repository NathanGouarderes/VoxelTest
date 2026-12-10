#include "FSweTile.h"

DEFINE_LOG_CATEGORY_STATIC(LogSweTile, Log, All);

void FSweTile::Init(int32 InN, float InCellM, double InBaseZM)
{
	// Parametres invalides : on corrige et on previent, plutot que de garder l'ancien etat.
	// !(InCellM >= 0.01f) attrape aussi NaN (toute comparaison avec NaN est fausse).
	if (InN < 2 || !(InCellM >= 0.01f))
	{
		UE_LOG(LogSweTile, Warning, TEXT("Init : parametres corriges (N = %d, CellM = %f)"), InN, InCellM);
	}

	// Au moins 2 cellules, sinon aucun voisin donc aucun flux.
	N = FMath::Max(InN, 2);
	// Au moins 1 cm : SubStep divise par CellM * CellM.
	CellM = FMath::Max(InCellM, 0.01f);
	BaseZM = InBaseZM;

	const int32 Count = N * N;

	// TArray::Init remplit TOUS les elements.
	// SetNumZeroed ne remettrait a zero que les elements ajoutes : l'eau d'un test precedent resterait.
	Bed.Init(0.0f, Count);
	Depth.Init(0.0f, Count);
	FluxXP.Init(0.0f, Count);
	FluxXN.Init(0.0f, Count);
	FluxYP.Init(0.0f, Count);
	FluxYN.Init(0.0f, Count);

	// Une tuile re-initialisee doit etre identique a une tuile neuve.
	// Reset garde l'allocation (pas de liberation/reallocation).
	Sources.Reset();
	Accumulator = 0.0;
	LastMaxDepth = 0.0f;
	AddedM3 = 0.0;
	ClampedM3 = 0.0;
}

void FSweTile::AddSource(int32 X, int32 Y, float FlowM3s)
{
	// Test de bornes sur X et Y separement : (130, 0) donnerait l'indice 130,
	// valide mais qui correspond a la cellule (2, 1).
	if (X < 0 || X >= N || Y < 0 || Y >= N)
	{
		UE_LOG(LogSweTile, Warning, TEXT("AddSource hors tuile : (%d, %d), N = %d"), X, Y, N);
		return;
	}

	// Refuse 0, les negatifs (un debit negatif contournerait le facteur K) et NaN.
	if (!(FlowM3s > 0.0f))
	{
		return;
	}

	const int32 I = Index(X, Y);

	// Deux sources sur la meme cellule : on additionne les debits.
	FSweSource* Existing = Sources.FindByPredicate([I](const FSweSource& S) { return S.Cell == I; });
	if (Existing != nullptr)
	{
		Existing->FlowM3s += FlowM3s;
		return;
	}

	Sources.Add(FSweSource{ I, FlowM3s });
}

void FSweTile::ClearSources()
{
	Sources.Reset();
}

double FSweTile::TotalVolumeM3() const
{
	double SumDepth = 0;
	for (float D : Depth)
	{
		SumDepth += (double)D;
	}
	return SumDepth * (double)CellM * (double)CellM;
}