#include "Sim/SimTown.h"
#include "Sim/SimWorld.h"
#include "Sim/SimCalendar.h"
#include "Sim/SimArchive.h"
#include "Sim/SimMarket.h"
#include "Sim/SimWeather.h"
#include "Catalog/SimCatalog.h"
#include "Random/SimSeed.h"

// Phase 10D : les villes resumees. Noms prefixes "Twn".
namespace
{
	constexpr int32 TwnOne = 1000;

	int32 TwnDraw(uint64 Seed, uint64 Use, uint64 A, uint64 B, int32 Max)
	{
		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(SimSeed::Combine(SimSeed::Combine(Seed, (uint64)ESeedDomain::Town), 1000 + Use), A), B));
		return (int32)Rng.RangeInt(0, Max);
	}

	int32 TwnDist(FIntPoint A, FIntPoint B)
	{
		const double X = (double)A.X - B.X, Y = (double)A.Y - B.Y;
		return (int32)FMath::Sqrt(X * X + Y * Y);
	}

	int32 TwnLengthM(TConstArrayView<FIntPoint> Road)
	{
		int64 M = 0;
		for (int32 i = 1; i < Road.Num(); ++i) { M += TwnDist(Road[i - 1], Road[i]); }
		return (int32)FMath::Min<int64>(M, MAX_int32);
	}

	bool TwnIsGrain(const FSimWorld& World, int32 g) { return World.Eco.CropOf(FGoodIndex::Make(g)) != ECrop::None; }

	int64 TwnYearNeed(const FSimWorld& World, const FSimTown& T, int32 g) { return (int64)TownNeedPerThousand(World.Catalog->Goods[g].Id) * T.People / 1000; }

	int32 TwnDaysToHarvest(const FTownRules& Rules, int32 DayOfYear)
	{
		const int32 Year = SimCalendar::DaysPerYear;
		return ((Rules.HarvestFirstDay + Rules.HarvestDays / 2 - DayOfYear) % Year + Year) % Year;
	}

	// Ce qu'une ville tranquille aurait en reserve ce jour-la.
	int64 TwnNormal(const FSimWorld& World, const FSimTown& T, int32 g, int32 DayOfYear)
	{
		const FTownRules& Rules = World.TownRules;
		const int32 Days = TwnIsGrain(World, g) ? TwnDaysToHarvest(Rules, DayOfYear) + Rules.GrainReserveDays : Rules.ReserveDays;
		return FMath::Max<int64>(1, TwnYearNeed(World, T, g) * Days / SimCalendar::DaysPerYear);
	}

	int32 TwnWantedPrice(const FSimWorld& World, const FSimTown& T, int32 g, int32 DayOfYear)
	{
		const FTownRules& Rules = World.TownRules;
		return (int32)FMath::Clamp<int64>(TwnNormal(World, T, g, DayOfYear) * TwnOne / FMath::Max(1, T.Stock[g]), Rules.PriceMin, Rules.PriceMax);
	}

	// Une petite quantite par jour a partir d'une grande par an : le reste tombe au bon jour, rien ne se perd.
	int32 TwnShare(int64 PerYear, int64 Day, int32 Days) { const int64 K = Day % Days; return (int32)(PerYear * (K + 1) / Days - PerYear * K / Days); }

	// L'argent d'une ville vaut moins quand elle en a trop.
	int32 TwnLevel(const FSimWorld& World, const FSimTown& T)
	{
		return (int32)FMath::Clamp<int64>(T.Money * TwnOne / FMath::Max<int64>(1, (int64)T.People * World.TownRules.MoneyPerHead), World.TownRules.LevelMin, World.TownRules.LevelMax);
	}

	int64 TwnPrice(const FSimWorld& World, const FSimTown& T, int32 g)
	{
		const int64 Base = World.Eco.BasePrice.IsValidIndex(g) ? World.Eco.BasePrice[g] : 0;
		return FMath::Max<int64>(1, Base * T.Price[g] / TwnOne * TwnLevel(World, T) / TwnOne);
	}
}

bool TownsOn(const FSimWorld& World) { return World.TownRules.bEnabled && MarketOn(World) && LordOn(World) && World.Towns.Num() > 0; }

int32 TownNeedPerThousand(FName Good)
{
	struct FNeed { const TCHAR* Good; int32 PerYear; };
	static const FNeed Needs[] = {
		{ TEXT("Ble"), 120000 }, { TEXT("Seigle"), 90000 }, { TEXT("Avoine"), 38000 }, { TEXT("Biere"), 60000 }, { TEXT("Fromage"), 10000 }, { TEXT("ViandeSalee"), 10000 }, { TEXT("Sel"), 8000 },
		{ TEXT("Drap"), 500 }, { TEXT("Vetement"), 330 }, { TEXT("Chaussures"), 500 }, { TEXT("Cuir"), 300 }, { TEXT("Laine"), 1200 }, { TEXT("Pot"), 1000 }, { TEXT("Tonneau"), 50 }, { TEXT("Meuble"), 40 },
		{ TEXT("Fer"), 1000 }, { TEXT("Charbon"), 30000 }, { TEXT("Faux"), 25 }, { TEXT("Hache"), 25 }, { TEXT("Marteau"), 10 }, { TEXT("Pioche"), 15 }, { TEXT("Pince"), 5 },
		{ TEXT("Charrue"), 10 }, { TEXT("Charrette"), 5 }, { TEXT("Epee"), 5 }, { TEXT("Armure"), 2 },
	};
	static const TMap<FName, int32> ByName = [] { TMap<FName, int32> M; for (const FNeed& N : Needs) { M.Add(FName(N.Good), N.PerYear); } return M; }();
	const int32* Found = ByName.Find(Good);
	return Found ? *Found : 0;
}

// =====================================================================
//  Au depart, et apres un chargement
// =====================================================================
void RebuildTowns(FSimWorld& World)
{
	for (int32 a = 0; a < World.Towns.Num(); ++a)
	{
		TArray<TPair<int32, int32>> By;
		for (int32 b = 0; b < World.Towns.Num(); ++b) { if (b != a) { By.Emplace(TwnDist(World.Towns[a].Meters, World.Towns[b].Meters), b); } }
		By.Sort([](const TPair<int32, int32>& L, const TPair<int32, int32>& R) { return L.Key != R.Key ? L.Key < R.Key : L.Value < R.Value; });
		World.Towns[a].Near.Reset();
		for (int32 k = 0; k < FMath::Min(By.Num(), World.TownRules.Neighbours); ++k) { World.Towns[a].Near.Add(By[k].Value); }
	}
}

void SeedTowns(FSimWorld& World, TConstArrayView<FTownSeed> Seeds)
{
	if (!World.Catalog.IsValid() || World.Towns.Num() > 0) { return; }
	if (World.Eco.BasePrice.Num() == 0) { RebuildBasePrices(World); }
	const int32 DayOfYear = SimCalendar::ToDate(World.Now).DayOfYear;
	const TSharedPtr<const FCountryBook> Book = World.Countries.IsValid() ? World.Countries : LoadDefaultCountries();
	const int32 NumGoods = World.Catalog->Goods.Num();
	for (const FTownSeed& S : Seeds)
	{
		if (S.People <= 0) { continue; }
		FSimTown& T = World.Towns.AddDefaulted_GetRef();
		T.Id = S.Id;
		T.Meters = S.Meters;
		T.People = S.People;
		T.Road = S.Road;
		if (T.Road.Num() < 2) { T.Road = { World.VillageCenterMeters, S.Meters }; }
		T.RoadM = FMath::Max(1, TwnLengthM(T.Road));
		const int32 At = Book.IsValid() && Book->List.Num() > 0 ? CountryOfTown(*Book, World.WorldSeed, S.Meters, RealmRuled(World)) : INDEX_NONE;
		T.Country = Book.IsValid() && Book->List.IsValidIndex(At) ? Book->List[At].Id : World.Country;
		T.Money = (int64)S.People * World.TownRules.MoneyPerHead;
		World.InitialMoneyTotal += T.Money;                        // il existait deja ; on ne le comptait pas
		T.Stock.SetNumZeroed(NumGoods);
		T.Price.Init(TwnOne, NumGoods);
		for (int32 g = 0; g < NumGoods; ++g)
		{
			if (TownNeedPerThousand(World.Catalog->Goods[g].Id) <= 0) { continue; }
			T.Stock[g] = (int32)(TwnNormal(World, T, g, DayOfYear) * (700 + TwnDraw(World.WorldSeed, 1, (uint64)S.Id, (uint64)g, 600)) / TwnOne);
			T.Price[g] = TwnWantedPrice(World, T, g, DayOfYear);
			if (FSimGoodLedger* L = SimStock::Ledger(World, FGoodIndex::Make(g))) { L->Initial += T.Stock[g]; }
		}
	}
	RebuildTowns(World);
}

// =====================================================================
//  Chaque nuit
// =====================================================================
// Des le premier jour ; et une fois encore la nuit, pour une sauvegarde d'avant la phase 10D.
void TownOnDailyLifeEnabled(FSimWorld& World)
{
	if (World.TownRules.bEnabled && MarketOn(World) && LordOn(World) && World.Towns.Num() == 0) { SeedTowns(World, World.TownSeeds); }
}

void TownVillageDay(FSimWorld& World, const FSimDate& Date)
{
	TownOnDailyLifeEnabled(World);
	if (!TownsOn(World)) { return; }
	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_TownVillageDay);
	const FTownRules& Rules = World.TownRules;
	const int64 Today = World.Now / SimTime::Day;
	const int32 Year = SimCalendar::DaysPerYear;
	const int64 ThisYear = Today / Year;
	const int32 NumGoods = World.Catalog->Goods.Num();

	// Ceux qui sont partis du village avec leur bourse l'ont posee quelque part : dans la ville la plus proche.
	if (World.MoneyAway > 0) { World.Towns[TownNearest(World)].Money += World.MoneyAway; World.MoneyAway = 0; }

	const bool bHarvest = Date.DayOfYear >= Rules.HarvestFirstDay && Date.DayOfYear < Rules.HarvestFirstDay + Rules.HarvestDays;
	const int32 Season = TwnDraw(World.WorldSeed, 2, 0, (uint64)ThisYear, 2 * Rules.YearSpread) - Rules.YearSpread;   // bonne ou mauvaise annee pour toute la region
	for (FSimTown& T : World.Towns)
	{
		for (int32 g = 0; g < NumGoods; ++g)
		{
			const int64 Need = TwnYearNeed(World, T, g);
			if (Need <= 0) { continue; }
			FSimGoodLedger* L = SimStock::Ledger(World, FGoodIndex::Make(g));
			if (!L) { continue; }
			int32 Made = 0;
			if (TwnIsGrain(World, g))
			{
				if (bHarvest)
				{
					const int32 Land = TwnOne - Rules.FieldSpread + TwnDraw(World.WorldSeed, 3, (uint64)T.Id, (uint64)g, 2 * Rules.FieldSpread);
					const int32 Own = TwnDraw(World.WorldSeed, 4, (uint64)T.Id, (uint64)ThisYear, Rules.YearSpread) - Rules.YearSpread / 2;
					Made = TwnShare(Need * Land / TwnOne * (TwnOne + Season + Own) / TwnOne, Date.DayOfYear - Rules.HarvestFirstDay, Rules.HarvestDays);
				}
			}
			else
			{
				// Un artisan fait davantage de ce qui se vend cher : c'est ce qui empeche un stock de partir a l'infini.
				const int32 Craft = TwnOne - Rules.CraftSpread + TwnDraw(World.WorldSeed, 3, (uint64)T.Id, (uint64)g, 2 * Rules.CraftSpread);
				Made = TwnShare(Need * Craft / TwnOne * FMath::Clamp(T.Price[g], 500, 1800) / TwnOne, Date.DayOfYear, Year);
			}
			// Cher : on s'en passe un peu. Bon marche : on en use davantage.
			const int32 Wish = TwnShare(Need * FMath::Clamp(TwnOne - (T.Price[g] - TwnOne) / 5, 500, 1100) / TwnOne, Date.DayOfYear, Year);
			T.Stock[g] += Made;
			const int32 Used = FMath::Min(Wish, T.Stock[g]);
			T.Stock[g] -= Used;
			L->Produced += Made;
			L->Consumed += Used;
			World.TownStats.Made += Made;
			World.TownStats.Used += Used;
			World.TownStats.HungryDays += TwnIsGrain(World, g) && Used < Wish ? 1 : 0;
			// Les souris et l'humidite, comme au village.
			if (Date.DayOfMonth == 1 && TwnIsGrain(World, g))
			{
				const int32 Lost = (int32)((int64)T.Stock[g] * World.Economy.GrainLossPerMilleMonth / TwnOne);
				T.Stock[g] -= Lost;
				L->Destroyed += Lost;
			}
			const int32 Gap = TwnWantedPrice(World, T, g, Date.DayOfYear) - T.Price[g];
			T.Price[g] = FMath::Clamp(T.Price[g] + (FMath::Abs(Gap) < 10 ? Gap : Gap * Rules.PriceStep / TwnOne), Rules.PriceMin, Rules.PriceMax);
		}
	}

	// Entre voisines : de la moins chere a la plus chere, si l'ecart paie la route.
	const FGoodIndex Wheat = World.Eco.Crop[(int32)ECrop::Wheat];
	const int64 WheatPrice = Wheat.IsValid() && World.Eco.BasePrice.IsValidIndex(Wheat.Value) ? World.Eco.BasePrice[Wheat.Value] : 1;
	for (int32 a = 0; a < World.Towns.Num(); ++a)
	{
		for (const int32 b : World.Towns[a].Near)
		{
			FSimTown& From = World.Towns[a];
			FSimTown& To = World.Towns[b];
			const int32 Km = FMath::Max(1, TwnDist(From.Meters, To.Meters) / 1000);
			for (int32 g = 0; g < NumGoods; ++g)
			{
				if (From.Stock[g] <= 0 || TownNeedPerThousand(World.Catalog->Goods[g].Id) <= 0) { continue; }
				const int64 Here = TwnPrice(World, From, g), There = TwnPrice(World, To, g);
				const int64 Haul = FMath::Max<int64>(1, WheatPrice * Rules.CarryPerMilleKm * Km / TwnOne * FMath::Max(1, World.Catalog->Goods[g].WeightG) / 1000);
				if (There <= Here + Haul) { continue; }
				const int64 Pay = (Here + There) / 2;
				const int64 Most = TwnNormal(World, From, g, Date.DayOfYear) * Rules.FlowPerMille / TwnOne;
				const int32 Moved = (int32)FMath::Min3<int64>(Most, From.Stock[g], To.Money / 20 / Pay);
				if (Moved <= 0) { continue; }
				From.Stock[g] -= Moved;
				To.Stock[g] += Moved;
				To.Money -= Moved * Pay;
				From.Money += Moved * Pay;
				++World.TownStats.Flows;
				World.TownStats.FlowMoney += Moved * Pay;
			}
		}
	}
}

int64 TownMoney(const FSimWorld& World)
{
	int64 Total = 0;
	for (const FSimTown& T : World.Towns) { Total += T.Money; }
	return Total;
}

int32 TownNearest(const FSimWorld& World)
{
	int32 Best = INDEX_NONE;
	for (int32 i = 0; i < World.Towns.Num(); ++i) { if (Best == INDEX_NONE || World.Towns[i].RoadM < World.Towns[Best].RoadM) { Best = i; } }
	return Best;
}

// =====================================================================
//  La porte du commerce
// =====================================================================
int64 FSummaryTownMarket::AskOf(FGoodIndex Good) const
{
	return FMath::Max<int64>(1, TwnPrice(World, World.Towns[Town], Good.Value) * (TwnOne + World.Economy.HallMarginPerMille) / TwnOne);
}

int64 FSummaryTownMarket::BidOf(FGoodIndex Good) const
{
	return TownNeedPerThousand(World.Catalog->Goods[Good.Value].Id) > 0 ? TwnPrice(World, World.Towns[Town], Good.Value) * (TwnOne - World.Economy.HallMarginPerMille) / TwnOne * WelcomePerMille(World, World.Towns[Town].Country) / TwnOne : 0;
}

int32 FSummaryTownMarket::SellTo(FSimLocation& Cart, FGoodIndex Good, int32 Quantity)
{
	const int64 Price = BidOf(Good);
	if (Price <= 0 || Quantity <= 0) { return 0; }
	FSimTown& T = World.Towns[Town];
	const int32 Sold = SimStock::Take(Cart, Good, (int32)FMath::Min<int64>(Quantity, T.Money / Price));
	T.Stock[Good.Value] += Sold;
	T.Money -= Sold * Price;
	Cart.Money += Sold * Price;
	return Sold;
}

int32 FSummaryTownMarket::BuyFrom(FSimLocation& Cart, FGoodIndex Good, int32 Quantity)
{
	FSimTown& T = World.Towns[Town];
	const int64 Price = AskOf(Good);
	const int32 Bought = (int32)FMath::Min3<int64>(Quantity, T.Stock[Good.Value] / 4, FMath::Max<int64>(0, Cart.Money) / Price);   // jamais plus d'un quart : la ville garde de quoi vivre
	if (Bought <= 0) { return 0; }
	T.Stock[Good.Value] -= Bought;
	SimStock::Add(World, Cart, Good, Bought);
	Cart.Money -= Bought * Price;
	T.Money += Bought * Price;
	return Bought;
}

// =====================================================================
//  Essais, debug, sauvegarde
// =====================================================================
TArray<FTownSeed> MakeTestTowns(uint64 Seed, FIntPoint Center, int32 Count)
{
	TArray<FTownSeed> Out;
	for (int32 i = 0; i < Count; ++i)
	{
		FTownSeed S;
		S.Id = 1000 + i;
		const double Angle = (i + TwnDraw(Seed, 5, (uint64)i, 0, 1000) / 1000.0) * 2.0 * UE_DOUBLE_PI / Count;
		const int32 Far = 9000 + TwnDraw(Seed, 5, (uint64)i, 1, 26000);
		S.Meters = Center + FIntPoint((int32)(FMath::Cos(Angle) * Far), (int32)(FMath::Sin(Angle) * Far));
		S.People = 1200 + TwnDraw(Seed, 5, (uint64)i, 2, i == 0 ? 14000 : 5000);
		const FIntPoint Mid = (Center + S.Meters) / 2 + FIntPoint(TwnDraw(Seed, 5, (uint64)i, 3, 3000) - 1500, TwnDraw(Seed, 5, (uint64)i, 4, 3000) - 1500);   // une route n'est jamais droite
		S.Road = { Center, Mid, S.Meters };
		Out.Add(MoveTemp(S));
	}
	return Out;
}

FString DescribeTowns(const FSimWorld& World)
{
	if (World.Towns.Num() == 0) { return TEXT("Aucune autre ville"); }
	const FTownStats& S = World.TownStats;
	FString Text = FString::Printf(TEXT("%d villes : %lld echanges entre elles (%lld deniers), %lld jours sans assez de grain"), World.Towns.Num(), (long long)S.Flows, (long long)S.FlowMoney, (long long)S.HungryDays);
	const FGoodIndex Wheat = World.Eco.Crop[(int32)ECrop::Wheat];
	for (const FSimTown& T : World.Towns)
	{
		Text += FString::Printf(TEXT("\n  Ville %d (%s) : %d habitants, a %d km, caisse %lld ; ble a %d pour mille"), T.Id, *T.Country.ToString(), T.People, T.RoadM / 1000, (long long)T.Money, Wheat.IsValid() ? T.Price[Wheat.Value] : 0);
		int32 Dear = INDEX_NONE, Cheap = INDEX_NONE;
		for (int32 g = 0; World.Catalog.IsValid() && g < T.Price.Num(); ++g)
		{
			if (TownNeedPerThousand(World.Catalog->Goods[g].Id) <= 0) { continue; }
			if (Dear == INDEX_NONE || T.Price[g] > T.Price[Dear]) { Dear = g; }
			if (Cheap == INDEX_NONE || T.Price[g] < T.Price[Cheap]) { Cheap = g; }
		}
		if (Dear != INDEX_NONE) { Text += FString::Printf(TEXT(" ; manque de %s (%d), a trop de %s (%d)"), *World.Catalog->Goods[Dear].Id.ToString(), T.Price[Dear], *World.Catalog->Goods[Cheap].Id.ToString(), T.Price[Cheap]); }
	}
	return Text;
}

bool ValidateTowns(const FSimWorld& World, FString& OutError)
{
	for (const FSimTown& T : World.Towns)
	{
		if (T.Money < 0) { OutError = FString::Printf(TEXT("Ville %d : caisse negative (%lld)"), T.Id, (long long)T.Money); return false; }
		if (T.Road.Num() < 2 || T.RoadM <= 0) { OutError = FString::Printf(TEXT("Ville %d : pas de route"), T.Id); return false; }
		for (const int32 Q : T.Stock) { if (Q < 0) { OutError = FString::Printf(TEXT("Ville %d : stock negatif"), T.Id); return false; } }
	}
	return true;
}

void SerializeTownBlock(FArchive& Ar, FSimWorld& World)
{
	int32 Num = World.Towns.Num();
	Ar << Num;
	if (Ar.IsLoading())
	{
		if (Num < 0 || Num > 4096) { Ar.SetError(); return; }
		World.Towns.Reset();
		World.Towns.SetNum(Num);
	}
	const int32 NumGoods = World.Catalog.IsValid() ? World.Catalog->Goods.Num() : 0;
	for (FSimTown& T : World.Towns)
	{
		Ar << T.Id << T.Meters << T.People << T.Money << T.RoadM << T.Road;
		SimArchive::SerializeName(Ar, T.Country);
		int32 Lines = 0;                                           // par NOM : le catalogue peut changer d'ordre
		if (Ar.IsLoading()) { T.Stock.SetNumZeroed(NumGoods); T.Price.Init(TwnOne, NumGoods); }
		else { for (int32 g = 0; g < NumGoods; ++g) { Lines += TownNeedPerThousand(World.Catalog->Goods[g].Id) > 0 ? 1 : 0; } }
		Ar << Lines;
		if (Ar.IsLoading())
		{
			for (int32 k = 0; k < Lines && !Ar.IsError(); ++k)
			{
				FName Good;
				int32 Quantity = 0, Price = 0;
				SimArchive::SerializeName(Ar, Good);
				Ar << Quantity << Price;
				const FGoodIndex At = World.Catalog.IsValid() ? World.Catalog->FindGood(Good) : FGoodIndex();
				if (At.IsValid()) { T.Stock[At.Value] = Quantity; T.Price[At.Value] = Price; }
			}
		}
		else
		{
			for (int32 g = 0; g < NumGoods; ++g)
			{
				if (TownNeedPerThousand(World.Catalog->Goods[g].Id) <= 0) { continue; }
				FName Good = World.Catalog->Goods[g].Id;
				SimArchive::SerializeName(Ar, Good);
				Ar << T.Stock[g] << T.Price[g];
			}
		}
	}
	if (Ar.IsLoading() && !Ar.IsError()) { RebuildTowns(World); }
}
