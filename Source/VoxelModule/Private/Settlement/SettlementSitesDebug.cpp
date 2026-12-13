#include "ChunckManager.h"
#include "Settlement/FSettlementPlan.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Containers/Ticker.h"
#include "UnrealClient.h"   // FScreenshotRequest

// =====================================================================
//  Outils de debug des villes : OU sont-elles, et se posent-elles sur le terrain ?
//
//  Settlement.Sites                 : liste des sites (type, centre, rayon, sol du plan, sol du terrain, distance
//                                     au joueur, nombre de batiments). Un ecart entre le sol du plan et le sol du
//                                     terrain = une ville qui flotte ou qui s'enterre.
//  Settlement.Goto <site|-1> [capture] [delai_s=25] [regard|hauteur_m]
//                                   : place le joueur en vol au bord du site, regard vers son centre (-1 : reste sur
//                                     place ; "regard" : ne bouge pas, tourne seulement la tete vers le site ; un nombre :
//                                     vue rapprochee a cette hauteur au-dessus du sol du site) ; avec "capture", prend
//                                     une image apres le delai (chargement des chunks).
//                                     Attend tout seul que le joueur existe et que les villes soient publiees : on peut
//                                     le lancer depuis -ExecCmds.
// =====================================================================

namespace SettlementSitesDebug
{
	AChunckManager* FindManager(UWorld* World)
	{
		for (TActorIterator<AChunckManager> It(World); It; ++It)
		{
			return *It;
		}
		return nullptr;
	}

	const TCHAR* TypeName(ESettlementType T)
	{
		switch (T)
		{
		case ESettlementType::Hamlet:  return TEXT("hameau");
		case ESettlementType::Village: return TEXT("village");
		case ESettlementType::Town:    return TEXT("ville");
		case ESettlementType::City:    return TEXT("cite");
		default:                       return TEXT("chateau");
		}
	}

	void ListSites(const TArray<FString>& Args, UWorld* World)
	{
		AChunckManager* M = World ? FindManager(World) : nullptr;
		if (!M || !M->SettlementPlan.IsValid())
		{
			UE_LOG(LogTemp, Warning, TEXT("SETTLEMENT SITES | pas de plan publie (villes desactivees, ou rivieres encore en calcul)"));
			return;
		}
		const FSettlementPlan& Plan = *M->SettlementPlan;
		const double VoxCm = (double)M->VoxelSize;
		FVector Player = FVector::ZeroVector;
		if (APlayerController* PC = World->GetFirstPlayerController())
		{
			Player = PC->GetPawn() ? PC->GetPawn()->GetActorLocation() : PC->GetFocalLocation();
		}
		// Batiments par site.
		TMap<int32, int32> CountBySite;
		for (const FBuildingDesc& B : Plan.Buildings)
		{
			++CountBySite.FindOrAdd(B.SettlementId);
		}
		UE_LOG(LogTemp, Display, TEXT("SETTLEMENT SITES | %d sites, %d batiments | joueur en (%.0f, %.0f, %.0f) m"),
			Plan.Sites.Num(), Plan.Buildings.Num(), Player.X / 100.0, Player.Y / 100.0, Player.Z / 100.0);
		for (const FSettlementSite& S : Plan.Sites)
		{
			// Sol du terrain au centre : la meme fonction que les chunks (carte du monde + amplification).
			const float TerrainVox = M->TerrainGenerator.ComputeHeight((float)S.CenterVox.X, (float)S.CenterVox.Y);
			const double CX = S.CenterVox.X * VoxCm;
			const double CY = S.CenterVox.Y * VoxCm;
			const double DistM = FVector2D::Distance(FVector2D(CX, CY), FVector2D(Player.X, Player.Y)) / 100.0;
			UE_LOG(LogTemp, Display, TEXT("SETTLEMENT SITES | #%-3d %-8s centre (%.0f, %.0f) m, rayon %.0f m, sol du plan %.1f m, sol du terrain %.1f m (ecart %+.1f m), a %.1f km, %d batiments"),
				S.Id, TypeName(S.Type), CX / 100.0, CY / 100.0, S.RadiusVox * VoxCm / 100.0, S.GroundZ * VoxCm / 100.0,
				TerrainVox * VoxCm / 100.0, (S.GroundZ - TerrainVox) * VoxCm / 100.0, DistM / 1000.0, CountBySite.FindRef(S.Id));
		}
	}

	/** Place le joueur au-dessus du site et regarde vers son centre. Faux si rien n'est encore pret. */
	bool PlaceAbove(UWorld* World, int32 SiteId, bool bLookOnly, double CloseHeightM)
	{
		AChunckManager* M = FindManager(World);
		APlayerController* PC = World->GetFirstPlayerController();
		ACharacter* Char = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
		if (!M || !M->SettlementPlan.IsValid() || !Char)
		{
			return false;
		}
		if (SiteId < 0)
		{
			return true;   // site -1 : on reste sur place (capture du point d'apparition)
		}
		const FSettlementPlan& Plan = *M->SettlementPlan;
		const FSettlementSite* Found = Plan.Sites.FindByPredicate([SiteId](const FSettlementSite& X) { return X.Id == SiteId; });
		if (!Found)
		{
			UE_LOG(LogTemp, Warning, TEXT("SETTLEMENT GOTO | site %d inconnu (%d sites)"), SiteId, Plan.Sites.Num());
			return true;   // rien a attendre
		}
		const FSettlementSite& S = *Found;
		const double VoxCm = (double)M->VoxelSize;
		const FVector Center(S.CenterVox.X * VoxCm, S.CenterVox.Y * VoxCm, S.GroundZ * VoxCm);
		// Au bord du site, cote sud-ouest, a 0,15 rayon de haut (au moins 30 m) : vue rasante sur les toits.
		const double R = FMath::Max(S.RadiusVox * VoxCm, 4000.0);
		if (bLookOnly)
		{
			// Mode « regard » : le joueur ne bouge pas, il tourne la tete vers le centre du site.
			const FVector From = Char->GetActorLocation();
			PC->SetControlRotation((Center - From).Rotation());
			return true;
		}
		// Altitude donnee : vue rapprochee, a un quart de rayon du centre. Sinon : au bord du site.
		const FVector Eye = CloseHeightM > 0.0
			? Center + FVector(-0.25 * R, -0.25 * R, CloseHeightM * 100.0)
			: Center + FVector(-0.8 * R, -0.8 * R, FMath::Max(0.15 * R, 3000.0));
		// En vol : le personnage reste en l'air sans tomber (debug seulement).
		if (UCharacterMovementComponent* Move = Char->GetCharacterMovement())
		{
			Move->SetMovementMode(MOVE_Flying);
			Move->Velocity = FVector::ZeroVector;
		}
		Char->SetActorLocation(Eye, false, nullptr, ETeleportType::TeleportPhysics);
		PC->SetControlRotation((Center - Eye).Rotation());
		UE_LOG(LogTemp, Display, TEXT("SETTLEMENT GOTO | site #%d (%s) : joueur place en (%.0f, %.0f, %.0f) m, regard vers le centre (%.0f, %.0f, %.0f) m"),
			S.Id, TypeName(S.Type), Eye.X / 100.0, Eye.Y / 100.0, Eye.Z / 100.0, Center.X / 100.0, Center.Y / 100.0, Center.Z / 100.0);
		return true;
	}

	void Goto(const TArray<FString>& Args, UWorld* World)
	{
		if (!World || Args.Num() < 1)
		{
			UE_LOG(LogTemp, Warning, TEXT("SETTLEMENT GOTO | usage : Settlement.Goto <site|-1> [capture] [delai_s=25] [regard|hauteur_m]"));
			return;
		}
		const int32 SiteId = FCString::Atoi(*Args[0]);
		const bool bCapture = Args.Num() > 1 && Args[1].Equals(TEXT("capture"), ESearchCase::IgnoreCase);
		const double DelayS = Args.Num() > 2 ? FMath::Clamp(FCString::Atod(*Args[2]), 1.0, 600.0) : 25.0;
		const bool bLookOnly = Args.Num() > 3 && Args[3].Equals(TEXT("regard"), ESearchCase::IgnoreCase);
		const double CloseHeightM = (Args.Num() > 3 && !bLookOnly) ? FMath::Max(FCString::Atod(*Args[3]), 0.0) : 0.0;
		TWeakObjectPtr<UWorld> WeakWorld(World);
		// Ticker : reessaie chaque seconde jusqu'a ce que le joueur et les villes existent, puis attend la capture.
		struct FState
		{
			bool bPlaced = false;
			double PlacedAt = 0.0;
			double StartedAt = FPlatformTime::Seconds();
			int32 Tries = 0;
		};
		TSharedRef<FState> State = MakeShared<FState>();
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakWorld, SiteId, bCapture, DelayS, bLookOnly, CloseHeightM, State](float) -> bool
			{
				UWorld* W = WeakWorld.Get();
				if (!W)
				{
					return false;
				}
				const double Now = FPlatformTime::Seconds();
				if (!State->bPlaced)
				{
					if (++State->Tries > 180)
					{
						UE_LOG(LogTemp, Warning, TEXT("SETTLEMENT GOTO | abandon : ni joueur ni plan des villes apres 3 minutes"));
						return false;
					}
					// 15 s d'attente avant de deplacer le joueur : une teleportation pendant la toute premiere
					// construction de la clipmap la laissait vide (vu en test hors ecran).
					if (Now - State->StartedAt < 15.0 || !PlaceAbove(W, SiteId, bLookOnly, CloseHeightM))
					{
						return true;   // pas encore : on reessaie dans une seconde
					}
					State->bPlaced = true;
					State->PlacedAt = Now;
					ListSites(TArray<FString>(), W);   // positions de tous les sites, dans le meme log
					return bCapture;
				}
				// Le personnage est en vol mais la physique peut encore le deplacer : on le replace jusqu'a la capture.
				PlaceAbove(W, SiteId, bLookOnly, CloseHeightM);
				if (Now - State->PlacedAt >= DelayS)
				{
					const FString Name = SiteId < 0 ? FString(TEXT("Site_apparition")) : FString::Printf(TEXT("Site_%d"), SiteId);
					FScreenshotRequest::RequestScreenshot(Name, false, false);
					// Position du joueur contre le sol du generateur : un joueur passe a travers le terrain se voit ici.
					if (AChunckManager* M = FindManager(W))
					{
						const APlayerController* PC = W->GetFirstPlayerController();
						const APawn* P = PC ? PC->GetPawn() : nullptr;
						if (P)
						{
							const FVector L = P->GetActorLocation();
							const float GroundCm = M->TerrainGenerator.ComputeHeight((float)(L.X / M->VoxelSize), (float)(L.Y / M->VoxelSize)) * M->VoxelSize;
							UE_LOG(LogTemp, Display, TEXT("SETTLEMENT GOTO | joueur en (%.0f, %.0f, %.1f) m, sol du generateur %.1f m, lacet %.0f deg"),
								L.X / 100.0, L.Y / 100.0, L.Z / 100.0, GroundCm / 100.0, PC->GetControlRotation().Yaw);
						}
					}
					UE_LOG(LogTemp, Display, TEXT("SETTLEMENT GOTO | capture %s demandee"), *Name);
					return false;
				}
				return true;
			}), 1.0f);
	}
}

static FAutoConsoleCommandWithWorldAndArgs GSettlementSitesCmd(
	TEXT("Settlement.Sites"),
	TEXT("Settlement.Sites : liste des sites (centre, rayon, sol du plan contre sol du terrain, distance au joueur, batiments)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SettlementSitesDebug::ListSites));

static FAutoConsoleCommandWithWorldAndArgs GSettlementGotoCmd(
	TEXT("Settlement.Goto"),
	TEXT("Settlement.Goto <site|-1> [capture] [delai_s=25] [regard|hauteur_m] : place le joueur en vol au bord du site (-1 : reste sur place ; regard : tourne seulement la tete vers le site ; hauteur_m : vue rapprochee a cette hauteur) ; avec \"capture\", prend une image apres le delai."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SettlementSitesDebug::Goto));
