#include "Sim/SimMarket.h"
#include "Sim/SimWorld.h"
#include "Sim/SimCalendar.h"
#include "Sim/SimDailyLife.h"
#include "Sim/SimUtility.h"
#include "Algo/BinarySearch.h"

// =====================================================================
//  Outils prives. Noms prefixes "Mkt" : uniques dans le build unity.
// =====================================================================
namespace
{
	constexpr int32 MktOne = 1000;
	constexpr FSimTime MktMinute = SimTime::Day / 1440;
	constexpr int32 MktUnit = 16;                                // FSimSellerPrice::Expect compte en seiziemes

	int64 MktToday(const FSimWorld& World) { return World.Now / SimTime::Day; }
	int32 MktSeason(const FSimWorld& World, int32 PlusDays = 0) { return FMath::Clamp((SimCalendar::ToDate(World.Now + PlusDays * SimTime::Day).Month - 1) / 3, 0, 3); }
	uint64 MktKey(const FSimSellerPrice& P) { return ((uint64)P.Good.Value << 32) | P.Place.Value; }
	uint64 MktKey(FGoodIndex Good, uint32 Place) { return ((uint64)Good.Value << 32) | Place; }
	bool MktIsBeast(const FSimWorld& World, FGoodIndex Good) { return World.Catalog->Good(Good).WeightG <= 0; }

	// Le chef d'une maison, ou le maitre d'un atelier. La halle n'a que son intendant.
	const FNpcRecord* MktHead(const FSimWorld& World, FLocationId Place)
	{
		const FSimLocation* L = FindLocation(World, Place);
		if (!L || L->Id == World.Eco.Hall) { return nullptr; }
		if (L->Kind == ELocationKind::House) { return World.FindNpc(HouseholdHead(World, Place)); }
		if (L->Kind == ELocationKind::Cart) { const FSimJourney* J = JourneyOfCart(World, Place); return J ? World.FindNpc(J->Npc) : nullptr; }
		const FSimShop* Shop = World.Shops.FindByPredicate([Place](const FSimShop& S) { return S.Place == Place; });
		return Shop && Shop->Owner.IsValid() ? World.FindNpc(Shop->Owner) : nullptr;
	}
	int32 MktTrait(const FSimWorld& World, const FNpcRecord* R, EPersonalityAxis Axis) { return R ? PersonalityAt(World, *R, Axis) : 0; }

	int64 MktBase(const FSimWorld& World, FGoodIndex Good)
	{
		return World.Eco.BasePrice.IsValidIndex(Good.Value) ? FMath::Max<int64>(1, (int64)World.Eco.BasePrice[Good.Value] * World.MarketLevel / MktOne) : 1;
	}

	// Combien de ce bien partirait normalement d'ici la prochaine recolte (grain), ou en un mois (le reste).
	int64 MktHorizon(const FSimWorld& World, const FSimSellerPrice& P)
	{
		const int32 S = MktSeason(World);
		if (World.Eco.CropOf(P.Good) != ECrop::None) { return FMath::Max<int64>(1, (int64)P.Expect[S] * FMath::Max(2, DaysToNewGrain(World.Farm, World.Now) / 7) / MktUnit); }
		return FMath::Max<int64>(1, (int64)P.Expect[S] * 4 / MktUnit);
	}

	void MktReprice(const FSimWorld& World, FSimSellerPrice& P, int32 Stock)
	{
		const FMarketRules& Rules = World.Market;
		int64 Abundance;
		if (P.Place == World.Eco.Hall && World.Eco.CropOf(P.Good) != ECrop::None) { Abundance = GrainPlenty(World); }   // l'intendant compte les bouches
		else
		{
			Abundance = (int64)Stock * MktOne / MktHorizon(World, P);
			// L'inquiet voit la penurie, l'optimiste non.
			const FNpcRecord* Head = MktHead(World, P.Place);
			int32 Bias = FMath::Clamp(MktTrait(World, Head, EPersonalityAxis::Courage) * Rules.CharacterBias / 100, -Rules.CharacterBias, Rules.CharacterBias);
			if (Head && LordOn(World)) { Bias = Bias * (1000 - 6 * LettersOf(World, Head->Identity.Id)) / 1000; }   // phase 10C : qui sait compter se trompe moins
			Abundance = Abundance * (MktOne + Bias) / MktOne;
		}
		Abundance = FMath::Clamp<int64>(Abundance, Rules.AbundanceMin, Rules.AbundanceMax);
		P.Price = (int32)FMath::Max<int64>(1, MktBase(World, P.Good) * (1000000 / Abundance) / MktOne * P.Adjust / MktOne);
		if (const FNpcRecord* Member = World.Groups.Num() > 0 ? MktHead(World, P.Place) : nullptr) { P.Price = FMath::Max(P.Price, (int32)((int64)MktBase(World, P.Good) * GuildFloorPerMille(World, *Member) / MktOne)); }   // phase 11C : le prix que la guilde a fixe
		if (const FSimPlayerShop* Owned = FindPlayerShop(World, P.Place)) { P.Price = FMath::Max(1, (int32)((int64)P.Price * Owned->PricePerMille / MktOne)); }   // phase 10E : la consigne de son maitre
		if (World.Domain.Choice == (uint8)EAlmsChoice::Cheap && P.Place == World.Eco.Hall && World.Eco.CropOf(P.Good) != ECrop::None) { P.Price = FMath::Max(1, P.Price * World.Lord.CheapPerMille / MktOne); }   // phase 10C
	}

	// Ce qu'il lui faut de CET acheteur : l'ami paie moins, l'ennemi plus.
	int32 MktSellerLimit(const FSimWorld& World, const FSimSellerPrice& P, const FNpcRecord* Seller, const FNpcRecord* Buyer)
	{
		int32 Bend = 0;
		if (Seller && Buyer && Seller != Buyer) { Bend = -FMath::Clamp(GetOpinion(World, Seller->Identity.Id, Buyer->Identity.Id, World.Now), -100, 100) * 2; }   // 50 pour mille par tranche de 25
		return FMath::Max(1, (int32)((int64)P.Price * (MktOne + Bend) / MktOne));
	}

	int32 MktYield(const FSimWorld& World, const FNpcRecord* R, int32 Need)
	{
		// Le patient et le colerique cedent peu, le presse beaucoup.
		const int32 Letters = R && LordOn(World) ? LettersOf(World, R->Identity.Id) / 2 : 0;   // phase 10C : il marchande mieux
		return FMath::Clamp(330 - Letters + Need * 3 / 10 - MktTrait(World, R, EPersonalityAxis::Discipline) - FMath::Max(0, MktTrait(World, R, EPersonalityAxis::Aggressiveness)) / 2, 250, 600);
	}

	int32 MktCount(const TArray<FSimStockLine>& Stock, FGoodIndex Good)
	{
		int32 N = 0;
		for (const FSimStockLine& L : Stock) { N += L.GoodIndex == Good ? L.Quantity : 0; }
		return N;
	}
	// Un etal n'est pas un lieu. On lui prete un le temps du deplacement : SimStock::Move reste le seul chemin des biens.
	int32 MktMove(FSimWorld& World, TArray<FSimStockLine>& From, TArray<FSimStockLine>& To, FGoodIndex Good, int32 Quantity)
	{
		if (&From == &To || Quantity <= 0) { return 0; }
		FSimLocation A, B;
		Swap(A.Stock, From);
		Swap(B.Stock, To);
		const int32 Moved = SimStock::Move(World, A, B, Good, Quantity);
		Swap(A.Stock, From);
		Swap(B.Stock, To);
		return Moved;
	}
	int32 MktStallAt(const FSimWorld& World, FLocationId Place) { return World.Stalls.IndexOfByPredicate([Place](const FSimStall& S) { return S.Place == Place; }); }
	bool MktStallOpen(const FSimWorld& World, const FSimStall& S) { return S.Day == (int32)MktToday(World); }

	struct FMktSpot { int32 Seller = INDEX_NONE; int32 Stall = INDEX_NONE; int32 Have = 0; };
	using FMktSpots = TArray<FMktSpot, TInlineAllocator<8>>;

	// Les vendeurs qu'il regarde. Il passe devant seize etals au plus, en partant de chez lui ; il en retient quatre :
	// celui qu'il estime le plus, le plus proche, et les moins chers. L'intendant du domaine est toujours la.
	void MktLook(const FSimWorld& World, FLocationId Buyer, FGoodIndex Good, bool bStalls, FMktSpots& Out, FLocationId Only = FLocationId())
	{
		const int32 First = Algo::LowerBoundBy(World.Sellers, MktKey(Good, 0), [](const FSimSellerPrice& P) { return MktKey(P); });
		const int32 Last = Algo::LowerBoundBy(World.Sellers, MktKey(Good, MAX_uint32), [](const FSimSellerPrice& P) { return MktKey(P); });
		const int32 N = Last - First;
		if (N <= 0) { return; }
		const int32 Start = Algo::LowerBoundBy(World.Sellers, MktKey(Good, Buyer.Value), [](const FSimSellerPrice& P) { return MktKey(P); }) - First
			+ (int32)((MktToday(World) / 7 * World.Market.Look) % N);   // d'autres maisons chaque semaine : sinon l'atelier vide toujours les memes
		auto Look = [&](int32 i)
		{
			const FSimSellerPrice& P = World.Sellers[i];
			if (P.Place == Buyer) { return; }
			FMktSpot Spot;
			Spot.Seller = i;
			if (bStalls && P.Place != World.Eco.Hall && !MktIsBeast(World, Good))
			{
				Spot.Stall = MktStallAt(World, P.Place);
				if (Spot.Stall == INDEX_NONE || !MktStallOpen(World, World.Stalls[Spot.Stall])) { return; }
				Spot.Have = MktCount(World.Stalls[Spot.Stall].Stock, Good);
			}
			else
			{
				const FSimLocation* L = FindLocation(World, P.Place);
				Spot.Have = P.Offer > 0 && L ? FMath::Min(P.Offer, SimStock::Count(*L, Good)) : 0;
			}
			Out.Add(Spot);
		};
		if (Only.IsValid())                                       // il est venu chez celui-la
		{
			if (const int32 At = FindSeller(World, Only, Good); At != INDEX_NONE) { Look(At); }
			return;
		}
		const int32 Hall = Algo::BinarySearchBy(World.Sellers, MktKey(Good, World.Eco.Hall.Value), [](const FSimSellerPrice& P) { return MktKey(P); });
		if (Hall != INDEX_NONE) { Look(Hall); }
		for (int32 k = 0; k < N && k < World.Market.Look; ++k)
		{
			const int32 i = First + (Start + k) % N;
			if (i != Hall) { Look(i); }
		}
		Out.StableSort([&World](const FMktSpot& A, const FMktSpot& B)
		{
			if ((A.Have > 0) != (B.Have > 0)) { return A.Have > 0; }
			return World.Sellers[A.Seller].Price < World.Sellers[B.Seller].Price;
		});
		if (Out.Num() > World.Market.Stalls) { Out.SetNum(World.Market.Stalls); }
	}

	// Ce que l'on peut donner a ce vendeur en echange, et ce que cela vaut pour chacun des deux. Trois biens au plus.
	void MktBarterGoods(const FSimWorld& World, const FSimLocation& To, const FSimSellerPrice& P, const FSimLocation& From, bool bStalls, FGoodIndex Not, TArray<FBarterGood, TInlineAllocator<8>>& Out)
	{
		const int32 Mine = bStalls ? MktStallAt(World, To.Id) : INDEX_NONE;
		if (bStalls && Mine == INDEX_NONE) { return; }
		FSimWants Wants;
		if (From.Id != World.Eco.Hall)
		{
			if (From.Kind == ELocationKind::Workplace) { ShopWants(World, From, Wants); }
			// L'artisan mange aussi : ce qui manque chez lui l'interesse.
			const FNpcRecord* Head = MktHead(World, From.Id);
			const FSimLocation* Home = From.Kind == ELocationKind::House ? &From : Head ? FindLocation(World, Head->State.Home) : nullptr;
			if (Home) { HomeWants(World, *Home, CountHomeFood(World, *Home), Wants); }
		}
		for (int32 i = 0; i < World.Eco.HomeSells.Num() + World.Catalog->Goods.Num(); ++i)
		{
			// Une maison ne vend que quelques biens. Un atelier offre ce qu'il fait.
			if (To.Kind == ELocationKind::House && i >= World.Eco.HomeSells.Num()) { break; }
			if (To.Kind != ELocationKind::House && i < World.Eco.HomeSells.Num()) { continue; }
			const FGoodIndex Good = i < World.Eco.HomeSells.Num() ? World.Eco.HomeSells[i] : FGoodIndex::Make(i - World.Eco.HomeSells.Num());
			const int32 At = FindSeller(World, To.Id, Good);
			if (At == INDEX_NONE || Good == Not || MktIsBeast(World, Good)) { continue; }
			FBarterGood B;
			B.Good = Good;
			B.Max = bStalls ? MktCount(World.Stalls[Mine].Stock, Good) : FMath::Min(World.Sellers[At].Offer, SimStock::Count(To, Good));
			if (B.Max <= 0) { continue; }
			const bool bCrop = World.Eco.CropOf(Good) != ECrop::None;
			B.ToBuyer = World.Sellers[At].Price;
			B.ToSeller = GoingPrice(World, Good) * World.Market.NeedMin / MktOne;   // il n'en veut pas : il le revendra, mal
			if (P.Place == World.Eco.Hall)
			{
				if (!bCrop && Good != World.Eco.Wood) { continue; }
				B.ToSeller = HallQuote(World, Good, B.Max / 2) * (MktOne - World.Economy.HallMarginPerMille) / MktOne;
			}
			for (const FSimWant& W : Wants)
			{
				if (W.Good.IsValid() ? W.Good != Good : !bCrop) { continue; }
				B.ToSeller = BuyerLimit(World, Good, W.Urgency);
				B.Max = FMath::Min(B.Max, W.Quantity);
				break;
			}
			if (B.Max > 0 && B.ToSeller > 0) { Out.Add(B); }
		}
		// Ce qui manque le plus a l'un et le moins a l'autre, d'abord.
		Out.StableSort([](const FBarterGood& A, const FBarterGood& B) { return A.ToSeller * B.ToBuyer > B.ToSeller * A.ToBuyer; });
		if (Out.Num() > 3) { Out.SetNum(3); }
	}

	// Donner du ble contre un habit. Renvoie les grammes emportes, 0 si l'un des deux n'y gagne pas.
	int32 MktBarter(FSimWorld& World, FSimLocation& To, FSimLocation& From, const FNpcRecord* Buyer, const FMktSpot& Spot, FGoodIndex Good, int32 Quantity, int32 S, int64 Value, int32 RoomG, bool bStalls, TArray<FSimStockLine>* Basket)
	{
		FSimSellerPrice& P = World.Sellers[Spot.Seller];
		if (MktIsBeast(World, Good)) { return 0; }
		TArray<FBarterGood, TInlineAllocator<8>> Goods;
		MktBarterGoods(World, To, P, From, bStalls, Good, Goods);
		if (Goods.Num() == 0) { return 0; }
		const int32 Better = Spot.Stall == INDEX_NONE ? (int32)QualityPricePerMille(World, From, Good, 1) : MktOne;
		FBarter B;
		int32 Q = Quantity;
		for (int32 Try = 0; Try < 4 && Q > 0; ++Try, Q /= 2)        // pas de quoi tout prendre : la moitie, puis le quart
		{
			B = BarterOver(World.Market, (int64)Q * S * Better / MktOne, Q * Value * Better / MktOne, To.Money, Goods);
			if (B.bDeal) { break; }
		}
		if (!B.bDeal) { return 0; }
		int64 Load = 0;                                              // il doit pouvoir le porter jusque-la
		for (int32 i = 0; i < Goods.Num(); ++i) { Load += (int64)B.Quantity[i] * World.Catalog->Good(Goods[i].Good).WeightG; }
		if (!bStalls && Load > RoomG) { return 0; }

		TArray<FSimStockLine>& Shelf = Spot.Stall != INDEX_NONE ? World.Stalls[Spot.Stall].Stock : From.Stock;
		const int32 Moved = Spot.Stall == INDEX_NONE && !Basket ? SimStock::Move(World, From, To, Good, Q) : MktMove(World, Shelf, Basket ? *Basket : To.Stock, Good, Q);
		const bool bTell = World.MarketStats.BarterStory.IsEmpty() && Buyer;
		if (bTell) { World.MarketStats.BarterStory = FString::Printf(TEXT("%u, de la maison %u, prend %d %s (le vendeur en veut %lld, cela vaut %lld pour lui) et donne"), Buyer->Identity.Id.Value, To.Id.Value, Moved, *World.Catalog->Good(Good).Id.ToString(), (long long)Q * S, (long long)(Q * Value)); }
		const int32 Mine = bStalls ? MktStallAt(World, To.Id) : INDEX_NONE;
		for (int32 i = 0; i < Goods.Num(); ++i)
		{
			if (B.Quantity[i] <= 0) { continue; }
			const FGoodIndex Pay = Goods[i].Good;
			TArray<FSimStockLine>& Into = Spot.Stall != INDEX_NONE ? World.Stalls[Spot.Stall].Basket : From.Stock;
			const int32 Given = Mine != INDEX_NONE ? MktMove(World, World.Stalls[Mine].Stock, Into, Pay, B.Quantity[i]) : SimStock::Move(World, To, From, Pay, B.Quantity[i]);
			if (const int32 At = FindSeller(World, To.Id, Pay); At != INDEX_NONE)
			{
				FSimSellerPrice& Own = World.Sellers[At];
				Own.Sold = (uint16)FMath::Min<int32>(MAX_uint16, Own.Sold + Given);
				if (!bStalls) { Own.Offer = FMath::Max(0, Own.Offer - Given); }
			}
			if (bTell) { World.MarketStats.BarterStory += FString::Printf(TEXT(" %d %s (%lld pour lui, %lld pour le vendeur)"), Given, *World.Catalog->Good(Pay).Id.ToString(), (long long)(Given * Goods[i].ToBuyer), (long long)(Given * Goods[i].ToSeller)); }
		}
		PayMoney(To, From, B.Coins);
		if (bTell) { World.MarketStats.BarterStory += FString::Printf(TEXT(" et %lld deniers"), (long long)B.Coins); }
		P.Sold = (uint16)FMath::Min<int32>(MAX_uint16, P.Sold + Moved);
		if (Spot.Stall == INDEX_NONE) { P.Offer = FMath::Max(0, P.Offer - Moved); }
		++World.MarketStats.Barters;
		World.MarketStats.BarterCoins += B.Coins;
		return Moved * World.Catalog->Good(Good).WeightG;
	}

	// Une affaire : il parle, il paie, il emporte. Renvoie les grammes.
	int32 MktDeal(FSimWorld& World, FSimLocation& To, const FNpcRecord* Buyer, const FMktSpot& Spot, const FSimWant& Want, FGoodIndex Good, int32 Quantity, int32 Mouths, int32 RoomG, bool bStalls, TArray<FSimStockLine>* Basket)
	{
		const FMarketRules& Rules = World.Market;
		FMarketStats& Stats = World.MarketStats;
		FSimSellerPrice& P = World.Sellers[Spot.Seller];
		FSimLocation* From = SimStock::Find(World, P.Place);
		const int32 WeightG = World.Catalog->Good(Good).WeightG;
		int32 Q = FMath::Min(Quantity, Spot.Have);
		if (WeightG > 0) { Q = FMath::Min(Q, RoomG / WeightG); }
		if (!From || Q <= 0) { return 0; }

		const FNpcRecord* Seller = MktHead(World, P.Place);
		if (Seller && Buyer && GetOpinion(World, Seller->Identity.Id, Buyer->Identity.Id, World.Now) <= Rules.RefuseOpinion) { ++Stats.RefusedEnemy; return 0; }
		int64 Purse = To.Money;
		const int32 S = MktSellerLimit(World, P, Seller, Buyer);
		const int64 Value = BuyerLimit(World, Good, Want.Urgency);
		// Entre voisins, on propose d'abord des biens. Au marche, d'abord de l'argent, s'il en a.
		if (Rules.bBarter && Value >= S && ((!bStalls && P.Place != World.Eco.Hall) || Purse < (int64)Q * S))
		{
			const int32 Grams = MktBarter(World, To, *From, Buyer, Spot, Good, Q, S, Value, RoomG, bStalls, Basket);
			if (Grams > 0) { return Grams; }
		}
		if (Want.bCredit && Purse < Q * Value) { Purse += CreditLeft(World, To, Mouths); }
		const int32 L = (int32)FMath::Min3<int64>(Value, Purse, MAX_int32 / 4);   // au moins une unite
		if (L < S) { ++Stats.Failed; return 0; }

		int64 Unit;
		FHaggle H;
		if ((int64)Q * S * MktOne < (int64)Rules.SmallDeal * World.MarketLevel) { Unit = ((int64)S + L) / 2; ++Stats.Small; }
		else
		{
			++Stats.Haggles;
			const int32 Room = Spot.Have > 2 * Q ? 500 : 200;                      // il ne veut pas rentrer charge
			H = HaggleOver(Rules, S, L, MktYield(World, Seller, Room), MktYield(World, Buyer, Want.Urgency));
			if (!H.bDeal) { ++Stats.Failed; return 0; }
			++Stats.Agreed;
			Unit = H.Price;
			if (L > S) { Stats.ShareSum += (Unit - S) * MktOne / (L - S); }
		}
		// Une bonne faux vaut plus cher qu'une mauvaise.
		const int64 FullUnit = Unit;
		{
			FSimLocation Shelf;                                      // l'etal n'est pas un lieu : on lui en prete un pour regarder
			TArray<FSimStockLine>& Lines = Spot.Stall != INDEX_NONE ? World.Stalls[Spot.Stall].Stock : From->Stock;
			Swap(Shelf.Stock, Lines);
			Unit = FMath::Max<int64>(1, Unit * QualityPricePerMille(World, Shelf, Good, Q) / MktOne);
			Swap(Shelf.Stock, Lines);
		}
		Q = (int32)FMath::Min<int64>(Q, Purse / Unit);
		if (Q <= 0) { return 0; }
		if (To.Money < Q * Unit)
		{
			DomainLend(World, To.Id, Q * Unit - To.Money);
			Q = (int32)FMath::Min<int64>(Q, FMath::Max<int64>(0, To.Money) / Unit);
			if (Q <= 0) { return 0; }
		}
		// Phase 10B : et s'il trompait ?
		FFraudTry Fraud;
		if (Seller && Buyer && (int64)Q * Unit * MktOne > (int64)Rules.SmallDeal * World.MarketLevel)
		{
			Fraud = TryFraud(World, Seller->Identity.Id, Buyer->Identity.Id, To.Id, Good, Q, Unit, FullUnit, To.Money);
			if (Fraud.bCaught) { ++Stats.Failed; return 0; }
			if (Fraud.Unit > 0) { Unit = Fraud.Unit; }
			NoteBought(World, To.Id, Good, Seller->Identity.Id);
		}
		const int32 Short = FMath::Clamp(Fraud.Short, 0, Q - 1);     // il paie Q, il emporte moins : le reste n'a pas quitte le vendeur
		if (H.Rounds > 1 && Stats.Story.IsEmpty() && Seller && Buyer)
		{
			Stats.Story = FString::Printf(TEXT("%u achete %d %s a %u. Le vendeur n'ira pas sous %d, l'acheteur pas au-dessus de %d. "), Buyer->Identity.Id.Value, Q, *World.Catalog->Good(Good).Id.ToString(), Seller->Identity.Id.Value, S, L);
			for (int32 k = 0; k < H.Rounds; ++k) { Stats.Story += FString::Printf(TEXT("Tour %d : il demande %d, l'autre offre %d. "), k + 1, H.Ask[k], H.Bid[k]); }
			Stats.Story += FString::Printf(TEXT("Accord a %d."), H.Price);
		}
		// Une bete marche jusqu'a sa nouvelle maison : sa fiche la suit. Le reste va dans le panier.
		Q = (Spot.Stall == INDEX_NONE && !Basket) || MktIsBeast(World, Good) ? SimStock::Move(World, *From, To, Good, Q - Short)
			: MktMove(World, Spot.Stall != INDEX_NONE ? World.Stalls[Spot.Stall].Stock : From->Stock, Basket ? *Basket : To.Stock, Good, Q - Short);
		Q += Q > 0 ? Short : 0;
		PayMoney(To, *From, Q * Unit);
		if (Spot.Stall != INDEX_NONE) { LordTax(World, *From, ETaxKind::Market, Q * Unit); }   // phase 10C : la place est au seigneur
		P.Sold = (uint16)FMath::Min<int32>(MAX_uint16, P.Sold + Q);
		if (Spot.Stall == INDEX_NONE) { P.Offer = FMath::Max(0, P.Offer - Q); ++Stats.AtDoor; } else { ++Stats.AtMarket; }
		++Stats.Sales;
		Stats.SalesMoney += Q * Unit;
		PlayerShopSold(World, P.Place, Q * Unit);

		const int64 Going = GoingPrice(World, Good);
		if (Seller && Buyer && Q * Unit * MktOne > (int64)Rules.SmallDeal * World.MarketLevel)
		{
			const FNpcId SellerId = Seller->Identity.Id, BuyerId = Buyer->Identity.Id;
			if (Unit * MktOne >= Going * Rules.DearPerMille)
			{
				++Stats.Dear;
				MergeOpinion(World, BuyerId, SellerId, EOpinionReason::GoodDeal, -4, 20, SimTime::Year);
				WitnessFact(World, BuyerId, EFactType::DearSeller, SellerId, BuyerId.Value);
			}
			else if (Unit * 10 <= Going * 8) { MergeOpinion(World, BuyerId, SellerId, EOpinionReason::GoodDeal, 2, 10, SimTime::Year); }
		}
		return Q * WeightG;
	}

	// Il cherche un bien : le meilleur des quatre, puis le suivant s'ils ne s'entendent pas.
	int32 MktBuy(FSimWorld& World, FSimLocation& To, const FNpcRecord* Buyer, const FSimWant& Want, FGoodIndex Good, int32 Quantity, int32 Mouths, int32 RoomG, bool bStalls, FLocationId Only, TArray<FSimStockLine>* Basket)
	{
		FMktSpots Spots;
		MktLook(World, To.Id, Good, bStalls, Spots, Only);
		const int32 WeightG = FMath::Max(1, World.Catalog->Good(Good).WeightG);
		int32 Grams = 0, Left = Quantity;
		for (const FMktSpot& Spot : Spots)
		{
			if (Left <= 0 || Grams >= RoomG) { break; }
			if (Spot.Have <= 0) { continue; }
			const int32 G = MktDeal(World, To, Buyer, Spot, Want, Good, Left, Mouths, RoomG - Grams, bStalls, Basket);
			Grams += G;
			Left -= G / WeightG;
			if (MktIsBeast(World, Good)) { break; }                // une bete a la fois
		}
		// On lui en a demande, il n'en avait pas : il s'en souviendra en decidant quoi fabriquer.
		if (Left == Quantity && (Spots.Num() == 0 || Spots[0].Have <= 0))
		{
			++World.MarketStats.NoStock;
			const int32 First = Algo::LowerBoundBy(World.Sellers, MktKey(Good, 0), [](const FSimSellerPrice& P) { return MktKey(P); });
			const int32 Last = Algo::LowerBoundBy(World.Sellers, MktKey(Good, MAX_uint32), [](const FSimSellerPrice& P) { return MktKey(P); });
			for (int32 k = 0, N = Last - First; k < N; ++k)          // a l'un de ceux qui en font, chacun son tour
			{
				FSimSellerPrice& P = World.Sellers[First + (int32)((To.Id.Value + k) % N)];
				if (P.Place == World.Eco.Hall || P.Place == To.Id) { continue; }
				P.Refused = (uint16)FMath::Min<int32>(MAX_uint16, P.Refused + FMath::Min(Quantity, 1000));
				if (Buyer) { PlaceOrder(World, To, *Buyer, First + (int32)((To.Id.Value + k) % N), Quantity, Want.Urgency); }
				break;
			}
		}
		return Grams;
	}

	// Tout ce qu'il voulait, le plus presse d'abord.
	int32 MktBuyAll(FSimWorld& World, FSimLocation& To, const FNpcRecord* Buyer, int32 RoomG, bool bStalls, FLocationId Only, TArray<FSimStockLine>* Basket)
	{
		FSimWants Wants;
		int32 Mouths = 0;
		if (To.Kind == ELocationKind::House)
		{
			const FHomeFood Food = CountHomeFood(World, To);
			Mouths = Food.Mouths;
			HomeWants(World, To, Food, Wants);
		}
		else { ShopWants(World, To, Wants); }
		// Ce qui est lourd vient apres ce qui est leger : sinon le bois remplit la charrette, et l'on rentre toujours sans le pot.
		auto Order1 = [&World](const FSimWant& W) { return W.Urgency < 800 && (!W.Good.IsValid() || W.Good == World.Eco.Wood || W.Good == World.Eco.Hay || World.Eco.CropOf(W.Good) != ECrop::None) ? W.Urgency - 1000 : W.Urgency; };
		if (To.Kind == ELocationKind::House) { Wants.StableSort([&Order1](const FSimWant& A, const FSimWant& B) { return Order1(A) > Order1(B); }); }
		else { Wants.StableSort([](const FSimWant& A, const FSimWant& B) { return A.Urgency > B.Urgency; }); }
		int32 Room = RoomG;
		for (const FSimWant& W : Wants)
		{
			if (Room <= 0) { break; }
			if (W.Good.IsValid() && World.Orders.Num() > 0 && To.Kind == ELocationKind::House && HasOrder(World, To.Id, W.Good)) { continue; }   // commande : il attend
			if (W.Good.IsValid()) { Room -= MktBuy(World, To, Buyer, W, W.Good, W.Quantity, Mouths, Room, bStalls, Only, Basket); continue; }
			// De quoi manger : le grain le moins cher d'abord.
			TArray<TPair<int32, int32>, TInlineAllocator<4>> Order;
			for (int32 c = 1; c < (int32)ECrop::Count; ++c)
			{
				const FMarketFind F = MarketFind(World, To.Id, World.Eco.Crop[c], bStalls);
				if (F.Offer > 0) { Order.Emplace(F.Ask, c); }
			}
			Order.Sort([](const TPair<int32, int32>& A, const TPair<int32, int32>& B) { return A.Key != B.Key ? A.Key < B.Key : A.Value < B.Value; });
			int32 Kg = W.Quantity;
			for (const TPair<int32, int32>& O : Order)
			{
				if (Kg <= 0 || Room <= 0) { break; }
				const int32 G = MktBuy(World, To, Buyer, W, World.Eco.Crop[O.Value], Kg, Mouths, Room, bStalls, Only, Basket);
				Kg -= G / 1000;
				Room -= G;
			}
		}
		return RoomG - Room;
	}
}

// =====================================================================
//  Les regles pures
// =====================================================================
FHaggle HaggleOver(const FMarketRules& Rules, int32 S, int32 L, int32 SellerYields, int32 BuyerYields)
{
	FHaggle H;
	int64 D = (int64)S * Rules.AskPerMille / MktOne;               // il demande plus que ce qu'il lui faut
	int64 P = (int64)L * Rules.BidPerMille / MktOne;               // l'autre offre moins que ce qu'il donnerait
	const int32 Rounds = FMath::Clamp(Rules.Rounds, 1, 4);
	for (int32 k = 0; k < Rounds; ++k)
	{
		const bool bLast = k + 1 == Rounds;
		H.Rounds = k + 1;
		H.Ask[k] = (int32)D;
		H.Bid[k] = (int32)P;
		if (P >= D || D * MktOne <= (int64)L * 850 || (bLast && D <= L)) { H.bDeal = true; H.Price = (int32)D; return H; }
		P = FMath::Min<int64>(L, P + (FMath::Min<int64>(L, D) - P) * BuyerYields / MktOne);
		H.Bid[k] = (int32)P;
		if (P >= S && (bLast || P * MktOne >= D * 950)) { H.bDeal = true; H.Price = (int32)P; return H; }
		D = FMath::Max<int64>(S, D - (D - FMath::Max<int64>(S, P)) * SellerYields / MktOne);
	}
	return H;
}

FBarter BarterOver(const FMarketRules& Rules, int64 Least, int64 Worth, int64 Purse, TConstArrayView<FBarterGood> Goods)
{
	FBarter Out;
	const int64 Min = FMath::DivideAndRoundUp<int64>(Least * (MktOne + Rules.BarterGain), MktOne);
	// Au milieu si l'on peut, sinon au plus juste.
	for (const int64 Target : { FMath::Max(Min, (Least + Worth) / 2), Min })
	{
		FBarter B;
		int64 Left = Target, Cost = 0;
		for (int32 i = 0; i < FMath::Min(3, Goods.Num()) && Left > 0; ++i)
		{
			if (Goods[i].ToSeller <= 0) { continue; }
			B.Quantity[i] = (int32)FMath::Min<int64>(Goods[i].Max, FMath::DivideAndRoundUp<int64>(Left, Goods[i].ToSeller));
			Left -= B.Quantity[i] * Goods[i].ToSeller;
			Cost += B.Quantity[i] * Goods[i].ToBuyer;
		}
		B.Coins = FMath::Max<int64>(0, Left);
		Cost += B.Coins;
		if (B.Coins <= FMath::Max<int64>(0, Purse) && Cost * (MktOne + Rules.BarterGain) <= Worth * MktOne) { B.bDeal = true; return B; }
	}
	return Out;
}

bool MarketOn(const FSimWorld& World) { return World.Market.bEnabled && World.Market.bStalls && CraftOn(World) && World.bDailyLifeEnabled && World.Eco.IsReady(); }
bool HiresOn(const FSimWorld& World) { return MarketOn(World) && World.Market.bHire; }
bool IsRestDay(const FSimWorld& World, int64 Day) { return Day % 7 == World.Market.RestDay; }
bool IsMarketDay(const FSimWorld& World, int64 Day)
{
	if (!MarketOn(World) || IsRestDay(World, Day)) { return false; }
	if (Day % 7 == World.Market.MarketDay) { return true; }
	const FSimDate Date = SimCalendar::ToDate(Day * SimTime::Day);
	return (Date.Month == World.Market.FairMonths[0] && Date.DayOfMonth <= 7) || (Date.Month == World.Market.FairMonths[1] && Date.DayOfMonth > 23);
}

void RebuildBasePrices(FSimWorld& World)
{
	const FSimCatalog* Cat = World.Catalog.Get();
	TArray<int64>& Base = World.Eco.BasePrice;
	Base.Reset();
	if (!Cat) { return; }
	const int32 N = Cat->Goods.Num();
	Base.SetNumZeroed(N);
	for (int32 g = 0; g < N; ++g)
	{
		const int64 Ref = (int64)Cat->Goods[g].ReferenceValue * World.Economy.DeniersPerValue;
		const bool bCrop = World.Eco.CropOf(FGoodIndex::Make(g)) != ECrop::None;
		Base[g] = FMath::Max<int64>(1, Ref * (bCrop ? World.Economy.GrainValuePerMille : World.Eco.HallValue.IsValidIndex(g) ? World.Eco.HallValue[g] : MktOne) / MktOne);
	}
	// Un objet vaut ce qu'il coute : matieres + temps, plus une marge. Quelques passes : le fer avant la faux.
	for (int32 Pass = 0; Pass < 6; ++Pass)
	{
		TArray<int64> Next = Base;
		TArray<bool> Seen;
		Seen.SetNumZeroed(N);
		for (int32 j = 0; j < Cat->Jobs.Num(); ++j)
		{
			if (Cat->Jobs[j].Id == FName(TEXT("Foyer")) || Cat->Jobs[j].Id == FName(TEXT("Farmer"))) { continue; }
			for (const FRecipeIndex RI : Cat->Jobs[j].Recipes)
			{
				const FSimRecipeDef& R = Cat->Recipe(RI);
				if (R.Outputs.Num() == 0) { continue; }
				int64 Cost = (int64)World.Economy.TownWagePerDay * R.DurationMinutes / 600;
				for (const FSimQuantity& In : R.Inputs) { Cost += (int64)In.Quantity * Base[In.Good.Value]; }
				int64 Worth = 0;                                     // deux produits : chacun prend sa part du cout
				for (const FSimQuantity& Out : R.Outputs) { Worth += (int64)Out.Quantity * Base[Out.Good.Value]; }
				for (const FSimQuantity& Out : R.Outputs)
				{
					const int64 One = FMath::Max<int64>(1, Cost * (MktOne + World.Market.LaborMargin) / MktOne * Base[Out.Good.Value] / FMath::Max<int64>(1, Worth));
					Next[Out.Good.Value] = Seen[Out.Good.Value] ? FMath::Min(Next[Out.Good.Value], One) : One;   // la recette la moins chere
					Seen[Out.Good.Value] = true;
				}
			}
		}
		Base = MoveTemp(Next);
	}
}

int64 GoingPrice(const FSimWorld& World, FGoodIndex Good)
{
	if (!Good.IsValid()) { return 0; }
	return World.Going.IsValidIndex(Good.Value) && World.Going[Good.Value] > 0 ? World.Going[Good.Value] : MktBase(World, Good);
}

// Ce que vaut le bien pour lui : le prix ordinaire, fois son besoin. 850 sans envie, 2850 quand il lui en faut demain.
int64 BuyerLimit(const FSimWorld& World, FGoodIndex Good, int32 Urgency)
{
	const int64 Need = 850 + (int64)Urgency * Urgency * 2 / MktOne;
	// Un objet lui rend le meme service quel que soit le prix du jour : la moitie de son estimation reste ce qu'il coute a faire.
	// Sans cela, un vendeur seul fixe a la fois son prix et ce que l'on croit normal, et l'affaire ne se fait jamais.
	const int64 Going = GoingPrice(World, Good);
	const int64 Normal = World.Eco.CropOf(Good) != ECrop::None ? Going : (Going + MktBase(World, Good)) / 2;
	return FMath::Max<int64>(1, Normal * Need / MktOne);
}

int32 FindSeller(const FSimWorld& World, FLocationId Place, FGoodIndex Good)
{
	return Good.IsValid() ? Algo::BinarySearchBy(World.Sellers, MktKey(Good, Place.Value), [](const FSimSellerPrice& P) { return MktKey(P); }) : INDEX_NONE;
}

FMarketFind MarketFind(const FSimWorld& World, FLocationId Buyer, FGoodIndex Good, bool bStalls)
{
	FMarketFind F;
	if (!Good.IsValid()) { return F; }
	FMktSpots Spots;
	MktLook(World, Buyer, Good, bStalls, Spots);
	if (Spots.Num() == 0 || Spots[0].Have <= 0) { return F; }
	F.Place = World.Sellers[Spots[0].Seller].Place;
	F.Ask = World.Sellers[Spots[0].Seller].Price;
	for (const FMktSpot& S : Spots) { F.Offer += S.Have; }
	return F;
}

// =====================================================================
//  Quoi fabriquer
// =====================================================================
int32 ShopFillPerMille(const FSimWorld& World, const FSimLocation& Shop, const FSimJobCatalogDef& Job, const FSimRecipeDef& Recipe)
{
	int32 Fill = MktOne * 4;
	for (const FSimQuantity& Out : Recipe.Outputs)
	{
		const int32 Have = SimStock::Count(Shop, Out.Good);
		// Pour ses propres travaux : le fer de ses faux, les planches de ses tonneaux.
		int32 Own = 0;
		for (const FRecipeIndex RI : Job.Recipes)
		{
			for (const FSimQuantity& In : World.Catalog->Recipe(RI).Inputs) { if (In.Good == Out.Good) { Own = FMath::Max(Own, In.Quantity * 3); } }
		}
		const int32 At = FindSeller(World, Shop.Id, Out.Good);
		int64 Want = Own;
		// Quatre semaines de ventes. Il connait le pic des faux avant la moisson UN AN apres l'avoir vecu.
		if (At != INDEX_NONE) { Want += FMath::DivideAndRoundUp<int64>((int64)FMath::Max(World.Sellers[At].Expect[MktSeason(World)], World.Sellers[At].Expect[MktSeason(World, 28)]) * 4, MktUnit); }
		// Jamais vendu ici : il en fait un, pour voir. Mais pas une epee ni une armure, que personne au village n'a jamais demandees.
		else if (World.Eco.HallTarget.IsValidIndex(Out.Good.Value) && World.Eco.HallTarget[Out.Good.Value] > 0) { Want += FMath::Max(1, Out.Quantity); }
		if (World.Orders.Num() > 0) { Want += OrdersFor(World, Shop.Id, Out.Good); }
		if (Want <= 0) { continue; }
		Fill = FMath::Min<int32>(Fill, (int32)FMath::Min<int64>(MktOne * 4, (int64)Have * MktOne / FMath::Max<int64>(1, Want)));
	}
	return Fill;
}

// =====================================================================
//  Aller au marche
// =====================================================================
void AddMarketOptions(const FSimWorld& World, const FNpcRecord& R, const FHomeFood& Food, FActivityOptions& Options)
{
	const FMarketRules& Rules = World.Market;
	const int32 Minute = (int32)((World.Now % SimTime::Day) / MktMinute);
	if (Minute < Rules.LeaveFromMinute || Minute > Rules.LeaveToMinute || !IsMarketDay(World, MktToday(World))) { return; }
	const int32 Age = R.GetAgeYears(World.Now);
	if (Age < Rules.MinAge || Age > 70) { return; }

	// Pour l'atelier d'abord, s'il y a de quoi vendre ; sinon pour la maison. Une seule personne chacun.
	FLocationId Place;
	int32 Pull = 0;
	auto Consider = [&](const FSimLocation* L, const FSimWants& Wants)
	{
		if (!L || L->Errands > 0 || MktStallAt(World, L->Id) != INDEX_NONE) { return; }
		int32 Best = 0;
		for (const FSimWant& W : Wants) { Best = FMath::Max(Best, W.Urgency); }
		int64 Goods = 0;
		for (const FGoodIndex Good : World.Eco.HomeSells) { if (const int32 At = FindSeller(World, L->Id, Good); At != INDEX_NONE) { Goods += (int64)World.Sellers[At].Offer * World.Sellers[At].Price; } }
		if (L->Kind == ELocationKind::Workplace) { for (const FSimStockLine& Line : L->Stock) { if (const int32 At = FindSeller(World, L->Id, Line.GoodIndex); At != INDEX_NONE) { Goods += (int64)World.Sellers[At].Offer * World.Sellers[At].Price; } } }
		// Deux jours de salaire a vendre : cela vaut la matinee. Il lui faut aussi de l'argent : bourse plate, il ira.
		const int64 Day = FMath::Max<int64>(1, (int64)World.Economy.TownWagePerDay * World.MarketLevel / MktOne);
		const int32 Sell = Goods > 0 ? (int32)FMath::Min<int64>(700, 250 + Goods * 150 / Day) + (L->Money < Day * 3 ? 150 : 0) : 0;
		const int32 P = FMath::Max(Best, Sell);
		if (P > Pull) { Pull = P; Place = L->Id; }
	};
	if (const FSimLocation* Shop = FindLocation(World, FindWorkplaceOf(World, R)); Shop && Shop->Kind == ELocationKind::Workplace && Shop->Id != World.Eco.Hall && Shop->Id != World.RelaxLocation && Shop->Id != World.Cult.Place)
	{
		FSimWants Wants;
		ShopWants(World, *Shop, Wants);
		Consider(Shop, Wants);
	}
	if (const FSimLocation* Home = FindLocation(World, R.State.Home))
	{
		FSimWants Wants;
		HomeWants(World, *Home, Food, Wants);
		Consider(Home, Wants);
	}
	if (!Place.IsValid() || Pull < 200) { return; }
	Pull = FMath::Min(MktOne, Pull + 150);                       // voir du monde, entendre les nouvelles

	const int32 Fatigue = R.Needs[(int32)ENeed::Fatigue].ValueAt(World.Now);
	const int32 C[] = { Pull, SimUtility::InvQuadratic(Fatigue) };
	FActivityOption& O = Options.AddDefaulted_GetRef();
	O.Option = EActivityOption::Trade;
	O.Choice.Type = ENpcActivity::Trade;
	O.Choice.Via = Place;
	O.Choice.Location = World.Eco.Hall;
	const int32 Walk = (int32)(TravelTime(World, R.State.CurrentLocation, World.Eco.Hall) / MktMinute);
	O.Choice.DurationMinutes = FMath::Max(60, Rules.CloseMinute - Minute - Walk);
	O.Score = SimUtility::Combine(C, UE_ARRAY_COUNT(C)) * 1500 / MktOne;
	O.AddTerm(EScoreTerm::Urgency, C[0]);
	O.AddTerm(EScoreTerm::Fatigue, C[1]);
	const int32 Social = SimUtility::PersonalityWeight((int8)FMath::Clamp(PersonalityAt(World, R, EPersonalityAxis::Sociability), -100, 100));
	O.Score = O.Score * Social / MktOne;
	O.AddTerm(EScoreTerm::Sociability, Social);
}

void MarketLeave(FSimWorld& World, FNpcId Npc, FLocationId Place)
{
	FSimLocation* L = SimStock::Find(World, Place);
	if (!MarketOn(World) || !L || MktStallAt(World, Place) != INDEX_NONE) { return; }
	int32 Room = L->Kind == ELocationKind::House && HomeHasCart(World, *L) ? World.Economy.CartLoadG : World.Economy.PersonLoadG;
	FSimStall Stall;
	Stall.Place = Place;
	Stall.Who = Npc;
	Stall.Day = (int32)MktToday(World);
	TArray<TPair<int64, int32>, TInlineAllocator<16>> Load;      // le plus de valeur au kilo d'abord
	for (int32 i = 0; i < World.Sellers.Num(); ++i)
	{
		const FSimSellerPrice& P = World.Sellers[i];
		if (P.Place == Place && P.Offer > 0 && !MktIsBeast(World, P.Good)) { Load.Emplace(-(int64)P.Price * 1000 / World.Catalog->Good(P.Good).WeightG, i); }
	}
	Load.Sort([](const TPair<int64, int32>& A, const TPair<int64, int32>& B) { return A.Key != B.Key ? A.Key < B.Key : A.Value < B.Value; });
	const int32 S = MktSeason(World);
	for (const TPair<int64, int32>& One : Load)
	{
		FSimSellerPrice& P = World.Sellers[One.Value];
		const int32 Weeks = World.Eco.CropOf(P.Good) != ECrop::None ? FMath::Max(2, DaysToNewGrain(World.Farm, World.Now) / 7) : 4;
		// Au plus le double de sa part de la semaine : il etale son grain jusqu'a la moisson.
		const int32 Q = FMath::Min3(P.Offer, FMath::Max3(1, 2 * (int32)P.Expect[S] / MktUnit, 2 * P.Offer / Weeks), Room / World.Catalog->Good(P.Good).WeightG);
		const int32 Moved = MktMove(World, L->Stock, Stall.Stock, P.Good, Q);
		P.Offer -= Moved;
		Room -= Moved * World.Catalog->Good(P.Good).WeightG;
	}
	World.MarketStats.Stalls += Stall.Stock.Num() > 0 ? 1 : 0;
	++World.MarketStats.Visits;
	World.Stalls.Insert(MoveTemp(Stall), Algo::LowerBoundBy(World.Stalls, Place.Value, [](const FSimStall& X) { return X.Place.Value; }));
}

int32 MarketShop(FSimWorld& World, FNpcId Npc, FLocationId Place)
{
	const int32 At = MktStallAt(World, Place);
	FSimLocation* L = SimStock::Find(World, Place);
	if (!MarketOn(World) || At == INDEX_NONE || !L) { return 0; }
	const int32 Room = L->Kind == ELocationKind::House && HomeHasCart(World, *L) ? World.Economy.CartLoadG : World.Economy.PersonLoadG;
	TArray<FSimStockLine> Basket;
	const int32 Grams = MktBuyAll(World, *L, World.FindNpc(Npc), Room, true, FLocationId(), &Basket);
	// Son panier peut deja contenir ce qu'on lui a donne en echange : on ajoute, on ne remplace pas.
	for (int32 g = 0; g < World.Catalog->Goods.Num(); ++g) { MktMove(World, Basket, World.Stalls[At].Basket, FGoodIndex::Make(g), MAX_int32); }
	return Grams;
}

const FSimStall* StallToFetch(const FSimWorld& World, FLocationId Place)
{
	const int32 At = MktStallAt(World, Place);
	if (At == INDEX_NONE) { return nullptr; }
	const FNpcRecord* Who = World.FindNpc(World.Stalls[At].Who);
	return Who && Who->State.bAlive && Who->State.Activity.Type == ENpcActivity::Trade ? nullptr : &World.Stalls[At];
}

int32 MarketErrand(FSimWorld& World, FLocationId Via, FLocationId Destination, int32 LoadG)
{
	FSimLocation* To = SimStock::Find(World, Destination);
	FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
	if (!To || !Hall) { return 0; }
	if (To->Kind == ELocationKind::House && World.Orders.Num() > 0) { if (const int32 Got = FetchOrders(World, *To, Via); Got > 0) { return Got; } }
	if (Via == World.Eco.Hall && StallToFetch(World, Destination))
	{
		const int32 At = MktStallAt(World, Destination);
		int32 Grams = 0;
		// L'intendant passe a la fermeture. Il prend le grain et le bois, a son prix a lui, pour les mauvaises annees.
		for (int32 g = 0; g < World.Catalog->Goods.Num(); ++g)
		{
			const FGoodIndex Good = FGoodIndex::Make(g);
			const int32 Have = MktCount(World.Stalls[At].Stock, Good);
			if (Have <= 0) { continue; }
			if (World.Eco.CropOf(Good) != ECrop::None || Good == World.Eco.Wood)
			{
				const int32 S = FindSeller(World, Destination, Good);
				const int64 Unit = HallQuote(World, Good, Have / 2) * (MktOne - World.Economy.HallMarginPerMille) / MktOne;
				if (S != INDEX_NONE && Unit > 0 && Unit * MktOne >= (int64)World.Sellers[S].Price * World.Market.DomainFloor)
				{
					const int32 Q = MktMove(World, World.Stalls[At].Stock, Hall->Stock, Good, (int32)FMath::Min<int64>(Have, FMath::Max<int64>(0, Hall->Money) / Unit));
					PayMoney(*Hall, *To, Q * Unit);
					World.MarketStats.DomainMoney += Q * Unit;
					World.MarketStats.DomainKg += Q;
				}
			}
			Grams += MktMove(World, World.Stalls[At].Stock, To->Stock, Good, Have) * World.Catalog->Good(Good).WeightG;
		}
		for (int32 g = 0; g < World.Catalog->Goods.Num(); ++g)
		{
			const FGoodIndex Good = FGoodIndex::Make(g);
			Grams += MktMove(World, World.Stalls[At].Basket, To->Stock, Good, MAX_int32) * World.Catalog->Good(Good).WeightG;
		}
		World.Stalls.RemoveAt(At);
		return FMath::Max(1, Grams);
	}
	const FNpcRecord* Buyer = MktHead(World, Destination);
	return MktBuyAll(World, *To, Buyer, LoadG, false, Via, nullptr);
}

// =====================================================================
//  Chaque nuit
// =====================================================================
void MarketVillageDay(FSimWorld& World)
{
	if (!MarketOn(World)) { return; }
	const FMarketRules& Rules = World.Market;
	const int64 Today = MktToday(World);
	const bool bFirst = World.Sellers.Num() == 0;
	const bool bWeek = Today % 7 == (Rules.MarketDay + 1) % 7;   // la nuit d'apres
	const int32 NumGoods = World.Catalog->Goods.Num();
	if (IsMarketDay(World, Today)) { ++World.MarketStats.Days; }

	// Ce qu'un denier achete. Il y a tant d'argent pour tant de bouches : quand le village grandit sans argent neuf, chaque piece vaut plus.
	if (bWeek || bFirst)
	{
		const FEconomyRules& E = World.Economy;
		const int64 Normal = FMath::Max<int64>(1, (int64)(E.StartPursePerMouth + E.StartHallPerMouth) * World.MouthsTotal);
		const int32 Level = (int32)FMath::Clamp<int64>((TotalMoney(World) - World.MoneyAway - TownMoney(World) - HoardedMoney(World)) * MktOne / Normal, Rules.LevelMin, Rules.LevelMax);
		// Phase 10C : les gens mettent du temps a s'y faire. Une fois l'an, et de peu.
		if (!LordOn(World) || bFirst) { World.MarketLevel = Level; }
		else if (Today % SimCalendar::DaysPerYear < 7)
		{
			const int32 Step = FMath::Max(1, World.MarketLevel * World.MintRules.LevelStepYear / MktOne);
			World.MarketLevel = FMath::Clamp(Level, World.MarketLevel - Step, World.MarketLevel + Step);
		}
	}

	// L'atelier a bien vendu : au-dela d'une caisse et demie, la moitie revient a ceux qui y travaillent.
	if (bWeek)
	{
		TMap<uint32, TArray<uint32>> Workers;                    // recherche seulement : on parcourt les lieux, dans l'ordre
		for (const FNpcRecord& R : World.Population)
		{
			const FSimLocation* W = IsSimulatedNpc(R) ? FindLocation(World, FindWorkplaceOf(World, R)) : nullptr;
			if (W && W->Kind == ELocationKind::Workplace && W->Id != World.Eco.Hall && W->Id != World.Cult.Place && R.State.Home.IsValid()) { Workers.FindOrAdd(W->Id.Value).Add(R.State.Home.Value); }
		}
		const int64 Box = (int64)World.Economy.StartShopBox * World.MarketLevel / MktOne;
		for (FSimLocation& L : World.Locations)
		{
			const TArray<uint32>* Homes = L.Kind == ELocationKind::Workplace ? Workers.Find(L.Id.Value) : nullptr;
			if (!Homes || FindPlayerShop(World, L.Id)) { continue; }   // phase 10E : la caisse d'un joueur est a lui
			// Le grain recu en echange : chacun emporte sa part. Le brasseur garde celui dont il se sert.
			if (Rules.bBarter)
			{
				const FSimJobDef* Job = FindJob(World, L.Job);
				for (int32 c = 1; c < (int32)ECrop::Count; ++c)
				{
					const FGoodIndex Grain = World.Eco.Crop[c];
					const int32 Have = SimStock::Count(L, Grain);
					if (Have < Homes->Num() || !Job || !Job->CatalogJobIndex.IsValid() || World.Catalog->Job(Job->CatalogJobIndex).Recipes.ContainsByPredicate([&World, Grain](FRecipeIndex RI) {
						return World.Catalog->Recipe(RI).Inputs.ContainsByPredicate([Grain](const FSimQuantity& In) { return In.Good == Grain; }); })) { continue; }
					for (const uint32 H : *Homes) { FLocationId Id; Id.Value = H; if (FSimLocation* Home = SimStock::Find(World, Id)) { SimStock::Move(World, L, *Home, Grain, Have / Homes->Num()); } }
				}
			}
			// Plus un denier pour racheter du fer : ceux qui en vivent remettent au pot, d'un quart de leur bourse au plus.
			if (L.Money < Box / 4)
			{
				const int64 Need = (Box / 2 - L.Money) / Homes->Num();
				for (const uint32 H : *Homes) { FLocationId Id; Id.Value = H; if (FSimLocation* Home = SimStock::Find(World, Id)) { PayMoney(*Home, L, FMath::Clamp<int64>(Need, 0, FMath::Max<int64>(0, Home->Money / 4))); } }
				continue;
			}
			if (L.Money <= Box * 3 / 2) { continue; }
			const int64 Each = (L.Money - Box * 3 / 2) / 2 / Homes->Num();
			for (const uint32 H : *Homes) { FLocationId Id; Id.Value = H; if (FSimLocation* Home = SimStock::Find(World, Id)) { PayMoney(L, *Home, Each); } }
		}
	}

	// Ce qui arrete chaque atelier : la meilleure de ses recettes decide.
	for (const FSimLocation& L : World.Locations)
	{
		const FSimJobDef* Job = L.Kind == ELocationKind::Workplace && L.Id != World.Eco.Hall && L.Job.IsValid() ? FindJob(World, L.Job) : nullptr;
		if (!Job || !Job->CatalogJobIndex.IsValid()) { continue; }
		const FSimJobCatalogDef& Def = World.Catalog->Job(Job->CatalogJobIndex);
		int32 State = INDEX_NONE;
		if (FindShopRecipe(World, L).IsValid()) { State = 2; }
		else
		{
			FSimWants Wants;
			ShopWants(World, L, Wants);
			for (const FSimWant& W : Wants)
			{
				const FMarketFind F = MarketFind(World, L.Id, W.Good, false);
				State = FMath::Max(State, F.Offer <= 0 ? 3 : F.Ask > BuyerLimit(World, W.Good, W.Urgency) ? 4 : L.Money < F.Ask ? 5 : 6);
			}
			for (const FRecipeIndex RI : Def.Recipes) { if (State == INDEX_NONE && ShopFillPerMille(World, L, Def, World.Catalog->Recipe(RI)) < MktOne) { State = 1; } }
			if (State == INDEX_NONE) { State = 0; }
		}
		TArray<int32>& Row = World.MarketStats.Idle.FindOrAdd(L.PlaceType);
		if (Row.Num() == 0) { Row.SetNumZeroed(7); }
		++Row[State];
	}

	// Un etal oublie : plus personne pour le chercher, il reste au domaine.
	for (int32 i = World.Stalls.Num() - 1; i >= 0; --i)
	{
		const FSimLocation* L = FindLocation(World, World.Stalls[i].Place);
		if (L && (L->Kind != ELocationKind::House || L->Mouths > 0) && Today - World.Stalls[i].Day < 14) { continue; }
		if (FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall))
		{
			for (int32 g = 0; g < NumGoods; ++g)
			{
				MktMove(World, World.Stalls[i].Stock, Hall->Stock, FGoodIndex::Make(g), MAX_int32);
				MktMove(World, World.Stalls[i].Basket, Hall->Stock, FGoodIndex::Make(g), MAX_int32);
			}
		}
		World.Stalls.RemoveAt(i);
	}

	// 1) La semaine lui a appris quelque chose.
	const int32 S = MktSeason(World, -3);
	for (FSimSellerPrice& P : World.Sellers)
	{
		if (bWeek)
		{
			const int32 Real = FMath::Min(MAX_uint16 / MktUnit, (int32)P.Sold + P.Refused) * MktUnit;
			const int32 Was = P.Expect[S];
			const int32 Diff = Real - Was;
			P.Expect[S] = (uint16)FMath::Clamp(Was + (Diff > 0 ? (Diff + 7) / 8 : -((-Diff) / 8)), 1, (int32)MAX_uint16);
			// Le meme pas des deux cotes : c'est ce qui empeche les prix de monter pour toujours.
			const int32 Sold = P.Sold * MktUnit;
			if (Sold * 2 > Was * 3) { P.Adjust = (uint16)FMath::Min(Rules.AdjustMax, P.Adjust + Rules.AdjustStep); }
			else if (Sold * 2 < Was && P.Offer > 0) { P.Adjust = (uint16)FMath::Max(Rules.AdjustMin, P.Adjust - Rules.AdjustStep); }
			P.Sold = P.Refused = 0;
		}
		P.Offer = 0;
	}

	// 2) Ce que chacun a a vendre ce matin.
	TArray<FSimSellerPrice> New;
	TArray<FSimQuantity> Offers;
	TArray<int32> SellersOf;
	SellersOf.SetNumZeroed(NumGoods);
	for (const FSimSellerPrice& P : World.Sellers) { ++SellersOf[P.Good.Value]; }
	const int32 Weeks = FMath::Max(2, DaysToNewGrain(World.Farm, World.Now) / 7);
	for (const FSimLocation& L : World.Locations)
	{
		Offers.Reset();
		PlaceOffers(World, L, Offers);
		for (const FSimQuantity& Q : Offers)
		{
			const int32 At = FindSeller(World, L.Id, Q.Good);
			if (At != INDEX_NONE) { World.Sellers[At].Offer = Q.Quantity; continue; }
			FSimSellerPrice& P = New.AddDefaulted_GetRef();
			P.Place = L.Id;
			P.Good = Q.Good;
			P.Offer = Q.Quantity;
			// Il n'a encore rien vecu : il partage la demande ordinaire avec ses concurrents.
			const bool bCrop = World.Eco.CropOf(Q.Good) != ECrop::None;
			const int64 Target = World.Eco.HallTarget.IsValidIndex(Q.Good.Value) ? (int64)World.Eco.HallTarget[Q.Good.Value] * World.MouthsTotal / 100 : 0;
			const int64 Week = bCrop ? (int64)Q.Quantity * MktUnit / Weeks : FMath::Max<int64>(Target * MktUnit / 8 / FMath::Max(1, SellersOf[Q.Good.Value]), Q.Quantity * MktUnit / 16);
			for (uint16& X : P.Expect) { X = (uint16)FMath::Clamp<int64>(Week, 1, MAX_uint16); }
		}
	}
	if (New.Num() > 0)
	{
		World.Sellers.Append(New);
		World.Sellers.Sort([](const FSimSellerPrice& A, const FSimSellerPrice& B) { return MktKey(A) < MktKey(B); });
	}
	if (bWeek)
	{
		World.Sellers.RemoveAll([&World](const FSimSellerPrice& P)
		{
			const FSimLocation* L = FindLocation(World, P.Place);
			return !L || (L->Kind == ELocationKind::House && L->Mouths == 0) || (P.Offer == 0 && FMath::Max(FMath::Max(P.Expect[0], P.Expect[1]), FMath::Max(P.Expect[2], P.Expect[3])) <= 1);
		});
	}

	// Le colporteur : une fois par mois, l'outil que plus personne ne vend. PROVISOIRE, comme le sel : les marchands de la phase 10D le remplacent.
	if (!JourneysOn(World) && SimCalendar::ToDate(World.Now).DayOfMonth == 1)
	{
		FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
		for (int32 g = 0; Hall && g < NumGoods; ++g)
		{
			const FSimGoodDef& Def = World.Catalog->Goods[g];
			if (Def.ToolMask == 0 || Def.WeightG <= 0) { continue; }
			bool bSold = false;
			for (const FSimSellerPrice& P : World.Sellers) { bSold |= P.Good.Value == g && P.Offer > 0; }
			if (!bSold) { SimStock::Produce(World, *Hall, FGoodIndex::Make(g), 1); ++World.MarketStats.Pedlar; }
		}
	}

	// 3) Son prix, et le prix ordinaire : ce que l'on entend dire au village.
	TArray<int64> Sum;
	TArray<int32> Count;
	Sum.SetNumZeroed(NumGoods);
	Count.SetNumZeroed(NumGoods);
	for (FSimSellerPrice& P : World.Sellers)
	{
		const FSimLocation* L = FindLocation(World, P.Place);
		MktReprice(World, P, L ? FMath::Min(P.Offer, SimStock::Count(*L, P.Good)) : 0);
		if (P.Offer > 0) { Sum[P.Good.Value] += P.Price; ++Count[P.Good.Value]; }
	}
	if (bWeek || bFirst)
	{
		World.Going.SetNumZeroed(NumGoods);
		for (int32 g = 0; g < NumGoods; ++g)
		{
			const int64 Now = Count[g] > 0 ? Sum[g] / Count[g] : MktBase(World, FGoodIndex::Make(g)) * 3 / 2;   // plus personne n'en vend : il vaut plus
			World.Going[g] = (int32)FMath::Clamp<int64>(World.Going[g] > 0 ? (World.Going[g] * 2 + Now) / 3 : Now, 1, MAX_int32 / 8);
		}
	}
}

// =====================================================================
//  Sauvegarde, controle, texte
// =====================================================================
void ResolveMarketGoods(FSimWorld& World)
{
	const FSimCatalog* Cat = World.Catalog.Get();
	for (FSimStall& S : World.Stalls)
	{
		for (FSimStockLine& L : S.Stock) { L.GoodIndex = Cat ? Cat->FindGood(L.Good) : FGoodIndex(); }
		for (FSimStockLine& L : S.Basket) { L.GoodIndex = Cat ? Cat->FindGood(L.Good) : FGoodIndex(); }
	}
}

FArchive& operator<<(FArchive& Ar, FSimSellerPrice& P)
{
	Ar << P.Place << P.Price << P.Offer << P.Adjust << P.Sold << P.Refused;
	for (uint16& X : P.Expect) { Ar << X; }
	return Ar;
}
FArchive& operator<<(FArchive& Ar, FSimStall& S)
{
	Ar << S.Place << S.Who << S.Day << S.Stock << S.Basket;
	for (FSimStockLine& L : S.Stock) { Ar << L.Quality; }
	for (FSimStockLine& L : S.Basket) { Ar << L.Quality; }
	return Ar;
}

bool ValidateMarket(const FSimWorld& World, FString& OutError)
{
	for (int32 i = 0; i < World.Sellers.Num(); ++i)
	{
		const FSimSellerPrice& P = World.Sellers[i];
		if (!FindLocation(World, P.Place) || !P.Good.IsValid() || P.Price < 0 || P.Offer < 0 || P.Adjust < World.Market.AdjustMin || P.Adjust > World.Market.AdjustMax)
		{
			OutError = FString::Printf(TEXT("Vendeur %u : reglage impossible (prix %d, offre %d, ajustement %d)"), P.Place.Value, P.Price, P.Offer, P.Adjust);
			return false;
		}
		if (i > 0 && MktKey(World.Sellers[i - 1]) >= MktKey(P)) { OutError = TEXT("Vendeurs : ordre ou doublon"); return false; }
	}
	for (int32 i = 0; i < World.Stalls.Num(); ++i)
	{
		if (!FindLocation(World, World.Stalls[i].Place) || (i > 0 && World.Stalls[i - 1].Place.Value >= World.Stalls[i].Place.Value)) { OutError = TEXT("Etals : lieu inconnu, ordre ou doublon"); return false; }
	}
	return true;
}

FString DescribeMoney(const FSimWorld& World)
{
	int64 Homes = 0, Shops = 0, Other = 0, Domain = 0, People = 0;
	TArray<TPair<int64, uint32>> Purses;
	for (const FSimLocation& L : World.Locations)
	{
		if (L.Id == World.Eco.Hall) { Domain = L.Money; }
		else if (L.Kind == ELocationKind::House) { Homes += L.Money; if (L.Mouths > 0) { Purses.Emplace(L.Money, L.Id.Value); } }
		else if (L.Kind == ELocationKind::Workplace) { Shops += L.Money; }
		else { Other += L.Money; }
	}
	for (const FNpcRecord& R : World.Population) { People += R.State.Money; }
	Purses.Sort([](const TPair<int64, uint32>& A, const TPair<int64, uint32>& B) { return A.Key != B.Key ? A.Key > B.Key : A.Value < B.Value; });
	int64 Top = 0, All = 0;
	for (int32 i = 0; i < Purses.Num(); ++i) { All += Purses[i].Key; if (i < FMath::Max(1, Purses.Num() / 10)) { Top += Purses[i].Key; } }
	const int64 Total = TotalMoney(World);
	FString T = FString::Printf(TEXT("Argent : %lld deniers en tout, dont %lld hors du village. Foyers %lld, ateliers %lld, domaine %lld, autres lieux %lld, sur les gens %lld. Le dixieme le plus riche tient %lld pour mille des bourses.\nLes plus riches :"),
		(long long)Total, (long long)(World.MoneyAway + TownMoney(World)), (long long)Homes, (long long)Shops, (long long)Domain, (long long)Other, (long long)People, (long long)(Top * MktOne / FMath::Max<int64>(1, All)));
	for (int32 i = 0; i < FMath::Min(5, Purses.Num()); ++i) { T += FString::Printf(TEXT(" maison %u %lld ;"), Purses[i].Value, (long long)Purses[i].Key); }
	return T;
}

FString DescribeHaggle(const FSimWorld& World, FNpcId SellerId, FNpcId BuyerId, FGoodIndex Good, int32 Urgency)
{
	const FNpcRecord* Seller = World.FindNpc(SellerId);
	const FNpcRecord* Buyer = World.FindNpc(BuyerId);
	if (!MarketOn(World) || !Seller || !Buyer || Seller == Buyer || !Good.IsValid()) { return TEXT("Marchandage : vendeur, acheteur ou bien inconnu"); }
	int32 At = FindSeller(World, FindWorkplaceOf(World, *Seller), Good);
	if (At == INDEX_NONE) { At = FindSeller(World, Seller->State.Home, Good); }
	const FString Name = World.Catalog->Good(Good).Id.ToString();
	if (At == INDEX_NONE) { return FString::Printf(TEXT("%u ne vend pas de %s"), SellerId.Value, *Name); }
	const FSimLocation* Home = FindLocation(World, Buyer->State.Home);
	const FSimSellerPrice& P = World.Sellers[At];
	const int32 S = MktSellerLimit(World, P, Seller, Buyer);
	const int32 L = (int32)FMath::Min3<int64>(BuyerLimit(World, Good, Urgency), Home ? Home->Money : 0, MAX_int32 / 4);
	const FHaggle H = HaggleOver(World.Market, S, L, MktYield(World, Seller, 200), MktYield(World, Buyer, Urgency));
	FString T = FString::Printf(TEXT("%u vend 1 %s a %u. Limites secretes : le vendeur %d, l'acheteur %d (il lui en reste %d a vendre)."), SellerId.Value, *Name, BuyerId.Value, S, L, P.Offer);
	for (int32 k = 0; k < H.Rounds; ++k) { T += FString::Printf(TEXT(" Tour %d : il demande %d, l'autre offre %d."), k + 1, H.Ask[k], H.Bid[k]); }
	return T + (H.bDeal ? FString::Printf(TEXT(" Accord a %d."), H.Price) : FString(TEXT(" Pas d'accord.")));
}

FString DescribeMarket(const FSimWorld& World)
{
	if (!MarketOn(World)) { return TEXT("Marche : coupe"); }
	const FMarketStats& S = World.MarketStats;
	FString T = FString::Printf(TEXT("Marche : %lld jours, %lld venues, %lld etals ; %lld ventes pour %lld deniers (%lld sur la place, %lld a la porte), le domaine a pris %lld pour %lld deniers\n"),
		(long long)S.Days, (long long)S.Visits, (long long)S.Stalls, (long long)S.Sales, (long long)S.SalesMoney, (long long)S.AtMarket, (long long)S.AtDoor, (long long)S.DomainKg, (long long)S.DomainMoney);
	T += FString::Printf(TEXT("Marchandages : %lld, conclus %lld, petits achats %lld, trop cher pour lui %lld, refuse a un ennemi %lld, outils du colporteur %lld, rien a vendre %lld, \"trop cher\" raconte %lld ; part du vendeur %lld pour mille ; niveau de l'argent %d\n"),
		(long long)S.Haggles, (long long)S.Agreed, (long long)S.Small, (long long)S.Failed, (long long)S.RefusedEnemy, (long long)S.Pedlar, (long long)S.NoStock, (long long)S.Dear, (long long)(S.Agreed > 0 ? S.ShareSum / S.Agreed : 0), World.MarketLevel);
	T += FString::Printf(TEXT("Troc : %lld echanges, %lld deniers pour completer. %s\n"), (long long)S.Barters, (long long)S.BarterCoins, *S.BarterStory);
	T += TEXT("Prix (ordinaire, pour mille du cout, vendeurs, a vendre) :");
	for (int32 g = 0; g < World.Going.Num(); ++g)
	{
		const FGoodIndex Good = FGoodIndex::Make(g);
		int32 N = 0, Offer = 0;
		for (const FSimSellerPrice& P : World.Sellers) { if (P.Good == Good && P.Offer > 0) { ++N; Offer += P.Offer; } }
		T += FString::Printf(TEXT(" %s %d (%lld, %d, %d) ;"), *World.Catalog->Good(Good).Id.ToString(), World.Going[g], (long long)(World.Going[g] * 1000ll / MktBase(World, Good)), N, Offer);
	}
	// Qui a l'argent ?
	TArray<int64> Purses;
	int64 All = 0;
	int32 Poor = 0;
	for (const FSimLocation& L : World.Locations)
	{
		if (L.Kind != ELocationKind::House || L.Mouths == 0) { continue; }
		Purses.Add(L.Money);
		All += L.Money;
		const FSimHomeNeeds* N = FindHomeNeeds(World, L.Id);
		Poor += N && (N->Lack & HomeLack::Cloth) && L.Money < 3 * GoingPrice(World, World.Eco.LackGood[0]) ? 1 : 0;
	}
	Purses.Sort();
	if (Purses.Num() > 0)
	{
		int64 Top = 0;
		for (int32 i = Purses.Num() - FMath::Max(1, Purses.Num() / 10); i < Purses.Num(); ++i) { Top += Purses[i]; }
		const int64 Village = FMath::Max<int64>(1, TotalMoney(World) - World.MoneyAway - TownMoney(World));
		T += FString::Printf(TEXT("\nBourses : la plus pauvre %lld, un quart %lld, mediane %lld, trois quarts %lld, la plus riche %lld (%lld pour mille du village) ; le dixieme le plus riche a %lld pour mille de l'argent des foyers ; domaine %lld pour mille ; %d foyers trop pauvres pour l'habit qui leur manque"),
			Purses[0], Purses[Purses.Num() / 4], Purses[Purses.Num() / 2], Purses[Purses.Num() * 3 / 4], Purses.Last(), Purses.Last() * 1000 / Village, Top * 1000 / FMath::Max<int64>(1, All), FindLocation(World, World.Eco.Hall)->Money * 1000 / Village, Poor);
	}
	for (const FSimLocation& L : World.Locations)
	{
		if (L.Kind != ELocationKind::Workplace || L.Id == World.Eco.Hall || !L.Job.IsValid() || FindParcel(World, L.Id)) { continue; }
		int32 Workers = 0;
		for (const FNpcRecord& R : World.Population) { Workers += IsSimulatedNpc(R) && FindWorkplaceOf(World, R) == L.Id ? 1 : 0; }
		const FRecipeIndex Next = FindShopRecipe(World, L);
		T += FString::Printf(TEXT("\nAtelier %s %u : %d travailleurs, caisse %lld, ferait %s ;"), *L.PlaceType.ToString(), L.Id.Value, Workers, L.Money, Next.IsValid() ? *World.Catalog->Recipe(Next).Id.ToString() : TEXT("rien"));
		const FSimJobDef* Job = FindJob(World, L.Job);
		if (Job && Job->CatalogJobIndex.IsValid())
		{
			const FSimJobCatalogDef& Def = World.Catalog->Job(Job->CatalogJobIndex);
			for (const FRecipeIndex RI : Def.Recipes)
			{
				const FSimRecipeDef& R = World.Catalog->Recipe(RI);
				T += FString::Printf(TEXT(" %s plein %d gain %lld faisable %d ;"), *R.Id.ToString(), ShopFillPerMille(World, L, Def, R), RecipeGain(World, L, R), CanRunRecipe(World, L.Id, RI) ? 1 : 0);
			}
		}
	}
	T += TEXT("\nAteliers, en jours (pleins, pas rentable, au travail, matiere introuvable, trop chere, caisse vide, a chercher) :");
	for (const TPair<FName, TArray<int32>>& Row : S.Idle)
	{
		T += FString::Printf(TEXT(" %s"), *Row.Key.ToString());
		for (const int32 V : Row.Value) { T += FString::Printf(TEXT(" %d"), V); }
		T += TEXT(" ;");
	}
	if (!S.Story.IsEmpty()) { T += TEXT("\nUn marchandage : ") + S.Story; }
	return T;
}
