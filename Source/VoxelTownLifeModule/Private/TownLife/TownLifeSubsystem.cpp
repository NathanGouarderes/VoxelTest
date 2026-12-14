#include "TownLife/TownLifeSubsystem.h"

#include "VoxelTownLifeModule.h"
#include "ChunckManager.h"
#include "Settlement/FSettlementPlan.h"
#include "TownLife/TownSchedule.h"
#include "TownLife/TownCrowd.h"
#include "Clock/WorldClockSubsystem.h"
#include "Clock/WorldClock.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "UnrealClient.h"

static TAutoConsoleVariable<int32> CVarTownLifeShow(
	TEXT("TownLife.Show"), 1,
	TEXT("Vie des villes : 1 = silhouettes affichees autour des joueurs de cette machine, 0 = rien (la population et les emplois du temps restent calcules)."));

UTownLifeSubsystem* UTownLifeSubsystem::Get(const UWorld* World)
{
	return World ? World->GetSubsystem<UTownLifeSubsystem>() : nullptr;
}

bool UTownLifeSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	// Partie et PIE seulement : pas de population dans le niveau ouvert dans l'editeur.
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UTownLifeSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UTownLifeSubsystem, STATGROUP_Tickables);
}

AChunckManager* UTownLifeSubsystem::FindManager()
{
	if (Manager.IsValid()) return Manager.Get();
	// Recherche bornee a une fois par seconde : le gestionnaire n'existe peut-etre pas encore (chargement).
	const double Now = FPlatformTime::Seconds();
	if (Now < NextManagerSearchSeconds) return nullptr;
	NextManagerSearchSeconds = Now + 1.0;
	for (TActorIterator<AChunckManager> It(GetWorld()); It; ++It)
	{
		Manager = *It;
		return *It;
	}
	return nullptr;
}

double UTownLifeSubsystem::GetGameSeconds(bool* bOutReady) const
{
	const UWorldClockSubsystem* Clock = UWorldClockSubsystem::Get(GetWorld());
	const bool bReady = Clock && Clock->IsReady();
	if (bOutReady) *bOutReady = bReady;
	return bReady ? Clock->GetGameSeconds() : 0.0;
}

void UTownLifeSubsystem::RunWhenReady(TFunction<void(UTownLifeSubsystem&)> Command)
{
	if (HasPopulation())
	{
		Command(*this);
		return;
	}
	UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES | commande mise en attente : la population n'existe pas encore"));
	PendingCommands.Add(MoveTemp(Command));
}

void UTownLifeSubsystem::Tick(float DeltaTime)
{
	// Commandes en attente : des que la population existe.
	if (PendingCommands.Num() > 0 && HasPopulation())
	{
		TArray<TFunction<void(UTownLifeSubsystem&)>> Commands = MoveTemp(PendingCommands);
		PendingCommands.Reset();
		for (TFunction<void(UTownLifeSubsystem&)>& C : Commands) C(*this);
	}

	TickPopulation();
	TickCrowd();
	TickWatch();
}

int32 UTownLifeSubsystem::PickBusyWalker(int32 SiteId) const
{
	const FSettlementPlan* Plan = GetPlan();
	if (!Plan || !HasPopulation()) return INDEX_NONE;
	FIntPoint Center = FIntPoint::ZeroValue;
	for (const FSettlementSite& S : Plan->Sites)
	{
		if (S.Id == SiteId) Center = S.CenterVox;
	}
	const double Now = GetGameSeconds();
	const double MinLeft = 60.0 * FMath::Max(Population.TimeScale, 1.0);   // une minute reelle
	int32 Best = INDEX_NONE;
	int64 BestD = MAX_int64;
	for (int32 r = 0; r < Population.Residents.Num(); ++r)
	{
		if (Population.Residents[r].SiteId != SiteId) continue;
		const FTownWhere W = TownSchedule::WhereAt(Population, r, Now);
		if (!W.bTraveling || W.TripEnd - Now < MinLeft) continue;
		const FIntVector& P = Population.Places[W.FromPlace].SpotVox;
		const int64 DX = (int64)P.X - Center.X, DY = (int64)P.Y - Center.Y;
		if (DX * DX + DY * DY < BestD) { BestD = DX * DX + DY * DY; Best = r; }
	}
	return Best;
}

void UTownLifeSubsystem::TickWatch()
{
	if (WatchedResident == INDEX_NONE || !Crowd || !Population.Residents.IsValidIndex(WatchedResident)) return;
	UWorld* World = GetWorld();
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn) return;
	FVector Feet;
	float Yaw = 0.f;
	if (!Crowd->GetShown(WatchedResident, Feet, Yaw))
	{
		// Pas affiche (dedans, ou itineraire en calcul) : la camera attend devant le lieu ou il est, ou va.
		const FTownWhere W = TownSchedule::WhereAt(Population, WatchedResident, GetGameSeconds());
		if (!Population.Places.IsValidIndex(W.Place)) return;
		const FIntVector& S = Population.Places[W.Place].SpotVox;
		Feet = FVector(S.X, S.Y, S.Z) * (double)VoxelSizeCm;
		// Devant une porte, se placer cote rue (et non dans le mur) : on regarde depuis la rue la plus proche.
		const FIntVector& Street = Population.Places[W.Place].StreetVox;
		const FVector ToDoor(S.X - Street.X, S.Y - Street.Y, 0.0);
		Yaw = ToDoor.IsNearlyZero() ? PC->GetControlRotation().Yaw : (float)ToDoor.Rotation().Yaw;
	}
	// En vol, pour que la camera ne tombe pas et ne bute pas contre les maisons.
	if (!bWatchFlying)
	{
		if (ACharacter* C = Cast<ACharacter>(Pawn))
		{
			if (UCharacterMovementComponent* Move = C->GetCharacterMovement()) Move->SetMovementMode(MOVE_Flying);
		}
		Pawn->SetActorEnableCollision(false);
		bWatchFlying = true;
	}
	// 7 m derriere lui, 4 m plus haut, le regard sur lui.
	const FVector Back = FRotator(0.f, Yaw, 0.f).Vector();
	const FVector Eye = Feet - Back * 700.0 + FVector(0.0, 0.0, 400.0);
	Pawn->SetActorLocation(Eye, false, nullptr, ETeleportType::TeleportPhysics);
	PC->SetControlRotation((Feet + FVector(0.0, 0.0, 120.0) - Eye).Rotation());
}

void UTownLifeSubsystem::TickPopulation()
{
	AChunckManager* M = FindManager();
	if (!M || !M->SettlementPlan.IsValid()) return;
	// Rythme de l'horloge (replique) : la duree des trajets en depend (voir TownTime).
	if (const UWorldClockSubsystem* Clock = UWorldClockSubsystem::Get(GetWorld()))
	{
		if (const AWorldClock* C = Clock->GetClock())
		{
			Population.TimeScale = C->GetState().Rate;
		}
	}
	if (M->SettlementPlan == BuiltFrom) return;

	// Nouveau plan (generation, ou un batiment ajoute par la croissance) : on reconstruit, au plus toutes les 5 s de
	// temps reel. Pendant ce delai, on garde l'ancienne population et l'ancien plan (BuiltFrom le garde en vie) :
	// rien ne pointe jamais vers un plan detruit.
	const double Now = FPlatformTime::Seconds();
	if (BuiltFrom.IsValid() && Now - LastRebuildRealSeconds < 5.0) return;
	VoxelSizeCm = FMath::Max((int32)M->VoxelSize, 1);
	RebuildPopulation(M->SettlementPlan);
	LastRebuildRealSeconds = Now;
	if (Crowd) Crowd->ForgetPopulation();   // indices d'habitants et de lieux perimes
}

void UTownLifeSubsystem::GetLocalViewers(TArray<FVector>& OutCm) const
{
	OutCm.Reset();
	const UWorld* World = GetWorld();
	if (!World) return;
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		if (!PC || !PC->IsLocalController()) continue;   // les joueurs distants voient leur propre foule
		if (PC->PlayerCameraManager)
		{
			OutCm.Add(PC->PlayerCameraManager->GetCameraLocation());
		}
		else if (const APawn* P = PC->GetPawn())
		{
			OutCm.Add(P->GetActorLocation());
		}
	}
}

void UTownLifeSubsystem::TickCrowd()
{
	UWorld* World = GetWorld();
	// Un serveur dedie n'a pas d'ecran : pas de foule. La population et les emplois du temps y restent calcules
	// (crochet pour la simulation des PNJ, plus tard).
	if (!World || World->GetNetMode() == NM_DedicatedServer) return;
	const AChunckManager* M = Manager.Get();
	bool bClockReady = false;
	const double GameSeconds = GetGameSeconds(&bClockReady);
	if (!M || !HasPopulation() || !BuiltFrom.IsValid() || !bClockReady || CVarTownLifeShow.GetValueOnGameThread() == 0)
	{
		if (Crowd) Crowd->HideAll();
		return;
	}
	TArray<FVector> Viewers;
	GetLocalViewers(Viewers);
	if (!Crowd)
	{
		FActorSpawnParameters Params;
		Params.Name = MakeUniqueObjectName(World, ATownCrowdActor::StaticClass(), TEXT("FouleDesVilles"));
		Params.ObjectFlags |= RF_Transient;   // jamais sauvegardee avec le niveau
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Crowd = World->SpawnActor<ATownCrowdActor>(ATownCrowdActor::StaticClass(), FTransform::Identity, Params);
		if (!Crowd) return;
	}
	Crowd->UpdateCrowd(Population, *BuiltFrom, *M, GameSeconds, Viewers);
}

void UTownLifeSubsystem::RebuildPopulation(const TSharedPtr<const FSettlementPlan, ESPMode::ThreadSafe>& Plan)
{
	BuiltFrom = Plan;
	Population.Build(*Plan, VoxelSizeCm);
	const FTownPopulation& P = Population;
	UE_LOG(LogTownLife, Log, TEXT("VIE DES VILLES | population : %d habitants dans %d foyers, %d lieux | %d enfants, %d paysans, %d artisans, %d marchands, %d aubergistes, %d meuniers, %d pretres, %d gardes | somme %08x, %.1f ms"),
		P.Residents.Num(), P.Households, P.Places.Num(),
		P.TradeCount[(int32)ETownTrade::Child], P.TradeCount[(int32)ETownTrade::Peasant], P.TradeCount[(int32)ETownTrade::Artisan],
		P.TradeCount[(int32)ETownTrade::Merchant], P.TradeCount[(int32)ETownTrade::Innkeeper], P.TradeCount[(int32)ETownTrade::Miller],
		P.TradeCount[(int32)ETownTrade::Priest], P.TradeCount[(int32)ETownTrade::Guard], P.ComputeChecksum(), P.BuildMs);
}

// =====================================================================
//  Commandes de debug
// =====================================================================
namespace
{
	// TownLife.Stats [site] : population par site (ou le detail d'un site).
	FAutoConsoleCommandWithWorldAndArgs GTownLifeStats(
		TEXT("TownLife.Stats"),
		TEXT("Vie des villes : habitants par site et par metier. TownLife.Stats <site> : un seul site."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UTownLifeSubsystem* Sub = UTownLifeSubsystem::Get(World);
			if (!Sub) return;
			const int32 Only = Args.Num() > 0 ? FCString::Atoi(*Args[0]) : INDEX_NONE;
			Sub->RunWhenReady([Only](UTownLifeSubsystem& S)
			{
				const FTownPopulation& P = S.GetPopulation();
				TMap<int32, TArray<int32>> BySite;   // site -> nombre par metier
				for (const FTownResident& R : P.Residents)
				{
					TArray<int32>& C = BySite.FindOrAdd(R.SiteId);
					if (C.Num() == 0) C.Init(0, (int32)ETownTrade::Count);
					++C[(int32)R.Trade];
				}
				TArray<int32> Ids;
				BySite.GetKeys(Ids);
				Ids.Sort();
				for (const int32 Id : Ids)
				{
					if (Only != INDEX_NONE && Id != Only) continue;
					const TArray<int32>& C = BySite[Id];
					int32 Total = 0;
					for (const int32 N : C) Total += N;
					FString Line;
					for (int32 t = 0; t < (int32)ETownTrade::Count; ++t)
					{
						if (C[t] > 0) Line += FString::Printf(TEXT(" %d %s"), C[t], TradeName((ETownTrade)t));
					}
					UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES | site #%-3d %6d habitants :%s"), Id, Total, *Line);
				}
				UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES | total %d habitants, %d foyers, %d lieux, somme %08x"),
					P.Residents.Num(), P.Households, P.Places.Num(), P.ComputeChecksum());
			});
		}));

	// TownLife.Who <index> : la fiche d'un habitant.
	FAutoConsoleCommandWithWorldAndArgs GTownLifeWho(
		TEXT("TownLife.Who"),
		TEXT("Vie des villes : fiche d'un habitant. TownLife.Who <index>."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UTownLifeSubsystem* Sub = UTownLifeSubsystem::Get(World);
			if (!Sub || Args.Num() == 0) return;
			const int32 Index = FCString::Atoi(*Args[0]);
			Sub->RunWhenReady([Index](UTownLifeSubsystem& S)
			{
				UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES | %s"), *S.GetPopulation().Describe(Index));
			});
		}));

	// TownLife.Day <index> [jours] : la journee d'un habitant (aujourd'hui, ou dans N jours).
	FAutoConsoleCommandWithWorldAndArgs GTownLifeDay(
		TEXT("TownLife.Day"),
		TEXT("Vie des villes : emploi du temps d'un habitant. TownLife.Day <index> [jours a ajouter]."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UTownLifeSubsystem* Sub = UTownLifeSubsystem::Get(World);
			if (!Sub || Args.Num() == 0) return;
			const int32 Index = FCString::Atoi(*Args[0]);
			const int32 Offset = Args.Num() > 1 ? FCString::Atoi(*Args[1]) : 0;
			Sub->RunWhenReady([Index, Offset](UTownLifeSubsystem& S)
			{
				const FTownPopulation& P = S.GetPopulation();
				const int64 DayIndex = (int64)FMath::FloorToDouble(S.GetGameSeconds() / TownTime::Day) + Offset;
				FTownDay Day;
				TownSchedule::BuildDay(P, Index, DayIndex, Day);
				UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES | %s"), *P.Describe(Index));
				UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES | jour %lld%s :"), DayIndex, (((DayIndex % 7) + 7) % 7) == 6 ? TEXT(" (dimanche)") : TEXT(""));
				for (int32 k = 0; k < Day.Stops.Num(); ++k)
				{
					const FTownStop& St = Day.Stops[k];
					if (k > 0 && Day.Stops[k - 1].End < St.Start)
					{
						UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES |   %s - %s  en chemin (%d min)"),
							*TownSchedule::FormatClock(Day.Stops[k - 1].End), *TownSchedule::FormatClock(St.Start), (St.Start - Day.Stops[k - 1].End) / 60);
					}
					const FTownPlace& Pl = P.Places[St.Place];
					UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES |   %s - %s  %s (lieu %d%s, %s)"),
						*TownSchedule::FormatClock(St.Start), *TownSchedule::FormatClock(St.End), ActivityName(St.Activity), St.Place,
						Pl.BuildingId ? *FString::Printf(TEXT(", bat. %d"), Pl.BuildingId) : TEXT(""), Pl.bIndoor ? TEXT("dedans") : TEXT("dehors"));
				}
			});
		}));

	// TownLife.Census [site] [heure] : ou sont les habitants (d'un site, -1 : tous), a une heure du jour courant, ou
	// toutes les deux heures si l'heure n'est pas donnee.
	FAutoConsoleCommandWithWorldAndArgs GTownLifeCensus(
		TEXT("TownLife.Census"),
		TEXT("Vie des villes : ou sont les habitants. TownLife.Census [site, -1 = tous] [heure, absente = toute la journee]."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UTownLifeSubsystem* Sub = UTownLifeSubsystem::Get(World);
			if (!Sub) return;
			const int32 Site = Args.Num() > 0 ? FCString::Atoi(*Args[0]) : INDEX_NONE;
			const int32 OnlyHour = Args.Num() > 1 ? FCString::Atoi(*Args[1]) : INDEX_NONE;
			Sub->RunWhenReady([Site, OnlyHour](UTownLifeSubsystem& S)
			{
				const FTownPopulation& P = S.GetPopulation();
				const double DayStart = FMath::FloorToDouble(S.GetGameSeconds() / TownTime::Day) * TownTime::Day;
				const double T0 = FPlatformTime::Seconds();
				int32 Evaluated = 0;
				for (int32 Hour = 0; Hour < 24; Hour += 2)
				{
					const int32 HH = (OnlyHour == INDEX_NONE) ? Hour : OnlyHour;
					int32 Count[(int32)ETownActivity::Count] = {};
					int32 Walking = 0, Outdoor = 0, Total = 0;
					for (int32 r = 0; r < P.Residents.Num(); ++r)
					{
						if (Site != INDEX_NONE && P.Residents[r].SiteId != Site) continue;
						const FTownWhere W = TownSchedule::WhereAt(P, r, DayStart + HH * 3600.0 + 1.0);
						++Total;
						++Evaluated;
						if (W.bTraveling) { ++Walking; continue; }
						++Count[(int32)W.Activity];
						if (P.Places.IsValidIndex(W.Place) && !P.Places[W.Place].bIndoor) ++Outdoor;
					}
					UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES | %02d:00 site %s : %d habitants | %d chez eux, %d au travail, %d a la taverne, %d a l'eglise, %d jouent, %d au marche | %d en chemin, %d dehors a leur poste"),
						HH, Site == INDEX_NONE ? TEXT("tous") : *FString::FromInt(Site), Total,
						Count[(int32)ETownActivity::Home], Count[(int32)ETownActivity::Work], Count[(int32)ETownActivity::Tavern],
						Count[(int32)ETownActivity::Church], Count[(int32)ETownActivity::Play], Count[(int32)ETownActivity::Market], Walking, Outdoor);
					if (OnlyHour != INDEX_NONE) break;
				}
				const double Ms = (FPlatformTime::Seconds() - T0) * 1000.0;
				UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES | recensement : %d journees calculees en %.1f ms (%.2f us chacune)"),
					Evaluated, Ms, Evaluated > 0 ? Ms * 1000.0 / Evaluated : 0.0);
			});
		}));

	// TownLife.Crowd : etat de la foule visible (combien, itineraires, cout par image, vitesse a l'ecran).
	FAutoConsoleCommandWithWorldAndArgs GTownLifeCrowd(
		TEXT("TownLife.Crowd"),
		TEXT("Vie des villes : etat de la foule visible sur cette machine."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const UTownLifeSubsystem* S = UTownLifeSubsystem::Get(World);
			const ATownCrowdActor* C = S ? S->GetCrowd() : nullptr;
			if (!C)
			{
				UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES | foule : aucune (serveur dedie, TownLife.Show 0, ou population pas encore prete)"));
				return;
			}
			UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES | foule : %s"), *C->DescribeStats());
		}));

	// TownLife.Near : la fiche et la journee de la silhouette la plus proche du joueur.
	FAutoConsoleCommandWithWorldAndArgs GTownLifeNear(
		TEXT("TownLife.Near"),
		TEXT("Vie des villes : qui est la silhouette la plus proche de moi ?"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const UTownLifeSubsystem* S = UTownLifeSubsystem::Get(World);
			const ATownCrowdActor* C = S ? S->GetCrowd() : nullptr;
			TArray<FVector> Viewers;
			if (S) S->GetLocalViewers(Viewers);
			if (!C || Viewers.Num() == 0) return;
			const int32 Index = C->FindShownNear(Viewers[0]);
			if (Index == INDEX_NONE)
			{
				UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES | personne en vue"));
				return;
			}
			const FTownWhere W = TownSchedule::WhereAt(S->GetPopulation(), Index, S->GetGameSeconds());
			UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES | %s"), *S->GetPopulation().Describe(Index));
			UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES | maintenant : %s%s (TownLife.Day %d pour sa journee)"),
				W.bTraveling ? TEXT("en chemin, va ") : TEXT(""), ActivityName(W.Activity), Index);
		}));

	// TownLife.After <secondes> <commande ...> : lance une commande plus tard (scripts de test : -ExecCmds part au
	// demarrage, avant que l'horloge et les villes existent). Les virgules separent les commandes de -ExecCmds :
	// la commande differee ne peut donc pas en contenir.
	FAutoConsoleCommandWithWorldAndArgs GTownLifeAfter(
		TEXT("TownLife.After"),
		TEXT("Vie des villes (debug) : TownLife.After <secondes> <commande ...> lance la commande apres ce delai."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (Args.Num() < 2 || !World) return;
			const float Delay = FMath::Max(FCString::Atof(*Args[0]), 0.f);
			FString Command;
			for (int32 k = 1; k < Args.Num(); ++k) Command += (k > 1 ? TEXT(" ") : TEXT("")) + Args[k];
			TWeakObjectPtr<UWorld> WeakWorld(World);
			FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakWorld, Command](float)
			{
				if (UWorld* W = WeakWorld.Get())
				{
					UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES | commande differee : %s"), *Command);
					if (GEngine) GEngine->Exec(W, *Command);
				}
				return false;   // une seule fois
			}), Delay);
		}));

	// TownLife.Watch <index|auto [site]|off> : la camera suit un habitant (auto : un passant pres du centre du site).
	FAutoConsoleCommandWithWorldAndArgs GTownLifeWatch(
		TEXT("TownLife.Watch"),
		TEXT("Vie des villes : la camera suit un habitant. TownLife.Watch <index> | auto [site] | off."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UTownLifeSubsystem* Sub = UTownLifeSubsystem::Get(World);
			if (!Sub || Args.Num() == 0) return;
			if (Args[0].Equals(TEXT("off"), ESearchCase::IgnoreCase))
			{
				Sub->SetWatched(INDEX_NONE);
				UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES | camera liberee (le joueur reste en vol)"));
				return;
			}
			const bool bAuto = Args[0].Equals(TEXT("auto"), ESearchCase::IgnoreCase);
			const int32 Arg = bAuto ? (Args.Num() > 1 ? FCString::Atoi(*Args[1]) : 0) : FCString::Atoi(*Args[0]);
			Sub->RunWhenReady([bAuto, Arg](UTownLifeSubsystem& S)
			{
				const int32 Index = bAuto ? S.PickBusyWalker(Arg) : Arg;
				if (!S.GetPopulation().Residents.IsValidIndex(Index))
				{
					UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES | personne a suivre (habitant inconnu, ou aucun passant en ce moment)"));
					return;
				}
				S.SetWatched(Index);
				UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES | la camera suit : %s"), *S.GetPopulation().Describe(Index));
			});
		}));

	// TownLife.Shot [nom] : capture d'ecran nommee (Saved/Screenshots), meme mecanisme que Settlement.Goto capture.
	FAutoConsoleCommandWithWorldAndArgs GTownLifeShot(
		TEXT("TownLife.Shot"),
		TEXT("Vie des villes (debug) : capture d'ecran. TownLife.Shot [nom]."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const FString Name = Args.Num() > 0 ? Args[0] : FString(TEXT("TownLife"));
			FScreenshotRequest::RequestScreenshot(Name, false, false);
			UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES | capture %s demandee"), *Name);
		}));
}
