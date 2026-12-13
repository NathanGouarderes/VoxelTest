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
#include "DrawDebugHelpers.h"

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
//  Settlement.Route <site> [delai_s=0]
//                                   : itineraire par les rues (FindStreetRoute, celui des PNJ) de la position du joueur
//                                     jusqu'a la place du site, trace en jaune pour 5 minutes. Joueur hors du site : depart
//                                     au sud-ouest, a 60 % du rayon. Journal : points, longueur, detour, cout. Attend
//                                     lui aussi le plan, puis le delai (pour passer apres un Settlement.Goto).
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

	// Forme du site (option D, phase 4), en clair.
	const TCHAR* FormLabel(ETownForm F)
	{
		switch (F)
		{
		case ETownForm::Bastide:       return TEXT("bastide");
		case ETownForm::Circulade:     return TEXT("circulade");
		case ETownForm::StreetVillage: return TEXT("village-rue");
		case ETownForm::Castelnau:     return TEXT("castelnau");
		case ETownForm::Port:          return TEXT("port");
		case ETownForm::CastleOnly:    return TEXT("chateau seul");
		default:                       return TEXT("organique");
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
			UE_LOG(LogTemp, Display, TEXT("SETTLEMENT SITES | #%-3d %-8s %-12s centre (%.0f, %.0f) m, rayon %.0f m, sol du plan %.1f m, sol du terrain %.1f m (ecart %+.1f m), a %.1f km, %d batiments"),
				S.Id, TypeName(S.Type), FormLabel(S.Form), CX / 100.0, CY / 100.0, S.RadiusVox * VoxCm / 100.0, S.GroundZ * VoxCm / 100.0,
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
		FVector Eye = CloseHeightM > 0.0
			? Center + FVector(-0.25 * R, -0.25 * R, CloseHeightM * 100.0)
			: Center + FVector(-0.8 * R, -0.8 * R, FMath::Max(0.15 * R, 3000.0));
		FVector LookAt = Center;
		bool bOnStreet = false;
		if (CloseHeightM > 0.0 && CloseHeightM < 40.0)
		{
			// Vue de rue (phase D3) : le plan connait ses rues. On se pose au centre de la cellule de rue la plus proche
			// (80 m au plus) et on regarde dans l'axe ou la rue continue le plus loin (15 cellules, 60 m).
			FIntVector StreetVox;
			if (Plan.FindNearestStreet(FIntPoint(FMath::RoundToInt(Eye.X / VoxCm), FMath::RoundToInt(Eye.Y / VoxCm)),
				FMath::RoundToInt(8000.0 / VoxCm), StreetVox))
			{
				// Pas d'une cellule de rue : celui de la grille du plan (LotCellM, 4 m par defaut).
				int32 CellVox = FMath::Max(FMath::RoundToInt(400.0 / VoxCm), 1);
				for (const auto& G : Plan.StreetGrids)
				{
					if (G.IsValid()) { CellVox = G->CellVox; break; }
				}
				const int32 DXs[4] = { 1, -1, 0, 0 }, DYs[4] = { 0, 0, 1, -1 };
				int32 BestDir = 0, BestRun = -1;
				for (int32 d = 0; d < 4; ++d)
				{
					int32 Run = 0;
					while (Run < 15 && Plan.StreetCellAt(StreetVox.X + DXs[d] * (Run + 1) * CellVox, StreetVox.Y + DYs[d] * (Run + 1) * CellVox) != 0)
					{
						++Run;
					}
					if (Run > BestRun) { BestRun = Run; BestDir = d; }
				}
				const double GroundCm = M->TerrainGenerator.ComputeHeight((float)StreetVox.X, (float)StreetVox.Y) * VoxCm;
				Eye = FVector(StreetVox.X * VoxCm, StreetVox.Y * VoxCm, GroundCm + CloseHeightM * 100.0);
				LookAt = Eye + FVector(DXs[BestDir] * 5000.0, DYs[BestDir] * 5000.0, -CloseHeightM * 50.0);
				bOnStreet = true;
			}
		}
		if (CloseHeightM > 0.0 && CloseHeightM < 40.0 && !bOnStreet)
		{
			// Repli (site sans rues : chateau seul) : recherche geometrique d'un point degage entre des batiments.
			// Vue de rue : le point fixe tombe souvent dans une maison. On cherche en spirale (pas de 2 m, 80 m au plus)
			// le premier point sans batiment a 2,5 m, mais avec un batiment a 10 m (une rue, pas un champ), puis on
			// regarde dans l'axe (X ou Y) le plus degage : le long de la rue. Altitude = sol du generateur + hauteur.
			const int32 Step = FMath::Max(FMath::RoundToInt(200.0 / VoxCm), 1);
			const int32 Clear = FMath::Max(FMath::RoundToInt(250.0 / VoxCm), 1);
			const int32 Near = FMath::Max(FMath::RoundToInt(1000.0 / VoxCm), 1);
			const int32 ZUp = FMath::RoundToInt(3000.0 / VoxCm);
			auto GroundVox = [M](int32 X, int32 Y) { return FMath::RoundToInt(M->TerrainGenerator.ComputeHeight((float)X, (float)Y)); };
			auto Busy = [&Plan](int32 X, int32 Y, int32 Z, int32 Half, int32 Up)
			{
				return Plan.IntersectsBox(FIntVector(X - Half, Y - Half, Z - 20), FIntVector(X + Half, Y + Half, Z + Up));
			};
			const int32 X0 = FMath::RoundToInt(Eye.X / VoxCm), Y0 = FMath::RoundToInt(Eye.Y / VoxCm);
			bool bFound = false;
			int32 FX = X0, FY = Y0;
			for (int32 Ring = 0; Ring <= 40 && !bFound; ++Ring)
			{
				for (int32 Dy = -Ring; Dy <= Ring && !bFound; ++Dy)
				{
					for (int32 Dx = -Ring; Dx <= Ring && !bFound; ++Dx)
					{
						if (FMath::Max(FMath::Abs(Dx), FMath::Abs(Dy)) != Ring) continue;   // le pourtour seulement
						const int32 X = X0 + Dx * Step, Y = Y0 + Dy * Step;
						const int32 Z = GroundVox(X, Y);
						if (!Busy(X, Y, Z, Clear, ZUp) && Busy(X, Y, Z, Near, ZUp)) { bFound = true; FX = X; FY = Y; }
					}
				}
			}
			if (bFound)
			{
				// Axe le plus degage : nombre de pas libres de chaque cote, sur 60 m.
				int32 BestDir = 0, BestRun = -1;
				const int32 DXs[4] = { 1, -1, 0, 0 }, DYs[4] = { 0, 0, 1, -1 };
				for (int32 d = 0; d < 4; ++d)
				{
					int32 Run = 0;
					for (int32 k = 1; k <= 30; ++k)
					{
						const int32 X = FX + DXs[d] * k * Step, Y = FY + DYs[d] * k * Step;
						if (Busy(X, Y, GroundVox(X, Y), Clear / 2, ZUp)) break;
						++Run;
					}
					if (Run > BestRun) { BestRun = Run; BestDir = d; }
				}
				const double GroundCm = GroundVox(FX, FY) * VoxCm;
				Eye = FVector(FX * VoxCm, FY * VoxCm, GroundCm + CloseHeightM * 100.0);
				LookAt = Eye + FVector(DXs[BestDir] * 5000.0, DYs[BestDir] * 5000.0, -CloseHeightM * 50.0);
			}
		}
		// En vol : le personnage reste en l'air sans tomber (debug seulement).
		if (UCharacterMovementComponent* Move = Char->GetCharacterMovement())
		{
			Move->SetMovementMode(MOVE_Flying);
			Move->Velocity = FVector::ZeroVector;
		}
		Char->SetActorLocation(Eye, false, nullptr, ETeleportType::TeleportPhysics);
		PC->SetControlRotation((LookAt - Eye).Rotation());
		UE_LOG(LogTemp, Display, TEXT("SETTLEMENT GOTO | site #%d (%s) : joueur place en (%.0f, %.0f, %.0f) m, regard vers (%.0f, %.0f, %.0f) m"),
			S.Id, TypeName(S.Type), Eye.X / 100.0, Eye.Y / 100.0, Eye.Z / 100.0, LookAt.X / 100.0, LookAt.Y / 100.0, LookAt.Z / 100.0);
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

namespace SettlementSitesDebug
{
	/** Trace l'itineraire par les rues. Faux tant que le plan ou le joueur manquent. */
	bool DrawRoute(UWorld* World, int32 SiteId)
	{
		AChunckManager* M = FindManager(World);
		APlayerController* PC = World->GetFirstPlayerController();
		const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
		if (!M || !M->SettlementPlan.IsValid() || !Pawn)
		{
			return false;
		}
		const FSettlementPlan& Plan = *M->SettlementPlan;
		const FSettlementSite* S = Plan.Sites.FindByPredicate([SiteId](const FSettlementSite& X) { return X.Id == SiteId; });
		if (!S)
		{
			UE_LOG(LogTemp, Warning, TEXT("SETTLEMENT ROUTE | site %d inconnu"), SiteId);
			return true;
		}
		const double VoxCm = (double)M->VoxelSize;
		const FVector L = Pawn->GetActorLocation();
		FIntPoint From(FMath::RoundToInt(L.X / VoxCm), FMath::RoundToInt(L.Y / VoxCm));
		FIntVector Probe;
		if (!Plan.FindNearestStreet(From, FMath::RoundToInt(3200.0 / VoxCm), Probe) || FVector2D::Distance(FVector2D(From), FVector2D(S->CenterVox)) > S->RadiusVox)
		{
			// Joueur hors du site : depart fixe, au sud-ouest a 60 % du rayon (reproductible d'un lancement a l'autre).
			const int32 Off = FMath::RoundToInt(S->RadiusVox * 0.6 / UE_SQRT_2);
			From = S->CenterVox - FIntPoint(Off, Off);
		}
		// Ce point tombe souvent dans un champ ou un jardin, plus loin que les 32 m qu'accepte FindStreetRoute :
		// on part de la rue la plus proche, 400 m au plus.
		if (Plan.FindNearestStreet(From, FMath::RoundToInt(40000.0 / VoxCm), Probe))
		{
			From = FIntPoint(Probe.X, Probe.Y);
		}

		TArray<FIntVector> Points;
		int32 Expanded = 0;
		const double T0 = FPlatformTime::Seconds();
		const bool bOk = Plan.FindStreetRoute(From, S->CenterVox, Points, &Expanded);
		const double Ms = (FPlatformTime::Seconds() - T0) * 1000.0;
		if (!bOk)
		{
			UE_LOG(LogTemp, Warning, TEXT("SETTLEMENT ROUTE | site #%d : aucun itineraire depuis (%.0f, %.0f) m (%d cellules visitees, %.2f ms)"),
				SiteId, From.X * VoxCm / 100.0, From.Y * VoxCm / 100.0, Expanded, Ms);
			return true;
		}
		// Trace a 1 m au-dessus du sol du generateur (le sol de la cellule est celui de son centre seulement).
		auto ToWorld = [&](const FIntVector& P)
		{
			const double G = M->TerrainGenerator.ComputeHeight((float)P.X, (float)P.Y);
			return FVector(P.X * VoxCm, P.Y * VoxCm, G * VoxCm + 100.0);
		};
		double LengthM = 0.0;
		for (int32 k = 0; k + 1 < Points.Num(); ++k)
		{
			const FVector A = ToWorld(Points[k]), B = ToWorld(Points[k + 1]);
			LengthM += FVector::Dist(A, B) / 100.0;
			DrawDebugLine(World, A, B, FColor::Yellow, /*bPersistent*/ false, /*LifeTime*/ 300.f, /*Depth*/ 0, /*Thickness*/ 40.f);
		}
		DrawDebugSphere(World, ToWorld(Points[0]), 150.f, 12, FColor::Green, false, 300.f, 0, 20.f);
		DrawDebugSphere(World, ToWorld(Points.Last()), 150.f, 12, FColor::Red, false, 300.f, 0, 20.f);
		const double DirectM = FVector2D::Distance(FVector2D(Points[0].X, Points[0].Y), FVector2D(Points.Last().X, Points.Last().Y)) * VoxCm / 100.0;
		UE_LOG(LogTemp, Display, TEXT("SETTLEMENT ROUTE | site #%d : %d points, %.0f m par les rues pour %.0f m a vol d'oiseau (detour x%.2f), %d cellules visitees, %.2f ms"),
			SiteId, Points.Num(), LengthM, DirectM, DirectM > 1.0 ? LengthM / DirectM : 1.0, Expanded, Ms);
		return true;
	}

	void Route(const TArray<FString>& Args, UWorld* World)
	{
		if (!World || Args.Num() < 1)
		{
			UE_LOG(LogTemp, Warning, TEXT("SETTLEMENT ROUTE | usage : Settlement.Route <site> [delai_s=0]"));
			return;
		}
		const int32 SiteId = FCString::Atoi(*Args[0]);
		const double DelayS = Args.Num() > 1 ? FMath::Clamp(FCString::Atod(*Args[1]), 0.0, 600.0) : 0.0;
		const double StartedAt = FPlatformTime::Seconds();
		TWeakObjectPtr<UWorld> WeakWorld(World);
		// Meme principe que Goto : on reessaie chaque seconde (3 minutes au plus) jusqu'a ce que tout soit pret.
		TSharedRef<int32> Tries = MakeShared<int32>(0);
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakWorld, SiteId, DelayS, StartedAt, Tries](float) -> bool
			{
				UWorld* W = WeakWorld.Get();
				if (!W || ++(*Tries) > 180 + (int32)DelayS)
				{
					return false;
				}
				if (FPlatformTime::Seconds() - StartedAt < DelayS)
				{
					return true;
				}
				return !DrawRoute(W, SiteId);   // vrai = fait : on arrete le ticker
			}), 1.0f);
	}
}

static FAutoConsoleCommandWithWorldAndArgs GSettlementRouteCmd(
	TEXT("Settlement.Route"),
	TEXT("Settlement.Route <site> [delai_s=0] : itineraire par les rues (celui des PNJ) du joueur jusqu'a la place du site, trace en jaune 5 minutes ; longueur, detour et cout dans le journal."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SettlementSitesDebug::Route));

static FAutoConsoleCommandWithWorldAndArgs GSettlementSitesCmd(
	TEXT("Settlement.Sites"),
	TEXT("Settlement.Sites : liste des sites (centre, rayon, sol du plan contre sol du terrain, distance au joueur, batiments)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SettlementSitesDebug::ListSites));

static FAutoConsoleCommandWithWorldAndArgs GSettlementGotoCmd(
	TEXT("Settlement.Goto"),
	TEXT("Settlement.Goto <site|-1> [capture] [delai_s=25] [regard|hauteur_m] : place le joueur en vol au bord du site (-1 : reste sur place ; regard : tourne seulement la tete vers le site ; hauteur_m : vue rapprochee a cette hauteur, vue de rue si moins de 40 m) ; avec \"capture\", prend une image apres le delai."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SettlementSitesDebug::Goto));
