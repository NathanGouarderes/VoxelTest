#include "Settlement/SettlementGrowthSubsystem.h"

#include "ChunckManager.h"
#include "Settlement/SettlementGrowth.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

TStatId USettlementGrowthSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(USettlementGrowthSubsystem, STATGROUP_Tickables);
}

bool USettlementGrowthSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	// Pas dans l'editeur hors jeu, ni dans les previsualisations.
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

AChunckManager* USettlementGrowthSubsystem::FindManager()
{
	if (AChunckManager* M = CachedManager.Get())
	{
		return M;
	}
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<AChunckManager> It(World); It; ++It)
	{
		CachedManager = *It;
		return *It;
	}
	return nullptr;
}

void USettlementGrowthSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	TRACE_CPUPROFILER_EVENT_SCOPE(Settlement_GrowthTick);

	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_Client)
	{
		return;   // le serveur seul decide ; les clients recoivent le journal
	}
	AChunckManager* M = FindManager();
	if (!M || !M->SettlementPlan.IsValid() || !M->SettlementGrowth.IsInitialized())
	{
		return;
	}

	const FSettlementGrowthParams& G = M->SettlementParams.Growth;
	if (G.bLiveGrowth)
	{
		const double Speed = (SpeedOverride > 0.f) ? (double)SpeedOverride : (double)G.LiveSpeedMultiplier;
		// DeltaTime en secondes reelles ; GameDaysPerRealHour jours de jeu par heure reelle.
		DayAccumulator += (double)DeltaTime * ((double)G.GameDaysPerRealHour / 3600.0) * Speed;
	}
	const int32 WholeDays = (int32)FMath::Min(FMath::FloorToDouble(DayAccumulator), (double)MaxPendingDays);
	DayAccumulator -= WholeDays;
	PendingDays = FMath::Clamp(PendingDays + WholeDays, 0, MaxPendingDays);

	const int32 Run = FMath::Min(PendingDays, MaxDaysPerTick);
	PendingDays -= Run;
	for (int32 d = 0; d < Run; ++d)
	{
		RunOneDay(*M);
	}
}

void USettlementGrowthSubsystem::RunOneDay(AChunckManager& M)
{
	TArray<FGrowthRequest> Requests;
	// Le plan est relu a chaque jour : chaque requete appliquee en publie une nouvelle version.
	M.SettlementGrowth.StepDay(*M.SettlementPlan, Requests);

	for (const FGrowthRequest& R : Requests)
	{
		if (R.Op == EGrowthRequestOp::Add)
		{
			const int32 NewId = M.ServerAddSettlementBuilding(R.Desc);
			M.SettlementGrowth.OnAddResult(*M.SettlementPlan, R, NewId);
			if (NewId > 0)
			{
				UE_LOG(LogTemp, Log, TEXT("SETTLEMENT | jour %lld : chantier ouvert, batiment %d (site %d)"),
					M.SettlementGrowth.GetDay(), NewId, R.Desc.SettlementId);
			}
		}
		else
		{
			M.ServerUpdateSettlementBuilding(R.Desc);
			if (R.Desc.BuildStage == BuildStages::Done)
			{
				UE_LOG(LogTemp, Log, TEXT("SETTLEMENT | jour %lld : %s acheve, batiment %d (site %d)"),
					M.SettlementGrowth.GetDay(), R.bSurelevation ? TEXT("surelevation") : TEXT("maison"), R.Desc.Id, R.Desc.SettlementId);
			}
		}
	}
}

void USettlementGrowthSubsystem::LogState()
{
	AChunckManager* M = FindManager();
	if (!M || !M->SettlementPlan.IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("SETTLEMENT | croissance : pas de manager ou pas de plan"));
		return;
	}
	M->SettlementGrowth.DebugLog(*M->SettlementPlan);
	UE_LOG(LogTemp, Log, TEXT("SETTLEMENT | vitesse %.1f, jours en attente %d"), SpeedOverride, PendingDays);
}

// ---------- Commandes console ----------

static FAutoConsoleCommandWithWorldAndArgs GSettlementGrowthSpeedCmd(
	TEXT("Settlement.Growth.Speed"),
	TEXT("Settlement.Growth.Speed <x> : multiplie la vitesse de croissance (3600 = 1 jour de jeu par seconde, 0 = valeur du manager)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (USettlementGrowthSubsystem* S = World ? World->GetSubsystem<USettlementGrowthSubsystem>() : nullptr)
		{
			S->SetSpeed(Args.Num() > 0 ? FCString::Atof(*Args[0]) : 0.f);
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs GSettlementGrowthDaysCmd(
	TEXT("Settlement.Growth.Days"),
	TEXT("Settlement.Growth.Days <n> : avance la croissance de n jours de jeu."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (USettlementGrowthSubsystem* S = World ? World->GetSubsystem<USettlementGrowthSubsystem>() : nullptr)
		{
			S->AdvanceDays(Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 1);
		}
	}));

static FAutoConsoleCommandWithWorldAndArgs GSettlementGrowthLogCmd(
	TEXT("Settlement.Growth.Log"),
	TEXT("Settlement.Growth.Log : population, places, chantiers et lots restants de chaque site."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
	{
		if (USettlementGrowthSubsystem* S = World ? World->GetSubsystem<USettlementGrowthSubsystem>() : nullptr)
		{
			S->LogState();
		}
	}));
