#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"
#include "Npc/PopulationGenerator.h"
#include "Sim/SimEvent.h"
#include "Sim/SimSocial.h"
#include "Sim/SimPlaces.h"
#include "Sim/SimDailyLife.h"
#include "Sim/SimPlayers.h"
#include "Sim/SimLand.h"
#include "Sim/SimWeather.h"
#include "Sim/SimFarm.h"
#include "Sim/SimEconomy.h"
#include "Sim/SimTenure.h"
#include "Sim/SimBelief.h"
#include "Sim/SimMind.h"
#include "Sim/SimEmotion.h"
#include "Sim/SimBond.h"
#include "Sim/SimCouple.h"
#include "Sim/SimHealth.h"
#include "Sim/SimFamily.h"
#include "Sim/SimTalk.h"
#include "Sim/SimConflict.h"
#include "Sim/SimJustice.h"
#include "Sim/SimOutlaw.h"
#include "Sim/SimPlayerCrime.h"
#include "Sim/SimCrimeBook.h"
#include "Sim/SimCraft.h"
#include "Sim/SimAnimals.h"
#include "Sim/SimTrade.h"
#include "Sim/SimMarket.h"
#include "Sim/SimHire.h"
#include "Sim/SimLord.h"
#include "Sim/SimTown.h"
#include "Sim/SimJourney.h"
#include "Sim/SimAdventure.h"
#include "Sim/SimCrisis.h"
#include "Sim/SimCountry.h"
#include "Sim/SimPlayerTrade.h"
#include "Sim/SimPlayerShop.h"
#include "Sim/SimFaith.h"
#include "Sim/SimRealm.h"
#include "Sim/SimSociety.h"
#include "Sim/SimLegend.h"
#include "Sim/SimFeast.h"
#include "Sim/SimHeard.h"
#include "Sim/SimDisaster.h"

// Regles de la vie sociale. Configuration : NON sauvegardee.
struct FSimRules
{
	int32 MinMarriageAgeYears = 18;
	int32 MaxMarriageAgeYears = 50;
	int32 MaxSpouseAgeGapYears = 10;
	int32 FirstAttemptSpreadYears = 8;    // premiere recherche entre 18 et 26 ans
	int32 RetryMinDays = 60;   // apres un echec, nouvel essai entre 60...
	int32 RetryMaxDays = 400;  // ...et 400 jours
	int32 MaxChildrenPerCouple = 6;
	int32 FirstBirthDelayDays = 280;  // pas de naissance avant ce delai apres le mariage
	// Une maison sans champ vit d'un metier. Pour la comparer a une ferme, on dit qu'elle « vaut » un hectare.
	int32 LandlessHomeM2 = 10000;
	int32 AbsentDeadDays = 365;           // phase 9 : sans corps, un absent est declare mort apres ce delai
};

// Configuration optionnelle passee a CreateSimWorld. Non sauvegardee.
struct FSimWorldConfig
{
	FSocialRules       Social;
	FSimTownLayout     Town;
	TArray<FSimJobDef> Jobs = MakeDefaultJobs();
	FDailyLifeRules    DailyLife;
	// Catalogue compile (LoadDefaultSimCatalog). Nul = pas d'economie : ni stocks ni recettes,
	// la vie quotidienne se limite a manger/dormir/attendre (c'est le cas des anciens tests).
	TSharedPtr<const FSimCatalog> Catalog;
	FLandRules         LandRules;
	// Grille de terres (SimLand.h). Nulle = chaque parcelle vaut LandRules.ReferencePerMille.
	TSharedPtr<FSimLandMap> Land;
	FFarmRules         Farm;
	FEconomyRules      Economy;
	FTenureRules       Tenure;
	FBeliefRules       Belief;
	FMindRules         Mind;
	FEmotionRules      Emotion;
	FBondRules         Bond;
	FServiceRules      Service;
	FCoupleRules       Couple;
	FHealthRules       Health;
	FFamilyRules       Family;
	FTalkRules         Talk;
	FConflictRules     Conflict;
	FJusticeRules      Justice;
	FOutlawRules       Outlaw;
	FPlayerRules       Players;
	FCraftRules        Craft;
	FAnimalRules       Beasts;
	FTradeRules        Trade;
	FMarketRules       Market;
	FHireRules         Hire;
	FLordRules         Lord;
	FCrisisRules       Crisis;
	FMintRules         Mint;
	FSchoolRules       School;
	FTownRules         OtherTowns;
	FJourneyRules      Journey;
	FAdventureRules    Adventure;
	FFaithRules        Faith;
	FRealmRules        Realm;                   // phase 11B
	FSocietyRules      Society;                 // phase 11C
	FLegendRules       Legend;                  // phase 11D
	FFeastRules        Feast;                   // phase 11D
	FDisasterRules     Disaster;                // phase 12A
	TSharedPtr<const FLegendBook> Legends;      // phase 11D. Nul : les fichiers livres
	FName              Country;                 // vide : celui de la carte. Les bancs et les essais en choisissent un
	TSharedPtr<const FSchoolBook> Schools;      // phase 11A. Nul : le fichier livre
	TArray<FTownSeed>  TownSeeds;               // phase 10D : les autres villes. Vide : aucune, et personne ne voyage
	TSharedPtr<const FCountryBook> Countries;   // nul : le fichier livre
	// La meteo vue par les champs. Nulle = FSimSimpleWeather, tiree de la graine du monde.
	TSharedPtr<const ISimWeather> Weather;
};

// Id -> position dans Population. Les Id d'une ville tiennent dans une petite plage (foyer x 32 + rang) : une table directe
// remplace la recherche hachee, lue des centaines de millions de fois en vingt ans. Hors plage (joueurs, autre ville) : la TMap.
struct FSimIdIndex
{
	const int32* Find(uint32 Id) const
	{
		const uint32 K = Id - Base;
		if (K < (uint32)Direct.Num()) { return Direct[K] != INDEX_NONE ? &Direct[K] : nullptr; }
		return Far.Find(Id);
	}
	bool Contains(uint32 Id) const { return Find(Id) != nullptr; }
	void Add(uint32 Id, int32 Index)
	{
		if (Direct.Num() == 0 && Far.Num() == 0) { Base = Id & ~31u; }
		const uint32 K = Id - Base;
		if (K >= MaxDirect) { Far.Add(Id, Index); return; }
		while ((uint32)Direct.Num() <= K) { Direct.Add(INDEX_NONE); }
		Direct[K] = Index;
	}
	void Reset() { Direct.Reset(); Far.Reset(); Base = 0; }
	void Reserve(int32 Num) { Direct.Reserve(Num); }

private:
	static constexpr uint32 MaxDirect = 1u << 18;   // 1 Mo au plus
	uint32 Base = 0;
	TArray<int32> Direct;
	TMap<uint32, int32> Far;
};

// Phase 9 : une mort que personne ne connait encore. Les proches CROIENT cette personne vivante. 12 octets, rares, dans l'ordre des morts.
struct FSimHiddenDeath
{
	FNpcId Npc;
	int32  Day = 0;                       // jour de la mort
	uint8  Cause = 0;                     // EChronicleType
	uint8  Pad[3] = {};
};
static_assert(sizeof(FSimHiddenDeath) == 12, "FSimHiddenDeath : 12 octets");

struct FSimWorld
{
	// ---------- Configuration : non sauvegardee, reinjectee avant chaque chargement ----------
	FPopulationGenParams Params;
	FSimRules            Rules;
	FSocialRules         Social;
	FSimTownLayout       Town;
	TArray<FSimJobDef>   Jobs = MakeDefaultJobs();
	FDailyLifeRules      DailyLife;
	TSharedPtr<const FSimCatalog> Catalog;   // fige, partage : a reinjecter AVANT un chargement, comme le reste
	FLandRules           LandRules;
	TSharedPtr<FSimLandMap> Land;            // recalculee depuis le terrain, jamais sauvegardee ; peut servir a plusieurs villages
	FFarmRules           Farm;
	FEconomyRules        Economy;
	FTenureRules         Tenure;
	FBeliefRules         Belief;
	FMindRules           Mind;
	FEmotionRules        Emotion;
	FBondRules           Bond;
	FServiceRules        Service;
	FCoupleRules         Couple;
	FHealthRules         Health;
	FFamilyRules         Family;
	FTalkRules           Talk;
	FConflictRules       Conflict;
	FJusticeRules        Justice;
	FOutlawRules         Outlaw;
	FPlayerRules         Players;
	FPlayerTradeRules    PlayerTrade;       // phase 10E
	FPlayerShopRules     PlayerShopRules;   // phase 10E
	FCraftRules          Craft;
	FAnimalRules         Beasts;
	FTradeRules          Trade;
	FMarketRules         Market;
	FHireRules           Hire;
	FLordRules           Lord;
	FCrisisRules         CrisisRules;
	FMintRules           MintRules;
	FSchoolRules         School;
	FTownRules           TownRules;
	FJourneyRules        JourneyRules;
	FAdventureRules      Adventure;
	FFaithRules          FaithRules;
	FRealmRules          RealmRules;
	FSocietyRules        Society;
	FLegendRules         LegendRules;
	FFeastRules          FeastRules;
	FDisasterRules       Disaster;
	TSharedPtr<const FLegendBook> LegendBook; // phase 11D : ce que tout le monde raconte
	TSharedPtr<const FLegendTruth> LegendTruth;   // phase 11D : LA VRAIE FORCE. Sur le serveur, jamais sauvegardee, jamais envoyee. Lire SimLegendTruth.h
	TSharedPtr<const FSchoolBook> Schools;    // phase 11A : les ecoles ; une sauvegarde les ecrit par leur nom
	TArray<FTownSeed>    TownSeeds;                 // configuration, jamais sauvegarde : ne sert qu'une fois
	TSharedPtr<const FCountryBook> Countries;  // les fiches ; le monde sauve le NOM du sien
	TSharedPtr<const ISimWeather> Weather;   // meme jour = meme reponse : rien a sauvegarder

	// ---------- Etat : sauvegarde ----------
	uint64   WorldSeed = 0;
	FSimTime Now = 0;      // avance par sauts, d'evenement en evenement
	uint64   NextEventSeq = 1;
	uint32   NextBirthHousehold = 0;      // allocateur d'Id des enfants : foyers PAR LE BAS
	uint32   NextBirthMember = 0;
	bool     bDailyLifeEnabled = false;  // regime : histoire (false) ou present (true)
	uint32   NextPlayerHousehold = NpcIdLayout::MaxHouseholds - 1;   // joueurs : foyers PAR LE HAUT
	uint32   NextPlayerMember = 0;

	TArray<FNpcRecord>           Population;        // vivants ET morts, ordre stable
	TArray<FSimEvent>            EventHeap;         // tas binaire : EventHeap[0] = prochain evenement
	TArray<FChronicleEntry>      Chronicle;
	TArray<FOpinionModifier>     Opinions;          // modificateurs stockes, toutes paires confondues
	TArray<FMemoryEntry>         Memories;          // souvenirs, tous proprietaires confondus
	TArray<FSimLocation>         Locations;         // maisons et lieux de travail ; Id = position + 1
	TArray<FPlayerCharacterLink> PlayerCharacters;  // UUID de personnage -> dossier
	TArray<FSimGoodLedger>       Ledger;            // conservation : un compteur par marchandise (par NOM)
	int64    InitialMoneyTotal = 0;                 // argent total au depart : sans marche, il ne bouge pas
	uint64   CatalogFingerprint = 0;                // empreinte du catalogue a la creation (compare au chargement)
	bool     bStocksSeeded = false;                 // stocks de depart deja poses
	TArray<FSimParcel>           Parcels;           // la terre de chaque foyer paysan
	TArray<FSimLandDamage>       LandDamage;        // cellules creusees, triees par (Y, X) : ce que le terrain de base ignore
	int64    GrainToFindKg = 0;                     // ce que les foyers devront trouver a la halle d'ici la moisson (compte du matin)
	int32    SoilWaterTenthMm = 800;                // eau du sol, en dixiemes de mm : une seule reserve pour le village
	FSimTime StocksSeededAt = -1;                   // date des stocks de depart : ils dependent de la saison
	TArray<FSimFarmYear>         FarmYears;         // un bilan par annee vecue
	TArray<FSimWildPlot>         WildPlots;         // champs abandonnes : friches, puis bois
	TArray<FSimLandChoice>       LandChoices;       // la derniere decision de chaque foyer sur sa terre, triee par maison
	TArray<FSimHouseBelief>      HouseBeliefs;      // ce que croit chaque foyer sur la terre, trie par maison
	TArray<FNpcId>               TavernTalkers;     // les derniers clients de la taverne : on parle avec l'un d'eux
	int32                        TavernNext = 0;    // la case du prochain client, quand la liste est pleine
	TArray<FSimMind>             Minds;             // habitudes et projets, PARALLELE a Population (peut etre plus court : esprits neufs)
	TArray<FSimPausedWork>       PausedWork;        // travaux d'atelier laisses en plan, tries par PNJ
	TArray<FSimMoodRecord>       Moods;             // phase 7 : ceux qui ressentent quelque chose, dans l'ordre d'arrivee
	TArray<FSimLifeMarks>        LifeMarks;         // phase 7 : caractere et valeurs qui ont bouge, ruptures ; tries par PNJ
	TArray<FSimPhobia>           Phobias;           // phase 7 : tries par (PNJ, type)
	TArray<FSimPendingShock>     PendingShocks;     // phase 7 : trous dont les emotions restent a distribuer
	TArray<FSimBreakdownReason>  BreakdownLog;      // phase 7 : les ruptures et leurs raisons, dans l'ordre
	TArray<FSimSeedGuilt>        SeedGuilt;         // phase 7 : foyers qui ont entame leurs semences cette saison, tries par maison
	TArray<FLocationId>          HelpedToday;       // phase 7 : foyers deja reconnaissants aujourd'hui, tries
	FLocationId                  Cemetery;          // phase 7 : le cimetiere (invalide si la phase est coupee)
	TArray<FSimEncounterCount>   EncountersToday;   // phase 8 : rencontres programmees aujourd'hui, triees par PNJ
	TArray<uint64>               PairsMetToday;     // phase 8 : paires deja programmees aujourd'hui (cle du plus petit Id d'abord), triees

	TArray<FSimService>          Services;          // phase 8 : services recus, dans l'ordre d'arrivee
	TArray<FSimCourtship>        Courtships;        // phase 8 : frequentations, triees par A
	TArray<FSimAdvance>          Advances;          // phase 8 : dots deja recues (avance sur l'heritage), triees par PNJ
	TArray<FSimCoupleStrain>     Strains;           // phase 8 : couples qui vont mal ou vivent separes, tries par PNJ
	TArray<FSimCoupleChoice>     CoupleChoices;     // phase 8 : pourquoi, apres un refus des familles (dix ans)
	TArray<FSimIllness>          Illnesses;         // phase 8B : les malades, tries par PNJ
	TArray<FSimImmunity>         Immunities;        // phase 8B : triees par (PNJ, maladie)
	TArray<FSimBirthDelay>       BirthDelays;       // phase 8B : naissances repoussees
	TArray<FSimFiliation>        Filiations;        // phase 8B : enfants hors mariage
	TArray<FSimCarer>            Carers;            // phase 8B : qui garde les petits aujourd'hui, tries par PNJ
	TArray<FSimApprentice>       Apprentices;       // phase 8B : tries par PNJ
	TArray<FNpcId>               OrphansAlone;      // phase 8B : enfants sans aucun grand chez eux
	TArray<FSimInheritance>      Inheritances;      // phase 8B : les heritages et leurs raisons (vingt ans)
	TArray<TArray<FSimFact>>     Facts;             // phase 8C : les carnets, PARALLELE a Population (peut etre plus court) ; 24 lignes contigues au plus
	TArray<FSimPardon>           Pardons;           // phase 8C : rancunes adoucies, triees par (qui, envers qui)
	TArray<FSimTold>             Told;              // phase 8C : ce qui a deja ete dit a qui (soixante jours)

	TArray<FSimHiddenDeath>      HiddenDeaths;      // phase 9 : morts pas encore decouvertes
	TArray<FSimGrievance>        Grievances;        // phase 9 : qui en veut a qui, tries par (Holder, Target)
	TArray<FSimInjury>           Injuries;          // phase 9 : les plaies ouvertes, triees par PNJ
	TArray<FSimBodyMarks>        BodyMarks;         // phase 9 : cicatrices et sequelles, triees par PNJ (gardees apres la mort)
	uint32                       LastFightNumber = 0;   // phase 9 : pour que chaque combat ait ses propres tirages
	TArray<FSimLoot>             Loot;              // phase 9 : ce que les voleurs gardent chez eux, trie par voleur
	TArray<FSimMissing>          Missing;           // phase 9 : ce que les foyers constateront au matin. Sans nom
	TArray<FSimBurntHouse>       BurntHouses;       // phase 9 : maisons inutilisables, triees par maison
	TArray<FSimPlot>             Plots;             // phase 9 : projets de meurtre, tries par auteur
	TArray<FSimCorpse>           Corpses;           // phase 9 : corps pas encore trouves
	TArray<FSimConfession>       Confessions;       // phase 9 : aveux faits de soi-meme
	TArray<FSimClue>             Clues;             // phase 9B : ce qui reste sur place. Jamais de nom
	TArray<FSimOffice>           Offices;           // phase 9B : prevot, sergents, juge
	TArray<FSimCase>             Cases;             // phase 9B : les affaires, par Id
	uint32                       LastCaseId = 0;
	TArray<FSimSentence>         Sentences;         // phase 9B : enfermes ou exposes en ce moment
	TArray<FSimBlackmail>        Blackmails;        // phase 9B
	TArray<FSimOutlaw>           Outlaws;           // phase 9C : au camp, ou partis
	TArray<FSimPlayerLaw>        PlayerLaw;         // phase 9C : joueurs sommes, au cachot ou hors-la-loi
	TArray<FSimPlayerGood>       PlayerGoods;       // phase 9C : ce que les joueurs portent
	TArray<FSimPlayerDeal>       PlayerDeals;       // phase 10E : marchandages du jour
	TArray<FSimPlayerTask>       PlayerTasks;       // phase 10E : un chargement a porter
	TArray<FSimPlayerLoan>       PlayerLoans;       // phase 10E : prets entre un joueur et un habitant
	TArray<FSimPlayerSeen>       PlayerSeen;        // phase 10E : dernier jour connecte
	TArray<FSimPlayerShop>       PlayerShops;       // phase 10E : leurs ateliers
	FPlayerTradeStats            PlayerTradeStats;  // jamais sauvegarde
	TArray<FSimAnimal>           Animals;           // phase 10A : les grosses betes, triees par numero
	TArray<FSimFlock>            Flocks;            // phase 10A : les petites, par maison et par espece
	FSimCommons                  Commons;
	uint32                       NextAnimalId = 0;
	TArray<FSimHousePlan>        HousePlans;        // phase 10A : la bourse et le projet de chaque foyer, tries par maison
	TArray<FSimShop>             Shops;             // phase 10A : les ateliers ouverts chez soi
	TArray<FSimTownDuty>         TownDuties;        // phase 10A : fossoyeur, bourreau, crieur, visites du guerisseur
	bool                         bTradesSeeded = false;
	TArray<FSimDebt>             Debts;             // phase 10B : les contrats, tries par debiteur
	TArray<FSimPledge>           Pledges;
	TArray<FSimSellerPrice>      Sellers;           // phase 10B : tries par (bien, lieu)
	TArray<FSimHire>             Hires;             // phase 10B : tries par employe
	TArray<FSimOrder>            Orders;            // les commandes, par ordre d'arrivee
	TArray<FSimFault>            Faults;            // ce qui cloche chez les gens, sans nom de coupable
	TArray<FSimBought>           Bought;            // le dernier vendeur, tries par (lieu, bien)
	TArray<FSimSeeker>           Seekers;           // ce matin : qui cherche une journee
	TArray<FSimWanted>           Wanted;            // et qui veut des bras
	TArray<FSimStall>            Stalls;            // les biens en route vers le marche, ou sur la place
	TArray<int32>                Going;             // le prix ordinaire de chaque bien, refait chaque semaine
	FSimLord                     Domain;            // phase 10C : le seigneur, sa grange, sa derniere decision
	FLordStats                   LordStats;         // jamais sauvegarde
	TArray<uint16>               Worry;             // phase 10C : la peur de manquer, PARALLELE a Locations (peut etre plus court)
	TArray<uint8>                Withhold;          // phase 10C : foyers qui gardent leur grain, idem
	FSimCrisis                   Crisis;
	FCrisisStats                 CrisisStats;       // jamais sauvegarde
	FName                        Country;           // phase 10C : le nom du pays
	FSimMint                     Mint;
	FMintStats                   MintStats;         // jamais sauvegarde
	TArray<FSimHoard>            Hoards;            // phase 10C : l'argent enterre. Compte dans TotalMoney
	TArray<FSimPupil>            Pupils;            // phase 10C : ce que chacun sait lire, trie par PNJ
	FSchoolStats                 SchoolStats;       // jamais sauvegarde
	bool                         bSchoolSeeded = false;
	TArray<FSimTown>             Towns;             // phase 10D : les autres villes, resumees
	FTownStats                   TownStats;         // jamais sauvegarde
	TArray<FSimJourney>          Journeys;          // phase 10D : tries par PNJ
	TArray<FSimPriceBelief>      PriceBeliefs;      // phase 10D : tries par (qui, ville, bien)
	TArray<FSimSickWait>         SickWaits;         // phase 10D : une maladie qui attend un voyageur
	FJourneyStats                JourneyStats;      // jamais sauvegarde
	TArray<FSimAdventurer>       Adventurers;       // phase 10D : tries par PNJ
	TArray<FSimContract>         Contracts;         // phase 10D : par ordre d'arrivee
	FSimGuild                    Guild;             // phase 10D : sa caisse compte dans TotalMoney
	FAdventureStats              AdventureStats;    // jamais sauvegarde
	int32                        MarketLevel = 1000;// l'argent du village par bouche, pour mille du depart
	TMap<uint32, int32>          HerdWinterKg;      // DERIVE : ration d'un mois d'hiver, par maison. Recherche seulement
	TArray<FSimHomeNeeds>        HomeNeeds;         // phase 10A : ce qui s'use et manque, trie par maison
	int64                        MoneyAway = 0;     // phase 9C : l'argent emporte par ceux qui sont partis
	FSimCrimeBook                Crimes;            // phase 9 : la verite, fermee (SimCrimeTruth.h)

	// ---------- Derive : jamais sauvegarde, reconstruit ----------
	FSimIdIndex                  IndexById;         // Id -> position dans Population
	TMap<uint64, TArray<int32>>  OpinionsByPair;    // cle de paire -> positions dans Opinions
	TMap<uint32, TArray<int32>>  MemoriesByOwner;   // Id -> positions dans Memories
	TMap<uint32, TArray<uint32>> ChildrenByParent;  // Id d'un parent -> Id de ses enfants
	TMap<FGuid, int32>           PlayerLinkByGuid;  // UUID -> position dans PlayerCharacters
	TArray<int32>                LedgerByGood;      // indice de marchandise -> position dans Ledger
	FGoodIndex                   DrinkGood;         // "Biere" resolu une fois : on ne cherche jamais un nom pendant le tick
	FSimEconomyIndex             Eco;               // cultures, plats, outils, halle : meme raison
	int32                        MouthsTotal = 0;        // somme des Mouths des maisons
	int32                        MouthsWithoutLand = 0;  // celles des foyers sans champ : ils vivent de la halle
	FIntPoint                    VillageCenterMeters = FIntPoint::ZeroValue;   // milieu des maisons
	FLocationId                  RelaxLocation;     // la taverne (premier lieu de type "Tavern")
	TMap<uint32, int32>          MoodByNpc;         // phase 7 : Id -> position dans Moods (recherche seulement)
	TArray<int32>                MoodOfIndex;       // phase 7 : derive, PARALLELE au debut de Population : position dans Moods, ou INDEX_NONE
	TArray<int32>                MarksOfIndex;      // phase 7 : derive, idem pour LifeMarks (une decision les lit sans recherche)
	TArray<uint32>               BirthValues;       // phase 7 : valeurs de naissance, 4 x 8 bits, PARALLELE a Population
	TArray<int32>                ParcelByLocation;  // position d'un lieu (maison OU champ) -> position dans Parcels, INDEX_NONE sinon
	TArray<TArray<FSimLinkRef>>  LinksOfIndex;      // phase 8 : PARALLELE a Population : ses liens (SharedTime) dans Opinions
	TArray<FSimCloseLinks>       CloseOfIndex;      // phase 8 : PARALLELE a Population : ses 4 liens les plus forts
	TArray<FSimTime>             RelaxUntil;        // phase 8 : PARALLELE a Population : fin de sa soiree a la taverne (verifiee a la lecture)
	FSimTime                     RelaxMaxEnd = 0;   // phase 8 : la plus tardive de ces fins : avant, personne n'est a la taverne (filtre rapide)
	TArray<TArray<FSimOccupant>> OccupantsOfLocation; // phase 8 : PARALLELE a Locations : qui y fait une activite partagee, trie par Id (nettoye a la lecture)
	TArray<TArray<int32>>        NeighboursOfLocation; // phase 8 : PARALLELE a Locations : les 6 maisons les plus proches d'une maison
	int32                        NeighboursBuiltFor = -1; // phase 8 : nombre de lieux quand les voisins ont ete calcules

	TMap<FIntPoint, TArray<FSimTrip>> TripsByCell;  // phase 8 : trajets en cours par cellule, tries par Id (nettoyes a la lecture et chaque nuit)
	TMap<uint32, TArray<int32>>  ServicesByOwner;   // phase 8 : Id -> positions dans Services
	TArray<uint64>               ServiceMask;       // derive, parallele a Population : un bit par bienfaiteur possible (un bit en trop ne coute qu'une lecture)
	TMap<int32, TArray<int32>>   PeopleByBirth;     // phase 8 : (tranche de cinq ans de naissance, sexe) -> positions dans Population
	TSet<uint64>                 ToldKeys;          // phase 8C : les cles de Told (recherche seulement)
	TArray<uint64>               FactMask;          // phase 8C, derive : parallele a Facts. Un bit par coupable possible ; 0 : rien a lire
	TArray<FSimHelpRequest>      HelpRequests;      // phase 8 : demandes d'aide de ce matin, triees (type, demandeur)

	TArray<FSimFaith>            Faiths;            // phase 11A : PARALLELE a Population. Sauvegarde. Vide : phase coupee
	FSimCult                     Cult;              // phase 11A : le lieu sacre, l'ecole du village. Sauvegarde
	TArray<FSimExplanation>      Explanations;      // phase 11A : les derniers malheurs, expliques. Sauvegarde, borne
	FSimRealm                    Realm;             // phase 11B : les pays, leurs lois, leurs cours. Sauvegarde
	TArray<FSimGroup>            Groups;            // phase 11C, tries par Id. Sauvegarde
	TArray<FSimMember>           Members;           // tries par personne puis par groupe. Sauvegarde
	uint32                       LastGroup = 0;
	bool                         bSocietySeeded = false;
	TArray<int32>                JobEmptySince;     // par metier : le jour ou il n'y a plus eu personne ; 0 : quelqu'un
	FSimAssembly                 Assembly;          // le maire, l'assemblee, ses decisions. Sauvegarde
	TArray<FSimBond>             Bonds;             // la servitude, triee par personne. Vide hors des pays barbares. Sauvegarde
	TArray<FSimRank>             Ranks;             // ceux qui ne sont pas du commun, tries par personne. Sauvegarde
	int32                        RankYear = 0;
	FSimLegends                  Legends;           // phase 11D : l'energie, les prieres, les branches. Sauvegarde
	FSimFeasts                   Feasts;            // phase 11D. Sauvegarde
	TArray<FSimCrater>           Craters;           // phase 12A. Sauvegarde, comme tout ce bloc
	uint32                       LastCrater = 0;
	TArray<FSimBuildState>       BuildStates;       // tries par lieu ; intacts jamais touches : absents
	TArray<FLocationId>          YieldAsked;        // jamais sauvegarde : phase 12B, le jeu doit dire ce qui tombe
	TArray<FSimBuried>           BuriedPeople;      // tries par personne
	TArray<FSimBody>             Bodies;
	TArray<FSimReaction>         Reactions;         // tries par personne
	TArray<FSimPendingReaction>  PendingReactions;  // ceux qui n'ont pas encore choisi : vide apres AdvanceSimTo
	FSimRefuge                   Refuge;
	FIntPoint                    LastDanger = FIntPoint::ZeroValue;
	int32                        CrowdUntilMinute = 0;
	FSimTime                     CrowdAt = 0;       // la prochaine vague ; 0 : aucune
	FNpcId                       FalseAlarmBy;
	FSimTime                     FalseAlarmAt = 0;
	TArray<FSimHeard>            Heard;             // phase 11E : la page de chaque joueur. Sauvegarde ; aucune regle ne la lit

	// ---------- Statistiques et journal : transitoires, ni sauvegardes ni dans l'empreinte ----------
	int32                        DailyActions[(int32)ENpcActivity::Count] = {};   // activites demarrees aujourd'hui
	int32                        DailyRecipes = 0;  // recettes terminees aujourd'hui
	bool                         bRecordActionLog = false;
	TArray<FSimActionLogEntry>   ActionLog;         // vide par le banc d'essai
	bool                         bRecordDecisions = false;
	TArray<FString>              DecisionLog;       // phase B : pourquoi tel choix (scores), pour le debug
	FNpcId                       EmotionHoldNpc;    // phase 7 : celui dont on est en train de finir ou choisir l'activite (rupture differee)
	int32                        LastErrandAlmsKg = 0;   // phase 7 : l'aumone recue par la derniere course (lue tout de suite apres)
	int64                        EncountersScheduled = 0;   // phase 8 : statistiques du banc
	int64                        EncountersMet = 0;
	int64                        NeighbourGreetings = 0;
	int64                        CrossingsMet = 0;
	int64                        FamilyMeals = 0;
	int32                        TripsLastNight = 0;        // trajets encore inscrits apres le nettoyage de la nuit
	FCoupleStats                 CoupleStats;
	FHealthStats                 HealthStats;
	FFamilyStats                 FamilyStats;
	FTalkStats                   TalkStats;
	FConflictStats               ConflictStats;
	FInjuryStats                 InjuryStats;
	FTheftStats                  TheftStats;
	FFireStats                   FireStats;
	FPlotStats                   PlotStats;
	FSightStats                  SightStats;
	FJusticeStats                JusticeStats;
	FOutlawStats                 OutlawStats;
	FCraftStats                  CraftStats;
	FAnimalStats                 AnimalStats;
	FTradeStats                  TradeStats;
	FDebtStats                   DebtStats;
	FMarketStats                 MarketStats;
	FHireStats                   HireStats;
	FOrderStats                  OrderStats;
	FFaithStats                  FaithStats;
	FRealmStats                  RealmStats;
	FGroupStats                  GroupStats;
	FAssemblyStats               AssemblyStats;
	FBondStats                   BondStats;
	FRankStats                   RankStats;
	FLegendStats                 LegendStats;
	FFeastStats                  FeastStats;
	FDisasterStats               DisasterStats;
	TArray<FSimTalkRecord>       TalkLog;           // phase 8C : le journal des conversations, si Talk.bRecordTalks
	TArray<FSimScene>            Scenes;            // phase 8D : ce qui s'est dit dans les rencontres, si Talk.bRecordScenes. Le jeu vide la liste
	uint32                       SceneSerial = 0;   // transitoire
	bool                         bSceneOpen = false;   // Converse ecrit dans la derniere scene
	TArray<FSimSeenPlayer>       PlayersNear;       // phase 8D : donne par le serveur (SetPlayersNear). Transitoire

	// Pointeur DANS le tableau : invalide apres un Add.
	FNpcRecord* FindNpc(FNpcId Id) { const int32* Index = IndexById.Find(Id.Value); return Index ? &Population[*Index] : nullptr; }
	const FNpcRecord* FindNpc(FNpcId Id) const { const int32* Index = IndexById.Find(Id.Value); return Index ? &Population[*Index] : nullptr; }
};

// L'argument par defaut n'est QUE dans le header : les appels a 4 arguments compilent toujours.
VOXELAISIMULATIONMODULE_API void CreateSimWorld(FSimWorld& World, const FPopulationGenParams& Params,
	const FSimRules& Rules, uint32 NumHouseholds, const FSimWorldConfig& Config = FSimWorldConfig());
VOXELAISIMULATIONMODULE_API void    RebuildIndex(FSimWorld& World);
// Renvoie le Seq attribue (64 bits) : une activite le memorise pour reconnaitre ses evenements perimes.
VOXELAISIMULATIONMODULE_API uint64  ScheduleEvent(FSimWorld& World, FSimTime Time, ESimEventType Type,
	FNpcId Primary, FNpcId Secondary = FNpcId());
VOXELAISIMULATIONMODULE_API int32   AdvanceSimTo(FSimWorld& World, FSimTime Target);
/** Les noces elles-memes, pour l'histoire comme pour le present : liens, chronique, maison, naissances prevues, souvenirs. */
VOXELAISIMULATIONMODULE_API void    MarryCouple(FSimWorld& World, FNpcId A, FNpcId B, FSimRandom& Rng);
/** Le SEUL chemin vers la mort d'un PNJ : place liberee, chronique, souvenirs des proches. Faux s'il etait deja mort.
 *  bKnown = false : personne n'est prevenu, jusqu'a RevealDeath. */
VOXELAISIMULATIONMODULE_API bool    KillNpc(FSimWorld& World, FNpcId Id, EChronicleType Cause = EChronicleType::Death, bool bKnown = true);
/** La mort est decouverte : souvenirs, chagrin, faits, veuvage, heritage. Une seule fois. Finder (peut etre invalide) l'a vu lui-meme. */
VOXELAISIMULATIONMODULE_API bool    RevealDeath(FSimWorld& World, FNpcId Id, FNpcId Finder = FNpcId());
/** Chaque nuit : un absent depuis plus d'un an est declare mort. */
VOXELAISIMULATIONMODULE_API void    RevealLongAbsences(FSimWorld& World);
VOXELAISIMULATIONMODULE_API bool    IsDeathHidden(const FSimWorld& World, FNpcId Id);
/** Ce que les AUTRES croient. Pour ce qui se passe vraiment, lire State.bAlive. */
inline bool IsBelievedAlive(const FSimWorld& World, const FNpcRecord& R) { return R.State.bAlive || (World.HiddenDeaths.Num() > 0 && IsDeathHidden(World, R.Identity.Id)); }
inline bool IsBelievedNpc(const FSimWorld& World, const FNpcRecord& R) { return R.Identity.Kind == ENpcKind::Npc && IsBelievedAlive(World, R); }
/** Le bloc de la version 17. A part : un essai fabrique de vieilles sauvegardes en le retirant. */
VOXELAISIMULATIONMODULE_API void SerializeCraftBlock(FArchive& Ar, FSimWorld& World);
/** Le bloc de la version 18, apres lui. */
VOXELAISIMULATIONMODULE_API void SerializeMarketBlock(FArchive& Ar, FSimWorld& World);
VOXELAISIMULATIONMODULE_API bool    SerializeSimWorld(FArchive& Ar, FSimWorld& World);
VOXELAISIMULATIONMODULE_API FString FormatChronicle(const FSimWorld& World, int32 MaxLines);
