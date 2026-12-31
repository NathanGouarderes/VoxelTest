#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"
#include "Sim/SimPlaces.h"
#include "Sim/SimMind.h"
#include "Sim/SimNames.h"

struct FSimWorld;
struct FSimFact;
struct FSimDate;
struct FSimEvent;

// =====================================================================
//  Croire (phase 11A). Les ecoles viennent de Content/SimCatalog/Religions.json : en ajouter une ne demande aucun code.
//  Une ecole se sauvegarde par sa CLE. En memoire, c'est son rang dans le livre + 1.
// =====================================================================

// Les interdits que le code sait reconnaitre. Ceux du fichier qui ne sont pas ici doivent y etre notes bInactive.
enum class ETaboo : uint8
{
	None = 0,
	Drink = 1,            // la taverne
	StrikeFirst = 2,      // frapper le premier
	ClearLand = 3,        // defricher
	Beg = 4,              // demander du pain
	InformOnFriend = 5,   // dire au prevot ce qu'un ami a fait
	FalseWitness = 6,
	WorkRestDay = 7,
	LendForGain = 8,
	RefuseHelp = 9,
	BreakContract = 10,   // ne pas rendre ce que l'on doit
	WelcomeBearer = 11,   // rester l'ami de quelqu'un qui montre un pouvoir
	Count
};

// Comment on s'explique un malheur. Valeurs SAUVEGARDEES.
enum class EExplain : uint8 { Natural = 0, Magic = 1, Fault = 2, Balance = 3, Trial = 4, Culprit = 5, Abandoned = 6, Count };
// Ce qui arrive. Valeurs SAUVEGARDEES.
enum class EFaithEvent : uint8 { DeathOfChild = 0, DeathOfSpouse = 1, DeathOfParent = 2, BadHarvest = 3, Flood = 4, GoodHarvest = 5, Count };

struct FTabooRule { ETaboo Act = ETaboo::None; FName Name; int32 Weight = 0; };

struct FSchoolDef
{
	FName Id;
	EPowerSource Power = EPowerSource::None;
	int32 Values[4] = {};                               // ESimValue : Honour, Faith, Family, Money
	int32 Traits[(int32)EPersonalityAxis::Count] = {};  // vers ou l'ecole pousse un caractere, d'un point
	int32 TabooWeight[(int32)ETaboo::Count] = {};       // 0 : permis
	TArray<FTabooRule> Taboos;                          // les trois, meme ceux sans effet
	int32 Explain[(int32)EExplain::Count] = {};
	int32 Lean[(int32)EActivityOption::Count] = {};     // pour mille d'envie en plus ou en moins, a foi 100 ; 150 au plus
	int32 FeastMonth = 1, FeastDay = 1;
	int32 Share = 100;                                  // poids au tirage de l'ecole d'un village, dans sa religion
};
struct FSchoolBook { TArray<FSchoolDef> List; };

/** Faux et des messages si le fichier est mauvais. Un interdit inconnu et non note inactif est refuse. */
VOXELAISIMULATIONMODULE_API bool ParseSchools(const FString& Json, FSchoolBook& Out, TArray<FString>& OutErrors);
/** Le fichier livre, lu une fois. S'il manque : aucune ecole, et la phase se coupe d'elle-meme. */
VOXELAISIMULATIONMODULE_API TSharedPtr<const FSchoolBook> LoadDefaultSchools();

namespace FaithSchool { constexpr uint8 None = 0; constexpr uint8 Many = 255; }
namespace FaithFlag
{
	constexpr uint8 Pretends = 1;    // il ne croit plus, et le cache
	constexpr uint8 Bearer = 2;      // porteur : grande energie, grande foi, et il a vu
	constexpr uint8 Changed = 4;     // converti dans l'annee
	constexpr uint8 Pupil = 8;       // l'eleve du clerge
	constexpr uint8 SawProof = 16;
	constexpr uint8 Hides = 32;      // phase 11B : il croit, et le cache a cause d'une loi
	constexpr uint8 Stood = 64;      // phase 11B : la persecution l'a rendu plus croyant, une fois
}

struct FSimFaith                         // 4 octets, PARALLELE a Population
{
	uint8 School = FaithSchool::None;
	uint8 Faith = 0;                     // 0 a 100 : LA valeur « foi » de la phase 7, des que la phase est allumee
	uint8 Potential = 0;                 // energie, 0 a 100
	uint8 Flags = 0;
	bool Has(uint8 F) const { return (Flags & F) != 0; }
};
static_assert(sizeof(FSimFaith) == 4, "FSimFaith : 4 octets");

// La derniere explication de quelqu'un : pour la fiche, et pour raconter. Un journal borne.
struct FSimExplanation
{
	FNpcId Npc;
	int32  Day = 0;
	uint32 CauseId = 0;                  // le mort, 0 sinon
	int16  Score[(int32)EExplain::Count] = {};
	uint8  Event = 0;
	uint8  Choice = 0;
	int8   Move = 0;                     // ce que sa foi a gagne ou perdu
	uint8  Pad[3] = {};
};

struct FSimCult
{
	FLocationId Place;                   // le lieu sacre : sa caisse et son grenier
	FNpcId  Pupil;
	int32   EmptySince = -1;             // plus de clerge depuis ce jour
	int32   EnvoyDay = 0;                // l'ecole envoie quelqu'un former un habitant
	uint8   Dominant = 0;                // l'ecole du village (rang en memoire, cle dans la sauvegarde)
	int32   DominantShare = 0;           // pour mille des habitants, compte chaque mois
	int32   GoneDay = -1;                // le jour de la derniere ceremonie programmee
	bool    bSeeded = false;
};

struct FFaithRules
{
	bool  bEnabled = true;               // coupe : exactement la phase 10
	bool  bProofs = true;                // coupe : aucun signe, donc une religion peut mourir (essai)
	FName ForcedSchool;                  // l'ecole du village, imposee par un essai

	// ---------- Au depart, pour mille ----------
	int32 Same = 750, Sister = 120, Other = 100;   // le reste : aucune, ou un peu toutes
	int32 OpenRest = 150;                // ce reste, en pays savant et tolerant
	int32 CivilFrom = 60;                // savant et tolerant : les deux curseurs au-dela

	// ---------- Expliquer, bouger ----------
	int32 LearnedFrom = 60, LearnedBonus = 400, IgnorantBelow = 35;
	int32 Draw = 150;                    // hasard, en plus ou en moins
	int32 ThankPerMille = 100;           // une bonne moisson attribuee a une priere
	int32 HomeGap = 15;                  // un point par an vers les siens, au-dela
	int32 KeepExplanations = 400;

	// ---------- Changer ----------
	int32 FaithWeight = 3, FamilyWeight = 100, HabitMax = 150, HabitPerYear = 3;
	int32 PowerFactor = 2, BearerFactor = 4;
	int32 PretendBelow = 15;
	int32 ConfidePerMille = 40;          // par mois, a un ami

	// ---------- Porteurs ----------
	int32 BearerPotential = 60, BearerFaith = 70;
	int32 SignPerMille = 25;             // par mois et par porteur
	int32 OwnSignPerMille = 15;          // par mois : il le sent en lui, et n'en doute plus. Sans cela, il faudrait un porteur pour en faire un autre
	int32 OwnSignFaith = 50;             // encore faut-il y croire deja un peu
	int32 ProofPull = 520;

	// ---------- Clerge et lieu sacre ----------
	int32 CeremonyFrom = 8 * 60 + 15, CeremonyTo = 9 * 60 + 45, CeremonyEnd = 10 * 60 + 45;
	int32 WagePerMille = 700;            // d'une journee de garde
	int32 WorksKeepDays = 400;           // journees gardees en caisse ; au-dela, le lieu sacre fait travailler
	int32 WorksPerMille = 400;           // par mois, de ce qui depasse
	int32 WorksDays = 12;                // journees au plus par adulte et par mois
	int32 GiftPerMilleWeek = 2;          // de la bourse, a foi 100
	int32 GiftWithTithe = 1;             // la ou l'on donne deja la dime
	int32 KeepKg = 400;                  // de grain, pour les pauvres
	int32 AidKgPerMouth = 12;
	int32 AsylumDays = 8;
	int32 EnvoyMin = 60, EnvoySpread = 240;
	int32 EmbezzlePerMille = 120;        // par mois, chez un clerge malhonnete
	int32 ZealFrom = 60;
};

struct FFaithStats
{
	int32 SchoolChanges = 0, PowerChanges = 0, Proofs = 0, Signs = 0, Pretenders = 0, Confided = 0;
	int32 Explained[(int32)EExplain::Count] = {};
	int32 Broken[(int32)ETaboo::Count] = {};
	int32 Ceremonies = 0, Present = 0, Sermons[4] = {};
	int32 Successions = 0, Envoys = 0, Embezzled = 0, Aided = 0;
	int32 Asylum = 0, AsylumSurrender = 0, AsylumExile = 0, AsylumBroken = 0;
	int32 Split = 0;                     // couples que le meme deuil a separes sur la foi
	int32 KiHostile = 0;                 // doit rester a zero : la regle du ki
	int32 OtherHostile = 0;              // un sermon contre quelqu'un d'une autre religion, hors du ki
	int64 Works = 0;                     // chantiers du lieu sacre
	int32 KiPassedOver = 0;              // le ki aurait pu, et s'est tu
	int64 AdultYears = 0;                // pour mille adultes et par an
	int64 TitheKg = 0, Gifts = 0, Fees = 0, Wages = 0, Stolen = 0, AidKg = 0, AidMoney = 0;
	FString Couple, Pretender, Clergy, Change;   // des vies, pour le rapport
};

// ---------- Lire ----------
/** La phase peut exister dans ce monde : metiers, marche et seigneur allumes. */
VOXELAISIMULATIONMODULE_API bool FaithRuled(const FSimWorld& World);
/** Elle tourne : vie quotidienne, et chacun a recu sa foi. */
VOXELAISIMULATIONMODULE_API bool FaithOn(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API const FSimFaith* FaithOf(const FSimWorld& World, const FNpcRecord& Record);
VOXELAISIMULATIONMODULE_API const FSchoolDef* SchoolDef(const FSimWorld& World, uint8 School);
VOXELAISIMULATIONMODULE_API uint8 SchoolByName(const FSimWorld& World, FName Id);
VOXELAISIMULATIONMODULE_API EPowerSource PowerOfSchool(const FSimWorld& World, uint8 School);
VOXELAISIMULATIONMODULE_API FString SchoolText(const FSimWorld& World, uint8 School, ENameForm Form = ENameForm::The);
/** LA regle du ki : faux pour toutes ses ecoles. Garde toute hostilite contre une foi. */
VOXELAISIMULATIONMODULE_API bool MayStartReligiousHostility(const FSimWorld& World, uint8 School);
/** Chance, pour mille, de reconnaitre un temps fait par magie : savoir du pays et instruction. */
VOXELAISIMULATIONMODULE_API int32 SeesConjuredPerMille(int32 Learning, int32 Letters);
VOXELAISIMULATIONMODULE_API bool IsCivilised(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API FNpcId FindClergy(const FSimWorld& World);
/** Ce que coute un interdit dans une note, 0 s'il est permis : Foi x Poids / 100. */
VOXELAISIMULATIONMODULE_API int32 TabooCost(const FSimWorld& World, const FNpcRecord& Record, ETaboo Act);
/** Poids d'une option d'activite : penchant de l'ecole et interdits. 1000 : neutre. */
VOXELAISIMULATIONMODULE_API int32 FaithOptionPerMille(const FSimWorld& World, const FNpcRecord& Record, const FActivityOption& Option);
/** Ce que l'accord d'une famille perd quand les ecoles different (0 ou negatif). */
VOXELAISIMULATIONMODULE_API int32 FaithAccord(const FSimWorld& World, const FNpcRecord& Decider, const FNpcRecord& Mine, const FNpcRecord& Suitor);
/** Le four, baisse la ou la dime existe ; et la part de la dime. */
VOXELAISIMULATIONMODULE_API int32 OvenRate(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API int32 TitheRate(const FSimWorld& World);

// ---------- Agir ----------
VOXELAISIMULATIONMODULE_API void DriftFaith(FSimWorld& World, FNpcId Id, int32 Points);
VOXELAISIMULATIONMODULE_API void TabooBroken(FSimWorld& World, FNpcId Id, ETaboo Act);
/** Un evenement fort : il l'explique, puis en tire une conclusion. */
VOXELAISIMULATIONMODULE_API void FaithOnEvent(FSimWorld& World, FNpcId Id, EFaithEvent Event, uint32 CauseId = 0);
/** Il a vu un vrai pouvoir. */
VOXELAISIMULATIONMODULE_API void FaithProof(FSimWorld& World, FNpcId Witness, FNpcId Bearer);
/** Il y pense, apres un choc, un mariage, un maitre admire, une preuve. Vrai s'il change. */
VOXELAISIMULATIONMODULE_API bool ConsiderSchool(FSimWorld& World, FNpcId Id, uint8 NewSchool, int32 Pull);
VOXELAISIMULATIONMODULE_API void FaithOnMarriage(FSimWorld& World, FNpcId A, FNpcId B);
VOXELAISIMULATIONMODULE_API void FaithOnBurial(FSimWorld& World, FNpcId Dead);
/** Un service paye au lieu sacre, si l'on en a les moyens. */
VOXELAISIMULATIONMODULE_API void CultFee(FSimWorld& World, FNpcId Payer);
/** Le poids du jour de repos selon son ecole. 1000 : comme avant. */
VOXELAISIMULATIONMODULE_API int32 RestDayWeight(const FSimWorld& World, const FNpcRecord& Record);
VOXELAISIMULATIONMODULE_API void PayTithe(FSimWorld& World, FGoodIndex Crop, int32 Kg);
VOXELAISIMULATIONMODULE_API void AddFaithOptions(const FSimWorld& World, const FNpcRecord& Record, FActivityOptions& Options);
VOXELAISIMULATIONMODULE_API void ExecuteCeremony(FSimWorld& World);
/** Ce que dira le sermon : un vrai fait du carnet du clerge. Lecture seule ; ExecuteCeremony et l'affichage lisent la meme chose. */
struct FSermonPlan
{
	const FSimFact* Said = nullptr;      // valide tant que les carnets ne bougent pas
	int32 Kind = 0;                      // 0 espoir ; 1 calme ; 2 « aidez-les » ; 3 il designe quelqu'un
	bool  bOther = false;                // celui qu'il designe est d'une autre religion
	int32 PassedOver = 0;                // des reproches que le ki refuse de faire
};
VOXELAISIMULATIONMODULE_API FSermonPlan PlanSermon(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API void SeedFaiths(FSimWorld& World);
VOXELAISIMULATIONMODULE_API void FaithVillageDay(FSimWorld& World, const FSimDate& Date);
/** Il demande l'asile au lieu de sa peine. Une fois par affaire. */
VOXELAISIMULATIONMODULE_API bool SeekAsylum(FSimWorld& World, FNpcId Accused, uint32 Case);
/** Ce qu'une peine d'asile devient apres ses huit jours. */
VOXELAISIMULATIONMODULE_API void AsylumEnd(FSimWorld& World, FNpcId Npc, uint32 Case);
VOXELAISIMULATIONMODULE_API void CultVillageDay(FSimWorld& World, const FSimDate& Date);   // SimCult.cpp : le clerge, la caisse, l'asile
VOXELAISIMULATIONMODULE_API void AppointClergy(FSimWorld& World, FNpcId Npc);
/** Il prete avec interet, ou sa foi le lui interdit. */
VOXELAISIMULATIONMODULE_API bool LendsForGain(const FSimWorld& World, const FNpcRecord& Record);
/** Pose le taux d'attirance et la loi du mariage. A la creation, et apres un chargement. */
VOXELAISIMULATIONMODULE_API void ApplyFaithRules(FSimWorld& World);
/** Ce que l'ecole ajoute a une valeur (honneur, famille, argent). */
VOXELAISIMULATIONMODULE_API int32 FaithValueBonus(const FSimWorld& World, const FSimFaith& Faith, int32 Value);
/** Un clerge prend dans la caisse (SimTheft.cpp : la verite s'ecrit la-bas). */
VOXELAISIMULATIONMODULE_API int64 EmbezzleBox(FSimWorld& World, FNpcId Thief, FLocationId Place, int64 Deniers);

// ---------- Sauver, verifier, montrer ----------
VOXELAISIMULATIONMODULE_API void  SerializeFaithBlock(FArchive& Ar, FSimWorld& World);
VOXELAISIMULATIONMODULE_API bool  ValidateFaith(const FSimWorld& World, FString& OutError);
VOXELAISIMULATIONMODULE_API FString DescribeFaith(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API FString FormatFaithSheet(const FSimWorld& World, FNpcId Id);
VOXELAISIMULATIONMODULE_API const TCHAR* ExplainName(EExplain Choice);
VOXELAISIMULATIONMODULE_API const TCHAR* TabooName(ETaboo Act);
/** Part, pour mille, des croyants d'une autre religion que celle du village. */
VOXELAISIMULATIONMODULE_API int32 MinorityPerMille(const FSimWorld& World);
