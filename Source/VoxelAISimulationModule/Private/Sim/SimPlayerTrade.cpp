#include "Sim/SimPlayerTrade.h"
#include "Sim/SimWorld.h"
#include "Sim/SimArchive.h"
#include "Sim/SimBond.h"
#include "Sim/SimCrisis.h"
#include "Sim/SimDailyLife.h"
#include "Sim/SimEconomy.h"
#include "Sim/SimJustice.h"
#include "Sim/SimMarket.h"
#include "Sim/SimMind.h"
#include "Sim/SimOrder.h"
#include "Sim/SimPlaces.h"
#include "Sim/SimPlayerCrime.h"
#include "Sim/SimPlayerShop.h"
#include "Sim/SimSocial.h"
#include "Sim/SimTalk.h"

// Phase 10E. Noms prefixes "Ptr".
namespace
{
	constexpr int32 PtrOne = 1000;
	int32 PtrToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
	int64 PtrWage(const FSimWorld& World) { return FMath::Max<int64>(1, (int64)World.Economy.TownWagePerDay * World.MarketLevel / PtrOne); }

	FNpcRecord* PtrPlayer(FSimWorld& World, FNpcId Id)
	{
		FNpcRecord* R = Id.IsValid() ? World.FindNpc(Id) : nullptr;
		return R && R->Identity.Kind == ENpcKind::PlayerCharacter ? R : nullptr;
	}
	const FNpcRecord* PtrLive(const FSimWorld& World, FNpcId Id)
	{
		const FNpcRecord* R = Id.IsValid() ? World.FindNpc(Id) : nullptr;
		return R && IsSimulatedNpc(*R) ? R : nullptr;
	}
	// A qui l'on parle : le chef de la maison, ou un de ceux qui travaillent la. La halle : personne en particulier.
	const FNpcRecord* PtrKeeper(const FSimWorld& World, const FSimLocation& L)
	{
		if (L.Id == World.Eco.Hall) { return nullptr; }
		if (L.Kind == ELocationKind::House) { return PtrLive(World, HouseholdHead(World, L.Id)); }
		for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= 16 && FindWorkplaceOf(World, R) == L.Id) { return &R; } }
		return nullptr;
	}
	int32 PtrTrait(const FSimWorld& World, const FNpcRecord* R, EPersonalityAxis Axis) { return R ? PersonalityAt(World, *R, Axis) : 0; }
	int32 PtrYield(const FSimWorld& World, const FNpcRecord* R)
	{
		return FMath::Clamp(390 - PtrTrait(World, R, EPersonalityAxis::Discipline) - FMath::Max(0, PtrTrait(World, R, EPersonalityAxis::Aggressiveness)) / 2, 250, 600);
	}
	int32 PtrDealAt(const FSimWorld& World, FNpcId Player, FLocationId Place, FName Good, bool bSell)
	{
		return World.PlayerDeals.IndexOfByPredicate([&](const FSimPlayerDeal& D) { return D.Player == Player && D.Place == Place && D.Good == Good && D.bSell == bSell; });
	}
	FSimPlayerSeen& PtrSeen(FSimWorld& World, FNpcId Player)
	{
		if (FSimPlayerSeen* S = World.PlayerSeen.FindByPredicate([Player](const FSimPlayerSeen& X) { return X.Player == Player; })) { return *S; }
		FSimPlayerSeen& S = World.PlayerSeen.AddDefaulted_GetRef();
		S.Player = Player;
		S.Day = S.GrainDay = PtrToday(World);
		return S;
	}
	int32 PtrStallAt(const FSimWorld& World, FLocationId Place)
	{
		return World.Stalls.IndexOfByPredicate([&](const FSimStall& S) { return S.Place == Place && S.Day == PtrToday(World); });
	}
	int32 PtrCount(const TArray<FSimStockLine>& Stock, FGoodIndex Good) { int32 N = 0; for (const FSimStockLine& L : Stock) { N += L.GoodIndex == Good ? L.Quantity : 0; } return N; }

	// Ce qu'il peut vendre : Free au prix du jour ; Dear, sa reserve, cinq fois plus cher.
	void PtrHave(const FSimWorld& World, const FSimLocation& L, int32 Stall, int32 Seller, FGoodIndex Good, int32& Free, int32& Dear)
	{
		const int32 InPlace = SimStock::Count(L, Good);
		Free = Stall != INDEX_NONE ? PtrCount(World.Stalls[Stall].Stock, Good) : Seller != INDEX_NONE ? FMath::Clamp(World.Sellers[Seller].Offer, 0, InPlace) : 0;
		Dear = 0;
		const ECrop Crop = World.Eco.CropOf(Good);
		if (Stall != INDEX_NONE || L.Kind != ELocationKind::House || Crop == ECrop::None || L.Mouths == 0) { return; }
		const FHomeFood Food = CountHomeFood(World, L);
		const int32 Keep = (int32)((int64)Food.Mouths * World.Economy.FoodGramsPerDay * World.PlayerTrade.ReserveDays / 1000);
		const int32 Spare = FMath::Min(FMath::Max(0, Food.TotalFreeKg - Keep), Food.FreeKg[(int32)Crop]);
		Free = FMath::Min(Free, Spare);
		Dear = FMath::Clamp(Spare - Free, 0, InPlace - Free);
	}

	int64 PtrSupply(const FSimWorld& World, FGoodIndex Good)
	{
		int64 V = 0;
		for (const FSimSellerPrice& P : World.Sellers) { V += P.Good == Good ? P.Offer : 0; }
		return V;
	}
	// Ce qui part rarefie le reste pour TOUS les vendeurs ; ce qui arrive fait l'inverse. Cent petits achats valent un grand.
	void PtrMovePrices(FSimWorld& World, FGoodIndex Good, int64 Before, int64 After)
	{
		Before = FMath::Max<int64>(1, Before);
		After = FMath::Max<int64>(1, After);
		const int64 Base = World.Eco.BasePrice.IsValidIndex(Good.Value) ? FMath::Max<int64>(1, (int64)World.Eco.BasePrice[Good.Value] * World.MarketLevel / PtrOne) : 1;
		for (FSimSellerPrice& P : World.Sellers)
		{
			if (P.Good != Good) { continue; }
			const int64 New = After < Before ? FMath::DivideAndRoundUp<int64>(P.Price * Before, After) : P.Price * Before / After;
			// Les bornes du prix ordinaire : de quatre dixiemes a quatre fois, fois son experience.
			P.Price = (int32)FMath::Clamp<int64>(New, FMath::Min<int64>(P.Price, FMath::Max<int64>(1, Base * 280 / PtrOne)), FMath::Max<int64>(P.Price, Base * 5200 / PtrOne));
		}
	}

	bool PtrOutlawKnown(const FSimWorld& World, FNpcId Player, const FNpcRecord* Keeper)
	{
		const FSimPlayerLaw* L = FindPlayerLaw(World, Player);
		return L && L->State == (uint8)EPlayerLaw::Outlaw && (!Keeper || FindFact(World, Keeper->Identity.Id, EFactType::Outlaw, Player));
	}

	// Combien il en veut, et jusqu'ou il paierait l'unite.
	void PtrBuyerView(const FSimWorld& World, const FSimLocation& L, FGoodIndex Good, int32& Want, int64& Unit)
	{
		Want = 0;
		Unit = 0;
		if (L.Id == World.Eco.Hall)
		{
			const int64 Quote = HallQuote(World, Good, 0) * (PtrOne - World.Economy.HallMarginPerMille) / PtrOne;
			if (Quote > 0) { Want = World.PlayerTrade.MaxQuantity; Unit = FMath::Min(Quote, FMath::Max<int64>(1, GoingPrice(World, Good) * 9 / 10)); }
			return;
		}
		FSimWants Wants;
		if (L.Kind == ELocationKind::House) { if (L.Mouths > 0) { HomeWants(World, L, CountHomeFood(World, L), Wants); } } else { ShopWants(World, L, Wants); }
		for (const FSimWant& W : Wants) { if (W.Good == Good && W.Quantity > Want) { Want = W.Quantity; Unit = BuyerLimit(World, Good, W.Urgency); } }
		if (Want > 0 || L.Kind != ELocationKind::Workplace || !L.Job.IsValid()) { return; }
		// Le forgeron reprend une faux, au prix d'un marchand.
		const FSimJobDef* Job = FindJob(World, L.Job);
		if (!Job || !Job->CatalogJobIndex.IsValid()) { return; }
		for (const FRecipeIndex RI : World.Catalog->Job(Job->CatalogJobIndex).Recipes)
		{
			if (World.Catalog->Recipe(RI).Outputs.ContainsByPredicate([Good](const FSimQuantity& Q) { return Q.Good == Good; })) { Want = 5; Unit = FMath::Max<int64>(1, GoingPrice(World, Good) * World.PlayerTrade.RetailPerMille / PtrOne); }
		}
	}
	// Ce qu'il paie quand on lui en apporte beaucoup : chaque unite vaut un peu moins que la precedente.
	int64 PtrFallingWorth(int64 Unit, int32 Quantity, int64 Supply)
	{
		int64 Sum = 0;
		Supply = FMath::Max<int64>(1, Supply);
		for (int32 i = 1; i <= Quantity; ++i) { Sum += Unit * Supply / (Supply + i); }
		return Sum;
	}

	// Il vide le marche : ceux qui comptent sur ce grain le regardent autrement.
	void PtrHoardSeen(FSimWorld& World, FNpcId Player, int32 Quantity, int64 Supply)
	{
		FSimPlayerSeen& Seen = PtrSeen(World, Player);
		if (PtrToday(World) - Seen.GrainDay >= 30) { Seen.GrainDay = PtrToday(World); Seen.GrainKg = 0; }
		const int64 All = FMath::Max<int64>(1, Supply + Seen.GrainKg);
		Seen.GrainKg += Quantity;
		if (Seen.GrainKg * PtrOne < All * World.PlayerTrade.HoardPerMille) { return; }
		const int32 Hurt = -FMath::Clamp((int32)((int64)Quantity * 60 / All), 1, 60);
		for (const FSimLocation& H : World.Locations)
		{
			const FNpcId Head = H.Kind == ELocationKind::House && H.Mouths > 0 ? HouseholdHead(World, H.Id) : FNpcId();
			if (PtrLive(World, Head)) { MergeOpinion(World, Head, Player, EOpinionReason::BadBoss, Hurt, 70, SimTime::Year); }
		}
	}
}

bool PlayerTradeOn(const FSimWorld& World) { return World.PlayerTrade.bEnabled && MarketOn(World) && PlayersOn(World); }

int64 RisingCost(int64 Unit, int32 Quantity, int64 Supply, int32 MaxRise)
{
	int64 Sum = 0;
	Supply = FMath::Max<int64>(1, Supply);
	const int64 Most = Unit * (PtrOne + MaxRise) / PtrOne;
	for (int32 i = 0; i < Quantity; ++i)
	{
		const int64 Left = Supply - i;
		Sum += Left > 0 ? FMath::Min(Most, FMath::DivideAndRoundUp<int64>(Unit * Supply, Left)) : Most;
	}
	return Sum;
}

FTradeAnswer PlayerTrade(FSimWorld& World, FNpcId Player, FLocationId Place, const FTradeOffer& Offer)
{
	const FPlayerTradeRules& Rules = World.PlayerTrade;
	FTradeAnswer Answer;
	Answer.Good = Offer.Good;
	Answer.Quantity = Offer.Quantity;
	FNpcRecord* Me = PtrPlayer(World, Player);
	FSimLocation* L = SimStock::Find(World, Place);
	const FGoodIndex Good = World.Catalog.IsValid() ? World.Catalog->FindGood(Offer.Good) : FGoodIndex();
	if (!PlayerTradeOn(World) || !Me || !L || Offer.Act >= ETradeAct::Count) { return Answer; }
	if (Offer.Act == ETradeAct::Leave) { Answer.Reply = ETradeReply::Bye; return Answer; }   // le marchandage reste ecrit : le rouvrir ne redonne pas quatre essais
	// Tout ce qui vient de dehors est borne ici, une fois.
	if (!Good.IsValid() || World.Catalog->Good(Good).WeightG <= 0 || Offer.Quantity <= 0 || Offer.Quantity > Rules.MaxQuantity || Offer.Price < 0 || Offer.Price > 1000000000) { return Answer; }

	const FNpcRecord* Keeper = PtrKeeper(World, *L);
	if (!Keeper && L->Id != World.Eco.Hall) { Answer.Reply = ETradeReply::NotSold; return Answer; }
	const FNpcId KeeperId = Keeper ? Keeper->Identity.Id : FNpcId();
	const int32 Opinion = Keeper ? FMath::Clamp(GetOpinion(World, KeeperId, Player, World.Now), -100, 100) : 0;
	if (Opinion <= World.Market.RefuseOpinion) { Answer.Reply = ETradeReply::Enemy; return Answer; }
	int32 Hard = PtrOne;
	if (PtrOutlawKnown(World, Player, Keeper))
	{
		if (PtrTrait(World, Keeper, EPersonalityAxis::Honesty) > -30) { Answer.Reply = ETradeReply::Outlaw; return Answer; }
		Hard = Rules.OutlawPerMille;
	}

	int32 At = PtrDealAt(World, Player, Place, Offer.Good, Offer.bSell);
	if (At != INDEX_NONE && World.PlayerDeals[At].Day != PtrToday(World)) { World.PlayerDeals.RemoveAt(At); At = INDEX_NONE; }
	if (At != INDEX_NONE && World.PlayerDeals[At].bClosed) { Answer.Reply = ETradeReply::Closed; return Answer; }

	const int32 Stall = PtrStallAt(World, Place);
	const int32 Seller = FindSeller(World, Place, Good);
	if (Offer.Act == ETradeAct::Order)
	{
		if (Offer.bSell) { return Answer; }
		// Prix 0 : combien ? Avec un prix : d'accord, si ce prix couvre bien la commande.
		FOrderQuote Quote;
		const EOrderAnswer Said = Seller == INDEX_NONE ? EOrderAnswer::No : PlayerOrders(World, *Me, Seller, Offer.Quantity, Offer.Price, Quote);
		Answer.Quantity = Quote.Quantity;
		Answer.Price = Quote.Price;
		Answer.Days = Quote.Days;
		Answer.Reply = Said == EOrderAnswer::Done ? ETradeReply::Ordered : Said == EOrderAnswer::Quote ? ETradeReply::Price : Said == EOrderAnswer::Poor ? ETradeReply::TooPoor : ETradeReply::NotSold;
		return Answer;
	}

	// --- Ce qu'il lui faut, ou ce qu'il paierait. Cela reste dans cette fonction. ---
	const int32 Q = Offer.Quantity;
	const int64 Supply = PtrSupply(World, Good);
	int64 Limit = 0;
	if (!Offer.bSell)
	{
		int32 Free = 0, Dear = 0;
		PtrHave(World, *L, Stall, Seller, Good, Free, Dear);
		if (Free + Dear < Q) { Answer.Reply = ETradeReply::NotSold; Answer.Quantity = Free + Dear; return Answer; }
		const int64 Price = Seller != INDEX_NONE ? World.Sellers[Seller].Price : GoingPrice(World, Good);
		const int64 Unit = FMath::Max<int64>(1, FMath::DivideAndRoundUp<int64>(Price * (PtrOne - 2 * Opinion) / PtrOne * Hard, PtrOne));
		const int32 AtPrice = FMath::Min(Q, Free);
		Limit = RisingCost(Unit, AtPrice, FMath::Max<int64>(Supply, Free), Rules.MaxRise) + (Q - AtPrice) * Unit * Rules.ReserveTimes;
	}
	else
	{
		if (CountPlayerGood(World, Player, Offer.Good) < Q) { Answer.Reply = ETradeReply::TooFew; return Answer; }
		int32 Want = 0;
		int64 Unit = 0;
		PtrBuyerView(World, *L, Good, Want, Unit);
		if (Want < Q) { Answer.Reply = ETradeReply::NotSold; Answer.Quantity = Want; return Answer; }
		Limit = PtrFallingWorth(Unit * (PtrOne + 2 * Opinion) / PtrOne * PtrOne / Hard, Q, FMath::Max<int64>(Supply, 10));
		// Un marchand ne reprend pas au-dessus de ce qu'il demanderait lui-meme une fois l'objet de retour en rayon :
		// sinon, vider un petit etal ferait monter le prix, et le lui revendre rapporterait.
		if (Seller != INDEX_NONE)
		{
			int64 Shelf = 0;
			for (int32 i = 1; i <= Q; ++i) { Shelf += (int64)World.Sellers[Seller].Price * FMath::Max<int64>(1, Supply) / (FMath::Max<int64>(1, Supply) + i); }
			Limit = FMath::Min(Limit, Shelf * (PtrOne - FMath::Abs(2 * Opinion)) / PtrOne);
		}
		if (Limit <= 0) { Answer.Reply = ETradeReply::NotSold; Answer.Quantity = 0; return Answer; }
		if (L->Money <= 0) { Answer.Reply = ETradeReply::ShopPoor; return Answer; }
		Limit = FMath::Min(Limit, L->Money);
	}

	auto Toned = [&](int64 Value, int32 Rude) -> int64           // plus cher a l'achat, moins bien paye a la vente
	{
		const int32 Tone = PtrOne + FMath::Min(Rules.RudeMax, Rules.RudeStep * Rude);
		return Offer.bSell ? FMath::Max<int64>(1, Value * PtrOne / Tone) : FMath::DivideAndRoundUp<int64>(Value * Tone, PtrOne);
	};
	const int64 Opening = FMath::Max<int64>(1, Limit * (Offer.bSell ? World.Market.BidPerMille : World.Market.AskPerMille) / PtrOne);

	if (At == INDEX_NONE)
	{
		if (Offer.Act == ETradeAct::Accept || Offer.Act == ETradeAct::Refuse) { return Answer; }   // il n'a rien annonce : un double clic, ou un faux client
		FSimPlayerDeal New;
		New.Player = Player;
		New.Place = Place;
		New.Good = Offer.Good;
		New.bSell = Offer.bSell;
		New.Day = PtrToday(World);
		New.Quantity = Q;
		New.Ask = Opening;
		At = World.PlayerDeals.Add(New);
	}
	FSimPlayerDeal& D = World.PlayerDeals[At];
	if (D.Quantity != Q)
	{
		if (Offer.Act == ETradeAct::Accept) { return Answer; }   // d'accord, mais pour autre chose que ce qui a ete dit
		D.Quantity = Q;                                          // une autre quantite, un autre prix. Les essais, eux, restent comptes
		D.Ask = Toned(Opening, D.Rude);
	}
	if (Offer.bRude)
	{
		++World.PlayerTradeStats.Rude;
		const bool bCalm = PtrTrait(World, Keeper, EPersonalityAxis::Discipline) >= 50;
		if (Keeper) { MergeOpinion(World, KeeperId, Player, EOpinionReason::Slander, -2, 20, SimTime::Year); }
		if (!bCalm && PtrTrait(World, Keeper, EPersonalityAxis::Ambition) >= 50) { D.bClosed = true; Answer.Reply = ETradeReply::Angry; return Answer; }   // un orgueilleux
		if (!bCalm && D.Rude < 3)
		{
			const int32 Was = PtrOne + FMath::Min(Rules.RudeMax, Rules.RudeStep * D.Rude);
			const int32 Now = PtrOne + FMath::Min(Rules.RudeMax, Rules.RudeStep * ++D.Rude);
			D.Ask = Offer.bSell ? FMath::Max<int64>(1, D.Ask * Was / Now) : FMath::DivideAndRoundUp<int64>(D.Ask * Now, Was);
			Answer.bRaised = true;
		}
	}
	const int64 S = Toned(Limit, D.Rude);
	D.Ask = Offer.bSell ? FMath::Min(D.Ask, S) : FMath::Max(D.Ask, S);   // son stock a pu changer depuis tout a l'heure

	int64 Total = 0;
	Answer.Reply = ETradeReply::Price;                           // Ask, Refuse : il repete son prix, et cela ne compte pas
	if (Offer.Act == ETradeAct::Accept) { Total = D.Ask; }
	else if (Offer.Act == ETradeAct::Offer)
	{
		if (D.Offers >= Rules.Offers) { D.bClosed = true; ++World.PlayerTradeStats.Closed; Answer.Reply = ETradeReply::Closed; return Answer; }
		const int64 P = Offer.Price;
		if (!Offer.bSell && Me->State.Money < FMath::Min(P, D.Ask)) { Answer.Reply = ETradeReply::TooPoor; Answer.Price = D.Ask; Answer.OffersLeft = Rules.Offers - D.Offers; return Answer; }
		const bool bLast = ++D.Offers >= Rules.Offers;
		if (!Offer.bSell)
		{
			if (P >= D.Ask) { Total = D.Ask; }
			else if (P >= S && (bLast || P * PtrOne >= D.Ask * 950)) { Total = P; }
			else { D.Ask = FMath::Max(S, D.Ask - (D.Ask - FMath::Max(S, P)) * PtrYield(World, Keeper) / PtrOne); }
		}
		else
		{
			if (P <= D.Ask) { Total = D.Ask; }                   // il allait donner plus : il le donne
			else if (P <= S && (bLast || P * 950 <= D.Ask * PtrOne)) { Total = P; }
			else { D.Ask = FMath::Min(S, D.Ask + (FMath::Min(S, P) - D.Ask) * PtrYield(World, Keeper) / PtrOne); }
		}
		Answer.Reply = bLast ? ETradeReply::LastWord : ETradeReply::Counter;
	}
	Answer.Price = D.Ask;
	Answer.OffersLeft = Rules.Offers - D.Offers;
	if (Total <= 0) { return Answer; }

	// --- Affaire faite : un seul endroit deplace les biens et l'argent. ---
	Answer.Price = Total;
	if (!Offer.bSell)
	{
		if (Me->State.Money < Total) { Answer.Reply = ETradeReply::TooPoor; return Answer; }
		FSimLocation Shelf;                                      // l'etal n'est pas un lieu : on lui en prete un
		TArray<FSimStockLine>& From = Stall != INDEX_NONE ? World.Stalls[Stall].Stock : L->Stock;
		Swap(Shelf.Stock, From);
		const int32 Got = SimStock::Take(Shelf, Good, Q);
		Swap(Shelf.Stock, From);
		check(Got == Q);                                         // compte juste au-dessus
		AddPlayerGood(World, Player, Offer.Good, Q);
		Me->State.Money -= Total;
		L->Money += Total;
		if (Seller != INDEX_NONE)
		{
			FSimSellerPrice& P = World.Sellers[Seller];
			P.Sold = (uint16)FMath::Min<int32>(MAX_uint16, P.Sold + Q);
			P.Offer = FMath::Max(0, P.Offer - Q);
		}
		const int64 Before = FMath::Max<int64>(Supply, Q);
		PtrMovePrices(World, Good, Before, Before - Q);
		if (Stall != INDEX_NONE) { LordTax(World, *L, ETaxKind::Market, Total); }
		if (World.Eco.CropOf(Good) != ECrop::None) { PtrHoardSeen(World, Player, Q, Supply); }
	}
	else
	{
		if (L->Money < Total) { Answer.Reply = ETradeReply::ShopPoor; return Answer; }
		AddPlayerGood(World, Player, Offer.Good, -Q);
		SimStock::Add(World, *L, Good, Q);
		L->Money -= Total;
		Me->State.Money += Total;
		PtrMovePrices(World, Good, FMath::Max<int64>(Supply, 10), FMath::Max<int64>(Supply, 10) + Q);
		++World.PlayerTradeStats.Sold;
	}
	++World.PlayerTradeStats.Deals;
	if (Keeper) { MergeOpinion(World, KeeperId, Player, EOpinionReason::GoodDeal, 1, 10, SimTime::Year); }
	if (World.PlayerTradeStats.Story.IsEmpty())
	{
		World.PlayerTradeStats.Story = FString::Printf(TEXT("Le joueur %u %s %d %s, lieu %u, pour %lld deniers."), Player.Value, Offer.bSell ? TEXT("vend") : TEXT("achete"), Q, *Offer.Good.ToString(), Place.Value, (long long)Total);
	}
	World.PlayerDeals.RemoveAt(At);                              // un second clic ne trouvera plus rien
	Answer.Reply = ETradeReply::Deal;
	return Answer;
}

void PlayerSees(const FSimWorld& World, FLocationId Place, TArray<FTradeShelf>& Out)
{
	Out.Reset();
	const FSimLocation* L = FindLocation(World, Place);
	if (!PlayerTradeOn(World) || !L) { return; }
	const int32 Stall = PtrStallAt(World, Place);
	for (int32 i = 0; i < World.Sellers.Num(); ++i)
	{
		const FSimSellerPrice& P = World.Sellers[i];
		if (P.Place != Place || World.Catalog->Good(P.Good).WeightG <= 0) { continue; }
		int32 Free = 0, Dear = 0;
		PtrHave(World, *L, Stall, i, P.Good, Free, Dear);
		if (Free > 0) { Out.Add({ World.Catalog->Good(P.Good).Id, Free, FMath::Max<int64>(1, (int64)P.Price * World.Market.AskPerMille / PtrOne) }); }
	}
}

int64 PriceHeard(const FSimWorld& World, FNpcId Npc, FName Good)
{
	const FNpcRecord* R = PtrLive(World, Npc);
	const FGoodIndex G = World.Catalog.IsValid() ? World.Catalog->FindGood(Good) : FGoodIndex();
	if (!R || !G.IsValid() || R->GetAgeYears(World.Now) < 12) { return 0; }
	// Le meme se trompe de la meme facon toute la semaine : on ne gagne rien a lui redemander.
	const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)Npc.Value), ((uint64)(PtrToday(World) / 7) << 20) ^ (uint64)G.Value);
	const int32 Error = 150 + FMath::Max(0, -PersonalityAt(World, *R, EPersonalityAxis::Honesty)) * 2;
	return FMath::Max<int64>(1, GoingPrice(World, G) * (PtrOne - Error + (int32)(Key % (uint64)(2 * Error + 1))) / PtrOne);
}

// =====================================================================
//  Porter
// =====================================================================
const FSimPlayerTask* FindPlayerTask(const FSimWorld& World, FNpcId Player) { return World.PlayerTasks.FindByPredicate([Player](const FSimPlayerTask& T) { return T.Player == Player; }); }

bool PlayerTakesTask(FSimWorld& World, FNpcId Player, FLocationId Employer)
{
	const FSimLocation* L = FindLocation(World, Employer);
	if (!PlayerTradeOn(World) || !PtrPlayer(World, Player) || !L || L->Id == World.Eco.Hall || FindPlayerTask(World, Player)) { return false; }
	const FNpcRecord* Keeper = PtrKeeper(World, *L);
	if (!Keeper || GetOpinion(World, Keeper->Identity.Id, Player, World.Now) <= -20 || PtrOutlawKnown(World, Player, Keeper)) { return false; }
	FSimWants Wants;
	if (L->Kind == ELocationKind::House) { HomeWants(World, *L, CountHomeFood(World, *L), Wants); } else { ShopWants(World, *L, Wants); }
	const FSimWant* Best = nullptr;
	FLocationId From;
	for (const FSimWant& W : Wants)
	{
		if (!W.Good.IsValid() || World.Catalog->Good(W.Good).WeightG <= 0 || (Best && W.Urgency <= Best->Urgency)) { continue; }
		const FMarketFind F = MarketFind(World, Employer, W.Good, false);
		if (F.Offer <= 0 || F.Place == Employer) { continue; }
		// Il ne fait pas porter ce qu'il refuserait d'acheter : le premier prix demande, il le paierait ; et l'autre veut bien lui vendre.
		const int64 First = FMath::DivideAndRoundUp<int64>((int64)F.Ask * World.Market.AskPerMille, PtrOne);
		if (BuyerLimit(World, W.Good, W.Urgency) < First || L->Money < 2 * First) { continue; }
		const FSimLocation* Shop = FindLocation(World, F.Place);
		const FNpcRecord* Seller = Shop ? PtrKeeper(World, *Shop) : nullptr;
		if (Seller && GetOpinion(World, Seller->Identity.Id, Keeper->Identity.Id, World.Now) <= World.Market.RefuseOpinion) { continue; }
		Best = &W;
		From = F.Place;
	}
	if (!Best) { return false; }
	FSimPlayerTask T;
	T.Player = Player;
	T.From = From;
	T.To = Employer;
	T.Good = World.Catalog->Good(Best->Good).Id;
	T.Kg = FMath::Max(1, (int32)(FMath::Min<int64>(World.Economy.PersonLoadG, (int64)Best->Quantity * World.Catalog->Good(Best->Good).WeightG) / 1000));
	T.Pay = (int32)FMath::Max<int64>(1, (int64)(World.PlayerTrade.CarryBase + World.PlayerTrade.CarryPerKg * T.Kg) * World.MarketLevel / PtrOne);
	T.Until = World.Now + World.PlayerTrade.CarryHours * SimTime::Hour;
	if (L->Money < T.Pay * 2) { return false; }                  // il ne promet pas ce qu'il n'a pas
	World.PlayerTasks.Add(T);
	return true;
}

int32 PlayerCarries(FSimWorld& World, FNpcId Player, FLocationId Where)
{
	const int32 At = World.PlayerTasks.IndexOfByPredicate([Player](const FSimPlayerTask& T) { return T.Player == Player; });
	FNpcRecord* Me = PtrPlayer(World, Player);
	if (At == INDEX_NONE || !Me || !PlayerTradeOn(World)) { return 0; }
	if (World.Now > World.PlayerTasks[At].Until) { World.PlayerTasks.RemoveAt(At); return -1; }
	FSimPlayerTask& T = World.PlayerTasks[At];
	if (!T.bLoaded) { T.bLoaded = Where == T.From; return 0; }
	if (Where != T.To) { return 0; }
	// La marchandise change de maison ici, par la meme regle que pour un habitant : l'employeur paie le vendeur, puis le porteur.
	const FSimPlayerTask Was = T;
	World.PlayerTasks.RemoveAt(At);
	const int32 Grams = ExecuteErrand(World, Was.From, Was.To);
	FSimLocation* To = SimStock::Find(World, Was.To);
	if (Grams <= 0 || !To) { return -1; }                        // il n'y avait plus rien
	const int32 Pay = (int32)FMath::Clamp<int64>((int64)Was.Pay * FMath::Min(Grams, Was.Kg * 1000) / (Was.Kg * 1000), 0, FMath::Max<int64>(0, To->Money));
	To->Money -= Pay;
	Me->State.Money += Pay;
	++World.PlayerTradeStats.Carried;
	if (const FNpcRecord* Keeper = PtrKeeper(World, *To)) { MergeOpinion(World, Keeper->Identity.Id, Player, EOpinionReason::GoodDeal, 3, 12, SimTime::Year); }
	return Pay;
}

// =====================================================================
//  Preter, emprunter
// =====================================================================
namespace
{
	int32 PtrLoanAt(const FSimWorld& World, FNpcId Player, FNpcId Npc, bool bPlayerLends)
	{
		return World.PlayerLoans.IndexOfByPredicate([&](const FSimPlayerLoan& X) { return X.Player == Player && X.Npc == Npc && X.bPlayerLends == bPlayerLends; });
	}
	FSimLocation* PtrHome(FSimWorld& World, FNpcId Npc) { const FNpcRecord* R = PtrLive(World, Npc); return R && R->GetAgeYears(World.Now) >= 16 ? SimStock::Find(World, R->State.Home) : nullptr; }
	void PtrAddLoan(FSimWorld& World, FNpcId Player, FNpcId Npc, bool bPlayerLends, int32 Deniers)
	{
		FSimPlayerLoan& X = World.PlayerLoans.AddDefaulted_GetRef();
		X.Player = Player;
		X.Npc = Npc;
		X.bPlayerLends = bPlayerLends;
		X.Amount = Deniers;
		X.DueDay = PtrToday(World) + World.PlayerTrade.LoanDays;
	}
}

bool PlayerLends(FSimWorld& World, FNpcId Player, FNpcId Npc, int32 Deniers)
{
	FNpcRecord* Me = PtrPlayer(World, Player);
	FSimLocation* Home = PtrHome(World, Npc);
	if (!PlayerTradeOn(World) || !Me || !Home || Deniers <= 0 || Me->State.Money < Deniers || PtrLoanAt(World, Player, Npc, true) != INDEX_NONE) { return false; }
	// Il n'accepte que s'il en a besoin, et pas plus qu'il ne pourra rendre.
	if (Home->Money >= PtrWage(World) * 30 || Deniers > PtrWage(World) * World.PlayerTrade.LoanMaxDays || GetOpinion(World, Npc, Player, World.Now) <= -20) { return false; }
	Me->State.Money -= Deniers;
	Home->Money += Deniers;
	PtrAddLoan(World, Player, Npc, true, Deniers);
	MergeOpinion(World, Npc, Player, EOpinionReason::GoodDeal, 4, 15, SimTime::Year);
	++World.PlayerTradeStats.Lent;
	return true;
}

bool PlayerBorrows(FSimWorld& World, FNpcId Player, FNpcId Npc, int32 Deniers)
{
	FNpcRecord* Me = PtrPlayer(World, Player);
	FSimLocation* Home = PtrHome(World, Npc);
	if (!PlayerTradeOn(World) || !Me || !Home || Deniers <= 0 || FindPlayerLaw(World, Player) || PtrLoanAt(World, Player, Npc, false) != INDEX_NONE) { return false; }
	int64 Owed = Deniers;
	for (const FSimPlayerLoan& X : World.PlayerLoans) { Owed += X.Player == Player && !X.bPlayerLends ? X.Amount : 0; }
	// Ce que le joueur a fait, pas son caractere : le sien est neutre et plait a tout le monde.
	if (GetOpinionExcept(World, Npc, Player, World.Now, EOpinionReason::Compatibility) < 10 || FindFact(World, Npc, EFactType::DoesNotPay, Player) || Owed > PtrWage(World) * World.PlayerTrade.LoanMaxDays || Home->Money < (int64)Deniers * 4) { return false; }
	Home->Money -= Deniers;
	Me->State.Money += Deniers;
	PtrAddLoan(World, Player, Npc, false, Deniers);
	++World.PlayerTradeStats.Borrowed;
	return true;
}

int32 PlayerRepays(FSimWorld& World, FNpcId Player, FNpcId Npc)
{
	FNpcRecord* Me = PtrPlayer(World, Player);
	const int32 At = PtrLoanAt(World, Player, Npc, false);
	FSimLocation* Home = PtrHome(World, Npc);
	if (!Me || !Home || At == INDEX_NONE) { return 0; }
	const int32 Pay = (int32)FMath::Clamp<int64>(Me->State.Money, 0, World.PlayerLoans[At].Amount);
	Me->State.Money -= Pay;
	Home->Money += Pay;
	World.PlayerLoans[At].Amount -= Pay;
	if (World.PlayerLoans[At].Amount <= 0)
	{
		World.PlayerLoans.RemoveAt(At);
		MergeOpinion(World, Npc, Player, EOpinionReason::DebtPaid, 6, 15, 5 * SimTime::Year);
	}
	return Pay;
}

void PlayerIsHere(FSimWorld& World, FNpcId Player) { if (PtrPlayer(World, Player)) { PtrSeen(World, Player).Day = PtrToday(World); } }

void PlayerTradeDay(FSimWorld& World)
{
	if (!PlayerTradeOn(World)) { return; }
	const int32 Today = PtrToday(World);
	World.PlayerDeals.RemoveAll([Today](const FSimPlayerDeal& D) { return D.Day < Today; });
	World.PlayerTasks.RemoveAll([&World](const FSimPlayerTask& T) { return World.Now > T.Until; });
	for (int32 i = 0; i < World.PlayerLoans.Num(); ++i)
	{
		FSimPlayerLoan& X = World.PlayerLoans[i];
		FNpcRecord* Me = PtrPlayer(World, X.Player);
		FSimLocation* Home = PtrHome(World, X.Npc);
		if (!Me || !Home) { World.PlayerLoans.RemoveAt(i--); continue; }   // une dette meurt avec l'homme, comme pour les habitants
		if (Today < X.DueDay) { continue; }
		if (X.bPlayerLends)
		{
			const int32 Pay = (int32)FMath::Clamp<int64>(Home->Money - PtrWage(World) * 5, 0, X.Amount);
			Home->Money -= Pay;
			Me->State.Money += Pay;
			X.Amount -= Pay;
			if (X.Amount <= 0) { World.PlayerLoans.RemoveAt(i--); continue; }
			X.DueDay = Today + 30;                               // il n'a pas tout : il rendra le reste
			X.Delays = (uint8)FMath::Min(250, X.Delays + 1);
			continue;
		}
		if (Today == X.DueDay)
		{
			MergeOpinion(World, X.Npc, X.Player, EOpinionReason::UnpaidDebt, -15, 40, 5 * SimTime::Year);
			WitnessFact(World, X.Npc, EFactType::DoesNotPay, X.Player, X.Npc.Value);
		}
		// Une panne ne fait pas un voleur : absent, on l'attend trois jours reels.
		const int32 Away = Today - PtrSeen(World, X.Player).Day;
		if (Today < X.DueDay + World.PlayerTrade.GraceDays || (Away > 1 && Away < World.PlayerTrade.AbsentDays)) { continue; }
		++World.PlayerTradeStats.Complaints;
		FSimCase Case;
		Case.Fact = EFactType::DoesNotPay;
		Case.Victim = X.Npc;
		Case.Value = X.Amount;
		SummonPlayer(World, X.Player, Case);
		World.PlayerLoans.RemoveAt(i--);                         // l'amende contient la dette : il ne paiera pas deux fois
	}
	PlayerShopDay(World);
}

bool PlayerExtracts(FSimWorld& World, FNpcId Player, FName Good, int32 Quantity)
{
	const FGoodIndex G = World.Catalog.IsValid() ? World.Catalog->FindGood(Good) : FGoodIndex();
	FSimGoodLedger* Ledger = G.IsValid() ? SimStock::Ledger(World, G) : nullptr;
	if (!PlayerTradeOn(World) || !PtrPlayer(World, Player) || !Ledger || Quantity <= 0 || Quantity > 1000 || World.Catalog->Good(G).WeightG <= 0) { return false; }
	Ledger->Produced += Quantity;
	AddPlayerGood(World, Player, Good, Quantity);
	return true;
}

int32 BreakStock(FSimWorld& World, FLocationId Place, int32 PerMille)
{
	FSimLocation* L = SimStock::Find(World, Place);
	if (!L || !World.Catalog.IsValid() || PerMille <= 0) { return 0; }
	PerMille = FMath::Min(PerMille, PtrOne);
	int32 Lost = 0;
	for (int32 g = 0; g < World.Catalog->Goods.Num(); ++g)
	{
		const FGoodIndex Good = FGoodIndex::Make(g);
		if (World.Catalog->Good(Good).WeightG <= 0) { continue; }   // une bete s'enfuit
		if (const int32 Gone = (int32)((int64)SimStock::Count(*L, Good) * PerMille / PtrOne); Gone > 0) { Lost += SimStock::Destroy(World, *L, Good, Gone); }
	}
	return Lost;
}

bool ValidatePlayerTrade(const FSimWorld& World, FString& OutError)
{
	for (const FSimPlayerDeal& D : World.PlayerDeals) { if (!IsPlayerCharacter(World, D.Player) || D.Quantity <= 0 || D.Ask <= 0 || D.Offers > World.PlayerTrade.Offers || D.Rude > 3) { OutError = TEXT("marchandage de joueur incoherent"); return false; } }
	for (const FSimPlayerTask& T : World.PlayerTasks) { if (!IsPlayerCharacter(World, T.Player) || T.Kg <= 0 || T.Pay <= 0 || T.From == T.To) { OutError = TEXT("portage incoherent"); return false; } }
	for (const FSimPlayerLoan& X : World.PlayerLoans) { if (!IsPlayerCharacter(World, X.Player) || X.Amount <= 0 || X.Player == X.Npc) { OutError = TEXT("pret de joueur incoherent"); return false; } }
	for (const FNpcRecord& R : World.Population) { if (R.Identity.Kind == ENpcKind::PlayerCharacter && R.State.Money < 0) { OutError = FString::Printf(TEXT("joueur %u : bourse sous zero"), R.Identity.Id.Value); return false; } }
	return ValidatePlayerShops(World, OutError);
}

FString DescribePlayerTrade(const FSimWorld& World)
{
	const FPlayerTradeStats& S = World.PlayerTradeStats;
	return FString::Printf(TEXT("Joueurs : %lld affaires dont %lld ventes, %lld vendeurs lasses, %lld paroles desagreables ; %lld charges portees ; %lld prets, %lld emprunts, %lld plaintes. %s\n%s"),
		(long long)S.Deals, (long long)S.Sold, (long long)S.Closed, (long long)S.Rude, (long long)S.Carried, (long long)S.Lent, (long long)S.Borrowed, (long long)S.Complaints, *S.Story, *DescribePlayerShops(World));
}

void SerializePlayerTradeBlock(FArchive& Ar, FSimWorld& World)
{
	auto Rows = [&Ar](auto& Array, auto Each)
	{
		int32 Num = Array.Num();
		Ar << Num;
		if (Ar.IsLoading())
		{
			if (Num < 0 || Num > 100000) { Ar.SetError(); return; }
			Array.Reset();
			Array.SetNum(Num);
		}
		for (auto& X : Array) { Each(X); }
	};
	Rows(World.PlayerDeals, [&Ar](FSimPlayerDeal& D)
	{
		Ar << D.Player << D.Place;
		SimArchive::SerializeName(Ar, D.Good);
		Ar << D.Day << D.Quantity << D.Ask << D.Offers << D.Rude << D.bSell << D.bClosed;
	});
	Rows(World.PlayerTasks, [&Ar](FSimPlayerTask& T)
	{
		Ar << T.Player << T.From << T.To;
		SimArchive::SerializeName(Ar, T.Good);
		Ar << T.Kg << T.Pay << T.Until << T.bLoaded;
	});
	Rows(World.PlayerLoans, [&Ar](FSimPlayerLoan& X) { Ar << X.Player << X.Npc << X.Amount << X.DueDay << X.Delays << X.bPlayerLends; });
	Rows(World.PlayerSeen, [&Ar](FSimPlayerSeen& S) { Ar << S.Player << S.Day << S.GrainKg << S.GrainDay; });
	Rows(World.PlayerShops, [&Ar](FSimPlayerShop& S) { SerializePlayerShop(Ar, S); });
}
