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

	// Index spatial d'une categorie de lieux (cellules de 32 m) : trouver les lieux proches d'un habitant sans
	// parcourir toute la ville (une cite a des milliers d'ateliers).
	// Tableau dense sur la boite des lieux (pas de dictionnaire : une recherche par cellule doit couter un index).
	struct FPlaceGrid
	{
		int32 CellVox = 320;
		FIntPoint Min = FIntPoint::ZeroValue;   // premiere cellule
		int32 W = 0, H = 0;
		TArray<TArray<int32>> Cells;
		int32 Num = 0;

		FIntPoint CellOf(const FIntVector& At) const
		{
			return FIntPoint(FMath::DivideAndRoundDown(At.X, CellVox), FMath::DivideAndRoundDown(At.Y, CellVox));
		}
		void Build(const TArray<int32>& List, const TArray<FTownPlace>& Places)
		{
			Num = List.Num();
			if (Num == 0) return;
			FIntPoint Lo(MAX_int32, MAX_int32), Hi(MIN_int32, MIN_int32);
			for (const int32 P : List)
			{
				const FIntPoint C = CellOf(Places[P].SpotVox);
				Lo = FIntPoint(FMath::Min(Lo.X, C.X), FMath::Min(Lo.Y, C.Y));
				Hi = FIntPoint(FMath::Max(Hi.X, C.X), FMath::Max(Hi.Y, C.Y));
			}
			Min = Lo;
			W = Hi.X - Lo.X + 1;
			H = Hi.Y - Lo.Y + 1;
			Cells.SetNum(W * H);
			for (const int32 P : List)
			{
				const FIntPoint C = CellOf(Places[P].SpotVox);
				Cells[(C.X - Min.X) + (C.Y - Min.Y) * W].Add(P);
			}
		}
		const TArray<int32>* Find(int32 CX, int32 CY) const
		{
			const int32 X = CX - Min.X, Y = CY - Min.Y;
			return (X >= 0 && Y >= 0 && X < W && Y < H) ? &Cells[X + Y * W] : nullptr;
		}
	};

	// Parmi des lieux trouves (distance au carre, lieu) : un de ceux a moins de (plus proche + Slack), tire par
	// hachage. Pas toujours le plus proche : sinon tout un quartier irait dans le meme atelier.
	int32 PickAmongClosest(const TArray<TPair<int64, int32>, TInlineAllocator<64>>& Found, int32 SlackVox, uint32 H)
	{
		if (Found.Num() == 0) return INDEX_NONE;
		int64 Best2 = MAX_int64;
		for (const TPair<int64, int32>& F : Found) Best2 = FMath::Min(Best2, F.Key);
		const double Lim = FMath::Sqrt((double)Best2) + SlackVox;
		const int64 Lim2 = (int64)(Lim * Lim);
		TArray<int32, TInlineAllocator<64>> Close;
		for (const TPair<int64, int32>& F : Found)
		{
			if (F.Key <= Lim2) Close.Add(F.Value);
		}
		return Close[H % (uint32)Close.Num()];
	}

	// Un lieu de la grille a moins de MaxVox de From (INDEX_NONE sinon). Recherche en anneaux de cellules autour de
	// From, arretee des que les anneaux sont plus loin que le plus proche trouve + Slack.
	int32 PickLocal(const FPlaceGrid& G, const TArray<FTownPlace>& Places, const FIntVector& From, int32 MaxVox, int32 SlackVox, uint32 H)
	{
		if (G.Num == 0) return INDEX_NONE;
		const FIntPoint C = G.CellOf(From);
		const int64 Max2 = (int64)MaxVox * MaxVox;
		TArray<TPair<int64, int32>, TInlineAllocator<64>> Found;
		int64 Best2 = MAX_int64;
		const int32 MaxRing = MaxVox / G.CellVox + 1;
		for (int32 Ring = 0; Ring <= MaxRing; ++Ring)
		{
			// Tout point d'un anneau est a au moins (Ring - 1) cellules de From.
			const int64 RingMin = (int64)FMath::Max(Ring - 1, 0) * G.CellVox;
			if (Best2 != MAX_int64 && RingMin > (int64)FMath::Sqrt((double)Best2) + SlackVox) break;
			for (int32 dy = -Ring; dy <= Ring; ++dy)
			{
				for (int32 dx = -Ring; dx <= Ring; ++dx)
				{
					if (FMath::Max(FMath::Abs(dx), FMath::Abs(dy)) != Ring) continue;   // seulement le bord de l'anneau
					const TArray<int32>* Cell = G.Find(C.X + dx, C.Y + dy);
					if (!Cell) continue;
					for (const int32 P : *Cell)
					{
						const int64 D2 = Dist2XY(Places[P].SpotVox, From);
						if (D2 > Max2) continue;
						Found.Add(TPair<int64, int32>(D2, P));
						Best2 = FMath::Min(Best2, D2);
					}
				}
			}
		}
		return PickAmongClosest(Found, SlackVox, H);
	}

	// Lieux d'un site, par usage : on y choisit le travail, la taverne, l'eglise de chaque habitant.
	struct FSitePlaces
	{
		FIntPoint Center = FIntPoint::ZeroValue;
		ESettlementType Type = ESettlementType::Village;
		TArray<int32> Workshops;   // lieux interieurs : ateliers
		TArray<int32> Stalls;      // lieux exterieurs : etals autour des halles (peu nombreux : liste simple)
		TArray<int32> Taverns;     // lieux interieurs
		TArray<int32> Churches;    // lieux interieurs (peu nombreux : liste simple)
		FPlaceGrid WorkshopGrid, TavernGrid;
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

	VoxPerM = FMath::Max(100 / FMath::Max(VoxelSizeCm, 1), 1);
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
	// On vit pres de son travail (au Moyen Age, et parce que le temps du jeu va 24 fois plus vite que la marche :
	// voir TownTime). Plus loin que ces distances, l'artisan travaille chez lui (l'atelier au rez-de-chaussee), le
	// paysan des villes devient artisan, le marchand aussi, et l'on ne va pas a la taverne.
	const int32 MaxWorkshopVox = 150 * VoxPerM;
	const int32 MaxFieldVox = 450 * VoxPerM;        // au village : le champ est a l'ecart
	const int32 MaxUrbanFieldVox = 320 * VoxPerM;
	const int32 MaxStallVox = 300 * VoxPerM;
	const int32 MaxTavernVox = 200 * VoxPerM;
	const int32 SlackVox = 40 * VoxPerM;   // choix parmi les lieux a moins de (plus proche + 40 m)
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
			Home[b] = AddPlace(Door, B.Id, B.SettlementId, true);   // son lopin est donne plus bas
			break;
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

	// Index spatiaux des lieux de travail et des tavernes, site par site.
	for (TPair<int32, FSitePlaces>& It : Sites)
	{
		FSitePlaces& SP = It.Value;
		SP.WorkshopGrid.Build(SP.Workshops, Places);
		SP.TavernGrid.Build(SP.Taverns, Places);
	}

	// Un etal libre (moins de MerchantsPerStall marchands) a moins de MaxStallVox ; INDEX_NONE si aucun. Le compte
	// suit l'ordre des batiments : le meme sur toutes les machines.
	TMap<int32, int32> StallUse;
	auto TakeStall = [&](const FSitePlaces& SP, const FIntVector& From, uint32 H) -> int32
	{
		const int64 Max2 = (int64)MaxStallVox * MaxStallVox;
		TArray<TPair<int64, int32>, TInlineAllocator<64>> Found;
		for (const int32 St : SP.Stalls)
		{
			if (StallUse.FindRef(St) >= MerchantsPerStall) continue;
			const int64 D2 = Dist2XY(Places[St].SpotVox, From);
			if (D2 <= Max2) Found.Add(TPair<int64, int32>(D2, St));
		}
		const int32 Pick = PickAmongClosest(Found, SlackVox, H);
		if (Pick != INDEX_NONE) ++StallUse.FindOrAdd(Pick);
		return Pick;
	};

	// ---- Les lopins (phase 9) ----
	// Les champs sont ceux que les foyers ont choisis (FSettlementGenerator::ChooseFields). Un lopin par foyer : d'abord
	// les fermes, puis les maisons paysannes du village, enfin, en ville, celles qui en trouvent un assez pres. Quand
	// tout est pris, deux foyers se partagent un lopin. Strip[b] : le lieu de travail du foyer.
	Fields = Plan.Fields;
	PlaceOfStrip.Reset();
	TMap<int32, TArray<int32>> FieldsOfSite;
	TArray<TArray<uint8>> Holders;   // champ -> lopin -> foyers qui le tiennent
	for (int32 f = 0; f < Fields.Num(); ++f)
	{
		FieldsOfSite.FindOrAdd(Fields[f].SiteId).Add(f);
		Holders.AddDefaulted_GetRef().SetNumZeroed(Fields[f].NumStrips());
		PlaceOfStrip.AddDefaulted_GetRef().Init(INDEX_NONE, Fields[f].NumStrips());
	}
	auto TakeStrip = [&](int32 SiteId, const FIntVector& From, int32 MaxVox, int32 MaxHolders) -> int32
	{
		const TArray<int32>* Of = FieldsOfSite.Find(SiteId);
		if (!Of) return INDEX_NONE;
		int32 BestF = INDEX_NONE, BestS = INDEX_NONE;
		double Best = (double)MaxVox * MaxVox;
		for (const int32 f : *Of)
		{
			const FSettlementField& F = Fields[f];
			for (int32 s = 0; s < F.NumStrips(); ++s)
			{
				if (Holders[f][s] >= MaxHolders) continue;
				const double D = FVector2D::DistSquared(F.StripToWorld(s, FSettlementField::StripWidthM * 0.5, 0.0), FVector2D(From.X, From.Y));
				if (D < Best) { Best = D; BestF = f; BestS = s; }
			}
		}
		if (BestF == INDEX_NONE) return INDEX_NONE;
		++Holders[BestF][BestS];
		int32& Place = PlaceOfStrip[BestF][BestS];
		if (Place == INDEX_NONE)
		{
			const FSettlementField& F = Fields[BestF];
			const double Mid = FSettlementField::StripWidthM * 0.5;
			const FVector2D At = F.StripToWorld(BestS, Mid, 0.0);
			Place = AddPlace(FIntVector(FMath::FloorToInt(At.X), FMath::FloorToInt(At.Y), (F.MinZ + F.MaxZ) / 2), 0, SiteId, false);
			Places[Place].Field = BestF;
			Places[Place].Strip = BestS;
		}
		return Place;
	};
	// Metier d'un adulte loge dans une maison, selon la taille du site (plus de paysans au village, plus d'artisans en ville).
	auto HouseTrade = [](ESettlementType Type, uint32 HA) -> ETownTrade
	{
		int32 WPeasant = 75, WArtisan = 20;   // le reste : marchands (dans la limite des etals)
		switch (Type)
		{
		case ESettlementType::Town: WPeasant = 35; WArtisan = 55; break;
		case ESettlementType::City: WPeasant = 15; WArtisan = 75; break;
		default: break;
		}
		const int32 Roll = (int32)(HA % 100u);
		return (Roll < WPeasant) ? ETownTrade::Peasant : (Roll < WPeasant + WArtisan ? ETownTrade::Artisan : ETownTrade::Merchant);
	};
	auto HouseAdults = [](const FBuildingDesc& B) { return (Hash3(B.Seed, 0xF0Fu, 0u) % 5u == 0u) ? 1 : 2; };
	for (int32 Pass = 0; Pass < 3; ++Pass)
	{
		for (int32 b = 0; b < NumB; ++b)
		{
			const FBuildingDesc& B = Plan.Buildings[b];
			if (Home[b] == INDEX_NONE || B.Type != (Pass == 0 ? EBuildingType::Farm : EBuildingType::House)) continue;
			const ESettlementType Type = Sites.FindChecked(B.SettlementId).Type;
			const bool bUrban = IsUrbanSettlement(Type);
			if (Pass > 0)
			{
				if (bUrban != (Pass == 2)) continue;
				bool bPeasant = false;
				for (int32 a = 0; a < HouseAdults(B); ++a) bPeasant |= HouseTrade(Type, Hash3(B.Seed, (uint32)a, 0xADu)) == ETownTrade::Peasant;
				if (!bPeasant) continue;
			}
			const FIntVector From = Places[Home[b]].SpotVox;
			const int32 Max = bUrban ? MaxUrbanFieldVox : MaxFieldVox;
			Post[b] = TakeStrip(B.SettlementId, From, Max, 1);
			if (Post[b] == INDEX_NONE && Pass < 2) Post[b] = TakeStrip(B.SettlementId, From, Max, 2);
		}
	}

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

	// Veillees : un coin de rue par carre de 32 m, commun a toutes les maisons du carre (la premiere donne l'endroit :
	// la rue devant chez elle). L'ordre des batiments est le meme partout, donc les lieux aussi.
	const int32 GatherCellVox = 32 * VoxPerM;
	TMap<FIntVector, int32> GatherOf;   // (site, carre X, carre Y) -> lieu
	auto GatherNear = [&](const FIntVector& From, int32 SiteId) -> int32
	{
		const FIntVector Key(SiteId, FMath::DivideAndRoundDown(From.X, GatherCellVox), FMath::DivideAndRoundDown(From.Y, GatherCellVox));
		if (const int32* Found = GatherOf.Find(Key)) return *Found;
		return GatherOf.Add(Key, AddPlace(StreetNear(Plan, From, 12 * VoxPerM), 0, SiteId, false));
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
		case EBuildingType::House:      Adults = HouseAdults(B); Children = (Adults == 1) ? 0 : (int32)(H2 % (uint32)(1 + FMath::Min(B.Floors, 3))); break;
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
				// Sans lopin (pas de terre a l'ecart) : il s'occupe des betes, dans sa ferme.
				Trade = ETownTrade::Peasant;
				Work = Post[b] != INDEX_NONE ? Post[b] : Home[b];
				break;
			case EBuildingType::Workshop:
				// Le premier tient l'atelier ; le second y travaille aussi, ou tient un etal proche de la halle.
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
				Trade = HouseTrade(SP.Type, HA);
				if (Trade == ETownTrade::Merchant)
				{
					Work = TakeStall(SP, From, HA);
					if (Work == INDEX_NONE) Trade = ETownTrade::Artisan;   // pas d'etal libre assez pres
				}
				if (Trade == ETownTrade::Peasant)
				{
					Work = Post[b];   // le lopin du foyer
					if (Work == INDEX_NONE) Trade = ETownTrade::Artisan;   // pas de terre pour lui : un metier
				}
				if (Trade == ETownTrade::Artisan)
				{
					Work = PickLocal(SP.WorkshopGrid, Places, From, MaxWorkshopVox, SlackVox, HA);
					if (Work == INDEX_NONE) Work = Home[b];   // pas d'atelier pres : il travaille chez lui
				}
				break;
			}
			}
			FTownResident& R = AddResident(B, a, Trade, Home[b]);
			R.Work = Work;
			R.bNightShift = bNight;
			R.Tavern = PickLocal(SP.TavernGrid, Places, From, MaxTavernVox, SlackVox, Hash3(R.Seed, 3u, 0u));
			R.Church = PickNear(SP.Churches, Places, From, Hash3(R.Seed, 4u, 0u));
			if (Trade == ETownTrade::Peasant || Trade == ETownTrade::Artisan || Trade == ETownTrade::Merchant)
			{
				R.Gather = GatherNear(From, B.SettlementId);
			}
			if (Trade == ETownTrade::Artisan)
			{
				// Les courses : un etal assez pres (pas de limite de places : on passe, on ne s'installe pas).
				const uint32 HM = Hash3(R.Seed, 5u, 0u);
				TArray<TPair<int64, int32>, TInlineAllocator<64>> Found;
				for (const int32 St : SP.Stalls)
				{
					const int64 D2 = Dist2XY(Places[St].SpotVox, From);
					if (D2 <= (int64)MaxStallVox * MaxStallVox) Found.Add(TPair<int64, int32>(D2, St));
				}
				R.Market = PickAmongClosest(Found, SlackVox, HM);
			}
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

	// ---- 3) L'acces de chaque lieu aux rues (estimation des trajets, TownSchedule::TravelSeconds) ----
	for (FTownPlace& P : Places)
	{
		if (P.Field != INDEX_NONE)
		{
			const FSettlementField& F = Fields[P.Field];
			P.StreetVox = FIntVector(F.Path[0].X, F.Path[0].Y, F.StreetZ);
			TArray<FVector2D> Way;
			GetAccess((int32)(&P - Places.GetData()), Way);
			double Len = FSettlementField::StripLengthM * 0.5 * VoxPerM;   // puis, en moyenne, la moitie du lopin
			for (int32 k = 0; k + 1 < Way.Num(); ++k) Len += FVector2D::Distance(Way[k], Way[k + 1]);
			P.AccessVox = FMath::RoundToInt(Len);
			continue;
		}
		FIntVector S;
		if (Plan.FindNearestStreet(FIntPoint(P.SpotVox.X, P.SpotVox.Y), 32 * VoxPerM, S))
		{
			P.StreetVox = S;
			P.AccessVox = FMath::RoundToInt(FMath::Sqrt((double)Dist2XY(P.SpotVox, S)));
		}
		else
		{
			P.StreetVox = P.SpotVox;
			P.AccessVox = 0;
		}
	}

	// ---- 4) Qui peut se trouver ou ----
	UsersOfPlace.SetNum(Places.Num());
	for (int32 r = 0; r < Residents.Num(); ++r)
	{
		const FTownResident& R = Residents[r];
		const int32 Ps[6] = { R.Home, R.Work, R.Tavern, R.Play, R.Market, R.Gather };   // pas l'eglise : voir TownPopulation.h
		for (int32 k = 0; k < 6; ++k)
		{
			if (Ps[k] == INDEX_NONE) continue;
			TArray<int32>& U = UsersOfPlace[Ps[k]];
			if (U.Num() == 0 || U.Last() != r) U.Add(r);   // le meme habitant deux fois de suite (foyer = travail) : une fois
		}
	}
	BuildMs = (FPlatformTime::Seconds() - T0) * 1000.0;
}

void FTownPopulation::GetAccess(int32 Place, TArray<FVector2D>& OutVox) const
{
	OutVox.Reset();
	const FTownPlace& P = Places[Place];
	if (P.Field != INDEX_NONE)
	{
		const FSettlementField& F = Fields[P.Field];
		for (const FIntPoint& W : F.Path) OutVox.Add(FVector2D(W.X, W.Y));
		const double Width = F.Strips * FSettlementField::StripWidthM;
		const double At = (P.Strip % F.Strips + 0.5) * FSettlementField::StripWidthM;
		OutVox.Add(F.HeadlandToWorld(F.bGateAtEnd ? Width - 1.0 : 1.0));
		OutVox.Add(F.HeadlandToWorld(At));
	}
	OutVox.Add(FVector2D(P.SpotVox.X, P.SpotVox.Y));
}

int32 FTownPopulation::WorkersOn(int32 Field, int32 Strip) const
{
	if (!PlaceOfStrip.IsValidIndex(Field) || !PlaceOfStrip[Field].IsValidIndex(Strip)) return 0;
	const int32 Place = PlaceOfStrip[Field][Strip];
	return UsersOfPlace.IsValidIndex(Place) ? UsersOfPlace[Place].Num() : 0;
}

uint32 FTownPopulation::ComputeChecksum() const
{
	// Champ par champ (jamais la memoire brute d'une structure : ses octets de remplissage ne sont pas definis).
	TArray<int32> Data;
	Data.Reserve(Places.Num() * 11 + Residents.Num() * 12);
	for (const FTownPlace& P : Places)
	{
		Data.Append({ P.SpotVox.X, P.SpotVox.Y, P.SpotVox.Z, P.BuildingId, P.SiteId, P.bIndoor ? 1 : 0, P.StreetVox.X, P.StreetVox.Y, P.AccessVox, P.Field, P.Strip });
	}
	for (const FTownResident& R : Residents)
	{
		Data.Append({ (int32)R.Seed, R.SiteId, R.Home, R.Work, R.Tavern, R.Church, R.Play, (int32)R.Trade,
			(R.bFemale ? 1 : 0) | (R.bNightShift ? 2 : 0), (int32)R.HeightCm, R.Market, R.Gather });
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
		if (P.Field != INDEX_NONE) return FString::Printf(TEXT("champ %d, lopin %d (%d, %d, %d) vox"), P.Field, P.Strip, P.SpotVox.X, P.SpotVox.Y, P.SpotVox.Z);
		return FString::Printf(TEXT("%s%s (%d, %d, %d) vox"), P.BuildingId ? *FString::Printf(TEXT("bat. %d "), P.BuildingId) : TEXT(""),
			P.bIndoor ? TEXT("dedans") : TEXT("dehors"), P.SpotVox.X, P.SpotVox.Y, P.SpotVox.Z);
	};
	return FString::Printf(TEXT("habitant #%d : %s, %s, %.2f m%s, site #%d | foyer %s | travail %s | taverne %s | eglise %s | jeu %s"),
		ResidentIndex, TradeName(R.Trade), R.bFemale ? TEXT("femme") : TEXT("homme"), R.HeightCm / 100.0,
		R.bNightShift ? TEXT(", de nuit") : TEXT(""), R.SiteId,
		*PlaceText(R.Home), *PlaceText(R.Work), *PlaceText(R.Tavern), *PlaceText(R.Church), *PlaceText(R.Play));
}
