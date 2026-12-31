#pragma once

#include "CoreMinimal.h"
#include "Sim/SimInteriorView.h"

struct FBuildingDesc;
struct FSettlementPlan;

// =====================================================================
//  PNJ, phase 9D : ou se tenir dans un batiment.
//
//  Les places se lisent dans les voxels du PLAN (FSettlementPlan::MaterialAt, lecture seule, hors du fil principal) : sol
//  plein, 2 m d'air au-dessus, des murs autour, 80 cm entre deux places, 24 au plus, toujours dans le meme ordre. La place
//  d'une personne est son rang parmi les occupants. Sans place, elle reste cachee : jamais personne dans un mur.
// =====================================================================
struct FTownSpot
{
	FVector Cm = FVector::ZeroVector;   // les pieds
	float   Yaw = 0.f;                  // il regarde vers le milieu de la piece
	float   LieYaw = 0.f;               // couche : la direction de ses pieds
	bool    bCanLie = false;            // 1,8 m libres
};

struct FTownRoom
{
	int32 BuildingId = 0;
	FBox  BoxCm = FBox(ForceInit);
	TArray<FTownSpot> Spots;
};

// Une piece et ses occupants, telle que le serveur la donne a CE joueur. Kind : 0 un batiment, 1 celui du prevot.
struct FTownRoomView
{
	int32 BuildingId = 0;
	uint8 Kind = 0;
	uint8 Type = 0;                     // EBuildingType : quels meubles
	uint8 Decor = 0;                    // EPowerSource : le decor du lieu sacre (phase 11E). 0 : aucun
	TArray<FSimInsideView> People;
};

// Le batiment du prevot : un decor provisoire, sans un seul voxel modifie. Tailles et noms : Docs/PNJ_phase9_prevote.md.
namespace TownPrison
{
	constexpr int32 NumCells = 4;
	constexpr double WidthCm = 1200.0, DepthCm = 900.0;      // X, Y du decor

	struct FSite { bool bFound = false; FVector Cm = FVector::ZeroVector; float Yaw = 0.f; };
	/** Un emplacement libre pres du centre du village. Le meme sur toutes les machines : il ne depend que du plan. */
	VOXELTOWNLIFEMODULE_API FSite FindSite(const FSettlementPlan& Plan, int32 SiteId, int32 VoxCm, TConstArrayView<FVector> WetCm = {});   // WetCm : X, Y, rayon a eviter (rivieres)
	/** Points d'ancrage, dans le repere du decor (cm). Rank : quel prisonnier, quel spectateur. */
	VOXELTOWNLIFEMODULE_API FTownSpot Anchor(EInsidePosture Posture, int32 Rank);
	/** Boites du decor : centre, taille, materiau (0 bois, 1 fer, 2 paille, 3 pierre). bClosed : la porte de la salle. */
	struct FPiece { FVector Center, Size; uint8 Look; };
	VOXELTOWNLIFEMODULE_API void Pieces(bool bClosed, TArray<FPiece>& Out);
}

enum class EHardScenes : uint8 { Hidden = 0, Suggested = 1, Shown = 2 };

namespace TownInterior
{
	constexpr int32  MaxSpots = 24;         // une taverne pleine un soir de fete
	constexpr int32  MaxPeople = 40;         // [D]
	constexpr double ShowCm = 5000.0;        // [D] 50 m
	constexpr double SendCm = 6000.0;        // [D] le serveur n'envoie rien au-dela

	/** Pur. Solid(x, y, z) dans le repere du plan : 1 plein, 0 air du batiment, -1 dehors. Places en voxels du plan. */
	struct FRawSpot { FIntVector Vox; bool bLieX = false, bLieY = false; };
	VOXELTOWNLIFEMODULE_API void FindSpots(const FIntPoint& Min, const FIntPoint& Size, int32 FloorZ, int32 VoxCm, TFunctionRef<int32(int32, int32, int32)> Solid, TArray<FRawSpot>& Out);
	/** Le meme calcul pour un batiment du plan. Peut tourner hors du fil principal : le plan est constant. */
	VOXELTOWNLIFEMODULE_API void BuildRoom(const FSettlementPlan& Plan, int32 BuildingIndex, int32 VoxCm, FTownRoom& Out);
	/** Pur : cette scene dure se montre-t-elle a ce niveau ? */
	VOXELTOWNLIFEMODULE_API bool IsShown(EInsidePosture Posture, EHardScenes Level);
	/** Le reglage de CE joueur, garde dans ses reglages de jeu. Il ne change ni la simulation, ni ce que voient les autres. */
	VOXELTOWNLIFEMODULE_API EHardScenes GetHardScenes();
	VOXELTOWNLIFEMODULE_API void SetHardScenes(EHardScenes Level);
}

/** Phase 9D : montrer une plaie sur un habitant. Le futur combat s'y branchera. Chaque machine, a l'ecran seulement.
 *  Npc : FNpcId. Part : EFightPart (0 tete, 1 torse, 2 bras, 3 jambe). Severity : 0 rien, 1 legere, 2 forte, 3 grave.
 *  Weapon : EFightWeapon, 0 si inconnue. */
class IBodyWoundView
{
public:
	virtual ~IBodyWoundView() = default;
	virtual void ShowWound(uint32 Npc, uint8 Part, uint8 Severity, uint8 Weapon) = 0;
};
