#pragma once

#include "CoreMinimal.h"
#include "Settlement/SettlementTypes.h"

enum class ERoofStyle : uint8
{
	Gable,   // deux pans
	Hip      // quatre pans (croupe)
};

enum class EFramingStyle : uint8
{
	Posts,   // poteaux seuls
	Braces,  // echarpes en diagonale
	Cross    // croix de Saint-Andre
};

// Boite pleine (ou VIDE si Mat == 0). Coordonnees LOCALES incluses :
// X et Y depuis MinXY, Z depuis BaseZ.
struct FDetailBox
{
	int16 X0 = 0, Y0 = 0, Z0 = 0;
	int16 X1 = -1, Y1 = -1, Z1 = -1;
	uint8 Mat = 0;
};

// Cloison interieure d'un voxel d'epaisseur, sur un etage.
struct FDetailWall
{
	int16 Floor = 0;
	uint8 Axis = 0;          // 0 : plan X = Pos (s'etend en Y) ; 1 : plan Y = Pos (s'etend en X)
	int16 Pos = 0;
	int16 From = 0;
	int16 To = -1;
	int16 DoorFrom = 0;      // ouverture (incluse) ; aucune si DoorTo < DoorFrom
	int16 DoorTo = -1;
};

// Tremie : trou dans le plancher de l'etage Floor (LZ = Floor * FloorHeight).
struct FDetailHole
{
	int16 Floor = 0;
	int16 X0 = 0, Y0 = 0, X1 = -1, Y1 = -1;
};

// Materiaux resolus a partir de l'identite (type de site, richesse, style).
struct FBuildingLook
{
	uint8 Ground = 0;          // murs du RDC (soubassement si bTimberGround)
	uint8 Upper = 0;           // murs des etages quand ils ne sont pas a colombages
	uint8 Frame = 0;           // pans de bois, poteaux, linteaux d'echoppe
	uint8 Infill = 0;          // remplissage entre les bois, cloisons
	uint8 Roof = 0;
	uint8 Trim = 0;            // appuis de fenetre, etal
	bool bTimberGround = false;
	bool bTimberUpper = false;
	int16 PlinthVox = 0;       // soubassement de pierre sous un RDC a colombages
};

// Tout ce qui se deduit d'un FBuildingDesc. Jamais replique, jamais sauvegarde.
struct FBuildingDetail
{
	int16 InX0 = 0, InX1 = 0, InY0 = 0, InY1 = 0;   // retraits des murs (debords, contreforts)
	int8 JettyFace = -1;
	int16 JettyDepth = 0;
	ERoofStyle Roof = ERoofStyle::Gable;
	EFramingStyle Framing = EFramingStyle::Posts;
	bool bRidgeAlongX = true;
	bool bButtresses = false;
	bool bHasChimney = false;
	int16 ChimX0 = 0, ChimY0 = 0, ChimX1 = -1, ChimY1 = -1;
	int16 ChimTopLZ = 0;
	int16 ShopFrom = 0, ShopTo = -1;   // echoppe : intervalle le long de la facade d'entree (RDC)
	int32 WallThickness = 2;
	FBuildingLook Look;

	// Fenetres des maisons (0 = regle commune de VoxHouse). Une maison = un rythme : deux voisines different.
	int16 WinPeriod = 0;       // pas entre deux baies, le long de la facade
	int16 WinWidth = 0;        // largeur d'une baie
	int16 WinPhase = 0;        // decalage du rythme
	uint8 WinSkipPerMille = 0; // baies murees / absentes, tirees par etage et par baie
	bool bShutters = false;    // volets ouverts, a plat de part et d'autre de la baie
	bool bMullion = false;     // croisee (meneau + traverse)

	TArray<FDetailWall> Walls;
	TArray<FDetailHole> Holes;
	TArray<FDetailBox> Boxes;   // ordre = priorite : la derniere boite qui contient un voxel gagne
};

using FBuildingDetailPtr = TSharedPtr<const FBuildingDetail, ESPMode::ThreadSafe>;

FORCEINLINE int32 WealthTier(uint8 Wealth)
{
	return Wealth < 85 ? 0 : (Wealth < 170 ? 1 : 2);
}

// Rectangle (inclus, local) des murs exterieurs a l'etage Floor.
FORCEINLINE void DetailWallRect(const FBuildingDesc& B, const FBuildingDetail& D, int32 Floor,
	int32& X0, int32& Y0, int32& X1, int32& Y1)
{
	X0 = D.InX0;
	Y0 = D.InY0;
	X1 = B.SizeXY.X - 1 - D.InX1;
	Y1 = B.SizeXY.Y - 1 - D.InY1;
	// Encorbellement : chaque etage deborde sur la rue de JettyDepth par rapport a celui du dessous.
	// Le dernier etage a le rectangle complet ; le rez-de-chaussee est le plus en retrait.
	if (D.JettyFace >= 0 && Floor < B.Floors - 1)
	{
		const int32 Inset = D.JettyDepth * (B.Floors - 1 - FMath::Max(Floor, 0));
		switch (D.JettyFace)
		{
		case 0:  X0 += Inset; break;
		case 1:  X1 -= Inset; break;
		case 2:  Y0 += Inset; break;
		default: Y1 -= Inset; break;
		}
	}
}

FORCEINLINE bool DetailInHole(const FBuildingDetail& D, int32 Floor, int32 LX, int32 LY)
{
	for (const FDetailHole& H : D.Holes)
	{
		if (H.Floor == Floor && LX >= H.X0 && LX <= H.X1 && LY >= H.Y0 && LY <= H.Y1)
		{
			return true;
		}
	}
	return false;
}

// Hauteur (en voxels au-dessus du haut des murs) de la surface du toit en (LX, LY).
FORCEINLINE int32 DetailRoofSurf(const FBuildingDesc& B, const FBuildingDetail& D, int32 LX, int32 LY)
{
	const int32 DX = FMath::Min(LX, B.SizeXY.X - 1 - LX);
	const int32 DY = FMath::Min(LY, B.SizeXY.Y - 1 - LY);
	if (D.Roof == ERoofStyle::Hip)
	{
		return RoofRiseAt(FMath::Min(DX, DY));
	}
	return RoofRiseAt(D.bRidgeAlongX ? DY : DX);
}

VOXELMODULE_API FBuildingDetailPtr BuildBuildingDetail(const FBuildingDesc& B, const FSettlementMaterials& M);
