// Phase 10B : les commandes de debug du marche. Elles lisent, elles ne changent rien. Absentes de la version livree.
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "NpcLandSubsystem.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Sim/SimWorld.h"
#include "Sim/SimDailyLife.h"

DEFINE_LOG_CATEGORY_STATIC(LogNpcTradeCommand, Log, All);

namespace
{
	// Comme les autres commandes du village : attend qu'il soit pret, et seulement chez le serveur.
	void NpcTradeRun(UWorld* World, TFunction<void(FSimWorld*)> Do)
	{
		UNpcLandSubsystem* Land = World && World->GetNetMode() != NM_Client ? UNpcLandSubsystem::Get(World) : nullptr;
		if (!Land) { UE_LOG(LogNpcTradeCommand, Display, TEXT("Commande du serveur seulement.")); return; }
		Land->RunWhenReady([Do](UNpcLandSubsystem& Ready) { if (FSimWorld* Village = Ready.GetVillage()) { Do(Village); } });
	}

	FNpcId NpcTradeId(const FString& Text) { return FNpcId((uint32)FCString::Strtoui64(*Text, nullptr, 10)); }

	void NpcTradeMarket(const TArray<FString>&, UWorld* World)
	{
		NpcTradeRun(World, [](FSimWorld* V) { UE_LOG(LogNpcTradeCommand, Display, TEXT("%s\n%s\n%s"), *DescribeMarket(*V), *DescribeOrders(*V), *DescribeFraud(*V)); });
	}

	void NpcTradeHaggle(const TArray<FString>& Args, UWorld* World)
	{
		NpcTradeRun(World, [Args](FSimWorld* V)
		{
			if (Args.Num() < 3) { UE_LOG(LogNpcTradeCommand, Display, TEXT("Usage : VoxelAI.Haggle <id vendeur> <id acheteur> <bien>")); return; }
			UE_LOG(LogNpcTradeCommand, Display, TEXT("%s"), *DescribeHaggle(*V, NpcTradeId(Args[0]), NpcTradeId(Args[1]), V->Catalog.IsValid() ? V->Catalog->FindGood(FName(*Args[2])) : FGoodIndex()));
		});
	}

	void NpcTradeDebts(const TArray<FString>& Args, UWorld* World)
	{
		NpcTradeRun(World, [Args](FSimWorld* V) { UE_LOG(LogNpcTradeCommand, Display, TEXT("%s"), Args.Num() > 0 ? *FormatDebtSheet(*V, NpcTradeId(Args[0])) : *DescribeDebts(*V)); });
	}

	void NpcTradeMoney(const TArray<FString>&, UWorld* World)
	{
		NpcTradeRun(World, [](FSimWorld* V) { UE_LOG(LogNpcTradeCommand, Display, TEXT("%s"), *DescribeMoney(*V)); });
	}

	void NpcTradeShortage(const TArray<FString>&, UWorld* World)
	{
		NpcTradeRun(World, [](FSimWorld* V) { UE_LOG(LogNpcTradeCommand, Display, TEXT("%s\n%s\n%s\n%s"), *DescribeLord(*V), *DescribeCrisis(*V), *DescribeMint(*V), *DescribeSchool(*V)); });
	}

	void NpcTradeTowns(const TArray<FString>&, UWorld* World)
	{
		NpcTradeRun(World, [](FSimWorld* V) { UE_LOG(LogNpcTradeCommand, Display, TEXT("%s"), *DescribeTowns(*V)); });
	}

	void NpcTradeFaith(const TArray<FString>&, UWorld* World)
	{
		NpcTradeRun(World, [](FSimWorld* V) { UE_LOG(LogNpcTradeCommand, Display, TEXT("%s"), *DescribeFaith(*V)); });
	}

	void NpcTradeCountry(const TArray<FString>& Args, UWorld* World)
	{
		NpcTradeRun(World, [Args](FSimWorld* V) { UE_LOG(LogNpcTradeCommand, Display, TEXT("%s"), Args.Num() > 0 ? *DescribeCountry(*V, FName(*Args[0])) : *DescribeRealm(*V)); });
	}

	void NpcTradeCourt(const TArray<FString>& Args, UWorld* World)
	{
		NpcTradeRun(World, [Args](FSimWorld* V) { UE_LOG(LogNpcTradeCommand, Display, TEXT("%s"), *DescribeCourt(*V, Args.Num() > 0 ? FName(*Args[0]) : V->Country)); });
	}

	void NpcTradeAssembly(const TArray<FString>&, UWorld* World) { NpcTradeRun(World, [](FSimWorld* V) { UE_LOG(LogNpcTradeCommand, Display, TEXT("%s"), *DescribeAssembly(*V)); }); }
	void NpcTradeGroups(const TArray<FString>&, UWorld* World) { NpcTradeRun(World, [](FSimWorld* V) { UE_LOG(LogNpcTradeCommand, Display, TEXT("%s"), *DescribeGroups(*V)); }); }
	void NpcTradeRanks(const TArray<FString>&, UWorld* World) { NpcTradeRun(World, [](FSimWorld* V) { UE_LOG(LogNpcTradeCommand, Display, TEXT("%s\n%s"), *DescribeRanks(*V), *DescribeBondage(*V)); }); }

	void NpcTradeLegend(const TArray<FString>& Args, UWorld* World)
	{
		NpcTradeRun(World, [Args](FSimWorld* V)
		{
			if (Args.Num() == 0) { UE_LOG(LogNpcTradeCommand, Display, TEXT("%s"), *DescribeLegends(*V)); return; }
			UE_LOG(LogNpcTradeCommand, Display, TEXT("%s"), *DescribeLegend(*V, FName(*Args[0])));
			// La vraie force : a l'ecran de l'administrateur, JAMAIS dans le journal, qui est un fichier.
			LoadLegendTruth(*V);
			if (GEngine) { GEngine->AddOnScreenDebugMessage(INDEX_NONE, 15.0f, FColor::Orange, FString::Printf(TEXT("%s : %s"), *Args[0], *AdminLegendForce(*V, FName(*Args[0])))); }
		});
	}

	void NpcTradeDrain(const TArray<FString>& Args, UWorld* World)
	{
		NpcTradeRun(World, [Args](FSimWorld* V)
		{
			const int32 L = Args.Num() > 0 ? FindLegend(*V, FName(*Args[0])) : INDEX_NONE;
			const int32 N = L != INDEX_NONE ? DrainFaithful(*V, L) : 0;
			UE_LOG(LogNpcTradeCommand, Display, TEXT("%s"), N > 0 ? *V->LegendStats.Drain : TEXT("Personne ne le prie ici. Usage : VoxelAI.Drain <cle de Legends.json>"));
		});
	}

	void NpcTradeMasterFall(const TArray<FString>& Args, UWorld* World)
	{
		NpcTradeRun(World, [Args](FSimWorld* V)
		{
			const bool bDone = Args.Num() > 0 && MasterFall(*V, FName(*Args[0]));
			UE_LOG(LogNpcTradeCommand, Display, TEXT("%s"), bDone ? *V->LegendStats.Fall : TEXT("Refuse : cle inconnue, place vide, ou deja tombe. Usage : VoxelAI.Master.Fall <cle de Masters.json>"));
		});
	}

	void NpcTradeFeasts(const TArray<FString>&, UWorld* World) { NpcTradeRun(World, [](FSimWorld* V) { UE_LOG(LogNpcTradeCommand, Display, TEXT("%s"), *DescribeFeasts(*V)); }); }

	void NpcTradeLaw(const TArray<FString>& Args, UWorld* World)
	{
		NpcTradeRun(World, [Args](FSimWorld* V)
		{
			const int32 c = Args.Num() >= 3 ? FindCountryState(*V, FName(*Args[0])) : INDEX_NONE;
			const int32 Subject = Args.Num() >= 3 ? FCString::Atoi(*Args[1]) : -1;
			if (c == INDEX_NONE || Subject < 0 || Subject >= (int32)ELaw::Count)
			{
				UE_LOG(LogNpcTradeCommand, Display, TEXT("Usage : VoxelAI.Decree <pays> <sujet 0 a %d> <valeur> [religion visee]"), (int32)ELaw::Count - 1);
				for (int32 k = 0; k < (int32)ELaw::Count; ++k) { UE_LOG(LogNpcTradeCommand, Display, TEXT("  %d : %s"), k, LawName((ELaw)k)); }
				return;
			}
			const uint32 Id = DecideLaw(*V, c, (ELaw)Subject, FCString::Atoi(*Args[2]), ELawReason::Command, 0, Args.Num() > 3 ? (uint8)FMath::Clamp(FCString::Atoi(*Args[3]), 0, 3) : 0);
			const FSimLaw* L = V->Realm.Laws.FindByPredicate([Id](const FSimLaw& O) { return O.Id == Id; });
			UE_LOG(LogNpcTradeCommand, Display, TEXT("%s"), L ? *LawText(*V, *L) : TEXT("Refusee : elle ne changerait rien, ou la regle l'interdit"));
		});
	}

	void NpcTradeTrips(const TArray<FString>&, UWorld* World)
	{
		NpcTradeRun(World, [](FSimWorld* V)
		{
			UE_LOG(LogNpcTradeCommand, Display, TEXT("%s\n%s"), *DescribeJourneys(*V), *DescribeAdventure(*V));
			for (const FSimJourney& J : V->Journeys)
			{
				const FIntPoint P = JourneyPosition(*V, J, V->Now);
				UE_LOG(LogNpcTradeCommand, Display, TEXT("  %u : ville %d, %s, en (%d ; %d) m, arrive le jour %lld"), J.Npc.Value, J.Town,
					J.State == EJourneyState::Going ? TEXT("aller") : J.State == EJourneyState::Back ? TEXT("retour") : TEXT("rentre, il vend"), P.X, P.Y, (long long)(J.Arrive / SimTime::Day));
			}
		});
	}

	void NpcTradeJobs(const TArray<FString>&, UWorld* World)
	{
		NpcTradeRun(World, [](FSimWorld* V) { UE_LOG(LogNpcTradeCommand, Display, TEXT("%s\n%s"), *DescribeTrades(*V), *DescribeHires(*V)); });
	}

	FAutoConsoleCommandWithWorldAndArgs GNpcMarketCommand(TEXT("VoxelAI.Market"), TEXT("Phase 10B : les prix, les ventes, le troc, les commandes et les tromperies (serveur)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeMarket));
	FAutoConsoleCommandWithWorldAndArgs GNpcHaggleCommand(TEXT("VoxelAI.Haggle"), TEXT("Phase 10B : un marchandage complet, limites comprises. Rien n'est vendu (serveur). Usage : VoxelAI.Haggle <id vendeur> <id acheteur> <bien>."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeHaggle));
	FAutoConsoleCommandWithWorldAndArgs GNpcDebtsCommand(TEXT("VoxelAI.Debts"), TEXT("Phase 10B : les dettes du village, ou d'un habitant (serveur). Usage : VoxelAI.Debts [id]."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeDebts));
	FAutoConsoleCommandWithWorldAndArgs GNpcMoneyCommand(TEXT("VoxelAI.Money"), TEXT("Phase 10B : ou est l'argent du village (serveur)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeMoney));
	FAutoConsoleCommandWithWorldAndArgs GNpcShortageCommand(TEXT("VoxelAI.Shortage"), TEXT("Phase 10C : le seigneur, les taxes, la peur de manquer, le pays, l'ecole (serveur)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeShortage));
	FAutoConsoleCommandWithWorldAndArgs GNpcTownsCommand(TEXT("VoxelAI.Towns"), TEXT("Phase 10D : les autres villes, leurs habitants, leur caisse et leurs prix (serveur)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeTowns));
	FAutoConsoleCommandWithWorldAndArgs GNpcFaithCommand(TEXT("VoxelAI.Faith"), TEXT("Phase 11A : les ecoles, la foi, le clerge, le lieu sacre."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeFaith));
	FAutoConsoleCommandWithWorldAndArgs GNpcCountryCommand(TEXT("VoxelAI.Country"), TEXT("Phase 11B : les pays, leurs lois, leurs voisins (serveur). Usage : VoxelAI.Country [nom]."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeCountry));
	FAutoConsoleCommandWithWorldAndArgs GNpcCourtCommand(TEXT("VoxelAI.Court"), TEXT("Phase 11B : une cour et son souverain (serveur). Usage : VoxelAI.Court [pays]."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeCourt));
	FAutoConsoleCommandWithWorldAndArgs GNpcDecreeCommand(TEXT("VoxelAI.Decree"), TEXT("Phase 11B : decider une loi (serveur). Usage : VoxelAI.Decree <pays> <sujet> <valeur> [religion visee]."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeLaw));
	FAutoConsoleCommandWithWorldAndArgs GNpcAssemblyCommand(TEXT("VoxelAI.Assembly"), TEXT("Phase 11C : le maire, l'assemblee, les votes, ce qui menace le seigneur (serveur)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeAssembly));
	FAutoConsoleCommandWithWorldAndArgs GNpcGroupsCommand(TEXT("VoxelAI.Groups"), TEXT("Phase 11C : les groupes du village (serveur)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeGroups));
	FAutoConsoleCommandWithWorldAndArgs GNpcRanksCommand(TEXT("VoxelAI.Ranks"), TEXT("Phase 11C : les rangs, qui monte, qui tombe, et la servitude (serveur)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeRanks));
	FAutoConsoleCommandWithWorldAndArgs GNpcLegendCommand(TEXT("VoxelAI.Legend"), TEXT("Phase 11D : ce que l'on raconte d'un « dieu » ou d'un grand maitre ; sa force, a l'ecran du serveur seulement. Usage : VoxelAI.Legend [cle]."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeLegend));
	FAutoConsoleCommandWithWorldAndArgs GNpcDrainCommand(TEXT("VoxelAI.Drain"), TEXT("Phase 11D : il prend toute l'energie de ses fideles (serveur). Usage : VoxelAI.Drain <cle>."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeDrain));
	FAutoConsoleCommandWithWorldAndArgs GNpcMasterFallCommand(TEXT("VoxelAI.Master.Fall"), TEXT("Phase 11D : un grand maitre du ki tombe. Decision du serveur. Usage : VoxelAI.Master.Fall <cle>."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeMasterFall));
	FAutoConsoleCommandWithWorldAndArgs GNpcFeastsCommand(TEXT("VoxelAI.Feasts"), TEXT("Phase 11D : les fetes, les concours, les dettes pour paraitre (serveur)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeFeasts));
	FAutoConsoleCommandWithWorldAndArgs GNpcTripsCommand(TEXT("VoxelAI.Trips"), TEXT("Phase 10D : les voyages, les aventuriers, et ou chacun se trouve (serveur)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeTrips));
	FAutoConsoleCommandWithWorldAndArgs GNpcJobsCommand(TEXT("VoxelAI.Jobs"), TEXT("Phase 10 : les metiers, les places, l'embauche et les salaires par mois (serveur)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcTradeJobs));
}

#endif
