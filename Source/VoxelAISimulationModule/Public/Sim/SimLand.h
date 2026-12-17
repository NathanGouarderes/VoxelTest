#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"      // FLocationId, FSimTime
#include "Sim/SimFarm.h"        // FSimSole, ECrop

struct FSimWorld;
struct FSimJobDef;

// =====================================================================
//  LA TERRE (roadmap PNJ, phase 1)
//
//  Le monde est vu par la simulation comme une grille de cellules de 20 m, bien plus grossiere que les voxels.
//  Chaque cellule dit ce qu'un paysan doit savoir d'un sol : pente, terre, eau, soleil, altitude, crue, occupation.
//
//  Trois etages, du plus lourd au plus leger :
//    1) FSimLandMap : les cellules, par tuiles de 640 m alignees sur le monde. Se RECALCULE depuis le terrain :
//       jamais sauvegardee. Partagee par les villages d'un meme monde (deux voisins voient la meme terre).
//    2) FSimLandDamage : ce que le terrain de base ne sait pas (les crateres). Sauvegarde, une ligne par cellule touchee.
//    3) FSimParcel : la terre d'un FOYER. Sauvegardee.
//
//  Le module ne connait pas les voxels : le terrain arrive par ISimLandSource. Le jeu en fournit une (module VoxelAIModule),
//  les tests et le banc d'essai en fournissent une autre (FSimUniformLand).
//  Tout est en ENTIERS : meme resultat sur toutes les machines, a terrain egal.
// =====================================================================

namespace SimLand
{
	constexpr int32 CellMeters = 20;
	constexpr int32 CellAreaM2 = CellMeters * CellMeters;          // 400 m2 : 25 cellules font un hectare
	constexpr int32 TileCells  = 32;
	constexpr int32 TileMeters = TileCells * CellMeters;           // 640 m
	constexpr int32 SampleSide = TileCells + 2;                    // une bordure d'une cellule : la pente regarde les voisines
	constexpr int32 HoleSide   = 4;                                // un cratere se note par carres de 5 m : 4 x 4 par cellule
	constexpr int32 HoleMeters = CellMeters / HoleSide;
	constexpr uint8 WaterFar   = 255;                              // eau a plus de 2,5 km, ou cellule bien au-dessus de l'eau

	// Division qui arrondit vers le BAS, meme pour un negatif : la cellule -1 va de -20 m a 0 m.
	constexpr int32 FloorDiv(int32 A, int32 B) { return A >= 0 ? A / B : -((-A + B - 1) / B); }
	inline FIntPoint CellOfMeters(int32 X, int32 Y) { return FIntPoint(FloorDiv(X, CellMeters), FloorDiv(Y, CellMeters)); }
	inline FIntPoint TileOfCell(const FIntPoint& Cell) { return FIntPoint(FloorDiv(Cell.X, TileCells), FloorDiv(Cell.Y, TileCells)); }
	inline uint64 TileKey(const FIntPoint& Tile) { return (uint64)(uint32)Tile.X << 32 | (uint32)Tile.Y; }
}

// Ce que la terre est. Valeurs stables : ajouter avant Count.
enum class ELandSoil : uint8
{
	Unknown = 0,   // le terrain ne le dit pas : terre moyenne
	Loam    = 1,   // limon, alluvions : la meilleure
	Clay    = 2,   // argile, marne : riche mais lourde
	Chalk   = 3,   // calcaire
	Stony   = 4,   // terre a cailloux : moraine, granite, schiste
	Sand    = 5,   // sable, gres : pauvre, seche vite
	Rock    = 6,   // roche nue : rien ne pousse
	Count
};

// Ce qui occupe une cellule. Valeurs stables : ajouter avant Count.
enum class ELandUse : uint8
{
	Free     = 0,
	Field    = 1,  // parcelle d'un foyer
	Building = 2,
	Road     = 3,
	Water    = 4,
	Fallow   = 5,  // friche : un champ abandonne. Facile a reprendre les premieres annees
	Forest   = 6,  // bois : la foret du terrain, ou une friche que personne n'a reprise
	Count
};

// Regles de la terre. Configuration : non sauvegardee, comme FDailyLifeRules. Les pour mille vont de 0 a 1000.
struct FLandRules
{
	// --- Fertilite = produit de six facteurs ---
	int32 SoilPerMille[(int32)ELandSoil::Count] = { 700, 1000, 850, 750, 600, 450, 0 };   // ordre d'ELandSoil
	int32 FullSoilDepthDm     = 6;      // 60 cm de terre : les racines ont toute la place. Moins : en proportion.
	int32 EasySlopePercent    = 5;      // jusque-la, la pente ne gene pas
	int32 MaxSlopePercent     = 45;     // au-dela, l'eau emporte la terre : rien
	int32 EasyAltitudeM       = 500;    // au-dessus de la mer. Plus haut : froid, saison plus courte
	int32 MaxAltitudeM        = 2000;   // plus rien ne murit
	int32 NearWaterM          = 300;    // sol frais
	int32 FarWaterM           = 2000;   // sol sec
	int32 FarWaterPerMille    = 800;
	int32 FloodReachM         = 1000;   // une riviere plus lointaine ne menace pas la cellule
	int32 ForestTreesPerMille = 600;    // densite d'arbres du terrain a partir de laquelle une cellule est un bois

	// --- Parcelles ---
	// Trois soles de 60 m sur 240 m, dont une en jachere : 4,3 hectares. Le foyer mange, seme, et nourrit un artisan.
	// Regle sur 20 ans simules : a 3,2 ha, une seule mauvaise annee affamait le village.
	int32 ParcelCellsX        = 9;      // en cellules de 20 m. Un multiple de 3 : les trois soles sont egales
	int32 ParcelCellsY        = 12;
	int32 MaxParcelDistanceM  = 2000;   // distance maximale au centre du village
	int32 MinParcelPerMille   = 150;    // en dessous, la terre ne vaut pas le labour
	int32 ReferencePerMille   = 550;    // qualite quand le monde n'a PAS de grille : la moyenne mesuree autour d'un vrai village (539)
	// Ce qu'on y cultive, quand et pour quel rendement : FFarmRules (SimFarm.h).
};

// Une cellule de 20 m. 12 octets : c'est la structure la plus nombreuse, ne rien y ajouter sans compter.
struct FSimLandCell
{
	int16     AltitudeM = 0;             // altitude du monde (pas au-dessus de la mer)
	uint16    Holes = 0;                 // crateres : 1 bit par carre de 5 m detruit. Copie de World.LandDamage.
	uint8     SlopePercent = 0;          // borne a 255
	uint8     SunPercent = 100;          // 100 = terrain plat ; plus = versant sud, moins = versant nord
	uint8     SoilDepthDm = 0;           // terre meuble au-dessus de la roche, borne a 25 m
	ELandSoil Soil = ELandSoil::Unknown;
	uint8     WaterTensM = SimLand::WaterFar;      // distance a l'eau, en dizaines de metres
	uint8     AboveWaterDm = SimLand::WaterFar;    // EXPOSITION A LA CRUE : hauteur au-dessus de la riviere proche, en dm. 255 = a l'abri
	uint8     FertilityHalfPercent = 0;  // 0 a 200, crateres NON compris
	ELandUse  Use = ELandUse::Free;

	int32 FertilityPerMille() const { return FertilityHalfPercent * 5; }
};
static_assert(sizeof(FSimLandCell) == 12, "FSimLandCell : 12 octets prevus, 12 Ko par tuile");

// Les six facteurs de la fertilite, gardes a part : la fiche de debug dit POURQUOI une terre est mauvaise.
struct FSimLandFactors
{
	int32 Soil = 1000, Depth = 1000, Slope = 1000, Sun = 1000, Altitude = 1000, Water = 1000;
	int32 Product() const;               // borne a 0..1000
};

// Ce que le terrain dit d'un point (centre d'une cellule). Rempli par ISimLandSource, jamais garde.
struct FSimLandSample
{
	int32     AltitudeCm = 0;
	ELandSoil Soil = ELandSoil::Unknown;
	uint8     SoilDepthDm = 0;
	ELandUse  Use = ELandUse::Free;      // batiment ou route ; l'eau est trouvee par la simulation
	uint16    TreesPerMille = 0;         // densite des arbres. Au-dessus de FLandRules::ForestTreesPerMille : un bois
};

// Un point d'une riviere ou d'un lac. Deux points voisins ne sont pas a plus de 20 m l'un de l'autre.
struct FSimWaterPoint
{
	int32 X = 0, Y = 0;                  // metres
	int32 SurfaceCm = 0;                 // altitude de la surface de l'eau
	int32 HalfWidthM = 0;
};

// Le terrain, vu par la simulation. Appelee hors du thread principal : rien de partage, rien de modifiable.
class ISimLandSource
{
public:
	virtual ~ISimLandSource() = default;
	// Remplit Out[x + y * SampleSide] : la tuile et sa bordure. Out[0] = la cellule (Tile * TileCells - 1).
	virtual void SampleTile(const FIntPoint& Tile, TArray<FSimLandSample>& Out) const = 0;
	// Points d'eau a ReachM au plus de la tuile. En donner trop est permis, en oublier non.
	virtual void GatherWater(const FIntPoint& Tile, int32 ReachM, TArray<FSimWaterPoint>& Out) const = 0;
};

// Terrain invente, identique partout ou en pente reguliere : tests et banc d'essai.
class VOXELAISIMULATIONMODULE_API FSimUniformLand : public ISimLandSource
{
public:
	int32     BaseAltitudeCm = 10000;    // au point (0, 0)
	int32     RiseEastPerMille = 0;      // +100 = monte de 10 % vers l'est
	int32     RiseNorthPerMille = 0;
	ELandSoil Soil = ELandSoil::Loam;
	uint8     SoilDepthDm = 10;
	TArray<FSimWaterPoint> Water;        // aucune riviere par defaut
	int32     ForestFromEastM = MAX_int32;   // un bois couvre tout ce qui est a l'est de cette ligne
	int32     EastSoilFromM = MAX_int32;     // a l'est de cette ligne, la terre est EastSoil
	ELandSoil EastSoil = ELandSoil::Sand;
	int32     EastSoilExtraRisePerMille = 0;   // un coteau : a l'est de EastSoilFromM, le terrain monte en plus de RiseEastPerMille
	struct FUseRect { FIntRect Cells; ELandUse Use = ELandUse::Building; };   // [Min, Max[ en cellules
	TArray<FUseRect> Uses;               // routes et batiments inventes, pour les tests

	virtual void SampleTile(const FIntPoint& Tile, TArray<FSimLandSample>& Out) const override;
	virtual void GatherWater(const FIntPoint& Tile, int32 ReachM, TArray<FSimWaterPoint>& Out) const override;
};

struct FSimLandTile
{
	FIntPoint Tile = FIntPoint::ZeroValue;
	FSimLandCell Cells[SimLand::TileCells * SimLand::TileCells];
};

// Les tuiles utiles d'un monde. Tiles est en ordre de creation ; IndexByKey ne sert qu'a CHERCHER, jamais a parcourir.
struct VOXELAISIMULATIONMODULE_API FSimLandMap
{
	int32 SeaLevelM = 0;
	TArray<FSimLandTile> Tiles;
	TMap<uint64, int32>  IndexByKey;

	FSimLandCell* Find(const FIntPoint& Cell);
	const FSimLandCell* Find(const FIntPoint& Cell) const;
	SIZE_T GetAllocatedBytes() const { return Tiles.GetAllocatedSize() + IndexByKey.GetAllocatedSize(); }
};

// Une cellule abimee. ETAT sauvegarde : le terrain de base, lui, ne connait pas les crateres.
struct FSimLandDamage
{
	int32  X = 0, Y = 0;                 // cellule
	uint16 Holes = 0;
};

// Ce qu'une parcelle a de particulier. Bits SAUVEGARDES : ne jamais renumeroter.
namespace ParcelFlag
{
	constexpr uint8 RowSoles  = 1 << 0;  // les soles sont des bandes est-ouest : sur une pente nord-sud, elles suivent les courbes de niveau
	constexpr uint8 Terraces  = 1 << 1;  // le foyer y a bati (ou y batit) des terrasses
	constexpr uint8 Clearing  = 1 << 2;  // le travail a faire est un defrichement de bois : il donne du bois et il a fallu l'accord du seigneur
	constexpr uint8 Shaken    = 1 << 3;  // un choc (cratere, grosse perte) : le foyer reconsiderera sa terre au prochain jour du village
}

// La terre d'un foyer : un rectangle de cellules, coupe en trois soles. 112 octets.
struct FSimParcel
{
	int32       CellX = 0, CellY = 0;    // coin sud-ouest
	FLocationId Home;                    // le foyer qui la tient (sa maison)
	FLocationId Place;                   // le champ lui-meme : outils et grain y sont ranges
	uint8       SizeX = 0, SizeY = 0;    // en cellules
	ECrop       WinterCrop = ECrop::None;   // ce que le foyer compte semer a l'automne, puis au printemps
	ECrop       SpringCrop = ECrop::None;
	uint16      YearHarvest = 0;         // kg de grain moissonnes cette annee, bornes a 65 535
	uint16      LastHarvest = 0;         // et l'an dernier
	uint16      QualityPerMille = 0;     // DERIVE : moyenne des cellules, crateres compris. Non sauvegarde.
	FSimSole    Soles[FFarmRules::NumSoles];
	int32       HeldSinceDay = 0;        // jour (depuis l'an 0) ou le foyer l'a prise : l'habitude et l'attachement en viennent
	int32       PrepMinutesLeft = 0;     // travail avant le premier labour : retourner la prairie, defricher, batir les terrasses
	uint8       Flags = 0;               // ParcelFlag
	bool HasFlag(uint8 Flag) const { return (Flags & Flag) != 0; }
	bool IsTerraced() const { return HasFlag(ParcelFlag::Terraces) && PrepMinutesLeft <= 0; }   // les terrasses ne comptent qu'une fois baties

	int32 AreaM2() const { return (int32)SizeX * SizeY * SimLand::CellAreaM2; }
	FIntPoint CenterMeters() const { return FIntPoint((2 * CellX + SizeX) * SimLand::CellMeters / 2, (2 * CellY + SizeY) * SimLand::CellMeters / 2); }
	bool Contains(int32 X, int32 Y) const { return X >= CellX && X < CellX + SizeX && Y >= CellY && Y < CellY + SizeY; }
};
static_assert(sizeof(FSimParcel) == 112, "FSimParcel : 112 octets prevus par foyer paysan");

// ---------- La grille ----------
VOXELAISIMULATIONMODULE_API FSimLandFactors ComputeLandFactors(const FLandRules& Rules, const FSimLandCell& Cell, int32 SeaLevelM);
/** Fertilite d'une cellule, crateres compris. Avec des terrasses, la pente ne compte plus que pour TerracePerMille. */
VOXELAISIMULATIONMODULE_API int32 CellFertilityPerMille(const FSimWorld& World, const FSimLandCell& Cell, int32 TerracePerMille = 1000);
/** Calcule les tuiles manquantes a moins de RadiusM du centre. Lourd : a lancer hors du thread principal. Renvoie leur nombre. */
VOXELAISIMULATIONMODULE_API int32 BuildLandAround(FSimLandMap& Map, const ISimLandSource& Source, const FLandRules& Rules,
	const FIntPoint& CenterMeters, int32 RadiusM);

// ---------- Les parcelles ----------
/** Chaque foyer paysan sans terre en choisit une (SimTenure.h), avec l'accord du village. Appele a la creation et chaque 1er janvier. */
VOXELAISIMULATIONMODULE_API void AssignParcels(FSimWorld& World);
/** La parcelle liee a ce lieu : la maison du foyer, ou le champ. nullptr si aucune. */
VOXELAISIMULATIONMODULE_API const FSimParcel* FindParcel(const FSimWorld& World, FLocationId HomeOrPlace);
/** Remet d'accord cellules, parcelles et index avec l'etat sauvegarde. Appele a la creation et apres un chargement. */
VOXELAISIMULATIONMODULE_API void RebuildLandDerived(FSimWorld& World);

// ---------- Outils de la tenure (SimTenure.cpp) : la parcelle et la grille restent d'accord ----------
/** Relit la qualite du champ et de chaque sole dans la grille (crateres et terrasses compris). */
VOXELAISIMULATIONMODULE_API void RefreshParcelQuality(const FSimWorld& World, FSimParcel& Parcel);
/** Pose cet usage sur les cellules du rectangle (rien sans grille). */
VOXELAISIMULATIONMODULE_API void MarkLandCells(FSimWorld& World, int32 CellX, int32 CellY, int32 SizeX, int32 SizeY, ELandUse Use);
/** Remet l'index lieu -> parcelle d'accord pour cette parcelle. */
VOXELAISIMULATIONMODULE_API void LinkParcel(FSimWorld& World, int32 ParcelIndex);
/** Refait tout l'index lieu -> parcelle (apres un retrait de parcelle). */
VOXELAISIMULATIONMODULE_API void RelinkAllParcels(FSimWorld& World);
/** Le lieu « champ » d'une parcelle neuve : un champ orphelin est repris avec ses outils, sinon un nouveau lieu. */
VOXELAISIMULATIONMODULE_API FLocationId MakeParcelPlace(FSimWorld& World, const FSimJobDef& Job, const FIntVector& PositionMeters);

// ---------- Les crateres ----------
/** Une boule creusee dans le monde. Ne touche que les cellules dont le SOL est atteint. Renvoie leur nombre. */
VOXELAISIMULATIONMODULE_API int32 ApplyCrater(FSimWorld& World, const FInt64Vector& CenterCm, int32 RadiusCm);

// ---------- Verification et debug ----------
VOXELAISIMULATIONMODULE_API bool    ValidateParcels(const FSimWorld& World, FString& OutError);
VOXELAISIMULATIONMODULE_API FString DescribeLand(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API FString FormatLandCell(const FLandRules& Rules, const FSimLandMap& Map, const FIntPoint& Cell);
VOXELAISIMULATIONMODULE_API const TCHAR* LandSoilName(ELandSoil Soil);
VOXELAISIMULATIONMODULE_API const TCHAR* LandUseName(ELandUse Use);

// ---------- Sauvegarde ----------
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimParcel& Parcel);       // sans les qualites (derivees)
/** Saute les parcelles d'une sauvegarde de la phase 1 : un hectare recolte tous les jours n'a pas d'equivalent ici. */
VOXELAISIMULATIONMODULE_API void SkipParcelsV4(FArchive& Ar);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimLandDamage& Damage);
