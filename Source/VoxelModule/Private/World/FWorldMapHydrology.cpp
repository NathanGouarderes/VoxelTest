#include "World/FWorldMapHydrology.h"
#include "World/WorldMapIntMath.h"

#include "Async/ParallelFor.h"
#include "HAL/PlatformTime.h"

// Espace de noms NOMME : en build unity, plusieurs .cpp partagent une unite de compilation.
namespace WorldMapHydro
{
    using namespace WorldMapInt;

    constexpr int64 Km = 1000;
    constexpr int32 BucketMm = 100;          // largeur d'un paquet de la file d'inondation : 10 cm
    constexpr int32 LandFloorMm = 1000;      // la terre reste a +1 m au moins (meme regle qu'en phase 2) : la cote ne bouge pas
    constexpr uint8 DirMask = 7;             // FlowDir de travail : bits 0-2 = direction vers l'aval...
    constexpr uint8 PitBit = 8;              // ... bit 3 = case de cuvette (sous le niveau de debordement)
    constexpr uint8 SeenBit = 16;            // ... bit 4 = marque temporaire du parcours des cuvettes
    constexpr uint8 Unvisited = 254;         // case de terre pas encore atteinte par l'inondation
    constexpr int32 MaxRiversListed = 20;    // rivieres gardees dans le bilan
    constexpr uint32 SaltRoughness = 3000;   // sels du hasard de la phase 3 (la phase 2 utilise 1000 a 2199)
    constexpr int64 RoughnessPeriodM = 1000; // grain de la rugosite : une bosse par km, plus un bruit par case

    /**
     * Grille de travail : le rectangle qui contient toutes les terres, plus une case de mer tout autour.
     * La mer au-dela ne sert a rien (niveau de base) : on economise memoire et temps (l'ile couvre ~60 % du domaine).
     */
    struct FGrid
    {
        int32 I0 = 0;           // coin de la grille de travail, en indices de la grille de relief
        int32 J0 = 0;
        int32 W = 0;            // largeur, hauteur
        int32 H = 0;
        int32 NR = 0;           // cote de la grille de relief complete

        int64 Num() const { return (int64)W * H; }
        int64 GlobalIndex(int64 L) const { return (int64)(J0 + L / W) * NR + (I0 + L % W); }
    };

    /** Une entree de la file : la case (indice local) et son niveau d'eau (mm) au moment ou elle est atteinte. */
    struct FQueueEntry
    {
        int32 Cell = 0;
        int32 Key = 0;
    };

    /** Voisine de L dans la direction D, ou -1 si elle sort de la grille de travail. */
    FORCEINLINE int64 Neighbor(const FGrid& G, int64 L, int32 D)
    {
        const int32 X = (int32)(L % G.W) + WorldMapFlow::DX[D];
        const int32 Y = (int32)(L / G.W) + WorldMapFlow::DY[D];
        if (X < 0 || Y < 0 || X >= G.W || Y >= G.H)
        {
            return -1;
        }
        return (int64)Y * G.W + X;
    }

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

    FORCEINLINE uint32 ReadU16(const uint8* Data, int64 Index)
    {
        uint16 V = 0;
        FMemory::Memcpy(&V, Data + Index * 2, 2);
        return V;
    }

    FORCEINLINE void WriteU16(uint8* Data, int64 Index, uint32 Value)
    {
        const uint16 V = (uint16)FMath::Min<uint32>(Value, 65535u);
        FMemory::Memcpy(Data + Index * 2, &V, 2);
    }

    /**
     * Soulevement macro interpole (bilineaire, entiers) au point (X, Y) en m, en centiemes de mm/an.
     * Un soulevement NEGATIF (affaissement) est pondere par la part de croute de rift autour du point (0..1,
     * interpolee elle aussi : pas de marche au bord d'une case macro).
     */
    int64 SampleUpliftCenti(const FWorldMap& Map, int64 OriginM, int64 X, int64 Y)
    {
        const int32 N = Map.GetSize(EWorldMapGrid::Macro);
        const int64 Cell = Map.GetParams().MacroCellM;
        const int64 FX = X - OriginM;
        const int64 FY = Y - OriginM;
        const int32 I = (int32)FMath::Clamp<int64>(FloorDiv(FX, Cell), 0, N - 2);
        const int32 J = (int32)FMath::Clamp<int64>(FloorDiv(FY, Cell), 0, N - 2);
        const int64 TX = ClampQ16(((FX - I * Cell) << 16) / Cell);
        const int64 TY = ClampQ16(((FY - J * Cell) << 16) / Cell);
        auto Bilinear = [TX, TY](int64 V00, int64 V10, int64 V01, int64 V11) -> int64
            {
                const int64 Bottom = V00 + (((V10 - V00) * TX) >> 16);
                const int64 Top = V01 + (((V11 - V01) * TX) >> 16);
                return Bottom + (((Top - Bottom) * TY) >> 16);
            };
        const int64 U = Bilinear(Map.GetValue(EWorldMapField::Uplift, I, J), Map.GetValue(EWorldMapField::Uplift, I + 1, J),
            Map.GetValue(EWorldMapField::Uplift, I, J + 1), Map.GetValue(EWorldMapField::Uplift, I + 1, J + 1));
        if (U >= 0)
        {
            return U;
        }
        auto RiftQ16 = [&Map](int32 CI, int32 CJ) -> int64
            {
                return Map.GetValue(EWorldMapField::CrustType, CI, CJ) == (int32)EWorldMapCrust::Rift ? One16 : 0;
            };
        const int64 Rift = Bilinear(RiftQ16(I, J), RiftQ16(I + 1, J), RiftQ16(I, J + 1), RiftQ16(I + 1, J + 1));
        return FloorDiv(U * Rift, One16);
    }

    /**
     * Inondation prioritaire, decrite en tete du .h. Remplit Dir (direction vers l'aval + drapeau cuvette)
     * et Order (les cases de terre, chaque case APRES sa case aval). Renvoie le nombre de cases de Order.
     * OutLevel (facultatif) recoit le niveau d'eau de chaque case : son altitude, ou le debordement de sa cuvette.
     *
     * File par paquets d'altitude (BucketMm) : les paquets sont vides du plus bas au plus haut ; dans un paquet,
     * premier entre, premier sorti. Le niveau d'une case atteinte est >= celui de la case qui l'atteint, donc
     * jamais dans un paquet deja vide. Tout est sequentiel et dans un ordre fixe : resultat identique partout.
     */
    int64 Flood(const FGrid& G, const int32* H, uint8* Dir, int32* Order, int32* OutLevel, TArray<TArray<FQueueEntry>>& Buckets)
    {
        const int64 N = G.Num();
        int32 MaxH = 0;
        for (int64 L = 0; L < N; ++L)
        {
            if (Dir[L] != WorldMapFlow::None)
            {
                Dir[L] = Unvisited;
                MaxH = FMath::Max(MaxH, H[L]);
            }
        }
        const int32 NumBuckets = MaxH / BucketMm + 1;
        Buckets.SetNum(NumBuckets);

        auto Push = [&Buckets](int32 Cell, int32 Key)
            {
                Buckets[Key / BucketMm].Add(FQueueEntry{ Cell, Key });
            };

        // Graines : les cases de terre qui touchent la mer (ou le bord de la grille). Leur aval est la mer :
        // on prefere une voisine droite (directions paires) a une diagonale, dans un ordre fixe.
        static constexpr int32 SeedOrder[8] = { 0, 2, 4, 6, 1, 3, 5, 7 };
        for (int64 L = 0; L < N; ++L)
        {
            if (Dir[L] != Unvisited)
            {
                continue;
            }
            for (int32 K = 0; K < 8; ++K)
            {
                const int32 D = SeedOrder[K];
                const int64 NB = Neighbor(G, L, D);
                if (NB < 0 || Dir[NB] == WorldMapFlow::None)
                {
                    Dir[L] = (uint8)D;
                    Push((int32)L, H[L]);
                    break;
                }
            }
        }

        int64 Count = 0;
        for (int32 B = 0; B < NumBuckets; ++B)
        {
            // Par indice et non par iterateur : le paquet courant peut grandir pendant qu'on le vide.
            for (int32 K = 0; K < Buckets[B].Num(); ++K)
            {
                const FQueueEntry E = Buckets[B][K];   // copie : Add peut reallouer le tableau
                Order[Count++] = E.Cell;
                if (OutLevel)
                {
                    OutLevel[E.Cell] = E.Key;
                }
                for (int32 D = 0; D < 8; ++D)
                {
                    const int64 NB = Neighbor(G, E.Cell, D);
                    if (NB < 0 || Dir[NB] != Unvisited)
                    {
                        continue;
                    }
                    // La voisine s'ecoule vers la case courante (direction opposee). Plus basse que le niveau
                    // d'eau courant : elle est au fond d'une cuvette, et l'eau y monte jusqu'a ce niveau.
                    const bool bPit = H[NB] < E.Key;
                    Dir[NB] = (uint8)(((D + 4) & 7) | (bPit ? PitBit : 0));
                    Push((int32)NB, bPit ? E.Key : H[NB]);
                }
            }
            Buckets[B].Empty();   // libere la memoire du paquet : la file ne garde que le front de l'inondation
        }
        return Count;
    }

    /** Surface drainee (en cases) : chaque case donne la sienne a sa case aval, en remontant l'ordre a l'envers. */
    void Accumulate(const FGrid& G, const uint8* Dir, const int32* Order, int64 Count, int32* Area)
    {
        for (int64 K = 0; K < Count; ++K)
        {
            Area[Order[K]] = 1;
        }
        for (int64 K = Count - 1; K >= 0; --K)
        {
            const int32 L = Order[K];
            const int64 R = Neighbor(G, L, Dir[L] & DirMask);
            if (R >= 0 && Dir[R] != WorldMapFlow::None)
            {
                Area[R] += Area[L];
            }
        }
    }
}

namespace WorldMapHydro
{
    /** Une cuvette gardee comme lac : sa premiere case en ordre de balayage (depart d'un parcours) et sa taille. */
    struct FLakeCandidate
    {
        int32 FirstCell = 0;
        int32 Cells = 0;
    };

    /**
     * Regroupe les cases de cuvette voisines (8 directions), en ordre de balayage. Un groupe trop petit ou trop peu
     * profond est COMBLE, comme par des sediments : altitude = niveau d'eau, plus de drapeau cuvette. Les autres
     * sont des lacs, renvoyes dans OutKept. Level : niveau d'eau de chaque case (sortie de Flood).
     * InOutFilledCells / InOutFilledMm : cases comblees, et volume apporte (mm x cases).
     *
     * Pourquoi combler a CHAQUE pas : une cuvette ne s'erode pas (l'eau y dort). Les petites cuvettes laissees par
     * le bruit de la phase 2 jalonnent les rivieres, et chacune bloquerait l'erosion en amont pendant un pas :
     * les vallees ne se creuseraient qu'une cuvette a la fois. Les vrais lacs, eux, restent jusqu'a ce que leur
     * exutoire les vide.
     */
    void ResolvePits(const FGrid& G, int32* H, uint8* Dir, const int32* Level, int64 MinCells, int64 MinDepthMm,
        TArray<FLakeCandidate>& OutKept, int64& InOutFilledCells, int64& InOutFilledMm, TArray<int32>& Stack, TArray<int32>& Members)
    {
        OutKept.Reset();
        const int64 N = G.Num();
        for (int64 Start = 0; Start < N; ++Start)
        {
            const uint8 S = Dir[Start];
            if (S == WorldMapFlow::None || (S & PitBit) == 0 || (S & SeenBit) != 0)
            {
                continue;
            }
            // Parcours en profondeur du groupe (pile explicite : pas de recursion sur des centaines de milliers de cases).
            Members.Reset();
            Stack.Reset();
            Stack.Add((int32)Start);
            Dir[Start] |= SeenBit;
            int64 MaxDepth = 0;
            while (Stack.Num() > 0)
            {
                const int32 L = Stack.Pop(EAllowShrinking::No);
                Members.Add(L);
                MaxDepth = FMath::Max<int64>(MaxDepth, (int64)Level[L] - H[L]);
                for (int32 D = 0; D < 8; ++D)
                {
                    const int64 NB = Neighbor(G, L, D);
                    if (NB >= 0 && Dir[NB] != WorldMapFlow::None && (Dir[NB] & (PitBit | SeenBit)) == PitBit)
                    {
                        Dir[NB] |= SeenBit;
                        Stack.Add((int32)NB);
                    }
                }
            }
            if (Members.Num() >= MinCells && MaxDepth >= MinDepthMm)
            {
                OutKept.Add(FLakeCandidate{ (int32)Start, Members.Num() });
                continue;
            }
            for (const int32 L : Members)
            {
                InOutFilledMm += (int64)Level[L] - H[L];
                H[L] = Level[L];
                Dir[L] &= DirMask;   // ni cuvette, ni marque : une case ordinaire, qui s'erodera
            }
            InOutFilledCells += Members.Num();
        }
        // Efface la marque des cases des lacs gardes (elles restent cuvettes).
        for (int64 L = 0; L < N; ++L)
        {
            if (Dir[L] != WorldMapFlow::None)
            {
                Dir[L] &= (uint8)~SeenBit;
            }
        }
    }
}

bool FWorldMapHydrology::Build(FWorldMap& Map, FWorldMapHydrologyReport& OutReport, FString& OutError)
{
    using namespace WorldMapHydro;
    TRACE_CPUPROFILER_EVENT_SCOPE(WorldMap_Hydrology);
    OutReport = FWorldMapHydrologyReport();
    OutReport.bComputed = true;

    const FWorldMapParams& MP = Map.GetParams();
    const FWorldMapHydrologyParams& P = MP.Hydrology;
    const int32 NR = Map.GetSize(EWorldMapGrid::Relief);
    const int64 ReliefM = MP.ReliefCellM;
    const int64 OriginM = -(int64)MP.DomainSizeKm * Km / 2;
    const int64 SeaLevelMm = (int64)Map.GetSeaLevelVox() * Map.GetVoxelSizeCm() * 10;
    const int64 UnitMm = (int64)WorldMapHeightUnitCm * 10;
    uint8* HeightData = Map.GetMutableFieldData(EWorldMapField::Height);

    // =================================================================
    // 0) Grille de travail : rectangle des terres + une case de mer autour.
    // =================================================================
    FGrid G;
    G.NR = NR;
    {
        int32 MinI = NR, MinJ = NR, MaxI = -1, MaxJ = -1;
        for (int32 J = 0; J < NR; ++J)
        {
            for (int32 I = 0; I < NR; ++I)
            {
                if (Read16(HeightData, (int64)J * NR + I) * UnitMm > SeaLevelMm)
                {
                    MinI = FMath::Min(MinI, I);
                    MaxI = FMath::Max(MaxI, I);
                    MinJ = FMath::Min(MinJ, J);
                    MaxJ = FMath::Max(MaxJ, J);
                }
            }
        }
        if (MaxI < 0)
        {
            OutError = TEXT("aucune terre : rien a eroder");
            return false;
        }
        G.I0 = FMath::Max(0, MinI - 1);
        G.J0 = FMath::Max(0, MinJ - 1);
        G.W = FMath::Min(NR - 1, MaxI + 1) - G.I0 + 1;
        G.H = FMath::Min(NR - 1, MaxJ + 1) - G.J0 + 1;
    }
    const int64 N = G.Num();

    // Tampons de travail, indexes par des pointeurs bruts (indices int64, l'operateur [] de TArray prend un int32).
    //   Height : altitude de travail en mm AU-DESSUS DE LA MER (0 pour la mer, qui ne bouge pas) ;
    //   Scratch : niveau d'eau apres l'inondation, puis surface drainee et niveau de base pendant l'erosion,
    //             puis second tampon du lissage ;
    //   Uplift : soulevement en centiemes de mm/an ; negatif = affaissement (rifts) : c'est lui qui entretient les lacs.
    TArray<int32> HeightArray, ScratchArray, OrderArray;
    TArray<int16> UpliftArray;
    TArray<uint8> DirArray;
    // N tient dans un int32 : la grille de travail est plus petite que le champ Height, borne a 2 Gio par Allocate.
    const int32 N32 = (int32)N;
    HeightArray.SetNumUninitialized(N32);
    ScratchArray.SetNumUninitialized(N32);
    UpliftArray.SetNumUninitialized(N32);
    DirArray.SetNumUninitialized(N32);
    int32* H = HeightArray.GetData();
    int32* Scratch = ScratchArray.GetData();
    int16* Uplift = UpliftArray.GetData();
    uint8* Dir = DirArray.GetData();

    int64 LandCells = 0;
    int32 MaxBefore = 0;
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(WorldMap_HydrologyInit);
        ParallelFor(G.H, [&](int32 Y)
            {
                for (int32 X = 0; X < G.W; ++X)
                {
                    const int64 L = (int64)Y * G.W + X;
                    const int64 Global = (int64)(G.J0 + Y) * NR + (G.I0 + X);
                    const int64 Mm = Read16(HeightData, Global) * UnitMm - SeaLevelMm;
                    const bool bLand = Mm > 0;
                    // Rugosite : une bosse par km (bruit de valeur) plus un bruit par case, +-InitialRoughnessM au total.
                    const int64 XM = OriginM + (G.I0 + X) * ReliefM;
                    const int64 YM = OriginM + (G.J0 + Y) * ReliefM;
                    const int64 Bump = ValueNoiseQ15(Map.GetSeed(), SaltRoughness, XM, YM, RoughnessPeriodM);
                    const int64 Grain = (int64)(Hash32(Map.GetSeed(), XM, YM, SaltRoughness + 1) & 0xFFFFu) - 32768;
                    const int64 Rough = FloorDiv((Bump + Grain) * P.InitialRoughnessM * 1000, 65536);
                    H[L] = bLand ? (int32)FMath::Max<int64>(Mm + Rough, LandFloorMm) : 0;
                    Dir[L] = bLand ? Unvisited : WorldMapFlow::None;
                    const int64 U = SampleUpliftCenti(Map, OriginM, OriginM + (G.I0 + X) * ReliefM, OriginM + (G.J0 + Y) * ReliefM);
                    Uplift[L] = (int16)FMath::Clamp<int64>(U, MIN_int16, MAX_int16);
                }
            });
        for (int64 L = 0; L < N; ++L)
        {
            LandCells += (Dir[L] != WorldMapFlow::None) ? 1 : 0;
            MaxBefore = FMath::Max(MaxBefore, H[L]);
        }
    }
    OutReport.LandCells = LandCells;
    OutReport.MaxHeightBeforeM = MaxBefore / 1000;
    OrderArray.SetNumUninitialized((int32)LandCells);   // < 2^31 : garanti par la taille maximale d'un champ
    int32* Order = OrderArray.GetData();
    TArray<TArray<FQueueEntry>> Buckets;
    TArray<FLakeCandidate> Kept;
    TArray<int32> Stack, Members;
    const int64 MinLakeCells = FMath::Max<int64>(1, ((int64)P.LakeMinAreaHa * 10000 + ReliefM * ReliefM - 1) / (ReliefM * ReliefM));
    const int64 MinLakeDepthMm = (int64)P.LakeMinDepthM * 1000;
    int64 FilledCells = 0;
    int64 FilledMm = 0;

    // Constantes du pas d'erosion.
    //   F = K dt racine(A) / distance, avec A = cases x pas^2 : F = K dt racine(cases) en droit, / 1,414 en diagonale.
    //   En Q16 : K (1e-7 /an) x dt (an) x racine(cases) (Q8, par ISqrt(cases << 16)) x 256 / 1e7.
    const int64 Dt = P.ErosionStepYears;
    const int64 KDt = (int64)P.ErosionK * Dt;
    const int64 UpliftPct = P.UpliftDuringErosionPct;
    const int64 SubsidencePct = P.SubsidenceDuringErosionPct;
    const int64 Diffusion = P.HillslopeDiffusionPct;
    int64 ErodedMm = 0;   // somme des abaissements (mm x cases), pour le bilan

    for (int32 Step = 0; Step < P.ErosionSteps; ++Step)
    {
        double T = FPlatformTime::Seconds();
        // ---- 1) Inondation : directions, ordre, cuvettes ; les petites cuvettes sont comblees. ----
        const int64 Count = Flood(G, H, Dir, Order, Scratch, Buckets);
        ResolvePits(G, H, Dir, Scratch, MinLakeCells, MinLakeDepthMm, Kept, FilledCells, FilledMm, Stack, Members);
        OutReport.FloodMs += (FPlatformTime::Seconds() - T) * 1000.0;

        // ---- 2) Surface drainee, 3) erosion implicite, dans l'ordre (case aval deja a jour). ----
        // Le niveau de base d'une case est le NIVEAU D'EAU de sa case aval (deja a jour) : son altitude, ou la
        // surface du lac si elle est sous l'eau. Deux consequences :
        //   - une riviere qui entre dans un lac s'arrete a sa surface (avec le fond, elle creuserait sous l'eau,
        //     deviendrait lac au pas suivant, et le lac remonterait les vallees) ;
        //   - une case sous le niveau d'eau de son aval est sous l'eau : pas d'erosion. Une case de cuvette que la
        //     baisse de l'exutoire vient de decouvrir s'erode tout de suite : un lac peut se vider en un seul pas
        //     (sinon, il ne perdrait qu'une case par pas, celle qui touche l'exutoire).
        // Ce niveau est range dans le tampon de surface drainee, a la place de la surface de la case qui vient
        // d'etre traitee : seule la case elle-meme lisait sa surface, et elle est deja passee.
        T = FPlatformTime::Seconds();
        int32* AreaThenLevel = Scratch;
        Accumulate(G, Dir, Order, Count, AreaThenLevel);
        for (int64 K = 0; K < Count; ++K)
        {
            const int32 L = Order[K];
            const int32 D = Dir[L] & DirMask;
            const int64 R = Neighbor(G, L, D);
            const bool bReceiverIsSea = R < 0 || Dir[R] == WorldMapFlow::None;
            const int64 BaseLevel = bReceiverIsSea ? 0 : AreaThenLevel[R];   // la mer : niveau de base 0
            // mm pendant ce pas ; negatif : affaissement, dose a part.
            const int64 Up = FloorDiv((int64)Uplift[L] * (Uplift[L] >= 0 ? UpliftPct : SubsidencePct) * Dt, 10000);
            int64 Raised = (int64)H[L] + Up;
            if (bReceiverIsSea)
            {
                Raised = FMath::Max<int64>(Raised, LandFloorMm);   // au bord de la mer : la cote ne bouge pas
            }
            int64 NewH = Raised;
            if (Raised > BaseLevel)
            {
                int64 F = KDt * ISqrt((int64)AreaThenLevel[L] << 16) * 256 / 10000000;
                if (D & 1)
                {
                    F = F * 1000 / 1414;   // diagonale : la pente se mesure sur 1,414 pas
                }
                // h' = (h + U dt + F h_aval) / (1 + F), en Q16, arrondi au plus proche. Toujours entre h_aval et h + U dt.
                NewH = FMath::Max<int64>((Raised * One16 + F * BaseLevel + (One16 + F) / 2) / (One16 + F), LandFloorMm);
            }
            // Sous l'eau (Raised <= BaseLevel) : pas d'erosion, l'eau y est au niveau de l'aval, et le fond peut
            // s'affaisser sous +1 m, voire sous le niveau de la mer (comme le fond du lac Tanganyika ou du Baikal) :
            // la surface du lac, elle, reste au niveau de son seuil.
            const int64 WaterLevel = FMath::Max<int64>(NewH, BaseLevel);
            ErodedMm += Raised - NewH;
            H[L] = (int32)FMath::Min<int64>(NewH, MAX_int32);
            AreaThenLevel[L] = (int32)FMath::Min<int64>(WaterLevel, MAX_int32);
        }
        OutReport.ErosionMs += (FPlatformTime::Seconds() - T) * 1000.0;

        // ---- 4) Lissage des versants : h += D (somme des 4 voisines - 4 h), la mer comptant pour 0. ----
        if (Diffusion > 0)
        {
            T = FPlatformTime::Seconds();
            int32* Next = Scratch;
            ParallelFor(G.H, [&](int32 Y)
                {
                    for (int32 X = 0; X < G.W; ++X)
                    {
                        const int64 L = (int64)Y * G.W + X;
                        if (Dir[L] == WorldMapFlow::None)
                        {
                            Next[L] = 0;
                            continue;
                        }
                        const int64 HE = X + 1 < G.W ? H[L + 1] : 0;
                        const int64 HW = X > 0 ? H[L - 1] : 0;
                        const int64 HN = Y + 1 < G.H ? H[L + G.W] : 0;
                        const int64 HS = Y > 0 ? H[L - G.W] : 0;
                        const int64 Lap = HE + HW + HN + HS - 4 * (int64)H[L];
                        // Plancher de +1 m pour les cases au-dessus ; un fond de lac deja plus bas n'est pas remonte.
                        const int64 Smoothed = H[L] + FloorDiv(Lap * Diffusion, 100);
                        Next[L] = (int32)(H[L] >= LandFloorMm ? FMath::Max<int64>(Smoothed, LandFloorMm) : Smoothed);
                    }
                });
            FMemory::Memcpy(H, Next, N * sizeof(int32));
            OutReport.DiffusionMs += (FPlatformTime::Seconds() - T) * 1000.0;
        }
        OutReport.Steps = Step + 1;
    }
    // Bilan net : enleve par les rivieres, moins ce qui a comble les cuvettes. mm x m2 -> 1e-2 km3.
    OutReport.ErodedVolumeKm3x100 = (ErodedMm - FilledMm) * ReliefM * ReliefM / 10000000000LL;

    // =================================================================
    // 5) Passe finale : directions, niveaux d'eau, lacs, debits, bassins.
    // =================================================================
    const double TFinal = FPlatformTime::Seconds();
    int32* Level = Scratch;
    const int64 Count = Flood(G, H, Dir, Order, Level, Buckets);

    // ---- Lacs : les cuvettes assez grandes et profondes, numerotees de la plus grande a la plus petite
    //      (a egalite, la premiere en ordre de balayage). Au-dela de 65535 (le champ est un uint16) : comblees. ----
    uint8* LakeData = Map.GetMutableFieldData(EWorldMapField::LakeId);
    {
        TRACE_CPUPROFILER_EVENT_SCOPE(WorldMap_HydrologyLakes);
        int64 FinalFilledCells = 0;
        ResolvePits(G, H, Dir, Level, MinLakeCells, MinLakeDepthMm, Kept, FinalFilledCells, FilledMm, Stack, Members);
        Kept.Sort([](const FLakeCandidate& A, const FLakeCandidate& B)
            {
                return A.Cells != B.Cells ? A.Cells > B.Cells : A.FirstCell < B.FirstCell;
            });
        for (int32 K = 0; K < Kept.Num(); ++K)
        {
            const bool bNumbered = K < 65535;
            Stack.Reset();
            Stack.Add(Kept[K].FirstCell);
            Dir[Kept[K].FirstCell] |= SeenBit;
            while (Stack.Num() > 0)
            {
                const int32 L = Stack.Pop(EAllowShrinking::No);
                for (int32 D = 0; D < 8; ++D)
                {
                    const int64 NB = Neighbor(G, L, D);
                    if (NB >= 0 && Dir[NB] != WorldMapFlow::None && (Dir[NB] & (PitBit | SeenBit)) == PitBit)
                    {
                        Dir[NB] |= SeenBit;
                        Stack.Add((int32)NB);
                    }
                }
                if (bNumbered)
                {
                    WriteU16(LakeData, G.GlobalIndex(L), (uint32)(K + 1));
                }
                else
                {
                    H[L] = Level[L];
                    Dir[L] &= DirMask;
                    ++FinalFilledCells;
                }
            }
        }
        for (int64 L = 0; L < N; ++L)
        {
            if (Dir[L] != WorldMapFlow::None)
            {
                Dir[L] &= (uint8)~SeenBit;
            }
        }
        OutReport.FilledCells = (int32)FMath::Min<int64>(FinalFilledCells, MAX_int32);
    }

    // ---- Debits, puis bassins (de l'embouchure vers l'amont : l'ordre range chaque case apres son aval). ----
    int32* Area = Level;   // le niveau d'eau ne sert plus
    Accumulate(G, Dir, Order, Count, Area);

    uint8* FlowData = Map.GetMutableFieldData(EWorldMapField::FlowDir);
    uint8* DischargeData = Map.GetMutableFieldData(EWorldMapField::Discharge);
    uint8* BasinData = Map.GetMutableFieldData(EWorldMapField::Basin);

    // Embouchures (cases dont l'aval est la mer), de la plus grande surface drainee a la plus petite.
    TArray<int32> Outlets;
    for (int64 K = 0; K < Count; ++K)
    {
        const int32 L = Order[K];
        const int64 R = Neighbor(G, L, Dir[L] & DirMask);
        if (R < 0 || Dir[R] == WorldMapFlow::None)
        {
            Outlets.Add(L);
        }
    }
    Outlets.Sort([Area](const int32 A, const int32 B)
        {
            return Area[A] != Area[B] ? Area[A] > Area[B] : A < B;
        });
    // Bassins, ecrits directement dans le champ : l'embouchure recoit son rang, chaque case celui de son aval
    // (deja ecrit : l'ordre range chaque case apres son aval).
    for (int32 K = 0; K < Outlets.Num(); ++K)
    {
        WriteU16(BasinData, G.GlobalIndex(Outlets[K]), (uint32)FMath::Min(K + 1, 65535));
    }
    OutReport.NumBasins = FMath::Min(Outlets.Num(), 65534);
    for (int64 K = 0; K < Count; ++K)
    {
        const int32 L = Order[K];
        const int64 R = Neighbor(G, L, Dir[L] & DirMask);
        if (R >= 0 && Dir[R] != WorldMapFlow::None)
        {
            WriteU16(BasinData, G.GlobalIndex(L), ReadU16(BasinData, G.GlobalIndex(R)));
        }
    }

    // Les plus grandes rivieres : embouchure, puis on remonte toujours le plus gros affluent jusqu'a la source.
    const int64 RiverMinCells = FMath::Max<int64>(1, (int64)P.RiverMinAreaKm2 * Km * Km / (ReliefM * ReliefM));
    for (int32 K = 0; K < Outlets.Num() && K < MaxRiversListed; ++K)
    {
        const int32 Mouth = Outlets[K];
        if (Area[Mouth] < RiverMinCells)
        {
            break;
        }
        FWorldMapRiver River;
        River.MouthI = G.I0 + Mouth % G.W;
        River.MouthJ = G.J0 + Mouth / G.W;
        River.AreaCells = Area[Mouth];
        River.BasinId = (int32)ReadU16(BasinData, G.GlobalIndex(Mouth));
        int64 LengthM = 0;
        int32 Cur = Mouth;
        while (true)
        {
            int32 Best = -1;
            int32 BestDir = 0;
            for (int32 D = 0; D < 8; ++D)
            {
                const int64 NB = Neighbor(G, Cur, D);
                // Affluent : une voisine de terre dont l'aval est la case courante.
                if (NB >= 0 && Dir[NB] != WorldMapFlow::None && Neighbor(G, NB, Dir[NB] & DirMask) == Cur
                    && (Best < 0 || Area[NB] > Area[Best]))
                {
                    Best = (int32)NB;
                    BestDir = D;
                }
            }
            if (Best < 0)
            {
                break;
            }
            LengthM += (BestDir & 1) ? ReliefM * 1414 / 1000 : ReliefM;
            Cur = Best;
        }
        River.SourceI = G.I0 + Cur % G.W;
        River.SourceJ = G.J0 + Cur / G.W;
        River.LengthM = (int32)FMath::Min<int64>(LengthM, MAX_int32);
        OutReport.Rivers.Add(River);
    }

    // ---- Ecriture dans la carte (cases de terre ; la mer garde ses valeurs : altitude intacte, FlowDir 255). ----
    int32 MaxAfter = 0;
    for (int64 L = 0; L < N; ++L)
    {
        if (Dir[L] == WorldMapFlow::None)
        {
            continue;
        }
        const int64 Global = G.GlobalIndex(L);
        Write16(HeightData, Global, (int32)FloorDiv(SeaLevelMm + H[L], UnitMm));
        FlowData[Global] = (uint8)(Dir[L] & DirMask);
        DischargeData[Global] = WorldMapFlow::EncodeAreaCells(Area[L]);
        MaxAfter = FMath::Max(MaxAfter, H[L]);
    }
    OutReport.MaxHeightAfterM = MaxAfter / 1000;
    OutReport.FinalMs = (FPlatformTime::Seconds() - TFinal) * 1000.0;

    ComputeFieldStats(Map, OutReport);
    return true;
}

void FWorldMapHydrology::ComputeFieldStats(const FWorldMap& Map, FWorldMapHydrologyReport& InOutReport)
{
    using namespace WorldMapHydro;
    TRACE_CPUPROFILER_EVENT_SCOPE(WorldMap_HydrologyStats);
    const FWorldMapParams& MP = Map.GetParams();
    const int32 NR = Map.GetSize(EWorldMapGrid::Relief);
    const int64 ReliefM = MP.ReliefCellM;
    const int64 SeaLevelCm = (int64)Map.GetSeaLevelVox() * Map.GetVoxelSizeCm();
    const uint8* HeightData = Map.GetFieldData(EWorldMapField::Height);
    const uint8* FlowData = Map.GetFieldData(EWorldMapField::FlowDir);
    const uint8* DischargeData = Map.GetFieldData(EWorldMapField::Discharge);
    const uint8* LakeData = Map.GetFieldData(EWorldMapField::LakeId);
    const uint8* BasinData = Map.GetFieldData(EWorldMapField::Basin);

    // Seuil de riviere en code de debit : approche a 9 % pres (le code est logarithmique), meme valeur partout.
    const int64 RiverMinCells = FMath::Max<int64>(1, (int64)MP.Hydrology.RiverMinAreaKm2 * Km * Km / (ReliefM * ReliefM));
    const uint8 RiverCode = WorldMapFlow::EncodeAreaCells(RiverMinCells);

    int64 LandCells = 0;
    int64 RiverCells = 0;
    int64 LakeCells = 0;
    uint32 MaxBasin = 0;
    uint32 MaxLake = 0;
    for (int64 Idx = 0; Idx < (int64)NR * NR; ++Idx)
    {
        if (FlowData[Idx] == WorldMapFlow::None)
        {
            continue;
        }
        ++LandCells;
        RiverCells += DischargeData[Idx] >= RiverCode ? 1 : 0;
        const uint32 Lake = ReadU16(LakeData, Idx);
        LakeCells += Lake != 0 ? 1 : 0;
        MaxLake = FMath::Max(MaxLake, Lake);
        const uint32 Basin = ReadU16(BasinData, Idx);
        MaxBasin = FMath::Max(MaxBasin, Basin < 65535u ? Basin : 0u);
    }
    InOutReport.LandCells = LandCells;
    InOutReport.RiverCells = RiverCells;
    InOutReport.LakeCells = LakeCells;
    InOutReport.NumBasins = (int32)MaxBasin;
    InOutReport.NumLakes = (int32)MaxLake;

    // Lacs : surface, fond, et sortie (case du lac dont l'aval n'est pas dans le lac). Le niveau de l'eau est
    // l'altitude de la case aval de la sortie : c'est le seuil par lequel le lac deborde (voir l'inondation).
    TArray<FWorldMapLake> Lakes;
    Lakes.SetNum((int32)MaxLake + 1);
    TArray<int32> MinBedUnits;
    MinBedUnits.Init(MAX_int32, (int32)MaxLake + 1);
    for (int32 J = 0; J < NR; ++J)
    {
        for (int32 I = 0; I < NR; ++I)
        {
            const int64 Idx = (int64)J * NR + I;
            const uint32 Id = ReadU16(LakeData, Idx);
            if (Id == 0)
            {
                continue;
            }
            FWorldMapLake& Lake = Lakes[(int32)Id];
            Lake.Id = (int32)Id;
            ++Lake.Cells;
            MinBedUnits[(int32)Id] = FMath::Min(MinBedUnits[(int32)Id], Read16(HeightData, Idx));
            const uint8 D = FlowData[Idx];
            if (Lake.OutletI < 0 && D < 8)
            {
                const int32 TI = I + WorldMapFlow::DX[D];
                const int32 TJ = J + WorldMapFlow::DY[D];
                if (TI >= 0 && TJ >= 0 && TI < NR && TJ < NR && ReadU16(LakeData, (int64)TJ * NR + TI) != Id)
                {
                    Lake.OutletI = I;
                    Lake.OutletJ = J;
                    Lake.LevelCm = (int32)(Read16(HeightData, (int64)TJ * NR + TI) * (int64)WorldMapHeightUnitCm - SeaLevelCm);
                }
            }
        }
    }
    InOutReport.Lakes.Reset();
    for (int32 Id = 1; Id <= (int32)MaxLake; ++Id)
    {
        FWorldMapLake& Lake = Lakes[Id];
        if (Lake.Cells == 0)
        {
            continue;
        }
        Lake.MaxDepthCm = (int32)FMath::Max<int64>(0, Lake.LevelCm - ((int64)MinBedUnits[Id] * WorldMapHeightUnitCm - SeaLevelCm));
        InOutReport.Lakes.Add(Lake);
    }
}

int64 FWorldMapHydrology::TraceDownstream(const FWorldMap& Map, int32 I, int32 J, int32 MaxSteps, TArray<FIntPoint>& OutPath)
{
    OutPath.Reset();
    const int32 NR = Map.GetSize(EWorldMapGrid::Relief);
    const int64 ReliefM = Map.GetParams().ReliefCellM;
    const uint8* FlowData = Map.GetFieldData(EWorldMapField::FlowDir);
    int64 LengthM = 0;
    // MaxSteps borne aussi une carte abimee (une boucle d'ecoulement est impossible par construction).
    while (I >= 0 && J >= 0 && I < NR && J < NR && OutPath.Num() < MaxSteps)
    {
        OutPath.Add(FIntPoint(I, J));
        const uint8 D = FlowData[(int64)J * NR + I];
        if (D >= 8)
        {
            break;   // la mer
        }
        LengthM += (D & 1) ? ReliefM * 1414 / 1000 : ReliefM;
        I += WorldMapFlow::DX[D];
        J += WorldMapFlow::DY[D];
    }
    return LengthM;
}
