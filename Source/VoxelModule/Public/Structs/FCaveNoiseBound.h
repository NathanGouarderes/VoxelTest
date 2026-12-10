#pragma once

#include "CoreMinimal.h"

/**
 * Borne GARANTIE du bruit de grotte sur une boite : sert a PROUVER qu'un chunk ne contient aucune grotte.
 *
 * Pourquoi : un chunk sous la surface n'est invisible (aucune face) que s'il est plein. Sous la surface,
 * le generateur creuse une grotte la ou CaveNoiseAt(x, y, z) > CaveThreshold (FTerrainGenerator::IsSolidAtHeight).
 * Echantillonner quelques points ne prouve rien (une grotte peut passer entre deux points) : il faut une
 * BORNE SUPERIEURE du bruit sur toute la boite. Si cette borne est <= seuil, aucune grotte n'est possible.
 *
 * Methode : arithmetique d'intervalles sur la formule EXACTE du Perlin 3D de FastNoiseLite 1.1.1.
 *   Dans une cellule du reseau, bruit = 0.9649 * somme sur les 8 coins de  w_coin * (g_coin . d_coin)
 *   - w_coin = produit de s(t) ou 1 - s(t), s = fondu quintique, CROISSANT sur [0,1] -> intervalle exact ;
 *   - g . d est lineaire en la position -> intervalle exact ;
 *   - produit et somme d'intervalles -> intervalle qui CONTIENT toutes les valeurs (jamais moins).
 *   On croise avec une borne de Lipschitz (valeur au centre + pente max * demi-diagonale), et on
 *   subdivise la boite si la conclusion est indecise.
 *
 * ATTENTION, couplage : ce fichier reproduit le hachage et la table de gradients PRIVES de FastNoiseLite
 * (version 1.1.1). Si tu changes de version, de type de bruit, de fractale ou de rotation pour les grottes,
 * ce fichier doit suivre. Le banc de test compare chaque valeur a FastNoiseLite : il detecte tout ecart.
 */
namespace VoxelCaveBound
{
    /** Copie de FastNoiseLite::Lookup<float>::Gradients3D (v1.1.1), 64 gradients x 4 composantes. */
    inline const float* Gradients3D()
    {
        static const float G[256] =
        {
            0, 1, 1, 0,  0,-1, 1, 0,  0, 1,-1, 0,  0,-1,-1, 0,
            1, 0, 1, 0, -1, 0, 1, 0,  1, 0,-1, 0, -1, 0,-1, 0,
            1, 1, 0, 0, -1, 1, 0, 0,  1,-1, 0, 0, -1,-1, 0, 0,
            0, 1, 1, 0,  0,-1, 1, 0,  0, 1,-1, 0,  0,-1,-1, 0,
            1, 0, 1, 0, -1, 0, 1, 0,  1, 0,-1, 0, -1, 0,-1, 0,
            1, 1, 0, 0, -1, 1, 0, 0,  1,-1, 0, 0, -1,-1, 0, 0,
            0, 1, 1, 0,  0,-1, 1, 0,  0, 1,-1, 0,  0,-1,-1, 0,
            1, 0, 1, 0, -1, 0, 1, 0,  1, 0,-1, 0, -1, 0,-1, 0,
            1, 1, 0, 0, -1, 1, 0, 0,  1,-1, 0, 0, -1,-1, 0, 0,
            0, 1, 1, 0,  0,-1, 1, 0,  0, 1,-1, 0,  0,-1,-1, 0,
            1, 0, 1, 0, -1, 0, 1, 0,  1, 0,-1, 0, -1, 0,-1, 0,
            1, 1, 0, 0, -1, 1, 0, 0,  1,-1, 0, 0, -1,-1, 0, 0,
            0, 1, 1, 0,  0,-1, 1, 0,  0, 1,-1, 0,  0,-1,-1, 0,
            1, 0, 1, 0, -1, 0, 1, 0,  1, 0,-1, 0, -1, 0,-1, 0,
            1, 1, 0, 0, -1, 1, 0, 0,  1,-1, 0, 0, -1,-1, 0, 0,
            1, 1, 0, 0,  0,-1, 1, 0, -1, 1, 0, 0,  0,-1,-1, 0
        };
        return G;
    }

    constexpr int32  PrimeX = 501125321;
    constexpr int32  PrimeY = 1136930381;
    constexpr int32  PrimeZ = 1720413743;
    constexpr double PerlinScale = 0.964921414852142333984375;

    /** Pente maximale GARANTIE du Perlin 3D, par axe, en unites de bruit par unite de reseau.
     *  d/dx = s'(x) * somme(w_yz * (L1 - L0)) + somme(w * g_x) ; |s'| <= 1.875, |L| <= 2 (deux composantes
     *  de gradient non nulles, chacune * |d| <= 1), |g_x| <= 1, somme des poids = 1
     *  -> |d/dx| <= 1.875 * 4 + 1 = 8.5, fois l'echelle 0.9649. */
    constexpr double PerlinAxisLipschitz = 8.5 * PerlinScale;

    /** Multiplications entieres AVEC debordement, comme FastNoiseLite (en non signe : bien defini en C++). */
    FORCEINLINE int32 MulWrap(int32 A, int32 B) { return (int32)((uint32)A * (uint32)B); }
    FORCEINLINE int32 AddWrap(int32 A, int32 B) { return (int32)((uint32)A + (uint32)B); }

    /** Indice du gradient d'un coin : copie de FastNoiseLite::Hash + GradCoord (3D). */
    FORCEINLINE int32 GradIndex(int32 Seed, int32 XPrimed, int32 YPrimed, int32 ZPrimed)
    {
        int32 Hash = (int32)((uint32)Seed ^ (uint32)XPrimed ^ (uint32)YPrimed ^ (uint32)ZPrimed);
        Hash = MulWrap(Hash, 0x27d4eb2d);
        Hash ^= Hash >> 15;   // decalage arithmetique, comme FastNoiseLite (int)
        Hash &= 63 << 2;
        return Hash;
    }

    FORCEINLINE double Quintic(double T) { return T * T * T * (T * (T * 6.0 - 15.0) + 10.0); }

    /** Valeur ponctuelle (reference des tests ; les coordonnees sont DEJA multipliees par la frequence). */
    inline double PerlinPoint(int32 Seed, double X, double Y, double Z)
    {
        const double FX = FMath::FloorToDouble(X), FY = FMath::FloorToDouble(Y), FZ = FMath::FloorToDouble(Z);
        const double D[3] = { X - FX, Y - FY, Z - FZ };
        const double S[3] = { Quintic(D[0]), Quintic(D[1]), Quintic(D[2]) };
        const int32 P[3] = { MulWrap((int32)FX, PrimeX), MulWrap((int32)FY, PrimeY), MulWrap((int32)FZ, PrimeZ) };
        const int32 Pr[3] = { PrimeX, PrimeY, PrimeZ };
        const float* G = Gradients3D();
        double Sum = 0.0;
        for (int32 C = 0; C < 8; ++C)
        {
            const int32 B[3] = { C & 1, (C >> 1) & 1, (C >> 2) & 1 };
            const int32 Gi = GradIndex(Seed, AddWrap(P[0], B[0] * Pr[0]), AddWrap(P[1], B[1] * Pr[1]), AddWrap(P[2], B[2] * Pr[2]));
            double W = 1.0, L = 0.0;
            for (int32 A = 0; A < 3; ++A)
            {
                W *= B[A] ? S[A] : 1.0 - S[A];
                L += (double)G[Gi + A] * (D[A] - B[A]);
            }
            Sum += W * L;
        }
        return Sum * PerlinScale;
    }

    /** Majorant du bruit sur une boite contenue dans UNE cellule du reseau (Cell = coin entier bas). */
    inline double PerlinUpperInCell(int32 Seed, const double Cell[3], const double Lo[3], const double Hi[3])
    {
        // d = position - coin, dans [0,1] ; s croissant -> [s(dlo), s(dhi)].
        double DLo[3], DHi[3], SLo[3], SHi[3];
        int32 P[3];
        const int32 Pr[3] = { PrimeX, PrimeY, PrimeZ };
        for (int32 A = 0; A < 3; ++A)
        {
            DLo[A] = FMath::Clamp(Lo[A] - Cell[A], 0.0, 1.0);
            DHi[A] = FMath::Clamp(Hi[A] - Cell[A], 0.0, 1.0);
            SLo[A] = Quintic(DLo[A]);
            SHi[A] = Quintic(DHi[A]);
            P[A] = MulWrap((int32)Cell[A], Pr[A]);
        }
        const float* G = Gradients3D();
        double Upper = 0.0;
        for (int32 C = 0; C < 8; ++C)
        {
            const int32 B[3] = { C & 1, (C >> 1) & 1, (C >> 2) & 1 };
            const int32 Gi = GradIndex(Seed, AddWrap(P[0], B[0] * Pr[0]), AddWrap(P[1], B[1] * Pr[1]), AddWrap(P[2], B[2] * Pr[2]));
            double WLo = 1.0, WHi = 1.0, LLo = 0.0, LHi = 0.0;
            for (int32 A = 0; A < 3; ++A)
            {
                // Poids >= 0 : s pour le coin 1, 1 - s pour le coin 0.
                WLo *= B[A] ? SLo[A] : 1.0 - SHi[A];
                WHi *= B[A] ? SHi[A] : 1.0 - SLo[A];
                // g * (d - b) : lineaire, extremites selon le signe de g.
                const double Gc = (double)G[Gi + A];
                const double E0 = Gc * (DLo[A] - B[A]);
                const double E1 = Gc * (DHi[A] - B[A]);
                LLo += FMath::Min(E0, E1);
                LHi += FMath::Max(E0, E1);
            }
            // Majorant de w * L avec w dans [WLo, WHi] (>= 0).
            Upper += (LHi >= 0.0) ? WHi * LHi : WLo * LHi;
        }
        return Upper * PerlinScale;
    }

    /** Majorant du bruit sur une boite quelconque (coordonnees de reseau) : decoupe par cellules,
     *  croise avec Lipschitz, subdivise si Upper depasse Target (au plus MaxDepth fois). */
    inline double PerlinUpper(int32 Seed, const double Lo[3], const double Hi[3], double Target, int32 MaxDepth)
    {
        // Borne de Lipschitz (une evaluation).
        const double Mid[3] = { 0.5 * (Lo[0] + Hi[0]), 0.5 * (Lo[1] + Hi[1]), 0.5 * (Lo[2] + Hi[2]) };
        const double Half = 0.5 * ((Hi[0] - Lo[0]) + (Hi[1] - Lo[1]) + (Hi[2] - Lo[2]));
        double Upper = PerlinPoint(Seed, Mid[0], Mid[1], Mid[2]) + PerlinAxisLipschitz * Half;
        if (Upper <= Target)
        {
            return Upper;
        }

        // Intervalles, cellule par cellule. Trop de cellules : on s'arrete sur la borne de Lipschitz.
        const double C0[3] = { FMath::FloorToDouble(Lo[0]), FMath::FloorToDouble(Lo[1]), FMath::FloorToDouble(Lo[2]) };
        const double C1[3] = { FMath::FloorToDouble(Hi[0]), FMath::FloorToDouble(Hi[1]), FMath::FloorToDouble(Hi[2]) };
        const double NumCells = (C1[0] - C0[0] + 1) * (C1[1] - C0[1] + 1) * (C1[2] - C0[2] + 1);
        if (NumCells <= 64.0)
        {
            double IntervalUpper = -1e30;
            for (double CZ = C0[2]; CZ <= C1[2]; CZ += 1.0)
                for (double CY = C0[1]; CY <= C1[1]; CY += 1.0)
                    for (double CX = C0[0]; CX <= C1[0]; CX += 1.0)
                    {
                        const double Cell[3] = { CX, CY, CZ };
                        IntervalUpper = FMath::Max(IntervalUpper, PerlinUpperInCell(Seed, Cell, Lo, Hi));
                    }
            Upper = FMath::Min(Upper, IntervalUpper);
        }
        if (Upper <= Target || MaxDepth <= 0)
        {
            return Upper;
        }

        // Subdivision en 8 : on rend le MAX des majorants (chacun est sur).
        double Best = -1e30;
        for (int32 K = 0; K < 8; ++K)
        {
            double SLo[3], SHi[3];
            for (int32 A = 0; A < 3; ++A)
            {
                const bool bHigh = ((K >> A) & 1) != 0;
                SLo[A] = bHigh ? Mid[A] : Lo[A];
                SHi[A] = bHigh ? Hi[A] : Mid[A];
            }
            Best = FMath::Max(Best, PerlinUpper(Seed, SLo, SHi, Target, MaxDepth - 1));
            if (Best > Target)
            {
                return Best;   // une sous-boite indecise suffit : la boite n'est pas prouvee
            }
        }
        return Best;
    }

    /**
     * La boite de voxels [Min, Max] (bornes INCLUSES, en voxels LOD0) est-elle PROUVEE sans grotte ?
     * Reproduit la chaine de FTerrainGenerator::CaveNoiseAt :
     *   GetNoise(g), FastNoiseLite multipliant par SetFrequency(CaveFrequency)
     *   -> coordonnee de reseau = g * CaveFrequency (une seule fois depuis la correction du 02/12).
     * Marge : les floats du generateur arrondissent la coordonnee (~2e-7 relatif) et la valeur ; la boite
     * est elargie d'autant et le seuil abaisse de 1e-4. Faux "sans grotte" : impossible ; faux "peut-etre" : permis.
     */
    inline bool IsVoxelBoxCaveFree(int32 Seed, float CaveFrequency, float CaveThreshold,
        const double MinVoxel[3], const double MaxVoxel[3], int32 MaxDepth = 3)
    {
        const double F = (double)CaveFrequency;
        double Lo[3], Hi[3];
        for (int32 A = 0; A < 3; ++A)
        {
            const double L = FMath::Min(MinVoxel[A] * F, MaxVoxel[A] * F);
            const double H = FMath::Max(MinVoxel[A] * F, MaxVoxel[A] * F);
            const double Pad = 4e-7 * FMath::Max(FMath::Abs(L), FMath::Abs(H)) + 1e-7;
            Lo[A] = L - Pad;
            Hi[A] = H + Pad;
        }
        const double Target = (double)CaveThreshold - 1e-4;
        return PerlinUpper(Seed, Lo, Hi, Target, MaxDepth) <= Target;
    }
}
