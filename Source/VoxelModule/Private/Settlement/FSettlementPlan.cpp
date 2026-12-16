#include "Settlement/FSettlementPlan.h"

#include "VoxelMath.h"
#include "DrawDebugHelpers.h"
#include "UObject/Class.h"
#include "Async/ParallelFor.h"
#include "HAL/PlatformTime.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "Misc/Crc.h"
#include "Algo/Reverse.h"

namespace
{
	FORCEINLINE int32 CeilDivInt(int32 A, int32 B)
	{
		return -FloorDivInt(-A, B);
	}

	// Creneaux alignes sur le MONDE : continus d'un segment de rempart a l'autre.
	FORCEINLINE bool Merlon(int32 GX, int32 GY)
	{
		return ((FloorDivInt(GX, 8) + FloorDivInt(GY, 8)) & 1) == 0;
	}

	// ---------- Remparts et portes (identiques d'une ville a l'autre : ouvrage militaire) ----------
	bool VoxWall(const FBuildingDesc& B, const FSettlementMaterials& M,
		int32 GX, int32 GY, int32 LX, int32 LY, int32 LZ, int32 WallTop, bool bCoarse, uint8& Out)
	{
		if (B.Type == EBuildingType::Gatehouse && !bCoarse)
		{
			// Passage de 3 m x 4 m, selon l'axe de la route.
			const bool bAlongX = B.Facing <= 1;
			const int32 Across = bAlongX ? LY : LX;
			const int32 AcrossLen = bAlongX ? B.SizeXY.Y : B.SizeXY.X;
			if (FMath::Abs(2 * Across - (AcrossLen - 1)) <= 30 && LZ < 40)
			{
				Out = (LZ == 0) ? M.Cobble : 0;
				return true;
			}
		}
		if (LZ < WallTop)
		{
			Out = M.Stone;
			return true;
		}
		Out = (bCoarse || Merlon(GX, GY)) ? M.Stone : 0;
		return true;
	}

	// ---------- Tours et donjon ----------
	bool VoxTower(const FBuildingDesc& B, const FBuildingDetail& D, const FSettlementMaterials& M,
		int32 GX, int32 GY, int32 LX, int32 LY, int32 LZ, int32 FH, int32 WallTop, bool bCoarse, uint8& Out)
	{
		const bool bKeep = (B.Type == EBuildingType::Keep);
		const int32 T = bKeep ? 12 : 6;
		const int32 SX = B.SizeXY.X, SY = B.SizeXY.Y;
		const bool X0 = LX < T, X1 = LX >= SX - T, Y0 = LY < T, Y1 = LY >= SY - T;
		const bool bPerim = X0 || X1 || Y0 || Y1;

		if (LZ < WallTop)
		{
			if (bCoarse)
			{
				Out = M.Stone;
				return true;
			}
			if (bPerim)
			{
				const bool bXSide = X0 || X1;
				const bool bCorner = bXSide && (Y0 || Y1);
				const int32 Along = bXSide ? LY : LX;
				const int32 Len = bXSide ? SY : SX;
				const bool bFacingSide = (B.Facing == 0 && X0) || (B.Facing == 1 && X1) || (B.Facing == 2 && Y0) || (B.Facing == 3 && Y1);
				if (bKeep && bFacingSide && !bCorner && LZ >= 1 && LZ < 26 && FMath::Abs(2 * Along - (Len - 1)) <= 12)
				{
					Out = 0;   // porte
					return true;
				}
				const int32 InF = LZ % FH;
				if (!bCorner && InF >= 12 && InF < 22 && (Along % 20) < 2 && Along > T && Along < Len - T)
				{
					Out = 0;   // meurtrieres
					return true;
				}
				Out = M.Stone;
				return true;
			}
			if (LZ % FH == 0)
			{
				const int32 Floor = LZ / FH;
				Out = DetailInHole(D, Floor, LX, LY) ? 0 : (Floor == 0 ? M.Cobble : M.Wood);
				return true;
			}
			Out = 0;
			return true;
		}

		const int32 R = LZ - WallTop;
		if (R == 0)
		{
			Out = DetailInHole(D, B.Floors, LX, LY) ? 0 : M.Stone;   // terrasse (tremie de l'escalier)
			return true;
		}
		Out = (bPerim && (bCoarse || Merlon(GX, GY))) ? M.Stone : 0;
		return true;
	}

	// Pan de bois : le voxel (Along, InF) d'un etage de hauteur FH est-il du bois ?
	// Poteaux et sablieres de 2 vox ; Posts = colombage serre (poteaux tous les 80 cm),
	// Braces / Cross = panneaux de 1,6 m a echarpes ou croix de Saint-Andre, d'epaisseur 2.
	bool TimberWood(const FBuildingDetail& D, int32 Along, int32 InF, int32 FH)
	{
		const int32 Panel = (D.Framing == EFramingStyle::Posts) ? 8 : 16;
		const int32 PIn = Along % Panel;
		if (PIn <= 1 || InF < 2 || InF >= FH - 2) return true;
		if (D.Framing == EFramingStyle::Posts) return false;
		const int32 Diag = 2 + (InF * (Panel - 5)) / FMath::Max(FH, 1);   // 2 .. Panel-3
		const bool bFlip = ((Along / Panel) & 1) != 0;
		const int32 Q = bFlip ? (Panel + 1 - PIn) : PIn;                    // miroir dans [2, Panel-1]
		if (Q == Diag || Q == Diag + 1) return true;
		if (D.Framing == EFramingStyle::Cross)
		{
			const int32 Q2 = Panel + 1 - Q;
			return Q2 == Diag || Q2 == Diag + 1;
		}
		return false;
	}

	// ---------- Maisons, eglise, halle : tout passe par D.Look ----------
	// La geometrie (murs, encorbellement, toit) vient du CORPS qui couvre (LX, LY) ; l'apparence, de D.
	bool VoxHouse(const FBuildingDesc& B, const FBuildingDetail& D, const FSettlementMaterials& M,
		int32 LX, int32 LY, int32 LZ, int32 FH, bool bCoarse, uint8& Out)
	{
		const FBuildingLook& K = D.Look;
		const int32 SX = B.SizeXY.X, SY = B.SizeXY.Y;
		const bool bChurch = (B.Type == EBuildingType::Church);
		const bool bHall = (B.Type == EBuildingType::MarketHall);
		const int32 T = D.WallThickness;
		const int32 Tier = WealthTier(B.Wealth);

		// Cheminee : traverse planchers, cloisons et toit.
		if (D.bHasChimney && LX >= D.ChimX0 && LX <= D.ChimX1 && LY >= D.ChimY0 && LY <= D.ChimY1 && LZ <= D.ChimTopLZ)
		{
			Out = M.Brick;
			return true;
		}

		// Couche 1 : le corps qui decide ici. Aucun : rien de bati a cet endroit de la boite (air).
		const FBuildingBody* BodyPtr = DetailBodyAt(D, LX, LY);
		if (!BodyPtr)
		{
			Out = 0;
			return true;
		}
		const FBuildingBody& Body = *BodyPtr;
		const int32 WallTop = Body.Floors * FH;   // haut des murs DE CE CORPS

		if (LZ < WallTop)
		{
			const int32 Floor = LZ / FH;
			const int32 InF = LZ - Floor * FH;
			int32 X0, Y0, X1, Y1;
			BodyWallRect(Body, Floor, X0, Y0, X1, Y1);
			const bool bInRect = LX >= X0 && LX <= X1 && LY >= Y0 && LY <= Y1;

			if (!bInRect)
			{
				// Contreforts, dans la bande de retrait des cotes d'egout.
				if (Body.bButtresses && LZ < WallTop - 10)
				{
					const bool bBand = Body.bRidgeAlongX ? (LY < Y0 || LY > Y1) : (LX < X0 || LX > X1);
					const int32 Along = Body.bRidgeAlongX ? LX : LY;
					if (bBand && ((Along + 20) % 40) < 4)
					{
						Out = K.Ground;
						return true;
					}
				}
				// Poteaux sous l'encorbellement.
				if (Floor == 0 && Body.JettyFace >= 0)
				{
					int32 UX0, UY0, UX1, UY1;
					BodyWallRect(Body, 1, UX0, UY0, UX1, UY1);
					const bool bUnder = LX >= UX0 && LX <= UX1 && LY >= UY0 && LY <= UY1;
					const bool bNearCornerX = LX <= UX0 + 1 || LX >= UX1 - 1;
					const bool bNearCornerY = LY <= UY0 + 1 || LY >= UY1 - 1;
					const bool bPost = (Body.JettyFace <= 1) ? bNearCornerY : bNearCornerX;
					if (bUnder && bPost)
					{
						Out = K.Frame;
						return true;
					}
				}
				Out = 0;
				return true;
			}

			if (bHall)
			{
				if (LZ == 0) { Out = M.Cobble; return true; }
				const bool bPostX = (LX % 40) < 4 || LX >= SX - 4;
				const bool bPostY = (LY % 40) < 4 || LY >= SY - 4;
				Out = (bPostX && bPostY) ? K.Frame : 0;
				return true;
			}

			const bool bTimberHere = (Floor == 0) ? K.bTimberGround : K.bTimberUpper;
			const uint8 Solid = (Floor == 0) ? K.Ground : K.Upper;
			if (bCoarse)
			{
				Out = bTimberHere ? K.Infill : Solid;   // de loin, la couleur dominante du mur
				return true;
			}
			if (InF == 0)
			{
				Out = DetailInHole(D, Floor, LX, LY) ? 0 : (Floor == 0 ? M.Cobble : M.Wood);
				return true;
			}

			const bool OX0 = LX < X0 + T, OX1 = LX > X1 - T, OY0 = LY < Y0 + T, OY1 = LY > Y1 - T;
			if (!(OX0 || OX1 || OY0 || OY1))
			{
				for (const FDetailWall& W : D.Walls)
				{
					if (W.Floor != Floor) continue;
					const bool bOn = (W.Axis == 0)
						? (LX == W.Pos && LY >= W.From && LY <= W.To)
						: (LY == W.Pos && LX >= W.From && LX <= W.To);
					if (!bOn) continue;
					const int32 Cc = (W.Axis == 0) ? LY : LX;
					if (Cc >= W.DoorFrom && Cc <= W.DoorTo && InF < 22)
					{
						Out = 0;
						return true;
					}
					Out = (InF >= FH - 2) ? K.Frame : K.Infill;
					return true;
				}
				Out = 0;
				return true;
			}

			// Facade.
			const bool bXSide = OX0 || OX1;
			const bool bCorner = bXSide && (OY0 || OY1);
			const int32 Along = bXSide ? LY - Y0 : LX - X0;
			const int32 Len = bXSide ? (Y1 - Y0 + 1) : (X1 - X0 + 1);
			const bool bFacingSide = (B.Facing == 0 && OX0) || (B.Facing == 1 && OX1) || (B.Facing == 2 && OY0) || (B.Facing == 3 && OY1);

			const int32 DoorHalf = bChurch ? 12 : 6;
			const int32 DoorH = bChurch ? 45 : 24;
			if (bFacingSide && !bCorner && Floor == 0 && FMath::Abs(2 * Along - (Len - 1)) <= 2 * DoorHalf && InF < DoorH)
			{
				Out = 0;
				return true;
			}

			// Echoppe : etal a 80 cm, baie jusqu'a 2,1 m, linteau en bois.
			if (bFacingSide && !bCorner && Floor == 0 && Along >= D.ShopFrom && Along <= D.ShopTo)
			{
				if (InF == 8)  { Out = K.Trim; return true; }
				if (InF >= 9 && InF < 21) { Out = 0; return true; }
				if (InF == 21) { Out = K.Frame; return true; }
			}

			// Fenetres : un rythme propre a chaque maison (D.Win*), des baies absentes tirees par etage.
			const int32 WinLo = bChurch ? 20 : 10;
			const int32 WinHi = bChurch ? FH - 10 : (Tier == 2 ? 22 : 20);
			const int32 Per = (D.WinPeriod > 0) ? D.WinPeriod : (bChurch ? 24 : (Tier == 0 ? 22 : (Tier == 2 ? 13 : 16)));
			const int32 WW = (D.WinWidth > 0) ? D.WinWidth : 6;
			const int32 Ph = (D.WinPeriod > 0) ? D.WinPhase : 10;
			const uint32 SideId = OX0 ? 0u : (OX1 ? 1u : (OY0 ? 2u : 3u));
			auto SlotOpen = [&](int32 Slot) -> bool
			{
				const int32 Start = Slot * Per - Ph;   // premier vox de la baie, le long de la facade
				if (Slot < 0 || Start < 5 || Start + WW > Len - 5) return false;   // jamais de demi-fenetre
				uint32 Skip = D.WinSkipPerMille;
				if (Floor == 0 && !bFacingSide) Skip = FMath::Min<uint32>(Skip * 2u, 900u);   // RDC aveugle sur cour
				return Skip == 0u || (SettlementHash::Hash3(B.Seed ^ 0x3F1Du, (uint32)Floor * 4u + SideId, (uint32)Slot) % 1000u) >= Skip;
			};
			const int32 PIn = (Along + Ph) % Per;
			const int32 Slot = (Along + Ph) / Per;
			const bool bWinCol = !bCorner && PIn < WW && SlotOpen(Slot);
			if (bWinCol && InF >= WinLo && InF < WinHi)
			{
				// Croisee de pierre chez le riche : meneau au milieu, traverse aux deux tiers.
				if (D.bMullion && (PIn == WW / 2 || InF == WinLo + ((WinHi - WinLo) * 2) / 3))
				{
					Out = K.Trim;
					return true;
				}
				Out = 0;
				return true;
			}
			if (bWinCol && (InF == WinLo - 1 || (InF == WinHi && !bChurch)))
			{
				Out = K.Trim;   // appui et linteau : la baie se lit de loin
				return true;
			}
			// Volets ouverts, a plat de part et d'autre de la baie (murs pleins seulement : sur un pan de bois,
			// le bois sombre se confondrait avec les colombages).
			if (D.bShutters && !bTimberHere && !bCorner && InF >= WinLo && InF < WinHi)
			{
				const int32 Half = (WW + 1) / 2;
				const bool bLeft = PIn >= Per - Half && SlotOpen(Slot + 1);
				const bool bRight = PIn >= WW && PIn < WW + Half && SlotOpen(Slot);
				if (bLeft || bRight)
				{
					Out = M.Wood;
					return true;
				}
			}

			if (!bTimberHere)
			{
				Out = Solid;
				return true;
			}
			if (Floor == 0 && InF < K.PlinthVox)
			{
				Out = K.Ground;   // soubassement
				return true;
			}

			// Colombages : bois de 20 cm (2 vox), sinon ils disparaissent a 20 m.
			const bool bRail = InF == WinLo - 2 || InF == WinLo - 1 || InF == WinHi || InF == WinHi + 1;   // lisses d'appui et de linteau
			Out = (bCorner || bRail || TimberWood(D, Along, InF, FH)) ? K.Frame : K.Infill;
			return true;
		}

		// ---- Toit ----
		const int32 R = LZ - WallTop;
		const int32 Surf = BodyRoofSurf(Body, LX, LY);
		if (R > Surf)
		{
			Out = 0;
			return true;
		}
		// Couverture d'epaisseur ceil(Rise/Run) + 1 : pas de trou entre deux colonnes voisines.
		if (R > Surf - BodyRoofThickness(Body) || bCoarse)
		{
			Out = K.Roof;
			return true;
		}
		if (bHall)
		{
			Out = 0;
			return true;
		}

		int32 UX0, UY0, UX1, UY1;
		BodyWallRect(Body, FMath::Max(Body.Floors - 1, 0), UX0, UY0, UX1, UY1);
		if (LX < UX0 || LX > UX1 || LY < UY0 || LY > UY1)
		{
			Out = 0;   // sous le debord
			return true;
		}
		if (LX < UX0 + T || LX > UX1 - T || LY < UY0 + T || LY > UY1 - T)
		{
			// Pignons et murs nains : meme habillage que le dernier etage.
			const bool bTopTimber = (Body.Floors <= 1) ? K.bTimberGround : K.bTimberUpper;
			const uint8 TopSolid = (Body.Floors <= 1) ? K.Ground : K.Upper;
			const bool bGable = Body.Roof == ERoofStyle::Gable && !bHall
				&& (Body.bRidgeAlongX ? (LX < UX0 + T || LX > UX1 - T) : (LY < UY0 + T || LY > UY1 - T));
			if (bGable)
			{
				const int32 GAlong = Body.bRidgeAlongX ? LY - UY0 : LX - UX0;
				const int32 GLen = Body.bRidgeAlongX ? (UY1 - UY0 + 1) : (UX1 - UX0 + 1);
				const bool bCentre = FMath::Abs(2 * GAlong - (GLen - 1)) <= 5;
				// Fenetre du comble, au milieu du pignon, s'il reste au moins 80 cm de toit au-dessus.
				if (bCentre && R >= 8 && R < 18 && Surf >= R + 8)
				{
					Out = 0;
					return true;
				}
				if (bCentre && (R == 7 || R == 18) && Surf >= 26)
				{
					Out = K.Trim;
					return true;
				}
				if (bTopTimber)
				{
					// Le pignon a pans de bois prolonge le quadrillage des etages.
					Out = (R < 2 || TimberWood(D, GAlong, R % FH, FH)) ? K.Frame : K.Infill;
					return true;
				}
			}
			Out = bTopTimber ? K.Infill : TopSolid;
			return true;
		}
		if (R == 0)
		{
			Out = DetailInHole(D, Body.Floors, LX, LY) ? 0 : M.Wood;   // plancher du comble (niveau LZ / FH = Body.Floors)
			return true;
		}
		Out = 0;
		return true;
	}

	// Point d'entree de la grammaire. false = ce batiment n'impose rien a ce voxel.
	bool BuildingVoxel(const FBuildingDesc& B, const FBuildingDetail& D, const FSettlementMaterials& M,
		int32 GX, int32 GY, int32 GZ, int32 LOD, uint8& Out)
	{
		const int32 LX = GX - B.MinXY.X;
		const int32 LY = GY - B.MinXY.Y;
		if (LX < 0 || LY < 0 || LX >= B.SizeXY.X || LY >= B.SizeXY.Y) return false;
		if (GZ < B.FoundationZ || GZ > FSettlementPlan::GetTopZ(B)) return false;

		const int32 LZ = GZ - B.BaseZ;
		if (LZ < 0)
		{
			Out = M.Foundation;   // fondations : comblent le terrain sous le batiment
			return true;
		}
		const bool bCoarse = LOD > 0;   // de loin : volumes pleins, pas d'ouvertures
		const int32 FH = FMath::Max(B.FloorHeightVox, 1);
		const int32 WallTop = B.Floors * FH;

		switch (B.Type)
		{
		case EBuildingType::WallSegment:
		case EBuildingType::Gatehouse:
			return VoxWall(B, M, GX, GY, LX, LY, LZ, WallTop, bCoarse, Out);
		case EBuildingType::Tower:
		case EBuildingType::Keep:
			return VoxTower(B, D, M, GX, GY, LX, LY, LZ, FH, WallTop, bCoarse, Out);
		default:
		{
			if (!VoxHouse(B, D, M, LX, LY, LZ, FH, bCoarse, Out))
			{
				return false;
			}
			// Chantier : on calcule la maison finie, puis on ne garde que ce qui est deja bati.
			// La boite reste celle de la maison finie : le terrain y est deja degage, comme sur un vrai chantier.
			if (B.BuildStage != BuildStages::Done)
			{
				bool bBuilt = true;
				switch (B.BuildStage)
				{
				case BuildStages::Foundations: bBuilt = (LZ == 0);       break;   // sol du RDC sur ses fondations
				case BuildStages::GroundFloor: bBuilt = (LZ < FH);       break;   // RDC monte
				default:                       bBuilt = (LZ < WallTop);  break;   // tous les murs, pas de toit
				}
				if (!bBuilt)
				{
					Out = 0;
				}
			}
			return true;
		}
		}
	}

	// G : voxel dans le repere PLAN du batiment (WorldToPlan), Z inchange.
	FORCEINLINE bool InBuildingBox(const FBuildingDesc& B, const FIntVector& G)
	{
		return G.X >= B.MinXY.X && G.X < B.MinXY.X + B.SizeXY.X
			&& G.Y >= B.MinXY.Y && G.Y < B.MinXY.Y + B.SizeXY.Y
			&& G.Z >= B.FoundationZ && G.Z <= FSettlementPlan::GetTopZ(B);
	}

	// Deux emprises se chevauchent-elles (MarginVox de plus autour de A) ? Meme repere : test exact en entiers, le
	// meme qu'avant la phase 5. Reperes differents : axes separateurs (deux rectangles tournes), en demi-voxels x Q14.
	bool FootprintsOverlap(const FBuildingDesc& A, const FBuildingDesc& B, int32 MarginVox)
	{
		if (SameBuildingFrame(A, B))
		{
			const int32 AX0 = A.MinXY.X - MarginVox, AY0 = A.MinXY.Y - MarginVox;
			const int32 AX1 = A.MinXY.X + A.SizeXY.X - 1 + MarginVox, AY1 = A.MinXY.Y + A.SizeXY.Y - 1 + MarginVox;
			return !(B.MinXY.X + B.SizeXY.X - 1 < AX0 || B.MinXY.X > AX1 || B.MinXY.Y + B.SizeXY.Y - 1 < AY0 || B.MinXY.Y > AY1);
		}
		using SettlementRot::One;
		const SettlementRot::FPlanFrame FA = BuildingFrame(A), FB = BuildingFrame(B);
		// Centres monde en demi-voxels ; demi-cotes en demi-voxels = la taille.
		int64 CAX, CAY, CBX, CBY;
		FA.PlanToWorldHalf(2 * (int64)A.MinXY.X + A.SizeXY.X, 2 * (int64)A.MinXY.Y + A.SizeXY.Y, CAX, CAY);
		FB.PlanToWorldHalf(2 * (int64)B.MinXY.X + B.SizeXY.X, 2 * (int64)B.MinXY.Y + B.SizeXY.Y, CBX, CBY);
		const int64 DX = CBX - CAX, DY = CBY - CAY;
		// Axes (Q14) : X et Y du plan de A, puis de B.
		const int64 Ax[4][2] = { { FA.C, FA.S }, { -FA.S, FA.C }, { FB.C, FB.S }, { -FB.S, FB.C } };
		for (int32 k = 0; k < 4; ++k)
		{
			const int64 NX = Ax[k][0], NY = Ax[k][1];
			// Rayon d'une boite sur l'axe N : demi-cote X x |N.ux| + demi-cote Y x |N.uy| (Q28 x demi-voxels).
			const int64 RA = (int64)A.SizeXY.X * FMath::Abs(NX * FA.C + NY * FA.S) + (int64)A.SizeXY.Y * FMath::Abs(-NX * FA.S + NY * FA.C);
			const int64 RB = (int64)B.SizeXY.X * FMath::Abs(NX * FB.C + NY * FB.S) + (int64)B.SizeXY.Y * FMath::Abs(-NX * FB.S + NY * FB.C);
			const int64 Dist = FMath::Abs(NX * DX + NY * DY) * One;
			// Marge de A dans toutes les directions ; un demi-voxel de tolerance pour l'arrondi des centres.
			if (Dist >= RA + RB + (2 * (int64)MarginVox - 1) * One * One) return false;   // axe separateur trouve
		}
		return true;
	}
}

// =====================================================================
//  Rotation (option D, phase 5)
// =====================================================================

void SettlementRot::CosSin(uint16 Yaw, int32& OutC, int32& OutS)
{
	// Statique locale : construite une seule fois, au premier appel, sans course entre threads (C++11).
	// cos / sin double puis arrondi Q14 : l'arrondi gomme les ecarts de dernier bit entre bibliotheques mathematiques.
	struct FTable
	{
		int32 C[Steps];
		int32 S[Steps];
		FTable()
		{
			for (int32 k = 0; k < Steps; ++k)
			{
				const double A = (double)k * (2.0 * UE_DOUBLE_PI / Steps);
				C[k] = (int32)FMath::RoundToDouble(FMath::Cos(A) * (double)One);
				S[k] = (int32)FMath::RoundToDouble(FMath::Sin(A) * (double)One);
			}
		}
	};
	static const FTable Table;
	const int32 k = Yaw % Steps;
	OutC = Table.C[k];
	OutS = Table.S[k];
}

uint16 SettlementRot::FromRadians(double Radians)
{
	const int64 K = (int64)FMath::RoundToDouble(Radians * (Steps / (2.0 * UE_DOUBLE_PI)));
	return (uint16)(((K % Steps) + Steps) % Steps);
}

int32 FSettlementPlan::GetTopZ(const FBuildingDesc& B)
{
	const int32 WallTop = B.BaseZ + B.Floors * FMath::Max(B.FloorHeightVox, 1);
	switch (B.Type)
	{
	case EBuildingType::WallSegment:
	case EBuildingType::Gatehouse:
	case EBuildingType::Tower:
	case EBuildingType::Keep:
		return WallTop + CrenelVox - 1;
	default:
		// Le faitage depend de l'orientation : la moitie de la portee perpendiculaire.
		return WallTop + BuildingRoofRise(B) + ChimneyExtraVox;
	}
}

void FSettlementPlan::Reset()
{
	Buildings.Reset();
	Details.Reset();
	GrowthLots.Reset();
	CellIndex.Reset();
	SiteIndexById.Reset();
	CivicCenters.Reset();
	MajorRoadCells.Reset();
	StreetGrids.Reset();
	Fields.Reset();
	NextBuildingId = 1;
	MaxTopZ = MIN_int32;
	bBatch = false;
}

void FSettlementPlan::BeginBatch()
{
	bBatch = true;
}

void FSettlementPlan::EndBatch()
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Settlement_EndBatch);

	bBatch = false;
	BuildIdentityCaches();
	for (FBuildingDesc& B : Buildings)
	{
		AssignIdentity(B);
	}

	// Chaque detail ne depend que de son desc : calcul independant, donc parallele sans verrou.
	// Le tableau est dimensionne AVANT : aucune reallocation pendant que les taches ecrivent.
	Details.Reset();
	Details.SetNum(Buildings.Num());
	ParallelFor(Buildings.Num(), [this](int32 i)
	{
		Details[i] = BuildBuildingDetail(Buildings[i], Materials);
	});

	RebuildIndex();
	LogIdentityStats();
}

void FSettlementPlan::BuildIdentityCaches()
{
	SiteIndexById.Reset();
	for (int32 i = 0; i < Sites.Num(); ++i)
	{
		SiteIndexById.Add(Sites[i].Id, i);
	}

	// Centre civique : halle > eglise > donjon. Parcours dans l'ordre des batiments : deterministe.
	CivicCenters.Reset();
	TMap<int32, int32> BestRank;
	for (const FBuildingDesc& B : Buildings)
	{
		int32 Rank = 0;
		switch (B.Type)
		{
		case EBuildingType::MarketHall: Rank = 3; break;
		case EBuildingType::Church:     Rank = 2; break;
		case EBuildingType::Keep:       Rank = 1; break;
		default: continue;
		}
		const int32* Cur = BestRank.Find(B.SettlementId);
		if (Cur && *Cur >= Rank) continue;
		BestRank.Add(B.SettlementId, Rank);
		CivicCenters.Add(B.SettlementId, BuildingCenterXY(B));
	}

	// Grandes routes rasterisees sur une grille grossiere : test "suis-je sur une grande rue" en O(1).
	MajorRoadCells.Reset();
	for (const FRoadPath& Road : Roads)
	{
		if (!Road.bMajor) continue;
		const int32 N = Road.PointsXY.Num();
		if (N == 1)
		{
			MajorRoadCells.Add(FIntPoint(FloorDivInt(Road.PointsXY[0].X, RoadCellVox), FloorDivInt(Road.PointsXY[0].Y, RoadCellVox)));
		}
		for (int32 k = 0; k + 1 < N; ++k)
		{
			const int32 AX = Road.PointsXY[k].X, AY = Road.PointsXY[k].Y;
			const int32 BX = Road.PointsXY[k + 1].X, BY = Road.PointsXY[k + 1].Y;
			// Un echantillon par demi-cellule : aucun trou dans la rasterisation.
			const int32 Steps = FMath::Max(FMath::Abs(BX - AX), FMath::Abs(BY - AY)) / (RoadCellVox / 2) + 1;
			for (int32 s = 0; s <= Steps; ++s)
			{
				const int32 X = AX + (int32)(((int64)(BX - AX) * s) / Steps);
				const int32 Y = AY + (int32)(((int64)(BY - AY) * s) / Steps);
				MajorRoadCells.Add(FIntPoint(FloorDivInt(X, RoadCellVox), FloorDivInt(Y, RoadCellVox)));
			}
		}
	}
}

void FSettlementPlan::AssignIdentity(FBuildingDesc& B) const
{
	using namespace SettlementHash;

	if (B.IdentityFlags & BuildingIdFlags::Assigned)
	{
		return;   // idempotent : sinon les etages et la hauteur d'etage seraient augmentes deux fois
	}
	const FSettlementIdentityParams& P = IdentityParams;
	const int32* SiteIdx = SiteIndexById.Find(B.SettlementId);
	const FSettlementSite* Site = SiteIdx ? &Sites[*SiteIdx] : nullptr;
	B.SettlementType = Site ? Site->Type : ESettlementType::Village;
	const bool bUrban = IsUrbanSettlement(B.SettlementType);
	const int32 SX = B.SizeXY.X, SY = B.SizeXY.Y;

	// ---- Distance a la mairie ----
	const SettlementRot::FPlanFrame Frame = BuildingFrame(B);   // phase 5 : emprise eventuellement tournee
	FIntPoint Civic = BuildingCenterXY(B);
	if (const FIntPoint* Found = CivicCenters.Find(B.SettlementId))
	{
		Civic = *Found;
	}
	else if (Site)
	{
		Civic = Site->CenterVox;
	}
	// En demi-voxels : le centre du batiment est exact en entiers, meme pour une taille impaire (tourne : arrondi au
	// demi-voxel, identique partout puisque entier).
	int64 CX2, CY2;
	Frame.PlanToWorldHalf((int64)B.MinXY.X * 2 + SX, (int64)B.MinXY.Y * 2 + SY, CX2, CY2);
	const int64 DX2 = CX2 - (int64)Civic.X * 2;
	const int64 DY2 = CY2 - (int64)Civic.Y * 2;
	// sqrt IEEE 754 : arrondi exact, donc identique sur toutes les machines x64.
	const double Dist = FMath::Sqrt((double)(DX2 * DX2 + DY2 * DY2)) * 0.5;
	B.CivicDistVox = (int32)FMath::Min(Dist, 2.0e9);
	const int64 Radius = Site ? FMath::Max<int64>((int64)Site->RadiusVox, 1) : 1;
	B.Centrality = (uint8)FMath::Clamp<int64>(255 - ((int64)B.CivicDistVox * 255) / Radius, 0, 255);

	// ---- Grande rue : une grande route passe-t-elle devant la facade ? ----
	bool bMain = false;
	{
		int32 FX = B.MinXY.X + SX / 2, FY = B.MinXY.Y + SY / 2, NX = 0, NY = 0;
		switch (B.Facing)
		{
		case 0:  FX = B.MinXY.X;          NX = -1; break;
		case 1:  FX = B.MinXY.X + SX - 1; NX = 1;  break;
		case 2:  FY = B.MinXY.Y;          NY = -1; break;
		default: FY = B.MinXY.Y + SY - 1; NY = 1;  break;
		}
		// Facade et normale dans le repere du batiment ; chaque point teste est ramene dans le monde.
		for (int32 d = 0; d <= P.MainStreetReachVox && !bMain; d += RoadCellVox / 2)
		{
			const FIntPoint W = Frame.PlanToWorld(FX + NX * d, FY + NY * d);
			bMain = MajorRoadCells.Contains(FIntPoint(FloorDivInt(W.X, RoadCellVox), FloorDivInt(W.Y, RoadCellVox)));
		}
	}

	// ---- Style regional : une seule decision par site ----
	B.Style = EBuildingStyle::Timber;
	if (Site)
	{
		if (Site->GroundZ >= P.StoneStyleAltitudeVox)
		{
			B.Style = EBuildingStyle::Stone;
		}
		else if (ToFloat01(Hash3((uint32)Site->Id, 0x5717u, 0x1Eu)) < P.BrickStyleChance)
		{
			B.Style = EBuildingStyle::Brick;
		}
	}

	// ---- Richesse ----
	int32 W = P.WealthVillage;
	switch (B.SettlementType)
	{
	case ESettlementType::Hamlet:  W = P.WealthHamlet;  break;
	case ESettlementType::Village: W = P.WealthVillage; break;
	case ESettlementType::Town:    W = P.WealthTown;    break;
	case ESettlementType::City:    W = P.WealthCity;    break;
	default:                       W = P.WealthCastle;  break;
	}
	W += (90 * (int32)B.Centrality) / 255;
	W += bMain ? 35 : 0;
	if (B.Type == EBuildingType::Tavern) W += 10;
	if (B.Type == EBuildingType::Farm)   W -= 20;
	W += (int32)(Hash3(B.Seed, 0x3A1u, 0x7u) % 51u) - 25;   // +-25 : deux voisins ne sont jamais jumeaux
	const bool bPublic = B.Type == EBuildingType::Church || B.Type == EBuildingType::MarketHall
		|| B.Type == EBuildingType::Keep || B.Type == EBuildingType::Tower
		|| B.Type == EBuildingType::WallSegment || B.Type == EBuildingType::Gatehouse;
	if (bPublic) W = 230;   // ouvrages publics : pierre de taille
	B.Wealth = (uint8)FMath::Clamp(W, 0, 255);

	// ---- Hauteur : le gradient centre -> faubourg ----
	const bool bDwelling = B.Type == EBuildingType::House || B.Type == EBuildingType::Tavern
		|| B.Type == EBuildingType::Workshop || B.Type == EBuildingType::Farm;
	if (bDwelling)
	{
		int32 F = 1;
		switch (B.SettlementType)
		{
		case ESettlementType::Hamlet:  F = 1; break;
		case ESettlementType::Village:
		case ESettlementType::Castle:  F = 1 + (B.Wealth >= 120 ? 1 : 0); break;
		case ESettlementType::Town:    F = 2 + (B.Wealth >= 170 ? 1 : 0); break;
		// Grande ville : R+1 au faubourg, R+2 au centre, R+3 seulement pour les riches du coeur de ville.
		default:                       F = 2 + (B.Centrality >= 128 ? 1 : 0) + ((B.Centrality >= 192 && B.Wealth >= 210) ? 1 : 0); break;
		}
		if (B.Type == EBuildingType::Farm)   F = FMath::Min(F, 2);
		if (B.Type == EBuildingType::Tavern) F = FMath::Max(F, 2);   // chambres a l'etage
		B.Floors = FMath::Clamp(F, 1, 4);
		if (bUrban && B.Wealth >= 200)
		{
			// Plafonds de 3,4 m. Toujours pair : une marche fait 2 vox.
			B.FloorHeightVox = (FMath::Max(B.FloorHeightVox, 2) + 4) & ~1;
		}
	}

	// ---- Faitage : pignon sur rue en ville, egout sur rue au village ----
	bool bRidgeX = SX >= SY;
	if (bDwelling || B.Type == EBuildingType::Mill)
	{
		const bool bStreetOnX = B.Facing <= 1;
		const int32 Frontage = bStreetOnX ? SY : SX;
		const int32 Depth = bStreetOnX ? SX : SY;
		// Ratio 1,6 : au-dela, un toit selon le grand cote deviendrait demesurement haut.
		const bool bGableToStreet = bUrban ? !(Frontage * 10 > Depth * 16) : (Depth * 10 > Frontage * 16);
		bRidgeX = (bStreetOnX == bGableToStreet);
	}

	// ---- Echoppe ----
	const bool bShop = bUrban
		&& (B.Type == EBuildingType::House || B.Type == EBuildingType::Workshop)
		&& (B.Centrality >= 128 || bMain)
		&& ToFloat01(Hash3(B.Seed, 0x5409u, 0x3u)) < 0.75f;

	uint8 Flags = BuildingIdFlags::Assigned;
	if (bMain)   Flags |= BuildingIdFlags::MainStreet;
	if (bRidgeX) Flags |= BuildingIdFlags::RidgeAlongX;
	if (bShop)   Flags |= BuildingIdFlags::ShopFront;
	B.IdentityFlags = Flags;
}

void FSettlementPlan::LogIdentityStats() const
{
	struct FAcc { int32 N = 0; int64 W = 0; int32 F = 0; int32 Shops = 0; int32 Main = 0; };
	TMap<ESettlementType, FAcc> Acc;
	for (const FBuildingDesc& B : Buildings)
	{
		if (B.Type != EBuildingType::House && B.Type != EBuildingType::Tavern
			&& B.Type != EBuildingType::Workshop && B.Type != EBuildingType::Farm) continue;
		FAcc& A = Acc.FindOrAdd(B.SettlementType);
		++A.N;
		A.W += B.Wealth;
		A.F += B.Floors;
		A.Shops += (B.IdentityFlags & BuildingIdFlags::ShopFront) ? 1 : 0;
		A.Main += (B.IdentityFlags & BuildingIdFlags::MainStreet) ? 1 : 0;
	}
	for (const TPair<ESettlementType, FAcc>& It : Acc)
	{
		const FAcc& A = It.Value;
		UE_LOG(LogTemp, Log, TEXT("SETTLEMENT identite %s : %d logis, richesse moy %lld, etages moy %.2f, echoppes %d, grande rue %d"),
			*UEnum::GetValueAsString(It.Key), A.N, A.N ? A.W / A.N : (int64)0, A.N ? (double)A.F / A.N : 0.0, A.Shops, A.Main);
	}
	UE_LOG(LogTemp, Log, TEXT("SETTLEMENT identite : %d centres civiques, %d cellules de grande route"),
		CivicCenters.Num(), MajorRoadCells.Num());
}

void FSettlementPlan::AddToIndex(int32 BuildingIndex)
{
	const FBuildingDesc& B = Buildings[BuildingIndex];
	FIntPoint WMin, WMax;
	BuildingBoundsXY(B, WMin, WMax);   // phase 5 : boite monde (celle de l'emprise tournee)
	const int32 CX0 = FloorDivInt(WMin.X, IndexCellVox);
	const int32 CY0 = FloorDivInt(WMin.Y, IndexCellVox);
	const int32 CX1 = FloorDivInt(WMax.X, IndexCellVox);
	const int32 CY1 = FloorDivInt(WMax.Y, IndexCellVox);
	for (int32 CY = CY0; CY <= CY1; ++CY)
	{
		for (int32 CX = CX0; CX <= CX1; ++CX)
		{
			CellIndex.FindOrAdd(FIntPoint(CX, CY)).Add(BuildingIndex);
		}
	}
	MaxTopZ = FMath::Max(MaxTopZ, GetTopZ(B));
}

void FSettlementPlan::RebuildIndex()
{
	if (Details.Num() != Buildings.Num())
	{
		Details.Reset();
		Details.SetNum(Buildings.Num());
	}
	if (!bBatch)
	{
		for (int32 i = 0; i < Buildings.Num(); ++i)
		{
			if (!Details[i].IsValid())
			{
				Details[i] = BuildBuildingDetail(Buildings[i], Materials);
			}
		}
	}
	CellIndex.Reset();
	MaxTopZ = MIN_int32;
	for (int32 i = 0; i < Buildings.Num(); ++i)
	{
		AddToIndex(i);
	}
}

int32 FSettlementPlan::AddBuilding(const FBuildingDesc& Desc)
{
	FBuildingDesc D = Desc;
	if (D.Id <= 0)
	{
		D.Id = NextBuildingId;
	}
	NextBuildingId = FMath::Max(NextBuildingId, D.Id + 1);

	FBuildingDetailPtr Detail;
	if (!bBatch)
	{
		// Hors lot (phase 7) : l'identite arrive normalement du serveur deja remplie.
		if (SiteIndexById.Num() != Sites.Num())
		{
			BuildIdentityCaches();
		}
		AssignIdentity(D);
		Detail = BuildBuildingDetail(D, Materials);
	}
	const int32 Index = Buildings.Add(D);
	Details.Add(Detail);   // nul pendant un lot : construit dans EndBatch
	AddToIndex(Index);
	return D.Id;
}

int32 FSettlementPlan::FindBuildingIndex(int32 BuildingId) const
{
	return Buildings.IndexOfByPredicate([BuildingId](const FBuildingDesc& B) { return B.Id == BuildingId; });
}

bool FSettlementPlan::UpdateBuilding(const FBuildingDesc& Desc)
{
	const int32 Index = FindBuildingIndex(Desc.Id);
	if (Index == INDEX_NONE)
	{
		return false;
	}
	FBuildingDesc D = Desc;
	if (!(D.IdentityFlags & BuildingIdFlags::Assigned))
	{
		if (SiteIndexById.Num() != Sites.Num())
		{
			BuildIdentityCaches();
		}
		AssignIdentity(D);
	}
	const bool bFootprintChanged = Buildings[Index].MinXY != D.MinXY || Buildings[Index].SizeXY != D.SizeXY
		|| !SameBuildingFrame(Buildings[Index], D);
	Buildings[Index] = D;   // meme index : la priorite entre batiments ne change pas
	if (Details.IsValidIndex(Index))
	{
		// Meme graine : l'interieur est le meme ; seuls les etages ajoutes changent la disposition.
		Details[Index] = BuildBuildingDetail(D, Materials);
	}
	if (bFootprintChanged)
	{
		RebuildIndex();
	}
	else
	{
		MaxTopZ = FMath::Max(MaxTopZ, GetTopZ(D));   // les cellules de l'index ne changent pas
	}
	return true;
}

bool FSettlementPlan::RemoveBuilding(int32 BuildingId)
{
	const int32 Index = Buildings.IndexOfByPredicate([BuildingId](const FBuildingDesc& B) { return B.Id == BuildingId; });
	if (Index == INDEX_NONE)
	{
		return false;
	}
	Buildings.RemoveAt(Index);   // garde l'ordre : la priorite ne change pas
	if (Details.IsValidIndex(Index))
	{
		Details.RemoveAt(Index);
	}
	RebuildIndex();
	return true;
}

void FSettlementPlan::GatherCandidates(int32 MinX, int32 MinY, int32 MaxX, int32 MaxY, TArray<int32>& Out) const
{
	Out.Reset();
	const int32 CX0 = FloorDivInt(MinX, IndexCellVox);
	const int32 CY0 = FloorDivInt(MinY, IndexCellVox);
	const int32 CX1 = FloorDivInt(MaxX, IndexCellVox);
	const int32 CY1 = FloorDivInt(MaxY, IndexCellVox);
	if ((int64)(CX1 - CX0 + 1) * (int64)(CY1 - CY0 + 1) > 65536)
	{
		UE_LOG(LogTemp, Error, TEXT("FSettlementPlan::GatherCandidates --> requete trop grande"));
		return;
	}
	for (int32 CY = CY0; CY <= CY1; ++CY)
	{
		for (int32 CX = CX0; CX <= CX1; ++CX)
		{
			if (const TArray<int32>* L = CellIndex.Find(FIntPoint(CX, CY)))
			{
				Out.Append(*L);
			}
		}
	}
	// Tri + dedoublonnage : un batiment peut etre dans plusieurs cellules.
	Out.Sort();
	int32 W = 0;
	for (int32 i = 0; i < Out.Num(); ++i)
	{
		if (i == 0 || Out[i] != Out[i - 1])
		{
			Out[W++] = Out[i];
		}
	}
	Out.SetNum(W, EAllowShrinking::No);
}

bool FSettlementPlan::IsFootprintFree(const FIntPoint& MinXY, const FIntPoint& SizeXY, int32 MarginVox) const
{
	FBuildingDesc A;   // emprise alignee sur les axes du monde (Yaw = 0)
	A.MinXY = MinXY;
	A.SizeXY = SizeXY;
	return IsFootprintFree(A, MarginVox);
}

bool FSettlementPlan::IsFootprintFree(const FBuildingDesc& A, int32 MarginVox) const
{
	FIntPoint WMin, WMax;
	BuildingBoundsXY(A, WMin, WMax);
	TArray<int32> Cands;
	GatherCandidates(WMin.X - MarginVox, WMin.Y - MarginVox, WMax.X + MarginVox, WMax.Y + MarginVox, Cands);
	for (const int32 i : Cands)
	{
		if (FootprintsOverlap(A, Buildings[i], MarginVox)) return false;
	}
	return true;
}

bool FSettlementPlan::IntersectsBox(const FIntVector& MinVox, const FIntVector& MaxVox) const
{
	if (Buildings.Num() == 0 || MinVox.Z > MaxTopZ) return false;
	TArray<int32> Cands;
	GatherCandidates(MinVox.X, MinVox.Y, MaxVox.X, MaxVox.Y, Cands);
	for (const int32 i : Cands)
	{
		const FBuildingDesc& B = Buildings[i];
		FIntPoint WMin, WMax;
		BuildingBoundsXY(B, WMin, WMax);   // tourne : boite monde un peu plus large que l'emprise (prudent)
		if (WMax.X < MinVox.X || WMin.X > MaxVox.X) continue;
		if (WMax.Y < MinVox.Y || WMin.Y > MaxVox.Y) continue;
		if (GetTopZ(B) < MinVox.Z || B.FoundationZ > MaxVox.Z) continue;
		return true;
	}
	return false;
}

bool FSettlementPlan::MaterialAt(const FIntVector& G, int32 LOD, uint8& OutMaterial) const
{
	const TArray<int32>* List = CellIndex.Find(FIntPoint(FloorDivInt(G.X, IndexCellVox), FloorDivInt(G.Y, IndexCellVox)));
	if (!List) return false;

	// Du plus grand index au plus petit : MEME priorite que ApplyToChunk (le dernier ecrit gagne).
	for (int32 k = List->Num() - 1; k >= 0; --k)
	{
		const int32 Index = (*List)[k];
		const FBuildingDesc& B = Buildings[Index];
		// Phase 5 : le voxel est ramene dans le repere du batiment ; tout le reste raisonne dans ce repere.
		const FIntPoint PL = BuildingFrame(B).WorldToPlan(G.X, G.Y);
		const FIntVector GP(PL.X, PL.Y, G.Z);
		if (!InBuildingBox(B, GP)) continue;
		const FBuildingDetail* D = Details.IsValidIndex(Index) ? Details[Index].Get() : nullptr;
		if (!D) continue;   // sans detail, pas d'apparence : on n'invente rien

		// Les boites (mobilier, escaliers, foyer) passent devant la coque. La derniere gagne.
		// Pas de mobilier dans une maison en chantier.
		if (LOD == 0 && B.BuildStage == BuildStages::Done)
		{
			const int32 LX = GP.X - B.MinXY.X, LY = GP.Y - B.MinXY.Y, LZ = GP.Z - B.BaseZ;
			for (int32 b = D->Boxes.Num() - 1; b >= 0; --b)
			{
				const FDetailBox& Bx = D->Boxes[b];
				if (LX >= Bx.X0 && LX <= Bx.X1 && LY >= Bx.Y0 && LY <= Bx.Y1 && LZ >= Bx.Z0 && LZ <= Bx.Z1)
				{
					OutMaterial = Bx.Mat;
					return true;
				}
			}
		}
		if (BuildingVoxel(B, *D, Materials, GP.X, GP.Y, GP.Z, LOD, OutMaterial))
		{
			return true;
		}
	}
	return false;
}

void FSettlementPlan::ApplyToChunk(TArray<FVoxelDataStructure>& Voxels, const FIntVector& ChunkCoord, int32 LOD, int32 ChunkSize) const
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Settlement_ApplyToChunk);

	const int32 Step = 1 << LOD;
	const int32 SubSize = ChunkSize >> LOD;
	if (SubSize <= 0 || Voxels.Num() != SubSize * SubSize * SubSize || Buildings.Num() == 0) return;

	ApplyToVolume(Voxels, SubSize, ChunkCoord * ChunkSize, Step, LOD);
}

void FSettlementPlan::ApplyToVolume(TArray<FVoxelDataStructure>& Voxels, int32 Size, const FIntVector& Origin, int32 Step, int32 LOD) const
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Settlement_ApplyToVolume);
	if (Size <= 0 || Step <= 0 || Voxels.Num() != Size * Size * Size || Buildings.Num() == 0) return;

	const FIntVector& O = Origin;
	const int32 Span = (Size - 1) * Step;   // dernier echantillon - premier, en voxels LOD0
	const FIntVector OMax = O + FIntVector(Span);
	if (O.Z > MaxTopZ) return;

	TArray<int32> Cands;
	GatherCandidates(O.X, O.Y, OMax.X, OMax.Y, Cands);

	for (const int32 Index : Cands)   // croissant : le plus grand index ecrit en dernier
	{
		const FBuildingDesc& B = Buildings[Index];
		const int32 BTop = GetTopZ(B);
		if (BTop < O.Z || B.FoundationZ > OMax.Z) continue;
		const FBuildingDetail* D = Details.IsValidIndex(Index) ? Details[Index].Get() : nullptr;
		if (!D) continue;

		const SettlementRot::FPlanFrame Frame = BuildingFrame(B);
		if (Frame.bRot)
		{
			// Phase 5 : batiment tourne. On parcourt les echantillons de sa boite monde ; chaque colonne est ramenee
			// une fois dans le repere du batiment (WorldToPlan), puis on remonte la colonne comme MaterialAt : une boite
			// de mobilier (de pres) passe devant la coque de CE batiment, le batiment de plus grand index gagne en entier.
			FIntPoint WMin, WMax;
			BuildingBoundsXY(B, WMin, WMax);
			const int32 RX0 = FMath::Max(0, CeilDivInt(WMin.X - O.X, Step));
			const int32 RY0 = FMath::Max(0, CeilDivInt(WMin.Y - O.Y, Step));
			const int32 RZ0 = FMath::Max(0, CeilDivInt(B.FoundationZ - O.Z, Step));
			const int32 RX1 = FMath::Min(Size - 1, FloorDivInt(WMax.X - O.X, Step));
			const int32 RY1 = FMath::Min(Size - 1, FloorDivInt(WMax.Y - O.Y, Step));
			const int32 RZ1 = FMath::Min(Size - 1, FloorDivInt(BTop - O.Z, Step));
			const bool bFurniture = (LOD == 0 && Step == 1 && B.BuildStage == BuildStages::Done);
			for (int32 y = RY0; y <= RY1; ++y)
			{
				for (int32 x = RX0; x <= RX1; ++x)
				{
					const FIntPoint PL = Frame.WorldToPlan(O.X + x * Step, O.Y + y * Step);
					const int32 LX = PL.X - B.MinXY.X, LY = PL.Y - B.MinXY.Y;
					if (LX < 0 || LY < 0 || LX >= B.SizeXY.X || LY >= B.SizeXY.Y) continue;   // coin de la boite monde
					for (int32 z = RZ0; z <= RZ1; ++z)
					{
						const int32 GZ = O.Z + z * Step;
						uint8 Mat = 0;
						bool bSet = false;
						if (bFurniture)
						{
							const int32 LZ = GZ - B.BaseZ;
							for (int32 b = D->Boxes.Num() - 1; b >= 0 && !bSet; --b)
							{
								const FDetailBox& Bx = D->Boxes[b];
								if (LX >= Bx.X0 && LX <= Bx.X1 && LY >= Bx.Y0 && LY <= Bx.Y1 && LZ >= Bx.Z0 && LZ <= Bx.Z1)
								{
									Mat = Bx.Mat;
									bSet = true;
								}
							}
						}
						if (!bSet)
						{
							bSet = BuildingVoxel(B, *D, Materials, PL.X, PL.Y, GZ, LOD, Mat);
						}
						if (bSet)
						{
							Voxels[x + y * Size + z * Size * Size].Material.Id = Mat;
						}
					}
				}
			}
			continue;
		}

		// Echantillons i tels que O + i*Step tombe dans la boite du batiment.
		const int32 X0 = FMath::Max(0, CeilDivInt(B.MinXY.X - O.X, Step));
		const int32 Y0 = FMath::Max(0, CeilDivInt(B.MinXY.Y - O.Y, Step));
		const int32 Z0 = FMath::Max(0, CeilDivInt(B.FoundationZ - O.Z, Step));
		const int32 X1 = FMath::Min(Size - 1, FloorDivInt(B.MinXY.X + B.SizeXY.X - 1 - O.X, Step));
		const int32 Y1 = FMath::Min(Size - 1, FloorDivInt(B.MinXY.Y + B.SizeXY.Y - 1 - O.Y, Step));
		const int32 Z1 = FMath::Min(Size - 1, FloorDivInt(BTop - O.Z, Step));
		for (int32 z = Z0; z <= Z1; ++z)
		{
			const int32 GZ = O.Z + z * Step;
			for (int32 y = Y0; y <= Y1; ++y)
			{
				const int32 GY = O.Y + y * Step;
				for (int32 x = X0; x <= X1; ++x)
				{
					uint8 Mat = 0;
					if (BuildingVoxel(B, *D, Materials, O.X + x * Step, GY, GZ, LOD, Mat))
					{
						Voxels[x + y * Size + z * Size * Size].Material.Id = Mat;
					}
				}
			}
		}

		// Boites (mobilier, escaliers, foyer), de pres seulement : de loin, une maison est un volume plein.
		// Juste apres SA coque : meme priorite que MaterialAt (le batiment de plus grand index gagne en entier).
		if (LOD != 0 || Step != 1 || B.BuildStage != BuildStages::Done) continue;   // pas de mobilier en chantier
		for (const FDetailBox& Bx : D->Boxes)
		{
			const int32 BX0 = FMath::Max(B.MinXY.X + Bx.X0, O.X), BX1 = FMath::Min(B.MinXY.X + Bx.X1, OMax.X);
			const int32 BY0 = FMath::Max(B.MinXY.Y + Bx.Y0, O.Y), BY1 = FMath::Min(B.MinXY.Y + Bx.Y1, OMax.Y);
			const int32 BZ0 = FMath::Max(B.BaseZ + Bx.Z0, O.Z),   BZ1 = FMath::Min(B.BaseZ + Bx.Z1, OMax.Z);
			for (int32 GZ = BZ0; GZ <= BZ1; ++GZ)
				for (int32 GY = BY0; GY <= BY1; ++GY)
					for (int32 GX = BX0; GX <= BX1; ++GX)
						Voxels[(GX - O.X) + (GY - O.Y) * Size + (GZ - O.Z) * Size * Size].Material.Id = Bx.Mat;
		}
	}
}

// =====================================================================
//  Rues (option D, phase 3)
// =====================================================================

namespace
{
	const int32 StreetDX[4] = { -1, 1, 0, 0 };
	const int32 StreetDY[4] = { 0, 0, -1, 1 };

	// Terre battue : bord irregulier du cote des cellules qui ne sont pas des rues (herbe, jardin, facade).
	// Retrait = Base + 0..Ragged voxels, tire par troncons de 4 voxels le long du bord. Le hachage prend les
	// coordonnees MONDE du bord : meme trace a tous les LOD et de part et d'autre d'une limite de chunk.
	// Les paves, eux, couvrent toute la cellule : une rue de ville va d'une facade a l'autre.
	bool EarthEdgeCut(const FSettlementStreetGrid& S, int32 CX, int32 CY, uint8 Code, int32 IX, int32 IY, int32 GX, int32 GY)
	{
		const int32 Cell = S.CellVox;
		const int32 Base = (Code & StreetCell::Lane) ? Cell * 3 / 20 : 0;   // chemin des champs : 0,6 m d'herbe de chaque cote
		const int32 Ragged = Cell / 5;                                      // puis jusqu'a 0,8 m de plus, irregulier
		const int32 Dist[4] = { IX, Cell - 1 - IX, IY, Cell - 1 - IY };     // distance au bord -X, +X, -Y, +Y
		const int32 Along[4] = { GY, GY, GX, GX };                          // position le long de ce bord
		const int32 EdgeAt[4] = { CX, CX + 1, CY, CY + 1 };                 // indice de la ligne de bord dans la grille
		for (int32 d = 0; d < 4; ++d)
		{
			if (Dist[d] >= Base + Ragged) continue;                            // trop loin de ce bord pour etre rogne
			if (S.IsWalkable(CX + StreetDX[d], CY + StreetDY[d])) continue;    // la rue continue de ce cote : pas de bord
			const uint32 H = SettlementHash::Hash3((uint32)EdgeAt[d] ^ ((uint32)(d >> 1) << 30),
				(uint32)FloorDivInt(Along[d], 4), (uint32)S.SiteId ^ 0xED6Eu);
			const int32 Cut = Base + (int32)(SettlementHash::ToFloat01(H) * (float)(Ragged + 1));
			if (Dist[d] < Cut) return true;
		}
		return false;
	}
}

const FSettlementStreetGrid* FSettlementPlan::FindStreetGrid(int32 GX, int32 GY) const
{
	for (const TSharedPtr<const FSettlementStreetGrid, ESPMode::ThreadSafe>& Ptr : StreetGrids)
	{
		if (!Ptr.IsValid()) continue;
		const FSettlementStreetGrid& S = *Ptr;
		if (GX < S.WorldMin.X || GX > S.WorldMax.X || GY < S.WorldMin.Y || GY > S.WorldMax.Y) continue;   // tri rapide
		const FIntPoint C = S.CellOf(GX, GY);   // phase 5 : repere tourne du site
		if (S.In(C.X, C.Y))
		{
			return &S;
		}
	}
	return nullptr;
}

uint8 FSettlementPlan::StreetCellAt(int32 GX, int32 GY) const
{
	const FSettlementStreetGrid* S = FindStreetGrid(GX, GY);
	if (!S) return StreetCell::None;
	const FIntPoint C = S->CellOf(GX, GY);   // dans la grille : FindStreetGrid l'a verifie
	return S->Cells[S->Idx(C.X, C.Y)];
}

void FSettlementPlan::FillStreetSurfaces(int32 OX, int32 OY, int32 Step, int32 N, uint8* Surfaces) const
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Settlement_FillStreetSurfaces);
	if (!Surfaces || N <= 0 || Step <= 0) return;

	FillFieldSurfaces(OX, OY, Step, N, Surfaces);

	for (const TSharedPtr<const FSettlementStreetGrid, ESPMode::ThreadSafe>& Ptr : StreetGrids)
	{
		if (!Ptr.IsValid()) continue;
		const FSettlementStreetGrid& S = *Ptr;
		if (S.Frame.bRot)
		{
			// Phase 5 : grille tournee. Colonnes de la boite monde de la grille ; chacune ramenee dans le repere plan.
			const int32 RX0 = FMath::Max(0, CeilDivInt(S.WorldMin.X - OX, Step));
			const int32 RY0 = FMath::Max(0, CeilDivInt(S.WorldMin.Y - OY, Step));
			const int32 RX1 = FMath::Min(N - 1, FloorDivInt(S.WorldMax.X - OX, Step));
			const int32 RY1 = FMath::Min(N - 1, FloorDivInt(S.WorldMax.Y - OY, Step));
			for (int32 y = RY0; y <= RY1; ++y)
			{
				const int32 GY = OY + y * Step;
				for (int32 x = RX0; x <= RX1; ++x)
				{
					const int32 GX = OX + x * Step;
					const FIntPoint PL = S.Frame.WorldToPlan(GX, GY);
					const int32 LX = PL.X - S.OriginVox.X, LY = PL.Y - S.OriginVox.Y;
					if (LX < 0 || LY < 0) continue;
					const int32 CX = LX / S.CellVox, CY = LY / S.CellVox;
					if (CX >= S.G || CY >= S.G) continue;
					const uint8 Code = S.Cells[S.Idx(CX, CY)];
					if ((Code & StreetCell::KindMask) == 0) continue;
					const bool bPaved = (Code & StreetCell::Paved) != 0;
					// Bord de terre battue : hache sur les coordonnees PLAN (memes a tous les LOD, de part et d'autre
					// d'une limite de chunk, puisque WorldToPlan est un calcul entier).
					if (!bPaved && EarthEdgeCut(S, CX, CY, Code, LX - CX * S.CellVox, LY - CY * S.CellVox, PL.X, PL.Y)) continue;
					Surfaces[x + y * N] = bPaved ? Materials.Cobble : Materials.Earth;
				}
			}
			continue;
		}
		const int32 Extent = S.G * S.CellVox;   // cote de la grille, en voxels
		// Colonnes x telles que OX + x*Step tombe dans [Origin, Origin + Extent - 1] : le recouvrement seulement.
		const int32 X0 = FMath::Max(0, CeilDivInt(S.OriginVox.X - OX, Step));
		const int32 Y0 = FMath::Max(0, CeilDivInt(S.OriginVox.Y - OY, Step));
		const int32 X1 = FMath::Min(N - 1, FloorDivInt(S.OriginVox.X + Extent - 1 - OX, Step));
		const int32 Y1 = FMath::Min(N - 1, FloorDivInt(S.OriginVox.Y + Extent - 1 - OY, Step));
		for (int32 y = Y0; y <= Y1; ++y)
		{
			const int32 GY = OY + y * Step;
			const int32 LY = GY - S.OriginVox.Y;
			const int32 CY = LY / S.CellVox;
			for (int32 x = X0; x <= X1; ++x)
			{
				const int32 GX = OX + x * Step;
				const int32 LX = GX - S.OriginVox.X;
				const int32 CX = LX / S.CellVox;
				const uint8 Code = S.Cells[S.Idx(CX, CY)];
				if ((Code & StreetCell::KindMask) == 0) continue;
				const bool bPaved = (Code & StreetCell::Paved) != 0;
				if (!bPaved && EarthEdgeCut(S, CX, CY, Code, LX - CX * S.CellVox, LY - CY * S.CellVox, GX, GY)) continue;
				Surfaces[x + y * N] = bPaved ? Materials.Cobble : Materials.Earth;
			}
		}
	}
}

bool FSettlementPlan::IntersectsStreets(const FIntVector& MinVox, const FIntVector& MaxVox) const
{
	// Marge verticale : la surface imposee descend de 4 echantillons (32 voxels au LOD 3) et le sol d'une colonne
	// s'ecarte de celui du centre de sa cellule (2 m au plus entre deux cellules voisines).
	constexpr int32 ZMargin = 64;
	for (const FSettlementField& F : Fields)
	{
		if (MaxVox.Z < F.MinZ - ZMargin || MinVox.Z > F.MaxZ + ZMargin) continue;
		if (MaxVox.X >= F.WorldMin.X && MinVox.X <= F.WorldMax.X && MaxVox.Y >= F.WorldMin.Y && MinVox.Y <= F.WorldMax.Y) return true;
		if (MaxVox.X >= F.PathMin.X && MinVox.X <= F.PathMax.X && MaxVox.Y >= F.PathMin.Y && MinVox.Y <= F.PathMax.Y) return true;
	}
	for (const TSharedPtr<const FSettlementStreetGrid, ESPMode::ThreadSafe>& Ptr : StreetGrids)
	{
		if (!Ptr.IsValid()) continue;
		const FSettlementStreetGrid& S = *Ptr;
		if (MaxVox.Z < S.MinZ - ZMargin || MinVox.Z > S.MaxZ + ZMargin) continue;
		if (MaxVox.X < S.WorldMin.X || MinVox.X > S.WorldMax.X || MaxVox.Y < S.WorldMin.Y || MinVox.Y > S.WorldMax.Y) continue;
		// Cellules de la grille sous la boite : ses quatre coins ramenes dans le repere plan (grille tournee : une boite
		// plan un peu plus large, donc prudente).
		const FIntPoint K[4] = { S.CellOf(MinVox.X, MinVox.Y), S.CellOf(MaxVox.X, MinVox.Y), S.CellOf(MinVox.X, MaxVox.Y), S.CellOf(MaxVox.X, MaxVox.Y) };
		int32 KX0 = K[0].X, KX1 = K[0].X, KY0 = K[0].Y, KY1 = K[0].Y;
		for (int32 k = 1; k < 4; ++k)
		{
			KX0 = FMath::Min(KX0, K[k].X); KX1 = FMath::Max(KX1, K[k].X);
			KY0 = FMath::Min(KY0, K[k].Y); KY1 = FMath::Max(KY1, K[k].Y);
		}
		const int32 CX0 = FMath::Max(0, KX0), CY0 = FMath::Max(0, KY0);
		const int32 CX1 = FMath::Min(S.G - 1, KX1), CY1 = FMath::Min(S.G - 1, KY1);
		for (int32 CY = CY0; CY <= CY1; ++CY)
		{
			for (int32 CX = CX0; CX <= CX1; ++CX)
			{
				if (!S.IsWalkable(CX, CY)) continue;
				const int32 Z = S.GroundAt(CX, CY);
				if (MaxVox.Z >= Z - ZMargin && MinVox.Z <= Z + ZMargin) return true;
			}
		}
	}
	return false;
}

bool FSettlementPlan::NearestStreetCell(const FSettlementStreetGrid& S, int32 CX, int32 CY, int32 MaxRing, FIntPoint& OutCell)
{
	// Anneaux carres de rayon croissant ; dans un anneau, la cellule la plus proche (distance euclidienne), puis
	// le premier rencontre a egalite : resultat deterministe. Approche : un anneau plus loin peut cacher une cellule
	// a peine plus proche en diagonale (ecart < 1 cellule), sans importance pour un point de depart.
	for (int32 Ring = 0; Ring <= MaxRing; ++Ring)
	{
		int32 BestD2 = MAX_int32;
		for (int32 Dy = -Ring; Dy <= Ring; ++Dy)
		{
			for (int32 Dx = -Ring; Dx <= Ring; ++Dx)
			{
				if (FMath::Max(FMath::Abs(Dx), FMath::Abs(Dy)) != Ring) continue;   // le pourtour seulement
				if (!S.IsWalkable(CX + Dx, CY + Dy)) continue;
				const int32 D2 = Dx * Dx + Dy * Dy;
				if (D2 < BestD2) { BestD2 = D2; OutCell = FIntPoint(CX + Dx, CY + Dy); }
			}
		}
		if (BestD2 != MAX_int32) return true;
	}
	return false;
}

bool FSettlementPlan::FindNearestStreet(const FIntPoint& FromVox, int32 MaxDistVox, FIntVector& OutVox) const
{
	const FSettlementStreetGrid* S = FindStreetGrid(FromVox.X, FromVox.Y);
	if (!S) return false;
	const FIntPoint From = S->CellOf(FromVox.X, FromVox.Y);
	FIntPoint Cell;
	if (!NearestStreetCell(*S, From.X, From.Y, FMath::Max(1, MaxDistVox / S->CellVox), Cell)) return false;
	const FIntPoint C = S->CellCenter(Cell.X, Cell.Y);   // monde
	OutVox = FIntVector(C.X, C.Y, S->GroundAt(Cell.X, Cell.Y));
	return true;
}

bool FSettlementPlan::StreetViewAt(const FIntPoint& FromVox, int32 MaxDistVox, int32 MaxRunCells, FIntVector& OutVox, FVector2D& OutDir) const
{
	const FSettlementStreetGrid* S = FindStreetGrid(FromVox.X, FromVox.Y);
	if (!S) return false;
	const FIntPoint From = S->CellOf(FromVox.X, FromVox.Y);
	FIntPoint Cell;
	if (!NearestStreetCell(*S, From.X, From.Y, FMath::Max(1, MaxDistVox / S->CellVox), Cell)) return false;
	// Axe de la grille ou la rue continue le plus loin (MaxRunCells au plus), puis cet axe ramene dans le monde.
	int32 BestDir = 0, BestRun = -1;
	for (int32 d = 0; d < 4; ++d)
	{
		int32 Run = 0;
		while (Run < MaxRunCells && S->IsWalkable(Cell.X + StreetDX[d] * (Run + 1), Cell.Y + StreetDY[d] * (Run + 1)))
		{
			++Run;
		}
		if (Run > BestRun) { BestRun = Run; BestDir = d; }
	}
	const FIntPoint C = S->CellCenter(Cell.X, Cell.Y);
	OutVox = FIntVector(C.X, C.Y, S->GroundAt(Cell.X, Cell.Y));
	OutDir = S->Frame.DirToWorld((double)StreetDX[BestDir], (double)StreetDY[BestDir]);
	return true;
}

bool FSettlementPlan::FindStreetRoute(const FIntPoint& FromVox, const FIntPoint& ToVox, TArray<FIntVector>& OutPoints, int32* OutExpanded) const
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Settlement_FindStreetRoute);
	OutPoints.Reset();
	if (OutExpanded) *OutExpanded = 0;
	const FSettlementStreetGrid* SP = FindStreetGrid(FromVox.X, FromVox.Y);
	if (!SP || SP != FindStreetGrid(ToVox.X, ToVox.Y)) return false;   // deux sites differents : les grandes routes, pas ici
	const FSettlementStreetGrid& S = *SP;

	// Chaque bout ramene a la rue la plus proche : 8 cellules (32 m), de quoi sortir d'un jardin ou d'une maison.
	FIntPoint A, B;
	const FIntPoint FromCell = S.CellOf(FromVox.X, FromVox.Y), ToCell = S.CellOf(ToVox.X, ToVox.Y);
	if (!NearestStreetCell(S, FromCell.X, FromCell.Y, 8, A)) return false;
	if (!NearestStreetCell(S, ToCell.X, ToCell.Y, 8, B)) return false;

	// A* en 4-voisinage : jamais de diagonale, qui couperait l'angle d'une maison.
	// Cout d'un pas : 10, plus la pente (1 m de denivele sur une cellule de 4 m ajoute 7,5) : les PNJ preferent les
	// rues a plat quand le detour est court. Heuristique : 10 x distance de Manhattan, jamais superieure au vrai cout.
	// Memoire en TMap : on ne visite que les rues autour du trajet, pas toute la grille (560 000 cellules pour une cite).
	struct FNode { int32 Cost = MAX_int32; int32 Parent = INDEX_NONE; };
	struct FOpen { int32 F; int32 Cost; int32 Cell; };
	TMap<int32, FNode> Nodes;
	Nodes.Reserve(4096);
	TArray<FOpen> Open;
	auto Less = [](const FOpen& L, const FOpen& R) { return L.F != R.F ? L.F < R.F : L.Cell < R.Cell; };   // egalites : indice
	auto H = [&B](int32 X, int32 Y) { return 10 * (FMath::Abs(X - B.X) + FMath::Abs(Y - B.Y)); };

	const int32 Start = S.Idx(A.X, A.Y), Goal = S.Idx(B.X, B.Y);
	Nodes.Add(Start, FNode{ 0, INDEX_NONE });
	Open.HeapPush(FOpen{ H(A.X, A.Y), 0, Start }, Less);
	const int32 MaxExpanded = S.G * S.G;   // garde-fou : chaque cellule une fois au plus en pratique
	int32 Expanded = 0;
	bool bFound = false;
	while (Open.Num() > 0 && Expanded < MaxExpanded)
	{
		FOpen Cur;
		Open.HeapPop(Cur, Less, EAllowShrinking::No);
		if (Cur.Cost != Nodes.FindChecked(Cur.Cell).Cost) continue;   // entree perimee : deja atteinte moins cher
		++Expanded;
		if (Cur.Cell == Goal) { bFound = true; break; }
		const int32 X = Cur.Cell % S.G, Y = Cur.Cell / S.G;
		const int32 Z = S.GroundRel[Cur.Cell];
		for (int32 d = 0; d < 4; ++d)
		{
			const int32 NX = X + StreetDX[d], NY = Y + StreetDY[d];
			if (!S.IsWalkable(NX, NY)) continue;
			const int32 Ni = S.Idx(NX, NY);
			const int32 Climb = FMath::Abs((int32)S.GroundRel[Ni] - Z);
			const int32 NewCost = Cur.Cost + 10 + (30 * Climb) / FMath::Max(S.CellVox, 1);
			FNode& N = Nodes.FindOrAdd(Ni);
			if (NewCost >= N.Cost) continue;
			N.Cost = NewCost;
			N.Parent = Cur.Cell;
			Open.HeapPush(FOpen{ NewCost + H(NX, NY), NewCost, Ni }, Less);
		}
	}
	if (OutExpanded) *OutExpanded = Expanded;
	if (!bFound) return false;

	// Remontee arrivee -> depart, puis on ne garde que les changements de direction (et les deux bouts).
	TArray<int32> Cells;
	for (int32 c = Goal; c != INDEX_NONE; c = Nodes.FindChecked(c).Parent)
	{
		Cells.Add(c);
	}
	Algo::Reverse(Cells);
	for (int32 k = 0; k < Cells.Num(); ++k)
	{
		const int32 X = Cells[k] % S.G, Y = Cells[k] / S.G;
		if (k > 0 && k + 1 < Cells.Num())
		{
			const int32 PX = Cells[k - 1] % S.G, PY = Cells[k - 1] / S.G;
			const int32 NX = Cells[k + 1] % S.G, NY = Cells[k + 1] / S.G;
			if (X - PX == NX - X && Y - PY == NY - Y) continue;   // tout droit : point inutile
		}
		const FIntPoint C = S.CellCenter(X, Y);
		OutPoints.Add(FIntVector(C.X, C.Y, S.GroundAt(X, Y)));
	}
	return true;
}

uint32 FSettlementPlan::ComputeChecksum() const
{
	uint32 H = 0x12345u;
	for (int32 i = 0; i < Buildings.Num(); ++i)
	{
		const FBuildingDesc& B = Buildings[i];
		H = SettlementHash::Hash3(H ^ (uint32)B.Id,
			(uint32)B.MinXY.X ^ ((uint32)B.MinXY.Y << 1),
			(uint32)B.BaseZ ^ ((uint32)B.Type << 24) ^ ((uint32)B.SizeXY.X << 8));
		// L'identite entre dans la somme : un ecart de richesse ou d'etages entre machines se verra.
		H = SettlementHash::Hash3(H,
			(uint32)B.Wealth | ((uint32)B.Centrality << 8) | ((uint32)B.IdentityFlags << 16) | ((uint32)B.Style << 24),
			(uint32)B.Floors ^ ((uint32)B.FloorHeightVox << 8) ^ ((uint32)B.SettlementType << 16) ^ ((uint32)B.BuildStage << 24));
		// Champs absents jusqu'a la phase 1 de la mission : un ecart sur eux passait inapercu.
		H = SettlementHash::Hash3(H, (uint32)B.SizeXY.Y ^ ((uint32)B.Facing << 24), (uint32)B.FoundationZ);
		H = SettlementHash::Hash3(H, B.Seed, (uint32)B.SettlementId ^ ((uint32)B.CivicDistVox << 8));
		if (B.Yaw != 0)
		{
			// Phase 5 : la rotation entre dans la somme (seulement si elle existe : un plan sans rotation garde sa somme).
			H = SettlementHash::Hash3(H, (uint32)B.Yaw, (uint32)B.PivotXY.X ^ ((uint32)B.PivotXY.Y << 1));
		}
		if (Details.IsValidIndex(i) && Details[i].IsValid())
		{
			// Les interieurs aussi : un ecart de meubles entre machines se verra.
			H = SettlementHash::Hash3(H, (uint32)Details[i]->Boxes.Num(), (uint32)Details[i]->Holes.Num() ^ ((uint32)Details[i]->Walls.Num() << 8));
			// Et la composition (couche 1) : nombre de corps.
			H = SettlementHash::Hash3(H, (uint32)Details[i]->Bodies.Num(), 0xB0D1u);
		}
	}
	// Les rues aussi (option D, phase 3) : un pave d'un cote, de la terre de l'autre, et le sol ne serait plus le meme.
	for (const TSharedPtr<const FSettlementStreetGrid, ESPMode::ThreadSafe>& Ptr : StreetGrids)
	{
		if (!Ptr.IsValid()) continue;
		const FSettlementStreetGrid& S = *Ptr;
		H = SettlementHash::Hash3(H ^ (uint32)S.SiteId, (uint32)S.OriginVox.X ^ ((uint32)S.OriginVox.Y << 1), (uint32)S.G ^ ((uint32)S.CellVox << 16));
		if (S.Frame.bRot)
		{
			H = SettlementHash::Hash3(H, (uint32)S.Frame.C ^ ((uint32)S.Frame.S << 16), (uint32)S.Frame.Pivot.X ^ ((uint32)S.Frame.Pivot.Y << 1));
		}
		H = SettlementHash::Hash3(H, FCrc::MemCrc32(S.Cells.GetData(), S.Cells.Num()),
			FCrc::MemCrc32(S.GroundRel.GetData(), S.GroundRel.Num() * sizeof(int16)) ^ (uint32)S.BaseZ);
	}
	return H;
}

void FSettlementPlan::DrawDebug(const UWorld* World, const FVector& CenterCm, double RadiusCm, int32 VoxelSizeCm) const
{
#if ENABLE_DRAW_DEBUG
	if (!World) return;
	const double VS = (double)VoxelSizeCm;
	constexpr float Life = 30.f;

	for (const FSettlementSite& S : Sites)
	{
		FColor C = FColor::White;
		switch (S.Type)
		{
		case ESettlementType::Hamlet:  C = FColor(150, 255, 150); break;
		case ESettlementType::Village: C = FColor::Green;         break;
		case ESettlementType::Town:    C = FColor::Orange;        break;
		case ESettlementType::City:    C = FColor::Red;           break;
		case ESettlementType::Castle:  C = FColor::Purple;        break;
		}
		const FVector Pos(S.CenterVox.X * VS, S.CenterVox.Y * VS, S.GroundZ * VS + 500.0);
		DrawDebugCircle(World, Pos, S.RadiusVox * VS, 64, C, false, Life, 0, 50.f, FVector(1, 0, 0), FVector(0, 1, 0), false);
		DrawDebugString(World, Pos + FVector(0, 0, 2000), FString::Printf(TEXT("#%d %s%s%s"), S.Id,
			*UEnum::GetValueAsString(S.Type), S.bFortified ? TEXT(" [murs]") : TEXT(""), S.bHasCastle ? TEXT(" [chateau]") : TEXT("")),
			nullptr, C, Life);
		if (const FIntPoint* Civic = CivicCenters.Find(S.Id))
		{
			DrawDebugSphere(World, FVector(Civic->X * VS, Civic->Y * VS, S.GroundZ * VS + 800.0), 400.f, 12, FColor::Yellow, false, Life, 0, 30.f);
		}
	}
	for (const FRoadPath& Road : Roads)
	{
		for (int32 k = 0; k + 1 < Road.PointsXY.Num(); ++k)
		{
			const FVector PA(Road.PointsXY[k].X * VS, Road.PointsXY[k].Y * VS, Road.PointsZ[k] * VS + 300.0);
			const FVector PB(Road.PointsXY[k + 1].X * VS, Road.PointsXY[k + 1].Y * VS, Road.PointsZ[k + 1] * VS + 300.0);
			DrawDebugLine(World, PA, PB, Road.bMajor ? FColor::Yellow : FColor(180, 140, 60), false, Life, 0, Road.bMajor ? 60.f : 30.f);
		}
	}
	int32 Drawn = 0;
	const double R2 = RadiusCm * RadiusCm;
	for (const FBuildingDesc& B : Buildings)
	{
		const double Top = (double)GetTopZ(B);
		const FIntPoint CW = BuildingCenterXY(B);   // phase 5 : centre monde de l'emprise tournee
		const FVector Center((CW.X + 0.5) * VS, (CW.Y + 0.5) * VS, (B.BaseZ + (Top - B.BaseZ) * 0.5) * VS);
		if (FVector::DistSquared2D(Center, CenterCm) > R2) continue;
		const FVector Ext(B.SizeXY.X * 0.5 * VS, B.SizeXY.Y * 0.5 * VS, (Top - B.BaseZ) * 0.5 * VS);
		const bool bFort = B.Type == EBuildingType::WallSegment || B.Type == EBuildingType::Tower
			|| B.Type == EBuildingType::Gatehouse || B.Type == EBuildingType::Keep;
		// Logis colores par richesse : bleu = pauvre, jaune = riche. Echoppes en magenta.
		FColor C(B.Wealth, (uint8)(80 + B.Wealth / 2), (uint8)(255 - B.Wealth));
		if (B.IdentityFlags & BuildingIdFlags::ShopFront) C = FColor::Magenta;
		if (bFort) C = FColor(120, 120, 120);
		if (B.Type == EBuildingType::Church) C = FColor::Cyan;
		if (B.BuildStage != BuildStages::Done) C = FColor::Orange;   // chantier en cours
		const FQuat Rot(FVector::UpVector, SettlementRot::ToRadians(B.Yaw));
		DrawDebugBox(World, Center, Ext, Rot, C, false, Life, 0, 10.f);
		if (++Drawn >= 4000) break;
	}
#endif
}
