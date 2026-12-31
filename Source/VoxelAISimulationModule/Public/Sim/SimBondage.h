#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"

struct FSimWorld;
struct FSimDate;

// =====================================================================
//  Phase 11C : la servitude, dans les pays barbares seulement. Un systeme injuste, vecu par des personnes.
//
//  Une personne n'est JAMAIS un bien : ni Goods, ni Stock, ni Ledger. Le lien est un contrat entre deux personnes.
//  Moins de 16 ans : jamais lie, vendu, capture, puni, ni separe du parent qui l'eleve. Il n'a pas de ligne ici.
//  Le statut ne depend ni d'une ecole, ni d'un peuple, ni d'une apparence, ni d'un sexe : MayBind ne les recoit pas.
//  Aucune obeissance automatique : travailler est une option, refuser en est une autre.
// =====================================================================

/** SAUVEGARDE. */
enum class EBondKind : uint8 { None = 0, Serf = 1, Slave = 2, Count };
enum class EBondState : uint8 { Held = 0, Fleeing = 1, Count };
/** SAUVEGARDE. Comment on y tombe. */
enum class EBondCause : uint8 { Sentence = 0, Debt = 1, Capture = 2, ComingOfAge = 3, Count };
/** SAUVEGARDE. Comment on en sort. */
enum class EBondEnd : uint8 { Fled = 0, Ransom = 1, Freed = 2, Will = 3, LawChanged = 4, Death = 5, Count };

struct FSimBond
{
	FNpcId Person;
	FNpcId Holder;                       // servage : le seigneur de la terre, quel qu'il soit
	int32  SinceDay = 0;
	int32  Ransom = 0;                   // ce qu'il faut pour se racheter, en deniers
	uint8  Kind = 0;
	uint8  State = 0;
	uint16 Hidden = 0;                   // son pecule cache. Seuls lui et les essais le lisent
};
static_assert(sizeof(FSimBond) == 20, "FSimBond : 20 octets");

struct FBondageRules
{
	bool  bEnabled = true;
	bool  bPlayerCanHoldBond = true;     // un serveur peut le couper
	int32 AdultYears = 16;
	int32 DebtDays = 400;                // journees dues : le dernier recours
	int32 RansomDays = 500;              // journees de travail
	int32 FleeFrom = 560;                // la note qu'il faut pour partir
	int32 FleeDays = 4;                  // jusqu'a la frontiere
	int32 CaughtPerMille = 450;
	int32 HelpedLess = 250;              // de moins, quand une societe secrete l'aide
	int32 CapturePerMille = 250;         // une bande qui a gagne prend aussi le voyageur
	int32 FreePerMille = 12;             // par mois, pour qui a de l'honneur et de l'affection
	int32 HolderOpinion = -60;           // ce que presque tous pensent d'un joueur qui en tient un, ailleurs
};

struct FBondStats                        // jamais sauvegarde
{
	int32 Fell[(int32)EBondCause::Count] = {}, Out[(int32)EBondEnd::Count] = {};
	int64 Kept = 0, Upkeep = 0;          // salaires pris par celui qui tient, entretien rendu
	int32 Tried = 0, Caught = 0, Helped = 0, Slowed = 0, Refused = 0;
	FString Escape, Taken;               // des recits, pour le rapport
};

/** LA regle. Tout lien passe par la, sans exception. Ne recoit expres ni ecole, ni origine, ni sexe. */
struct FBindView { int32 PersonAge = 0; bool bBarbarous = false; bool bSelf = false; bool bAlreadyBound = false; bool bPersonIsPlayer = false; };
VOXELAISIMULATIONMODULE_API bool MayBind(const FBondageRules& Rules, const FBindView& View);

/** L'envie de partir, sans le monde autour : peur de la peine contre espoir de reussir. */
struct FFleeView { int32 Courage = 0; int32 Harshness = 0; int32 Family = 0; int32 Hope = 0; bool bHelped = false; int32 Years = 0; };
VOXELAISIMULATIONMODULE_API int32 FleeNote(const FFleeView& View);

VOXELAISIMULATIONMODULE_API bool BondageAllowed(const FSimWorld& World);                     // ce pays l'autorise
VOXELAISIMULATIONMODULE_API const FSimBond* FindBond(const FSimWorld& World, FNpcId Person);
VOXELAISIMULATIONMODULE_API bool IsThrall(const FSimWorld& World, FNpcId Person);
VOXELAISIMULATIONMODULE_API bool BindPerson(FSimWorld& World, FNpcId Person, FNpcId Holder, EBondKind Kind, EBondCause Cause);
VOXELAISIMULATIONMODULE_API bool FreePerson(FSimWorld& World, FNpcId Person, EBondEnd How);
/** Ce qu'il donne vraiment au travail impose, pour mille. Il peut ralentir ; personne ne l'en empeche tout a fait. */
VOXELAISIMULATIONMODULE_API int32 ThrallWorkPerMille(const FSimWorld& World, const FNpcRecord& Record);
/** La loi vient de changer : si ce pays interdit la servitude, tous sont libres, a l'heure meme. */
VOXELAISIMULATIONMODULE_API void BondageLawChanged(FSimWorld& World);
VOXELAISIMULATIONMODULE_API void BondageVillageDay(FSimWorld& World, const FSimDate& Date);
/** Le detenteur est mort : son testament libere, ou l'heritier reprend le contrat. */
VOXELAISIMULATIONMODULE_API void BondageOnDeath(FSimWorld& World, FNpcId Dead);
/** Ou va sa paie. Un esclave ne touche rien : elle va chez celui qui le tient. */
VOXELAISIMULATIONMODULE_API FLocationId PaidTo(const FSimWorld& World, const FNpcRecord& Worker);
/** Un serf se marie : il faut un accord, et l'accord se paie. */
VOXELAISIMULATIONMODULE_API void BondOnMarriage(FSimWorld& World, FNpcId Person);
/** Une bande tient un voyageur vaincu. Ailleurs que dans un pays barbare, personne n'achete : ils le laissent. */
VOXELAISIMULATIONMODULE_API bool CaptureTraveller(FSimWorld& World, FNpcId Traveller, FLocationId Camp);

/** Le joueur. Le serveur decide de tout ; le client ne donne que des numeros. */
enum class EBondDeal : uint8 { Done = 0, Unknown = 1, NoMoney = 2, Refused = 3, Crime = 4, Count };
/** Racheter pour liberer (bFree), ou tenir soi-meme. Tenir : adulte, pays barbare, et si le serveur le permet. */
VOXELAISIMULATIONMODULE_API EBondDeal PlayerRansoms(FSimWorld& World, FNpcId Player, FNpcId Person, bool bFree);
/** L'aider a fuir cette nuit. Il refuse s'il a trop peur : c'est sa decision. */
VOXELAISIMULATIONMODULE_API EBondDeal PlayerHelpsFlee(FSimWorld& World, FNpcId Player, FNpcId Person);
VOXELAISIMULATIONMODULE_API int64 HiddenMoney(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API bool ValidateBonds(const FSimWorld& World, FString& OutError);
VOXELAISIMULATIONMODULE_API FString DescribeBondage(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimBond& B);
