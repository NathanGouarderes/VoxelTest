#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"

struct FSimWorld;
struct FSimLocation;
struct FSimDate;
struct FSimRecipeDef;

// =====================================================================
//  Le metier (phase 10A, sections 5.2, 5.4, 6, 8.1 et 9)
//
//  - Le savoir-faire : des minutes de travail, par personne et par metier. Il rend plus rapide, vite au debut, presque plus ensuite.
//  - La qualite : quatre niveaux. Elle vient de la main, de l'outil, de la matiere et d'un peu de chance.
//  - Changer de metier : rare. On n'y pense que dans trois cas, et on ne voit que ce que l'on voit chez les gens que l'on connait.
//  - Ouvrir un atelier chez soi, avec l'accord du village.
//  - Le projet d'epargne d'un foyer, choisi par ses valeurs.
//  - Les petites fonctions : fossoyeur, bourreau, crieur. Et le guerisseur, qui ne peut pas etre partout.
// =====================================================================

enum class EQuality : uint8 { Common = 0, Poor = 1, Good = 2, Excellent = 3, Count };   // SAUVEGARDE. Common = 0 : une vieille sauvegarde n'a que de l'ordinaire

struct FQualityDef { int32 LifePerMille = 1000; int32 PricePerMille = 1000; int32 ToolBonus = 0; };

// Les sommes sont en deniers de reference : une journee de travail en vaut 600 (Economy.TownWagePerDay), avant PriceLevel.
struct FTradeRules
{
	bool bEnabled = true;                // coupe aussi quand FCraftRules l'est
	// --- Le savoir-faire ---
	int32 MinutesPerYear = 100000;       // une annee de metier : environ 210 journees pleines
	int32 GainPerMille = 150, HalfYears = 5;   // vitesse = 1000 + 150 x A / (A + 5)
	int32 LateStart = 700, LateYearly = 100;   // un adulte qui change : 700, puis +100 par an
	// --- La qualite ---
	int32 GoodFrom = 1150, ExcellentFrom = 1235, PoorBelow = 960;
	int32 Luck = 100, Stuff = 30;
	FQualityDef Quality[(int32)EQuality::Count] = { { 1000, 1000, 0 }, { 700, 600, -50 }, { 1300, 1400, 30 }, { 1700, 2200, 40 } };
	// --- Changer de metier ---
	int32 WeightIncome = 400, WeightPrestige = 150, WeightTaste = 300, WeightBody = 150, MaxCaution = 300;
	int32 MustBeat = 1300;               // le nouveau doit valoir 1,3 fois l'ancien
	int32 BadSeasons = 2;
	int32 PoorPerMouth = 1800;           // perdre de l'argent n'inquiete qu'en dessous de trois journees par bouche
	int32 OfferPerMille = 60;            // par saison : une place se libere chez quelqu'un qu'il connait, et il y pense
	int32 InjuredBelow = 700;
	int32 Samples = 6;
	int32 LostSkillShare = 8;            // la vitesse perdue, divisee par ceci : c'est le cout du savoir-faire
	int32 CostPerYearOver20 = 2;
	int32 FamilyCost = 30;
	int32 MinAge = 20, MaxAge = 50;
	// --- L'atelier ---
	int32 ShopYears = 5, ShopCost = 9000, ShopIdleDays = 365;   // quinze journees pour s'installer, et autant pour la premiere caisse
	int32 MaxShopsPerJob = 3;
	// --- L'epargne ---
	int32 SaveFromPerMouth = 4800;       // par bouche : huit journees, soit de quoi remplacer habits et chaussures. Au-dela, c'est du surplus
	int32 SpendPerMille = 100;           // un don, une fete : la part du surplus
	// --- Les petites fonctions et le guerisseur ---
	int32 OfficePayDays = 5;             // par mois, en journees payees par la halle
	int32 HealerVisits = 6;
	int32 HealerCarePerMille = 1500;
	int32 HealerExposePerMille = 1000;   // il attrape les maladies comme n'importe quel visiteur
	int32 HealerBirthPerMille = 750;     // il y a un guerisseur valide : la mere risque un quart de moins
	int32 HealerFee = 200;               // en valeur de reference, par visite. Pauvre : une portion de nourriture
};

// Le projet d'un foyer. Valeurs SAUVEGARDEES : ajouter avant Count.
enum class ESaving : uint8 { None = 0, Reserve, Beast, Land, Workshop, Dowry, Gift, School, Feast, Treasure, Count };

// Un foyer et son argent, d'une saison a l'autre. 16 octets, tries par maison.
struct FSimHousePlan
{
	FLocationId Home;
	int32       Purse = 0;               // la bourse au dernier changement de saison
	int32       SinceDay = 0;            // le projet date de ce jour
	ESaving     Saving = ESaving::None;
	uint8       BadSeasons = 0;          // saisons de suite avec faim, ou avec une bourse en baisse
	uint8       Reason = 0;              // ESimValue + 1 de la valeur qui a decide ; 0 : la prudence ou un besoin
	uint8       Pad = 0;
};
static_assert(sizeof(FSimHousePlan) == 16, "FSimHousePlan : 16 octets");

// Un atelier ouvert chez soi. 16 octets.
struct FSimShop
{
	FLocationId Place;
	FNpcId      Owner;                   // invalide : ferme, le lieu attend un repreneur
	int32       SinceDay = 0;
	int32       LastGainDay = 0;
};
static_assert(sizeof(FSimShop) == 16, "FSimShop : 16 octets");

enum class ETownDuty : uint8 { Gravedigger = 0, Executioner = 1, Crier = 2, HealerDay = 3 };   // HealerDay : les visites d'un guerisseur ce jour-la

struct FSimTownDuty
{
	FNpcId  Holder;
	int32   Day = 0;
	ETownDuty Kind = ETownDuty::Gravedigger;
	uint8   Count = 0;
	uint16  Pad = 0;
};
static_assert(sizeof(FSimTownDuty) == 12, "FSimTownDuty : 12 octets");

enum class ETradeCause : uint8 { None = 0, Hardship = 1, Injury = 2, Offer = 3 };

// Un changement de metier, avec ses quatre termes : une histoire a raconter.
struct FSimTradeChange
{
	FNpcId Npc;
	int32  Day = 0;
	uint8  From = 0, To = 0;             // indices de World.Jobs
	ETradeCause Cause = ETradeCause::None;
	int16  Old = 0, New = 0, Cost = 0;
	int16  Income = 0, Prestige = 0, Taste = 0, Body = 0, Risk = 0;
};

struct FTradeStats
{
	int32 Changes = 0, ByCause[4] = {}, Thought = 0, ShopsOpened = 0, ShopsClosed = 0, ShopsRefused = 0, HealerVisits = 0, HealerPaid = 0, HealerFed = 0, Gifts = 0, Feasts = 0;
	int64 AdultDays = 0;
	int32 Made[(int32)EQuality::Count] = {};
	int32 Saving[(int32)ESaving::Count] = {};
	TArray<FSimTradeChange> Log;         // les vingt premiers
};

VOXELAISIMULATIONMODULE_API bool  TradeOn(const FSimWorld& World);

// ---------- Le savoir-faire ----------
VOXELAISIMULATIONMODULE_API int32 TradeSpeed(const FTradeRules& Rules, int64 Minutes, bool bLate);
VOXELAISIMULATIONMODULE_API int32 TradeSpeedOf(const FSimWorld& World, const FNpcRecord& R);           // dans son metier. 1000 si la phase est coupee
/** Le savoir-faire aux champs : celui du paysan ; 1000 pour les autres. La simulation et la vue du joueur lisent le meme. */
VOXELAISIMULATIONMODULE_API int32 FieldSkillPerMille(const FSimWorld& World, const FNpcRecord& R);
VOXELAISIMULATIONMODULE_API int32 TradeYears(const FSimWorld& World, const FNpcRecord& R, FJobId Job);
VOXELAISIMULATIONMODULE_API void  TradePractice(FSimWorld& World, FNpcRecord& R, int32 Minutes);
/** Les adultes du depart ont deja exerce : leurs annees viennent de leur age. Une seule fois. */
VOXELAISIMULATIONMODULE_API void  SeedTrades(FSimWorld& World);

// ---------- La qualite ----------
VOXELAISIMULATIONMODULE_API EQuality QualityFromNote(const FTradeRules& Rules, int32 Note);
/** La qualite de cette piece. Toujours Common pour ce qui se vend en vrac. */
VOXELAISIMULATIONMODULE_API EQuality CraftQuality(FSimWorld& World, const FSimLocation& Shop, const FNpcRecord& Maker, const FSimRecipeDef& Recipe, FGoodIndex Good);
/** Prix moyen, en pour mille, des Quantity premieres unites de cette marchandise ici : celles que Move prendrait. */
VOXELAISIMULATIONMODULE_API int32 QualityPricePerMille(const FSimWorld& World, const FSimLocation& Location, FGoodIndex Good, int32 Quantity);
VOXELAISIMULATIONMODULE_API const TCHAR* QualityName(EQuality Quality);

// ---------- Metier, atelier, epargne ----------
VOXELAISIMULATIONMODULE_API const FSimShop* FindShopOf(const FSimWorld& World, const FNpcRecord& R);   // le sien, ou celui de sa maison
VOXELAISIMULATIONMODULE_API const FSimHousePlan* FindHousePlan(const FSimWorld& World, FLocationId Home);
VOXELAISIMULATIONMODULE_API void  TradeShopGain(FSimWorld& World, FLocationId Shop);
VOXELAISIMULATIONMODULE_API void  TradeVillageDay(FSimWorld& World, const FSimDate& Date);
/** Un guerisseur peut-il encore faire une visite aujourd'hui ? Vrai pour les autres. */
VOXELAISIMULATIONMODULE_API bool  HealerCanVisit(const FSimWorld& World, const FNpcRecord& R);
VOXELAISIMULATIONMODULE_API bool  IsHealer(const FSimWorld& World, const FNpcRecord& R);
/** La visite : comptee, et payee par la maison du malade, en argent ou en nourriture. */
VOXELAISIMULATIONMODULE_API void  NoteHealerVisit(FSimWorld& World, const FNpcRecord& R, FLocationId PatientHome);
/** Un guerisseur debout dans le village ? */
VOXELAISIMULATIONMODULE_API bool  HasHealer(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API FNpcId DutyHolder(const FSimWorld& World, ETownDuty Kind);

VOXELAISIMULATIONMODULE_API const TCHAR* SavingName(ESaving Saving);
VOXELAISIMULATIONMODULE_API FString DescribeTrades(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API FString FormatTradeSheet(const FSimWorld& World, FNpcId Id);
VOXELAISIMULATIONMODULE_API bool  ValidateTrades(const FSimWorld& World, FString& OutError);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimHousePlan& P);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimShop& S);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimTownDuty& O);
