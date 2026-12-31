#pragma once

#include "CoreMinimal.h"
#include "Npc/NpcRecord.h"
#include "Sim/SimEmotion.h"

struct FSimWorld;

// =====================================================================
//  Phase 8C : ce que l'on sait, ce que l'on dit.
//
//  Chaque habitant tient un CARNET de 24 faits au plus. Un fait nait chez ses temoins, puis passe de bouche a oreille :
//  a chaque relais la certitude baisse, un detail peut changer, l'acte lui-meme jamais. Rien ne dit a personne qu'un fait
//  est faux : la verite n'est ecrite nulle part dans le carnet.
//  La REPUTATION n'est pas stockee : c'est une raison d'opinion, calculee sur le carnet de celui qui juge.
//  Coupee (bEnabled = false) : la simulation est identique a la phase 8B.
// =====================================================================

// Les actes. Valeurs SAUVEGARDEES : ajouter a la fin, juste avant Count, avec une ligne dans le tableau de SimTalk.cpp.
enum class EFactType : uint8
{
	None = 0,
	Helped = 1,               // Object : celui qui a ete aide
	RefusedHelp = 2,          // Object : celui qui demandait
	AteSeeds = 3,             // Object : la maison
	FledFamily = 4,           // Object : l'enfant laisse
	TookLand = 5,             // Object : celui qui la voulait
	HeirQuarrel = 6,          // Object : l'heritier qui conteste
	DefiedFamily = 7,         // Object : celui qui avait dit non
	Affair = 8,               // Subject et Object : les deux (plus petit Id d'abord)
	UnrecognisedCouple = 9,   // idem
	UnrecognisedChild = 10,   // Object : l'enfant
	Lied = 11,
	Sick = 12,                // Object : la maladie + 1
	BroughtSickness = 13,     // Object : la maladie + 1. Une croyance, souvent fausse
	Birth = 14,               // Object : la mere
	Marriage = 15,            // Subject et Object : les maries
	Death = 16,
	DugHole = 17,             // Object : la cellule (PackFactCell)
	HelpedVillage = 18,       // inactif : aucun acte de joueur n'est encore vu par la simulation (phase 12)
	Killed = 19,              // Object : la victime. Inactif avant la phase 9, essaye a la main
	// Phase 9. Object : la personne visee, sauf mention contraire.
	Stole = 20, Threatened = 21, Sabotaged = 22, Struck = 23, SetFire = 24,
	FalseWitness = 25,        // Object : celui qu'il a accuse a tort
	PaidJudge = 26,           // Object : le prevot paye
	JudgedGuilty = 27,        // Object : 0
	Outlaw = 28,              // Object : 0
	HelpsOutlaw = 29,         // Object : le hors-la-loi
	// Phase 10B.
	Owes = 30,                // Object : celui a qui il doit
	DoesNotPay = 31,          // Object : celui qui attend son du
	Usury = 32,               // Object : celui qui a rendu trop
	Cheated = 33,             // Object : celui qui a ete trompe
	GoodMaker = 34,           // Object : 0
	HoardsGrain = 35,         // Object : 0
	DearSeller = 36,          // Object : celui qui a paye trop cher
	SeeksWork = 37,           // Object : 0
	SeeksHands = 38,          // Object : 0
	// Phase 10C.
	LordGave = 39,            // Object : 0. Subject : le seigneur
	LordRefused = 40,         // Object : 0
	TaxCheat = 41,            // Object : 0
	Rioted = 42,              // Object : 0. Subject : le meneur
	BrokeTaboo = 43,          // phase 11A. Object : 0
	Unbeliever = 44,          // Object : 0. Un secret
	SawSign = 45,             // Object : 0. Subject : un porteur
	BrokeAsylum = 46,         // Object : celui que l'asile protegeait. Subject : le juge
	ChangedFaith = 47,        // Object : 0
	Heresy = 48,              // phase 11B. Object : celui qui s'en plaint
	VotedAgainst = 49,        // phase 11C. Object : le seigneur
	JoinedGroup = 50,         // Object : le groupe
	JoinedSecret = 51,        // Object : le groupe. Connu des seuls membres
	Exploit = 52,             // phase 11D. Object : EExploit
	GodsAreMen = 53,          // il dit que les « dieux » sont des gens. On y voit de l'orgueil
	WonContest = 54,          // Object : EContest
	FeastedInDearth = 55,
	Emptied = 56,             // il est tombe, sans fievre ni blessure
	SaysMasterFell = 57,      // il raconte qu'un grand maitre est tombe
	StrangerAtPrayer = 58,    // phase 11E. Object : 0. Subject : un joueur, vu a une ceremonie
	SavedLife = 59,           // phase 12A. Object : celui que Subject a sorti des gravats
	Razed = 60,               // Object : la cellule. Subject a detruit, ou on le croit
	CriedWolf = 61,           // il a crie au danger, et il n'y avait rien
	Count
};

// Ce que vaut chaque type. Donnees : une ligne par type, aucun code a ajouter pour un acte simple.
struct FFactDef
{
	const TCHAR* Name;
	int16 Opinion;            // sur Subject, a pleine certitude
	int16 Sensitivity;        // 0..1000 : confiance demandee pour en parler
	int16 Importance;         // 0..1000 : envie d'en parler
	uint16 MemoryDays;        // apres ce temps, il n'y pense plus
	ESimValue Value;          // la valeur que l'acte blesse (Count : aucune). L'opinion est multipliee par valeur / 50
	bool bBoth;               // Subject et Object ont fait l'acte ensemble
	bool bFamilyOnly;         // ne compte que si l'acte touche ma famille ou ma maison
	bool bOneAuthor;          // un seul auteur possible pour cet Object : deux noms differents se contredisent
};
VOXELAISIMULATIONMODULE_API const FFactDef& FactDef(EFactType Type);

// Un fait dans un carnet : 16 octets.
struct FSimFact
{
	FNpcId    Subject;            // de qui on parle
	uint32    Object = 0;         // selon le type
	FNpcId    Source;             // qui me l'a dit ; moi-meme si je l'ai vu
	uint16    DayFromBirth = 0;   // jour du fait, compte depuis MA naissance ; 0 s'il est plus ancien que moi
	EFactType Type = EFactType::None;
	uint8     Trust = 0;          // 5 bits hauts : certitude ; 3 bits bas : relais

	int32 Certainty() const { const int32 C = Trust >> 3; return C >= 31 ? 1000 : C * 32; }
	int32 Relays() const { return Trust & 7; }
	void  SetTrust(int32 InCertainty, int32 InRelays) { Trust = (uint8)((FMath::Clamp((InCertainty + 16) / 32, 0, 31) << 3) | FMath::Clamp(InRelays, 0, 7)); }
};
static_assert(sizeof(FSimFact) == 16, "FSimFact : 16 octets");

// Une rancune adoucie. Triee par (Holder, Target). Seulement pour ceux qui ont pardonne quelque chose.
struct FSimPardon
{
	FNpcId Holder;
	FNpcId Target;
	uint16 PerMille = 0;      // part de la rancune effacee
	uint8  bApologised = 0;   // il s'est deja excuse : une seule fois
};

// « Je te l'ai deja dit » : une nouvelle n'est racontee qu'une fois a la meme personne. Oublie apres TalkRules.ToldDays.
struct FSimTold
{
	uint64 Key = 0;
	int32  Day = 0;
};

struct FTalkRules
{
	bool  bEnabled = true;
	bool  bAffairs = true;
	bool  bLies = true;
	bool  bRecordTalks = false;       // journal transitoire (tests, VoxelAI.Rumour)
	int32 RecordMax = 20000;
	bool  bRecordScenes = false;      // phase 8D : garder ce qui se dit dans les rencontres, pour le montrer (World.Scenes)
	int32 HearMeters = 8;             // [D] un joueur a cette distance entend une voix normale : il compte comme une oreille

	int32 MaxFacts = 24;
	int32 MaxItems = 5;               // un plafond, pas un objectif : le frein est DesireMin
	int32 MaxItemsCrossing = 1;
	int32 DesireMin = 250;            // [P]
	int32 FreshDays = 30;
	int32 GrudgeFresh = 250;          // un vieux grief reste frais avec ses propres enfants. 800 x 250 / 1000 x 1,3 = 260 : un parent moyen passe
	                                  // juste DesireMin, un parent doux se tait. A 200 (208 au mieux), seuls les plus agressifs parlaient.
	int32 SpouseFresh = 500;          // [P] ce que fait son conjoint reste une nouvelle pour lui
	int32 InterestBase = 600;
	int32 InterestKnows = 400;        // il connait le sujet
	int32 InterestTrade = 200;        // meme metier
	int32 InterestDanger = 300;       // maladie, trou
	int32 InterestFamily = 300;       // sa famille est touchee
	int32 ContemptDesire = 200;

	int32 SpeakBase = 400;
	int32 SpeakPerSensitivity = 400;
	int32 PreferListener = 30;        // il previent un proche du coupable s'il le prefere d'autant de points
	int32 TrustBase = 500;
	int32 TrustPerOpinion = 4;
	int32 LiarPenalty = 300;
	int32 TrustMin = 50;
	int32 TrustMax = 950;
	int32 RelayPerMille = 950;
	int32 ForgetUnder = 100;
	int32 ConfirmCap = 900;
	int32 SureOver = 700;             // au-dela, une version contraire fait un menteur
	int32 LoserPerMille = 300;        // la version la moins credible perd 30 %
	int32 PeriodDays = 15;
	int32 RelayLoss = 100;            // reputation : 1000 - 100 x relais

	int32 DistortPerMille = 120;      // [P]
	int32 DistortPersonWeight = 1;    // trois fois plus rare que la date ou le lieu
	int32 DistortOtherWeight = 3;

	int32 ReputationMin = -60;
	int32 ReputationMax = 40;
	int32 NotableService = 30;        // un service moins lourd ne fait pas parler

	int32 PassEmotionPerMille = 200;  // [P]
	int32 PassEmotionOpinion = 20;
	int32 PassEmotionMin = 40;
	int32 PassEmotionDays = 5;
	int32 JealousyForce = 900;
	int32 JealousyDays = 60;
	int32 ContemptForce = 400;
	int32 ContemptDays = 90;
	int32 ContemptValue = 60;

	int32 ForgiveService = 150;       // [P] rancune -15 %
	int32 ForgiveAlliance = 400;
	int32 ForgiveApology = 250;
	int32 ForgiveMurderDivisor = 3;
	int32 ToldDays = 60;

	int32 SickKnownDays = 14;
	int32 CulpritSick = 3;            // malades connus en CulpritDays jours : certains cherchent un coupable
	int32 CulpritDays = 10;
	int32 CulpritPerMille = 200;
	int32 CulpritCertainty = 350;

	int32 AffairSpouseOpinion = 20;     // [P] affection SANS la ligne « conjoint » (+40) : le 10 du document, bonus compris, n'arrive jamais
	int32 AffairOpinion = 40;           // [P] hors famille, l'estime mutuelle ne depasse guere 47 : 50 donnait zero liaison en vingt ans
	int32 AffairScore = 0;              // [P] mesure : 6 a 14 pour mille des couples par an
	int32 AffairEndOpinion = 20;
	int32 AffairSeenPerMille = 30;    // [P] par occupant et par rencontre des amants
	int32 NightCertainty = 600;
	int32 NightMistakePerMille = 100; // la nuit, il croit reconnaitre un parent

	int32 HoleSightMeters = 100;
	int32 HolePlayerMeters = 60;
	int32 HoleMyLandFactor = 4;
};

// Le journal des conversations : transitoire, ni sauvegarde ni dans l'empreinte. Seulement si bRecordTalks.
enum class ETalkOutcome : uint8 { Witnessed, Learned, Confirmed, Echo, Weak, Lost, Doubted, LiarFound, Denied, Count };
enum class EDistortion : uint8 { None, Date, Place, Person, Count };
struct FSimTalkRecord
{
	int32     Minute = 0;
	FNpcId    From;               // = To pour un temoin
	FNpcId    To;
	EFactType SaidType = EFactType::None;
	EFactType Type = EFactType::None;
	FNpcId    SaidSubject;        // la version de celui qui parle
	uint32    SaidObject = 0;
	int32     SaidDay = 0;
	FNpcId    HeardSubject;       // ce que l'autre a compris
	uint32    HeardObject = 0;
	int32     HeardDay = 0;
	int16     SaidCertainty = 0;
	int16     HeardCertainty = 0;
	uint8     Relays = 0;
	EDistortion Distortion = EDistortion::None;
	ETalkOutcome Outcome = ETalkOutcome::Learned;
	bool      bLie = false;
};

// Phase 8D : ce qui s'est VRAIMENT dit pendant une rencontre, pour que le jeu puisse le montrer. Transitoire : ni sauvegarde,
// ni dans l'empreinte ; le jeu les prend et vide la liste. Rien ici ne decide de quoi que ce soit.
struct FSimSceneLine
{
	FSimFact Fact;                // la version de CELUI QUI PARLE (vraie ou non : personne ne le dit au jeu)
	int32    Day = 0;             // jour absolu du fait, selon lui
	bool     bFromA = true;
	bool     bDenied = false;     // « ce n'est pas vrai » : il nie sa faute devant quelqu'un qui l'accuse
};
struct FSimScene
{
	uint32      Serial = 0;
	FSimTime    Time = 0;
	FNpcId      A, B;
	FLocationId Where;            // invalide : ils se croisent en chemin
	FIntPoint   Meters = FIntPoint::ZeroValue;
	TArray<FSimSceneLine> Lines;  // vide : ils se sont seulement salues
	bool        bLand = false;    // ils ont parle de la terre et du temps
};

struct FTalkStats
{
	int64 Talks = 0, Told = 0, Withheld = 0, Distorted = 0, Confirmed = 0, Echoes = 0;
	int64 ToldByType[(int32)EFactType::Count] = {};
	int64 BornByType[(int32)EFactType::Count] = {};
	int32 Truths = 0, Silences = 0, Lies = 0, Embellished = 0, Accused = 0, Denied = 0, LiarsFound = 0;
	int32 Affairs = 0, AffairsEnded = 0, AffairsSeen = 0, SpousesTold = 0, FalseJealousy = 0;
	int32 Apologies = 0, Accepted = 0, Forgiven = 0, Culprits = 0, Grudges = 0;
	int64 CoupleMonths = 0;
	// Ou s'arretent les tentations, en personnes x mois : mal marie, attirance permise, estime des deux cotes, freins passes chez les deux.
	int64 Temptation[4] = {};
	int32 TemptationBest = -100;     // la plus forte estime mutuelle vue chez un mal marie
};

// Un joueur vu pres d'un trou.
struct FSimSeenPlayer { FNpcId Npc; FIntPoint Meters = FIntPoint::ZeroValue; };

VOXELAISIMULATIONMODULE_API bool TalkOn(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API uint32 PackFactCell(FIntPoint Meters);
VOXELAISIMULATIONMODULE_API FIntPoint UnpackFactCell(uint32 Cell);

// ---------- Lire son carnet ----------
VOXELAISIMULATIONMODULE_API TConstArrayView<FSimFact> FactsOf(const FSimWorld& World, FNpcId Id);
/** Il connait cet acte (Object 0 : n'importe lequel). Pour un acte a deux, l'ordre ne compte pas. */
VOXELAISIMULATIONMODULE_API const FSimFact* FindFact(const FSimWorld& World, FNpcId Holder, EFactType Type, FNpcId Subject, uint32 Object = 0);
/** Le jour absolu d'un fait de ce carnet. */
VOXELAISIMULATIONMODULE_API int32 FactDay(const FNpcRecord& Holder, const FSimFact& Fact);
/** La raison d'opinion « Reputation » : ce que Holder a appris de Target. */
VOXELAISIMULATIONMODULE_API int32 ReputationValue(const FSimWorld& World, const FNpcRecord& Holder, FNpcId Target, FSimTime Now);
/** Confiance de Listener dans la parole de Speaker, 50..950. */
VOXELAISIMULATIONMODULE_API int32 TrustPerMille(const FSimWorld& World, FNpcId Listener, FNpcId Speaker);
VOXELAISIMULATIONMODULE_API bool KnowsSick(const FSimWorld& World, FNpcId Holder, FNpcId Patient);
VOXELAISIMULATIONMODULE_API bool KnowsSickHome(const FSimWorld& World, const FNpcRecord& Holder, FLocationId Home);
/** 1000 = neutre ; moins s'il meprise quelqu'un de cette maison. */
VOXELAISIMULATIONMODULE_API int32 ContemptPerMille(const FSimWorld& World, const FNpcRecord& Me, FLocationId Home);

// ---------- Voir ----------
VOXELAISIMULATIONMODULE_API void WitnessFact(FSimWorld& World, FNpcId Witness, EFactType Type, FNpcId Subject, uint32 Object, int32 Certainty = 1000);
/** Tous ceux de cette maison (10 ans et plus) l'ont vu. */
VOXELAISIMULATIONMODULE_API void WitnessHome(FSimWorld& World, FLocationId Home, EFactType Type, FNpcId Subject, uint32 Object, int32 Certainty = 1000);
VOXELAISIMULATIONMODULE_API void TalkOnService(FSimWorld& World, FNpcId Owner, FNpcId Helper, int32 Weight);
VOXELAISIMULATIONMODULE_API void TalkOnMarriage(FSimWorld& World, FNpcId A, FNpcId B);
VOXELAISIMULATIONMODULE_API void TalkOnBirth(FSimWorld& World, FNpcId Child, FNpcId Mother, FNpcId Father);
VOXELAISIMULATIONMODULE_API void TalkOnDeath(FSimWorld& World, FNpcId Dead);
/** Un trou de joueur. L'evenement du terrain ne dit pas QUI : on accuse le joueur visible le plus proche du trou. */
VOXELAISIMULATIONMODULE_API int32 TalkOnHole(FSimWorld& World, FIntPoint CenterMeters, TConstArrayView<FSimSeenPlayer> Players);

// ---------- Dire ----------
/** Une conversation, dans les deux sens. Hearers : les autres personnes a portee de voix. */
VOXELAISIMULATIONMODULE_API int32 Converse(FSimWorld& World, FNpcId A, FNpcId B, int32 MaxItems, TConstArrayView<FNpcId> Hearers = TConstArrayView<FNpcId>());
/** Une rencontre au meme lieu (invalide : en chemin) : les amants peuvent etre vus, puis on parle. */
VOXELAISIMULATIONMODULE_API void TalkOnEncounter(FSimWorld& World, FNpcId A, FNpcId B, FLocationId Where);
/** From dit ce fait a To, sans se demander s'il en a envie. Vrai si To en retient quelque chose. */
VOXELAISIMULATIONMODULE_API bool TellFact(FSimWorld& World, FNpcId From, FNpcId To, const FSimFact& Fact, bool bLie = false);
VOXELAISIMULATIONMODULE_API void TalkVillageDay(FSimWorld& World);

// ---------- Les joueurs qui ecoutent (phase 8D) ----------
/** Le serveur dit ou sont les joueurs, entre deux tranches de temps : la simulation ne lit jamais leur position d'elle-meme.
 *  Comme un cratere, cela change la suite de l'histoire, et c'est voulu : on se tait devant un inconnu. */
VOXELAISIMULATIONMODULE_API void SetPlayersNear(FSimWorld& World, TConstArrayView<FSimSeenPlayer> Players);
/** From accepterait-il de dire ce fait devant Listener ? La regle de 12.3, la meme que pour un habitant. */
VOXELAISIMULATIONMODULE_API bool MaySayBefore(const FSimWorld& World, FNpcId From, FNpcId Listener, const FSimFact& Fact);
/** Une rencontre tout de suite, comme si elle etait prevue (commande VoxelAI.TalkHere). La scene s'ajoute a World.Scenes. */
VOXELAISIMULATIONMODULE_API bool ForceTalk(FSimWorld& World, FNpcId A, FNpcId B, FIntPoint Meters);

// ---------- Pardonner ----------
VOXELAISIMULATIONMODULE_API void Forgive(FSimWorld& World, FNpcId Holder, FNpcId Target, int32 PerMille);
VOXELAISIMULATIONMODULE_API int32 PardonOf(const FSimWorld& World, FNpcId Holder, FNpcId Target);

VOXELAISIMULATIONMODULE_API void    RebuildTalkDerived(FSimWorld& World);
VOXELAISIMULATIONMODULE_API bool    ValidateTalk(const FSimWorld& World, FString& OutError);
VOXELAISIMULATIONMODULE_API FString DescribeTalk(const FSimWorld& World);
VOXELAISIMULATIONMODULE_API FString FormatFact(const FSimWorld& World, const FNpcRecord& Holder, const FSimFact& Fact);
VOXELAISIMULATIONMODULE_API FString FormatTalkSheet(const FSimWorld& World, FNpcId Id);
/** L'arbre d'une rumeur, porteur par porteur. */
VOXELAISIMULATIONMODULE_API FString FormatRumour(const FSimWorld& World, EFactType Type, FNpcId Subject, uint32 Object);
/** Les faits les plus connus du village, pour choisir lequel suivre. */
VOXELAISIMULATIONMODULE_API FString ListRumours(const FSimWorld& World, int32 Max);

VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimFact& F);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimPardon& P);
VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimTold& T);
