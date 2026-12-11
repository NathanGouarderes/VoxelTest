#pragma once

#include "CoreMinimal.h"

/**
 * Calcul ENTIER de la carte du monde : hachage, bruit, profils.
 *
 * Pourquoi des entiers : la carte doit etre identique AU BIT PRES sur le serveur (Linux) et les clients
 * (Windows). Avec des flottants, un compilateur peut fusionner deux operations (FMA), changer l'ordre
 * d'une somme ou utiliser une autre precision : quelques bits changent, la somme de controle aussi.
 * En entiers, chaque operation a un seul resultat possible.
 *
 * Conventions :
 *   - positions en METRES (int64), independantes de la taille d'un voxel ;
 *   - "Q16" : nombre a virgule fixe, 65536 = 1,0 ;
 *   - "Q15" : bruit signe, environ -32768 .. +32767 pour -1 .. +1 ;
 *   - le decalage a droite d'un nombre negatif arrondit vers -infini (garanti depuis C++20, que UE 5.8 utilise).
 *
 * Tout est inline et sans etat : appelable depuis n'importe quel thread.
 */
namespace WorldMapInt
{
    constexpr int64 One16 = 65536;   // 1,0 en Q16

    /** Division arrondie vers -infini (C++ arrondit vers 0 : -5 / 4 == -1, ici -2). B > 0. */
    FORCEINLINE int64 FloorDiv(int64 A, int64 B)
    {
        const int64 Q = A / B;
        return (A % B != 0 && A < 0) ? Q - 1 : Q;
    }

    FORCEINLINE uint32 RotL(uint32 H, int32 R)
    {
        return (H << R) | (H >> (32 - R));
    }

    /**
     * Hachage de (graine, X, Y, sel) vers 32 bits bien melanges. Le "sel" separe les usages :
     * deux bruits de sels differents sont independants meme avec la meme graine.
     * Constantes : nombres premiers usuels de xxHash et murmur3 ; finaliseur "lowbias32".
     * La multiplication d'entiers NON SIGNES reboucle (modulo 2^32) : comportement defini en C++.
     */
    FORCEINLINE uint32 Hash32(uint32 Seed, int64 X, int64 Y, uint32 Salt)
    {
        uint32 H = (Seed * 0x9E3779B1u) ^ (Salt * 0x85EBCA77u);
        H ^= (uint32)X * 0xC2B2AE3Du;
        H = RotL(H, 17) * 0x27D4EB2Fu;
        H ^= (uint32)Y * 0x165667B1u;
        H = RotL(H, 13) * 0x9E3779B1u;
        H ^= H >> 16;
        H *= 0x7FEB352Du;
        H ^= H >> 15;
        H *= 0x846CA68Bu;
        H ^= H >> 16;
        return H;
    }

    /** Entier tire dans [Min, Max] (bornes comprises) a partir d'un hachage. Max >= Min. */
    FORCEINLINE int32 HashRange(uint32 H, int32 Min, int32 Max)
    {
        return Min + (int32)(H % (uint32)(Max - Min + 1));
    }

    /** Lissage 3t^2 - 2t^3 en Q16 (t dans 0..65536) : la derivee s'annule aux noeuds, pas d'aretes visibles. */
    FORCEINLINE int64 SmoothQ16(int64 T)
    {
        return (T * T * (3 * One16 - 2 * T)) >> 32;
    }

    /**
     * Profil en cloche (1 - t^2)^2 en Q16 : 65536 au centre, 0 a partir de t = 1, tangente horizontale aux deux bouts.
     * T : distance relative en Q16 (65536 = la largeur). Utilise pour toutes les bandes (chaines, fosses, rifts).
     */
    FORCEINLINE int64 BellQ16(int64 T)
    {
        if (T >= One16)
        {
            return 0;
        }
        const int64 U = One16 - ((T * T) >> 16);
        return (U * U) >> 16;
    }

    /** Cloche d'une distance signee DistM sur une demi-largeur WidthM (metres). */
    FORCEINLINE int64 BellM(int64 DistM, int64 WidthM)
    {
        return BellQ16((FMath::Abs(DistM) << 16) / WidthM);
    }

    /** Racine carree entiere (arrondie vers le bas) d'un nombre >= 0. */
    FORCEINLINE int64 ISqrt(int64 V)
    {
        if (V <= 0)
        {
            return 0;
        }
        // La racine IEEE est correctement arrondie, mais un double ne represente pas exactement tous les
        // int64 : on CORRIGE ensuite d'une unite si besoin. Le resultat final est exact, donc identique partout.
        int64 R = (int64)FMath::Sqrt((double)V);
        while (R * R > V)
        {
            --R;
        }
        while ((R + 1) * (R + 1) <= V)
        {
            ++R;
        }
        return R;
    }

    /** Ramene V dans [0, 65536] (poids Q16). */
    FORCEINLINE int64 ClampQ16(int64 V)
    {
        return FMath::Clamp<int64>(V, 0, One16);
    }

    /**
     * Bruit de valeur 2D en Q15 : une valeur tiree au hasard a chaque noeud d'une grille de pas PeriodM,
     * interpolee entre les quatre noeuds avec lissage. XM, YM, PeriodM en metres, PeriodM > 0.
     */
    FORCEINLINE int32 ValueNoiseQ15(uint32 Seed, uint32 Salt, int64 XM, int64 YM, int64 PeriodM)
    {
        const int64 IX = FloorDiv(XM, PeriodM);
        const int64 IY = FloorDiv(YM, PeriodM);
        const int64 SX = SmoothQ16(((XM - IX * PeriodM) << 16) / PeriodM);
        const int64 SY = SmoothQ16(((YM - IY * PeriodM) << 16) / PeriodM);

        auto Node = [Seed, Salt](int64 X, int64 Y) -> int64
            {
                return (int64)(Hash32(Seed, X, Y, Salt) & 0xFFFFu) - 32768;   // -32768 .. 32767
            };
        const int64 V00 = Node(IX, IY);
        const int64 V10 = Node(IX + 1, IY);
        const int64 V01 = Node(IX, IY + 1);
        const int64 V11 = Node(IX + 1, IY + 1);

        const int64 A = V00 + (((V10 - V00) * SX) >> 16);
        const int64 B = V01 + (((V11 - V01) * SX) >> 16);
        return (int32)(A + (((B - A) * SY) >> 16));
    }

    /**
     * Rotations EXACTES pour le bruit : (a, b, c) avec a^2 + b^2 = c^2, donc cos = a / c et sin = b / c sans aucun flottant.
     * Angles : 36,9 ; 67,4 ; 61,9 ; 73,7 ; 46,4 degres. Sans rotation, le reseau du bruit de valeur est aligne sur
     * les axes, et a forte amplitude il dessine des cotes en segments droits horizontaux et verticaux.
     */
    constexpr int64 NoiseRotations[5][3] = { {4, 3, 5}, {5, 12, 13}, {8, 15, 17}, {7, 24, 25}, {20, 21, 29} };

    /**
     * Somme de Octaves bruits (fBm) : periode PeriodM, puis moitie, quart... ; poids 1, 1/2, 1/4...
     * Resultat normalise en Q15. Chaque octave a son propre sel (Salt + numero) ET sa propre rotation :
     * les reseaux des octaves ne s'alignent plus entre eux ni avec les axes.
     */
    FORCEINLINE int32 FbmQ15(uint32 Seed, uint32 Salt, int64 XM, int64 YM, int64 PeriodM, int32 Octaves)
    {
        int64 Sum = 0;
        for (int32 O = 0; O < Octaves; ++O)
        {
            const int64 P = FMath::Max<int64>(PeriodM >> O, 1);
            const uint32 OctaveSalt = Salt + (uint32)O;
            const int64* R = NoiseRotations[OctaveSalt % 5];
            // Rotation entiere (arrondi vers le bas) : |X'| et |Y'| restent de l'ordre de |X| + |Y|, sans debordement.
            const int64 RX = FloorDiv(R[0] * XM - R[1] * YM, R[2]);
            const int64 RY = FloorDiv(R[1] * XM + R[0] * YM, R[2]);
            // Multiplication plutot que decalage a gauche : decaler un negatif a gauche n'etait pas defini avant C++20.
            Sum += (int64)ValueNoiseQ15(Seed, OctaveSalt, RX, RY, P) * ((int64)1 << (Octaves - 1 - O));
        }
        return (int32)(Sum / (((int64)1 << Octaves) - 1));
    }

    /** Nombre d'octaves pour descendre de PeriodM jusqu'a environ deux pas de grille (au-dela, invisible). */
    FORCEINLINE int32 OctavesDownTo(int64 PeriodM, int64 CellM)
    {
        int32 O = 1;
        while ((PeriodM >> O) >= 2 * CellM && O < 12)
        {
            ++O;
        }
        return O;
    }
}
