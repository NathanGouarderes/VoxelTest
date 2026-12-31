#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"
#include "Sim/SimNames.h"

struct FSimWorld;
struct FSimFact;

// =====================================================================
//  PNJ, phase 11E : une ceremonie, une assemblee ou une fete, telle qu'on la VOIT.
//
//  Lecture seule : rien ne change dans la simulation, rien n'est sauvegarde. Le serveur appelle CollectGather, et n'envoie le
//  resultat qu'aux joueurs proches. La vue montre la foi AFFICHEE, jamais la vraie, et jamais une societe secrete.
// =====================================================================
enum class EGatherKind : uint8 { None = 0, Ceremony = 1, Assembly = 2, Feast = 3, Danger = 4, Count };

enum class EGatherPose : uint8
{
	Listen = 0,
	Lead,            // il preche, ou il parle devant tous : debout au milieu
	PrayKi, PrayMana, PrayFruit,   // un geste par religion
	HandUp,          // il vote oui. Leur nombre est le vrai vote
	Dance, EatDrink, Contest, Mourn,
	// Phase 12A, autour d'un danger :
	Run, Frozen, Beg, Fight, Dig, Tend, Call,
	Body,            // un corps immobile, intact. Jamais de plaie, jamais de sang
	Covered,         // le meme, sous un drap
	Count
};

struct FSimGatherPerson
{
	uint32 Npc = 0;
	uint32 Look = 0;                     // FNpcIdentity::AppearanceSeed
	uint16 HeightCm = 170;
	uint8  Sex = 0;
	uint8  Pose = 0;                     // EGatherPose
	uint8  Cloth = 0, Badge = 0;         // rangs dans la table des tenues ; 0 : rien de particulier
	int16  X = 0, Y = 0, FromX = 0, FromY = 0;   // Danger : ou il va, d'ou il part, en decimetres autour du centre
	bool operator==(const FSimGatherPerson& O) const { return Npc == O.Npc && Look == O.Look && HeightCm == O.HeightCm && Sex == O.Sex && Pose == O.Pose && Cloth == O.Cloth && Badge == O.Badge && X == O.X && Y == O.Y && FromX == O.FromX && FromY == O.FromY; }
};

struct FSimGatherView
{
	EGatherKind Kind = EGatherKind::None;
	uint8  Sub = 0;                      // ceremonie : EPowerSource ; assemblee : ETopic ; fete : EFeast
	uint8  Power = 0;                    // la religion du lieu : bannieres et decor
	uint8  Contest = 0;                  // fete : EContest, si l'on se mesure en ce moment
	bool   bVoted = false;
	uint16 Yes = 0, No = 0;
	int32  Total = 0;                    // tous les presents, meme ceux que l'on n'envoie pas
	int32  StartMinute = 0, EndMinute = 0;
	FLocationId Place;
	FIntPoint MiddleMeters = FIntPoint::ZeroValue;   // Danger seulement
	TArray<FSimGatherPerson> People;     // ceux qui menent d'abord, puis par numero
};

/** Une ligne de Outfits.json : l'utilisateur y met ses propres modeles. */
struct FOutfitDef
{
	FName  Key;                          // une ecole, "Clergy", "Guild", "Notable", "Ruling"...
	FColor Color = FColor(110, 90, 70);
	FString Emblem;                      // "Disc", "Bar", "Ring", "Diamond", "Wave", "Square" : une forme simple ; vide : aucun
	FString Mesh, Material;              // chemins de ses propres ressources ; vides : la couleur et la forme
};
VOXELAISIMULATIONMODULE_API bool ParseOutfits(const FString& Json, TArray<FOutfitDef>& Out, TArray<FString>& OutErrors);
VOXELAISIMULATIONMODULE_API const TArray<FOutfitDef>& DefaultOutfits();   // la ligne 0 est neutre
VOXELAISIMULATIONMODULE_API int32 FindOutfit(FName Key);

namespace GatherView
{
	constexpr int32 MaxPeople = 400;

	/** Ce qui se passe en ce moment dans le village : 0, 1 ou plusieurs scenes. */
	VOXELAISIMULATIONMODULE_API void Collect(const FSimWorld& World, TArray<FSimGatherView>& Out);
	/** Phase 12A : ce qui se passe autour du dernier danger. Dehors seulement : qui se cache ne se voit pas. */
	VOXELAISIMULATIONMODULE_API bool CollectDanger(const FSimWorld& World, FSimGatherView& Out);
	/** La tenue et l'embleme de quelqu'un, d'apres ce que TOUT LE MONDE sait de lui. */
	VOXELAISIMULATIONMODULE_API void OutfitOf(const FSimWorld& World, const FNpcRecord& Record, uint8& OutCloth, uint8& OutBadge);
	VOXELAISIMULATIONMODULE_API EPowerSource ShownPower(const FSimWorld& World, const FNpcRecord& Record);
	VOXELAISIMULATIONMODULE_API const TCHAR* PoseName(EGatherPose Pose);
	VOXELAISIMULATIONMODULE_API const TCHAR* KindName(EGatherKind Kind);
	VOXELAISIMULATIONMODULE_API FString Describe(const FSimWorld& World);
}
