#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"
#include "Sim/SimPlaces.h"

struct FSimWorld;
struct FSimActivityChoice;

// =====================================================================
//  Les voyages (phase 10D) : marchands, charretiers, colporteurs.
//
//  La position n'est ecrite nulle part : elle se CALCULE avec l'heure du depart, celle de l'arrivee et la route.
//  Le serveur et chaque client trouvent donc le meme endroit, sans rien s'envoyer.
//  La charrette est un vrai lieu, avec son stock et sa bourse. Elle sert de nouveau au voyage suivant.
//
//  (FSimTrip existait deja : les trajets a pied de la phase 8. D'ou « Journey ».)
// =====================================================================

enum class EJourneyState : uint8 { Going = 0, Back = 1, Selling = 2 };   // SAUVEGARDE. Selling : rentre, il vend ce qu'il rapporte

struct FJourneyRules
{
	bool  bEnabled = true;
	int32 MetersPerDay = 28000;          // deux chevaux, une charrette chargee. Les sources disent 24 a 40 km
	int32 FromHour = 6, ToHour = 18;
	int32 RainMm = 5, RainPace = 600;    // la boue
	int32 WetMm = 10, WetPerMille = 10;  // du grain mouille, par jour de grosse pluie
	int32 FloodDm = 15;                  // au-dela, les gues sont coupes : on ne part pas
	int32 CartKg = 800, BackpackKg = 40;
	int32 FoodKgPerDay = 18;             // lui et ses betes, en ble
	int32 StakePerMille = 500;           // la part de la bourse du foyer qu'il risque
	int32 MinStake = 1500;
	int32 Destinations = 3;
	int32 MaxBeliefs = 20;
	int32 SureLossPerDay = 10;           // pour mille : un vieux prix ne vaut plus grand-chose
	int32 InnSure = 500, InnError = 200;
	int32 RiskPerMille = 20;             // ce qu'il croit perdre en route, avant son caractere
	int32 MinGain = 600;                 // en deniers de reference : une journee de travail
	int32 HallShare = 800;               // le domaine confie son grain : il garde cette part de la vente
	int32 HallKeepDays = 200;            // et n'en confie que ce qui depasse tant de jours de vivres
	int32 SellDays = 28;                 // apres quoi il laisse le reste au domaine
	int32 RoadM = 300;                   // un camp plus loin que cela ne voit pas la route
	int32 SickWaitDays = 60;
};

/** Ce qu'un marchand croit d'un prix ailleurs. 16 octets, tries par (qui, ville, bien). */
struct FSimPriceBelief
{
	FNpcId     Holder;
	int32      Price = 0;                // ce qu'on y donne pour une unite
	int32      Day = 0;
	uint16     Town = 0;                 // Id de la ville. 16 bits : le monde peut en compter plus de 255
	uint8      Good = 0;                 // position au catalogue ; sauvegarde par nom
	uint8      Sure = 0;                 // de 0 a 250, en 4 pour mille
};
static_assert(sizeof(FSimPriceBelief) == 16, "FSimPriceBelief : 16 octets");

struct FSimJourney                       // World.Journeys, tries par PNJ
{
	FNpcId      Npc;
	FLocationId Cart;
	int32       Town = 0;                // Id de la ville
	FSimTime    Depart = 0, Arrive = 0;  // de l'etape en cours : l'aller, ou le retour
	uint64      StepSeq = 0;             // le prochain evenement ; un autre numero est perime
	int32       PassedM = 0;             // jusqu'ou la route a deja ete jouee
	int32       HallKg = 0;              // le grain confie par le domaine
	int64       HallMoney = 0;           // et ce qu'il lui doit
	int64       Stake = 0;               // ce qu'il a mis lui-meme
	FNpcId      Guards[2];               // des aventuriers
	FGoodIndex  Want;                    // ce qu'il rapporte
	int32       HomeDay = 0;             // Selling : rentre ce jour-la
	EJourneyState State = EJourneyState::Going;
	uint8       bRobbed = 0;
};

struct FSimSickWait { int32 Disease = 0; int32 Day = 0; };   // une maladie tiree au sort, qui attend un vrai voyageur

struct FJourneyStats                     // jamais sauvegarde
{
	int64 Left = 0, Reached = 0, Returned = 0, Stayed = 0, Ambushes = 0, LetPass = 0, Paid = 0, Fought = 0, Robbed = 0, Escaped = 0, Dead = 0;
	int64 OutKg = 0, BackKg = 0, HallKg = 0, HallMoney = 0, Tolls = 0, WetKg = 0, Profit = 0, Losses = 0, SickBrought = 0, SickLost = 0, Ruined = 0;
	FString Story, RobStory;
};

// ---------- Fonctions pures ----------
/** Secondes de route entre deux moments : on ne roule que de jour. */
VOXELAISIMULATIONMODULE_API int64 RoadSeconds(const FJourneyRules& Rules, FSimTime From, FSimTime To);
/** Metres faits a cette heure, sur une route de RoadM. */
VOXELAISIMULATIONMODULE_API int32 JourneyMeters(const FJourneyRules& Rules, FSimTime Depart, FSimTime Arrive, int32 RoadM, FSimTime Now);
VOXELAISIMULATIONMODULE_API FIntPoint PointOnRoad(TConstArrayView<FIntPoint> Road, int32 Meters);

VOXELAISIMULATIONMODULE_API bool  JourneysOn(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API const FSimJourney* FindJourney(const FSimWorld& World, FNpcId Npc);
VOXELAISIMULATIONMODULE_API const FSimJourney* JourneyOfCart(const FSimWorld& World, FLocationId Cart);
/** Sur la route en ce moment ? Rentre, il est au village. */
VOXELAISIMULATIONMODULE_API bool  IsTravelling(const FSimWorld& World, FNpcId Npc);
VOXELAISIMULATIONMODULE_API FIntPoint JourneyPosition(const FSimWorld& World, const FSimJourney& J, FSimTime Now);
VOXELAISIMULATIONMODULE_API FSimActivityChoice JourneyActivity(const FSimWorld& World, const FNpcRecord& R);
VOXELAISIMULATIONMODULE_API void  JourneyTravelEnd(FSimWorld& World, FNpcId Npc);
VOXELAISIMULATIONMODULE_API void  ExecuteJourneyStep(FSimWorld& World, FNpcId Npc, uint64 Seq);
VOXELAISIMULATIONMODULE_API void  JourneyVillageDay(FSimWorld& World);
/** Le premier malade d'une epidemie : un voyageur rentre depuis moins de Days jours. Invalide : personne, il faut attendre. */
VOXELAISIMULATIONMODULE_API FNpcId TravellerBack(const FSimWorld& World, int32 Days);
/** Faux s'il ne part pas : rien a y gagner, ou les gues sont coupes. */
VOXELAISIMULATIONMODULE_API bool  StartJourney(FSimWorld& World, FNpcId Npc);
/** Une lettre a porter : il va a cette ville et revient, sans rien vendre. */
VOXELAISIMULATIONMODULE_API bool  SendWalker(FSimWorld& World, FNpcId Npc, int32 Town);
VOXELAISIMULATIONMODULE_API FString DescribeJourneys(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API bool    ValidateJourneys(const FSimWorld& World, FString& OutError);
VOXELAISIMULATIONMODULE_API void    SerializeJourneyBlock(FArchive& Ar, FSimWorld& World);
