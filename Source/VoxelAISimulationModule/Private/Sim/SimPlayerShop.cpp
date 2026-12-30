#include "Sim/SimPlayerShop.h"
#include "Sim/SimWorld.h"
#include "Sim/SimArchive.h"
#include "Sim/SimBond.h"
#include "Sim/SimDailyLife.h"
#include "Sim/SimEconomy.h"
#include "Sim/SimLord.h"
#include "Sim/SimMarket.h"
#include "Sim/SimPlaces.h"
#include "Sim/SimPlayerCrime.h"
#include "Sim/SimPlayerTrade.h"
#include "Sim/SimSocial.h"

// Phase 10E, section 27. Noms prefixes "Psh".
namespace
{
	constexpr int32 PshOne = 1000;
	int32 PshToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
	int64 PshWage(const FSimWorld& World) { return FMath::Max<int64>(1, (int64)World.Economy.TownWagePerDay * World.MarketLevel / PshOne); }
	int32 PshAt(const FSimWorld& World, FLocationId Place) { return World.PlayerShops.IndexOfByPredicate([Place](const FSimPlayerShop& S) { return S.Place == Place; }); }
	FSimPlayerShop* PshOwn(FSimWorld& World, FNpcId Player, FLocationId Place)
	{
		const int32 At = PshAt(World, Place);
		return At != INDEX_NONE && World.PlayerShops[At].Player == Player ? &World.PlayerShops[At] : nullptr;
	}
	const FSimJobCatalogDef* PshJob(const FSimWorld& World, const FSimLocation& L)
	{
		const FSimJobDef* Job = L.Kind == ELocationKind::Workplace && L.Job.IsValid() ? FindJob(World, L.Job) : nullptr;
		return Job && Job->CatalogJobIndex.IsValid() ? &World.Catalog->Job(Job->CatalogJobIndex) : nullptr;
	}
}

const FSimPlayerShop* FindPlayerShop(const FSimWorld& World, FLocationId Place)
{
	const int32 At = World.PlayerShops.Num() > 0 ? PshAt(World, Place) : INDEX_NONE;
	return At != INDEX_NONE ? &World.PlayerShops[At] : nullptr;
}

int64 PlayerShopPrice(const FSimWorld& World, FLocationId Place)
{
	const FSimLocation* L = FindLocation(World, Place);
	const FSimJobCatalogDef* Job = L && PlayerTradeOn(World) && L->Id != World.Eco.Hall && L->Id != World.RelaxLocation ? PshJob(World, *L) : nullptr;
	if (!Job || Job->Recipes.Num() == 0 || FindJob(World, L->Job)->bTownPaid || World.Shops.ContainsByPredicate([Place](const FSimShop& S) { return S.Place == Place; })) { return 0; }   // l'atelier d'une famille n'est pas a vendre
	// Il paie ce que l'atelier contient : sans cela, il l'acheterait pour en vider la caisse.
	int64 Price = L->Money + PshWage(World) * World.PlayerShopRules.GoodwillDays;
	for (const FSimStockLine& Line : L->Stock) { Price += Line.Quantity * GoingPrice(World, Line.GoodIndex); }
	return Price;
}

EShopAnswer PlayerBuysShop(FSimWorld& World, FNpcId Player, FLocationId Place)
{
	const int64 Price = PlayerShopPrice(World, Place);
	FNpcRecord* Me = World.FindNpc(Player);
	FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
	if (Price <= 0 || !Me || !Hall || !IsPlayerCharacter(World, Player)) { return EShopAnswer::NotAShop; }
	if (PshAt(World, Place) != INDEX_NONE) { return EShopAnswer::Taken; }
	if (FindPlayerLaw(World, Player)) { return EShopAnswer::Outlaw; }
	if (World.Domain.Head.IsValid() && GetOpinion(World, World.Domain.Head, Player, World.Now) <= World.PlayerShopRules.LordOpinion) { return EShopAnswer::LordRefuses; }
	if (Me->State.Money < Price) { return EShopAnswer::TooPoor; }
	Me->State.Money -= Price;
	Hall->Money += Price;
	FSimPlayerShop S;
	S.Player = Player;
	S.Place = Place;
	S.SinceDay = PshToday(World);
	World.PlayerShops.Add(S);
	return EShopAnswer::Ok;
}

bool PlayerLeavesShop(FSimWorld& World, FNpcId Player, FLocationId Place)
{
	if (!PshOwn(World, Player, Place)) { return false; }
	World.PlayerShops.RemoveAt(PshAt(World, Place));             // l'atelier redevient celui du village, avec ce qui s'y trouve
	return true;
}

bool PlayerShopOrders(FSimWorld& World, FNpcId Player, FLocationId Place, FName Make, int32 UpTo, int32 Reserve, int32 PricePerMille)
{
	FSimPlayerShop* S = PshOwn(World, Player, Place);
	const FSimLocation* L = FindLocation(World, Place);
	const FSimJobCatalogDef* Job = L ? PshJob(World, *L) : nullptr;
	const FPlayerShopRules& Rules = World.PlayerShopRules;
	if (!S || !Job || UpTo < 0 || UpTo > 1000 || Reserve < 0 || Reserve > 1000 || PricePerMille < Rules.PriceMin || PricePerMille > Rules.PriceMax) { return false; }
	if (!Make.IsNone())
	{
		const FGoodIndex Good = World.Catalog->FindGood(Make);
		bool bKnown = false;
		for (const FRecipeIndex RI : Job->Recipes) { bKnown |= Good.IsValid() && World.Catalog->Recipe(RI).Outputs.ContainsByPredicate([Good](const FSimQuantity& Q) { return Q.Good == Good; }); }
		if (!bKnown) { return false; }                           // un boulanger ne sait pas faire une faux
	}
	S->Make = Make;
	S->UpTo = UpTo;
	S->Reserve = Reserve;
	S->PricePerMille = PricePerMille;
	return true;
}

int64 PlayerShopCash(FSimWorld& World, FNpcId Player, FLocationId Place, int64 Deniers)
{
	FNpcRecord* Me = World.FindNpc(Player);
	FSimLocation* L = SimStock::Find(World, Place);
	if (!Me || !L || !PshOwn(World, Player, Place)) { return 0; }
	const int64 Moved = FMath::Clamp<int64>(Deniers, -FMath::Max<int64>(0, Me->State.Money), FMath::Max<int64>(0, L->Money));
	L->Money -= Moved;
	Me->State.Money += Moved;
	return Moved;
}

FString PlayerShopReport(FSimWorld& World, FNpcId Player, FLocationId Place)
{
	FSimPlayerShop* S = PshOwn(World, Player, Place);
	const FSimLocation* L = FindLocation(World, Place);
	if (!S || !L) { return FString(); }
	int32 Orders = 0;
	for (const FSimOrder& O : World.Orders) { Orders += O.Workshop == Place ? 1 : 0; }
	const FString Text = FString::Printf(TEXT("Caisse : %lld deniers. Depuis ta derniere visite : %lld gagnes, %lld de salaires, %lld de loyer, %d employes partis. Commandes en cours : %d."),
		(long long)L->Money, (long long)S->Sales, (long long)S->Wages, (long long)S->Rent, S->Left, Orders);
	S->Sales = S->Wages = S->Rent = 0;
	S->Left = 0;
	return Text;
}

void PlayerShopSold(FSimWorld& World, FLocationId Place, int64 Deniers)
{
	if (const int32 At = World.PlayerShops.Num() > 0 ? PshAt(World, Place) : INDEX_NONE; At != INDEX_NONE) { World.PlayerShops[At].Sales += Deniers; }
}

void PlayerShopPaid(FSimWorld& World, FLocationId Place, int64 Wage)
{
	const int32 At = World.PlayerShops.Num() > 0 ? PshAt(World, Place) : INDEX_NONE;
	if (At != INDEX_NONE) { World.PlayerShops[At].Wages += Wage; }
}

void PlayerShopDay(FSimWorld& World)
{
	const FPlayerShopRules& Rules = World.PlayerShopRules;
	FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
	for (int32 i = 0; i < World.PlayerShops.Num(); ++i)
	{
		FSimPlayerShop& S = World.PlayerShops[i];
		FSimLocation* L = SimStock::Find(World, S.Place);
		if (!L || !Hall || !IsPlayerCharacter(World, S.Player)) { World.PlayerShops.RemoveAt(i--); continue; }
		// Ce que l'atelier a vendu cette semaine se lit chez ses vendeurs, la veille du menage.
		const int64 Wage = PshWage(World);
		S.UnpaidDays = L->Money < Wage ? S.UnpaidDays + 1 : 0;
		if (S.UnpaidDays >= Rules.UnpaidMax)
		{
			for (FNpcRecord& R : World.Population)
			{
				if (!IsSimulatedNpc(R) || FindWorkplaceOf(World, R) != S.Place) { continue; }
				R.State.Job = FJobId();
				MergeOpinion(World, R.Identity.Id, S.Player, EOpinionReason::BadBoss, -20, 40, 5 * SimTime::Year);
				++S.Left;
			}
			S.UnpaidDays = 0;
		}
		if ((PshToday(World) - S.SinceDay) % 7 != 0 || PshToday(World) == S.SinceDay) { continue; }
		const int64 Rent = Wage * Rules.RentDays;
		if (L->Money >= Rent) { PayMoney(*L, *Hall, Rent); S.Rent += Rent; S.RentLate = 0; continue; }
		if (++S.RentLate >= Rules.RentLateMax) { World.PlayerShops.RemoveAt(i--); }   // le seigneur reprend ses murs
	}
}

bool ValidatePlayerShops(const FSimWorld& World, FString& OutError)
{
	for (int32 i = 0; i < World.PlayerShops.Num(); ++i)
	{
		const FSimPlayerShop& S = World.PlayerShops[i];
		if (!IsPlayerCharacter(World, S.Player) || PshAt(World, S.Place) != i || !FindLocation(World, S.Place) || S.PricePerMille < World.PlayerShopRules.PriceMin || S.PricePerMille > World.PlayerShopRules.PriceMax)
		{
			OutError = FString::Printf(TEXT("Atelier de joueur %u incoherent"), S.Place.Value);
			return false;
		}
	}
	return true;
}

FString DescribePlayerShops(const FSimWorld& World)
{
	FString Text = FString::Printf(TEXT("Ateliers de joueurs : %d"), World.PlayerShops.Num());
	for (const FSimPlayerShop& S : World.PlayerShops)
	{
		const FSimLocation* L = FindLocation(World, S.Place);
		Text += FString::Printf(TEXT("\n  %s (lieu %u) au joueur %u : caisse %lld, consigne %s jusqu'a %d, prix a %d pour mille"), L ? *L->PlaceType.ToString() : TEXT("?"), S.Place.Value, S.Player.Value,
			(long long)(L ? L->Money : 0), S.Make.IsNone() ? TEXT("libre") : *S.Make.ToString(), S.UpTo, S.PricePerMille);
	}
	return Text;
}

void SerializePlayerShop(FArchive& Ar, FSimPlayerShop& S)
{
	Ar << S.Player << S.Place;
	SimArchive::SerializeName(Ar, S.Make);
	Ar << S.UpTo << S.Reserve << S.PricePerMille << S.SinceDay << S.UnpaidDays << S.RentLate << S.Wages << S.Sales << S.Rent << S.Left;
}

// ---------------------------------------------------------------------
//  Au sol, a partir de l'enseigne
// ---------------------------------------------------------------------
const TCHAR* WorkshopFaultText(EWorkshopFault Fault)
{
	static const TCHAR* Names[(int32)EWorkshopFault::Count] = { TEXT("tout y est"), TEXT("pas de sol sous un toit devant l'enseigne"), TEXT("trop grand, ou ouvert"), TEXT("il manque des murs"), TEXT("trop petit : il faut 12 metres carres") };
	return Names[(int32)Fault < (int32)EWorkshopFault::Count ? (int32)Fault : 0];
}

FWorkshopZone WorkshopCheck(const FWorkshopRules& Rules, const FIntVector& Start, TFunctionRef<bool(const FIntVector&)> Solid)
{
	FWorkshopZone Z;
	Z.Where = Start;
	// On marche ici : du plein dessous, deux metres libres au-dessus.
	auto Stand = [&](const FIntVector& C)
	{
		if (!Solid(C - FIntVector(0, 0, 1))) { return false; }
		for (int32 h = 0; h < Rules.HeadCells; ++h) { if (Solid(C + FIntVector(0, 0, h))) { return false; } }
		return true;
	};
	auto Roof = [&](const FIntVector& C)
	{
		for (int32 h = Rules.HeadCells; h < Rules.RoofCells; ++h) { if (Solid(C + FIntVector(0, 0, h))) { return true; } }
		return false;
	};
	// Une marche au plus, vers le haut ou vers le bas : un seuil ne coupe pas la piece en deux.
	auto Step = [&](const FIntVector& C, FIntVector& Out)
	{
		for (const int32 Dz : { 0, 1, -1 }) { Out = C + FIntVector(0, 0, Dz); if (Stand(Out)) { return true; } }
		return false;
	};
	FIntVector First;
	if (!Step(Start, First) || !Roof(First)) { return Z; }

	TSet<FIntVector> Seen;
	Seen.Add(First);
	Z.Cells.Add(First);
	const FIntVector Sides[4] = { FIntVector(1, 0, 0), FIntVector(-1, 0, 0), FIntVector(0, 1, 0), FIntVector(0, -1, 0) };
	for (int32 i = 0; i < Z.Cells.Num(); ++i)
	{
		const FIntVector C = Z.Cells[i];
		bool bEdge = false, bOpen = false;
		for (const FIntVector& Side : Sides)
		{
			FIntVector Next;
			if (!Step(C + Side, Next)) { bEdge = true; continue; }   // un mur, un meuble, un trou
			if (!Roof(Next)) { bEdge = bOpen = true; Z.Where = Next; continue; }
			bool bWas = false;
			Seen.Add(Next, &bWas);
			if (bWas) { continue; }
			if (Z.Cells.Num() >= Rules.MaxCells) { Z.Fault = EWorkshopFault::TooBig; Z.Where = Next; return Z; }
			Z.Cells.Add(Next);
		}
		Z.Edge += bEdge ? 1 : 0;
		Z.Open += bOpen ? 1 : 0;
	}
	Z.SquareMeters = Z.Cells.Num() * FMath::Square(Rules.CellCm / 100.0);
	Z.Cells.Sort([](const FIntVector& A, const FIntVector& B) { return A.Z != B.Z ? A.Z < B.Z : A.Y != B.Y ? A.Y < B.Y : A.X < B.X; });
	if (Z.Open * 1000 > Z.Edge * Rules.OpenPerMille) { Z.Fault = EWorkshopFault::NoWalls; }
	else if (Z.Cells.Num() < Rules.MinCells) { Z.Fault = EWorkshopFault::TooSmall; Z.Where = First; }
	else { Z.Fault = EWorkshopFault::None; Z.Where = First; }
	return Z;
}
