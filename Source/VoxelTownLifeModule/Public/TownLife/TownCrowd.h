#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TownLife/TownIdle.h"
#include "TownLife/TownInterior.h"
#include "TownLife/TownPopulation.h"
#include "TownLife/TownResidentActor.h"
#include "TownCrowd.generated.h"

class AChunckManager;
struct FSimFieldView;
struct FTownGatherView;
class UPointLightComponent;
struct FSimTalkView;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UTownCharacterSet;
struct FSettlementPlan;
enum class ETownActivity : uint8;

// =====================================================================
//  VIE DES VILLES, phase 3 : la foule visible autour des joueurs de CETTE machine.
//
//  Rien n'est replique : chaque machine qui a un ecran calcule la meme foule a partir de la population (graine du
//  monde) et de l'heure (horloge repliquee). Pas de collision : les silhouettes sont des fantomes.
//
//  Trois etages, du plus rare au plus frequent :
//   1) toutes les 0,5 s : les CANDIDATS (habitants dont un lieu est a moins de Rayon + 100 m d'un joueur), puis les
//      ACTIFS (candidats dehors ou en chemin maintenant, ou dans la demi-seconde qui vient) ;
//   2) a chaque image : la position des actifs (arret dehors, ou point de l'itineraire), les MaxShown plus proches ;
//   3) les itineraires par les rues, calcules a la demande dans un budget de temps par image, gardes en cache.
//
//  Phase 7 : sur place, chacun s'occupe (TownIdle.h : rondes, jeux, discussions), et la foule REAGIT a la pluie, au
//  danger et au joueur (TownCrowdReact.cpp).
//
//  Phase 8 : les personnages animes font les GESTES de ce qu'ils font (TownCrowdGesture.cpp choisit, TownGesture.h dessine).
//
//  Les plus proches (TownLife.MaxAnimated, a moins de TownLife.AnimRadius) sont des personnages animes
//  (ATownResidentActor) ; les autres restent des silhouettes.
//
//  Silhouettes : une ISM par metier et par corps (homme : cylindre, femme : cone), une ISM pour les tetes. Couleur
//  par metier (materiau de base du moteur, parametre « Color »).
// =====================================================================

struct FTownCrowdStats
{
	int32 Candidates = 0;
	int32 Active = 0;
	int32 Shown = 0;
	int32 Animated = 0;          // parmi les affiches : en personnage anime
	float NearestM = -1.f;       // distance (m) de l'affiche le plus proche d'un joueur (-1 : personne)
	double GameFrameMs = 0.0;    // duree d'une image du jeu (moyenne glissante, tout compris)
	int32 Walking = 0;           // parmi les affiches
	int32 WaitingRoute = 0;      // en chemin, caches en attendant leur itineraire
	int32 LateWalkers = 0;       // encore en chemin apres l'heure d'arrivee prevue (itineraire plus long que prevu)
	int32 RoutesCached = 0;
	int32 RoutesBuilt = 0;       // depuis le debut
	int32 RoutesFailed = 0;      // sans chemin par les rues : ligne droite
	int32 Jumps = 0;             // silhouettes deplacees plus vite qu'on ne marche, d'une image a l'autre (depuis le debut)
	float JumpMaxCm = 0.f;
	double RouteMsTotal = 0.0;
	double RouteMsMax = 0.0;
	double FrameMsAvg = 0.0;     // cout d'une image (moyenne glissante)
	double FrameMsMax = 0.0;     // pire image depuis le dernier releve
	double RefreshMs = 0.0;      // dernier calcul des candidats
	float NearPlayerM = -1.f;    // distance (m) du plus proche d'un joueur au sol, pas de cote compris (-1 : personne a 10 m)
	int32 Reacting = 0;          // parmi les affiches : en fuite, vers un abri, ou en reviennent
	int32 Indoors = 0;           // caches derriere une porte par une reaction
	int32 Sheltered = 0, Fled = 0, Alerted = 0;   // depuis le debut : abrites de la pluie, en fuite, gardes en alerte
	int32 Gestures[(int32)ETownGesture::Count] = {};     // personnages animes par geste (indice : ETownGesture)
	int32 Looking = 0;           // parmi eux : regardent quelqu'un
	int32 Waved = 0;             // saluts au joueur, depuis le debut
	double SpeedMin = 0.0, SpeedAvg = 0.0, SpeedMax = 0.0;   // vitesse a l'ecran des marcheurs affiches (m/s reels)
};

UCLASS(NotPlaceable, Transient)
class VOXELTOWNLIFEMODULE_API ATownCrowdActor : public AActor, public IBodyWoundView
{
	GENERATED_BODY()

public:
	ATownCrowdActor();

	// Une image : met a jour les silhouettes autour des points de vue (cm). Plan = celui d'ou vient la population.
	// PlayersCm : les personnages de TOUS les joueurs (on s'ecarte d'eux, on les regarde).
	void UpdateCrowd(const FTownPopulation& Pop, const FSettlementPlan& Plan, const AChunckManager& Manager,
		double GameSeconds, const TArray<FVector>& ViewersCm, const TArray<FVector>& PlayersCm, const TSet<uint32>& ClaimedSeeds);
	// Un danger vient d'eclater (explosion, coup qui creuse le terrain) : on s'en eloigne dans ce rayon.
	void Scare(const FVector& Cm, float RadiusCm);
	// La population a change (nouveau plan) : les indices gardes ne veulent plus rien dire.
	void ForgetPopulation();
	// Plus rien a montrer (pas de joueur local, affichage coupe).
	void HideAll();

	const FTownCrowdStats& GetStats() const { return Stats; }
	FString DescribeStats() const;
	// L'habitant affiche le plus proche de ce point (INDEX_NONE si aucun) : pour les commandes de debug.
	int32 FindShownNear(const FVector& Cm) const;
	// Le meme, enfants exclus : pour sortir un habitant de la foule et le frapper.
	int32 FindShownAdultNear(const FTownPopulation& Pop, const FVector& Cm) const;
	// La couleur de vetement d'un metier (silhouettes, personnages, habitant sorti de la foule).
	static FLinearColor GetTradeColor(ETownTrade Trade);
	// Ou est affiche cet habitant (faux s'il ne l'est pas) : pour suivre quelqu'un avec la camera.
	bool GetShown(int32 Resident, FVector& OutFeet, float& OutYaw) const;

	// PNJ, phase 5 (TownCrowdSim.cpp) : les paysans du village simule au travail, au passage en cours de leur sole et avec
	// le geste de l'etape. Memes personnages que la foule ; ils ne sont dessines qu'au champ, de Arrive a End.
	void UpdateSimWorkers(const FSimFieldView& View, const AChunckManager& Manager, double GameSeconds, double TimeScale, const TArray<FVector>& ViewersCm);
	void ReleaseSimWorkers();
	int32 NumSimWorkersShown() const { return SimBodies.Num(); }
	// PNJ, phase 8D (TownCrowdTalk.cpp) : les habitants du village simule qui se parlent, ou marchent l'un vers l'autre.
	void UpdateSimTalks(const TArray<FSimTalkView>& Talks, const AChunckManager& Manager, double GameSeconds, double TimeScale, const TArray<FVector>& ViewersCm);
	int32 NumSimTalkersShown() const { return TalkBodies.Num(); }
	// PNJ, phase 9D (TownCrowdInside.cpp) : ceux qui sont dans les batiments proches, et le batiment du prevot.
	void UpdateInside(const TArray<FTownRoomView>& Rooms, TFunctionRef<const FTownRoom*(int32)> RoomOf, const TownPrison::FSite& Prison, const TArray<FSimTalkView>& Talks,
		const AChunckManager& Manager, double GameSeconds, double TimeScale, const TArray<FVector>& ViewersCm);
	void ReleaseInside();
	// PNJ, phase 11E (TownCrowdGather.cpp) : ceremonies, assemblees et fetes, dehors.
	void UpdateGather(const TArray<FTownGatherView>& Views, const AChunckManager& Manager, double GameSeconds, double TimeScale, const TArray<FVector>& ViewersCm);
	void ReleaseGather();
	FString DescribeGather() const;
	void ResetGatherWorst() { GatherStats.WorstMs = 0.0; }
	virtual void ShowWound(uint32 Npc, uint8 Part, uint8 Severity, uint8 Weapon) override;
	FString DescribeInside() const;
	void ResetInsideWorst() { InsideStats.WorstMs = 0.0; }
	// Le haut de la tete de celui qui parle, sur cette machine (faux s'il n'est pas dessine) : pour y ecrire ce qu'il dit.
	bool GetTalkerHead(uint32 Npc, FVector& OutCm) const;
	// Parmi eux, ceux qui ont le corps de femme (TownLife.SimFields : verifier que chacun a le corps de son sexe).
	int32 NumSimWomenShown() const;
	// Ou se tient le paysan numero Worker de la vue a cet instant, dessine ou non (faux si sa parcelle manque) : la camera.
	static bool GetSimWorkerPose(const FSimFieldView& View, int32 Worker, double GameSeconds, double TimeScale, FVector2D& OutCm, float& OutYaw);

private:
	struct FRoute
	{
		TArray<FVector> Points;   // cm, sol compris, tous les ~3 m
		TArray<float> Cum;        // distance cumulee (cm) jusqu'a chaque point
		float Length = 0.f;
		double LastUsed = 0.0;    // secondes reelles : eviction du cache
	};

	// Le trajet qu'un habitant montre est en train de faire. Garde d'une image a l'autre pour les retardataires :
	// s'il n'est pas arrive quand l'emploi du temps le fait repartir, il termine d'abord, puis repart de la.
	struct FTrip
	{
		int32 From = INDEX_NONE;
		int32 To = INDEX_NONE;
		double PlannedStart = 0.0;   // depart et arrivee selon l'emploi du temps (secondes de jeu)
		double PlannedEnd = 0.0;
		double Start = 0.0;          // depart reel (plus tard s'il a fini en retard le trajet d'avant)
		double Arrive = 0.0;         // arrivee reelle
		double Pause = 0.0;          // secondes de jeu pendant lesquelles une reaction l'a arrete en chemin
	};

	struct FShown
	{
		int32 Resident = INDEX_NONE;
		FVector Feet = FVector::ZeroVector;
		float Yaw = 0.f;
		float Step = 0.f;       // phase du pas (radians) : rebond et balancement des silhouettes
		float SpeedCmS = 0.f;   // vitesse au sol : cadence de l'animation
		float Dist = 0.f;
		bool bWalking = false;
		bool bLate = false;    // marche encore apres l'heure d'arrivee prevue
		bool bAnimated = false;
		bool bReacting = false;   // ecarte de son emploi du temps (TownCrowdReact.cpp)
		FVector2D Offset = FVector2D::ZeroVector;   // pas de cote, deja ajoute a Feet
		// Pour choisir son geste :
		int32 Place = INDEX_NONE;      // lieu ou il est ; en chemin : INDEX_NONE
		int32 TripFrom = INDEX_NONE, TripTo = INDEX_NONE;   // en chemin
		bool bScared = false;          // sa reaction vient d'un danger (sinon : de la pluie)
		bool bFleeing = false;         // il s'eloigne (faux : il attend, ou il revient)
		FVector2D DangerCm = FVector2D::ZeroVector;
		FTownAct Act;
		ETownGesture FieldGesture = ETownGesture::None;   // au champ : ce qu'il y fait (TownFields)
	};

	// ---- Reactions (phase 7, TownCrowdReact.cpp) ----
	enum class EReactMode : uint8 { Go, Wait, Back };   // il y va, il attend (derriere une porte : cache), il revient
	struct FReact
	{
		EReactMode Mode = EReactMode::Go;
		TArray<FVector2D> Path;   // cm, de l'endroit ou il a quitte sa place jusqu'a l'abri ; parcouru a l'envers au retour
		TArray<float> Cum;        // distance cumulee jusqu'a chaque point
		float Along = 0.f;        // ou il en est
		float Speed = 0.f;
		float Walked = 0.f;       // distance parcourue : cadence du pas
		float Yaw = 0.f;
		bool bDoor = false;       // l'abri est une porte : il disparait derriere
		double Until = 0.0;       // il attend au moins jusque-la (secondes reelles)
		double ScaredReal = -1.0e9;   // dernier danger pris en compte
		FVector2D Pos = FVector2D::ZeroVector;
		FVector2D LookAt = FVector2D::ZeroVector;   // sans abri : il regarde le danger
	};
	struct FDanger { FVector Cm; float RadiusCm; double Real; };

	void UpdateRain(double Now, double GameSeconds, const FVector& ViewerCm);
	bool WantsShelter(const FTownResident& R, ETownActivity Activity, double Now) const;
	static void SetPath(FReact& X, const TArray<FVector2D>& Points);
	bool FindShelter(const FTownPopulation& Pop, const FSettlementPlan& Plan, double VoxCm, const FVector2D& From, const FDanger* Danger, FReact& X) const;
	// S : sa place selon l'emploi du temps (bVisible : s'y voit-il ?), remplacee par celle de sa reaction s'il en a une.
	// Rend vrai s'il faut l'afficher.
	bool ApplyReaction(const FTownPopulation& Pop, const FSettlementPlan& Plan, const AChunckManager& Manager, int32 r,
		ETownActivity Activity, double Now, float Dt, bool bVisible, FShown& S);
	// Derniere retouche de tous les affiches : pas de cote, regard vers le joueur, rotation en douceur.
	void SettleShown(const FSettlementPlan& Plan, double VoxCm, float Dt, const TArray<FVector>& PlayersCm);

	// ---- Gestes (phase 8, TownCrowdGesture.cpp) ----
	// Remplit Act pour ceux qui peuvent etre montres en personnages. Real : temps commun a toutes les machines.
	void ChooseActs(const FTownPopulation& Pop, double Real, double Now, const TArray<FVector>& PlayersCm);
	struct FGreeting { double WaveUntil = 0.0; double NextTry = 0.0; };
	TMap<int32, FGreeting> Greetings;     // habitant -> dernier salut au joueur (secondes reelles)

	TMap<int32, FReact> Reacts;           // habitant -> sa reaction en cours
	TMap<int32, double> NextShelterTry;   // pas de porte proche : prochain essai
	TArray<FDanger> Dangers;
	double SpotSeconds = 0.0;             // temps deja passe a preparer des places dans cette image (StandingSpot)
	double PathSeconds = 0.0;             // temps deja passe a chercher des abris dans cette image
	double NextRainReal = 0.0;
	bool bRainKnown = false, bWet = false, bHeavyRain = false;
	double RainChangedReal = 0.0, HeavyChangedReal = 0.0;

	void EnsureComponents();
	// Donne un personnage aux plus proches, reprend ceux des autres, et les place. Shown est marque.
	void UpdateAnimated(const FTownPopulation& Pop, double Real, float Dt);
	void ReleaseAllAnimated();
	ATownResidentActor* TakeActor(bool bFemale);
	UMaterialInstanceDynamic* ClothFor(ETownTrade Trade);
	void RefreshCandidates(const FTownPopulation& Pop, const AChunckManager& Manager, double GameSeconds, const TArray<FVector>& ViewersCm);
	// Le point d'un itineraire a cette distance de son debut (bornee aux bouts), et le segment ou il tombe.
	static FVector PointAlong(const FRoute& Route, float Along, int32& OutSegment);
	FRoute* GetRoute(int32 FromPlace, int32 ToPlace, bool& bOutReversed);
	void BuildRoute(const FTownPopulation& Pop, const FSettlementPlan& Plan, const AChunckManager& Manager, int32 PlaceA, int32 PlaceB);
	// Ou il se tient a ce lieu, et ce qu'il y fait (TownIdle) : pieds, regard, vitesse s'il s'y deplace.
	void StandingSpot(const FTownPopulation& Pop, const FSettlementPlan& Plan, const AChunckManager& Manager, int32 Resident, int32 Place,
		double GameSeconds, FVector& OutFeet, float& OutYaw, float* OutSpeedCmS = nullptr, ETownGesture* OutGesture = nullptr);
	// Sa place selon l'emploi du temps et son trajet en cours ; faux s'il n'est pas visible (dedans, itineraire en calcul).
	struct FWant { int32 A = INDEX_NONE; int32 B = INDEX_NONE; float Dist = 0.f; };
	bool IdealPose(const FTownPopulation& Pop, const FSettlementPlan& Plan, const AChunckManager& Manager, int32 r, double GameSeconds,
		double DtGame, const TArray<FVector>& ViewersCm, TMap<uint64, FWant>& Want, int32& Waiting, ETownActivity& OutActivity, FShown& S);
	// Sol (cm) en ce point : interpole sur une grille de 1 m gardee en cache.
	double GroundZ(const AChunckManager& Manager, const FVector2D& Cm);
	// Phase 12A : le generateur ne connait pas les trous. On relit le journal du monde, seulement ses lignes nouvelles.
	void ReadDigs(const AChunckManager& Manager);
	struct FDig { FVector Cm; double RadiusCm; };
	TArray<FDig> Digs;
	int32 DigsRead = 0;
	void ApplyInstances(const FTownPopulation& Pop);
	// Cet habitant se voit-il quand il est arrete a ce lieu ? (dehors, ou client en terrasse de taverne)
	static bool IsSeenAt(const FTownPopulation& Pop, int32 Resident, int32 Place, int64 DayIndex);

	static uint64 RouteKey(int32 A, int32 B) { return ((uint64)(uint32)FMath::Min(A, B) << 32) | (uint32)FMath::Max(A, B); }

	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Bodies;   // [metier * 2 + femme]
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Heads;
	UPROPERTY() TObjectPtr<UTownCharacterSet> Characters;
	UPROPERTY() TMap<int32, TObjectPtr<ATownResidentActor>> Animated;   // habitant -> son personnage
	UPROPERTY() TArray<TObjectPtr<ATownResidentActor>> FreeMen;
	UPROPERTY() TArray<TObjectPtr<ATownResidentActor>> FreeWomen;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Cloths;    // [metier]
	UPROPERTY() TArray<TObjectPtr<UObject>> PropAssets;                 // garde en vie ce que PropLook designe
	FTownPropLook PropLook;                                             // outils tenus par les personnages
	UPROPERTY() TMap<uint32, TObjectPtr<ATownResidentActor>> SimBodies;  // paysan du village simule (FNpcId) -> son personnage
	double SimLastReal = 0.0;
	UPROPERTY() TMap<uint32, TObjectPtr<ATownResidentActor>> TalkBodies; // habitant en conversation (FNpcId) -> son personnage
	TMap<uint32, FVector> TalkFeet;                                      // le haut de sa tete, cm
	double TalkLastReal = 0.0;
	// Phase 9D : dans les batiments.
	struct FInsideStats { int32 Known = 0, Rooms = 0, People = 0, Simple = 0, Hidden = 0; double AvgMs = 0.0, WorstMs = 0.0; };
	UPROPERTY() TMap<uint32, TObjectPtr<ATownResidentActor>> InsideBodies;
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Furniture;
	TMap<uint32, FVector> InsideHeads;                                   // ceux qui se parlent a l'interieur : haut de la tete
	TMap<uint32, uint8> ShownWounds;
	TMap<int32, double> InsideSeen;                                      // batiment -> visible jusqu'a (secondes reelles)
	FInsideStats InsideStats;
	uint32 FurnitureKey = 0, InsideTurn = 0;
	double InsideLastReal = 0.0;
	void EnsureFurniture();
	// Phase 11E : dans un rassemblement.
	struct FGatherBody { ATownResidentActor* Actor = nullptr; FVector2D Cm = FVector2D::ZeroVector, Away = FVector2D::ZeroVector; float Yaw = 0.f; double LeaveAt = 0.0; uint8 Cloth = 0, Badge = 0; bool bRuns = false; FVector2D Goal = FVector2D::ZeroVector; };
	TMap<uint32, double> GatherSince;                                  // danger : depuis quand on voit courir celui-ci
	struct FGatherStats { int32 Scenes = 0, People = 0, Simple = 0, Hands = 0; double AvgMs = 0.0, WorstMs = 0.0, BodiesMs = 0.0, CrowdMs = 0.0, PropsMs = 0.0, OneMs = 0.0; int32 WorstFresh = 0, WorstChanged = 0; };
	TMap<uint32, FGatherBody> GatherBodies;
	UPROPERTY() TMap<uint32, TObjectPtr<ATownResidentActor>> GatherActors;   // les memes, gardes en vie
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> GatherProps;
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> GatherCrowd;   // une par tenue
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> GatherHeads;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> GatherArms;
	UPROPERTY() TObjectPtr<UPointLightComponent> GatherFire;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> GatherBanner;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> OutfitCloths;
	TSet<uint32> GatherKnown;
	TMap<uint32, FVector> GatherLeads;                                  // celui qui parle a tous : haut de la tete
	FGatherStats GatherStats;
	bool bGatherWarm = false;
	uint32 GatherPropKey = 0, GatherCrowdKey = 0;
	double GatherLastReal = 0.0, GatherNextCrowd = 0.0;
	void EnsureGather();
	UMaterialInstanceDynamic* OutfitFor(int32 Outfit);
	void Dress(ATownResidentActor& Actor, uint32 Look, float HeightCm, uint8 Cloth, uint8 Badge);
	void GiveBack(ATownResidentActor* Actor);                           // rendu a la reserve de son sexe
	bool bCharactersLoaded = false;
	double LastFrameReal = 0.0;

	TMap<uint64, FRoute> Routes;
	TArray<int32> Candidates;
	TArray<int32> Active;
	TSet<int32> TooFar;                          // actifs hors de vue : oublies jusqu'au prochain releve (0,5 s)
	TArray<uint8> Mark;                          // un octet par habitant : deja candidat ?
	TMap<FIntPoint, TArray<int32>> PlaceCells;   // lieux par cellule de 64 m (cherche les lieux proches des joueurs)
	int32 PlaceCellsBuiltFor = -1;               // nombre de lieux quand l'index a ete fait (-1 : a refaire)
	static constexpr double PlaceCellSizeM = 64.0;   // cellules de l'index des lieux
	TMap<FIntPoint, float> GroundCache;         // noeud de la grille de 1 m -> sol (cm)
	TMap<int64, FTownIdleSpots> SpotCache;      // (habitant, lieu) -> ou il peut s'y tenir
	TArray<FShown> Shown;
	TMap<int32, FTrip> Trips;    // habitant -> son trajet en cours
	// Controle des sauts : position de chaque habitant montre a l'image precedente.
	struct FSeen
	{
		FVector2D Pos = FVector2D::ZeroVector;
		bool bWalking = false;
		float Yaw = 0.f;
		FVector2D Offset = FVector2D::ZeroVector;   // son pas de cote d'alors
		bool bValid = false;                        // faux : seul Offset est connu
	};
	TMap<int32, FSeen> LastSeen;
	double LastSeenReal = 0.0;
	double LastSeenGame = 0.0;
	void CheckJumps(const FTownPopulation& Pop, double Now, double GameSeconds);
	TArray<TArray<FTransform>> BodyXf;           // transformations par ISM, gardees d'une image a l'autre
	TArray<FTransform> HeadXf;
	double NextRefreshReal = 0.0;
	FTownCrowdStats Stats;
	double StatsWindowStart = 0.0;
	double NextLogReal = 0.0;
};
