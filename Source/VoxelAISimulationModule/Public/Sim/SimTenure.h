#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"      // FLocationId, FNpcId
#include "Sim/SimLand.h"        // ParcelFlag, ELandUse

struct FSimWorld;
struct FSimParcel;

// =====================================================================
//  CHOISIR ET TENIR UNE TERRE (roadmap PNJ, phase 3)
//
//  La terre est au seigneur. Un foyer paysan la TIENT et lui en doit une part : le champart, une gerbe sur douze
//  prise a la moisson et portee a sa grange (la halle). Aucune piece ne change de main : l'argent reste constant.
//
//  Le foyer choisit sa terre, avec l'accord du village :
//    - quand il n'en a pas (creation, 1er janvier) ;
//    - a chaque debut de saison, et apres un choc (cratere, grosse perte), il se demande s'il ferait mieux ailleurs.
//  Il ne regarde que quelques terres (15 au plus, la sienne comprise), dans la formule de la section 7 :
//      valeur = recolte - risque - prudence x risque - trajet - travail - redevance - changement      (en repas par an)
//  A cette phase, ses croyances sont EXACTES (il lit la vraie terre). En phase 4, il les estimera.
//
//  Le village refuse une terre qui touche une maison, une route, l'eau ou le champ d'un autre. Un bois ne se defriche
//  qu'avec l'accord du seigneur, qui n'en laisse ouvrir que quelques-uns a la fois. Un champ quitte devient FRICHE,
//  puis BOIS apres quelques annees. Une terre neuve demande du travail avant le premier labour (Clear, SimFarm.h) :
//  retourner la prairie, defricher, batir des terrasses sur une pente.
//
//  Deux foyers veulent la meme terre : ils NEGOCIENT (celui qui y tient le plus dedommage l'autre), sinon le village
//  TRANCHE (l'ancien tenant, puis le plus grand besoin, puis un ordre fixe). Le deboute en garde de la rancune.
//  Aucune violence a cette phase.
//
//  Chaque decision garde ses RAISONS : l'option choisie, la seconde, et les deux couts les plus lourds, en codes et en
//  valeurs. La fiche de debug et le LLM lisent les memes donnees.
// =====================================================================

// Les termes de la valeur d'une terre. Valeurs SAUVEGARDEES : ajouter avant Count.
enum class ELandTerm : uint8
{
	None     = 0,
	Harvest  = 1,   // ce que la terre devrait donner, semences deduites
	Risk     = 2,   // ce que gel, secheresse, grele et crues emportent en moyenne
	Prudence = 3,   // ce que la peur du risque ajoute, selon le caractere
	Travel   = 4,   // le temps de marche, pris sur le travail
	Work     = 5,   // le travail d'une terre neuve, compte sur quelques annees
	Rent     = 6,   // le champart
	Change   = 7,   // quitter sa terre : la recolte sur pied, l'attachement
	Count
};

// Ce qu'il est advenu de la decision. Valeurs SAUVEGARDEES : ajouter avant Count.
enum class ELandOutcome : uint8
{
	None      = 0,
	Stay      = 1,   // il garde sa terre
	Take      = 2,   // il n'en avait pas, il en a une
	Move      = 3,   // il quitte la sienne pour une autre
	Yield     = 4,   // il voulait une terre, il l'a cedee contre dedommagement, et n'a rien trouve d'autre
	Lost      = 5,   // le village l'a donnee a un autre, et il n'a rien trouve d'autre
	Refused   = 6,   // le seigneur n'a pas permis de defricher, et il n'a rien trouve d'autre
	NoLand    = 7,   // rien d'acceptable a portee
	Count
};

// Pourquoi il s'est pose la question. Valeurs SAUVEGARDEES : ajouter avant Count.
enum class ELandTrigger : uint8
{
	Landless = 0,
	Season   = 1,
	Shock    = 2,
	Count
};

// D'ou vient la terre choisie. Valeurs SAUVEGARDEES : ajouter avant Count.
enum class ELandOrigin : uint8
{
	Own    = 0,   // la sienne
	Vacant = 1,   // le champ d'un foyer qui n'a plus de paysan
	Free   = 2,   // prairie, lande : jamais labouree
	Fallow = 3,   // friche, ou bois d'une ancienne friche
	Forest = 4,   // un bois du terrain
	Count
};

// Reglages. Configuration : non sauvegardee. Valeurs de depart a regler au banc d'essai.
struct FTenureRules
{
	// --- Ce qu'il regarde ---
	int32 MaxOptions = 15;               // sa terre comprise : un bon choix parmi quelques options connues
	int32 NearestOptions = 4;            // les terres libres les plus proches de sa maison
	int32 WildOptions = 2;               // les friches et vieux bois les plus proches
	int32 VacantOptions = 2;             // les champs sans paysan les plus proches (pour un foyer sans terre)
	int32 ScanBlocks = 600;              // blocs parcourus au plus autour de la maison : le cout ne grandit pas avec le village
	int32 SampleTries = 40;              // le reste est tire au hasard jusqu'a la distance de recherche
	int32 SearchM = 2000;                // jusqu'ou il cherche, depuis sa maison
	int32 FamineSearchM = 3000;          // plus loin si la faim menace
	// --- La valeur, en repas par an ---
	int32 RentPerMille = 83;             // champart : une gerbe sur douze revient au seigneur
	int32 BadYearFromPerMille = 150;     // une annee est mauvaise quand gel, secheresse et grele prennent 15 % de la moisson
	int32 BadYearLossPerMille = 300;     // ce qu'une mauvaise annee emporte
	int32 FloodExposedDm = 20;           // bilans seulement : la VRAIE exposition (moins de 2 m au-dessus de la riviere). Les foyers ont leur croyance
	int32 PrudenceMaxPerMille = 2000;    // courage -100 : le risque compte triple (1 + 2) ; courage +100 : une seule fois
	int32 WorkDayMeals = 15;             // une journee aux champs vaut ce qu'elle rapporte en moyenne
	int32 AmortizeYears = 5;             // le travail d'une terre neuve se compte sur cinq ans
	int32 BreakMinutesPerHa = 1500;      // retourner une prairie, une lande
	int32 FallowMinutesPerHa = 2500;     // une friche : ronces et jeunes pousses
	int32 ForestMinutesPerHa = 8000;     // un bois : abattre, essoucher. Pour deux, des semaines
	int32 TerraceMinutesPerHa = 6000;
	int32 TerraceFromSlopePercent = 12;  // en dessous, pas de terrasses
	int32 TerraceSlopePerMille = 300;    // une terrasse ne laisse que 30 % de la pente
	int32 ForestWoodPerHa = 200;         // bois que donne un defrichement, en unites du catalogue
	// --- Changer ---
	int32 HabitPerMille = 100;           // il faut 10 % de mieux pour changer ; la discipline y ajoute jusqu'a 10 % de plus
	int32 AttachMealsPerYear = 50;       // l'attachement a la terre grandit avec les annees...
	int32 AttachMaxYears = 20;           // ...jusqu'a vingt ans
	// --- Le village et le seigneur ---
	int32 MaxClearings = 2;              // le seigneur ne laisse defricher que deux bois a la fois
	int32 FallowToForestYears = 8;       // une friche que personne ne reprend devient un bois
	int32 NegotiateMarginMeals = 100;    // en dessous de cet ecart d'interet, personne ne cede : le village tranche
	int32 GrudgeValue = -25;             // ce que garde celui que l'arbitrage a deboute...
	int32 GrudgeYears = 6;               // ...et pendant combien de temps
	int32 ShockLossPerMille = 300;       // une sole qui perd 30 % de sa recolte : le foyer repense sa terre
	int32 MaxRounds = 16;                // tours de reclamations par passe : un de plus que les options, chacun peut aller au bout de sa liste
	int32 MaxPasses = 3;
	int32 SeasonSpreadDays = 28;         // le debut de saison s'etale sur quatre semaines : jamais tout le village le meme jour                 // un foyer qui a tout perdu regarde de nouveau, au plus deux fois
};

// Un champ abandonne : friche, puis bois. ETAT sauvegarde, 20 octets.
struct FSimWildPlot
{
	int32       CellX = 0, CellY = 0;    // coin sud-ouest
	uint8       SizeX = 0, SizeY = 0;    // 0 : repris pendant la decision en cours, retire a la fin
	FLocationId FormerHome;              // le dernier foyer qui l'a tenue : l'arbitrage s'en souvient
	int32       SinceDay = 0;            // abandonnee ce jour-la (jours depuis l'an 0)
};

// La derniere grande decision d'un foyer sur sa terre. Des CODES et des valeurs, pas du texte. ETAT sauvegarde, 60 octets.
// Own* : ce que valait sa propre terre A SES YEUX ce jour-la, et son cout le plus lourd. Un depart se lit : « sa terre ne valait
// plus que 6000 repas, a cause du risque ». Sauvegardes a part (version 7 du monde).
struct FSimLandChoice
{
	FLocationId  Home;
	int32        Day = 0;                // jours depuis l'an 0
	FIntPoint    Chosen = FIntPoint::ZeroValue;   // coin sud-ouest, en cellules
	FIntPoint    Second = FIntPoint::ZeroValue;
	int32        ChosenValue = 0;        // repas par an
	int32        SecondValue = 0;
	ELandTerm    Term[2] = { ELandTerm::None, ELandTerm::None };   // les deux couts les plus lourds de l'option choisie
	int32        TermValue[2] = {};
	ELandTrigger Trigger = ELandTrigger::Landless;
	ELandOutcome Outcome = ELandOutcome::None;
	ELandOrigin  Origin = ELandOrigin::Own;
	uint8        Options = 0;            // options regardees, la sienne comprise
	int32        OwnValue = 0;           // sa propre terre, a ses yeux (0 : il n'en avait pas)
	int32        OwnTermValue = 0;
	ELandTerm    OwnTerm = ELandTerm::None;
};

/** Les champs de la version 7 (ce que valait sa terre a ses yeux), lus ou ecrits apres le reste. */
VOXELAISIMULATIONMODULE_API void SerializeLandChoiceOwn(FArchive& Ar, FSimLandChoice& Choice);

// Une terre regardee, notee. Transitoire : la fiche de debug et les tests la lisent.
struct FLandOption
{
	FIntPoint   Cell = FIntPoint::ZeroValue;   // coin sud-ouest
	FIntPoint   Size = FIntPoint::ZeroValue;
	ELandOrigin Origin = ELandOrigin::Free;
	int32       ParcelIndex = INDEX_NONE;   // la sienne, ou un champ sans paysan
	int32       WildIndex = INDEX_NONE;     // une friche
	int32       QualityPerMille = 0;
	int32       ExposedPerMille = 0;        // part des cellules noyees par une crue ordinaire
	int32       PrepMinutes = 0;
	int32       DistanceM = 0;              // de la maison au milieu de la terre
	uint8       Flags = 0;                  // ParcelFlag : bandes, terrasses, defrichement
	int32       Terms[(int32)ELandTerm::Count] = {};   // Harvest est un gain, les autres des couts (positifs)
	int32       Value = 0;                  // repas par an

	bool HasClearing() const { return (Flags & ParcelFlag::Clearing) != 0; }   // il faudra l'accord du seigneur
};

// ---------- Decider ----------
/** Les foyers concernes par ce declencheur pesent leurs options, reclament, negocient, et le village tranche. */
/** SeasonSlot : en debut de saison, seuls les foyers de ce jour-la (maison % SeasonSpreadDays) ; INDEX_NONE = tous. Les sans-terre et les foyers choques y sont toujours. */
VOXELAISIMULATIONMODULE_API void ReconsiderLand(FSimWorld& World, ELandTrigger Trigger, int32 SeasonSlot = INDEX_NONE);
/** Les options d'UN foyer, notees et triees, comme ReconsiderLand les verrait maintenant. Debug et tests. */
VOXELAISIMULATIONMODULE_API void EvaluateLandOptions(const FSimWorld& World, FLocationId Home, TArray<FLandOption>& Out);
/** La prudence du foyer, en pour mille : 0 (courage +100) a PrudenceMaxPerMille (courage -100). Celle du chef de foyer. */
VOXELAISIMULATIONMODULE_API int32 HouseholdPrudence(const FSimWorld& World, FLocationId Home);
/** Le chef de foyer : le plus age des paysans vivants de la maison, sinon le plus age des vivants. */
VOXELAISIMULATIONMODULE_API FNpcId HouseholdHead(const FSimWorld& World, FLocationId Home);
VOXELAISIMULATIONMODULE_API const FSimLandChoice* FindLandChoice(const FSimWorld& World, FLocationId Home);
/** Phase 8 : ce champ change de maison, avec ses outils, son grain et ses cultures (heritage). La nouvelle maison ne doit pas en avoir. */
VOXELAISIMULATIONMODULE_API void TransferParcel(FSimWorld& World, int32 ParcelIndex, FLocationId NewHome, FNpcId Head);
/** Phase 8 : deux heritiers veulent le meme champ. La negociation et l'arbitrage du village, sans rien de nouveau. Vrai : B l'emporte. */
VOXELAISIMULATIONMODULE_API bool ArbitrateHeirs(FSimWorld& World, int32 ParcelIndex, FLocationId HomeA, FNpcId A, FLocationId HomeB, FNpcId B);

// ---------- La terre qui change ----------
/** Le travail d'une terre neuve est fini : les terrasses comptent, le defrichement est inscrit. */
VOXELAISIMULATIONMODULE_API void FinishLandPrep(FSimWorld& World, int32 ParcelIndex);
/** Les friches assez vieilles deviennent des bois. Chaque 1er janvier, et apres un chargement. */
VOXELAISIMULATIONMODULE_API void RefreshWildPlots(FSimWorld& World);
/** Travail avant le premier labour, en minutes, pour une cellule de cet usage. */
VOXELAISIMULATIONMODULE_API int32 PrepMinutesForCell(const FTenureRules& Rules, uint8 Use);

// ---------- Verification et debug ----------
/** Aucune friche sous un champ, aucune cellule de champ marquee autrement, choix tries et uniques. */
VOXELAISIMULATIONMODULE_API bool    ValidateTenure(const FSimWorld& World, FString& OutError);
VOXELAISIMULATIONMODULE_API FString FormatLandChoice(const FSimWorld& World, const FSimLandChoice& Choice);
VOXELAISIMULATIONMODULE_API FString FormatLandOption(const FLandOption& Option);
/** La repartition des choix : issues, origines, distances, et ce que font les prudents et les hardis. */
VOXELAISIMULATIONMODULE_API FString DescribeLandChoices(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API const TCHAR* LandTriggerName(ELandTrigger Trigger);
VOXELAISIMULATIONMODULE_API const TCHAR* LandTermName(ELandTerm Term);
VOXELAISIMULATIONMODULE_API const TCHAR* LandOutcomeName(ELandOutcome Outcome);
VOXELAISIMULATIONMODULE_API const TCHAR* LandOriginName(ELandOrigin Origin);

// ---------- Sauvegarde ----------
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimWildPlot& Plot);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimLandChoice& Choice);
