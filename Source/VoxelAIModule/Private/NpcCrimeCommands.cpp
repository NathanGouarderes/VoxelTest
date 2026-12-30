// Phase 9 : les commandes de debug du conflit. Le SEUL fichier du jeu qui lit la verite des crimes, et il n'existe pas dans la version livree.
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "NpcLandSubsystem.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Sim/SimWorld.h"
#include "Sim/SimConflict.h"
#include "Sim/SimCrimeTruth.h"

DEFINE_LOG_CATEGORY_STATIC(LogNpcCrime, Log, All);

namespace
{
	// Comme les autres commandes du village : attend qu'il soit pret, et seulement chez le serveur.
	void NpcCrimeRun(UWorld* World, TFunction<void(UNpcLandSubsystem*, FSimWorld*)> Do)
	{
		UNpcLandSubsystem* Land = World && World->GetNetMode() != NM_Client ? UNpcLandSubsystem::Get(World) : nullptr;
		if (!Land) { UE_LOG(LogNpcCrime, Display, TEXT("Commande du serveur seulement.")); return; }
		Land->RunWhenReady([Do](UNpcLandSubsystem& Ready) { if (FSimWorld* Village = Ready.GetVillage()) { Do(&Ready, Village); } });
	}

	FNpcId NpcCrimeId(const FString& Text) { return FNpcId((uint32)FCString::Strtoui64(*Text, nullptr, 10)); }

	void NpcCrimeGrudge(const TArray<FString>& Args, UWorld* World)
	{
		NpcCrimeRun(World, [Args](UNpcLandSubsystem* Land, FSimWorld* V)
		{
		if (Args.Num() == 0) { UE_LOG(LogNpcCrime, Display, TEXT("%s"), *DescribeConflicts(*V)); return; }
		const FNpcId A = NpcCrimeId(Args[0]);
		if (Args.Num() >= 3)
		{
			AddGrievance(*V, A, NpcCrimeId(Args[1]), EGrievanceCause::Command, FMath::Clamp(FCString::Atoi(*Args[2]), 1, 1000));
			Land->NoteVillageChanged();
		}
		UE_LOG(LogNpcCrime, Display, TEXT("%s"), *FormatConflictSheet(*V, A));
		});
	}

	void NpcCrimeList(const TArray<FString>&, UWorld* World)
	{
		NpcCrimeRun(World, [](UNpcLandSubsystem*, FSimWorld* V) { UE_LOG(LogNpcCrime, Display, TEXT("%s\n%s\n%s\n%s"), *DescribePlots(*V), *DescribeTheft(*V), *DescribeFires(*V), *DescribeInjuries(*V)); });
	}

	void NpcCrimeTruthShow(const TArray<FString>&, UWorld* World)
	{
		NpcCrimeRun(World, [](UNpcLandSubsystem*, FSimWorld* V) { UE_LOG(LogNpcCrime, Display, TEXT("%s"), *FCrimeTruth::Describe(*V, 40)); });
	}

	void NpcCrimeForce(const TArray<FString>& Args, UWorld* World)
	{
		NpcCrimeRun(World, [Args](UNpcLandSubsystem* Land, FSimWorld* V)
		{
		if (Args.Num() < 3) { UE_LOG(LogNpcCrime, Display, TEXT("Usage : VoxelAI.Crime <id auteur> <id cible> <brawl|sabotage|plot>")); return; }
		const FNpcId A = NpcCrimeId(Args[0]), B = NpcCrimeId(Args[1]);
		const FNpcRecord* R = V->FindNpc(A);
		bool bDone = false;
		if (R && Args[2] == TEXT("brawl")) { bDone = ExecuteBrawl(*V, A, B, R->State.CurrentLocation) != EFightEnd::None; }
		else if (R && Args[2] == TEXT("plot")) { bDone = StartPlot(*V, A, B, (uint8)EGrievanceCause::Command); }
		else if (R && Args[2] == TEXT("sabotage") && IsAllowedTarget(*V, A, B, EViolenceKind::Threat)) { ExecuteSabotage(*V, A, B); bDone = true; }
		UE_LOG(LogNpcCrime, Display, TEXT("%s"), bDone ? TEXT("Fait.") : TEXT("Refuse : inconnu, ou un acte interdit (enfant, conjoint)."));
		Land->NoteVillageChanged();
		});
	}

	void NpcCrimeCase(const TArray<FString>& Args, UWorld* World)
	{
		NpcCrimeRun(World, [Args](UNpcLandSubsystem*, FSimWorld* V)
		{
		if (Args.Num() > 0) { UE_LOG(LogNpcCrime, Display, TEXT("%s"), *FormatCase(*V, (uint32)FCString::Strtoui64(*Args[0], nullptr, 10))); return; }
		UE_LOG(LogNpcCrime, Display, TEXT("%s"), *DescribeJustice(*V));
		for (int32 k = FMath::Max(0, V->Cases.Num() - 5); k < V->Cases.Num(); ++k) { UE_LOG(LogNpcCrime, Display, TEXT("%s"), *FormatCase(*V, V->Cases[k].Id)); }
		});
	}

	FAutoConsoleCommandWithWorldAndArgs GNpcCaseCommand(TEXT("VoxelAI.Case"), TEXT("Phase 9B : une affaire du prevot, qui a dit quoi, et pourquoi c'est prouve ou non (serveur). Usage : VoxelAI.Case [numero]."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcCrimeCase));
	FAutoConsoleCommandWithWorldAndArgs GNpcGrudgeCommand(TEXT("VoxelAI.Grudge"), TEXT("Phase 9 : griefs d'un habitant (serveur). Usage : VoxelAI.Grudge [id] ou VoxelAI.Grudge <id> <cible> <force 1..1000>."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcCrimeGrudge));
	FAutoConsoleCommandWithWorldAndArgs GNpcCrimesCommand(TEXT("VoxelAI.Crimes"), TEXT("Phase 9 : les comptes des vols, feux, combats et meurtres (serveur)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcCrimeList));
	FAutoConsoleCommandWithWorldAndArgs GNpcTruthCommand(TEXT("VoxelAI.Truth"), TEXT("Phase 9 : LA VERITE des derniers crimes. Aucun habitant ne la connait (serveur)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcCrimeTruthShow));
	FAutoConsoleCommandWithWorldAndArgs GNpcCrimeCommand(TEXT("VoxelAI.Crime"), TEXT("Phase 9 : fait commettre un acte (serveur). Usage : VoxelAI.Crime <id auteur> <id cible> <brawl|sabotage|plot>."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcCrimeForce));
}

#endif
