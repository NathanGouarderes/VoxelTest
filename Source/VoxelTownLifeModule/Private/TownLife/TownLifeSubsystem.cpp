#include "TownLife/TownLifeSubsystem.h"

#include "VoxelTownLifeModule.h"
#include "ChunckManager.h"
#include "Settlement/FSettlementPlan.h"
#include "TownLife/TownSchedule.h"
#include "Clock/WorldClockSubsystem.h"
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
					UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES | %02d:00 site %s : %d habitants | %d chez eux, %d au travail, %d a la taverne, %d a l'eglise, %d jouent | %d en chemin, %d dehors a leur poste"),
						HH, Site == INDEX_NONE ? TEXT("tous") : *FString::FromInt(Site), Total,
						Count[(int32)ETownActivity::Home], Count[(int32)ETownActivity::Work], Count[(int32)ETownActivity::Tavern],
						Count[(int32)ETownActivity::Church], Count[(int32)ETownActivity::Play], Walking, Outdoor);
					if (OnlyHour != INDEX_NONE) break;
				}
				const double Ms = (FPlatformTime::Seconds() - T0) * 1000.0;
				UE_LOG(LogTownLife, Display, TEXT("VIE DES VILLES | recensement : %d journees calculees en %.1f ms (%.2f us chacune)"),
					Evaluated, Ms, Evaluated > 0 ? Ms * 1000.0 / Evaluated : 0.0);
			});
		}));
}
