#include "TownLife/TownLifeSubsystem.h"

#include "VoxelTownLifeModule.h"
#include "ChunckManager.h"
#include "Settlement/FSettlementPlan.h"
#include "TownLife/TownSchedule.h"
#include "TownLife/TownCrowd.h"
#include "TownLife/TownFields.h"
#include "TownLife/TownFieldsActor.h"
#include "TownLife/TownFighter.h"
#include "Sim/SimLand.h"
#include "Components/UVoxelBodyComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Clock/WorldClockSubsystem.h"
#include "Clock/WorldClock.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"
#include "Tasks/Task.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "UnrealClient.h"

static TAutoConsoleVariable<float> CVarTownLifeWatchDistance(
	TEXT("TownLife.WatchDistance"), 7.f,
	TEXT("Vie des villes (debug) : distance de la camera de TownLife.Watch (metres). 3 : pour voir les gestes."));
static TAutoConsoleVariable<float> CVarTownLifeWatchHeight(
	TEXT("TownLife.WatchHeight"), 4.f,
	TEXT("Vie des villes (debug) : hauteur de la camera de TownLife.Watch au-dessus des pieds (metres)."));
static TAutoConsoleVariable<float> CVarTownLifeWatchAngle(
	TEXT("TownLife.WatchAngle"), 0.f,
	TEXT("Vie des villes (debug) : 0 = la camera est derriere lui, 180 = devant, 90 = de cote (degres)."));
static TAutoConsoleVariable<int32> CVarTownLifeShow(
	TEXT("TownLife.Show"), 1,
	TEXT("Vie des villes : 1 = silhouettes affichees autour des joueurs de cette machine, 0 = rien (la population et les emplois du temps restent calcules)."));

static TAutoConsoleVariable<int32> CVarTownLifeFighterAtStart(
	TEXT("TownLife.FighterAtStart"), 1,
	TEXT("Vie des villes : 1 = au debut de la partie, un habitant adulte est sorti de la foule a cote du premier joueur (a frapper), 0 = rien."));

namespace
{
	constexpr float FighterReachCm = 6000.f;      // au-dela, on amene l'habitant au joueur plutot que l'inverse
	constexpr float FighterGapCm = 180.f;         // distance entre le joueur et lui
	constexpr float FighterMaxStepCm = 150.f;     // ecart de hauteur accepte entre leurs deux sols
	constexpr int32 FighterAirSearchCm = 20000;   // joueur en vol : profondeur de recherche du sol sous lui
	constexpr double FighterStartDelaySeconds = 3.0;

	// Danger : un trou de 40 cm (coup de pioche) n'effraie personne ; un trou de 3 m s'entend a 32 m.
	constexpr float DangerMinHoleM = 0.4f;
	constexpr float DangerBaseCm = 500.f;
	constexpr float DangerPerHoleMCm = 900.f;
	constexpr float DangerMaxCm = 7000.f;

	// Sol (cm) sous ou juste au-dessus de ce point, lu dans les voxels (pas besoin des collisions des chunks).
	bool FindGround(const AChunckManager& Manager, const FVector& Cm, float& OutZ)
	{
		const int32 VoxCm = FMath::Max((int32)Manager.VoxelSize, 1);
		return Manager.FindVoxelGroundZ(Cm, 200 / VoxCm, 600 / VoxCm, OutZ);
	}

	// Une place libre a FighterGapCm de Center, au sol, pour une capsule : d'abord du cote Toward, puis autour.
	bool FindSpotAround(const UWorld& World, const AChunckManager& Manager, const FVector& CenterFeet, const FVector2D& Toward,
		float Radius, float HalfHeight, const AActor* Ignored, FVector& OutFeet)
	{
		const float BaseYaw = FMath::RadiansToDegrees(FMath::Atan2(Toward.Y, Toward.X));
		FCollisionQueryParams Params(FName(TEXT("TownFighterSpot")), false, Ignored);
		for (const float Offset : { 0.f, 45.f, -45.f, 90.f, -90.f, 135.f, -135.f, 180.f })
		{
			FVector P = CenterFeet + FRotator(0.f, BaseYaw + Offset, 0.f).Vector() * FighterGapCm;
			P.Z = CenterFeet.Z + 50.f;
			float Ground = 0.f;
			if (!FindGround(Manager, P, Ground) || FMath::Abs(Ground - CenterFeet.Z) > FighterMaxStepCm) continue;
			P.Z = Ground;
			const FVector Center = P + FVector(0.f, 0.f, HalfHeight + 10.f);
			if (World.OverlapBlockingTestByProfile(Center, FQuat::Identity, FName(TEXT("Pawn")),
				FCollisionShape::MakeCapsule(Radius, HalfHeight), Params)) continue;
			OutFeet = P;
			return true;
		}
		return false;
	}
}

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
		BrushOpHandle = It->OnBrushOpCommitted.AddUObject(this, &UTownLifeSubsystem::HandleBrushOp);
		return *It;
	}
	return nullptr;
}

void UTownLifeSubsystem::Deinitialize()
{
	if (AChunckManager* M = Manager.Get()) M->OnBrushOpCommitted.Remove(BrushOpHandle);
	Super::Deinitialize();
}

void UTownLifeSubsystem::HandleBrushOp(const FVoxelBrushOp& Op)
{
	const float HoleM = Op.RadiusVoxels * VoxelSizeCm / 100.f;
	if (FieldsView) FieldsView->NoteDig(Population, FVector(Op.CenterVoxel) * (double)VoxelSizeCm, HoleM * 100.f);
	// Un trou touche ce batiment : ses places se recalculent (phase 9D).
	const FVector HoleCm = FVector(Op.CenterVoxel) * (double)VoxelSizeCm;
	for (auto It = RoomCache.CreateIterator(); It; ++It)
	{
		if (It.Value().BoxCm.IsValid && It.Value().BoxCm.ComputeSquaredDistanceToPoint(HoleCm) <= FMath::Square(HoleM * 100.0 + 50.0)) It.RemoveCurrent();
	}
	if (HoleM <= DangerMinHoleM) return;
	ReportDanger(FVector(Op.CenterVoxel) * (double)VoxelSizeCm, FMath::Min(DangerBaseCm + DangerPerHoleMCm * HoleM, DangerMaxCm));
}

void UTownLifeSubsystem::ReportDanger(const FVector& Cm, float RadiusCm)
{
	if (Crowd) Crowd->Scare(Cm, RadiusCm);
}

void UTownLifeSubsystem::GetPlayerPawns(TArray<FVector>& OutCm) const
{
	OutCm.Reset();
	const AGameStateBase* State = GetWorld() ? GetWorld()->GetGameState() : nullptr;
	if (!State) return;
	for (const APlayerState* PS : State->PlayerArray)
	{
		const APawn* P = PS ? PS->GetPawn() : nullptr;
		// En vol de suivi (TownLife.Watch), le joueur n'est qu'une camera : personne ne le regarde.
		if (P && !(P->IsLocallyControlled() && WatchedResident != INDEX_NONE)) OutCm.Add(P->GetActorLocation());
	}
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
	TickFighterAtStart();
}

void UTownLifeSubsystem::RemoveFighter()
{
	if (ATownFighter* F = Fighter.Get())
	{
		F->Destroy();   // EndPlay rend l'habitant a la foule, sur chaque machine
	}
	Fighter.Reset();
}

bool UTownLifeSubsystem::PromoteNearPlayer()
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_Client)
	{
		UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES | sortir un habitant de la foule : cote serveur seulement"));
		return false;
	}
	AChunckManager* M = Manager.Get();
	APlayerController* PC = World->GetFirstPlayerController();
	ACharacter* Player = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
	if (!M || !Player || !HasPopulation())
	{
		UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES | sortir un habitant : pas encore de joueur ou de population"));
		return false;
	}
	RemoveFighter();

	const float PlayerHalf = Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float PlayerRadius = Player->GetCapsuleComponent()->GetScaledCapsuleRadius();
	const FVector PlayerCm = Player->GetActorLocation();
	const FVector PlayerFeet = PlayerCm - FVector(0.f, 0.f, PlayerHalf);

	// 1) Un adulte que la foule montre pres du joueur : il reste ou il est, le joueur vient a cote de lui.
	int32 Resident = INDEX_NONE;
	FVector Feet = FVector::ZeroVector;
	bool bPlayerMoved = false;
	if (Crowd)
	{
		const int32 Near = Crowd->FindShownAdultNear(Population, PlayerCm);
		float Yaw = 0.f;
		FVector ShownFeet;
		float Ground = 0.f;
		if (Near != INDEX_NONE && Crowd->GetShown(Near, ShownFeet, Yaw) && FVector::Dist2D(ShownFeet, PlayerCm) < FighterReachCm
			&& FindGround(*M, ShownFeet + FVector(0.f, 0.f, 50.f), Ground))
		{
			ShownFeet.Z = Ground;
			FVector2D Toward(PlayerCm - ShownFeet);
			if (!Toward.Normalize()) Toward = FVector2D(1.0, 0.0);
			FVector Spot;
			if (FindSpotAround(*World, *M, ShownFeet, Toward, PlayerRadius, PlayerHalf, Player, Spot))
			{
				Resident = Near;
				Feet = ShownFeet;
				Player->SetActorLocation(Spot + FVector(0.f, 0.f, PlayerHalf + 5.f), false, nullptr, ETeleportType::TeleportPhysics);
				M->NotifyPawnTeleported();   // ce saut n'est pas une vitesse (streaming du terrain)
				bPlayerMoved = true;
			}
		}
	}

	// 2) Sinon (personne dehors a portee) : l'adulte qui habite le plus pres vient se poster devant le joueur.
	if (Resident == INDEX_NONE)
	{
		double Best = TNumericLimits<double>::Max();
		for (int32 r = 0; r < Population.Residents.Num(); ++r)
		{
			const FTownResident& R = Population.Residents[r];
			if (R.Trade == ETownTrade::Child || !Population.Places.IsValidIndex(R.Home)) continue;
			const FIntVector& Spot = Population.Places[R.Home].SpotVox;
			const double D = FVector2D::DistSquared(FVector2D(Spot.X, Spot.Y) * VoxelSizeCm, FVector2D(PlayerCm));
			if (D < Best) { Best = D; Resident = r; }
		}
		if (Resident == INDEX_NONE) return false;
		const FVector2D Forward(FRotator(0.f, Player->GetControlRotation().Yaw, 0.f).Vector());
		const float HalfHeight = Population.Residents[Resident].HeightCm * 0.5f;
		// Joueur en l'air (vol) : on travaille au sol sous lui, et on l'y repose a cote de l'habitant.
		FVector Center = PlayerFeet;
		float Under = 0.f;
		const int32 VoxCm = FMath::Max((int32)M->VoxelSize, 1);
		const bool bInAir = M->FindVoxelGroundZ(PlayerCm, 0, FighterAirSearchCm / VoxCm, Under) && PlayerFeet.Z - Under > FighterMaxStepCm;
		if (bInAir) Center.Z = Under;
		if (!FindSpotAround(*World, *M, Center, Forward, PlayerRadius, HalfHeight, Player, Feet))
		{
			UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES | sortir un habitant : pas de place libre autour du joueur"));
			return false;
		}
		if (bInAir)
		{
			Player->SetActorLocation(Center + FVector(0.f, 0.f, PlayerHalf + 5.f), false, nullptr, ETeleportType::TeleportPhysics);
			M->NotifyPawnTeleported();
		}
	}

	// Face a face.
	const FVector PlayerNow = Player->GetActorLocation();
	const float YawToPlayer = (float)FMath::RadiansToDegrees(FMath::Atan2(PlayerNow.Y - Feet.Y, PlayerNow.X - Feet.X));
	const FRotator PlayerFacing(0.f, YawToPlayer + 180.f, 0.f);
	Player->SetActorRotation(PlayerFacing);
	PC->ClientSetRotation(PlayerFacing);   // la camera d'un client distant suit aussi

	const FTownResident& R = Population.Residents[Resident];
	const float HalfHeight = R.HeightCm * 0.5f;
	const FTransform At(FRotator(0.f, YawToPlayer, 0.f), Feet + FVector(0.f, 0.f, HalfHeight + 2.f));
	ATownFighter* F = World->SpawnActorDeferred<ATownFighter>(ATownFighter::StaticClass(), At, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!F) return false;
	F->InitResident(R);
	F->FinishSpawning(At);
	Fighter = F;
	UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES | sorti de la foule : %s | %s | %d cubes, a %.1f m du joueur"),
		*Population.Describe(Resident), bPlayerMoved ? TEXT("le joueur est venu a lui") : TEXT("il est venu au joueur"),
		F->CountCubes(), FVector::Dist2D(Player->GetActorLocation(), F->GetActorLocation()) / 100.0);
	return true;
}

void UTownLifeSubsystem::TickFighterAtStart()
{
	if (bFighterAtStartDone || CVarTownLifeFighterAtStart.GetValueOnGameThread() == 0) return;
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_Client) return;
	const APlayerController* PC = World->GetFirstPlayerController();
	const ACharacter* Player = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
	bool bClockReady = false;
	GetGameSeconds(&bClockReady);
	// AChunckManager::TrySafeSpawn immobilise le pawn tant que le terrain n'est pas definitif, puis le pose : on
	// attend qu'il marche au sol depuis quelques secondes (le temps aussi que la foule se remplisse autour de lui).
	if (!Player || !HasPopulation() || !bClockReady || !Player->GetCharacterMovement()->IsMovingOnGround())
	{
		PawnReadySince = -1.0;
		return;
	}
	const double Now = World->GetTimeSeconds();
	if (PawnReadySince < 0.0) PawnReadySince = Now;
	if (Now - PawnReadySince < FighterStartDelaySeconds) return;
	bFighterAtStartDone = true;   // une seule fois, reussi ou non : ensuite, TownLife.Fighter
	PromoteNearPlayer();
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

int32 UTownLifeSubsystem::PickOccupied(int32 SiteId, ETownActivity Activity, ETownTrade Trade) const
{
	const FSettlementPlan* Plan = GetPlan();
	if (!Plan || !HasPopulation()) return INDEX_NONE;
	FIntPoint Center = FIntPoint::ZeroValue;
	for (const FSettlementSite& S : Plan->Sites)
	{
		if (S.Id == SiteId) Center = S.CenterVox;
	}
	const double Now = GetGameSeconds();
	const int64 DayIndex = (int64)FMath::FloorToDouble(Now / TownTime::Day);
	int32 Best = INDEX_NONE;
	int64 BestD = MAX_int64;
	for (int32 r = 0; r < Population.Residents.Num(); ++r)
	{
		const FTownResident& R = Population.Residents[r];
		if (R.SiteId != SiteId || (Activity == ETownActivity::Work && R.Trade != Trade)) continue;
		const FTownWhere W = TownSchedule::WhereAt(Population, r, Now);
		if (W.bTraveling || W.Activity != Activity || !Population.Places.IsValidIndex(W.Place)) continue;
		const FTownPlace& P = Population.Places[W.Place];
		if (P.bIndoor && !(Activity == ETownActivity::Tavern && TownSchedule::DrinksOutside(Population, r, DayIndex))) continue;
		const int64 DX = (int64)P.SpotVox.X - Center.X, DY = (int64)P.SpotVox.Y - Center.Y;
		if (DX * DX + DY * DY < BestD) { BestD = DX * DX + DY * DY; Best = r; }
	}
	return Best;
}

void UTownLifeSubsystem::TickWatch()
{
	if (WatchedSimNpc != 0)
	{
		UWorld* World = GetWorld();
		APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
		FVector Feet;
		float Yaw = 0.f;
		if (PC && PC->GetPawn() && SimWatchSpot(Feet, Yaw)) PlaceWatchCamera(PC, PC->GetPawn(), Feet, Yaw);
		return;
	}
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
	if (bWatchFixed && BuiltFrom.IsValid())
	{
		// Dans l'axe de la rue, autour du lieu et non de la personne : la camera ne bouge pas pendant qu'elle s'agite.
		const FTownWhere W = TownSchedule::WhereAt(Population, WatchedResident, GetGameSeconds());
		if (Population.Places.IsValidIndex(W.Place) && !W.bTraveling)
		{
			const FTownPlace& At = Population.Places[W.Place];
			const FIntVector& Spot = At.SpotVox;
			FIntVector Street;
			FVector2D Dir;
			if (At.Field != INDEX_NONE)
			{
				// Au champ : avec lui (il avance), mais toujours du meme cote, dans l'axe des rangs.
				const FSettlementField& F = Population.Fields[At.Field];
				const FVector2D Axis = TownFields::RowPoint(F, At.Strip, 0.0, 1.0, 1.0) - TownFields::RowPoint(F, At.Strip, 0.0, 0.0, 1.0);
				Yaw = (float)FMath::RadiansToDegrees(FMath::Atan2(Axis.Y, Axis.X));
			}
			else
			{
				Feet.X = Spot.X * (double)VoxelSizeCm;
				Feet.Y = Spot.Y * (double)VoxelSizeCm;
			}
			if (At.Field == INDEX_NONE && BuiltFrom->StreetViewAt(FIntPoint(Spot.X, Spot.Y), 12 * Population.VoxPerM, 8, Street, Dir)) Yaw = (float)FMath::RadiansToDegrees(FMath::Atan2(-Dir.Y, -Dir.X));
		}
	}
	PlaceWatchCamera(PC, Pawn, Feet, Yaw);
}

void UTownLifeSubsystem::PlaceWatchCamera(APlayerController* PC, APawn* Pawn, const FVector& Feet, float Yaw)
{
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
	// Derriere lui (7 m, 4 m plus haut, sauf reglage), le regard sur lui.
	const FVector Back = FRotator(0.f, Yaw + CVarTownLifeWatchAngle.GetValueOnGameThread(), 0.f).Vector();
	const FVector Eye = Feet - Back * (100.0 * CVarTownLifeWatchDistance.GetValueOnGameThread())
		+ FVector(0.0, 0.0, 100.0 * CVarTownLifeWatchHeight.GetValueOnGameThread());
	const bool bFar = FVector::DistSquared(Pawn->GetActorLocation(), Eye) > FMath::Square(5000.0);
	Pawn->SetActorLocation(Eye, false, nullptr, ETeleportType::TeleportPhysics);
	if (bFar && Manager.IsValid()) Manager->NotifyPawnTeleported();   // ce saut n'est pas une vitesse (streaming du terrain)
	PC->SetControlRotation((Feet + FVector(0.0, 0.0, 120.0) - Eye).Rotation());
}

bool UTownLifeSubsystem::SimWatchSpot(FVector& OutFeet, float& OutYaw)
{
	const double Now = GetGameSeconds();
	auto AtWork = [this, Now](int32 w) { const FSimFieldWorkerView& W = SimView.Workers[w]; return Now >= (double)W.Arrive && Now < (double)W.End; };
	int32 Found = INDEX_NONE;
	for (int32 w = 0; w < SimView.Workers.Num() && Found == INDEX_NONE; ++w)
	{
		if (SimView.Workers[w].Npc == WatchedSimNpc && AtWork(w)) Found = w;
	}
	// Il a fini sa seance (ou personne n'est encore choisi) : un autre, qui fait avancer sa sole sillon par sillon.
	for (int32 w = 0; w < SimView.Workers.Num() && Found == INDEX_NONE; ++w)
	{
		const FSimFieldWorkerView& W = SimView.Workers[w];
		if (!AtWork(w) || W.Rate <= 0 || !FieldView::WorksRows(W.Step)) continue;
		Found = w;
		WatchedSimNpc = W.Npc;
		UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES | la camera suit le paysan simule %u (etape %d, champ %u, sole %d)"), W.Npc, (int32)W.Step, W.Place, W.Sole);
	}
	FVector2D Cm;
	if (Found == INDEX_NONE || !Manager.IsValid() || !ATownCrowdActor::GetSimWorkerPose(SimView, Found, Now, Population.TimeScale, Cm, OutYaw)) return false;
	const double VoxCm = FMath::Max((double)Manager->VoxelSize, 1.0);
	OutFeet = FVector(Cm.X, Cm.Y, Manager->TerrainGenerator.ComputeHeight((float)(Cm.X / VoxCm), (float)(Cm.Y / VoxCm)) * VoxCm);
	return true;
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
	if (FieldsView) FieldsView->ForgetPopulation();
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
		if (FieldsView) FieldsView->HideAll();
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
	if (!FieldsView)
	{
		FActorSpawnParameters Params;
		Params.Name = MakeUniqueObjectName(World, ATownFieldsActor::StaticClass(), TEXT("ChampsDesVilles"));
		Params.ObjectFlags |= RF_Transient;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		FieldsView = World->SpawnActor<ATownFieldsActor>(ATownFieldsActor::StaticClass(), FTransform::Identity, Params);
	}
	if (FieldsView)
	{
		FieldsView->SetHiddenSite(SimSiteId);
		FieldsView->UpdateFields(Population, *M, GameSeconds, Viewers);
		FieldsView->UpdateSimFields(SimView, *M, GameSeconds, Viewers);   // vue vide (aucun village simule) : rien
	}
	RefreshSimClaims();
	TArray<FVector> Players;
	GetPlayerPawns(Players);
	Crowd->UpdateCrowd(Population, *BuiltFrom, *M, GameSeconds, Viewers, Players, ClaimedSeeds);
	Crowd->UpdateSimTalks(SimTalks, *M, GameSeconds, Population.TimeScale, Viewers);   // d'abord : un paysan qui parle quitte son sillon
	Crowd->UpdateSimWorkers(SimView, *M, GameSeconds, Population.TimeScale, Viewers);
	Crowd->UpdateInside(SimRooms, [this](int32 Id) { return GetRoom(Id); }, GetPrison(SimSiteId), SimTalks, *M, GameSeconds, Population.TimeScale, Viewers);
	Crowd->UpdateGather(SimGathers, *M, GameSeconds, Population.TimeScale, Viewers);
}

void UTownLifeSubsystem::SetSimVillage(int32 SiteId, const FSimFieldView& View)
{
	SimSiteId = SiteId;
	SimView = View;
}

void UTownLifeSubsystem::ClearSimVillage()
{
	SimSiteId = INDEX_NONE;
	SimView = FSimFieldView();
	SimTalks.Reset();
	SimRooms.Reset();
	SimGathers.Reset();
}

const FTownRoom* UTownLifeSubsystem::GetRoom(int32 BuildingId)
{
	if (!BuiltFrom.IsValid()) return nullptr;
	if (RoomPlan != BuiltFrom.Get()) { RoomPlan = BuiltFrom.Get(); RoomCache.Reset(); RoomJob.Reset(); }
	if (RoomJob.IsValid() && RoomJob->bDone)
	{
		FTownRoom Done = MoveTemp(RoomJob->Room);
		UE_LOG(LogTownLife, Verbose, TEXT("INTERIEURS | batiment %d : %d places, %.2f ms hors du fil principal"), Done.BuildingId, Done.Spots.Num(), RoomJob->Ms);
		const int32 Planned = Done.Spots.Num();
		RoomJob.Reset();
		// Le plan ne connait pas les trous des joueurs : une place sans sol ne sert plus.
		if (const AChunckManager* M = Manager.Get())
		{
			Done.Spots.RemoveAll([M](const FTownSpot& S) { float Z = 0.f; return !M->FindVoxelGroundZ(S.Cm + FVector(0.0, 0.0, 5.0), 3, 6, Z) || FMath::Abs(Z - S.Cm.Z) > 25.0; });
		}
		if (Planned > 0 && Done.Spots.Num() < Planned) UE_LOG(LogTownLife, Display, TEXT("INTERIEURS | batiment %d : %d places sur %d gardent leur sol"), Done.BuildingId, Done.Spots.Num(), Planned);
		RoomCache.Add(Done.BuildingId, MoveTemp(Done));
	}
	if (const FTownRoom* R = RoomCache.Find(BuildingId)) return R;
	const int32 Index = BuiltFrom->FindBuildingIndex(BuildingId);
	if (RoomJob.IsValid() || Index == INDEX_NONE) return nullptr;
	RoomJob = MakeShared<FRoomJob, ESPMode::ThreadSafe>();
	RoomJob->Room.BuildingId = BuildingId;
	UE::Tasks::Launch(UE_SOURCE_LOCATION, [Job = RoomJob, Plan = BuiltFrom, Index, Vox = VoxelSizeCm]()
	{
		const double T0 = FPlatformTime::Seconds();
		TownInterior::BuildRoom(*Plan, Index, Vox, Job->Room);
		Job->Ms = (FPlatformTime::Seconds() - T0) * 1000.0;
		Job->bDone = true;
	});
	return nullptr;
}

void UTownLifeSubsystem::CollectWet(double ExtraCm, TArray<FVector>& Out) const
{
	const AChunckManager* M = Manager.Get();
	if (!M) return;
	for (const FRiverTrace& R : M->GetGeneratedRivers())
	{
		for (int32 k = 0; k < R.Points.Num(); ++k)
		{
			const double Bed = R.WidthM.IsValidIndex(k) ? R.WidthM[k] * 50.0 : 500.0;
			Out.Emplace(R.Points[k].X * (double)VoxelSizeCm, R.Points[k].Y * (double)VoxelSizeCm, Bed + ExtraCm);
		}
	}
}

EGatherSite UTownLifeSubsystem::GetGatherSite(const FVector2D& NearCm, double RadiusCm, FVector2D& OutCm)
{
	if (!BuiltFrom.IsValid()) return EGatherSite::Searching;
	if (GatherPlan != BuiltFrom.Get()) { GatherPlan = BuiltFrom.Get(); GatherSites.Reset(); }
	// Le rayon par pas de 3 m : dix personnes de plus ne deplacent pas l'assemblee.
	const int32 Size = FMath::DivideAndRoundUp((int32)RadiusCm, 300);
	const FIntVector Key((int32)(NearCm.X / 100.0), (int32)(NearCm.Y / 100.0), Size);
	if (const TSharedPtr<FGatherSite, ESPMode::ThreadSafe>* Known = GatherSites.FindByPredicate([&Key](const TSharedPtr<FGatherSite, ESPMode::ThreadSafe>& X) { return X->Key == Key; }))
	{
		const FGatherSite& S = **Known;
		if (!S.bDone) return EGatherSite::Searching;
		OutCm = S.Cm;
		return S.bFound ? EGatherSite::Found : EGatherSite::None;
	}
	// La recherche prend jusqu'a 15 ms dans une rue serree : hors du fil principal, comme les interieurs.
	const TSharedPtr<FGatherSite, ESPMode::ThreadSafe> S = MakeShared<FGatherSite, ESPMode::ThreadSafe>();
	S->Key = Key;
	GatherSites.Add(S);
	TArray<FVector> Wet;
	CollectWet(200.0, Wet);
	UE::Tasks::Launch(UE_SOURCE_LOCATION, [S, Plan = BuiltFrom, NearCm, Size, Vox = VoxelSizeCm, Wet = MoveTemp(Wet)]()
	{
		const double T0 = FPlatformTime::Seconds();
		S->bFound = TownGather::FindSite(*Plan, NearCm, Size * 300.0, Vox, Wet, S->Cm);
		UE_LOG(LogTownLife, Display, TEXT("RASSEMBLEMENTS | %s en (%.0f m, %.0f m), rayon %d m, %.2f ms hors du fil principal"), S->bFound ? TEXT("une place") : TEXT("AUCUNE place"), S->Cm.X / 100.0, S->Cm.Y / 100.0, Size * 3, (FPlatformTime::Seconds() - T0) * 1000.0);
		S->bDone = true;
	});
	return EGatherSite::Searching;
}

const TownPrison::FSite& UTownLifeSubsystem::GetPrison(int32 SiteId)
{
	if (SiteId != PrisonFor && BuiltFrom.IsValid())
	{
		PrisonFor = SiteId;
		// Les rivieres : le plan des rues ne les connait pas, et le decor se posait dans l'eau.
		TArray<FVector> Wet;
		CollectWet(0.5 * FMath::Max(TownPrison::WidthCm, TownPrison::DepthCm) * UE_SQRT_2 + 600.0, Wet);
		PrisonSite = SiteId == INDEX_NONE ? TownPrison::FSite() : TownPrison::FindSite(*BuiltFrom, SiteId, VoxelSizeCm, Wet);
		if (PrisonSite.bFound) UE_LOG(LogTownLife, Display, TEXT("INTERIEURS | decor du prevot en (%.0f m, %.0f m)"), PrisonSite.Cm.X / 100.0, PrisonSite.Cm.Y / 100.0);
	}
	return PrisonSite;
}

void UTownLifeSubsystem::RefreshSimClaims()
{
	if (SimClaimedSite == SimSiteId && SimClaimedPlan == BuiltFrom.Get()) return;
	for (const uint32 Seed : SimClaimed) ClaimedSeeds.Remove(Seed);
	SimClaimed.Reset();
	SimClaimedSite = SimSiteId;
	SimClaimedPlan = BuiltFrom.Get();
	if (SimSiteId == INDEX_NONE) return;
	// Les paysans de ce site : la simulation a les siens, dans ses propres champs. Le reste du village vit comme avant.
	for (const FTownResident& R : Population.Residents)
	{
		if (R.SiteId != SimSiteId || R.Trade != ETownTrade::Peasant || ClaimedSeeds.Contains(R.Seed)) continue;
		ClaimedSeeds.Add(R.Seed);
		SimClaimed.Add(R.Seed);
	}
	UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES | site #%d simule : %d paysans de la foule laisses a la simulation, ses champs ne sont plus dessines"), SimSiteId, SimClaimed.Num());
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

	// TownLife.SimFields [n] : les champs du village simule tels que CETTE machine les voit (vue recue, ce qui est dessine).
	FAutoConsoleCommandWithWorldAndArgs GTownLifeSimFields(
		TEXT("TownLife.SimFields"),
		TEXT("Village simule : la vue des champs recue (version, somme), les n parcelles les plus proches du joueur et le cout de l'affichage."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UTownLifeSubsystem* Sub = UTownLifeSubsystem::Get(World);
			if (!Sub) return;
			const FSimFieldView& V = Sub->GetSimView();
			const double Now = Sub->GetGameSeconds();
			int32 Present = 0, Women = 0;
			for (const FSimFieldWorkerView& W : V.Workers)
			{
				const bool bThere = Now >= (double)W.Arrive && Now < (double)W.End;
				Present += bThere ? 1 : 0;
				Women += bThere && W.Sex == ENpcSex::Female ? 1 : 0;
			}
			UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES | village simule : site #%d, vue %u, somme %08x, %d parcelles, %d seances dont %d au champ maintenant (%d femmes), %d dessines (%d corps de femme)"),
				Sub->GetSimSiteId(), V.Version, FieldView::Checksum(V), V.Parcels.Num(), V.Workers.Num(), Present, Women, Sub->GetCrowd() ? Sub->GetCrowd()->NumSimWorkersShown() : 0,
				Sub->GetCrowd() ? Sub->GetCrowd()->NumSimWomenShown() : 0);
			TArray<FVector> Viewers;
			Sub->GetLocalViewers(Viewers);
			const FVector2D From = Viewers.Num() > 0 ? FVector2D(Viewers[0]) : FVector2D::ZeroVector;
			// Les parcelles les plus proches du premier point de vue.
			auto DistTo = [&V, &From](int32 p)
			{
				const FSimFieldParcelView& P = V.Parcels[p];
				const double CellCm = SimLand::CellMeters * 100.0;
				return FVector2D::Distance(From, FVector2D(P.CellX + P.SizeX * 0.5, P.CellY + P.SizeY * 0.5) * CellCm);
			};
			TArray<int32> Order;
			for (int32 p = 0; p < V.Parcels.Num(); ++p) Order.Add(p);
			Order.Sort([&DistTo](int32 A, int32 B) { return DistTo(A) < DistTo(B); });
			const int32 Count = Args.Num() > 0 ? FMath::Max(1, FCString::Atoi(*Args[0])) : 4;
			for (int32 k = 0; k < FMath::Min(Count, Order.Num()); ++k)
			{
				const int32 p = Order[k];
				const FSimFieldParcelView& P = V.Parcels[p];
				FString Line;
				for (int32 s = 0; s < FFarmRules::NumSoles; ++s)
				{
					const FSimFieldSoleView& S = P.Soles[s];
					const FieldView::FRows R = FieldView::SoleRows(P, s);
					const double Done = FieldView::DoneAt(V, p, s, Now);
					int32 Pass = 0;
					double DoneCm = 0.0;
					FieldView::Frontier(R, Done, Pass, DoneCm);
					Line += FString::Printf(TEXT(" [sole %d : %s -> %s, %.1f %%, passage %d/%d a %.0f m, pousse %d]"), s, FieldView::LookName(S.Before), FieldView::LookName(S.After),
						100.0 * Done, Pass + 1, R.Passes(), DoneCm / 100.0, S.Growth);
				}
				UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES | champ %u a %.0f m :%s"), P.Place, DistTo(p) / 100.0, *Line);
			}
			if (Sub->GetFields()) UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES | %s"), *Sub->GetFields()->DescribeStats());
		}));

	// TownLife.Fields [site] : les champs d'un site, qui les a votes, et ou en sont leurs lopins.
	FAutoConsoleCommandWithWorldAndArgs GTownLifeFields(
		TEXT("TownLife.Fields"),
		TEXT("Vie des villes : champs d'un site (vote, distance, travaux en cours) et cout de l'affichage. TownLife.Fields [site]."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UTownLifeSubsystem* Sub = UTownLifeSubsystem::Get(World);
			if (!Sub) return;
			const int32 Site = Args.Num() > 0 ? FCString::Atoi(*Args[0]) : INDEX_NONE;
			Sub->RunWhenReady([Site](UTownLifeSubsystem& S)
			{
				const FTownPopulation& P = S.GetPopulation();
				const double Now = S.GetGameSeconds();
				int32 Total[5] = {}, Strips = 0, Workers = 0;
				for (int32 f = 0; f < P.Fields.Num(); ++f)
				{
					const FSettlementField& F = P.Fields[f];
					if (Site != INDEX_NONE && F.SiteId != Site) continue;
					FString Line;
					for (int32 s = 0; s < F.NumStrips(); ++s)
					{
						const int32 N = P.WorkersOn(f, s);
						const FTownStripState St = TownFields::StateOf(F, s, N, Now);
						++Total[(int32)St.Work];
						++Strips;
						Workers += N;
						if (N == 0) Line += FString::Printf(TEXT(" [%d jachere]"), s);
						else Line += FString::Printf(TEXT(" [%d %s %s %.0f %%, %d pers.]"), s, TownFields::WorkName(St.Work), TownFields::CropName(St.Crop), 100.0 * St.Progress, N);
					}
					if (Site == INDEX_NONE) continue;
					double PathM = 0.0;
					for (int32 k = 0; k + 1 < F.Path.Num(); ++k) PathM += FVector2D::Distance(FVector2D(F.Path[k].X, F.Path[k].Y), FVector2D(F.Path[k + 1].X, F.Path[k + 1].Y)) / FMath::Max(F.VoxPerM, 1);
					UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES | champ %d (site #%d) : %d lopins, elu par %d foyers sur %d en %d tour(s) parmi %d terres | pente %.1f %%, a %d m de la premiere maison, chemin de %.0f m |%s"),
						f, F.SiteId, F.NumStrips(), F.VotesFor, F.Voters, F.Rounds, F.Choices, F.SlopePct, F.ClearM, PathM, *Line);
				}
				UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES | champs : %d lopins, %d paysans | labour %d, semis %d, pousse %d, moisson %d, jachere %d"),
					Strips, Workers, Total[0], Total[1], Total[2], Total[3], Total[4]);
				if (const ATownFieldsActor* V = S.GetFields()) UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES | champs affiches : %s"), *V->DescribeStats());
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
					UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES | %02d:00 site %s : %d habitants | %d chez eux, %d au travail, %d a la taverne, %d a l'eglise, %d jouent, %d au marche, %d discutent | %d en chemin, %d dehors a leur poste"),
						HH, Site == INDEX_NONE ? TEXT("tous") : *FString::FromInt(Site), Total,
						Count[(int32)ETownActivity::Home], Count[(int32)ETownActivity::Work], Count[(int32)ETownActivity::Tavern],
						Count[(int32)ETownActivity::Church], Count[(int32)ETownActivity::Play], Count[(int32)ETownActivity::Market], Count[(int32)ETownActivity::Chat], Walking, Outdoor);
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

	// TownLife.Scare [rayon_m] [distance_m] : un danger devant le joueur (ou pres de l'habitant suivi), sans rien creuser.
	// TownLife.Scare trou <rayon_m> [distance_m] : creuse VRAIMENT le terrain (serveur), comme un coup : c'est alors la
	// taille du trou qui decide jusqu'ou l'on a peur.
	FAutoConsoleCommandWithWorldAndArgs GTownLifeScare(
		TEXT("TownLife.Scare"),
		TEXT("Vie des villes (debug) : fait fuir les habitants. TownLife.Scare [rayon en m, 30] [distance devant la camera en m, 8] | trou <rayon en m> [distance] (creuse vraiment)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UTownLifeSubsystem* S = UTownLifeSubsystem::Get(World);
			const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
			if (!S || !PC || !PC->PlayerCameraManager) return;
			const bool bHole = Args.Num() > 1 && Args[0].Equals(TEXT("trou"), ESearchCase::IgnoreCase);
			const int32 First = bHole ? 1 : 0;
			const float RadiusM = Args.Num() > First ? FCString::Atof(*Args[First]) : 30.f;
			const float AheadM = Args.Num() > First + 1 ? FCString::Atof(*Args[First + 1]) : 8.f;
			const FVector At = PC->PlayerCameraManager->GetCameraLocation() + PC->PlayerCameraManager->GetCameraRotation().Vector() * AheadM * 100.f;
			if (bHole)
			{
				for (TActorIterator<AChunckManager> It(World); It; ++It) { It->CarveSphereAt(At, RadiusM); break; }
			}
			else
			{
				S->ReportDanger(At, RadiusM * 100.f);
			}
			UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES | danger signale en %s, rayon %.0f m"), *At.ToCompactString(), RadiusM);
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

	// TownLife.Fighter [off|status|hit|bones 0/1] : l'habitant sorti de la foule.
	FAutoConsoleCommandWithWorldAndArgs GTownLifeFighter(
		TEXT("TownLife.Fighter"),
		TEXT("Vie des villes : TownLife.Fighter (en sortir un pres de toi) | off | status | hit [energie] (debug : un coup dans le torse, 2000 = ton coup de poing) | bones 0/1 (os recalcules quand le maillage est cache)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UTownLifeSubsystem* Sub = UTownLifeSubsystem::Get(World);
			if (!Sub) return;
			if (Args.Num() == 0)
			{
				Sub->RunWhenReady([](UTownLifeSubsystem& S) { S.PromoteNearPlayer(); });
				return;
			}
			if (Args[0].Equals(TEXT("off"), ESearchCase::IgnoreCase))
			{
				Sub->RemoveFighter();
				return;
			}
			ATownFighter* F = Sub->GetFighter();
			if (!F)
			{
				UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES | personne n'est sorti de la foule (TownLife.Fighter)"));
				return;
			}
			USkeletalMeshComponent* Mesh = F->GetMesh();
			if (Args[0].Equals(TEXT("bones"), ESearchCase::IgnoreCase) && Args.Num() > 1)
			{
				F->SetRefreshBonesWhenHidden(FCString::Atoi(*Args[1]) != 0);
				UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES | os recalcules quand le maillage est cache : %s"),
					FCString::Atoi(*Args[1]) != 0 ? TEXT("oui") : TEXT("non (les cubes se figent)"));
				return;
			}
			if (Args[0].Equals(TEXT("status"), ESearchCase::IgnoreCase))
			{
				// La position de la tete, relative a l'acteur : elle change d'un releve a l'autre si les os vivent.
				const FVector Head = F->GetActorTransform().InverseTransformPosition(Mesh->GetSocketLocation(TEXT("head")));
				FVector HeadCube = FVector::ZeroVector;
				TInlineComponentArray<UInstancedStaticMeshComponent*> Cubes(F);
				for (const UInstancedStaticMeshComponent* Cube : Cubes)
				{
					if (Cube->GetAttachSocketName() == TEXT("head"))
					{
						HeadCube = F->GetActorTransform().InverseTransformPosition(Cube->GetComponentLocation());
					}
				}
				UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES | habitant : %d cubes, maillage %s, os %s | tete (os) %s | tete (cubes) %s"),
					F->CountCubes(), Mesh->IsVisible() ? TEXT("visible") : TEXT("cache"),
					Mesh->VisibilityBasedAnimTickOption == EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones ? TEXT("recalcules") : TEXT("figes si cache"),
					*Head.ToString(), *HeadCube.ToString());
				return;
			}
			if (Args[0].Equals(TEXT("hit"), ESearchCase::IgnoreCase))
			{
				// Les memes appels que UMeleeComponent, avec ses valeurs par defaut, sur un segment qui traverse le torse.
				UVoxelBodyComponent* Body = F->GetVoxelBody();
				const FVector Chest = Mesh->GetSocketLocation(TEXT("spine_03"));
				const FVector A = Chest + F->GetActorForwardVector() * 40.f;
				const FVector B = Chest - F->GetActorForwardVector() * 5.f;
				FVoxelBodyEditEntry Entry;
				const int32 Energy = Args.Num() > 1 ? FCString::Atoi(*Args[1]) : 2000;
				Body->BeginStrikeEntry(Entry, 6.f, 5000, Energy);
				const int32 Added = Body->DecideStrikeSegment(A, B, 6.f, 0, Entry);
				int32 Removed = 0, EnergyOut = Energy;   // SubmitStrike lit l'energie disponible dans OutEnergy
				bool bBlocked = false;
				if (Added > 0) Removed = Body->SubmitStrike(Entry, EnergyOut, bBlocked);
				UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES | coup de test : %d segment(s), %d cellules retirees, energie restante %d"),
					Added, Removed, EnergyOut);
			}
		}));

	// TownLife.Watch <index|auto [site]|off> : la camera suit un habitant (auto : un passant pres du centre du site).
	// TownLife.Watch jeu|veillee|marche|taverne|champ|garde|etal [site] : quelqu'un occupe a cela en ce moment.
	FAutoConsoleCommandWithWorldAndArgs GTownLifeWatch(
		TEXT("TownLife.Watch"),
		TEXT("Vie des villes : la camera suit un habitant. TownLife.Watch <index> | auto [site] | jeu|veillee|marche|taverne|champ|garde|etal [site] | simule | off."),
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
			if (Args[0].Equals(TEXT("simule"), ESearchCase::IgnoreCase))
			{
				Sub->SetWatchedSim();
				UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES | la camera suivra un paysan du village simule au travail"));
				return;
			}
			struct FKind { const TCHAR* Name; ETownActivity Activity; ETownTrade Trade; };
			static const FKind Kinds[] = {
				{ TEXT("jeu"), ETownActivity::Play, ETownTrade::Child }, { TEXT("veillee"), ETownActivity::Chat, ETownTrade::Count },
				{ TEXT("marche"), ETownActivity::Market, ETownTrade::Count }, { TEXT("taverne"), ETownActivity::Tavern, ETownTrade::Count },
				{ TEXT("champ"), ETownActivity::Work, ETownTrade::Peasant }, { TEXT("garde"), ETownActivity::Work, ETownTrade::Guard },
				{ TEXT("etal"), ETownActivity::Work, ETownTrade::Merchant } };
			for (const FKind& K : Kinds)
			{
				if (!Args[0].Equals(K.Name, ESearchCase::IgnoreCase)) continue;
				const int32 Site = Args.Num() > 1 ? FCString::Atoi(*Args[1]) : 0;
				Sub->RunWhenReady([K, Site](UTownLifeSubsystem& S)
				{
					const int32 Index = S.PickOccupied(Site, K.Activity, K.Trade);
					if (Index == INDEX_NONE)
					{
						UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES | personne a suivre (%s) en ce moment"), K.Name);
						return;
					}
					S.SetWatched(Index, /*bFixedView*/ true);
					UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES | la camera suit (%s) : %s"), K.Name, *S.GetPopulation().Describe(Index));
				});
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
