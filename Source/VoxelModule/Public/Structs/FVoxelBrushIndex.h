#pragma once

#include "CoreMinimal.h"
#include "FChunkEditLayer.h"        // FVoxelBrushOp

/** Cle d'une cellule de la grille : niveau de grille + coordonnees de la cellule a ce niveau. */
struct FVoxelBrushCellKey
{
    FIntVector Cell = FIntVector::ZeroValue;
    int32      Level = 0;

    FVoxelBrushCellKey() = default;
    FVoxelBrushCellKey(int32 InLevel, const FIntVector& InCell) : Cell(InCell), Level(InLevel) {}

    bool operator==(const FVoxelBrushCellKey& Other) const
    {
        return Level == Other.Level && Cell == Other.Cell;
    }

    friend uint32 GetTypeHash(const FVoxelBrushCellKey& Key)
    {
        return HashCombine(GetTypeHash(Key.Cell), ::GetTypeHash(Key.Level));
    }
};

/**
 * Index spatial des pinceaux : la SOURCE DE VERITE des pinceaux, une seule copie par pinceau.
 *
 * Avant, chaque pinceau etait copie dans le calque de CHAQUE chunk de sa boite englobante :
 * un cratere de 1 km de rayon touchait (20 000 / 32)^3 = 244 millions de chunks.
 *
 * Grille hierarchique : un pinceau de diametre D est range au niveau g dont la cellule
 * (32 << g voxels) est >= D. Il occupe donc au plus 2 x 2 x 2 cellules, quelle que soit sa taille.
 * Une requete parcourt, a chaque niveau utilise, soit les cellules de sa boite, soit la liste des
 * pinceaux du niveau si c'est moins cher : le cout reste borne pour une petite comme une enorme boite.
 *
 * Objet pur, sans UObject. Lecture concurrente sure tant que personne n'ecrit :
 * le manager le partage en copie-sur-ecriture (les builds en vol gardent leur instantane).
 */
class VOXELMODULE_API FVoxelBrushIndex
{
public:
    static constexpr int32 BaseCellVoxels = 32;   // cellule du niveau 0 (= un chunk LOD0)
    static constexpr int32 MaxGridLevels = 28;    // 32 << 27 = 2^32 voxels : couvre tout rayon int32

    /** Ajoute un pinceau. Faux si ce Seq est deja connu (jamais deux fois le meme pinceau). */
    bool Add(const FVoxelBrushOp& Op);

    int32 Num() const { return Ops.Num(); }
    const FVoxelBrushOp& GetOp(int32 Index) const { return Ops[Index]; }

    /** Pinceaux dont la BOITE [C-R, C+R] touche la boite [Min, Max] (voxels LOD0, bornes incluses).
     *  Test conservatif (boite contre boite). Sortie : indices sans doublon, en ordre de Seq croissant,
     *  c'est-a-dire l'ordre d'application (le dernier gagne). */
    void QueryBox(const int64 Min[3], const int64 Max[3], TArray<int32>& OutIndices) const;

    /** Vrai si au moins un pinceau touche la boite. bAdditiveOnly : seulement ceux qui AJOUTENT de la matiere. */
    bool AnyInBox(const int64 Min[3], const int64 Max[3], bool bAdditiveOnly) const;

    /** Boite du pinceau contre boite : le test de QueryBox (et de FClipmapChunkGen::BrushOverlapsChunk). */
    static bool BoxTouchesBox(const FVoxelBrushOp& Op, const int64 Min[3], const int64 Max[3]);

    /** Sphere du pinceau contre boite : le test exact d'ApplyBrushOp (dx2 + dy2 + dz2 <= R2). */
    static bool SphereTouchesBox(const FVoxelBrushOp& Op, const int64 Min[3], const int64 Max[3]);

private:
    static int32 LevelForRadius(int64 Radius);

    /** Appelle Visit(Index) pour chaque candidat (peut repeter un index). Visit renvoie vrai pour arreter. */
    template<typename FVisit>
    bool VisitCandidates(const int64 Min[3], const int64 Max[3], FVisit&& Visit) const;

    TArray<FVoxelBrushOp> Ops;                                // ordre d'arrivee (pas forcement de Seq)
    TSet<int32> KnownSeqs;
    TMap<FVoxelBrushCellKey, TArray<int32>> Cells;            // cellule -> indices dans Ops
    TArray<int32> LevelOps[MaxGridLevels];                    // niveau -> indices dans Ops
};
