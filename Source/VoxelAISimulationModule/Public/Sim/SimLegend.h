#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"
#include "Sim/SimPlaces.h"
#include "Sim/SimFaith.h"

struct FSimWorld;
struct FSimDate;
struct FLegendTruth;

// =====================================================================
//  Les legendes (phase 11D) : l'energie de chacun, les « dieux », les grands maitres du ki, une religion qui nait d'un exploit.
//
//  Un « dieu » est une personne tres puissante que des gens prient. Ce fichier ne connait que ce que TOUT LE MONDE raconte.
//  La vraie force est ailleurs (SimLegendTruth.h, prive), et aucune regle d'ici ne la lit.
// =====================================================================

// ---------- Les tables publiques ----------
struct FLegendDef                            // Legends.json : douze fiches, vides a la livraison. L'utilisateur les ecrit
{
	FName  Key;
	FString Name, Domain, Story, Place, Symbol;
	EPowerSource Power = EPowerSource::None;
	bool IsActive() const { return !Name.IsEmpty() && Power != EPowerSource::None; }
};
struct FMasterDef                            // Masters.json
{
	FName  Key;
	FString Name;
	int32  Rank = 0;                         // 1 : le plus puissant
	bool   bCanFall = true;                  // faux : jamais tire au sort ; seule la commande d'un administrateur peut le faire tomber
	bool IsActive() const { return !Name.IsEmpty(); }
};
struct FLegendBook { TArray<FLegendDef> Legends; TArray<FMasterDef> Masters; };
VOXELAISIMULATIONMODULE_API bool ParseLegends(const FString& Json, FLegendBook& Out, TArray<FString>& OutErrors);
VOXELAISIMULATIONMODULE_API bool ParseMasters(const FString& Json, FLegendBook& Out, TArray<FString>& OutErrors);
VOXELAISIMULATIONMODULE_API TSharedPtr<const FLegendBook> LoadDefaultLegends();

// ---------- L'etat ----------
enum class EExploit : uint8 { None = 0, SavedFromFire = 1, BeatBand = 2, FedTheHungry = 3, SurvivedAlone = 4, SavedFromRubble = 5, Count };   // SAUVEGARDE

struct FSimExploit                           // un exploit dont on parle encore
{
	FNpcId Hero;
	int32  Day = 0;
	uint8  Kind = 0;
	uint8  bTried = 0;                       // quelqu'un a deja preche, sans suite
	uint16 Pad = 0;
};
struct FSimBranch                            // une religion nee d'un exploit : une branche d'une ecole
{
	uint32 Group = 0;                        // World.Groups, sorte Branch
	FNpcId Hero, Preacher;
	int32  BornDay = 0, EndDay = 0;          // EndDay 0 : elle vit
	int32  Most = 0;                         // le plus de fideles qu'elle ait eus
	uint8  Base = 0;                         // l'ecole dont elle garde tout, sauf une ou deux regles
	uint8  Dropped = 0, Added = 0;           // ETaboo ; 0 : rien
	uint8  Kind = 0;                         // EExploit
	uint8  Mood = 0;                         // 0 heureux, 1 effraye, 2 il en abuse
	uint8  Pad[3] = {};
};
struct FSimDrained                           // vide de son energie par celui qu'il prie. Trie par personne
{
	FNpcId Npc;
	int32  Day = 0;
	uint8  Before = 0;                       // son energie d'avant
	uint8  WorkDays = 0;                     // jours d'epuisement
	uint16 Pad = 0;
};
struct FSimMasterState { bool bFallen = false; int32 FallDay = 0; };

struct FSimLegends
{
	bool bSeeded = false;
	TArray<uint8> Devotion;                  // PARALLELE a Population : le rang du « dieu » qu'il prie + 1. 0 : aucun
	TArray<int64> Prayer;                    // PARALLELE aux fiches : somme de energie x foi / 100 du village, chaque nuit
	TArray<int32> DrainDay;                  // PARALLELE aux fiches ; 0 : jamais
	TArray<FSimMasterState> Masters;         // PARALLELE aux grands maitres
	TArray<FSimDrained> Drained;
	TArray<FSimExploit> Exploits;
	TArray<FSimBranch>  Branches;            // les finies restent : on s'en souvient
};

struct FLegendRules
{
	bool  bEnabled = true;                   // coupe : exactement la phase 11C
	// ---------- L'energie [D] ----------
	int32 Pull = 30, Spread = 15, Gift = 15, GiftPerMille = 150;
	int32 SawAtStart = 700;                  // pour mille des grands croyants qui ont deja vu un signe
	// ---------- Les « dieux » ----------
	int32 PrayFrom = 40;                     // de foi, pour en prier un en particulier
	int32 PrayerCap = 5000, PrayerFactor = 4;
	int32 DrainOneIn = 200;                  // par an et par « dieu » actif
	int32 DrainBack = 30;                    // jours pour retrouver son energie
	int32 TiredMin = 3, TiredMax = 10, TiredWork = 300;
	int32 DrainDeath = 20, DrainOldFrom = 70;
	// ---------- Une religion nait ----------
	int32 KnowPerMille = 80, KnowLeast = 20; // ceux qui racontent l'exploit
	int32 PreachPerMille = 60;               // par mois, chez celui a qui il manque quelque chose
	int32 PreachFaith = 65;
	int32 Twelve = 12;                       // [D]
	int32 TalkedDays = 4 * 365;
	int32 JoinPerMille = 30, LeavePerMille = 14;   // par mois
	// ---------- Le heros ----------
	int32 HeroFightMax = 300;                // pour mille [D]
	int32 HeroFightPerForce = 4;
};

struct FLegendStats
{
	int32 Exploits[(int32)EExploit::Count] = {};
	int32 Born = 0, Ended = 0, Failed = 0, Drains = 0, Emptied = 0, DrainDead = 0, YoungDead = 0, HeroFights = 0, HeroSigns = 0;
	FString Birth, End, Drain, Fall;
};

// ---------- Fonctions pures ----------
/** 0 a 100. Les deux parents, la moyenne du monde, le hasard, et parfois un don. */
VOXELAISIMULATIONMODULE_API int32 BornPotential(const FLegendRules& Rules, int32 Mother, int32 Father, uint64 Seed);
/** Sans parents connus : comme si le monde existait depuis longtemps (cinq generations tirees). */
VOXELAISIMULATIONMODULE_API int32 SettledPotential(const FLegendRules& Rules, uint64 Seed);
/** La partie entiere de la racine cubique, sans virgule. */
VOXELAISIMULATIONMODULE_API int64 IntegerCubeRoot(int64 Value);
/** Min(5000, 4 x racine cubique) : chaque fidele compte, de moins en moins. */
VOXELAISIMULATIONMODULE_API int64 PrayerForce(int64 Prayer);
/** Un sur cent mille, une fois, quand un grand maitre apparait. */
VOXELAISIMULATIONMODULE_API bool MasterBornCorrupt(uint64 WorldSeed, uint64 Appearance);

// ---------- Lire ----------
VOXELAISIMULATIONMODULE_API bool LegendOn(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API int32 FindLegend(const FSimWorld& World, FName Key);
VOXELAISIMULATIONMODULE_API int32 FindMaster(const FSimWorld& World, FName Key);
/** Le village et les autres villes. */
VOXELAISIMULATIONMODULE_API int64 LegendPrayer(const FSimWorld& World, int32 Legend);
VOXELAISIMULATIONMODULE_API int32 LegendWorkPerMille(const FSimWorld& World, FNpcId Npc);
VOXELAISIMULATIONMODULE_API const FSimBranch* BranchOf(const FSimWorld& World, FNpcId Npc);
/** L'interdit tel que SA branche le voit : son ecole, avec une ou deux regles changees. */
VOXELAISIMULATIONMODULE_API int32 BranchTabooWeight(const FSimWorld& World, FNpcId Npc, ETaboo Act, int32 SchoolWeight);
/** Ce que les prieres ajoutent a un heros vivant. Il ne le comprend pas lui-meme. */
VOXELAISIMULATIONMODULE_API int32 HeroForce(const FSimWorld& World, FNpcId Npc);
VOXELAISIMULATIONMODULE_API int32 HeroFightEdge(const FSimWorld& World, FNpcId Npc);
/** Les trois rangs du ki au village. 0 : aucun ; 1 : eleve ; 2 : maitre. Un grand maitre n'est jamais un habitant. */
VOXELAISIMULATIONMODULE_API int32 KiRankOf(const FSimWorld& World, const FNpcRecord& Record);

// ---------- Agir ----------
VOXELAISIMULATIONMODULE_API void NoteExploit(FSimWorld& World, FNpcId Hero, EExploit Kind);
/** Il prend tout a tous ses fideles, au meme instant. Rend le nombre de personnes videes au village. */
VOXELAISIMULATIONMODULE_API int32 DrainFaithful(FSimWorld& World, int32 Legend);
/** Un grand maitre tombe : une decision du serveur. Faux : cle inconnue, place vide, ou deja tombe. */
VOXELAISIMULATIONMODULE_API bool MasterFall(FSimWorld& World, FName Key);
VOXELAISIMULATIONMODULE_API void SeedLegends(FSimWorld& World);
VOXELAISIMULATIONMODULE_API void LegendVillageDay(FSimWorld& World, const FSimDate& Date);
VOXELAISIMULATIONMODULE_API void LoadLegendTruth(FSimWorld& World);          // SimLegendTruth.cpp

// ---------- Sauver, verifier, montrer ----------
VOXELAISIMULATIONMODULE_API void SerializeLegendBlock(FArchive& Ar, FSimWorld& World);
VOXELAISIMULATIONMODULE_API bool ValidateLegends(const FSimWorld& World, FString& OutError);
VOXELAISIMULATIONMODULE_API FString DescribeLegends(const FSimWorld& World);
/** Ce que tout le monde sait d'un « dieu » ou d'un grand maitre. Jamais sa force. */
VOXELAISIMULATIONMODULE_API FString DescribeLegend(const FSimWorld& World, FName Key);
/** La SEULE porte de sortie de la vraie force : la commande d'un administrateur, sur le serveur. Ne l'appelle nulle part ailleurs. */
VOXELAISIMULATIONMODULE_API FString AdminLegendForce(const FSimWorld& World, FName Key);
VOXELAISIMULATIONMODULE_API const TCHAR* ExploitName(EExploit Kind);

/** Pour plus tard : un « dieu » ou un grand maitre que l'on rencontre. Rien ne le met en oeuvre, sauf un essai. */
class ILegendActor
{
public:
	virtual ~ILegendActor() = default;
	virtual bool Appear(FName Key, const FIntPoint& Meters) = 0;
	virtual void Speak(FName Key, const FString& Text) = 0;
	virtual bool StartFight(FName Key, FNpcId Against) = 0;      // c'est la, et seulement la, que sa force se decouvre
};
