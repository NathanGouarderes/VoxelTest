#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"
#include "Sim/SimTalk.h"

struct FSimWorld;

// =====================================================================
//  Phase 9B, section 10 : ce que l'on a vu, et ce qui reste sur place.
//
//  C'est l'ACTE qui appelle SightAct, au moment ou il a lieu, avec son vrai auteur. Ce fichier rend deux choses :
//   - des faits dans les carnets de ceux qui ont vu, avec le nom qu'ILS croient avoir reconnu, parfois faux ;
//   - des indices, qui ne contiennent JAMAIS de nom : une taille, une couleur, une sorte d'arme.
//  Apres, le vrai auteur est oublie. L'enquete (SimJustice) ne lit que les carnets et les indices.
// =====================================================================

// Valeurs SAUVEGARDEES.
enum class EClueKind : uint8 { None = 0, Wound = 1, Footprint = 2, Cloth = 3, Tool = 4, Count };

struct FSimClue                        // World.Clues, par ordre d'arrivee : 20 octets, quelques dizaines de lignes
{
	int32     Day = 0;
	FIntPoint Meters = FIntPoint::ZeroValue;
	uint16    Value = 0;               // sorte d'arme ; classe de taille + 16 s'il boite ; couleur ; indice d'outil
	uint8     Kind = 0;
	uint8     Strength = 0;            // 0..100 : facilite a le trouver
};

struct FSimAct
{
	EFactType Fact = EFactType::None;
	FNpcId    Author, Victim;
	FLocationId Where;                 // invalide : dehors
	FIntPoint Meters = FIntPoint::ZeroValue;
	uint8     Weapon = 0;              // EFightWeapon ; 0 : pas de plaie
	bool      bHidden = false;         // il s'est couvert le visage
	bool      bInsideOnly = false;     // rien a voir de l'exterieur
};

struct FSightRules
{
	int32 RangeDark = 20, RangeDay = 130;
	int32 LightDay = 1000, LightDusk = 600, LightMoon = 300, LightNight = 50;
	int32 Sure = 600, Believes = 200;
	int32 FaceHidden = 300, ScarBonus = 200;
	int32 IndoorsSeesOut = 150;        // [P] par la porte ou la fenetre
	int32 ClearView = 500;             // [P] plus de 20 m : rien ne cache la scene
	int32 MaxWatchers = 8;
	int32 HeightCm = 6;                // on confond des gens de taille proche
	int32 FootprintDays = 5, ClothDays = 20, OtherDays = 60;
	int32 FootprintPerMille = 500, ClothPerMille = 150;   // [P]
};

struct FSightStats { int64 Acts = 0, Watchers = 0, Recognised = 0, Believed = 0, Mistaken = 0, Shapes = 0, Clues = 0; };

/** Section 10.1, pur : 0 a 1000. Les cinq lignes du tableau du cahier sont un essai. */
VOXELAISIMULATIONMODULE_API int32 RecognisePerMille(const FSightRules& Rules, int32 DistanceMeters, int32 Light, int32 Familiarity, bool bHidden, bool bKnownScar);
VOXELAISIMULATIONMODULE_API int32 LightAt(const FSimWorld& World, FSimTime Time);
VOXELAISIMULATIONMODULE_API int32 FamiliarityPerMille(const FSimWorld& World, FNpcId Holder, FNpcId Other);
VOXELAISIMULATIONMODULE_API int32 FootprintClass(const FSimWorld& World, const FNpcRecord& R);
VOXELAISIMULATIONMODULE_API int32 ClothColour(const FSimWorld& World, FNpcId Npc);
/** Renvoie le nombre de gens qui croient savoir qui c'est. */
VOXELAISIMULATIONMODULE_API int32 SightAct(FSimWorld& World, const FSimAct& Act);
/** Dans une maison ou un champ, puis SightAct. */
VOXELAISIMULATIONMODULE_API int32 SightAt(FSimWorld& World, EFactType Fact, FNpcId Author, FNpcId Victim, FLocationId Where);
VOXELAISIMULATIONMODULE_API void  SightVillageDay(FSimWorld& World);   // les indices s'effacent
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimClue& C);
