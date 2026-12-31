#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"
#include "Sim/SimPlaces.h"
#include "Sim/SimMind.h"

struct FSimWorld;
struct FSimDate;

// =====================================================================
//  Phase 11C : le maire, l'assemblee, et les quatre facons de renverser un seigneur.
//  Un foyer, une voix, portee par l'adulte present le plus age qui le veut. Femmes et hommes a egalite, partout.
//  Cout : foyers x orateurs. Jamais foyers x foyers.
// =====================================================================

/** SAUVEGARDE : ajouter a la fin. Un sujet sans effet reel n'a pas sa place ici. */
enum class ETopic : uint8
{
	None = 0,
	Aid = 1,            // chacun donne un peu, les plus pauvres recoivent
	Watch = 2,          // une garde payee par tous
	Complaint = 3,      // une plainte au souverain, avec de vrais faits
	Strangers = 4,      // accueillir, ou fermer la porte
	// Les reparations manquent expres : la simulation ne connait aucun batiment abime, le vote n'aurait aucun effet.
	Count
};

/** SAUVEGARDE. Ce que le souverain repond a une plainte. */
enum class EVerdictOnLord : uint8 { None = 0, Supports = 1, Punishes = 2, Replaces = 3, SendsSoldiers = 4, Count };
/** SAUVEGARDE. Par quelle voie un seigneur est tombe. */
enum class EOverthrow : uint8 { None = 0, Complaint = 1, Strike = 2, Revolt = 3, Murder = 4, Count };

struct FAssemblyRules
{
	int32 StartMinute = 15 * 60, EndMinute = 17 * 60;
	int32 SpeakersMin = 3, SpeakersMax = 5;
	int32 CrisisRestDays = 30;           // jamais deux assemblees de crise le meme mois
	int32 InterestWeight = 5;
	int32 FearOfLord = 120;              // au plus, pour qui n'a aucun courage
	int32 DecisionDays = 365;            // une decision vaut un an, puis on en reparle
	int32 MayorDays = 6 * 365;
	int32 AidPerMille = 20, WatchPerMille = 10;   // de ce qui depasse la bourse ordinaire du foyer
	// ---------- Renverser un seigneur : tres rare ----------
	int32 AngerFrom = -25;               // opinion moyenne du village sur lui
	int32 StrikeLeastPerMille = 350;     // des foyers qui versent un champart
	int32 StrikeDays = 120;
	int32 ComplaintRestDays = 3 * 365;
	int32 OverthrowRestDays = 20 * 365;
	int32 RevoltLeast = 25;              // personnes debout devant sa maison
	int32 PlotPerMille = 4;              // par an, pour le plus en colere du village
	int32 WatchExtra = 2;                // veilleurs de plus, quand le village les paie
	int32 WelcomePerMille = 2500, ClosedPerMille = 200;   // familles qui s'installent, apres le vote
};

/** Un foyer qui vote. Rien d'autre du monde n'est lu : le meme tableau donne toujours le meme vote. */
struct FVoterView
{
	int32 Interest = 0;                  // -100 a 100 : ce que SA maison y gagne
	int32 School = 0;                    // -60 a 60 : ce que dit sa foi
	int32 Courage = 0;                   // -100 a 100
	bool  bAgainstLord = false;          // voter oui deplait au seigneur
	TArray<int32, TInlineAllocator<5>> SpeakerOpinion;   // ce qu'il pense de chaque orateur, dans l'ordre
};
struct FSpeakerView { int32 Talent = 50; int32 Side = 1; };   // 0 a 100 ; +1 pour, -1 contre

/** Avis = Interet x 5 + somme(Opinion x Talent x cote) / 100 + Ecole + PeurDuSeigneur. */
VOXELAISIMULATIONMODULE_API int32 VoterStance(const FAssemblyRules& Rules, const FVoterView& Voter, TConstArrayView<FSpeakerView> Speakers);
/** Vote a main levee. Avant les orateurs, chacun a un avis ; apres, il le revise UNE fois. A egalite, rien ne change : non. */
struct FVoteResult { int32 Yes = 0, No = 0, Changed = 0; TArray<bool> Hands; bool Passed() const { return Yes > No; } };
VOXELAISIMULATIONMODULE_API FVoteResult HoldVote(const FAssemblyRules& Rules, TConstArrayView<FVoterView> Voters, TConstArrayView<FSpeakerView> Speakers);

/** SAUVEGARDE. L'etat de la vie publique du village. */
struct FSimAssembly
{
	FNpcId Mayor;
	int32  MayorDay = 0;
	int32  Day = 0;                      // prochaine assemblee ; 0 : aucune
	int32  LastDay = -100000, LastCrisis = -100000;
	uint8  Topic = 0;                    // ETopic de celle qui vient, choisi quand on l'annonce
	uint8  LastTopic = 0;
	uint8  bPassed = 0, bCrisis = 0;
	uint16 Yes = 0, No = 0;
	int32  WatchUntil = 0, WelcomeUntil = 0, ClosedUntil = 0;
	int64  WatchMoney = 0;               // la caisse du guet : elle compte dans l'argent du village
	int32  ComplaintDay = -100000;       // la derniere plainte partie
	int32  AnswerDay = 0;                // le jour ou la reponse arrive ; 0 : rien en route
	int32  ComplaintWeight = 0;          // ce que la lettre raconte, 0 a 1000
	int32  StrikeUntil = 0;
	TArray<uint32> Strikers;             // maisons, triees
	int32  OverthrowDay = -100000;
	int32  Overthrows[(int32)EOverthrow::Count] = {};
};
struct FAssemblyStats                    // jamais sauvegarde
{
	int32 Held = 0, Passed = 0, Present = 0, Changed = 0, AgainstLord = 0, Complaints = 0, Strikes = 0, Revolts = 0;
	int32 Topics[(int32)ETopic::Count] = {}, Answers[(int32)EVerdictOnLord::Count] = {};
	int64 Aid = 0, WatchPaid = 0;
	FString Vote, Fall;                  // des recits, pour le rapport
	// ---------- Phase 11E : le dernier vote, pour le montrer. Un oubli au chargement est sans effet ----------
	int32 ShownDay = -1;
	TArray<uint32> Hands;                // qui a leve la main, tries
};

VOXELAISIMULATIONMODULE_API void AssemblyVillageDay(FSimWorld& World, const FSimDate& Date);
VOXELAISIMULATIONMODULE_API void AddAssemblyOptions(const FSimWorld& World, const FNpcRecord& Record, FActivityOptions& Options);
VOXELAISIMULATIONMODULE_API void ExecuteAssembly(FSimWorld& World);
/** Ceux qui parlent (ou parleraient si l'on votait maintenant), du plus hardi au moins hardi. Sides : +1 pour, -1 contre. */
VOXELAISIMULATIONMODULE_API void AssemblySpeakers(const FSimWorld& World, TArray<FNpcId>& Out, TArray<int32>* Sides = nullptr);
/** Cette maison garde sa redevance. Lu a la moisson. */
VOXELAISIMULATIONMODULE_API bool IsOnStrike(const FSimWorld& World, FLocationId Home);
VOXELAISIMULATIONMODULE_API int32 WatchersTonight(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API int32 StrangersPerMille(const FSimWorld& World);
/** Le seigneur tombe. Le successeur vient de WhoDecides ; il peut etre pire. */
VOXELAISIMULATIONMODULE_API bool OverthrowLord(FSimWorld& World, EOverthrow How);
VOXELAISIMULATIONMODULE_API const TCHAR* TopicName(ETopic Topic);
VOXELAISIMULATIONMODULE_API FString DescribeAssembly(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API void SerializeAssembly(FArchive& Ar, FSimAssembly& A);
VOXELAISIMULATIONMODULE_API bool ValidateAssembly(const FSimWorld& World, FString& OutError);
