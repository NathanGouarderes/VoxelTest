#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"

struct FSimWorld;

// =====================================================================
//  Phase 10E, section 29 : ce qui se VOIT du commerce. Lecture seule, comme SimFieldView : rien ici ne change le monde.
//
//  Un etal montre son vrai stock, en tas : un objet pour 1, 5, 20 ou 100, douze objets au plus. Il se vide quand on achete.
// =====================================================================

enum class EPileShape : uint8 { Sack = 0, Crate, Log, Tool, Cloth, Pot, Loaf, Barrel, Count };

struct FSimPile { uint8 Good = 0; uint8 Shape = 0; uint8 Objects = 0; uint8 Each = 1; bool operator==(const FSimPile& O) const = default; };

struct FSimStallView
{
	uint32 Place = 0;                    // la maison ou l'atelier qui vend
	uint32 Who = 0;
	uint8  Sex = 0;
	TArray<FSimPile> Piles;
	bool operator==(const FSimStallView& O) const = default;
};

struct FSimCartView                      // une charrette, ou un porteur, pres du village
{
	uint32 Npc = 0;
	int32  Town = 0;
	int64  Depart = 0, Arrive = 0;
	int32  RoadM = 0;
	uint8  Sacks = 0;                    // 0 a 8 : ce qu'elle porte vraiment
	uint8  Guards = 0;
	bool   bBack = false;
	bool   bHorse = false;
	bool operator==(const FSimCartView& O) const = default;
};

namespace TradeView
{
	constexpr int32 MaxObjects = 12;

	/** Purs. Les plus gros tas d'abord ; jamais plus de MaxObjects objets en tout, et au moins un par bien montre. */
	VOXELAISIMULATIONMODULE_API uint8 EachFor(int32 Quantity, int32 Room);
	VOXELAISIMULATIONMODULE_API EPileShape ShapeOf(FName Good);

	/** Les etals du jour ou le vendeur est vraiment sur la place, par Place croissant. */
	VOXELAISIMULATIONMODULE_API void CollectStalls(const FSimWorld& World, TArray<FSimStallView>& Out);
	/** Ce qu'un vendeur aurait devant lui, etal ou boutique. */
	VOXELAISIMULATIONMODULE_API void PilesOf(const FSimWorld& World, FLocationId Place, TArray<FSimPile>& Out);
	/** Les charrettes a moins de NearM metres de route du village. */
	VOXELAISIMULATIONMODULE_API void CollectCarts(const FSimWorld& World, int32 NearM, TArray<FSimCartView>& Out);
	/** Metres de route parcourus depuis le village, a l'heure Now. */
	VOXELAISIMULATIONMODULE_API int32 CartMeters(const FSimCartView& C, int64 Now);
	/** La place d'embauche : combien attendent, a l'aube. */
	VOXELAISIMULATIONMODULE_API int32 CountWaitingForWork(const FSimWorld& World);
}
