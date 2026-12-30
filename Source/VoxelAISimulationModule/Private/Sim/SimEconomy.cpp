#include "Sim/SimEconomy.h"
#include "Sim/SimWorld.h"
#include "Sim/SimCalendar.h"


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

void SimStock::Add(FSimWorld& World, FSimLocation& Location, FGoodIndex Good, int32 Quantity)
{
	if (!World.Catalog.IsValid() || !Good.IsValid()) { return; }
	AddWorn(World, Location, Good, Quantity, World.Catalog->Good(Good).MaxDurability);
}

void SimStock::AddWorn(FSimWorld& World, FSimLocation& Location, FGoodIndex Good, int32 Quantity, int32 Durability)
{
	if (!World.Catalog.IsValid() || !Good.IsValid() || Quantity <= 0) { return; }
	// Une ligne par marchandise ET par usure. Une halle a des centaines d'outils neufs : une ligne chacun, et chaque prix
	// demande coutait un parcours qui grandissait avec la ville (17 fois plus lent a mille foyers, vu au banc d'essai).
	for (FSimStockLine& Line : Location.Stock)                 // ordre du tableau : deterministe
	{
		if (Line.GoodIndex == Good && Line.Durability == Durability)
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

int32 SimStock::Consume(FSimWorld& World, FSimLocation& Location, FGoodIndex Good, int32 Quantity)
{
	const int32 Taken = Take(Location, Good, Quantity);
	if (FSimGoodLedger* L = Ledger(World, Good)) { L->Consumed += Taken; }
	return Taken;
}

int32 SimStock::Destroy(FSimWorld& World, FSimLocation& Location, FGoodIndex Good, int32 Quantity)
{
	const int32 Taken = Take(Location, Good, Quantity);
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
		AddWorn(World, To, Good, Part, Line.Durability);       // To n'est pas From : Line reste valide
		Line.Quantity -= Part;
		Moved += Part;
		if (Line.Quantity <= 0) { From.Stock.RemoveAt(i); }
		else { ++i; }
	}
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
	if (!Location.Stock.IsValidIndex(Line) || Amount <= 0 || Units <= 0) { return; }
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
	int64 Total = World.MoneyAway;                             // phase 9C : ceux qui sont partis ont emporte leur part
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
		const FSimLocation* Hall = EcoHall(World);
		int64 Kg = 0;
		for (int32 c = 1; Hall && c < (int32)ECrop::Count; ++c) { Kg += SimStock::Count(*Hall, World.Eco.Crop[c]); }
		return Kg;
	}

	int32 EcoDailyGrams(const FSimWorld& World, int32 Mouths) { return FMath::Max(1, Mouths * World.Economy.FoodGramsPerDay); }


	// Ce qu'un lieu voudrait acheter, par ordre d'importance.
	struct FEcoWant
	{
		FGoodIndex Good;                                       // invalide : « de quoi manger », n'importe quel grain
		int32 Quantity = 0;
		int32 Urgency = 0;
		bool  bCredit = false;                                 // la halle fait credit pour survivre, pas pour s'equiper
		const TCHAR* Why = TEXT("");
	};
	using FEcoWants = TArray<FEcoWant, TInlineAllocator<12>>;

	int32 EcoTeams(const FSimWorld& World, const FSimLocation& Home) { return SimStock::Count(Home, World.Eco.Team); }

	void EcoHomeWants(const FSimWorld& World, const FSimLocation& Home, const FHomeFood& Food, FEcoWants& Out)
	{
		const FEconomyRules& E = World.Economy;
		const FSimLocation& Hall = *EcoHall(World);
		const FSimParcel* Parcel = FindParcel(World, Home.Id);
		const int64 Purse = Home.Money;

		// 1) Manger. Le grain encore au champ compte : on ira le battre plutot que d'acheter.
		const int32 FieldKg = Parcel ? FieldGrainKg(World, *Parcel) : 0;
		const int32 Days = Food.DaysLeft + (int32)((int64)FieldKg * 1000 / EcoDailyGrams(World, Food.Mouths));
		if (Days < E.FoodLowDays && EcoHallEdibleKg(World) > 0)
		{
			FEcoWant& W = Out.AddDefaulted_GetRef();
			W.Quantity = (int32)((int64)EcoDailyGrams(World, Food.Mouths) * (E.FoodHighDays - Days) / 1000) + 1;
			W.Urgency = 300 + 700 * (E.FoodLowDays - Days) / FMath::Max(1, E.FoodLowDays);
			W.bCredit = true;
			W.Why = TEXT("acheter du grain");
		}
		// 2) Du bois pour le four.
		const int32 Wood = SimStock::Count(Home, World.Eco.Wood);
		const int32 WoodLow = 3 + Food.Mouths * E.WoodPer100MouthsDay * E.WoodLowDays / 100;
		if (Wood < WoodLow && SimStock::Count(Hall, World.Eco.Wood) > 0)
		{
			FEcoWant& W = Out.AddDefaulted_GetRef();
			W.Good = World.Eco.Wood;
			W.Quantity = 3 + Food.Mouths * E.WoodPer100MouthsDay * E.WoodHighDays / 100 - Wood;
			W.Urgency = 300 + 600 * (WoodLow - Wood) / WoodLow;   // sans credit : qui n'a pas d'argent ramasse du bois mort
			W.Why = TEXT("acheter du bois");
		}
		if (!Parcel) { return; }

		// 3) Des semences, quand le semis approche.
		for (int32 c = 1; c < (int32)ECrop::Count; ++c)
		{
			const int32 Missing = SeedReserveKg(World, *Parcel, (ECrop)c, /*bOnlySoon*/ true) - SimStock::Count(Home, World.Eco.Crop[c]);
			if (Missing <= 0 || SimStock::Count(Hall, World.Eco.Crop[c]) <= 0) { continue; }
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
			if (SimStock::Count(Home, Tool) + (Place ? SimStock::Count(*Place, Tool) : 0) > 0 || SimStock::Count(Hall, Tool) <= 0) { continue; }
			if (Purse < EcoSellPrice(World, HallPrice(World, Tool))) { continue; }
			FEcoWant& W = Out.AddDefaulted_GetRef();
			W.Good = Tool;
			W.Quantity = 1;
			W.Urgency = 500;
			W.Why = TEXT("acheter un outil");
		}
		// 5) Une bete de trait : seulement si la bourse reste pleine apres.
		if (World.Eco.Team.IsValid() && SimStock::Count(Hall, World.Eco.Team) > 0 && EcoTeams(World, Home) < World.Farm.KeepAnimals
			&& Purse > 2 * EcoSellPrice(World, HallPrice(World, World.Eco.Team)))
		{
			FEcoWant& W = Out.AddDefaulted_GetRef();
			W.Good = World.Eco.Team;
			W.Quantity = 1;
			W.Urgency = 300;
			W.Why = TEXT("acheter une bete de trait");
		}
	}

	// Ce qu'un foyer peut vendre sans se mettre en danger : ce qui depasse la prochaine moisson, semences comprises.
	int32 EcoHomeGrainSurplus(const FSimWorld& World, const FSimLocation& Home, const FHomeFood& Food)
	{
		const FSimParcel* Parcel = FindParcel(World, Home.Id);
		if (!Parcel) { return 0; }                             // qui ne recolte pas ne revend pas son pain
		// Pendant la moisson, le grain qu'on rentre EST le grain nouveau : il doit durer jusqu'a l'ete suivant. Sans cette ligne, les foyers
		// vendaient leur recolte en juillet pour presque rien et la rachetaient au printemps, dix fois plus cher (banc d'essai).
		int32 Days = DaysToNewGrain(World.Farm, World.Now);
		if (Days < World.Farm.FirstGrainDay - World.Farm.FirstHarvestDay()) { Days += SimCalendar::DaysPerYear; }
		const int64 Need = (int64)EcoDailyGrams(World, Food.Mouths) * (Days + World.Economy.HomeSafetyDays) / 1000;
		const int64 Have = (int64)Food.TotalFreeKg + FieldGrainKg(World, *Parcel);
		return (int32)FMath::Clamp<int64>(Have - Need, 0, Food.TotalFreeKg);
	}

	const FSimJobCatalogDef* EcoShopJob(const FSimWorld& World, const FSimLocation& Shop)
	{
		const FSimJobDef* Job = FindJob(World, Shop.Job);
		return (Job && !Job->bWorksLand && Job->CatalogJobIndex.IsValid()) ? &World.Catalog->Job(Job->CatalogJobIndex) : nullptr;
	}

	bool EcoWorthIt(const FSimWorld& World, int64 Gain, const FSimRecipeDef& Recipe)
	{
		return Gain * 60 * EcoOne >= (int64)World.Economy.MinGainPerHour * Recipe.DurationMinutes * PriceLevel(World);
	}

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
				if (In.Good == Good) { Keep = FMath::Max(Keep, In.Quantity * World.Economy.ShopBatches); }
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
		return FMath::Max(0, SimStock::Count(Shop, Good) - EcoShopKeep(World, Shop, Job, Good));
	}

	void EcoShopWants(const FSimWorld& World, const FSimLocation& Shop, const FSimJobCatalogDef& Job, FEcoWants& Out)
	{
		const FSimLocation& Hall = *EcoHall(World);
		const bool bIdle = !FindShopRecipe(World, Shop).IsValid();   // rien de faisable : la course presse
		for (const FRecipeIndex RI : Job.Recipes)
		{
			const FSimRecipeDef& R = World.Catalog->Recipe(RI);
			if (!EcoWorthIt(World, RecipeGain(World, Shop, R), R)) { continue; }   // pas rentable : pas d'achat
			for (const FSimToolNeed& T : R.Tools)
			{
				if (SimStock::FindTool(World, Shop, T.TagBit) != INDEX_NONE) { continue; }
				const int32 Line = SimStock::FindTool(World, Hall, T.TagBit);
				if (Line == INDEX_NONE) { continue; }
				const FGoodIndex Good = Hall.Stock[Line].GoodIndex;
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
				if (Have >= In.Quantity * 2 || SimStock::Count(Hall, In.Good) <= 0) { continue; }
				if (Out.ContainsByPredicate([&In](const FEcoWant& W) { return W.Good == In.Good; })) { continue; }
				FEcoWant& W = Out.AddDefaulted_GetRef();
				W.Good = In.Good;
				W.Quantity = In.Quantity * World.Economy.ShopBatches - Have;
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
		const int64 Unit = EcoSellPrice(World, HallPrice(World, Good, -Q / 2));   // prix au milieu de l'achat
		Q = (int32)FMath::Min<int64>(Q, (To.Money + Credit) / Unit);
		if (Q <= 0) { return 0; }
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
		const int64 Unit = EcoBuyPrice(World, HallPrice(World, Good, Q / 2));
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
		const int64 Credit = HomeCredit(World, Food.Mouths);
		for (const FEcoWant& W : Wants)
		{
			if (W.Good.IsValid())
			{
				Room -= EcoBuy(World, Hall, Home, W.Good, W.Quantity, W.bCredit ? Credit : 0, Room);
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
				const int32 G = EcoBuy(World, Hall, Home, World.Eco.Crop[c], Kg, Credit, Room);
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
		for (const FEcoWant& W : Wants) { Room -= EcoBuy(World, Hall, Shop, W.Good, W.Quantity, World.Economy.ShopCredit, Room); }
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
	if (Food.Mouths == 0 || Food.DaysLeft >= E.FoodLowDays || GrainPlenty(World) < E.AlmsFromPerMille) { return 0; }
	const int64 Price = EcoSellPrice(World, HallPrice(World, World.Eco.Crop[(int32)ECrop::Wheat]));
	if (Home.Money + HomeCredit(World, Food.Mouths) >= E.CookBatchKg * Price) { return 0; }   // il peut encore payer, ou s'endetter
	return FMath::Max<int32>(E.CookBatchKg, (int32)((int64)EcoDailyGrams(World, Food.Mouths) * E.FoodLowDays / 1000));
}

bool IsRationing(const FSimWorld& World, const FHomeFood& Food)
{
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
		Gain -= In.Quantity * EcoSellPrice(World, HallPrice(World, In.Good));
	}
	return Gain;
}

FRecipeIndex FindShopRecipe(const FSimWorld& World, const FSimLocation& Shop)
{
	const FSimJobCatalogDef* Job = EcoShopJob(World, Shop);
	FRecipeIndex Best;
	int64 BestPerDay = 0;
	for (int32 i = 0; Job && i < Job->Recipes.Num(); ++i)
	{
		const FSimRecipeDef& R = World.Catalog->Recipe(Job->Recipes[i]);
		const int64 Gain = RecipeGain(World, Shop, R);
		const int64 PerDay = Gain * 1440 / FMath::Max(1, R.DurationMinutes);
		if (!EcoWorthIt(World, Gain, R) || PerDay <= BestPerDay) { continue; }
		if (!CanRunRecipe(World, Shop.Id, Job->Recipes[i])) { continue; }
		BestPerDay = PerDay;
		Best = Job->Recipes[i];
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
	for (const FGoodIndex Food : World.Eco.Foods) { F.Portions += SimStock::Count(Home, Food); }

	const FSimParcel* Parcel = FindParcel(World, Home.Id);
	int32 CookableKg = 0;
	for (int32 c = 1; c < (int32)ECrop::Count; ++c)
	{
		const int32 Stock = SimStock::Count(Home, World.Eco.Crop[c]);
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
	if (Food.Portions * 10 >= Food.Mouths * E.CookBelowTenths || Record.GetAgeYears(World.Now) < E.CookMinAge) { return FRecipeIndex(); }
	const FRecipeIndex Recipe = FindHomeRecipe(World, *Home, Food, false);
	// Pas une buche, et rien pour en acheter : quatre heures a ramasser du bois mort. Le pauvre cuit aussi son pain.
	const bool bNoWood = !Recipe.IsValid() && SimStock::Count(*Home, World.Eco.Wood) < E.WoodPerCooking;
	if (bNoWood && World.Eco.DeadWood.IsValid())
	{
		const FSimLocation* Hall = EcoHall(World);
		const bool bCanBuyWood = Hall && SimStock::Count(*Hall, World.Eco.Wood) >= E.WoodPerCooking
			&& Home->Money >= E.WoodPerCooking * EcoSellPrice(World, HallPrice(World, World.Eco.Wood));
		if (!bCanBuyWood) { return World.Eco.DeadWood; }
	}
	if (Recipe.IsValid() || Food.Portions > 0 || Record.Needs[(int32)ENeed::Hunger].ValueAt(World.Now) < E.SeedHunger) { return Recipe; }
	// Plus rien de pret, plus de grain a soi. Peut-on encore acheter ? Sinon, on mange l'annee prochaine.
	const int64 Price = EcoSellPrice(World, HallPrice(World, World.Eco.Crop[(int32)ECrop::Wheat]));
	const bool bCanBuy = EcoHallEdibleKg(World) > 0 && (Home->Money + HomeCredit(World, Food.Mouths) >= E.CookBatchKg * Price || AlmsKg(World, *Home, Food) > 0);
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
		const int32 LoadG = EcoTeams(World, *Home) > 0 ? E.CartLoadG : E.PersonLoadG;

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
			FEcoWants Wants;
			EcoHomeWants(World, *Home, Food, Wants);
			const int64 Credit = HomeCredit(World, Food.Mouths);
			for (const FEcoWant& W : Wants)
			{
				const FGoodIndex Good = W.Good.IsValid() ? W.Good : World.Eco.Crop[(int32)ECrop::Wheat];
				if (Home->Money + (W.bCredit ? Credit : 0) < EcoSellPrice(World, HallPrice(World, Good))) { continue; }   // rien dans la bourse
				EcoConsider(Best, Hall->Id, Home->Id, W.Urgency, W.Why);
			}
			// L'honneur freine la demande (phase 7) : avec 100 d'honneur, il reste 70 % de l'attrait. Sans la phase 7 : 900.
			if (AlmsKg(World, *Home, Food) > 0) { EcoConsider(Best, Hall->Id, Home->Id, AlmsUrgency(World, Record, 900), TEXT("demander l'aumone")); }
			const int32 SurplusG = EcoHomeGrainSurplus(World, *Home, Food) * 1000;
			if (SurplusG >= LoadG / 2 && Hall->Money > 0) { EcoConsider(Best, Hall->Id, Home->Id, Home->Money < 0 ? 600 : 350, TEXT("vendre du grain")); }
			if (EcoTeams(World, *Home) > World.Farm.KeepAnimals && HallPrice(World, World.Eco.Team) > 0)
			{
				EcoConsider(Best, Hall->Id, Home->Id, 250, TEXT("vendre une bete"));
			}
		}
	}

	// L'atelier, pour ceux qui y travaillent.
	const FSimLocation* Shop = FindLocation(World, FindWorkplaceOf(World, Record));
	const FSimJobCatalogDef* Job = Shop ? EcoShopJob(World, *Shop) : nullptr;
	if (Job && Shop->Errands < 2)
	{
		FEcoWants Wants;
		EcoShopWants(World, *Shop, *Job, Wants);
		for (const FEcoWant& W : Wants)
		{
			if (Shop->Money + E.ShopCredit >= EcoSellPrice(World, HallPrice(World, W.Good))) { EcoConsider(Best, Hall->Id, Shop->Id, W.Urgency, W.Why); }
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
	const int32 LoadG = To->Kind == ELocationKind::House && EcoTeams(World, *To) > 0 ? World.Economy.CartLoadG : World.Economy.PersonLoadG;

	int32 Grams = 0;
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
	for (const FHallTarget& T : World.Economy.HallTargets)
	{
		const FGoodIndex Good = Cat->FindGood(T.Good);
		if (Good.IsValid()) { E.HallTarget[Good.Value] = T.PerHundredMouths; }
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
			if (bGivesWood) { E.DeadWood = RI; }
			else { E.HomeRecipes.Add(RI); }
		}
	}
	for (const FRecipeIndex RI : E.HomeRecipes)
	{
		for (const FSimQuantity& Out : Cat->Recipe(RI).Outputs) { E.Foods.AddUnique(Out.Good); }
	}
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
			FSimLocation* Home = SimStock::Find(World, R.State.Home);
			if (!Job || Job->CatalogJobIndex.IsValid() || Job->bWorksLand || !Home) { continue; }
			PayMoney(*Hall, *Home, FMath::Min(Wage, FMath::Max<int64>(0, Hall->Money)));
		}
	}
	// 2) La taille, le premier du mois : une part du superflu. En dessous, on ne doit rien.
	if (SimCalendar::ToDate(World.Now).DayOfMonth == 1)
	{
		for (FSimLocation& L : World.Locations)
		{
			if (L.Id == Hall->Id) { continue; }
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
