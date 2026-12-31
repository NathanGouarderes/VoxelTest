#include "Collapse/VoxelCollapseSubsystem.h"
#include "ChunckManager.h"
#include "Collapse/VoxelCollapseLink.h"
#include "CollapseScene.h"
#include "Engine/World.h"
#include "Async/ParallelFor.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"
#include "Structs/FTerrainGenerator.h"
#include "Serialization/MemoryReader.h"

DEFINE_LOG_CATEGORY_STATIC(LogVoxelCollapse, Log, All);

static TAutoConsoleVariable<int32> CVarCollapseEnabled(TEXT("Voxel.Collapse.Enabled"), 1,
	TEXT("1 = ce qu'un trou detache tombe. 0 = rien ne tombe (comme avant)."), ECVF_Default);
static TAutoConsoleVariable<float> CVarCollapseBudget(TEXT("Voxel.Collapse.BudgetMs"), 2.f,
	TEXT("Temps par image sur le fil du jeu pour ecrire les chutes."), ECVF_Default);

UVoxelCollapseSubsystem* UVoxelCollapseSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* W = WorldContext ? WorldContext->GetWorld() : nullptr;
	return W ? W->GetSubsystem<UVoxelCollapseSubsystem>() : nullptr;
}

AChunckManager* UVoxelCollapseSubsystem::Manager()
{
	if (!ManagerPtr.IsValid() && GetWorld() && GetWorld()->IsGameWorld())
	{
		for (TActorIterator<AChunckManager> It(GetWorld()); It; ++It)
		{
			ManagerPtr = *It;
			It->OnBrushOpCommitted.AddUObject(this, &UVoxelCollapseSubsystem::HandleHole);
			It->OnPatchNeeded.AddUObject(this, &UVoxelCollapseSubsystem::HandleNeeded);
			OnPieces.AddWeakLambda(this, [this](const FCollapsePart& P) { if (ACollapseSceneActor* S = Scene()) { S->Show(P, *ManagerPtr); } });
			OnCrack.AddWeakLambda(this, [this](const FCollapsePart& P) { if (ACollapseSceneActor* S = Scene()) { S->Crack(P, *ManagerPtr); } });
			break;
		}
	}
	return ManagerPtr.Get();
}

ACollapseSceneActor* UVoxelCollapseSubsystem::Scene()
{
	if (GetWorld()->GetNetMode() == NM_DedicatedServer || !ManagerPtr.IsValid()) { return nullptr; }
	if (!ScenePtr.IsValid())
	{
		FActorSpawnParameters Params;
		Params.ObjectFlags |= RF_Transient;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ScenePtr = GetWorld()->SpawnActor<ACollapseSceneActor>(ACollapseSceneActor::StaticClass(), FTransform::Identity, Params);
	}
	return ScenePtr.Get();
}

void UVoxelCollapseSubsystem::Deinitialize()
{
	// Les calculs en cours ne touchent que leur photo du monde ; on les attend pour ne pas quitter sous eux.
	Task.Wait();
	RedoTask.Wait();
	StateTask.Wait();
	Super::Deinitialize();
}

void UVoxelCollapseSubsystem::HandleHole(const FVoxelBrushOp& Op)
{
	AChunckManager* M = ManagerPtr.Get();
	if (!M || !M->HasAuthority() || Op.MaterialId != 0 || CVarCollapseEnabled.GetValueOnGameThread() == 0 || !Rules.bEnabled) { return; }
	if (PendingFrom < 0) { PendingFrom = Op.Seq; }       // les trous suivants rejoignent le meme lot
}

void UVoxelCollapseSubsystem::Start()
{
	AChunckManager* M = ManagerPtr.Get();
	const int32 From = PendingFrom, To = M->LastBrushSeq();
	PendingFrom = -1;
	TSharedPtr<FCollapseWorld, ESPMode::ThreadSafe> Photo = MakeShared<FCollapseWorld, ESPMode::ThreadSafe>();
	M->SnapshotForCollapse(FIntVector(MIN_int32 / 2), FIntVector(MAX_int32 / 2), *Photo);
	Running = MakeShared<FCollapseNews, ESPMode::ThreadSafe>();
	++NumSearches;
	const FCollapseRules R = Rules;
	const IVoxelCollapse* Impl = &VoxelCollapse::Current();
	Task = UE::Tasks::Launch(TEXT("Voxel.Collapse"), [Photo, News = Running, R, Impl, From, To]
	{
		const double T0 = FPlatformTime::Seconds();
		FCollapseTicket T;
		T.FromSeq = From;
		T.ToSeq = To;
		VoxelCollapse::HolesOf(*Photo, T, News->Holes);
		VoxelCollapse::ResolveAll(*Photo, From, To, R, *Impl, News->Parts);
		News->Ms = (FPlatformTime::Seconds() - T0) * 1000.0;
	}, UE::Tasks::ETaskPriority::BackgroundNormal);
}

bool UVoxelCollapseSubsystem::IsOn() const { return Rules.bEnabled && CVarCollapseEnabled.GetValueOnGameThread() != 0 && ManagerPtr.IsValid(); }

void UVoxelCollapseSubsystem::AskStates(TArray<int32> BuildingIds, TFunction<void(const TArray<FCollapsePart>&)> Then)
{
	AChunckManager* M = Manager();
	if (!M || States.IsValid() || BuildingIds.Num() == 0) { return; }
	TSharedPtr<FCollapseWorld, ESPMode::ThreadSafe> Photo = MakeShared<FCollapseWorld, ESPMode::ThreadSafe>();
	M->SnapshotForCollapse(FIntVector(MIN_int32 / 2), FIntVector(MAX_int32 / 2), *Photo);
	States = MakeShared<TArray<FCollapsePart>, ESPMode::ThreadSafe>();
	StatesThen = MoveTemp(Then);
	const FCollapseRules R = Rules;
	const IVoxelCollapse* Impl = &VoxelCollapse::Current();
	StateTask = UE::Tasks::Launch(TEXT("Voxel.Collapse.States"), [Photo, Out = States, Ids = MoveTemp(BuildingIds), R, Impl]
	{
		Out->SetNum(Ids.Num());
		constexpr int32 Batch = 4;
		for (int32 First = 0; First < Ids.Num(); First += Batch)
		{
			ParallelFor(FMath::Min(Batch, Ids.Num() - First), [&](int32 k)
			{
				FCollapseTicket T;
				T.FromSeq = T.ToSeq = MAX_int32;                // aucun trou n'est « nouveau » : rien ne tombe, on lit seulement l'etat
				T.Part = Ids[First + k];
				VoxelCollapse::ResolvePart(*Photo, T, TArray<FCollapsePart>(), R, *Impl, (*Out)[First + k]);
			});
		}
	}, UE::Tasks::ETaskPriority::BackgroundNormal);
}

void UVoxelCollapseSubsystem::StartYield()
{
	AChunckManager* M = ManagerPtr.Get();
	const int32 Id = YieldIds[0], At = M->LastBrushSeq();
	YieldIds.RemoveAt(0);
	if (CVarCollapseEnabled.GetValueOnGameThread() == 0 || !Rules.bEnabled) { return; }
	TSharedPtr<FCollapseWorld, ESPMode::ThreadSafe> Photo = MakeShared<FCollapseWorld, ESPMode::ThreadSafe>();
	M->SnapshotForCollapse(FIntVector(MIN_int32 / 2), FIntVector(MAX_int32 / 2), *Photo);
	Running = MakeShared<FCollapseNews, ESPMode::ThreadSafe>();
	Running->bYield = true;
	++NumSearches;
	const FCollapseRules R = Rules;
	const IVoxelCollapse* Impl = &VoxelCollapse::Current();
	Task = UE::Tasks::Launch(TEXT("Voxel.Collapse.Yield"), [Photo, News = Running, R, Impl, Id, At]
	{
		const double T0 = FPlatformTime::Seconds();
		// De plus en plus faible, jusqu'a ce que quelque chose cede : au pire, il ne porte plus rien.
		for (const int32 Weak : { 660, 330, 100, 10 })
		{
			FCollapsePart P;
			VoxelCollapse::ResolveYield(*Photo, Id, At, Weak, R, *Impl, P);
			if (P.Fallen == 0 && Weak > 10) { continue; }
			News->Parts.Add(MoveTemp(P));
			break;
		}
		News->Ms = (FPlatformTime::Seconds() - T0) * 1000.0;
	}, UE::Tasks::ETaskPriority::BackgroundNormal);
}

void UVoxelCollapseSubsystem::Commit(double BudgetMs)
{
	AChunckManager* M = ManagerPtr.Get();
	const double T0 = FPlatformTime::Seconds();
	while (Queue.Num() > 0)
	{
		// Les chutes s'ecrivent dans l'ordre du calcul : celui qui craque fait attendre les suivants, six secondes au plus.
		if (Queue[0].WarnSeconds > 0)
		{
			if (HoldUntil == 0.0) { HoldUntil = DecidedAt + Queue[0].WarnSeconds; OnCrack.Broadcast(Queue[0]); }
			if (T0 < HoldUntil) { break; }
		}
		HoldUntil = 0.0;
		const double T1 = FPlatformTime::Seconds();
		FCollapsePart P = MoveTemp(Queue[0]);
		Queue.RemoveAt(0);
		FVoxelBrushOp Op;
		Op.PatchFrom = P.Ticket.FromSeq;
		Op.PatchTo = P.Ticket.ToSeq;
		Op.PatchPart = P.Ticket.Part;
		Op.PatchVersion = P.Ticket.Packed();
		Op.Patch = P.Patch;
		M->CommitPatch(Op);
		OnPieces.Broadcast(P);
		++NumFalls;
		WorstCommitMs = FMath::Max(WorstCommitMs, (FPlatformTime::Seconds() - T1) * 1000.0);
		if ((FPlatformTime::Seconds() - T0) * 1000.0 >= BudgetMs) { break; }
	}
}

void UVoxelCollapseSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_Collapse_Tick);
	AChunckManager* M = Manager();
	if (!M || !M->HasAuthority()) { return; }
	if (Bench.Stage > 0) { TickBench(); }
	if (GetWorld()->GetNetMode() != NM_Standalone)
	{
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			APlayerController* PC = It->Get();
			if (!PC || PC->IsLocalController() || PC->FindComponentByClass<UVoxelCollapseLink>()) { continue; }
			UVoxelCollapseLink* Link = NewObject<UVoxelCollapseLink>(PC, TEXT("VoxelCollapseLink"));
			Link->RegisterComponent();
		}
	}

	if (States.IsValid() && StateTask.IsCompleted())
	{
		const TSharedPtr<TArray<FCollapsePart>, ESPMode::ThreadSafe> Got = States;
		TFunction<void(const TArray<FCollapsePart>&)> Then = MoveTemp(StatesThen);
		States.Reset();
		if (Then) { Then(*Got); }
	}
	if (Running.IsValid() && Task.IsCompleted())
	{
		const TSharedPtr<FCollapseNews, ESPMode::ThreadSafe> News = Running;
		Running.Reset();
		WorstSearchMs = FMath::Max(WorstSearchMs, News->Ms);
		int32 Fallen = 0, Lost = 0, Falls = 0;
		for (const FCollapsePart& P : News->Parts) { Fallen += P.Fallen; Lost += P.Lost; Falls += P.Patch.IsValid(); }
		if (News->Parts.Num() > 0)
		{
			UE_LOG(LogVoxelCollapse, Display, TEXT("EFFONDREMENT | %d trous, %d batiments touches, %d chutes, %d voxels (%.1f m3), %d sans place, calcul %.0f ms hors du jeu"),
				News->Holes.Num(), News->Parts.Num(), Falls, Fallen, Fallen * 0.001, Lost, News->Ms);
		}
		DecidedAt = FPlatformTime::Seconds();
		OnDecided.Broadcast(*News);
		for (FCollapsePart& P : News->Parts) { if (P.Patch.IsValid() && !P.Patch->IsEmpty()) { Queue.Add(MoveTemp(P)); } }
		// L'ordre d'ecriture ne change pas le resultat ? Si : deux tas voisins se recouvrent. On garde donc l'ordre du calcul.
	}
	if (Queue.Num() > 0) { Commit(CVarCollapseBudget.GetValueOnGameThread()); }
	else if (PendingFrom >= 0 && !Running.IsValid()) { Start(); }
	else if (YieldIds.Num() > 0 && !Running.IsValid()) { StartYield(); }
}

// ---------------- Mesure ----------------

void UVoxelCollapseSubsystem::StartBench(int32 Buildings, double RadiusM, const FVector2D& AtM)
{
	Bench = FBench();
	Bench.Stage = 1;
	Bench.Buildings = Buildings;
	Bench.RadiusM = RadiusM;
	Bench.AtM = AtM;
	Bench.Began = FPlatformTime::Seconds();
}

void UVoxelCollapseSubsystem::TickBench()
{
	AChunckManager* M = ManagerPtr.Get();
	const double Now = FPlatformTime::Seconds(), Ms = FApp::GetDeltaTime() * 1000.0;
	const int32 k = Bench.Stage - 1;
	++Bench.Frames[k];
	Bench.Sum[k] += Ms;
	Bench.Worst[k] = FMath::Max(Bench.Worst[k], Ms);
	Bench.Over33[k] += Ms > 33.0;
	if (Bench.Stage == 1)
	{
		if (Now - Bench.Began < 10.0) { return; }
		Bench.Stage = 2;
		Bench.Began = Now;
		int32 Done = 0;
		const double Vox = M->VoxelSize;
		if (Bench.Buildings > 0 && M->SettlementPlan.IsValid())
		{
			TArray<const FBuildingDesc*> Near;
			const FVector2D At = Bench.AtM * 100.0 / Vox;
			for (const FBuildingDesc& B : M->SettlementPlan->Buildings) { if (B.Floors > 0) { Near.Add(&B); } }
			Near.Sort([At](const FBuildingDesc& A, const FBuildingDesc& B) { const double DA = FVector2D::DistSquared(FVector2D(BuildingCenterXY(A)), At), DB = FVector2D::DistSquared(FVector2D(BuildingCenterXY(B)), At); return DA != DB ? DA < DB : A.Id < B.Id; });
			for (; Done < Bench.Buildings && Done < Near.Num(); ++Done)
			{
				const FBuildingDesc& B = *Near[Done];
				const FIntPoint C = BuildingCenterXY(B);
				Bench.Holes.Emplace(FVector(C.X, C.Y, B.BaseZ) * Vox, (float)(FMath::Min(B.SizeXY.X, B.SizeXY.Y) * 0.55 * Vox / 100.0));
			}
		}
		else
		{
			FCollapseWorld Photo;
			M->SnapshotForCollapse(FIntVector(0), FIntVector(-1), Photo);
			FTerrainGenerator Gen;
			Gen.SetConfig(Photo.Terrain);
			const FVector2D At = Bench.AtM * 100.0;
			M->CarveSphereAt(FVector(At, Gen.ComputeHeight((float)(At.X / Vox), (float)(At.Y / Vox)) * Vox), (float)Bench.RadiusM);
		}
		UE_LOG(LogVoxelCollapse, Display, TEXT("MESURE | %d trous, deux par image ; preparation %.1f ms"), FMath::Max(1, Done), (FPlatformTime::Seconds() - Now) * 1000.0);
		return;
	}
	for (int32 n = 0; n < 2 && Bench.Holes.Num() > 0; ++n)
	{
		const TPair<FVector, float> H = Bench.Holes.Pop(EAllowShrinking::No);
		M->CarveSphereAt(H.Key, H.Value);
	}
	if (Ms > 33.0) { UE_LOG(LogVoxelCollapse, Display, TEXT("MESURE | image de %.0f ms, %.1f s apres ; %d parties a ecrire, %d en mouvement"), Ms, Now - Bench.Began, Queue.Num(), Scene() ? Scene()->NumMoving() : 0); }
	const ACollapseSceneActor* S = Scene();
	if (Bench.Holes.Num() > 0 || !IsIdle() || (S && S->NumMoving() > 0)) { Bench.Quiet = 0.0; }
	else if (Bench.Quiet == 0.0) { Bench.Quiet = Now; }
	if (Now - Bench.Began < 120.0 && (Bench.Quiet == 0.0 || Now - Bench.Quiet < 5.0)) { return; }
	const double A = Bench.Sum[0] / FMath::Max(1, Bench.Frames[0]), B = Bench.Sum[1] / FMath::Max(1, Bench.Frames[1]);
	UE_LOG(LogVoxelCollapse, Display, TEXT("MESURE | calme : %.2f ms en moyenne, pire %.1f, %d images de plus de 33 ms sur %d. Pendant %.0f s : %.2f ms (%+.2f), pire %.1f, %d images de plus de 33 ms sur %d. %d chutes, pire ecriture %.2f ms, pire recherche %.0f ms (autre fil)"),
		A, Bench.Worst[0], Bench.Over33[0], Bench.Frames[0], Now - Bench.Began, B, B - A, Bench.Worst[1], Bench.Over33[1], Bench.Frames[1], NumFalls, WorstCommitMs, WorstSearchMs);
	Bench.Stage = 0;
}

// ---------------- CLIENT ----------------

void UVoxelCollapseSubsystem::HandleNeeded(const FVoxelBrushOp& Op)
{
	AChunckManager* M = ManagerPtr.Get();
	if (!M || M->HasAuthority()) { return; }
	if (NeededSeq != Op.Seq)
	{
		NeededSeq = Op.Seq;
		bAsked = false;
		Redo.Reset();
		if (FCollapseTicket::VersionOf(Op.PatchVersion) != VoxelCollapse::AlgorithmVersion) { bAsked = true; if (AskServer) { AskServer(Op.Seq); } return; }
		TSharedPtr<FCollapseWorld, ESPMode::ThreadSafe> Photo = MakeShared<FCollapseWorld, ESPMode::ThreadSafe>();
		M->SnapshotForCollapse(FIntVector(MIN_int32 / 2), FIntVector(MAX_int32 / 2), *Photo);
		FCollapseTicket T;
		T.FromSeq = Op.PatchFrom;
		T.ToSeq = Op.PatchTo;
		T.Part = Op.PatchPart;
		T.WeakPerMille = FCollapseTicket::WeakOf(Op.PatchVersion);
		// Les parties deja ecrites du meme lot : leur contenu est dans l'index, avec un Seq superieur a PatchTo.
		TArray<FCollapsePart> Earlier;
		if (Photo->Brushes.IsValid())
		{
			TArray<TPair<int32, int32>> Found;
			for (int32 i = 0; i < Photo->Brushes->Num(); ++i)
			{
				const FVoxelBrushOp& O = Photo->Brushes->GetOp(i);
				if (O.Type == EVoxelBrushType::Patch && O.PatchFrom == T.FromSeq && O.PatchTo == T.ToSeq && O.Seq < Op.Seq) { Found.Emplace(O.Seq, i); }
			}
			Found.Sort([](const TPair<int32, int32>& A, const TPair<int32, int32>& B) { return A.Key < B.Key; });
			for (const TPair<int32, int32>& F : Found)
			{
				FCollapsePart& P = Earlier.AddDefaulted_GetRef();
				P.Ticket.Part = Photo->Brushes->GetOp(F.Value).PatchPart;
				P.Patch = Photo->Brushes->GetOp(F.Value).Patch;
			}
		}
		Redo = MakeShared<FCollapsePart, ESPMode::ThreadSafe>();
		const FCollapseRules R = Rules;
		const IVoxelCollapse* Impl = &VoxelCollapse::Current();
		RedoTask = UE::Tasks::Launch(TEXT("Voxel.Collapse.Redo"), [Photo, T, Earlier = MoveTemp(Earlier), R, Impl, Out = Redo]
		{
			VoxelCollapse::ResolvePart(*Photo, T, Earlier, R, *Impl, *Out);
		}, UE::Tasks::ETaskPriority::BackgroundNormal);
		return;
	}
	if (!Redo.IsValid() || !RedoTask.IsCompleted() || bAsked) { return; }
	if (Redo->Patch.IsValid() && Redo->Patch->Checksum() == Op.PatchCheck)
	{
		M->SetPendingPatch(Op.Seq, Redo->Patch);
		OnPieces.Broadcast(*Redo);
		++NumFalls;
		return;
	}
	++NumMismatch;
	bAsked = true;
	UE_LOG(LogVoxelCollapse, Warning, TEXT("EFFONDREMENT | ligne %d : somme differente de celle du serveur, contenu demande"), Op.Seq);
	if (AskServer) { AskServer(Op.Seq); }
}

void UVoxelCollapseSubsystem::ReceivePatch(int32 Seq, const TArray<uint8>& Bytes)
{
	AChunckManager* M = ManagerPtr.Get();
	if (!M || M->HasAuthority()) { return; }
	TSharedPtr<FVoxelPatch, ESPMode::ThreadSafe> P = MakeShared<FVoxelPatch, ESPMode::ThreadSafe>();
	FMemoryReader Ar(Bytes);
	P->Serialize(Ar);
	if (!Ar.IsError()) { M->SetPendingPatch(Seq, P); }
}

// ---------------- Commandes ----------------

#if !UE_BUILD_SHIPPING
/** Pour les photos : se placer a cote d'un lieu et le regarder. En metres. */
static void CollapseLook(const TArray<FString>& Args, UWorld* World)
{
	UVoxelCollapseSubsystem* S = World ? World->GetSubsystem<UVoxelCollapseSubsystem>() : nullptr;
	AChunckManager* M = S ? S->Manager() : nullptr;
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	ACharacter* Me = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
	if (!M || !Me || World->GetNetMode() == NM_Client || Args.Num() < 2) { return; }
	const double Away = Args.Num() > 2 ? FCString::Atod(*Args[2]) : 40.0, Up = Args.Num() > 3 ? FCString::Atod(*Args[3]) : 15.0;
	FCollapseWorld Photo;
	M->SnapshotForCollapse(FIntVector(0), FIntVector(-1), Photo);
	FTerrainGenerator Gen;
	Gen.SetConfig(Photo.Terrain);
	const double Vox = M->VoxelSize;
	const FVector2D At(FCString::Atod(*Args[0]) * 100.0, FCString::Atod(*Args[1]) * 100.0), From = At + FVector2D(-0.8, -0.6) * Away * 100.0;
	const FVector Target(At, Gen.ComputeHeight((float)(At.X / Vox), (float)(At.Y / Vox)) * Vox + 300.0);
	const FVector Eye(From, FMath::Max(Target.Z, Gen.ComputeHeight((float)(From.X / Vox), (float)(From.Y / Vox)) * Vox) + Up * 100.0);
	Me->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
	Me->GetCharacterMovement()->StopMovementImmediately();
	Me->SetActorLocation(Eye, false, nullptr, ETeleportType::TeleportPhysics);
	PC->SetControlRotation((Target - Eye).Rotation());
	UE_LOG(LogVoxelCollapse, Display, TEXT("EFFONDREMENT | regard vers (%s m, %s m), sol a %.1f m"), *Args[0], *Args[1], Target.Z / 100.0 - 3.0);
}
static void CollapseBench(const TArray<FString>& Args, UWorld* World)
{
	UVoxelCollapseSubsystem* S = World ? World->GetSubsystem<UVoxelCollapseSubsystem>() : nullptr;
	if (!S || !S->Manager() || World->GetNetMode() == NM_Client || Args.Num() < 2) { UE_LOG(LogVoxelCollapse, Display, TEXT("Usage : VoxelAI.Bench.HundredBuildings x y [nombre], ou x y champ rayon. En metres.")); return; }
	const bool bField = Args.Num() > 3 && Args[2] == TEXT("champ");
	S->StartBench(bField ? 0 : Args.Num() > 2 ? FCString::Atoi(*Args[2]) : 100, bField ? FCString::Atod(*Args[3]) : 0.0, FVector2D(FCString::Atod(*Args[0]), FCString::Atod(*Args[1])));
}
static FAutoConsoleCommandWithWorldAndArgs GCollapseBench(TEXT("VoxelAI.Bench.HundredBuildings"), TEXT("Phase 12B, mesure (serveur). Creuse pour de vrai : a lancer dans un monde d'essai. x y [nombre], ou x y champ rayon."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CollapseBench));
static FAutoConsoleCommandWithWorldAndArgs GCollapseLook(TEXT("Voxel.Collapse.Look"), TEXT("Phase 12B, pour les photos : x y [distance] [hauteur], en metres."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CollapseLook));
#endif

static void CollapseCheck(const TArray<FString>& Args, UWorld* World)
{
	UVoxelCollapseSubsystem* S = World ? World->GetSubsystem<UVoxelCollapseSubsystem>() : nullptr;
	AChunckManager* M = S ? S->Manager() : nullptr;
	if (!M) { return; }
	UE_LOG(LogVoxelCollapse, Display, TEXT("EFFONDREMENT | %d recherches, %d chutes ecrites, %d ecarts ; pire calcul %.0f ms (autre fil), pire ecriture %.2f ms (fil du jeu)"),
		S->NumSearches, S->NumFalls, S->NumMismatch, S->WorstSearchMs, S->WorstCommitMs);
	if (const ACollapseSceneActor* Scene = S->Scene()) { UE_LOG(LogVoxelCollapse, Display, TEXT("EFFONDREMENT | image : %d morceaux vus tomber, %d poses directement, %d en mouvement ; pire image %.2f ms"), Scene->Shown, Scene->Direct, Scene->NumMoving(), Scene->WorstMs); }
	// « monde [km] » : rien du monde d'origine ne doit ceder tout seul.
	if (Args.Num() == 0 || Args[0] != TEXT("monde")) { return; }
	const int32 Km = Args.Num() > 1 ? FMath::Clamp(FCString::Atoi(*Args[1]), 1, 20) : 10;
	FVector At = FVector::ZeroVector;
	if (const APlayerController* PC = World->GetFirstPlayerController()) { if (PC->GetPawn()) { At = PC->GetPawn()->GetActorLocation(); } }
	const FIntPoint Mid((int32)(At.X / M->VoxelSize), (int32)(At.Y / M->VoxelSize));
	TSharedPtr<FCollapseWorld, ESPMode::ThreadSafe> Photo = MakeShared<FCollapseWorld, ESPMode::ThreadSafe>();
	M->SnapshotForCollapse(FIntVector(0), FIntVector(-1), *Photo);
	const FCollapseRules R = S->Rules;
	UE::Tasks::Launch(TEXT("Voxel.Collapse.Check"), [Photo, R, Mid, Km]
	{
		const IVoxelCollapse& Impl = VoxelCollapse::Current();
		// Batiments, six a la fois.
		int32 Bad = 0, Weak = MAX_int32, WeakId = 0, MaxCell = 1, LooseIn = 0;
		int64 LooseCells = 0;
		TSet<int32> Sites;
		const double T0 = FPlatformTime::Seconds();
		const TArray<FBuildingDesc> None;
		const TArray<FBuildingDesc>& All = Photo->Plan.IsValid() ? Photo->Plan->Buildings : None;
		constexpr int32 Batch = 6;
		for (int32 First = 0; First < All.Num(); First += Batch)
		{
			FCollapsePart Parts[Batch];
			ParallelFor(FMath::Min(Batch, All.Num() - First), [&](int32 k) { VoxelCollapse::CheckBuilding(*Photo, All[First + k].Id, R, Impl, Parts[k]); });
			for (int32 k = 0; k < Batch && First + k < All.Num(); ++k)
			{
				const FBuildingDesc& B = All[First + k];
				const FCollapsePart& P = Parts[k];
				Sites.Add(B.SettlementId);
				MaxCell = FMath::Max(MaxCell, P.CellVox);
				LooseIn += P.Loose > 0;
				LooseCells += P.Loose;
				if (P.MarginPerMille < Weak) { Weak = P.MarginPerMille; WeakId = B.Id; }
				if (P.Fallen == 0 || ++Bad > 40) { continue; }
				const FCollapsePiece& Q = P.Pieces[0];
				UE_LOG(LogVoxelCollapse, Warning, TEXT("EFFONDREMENT | batiment %d (type %d, %dx%d voxels, %d etages) : %d cellules cedent faute d'appui, morceau de %d voxels en (%d,%d,%d) materiau %d, base %d"),
					B.Id, (int32)B.Type, B.SizeXY.X, B.SizeXY.Y, B.Floors, P.Fallen, Q.Voxels, Q.Min.X, Q.Min.Y, Q.Min.Z, Q.Material, B.BaseZ);
			}
			if ((First / Batch) % 100 == 99) { UE_LOG(LogVoxelCollapse, Display, TEXT("EFFONDREMENT | ... %d batiments sur %d, %d cedent, %.0f s"), First + Batch, All.Num(), Bad, FPlatformTime::Seconds() - T0); }
		}
		UE_LOG(LogVoxelCollapse, Display, TEXT("EFFONDREMENT | monde d'origine : %d batiments de %d sites, %d cedent faute d'appui ; %d portent un decor deja detache (%lld voxels, jamais touches) ; plus faible appui %d pour mille du besoin (batiment %d) ; plus grosse cellule %d voxels ; %.1f s"),
			All.Num(), Sites.Num(), Bad, LooseIn, LooseCells, Weak, WeakId, MaxCell, FPlatformTime::Seconds() - T0);

		// Relief : tuiles de 256 m, cellules de 2 m, autour de la surface.
		const double T1 = FPlatformTime::Seconds();
		const int32 Tile = 128, Cell = 20, Side = FMath::DivideAndRoundUp(Km * 10000, Tile * Cell);
		int32 BadTiles = 0, Margin = MAX_int32, LooseTiles = 0;
		int64 Cells = 0;
		FTerrainGenerator Gen;
		Gen.SetConfig(Photo->Terrain);
		for (int32 T = 0; T < Side * Side; ++T)
		{
			const int32 X0 = Mid.X + (T % Side - Side / 2) * Tile * Cell, Y0 = Mid.Y + (T / Side - Side / 2) * Tile * Cell;
			float Lo = MAX_flt, Hi = -MAX_flt;
			for (int32 k = 0; k < 81; ++k)
			{
				const float H = Gen.ComputeHeight((float)(X0 + (k % 9) * Tile * Cell / 8), (float)(Y0 + (k / 9) * Tile * Cell / 8));
				Lo = FMath::Min(Lo, H);
				Hi = FMath::Max(Hi, H);
			}
			const int32 SZ = FMath::Clamp((int32)((Hi - Lo) / Cell) + 24, 32, 240);
			int32 Mg = 0, Loose = 0;
			const int32 N = VoxelCollapse::CheckRelief(*Photo, FIntVector(X0, Y0, (int32)Hi + 8 * Cell - SZ * Cell), FIntVector(Tile, Tile, SZ), Cell, R, Impl, Mg, Loose);
			Margin = FMath::Min(Margin, Mg);
			Cells += N;
			LooseTiles += Loose > 0;
			if (N > 0 && ++BadTiles <= 10) { UE_LOG(LogVoxelCollapse, Warning, TEXT("EFFONDREMENT | relief : %d cellules cedent faute d'appui dans la tuile (%d,%d)"), N, X0, Y0); }
		}
		UE_LOG(LogVoxelCollapse, Display, TEXT("EFFONDREMENT | monde d'origine : relief %d km2, %d tuiles, %d ou quelque chose cede (%lld cellules), %d avec un bloc deja detache ; plus faible appui %d pour mille ; %.1f s"),
			Km * Km, Side * Side, BadTiles, Cells, LooseTiles, Margin, FPlatformTime::Seconds() - T1);
	}, UE::Tasks::ETaskPriority::BackgroundNormal);
}
static FAutoConsoleCommandWithWorldAndArgs GCollapseCheck(TEXT("Voxel.Collapse.Check"),
	TEXT("Etat de l'effondrement. « Voxel.Collapse.Check monde [km] » : rien du monde d'origine ne doit ceder seul."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&CollapseCheck));
