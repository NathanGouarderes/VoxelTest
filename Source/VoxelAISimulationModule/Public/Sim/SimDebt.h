#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"
#include "Catalog/SimCatalog.h"

struct FSimWorld;
struct FSimLocation;
struct FSimDate;

// =====================================================================
//  Les dettes (phase 10B, section 14)
//
//  Avant : une bourse pouvait descendre sous zero. La caisse de la halle montait d'autant, avec de l'argent qui n'existait pas.
//  Maintenant : une dette est un contrat entre deux personnes, et AUCUNE bourse ne passe sous zero. L'argent prete change vraiment de mains.
//
//  - Un preteur invalide est le domaine du seigneur : la dette appartient a la charge, pas a l'homme.
//  - Amount est ecrit et doit etre rendu. Received est ce qui a vraiment ete recu : l'ecart est l'interet, interdit, donc cache.
//    Seuls le preteur, le debiteur, ce fichier et les essais lisent Received.
//  - Jamais heritee. Un heritier peut rendre quand meme, par honneur.
// =====================================================================

enum class EDebtUnit : uint8 { Deniers = 0, GrainKg = 1, WorkDays = 2, Count };                     // SAUVEGARDE
enum class EDebtState : uint8 { Running = 0, Delayed = 1, DelayedTwice = 2, Working = 3, Count };   // SAUVEGARDE
enum class EDebtOutcome : uint8 { Repaid = 0, Delay = 1, Work = 2, Pledge = 3, Court = 4, Forgiven = 5, Guarantor = 6, Erased = 7, Honour = 8, Count };

struct FSimDebt
{
	FNpcId Creditor;                     // invalide : le domaine du seigneur
	FNpcId Debtor;
	FNpcId Guarantor;                    // invalide : aucun
	int32  Amount = 0;
	int32  Received = 0;                 // SECRET
	int32  DueDay = 0;
	int32  StartDay = 0;
	uint16 PledgeQuantity = 0;           // 0 : aucun gage
	uint8  Unit = 0;
	uint8  State = 0;
};
static_assert(sizeof(FSimDebt) == 32, "FSimDebt : 32 octets");

// Le gage d'une dette. A part, car peu de dettes en ont un. Il reste chez le debiteur jusqu'au jour dit.
struct FSimPledge
{
	FNpcId Debtor, Creditor;
	int32  StartDay = 0;
	FName  Good;                         // par son nom : un catalogue peut changer
};

struct FDebtRules
{
	bool bEnabled = true;                // coupe aussi quand FMarketRules l'est
	int32 MaxPerPerson = 3;
	int32 MinAge = 16;                   // plus jeune : ni debiteur, ni garant
	int32 HiddenBase = 50, HiddenRiskMax = 250;   // [P] interet cache : 5 % plus le risque cru
	int32 FriendFrom = 40;               // cette opinion, ou la famille : on prete sans gain
	int32 PiousFrom = 70;                // cette foi refuse l'interet
	int32 NeedDays = 10;                 // on demande quand il reste moins de jours de vivres que cela
	int32 LoanDays = 30;                 // et l'on demande de quoi tenir jusque-la
	int32 AskHomes = 4;
	int32 GoodsMaxDays = 20;             // pour un habit, une faux : pas plus de vingt journees de salaire
	int32 GuarantorRisk = 120;           // au-dessus, le preteur veut un garant
	int32 GuarantorLoss = -30;
	int32 AfterHarvestDays = 60;         // le jour dit : deux mois apres le premier grain
	int32 KeepPerMouth = 2000;           // la bourse gardee quand on rembourse en avance
	int32 ForgiveBelow = 1500;           // une somme si petite se laisse oublier
	int32 HonourFrom = 170;              // note d'un heritier qui rend la dette d'un mort
	int32 WorkPerWeek = 3, WorkMaxDays = 60;
	int32 TellPerMille = 150;            // un debiteur mecontent parle de l'usure, au jour du remboursement
};

struct FSimDebtStory
{
	FNpcId Debtor, Creditor;
	int32 StartDay = 0, Day = 0, Amount = 0, Received = 0;
	uint8 Unit = 0;
	EDebtOutcome Outcome = EDebtOutcome::Repaid;
	uint8 Delays = 0;
};

struct FDebtStats
{
	int64 ForGoods = 0;                  // prets pour un habit ou des chaussures
	int64 DomainLoans = 0, DomainLent = 0, PrivateLoans = 0, PrivateLent = 0, GrainLent = 0, HiddenGain = 0;
	int64 Asked = 0, Refused = 0, WithGuarantor = 0, UsuryTold = 0;
	int64 Outcomes[(int32)EDebtOutcome::Count] = {};
	int64 PaidBack = 0, Written = 0;     // Written : ce que les preteurs ont perdu
	int64 Seized = 0;                    // valeur saisie, en deniers
	TArray<FSimDebtStory> Log;           // vingt fins bonnes, vingt mauvaises
};

VOXELAISIMULATIONMODULE_API bool  DebtsOn(const FSimWorld& World);
/** Ce que le domaine preterait ENCORE a ce lieu, en deniers. Dettes coupees : l'ancien credit, entier. */
VOXELAISIMULATIONMODULE_API int64 CreditLeft(const FSimWorld& World, const FSimLocation& Place, int32 Mouths);
/** Le domaine prete : l'argent passe de la halle au lieu, et un contrat est ecrit. Renvoie ce qui a ete prete. */
VOXELAISIMULATIONMODULE_API int64 DomainLend(FSimWorld& World, FLocationId Place, int64 Deniers);
/** Ajoute un contrat, ou grossit celui qui lie deja ces deux personnes. Faux : trop jeune, ou trop de dettes. Ne deplace RIEN. */
VOXELAISIMULATIONMODULE_API bool  AddDebt(FSimWorld& World, FNpcId Debtor, FNpcId Creditor, int32 Amount, int32 Received, EDebtUnit Unit, int32 DueDay, FNpcId Guarantor = FNpcId());
/** Ce que ce foyer doit, en deniers. bDomainOnly : seulement au seigneur. */
VOXELAISIMULATIONMODULE_API int64 DebtOfHome(const FSimWorld& World, FLocationId Home, bool bDomainOnly);
/** Les contrats ou il est debiteur : une tranche contigue du tableau, trie par debiteur. */
VOXELAISIMULATIONMODULE_API TConstArrayView<FSimDebt> DebtsOf(const FSimWorld& World, FNpcId Debtor);
/** Section 17.3 : semences, nourriture de la semaine, habits et dernier outil ne se prennent jamais. Le seigneur, le juge et les preteurs passent TOUS par ici. */
VOXELAISIMULATIONMODULE_API bool  IsSeizable(const FSimWorld& World, const FSimLocation& Home, FGoodIndex Good, int32 Quantity);
/** Prend pour cette valeur, jamais plus que permis. Renvoie la valeur prise, en deniers. */
VOXELAISIMULATIONMODULE_API int64 SeizeGoods(FSimWorld& World, FLocationId From, FLocationId To, int64 Deniers);
/** Une amende que sa bourse ne peut pas payer : une dette, si le juge l'accepte. */
VOXELAISIMULATIONMODULE_API bool  DebtFromFine(FSimWorld& World, FNpcId Accused, FNpcId Victim, int64 Deniers);
/** Une mort : dettes et creances s'effacent. AVANT cela, un heritier peut rendre par honneur. */
VOXELAISIMULATIONMODULE_API void  DebtsOnDeath(FSimWorld& World, FNpcId Dead, TConstArrayView<FNpcId> Heirs);
/** Une ancienne sauvegarde : les bourses negatives deviennent des contrats. Pas un denier n'est cree. */
VOXELAISIMULATIONMODULE_API void  AdoptNegativePurses(FSimWorld& World);
VOXELAISIMULATIONMODULE_API void  DebtVillageDay(FSimWorld& World, const FSimDate& Date);
/** Deux mois apres la prochaine moisson. */
VOXELAISIMULATIONMODULE_API int32 NextDueDay(const FSimWorld& World);

VOXELAISIMULATIONMODULE_API bool    ValidateDebts(const FSimWorld& World, FString& OutError);
VOXELAISIMULATIONMODULE_API FString DescribeDebts(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API FString FormatDebtSheet(const FSimWorld& World, FNpcId Id);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimDebt& D);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimPledge& P);
