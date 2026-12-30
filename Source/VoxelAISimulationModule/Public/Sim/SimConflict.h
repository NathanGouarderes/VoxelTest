#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"
#include "Sim/SimFight.h"
#include "Sim/SimInjury.h"
#include "Sim/SimTheft.h"
#include "Sim/SimFire.h"
#include "Sim/SimPlot.h"

struct FSimWorld;

// =====================================================================
//  Phase 9A : l'envie, les griefs, l'escalade.
//
//  Un GRIEF va d'une personne vers celle qu'elle CROIT responsable : elle peut hair un innocent.
//  Une fois par mois, ceux qui en veulent assez a quelqu'un comparent : monter d'une etape, refaire la meme,
//  chercher un mediateur, l'eviter, ne rien faire. Une etape de plus demande d'avoir essaye la precedente.
//  Tout est rare : une ligne par paire concernee, aucun parcours chaque jour.
//  Coupee (bEnabled = false) : la simulation est identique a la phase 8.
// =====================================================================

// Tout acte qui fait du mal a quelqu'un. Il n'y a PAS de valeur pour une violence sexuelle : elle n'existe pas dans ce jeu.
enum class EViolenceKind : uint8
{
	Threat, Robbery, Assault, Kill,                    // entre habitants
	Question, Imprison, Torture, Execute,              // par la justice (9B)
	Count
};

/** LA porte de tout acte violent. Faux si l'un des deux a moins de 16 ans, si ce sont des conjoints (maries, ou qui se frequentent),
 *  si c'est la meme personne, si l'un est mort, ou si un joueur devait etre emprisonne de force, torture ou execute.
 *  Un complice passe par la meme porte, une fois comme auteur. */
VOXELAISIMULATIONMODULE_API bool IsAllowedTarget(const FSimWorld& World, FNpcId Author, FNpcId Target, EViolenceKind Kind);

// Pourquoi il lui en veut. Valeurs SAUVEGARDEES : ajouter a la fin. 31 au plus (cinq bits, voir GrievanceBit).
enum class EGrievanceCause : uint8
{
	None = 0, Envy = 1, Land = 2, Theft = 3, Love = 4, Blows = 5, Sabotage = 6, KinKilled = 7, Threat = 8, Inheritance = 9, Command = 10, Cheated = 11,
	Count
};

// Les actes que l'on compare chaque mois. Valeurs SAUVEGARDEES dans Stage (1 a 5).
enum class EConflictAct : uint8 { None = 0, Slander = 1, Threaten = 2, Sabotage = 3, Assault = 4, Murder = 5, Mediate = 6, Avoid = 7, Count };

namespace GrievanceBit
{
	constexpr uint8 CauseMask = 0x1F;
	constexpr uint8 Next      = 0x20;                  // il est decide : l'etape suivante, a la prochaine occasion
	constexpr uint8 Again     = 0x40;                  // il est decide : la meme etape, a la prochaine occasion
	constexpr uint8 Avoids    = 0x80;                  // il l'evite
	constexpr uint8 Pending   = Next | Again;
}

// Un grief. 16 octets. World.Grievances est trie par (Holder, Target).
struct FSimGrievance
{
	FNpcId Holder;
	FNpcId Target;                     // celui qu'il CROIT responsable
	int32  LastDay = 0;                // jour du dernier acte
	int16  Force = 0;                  // 0 a 1000
	uint8  Stage = 0;                  // derniere etape essayee (EConflictAct, 0 a 5)
	uint8  CauseBits = 0;              // EGrievanceCause + GrievanceBit

	EGrievanceCause Cause() const { return (EGrievanceCause)(CauseBits & GrievanceBit::CauseMask); }
	bool Has(uint8 Bit) const { return (CauseBits & Bit) != 0; }
	void Set(uint8 Bit) { CauseBits = (uint8)(CauseBits | Bit); }
	void Clear(uint8 Bit) { CauseBits = (uint8)(CauseBits & (0xFF ^ Bit)); }
};
static_assert(sizeof(FSimGrievance) == 16, "FSimGrievance : 16 octets");

struct FConflictRules
{
	bool  bEnabled = true;             // toute la partie 9A
	int32 MaxStage = 5;                // derniere etape permise (essais) ; 5 = tout

	// --- L'envie ---
	int32 EnvyHomes = 6;               // foyers compares au plus
	int32 EnvyMin = 200;
	int32 EnvyDays = 60;
	int32 EnvyLoss = 400;              // perdre une terre ou un amour face a quelqu'un
	int32 SpurWorkPerMille = 150;      // elan : travail +15 % a pleine envie
	int32 SpurBias = 60;               // [P] neuf villages : 47 % d'elans sans lui. Les envieux ont moins recolte, donc souvent moins de zele
	int32 SourPerMonth = 20;           // aigreur : le grief grandit
	int32 SourOpinionCap = 12;         // et l'opinion baisse d'un point par mois, douze au plus

	// --- Les griefs ---
	int32 LandForce = 300, TheftForce = 250, LoveForce = 400, BlowsForce = 350, SabotageForce = 600, KinForce = 1000, ThreatForce = 150;
	int32 FadePerMille = 50;           // par mois
	int32 FadeAvoidPerMille = 100;     // par mois, quand il l'evite
	int32 ForgetBelow = 10;            // doit rester SOUS SourPerMonth : a 20, un grief d'envie mourait le jour de sa naissance

	// --- L'escalade ---
	int32 StageForce[6] = { 0, 150, 300, 450, 600, 850 };
	int32 StageGravity[6] = { 0, 50, 150, 350, 600, 1500 };
	int32 StageRisk[6] = { 0, 100, 300, 300, 600, 500 };   // [P] risque cru sans rien savoir du lieu
	int32 StageWaitDays = 30;
	int32 ShockForce = 1200;           // chagrin + colere dus a cette personne : on saute des etapes
	int32 FearOfPunishment = 300;      // [P] ce que chacun craint sans avoir jamais vu une peine
	int32 DependantWeight = 100, DependantMax = 400;
	int32 LandGainMax = 300;

	// --- Ce qui arrete ---
	int32 ConfidePerMille = 300;       // [P] par mois, il en parle a son meilleur ami
	int32 CalmMin = 100, CalmMax = 250;
	int32 StirPerMille = 100;          // un ami agressif attise
	int32 FriendAggressive = 40;
	int32 MediatorAge = 50, MediatorOpinion = 20;
	int32 AvoidPlacePerMille = 700;    // poids d'une activite la ou se trouve celui qu'il evite

	// --- Medire, menacer ---
	int32 SlanderListeners = 2, SlanderOpinion = 3, SlanderCap = 15, SlanderDays = 365;
	int32 ThreatFearMin = 200, ThreatFearMax = 500, ThreatFearDays = 20;
	int32 ThreatYieldPerMille = 400;   // la cible cede : le grief baisse d'autant

	FFightRules  Fight;                // se battre (SimFight.h)
	FInjuryRules Injury;               // les plaies (SimInjury.h)
	FTheftRules  Theft;                // voler, saccager (SimTheft.h)
	FFireRules   Fire;                 // le feu (SimFire.h)
	FPlotRules   Plot;                 // projets de meurtre, bagarres, corps (SimPlot.h)
};

// Pourquoi il a decide cela. Transitoire : pour la fiche, le banc et les tests.
struct FSimConflictChoice
{
	FNpcId Holder, Target;
	int32  Day = 0;
	int32  Force = 0;
	EConflictAct Act = EConflictAct::None;
	EConflictAct Tried = EConflictAct::None;   // l'etape pesee, meme refusee
	int32  Attraction = 0, Gain = 0, Morale = 0, Fear = 0, Dependants = 0, Calm = 0;
	int32  Mediate = 0, Avoid = 0, Nothing = 0;
	bool   bShock = false;
};

struct FConflictStats
{
	int64 EnvyRaised = 0, EnvySpur = 0, EnvySour = 0;
	TSet<uint32> SpurPeople, SourPeople;   // les memes, par personne : un envieux revient chaque mois
	int64 Raised[(int32)EGrievanceCause::Count] = {};
	int64 Acts[(int32)EConflictAct::Count] = {};
	int64 Lost = 0;                    // decides, jamais faits : pas d'occasion
	int64 Refused = 0;                 // la porte IsAllowedTarget a dit non
	int64 Calmed = 0, Stirred = 0, Mediated = 0, MediationFailed = 0;
	int64 ThreatYield = 0, ThreatReply = 0, ThreatIgnored = 0;
	TArray<FSimConflictChoice> Choices;   // les derniers, 4 000 au plus
};

VOXELAISIMULATIONMODULE_API bool ConflictOn(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API const FSimGrievance* FindGrievance(const FSimWorld& World, FNpcId Holder, FNpcId Target);
/** Ajoute Amount au grief (cree la ligne). La cause la plus forte reste. Sans effet entre conjoints, sur soi, ou si l'un est mort (a sa connaissance). */
VOXELAISIMULATIONMODULE_API void AddGrievance(FSimWorld& World, FNpcId Holder, FNpcId Target, EGrievanceCause Cause, int32 Amount);

/** Fonction pure : ce que l'envie retient d'un ecart. Ambition, loyaute et opinion de -100 a 100. */
VOXELAISIMULATIONMODULE_API int32 EnvyFrom(int32 Theirs, int32 Mine, int32 Ambition, int32 Loyalty, int32 Opinion);
/** Vrai : son envie le fait travailler. Faux : elle l'aigrit. Selon son caractere de maintenant. */
VOXELAISIMULATIONMODULE_API bool  EnvySpurs(const int8* Personality, int32 Bias = 0);
/** Poids sur le travail : 1000 sans envie ou s'il est aigri. */
VOXELAISIMULATIONMODULE_API int32 EnvyZealPerMille(const FSimWorld& World, const int8* Personality, int32 EnvyLevel);

/** La note d'un acte (section 5.2), sans rien changer au monde. */
VOXELAISIMULATIONMODULE_API FSimConflictChoice WeighConflict(const FSimWorld& World, const FSimGrievance& Grievance);

// --- Branchements ---
VOXELAISIMULATIONMODULE_API void ConflictVillageDay(FSimWorld& World);                                  // agit le premier du mois
VOXELAISIMULATIONMODULE_API void ConflictOnEncounter(FSimWorld& World, FNpcId A, FNpcId B, FLocationId Where);   // Where invalide : en chemin
VOXELAISIMULATIONMODULE_API void ConflictOnLandLost(FSimWorld& World, FNpcId Loser, FNpcId Winner);
VOXELAISIMULATIONMODULE_API void ConflictOnRival(FSimWorld& World, FNpcId Betrayed, FNpcId Rival);
VOXELAISIMULATIONMODULE_API void ConflictOnMarriage(FSimWorld& World, FNpcId A, FNpcId B);
VOXELAISIMULATIONMODULE_API void ConflictOnInheritance(FSimWorld& World, FNpcId Loser, FNpcId Winner);
/** 1000, ou moins si la personne qu'il evite est a ce lieu en ce moment. */
VOXELAISIMULATIONMODULE_API int32 ConflictPlacePerMille(const FSimWorld& World, FNpcId Id, FLocationId Where);

VOXELAISIMULATIONMODULE_API bool    ValidateConflicts(const FSimWorld& World, FString& OutError);
VOXELAISIMULATIONMODULE_API FString DescribeConflicts(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API FString FormatConflictSheet(const FSimWorld& World, FNpcId Id);
VOXELAISIMULATIONMODULE_API const TCHAR* GrievanceCauseName(EGrievanceCause Cause);
VOXELAISIMULATIONMODULE_API const TCHAR* ConflictActName(EConflictAct Act);

VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimGrievance& G);
