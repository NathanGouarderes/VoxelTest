#include "World/FWorldMapTectonics.h"
#include "World/WorldMapIntMath.h"

#include "Async/ParallelFor.h"
#include "HAL/PlatformTime.h"
#include "Misc/Crc.h"
#include "UObject/UnrealType.h"     // TFieldIterator, FProperty (empreinte des reglages)

// Espace de noms NOMME : en build unity, plusieurs .cpp partagent une unite de compilation.
namespace WorldMapTecto
{
    using namespace WorldMapInt;

    constexpr int64 Km = 1000;

    // Un "sel" par usage du hasard. Espaces de 100 : un fBm utilise Sel + numero d'octave (jusqu'a 12).
    constexpr uint32 SaltCoast      = 1000;
    constexpr uint32 SaltCoastWarpX = 1100;
    constexpr uint32 SaltCoastWarpY = 1200;
    constexpr uint32 SaltPlateWarpX = 1300;
    constexpr uint32 SaltPlateWarpY = 1400;
    constexpr uint32 SaltBackground = 1500;
    constexpr uint32 SaltLandNoise  = 1600;
    constexpr uint32 SaltShelf      = 1700;
    constexpr uint32 SaltIsland     = 1800;
    constexpr uint32 SaltPlates     = 1900;
    constexpr uint32 SaltHotspot    = 2000;
    constexpr uint32 SaltVolcano    = 2100;

    // Periodes fixes des bruits secondaires (m). Ce sont des choix de forme, pas des reglages de jeu.
    constexpr int64 CoastWarpPeriodM  = 300 * Km;
    constexpr int64 PlateWarpPeriodM  = 250 * Km;
    constexpr int64 BackgroundPeriodM = 150 * Km;
    constexpr int64 LandNoisePeriodM  = 40 * Km;
    constexpr int64 ShelfNoisePeriodM = 200 * Km;

    // Pour savoir si l'AUTRE cote d'une limite est continental, on regarde 25 km au-dela de la limite
    // (et 25 km en deca pour notre cote) : assez loin pour ne pas lire la cote elle-meme.
    constexpr int64 SideSampleM = 25 * Km;
    // La cote est celle du MASQUE (calibree sur la surface voulue, et base de la distance a la cote) : le relief
    // tectonique ne doit ni noyer la terre ni faire emerger la mer. Sans ces limites, une fosse qui traverse l'ile
    // la "mange", et une zone soulevee en mer emerge ; dans les deux cas, la cote suit une limite de plaques,
    // presque droite sur 50 a 100 km. Les volcans s'ajoutent APRES : une ile volcanique peut toujours emerger.
    constexpr int64 LandKneeCm = 5000;      // terre : en dessous de +50 m, la descente ralentit...
    constexpr int64 LandFloorCm = 100;      // ... sans jamais passer sous +1 m (les cuvettes et lacs : phase 3)
    constexpr int64 SeaKneeCm = -10000;     // mer : au-dessus de -100 m, la montee ralentit...
    constexpr int64 SeaCeilingCm = -1000;   // ... sans jamais depasser -10 m

    /**
     * Limite douce : ValueCm inchange avant Knee, puis tend vers Limit sans l'atteindre (pente 1 au genou, donc pas de pli).
     * Formule : Knee + W * A / (A + W), avec A = depassement du genou et W = ecart genou -> limite. Marche dans les deux sens.
     */
    FORCEINLINE int64 SoftLimitCm(int64 ValueCm, int64 KneeCm, int64 LimitCm)
    {
        const int64 Sign = LimitCm > KneeCm ? 1 : -1;
        const int64 A = (ValueCm - KneeCm) * Sign;
        if (A <= 0)
        {
            return ValueCm;
        }
        const int64 W = (LimitCm - KneeCm) * Sign;
        return KneeCm + Sign * (W * A / (A + W));
    }

    // Seuils de classement des bandes (volcanisme 0..255).
    constexpr int64 ArcCrustMinVolcanism = 110;   // au-dessus : la croute devient "arc volcanique"
    constexpr int32 ArcVolcanoMinVolcanism = 150; // ou poser un volcan d'arc
    constexpr int32 RiftVolcanoMinVolcanism = 80; // ou poser un volcan de rift

    /** Tout ce que les passes partagent. Construit une fois, puis lu seulement (sans risque entre threads). */
    struct FContext
    {
        const FWorldMapTectonicParams& P;
        uint32 Seed = 0;
        int64 DomainM = 0;
        int64 OriginM = 0;          // coin sud-ouest du domaine (m)
        int64 RadiusM = 0;          // rayon du disque de meme surface que la cible
        int64 AspectX = 1000;       // allongement de l'ellipse de base, en millieme
        int64 AspectY = 1000;
        int64 Threshold = 0;        // seuil du masque continental
        TArray<FWorldMapPlate> Plates;

        explicit FContext(const FWorldMapTectonicParams& InP) : P(InP) {}
    };

    FORCEINLINE void Write16(uint8* Data, int64 Index, int32 Value)
    {
        const int16 V = (int16)FMath::Clamp(Value, (int32)MIN_int16, (int32)MAX_int16);
        FMemory::Memcpy(Data + Index * 2, &V, 2);
    }

    FORCEINLINE int32 Read16(const uint8* Data, int64 Index)
    {
        int16 V = 0;
        FMemory::Memcpy(&V, Data + Index * 2, 2);
        return V;
    }

    /**
     * Masque continental au point (X, Y) : positif et grand au coeur de l'ile, negatif en mer. Unite : environ des metres
     * (pres de la cote, le terme de base vaut a peu pres deux fois la distance au cercle de reference).
     * Octaves : finesse de la cote (3 pour un masque lisse, davantage pour la vraie cote).
     */
    int64 ContinentalMask(const FContext& C, int64 X, int64 Y, int32 Octaves)
    {
        // 1) Deformation du domaine : l'ellipse de base se tord.
        const int64 QX = X + FloorDiv((int64)FbmQ15(C.Seed, SaltCoastWarpX, X, Y, CoastWarpPeriodM, 3) * C.P.CoastWarpKm * Km, 32768);
        const int64 QY = Y + FloorDiv((int64)FbmQ15(C.Seed, SaltCoastWarpY, X, Y, CoastWarpPeriodM, 3) * C.P.CoastWarpKm * Km, 32768);

        // 2) Ellipse : on etire les axes (millieme), puis (R^2 - r^2) / R, qui vaut environ 2 (R - r) pres du bord.
        const int64 XS = FloorDiv(QX * 1000, C.AspectX);
        const int64 YS = FloorDiv(QY * 1000, C.AspectY);
        int64 M = (C.RadiusM * C.RadiusM - (XS * XS + YS * YS)) / C.RadiusM;

        // 3) Bruit de cote : caps, golfes, presqu'iles.
        M += FloorDiv((int64)FbmQ15(C.Seed, SaltCoast, QX, QY, (int64)C.P.CoastPeriodKm * Km, Octaves) * C.P.CoastNoiseKm * Km, 32768);

        // 4) Dans la marge (EdgeMarginKm du bord), on enfonce fortement : jamais de terre coupee par le bord.
        //    La bande est etroite expres : une ile de 600 km dans 800 km touche presque la marge, et une bande
        //    plus large aplatirait sa cote en un carre (la penalite est separee en X et en Y).
        const int64 Edge = FMath::Min(FMath::Min(X - C.OriginM, C.OriginM + C.DomainM - X), FMath::Min(Y - C.OriginM, C.OriginM + C.DomainM - Y));
        const int64 EdgeBand = (int64)C.P.EdgeMarginKm * Km;
        if (Edge < EdgeBand)
        {
            M -= (EdgeBand - Edge) * 4;
        }
        return M;
    }

    /** "Continentalite" lisse (0 .. 65536) : sert a doser les regimes ocean / continent d'une limite de plaques. */
    int64 ContinentalWeightQ16(const FContext& C, int64 X, int64 Y)
    {
        const int64 M = ContinentalMask(C, X, Y, 3) - C.Threshold;
        return ClampQ16(M * One16 / ((int64)C.P.RegimeBlendKm * Km));
    }

    /** Ce que la passe macro ecrit pour une cellule. */
    struct FMacroCell
    {
        int32 PlateId = 0;
        uint8 Crust = 0;
        int32 UpliftCenti = 0;
        int32 Volcanism = 0;
        uint8 Faults = 0;
    };

    /**
     * Une cellule macro : sa plaque, et ce que les limites proches lui font.
     * MaskValue : masque continental complet deja calcule pour cette cellule.
     *
     * Chaque LIMITE (paire de plaques X < Y) apporte un profil qui ne depend que de la distance SIGNEE a cette
     * limite, jamais de la plaque a laquelle appartient la cellule : deux cellules voisines de part et d'autre
     * d'une limite voient les memes contributions, donc le relief est continu (pas de marche le long des limites).
     */
    FMacroCell ComputeMacroCell(const FContext& C, int64 X, int64 Y, int64 MaskValue)
    {
        const FWorldMapTectonicParams& P = C.P;
        FMacroCell Out;
        const bool bOwnContinental = MaskValue > C.Threshold;
        Out.Crust = (uint8)(bOwnContinental ? EWorldMapCrust::Continental : EWorldMapCrust::Oceanic);

        // Position dans l'espace DEFORME des plaques : les limites ondulent au lieu d'etre droites.
        const int64 WX = X + FloorDiv((int64)FbmQ15(C.Seed, SaltPlateWarpX, X, Y, PlateWarpPeriodM, 3) * P.PlateWarpKm * Km, 32768);
        const int64 WY = Y + FloorDiv((int64)FbmQ15(C.Seed, SaltPlateWarpY, X, Y, PlateWarpPeriodM, 3) * P.PlateWarpKm * Km, 32768);

        // Distances au carre a chaque germe, puis classement (egalite : le plus petit numero d'abord).
        const int32 NP = C.Plates.Num();
        int64 D2[32];
        int32 Order[32];
        for (int32 K = 0; K < NP; ++K)
        {
            const int64 DX = WX - C.Plates[K].SeedXM;
            const int64 DY = WY - C.Plates[K].SeedYM;
            D2[K] = DX * DX + DY * DY;
            Order[K] = K;
        }
        // Tri par insertion : au plus 32 elements, ordre total (distance puis numero) -> resultat unique.
        for (int32 K = 1; K < NP; ++K)
        {
            const int32 V = Order[K];
            int32 L = K - 1;
            while (L >= 0 && (D2[Order[L]] > D2[V] || (D2[Order[L]] == D2[V] && Order[L] > V)))
            {
                Order[L + 1] = Order[L];
                --L;
            }
            Order[L + 1] = V;
        }
        Out.PlateId = Order[0] + 1;   // la plaque la plus proche possede la cellule

        int64 Uplift = 0;
        const int64 FaultBandM = (int64)P.FaultBandKm * Km;
        const int64 MaxUplift = P.MaxUpliftCentiMmPerYear;

        // Les limites entre les cinq plaques les plus proches (10 paires au plus). Une limite plus lointaine
        // est a plus de MaxBoundaryInfluenceKm, sauf pres de jonctions tres encombrees.
        const int32 NumNear = FMath::Min(5, NP);
        for (int32 IA = 0; IA < NumNear; ++IA)
        {
            for (int32 IB = IA + 1; IB < NumNear; ++IB)
            {
                // Paire orientee par numero : X < Y. Le meme ordre partout, donc le meme signe partout.
                const int32 XI = FMath::Min(Order[IA], Order[IB]);
                const int32 YI = FMath::Max(Order[IA], Order[IB]);
                const FWorldMapPlate& SX = C.Plates[XI];
                const FWorldMapPlate& SY = C.Plates[YI];
                const int64 NX = SY.SeedXM - SX.SeedXM;     // normale X -> Y (non unitaire, longueur L)
                const int64 NY = SY.SeedYM - SX.SeedYM;
                const int64 L = FMath::Max<int64>(1, ISqrt(NX * NX + NY * NY));

                // Distance SIGNEE a la mediatrice : > 0 du cote de X, < 0 du cote de Y.
                const int64 S = (D2[YI] - D2[XI]) / (2 * L);
                const int64 AbsS = FMath::Abs(S);
                if (AbsS > (int64)P.MaxBoundaryInfluenceKm * Km)
                {
                    continue;
                }

                // Pied Q de la perpendiculaire sur la mediatrice. Est-il sur la VRAIE limite X/Y, ou une autre plaque Z
                // est-elle plus proche de Q ? Marge = min sur Z de (dZ^2 - dX^2) / (|SZ - SX| + |SZ - SY|), symetrique en X et Y.
                const int64 QX = WX + NX * S / L;
                const int64 QY = WY + NY * S / L;
                const int64 DQX = (QX - SX.SeedXM) * (QX - SX.SeedXM) + (QY - SX.SeedYM) * (QY - SX.SeedYM);
                int64 Margin = MAX_int64;
                for (int32 K = 0; K < NP; ++K)
                {
                    if (K == XI || K == YI)
                    {
                        continue;
                    }
                    const FWorldMapPlate& SZ = C.Plates[K];
                    const int64 LZX = ISqrt((SZ.SeedXM - SX.SeedXM) * (SZ.SeedXM - SX.SeedXM) + (SZ.SeedYM - SX.SeedYM) * (SZ.SeedYM - SX.SeedYM));
                    const int64 LZY = ISqrt((SZ.SeedXM - SY.SeedXM) * (SZ.SeedXM - SY.SeedXM) + (SZ.SeedYM - SY.SeedYM) * (SZ.SeedYM - SY.SeedYM));
                    const int64 DQZ = (QX - SZ.SeedXM) * (QX - SZ.SeedXM) + (QY - SZ.SeedYM) * (QY - SZ.SeedYM);
                    Margin = FMath::Min(Margin, (DQZ - DQX) / FMath::Max<int64>(1, LZX + LZY));
                }
                const int64 Validity = (Margin == MAX_int64) ? One16 : ClampQ16(Margin * One16 / ((int64)P.JunctionFadeKm * Km));
                if (Validity == 0)
                {
                    continue;
                }

                // Mouvement relatif : Conv > 0 = X et Y se rapprochent, < 0 = ils s'ecartent.
                const int64 RVX = SX.VelXMmPerYear - SY.VelXMmPerYear;
                const int64 RVY = SX.VelYMmPerYear - SY.VelYMmPerYear;
                const int64 Conv = (RVX * NX + RVY * NY) / L;
                const int64 Shear = FMath::Abs((RVX * NY - RVY * NX) / L);

                // Nature de la croute de chaque cote, a 25 km de la limite (points reels, non deformes), lisse 0..65536.
                // Q - n * 25 km est du cote X, Q + n * 25 km du cote Y ; Q reel = P + n * S.
                const int64 CX = ContinentalWeightQ16(C, X + NX * (S - SideSampleM) / L, Y + NY * (S - SideSampleM) / L);
                const int64 CY = ContinentalWeightQ16(C, X + NX * (S + SideSampleM) / L, Y + NY * (S + SideSampleM) / L);
                const int64 OceanOcean = ((One16 - CX) * (One16 - CY)) >> 16;
                const bool bNearBoundary = Validity > One16 / 2 && AbsS < FaultBandM;
                const bool bOnXSide = S >= 0;

                int64 Contribution = 0;
                if (Conv > 0)
                {
                    // Qui passe dessus ? Le cote continental ; ocean contre ocean : X (le plus petit numero) plonge sous Y.
                    const int64 WCollision = (CX * CY) >> 16;
                    const int64 WXOver = (CX * (One16 - CY)) >> 16;
                    const int64 WYOver = (((One16 - CX) * CY) >> 16) + OceanOcean;
                    const int64 WOverHere = bOnXSide ? WXOver : WYOver;   // notre cote passe-t-il dessus ?

                    // Collision : chaine centree sur la limite, des deux cotes.
                    Contribution += ((FMath::Min(Conv * P.CollisionGain, MaxUplift) * BellM(S, (int64)P.CollisionWidthKm * Km)) >> 16) * WCollision >> 16;
                    // Fosse : centree sur la limite, de part et d'autre avec le meme poids (continuite a la limite).
                    Contribution -= ((FMath::Min(Conv * P.TrenchGain, MaxUplift) * BellM(S, (int64)P.TrenchWidthKm * Km)) >> 16) * (WXOver + WYOver) >> 16;
                    // Cote qui passe dessus : cordillere en retrait, arc volcanique plus loin (nuls a la limite elle-meme).
                    Contribution += ((FMath::Min(Conv * P.ArcMountainGain, MaxUplift) * BellM(AbsS - (int64)P.ArcMountainDistanceKm * Km, (int64)P.ArcMountainWidthKm * Km)) >> 16) * WOverHere >> 16;
                    const int64 ArcVolcanism = ((255 * BellM(AbsS - (int64)P.ArcVolcanismDistanceKm * Km, (int64)P.ArcVolcanismWidthKm * Km)) >> 16) * WOverHere >> 16;

                    const int64 Volc = (ArcVolcanism * Validity) >> 16;
                    Out.Volcanism = FMath::Max(Out.Volcanism, (int32)Volc);
                    if (Volc > ArcCrustMinVolcanism)
                    {
                        Out.Crust = (uint8)EWorldMapCrust::VolcanicArc;
                    }
                    if (bNearBoundary)
                    {
                        const int64 WSubductingHere = bOnXSide ? WYOver : WXOver;   // l'autre passe dessus : nous plongeons
                        Out.Faults |= (uint8)(WorldMapFaultFlags::Boundary
                            | (WSubductingHere > One16 / 2 ? WorldMapFaultFlags::Subduction : WorldMapFaultFlags::Convergent));
                    }
                }
                else if (Conv < 0)
                {
                    const int64 Div = -Conv;
                    const int64 WRift = FMath::Max(CX, CY);     // un seul cote continental suffit a dechirer un continent
                    Contribution -= ((FMath::Min(Div * P.RiftGain, MaxUplift) * BellM(S, (int64)P.RiftWidthKm * Km)) >> 16) * WRift >> 16;
                    Contribution += ((FMath::Min(Div * P.RidgeGain, MaxUplift) * BellM(S, (int64)P.RidgeWidthKm * Km)) >> 16) * (One16 - WRift) >> 16;

                    // Volcanisme : moyen dans un rift, faible et tres etroit sur une dorsale.
                    const int64 RiftVolc = ((120 * BellM(S, (int64)P.RiftWidthKm * Km)) >> 16) * WRift >> 16;
                    const int64 RidgeVolc = ((60 * BellM(S, 10 * Km)) >> 16) * (One16 - WRift) >> 16;
                    Out.Volcanism = FMath::Max(Out.Volcanism, (int32)(((RiftVolc + RidgeVolc) * Validity) >> 16));

                    if (bOwnContinental && WRift > One16 / 2 && Validity > One16 / 2 && AbsS < (int64)P.RiftWidthKm * Km / 2)
                    {
                        Out.Crust = (uint8)EWorldMapCrust::Rift;
                    }
                    if (bNearBoundary)
                    {
                        Out.Faults |= (uint8)(WorldMapFaultFlags::Boundary | WorldMapFaultFlags::Divergent);
                    }
                }
                if (bNearBoundary && Shear > 2 * FMath::Abs(Conv))
                {
                    Out.Faults |= (uint8)(WorldMapFaultFlags::Boundary | WorldMapFaultFlags::Transform);
                }
                Uplift += (Contribution * Validity) >> 16;
            }
        }

        // Soulevement de fond des continents : plateaux et boucliers, jamais negatif.
        if (bOwnContinental)
        {
            const int64 G = FbmQ15(C.Seed, SaltBackground, X, Y, BackgroundPeriodM, 3);
            if (G > 0)
            {
                Uplift += G * P.BackgroundUpliftCentiMm / 32768;
            }
        }
        Out.UpliftCenti = (int32)FMath::Clamp<int64>(Uplift, MIN_int16, MAX_int16);
        Out.Volcanism = FMath::Clamp(Out.Volcanism, 0, 255);
        return Out;
    }

    /** Soulevement macro interpole (bilineaire, entiers) au point (X, Y), en centiemes de mm/an. */
    int64 SampleUpliftCenti(const FWorldMap& Map, const FContext& C, int64 X, int64 Y)
    {
        const int32 N = Map.GetSize(EWorldMapGrid::Macro);
        const int64 Cell = Map.GetParams().MacroCellM;
        const int64 FX = X - C.OriginM;
        const int64 FY = Y - C.OriginM;
        const int32 I = (int32)FMath::Clamp<int64>(FloorDiv(FX, Cell), 0, N - 2);
        const int32 J = (int32)FMath::Clamp<int64>(FloorDiv(FY, Cell), 0, N - 2);
        const int64 TX = ClampQ16(((FX - I * Cell) << 16) / Cell);
        const int64 TY = ClampQ16(((FY - J * Cell) << 16) / Cell);
        const int64 V00 = Map.GetValue(EWorldMapField::Uplift, I, J);
        const int64 V10 = Map.GetValue(EWorldMapField::Uplift, I + 1, J);
        const int64 V01 = Map.GetValue(EWorldMapField::Uplift, I, J + 1);
        const int64 V11 = Map.GetValue(EWorldMapField::Uplift, I + 1, J + 1);
        const int64 Bottom = V00 + (((V10 - V00) * TX) >> 16);
        const int64 Top = V01 + (((V11 - V01) * TX) >> 16);
        return Bottom + (((Top - Bottom) * TY) >> 16);
    }

    /** Relief d'un cone volcanique (cm) a la distance R du centre ; profil concave, cratere au sommet. */
    int64 ConeHeightCm(const FWorldMapVolcano& V, int64 R)
    {
        const int64 Radius = V.RadiusM;
        if (R >= Radius || Radius <= 0)
        {
            return 0;
        }
        const int64 HCm = (int64)V.HeightM * 100;
        // (1 - r/R)^2 : pentes raides en haut, douces a la base, comme un stratovolcan.
        const int64 T = ((Radius - R) << 16) / Radius;
        int64 H = (HCm * T * T) >> 32;

        // Cratere : 6 % du rayon, creuse d'1/12 de la hauteur. Les anciens volcans de point chaud sont erodes : pas de cratere.
        const int64 CraterR = Radius * 6 / 100;
        if (V.Kind != EWorldMapVolcanoKind::HotspotTrail && CraterR > 0 && R < CraterR)
        {
            const int64 TC = ((Radius - CraterR) << 16) / Radius;
            const int64 Rim = (HCm * TC * TC) >> 32;
            const int64 Depth = HCm / 12;
            H = Rim - Depth * (CraterR * CraterR - R * R) / (CraterR * CraterR);
        }
        return FMath::Max<int64>(H, 0);
    }
}

// =====================================================================

uint32 FWorldMapTectonics::ComputeParamsFingerprint(const FWorldMapTectonicParams& Params)
{
    // Par reflexion : un reglage ajoute plus tard entre automatiquement dans l'empreinte (pas de liste a tenir a jour).
    // Le NOM de chaque propriete est hache avec sa valeur : echanger deux valeurs change l'empreinte.
    uint32 Crc = 0;
    for (TFieldIterator<FProperty> It(FWorldMapTectonicParams::StaticStruct()); It; ++It)
    {
        const FProperty* Prop = *It;
        const FString Name = Prop->GetName();
        Crc = FCrc::StrCrc32(*Name, Crc);
        Crc = FCrc::MemCrc32(Prop->ContainerPtrToValuePtr<void>(&Params), Prop->GetSize(), Crc);
    }
    return Crc;
}

void FWorldMapTectonics::MakePlates(const FWorldMapTectonicParams& Params, uint32 Seed, int64 DomainM, TArray<FWorldMapPlate>& OutPlates)
{
    using namespace WorldMapTecto;
    // Germes sur une grille Cols x Rows couvrant le domaine, decales au hasard de +-35 % de la case :
    // des plaques de tailles comparables, sans alignement visible.
    const int32 N = FMath::Clamp(Params.NumPlates, 2, 32);
    const int32 Cols = (int32)ISqrt(N - 1) + 1;
    const int32 Rows = (N + Cols - 1) / Cols;
    const int64 CW = DomainM / Cols;
    const int64 CH = DomainM / Rows;
    const int64 OriginM = -DomainM / 2;
    const int32 VMax = FMath::Max(0, Params.PlateSpeedMaxMmPerYear);

    OutPlates.Reset(N);
    for (int32 I = 0; I < N; ++I)
    {
        const int32 CX = I % Cols;
        const int32 CY = I / Cols;
        const int64 JX = (int64)(Hash32(Seed, I, 0, SaltPlates) % (uint32)FMath::Max<int64>(1, CW * 7 / 10)) - CW * 35 / 100;
        const int64 JY = (int64)(Hash32(Seed, I, 1, SaltPlates) % (uint32)FMath::Max<int64>(1, CH * 7 / 10)) - CH * 35 / 100;
        FWorldMapPlate Plate;
        Plate.SeedXM = OriginM + CX * CW + CW / 2 + JX;
        Plate.SeedYM = OriginM + CY * CH + CH / 2 + JY;
        Plate.VelXMmPerYear = HashRange(Hash32(Seed, I, 2, SaltPlates), -VMax, VMax);
        Plate.VelYMmPerYear = HashRange(Hash32(Seed, I, 3, SaltPlates), -VMax, VMax);
        OutPlates.Add(Plate);
    }
}

bool FWorldMapTectonics::Build(FWorldMap& Map, FWorldMapTectonicReport& OutReport, FString& OutError)
{
    using namespace WorldMapTecto;
    TRACE_CPUPROFILER_EVENT_SCOPE(WorldMap_Tectonics);
    OutReport = FWorldMapTectonicReport();
    OutReport.bComputed = true;

    if (!Map.IsAllocated())
    {
        OutError = TEXT("carte non allouee");
        return false;
    }
    const FWorldMapParams& MP = Map.GetParams();
    const FWorldMapTectonicParams& P = MP.Tectonics;

    FContext C(P);
    C.Seed = (uint32)Map.GetSeed();
    C.DomainM = (int64)MP.DomainSizeKm * Km;
    C.OriginM = -C.DomainM / 2;

    // ---- Verifications : une ile trop grande pour le domaine donnerait une ile carree, coupee par les bords.
    //      Limite : 75 % du carre utile (un disque inscrit dans un carre en couvre 78,5 %). ----
    const int64 UsableM = C.DomainM - 2 * (int64)P.EdgeMarginKm * Km;
    const int64 TargetM2 = (int64)P.TargetLandKm2 * Km * Km;
    if (UsableM <= 0 || TargetM2 > UsableM * UsableM * 3 / 4)
    {
        OutError = FString::Printf(TEXT("%d km2 de terres ne tiennent pas dans %d km de domaine moins %d km de marge (75 %% au plus)"),
            P.TargetLandKm2, MP.DomainSizeKm, P.EdgeMarginKm);
        return false;
    }

    // Rayon du disque de meme surface : R^2 = S / pi, avec pi ~ 22/7 (entier, exact partout).
    C.RadiusM = FMath::Max<int64>(1, ISqrt(TargetM2 * 7 / 22));
    // Allongement de l'ile : un axe entre 0,87 et 1,15 fois le rayon, l'aire reste celle du disque. Pas plus :
    // 300 000 km2 dans 800 km font un grand axe de 660 km pour 700 km utiles ; plus allongee, la marge la couperait droit.
    C.AspectX = 870 + (int64)(Hash32(C.Seed, 0, 0, SaltIsland) % 281u);
    C.AspectY = 1000000 / C.AspectX;
    MakePlates(P, C.Seed, C.DomainM, C.Plates);
    OutReport.Plates = C.Plates;

    const int32 NM = Map.GetSize(EWorldMapGrid::Macro);
    const int64 MacroM = MP.MacroCellM;
    const int32 NR = Map.GetSize(EWorldMapGrid::Relief);
    const int64 ReliefM = MP.ReliefCellM;

    // =================================================================
    // 1) Grille macro : masque continental, seuil, plaques.
    // =================================================================
    double T = FPlatformTime::Seconds();
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(WorldMap_TectonicsMacro);
        const int32 MacroOctaves = OctavesDownTo((int64)P.CoastPeriodKm * Km, MacroM);
        // Les tableaux temporaires sont indexes par des pointeurs bruts : les indices sont des int64,
        // alors que l'operateur [] de TArray prend un int32.
        TArray<int64> MaskArray;
        MaskArray.SetNumUninitialized(NM * NM);
        int64* Mask = MaskArray.GetData();
        ParallelFor(NM, [&](int32 J)
            {
                for (int32 I = 0; I < NM; ++I)
                {
                    Mask[(int64)J * NM + I] = ContinentalMask(C, C.OriginM + I * MacroM, C.OriginM + J * MacroM, MacroOctaves);
                }
            });

        // Seuil : on trie une copie et on prend la valeur qui laisse exactement "Want" echantillons au-dessus.
        // Le tri est deterministe (meme entree -> meme ordre), le seuil aussi.
        const int64 Want = FMath::Clamp<int64>(TargetM2 / (MacroM * MacroM), 1, (int64)NM * NM - 1);
        TArray<int64> Sorted = MaskArray;
        Sorted.Sort();
        C.Threshold = Sorted[(int32)(Sorted.Num() - Want - 1)];   // Want < Num : l'indice tient dans un int32
        OutReport.MaskThreshold = (int32)FMath::Clamp<int64>(C.Threshold, MIN_int32, MAX_int32);

        uint8* PlateData = Map.GetMutableFieldData(EWorldMapField::PlateId);
        uint8* CrustData = Map.GetMutableFieldData(EWorldMapField::CrustType);
        uint8* UpliftData = Map.GetMutableFieldData(EWorldMapField::Uplift);
        uint8* FaultData = Map.GetMutableFieldData(EWorldMapField::Faults);
        uint8* VolcData = Map.GetMutableFieldData(EWorldMapField::Volcanism);
        // Chaque ligne n'ecrit que SES cellules : pas de verrou, et l'ordre des threads ne change rien.
        ParallelFor(NM, [&](int32 J)
            {
                for (int32 I = 0; I < NM; ++I)
                {
                    const int64 Idx = (int64)J * NM + I;
                    const FMacroCell Cell = ComputeMacroCell(C, C.OriginM + I * MacroM, C.OriginM + J * MacroM, Mask[Idx]);
                    PlateData[Idx] = (uint8)Cell.PlateId;
                    CrustData[Idx] = Cell.Crust;
                    Write16(UpliftData, Idx, Cell.UpliftCenti);
                    FaultData[Idx] = Cell.Faults;
                    VolcData[Idx] = (uint8)Cell.Volcanism;
                }
            });
    }
    OutReport.MacroMs = (FPlatformTime::Seconds() - T) * 1000.0;

    // =================================================================
    // 2) Volcans (sequentiel, ordre fixe) : points chauds, puis arcs et rifts, puis empreinte sur la grille macro.
    // =================================================================
    T = FPlatformTime::Seconds();
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(WorldMap_TectonicsVolcanoes);
        TArray<FWorldMapVolcano>& Volcanoes = OutReport.Volcanoes;
        uint8* UpliftData = Map.GetMutableFieldData(EWorldMapField::Uplift);
        uint8* VolcData = Map.GetMutableFieldData(EWorldMapField::Volcanism);
        const uint8* CrustData = Map.GetFieldData(EWorldMapField::CrustType);
        const uint8* PlateData = Map.GetFieldData(EWorldMapField::PlateId);

        auto MacroIndexAt = [&](int64 X, int64 Y) -> int64
            {
                const int64 I = FMath::Clamp<int64>(FloorDiv(X - C.OriginM + MacroM / 2, MacroM), 0, NM - 1);
                const int64 J = FMath::Clamp<int64>(FloorDiv(Y - C.OriginM + MacroM / 2, MacroM), 0, NM - 1);
                return J * NM + I;
            };

        // ---- Points chauds : dans l'ellipse de l'ile un peu elargie (des volcans peuvent sortir de la mer). ----
        struct FSwell { int64 X; int64 Y; };
        TArray<FSwell> Swells;
        const int64 Range = C.RadiusM * 115 / 100;
        for (int32 H = 0; H < P.NumHotspots; ++H)
        {
            for (int32 Attempt = 0; Attempt < 32; ++Attempt)
            {
                const int64 X = (int64)(Hash32(C.Seed, H, Attempt, SaltHotspot) % (uint32)(2 * Range + 1)) - Range;
                const int64 Y = (int64)(Hash32(C.Seed, H, Attempt, SaltHotspot + 1) % (uint32)(2 * Range + 1)) - Range;
                const int64 XS = FloorDiv(X * 1000, C.AspectX);
                const int64 YS = FloorDiv(Y * 1000, C.AspectY);
                if (XS * XS + YS * YS > Range * Range)
                {
                    continue;
                }
                bool bTooClose = false;
                for (const FSwell& S : Swells)
                {
                    bTooClose |= (S.X - X) * (S.X - X) + (S.Y - Y) * (S.Y - Y) < (150 * Km) * (150 * Km);
                }
                if (bTooClose)
                {
                    continue;
                }
                Swells.Add({ X, Y });

                FWorldMapVolcano Main;
                Main.Kind = EWorldMapVolcanoKind::Hotspot;
                Main.XM = X;
                Main.YM = Y;
                Main.HeightM = HashRange(Hash32(C.Seed, H, 0, SaltHotspot + 2), P.HotspotConeM * 8 / 10, FMath::Max(P.HotspotConeM * 8 / 10, P.HotspotConeM * 12 / 10));
                Main.RadiusM = P.HotspotConeRadiusKm * (int32)Km;
                Main.Intensity = 255;
                Volcanoes.Add(Main);

                // La plaque glisse sur le point chaud fixe : ses anciens volcans sont emportes DANS le sens de son mouvement.
                const int32 PlateIndex = (int32)PlateData[MacroIndexAt(X, Y)] - 1;
                if (C.Plates.IsValidIndex(PlateIndex))
                {
                    const int64 VX = C.Plates[PlateIndex].VelXMmPerYear;
                    const int64 VY = C.Plates[PlateIndex].VelYMmPerYear;
                    const int64 VL = ISqrt(VX * VX + VY * VY);
                    for (int32 K = 1; VL > 0 && K <= P.HotspotTrailCount; ++K)
                    {
                        FWorldMapVolcano Old = Main;
                        Old.Kind = EWorldMapVolcanoKind::HotspotTrail;
                        Old.XM = X + VX * P.HotspotTrailSpacingKm * Km * K / VL;
                        Old.YM = Y + VY * P.HotspotTrailSpacingKm * Km * K / VL;
                        // Plus vieux = plus use : hauteur et activite decroissent avec le rang.
                        Old.HeightM = Main.HeightM * (P.HotspotTrailCount + 1 - K) / (P.HotspotTrailCount + 1);
                        Old.Intensity = 200 * (P.HotspotTrailCount + 1 - K) / (P.HotspotTrailCount + 1);
                        const bool bInside = Old.XM > C.OriginM && Old.XM < C.OriginM + C.DomainM && Old.YM > C.OriginM && Old.YM < C.OriginM + C.DomainM;
                        if (bInside)
                        {
                            Volcanoes.Add(Old);
                        }
                    }
                }
                break;
            }
        }

        // ---- Arcs et rifts : au plus un volcan par carre de VolcanoSpacingKm, la ou la bande volcanique est forte. ----
        const int32 Block = (int32)FMath::Max<int64>(1, (int64)P.VolcanoSpacingKm * Km / MacroM);
        const int32 NumBlocks = (NM + Block - 1) / Block;
        for (int32 BY = 0; BY < NumBlocks; ++BY)
        {
            for (int32 BX = 0; BX < NumBlocks; ++BX)
            {
                int64 Best = -1;
                uint32 BestHash = 0;
                bool bBestIsArc = false;
                for (int32 J = BY * Block; J < FMath::Min(NM, (BY + 1) * Block); ++J)
                {
                    for (int32 I = BX * Block; I < FMath::Min(NM, (BX + 1) * Block); ++I)
                    {
                        const int64 Idx = (int64)J * NM + I;
                        const bool bArc = CrustData[Idx] == (uint8)EWorldMapCrust::VolcanicArc && VolcData[Idx] >= ArcVolcanoMinVolcanism;
                        const bool bRift = CrustData[Idx] == (uint8)EWorldMapCrust::Rift && VolcData[Idx] >= RiftVolcanoMinVolcanism;
                        if (!bArc && !bRift)
                        {
                            continue;
                        }
                        // Le candidat de plus grand hachage : un tirage au sort sans biais de position.
                        const uint32 Hc = Hash32(C.Seed, I, J, SaltVolcano);
                        if (Best < 0 || Hc > BestHash)
                        {
                            Best = Idx;
                            BestHash = Hc;
                            bBestIsArc = bArc;
                        }
                    }
                }
                if (Best < 0)
                {
                    continue;
                }
                const int64 VXM = C.OriginM + (Best % NM) * MacroM;
                const int64 VYM = C.OriginM + (Best / NM) * MacroM;
                // Pas de volcan dans la bande de bord (mer profonde, hors de toute vue), ni colle a un volcan deja pose
                // (les carres voisins peuvent choisir deux cellules a quelques km l'une de l'autre).
                const int64 EdgeDist = FMath::Min(FMath::Min(VXM - C.OriginM, C.OriginM + C.DomainM - VXM), FMath::Min(VYM - C.OriginM, C.OriginM + C.DomainM - VYM));
                if (EdgeDist < 2 * (int64)P.EdgeMarginKm * Km)
                {
                    continue;
                }
                const int64 MinGapM = (int64)P.VolcanoSpacingKm * Km * 2 / 3;
                bool bCrowded = false;
                for (const FWorldMapVolcano& Other : Volcanoes)
                {
                    bCrowded |= (Other.XM - VXM) * (Other.XM - VXM) + (Other.YM - VYM) * (Other.YM - VYM) < MinGapM * MinGapM;
                }
                if (bCrowded)
                {
                    continue;
                }
                const int32 Chance = bBestIsArc ? P.ArcVolcanoChancePct : P.RiftVolcanoChancePct;
                if ((int32)(Hash32(C.Seed, BX, BY, SaltVolcano + 1) % 100u) >= Chance)
                {
                    continue;
                }
                FWorldMapVolcano V;
                V.Kind = bBestIsArc ? EWorldMapVolcanoKind::Arc : EWorldMapVolcanoKind::Rift;
                V.XM = VXM;
                V.YM = VYM;
                const int32 HMin = bBestIsArc ? P.ArcConeMinM : P.RiftConeMinM;
                const int32 HMax = bBestIsArc ? P.ArcConeMaxM : P.RiftConeMaxM;
                const int32 RMin = (bBestIsArc ? P.ArcConeRadiusMinKm : P.RiftConeRadiusMinKm) * (int32)Km;
                const int32 RMax = (bBestIsArc ? P.ArcConeRadiusMaxKm : P.RiftConeRadiusMaxKm) * (int32)Km;
                V.HeightM = HashRange(Hash32(C.Seed, BX, BY, SaltVolcano + 2), HMin, FMath::Max(HMin, HMax));
                V.RadiusM = HashRange(Hash32(C.Seed, BX, BY, SaltVolcano + 3), RMin, FMath::Max(RMin, RMax));
                V.Intensity = bBestIsArc ? 255 : 200;
                Volcanoes.Add(V);
            }
        }

        // ---- Empreinte sur la grille macro. Addition et maximum sont commutatifs : l'ordre ne change rien. ----
        auto ForMacroDisc = [&](int64 X, int64 Y, int64 Radius, TFunctionRef<void(int64 Idx, int64 R)> Fn)
            {
                const int32 I0 = (int32)FMath::Clamp<int64>(FloorDiv(X - Radius - C.OriginM, MacroM), 0, NM - 1);
                const int32 I1 = (int32)FMath::Clamp<int64>(FloorDiv(X + Radius - C.OriginM, MacroM) + 1, 0, NM - 1);
                const int32 J0 = (int32)FMath::Clamp<int64>(FloorDiv(Y - Radius - C.OriginM, MacroM), 0, NM - 1);
                const int32 J1 = (int32)FMath::Clamp<int64>(FloorDiv(Y + Radius - C.OriginM, MacroM) + 1, 0, NM - 1);
                for (int32 J = J0; J <= J1; ++J)
                {
                    for (int32 I = I0; I <= I1; ++I)
                    {
                        const int64 DX = C.OriginM + I * MacroM - X;
                        const int64 DY = C.OriginM + J * MacroM - Y;
                        const int64 R = ISqrt(DX * DX + DY * DY);
                        if (R < Radius)
                        {
                            Fn((int64)J * NM + I, R);
                        }
                    }
                }
            };
        const int64 SwellM = (int64)P.HotspotSwellKm * Km;
        for (const FSwell& S : Swells)
        {
            ForMacroDisc(S.X, S.Y, SwellM, [&](int64 Idx, int64 R)
                {
                    Write16(UpliftData, Idx, Read16(UpliftData, Idx) + (int32)((P.HotspotSwellGain * BellM(R, SwellM)) >> 16));
                });
        }
        for (const FWorldMapVolcano& V : Volcanoes)
        {
            const int64 Reach = 2 * (int64)V.RadiusM;   // le volcanisme deborde du cone (sources chaudes, coulees)
            ForMacroDisc(V.XM, V.YM, Reach, [&](int64 Idx, int64 R)
                {
                    const int32 Here = (int32)((V.Intensity * BellM(R, Reach)) >> 16);
                    VolcData[Idx] = (uint8)FMath::Max<int32>(VolcData[Idx], FMath::Min(Here, 255));
                });
        }
    }
    OutReport.VolcanoMs = (FPlatformTime::Seconds() - T) * 1000.0;

    // =================================================================
    // 3) Grille de relief : masque continental fin (la vraie cote).
    // =================================================================
    T = FPlatformTime::Seconds();
    TArray<uint8> LandArray;
    LandArray.SetNumUninitialized(NR * NR);
    uint8* Land = LandArray.GetData();
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(WorldMap_TectonicsReliefMask);
        const int32 ReliefOctaves = OctavesDownTo((int64)P.CoastPeriodKm * Km, ReliefM);
        ParallelFor(NR, [&](int32 J)
            {
                for (int32 I = 0; I < NR; ++I)
                {
                    Land[(int64)J * NR + I] = ContinentalMask(C, C.OriginM + I * ReliefM, C.OriginM + J * ReliefM, ReliefOctaves) > C.Threshold ? 1 : 0;
                }
            });
    }
    OutReport.ReliefMaskMs = (FPlatformTime::Seconds() - T) * 1000.0;

    // =================================================================
    // 4) Distance a la cote (chanfrein 5-7 : 5 = un pas droit, 7 = un pas en diagonale, erreur < 4 %).
    //    Pour chaque cellule : distance a la plus proche cellule de L'AUTRE classe (terre ou mer).
    //    SEQUENTIEL : chaque cellule depend de ses voisines deja traitees ; deux passes en sens opposes.
    // =================================================================
    T = FPlatformTime::Seconds();
    TArray<uint16> DistArray;
    DistArray.SetNumUninitialized(NR * NR);
    uint16* Dist = DistArray.GetData();
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(WorldMap_TectonicsCoastDistance);
        constexpr int32 Inf = MAX_uint16;
        // Initialisation : une cellule qui touche l'autre classe est au bord (5 ou 7), les autres a l'infini.
        for (int32 J = 0; J < NR; ++J)
        {
            for (int32 I = 0; I < NR; ++I)
            {
                const uint8 Own = Land[(int64)J * NR + I];
                int32 Best = Inf;
                for (int32 DJ = -1; DJ <= 1; ++DJ)
                {
                    for (int32 DI = -1; DI <= 1; ++DI)
                    {
                        const int32 NI = I + DI;
                        const int32 NJ = J + DJ;
                        if ((DI == 0 && DJ == 0) || NI < 0 || NJ < 0 || NI >= NR || NJ >= NR)
                        {
                            continue;
                        }
                        if (Land[(int64)NJ * NR + NI] != Own)
                        {
                            Best = FMath::Min(Best, (DI != 0 && DJ != 0) ? 7 : 5);
                        }
                    }
                }
                Dist[(int64)J * NR + I] = (uint16)Best;
            }
        }
        // Voisins deja vus dans la passe avant (haut-gauche) ; la passe arriere utilise les memes, en miroir.
        static constexpr int32 FwdDI[4] = { -1, 0, 1, -1 };
        static constexpr int32 FwdDJ[4] = { -1, -1, -1, 0 };
        static constexpr int32 FwdW[4] = { 7, 5, 7, 5 };
        auto Relax = [&](int32 I, int32 J, int32 Sign)
            {
                const int64 Idx = (int64)J * NR + I;
                const uint8 Own = Land[Idx];
                int32 V = Dist[Idx];
                for (int32 K = 0; K < 4; ++K)
                {
                    const int32 NI = I + Sign * FwdDI[K];
                    const int32 NJ = J + Sign * FwdDJ[K];
                    if (NI < 0 || NJ < 0 || NI >= NR || NJ >= NR)
                    {
                        continue;
                    }
                    const int64 NIdx = (int64)NJ * NR + NI;
                    if (Land[NIdx] == Own)
                    {
                        V = FMath::Min(V, (int32)Dist[NIdx] + FwdW[K]);   // on ne traverse jamais la cote
                    }
                }
                Dist[Idx] = (uint16)FMath::Min(V, Inf);
            };
        for (int32 J = 0; J < NR; ++J)
        {
            for (int32 I = 0; I < NR; ++I)
            {
                Relax(I, J, +1);
            }
        }
        for (int32 J = NR - 1; J >= 0; --J)
        {
            for (int32 I = NR - 1; I >= 0; --I)
            {
                Relax(I, J, -1);
            }
        }
    }
    OutReport.DistanceMs = (FPlatformTime::Seconds() - T) * 1000.0;

    // =================================================================
    // 5) Altitude. D'abord les cones (sequentiel, par maximum) dans le champ Height lui-meme, qui sert de
    //    tampon (pas de memoire en plus) ; puis la passe parallele lit le cone de SA cellule et ecrit l'altitude finale.
    // =================================================================
    T = FPlatformTime::Seconds();
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(WorldMap_TectonicsHeight);
        uint8* HeightData = Map.GetMutableFieldData(EWorldMapField::Height);   // tout a 0 apres Allocate

        for (const FWorldMapVolcano& V : OutReport.Volcanoes)
        {
            const int64 Radius = V.RadiusM;
            const int32 I0 = (int32)FMath::Clamp<int64>(FloorDiv(V.XM - Radius - C.OriginM, ReliefM), 0, NR - 1);
            const int32 I1 = (int32)FMath::Clamp<int64>(FloorDiv(V.XM + Radius - C.OriginM, ReliefM) + 1, 0, NR - 1);
            const int32 J0 = (int32)FMath::Clamp<int64>(FloorDiv(V.YM - Radius - C.OriginM, ReliefM), 0, NR - 1);
            const int32 J1 = (int32)FMath::Clamp<int64>(FloorDiv(V.YM + Radius - C.OriginM, ReliefM) + 1, 0, NR - 1);
            for (int32 J = J0; J <= J1; ++J)
            {
                for (int32 I = I0; I <= I1; ++I)
                {
                    const int64 DX = C.OriginM + I * ReliefM - V.XM;
                    const int64 DY = C.OriginM + J * ReliefM - V.YM;
                    const int64 Units = ConeHeightCm(V, ISqrt(DX * DX + DY * DY)) / WorldMapHeightUnitCm;
                    const int64 Idx = (int64)J * NR + I;
                    Write16(HeightData, Idx, FMath::Max(Read16(HeightData, Idx), (int32)FMath::Min<int64>(Units, MAX_int16)));
                }
            }
        }

        const int64 SeaLevelCm = (int64)Map.GetSeaLevelVox() * Map.GetVoxelSizeCm();
        const int64 ShelfM = (int64)P.ShelfWidthKm * Km;
        const int64 SlopeM = (int64)P.SlopeWidthKm * Km;
        ParallelFor(NR, [&](int32 J)
            {
                for (int32 I = 0; I < NR; ++I)
                {
                    const int64 Idx = (int64)J * NR + I;
                    const int64 X = C.OriginM + I * ReliefM;
                    const int64 Y = C.OriginM + J * ReliefM;
                    const int64 DistM = (int64)Dist[Idx] * ReliefM / 5;        // 5 unites de chanfrein = un pas de grille
                    const int64 U = SampleUpliftCenti(Map, C, X, Y);           // centiemes de mm/an
                    int64 ElevCm = 0;
                    if (Land[Idx])
                    {
                        // Plaine qui monte doucement depuis la cote, plus le relief tectonique (centiemes de mm/an x m par mm/an = cm).
                        ElevCm = FMath::Min<int64>(DistM * P.CoastRiseMPerKm / 1000, P.PlainMaxM) * 100;
                        ElevCm += U * (U > 0 ? P.LandReliefPerUpliftM : P.LandSubsidencePerUpliftM);
                        const int64 Noise = FbmQ15(C.Seed, SaltLandNoise, X, Y, LandNoisePeriodM, 5);
                        ElevCm += FloorDiv(Noise * ((int64)P.LandNoiseM * 100 + FMath::Abs(U) * P.LandReliefPerUpliftM * 3 / 10), 32768);
                        ElevCm = SoftLimitCm(ElevCm, LandKneeCm, LandFloorCm);   // la terre reste au-dessus de la mer
                    }
                    else
                    {
                        // Plateau (largeur +-50 % selon un bruit, 5 km au moins), talus, plaine abyssale.
                        const int64 Shelf = FMath::Max<int64>(5 * Km, FloorDiv(ShelfM * (One16 + (int64)FbmQ15(C.Seed, SaltShelf, X, Y, ShelfNoisePeriodM, 3) * 2), One16));
                        int64 DepthCm = 0;
                        if (DistM < Shelf)
                        {
                            DepthCm = (int64)P.ShelfDepthM * 100 * DistM / Shelf;
                        }
                        else if (DistM < Shelf + SlopeM)
                        {
                            const int64 TS = ((DistM - Shelf) << 16) / SlopeM;
                            DepthCm = (int64)P.ShelfDepthM * 100 + (((int64)(P.AbyssDepthM - P.ShelfDepthM) * 100 * SmoothQ16(TS)) >> 16);
                        }
                        else
                        {
                            DepthCm = (int64)P.AbyssDepthM * 100;
                        }
                        // Dorsales (soulevement positif) vers le haut, fosses (negatif) vers le bas.
                        ElevCm = SoftLimitCm(-DepthCm + U * P.OceanReliefPerUpliftM, SeaKneeCm, SeaCeilingCm);   // la mer reste sous l'eau
                    }
                    ElevCm += (int64)Read16(HeightData, Idx) * WorldMapHeightUnitCm;   // le cone pose a l'etape precedente
                    Write16(HeightData, Idx, (int32)FMath::Clamp<int64>(FloorDiv(SeaLevelCm + ElevCm, WorldMapHeightUnitCm), MIN_int16, MAX_int16));
                }
            });
    }
    OutReport.HeightMs = (FPlatformTime::Seconds() - T) * 1000.0;

    ComputeFieldStats(Map, OutReport);
    return true;
}

void FWorldMapTectonics::ComputeFieldStats(const FWorldMap& Map, FWorldMapTectonicReport& InOutReport)
{
    using namespace WorldMapTecto;
    TRACE_CPUPROFILER_EVENT_SCOPE(WorldMap_TectonicsStats);
    const FWorldMapParams& MP = Map.GetParams();

    // Relief : surface emergee et extremes (en m par rapport au niveau de la mer).
    const int32 NR = Map.GetSize(EWorldMapGrid::Relief);
    const int64 SeaUnits = FloorDiv((int64)Map.GetSeaLevelVox() * Map.GetVoxelSizeCm(), WorldMapHeightUnitCm);
    const uint8* HeightData = Map.GetFieldData(EWorldMapField::Height);
    int64 LandCells = 0;
    int32 MinU = MAX_int32;
    int32 MaxU = MIN_int32;
    for (int64 Idx = 0; Idx < (int64)NR * NR; ++Idx)
    {
        const int32 H = Read16(HeightData, Idx);
        LandCells += (H > SeaUnits) ? 1 : 0;
        MinU = FMath::Min(MinU, H);
        MaxU = FMath::Max(MaxU, H);
    }
    InOutReport.LandKm2 = LandCells * MP.ReliefCellM * MP.ReliefCellM / (Km * Km);
    InOutReport.MinElevationM = (int32)((MinU - SeaUnits) * WorldMapHeightUnitCm / 100);
    InOutReport.MaxElevationM = (int32)((MaxU - SeaUnits) * WorldMapHeightUnitCm / 100);

    // Macro : croutes et failles.
    const int32 NM = Map.GetSize(EWorldMapGrid::Macro);
    const uint8* CrustData = Map.GetFieldData(EWorldMapField::CrustType);
    const uint8* FaultData = Map.GetFieldData(EWorldMapField::Faults);
    for (int32 K = 0; K < 4; ++K)
    {
        InOutReport.CrustCells[K] = 0;
    }
    InOutReport.FaultCells = 0;
    for (int64 Idx = 0; Idx < (int64)NM * NM; ++Idx)
    {
        if (CrustData[Idx] < 4)
        {
            ++InOutReport.CrustCells[CrustData[Idx]];
        }
        InOutReport.FaultCells += (FaultData[Idx] != 0) ? 1 : 0;
    }
}
