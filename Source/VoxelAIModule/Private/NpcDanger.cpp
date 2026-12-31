// Phase 12A : les commandes du danger. Aucune n'existe dans la version livree.
#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "NpcLandSubsystem.h"
#include "ChunckManager.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Sim/SimWorld.h"

DEFINE_LOG_CATEGORY_STATIC(LogNpcDanger, Log, All);

namespace
{
	void NpcDangerRun(UWorld* World, TFunction<void(UNpcLandSubsystem&, FSimWorld&)> Do)
	{
		UNpcLandSubsystem* Land = World && World->GetNetMode() != NM_Client ? UNpcLandSubsystem::Get(World) : nullptr;
		if (!Land) { UE_LOG(LogNpcDanger, Display, TEXT("Commande du serveur seulement.")); return; }
		Land->RunWhenReady([Do](UNpcLandSubsystem& Ready) { if (FSimWorld* Village = Ready.GetVillage()) { Do(Ready, *Village); } });
	}

	// Un champ : un lieu de travail avec une parcelle. Tout le reste a des murs.
	bool NpcDangerIsField(const FSimWorld& V, const FSimLocation& L) { return L.Kind == ELocationKind::Workplace && FindParcel(V, L.Id); }

	void NpcDangerAttack(const TArray<FString>& Args, UWorld* World)
	{
		NpcDangerRun(World, [Args](UNpcLandSubsystem& Land, FSimWorld& V)
		{
			if (Args.Num() == 3 && Args[0] == TEXT("foule"))         // en plein air, la ou ils sont le plus nombreux
			{
				TArray<FIntPoint> Outside;
				for (const FNpcRecord& R : V.Population)
				{
					if (!IsSimulatedNpc(R) || V.Now < R.State.Activity.Arrive) { continue; }
					const FIntPoint P = NpcPositionMeters(V, R, V.Now);
					const ENpcActivity Now = R.State.Activity.Type;
					const bool bTogether = Now == ENpcActivity::Ceremony || Now == ENpcActivity::Assembly || Now == ENpcActivity::Feast;
					if (bTogether || !V.Locations.ContainsByPredicate([&V, P](const FSimLocation& L) { return !NpcDangerIsField(V, L) && (FIntPoint(L.PositionMeters.X, L.PositionMeters.Y) - P).SizeSquared() < 15 * 15; })) { Outside.Add(P); }
				}
				int32 Best = 0;
				FIntPoint Spot = FIntPoint::ZeroValue;
				for (const FIntPoint& P : Outside)
				{
					int32 N = 0;
					for (const FIntPoint& Q : Outside) { N += (P - Q).SizeSquared() <= 6 * 6 ? 1 : 0; }
					if (N > Best) { Best = N; Spot = P; }
				}
				const FSimLandCell* C = Best > 0 && V.Land.IsValid() ? V.Land->Find(SimLand::CellOfMeters(Spot.X, Spot.Y)) : nullptr;
				UE_LOG(LogNpcDanger, Display, TEXT("%d personnes dehors ; %d autour de (%d m, %d m)"), Outside.Num(), Best, Spot.X, Spot.Y);
				if (C) { Land.Attack(FVector(Spot.X, Spot.Y, C->AltitudeM) * 100.0, FCString::Atof(*Args[1]), FCString::Atoi(*Args[2]), FNpcId()); }
				return;
			}
			if (Args.Num() < 5) { UE_LOG(LogNpcDanger, Display, TEXT("Usage : VoxelAI.Attack x y z rayon energie [auteur]. En metres ; z = sol : la hauteur du terrain.")); return; }
			const FVector2D At(FCString::Atod(*Args[0]), FCString::Atod(*Args[1]));
			double Z = FCString::Atod(*Args[2]);
			if (Args[2].Equals(TEXT("sol"), ESearchCase::IgnoreCase) && V.Land.IsValid())
			{
				const FSimLandCell* C = V.Land->Find(SimLand::CellOfMeters((int32)At.X, (int32)At.Y));
				Z = C ? C->AltitudeM : 0.0;
			}
			const FNpcId Author = Args.Num() > 5 ? FNpcId((uint32)FCString::Strtoui64(*Args[5], nullptr, 10)) : FNpcId();
			Land.Attack(FVector(At.X, At.Y, Z) * 100.0, FCString::Atof(*Args[3]), FCString::Atoi(*Args[4]), Author);
		});
	}

	void NpcDangerCraters(const TArray<FString>&, UWorld* World)
	{
		NpcDangerRun(World, [](UNpcLandSubsystem&, FSimWorld& V)
		{
			UE_LOG(LogNpcDanger, Display, TEXT("%s"), *DescribeDisasters(V));
			for (int32 k = FMath::Max(0, V.Craters.Num() - 20); k < V.Craters.Num(); ++k)
			{
				const FSimCrater& C = V.Craters[k];
				UE_LOG(LogNpcDanger, Display, TEXT("  trou %u : (%lld m, %lld m, %d m), rayon %.1f m, jour %d"), C.Id, C.X / 100, C.Y / 100, C.Z / 100, C.RadiusCm / 100.0, C.Minute / (24 * 60));
			}
		});
	}

	void NpcDangerBuried(const TArray<FString>&, UWorld* World)
	{
		NpcDangerRun(World, [](UNpcLandSubsystem&, FSimWorld& V)
		{
			UE_LOG(LogNpcDanger, Display, TEXT("%d personnes sous les gravats"), V.BuriedPeople.Num());
			for (const FSimBuried& B : V.BuriedPeople)
			{
				const FSimLocation* L = FindLocation(V, B.Building);
				int32 Digging = 0;
				for (const FNpcRecord& R : V.Population) { Digging += R.State.bAlive && R.State.Activity.Type == ENpcActivity::Rescue && R.State.Activity.Location == B.Building ? 1 : 0; }
				UE_LOG(LogNpcDanger, Display, TEXT("  %u, lieu %u (%d m, %d m), %d cm de fond, depuis %d h : %d litres retires sur %d, %d personnes creusent"), B.Npc.Value, B.Building.Value,
					L ? L->PositionMeters.X : 0, L ? L->PositionMeters.Y : 0, (int32)B.DepthCm, (int32)(V.Now / 60 - B.SinceMinute) / 60, B.DugLitres, B.NeedLitres, Digging);
			}
		});
	}

	FAutoConsoleCommandWithWorldAndArgs GNpcDangerAttack(TEXT("VoxelAI.Attack"),
		TEXT("Phase 12A : une attaque, avec un vrai trou (serveur). Usage : VoxelAI.Attack x y z|sol rayon energie [auteur], ou VoxelAI.Attack foule rayon energie. En metres."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcDangerAttack));
	FAutoConsoleCommandWithWorldAndArgs GNpcDangerCrater(TEXT("VoxelAI.Crater"),
		TEXT("Phase 12A : les trous, les batiments abimes, ce que les gens ont fait (serveur)."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcDangerCraters));
	FAutoConsoleCommandWithWorldAndArgs GNpcDangerBuried(TEXT("VoxelAI.Buried"),
		TEXT("Phase 12A : qui est sous les gravats, et qui creuse (serveur)."), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&NpcDangerBuried));
}

#endif
