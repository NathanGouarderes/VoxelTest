#include "TownLife/TownLifeSubsystem.h"

#include "VoxelTownLifeModule.h"
#include "ChunckManager.h"
#include "Settlement/FSettlementPlan.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"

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

void UTownLifeSubsystem::Tick(float DeltaTime)
{
	AChunckManager* M = FindManager();
	if (!M || !M->SettlementPlan.IsValid()) return;
	if (M->SettlementPlan == BuiltFrom) return;

	// Nouveau plan (generation, ou un batiment ajoute par la croissance) : on reconstruit, au plus toutes les 5 s de
	// temps reel. Pendant ce delai, on garde l'ancienne population et l'ancien plan (BuiltFrom le garde en vie) :
	// rien ne pointe jamais vers un plan detruit.
	const double Now = FPlatformTime::Seconds();
	if (BuiltFrom.IsValid() && Now - LastRebuildRealSeconds < 5.0) return;
	VoxelSizeCm = FMath::Max((int32)M->VoxelSize, 1);
	RebuildPopulation(M->SettlementPlan);
	LastRebuildRealSeconds = Now;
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
			const UTownLifeSubsystem* S = UTownLifeSubsystem::Get(World);
			if (!S || !S->HasPopulation())
			{
				UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES | pas encore de population (villes non generees ?)"));
				return;
			}
			const FTownPopulation& P = S->GetPopulation();
			const int32 Only = Args.Num() > 0 ? FCString::Atoi(*Args[0]) : INDEX_NONE;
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
		}));

	// TownLife.Who <index> : la fiche d'un habitant.
	FAutoConsoleCommandWithWorldAndArgs GTownLifeWho(
		TEXT("TownLife.Who"),
		TEXT("Vie des villes : fiche d'un habitant. TownLife.Who <index>."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			const UTownLifeSubsystem* S = UTownLifeSubsystem::Get(World);
			if (!S || !S->HasPopulation() || Args.Num() == 0) return;
			UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES | %s"), *S->GetPopulation().Describe(FCString::Atoi(*Args[0])));
		}));
}
