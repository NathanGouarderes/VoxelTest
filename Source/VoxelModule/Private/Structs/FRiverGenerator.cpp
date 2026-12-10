#include "../../Public/Structs/FRiverGenerator.h"

#include "VoxelMath.h"
#include "HAL/PlatformTime.h"

// Namespace NOMME (pas anonyme) : en build unity, plusieurs .cpp sont colles dans un meme fichier,
// et deux FFloodItem dans des namespaces anonymes differents du meme blob entreraient en collision.
namespace RiverFloodPrivate
{
    /** Entree de la file de priorite de Priority-Flood. */
    struct FFloodItem
    {
        float Z;        // surface remplie de la cellule (voxels)
        int32 Index;    // index dans la grille
    };

    /** Ordre TOTAL : altitude, puis index. Deux machines sortent les cellules dans le meme ordre. */
    struct FFloodBefore
    {
        bool operator()(const FFloodItem& A, const FFloodItem& B) const
        {
            return A.Z < B.Z || (A.Z == B.Z && A.Index < B.Index);
        }
    };
}

// ============================================================================================
//  PARTIE FOURNIE : tables, constructeur, outils
// ============================================================================================

const FIntPoint FRiverGenerator::Dirs[8] =
{
    FIntPoint( 1,  0), FIntPoint( 1,  1), FIntPoint( 0,  1), FIntPoint(-1,  1),
    FIntPoint(-1,  0), FIntPoint(-1, -1), FIntPoint( 0, -1), FIntPoint( 1, -1)
};

const bool FRiverGenerator::bDiagonal[8] = { false, true, false, true, false, true, false, true };

const TCHAR* RiverEndName(ERiverEnd E)
{
    // Meme ordre que l'enum. Le static_assert casse la compilation si on ajoute une valeur sans nom.
    static const TCHAR* Names[] =
    {
        TEXT("aucune"), TEXT("mer"), TEXT("confluence"), TEXT("bord d'ile"), TEXT("boucle"),
        TEXT("MaxSteps"), TEXT("cuvette trop longue"), TEXT("canyon trop profond"), TEXT("source dans un creux"),
        TEXT("bord de region")
    };
    static_assert(UE_ARRAY_COUNT(Names) == (int32)ERiverEnd::Count, "RiverEndName : un nom par valeur de ERiverEnd");
    const int32 Index = (int32)E;
    return (Index >= 0 && Index < (int32)ERiverEnd::Count) ? Names[Index] : TEXT("?");
}

FRiverGenerator::FRiverGenerator(const FTerrainGenerator& InGen, const FRiverParams& InParams, int32 InVoxelSize)
    : Gen(InGen)        // une reference membre s'initialise OBLIGATOIREMENT ici
    , P(InParams)
{
    // Sans config, rien n'a de sens : plante en Development avec la pile d'appels.
    check(Gen.GetConfig() != nullptr);

    VoxPerM = 100.0 / (double)FMath::Max(InVoxelSize, 1);
    SeaLevel = (float)Gen.GetConfig()->Global.SeaLevel;
    Seed = (uint32)(Gen.GetConfig()->Global.MasterSeed + P.SeedOffset);

    // Garde-fous : division par zero, troncons d'un seul point (refuses par FTerrainZoneSet::Build).
    P.StepVoxels = FMath::Max(P.StepVoxels, 1);
    P.MaxPointsPerZone = FMath::Max(P.MaxPointsPerZone, 2);
    P.SourceCellSize = FMath::Max(P.SourceCellSize, 1);
}

uint32 FRiverGenerator::Checksum(const TArray<FRiverTrace>& Rivers)
{
    // Hash d'ENTIERS : une somme de flottants dependrait de l'ordre d'addition et des arrondis.
    // Z x 100 garde le centieme de voxel (1 mm).
    uint32 H = 0x9E3779B1u;
    for (const FRiverTrace& R : Rivers)
    {
        const int32 N = FMath::Min(R.Nodes.Num(), R.Points.Num());
        H = HashMix(H ^ (uint32)N);
        for (int32 i = 0; i < N; ++i)
        {
            H = HashMix(H ^ (uint32)R.Nodes[i].X);
            H = HashMix(H ^ (uint32)R.Nodes[i].Y);
            H = HashMix(H ^ (uint32)FMath::RoundToInt32(R.Points[i].Z * 100.0f));
        }
    }
    return H;
}

FIntPoint FRiverGenerator::NodeFromWorldCm(const FVector& WorldCm, int32 InVoxelSize) const
{
    const double Step = (double)FMath::Max(InVoxelSize, 1) * (double)P.StepVoxels;   // cm par noeud
    return FIntPoint(FMath::FloorToInt32(WorldCm.X / Step), FMath::FloorToInt32(WorldCm.Y / Step));
}

// ============================================================================================
//  PHASE 1 : altitude, pente, plus grande descente
// ============================================================================================

float FRiverGenerator::HeightAt(FIntPoint Node) const
{
    // Phase 9 : la grille contient deja exactement ComputeNaturalHeight. Plus rapide que le TMap.
    if (bHasGrid)
    {
        const int32 I = GridIndex(Node);
        if (I != INDEX_NONE)
        {
            return GridNatural[I];
        }
    }

    // Cache (phase 8.A) : les voisins de deux pas successifs se recouvrent, et les rivieres qui
    // se rejoignent partagent leurs noeuds. Le cache est mutable : un seul thread par generateur.
    if (const float* Found = HeightCache.Find(Node))
    {
        ++CacheHits;
        return *Found;
    }
    ++CacheMisses;

    // Produit en double : pas de debordement int32 si le pas grandit, et un seul arrondi (vers float, a l'appel).
    const double X = (double)Node.X * (double)P.StepVoxels;
    const double Y = (double)Node.Y * (double)P.StepVoxels;

    // NATUREL, jamais ComputeHeight : sinon la riviere lirait son propre lit (et les autres zones).
    const float H = Gen.ComputeNaturalHeight((float)X, (float)Y);
    HeightCache.Add(Node, H);
    return H;
}

float FRiverGenerator::SlopeTo(FIntPoint From, float HFrom, int32 DirIndex, float& OutHTo, bool bFilled) const
{
    const FIntPoint To = From + Dirs[DirIndex];
    OutHTo = bFilled ? FilledAt(To) : HeightAt(To);

    // Divise par la VRAIE distance : sans racine de 2, les diagonales gagnent a tort (zigzags a 45 degres).
    const double Distance = (double)P.StepVoxels * (bDiagonal[DirIndex] ? UE_SQRT_2 : 1.0);
    return (float)(((double)HFrom - (double)OutHTo) / Distance);   // positif = ca descend
}

bool FRiverGenerator::FindSteepestDescent(FIntPoint Cur, float HCur, int32& OutDir, float& OutSlope, float& OutHNext, bool bFilled) const
{
    // Best = 0 : on n'accepte que ce qui DESCEND. Un plat parfait compte comme une cuvette.
    float Best = 0.0f;
    int32 BestDir = INDEX_NONE;
    float BestH = HCur;

    for (int32 d = 0; d < 8; ++d)
    {
        float HTo = 0.0f;
        const float S = SlopeTo(Cur, HCur, d, HTo, bFilled);
        if (S > Best)   // > strict : a egalite, le PREMIER indice de Dirs gagne, sur toutes les machines
        {
            Best = S;
            BestDir = d;
            BestH = HTo;
        }
    }

    if (BestDir == INDEX_NONE)
    {
        return false;   // cuvette : les sorties ne sont pas modifiees
    }
    OutDir = BestDir;
    OutSlope = Best;
    OutHNext = BestH;
    return true;
}

float FRiverGenerator::FilledAt(FIntPoint Node) const
{
    // Sans grille, la surface remplie EST le terrain naturel : la v1 reste identique.
    const int32 I = GridIndex(Node);
    return I != INDEX_NONE ? GridFilled[I] : HeightAt(Node);
}

int32 FRiverGenerator::GridIndex(FIntPoint Node) const
{
    if (!bHasGrid)
    {
        return INDEX_NONE;
    }
    const int32 LX = Node.X - GridMin.X;
    const int32 LY = Node.Y - GridMin.Y;
    if (LX < 0 || LX >= GridW || LY < 0 || LY >= GridH)
    {
        return INDEX_NONE;
    }
    return LX + LY * GridW;   // X contigu en memoire. int32 suffit : la grille est plafonnee a 16 M cellules
}

bool FRiverGenerator::IsGridBorder(FIntPoint Node) const
{
    const int32 LX = Node.X - GridMin.X;
    const int32 LY = Node.Y - GridMin.Y;
    return LX == 0 || LX == GridW - 1 || LY == 0 || LY == GridH - 1;
}

// ============================================================================================
//  PHASES 2, 3, 6 : suivre l'eau
// ============================================================================================

int32 FRiverGenerator::DirectionToCoast(FIntPoint Cur, int32 PrevDir) const
{
    if (!P.bUseIslandBounds)
    {
        // On continue dans la direction du dernier pas. PrevDir n'est jamais INDEX_NONE ici
        // (TraceEcoulement traite la source dans un creux avant), mais on reste prudent.
        return PrevDir != INDEX_NONE ? PrevDir : 0;
    }

    const double X = (double)Cur.X * (double)P.StepVoxels;
    const double Y = (double)Cur.Y * (double)P.StepVoxels;
    const double DE = P.IslandMax.X - X;
    const double DN = P.IslandMax.Y - Y;
    const double DW = X - P.IslandMin.X;
    const double DS = Y - P.IslandMin.Y;

    // Ordre de comparaison FIXE (E, N, W, S) : meme choix partout en cas d'egalite.
    int32 Dir = 0;
    double Best = DE;
    if (DN < Best) { Best = DN; Dir = 2; }
    if (DW < Best) { Best = DW; Dir = 4; }
    if (DS < Best) { Best = DS; Dir = 6; }
    return Dir;
}

bool FRiverGenerator::TraceEcoulement(FIntPoint Source, const TArray<FRiverTrace>& Accepted, FRiverTrace& Out) const
{
    Out = FRiverTrace();

    FIntPoint Cur = Source;
    float HCur = HeightAt(Cur);                       // altitude NATURELLE (canyon, mer)
    float SCur = FilledAt(Cur);                       // surface REMPLIE (direction, lit). Sans grille : = HCur
    float Bed = BedReference(HCur, SCur) - P.BedDepth;

    TSet<FIntPoint> Visited;                          // le chemin de CETTE riviere
    Visited.Reserve(FMath::Min(P.MaxSteps, 4096));
    int32 PrevDir = INDEX_NONE;
    int32 PitRun = 0;                                 // pas CONSECUTIFS en cuvette (v1) ou en traversee de lac (v2)
    bool bInPit = false;                              // v1 : dans une cuvette, tant qu'on n'est pas passe sous son fond
    float PitFloorHeight = 0.0f;                      // v1 : altitude du fond de la cuvette courante

    // Ajoute un point a tous les tableaux paralleles d'un coup : l'invariant de longueur ne peut pas casser.
    auto AddPoint = [this, &Out](FIntPoint Node, float BedZ, float NaturalH, float SurfaceH, bool bPit)
    {
        Out.Nodes.Add(Node);
        Out.Points.Add(FTerrainZonePoint((double)Node.X * (double)P.StepVoxels, (double)Node.Y * (double)P.StepVoxels, BedZ));
        Out.NaturalHeights.Add(NaturalH);
        Out.SurfaceHeights.Add(SurfaceH);
        Out.PitFlags.Add(bPit ? 1 : 0);
        Out.MaxCut = FMath::Max(Out.MaxCut, NaturalH - BedZ);   // on mesure ce qu'on creuse dans le VRAI sol
    };

    for (int32 Step = 0; Step < P.MaxSteps; ++Step)   // Step = compteur ; P.StepVoxels = taille d'un pas
    {
        // 1) Point courant
        AddPoint(Cur, Bed, HCur, SCur, PitRun > 0);
        Visited.Add(Cur);

        // 2) Mer, puis bord de la grille (avant la direction : un noeud interieur a ses 8 voisins dans la grille)
        if (HCur <= SeaLevel)
        {
            Out.EndReason = ERiverEnd::Sea;
            break;
        }
        // Hors grille (source mal placee) ou sur le bord : on sort. Garantit que les 8 voisins sont lisibles.
        if (bHasGrid && (GridIndex(Cur) == INDEX_NONE || IsGridBorder(Cur)))
        {
            Out.EndReason = ERiverEnd::RegionEdge;
            break;
        }

        // 3) Direction
        int32 Dir = INDEX_NONE;
        float Slope = 0.0f;
        float HNext = HCur;
        float SNext = SCur;

        if (bHasGrid)
        {
            // v2 : plus grande pente sur la surface REMPLIE. Sur un lac ou un plat, direction d'inondation.
            // Fin garantie : un pas D8 fait baisser strictement la surface, un pas d'inondation remonte
            // strictement l'ordre de traitement de Priority-Flood. Aucune boucle possible.
            if (FindSteepestDescent(Cur, SCur, Dir, Slope, SNext, true))
            {
                PitRun = 0;
            }
            else
            {
                const uint8 FD = GridFloodDir[GridIndex(Cur)];
                if (FD > 7)
                {
                    // Graine ou cellule jamais atteinte : la mer et le bord sont traites plus haut, donc impossible.
                    ensureMsgf(false, TEXT("RIVER | noeud (%d, %d) sans direction d'inondation (code %d)"), Cur.X, Cur.Y, (int32)FD);
                    Out.EndReason = ERiverEnd::RegionEdge;
                    break;
                }
                Dir = (int32)FD;
                SNext = GridFilled[GridIndex(Cur + Dirs[Dir])];
                ++PitRun;
                ++Out.PitSteps;   // en v2 : pas de traversee de lac ou de plat
            }
            HNext = HeightAt(Cur + Dirs[Dir]);
        }
        else
        {
            // v1 : plus grande pente sur le terrain naturel, sinon mode cuvette jusqu'a passer SOUS le fond.
            if (bInPit && HCur < PitFloorHeight)
            {
                bInPit = false;
                PitRun = 0;
            }
            bool bDescending = false;
            if (!bInPit)
            {
                bDescending = FindSteepestDescent(Cur, HCur, Dir, Slope, HNext);
            }
            if (bDescending)
            {
                PitRun = 0;
            }
            else
            {
                if (!bInPit)
                {
                    if (Step == 0)
                    {
                        Out.EndReason = ERiverEnd::SourceInPit;   // une source dans un trou ne mene nulle part
                        break;
                    }
                    bInPit = true;
                    PitFloorHeight = HCur;                        // le fond, memorise UNE fois a l'entree
                }
                Dir = DirectionToCoast(Cur, PrevDir);
                HNext = HeightAt(Cur + Dirs[Dir]);                // pas fourni par FindSteepestDescent ici
                ++PitRun;
                ++Out.PitSteps;
                if (PitRun > P.MaxPitSteps)
                {
                    Out.EndReason = ERiverEnd::PitLimit;
                    break;
                }
            }
            SNext = HNext;                                        // sans grille, la surface est le naturel
        }

        const FIntPoint Next = Cur + Dirs[Dir];

        // 4) Fond du lit : il ne remonte JAMAIS. Reference = BedReference :
        //    - hors lac, et dans un lac peu profond : le sol naturel -> le lit suit le fond et entaille le seuil (lac vide) ;
        //    - dans un lac profond : MaxBreachDepth sous le niveau du lac -> le lit passe au-dessus du fond (la zone
        //      ne creuse rien, une zone RiverBed ne fait que creuser) et entaille le seuil d'au plus MaxBreachDepth.
        //    Sans grille, SNext == HNext : reference = naturel, comme la v1.
        const float NextBed = FMath::Min(Bed, BedReference(HNext, SNext) - P.BedDepth);

        // 5) Bord de l'ile
        if (P.bUseIslandBounds)
        {
            const double NX = (double)Next.X * (double)P.StepVoxels;
            const double NY = (double)Next.Y * (double)P.StepVoxels;
            if (NX < P.IslandMin.X || NX > P.IslandMax.X || NY < P.IslandMin.Y || NY > P.IslandMax.Y)
            {
                Out.EndReason = ERiverEnd::IslandEdge;
                break;
            }
        }

        // 6) Confluence : AVANT le test de boucle. On ajoute le point de jonction pour que les lits se rejoignent.
        if (const int32* Other = Occupied.Find(Next))
        {
            if (Accepted.IsValidIndex(*Other))
            {
                const FRiverTrace& Main = Accepted[*Other];
                const int32 JoinIdx = Main.Nodes.IndexOfByKey(Next);   // lineaire, une fois par riviere
                if (JoinIdx != INDEX_NONE && Main.Points.IsValidIndex(JoinIdx))
                {
                    // Pas plus haut que le lit principal : sinon l'affluent "pendrait" au-dessus de la riviere.
                    const float JoinZ = FMath::Min(NextBed, Main.Points[JoinIdx].Z);
                    AddPoint(Next, JoinZ, HNext, SNext, PitRun > 0);
                    Out.JoinRiver = *Other;
                    Out.JoinPointIndex = JoinIdx;
                    Out.EndReason = ERiverEnd::Confluence;
                    break;
                }
            }
            // Occupied incoherent avec Accepted (ne doit pas arriver) : on traite comme une boucle.
            Out.EndReason = ERiverEnd::Loop;
            break;
        }

        // 7) Boucle : impossible sur la grille (v2) et en descente pure ; filet de securite pour la v1
        if (Visited.Contains(Next))
        {
            Out.EndReason = ERiverEnd::Loop;
            break;
        }

        // 8) Canyon trop profond. Mesure sur le terrain NATUREL : dans un lac, c'est negatif, jamais declenche.
        if (HNext - NextBed > P.MaxCut)
        {
            Out.EndReason = ERiverEnd::CutLimit;
            break;
        }

        // 9) Pas suivant
        Bed = NextBed;
        PrevDir = Dir;
        Cur = Next;
        HCur = HNext;
        SCur = SNext;
    }

    if (Out.EndReason == ERiverEnd::None)
    {
        Out.EndReason = ERiverEnd::MaxSteps;
        UE_LOG(LogTemp, Verbose, TEXT("RIVER | MaxSteps atteint depuis (%d, %d)"), Source.X, Source.Y);
    }

    check(Out.Points.Num() == Out.Nodes.Num()
        && Out.Points.Num() == Out.NaturalHeights.Num()
        && Out.Points.Num() == Out.SurfaceHeights.Num()
        && Out.Points.Num() == Out.PitFlags.Num());

    const bool bFinished = Out.EndReason == ERiverEnd::Sea
        || Out.EndReason == ERiverEnd::Confluence
        || Out.EndReason == ERiverEnd::IslandEdge
        || Out.EndReason == ERiverEnd::RegionEdge;
    const bool bUsable = Out.EndReason != ERiverEnd::SourceInPit;
    return bUsable && Out.Points.Num() >= P.MinPoints && (bFinished || P.bAcceptUnfinished);
}

// ============================================================================================
//  PHASE 5 : troncons de zone
// ============================================================================================

void FRiverGenerator::MakeZones(const FRiverTrace& T, int32& InOutNextId, TArray<FTerrainZone>& OutZones) const
{
    const int32 N = T.Points.Num();
    if (N < 2)
    {
        return;   // une polyligne d'un point est refusee par FTerrainZoneSet::Build
    }
    const bool bHasWidth = T.WidthM.Num() == N;

    int32 Start = 0;
    while (Start < N - 1)
    {
        // Borne INCLUSE. Au moins 2 points puisque Start < N - 1 et MaxPointsPerZone >= 2.
        const int32 End = FMath::Min(Start + P.MaxPointsPerZone - 1, N - 1);

        FTerrainZone Z;
        Z.Type = ETerrainZoneType::RiverBed;
        Z.Priority = 100;              // apres plateaux et chemins : une riviere coupe tout
        Z.Id = InOutNextId--;          // NEGATIF : jamais en collision avec le journal
        Z.Points.Reserve(End - Start + 1);
        for (int32 i = Start; i <= End; ++i)
        {
            Z.Points.Add(T.Points[i]);
        }

        // Une seule largeur par zone : la valeur AVAL, la plus grande du troncon.
        const double WidthM = bHasWidth ? (double)T.WidthM[End] : (double)P.MinWidthM;
        Z.HalfWidth = (float)(0.5 * WidthM * VoxPerM);
        Z.BankSlope = P.BankSlope;
        Z.Falloff = (float)(FMath::Max(2.0 * WidthM, 20.0) * VoxPerM);   // raccord : 20 m mini, ou 2 largeurs

        OutZones.Add(MoveTemp(Z));
        Start = End;                   // PAS End + 1 : le point de jonction est partage
    }
}

// ============================================================================================
//  PHASE 6 : sources et generation complete
// ============================================================================================

void FRiverGenerator::FindSources(FIntPoint CellMin, FIntPoint CellMax, TArray<FIntPoint>& OutNodes, TArray<float>& OutHeights) const
{
    OutNodes.Reset();
    OutHeights.Reset();

    // Garde-fou : des bornes aberrantes alloueraient des gigaoctets (meme regle que les arbres).
    const int64 Total = ((int64)CellMax.X - (int64)CellMin.X + 1) * ((int64)CellMax.Y - (int64)CellMin.Y + 1);
    if (Total <= 0 || Total > 1000000)
    {
        UE_LOG(LogTemp, Error, TEXT("RIVER | FindSources : %lld cellules demandees, bornes aberrantes"), Total);
        return;
    }

    // Bornes INCLUSES des deux cotes.
    for (int32 cy = CellMin.Y; cy <= CellMax.Y; ++cy)
    {
        for (int32 cx = CellMin.X; cx <= CellMax.X; ++cx)
        {
            // Un maillon par decision : reutiliser un maillon correlerait deux tirages.
            const uint32 H1 = HashCell2D(cx, cy, Seed);
            const uint32 H2 = HashMix(H1);
            const uint32 H3 = HashMix(H2);

            if (HashToFloat01(H3) >= P.SourceProbability)
            {
                continue;
            }

            const double X = ((double)cx + (double)HashToFloat01(H1)) * (double)P.SourceCellSize;
            const double Y = ((double)cy + (double)HashToFloat01(H2)) * (double)P.SourceCellSize;
            const FIntPoint Node(FMath::FloorToInt32(X / (double)P.StepVoxels), FMath::FloorToInt32(Y / (double)P.StepVoxels));

            const float H = HeightAt(Node);
            if (H < P.SourceMinHeight)
            {
                continue;
            }
            OutNodes.Add(Node);
            OutHeights.Add(H);
        }
    }
}

void FRiverGenerator::GenerateAll(TArray<FRiverTrace>& OutRivers, TArray<FTerrainZone>& OutZones)
{
    const double T0 = FPlatformTime::Seconds();
    OutRivers.Reset();
    OutZones.Reset();
    Occupied.Reset();

    // Region en cellules de source. FloorDivInt : division ENTIERE avec des negatifs.
    // +-200000 voxels, cellules de 50000 -> cellules -4 a 3 (8 x 8).
    const int32 CMin = FloorDivInt(-P.RegionHalfExtent, P.SourceCellSize);
    const int32 CMax = FloorDivInt(P.RegionHalfExtent - 1, P.SourceCellSize);

    // Phase 9 : la grille AVANT les sources (FindSources lit HeightAt, qui lit la grille).
    // +-200000 voxels au pas de 200 -> noeuds -1000 a 1000 (bornes incluses) : 2001 x 2001.
    FloodStats = FRiverFloodStats();
    if (P.bUsePriorityFlood)
    {
        const int32 NMin = FloorDivInt(-P.RegionHalfExtent, P.StepVoxels);
        const int32 NMax = FloorDivInt(P.RegionHalfExtent, P.StepVoxels);
        BuildFloodGrid(FIntPoint(NMin, NMin), FIntPoint(NMax, NMax));
    }

    TArray<FIntPoint> Nodes;
    TArray<float> Heights;
    FindSources(FIntPoint(CMin, CMin), FIntPoint(CMax, CMax), Nodes, Heights);

    // Ordre FIXE : altitude decroissante (cours principaux d'abord), puis X, puis Y.
    // Il decide qui rejoint qui : il doit etre identique sur toutes les machines.
    TArray<int32> Order;
    Order.Reserve(Nodes.Num());
    for (int32 i = 0; i < Nodes.Num(); ++i)
    {
        Order.Add(i);
    }
    Order.Sort([&Nodes, &Heights](int32 A, int32 B)
        {
            if (Heights[A] != Heights[B]) return Heights[A] > Heights[B];
            if (Nodes[A].X != Nodes[B].X) return Nodes[A].X < Nodes[B].X;
            return Nodes[A].Y < Nodes[B].Y;
        });

    int32 Counts[(int32)ERiverEnd::Count] = {};
    int32 Rejected = 0;
    for (const int32 k : Order)
    {
        if (Occupied.Contains(Nodes[k]))
        {
            continue;   // source deja sur une riviere
        }
        FRiverTrace T;
        const bool bOk = TraceEcoulement(Nodes[k], OutRivers, T);
        ++Counts[(int32)T.EndReason];
        if (!bOk)
        {
            ++Rejected;
            continue;
        }

        // Le dernier noeud d'une confluence appartient deja a l'autre riviere.
        const int32 RiverIndex = OutRivers.Num();
        const int32 Owned = (T.EndReason == ERiverEnd::Confluence) ? T.Nodes.Num() - 1 : T.Nodes.Num();
        for (int32 i = 0; i < Owned; ++i)
        {
            Occupied.Add(T.Nodes[i], RiverIndex);
        }
        OutRivers.Add(MoveTemp(T));
    }

    // Phase 7, puis troncons (ils ont besoin des largeurs).
    ComputeHydraulics(OutRivers);
    int32 NextId = -1;
    for (const FRiverTrace& R : OutRivers)
    {
        MakeZones(R, NextId, OutZones);
    }

    float WorstCut = 0.0f;
    for (const FRiverTrace& R : OutRivers)
    {
        WorstCut = FMath::Max(WorstCut, R.MaxCut);
    }
    const int64 Lookups = CacheHits + CacheMisses;
    UE_LOG(LogTemp, Display,
        TEXT("RIVER | GenerateAll : %d source(s), %d riviere(s) acceptee(s), %d refusee(s), %d troncon(s), canyon max %.1f m, cache %.1f %%, %.1f ms"),
        Nodes.Num(), OutRivers.Num(), Rejected, OutZones.Num(), WorstCut / VoxPerM,
        Lookups > 0 ? 100.0 * (double)CacheHits / (double)Lookups : 0.0, (FPlatformTime::Seconds() - T0) * 1000.0);
    for (int32 e = 0; e < (int32)ERiverEnd::Count; ++e)
    {
        if (Counts[e] > 0)
        {
            UE_LOG(LogTemp, Display, TEXT("RIVER |   fin %-22s : %d"), RiverEndName((ERiverEnd)e), Counts[e]);
        }
    }

    // Le cache et la grille n'ont plus d'utilite : on rend la memoire (des dizaines de Mo).
    // ComputeHydraulics a deja tout lu dans les traces (NaturalHeights, SurfaceHeights).
    HeightCache.Empty();
    ReleaseFloodGrid();
}

// ============================================================================================
//  PHASE 7 : debit, largeur, profondeur
// ============================================================================================

void FRiverGenerator::ComputeHydraulics(TArray<FRiverTrace>& Rivers) const
{
    // Double : R ~ 1e-8 m/s, multiplie par des milliers de m2 ; le float perdrait vite la precision.
    const double RunoffMs = (double)P.RunoffMmPerYear / 1000.0 / 31557600.0;   // secondes par an
    const double StepM = (double)P.StepVoxels / VoxPerM;
    const double QStep = RunoffMs * StepM * (double)P.CatchmentBandM;           // m3/s gagnes par pas

    for (FRiverTrace& R : Rivers)
    {
        R.InflowM3s.SetNumZeroed(R.Points.Num());   // zeros : SetNum laisserait des valeurs indeterminees
    }

    // Passe 1 : debits, en ordre INVERSE. Un affluent a toujours un indice plus grand que la riviere
    // qu'il rejoint : il est donc calcule AVANT elle, et son apport est deja enregistre.
    for (int32 r = Rivers.Num() - 1; r >= 0; --r)
    {
        FRiverTrace& R = Rivers[r];
        const int32 N = R.Points.Num();
        R.FlowM3s.SetNumUninitialized(N);
        R.WidthM.SetNumUninitialized(N);
        R.WaterDepthM.SetNumUninitialized(N);

        double Q = (double)P.SourceFlowM3s;
        for (int32 i = 0; i < N; ++i)
        {
            Q += QStep + (double)R.InflowM3s[i];
            R.FlowM3s[i] = (float)Q;

            const float Qi = FMath::Max((float)Q, 1.0e-4f);   // evite Pow(0, x) et un lit nul
            R.WidthM[i] = FMath::Max(P.MinWidthM, P.WidthCoeff * FMath::Pow(Qi, P.WidthExponent));
            R.WaterDepthM[i] = FMath::Max(0.01f, P.DepthCoeff * FMath::Pow(Qi, P.DepthExponent));
        }

        if (R.EndReason == ERiverEnd::Confluence && N > 0
            && Rivers.IsValidIndex(R.JoinRiver) && R.JoinRiver < r
            && Rivers[R.JoinRiver].InflowM3s.IsValidIndex(R.JoinPointIndex))
        {
            Rivers[R.JoinRiver].InflowM3s[R.JoinPointIndex] += R.FlowM3s.Last();
        }
    }

    // Passe 2 : fond du lit, en ordre DIRECT. Un affluent a besoin du fond FINAL de la riviere rejointe,
    // qui a un indice plus petit. Aucun appel au bruit : tout vient de SurfaceHeights (ou NaturalHeights en v1).
    for (int32 r = 0; r < Rivers.Num(); ++r)
    {
        FRiverTrace& R = Rivers[r];
        const int32 N = R.Points.Num();
        float Bed = TNumericLimits<float>::Max();
        float MaxCut = 0.0f;
        const bool bHasSurface = R.SurfaceHeights.Num() == N;
        for (int32 i = 0; i < N; ++i)
        {
            const float Depth = (float)(((double)R.WaterDepthM[i] + (double)P.FreeboardM) * VoxPerM);
            // Meme reference que le trace (phase 9). Sans elle, on recreuserait un canyon jusqu'au fond des lacs.
            const float RefH = bHasSurface ? BedReference(R.NaturalHeights[i], R.SurfaceHeights[i]) : R.NaturalHeights[i];
            Bed = FMath::Min(Bed, RefH - Depth);   // ne remonte jamais, plus profond vers l'aval
            R.Points[i].Z = Bed;
        }
        if (R.EndReason == ERiverEnd::Confluence && N > 0
            && Rivers.IsValidIndex(R.JoinRiver) && R.JoinRiver < r
            && Rivers[R.JoinRiver].Points.IsValidIndex(R.JoinPointIndex))
        {
            R.Points.Last().Z = FMath::Min(R.Points.Last().Z, Rivers[R.JoinRiver].Points[R.JoinPointIndex].Z);
        }
        for (int32 i = 0; i < N; ++i)
        {
            MaxCut = FMath::Max(MaxCut, R.NaturalHeights[i] - R.Points[i].Z);
        }
        R.MaxCut = MaxCut;
    }
}

// ============================================================================================
//  PHASE 9 : Priority-Flood (Barnes, Lehman & Mulla 2014, version amelioree avec la file "Pit")
// ============================================================================================

void FRiverGenerator::BuildFloodGrid(FIntPoint NodeMin, FIntPoint NodeMax)
{
    using namespace RiverFloodPrivate;

    ReleaseFloodGrid();
    FloodStats = FRiverFloodStats();

    // ---- G.1 Garde. int64 : des bornes aberrantes deborderaient un int32 avant meme le test ----
    const int64 W64 = (int64)NodeMax.X - (int64)NodeMin.X + 1;
    const int64 H64 = (int64)NodeMax.Y - (int64)NodeMin.Y + 1;
    if (W64 < 3 || H64 < 3 || W64 * H64 > 16000000)
    {
        UE_LOG(LogTemp, Error, TEXT("RIVER | Flood : grille %lld x %lld refusee (3 a 16 M cellules). Rivieres en v1."), W64, H64);
        return;   // bHasGrid reste false : TraceEcoulement utilisera la v1
    }
    GridMin = NodeMin;
    GridW = (int32)W64;
    GridH = (int32)H64;
    const int32 N = GridW * GridH;

    // ---- G.2 Altitudes naturelles. MEME calcul que HeightAt (double, puis float) : checksum identique ----
    const double T0 = FPlatformTime::Seconds();
    GridNatural.SetNumUninitialized(N);   // chaque case est ecrite juste apres
    for (int32 Y = 0; Y < GridH; ++Y)
    {
        const double VY = (double)(GridMin.Y + Y) * (double)P.StepVoxels;   // constant sur la ligne
        for (int32 X = 0; X < GridW; ++X)
        {
            const double VX = (double)(GridMin.X + X) * (double)P.StepVoxels;
            // NATUREL, jamais ComputeHeight : sinon on lirait les lits des rivieres elles-memes.
            GridNatural[X + Y * GridW] = Gen.ComputeNaturalHeight((float)VX, (float)VY);
        }
    }
    const double T1 = FPlatformTime::Seconds();

    // ---- G.3 Initialisation ----
    GridFilled = GridNatural;                  // une copie ; seules les cellules relevees changeront
    GridFloodDir.Init(FloodUnvisited, N);

    // ---- G.4 Les deux files ----
    const FFloodBefore Before{};
    TArray<FFloodItem> Open;                   // tas : cellules au-dessus du niveau courant
    Open.Reserve(2 * (GridW + GridH));
    TArray<int32> Pit;                         // FIFO : cellules relevees au niveau courant (largeur d'abord)
    Pit.Reserve(4096);
    int32 PitHead = 0;

    // ---- G.5 Graines : bord de la grille et mer. L'ordre d'insertion n'a pas d'importance (ordre total) ----
    for (int32 Y = 0; Y < GridH; ++Y)
    {
        for (int32 X = 0; X < GridW; ++X)
        {
            const int32 I = X + Y * GridW;
            const bool bBorder = (X == 0 || X == GridW - 1 || Y == 0 || Y == GridH - 1);
            if (bBorder || GridNatural[I] <= SeaLevel)
            {
                GridFloodDir[I] = FloodSeed;
                Open.HeapPush(FFloodItem{ GridFilled[I], I }, Before);
            }
        }
    }

    // ---- G.6 Inondation ----
    float LastZ = TNumericLimits<float>::Lowest();
    int32 NumPopped = 0;
    while (true)
    {
        int32 C = INDEX_NONE;
        if (PitHead < Pit.Num())
        {
            C = Pit[PitHead++];
        }
        else
        {
            if (Open.Num() == 0)
            {
                break;                         // tout est inonde
            }
            Pit.Reset();                       // vide la FIFO sans rendre sa memoire
            PitHead = 0;
            FFloodItem Item;
            Open.HeapPop(Item, Before, EAllowShrinking::No);
            C = Item.Index;
        }

        const float ZC = GridFilled[C];
        // Invariant de Priority-Flood : les niveaux traites ne redescendent jamais.
        // S'il casse, le tas sort le MAXIMUM : le predicat est a l'envers.
        ensureMsgf(ZC >= LastZ, TEXT("RIVER | Flood : niveau %.3f sorti apres %.3f (tas a l'envers ?)"), ZC, LastZ);
        LastZ = ZC;
        ++NumPopped;

        const int32 CX = C % GridW;
        const int32 CY = C / GridW;
        for (int32 D = 0; D < 8; ++D)
        {
            const int32 NX = CX + Dirs[D].X;
            const int32 NY = CY + Dirs[D].Y;
            if (NX < 0 || NX >= GridW || NY < 0 || NY >= GridH)
            {
                continue;
            }
            const int32 NI = NX + NY * GridW;
            if (GridFloodDir[NI] != FloodUnvisited)
            {
                continue;                      // une cellule n'entre qu'UNE fois dans les files
            }
            // Direction DE NI VERS C : l'opposee de D. Dans Dirs (E, NE, N, NO, O, SO, S, SE), opposee = D + 4 mod 8.
            GridFloodDir[NI] = (uint8)((D + 4) & 7);

            if (GridNatural[NI] <= ZC)
            {
                GridFilled[NI] = ZC;           // fond de cuvette : releve au niveau courant
                Pit.Add(NI);
            }
            else
            {
                Open.HeapPush(FFloodItem{ GridFilled[NI], NI }, Before);   // GridFilled = naturel ici (copie G.3)
            }
        }
    }
    const double T2 = FPlatformTime::Seconds();

    // Une grille rectangulaire est connexe : chaque cellule doit avoir ete traitee une fois.
    ensureMsgf(NumPopped == N, TEXT("RIVER | Flood : %d cellules traitees sur %d"), NumPopped, N);

    // ---- G.7 Statistiques ----
    int32 LakeCells = 0;
    float MaxDepth = 0.0f;
    for (int32 I = 0; I < N; ++I)
    {
        const float Depth = GridFilled[I] - GridNatural[I];
        if (Depth > P.MinLakeDepth)
        {
            ++LakeCells;
        }
        MaxDepth = FMath::Max(MaxDepth, Depth);
    }

    FloodStats.Width = GridW;
    FloodStats.Height = GridH;
    FloodStats.Processed = NumPopped;
    FloodStats.LakeCells = LakeCells;
    FloodStats.MaxDepthM = (float)((double)MaxDepth / VoxPerM);
    FloodStats.HeightsMs = (T1 - T0) * 1000.0;
    FloodStats.FloodMs = (T2 - T1) * 1000.0;

    const double CellKm2 = FMath::Square((double)P.StepVoxels / VoxPerM) / 1.0e6;   // 20 m x 20 m = 0,0004 km2
    UE_LOG(LogTemp, Display,
        TEXT("RIVER | Flood : %d x %d noeuds, altitudes %.0f ms, inondation %.0f ms, %d/%d traites, lacs %d cellules (%.1f km2, %.1f %%), profondeur max %.1f m"),
        GridW, GridH, FloodStats.HeightsMs, FloodStats.FloodMs, NumPopped, N,
        LakeCells, (double)LakeCells * CellKm2, 100.0 * (double)LakeCells / (double)N, FloodStats.MaxDepthM);

    bHasGrid = true;
}

void FRiverGenerator::ReleaseFloodGrid()
{
    bHasGrid = false;
    GridW = 0;
    GridH = 0;
    GridNatural.Empty();
    GridFilled.Empty();
    GridFloodDir.Empty();
}
