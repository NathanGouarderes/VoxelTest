#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"

struct FSimWorld;
struct FSimDate;

// =====================================================================
//  Les groupes (phase 11C) : une seule donnee pour tous.
//
//  La guilde de metier, la confrerie, l'ecole de pensee, la societe secrete, la bande, le groupe d'aventuriers et leur guilde,
//  la compagnie de batisseurs : un FSimGroup et des FSimMember. Les bandes (phase 9) et les aventuriers (phase 10) ont ete DEPLACES ici :
//  deux systemes de groupe finiraient par se contredire.
//  Un groupe n'oblige personne : il apporte quelque chose, il coute quelque chose, et chacun reste tant qu'il y gagne.
// =====================================================================
enum class EGroupKind : uint8                // SAUVEGARDE : on ajoute a la fin
{
	Craft = 0,                               // guilde de metier. FSimGroup::School : le rang du metier
	Brotherhood = 1,                         // confrerie d'une ecole
	School = 2,                              // un maitre, une discipline
	Secret = 3,                              // connue de ses seuls membres
	Band = 4,                                // hors-la-loi : Place est leur camp
	Adventurers = 5,                         // Id : le NpcId de celui qui l'a forme
	AdventurerGuild = 6,                     // aucun membre ecrit : ils le sont tous
	Builders = 7,                            // vont de chantier en chantier
	Branch = 8,                              // phase 11D : une religion nee d'un exploit. School : l'ecole dont elle vient
	Count
};
enum class EGroupRole : uint8 { Member = 0, Head = 1, Pupil = 2, Count };

struct FSimGroup                             // World.Groups, tries par Id
{
	uint32      Id = 0;
	FNpcId      Head;
	FLocationId Place;
	int32       Money = 0;                   // compte dans TotalMoney
	int32       SinceDay = 0;
	uint8       Kind = 0;
	uint8       School = 0;                  // ecole de la phase 11A, ou metier pour une guilde ; 0 : aucun
	uint16      Members = 0;                 // derive de World.Members, tenu par JoinGroup et LeaveGroup
};
static_assert(sizeof(FSimGroup) == 24, "FSimGroup : 24 octets");

struct FSimMember                            // World.Members, tries par personne puis par groupe
{
	FNpcId Npc;
	uint32 Group = 0;
	int32  SinceDay = 0;
	uint8  Role = 0;
	uint8  Loyalty = 50;                     // 0 a 100
	uint16 Pad = 0;
};
static_assert(sizeof(FSimMember) == 16, "FSimMember : 16 octets");

struct FGroupRules
{
	int32 MaxPerNpc = 3;                     // [D]
	int32 LeastToFound = 3;
	int32 SeedMin = 3, SeedMax = 6;          // au depart, dans chaque village
	int32 FoundPerMille = 25;                // par mois, pour celui qui en aurait le caractere
	int32 LeaveBelow = 20;                   // de loyaute
	int32 DuesPerMille = 10;                 // par mois, de ce qui depasse la bourse ordinaire
	int32 SickHelpDays = 10;                 // journees de travail versees a un membre couche
	int32 QualityBonus = 60;                 // pour mille, pour l'ouvrage d'un membre d'une guilde
	int32 PriceFloorPerMille = 950;          // du prix ordinaire : un membre ne vend pas moins cher
	int32 VitalEmptyDays = 60;               // un metier vital sans personne : le seigneur passe outre
	int32 CellKnows = 3;                     // [D] un membre d'une societe secrete en connait trois au plus
};

struct FGroupStats                           // jamais sauvegarde
{
	int32 Founded[(int32)EGroupKind::Count] = {}, Ended[(int32)EGroupKind::Count] = {};
	int32 Joined = 0, Left = 0, Refused = 0, Overruled = 0, Betrayed = 0, HelpedFlee = 0, Conflicts = 0;
	int64 Dues = 0, Helped = 0;
	FString Story, Conflict;
};

VOXELAISIMULATIONMODULE_API const TCHAR* GroupKindName(EGroupKind Kind);
VOXELAISIMULATIONMODULE_API FSimGroup* FindGroup(FSimWorld& World, uint32 Id);
VOXELAISIMULATIONMODULE_API const FSimGroup* FindGroup(const FSimWorld& World, uint32 Id);
/** Le groupe de cette sorte qui se tient a cet endroit (une bande et son camp). */
VOXELAISIMULATIONMODULE_API const FSimGroup* FindGroupAt(const FSimWorld& World, EGroupKind Kind, FLocationId Place);
VOXELAISIMULATIONMODULE_API const FSimGroup* FindGroupOfKind(const FSimWorld& World, EGroupKind Kind);
/** Les lignes de cette personne : une recherche, jamais un parcours. */
VOXELAISIMULATIONMODULE_API TArrayView<const FSimMember> MembershipsOf(const FSimWorld& World, FNpcId Npc);
/** 0 : il n'est dans aucun groupe de cette sorte. */
VOXELAISIMULATIONMODULE_API uint32 GroupOf(const FSimWorld& World, FNpcId Npc, EGroupKind Kind);
VOXELAISIMULATIONMODULE_API void MembersOf(const FSimWorld& World, uint32 Group, TArray<FNpcId>& Out);   // par numero croissant
VOXELAISIMULATIONMODULE_API uint32 NewGroupId(FSimWorld& World);
VOXELAISIMULATIONMODULE_API FSimGroup& AddGroup(FSimWorld& World, uint32 Id, EGroupKind Kind, FNpcId Head, FLocationId Place);
VOXELAISIMULATIONMODULE_API bool JoinGroup(FSimWorld& World, FNpcId Npc, uint32 Group, EGroupRole Role = EGroupRole::Member, int32 Loyalty = 50);
/** Le dernier parti ferme la porte : un groupe sans membre disparait, son argent va au dernier. */
VOXELAISIMULATIONMODULE_API void LeaveGroup(FSimWorld& World, FNpcId Npc, uint32 Group);
VOXELAISIMULATIONMODULE_API int64 GroupMoney(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API void SerializeGroupBlock(FArchive& Ar, FSimWorld& World);
VOXELAISIMULATIONMODULE_API bool ValidateGroups(const FSimWorld& World, FString& OutError);
VOXELAISIMULATIONMODULE_API FString DescribeGroups(const FSimWorld& World);
