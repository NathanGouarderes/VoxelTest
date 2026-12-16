#pragma once

#include "CoreMinimal.h"
#include "SettlementTypes.generated.h"

UENUM()
enum class ESettlementType : uint8
{
	Hamlet,
	Village,
	Town,
	City,
	Castle
};

UENUM()
enum class EBuildingType : uint8
{
	House,
	Farm,
	Workshop,
	Tavern,
	Church,
	Mill,
	MarketHall,
	Keep,
	Tower,
	WallSegment,
	Gatehouse,
	Outbuilding   // annexe au fond d'une parcelle (remise, cellier, grange) : 1 niveau, personne n'y loge.
	              // Ajoute A LA FIN : les valeurs deja ecrites (journal, sauvegardes) gardent leur sens.
};

UENUM()
enum class EBuildingStyle : uint8
{
	Timber,   // colombages (plaines du nord)
	Stone,    // tout pierre (montagne)
	Brick     // brique (plaines argileuses)
};

// Forme d'ensemble d'un site (option D, phase 4), inspiree de types reels du Moyen Age. Choisie a l'etape A, apres les
// routes, d'apres le relief, la mer, la defense et les routes du site (FSettlementGenerator::AssignForms).
UENUM()
enum class ETownForm : uint8
{
	Organic,        // ville « grandie » : quartiers irreguliers (Voronoi), comme avant la phase 4
	Bastide,        // ville neuve (Sud-Ouest, XIIIe s.) : damier d'ilots, place = un ilot laisse vide, enceinte rectangulaire
	Circulade,      // village en rond (Languedoc) : rues en anneaux autour de l'eglise, ruelles rayonnantes, enceinte ronde
	StreetVillage,  // village-rue : maisons des deux cotes de la route, parcelles en lanieres derriere, aucune autre rue
	Castelnau,      // village au pied du chateau : rues en arcs autour de la butte, petite place devant la porte
	Port,           // port de mer : quai le long du rivage, rues paralleles a l'eau, ruelles qui descendent au quai
	CastleOnly,     // chateau isole, sans village (son village naitra peut-etre de la croissance, phase 6)
	Capital         // option D, phase 6 : plan dessine a la main (carte texte, voir SettlementCapital.h)
};

// Option D, phase 6 : la capitale suit-elle le generateur procedural ou une carte texte dessinee a la main ?
UENUM()
enum class ESettlementCapitalMode : uint8
{
	Procedural,   // comme les autres villes
	TextMap       // Content/Settlement/Capitals/<CapitalMap>.txt (repli procedural si la carte manque ou est invalide)
};

// Bits de FBuildingDesc::IdentityFlags.
namespace BuildingIdFlags
{
	constexpr uint8 Assigned    = 1 << 0;   // identite calculee : ne plus y toucher
	constexpr uint8 MainStreet  = 1 << 1;   // facade sur une grande route
	constexpr uint8 RidgeAlongX = 1 << 2;   // faitage parallele a X
	constexpr uint8 ShopFront   = 1 << 3;   // echoppe au RDC
}

// Etat d'un chantier (FBuildingDesc::BuildStage). Seuls les logis passent par ces etapes.
namespace BuildStages
{
	constexpr uint8 Foundations = 0;    // terrassement, fondations, sol du RDC
	constexpr uint8 GroundFloor = 1;    // murs du rez-de-chaussee montes
	constexpr uint8 Walls       = 2;    // tous les etages, pas encore de toit
	constexpr uint8 Done        = 255;  // acheve (valeur par defaut : tout ce que genere la phase 1-5)
}

// Rotation des plans (option D, phase 5). Un angle est un Yaw en 1/4096 de tour (0,088 degre), sens trigonometrique
// (de +X vers +Y). Cosinus et sinus sont des entiers Q14 (16 384 = 1) lus dans une table : tout le passage monde <-> plan
// se fait en entiers, donc donne le meme voxel sur toutes les machines.
namespace SettlementRot
{
	constexpr int32 Steps = 4096;
	constexpr int64 One = 1 << 14;

	// Cosinus et sinus Q14 de Yaw. La table est remplie une fois, au premier appel (statique locale : sans course).
	VOXELMODULE_API void CosSin(uint16 Yaw, int32& OutC, int32& OutS);
	// Radians -> Yaw, arrondi au pas le plus proche et ramene dans [0, Steps).
	VOXELMODULE_API uint16 FromRadians(double Radians);
	// Yaw -> radians (affichage, debug).
	FORCEINLINE double ToRadians(uint16 Yaw) { return (double)(Yaw % Steps) * (2.0 * UE_DOUBLE_PI / Steps); }

	// Division entiere arrondie vers -infini (la division C++ tronque vers 0).
	FORCEINLINE int64 FloorDiv64(int64 A, int64 B)
	{
		const int64 Q = A / B;
		return (A % B != 0 && ((A < 0) != (B < 0))) ? Q - 1 : Q;
	}

	// Repere « plan » : le monde tourne de -Yaw autour de Pivot (voxels monde). Les emprises MinXY / SizeXY, la grille
	// du generateur et les grilles de rues sont donnees dans ce repere, ou les rues sont alignees sur les axes.
	// monde = Pivot + R(Yaw) (plan - Pivot). Yaw = 0 : plan = monde, sans aucun calcul.
	struct FPlanFrame
	{
		FIntPoint Pivot = FIntPoint::ZeroValue;
		int32 C = (int32)One;
		int32 S = 0;
		bool bRot = false;

		FPlanFrame() = default;
		FPlanFrame(uint16 Yaw, const FIntPoint& InPivot) : Pivot(InPivot)
		{
			bRot = (Yaw % Steps) != 0;
			if (bRot) CosSin(Yaw, C, S);
		}

		// Voxel monde -> voxel plan qui contient son centre. Demi-voxels pour que le centre (X + 0,5) soit entier.
		FORCEINLINE FIntPoint WorldToPlan(int32 GX, int32 GY) const
		{
			if (!bRot) return FIntPoint(GX, GY);
			const int64 DX = 2 * ((int64)GX - Pivot.X) + 1, DY = 2 * ((int64)GY - Pivot.Y) + 1;
			const int64 PX = (int64)C * DX + (int64)S * DY;    // R(-Yaw) : [c s ; -s c]
			const int64 PY = -(int64)S * DX + (int64)C * DY;
			return FIntPoint(Pivot.X + (int32)FloorDiv64(PX, 2 * One), Pivot.Y + (int32)FloorDiv64(PY, 2 * One));
		}
		// Point plan en demi-voxels (2 x la coordonnee) -> point monde en demi-voxels (arrondi au plus proche).
		FORCEINLINE void PlanToWorldHalf(int64 PX2, int64 PY2, int64& OutWX2, int64& OutWY2) const
		{
			if (!bRot) { OutWX2 = PX2; OutWY2 = PY2; return; }
			const int64 DX = PX2 - 2 * (int64)Pivot.X, DY = PY2 - 2 * (int64)Pivot.Y;
			OutWX2 = 2 * (int64)Pivot.X + FloorDiv64((int64)C * DX - (int64)S * DY + One / 2, One);   // R(Yaw) : [c -s ; s c]
			OutWY2 = 2 * (int64)Pivot.Y + FloorDiv64((int64)S * DX + (int64)C * DY + One / 2, One);
		}
		// Point plan en demi-voxels -> voxel monde qui le contient.
		FORCEINLINE FIntPoint PlanToWorld2(int64 PX2, int64 PY2) const
		{
			int64 WX2, WY2;
			PlanToWorldHalf(PX2, PY2, WX2, WY2);
			return FIntPoint((int32)FloorDiv64(WX2, 2), (int32)FloorDiv64(WY2, 2));
		}
		// Centre du voxel plan (X, Y) -> voxel monde.
		FORCEINLINE FIntPoint PlanToWorld(int32 X, int32 Y) const { return PlanToWorld2(2 * (int64)X + 1, 2 * (int64)Y + 1); }
		// Direction du plan -> direction monde (debug, camera : en flottants).
		FORCEINLINE FVector2D DirToWorld(double DX, double DY) const
		{
			const double Cf = (double)C / One, Sf = (double)S / One;
			return FVector2D(Cf * DX - Sf * DY, Sf * DX + Cf * DY);
		}
		// Boite monde (bornes incluses) qui contient le rectangle plan [Min, Min + Size). Tourne : les quatre coins,
		// plus un voxel de marge pour l'arrondi de WorldToPlan.
		void BoundsOf(const FIntPoint& Min, const FIntPoint& Size, FIntPoint& OutMin, FIntPoint& OutMax) const
		{
			if (!bRot)
			{
				OutMin = Min;
				OutMax = Min + Size - FIntPoint(1, 1);
				return;
			}
			const int64 X0 = 2 * (int64)Min.X, Y0 = 2 * (int64)Min.Y;
			const int64 X1 = 2 * ((int64)Min.X + Size.X), Y1 = 2 * ((int64)Min.Y + Size.Y);
			const FIntPoint K[4] = { PlanToWorld2(X0, Y0), PlanToWorld2(X1, Y0), PlanToWorld2(X0, Y1), PlanToWorld2(X1, Y1) };
			OutMin = K[0];
			OutMax = K[0];
			for (int32 k = 1; k < 4; ++k)
			{
				OutMin = FIntPoint(FMath::Min(OutMin.X, K[k].X), FMath::Min(OutMin.Y, K[k].Y));
				OutMax = FIntPoint(FMath::Max(OutMax.X, K[k].X), FMath::Max(OutMax.Y, K[k].Y));
			}
			OutMin -= FIntPoint(1, 1);
			OutMax += FIntPoint(1, 1);
		}
	};
}

// Un batiment = une boite + des regles. Toutes les coordonnees en VOXELS globaux.
// USTRUCT : il voyage dans le journal replique (phase 7).
USTRUCT()
struct VOXELMODULE_API FBuildingDesc
{
	GENERATED_BODY()

	UPROPERTY() int32 Id = 0;
	UPROPERTY() int32 SettlementId = INDEX_NONE;
	UPROPERTY() EBuildingType Type = EBuildingType::House;
	UPROPERTY() FIntPoint MinXY = FIntPoint::ZeroValue;   // coin min de l'emprise
	UPROPERTY() FIntPoint SizeXY = FIntPoint(80, 80);     // taille de l'emprise
	UPROPERTY() int32 BaseZ = 0;          // voxel du plancher du rez-de-chaussee
	UPROPERTY() int32 FoundationZ = 0;    // bas des fondations (<= BaseZ)
	UPROPERTY() int32 Floors = 1;
	UPROPERTY() int32 FloorHeightVox = 30;
	UPROPERTY() uint8 Facing = 0;         // 0 -X, 1 +X, 2 -Y, 3 +Y : cote de la porte / axe du passage
	UPROPERTY() uint32 Seed = 0;
	// Option D, phase 5 : MinXY, SizeXY et Facing sont donnes dans le repere tourne de Yaw (1/4096 de tour) autour de
	// PivotXY (voxels monde). Pivot = centre du site pour tous ses batiments : deux voisins partagent exactement la meme
	// rotation et se raccordent au voxel pres. Yaw = 0 : emprise alignee sur les axes du monde (PivotXY ignore).
	UPROPERTY() uint16 Yaw = 0;
	UPROPERTY() FIntPoint PivotXY = FIntPoint::ZeroValue;

	// ---- Identite : remplie par FSettlementPlan::AssignIdentity, repliquee avec le reste ----
	UPROPERTY() ESettlementType SettlementType = ESettlementType::Village;
	UPROPERTY() EBuildingStyle Style = EBuildingStyle::Timber;
	UPROPERTY() uint8 Wealth = 0;          // 0 misere .. 255 opulence
	UPROPERTY() uint8 Centrality = 0;      // 255 = sur la mairie, 0 = au bord du site
	UPROPERTY() int32 CivicDistVox = 0;    // distance au centre civique, en voxels
	UPROPERTY() uint8 IdentityFlags = 0;   // BuildingIdFlags

	// ---- Chantier (phase 7) : replique, donc tout le monde voit la meme etape ----
	UPROPERTY() uint8 BuildStage = BuildStages::Done;
};

// Repere d'un batiment, sa boite monde (bornes incluses) et le voxel monde de son centre.
FORCEINLINE SettlementRot::FPlanFrame BuildingFrame(const FBuildingDesc& B)
{
	return SettlementRot::FPlanFrame(B.Yaw, B.PivotXY);
}
FORCEINLINE void BuildingBoundsXY(const FBuildingDesc& B, FIntPoint& OutMin, FIntPoint& OutMax)
{
	BuildingFrame(B).BoundsOf(B.MinXY, B.SizeXY, OutMin, OutMax);
}
FORCEINLINE FIntPoint BuildingCenterXY(const FBuildingDesc& B)
{
	return BuildingFrame(B).PlanToWorld2(2 * (int64)B.MinXY.X + B.SizeXY.X, 2 * (int64)B.MinXY.Y + B.SizeXY.Y);
}
// Meme repere (meme rotation, meme pivot) : les emprises se comparent directement, au voxel pres.
FORCEINLINE bool SameBuildingFrame(const FBuildingDesc& A, const FBuildingDesc& B)
{
	const uint16 YA = A.Yaw % SettlementRot::Steps, YB = B.Yaw % SettlementRot::Steps;
	return YA == YB && (YA == 0 || A.PivotXY == B.PivotXY);
}

FORCEINLINE bool IsUrbanSettlement(ESettlementType T)
{
	return T == ESettlementType::Town || T == ESettlementType::City;
}

// Sans identite (ancien plan) : faitage selon le grand axe, comme avant.
FORCEINLINE bool BuildingRidgeAlongX(const FBuildingDesc& B)
{
	if (B.IdentityFlags & BuildingIdFlags::Assigned)
	{
		return (B.IdentityFlags & BuildingIdFlags::RidgeAlongX) != 0;
	}
	return B.SizeXY.X >= B.SizeXY.Y;
}

// Demi-portee perpendiculaire au faitage, en voxels.
FORCEINLINE int32 BuildingRoofHalfSpan(const FBuildingDesc& B)
{
	return (BuildingRidgeAlongX(B) ? B.SizeXY.Y : B.SizeXY.X) / 2;
}

// Pente des toits : 3 de hauteur pour 2 de distance au bord (~56 degres), celle des toits de tuile
// et d'ardoise du nord de la France. Une seule definition : surface du toit ET borne de hauteur.
constexpr int32 RoofPitchNum = 3;
constexpr int32 RoofPitchDen = 2;
FORCEINLINE int32 RoofRiseAt(int32 DistToEdge)
{
	return (DistToEdge * RoofPitchNum) / RoofPitchDen;
}

// Hauteur max du toit au-dessus du haut des murs.
FORCEINLINE int32 BuildingRoofRise(const FBuildingDesc& B)
{
	return RoofRiseAt(BuildingRoofHalfSpan(B));
}

// Identifiants de materiaux : DOIVENT correspondre a ta UVoxelMaterialLibrary
// (meme indice dans la Texture2DArray et dans Physics / Gameplay / DebugNames).
// Ce sont des valeurs PAR DEFAUT : regle-les dans l'editeur, sur le ChunckManager.
//
// Indices releves sur ta Texture2DArray (TT2D_VoxelAlbedo, nuancier pose en jeu le 13/12/2026) :
//   1 herbe, 2 gravier gris, 3 terre, 4 roche alteree (olive sombre), 5 tuile rouge, 6 gris sombre (ardoise),
//   7 planches de bois, 8 pierre grise, 9 calcaire creme, 10 noir. Au-dela de 10, la texture affichee est l'herbe.
// Avant, Stone et Foundation valaient 1 (herbe) et Slate, Ashlar, Daub 11 a 13 (hors du tableau, herbe aussi) :
// les sites batis en pierre (au-dessus de StoneStyleAltitudeVox) sortaient entierement verts, toits compris.
// Pas encore de texture propre pour le torchis ni la brique : ils empruntent la terre et la tuile.
USTRUCT(BlueprintType)
struct VOXELMODULE_API FSettlementMaterials
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere) uint8 Stone = 8;    // moellons : pierre grise
	UPROPERTY(EditAnywhere) uint8 Cobble = 2;   // paves : gravier gris
	UPROPERTY(EditAnywhere) uint8 Wood = 7;     // planches
	UPROPERTY(EditAnywhere) uint8 Plaster = 9;  // enduit clair : calcaire creme
	UPROPERTY(EditAnywhere) uint8 Roof = 5;     // tuile
	UPROPERTY(EditAnywhere) uint8 Foundation = 8;
	UPROPERTY(EditAnywhere) uint8 Cloth = 4;
	UPROPERTY(EditAnywhere) uint8 Iron = 10;
	UPROPERTY(EditAnywhere) uint8 Hay = 9;
	UPROPERTY(EditAnywhere) uint8 Thatch = 9;   // chaume : paille claire
	UPROPERTY(EditAnywhere) uint8 Brick = 5;    // provisoire : tuile
	UPROPERTY(EditAnywhere) uint8 Slate = 6;    // ardoise
	UPROPERTY(EditAnywhere) uint8 Ashlar = 9;   // pierre de taille : calcaire
	UPROPERTY(EditAnywhere) uint8 Daub = 3;     // torchis : terre (provisoire)
	UPROPERTY(EditAnywhere) uint8 Earth = 3;    // terre battue des rues de village et des chemins (option D, phase 3)
};

USTRUCT(BlueprintType)
struct VOXELMODULE_API FSettlementIdentityParams
{
	GENERATED_BODY()

	// Au-dessus de cette altitude (voxels), le site batit en pierre.
	UPROPERTY(EditAnywhere, Category = "Identite") int32 StoneStyleAltitudeVox = 4000;
	// Part des sites de plaine qui batissent en brique.
	UPROPERTY(EditAnywhere, Category = "Identite", meta = (ClampMin = "0", ClampMax = "1")) float BrickStyleChance = 0.2f;
	// Distance devant la facade ou l'on cherche une grande route.
	UPROPERTY(EditAnywhere, Category = "Identite") int32 MainStreetReachVox = 40;

	// Richesse de base par type de site (0..255).
	UPROPERTY(EditAnywhere, Category = "Identite") int32 WealthHamlet = 35;
	UPROPERTY(EditAnywhere, Category = "Identite") int32 WealthVillage = 65;
	UPROPERTY(EditAnywhere, Category = "Identite") int32 WealthTown = 105;
	UPROPERTY(EditAnywhere, Category = "Identite") int32 WealthCity = 135;
	UPROPERTY(EditAnywhere, Category = "Identite") int32 WealthCastle = 80;
};

// Croissance des agglomerations par leurs habitants (phases 6 et 7).
// Valeurs de depart calees sur la France des XIIe-XIIIe siecles : les campagnes croissent de 2 a 4 pour mille par an,
// les villes d'environ 10 pour mille grace a l'exode rural (Paris : x8 entre 1100 et 1328), les hameaux stagnent.
USTRUCT(BlueprintType)
struct VOXELMODULE_API FSettlementGrowthParams
{
	GENERATED_BODY()

	// ---- Phase 6 : histoire acceleree, jouee a la generation sur TOUTES les machines (deterministe) ----
	UPROPERTY(EditAnywhere, Category = "Croissance|Histoire") int32 HistoryYears = 80;

	// ---- Demographie (pour mille par an) ----
	UPROPERTY(EditAnywhere, Category = "Croissance|Demographie") int32 NaturalGrowthPerMille = 4;
	UPROPERTY(EditAnywhere, Category = "Croissance|Demographie") int32 MigrationHamletPerMille = -3;
	UPROPERTY(EditAnywhere, Category = "Croissance|Demographie") int32 MigrationVillagePerMille = -2;
	UPROPERTY(EditAnywhere, Category = "Croissance|Demographie") int32 MigrationTownPerMille = 3;
	UPROPERTY(EditAnywhere, Category = "Croissance|Demographie") int32 MigrationCityPerMille = 5;
	UPROPERTY(EditAnywhere, Category = "Croissance|Demographie") int32 MigrationCastlePerMille = 4;   // castelnau : on vient s'abriter au pied du chateau
	UPROPERTY(EditAnywhere, Category = "Croissance|Demographie") int32 PersonsPerHousehold = 5;
	UPROPERTY(EditAnywhere, Category = "Croissance|Demographie") int32 InitialOccupancyPerMille = 900;
	UPROPERTY(EditAnywhere, Category = "Croissance|Demographie") int32 BuildTriggerPerMille = 950;      // occupation qui declenche un chantier
	UPROPERTY(EditAnywhere, Category = "Croissance|Demographie") int32 OvercrowdingStopPerMille = 1200; // au-dela : plus de croissance (epidemies, disettes)

	// ---- Rythme de construction ----
	UPROPERTY(EditAnywhere, Category = "Croissance|Chantiers") int32 MaxBuildsPerYearHamlet = 1;
	UPROPERTY(EditAnywhere, Category = "Croissance|Chantiers") int32 MaxBuildsPerYearVillage = 2;
	UPROPERTY(EditAnywhere, Category = "Croissance|Chantiers") int32 MaxBuildsPerYearTown = 10;
	UPROPERTY(EditAnywhere, Category = "Croissance|Chantiers") int32 MaxBuildsPerYearCity = 40;
	UPROPERTY(EditAnywhere, Category = "Croissance|Chantiers") int32 MaxBuildsPerYearCastle = 1;
	UPROPERTY(EditAnywhere, Category = "Croissance|Chantiers") int32 MaxProjectsHamlet = 1;
	UPROPERTY(EditAnywhere, Category = "Croissance|Chantiers") int32 MaxProjectsVillage = 1;
	UPROPERTY(EditAnywhere, Category = "Croissance|Chantiers") int32 MaxProjectsTown = 4;
	UPROPERTY(EditAnywhere, Category = "Croissance|Chantiers") int32 MaxProjectsCity = 12;
	UPROPERTY(EditAnywhere, Category = "Croissance|Chantiers") int32 MaxProjectsCastle = 1;
	UPROPERTY(EditAnywhere, Category = "Croissance|Chantiers") int32 FoundationDays = 15;    // jours de jeu par etape
	UPROPERTY(EditAnywhere, Category = "Croissance|Chantiers") int32 GroundFloorDays = 30;
	UPROPERTY(EditAnywhere, Category = "Croissance|Chantiers") int32 WallsAndRoofDays = 60;
	UPROPERTY(EditAnywhere, Category = "Croissance|Chantiers") int32 SurelevationMinCentrality = 150;   // seuls les quartiers centraux se surelevent
	UPROPERTY(EditAnywhere, Category = "Croissance|Chantiers") int32 MaxFloors = 4;   // R+3 : au-dela, ce ne sont plus des maisons medievales

	// ---- Lots de faubourg le long des routes ----
	UPROPERTY(EditAnywhere, Category = "Croissance|Faubourgs") float RoadLotFrontageM = 7.f;
	UPROPERTY(EditAnywhere, Category = "Croissance|Faubourgs") float RoadLotDepthM = 10.f;
	UPROPERTY(EditAnywhere, Category = "Croissance|Faubourgs") float RoadLotGapM = 2.f;
	UPROPERTY(EditAnywhere, Category = "Croissance|Faubourgs") float FaubourgReach = 1.8f;   // jusqu'ou, en rayons de site

	// ---- Phase 7 : temps reel (serveur) ----
	UPROPERTY(EditAnywhere, Category = "Croissance|Temps reel") bool bLiveGrowth = true;
	UPROPERTY(EditAnywhere, Category = "Croissance|Temps reel") float GameDaysPerRealHour = 1.f;   // decision du projet : 1 h reelle = 1 jour
	UPROPERTY(EditAnywhere, Category = "Croissance|Temps reel") float LiveSpeedMultiplier = 1.f;   // pour les tests (Settlement.Growth.Speed)
};

// Types de lots de croissance, dans l'ordre ou une ville medievale les remplit.
namespace GrowthLotKind
{
	constexpr uint8 IntraMuros = 0;   // dent creuse a l'interieur de l'enceinte
	constexpr uint8 Open       = 1;   // jardin ou champ dans le site, hors enceinte (ou site sans enceinte)
	constexpr uint8 RoadSide   = 2;   // faubourg / village-rue le long d'une route sortante
	constexpr uint8 Count      = 3;
}

USTRUCT(BlueprintType)
struct VOXELMODULE_API FSettlementParams
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere) int32 Seed = 20261210;

	// Region generee (fixe et identique pour tous, comme les rivieres v1).
	UPROPERTY(EditAnywhere) FVector2D RegionCenterM = FVector2D::ZeroVector;
	UPROPERTY(EditAnywhere) float RegionHalfSizeM = 10000.f;

	// Phase 1 : sites
	UPROPERTY(EditAnywhere) float SiteCellM = 100.f;
	UPROPERTY(EditAnywhere) int32 MaxCities = 1;
	UPROPERTY(EditAnywhere) int32 MaxTowns = 3;
	UPROPERTY(EditAnywhere) int32 MaxCastles = 4;
	UPROPERTY(EditAnywhere) int32 MaxVillages = 12;
	UPROPERTY(EditAnywhere) int32 MaxHamlets = 20;
	UPROPERTY(EditAnywhere) float CitySpacingM = 8000.f;
	UPROPERTY(EditAnywhere) float TownSpacingM = 4000.f;
	UPROPERTY(EditAnywhere) float CastleSpacingM = 3000.f;
	UPROPERTY(EditAnywhere) float VillageSpacingM = 1500.f;
	UPROPERTY(EditAnywhere) float HamletSpacingM = 700.f;
	UPROPERTY(EditAnywhere) float MaxSiteSlope = 0.12f;          // pente (m/m) au-dela : score de planeite nul
	UPROPERTY(EditAnywhere) float WaterRangeM = 600.f;
	UPROPERTY(EditAnywhere) float DefenseProminenceM = 40.f;     // proeminence qui donne une defense maximale

	// Phase 2 : routes
	UPROPERTY(EditAnywhere) float RoadCellM = 20.f;
	UPROPERTY(EditAnywhere) float RoadSearchMarginM = 2000.f;
	UPROPERTY(EditAnywhere) float RoadSlopePenalty = 40.f;
	UPROPERTY(EditAnywhere) float MaxRoadSlope = 0.3f;
	UPROPERTY(EditAnywhere) float MaxRoadLengthM = 15000.f;

	// Phases 3 a 5 : plan des sites
	UPROPERTY(EditAnywhere) float LotCellM = 4.f;
	UPROPERTY(EditAnywhere) int32 MaxBuildingsPerSite = 20000;
	UPROPERTY(EditAnywhere) float WallHeightM = 8.f;
	UPROPERTY(EditAnywhere) float TowerExtraM = 4.f;
	UPROPERTY(EditAnywhere) int32 TowerEvery = 6;
	UPROPERTY(EditAnywhere) float CastleHalfSizeM = 28.f;
	UPROPERTY(EditAnywhere) float CityCastleHalfSizeM = 40.f;
	UPROPERTY(EditAnywhere) float KeepSizeM = 14.f;

	// Ilots de 50 x 100 m environ, comme dans les villes medievales : la coupe d'un ilot trop profond passe par son
	// milieu, donc un ilot fini fait de BlockMaxDepthM a 2 x BlockMaxDepthM de large ; chaque rive y loge des parcelles
	// de 16 a 32 m de fond (phase 2). Avec 20 m (phase 1 seule), les ilots ne faisaient que ~24 m : pas de jardins.
	// Ilots (option D, phase 1) : des rues sont taillees dans chaque quartier jusqu'a ce qu'aucune cellule libre ne
	// soit a plus de BlockMaxDepthM d'une rue, et qu'aucun ilot ne depasse BlockMaxLengthM de long. Avant, seules les
	// frontieres entre quartiers etaient des rues : l'interieur des quartiers (300 m en ville) restait vide.
	// Bourgs et cites : ces tailles valent dans le coeur (dans l'enceinte, ou a 35 % du rayon si le site n'est pas
	// fortifie). Dans un anneau de FaubourgRingFrac (fraction du rayon du site) autour du coeur, elles grandissent
	// lineairement jusqu'a x OuterBlockScale. Au-dela : aucune rue taillee, ce sont les champs (seuls les chemins
	// entre quartiers et les routes y passent, avec les faubourgs le long des routes). Sans cette limite, toute la
	// cite (1,2 km de rayon) etait quadrillee et atteignait MaxBuildingsPerSite.
	// Villages : les deux longueurs x VillageBlockScale partout (ilots plus larges, plus de jardins). Hameaux : rien.
	UPROPERTY(EditAnywhere, Category = "Ilots") float BlockMaxDepthM = 32.f;
	UPROPERTY(EditAnywhere, Category = "Ilots") float BlockMaxLengthM = 96.f;
	UPROPERTY(EditAnywhere, Category = "Ilots") float FaubourgRingFrac = 0.2f;
	UPROPERTY(EditAnywhere, Category = "Ilots") float OuterBlockScale = 3.f;
	UPROPERTY(EditAnywhere, Category = "Ilots") float VillageBlockScale = 1.5f;
	// Phase D3 : longueur maximale d'un raccord taille pour relier un morceau isole du reseau de rues (place entouree de
	// maisons, ruelle coupee). Au-dela, le morceau reste a part (le journal le compte).
	UPROPERTY(EditAnywhere, Category = "Ilots") float StreetLinkMaxM = 120.f;

	// Parcelles en lanieres (option D, phase 2). Une parcelle part de la rue et s'enfonce jusqu'au milieu de l'ilot,
	// au plus PlotDepthCoreM au coeur, PlotDepthOuterM au bord des faubourgs, aux champs et pour les fermes.
	// La maison est sur la rue (HouseDepthMinM a HouseDepthMaxM de profondeur) ; derriere : cour et jardin, et une
	// annexe au fond avec une chance OutbuildingChance* s'il reste OutbuildingMinYardM de cour.
	// Ecart entre maisons : au coeur, un passage de PassageWidthM dans une parcelle sur PassageChanceCore (sinon mur
	// mitoyen, comme dans les villes d'alors) ; dans les faubourgs, toujours, de PassageWidthM a DetachedGapM au bord.
	// Densite : une parcelle est batie avec la chance PlotBuildChanceCore au coeur, PlotBuildChanceOuter au bord des
	// faubourgs, 75 % de celle-ci aux champs ; sinon c'est un jardin, et un lot pour la croissance.
	UPROPERTY(EditAnywhere, Category = "Parcelles") float PlotFrontageM = 8.f;
	UPROPERTY(EditAnywhere, Category = "Parcelles") float WidePlotChance = 0.15f;   // parcelle d'une cellule de plus
	UPROPERTY(EditAnywhere, Category = "Parcelles") float PlotDepthCoreM = 32.f;
	UPROPERTY(EditAnywhere, Category = "Parcelles") float PlotDepthOuterM = 48.f;
	UPROPERTY(EditAnywhere, Category = "Parcelles") float HouseDepthMinM = 8.f;
	UPROPERTY(EditAnywhere, Category = "Parcelles") float HouseDepthMaxM = 12.f;
	UPROPERTY(EditAnywhere, Category = "Parcelles") float PassageChanceCore = 0.35f;
	UPROPERTY(EditAnywhere, Category = "Parcelles") float PassageWidthM = 1.2f;
	UPROPERTY(EditAnywhere, Category = "Parcelles") float DetachedGapM = 3.f;
	UPROPERTY(EditAnywhere, Category = "Parcelles") float PlotBuildChanceCore = 0.9f;
	UPROPERTY(EditAnywhere, Category = "Parcelles") float PlotBuildChanceOuter = 0.4f;
	UPROPERTY(EditAnywhere, Category = "Parcelles") float OutbuildingChanceCore = 0.25f;
	UPROPERTY(EditAnywhere, Category = "Parcelles") float OutbuildingChanceOuter = 0.6f;
	UPROPERTY(EditAnywhere, Category = "Parcelles") float OutbuildingMinYardM = 4.f;

	// Formes de villes (option D, phase 4). Choix : voir ETownForm et FSettlementGenerator::AssignForms.
	// Bastide (bourgs plats) : damier d'ilots de BastideBlockLongM x BastideBlockShortM (rues de 4 m entre eux), sur un
	// rectangle de BastideHalfLongFrac x BastideHalfShortFrac du rayon du site (demi-cotes). Monpazier : 400 x 220 m.
	UPROPERTY(EditAnywhere, Category = "Formes") float BastideChance = 0.5f;
	UPROPERTY(EditAnywhere, Category = "Formes") float BastideMinFlat = 0.6f;
	UPROPERTY(EditAnywhere, Category = "Formes") float BastideBlockLongM = 72.f;
	UPROPERTY(EditAnywhere, Category = "Formes") float BastideBlockShortM = 40.f;
	UPROPERTY(EditAnywhere, Category = "Formes") float BastideHalfLongFrac = 0.5f;
	UPROPERTY(EditAnywhere, Category = "Formes") float BastideHalfShortFrac = 0.32f;
	// Circulade (villages perches ou au hasard) : anneaux de CirculadeRingM (une rue + deux rangs de parcelles) jusqu'a
	// CirculadeRadiusFrac du rayon ; chaque anneau coupe par des ruelles tous les CirculadeSectorM environ.
	UPROPERTY(EditAnywhere, Category = "Formes") float CirculadeChance = 0.25f;
	UPROPERTY(EditAnywhere, Category = "Formes") float CirculadeMinDefense = 0.3f;
	UPROPERTY(EditAnywhere, Category = "Formes") float CirculadeRadiusFrac = 0.6f;
	UPROPERTY(EditAnywhere, Category = "Formes") float CirculadeRingM = 20.f;
	UPROPERTY(EditAnywhere, Category = "Formes") float CirculadeSectorM = 48.f;
	// Village-rue : village traverse par au moins une route.
	UPROPERTY(EditAnywhere, Category = "Formes") float StreetVillageChance = 0.5f;
	// Castelnau : chateau isole qui recoit un village (rayon porte a celui d'un village si la place est libre).
	UPROPERTY(EditAnywhere, Category = "Formes") float CastelnauChance = 0.7f;
	UPROPERTY(EditAnywhere, Category = "Formes") int32 CastelnauRings = 3;
	// Port : au moins PortMinSeaFrac du disque du site en mer. Quai de QuayWidthM ; PortBands rues paralleles au rivage,
	// tous les PortBandM.
	UPROPERTY(EditAnywhere, Category = "Formes") float PortMinSeaFrac = 0.08f;
	UPROPERTY(EditAnywhere, Category = "Formes") float QuayWidthM = 8.f;
	UPROPERTY(EditAnywhere, Category = "Formes") float PortBandM = 28.f;
	UPROPERTY(EditAnywhere, Category = "Formes") int32 PortBands = 3;

	// Capitale (option D, phase 6). Choisi a la generation : CapitalMode, ou la cvar Settlement.Capital qui le remplace.
	// Le site est CapitalSiteId, ou (-1) la premiere cite, a defaut le premier bourg. La carte est lue dans
	// Content/Settlement/Capitals/<CapitalMap>.txt, sur chaque machine : le fichier doit etre le meme partout.
	UPROPERTY(EditAnywhere, Category = "Capitale") ESettlementCapitalMode CapitalMode = ESettlementCapitalMode::Procedural;
	UPROPERTY(EditAnywhere, Category = "Capitale") FString CapitalMap = TEXT("Aurelle");
	UPROPERTY(EditAnywhere, Category = "Capitale") int32 CapitalSiteId = -1;

	// Identite des batiments (richesse, style, hauteur, echoppes...)
	UPROPERTY(EditAnywhere, Category = "Settlement|Identite") FSettlementIdentityParams Identity;

	// Croissance par les habitants : histoire (phase 6) et temps reel (phase 7)
	UPROPERTY(EditAnywhere, Category = "Settlement|Croissance") FSettlementGrowthParams Growth;
};

// Pas besoin de reflexion : jamais replique (recalcule a l'identique partout).
struct FSettlementSite
{
	int32 Id = INDEX_NONE;
	ESettlementType Type = ESettlementType::Village;
	FIntPoint CenterVox = FIntPoint::ZeroValue;
	int32 RadiusVox = 0;
	int32 GroundZ = 0;
	bool bFortified = false;
	bool bHasCastle = false;
	float Score = 0.f;
	float Defense = 0.f;
	float Water = 0.f;
	float Flat = 0.f;        // planeite au centre, 0..1 (phase 4 : les bastides veulent du plat)
	float SeaFrac = 0.f;     // part du disque du site en mer (phase 4 : ports)
	uint16 Yaw = 0;          // phase 5 : orientation de son plan (rues), 1/4096 de tour autour de CenterVox
	uint32 Seed = 0;
	ETownForm Form = ETownForm::Organic;   // option D, phase 4
};

struct FRoadPath
{
	TArray<FIntPoint> PointsXY;   // voxels
	TArray<int32> PointsZ;        // altitude lissee (voxels)
	int32 HalfWidthVox = 15;
	int32 SiteA = INDEX_NONE;
	int32 SiteB = INDEX_NONE;
	bool bMajor = false;
};

// Code d'une cellule de rue (option D, phase 3), un octet par cellule de FSettlementStreetGrid.
// Bits 0-1 : nature ; les autres : sol et usage. 0 = pas une rue : le terrain garde sa propre surface.
namespace StreetCell
{
	constexpr uint8 None     = 0;
	constexpr uint8 Street   = 1;        // rue, ruelle, chemin entre les parcelles
	constexpr uint8 Plaza    = 2;        // place (marche, parvis)
	constexpr uint8 KindMask = 3;
	constexpr uint8 Paved    = 1 << 2;   // pave (dans l'enceinte, coeur des bourgs, places des bourgs) ; sinon terre battue
	constexpr uint8 Lane     = 1 << 3;   // chemin de terre etroit des champs (2 a 3 m au lieu des 4 m de la cellule)
	constexpr uint8 Road     = 1 << 4;   // une grande route passe ici (porte, traversee) : info pour les PNJ
}

// Rues d'un site, figees a la generation (option D, phase 3). Grille carree de cellules de LotCellM (4 m), la meme que
// celle du generateur : une rue y est une suite de cellules, jamais un segment. Immuable une fois publiee : le plan la
// partage par pointeur (copier le plan pour la croissance ne copie pas ces tableaux).
struct FSettlementStreetGrid
{
	int32 SiteId = INDEX_NONE;
	FIntPoint OriginVox = FIntPoint::ZeroValue;   // coin min de la cellule (0, 0), dans le repere plan du site
	int32 CellVox = 40;
	SettlementRot::FPlanFrame Frame;                  // phase 5 : repere du site (rotation autour de son centre)
	FIntPoint WorldMin = FIntPoint::ZeroValue;    // boite monde de la grille (bornes incluses) : tri rapide
	FIntPoint WorldMax = FIntPoint::ZeroValue;
	int32 G = 0;                                  // G x G cellules
	int32 BaseZ = 0;                              // reference des altitudes (sol du site)
	int32 MinZ = 0, MaxZ = 0;                     // sol le plus bas / le plus haut des cellules de rue (voxels)
	TArray<uint8> Cells;                          // codes StreetCell, index Y * G + X
	TArray<int16> GroundRel;                      // sol au centre de la cellule - BaseZ (0 hors des rues)

	FORCEINLINE bool In(int32 X, int32 Y) const { return X >= 0 && X < G && Y >= 0 && Y < G; }
	FORCEINLINE int32 Idx(int32 X, int32 Y) const { return Y * G + X; }
	FORCEINLINE bool IsWalkable(int32 X, int32 Y) const { return In(X, Y) && (Cells[Idx(X, Y)] & StreetCell::KindMask) != 0; }
	FORCEINLINE int32 GroundAt(int32 X, int32 Y) const { return BaseZ + GroundRel[Idx(X, Y)]; }
	// Centre de la cellule, en voxels MONDE.
	FORCEINLINE FIntPoint CellCenter(int32 X, int32 Y) const
	{
		return Frame.PlanToWorld(OriginVox.X + X * CellVox + CellVox / 2, OriginVox.Y + Y * CellVox + CellVox / 2);
	}
	// Voxel monde -> cellule (peut etre hors de la grille : tester In).
	FORCEINLINE FIntPoint CellOf(int32 GX, int32 GY) const
	{
		const FIntPoint P = Frame.WorldToPlan(GX, GY);
		return FIntPoint((int32)SettlementRot::FloorDiv64((int64)P.X - OriginVox.X, CellVox), (int32)SettlementRot::FloorDiv64((int64)P.Y - OriginVox.Y, CellVox));
	}
};

// Un champ (vie des villes, phase 9) : une terre a l'ecart des maisons, choisie par le vote des foyers qui la
// travailleront (FSettlementGenerator::ChooseFields), puis labouree et semee. Rectangle du repere tourne de son site,
// decoupe en LOPINS de 8 x 40 m, un par foyer : une rangee de lopins (une « planche ») de part et d'autre d'un passage
// de 8 m, ou une seule planche au bord du passage.
// Repere local, en voxels : U en travers des lopins (0 .. Strips * StripW), V dans leur longueur (0 .. longueur).
// Planche 0 : V dans [0, StripL) ; passage : [StripL, StripL + Headland) ; planche 1 : au-dela.
// Immuable et recalcule a l'identique partout, comme les rues. N'entre PAS dans ComputeChecksum : les sauvegardes
// comparent cette somme, et les batiments ne changent pas.
struct FSettlementField
{
	static constexpr int32 StripWidthM = 8;
	static constexpr int32 StripLengthM = 40;
	static constexpr int32 HeadlandM = 8;

	int32 SiteId = INDEX_NONE;
	uint32 Seed = 0;
	SettlementRot::FPlanFrame Frame;
	int32 VoxPerM = 10;
	FIntPoint MinVox = FIntPoint::ZeroValue;      // coin min, repere plan
	bool bStripsAlongX = false;                   // longueur des lopins le long de X (sinon de Y)
	int32 Strips = 0;                             // lopins par planche
	int32 Banks = 1;                              // 1 ou 2 planches
	FIntPoint WorldMin = FIntPoint::ZeroValue;    // boite monde du rectangle (bornes incluses)
	FIntPoint WorldMax = FIntPoint::ZeroValue;
	int32 MinZ = 0, MaxZ = 0;                     // sol le plus bas / le plus haut, chemin compris
	// Le chemin de terre qui y mene, en voxels monde : d'une rue du village (premier point) au bord du champ (dernier),
	// au bout du passage. Il contourne les maisons et les rivieres.
	TArray<FIntPoint> Path;
	FIntPoint PathMin = FIntPoint::ZeroValue;
	FIntPoint PathMax = FIntPoint::ZeroValue;
	int32 StreetZ = 0;                            // sol de la rue au depart du chemin
	bool bGateAtEnd = false;                      // le chemin arrive au passage cote U = largeur (sinon U = 0)

	// Le conseil qui l'a choisi (journal, TownLife.Fields).
	int32 Voters = 0;
	int32 VotesFor = 0;                           // voix au dernier tour
	int32 Rounds = 0;                             // tours de vote avant la majorite
	int32 Choices = 0;                            // terres proposees
	float SlopePct = 0.f;                         // pente moyenne de la terre choisie
	int32 ClearM = 0;                             // distance a la maison la plus proche (m)

	FORCEINLINE int32 NumStrips() const { return Strips * Banks; }
	FORCEINLINE int32 WidthVox() const { return Strips * StripWidthM * VoxPerM; }
	FORCEINLINE int32 LengthVox() const { return (Banks * StripLengthM + HeadlandM) * VoxPerM; }
	FORCEINLINE FIntPoint SizeVox() const { return bStripsAlongX ? FIntPoint(LengthVox(), WidthVox()) : FIntPoint(WidthVox(), LengthVox()); }
	// Repere local (voxels, avec fraction) -> monde (voxels, avec fraction).
	FORCEINLINE FVector2D LocalToWorld(double U, double V) const
	{
		const double PX = MinVox.X + (bStripsAlongX ? V : U) - Frame.Pivot.X;
		const double PY = MinVox.Y + (bStripsAlongX ? U : V) - Frame.Pivot.Y;
		return FVector2D(Frame.Pivot.X, Frame.Pivot.Y) + Frame.DirToWorld(PX, PY);
	}
	// Un point d'un lopin : Across = 0 .. 8 m en travers, Along = 0 .. 40 m depuis le passage. En metres.
	FORCEINLINE FVector2D StripToWorld(int32 Strip, double AcrossM, double AlongM) const
	{
		const double U = ((Strip % Strips) * StripWidthM + AcrossM) * VoxPerM;
		const double V = (Strip < Strips ? StripLengthM - AlongM : StripLengthM + HeadlandM + AlongM) * VoxPerM;
		return LocalToWorld(U, V);
	}
	// Milieu du passage, en metres le long de U.
	FORCEINLINE FVector2D HeadlandToWorld(double AcrossM) const { return LocalToWorld(AcrossM * VoxPerM, (StripLengthM + HeadlandM * 0.5) * VoxPerM); }
};

// Emplacement ou une maison POURRA etre batie plus tard. Calcule a la generation, identique partout.
// Jamais consomme dans le plan : un lot est "pris" des que son emprise n'est plus libre.
struct FGrowthLot
{
	int32 SiteId = INDEX_NONE;
	uint8 Kind = GrowthLotKind::Open;
	int64 Priority = 0;     // plus petit = construit en premier (distance au centre, ou le long de la route)
	FBuildingDesc Desc;     // emprise, sol, orientation, type ; Id = 0, identite non attribuee
};

// Hachage entier deterministe, independant du reste du projet.
namespace SettlementHash
{
	FORCEINLINE uint32 Mix(uint32 X)
	{
		X ^= X >> 16; X *= 0x7feb352dU;
		X ^= X >> 15; X *= 0x846ca68bU;
		X ^= X >> 16;
		return X;
	}
	FORCEINLINE uint32 Hash3(uint32 A, uint32 B, uint32 C)
	{
		return Mix(A ^ Mix(B ^ Mix(C + 0x9e3779b9U)));
	}
	FORCEINLINE float ToFloat01(uint32 H)
	{
		return (float)(H >> 8) * (1.0f / 16777216.0f);
	}
}
