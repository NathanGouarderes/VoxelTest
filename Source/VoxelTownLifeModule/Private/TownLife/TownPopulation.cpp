#include "TownLife/TownPopulation.h"

#include "Settlement/FSettlementPlan.h"
#include "Misc/Crc.h"
#include "HAL/PlatformTime.h"

using namespace SettlementHash;

const TCHAR* TradeName(ETownTrade Trade)
{
	switch (Trade)
	{
	case ETownTrade::Child:     return TEXT("enfant");
	case ETownTrade::Peasant:   return TEXT("paysan");
	case ETownTrade::Artisan:   return TEXT("artisan");
	case ETownTrade::Merchant:  return TEXT("marchand");
	case ETownTrade::Innkeeper: return TEXT("aubergiste");
	case ETownTrade::Miller:    return TEXT("meunier");
	case ETownTrade::Priest:    return TEXT("pretre");
	case ETownTrade::Guard:     return TEXT("garde");
	default:                    return TEXT("?");
	}
}

namespace
{
	// Devant la porte : milieu de la facade du cote Facing (0 -X, 1 +X, 2 -Y, 3 +Y), a OutVox dehors, au niveau du
	// plancher. Calcul en demi-voxels dans le repere du batiment (PlanToWorld2), puis ramene dans le monde : la porte
	// d'une maison tournee (phase D5) est bien devant sa facade tournee.
	FIntVector DoorSpot(const FBuildingDesc& B, int32 OutVox)
	{
		int64 X2 = 2 * (int64)B.MinXY.X + B.SizeXY.X;   // centre, en demi-voxels
		int64 Y2 = 2 * (int64)B.MinXY.Y + B.SizeXY.Y;
		switch (B.Facing)
		{
		case 0:  X2 = 2 * (int64)B.MinXY.X - 2 * (int64)OutVox; break;
		case 1:  X2 = 2 * ((int64)B.MinXY.X + B.SizeXY.X) + 2 * (int64)OutVox; break;
		case 2:  Y2 = 2 * (int64)B.MinXY.Y - 2 * (int64)OutVox; break;
		default: Y2 = 2 * ((int64)B.MinXY.Y + B.SizeXY.Y) + 2 * (int64)OutVox; break;
		}
		const FIntPoint W = BuildingFrame(B).PlanToWorld2(X2, Y2);
		return FIntVector(W.X, W.Y, B.BaseZ);
	}

	FORCEINLINE int64 Dist2XY(const FIntVector& A, const FIntVector& B)
	{
		const int64 DX = (int64)A.X - B.X, DY = (int64)A.Y - B.Y;
		return DX * DX + DY * DY;
	}

	// Une rue proche (rue, place, porte de ville), sinon le point lui-meme. Le sol vient de la grille des rues.
	FIntVector StreetNear(const FSettlementPlan& Plan, const FIntVector& At, int32 MaxDistVox)
	{
		FIntVector Out;
		return Plan.FindNearestStreet(FIntPoint(At.X, At.Y), MaxDistVox, Out) ? Out : At;
	}

	// Lieux d'un site, par usage : on y choisit le travail, la taverne, l'eglise de chaque habitant.
	struct FSitePlaces
	{
		FIntPoint Center = FIntPoint::ZeroValue;
		ESettlementType Type = ESettlementType::Village;
		TArray<int32> Workshops;   // lieux interieurs : ateliers
		TArray<int32> Stalls;      // lieux exterieurs : etals autour des halles
		TArray<int32> Fields;      // lieux exterieurs : champs des fermes
		TArray<int32> Taverns;     // lieux interieurs
		TArray<int32> Churches;    // lieux interieurs
	};

	// Le plus proche de From parmi au plus K candidats tires par hachage (tous s'il y en a K ou moins). Pas le plus
	// proche absolu : sinon tous les habitants d'un quartier iraient dans le meme atelier. Cout fixe par habitant.
	int32 PickNear(const TArray<int32>& Candidates, const TArray<FTownPlace>& Places, const FIntVector& From, uint32 H, int32 K = 12)
	{
		if (Candidates.Num() == 0) return INDEX_NONE;
		int32 Best = INDEX_NONE;
		int64 BestD = MAX_int64;
		const int32 N = FMath::Min(K, Candidates.Num());
		for (int32 k = 0; k < N; ++k)
		{
			const int32 Pick = (Candidates.Num() <= K) ? Candidates[k] : Candidates[Hash3(H, (uint32)k, 0x51u) % (uint32)Candidates.Num()];
			const int64 D = Dist2XY(Places[Pick].SpotVox, From);
			if (D < BestD) { BestD = D; Best = Pick; }
		}
		return Best;
	}
}

void FTownPopulation::Build(const FSettlementPlan& Plan, int32 VoxelSizeCm)
{
	const double T0 = FPlatformTime::Seconds();
	Places.Reset();
	Residents.Reset();
	UsersOfPlace.Reset();
	FMemory::Memzero(TradeCount, sizeof(TradeCount));
	Households = 0;

	const int32 VoxPerM = FMath::Max(100 / FMath::Max(VoxelSizeCm, 1), 1);
	auto AddPlace = [&](const FIntVector& Spot, int32 BuildingId, int32 SiteId, bool bIndoor) -> int32
	{
		FTownPlace& P = Places.AddDefaulted_GetRef();
		P.SpotVox = Spot;
		P.BuildingId = BuildingId;
		P.SiteId = SiteId;
		P.bIndoor = bIndoor;
		return Places.Num() - 1;
	};

	// Marche : etals par halle, et marchands au plus par halle (les autres deviennent artisans). Sans plafond, une
	// cite de 3000 marchands les entassait tous autour de ses deux halles.
	constexpr int32 StallsPerHall = 20;
	constexpr int32 MerchantsPerStall = 2;
	TMap<int32, FSitePlaces> Sites;
	for (const FSettlementSite& S : Plan.Sites)
	{
		FSitePlaces& SP = Sites.Add(S.Id);
		SP.Center = S.CenterVox;
		SP.Type = S.Type;
	}

	// ---- 1) Les lieux de chaque batiment acheve ----
	// Home[b] : lieu ou l'on dort (porte du batiment) ; Post[b] : lieu de travail exterieur propre au batiment
	// (champ d'une ferme, etal d'une halle, poste d'une porte de ville ou du donjon). INDEX_NONE : aucun.
	const int32 NumB = Plan.Buildings.Num();
	TArray<int32> Home, Post;
	Home.Init(INDEX_NONE, NumB);
	Post.Init(INDEX_NONE, NumB);
	for (int32 b = 0; b < NumB; ++b)
	{
		const FBuildingDesc& B = Plan.Buildings[b];
		if (B.BuildStage != BuildStages::Done) continue;   // chantier : personne n'y vit encore
		FSitePlaces* SP = Sites.Find(B.SettlementId);
		if (!SP) continue;                                   // hors des sites : aucun habitant
		const FIntVector Door = DoorSpot(B, VoxPerM);        // 1 m devant la porte
		switch (B.Type)
		{
		case EBuildingType::House:
			Home[b] = AddPlace(Door, B.Id, B.SettlementId, true);
			break;
		case EBuildingType::Workshop:
			Home[b] = AddPlace(Door, B.Id, B.SettlementId, true);
			SP->Workshops.Add(Home[b]);                      // on travaille la ou l'on habite : meme lieu
			break;
		case EBuildingType::Tavern:
			Home[b] = AddPlace(Door, B.Id, B.SettlementId, true);
			SP->Taverns.Add(Home[b]);
			break;
		case EBuildingType::Church:
			Home[b] = AddPlace(Door, B.Id, B.SettlementId, true);
			SP->Churches.Add(Home[b]);
			break;
		case EBuildingType::Mill:
			Home[b] = AddPlace(Door, B.Id, B.SettlementId, true);
			break;
		case EBuildingType::Farm:
		{
			Home[b] = AddPlace(Door, B.Id, B.SettlementId, true);
			// Champ : a 25 m de la ferme, a l'oppose du centre du site (les champs sont autour du village), ramene
			// sur le chemin le plus proche (les chemins des champs sont des rues de la grille).
			const FIntPoint C = BuildingCenterXY(B);
			FVector2D Out((double)C.X - SP->Center.X, (double)C.Y - SP->Center.Y);
			Out = Out.IsNearlyZero() ? FVector2D(1.0, 0.0) : Out.GetSafeNormal();
			const FIntVector Target(C.X + FMath::RoundToInt(Out.X * 25.0 * VoxPerM), C.Y + FMath::RoundToInt(Out.Y * 25.0 * VoxPerM), B.BaseZ);
			Post[b] = AddPlace(StreetNear(Plan, Target, 24 * VoxPerM), 0, B.SettlementId, false);
			SP->Fields.Add(Post[b]);
			break;
		}
		case EBuildingType::MarketHall:
		{
			// Le marche : StallsPerHall etals autour de la halle, sur des anneaux de 8 a 20 m, chacun ramene sur la
			// rue ou la place la plus proche. Deux etals peuvent tomber sur la meme cellule : c'est un marche.
			const FIntPoint C = BuildingCenterXY(B);
			for (int32 k = 0; k < StallsPerHall; ++k)
			{
				const double Ang = 2.0 * UE_DOUBLE_PI * k / StallsPerHall;
				const double Rad = (8.0 + 12.0 * ToFloat01(Hash3(B.Seed, (uint32)k, 0x57Au))) * VoxPerM;
				const FIntVector Target(C.X + FMath::RoundToInt(Rad * FMath::Cos(Ang)), C.Y + FMath::RoundToInt(Rad * FMath::Sin(Ang)), B.BaseZ);
				SP->Stalls.Add(AddPlace(StreetNear(Plan, Target, 12 * VoxPerM), B.Id, B.SettlementId, false));
			}
			break;
		}
		case EBuildingType::Gatehouse:
		{
			// Les gardes logent dans la porte et montent la garde dans son passage (une cellule de rue).
			const FIntPoint C = BuildingCenterXY(B);
			const FIntVector Center(C.X, C.Y, B.BaseZ);
			Home[b] = AddPlace(Center, B.Id, B.SettlementId, true);
			Post[b] = AddPlace(StreetNear(Plan, Center, 8 * VoxPerM), B.Id, B.SettlementId, false);
			break;
		}
		case EBuildingType::Keep:
			Home[b] = AddPlace(Door, B.Id, B.SettlementId, true);
			Post[b] = AddPlace(DoorSpot(B, 3 * VoxPerM), B.Id, B.SettlementId, false);   // devant la porte du donjon
			break;
		default:
			break;   // tours, murs, annexes : personne n'y loge
		}
	}

	// Un etal libre (moins de MerchantsPerStall marchands), le plus proche parmi quelques-uns ; INDEX_NONE si le
	// marche du site est plein. Le compte suit l'ordre des batiments : le meme partout.
	TMap<int32, int32> StallUse;
	auto TakeStall = [&](const FSitePlaces& SP, const FIntVector& From, uint32 H) -> int32
	{
		TArray<int32> Free;
		for (const int32 St : SP.Stalls)
		{
			if (StallUse.FindRef(St) < MerchantsPerStall) Free.Add(St);
		}
		if (Free.Num() == 0) return INDEX_NONE;
		const int32 Pick = PickNear(Free, Places, From, H);
		++StallUse.FindOrAdd(Pick);
		return Pick;
	};

	// ---- 2) Les foyers ----
	auto AddResident = [&](const FBuildingDesc& B, int32 Rank, ETownTrade Trade, int32 HomePlace) -> FTownResident&
	{
		FTownResident& R = Residents.AddDefaulted_GetRef();
		R.Seed = Hash3(B.Seed, (uint32)Rank, 0x7041u);
		R.SiteId = B.SettlementId;
		R.Home = HomePlace;
		R.Trade = Trade;
		R.bFemale = (Hash3(R.Seed, 1u, 0u) & 1u) != 0;
		if (Trade == ETownTrade::Child)
		{
			R.HeightCm = (uint8)(105 + Hash3(R.Seed, 2u, 0u) % 36u);                       // 1,05 a 1,40 m
		}
		else
		{
			R.HeightCm = (uint8)(152 + Hash3(R.Seed, 2u, 0u) % 24u + (R.bFemale ? 0 : 8));  // 1,52 a 1,83 m
		}
		return R;
	};

	for (int32 b = 0; b < NumB; ++b)
	{
		if (Home[b] == INDEX_NONE) continue;
		const FBuildingDesc& B = Plan.Buildings[b];
		const FSitePlaces& SP = Sites.FindChecked(B.SettlementId);
		const uint32 H = Hash3(B.Seed, 0xF0Fu, 0u);
		const uint32 H2 = Hash3(B.Seed, 0xF0Fu, 1u);
		const FIntVector From = Places[Home[b]].SpotVox;
		const int32 First = Residents.Num();
		++Households;

		// Adultes et enfants selon le batiment. Maison : seul une fois sur cinq ; enfants selon la taille de la maison.
		int32 Adults = 0, Children = 0;
		switch (B.Type)
		{
		case EBuildingType::House:      Adults = (H % 5u == 0u) ? 1 : 2; Children = (Adults == 1) ? 0 : (int32)(H2 % (uint32)(1 + FMath::Min(B.Floors, 3))); break;
		case EBuildingType::Farm:       Adults = 2 + ((H % 3u == 0u) ? 1 : 0); Children = (int32)(H2 % 3u); break;
		case EBuildingType::Workshop:   Adults = 2; Children = (int32)(H2 % 2u); break;
		case EBuildingType::Tavern:     Adults = 2; Children = (int32)(H2 % 2u); break;
		case EBuildingType::Mill:       Adults = 1 + (int32)(H % 2u); Children = (int32)(H2 % 2u); break;
		case EBuildingType::Church:     Adults = IsUrbanSettlement(SP.Type) ? 2 : 1; break;
		case EBuildingType::Keep:       Adults = 4; break;
		case EBuildingType::Gatehouse:  Adults = 2; break;
		default: break;
		}

		for (int32 a = 0; a < Adults; ++a)
		{
			const uint32 HA = Hash3(B.Seed, (uint32)a, 0xADu);
			ETownTrade Trade = ETownTrade::Peasant;
			int32 Work = INDEX_NONE;
			bool bNight = false;
			switch (B.Type)
			{
			case EBuildingType::Farm:
				Trade = ETownTrade::Peasant;
				Work = Post[b];
				break;
			case EBuildingType::Workshop:
				// Le premier tient l'atelier ; le second y travaille aussi, ou tient un etal a la halle s'il y en a une.
				if (a == 0 || SP.Stalls.Num() == 0 || (HA & 1u)) { Trade = ETownTrade::Artisan; Work = Home[b]; }
				else { Trade = ETownTrade::Merchant; Work = TakeStall(SP, From, HA); }
				if (Work == INDEX_NONE) { Trade = ETownTrade::Artisan; Work = Home[b]; }   // marche plein
				break;
			case EBuildingType::Tavern:  Trade = ETownTrade::Innkeeper; Work = Home[b]; break;
			case EBuildingType::Mill:    Trade = ETownTrade::Miller;    Work = Home[b]; break;
			case EBuildingType::Church:  Trade = ETownTrade::Priest;    Work = Home[b]; break;
			case EBuildingType::Keep:
			case EBuildingType::Gatehouse:
				// Moitie de jour, moitie de nuit : il y a toujours quelqu'un a la porte.
				Trade = ETownTrade::Guard;
				Work = Post[b];
				bNight = (a % 2) == 1;
				break;
			default:
			{
				// Maison : metier tire selon la taille du site (plus de paysans au village, plus d'artisans en ville).
				int32 WPeasant = 75, WArtisan = 20;   // le reste : marchands (dans la limite des etals)
				switch (SP.Type)
				{
				case ESettlementType::Town: WPeasant = 35; WArtisan = 55; break;
				case ESettlementType::City: WPeasant = 15; WArtisan = 75; break;
				default: break;
				}
				const int32 Roll = (int32)(HA % 100u);
				Trade = (Roll < WPeasant) ? ETownTrade::Peasant : (Roll < WPeasant + WArtisan ? ETownTrade::Artisan : ETownTrade::Merchant);
				// Pas de halle : artisan ; pas d'atelier : paysan.
				if (Trade == ETownTrade::Merchant && SP.Stalls.Num() == 0) Trade = ETownTrade::Artisan;
				if (Trade == ETownTrade::Artisan && SP.Workshops.Num() == 0) Trade = ETownTrade::Peasant;
				if (Trade == ETownTrade::Merchant)
				{
					Work = TakeStall(SP, From, HA);
					if (Work == INDEX_NONE) Trade = ETownTrade::Artisan;   // marche plein
				}
				if (Trade == ETownTrade::Artisan) Work = PickNear(SP.Workshops, Places, From, HA);
				else
				{
					Work = PickNear(SP.Fields, Places, From, HA);
					if (Work == INDEX_NONE)
					{
						// Aucune ferme dans le site : un champ a la sortie, dans l'axe centre -> maison.
						FVector2D Out((double)From.X - SP.Center.X, (double)From.Y - SP.Center.Y);
						Out = Out.IsNearlyZero() ? FVector2D(1.0, 0.0) : Out.GetSafeNormal();
						const FIntVector Target(From.X + FMath::RoundToInt(Out.X * 40.0 * VoxPerM), From.Y + FMath::RoundToInt(Out.Y * 40.0 * VoxPerM), From.Z);
						Work = AddPlace(StreetNear(Plan, Target, 24 * VoxPerM), 0, B.SettlementId, false);
					}
				}
				break;
			}
			}
			FTownResident& R = AddResident(B, a, Trade, Home[b]);
			R.Work = Work;
			R.bNightShift = bNight;
			R.Tavern = PickNear(SP.Taverns, Places, From, Hash3(R.Seed, 3u, 0u));
			R.Church = PickNear(SP.Churches, Places, From, Hash3(R.Seed, 4u, 0u));
		}

		if (Children > 0)
		{
			// Ou jouent les enfants de la maison : la rue juste devant (un lieu pour toute la fratrie).
			const int32 PlayPlace = AddPlace(StreetNear(Plan, From, 12 * VoxPerM), 0, B.SettlementId, false);
			for (int32 c = 0; c < Children; ++c)
			{
				FTownResident& R = AddResident(B, 100 + c, ETownTrade::Child, Home[b]);
				R.Play = PlayPlace;
				R.Church = PickNear(SP.Churches, Places, From, Hash3(R.Seed, 4u, 0u));
			}
		}
		for (int32 r = First; r < Residents.Num(); ++r)
		{
			++TradeCount[(int32)Residents[r].Trade];
		}
	}

	// ---- 3) Qui peut se trouver ou ----
	UsersOfPlace.SetNum(Places.Num());
	for (int32 r = 0; r < Residents.Num(); ++r)
	{
		const FTownResident& R = Residents[r];
		const int32 Ps[5] = { R.Home, R.Work, R.Tavern, R.Church, R.Play };
		for (int32 k = 0; k < 5; ++k)
		{
			if (Ps[k] == INDEX_NONE) continue;
			TArray<int32>& U = UsersOfPlace[Ps[k]];
			if (U.Num() == 0 || U.Last() != r) U.Add(r);   // le meme habitant deux fois de suite (foyer = travail) : une fois
		}
	}
	BuildMs = (FPlatformTime::Seconds() - T0) * 1000.0;
}

uint32 FTownPopulation::ComputeChecksum() const
{
	// Champ par champ (jamais la memoire brute d'une structure : ses octets de remplissage ne sont pas definis).
	TArray<int32> Data;
	Data.Reserve(Places.Num() * 6 + Residents.Num() * 10);
	for (const FTownPlace& P : Places)
	{
		Data.Append({ P.SpotVox.X, P.SpotVox.Y, P.SpotVox.Z, P.BuildingId, P.SiteId, P.bIndoor ? 1 : 0 });
	}
	for (const FTownResident& R : Residents)
	{
		Data.Append({ (int32)R.Seed, R.SiteId, R.Home, R.Work, R.Tavern, R.Church, R.Play, (int32)R.Trade,
			(R.bFemale ? 1 : 0) | (R.bNightShift ? 2 : 0), (int32)R.HeightCm });
	}
	return FCrc::MemCrc32(Data.GetData(), Data.Num() * sizeof(int32));
}

FString FTownPopulation::Describe(int32 ResidentIndex) const
{
	if (!Residents.IsValidIndex(ResidentIndex)) return FString::Printf(TEXT("habitant #%d : inconnu"), ResidentIndex);
	const FTownResident& R = Residents[ResidentIndex];
	auto PlaceText = [this](int32 Pl) -> FString
	{
		if (!Places.IsValidIndex(Pl)) return TEXT("aucun");
		const FTownPlace& P = Places[Pl];
		return FString::Printf(TEXT("%s%s (%d, %d, %d) vox"), P.BuildingId ? *FString::Printf(TEXT("bat. %d "), P.BuildingId) : TEXT(""),
			P.bIndoor ? TEXT("dedans") : TEXT("dehors"), P.SpotVox.X, P.SpotVox.Y, P.SpotVox.Z);
	};
	return FString::Printf(TEXT("habitant #%d : %s, %s, %.2f m%s, site #%d | foyer %s | travail %s | taverne %s | eglise %s | jeu %s"),
		ResidentIndex, TradeName(R.Trade), R.bFemale ? TEXT("femme") : TEXT("homme"), R.HeightCm / 100.0,
		R.bNightShift ? TEXT(", de nuit") : TEXT(""), R.SiteId,
		*PlaceText(R.Home), *PlaceText(R.Work), *PlaceText(R.Tavern), *PlaceText(R.Church), *PlaceText(R.Play));
}
