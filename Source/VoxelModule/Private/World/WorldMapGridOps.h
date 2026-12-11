#pragma once

// Outils de grille partages par les phases de la carte du monde (climat, geologie) : echantillonnage d'une grille
// macro en metres, moyenne glissante et maximum glissant. Entiers seulement ; les passes paralleles traitent
// chaque ligne seule et ne dependent pas de l'ordre des threads. En-tete PRIVE du module.

#include "CoreMinimal.h"
#include "World/WorldMapIntMath.h"
#include "Async/ParallelFor.h"

namespace WorldMapGrid
{
    using namespace WorldMapInt;

    /** Grille macro vue en metres : N echantillons, un tous les CellM, de 0 a DomainM (coin sud-ouest = 0). */
    struct FMacroGrid
    {
        int32 N = 0;
        int64 CellM = 1000;
        int64 DomainM = 0;

        /** Indice de l'echantillon le plus proche de la coordonnee XM (m), borne a la grille. */
        int32 Nearest(int64 XM) const
        {
            return (int32)FMath::Clamp<int64>(FloorDiv(XM + CellM / 2, CellM), 0, N - 1);
        }

        /** Interpolation bilineaire (entiers) du tableau A au point (XM, YM), en m. Hors domaine : bord. */
        int64 Bilinear(const int32* A, int64 XM, int64 YM) const
        {
            const int64 FX = FMath::Clamp<int64>(XM, 0, DomainM);
            const int64 FY = FMath::Clamp<int64>(YM, 0, DomainM);
            const int32 I = (int32)FMath::Min<int64>(FX / CellM, N - 2);
            const int32 J = (int32)FMath::Min<int64>(FY / CellM, N - 2);
            const int64 TX = ClampQ16((FX - I * CellM) * One16 / CellM);
            const int64 TY = ClampQ16((FY - J * CellM) * One16 / CellM);
            const int64 V00 = A[(int64)J * N + I];
            const int64 V10 = A[(int64)J * N + I + 1];
            const int64 V01 = A[(int64)(J + 1) * N + I];
            const int64 V11 = A[(int64)(J + 1) * N + I + 1];
            const int64 Bottom = V00 + FloorDiv((V10 - V00) * TX, One16);
            const int64 Top = V01 + FloorDiv((V11 - V01) * TX, One16);
            return Bottom + FloorDiv((Top - Bottom) * TY, One16);
        }
    };

    /**
     * Moyenne glissante sur 2R + 1 echantillons, le long des lignes (bAlongX) ou des colonnes. Bords : fenetre
     * coupee. Chaque ligne est independante : parallele sans dependre de l'ordre des threads.
     */
    inline void BoxBlurPass(const int32* In, int32* Out, int32 N, int32 R, bool bAlongX)
    {
        ParallelFor(N, [In, Out, N, R, bAlongX](int32 Line)
            {
                auto Index = [N, Line, bAlongX](int32 K) -> int64
                    {
                        return bAlongX ? (int64)Line * N + K : (int64)K * N + Line;
                    };
                TArray<int64> Prefix;
                Prefix.SetNumUninitialized(N + 1);
                Prefix[0] = 0;
                for (int32 K = 0; K < N; ++K)
                {
                    Prefix[K + 1] = Prefix[K] + In[Index(K)];
                }
                for (int32 K = 0; K < N; ++K)
                {
                    const int32 Lo = FMath::Max(0, K - R);
                    const int32 Hi = FMath::Min(N - 1, K + R);
                    Out[Index(K)] = (int32)FloorDiv(Prefix[Hi + 1] - Prefix[Lo], Hi - Lo + 1);
                }
            });
    }

    /** Rampe lineaire de 0 (V <= A) a One16 (V >= B), A < B. */
    FORCEINLINE int64 RampQ16(int64 V, int64 A, int64 B)
    {
        return ClampQ16((V - A) * One16 / (B - A));
    }

    /** Division arrondie vers le haut (B > 0). */
    FORCEINLINE int64 CeilDiv(int64 A, int64 B)
    {
        return -FloorDiv(-A, B);
    }

    /** Fenetre des cases de relief rattachees a l'echantillon macro d'indice C : celles a moins d'une demi-maille. */
    inline void ReliefWindow(int64 C, int64 MacroM, int64 ReliefM, int32 NR, int32& OutLo, int32& OutHi)
    {
        const int64 CenterM = C * MacroM;
        OutLo = (int32)FMath::Clamp<int64>(CeilDiv(CenterM - MacroM / 2, ReliefM), 0, NR - 1);
        OutHi = (int32)FMath::Clamp<int64>(CeilDiv(CenterM + MacroM / 2, ReliefM) - 1, 0, NR - 1);
        OutHi = FMath::Max(OutHi, OutLo);
    }

    /**
     * Maximum glissant sur 2R + 1 echantillons, le long des lignes (bAlongX) ou des colonnes. Bords : fenetre coupee.
     * Cout N x (2R + 1) par ligne : fait pour des rayons de quelques echantillons.
     */
    inline void MaxFilterPass(const int32* In, int32* Out, int32 N, int32 R, bool bAlongX)
    {
        ParallelFor(N, [In, Out, N, R, bAlongX](int32 Line)
            {
                auto Index = [N, Line, bAlongX](int32 K) -> int64
                    {
                        return bAlongX ? (int64)Line * N + K : (int64)K * N + Line;
                    };
                for (int32 K = 0; K < N; ++K)
                {
                    int32 Best = MIN_int32;
                    for (int32 Q = FMath::Max(0, K - R); Q <= FMath::Min(N - 1, K + R); ++Q)
                    {
                        Best = FMath::Max(Best, In[Index(Q)]);
                    }
                    Out[Index(K)] = Best;
                }
            });
    }

    /** Flou separable : deux passes de moyenne glissante dans chaque sens (proche d'une cloche). Tmp : N x N. */
    inline void SmoothTwice(int32* InOut, int32* Tmp, int32 N, int32 R)
    {
        if (R <= 0)
        {
            return;
        }
        BoxBlurPass(InOut, Tmp, N, R, true);
        BoxBlurPass(Tmp, InOut, N, R, false);
        BoxBlurPass(InOut, Tmp, N, R, true);
        BoxBlurPass(Tmp, InOut, N, R, false);
    }
}
