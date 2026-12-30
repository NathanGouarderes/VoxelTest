#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"
#include "Catalog/SimCatalog.h"

struct FSimWorld;

// =====================================================================
//  Tromper (phase 10B, section 12.3).
//
//  Le vendeur compare : ce qu'il y gagne, contre sa morale, sa peur, et son habitude d'etre honnete.
//  L'acheteur peut le voir tout de suite, s'il connait la marchandise. Sinon le defaut reste dans la maison (FSimFault),
//  SANS nom de coupable. Le jour ou il s'en apercoit, il soupconne le dernier qui lui en a vendu. Ce n'est pas toujours le bon.
//  Qui a vraiment trompe : seulement dans SimCrimeTruth.h.
// =====================================================================
enum class EFraudMeans : uint8 { Weight = 0, Wet = 1, BadAsGood = 2, Count };   // SAUVEGARDE

struct FFraudRules
{
	bool  bEnabled = true;
	int32 Gravity = 80;
	int32 WeightMin = 50, WeightMax = 150;   // pour mille
	int32 BulkFrom = 10;                 // on ne fausse pas le poids de trois oeufs
	int32 GainWeight = 700;              // un jour de salaire gagne
	int32 GainMax = 700;
	int32 Honest = 100;                  // ne rien faire : l'habitude
	int32 SeePerMille = 60;              // un acheteur ordinaire
	int32 SeeExpert = 1000;              // il en fabrique lui-meme : on ne la lui fait pas
	int32 SeeUser = 300;                 // il s'en sert dans son metier
	int32 LaterPerMille = 15;            // par jour : le moulin, l'outil qui casse
	int32 FaultDays = 90;
	int32 Grievance = 150;
	int32 Opinion = -15;
	int32 Complain = 250;
	int32 ScaleDays = 30, ScalePerMille = 600;   // la balance faussee est encore la quand le prevot vient
};

struct FSimFault                         // ce qui cloche dans la maison. Aucun nom de coupable
{
	FLocationId Place;
	int32       Day = 0;
	int32       Value = 0;
	FGoodIndex  Good;
	uint8       Means = 0;
};

struct FSimBought                        // le dernier qui lui en a vendu. Tries par (lieu, bien)
{
	FLocationId Place;
	FNpcId      Seller;
	int32       Day = 0;
	FGoodIndex  Good;
};

struct FFraudStats                       // jamais sauvegarde
{
	int64 Weighed = 0, Done[(int32)EFraudMeans::Count] = {}, Caught = 0, Later = 0, Right = 0, Wrong = 0, Never = 0, Cases = 0, Scales = 0, Money = 0;
	FString Story;
};

struct FFraudTry { bool bCaught = false; int32 Short = 0; int64 Unit = 0; };

/** Pur. Positif : il trompe. */
VOXELAISIMULATIONMODULE_API int32 FraudPull(const FFraudRules& Rules, int64 Gain, int64 Wage, int32 MoneyValue, int32 Virtue, int32 Fear, int32 SeenPerMille, int32 Honesty, int32 Opinion);
/** Ce que cet acheteur a de chances de voir tout de suite, pour mille. */
VOXELAISIMULATIONMODULE_API int32 FraudSeen(const FSimWorld& World, const FNpcRecord& Buyer, FGoodIndex Good, EFraudMeans Means);
/** Au moment de payer. QualityPerMille : ce que vaut VRAIMENT l'objet. Unit : le prix qu'il paiera s'il se laisse faire. */
VOXELAISIMULATIONMODULE_API FFraudTry TryFraud(FSimWorld& World, FNpcId Seller, FNpcId Buyer, FLocationId Place, FGoodIndex Good, int32 Quantity, int64 Unit, int64 FullUnit, int64 Purse);
VOXELAISIMULATIONMODULE_API void NoteBought(FSimWorld& World, FLocationId Place, FGoodIndex Good, FNpcId Seller);
VOXELAISIMULATIONMODULE_API void FraudVillageDay(FSimWorld& World);
VOXELAISIMULATIONMODULE_API FString DescribeFraud(const FSimWorld& World);
