#include "Sim/SimJourney.h"
#include "Sim/SimTown.h"
#include "Sim/SimAdventure.h"
#include "Sim/SimWorld.h"
#include "Sim/SimArchive.h"
#include "Sim/SimMarket.h"
#include "Sim/SimInjury.h"
#include "Sim/SimJustice.h"
#include "Sim/SimOutlaw.h"
#include "Sim/SimWeather.h"
#include "Sim/SimDailyLife.h"
#include "Catalog/SimCatalog.h"
#include "Random/SimSeed.h"
#include "Algo/BinarySearch.h"

// Phase 10D : les voyages. Noms prefixes "Jny".
namespace
{
	constexpr int32 JnyOne = 1000;
	int32 JnyToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }

	int32 JnyDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
	{
		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Journey), Use);
		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
		return (int32)Rng.RangeInt(0, Max);
	}

	int32 JnyAt(const FSimWorld& World, FNpcId Npc) { return Algo::BinarySearchBy(World.Journeys, Npc.Value, [](const FSimJourney& J) { return J.Npc.Value; }); }
	int32 JnyTownAt(const FSimWorld& World, int32 Id) { return World.Towns.IndexOfByPredicate([Id](const FSimTown& T) { return T.Id == Id; }); }

	// Ce que son metier lui permet de porter. 0 : il ne voyage pas.
	int32 JnyRoomKg(const FSimWorld& World, const FNpcRecord& R)
	{
		const FSimJobDef* Job = FindJob(World, R.State.Job);
		if (!Job) { return 0; }
		return Job->Name == TEXT("Merchant") || Job->Name == TEXT("Carter") ? World.JourneyRules.CartKg : Job->Name == TEXT("Peddler") ? World.JourneyRules.BackpackKg : 0;
	}

	uint64 JnyKey(const FSimPriceBelief& B) { return ((uint64)B.Holder.Value << 32) | ((uint64)B.Town << 8) | B.Good; }

	int32 JnySure(const FSimWorld& World, const FSimPriceBelief& B)
	{
		return (int32)((int64)B.Sure * 4 * FMath::Max(0, JnyOne - World.JourneyRules.SureLossPerDay * (JnyToday(World) - B.Day)) / JnyOne);
	}

	void JnyBelieve(FSimWorld& World, FNpcId Holder, int32 Town, int32 Good, int64 Price, int32 Sure)
	{
		FSimPriceBelief New;
		New.Holder = Holder;
		New.Town = (uint16)Town;
		New.Good = (uint8)Good;
		New.Price = (int32)FMath::Clamp<int64>(Price, 0, MAX_int32);
		New.Day = JnyToday(World);
		New.Sure = (uint8)FMath::Clamp(Sure / 4, 0, 250);
		const int32 At = Algo::LowerBoundBy(World.PriceBeliefs, JnyKey(New), JnyKey);
		if (World.PriceBeliefs.IsValidIndex(At) && JnyKey(World.PriceBeliefs[At]) == JnyKey(New))
		{
			if (JnySure(World, World.PriceBeliefs[At]) <= Sure) { World.PriceBeliefs[At] = New; }   // sinon, il a vu mieux lui-meme
			return;
		}
		// Vingt au plus : le moins sur s'oublie.
		int32 Count = 0, Worst = INDEX_NONE;
		for (int32 i = Algo::LowerBoundBy(World.PriceBeliefs, (uint64)Holder.Value << 32, JnyKey); i < World.PriceBeliefs.Num() && World.PriceBeliefs[i].Holder == Holder; ++i)
		{
			++Count;
			if (Worst == INDEX_NONE || JnySure(World, World.PriceBeliefs[i]) < JnySure(World, World.PriceBeliefs[Worst])) { Worst = i; }
		}
		if (Count >= World.JourneyRules.MaxBeliefs)
		{
			if (JnySure(World, World.PriceBeliefs[Worst]) > Sure) { return; }
			World.PriceBeliefs.RemoveAt(Worst);
		}
		World.PriceBeliefs.Insert(New, Algo::LowerBoundBy(World.PriceBeliefs, JnyKey(New), JnyKey));
	}

	// Ce qui se dit d'une ville : les biens dont le prix y differe le plus du notre.
	TArray<int32> JnyTalkedGoods(FSimWorld& World, int32 TownAt, int32 Most)
	{
		FSummaryTownMarket Market(World, TownAt);
		TArray<TPair<int64, int32>> By;
		for (int32 g = 0; g < World.Catalog->Goods.Num(); ++g)
		{
			const FGoodIndex Good = FGoodIndex::Make(g);
			const int64 Here = GoingPrice(World, Good), There = Market.BidOf(Good);
			if (Here <= 0 || There <= 0) { continue; }
			By.Emplace(-FMath::Max(There * JnyOne / Here, Here * JnyOne / There), g);
		}
		By.Sort([](const TPair<int64, int32>& A, const TPair<int64, int32>& B) { return A.Key != B.Key ? A.Key < B.Key : A.Value < B.Value; });
		TArray<int32> Out;
		for (int32 i = 0; i < FMath::Min(Most, By.Num()); ++i) { Out.Add(By[i].Value); }
		return Out;
	}

	// Peut agrandir World.Locations : l'appelant ne garde aucun pointeur.
	FLocationId JnyFreeCart(FSimWorld& World, FIntVector At)
	{
		for (const FSimLocation& L : World.Locations)
		{
			if (L.Kind == ELocationKind::Cart && L.Stock.Num() == 0 && L.Money == 0 && !JourneyOfCart(World, L.Id)) { return L.Id; }
		}
		FSimLocation& L = World.Locations.AddDefaulted_GetRef();   // a la fin : l'Id d'un lieu est sa position
		L.Id.Value = (uint32)World.Locations.Num();
		L.Kind = ELocationKind::Cart;
		L.PositionMeters = At;                                     // l'endroit ou elle attend au village. En route : JourneyPosition
		L.PlaceType = FName(TEXT("Market"));
		L.PlaceTypeIndex = World.Catalog.IsValid() ? World.Catalog->FindPlaceType(L.PlaceType) : FPlaceTypeIndex();
		return L.Id;
	}

	// L'heure d'arrivee : jour apres jour, avec la pluie de chaque jour.
	FSimTime JnyArrival(const FSimWorld& World, FSimTime Depart, int32 RoadM)
	{
		const FJourneyRules& Rules = World.JourneyRules;
		const int64 Light = (int64)(Rules.ToHour - Rules.FromHour) * 3600;
		int64 Left = RoadM;
		for (int64 Day = Depart / SimTime::Day; ; ++Day)
		{
			const FSimTime Dawn = Day * SimTime::Day + (int64)Rules.FromHour * 3600;
			const FSimTime From = FMath::Max<FSimTime>(Depart, Dawn);
			const int64 Seconds = Dawn + Light - From;
			if (Seconds <= 0) { continue; }
			const bool bRain = World.Weather.IsValid() && World.Weather->DayAt(Day).RainMm >= Rules.RainMm;
			const int64 Pace = FMath::Max<int64>(1000, (int64)Rules.MetersPerDay * (bRain ? Rules.RainPace : JnyOne) / JnyOne);
			const int64 Can = Pace * Seconds / Light;
			if (Can >= Left) { return From + FMath::Max<int64>(60, Left * Light / Pace); }
			Left -= Can;
		}
	}

	int32 JnyDays(const FSimWorld& World, int32 RoadM) { return 1 + RoadM / FMath::Max(1, World.JourneyRules.MetersPerDay); }

	// Ou un camp voit passer la route. INDEX_NONE : trop loin.
	int32 JnyCampMeters(const FSimWorld& World, const FSimTown& T, const FSimLocation& Camp)
	{
		const FIntPoint C(Camp.PositionMeters.X, Camp.PositionMeters.Y);
		const int64 Reach = World.JourneyRules.RoadM;
		for (int32 M = 0; M <= FMath::Min(T.RoadM, 6000); M += 100)   // les camps sont a moins de deux kilometres du village
		{
			const FIntPoint P = PointOnRoad(T.Road, M);
			const int64 X = P.X - C.X, Y = P.Y - C.Y;
			if (X * X + Y * Y <= Reach * Reach) { return M; }
		}
		return INDEX_NONE;
	}

	int32 JnyBand(const FSimWorld& World, FLocationId Camp) { int32 N = 0; for (const FSimOutlaw& O : World.Outlaws) { N += O.Camp == Camp ? 1 : 0; } return N; }

	// Le prochain evenement : un camp a passer, ou l'arrivee. Au retour, la route se lit a l'envers.
	void JnySchedule(FSimWorld& World, FSimJourney& J)
	{
		const int32 At = JnyTownAt(World, J.Town);
		if (At == INDEX_NONE) { return; }
		const FSimTown& T = World.Towns[At];
		int32 Next = T.RoadM;
		for (const FSimLocation& L : World.Locations)
		{
			if (L.Kind != ELocationKind::Camp || JnyBand(World, L.Id) == 0) { continue; }
			const int32 M = JnyCampMeters(World, T, L);
			if (M == INDEX_NONE) { continue; }
			const int32 Along = J.State == EJourneyState::Back ? T.RoadM - M : M;
			if (Along > J.PassedM) { Next = FMath::Min(Next, Along); }
		}
		FSimTime When = J.Arrive;
		if (Next < T.RoadM)                                        // l'heure ou il y sera, a la minute
		{
			FSimTime Low = FMath::Max(J.Depart, World.Now), High = J.Arrive;
			while (High - Low > 60)
			{
				const FSimTime Mid = (Low + High) / 2;
				if (JourneyMeters(World.JourneyRules, J.Depart, J.Arrive, T.RoadM, Mid) >= Next) { High = Mid; } else { Low = Mid; }
			}
			When = High;
		}
		J.StepSeq = ScheduleEvent(World, FMath::Max(When, World.Now + 60), ESimEventType::TripStep, J.Npc);
	}

	struct FJnyPlan { int32 Town = INDEX_NONE; FGoodIndex Out, Back; int64 Gain = 0; };

	// Gain cru = vente crue x certitude - achat - transport - peages - risque cru x valeur.
	FJnyPlan JnyChoose(const FSimWorld& World, const FNpcRecord& R, int64 Stake, int32 RoomKg)
	{
		const FJourneyRules& Rules = World.JourneyRules;
		const int64 DayCost = Rules.FoodKgPerDay * GoingPrice(World, World.Eco.Crop[(int32)ECrop::Wheat]) * RoomKg / FMath::Max(1, Rules.CartKg);
		const int32 Risk = Rules.RiskPerMille * (150 - FMath::Clamp(PersonalityAt(World, R, EPersonalityAxis::Courage), -100, 100)) / 100;
		struct FBest { int32 Town = INDEX_NONE; int64 Out = 0, Back = 0; FGoodIndex OutGood, BackGood; };
		TArray<FBest> Bests;
		for (int32 i = Algo::LowerBoundBy(World.PriceBeliefs, (uint64)R.Identity.Id.Value << 32, JnyKey); i < World.PriceBeliefs.Num() && World.PriceBeliefs[i].Holder == R.Identity.Id; ++i)
		{
			const FSimPriceBelief& B = World.PriceBeliefs[i];
			const int32 TownAt = JnyTownAt(World, B.Town), Weight = World.Catalog->Goods[B.Good].WeightG;
			const FGoodIndex Good = FGoodIndex::Make(B.Good);
			const int64 Here = GoingPrice(World, Good);
			if (TownAt == INDEX_NONE || Weight <= 0 || Here <= 0 || B.Price <= 0) { continue; }
			if (Bests.Num() == 0 || Bests.Last().Town != TownAt) { Bests.AddDefaulted_GetRef().Town = TownAt; }
			FBest& Best = Bests.Last();
			const int64 Fit = (int64)RoomKg * 1000 / Weight;
			const int64 OutN = World.Eco.CropOf(Good) != ECrop::None ? Fit : FMath::Min(Fit, Stake / Here);   // le grain : le domaine lui en confie
			const int64 OutGain = ((int64)B.Price * JnySure(World, B) / JnyOne - Here) * OutN;
			if (OutGain > Best.Out) { Best.Out = OutGain; Best.OutGood = Good; }
			const int64 Ask = FMath::Max<int64>(1, (int64)B.Price * (JnyOne + 2 * World.Economy.HallMarginPerMille) / JnyOne);
			const int64 BackGain = (Here * JnySure(World, B) / JnyOne - Ask) * FMath::Min(Fit, Stake / Ask);
			if (BackGain > Best.Back) { Best.Back = BackGain; Best.BackGood = Good; }
		}
		// Trois destinations au plus : celles dont il a entendu les plus belles choses.
		Bests.Sort([&World](const FBest& A, const FBest& B)
		{
			const int64 GA = A.Out + A.Back, GB = B.Out + B.Back;
			return GA != GB ? GA > GB : World.Towns[A.Town].Id < World.Towns[B.Town].Id;
		});
		FJnyPlan Plan;
		for (int32 k = 0; k < FMath::Min(Bests.Num(), Rules.Destinations); ++k)
		{
			const FSimTown& T = World.Towns[Bests[k].Town];
			const int64 Toll = Stake * (T.Country != World.Country ? RealmOn(World) ? TollInto(World, T.Country) : CountryOf(World).Toll : 0) / JnyOne;
			const int64 Gain = Bests[k].Out + Bests[k].Back - DayCost * 2 * JnyDays(World, T.RoadM) - Toll - Stake * Risk / JnyOne;
			if (Gain > Plan.Gain) { Plan.Gain = Gain; Plan.Town = Bests[k].Town; Plan.Out = Bests[k].OutGood; Plan.Back = Bests[k].BackGood; }
		}
		return Plan;
	}

	// Il achete aux gens, du moins cher au plus cher, tant que cela vaut le voyage.
	void JnyLoad(FSimWorld& World, FSimJourney& J, FGoodIndex Good, int64 MaxPrice, int32 RoomKg)
	{
		FSimLocation* Cart = SimStock::Find(World, J.Cart);
		if (!Good.IsValid() || !Cart) { return; }
		const int32 Weight = FMath::Max(1, World.Catalog->Goods[Good.Value].WeightG);
		int32 Room = (int32)((int64)RoomKg * 1000 / Weight);
		TArray<TPair<int32, int32>> From;                          // prix, position
		for (int32 i = 0; i < World.Sellers.Num(); ++i)
		{
			const FSimSellerPrice& P = World.Sellers[i];
			if (P.Good == Good && P.Offer > 0 && P.Price > 0 && P.Price < MaxPrice && P.Place != J.Cart) { From.Emplace(P.Price, i); }
		}
		From.Sort([](const TPair<int32, int32>& A, const TPair<int32, int32>& B) { return A.Key != B.Key ? A.Key < B.Key : A.Value < B.Value; });
		for (const TPair<int32, int32>& F : From)
		{
			FSimSellerPrice& P = World.Sellers[F.Value];
			FSimLocation* Place = SimStock::Find(World, P.Place);
			const int32 Wish = (int32)FMath::Min3<int64>(Room, P.Offer, Cart->Money / P.Price);
			if (!Place || Wish <= 0) { continue; }
			const int32 Got = SimStock::Move(World, *Place, *Cart, Good, Wish);
			PayMoney(*Cart, *Place, (int64)Got * P.Price);
			P.Sold = (uint16)FMath::Min<int32>(MAX_uint16, P.Sold + Got);
			P.Offer -= Got;
			Room -= Got;
			World.JourneyStats.OutKg += (int64)Got * Weight / 1000;
		}
		// Le reste de la place : du grain que le domaine a en trop. Il n'avance pas l'argent, il partage la vente.
		FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
		if (World.Eco.CropOf(Good) == ECrop::None || !Hall || Room <= 0) { return; }
		const int64 Spare = DomainGrainKg(World) - (int64)World.MouthsTotal * World.Economy.FoodGramsPerDay * World.JourneyRules.HallKeepDays / 1000;
		J.HallKg = Spare > 0 ? SimStock::Move(World, *Hall, *Cart, Good, (int32)FMath::Min<int64>(Room, Spare)) : 0;
		World.JourneyStats.HallKg += J.HallKg;
		World.JourneyStats.OutKg += J.HallKg;
	}

	void JnyEmptyInto(FSimWorld& World, FLocationId From, FLocationId To)
	{
		FSimLocation* A = SimStock::Find(World, From);
		FSimLocation* B = SimStock::Find(World, To);
		if (!A || !B) { return; }
		for (int32 g = 0; g < World.Catalog->Goods.Num(); ++g)
		{
			const int32 Have = SimStock::Count(*A, FGoodIndex::Make(g));
			if (Have > 0) { SimStock::Move(World, *A, *B, FGoodIndex::Make(g), Have); }
		}
	}

	// Il rend ce qui n'est pas a lui, et rapporte le reste chez lui.
	void JnySettle(FSimWorld& World, FSimJourney& J)
	{
		FSimLocation* Cart = SimStock::Find(World, J.Cart);
		FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
		const FNpcRecord* R = World.FindNpc(J.Npc);
		FSimLocation* Home = R ? SimStock::Find(World, R->State.Home) : nullptr;
		if (!Cart || Cart->Money <= 0) { return; }
		if (Hall && J.HallMoney > 0)
		{
			const int64 Due = FMath::Min(J.HallMoney, Cart->Money);
			PayMoney(*Cart, *Hall, Due);
			World.JourneyStats.HallMoney += Due;
			J.HallMoney -= Due;
		}
		if (FSimLocation* To = Home ? Home : Hall) { PayMoney(*Cart, *To, Cart->Money); }
	}

	void JnyHome(FSimWorld& World, FNpcId Npc)
	{
		const FNpcRecord* R = World.FindNpc(Npc);
		if (!R || !IsSimulatedNpc(*R) || FindHeld(World, Npc)) { return; }
		InterruptActivity(World, Npc);
		FSimActivityChoice C;
		C.Location = World.FindNpc(Npc)->State.Home;
		C.DurationMinutes = 60;
		BeginChosenActivity(World, Npc, C);
	}

	int64 JnyWorth(const FSimWorld& World, const FSimLocation& Cart)
	{
		int64 Worth = Cart.Money;
		for (const FSimStockLine& L : Cart.Stock) { if (L.GoodIndex.IsValid()) { Worth += (int64)L.Quantity * GoingPrice(World, L.GoodIndex); } }
		return Worth;
	}

	// Une bande au bord de la route. Elle regarde combien ils sont, et ce qu'on dit du chargement.
	void JnyAmbush(FSimWorld& World, FNpcId Npc, FLocationId Camp)
	{
		const int32 At = JnyAt(World, Npc);
		const FNpcRecord* R = World.FindNpc(Npc);
		if (At == INDEX_NONE || !R || !IsSimulatedNpc(*R)) { return; }
		const FLocationId CartId = World.Journeys[At].Cart;
		TArray<FNpcId> Band;
		for (const FSimOutlaw& O : World.Outlaws) { const FNpcRecord* B = World.FindNpc(O.Npc); if (O.Camp == Camp && B && IsSimulatedNpc(*B)) { Band.Add(O.Npc); } }
		if (Band.Num() == 0) { return; }
		FJourneyStats& S = World.JourneyStats;
		++S.Ambushes;
		int32 Friends = 1;
		for (const FNpcId G : World.Journeys[At].Guards) { Friends += G.IsValid() ? 1 : 0; }
		const int64 Worth = JnyWorth(World, *SimStock::Find(World, CartId));
		const uint64 When = (uint64)(World.Now / 60);
		const int32 Heard = JnyDraw(World, 1, Npc.Value, When, 600) + 700;   // ce qu'ils en ont entendu : jamais juste
		const int32 Dare = 300 + 250 * (Band.Num() - 2 * Friends) + (int32)FMath::Min<int64>(600, Worth * Heard / JnyOne / 100);
		if (JnyDraw(World, 2, Npc.Value, When) >= Dare) { ++S.LetPass; return; }

		const int32 Courage = FMath::Clamp(PersonalityAt(World, *R, EPersonalityAxis::Courage), -100, 100);
		const TCHAR* What = TEXT("paie un tiers et passe");
		if (Friends > 1 || JnyDraw(World, 3, Npc.Value, When) < 200 + 4 * Courage)
		{
			++S.Fought;
			const FNpcId Defender = World.Journeys[At].Guards[0].IsValid() ? World.Journeys[At].Guards[0] : Npc;
			const EFightEnd End = FightNow(World, Band[0], Defender, FLocationId(), EFightIntent::Rob, EFightWeapon::Knife, EFightWeapon::Stick, Defender == Npc);
			if (End == EFightEnd::AFled || End == EFightEnd::AYielded || End == EFightEnd::ADown || End == EFightEnd::ADead) { ++S.Escaped; What = TEXT("se bat et passe"); }
			else
			{
				++S.Robbed;
				What = TEXT("se bat et perd tout");
				World.Journeys[JnyAt(World, Npc)].bRobbed = 1;
				FSimLocation* Cart = SimStock::Find(World, CartId);
				PayMoney(*Cart, *SimStock::Find(World, Camp), FMath::Max<int64>(0, Cart->Money));
				JnyEmptyInto(World, CartId, Camp);
				if (CaptureTraveller(World, Npc, Camp)) { What = TEXT("se bat, perd tout, et on le vend"); }   // phase 11C
			}
		}
		else
		{
			++S.Paid;
			FSimLocation* Cart = SimStock::Find(World, CartId);
			FSimLocation* Den = SimStock::Find(World, Camp);
			PayMoney(*Cart, *Den, FMath::Max<int64>(0, Cart->Money) / 3);
			for (int32 g = 0; g < World.Catalog->Goods.Num(); ++g)
			{
				const int32 Part = SimStock::Count(*Cart, FGoodIndex::Make(g)) / 3;
				if (Part > 0) { SimStock::Move(World, *Cart, *Den, FGoodIndex::Make(g), Part); }
			}
		}
		if (S.RobStory.IsEmpty())
		{
			S.RobStory = FString::Printf(TEXT("Jour %d : %u, avec un chargement de %lld deniers et %d compagnon(s), passe pres du camp %u ou ils sont %d. Il %s."),
				JnyToday(World), Npc.Value, (long long)Worth, Friends - 1, Camp.Value, Band.Num(), What);
		}
	}

	void JnyWet(FSimWorld& World, const FSimJourney& J)
	{
		if (!World.Weather.IsValid()) { return; }
		int32 Days = 0;
		for (int64 D = J.Depart / SimTime::Day; D <= World.Now / SimTime::Day; ++D) { Days += World.Weather->DayAt(D).RainMm >= World.JourneyRules.WetMm ? 1 : 0; }
		FSimLocation* Cart = SimStock::Find(World, J.Cart);
		for (int32 c = 1; Days > 0 && Cart && c < (int32)ECrop::Count; ++c)
		{
			const int32 Wet = SimStock::Count(*Cart, World.Eco.Crop[c]) * World.JourneyRules.WetPerMille * Days / JnyOne;
			if (Wet > 0) { World.JourneyStats.WetKg += SimStock::Destroy(World, *Cart, World.Eco.Crop[c], Wet); }
		}
	}

	// Le village n'en prendra pas plus que deux mois de besoin.
	int64 JnyVillageUse(const FSimWorld& World, int32 g) { return FMath::Max<int64>(1, (int64)TownNeedPerThousand(World.Catalog->Goods[g].Id) * World.MouthsTotal / 1000 / 6); }

	void JnyReachTown(FSimWorld& World, FSimJourney& J, int32 TownAt)
	{
		FJourneyStats& S = World.JourneyStats;
		++S.Reached;
		FSimTown& T = World.Towns[TownAt];
		JnyWet(World, J);
		FSimLocation* Cart = SimStock::Find(World, J.Cart);
		FSummaryTownMarket Market(World, TownAt);
		if (T.Country != World.Country)                            // le peage : une part de la charge, en argent, s'il en a
		{
			int64 Worth = 0;
			for (const FSimStockLine& L : Cart->Stock) { if (L.GoodIndex.IsValid()) { Worth += L.Quantity * Market.BidOf(L.GoodIndex); } }
			const TSharedPtr<const FCountryBook> Book = World.Countries.IsValid() ? World.Countries : LoadDefaultCountries();
			const FCountryDef* Def = Book.IsValid() ? Book->List.FindByPredicate([&T](const FCountryDef& C) { return C.Id == T.Country; }) : nullptr;
			const int64 Toll = FMath::Clamp<int64>(Worth * (RealmOn(World) ? TollInto(World, T.Country) : Def ? Def->Toll : 0) / JnyOne, 0, FMath::Max<int64>(0, Cart->Money));
			Cart->Money -= Toll;
			T.Money += Toll;
			S.Tolls += Toll;
		}
		for (int32 g = 0; g < World.Catalog->Goods.Num(); ++g)
		{
			const FGoodIndex Good = FGoodIndex::Make(g);
			const int32 Have = SimStock::Count(*Cart, Good);
			if (Have <= 0) { continue; }
			const int64 Before = Cart->Money;
			const int32 Sold = Market.SellTo(*Cart, Good, Have);
			if (World.Eco.CropOf(Good) != ECrop::None && J.HallKg > 0)
			{
				J.HallMoney += (Cart->Money - Before) * FMath::Min(J.HallKg, Have) / Have * World.JourneyRules.HallShare / JnyOne;
				J.HallKg = 0;
			}
			if (S.Story.IsEmpty() && Sold > 0)
			{
				S.Story = FString::Printf(TEXT("Jour %d : %u arrive a la ville %d apres %d km et vend %d %s pour %lld deniers."), JnyToday(World), J.Npc.Value, T.Id, T.RoadM / 1000, Sold, *World.Catalog->Goods[g].Id.ToString(), (long long)(Cart->Money - Before));
			}
		}
		// Ce qu'il voit de ses yeux.
		for (const int32 g : JnyTalkedGoods(World, TownAt, 6)) { JnyBelieve(World, J.Npc, T.Id, g, Market.BidOf(FGoodIndex::Make(g)), JnyOne); }
		// La nourriture, la sienne et celle des betes, pour l'aller et le retour.
		const FNpcRecord* R = World.FindNpc(J.Npc);
		const int32 RoomKg = R ? JnyRoomKg(World, *R) : 0;
		const int64 Food = FMath::Clamp<int64>(Market.AskOf(World.Eco.Crop[(int32)ECrop::Wheat]) * World.JourneyRules.FoodKgPerDay * 2 * JnyDays(World, T.RoadM) * RoomKg / World.JourneyRules.CartKg, 0, FMath::Max<int64>(0, Cart->Money));
		Cart->Money -= Food;
		T.Money += Food;
		// Et ce qu'il rapporte : ce qui laisse le plus, aux prix qu'il a maintenant sous les yeux. Jamais avec l'argent du domaine.
		const int64 Purse = Cart->Money - J.HallMoney;
		int32 Best = INDEX_NONE;
		int64 Most = 0, BestN = 0;
		for (int32 g = 0; Purse > 0 && g < World.Catalog->Goods.Num(); ++g)
		{
			const int32 Weight = World.Catalog->Goods[g].WeightG;
			if (Weight <= 0 || TownNeedPerThousand(World.Catalog->Goods[g].Id) <= 0) { continue; }
			const int64 Ask = Market.AskOf(FGoodIndex::Make(g));
			const int64 N = FMath::Min3<int64>((int64)RoomKg * 1000 / Weight, Purse / Ask, JnyVillageUse(World, g));
			const int64 Gain = (GoingPrice(World, FGoodIndex::Make(g)) - Ask) * N;
			if (Gain > Most) { Most = Gain; Best = g; BestN = N; }
		}
		if (Best != INDEX_NONE)
		{
			const int64 Before = Cart->Money;
			J.Want = FGoodIndex::Make(Best);
			const int32 Got = Market.BuyFrom(*Cart, J.Want, (int32)BestN);
			S.BackKg += (int64)Got * World.Catalog->Goods[Best].WeightG / 1000;
			if (Got > 0 && S.Story.Len() < 160) { S.Story += FString::Printf(TEXT(" Il en repart avec %d %s, payes %lld deniers."), Got, *World.Catalog->Goods[Best].Id.ToString(), (long long)(Before - Cart->Money)); }
		}
		J.State = EJourneyState::Back;
		J.PassedM = 0;
		J.Depart = ((World.Now / SimTime::Day) + 1) * SimTime::Day + (int64)World.JourneyRules.FromHour * 3600;   // une nuit a l'auberge
		J.Arrive = JnyArrival(World, J.Depart, T.RoadM);
	}

	void JnyReachHome(FSimWorld& World, FSimJourney& J)
	{
		++World.JourneyStats.Returned;
		JnyWet(World, J);
		const int64 Won = JnyWorth(World, *FindLocation(World, J.Cart)) - J.HallMoney - J.Stake;
		(Won >= 0 ? World.JourneyStats.Profit : World.JourneyStats.Losses) += FMath::Abs(Won);
		J.State = EJourneyState::Selling;
		J.HomeDay = JnyToday(World);
		if (Won > 0) { AskFeast(World, EFeast::Return, J.Npc); }   // phase 11D
		J.StepSeq = 0;
		EndEscort(World, J, !J.bRobbed);                            // les gardes d'abord
		J.Guards[0] = J.Guards[1] = FNpcId();
		JnySettle(World, J);
	}
}

// =====================================================================
//  Fonctions pures
// =====================================================================
int64 RoadSeconds(const FJourneyRules& Rules, FSimTime From, FSimTime To)
{
	const int64 Dawn = (int64)Rules.FromHour * 3600, Light = (int64)(Rules.ToHour - Rules.FromHour) * 3600;
	auto Upto = [Dawn, Light](FSimTime T) { return (T / SimTime::Day) * Light + FMath::Clamp<int64>(T % SimTime::Day - Dawn, 0, Light); };
	return FMath::Max<int64>(0, Upto(To) - Upto(From));
}

int32 JourneyMeters(const FJourneyRules& Rules, FSimTime Depart, FSimTime Arrive, int32 RoadM, FSimTime Now)
{
	const int64 All = FMath::Max<int64>(1, RoadSeconds(Rules, Depart, Arrive));
	return (int32)(RoadM * FMath::Clamp<int64>(RoadSeconds(Rules, Depart, FMath::Max(Depart, Now)), 0, All) / All);
}

FIntPoint PointOnRoad(TConstArrayView<FIntPoint> Road, int32 Meters)
{
	if (Road.Num() == 0) { return FIntPoint::ZeroValue; }
	double Left = FMath::Max(0, Meters);
	for (int32 i = 1; i < Road.Num(); ++i)
	{
		const double X = (double)Road[i].X - Road[i - 1].X, Y = (double)Road[i].Y - Road[i - 1].Y, Long = FMath::Sqrt(X * X + Y * Y);
		if (Left <= Long && Long > 0.0) { return Road[i - 1] + FIntPoint((int32)(X * Left / Long), (int32)(Y * Left / Long)); }
		Left -= Long;
	}
	return Road.Last();
}

// =====================================================================
//  Lecture
// =====================================================================
bool JourneysOn(const FSimWorld& World) { return World.JourneyRules.bEnabled && TownsOn(World); }

const FSimJourney* FindJourney(const FSimWorld& World, FNpcId Npc)
{
	const int32 At = World.Journeys.Num() > 0 ? JnyAt(World, Npc) : INDEX_NONE;
	return At != INDEX_NONE ? &World.Journeys[At] : nullptr;
}

const FSimJourney* JourneyOfCart(const FSimWorld& World, FLocationId Cart) { return World.Journeys.FindByPredicate([Cart](const FSimJourney& J) { return J.Cart == Cart; }); }

// Le sien, ou celui du marchand qu'il garde.
static const FSimJourney* JourneyWith(const FSimWorld& World, FNpcId Npc)
{
	const FSimJourney* J = FindJourney(World, Npc);
	if (J && J->State != EJourneyState::Selling) { return J; }
	return World.Journeys.FindByPredicate([Npc](const FSimJourney& X) { return X.State != EJourneyState::Selling && (X.Guards[0] == Npc || X.Guards[1] == Npc); });
}

bool IsTravelling(const FSimWorld& World, FNpcId Npc) { return Npc.IsValid() && World.Journeys.Num() > 0 && JourneyWith(World, Npc) != nullptr; }

FIntPoint JourneyPosition(const FSimWorld& World, const FSimJourney& J, FSimTime Now)
{
	const int32 At = JnyTownAt(World, J.Town);
	if (At == INDEX_NONE || J.State == EJourneyState::Selling) { return World.VillageCenterMeters; }
	const FSimTown& T = World.Towns[At];
	const int32 M = JourneyMeters(World.JourneyRules, J.Depart, J.Arrive, T.RoadM, Now);
	return PointOnRoad(T.Road, J.State == EJourneyState::Back ? T.RoadM - M : M);
}

FSimActivityChoice JourneyActivity(const FSimWorld& World, const FNpcRecord& R)
{
	const FSimJourney* J = JourneyWith(World, R.Identity.Id);
	const int32 Minute = (int32)((World.Now % SimTime::Day) / 60), From = World.JourneyRules.FromHour * 60, To = World.JourneyRules.ToHour * 60;
	const bool bDay = Minute >= From && Minute < To;
	FSimActivityChoice C;
	C.Location = J ? J->Cart : R.State.Home;
	C.Type = bDay ? ENpcActivity::Travel : ENpcActivity::Sleep;      // le soir : l'auberge, ou le bord de la route
	C.DurationMinutes = bDay ? To - Minute : (Minute >= To ? 24 * 60 - Minute + From : From - Minute);
	return C;
}

void JourneyTravelEnd(FSimWorld& World, FNpcId Npc)
{
	FNpcRecord* R = World.FindNpc(Npc);
	if (!R) { return; }
	FNpcNeed& Hunger = R->Needs[(int32)ENeed::Hunger];              // il mange ce qu'il a emporte ; c'est paye a la ville
	Hunger.SetValue(FMath::Min(Hunger.ValueAt(World.Now), 200), World.Now);
	R->State.HungryDays = R->State.HungryDays > 0 ? R->State.HungryDays - 1 : 0;
}

FNpcId TravellerBack(const FSimWorld& World, int32 Days)
{
	FNpcId Best;
	int32 Last = JnyToday(World) - Days;
	for (const FSimJourney& J : World.Journeys)
	{
		const FNpcRecord* R = World.FindNpc(J.Npc);
		if (J.State == EJourneyState::Selling && J.HomeDay > Last && R && IsSimulatedNpc(*R)) { Last = J.HomeDay; Best = J.Npc; }
	}
	return Best;
}

// =====================================================================
//  Partir, passer, arriver
// =====================================================================
bool StartJourney(FSimWorld& World, FNpcId Npc)
{
	const FNpcRecord* R = World.FindNpc(Npc);
	const FSimLocation* Home = R ? FindLocation(World, R->State.Home) : nullptr;
	const int32 RoomKg = R ? JnyRoomKg(World, *R) : 0;
	if (!Home || RoomKg <= 0 || !JourneysOn(World) || FindJourney(World, Npc)) { return false; }
	const FJourneyRules& Rules = World.JourneyRules;
	const int64 Stake = FMath::Max<int64>(0, Home->Money) * Rules.StakePerMille / JnyOne;
	const bool bFlood = World.Weather.IsValid() && World.Weather->DayAt(JnyToday(World)).FloodDm >= Rules.FloodDm;
	const FJnyPlan Plan = JnyChoose(World, *R, Stake, RoomKg);
	if (bFlood || Plan.Town == INDEX_NONE || Plan.Gain < (int64)Rules.MinGain * World.MarketLevel / JnyOne) { ++World.JourneyStats.Stayed; return false; }

	const FLocationId HomeId = R->State.Home;
	const FSimLocation* Hall = FindLocation(World, World.Eco.Hall);
	FSimJourney J;
	J.Npc = Npc;
	J.Cart = JnyFreeCart(World, Hall ? Hall->PositionMeters : Home->PositionMeters);   // Home et Hall ne valent plus rien ensuite
	J.Town = World.Towns[Plan.Town].Id;
	J.Stake = Stake;
	J.Want = Plan.Back;
	PayMoney(*SimStock::Find(World, HomeId), *SimStock::Find(World, J.Cart), Stake);
	int64 MaxPrice = 0;
	const FSimPriceBelief* Seen = !Plan.Out.IsValid() ? nullptr : World.PriceBeliefs.FindByPredicate([&](const FSimPriceBelief& B) { return B.Holder == Npc && B.Town == J.Town && B.Good == Plan.Out.Value; });
	if (Seen) { MaxPrice = (int64)Seen->Price * JnySure(World, *Seen) / JnyOne; }
	JnyLoad(World, J, Plan.Out, MaxPrice, RoomKg);
	J.Depart = (int64)JnyToday(World) * SimTime::Day + (int64)Rules.FromHour * 3600;
	if (J.Depart < World.Now) { J.Depart += SimTime::Day; }
	J.Arrive = JnyArrival(World, J.Depart, World.Towns[Plan.Town].RoadM);
	HireEscort(World, J, 2 * JnyDays(World, World.Towns[Plan.Town].RoadM));
	const int32 At = Algo::LowerBoundBy(World.Journeys, Npc.Value, [](const FSimJourney& X) { return X.Npc.Value; });
	World.Journeys.Insert(J, At);
	JnySchedule(World, World.Journeys[At]);
	++World.JourneyStats.Left;
	return true;
}

bool SendWalker(FSimWorld& World, FNpcId Npc, int32 Town)
{
	const int32 TownAt = JnyTownAt(World, Town);
	const FSimLocation* Hall = FindLocation(World, World.Eco.Hall);
	if (TownAt == INDEX_NONE || !Hall || !JourneysOn(World) || FindJourney(World, Npc) || IsTravelling(World, Npc)) { return false; }
	FSimJourney J;
	J.Npc = Npc;
	J.Cart = JnyFreeCart(World, Hall->PositionMeters);
	J.Town = Town;
	J.Depart = ((int64)JnyToday(World) + (World.Now % SimTime::Day > (int64)World.JourneyRules.FromHour * 3600 ? 1 : 0)) * SimTime::Day + (int64)World.JourneyRules.FromHour * 3600;
	J.Arrive = JnyArrival(World, J.Depart, World.Towns[TownAt].RoadM);
	const int32 At = Algo::LowerBoundBy(World.Journeys, Npc.Value, [](const FSimJourney& X) { return X.Npc.Value; });
	World.Journeys.Insert(J, At);
	JnySchedule(World, World.Journeys[At]);
	++World.JourneyStats.Left;
	return true;
}

void ExecuteJourneyStep(FSimWorld& World, FNpcId Npc, uint64 Seq)
{
	int32 At = JnyAt(World, Npc);
	if (At == INDEX_NONE || World.Journeys[At].StepSeq != Seq) { return; }
	const int32 TownAt = JnyTownAt(World, World.Journeys[At].Town);
	const FNpcRecord* R = World.FindNpc(Npc);
	if (TownAt == INDEX_NONE || !R || !IsSimulatedNpc(*R)) { World.Journeys[At].StepSeq = 0; return; }   // la nuit rangera
	const bool bBack = World.Journeys[At].State == EJourneyState::Back;
	if (World.Now >= World.Journeys[At].Arrive)
	{
		if (bBack)
		{
			const FNpcId Guards[2] = { World.Journeys[At].Guards[0], World.Journeys[At].Guards[1] };
			JnyReachHome(World, World.Journeys[At]);
			JnyHome(World, Npc);
			for (const FNpcId G : Guards) { if (G.IsValid()) { JnyHome(World, G); } }
			return;
		}
		JnyReachTown(World, World.Journeys[At], TownAt);
		JnySchedule(World, World.Journeys[At]);
		return;
	}
	const FSimTown& T = World.Towns[TownAt];
	const int32 M = JourneyMeters(World.JourneyRules, World.Journeys[At].Depart, World.Journeys[At].Arrive, T.RoadM, World.Now);
	TArray<FLocationId> Camps;
	for (const FSimLocation& L : World.Locations)
	{
		if (L.Kind != ELocationKind::Camp || JnyBand(World, L.Id) == 0) { continue; }
		const int32 C = JnyCampMeters(World, T, L);
		const int32 Along = C == INDEX_NONE ? INDEX_NONE : bBack ? T.RoadM - C : C;
		if (Along != INDEX_NONE && Along > World.Journeys[At].PassedM && Along <= M) { Camps.Add(L.Id); }
	}
	World.Journeys[At].PassedM = FMath::Max(World.Journeys[At].PassedM, M);
	for (const FLocationId C : Camps)
	{
		At = JnyAt(World, Npc);
		if (At != INDEX_NONE && !World.Journeys[At].bRobbed) { JnyAmbush(World, Npc, C); }
	}
	At = JnyAt(World, Npc);
	R = World.FindNpc(Npc);
	if (At == INDEX_NONE || !R || !IsSimulatedNpc(*R)) { return; }
	JnySchedule(World, World.Journeys[At]);
}

// =====================================================================
//  Chaque nuit
// =====================================================================
void JourneyVillageDay(FSimWorld& World)
{
	if (!JourneysOn(World)) { return; }
	const FJourneyRules& Rules = World.JourneyRules;
	const int32 Today = JnyToday(World);
	// 1) Ceux qui ne reviendront pas, et ceux qui ont fini de vendre.
	for (int32 i = World.Journeys.Num() - 1; i >= 0; --i)
	{
		FSimJourney& J = World.Journeys[i];
		const FNpcRecord* R = World.FindNpc(J.Npc);
		const bool bGone = !R || !IsSimulatedNpc(*R);
		if (J.State != EJourneyState::Selling)
		{
			if (!bGone) { continue; }
			++World.JourneyStats.Dead;
			EndEscort(World, J, false);
		}
		JnySettle(World, J);
		const FSimLocation* Cart = FindLocation(World, J.Cart);
		const int32 Days = Today - J.HomeDay;
		if (!bGone && (Days < 7 || (Days < Rules.SellDays && Cart && Cart->Stock.Num() > 0))) { continue; }   // les betes se reposent ; il vend
		JnyEmptyInto(World, J.Cart, World.Eco.Hall);               // un chariot retrouve, ou un invendu : au domaine
		World.Journeys.RemoveAt(i);
	}
	World.PriceBeliefs.RemoveAll([&World](const FSimPriceBelief& B) { const FNpcRecord* R = World.FindNpc(B.Holder); return !R || !IsSimulatedNpc(*R) || JnySure(World, B) <= 0; });

	// 2) Les autres : une fois par semaine, chacun son jour. Il ecoute a l'auberge, il compte, et il part ou il reste.
	TArray<FNpcId> Who;
	for (const FNpcRecord& R : World.Population)
	{
		const FNpcId Id = R.Identity.Id;
		if (!IsSimulatedNpc(R) || (int32)(Id.Value % 7) != Today % 7 || JnyRoomKg(World, R) <= 0 || R.GetAgeYears(World.Now) < 18) { continue; }
		if (FindJourney(World, Id) || FindHeld(World, Id) || FindOutlaw(World, Id) || IsBedridden(World, Id)) { continue; }
		Who.Add(Id);
	}
	for (const FNpcId Id : Who)
	{
		const int32 TownAt = JnyDraw(World, 4, Id.Value, (uint64)Today, World.Towns.Num() - 1);
		const TArray<int32> Talked = JnyTalkedGoods(World, TownAt, 6);
		FSummaryTownMarket Market(World, TownAt);
		for (int32 k = 0; k < FMath::Min(3, Talked.Num()); ++k)
		{
			const int32 g = Talked[JnyDraw(World, 5 + k, Id.Value, (uint64)Today, Talked.Num() - 1)];
			const int32 Error = JnyDraw(World, 8 + k, Id.Value, (uint64)Today, 2 * Rules.InnError) - Rules.InnError;
			JnyBelieve(World, Id, World.Towns[TownAt].Id, g, Market.BidOf(FGoodIndex::Make(g)) * (JnyOne + Error) / JnyOne, Rules.InnSure + 100 * k);
		}
		if (StartJourney(World, Id)) { continue; }
		// Ruine : il n'a plus de quoi charger. Il prend un sac et vend de porte en porte.
		FNpcRecord* R = World.FindNpc(Id);
		const FSimJobDef* Job = FindJob(World, R->State.Job);
		const FSimLocation* Home = FindLocation(World, R->State.Home);
		if (Job && Job->Name == TEXT("Merchant") && Home && Home->Money * Rules.StakePerMille / JnyOne < (int64)Rules.MinStake * World.MarketLevel / JnyOne)
		{
			const FSimJobDef* Pack = World.Jobs.FindByPredicate([](const FSimJobDef& X) { return X.Name == TEXT("Peddler"); });
			if (Pack) { R->State.Job = Pack->Id; ++World.JourneyStats.Ruined; }
		}
	}
}

// =====================================================================
//  Texte, controle, sauvegarde
// =====================================================================
FString DescribeJourneys(const FSimWorld& World)
{
	const FJourneyStats& S = World.JourneyStats;
	int32 OnRoad = 0;
	for (const FSimJourney& J : World.Journeys) { OnRoad += J.State != EJourneyState::Selling ? 1 : 0; }
	FString Text = FString::Printf(TEXT("Voyages : %lld departs (%lld fois reste), %lld arrives, %lld rentres, %d sur la route ; emporte %lld kg dont %lld du domaine (%lld deniers pour lui), rapporte %lld kg ; peages %lld, mouille %lld kg ; gain compte aux prix du village avant la vente %lld, perte %lld"),
		(long long)S.Left, (long long)S.Stayed, (long long)S.Reached, (long long)S.Returned, OnRoad, (long long)S.OutKg, (long long)S.HallKg, (long long)S.HallMoney, (long long)S.BackKg, (long long)S.Tolls, (long long)S.WetKg, (long long)S.Profit, (long long)S.Losses);
	Text += FString::Printf(TEXT(" ; camps croises %lld : laisse passer %lld, paye %lld, battu %lld (depouille %lld, echappe %lld) ; morts en route %lld ; ruines %lld ; maladies rapportees %lld, perdues faute de voyageur %lld. %s %s"),
		(long long)S.Ambushes, (long long)S.LetPass, (long long)S.Paid, (long long)S.Fought, (long long)S.Robbed, (long long)S.Escaped, (long long)S.Dead, (long long)S.Ruined, (long long)S.SickBrought, (long long)S.SickLost, *S.Story, *S.RobStory);
	return Text;
}

bool ValidateJourneys(const FSimWorld& World, FString& OutError)
{
	for (int32 i = 0; i < World.Journeys.Num(); ++i)
	{
		const FSimJourney& J = World.Journeys[i];
		const FSimLocation* Cart = FindLocation(World, J.Cart);
		if (i > 0 && World.Journeys[i - 1].Npc.Value >= J.Npc.Value) { OutError = TEXT("Voyages : ordre ou doublon"); return false; }
		if (!Cart || Cart->Kind != ELocationKind::Cart || Cart->Money < 0) { OutError = FString::Printf(TEXT("Voyage de %u : charrette impossible"), J.Npc.Value); return false; }
		if (J.State != EJourneyState::Selling && J.Arrive <= J.Depart) { OutError = FString::Printf(TEXT("Voyage de %u : il arrive avant de partir"), J.Npc.Value); return false; }
	}
	for (int32 i = 1; i < World.PriceBeliefs.Num(); ++i)
	{
		if (JnyKey(World.PriceBeliefs[i - 1]) >= JnyKey(World.PriceBeliefs[i])) { OutError = TEXT("Prix crus : ordre ou doublon"); return false; }
	}
	return true;
}

void SerializeJourneyBlock(FArchive& Ar, FSimWorld& World)
{
	auto Good = [&Ar, &World](int32& Index)                        // un bien se sauvegarde par son NOM
	{
		FName Name = Ar.IsSaving() && World.Catalog.IsValid() && World.Catalog->Goods.IsValidIndex(Index) ? World.Catalog->Goods[Index].Id : FName();
		SimArchive::SerializeName(Ar, Name);
		if (Ar.IsLoading()) { const FGoodIndex G = World.Catalog.IsValid() ? World.Catalog->FindGood(Name) : FGoodIndex(); Index = G.IsValid() ? (int32)G.Value : INDEX_NONE; }
	};
	int32 Num = World.Journeys.Num(), Beliefs = World.PriceBeliefs.Num(), Waits = World.SickWaits.Num();
	Ar << Num << Beliefs << Waits;
	if (Ar.IsLoading())
	{
		if (Num < 0 || Num > 100000 || Beliefs < 0 || Beliefs > 1000000 || Waits < 0 || Waits > 1000) { Ar.SetError(); return; }
		World.Journeys.Reset();
		World.Journeys.SetNum(Num);
		World.PriceBeliefs.Reset();
		World.PriceBeliefs.SetNum(Beliefs);
		World.SickWaits.Reset();
		World.SickWaits.SetNum(Waits);
	}
	for (FSimJourney& J : World.Journeys)
	{
		uint8 State = (uint8)J.State;
		int32 Want = J.Want.IsValid() ? (int32)J.Want.Value : INDEX_NONE;
		Ar << J.Npc << J.Cart << J.Town << J.Depart << J.Arrive << J.StepSeq << J.PassedM << J.HallKg << J.HallMoney << J.Stake << J.Guards[0] << J.Guards[1] << J.HomeDay << State << J.bRobbed;
		Good(Want);
		if (Ar.IsLoading()) { J.State = (EJourneyState)FMath::Min<uint8>(State, 2); J.Want = Want != INDEX_NONE ? FGoodIndex::Make(Want) : FGoodIndex(); }
	}
	for (FSimPriceBelief& B : World.PriceBeliefs)
	{
		int32 G = B.Good;
		Ar << B.Holder << B.Price << B.Day << B.Town << B.Sure;
		Good(G);
		if (Ar.IsLoading()) { B.Good = (uint8)FMath::Max(0, G); if (G == INDEX_NONE) { B.Holder = FNpcId(); } }
	}
	for (FSimSickWait& W : World.SickWaits) { Ar << W.Disease << W.Day; }
	if (Ar.IsLoading())
	{
		World.PriceBeliefs.RemoveAll([](const FSimPriceBelief& B) { return !B.Holder.IsValid(); });
		World.PriceBeliefs.Sort([](const FSimPriceBelief& A, const FSimPriceBelief& B) { return JnyKey(A) < JnyKey(B); });   // le catalogue a pu changer d'ordre
	}
}
