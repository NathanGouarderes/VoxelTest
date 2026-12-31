#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"
#include "Sim/SimPlaces.h"
#include "Sim/SimMind.h"

struct FSimWorld;
struct FSimDate;

// =====================================================================
//  Le pays (phase 10C) : une fiche de regles, lue dans Content/SimCatalog/Countries.json.
//  Une ville sauvegarde le NOM de son pays, jamais son rang : on peut ajouter ou deplacer une fiche.
// =====================================================================
/** Qui gouverne. Aucun autre fichier ne doit ecrire « si royaume » : on demande WhoDecides. */
enum class ERegime : uint8 { Kingdom = 0, Council = 1, Theocracy = 2, Clans = 3, Count };
enum class EMatter : uint8 { Sovereign = 0, LandAndTax = 1, HighJustice = 2, Mayor = 3, LocalLaw = 4, Count };
enum class ERole : uint8
{
	Heir = 0,                            // l'heritier du precedent
	Notables = 1,                        // leur vote, tous les six ans
	Clergy = 2,
	Elders = 3,                          // les anciens ; un defi est possible
	Lord = 4,
	Council = 5,
	FamilyHeads = 6,
	Judges = 7,                          // nommes par le conseil
	Assembly = 8,                        // le village reuni
	Count
};
/** Le tableau des quatre regimes (document, section 11.1). Des donnees, pas du code. */
VOXELAISIMULATIONMODULE_API ERole WhoDecides(ERegime Regime, EMatter Matter);
VOXELAISIMULATIONMODULE_API const TCHAR* RegimeName(ERegime Regime);
VOXELAISIMULATIONMODULE_API const TCHAR* RoleName(ERole Role);

struct FCountryDef
{
	ERegime Regime = ERegime::Kingdom;
	FName   Id;
	FString Name = TEXT("Pays");
	FString Money = TEXT("deniers");
	bool    bSchoolForAll = false;       // WinterForAll, sinon FamilyChoice
	bool    bAdventurerGuild = false;
	int32   Rent = 83;                   // champart, pour mille de la moisson
	int32   MarketTax = 20;              // de chaque vente sur la place
	int32   Mill = 50;                   // du grain moulu
	int32   Oven = 40;                   // du pain cuit
	int32   HomeTax = 30;                // de la terre et des betes estimees, apres la moisson
	int32   Tithe = 0;                   // 0 jusqu'a la phase 11 : personne pour la recevoir
	int32   UsuryTolerance = 0;          // 0 : interdit fort ; 100 : personne ne s'en soucie
	int32   Toll = 10;                   // peage, pour mille de la charge (10D)
	int32   Measure = 1000;              // le boisseau du pays, pour mille du notre (10D)
	int32   Learning = 50, Tolerance = 50, Law = 50;   // phase 11A : ce pays, de 0 a 100
	int32   MarketDay = 2, RestDay = 6;  // jours de la semaine, 0 a 6
};

/** LA definition d'un pays barbare : ni savoir, ni tolerance. Servitude, mariage et superstition en dependent. */
inline bool IsBarbarous(const FCountryDef& Country) { return Country.Learning < 35 && Country.Tolerance < 35; }

struct FCountryBook { TArray<FCountryDef> List; };

/** Faux et des messages si le fichier est mauvais. Un seul mauvais champ refuse tout : une taxe fausse ne se verrait pas. */
VOXELAISIMULATIONMODULE_API bool ParseCountries(const FString& Json, FCountryBook& Out, TArray<FString>& OutErrors);
/** Le fichier livre. Lu une fois. S'il manque : une seule fiche, les regles d'avant. */
VOXELAISIMULATIONMODULE_API TSharedPtr<const FCountryBook> LoadDefaultCountries();
/** Des zones d'un seul tenant : des bandes, dont la graine choisit la direction et l'ordre.
 *  bRealm faux : la carte d'avant la phase 11B, deux pays, et l'origine toujours dans le second. */
VOXELAISIMULATIONMODULE_API int32 CountryOfTown(const FCountryBook& Book, uint64 WorldSeed, FIntPoint TownMeters, bool bRealm = true);

// =====================================================================
//  La monnaie. Elle se cree (metal frappe) et se perd (bijoux, accidents). Le reste circule.
//  InitialMoneyTotal suit : l'invariant « pas un denier cree ni perdu » reste vrai, et chaque exception est comptee ici.
// =====================================================================
struct FSimMint
{
	int64 Minted = 0;                    // frappe avec du metal extrait
	int64 FromDungeons = 0;              // 0 tant qu'il n'y a pas de donjon (IMoneySource)
	int64 Lost = 0;                      // fondu en bijoux, noye dans une crue
};

/** Une autre source d'argent, plus tard : les donjons. Aucune mise en oeuvre ici. */
class IMoneySource
{
public:
	virtual ~IMoneySource() = default;
	virtual int64 TakeMoney(int64 Wanted) = 0;
};

struct FSimHoard                         // 28 octets : un tresor dans le sol, a un vrai endroit
{
	FNpcId Owner;
	int32  Money = 0;
	int32  MeterX = 0, MeterY = 0;
	int32  Day = 0;
	FNpcId Told;                         // a qui il l'a dit. Personne, le plus souvent
	uint8  bLost = 0;                    // mort sans l'avoir dit : il reste la
	uint8  Pad[3] = {};
};

struct FMintRules
{
	bool  bEnabled = true;
	int32 OrePerThousand = 400;          // sur mille journees de mine, celles qui donnent une pierre d'argent
	int32 DeniersPerOre = 5000;          // avec les bijoux ci-dessous : l'apport vaut une a deux fois la perte
	int32 JewelPerMilleYear = 4;         // un tres riche fait fondre cette part de sa bourse, une fois l'an
	int32 JewelFromMouths = 4;           // tres riche : tant de fois la bourse ordinaire par bouche
	int32 HoardPerMille = 150;           // la part de sa bourse qu'il enterre
	int32 HoardChance = 30;              // par mois, pour mille, avant son caractere
	int32 HoardMax = 40000;
	int32 LevelStepYear = 20;            // la valeur ordinaire ne bouge pas plus vite, pour mille et par an
};

struct FMintStats { int32 Buried = 0, DugUp = 0, LostHoards = 0, FoundByPlayers = 0; FString Story; };

VOXELAISIMULATIONMODULE_API const FCountryDef& CountryOf(const FSimWorld& World);
/** Pose les regles du pays sur celles du monde. A la creation, et apres un chargement. */
VOXELAISIMULATIONMODULE_API void ApplyCountry(FSimWorld& World);
VOXELAISIMULATIONMODULE_API void MintVillageDay(FSimWorld& World, const FSimDate& Date);
/** Une journee de mine finie : parfois une pierre d'argent, qui va au seigneur. */
VOXELAISIMULATIONMODULE_API void MintOreFound(FSimWorld& World, FNpcId Miner, FLocationId Mine);
VOXELAISIMULATIONMODULE_API void MintAdd(FSimWorld& World, FSimLocation& To, int64 Deniers);
VOXELAISIMULATIONMODULE_API void MintLose(FSimWorld& World, FSimLocation& From, int64 Deniers);
VOXELAISIMULATIONMODULE_API void HoardOnDeath(FSimWorld& World, FNpcId Dead);
/** Un trou creuse par un joueur : ce qu'il trouve entre dans SA bourse. Appele par le serveur. */
VOXELAISIMULATIONMODULE_API int64 DigUpHoards(FSimWorld& World, FNpcId Player, FIntPoint CenterMeters, int32 RadiusMeters);
VOXELAISIMULATIONMODULE_API int64 HoardedMoney(const FSimWorld& World);
/** L'argent, sans ce qui a ete frappe ni ce qui a ete perdu : ce nombre-la ne bouge JAMAIS. */
VOXELAISIMULATIONMODULE_API int64 MoneyWithoutMint(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API FString DescribeMint(const FSimWorld& World);

// =====================================================================
//  L'ecole : de decembre a fevrier, trois heures par jour, cinq jours par semaine, de 7 a 12 ans.
// =====================================================================
struct FSchoolRules
{
	bool  bEnabled = true;
	int32 MinAge = 7, MaxAge = 12;
	int32 PupilsPerTeacher = 30;
	int32 FromMinute = 8 * 60, ToMinute = 10 * 60, Minutes = 180;
	int32 WinterDays = 60;               // un hiver complet : de quoi gagner GainPerWinter
	int32 GainPerWinter = 12;
	int32 ReadFrom = 40, CountFrom = 70;
	int32 FeePerDay = 30;                // au choix des familles, on paie
	int32 TraitGap = 10;                 // le caractere du maitre ne deteint que si l'ecart depasse cela
	int32 BeliefsPerWinter = 2;
};

struct FSimPupil                         // 12 octets, tries par PNJ. Garde toute la vie : il sait lire
{
	FNpcId Npc;
	uint16 Tenths = 0;                   // savoir, en dixiemes : 0 a 1000
	uint8  WinterDays = 0;               // jours de classe cet hiver
	uint8  bGoes = 0;                    // inscrit cet hiver
	uint8  Told = 0;                     // croyances recues du maitre cet hiver
	uint8  LastDay = 0;                  // le dernier jour de classe, modulo 256
	uint8  Pad[2] = {};
};
static_assert(sizeof(FSimPupil) == 12, "FSimPupil : 12 octets");

struct FSchoolStats { int64 Days = 0, Fees = 0; int32 Enrolled = 0, Refused = 0, Beliefs = 0, FalseBeliefs = 0; FString Story; };

VOXELAISIMULATIONMODULE_API int32 LettersOf(const FSimWorld& World, FNpcId Npc);   // 0 a 100
VOXELAISIMULATIONMODULE_API bool  IsSchoolDay(const FSimWorld& World, int64 Day);
VOXELAISIMULATIONMODULE_API bool  GoesToSchool(const FSimWorld& World, FNpcId Npc);
VOXELAISIMULATIONMODULE_API void  SchoolVillageDay(FSimWorld& World, const FSimDate& Date);
VOXELAISIMULATIONMODULE_API void  AddSchoolOptions(const FSimWorld& World, const FNpcRecord& Record, FActivityOptions& Options);
VOXELAISIMULATIONMODULE_API void  SchoolLessonEnd(FSimWorld& World, FNpcId Pupil, int32 Minutes);
VOXELAISIMULATIONMODULE_API FString DescribeSchool(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API bool  ValidateCountry(const FSimWorld& World, FString& OutError);
VOXELAISIMULATIONMODULE_API void  SerializeCountryBlock(FArchive& Ar, FSimWorld& World);
