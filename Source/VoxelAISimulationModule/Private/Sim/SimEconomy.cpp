#include "Sim/SimEconomy.h"
#include "Sim/SimWorld.h"
#include "Sim/SimCalendar.h"
#include "Sim/SimCraft.h"
#include "Sim/SimAnimals.h"
#include "Sim/SimTrade.h"
#include "Sim/SimMarket.h"


// =====================================================================
//  Les stocks
// =====================================================================
FSimLocation* SimStock::Find(FSimWorld& World, FLocationId Id)
{
	const int32 Index = (int32)Id.Value - 1;
	return (Id.IsValid() && World.Locations.IsValidIndex(Index)) ? &World.Locations[Index] : nullptr;
}

FSimGoodLedger* SimStock::Ledger(FSimWorld& World, FGoodIndex Good)
{
	if (!Good.IsValid() || !World.LedgerByGood.IsValidIndex(Good.Value)) { return nullptr; }
	const int32 Index = World.LedgerByGood[Good.Value];
	return World.Ledger.IsValidIndex(Index) ? &World.Ledger[Index] : nullptr;
}

int32 SimStock::Count(const FSimLocation& Location, FGoodIndex Good)
{
	if (!Good.IsValid()) { return 0; }
	int32 Total = 0;
	for (const FSimStockLine& Line : Location.Stock)
	{
		if (Line.GoodIndex == Good) { Total += Line.Quantity; }
	}
	return Total;
}

// La ligne seule, sans la fiche d'une bete : pour ce fichier.
static void EcoAddLine(FSimWorld& World, FSimLocation& Location, FGoodIndex Good, int32 Quantity, int32 Durability, uint8 Quality = 0);

void SimStock::Add(FSimWorld& World, FSimLocation& Location, FGoodIndex Good, int32 Quantity)
{
	if (!World.Catalog.IsValid() || !Good.IsValid()) { return; }
	AddWorn(World, Location, Good, Quantity, World.Catalog->Good(Good).MaxDurability);
}

void SimStock::AddWorn(FSimWorld& World, FSimLocation& Location, FGoodIndex Good, int32 Quantity, int32 Durability)
{
	if (!World.Catalog.IsValid() || !Good.IsValid() || Quantity <= 0) { return; }
	// Phase 10A : une bete a aussi une fiche. Son usure devient son age, et sa ligne ne s'use plus.
	if (const int32 Species = BeastOf(World, Good); Species != INDEX_NONE)
	{
		const int32 Max = World.Catalog->Good(Good).MaxDurability;
		SimAnimals::Add(World, Location.Id, Species, Quantity, SimCalendar::DaysPerYear * (2 + FMath::Max(0, Max - Durability)));
		Durability = Max;
	}
	EcoAddLine(World, Location, Good, Quantity, Durability);
}

void EcoAddLine(FSimWorld& World, FSimLocation& Location, FGoodIndex Good, int32 Quantity, int32 Durability, uint8 Quality)
{
	// Une ligne par marchandise ET par usure. Une halle a des centaines d'outils neufs : une ligne chacun, et chaque prix
	// demande coutait un parcours qui grandissait avec la ville (17 fois plus lent a mille foyers, vu au banc d'essai).
	for (FSimStockLine& Line : Location.Stock)                 // ordre du tableau : deterministe
	{
		if (Line.GoodIndex == Good && Line.Durability == Durability && Line.Quality == Quality)
		{
			Line.Quantity += Quantity;
			return;
		}
	}
	FSimStockLine& Line = Location.Stock.AddDefaulted_GetRef();
	Line.Good = World.Catalog->Good(Good).Id;
	Line.GoodIndex = Good;
	Line.Quantity = Quantity;
	Line.Durability = Durability;
	Line.Quality = Quality;
}

int32 SimStock::Take(FSimLocation& Location, FGoodIndex Good, int32 Quantity)
{
	int32 Taken = 0;
	for (int32 i = 0; i < Location.Stock.Num() && Taken < Quantity; )
	{
		FSimStockLine& Line = Location.Stock[i];
		if (Line.GoodIndex != Good) { ++i; continue; }
		const int32 Part = FMath::Min(Line.Quantity, Quantity - Taken);
		Line.Quantity -= Part;
		Taken += Part;
		if (Line.Quantity <= 0) { Location.Stock.RemoveAt(i); }   // RemoveAt garde l'ordre des autres lignes
		else { ++i; }
	}
	return Taken;
}

void SimStock::Produce(FSimWorld& World, FSimLocation& Location, FGoodIndex Good, int32 Quantity)
{
	if (!Good.IsValid() || Quantity <= 0) { return; }
	Add(World, Location, Good, Quantity);
	if (FSimGoodLedger* L = Ledger(World, Good)) { L->Produced += Quantity; }
}

void SimStock::ProduceMade(FSimWorld& World, FSimLocation& Location, FGoodIndex Good, int32 Quantity, uint8 Quality)
{
	if (Quality == 0 || !World.Catalog.IsValid() || !Good.IsValid() || Quantity <= 0) { Produce(World, Location, Good, Quantity); return; }
	const int32 Max = World.Catalog->Good(Good).MaxDurability;
	EcoAddLine(World, Location, Good, Quantity, Max > 0 ? FMath::Max(1, Max * World.Trade.Quality[Quality].LifePerMille / 1000) : Max, Quality);
	if (FSimGoodLedger* L = Ledger(World, Good)) { L->Produced += Quantity; }
}

int32 SimStock::Consume(FSimWorld& World, FSimLocation& Location, FGoodIndex Good, int32 Quantity)
{
	const int32 Taken = Take(Location, Good, Quantity);
	if (const int32 Species = Taken > 0 ? BeastOf(World, Good) : INDEX_NONE; Species != INDEX_NONE) { SimAnimals::Remove(World, Location.Id, Species, Taken); }
	if (FSimGoodLedger* L = Ledger(World, Good)) { L->Consumed += Taken; }
	return Taken;
}

int32 SimStock::Destroy(FSimWorld& World, FSimLocation& Location, FGoodIndex Good, int32 Quantity)
{
	const int32 Taken = Take(Location, Good, Quantity);
	if (const int32 Species = Taken > 0 ? BeastOf(World, Good) : INDEX_NONE; Species != INDEX_NONE) { SimAnimals::Remove(World, Location.Id, Species, Taken); }
	if (FSimGoodLedger* L = Ledger(World, Good)) { L->Destroyed += Taken; }
	return Taken;
}

int32 SimStock::Move(FSimWorld& World, FSimLocation& From, FSimLocation& To, FGoodIndex Good, int32 Quantity)
{
	if (!World.Catalog.IsValid() || !Good.IsValid() || &From == &To || Quantity <= 0) { return 0; }
	// Un outil change de main tel qu'il est : une charrue a moitie usee reste a moitie usee.
	int32 Moved = 0;
	for (int32 i = 0; i < From.Stock.Num() && Moved < Quantity; )
	{
		FSimStockLine& Line = From.Stock[i];
		if (Line.GoodIndex != Good) { ++i; continue; }
		const int32 Part = FMath::Min(Line.Quantity, Quantity - Moved);
		EcoAddLine(World, To, Good, Part, Line.Durability, Line.Quality);    // To n'est pas From : Line reste valide
		Line.Quantity -= Part;
		Moved += Part;
		if (Line.Quantity <= 0) { From.Stock.RemoveAt(i); }
		else { ++i; }
	}
	if (const int32 Species = Moved > 0 ? BeastOf(World, Good) : INDEX_NONE; Species != INDEX_NONE) { SimAnimals::MoveHome(World, From.Id, To.Id, Species, Moved); }
	return Moved;
}

int32 SimStock::FindTool(const FSimWorld& World, const FSimLocation& Location, int32 TagBit)
{
	if (!World.Catalog.IsValid() || TagBit < 0) { return INDEX_NONE; }
	const uint64 Bit = uint64(1) << TagBit;
	for (int32 i = 0; i < Location.Stock.Num(); ++i)
	{
		const FSimStockLine& Line = Location.Stock[i];
		if (Line.GoodIndex.IsValid() && Line.Quantity > 0 && (World.Catalog->Good(Line.GoodIndex).ToolMask & Bit) != 0) { return i; }
	}
	return INDEX_NONE;
}

void SimStock::Wear(FSimWorld& World, FSimLocation& Location, int32 Line, int32 Amount, int32 Units)
{
	if (!Location.Stock.IsValidIndex(Line) || Amount <= 0 || Units <= 0 || BeastOf(World, Location.Stock[Line].GoodIndex) != INDEX_NONE) { return; }   // une bete vieillit, elle ne s'use pas
	if (Units < Location.Stock[Line].Quantity)
	{
		// Seules quelques unites de la ligne s'usent : elles partent sur leur propre ligne, a la FIN du tableau.
		FSimStockLine Worn = Location.Stock[Line];             // copie : Add peut deplacer le tableau
		Location.Stock[Line].Quantity -= Units;
		Worn.Quantity = Units;
		Line = Location.Stock.Add(Worn);
	}
	FSimStockLine& Tool = Location.Stock[Line];
	Tool.Durability -= Amount;
	if (Tool.Durability > 0) { return; }
	if (FSimGoodLedger* L = Ledger(World, Tool.GoodIndex)) { L->Destroyed += Tool.Quantity; }
	Location.Stock.RemoveAt(Line);
}

// =====================================================================
//  L'argent
// =====================================================================
void PayMoney(FSimLocation& From, FSimLocation& To, int64 Deniers)
{
	if (!ensureMsgf(Deniers >= 0, TEXT("PayMoney : montant negatif (%lld)"), Deniers)) { return; }
	From.Money -= Deniers;
	To.Money += Deniers;
}

int64 TotalMoney(const FSimWorld& World)
{
	int64 Total = World.MoneyAway + TownMoney(World) + HoardedMoney(World) + SocietyMoney(World);       // phase 9C : ceux qui sont partis ont emporte leur part ; 10C : l'argent enterre
	for (const FNpcRecord& R : World.Population) { Total += R.State.Money; }
	for (const FSimLocation& L : World.Locations) { Total += L.Money; }
	return Total;
}

// =====================================================================
//  Outils prives. Noms prefixes "Eco" : uniques dans le build unity.
// =====================================================================
namespace
{
	constexpr int32 EcoOne = 1000;

	const FSimLocation* EcoHall(const FSimWorld& World) { return FindLocation(World, World.Eco.Hall); }

	int64 EcoBuyPrice(const FSimWorld& World, int64 Price)     // ce que la halle DONNE a celui qui apporte
	{
		return Price * (EcoOne - World.Economy.HallMarginPerMille) / EcoOne;
	}
	int64 EcoSellPrice(const FSimWorld& World, int64 Price)    // ce que la halle DEMANDE a celui qui achete
	{
		return FMath::Max<int64>(1, Price * (EcoOne + World.Economy.HallMarginPerMille) / EcoOne);
	}

	int64 EcoHallEdibleKg(const FSimWorld& World)
	{
		if (LordOn(World)) { return DomainGrainKg(World); }         // phase 10C : l'intendant compte aussi sa grange
		const FSimLocation* Hall = EcoHall(World);
		int64 Kg = 0;
		for (int32 c = 1; Hall && c < (int32)ECrop::Count; ++c) { Kg += SimStock::Count(*Hall, World.Eco.Crop[c]); }
		return Kg;
	}

	int32 EcoDailyGrams(const FSimWorld& World, int32 Mouths) { return FMath::Max(1, Mouths * World.Economy.FoodGramsPerDay); }


	using FEcoWant = FSimWant;
	using FEcoWants = FSimWants;

	// Quelqu'un en vend-il ? Avant la phase 10B : la halle. Ensuite : l'un des quatre vendeurs qu'il regarde.
	int32 EcoFound(const FSimWorld& World, const FSimLocation& Buyer, FGoodIndex Good)
	{
		if (!MarketOn(World)) { return SimStock::Count(*EcoHall(World), Good); }
		const FMarketFind F = MarketFind(World, Buyer.Id, Good, false);
		if (F.Offer > 0 || World.Stalls.Num() == 0 || !IsMarketDay(World, World.Now / SimTime::Day)) { return F.Offer; }
		return MarketFind(World, Buyer.Id, Good, true).Offer;
	}
	bool EcoFoundGrain(const FSimWorld& World, const FSimLocation& Buyer)
	{
		if (!MarketOn(World)) { return EcoHallEdibleKg(World) > 0; }
		for (int32 c = 1; c < (int32)ECrop::Count; ++c) { if (EcoFound(World, Buyer, World.Eco.Crop[c]) > 0) { return true; } }
		return false;
	}

	int32 EcoTeams(const FSimWorld& World, const FSimLocation& Home) { return SimStock::Count(Home, World.Eco.Team); }
	// Une bete pour tirer la charrette : un boeuf, ou un cheval (phase 10A).
	bool EcoHasCart(const FSimWorld& World, const FSimLocation& Home)
	{
		return EcoTeams(World, Home) > 0 || (AnimalsOn(World) && SimStock::Count(Home, World.Eco.BeastGood[EBeast::Horse]) > 0);
	}

	void EcoHomeWants(const FSimWorld& World, const FSimLocation& Home, const FHomeFood& Food, FEcoWants& Out)
	{
		const FEconomyRules& E = World.Economy;
		const FSimParcel* Parcel = FindParcel(World, Home.Id);
		const int64 Purse = Home.Money;

		// 1) Manger. Le grain encore au champ compte : on ira le battre plutot que d'acheter.
		const int32 FieldKg = Parcel ? FieldGrainKg(World, *Parcel) : 0;
		const int32 Days = Food.DaysLeft + (int32)((int64)FieldKg * 1000 / EcoDailyGrams(World, Food.Mouths));
		// Phase 10C : l'inquiet achete d'avance, avec son argent a lui.
		const int32 Early = Food.Worry >= World.CrisisRules.BuyFrom ? 30 * (Food.Worry - World.CrisisRules.BuyFrom) / 700 : 0;
		if (Days < E.FoodLowDays + Early && EcoFoundGrain(World, Home))
		{
			FEcoWant& W = Out.AddDefaulted_GetRef();
			W.Quantity = (int32)((int64)EcoDailyGrams(World, Food.Mouths) * (E.FoodHighDays + Early - Days) / 1000) + 1;
			W.Urgency = 300 + 700 * FMath::Max(0, E.FoodLowDays - Days) / FMath::Max(1, E.FoodLowDays);
			W.bCredit = Days < E.FoodLowDays;
			W.Why = TEXT("acheter du grain");
		}
		// 2) Du bois pour le four.
		const int32 Wood = SimStock::Count(Home, World.Eco.Wood);
		// Phase 10A : l'hiver, il faut aussi de quoi chauffer.
		const int32 Month = CraftOn(World) ? SimCalendar::ToDate(World.Now).Month : 6;
		const int32 HeatPerDay = Month <= 3 || Month >= 9 ? World.Craft.HeatWood : 0;
		const int32 WoodLow = 3 + Food.Mouths * E.WoodPer100MouthsDay * E.WoodLowDays / 100 + (CraftOn(World) ? HeatPerDay * E.WoodLowDays : 0);
		if (Wood < WoodLow && (MarketOn(World) || EcoFound(World, Home, World.Eco.Wood) > 0))
		{
			FEcoWant& W = Out.AddDefaulted_GetRef();
			W.Good = World.Eco.Wood;
			W.Quantity = 3 + Food.Mouths * E.WoodPer100MouthsDay * E.WoodHighDays / 100 + (CraftOn(World) ? HeatPerDay * E.WoodHighDays : 0) - Wood;
			W.Urgency = 300 + 600 * (WoodLow - Wood) / WoodLow;   // sans credit : qui n'a pas d'argent ramasse du bois mort
			W.Why = TEXT("acheter du bois");
		}
		// Phase 10A : apres le ventre et le feu, le reste. Jamais a credit, et la bourse doit rester pleine a moitie.
		if (const FSimHomeNeeds* Needs = CraftOn(World) ? FindHomeNeeds(World, Home.Id) : nullptr)
		{
			auto Want = [&](FGoodIndex Good, int32 Quantity, int32 Urgency, int32 Keep, const TCHAR* Why)
			{
				if (!Good.IsValid() || Purse < (int64)Keep * Quantity * EcoSellPrice(World, HallPrice(World, Good)) || (!MarketOn(World) && EcoFound(World, Home, Good) <= 0)) { return; }   // phase 10B : il demande quand meme, et l'artisan le retient
				FEcoWant& W = Out.AddDefaulted_GetRef();
				W.Good = Good;
				W.Quantity = Quantity;
				W.Urgency = Urgency;
				W.Why = Why;
			};
			if (!Parcel && Food.Portions < Food.Mouths * 2) { Want(World.Eco.Bread, Food.Mouths * 3, 700, 1, TEXT("acheter du pain")); }
			static const int32 LackUrgency[5] = { 420, 400, 380, 260, 220 };
			for (int32 k = 0; Needs->Lack != 0 && k < 5; ++k)
			{
				if (Needs->Lack & (1 << k)) { Want(World.Eco.LackGood[k], 1, LackUrgency[k], 2, TEXT("acheter pour la maison")); }
			}
			// Les betes : du foin avant et pendant l'hiver, du sel avant la Toussaint, une vache si la bourse est pleine.
			if (Month >= 7 || Month <= 2)
			{
				if (const int32 Hay = HayMissingKg(World, Home); Hay > 0) { Want(World.Eco.Hay, Hay, 480, 0, TEXT("acheter du foin")); }
			}
			if ((Month == 8 || Month == 9) && SimStock::Count(Home, World.Eco.Salt) < 6 && FlockCount(World, Home.Id, EBeast::Pig) + FlockCount(World, Home.Id, EBeast::Sheep) > 0)
			{
				Want(World.Eco.Salt, 6, 350, 1, TEXT("acheter du sel"));
			}
			if (Parcel && AnimalsOn(World) && SimStock::Count(Home, World.Eco.BeastGood[EBeast::Cow]) == 0) 
			{
				const FSimHousePlan* Plan = FindHousePlan(World, Home.Id);
				const bool bSaved = Plan && Plan->Saving == ESaving::Beast;   // il a mis de cote pour cela
				Want(World.Eco.BeastGood[EBeast::Cow], 1, bSaved ? 450 : 240, bSaved ? 1 : 3, TEXT("acheter une vache"));
			}
			if (((Needs->Week | Needs->LastWeek) & FoodGroup::Meat) == 0) { Want(World.Eco.Meat, Food.Mouths, 200, 4, TEXT("acheter de la viande")); }
			if (((Needs->Week | Needs->LastWeek) & FoodGroup::Dairy) == 0) { Want(World.Eco.Cheese, Food.Mouths, 200, 4, TEXT("acheter du fromage")); }
		}
		if (!Parcel) { return; }

		// 3) Des semences, quand le semis approche.
		for (int32 c = 1; c < (int32)ECrop::Count; ++c)
		{
			const int32 Missing = SeedReserveKg(World, *Parcel, (ECrop)c, /*bOnlySoon*/ true) - SimStock::Count(Home, World.Eco.Crop[c]);
			if (Missing <= 0 || EcoFound(World, Home, World.Eco.Crop[c]) <= 0) { continue; }
			FEcoWant& W = Out.AddDefaulted_GetRef();
			W.Good = World.Eco.Crop[c];
			W.Quantity = Missing;
			W.Urgency = 650;
			W.bCredit = true;
			W.Why = TEXT("acheter des semences");
		}
		// 4) Les outils du champ : un de chaque.
		const FSimLocation* Place = FindLocation(World, Parcel->Place);
		for (const FGoodIndex Tool : World.Eco.FarmTools)
		{
			if (SimStock::Count(Home, Tool) + (Place ? SimStock::Count(*Place, Tool) : 0) > 0 || EcoFound(World, Home, Tool) <= 0) { continue; }
			if (Purse < EcoSellPrice(World, HallPrice(World, Tool))) { continue; }
			FEcoWant& W = Out.AddDefaulted_GetRef();
			W.Good = Tool;
			W.Quantity = 1;
			W.Urgency = 500;
			W.Why = TEXT("acheter un outil");
		}
		// 5) Une bete de trait : seulement si la bourse reste pleine apres.
		if (World.Eco.Team.IsValid() && EcoTeams(World, Home) < World.Farm.KeepAnimals
			&& Purse > 2 * EcoSellPrice(World, HallPrice(World, World.Eco.Team)) && EcoFound(World, Home, World.Eco.Team) > 0)
		{
			FEcoWant& W = Out.AddDefaulted_GetRef();
			W.Good = World.Eco.Team;
			W.Quantity = 1;
			W.Urgency = 300;
			W.Why = TEXT("acheter une bete de trait");
		}
	}

	// Ce qu'un foyer peut vendre sans se mettre en danger : ce qui depasse la prochaine moisson, semences comprises.
	int32 EcoHomeGrainSurplus(const FSimWorld& World, const FSimLocation& Home, const FHomeFood& Food, bool bEvenWithheld = false)
	{
		if (!bEvenWithheld && WithholdsGrain(World, Home.Id)) { return 0; }   // phase 10C : il attend que le prix monte
		const FSimParcel* Parcel = FindParcel(World, Home.Id);
		if (!Parcel) { return 0; }                             // qui ne recolte pas ne revend pas son pain
		// Pendant la moisson, le grain qu'on rentre EST le grain nouveau : il doit durer jusqu'a l'ete suivant. Sans cette ligne, les foyers
		// vendaient leur recolte en juillet pour presque rien et la rachetaient au printemps, dix fois plus cher (banc d'essai).
		int32 Days = DaysToNewGrain(World.Farm, World.Now);
		if (Days < World.Farm.FirstGrainDay - World.Farm.FirstHarvestDay()) { Days += SimCalendar::DaysPerYear; }
		if (Food.Worry >= World.CrisisRules.KeepFrom) { Days += World.CrisisRules.KeepDays * (Food.Worry - World.CrisisRules.KeepFrom) / 500; }   // phase 10C
		const int64 Need = (int64)EcoDailyGrams(World, Food.Mouths) * (Days + World.Economy.HomeSafetyDays) / 1000;
		const int64 Have = (int64)Food.TotalFreeKg + FieldGrainKg(World, *Parcel);
		return (int32)FMath::Clamp<int64>(Have - Need, 0, Food.TotalFreeKg);
	}

	const FSimJobCatalogDef* EcoShopJob(const FSimWorld& World, const FSimLocation& Shop)
	{
		const FSimJobDef* Job = FindJob(World, Shop.Job);
		return (Job && !Job->bWorksLand && Job->CatalogJobIndex.IsValid()) ? &World.Catalog->Job(Job->CatalogJobIndex) : nullptr;
	}

	// Phase 10B : le drap que le tisserand fait lui-meme lui revient a son cout, meme si plus personne n'en vend et que le prix s'envole.
	int64 EcoInputPrice(const FSimWorld& World, const FSimLocation& Shop, FGoodIndex Good)
	{
		const int64 Price = EcoSellPrice(World, HallPrice(World, Good));
		const FSimJobCatalogDef* Job = MarketOn(World) ? EcoShopJob(World, Shop) : nullptr;
		for (int32 i = 0; Job && i < Job->Recipes.Num(); ++i)
		{
			if (World.Catalog->Recipe(Job->Recipes[i]).Outputs.ContainsByPredicate([Good](const FSimQuantity& Out) { return Out.Good == Good; }))
			{
				return FMath::Min<int64>(Price, World.Eco.BasePrice[Good.Value] * World.MarketLevel / EcoOne);
			}
		}
		return Price;
	}

	bool EcoWorthIt(const FSimWorld& World, int64 Gain, const FSimRecipeDef& Recipe)
	{
		return Gain * 60 * EcoOne >= (int64)World.Economy.MinGainPerHour * Recipe.DurationMinutes * PriceLevel(World);
	}

	// Phase 10B : l'etabli vide, tout gain est bon a prendre. Le coffre presque plein, il faut que cela paie vraiment.
	bool EcoWorthDoing(const FSimWorld& World, int64 Gain, const FSimRecipeDef& Recipe, int32 Fill)
	{
		return Gain > 0 && Gain * 60 * EcoOne >= (int64)World.Economy.MinGainPerHour * Recipe.DurationMinutes * World.MarketLevel * Fill / EcoOne;
	}

	// Le marche n'a lieu qu'une fois par semaine : il faut y prendre de quoi travailler jusqu'au suivant.
	int32 EcoBatches(const FSimWorld& World) { return World.Economy.ShopBatches * (MarketOn(World) ? 2 : 1); }

	// Ce qu'un atelier garde d'une marchandise : de quoi travailler quelques jours, et un outil de chaque sorte.
	int32 EcoShopKeep(const FSimWorld& World, const FSimLocation& Shop, const FSimJobCatalogDef& Job, FGoodIndex Good)
	{
		int32 Keep = 0;
		const uint64 Mask = World.Catalog->Good(Good).ToolMask;
		for (const FRecipeIndex RI : Job.Recipes)
		{
			const FSimRecipeDef& R = World.Catalog->Recipe(RI);
			for (const FSimQuantity& In : R.Inputs)
			{
				if (In.Good == Good) { Keep = FMath::Max(Keep, In.Quantity * EcoBatches(World)); }
			}
			for (const FSimToolNeed& T : R.Tools)
			{
				if ((Mask & (uint64(1) << T.TagBit)) != 0) { Keep = FMath::Max(Keep, 1); }
			}
		}
		return Keep;
	}

	int32 EcoShopSurplus(const FSimWorld& World, const FSimLocation& Shop, const FSimJobCatalogDef& Job, FGoodIndex Good)
	{
		if (Shop.Id == World.RelaxLocation) { return 0; }       // la taverne sert sa biere sur place
		const FSimPlayerShop* Owned = FindPlayerShop(World, Shop.Id);   // phase 10E
		return FMath::Max(0, SimStock::Count(Shop, Good) - EcoShopKeep(World, Shop, Job, Good) - (Owned ? Owned->Reserve : 0) - (World.Orders.Num() > 0 ? OrdersFor(World, Shop.Id, Good) : 0));   // promis a un client
	}

	void EcoShopWants(const FSimWorld& World, const FSimLocation& Shop, const FSimJobCatalogDef& Job, FEcoWants& Out)
	{
		const FSimLocation& Hall = *EcoHall(World);
		const bool bIdle = !FindShopRecipe(World, Shop).IsValid();   // rien de faisable : la course presse
		for (const FRecipeIndex RI : Job.Recipes)
		{
			const FSimRecipeDef& R = World.Catalog->Recipe(RI);
			if (MarketOn(World))                                    // phase 10B : pas s'il en a deja d'avance
			{
				const int32 Fill = ShopFillPerMille(World, Shop, Job, R);
				if (Fill >= EcoOne || !EcoWorthDoing(World, RecipeGain(World, Shop, R), R, Fill)) { continue; }
			}
			else if (!EcoWorthIt(World, RecipeGain(World, Shop, R), R)) { continue; }   // pas rentable : pas d'achat
			for (const FSimToolNeed& T : R.Tools)
			{
				if (SimStock::FindTool(World, Shop, T.TagBit) != INDEX_NONE) { continue; }
				FGoodIndex Good;
				if (MarketOn(World))
				{
					for (int32 g = 0; g < World.Catalog->Goods.Num() && !Good.IsValid(); ++g)
					{
						if ((World.Catalog->Goods[g].ToolMask & (uint64(1) << T.TagBit)) != 0 && EcoFound(World, Shop, FGoodIndex::Make(g)) > 0) { Good = FGoodIndex::Make(g); }
					}
				}
				else if (const int32 Line = SimStock::FindTool(World, Hall, T.TagBit); Line != INDEX_NONE) { Good = Hall.Stock[Line].GoodIndex; }
				if (!Good.IsValid()) { continue; }
				if (Out.ContainsByPredicate([Good](const FEcoWant& W) { return W.Good == Good; })) { continue; }
				FEcoWant& W = Out.AddDefaulted_GetRef();
				W.Good = Good;
				W.Quantity = 1;
				W.Urgency = 800;
				W.Why = TEXT("acheter un outil");
			}
			for (const FSimQuantity& In : R.Inputs)
			{
				const int32 Have = SimStock::Count(Shop, In.Good);
				if (Have >= In.Quantity * (MarketOn(World) ? 6 : 2) || (!MarketOn(World) && EcoFound(World, Shop, In.Good) <= 0)) { continue; }
				if (Out.ContainsByPredicate([&In](const FEcoWant& W) { return W.Good == In.Good; })) { continue; }
				FEcoWant& W = Out.AddDefaulted_GetRef();
				W.Good = In.Good;
				W.Quantity = In.Quantity * EcoBatches(World) - Have;
				W.Urgency = bIdle ? 750 : 450;
				W.Why = TEXT("approvisionner l'atelier");
			}
		}
	}

	// Achete au plus Quantity, dans la limite du poids, de la bourse et du credit. Renvoie le poids emporte.
	int32 EcoBuy(FSimWorld& World, FSimLocation& Hall, FSimLocation& To, FGoodIndex Good, int32 Quantity, int64 Credit, int32 RoomG)
	{
		const int32 WeightG = World.Catalog->Good(Good).WeightG;
		int32 Q = FMath::Min(Quantity, SimStock::Count(Hall, Good));
		if (WeightG > 0) { Q = FMath::Min(Q, RoomG / WeightG); }
		if (Q <= 0) { return 0; }
		// Prix au milieu de l'achat. Phase 10A : une bonne faux vaut plus cher qu'une mauvaise.
		const int64 Unit = FMath::Max<int64>(1, EcoSellPrice(World, HallPrice(World, Good, -Q / 2)) * QualityPricePerMille(World, Hall, Good, Q) / EcoOne);
		Q = (int32)FMath::Min<int64>(Q, (To.Money + Credit) / Unit);
		if (Q <= 0) { return 0; }
		// Phase 10B : le credit est un vrai pret. L'argent entre dans la bourse avant d'en sortir : elle ne passe jamais sous zero.
		if (DebtsOn(World) && To.Money < Q * Unit)
		{
			DomainLend(World, To.Id, Q * Unit - To.Money);
			Q = (int32)FMath::Min<int64>(Q, FMath::Max<int64>(0, To.Money) / Unit);
			if (Q <= 0) { return 0; }
		}
		Q = SimStock::Move(World, Hall, To, Good, Q);
		PayMoney(To, Hall, Q * Unit);
		return Q * WeightG;
	}

	int32 EcoSell(FSimWorld& World, FSimLocation& From, FSimLocation& Hall, FGoodIndex Good, int32 Quantity, int32 RoomG)
	{
		const int32 WeightG = World.Catalog->Good(Good).WeightG;
		int32 Q = FMath::Min(Quantity, SimStock::Count(From, Good));
		if (WeightG > 0) { Q = FMath::Min(Q, RoomG / WeightG); }
		if (Q <= 0) { return 0; }
		const int64 Unit = EcoBuyPrice(World, HallPrice(World, Good, Q / 2)) * QualityPricePerMille(World, From, Good, Q) / EcoOne;
		if (Unit <= 0) { return 0; }                           // la halle n'en veut plus
		Q = (int32)FMath::Min<int64>(Q, FMath::Max<int64>(0, Hall.Money) / Unit);
		if (Q <= 0) { return 0; }
		Q = SimStock::Move(World, From, Hall, Good, Q);
		PayMoney(Hall, From, Q * Unit);
		return Q * WeightG;
	}

	void EcoTradeHome(FSimWorld& World, FSimLocation& Home, FSimLocation& Hall, int32 LoadG, int32& OutG)
	{
		// A l'aller, on vend.
		int32 Room = LoadG;
		const FHomeFood Food = CountHomeFood(World, Home);
		int32 Surplus = EcoHomeGrainSurplus(World, Home, Food);
		int32 FreeKg[(int32)ECrop::Count];
		FMemory::Memcpy(FreeKg, Food.FreeKg, sizeof(FreeKg));
		while (Surplus > 0 && Room > 0)
		{
			int32 Most = 1;                                     // le grain dont on a le plus : il reste de tout a la maison
			for (int32 c = 2; c < (int32)ECrop::Count; ++c) { if (FreeKg[c] > FreeKg[Most]) { Most = c; } }
			const int32 Kg = FMath::Min(Surplus, FreeKg[Most]);
			FreeKg[Most] = 0;                                   // chaque grain n'est propose qu'une fois
			if (Kg <= 0) { break; }
			const int32 SoldG = EcoSell(World, Home, Hall, World.Eco.Crop[Most], Kg, Room);
			Room -= SoldG;
			Surplus -= SoldG / 1000;
		}
		const int32 ExtraTeams = EcoTeams(World, Home) - World.Farm.KeepAnimals;
		if (ExtraTeams > 0) { EcoSell(World, Home, Hall, World.Eco.Team, ExtraTeams, Room); }
		if (AnimalsOn(World))
		{
			const int32 ExtraCows = SimStock::Count(Home, World.Eco.BeastGood[EBeast::Cow]) - 1;
			if (ExtraCows > 0) { EcoSell(World, Home, Hall, World.Eco.BeastGood[EBeast::Cow], ExtraCows, Room); }
			for (const FGoodIndex Good : { World.Eco.Wool, World.Eco.Hide }) { Room -= EcoSell(World, Home, Hall, Good, SimStock::Count(Home, Good), Room); }
			for (const FGoodIndex Good : { World.Eco.Cheese, World.Eco.Eggs, World.Eco.Meat, World.Eco.SaltMeat })
			{
				Room -= EcoSell(World, Home, Hall, Good, SimStock::Count(Home, Good) - 7 * Food.Mouths, Room);   // une semaine pour la maison
			}
		}
		OutG += LoadG - Room;

		// Au retour, on rapporte.
		Room = LoadG;
		FEcoWants Wants;
		EcoHomeWants(World, Home, CountHomeFood(World, Home), Wants);
		Wants.StableSort([](const FEcoWant& A, const FEcoWant& B) { return A.Urgency > B.Urgency; });
		// L'aumone : du grain contre rien. D'une seule sorte si possible : trois fonds de sac ne font pas une fournee.
		for (int32 c = 1, Kg = AlmsKg(World, Home, CountHomeFood(World, Home)); c < (int32)ECrop::Count && Kg >= World.Economy.CookBatchKg; ++c)
		{
			const int32 Given = SimStock::Move(World, Hall, Home, World.Eco.Crop[c], FMath::Min(Kg, Room / 1000));
			Kg -= Given;
			Room -= Given * 1000;
			World.LastErrandAlmsKg += Given;                    // phase 7 : le porteur le saura en rentrant (honte)
		}
		for (const FEcoWant& W : Wants)
		{
			const int64 Credit = W.bCredit ? CreditLeft(World, Home, Food.Mouths) : 0;
			if (W.Good.IsValid())
			{
				Room -= EcoBuy(World, Hall, Home, W.Good, W.Quantity, Credit, Room);
				continue;
			}
			int32 Kg = W.Quantity;                              // de quoi manger : le moins cher d'abord
			TArray<int32, TInlineAllocator<4>> Order;
			for (int32 c = 1; c < (int32)ECrop::Count; ++c) { Order.Add(c); }
			TArray<int64, TInlineAllocator<8>> Price;
			for (int32 c = 0; c < (int32)ECrop::Count; ++c) { Price.Add(c == 0 ? 0 : HallPrice(World, World.Eco.Crop[c])); }
			Order.StableSort([&Price](int32 A, int32 B) { return Price[A] < Price[B]; });
			for (const int32 c : Order)
			{
				const int32 G = EcoBuy(World, Hall, Home, World.Eco.Crop[c], Kg, CreditLeft(World, Home, Food.Mouths), Room);
				Kg -= G / 1000;
				Room -= G;
				if (Kg <= 0 || Room <= 0) { break; }
			}
		}
		OutG += LoadG - Room;
	}

	void EcoTradeShop(FSimWorld& World, FSimLocation& Shop, FSimLocation& Hall, int32 LoadG, int32& OutG)
	{
		const FSimJobCatalogDef* Job = EcoShopJob(World, Shop);
		if (!Job) { return; }
		int32 Room = LoadG;
		for (int32 g = 0; g < World.Catalog->Goods.Num() && Room > 0; ++g)
		{
			const FGoodIndex Good = FGoodIndex::Make(g);
			const int32 Surplus = EcoShopSurplus(World, Shop, *Job, Good);
			if (Surplus > 0) { Room -= EcoSell(World, Shop, Hall, Good, Surplus, Room); }
		}
		OutG += LoadG - Room;

		Room = LoadG;
		FEcoWants Wants;
		EcoShopWants(World, Shop, *Job, Wants);
		Wants.StableSort([](const FEcoWant& A, const FEcoWant& B) { return A.Urgency > B.Urgency; });
		for (const FEcoWant& W : Wants) { Room -= EcoBuy(World, Hall, Shop, W.Good, W.Quantity, CreditLeft(World, Shop, 0), Room); }
		OutG += LoadG - Room;
	}

	void EcoConsider(FSimErrand& Best, FLocationId Via, FLocationId Destination, int32 Urgency, const TCHAR* Why)
	{
		if (Urgency <= Best.Urgency) { return; }               // a egalite, la premiere regardee gagne : ordre fixe
		Best.Via = Via;
		Best.Destination = Destination;
		Best.Urgency = FMath::Min(Urgency, EcoOne);
		Best.Why = Why;
	}

	// Phase 10B : rapporter l'etal, ou aller chez un vendeur. Ce qui peut attendre le marche attend le marche.
	void EcoMarketErrand(const FSimWorld& World, const FNpcRecord& Record, const FSimLocation& To, const FHomeFood& Food, FSimErrand& Best)
	{
		if (World.Stalls.Num() > 0 && StallToFetch(World, To.Id)) { EcoConsider(Best, World.Eco.Hall, To.Id, EcoOne, TEXT("rentrer du marche")); return; }
		const int64 Day = World.Now / SimTime::Day;
		const int32 Minute = (int32)((World.Now % SimTime::Day) / (SimTime::Day / 1440));
		if (Minute < 5 * 60 || Minute > 20 * 60) { return; }      // on ne frappe pas chez un marchand la nuit
		const bool bMorning = Minute < World.Market.LeaveToMinute && Record.GetAgeYears(World.Now) >= World.Market.MinAge && IsMarketDay(World, Day);
		FEcoWants Wants;
		if (To.Kind == ELocationKind::House) { EcoHomeWants(World, To, Food, Wants); }
		else { ShopWants(World, To, Wants); }
		if (const FLocationId Ready = World.Orders.Num() > 0 && To.Kind == ELocationKind::House ? OrderToFetch(World, To.Id) : FLocationId(); Ready.IsValid()) { EcoConsider(Best, Ready, To.Id, 700, TEXT("chercher sa commande")); }
		int64 Credit = -1;
		for (const FEcoWant& W : Wants)
		{
			if (W.Good.IsValid() && World.Orders.Num() > 0 && To.Kind == ELocationKind::House && HasOrder(World, To.Id, W.Good)) { continue; }   // commande : il attend
			// Le bois ne s'achete pas au panier : on va le chercher au chantier, un autre jour.
			if (W.Urgency < (bMorning ? 800 : W.Good.IsValid() && W.Good == World.Eco.Wood ? 0 : World.Market.DoorUrgency)) { continue; }
			const int32 Urgency = IsMarketDay(World, Day + 1) ? W.Urgency * 6 / 10 : W.Urgency;
			if (Urgency <= Best.Urgency) { continue; }
			FMarketFind F;
			if (W.Good.IsValid()) { F = MarketFind(World, To.Id, W.Good, false); }
			else
			{
				for (int32 c = 1; c < (int32)ECrop::Count; ++c)
				{
					const FMarketFind G = MarketFind(World, To.Id, World.Eco.Crop[c], false);
					if (G.Offer > 0 && (F.Offer <= 0 || G.Ask < F.Ask)) { F = G; }
				}
			}
			if (F.Offer <= 0 || F.Ask > BuyerLimit(World, W.Good.IsValid() ? W.Good : World.Eco.Crop[(int32)ECrop::Wheat], W.Urgency)) { continue; }   // trop cher : il reste chez lui
			if (To.Money < F.Ask)
			{
				if (W.bCredit && Credit < 0) { Credit = CreditLeft(World, To, Food.Mouths); }
				if (!W.bCredit || To.Money + Credit < F.Ask) { continue; }
			}
			EcoConsider(Best, F.Place, To.Id, Urgency, W.Why);
		}
	}
}

void HomeWants(const FSimWorld& World, const FSimLocation& Home, const FHomeFood& Food, FSimWants& Out) { EcoHomeWants(World, Home, Food, Out); }
int32 HomeGrainSurplus(const FSimWorld& World, const FSimLocation& Home, const FHomeFood& Food, bool bEvenWithheld) { return EcoHomeGrainSurplus(World, Home, Food, bEvenWithheld); }
void ShopWants(const FSimWorld& World, const FSimLocation& Shop, FSimWants& Out) { if (const FSimJobCatalogDef* Job = EcoShopJob(World, Shop)) { EcoShopWants(World, Shop, *Job, Out); } }
bool HomeHasCart(const FSimWorld& World, const FSimLocation& Home) { return EcoHasCart(World, Home); }

void PlaceOffers(const FSimWorld& World, const FSimLocation& L, TArray<FSimQuantity>& Out)
{
	auto Offer = [&Out](FGoodIndex Good, int32 Quantity) { if (Good.IsValid() && Quantity > 0) { FSimQuantity& Q = Out.AddDefaulted_GetRef(); Q.Good = Good; Q.Quantity = Quantity; } };
	if (L.Kind == ELocationKind::House)
	{
		if (L.Mouths == 0 || L.Stock.Num() == 0) { return; }
		const FHomeFood Food = CountHomeFood(World, L);
		int32 Surplus = EcoHomeGrainSurplus(World, L, Food);
		int32 FreeKg[(int32)ECrop::Count];
		FMemory::Memcpy(FreeKg, Food.FreeKg, sizeof(FreeKg));
		while (Surplus > 0)
		{
			int32 Most = 1;
			for (int32 c = 2; c < (int32)ECrop::Count; ++c) { if (FreeKg[c] > FreeKg[Most]) { Most = c; } }
			const int32 Kg = FMath::Min(Surplus, FreeKg[Most]);
			if (Kg <= 0) { break; }
			Offer(World.Eco.Crop[Most], Kg);
			FreeKg[Most] = 0;
			Surplus -= Kg;
		}
		Offer(World.Eco.Team, EcoTeams(World, L) - World.Farm.KeepAnimals);
		if (!AnimalsOn(World)) { return; }
		Offer(World.Eco.BeastGood[EBeast::Cow], SimStock::Count(L, World.Eco.BeastGood[EBeast::Cow]) - 1);
		for (const FGoodIndex Good : { World.Eco.Wool, World.Eco.Hide }) { Offer(Good, SimStock::Count(L, Good)); }
		for (const FGoodIndex Good : { World.Eco.Cheese, World.Eco.Eggs, World.Eco.Meat, World.Eco.SaltMeat }) { Offer(Good, SimStock::Count(L, Good) - 7 * Food.Mouths); }
		return;
	}
	if (L.Kind == ELocationKind::Cart)                          // phase 10D : ce qu'un marchand rapporte. En route, rien
	{
		const FSimJourney* J = JourneyOfCart(World, L.Id);
		if (!J || J->State != EJourneyState::Selling) { return; }
		for (int32 g = 0; g < World.Catalog->Goods.Num(); ++g) { Offer(FGoodIndex::Make(g), SimStock::Count(L, FGoodIndex::Make(g))); }
		return;
	}
	const bool bHall = L.Id == World.Eco.Hall;
	const FSimJobCatalogDef* Job = bHall ? nullptr : EcoShopJob(World, L);
	if (!bHall && !Job) { return; }
	TArray<FGoodIndex, TInlineAllocator<16>> Seen;
	for (const FSimStockLine& Line : L.Stock)
	{
		if (Seen.Contains(Line.GoodIndex)) { continue; }
		Seen.Add(Line.GoodIndex);
		Offer(Line.GoodIndex, bHall ? SimStock::Count(L, Line.GoodIndex) : EcoShopSurplus(World, L, *Job, Line.GoodIndex));
	}
}

ECrop FSimEconomyIndex::CropOf(FGoodIndex Good) const
{
	for (int32 c = 1; c < (int32)ECrop::Count; ++c)
	{
		if (Good.IsValid() && Crop[c] == Good) { return (ECrop)c; }
	}
	return ECrop::None;
}

// =====================================================================
//  Les prix
// =====================================================================
int64 PriceLevel(const FSimWorld& World)
{
	if (MarketOn(World)) { return World.MarketLevel; }         // phase 10B : l'argent du village par bouche, pas la caisse de la halle
	const FSimLocation* Hall = EcoHall(World);
	const int64 Normal = FMath::Max<int64>(1, (int64)World.Economy.StartHallPerMouth * World.MouthsTotal);
	return Hall ? FMath::Clamp<int64>(Hall->Money * EcoOne / Normal, 50, 1500) : EcoOne;
}

int32 GrainPlenty(const FSimWorld& World)
{
	return (int32)FMath::Clamp<int64>(EcoHallEdibleKg(World) * EcoOne / FMath::Max<int64>(1, World.GrainToFindKg), 0, 4 * EcoOne);
}

void CountGrainToFind(FSimWorld& World)
{
	// Combien de jours la ville doit-elle encore tenir ? La moisson rentre peu a peu : au premier sac de grain nouveau, on ne compte pas
	// deja l'annee entiere, sinon le prix s'affolerait chaque mois d'aout.
	const int32 ToHarvest = DaysToNewGrain(World.Farm, World.Now);
	const int32 Days = FMath::Min(ToHarvest, (SimCalendar::DaysPerYear - ToHarvest) * 8) + World.Economy.SafetyDays;
	int64 Kg = 0;
	for (const FSimLocation& L : World.Locations)
	{
		if (L.Kind != ELocationKind::House || L.Mouths == 0) { continue; }
		const FSimParcel* Parcel = FindParcel(World, L.Id);
		const int64 Need = (int64)EcoDailyGrams(World, L.Mouths) * Days / 1000;
		const int64 Have = (int64)CountHomeFood(World, L).DaysLeft * EcoDailyGrams(World, L.Mouths) / 1000 + (Parcel ? FieldGrainKg(World, *Parcel) : 0);
		Kg += FMath::Max<int64>(0, Need - Have);
	}
	World.GrainToFindKg = Kg;
}

int32 AlmsKg(const FSimWorld& World, const FSimLocation& Home, const FHomeFood& Food)
{
	const FEconomyRules& E = World.Economy;
	if (Food.Mouths == 0 || Food.DaysLeft >= E.FoodLowDays || E.AlmsFromPerMille == MAX_int32) { return 0; }
	// Phase 10C : le seigneur decide. Avant, la halle donnait toute seule des qu'elle avait de quoi.
	if (LordOn(World) ? World.Domain.Choice != (uint8)EAlmsChoice::Give : GrainPlenty(World) < E.AlmsFromPerMille) { return 0; }
	const int64 Price = EcoSellPrice(World, HallPrice(World, World.Eco.Crop[(int32)ECrop::Wheat]));
	if (Home.Money >= E.CookBatchKg * Price) { return 0; }                    // il peut encore payer
	if (!LordOn(World) && Home.Money + CreditLeft(World, Home, Food.Mouths) >= E.CookBatchKg * Price) { return 0; }   // ou s'endetter. Un seigneur qui donne n'exige pas d'abord qu'on se ruine
	return FMath::Max<int32>(E.CookBatchKg, (int32)((int64)EcoDailyGrams(World, Food.Mouths) * E.FoodLowDays / 1000));
}

bool IsRationing(const FSimWorld& World, const FHomeFood& Food)
{
	// Phase 10B : il ne compte plus le grain du village. Il voit que le pain est cher, et que son coffre est bas.
	if (MarketOn(World))
	{
		const FGoodIndex Wheat = World.Eco.Crop[(int32)ECrop::Wheat];
		return Food.DaysLeft < DaysToNewGrain(World.Farm, World.Now) && Food.Worry > World.CrisisRules.FastFrom ? true : Food.DaysLeft < DaysToNewGrain(World.Farm, World.Now) && GoingPrice(World, Wheat) * EcoOne > World.Eco.BasePrice[Wheat.Value] * World.MarketLevel * 17 / 10;
	}
	return GrainPlenty(World) < EcoOne && Food.DaysLeft < DaysToNewGrain(World.Farm, World.Now);
}

int64 HomeCredit(const FSimWorld& World, int32 Mouths)
{
	// Tant que la halle a de quoi mener tout le monde a la moisson, elle prete. En disette, elle se referme : la faim tue alors parce que
	// le grain manque, pas parce qu'un compte est a decouvert. La limite est a la valeur NORMALE du grain : au prix du jour, celui qui
	// s'est endette une annee chere serait coupe l'annee ou le pain ne vaut plus rien.
	const FSimGoodDef& Wheat = World.Catalog->Good(World.Eco.Crop[(int32)ECrop::Wheat]);
	const int64 Normal = (int64)Wheat.ReferenceValue * World.Economy.DeniersPerValue * World.Economy.GrainValuePerMille / EcoOne;
	return (int64)World.Economy.CreditKgPerMouth * Mouths * Normal * FMath::Min(GrainPlenty(World), EcoOne) / EcoOne;
}

int64 HallPrice(const FSimWorld& World, FGoodIndex Good, int32 Extra)
{
	return MarketOn(World) ? GoingPrice(World, Good) : HallQuote(World, Good, Extra);
}

int64 HallQuote(const FSimWorld& World, FGoodIndex Good, int32 Extra)
{
	const FSimLocation* Hall = EcoHall(World);
	if (!Hall || !World.Catalog.IsValid() || !Good.IsValid()) { return 0; }
	const FEconomyRules& E = World.Economy;

	// Rarete : 2,5 fois la valeur quand il n'y a plus rien, 1 fois quand la reserve voulue est la, 0 au triple.
	int64 Value = (int64)World.Catalog->Good(Good).ReferenceValue * E.DeniersPerValue;
	int64 Stock = 0, Target = 0;
	int32 Floor = 0;
	if (World.Eco.CropOf(Good) != ECrop::None)
	{
		// Les grains se remplacent l'un l'autre : une seule reserve, celle qui menera toute la ville a la moisson suivante.
		// Ainsi le prix monte des janvier quand il manquera du pain en juin, et pas le jour ou la halle est vide.
		Stock = EcoHallEdibleKg(World);
		Target = World.GrainToFindKg;
		Floor = E.GrainFloorPerMille;
		Value = Value * E.GrainValuePerMille / EcoOne;
	}
	else
	{
		Stock = SimStock::Count(*Hall, Good);
		const int32 PerHundred = World.Eco.HallTarget.IsValidIndex(Good.Value) ? World.Eco.HallTarget[Good.Value] : 0;
		if (PerHundred <= 0) { return 0; }
		Value = Value * World.Eco.HallValue[Good.Value] / EcoOne;
		Target = (int64)PerHundred * World.MouthsTotal / 100;
	}
	Stock = FMath::Max<int64>(0, Stock + Extra);
	Target = FMath::Max<int64>(1, Target);
	const int64 Ratio = FMath::Min<int64>(Stock * EcoOne / Target, 4 * EcoOne);
	int64 Scarcity = Ratio < EcoOne ? 2500 - Ratio * 1500 / EcoOne : (3 * EcoOne - Ratio) / 2;
	Scarcity = FMath::Max<int64>(Scarcity, Floor);
	if (Scarcity <= 0) { return 0; }

	return FMath::Max<int64>(1, Value * Scarcity / EcoOne * PriceLevel(World) / EcoOne);
}

int64 RecipeGain(const FSimWorld& World, const FSimLocation& Location, const FSimRecipeDef& Recipe)
{
	int64 Gain = 0;
	for (const FSimQuantity& Out : Recipe.Outputs)
	{
		// Ce que l'atelier a deja sur les bras pese sur le prix : inutile d'empiler.
		Gain += Out.Quantity * EcoBuyPrice(World, HallPrice(World, Out.Good, SimStock::Count(Location, Out.Good) + Out.Quantity));
	}
	for (const FSimQuantity& In : Recipe.Inputs)
	{
		Gain -= In.Quantity * EcoInputPrice(World, Location, In.Good);
	}
	return Gain;
}

FRecipeIndex FindShopRecipe(const FSimWorld& World, const FSimLocation& Shop)
{
	const FSimJobCatalogDef* Job = EcoShopJob(World, Shop);
	FRecipeIndex Best;
	int64 BestPerDay = 0;
	const bool bMarket = MarketOn(World);
	// Phase 10E : la consigne d'un joueur passe avant tout, tant que la matiere est la et que le rayon n'est pas plein.
	const FSimPlayerShop* Owned = FindPlayerShop(World, Shop.Id);
	if (const FGoodIndex Make = Owned && !Owned->Make.IsNone() ? World.Catalog->FindGood(Owned->Make) : FGoodIndex(); Make.IsValid() && Job && (Owned->UpTo == 0 || SimStock::Count(Shop, Make) < Owned->UpTo))
	{
		for (const FRecipeIndex RI : Job->Recipes)
		{
			if (World.Catalog->Recipe(RI).Outputs.ContainsByPredicate([Make](const FSimQuantity& Q) { return Q.Good == Make; }) && CanRunRecipe(World, Shop.Id, RI)) { return RI; }
		}
	}
	int32 BestFill = EcoOne;                                   // phase 10B : quatre semaines d'avance, il s'arrete
	for (int32 i = 0; Job && i < Job->Recipes.Num(); ++i)
	{
		const FSimRecipeDef& R = World.Catalog->Recipe(Job->Recipes[i]);
		const int64 Gain = RecipeGain(World, Shop, R);
		if (bMarket)
		{
			// Le stock le plus vide d'abord. Le gain ne departage plus que deux stocks egalement vides.
			const int32 Fill = ShopFillPerMille(World, Shop, *Job, R) / 100 * 100;
			const int64 Each = Gain * 1440 / FMath::Max(1, R.DurationMinutes);
			if (Fill > BestFill || Fill >= EcoOne || (Fill == BestFill && Each <= BestPerDay) || !EcoWorthDoing(World, Gain, R, Fill) || !CanRunRecipe(World, Shop.Id, Job->Recipes[i])) { continue; }
			BestFill = Fill;
			BestPerDay = Each;
			Best = Job->Recipes[i];
			continue;
		}
		const int64 PerDay = Gain * 1440 / FMath::Max(1, R.DurationMinutes);
		if (!EcoWorthIt(World, Gain, R) || PerDay <= BestPerDay) { continue; }
		if (!CanRunRecipe(World, Shop.Id, Job->Recipes[i])) { continue; }
		BestPerDay = PerDay;
		Best = Job->Recipes[i];
	}
	// Phase 10B : plus de hache, donc plus de bois ; plus de bois, donc plus de manche pour une hache. Le bucheron ramasse
	// alors le bois mort, a la main : peu, mais assez pour que la forge reparte.
	if (bMarket && !Best.IsValid() && Job && World.Eco.DeadWood.IsValid())
	{
		for (const FRecipeIndex RI : Job->Recipes)
		{
			const FSimRecipeDef& R = World.Catalog->Recipe(RI);
			if (!R.Outputs.ContainsByPredicate([&World](const FSimQuantity& Out) { return Out.Good == World.Eco.Wood; })) { continue; }
			bool bTool = true;
			for (const FSimToolNeed& T : R.Tools) { bTool &= SimStock::FindTool(World, Shop, T.TagBit) != INDEX_NONE; }
			if (!bTool && ShopFillPerMille(World, Shop, *Job, R) < EcoOne) { return World.Eco.DeadWood; }
		}
	}
	return Best;
}

// =====================================================================
//  Le grenier
// =====================================================================
FHomeFood CountHomeFood(const FSimWorld& World, const FSimLocation& Home)
{
	FHomeFood F;
	F.Mouths = FMath::Max<int32>(1, Home.Mouths);
	F.Worry = WorryOf(World, Home.Id);
	int32 Grain[(int32)ECrop::Count] = {};
	const TArray<int8>& Role = World.Eco.FoodRole;
	for (const FSimStockLine& Line : Home.Stock)                // un seul parcours : cette fonction est la plus appelee de l'economie
	{
		const int8 K = Line.GoodIndex.IsValid() && Role.IsValidIndex(Line.GoodIndex.Value) ? Role[Line.GoodIndex.Value] : 0;
		if (K == 10) { F.Portions += Line.Quantity; }
		else if (K > 0) { Grain[K] += Line.Quantity; }
	}

	const FSimParcel* Parcel = FindParcel(World, Home.Id);
	int32 CookableKg = 0;
	for (int32 c = 1; c < (int32)ECrop::Count; ++c)
	{
		const int32 Stock = Grain[c];
		int32 Reserve = Parcel ? SeedReserveKg(World, *Parcel, (ECrop)c) : 0;
		if ((ECrop)c == ECrop::Oats) { Reserve += FeedReserveKg(World, Home); }
		F.ReservedKg += FMath::Min(Stock, Reserve);
		F.FreeKg[c] = FMath::Max(0, Stock - Reserve);
		F.TotalFreeKg += F.FreeKg[c];
		CookableKg += F.FreeKg[c] - F.FreeKg[c] % FMath::Max(1, World.Economy.CookBatchKg);
	}
	// Les fonds de sac ne comptent pas comme des vivres. Sinon on meurt de faim avec 4 kg de ble, 4 de seigle et 4 d'avoine,
	// persuade d'en avoir pour deux semaines (vu au banc d'essai).
	const int64 Grams = (int64)CookableKg * 1000 + (int64)F.Portions * 1000 / FMath::Max(1, World.Economy.PortionsPerKg);
	F.DaysLeft = (int32)FMath::Min<int64>(Grams / EcoDailyGrams(World, F.Mouths), MAX_uint16);
	return F;
}

FRecipeIndex FindHomeRecipe(const FSimWorld& World, const FSimLocation& Home, const FHomeFood& Food, bool bEatSeeds)
{
	FRecipeIndex Best;
	int32 BestKg = 0;
	for (const FRecipeIndex RI : World.Eco.HomeRecipes)
	{
		if (!CanRunRecipe(World, Home.Id, RI)) { continue; }
		for (const FSimQuantity& In : World.Catalog->Recipe(RI).Inputs)
		{
			const ECrop Crop = World.Eco.CropOf(In.Good);
			if (Crop == ECrop::None) { continue; }
			const int32 Kg = bEatSeeds ? SimStock::Count(Home, In.Good) : Food.FreeKg[(int32)Crop];
			if (Kg >= In.Quantity && Kg > BestKg) { BestKg = Kg; Best = RI; }   // le grain dont on a le plus
		}
	}
	return Best;
}

FRecipeIndex FindCooking(const FSimWorld& World, const FNpcRecord& Record, const FHomeFood& Food)
{
	if (FindBurntHouse(World, Record.State.Home)) { return FRecipeIndex(); }   // phase 9 : plus de four
	const FEconomyRules& E = World.Economy;
	const FSimLocation* Home = FindLocation(World, Record.State.Home);
	if (!World.Eco.IsReady() || !Home || Home->Occupants > 0) { return FRecipeIndex(); }   // quelqu'un est deja au four
	// Phase 10A : une nuit sans feu, et toujours pas de buches. On va aux fagots, plus pres que la halle.
	if (World.Eco.Faggots.IsValid() && CraftOn(World) && Record.GetAgeYears(World.Now) >= E.CookMinAge && SimStock::Count(*Home, World.Eco.Wood) < World.Craft.HeatWood + E.WoodPerCooking)
	{
		const FSimHomeNeeds* Needs = FindHomeNeeds(World, Home->Id);
		if (Needs && Needs->Cold > 0) { return World.Eco.Faggots; }
	}
	if (Food.Portions * 10 >= Food.Mouths * E.CookBelowTenths || Record.GetAgeYears(World.Now) < E.CookMinAge) { return FRecipeIndex(); }
	const FRecipeIndex Recipe = FindHomeRecipe(World, *Home, Food, false);
	// Pas une buche, et rien pour en acheter : quatre heures a ramasser du bois mort. Le pauvre cuit aussi son pain.
	const bool bNoWood = !Recipe.IsValid() && SimStock::Count(*Home, World.Eco.Wood) < E.WoodPerCooking;
	if (bNoWood && World.Eco.DeadWood.IsValid())
	{
		const FSimLocation* Hall = EcoHall(World);
		const bool bCanBuyWood = Hall && EcoFound(World, *Home, World.Eco.Wood) >= E.WoodPerCooking
			&& Home->Money >= E.WoodPerCooking * EcoSellPrice(World, HallPrice(World, World.Eco.Wood));
		if (!bCanBuyWood) { return World.Eco.DeadWood; }
	}
	if (Recipe.IsValid() || Food.Portions > 0 || Record.Needs[(int32)ENeed::Hunger].ValueAt(World.Now) < E.SeedHunger) { return Recipe; }
	// Plus rien de pret, plus de grain a soi. Peut-on encore acheter ? Sinon, on mange l'annee prochaine.
	const int64 Price = EcoSellPrice(World, HallPrice(World, World.Eco.Crop[(int32)ECrop::Wheat]));
	const bool bCanBuy = EcoFoundGrain(World, *Home) && (Home->Money + CreditLeft(World, *Home, Food.Mouths) >= E.CookBatchKg * Price || AlmsKg(World, *Home, Food) > 0);
	return bCanBuy ? FRecipeIndex() : FindHomeRecipe(World, *Home, Food, true);
}

// =====================================================================
//  Les transports
// =====================================================================
FSimErrand FindErrand(const FSimWorld& World, const FNpcRecord& Record, const FHomeFood& Food)
{
	FSimErrand Best;
	const FSimLocation* Home = FindLocation(World, Record.State.Home);
	const FSimLocation* Hall = EcoHall(World);
	if (!World.Eco.IsReady() || !Home || !Hall || Record.GetAgeYears(World.Now) < World.Economy.CarryMinAge) { return Best; }
	const FEconomyRules& E = World.Economy;

	if (Home->Errands < 2)                                     // deux porteurs par maison au plus : le troisieme n'aurait rien a porter
	{
		const FSimParcel* Parcel = FindParcel(World, Home->Id);
		const int32 LoadG = EcoHasCart(World, *Home) ? E.CartLoadG : E.PersonLoadG;

		// Rentrer le grain battu : une charge pleine, ou ce qu'il y a si la maison a faim ou si le battage est fini.
		if (const FSimLocation* Place = Parcel ? FindLocation(World, Parcel->Place) : nullptr)
		{
			int32 Kg = 0;
			for (int32 c = 1; c < (int32)ECrop::Count; ++c) { Kg += SimStock::Count(*Place, World.Eco.Crop[c]); }
			if (Kg * 1000 >= LoadG) { EcoConsider(Best, Place->Id, Home->Id, 600, TEXT("rentrer le grain")); }
			else if (Kg > 0 && Food.DaysLeft < E.FoodLowDays) { EcoConsider(Best, Place->Id, Home->Id, 800, TEXT("rentrer le grain")); }
			else if (Kg > 0 && Place->Occupants == 0) { EcoConsider(Best, Place->Id, Home->Id, 300, TEXT("rentrer le grain")); }
		}
		if (Home->Errands < 1)
		{
			if (MarketOn(World))
			{
				EcoMarketErrand(World, Record, *Home, Food, Best);
				if (AlmsKg(World, *Home, Food) > 0) { EcoConsider(Best, Hall->Id, Home->Id, AlmsUrgency(World, Record, 900), TEXT("demander l'aumone")); }
			}
			else
			{
			FEcoWants Wants;
			EcoHomeWants(World, *Home, Food, Wants);
			int64 Credit = -1;                                  // calcule une seule fois, et seulement si la bourse ne suffit pas
			for (const FEcoWant& W : Wants)
			{
				const FGoodIndex Good = W.Good.IsValid() ? W.Good : World.Eco.Crop[(int32)ECrop::Wheat];
				const int64 One = EcoSellPrice(World, HallPrice(World, Good));
				if (Home->Money < One)                          // rien dans la bourse
				{
					if (W.bCredit && Credit < 0) { Credit = CreditLeft(World, *Home, Food.Mouths); }
					if (!W.bCredit || Home->Money + Credit < One) { continue; }
				}
				EcoConsider(Best, Hall->Id, Home->Id, W.Urgency, W.Why);
			}
			// L'honneur freine la demande (phase 7) : avec 100 d'honneur, il reste 70 % de l'attrait. Sans la phase 7 : 900.
			if (AlmsKg(World, *Home, Food) > 0) { EcoConsider(Best, Hall->Id, Home->Id, AlmsUrgency(World, Record, 900), TEXT("demander l'aumone")); }
			const int32 SurplusG = EcoHomeGrainSurplus(World, *Home, Food) * 1000;
			if (SurplusG >= LoadG / 2 && Hall->Money > 0) { EcoConsider(Best, Hall->Id, Home->Id, Home->Money < 0 || (DebtsOn(World) && DebtOfHome(World, Home->Id, false) > 0) ? 600 : 350, TEXT("vendre du grain")); }
			if (EcoTeams(World, *Home) > World.Farm.KeepAnimals && HallPrice(World, World.Eco.Team) > 0)
			{
				EcoConsider(Best, Hall->Id, Home->Id, 250, TEXT("vendre une bete"));
			}
			if (AnimalsOn(World) && SimStock::Count(*Home, World.Eco.Wool) + SimStock::Count(*Home, World.Eco.Hide) >= 3)
			{
				EcoConsider(Best, Hall->Id, Home->Id, 260, TEXT("vendre de la laine et des peaux"));
			}
			}
		}
	}

	// L'atelier, pour ceux qui y travaillent.
	const FSimLocation* Shop = FindLocation(World, FindWorkplaceOf(World, Record));
	const FSimJobCatalogDef* Job = Shop ? EcoShopJob(World, *Shop) : nullptr;
	if (Job && Shop->Errands < 1 && MarketOn(World)) { EcoMarketErrand(World, Record, *Shop, FHomeFood(), Best); }
	else if (Job && Shop->Errands < 2 && !MarketOn(World))
	{
		FEcoWants Wants;
		EcoShopWants(World, *Shop, *Job, Wants);
		for (const FEcoWant& W : Wants)
		{
			const int64 One = EcoSellPrice(World, HallPrice(World, W.Good));
			if (Shop->Money >= One || Shop->Money + CreditLeft(World, *Shop, 0) >= One) { EcoConsider(Best, Hall->Id, Shop->Id, W.Urgency, W.Why); }
		}
		int64 SurplusG = 0;
		bool bTool = false;
		for (const FSimStockLine& Line : Shop->Stock)
		{
			const int32 Surplus = EcoShopSurplus(World, *Shop, *Job, Line.GoodIndex);
			if (Surplus <= 0 || HallPrice(World, Line.GoodIndex, 1) <= 0) { continue; }
			SurplusG += (int64)FMath::Min(Surplus, Line.Quantity) * World.Catalog->Good(Line.GoodIndex).WeightG;
			bTool |= World.Catalog->Good(Line.GoodIndex).MaxDurability > 0;
		}
		if (Hall->Money > 0 && (SurplusG >= E.PersonLoadG || bTool))
		{
			EcoConsider(Best, Hall->Id, Shop->Id, SurplusG >= 4 * (int64)E.PersonLoadG ? 800 : 500, TEXT("vendre a la halle"));
		}
	}
	return Best;
}

int32 ExecuteErrand(FSimWorld& World, FLocationId Via, FLocationId Destination)
{
	FSimLocation* From = SimStock::Find(World, Via);
	FSimLocation* To = SimStock::Find(World, Destination);
	if (!World.Eco.IsReady() || !From || !To || From == To) { return 0; }
	const int32 LoadG = To->Kind == ELocationKind::House && EcoHasCart(World, *To) ? World.Economy.CartLoadG : World.Economy.PersonLoadG;

	int32 Grams = 0;
	const bool bField = To->Kind == ELocationKind::House && FindParcel(World, To->Id) && FindParcel(World, To->Id)->Place == From->Id;
	if (MarketOn(World) && !bField)
	{
		// L'aumone d'abord : du grain contre rien.
		if (From->Id == World.Eco.Hall && To->Kind == ELocationKind::House && !StallToFetch(World, To->Id))
		{
			int32 Room = LoadG;
			for (int32 c = 1, Kg = AlmsKg(World, *To, CountHomeFood(World, *To)); c < (int32)ECrop::Count && Kg >= World.Economy.CookBatchKg; ++c)
			{
				const int32 Given = SimStock::Move(World, *From, *To, World.Eco.Crop[c], FMath::Min(Kg, Room / 1000));
				Kg -= Given;
				Room -= Given * 1000;
				World.LastErrandAlmsKg += Given;
				World.LordStats.AlmsKg += Given;
			}
			Grams = LoadG - Room;
		}
		return Grams + MarketErrand(World, Via, Destination, LoadG - Grams);
	}
	if (From->Id == World.Eco.Hall)
	{
		if (To->Kind == ELocationKind::House) { EcoTradeHome(World, *To, *From, LoadG, Grams); }
		else { EcoTradeShop(World, *To, *From, LoadG, Grams); }
		return Grams;
	}
	// Le champ du foyer : on ramene le grain battu.
	for (int32 c = 1; c < (int32)ECrop::Count && Grams < LoadG; ++c)
	{
		const FGoodIndex Good = World.Eco.Crop[c];
		const int32 Weight = Good.IsValid() ? FMath::Max(1, World.Catalog->Good(Good).WeightG) : 1;
		Grams += SimStock::Move(World, *From, *To, Good, (LoadG - Grams) / Weight) * Weight;
	}
	return Grams;
}

// =====================================================================
//  Mise en place
// =====================================================================
void RebuildEconomyIndex(FSimWorld& World)
{
	World.Eco = FSimEconomyIndex();
	const FSimCatalog* Cat = World.Catalog.Get();
	if (!Cat) { return; }
	FSimEconomyIndex& E = World.Eco;

	for (int32 c = 1; c < (int32)ECrop::Count; ++c) { E.Crop[c] = Cat->FindGood(World.Farm.Crops[c].Good); }
	E.Wood = Cat->FindGood(TEXT("Bois"));
	E.HallTarget.SetNumZeroed(Cat->Goods.Num());
	E.HallValue.Init(EcoOne, Cat->Goods.Num());
	auto AddTargets = [&](const TArray<FHallTarget>& Targets)
	{
		for (const FHallTarget& T : Targets)
		{
			const FGoodIndex Good = Cat->FindGood(T.Good);
			if (Good.IsValid()) { E.HallTarget[Good.Value] = T.PerHundredMouths; E.HallValue[Good.Value] = T.ValuePerMille; }
		}
	};
	AddTargets(World.Economy.HallTargets);
	if (CraftOn(World))
	{
		AddTargets(World.Craft.HallTargets);
		static const TCHAR* Lack[5] = { TEXT("Vetement"), TEXT("Chaussures"), TEXT("Pot"), TEXT("Tonneau"), TEXT("Meuble") };
		for (int32 k = 0; k < 5; ++k) { E.LackGood[k] = Cat->FindGood(Lack[k]); }
		E.Bread = Cat->FindGood(TEXT("Pain"));
		E.Soup = Cat->FindGood(TEXT("Potage"));
		E.Meat = Cat->FindGood(TEXT("Viande"));
		E.SaltMeat = Cat->FindGood(TEXT("ViandeSalee"));
		E.Cheese = Cat->FindGood(TEXT("Fromage"));
		E.Eggs = Cat->FindGood(TEXT("Oeufs"));
		E.Salt = Cat->FindGood(TEXT("Sel"));
		E.Hay = Cat->FindGood(TEXT("Foin"));
		E.Straw = Cat->FindGood(TEXT("Paille"));
		E.Wool = Cat->FindGood(TEXT("Laine"));
		E.Hide = Cat->FindGood(TEXT("Peau"));
		E.BeastGood.Reset();
		for (const FSpeciesDef& D : World.Beasts.Species) { E.BeastGood.Add(D.Good.IsNone() ? FGoodIndex() : Cat->FindGood(D.Good)); }
	}

	E.TeamBit = Cat->ToolTags.IndexOfByKey(FName(TEXT("Outil.Attelage")));
	for (int32 s = 0; s < (int32)EFarmStep::Count; ++s)
	{
		E.FarmRecipe[s] = Cat->FindRecipe(World.Farm.Steps[s].Recipe);
		if (!E.FarmRecipe[s].IsValid()) { continue; }
		for (const FSimToolNeed& Tool : Cat->Recipe(E.FarmRecipe[s]).Tools)
		{
			for (int32 g = 0; g < Cat->Goods.Num(); ++g)
			{
				if ((Cat->Goods[g].ToolMask & (uint64(1) << Tool.TagBit)) == 0) { continue; }
				if (Tool.TagBit == E.TeamBit) { E.Team = FGoodIndex::Make(g); }
				else { E.FarmTools.AddUnique(FGoodIndex::Make(g)); }
			}
		}
	}

	const FCatalogJobIndex Household = Cat->FindJob(TEXT("Foyer"));
	if (Household.IsValid())
	{
		for (const FRecipeIndex RI : Cat->Job(Household).Recipes)
		{
			const FSimRecipeDef& R = Cat->Recipe(RI);
			const bool bGivesWood = R.Outputs.ContainsByPredicate([&E](const FSimQuantity& Out) { return Out.Good == E.Wood; });
			if (bGivesWood && Cat->Recipe(RI).Id == FName(TEXT("RamasserFagots"))) { E.Faggots = RI; continue; }
			if (bGivesWood) { E.DeadWood = RI; }
			else { E.HomeRecipes.Add(RI); }
		}
	}
	for (const FRecipeIndex RI : E.HomeRecipes)
	{
		for (const FSimQuantity& Out : Cat->Recipe(RI).Outputs) { E.Foods.AddUnique(Out.Good); }
	}
	for (const FGoodIndex Good : { E.Meat, E.SaltMeat, E.Cheese, E.Eggs }) { if (Good.IsValid()) { E.Foods.AddUnique(Good); } }   // phase 10A, apres le pain et le potage
	E.FoodRole.Init(0, Cat->Goods.Num());
	for (int32 c = 1; c < (int32)ECrop::Count; ++c) { if (E.Crop[c].IsValid()) { E.FoodRole[E.Crop[c].Value] = (int8)c; } }
	for (const FGoodIndex Food : E.Foods) { E.FoodRole[Food.Value] = 10; }
	for (int32 c = 1; c < (int32)ECrop::Count; ++c) { E.HomeSells.Add(E.Crop[c]); }
	for (const FGoodIndex Good : { E.Team, E.Wool, E.Hide, E.Cheese, E.Eggs, E.Meat, E.SaltMeat }) { if (Good.IsValid()) { E.HomeSells.Add(Good); } }
	if (E.BeastGood.IsValidIndex(EBeast::Cow) && E.BeastGood[EBeast::Cow].IsValid()) { E.HomeSells.Add(E.BeastGood[EBeast::Cow]); }
	RebuildBasePrices(World);
	RebuildHerds(World);
	for (const FSimLocation& L : World.Locations)
	{
		if (L.PlaceType == FName(TEXT("Market"))) { E.Hall = L.Id; break; }
	}
}

void CountMouths(FSimWorld& World)
{
	for (FSimLocation& L : World.Locations) { L.Mouths = 0; }
	for (const FNpcRecord& R : World.Population)
	{
		FSimLocation* Home = IsSimulatedNpc(R) ? SimStock::Find(World, R.State.Home) : nullptr;
		if (!Home) { continue; }
		Home->Mouths = (uint16)FMath::Min<int32>(Home->Mouths + 1, MAX_uint16);
	}
	SumMouths(World);
}

void SumMouths(FSimWorld& World)
{
	World.MouthsTotal = 0;
	for (const FSimLocation& L : World.Locations) { World.MouthsTotal += L.Mouths; }
	World.MouthsWithoutLand = World.MouthsTotal;
	for (const FSimParcel& P : World.Parcels)
	{
		if (const FSimLocation* Home = FindLocation(World, P.Home)) { World.MouthsWithoutLand -= Home->Mouths; }
	}
}

void EmptyDeadHomes(FSimWorld& World)
{
	// Sans heritiers (phase 8), ce qu'ils laissent va a la halle. Sinon l'argent dormirait pour toujours.
	FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
	if (!Hall) { return; }
	for (FSimLocation& L : World.Locations)
	{
		if (L.Kind != ELocationKind::House || L.Mouths > 0 || (L.Stock.Num() == 0 && L.Money == 0)) { continue; }
		// Phase 9 : le village croit que quelqu'un y vit encore. Ses heritiers attendent la decouverte.
		if (World.HiddenDeaths.ContainsByPredicate([&](const FSimHiddenDeath& H) { const FNpcRecord* D = World.FindNpc(H.Npc); return D && D->State.Home == L.Id; })) { continue; }
		while (L.Stock.Num() > 0)
		{
			const FSimStockLine Line = L.Stock[0];
			if (!Line.GoodIndex.IsValid() || SimStock::Move(World, L, *Hall, Line.GoodIndex, Line.Quantity) == 0) { break; }
		}
		Hall->Money += L.Money;                                // une dette aussi : c'est la halle qui avait fait credit
		L.Money = 0;
	}
}

void ExecuteTownDues(FSimWorld& World)
{
	FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
	if (!Hall) { return; }
	const FEconomyRules& E = World.Economy;
	const int64 Level = PriceLevel(World);
	// 1) Garde et marchand, une fois par semaine : ils ne fabriquent rien, la halle les paie.
	if ((World.Now / SimTime::Day) % 7 == 0)
	{
		const int64 Wage = 7 * (int64)E.TownWagePerDay * Level / EcoOne;
		for (const FNpcRecord& R : World.Population)
		{
			const FSimJobDef* Job = IsSimulatedNpc(R) ? FindJob(World, R.State.Job) : nullptr;
			FSimLocation* Home = SimStock::Find(World, PaidTo(World, R));
			if (!Job || !Job->bTownPaid || !Home) { continue; }
			PayMoney(*Hall, *Home, FMath::Min(Wage, FMath::Max<int64>(0, Hall->Money)));
		}
	}
	// 2) La taille, le premier du mois : une part du superflu. En dessous, on ne doit rien.
	if (SimCalendar::ToDate(World.Now).DayOfMonth == 1)
	{
		for (FSimLocation& L : World.Locations)
		{
			if (L.Id == Hall->Id || L.Id == World.Cult.Place) { continue; }   // le lieu sacre ne paie pas la taille
			const int64 Needed = L.Kind == ELocationKind::House ? (int64)E.StartPursePerMouth * L.Mouths : (int64)E.StartShopBox;
			PayMoney(L, *Hall, FMath::Max<int64>(0, L.Money - Needed) * E.TaxPerMilleMonth / EcoOne);
		}
	}
}

FString DescribeEconomy(const FSimWorld& World)
{
	const FSimLocation* Hall = EcoHall(World);
	if (!World.Eco.IsReady() || !Hall) { return TEXT("Echanges : pas de halle"); }
	int64 Purses = 0, Debts = 0, Shops = 0;
	int32 Homes = 0, InDebt = 0, Hungry = 0, StockKg = 0;
	for (const FSimLocation& L : World.Locations)
	{
		if (L.Id == Hall->Id) { continue; }
		if (L.Kind != ELocationKind::House) { Shops += L.Money; continue; }
		if (L.Mouths == 0) { continue; }
		++Homes;
		const FHomeFood F = CountHomeFood(World, L);
		StockKg += F.TotalFreeKg;
		Hungry += F.DaysLeft < 3 ? 1 : 0;
		if (L.Money < 0) { Debts -= L.Money; ++InDebt; }
		else { Purses += L.Money; }
	}
	FString Text = FString::Printf(TEXT("Echanges : %d foyers, %d kg de grain chez eux, %d avec moins de 3 jours de vivres ; bourses %lld deniers, %d foyers endettes de %lld ; ateliers %lld ; halle %lld\nHalle (stock a prix) :"),
		Homes, StockKg, Hungry, Purses, InDebt, Debts, Shops, Hall->Money);
	for (int32 g = 0; g < World.Catalog->Goods.Num(); ++g)
	{
		const FGoodIndex Good = FGoodIndex::Make(g);
		const int64 Price = HallPrice(World, Good);
		const int32 Stock = SimStock::Count(*Hall, Good);
		if (Price > 0 || Stock > 0) { Text += FString::Printf(TEXT(" %s %d a %lld ;"), *World.Catalog->Good(Good).Id.ToString(), Stock, Price); }
	}
	return Text;
}
