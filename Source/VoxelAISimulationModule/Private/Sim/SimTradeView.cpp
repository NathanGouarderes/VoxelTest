#include "Sim/SimTradeView.h"
#include "Sim/SimWorld.h"
#include "Sim/SimCraft.h"
#include "Sim/SimJourney.h"
#include "Sim/SimMarket.h"
#include "Sim/SimPlayerTrade.h"

uint8 TradeView::EachFor(int32 Quantity, int32 Room)
{
	const uint8 Steps[] = { 1, 5, 20, 100 };
	for (const uint8 E : Steps) { if (FMath::DivideAndRoundUp(FMath::Max(1, Quantity), (int32)E) <= Room) { return E; } }
	return 100;
}

EPileShape TradeView::ShapeOf(FName Good)
{
	const FString G = Good.ToString();
	auto In = [&G](std::initializer_list<const TCHAR*> Names) { for (const TCHAR* N : Names) { if (G.Equals(N, ESearchCase::IgnoreCase)) { return true; } } return false; };
	if (In({ TEXT("Bois"), TEXT("Planche") })) { return EPileShape::Log; }
	if (In({ TEXT("Faux"), TEXT("Hache"), TEXT("Marteau"), TEXT("Pioche"), TEXT("Pince"), TEXT("Epee"), TEXT("Charrue") })) { return EPileShape::Tool; }
	if (In({ TEXT("Drap"), TEXT("Vetement"), TEXT("Cuir"), TEXT("Peau"), TEXT("Chaussures") })) { return EPileShape::Cloth; }
	if (In({ TEXT("Pot"), TEXT("Potage") })) { return EPileShape::Pot; }
	if (In({ TEXT("Pain"), TEXT("Fromage"), TEXT("Oeufs"), TEXT("Viande"), TEXT("ViandeSalee") })) { return EPileShape::Loaf; }
	if (In({ TEXT("Biere"), TEXT("Tonneau") })) { return EPileShape::Barrel; }
	if (In({ TEXT("Fer"), TEXT("Armure"), TEXT("Meuble"), TEXT("Charrette") })) { return EPileShape::Crate; }
	return EPileShape::Sack;                                     // tout ce qui se verse
}

void TradeView::PilesOf(const FSimWorld& World, FLocationId Place, TArray<FSimPile>& Out)
{
	Out.Reset();
	if (!World.Catalog.IsValid()) { return; }
	TArray<FTradeShelf> Shelf;
	PlayerSees(World, Place, Shelf);
	Shelf.RemoveAll([](const FTradeShelf& S) { return S.Quantity <= 0; });
	Shelf.StableSort([](const FTradeShelf& A, const FTradeShelf& B) { return A.Quantity * A.Price > B.Quantity * B.Price; });
	if (Shelf.Num() > 6) { Shelf.SetNum(6); }                    // au-dela, on ne distinguerait plus rien
	int32 Room = MaxObjects;
	for (int32 i = 0; i < Shelf.Num(); ++i)
	{
		const int32 Share = FMath::Max(1, Room / (Shelf.Num() - i));
		FSimPile P;
		P.Good = (uint8)World.Catalog->FindGood(Shelf[i].Good).Value;
		P.Shape = (uint8)ShapeOf(Shelf[i].Good);
		P.Each = EachFor(Shelf[i].Quantity, Share);
		P.Objects = (uint8)FMath::Clamp(FMath::DivideAndRoundUp(Shelf[i].Quantity, (int32)P.Each), 1, Share);
		Room -= P.Objects;
		Out.Add(P);
	}
}

void TradeView::CollectStalls(const FSimWorld& World, TArray<FSimStallView>& Out)
{
	Out.Reset();
	const int32 Today = (int32)(World.Now / SimTime::Day);
	for (const FSimStall& S : World.Stalls)
	{
		const FNpcRecord* R = S.Day == Today ? World.FindNpc(S.Who) : nullptr;
		if (!R || !IsSimulatedNpc(*R) || R->State.Activity.Location != World.Eco.Hall || S.Stock.Num() == 0) { continue; }
		FSimStallView V;
		V.Place = S.Place.Value;
		V.Who = S.Who.Value;
		V.Sex = (uint8)R->Identity.Sex;
		PilesOf(World, S.Place, V.Piles);
		if (V.Piles.Num() > 0) { Out.Add(MoveTemp(V)); }
	}
}

int32 TradeView::CartMeters(const FSimCartView& C, int64 Now)
{
	const int32 M = JourneyMeters(FJourneyRules(), C.Depart, C.Arrive, C.RoadM, Now);
	return C.bBack ? C.RoadM - M : M;
}

void TradeView::CollectCarts(const FSimWorld& World, int32 NearM, TArray<FSimCartView>& Out)
{
	Out.Reset();
	for (const FSimJourney& J : World.Journeys)
	{
		if (J.State == EJourneyState::Selling || !IsTravelling(World, J.Npc)) { continue; }
		const FSimTown* T = World.Towns.FindByPredicate([&J](const FSimTown& X) { return X.Id == J.Town; });
		const FSimLocation* Cart = FindLocation(World, J.Cart);
		if (!T || !Cart) { continue; }
		FSimCartView C;
		C.Npc = J.Npc.Value;
		C.Town = J.Town;
		C.Depart = J.Depart;
		C.Arrive = J.Arrive;
		C.RoadM = T->RoadM;
		C.bBack = J.State == EJourneyState::Back;
		if (CartMeters(C, World.Now) > NearM) { continue; }
		int64 Grams = 0;
		for (const FSimStockLine& L : Cart->Stock) { if (L.GoodIndex.IsValid()) { Grams += (int64)L.Quantity * World.Catalog->Good(L.GoodIndex).WeightG; } }
		C.bHorse = Grams > (int64)World.JourneyRules.BackpackKg * 1000 || J.Guards[0].IsValid();
		C.Sacks = (uint8)FMath::Clamp<int64>(FMath::DivideAndRoundUp<int64>(Grams, 100000), Grams > 0 ? 1 : 0, 8);
		C.Guards = (uint8)((J.Guards[0].IsValid() ? 1 : 0) + (J.Guards[1].IsValid() ? 1 : 0));
		Out.Add(C);
	}
}

int32 TradeView::CountWaitingForWork(const FSimWorld& World)
{
	int32 N = 0;
	for (const FNpcRecord& R : World.Population) { N += IsSimulatedNpc(R) && R.State.Activity.Type == ENpcActivity::HireWait ? 1 : 0; }
	return N;
}
