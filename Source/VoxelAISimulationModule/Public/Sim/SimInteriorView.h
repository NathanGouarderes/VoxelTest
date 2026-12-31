#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"

struct FSimWorld;

// =====================================================================
//  PNJ, phase 9D : qui est dans ce batiment, et dans quelle posture.
//
//  Lecture seule : rien n'est sauvegarde, rien ne change dans la simulation. Le serveur appelle CollectInside pour les SEULS
//  batiments proches d'un joueur, et n'envoie le resultat qu'a lui.
//  Un voleur est montre debout, comme un visiteur : la vue ne dit jamais qu'il vole.
// =====================================================================
enum class EInsidePosture : uint8
{
	Stand = 0, Sleep, Sit, Eat, Drink, Work, Care, SickBed,
	Held,          // en cellule : assis, abattu
	Pillory,       // expose sur la place
	Questioned,    // dans la salle d'interrogatoire
	Questioner,    // le prevot, en face
	Covered,       // un corps sous un drap, sur l'estrade
	Watch,         // dans la foule qui regarde (adultes seulement)
	PrayKi, PrayMana, PrayFruit,   // phase 11E : une courte priere avant le repas ou le travail
	Count
};

struct FSimInsideView
{
	uint32 Npc = 0;
	uint32 Look = 0;               // FNpcIdentity::AppearanceSeed
	uint16 HeightCm = 170;
	uint8  Sex = 0;
	uint8  Posture = 0;            // EInsidePosture
	uint8  Wounds = 0;             // 2 bits par partie du corps (EFightPart) : la gravite la plus forte
	uint8  Weak = 0;               // 0..100 : affaibli par le cachot, la faim ou la maladie
	bool operator==(const FSimInsideView& O) const { return Npc == O.Npc && Look == O.Look && HeightCm == O.HeightCm && Sex == O.Sex && Posture == O.Posture && Wounds == O.Wounds && Weak == O.Weak; }
};

namespace InteriorView
{
	constexpr int32 MaxPerRoom = 40;

	/** Ceux qui sont ARRIVES a ce lieu, par numero croissant : le rang donne la place. Les enfermes n'y sont pas. */
	VOXELAISIMULATIONMODULE_API void CollectInside(const FSimWorld& World, FLocationId Where, TArray<FSimInsideView>& Out);
	/** Le batiment du prevot : cellules, interrogatoire, pilori, estrade. Adultes seulement. */
	VOXELAISIMULATIONMODULE_API void CollectPrison(const FSimWorld& World, TArray<FSimInsideView>& Out);
	VOXELAISIMULATIONMODULE_API uint8 WoundsOf(const FSimWorld& World, FNpcId Npc);
	inline uint8 WoundAt(uint8 Wounds, int32 Part) { return (Wounds >> (2 * Part)) & 3; }
	VOXELAISIMULATIONMODULE_API const TCHAR* PostureName(EInsidePosture P);
}
