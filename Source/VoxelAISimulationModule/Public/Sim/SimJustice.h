#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"
#include "Sim/SimSight.h"

struct FSimWorld;
struct FSimActivityChoice;

// =====================================================================
//  Phase 9B, sections 11 a 14 : le prevot, l'enquete, la preuve, la peine.
//
//  REGLE : ce fichier ne lit JAMAIS la verite (SimCrimeTruth.h : l'essai TruthIsLocked). Un suspect a toujours une raison
//  visible : un temoin, un oui-dire, un indice, un conflit connu. FSimDeposition garde qui a dit quoi, pour VoxelAI.Case.
//
//  Condamner demande DEUX TEMOINS DIRECTS ou UN AVEU repete. Une demi-preuve (un temoin, ou deux indices) permet seulement
//  d'interroger durement ou de demander un duel.
//
//  Prevot, sergent et juge sont des FONCTIONS (World.Offices), pas des metiers : le tirage des metiers ne change pas.
//  Les amendes vont a la victime, puis a la halle, qui est deja la bourse du seigneur et paie deja les gardes.
// =====================================================================

// Valeurs SAUVEGARDEES : ajouter avant Count.
enum class EOffice : uint8 { None = 0, Provost = 1, Sergeant = 2, Judge = 3, Count };
enum class ECaseStage : uint8 { Inquiry = 0, Pressure = 1, Duel = 2, Closed = 3, Count };
enum class EVerdict : uint8 { Open = 0, Guilty = 1, Freed = 2, Unsolved = 3, Count };
enum class ESentence : uint8 { None = 0, Restore = 1, Fine = 2, Pillory = 3, Jail = 4, Banish = 5, Death = 6, Custody = 7, Asylum = 8, Warning = 9, Penance = 10, Bondage = 11, Count };
enum class EDepositionKind : uint8 { Direct = 0, Hearsay = 1, Clue = 2, KnownConflict = 3, Alibi = 4, NamedByAccused = 5, Confession = 6, Denial = 7, Bribe = 8, Count };

struct FSimOffice { FNpcId Npc; uint8 Office = 0; int32 SinceDay = 0; };
struct FSimSuspect { FNpcId Npc; int32 Weight = 0; uint8 Direct = 0; uint8 Clues = 0; };
struct FSimDeposition { FNpcId By, Against; int32 Day = 0; int16 Weight = 0; uint8 Kind = 0; };

struct FSimCase                        // World.Cases, par Id
{
	uint32      Id = 0;
	FNpcId      Victim, Plaintiff, Accused;
	FLocationId Where;
	FIntPoint   Meters = FIntPoint::ZeroValue;
	int32       EventDay = 0, OpenDay = 0, NextDay = 0, CloseDay = 0;
	int32       Value = 0;             // deniers perdus, a peu pres
	EFactType   Fact = EFactType::None;
	uint8       Stage = 0, Verdict = 0, Sentence = 0;
	uint8       Grave = 0;             // meurtre, incendie, agression au couteau
	uint8       Sessions = 0, Means = 0;
	uint8       Confessed = 0;         // 1 : hier, dans la salle ; 2 : repete
	uint8       bSearched = 0;
	uint8       bOverturned = 0;       // un autre a avoue : le premier condamne etait innocent
	TArray<FSimSuspect>     Suspects;  // six au plus
	TArray<FNpcId>          ToAsk, Asked;
	TArray<FSimClue>        Clues;     // quatre au plus
	TArray<FSimDeposition>  Deposits;
};

struct FSimSentence { FNpcId Npc; uint32 Case = 0; int32 SinceDay = 0, UntilDay = 0; uint8 Kind = 0; };   // enferme ou au pilori en ce moment
struct FSimBlackmail { FNpcId By, Payer; int32 NextDay = 0, UntilDay = 0; };

struct FJusticeRules
{
	bool bEnabled = true;              // faux : exactement la phase 9A
	FSightRules Sight;
	int32 WatchRoundMeters = 400;      // [P] le guet passe quelque part dans ce rayon
	int32 PerSergeant = 300, MaxSergeants = 4;
	int32 MaxOpen = 8, MaxSuspects = 6, AskPerDay = 3, InquiryDays = 20;
	int32 KeepDays = 1095;             // les affaires fermees ; un meurtre reste
	int32 WeightDirect = 400, WeightHearsay = 60, WeightConflict = 120, WeightAlibi = -300;
	int32 ComplainTheft = 350, ComplainBlows = 300, ComplainStrong = 700, ComplainGrave = 900;   // [P]
	int32 HearsayFrom = 300;
	int32 Pressure[3] = { 100, 250, 500 };
	int32 MaxSessions = 3, JailDaySoftens = 40, TortureDeath = 10;
	int32 DuelPerMille = 400;          // [P] une partie le demande et le juge accepte
	int32 LiePerMille = 120, LieForce = 500, LieHonour = 30;   // [P] accuser a tort, expres
	int32 BribePerMille = 300, BribeMoney = 60, BribeHonour = 30;   // [P]
	int32 BlackmailPerMille = 200, BlackmailMonths = 12;   // [P]
	int32 FearPerSentence = 150, FearMax = 1500;
	int32 CrowdMax = 60;
};

struct FJusticeStats
{
	int64 Opened = 0, ByKind[5] = {}, Guilty = 0, Freed = 0, Unsolved = 0, Overturned = 0;
	int64 ByWitness = 0, ByConfession = 0, ByDuel = 0;
	int64 Asked = 0, Silent = 0, Lies = 0, Bribes = 0, BribeMoney = 0, Blackmails = 0, BlackmailMoney = 0;
	int64 Sessions = 0, Tortures = 0, TortureRefused = 0, DiedInRoom = 0, Recanted = 0, Duels = 0, Cheats = 0;
	int64 Sentences[(int32)ESentence::Count] = {};
	int64 FinesPaid = 0;
};

VOXELAISIMULATIONMODULE_API bool JusticeOn(const FSimWorld& World);
/** Le prevot, les sergents et le juge ; remplace les morts. Ne touche a aucun metier. */
VOXELAISIMULATIONMODULE_API void AppointWatch(FSimWorld& World);
VOXELAISIMULATIONMODULE_API FNpcId FindOffice(const FSimWorld& World, EOffice Office);
VOXELAISIMULATIONMODULE_API FNpcId NightWatch(const FSimWorld& World, int32 Which);   // 0 ou 1 : l'adulte de garde cette nuit
/** Une plainte, un corps. 0 : pas de prevot, trop d'affaires, ou deja ouverte. */
VOXELAISIMULATIONMODULE_API uint32 OpenCase(FSimWorld& World, EFactType Fact, FNpcId Victim, FNpcId Plaintiff, FLocationId Where, FIntPoint Meters, int32 EventDay, int32 Value, bool bGrave);
/** La victime ira-t-elle voir le prevot ? Puis OpenCase. */
VOXELAISIMULATIONMODULE_API uint32 Complain(FSimWorld& World, EFactType Fact, FNpcId Victim, FNpcId Plaintiff, FLocationId Where, FIntPoint Meters, int32 EventDay, int32 Value, bool bGrave, int32 PerMille);
VOXELAISIMULATIONMODULE_API void JusticeVillageDay(FSimWorld& World);

/** Section 12.2, pur. Sous 0, il cede. La formule ne sait pas s'il est coupable. */
VOXELAISIMULATIONMODULE_API int32 ResistanceOf(int32 Courage, int32 Discipline, int32 Fear, int32 Guilt, int32 Pressure, int32 JailDays, int32 SoftensPerDay);
/** Section 12.1, pur. */
VOXELAISIMULATIONMODULE_API bool IsProven(int32 DirectWitnesses, bool bConfessedTwice);
VOXELAISIMULATIONMODULE_API bool IsHalfProof(int32 DirectWitnesses, int32 SeriousClues);

VOXELAISIMULATIONMODULE_API void HoldNpc(FSimWorld& World, FNpcId Npc, ESentence Kind, int32 Days, uint32 Case);   // l'enferme, quoi qu'il fasse
/** Execute la peine deja ecrite dans l'affaire (phase 11A : apres un asile, ou malgre lui). */
VOXELAISIMULATIONMODULE_API void CarryOutSentence(FSimWorld& World, uint32 Case);
VOXELAISIMULATIONMODULE_API const FSimSentence* FindHeld(const FSimWorld& World, FNpcId Npc);   // enferme ou expose : il ne choisit plus
VOXELAISIMULATIONMODULE_API FSimActivityChoice HeldActivity(const FSimWorld& World, const FNpcRecord& R);
VOXELAISIMULATIONMODULE_API void HeldActivityEnd(FSimWorld& World, FNpcId Npc);                 // sa famille lui apporte a manger
/** Ce qu'il craint : les peines qu'il a vues ou apprises. Base si la justice n'existe pas. */
VOXELAISIMULATIONMODULE_API int32 BelievedPunishment(const FSimWorld& World, const FNpcRecord& R, int32 Base);

VOXELAISIMULATIONMODULE_API const FSimCase* FindCase(const FSimWorld& World, uint32 Id);
VOXELAISIMULATIONMODULE_API bool ValidateJustice(const FSimWorld& World, FString& OutError);
VOXELAISIMULATIONMODULE_API FString DescribeJustice(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API FString FormatCase(const FSimWorld& World, uint32 Id);
VOXELAISIMULATIONMODULE_API void SerializeJustice(FArchive& Ar, FSimWorld& World);
