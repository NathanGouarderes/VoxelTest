#include "Sim/SimAnimals.h"
#include "Sim/SimWorld.h"
#include "Sim/SimCraft.h"
#include "Sim/SimCalendar.h"
#include "Sim/SimTenure.h"
#include "Random/SimSeed.h"
#include "Algo/BinarySearch.h"

// =====================================================================
//  Outils prives. Noms prefixes "Bea" : uniques dans le build unity.
// =====================================================================
namespace
{
	constexpr int32 BeaOne = 1000;

	int32 BeaToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }

	int32 BeaDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
	{
		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Animals), Use);
		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
		return (int32)Rng.RangeInt(0, Max);
	}

	uint64 BeaFlockKey(FLocationId Home, int32 Species) { return ((uint64)Home.Value << 8) | (uint64)Species; }
	uint64 BeaKeyOf(const FSimFlock& F) { return BeaFlockKey(F.Home, F.Species); }

	int32 BeaFind(const FSimWorld& World, uint32 Id)
	{
		const int32 At = Algo::LowerBoundBy(World.Animals, Id, [](const FSimAnimal& A) { return A.Id; });
		return World.Animals.IsValidIndex(At) && World.Animals[At].Id == Id ? At : INDEX_NONE;
	}

	FSimFlock& BeaFlock(FSimWorld& World, FLocationId Home, int32 Species)
	{
		const uint64 Key = BeaFlockKey(Home, Species);
		const int32 At = Algo::LowerBoundBy(World.Flocks, Key, BeaKeyOf);
		if (!World.Flocks.IsValidIndex(At) || BeaKeyOf(World.Flocks[At]) != Key)
		{
			FSimFlock New;
			New.Home = Home;
			New.Species = (uint8)Species;
			World.Flocks.Insert(New, At);
		}
		return World.Flocks[At];
	}

	// La plus vieille d'abord : c'est elle que l'on vend et que l'on tue. A egalite, le plus petit numero.
	int32 BeaOldest(const FSimWorld& World, FLocationId Home, int32 Species)
	{
		int32 Best = INDEX_NONE;
		for (int32 i = 0; i < World.Animals.Num(); ++i)
		{
			const FSimAnimal& A = World.Animals[i];
			if (A.Home != Home || A.Species != Species || A.State != (uint8)EBeastState::Adult) { continue; }
			if (Best == INDEX_NONE || A.BirthDay < World.Animals[Best].BirthDay) { Best = i; }
		}
		return Best;
	}

	void BeaGive(FSimWorld& World, FSimLocation& L, FGoodIndex Good, int32 Quantity)
	{
		if (!Good.IsValid() || Quantity <= 0) { return; }
		SimStock::Add(World, L, Good, Quantity);
		if (FSimGoodLedger* Ledger = SimStock::Ledger(World, Good)) { Ledger->Initial += Quantity; }
	}

	bool BeaIsWinter(int32 Month) { return Month >= 10 || Month <= 2; }   // novembre a mars : 150 jours

	// Repas d'hiver encore a venir : le 1er de novembre, decembre, janvier, fevrier et mars.
	int32 BeaMealsLeft(int32 Month) { return Month >= 10 ? 14 - Month : (Month <= 2 ? 2 - Month : 5); }

	// Ce que mange une maison en un mois, en kg. Une jeune bete mange la moitie.
	struct FBeaHerd { int32 WinterKg = 0, SummerKg = 0; };
	void BeaCount(const FSimWorld& World, const FSimAnimal& A, FBeaHerd& H)
	{
		const FSpeciesDef& D = World.Beasts.Species[A.Species];
		const int32 Halves = A.State == (uint8)EBeastState::Adult ? 2 : 1;
		H.WinterKg += D.WinterFoodDg * 30 * Halves / 20;
		H.SummerKg += D.SummerFoodDg * 30 * Halves / 20;
	}
	void BeaCount(const FSimWorld& World, const FSimFlock& F, FBeaHerd& H)
	{
		const FSpeciesDef& D = World.Beasts.Species[F.Species];
		H.WinterKg += (2 * F.Adults + F.Young) * D.WinterFoodDg * 30 / 20;
		H.SummerKg += (2 * F.Adults + F.Young) * D.SummerFoodDg * 30 / 20;
	}

	// La ration de la maison suit chaque arrivee et chaque depart ; le reste est recompte le 1er du mois.
	void BeaRation(FSimWorld& World, const FSimAnimal& A, int32 Sign)
	{
		FBeaHerd H;
		BeaCount(World, A, H);
		World.HerdWinterKg.FindOrAdd(A.Home.Value) += Sign * H.WinterKg;
	}

	void BeaHerds(const FSimWorld& World, TMap<uint32, FBeaHerd>& Out)
	{
		for (const FSimAnimal& A : World.Animals) { BeaCount(World, A, Out.FindOrAdd(A.Home.Value)); }
		for (const FSimFlock& F : World.Flocks) { BeaCount(World, F, Out.FindOrAdd(F.Home.Value)); }
	}

	// Une bete tuee : la peau, et la viande si elle se mange. Le sel d'abord : ce qui n'est pas sale se perdra.
	void BeaMeat(FSimWorld& World, FSimLocation& L, int32 Species, int32 Count, bool bEat)
	{
		const FSpeciesDef& D = World.Beasts.Species[Species];
		SimStock::Produce(World, L, World.Eco.Hide, D.Hides * Count);
		const int32 Portions = bEat ? D.MeatPortions * Count : 0;
		const int32 Per = FMath::Max(1, World.Beasts.SaltPerPortions);
		const int32 Salt = SimStock::Consume(World, L, World.Eco.Salt, Portions / Per);
		SimStock::Produce(World, L, World.Eco.SaltMeat, Salt * Per);
		SimStock::Produce(World, L, World.Eco.Meat, Portions - Salt * Per);
	}

	// Les terres libres autour de la halle : prairies, landes, friches. La carte ne connait que les tuiles utiles :
	// on prend la part libre de ce qu'elle connait, et on l'etend a tout le cercle. Sans carte : la moitie.
	int32 BeaCommonsHa(const FSimWorld& World)
	{
		const FSimLocation* Hall = FindLocation(World, World.Eco.Hall);
		if (!Hall) { return 0; }
		const int64 R = World.Beasts.CommonsRadiusM;
		int64 Known = 0, Free = 0;
		for (int32 t = 0; World.Land.IsValid() && t < World.Land->Tiles.Num(); ++t)
		{
			const FSimLandTile& T = World.Land->Tiles[t];
			for (int32 c = 0; c < SimLand::TileCells * SimLand::TileCells; ++c)
			{
				const int64 DX = ((int64)T.Tile.X * SimLand::TileCells + c % SimLand::TileCells) * SimLand::CellMeters - Hall->PositionMeters.X;
				const int64 DY = ((int64)T.Tile.Y * SimLand::TileCells + c / SimLand::TileCells) * SimLand::CellMeters - Hall->PositionMeters.Y;
				if (DX * DX + DY * DY > R * R) { continue; }
				++Known;
				Free += T.Cells[c].Use == ELandUse::Free ? 1 : 0;
			}
		}
		const int64 CircleHa = R * R * 355 / 113 / 10000;
		return (int32)(Known > 0 ? CircleHa * Free / Known : CircleHa / 2);
	}

	void BeaMeasureCommons(FSimWorld& World)
	{
		FSimCommons& C = World.Commons;
		C.AreaHa = BeaCommonsHa(World);
		C.HayLeftKg = (int32)FMath::Min<int64>((int64)C.AreaHa * World.Beasts.MeadowPerMille * World.Beasts.HayPerHa / BeaOne, MAX_int32);
		C.Year = (int32)(World.Now / SimTime::Year);
	}

	// Une grosse bete meurt : fiche et stock ensemble.
	void BeaDie(FSimWorld& World, uint32 Id, bool bEat)
	{
		const int32 At = BeaFind(World, Id);
		if (At == INDEX_NONE) { return; }
		const FSimAnimal Dead = World.Animals[At];
		FSimLocation* L = SimStock::Find(World, Dead.Home);
		if (Dead.State == (uint8)EBeastState::Adult && L)
		{
			World.Animals[At].BirthDay = MIN_int32;            // Destroy retire la plus vieille : c'est elle
			SimStock::Destroy(World, *L, World.Eco.BeastGood[Dead.Species], 1);
		}
		else { World.Animals.RemoveAt(At); }
		if (L && L->Kind == ELocationKind::House && L->Mouths > 0) { BeaMeat(World, *L, Dead.Species, 1, bEat); }
	}

	// Un repas d'un mois. De la paille pour moitie, du foin, puis le reste de la paille, et l'avoine en dernier.
	void BeaFeed(FSimWorld& World)
	{
		const FAnimalRules& Rules = World.Beasts;
		TMap<uint32, FBeaHerd> Herds;                           // recherche seulement : le parcours suit World.Locations
		BeaHerds(World, Herds);
		const FGoodIndex Oats = World.Eco.Crop[(int32)ECrop::Oats];
		TMap<uint32, int32> Loss;                               // maison -> sante perdue
		for (FSimLocation& L : World.Locations)
		{
			const FBeaHerd* H = Herds.Find(L.Id.Value);
			if (!H || H->WinterKg <= 0 || L.Id == World.Eco.Hall) { continue; }   // a la halle, les gens du seigneur s'en chargent
			int32 Need = H->WinterKg;
			Need -= SimStock::Consume(World, L, World.Eco.Straw, Need * Rules.StrawMaxPerMille / BeaOne);
			Need -= SimStock::Consume(World, L, World.Eco.Hay, Need);
			Need -= SimStock::Consume(World, L, World.Eco.Straw, Need);
			if (Need > 0)
			{
				const int32 Kg = SimStock::Consume(World, L, Oats, (Need * BeaOne + Rules.OatsWorthPerMille - 1) / Rules.OatsWorthPerMille);
				Need = FMath::Max(0, Need - Kg * Rules.OatsWorthPerMille / BeaOne);
			}
			World.AnimalStats.FodderEatenKg += H->WinterKg - Need;
			World.AnimalStats.MissingKg += Need;
			World.AnimalStats.ShortHomes += Need * 20 > H->WinterKg ? 1 : 0;
			Loss.Add(L.Id.Value, Need > 0 ? FMath::Max(1, Rules.StarveHealthMonth * Need / H->WinterKg) : -Rules.RecoverMonth);
		}
		TArray<uint32> Dead;
		for (FSimAnimal& A : World.Animals)
		{
			const int32* Lost = Loss.Find(A.Home.Value);
			if (!Lost) { continue; }
			A.Health = (uint8)FMath::Clamp((int32)A.Health - *Lost, 0, 100);
			if (A.Health == 0) { Dead.Add(A.Id); }
		}
		for (const uint32 Id : Dead)
		{
			FAnimalStats& S = World.AnimalStats;
			if (World.Animals[BeaFind(World, Id)].Home == S.StoryHome && BeaToday(World) - S.StoryDay < 180) { ++S.StoryDead; }
			++S.Starved;
			BeaDie(World, Id, true);
		}
		for (FSimFlock& F : World.Flocks)
		{
			const int32* Lost = World.Beasts.Species[F.Species].WinterFoodDg > 0 ? Loss.Find(F.Home.Value) : nullptr;
			if (!Lost) { continue; }
			F.Health = (uint8)FMath::Clamp((int32)F.Health - *Lost, 0, 100);
			if (F.Health > 0) { continue; }
			const int32 Half = (F.Adults + 1) / 2;                 // un troupeau meurt par moities
			World.AnimalStats.FlockStarved += Half + F.Young;
			F.Adults = (uint16)(F.Adults - Half);
			F.Young = 0;
			F.Health = 30;
		}
	}

	// La belle saison. Trop de betes affaiblit celles de TOUT LE MONDE, meme de qui n'en a qu'une.
	void BeaPasture(FSimWorld& World)
	{
		const FAnimalRules& Rules = World.Beasts;
		FBeaHerd All;
		for (const FSimAnimal& A : World.Animals) { BeaCount(World, A, All); }
		for (const FSimFlock& F : World.Flocks) { BeaCount(World, F, All); }
		int64 FallowM2 = 0;
		for (const FSimParcel& P : World.Parcels) { FallowM2 += P.AreaM2() / 3; }
		const int64 Grass = (int64)World.Commons.AreaHa * (BeaOne - Rules.MeadowPerMille) / BeaOne * Rules.GrassPerHa + FallowM2 * Rules.FallowGrassPerHa / 10000;
		World.Commons.LoadPerMille = (int32)FMath::Min<int64>((int64)All.SummerKg * 7 * BeaOne / FMath::Max<int64>(1, Grass), 100000);   // sept mois d'herbe
		World.AnimalStats.WorstLoad = FMath::Max(World.AnimalStats.WorstLoad, World.Commons.LoadPerMille);
		const int32 Over = World.Commons.LoadPerMille - BeaOne;
		const int32 Change = Over > 0 ? -FMath::Min(Rules.OvergrazedHealth, Rules.OvergrazedHealth * Over / BeaOne) : Rules.RecoverMonth;
		// L'herbe rase n'en tue aucune : l'ete, la sante ne descend pas sous 20.
		for (FSimAnimal& A : World.Animals) { A.Health = (uint8)FMath::Clamp(A.Health + Change, FMath::Min(20, (int32)A.Health), 100); }
		for (FSimFlock& F : World.Flocks) { F.Health = (uint8)FMath::Clamp(F.Health + Change, FMath::Min(20, (int32)F.Health), 100); }
	}

	void BeaProducts(FSimWorld& World, int32 Month)
	{
		const bool bGrass = !BeaIsWinter(Month);
		const int32 Milk = BeaOne * BeaOne / FMath::Max(BeaOne, World.Commons.LoadPerMille) * (bGrass ? 4 : 1) / 4;
		for (const FSimAnimal& A : World.Animals)
		{
			const FSpeciesDef& D = World.Beasts.Species[A.Species];
			if (A.State != (uint8)EBeastState::Adult || A.Sex != 0 || D.CheesePerMonth <= 0) { continue; }
			FSimLocation* L = SimStock::Find(World, A.Home);
			if (L && L->Kind == ELocationKind::House) { SimStock::Produce(World, *L, World.Eco.Cheese, D.CheesePerMonth * Milk / BeaOne * A.Health / 100); }
		}
		for (const FSimFlock& F : World.Flocks)
		{
			const FSpeciesDef& D = World.Beasts.Species[F.Species];
			FSimLocation* L = SimStock::Find(World, F.Home);
			if (!L || L->Mouths == 0) { continue; }
			if (Month == 5) { SimStock::Produce(World, *L, World.Eco.Wool, F.Adults * D.WoolPerYear); }
			SimStock::Produce(World, *L, World.Eco.Eggs, F.Adults * D.EggsPerMonth * (bGrass ? 2 : 1) / 2);
		}
		// Ce qui ne se garde pas. En plein hiver, la viande tient au froid.
		for (FSimLocation& L : World.Locations)
		{
			SimStock::Destroy(World, L, World.Eco.Eggs, SimStock::Count(L, World.Eco.Eggs) / 2);
			if (Month >= 2 && Month <= 10) { SimStock::Destroy(World, L, World.Eco.Meat, (SimStock::Count(L, World.Eco.Meat) + 1) / 2); }
			if (Month == 4) { SimStock::Destroy(World, L, World.Eco.Straw, SimStock::Count(L, World.Eco.Straw)); }   // la litiere de l'an dernier
		}
	}

	void BeaSpring(FSimWorld& World)
	{
		const int32 Today = BeaToday(World);
		const int32 Existing = World.Animals.Num();
		for (int32 i = 0; i < Existing; ++i)
		{
			const FSimAnimal Mother = World.Animals[i];
			const FSpeciesDef& D = World.Beasts.Species[Mother.Species];
			if (Mother.Sex != 0 || Mother.State != (uint8)EBeastState::Adult || Mother.Home == World.Eco.Hall) { continue; }
			if (BeaDraw(World, 1, Mother.Id, Today) >= D.BirthPerMille * Mother.Health / 100) { continue; }
			FSimAnimal Calf;
			Calf.Id = ++World.NextAnimalId;
			Calf.Home = Mother.Home;
			Calf.BirthDay = Today;
			Calf.Sex = (uint8)BeaDraw(World, 2, Mother.Id, Today, 1);
			Calf.Species = Calf.Sex == 1 && D.MaleSpecies != INDEX_NONE ? (uint8)D.MaleSpecies : Mother.Species;
			Calf.State = (uint8)EBeastState::Young;
			World.Animals.Add(Calf);
			++World.AnimalStats.Births;
		}
		for (FSimFlock& F : World.Flocks)
		{
			// Il faut deux betes. Les fractions attendent dans Carry : trois brebis a 700 pour mille font deux agneaux, et le reste compte l'an prochain.
			const int32 Born = F.Adults < 2 ? 0 : F.Adults * World.Beasts.Species[F.Species].BirthPerMille * F.Health / 100 + F.Carry;
			F.Young = (uint16)FMath::Min(F.Young + Born / BeaOne, 1000);
			F.Carry = (uint16)(Born % BeaOne);
		}
	}

	bool BeaHasJob(const FSimWorld& World, const FNpcRecord& R, const TCHAR* Name)
	{
		const FSimJobDef* Job = IsSimulatedNpc(R) ? FindJob(World, R.State.Job) : nullptr;
		return Job && Job->Name == FName(Name);
	}

	// Le 1er novembre, avant le premier repas d'hiver.
	void BeaAutumn(FSimWorld& World)
	{
		const FAnimalRules& Rules = World.Beasts;
		for (FSimFlock& F : World.Flocks) { F.Adults = (uint16)(F.Adults + F.Young); F.Young = 0; }
		World.Flocks.RemoveAll([](const FSimFlock& F) { return F.Adults == 0; });
		RebuildHerds(World);
		TSet<uint32> Breeders;
		for (const FNpcRecord& R : World.Population) { if (BeaHasJob(World, R, TEXT("Breeder"))) { Breeders.Add(R.State.Home.Value); } }

		for (FSimLocation& L : World.Locations)
		{
			if (L.Kind != ELocationKind::House || L.Mouths == 0) { continue; }
			auto Cull = [&](int32 Species, int32 KeepCount)
			{
				const FGoodIndex Good = World.Eco.BeastGood[Species];
				const int32 Extra = (Good.IsValid() ? SimStock::Count(L, Good) : FlockCount(World, L.Id, Species)) - KeepCount;
				if (Extra <= 0) { return; }
				if (Good.IsValid()) { SimStock::Consume(World, L, Good, Extra); World.AnimalStats.Culled += Extra; }
				else
				{
					BeaFlock(World, L.Id, Species).Adults = (uint16)KeepCount;
					World.HerdWinterKg.FindOrAdd(L.Id.Value) -= Extra * World.Beasts.Species[Species].WinterFoodDg * 3;
					World.AnimalStats.FlockCulled += Extra;
				}
				BeaMeat(World, L, Species, Extra, true);
			};
			// 1) La croissance de l'annee : on ne garde pas plus de betes que d'habitude.
			for (int32 s = 0; s < Rules.Species.Num(); ++s)
			{
				Cull(s, s == EBeast::Sheep && Breeders.Contains(L.Id.Value) ? Rules.BreederFlock : Rules.Species[s].Keep);
			}
			// 2) Le foin suffira-t-il ? Chacun compare, et parie selon son caractere.
			auto Ratio = [&]()
			{
				const int32 Need = WinterFodderKg(World, L.Id);
				if (Need <= 0) { return 10 * BeaOne; }
				const int32 Straw = FMath::Min(SimStock::Count(L, World.Eco.Straw), Need * Rules.StrawMaxPerMille / BeaOne);
				return (int32)((int64)(SimStock::Count(L, World.Eco.Hay) + Straw) * BeaOne / Need);
			};
			const int32 First = Ratio();
			if (First >= 900) { continue; }
			const int32 Line = Rules.CullFloorPerMille + Rules.CullCautionPerMille * FMath::Clamp(HouseholdPrudence(World, L.Id), 0, 2000) / 2000;
			if (First >= Line)
			{
				FAnimalStats& S = World.AnimalStats;
				++S.Bets;
				if (S.StoryDead == 0)
				{
					S.StoryHome = L.Id;
					S.StoryDay = BeaToday(World);
					S.StoryNeed = WinterFodderKg(World, L.Id);
					S.StoryHave = (int32)((int64)S.StoryNeed * First / BeaOne);
				}
				continue;
			}
			Cull(EBeast::Sheep, 2);
			for (int32 Guard = 0; Guard < 8 && Ratio() < Line; ++Guard)
			{
				// Une vache avant l'attelage. La derniere bete reste, a la grace de Dieu.
				const int32 Cows = SimStock::Count(L, World.Eco.BeastGood[EBeast::Cow]), Oxen = SimStock::Count(L, World.Eco.BeastGood[EBeast::Ox]);
				if (Cows > 1) { Cull(EBeast::Cow, Cows - 1); }
				else if (Oxen > 1) { Cull(EBeast::Ox, Oxen - 1); }
				else { break; }
			}
		}
	}

	void BeaAge(FSimWorld& World, int32 Month)
	{
		const int32 Today = BeaToday(World);
		TArray<uint32> Old, Grown;
		for (const FSimAnimal& A : World.Animals)
		{
			const FSpeciesDef& D = World.Beasts.Species[A.Species];
			if (A.State == (uint8)EBeastState::Young) { if (Today - A.BirthDay >= D.MatureDays) { Grown.Add(A.Id); } continue; }
			const int32 Life = (D.LifeYears - 2) * SimCalendar::DaysPerYear + BeaDraw(World, 3, A.Id, 0, 4 * SimCalendar::DaysPerYear);
			if (Today - A.BirthDay >= Life) { Old.Add(A.Id); }
		}
		for (const uint32 Id : Grown)
		{
			// La jeune fiche laisse la place a une fiche adulte, creee avec sa ligne de stock par le seul chemin.
			const int32 At = BeaFind(World, Id);
			const FSimAnimal A = World.Animals[At];
			World.Animals.RemoveAt(At);
			FSimLocation* L = SimStock::Find(World, A.Home);
			if (!L) { continue; }
			SimStock::Produce(World, *L, World.Eco.BeastGood[A.Species], 1);
			FSimAnimal& New = World.Animals.Last();
			New.BirthDay = A.BirthDay;
			New.Sex = A.Sex;
			New.Health = A.Health;
		}
		for (const uint32 Id : Old) { ++World.AnimalStats.OldAge; BeaDie(World, Id, true); }

		if (Month == 7 && BeaDraw(World, 4, 0, Today) < World.Beasts.PlaguePerMille)
		{
			TArray<uint32> Sick;
			for (const FSimAnimal& A : World.Animals) { if (BeaDraw(World, 5, A.Id, Today) < World.Beasts.PlagueKillsPerMille) { Sick.Add(A.Id); } }
			for (const uint32 Id : Sick) { ++World.AnimalStats.Plague; BeaDie(World, Id, false); }   // on n'en mange pas la viande
		}
	}
}

// =====================================================================
//  Regles
// =====================================================================
FAnimalRules::FAnimalRules()
{
	auto Add = [this](const TCHAR* Name, const TCHAR* Good, int32 Weight, int32 Winter, int32 Summer, int32 Birth, int32 Life, int32 Meat, int32 Hides, int32 Keep, int32 StartPerMille, int32 StartCount) -> FSpeciesDef&
	{
		FSpeciesDef& D = Species.AddDefaulted_GetRef();
		D.Name = Name;
		D.Good = Good;                                          // TEXT("") : aucune marchandise
		D.WeightKg = Weight;
		D.WinterFoodDg = Winter;
		D.SummerFoodDg = Summer;
		D.BirthPerMille = Birth;
		D.LifeYears = Life;
		D.MeatPortions = Meat;
		D.Hides = Hides;
		D.Keep = Keep;
		D.StartPerMille = StartPerMille;
		D.StartCount = StartCount;
		return D;
	};
	// Dans l'ordre de EBeast. Rations [P] : 8,5 kg de foin pour une grosse bete, 1,2 kg pour un mouton. Porcs et poules vivent de restes.
	Add(TEXT("boeuf"), TEXT("Boeuf"), 400, 85, 100, 0, 15, 240, 4, 2, 0, 0).SpeedPerMille = 700;   // ceux du depart : FFarmRules::StartTeamPerMille
	FSpeciesDef& Cow = Add(TEXT("vache"), TEXT("Vache"), 300, 85, 100, 700, 15, 240, 4, 2, 600, 1);
	Cow.MaleSpecies = EBeast::Ox;
	Cow.CheesePerMonth = 20;
	FSpeciesDef& Horse = Add(TEXT("cheval"), TEXT("Cheval"), 400, 90, 100, 300, 20, 0, 4, 2, 0, 0);
	Horse.MatureDays = 3 * SimCalendar::DaysPerYear;
	Horse.SpeedPerMille = 1500;
	Add(TEXT("mouton"), TEXT(""), 40, 12, 14, 700, 8, 40, 1, 4, 600, 3).WoolPerYear = 3;
	Add(TEXT("porc"), TEXT(""), 80, 0, 0, 2000, 8, 100, 1, 2, 500, 2);
	Add(TEXT("poule"), TEXT(""), 2, 0, 0, 1500, 5, 3, 0, 6, 800, 5).EggsPerMonth = 4;
}

bool AnimalsOn(const FSimWorld& World) { return CraftOn(World) && World.Beasts.bEnabled && World.Eco.BeastGood.Num() > 0; }

int32 BeastOf(const FSimWorld& World, FGoodIndex Good)
{
	return Good.IsValid() && AnimalsOn(World) ? World.Eco.BeastGood.IndexOfByKey(Good) : INDEX_NONE;
}

void SimAnimals::Add(FSimWorld& World, FLocationId Home, int32 Species, int32 Count, int32 AgeDays)
{
	for (int32 k = 0; k < Count; ++k)
	{
		FSimAnimal A;
		A.Id = ++World.NextAnimalId;
		A.Home = Home;
		A.BirthDay = BeaToday(World) - AgeDays;
		A.Species = (uint8)Species;
		A.Sex = Species == EBeast::Ox ? 1 : Species == EBeast::Cow ? 0 : (uint8)(A.Id & 1);
		World.Animals.Add(A);                                   // numeros croissants : le tableau reste trie
		BeaRation(World, A, +1);
	}
}

void SimAnimals::Remove(FSimWorld& World, FLocationId Home, int32 Species, int32 Count)
{
	for (int32 k = 0; k < Count; ++k)
	{
		const int32 At = BeaOldest(World, Home, Species);
		if (At == INDEX_NONE) { return; }
		BeaRation(World, World.Animals[At], -1);
		World.Animals.RemoveAt(At);
	}
}

void SimAnimals::MoveHome(FSimWorld& World, FLocationId From, FLocationId To, int32 Species, int32 Count)
{
	for (int32 k = 0; k < Count; ++k)
	{
		const int32 At = BeaOldest(World, From, Species);
		if (At == INDEX_NONE) { return; }
		BeaRation(World, World.Animals[At], -1);
		World.Animals[At].Home = To;
		BeaRation(World, World.Animals[At], +1);
	}
}

void RebuildHerds(FSimWorld& World)
{
	World.HerdWinterKg.Reset();
	if (World.Animals.Num() + World.Flocks.Num() == 0) { return; }
	TMap<uint32, FBeaHerd> Herds;
	BeaHerds(World, Herds);
	for (const TPair<uint32, FBeaHerd>& H : Herds) { if (H.Value.WinterKg > 0) { World.HerdWinterKg.Add(H.Key, H.Value.WinterKg); } }
}

int32 FlockCount(const FSimWorld& World, FLocationId Home, int32 Species)
{
	const uint64 Key = BeaFlockKey(Home, Species);
	const int32 At = Algo::LowerBoundBy(World.Flocks, Key, BeaKeyOf);
	return World.Flocks.IsValidIndex(At) && BeaKeyOf(World.Flocks[At]) == Key ? World.Flocks[At].Adults : 0;
}

int32 WinterFodderKg(const FSimWorld& World, FLocationId Home)
{
	return World.HerdWinterKg.FindRef(Home.Value) * BeaMealsLeft(SimCalendar::ToDate(World.Now).Month);
}

int32 HayMissingKg(const FSimWorld& World, const FSimLocation& Home)
{
	if (!AnimalsOn(World)) { return 0; }
	const FAnimalRules& Rules = World.Beasts;
	const int32 Need = (int32)((int64)WinterFodderKg(World, Home.Id) * Rules.HayMarginPerMille / BeaOne);
	if (Need <= 0) { return 0; }
	// Avant la moisson, on compte sur autant de paille que l'an dernier.
	const FSimParcel* P = FindParcel(World, Home.Id);
	const int32 Month = SimCalendar::ToDate(World.Now).Month;
	const int32 Coming = P && Month >= 4 && Month <= 8 ? P->LastHarvest * Rules.StrawPerMilleGrain / BeaOne : 0;
	const int32 Straw = FMath::Min(FMath::Max(Coming, SimStock::Count(Home, World.Eco.Straw)), Need * Rules.StrawMaxPerMille / BeaOne);
	return FMath::Max(0, Need - Straw - SimStock::Count(Home, World.Eco.Hay));
}

int32 ManureBeasts(const FSimWorld& World, const FSimLocation& Home)
{
	int32 N = FlockCount(World, Home.Id, EBeast::Sheep) / 6;
	for (const FGoodIndex Good : World.Eco.BeastGood) { if (Good.IsValid()) { N += SimStock::Count(Home, Good); } }
	return N;
}

void SeedAnimals(FSimWorld& World)
{
	if (!AnimalsOn(World)) { return; }
	const FAnimalRules& Rules = World.Beasts;
	const int32 Today = BeaToday(World);
	if (World.NextAnimalId == 0)
	{
		// Une vieille sauvegarde n'a que des lignes de stock : l'usure du boeuf devient son age, une seule fois.
		for (FSimLocation& L : World.Locations)
		{
			// D'abord tout retirer, ensuite tout remettre : une ligne remise pourrait rejoindre une ligne pas encore lue, et compter deux fois.
			TArray<FSimStockLine> Beasts;
			for (int32 i = L.Stock.Num() - 1; i >= 0; --i)
			{
				if (BeastOf(World, L.Stock[i].GoodIndex) == INDEX_NONE) { continue; }
				Beasts.Add(L.Stock[i]);
				L.Stock.RemoveAt(i);
			}
			for (const FSimStockLine& Line : Beasts) { SimStock::AddWorn(World, L, Line.GoodIndex, Line.Quantity, Line.Durability); }
		}
	}
	World.Flocks.Empty();
	TSet<uint32> Breeders, Riders;
	for (const FNpcRecord& R : World.Population)
	{
		if (BeaHasJob(World, R, TEXT("Breeder"))) { Breeders.Add(R.State.Home.Value); }
		if (BeaHasJob(World, R, TEXT("Carter")) || BeaHasJob(World, R, TEXT("Merchant"))) { Riders.Add(R.State.Home.Value); }
	}
	for (FSimLocation& L : World.Locations)
	{
		if (L.Kind != ELocationKind::House || L.Mouths == 0) { continue; }
		const bool bBreeder = Breeders.Contains(L.Id.Value), bLand = bBreeder || FindParcel(World, L.Id) != nullptr;
		for (int32 s = 0; s < Rules.Species.Num(); ++s)
		{
			const FSpeciesDef& D = Rules.Species[s];
			int32 Chance = bLand ? D.StartPerMille : (s == EBeast::Hen ? Rules.LandlessHensPerMille : 0);
			int32 Count = D.StartCount;
			if (s == EBeast::Sheep && bBreeder) { Chance = BeaOne; Count = Rules.BreederFlock; }
			if (s == EBeast::Horse && Riders.Contains(L.Id.Value)) { Chance = BeaOne; Count = 1; }
			if (Count <= 0 || BeaDraw(World, 6 + s, L.Id.Value, 0) >= Chance) { continue; }
			if (!World.Eco.BeastGood[s].IsValid()) { BeaFlock(World, L.Id, s).Adults = (uint16)Count; continue; }
			BeaGive(World, L, World.Eco.BeastGood[s], Count);
			for (int32 k = 1; k <= Count; ++k)
			{
				FSimAnimal& A = World.Animals[World.Animals.Num() - k];   // de tous les ages
				A.BirthDay = Today - SimCalendar::DaysPerYear * 2 - BeaDraw(World, 20, A.Id, 0, (D.LifeYears - 4) * SimCalendar::DaysPerYear);
			}
		}
	}
	RebuildHerds(World);
	for (FSimLocation& L : World.Locations) { if (L.Kind == ELocationKind::House) { BeaGive(World, L, World.Eco.Hay, BeaIsWinter(SimCalendar::ToDate(World.Now).Month) ? WinterFodderKg(World, L.Id) : 0); } }
	BeaMeasureCommons(World);
}

// =====================================================================
//  Chaque nuit
// =====================================================================
void AnimalVillageDay(FSimWorld& World, const FSimDate& Date)
{
	if (!AnimalsOn(World)) { return; }
	if (World.Commons.Year < 0) { SeedAnimals(World); }        // une vieille sauvegarde
	if (Date.DayOfMonth != 1) { return; }

	// Une maison vide : les grosses betes adultes sont parties avec le stock (EmptyDeadHomes), les jeunes les suivent.
	for (FSimAnimal& A : World.Animals)
	{
		const FSimLocation* L = A.State == (uint8)EBeastState::Young ? FindLocation(World, A.Home) : nullptr;
		if (L && L->Kind == ELocationKind::House && L->Mouths == 0) { A.Home = World.Eco.Hall; }
	}
	World.Flocks.RemoveAll([&](const FSimFlock& F) { const FSimLocation* L = FindLocation(World, F.Home); return !L || L->Mouths == 0; });
	RebuildHerds(World);

	BeaAge(World, Date.Month);
	if (Date.Month == 3) { BeaSpring(World); }
	if (Date.Month == 5) { BeaMeasureCommons(World); }
	if (Date.Month == 10) { BeaAutumn(World); RebuildHerds(World); }
	if (BeaIsWinter(Date.Month)) { BeaFeed(World); } else { BeaPasture(World); }
	BeaProducts(World, Date.Month);
	RebuildHerds(World);

	// Le sel : personne n'en fait au village. PROVISOIRE, voir FAnimalRules::SaltCarried.
	if (FSimLocation* Hall = JourneysOn(World) ? nullptr : SimStock::Find(World, World.Eco.Hall))   // phase 10D : les marchands l'apportent
	{
		SimStock::Produce(World, *Hall, World.Eco.Salt, World.MouthsTotal * World.Beasts.SaltCarried / 100 + 1 - SimStock::Count(*Hall, World.Eco.Salt));
	}
}

FIntPoint AnimalPosition(const FSimWorld& World, const FSimAnimal& Animal)
{
	const FSimLocation* Home = FindLocation(World, Animal.Home);
	if (!Home) { return FIntPoint::ZeroValue; }
	const FIntPoint At(Home->PositionMeters.X, Home->PositionMeters.Y);
	const FSimDate Date = SimCalendar::ToDate(World.Now);
	if (BeaIsWinter(Date.Month) || Date.Hour < 6 || Date.Hour >= 20) { return At; }
	const FSimParcel* P = FindParcel(World, Animal.Home);
	const FIntPoint Pasture = P ? P->CenterMeters() : At;
	return Pasture + FIntPoint(BeaDraw(World, 30, Animal.Id, Date.Hour, 60) - 30, BeaDraw(World, 31, Animal.Id, Date.Hour, 60) - 30);
}

// =====================================================================
//  Controle, bilan, sauvegarde
// =====================================================================
bool ValidateAnimals(const FSimWorld& World, FString& OutError)
{
	if (!AnimalsOn(World) || World.Commons.Year < 0) { return true; }
	TMap<uint64, int32> Cards;
	uint32 Last = 0;
	for (const FSimAnimal& A : World.Animals)
	{
		if (A.Id <= Last || A.Id > World.NextAnimalId || A.Species >= World.Beasts.Species.Num() || !FindLocation(World, A.Home))
		{
			OutError = FString::Printf(TEXT("Bete %u : numero hors d'ordre, espece ou maison inconnue"), A.Id);
			return false;
		}
		Last = A.Id;
		if (A.State == (uint8)EBeastState::Adult) { ++Cards.FindOrAdd(BeaFlockKey(A.Home, A.Species)); }
	}
	for (const FSimLocation& L : World.Locations)
	{
		for (int32 s = 0; s < World.Eco.BeastGood.Num(); ++s)
		{
			if (!World.Eco.BeastGood[s].IsValid()) { continue; }
			const int32 Have = Cards.FindRef(BeaFlockKey(L.Id, s)), Stock = SimStock::Count(L, World.Eco.BeastGood[s]);
			if (Have != Stock)
			{
				OutError = FString::Printf(TEXT("Betes : lieu %u, espece %d, %d fiches mais %d en stock"), L.Id.Value, s, Have, Stock);
				return false;
			}
		}
	}
	for (int32 i = 1; i < World.Flocks.Num(); ++i)
	{
		if (BeaKeyOf(World.Flocks[i - 1]) >= BeaKeyOf(World.Flocks[i])) { OutError = TEXT("Troupeaux hors d'ordre"); return false; }
	}
	return true;
}

FString DescribeAnimals(const FSimWorld& World)
{
	if (!AnimalsOn(World)) { return TEXT("Betes : coupees"); }
	const FAnimalStats& S = World.AnimalStats;
	FString T = TEXT("Betes :");
	for (int32 s = 0; s < World.Beasts.Species.Num(); ++s)
	{
		int32 Adults = 0, Young = 0;
		for (const FSimAnimal& A : World.Animals)
		{
			if (A.Species != s) { continue; }
			if (A.State == (uint8)EBeastState::Adult) { ++Adults; } else { ++Young; }
		}
		for (const FSimFlock& F : World.Flocks) { if (F.Species == s) { Adults += F.Adults; Young += F.Young; } }
		T += FString::Printf(TEXT(" %s %d et %d jeunes ;"), *World.Beasts.Species[s].Name.ToString(), Adults, Young);
	}
	T += FString::Printf(TEXT(" naissances %d, vieillesse %d, faim %d, epidemie %d, abattues %d ; petites : abattues %d, faim %d"),
		S.Births, S.OldAge, S.Starved, S.Plague, S.Culled, S.FlockCulled, S.FlockStarved);
	T += FString::Printf(TEXT("\nFourrage : communaux %d ha, charge %d (pire %d) pour mille ; foin fauche %lld t, mange %lld t, manque %lld t ; %d foyers-mois a court ; %d paris"),
		World.Commons.AreaHa, World.Commons.LoadPerMille, S.WorstLoad, (long long)(S.HayCutKg / 1000), (long long)(S.FodderEatenKg / 1000), (long long)(S.MissingKg / 1000), S.ShortHomes, S.Bets);
	if (S.StoryDead > 0)
	{
		T += FString::Printf(TEXT("\nHistoire : le foyer %u a parie le jour %d avec %d kg de fourrage pour %d ; %d grosses betes mortes de faim"),
			S.StoryHome.Value, S.StoryDay, S.StoryHave, S.StoryNeed, S.StoryDead);
	}
	return T;
}

FArchive& operator<<(FArchive& Ar, FSimAnimal& A) { return Ar << A.Id << A.Home << A.BirthDay << A.Species << A.Sex << A.Health << A.State; }
FArchive& operator<<(FArchive& Ar, FSimFlock& F) { return Ar << F.Home << F.Adults << F.Young << F.Species << F.Health << F.Carry; }
FArchive& operator<<(FArchive& Ar, FSimCommons& C) { return Ar << C.AreaHa << C.HayLeftKg << C.LoadPerMille << C.Year; }
