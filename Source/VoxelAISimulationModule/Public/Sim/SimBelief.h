#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"

struct FSimWorld;
struct FSimParcel;

// =====================================================================
//  CE QUE CROIT UN FOYER SUR LA TERRE (roadmap PNJ, phase 4)
//
//  Un foyer ne lit jamais la vraie qualite d'une terre ni la vraie hauteur des crues. Il les ESTIME :
//  - la qualite, avec une erreur qui vient de ses prejuges (une cle qui passe aux enfants) et qui diminue avec l'experience ;
//  - le risque, avec ce qu'il a vecu et ce qu'on lui a raconte (un temoignage pese moins qu'un fait vecu) ;
//  - la crue, avec la hauteur jusqu'ou il CROIT que l'eau monte.
//  Il apprend en vivant (sa recolte, la crue dans son champ), en parlant (taverne, entraide a la moisson),
//  en imitant un voisin qui reussit, et par ses parents quand il fonde son foyer.
//
//  Aucune regle ne relie un evenement a un deplacement : la crue change une croyance, la croyance change la
//  comparaison des terres (SimTenure), et le foyer part s'il y gagne a ses yeux.
//
//  Memoire : 32 octets par foyer paysan (static_assert). L'erreur d'estimation de chaque terre n'est PAS stockee :
//  elle se recalcule depuis la cle de prejuges. Seul ce qui a ete vecu ou entendu est garde.
// =====================================================================

// Reglages des croyances. Configuration : NON sauvegardee, comme FTenureRules.
struct FBeliefRules
{
	bool  bLearn = true;                     // faux : personne n'apprend rien (tests : montrer que les choix viennent des croyances)

	// --- Estimer une terre ---
	int32 QualityErrorPerMille = 300;        // erreur maximale d'un novice sur une terre inconnue : +-30 %
	int32 SkillHalfYears = 6;                // apres ce nombre d'annees de culture, l'erreur est divisee par deux
	int32 OwnYearDivisor = 2;                // chaque annee sur sa propre terre divise l'erreur : 1 + 2 x annees
	int32 SeenDivisor = 2;                   // un champ vu de pres chez un voisin : 1 + 2 x fois vu

	// --- Le risque ---
	int32 TestimonyPerMille = 500;           // un sinistre raconte compte pour moitie d'un sinistre vecu
	int32 FloodMarginDm = 5;                 // apres avoir vu l'eau a une hauteur, il croit qu'elle peut monter un peu plus
	int32 FearPerMille = 2000;               // l'annee d'une crue vecue, elle pese comme trois (1 + 2) : l'emotion, pas le calcul
	int32 FearYears = 6;                     // et la peur s'efface en six ans ; il ne reste que le souvenir (1)

	// --- Ce que sait un foyer qui n'a encore rien vecu (le village existait avant lui) ---
	int32 InitialYearsKnown = 10;            // les annees que racontent les anciens
	int32 InitialBadHeardMax = 3;            // mauvaises annees racontees : 0 a 3 selon le foyer
	int32 InitialFloodLineDm = 10;           // l'eau monte d'un metre, dit-on...
	int32 InitialFloodSpreadPerMille = 800;  // ... de 20 cm a 1,80 m selon le foyer : l'ignorance cree la diversite
	int32 InitialSkillMinYears = 2;
	int32 InitialSkillMaxYears = 15;

	// --- Parler ---
	int32 TrustBasePerMille = 500;           // confiance envers un inconnu
	int32 TrustPerOpinionPoint = 5;          // une opinion de +100 donne une confiance totale, -100 aucune
	int32 TrustMinPerMille = 250;            // en dessous, on n'ecoute pas
	int32 ImitateMarginPerMille = 150;       // le voisin recolte 15 % de plus a l'hectare : ca se remarque
	int32 ImitateBasePerMille = 500;         // chance de retenir son champ, ajustee par la curiosite (+-400)
	int32 TavernTalkers = 8;                 // les derniers clients dont on se souvient a la taverne
	int32 KnownSeenMax = 9;                  // un champ de voisin vu ou entendu plus souvent n'en apprend pas davantage

	// --- Fonder un foyer ---
	int32 InheritSkillPerMille = 500;        // les enfants ont appris la moitie de l'oeil de leurs parents
};

// Les annees deja comptees : un sinistre ne compte qu'une fois par an.
namespace BeliefYear
{
	constexpr uint8 Bad   = 1 << 0;
	constexpr uint8 Flood = 1 << 1;
}

// Ce que croit un foyer. ETAT sauvegarde, trie par maison. Les champs ne bougent jamais d'ordre.
struct FSimHouseBelief
{
	FLocationId Home;
	uint32 Lineage = 0;                      // cle des prejuges : l'erreur d'estimation de chaque terre en vient
	uint8  YearsKnown = 0;                   // annees dont il se souvient (vecues, ou racontees par ses parents)
	uint8  BadLived = 0;                     // mauvaises recoltes vecues dans son champ
	uint8  BadHeard = 0;                     // et racontees
	uint8  FloodLived = 0;                   // crues vecues dans son champ
	uint8  FloodHeard = 0;                   // et racontees
	uint8  FloodLineDm = 0;                  // jusqu'ou il croit que l'eau monte, en dm au-dessus de la riviere
	uint8  SkillYears = 0;                   // annees de culture : l'oeil du paysan
	uint8  YearFlags = 0;                    // BeliefYear : deja compte cette annee
	int16  KnownX[3] = {};                   // blocs vus de pres chez des voisins qui reussissent (coordonnees de bloc)
	int16  KnownY[3] = {};
	uint8  KnownSeen[3] = {};                // combien de fois vu ; 0 = case vide
	uint8  FloodAgo = 255;                   // annees depuis la derniere crue vecue (la peur s'efface) ; 255 = jamais
};
static_assert(sizeof(FSimHouseBelief) == 32, "FSimHouseBelief : 32 octets prevus par foyer paysan");

// ---------- Lire ----------
/** Ce que croit ce foyer. S'il n'a pas encore de croyances stockees : celles d'un foyer qui n'a rien vecu, tirees de la graine. */
VOXELAISIMULATIONMODULE_API FSimHouseBelief BeliefOf(const FSimWorld& World, FLocationId Home);
VOXELAISIMULATIONMODULE_API const FSimHouseBelief* FindBelief(const FSimWorld& World, FLocationId Home);
/** La qualite qu'il croit voir a une terre. TrueQuality n'entre que bruitee : il ne lit jamais la vraie valeur.
 *  OwnYears : annees qu'il la cultive lui-meme (0 si ce n'est pas la sienne). */
VOXELAISIMULATIONMODULE_API int32 BeliefQualityPerMille(const FSimWorld& World, const FSimHouseBelief& Belief, const FIntPoint& Block,
	int32 TrueQualityPerMille, int32 OwnYears);
/** Son erreur maximale, en pour mille, sur une terre qu'il ne connait pas : ce que montre la fiche. */
VOXELAISIMULATIONMODULE_API int32 BeliefErrorPerMille(const FSimWorld& World, const FSimHouseBelief& Belief);
/** La part de chaque risque, en pour mille par an : (1 + vecus + racontes x poids) / (5 + annees connues). */
VOXELAISIMULATIONMODULE_API int32 BeliefBadYearPerMille(const FSimWorld& World, const FSimHouseBelief& Belief);
/** Courage : celui du chef de foyer (-100..100). La peur d'une crue recente pese selon lui ; le souvenir, non. */
VOXELAISIMULATIONMODULE_API int32 BeliefFloodYearPerMille(const FSimWorld& World, const FSimHouseBelief& Belief, int32 Courage = 0);

// ---------- Apprendre ----------
/** L'eau est venue dans son champ, a FloodDm au-dessus de la riviere. */
VOXELAISIMULATIONMODULE_API void BeliefFloodSeen(FSimWorld& World, FLocationId Home, int32 FloodDm);
/** Gel, secheresse ou grele lui ont pris une bonne part de sa recolte. */
VOXELAISIMULATIONMODULE_API void BeliefBadYearSeen(FSimWorld& World, FLocationId Home);
/** Premier jour de l'an : une annee de plus en memoire, une de plus a cultiver ; les maisons vides oublient. */
VOXELAISIMULATIONMODULE_API void BeliefNewYear(FSimWorld& World);
/** Deux personnes parlent de leurs terres (taverne, entraide). Chacun ecoute l'autre selon sa confiance. */
VOXELAISIMULATIONMODULE_API void BeliefTalk(FSimWorld& World, FNpcId A, FNpcId B);
/** Un jour de moisson chez un voisin : on parle en travaillant, et l'aide voit le champ de pres. */
VOXELAISIMULATIONMODULE_API void BeliefHelpAtHarvest(FSimWorld& World, FNpcId Helper, FLocationId HostHome);
/** Fin d'une detente a la taverne : il parle avec un client recent, puis reste dans les memoires du lieu. */
VOXELAISIMULATIONMODULE_API void BeliefTavernVisit(FSimWorld& World, FNpcId Visitor);
/** Un nouveau foyer : ses croyances viennent des deux maisons natales (prejuges et oeil du pere, souvenirs des deux). */
VOXELAISIMULATIONMODULE_API void BeliefFoundHousehold(FSimWorld& World, FLocationId House, FLocationId FatherHome, FLocationId MotherHome);
/** Quelqu'un rejoint une maison : il raconte ce qu'il sait. */
VOXELAISIMULATIONMODULE_API void BeliefJoinHousehold(FSimWorld& World, FLocationId House, FLocationId From);

// ---------- Debug ----------
VOXELAISIMULATIONMODULE_API bool    ValidateBeliefs(const FSimWorld& World, FString& OutError);
VOXELAISIMULATIONMODULE_API FString FormatBelief(const FSimWorld& World, const FSimHouseBelief& Belief);
/** Le village en un coup d'oeil : hauteur crue de l'eau, sinistres vecus et entendus, champs imites. */
VOXELAISIMULATIONMODULE_API FString DescribeBeliefs(const FSimWorld& World);

// ---------- Sauvegarde ----------
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimHouseBelief& Belief);
