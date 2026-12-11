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

// Role d'un corps dans la composition du batiment. Ni replique ni sauvegarde : libre d'evoluer.
enum class EBodyRole : uint8
{
	Main     // corps principal : logis, nef, halle. (Phase 2 : appentis, aile en retour, tourelle, grange...)
};

// Un CORPS de batiment (couche 1 de la grammaire) : un volume sous un toit, dans la boite du desc.
// Coordonnees LOCALES incluses, comme FDetailBox : X et Y depuis MinXY, etages depuis BaseZ.
// Le rectangle est celui du TOIT, debords compris ; les murs sont en retrait de In* a l'interieur.
struct FBuildingBody
{
	int16 X0 = 0, Y0 = 0, X1 = -1, Y1 = -1;
	int16 InX0 = 0, InX1 = 0, InY0 = 0, InY1 = 0;   // retraits des murs (debords, contreforts)
	int16 Floors = 1;
	ERoofStyle Roof = ERoofStyle::Gable;
	bool bRidgeAlongX = true;
	// Pente en rapport ENTIER : PitchRise voxels de hauteur pour PitchRun voxels vers le faitage.
	uint8 PitchRise = (uint8)RoofPitchNum;
	uint8 PitchRun = (uint8)RoofPitchDen;
	int8 JettyFace = -1;        // face de l'encorbellement (0 -X, 1 +X, 2 -Y, 3 +Y) ; -1 : aucun
	int16 JettyDepth = 0;       // avancee de chaque etage sur celui du dessous, en voxels
	bool bButtresses = false;   // contreforts dans la bande de retrait des cotes d'egout
	EBodyRole Role = EBodyRole::Main;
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
	// Au plus 8 corps : MaterialAt les parcourt pour CHAQUE voxel (chemin de IsSolidWorld).
	static constexpr int32 MaxBodies = 8;

	// Couche 1 : les volumes du batiment. Vide pour les remparts, portes, tours et donjons (VoxWall / VoxTower).
	// En (LX, LY), c'est le DERNIER corps dont le rectangle contient le point qui decide (DetailBodyAt).
	TArray<FBuildingBody> Bodies;

	EFramingStyle Framing = EFramingStyle::Posts;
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

// Le corps qui decide en (LX, LY) : le DERNIER de la liste dont le rectangle contient le point
// (meme regle que les boites de detail : la derniere gagne). nullptr : aucun corps ici -> air.
FORCEINLINE const FBuildingBody* DetailBodyAt(const FBuildingDetail& D, int32 LX, int32 LY)
{
	for (int32 i = D.Bodies.Num() - 1; i >= 0; --i)
	{
		const FBuildingBody& Body = D.Bodies[i];
		if (LX >= Body.X0 && LX <= Body.X1 && LY >= Body.Y0 && LY <= Body.Y1)
		{
			return &Body;
		}
	}
	return nullptr;
}

// Hauteur du toit au-dessus du haut des murs du corps, a Dist voxels du bord. Division entiere : deterministe.
FORCEINLINE int32 BodyRiseAt(const FBuildingBody& Body, int32 Dist)
{
	return (Dist * (int32)Body.PitchRise) / FMath::Max((int32)Body.PitchRun, 1);
}

// Epaisseur verticale de la couverture : ceil(Rise / Run) + 1.
// D'une colonne a sa voisine, la surface monte d'au plus ceil(Rise / Run) voxels : avec cette epaisseur,
// les deux colonnes partagent toujours au moins une face, donc aucun trou traversant.
FORCEINLINE int32 BodyRoofThickness(const FBuildingBody& Body)
{
	const int32 Run = FMath::Max((int32)Body.PitchRun, 1);
	return ((int32)Body.PitchRise + Run - 1) / Run + 1;
}

// Hauteur maximale du toit du corps au-dessus de ses murs (le faitage). Borne superieure aussi pour une croupe.
FORCEINLINE int32 BodyRoofRise(const FBuildingBody& Body)
{
	const int32 Half = Body.bRidgeAlongX ? (Body.Y1 - Body.Y0) / 2 : (Body.X1 - Body.X0) / 2;
	return BodyRiseAt(Body, Half);
}

// Rectangle (inclus, local au batiment) des murs exterieurs du corps a l'etage Floor.
FORCEINLINE void BodyWallRect(const FBuildingBody& Body, int32 Floor, int32& X0, int32& Y0, int32& X1, int32& Y1)
{
	X0 = Body.X0 + Body.InX0;
	Y0 = Body.Y0 + Body.InY0;
	X1 = Body.X1 - Body.InX1;
	Y1 = Body.Y1 - Body.InY1;
	// Encorbellement : chaque etage deborde sur la rue de JettyDepth par rapport a celui du dessous.
	// Le dernier etage a le rectangle complet ; le rez-de-chaussee est le plus en retrait.
	if (Body.JettyFace >= 0 && Floor < Body.Floors - 1)
	{
		const int32 Inset = Body.JettyDepth * (Body.Floors - 1 - FMath::Max(Floor, 0));
		switch (Body.JettyFace)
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

// Hauteur (en voxels au-dessus du haut des murs du corps) de la surface du toit en (LX, LY), local au batiment.
// Le toit couvre tout le rectangle du corps : il part de 0 au bord du debord et monte vers le faitage.
FORCEINLINE int32 BodyRoofSurf(const FBuildingBody& Body, int32 LX, int32 LY)
{
	const int32 DX = FMath::Min(LX - Body.X0, Body.X1 - LX);
	const int32 DY = FMath::Min(LY - Body.Y0, Body.Y1 - LY);
	if (Body.Roof == ERoofStyle::Hip)
	{
		return BodyRiseAt(Body, FMath::Min(DX, DY));
	}
	return BodyRiseAt(Body, Body.bRidgeAlongX ? DY : DX);
}

VOXELMODULE_API FBuildingDetailPtr BuildBuildingDetail(const FBuildingDesc& B, const FSettlementMaterials& M);
