#pragma once

#include "CoreMinimal.h"
#include "Sim/SimGather.h"

struct FSettlementPlan;

// =====================================================================
//  PNJ, phase 11E : ou se tient chacun, dehors, dans une ceremonie, une assemblee ou une fete.
//
//  Le serveur choisit l'endroit et donne a chacun une place (Slot) qu'il garde tant qu'il fait la meme chose. Ces fonctions
//  sont pures : la meme place donne le meme point sur toutes les machines. Rien n'est ecrit dans les voxels.
// =====================================================================
enum class EGatherSite : uint8 { Searching = 0, Found, None };   // la recherche d'un endroit tourne hors du fil principal
enum class EGatherSeat : uint8 { Crowd = 0, Lead, Dance, Contest, Count };

struct FTownGatherSpot
{
	FVector2D Cm = FVector2D::ZeroVector;    // autour du centre du rassemblement
	float Yaw = 0.f;
	float SpeedCmS = 0.f;                    // les danseurs tournent
	bool  bSit = false;
	bool  bTable = false;                    // une table devant lui (une pour deux)
};

struct FTownGatherPerson : FSimGatherPerson { uint16 Slot = 0; };
struct FTownGatherView
{
	EGatherKind Kind = EGatherKind::None;
	uint8  Sub = 0, Power = 0, Contest = 0;  // Contest : EContest, si l'on se mesure en ce moment
	bool   bMourn = false, bVoted = false;
	uint16 Yes = 0, No = 0;
	int32  Total = 0;
	FVector2D CenterCm = FVector2D::ZeroVector;
	TArray<FTownGatherPerson> People;
};

namespace TownGather
{
	constexpr double FirstRingCm = 400.0;    // [D] cercle de l'assemblee : 4 m, une personne tous les 90 cm
	constexpr double SpacingCm = 90.0;
	constexpr double ShowCm = 9000.0;
	constexpr double SendCm = 12000.0;       // au-dela, le serveur n'envoie rien
	constexpr int32  MaxPeople = 40;         // personnages animes ; les autres sont des silhouettes

	VOXELTOWNLIFEMODULE_API EGatherSeat SeatOf(EGatherPose Pose);
	/** Le rang d'une place dans des arcs de plus en plus larges : rayon et angle. */
	VOXELTOWNLIFEMODULE_API void RingSlot(int32 Slot, double R0, double StepCm, double Spacing, double ArcRad, double& OutR, double& OutAngle);
	VOXELTOWNLIFEMODULE_API FTownGatherSpot Spot(EGatherKind Kind, bool bMourn, EGatherSeat Seat, int32 Slot, double RealSeconds);
	/** Phase 12A : la place ne vient pas d'un rang, elle vient du serveur. */
	VOXELTOWNLIFEMODULE_API FTownGatherSpot DangerSpot(const FSimGatherPerson& Person);
	VOXELTOWNLIFEMODULE_API double RadiusFor(EGatherKind Kind, bool bMourn, int32 People);
	/** Un endroit degage pres de ce batiment : le premier assez libre, sinon le plus libre. Lecture seule du plan.
	 *  WetCm : X, Y, demi-largeur des rivieres. Faux : rien a moins de 90 m. */
	VOXELTOWNLIFEMODULE_API bool FindSite(const FSettlementPlan& Plan, const FVector2D& NearCm, double RadiusCm, int32 VoxCm, TConstArrayView<FVector> WetCm, FVector2D& OutCm);

	/** Les objets poses autour : boites et cylindres. Look : 0 bois, 1 fer, 2 paille, 3 pierre, 4 bois rond, 5 banniere, 6 flamme. */
	struct FPiece { FVector Center, Size; float Yaw; uint8 Look; };
	VOXELTOWNLIFEMODULE_API void Pieces(EGatherKind Kind, bool bMourn, double RadiusCm, TArray<FPiece>& Out);
	/** Le decor du lieu sacre, a une place libre : mannequin, etagere et lampe, ou bassin et coquillages. Rank change l'objet. */
	VOXELTOWNLIFEMODULE_API void ChurchPieces(EPowerSource Power, int32 Rank, TArray<FPiece>& Out);
}
