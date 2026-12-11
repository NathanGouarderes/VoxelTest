#include "Settlement/FBuildingDetail.h"
#include "Settlement/FSettlementPlan.h"

using namespace SettlementHash;

namespace
{
	// =================================================================
	//  Hasard A CLE : chaque tirage vaut Hash3(graine du batiment, regle, indice).
	//  Une regle = un identifiant FIGE. Ajouter, retirer ou deplacer un tirage ne change QUE lui :
	//  avec l'ancien compteur (Rand() incrementait un compteur), un tirage ajoute decalait tous les suivants.
	//  Ne jamais renumeroter ni reutiliser un identifiant : toutes les parties existantes changeraient.
	//  Les numeros evitent ceux d'AssignIdentity (0x3A1, 0x5409), tires sur la meme graine.
	// =================================================================
	namespace BuildingRule
	{
		constexpr uint32 RoofShape      = 0xB0D10001u;   // pignon ou croupe
		constexpr uint32 RoofCover      = 0xB0D10002u;   // couverture du pan de bois de richesse moyenne
		constexpr uint32 JettyPresence  = 0xB0D10003u;   // encorbellement ou non
		constexpr uint32 JettyDepth     = 0xB0D10004u;   // 30 ou 40 cm par niveau
		constexpr uint32 FramingMotif   = 0xB0D10005u;   // poteaux, echarpes, croix de Saint-Andre
		constexpr uint32 WinPeriod      = 0xB0D10006u;   // pas des baies (disparaitra en phase 3)
		constexpr uint32 WinPhase       = 0xB0D10007u;   // decalage des baies (idem)
		constexpr uint32 Shutters       = 0xB0D10008u;   // volets
		// Mobilier : indice = cle de la piece x 256 + rang de l'objet dans la piece (voir Furnish).
		constexpr uint32 ItemWallSide   = 0xB0D10009u;   // mur de depart d'un objet contre un mur
		constexpr uint32 ItemWallOffset = 0xB0D1000Au;   // decalage le long de ce mur
		constexpr uint32 ItemRotate     = 0xB0D1000Bu;   // objet pose librement : tourne ou non
		constexpr uint32 TableRotate    = 0xB0D1000Cu;   // table et bancs : tournes ou non
	}

	enum class EItem : uint8
	{
		Table, Bench, Bed, Chest, Barrel, Shelf, Counter, Anvil, Hay, Trough, Altar, Millstone, Sack, Crate
	};

	// (longueur le long du mur, profondeur depuis le mur), en voxels de 10 cm.
	FIntPoint ItemSize(EItem I)
	{
		switch (I)
		{
		case EItem::Table:     return FIntPoint(16, 9);
		case EItem::Bench:     return FIntPoint(14, 3);
		case EItem::Bed:       return FIntPoint(10, 20);
		case EItem::Chest:     return FIntPoint(7, 5);
		case EItem::Barrel:    return FIntPoint(5, 5);
		case EItem::Shelf:     return FIntPoint(12, 3);
		case EItem::Counter:   return FIntPoint(30, 5);
		case EItem::Anvil:     return FIntPoint(7, 4);
		case EItem::Hay:       return FIntPoint(8, 8);
		case EItem::Trough:    return FIntPoint(16, 5);
		case EItem::Altar:     return FIntPoint(16, 8);
		case EItem::Millstone: return FIntPoint(12, 12);
		case EItem::Sack:      return FIntPoint(5, 4);
		default:               return FIntPoint(6, 6);   // Crate
		}
	}

	const FIntRect NoRect(0, 0, -1, -1);

	bool RectValid(const FIntRect& R)
	{
		return R.Min.X <= R.Max.X && R.Min.Y <= R.Max.Y;
	}

	bool RectsOverlap(const FIntRect& A, const FIntRect& B, int32 Margin)
	{
		if (!RectValid(A) || !RectValid(B)) return false;
		return A.Max.X + Margin >= B.Min.X && A.Min.X - Margin <= B.Max.X
			&& A.Max.Y + Margin >= B.Min.Y && A.Min.Y - Margin <= B.Max.Y;
	}

	struct FCtx
	{
		const FBuildingDesc& B;
		const FSettlementMaterials& M;
		FBuildingDetail& D;
		int32 MinLZ = 0;
		int32 MaxLZ = 0;

		FCtx(const FBuildingDesc& InB, const FSettlementMaterials& InM, FBuildingDetail& InD)
			: B(InB), M(InM), D(InD)
		{
			MinLZ = B.FoundationZ - B.BaseZ;
			MaxLZ = FSettlementPlan::GetTopZ(B) - B.BaseZ;
		}

		// Tirage a cle (voir BuildingRule) : meme graine, meme regle, meme indice -> meme valeur, partout.
		// const : un tirage ne modifie aucun etat, l'ordre des appels n'a donc plus d'importance.
		uint32 Roll(uint32 Rule, uint32 Index = 0) const { return Hash3(B.Seed, Rule, Index); }
		// Entier de 0 a 999, compare a un seuil entier en pour mille : jamais de flottant.
		uint32 PerMille(uint32 Rule, uint32 Index = 0) const { return Roll(Rule, Index) % 1000u; }

		// Couche 1 : ajoute un corps, rogne a la boite du desc (regle : aucun corps ne deborde de la boite,
		// sinon IsFootprintFree, l'index spatial et la priorite entre batiments seraient faux).
		// ATTENTION : la reference rendue n'est valable que jusqu'au prochain AddBody (le tableau peut grandir).
		FBuildingBody& AddBody(int32 X0, int32 Y0, int32 X1, int32 Y1, int32 Floors, EBodyRole Role)
		{
			checkf(D.Bodies.Num() < FBuildingDetail::MaxBodies, TEXT("Batiment %d : plus de %d corps"), B.Id, FBuildingDetail::MaxBodies);
			FBuildingBody& Body = D.Bodies.AddDefaulted_GetRef();
			Body.X0 = (int16)FMath::Max(X0, 0);
			Body.Y0 = (int16)FMath::Max(Y0, 0);
			Body.X1 = (int16)FMath::Min(X1, B.SizeXY.X - 1);
			Body.Y1 = (int16)FMath::Min(Y1, B.SizeXY.Y - 1);
			Body.Floors = (int16)Floors;   // tel quel : les gardes (journal, identite) imposent deja >= 1
			Body.Role = Role;
			return Body;
		}

		// Toute boite est rognee a la boite du batiment : la priorite entre batiments reste juste.
		void Box(int32 X0, int32 Y0, int32 Z0, int32 X1, int32 Y1, int32 Z1, uint8 Mat)
		{
			X0 = FMath::Max(X0, 0);
			Y0 = FMath::Max(Y0, 0);
			Z0 = FMath::Max(Z0, MinLZ);
			X1 = FMath::Min(X1, B.SizeXY.X - 1);
			Y1 = FMath::Min(Y1, B.SizeXY.Y - 1);
			Z1 = FMath::Min(Z1, MaxLZ);
			if (X0 > X1 || Y0 > Y1 || Z0 > Z1) return;
			FDetailBox Bx;
			Bx.X0 = (int16)X0; Bx.Y0 = (int16)Y0; Bx.Z0 = (int16)Z0;
			Bx.X1 = (int16)X1; Bx.Y1 = (int16)Y1; Bx.Z1 = (int16)Z1;
			Bx.Mat = Mat;
			D.Boxes.Add(Bx);
		}
	};

	// Une piece d'un etage : rectangle interieur (local, inclus) + zones deja prises.
	struct FRoom
	{
		int32 Floor = 0;
		int32 Z = 1;
		int32 X0 = 0, Y0 = 0, X1 = -1, Y1 = -1;
		uint32 Key = 0;          // identite de la piece pour le hasard du mobilier : etage x 8 + rang de la piece
		TArray<FIntRect> Used;

		bool IsValid() const { return X1 - X0 >= 6 && Y1 - Y0 >= 6; }

		bool Fits(int32 AX0, int32 AY0, int32 AX1, int32 AY1) const
		{
			if (AX0 < X0 || AY0 < Y0 || AX1 > X1 || AY1 > Y1) return false;
			for (const FIntRect& U : Used)
			{
				if (AX1 + 1 >= U.Min.X && AX0 - 1 <= U.Max.X && AY1 + 1 >= U.Min.Y && AY0 - 1 <= U.Max.Y) return false;
			}
			return true;
		}
		void Reserve(const FIntRect& R)
		{
			if (RectValid(R)) Used.Add(R);   // un rectangle vide bloquerait a tort pres de l'origine
		}
	};

	void EmitItem(FCtx& C, EItem I, int32 X0, int32 Y0, int32 X1, int32 Y1, int32 Z, int32 WallSide)
	{
		const FSettlementMaterials& M = C.M;
		const bool bAlongX = (X1 - X0) >= (Y1 - Y0);
		switch (I)
		{
		case EItem::Table:
			C.Box(X0, Y0, Z + 7, X1, Y1, Z + 7, M.Wood);
			C.Box(X0 + 1, Y0 + 1, Z, X0 + 1, Y0 + 1, Z + 6, M.Wood);
			C.Box(X1 - 1, Y0 + 1, Z, X1 - 1, Y0 + 1, Z + 6, M.Wood);
			C.Box(X0 + 1, Y1 - 1, Z, X0 + 1, Y1 - 1, Z + 6, M.Wood);
			C.Box(X1 - 1, Y1 - 1, Z, X1 - 1, Y1 - 1, Z + 6, M.Wood);
			break;
		case EItem::Bench:
			C.Box(X0, Y0, Z + 4, X1, Y1, Z + 4, M.Wood);
			if (bAlongX)
			{
				C.Box(X0 + 1, Y0, Z, X0 + 1, Y1, Z + 3, M.Wood);
				C.Box(X1 - 1, Y0, Z, X1 - 1, Y1, Z + 3, M.Wood);
			}
			else
			{
				C.Box(X0, Y0 + 1, Z, X1, Y0 + 1, Z + 3, M.Wood);
				C.Box(X0, Y1 - 1, Z, X1, Y1 - 1, Z + 3, M.Wood);
			}
			break;
		case EItem::Bed:
			C.Box(X0, Y0, Z, X1, Y1, Z + 2, M.Wood);
			// Paillasse chez le pauvre, matelas de toile ailleurs.
			C.Box(X0 + 1, Y0 + 1, Z + 3, X1 - 1, Y1 - 1, Z + 3, (C.B.Wealth < 85) ? M.Hay : M.Cloth);
			switch (WallSide)
			{
			case 0:  C.Box(X0, Y0, Z, X0, Y1, Z + 7, M.Wood); break;
			case 1:  C.Box(X1, Y0, Z, X1, Y1, Z + 7, M.Wood); break;
			case 2:  C.Box(X0, Y0, Z, X1, Y0, Z + 7, M.Wood); break;
			default: C.Box(X0, Y1, Z, X1, Y1, Z + 7, M.Wood); break;
			}
			break;
		case EItem::Chest:
			C.Box(X0, Y0, Z, X1, Y1, Z + 4, M.Wood);
			C.Box(X0, Y0, Z + 2, X1, Y1, Z + 2, M.Iron);
			break;
		case EItem::Barrel:
			C.Box(X0, Y0, Z, X1, Y1, Z + 8, M.Wood);
			C.Box(X0, Y0, Z + 2, X1, Y1, Z + 2, M.Iron);
			C.Box(X0, Y0, Z + 6, X1, Y1, Z + 6, M.Iron);
			break;
		case EItem::Shelf:
			if (WallSide <= 1)
			{
				C.Box(X0, Y0, Z, X1, Y0, Z + 18, M.Wood);
				C.Box(X0, Y1, Z, X1, Y1, Z + 18, M.Wood);
			}
			else
			{
				C.Box(X0, Y0, Z, X0, Y1, Z + 18, M.Wood);
				C.Box(X1, Y0, Z, X1, Y1, Z + 18, M.Wood);
			}
			C.Box(X0, Y0, Z + 5, X1, Y1, Z + 5, M.Wood);
			C.Box(X0, Y0, Z + 11, X1, Y1, Z + 11, M.Wood);
			C.Box(X0, Y0, Z + 17, X1, Y1, Z + 17, M.Wood);
			break;
		case EItem::Counter:
			C.Box(X0, Y0, Z, X1, Y1, Z + 9, M.Wood);
			break;
		case EItem::Anvil:
			if (bAlongX) C.Box(X0 + 2, Y0, Z, X1 - 2, Y1, Z + 3, M.Stone);
			else         C.Box(X0, Y0 + 2, Z, X1, Y1 - 2, Z + 3, M.Stone);
			C.Box(X0, Y0, Z + 4, X1, Y1, Z + 6, M.Iron);
			break;
		case EItem::Hay:
			C.Box(X0, Y0, Z, X1, Y1, Z + 7, M.Hay);
			break;
		case EItem::Trough:
			C.Box(X0, Y0, Z, X1, Y1, Z + 4, M.Wood);
			C.Box(X0 + 1, Y0 + 1, Z + 1, X1 - 1, Y1 - 1, Z + 4, 0);
			break;
		case EItem::Altar:
			C.Box(X0, Y0, Z, X1, Y1, Z + 9, M.Stone);
			C.Box(X0, Y0, Z + 10, X1, Y1, Z + 10, M.Cloth);
			break;
		case EItem::Millstone:
		{
			C.Box(X0, Y0, Z, X1, Y1, Z + 3, M.Stone);
			C.Box(X0 + 1, Y0 + 1, Z + 4, X1 - 1, Y1 - 1, Z + 7, M.Stone);
			const int32 CX = (X0 + X1) / 2, CY = (Y0 + Y1) / 2;
			C.Box(CX, CY, Z + 8, CX, CY, Z + 14, M.Wood);
			break;
		}
		case EItem::Sack:
			C.Box(X0, Y0, Z, X1, Y1, Z + 5, M.Cloth);
			break;
		default:   // Crate
			C.Box(X0, Y0, Z, X1, Y1, Z + 5, M.Wood);
			break;
		}
	}

	// Index : R.Key * 256 + rang de l'objet (voir Furnish).
	bool PlaceAgainstWall(FCtx& C, FRoom& R, EItem I, uint32 Index)
	{
		if (!R.IsValid()) return false;
		const FIntPoint Sz = ItemSize(I);
		const int32 First = (int32)(C.Roll(BuildingRule::ItemWallSide, Index) % 4u);
		const int32 Offset = (int32)(C.Roll(BuildingRule::ItemWallOffset, Index) % 6u);
		for (int32 n = 0; n < 4; ++n)
		{
			const int32 Side = (First + n) % 4;
			const bool bSlideY = (Side <= 1);
			const int32 Lo = bSlideY ? R.Y0 : R.X0;
			const int32 Hi = (bSlideY ? R.Y1 : R.X1) - Sz.X + 1;
			if (Hi < Lo) continue;
			const int32 Span = Hi - Lo + 1;
			for (int32 p0 = 0; p0 < Span; p0 += 3)
			{
				const int32 P = Lo + (p0 + Offset) % Span;
				int32 AX0, AY0, AX1, AY1;
				switch (Side)
				{
				case 0:  AX0 = R.X0; AX1 = R.X0 + Sz.Y - 1; AY0 = P; AY1 = P + Sz.X - 1; break;
				case 1:  AX1 = R.X1; AX0 = R.X1 - Sz.Y + 1; AY0 = P; AY1 = P + Sz.X - 1; break;
				case 2:  AY0 = R.Y0; AY1 = R.Y0 + Sz.Y - 1; AX0 = P; AX1 = P + Sz.X - 1; break;
				default: AY1 = R.Y1; AY0 = R.Y1 - Sz.Y + 1; AX0 = P; AX1 = P + Sz.X - 1; break;
				}
				if (!R.Fits(AX0, AY0, AX1, AY1)) continue;
				R.Reserve(FIntRect(AX0, AY0, AX1, AY1));
				EmitItem(C, I, AX0, AY0, AX1, AY1, R.Z, Side);
				return true;
			}
		}
		return false;
	}

	bool FindSpiral(const FRoom& R, int32 W, int32 H, int32& OutX0, int32& OutY0)
	{
		const int32 CX = (R.X0 + R.X1) / 2, CY = (R.Y0 + R.Y1) / 2;
		for (int32 Ring = 0; Ring <= 20; ++Ring)
		{
			for (int32 Dy = -Ring; Dy <= Ring; ++Dy)
			{
				for (int32 Dx = -Ring; Dx <= Ring; ++Dx)
				{
					if (FMath::Max(FMath::Abs(Dx), FMath::Abs(Dy)) != Ring) continue;
					const int32 AX0 = CX + Dx * 3 - W / 2;
					const int32 AY0 = CY + Dy * 3 - H / 2;
					if (R.Fits(AX0, AY0, AX0 + W - 1, AY0 + H - 1))
					{
						OutX0 = AX0;
						OutY0 = AY0;
						return true;
					}
				}
			}
		}
		return false;
	}

	bool PlaceFree(FCtx& C, FRoom& R, EItem I, uint32 Index)
	{
		if (!R.IsValid()) return false;
		const FIntPoint Sz = ItemSize(I);
		const bool bRot = (C.Roll(BuildingRule::ItemRotate, Index) & 1u) != 0;
		const int32 W = bRot ? Sz.Y : Sz.X, H = bRot ? Sz.X : Sz.Y;
		int32 AX0, AY0;
		if (!FindSpiral(R, W, H, AX0, AY0)) return false;
		R.Reserve(FIntRect(AX0, AY0, AX0 + W - 1, AY0 + H - 1));
		EmitItem(C, I, AX0, AY0, AX0 + W - 1, AY0 + H - 1, R.Z, -1);
		return true;
	}

	bool PlaceTableGroup(FCtx& C, FRoom& R, bool bBenches, uint32 Index)
	{
		if (!R.IsValid()) return false;
		const bool bRot = (C.Roll(BuildingRule::TableRotate, Index) & 1u) != 0;
		const int32 TW = bRot ? 9 : 16, TH = bRot ? 16 : 9;
		const int32 Pad = bBenches ? 5 : 0;
		const int32 GW = bRot ? TW + 2 * Pad : TW;
		const int32 GH = bRot ? TH : TH + 2 * Pad;
		int32 GX0, GY0;
		if (!FindSpiral(R, GW, GH, GX0, GY0)) return false;
		R.Reserve(FIntRect(GX0, GY0, GX0 + GW - 1, GY0 + GH - 1));

		const int32 TX0 = GX0 + (bRot ? Pad : 0);
		const int32 TY0 = GY0 + (bRot ? 0 : Pad);
		EmitItem(C, EItem::Table, TX0, TY0, TX0 + TW - 1, TY0 + TH - 1, R.Z, -1);
		if (bBenches)
		{
			if (!bRot)
			{
				EmitItem(C, EItem::Bench, TX0 + 1, GY0, TX0 + TW - 2, GY0 + 2, R.Z, -1);
				EmitItem(C, EItem::Bench, TX0 + 1, GY0 + GH - 3, TX0 + TW - 2, GY0 + GH - 1, R.Z, -1);
			}
			else
			{
				EmitItem(C, EItem::Bench, GX0, TY0 + 1, GX0 + 2, TY0 + TH - 2, R.Z, -1);
				EmitItem(C, EItem::Bench, GX0 + GW - 3, TY0 + 1, GX0 + GW - 1, TY0 + TH - 2, R.Z, -1);
			}
		}
		return true;
	}

	// Les listes sont prises PAR VALEUR : on les ajuste a la richesse sans toucher a l'appelant.
	void Furnish(FCtx& C, FRoom& R, int32 Tables, bool bBenches, TArray<EItem> WallItems, TArray<EItem> FreeItems)
	{
		if (C.B.Wealth < 85)
		{
			// Pauvre : environ 60 % des objets, arrondi au superieur (1 objet reste 1 objet).
			WallItems.SetNum((WallItems.Num() * 3 + 4) / 5);
			FreeItems.SetNum((FreeItems.Num() * 3 + 4) / 5);
		}
		else if (C.B.Wealth >= 170)
		{
			WallItems.Add(EItem::Chest);
			WallItems.Add(EItem::Shelf);
		}
		// Rang de chaque objet dans la piece : tables 0..63, objets contre un mur 64..127, objets libres 128..191.
		// Le tirage d'un objet ne depend que de (piece, rang) : ajouter un objet a une liste ne bouge pas les autres pieces.
		const uint32 Base = R.Key * 256u;
		for (int32 t = 0; t < Tables; ++t) PlaceTableGroup(C, R, bBenches, Base + (uint32)t);
		for (int32 i = 0; i < WallItems.Num(); ++i) PlaceAgainstWall(C, R, WallItems[i], Base + 64u + (uint32)i);
		for (int32 i = 0; i < FreeItems.Num(); ++i) PlaceFree(C, R, FreeItems[i], Base + 128u + (uint32)i);
	}

	// Repere virtuel grand axe (L) / petit axe (S), avec miroirs.
	// Dans ce repere, l'escalier est TOUJOURS au bout L0, cote S1 ; la porte tombe en L1 ou en S0.
	struct FAxes
	{
		bool bLongX = true;
		bool bFlipL = false;
		bool bFlipS = false;
		int32 LSum = 0;   // L0 + L1 : miroir l -> LSum - l
		int32 SSum = 0;

		int32 ML(int32 L) const { return bFlipL ? LSum - L : L; }
		int32 MS(int32 S) const { return bFlipS ? SSum - S : S; }

		FIntRect Rect(int32 La, int32 Sa, int32 Lb, int32 Sb) const
		{
			const int32 A = ML(La), Bv = ML(Lb), Cc = MS(Sa), Dd = MS(Sb);
			const int32 L0 = FMath::Min(A, Bv), L1 = FMath::Max(A, Bv);
			const int32 S0 = FMath::Min(Cc, Dd), S1 = FMath::Max(Cc, Dd);
			return bLongX ? FIntRect(L0, S0, L1, S1) : FIntRect(S0, L0, S1, L1);
		}
	};

	// Faces : 0 = -X, 1 = +X, 2 = -Y, 3 = +Y.
	bool DoorOnLEnd(const FBuildingDesc& B, bool bLongX)
	{
		return bLongX ? (B.Facing <= 1) : (B.Facing >= 2);
	}

	FAxes MakeFrame(const FBuildingDesc& B, bool bLongX, int32 L0, int32 L1, int32 S0, int32 S1)
	{
		FAxes A;
		A.bLongX = bLongX;
		A.LSum = L0 + L1;
		A.SSum = S0 + S1;
		const int32 LMinFace = bLongX ? 0 : 2;
		const int32 SMaxFace = bLongX ? 3 : 1;
		A.bFlipL = (B.Facing == LMinFace);   // porte en L0 reel -> escalier au bout L1 reel
		A.bFlipS = (B.Facing == SMaxFace);   // porte en S1 reel -> escalier cote S0 reel
		return A;
	}

	// Escaliers a double volee : volee A (etages pairs, sens +L) et volee B (impairs, sens -L).
	struct FStairPlan
	{
		bool bValid = false;
		int32 FH = 30;
		int32 NumSteps = 0;
		int32 K0 = 0;
		int32 StartL = 0, EndL = 0;
		int32 SA0 = 0, SA1 = 0, SB0 = 0, SB1 = 0;
		int32 CorridorS0 = 0;
		int32 LastFloor = -1;   // une volee de l'etage f vers f+1 pour f <= LastFloor
	};

	FStairPlan PlanStairs(const FBuildingDesc& B, int32 L0, int32 L1, int32 S0, int32 S1, int32 LastFloor, bool bCentered)
	{
		FStairPlan S;
		constexpr int32 StairW = 9;                     // 90 cm : la capsule fait 84 cm
		S.FH = FMath::Max(B.FloorHeightVox, 2);
		S.NumSteps = FMath::Max(S.FH / 2, 1);           // marches de 20 cm
		const int32 Run = 3 * S.NumSteps;               // giron de 30 cm
		S.K0 = FMath::Max(0, (S.FH - 20) / 2 - 1);      // a partir d'ici, il faut 2 m de passage
		S.StartL = L0 + 2;
		S.EndL = S.StartL + Run - 1;
		const int32 SMid = (S0 + S1) / 2;
		// Centre : sous le faitage, la ou le comble a de la hauteur. Sinon : contre le mur S1.
		S.SA1 = bCentered ? SMid + StairW - 1 : S1;
		S.SA0 = S.SA1 - StairW + 1;
		S.SB1 = S.SA0 - 1;
		S.SB0 = S.SB1 - StairW + 1;
		S.CorridorS0 = S.SB0 - 10;                      // couloir de 1 m devant les volees
		S.LastFloor = LastFloor;
		S.bValid = LastFloor >= 0 && S.EndL + 2 <= L1 && S.CorridorS0 >= S0 + 10 && S.SA1 <= S1;
		return S;
	}

	// Tremie que traverse la volee partant de l'etage f (percee dans le plancher f + 1).
	FIntRect StairHoleRect(const FAxes& Ax, const FStairPlan& S, int32 f)
	{
		const bool bEven = (f % 2) == 0;
		const int32 Sa = bEven ? S.SA0 : S.SB0;
		const int32 Sb = bEven ? S.SA1 : S.SB1;
		return bEven ? Ax.Rect(S.StartL + 3 * S.K0, Sa, S.EndL, Sb)
			: Ax.Rect(S.StartL, Sa, S.EndL - 3 * S.K0, Sb);
	}

	void EmitStairs(FCtx& C, const FAxes& Ax, const FStairPlan& S)
	{
		for (int32 f = 0; f <= S.LastFloor; ++f)
		{
			const bool bEven = (f % 2) == 0;
			const int32 Sa = bEven ? S.SA0 : S.SB0;
			const int32 Sb = bEven ? S.SA1 : S.SB1;
			const int32 Zf = f * S.FH;
			for (int32 k = 0; k < S.NumSteps; ++k)
			{
				const int32 La = bEven ? S.StartL + 3 * k : S.EndL - 3 * k - 2;
				const FIntRect R = Ax.Rect(La, Sa, La + 2, Sb);
				C.Box(R.Min.X, R.Min.Y, Zf + 1, R.Max.X, R.Max.Y, Zf + (k + 1) * 2, C.M.Wood);
			}
			const FIntRect H = StairHoleRect(Ax, S, f);
			FDetailHole Hole;
			Hole.Floor = (int16)(f + 1);
			Hole.X0 = (int16)H.Min.X; Hole.Y0 = (int16)H.Min.Y;
			Hole.X1 = (int16)H.Max.X; Hole.Y1 = (int16)H.Max.Y;
			C.D.Holes.Add(Hole);
		}
	}

	FIntRect DoorZone(const FBuildingDesc& B, int32 CX0, int32 CY0, int32 CX1, int32 CY1)
	{
		const int32 XC = (CX0 + CX1) / 2, YC = (CY0 + CY1) / 2;
		switch (B.Facing)
		{
		case 0:  return FIntRect(CX0, YC - 8, CX0 + 16, YC + 8);
		case 1:  return FIntRect(CX1 - 16, YC - 8, CX1, YC + 8);
		case 2:  return FIntRect(XC - 8, CY0, XC + 8, CY0 + 16);
		default: return FIntRect(XC - 8, CY1 - 16, XC + 8, CY1);
		}
	}

	// ---------- Apparence : type de site x richesse x style x type de batiment ----------
	void ResolveLook(FCtx& C)
	{
		const FBuildingDesc& B = C.B;
		const FSettlementMaterials& M = C.M;
		FBuildingLook& K = C.D.Look;
		const bool bUrban = IsUrbanSettlement(B.SettlementType);
		const bool bCity = (B.SettlementType == ESettlementType::City);
		const int32 Tier = WealthTier(B.Wealth);
		const uint8 Dressed = (Tier == 2) ? M.Ashlar : M.Stone;

		K.Frame = M.Wood;
		K.Infill = M.Plaster;
		K.Trim = M.Wood;
		K.Roof = M.Roof;
		K.Ground = M.Stone;
		K.Upper = M.Plaster;
		K.bTimberGround = false;
		K.bTimberUpper = false;
		K.PlinthVox = 0;

		switch (B.Style)
		{
		case EBuildingStyle::Stone:
			K.Ground = Dressed;
			K.Upper = Dressed;
			K.Trim = Dressed;
			K.Roof = (!bUrban && Tier == 0) ? M.Thatch : M.Slate;
			break;

		case EBuildingStyle::Brick:
			K.Ground = (Tier == 2) ? Dressed : M.Brick;
			K.Upper = M.Brick;
			K.Infill = M.Brick;                 // colombages a briques
			K.bTimberUpper = (Tier < 2);
			K.Trim = (Tier == 2) ? Dressed : M.Wood;
			K.Roof = (!bUrban && Tier == 0) ? M.Thatch : M.Roof;
			break;

		default:   // Timber
			if (Tier == 0)
			{
				// Tout en bois et torchis, sur un soubassement de pierre de 60 cm.
				K.bTimberGround = true;
				K.PlinthVox = 6;
				K.Ground = M.Stone;
				K.bTimberUpper = true;
				K.Infill = M.Daub;
				K.Upper = M.Daub;
				// Les villes ont banni le chaume (incendies) : tuile en ville, meme chez le pauvre.
				K.Roof = bUrban ? M.Roof : M.Thatch;
			}
			else if (Tier == 1)
			{
				K.Ground = M.Stone;
				K.bTimberUpper = true;
				K.Infill = M.Plaster;
				K.Upper = M.Plaster;
				// En ville, une maison sur quatre a fait venir l'ardoise : les toits ne sont pas tous rouges.
				K.Roof = bUrban ? ((C.Roll(BuildingRule::RoofCover) % 4u == 0) ? M.Slate : M.Roof) : ((C.Roll(BuildingRule::RoofCover) % 2u != 0) ? M.Thatch : M.Roof);
			}
			else
			{
				K.Ground = Dressed;
				K.bTimberUpper = !bCity;           // en grande ville, le riche batit tout en pierre
				K.Upper = bCity ? Dressed : M.Plaster;
				K.Infill = M.Plaster;
				K.Trim = Dressed;
				K.Roof = bUrban ? M.Slate : M.Roof;
			}
			break;
		}

		switch (B.Type)
		{
		case EBuildingType::Farm:
			if (B.Style != EBuildingStyle::Stone && !bUrban)
			{
				K.Roof = (Tier == 2) ? M.Roof : M.Thatch;
			}
			break;
		case EBuildingType::Mill:
		case EBuildingType::Workshop:
			// Feu et meules : toujours en pierre.
			K.Ground = Dressed;
			K.Upper = Dressed;
			K.bTimberGround = false;
			K.bTimberUpper = false;
			if (bUrban && K.Roof == M.Thatch) K.Roof = M.Roof;
			break;
		case EBuildingType::Church:
		case EBuildingType::MarketHall:
			K.Ground = bUrban ? M.Ashlar : M.Stone;
			K.Upper = K.Ground;
			K.Trim = K.Ground;
			K.bTimberGround = false;
			K.bTimberUpper = false;
			K.Roof = bCity ? M.Slate : M.Roof;
			break;
		default:
			break;
		}
	}

	// ---------- Maisons, fermes, ateliers, tavernes, moulins ----------
	void BuildHouse(FCtx& C)
	{
		const FBuildingDesc& B = C.B;
		FBuildingDetail& D = C.D;
		const FSettlementMaterials& M = C.M;
		const EBuildingType T = B.Type;
		const int32 SX = B.SizeXY.X, SY = B.SizeXY.Y;
		const int32 FH = FMath::Max(B.FloorHeightVox, 2);
		const bool bLongX = SX >= SY;
		const bool bUrban = IsUrbanSettlement(B.SettlementType);

		D.WallThickness = 2;
		// Couche 1 : un seul corps, qui occupe toute la boite (l'ancienne "boite unique").
		// Reference valable tant qu'on n'ajoute pas d'autre corps (aucun dans cette fonction).
		FBuildingBody& Body = C.AddBody(0, 0, SX - 1, SY - 1, B.Floors, EBodyRole::Main);
		Body.bRidgeAlongX = BuildingRidgeAlongX(B);
		// Croupe : surtout a la campagne ; la ville aligne ses pignons.
		Body.Roof = (C.PerMille(BuildingRule::RoofShape) < (bUrban ? 100u : 350u)) ? ERoofStyle::Hip : ERoofStyle::Gable;
		// Debords : 30 cm cote egouts, 20 cm en rive de pignon (le toit depasse aussi du pignon).
		const int16 Eave = 3, Verge = (Body.Roof == ERoofStyle::Hip) ? 3 : 2;
		if (Body.bRidgeAlongX) { Body.InY0 = Body.InY1 = Eave; Body.InX0 = Body.InX1 = Verge; }
		else                   { Body.InX0 = Body.InX1 = Eave; Body.InY0 = Body.InY1 = Verge; }
		ResolveLook(C);

		// Encorbellement : marque urbaine, uniquement sur des etages a pans de bois.
		// Chaque etage avance sur la rue : 30 ou 40 cm par niveau.
		const uint32 JettyPerMille = bUrban ? 800u : 250u;
		if (B.Floors >= 2 && D.Look.bTimberUpper && T != EBuildingType::Farm && C.PerMille(BuildingRule::JettyPresence) < JettyPerMille)
		{
			Body.JettyFace = (int8)B.Facing;
			Body.JettyDepth = (int16)(3 + (C.Roll(BuildingRule::JettyDepth) & 1u));
		}
		D.Framing = (EFramingStyle)(C.Roll(BuildingRule::FramingMotif) % 3u);

		// ---- Fenetres : un rythme par maison ----
		{
			const int32 Tier = WealthTier(B.Wealth);
			if (D.Look.bTimberUpper || D.Look.bTimberGround)
			{
				// Calees entre deux poteaux (panneaux de 16 vox, poteaux de 2) : la baie ne coupe pas le bois.
				D.WinPeriod = (Tier == 0 || (C.Roll(BuildingRule::WinPeriod) % 3u) == 0) ? 32 : 16;
				D.WinWidth = (Tier == 2) ? 8 : 6;
				const int32 Start = (Tier == 2) ? 5 : 6;   // premier vox de la baie dans le panneau
				D.WinPhase = (int16)(D.WinPeriod - Start);
			}
			else
			{
				D.WinPeriod = (int16)((Tier == 0) ? 24 + (int32)(C.Roll(BuildingRule::WinPeriod) % 9u) : (Tier == 1 ? 17 + (int32)(C.Roll(BuildingRule::WinPeriod) % 6u) : 15 + (int32)(C.Roll(BuildingRule::WinPeriod) % 4u)));
				D.WinWidth = (Tier == 2) ? 9 : (Tier == 1 ? 7 : 5);
				D.WinPhase = (int16)(C.Roll(BuildingRule::WinPhase) % (uint32)D.WinPeriod);
				D.bShutters = (Tier <= 1) && (C.Roll(BuildingRule::Shutters) % 3u) != 0;
			}
			D.bMullion = (Tier == 2) && D.WinWidth >= 8;
			D.WinSkipPerMille = (uint8)((Tier == 0) ? 380 : (Tier == 1 ? 180 : 60));
		}

		int32 X0, Y0, X1, Y1;
		BodyWallRect(Body, 0, X0, Y0, X1, Y1);
		const int32 Tk = D.WallThickness;
		const int32 CX0 = X0 + Tk, CY0 = Y0 + Tk, CX1 = X1 - Tk, CY1 = Y1 - Tk;
		if (CX1 - CX0 < 20 || CY1 - CY0 < 20) return;   // trop petit : coque seule (deja habillee)

		const int32 L0 = bLongX ? CX0 : CY0, L1 = bLongX ? CX1 : CY1;
		const int32 S0 = bLongX ? CY0 : CX0, S1 = bLongX ? CY1 : CX1;
		const FAxes Ax = MakeFrame(B, bLongX, L0, L1, S0, S1);
		const bool bDoorOnL = DoorOnLEnd(B, bLongX);
		const int32 SMid = (S0 + S1) / 2;
		const int32 LMid = (L0 + L1) / 2;
		const int32 Len = L1 - L0 + 1;
		const int32 WallTopLZ = B.Floors * FH;
		const FIntRect DoorRect = DoorZone(B, CX0, CY0, CX1, CY1);

		// ---- 1) Escaliers (et comble, si la hauteur sous toit le permet) ----
		bool bAttic = false;
		FStairPlan Stairs;
		const bool bRidgeAlongL = (Body.bRidgeAlongX == bLongX);
		if (Body.Roof == ERoofStyle::Gable && bRidgeAlongL)
		{
			Stairs = PlanStairs(B, L0, L1, S0, S1, B.Floors - 1, true);
			if (Stairs.bValid)
			{
				// Hauteur libre au-dessus de la tremie du comble : Surf - 3 (toit de 3 vox) >= 20 vox.
				const FIntRect H = StairHoleRect(Ax, Stairs, B.Floors - 1);
				const int32 Worst = FMath::Min(
					FMath::Min(BodyRoofSurf(Body, H.Min.X, H.Min.Y), BodyRoofSurf(Body, H.Max.X, H.Min.Y)),
					FMath::Min(BodyRoofSurf(Body, H.Min.X, H.Max.Y), BodyRoofSurf(Body, H.Max.X, H.Max.Y)));
				bAttic = Worst >= 23;
			}
		}
		if (!bAttic)
		{
			Stairs = PlanStairs(B, L0, L1, S0, S1, B.Floors - 2, false);
		}
		const FIntRect StairReserve = Stairs.bValid
			? Ax.Rect(Stairs.StartL - 10, Stairs.CorridorS0, Stairs.EndL + 10, S1) : NoRect;
		if (Stairs.bValid)
		{
			EmitStairs(C, Ax, Stairs);
		}

		// ---- 2) Cheminee, au bout L1 (oppose a l'escalier) ----
		int32 Sc = 0;
		{
			const int32 Cands[2] = { bDoorOnL ? S0 + 4 : SMid, S0 + 4 };
			for (const int32 Cand : Cands)
			{
				if (Cand - 4 < S0 || Cand + 3 > S1) continue;   // le conduit lui-meme : Cand-4 .. Cand+3
				const FIntRect Full = Ax.Rect(L1 - 10, Cand - 5, L1, Cand + 4);   // conduit + atre + marge
				if (RectsOverlap(Full, StairReserve, 0) || RectsOverlap(Full, DoorRect, 0)) continue;
				Sc = Cand;
				D.bHasChimney = true;
				break;
			}
		}
		const FIntRect ChimReserve0 = D.bHasChimney ? Ax.Rect(L1 - 18, Sc - 5, L1, Sc + 4) : NoRect;
		const FIntRect ChimReserveUp = D.bHasChimney ? Ax.Rect(L1 - 8, Sc - 5, L1, Sc + 4) : NoRect;
		if (D.bHasChimney)
		{
			const FIntRect Ch = Ax.Rect(L1 - 7, Sc - 4, L1, Sc + 3);
			D.ChimX0 = (int16)Ch.Min.X; D.ChimY0 = (int16)Ch.Min.Y;
			D.ChimX1 = (int16)Ch.Max.X; D.ChimY1 = (int16)Ch.Max.Y;
			// Sommet : 6 vox au-dessus du point de toit le PLUS HAUT de son emprise.
			const int32 RoofMax = FMath::Max(
				FMath::Max(BodyRoofSurf(Body, Ch.Min.X, Ch.Min.Y), BodyRoofSurf(Body, Ch.Max.X, Ch.Min.Y)),
				FMath::Max(BodyRoofSurf(Body, Ch.Min.X, Ch.Max.Y), BodyRoofSurf(Body, Ch.Max.X, Ch.Max.Y)));
			const int32 TopLZ = FSettlementPlan::GetTopZ(B) - B.BaseZ;
			D.ChimTopLZ = (int16)FMath::Min(WallTopLZ + RoofMax + FSettlementPlan::ChimneyExtraVox, TopLZ);

			const FIntRect Fire = Ax.Rect(L1 - 7, Sc - 3, L1 - 2, Sc + 2);
			C.Box(Fire.Min.X, Fire.Min.Y, 1, Fire.Max.X, Fire.Max.Y, 8, 0);                    // foyer (vide)
			const FIntRect Hearth = Ax.Rect(L1 - 10, Sc - 4, L1 - 8, Sc + 3);
			C.Box(Hearth.Min.X, Hearth.Min.Y, 0, Hearth.Max.X, Hearth.Max.Y, 0, M.Stone);     // atre
		}

		// ---- 3) Echoppe : baie au RDC sur rue, d'un cote de la porte, comptoir derriere ----
		FIntRect ShopReserve = NoRect;
		if (B.IdentityFlags & BuildingIdFlags::ShopFront)
		{
			const bool bXSide = B.Facing <= 1;
			const int32 FLen = bXSide ? (Y1 - Y0 + 1) : (X1 - X0 + 1);
			// Porte : |2*Along - (FLen-1)| <= 12  <=>  Along dans [DoorLo, DoorHi].
			const int32 DoorLo = (FLen - 12) / 2;
			const int32 DoorHi = (FLen + 11) / 2;
			const int32 Spans[2][2] = { { Tk + 3, DoorLo - 4 }, { DoorHi + 4, FLen - 1 - Tk - 3 } };

			auto CounterRect = [&](int32 A0, int32 A1) -> FIntRect
			{
				switch (B.Facing)
				{
				case 0:  return FIntRect(X0 + Tk, Y0 + A0, X0 + Tk + 3, Y0 + A1);
				case 1:  return FIntRect(X1 - Tk - 3, Y0 + A0, X1 - Tk, Y0 + A1);
				case 2:  return FIntRect(X0 + A0, Y0 + Tk, X0 + A1, Y0 + Tk + 3);
				default: return FIntRect(X0 + A0, Y1 - Tk - 3, X0 + A1, Y1 - Tk);
				}
			};

			for (int32 i = 0; i < 2; ++i)
			{
				const int32 SpanA = Spans[i][0], SpanB = Spans[i][1];
				if (SpanB - SpanA < 9) continue;   // moins d'un metre : pas une echoppe
				const FIntRect Ctr = CounterRect(SpanA, SpanB);
				if (RectsOverlap(Ctr, StairReserve, 2) || RectsOverlap(Ctr, ChimReserve0, 2)) continue;
				D.ShopFrom = (int16)SpanA;
				D.ShopTo = (int16)SpanB;
				C.Box(Ctr.Min.X, Ctr.Min.Y, 1, Ctr.Max.X, Ctr.Max.Y, 8, M.Wood);   // comptoir au niveau de l'etal
				ShopReserve = FIntRect(Ctr.Min.X - 5, Ctr.Min.Y - 5, Ctr.Max.X + 5, Ctr.Max.Y + 5);
				break;
			}
		}

		// ---- 4) Cloison : grande salle cote cheminee (L1), arriere-salle cote escalier (L0) ----
		// Part de la grande salle, en pour cent. (Len * Pct + 50) / 100 = arrondi au plus proche, en entiers.
		int32 HallPct = 45;
		if (T == EBuildingType::Tavern) HallPct = 65;
		if (T == EBuildingType::Farm)   HallPct = 50;
		int32 P = L1 - (Len * HallPct + 50) / 100;
		if (!bDoorOnL && FMath::Abs(P - LMid) < 12)
		{
			P = LMid - 12;   // porte sur le long pan : la cloison ne doit pas tomber dans l'entree
		}
		P = FMath::Clamp(P, L0 + 16, L1 - 16);
		const int32 PartS1 = Stairs.bValid ? Stairs.CorridorS0 - 1 : S1;
		const bool bWall = Len >= 50 && PartS1 - S0 >= 16;
		if (bWall)
		{
			const int32 Fa = Ax.MS(S0), Fb = Ax.MS(PartS1);
			const int32 Da = Ax.MS(S0 + 2), Db = Ax.MS(S0 + 12);
			for (int32 f = 0; f < B.Floors; ++f)
			{
				FDetailWall W;
				W.Floor = (int16)f;
				W.Axis = bLongX ? 0 : 1;
				W.Pos = (int16)Ax.ML(P);
				W.From = (int16)FMath::Min(Fa, Fb);
				W.To = (int16)FMath::Max(Fa, Fb);
				W.DoorFrom = (int16)FMath::Min(Da, Db);
				W.DoorTo = (int16)FMath::Max(Da, Db);
				D.Walls.Add(W);
			}
		}

		// Slot : 0 = grande salle, 1 = arriere-salle. Le comble prend le slot 2.
		auto MakeRoom = [&](int32 Fl, int32 Slot, int32 La, int32 Lb) -> FRoom
		{
			FRoom R;
			R.Floor = Fl;
			R.Key = (uint32)Fl * 8u + (uint32)Slot;
			R.Z = Fl * FH + 1;
			const FIntRect Rr = Ax.Rect(La, S0, Lb, S1);
			R.X0 = Rr.Min.X; R.Y0 = Rr.Min.Y; R.X1 = Rr.Max.X; R.Y1 = Rr.Max.Y;
			R.Reserve(StairReserve);
			R.Reserve(Fl == 0 ? ChimReserve0 : ChimReserveUp);
			if (bWall) R.Reserve(Ax.Rect(P - 10, S0, P + 10, S0 + 14));   // passage de la porte de cloison
			if (Fl == 0)
			{
				R.Reserve(DoorRect);
				R.Reserve(ShopReserve);
			}
			return R;
		};

		// ---- 5) Mobilier ----
		using IA = TArray<EItem>;
		for (int32 f = 0; f < B.Floors; ++f)
		{
			FRoom Hall = bWall ? MakeRoom(f, 0, P + 1, L1) : MakeRoom(f, 0, L0, L1);
			FRoom Back = bWall ? MakeRoom(f, 1, L0, P - 1) : FRoom();

			if (f == 0)
			{
				switch (T)
				{
				case EBuildingType::Tavern:
					Furnish(C, Hall, 3, true, IA{ EItem::Counter, EItem::Barrel, EItem::Barrel, EItem::Barrel, EItem::Shelf }, IA{});
					Furnish(C, Back, 1, false, IA{ EItem::Shelf, EItem::Shelf, EItem::Barrel, EItem::Sack, EItem::Sack }, IA{});
					break;
				case EBuildingType::Workshop:
					Furnish(C, Hall, 1, true, IA{ EItem::Shelf, EItem::Chest }, IA{});
					Furnish(C, Back, 1, false, IA{ EItem::Anvil, EItem::Shelf, EItem::Shelf, EItem::Crate, EItem::Crate, EItem::Barrel }, IA{});
					break;
				case EBuildingType::Farm:
					Furnish(C, Hall, 1, true, IA{ EItem::Bed, EItem::Bed, EItem::Chest, EItem::Shelf }, IA{});
					Furnish(C, Back, 0, false, IA{ EItem::Hay, EItem::Hay, EItem::Hay, EItem::Hay, EItem::Trough }, IA{ EItem::Hay, EItem::Hay });
					break;
				case EBuildingType::Mill:
					Furnish(C, Hall, 1, false, IA{ EItem::Barrel, EItem::Sack, EItem::Sack }, IA{});
					Furnish(C, Back, 0, false, IA{ EItem::Sack, EItem::Sack, EItem::Sack, EItem::Sack, EItem::Crate, EItem::Crate }, IA{ EItem::Millstone });
					break;
				default:   // House
					Furnish(C, Hall, 1, true, IA{ EItem::Shelf, EItem::Barrel, EItem::Chest }, IA{});
					Furnish(C, Back, 0, false, IA{ EItem::Barrel, EItem::Barrel, EItem::Crate, EItem::Shelf, EItem::Crate, EItem::Sack }, IA{});
					break;
				}
			}
			else
			{
				const bool bInn = (T == EBuildingType::Tavern);
				Furnish(C, Hall, 0, false, bInn ? IA{ EItem::Bed, EItem::Bed, EItem::Bed, EItem::Chest } : IA{ EItem::Bed, EItem::Chest, EItem::Shelf }, IA{});
				Furnish(C, Back, 0, false, bInn ? IA{ EItem::Bed, EItem::Bed, EItem::Chest } : IA{ EItem::Bed, EItem::Chest }, IA{});
			}
		}

		// ---- 6) Comble : la bande ou la hauteur libre depasse 2 m ----
		if (bAttic && Stairs.bValid)
		{
			const int32 SizeS = bLongX ? SY : SX;
			const int32 Sa = FMath::Max(S0, 23);
			const int32 Sb = FMath::Min(S1, SizeS - 24);
			if (Sb - Sa >= 6)
			{
				FRoom A;
				A.Floor = B.Floors;
				A.Key = (uint32)B.Floors * 8u + 2u;
				A.Z = B.Floors * FH + 1;
				const FIntRect Rr = bLongX ? FIntRect(L0 + 10, Sa, L1 - 10, Sb) : FIntRect(Sa, L0 + 10, Sb, L1 - 10);
				A.X0 = Rr.Min.X; A.Y0 = Rr.Min.Y; A.X1 = Rr.Max.X; A.Y1 = Rr.Max.Y;
				A.Reserve(StairReserve);
				A.Reserve(ChimReserveUp);
				if (B.Wealth >= 170)
				{
					Furnish(C, A, 0, false, IA{ EItem::Bed, EItem::Bed }, IA{ EItem::Crate });   // chambre de domestiques
				}
				else
				{
					Furnish(C, A, 0, false, IA{}, IA{ EItem::Crate, EItem::Barrel, EItem::Sack, EItem::Crate });
				}
			}
		}
	}

	// ---------- Eglise ----------
	void BuildChurch(FCtx& C)
	{
		const FBuildingDesc& B = C.B;
		FBuildingDetail& D = C.D;
		const FSettlementMaterials& M = C.M;
		const int32 SX = B.SizeXY.X, SY = B.SizeXY.Y;
		const bool bLongX = SX >= SY;

		D.WallThickness = 6;
		// Couche 1 : la nef, un seul corps sur toute la boite (le clocher est un batiment Tower a part).
		FBuildingBody& Nave = C.AddBody(0, 0, SX - 1, SY - 1, B.Floors, EBodyRole::Main);
		Nave.bButtresses = true;
		Nave.Roof = ERoofStyle::Gable;
		Nave.bRidgeAlongX = BuildingRidgeAlongX(B);
		if (Nave.bRidgeAlongX) { Nave.InY0 = Nave.InY1 = 6; }   // contreforts le long des egouts
		else                   { Nave.InX0 = Nave.InX1 = 6; }
		ResolveLook(C);

		int32 X0, Y0, X1, Y1;
		BodyWallRect(Nave, 0, X0, Y0, X1, Y1);
		const int32 Tk = D.WallThickness;
		const int32 CX0 = X0 + Tk, CY0 = Y0 + Tk, CX1 = X1 - Tk, CY1 = Y1 - Tk;
		if (CX1 - CX0 < 30 || CY1 - CY0 < 20) return;

		FAxes Ax;
		Ax.bLongX = bLongX;
		const int32 L0 = bLongX ? CX0 : CY0, L1 = bLongX ? CX1 : CY1;
		const int32 S0 = bLongX ? CY0 : CX0, S1 = bLongX ? CY1 : CX1;
		const int32 SMid = (S0 + S1) / 2;
		const int32 Len = L1 - L0 + 1;

		const bool bDoorAtL1 = bLongX ? (B.Facing == 1) : (B.Facing == 3);
		const int32 ChoirLen = FMath::Max(Len / 5, 16);
		const int32 ChA = bDoorAtL1 ? L0 : L1 - ChoirLen + 1;
		const int32 ChB = bDoorAtL1 ? L0 + ChoirLen - 1 : L1;
		const FIntRect Platform = Ax.Rect(ChA, S0, ChB, S1);
		C.Box(Platform.Min.X, Platform.Min.Y, 1, Platform.Max.X, Platform.Max.Y, 3, M.Stone);

		const int32 AltarFar = bDoorAtL1 ? L0 + 4 : L1 - 4;
		const int32 AltarNear = bDoorAtL1 ? L0 + 11 : L1 - 11;
		const FIntRect Alt = Ax.Rect(AltarNear, SMid - 8, AltarFar, SMid + 7);
		EmitItem(C, EItem::Altar, Alt.Min.X, Alt.Min.Y, Alt.Max.X, Alt.Max.Y, 4, -1);

		const int32 RowStart = bDoorAtL1 ? L1 - 20 : L0 + 20;
		const int32 RowEnd = bDoorAtL1 ? ChB + 10 : ChA - 10;
		const int32 Dir = bDoorAtL1 ? -1 : 1;
		for (int32 L = RowStart; Dir > 0 ? (L + 2 <= RowEnd) : (L - 2 >= RowEnd); L += 12 * Dir)
		{
			const FIntRect BL = Ax.Rect(L, S0 + 3, L + 2 * Dir, SMid - 9);
			const FIntRect BR = Ax.Rect(L, SMid + 8, L + 2 * Dir, S1 - 3);
			if (RectValid(BL)) EmitItem(C, EItem::Bench, BL.Min.X, BL.Min.Y, BL.Max.X, BL.Max.Y, 1, -1);
			if (RectValid(BR)) EmitItem(C, EItem::Bench, BR.Min.X, BR.Min.Y, BR.Max.X, BR.Max.Y, 1, -1);
		}
	}

	// ---------- Donjon ----------
	void BuildKeep(FCtx& C)
	{
		const FBuildingDesc& B = C.B;
		FBuildingDetail& D = C.D;
		const int32 SX = B.SizeXY.X, SY = B.SizeXY.Y;
		const int32 FH = FMath::Max(B.FloorHeightVox, 2);
		D.WallThickness = 12;
		// Aucun corps : le donjon est rendu par VoxTower (terrasse crenelee, pas de toit).
		ResolveLook(C);

		const int32 Tk = D.WallThickness;
		const int32 CX0 = Tk, CY0 = Tk, CX1 = SX - 1 - Tk, CY1 = SY - 1 - Tk;
		if (CX1 - CX0 < 40 || CY1 - CY0 < 40) return;
		const bool bLongX = (CX1 - CX0) >= (CY1 - CY0);
		const int32 L0 = bLongX ? CX0 : CY0, L1 = bLongX ? CX1 : CY1;
		const int32 S0 = bLongX ? CY0 : CX0, S1 = bLongX ? CY1 : CX1;
		const FAxes Ax = MakeFrame(B, bLongX, L0, L1, S0, S1);   // escalier loin de la porte

		const FStairPlan Stairs = PlanStairs(B, L0, L1, S0, S1, B.Floors - 1, false);   // jusqu'a la terrasse
		if (Stairs.bValid)
		{
			EmitStairs(C, Ax, Stairs);
		}
		const FIntRect StairReserve = Stairs.bValid
			? Ax.Rect(Stairs.StartL - 10, Stairs.CorridorS0, Stairs.EndL + 10, S1) : NoRect;
		const FIntRect DoorRect = DoorZone(B, CX0, CY0, CX1, CY1);

		using IA = TArray<EItem>;
		for (int32 f = 0; f < B.Floors; ++f)
		{
			FRoom R;
			R.Floor = f;
			R.Key = (uint32)f * 8u;
			R.Z = f * FH + 1;
			R.X0 = CX0; R.Y0 = CY0; R.X1 = CX1; R.Y1 = CY1;
			R.Reserve(StairReserve);
			if (f == 0) R.Reserve(DoorRect);

			switch (f)
			{
			case 0:  Furnish(C, R, 0, false, IA{ EItem::Barrel, EItem::Barrel, EItem::Barrel, EItem::Barrel, EItem::Crate, EItem::Crate, EItem::Sack, EItem::Sack }, IA{}); break;
			case 1:  Furnish(C, R, 2, true, IA{ EItem::Shelf, EItem::Shelf, EItem::Chest }, IA{}); break;
			case 2:  Furnish(C, R, 0, false, IA{ EItem::Bed, EItem::Bed, EItem::Chest, EItem::Chest, EItem::Shelf }, IA{}); break;
			default: Furnish(C, R, 0, false, IA{ EItem::Shelf, EItem::Shelf, EItem::Shelf, EItem::Crate, EItem::Crate }, IA{}); break;
			}
		}
	}

	// ---------- Halle ----------
	void BuildHall(FCtx& C)
	{
		const FBuildingDesc& B = C.B;
		// Couche 1 : un seul corps, toit a croupe sur toute la boite, sans retrait (les poteaux sont au bord).
		FBuildingBody& HallBody = C.AddBody(0, 0, B.SizeXY.X - 1, B.SizeXY.Y - 1, B.Floors, EBodyRole::Main);
		HallBody.Roof = ERoofStyle::Hip;
		HallBody.bRidgeAlongX = BuildingRidgeAlongX(B);
		ResolveLook(C);
		FRoom R;
		R.Floor = 0;
		R.Z = 1;
		R.X0 = 6; R.Y0 = 6; R.X1 = B.SizeXY.X - 7; R.Y1 = B.SizeXY.Y - 7;
		Furnish(C, R, 4, false, TArray<EItem>{}, TArray<EItem>{ EItem::Crate, EItem::Crate, EItem::Sack, EItem::Sack, EItem::Sack, EItem::Barrel });
	}
}

FBuildingDetailPtr BuildBuildingDetail(const FBuildingDesc& B, const FSettlementMaterials& M)
{
	TSharedRef<FBuildingDetail, ESPMode::ThreadSafe> D = MakeShared<FBuildingDetail, ESPMode::ThreadSafe>();
	FCtx C(B, M, *D);

	switch (B.Type)
	{
	case EBuildingType::WallSegment:
	case EBuildingType::Gatehouse:
	case EBuildingType::Tower:
		break;   // coque seule (VoxWall / VoxTower lisent directement les materiaux)
	case EBuildingType::Keep:
		BuildKeep(C);
		break;
	case EBuildingType::Church:
		BuildChurch(C);
		break;
	case EBuildingType::MarketHall:
		BuildHall(C);
		break;
	default:
		BuildHouse(C);
		break;
	}

	// Regles des corps, verifiees en developpement (ensure : un message, une fois, sans arreter le jeu).
	// Un corps hors de la boite ou plus haut que GetTopZ serait coupe SANS AUCUN message :
	// ApplyToVolume, MaterialAt, IntersectsBox et RegenerateVoxelBox s'arretent tous a la boite du desc.
	{
		const int32 FH = FMath::Max(B.FloorHeightVox, 1);
		const int32 TopLZ = FSettlementPlan::GetTopZ(B) - B.BaseZ;
		for (const FBuildingBody& Body : D->Bodies)
		{
			ensureMsgf(Body.X0 >= 0 && Body.Y0 >= 0 && Body.X1 < B.SizeXY.X && Body.Y1 < B.SizeXY.Y && Body.X0 <= Body.X1 && Body.Y0 <= Body.Y1,
				TEXT("Batiment %d : corps (%d,%d)-(%d,%d) hors de la boite %dx%d"), B.Id, Body.X0, Body.Y0, Body.X1, Body.Y1, B.SizeXY.X, B.SizeXY.Y);
			ensureMsgf(Body.Floors * FH + BodyRoofRise(Body) <= TopLZ,
				TEXT("Batiment %d : faitage d'un corps a %d vox, au-dessus de GetTopZ (%d vox) : il serait coupe"),
				B.Id, Body.Floors * FH + BodyRoofRise(Body), TopLZ);
		}
	}
	return D;
}
