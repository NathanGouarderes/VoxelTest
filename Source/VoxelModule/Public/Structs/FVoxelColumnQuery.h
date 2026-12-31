#pragma once

#include "CoreMinimal.h"
#include "FVoxelBrushIndex.h"
#include "Collapse/VoxelCollapse.h"

/**
 * Sol analytique : briques pures (aucun UObject, aucun etat), testables hors du moteur.
 * Une colonne = les voxels (X, Y, Z) pour Z dans [ZMin, ZMin + Count[. Mats[i] = materiau de Z = ZMin + i.
 */
namespace VoxelColumn
{
    /**
     * Applique a une colonne les pinceaux deja selectionnes (indices en ordre de Seq croissant) :
     * le dernier qui contient un voxel gagne. MEME test entier que ApplyBrushOp : dx2 + dy2 + dz2 <= R2.
     */
    inline void ApplyBrushOps(const FVoxelBrushIndex& Index, const TArray<int32>& OpIndices,
        int32 X, int32 Y, int32 ZMin, int32 Count, uint8* Mats)
    {
        for (const int32 OpIndex : OpIndices)
        {
            const FVoxelBrushOp& Op = Index.GetOp(OpIndex);
            if (Op.Type == EVoxelBrushType::Patch)
            {
                if (Op.Patch.IsValid()) { Op.Patch->ApplyColumn(X, Y, ZMin, 1, Count, Mats); }   // [Effondrement]
                continue;
            }
            const int64 R = FMath::Max<int64>(Op.RadiusVoxels, 0);
            const int64 DX = (int64)X - Op.CenterVoxel.X;
            const int64 DY = (int64)Y - Op.CenterVoxel.Y;
            const int64 Rem = R * R - DX * DX - DY * DY;   // place laissee a dz2
            if (Rem < 0)
            {
                continue;   // la colonne passe a cote de la sphere
            }
            // Seuls les Z de [C.Z - R, C.Z + R] peuvent etre dedans : on borne la boucle.
            const int64 Lo = FMath::Max<int64>((int64)Op.CenterVoxel.Z - R, (int64)ZMin);
            const int64 Hi = FMath::Min<int64>((int64)Op.CenterVoxel.Z + R, (int64)ZMin + Count - 1);
            for (int64 Z = Lo; Z <= Hi; ++Z)
            {
                const int64 DZ = Z - Op.CenterVoxel.Z;
                if (DZ * DZ <= Rem)
                {
                    Mats[Z - ZMin] = Op.MaterialId;
                }
            }
        }
    }

    /**
     * Cherche le sol a partir de l'indice StartIdx :
     *  - voxel de depart PLEIN : on monte jusqu'au premier air (au plus MaxUp cases) ; le sol est juste dessous ;
     *  - voxel de depart VIDE  : on descend jusqu'au premier plein (au plus MaxDown cases).
     * OutTopIdx = indice du voxel plein dont le DESSUS est le sol. bOutStartSolid dit d'ou on partait.
     */
    inline bool FindTopSolid(const uint8* Mats, int32 Count, int32 StartIdx, int32 MaxUp, int32 MaxDown,
        int32& OutTopIdx, bool& bOutStartSolid)
    {
        bOutStartSolid = false;
        if (StartIdx < 0 || StartIdx >= Count)
        {
            return false;
        }
        bOutStartSolid = (Mats[StartIdx] != 0);
        if (bOutStartSolid)
        {
            for (int32 K = 1; K <= MaxUp && StartIdx + K < Count; ++K)
            {
                if (Mats[StartIdx + K] == 0)
                {
                    OutTopIdx = StartIdx + K - 1;
                    return true;
                }
            }
            return false;   // enterre plus profond que MaxUp
        }
        for (int32 K = 1; K <= MaxDown && StartIdx - K >= 0; ++K)
        {
            if (Mats[StartIdx - K] != 0)
            {
                OutTopIdx = StartIdx - K;
                return true;
            }
        }
        return false;       // aucun sol a moins de MaxDown
    }
}
