#pragma once

#include "CoreMinimal.h"
#include "Tasks/Task.h"
#include "Npc/NpcRecord.h"
#include "Sim/SimCountry.h"
#include "Sim/SimNames.h"

struct FSimWorld;
struct FSimDate;
struct FSimJobDef;

// =====================================================================
//  Le pays (phase 11B) : un souverain, des lois qui voyagent, des voisins.
//  Deux verites a la fois, et c'est voulu : States[i].Def est la loi DECIDEE a la capitale,
//  Here est la loi SUIVIE au village. Entre les deux, un messager a cheval.
// =====================================================================

// Valeurs SAUVEGARDEES : on ajoute a la fin.
enum class ELaw : uint8
{
	Tax = 0,             // l'impot sur la terre et les betes
	School = 1,          // le savoir ; au-dela de SchoolForAllFrom, l'ecole est obligatoire
	Tolerance = 2,
	Guilds = 3,          // lu en 11C
	Bondage = 4,         // lu en 11C
	Asylum = 5,          // jours d'asile au lieu sacre
	Tolls = 6,
	Weapons = 7,         // 50 : comme avant ; plus bas, moins de couteaux sur soi
	Persecution = 8,     // un degre de plus, ou de moins, contre une religion
	Count
};
enum class ELawReason : uint8 { Debt = 0, Revolt = 1, Faith = 2, Advisor = 3, Promise = 4, Neighbour = 5, Command = 6, Count };

// Les degres d'une persecution. Chacun contient les precedents. Une loi n'en ajoute qu'un.
namespace Persecute
{
	constexpr int32 None = 0, ExtraTax = 1, ClosedTrades = 2, Convert = 3, Exile = 4, Heresy = 5;
}

struct FSimLaw                           // 36 octets
{
	uint32 Id = 0;
	uint8  Country = 0;                  // rang dans FSimRealm::States ; sauve par nom
	uint8  Subject = 0;                  // ELaw
	uint8  Reason = 0;                   // ELawReason
	uint8  Target = 0;                   // Persecution : la religion visee (EPowerSource)
	int32  From = 0, To = 0;
	int32  Day = 0;                      // decidee
	int32  ArrivesDay = 0;               // au village. 0 : elle ne le concerne pas
	int32  KnownDay = -1;                // suivie au village depuis ce jour
	uint8  Hidden = 0;                   // 1 : le seigneur l'a gardee pour lui ; 2 : il refuse de l'appliquer
	uint8  Pad[3] = {};
	int32  Score = 0;                    // la note qui l'a fait choisir
};

// Ce qui part du village vers la capitale. Lu quand il arrive, jamais avant.
enum class EMail : uint8 { Tax = 0, Riot = 1, Hunger = 2, Disobeyed = 3, Complaint = 4, Count };
struct FSimMail
{
	int32  ArriveDay = 0;
	uint32 Seq = 0;                      // departage deux lettres du meme jour
	int64  Money = 0;                    // il est sur la route : compte dans RealmMoney
	int32  Value = 0;
	int32  SentDay = 0;
	uint8  Kind = 0;
	uint8  Pad[7] = {};
};

struct FSimCountryState
{
	FCountryDef Def;                     // les curseurs decides ; le reste vient du fichier
	FName  School;                       // l'ecole officielle
	int32  Capital = 0;                  // Id de la ville ; 0 : aucune connue
	int32  Bond = 0, Guilds = 50, Weapons = 50, Asylum = 8;
	int32  Hunted = 0;                   // degre de persecution
	uint8  Target = 0;                   // religion visee
	uint8  Pad[3] = {};
	FNpcId Ruler;                        // dans le monde de la cour
	int32  RulerSince = 0;
	int32  NextVote = 0;
	int32  Reigns = 0;
	int32  LastLawDay = -100000;
	int32  HeardRiot = -100000, HeardHunger = -100000;   // le jour ou la nouvelle est ARRIVEE
	int32  Incident = 0;                 // persecutions et peages subis par les voisins, depuis un an
	TArray<int16> Relation;              // vers chaque pays, -100 a 100. PARALLELE a States
};

/** Une cour : un petit monde complet, calcule sur un autre fil entre deux nuits. */
struct FSimCourt
{
	TUniquePtr<FSimWorld> World;
	UE::Tasks::FTask Task;               // tout le monde doit appeler Wait() avant de lire World
	void Wait();
	FSimCourt();
	~FSimCourt();
	FSimCourt(const FSimCourt&) = delete;
	FSimCourt& operator=(const FSimCourt&) = delete;
};

/** Ce qui vaut au village aujourd'hui, en plus de sa fiche. */
struct FSimHere
{
	FCountryDef Def;
	int32 Bond = 0, Guilds = 50, Weapons = 50, Asylum = 8;
	int32 Hunted = 0;
	uint8 Target = 0;
	uint8 Pad[3] = {};
};

struct FSimRealm
{
	bool   bSeeded = false;
	uint32 LastLaw = 0, LastMail = 0;
	int32  Mine = INDEX_NONE;            // le pays du village dans States. Derive
	int64  TaxYear = 0;                  // leve par le seigneur depuis janvier : la couronne en prend sa part
	TArray<FSimCountryState> States;     // dans l'ordre du fichier
	TArray<FSimLaw>  Laws;               // les plus recentes a la fin ; borne
	TArray<FSimMail> Mail;               // triees : jour, puis numero
	FSimHere Here;
	TArray<TSharedPtr<FSimCourt>> Courts;   // PARALLELE a States ; nul : pays trop loin pour etre simule
};

struct FRealmRules
{
	bool  bEnabled = true;               // coupe : exactement la phase 11A
	bool  bCourts = true;                // coupe : des lois, mais des souverains sans cour (essais)
	bool  bPersecution = true;
	int32 Threads = 4;                   // les cours, reparties sur tant de fils. 0 : sur le fil du village
	// ---------- Lois ----------
	int32 KmPerDay = 50;
	int32 Step = 5;                      // un curseur ne bouge pas plus par loi
	int32 LawEveryDays = 365;
	int32 LawFrom = 560;                 // la note qu'il faut
	int32 LawDraw = 160;                 // le hasard, en plus
	int32 BackDays = 10 * 365, BackCost = 220;   // defaire une loi recente coute : un pays ne change pas d'avis tous les ans
	int32 HabitPerPoint = 9;             // s'eloigner de la coutume du pays coute, par point
	int32 KeepLaws = 200;
	int32 SchoolForAllFrom = 50;
	// ---------- Seigneur qui desobeit ----------
	int32 HidePerMille = 400, IgnorePerMille = 500;
	int32 FoundOutPerMille = 60;         // par mois
	int32 FineDays = 120;                // journees de travail
	// ---------- Argent ----------
	int32 CrownPerMille = 100;           // de ce que le seigneur a leve
	int32 LevyPerPoint = 6;              // par mois et par point d'impot du pays : tant pour mille du tresor ordinaire, partage entre ses villes
	int32 PoorPerMille = 600;            // du tresor ordinaire (StartHallPerMouth par personne) : en dessous, il faut de l'argent
	int32 RichPerMille = 1500;           // au-dela, la cour depense en ville
	int32 FloorPerMille = 200;           // la, les villes avancent ce qui manque : on ne laisse pas une cour mourir de faim
	int32 HomeRich = 2;                  // une maison de la cour qui a tant de fois sa bourse ordinaire s'habille en ville
	// ---------- Cour ----------
	int32 CourtHomes = 9;
	int32 CourtMin = 30, CourtMax = 60;
	int32 GrainDays = 60;
	int32 VoteDays = 6 * 365;
	int32 DuelAmbition = 25;
	// ---------- Persecution ----------
	int32 HuntBelow = 35;                // de tolerance
	int32 HuntTax = 20;                  // pour mille du superflu, chaque mois
	int32 DenounceFrom = 120;            // il lui en veut, il croit fort, ou il a peu d'honneur
	int32 SeenPerMille = 300;            // un voisin l'a vu prier
};

struct FRealmStats
{
	int32 Laws[(int32)ELaw::Count] = {}, LawsHere = 0, Hidden = 0, Ignored = 0, FoundOut = 0;
	int32 Reigns = 0, Duels = 0, Votes = 0;
	int64 Crown = 0, Levy = 0, Spent = 0;
	int32 LostJobs = 0, Hid = 0, Denounced = 0, HelpedFlee = 0, Profited = 0;    // les quatre facons de se conduire
	int32 Converted = 0, Stood = 0, Exiled = 0, Heresy = 0, HeresyWrong = 0;
	int64 HuntTax = 0;
	int32 KiHunts = 0;                   // doit rester a zero
	FString Reign, Law, Hunt;            // des vies, pour le rapport
};

// ---------- Lire ----------
VOXELAISIMULATIONMODULE_API bool RealmRuled(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API bool RealmOn(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API int32 FindCountryState(const FSimWorld& World, FName Id);
/** Le peage que ce village paie en entrant dans ce pays, pour mille : la fiche, et ce que valent les relations. */
VOXELAISIMULATIONMODULE_API int32 TollInto(const FSimWorld& World, FName Country);
/** Ce qu'on donne d'une marchandise venue de chez nous, pour mille : jamais plus de 1000. */
VOXELAISIMULATIONMODULE_API int32 WelcomePerMille(const FSimWorld& World, FName Country);
VOXELAISIMULATIONMODULE_API int32 AsylumDays(const FSimWorld& World);
/** Jours de cheval entre ce village et une ville. Au moins un. */
VOXELAISIMULATIONMODULE_API int32 MessengerDays(const FSimWorld& World, int32 TownId);
/** Celui qui tient un role ICI, au village : le seigneur, le pretre, le plus ancien... Invalide : personne. */
VOXELAISIMULATIONMODULE_API FNpcId RoleHolder(const FSimWorld& World, ERole Role);
VOXELAISIMULATIONMODULE_API int64 RealmMoney(const FSimWorld& World);       // l'argent des lettres
/** L'argent de TOUS les mondes, sans ce qui a ete frappe ni perdu : ce nombre-la ne bouge jamais. */
VOXELAISIMULATIONMODULE_API int64 MoneyOfAllWorlds(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API const TCHAR* LawName(ELaw Law);
VOXELAISIMULATIONMODULE_API const TCHAR* LawReasonName(ELawReason Reason);
VOXELAISIMULATIONMODULE_API FString LawText(const FSimWorld& World, const FSimLaw& Law);

// ---------- Vivre ----------
VOXELAISIMULATIONMODULE_API void SeedRealm(FSimWorld& World);
VOXELAISIMULATIONMODULE_API void RealmVillageDay(FSimWorld& World, const FSimDate& Date);
/** Decide une loi, tout de suite. Rend son numero, 0 si elle ne changerait rien ou si elle est interdite. */
VOXELAISIMULATIONMODULE_API uint32 DecideLaw(FSimWorld& World, int32 Country, ELaw Subject, int32 To, ELawReason Reason, int32 Score = 0, uint8 Target = 0);
VOXELAISIMULATIONMODULE_API void ExecuteLawArrives(FSimWorld& World);
VOXELAISIMULATIONMODULE_API void RealmTaxed(FSimWorld& World, int64 Paid);
VOXELAISIMULATIONMODULE_API void RealmReport(FSimWorld& World, EMail Kind, int32 Value, int64 Money = 0);

// ---------- La cour (SimCourt.cpp) ----------
VOXELAISIMULATIONMODULE_API TArray<FSimJobDef> MakeCourtJobs();
/** Les memes regles que le village, sans marche ni seigneur : une cour achete en ville. A poser AVANT de creer ou de charger. */
/** Tout ce qu'une cour ne sauve pas : ses regles, ses metiers, sa place dans le monde. A la creation ET au chargement. */
VOXELAISIMULATIONMODULE_API void CourtRules(const FSimWorld& Village, int32 Country, FSimWorld& Court);
VOXELAISIMULATIONMODULE_API void CreateCourt(FSimWorld& World, int32 Country);
VOXELAISIMULATIONMODULE_API void WaitCourts(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API void LaunchCourts(FSimWorld& World);
/** Le tresor de la cour, pour mille d'un tresor ordinaire. */
VOXELAISIMULATIONMODULE_API int32 TreasuryPerMille(const FSimWorld& Court);
VOXELAISIMULATIONMODULE_API void CourtDay(FSimWorld& World, int32 Country, const FSimDate& Date);
VOXELAISIMULATIONMODULE_API const FSimWorld* CourtOf(const FSimWorld& World, int32 Country);   // attend son calcul
/** Qui regne apres lui. Le role vient de WhoDecides : aucune comparaison de regime. */
VOXELAISIMULATIONMODULE_API FNpcId ChooseRuler(const FSimWorld& Court, ERole By, FNpcId Previous);

// ---------- Persecuter (SimPersecution.cpp) ----------
/** Vrai s'il est de la religion visee, et que ce n'est pas un enfant. Qu'il le cache ou non. */
VOXELAISIMULATIONMODULE_API bool IsHunted(const FSimWorld& World, const FNpcRecord& Record);
/** Ce metier lui est ferme par la loi du jour. */
VOXELAISIMULATIONMODULE_API bool IsTradeClosedTo(const FSimWorld& World, const FNpcRecord& Record, const FSimJobDef& Job);
VOXELAISIMULATIONMODULE_API void PersecutionMonth(FSimWorld& World);
VOXELAISIMULATIONMODULE_API void PersecutionLaw(FSimWorld& World, int32 From, int32 To);
VOXELAISIMULATIONMODULE_API bool Denounce(FSimWorld& World, FNpcId By, FNpcId Whom);

// ---------- Sauver, verifier, montrer ----------
VOXELAISIMULATIONMODULE_API void SerializeRealmBlock(FArchive& Ar, FSimWorld& World);
VOXELAISIMULATIONMODULE_API bool ValidateRealm(const FSimWorld& World, FString& OutError);
VOXELAISIMULATIONMODULE_API FString DescribeRealm(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API FString DescribeCountry(const FSimWorld& World, FName Id);
VOXELAISIMULATIONMODULE_API FString DescribeCourt(const FSimWorld& World, FName Id);
