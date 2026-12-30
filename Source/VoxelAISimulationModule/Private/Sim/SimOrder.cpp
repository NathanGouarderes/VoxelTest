#include "Sim/SimOrder.h"
#include "Sim/SimWorld.h"
#include "Sim/SimDailyLife.h"
#include "Sim/SimPlayerCrime.h"

// Phase 10B : les commandes. Noms prefixes "Ord".
namespace
{
	constexpr int32 OrdOne = 1000;
	int32 OrdToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
	const FNpcRecord* OrdLive(const FSimWorld& World, FNpcId Id)
	{
		const FNpcRecord* R = Id.IsValid() ? World.FindNpc(Id) : nullptr;
		return R && IsSimulatedNpc(*R) ? R : nullptr;
	}
	FLocationId OrdHome(const FSimWorld& World, const FSimOrder& O) { const FNpcRecord* R = OrdLive(World, O.Client); return R ? R->State.Home : FLocationId(); }
	int32 OrdWorkers(const FSimWorld& World, FLocationId Shop, FNpcId* First = nullptr)
	{
		int32 N = 0;
		for (const FNpcRecord& R : World.Population)
		{
			if (!IsSimulatedNpc(R) || FindWorkplaceOf(World, R) != Shop) { continue; }
			if (N++ == 0 && First) { *First = R.Identity.Id; }
		}
		return N;
	}
	const FSimJobCatalogDef* OrdJob(const FSimWorld& World, const FSimLocation& Shop)
	{
		const FSimJobDef* Job = Shop.Kind == ELocationKind::Workplace && Shop.Job.IsValid() ? FindJob(World, Shop.Job) : nullptr;
		return Job && Job->CatalogJobIndex.IsValid() ? &World.Catalog->Job(Job->CatalogJobIndex) : nullptr;
	}
	const FSimRecipeDef* OrdRecipe(const FSimWorld& World, const FSimJobCatalogDef& Job, FGoodIndex Good)
	{
		for (const FRecipeIndex RI : Job.Recipes)
		{
			const FSimRecipeDef& R = World.Catalog->Recipe(RI);
			if (R.Outputs.ContainsByPredicate([Good](const FSimQuantity& Q) { return Q.Good == Good; })) { return &R; }
		}
		return nullptr;
	}
	int32 OrdPerBatch(const FSimRecipeDef& R, FGoodIndex Good) { for (const FSimQuantity& Q : R.Outputs) { if (Q.Good == Good) { return FMath::Max(1, Q.Quantity); } } return 1; }
	void OrdGiveBack(FSimWorld& World, const FSimOrder& O)
	{
		FSimLocation* Shop = SimStock::Find(World, O.Workshop);
		FSimLocation* Home = SimStock::Find(World, OrdHome(World, O));
		if (Shop && Home && O.Material > 0) { SimStock::Move(World, *Shop, *Home, O.MaterialGood, O.Material); }
	}
}

int32 OrdersFor(const FSimWorld& World, FLocationId Workshop, FGoodIndex Good)
{
	int32 N = 0;
	for (const FSimOrder& O : World.Orders) { N += O.Workshop == Workshop && O.Good == Good ? O.Quantity : 0; }
	return N;
}

bool HasOrder(const FSimWorld& World, FLocationId Home, FGoodIndex Good)
{
	for (const FSimOrder& O : World.Orders) { if (O.Good == Good && OrdHome(World, O) == Home) { return true; } }
	return false;
}

FLocationId OrderToFetch(const FSimWorld& World, FLocationId Home)
{
	for (const FSimOrder& O : World.Orders) { if (O.State == (uint8)EOrderState::Ready && OrdHome(World, O) == Home) { return O.Workshop; } }
	return FLocationId();
}

bool PlaceOrder(FSimWorld& World, FSimLocation& Home, const FNpcRecord& Client, int32 Seller, int32 Quantity, int32 Urgency)
{
	const FOrderRules& Rules = World.Market.Order;
	if (!Rules.bEnabled || Home.Kind != ELocationKind::House || !World.Sellers.IsValidIndex(Seller) || Client.GetAgeYears(World.Now) < 16 || Client.State.Home != Home.Id) { return false; }
	const FSimSellerPrice& P = World.Sellers[Seller];
	FSimLocation* Shop = SimStock::Find(World, P.Place);
	const FSimJobCatalogDef* Job = Shop ? OrdJob(World, *Shop) : nullptr;
	const FSimRecipeDef* Recipe = Job && Shop->Id != World.RelaxLocation ? OrdRecipe(World, *Job, P.Good) : nullptr;
	// On commande un habit, un outil, un meuble. Pas du pain ni du bois.
	if (!Recipe || (int64)P.Price * OrdOne < (int64)World.Market.SmallDeal * World.MarketLevel || HasOrder(World, Home.Id, P.Good)) { return false; }
	int32 Waiting = 0, Before = 0;
	for (const FSimOrder& O : World.Orders) { if (O.Workshop == Shop->Id) { ++Waiting; Before += O.State != (uint8)EOrderState::Ready ? O.Quantity : 0; } }
	FNpcId MakerId;
	const int32 Workers = Waiting < Rules.MaxPerShop ? OrdWorkers(World, Shop->Id, &MakerId) : 0;
	const FNpcRecord* Maker = Workers > 0 ? World.FindNpc(MakerId) : nullptr;
	if (!Maker || Maker == &Client) { return false; }
	const int32 Opinion = FMath::Clamp(GetOpinion(World, MakerId, Client.Identity.Id, World.Now), -100, 100);
	if (Opinion <= World.Market.RefuseOpinion) { return false; }

	const int32 Q = FMath::Clamp(Quantity, 1, Rules.MaxQuantity);
	const int32 S = FMath::Max(1, (int32)((int64)P.Price * (OrdOne - 2 * Opinion) / OrdOne));
	const int32 Share = FMath::Clamp(Rules.AdvanceBase - 3 * Opinion, Rules.AdvanceMin, Rules.AdvanceMax);
	const int32 L = (int32)FMath::Min3<int64>(BuyerLimit(World, P.Good, Urgency), Home.Money * OrdOne / (Share * Q), MAX_int32 / 64);
	if (L < S) { return false; }
	const FHaggle H = HaggleOver(World.Market, S, L, 400, 400);
	if (!H.bDeal) { return false; }

	FSimOrder O;
	O.Client = Client.Identity.Id;
	O.Maker = MakerId;
	O.Workshop = Shop->Id;
	O.Good = P.Good;
	O.Quantity = (uint8)Q;
	O.Price = H.Price * Q;
	// Il apporte sa laine : elle est a lui, et le prix baisse d'autant.
	const int32 Batches = FMath::DivideAndRoundUp(Q, OrdPerBatch(*Recipe, P.Good));
	if (Recipe->Inputs.Num() == 1)
	{
		FSimQuantity In = Recipe->Inputs[0];
		int32 Need = In.Quantity * Batches;
		if (SimStock::Count(Home, In.Good) < Need)
		{
			const FSimRecipeDef* Sub = OrdRecipe(World, *Job, In.Good);
			if (Sub && Sub->Inputs.Num() == 1) { Need = FMath::DivideAndRoundUp(Need, OrdPerBatch(*Sub, In.Good)) * Sub->Inputs[0].Quantity; In = Sub->Inputs[0]; }
		}
		if (Need > 0 && Need <= 255 && SimStock::Count(Home, In.Good) >= Need)
		{
			O.Material = (uint8)SimStock::Move(World, Home, *Shop, In.Good, Need);
			O.MaterialGood = In.Good;
			O.Price = FMath::Max(O.Price / 2, O.Price - (int32)FMath::Min<int64>(MAX_int32 / 4, O.Material * GoingPrice(World, In.Good)));
			++World.OrderStats.OwnMaterial;
		}
	}
	O.Advance = (int32)((int64)O.Price * Share / OrdOne);
	PayMoney(Home, *Shop, O.Advance);
	// Son estimation : le travail deja promis, puis son caractere.
	const int32 PieceMinutes = Recipe->DurationMinutes / OrdPerBatch(*Recipe, P.Good);
	const int32 Days = Rules.Margin + FMath::DivideAndRoundUp((Before + Q) * PieceMinutes, 480 * Workers);
	const int32 Bend = Rules.CharacterPerMille * (PersonalityAt(World, *Maker, EPersonalityAxis::Discipline) - PersonalityAt(World, *Maker, EPersonalityAxis::Ambition)) / 200;
	O.DueDay = OrdToday(World) + FMath::Max(2, Days * (OrdOne + Bend) / OrdOne);
	World.Orders.Add(O);
	++World.OrderStats.Placed;
	if (World.OrderStats.Story.IsEmpty())
	{
		World.OrderStats.Story = FString::Printf(TEXT("%u commande %d %s a %u pour %d deniers, dont %d d'avance, promis dans %d jours."), O.Client.Value, Q, *World.Catalog->Good(O.Good).Id.ToString(), MakerId.Value, O.Price, O.Advance, O.DueDay - OrdToday(World));
	}
	return true;
}

EOrderAnswer PlayerOrders(FSimWorld& World, FNpcRecord& Client, int32 Seller, int32 Quantity, int64 Offered, FOrderQuote& Out)
{
	const FOrderRules& Rules = World.Market.Order;
	if (!Rules.bEnabled || !World.Sellers.IsValidIndex(Seller)) { return EOrderAnswer::No; }
	const FSimSellerPrice& P = World.Sellers[Seller];
	FSimLocation* Shop = SimStock::Find(World, P.Place);
	const FSimJobCatalogDef* Job = Shop ? OrdJob(World, *Shop) : nullptr;
	const FSimRecipeDef* Recipe = Job && Shop->Id != World.RelaxLocation ? OrdRecipe(World, *Job, P.Good) : nullptr;
	if (!Recipe || (int64)P.Price * OrdOne < (int64)World.Market.SmallDeal * World.MarketLevel) { return EOrderAnswer::No; }
	int32 Waiting = 0, Before = 0;
	for (const FSimOrder& O : World.Orders)
	{
		if (O.Client == Client.Identity.Id && O.Good == P.Good) { return EOrderAnswer::No; }   // une a la fois
		if (O.Workshop == Shop->Id) { ++Waiting; Before += O.State != (uint8)EOrderState::Ready ? O.Quantity : 0; }
	}
	FNpcId MakerId;
	const int32 Workers = Waiting < Rules.MaxPerShop ? OrdWorkers(World, Shop->Id, &MakerId) : 0;
	const FNpcRecord* Maker = Workers > 0 ? World.FindNpc(MakerId) : nullptr;
	const int32 Opinion = Maker ? FMath::Clamp(GetOpinion(World, MakerId, Client.Identity.Id, World.Now), -100, 100) : -100;
	if (!Maker || Opinion <= World.Market.RefuseOpinion) { return EOrderAnswer::No; }

	Out.Quantity = FMath::Clamp(Quantity, 1, Rules.MaxQuantity);
	const int64 Price = FMath::Max<int64>(1, (int64)P.Price * (OrdOne - 2 * Opinion) / OrdOne * 1200 / OrdOne) * Out.Quantity;   // un prix ferme, pas de marchandage
	if (Price > MAX_int32 / 4) { return EOrderAnswer::No; }
	Out.Price = (int32)Price;
	Out.Advance = (int32)(Price * FMath::Clamp(Rules.AdvanceBase - 3 * Opinion, Rules.AdvanceMin, Rules.AdvanceMax) / OrdOne);
	const int32 PieceMinutes = Recipe->DurationMinutes / OrdPerBatch(*Recipe, P.Good);
	const int32 Bend = Rules.CharacterPerMille * (PersonalityAt(World, *Maker, EPersonalityAxis::Discipline) - PersonalityAt(World, *Maker, EPersonalityAxis::Ambition)) / 200;
	Out.Days = FMath::Max(2, (Rules.Margin + FMath::DivideAndRoundUp((Before + Out.Quantity) * PieceMinutes, 480 * Workers)) * (OrdOne + Bend) / OrdOne);
	if (Offered < Price) { return EOrderAnswer::Quote; }
	if (Client.State.Money < Out.Advance) { return EOrderAnswer::Poor; }
	FSimOrder O;
	O.Client = Client.Identity.Id;
	O.Maker = MakerId;
	O.Workshop = Shop->Id;
	O.Good = P.Good;
	O.Quantity = (uint8)Out.Quantity;
	O.Price = Out.Price;
	O.Advance = Out.Advance;
	O.DueDay = OrdToday(World) + Out.Days;
	Client.State.Money -= O.Advance;
	Shop->Money += O.Advance;
	World.Orders.Add(O);
	++World.OrderStats.Placed;
	return EOrderAnswer::Done;
}

int32 PlayerFetchesOrders(FSimWorld& World, FNpcId Player, FLocationId Workshop)
{
	int32 Got = 0;
	FSimLocation* Shop = SimStock::Find(World, Workshop);
	FNpcRecord* Me = World.FindNpc(Player);
	for (int32 i = 0; Shop && Me && IsPlayerCharacter(World, Player) && i < World.Orders.Num(); ++i)
	{
		const FSimOrder O = World.Orders[i];
		if (O.State != (uint8)EOrderState::Ready || O.Workshop != Workshop || O.Client != Player || SimStock::Count(*Shop, O.Good) < O.Quantity) { continue; }
		const int32 Owed = O.Price - O.Advance;
		if (Me->State.Money < Owed) { continue; }              // il la garde, il reviendra
		Me->State.Money -= Owed;
		Shop->Money += Owed;
		AddPlayerGood(World, Player, World.Catalog->Good(O.Good).Id, SimStock::Take(*Shop, O.Good, O.Quantity));
		Got += O.Quantity;
		++World.OrderStats.Done;
		World.Orders.RemoveAt(i--);
	}
	return Got;
}

bool PlayerOrderReady(const FSimWorld& World, FNpcId Player) { return World.Orders.ContainsByPredicate([Player](const FSimOrder& O) { return O.Client == Player && O.State == (uint8)EOrderState::Ready; }); }

int32 FetchOrders(FSimWorld& World, FSimLocation& Home, FLocationId Workshop)
{
	int32 Grams = 0;
	FSimLocation* Shop = SimStock::Find(World, Workshop);
	for (int32 i = 0; Shop && i < World.Orders.Num(); ++i)
	{
		const FSimOrder O = World.Orders[i];
		if (O.State != (uint8)EOrderState::Ready || O.Workshop != Workshop || OrdHome(World, O) != Home.Id || SimStock::Count(*Shop, O.Good) < O.Quantity) { continue; }
		const int32 Owed = O.Price - O.Advance;
		const int32 Coins = (int32)FMath::Clamp<int64>(Home.Money, 0, Owed);
		if (Coins < Owed)
		{
			// Il manque de quoi payer : l'artisan fait credit, ou il garde l'objet.
			if (!OrdLive(World, O.Maker) || GetOpinion(World, O.Maker, O.Client, World.Now) < 0 || !AddDebt(World, O.Client, O.Maker, Owed - Coins, Owed - Coins, EDebtUnit::Deniers, NextDueDay(World))) { continue; }
			++World.OrderStats.Debts;
		}
		PayMoney(Home, *Shop, Coins);
		Grams += SimStock::Move(World, *Shop, Home, O.Good, O.Quantity) * World.Catalog->Good(O.Good).WeightG;
		if (OrdLive(World, O.Maker)) { MergeOpinion(World, O.Client, O.Maker, EOpinionReason::GoodDeal, 3, 12, SimTime::Year); }
		++World.OrderStats.Done;
		World.Orders.RemoveAt(i--);
	}
	return Grams;
}

void OrderVillageDay(FSimWorld& World)
{
	const FOrderRules& Rules = World.Market.Order;
	const int32 Today = OrdToday(World);
	FOrderStats& Stats = World.OrderStats;
	TMap<uint64, int32> Taken;                                   // recherche seulement : ce qui est deja promis a un plus ancien
	for (int32 i = 0; i < World.Orders.Num(); ++i)
	{
		FSimOrder& O = World.Orders[i];
		FSimLocation* Shop = SimStock::Find(World, O.Workshop);
		FNpcRecord* Buyer = World.FindNpc(O.Client);
		const bool bPlayer = Buyer && Buyer->Identity.Kind == ENpcKind::PlayerCharacter;   // phase 10E
		if (!bPlayer && !OrdLive(World, O.Client))
		{
			const FNpcRecord* Was = World.FindNpc(O.Client);
			const FNpcId Heir = Was ? HouseholdHead(World, Was->State.Home) : FNpcId();
			if (OrdLive(World, Heir) && Heir != O.Maker) { O.Client = Heir; }
			else { ++Stats.Forgotten; World.Orders.RemoveAt(i--); continue; }
		}
		if (!OrdLive(World, O.Maker) || !Shop)
		{
			// L'artisan est mort : l'avance s'efface avec ses dettes. Son successeur PEUT honorer la commande.
			FNpcId Next;
			const FNpcRecord* N = Shop && OrdWorkers(World, O.Workshop, &Next) > 0 ? World.FindNpc(Next) : nullptr;
			if (N && Next != O.Client && ValueAt(World, *N, ESimValue::Honour) >= Rules.HonourFrom) { O.Maker = Next; ++Stats.Honoured; }
			else { OrdGiveBack(World, O); ++Stats.Erased; World.Orders.RemoveAt(i--); continue; }
		}
		int32& Used = Taken.FindOrAdd(((uint64)O.Workshop.Value << 32) | (uint32)O.Good.Value);
		const bool bHere = SimStock::Count(*Shop, O.Good) - Used >= O.Quantity;
		if (bHere) { Used += O.Quantity; }
		if (O.State == (uint8)EOrderState::Ready)
		{
			if (!bHere) { O.State = (uint8)EOrderState::Open; O.DueDay = Today + 7; }   // vole, ou brule : il recommence
			else if (Today - O.DueDay > Rules.KeepDays) { ++Stats.Forgotten; World.Orders.RemoveAt(i--); }
			continue;
		}
		if (bHere)
		{
			++(O.State == (uint8)EOrderState::Late ? Stats.Late : Stats.OnTime);
			O.State = (uint8)EOrderState::Ready;
			O.DueDay = Today;
			continue;
		}
		const int32 Over = Today - O.DueDay;
		if (Over <= 0) { continue; }
		O.State = (uint8)EOrderState::Late;
		if (Over % 7 == 0) { MergeOpinion(World, O.Client, O.Maker, EOpinionReason::OrderLate, -1, 10, SimTime::Year); }
		if (Over <= Rules.CancelDays) { continue; }
		// Un mois de retard : il reprend son avance. En pieces s'il y en a, sinon c'est une dette.
		const FSimOrder Was = O;
		World.Orders.RemoveAt(i--);
		++Stats.Cancelled;
		OrdGiveBack(World, Was);
		if (bPlayer)                                               // un joueur : ce qu'il y a dans la caisse, tout de suite
		{
			const int64 Back = FMath::Clamp<int64>(Shop->Money, 0, Was.Advance);
			Shop->Money -= Back;
			Buyer->State.Money += Back;
			continue;
		}
		FSimLocation* Home = SimStock::Find(World, OrdHome(World, Was));
		if (!Home) { continue; }
		const int32 Coins = (int32)FMath::Clamp<int64>(Shop->Money, 0, Was.Advance);
		PayMoney(*Shop, *Home, Coins);
		if (Coins < Was.Advance && AddDebt(World, Was.Maker, Was.Client, Was.Advance - Coins, Was.Advance - Coins, EDebtUnit::Deniers, NextDueDay(World))) { ++Stats.Debts; }
	}
}

bool ValidateOrders(const FSimWorld& World, FString& OutError)
{
	for (const FSimOrder& O : World.Orders)
	{
		if (!O.Client.IsValid() || O.Client == O.Maker || !O.Good.IsValid() || O.Quantity == 0 || O.Price <= 0 || O.Advance < 0 || O.Advance > O.Price || O.State >= (uint8)EOrderState::Count)
		{
			OutError = FString::Printf(TEXT("Commande de %u a %u : impossible"), O.Client.Value, O.Maker.Value);
			return false;
		}
	}
	return true;
}

FString DescribeOrders(const FSimWorld& World)
{
	const FOrderStats& S = World.OrderStats;
	return FString::Printf(TEXT("Commandes : %lld passees (%lld avec la matiere du client), %lld pretes a l'heure, %lld en retard, %lld retirees ; %lld annulees, %lld oubliees, %lld effacees par une mort, %lld reprises par le successeur, %lld dettes ; %d en cours. %s"),
		(long long)S.Placed, (long long)S.OwnMaterial, (long long)S.OnTime, (long long)S.Late, (long long)S.Done, (long long)S.Cancelled, (long long)S.Forgotten, (long long)S.Erased, (long long)S.Honoured, (long long)S.Debts, World.Orders.Num(), *S.Story);
}
