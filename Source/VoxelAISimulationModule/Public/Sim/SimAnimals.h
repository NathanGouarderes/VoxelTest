#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"

struct FSimWorld;
struct FSimLocation;
struct FSimDate;

// =====================================================================
//  Les betes (phase 10A, section 7)
//
//  Une GROSSE bete (boeuf, vache, cheval) a deux ecritures :
//    - la ligne de stock dit COMBIEN il y en a : le labour, la halle et le boucher s'en servent ;
//    - la fiche FSimAnimal dit LAQUELLE : son age, son sexe, sa sante.
//  Deux ecritures finissent toujours par se contredire si chacun peut en changer une seule. Ici, personne ne le peut :
//  SimStock (Add, Move, Consume, Destroy) appelle ce fichier des que la marchandise est une bete. ValidateAnimals recompte.
//
//  Les PETITES betes (moutons, porcs, poules) sont seulement comptees, par maison.
//
//  Une naissance : la jeune bete a une fiche, mais n'entre dans le stock qu'adulte. On ne laboure pas avec un veau.
// =====================================================================

// Place dans FAnimalRules::Species. SAUVEGARDE : ne jamais renumeroter.
namespace EBeast { constexpr uint8 Ox = 0, Cow = 1, Horse = 2, Sheep = 3, Pig = 4, Hen = 5; }
enum class EBeastState : uint8 { Young = 0, Adult = 1 };

// Une grosse bete. 16 octets, triees par numero.
struct FSimAnimal
{
	uint32      Id = 0;
	FLocationId Home;
	int32       BirthDay = 0;            // jours depuis l'an 0
	uint8       Species = 0;
	uint8       Sex = 0;                 // 0 = femelle, 1 = male
	uint8       Health = 100;
	uint8       State = (uint8)EBeastState::Adult;
};
static_assert(sizeof(FSimAnimal) == 16, "FSimAnimal : 16 octets");

// Les petites betes d'une maison, pour une espece. 12 octets, triees par maison puis par espece.
struct FSimFlock
{
	FLocationId Home;
	uint16 Adults = 0;
	uint16 Young = 0;
	uint8  Species = 0;
	uint8  Health = 100;
	uint16 Carry = 0;                    // fractions de naissances, en pour mille
};
static_assert(sizeof(FSimFlock) == 12, "FSimFlock : 12 octets");

// Une espece. Des DONNEES : en ajouter une a la fin du tableau ne demande aucun code.
struct FSpeciesDef
{
	FName Name;
	FName Good;                          // marchandise du catalogue. Vide : une petite bete, seulement comptee
	bool  bDomestic = true;              // faux : sauvage (plus tard), jamais dans une maison
	int32 WeightKg = 0;
	int32 WinterFoodDg = 0;              // fourrage par jour d'hiver, en centaines de grammes
	int32 SummerFoodDg = 0;              // herbe par jour
	int32 BirthPerMille = 0;             // petits par femelle (petites betes : par adulte) et par an
	int32 MaleSpecies = INDEX_NONE;      // ce que devient un petit male : le veau d'une vache fait un boeuf
	int32 MatureDays = 730;
	int32 LifeYears = 15;
	int32 MeatPortions = 0;
	int32 Hides = 0;
	int32 WoolPerYear = 0;
	int32 CheesePerMonth = 0;            // par femelle, a la belle saison
	int32 EggsPerMonth = 0;
	int32 SpeedPerMille = 1000;          // attelee, par rapport a un homme a pied
	int32 Keep = 0;                      // adultes qu'une maison garde au plus en entrant dans l'hiver
	int32 StartPerMille = 0;             // part des foyers paysans qui en ont au depart
	int32 StartCount = 0;
};

struct FAnimalRules
{
	bool bEnabled = true;                // coupe aussi quand FCraftRules l'est
	TArray<FSpeciesDef> Species;
	VOXELAISIMULATIONMODULE_API FAnimalRules();
	int32 BreederFlock = 40;             // un eleveur garde un vrai troupeau. A 15, plus de la moitie des foyers manquaient d'habits
	int32 LandlessHensPerMille = 500;
	// --- Le fourrage ---
	int32 StrawPerMilleGrain = 1000;     // un kilo de paille par kilo de grain battu
	int32 StrawMaxPerMille = 500;        // la paille nourrit mal : la moitie de la ration au plus
	int32 OatsWorthPerMille = 2000;      // un kilo d'avoine remplace deux kilos de foin
	int32 HayPerHa = 1500;               // [P]
	int32 GrassPerHa = 3000;             // ce que les communaux donnent a paitre d'avril a octobre [P]
	int32 FallowGrassPerHa = 1000;
	int32 MeadowPerMille = 300;          // part des communaux que l'on fauche
	int32 CommonsRadiusM = 1500;         // autour de la halle
	int32 HayFirstDay = 152, HayLastDay = 190;   // juin et debut juillet, avant la moisson
	int32 HayMinutesPerHa = 2400;
	int32 HayUrgency = 550;
	int32 HayMarginPerMille = 1100;
	// --- La sante ---
	int32 StarveHealthMonth = 60;        // un mois sans rien : 60 points sur 100
	int32 RecoverMonth = 20;
	int32 OvergrazedHealth = 20;
	// --- L'automne ---
	int32 CullFloorPerMille = 500;       // le plus temeraire parie encore avec la moitie du foin
	int32 CullCautionPerMille = 400;     // le plus prudent tue des qu'il en manque un dixieme
	int32 SaltPerPortions = 20;
	int32 PlaguePerMille = 30;           // par an
	int32 PlagueKillsPerMille = 250;
	int32 SaltCarried = 5;               // sel pour 100 bouches, apporte par les colporteurs. PROVISOIRE : la phase 10D le fera venir par la route
};

// Les communaux, mesures une fois par an. ETAT sauvegarde.
struct FSimCommons
{
	int32 AreaHa = 0;
	int32 HayLeftKg = 0;                 // foin encore sur pied
	int32 LoadPerMille = 0;              // besoin / herbe
	int32 Year = -1;
};

struct FAnimalStats
{
	int32 Births = 0, OldAge = 0, Starved = 0, Plague = 0, Culled = 0, FlockCulled = 0, FlockStarved = 0, ShortHomes = 0, Bets = 0, WorstLoad = 0;
	int64 HayCutKg = 0, FodderEatenKg = 0, MissingKg = 0;
	// Un foyer qui a parie et perdu : une histoire a raconter.
	FLocationId StoryHome;
	int32 StoryDay = 0, StoryHave = 0, StoryNeed = 0, StoryDead = 0;
};

VOXELAISIMULATIONMODULE_API bool AnimalsOn(const FSimWorld& World);
/** L'espece de cette marchandise. INDEX_NONE : pas une bete, ou les betes sont coupees. */
VOXELAISIMULATIONMODULE_API int32 BeastOf(const FSimWorld& World, FGoodIndex Good);

// Le seul chemin. SimStock s'en charge : personne d'autre n'a a appeler ces trois fonctions.
namespace SimAnimals
{
	VOXELAISIMULATIONMODULE_API void Add(FSimWorld& World, FLocationId Home, int32 Species, int32 Count, int32 AgeDays);
	VOXELAISIMULATIONMODULE_API void Remove(FSimWorld& World, FLocationId Home, int32 Species, int32 Count);
	VOXELAISIMULATIONMODULE_API void MoveHome(FSimWorld& World, FLocationId From, FLocationId To, int32 Species, int32 Count);
}

VOXELAISIMULATIONMODULE_API int32 FlockCount(const FSimWorld& World, FLocationId Home, int32 Species);
/** Les betes de depart, et celles d'une vieille sauvegarde qui n'avait que des lignes de stock. */
VOXELAISIMULATIONMODULE_API void  SeedAnimals(FSimWorld& World);
/** Recompte les rations de chaque maison (derive). */
VOXELAISIMULATIONMODULE_API void  RebuildHerds(FSimWorld& World);
VOXELAISIMULATIONMODULE_API void  AnimalVillageDay(FSimWorld& World, const FSimDate& Date);
/** Fourrage que ce foyer donnera d'ici la fin de l'hiver, en kg. */
VOXELAISIMULATIONMODULE_API int32 WinterFodderKg(const FSimWorld& World, FLocationId Home);
/** Foin qu'il lui reste a faucher ou a acheter, la paille deduite. */
VOXELAISIMULATIONMODULE_API int32 HayMissingKg(const FSimWorld& World, const FSimLocation& Home);
/** Ce que ces betes donnent de fumier, en « betes de trait ». */
VOXELAISIMULATIONMODULE_API int32 ManureBeasts(const FSimWorld& World, const FSimLocation& Home);
VOXELAISIMULATIONMODULE_API FString DescribeAnimals(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API bool  ValidateAnimals(const FSimWorld& World, FString& OutError);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimAnimal& A);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimFlock& F);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimCommons& C);

// ---------- Pour l'affichage, plus tard ----------
struct FAnimalView
{
	uint32    Id = 0;
	uint8     Species = 0;
	bool      bYoung = false;
	FIntPoint Meters = FIntPoint::ZeroValue;
};

class IAnimalView
{
public:
	virtual ~IAnimalView() = default;
	virtual void ShowAnimals(const TArray<FAnimalView>& Animals) = 0;
};

/** Ou se tient cette bete : au pre le jour a la belle saison, sinon chez elle. Calcule, jamais garde. */
VOXELAISIMULATIONMODULE_API FIntPoint AnimalPosition(const FSimWorld& World, const FSimAnimal& Animal);
