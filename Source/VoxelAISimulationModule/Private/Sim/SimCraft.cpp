#include "Sim/SimCraft.h"
#include "Sim/SimWorld.h"
#include "Sim/SimCalendar.h"
#include "Sim/SimWeather.h"
#include "Random/SimSeed.h"
#include "Algo/BinarySearch.h"

// Noms prefixes "Craft" : uniques dans le build unity.

bool CraftOn(const FSimWorld& World) { return World.Craft.bEnabled; }

bool IsJobOpen(const FSimWorld& World, int32 JobIndex)
{
	return World.Jobs.IsValidIndex(JobIndex) && (CraftOn(World) || JobIndex < CraftOldJobs) && (!World.Jobs[JobIndex].bClergy || FaithRuled(World));
}

int32 NumOpenJobs(const FSimWorld& World)
{
	if (!CraftOn(World)) { return FMath::Min(World.Jobs.Num(), CraftOldJobs); }
	int32 N = World.Jobs.Num();
	// Ni l'aventurier (on le devient) ni le journalier (faute de mieux) : personne n'en fait l'apprentissage ni le reve.
	while (N > 0 && (World.Jobs[N - 1].WorkersPerThousand <= 0 || World.Jobs[N - 1].bLabourer)) { --N; }
	return N;
}

int32 LabourerJob(const FSimWorld& World)
{
	return CraftOn(World) ? World.Jobs.IndexOfByPredicate([](const FSimJobDef& J) { return J.bLabourer; }) : INDEX_NONE;
}

void CountJobPlaces(const FSimWorld& World, int32 Inhabitants, TArray<int32>& Out)
{
	Out.SetNumZeroed(World.Jobs.Num());
	const bool bOn = CraftOn(World);
	for (int32 j = 0; j < World.Jobs.Num(); ++j)
	{
		if (!IsJobOpen(World, j)) { continue; }
		const FSimJobDef& Job = World.Jobs[j];
		// Coupee : la division tronquee d'avant. Allumee : au pour mille, au plus proche.
		Out[j] = bOn ? (Inhabitants * FMath::Max(0, Job.WorkersPerThousand) + 500) / 1000 : Inhabitants * FMath::Max(0, Job.WorkersPerHundred) / 100;
	}
	const int32 Labourer = LabourerJob(World);
	if (Labourer == INDEX_NONE || Inhabitants < World.Craft.EssentialFrom) { return; }
	for (int32 j = 0; j < World.Jobs.Num(); ++j)
	{
		if (!World.Jobs[j].bEssential || Out[j] > 0) { continue; }
		Out[j] = 1;                                                // pris sur les journaliers
		Out[Labourer] = FMath::Max(0, Out[Labourer] - 1);
	}
}

// =====================================================================
//  Les besoins de la maison (section 8)
// =====================================================================
namespace
{
	int32 CraftNeedsAt(const FSimWorld& World, FLocationId Home)
	{
		return Algo::LowerBoundBy(World.HomeNeeds, Home.Value, [](const FSimHomeNeeds& N) { return N.Home.Value; });
	}
}

const FSimHomeNeeds* FindHomeNeeds(const FSimWorld& World, FLocationId Home)
{
	const int32 At = CraftNeedsAt(World, Home);
	return World.HomeNeeds.IsValidIndex(At) && World.HomeNeeds[At].Home == Home ? &World.HomeNeeds[At] : nullptr;
}

uint8 FoodGroupOf(const FSimWorld& World, FGoodIndex Good)
{
	const FSimEconomyIndex& E = World.Eco;
	if (!Good.IsValid()) { return 0; }
	if (Good == E.Soup) { return FoodGroup::Vegetable; }
	if (Good == E.Meat || Good == E.SaltMeat || Good == E.Eggs) { return FoodGroup::Meat; }
	if (Good == E.Cheese) { return FoodGroup::Dairy; }
	return FoodGroup::Grain;
}

FGoodIndex CraftChooseFood(const FSimWorld& World, const FSimLocation& Home)
{
	const FSimHomeNeeds* N = CraftOn(World) ? FindHomeNeeds(World, Home.Id) : nullptr;
	if (!N) { return FGoodIndex(); }
	for (const FGoodIndex Food : World.Eco.Foods)
	{
		if ((N->Week & FoodGroupOf(World, Food)) == 0 && SimStock::Count(Home, Food) > 0) { return Food; }
	}
	return FGoodIndex();
}

void CraftNoteFood(FSimWorld& World, FLocationId Home, uint8 Group)
{
	if (!CraftOn(World)) { return; }
	const int32 At = CraftNeedsAt(World, Home);
	if (World.HomeNeeds.IsValidIndex(At) && World.HomeNeeds[At].Home == Home) { World.HomeNeeds[At].Week |= Group; }
}

void CraftVillageDay(FSimWorld& World)
{
	if (!CraftOn(World) || !World.Eco.IsReady()) { return; }
	const FCraftRules& C = World.Craft;
	const int64 Day = World.Now / SimTime::Day;
	const bool bCold = World.Weather.IsValid() && World.Weather->DayAt(Day).MinTempDeciC < C.HeatBelowDeciC;
	World.CraftStats.HeatDays += bCold ? 1 : 0;
	World.HomeNeeds.RemoveAll([&](const FSimHomeNeeds& N) { const FSimLocation* L = FindLocation(World, N.Home); return !L || L->Mouths == 0; });
	for (FSimLocation& L : World.Locations)                        // par Id croissant : le tableau reste trie
	{
		if (L.Kind != ELocationKind::House || L.Mouths == 0) { continue; }
		const int32 At = CraftNeedsAt(World, L.Id);
		if (!World.HomeNeeds.IsValidIndex(At) || World.HomeNeeds[At].Home != L.Id)
		{
			// Une maison nouvelle : ses affaires ont deja servi. Un depart different par maison, sinon tout le village rachete le meme jour.
			FSimHomeNeeds New;
			New.Home = L.Id;
			const uint64 H = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::CraftNeeds), L.Id.Value);
			New.Cloth = (uint16)(H % C.ClothDays);
			New.Shoes = (uint16)((H >> 16) % C.ShoeDays);
			New.Days = (uint16)((H >> 32) % C.FurnitureDays);
			New.LastWeek = FoodGroup::Grain | FoodGroup::Vegetable;
			World.HomeNeeds.Insert(New, At);
		}
		FSimHomeNeeds& N = World.HomeNeeds[At];

		uint8 Due = 0;
		N.Cloth = (uint16)FMath::Min<int32>(N.Cloth + L.Mouths, MAX_uint16);
		N.Shoes = (uint16)FMath::Min<int32>(N.Shoes + L.Mouths, MAX_uint16);
		if (N.Cloth >= C.ClothDays) { N.Cloth = (uint16)(N.Cloth - C.ClothDays); Due |= HomeLack::Cloth; }
		if (N.Shoes >= C.ShoeDays) { N.Shoes = (uint16)(N.Shoes - C.ShoeDays); Due |= HomeLack::Shoes; }
		N.Days = (uint16)((N.Days + 1) % C.FurnitureDays);
		if (N.Days % C.PotDays == 0) { Due |= HomeLack::Pot; }
		if (N.Days % C.BarrelDays == 0) { Due |= HomeLack::Barrel; }
		if (N.Days == 0) { Due |= HomeLack::Furniture; }
		// Un bon habit dure plus longtemps : le jour ou il devrait etre use, il tient encore, plus ou moins souvent selon sa qualite.
		for (int32 k = 0; Due != 0 && k < 4; ++k)
		{
			const int32 Life = World.Trade.Quality[(N.Made >> (2 * k)) & 3].LifePerMille;
			if ((Due & (1 << k)) == 0 || Life <= 1000) { continue; }
			const uint64 H = SimSeed::Combine(SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::CraftNeeds), L.Id.Value), (uint64)(Day * 8 + k));
			FSimRandom Rng(H);
			if (!Rng.ChancePerMille(1000000 / Life)) { Due &= (uint8)~(1 << k); }
		}
		N.Lack |= Due;
		for (int32 k = 0; k < 5; ++k)
		{
			const uint8 Bit = (uint8)(1 << k);
			World.CraftStats.Lacked[k] += (Due & Bit) ? 1 : 0;
			const FSimStockLine* New = (N.Lack & Bit) && World.Eco.LackGood[k].IsValid()
				? L.Stock.FindByPredicate([&](const FSimStockLine& S) { return S.GoodIndex == World.Eco.LackGood[k] && S.Quantity > 0; }) : nullptr;
			const uint8 Quality = New ? New->Quality : 0;
			if (New && SimStock::Consume(World, L, World.Eco.LackGood[k], 1) > 0)
			{
				if (k < 4) { N.Made = (uint8)((N.Made & ~(3 << (2 * k))) | (Quality << (2 * k))); }
				if (Quality == (uint8)EQuality::Poor)               // un mauvais habit a deja vecu un tiers de sa vie
				{
					if (k == 0) { N.Cloth = (uint16)(N.Cloth + C.ClothDays * 3 / 10); }
					if (k == 1) { N.Shoes = (uint16)(N.Shoes + C.ShoeDays * 3 / 10); }
				}
				N.Lack &= (uint8)~Bit;                             // le neuf remplace l'use
				++World.CraftStats.Worn[k];
			}
		}

		if (bCold)
		{
			// On garde toujours de quoi cuire : manger passe avant se chauffer.
			const bool bFire = SimStock::Count(L, World.Eco.Wood) >= C.HeatWood + World.Economy.WoodPerCooking;
			if (bFire) { World.CraftStats.HeatWood += SimStock::Consume(World, L, World.Eco.Wood, C.HeatWood); }
			N.Cold = bFire ? 0 : (uint8)FMath::Min(255, N.Cold + 1);
			World.CraftStats.ColdHomes += bFire ? 0 : 1;
		}
		else { N.Cold = 0; }

		if (Day % 7 == 0)
		{
			const bool bPoor = FMath::CountBits((uint64)N.Week) <= 1;
			N.PoorWeeks = bPoor ? (uint8)FMath::Min(255, N.PoorWeeks + 1) : 0;
			World.CraftStats.PoorHomeWeeks += bPoor ? 1 : 0;
			++World.CraftStats.HomeWeeks;
			N.LastWeek = N.Week;
			N.Week = 0;
		}
	}

	if (SimCalendar::ToDate(World.Now).DayOfMonth != 1) { return; }
	TArray<FNpcId> Sad;                                            // une emotion peut changer des tableaux : on choisit d'abord
	for (const FNpcRecord& R : World.Population)
	{
		if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 12) { continue; }
		const FSimHomeNeeds* N = FindHomeNeeds(World, R.State.Home);
		if (N && (N->PoorWeeks >= C.PoorWeeks || (N->Cold >= C.ColdNights) || (bCold && (N->Lack & HomeLack::Cloth)))) { Sad.Add(R.Identity.Id); }
	}
	for (const FNpcId Id : Sad) { AddFeeling(World, Id, EEmotion::Grief, C.LackSadness, EFeelingCause::Lacking, 0); }
}

int32 CraftFrailPerMille(const FSimWorld& World, const FNpcRecord& R)
{
	const FSimHomeNeeds* N = CraftOn(World) ? FindHomeNeeds(World, R.State.Home) : nullptr;
	if (!N) { return 1000; }
	const int32 Age = R.GetAgeYears(World.Now);
	int32 P = 1000;
	if (N->PoorWeeks >= World.Craft.PoorWeeks) { P = P * World.Craft.PoorFoodPerMille / 1000; }
	if (N->Cold >= World.Craft.ColdNights && (Age < 5 || Age > 60)) { P = P * World.Craft.ColdFrailPerMille / 1000; }
	return P;
}

int32 CraftFluPerMille(const FSimWorld& World, const FNpcRecord& R)
{
	const FSimHomeNeeds* N = CraftOn(World) ? FindHomeNeeds(World, R.State.Home) : nullptr;
	return N && (N->Lack & (HomeLack::Cloth | HomeLack::Shoes)) ? World.Craft.RagsFluPerMille : 1000;
}

int32 CraftCookPerMille(const FSimWorld& World, FLocationId Home)
{
	const FSimHomeNeeds* N = CraftOn(World) ? FindHomeNeeds(World, Home) : nullptr;
	return N && (N->Lack & HomeLack::Pot) ? World.Craft.NoPotCookPerMille : 1000;
}

FString DescribeCraft(const FSimWorld& World)
{
	if (!CraftOn(World)) { return TEXT("Travail : phase 10A coupee"); }
	const FCraftStats& S = World.CraftStats;
	static const TCHAR* Names[5] = { TEXT("habits"), TEXT("chaussures"), TEXT("pots"), TEXT("tonneaux"), TEXT("meubles") };
	FString T = TEXT("Besoins :");
	for (int32 k = 0; k < 5; ++k)
	{
		int32 Now = 0;
		for (const FSimHomeNeeds& N : World.HomeNeeds) { Now += (N.Lack >> k) & 1; }
		T += FString::Printf(TEXT(" %s %lld remplaces sur %lld uses (%d foyers sur %d en manquent) ;"), Names[k], (long long)S.Worn[k], (long long)S.Lacked[k], Now, World.HomeNeeds.Num());
	}
	return T + FString::Printf(TEXT("\nFeu : %lld nuits froides, %lld buches, %lld foyers-nuits sans feu ; nourriture : %lld semaines pauvres sur %lld"),
		(long long)S.HeatDays, (long long)S.HeatWood, (long long)S.ColdHomes, (long long)S.PoorHomeWeeks, (long long)S.HomeWeeks);
}

bool ValidateCraft(const FSimWorld& World, FString& OutError)
{
	for (int32 i = 0; i < World.HomeNeeds.Num(); ++i)
	{
		const FSimLocation* L = FindLocation(World, World.HomeNeeds[i].Home);
		if (!L || L->Kind != ELocationKind::House || (i > 0 && World.HomeNeeds[i - 1].Home.Value >= World.HomeNeeds[i].Home.Value))
		{
			OutError = FString::Printf(TEXT("Besoins : ligne %d hors d'ordre ou sans maison"), i);
			return false;
		}
	}
	return true;
}

FArchive& operator<<(FArchive& Ar, FSimHomeNeeds& N)
{
	return Ar << N.Home << N.Cloth << N.Shoes << N.Days << N.Lack << N.Week << N.LastWeek << N.PoorWeeks << N.Cold << N.Made;
}
