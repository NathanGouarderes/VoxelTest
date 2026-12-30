#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"
#include "Random/SimSeed.h"
#include "Catalog/SimCatalog.h"

struct FSimWorld;
struct FSimEvent;
struct FSimLocation;

// =====================================================================
//  VIE QUOTIDIENNE (tuto Phase 0.5) : l'ordre du tick, quand un PNJ finit son activite.
//
//   1) sortir de la file les PNJ dont l'activite se termine (AdvanceSimTo, ordre minute puis Seq) ;
//   2) appliquer les effets de l'activite terminee : sorties ajoutees, outils uses, besoins modifies ;
//   3) choisir l'activite suivante : regle bete (phase 0) ou utilite (phase B) ;
//   4) reserver le lieu, consommer les entrees, calculer la fin, remettre le PNJ dans la file ;
//   5) ecrire les evenements dans le journal.
//
//  Le TEMPS est en secondes (FSimTime) : une "minute de jeu" = 60.
// =====================================================================

// Regles de la vie quotidienne. Configuration : non sauvegardee.
struct FDailyLifeRules
{
	// --- Deplacements ---
	int32 WalkSpeedMmPerSecond  = 1400;  // 1,4 m/s, en entier
	int32 MinActivityMinutes    = 15;    // une activite dure au moins ca apres l'arrivee

	// --- Durees (minutes) ---
	int32 SleepMinutes = 8 * 60;
	int32 EatMinutes   = 30;
	int32 RelaxMinutes = 2 * 60;
	int32 IdleMinutes  = 60;             // "attendre une heure" de la regle bete

	// --- Seuils de la regle bete (besoins en pour mille : 0 = satisfait, 1000 = critique) ---
	int32 HungryThreshold    = 600;      // presque une portion entiere : manger plus tot gaspillerait du pain
	int32 TiredThreshold     = 600;
	int32 ExhaustedThreshold = 900;      // au-dela, meme la regle bete ne travaille plus

	// --- Variation des besoins PAR HEURE selon l'activite : [Hunger, Thirst, Fatigue, Stress] ---
	int32 RatesSleep[(int32)ENeed::Count] = {  20,  10, -125, -20 };
	int32 RatesWork [(int32)ENeed::Count] = {  50,  40,   45,  15 };   // 8 h de travail : +360 de fatigue
	int32 RatesEat  [(int32)ENeed::Count] = {   0,   0,   10, -10 };
	int32 RatesRelax[(int32)ENeed::Count] = {  40,  20,   10, -80 };
	int32 RatesIdle [(int32)ENeed::Count] = {  40,  30,   20,  -5 };

	// --- Effets ponctuels en fin d'activite ---
	// Ce qu'une portion (un demi-kilo) calme. Une journee donne environ 860 de faim : 1,4 portion, donc 680 g de grain.
	int32 HungerPerPortion  = 630;
	int32 StressAfterBeer   = 300;       // une biere a la taverne : stress baisse de tant en plus

	// --- Choix de l'activite ---
	bool  bUseUtility = false;           // false = regle bete (phase 0) ; true = utilite (phase B, SimUtility.h)
	int32 InertiaBonus   = 100;          // utilite : +10 % pour refaire la meme activite (QB.3)
	int32 TopFraction    = 800;          // utilite : candidats retenus = score >= 80 % du meilleur
	int32 MaxCandidates  = 3;            // utilite : tirage pondere parmi au plus 3 actions
	int32 IdleScore      = 120;          // utilite : "ne rien faire", le plancher
};

// Une ligne du journal d'actions. Des DONNEES, pas des phrases (tuto 0.6, etape 1).
// Transitoire : le banc d'essai le vide sur disque ; jamais sauvegarde.
enum class ESimLogKind : uint8 { Start = 0, End = 1, Count };
struct FSimActionLogEntry
{
	FSimTime     Time = 0;
	ESimLogKind  Kind = ESimLogKind::Start;
	ENpcActivity Activity = ENpcActivity::None;
	FNpcId       Npc;
	FLocationId  Location;
	FRecipeIndex Recipe;
	int32        Detail = 0;      // ex. : 1 = il a vraiment mange (pain consomme), 0 = rien a manger
};

// Compteurs d'une marchandise pour l'invariant de conservation. ETAT sauvegarde (par nom).
// stock total = Initial + Produced - Consumed - Destroyed, a tout instant.
struct FSimGoodLedger
{
	FName Good;
	int64 Initial = 0;
	int64 Produced = 0;
	int64 Consumed = 0;
	int64 Destroyed = 0;          // outils uses jusqu'a la casse
};

// Ce que le PNJ va faire. Produit par la regle bete ou par l'utilite (SimUtility.h).
struct FSimActivityChoice
{
	ENpcActivity Type = ENpcActivity::Idle;
	FLocationId  Location;                 // ou
	FRecipeIndex Recipe;                   // Work : quelle recette
	int32        DurationMinutes = 60;     // sur place, trajet NON compris
	FLocationId  Via;                      // Carry : ou l'on passe d'abord
	bool         bResume = false;          // Work : reprise d'un travail laisse en plan, ses entrees sont deja prises
};

// ---------- Temps ----------
VOXELAISIMULATIONMODULE_API FSimTime TimeOfDay(FSimTime Time);                       // 0 .. Day-1
VOXELAISIMULATIONMODULE_API FSimTime NextTimeOfDay(FSimTime Now, FSimTime TimeOfDaySeconds); // STRICTEMENT apres Now
VOXELAISIMULATIONMODULE_API bool     IsInDailyWindow(FSimTime TimeOfDaySeconds, FSimTime WindowStart, FSimTime WindowEnd);

// ---------- Qui est concerne ----------
inline bool IsSimulatedNpc(const FNpcRecord& Record) { return Record.State.bAlive && Record.State.bPresent && Record.Identity.Kind == ENpcKind::Npc; }   // vivant, PNJ, et pas parti au loin
VOXELAISIMULATIONMODULE_API bool IsInWorld(const FNpcRecord& Record);        // vivant ET (PNJ ou joueur connecte)

// ---------- Deplacements ----------
VOXELAISIMULATIONMODULE_API FSimTime TravelTime(const FSimWorld& World, FLocationId From, FLocationId To);

// ---------- Activites ----------
/** Allume la vie quotidienne : chaque PNJ vivant recoit une premiere activite. Sans effet si deja allumee. */
VOXELAISIMULATIONMODULE_API void EnableDailyLife(FSimWorld& World);
/** Choisit l'activite suivante d'un PNJ, remplit State.Activity, programme sa fin. */
VOXELAISIMULATIONMODULE_API void StartNextActivity(FSimWorld& World, FNpcId Id, FSimRandom& Rng);
/** Executeur de l'evenement ActivityEnd (appele par AdvanceSimTo). Ignore un evenement perime. */
VOXELAISIMULATIONMODULE_API void ExecuteActivityEnd(FSimWorld& World, const FSimEvent& Event, FSimRandom& Rng);
/** Phase 6 : demarre l'activite choisie par quelqu'un d'autre que la boucle (une interruption, une fuite). */
VOXELAISIMULATIONMODULE_API void BeginChosenActivity(FSimWorld& World, FNpcId Id, const FSimActivityChoice& Choice);
/** Phase 6 : arrete l'activite en cours sans attendre sa fin. Le travail fait est garde : la part faite d'un champ est
 *  comptee, un travail d'atelier est mis en plan (SimMind.h). Son evenement de fin sera ignore. */
VOXELAISIMULATIONMODULE_API void InterruptActivity(FSimWorld& World, FNpcId Id);
/** Un PNJ quitte la vie quotidienne (mort) : libere sa place, efface son activite. */
VOXELAISIMULATIONMODULE_API void LeaveDailyLife(FSimWorld& World, FNpcId Id);

// ---------- Economie (catalogue) ----------
/** Remplit les stocks et les bourses de depart, et initialise les compteurs. Une seule fois. Tout depend de la DATE :
 *  un village qui commence en janvier a du grain jusqu'en aout. */
VOXELAISIMULATIONMODULE_API void SeedInitialStocks(FSimWorld& World);
/** Quantite d'une marchandise dans un lieu. */
VOXELAISIMULATIONMODULE_API int32 StockQuantity(const FSimWorld& World, FLocationId Location, FGoodIndex Good);
/** Vrai si le lieu a les entrees ET les outils de la recette, et l'equipement qu'elle exige. */
VOXELAISIMULATIONMODULE_API bool CanRunRecipe(const FSimWorld& World, FLocationId Location, FRecipeIndex Recipe);
/** Places d'un lieu, 0 = illimite. Il n'y a qu'un lieu par metier : il vaut pour tous les ateliers de la ville, donc il grandit avec elle. */
VOXELAISIMULATIONMODULE_API int32 PlaceCapacity(const FSimWorld& World, const FSimLocation& Location);
/** Capacite restante d'un lieu (INT32_MAX si illimite). */
VOXELAISIMULATIONMODULE_API int32 FreePlaces(const FSimWorld& World, FLocationId Location);
/** Ce que cette personne peut faire de son metier maintenant : la recette la plus rentable de l'atelier, ou pour un paysan
 *  le travail du champ le plus pressant. Invalide sinon. */
VOXELAISIMULATIONMODULE_API FRecipeIndex FindRunnableRecipe(const FSimWorld& World, const FNpcRecord& Record, FLocationId& OutWorkplace);
/** La regle bete de la phase 0 : travaille si possible, sinon mange s'il a faim, dort s'il est fatigue, attend une heure. */
VOXELAISIMULATIONMODULE_API FSimActivityChoice ChooseActivityDumb(const FSimWorld& World, const FNpcRecord& Record);

/** Recalcule tout le DERIVE de l'economie et de la vie quotidienne : indices du catalogue (lieux, stocks,
 *  metiers, recettes en cours), occupation des lieux. Appele a la creation et apres chaque chargement. */
VOXELAISIMULATIONMODULE_API void RebuildDailyLifeDerived(FSimWorld& World);

// ---------- Verification (tuto 0.7, etape 3) ----------
/** Faux au premier manquement, avec un message qui le decrit. */
VOXELAISIMULATIONMODULE_API bool CheckSimInvariants(const FSimWorld& World, FString& OutError);

// ---------- Empreinte et resume (tuto 0.6) ----------
/** Hachage de l'etat COMPLET serialise (meme format que la sauvegarde). Deux etats egaux = meme empreinte. */
VOXELAISIMULATIONMODULE_API uint64  ComputeSimWorldFingerprint(FSimWorld& World);
/** En-tete et ligne du resume quotidien en CSV (separateur ';' pour un tableur francais). */
VOXELAISIMULATIONMODULE_API FString DailySummaryCsvHeader(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API FString DailySummaryCsvRow(const FSimWorld& World, int64 Day);
/** Remet a zero les compteurs d'actions du jour (statistiques transitoires). */
VOXELAISIMULATIONMODULE_API void    ResetDailyStats(FSimWorld& World);

// ---------- Debug ----------
VOXELAISIMULATIONMODULE_API const TCHAR* ActivityName(ENpcActivity Activity);
VOXELAISIMULATIONMODULE_API FString      FormatActivity(const FSimWorld& World, FNpcId Id);

VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimGoodLedger& Ledger);
