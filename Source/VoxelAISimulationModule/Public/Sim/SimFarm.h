#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"       // FLocationId, FSimTime, ENpcActivity
#include "Catalog/SimCatalog.h"  // FGoodIndex, FRecipeIndex
#include "Sim/SimWeather.h"

struct FSimWorld;
struct FSimParcel;
struct FSimLocation;

// =====================================================================
//  L'ANNEE AGRICOLE (roadmap PNJ, phase 2)
//
//  Le champ d'un foyer est coupe en trois SOLES (bandes). Chacune passe par la meme suite de 14 etapes, en trois ans :
//     cereale d'hiver (fumure, labour, hersage, semis, desherbage, moisson, glanage)
//     culture de printemps (labour, hersage, semis, desherbage, moisson, glanage)
//     jachere (repos, jusqu'a la fumure de l'ete suivant).
//  Les trois soles sont decalees d'un an : chaque annee, une sole se repose. Le BATTAGE est a part : les gerbes
//  attendent au sec et se battent quand on a le temps, surtout l'hiver.
//
//  Chaque etape a des dates. Hors de ses dates, elle n'existe pas ; a la fin de ses dates, ce qui n'est pas fait est perdu.
//  Personne n'est oblige de travailler : une etape en retard devient URGENTE, donc plus interessante que le reste (SimUtility).
//
//  Un evenement par jour et par village (VillageDay, a 3 h) applique la meteo et ferme les etapes. Pas de tick.
// =====================================================================

// Ce qui pousse. Valeurs SAUVEGARDEES : ajouter avant Count.
enum class ECrop : uint8
{
	None    = 0,
	Wheat   = 1,
	Rye     = 2,
	Oats    = 3,
	Legumes = 4,
	Count
};

// Les gestes. L'ordre est celui de FFarmRules::Steps ; chacun est une recette du catalogue (nom, duree, outils).
enum class EFarmStep : uint8
{
	Manure = 0,
	Plough,
	Harrow,
	Sow,
	Weed,
	Harvest,
	Glean,
	Thresh,
	Rest,          // aucun geste : la jachere passe l'hiver. Sans cette attente, une sole glanee tot serait fumee le meme ete.
	Clear,         // preparer une terre neuve : retourner la prairie, defricher, batir les terrasses (SimTenure.h). Hors calendrier.
	Hay,           // phase 10A : la fenaison, sur les communaux. Hors des soles : le foyer fauche ce que ses betes mangeront.
	Count
};

// Ce qui abime une recolte sur pied. Compte a part : en phase 4, un foyer retiendra DE QUOI sa terre souffre.
enum class ECropLoss : uint8
{
	Frost = 0,
	Drought,
	Hail,
	Flood,
	Count
};

// Une sole. 24 octets, trois par champ. ETAT sauvegarde, sauf QualityPerMille.
struct FSimSole
{
	ECrop  Crop = ECrop::None;           // ce qui est seme
	uint8  Stage = 0;                    // etape en cours : indice dans FFarmRules::Year
	ECrop  SheafCrop = ECrop::None;      // de quoi sont les gerbes
	uint16 Done = 0;                     // travail de l'etape deja fait, 0 a 1000
	uint16 Soil = 1000;                  // force de la terre : baisse a chaque recolte, remonte en jachere et avec le fumier
	uint16 Sown = 0;                     // part de la sole semee (puis : moissonnee)
	uint16 Care = 1000;                  // soin : labour, hersage et desherbage plus ou moins complets
	uint16 SheafKg = 0;                  // grain encore en gerbes
	uint16 Loss[(int32)ECropLoss::Count] = {};   // part perdue, 0 a 1000, par cause
	uint16 QualityPerMille = 0;          // DERIVE : qualite du sol de cette bande, crateres compris
};
static_assert(sizeof(FSimSole) == 24, "FSimSole : 24 octets prevus, 72 par champ");

// ---------- Reglages. Configuration : non sauvegardee ----------
struct FCropRule
{
	FName Good;                          // marchandise du catalogue
	bool  bWinter = false;               // semee a l'automne
	int32 YieldPerHectare = 0;           // kg sur une terre parfaite, reposee, bien travaillee, sans accident
	int32 PoorSoilPerMille = 0;          // part du rendement qui ne depend PAS de la qualite : le seigle se contente de peu
	int32 SeedPerHectare = 0;            // kg
	int32 SoilUsePerMille = 0;           // ce que la recolte prend a la terre. Negatif : les pois l'enrichissent
	int32 FrostPerMille = 1000;          // sensibilite, 1000 = le ble
	int32 DroughtPerMille = 1000;
};

struct FFarmStepRule
{
	FName Recipe;                        // recette du catalogue : outils et geste
	int32 MinutesPerHectare = 0;         // avec tous les outils. Battage : minutes pour 100 kg
	int32 StakePerMille = 1000;          // ce qu'on perd a ne pas le faire : semer et moissonner passent avant fumer
};

struct FFarmStageRule
{
	EFarmStep Step = EFarmStep::Manure;
	bool      bWinter = false;           // appartient a la cereale d'hiver ou a la culture de printemps
	int32     Begin = 0;                 // jours de l'annee, 0 = 1er janvier, bornes comprises
	int32     End = 0;
};

struct FFarmRules
{
	static constexpr int32 NumSoles = 3;
	static constexpr int32 NumStages = 14;
	static constexpr int32 FirstSpringStage = 7;

	// Rendements choisis pour que le foyer moyen nourrisse aussi les artisans (voir le banc d'essai sur 20 ans).
	FCropRule Crops[(int32)ECrop::Count] = {
		{ },
		{ TEXT("Ble"),     true,  3000,   0, 150,  180, 1000, 1000 },
		{ TEXT("Seigle"),  true,  2300, 300, 140,  150,  400,  600 },
		{ TEXT("Avoine"),  false, 2400, 200, 130,  140, 1000, 1000 },
		{ TEXT("Legumes"), false, 1900, 100, 150,  -40, 1300, 1300 },
	};
	FFarmStepRule Steps[(int32)EFarmStep::Count] = {
		{ TEXT("Fumer"),      2000,  250 },
		{ TEXT("Labourer"),   2600,  800 },    // charrue ET attelage ; sans attelage, deux fois et demie plus long
		{ TEXT("Herser"),     1000,  450 },
		{ TEXT("Semer"),       500, 1000 },
		{ TEXT("Desherber"),  3000,  500 },
		{ TEXT("Moissonner"), 3600, 1000 },
		{ TEXT("Glaner"),     1500,  300 },
		{ TEXT("Battre"),      480,  250 },    // 100 kg de grain par journee de fleau
		{ NAME_None,             0,    0 },    // le repos : aucun geste
		{ TEXT("Defricher"),     0,  600 },    // la duree vient de la parcelle (PrepMinutesLeft) ; urgence fixe : sans lui, pas de recolte
		{ TEXT("Faner"),         0,  550 },    // FAnimalRules
	};
	// La suite des etapes. Les fins de dates sont croissantes dans chaque culture : une etape fermee ne revient pas avant trois ans.
	FFarmStageRule Year[NumStages] = {
		{ EFarmStep::Manure,  true,  152, 243 },   // juin a aout, sur la jachere
		{ EFarmStep::Plough,  true,  152, 273 },
		{ EFarmStep::Harrow,  true,  244, 304 },   // septembre, octobre
		{ EFarmStep::Sow,     true,  258, 319 },   // jusqu'a la mi-novembre
		{ EFarmStep::Weed,    true,   91, 151 },   // avril, mai
		{ EFarmStep::Harvest, true,  191, 243 },   // du 11 juillet a la fin d'aout
		{ EFarmStep::Glean,   true,  191, 258 },
		{ EFarmStep::Plough,  false,  32,  90 },   // fevrier, mars
		{ EFarmStep::Harrow,  false,  46, 105 },
		{ EFarmStep::Sow,     false,  60, 110 },
		{ EFarmStep::Weed,    false, 121, 181 },
		{ EFarmStep::Harvest, false, 213, 263 },   // aout a la mi-septembre
		{ EFarmStep::Glean,   false, 213, 278 },
		{ EFarmStep::Rest,    false, 264,  30 },   // jusqu'a la fin de janvier
	};
	int32 FirstGrainDay = 222;           // vers le 10 aout, le premier grain nouveau est battu : c'est jusque-la qu'il faut tenir
	int32 FirstHarvestDay() const        // le jour ou les premieres faux entrent dans le ble
	{
		int32 Day = FirstGrainDay;
		for (const FFarmStageRule& R : Year) { if (R.Step == EFarmStep::Harvest) { Day = FMath::Min(Day, R.Begin); } }
		return Day;
	}
	int32 PlanDay = 243;                 // le 1er septembre, le foyer choisit ses cultures de l'annee

	// --- La terre ---
	int32 StartSoilPerMille = 760;       // sol deja cultive quand le village apparait
	int32 RestPerMille = 350;            // une jachere rend 35 % de ce qui manque
	int32 ManureGain = 50;               // fumier ordinaire : volaille, litiere, dechets du foyer
	int32 ManureGainPerAnimal = 35;      // et par bete de trait
	int32 MaxManureAnimals = 4;

	// --- Le travail ---
	int32 UnploughedPerMille = 450;      // ce que rend une terre semee sans labour
	int32 UnharrowedPerMille = 850;
	int32 UnweededPerMille = 780;
	int32 MissingToolPerMille = 400;     // un outil qui manque : le travail avance a 40 % de sa vitesse
	int32 FullDayMinutes = 480;          // ce qu'une personne donne par jour : sert a juger du retard
	int32 MinWorkAge = 12;
	int32 MaxWorkAge = 70;
	int32 GleanPerMille = 40;            // les epis que la moisson laisse par terre
	int32 CropHabitPerMille = 100;       // refaire la culture de l'an dernier : +10 %

	// --- L'entraide ---
	int32 HelpMinAge = 14;
	int32 HelpSamples = 8;               // champs regardes par quelqu'un qui cherche a s'employer : jamais tout le village
	int32 HelpUrgency = 350;             // le foyer demande de l'aide quand il est en retard
	int32 HelpGrainPerMille = 100;       // le journalier garde une gerbe sur dix
	// Preter ses bras et son attelage : paye en grain, au prix du jour. Un tarif fixe en argent ruinait les foyers sans boeufs (banc d'essai).
	int32 PloughPayGramsPerHour = 1500;

	// --- Les betes de trait ---
	int32 StartTeamPerMille = 500;       // un foyer paysan sur deux a deux boeufs au depart
	int32 SeedWinterDays = 100;          // on met de cote les semences d'hiver cent jours avant le semis : elles viennent de la moisson d'ete
	int32 SeedSpringDays = 220;          // celles de printemps passent tout l'hiver au grenier : c'est la qu'on est tente de les manger
	int32 SeedBuyDays = 45;              // on en achete s'il en manque quand le semis approche
	int32 CalvesPerMille = 350;          // chance d'un veau par paire et par an
	int32 BarnAnimals = 4;               // au-dela, plus de place a l'etable
	int32 KeepAnimals = 2;               // les betes en trop se vendent
	int32 FeedKgPerMonth = 40;           // avoine, de novembre a mars

	// --- Les accidents ---
	int32 SpringFrostDeciC = -20;        // apres la montee en epi (avril, mai)
	int32 WinterFrostDeciC = -120;
	int32 FrostLossPerDegree = 45;       // pour mille de la recolte, par degre sous le seuil
	int32 SoilWaterMaxMm = 120;          // reserve d'eau du sol
	int32 SoilWaterDryMm = 15;           // en dessous, la plante souffre
	int32 EvaporationTenthMm[12] = { 5, 8, 15, 25, 35, 42, 45, 40, 25, 13, 7, 5 };   // par jour
	int32 DroughtLossPerDay = 6;         // pour mille
};

// Une ligne de bilan par annee : fiche, banc d'essai, et plus tard les souvenirs. ETAT sauvegarde.
struct FSimFarmYear
{
	int32 Year = 0;
	int32 HarvestKg = 0;                 // gerbes rentrees, comptees en grain
	int32 SeedKg = 0;
	int32 LostKg[(int32)ECropLoss::Count] = {};
	int32 StoreLossKg = 0;               // souris et moisissures
	int32 SeedEatenKg = 0;               // semences et fourrage manges par des gens qui avaient faim
	int32 HungryDays = 0;                // reveils le ventre vide, tout le village
	int32 HungerDeaths = 0;
	int32 HelpSessions = 0;              // seances faites chez un autre
	int32 GrainPrice = 0;                // prix du ble a la halle, en deniers le kilo, au dernier jour compte
	int32 Mouths = 0;
	int32 RentKg = 0;                    // la gerbe du seigneur : champart preleve a la moisson
};

// Ce qu'un PNJ peut faire au champ maintenant.
struct FFarmTask
{
	FLocationId  Place;                  // invalide : rien a faire
	EFarmStep    Step = EFarmStep::Thresh;
	FRecipeIndex Recipe;
	int32        Minutes = 0;
	int32        Urgency = 0;            // 0 a 1000 : part du temps restant que ce travail va manger
	bool         bHelp = false;          // chez un autre foyer
	FLocationId  Owner;                  // phase 8 : la maison du foyer a qui est le champ
};

// ---------- Les champs ----------
/** Cellules [Min, Max[ de la sole, en coordonnees du monde. Bandes nord-sud, ou est-ouest si ParcelFlag::RowSoles. */
VOXELAISIMULATIONMODULE_API FIntRect SoleCells(const FSimParcel& Parcel, int32 Sole);
VOXELAISIMULATIONMODULE_API int32 SoleAreaM2(const FSimParcel& Parcel, int32 Sole);
/** Met les trois soles la ou elles en sont a cette date. bAlreadyFarmed faux : une terre neuve, rien n'y pousse encore. */
VOXELAISIMULATIONMODULE_API void  InitParcelSoles(const FSimWorld& World, FSimParcel& Parcel, bool bAlreadyFarmed);
/** Ce que la sole donnerait, en kg de grain, si tout ce qui est seme etait moissonne maintenant. */
VOXELAISIMULATIONMODULE_API int32 SoleYieldKg(const FFarmRules& Rules, const FSimParcel& Parcel, int32 Sole);
/** Grain que ce foyer doit garder pour semer, par culture, en kg. bOnlySoon : seulement le semis qui approche. */
VOXELAISIMULATIONMODULE_API int32 SeedReserveKg(const FSimWorld& World, const FSimParcel& Parcel, ECrop Crop, bool bOnlySoon = false);
/** Avoine que les betes de ce foyer mangeront d'ici la fin de l'hiver, en kg. */
VOXELAISIMULATIONMODULE_API int32 FeedReserveKg(const FSimWorld& World, const FSimLocation& Home);
/** Grain du foyer encore au champ : en gerbes, ou battu et pas rentre. */
VOXELAISIMULATIONMODULE_API int32 FieldGrainKg(const FSimWorld& World, const FSimParcel& Parcel);
VOXELAISIMULATIONMODULE_API int32 DaysToNewGrain(const FFarmRules& Rules, FSimTime Now);

// ---------- Le travail ----------
/** Le travail le plus pressant pour cette personne : chez elle d'abord, sinon chez un voisin qui a besoin d'aide. */
/** Ce que rapporte la journee d'une personne de plus sur ce champ, en deniers. Late : le retard, pour mille. Need : les bras qui manquent. */
VOXELAISIMULATIONMODULE_API int64 FarmDayWorth(const FSimWorld& World, const FSimParcel& Parcel, int32 Hands, int32& Late, int32& Need);
VOXELAISIMULATIONMODULE_API FFarmTask FindFarmTask(const FSimWorld& World, const FNpcRecord& Record);
/** Fin d'une seance au lieu Activity.Location : avance la sole, use les outils, paie l'aide. Faux si le travail n'existait plus. */
VOXELAISIMULATIONMODULE_API bool ApplyFarmWork(FSimWorld& World, const FNpcRecord& Record, FRecipeIndex Recipe, int32 Minutes);
VOXELAISIMULATIONMODULE_API bool FindFarmStep(const FSimWorld& World, FRecipeIndex Recipe, EFarmStep& OutStep);
/** La sole ou ce travail se fait ce jour-la : celle dont la date limite est la plus proche. INDEX_NONE : aucune.
 *  Le meme choix que ApplyFarmWork : la vue des champs (SimFieldView.h) sait ainsi ou le paysan travaille des son arrivee. */
VOXELAISIMULATIONMODULE_API int32 FarmSoleFor(const FSimWorld& World, const FSimParcel& Parcel, EFarmStep Step, int32 DayOfYear);
/** Ce qu'une minute de cette seance fera de la sole, en millioniemes : la formule de ApplyFarmWork, outils compris.
 *  0 pour battre et defricher, qui ne font pas avancer une sole rang par rang. */
VOXELAISIMULATIONMODULE_API int32 FarmWorkRatePerMinute(const FSimWorld& World, const FNpcRecord& Record, FRecipeIndex Recipe,
	const FSimParcel& Parcel, int32 Sole, EFarmStep Step);
/** Ce que les semences du foyer permettent encore de semer sur cette sole, en millioniemes : le semis s'arrete au sac vide. */
VOXELAISIMULATIONMODULE_API int64 FarmSowableMillionths(const FSimWorld& World, const FSimParcel& Parcel, int32 Sole);

// ---------- Le jour du village ----------
/** Meteo, degats, etapes qui se ferment, betes, greniers, gages. Appele une fois par jour, a 3 h. */
VOXELAISIMULATIONMODULE_API void ExecuteVillageDay(FSimWorld& World);
/** Applique la meteo d'un jour aux recoltes sur pied. Separe : les tests y passent le jour de leur choix. */
VOXELAISIMULATIONMODULE_API void ApplyWeatherToCrops(FSimWorld& World, const FSimWeatherDay& Weather);
/** L'eau du sol a la date du monde : on rejoue l'annee qui precede. Debut du jeu. */
VOXELAISIMULATIONMODULE_API int32 ReplaySoilWater(const FSimWorld& World);
/** La ligne de bilan de l'annee en cours, creee au besoin. */
VOXELAISIMULATIONMODULE_API FSimFarmYear& CurrentFarmYear(FSimWorld& World);

// ---------- Debug ----------
VOXELAISIMULATIONMODULE_API const TCHAR* CropName(ECrop Crop);
VOXELAISIMULATIONMODULE_API const TCHAR* FarmStepName(EFarmStep Step);
VOXELAISIMULATIONMODULE_API FString FormatSole(const FSimWorld& World, const FSimParcel& Parcel, int32 Sole);
VOXELAISIMULATIONMODULE_API FString DescribeFarmYears(const FSimWorld& World, int32 MaxYears);

VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimSole& Sole);          // sans QualityPerMille (derive)
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimFarmYear& Year);
