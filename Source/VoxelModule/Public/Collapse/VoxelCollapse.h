#pragma once

#include "CoreMinimal.h"

// Effondrement : calcul pur, en entiers, sans UObject ni horloge. Memes entrees = meme resultat sur toute machine.
// Deux ecritures derriere une seule interface : FCollapseReference et FCollapseMine (Voxel.Collapse.Impl 0|1).

/** Reglages. Resistance = metres de matiere portes par un metre carre d'appui. */
struct VOXELMODULE_API FCollapseRules
{
	bool  bEnabled = true;
	int32 StoneM = 60;
	int32 EarthM = 12;
	int32 WoodM = 40;
	int32 RubbleM = 6;
	int32 MaxCells = 4000000;       // par recherche
	int32 SmallHoleVox = 50;        // jusqu'a 5 m : cellule d'un voxel
	int32 MediumHoleVox = 300;      // jusqu'a 30 m : cellule de 50 cm ; au-dela, 2 m
	int32 SplitPieceVox = 200000;   // un morceau de plus de 200 m3 est coupe en deux
	int32 MaxPiecesPerPart = 8;
	int32 SlopeNum = 7;             // pente de 35 degres : 7 de haut pour 10 de large
	int32 SlopeDen = 10;

	int32 ResistanceM(uint8 Material) const;
	static uint8 RubbleOf(uint8 Material);
};

/** Une boite de cellules. Mat : 0 = vide. Bord : toucher la boite = tenu. */
struct VOXELMODULE_API FCollapseGrid
{
	FIntVector    MinVoxel = FIntVector::ZeroValue;
	FIntVector    Size = FIntVector::ZeroValue;     // en cellules
	int32         CellVox = 1;
	int32         VoxelCm = 10;
	TArray<uint8> Mat;
	TArray<uint8> Closed;                           // par colonne (vide = aucune) : 1 = hors de la bande etudiee, tenu

	void  Init(const FIntVector& InMin, const FIntVector& InSize, int32 InCellVox, int32 InVoxelCm);
	int64 Num() const { return (int64)Size.X * Size.Y * Size.Z; }
	int32 At(int32 X, int32 Y, int32 Z) const { return X + Size.X * (Y + Size.Y * Z); }
	bool  Inside(int32 X, int32 Y, int32 Z) const { return X >= 0 && Y >= 0 && Z >= 0 && X < Size.X && Y < Size.Y && Z < Size.Z; }
};

/** Pour chaque cellule : tient ou cede. MarginPerMille = plus petit appui / charge rencontre parmi ce qui tient. */
struct VOXELMODULE_API FCollapseSupport
{
	TArray<uint8> Falls;
	int32 Fallen = 0;
	int32 MarginPerMille = MAX_int32;
};

/** Un gros bloc qui tombe : seulement pour l'image et la collision en boite. */
struct VOXELMODULE_API FCollapsePiece
{
	FIntVector Min = FIntVector::ZeroValue;         // voxels du monde, bornes incluses
	FIntVector Max = FIntVector::ZeroValue;
	int32      Voxels = 0;
	int32      DropVox = 0;                         // hauteur de chute jusqu'aux gravats
	uint8      Material = 0;                        // le plus frequent
	TArray<int32> Cells;                            // indices dans la grille
	// Pour l'image : sa forme, 96 cases de cote au plus.
	TArray<uint8> Shape;
	FIntVector    ShapeSize = FIntVector::ZeroValue;
	int32         ShapeVox = 1;
};

/** Suite verticale d'un meme materiau. */
struct VOXELMODULE_API FVoxelRun
{
	int32 Z = 0;
	int32 Count = 0;
	uint8 Material = 0;
};

/** Le resultat en voxels : valeurs absolues. C'est lui qui est sauve. */
struct VOXELMODULE_API FVoxelPatch
{
	FIntVector        Min = FIntVector::ZeroValue;
	FIntVector        Max = FIntVector(-1, -1, -1);
	TArray<int32>     First;                        // par colonne (x + y * largeur), Num = colonnes + 1
	TArray<FVoxelRun> Runs;

	bool   IsEmpty() const { return Runs.Num() == 0; }
	int32  Width() const { return Max.X - Min.X + 1; }
	bool   Find(int32 X, int32 Y, int32 Z, uint8& OutMaterial) const;
	void   ApplyColumn(int32 X, int32 Y, int32 ZMin, int32 Step, int32 Count, uint8* Mats, int32 Stride = 1) const;
	uint32 Checksum() const;
	void   Serialize(FArchive& Ar);
	int32  CountSolid() const;
	/** Construit les colonnes. Les suites arrivent triees par (colonne, Z). */
	void   Build(const FIntVector& InMin, const FIntVector& InMax, const TArray<TPair<int32, FVoxelRun>>& Sorted);
};

/** Le sol sous les gravats : hauteur du premier vide de chaque colonne (MIN_int32 = colonne interdite). */
struct VOXELMODULE_API FCollapseFloor
{
	FIntPoint     Min = FIntPoint::ZeroValue;
	FIntPoint     Size = FIntPoint::ZeroValue;
	TArray<int32> Top;                              // premier vide
	TArray<int32> Ceil;                             // premier plein encore debout au-dessus (MAX_int32 = ciel)
	int32 At(int32 X, int32 Y) const { return X + Size.X * Y; }
};

class VOXELMODULE_API IVoxelCollapse
{
public:
	virtual ~IVoxelCollapse() = default;
	/** Quelles cellules cedent ? Balayage du haut vers le bas. */
	virtual void BuildSupport(const FCollapseGrid& Grid, const FCollapseRules& Rules, FCollapseSupport& Out) const = 0;
	/** Seulement ce que ce trou vient de detacher : cede apres et tenait avant. */
	virtual int32 FindFalling(const FCollapseGrid& Before, const FCollapseGrid& After, const FCollapseRules& Rules, TArray<uint8>& OutFalls) const = 0;
	/** Coupe ce qui tombe en quelques gros blocs. CutsZ : etages, en voxels du monde. */
	virtual void SplitPieces(const FCollapseGrid& Grid, const TArray<uint8>& Falls, const TArray<int32>& CutsZ, const FCollapseRules& Rules, TArray<FCollapsePiece>& Out) const = 0;
	/** Chute droite puis etalement. Un voxel tombe = un voxel pose. Floor est mis a jour.
	 *  Out : l'air laisse et les gravats. Rend le nombre de voxels sans place (0 attendu). */
	virtual int32 PlaceRubble(const FVoxelPatch& Falling, const FCollapseRules& Rules, FCollapseFloor& Floor, FVoxelPatch& Out) const = 0;
	/** Hauteur de gravats, en voxels, au-dessus de quelqu'un debout ici. 0 = il n'est pas pris. Un tas qui commence plus haut que sa tete ne compte pas. */
	virtual int32 BuriedDepth(const FVoxelPatch& Patch, const FIntVector& Feet) const = 0;
};

namespace VoxelCollapse
{
	constexpr int32 PersonVox = 17;                 // quelqu'un debout
	constexpr int32 AlgorithmVersion = 1;           // a monter des qu'un resultat change
	VOXELMODULE_API const IVoxelCollapse& Reference();
	VOXELMODULE_API const IVoxelCollapse& Mine();
	VOXELMODULE_API const IVoxelCollapse& Current();   // Voxel.Collapse.Impl
}
