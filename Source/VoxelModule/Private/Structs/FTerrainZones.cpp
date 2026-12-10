#include "../../Public/Structs/FTerrainZones.h"

namespace
{
    /** 1 dans le coeur (D <= 0), 0 au-dela de F, raccord lisse (smoothstep) entre les deux. */
    FORCEINLINE float ZoneWeight(double D, double F)
    {
        if (D <= 0.0)
        {
            return 1.0f;
        }
        if (F <= 0.0 || D >= F)
        {
            return 0.0f;
        }
        const double T = 1.0 - D / F;
        return (float)(T * T * (3.0 - 2.0 * T));
    }

    FORCEINLINE int32 CellOf(double V)
    {
        return (int32)FMath::FloorToDouble(V / (double)FTerrainZoneSet::CellSize);
    }

    bool IsFiniteD(double V) { return FMath::IsFinite(V); }

    /** Point le plus proche sur le segment [A, B] : distance et altitude interpolee. */
    FORCEINLINE void NearestOnSegment(const FTerrainZonePoint& A, const FTerrainZonePoint& B, double X, double Y,
        double& OutDist, double& OutZ)
    {
        const double DX = B.X - A.X, DY = B.Y - A.Y;
        const double L2 = DX * DX + DY * DY;
        double T = 0.0;
        if (L2 > 0.0)
        {
            T = FMath::Clamp(((X - A.X) * DX + (Y - A.Y) * DY) / L2, 0.0, 1.0);
        }
        const double QX = A.X + T * DX - X, QY = A.Y + T * DY - Y;
        OutDist = FMath::Sqrt(QX * QX + QY * QY);
        OutZ = (double)A.Z + T * ((double)B.Z - (double)A.Z);
    }
}

double FTerrainZone::InfluenceRadius() const
{
    switch (Type)
    {
    case ETerrainZoneType::Plateau: return (double)Radius + (double)Falloff;
    default:                        return (double)HalfWidth + (double)Falloff;
    }
}

void FTerrainZone::GetInfluenceBounds(double& MinX, double& MinY, double& MaxX, double& MaxY) const
{
    const double R = InfluenceRadius();
    if (Type == ETerrainZoneType::Plateau)
    {
        MinX = CenterX - R; MaxX = CenterX + R;
        MinY = CenterY - R; MaxY = CenterY + R;
        return;
    }
    MinX = MinY = TNumericLimits<double>::Max();
    MaxX = MaxY = TNumericLimits<double>::Lowest();
    for (const FTerrainZonePoint& P : Points)
    {
        MinX = FMath::Min(MinX, P.X - R); MaxX = FMath::Max(MaxX, P.X + R);
        MinY = FMath::Min(MinY, P.Y - R); MaxY = FMath::Max(MaxY, P.Y + R);
    }
}

bool FTerrainZone::GetMaxImposedZ(float& OutZ) const
{
    if (Type == ETerrainZoneType::Plateau)
    {
        OutZ = TargetZ;
        return true;
    }
    if (Type == ETerrainZoneType::Path && Points.Num() > 0)
    {
        OutZ = Points[0].Z;
        for (const FTerrainZonePoint& P : Points)
        {
            OutZ = FMath::Max(OutZ, P.Z);
        }
        return true;
    }
    return false;   // un lit ne fait que creuser
}

TSharedPtr<const FTerrainZoneSet, ESPMode::ThreadSafe> FTerrainZoneSet::Build(TArray<FTerrainZone> InZones, int32* OutRejected)
{
    TSharedPtr<FTerrainZoneSet, ESPMode::ThreadSafe> Set = MakeShared<FTerrainZoneSet, ESPMode::ThreadSafe>();
    int32 Rejected = 0;

    // 1) Validation : une zone fausse ne doit pas casser le monde (NaN, rayon nul, polyligne d'un point...).
    for (FTerrainZone& Z : InZones)
    {
        bool bOk = IsFiniteD(Z.Falloff) && Z.Falloff >= 0.0f;
        if (Z.Type == ETerrainZoneType::Plateau)
        {
            bOk = bOk && Z.Radius > 0.0f && IsFiniteD(Z.CenterX) && IsFiniteD(Z.CenterY) && IsFiniteD(Z.TargetZ);
        }
        else
        {
            bOk = bOk && Z.Points.Num() >= 2 && IsFiniteD(Z.HalfWidth) && Z.HalfWidth >= 0.0f;
            for (const FTerrainZonePoint& P : Z.Points)
            {
                bOk = bOk && IsFiniteD(P.X) && IsFiniteD(P.Y) && IsFiniteD(P.Z);
            }
            if (Z.Type == ETerrainZoneType::RiverBed)
            {
                bOk = bOk && Z.BankSlope > 0.0f && IsFiniteD(Z.BankSlope);
            }
        }
        if (bOk)
        {
            // Garde-fou : une zone qui couvrirait plus d'un million de cellules (~260 km de cote) est refusee.
            double MinX, MinY, MaxX, MaxY;
            Z.GetInfluenceBounds(MinX, MinY, MaxX, MaxY);
            const double Cells = (double)(CellOf(MaxX) - CellOf(MinX) + 1) * (double)(CellOf(MaxY) - CellOf(MinY) + 1);
            bOk = Cells <= 1.0e6;
        }
        if (bOk)
        {
            Set->Zones.Add(MoveTemp(Z));
        }
        else
        {
            ++Rejected;
        }
    }

    // 2) Ordre d'application FIXE : (Priority, Id). Meme resultat sur toutes les machines.
    Set->Zones.Sort([](const FTerrainZone& A, const FTerrainZone& B)
        {
            return A.Priority != B.Priority ? A.Priority < B.Priority : A.Id < B.Id;
        });

    // 3) Grille : chaque zone (ou chaque segment) s'inscrit dans les cellules de sa boite d'influence.
    //    Les entrees d'une cellule restent dans l'ordre d'application, segments d'une zone contigus.
    for (int32 Zi = 0; Zi < Set->Zones.Num(); ++Zi)
    {
        const FTerrainZone& Z = Set->Zones[Zi];
        float ImposedZ;
        if (Z.GetMaxImposedZ(ImposedZ))
        {
            Set->MaxImposedZ = FMath::Max(Set->MaxImposedZ, ImposedZ);
        }
        // Polyligne : on inscrit les segments un peu plus loin que l'influence (+ Blend, voir Evaluate) pour
        // que le melange des altitudes voie les MEMES segments de part et d'autre d'une frontiere de cellule.
        const double R = Z.InfluenceRadius()
            + ((Z.Type == ETerrainZoneType::Plateau) ? 0.0 : FMath::Max((double)Z.HalfWidth, 1.0));
        const int32 NumSeg = (Z.Type == ETerrainZoneType::Plateau) ? 1 : Z.Points.Num() - 1;
        for (int32 S = 0; S < NumSeg; ++S)
        {
            double MinX, MinY, MaxX, MaxY;
            if (Z.Type == ETerrainZoneType::Plateau)
            {
                Z.GetInfluenceBounds(MinX, MinY, MaxX, MaxY);
            }
            else
            {
                const FTerrainZonePoint& A = Z.Points[S];
                const FTerrainZonePoint& B = Z.Points[S + 1];
                MinX = FMath::Min(A.X, B.X) - R; MaxX = FMath::Max(A.X, B.X) + R;
                MinY = FMath::Min(A.Y, B.Y) - R; MaxY = FMath::Max(A.Y, B.Y) + R;
            }
            for (int32 CY = CellOf(MinY); CY <= CellOf(MaxY); ++CY)
            {
                for (int32 CX = CellOf(MinX); CX <= CellOf(MaxX); ++CX)
                {
                    FEntry E;
                    E.Zone = Zi;
                    E.Segment = (Z.Type == ETerrainZoneType::Plateau) ? -1 : S;
                    Set->Grid.FindOrAdd(FIntPoint(CX, CY)).Add(E);
                }
            }
        }
    }

    if (OutRejected)
    {
        *OutRejected = Rejected;
    }
    return Set;
}

float FTerrainZoneSet::ApplyHeight(double X, double Y, float NaturalHeight) const
{
    return Evaluate(X, Y, NaturalHeight).Height;
}

FTerrainZoneSample FTerrainZoneSet::Evaluate(double X, double Y, float NaturalHeight) const
{
    FTerrainZoneSample Out;
    Out.Height = NaturalHeight;

    const TArray<FEntry>* Entries = Grid.Find(FIntPoint(CellOf(X), CellOf(Y)));
    if (!Entries)
    {
        return Out;   // cas courant : aucune zone ici, cout = une recherche
    }

    double H = (double)NaturalHeight;
    const int32 N = Entries->Num();
    int32 i = 0;
    while (i < N)
    {
        const int32 Zi = (*Entries)[i].Zone;
        const FTerrainZone& Z = Zones[Zi];

        if (Z.Type == ETerrainZoneType::Plateau)
        {
            const double DX = X - Z.CenterX, DY = Y - Z.CenterY;
            const double D = FMath::Sqrt(DX * DX + DY * DY) - (double)Z.Radius;
            const float W = ZoneWeight(D, Z.Falloff);
            H += ((double)Z.TargetZ - H) * W;
            if (D <= 0.0 && Z.SurfaceMaterial != 0)
            {
                Out.SurfaceMaterial = Z.SurfaceMaterial;
            }
            ++i;
            continue;
        }

        // Polyligne : distance minimale sur les segments inscrits ici, puis altitude MELANGEE entre les
        // segments presque aussi proches. Sans ce melange, a l'interieur d'un virage, le segment le plus
        // proche change d'un voxel a l'autre et l'altitude saute (marche d'escalier sur la route).
        int32 j = i;
        double DMin = TNumericLimits<double>::Max();
        while (j < N && (*Entries)[j].Zone == Zi)
        {
            double D, SZ;
            const int32 S = (*Entries)[j].Segment;
            NearestOnSegment(Z.Points[S], Z.Points[S + 1], X, Y, D, SZ);
            DMin = FMath::Min(DMin, D);
            ++j;
        }
        const double Blend = FMath::Max((double)Z.HalfWidth, 1.0);
        double SumW = 0.0, SumZ = 0.0;
        for (int32 k = i; k < j; ++k)
        {
            double D, SZ;
            const int32 S = (*Entries)[k].Segment;
            NearestOnSegment(Z.Points[S], Z.Points[S + 1], X, Y, D, SZ);
            const double U = 1.0 - (D - DMin) / Blend;
            if (U > 0.0)
            {
                SumW += U * U;
                SumZ += U * U * SZ;
            }
        }
        const double ZRef = SumZ / SumW;   // SumW >= 1 : le segment le plus proche a U = 1
        const double DCore = DMin - (double)Z.HalfWidth;

        if (Z.Type == ETerrainZoneType::Path)
        {
            const float W = ZoneWeight(DCore, Z.Falloff);
            H += (ZRef - H) * W;
        }
        else
        {
            // Lit : fond plat a ZRef, berges qui remontent de BankSlope par voxel ; on ne fait que creuser.
            // Raccord : plein effet jusqu'a Falloff / 2 du fond, nul a Falloff (continuite au bord).
            const double Carve = ZRef + FMath::Max(DCore, 0.0) * (double)Z.BankSlope;
            const float W = ZoneWeight(DCore - 0.5 * (double)Z.Falloff, 0.5 * (double)Z.Falloff);
            H += (FMath::Min(H, Carve) - H) * W;
        }
        if (DCore <= 0.0 && Z.SurfaceMaterial != 0)
        {
            Out.SurfaceMaterial = Z.SurfaceMaterial;
        }
        i = j;
    }
    Out.Height = (float)H;
    return Out;
}

bool TerrainZonesEqual(const FTerrainZone& A, const FTerrainZone& B)
{
    if (A.Type != B.Type || A.Id != B.Id || A.Priority != B.Priority || A.CenterX != B.CenterX || A.CenterY != B.CenterY
        || A.Radius != B.Radius || A.TargetZ != B.TargetZ || A.HalfWidth != B.HalfWidth || A.Falloff != B.Falloff
        || A.BankSlope != B.BankSlope || A.SurfaceMaterial != B.SurfaceMaterial || A.Points.Num() != B.Points.Num())
    {
        return false;
    }
    for (int32 i = 0; i < A.Points.Num(); ++i)
    {
        if (A.Points[i].X != B.Points[i].X || A.Points[i].Y != B.Points[i].Y || A.Points[i].Z != B.Points[i].Z)
        {
            return false;
        }
    }
    return true;
}

void ComputeChangedZoneRects(const TArray<FTerrainZone>& Old, const TArray<FTerrainZone>& New, TArray<FTerrainZoneRect>& OutRects)
{
    TMap<int32, const FTerrainZone*> OldById, NewById;
    for (const FTerrainZone& Z : Old) { OldById.Add(Z.Id, &Z); }
    for (const FTerrainZone& Z : New) { NewById.Add(Z.Id, &Z); }

    auto AddRect = [&OutRects](const FTerrainZone& Z)
        {
            FTerrainZoneRect R;
            Z.GetInfluenceBounds(R.MinX, R.MinY, R.MaxX, R.MaxY);
            OutRects.Add(R);
        };
    for (const FTerrainZone& Z : Old)
    {
        const FTerrainZone* const* N = NewById.Find(Z.Id);
        if (!N || !TerrainZonesEqual(Z, **N))
        {
            AddRect(Z);   // retiree ou modifiee : l'ancienne empreinte redevient du terrain naturel
        }
    }
    for (const FTerrainZone& Z : New)
    {
        const FTerrainZone* const* O = OldById.Find(Z.Id);
        if (!O || !TerrainZonesEqual(Z, **O))
        {
            AddRect(Z);   // ajoutee ou modifiee : la nouvelle empreinte
        }
    }
}

bool FTerrainZoneSet::AnyInRect(double MinX, double MinY, double MaxX, double MaxY) const
{
    for (const FTerrainZone& Z : Zones)
    {
        double ZMinX, ZMinY, ZMaxX, ZMaxY;
        Z.GetInfluenceBounds(ZMinX, ZMinY, ZMaxX, ZMaxY);
        if (ZMaxX >= MinX && ZMinX <= MaxX && ZMaxY >= MinY && ZMinY <= MaxY)
        {
            return true;
        }
    }
    return false;
}
