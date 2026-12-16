#include "Settlement/FSettlementGenerator.h"

#include "VoxelMath.h"
#include "Algo/Reverse.h"
#include "HAL/PlatformTime.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "IImageWrapper.h"
#include "IImageWrapperModule.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

using namespace SettlementHash;

namespace
{
	constexpr int32 DX4[4] = { -1, 1, 0, 0 };
	constexpr int32 DY4[4] = { 0, 0, -1, 1 };

	enum ECellKind : uint8
	{
		CK_Outside = 0, CK_Free, CK_Street, CK_Wall, CK_Plaza, CK_Occupied, CK_Blocked, CK_Yard,
		CK_Garden   // option D, phase 2 : arriere d'une parcelle (cour, jardin, annexe) : pris, mais non bati
	};

	float SiteRadiusM(ESettlementType T)
	{
		switch (T)
		{
		case ESettlementType::Hamlet:  return 40.f;
		case ESettlementType::Village: return 120.f;
		case ESettlementType::Town:    return 400.f;
		case ESettlementType::City:    return 1200.f;   // ~4,5 km2
		default:                       return 60.f;     // chateau isole
		}
	}

	// Grille locale d'un site : cellules de LotCellM (4 m).
	struct FSiteRaster
	{
		int32 G = 0;
		int32 CellVox = 40;
		int32 RC = 0;
		FIntPoint OriginVox = FIntPoint::ZeroValue;   // dans le repere PLAN du site (phase 5)
		SettlementRot::FPlanFrame Frame;                  // plan <-> monde : rotation de Site.Yaw autour de son centre
		TArray<uint8> Kind;
		TArray<int16> Ward;
		TArray<int32> Ground;
		TArray<uint8> Road;

		FORCEINLINE int32 Idx(int32 X, int32 Y) const { return Y * G + X; }
		FORCEINLINE bool In(int32 X, int32 Y) const { return X >= 0 && X < G && Y >= 0 && Y < G; }
		FORCEINLINE FIntPoint CellMin(int32 X, int32 Y) const { return FIntPoint(OriginVox.X + X * CellVox, OriginVox.Y + Y * CellVox); }
		FORCEINLINE FIntPoint VoxToCell(int32 VX, int32 VY) const
		{
			return FIntPoint(FloorDivInt(VX - OriginVox.X, CellVox), FloorDivInt(VY - OriginVox.Y, CellVox));
		}
		// Phase 5 : un point du MONDE (route, riviere) -> cellule de la grille tournee.
		FORCEINLINE FIntPoint WorldToCell(int32 VX, int32 VY) const
		{
			const FIntPoint P = Frame.WorldToPlan(VX, VY);
			return VoxToCell(P.X, P.Y);
		}
		// Centre de la cellule, en voxels MONDE (sol, journal).
		FORCEINLINE FIntPoint CellCenterWorld(int32 X, int32 Y) const
		{
			return Frame.PlanToWorld(OriginVox.X + X * CellVox + CellVox / 2, OriginVox.Y + Y * CellVox + CellVox / 2);
		}
	};

	// =====================================================================
	//  Ilots (option D, phase 1) : rues interieures des quartiers
	// =====================================================================

	TAutoConsoleVariable<int32> CVarSettlementDumpSite(
		TEXT("Settlement.DumpSite"),
		-1,
		TEXT("Id du site dont le plan en cellules est ecrit en PNG (Saved/Settlement/) a sa generation. -1 : aucun, -2 : tous.\n")
		TEXT("Les villes sont generees au demarrage : passe-le en ligne de commande (-ExecCmds=\"Settlement.DumpSite 0\")."),
		ECVF_Default);

	TAutoConsoleVariable<int32> CVarSettlementInnerStreets(
		TEXT("Settlement.InnerStreets"),
		1,
		TEXT("1 : rues taillees dans les quartiers (ilots de BlockMaxDepthM / BlockMaxLengthM). 0 : ancien plan, rues = frontieres\n")
		TEXT("des quartiers seulement (comparaison avant/apres). Lu a la generation : en ligne de commande, -ExecCmds=\"Settlement.InnerStreets 0\"."),
		ECVF_Default);

	TAutoConsoleVariable<int32> CVarSettlementForceForm(
		TEXT("Settlement.ForceForm"),
		-1,
		TEXT("Debug (option D, phase 4) : impose une forme a tous les villages, bourgs et cites. -1 : choix normal ; 0 organique,\n")
		TEXT("1 bastide, 2 circulade, 3 village-rue, 5 port (sans mer : organique). 4 castelnau / 6 chateau seul : chateaux seulement.\n")
		TEXT("Lu a l'etape A, au demarrage : -dpcvars=Settlement.ForceForm=1. Meme valeur sur toutes les machines, sinon desynchro."),
		ECVF_Default);

	TAutoConsoleVariable<int32> CVarSettlementRotate(
		TEXT("Settlement.Rotate"),
		1,
		TEXT("Option D, phase 5 : 1 (defaut) chaque site oriente son plan sur sa route principale, et les maisons de bord de\n")
		TEXT("route suivent la route ; 0 tout reste aligne sur les axes du monde (plan de la phase 4, meme somme). Lu a la\n")
		TEXT("generation : -dpcvars=Settlement.Rotate=0. Meme valeur sur toutes les machines, sinon desynchro."),
		ECVF_Default);

	TAutoConsoleVariable<int32> CVarSettlementCapital(
		TEXT("Settlement.Capital"),
		-1,
		TEXT("Option D, phase 6 : plan de la capitale. -1 (defaut) : celui des parametres (SettlementParams.CapitalMode) ;\n")
		TEXT("0 : procedural, comme les autres villes ; 1 : carte texte Content/Settlement/Capitals/<carte>.txt.\n")
		TEXT("Lu a la generation : -dpcvars=Settlement.Capital=1. Meme valeur (et meme fichier) sur toutes les machines."),
		ECVF_Default);

	TAutoConsoleVariable<FString> CVarSettlementCapitalMap(
		TEXT("Settlement.CapitalMap"),
		TEXT(""),
		TEXT("Option D, phase 6 : nom de la carte de la capitale (sans .txt). Vide : SettlementParams.CapitalMap.\n")
		TEXT("Lu a la generation : -dpcvars=Settlement.CapitalMap=Aurelle."),
		ECVF_Default);

	TAutoConsoleVariable<int32> CVarSettlementCapitalSite(
		TEXT("Settlement.CapitalSite"),
		-2,
		TEXT("Option D, phase 6 : Id du site qui recoit la carte. -2 (defaut) : SettlementParams.CapitalSiteId ; -1 : la premiere\n")
		TEXT("cite, sinon le premier bourg. Village, bourg ou cite seulement. Lu a la generation : -dpcvars=Settlement.CapitalSite=3."),
		ECVF_Default);

	const TCHAR* FormName(ETownForm F)
	{
		switch (F)
		{
		case ETownForm::Bastide:       return TEXT("bastide");
		case ETownForm::Circulade:     return TEXT("circulade");
		case ETownForm::StreetVillage: return TEXT("village-rue");
		case ETownForm::Castelnau:     return TEXT("castelnau");
		case ETownForm::Port:          return TEXT("port");
		case ETownForm::CastleOnly:    return TEXT("chateau seul");
		case ETownForm::Capital:       return TEXT("capitale (carte)");
		default:                       return TEXT("organique");
		}
	}

	// Option D, phase 6 : ce que la carte de la capitale a construit (journal).
	struct FCapitalStats
	{
		int32 WallCells = 0;     // cellules d'enceinte (murs, tours, portes)
		int32 Gates = 0;
		int32 RoadGates = 0;     // dont portes ouvertes par une route du monde
		int32 Towers = 0;
		int32 InsideCells = 0;   // cellules enfermees par l'enceinte (0 : pas d'enceinte, ou elle ne ferme rien)
		int32 Churches = 0;
		int32 Halls = 0;
		int32 Castles = 0;
		int32 NotRect = 0;       // monuments dessines en L ou en croix : construits sur leur rectangle englobant
		int32 TooSmall = 0;      // monuments trop petits : leurs cellules redeviennent un ilot
	};

	struct FBlockStats
	{
		int32 Cuts = 0;           // rues taillees
		int32 StreetCells = 0;    // cellules devenues rue
		int32 Fallbacks = 0;      // coupes sans rue a aucun bout : remplacees par un raccord vers la rue la plus proche
		int32 Blocks = 0;         // ilots finaux desservis, dans la zone taillee (coeur + faubourgs)
		int32 Fields = 0;         // ilots hors zone taillee (champs) : exclus des deux mesures suivantes
		int32 Enclosed = 0;       // ilots sans aucune rue autour (restent en jardins)
		int32 LargestBlock = 0;   // cellules du plus grand ilot final
		int32 MaxDepth = 0;       // cellules : plus grande distance a une rue, sur les ilots finaux
	};

	FORCEINLINE bool IsAccessCell(uint8 K) { return K == CK_Street || K == CK_Plaza; }

	// =====================================================================
	//  Reseau de rues d'un seul tenant (option D, phase 3)
	// =====================================================================

	struct FNetStats
	{
		int32 Pieces = 0;      // morceaux du reseau avant raccord
		int32 Linked = 0;      // raccords tailles
		int32 LinkCells = 0;   // cellules devenues rue pour ces raccords
		int32 Isolated = 0;    // morceaux restes a part (pente, riviere, ou plus loin que MaxLinkCells)
		int32 MainCells = 0;   // cellules du reseau principal
		TArray<FIntPoint> IsolatedAt;   // une cellule de chaque groupe reste a part (les 5 plus grands), pour le journal
		TArray<int32> IsolatedCells;    // et sa taille en cellules
	};

	// Cellule ou l'on marche : rue, place, ou porte de l'enceinte (cellule de rempart traversee par une route :
	// le corps de garde y laisse un passage pave).
	FORCEINLINE bool IsWalkCell(const FSiteRaster& R, int32 i)
	{
		return IsAccessCell(R.Kind[i]) || (R.Kind[i] == CK_Wall && R.Road[i] != 0);
	}

	/** Relie chaque morceau du reseau de rues au reste. Sans cela, une place entouree de maisons ou une ruelle de
	 *  champ coupee par une pente formait un ilot de rues inaccessible : un PNJ ne pouvait ni en sortir ni y venir.
	 *  1re passe : chaque morceau (ordre d'indice) cherche en largeur, a travers les cellules libres, la rue la plus
	 *  proche d'un AUTRE groupe, MaxLinkCells au plus, et y taille un raccord ; les groupes fusionnent (union-find).
	 *  2e passe : les groupes encore separes du plus grand cherchent ce dernier, meme limite. */
	void LinkStreetNetwork(FSiteRaster& R, int32 MaxLinkCells, TArray<uint8>& InnerStreet, FNetStats& Stats)
	{
		const int32 Num = R.G * R.G;
		TArray<int32> Comp;
		Comp.Init(INDEX_NONE, Num);
		TArray<TArray<int32>> Members;
		for (int32 i = 0; i < Num; ++i)
		{
			if (Comp[i] != INDEX_NONE || !IsWalkCell(R, i)) continue;
			const int32 Id = Members.Num();
			TArray<int32>& M = Members.AddDefaulted_GetRef();
			Comp[i] = Id;
			M.Add(i);
			for (int32 k = 0; k < M.Num(); ++k)   // M sert de file : largeur d'abord
			{
				const int32 X = M[k] % R.G, Y = M[k] / R.G;
				for (int32 d = 0; d < 4; ++d)
				{
					const int32 NX = X + DX4[d], NY = Y + DY4[d];
					if (!R.In(NX, NY)) continue;
					const int32 n = R.Idx(NX, NY);
					if (Comp[n] == INDEX_NONE && IsWalkCell(R, n)) { Comp[n] = Id; M.Add(n); }
				}
			}
		}
		Stats.Pieces = Members.Num();
		if (Members.Num() <= 1) return;

		TArray<int32> Parent;   // union-find sur les morceaux
		Parent.SetNumUninitialized(Members.Num());
		for (int32 c = 0; c < Parent.Num(); ++c) Parent[c] = c;
		auto Find = [&Parent](int32 c)
		{
			while (Parent[c] != c) { Parent[c] = Parent[Parent[c]]; c = Parent[c]; }
			return c;
		};
		int32 Main = 0;
		for (int32 c = 1; c < Members.Num(); ++c)
		{
			if (Members[c].Num() > Members[Main].Num()) Main = c;
		}

		// Recherche bornee depuis un morceau ; Mark/Stamp evitent de remettre les tableaux a zero a chaque fois.
		TArray<int32> Mark, From, Dist;
		Mark.Init(0, Num);
		From.SetNumUninitialized(Num);
		Dist.SetNumUninitialized(Num);
		int32 Stamp = 0;
		// Sources : les cellules de rue d'ou part la recherche (un morceau, ou tout un groupe en 2e passe).
		auto TryLink = [&](int32 c, const TArray<int32>& Sources, bool bToMainOnly) -> bool
		{
			const int32 Own = Find(c);
			++Stamp;
			TArray<int32> Queue = Sources;
			for (const int32 i : Queue) { Mark[i] = Stamp; From[i] = INDEX_NONE; Dist[i] = 0; }
			for (int32 q = 0; q < Queue.Num(); ++q)
			{
				const int32 Cur = Queue[q];
				const int32 X = Cur % R.G, Y = Cur / R.G;
				for (int32 d = 0; d < 4; ++d)
				{
					const int32 NX = X + DX4[d], NY = Y + DY4[d];
					if (!R.In(NX, NY)) continue;
					const int32 n = R.Idx(NX, NY);
					if (Mark[n] == Stamp) continue;
					if (Comp[n] != INDEX_NONE)
					{
						const int32 Other = Find(Comp[n]);
						if (Other == Own || (bToMainOnly && Other != Find(Main))) continue;
						// Trouve : on taille le raccord en remontant de Cur jusqu'au morceau de depart.
						for (int32 k = Cur; k != INDEX_NONE && R.Kind[k] == CK_Free; k = From[k])
						{
							R.Kind[k] = CK_Street;
							InnerStreet[k] = 1;
							Comp[k] = c;
							++Stats.LinkCells;
						}
						Parent[Own] = Other;
						++Stats.Linked;
						return true;
					}
					if (R.Kind[n] != CK_Free || Dist[Cur] >= MaxLinkCells) continue;
					Mark[n] = Stamp;
					From[n] = Cur;
					Dist[n] = Dist[Cur] + 1;
					Queue.Add(n);
				}
			}
			return false;
		};
		for (int32 c = 0; c < Members.Num(); ++c)
		{
			if (c != Main) TryLink(c, Members[c], false);
		}
		// 2e passe : la 1re a pu souder des morceaux entre eux sans atteindre le principal (deux moities de ville qui ne
		// se touchaient que par des coins). Chaque groupe encore a part cherche le principal depuis TOUTES ses cellules,
		// jusqu'a ce que plus rien ne change.
		for (bool bProgress = true; bProgress; )
		{
			bProgress = false;
			TMap<int32, TArray<int32>> GroupSources;   // racine -> cellules du groupe (ordre d'indice des morceaux)
			TArray<int32> GroupOrder;
			for (int32 c = 0; c < Members.Num(); ++c)
			{
				const int32 Root = Find(c);
				if (Root == Find(Main)) continue;
				if (!GroupSources.Contains(Root)) GroupOrder.Add(Root);
				GroupSources.FindOrAdd(Root).Append(Members[c]);
			}
			for (const int32 Root : GroupOrder)
			{
				if (Find(Root) == Find(Main)) continue;   // relie entre-temps par un autre groupe
				bProgress |= TryLink(Root, GroupSources[Root], true);
			}
		}
		// Morceaux restes a part : un par groupe distinct du principal. Taille d'un groupe = somme de ses morceaux.
		TMap<int32, int32> GroupCells;
		for (int32 c = 0; c < Members.Num(); ++c)
		{
			GroupCells.FindOrAdd(Find(c)) += Members[c].Num();
		}
		Stats.MainCells = GroupCells.FindRef(Find(Main));
		TArray<TPair<int32, int32>> Apart;   // (taille, racine)
		for (const TPair<int32, int32>& G : GroupCells)
		{
			if (G.Key != Find(Main)) Apart.Add(TPair<int32, int32>(G.Value, G.Key));
		}
		Apart.Sort([](const TPair<int32, int32>& A, const TPair<int32, int32>& B) { return A.Key != B.Key ? A.Key > B.Key : A.Value < B.Value; });
		Stats.Isolated = Apart.Num();
		for (int32 k = 0; k < FMath::Min(Apart.Num(), 5); ++k)
		{
			const int32 Cell = Members[Apart[k].Value][0];
			Stats.IsolatedAt.Add(FIntPoint(Cell % R.G, Cell / R.G));
			Stats.IsolatedCells.Add(Apart[k].Key);
		}
	}

	/** Composante 4-connexe de cellules libres contenant Start, triee par indice. Mark[c] = Stamp pour chacune. */
	void FloodFreeCells(const FSiteRaster& R, int32 Start, TArray<int32>& Mark, int32 Stamp, TArray<int32>& Out)
	{
		Out.Reset();
		TArray<int32> Stack;
		Stack.Add(Start);
		Mark[Start] = Stamp;
		while (Stack.Num() > 0)
		{
			const int32 c = Stack.Pop(EAllowShrinking::No);
			Out.Add(c);
			const int32 X = c % R.G, Y = c / R.G;
			for (int32 d = 0; d < 4; ++d)
			{
				const int32 NX = X + DX4[d], NY = Y + DY4[d];
				if (!R.In(NX, NY)) continue;
				const int32 n = R.Idx(NX, NY);
				if (R.Kind[n] == CK_Free && Mark[n] != Stamp)
				{
					Mark[n] = Stamp;
					Stack.Add(n);
				}
			}
		}
		Out.Sort();   // ordre fixe : le resultat ne depend pas de l'ordre de la pile
	}

	/**
	 * Taille des rues dans les ilots trop profonds ou trop longs (cellules CK_Free -> CK_Street, InnerStreet = 1).
	 * Les limites (en cellules) sont MaxDepth et MaxLen multipliees par ScaleAt(X, Y), evalue au centre de la boite
	 * englobante de l'ilot : ilots serres au coeur, larges en peripherie.
	 * Un ilot = composante 4-connexe de cellules libres, bordee de rues, place, murs, pentes ou bord du site.
	 *   - trop profond (une cellule a plus de MaxDepth cellules d'une rue) : rue PARALLELE au grand cote, passant par
	 *     la cellule la plus eloignee -> l'ilot s'amincit ;
	 *   - trop long (grand cote > MaxLen) : rue EN TRAVERS, au milieu du grand cote.
	 * La coupe est la ligne droite de cellules libres qui passe par le point choisi. Si aucun de ses deux bouts ne
	 * touche une rue ou la place (ilot borde de murs ou de pentes), on trace a la place le plus court chemin vers la
	 * rue la plus proche : jamais de rue isolee. Puis les morceaux repartent dans la liste. Tout est en ordre d'indice :
	 * le meme plan sur toutes les machines.
	 */
	void CarveInnerStreets(FSiteRaster& R, float MaxDepth, float MaxLen, TFunctionRef<float(int32, int32)> ScaleAt,
		TArray<uint8>& InnerStreet, FBlockStats& Stats)
	{
		const int32 Num = R.G * R.G;
		TArray<int32> Mark;
		Mark.Init(0, Num);
		TArray<int32> Dist;
		Dist.Init(MAX_int32, Num);
		TArray<int32> Parent;
		Parent.Init(INDEX_NONE, Num);
		int32 Stamp = 0;
		constexpr int32 MaxCuts = 20000;   // garde-fou (une cite en demande quelques centaines)

		// Ilots de depart, dans l'ordre des indices. Liste de travail en file : on ajoute a la fin.
		TArray<TArray<int32>> Work;
		for (int32 i = 0; i < Num; ++i)
		{
			if (R.Kind[i] == CK_Free && Mark[i] == 0)
			{
				TArray<int32> Comp;
				FloodFreeCells(R, i, Mark, ++Stamp, Comp);
				Work.Add(MoveTemp(Comp));
			}
		}

		TArray<int32> Queue;
		TArray<int32> Cut;
		for (int32 k = 0; k < Work.Num(); ++k)
		{
			const TArray<int32> Cells = MoveTemp(Work[k]);   // copie locale : Work peut grandir plus bas

			// Distance a la rue (BFS 4-voisins) depuis les cellules qui touchent une rue ou la place ; boite englobante.
			Queue.Reset();
			int32 MinX = MAX_int32, MinY = MAX_int32, MaxX = MIN_int32, MaxY = MIN_int32;
			for (const int32 c : Cells)
			{
				Dist[c] = MAX_int32;
				Parent[c] = INDEX_NONE;
			}
			for (const int32 c : Cells)
			{
				const int32 X = c % R.G, Y = c / R.G;
				MinX = FMath::Min(MinX, X); MaxX = FMath::Max(MaxX, X);
				MinY = FMath::Min(MinY, Y); MaxY = FMath::Max(MaxY, Y);
				for (int32 d = 0; d < 4; ++d)
				{
					const int32 NX = X + DX4[d], NY = Y + DY4[d];
					if (R.In(NX, NY) && IsAccessCell(R.Kind[R.Idx(NX, NY)]))
					{
						Dist[c] = 1;
						Queue.Add(c);
						break;
					}
				}
			}
			if (Queue.Num() == 0)
			{
				++Stats.Enclosed;   // rien autour : jardins, vergers (aucune maison ne pourrait y avoir de porte)
				continue;
			}
			for (int32 Head = 0; Head < Queue.Num(); ++Head)
			{
				const int32 c = Queue[Head];
				const int32 X = c % R.G, Y = c / R.G;
				for (int32 d = 0; d < 4; ++d)
				{
					const int32 NX = X + DX4[d], NY = Y + DY4[d];
					if (!R.In(NX, NY)) continue;
					const int32 n = R.Idx(NX, NY);
					if (R.Kind[n] == CK_Free && Dist[n] == MAX_int32)
					{
						Dist[n] = Dist[c] + 1;
						Parent[n] = c;
						Queue.Add(n);
					}
				}
			}
			int32 Far = Cells[0];
			for (const int32 c : Cells)
			{
				if (Dist[c] != MAX_int32 && (Dist[Far] == MAX_int32 || Dist[c] > Dist[Far])) Far = c;   // egalite : plus petit indice
			}
			const int32 W = MaxX - MinX + 1, H = MaxY - MinY + 1;
			const bool bLongAlongX = W >= H;
			const float Scale = ScaleAt((MinX + MaxX) / 2, (MinY + MaxY) / 2);
			if (Scale > 1.0e5f)
			{
				++Stats.Fields;   // hors du coeur et des faubourgs : champ, jamais coupe
				continue;
			}
			const bool bDeep = Dist[Far] > FMath::Max(FMath::RoundToInt(MaxDepth * Scale), 2);
			const bool bLong = FMath::Max(W, H) > FMath::Max(FMath::RoundToInt(MaxLen * Scale), 4);
			if ((!bDeep && !bLong) || Stats.Cuts >= MaxCuts)
			{
				++Stats.Blocks;
				Stats.LargestBlock = FMath::Max(Stats.LargestBlock, Cells.Num());
				Stats.MaxDepth = FMath::Max(Stats.MaxDepth, Dist[Far]);
				continue;
			}

			// Point et direction de la coupe.
			int32 Center = Far;
			bool bAlongX = bLongAlongX;   // profondeur : rue le long du grand cote
			if (!bDeep)
			{
				// Longueur : en travers, sur la cellule de la colonne (ou ligne) du milieu la plus proche du centre.
				bAlongX = !bLongAlongX;
				const int32 Mid = bLongAlongX ? MinX + W / 2 : MinY + H / 2;
				const int32 OtherMid = bLongAlongX ? MinY + H / 2 : MinX + W / 2;
				int32 BestOff = MAX_int32;
				for (const int32 c : Cells)
				{
					const int32 X = c % R.G, Y = c / R.G;
					if ((bLongAlongX ? X : Y) != Mid) continue;
					const int32 Off = FMath::Abs((bLongAlongX ? Y : X) - OtherMid);
					if (Off < BestOff) { BestOff = Off; Center = c; }
				}
				// Ilot en croissant dont le milieu tombe hors de lui : on garde la cellule la plus eloignee.
			}

			// La ligne droite de cellules libres qui passe par Center, et ce qu'il y a a ses deux bouts.
			Cut.Reset();
			Cut.Add(Center);
			bool bEndsOnStreet = false;
			const int32 SX = bAlongX ? 1 : 0, SY = bAlongX ? 0 : 1;
			for (int32 Sign = -1; Sign <= 1; Sign += 2)
			{
				int32 X = Center % R.G, Y = Center / R.G;
				for (;;)
				{
					X += Sign * SX;
					Y += Sign * SY;
					if (!R.In(X, Y)) break;
					const int32 n = R.Idx(X, Y);
					if (R.Kind[n] != CK_Free)
					{
						bEndsOnStreet |= IsAccessCell(R.Kind[n]);
						break;
					}
					Cut.Add(n);
				}
			}
			if (!bEndsOnStreet)
			{
				// Raccord : remonte le BFS de Center jusqu'a une cellule qui touche une rue.
				Cut.Reset();
				for (int32 c = Center; c != INDEX_NONE; c = Parent[c]) Cut.Add(c);
				++Stats.Fallbacks;
			}
			for (const int32 c : Cut)
			{
				R.Kind[c] = CK_Street;
				InnerStreet[c] = 1;
			}
			++Stats.Cuts;
			Stats.StreetCells += Cut.Num();

			// Les morceaux restants repartent dans la liste.
			const int32 FirstStamp = Stamp + 1;
			for (const int32 c : Cells)
			{
				if (R.Kind[c] == CK_Free && Mark[c] < FirstStamp)
				{
					TArray<int32> Sub;
					FloodFreeCells(R, c, Mark, ++Stamp, Sub);
					Work.Add(MoveTemp(Sub));
				}
			}
		}
	}

	/** Plan en cellules d'un site, 2 pixels par cellule (Saved/Settlement/Site_<id>.png). Outil de debug.
	 *  Avec les rues du plan (phase D3) : rue pavee gris clair, terre battue brune, chemin des champs beige ; sinon, rues
	 *  taillees (D1) en orange. Grandes routes en gris fonce dans les deux cas. */
	void DumpSiteRasterPng(const FSiteRaster& R, const TArray<uint8>& InnerStreet, int32 SiteId, const FSettlementStreetGrid* Streets = nullptr)
	{
		IImageWrapperModule* Module = IsInGameThread()
			? FModuleManager::LoadModulePtr<IImageWrapperModule>(FName(TEXT("ImageWrapper")))
			: FModuleManager::GetModulePtr<IImageWrapperModule>(FName(TEXT("ImageWrapper")));
		if (!Module)
		{
			UE_LOG(LogTemp, Warning, TEXT("SETTLEMENT | plan du site #%d non ecrit : module ImageWrapper absent"), SiteId);
			return;
		}
		constexpr int32 Scale = 2;
		const int32 S = R.G * Scale;
		TArray<FColor> Pixels;
		Pixels.SetNumUninitialized(S * S);
		for (int32 Y = 0; Y < R.G; ++Y)
		{
			for (int32 X = 0; X < R.G; ++X)
			{
				const int32 i = R.Idx(X, Y);
				FColor C;
				switch (R.Kind[i])
				{
				case CK_Free:     C = FColor(120, 175, 95); break;    // jardin, champ, lot vide
				case CK_Street:
					if (R.Road[i])        C = FColor(90, 90, 90);
					else if (Streets)     C = (Streets->Cells[i] & StreetCell::Paved) ? FColor(170, 170, 170)
					                        : ((Streets->Cells[i] & StreetCell::Lane) ? FColor(205, 175, 120) : FColor(165, 115, 65));
					else                  C = InnerStreet[i] ? FColor(235, 150, 40) : FColor(160, 160, 160);
					break;
				case CK_Wall:     C = FColor(130, 20, 20); break;
				case CK_Plaza:    C = (Streets && !(Streets->Cells[i] & StreetCell::Paved)) ? FColor(200, 170, 80) : FColor(240, 220, 90); break;
				case CK_Occupied: C = FColor(120, 70, 45); break;     // parcelle batie
				case CK_Garden:   C = FColor(60, 120, 50); break;     // cour, jardin, verger d'une parcelle
				case CK_Blocked:  C = FColor(70, 100, 180); break;    // mer ou pente trop forte
				case CK_Yard:     C = FColor(150, 90, 170); break;    // cour du chateau
				default:          C = FColor(25, 25, 25); break;      // hors du site
				}
				// Pixel (X, Y) = cellule (X, Y) : X du monde vers la droite, Y du monde vers le bas de l'image.
				for (int32 Dy = 0; Dy < Scale; ++Dy)
					for (int32 Dx = 0; Dx < Scale; ++Dx)
						Pixels[(Y * Scale + Dy) * S + X * Scale + Dx] = C;
			}
		}
		TSharedPtr<IImageWrapper> Wrapper = Module->CreateImageWrapper(EImageFormat::PNG);
		if (!Wrapper.IsValid() || !Wrapper->SetRaw(Pixels.GetData(), (int64)Pixels.Num() * (int64)sizeof(FColor), S, S, ERGBFormat::BGRA, 8))
		{
			return;
		}
		const FString Path = FPaths::ProjectSavedDir() / TEXT("Settlement") / FString::Printf(TEXT("Site_%d.png"), SiteId);
		IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), /*Tree*/ true);
		const TArray64<uint8> Png = Wrapper->GetCompressed();
		if (FFileHelper::SaveArrayToFile(Png, *Path))
		{
			UE_LOG(LogTemp, Display, TEXT("SETTLEMENT | plan du site #%d ecrit : %s (%d x %d cellules de %d vox)"), SiteId, *Path, R.G, R.G, R.CellVox);
		}
	}

	// Emprise donnee dans le repere plan du site (grille de BuildSite) : on lui attache la rotation du site.
	FBuildingDesc InSiteFrame(FBuildingDesc D, const FSettlementSite& Site)
	{
		D.Yaw = Site.Yaw;
		D.PivotXY = Site.Yaw != 0 ? Site.CenterVox : FIntPoint::ZeroValue;   // sans rotation : comme avant (somme inchangee)
		return D;
	}

	// N'est appele que par BuildSite : D est toujours dans le repere plan du site.
	int32 AddBuildingDesc(FSettlementPlan& Plan, const FSettlementSite& Site, FBuildingDesc D)
	{
		D = InSiteFrame(D, Site);
		D.Id = 0;   // le plan attribue l'Id
		D.SettlementId = Site.Id;
		D.Seed = Hash3(Site.Seed, (uint32)Plan.NextBuildingId, 0xB1Du);
		return Plan.AddBuilding(D);
	}
}

// =====================================================================
//  Etape A
// =====================================================================

bool FSettlementGenerator::GenerateSitesAndRoads(const FSettlementGenInput& In, FSettlementPlan& OutPlan)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Settlement_SitesAndRoads);
	const double T0 = FPlatformTime::Seconds();

	OutPlan = FSettlementPlan();
	OutPlan.Materials = In.Materials;
	OutPlan.IdentityParams = In.Params.Identity;

	Generator.SetConfig(In.Config);
	if (!Generator.IsReady() || In.VoxelSizeCm <= 0)
	{
		UE_LOG(LogTemp, Error, TEXT("SETTLEMENT --> generateur non pret ou VoxelSize invalide"));
		return false;
	}

	FindSites(In, OutPlan);
	BuildRoads(In, OutPlan);
	AssignForms(In, OutPlan);

	UE_LOG(LogTemp, Log, TEXT("SETTLEMENT | etape A : %d sites, %d routes, %.1f ms"),
		OutPlan.Sites.Num(), OutPlan.Roads.Num(), (FPlatformTime::Seconds() - T0) * 1000.0);
	return true;
}

// ---------- Phase 1 : sites ----------

void FSettlementGenerator::FindSites(const FSettlementGenInput& In, FSettlementPlan& Plan)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Settlement_FindSites);
	const FSettlementParams& P = In.Params;
	const double VoxPerM = 100.0 / (double)In.VoxelSizeCm;

	const int32 CellVox = FMath::Max(FMath::RoundToInt(P.SiteCellM * VoxPerM), 1);
	const int32 Half = FMath::Max(FMath::CeilToInt(P.RegionHalfSizeM / FMath::Max(P.SiteCellM, 1.f)), 8);
	const int32 G = 2 * Half + 1;
	const FIntPoint CenterVox(FMath::RoundToInt(P.RegionCenterM.X * VoxPerM), FMath::RoundToInt(P.RegionCenterM.Y * VoxPerM));
	const FIntPoint OriginVox = CenterVox - FIntPoint(Half * CellVox, Half * CellVox);

	auto Idx = [G](int32 X, int32 Y) { return Y * G + X; };
	auto CellPos = [&](int32 X, int32 Y) { return FIntPoint(OriginVox.X + X * CellVox, OriginVox.Y + Y * CellVox); };

	// Altitudes de la grille grossiere.
	TArray<float> H;
	H.SetNumUninitialized(G * G);
	for (int32 Y = 0; Y < G; ++Y)
	{
		for (int32 X = 0; X < G; ++X)
		{
			const FIntPoint C = CellPos(X, Y);
			H[Idx(X, Y)] = HeightAt(C.X, C.Y);
		}
	}
	const float LandMin = (float)(In.SeaLevelVox + 2);

	// Distance a l'eau (mer + rivieres) : BFS multi-sources, en cellules.
	TArray<int32> Dist;
	Dist.Init(MAX_int32, G * G);
	TArray<int32> Queue;
	Queue.Reserve(G * G);
	auto PushSource = [&](int32 X, int32 Y)
	{
		if (X < 0 || Y < 0 || X >= G || Y >= G) return;
		const int32 i = Idx(X, Y);
		if (Dist[i] != 0)
		{
			Dist[i] = 0;
			Queue.Add(i);
		}
	};
	for (int32 Y = 0; Y < G; ++Y)
	{
		for (int32 X = 0; X < G; ++X)
		{
			if (H[Idx(X, Y)] <= LandMin) PushSource(X, Y);
		}
	}
	for (const TArray<FVector2D>& River : In.RiversXYVox)
	{
		for (int32 k = 0; k + 1 < River.Num(); ++k)
		{
			const FVector2D A = River[k];
			const FVector2D B = River[k + 1];
			const int32 Samples = FMath::Max(1, FMath::CeilToInt(FVector2D::Distance(A, B) / (CellVox * 0.5)));
			for (int32 s = 0; s <= Samples; ++s)
			{
				const FVector2D Pt = A + (B - A) * ((double)s / Samples);
				PushSource(FloorDivInt(FMath::RoundToInt(Pt.X) - OriginVox.X + CellVox / 2, CellVox),
					FloorDivInt(FMath::RoundToInt(Pt.Y) - OriginVox.Y + CellVox / 2, CellVox));
			}
		}
	}
	for (int32 Head = 0; Head < Queue.Num(); ++Head)
	{
		const int32 c = Queue[Head];
		const int32 cx = c % G, cy = c / G;
		for (int32 d = 0; d < 4; ++d)
		{
			const int32 nx = cx + DX4[d], ny = cy + DY4[d];
			if (nx < 0 || ny < 0 || nx >= G || ny >= G) continue;
			const int32 n = Idx(nx, ny);
			if (Dist[n] > Dist[c] + 1)
			{
				Dist[n] = Dist[c] + 1;
				Queue.Add(n);
			}
		}
	}

	// Planeite, defense (proeminence), eau.
	TArray<float> Flat, Def, Wat, Slope;
	Flat.SetNumUninitialized(G * G);
	Def.SetNumUninitialized(G * G);
	Wat.SetNumUninitialized(G * G);
	Slope.SetNumUninitialized(G * G);
	const float WaterRangeCells = FMath::Max(P.WaterRangeM / FMath::Max(P.SiteCellM, 1.f), 1.f);
	static const int32 RX[8] = { 3, -3, 0, 0, 2, 2, -2, -2 };
	static const int32 RY[8] = { 0, 0, 3, -3, 2, -2, 2, -2 };

	for (int32 Y = 0; Y < G; ++Y)
	{
		for (int32 X = 0; X < G; ++X)
		{
			const int32 i = Idx(X, Y);
			const int32 xm = FMath::Max(X - 1, 0), xp = FMath::Min(X + 1, G - 1);
			const int32 ym = FMath::Max(Y - 1, 0), yp = FMath::Min(Y + 1, G - 1);
			const float Dhx = (H[Idx(xp, Y)] - H[Idx(xm, Y)]) / (float)((xp - xm) * CellVox);
			const float Dhy = (H[Idx(X, yp)] - H[Idx(X, ym)]) / (float)((yp - ym) * CellVox);
			const float Sl = FMath::Sqrt(Dhx * Dhx + Dhy * Dhy);
			Slope[i] = Sl;
			Flat[i] = FMath::Clamp(1.f - Sl / FMath::Max(P.MaxSiteSlope, 0.001f), 0.f, 1.f);

			float Sum = 0.f;
			for (int32 k = 0; k < 8; ++k)
			{
				Sum += H[Idx(FMath::Clamp(X + RX[k], 0, G - 1), FMath::Clamp(Y + RY[k], 0, G - 1))];
			}
			const float ProminenceM = (H[i] - Sum / 8.f) / (float)VoxPerM;
			Def[i] = FMath::Clamp(ProminenceM / FMath::Max(P.DefenseProminenceM, 1.f), 0.f, 1.f);
			Wat[i] = (Dist[i] == MAX_int32) ? 0.f : FMath::Clamp(1.f - (float)Dist[i] / WaterRangeCells, 0.f, 1.f);
		}
	}

	auto Noise = [&](int32 i, uint32 Salt) { return ToFloat01(Hash3((uint32)P.Seed, (uint32)i, Salt)); };
	const int32 GapVox = FMath::RoundToInt(200.0 * VoxPerM);

	// Selection gloutonne : meilleur score d'abord, espacement minimal, ordre totalement deterministe.
	auto Select = [&](ESettlementType Type, int32 MaxCount, float SpacingM, TFunctionRef<float(int32)> ScoreFn, float MinScore)
	{
		if (MaxCount <= 0) return;
		TArray<TPair<float, int32>> Cands;
		for (int32 Y = 3; Y < G - 3; ++Y)
		{
			for (int32 X = 3; X < G - 3; ++X)
			{
				const int32 i = Idx(X, Y);
				if (H[i] <= LandMin) continue;
				const float Sc = ScoreFn(i);
				if (Sc >= MinScore) Cands.Emplace(Sc, i);
			}
		}
		Cands.Sort([](const TPair<float, int32>& A, const TPair<float, int32>& B)
		{
			return A.Key != B.Key ? A.Key > B.Key : A.Value < B.Value;
		});

		const int32 RadiusVox = FMath::RoundToInt(SiteRadiusM(Type) * VoxPerM);
		const int64 SpacingVox = (int64)FMath::RoundToInt(SpacingM * VoxPerM);
		int32 Added = 0;

		for (const TPair<float, int32>& Cand : Cands)
		{
			if (Added >= MaxCount) break;
			const int32 X = Cand.Value % G, Y = Cand.Value / G;
			const uint32 HS = Hash3((uint32)P.Seed, (uint32)Cand.Value, (uint32)Type + 101u);
			const FIntPoint Base = CellPos(X, Y);
			const FIntPoint Pos(
				Base.X + FMath::RoundToInt((ToFloat01(HS) - 0.5f) * 0.5f * CellVox),
				Base.Y + FMath::RoundToInt((ToFloat01(Mix(HS)) - 0.5f) * 0.5f * CellVox));

			bool bOk = true;
			for (const FSettlementSite& O : Plan.Sites)
			{
				const int64 Dx = (int64)Pos.X - O.CenterVox.X;
				const int64 Dy = (int64)Pos.Y - O.CenterVox.Y;
				const int64 MinD = FMath::Max<int64>(SpacingVox, (int64)RadiusVox + O.RadiusVox + GapVox);
				if (Dx * Dx + Dy * Dy < MinD * MinD)
				{
					bOk = false;
					break;
				}
			}
			if (!bOk) continue;

			FSettlementSite S;
			S.Id = Plan.Sites.Num();
			S.Type = Type;
			S.CenterVox = Pos;
			S.RadiusVox = RadiusVox;
			S.GroundZ = FMath::RoundToInt(HeightAt(Pos.X, Pos.Y));
			S.Score = Cand.Key;
			S.Defense = Def[Cand.Value];
			S.Water = Wat[Cand.Value];
			S.Flat = Flat[Cand.Value];
			S.Seed = Hash3((uint32)P.Seed, (uint32)S.Id, 0x5173u);
			const float Roll = ToFloat01(S.Seed);
			S.bFortified = (Type == ESettlementType::City) || (Type == ESettlementType::Town && (S.Defense >= 0.25f || Roll < 0.5f));
			S.bHasCastle = (Type == ESettlementType::Castle)
				|| (Type == ESettlementType::City && (S.Defense >= 0.15f || Roll < 0.5f))
				|| (Type == ESettlementType::Town && S.bFortified && S.Defense >= 0.4f);   // place forte
			Plan.Sites.Add(S);
			++Added;
		}
	};

	// Les plus exigeants d'abord : ils prennent les meilleurs endroits.
	Select(ESettlementType::City, P.MaxCities, P.CitySpacingM,
		[&](int32 i) { return 0.45f * Flat[i] + 0.45f * Wat[i] + 0.10f * Noise(i, 1u); }, 0.6f);
	Select(ESettlementType::Town, P.MaxTowns, P.TownSpacingM,
		[&](int32 i) { return 0.40f * Flat[i] + 0.40f * Wat[i] + 0.20f * Noise(i, 2u); }, 0.5f);
	Select(ESettlementType::Castle, P.MaxCastles, P.CastleSpacingM,
		[&](int32 i) { return 0.75f * Def[i] + 0.25f * (Slope[i] < 0.35f ? 1.f : 0.f); }, 0.35f);
	Select(ESettlementType::Village, P.MaxVillages, P.VillageSpacingM,
		[&](int32 i) { return 0.50f * Flat[i] + 0.35f * Wat[i] + 0.15f * Noise(i, 3u); }, 0.4f);
	Select(ESettlementType::Hamlet, P.MaxHamlets, P.HamletSpacingM,
		[&](int32 i) { return 0.60f * Flat[i] + 0.20f * Wat[i] + 0.20f * Noise(i, 4u); }, 0.35f);
}

// ---------- Option D, phase 4 : formes ----------

int32 FSettlementGenerator::ResolveCapital(const FSettlementGenInput& In, const FSettlementPlan& Plan)
{
	const FSettlementParams& P = In.Params;
	Capital.Reset();

	// Mode : la cvar (si elle est posee) l'emporte sur les parametres de l'acteur.
	const int32 ModeCVar = CVarSettlementCapital.GetValueOnAnyThread();
	const bool bTextMap = (ModeCVar >= 0) ? (ModeCVar == 1) : (P.CapitalMode == ESettlementCapitalMode::TextMap);
	if (!bTextMap)
	{
		return INDEX_NONE;   // capitale procedurale : rien a journaliser, le plan reste celui de la phase 5
	}

	const FString MapCVar = CVarSettlementCapitalMap.GetValueOnAnyThread();
	const FString MapName = MapCVar.IsEmpty() ? P.CapitalMap : MapCVar;
	FString Error;
	TSharedPtr<const FCapitalMap, ESPMode::ThreadSafe> Map = FCapitalMap::Load(MapName, Error);
	if (!Map.IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("SETTLEMENT | capitale : carte « %s » refusee (%s) -> capitale procedurale"), *MapName, *Error);
		return INDEX_NONE;
	}
	// La carte compte en cellules du generateur : une autre taille de cellule l'etirerait sans le dire.
	if (FMath::Abs(Map->CellM - P.LotCellM) > 0.01f)
	{
		UE_LOG(LogTemp, Warning, TEXT("SETTLEMENT | capitale : carte « %s » dessinee en cellules de %.2f m, le generateur en utilise %.2f (LotCellM) -> capitale procedurale"),
			*MapName, Map->CellM, P.LotCellM);
		return INDEX_NONE;
	}

	// Site : la cvar, sinon le parametre ; -1 = la premiere cite, a defaut le premier bourg (ordre du plan : le meme
	// partout).
	const int32 SiteCVar = CVarSettlementCapitalSite.GetValueOnAnyThread();
	const int32 Wanted = (SiteCVar >= -1) ? SiteCVar : P.CapitalSiteId;
	const FSettlementSite* Chosen = nullptr;
	if (Wanted >= 0)
	{
		for (const FSettlementSite& S : Plan.Sites)
		{
			if (S.Id == Wanted) { Chosen = &S; break; }
		}
	}
	else
	{
		for (const ESettlementType T : { ESettlementType::City, ESettlementType::Town })
		{
			for (const FSettlementSite& S : Plan.Sites)
			{
				if (S.Type == T) { Chosen = &S; break; }
			}
			if (Chosen) break;
		}
	}
	if (!Chosen)
	{
		UE_LOG(LogTemp, Warning, TEXT("SETTLEMENT | capitale : aucun site %s -> carte « %s » inutilisee"),
			Wanted >= 0 ? *FString::Printf(TEXT("d'Id %d"), Wanted) : TEXT("cite ou bourg"), *MapName);
		return INDEX_NONE;
	}
	// Un chateau ou un hameau n'a ni rues ni parcelles : la carte n'y aurait pas de sens.
	if (Chosen->Type == ESettlementType::Castle || Chosen->Type == ESettlementType::Hamlet)
	{
		UE_LOG(LogTemp, Warning, TEXT("SETTLEMENT | capitale : le site #%d est un %s (village, bourg ou cite attendu) -> carte « %s » inutilisee"),
			Chosen->Id, *UEnum::GetValueAsString(Chosen->Type), *MapName);
		return INDEX_NONE;
	}

	Capital = Map;
	UE_LOG(LogTemp, Log, TEXT("SETTLEMENT | capitale : carte « %s » (%s, %d x %d cellules, empreinte %08x%s) sur le site #%d (%s)"),
		*MapName, *Map->Name, Map->W, Map->H, Map->Crc,
		Map->UnknownChars > 0 ? *FString::Printf(TEXT(", %d caracteres inconnus lus comme '+'"), Map->UnknownChars) : TEXT(""),
		Chosen->Id, *UEnum::GetValueAsString(Chosen->Type));
	return Chosen->Id;
}

void FSettlementGenerator::AssignForms(const FSettlementGenInput& In, FSettlementPlan& Plan)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Settlement_AssignForms);
	const FSettlementParams& P = In.Params;
	const double VoxPerM = 100.0 / (double)In.VoxelSizeCm;
	const int32 Forced = CVarSettlementForceForm.GetValueOnAnyThread();
	const bool bRotate = CVarSettlementRotate.GetValueOnAnyThread() != 0;
	int32 Rotated = 0;
	int32 Count[(int32)ETownForm::Capital + 1] = {};
	const int32 CapitalId = ResolveCapital(In, Plan);   // INDEX_NONE : pas de carte (capitale procedurale)
	float MaxSea = 0.f;      // journal : le site le plus maritime, pour regler PortMinSeaFrac
	int32 MaxSeaSite = -1;

	for (FSettlementSite& S : Plan.Sites)
	{
		// Part de mer : 1 + 4 anneaux x 16 directions dans le disque du site, comparees au niveau de la mer.
		int32 Sea = 0, Samples = 0;
		for (int32 Ring = 0; Ring <= 4; ++Ring)
		{
			const int32 Dirs = (Ring == 0) ? 1 : 16;
			for (int32 k = 0; k < Dirs; ++k)
			{
				const float A = 2.f * PI * k / Dirs;
				const float Rv = S.RadiusVox * Ring / 4.f;
				const float H = HeightAt(S.CenterVox.X + FMath::RoundToInt(Rv * FMath::Cos(A)), S.CenterVox.Y + FMath::RoundToInt(Rv * FMath::Sin(A)));
				Sea += (H <= (float)In.SeaLevelVox) ? 1 : 0;
				++Samples;
			}
		}
		S.SeaFrac = (float)Sea / Samples;
		if (S.SeaFrac > MaxSea) { MaxSea = S.SeaFrac; MaxSeaSite = S.Id; }
		const bool bSea = S.SeaFrac >= P.PortMinSeaFrac;

		int32 NumRoads = 0;
		for (const FRoadPath& Rd : Plan.Roads)
		{
			NumRoads += (Rd.SiteA == S.Id || Rd.SiteB == S.Id) ? 1 : 0;
		}
		// Deux tirages independants de la graine du site : le choix ne bouge pas si un reglage d'un AUTRE type change.
		const float Roll = ToFloat01(Hash3(S.Seed, 0xF0Au, 1u));
		const float Roll2 = ToFloat01(Hash3(S.Seed, 0xF0Au, 2u));

		ETownForm F = ETownForm::Organic;
		switch (S.Type)
		{
		case ESettlementType::Castle:
			F = (Roll < P.CastelnauChance) ? ETownForm::Castelnau : ETownForm::CastleOnly;
			break;
		case ESettlementType::City:
			F = bSea ? ETownForm::Port : ETownForm::Organic;   // une cite a grandi : jamais un plan d'un seul jet
			break;
		case ESettlementType::Town:
			if (bSea)                                                          F = ETownForm::Port;
			else if (S.Flat >= P.BastideMinFlat && Roll < P.BastideChance)    F = ETownForm::Bastide;
			else if (Roll2 < 0.5f * P.CirculadeChance)                         F = ETownForm::Circulade;   // rare en bourg
			break;
		case ESettlementType::Village:
			if (bSea)                                                                    F = ETownForm::Port;
			else if (S.Defense >= P.CirculadeMinDefense || Roll < P.CirculadeChance)     F = ETownForm::Circulade;
			else if (NumRoads >= 1 && Roll2 < P.StreetVillageChance)                     F = ETownForm::StreetVillage;
			break;
		default:
			break;   // hameau : quelques fermes, pas de plan
		}

		// Forcage de debug : seulement ce qui a un sens pour ce type de site.
		if (Forced >= 0 && Forced <= (int32)ETownForm::CastleOnly)
		{
			const ETownForm FF = (ETownForm)Forced;
			const bool bCastleForm = (FF == ETownForm::Castelnau || FF == ETownForm::CastleOnly);
			if (S.Type == ESettlementType::Castle && bCastleForm) F = FF;
			else if (S.Type != ESettlementType::Castle && S.Type != ESettlementType::Hamlet && !bCastleForm)
			{
				F = (FF == ETownForm::Port && S.SeaFrac <= 0.f) ? ETownForm::Organic : FF;
			}
		}

		// Capitale dessinee (phase D6) : la carte remplace la forme tiree au sort. Le rayon couvre toute la carte (sinon
		// les cellules hors du disque n'auraient ni sol ni plan) : la grille de BuildSite en depend.
		if (S.Id == CapitalId)
		{
			F = ETownForm::Capital;
			const int32 CellVox = FMath::Max(FMath::RoundToInt(P.LotCellM * VoxPerM), 4);   // meme calcul que BuildSite
			int64 MaxD2 = 0;
			for (int32 Row = 0; Row < Capital->H; ++Row)
				for (int32 Col = 0; Col < Capital->W; ++Col)
					if (Capital->At(Col, Row) != CapitalCell::None)
						MaxD2 = FMath::Max(MaxD2, (int64)FMath::Square(Col - Capital->Anchor.X) + FMath::Square(Row - Capital->Anchor.Y));
			const int32 NeedR = FMath::CeilToInt((FMath::Sqrt((double)MaxD2) + 2.0) * CellVox);
			if (NeedR > S.RadiusVox)
			{
				UE_LOG(LogTemp, Log, TEXT("SETTLEMENT | capitale : rayon du site #%d porte de %.0f a %.0f m pour couvrir la carte"),
					S.Id, S.RadiusVox / VoxPerM, NeedR / VoxPerM);
				S.RadiusVox = NeedR;
			}
		}

		// Castelnau : 60 m de rayon ne laissent place qu'au chateau. On lui donne celui d'un village si aucun autre
		// site n'est trop pres (meme regle d'espacement qu'a la selection : rayons + 200 m).
		if (F == ETownForm::Castelnau)
		{
			const int32 NewR = FMath::RoundToInt(SiteRadiusM(ESettlementType::Village) * VoxPerM);
			const int64 Gap = (int64)FMath::RoundToInt(200.0 * VoxPerM);
			bool bRoom = true;
			for (const FSettlementSite& O : Plan.Sites)
			{
				if (O.Id == S.Id) continue;
				const int64 Dx = (int64)S.CenterVox.X - O.CenterVox.X, Dy = (int64)S.CenterVox.Y - O.CenterVox.Y;
				const int64 MinD = (int64)NewR + O.RadiusVox + Gap;
				if (Dx * Dx + Dy * Dy < MinD * MinD) { bRoom = false; break; }
			}
			if (bRoom) S.RadiusVox = FMath::Max(S.RadiusVox, NewR);
		}
		S.Form = F;
		++Count[(int32)F];

		// Phase 5 : orientation du plan = axe de la route principale du site. Moyenne d'angles DOUBLES (une route n'a
		// pas de sens : 10 et 190 degres sont le meme axe), ponderee par la longueur des troncons a moins de 1,5 rayon
		// du centre, grandes routes comptees double. Puis ramenee dans [-45, 45[ degres : une grille de rues est la
		// meme a chaque quart de tour. Sans route : un angle tire de la graine. Calcul en double, puis arrondi au pas
		// de 1/4096 de tour : meme valeur sur toutes les machines (meme binaire, memes entrees).
		S.Yaw = 0;
		if (bRotate)
		{
			double SumC = 0.0, SumS = 0.0;
			const double Reach = 1.5 * (double)S.RadiusVox;
			for (const FRoadPath& Rd : Plan.Roads)
			{
				if (Rd.SiteA != S.Id && Rd.SiteB != S.Id) continue;
				const double Wt = Rd.bMajor ? 2.0 : 1.0;
				for (int32 k = 0; k + 1 < Rd.PointsXY.Num(); ++k)
				{
					const FIntPoint A = Rd.PointsXY[k], B = Rd.PointsXY[k + 1];
					const double MX = 0.5 * (A.X + B.X) - S.CenterVox.X, MY = 0.5 * (A.Y + B.Y) - S.CenterVox.Y;
					if (MX * MX + MY * MY > Reach * Reach) continue;
					const double DX = (double)(B.X - A.X), DY = (double)(B.Y - A.Y);
					const double Len = FMath::Sqrt(DX * DX + DY * DY);
					if (Len < 1.0) continue;
					const double Phi2 = 2.0 * FMath::Atan2(DY, DX);
					SumC += Wt * Len * FMath::Cos(Phi2);
					SumS += Wt * Len * FMath::Sin(Phi2);
				}
			}
			const double Theta = (SumC * SumC + SumS * SumS > 1.0)
				? 0.5 * FMath::Atan2(SumS, SumC)
				: (ToFloat01(Hash3(S.Seed, 0x7A3u, 0u)) - 0.5) * 0.5 * UE_DOUBLE_PI;
			int32 Q = SettlementRot::FromRadians(Theta) % (SettlementRot::Steps / 4);   // modulo un quart de tour
			if (Q >= SettlementRot::Steps / 8) Q -= SettlementRot::Steps / 4;            // -> [-45, 45[ degres
			// Capitale dont la carte fixe son angle (« angle = 30 ») : l'angle du dessin, tel quel (pas de modulo : une
			// carte n'est pas la meme a chaque quart de tour).
			if (S.Id == CapitalId && Capital->bFixedAngle)
			{
				Q = SettlementRot::FromRadians(FMath::DegreesToRadians(Capital->AngleDeg));
			}
			S.Yaw = (uint16)(((Q % SettlementRot::Steps) + SettlementRot::Steps) % SettlementRot::Steps);
			Rotated += (S.Yaw != 0) ? 1 : 0;
		}
	}
	UE_LOG(LogTemp, Log, TEXT("SETTLEMENT | formes : %d organiques, %d bastides, %d circulades, %d villages-rues, %d castelnaux, %d ports, %d chateaux seuls, %d capitale dessinee | mer : %.0f %% au plus (site #%d) | %d plans tournes%s"),
		Count[0], Count[1], Count[2], Count[3], Count[4], Count[5], Count[6], Count[7], MaxSea * 100.f, MaxSeaSite, Rotated,
		Forced >= 0 ? *FString::Printf(TEXT(" (Settlement.ForceForm = %d)"), Forced) : TEXT(""));
}

// ---------- Phase 2 : routes ----------

void FSettlementGenerator::BuildRoads(const FSettlementGenInput& In, FSettlementPlan& Plan)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Settlement_BuildRoads);
	const FSettlementParams& P = In.Params;
	const double VoxPerM = 100.0 / (double)In.VoxelSizeCm;
	const int32 N = Plan.Sites.Num();
	if (N < 2) return;

	struct FEdge { int64 D2; int32 A; int32 B; };
	auto EdgeLess = [](const FEdge& L, const FEdge& R)
	{
		if (L.D2 != R.D2) return L.D2 < R.D2;
		if (L.A != R.A) return L.A < R.A;
		return L.B < R.B;
	};
	const int64 MaxLen = (int64)FMath::RoundToInt(P.MaxRoadLengthM * VoxPerM);

	TArray<FEdge> Edges;
	for (int32 a = 0; a < N; ++a)
	{
		for (int32 b = a + 1; b < N; ++b)
		{
			const int64 Dx = (int64)Plan.Sites[a].CenterVox.X - Plan.Sites[b].CenterVox.X;
			const int64 Dy = (int64)Plan.Sites[a].CenterVox.Y - Plan.Sites[b].CenterVox.Y;
			const int64 D2 = Dx * Dx + Dy * Dy;
			if (D2 <= MaxLen * MaxLen) Edges.Add({ D2, a, b });
		}
	}
	Edges.Sort(EdgeLess);

	// Arbre couvrant minimal (Kruskal) : tout le monde est relie, au plus court.
	TArray<int32> Parent;
	Parent.SetNumUninitialized(N);
	for (int32 i = 0; i < N; ++i) Parent[i] = i;
	auto FindRoot = [&](int32 X)
	{
		while (Parent[X] != X) { Parent[X] = Parent[Parent[X]]; X = Parent[X]; }
		return X;
	};
	auto Key = [](int32 A, int32 B) { return ((uint64)(uint32)A << 32) | (uint32)B; };

	TSet<uint64> Chosen;
	TArray<FEdge> Selected;
	for (const FEdge& E : Edges)
	{
		const int32 RA = FindRoot(E.A), RB = FindRoot(E.B);
		if (RA == RB) continue;
		Parent[RA] = RB;
		Selected.Add(E);
		Chosen.Add(Key(E.A, E.B));
	}
	// Boucles : bourgs et villes relies a leurs 2 plus proches voisins.
	for (int32 i = 0; i < N; ++i)
	{
		const ESettlementType T = Plan.Sites[i].Type;
		if (T != ESettlementType::Town && T != ESettlementType::City) continue;
		int32 Taken = 0;
		for (const FEdge& E : Edges)
		{
			if (E.A != i && E.B != i) continue;
			if (!Chosen.Contains(Key(E.A, E.B)))
			{
				Selected.Add(E);
				Chosen.Add(Key(E.A, E.B));
			}
			if (++Taken >= 2) break;
		}
	}
	Selected.Sort(EdgeLess);

	for (const FEdge& E : Selected)
	{
		const FSettlementSite& SA = Plan.Sites[E.A];
		const FSettlementSite& SB = Plan.Sites[E.B];
		TArray<FIntPoint> Pts;
		if (!FindRoadPath(In, SA.CenterVox, SB.CenterVox, Pts))
		{
			UE_LOG(LogTemp, Warning, TEXT("SETTLEMENT | route %d -> %d introuvable"), E.A, E.B);
			continue;
		}

		FRoadPath Road;
		Road.SiteA = E.A;
		Road.SiteB = E.B;
		Road.bMajor = (SA.Type >= ESettlementType::Town && SA.Type != ESettlementType::Castle)
			|| (SB.Type >= ESettlementType::Town && SB.Type != ESettlementType::Castle);
		Road.HalfWidthVox = FMath::RoundToInt((Road.bMajor ? 3.0 : 1.5) * VoxPerM);
		Road.PointsXY = MoveTemp(Pts);

		// Altitude lissee (moyenne glissante sur 5 points) : pente douce pour la zone « chemin ».
		TArray<float> Raw;
		Raw.SetNumUninitialized(Road.PointsXY.Num());
		for (int32 k = 0; k < Road.PointsXY.Num(); ++k) Raw[k] = HeightAt(Road.PointsXY[k].X, Road.PointsXY[k].Y);
		Road.PointsZ.SetNumUninitialized(Raw.Num());
		for (int32 k = 0; k < Raw.Num(); ++k)
		{
			float Sum = 0.f; int32 Cnt = 0;
			for (int32 j = FMath::Max(0, k - 2); j <= FMath::Min(Raw.Num() - 1, k + 2); ++j) { Sum += Raw[j]; ++Cnt; }
			Road.PointsZ[k] = FMath::RoundToInt(Sum / Cnt);
		}
		Plan.Roads.Add(MoveTemp(Road));
	}
}

bool FSettlementGenerator::FindRoadPath(const FSettlementGenInput& In, const FIntPoint& FromVox, const FIntPoint& ToVox, TArray<FIntPoint>& Out)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Settlement_FindRoadPath);
	Out.Reset();
	const FSettlementParams& P = In.Params;
	const double VoxPerM = 100.0 / (double)In.VoxelSizeCm;
	const int32 CellVox = FMath::Max(FMath::RoundToInt(P.RoadCellM * VoxPerM), 1);
	const int32 Margin = FMath::RoundToInt(P.RoadSearchMarginM * VoxPerM);

	const FIntPoint MinV(FMath::Min(FromVox.X, ToVox.X) - Margin, FMath::Min(FromVox.Y, ToVox.Y) - Margin);
	const FIntPoint MaxV(FMath::Max(FromVox.X, ToVox.X) + Margin, FMath::Max(FromVox.Y, ToVox.Y) + Margin);
	const FIntPoint Org(FloorDivInt(MinV.X, CellVox) * CellVox, FloorDivInt(MinV.Y, CellVox) * CellVox);
	const int32 W = FloorDivInt(MaxV.X - Org.X, CellVox) + 1;
	const int32 Hc = FloorDivInt(MaxV.Y - Org.Y, CellVox) + 1;
	if ((int64)W * Hc > 4000000)
	{
		UE_LOG(LogTemp, Warning, TEXT("SETTLEMENT | A* : grille trop grande (%d x %d)"), W, Hc);
		return false;
	}
	const int32 Num = W * Hc;
	auto CellOf = [&](const FIntPoint& V) { return FIntPoint(FloorDivInt(V.X - Org.X, CellVox), FloorDivInt(V.Y - Org.Y, CellVox)); };
	const FIntPoint S = CellOf(FromVox), T = CellOf(ToVox);
	const int32 SI = S.Y * W + S.X, TI = T.Y * W + T.X;

	TArray<float> Hgt;
	Hgt.Init(-FLT_MAX, Num);
	auto GetH = [&](int32 X, int32 Y)
	{
		const int32 i = Y * W + X;
		if (Hgt[i] == -FLT_MAX) Hgt[i] = HeightAt(Org.X + X * CellVox + CellVox / 2, Org.Y + Y * CellVox + CellVox / 2);
		return Hgt[i];
	};

	TArray<float> GCost;   GCost.Init(FLT_MAX, Num);
	TArray<int32> Parent;  Parent.Init(INDEX_NONE, Num);
	TArray<uint8> Closed;  Closed.SetNumZeroed(Num);

	struct FNode { float F; int32 I; };
	auto Pred = [](const FNode& A, const FNode& B) { return A.F != B.F ? A.F < B.F : A.I < B.I; };
	auto Heur = [&](int32 X, int32 Y) { return FMath::Sqrt((float)FMath::Square(X - T.X) + (float)FMath::Square(Y - T.Y)); };

	TArray<FNode> Open;
	GCost[SI] = 0.f;
	Open.HeapPush({ Heur(S.X, S.Y), SI }, Pred);

	static const int32 NX8[8] = { 1, -1, 0, 0, 1, 1, -1, -1 };
	static const int32 NY8[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };
	const float Sea = (float)In.SeaLevelVox;
	int32 Expanded = 0;
	bool bFound = false;

	while (Open.Num() > 0)
	{
		FNode Cur;
		Open.HeapPop(Cur, Pred);
		if (Closed[Cur.I]) continue;
		Closed[Cur.I] = 1;
		if (Cur.I == TI) { bFound = true; break; }
		if (++Expanded > 1500000) break;

		const int32 CX = Cur.I % W, CY = Cur.I / W;
		const float CH = GetH(CX, CY);
		for (int32 k = 0; k < 8; ++k)
		{
			const int32 NX = CX + NX8[k], NY = CY + NY8[k];
			if (NX < 0 || NY < 0 || NX >= W || NY >= Hc) continue;
			const int32 NI = NY * W + NX;
			if (Closed[NI]) continue;
			const float NH = GetH(NX, NY);
			if (NH <= Sea && NI != TI) continue;   // pas de route dans la mer (les ponts viendront plus tard)

			const float Len = (k < 4) ? 1.f : 1.41421356f;
			const float Sl = FMath::Abs(NH - CH) / (Len * CellVox);
			float Cost = Len * (1.f + P.RoadSlopePenalty * Sl * Sl);   // >= Len : heuristique admissible
			if (Sl > P.MaxRoadSlope) Cost *= 10.f;
			const float NG = GCost[Cur.I] + Cost;
			if (NG < GCost[NI])
			{
				GCost[NI] = NG;
				Parent[NI] = Cur.I;
				Open.HeapPush({ NG + Heur(NX, NY), NI }, Pred);
			}
		}
	}
	if (!bFound) return false;

	TArray<int32> Cells;
	for (int32 c = TI; c != INDEX_NONE; c = Parent[c]) Cells.Add(c);
	Algo::Reverse(Cells);

	// Simplification : on garde les changements de direction et un point sur deux (40 m).
	FIntPoint PrevDir(MAX_int32, MAX_int32);
	for (int32 k = 0; k < Cells.Num(); ++k)
	{
		const int32 X = Cells[k] % W, Y = Cells[k] / W;
		bool bKeep = (k == 0) || (k == Cells.Num() - 1) || (k % 2 == 0);
		if (k > 0)
		{
			const FIntPoint Dir(X - Cells[k - 1] % W, Y - Cells[k - 1] / W);
			if (Dir != PrevDir) bKeep = true;
			PrevDir = Dir;
		}
		if (bKeep) Out.Add(FIntPoint(Org.X + X * CellVox + CellVox / 2, Org.Y + Y * CellVox + CellVox / 2));
	}
	if (Out.Num() < 2) return false;
	Out[0] = FromVox;
	Out.Last() = ToVox;
	return true;
}

// =====================================================================
//  Etape B : phases 3 (structure), 4 (parcelles), 5 (chateaux),
//  puis identite et interieurs (EndBatch)
// =====================================================================

bool FSettlementGenerator::GenerateLayouts(const FSettlementGenInput& In, FSettlementPlan& Plan)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Settlement_Layouts);
	const double T0 = FPlatformTime::Seconds();

	Generator.SetConfig(In.Config);
	if (!Generator.IsReady())
	{
		UE_LOG(LogTemp, Error, TEXT("SETTLEMENT --> generateur non pret (etape B)"));
		return false;
	}
	// Materiaux et parametres d'identite AVANT Reset/AddBuilding : les interieurs en dependent.
	Plan.Materials = In.Materials;
	Plan.IdentityParams = In.Params.Identity;
	Plan.Reset();        // ne touche ni Sites ni Roads (etape A)
	Plan.BeginBatch();   // pas d'identite ni de detail avant que tous les batiments existent
	BuildGrowthBlockers(In, Plan);

	for (const FSettlementSite& Site : Plan.Sites)
	{
		BuildSite(In, Site, Plan);
	}

	Plan.EndBatch();     // identite, details (en parallele), index

	// Ordre total et deterministe des lots : site, type, priorite, puis position et graine pour departager.
	Plan.GrowthLots.Sort([](const FGrowthLot& A, const FGrowthLot& B)
	{
		if (A.SiteId != B.SiteId) return A.SiteId < B.SiteId;
		if (A.Kind != B.Kind) return A.Kind < B.Kind;
		if (A.Priority != B.Priority) return A.Priority < B.Priority;
		if (A.Desc.MinXY.X != B.Desc.MinXY.X) return A.Desc.MinXY.X < B.Desc.MinXY.X;
		if (A.Desc.MinXY.Y != B.Desc.MinXY.Y) return A.Desc.MinXY.Y < B.Desc.MinXY.Y;
		return A.Desc.Seed < B.Desc.Seed;
	});
	GrowthBlocked.Reset();   // inutile apres la generation : on rend la memoire

	ChooseFields(In, Plan);   // apres les lots : un champ ne prend jamais la place d'une future maison

	UE_LOG(LogTemp, Log, TEXT("SETTLEMENT | etape B : %d batiments, %d lots de croissance, sommet %d vox, somme de controle %08x, %.1f ms"),
		Plan.Buildings.Num(), Plan.GrowthLots.Num(), Plan.MaxTopZ, Plan.ComputeChecksum(), (FPlatformTime::Seconds() - T0) * 1000.0);
	return true;
}

// =====================================================================
//  Lots de croissance (phases 6 et 7)
// =====================================================================

void FSettlementGenerator::BuildGrowthBlockers(const FSettlementGenInput& In, const FSettlementPlan& Plan)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Settlement_GrowthBlockers);
	GrowthBlocked.Reset();
	const double VoxPerM = 100.0 / (double)In.VoxelSizeCm;

	// On ne marque que pres des sites (jusqu'a la portee des faubourgs + marge) : le reste ne sert a rien.
	struct FReach { int64 X, Y, R2; };
	TArray<FReach> Reaches;
	for (const FSettlementSite& S : Plan.Sites)
	{
		const int64 R = (int64)FMath::RoundToInt(S.RadiusVox * FMath::Max(In.Params.Growth.FaubourgReach, 1.f)) + 400;
		Reaches.Add({ (int64)S.CenterVox.X, (int64)S.CenterVox.Y, R * R });
	}
	auto NearSite = [&](double X, double Y)
	{
		for (const FReach& Rc : Reaches)
		{
			const int64 Dx = (int64)X - Rc.X, Dy = (int64)Y - Rc.Y;
			if (Dx * Dx + Dy * Dy <= Rc.R2) return true;
		}
		return false;
	};
	auto Stamp = [&](double X, double Y, int32 RadVox)
	{
		const int32 CX0 = FloorDivInt(FMath::FloorToInt(X) - RadVox, GrowthBlockCellVox);
		const int32 CX1 = FloorDivInt(FMath::FloorToInt(X) + RadVox, GrowthBlockCellVox);
		const int32 CY0 = FloorDivInt(FMath::FloorToInt(Y) - RadVox, GrowthBlockCellVox);
		const int32 CY1 = FloorDivInt(FMath::FloorToInt(Y) + RadVox, GrowthBlockCellVox);
		for (int32 CY = CY0; CY <= CY1; ++CY)
			for (int32 CX = CX0; CX <= CX1; ++CX)
				GrowthBlocked.Add(FIntPoint(CX, CY));
	};
	// Echantillonne un segment tous les GrowthBlockCellVox : aucune cellule sautee.
	auto StampSegment = [&](double AX, double AY, double BX, double BY, int32 RadVox)
	{
		const double Len = FMath::Sqrt((BX - AX) * (BX - AX) + (BY - AY) * (BY - AY));
		const int32 Steps = FMath::Max(1, FMath::CeilToInt(Len / GrowthBlockCellVox));
		for (int32 s = 0; s <= Steps; ++s)
		{
			const double T = (double)s / Steps;
			const double X = AX + (BX - AX) * T, Y = AY + (BY - AY) * T;
			if (NearSite(X, Y)) Stamp(X, Y, RadVox);
		}
	};

	for (const FRoadPath& Road : Plan.Roads)
	{
		for (int32 k = 0; k + 1 < Road.PointsXY.Num(); ++k)
		{
			StampSegment(Road.PointsXY[k].X, Road.PointsXY[k].Y, Road.PointsXY[k + 1].X, Road.PointsXY[k + 1].Y, Road.HalfWidthVox + 2);   // la chaussee seule
		}
	}
	const int32 RiverRad = FMath::RoundToInt(5.0 * VoxPerM);   // pas de maison a moins de 5 m de l'axe d'une riviere
	for (const TArray<FVector2D>& River : In.RiversXYVox)
	{
		for (int32 k = 0; k + 1 < River.Num(); ++k)
		{
			StampSegment(River[k].X, River[k].Y, River[k + 1].X, River[k + 1].Y, RiverRad);
		}
	}
}

bool FSettlementGenerator::IsLotBlocked(const FBuildingDesc& D) const
{
	const SettlementRot::FPlanFrame F = BuildingFrame(D);
	if (F.bRot)
	{
		// Phase 5 : emprise tournee. Sa boite monde deborderait sur la route a cote ; on teste plutot des points de
		// l'emprise elle-meme, tous les demi-pas de la grille des blocages, bords compris : aucune cellule sautee.
		const int32 Pas = FMath::Max(GrowthBlockCellVox / 2, 1);
		for (int32 y = 0;; y += Pas)
		{
			const int32 LY = FMath::Min(y, D.SizeXY.Y - 1);
			for (int32 x = 0;; x += Pas)
			{
				const int32 LX = FMath::Min(x, D.SizeXY.X - 1);
				const FIntPoint W = F.PlanToWorld(D.MinXY.X + LX, D.MinXY.Y + LY);
				if (GrowthBlocked.Contains(FIntPoint(FloorDivInt(W.X, GrowthBlockCellVox), FloorDivInt(W.Y, GrowthBlockCellVox)))) return true;
				if (LX == D.SizeXY.X - 1) break;
			}
			if (LY == D.SizeXY.Y - 1) break;
		}
		return false;
	}
	const int32 CX0 = FloorDivInt(D.MinXY.X, GrowthBlockCellVox);
	const int32 CY0 = FloorDivInt(D.MinXY.Y, GrowthBlockCellVox);
	const int32 CX1 = FloorDivInt(D.MinXY.X + D.SizeXY.X - 1, GrowthBlockCellVox);
	const int32 CY1 = FloorDivInt(D.MinXY.Y + D.SizeXY.Y - 1, GrowthBlockCellVox);
	for (int32 CY = CY0; CY <= CY1; ++CY)
		for (int32 CX = CX0; CX <= CX1; ++CX)
			if (GrowthBlocked.Contains(FIntPoint(CX, CY))) return true;
	return false;
}

void FSettlementGenerator::AddGrowthLot(FSettlementPlan& Plan, const FSettlementSite& Site, FBuildingDesc D, uint8 Kind, int64 Priority) const
{
	if (IsLotBlocked(D))
	{
		return;
	}
	D.Id = 0;
	D.SettlementId = Site.Id;
	D.Seed = Hash3(Site.Seed, (uint32)Plan.GrowthLots.Num(), 0x6E0u);   // graine fixee des la generation : meme maison partout
	D.BuildStage = BuildStages::Done;
	D.IdentityFlags = 0;   // l'identite sera calculee a la construction (centralite, richesse du moment)

	FGrowthLot L;
	L.SiteId = Site.Id;
	L.Kind = Kind;
	L.Priority = Priority;
	L.Desc = D;
	Plan.GrowthLots.Add(L);
}

void FSettlementGenerator::AddRoadLots(const FSettlementGenInput& In, const FSettlementSite& Site, int32 MinDistVox, FSettlementPlan& Plan)
{
	const FSettlementGrowthParams& G = In.Params.Growth;
	const double VoxPerM = 100.0 / (double)In.VoxelSizeCm;
	const int32 Front = FMath::Max(FMath::RoundToInt(G.RoadLotFrontageM * VoxPerM), 40);
	const int32 Depth = FMath::Max(FMath::RoundToInt(G.RoadLotDepthM * VoxPerM), 40);
	const int32 Spacing = Front + FMath::Max(FMath::RoundToInt(G.RoadLotGapM * VoxPerM), 0);
	const double MaxDist = (double)Site.RadiusVox * FMath::Max(G.FaubourgReach, 1.f);
	const bool bUrban = IsUrbanSettlement(Site.Type);
	const int32 MaxStepVox = 20;   // 2 m de denivele max sous une maison de faubourg
	const float Sea = (float)In.SeaLevelVox;
	uint32 LotCounter = 0;
	const bool bFollowRoad = CVarSettlementRotate.GetValueOnAnyThread() != 0;   // phase 5 : le lot suit la route

	for (const FRoadPath& Rd : Plan.Roads)
	{
		if (Rd.SiteA != Site.Id && Rd.SiteB != Site.Id) continue;
		const int32 N = Rd.PointsXY.Num();
		if (N < 2) continue;
		// On parcourt toujours la route en partant de CE site.
		const bool bReverse = (Rd.SiteA != Site.Id);
		auto PointAt = [&](int32 k) { return Rd.PointsXY[bReverse ? N - 1 - k : k]; };

		double Arc = 0.0, NextAt = 0.0;
		bool bDone = false;
		for (int32 k = 0; k + 1 < N && !bDone; ++k)
		{
			const FIntPoint A = PointAt(k), Bp = PointAt(k + 1);
			const double DX = (double)(Bp.X - A.X), DY = (double)(Bp.Y - A.Y);
			const double SegLen = FMath::Sqrt(DX * DX + DY * DY);
			if (SegLen < 1.0) continue;
			const double UX = DX / SegLen, UY = DY / SegLen;

			while (NextAt <= Arc + SegLen)
			{
				const double T = NextAt - Arc;
				const double PX = A.X + UX * T, PY = A.Y + UY * T;
				const double CDX = PX - Site.CenterVox.X, CDY = PY - Site.CenterVox.Y;
				const double DistC = FMath::Sqrt(CDX * CDX + CDY * CDY);
				if (DistC > MaxDist)
				{
					bDone = true;   // la route est sortie de la portee du faubourg
					break;
				}
				if (DistC >= (double)MinDistVox)
				{
					for (int32 Side = -1; Side <= 1; Side += 2)
					{
						const double NX = -UY * Side, NY = UX * Side;   // normale, du cote du lot
						// 3 m entre le bord de la chaussee et la facade : plus que la marge du bloqueur de routes
						// (HalfWidth + 2, arrondie aux cellules de 1,6 m, et elargie dans les virages en diagonale).
						const double Off = Rd.HalfWidthVox + 30 + Depth * 0.5;
						const double CX = PX + NX * Off, CY = PY + NY * Off;

						int32 SX, SY;
						uint8 Facing;
						FIntPoint Min;
						uint16 Yaw = 0;
						FIntPoint Pivot = FIntPoint::ZeroValue;
						if (bFollowRoad)
						{
							// Phase 5 : repere du lot = la route. +X du plan le long de la route, centre du lot = pivot.
							// Le +Y du plan est la normale (-UY, UX) : lot a gauche (Side = 1), la route est a -Y, porte a
							// -Y (Facing 2) ; lot a droite, porte a +Y (Facing 3). Facade (Front) le long de la route.
							Yaw = SettlementRot::FromRadians(FMath::Atan2(UY, UX));
							Pivot = FIntPoint(FMath::RoundToInt(CX), FMath::RoundToInt(CY));
							SX = Front;
							SY = Depth;
							Facing = (Side > 0) ? 2 : 3;
							Min = Pivot - FIntPoint(SX / 2, SY / 2);
						}
						else
						{
							// Emprises alignees sur les axes (avant la phase 5) : axe dominant de la normale.
							if (FMath::Abs(NX) >= FMath::Abs(NY)) { SX = Depth; SY = Front; Facing = (NX > 0.0) ? 0 : 1; }   // lot a +X de la route : porte a -X
							else                                  { SX = Front; SY = Depth; Facing = (NY > 0.0) ? 2 : 3; }
							Min = FIntPoint(FMath::RoundToInt(CX - SX * 0.5), FMath::RoundToInt(CY - SY * 0.5));
						}
						const SettlementRot::FPlanFrame LotFrame(Yaw, Pivot);
						auto Corner = [&](int32 LX, int32 LY)
						{
							const FIntPoint W = LotFrame.PlanToWorld(Min.X + LX, Min.Y + LY);
							return HeightAt(W.X, W.Y);
						};

						// Sol : 4 coins + centre (dans le monde). Trop de pente ou sous la mer : pas de maison.
						const float H[5] = {
							Corner(0, 0), Corner(SX - 1, 0),
							Corner(0, SY - 1), Corner(SX - 1, SY - 1),
							Corner(SX / 2, SY / 2) };
						float HMin = H[0], HMax = H[0], HSum = 0.f;
						for (const float Hk : H) { HMin = FMath::Min(HMin, Hk); HMax = FMath::Max(HMax, Hk); HSum += Hk; }
						if (HMax - HMin > (float)MaxStepVox || HMin <= Sea + 2.f) continue;

						const float Rt = ToFloat01(Hash3(Site.Seed, LotCounter++, 0xF4Bu));
						FBuildingDesc D;
						D.Type = bUrban ? (Rt < 0.2f ? EBuildingType::Workshop : EBuildingType::House)
							: (Rt < 0.45f ? EBuildingType::Farm : EBuildingType::House);
						D.MinXY = Min;
						D.SizeXY = FIntPoint(SX, SY);
						D.BaseZ = FMath::RoundToInt(HSum / 5.f);
						D.FoundationZ = FMath::FloorToInt(HMin) - 3;
						D.Floors = 1;            // l'identite fixera le nombre d'etages a la construction
						D.FloorHeightVox = 30;
						D.Facing = Facing;
						D.Yaw = Yaw;
						D.PivotXY = Pivot;
						AddGrowthLot(Plan, Site, D, GrowthLotKind::RoadSide, (int64)FMath::RoundToInt(NextAt) * 2 + (Side > 0 ? 0 : 1));
					}
				}
				NextAt += Spacing;
			}
			Arc += SegLen;
		}
	}
}

void FSettlementGenerator::BuildSite(const FSettlementGenInput& In, const FSettlementSite& Site, FSettlementPlan& Plan)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Settlement_BuildSite);
	const double T0 = FPlatformTime::Seconds();
	const FSettlementParams& P = In.Params;
	const double VoxPerM = 100.0 / (double)In.VoxelSizeCm;
	const int32 BuildingsBefore = Plan.Buildings.Num();
	const bool bTownLike = (Site.Type == ESettlementType::Town || Site.Type == ESettlementType::City);

	// --- Grille locale ---
	FSiteRaster R;
	R.CellVox = FMath::Max(FMath::RoundToInt(P.LotCellM * VoxPerM), 4);
	R.RC = FMath::Max(FMath::CeilToInt((float)Site.RadiusVox / R.CellVox), 2);
	R.G = 2 * R.RC + 1;
	const FIntPoint Snap(FloorDivInt(Site.CenterVox.X, R.CellVox) * R.CellVox, FloorDivInt(Site.CenterVox.Y, R.CellVox) * R.CellVox);
	R.OriginVox = Snap - FIntPoint(R.RC * R.CellVox, R.RC * R.CellVox);
	// Phase 5 : la grille est tournee de Site.Yaw autour du centre du site (Yaw = 0 : alignee, comme avant).
	R.Frame = SettlementRot::FPlanFrame(Site.Yaw, Site.CenterVox);
	const int32 Num = R.G * R.G;
	R.Kind.SetNumZeroed(Num);
	R.Ward.Init(0, Num);
	R.Ground.Init(0, Num);
	R.Road.SetNumZeroed(Num);

	const int32 CX0 = R.RC, CY0 = R.RC;
	const int32 RC2 = R.RC * R.RC;
	auto D2C = [&](int32 X, int32 Y) { return (X - CX0) * (X - CX0) + (Y - CY0) * (Y - CY0); };
	const int32 Cell = R.CellVox;

	// --- 1) Sol, mer, pentes trop fortes ---
	const int32 SeaVox = In.SeaLevelVox;   // niveau de la mer (voxels), lu par la phase 1, le port et l'enceinte
	for (int32 Y = 0; Y < R.G; ++Y)
	{
		for (int32 X = 0; X < R.G; ++X)
		{
			if (D2C(X, Y) > RC2) continue;
			const int32 i = R.Idx(X, Y);
			const FIntPoint C = R.CellCenterWorld(X, Y);   // sol pris au vrai centre de la cellule, dans le monde
			R.Ground[i] = FMath::RoundToInt(HeightAt(C.X, C.Y));
			R.Kind[i] = (R.Ground[i] <= SeaVox) ? CK_Blocked : CK_Free;
		}
	}
	// Mer : cellule bloquee des la phase 1 parce que sous le niveau de la mer (les pentes bloquees, elles, sont au-dessus).
	auto IsSeaCell = [&](int32 i) { return R.Kind[i] == CK_Blocked && R.Ground[i] <= SeaVox; };
	const int32 MaxStep = FMath::Max(Cell / 2, 2);   // 2 m de denivele max entre deux cellules
	for (int32 Y = 0; Y < R.G; ++Y)
	{
		for (int32 X = 0; X < R.G; ++X)
		{
			const int32 i = R.Idx(X, Y);
			if (R.Kind[i] != CK_Free) continue;
			for (int32 d = 0; d < 4; ++d)
			{
				const int32 NX = X + DX4[d], NY = Y + DY4[d];
				if (!R.In(NX, NY) || R.Kind[R.Idx(NX, NY)] == CK_Outside) continue;
				if (FMath::Abs(R.Ground[i] - R.Ground[R.Idx(NX, NY)]) > MaxStep) { R.Kind[i] = CK_Blocked; break; }
			}
		}
	}

	auto MinGroundAround = [&](int32 X, int32 Y)
	{
		int32 M = R.Ground[R.Idx(X, Y)];
		for (int32 d = 0; d < 4; ++d)
		{
			const int32 NX = X + DX4[d], NY = Y + DY4[d];
			if (R.In(NX, NY) && R.Kind[R.Idx(NX, NY)] != CK_Outside) M = FMath::Min(M, R.Ground[R.Idx(NX, NY)]);
		}
		return M;
	};

	// --- Option D, phase 6 : capitale dessinee a la main ---
	// La carte est posee sur la grille du site : sa case Anchor sur la cellule centrale (CX0, CY0), ses colonnes vers +X
	// du plan, ses lignes vers +Y. Le plan est deja tourne de Site.Yaw : la carte tourne avec lui. MapAt rend le code
	// CapitalCell d'une cellule de la grille (None hors de la carte : le generateur procedural decide).
	const FCapitalMap* Map = (Site.Form == ETownForm::Capital) ? Capital.Get() : nullptr;
	auto MapAt = [&](int32 X, int32 Y) -> uint8
	{
		return Map ? Map->At(X - CX0 + Map->Anchor.X, Y - CY0 + Map->Anchor.Y) : CapitalCell::None;
	};

	// --- Phase 5 : chateau (avant tout le reste : il choisit le meilleur promontoire) ---
	// Chateau pose (option D, phase 4) : centre, demi-cote et cote de la porte, pour le castelnau. X < 0 : pas de chateau.
	FIntPoint CastleCell(-1, -1);
	int32 CastleR = 0;
	int32 CastleGate = 2;
	auto PlaceCastle = [&]()
	{
		const bool bCastleSite = (Site.Type == ESettlementType::Castle);
		// Chateau seul ou castelnau : dans les 80 % du rayon d'un chateau (60 m), meme si le castelnau a recu le rayon
		// d'un village. Le chateau reste ou il etait avant la phase 4 et le village l'entoure.
		const float SearchR = bCastleSite ? 0.8f * FMath::Min((float)R.RC, SiteRadiusM(ESettlementType::Castle) / FMath::Max(P.LotCellM, 0.5f))
			: 0.6f * R.RC;
		const int32 MinFromCenter = bCastleSite ? 0 : 12;
		int32 Best = INDEX_NONE;
		int32 BestG = MIN_int32;
		for (int32 Y = 0; Y < R.G; ++Y)
		{
			for (int32 X = 0; X < R.G; ++X)
			{
				const int32 i = R.Idx(X, Y);
				if (R.Kind[i] != CK_Free) continue;
				const int32 D2 = D2C(X, Y);
				if ((float)D2 > SearchR * SearchR || D2 < MinFromCenter * MinFromCenter) continue;
				if (R.Ground[i] > BestG) { BestG = R.Ground[i]; Best = i; }   // ordre de parcours = depart des egalites
			}
		}
		if (Best == INDEX_NONE) return;

		const int32 BX = Best % R.G, BY = Best / R.G;
		int32 CR = FMath::RoundToInt((bCastleSite ? P.CastleHalfSizeM : P.CityCastleHalfSizeM) / P.LotCellM);
		for (; CR >= 3; --CR)
		{
			bool bFits = true;
			for (int32 Dy = -CR; Dy <= CR && bFits; ++Dy)
				for (int32 Dx = -CR; Dx <= CR && bFits; ++Dx)
					if (!R.In(BX + Dx, BY + Dy) || R.Kind[R.Idx(BX + Dx, BY + Dy)] == CK_Outside) bFits = false;
			if (bFits) break;
		}
		if (CR < 3) return;

		// Porte tournee vers le centre du site (sinon vers le sud).
		int32 GateSide = 2;
		const int32 VX = CX0 - BX, VY = CY0 - BY;
		if (VX != 0 || VY != 0)
		{
			GateSide = (FMath::Abs(VX) >= FMath::Abs(VY)) ? (VX < 0 ? 0 : 1) : (VY < 0 ? 2 : 3);
		}
		const int32 WallH = FMath::RoundToInt(P.WallHeightM * 1.4 * VoxPerM);
		const int32 TowerH = WallH + FMath::RoundToInt(P.TowerExtraM * VoxPerM);
		const int32 TowerVox = FMath::RoundToInt(7.0 * VoxPerM);
		TArray<FBuildingDesc> Towers;

		for (int32 Dy = -CR; Dy <= CR; ++Dy)
		{
			for (int32 Dx = -CR; Dx <= CR; ++Dx)
			{
				const int32 X = BX + Dx, Y = BY + Dy;
				const int32 i = R.Idx(X, Y);
				if (FMath::Max(FMath::Abs(Dx), FMath::Abs(Dy)) < CR)
				{
					R.Kind[i] = CK_Yard;   // cour : pas de parcelles
					continue;
				}
				const bool bCorner = FMath::Abs(Dx) == CR && FMath::Abs(Dy) == CR;
				const bool bMid = (Dx == 0 || Dy == 0);
				const bool bGate = bMid && ((GateSide == 0 && Dx == -CR) || (GateSide == 1 && Dx == CR)
					|| (GateSide == 2 && Dy == -CR) || (GateSide == 3 && Dy == CR));

				FBuildingDesc D;
				D.MinXY = R.CellMin(X, Y);
				D.SizeXY = FIntPoint(Cell, Cell);
				D.BaseZ = R.Ground[i];
				D.FoundationZ = MinGroundAround(X, Y) - 4;
				D.Floors = 1;
				if (bGate)
				{
					D.Type = EBuildingType::Gatehouse;
					D.FloorHeightVox = TowerH;
					D.Facing = (GateSide <= 1) ? 0 : 2;   // passage perpendiculaire au mur
				}
				else
				{
					D.Type = EBuildingType::WallSegment;
					D.FloorHeightVox = WallH;
				}
				AddBuildingDesc(Plan, Site, D);
				R.Kind[i] = CK_Wall;

				if ((bCorner || bMid) && !bGate)
				{
					FBuildingDesc Tw;
					Tw.Type = EBuildingType::Tower;
					Tw.MinXY = R.CellMin(X, Y) + FIntPoint(Cell / 2 - TowerVox / 2, Cell / 2 - TowerVox / 2);
					Tw.SizeXY = FIntPoint(TowerVox, TowerVox);
					Tw.BaseZ = D.BaseZ;
					Tw.FoundationZ = D.FoundationZ;
					Tw.Floors = 1;
					Tw.FloorHeightVox = TowerH;
					Towers.Add(Tw);
				}
			}
		}
		for (const FBuildingDesc& Tw : Towers) AddBuildingDesc(Plan, Site, Tw);   // apres les murs : priorite
		CastleCell = FIntPoint(BX, BY);
		CastleR = CR;
		CastleGate = GateSide;
		// Porte praticable (phases D3-D4) : comme celle d'une ville, sa cellule compte comme une rue (IsWalkCell). Sans
		// cela, la cour du chateau restait hors du reseau des PNJ.
		{
			const int32 GX = BX + (GateSide == 0 ? -CR : (GateSide == 1 ? CR : 0));
			const int32 GY = BY + (GateSide == 2 ? -CR : (GateSide == 3 ? CR : 0));
			R.Road[R.Idx(GX, GY)] = 1;
		}

		// Donjon au centre de la cour.
		const int32 KeepVox = FMath::RoundToInt(P.KeepSizeM * VoxPerM);
		FBuildingDesc K;
		K.Type = EBuildingType::Keep;
		K.MinXY = R.CellMin(BX, BY) + FIntPoint(Cell / 2 - KeepVox / 2, Cell / 2 - KeepVox / 2);
		K.SizeXY = FIntPoint(KeepVox, KeepVox);
		int32 KMin = MAX_int32, KSum = 0, KCnt = 0;
		const int32 KR = FMath::Max(KeepVox / (2 * Cell), 1);
		for (int32 Dy = -KR; Dy <= KR; ++Dy)
			for (int32 Dx = -KR; Dx <= KR; ++Dx)
			{
				const int32 g = R.Ground[R.Idx(BX + Dx, BY + Dy)];
				KMin = FMath::Min(KMin, g); KSum += g; ++KCnt;
			}
		K.BaseZ = FMath::RoundToInt((float)KSum / KCnt);
		K.FoundationZ = KMin - 6;
		K.Floors = 4;
		K.FloorHeightVox = 40;
		K.Facing = (uint8)GateSide;
		AddBuildingDesc(Plan, Site, K);
	};

	if (Site.bHasCastle && !Map)   // capitale dessinee : son chateau est celui de la carte (« C »), s'il y en a un
	{
		PlaceCastle();
	}
	if (Site.Type == ESettlementType::Castle && (Site.Form != ETownForm::Castelnau || CastleCell.X < 0))
	{
		// Chateau seul : le village qui naitra peut-etre a son pied, le long de ses chemins (croissance, phase 6).
		AddRoadLots(In, Site, FMath::RoundToInt(Site.RadiusVox * 0.5f), Plan);
		UE_LOG(LogTemp, Log, TEXT("SETTLEMENT | site #%d (chateau) : %d batiments, %.1f ms"),
			Site.Id, Plan.Buildings.Num() - BuildingsBefore, (FPlatformTime::Seconds() - T0) * 1000.0);
		return;
	}

	// --- Phase 3a : quartiers (Voronoi discret) ---
	int32 NumSeeds = 1;
	switch (Site.Type)
	{
	case ESettlementType::Village: NumSeeds = 5;  break;
	case ESettlementType::Town:    NumSeeds = 16; break;
	case ESettlementType::City:    NumSeeds = 48; break;
	default: break;
	}
	TArray<FIntPoint> Seeds;
	Seeds.Add(FIntPoint(CX0, CY0));   // quartier central
	const float MinSeedDist = R.RC / FMath::Sqrt((float)NumSeeds) * 0.6f;
	for (int32 k = 1; k < NumSeeds; ++k)
	{
		for (int32 a = 0; a < 30; ++a)
		{
			const uint32 Hh = Hash3(Site.Seed, (uint32)k, (uint32)a + 7u);
			const float Ang = ToFloat01(Hh) * 2.f * PI;
			const float Rad = FMath::Sqrt(ToFloat01(Mix(Hh))) * 0.92f * R.RC;
			const FIntPoint Sd(CX0 + FMath::RoundToInt(Rad * FMath::Cos(Ang)), CY0 + FMath::RoundToInt(Rad * FMath::Sin(Ang)));
			if (!R.In(Sd.X, Sd.Y) || R.Kind[R.Idx(Sd.X, Sd.Y)] == CK_Outside) continue;
			bool bFar = true;
			for (const FIntPoint& O : Seeds)
			{
				if ((float)((Sd - O).SizeSquared()) < MinSeedDist * MinSeedDist) { bFar = false; break; }
			}
			if (bFar) { Seeds.Add(Sd); break; }
		}
	}
	for (int32 Y = 0; Y < R.G; ++Y)
	{
		for (int32 X = 0; X < R.G; ++X)
		{
			const int32 i = R.Idx(X, Y);
			if (R.Kind[i] == CK_Outside) continue;
			int32 BestS = 0, BestD = MAX_int32;
			for (int32 s = 0; s < Seeds.Num(); ++s)
			{
				const int32 Dd = FMath::Square(X - Seeds[s].X) + FMath::Square(Y - Seeds[s].Y);
				if (Dd < BestD) { BestD = Dd; BestS = s; }   // egalite : plus petit index
			}
			R.Ward[i] = (int16)BestS;
		}
	}

	// --- Phase 3b : place centrale ---
	int32 PlazaR = 1;
	switch (Site.Type)
	{
	case ESettlementType::Village: PlazaR = 2; break;
	case ESettlementType::Town:    PlazaR = 5; break;
	case ESettlementType::City:    PlazaR = 9; break;
	default: break;
	}

	// --- Phase 3a' (option D, phase 4) : forme de la ville ---
	// Les quartiers de Voronoi restent ceux des faubourgs et des champs ; la forme renumerote ceux de son coeur. Les rues
	// naissent ensuite comme avant (3c), aux frontieres entre quartiers : un damier de numeros donne un damier de rues,
	// des anneaux de numeros des rues en anneaux. Numeros >= 100 : jamais un indice de Seeds (l'enceinte organique lit
	// VWard, la copie des quartiers d'avant la forme).
	const ETownForm Form = Site.Form;
	const float CellMF = FMath::Max(P.LotCellM, 0.5f);
	const TArray<int16> VWard = R.Ward;
	FIntPoint FormC(CX0, CY0);   // centre de la forme : celui du site, sauf castelnau (le chateau)
	if (Form == ETownForm::Castelnau && CastleCell.X >= 0) FormC = CastleCell;

	// Bastide : damier d'ilots BlockLong x BlockShort (+ 1 cellule de rue), sur un rectangle de demi-cotes HBX x HBY
	// centre sur la place. Le grand cote des ilots suit X ou Y selon la graine.
	const bool bLongX = (Hash3(Site.Seed, 0xBA5u, 0u) & 1u) != 0;
	const int32 HalfLong = FMath::Max(FMath::RoundToInt(P.BastideHalfLongFrac * R.RC), 4);
	const int32 HalfShort = FMath::Max(FMath::RoundToInt(P.BastideHalfShortFrac * R.RC), 3);
	const int32 HBX = bLongX ? HalfLong : HalfShort, HBY = bLongX ? HalfShort : HalfLong;
	const int32 BlockLong = FMath::Max(FMath::RoundToInt(P.BastideBlockLongM / CellMF), 3) + 1;
	const int32 BlockShort = FMath::Max(FMath::RoundToInt(P.BastideBlockShortM / CellMF), 3) + 1;
	const int32 PitchX = bLongX ? BlockLong : BlockShort, PitchY = bLongX ? BlockShort : BlockLong;
	// Ilot (0, 0) centre sur la place : c'est lui qui reste vide.
	auto BastideBlock = [&](int32 X, int32 Y) { return FIntPoint(FloorDivInt(X - CX0 + PitchX / 2, PitchX), FloorDivInt(Y - CY0 + PitchY / 2, PitchY)); };
	auto InBastide = [&](int32 X, int32 Y) { return FMath::Abs(X - CX0) <= HBX && FMath::Abs(Y - CY0) <= HBY; };

	// Circulade et castelnau : anneaux de RingPitch cellules (une rue + deux rangs de parcelles) entre RingR0 (place ou
	// chateau) et RingR1, coupes en secteurs d'environ SectorCells d'arc : les ruelles rayonnantes.
	const int32 RingPitch = FMath::Max(FMath::RoundToInt(P.CirculadeRingM / CellMF), 3);
	const float SectorCells = FMath::Max(P.CirculadeSectorM / CellMF, 4.f);
	float RingR0 = 0.f, RingR1 = 0.f;
	if (Form == ETownForm::Circulade)
	{
		RingR0 = PlazaR + 0.5f;
		RingR1 = FMath::Max(P.CirculadeRadiusFrac * R.RC, RingR0 + RingPitch);
	}
	else if (Form == ETownForm::Castelnau)
	{
		RingR0 = CastleR + 1.5f;   // juste au pied du mur du chateau
		RingR1 = RingR0 + RingPitch * FMath::Max(P.CastelnauRings, 1);
	}
	const float AngleOffset = ToFloat01(Hash3(Site.Seed, 0xC1Cu, 0u));   // les ruelles ne tombent pas toujours au meme angle
	auto RingDist = [&](int32 X, int32 Y) { return FMath::Sqrt((float)(FMath::Square(X - FormC.X) + FMath::Square(Y - FormC.Y))); };

	// Port : distance a la mer en cellules (largeur d'abord depuis la mer, a travers la terre du site). Quai sur les
	// QuayCells premieres, puis PortBands bandes de BandCells paralleles au rivage, dans les 80 % du rayon.
	TArray<int32> SeaDist;
	const int32 QuayCells = FMath::Max(FMath::RoundToInt(P.QuayWidthM / CellMF), 1);
	const int32 BandCells = FMath::Max(FMath::RoundToInt(P.PortBandM / CellMF), 3);
	const int32 PortBands = FMath::Clamp(P.PortBands, 0, 10);
	const float PortR = 0.8f * R.RC;
	if (Form == ETownForm::Port)
	{
		SeaDist.Init(MAX_int32, Num);
		TArray<int32> Queue;
		for (int32 i = 0; i < Num; ++i)
		{
			if (IsSeaCell(i)) { SeaDist[i] = 0; Queue.Add(i); }
		}
		for (int32 Head = 0; Head < Queue.Num(); ++Head)
		{
			const int32 c = Queue[Head];
			const int32 X = c % R.G, Y = c / R.G;
			for (int32 d = 0; d < 4; ++d)
			{
				const int32 NX = X + DX4[d], NY = Y + DY4[d];
				if (!R.In(NX, NY)) continue;
				const int32 n = R.Idx(NX, NY);
				if (R.Kind[n] == CK_Outside || SeaDist[n] != MAX_int32) continue;
				SeaDist[n] = SeaDist[c] + 1;
				Queue.Add(n);
			}
		}
	}
	auto InPort = [&](int32 i) { return SeaDist.Num() > 0 && SeaDist[i] >= 1 && (float)D2C(i % R.G, i / R.G) <= PortR * PortR; };

	int32 FormCells = 0;   // cellules dont le quartier vient de la forme (journal)
	for (int32 i = 0; i < Num; ++i)
	{
		if (R.Kind[i] == CK_Outside) continue;
		const int32 X = i % R.G, Y = i / R.G;
		int32 W = -1;
		switch (Form)
		{
		case ETownForm::Bastide:
			if (InBastide(X, Y))
			{
				const FIntPoint B = BastideBlock(X, Y);
				W = 100 + ((B.X + 64) & 127) * 128 + ((B.Y + 64) & 127);   // 100 .. 16 483
			}
			break;
		case ETownForm::Circulade:
		case ETownForm::Castelnau:
		{
			const float Dd = RingDist(X, Y);
			if (Dd < RingR0) { W = 19999; break; }   // place ou chateau : un seul quartier, une rue tout autour
			if (Dd >= RingR1) break;
			const int32 K = FMath::Min((int32)((Dd - RingR0) / RingPitch), 31);
			const float Mid = RingR0 + (K + 0.5f) * RingPitch;
			const int32 NSec = FMath::Clamp(FMath::RoundToInt(2.f * PI * Mid / SectorCells), 4, 255);
			float A01 = FMath::Atan2((float)(Y - FormC.Y), (float)(X - FormC.X)) / (2.f * PI) + 1.f + AngleOffset;
			A01 -= FMath::FloorToFloat(A01);
			W = 20000 + K * 256 + FMath::Min((int32)(A01 * NSec), NSec - 1);   // 20 000 .. 27 999
			break;
		}
		case ETownForm::StreetVillage:
			W = 0;   // un seul quartier : aucune rue de frontiere, la route seule dessert le village
			break;
		case ETownForm::Port:
			if (InPort(i) && SeaDist[i] > QuayCells)
			{
				const int32 Band = (SeaDist[i] - QuayCells - 1) / BandCells;
				if (Band < PortBands) W = 30000 + Band * 64 + (VWard[i] % 64);   // bandes x quartiers : rues paralleles + ruelles
			}
			break;
		default:
			break;
		}
		if (W >= 0 && W != R.Ward[i])
		{
			R.Ward[i] = (int16)W;
			++FormCells;
		}
	}

	// Place : un disque au centre, sauf la bastide (l'ilot central laisse vide), le village-rue (un elargissement de la
	// route) et le castelnau (devant la porte du chateau).
	FIntPoint CastlePlaza(-1000, -1000);
	if (Form == ETownForm::Castelnau && CastleCell.X >= 0)
	{
		const int32 DX = (CastleGate == 0 ? -1 : (CastleGate == 1 ? 1 : 0)), DY = (CastleGate == 2 ? -1 : (CastleGate == 3 ? 1 : 0));
		CastlePlaza = CastleCell + FIntPoint(DX, DY) * (CastleR + 2);
	}
	auto IsPlazaCell = [&](int32 X, int32 Y) -> bool
	{
		switch (Form)
		{
		case ETownForm::Bastide:       return InBastide(X, Y) && BastideBlock(X, Y) == FIntPoint(0, 0);
		case ETownForm::StreetVillage: return D2C(X, Y) <= 1;
		case ETownForm::Castelnau:     return FMath::Square(X - CastlePlaza.X) + FMath::Square(Y - CastlePlaza.Y) <= 1;
		case ETownForm::Capital:       return false;   // les places sont celles de la carte (« P »)
		default:                       return D2C(X, Y) <= PlazaR * PlazaR;
		}
	};
	for (int32 Y = 0; Y < R.G; ++Y)
		for (int32 X = 0; X < R.G; ++X)
			if (IsPlazaCell(X, Y) && R.Kind[R.Idx(X, Y)] == CK_Free) R.Kind[R.Idx(X, Y)] = CK_Plaza;

	// Capitale : la carte remplace, sur ses cellules, ce que le generateur y aurait trace. Rues, places, jardins et vides
	// sont poses ici ; les batiments (enceinte, chateau, eglises, halles) a la phase 3e, a la place de l'enceinte
	// procedurale : en attendant, leurs cellules sont prises (CK_Occupied), donc ni rue (3c, 3d) ni parcelle ne les
	// touche. Toutes les cellules de la carte partagent un quartier (MapWard) : aucune rue de frontiere (3c) ne coupe un
	// ilot dessine, et une parcelle ne s'arrete qu'a une rue (StreetDist, 4b).
	constexpr int16 MapWard = 31000;   // au-dessus des numeros des formes (100 .. 30 000 + bandes du port)
	TArray<uint8> InMap;               // 1 : cellule dessinee par la carte ; vide sans carte
	int32 MapCells = 0, MapSeaCells = 0;
	float MapRCells = 0.f;             // distance au centre de la cellule dessinee la plus lointaine
	if (Map)
	{
		InMap.SetNumZeroed(Num);
		for (int32 i = 0; i < Num; ++i)
		{
			if (R.Kind[i] == CK_Outside) continue;
			const int32 X = i % R.G, Y = i / R.G;
			const uint8 C = MapAt(X, Y);
			if (C == CapitalCell::None) continue;
			if (IsSeaCell(i)) { ++MapSeaCells; continue; }   // ni rue ni maison dans la mer : la cellule reste bloquee
			InMap[i] = 1;
			++MapCells;
			MapRCells = FMath::Max(MapRCells, FMath::Sqrt((float)D2C(X, Y)));
			R.Ward[i] = MapWard;
			switch (C)
			{
			case CapitalCell::Street: R.Kind[i] = CK_Street; break;   // meme sur une pente : le dessin decide
			case CapitalCell::Plaza:  R.Kind[i] = CK_Plaza;  break;
			case CapitalCell::Garden: R.Kind[i] = CK_Garden; break;   // pris, jamais bati
			case CapitalCell::Void:   R.Kind[i] = CK_Yard;   break;   // ni rue ni parcelle
			case CapitalCell::Block:  break;                          // libre, ou bloque si trop pentu : comme ailleurs
			default:                  R.Kind[i] = CK_Occupied; break; // enceinte, eglise, halle, chateau : phase 3e
			}
		}
	}
	auto IsMapCell = [&](int32 i) { return InMap.Num() > 0 && InMap[i] != 0; };
	int32 MapRoadCells = 0;    // cellules d'ilot taillees par une route du monde (« routes = oui »)
	int32 MapRoadStops = 0;    // cellules ou une route bute sur un monument, un jardin ou un vide

	// --- Phase 3c : ruelles = frontieres entre quartiers (organiques) ---
	if (Site.Type != ESettlementType::Hamlet)
	{
		for (int32 Y = 0; Y < R.G; ++Y)
		{
			for (int32 X = 0; X < R.G; ++X)
			{
				const int32 i = R.Idx(X, Y);
				if (R.Kind[i] != CK_Free) continue;
				if (IsMapCell(i)) continue;   // capitale : la carte a deja ses rues
				const int32 NXs[2] = { X + 1, X };
				const int32 NYs[2] = { Y, Y + 1 };
				for (int32 k = 0; k < 2; ++k)
				{
					if (!R.In(NXs[k], NYs[k])) continue;
					const int32 n = R.Idx(NXs[k], NYs[k]);
					if (R.Kind[n] != CK_Outside && R.Ward[n] != R.Ward[i]) { R.Kind[i] = CK_Street; break; }
				}
				// Capitale : une rue fait le tour de la carte, du cote procedural et sur ses quatre bords (la regle du
				// dessus ne regarde que +X et +Y, et une cellule de la carte n'y devient jamais rue). Elle raccorde les
				// faubourgs aux rues et aux portes dessinees.
				if (Map && R.Kind[i] == CK_Free)
				{
					for (int32 d = 0; d < 4; ++d)
					{
						const int32 NX = X + DX4[d], NY = Y + DY4[d];
						if (R.In(NX, NY) && IsMapCell(R.Idx(NX, NY))) { R.Kind[i] = CK_Street; break; }
					}
				}
			}
		}
	}

	// Port : le quai, une place en long au bord de l'eau (les maisons y ont leur facade, les PNJ y passent).
	int32 QuayCount = 0;
	if (Form == ETownForm::Port)
	{
		for (int32 i = 0; i < Num; ++i)
		{
			if (InPort(i) && SeaDist[i] <= QuayCells && (R.Kind[i] == CK_Free || R.Kind[i] == CK_Street))
			{
				R.Kind[i] = CK_Plaza;
				++QuayCount;
			}
		}
	}

	// Village-rue : la grand-rue, droite, a travers tout le village dans le sens de la route qui le traverse. On ne
	// construit pas le long de la route elle-meme : en diagonale, elle ne laisse pas une facade de 8 m alignee sur la
	// grille (D5 : rues en biais). La route la rejoint a la place du centre.
	int32 MainStreetCells = 0;
	if (Form == ETownForm::StreetVillage)
	{
		double SumDX = 0.0, SumDY = 0.0;
		const double ReachVox = (double)R.RC * Cell;
		for (const FRoadPath& Rd : Plan.Roads)
		{
			if (Rd.SiteA != Site.Id && Rd.SiteB != Site.Id) continue;
			for (int32 k = 0; k + 1 < Rd.PointsXY.Num(); ++k)
			{
				// Dans le repere plan du site (phase 5) : la route y est presque alignee sur un axe.
				const FIntPoint A = R.Frame.WorldToPlan(Rd.PointsXY[k].X, Rd.PointsXY[k].Y);
				const FIntPoint B = R.Frame.WorldToPlan(Rd.PointsXY[k + 1].X, Rd.PointsXY[k + 1].Y);
				const double MX = 0.5 * (A.X + B.X) - Site.CenterVox.X, MY = 0.5 * (A.Y + B.Y) - Site.CenterVox.Y;
				if (MX * MX + MY * MY > ReachVox * ReachVox) continue;   // seulement le troncon dans le village
				SumDX += FMath::Abs((double)(B.X - A.X));
				SumDY += FMath::Abs((double)(B.Y - A.Y));
			}
		}
		const bool bAlongX = SumDX >= SumDY;   // sans route (forcage de debug) : le long de X
		const int32 HalfLen = FMath::RoundToInt(0.8f * R.RC);
		for (int32 t = -HalfLen; t <= HalfLen; ++t)
		{
			const int32 X = bAlongX ? CX0 + t : CX0, Y = bAlongX ? CY0 : CY0 + t;
			if (!R.In(X, Y)) continue;
			const int32 i = R.Idx(X, Y);
			if (R.Kind[i] == CK_Free) { R.Kind[i] = CK_Street; ++MainStreetCells; }
		}
	}

	// --- Phase 3d : routes du site rasterisees (Bresenham) ---
	auto MarkRoadCell = [&](int32 X, int32 Y)
	{
		if (!R.In(X, Y) || D2C(X, Y) > RC2) return;
		const int32 i = R.Idx(X, Y);
		if (IsMapCell(i))
		{
			// Capitale. Une rue ou une place dessinee devient route (jamais un chemin des champs). Avec « routes = oui »,
			// la route taille aussi sa rue dans un ilot, comme ailleurs (sinon son revetement de terrain passerait sous
			// les maisons), et marque le mur qu'elle croise : la phase 3e y ouvre une porte, comme pour une enceinte
			// procedurale. Monuments, jardins et vides ne sont jamais coupes.
			if (IsAccessCell(R.Kind[i])) { R.Road[i] = 1; return; }
			if (!Map->bRoadsCut) return;
			const uint8 C = MapAt(X, Y);
			if (C == CapitalCell::Block)
			{
				R.Road[i] = 1;
				R.Kind[i] = CK_Street;
				++MapRoadCells;
			}
			else if (C == CapitalCell::Wall || C == CapitalCell::Tower)
			{
				R.Road[i] = 1;
			}
			else if (C != CapitalCell::Gate)
			{
				++MapRoadStops;
			}
			return;
		}
		R.Road[i] = 1;
		if (R.Kind[i] == CK_Free || R.Kind[i] == CK_Blocked) R.Kind[i] = CK_Street;
	};
	for (const FRoadPath& Rd : Plan.Roads)
	{
		if (Rd.SiteA != Site.Id && Rd.SiteB != Site.Id) continue;
		for (int32 k = 0; k + 1 < Rd.PointsXY.Num(); ++k)
		{
			FIntPoint A = R.WorldToCell(Rd.PointsXY[k].X, Rd.PointsXY[k].Y);   // route : points du monde
			const FIntPoint B = R.WorldToCell(Rd.PointsXY[k + 1].X, Rd.PointsXY[k + 1].Y);
			const int32 Dx = FMath::Abs(B.X - A.X), Sx = A.X < B.X ? 1 : -1;
			const int32 Dy = -FMath::Abs(B.Y - A.Y), Sy = A.Y < B.Y ? 1 : -1;
			int32 Err = Dx + Dy;
			for (int32 Guard = 0; Guard < 100000; ++Guard)
			{
				MarkRoadCell(A.X, A.Y);
				if (A == B) break;
				const int32 E2 = 2 * Err;
				if (E2 >= Dy) { Err += Dy; A.X += Sx; }
				if (E2 <= Dx) { Err += Dx; A.Y += Sy; }
			}
		}
	}

	// --- Phase 3e : enceinte, portes, tours (suit les quartiers : trace irregulier) ---
	TArray<uint8> Inside;
	Inside.SetNumZeroed(Num);

	// Clocher a l'arriere d'une eglise (oppose a sa porte, Face). Partage par l'eglise procedurale (phase 4) et celles de
	// la carte (ci-dessous).
	auto AddBellTower = [&](const FBuildingDesc& Ch, int32 Face)
	{
		const int32 TV = FMath::RoundToInt(5.0 * VoxPerM);
		FBuildingDesc Tw;
		Tw.Type = EBuildingType::Tower;
		Tw.SizeXY = FIntPoint(TV, TV);
		const int32 CxMid = Ch.MinXY.X + Ch.SizeXY.X / 2 - TV / 2;
		const int32 CyMid = Ch.MinXY.Y + Ch.SizeXY.Y / 2 - TV / 2;
		switch (Face)   // arriere = oppose de la porte
		{
		case 0:  Tw.MinXY = FIntPoint(Ch.MinXY.X + Ch.SizeXY.X - TV, CyMid); break;
		case 1:  Tw.MinXY = FIntPoint(Ch.MinXY.X, CyMid); break;
		case 2:  Tw.MinXY = FIntPoint(CxMid, Ch.MinXY.Y + Ch.SizeXY.Y - TV); break;
		default: Tw.MinXY = FIntPoint(CxMid, Ch.MinXY.Y); break;
		}
		Tw.BaseZ = Ch.BaseZ;
		Tw.FoundationZ = Ch.FoundationZ;
		Tw.Floors = 1;
		Tw.FloorHeightVox = bTownLike ? 220 : 160;
		AddBuildingDesc(Plan, Site, Tw);
	};

	FCapitalStats MapStats;
	if (Map)
	{
		// 1) Enceinte de la carte : un segment par cellule de mur, de tour ou de porte, aux hauteurs de l'enceinte d'une
		//    cite (phase 3e), puis les tours par-dessus (apres les murs : priorite, comme en 3e).
		const int32 WallH = FMath::RoundToInt(P.WallHeightM * 1.25 * VoxPerM);
		const int32 TowerH = WallH + FMath::RoundToInt(P.TowerExtraM * VoxPerM);
		const int32 TowerVox = FMath::RoundToInt(6.0 * VoxPerM);
		auto IsRampartAt = [&](int32 X, int32 Y)
		{
			return R.In(X, Y) && IsMapCell(R.Idx(X, Y)) && CapitalCell::IsRampart(MapAt(X, Y));
		};
		TArray<int32> TowerCells;
		for (int32 i = 0; i < Num; ++i)
		{
			if (!IsMapCell(i)) continue;
			const int32 X = i % R.G, Y = i / R.G;
			const uint8 C = MapAt(X, Y);
			if (!CapitalCell::IsRampart(C)) continue;
			// Porte dessinee, ou mur croise par une route du monde (marque en 3d).
			const bool bGate = (C == CapitalCell::Gate) || R.Road[i] != 0;
			MapStats.RoadGates += (bGate && C != CapitalCell::Gate) ? 1 : 0;
			FBuildingDesc D;
			D.Type = bGate ? EBuildingType::Gatehouse : EBuildingType::WallSegment;
			D.MinXY = R.CellMin(X, Y);
			D.SizeXY = FIntPoint(Cell, Cell);
			D.BaseZ = R.Ground[i];
			D.FoundationZ = MinGroundAround(X, Y) - 4;
			D.Floors = 1;
			D.FloorHeightVox = bGate ? TowerH : WallH;
			if (bGate)
			{
				// Passage perpendiculaire au mur : le long de X (Facing 0) quand le mur court selon Y.
				D.Facing = (IsRampartAt(X, Y - 1) || IsRampartAt(X, Y + 1)) ? 0 : 2;
				R.Road[i] = 1;   // porte praticable : sa cellule compte comme une rue (IsWalkCell), comme en 3e
				++MapStats.Gates;
			}
			AddBuildingDesc(Plan, Site, D);
			R.Kind[i] = CK_Wall;
			++MapStats.WallCells;
			if (C == CapitalCell::Tower && !bGate) TowerCells.Add(i);
		}
		for (const int32 i : TowerCells)
		{
			const int32 X = i % R.G, Y = i / R.G;
			FBuildingDesc Tw;
			Tw.Type = EBuildingType::Tower;
			Tw.MinXY = R.CellMin(X, Y) + FIntPoint(Cell / 2 - TowerVox / 2, Cell / 2 - TowerVox / 2);
			Tw.SizeXY = FIntPoint(TowerVox, TowerVox);
			Tw.BaseZ = R.Ground[i];
			Tw.FoundationZ = MinGroundAround(X, Y) - 4;
			Tw.Floors = 1;
			Tw.FloorHeightVox = TowerH;
			AddBuildingDesc(Plan, Site, Tw);
			++MapStats.Towers;
		}

		// 2) Dans les murs : tout ce que l'enceinte separe du bord de la grille. Largeur d'abord depuis le bord (et le
		//    dehors du disque), sans traverser le rempart ; ce qui n'est pas atteint est enclos. Les murs du chateau ne
		//    comptent pas : seule l'enceinte de la ville ferme la ville. Sans enceinte, ou si elle ne ferme rien (une
		//    breche dans le dessin) : toute la carte compte comme le coeur.
		{
			TArray<uint8> Outer;
			Outer.SetNumZeroed(Num);
			TArray<int32> Queue;
			for (int32 i = 0; i < Num; ++i)
			{
				const int32 X = i % R.G, Y = i / R.G;
				const bool bBorder = (X == 0 || Y == 0 || X == R.G - 1 || Y == R.G - 1 || R.Kind[i] == CK_Outside);
				if (bBorder && !IsRampartAt(X, Y)) { Outer[i] = 1; Queue.Add(i); }
			}
			for (int32 Head = 0; Head < Queue.Num(); ++Head)
			{
				const int32 c = Queue[Head];
				const int32 X = c % R.G, Y = c / R.G;
				for (int32 d = 0; d < 4; ++d)
				{
					const int32 NX = X + DX4[d], NY = Y + DY4[d];
					if (!R.In(NX, NY) || IsRampartAt(NX, NY)) continue;
					const int32 n = R.Idx(NX, NY);
					if (!Outer[n]) { Outer[n] = 1; Queue.Add(n); }
				}
			}
			for (int32 i = 0; i < Num; ++i)
			{
				if (Outer[i] || R.Kind[i] == CK_Outside || IsRampartAt(i % R.G, i / R.G)) continue;
				Inside[i] = 1;
				++MapStats.InsideCells;
			}
			if (MapStats.InsideCells == 0)
			{
				for (int32 i = 0; i < Num; ++i) Inside[i] = IsMapCell(i) ? 1 : 0;
			}
		}

		// 3) Monuments : chaque groupe de cellules E, H ou C voisines (4-connexes) devient UN batiment, sur son rectangle
		//    englobant (un groupe qui n'est pas un rectangle plein est compte dans le journal).
		// Cote du rectangle (0 -X, 1 +X, 2 -Y, 3 +Y) qui donne sur le plus de rue, une place comptant double ; a egalite,
		// celui qui regarde le centre du site, puis le plus petit numero. INDEX_NONE : aucune rue autour.
		auto AccessSide = [&](const FIntRect& Rc) -> int32
		{
			int32 Best = INDEX_NONE, BestKey = 0;
			const int32 MidX2 = Rc.Min.X + Rc.Max.X, MidY2 = Rc.Min.Y + Rc.Max.Y;   // centre du rectangle, x 2
			for (int32 Side = 0; Side < 4; ++Side)
			{
				const bool bAlongY = (Side <= 1);   // cotes -X et +X : on les longe selon Y
				const int32 Len = bAlongY ? Rc.Max.Y - Rc.Min.Y + 1 : Rc.Max.X - Rc.Min.X + 1;
				int32 Score = 0;
				for (int32 t = 0; t < Len; ++t)
				{
					const int32 X = bAlongY ? (Side == 0 ? Rc.Min.X - 1 : Rc.Max.X + 1) : Rc.Min.X + t;
					const int32 Y = bAlongY ? Rc.Min.Y + t : (Side == 2 ? Rc.Min.Y - 1 : Rc.Max.Y + 1);
					if (!R.In(X, Y)) continue;
					const uint8 K = R.Kind[R.Idx(X, Y)];
					Score += (K == CK_Plaza) ? 2 : (K == CK_Street ? 1 : 0);
				}
				if (Score == 0) continue;
				const bool bTowardCenter = (Side == 0 && MidX2 > 2 * CX0) || (Side == 1 && MidX2 < 2 * CX0)
					|| (Side == 2 && MidY2 > 2 * CY0) || (Side == 3 && MidY2 < 2 * CY0);
				const int32 Key = Score * 2 + (bTowardCenter ? 1 : 0);
				if (Key > BestKey) { BestKey = Key; Best = Side; }
			}
			return Best;
		};

		TArray<uint8> Seen;
		Seen.SetNumZeroed(Num);
		for (int32 i0 = 0; i0 < Num; ++i0)
		{
			if (!IsMapCell(i0) || Seen[i0]) continue;
			const uint8 C = MapAt(i0 % R.G, i0 / R.G);
			if (C != CapitalCell::Church && C != CapitalCell::Hall && C != CapitalCell::Castle) continue;

			// Le groupe (largeur d'abord) et son rectangle englobant.
			FIntRect Rc(i0 % R.G, i0 / R.G, i0 % R.G, i0 / R.G);
			int32 GroupCells = 0;
			TArray<int32> Queue;
			Queue.Add(i0);
			Seen[i0] = 1;
			for (int32 Head = 0; Head < Queue.Num(); ++Head)
			{
				const int32 c = Queue[Head];
				const int32 X = c % R.G, Y = c / R.G;
				++GroupCells;
				Rc.Min.X = FMath::Min(Rc.Min.X, X); Rc.Max.X = FMath::Max(Rc.Max.X, X);
				Rc.Min.Y = FMath::Min(Rc.Min.Y, Y); Rc.Max.Y = FMath::Max(Rc.Max.Y, Y);
				for (int32 d = 0; d < 4; ++d)
				{
					const int32 NX = X + DX4[d], NY = Y + DY4[d];
					if (!R.In(NX, NY)) continue;
					const int32 n = R.Idx(NX, NY);
					if (!Seen[n] && IsMapCell(n) && MapAt(NX, NY) == C) { Seen[n] = 1; Queue.Add(n); }
				}
			}
			const int32 RW = Rc.Max.X - Rc.Min.X + 1, RH = Rc.Max.Y - Rc.Min.Y + 1;
			if (GroupCells != RW * RH) ++MapStats.NotRect;

			// Trop petit (eglise ou halle de moins de 2 x 2 cellules, chateau de moins de 3 x 3 : pas de cour) : les
			// cellules du groupe redeviennent un ilot, ou le generateur tracera des parcelles.
			const int32 MinSide = (C == CapitalCell::Castle) ? 3 : 2;
			if (RW < MinSide || RH < MinSide)
			{
				for (const int32 c : Queue) R.Kind[c] = CK_Free;
				++MapStats.TooSmall;
				continue;
			}

			// Sol moyen et sol le plus bas sous le rectangle.
			int64 SumG = 0;
			int32 MinG = MAX_int32, NG = 0;
			for (int32 Y = Rc.Min.Y; Y <= Rc.Max.Y; ++Y)
				for (int32 X = Rc.Min.X; X <= Rc.Max.X; ++X)
				{
					const int32 c = R.Idx(X, Y);
					if (R.Kind[c] == CK_Outside) continue;
					SumG += R.Ground[c]; MinG = FMath::Min(MinG, R.Ground[c]); ++NG;
				}
			const int32 BaseZ = NG > 0 ? (int32)(SumG / NG) : Site.GroundZ;
			if (NG == 0) MinG = Site.GroundZ;
			const int32 Side = AccessSide(Rc);

			if (C != CapitalCell::Castle)
			{
				// Eglise ou halle : tout le rectangle. La porte donne sur le cote le mieux desservi (le sud sans rue).
				const bool bChurch = (C == CapitalCell::Church);
				for (int32 Y = Rc.Min.Y; Y <= Rc.Max.Y; ++Y)
					for (int32 X = Rc.Min.X; X <= Rc.Max.X; ++X)
						if (R.Kind[R.Idx(X, Y)] != CK_Outside) R.Kind[R.Idx(X, Y)] = CK_Occupied;
				FBuildingDesc D;
				D.Type = bChurch ? EBuildingType::Church : EBuildingType::MarketHall;
				D.MinXY = R.CellMin(Rc.Min.X, Rc.Min.Y);
				D.SizeXY = FIntPoint(RW * Cell, RH * Cell);
				D.BaseZ = BaseZ;
				D.FoundationZ = MinG - (bChurch ? 3 : 2);
				D.Floors = 1;
				D.FloorHeightVox = bChurch ? (bTownLike ? 80 : 60) : 50;   // memes hauteurs que l'eglise et la halle (phase 4)
				D.Facing = (uint8)(Side == INDEX_NONE ? 2 : Side);
				AddBuildingDesc(Plan, Site, D);
				if (bChurch)
				{
					AddBellTower(D, D.Facing);
					++MapStats.Churches;
				}
				else
				{
					++MapStats.Halls;
				}
				continue;
			}

			// Chateau : le bord du rectangle est son mur (tours aux coins et au milieu des cotes, porte au milieu du cote
			// le mieux desservi), l'interieur sa cour, le donjon au centre. Memes hauteurs que PlaceCastle.
			int32 Gate = Side;
			if (Gate == INDEX_NONE)
			{
				// Aucune rue autour : la porte regarde le centre du site (comme PlaceCastle).
				const int32 VX = 2 * CX0 - (Rc.Min.X + Rc.Max.X), VY = 2 * CY0 - (Rc.Min.Y + Rc.Max.Y);
				Gate = (VX == 0 && VY == 0) ? 2 : ((FMath::Abs(VX) >= FMath::Abs(VY)) ? (VX < 0 ? 0 : 1) : (VY < 0 ? 2 : 3));
			}
			const int32 WallHC = FMath::RoundToInt(P.WallHeightM * 1.4 * VoxPerM);
			const int32 TowerHC = WallHC + FMath::RoundToInt(P.TowerExtraM * VoxPerM);
			const int32 TowerVoxC = FMath::RoundToInt(7.0 * VoxPerM);
			const int32 MX = (Rc.Min.X + Rc.Max.X) / 2, MY = (Rc.Min.Y + Rc.Max.Y) / 2;   // milieux des cotes
			TArray<FBuildingDesc> Towers;
			for (int32 Y = Rc.Min.Y; Y <= Rc.Max.Y; ++Y)
			{
				for (int32 X = Rc.Min.X; X <= Rc.Max.X; ++X)
				{
					const int32 i = R.Idx(X, Y);
					if (R.Kind[i] == CK_Outside) continue;
					const bool bEdgeX = (X == Rc.Min.X || X == Rc.Max.X), bEdgeY = (Y == Rc.Min.Y || Y == Rc.Max.Y);
					if (!bEdgeX && !bEdgeY)
					{
						R.Kind[i] = CK_Yard;   // cour : pas de parcelles
						continue;
					}
					const bool bCorner = bEdgeX && bEdgeY;
					const bool bMid = (bEdgeX && Y == MY) || (bEdgeY && X == MX);
					const bool bGate = (Gate == 0 && X == Rc.Min.X && Y == MY) || (Gate == 1 && X == Rc.Max.X && Y == MY)
						|| (Gate == 2 && Y == Rc.Min.Y && X == MX) || (Gate == 3 && Y == Rc.Max.Y && X == MX);
					FBuildingDesc D;
					D.MinXY = R.CellMin(X, Y);
					D.SizeXY = FIntPoint(Cell, Cell);
					D.BaseZ = R.Ground[i];
					D.FoundationZ = MinGroundAround(X, Y) - 4;
					D.Floors = 1;
					if (bGate)
					{
						D.Type = EBuildingType::Gatehouse;
						D.FloorHeightVox = TowerHC;
						D.Facing = (Gate <= 1) ? 0 : 2;   // passage perpendiculaire au mur
						R.Road[i] = 1;                     // praticable, comme la porte d'une ville
					}
					else
					{
						D.Type = EBuildingType::WallSegment;
						D.FloorHeightVox = WallHC;
					}
					AddBuildingDesc(Plan, Site, D);
					R.Kind[i] = CK_Wall;
					if ((bCorner || bMid) && !bGate)
					{
						FBuildingDesc Tw;
						Tw.Type = EBuildingType::Tower;
						Tw.MinXY = R.CellMin(X, Y) + FIntPoint(Cell / 2 - TowerVoxC / 2, Cell / 2 - TowerVoxC / 2);
						Tw.SizeXY = FIntPoint(TowerVoxC, TowerVoxC);
						Tw.BaseZ = D.BaseZ;
						Tw.FoundationZ = D.FoundationZ;
						Tw.Floors = 1;
						Tw.FloorHeightVox = TowerHC;
						Towers.Add(Tw);
					}
				}
			}
			for (const FBuildingDesc& Tw : Towers) AddBuildingDesc(Plan, Site, Tw);   // apres les murs : priorite

			// Donjon au centre de la cour, a la taille du parametre, sans deborder de la cour.
			const int32 KeepVox = FMath::Min(FMath::RoundToInt(P.KeepSizeM * VoxPerM), FMath::Min(RW - 2, RH - 2) * Cell);
			if (KeepVox >= FMath::RoundToInt(4.0 * VoxPerM))
			{
				FBuildingDesc K;
				K.Type = EBuildingType::Keep;
				K.MinXY = R.CellMin(Rc.Min.X, Rc.Min.Y) + FIntPoint(RW * Cell / 2 - KeepVox / 2, RH * Cell / 2 - KeepVox / 2);
				K.SizeXY = FIntPoint(KeepVox, KeepVox);
				K.BaseZ = BaseZ;
				K.FoundationZ = MinG - 6;
				K.Floors = 4;
				K.FloorHeightVox = 40;
				K.Facing = (uint8)Gate;
				AddBuildingDesc(Plan, Site, K);
			}
			++MapStats.Castles;
		}
	}
	else if (Site.bFortified && bTownLike)
	{
		const float WallR = (Site.Type == ESettlementType::City ? 0.5f : 0.6f) * R.RC;
		for (int32 i = 0; i < Num; ++i)
		{
			if (R.Kind[i] == CK_Outside) continue;
			const int32 X = i % R.G, Y = i / R.G;
			switch (Form)
			{
			case ETownForm::Bastide:     // rectangle, une cellule autour du damier
				Inside[i] = (FMath::Abs(X - CX0) <= HBX + 1 && FMath::Abs(Y - CY0) <= HBY + 1) ? 1 : 0;
				break;
			case ETownForm::Circulade:   // cercle, autour du dernier anneau
				Inside[i] = RingDist(X, Y) <= RingR1 + 0.5f ? 1 : 0;
				break;
			default:                     // trace irregulier : les quartiers de Voronoi proches du centre
			{
				const FIntPoint& Sd = Seeds[VWard[i]];
				if ((float)(FMath::Square(Sd.X - CX0) + FMath::Square(Sd.Y - CY0)) <= WallR * WallR) Inside[i] = 1;
				break;
			}
			}
		}
		const int32 WallH = FMath::RoundToInt(P.WallHeightM * (Site.Type == ESettlementType::City ? 1.25 : 1.0) * VoxPerM);
		const int32 TowerH = WallH + FMath::RoundToInt(P.TowerExtraM * VoxPerM);
		const int32 TowerVox = FMath::RoundToInt(6.0 * VoxPerM);

		TArray<uint8> IsWall;
		IsWall.SetNumZeroed(Num);
		TArray<int32> WallCells;
		for (int32 Y = 0; Y < R.G; ++Y)
		{
			for (int32 X = 0; X < R.G; ++X)
			{
				const int32 i = R.Idx(X, Y);
				if (!Inside[i] || R.Kind[i] == CK_Yard || R.Kind[i] == CK_Wall) continue;
				if (IsSeaCell(i)) continue;   // pas de mur dans l'eau
				// Bord = voisin hors de l'enceinte, mais pas la mer : la ville reste ouverte sur son rivage (quai).
				bool bEdge = false;
				for (int32 d = 0; d < 4 && !bEdge; ++d)
				{
					const int32 NX = X + DX4[d], NY = Y + DY4[d];
					bEdge = !R.In(NX, NY) || (!Inside[R.Idx(NX, NY)] && !IsSeaCell(R.Idx(NX, NY)));
				}
				if (bEdge) { IsWall[i] = 1; WallCells.Add(i); }
			}
		}
		auto IsW = [&](int32 X, int32 Y) { return R.In(X, Y) && IsWall[R.Idx(X, Y)] != 0; };

		for (const int32 i : WallCells)
		{
			const int32 X = i % R.G, Y = i / R.G;
			const bool bGate = R.Road[i] != 0;
			FBuildingDesc D;
			D.Type = bGate ? EBuildingType::Gatehouse : EBuildingType::WallSegment;
			D.MinXY = R.CellMin(X, Y);
			D.SizeXY = FIntPoint(Cell, Cell);
			D.BaseZ = R.Ground[i];
			D.FoundationZ = MinGroundAround(X, Y) - 4;
			D.Floors = 1;
			D.FloorHeightVox = bGate ? TowerH : WallH;
			if (bGate)
			{
				const bool bAlongX = (R.In(X - 1, Y) && R.Road[R.Idx(X - 1, Y)]) || (R.In(X + 1, Y) && R.Road[R.Idx(X + 1, Y)]);
				D.Facing = bAlongX ? 0 : 2;
			}
			AddBuildingDesc(Plan, Site, D);
			R.Kind[i] = CK_Wall;
		}
		for (const int32 i : WallCells)
		{
			if (R.Road[i]) continue;
			const int32 X = i % R.G, Y = i / R.G;
			const bool L = IsW(X - 1, Y), Rt = IsW(X + 1, Y), Dn = IsW(X, Y - 1), Up = IsW(X, Y + 1);
			const bool bStraight = (L && Rt && !Dn && !Up) || (Dn && Up && !L && !Rt);
			const bool bTower = !bStraight || (Hash3(Site.Seed, (uint32)i, 0x70Eu) % (uint32)FMath::Max(P.TowerEvery, 1) == 0);
			if (!bTower) continue;
			FBuildingDesc Tw;
			Tw.Type = EBuildingType::Tower;
			Tw.MinXY = R.CellMin(X, Y) + FIntPoint(Cell / 2 - TowerVox / 2, Cell / 2 - TowerVox / 2);
			Tw.SizeXY = FIntPoint(TowerVox, TowerVox);
			Tw.BaseZ = R.Ground[i];
			Tw.FoundationZ = MinGroundAround(X, Y) - 4;
			Tw.Floors = 1;
			Tw.FloorHeightVox = TowerH;
			AddBuildingDesc(Plan, Site, Tw);
		}
	}

	// Zone d'une cellule, pour les ilots (3f) et les parcelles (4b) : <= 0 coeur (dans l'enceinte, ou a 35 % du rayon
	// sans enceinte), 0..1 anneau des faubourgs (FaubourgRingFrac du rayon), > 1 champs.
	// Villages : 0,5 partout (ni coeur serre ni champs) ; hameaux et chateaux : 1,5 (des fermes).
	const float CoreFrac = (Site.bFortified && bTownLike) ? (Site.Type == ESettlementType::City ? 0.5f : 0.6f) : 0.35f;
	const float Ring = FMath::Max(P.FaubourgRingFrac, 0.f);
	// Phase D4 : le coeur suit la forme (rectangle de la bastide, disque de la circulade). Ecart au bord du coeur, en
	// fraction du rayon du site, negatif dedans.
	auto CoreExcess = [&](int32 X, int32 Y) -> float
	{
		switch (Form)
		{
		case ETownForm::Bastide:
			return (float)FMath::Max(FMath::Abs(X - CX0) - (HBX + 1), FMath::Abs(Y - CY0) - (HBY + 1)) / (float)R.RC;
		case ETownForm::Circulade:
			return (RingDist(X, Y) - (RingR1 + 0.5f)) / (float)R.RC;
		case ETownForm::Capital:
		{
			// Dans les murs de la carte (ou dans la carte, si elle n'a pas d'enceinte) : le coeur. Le reste de la carte :
			// le milieu des faubourgs. Hors de la carte : les faubourgs commencent a son bord, puis les champs.
			const int32 i = R.Idx(X, Y);
			if (Inside[i]) return -0.5f;
			if (IsMapCell(i)) return 0.5f * FMath::Max(Ring, 0.01f);
			return FMath::Max((FMath::Sqrt((float)D2C(X, Y)) - MapRCells) / (float)R.RC, 0.01f);
		}
		default:
			return FMath::Sqrt((float)D2C(X, Y)) / (float)R.RC - CoreFrac;
		}
	};
	auto ZoneT = [&](int32 X, int32 Y) -> float
	{
		if (Form == ETownForm::Castelnau) return RingDist(X, Y) < RingR1 + 2.f ? 0.5f : 1.5f;   // village, puis champs
		if (Site.Type == ESettlementType::Village) return 0.5f;
		if (!bTownLike) return 1.5f;
		return CoreExcess(X, Y) / FMath::Max(Ring, 0.01f);
	};

	// --- Phase 3f : ilots (option D, phase 1) : rues interieures des quartiers ---
	// Avant : seules les frontieres entre quartiers et les routes etaient des rues ; une maison ne pousse que sur une
	// cellule qui touche une rue, donc l'interieur des quartiers restait vide et les maisons formaient un seul rang.
	TArray<uint8> InnerStreet;
	InnerStreet.SetNumZeroed(Num);
	FBlockStats Blocks;
	if ((Site.Type == ESettlementType::Village || bTownLike) && Form != ETownForm::StreetVillage
		&& CVarSettlementInnerStreets.GetValueOnAnyThread() != 0)
	{
		const float CellM = FMath::Max(P.LotCellM, 0.5f);
		const float MaxDepthCells = FMath::Max(P.BlockMaxDepthM / CellM, 2.f);
		const float MaxLenCells = FMath::Max(P.BlockMaxLengthM / CellM, 2.f * MaxDepthCells);
		// Rayon du coeur (fraction du rayon du site) : l'enceinte si le site en a une (meme fraction que phase 3e).
		const float Outer = FMath::Max(P.OuterBlockScale, 1.f);
		const bool bVillage = (Site.Type == ESettlementType::Village);
		const float VillageScale = FMath::Max(P.VillageBlockScale, 0.1f);
		auto ScaleAt = [&](int32 X, int32 Y) -> float
		{
			// Capitale « ruelles = non » : un ilot dessine n'est jamais coupe (echelle immense = jamais trop grand).
			if (Map && !Map->bInnerLanes && IsMapCell(R.Idx(X, Y))) return 1.0e6f;
			if (bVillage) return VillageScale;
			const float T = ZoneT(X, Y);
			if (T > 1.f) return 1.0e6f;   // champs : ilot jamais trop grand, donc jamais coupe
			return FMath::Lerp(1.f, Outer, FMath::Clamp(T, 0.f, 1.f));
		};
		CarveInnerStreets(R, MaxDepthCells, MaxLenCells, ScaleAt, InnerStreet, Blocks);
	}

	// --- Phase 3g (option D, phase 3) : un seul reseau de rues, pour que les PNJ aillent partout ---
	// Avant les parcelles : un raccord taille ici devient une rue comme les autres (maisons, jardins de part et d'autre).
	FNetStats Net;
	LinkStreetNetwork(R, FMath::Max(FMath::RoundToInt(P.StreetLinkMaxM / FMath::Max(P.LotCellM, 0.5f)), 1), InnerStreet, Net);

	// --- Phase 4 : parcelles ---
	// Face = direction de la rue (0 -X, 1 +X, 2 -Y, 3 +Y). La parcelle s'etend a l'oppose ; la porte donne sur la rue.
	// Mesure une parcelle SANS l'occuper. false si elle ne tient pas (hors grille, deja prise, a cheval sur deux quartiers).
	auto ParcelDesc = [&](int32 X, int32 Y, int32 Face, int32 Wd, int32 Dp, EBuildingType Type, int32 Floors, int32 FloorH,
		FBuildingDesc& OutD, FIntRect& OutCells) -> bool
	{
		int32 MinX, MinY, SX, SY;
		if (Face <= 1) { SX = Dp; SY = Wd; MinX = (Face == 0) ? X : X - Dp + 1; MinY = Y; }
		else           { SX = Wd; SY = Dp; MinX = X; MinY = (Face == 2) ? Y : Y - Dp + 1; }

		const int16 W0 = R.Ward[R.Idx(X, Y)];
		int32 SumG = 0, MinG = MAX_int32;
		for (int32 YY = MinY; YY < MinY + SY; ++YY)
		{
			for (int32 XX = MinX; XX < MinX + SX; ++XX)
			{
				if (!R.In(XX, YY)) return false;
				const int32 c = R.Idx(XX, YY);
				if (R.Kind[c] != CK_Free) return false;
				if (Type != EBuildingType::Church && R.Ward[c] != W0) return false;
				SumG += R.Ground[c];
				MinG = FMath::Min(MinG, R.Ground[c]);
			}
		}
		OutD = FBuildingDesc();
		OutD.Type = Type;
		OutD.MinXY = R.CellMin(MinX, MinY);
		OutD.SizeXY = FIntPoint(SX * Cell, SY * Cell);
		OutD.BaseZ = FMath::RoundToInt((float)SumG / (float)(SX * SY));
		OutD.FoundationZ = MinG - 3;
		OutD.Floors = Floors;
		OutD.FloorHeightVox = FloorH;
		OutD.Facing = (uint8)Face;
		OutCells = FIntRect(MinX, MinY, MinX + SX - 1, MinY + SY - 1);
		return true;
	};

	auto TryParcel = [&](int32 X, int32 Y, int32 Face, int32 Wd, int32 Dp, EBuildingType Type, int32 Floors, int32 FloorH) -> int32
	{
		FBuildingDesc D;
		FIntRect Cells;
		if (!ParcelDesc(X, Y, Face, Wd, Dp, Type, Floors, FloorH, D, Cells)) return INDEX_NONE;
		for (int32 YY = Cells.Min.Y; YY <= Cells.Max.Y; ++YY)
			for (int32 XX = Cells.Min.X; XX <= Cells.Max.X; ++XX)
				R.Kind[R.Idx(XX, YY)] = CK_Occupied;
		AddBuildingDesc(Plan, Site, D);
		return Plan.Buildings.Num() - 1;
	};

	auto FrontFace = [&](int32 X, int32 Y, bool bPlazaOnly) -> int32
	{
		for (int32 d = 0; d < 4; ++d)
		{
			const int32 NX = X + DX4[d], NY = Y + DY4[d];
			if (!R.In(NX, NY)) continue;
			const uint8 Kd = R.Kind[R.Idx(NX, NY)];
			if (Kd == CK_Plaza || (!bPlazaOnly && Kd == CK_Street)) return d;
		}
		return INDEX_NONE;
	};

	TArray<int32> Order;
	for (int32 i = 0; i < Num; ++i)
	{
		if (R.Kind[i] != CK_Outside) Order.Add(i);
	}
	Order.Sort([&](int32 A, int32 B)
	{
		const int32 DA = D2C(A % R.G, A / R.G), DB = D2C(B % R.G, B / R.G);
		return DA != DB ? DA < DB : A < B;
	});

	// Halle au centre de la place (bourgs et villes). Capitale : les halles sont celles de la carte (« H »).
	if (bTownLike && PlazaR >= 2 && !Map)
	{
		bool bFree = true;
		int32 Sum = 0, MinG = MAX_int32;
		for (int32 Dy = -1; Dy <= 1 && bFree; ++Dy)
			for (int32 Dx = -1; Dx <= 1 && bFree; ++Dx)
			{
				const int32 c = R.Idx(CX0 + Dx, CY0 + Dy);
				if (R.Kind[c] != CK_Plaza) bFree = false;
				Sum += R.Ground[c]; MinG = FMath::Min(MinG, R.Ground[c]);
			}
		if (bFree)
		{
			for (int32 Dy = -1; Dy <= 1; ++Dy)
				for (int32 Dx = -1; Dx <= 1; ++Dx)
					R.Kind[R.Idx(CX0 + Dx, CY0 + Dy)] = CK_Occupied;
			FBuildingDesc D;
			D.Type = EBuildingType::MarketHall;
			D.MinXY = R.CellMin(CX0 - 1, CY0 - 1);
			D.SizeXY = FIntPoint(3 * Cell, 3 * Cell);
			D.BaseZ = FMath::RoundToInt(Sum / 9.f);
			D.FoundationZ = MinG - 2;
			D.Floors = 1;
			D.FloorHeightVox = 50;
			AddBuildingDesc(Plan, Site, D);
		}
	}

	// Eglise sur la place, avec un clocher a l'arriere. Capitale : seulement si la carte n'en dessine aucune.
	if (Site.Type != ESettlementType::Hamlet && MapStats.Churches == 0)
	{
		const int32 ChurchW = bTownLike ? 3 : 2;
		const int32 ChurchD = bTownLike ? 6 : 4;
		bool bPlaced = false;
		for (const int32 i : Order)
		{
			if (bPlaced) break;
			const int32 X = i % R.G, Y = i / R.G;
			if (R.Kind[i] != CK_Free) continue;
			const int32 Face = FrontFace(X, Y, true);
			if (Face == INDEX_NONE) continue;
			const int32 CI = TryParcel(X, Y, Face, ChurchW, ChurchD, EBuildingType::Church, 1, bTownLike ? 80 : 60);
			if (CI == INDEX_NONE) continue;
			bPlaced = true;

			const FBuildingDesc Ch = Plan.Buildings[CI];   // copie : AddBellTower agrandit Plan.Buildings
			AddBellTower(Ch, Face);
		}
	}

	// Moulin : au point le plus bas pres de l'eau.
	if (Site.Water >= 0.5f && Site.Type != ESettlementType::Hamlet)
	{
		TArray<int32> Low = Order;
		Low.Sort([&](int32 A, int32 B) { return R.Ground[A] != R.Ground[B] ? R.Ground[A] < R.Ground[B] : A < B; });
		for (const int32 i : Low)
		{
			if (R.Kind[i] != CK_Free) continue;
			const int32 Face = FrontFace(i % R.G, i / R.G, false);
			if (Face == INDEX_NONE) continue;
			if (TryParcel(i % R.G, i / R.G, Face, 2, 3, EBuildingType::Mill, 2, 30) != INDEX_NONE) break;
		}
	}

	// --- Phase 4b : parcelles en lanieres (option D, phase 2) ---
	// Une parcelle medievale : etroite sur rue (8 m, parfois 12), profonde (jusqu'au milieu de l'ilot). La maison
	// occupe l'avant, sur la rue ; derriere : cour, jardin, parfois une annexe (remise, grange) au fond.
	// Avant : une maison de 8-12 x 8-12 m collee a sa voisine, et rien derriere.
	//
	// Distance a la rue de chaque cellule libre (1 = touche une rue ou la place), par parcours en largeur.
	// Une parcelle s'enfonce tant que cette distance augmente de 1 a chaque rang : elle s'arrete donc a la ligne
	// mediane de l'ilot, la ou commence le fond de la parcelle d'en face.
	TArray<int32> StreetDist;
	StreetDist.Init(MAX_int32, Num);
	{
		TArray<int32> Queue;
		for (int32 i = 0; i < Num; ++i)
		{
			if (R.Kind[i] != CK_Free) continue;
			const int32 X = i % R.G, Y = i / R.G;
			for (int32 d = 0; d < 4; ++d)
			{
				const int32 NX = X + DX4[d], NY = Y + DY4[d];
				if (R.In(NX, NY) && IsAccessCell(R.Kind[R.Idx(NX, NY)])) { StreetDist[i] = 1; Queue.Add(i); break; }
			}
		}
		for (int32 Head = 0; Head < Queue.Num(); ++Head)
		{
			const int32 c = Queue[Head];
			const int32 X = c % R.G, Y = c / R.G;
			for (int32 d = 0; d < 4; ++d)
			{
				const int32 NX = X + DX4[d], NY = Y + DY4[d];
				if (!R.In(NX, NY)) continue;
				const int32 n = R.Idx(NX, NY);
				if (R.Kind[n] == CK_Free && StreetDist[n] == MAX_int32) { StreetDist[n] = StreetDist[c] + 1; Queue.Add(n); }
			}
		}
	}

	const float CellM = FMath::Max(P.LotCellM, 0.5f);
	auto MToVox = [&](float M) { return FMath::Max(FMath::RoundToInt(M * VoxPerM), 1); };

	// Rangs de la parcelle (en cellules) qui tiennent derriere la facade. Face = cote de la rue (0 -X, 1 +X, 2 -Y,
	// 3 +Y) ; la facade va de (X, Y) vers +Y (faces 0, 1) ou +X (faces 2, 3), sur FrontCells cellules.
	// 0 si la facade elle-meme ne tient pas (cellule prise, autre quartier, pas au contact de la rue).
	auto PlotDepthCells = [&](int32 X, int32 Y, int32 Face, int32 FrontCells, int32 MaxDepth) -> int32
	{
		const int32 InX = (Face == 0) ? 1 : (Face == 1 ? -1 : 0);   // vers l'interieur de l'ilot
		const int32 InY = (Face == 2) ? 1 : (Face == 3 ? -1 : 0);
		const int32 AlX = (Face <= 1) ? 0 : 1, AlY = (Face <= 1) ? 1 : 0;   // le long de la rue
		const int16 W0 = R.Ward[R.Idx(X, Y)];
		int32 Depth = 0;
		for (int32 k = 0; k < MaxDepth; ++k)
		{
			for (int32 j = 0; j < FrontCells; ++j)
			{
				const int32 CX = X + AlX * j + InX * k, CY = Y + AlY * j + InY * k;
				if (!R.In(CX, CY)) return Depth;
				const int32 c = R.Idx(CX, CY);
				if (R.Kind[c] != CK_Free || R.Ward[c] != W0 || StreetDist[c] != k + 1) return Depth;
			}
			Depth = k + 1;
		}
		return Depth;
	};

	// Rectangle en voxels, decrit dans le repere de la parcelle : Along = le long de la rue depuis le debut de la
	// facade, In = vers l'interieur depuis la rue. Rend MinXY / SizeXY globaux.
	auto PlotRect = [&](int32 X, int32 Y, int32 Face, int32 AlongMin, int32 AlongLen, int32 InMin, int32 InLen,
		FIntPoint& OutMin, FIntPoint& OutSize)
	{
		const FIntPoint C0 = R.CellMin(X, Y);   // coin min de la cellule d'ancrage
		switch (Face)
		{
		case 0:  OutMin = FIntPoint(C0.X + InMin, C0.Y + AlongMin);               OutSize = FIntPoint(InLen, AlongLen); break;
		case 1:  OutMin = FIntPoint(C0.X + Cell - InMin - InLen, C0.Y + AlongMin); OutSize = FIntPoint(InLen, AlongLen); break;
		case 2:  OutMin = FIntPoint(C0.X + AlongMin, C0.Y + InMin);               OutSize = FIntPoint(AlongLen, InLen); break;
		default: OutMin = FIntPoint(C0.X + AlongMin, C0.Y + Cell - InMin - InLen); OutSize = FIntPoint(AlongLen, InLen); break;
		}
	};

	// Sol moyen et sol min des cellules couvertes par un rectangle en voxels.
	auto GroundUnder = [&](const FIntPoint& Min, const FIntPoint& Size, int32& OutBase, int32& OutMin)
	{
		const FIntPoint A = R.VoxToCell(Min.X, Min.Y);
		const FIntPoint B = R.VoxToCell(Min.X + Size.X - 1, Min.Y + Size.Y - 1);
		int64 Sum = 0;
		int32 N = 0;
		OutMin = MAX_int32;
		for (int32 CY = A.Y; CY <= B.Y; ++CY)
			for (int32 CX = A.X; CX <= B.X; ++CX)
			{
				if (!R.In(CX, CY)) continue;
				const int32 g = R.Ground[R.Idx(CX, CY)];
				Sum += g; ++N; OutMin = FMath::Min(OutMin, g);
			}
		OutBase = N > 0 ? (int32)(Sum / N) : 0;
		if (N == 0) OutMin = 0;
	};

	int32 PlotsBuilt = 0, PlotsEmpty = 0, Outbuildings = 0, Passages = 0;
	int64 PlotAreaCells = 0;
	for (const int32 i : Order)
	{
		if (Plan.Buildings.Num() - BuildingsBefore >= P.MaxBuildingsPerSite) break;
		if (R.Kind[i] != CK_Free) continue;
		const int32 X = i % R.G, Y = i / R.G;
		const int32 Face = FrontFace(X, Y, false);
		if (Face == INDEX_NONE) continue;

		const uint32 Hh = Hash3(Site.Seed, (uint32)i, 0xA11u);
		const float Dist01 = FMath::Sqrt((float)D2C(X, Y)) / R.RC;
		const bool bInWalls = Inside[i] != 0;
		const float Zt = ZoneT(X, Y);
		const float Tc = FMath::Clamp(Zt, 0.f, 1.f);   // 0 coeur .. 1 bord des faubourgs (et champs)
		const bool bFields = Zt > 1.f;

		// Type et etages : memes regles qu'avant ce changement (hachages de i).
		const float Rt = ToFloat01(Hash3(Site.Seed, (uint32)i, 0x7E7u));
		EBuildingType Type = EBuildingType::House;
		int32 Floors = 1;
		// Castelnau : un village (fermes, ateliers), pas une ville.
		switch (Form == ETownForm::Castelnau ? ESettlementType::Village : Site.Type)
		{
		case ESettlementType::Hamlet:
			Type = EBuildingType::Farm;
			break;
		case ESettlementType::Village:
			Type = (Rt < 0.4f) ? EBuildingType::Farm : (Rt < 0.5f ? EBuildingType::Workshop : EBuildingType::House);
			Floors = (Type == EBuildingType::Farm) ? 1 : 1 + (int32)((Hh >> 3) % 2u);
			break;
		default:
		{
			Type = (Rt < 0.04f) ? EBuildingType::Tavern : (Rt < 0.2f ? EBuildingType::Workshop : EBuildingType::House);
			const int32 BaseFloors = (Site.Type == ESettlementType::City) ? (bInWalls ? 3 : 2) : (bInWalls ? 2 : 1);
			Floors = FMath::Max(1, BaseFloors + (int32)((Hh >> 5) % 2u) - (Dist01 > 0.7f ? 1 : 0));
			if (!bInWalls && (bFields || Dist01 > 0.6f) && Rt > 0.7f) { Type = EBuildingType::Farm; Floors = 1; }
			break;
		}
		}
		const bool bFarm = (Type == EBuildingType::Farm);

		// Largeur de la parcelle : 8 m ; 12 m pour une auberge, une ferme ou une parcelle aisee ; 4 m si rien d'autre
		// ne tient (coeur seulement : une maison-tour etroite, comme il y en avait).
		const int32 FrontStd = FMath::Max(FMath::RoundToInt(P.PlotFrontageM / CellM), 1);
		const bool bWide = bFarm || Type == EBuildingType::Tavern || ToFloat01(Mix(Hh ^ 0x51u)) < P.WidePlotChance;
		const float MaxDepthM = bFarm ? P.PlotDepthOuterM : FMath::Lerp(P.PlotDepthCoreM, P.PlotDepthOuterM, Tc);
		const int32 MaxDepth = FMath::Max(FMath::RoundToInt(MaxDepthM / CellM), 2);
		const int32 HouseDepthMinCells = FMath::Max(FMath::CeilToInt(P.HouseDepthMinM / CellM), 1);
		int32 Front = bWide ? FrontStd + 1 : FrontStd;
		int32 Depth = PlotDepthCells(X, Y, Face, Front, MaxDepth);
		if (Depth < HouseDepthMinCells && Front > FrontStd) { Front = FrontStd; Depth = PlotDepthCells(X, Y, Face, Front, MaxDepth); }
		if (Depth < HouseDepthMinCells && Zt <= 0.f && Front > 1) { Front = 1; Depth = PlotDepthCells(X, Y, Face, Front, MaxDepth); }
		if (Depth < HouseDepthMinCells) continue;   // pas la place d'une maison : la cellule reste libre (recoin, jardin commun)

		// La parcelle est prise, batie ou non : ses cellules deviennent jardin (la maison les repasse en bati).
		const int32 InX = (Face == 0) ? 1 : (Face == 1 ? -1 : 0);
		const int32 InY = (Face == 2) ? 1 : (Face == 3 ? -1 : 0);
		const int32 AlX = (Face <= 1) ? 0 : 1, AlY = (Face <= 1) ? 1 : 0;
		for (int32 k = 0; k < Depth; ++k)
			for (int32 j = 0; j < Front; ++j)
				R.Kind[R.Idx(X + AlX * j + InX * k, Y + AlY * j + InY * k)] = CK_Garden;
		PlotAreaCells += (int64)Front * Depth;

		// Maison sur la rue. Profondeur 8 a 12 m (ferme : le max), jamais plus que la parcelle.
		const int32 PlotFrontVox = Front * Cell, PlotDepthVox = Depth * Cell;
		const float Hd01 = ToFloat01(Mix(Mix(Hh) ^ 0xD3u));
		const int32 HouseDepthVox = FMath::Min(MToVox(bFarm ? P.HouseDepthMaxM : FMath::Lerp(P.HouseDepthMinM, P.HouseDepthMaxM, Hd01)), PlotDepthVox);
		// Ecart lateral : au coeur, un passage (venelle vers la cour) dans une parcelle sur PassageChanceCore, sinon
		// mur mitoyen ; en faubourg et aux champs, toujours un ecart, de PassageWidthM a DetachedGapM au bord.
		int32 GapVox = 0;
		if (Zt <= 0.f)
		{
			if (ToFloat01(Mix(Hh ^ 0x9A5u)) < P.PassageChanceCore) GapVox = MToVox(P.PassageWidthM);
		}
		else
		{
			GapVox = MToVox(FMath::Lerp(P.PassageWidthM, P.DetachedGapM, Tc));
		}
		GapVox = FMath::Min(GapVox, PlotFrontVox - MToVox(3.5f));   // une maison garde au moins 3,5 m de facade
		GapVox = FMath::Max(GapVox, 0);
		Passages += GapVox > 0 ? 1 : 0;
		const bool bGapLow = (Hh >> 9) & 1u;   // cote de l'ecart : debut ou fin de la facade
		const int32 HouseAlong0 = bGapLow ? GapVox : 0;
		const int32 HouseFront = PlotFrontVox - GapVox;

		FBuildingDesc D;
		D.Type = Type;
		PlotRect(X, Y, Face, HouseAlong0, HouseFront, 0, HouseDepthVox, D.MinXY, D.SizeXY);
		int32 MinG = 0;
		GroundUnder(D.MinXY, D.SizeXY, D.BaseZ, MinG);
		D.FoundationZ = MinG - 3;
		D.Floors = Floors;
		D.FloorHeightVox = 30;
		D.Facing = (uint8)Face;

		// Batie aujourd'hui, ou laissee en jardin (lot de croissance : maison demain, phases 6 et 7).
		const float Chance = bFields ? P.PlotBuildChanceOuter * 0.75f : FMath::Lerp(P.PlotBuildChanceCore, P.PlotBuildChanceOuter, Tc);
		// Hameau : 0,35 comme avant. Site de chateau : 0, comme avant (le castelnau nait de la croissance, phase 6).
		const float BuildChance = (Site.Type == ESettlementType::Hamlet) ? 0.35f
			: ((Site.Type == ESettlementType::Castle && Form != ETownForm::Castelnau) ? 0.f : Chance);
		if (ToFloat01(Hh) >= BuildChance)
		{
			AddGrowthLot(Plan, Site, InSiteFrame(D, Site), bInWalls ? GrowthLotKind::IntraMuros : GrowthLotKind::Open, (int64)D2C(X, Y));
			++PlotsEmpty;
			continue;
		}
		const int32 HouseRows = FMath::Min(FMath::DivideAndRoundUp(HouseDepthVox, Cell), Depth);
		for (int32 k = 0; k < HouseRows; ++k)
			for (int32 j = 0; j < Front; ++j)
				R.Kind[R.Idx(X + AlX * j + InX * k, Y + AlY * j + InY * k)] = CK_Occupied;
		// NB : le nombre d'etages des logis est recalcule par l'identite (EndBatch), selon la richesse.
		AddBuildingDesc(Plan, Site, D);
		++PlotsBuilt;

		// Annexe au fond du jardin (remise, cellier, grange), porte tournee vers la maison. Il faut au moins
		// OutbuildingMinYardM de cour entre les deux.
		const int32 OutDepthVox = MToVox(bFarm ? 6.f : 4.f);
		const int32 YardVox = PlotDepthVox - HouseDepthVox - OutDepthVox;
		const float OutChance = FMath::Lerp(P.OutbuildingChanceCore, P.OutbuildingChanceOuter, Tc);
		if (YardVox >= MToVox(P.OutbuildingMinYardM) && ToFloat01(Mix(Hh ^ 0x0B7u)) < OutChance
			&& Plan.Buildings.Num() - BuildingsBefore < P.MaxBuildingsPerSite)
		{
			const int32 OutFront = FMath::Min(PlotFrontVox - MToVox(1.5f), MToVox(bFarm ? 9.f : 6.f));
			if (OutFront >= MToVox(3.f))
			{
				FBuildingDesc O;
				O.Type = EBuildingType::Outbuilding;
				const int32 Along0 = bGapLow ? PlotFrontVox - OutFront : 0;   // du cote oppose au passage
				PlotRect(X, Y, Face, Along0, OutFront, PlotDepthVox - OutDepthVox, OutDepthVox, O.MinXY, O.SizeXY);
				int32 OMin = 0;
				GroundUnder(O.MinXY, O.SizeXY, O.BaseZ, OMin);
				O.FoundationZ = OMin - 3;
				O.Floors = 1;
				O.FloorHeightVox = 30;
				O.Facing = (uint8)(Face ^ 1);   // 0<->1, 2<->3 : vers la maison
				AddBuildingDesc(Plan, Site, O);
				++Outbuildings;
			}
		}
	}

	// Faubourgs (sites fortifies) ou village-rue (sites ouverts) : le long des routes sortantes.
	{
		const bool bWalled = Site.bFortified && bTownLike;
		const float WallRCells = (Site.Type == ESettlementType::City ? 0.5f : 0.6f) * R.RC;
		const int32 MinDist = Map
			? FMath::RoundToInt(MapRCells * Cell) + 60              // capitale : au-dela du bord de la carte
			: (bWalled
				? FMath::RoundToInt(WallRCells * Cell) + 60         // juste apres la porte
				: FMath::RoundToInt(Site.RadiusVox * 0.7f));        // en bout de village
		AddRoadLots(In, Site, MinDist, Plan);
	}

	// --- Phase 6 (option D, phase 3) : les rues entrent dans le plan ---
	// La grille du generateur disparait a la fin du site. On en garde les rues et les places, avec leur sol et leur
	// revetement : le rendu (FillStreetSurfaces) et les deplacements (FindStreetRoute) en ont besoin pendant tout le jeu.
	// Pave : dans l'enceinte, ou au coeur d'un bourg ouvert (ZoneT <= 0), et les places des bourgs et des villes.
	// Terre battue : le reste ; chemin etroit dans les champs (ZoneT > 1), sauf sur une grande route.
	int32 PavedCells = 0, EarthCells = 0, LaneCells = 0;
	TSharedRef<FSettlementStreetGrid, ESPMode::ThreadSafe> Streets = MakeShared<FSettlementStreetGrid, ESPMode::ThreadSafe>();
	{
		FSettlementStreetGrid& SG = Streets.Get();
		SG.SiteId = Site.Id;
		SG.OriginVox = R.OriginVox;
		SG.CellVox = Cell;
		SG.Frame = R.Frame;
		R.Frame.BoundsOf(R.OriginVox, FIntPoint(R.G * Cell, R.G * Cell), SG.WorldMin, SG.WorldMax);
		SG.G = R.G;
		SG.BaseZ = Site.GroundZ;
		SG.MinZ = MAX_int32;
		SG.MaxZ = MIN_int32;
		SG.Cells.SetNumZeroed(Num);
		SG.GroundRel.SetNumZeroed(Num);
		for (int32 Y = 0; Y < R.G; ++Y)
		{
			for (int32 X = 0; X < R.G; ++X)
			{
				const int32 i = R.Idx(X, Y);
				const uint8 K = R.Kind[i];
				if (!IsWalkCell(R, i)) continue;
				uint8 Code = 0;
				if (K == CK_Wall)
				{
					Code = StreetCell::Street | StreetCell::Paved;   // porte : passage pave du corps de garde (Road ci-dessous)
				}
				else if (K == CK_Plaza)
				{
					Code = StreetCell::Plaza | (bTownLike ? StreetCell::Paved : 0);
				}
				else
				{
					const bool bPaved = Inside[i] != 0 || (bTownLike && ZoneT(X, Y) <= 0.f);
					Code = StreetCell::Street | (bPaved ? StreetCell::Paved : 0);
					if (!bPaved && !R.Road[i] && ZoneT(X, Y) > 1.f) Code |= StreetCell::Lane;
				}
				if (R.Road[i]) Code |= StreetCell::Road;
				SG.Cells[i] = Code;
				// int16 : +- 3,2 km autour du sol du site, bien plus que le relief d'une ville.
				SG.GroundRel[i] = (int16)FMath::Clamp(R.Ground[i] - Site.GroundZ, -32768, 32767);
				SG.MinZ = FMath::Min(SG.MinZ, R.Ground[i]);
				SG.MaxZ = FMath::Max(SG.MaxZ, R.Ground[i]);
				if (Code & StreetCell::Paved) ++PavedCells;
				else if (Code & StreetCell::Lane) ++LaneCells;
				else ++EarthCells;
			}
		}
		if (PavedCells + EarthCells + LaneCells > 0)
		{
			Plan.StreetGrids.Add(Streets);   // partage : le plan copie ce pointeur, jamais les tableaux
		}
	}
	UE_LOG(LogTemp, Log, TEXT("SETTLEMENT | site #%d rues : %d cellules pavees, %d en terre battue, %d chemins des champs (%.1f km de rue, %.0f Ko) | reseau : %d morceaux, %d raccords (%d cellules), %d restes a part"),
		Site.Id, PavedCells, EarthCells, LaneCells, (PavedCells + EarthCells + LaneCells) * (double)P.LotCellM / 1000.0,
		(PavedCells + EarthCells + LaneCells) > 0 ? Num * (sizeof(uint8) + sizeof(int16)) / 1024.0 : 0.0,
		Net.Pieces, Net.Linked, Net.LinkCells, Net.Isolated);
	for (int32 k = 0; k < Net.IsolatedAt.Num(); ++k)
	{
		const FIntPoint C = R.CellCenterWorld(Net.IsolatedAt[k].X, Net.IsolatedAt[k].Y);
		UE_LOG(LogTemp, Log, TEXT("SETTLEMENT | site #%d rues : morceau a part de %d cellules (reseau principal : %d), vers (%.0f, %.0f) m, cellule (%d, %d)"),
			Site.Id, Net.IsolatedCells[k], Net.MainCells, C.X / VoxPerM, C.Y / VoxPerM, Net.IsolatedAt[k].X, Net.IsolatedAt[k].Y);
	}

	UE_LOG(LogTemp, Log, TEXT("SETTLEMENT | site #%d (%s, %s : %d cellules redessinees, quai %d, grand-rue %d) : %d batiments, %.1f ms | ilots : %d rues taillees (%d cellules, %d raccords), %d ilots desservis (plus grand %.0f m2, rue a %.0f m au plus), %d champs, %d enclos | parcelles : %d baties, %d en jardin (lots), %d annexes, %d avec ecart lateral, %.0f m2 en moyenne"),
		Site.Id, *UEnum::GetValueAsString(Site.Type), FormName(Form), FormCells, QuayCount, MainStreetCells,
		Plan.Buildings.Num() - BuildingsBefore, (FPlatformTime::Seconds() - T0) * 1000.0,
		Blocks.Cuts, Blocks.StreetCells, Blocks.Fallbacks, Blocks.Blocks, Blocks.LargestBlock * (double)P.LotCellM * P.LotCellM,
		Blocks.MaxDepth * (double)P.LotCellM, Blocks.Fields, Blocks.Enclosed,
		PlotsBuilt, PlotsEmpty, Outbuildings, Passages,
		(PlotsBuilt + PlotsEmpty) > 0 ? (double)PlotAreaCells * P.LotCellM * P.LotCellM / (PlotsBuilt + PlotsEmpty) : 0.0);
	if (Map)
	{
		UE_LOG(LogTemp, Log, TEXT("SETTLEMENT | site #%d capitale « %s » : %d cellules dessinees (%d dans la mer, ignorees), rayon %.0f m | routes : %d cellules d'ilot taillees, %d butent sur un monument ou un jardin | enceinte : %d cellules, %d portes (dont %d ouvertes par une route), %d tours, %s | %d eglises, %d halles, %d chateaux, %d monuments non rectangulaires, %d trop petits"),
			Site.Id, *Map->Name, MapCells, MapSeaCells, MapRCells * P.LotCellM, MapRoadCells, MapRoadStops,
			MapStats.WallCells, MapStats.Gates, MapStats.RoadGates, MapStats.Towers,
			MapStats.WallCells == 0 ? TEXT("aucune (toute la carte compte comme le coeur)")
				: (MapStats.InsideCells > 0 ? *FString::Printf(TEXT("fermee, %d cellules dans les murs"), MapStats.InsideCells)
					: TEXT("OUVERTE (aucune cellule enclose : toute la carte compte comme le coeur)")),
			MapStats.Churches, MapStats.Halls, MapStats.Castles, MapStats.NotRect, MapStats.TooSmall);
	}
	const int32 DumpId = CVarSettlementDumpSite.GetValueOnAnyThread();
	if (DumpId == Site.Id || DumpId == -2)
	{
		DumpSiteRasterPng(R, InnerStreet, Site.Id, &Streets.Get());
	}
}
