#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"
#include "Catalog/SimCatalog.h"
#include "Sim/SimFarm.h"

struct FSimWorld;
struct FSimLocation;
struct FSimGoodLedger;

// =====================================================================
//  LES BIENS CIRCULENT (roadmap PNJ, phase 2)
//
//  Chaque LIEU a un stock et une bourse : la maison (le foyer), l'atelier, la halle. L'argent ne fait que passer
//  d'une bourse a l'autre : le total ne change jamais (CheckSimInvariants).
//
//  Un bien ne bouge que si quelqu'un le PORTE : activite Carry, une course qui commence a Activity.Via
//  (le champ ou la halle) et finit a Activity.Location. L'echange se fait a la fin, d'un coup : rien n'est « en route ».
//
//  Le prix n'est ecrit nulle part : valeur de reference x rarete a la halle x argent que la halle a en caisse.
//  Trop de faux : elles ne valent plus rien, le forgeron fait autre chose. Plus de grain : il devient cher.
//
//  PROVISOIRE, jusqu'a la phase 10 : une seule halle, qui prete et fait l'aumone ; pas de marchandage, pas de dette entre personnes.
// =====================================================================

struct FHallTarget { FName Good; int32 PerHundredMouths = 0; int32 ValuePerMille = 1000; };   // ce que la halle aime avoir en reserve

// Reglages. Configuration : non sauvegardee. L'argent est en DENIERS : 100 deniers = 1 de ReferenceValue du catalogue.
struct FEconomyRules
{
	// --- Manger ---
	int32 FoodGramsPerDay = 680;         // grain par personne ; mesure au banc d'essai, pas choisi
	int32 PortionsPerKg = 2;             // 10 kg de grain font 20 portions (recettes du foyer)
	int32 CookMinAge = 10;
	int32 CookBelowTenths = 20;          // on cuisine quand il reste moins de 2,0 portions par personne

	// --- Porter ---
	int32 CarryMinAge = 12;
	int32 PersonLoadG = 40000;
	int32 CartLoadG = 300000;            // avec une bete de trait
	int32 HandlingMinutes = 20;          // charger, peser, discuter

	// --- La bourse ---
	int32 DeniersPerValue = 100;
	int32 GrainValuePerMille = 350;      // le grain vaut 70 deniers le kilo quand la halle a juste sa reserve
	int32 GrainFloorPerMille = 250;      // et jamais moins du quart : il trouve toujours preneur
	int32 StartPursePerMouth = 6000;
	int32 StartShopBox = 20000;
	int32 ShopCredit = 10000;            // la halle avance de quoi racheter un outil ou du fer
	int32 StartHallPerMouth = 12000;     // sert aussi de caisse « normale » pour juger si la halle est riche
	int32 CreditKgPerMouth = 300;        // ce que la halle prete, en kilos de ble par bouche, tant qu'elle a de quoi
	int32 AlmsFromPerMille = 500;        // la halle nourrit ceux qui n'ont plus rien, tant qu'elle a la moitie de ce qu'il faudra d'ici la moisson
	int32 HallMarginPerMille = 80;       // elle achete 8 % moins cher et vend 8 % plus cher
	int32 WageSharePerMille = 850;       // part de la valeur creee que l'ouvrier ramene chez lui
	int32 MinGainPerHour = 40;           // en dessous, le travail n'en vaut pas la peine
	int32 TownWagePerDay = 600;          // garde et marchand : payes par la halle
	// La taille : chaque mois, une part de ce qu'une bourse a EN TROP revient a la halle, qui paie garde et marchands.
	// Sans elle, l'argent s'endort chez ceux qui vendent plus qu'ils n'achetent, et tous les prix tombent.
	int32 TaxPerMilleMonth = 100;

	// --- Prevoir ---
	int32 FoodLowDays = 15;              // on va acheter a partir de la
	int32 FoodHighDays = 45;             // et on remplit jusque-la
	int32 SafetyDays = 45;               // la halle vise la moisson, plus un mois et demi
	int32 HomeSafetyDays = 120;          // un foyer paysan garde quatre mois de plus : une grele lui prend tout, et le grain se vend mal
	int32 StartHallReserves = 2;         // au depart, la halle a deux fois ce qu'il faut aux foyers sans terre
	int32 WoodPer100MouthsDay = 22;      // buches : 3 pour 20 portions
	int32 CookBatchKg = 10;              // une fournee, comme dans les recettes du foyer. Trois fonds de sac ne font pas une fournee
	int32 WoodPerCooking = 3;            // comme dans les recettes du foyer
	int32 WoodLowDays = 10;
	int32 WoodHighDays = 40;
	int32 ShopBatches = 6;               // un atelier garde de quoi faire 6 fois sa recette
	int32 GrainLossPerMilleMonth = 8;    // souris et moisissures

	// --- Mourir de faim ---
	int32 SeedHunger = 900;              // faim a partir de laquelle on mange les semences, s'il n'y a plus rien d'autre
	int32 HungerDeathDays = 60;          // reveils le ventre vide, moins les bons jours. 0 = jamais

	TArray<FHallTarget> HallTargets = {
		{ TEXT("Bois"), 400 }, { TEXT("Charbon"), 30 }, { TEXT("Minerai"), 30 }, { TEXT("Fer"), 15 },
		{ TEXT("Faux"), 4 }, { TEXT("Charrue"), 3 }, { TEXT("Hache"), 2 }, { TEXT("Pioche"), 2 }, { TEXT("Marteau"), 1 }, { TEXT("Pince"), 1 },
		{ TEXT("Biere"), 40 }, { TEXT("Boeuf"), 3 },
	};
};

// Les noms du catalogue, resolus UNE fois (RebuildDailyLifeDerived). On ne cherche jamais un nom pendant la vie du village.
struct FSimEconomyIndex
{
	FGoodIndex   Crop[(int32)ECrop::Count];
	FGoodIndex   Wood;
	FGoodIndex   Team;                   // la bete de trait
	TArray<FGoodIndex>   Foods;          // ce qui se mange tel quel, dans l'ordre de preference
	TArray<FRecipeIndex> HomeRecipes;    // ce qu'on cuisine chez soi (metier « Foyer » du catalogue)
	FRecipeIndex Faggots;                // phase 10A : le bois mort pour se chauffer
	FRecipeIndex DeadWood;               // ramasser du bois mort : pour qui a du grain mais pas de quoi acheter une buche
	TArray<FGoodIndex>   FarmTools;      // outils que le travail des champs use
	FRecipeIndex FarmRecipe[(int32)EFarmStep::Count];
	TArray<int32> HallTarget;            // par marchandise : reserve voulue pour 100 bouches
	TArray<int32> HallValue;             // par marchandise : valeur, en pour mille de la reference du catalogue
	FGoodIndex   LackGood[5];            // phase 10A : dans l'ordre des bits de HomeLack
	FGoodIndex   Bread, Meat, SaltMeat, Cheese, Eggs, Soup, Salt, Hay, Straw, Wool, Hide;
	TArray<int64> BasePrice;             // phase 10B : ce que chaque bien coute a faire
	TArray<FGoodIndex> HomeSells;        // phase 10B : ce qu'un foyer peut vendre
	TArray<int8> FoodRole;               // par marchandise : 0 rien, 1 a 4 un grain (ECrop), 10 un plat pret. Un seul parcours du stock suffit
	TArray<FGoodIndex> BeastGood;        // phase 10A : la marchandise de chaque espece (invalide : une petite bete). Vide : phase coupee
	int32        TeamBit = INDEX_NONE;   // bit d'outil « attelage »
	FLocationId  Hall;

	ECrop CropOf(FGoodIndex Good) const;
	bool IsReady() const { return Hall.IsValid() && Foods.Num() > 0 && Crop[(int32)ECrop::Wheat].IsValid(); }
};

// ---------- Les stocks : les SEULES fonctions qui ajoutent, retirent ou deplacent un bien ----------
namespace SimStock
{
	VOXELAISIMULATIONMODULE_API FSimLocation*   Find(FSimWorld& World, FLocationId Id);
	VOXELAISIMULATIONMODULE_API FSimGoodLedger* Ledger(FSimWorld& World, FGoodIndex Good);
	VOXELAISIMULATIONMODULE_API int32 Count(const FSimLocation& Location, FGoodIndex Good);
	/** Ajoute, sans compteur. Un outil arrive neuf. */
	VOXELAISIMULATIONMODULE_API void  Add(FSimWorld& World, FSimLocation& Location, FGoodIndex Good, int32 Quantity);
	/** Pareil, a l'usure donnee. Les outils de meme usure partagent une ligne. */
	VOXELAISIMULATIONMODULE_API void  AddWorn(FSimWorld& World, FSimLocation& Location, FGoodIndex Good, int32 Quantity, int32 Durability);
	/** Une piece faite ici : sa qualite change sa duree de vie. Compte comme Produce. Quality : EQuality. */
	VOXELAISIMULATIONMODULE_API void  ProduceMade(FSimWorld& World, FSimLocation& Location, FGoodIndex Good, int32 Quantity, uint8 Quality);
	/** Retire jusqu'a Quantity, sans compteur ; renvoie ce qui a vraiment ete retire. */
	VOXELAISIMULATIONMODULE_API int32 Take(FSimLocation& Location, FGoodIndex Good, int32 Quantity);
	VOXELAISIMULATIONMODULE_API void  Produce(FSimWorld& World, FSimLocation& Location, FGoodIndex Good, int32 Quantity);
	VOXELAISIMULATIONMODULE_API int32 Consume(FSimWorld& World, FSimLocation& Location, FGoodIndex Good, int32 Quantity);
	VOXELAISIMULATIONMODULE_API int32 Destroy(FSimWorld& World, FSimLocation& Location, FGoodIndex Good, int32 Quantity);
	/** D'un lieu a l'autre. Un outil garde son usure. Renvoie la quantite deplacee. */
	VOXELAISIMULATIONMODULE_API int32 Move(FSimWorld& World, FSimLocation& From, FSimLocation& To, FGoodIndex Good, int32 Quantity);
	/** Premiere ligne d'outil qui porte le bit, INDEX_NONE sinon. */
	VOXELAISIMULATIONMODULE_API int32 FindTool(const FSimWorld& World, const FSimLocation& Location, int32 TagBit);
	/** Use l'outil de cette ligne ; a zero il casse, et le compteur le note. */
	VOXELAISIMULATIONMODULE_API void  Wear(FSimWorld& World, FSimLocation& Location, int32 Line, int32 Amount, int32 Units = 1);
}

// ---------- L'argent ----------
/** Le SEUL passage d'argent entre deux bourses. Montant positif ou nul. */
VOXELAISIMULATIONMODULE_API void  PayMoney(FSimLocation& From, FSimLocation& To, int64 Deniers);
/** Tout l'argent du village : dossiers et bourses des lieux. Constant. */
VOXELAISIMULATIONMODULE_API int64 TotalMoney(const FSimWorld& World);

// ---------- Les prix ----------
/** Richesse de la halle, en pour mille de sa caisse normale (50 a 1500). Toutes les valeurs en argent la suivent :
 *  une halle pauvre paie peu ET vend peu cher, donc l'argent revient toujours vers elle. */
VOXELAISIMULATIONMODULE_API int64 PriceLevel(const FSimWorld& World);
/** Grain de la halle compare a ce que les foyers devront y trouver d'ici la moisson : 1000 = juste assez. */
VOXELAISIMULATIONMODULE_API int32 GrainPlenty(const FSimWorld& World);
/** Refait le compte de ce que les foyers devront trouver a la halle. Une fois par jour. */
VOXELAISIMULATIONMODULE_API void CountGrainToFind(FSimWorld& World);
/** Dette que la halle accepte de ce foyer, en deniers. Elle se referme en disette. */
VOXELAISIMULATIONMODULE_API int64 HomeCredit(const FSimWorld& World, int32 Mouths);
/** Prix d'une unite a la halle, en deniers, si elle avait Extra unites de plus. 0 : elle n'en veut pas. */
VOXELAISIMULATIONMODULE_API int64 HallPrice(const FSimWorld& World, FGoodIndex Good, int32 Extra = 0);
/** Valeur creee par une seance de cette recette, en deniers. Negative ou nulle : autant ne pas la faire. */
VOXELAISIMULATIONMODULE_API int64 RecipeGain(const FSimWorld& World, const FSimLocation& Location, const FSimRecipeDef& Recipe);

/** La recette la plus rentable que cet atelier peut faire maintenant. Invalide : rien de faisable, ou rien qui rapporte. */
VOXELAISIMULATIONMODULE_API FRecipeIndex FindShopRecipe(const FSimWorld& World, const FSimLocation& Shop);
/** Garde, marchand, taille et loyers : une fois par jour, chacun a son jour. */
VOXELAISIMULATIONMODULE_API void ExecuteTownDues(FSimWorld& World);

// ---------- Le grenier d'un foyer ----------
struct FHomeFood
{
	int32 Mouths = 0;
	int32 Portions = 0;                  // pret a manger
	int32 FreeKg[(int32)ECrop::Count] = {};   // grain qu'on peut manger sans toucher aux semences ni a l'avoine des betes
	int32 TotalFreeKg = 0;
	int32 ReservedKg = 0;                // semences et fourrage vraiment en stock
	int32 DaysLeft = 0;                  // portions et grain libre, en jours
	int32 Worry = 0;                     // phase 10C : la peur de manquer de ce foyer, 0 a 1000
};
VOXELAISIMULATIONMODULE_API FHomeFood CountHomeFood(const FSimWorld& World, const FSimLocation& Home);
/** Ce que ce foyer peut vendre. bEvenWithheld : compte aussi ce qu'il garde pour le vendre plus cher. */
VOXELAISIMULATIONMODULE_API int32 HomeGrainSurplus(const FSimWorld& World, const FSimLocation& Home, const FHomeFood& Food, bool bEvenWithheld = false);
/** Grain que la halle donne a ce foyer s'il vient le demander : il n'a plus ni vivres, ni argent, ni credit. 0 sinon, et 0 en disette. */
VOXELAISIMULATIONMODULE_API int32 AlmsKg(const FSimWorld& World, const FSimLocation& Home, const FHomeFood& Food);
/** Le grain va manquer en ville et ce foyer n'ira pas seul jusqu'a la moisson : il ne mange plus qu'une fois par jour, le soir. */
VOXELAISIMULATIONMODULE_API bool IsRationing(const FSimWorld& World, const FHomeFood& Food);
/** Recette du foyer faisable maintenant. bEatSeeds : on entame la reserve. Invalide : rien a cuire. */
VOXELAISIMULATIONMODULE_API FRecipeIndex FindHomeRecipe(const FSimWorld& World, const FSimLocation& Home, const FHomeFood& Food, bool bEatSeeds);
/** Cette personne devrait-elle cuisiner, et quoi ? Elle n'entame les semences qu'affamee, sans pain, sans grain et sans credit. */
VOXELAISIMULATIONMODULE_API FRecipeIndex FindCooking(const FSimWorld& World, const FNpcRecord& Record, const FHomeFood& Food);

// ---------- Les transports ----------
struct FSimErrand
{
	FLocationId  Via;                    // ou l'on charge. Invalide : aucune course a faire
	FLocationId  Destination;
	int32        Urgency = 0;            // 0 a 1000
	const TCHAR* Why = TEXT("");
};
// Ce qu'un lieu voudrait acheter. Good invalide : « de quoi manger », n'importe quel grain.
struct FSimWant
{
	FGoodIndex Good;
	int32 Quantity = 0;
	int32 Urgency = 0;
	bool  bCredit = false;               // on fait credit pour survivre, pas pour s'equiper
	const TCHAR* Why = TEXT("");
};
using FSimWants = TArray<FSimWant, TInlineAllocator<12>>;
VOXELAISIMULATIONMODULE_API void HomeWants(const FSimWorld& World, const FSimLocation& Home, const FHomeFood& Food, FSimWants& Out);
VOXELAISIMULATIONMODULE_API void ShopWants(const FSimWorld& World, const FSimLocation& Shop, FSimWants& Out);
/** Ce qu'un lieu peut vendre sans se mettre en danger. */
VOXELAISIMULATIONMODULE_API void PlaceOffers(const FSimWorld& World, const FSimLocation& Place, TArray<FSimQuantity>& Out);
VOXELAISIMULATIONMODULE_API bool HomeHasCart(const FSimWorld& World, const FSimLocation& Home);
/** Ce que l'intendant du domaine donnerait, d'apres sa reserve et sa caisse. Sans la phase 10B, c'est LE prix (HallPrice). */
VOXELAISIMULATIONMODULE_API int64 HallQuote(const FSimWorld& World, FGoodIndex Good, int32 Extra = 0);

/** La course la plus utile pour cette personne : rentrer le grain, vendre, acheter, approvisionner l'atelier. */
VOXELAISIMULATIONMODULE_API FSimErrand FindErrand(const FSimWorld& World, const FNpcRecord& Record, const FHomeFood& Food);
/** Fin d'une course : les biens et l'argent changent de place. Renvoie le poids deplace, en grammes. */
VOXELAISIMULATIONMODULE_API int32 ExecuteErrand(FSimWorld& World, FLocationId Via, FLocationId Destination);

// ---------- Mise en place ----------
/** Resout les noms du catalogue. Appele par RebuildDailyLifeDerived. */
VOXELAISIMULATIONMODULE_API void RebuildEconomyIndex(FSimWorld& World);
/** Recompte les bouches de chaque maison. */
VOXELAISIMULATIONMODULE_API void CountMouths(FSimWorld& World);
/** Les totaux du village, depuis les bouches deja comptees (elles sont sauvegardees). */
VOXELAISIMULATIONMODULE_API void SumMouths(FSimWorld& World);
/** Une maison vide rend ses biens et sa bourse a la halle. */
VOXELAISIMULATIONMODULE_API void EmptyDeadHomes(FSimWorld& World);
VOXELAISIMULATIONMODULE_API FString DescribeEconomy(const FSimWorld& World);
