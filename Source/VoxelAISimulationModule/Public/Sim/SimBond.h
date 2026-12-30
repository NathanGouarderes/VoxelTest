#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"
#include "Sim/SimSocial.h"

struct FSimWorld;
struct FSimEvent;

// =====================================================================
//  Phase 8A : se rencontrer, se frequenter, devenir amis.
//
//  Une rencontre (ESimEventType::Encounter) a lieu PENDANT une activite partagee (taverne, visite, atelier, champ) :
//  au depart, on tire au plus deux personnes deja sur place, et la rencontre arrive dix minutes apres la seconde arrivee.
//  Elle ajoute du « temps partage » (EOpinionReason::SharedTime), une ligne d'opinion FUSIONNEE (MergeOpinion), jamais empilee.
//  Chaque nuit, chaque foyer salue aussi un de ses six voisins. Au passage histoire -> present, chaque adulte recoit
//  deux ou trois liens parmi ses voisins et ses collegues : sinon le village commencerait sans un ami.
//
//  L'amitie n'est PAS stockee : elle se deduit des opinions (AreFriends).
//  Tout est en entiers ; aucun parcours de TMap ; les flux de hasard sont a cle (ESeedDomain::Bond).
//  Coupee (bEnabled = false) : la simulation est identique a la phase 7.
// =====================================================================

// Reglages. Configuration : non sauvegardee.
struct FBondRules
{
	bool  bEnabled = true;                 // toute la partie 8A
	bool  bCrossings = true;               // se croiser en chemin
	bool  bMeals = true;                   // le repas en famille
	bool  bServices = true;                // services rendus et demandes d'aide (FServiceRules)

	// --- Rencontres au meme lieu ---
	int32 EncounterDelayMinutes = 10;      // [P] la rencontre arrive 10 min apres la seconde arrivee, si les deux restent encore 10 min
	int32 MaxEncountersPerDay = 3;         // [P] rencontres programmees par personne et par jour (de 3 h a 3 h)
	int32 MaxPicks = 2;                    // [P] personnes tirees au depart d'une activite
	int32 MaxScan = 8;                     // [P] occupants lus au plus
	int32 WeightPerOpinion = 10;           // poids d'un occupant : 1000 + 10 x lien (on va vers ses amis)

	// --- Ce que vaut une rencontre (temps partage) ---
	int32 GainVisit = 3;                   // [P] visite
	int32 GainRelax = 2;                   // [P] taverne
	int32 GainField = 2;                   // [P] travail aux champs (moisson, aide)
	int32 GainWork = 1;                    // [P] atelier
	int32 GainNeighbour = 1;               // [P] voisin salue
	int32 GainCrossing = 1;                // [P] croisement en chemin
	int32 GainMeal = 1;                    // [P] repas en famille
	int32 SharedTimeCap = 30;              // le temps partage seul plafonne a +30

	// --- En se croisant ---
	int32 TripCellMeters = 40;             // [P]
	int32 TripMaxCells = 8;                // cellules inscrites et lues par trajet
	int32 TripMaxReads = 4;                // trajets lus par cellule : 32 comparaisons au plus
	int32 MaxCrossingsPerDay = 1;          // [P] par personne, compris dans les 3 rencontres
	int32 SharedTimeDays = 730;            // [P] il s'efface en ligne droite sur 2 ans

	// --- Liens et amis ---
	int32 MaxLinks = 16;                   // [P] liens de frequentation par personne ; au-dela, le plus faible sort
	int32 FriendOpinion = 40;              // [P] opinion mutuelle minimale d'une amitie
	int32 AdultAgeYears = 16;

	// --- Amorcage (histoire -> present) ---
	int32 SeedLinksMin = 2;
	int32 SeedLinksMax = 3;
	int32 SeedLinkValue = 10;              // [P] un lien de depart vaut +10 de temps partage, dans les deux sens

	// --- Voisins ---
	int32 NeighbourCount = 6;
	int32 NeighbourCellMeters = 64;        // grille de recherche des voisins

	// --- Ce que les liens changent (EScoreTerm::Bond) ---
	int32 TavernFriendBonus = 100;         // [P] +100 pour mille par proche deja a la taverne
	int32 TavernFriendMax = 300;           // [P] au plus +300
	int32 TavernFriendLink = 15;           // [P] un « proche » a la taverne : temps partage >= 15 (voir le journal)
	int32 HelpPerOpinion = 8;              // [P] aider un foyer : x (1000 + 8 x lien), borne 300..1800
	int32 HelpMin = 300;
	int32 HelpMax = 1800;
};

// Derive : un lien (position dans Opinions) et la position de la personne visee dans Population (lue sans recherche).
struct FSimLinkRef
{
	int32 Opinion = INDEX_NONE;
	int32 Target = INDEX_NONE;
};

// Derive, PARALLELE a Population : ses 4 liens les plus forts (valeur a la derniere rencontre, puis plus petit Id).
// Une decision ne lit que ceux-la (« ses proches ») : un tableau contigu, sans recherche.
struct FSimCloseLinks
{
	static constexpr int32 Max = 4;
	FSimLinkRef Link[Max];
};

// Derive : quelqu'un inscrit a un lieu, avec sa position dans Population.
struct FSimOccupant
{
	FNpcId Id;
	int32  Index = INDEX_NONE;
};

// Derive : un trajet en cours, inscrit dans une cellule qu'il traverse entre In et Out.
struct FSimTrip
{
	FNpcId   Id;
	int32    Index = INDEX_NONE;            // position dans Population
	FSimTime Start = 0;                    // depart : reconnait le trajet (une interruption en commence un autre)
	FSimTime In = 0;
	FSimTime Out = 0;
};

// Rencontres deja programmees aujourd'hui pour une personne. SAUVEGARDE (le plafond doit survivre au chargement).
struct FSimEncounterCount
{
	FNpcId Npc;
	uint8  Count = 0;                      // 4 bits bas : toutes les rencontres ; 4 bits hauts : dont croisements
	int32  All() const { return Count & 15; }
	int32  Crossings() const { return Count >> 4; }
};

// --- Opinions fusionnees ---
/** Ajoute Delta a la ligne (Holder, Target, Reason) : la valeur actuelle, ARRONDIE au plus proche, plus Delta, bornee a +-Cap,
 *  repart de maintenant pour Duration. Cree la ligne si elle n'existe pas (et fait sortir le lien le plus faible au-dela de MaxLinks). */
VOXELAISIMULATIONMODULE_API void  MergeOpinion(FSimWorld& World, FNpcId Holder, FNpcId Target, EOpinionReason Reason, int32 Delta, int32 Cap, FSimTime Duration);
/** La valeur d'une ligne stockee, arrondie au plus proche (et non tronquee comme ValueAt). */
VOXELAISIMULATIONMODULE_API int32 RoundedOpinionValue(const FOpinionModifier& Modifier, FSimTime Now);
/** Le temps partage de Holder envers Target (0 s'il n'y en a pas), tel que GetOpinion le lit. */
VOXELAISIMULATIONMODULE_API int32 SharedTimeOf(const FSimWorld& World, FNpcId Holder, FNpcId Target);
/** Nombre de liens de frequentation de quelqu'un. */
VOXELAISIMULATIONMODULE_API int32 CountLinks(const FSimWorld& World, FNpcId Holder);

// --- Amitie (deduite) ---
/** 5 + S x |S| x 5 / 10000, borne a 2..10 : 9 et 10 sont rares sans regle speciale. */
VOXELAISIMULATIONMODULE_API int32 MaxFriendsFor(int32 Sociability);
/** Ses meilleurs (opinion >= FriendOpinion, hors foyer, conjoint, parents et enfants), tries par opinion puis par Id, tronques. */
VOXELAISIMULATIONMODULE_API void  FriendCandidates(const FSimWorld& World, FNpcId Id, TArray<FNpcId>& Out);
/** Vrai si chacun est dans la liste de l'autre (donc opinion mutuelle >= FriendOpinion). */
VOXELAISIMULATIONMODULE_API bool  AreFriends(const FSimWorld& World, FNpcId A, FNpcId B);
/** Ses amis : ceux de sa liste qui l'ont aussi dans la leur. */
VOXELAISIMULATIONMODULE_API void  FriendsOf(const FSimWorld& World, FNpcId Id, TArray<FNpcId>& Out);

// --- Branchements dans la simulation ---
/** Il fait a ce lieu une activite ou l'on se rencontre. OccupantsOfLocation peut contenir des gens partis : filtrer avec ceci, jamais a la main. */
/** Physiquement la, quoi qu'il y fasse : il dort, il cuisine, il est malade. IsSharingPlace : la, et disponible pour une rencontre. */
VOXELAISIMULATIONMODULE_API bool IsInPlace(const FNpcRecord& R, FLocationId Location, FSimTime Now);
VOXELAISIMULATIONMODULE_API bool IsSharingPlace(const FNpcRecord& R, FLocationId Location, FSimTime Now);
VOXELAISIMULATIONMODULE_API void  RebuildBondDerived(FSimWorld& World);            // chargement, creation, apres le menage des opinions
VOXELAISIMULATIONMODULE_API void  TidyOccupants(FSimWorld& World, FLocationId Place);   // retire ceux qui n'y sont plus, sans attendre la prochaine lecture
VOXELAISIMULATIONMODULE_API void  RebuildBondLinks(FSimWorld& World);              // seulement les liens (apres CompactSocial)
VOXELAISIMULATIONMODULE_API void  BondOnDailyLifeEnabled(FSimWorld& World);        // amorcage des liens, une seule fois
VOXELAISIMULATIONMODULE_API void  BondOnActivityStart(FSimWorld& World, FNpcRecord& Record);
VOXELAISIMULATIONMODULE_API void  ExecuteEncounter(FSimWorld& World, const FSimEvent& Event);
VOXELAISIMULATIONMODULE_API void  BondVillageDay(FSimWorld& World);                // compteurs du jour, voisins salues, repas en famille
/** Du temps passe ensemble, dans les deux sens (divise par deux si les deux se detestent). */
VOXELAISIMULATIONMODULE_API void  BondShareTime(FSimWorld& World, FNpcId A, FNpcId B, int32 Gain);
/** Trajets encore inscrits, toutes cellules confondues (test de fuite). */
VOXELAISIMULATIONMODULE_API int32 CountTrips(const FSimWorld& World);

// --- Ce que les liens changent dans les choix (1000 = neutre) ---
VOXELAISIMULATIONMODULE_API int32 BondRelaxPerMille(const FSimWorld& World, const FNpcRecord& Record);
VOXELAISIMULATIONMODULE_API int32 BondHelpPerMille(const FSimWorld& World, const FNpcRecord& Record, FLocationId OwnerHome);

// --- Debug ---
VOXELAISIMULATIONMODULE_API FString DescribeBonds(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API FString FormatBondSheet(const FSimWorld& World, FNpcId Id);

VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimEncounterCount& Count);
