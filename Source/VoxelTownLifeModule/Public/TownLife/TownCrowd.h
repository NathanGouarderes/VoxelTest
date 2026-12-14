#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TownLife/TownPopulation.h"
#include "TownCrowd.generated.h"

class AChunckManager;
class ATownResidentActor;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UTownCharacterSet;
struct FSettlementPlan;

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
	double SpeedMin = 0.0, SpeedAvg = 0.0, SpeedMax = 0.0;   // vitesse a l'ecran des marcheurs affiches (m/s reels)
};

UCLASS(NotPlaceable, Transient)
class VOXELTOWNLIFEMODULE_API ATownCrowdActor : public AActor
{
	GENERATED_BODY()

public:
	ATownCrowdActor();

	// Une image : met a jour les silhouettes autour des points de vue (cm). Plan = celui d'ou vient la population.
	void UpdateCrowd(const FTownPopulation& Pop, const FSettlementPlan& Plan, const AChunckManager& Manager,
		double GameSeconds, const TArray<FVector>& ViewersCm, const TSet<uint32>& ClaimedSeeds);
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
	};

	void EnsureComponents();
	// Donne un personnage aux plus proches, reprend ceux des autres, et les place. Shown est marque.
	void UpdateAnimated(const FTownPopulation& Pop);
	void ReleaseAllAnimated();
	ATownResidentActor* TakeActor(bool bFemale);
	UMaterialInstanceDynamic* ClothFor(ETownTrade Trade);
	void RefreshCandidates(const FTownPopulation& Pop, const AChunckManager& Manager, double GameSeconds, const TArray<FVector>& ViewersCm);
	// Le point d'un itineraire a cette distance de son debut (bornee aux bouts), et le segment ou il tombe.
	static FVector PointAlong(const FRoute& Route, float Along, int32& OutSegment);
	FRoute* GetRoute(int32 FromPlace, int32 ToPlace, bool& bOutReversed);
	void BuildRoute(const FTownPopulation& Pop, const FSettlementPlan& Plan, const AChunckManager& Manager, int32 PlaceA, int32 PlaceB);
	bool StandingSpot(const FTownPopulation& Pop, const AChunckManager& Manager, int32 Resident, int32 Place, double GameSeconds, FVector& OutFeet, float& OutYaw);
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
	bool bCharactersLoaded = false;
	double LastFrameReal = 0.0;

	TMap<uint64, FRoute> Routes;
	TArray<int32> Candidates;
	TArray<int32> Active;
	TArray<uint8> Mark;                          // un octet par habitant : deja candidat ?
	TMap<FIntPoint, TArray<int32>> PlaceCells;   // lieux par cellule de 64 m (cherche les lieux proches des joueurs)
	int32 PlaceCellsBuiltFor = -1;               // nombre de lieux quand l'index a ete fait (-1 : a refaire)
	TMap<int64, float> GroundCache;             // (habitant, lieu) -> sol (cm) au point ou il se tient
	TArray<FShown> Shown;
	TMap<int32, FTrip> Trips;    // habitant -> son trajet en cours
	// Controle des sauts : position de chaque habitant montre a l'image precedente.
	struct FSeen { FVector2D Pos; bool bWalking; };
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
