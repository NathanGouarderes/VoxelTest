#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"
#include "Random/SimSeed.h"
#include "Sim/SimDailyLife.h"

struct FSimWorld;

// =====================================================================
//  LE MOTEUR DE DECISION GENERAL (roadmap PNJ, phase 6)
//
//  La meme boucle que pour la terre, appliquee aux activites :
//    percevoir -> generer quelques options -> les noter -> choisir -> agir -> observer.
//
//  - Options et scores : SimUtility.cpp (ScoreActivityOptions). Chaque score garde ses termes (codes + valeurs) :
//    la fiche d'un PNJ les affiche tels quels, sans texte invente.
//  - Habitudes : l'heure a laquelle il commence d'ordinaire a dormir, travailler, se detendre. Refaire a l'heure
//    habituelle donne un bonus : en changer demande une meilleure raison.
//  - Projets : la liste est longue (ils sont tous ecrits ici), mais 3 au plus sont actifs. Les autres dorment :
//    leur condition est relue au reveil de chacun, rien n'est stocke pour eux.
//  - Interruption : tout evenement percu peut faire reconsiderer. La nouvelle activite doit battre la poursuite de
//    l'actuelle d'une marge (sinon il hesiterait sans fin). Un danger ignore la marge. Le travail deja fait est garde.
//  - Temps libre : repos, taverne, visite a la famille ou avance de travail, selon le caractere.
//
//  Memoire : FSimMind fait 52 octets par habitant du village simule. A 100 millions d'habitants, 5,2 Go : la population
//  lointaine (phase 14) n'en gardera que les projets actifs, au niveau du foyer.
// =====================================================================

// Les options d'activite, pour la fiche et les statistiques. Valeurs NON sauvegardees : on peut les reordonner.
enum class EActivityOption : uint8
{
	Craft, Field, Help, Cook, Carry, Sleep, Eat, Relax, Idle, Visit, Flee,
	Mourn, Binge, Quarrel, RunAway, Collapse,   // phase 7
	Play, Care,                                 // phase 8
	Steal,                                      // phase 9 : seulement avec un motif (SimTheft.h)
	Trade,                                      // phase 10B : aller au marche
	HireWait, Serve,                            // phase 10B : chercher une journee, servir
	School,                                     // phase 10C
	Ceremony,                                   // phase 11A
	Assembly,                                   // phase 11C
	Feast,                                      // phase 11D
	Rescue,                                     // phase 12A : creuser dans les gravats
	Count
};

// Les termes d'un score. Un score = produit de termes (0..1000) puis poids (1000 = neutre).
enum class EScoreTerm : uint8
{
	None,
	Able,        // repose, nourri, y voit clair
	Zeal,        // discipline et ambition
	Interest,    // passion pour ce genre d'activite
	Urgency,     // travail en retard, course pressante
	Food,        // quelque chose a manger a la maison
	Hunger, Fatigue, Night, Stress, Evening,
	FreePlace,   // une place libre (taverne)
	Inertia,     // il le faisait deja
	Habit,       // c'est son heure habituelle
	Project,     // un projet actif le pousse
	Sociability, // il aime voir du monde
	Kin,         // la famille qu'il n'a pas vue depuis longtemps
	Danger,      // il fuit
	Emotion,     // phase 7 : ses emotions du moment (SimEmotion.h)
	Phobia,      // phase 7 : le lieu lui fait peur
	Breakdown,   // phase 7 : en rupture, ou au lendemain d'une beuverie
	Grief,       // phase 7 : le chagrin d'une mort (cimetiere)
	Bond,        // phase 8 : des proches a la taverne, un ami dont on aide le champ
	Avoid,       // phase 9 : quelqu'un qu'il evite y est
	Moral,       // phase 9 : ce que sa morale et sa peur laissent passer
	Rest,        // phase 10B : un jour de repos, on vous regarde
	Faith,       // phase 11A : ce que son ecole aime ou interdit
	Count
};

// Les projets personnels. Valeurs SAUVEGARDEES : ajouter a la fin, juste avant Count.
enum class EProjectType : uint8
{
	None = 0,
	ReserveGrain = 1,    // le grenier ne tiendra pas jusqu'a la moisson : avancer le champ, aider, porter
	SaveMoney = 2,       // la bourse est vide : travailler davantage, boire moins
	VisitFamily = 3,     // un parent ou un enfant d'une autre maison n'a pas ete vu depuis longtemps
	Rest = 4,            // fatigue accumulee : dormir plus, travailler moins
	VisitGrave = 5,      // phase 7 : un chagrin ne d'une mort, un jour sur trois : aller sur la tombe
	Courtship = 6,       // phase 8 : aller voir la personne qu'il frequente, un jour sur trois
	Count
};

// Pourquoi on reconsidere. Le danger ignore la marge.
enum class EReconsiderReason : uint8 { News, Danger, Count };

// Reglages. Configuration : non sauvegardee.
struct FMindRules
{
	// --- Habitudes ---
	int32 HabitWindowMinutes = 60;          // a moins d'une heure de l'heure habituelle : bonus
	int32 HabitBonusMax = 150;              // pour mille, a force d'habitude maximale (255)
	int32 HabitLearnShift = 3;              // l'heure habituelle bouge de 1/8 de l'ecart a chaque fois
	int32 HabitGainPerUse = 8;              // la force monte a chaque fois a l'heure, baisse sinon
	int32 HabitLossOffHour = 24;

	// --- Interruptions ---
	int32 SwitchMargin = 300;               // pour mille : la nouvelle activite doit faire 30 % de mieux
	int32 NewsMinDwellMinutes = 60;         // une nouvelle ne fait rien changer dans la premiere heure d'une activite
	int32 FleeMinutes = 90;                 // le temps de se mettre a l'abri et de reprendre son souffle
	int32 FleeStress = 400;                 // la peur : stress ajoute d'un coup
	int32 PausedWorkKeepDays = 3;           // un travail laisse en plan est abandonne au bout de 3 jours
	int32 DangerMinRadiusCm = 100;          // un trou de pelle ne fait fuir personne ; un trou d'un metre, si
	int32 DangerHeardBaseMeters = 150;      // une explosion s'entend a 150 m...
	int32 DangerHeardPerMeter = 40;         // ...plus 40 m par metre de rayon du trou

	// --- Projets ---
	int32 ReserveGrainDays = 45;            // moins de 45 jours de grain libre : projet « reserve »
	int32 SaveMoneyBelowDeniers = 40;       // bourse du foyer sous ce seuil : projet « epargne »
	int32 VisitEveryDays = 21;              // sans visite depuis 3 semaines : la famille manque (sociabilite +- 50 %)
	int32 RestFatigue = 750;                // fatigue au reveil au-dessus de ce seuil : projet « repos »
	int32 ProjectBoost = 400;               // pour mille : poids ajoute a l'option qu'un projet pousse, a pleine force
	int32 VisitMinutes = 120;
	int32 VisitStressRelief = 250;          // une soiree en famille detend presque autant qu'une biere

	// --- Temps libre ---
	int32 VisitBaseScore = 450;             // une visite vaut a peu pres une soiree a la taverne
};

// Un projet actif. 12 octets.
struct FSimProject
{
	EProjectType Type = EProjectType::None;
	uint8        Strength = 0;              // 0..255 : combien il pousse
	uint16       Pad = 0;
	int32        SinceDay = 0;              // jour d'activation : pour la fiche, et pour savoir depuis quand il dure
	FLocationId  Target;                    // VisitFamily : la maison a visiter. Invalide sinon.
};

// L'esprit d'un habitant : ses habitudes et ses projets actifs. 52 octets. Parallele a World.Population.
namespace MindHabit { enum : int32 { Sleep = 0, Work = 1, Relax = 2, Count = 3 }; }
struct FSimMind
{
	uint8 HabitSlot[MindHabit::Count] = { 255, 255, 255 };   // heure habituelle, en dizaines de minutes (0..143) ; 255 = aucune
	uint8 HabitStrength[MindHabit::Count] = {};
	uint8 HabitDay[MindHabit::Count] = {};                   // jour (modulo 256) du dernier debut : seul le premier du jour compte
	FSimProject Projects[3];
	int32 LastVisitDay = 0;                 // derniere visite a la famille (jour de jeu)
};
static_assert(sizeof(FSimMind) <= 52, "FSimMind : chaque octet compte cent millions de fois");

// Un travail d'atelier laisse en plan : ses entrees ont deja ete prises, il reprendra la ou il s'etait arrete.
struct FSimPausedWork
{
	FNpcId      Npc;
	FLocationId Location;
	FName       Recipe;                     // par son NOM, comme une activite
	int32       MinutesLeft = 0;
	int32       Day = 0;                    // jour de l'interruption
};

// Une option notee, avec ses termes. Le tableau sert au choix ET a la fiche.
struct FActivityTermValue
{
	EScoreTerm Term = EScoreTerm::None;
	int16      Value = 0;                   // 0..1000 pour un facteur, 1000 = neutre pour un poids
};
struct FActivityOption
{
	FSimActivityChoice Choice;
	EActivityOption    Option = EActivityOption::Idle;
	int32              Score = 0;
	static constexpr int32 MaxTerms = 13;      // phase 7 : 5 ne suffisaient plus (champ : 5 + emotion, phobie, inertie, habitude = 9) ; un terme perdu fausserait la fiche
	FActivityTermValue Terms[MaxTerms];
	int32              NumTerms = 0;

	void AddTerm(EScoreTerm Term, int32 Value)
	{
		if (!ensureMsgf(NumTerms < MaxTerms, TEXT("Option %d : plus de %d termes, le terme %d n'apparaitra pas dans la fiche"), (int32)Option, MaxTerms, (int32)Term)) { return; }
		Terms[NumTerms].Term = Term; Terms[NumTerms].Value = (int16)FMath::Clamp(Value, -32000, 32000); ++NumTerms;
	}
};
// 16 sur la pile : l'enum compte 16 options, un choix ne fait aucune allocation.
using FActivityOptions = TArray<FActivityOption, TInlineAllocator<16>>;

// ---------- Les options (SimUtility.cpp) ----------
/** Toutes les options d'activite de ce PNJ maintenant, avec leur score et leurs termes. Ne change rien au monde. */
VOXELAISIMULATIONMODULE_API void ScoreActivityOptions(const FSimWorld& World, const FNpcRecord& Record, FActivityOptions& Out);
/** L'option qui correspond a ce qu'il fait maintenant, INDEX_NONE s'il n'y en a pas (son activite n'est plus possible). */
VOXELAISIMULATIONMODULE_API int32 FindCurrentOption(const FNpcRecord& Record, const FActivityOptions& Options);

// ---------- L'esprit ----------
VOXELAISIMULATIONMODULE_API const FSimMind* FindMind(const FSimWorld& World, FNpcId Id);
VOXELAISIMULATIONMODULE_API FSimMind&       MindOf(FSimWorld& World, FNpcId Id);   // agrandit le tableau au besoin (naissances)
/** Le projet actif de ce type, nul s'il dort. */
VOXELAISIMULATIONMODULE_API const FSimProject* FindProject(const FSimMind& Mind, EProjectType Type);
/** Une activite commence : l'habitude de son heure se renforce (ou s'use si ce n'est pas son heure). */
VOXELAISIMULATIONMODULE_API void NoteActivityStart(FSimWorld& World, FNpcId Id, ENpcActivity Type);
/** Bonus d'habitude pour commencer cette activite maintenant, en pour mille (0 = aucun). */
VOXELAISIMULATIONMODULE_API int32 HabitBonus(const FSimWorld& World, const FSimMind* Mind, ENpcActivity Type, FSimTime Now);
/** Au reveil : relit la condition de chaque projet, active les plus forts (3 au plus), endort les autres. */
VOXELAISIMULATIONMODULE_API void RefreshProjects(FSimWorld& World, FNpcId Id);

// ---------- Interruptions ----------
/** Reconsidere son activite. Vrai s'il en change. News : il faut battre la poursuite de la marge. Danger : il fuit. */
VOXELAISIMULATIONMODULE_API bool ReconsiderActivity(FSimWorld& World, FNpcId Id, EReconsiderReason Reason, FSimRandom& Rng);
/** Un danger au point CenterMeters (rayon RadiusMeters), entendu jusqu'a HeardMeters : chacun de ceux qui l'entendent
 *  et sont dans la zone menacee (rayon x 3) fuit tout de suite. Renvoie le nombre de fuyards. */
VOXELAISIMULATIONMODULE_API int32 PerceiveDanger(FSimWorld& World, FIntPoint CenterMeters, int32 RadiusMeters, int32 HeardMeters);
/** Ou il est a cet instant, en metres : son lieu s'il est arrive, sinon un point sur le trajet. */
VOXELAISIMULATIONMODULE_API FIntPoint NpcPositionMeters(const FSimWorld& World, const FNpcRecord& Record, FSimTime Now);

// ---------- Travail laisse en plan ----------
VOXELAISIMULATIONMODULE_API const FSimPausedWork* FindPausedWork(const FSimWorld& World, FNpcId Id);
VOXELAISIMULATIONMODULE_API void AddPausedWork(FSimWorld& World, const FSimPausedWork& Work);
VOXELAISIMULATIONMODULE_API void RemovePausedWork(FSimWorld& World, FNpcId Id);
/** Menage quotidien : les travaux laisses en plan trop longtemps sont abandonnes. */
VOXELAISIMULATIONMODULE_API void ExpirePausedWork(FSimWorld& World);

// ---------- Debug ----------
VOXELAISIMULATIONMODULE_API const TCHAR* ActivityOptionName(EActivityOption Option);
VOXELAISIMULATIONMODULE_API const TCHAR* ScoreTermName(EScoreTerm Term);
VOXELAISIMULATIONMODULE_API const TCHAR* ProjectName(EProjectType Type);
/** « Champ 812 = capable 640 x zele 1100 x urgence 900 ... », une ligne par option, de la meilleure a la pire. */
VOXELAISIMULATIONMODULE_API FString FormatActivityOptions(const FActivityOptions& Options, int32 Chosen);
/** Habitudes et projets actifs, sur une ligne. */
VOXELAISIMULATIONMODULE_API FString FormatMind(const FSimWorld& World, FNpcId Id);

// ---------- Sauvegarde ----------
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimProject& Project);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimMind& Mind);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimPausedWork& Work);
