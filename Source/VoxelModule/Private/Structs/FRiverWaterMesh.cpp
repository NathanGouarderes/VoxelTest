#include "../../Public/Structs/FRiverWaterMesh.h"

void BuildRiverWaterStrips(const FRiverTrace& R, const FRiverParams& P, int32 VoxelSize,
    float BankMarginM, float UVTileM, TArray<FRiverWaterStrip>& OutStrips)
{
    // Garde : sans ComputeHydraulics, WidthM et WaterDepthM sont vides -> lecture hors tableau.
    const int32 N = R.Points.Num();
    if (N < 2 || R.WidthM.Num() != N || R.WaterDepthM.Num() != N || R.NaturalHeights.Num() != N)
    {
        return;
    }

    const double VoxPerM = 100.0 / (double)FMath::Max(VoxelSize, 1);
    const double Cm = (double)FMath::Max(VoxelSize, 1);              // cm par voxel
    const int32  M = FMath::Max(P.MaxPointsPerZone, 2);              // meme garde-fou que FRiverGenerator
    const double Slope = FMath::Max((double)P.BankSlope, 0.05);      // on divise par elle
    const double Margin = (double)FMath::Max(BankMarginM, 0.0f) * VoxPerM;
    const double TileM = FMath::Max((double)UVTileM, 0.01);

    // Point mouille = le lit est sous le sol naturel (chenal reellement creuse).
    // Point sec = lit au-dessus du fond (lac profond) : pas d'eau tant que les lacs n'existent pas.
    auto IsWet = [&R](int32 k) { return R.Points[k].Z < R.NaturalHeights[k]; };

    int32 i = 0;
    while (i < N)
    {
        if (!IsWet(i))
        {
            ++i;                                   // point sec : on passe au suivant
            continue;
        }

        const int32 Start = i;                     // premier point mouille de la serie
        while (i < N && IsWet(i))
        {
            ++i;                                   // avance jusqu'au premier point sec (ou la fin)
        }
        const int32 End = i - 1;                   // dernier point mouille, INCLUS

        if (End - Start + 1 < 2)
        {
            continue;                              // point isole : pas de quad possible
        }

        FRiverWaterStrip Strip;
        const int32 Count = End - Start + 1;
        Strip.Positions.Reserve(2 * Count);
        Strip.Tangents.Reserve(Count);
        Strip.UVs.Reserve(2 * Count);

        double    PrevSurface = TNumericLimits<double>::Max();   // l'eau ne remonte jamais vers l'aval
        double    DistM = 0.0;                                   // distance parcourue, pour les UV
        FVector2D CPrev = FVector2D::ZeroVector;

        for (int32 k = Start; k <= End; ++k)
        {
            // 1) Surface (voxels). Au moins 5 cm d'eau ; Min : jamais plus haut que le point amont.
            //    Jamais sous le fond : PrevSurface >= fond amont + 5 cm >= fond courant + 5 cm.
            const double Bed = (double)R.Points[k].Z;
            const double Depth = FMath::Max((double)R.WaterDepthM[k], 0.05) * VoxPerM;
            const double Surface = FMath::Min(Bed + Depth, PrevSurface);
            PrevSurface = Surface;

            // 2) Direction : difference CENTREE, bornee a la serie (un voisin hors serie est un point sec).
            //    Aux virages a 45 degres de D8, donne la bissectrice : pas de pli dans le ruban.
            const int32 A = FMath::Max(k - 1, Start);
            const int32 B = FMath::Min(k + 1, End);
            const FVector2D Dir2 = FVector2D(R.Points[B].X - R.Points[A].X,
                R.Points[B].Y - R.Points[A].Y).GetSafeNormal();
            const FVector2D Left(-Dir2.Y, Dir2.X);    // rotation de 90 degres : rive gauche

            // 3) Demi-largeur (voxels). Largeur du TRONCON de zone qui contient k, comme MakeZones :
            //    troncons [0, M-1], [M-1, 2(M-1)]... largeur = WidthM[fin du troncon].
            //    Un point de jonction prend le troncon aval (plus large) : cote prudent.
            const int32  ZoneEnd = FMath::Min((k / (M - 1) + 1) * (M - 1), N - 1);
            const double HalfBed = 0.5 * (double)R.WidthM[ZoneEnd] * VoxPerM;   // = Z.HalfWidth de MakeZones
            const double HalfWater = HalfBed + Depth / Slope + Margin;          // jusqu'a la berge, + marge cachee

            // 4) Origine : fixee AVANT le premier Add, les sommets lui sont relatifs.
            const FVector2D C(R.Points[k].X, R.Points[k].Y);                    // voxels (double)
            if (k == Start)
            {
                Strip.Origin = FVector(C.X * Cm, C.Y * Cm, Surface * Cm);
            }
            else
            {
                // 5) Distance le long du ruban, en m.
                DistM += FVector2D::Distance(C, CPrev) / VoxPerM;
            }

            // 6) Deux sommets, GAUCHE PUIS DROITE (indices 2k, 2k+1 du ruban).
            //    Soustraction en double, conversion en float APRES : pas de perte de precision loin de l'origine.
            const FVector WL((C.X + Left.X * HalfWater) * Cm, (C.Y + Left.Y * HalfWater) * Cm, Surface * Cm);
            const FVector WR((C.X - Left.X * HalfWater) * Cm, (C.Y - Left.Y * HalfWater) * Cm, Surface * Cm);
            Strip.Positions.Add(FVector3f(WL - Strip.Origin));
            Strip.Positions.Add(FVector3f(WR - Strip.Origin));

            // 7) Sens d'ecoulement, pour le defilement du materiau.
            Strip.Tangents.Add(FVector3f((float)Dir2.X, (float)Dir2.Y, 0.0f));

            // 8) UV dans le meme ordre que les positions. FVector2f (32 bits) : U atteint plusieurs milliers.
            const float U = (float)(DistM / TileM);
            Strip.UVs.Add(FVector2f(U, 0.0f));
            Strip.UVs.Add(FVector2f(U, 1.0f));

            CPrev = C;
        }

        // Un oubli dans la boucle casserait la correspondance sommet <-> UV <-> tangente.
        check(Strip.Positions.Num() == 2 * Strip.Tangents.Num() && Strip.UVs.Num() == Strip.Positions.Num());

        OutStrips.Add(MoveTemp(Strip));   // deplace les trois tableaux, aucune copie
    }
}