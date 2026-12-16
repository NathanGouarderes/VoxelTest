// =====================================================================
//  LES CHAMPS (vie des villes, phase 9) : chaque village decide, d'un commun accord, quelles terres cultiver.
//
//  1) Le pays autour du site est vu en carres de 8 m. Une terre est bonne si elle est a l'ecart (24 m au moins de toute
//     maison), libre (ni rue, ni route, ni riviere, ni lot a batir), presque plate, et surtout faite de TERRE : on
//     demande au generateur de terrain ce qu'il y a 30 cm sous l'herbe. Roche, sable et eboulis sont ecartes.
//  2) Les foyers sans champ se reunissent (tout le village ; en ville, les fermes d'un meme quartier). On leur propose
//     les meilleures terres des environs, et CHAQUE FOYER vote : il veut un sol plat, et pas trop loin de chez lui.
//  3) Tant qu'aucune terre n'a la majorite, celle qui a le moins de voix est retiree et ses partisans se reportent sur
//     leur choix suivant. La terre elue est donc acceptee par plus de la moitie des foyers.
//  4) On trace le chemin qui y mene depuis la rue la plus proche, en contournant maisons et rivieres. Terre
//     inaccessible : retiree, on revote.
//  Puis on recommence avec les foyers restants, jusqu'a ce que chacun ait son lopin (ou qu'il n'y ait plus de terre).
//
//  Tout est deterministe (plan + terrain) : le meme vote donne le meme champ sur toutes les machines.
// =====================================================================
#include "Settlement/FSettlementGenerator.h"

#include "VoxelMath.h"
#include "Async/ParallelFor.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

using namespace SettlementHash;

static TAutoConsoleVariable<int32> CVarSettlementFields(
	TEXT("Settlement.Fields"), 1,
	TEXT("Villes : 1 = chaque village choisit des champs a l'ecart et les cultive, 0 = aucun champ (a regler au lancement, avant la generation)."));

namespace
{
	constexpr int32 FieldCellM = FSettlementField::StripWidthM;                  // carre de terre : la largeur d'un lopin
	constexpr int32 StripCells = FSettlementField::StripLengthM / FieldCellM;    // longueur d'un lopin, en carres
	constexpr int32 MinClearCells = 4;          // a l'ecart : 3 carres libres (24 m) entre la terre et une maison
	constexpr int32 MaxClearCells = 45;         // au-dela (360 m), trop loin pour y aller a pied
	constexpr float MaxCellSlope = 0.16f;       // entre deux carres voisins
	constexpr double RuralReachM = 340.0;       // milieu des foyers -> milieu de la terre
	constexpr double UrbanReachM = 290.0;
	constexpr double UrbanGroupM = 130.0;       // en ville, les fermes a moins de 130 m se reunissent
	constexpr int32 MaxPathCells = 110;
	constexpr int32 MaxFieldsPerSite = 400;

	FORCEINLINE int32 FieldCeilDiv(int32 A, int32 B) { return -FloorDivInt(-A, B); }

	// Formes proposees, de la plus grande a la plus petite : lopins par planche, planches.
	struct FFieldShape { int32 Strips; int32 Banks; };
	constexpr FFieldShape FieldShapes[] = { { 12, 2 }, { 8, 2 }, { 12, 1 }, { 5, 2 }, { 8, 1 }, { 5, 1 }, { 3, 1 } };

	enum ELand : uint8
	{
		Land_Building = 1,   // une maison, un mur
		Land_Water    = 2,
		Land_Road     = 4,
		Land_Street   = 8,
		Land_Lot      = 16,  // une maison pourra y etre batie
	};

	// Le pays autour d'un site, dans le repere tourne du site.
	struct FLand
	{
		int32 G = 0;                // G x G carres
		int32 Cell = 80;            // cote d'un carre, en voxels
		FIntPoint Origin = FIntPoint::ZeroValue;
		SettlementRot::FPlanFrame Frame;
		TArray<uint8> Flags;        // ELand
		TArray<uint8> Clear;        // distance (carres, diagonales comprises) a la maison la plus proche
		TArray<float> Height;
		TArray<uint8> Good;
		TArray<int32> BadSum;       // sommes cumulees (G + 1)^2 : carres mauvais, et pente en milliemes
		TArray<int32> SlopeSum;
		TArray<uint8> Taken;        // deja donne : 1 un autre champ, 2 un chemin de champ

		FORCEINLINE bool In(int32 X, int32 Y) const { return X >= 0 && X < G && Y >= 0 && Y < G; }
		FORCEINLINE int32 Idx(int32 X, int32 Y) const { return Y * G + X; }
		FORCEINLINE FIntPoint CellOfPlan(const FIntPoint& P) const { return FIntPoint(FloorDivInt(P.X - Origin.X, Cell), FloorDivInt(P.Y - Origin.Y, Cell)); }
		FORCEINLINE FIntPoint CellOfWorld(int32 GX, int32 GY) const { return CellOfPlan(Frame.WorldToPlan(GX, GY)); }
		FORCEINLINE FIntPoint CenterPlan(int32 X, int32 Y) const { return FIntPoint(Origin.X + X * Cell + Cell / 2, Origin.Y + Y * Cell + Cell / 2); }
		FORCEINLINE FIntPoint CenterWorld(int32 X, int32 Y) const { const FIntPoint P = CenterPlan(X, Y); return Frame.PlanToWorld(P.X, P.Y); }

		void Flag(int32 GX, int32 GY, uint8 Bits)
		{
			const FIntPoint C = CellOfWorld(GX, GY);
			if (In(C.X, C.Y)) Flags[Idx(C.X, C.Y)] |= Bits;
		}
		// Tous les carres touches par un disque (routes, rivieres).
		void FlagDisc(double GX, double GY, int32 Radius, uint8 Bits)
		{
			const FIntPoint P = Frame.WorldToPlan(FMath::FloorToInt(GX), FMath::FloorToInt(GY));
			const FIntPoint A = CellOfPlan(P - FIntPoint(Radius, Radius)), B = CellOfPlan(P + FIntPoint(Radius, Radius));
			for (int32 Y = FMath::Max(A.Y, 0); Y <= FMath::Min(B.Y, G - 1); ++Y)
			{
				for (int32 X = FMath::Max(A.X, 0); X <= FMath::Min(B.X, G - 1); ++X) Flags[Idx(X, Y)] |= Bits;
			}
		}
		void FlagSegment(double AX, double AY, double BX, double BY, int32 Radius, uint8 Bits, double ReachVox)
		{
			const double Len = FMath::Sqrt((BX - AX) * (BX - AX) + (BY - AY) * (BY - AY));
			const FVector2D Mid((AX + BX) * 0.5 - Frame.Pivot.X, (AY + BY) * 0.5 - Frame.Pivot.Y);
			if (Mid.Size() - Len * 0.5 > ReachVox) return;   // loin du site
			const int32 Steps = FMath::Max(1, FMath::CeilToInt(Len / (Cell / 2)));
			for (int32 s = 0; s <= Steps; ++s)
			{
				const double T = (double)s / Steps;
				FlagDisc(AX + (BX - AX) * T, AY + (BY - AY) * T, Radius, Bits);
			}
		}
		// L'emprise d'un batiment : un point tous les demi-carres, bords compris.
		void FlagFootprint(const FBuildingDesc& B, uint8 Bits)
		{
			const SettlementRot::FPlanFrame F = BuildingFrame(B);
			const int32 Pas = FMath::Max(Cell / 2, 1);
			for (int32 y = 0;; y += Pas)
			{
				const int32 LY = FMath::Min(y, B.SizeXY.Y - 1);
				for (int32 x = 0;; x += Pas)
				{
					const int32 LX = FMath::Min(x, B.SizeXY.X - 1);
					const FIntPoint W = F.PlanToWorld(B.MinXY.X + LX, B.MinXY.Y + LY);
					Flag(W.X, W.Y, Bits);
					if (LX == B.SizeXY.X - 1) break;
				}
				if (LY == B.SizeXY.Y - 1) break;
			}
		}
		FORCEINLINE int32 Sum(const TArray<int32>& S, int32 X, int32 Y, int32 W, int32 H) const
		{
			const int32 K = G + 1;
			return S[(Y + H) * K + X + W] - S[Y * K + X + W] - S[(Y + H) * K + X] + S[Y * K + X];
		}
	};

	// Une terre proposee au vote.
	struct FChoice
	{
		int32 X = 0, Y = 0;          // coin min, en carres
		int32 W = 0, H = 0;          // taille, en carres (passage compris)
		int32 Strips = 0, Banks = 1;
		bool bAlongX = false;
		float Slope = 0.f;
		double Score = 0.0;          // pour n'en garder que la meilleure de chaque coin du pays
		FVector2D Mid = FVector2D::ZeroVector;   // carres
		bool bOut = false;           // sans chemin pour y aller
	};

	struct FVoter
	{
		FVector2D At = FVector2D::ZeroVector;   // carres
		uint32 Seed = 0;
		bool bServed = false;
		bool bHopeless = false;
	};

	// Vote a elimination : rend la terre elue (INDEX_NONE s'il n'y en a plus), ses voix et le nombre de tours.
	int32 HoldCouncil(const TArray<FChoice>& Choices, const TArray<FVoter>& Voters, const TArray<int32>& Group, int32& OutVotes, int32& OutRounds)
	{
		const int32 NumC = Choices.Num();
		TArray<bool> In;
		In.SetNum(NumC);
		int32 Left = 0;
		for (int32 c = 0; c < NumC; ++c) { In[c] = !Choices[c].bOut; Left += In[c] ? 1 : 0; }
		// Ce que pense chaque foyer de chaque terre : la pente fatigue, la distance aussi, et chacun a ses gouts.
		TArray<float> Like;
		Like.SetNum(NumC * Group.Num());
		for (int32 g = 0; g < Group.Num(); ++g)
		{
			const FVoter& V = Voters[Group[g]];
			for (int32 c = 0; c < NumC; ++c)
			{
				const double DistM = FVector2D::Distance(V.At, Choices[c].Mid) * FieldCellM;
				const double Taste = 12.0 * ToFloat01(Hash3(V.Seed, (uint32)(Choices[c].X * 4099 + Choices[c].Y), 0xF1E1u));
				Like[g * NumC + c] = (float)(100.0 - 300.0 * Choices[c].Slope - 0.22 * DistM + Taste);
			}
		}
		OutRounds = 0;
		TArray<int32> Votes;
		while (Left > 0)
		{
			++OutRounds;
			Votes.Init(0, NumC);
			for (int32 g = 0; g < Group.Num(); ++g)
			{
				int32 Best = INDEX_NONE;
				for (int32 c = 0; c < NumC; ++c)
				{
					if (In[c] && (Best == INDEX_NONE || Like[g * NumC + c] > Like[g * NumC + Best])) Best = c;
				}
				++Votes[Best];
			}
			int32 First = INDEX_NONE, Last = INDEX_NONE;
			for (int32 c = 0; c < NumC; ++c)
			{
				if (!In[c]) continue;
				if (First == INDEX_NONE || Votes[c] > Votes[First]) First = c;
				if (Last == INDEX_NONE || Votes[c] < Votes[Last] || (Votes[c] == Votes[Last] && Choices[c].Score < Choices[Last].Score)) Last = c;
			}
			if (Votes[First] * 2 > Group.Num() || Left == 1)
			{
				OutVotes = Votes[First];
				return First;
			}
			In[Last] = false;
			--Left;
		}
		return INDEX_NONE;
	}

	// Le chemin de la rue la plus proche jusqu'au passage du champ : parcours en largeur dans les carres libres, puis
	// lignes droites. Remplit Path (voxels PLAN, de la rue au champ).
	bool FindAccess(const FLand& L, const FSettlementStreetGrid& S, const FChoice& C, TArray<FIntPoint>& Path, int32& OutStreetZ, bool& bOutAtEnd)
	{
		const int32 Head = StripCells;   // rang du passage, en carres depuis le debut des lopins
		auto Inside = [&C](int32 X, int32 Y) { return X >= C.X && X < C.X + C.W && Y >= C.Y && Y < C.Y + C.H; };
		// Les deux bouts du passage, juste dehors.
		const FIntPoint Gates[2] = {
			C.bAlongX ? FIntPoint(C.X + Head, C.Y - 1) : FIntPoint(C.X - 1, C.Y + Head),
			C.bAlongX ? FIntPoint(C.X + Head, C.Y + C.H) : FIntPoint(C.X + C.W, C.Y + Head) };
		for (int32 Pass = 0; Pass < 3; ++Pass)
		{
			// D'abord sans traverser les lots a batir (une maison y fermerait le chemin plus tard) ; sinon, tant pis. En
			// dernier recours, par toute rue ou route, meme dans un carre ou il y a aussi un mur ou de l'eau (pont).
			const uint8 Walls = (uint8)(Land_Building | Land_Water | (Pass == 0 ? Land_Lot : 0));
			const uint8 Open = (uint8)(Pass == 2 ? Land_Street | Land_Road : 0);
			auto CanPass = [&](int32 X, int32 Y) { return L.In(X, Y) && (!(L.Flags[L.Idx(X, Y)] & Walls) || (L.Flags[L.Idx(X, Y)] & Open)) && L.Taken[L.Idx(X, Y)] != 1 && !Inside(X, Y); };
			TMap<int32, int32> From;             // carre -> carre d'ou l'on vient (lui-meme : un bout du passage)
			TArray<TPair<int32, int32>> Queue;   // (carre, pas)
			for (const FIntPoint& A : Gates)
			{
				if (!CanPass(A.X, A.Y)) continue;
				From.Add(L.Idx(A.X, A.Y), L.Idx(A.X, A.Y));
				Queue.Emplace(L.Idx(A.X, A.Y), 0);
			}
			for (int32 q = 0; q < Queue.Num(); ++q)
			{
				const int32 Cur = Queue[q].Key;
				const int32 Steps = Queue[q].Value;
				const int32 X = Cur % L.G, Y = Cur / L.G;
				if (L.Flags[Cur] & Land_Street)
				{
					// La rue : une de ses cellules (4 m) dans ce carre. Puis le chemin, a l'envers.
					FIntPoint Street(0, 0);
					bool bStreet = false;
					const FIntPoint Mid = L.CenterPlan(X, Y);
					for (int32 k = 0; k < 4 && !bStreet; ++k)
					{
						const FIntPoint P = Mid + FIntPoint((k & 1) ? L.Cell / 4 : -L.Cell / 4, (k & 2) ? L.Cell / 4 : -L.Cell / 4);
						const int32 SX = FloorDivInt(P.X - S.OriginVox.X, S.CellVox), SY = FloorDivInt(P.Y - S.OriginVox.Y, S.CellVox);
						if (!S.IsWalkable(SX, SY)) continue;
						Street = FIntPoint(S.OriginVox.X + SX * S.CellVox + S.CellVox / 2, S.OriginVox.Y + SY * S.CellVox + S.CellVox / 2);
						OutStreetZ = S.GroundAt(SX, SY);
						bStreet = true;
					}
					if (bStreet)
					{
						TArray<FIntPoint> Raw;
						Raw.Add(Street);
						int32 At = Cur;
						while (From[At] != At)
						{
							At = From[At];
							Raw.Add(L.CenterPlan(At % L.G, At / L.G));
						}
						const FIntPoint Gate(At % L.G, At / L.G);
						bOutAtEnd = Gate == Gates[1];
						// Le seuil du champ : au milieu du bout du passage.
						const FIntPoint G = L.CenterPlan(Gate.X, Gate.Y);
						const int32 Half = bOutAtEnd ? -L.Cell / 2 : L.Cell / 2;
						if (Raw.Num() == 1) Raw.Add(G);
						Raw.Add(C.bAlongX ? FIntPoint(G.X, G.Y + Half) : FIntPoint(G.X + Half, G.Y));
						// On tire droit d'un point au plus lointain qu'on voit.
						auto Sees = [&](const FIntPoint& A, const FIntPoint& B)
						{
							const double Len = FVector2D::Distance(FVector2D(A.X, A.Y), FVector2D(B.X, B.Y));
							const int32 N = FMath::Max(1, FMath::CeilToInt(Len / (L.Cell / 8)));
							for (int32 s = 1; s < N; ++s)
							{
								const FIntPoint P(FMath::RoundToInt(FMath::Lerp((double)A.X, (double)B.X, (double)s / N)), FMath::RoundToInt(FMath::Lerp((double)A.Y, (double)B.Y, (double)s / N)));
								const FIntPoint K = L.CellOfPlan(P);
								if (!CanPass(K.X, K.Y)) return false;
							}
							return true;
						};
						Path.Reset();
						Path.Add(Raw[0]);
						for (int32 k = 0; k + 1 < Raw.Num();)
						{
							int32 Next = k + 1;
							for (int32 j = FMath::Min(Raw.Num() - 1, k + 30); j > k + 1; --j)
							{
								if (Sees(Raw[k], Raw[j])) { Next = j; break; }
							}
							Path.Add(Raw[Next]);
							k = Next;
						}
						return true;
					}
				}
				if (Steps >= MaxPathCells) continue;
				constexpr int32 DX[4] = { -1, 1, 0, 0 }, DY[4] = { 0, 0, -1, 1 };
				for (int32 d = 0; d < 4; ++d)
				{
					const int32 NX = X + DX[d], NY = Y + DY[d];
					if (!CanPass(NX, NY) || From.Contains(L.Idx(NX, NY))) continue;
					From.Add(L.Idx(NX, NY), Cur);
					Queue.Emplace(L.Idx(NX, NY), Steps + 1);
				}
			}
		}
		return false;
	}

	// Les terres que le groupe peut choisir : la plus grande forme utile qui trouve sa place, une seule par coin du pays.
	void FindChoices(const FLand& L, const FVector2D& Mid, double ReachCells, int32 Need, const TArray<FSettlementField>& Fields, int32 NumOthers, TArray<FChoice>& Out)
	{
		constexpr int32 Sectors = 5;
		const int32 LoX = FMath::FloorToInt(Mid.X - ReachCells), LoY = FMath::FloorToInt(Mid.Y - ReachCells);
		const int32 Span = FMath::CeilToInt(2.0 * ReachCells) + 1;
		for (const FFieldShape& Shape : FieldShapes)
		{
			if (Shape.Strips * Shape.Banks > Need && Shape.Strips > 3) continue;   // bien trop grand pour eux
			FChoice Best[Sectors * Sectors];
			bool bHas[Sectors * Sectors] = {};
			for (int32 Side = 0; Side < 2; ++Side)
			{
				FChoice C;
				C.Strips = Shape.Strips;
				C.Banks = Shape.Banks;
				C.bAlongX = Side == 1;
				const int32 Len = C.Banks * StripCells + 1;
				C.W = C.bAlongX ? Len : C.Strips;
				C.H = C.bAlongX ? C.Strips : Len;
				for (C.Y = FMath::Max(LoY, 1); C.Y + C.H < FMath::Min(LoY + Span, L.G); ++C.Y)
				{
					for (C.X = FMath::Max(LoX, 1); C.X + C.W < FMath::Min(LoX + Span, L.G); ++C.X)
					{
						if (L.Sum(L.BadSum, C.X, C.Y, C.W, C.H) != 0) continue;
						C.Mid = FVector2D(C.X + C.W * 0.5, C.Y + C.H * 0.5);
						const double Dist = FVector2D::Distance(C.Mid, Mid);
						if (Dist > ReachCells) continue;
						C.Slope = L.Sum(L.SlopeSum, C.X, C.Y, C.W, C.H) / (1000.f * C.W * C.H);
						C.Score = -300.0 * C.Slope - 0.22 * Dist * FieldCellM;
						const int32 Sector = FMath::Clamp((int32)((C.Mid.X - LoX) * Sectors / Span), 0, Sectors - 1)
							+ Sectors * FMath::Clamp((int32)((C.Mid.Y - LoY) * Sectors / Span), 0, Sectors - 1);
						if (bHas[Sector] && Best[Sector].Score >= C.Score) continue;
						bool bFree = true;   // un carre de marge avec les champs et les chemins deja choisis
						for (int32 y = C.Y - 1; y <= C.Y + C.H && bFree; ++y)
						{
							for (int32 x = C.X - 1; x <= C.X + C.W && bFree; ++x) bFree = !L.In(x, y) || L.Taken[L.Idx(x, y)] == 0;
						}
						if (!bFree) continue;
						Best[Sector] = C;
						bHas[Sector] = true;
					}
				}
			}
			for (int32 s = 0; s < Sectors * Sectors; ++s)
			{
				if (!bHas[s]) continue;
				const FChoice& C = Best[s];
				FIntPoint WMin, WMax;
				L.Frame.BoundsOf(L.Origin + FIntPoint(C.X * L.Cell, C.Y * L.Cell), FIntPoint(C.W * L.Cell, C.H * L.Cell), WMin, WMax);
				bool bFree = true;   // le champ d'un village voisin ?
				for (int32 f = 0; f < NumOthers && bFree; ++f)
				{
					const FSettlementField& O = Fields[f];
					bFree = WMax.X < O.WorldMin.X || WMin.X > O.WorldMax.X || WMax.Y < O.WorldMin.Y || WMin.Y > O.WorldMax.Y;
				}
				if (bFree) Out.Add(C);
			}
			if (Out.Num() > 0) return;
		}
	}
}

void FSettlementGenerator::ChooseFields(const FSettlementGenInput& In, FSettlementPlan& Plan) const
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Settlement_ChooseFields);
	Plan.Fields.Reset();
	if (CVarSettlementFields.GetValueOnAnyThread() == 0) return;
	const double T0 = FPlatformTime::Seconds();
	const int32 VoxPerM = FMath::Max(100 / FMath::Max(In.VoxelSizeCm, 1), 1);
	int32 AllVoters = 0, AllServed = 0, AllStrips = 0;

	for (const FSettlementSite& Site : Plan.Sites)
	{
		const FSettlementStreetGrid* S = nullptr;
		for (const TSharedPtr<const FSettlementStreetGrid, ESPMode::ThreadSafe>& Ptr : Plan.StreetGrids)
		{
			if (Ptr.IsValid() && Ptr->SiteId == Site.Id) { S = Ptr.Get(); break; }
		}
		if (!S) continue;   // chateau seul : personne a nourrir

		// ---- 1) Le pays ----
		const bool bUrban = IsUrbanSettlement(Site.Type);
		FLand L;
		L.Cell = FieldCellM * VoxPerM;
		L.Frame = S->Frame;
		const int32 Margin = FMath::DivideAndRoundUp(MaxClearCells * L.Cell, S->CellVox * 2) * 2;   // en cellules de rue, pair
		L.G = FMath::DivideAndRoundUp((S->G + 2 * Margin) * S->CellVox, L.Cell);
		L.Origin = S->OriginVox - FIntPoint(Margin * S->CellVox, Margin * S->CellVox);
		const int32 Num = L.G * L.G;
		L.Flags.SetNumZeroed(Num);
		L.Taken.SetNumZeroed(Num);
		L.Height.SetNumZeroed(Num);
		L.Good.SetNumZeroed(Num);

		const double ReachVox = L.G * L.Cell * 0.75;   // demi-diagonale du carre, un peu plus
		TArray<FVoter> Voters;
		for (const FBuildingDesc& B : Plan.Buildings)
		{
			const FIntPoint C = BuildingCenterXY(B);
			if (FMath::Abs((double)C.X - Site.CenterVox.X) > ReachVox || FMath::Abs((double)C.Y - Site.CenterVox.Y) > ReachVox) continue;
			L.FlagFootprint(B, Land_Building);
			// Les foyers qui cultivent : les fermes, et au village presque toutes les maisons.
			if (B.SettlementId != Site.Id || !(B.Type == EBuildingType::Farm || (!bUrban && B.Type == EBuildingType::House))) continue;
			const FIntPoint P = L.Frame.WorldToPlan(C.X, C.Y);
			FVoter& V = Voters.AddDefaulted_GetRef();
			V.At = FVector2D((double)(P.X - L.Origin.X) / L.Cell, (double)(P.Y - L.Origin.Y) / L.Cell);
			V.Seed = B.Seed;
		}
		if (Voters.Num() == 0) continue;
		for (const FGrowthLot& Lot : Plan.GrowthLots)
		{
			if (Lot.SiteId == Site.Id) L.FlagFootprint(Lot.Desc, Land_Lot);
		}
		for (const FRoadPath& Road : Plan.Roads)
		{
			for (int32 k = 0; k + 1 < Road.PointsXY.Num(); ++k)
			{
				L.FlagSegment(Road.PointsXY[k].X, Road.PointsXY[k].Y, Road.PointsXY[k + 1].X, Road.PointsXY[k + 1].Y, Road.HalfWidthVox + 2 * VoxPerM, Land_Road, ReachVox);
			}
		}
		for (const TArray<FVector2D>& River : In.RiversXYVox)
		{
			for (int32 k = 0; k + 1 < River.Num(); ++k)
			{
				L.FlagSegment(River[k].X, River[k].Y, River[k + 1].X, River[k + 1].Y, 8 * VoxPerM, Land_Water, ReachVox);
			}
		}
		for (int32 Y = 0; Y < S->G; ++Y)
		{
			for (int32 X = 0; X < S->G; ++X)
			{
				if (!S->IsWalkable(X, Y)) continue;
				const FIntPoint C = L.CellOfPlan(FIntPoint(S->OriginVox.X + X * S->CellVox + S->CellVox / 2, S->OriginVox.Y + Y * S->CellVox + S->CellVox / 2));
				if (L.In(C.X, C.Y)) L.Flags[L.Idx(C.X, C.Y)] |= Land_Street;
			}
		}

		// Distance a la maison la plus proche : deux balayages.
		L.Clear.Init(255, Num);
		auto Relax = [&L](int32 X, int32 Y, int32 NX, int32 NY)
		{
			if (L.In(NX, NY)) L.Clear[L.Idx(X, Y)] = (uint8)FMath::Min<int32>(L.Clear[L.Idx(X, Y)], L.Clear[L.Idx(NX, NY)] + 1);
		};
		for (int32 i = 0; i < Num; ++i)
		{
			if (L.Flags[i] & Land_Building) L.Clear[i] = 0;
		}
		for (int32 Y = 0; Y < L.G; ++Y)
		{
			for (int32 X = 0; X < L.G; ++X) { Relax(X, Y, X - 1, Y); Relax(X, Y, X - 1, Y - 1); Relax(X, Y, X, Y - 1); Relax(X, Y, X + 1, Y - 1); }
		}
		for (int32 Y = L.G - 1; Y >= 0; --Y)
		{
			for (int32 X = L.G - 1; X >= 0; --X) { Relax(X, Y, X + 1, Y); Relax(X, Y, X + 1, Y + 1); Relax(X, Y, X, Y + 1); Relax(X, Y, X - 1, Y + 1); }
		}

		// Le sol, seulement la ou un champ serait possible. Chaque carre ne depend que de lui-meme : en parallele.
		const float MinHeight = (float)(In.SeaLevelVox + VoxPerM);
		constexpr uint8 NotSoil = 1;   // ecarte parce que le sol n'est pas de la terre
		TArray<uint8> Why;
		Why.SetNumZeroed(Num);
		ParallelFor(L.G, [&](int32 Y)
		{
			for (int32 X = 0; X < L.G; ++X)
			{
				const int32 i = L.Idx(X, Y);
				if (L.Clear[i] < MinClearCells || L.Clear[i] > MaxClearCells || L.Flags[i] != 0) continue;
				const FIntPoint W = L.CenterWorld(X, Y);
				uint8 Surface = 0;
				const float H = Generator.ComputeHeightAndSurface((float)W.X, (float)W.Y, Surface);
				if (H <= MinHeight) continue;
				Why[i] = NotSoil;
				if (Surface != 0) continue;
				// De la terre sous l'herbe, a 30 cm ? (Et pas une grotte : elle rendrait 0.)
				if (Generator.MaterialIdAt(Generator.ComputeColumnGeology((float)W.X, (float)W.Y), H, W.X, W.Y, FMath::FloorToInt(H) - 3, 0) != In.Materials.Earth) continue;
				Why[i] = 0;
				L.Height[i] = H;
				L.Good[i] = 1;
			}
		});
		const int32 K = L.G + 1;
		L.BadSum.SetNumZeroed(K * K);
		L.SlopeSum.SetNumZeroed(K * K);
		int32 GoodCells = 0, SteepCells = 0, NotSoilCells = 0;
		for (int32 Y = 0; Y < L.G; ++Y)
		{
			for (int32 X = 0; X < L.G; ++X)
			{
				const int32 i = L.Idx(X, Y);
				float Slope = 0.f;
				if (L.Good[i])
				{
					if (X + 1 < L.G && L.Good[i + 1]) Slope = FMath::Max(Slope, FMath::Abs(L.Height[i + 1] - L.Height[i]) / L.Cell);
					if (Y + 1 < L.G && L.Good[i + L.G]) Slope = FMath::Max(Slope, FMath::Abs(L.Height[i + L.G] - L.Height[i]) / L.Cell);
				}
				const bool bBad = !L.Good[i] || Slope > MaxCellSlope;
				GoodCells += bBad ? 0 : 1;
				SteepCells += bBad && L.Good[i] ? 1 : 0;
				NotSoilCells += Why[i];
				const int32 At = (Y + 1) * K + X + 1;
				L.BadSum[At] = (bBad ? 1 : 0) + L.BadSum[At - 1] + L.BadSum[At - K] - L.BadSum[At - K - 1];
				L.SlopeSum[At] = FMath::RoundToInt(Slope * 1000.f) + L.SlopeSum[At - 1] + L.SlopeSum[At - K] - L.SlopeSum[At - K - 1];
			}
		}

		// ---- 2) a 4) Les conseils ----
		const int32 FieldsBefore = Plan.Fields.Num();
		const double ReachCells = (bUrban ? UrbanReachM : RuralReachM) / FieldCellM;
		int32 Served = 0, Strips = 0, NoLand = 0, NoAccess = 0;   // conseils sans terre a proposer, terres sans chemin
		for (int32 Turn = 0; Turn < Voters.Num() && Plan.Fields.Num() - FieldsBefore < MaxFieldsPerSite; ++Turn)
		{
			// Le groupe : le premier foyer sans champ, et ceux qui l'entourent.
			const int32 Caller = Voters.IndexOfByPredicate([](const FVoter& V) { return !V.bServed && !V.bHopeless; });
			if (Caller == INDEX_NONE) break;
			TArray<int32> Group;
			FVector2D Mid = FVector2D::ZeroVector;
			for (int32 v = 0; v < Voters.Num(); ++v)
			{
				if (Voters[v].bServed || Voters[v].bHopeless) continue;
				if (bUrban && FVector2D::Distance(Voters[v].At, Voters[Caller].At) * FieldCellM > UrbanGroupM) continue;
				Group.Add(v);
				Mid += Voters[v].At;
			}
			Mid /= (double)Group.Num();
			const int32 Need = FMath::Max(3, FMath::CeilToInt(Group.Num() * 1.2));   // un peu de reserve : le village grandira

			TArray<FChoice> Choices;
			FindChoices(L, Mid, ReachCells, Need, Plan.Fields, FieldsBefore, Choices);

			// Le vote, jusqu'a une terre ou l'on peut aller.
			int32 Winner = INDEX_NONE, Votes = 0, Rounds = 0, StreetZ = 0;
			bool bAtEnd = false;
			TArray<FIntPoint> PathPlan;
			while ((Winner = HoldCouncil(Choices, Voters, Group, Votes, Rounds)) != INDEX_NONE)
			{
				if (FindAccess(L, *S, Choices[Winner], PathPlan, StreetZ, bAtEnd)) break;
				Choices[Winner].bOut = true;
				++NoAccess;
			}
			if (Winner == INDEX_NONE)
			{
				NoLand += Choices.Num() == 0 ? 1 : 0;
				// Aucune terre. Au village, l'affaire est close ; en ville, les voisins se reuniront sans lui.
				if (!bUrban) break;
				Voters[Caller].bHopeless = true;
				continue;
			}

			const FChoice& C = Choices[Winner];
			FSettlementField F;
			F.SiteId = Site.Id;
			F.Seed = Hash3(Site.Seed, (uint32)(Plan.Fields.Num() - FieldsBefore), 0xF1E7Du);
			F.Frame = L.Frame;
			F.VoxPerM = VoxPerM;
			F.MinVox = L.Origin + FIntPoint(C.X * L.Cell, C.Y * L.Cell);
			F.bStripsAlongX = C.bAlongX;
			F.Strips = C.Strips;
			F.Banks = C.Banks;
			F.Frame.BoundsOf(F.MinVox, F.SizeVox(), F.WorldMin, F.WorldMax);
			F.StreetZ = StreetZ;
			F.bGateAtEnd = bAtEnd;
			F.MinZ = F.MaxZ = StreetZ;
			F.PathMin = FIntPoint(MAX_int32, MAX_int32);
			F.PathMax = FIntPoint(MIN_int32, MIN_int32);
			for (const FIntPoint& P : PathPlan)
			{
				const FIntPoint W = F.Frame.PlanToWorld(P.X, P.Y);
				F.Path.Add(W);
				F.PathMin = FIntPoint(FMath::Min(F.PathMin.X, W.X), FMath::Min(F.PathMin.Y, W.Y));
				F.PathMax = FIntPoint(FMath::Max(F.PathMax.X, W.X), FMath::Max(F.PathMax.Y, W.Y));
			}
			const FIntPoint PathEdge(2 * VoxPerM, 2 * VoxPerM);
			F.PathMin -= PathEdge;
			F.PathMax += PathEdge;
			for (int32 k = 0; k + 1 < F.Path.Num(); ++k)
			{
				const FVector2D A(F.Path[k].X, F.Path[k].Y), B(F.Path[k + 1].X, F.Path[k + 1].Y);
				const int32 N = FMath::Max(1, FMath::CeilToInt(FVector2D::Distance(A, B) / (L.Cell / 2)));
				for (int32 s = 0; s <= N; ++s)
				{
					const FVector2D W = FMath::Lerp(A, B, (double)s / N);
					const int32 Z = FMath::RoundToInt(Generator.ComputeHeight((float)W.X, (float)W.Y));
					F.MinZ = FMath::Min(F.MinZ, Z);
					F.MaxZ = FMath::Max(F.MaxZ, Z);
					const FIntPoint At = L.CellOfWorld(FMath::FloorToInt(W.X), FMath::FloorToInt(W.Y));
					if (L.In(At.X, At.Y) && L.Taken[L.Idx(At.X, At.Y)] == 0) L.Taken[L.Idx(At.X, At.Y)] = 2;
				}
			}
			F.ClearM = MAX_int32;
			for (int32 y = C.Y; y < C.Y + C.H; ++y)
			{
				for (int32 x = C.X; x < C.X + C.W; ++x)
				{
					const int32 i = L.Idx(x, y);
					L.Taken[i] = 1;
					F.MinZ = FMath::Min(F.MinZ, FMath::FloorToInt(L.Height[i]));
					F.MaxZ = FMath::Max(F.MaxZ, FMath::CeilToInt(L.Height[i]));
					F.ClearM = FMath::Min(F.ClearM, (L.Clear[i] - 1) * FieldCellM);
				}
			}
			F.Voters = Group.Num();
			F.VotesFor = Votes;
			F.Rounds = Rounds;
			F.Choices = Choices.Num();
			F.SlopePct = C.Slope * 100.f;
			Strips += F.NumStrips();

			// Les foyers les plus proches y prennent un lopin ; les autres (la terre est parfois trop petite pour tous)
			// tiendront un nouveau conseil.
			Group.Sort([&](int32 A, int32 B)
			{
				const double DA = FVector2D::DistSquared(Voters[A].At, C.Mid), DB = FVector2D::DistSquared(Voters[B].At, C.Mid);
				return DA != DB ? DA < DB : A < B;
			});
			for (int32 g = 0; g < FMath::Min(Group.Num(), F.NumStrips()); ++g)
			{
				Voters[Group[g]].bServed = true;
				++Served;
			}
			Plan.Fields.Add(MoveTemp(F));
		}
		AllVoters += Voters.Num();
		AllServed += Served;
		AllStrips += Strips;
		UE_LOG(LogTemp, Log, TEXT("SETTLEMENT | site #%d champs : %d, soit %d lopins pour %d foyers paysans (%d servis) | terres cultivables alentour : %.1f ha (trop en pente %.1f, sans terre %.1f) | %d conseils sans terre, %d terres sans chemin"),
			Site.Id, Plan.Fields.Num() - FieldsBefore, Strips, Voters.Num(), Served, GoodCells * FieldCellM * FieldCellM / 10000.0, SteepCells * FieldCellM * FieldCellM / 10000.0,
			NotSoilCells * FieldCellM * FieldCellM / 10000.0, NoLand, NoAccess);
	}
	UE_LOG(LogTemp, Log, TEXT("SETTLEMENT | champs : %d, %d lopins (%.1f ha), %d foyers sur %d servis, somme %08x, %.1f ms"),
		Plan.Fields.Num(), AllStrips, AllStrips * FSettlementField::StripWidthM * FSettlementField::StripLengthM / 10000.0, AllServed, AllVoters,
		Plan.ComputeFieldsChecksum(), (FPlatformTime::Seconds() - T0) * 1000.0);
}

void FSettlementPlan::FillFieldSurfaces(int32 OX, int32 OY, int32 Step, int32 N, uint8* Surfaces) const
{
	const int32 EndX = OX + (N - 1) * Step, EndY = OY + (N - 1) * Step;
	for (const FSettlementField& F : Fields)
	{
		if (EndX >= F.WorldMin.X && OX <= F.WorldMax.X && EndY >= F.WorldMin.Y && OY <= F.WorldMax.Y)
		{
			const bool bNear = Step <= 4;   // bords irreguliers de pres seulement : de loin, des points au hasard
			const FIntPoint Size = F.SizeVox();
			const int32 StripW = FSettlementField::StripWidthM * F.VoxPerM, StripL = FSettlementField::StripLengthM * F.VoxPerM, Head = FSettlementField::HeadlandM * F.VoxPerM;
			const int32 X0 = FMath::Max(0, FieldCeilDiv(F.WorldMin.X - OX, Step)), X1 = FMath::Min(N - 1, FloorDivInt(F.WorldMax.X - OX, Step));
			const int32 Y0 = FMath::Max(0, FieldCeilDiv(F.WorldMin.Y - OY, Step)), Y1 = FMath::Min(N - 1, FloorDivInt(F.WorldMax.Y - OY, Step));
			for (int32 y = Y0; y <= Y1; ++y)
			{
				for (int32 x = X0; x <= X1; ++x)
				{
					const FIntPoint P = F.Frame.WorldToPlan(OX + x * Step, OY + y * Step) - F.MinVox;
					if (P.X < 0 || P.Y < 0 || P.X >= Size.X || P.Y >= Size.Y) continue;
					const int32 U = F.bStripsAlongX ? P.Y : P.X, V = F.bStripsAlongX ? P.X : P.Y;
					if (V >= StripL && V < StripL + Head)
					{
						// Le passage : une trace de pas au milieu de l'herbe.
						const int32 Jag = (int32)(Hash3((uint32)(U / 5), V > StripL + Head / 2 ? 1u : 0u, F.Seed) % 4u);
						if (FMath::Abs(V - (StripL + Head / 2)) <= F.VoxPerM * 7 / 10 + Jag) Surfaces[x + y * N] = Materials.Earth;
						continue;
					}
					if (bNear)
					{
						// Entre deux lopins, une bande d'herbe : personne ne laboure chez le voisin.
						const int32 A = U % StripW, Along = V < StripL ? V : V - StripL - Head;
						const int32 EdgeA = FMath::Min(A, StripW - 1 - A), EdgeL = FMath::Min(Along, StripL - 1 - Along);
						const uint32 Strip = (uint32)(U / StripW) * 2u + (V < StripL ? 0u : 1u);
						if (EdgeA < F.VoxPerM * 3 / 10 + (int32)(Hash3((uint32)(Along / 4), Strip * 2u + (A > StripW / 2 ? 1u : 0u), F.Seed) % 3u)) continue;
						if (EdgeL < F.VoxPerM * 3 / 10 + (int32)(Hash3((uint32)(A / 4), Strip * 2u + (Along > StripL / 2 ? 1u : 0u), F.Seed ^ 0x55u) % 4u)) continue;
					}
					Surfaces[x + y * N] = Materials.Earth;
				}
			}
		}
		if (Step <= 8 && EndX >= F.PathMin.X && OX <= F.PathMax.X && EndY >= F.PathMin.Y && OY <= F.PathMax.Y)
		{
			const int32 X0 = FMath::Max(0, FieldCeilDiv(F.PathMin.X - OX, Step)), X1 = FMath::Min(N - 1, FloorDivInt(F.PathMax.X - OX, Step));
			const int32 Y0 = FMath::Max(0, FieldCeilDiv(F.PathMin.Y - OY, Step)), Y1 = FMath::Min(N - 1, FloorDivInt(F.PathMax.Y - OY, Step));
			const double Half = 0.7 * F.VoxPerM;
			for (int32 y = Y0; y <= Y1; ++y)
			{
				for (int32 x = X0; x <= X1; ++x)
				{
					const int32 GX = OX + x * Step, GY = OY + y * Step;
					const FVector2D P((double)GX, (double)GY);
					double D2 = TNumericLimits<double>::Max();
					for (int32 k = 0; k + 1 < F.Path.Num(); ++k)
					{
						const FVector2D A(F.Path[k].X, F.Path[k].Y), B(F.Path[k + 1].X, F.Path[k + 1].Y);
						const FVector2D AB = B - A;
						const double T = FMath::Clamp(((P - A) | AB) / FMath::Max(AB.SizeSquared(), 1.0), 0.0, 1.0);
						D2 = FMath::Min(D2, (P - (A + AB * T)).SizeSquared());
					}
					const double R = Half + (double)(Hash3((uint32)FloorDivInt(GX, 5), (uint32)FloorDivInt(GY, 5), F.Seed) % 4u);
					if (D2 <= R * R) Surfaces[x + y * N] = Materials.Earth;
				}
			}
		}
	}
}

uint32 FSettlementPlan::ComputeFieldsChecksum() const
{
	uint32 H = 0xF1E1D5u;
	for (const FSettlementField& F : Fields)
	{
		H = Hash3(H ^ (uint32)F.SiteId, (uint32)F.MinVox.X ^ ((uint32)F.MinVox.Y << 1),
			(uint32)F.Strips ^ ((uint32)F.Banks << 8) ^ (F.bStripsAlongX ? 1u << 16 : 0u) ^ (F.bGateAtEnd ? 1u << 17 : 0u));
		for (const FIntPoint& P : F.Path) H = Hash3(H, (uint32)P.X, (uint32)P.Y);
	}
	return H;
}
