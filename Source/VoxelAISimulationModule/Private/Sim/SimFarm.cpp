#include "Sim/SimFarm.h"
#include "Sim/SimWorld.h"
#include "Sim/SimTenure.h"
#include "Sim/SimCraft.h"
#include "Sim/SimAnimals.h"
#include "Sim/SimBond.h"
#include "Sim/SimArchive.h"
#include "Sim/SimCalendar.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

// =====================================================================
//  Outils prives. Noms prefixes "Farm" : uniques dans le build unity.
// =====================================================================
namespace
{
	constexpr int32 FarmOne = 1000;

	int32 FarmDayOfYear(FSimTime Now) { return (int32)((Now / SimTime::Day) % SimCalendar::DaysPerYear); }
	bool  FarmInWindow(const FFarmStageRule& Rule, int32 Day) { return Day >= Rule.Begin && Day <= Rule.End; }   // le repos, a cheval sur l'an, n'est jamais « dans ses dates »
	bool  FarmIsGrowth(EFarmStep Step) { return Step == EFarmStep::Weed || Step == EFarmStep::Harvest || Step == EFarmStep::Glean; }

	// De « Bas » a 1000 selon la part faite : un travail bacle a moitie ne ruine pas la moitie de la recolte.
	int32 FarmPartial(int32 Low, int32 Done) { return Low + (FarmOne - Low) * Done / FarmOne; }

	// La part de la recolte encore debout apres tous les accidents.
	int32 FarmStanding(const FSimSole& S)
	{
		int64 Left = FarmOne;
		for (const uint16 L : S.Loss) { Left = Left * (FarmOne - L) / FarmOne; }
		return (int32)Left;
	}

	// Ajoute une perte : 30 % puis 30 % font 51 %, jamais plus de 100 %.
	void FarmAddLoss(FSimWorld& World, FSimParcel& P, int32 SoleIndex, FSimSole& S, ECropLoss Cause, int32 PerMille)
	{
		if (PerMille <= 0) { return; }
		const int32 Before = SoleYieldKg(World.Farm, P, SoleIndex);
		const int32 StandingBefore = FarmStanding(S);
		uint16& L = S.Loss[(int32)Cause];
		L = (uint16)(L + (FarmOne - L) * FMath::Min(PerMille, FarmOne) / FarmOne);
		// Un choc : la sole vient de perdre plus que le seuil. Le foyer reconsiderera sa terre au prochain jour du village.
		const int32 Shock = FarmOne - World.Tenure.ShockLossPerMille;
		if (StandingBefore > Shock && FarmStanding(S) <= Shock) { P.Flags |= ParcelFlag::Shaken; }
		// Gel, secheresse ou grele lui prennent une bonne part : une mauvaise annee de plus dans ses souvenirs. La crue est a part.
		const int32 Bad = FarmOne - World.Tenure.BadYearFromPerMille;
		if (Cause != ECropLoss::Flood && StandingBefore > Bad && FarmStanding(S) <= Bad) { BeliefBadYearSeen(World, P.Home); }
		const int32 Uncut = World.Farm.Year[S.Stage].Step == EFarmStep::Harvest ? FarmOne - S.Done : FarmOne;   // ce qui est rentre est a l'abri
		CurrentFarmYear(World).LostKg[(int32)Cause] += (Before - SoleYieldKg(World.Farm, P, SoleIndex)) * Uncut / FarmOne;
	}

	int32 FarmTeams(const FSimWorld& World, const FSimLocation* Home) { return Home ? SimStock::Count(*Home, World.Eco.Team) : 0; }

	// Vitesse d'un travail, en pour mille : chaque outil qui manque ralentit. L'outil peut etre au champ, chez le maitre du champ,
	// ou chez celui qui vient aider.
	int32 FarmSpeed(const FSimWorld& World, FRecipeIndex Recipe, const FSimLocation* const (&Where)[3])
	{
		int64 Speed = FarmOne;
		for (const FSimToolNeed& Tool : World.Catalog->Recipe(Recipe).Tools)
		{
			bool bFound = false;
			for (const FSimLocation* L : Where) { bFound |= L && SimStock::FindTool(World, *L, Tool.TagBit) != INDEX_NONE; }
			if (!bFound) { Speed = Speed * World.Farm.MissingToolPerMille / FarmOne; }
		}
		return FMath::Max(1, (int32)Speed);
	}

	// Ce que le foyer peut semer ici : la culture prevue, sinon l'autre de la meme saison s'il n'a plus que celle-la.
	ECrop FarmSeedCrop(const FSimWorld& World, const FSimParcel& P, const FSimSole& S, const FSimLocation& Home)
	{
		if (S.Done > 0 && S.Crop != ECrop::None)               // semis commence : on finit avec le meme grain
		{
			return SimStock::Count(Home, World.Eco.Crop[(int32)S.Crop]) > 0 ? S.Crop : ECrop::None;
		}
		const bool bWinter = World.Farm.Year[S.Stage].bWinter;
		const ECrop Planned = bWinter ? P.WinterCrop : P.SpringCrop;
		if (Planned != ECrop::None && SimStock::Count(Home, World.Eco.Crop[(int32)Planned]) > 0) { return Planned; }
		for (int32 c = 1; c < (int32)ECrop::Count; ++c)
		{
			if (World.Farm.Crops[c].bWinter == bWinter && SimStock::Count(Home, World.Eco.Crop[c]) > 0) { return (ECrop)c; }
		}
		return ECrop::None;
	}

	int32 FarmSeedKg(const FFarmRules& Rules, int32 AreaM2, ECrop Crop, int32 PerMille)
	{
		return (int32)(((int64)AreaM2 * Rules.Crops[(int32)Crop].SeedPerHectare * PerMille + 5000000) / 10000000);   // m2 -> ha, pour mille, arrondi
	}

	// Minutes de travail qui restent sur cette sole (ou sur toute la terre, pour la preparer), a la vitesse donnee.
	int32 FarmMinutesLeft(const FFarmRules& Rules, const FSimParcel& P, int32 Sole, EFarmStep Step, int32 Speed)
	{
		if (Step == EFarmStep::Clear) { return (int32)FMath::Min<int64>(((int64)P.PrepMinutesLeft * FarmOne + Speed - 1) / Speed, MAX_int32); }
		const FSimSole& S = P.Soles[Sole];
		const int64 Full = Step == EFarmStep::Thresh
			? (int64)S.SheafKg * Rules.Steps[(int32)Step].MinutesPerHectare / 100
			: (int64)SoleAreaM2(P, Sole) * Rules.Steps[(int32)Step].MinutesPerHectare / 10000 * (FarmOne - S.Done) / FarmOne;
		return (int32)FMath::Min<int64>((Full * FarmOne + Speed - 1) / Speed, MAX_int32);
	}

	// Une etape se termine : faite, ou a moitie faite parce que ses dates sont passees. Ce qui suit en depend.
	// On passe TOUJOURS a l'etape suivante, meme si rien n'a ete seme : la sole garde son tour, et les trois soles restent decalees d'un an.
	void FarmFinishStage(FSimWorld& World, FSimParcel& P, int32 SoleIndex)
	{
		const FFarmRules& Rules = World.Farm;
		FSimSole& S = P.Soles[SoleIndex];
		switch (Rules.Year[S.Stage].Step)
		{
		case EFarmStep::Manure:
		{
			// Fin de la jachere : la terre s'est reposee, et le fumier des betes du foyer s'y ajoute.
			const FSimLocation* ManureHome = FindLocation(World, P.Home);
			const int32 Animals = FMath::Min(ManureHome && AnimalsOn(World) ? ManureBeasts(World, *ManureHome) : FarmTeams(World, ManureHome), Rules.MaxManureAnimals);
			const int32 Manure = (Rules.ManureGain + Animals * Rules.ManureGainPerAnimal) * S.Done / FarmOne;
			S.Soil = (uint16)FMath::Min(FarmOne, S.Soil + (FarmOne - S.Soil) * Rules.RestPerMille / FarmOne + Manure);
			break;
		}
		case EFarmStep::Plough:  S.Care = (uint16)(S.Care * FarmPartial(Rules.UnploughedPerMille, S.Done) / FarmOne); break;
		case EFarmStep::Harrow:  S.Care = (uint16)(S.Care * FarmPartial(Rules.UnharrowedPerMille, S.Done) / FarmOne); break;
		case EFarmStep::Sow:     S.Sown = S.Done; break;
		case EFarmStep::Weed:    S.Care = (uint16)(S.Care * FarmPartial(Rules.UnweededPerMille, S.Done) / FarmOne); break;
		case EFarmStep::Harvest:
			S.Sown = (uint16)(S.Sown * S.Done / FarmOne);          // ce qui n'a pas ete coupe a temps est perdu
			S.Soil = (uint16)FMath::Clamp(S.Soil - S.Soil * Rules.Crops[(int32)S.Crop].SoilUsePerMille / FarmOne * S.Sown / FarmOne, 0, FarmOne);
			break;
		case EFarmStep::Glean:                                     // la sole est nue : tout repart de zero, sauf la force de la terre
			S.Crop = ECrop::None;
			S.Sown = 0;
			S.Care = FarmOne;
			FMemory::Memzero(S.Loss, sizeof(S.Loss));
			break;
		default: break;
		}
		S.Stage = (uint8)((S.Stage + 1) % FFarmRules::NumStages);
		S.Done = 0;
	}

	// Le foyer choisit ses deux cultures de l'annee : ce qui devrait rapporter le plus, au prix d'aujourd'hui.
	void FarmPlanCrops(FSimWorld& World, FSimParcel& P)
	{
		const FFarmRules& Rules = World.Farm;
		const FSimLocation* Home = FindLocation(World, P.Home);
		if (!Home || !World.Eco.IsReady()) { return; }
		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::FarmPlan), P.Home.Value), (uint64)(World.Now / SimTime::Year)));
		const int32 FeedKg = FarmTeams(World, Home) * Rules.FeedKgPerMonth * 5;
		for (const bool bWinter : { true, false })
		{
			ECrop& Habit = bWinter ? P.WinterCrop : P.SpringCrop;
			ECrop Best = Habit;
			int64 BestScore = -1;
			for (int32 c = 1; c < (int32)ECrop::Count; ++c)
			{
				const FCropRule& Crop = Rules.Crops[c];
				const int64 Noise = Rng.RangeInt(950, 1050);       // tire pour chaque culture, meme ecartee : les tirages ne se decalent pas
				if (Crop.bWinter != bWinter) { continue; }
				const int32 Quality = Crop.PoorSoilPerMille + (FarmOne - Crop.PoorSoilPerMille) * P.QualityPerMille / FarmOne;
				const int64 Kg = (int64)SoleAreaM2(P, 0) * ((int64)Crop.YieldPerHectare * Quality / FarmOne - Crop.SeedPerHectare) / 10000;
				const int64 Price = HallPrice(World, World.Eco.Crop[c]);
				int64 Score = FMath::Max<int64>(0, Kg) * Price;
				// L'avoine que ses propres betes mangeront vaut plus que son prix : personne ne lui en vendra peut-etre.
				if ((ECrop)c == ECrop::Oats) { Score += FMath::Min<int64>(FeedKg, FMath::Max<int64>(0, Kg)) * Price * 4; }
				if ((ECrop)c == Habit) { Score += Score * Rules.CropHabitPerMille / FarmOne; }
				Score = Score * Noise / FarmOne;
				if (Score > BestScore) { BestScore = Score; Best = (ECrop)c; }
			}
			Habit = Best;
		}
	}

	// Les betes mangent, vieillissent, naissent. Une bete est un « outil » dont la durabilite est ce qui lui reste a vivre.
	void FarmAnimals(FSimWorld& World, const FSimDate& Date)
	{
		const FGoodIndex Team = World.Eco.Team;
		if (!Team.IsValid()) { return; }
		if (AnimalsOn(World)) { AnimalVillageDay(World, Date); return; }   // phase 10A : des fiches, du foin
		const FFarmRules& Rules = World.Farm;
		const bool bFeed = Date.DayOfMonth == 1 && (Date.Month >= 10 || Date.Month <= 2);
		const bool bBirths = Date.Month == 3 && Date.DayOfMonth == 1;
		const bool bAge = Date.DayOfYear == 0;
		if (!bFeed && !bBirths && !bAge) { return; }
		for (FSimLocation& L : World.Locations)
		{
			const int32 Count = SimStock::Count(L, Team);
			if (Count == 0) { continue; }
			int32 Weaken = bAge ? Count : 0;                       // un an de moins pour chacune
			if (bFeed && L.Kind == ELocationKind::House)
			{
				const int32 Need = Count * Rules.FeedKgPerMonth;
				const int32 Eaten = SimStock::Consume(World, L, World.Eco.Crop[(int32)ECrop::Oats], Need);
				Weaken += (Need - Eaten) / FMath::Max(1, Rules.FeedKgPerMonth);   // une bete mal nourrie vit moins longtemps
			}
			for (int32 i = L.Stock.Num() - 1; i >= 0 && Weaken > 0; --i)       // depuis la fin : Wear peut retirer ou ajouter une ligne
			{
				if (L.Stock[i].GoodIndex != Team) { continue; }
				const int32 Units = FMath::Min(Weaken, L.Stock[i].Quantity);
				SimStock::Wear(World, L, i, 1, Units);
				Weaken -= Units;
			}
			const int32 Left = SimStock::Count(L, Team);
			if (bBirths && L.Kind == ELocationKind::House && Left >= 2 && Left < Rules.BarnAnimals)
			{
				FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Calves), L.Id.Value), (uint64)Date.Year));
				if (Rng.ChancePerMille(Rules.CalvesPerMille * (Left / 2))) { SimStock::Produce(World, L, Team, 1); }
			}
		}
	}

	using FFarmPick = FFarmTask;

	// Preter ses bras et ses boeufs, au prix du grain ce jour-la.
	int64 FarmPloughPay(const FSimWorld& World, int32 Minutes)
	{
		return (int64)World.Farm.PloughPayGramsPerHour * Minutes / 60 * HallPrice(World, World.Eco.Crop[(int32)ECrop::Wheat]) / 1000;
	}

	// Le meilleur travail sur UN champ, pour une personne. HelpPull : ce que l'aide lui rapporterait, en pour mille (0 = le champ est a lui).
	void FarmBestOnParcel(const FSimWorld& World, const FSimParcel& P, const FNpcRecord& R, int32 HelpPull, FFarmPick& Best)
	{
		const FFarmRules& Rules = World.Farm;
		const bool bOwner = HelpPull == 0;
		const FSimLocation* Place = FindLocation(World, P.Place);
		const FSimLocation* Owner = FindLocation(World, P.Home);
		const FSimLocation* Mine = FindLocation(World, R.State.Home);
		if (!Place || !Owner || !Mine || FreePlaces(World, P.Place) <= 0) { return; }
		const int32 Day = FarmDayOfYear(World.Now);
		const FSimLocation* const Where[3] = { Place, Owner, bOwner ? nullptr : Mine };
		const bool bLight = R.GetAgeYears(World.Now) < Rules.MinWorkAge;   // phase 8 : de 7 a 11 ans, glaner seulement

		auto Consider = [&](int32 Sole, EFarmStep Step, int32 DaysLeft, int32 Fixed)
		{
			const FRecipeIndex Recipe = World.Eco.FarmRecipe[(int32)Step];
			if (!Recipe.IsValid() || (bLight && Step != EFarmStep::Glean)) { return; }
			const int32 Left = FarmMinutesLeft(Rules, P, Sole, Step, FarmSpeed(World, Recipe, Where));
			const int32 Session = World.Catalog->Recipe(Recipe).DurationMinutes;
			if (Left <= Place->Occupants * Session) { return; }    // ceux qui y sont deja suffiront
			// Le retard : quelle part des jours restants ce travail prendrait a UNE personne ?
			const int32 Late = (int32)FMath::Min<int64>((int64)Left * FarmOne / ((int64)FMath::Max(1, DaysLeft) * Rules.FullDayMinutes), FarmOne);
			int32 Urgency = Fixed > 0 ? Fixed : FMath::Clamp(Late * Rules.Steps[(int32)Step].StakePerMille / FarmOne, 50, FarmOne);
			if (!bOwner)
			{
				// Aider : il faut que le champ en ait besoin ET que l'aide y gagne.
				const bool bLend = Step == EFarmStep::Plough && FarmTeams(World, Mine) > 0 && FarmTeams(World, Owner) == 0
					&& Owner->Money >= FarmPloughPay(World, Session);
				if (Step != EFarmStep::Glean && !bLend && !(Step == EFarmStep::Harvest && Late >= Rules.HelpUrgency)) { return; }
				Urgency = HelpPull;
			}
			if (Urgency <= Best.Urgency) { return; }
			Best.Place = P.Place;
			Best.Step = Step;
			Best.Recipe = Recipe;
			Best.Minutes = FMath::Clamp(Left, 60, Session);
			Best.Urgency = Urgency;
			Best.bHelp = !bOwner;
			Best.Owner = P.Home;
		};

		if (P.PrepMinutesLeft > 0)
		{
			// Une terre neuve : rien d'autre tant qu'elle n'est pas prete. Seul le foyer qui la tient y travaille.
			if (bOwner) { Consider(0, EFarmStep::Clear, 1, Rules.Steps[(int32)EFarmStep::Clear].StakePerMille); }
			return;
		}
		if (bOwner && !bLight && AnimalsOn(World) && Day >= World.Beasts.HayFirstDay && Day <= World.Beasts.HayLastDay && World.Commons.HayLeftKg > 0)
		{
			// La fenaison. Ce qui manque pour l'hiver, au plus ce qui reste sur pied.
			const FRecipeIndex Recipe = World.Eco.FarmRecipe[(int32)EFarmStep::Hay];
			const int32 Kg = Recipe.IsValid() ? FMath::Min(HayMissingKg(World, *Owner), World.Commons.HayLeftKg) : 0;
			const int32 Session = Kg > 0 ? World.Catalog->Recipe(Recipe).DurationMinutes : 0;
			const int32 Left = Kg > 0 ? (int32)((int64)Kg * World.Beasts.HayMinutesPerHa / World.Beasts.HayPerHa * FarmOne / FMath::Max(1, FarmSpeed(World, Recipe, Where))) : 0;
			if (Left > Place->Occupants * Session && World.Beasts.HayUrgency > Best.Urgency)
			{
				Best.Place = P.Place;
				Best.Step = EFarmStep::Hay;
				Best.Recipe = Recipe;
				Best.Minutes = FMath::Clamp(Left, 60, Session);
				Best.Urgency = World.Beasts.HayUrgency;
				Best.bHelp = false;
				Best.Owner = P.Home;
			}
		}
		for (int32 s = 0; s < FFarmRules::NumSoles; ++s)
		{
			const FSimSole& S = P.Soles[s];
			const FFarmStageRule& Rule = Rules.Year[S.Stage];
			const bool bNothingThere = FarmIsGrowth(Rule.Step) && S.Sown == 0;   // rien n'a leve : rien a desherber ni a couper
			if (FarmInWindow(Rule, Day) && !bNothingThere && !(Rule.Step == EFarmStep::Sow && FarmSeedCrop(World, P, S, *Owner) == ECrop::None))
			{
				Consider(s, Rule.Step, Rule.End - Day + 1, 0);
			}
			if (bOwner && S.SheafKg > 0)
			{
				// Battre n'a pas de date : on s'y met quand le reste est fait, ou quand le grenier est vide.
				Consider(s, EFarmStep::Thresh, 1, CountHomeFood(World, *Owner).DaysLeft < World.Economy.FoodLowDays ? 900 : Rules.Steps[(int32)EFarmStep::Thresh].StakePerMille);
			}
		}
	}

	bool FarmCanWork(const FSimWorld& World, const FNpcRecord& R, int32 MinAge)
	{
		const int32 Age = R.GetAgeYears(World.Now);
		return Age >= MinAge && Age <= World.Farm.MaxWorkAge;
	}
}

// =====================================================================
//  Les champs
// =====================================================================
FIntRect SoleCells(const FSimParcel& Parcel, int32 Sole)
{
	// Trois bandes : de l'ouest a l'est (bandes nord-sud), ou du sud au nord sur une pente nord-sud. Un champ de 5 colonnes : 1, 2 et 2.
	const bool bRows = Parcel.HasFlag(ParcelFlag::RowSoles);
	const int32 Side = bRows ? Parcel.SizeY : Parcel.SizeX;
	const int32 Begin = Side * Sole / FFarmRules::NumSoles;
	const int32 End = Side * (Sole + 1) / FFarmRules::NumSoles;
	return bRows
		? FIntRect(Parcel.CellX, Parcel.CellY + Begin, Parcel.CellX + Parcel.SizeX, Parcel.CellY + End)
		: FIntRect(Parcel.CellX + Begin, Parcel.CellY, Parcel.CellX + End, Parcel.CellY + Parcel.SizeY);
}

int32 SoleAreaM2(const FSimParcel& Parcel, int32 Sole)
{
	return SoleCells(Parcel, Sole).Area() * SimLand::CellAreaM2;
}

void InitParcelSoles(const FSimWorld& World, FSimParcel& Parcel, bool bAlreadyFarmed)
{
	const FFarmRules& Rules = World.Farm;
	const int32 Day = FarmDayOfYear(World.Now);
	// Ou en est chacune des trois soles un 1er janvier : le ble d'hiver leve, la terre du printemps attend, la jachere se repose.
	constexpr int32 First[FFarmRules::NumSoles] = { 4, FFarmRules::FirstSpringStage, FFarmRules::NumStages - 1 };
	constexpr int32 Steps[FFarmRules::NumSoles] = { 3, 6, 5 };     // etapes a venir dans l'annee
	if (Parcel.WinterCrop == ECrop::None) { Parcel.WinterCrop = ECrop::Wheat; }
	if (Parcel.SpringCrop == ECrop::None) { Parcel.SpringCrop = ECrop::Oats; }

	for (int32 s = 0; s < FFarmRules::NumSoles; ++s)
	{
		FSimSole& S = Parcel.Soles[s];
		const uint16 Quality = S.QualityPerMille;                  // derive, deja calcule
		S = FSimSole();
		S.QualityPerMille = Quality;
		S.Soil = (uint16)(bAlreadyFarmed ? Rules.StartSoilPerMille : FarmOne);   // une terre neuve n'est pas fatiguee
		int32 Stage = First[s];
		for (int32 k = 0; k < Steps[s] && Day > Rules.Year[Stage].End; ++k) { Stage = (Stage + 1) % FFarmRules::NumStages; }
		S.Stage = (uint8)Stage;
		const FFarmStageRule& Rule = Rules.Year[Stage];
		if (bAlreadyFarmed && FarmIsGrowth(Rule.Step))         // une friche : l'etape est la, mais rien n'a ete seme
		{
			S.Sown = FarmOne;
			S.Crop = Rule.bWinter ? Parcel.WinterCrop : Parcel.SpringCrop;
		}
		// Le travail deja fait a cette date, si le foyer a travaille a un rythme regulier.
		if (bAlreadyFarmed && FarmInWindow(Rule, Day)) { S.Done = (uint16)((Day - Rule.Begin) * FarmOne / (Rule.End - Rule.Begin + 1)); }
		if (Rule.Step == EFarmStep::Sow && S.Done > 0) { S.Crop = Rule.bWinter ? Parcel.WinterCrop : Parcel.SpringCrop; }
	}
}

int32 SoleYieldKg(const FFarmRules& Rules, const FSimParcel& Parcel, int32 Sole)
{
	const FSimSole& S = Parcel.Soles[Sole];
	if (S.Crop == ECrop::None || S.Sown == 0) { return 0; }
	const FCropRule& Crop = Rules.Crops[(int32)S.Crop];
	const int32 Quality = Crop.PoorSoilPerMille + (FarmOne - Crop.PoorSoilPerMille) * S.QualityPerMille / FarmOne;
	// Un produit de parts : surface x rendement, puis sol, force de la terre, part semee, soin, ce que les accidents ont laisse.
	// On divise a chaque pas : au plus 1e10, loin de 2^63.
	int64 Grams = (int64)SoleAreaM2(Parcel, Sole) * Crop.YieldPerHectare / 10;
	for (const int32 Part : { Quality, (int32)S.Soil, (int32)S.Sown, (int32)S.Care, FarmStanding(S) }) { Grams = Grams * Part / FarmOne; }
	return (int32)(Grams / 1000);
}

int32 SeedReserveKg(const FSimWorld& World, const FSimParcel& Parcel, ECrop Crop, bool bOnlySoon)
{
	const FFarmRules& Rules = World.Farm;
	const bool bWinter = Rules.Crops[(int32)Crop].bWinter;
	const int32 First = bWinter ? 0 : FFarmRules::FirstSpringStage;   // premiere etape de la saison, et celle du semis
	const int32 SowStage = First + (bWinter ? 3 : 2);
	const FFarmStageRule& Sow = Rules.Year[SowStage];
	const int32 Day = FarmDayOfYear(World.Now);
	const int32 Wait = FarmInWindow(Sow, Day) ? 0 : (Sow.Begin - Day + SimCalendar::DaysPerYear) % SimCalendar::DaysPerYear;
	if (Wait > (bOnlySoon ? Rules.SeedBuyDays : (bWinter ? Rules.SeedWinterDays : Rules.SeedSpringDays))) { return 0; }

	int32 Kg = 0;
	for (int32 s = 0; s < FFarmRules::NumSoles; ++s)
	{
		const FSimSole& S = Parcel.Soles[s];
		if (S.Stage < First || S.Stage > SowStage) { continue; }       // cette sole ne sera pas semee a cette saison
		const bool bStarted = S.Stage == SowStage && S.Done > 0 && S.Crop != ECrop::None;
		const ECrop Planned = bStarted ? S.Crop : (bWinter ? Parcel.WinterCrop : Parcel.SpringCrop);
		if (Planned == Crop) { Kg += FarmSeedKg(Rules, SoleAreaM2(Parcel, s), Crop, S.Stage == SowStage ? FarmOne - S.Done : FarmOne); }
	}
	return Kg;
}

int32 FeedReserveKg(const FSimWorld& World, const FSimLocation& Home)
{
	const int32 Animals = AnimalsOn(World) ? 0 : FarmTeams(World, &Home);   // phase 10A : du foin et de la paille
	if (Animals == 0) { return 0; }
	// Repas d'hiver encore a venir : le 1er de novembre, decembre, janvier, fevrier, mars. Reserve constituee des la moisson.
	const int32 Month = SimCalendar::ToDate(World.Now).Month;
	const int32 Meals = Month >= 7 && Month <= 9 ? 5 : (Month >= 10 ? 14 - Month : (Month <= 2 ? 2 - Month : 0));
	return Animals * Meals * World.Farm.FeedKgPerMonth;
}

int32 FieldGrainKg(const FSimWorld& World, const FSimParcel& Parcel)
{
	int32 Kg = 0;
	for (const FSimSole& S : Parcel.Soles) { Kg += S.SheafKg; }
	if (const FSimLocation* Place = FindLocation(World, Parcel.Place))
	{
		for (int32 c = 1; c < (int32)ECrop::Count; ++c) { Kg += SimStock::Count(*Place, World.Eco.Crop[c]); }
	}
	return Kg;
}

int32 DaysToNewGrain(const FFarmRules& Rules, FSimTime Now)
{
	return (Rules.FirstGrainDay - FarmDayOfYear(Now) + SimCalendar::DaysPerYear) % SimCalendar::DaysPerYear;
}

// =====================================================================
//  Le travail
// =====================================================================
int32 FarmSoleFor(const FSimWorld& World, const FSimParcel& Parcel, EFarmStep Step, int32 DayOfYear)
{
	// Parmi les soles ou ce travail existe, celle dont la date limite est la plus proche. En aout, le ble avant l'avoine.
	int32 Sole = INDEX_NONE;
	int32 Deadline = MAX_int32;
	for (int32 s = 0; s < FFarmRules::NumSoles; ++s)
	{
		const FFarmStageRule& Rule = World.Farm.Year[Parcel.Soles[s].Stage];
		const bool bMatch = Step == EFarmStep::Thresh ? Parcel.Soles[s].SheafKg > 0
			: (Rule.Step == Step && FarmInWindow(Rule, DayOfYear) && (Parcel.Soles[s].Sown > 0 || !FarmIsGrowth(Step)));
		const int32 Limit = Step == EFarmStep::Thresh ? 0 : Rule.End;
		if (bMatch && Limit < Deadline) { Sole = s; Deadline = Limit; }
	}
	return Sole;
}

int32 FarmWorkRatePerMinute(const FSimWorld& World, const FNpcRecord& Record, FRecipeIndex Recipe, const FSimParcel& Parcel, int32 Sole, EFarmStep Step)
{
	if (Step == EFarmStep::Thresh || Step == EFarmStep::Clear || Sole < 0 || Sole >= FFarmRules::NumSoles || !World.Catalog.IsValid()) { return 0; }
	// Les memes lieux que ApplyFarmWork : le champ, la maison du foyer, et celle de l'aide s'il vient d'ailleurs.
	const bool bOwner = Parcel.Home == Record.State.Home || IsHiredBy(World, Record.Identity.Id, Parcel.Home);   // paye a la journee : les outils du patron, comme la-bas
	const FSimLocation* const Look[3] = { FindLocation(World, Parcel.Place), FindLocation(World, Parcel.Home),
		bOwner ? nullptr : FindLocation(World, Record.State.Home) };
	const int64 Full = FMath::Max<int64>(1, (int64)SoleAreaM2(Parcel, Sole) * World.Farm.Steps[(int32)Step].MinutesPerHectare / 10000);
	// ApplyFarmWork : Part (pour mille) = Minutes x Vitesse / Full. Ici en millioniemes : mille fois plus fin.
	return (int32)FMath::Min<int64>((int64)FarmSpeed(World, Recipe, Look) * FamilyWorkPerMille(World, Record) / Full, MAX_int32);   // phase 8 : age, garde, maladie
}

int64 FarmSowableMillionths(const FSimWorld& World, const FSimParcel& Parcel, int32 Sole)
{
	const FSimLocation* Owner = FindLocation(World, Parcel.Home);
	if (!Owner || Sole < 0 || Sole >= FFarmRules::NumSoles) { return 0; }
	const ECrop Crop = FarmSeedCrop(World, Parcel, Parcel.Soles[Sole], *Owner);
	if (Crop == ECrop::None) { return 0; }
	// Toute la sole demande Surface x SeedPerHectare / 10 000 kg (FarmSeedKg) : le stock en couvre cette part.
	const int64 Need = (int64)SoleAreaM2(Parcel, Sole) * World.Farm.Crops[(int32)Crop].SeedPerHectare;
	const int64 Stock = SimStock::Count(*Owner, World.Eco.Crop[(int32)Crop]);
	return Need <= 0 ? 1000000 : FMath::Min<int64>(Stock * 10000 * 1000000 / Need, 1000000);
}

bool FindFarmStep(const FSimWorld& World, FRecipeIndex Recipe, EFarmStep& OutStep)
{
	for (int32 s = 0; s < (int32)EFarmStep::Count; ++s)
	{
		if (Recipe.IsValid() && World.Eco.FarmRecipe[s] == Recipe) { OutStep = (EFarmStep)s; return true; }
	}
	return false;
}

int64 FarmDayWorth(const FSimWorld& World, const FSimParcel& P, int32 Hands, int32& Late, int32& Need)
{
	const FFarmRules& Rules = World.Farm;
	Late = Need = 0;
	int64 BestWorth = 0;
	const FSimLocation* Place = FindLocation(World, P.Place);
	const FSimLocation* Owner = FindLocation(World, P.Home);
	if (!Place || !Owner || P.PrepMinutesLeft > 0) { return 0; }
	const FSimLocation* const Where[3] = { Place, Owner, nullptr };
	const int32 Day = FarmDayOfYear(World.Now);
	for (int32 s = 0; s < FFarmRules::NumSoles; ++s)
	{
		const FSimSole& S = P.Soles[s];
		const FFarmStageRule& Rule = Rules.Year[S.Stage];
		const FRecipeIndex Recipe = World.Eco.FarmRecipe[(int32)Rule.Step];
		const int32 PerHa = Rules.Steps[(int32)Rule.Step].MinutesPerHectare;
		if (!Recipe.IsValid() || PerHa <= 0 || Rule.Step == EFarmStep::Glean || !FarmInWindow(Rule, Day) || (FarmIsGrowth(Rule.Step) && S.Sown == 0)) { continue; }
		const int32 Left = FarmMinutesLeft(Rules, P, s, Rule.Step, FarmSpeed(World, Recipe, Where));
		// Mur, le ble tombe et l'orage menace : on compte dix jours, pas toute la saison.
		const int64 Can = (int64)FMath::Clamp(Rule.End - Day + 1, 1, Rule.Step == EFarmStep::Harvest ? World.Hire.RipeDays : 366) * Rules.FullDayMinutes;
		const int32 L = (int32)FMath::Min<int64>((int64)Left * FarmOne / (Can * FMath::Max(1, Hands)), 4 * FarmOne);
		const ECrop Crop = S.Crop != ECrop::None && S.Sown > 0 ? S.Crop : Rule.bWinter ? P.WinterCrop : P.SpringCrop;
		if (Crop == ECrop::None) { continue; }
		const int64 KgPerHa = S.Sown > 0 ? (int64)SoleYieldKg(Rules, P, s) * 10000 / FMath::Max(1, SoleAreaM2(P, s)) : (int64)Rules.Crops[(int32)Crop].YieldPerHectare * S.QualityPerMille / FarmOne * S.Soil / FarmOne;
		const int64 Worth = KgPerHa * Rules.FullDayMinutes / PerHa * GoingPrice(World, World.Eco.Crop[(int32)Crop]) * Rules.Steps[(int32)Rule.Step].StakePerMille / FarmOne
			* (FarmOne - World.Tenure.RentPerMille - TitheRate(World)) / FarmOne;
		if (Worth * L <= BestWorth * Late) { continue; }
		BestWorth = Worth;
		Late = L;
		Need = (int32)((Left + Can - 1) / Can) - Hands;
	}
	return BestWorth;
}

FFarmTask FindFarmTask(const FSimWorld& World, const FNpcRecord& Record)
{
	FFarmPick Best;
	// Phase 10B : embauche, il va d'abord la ou on le paie.
	if (const FSimHire* Hire = FindHire(World, Record.Identity.Id))
	{
		const FNpcRecord* Boss = World.FindNpc(Hire->Boss);
		const FSimParcel* Field = Boss && Boss->State.bAlive ? FindParcel(World, Boss->State.Home) : nullptr;
		if (Field && FarmCanWork(World, Record, World.Farm.MinWorkAge))
		{
			FarmBestOnParcel(World, *Field, Record, 0, Best);
			if (Best.Place.IsValid() && Best.Step != EFarmStep::Glean) { Best.Urgency = FMath::Max(Best.Urgency, 700); return Best; }
			Best = FFarmPick();
		}
	}
	const FSimLocation* Home = FindLocation(World, Record.State.Home);
	if (!World.Eco.IsReady() || !Home || World.Parcels.Num() == 0
		|| (!FarmCanWork(World, Record, World.Farm.MinWorkAge) && !IsLightWorker(World, Record))) { return Best; }

	// Chez soi : tout le foyer, quel que soit son metier.
	if (const FSimParcel* Own = FindParcel(World, Record.State.Home)) { FarmBestOnParcel(World, *Own, Record, 0, Best); }
	if (Best.Urgency >= World.Farm.HelpUrgency || !FarmCanWork(World, Record, World.Farm.HelpMinAge)) { return Best; }
	// L'aide se paie en grain : elle attire d'autant plus que le grenier de la maison est vide.
	const int32 High = FMath::Max(1, World.Economy.FoodHighDays);
	const int32 HelpPull = 150 + 700 * FMath::Clamp(High - CountHomeFood(World, *Home).DaysLeft, 0, High) / High;
	if (HelpPull <= Best.Urgency) { return Best; }

	// Chez un voisin : quelques champs seulement, en partant d'un endroit qui change chaque jour. Le cout ne grandit pas avec le village.
	const int32 N = World.Parcels.Num();
	const uint64 Start = SimSeed::Combine(Record.Identity.Id.Value, (uint64)(World.Now / SimTime::Day));
	for (int32 k = 0; k < FMath::Min(N, World.Farm.HelpSamples); ++k)
	{
		const FSimParcel& P = World.Parcels[(int32)((Start + (uint64)k) % (uint64)N)];
		if (P.Home != Record.State.Home) { FarmBestOnParcel(World, P, Record, HelpPull, Best); }
	}
	return Best;
}

bool ApplyFarmWork(FSimWorld& World, const FNpcRecord& Record, FRecipeIndex Recipe, int32 Minutes)
{
	EFarmStep Step;
	const FSimParcel* Found = FindParcel(World, Record.State.Activity.Location);
	if (!Found || !World.Catalog.IsValid() || !FindFarmStep(World, Recipe, Step)) { return false; }
	const FFarmRules& Rules = World.Farm;
	FSimParcel& P = World.Parcels[(int32)(Found - World.Parcels.GetData())];
	FSimLocation* Place = SimStock::Find(World, P.Place);
	FSimLocation* Owner = SimStock::Find(World, P.Home);
	FSimLocation* Mine = SimStock::Find(World, Record.State.Home);
	if (!Place || !Owner || !Mine) { return false; }
	const bool bHired = P.Home != Record.State.Home && IsHiredBy(World, Record.Identity.Id, P.Home);
	const bool bOwner = P.Home == Record.State.Home || bHired;   // paye a la journee : la gerbe reste au patron
	if (bHired) { HireWorked(World, Record.Identity.Id); }
	const int32 Day = FarmDayOfYear(World.Now);
	FSimLocation* const Where[3] = { Place, Owner, bOwner ? nullptr : Mine };
	const FSimLocation* const Look[3] = { Where[0], Where[1], Where[2] };
	auto WearTools = [&World, &Recipe, &Where]()
	{
		for (const FSimToolNeed& Tool : World.Catalog->Recipe(Recipe).Tools)
		{
			for (FSimLocation* L : Where)
			{
				const int32 Line = L ? SimStock::FindTool(World, *L, Tool.TagBit) : INDEX_NONE;
				if (Line != INDEX_NONE) { SimStock::Wear(World, *L, Line, Tool.WearPerUse); break; }   // un seul outil s'use
			}
		}
	};

	if (Step == EFarmStep::Clear)
	{
		// Preparer la terre : la seance retire ses minutes utiles du travail qui reste. Un bois abattu donne du bois, au champ.
		if (!bOwner || P.PrepMinutesLeft <= 0) { return false; }
		const int32 Before = P.PrepMinutesLeft;
		const int64 Useful = FMath::Max<int64>(1, (int64)Minutes * FarmSpeed(World, Recipe, Look) / FarmOne);
		P.PrepMinutesLeft = (int32)FMath::Max<int64>(0, Before - Useful);
		if (P.HasFlag(ParcelFlag::Clearing) && World.Eco.Wood.IsValid())
		{
			// Le bois vient au rythme du travail. Difference de deux arrondis : la somme des seances ne perd rien en route.
			const int64 Wood = (int64)Before * World.Tenure.ForestWoodPerHa / FMath::Max(1, World.Tenure.ForestMinutesPerHa)
				- (int64)P.PrepMinutesLeft * World.Tenure.ForestWoodPerHa / FMath::Max(1, World.Tenure.ForestMinutesPerHa);
			if (Wood > 0) { SimStock::Produce(World, *Place, World.Eco.Wood, (int32)Wood); }
		}
		WearTools();
		if (P.PrepMinutesLeft <= 0) { FinishLandPrep(World, (int32)(&P - World.Parcels.GetData())); }
		return true;
	}

	if (Step == EFarmStep::Hay)
	{
		if (!bOwner || !AnimalsOn(World)) { return false; }
		const int64 Useful = (int64)Minutes * FarmSpeed(World, Recipe, Look) / FarmOne;
		const int32 Kg = (int32)FMath::Min<int64>(World.Commons.HayLeftKg, Useful * World.Beasts.HayPerHa / FMath::Max(1, World.Beasts.HayMinutesPerHa));
		if (Kg <= 0) { return false; }
		World.Commons.HayLeftKg -= Kg;
		World.AnimalStats.HayCutKg += Kg;
		SimStock::Produce(World, *Owner, World.Eco.Hay, Kg);
		WearTools();
		return true;
	}

	const int32 Sole = FarmSoleFor(World, P, Step, Day);
	if (Sole == INDEX_NONE) { return false; }                  // fini par un autre pendant ce temps
	FSimSole& S = P.Soles[Sole];
	FSimFarmYear& Stats = CurrentFarmYear(World);
	const int64 Useful = (int64)Minutes * FarmSpeed(World, Recipe, Look) / FarmOne;

	if (Step == EFarmStep::Thresh)
	{
		const int32 Kg = (int32)FMath::Min<int64>(S.SheafKg, FMath::Max<int64>(1, Useful * 100 / Rules.Steps[(int32)Step].MinutesPerHectare));
		S.SheafKg = (uint16)(S.SheafKg - Kg);
		SimStock::Produce(World, *Place, World.Eco.Crop[(int32)S.SheafCrop], Kg);
		if (AnimalsOn(World)) { SimStock::Produce(World, *Owner, World.Eco.Straw, Kg * World.Beasts.StrawPerMilleGrain / FarmOne); }
	}
	else
	{
		const int64 Full = FMath::Max<int64>(1, (int64)SoleAreaM2(P, Sole) * Rules.Steps[(int32)Step].MinutesPerHectare / 10000);
		int32 Part = (int32)FMath::Clamp<int64>(Useful * FarmOne / Full, 1, FarmOne - S.Done);
		const int32 Yield = SoleYieldKg(Rules, P, Sole);

		if (Step == EFarmStep::Sow)
		{
			const ECrop Crop = FarmSeedCrop(World, P, S, *Owner);
			if (Crop == ECrop::None) { return false; }
			const int32 Wanted = FMath::Max(1, FarmSeedKg(Rules, SoleAreaM2(P, Sole), Crop, Part));
			const int32 Taken = SimStock::Consume(World, *Owner, World.Eco.Crop[(int32)Crop], Wanted);
			Part = Part * Taken / Wanted;                          // moins de semences, moins de terre semee
			S.Crop = Crop;
			Stats.SeedKg += Taken;
		}
		else if (Step == EFarmStep::Harvest)
		{
			const int32 Cut = Yield * Part / FarmOne;
			const int32 Wage = bOwner ? 0 : Cut * Rules.HelpGrainPerMille / FarmOne;
			SimStock::Produce(World, *Mine, World.Eco.Crop[(int32)S.Crop], Wage);   // sa part, qu'il bat lui-meme le soir
			// La gerbe du seigneur : le champart part a sa grange (la halle) le jour meme. Ses gens viennent la prendre au champ.
			const int32 Rent = IsOnStrike(World, P.Home) ? 0 : (Cut - Wage) * World.Tenure.RentPerMille / FarmOne;   // phase 11C : la greve
			LordRent(World, World.Eco.Crop[(int32)S.Crop], Rent);     // phase 10C : elle attend au champ qu'on la porte
			Stats.RentKg += Rent;
			const int32 Tithe = (Cut - Wage) * TitheRate(World) / FarmOne;   // phase 11A : au lieu sacre, le jour meme
			PayTithe(World, World.Eco.Crop[(int32)S.Crop], Tithe);
			if (S.SheafKg > 0 && S.SheafCrop != S.Crop) { S.SheafKg = 0; }          // de vieilles gerbes d'un autre grain : les souris les ont eues
			S.SheafCrop = S.Crop;
			S.SheafKg = (uint16)FMath::Min<int32>(S.SheafKg + Cut - Wage - Rent - Tithe, MAX_uint16);
			P.YearHarvest = (uint16)FMath::Min<int32>(P.YearHarvest + Cut, MAX_uint16);
			Stats.HarvestKg += Cut;
		}
		else if (Step == EFarmStep::Glean)
		{
			SimStock::Produce(World, bHired ? *Owner : *Mine, World.Eco.Crop[(int32)S.Crop], Yield * Rules.GleanPerMille / FarmOne * Part / FarmOne);
		}
		else if (Step == EFarmStep::Plough && !bOwner)
		{
			PayMoney(*Owner, *Mine, FMath::Clamp<int64>(Owner->Money, 0, FarmPloughPay(World, Minutes)));
		}
		S.Done = (uint16)(S.Done + Part);
	}
	Stats.HelpSessions += bOwner ? 0 : 1;
	if (!bOwner && Step == EFarmStep::Harvest) { BeliefHelpAtHarvest(World, Record.Identity.Id, P.Home); }   // on parle en moissonnant
	WearTools();
	if (Step != EFarmStep::Thresh && S.Done >= FarmOne) { FarmFinishStage(World, P, Sole); }
	return true;
}

// =====================================================================
//  Le jour du village
// =====================================================================
FSimFarmYear& CurrentFarmYear(FSimWorld& World)
{
	const int32 Year = (int32)(World.Now / SimTime::Year);
	if (World.FarmYears.Num() == 0 || World.FarmYears.Last().Year != Year)
	{
		World.FarmYears.AddDefaulted_GetRef().Year = Year;
	}
	return World.FarmYears.Last();
}

int32 ReplaySoilWater(const FSimWorld& World)
{
	int32 Water = World.Farm.SoilWaterMaxMm * 10;
	const int64 Today = World.Now / SimTime::Day;
	for (int64 Day = Today - SimCalendar::DaysPerYear; World.Weather.IsValid() && Day < Today; ++Day)
	{
		const int32 Month = SimCalendar::ToDate(Day * SimTime::Day).Month;
		Water = FMath::Clamp(Water + World.Weather->DayAt(Day).RainMm * 10 - World.Farm.EvaporationTenthMm[Month], 0, World.Farm.SoilWaterMaxMm * 10);
	}
	return Water;
}

void ApplyWeatherToCrops(FSimWorld& World, const FSimWeatherDay& Weather)
{
	const FFarmRules& Rules = World.Farm;
	const FSimDate Date = SimCalendar::ToDate(World.Now);
	// L'eau du sol : une seule reserve pour le village. Le soleil la vide, la pluie la remplit.
	World.SoilWaterTenthMm = FMath::Clamp(World.SoilWaterTenthMm + Weather.RainMm * 10 - Rules.EvaporationTenthMm[Date.Month], 0, Rules.SoilWaterMaxMm * 10);
	const bool bDry = World.SoilWaterTenthMm < Rules.SoilWaterDryMm * 10;
	const bool bSpring = Date.Month >= 3 && Date.Month <= 5;
	const int32 FrostAt = bSpring ? Rules.SpringFrostDeciC : Rules.WinterFrostDeciC;
	const int32 Frost = FMath::Max(0, FrostAt - Weather.MinTempDeciC) * Rules.FrostLossPerDegree / 10;
	if (!bDry && Frost <= 0 && Weather.HailPerMille <= 0 && Weather.FloodDm <= 0) { return; }   // un jour comme les autres

	const FIntPoint Hail = World.VillageCenterMeters + Weather.HailOffsetM;
	for (FSimParcel& P : World.Parcels)
	{
		const FIntPoint Center = P.CenterMeters();
		const int64 DX = Center.X - Hail.X;
		const int64 DY = Center.Y - Hail.Y;
		const bool bHail = Weather.HailPerMille > 0 && DX * DX + DY * DY <= (int64)Weather.HailRadiusM * Weather.HailRadiusM;
		const FSimLandCell* Middle = World.Land.IsValid() ? World.Land->Find(SimLand::CellOfMeters(Center.X, Center.Y)) : nullptr;
		const bool bFresh = Middle && Middle->WaterTensM != SimLand::WaterFar && (int32)Middle->WaterTensM * 10 < World.LandRules.NearWaterM;
		int32 FloodBeforeKg = 0, FloodAfterKg = 0;              // phase 7 : ce que la crue du jour a emporte au foyer
		for (int32 s = 0; s < FFarmRules::NumSoles; ++s)
		{
			FSimSole& S = P.Soles[s];
			const EFarmStep Step = Rules.Year[S.Stage].Step;
			if (S.Sown == 0 || (Step != EFarmStep::Weed && Step != EFarmStep::Harvest)) { continue; }   // rien sur pied
			const FCropRule& Crop = Rules.Crops[(int32)S.Crop];
			FarmAddLoss(World, P, s, S, ECropLoss::Frost, Frost * Crop.FrostPerMille / FarmOne);
			// Un grain mur ne craint plus la soif. C'est la DATE qui fait murir, pas l'etape : un champ desherbe en avance
			// passe tout de suite a l'etape « moisson », mais son ble est encore vert.
			const bool bGreen = Step == EFarmStep::Weed || Date.DayOfYear < Rules.Year[S.Stage].Begin;
			if (bDry && bGreen)
			{
				const int32 Loss = Rules.DroughtLossPerDay * Crop.DroughtPerMille / FarmOne;
				FarmAddLoss(World, P, s, S, ECropLoss::Drought, bFresh ? Loss / 2 : Loss);   // la terre pres de l'eau seche moins vite
			}
			if (bHail) { FarmAddLoss(World, P, s, S, ECropLoss::Hail, Weather.HailPerMille); }
			if (Weather.FloodDm > 0 && World.Land.IsValid())
			{
				const FIntRect R = SoleCells(P, s);
				int32 Wet = 0, Cells = 0;
				for (int32 Y = R.Min.Y; Y < R.Max.Y; ++Y)
				{
					for (int32 X = R.Min.X; X < R.Max.X; ++X)
					{
						const FSimLandCell* C = World.Land->Find(FIntPoint(X, Y));
						++Cells;
						Wet += C && C->AboveWaterDm != SimLand::WaterFar && C->AboveWaterDm < Weather.FloodDm ? 1 : 0;
					}
				}
				const int32 BeforeKg = SoleYieldKg(Rules, P, s);
				FarmAddLoss(World, P, s, S, ECropLoss::Flood, Wet * FarmOne / FMath::Max(1, Cells));
				FloodBeforeKg += BeforeKg;
				FloodAfterKg += SoleYieldKg(Rules, P, s);
				if (Wet > 0) { BeliefFloodSeen(World, P.Home, Weather.FloodDm); }   // il a vu l'eau dans son champ : sa croyance change, rien d'autre
			}
		}
		if (FloodBeforeKg > FloodAfterKg)
		{
			// Une crue qui emporte la moitie de la recolte sur pied laisse une peur de l'eau (phase 7).
			EmotionFloodLoss(World, P.Home, Center, (int32)((int64)(FloodBeforeKg - FloodAfterKg) * FarmOne / FloodBeforeKg));
		}
	}
}

void ExecuteVillageDay(FSimWorld& World)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_VillageDay);
	const FFarmRules& Rules = World.Farm;
	const FSimDate Date = SimCalendar::ToDate(World.Now);
	BondVillageDay(World);                                     // phase 8 : compteurs de rencontres du jour, voisins salues
	CountMouths(World);
	ExpirePausedWork(World);                                   // un travail laisse en plan trop longtemps est abandonne
	CompactMoods(World);                                       // phase 7 : les dossiers d'humeur vides s'en vont
	if (Date.DayOfYear == 0)
	{
		EmotionHarvestYear(World);                             // phase 7 : bonne ou mauvaise annee, AVANT la remise a zero
		for (FSimParcel& P : World.Parcels) { P.LastHarvest = P.YearHarvest; P.YearHarvest = 0; }
		BeliefNewYear(World);                                  // une annee de plus en memoire
		RefreshWildPlots(World);                               // les vieilles friches deviennent des bois
	}

	if (World.Weather.IsValid()) { ApplyWeatherToCrops(World, World.Weather->DayAt(World.Now / SimTime::Day)); }

	// Les etapes dont la date est passee se ferment, faites ou non.
	for (FSimParcel& P : World.Parcels)
	{
		for (int32 s = 0; s < FFarmRules::NumSoles; ++s)
		{
			if (Date.DayOfYear == Rules.Year[P.Soles[s].Stage].End + 1) { FarmFinishStage(World, P, s); }
		}
		if (Date.DayOfYear == Rules.PlanDay) { FarmPlanCrops(World, P); }
	}
	FarmAnimals(World, Date);

	if (Date.DayOfMonth == 1)                                  // greniers : les souris et l'humidite
	{
		for (FSimLocation& L : World.Locations)
		{
			// Phase 10B : sans cela, trois ans de grain s'entassent en trente ans, et il ne vaut plus rien.
			int64 Old = 0, All = 0;
			if (MarketOn(World))
			{
				for (int32 c = 1; c < (int32)ECrop::Count; ++c) { All += SimStock::Count(L, World.Eco.Crop[c]); }
				const bool bHall = IsDomainPlace(World, L.Id);
				Old = FMath::Max<int64>(0, All - (int64)(bHall ? World.MouthsTotal : L.Mouths) * World.Economy.FoodGramsPerDay * (bHall ? World.Market.OldGrainHallDays : DaysToNewGrain(World.Farm, World.Now) + World.Market.OldGrainDays) / 1000);
			}
			for (int32 c = 1; c < (int32)ECrop::Count; ++c)
			{
				int64 Lost = (int64)SimStock::Count(L, World.Eco.Crop[c]) * World.Economy.GrainLossPerMilleMonth / FarmOne;
				if (Old > 0) { Lost += SimStock::Count(L, World.Eco.Crop[c]) * Old / All * (World.Market.OldGrainLoss - World.Economy.GrainLossPerMilleMonth) / FarmOne; }
				if (Lost > 0) { CurrentFarmYear(World).StoreLossKg += SimStock::Destroy(World, L, World.Eco.Crop[c], (int32)Lost); }
			}
		}
	}
	LordVillageDay(World);                                     // phase 10C : le champart rentre, il vend, il decide
	ExecuteTownDues(World);
	if (Date.DayOfMonth == 1) { JoinKin(World); }
	ServicesVillageDay(World);                                 // phase 8 : demandes d'aide, dons de nourriture
	CoupleVillageDay(World);                                   // phase 8 : disputes ; le premier du mois, demandes et noces
	FamilyVillageDay(World);                                   // phase 8 : orphelins, gardiens du jour
	HealthVillageDay(World);                                   // phase 8 : contagion a la maison, voyageurs malades
	TalkVillageDay(World);                                     // phase 8 : malades vus a la maison ; le premier du mois, oubli
	RevealLongAbsences(World);                                 // phase 9 : absent depuis un an, donc mort
	FireVillageDay(World);
	TheftVillageDay(World);                                    // phase 9 : les foyers constatent ce qui manque
	PlotVillageDay(World);                                     // phase 9 : recherches, aveux
	JusticeVillageDay(World);                                  // phase 9B : plaintes, enquetes, peines
	if (MarketOn(World)) { OrderVillageDay(World); FraudVillageDay(World); }
	HireVillageDay(World);                                     // phase 10B : la paie d'hier, les bras d'aujourd'hui
	MarketVillageDay(World);                                   // phase 10B : ce que chacun a a vendre, et a quel prix
	DebtVillageDay(World, Date);                               // phase 10B : rendre, demander, juger
	CrisisVillageDay(World, Date);                             // phase 10C : la peur, l'impot, l'emeute, les departs
	MintVillageDay(World, Date);                               // phase 10C : la monnaie, les tresors
	TownVillageDay(World, Date);                               // phase 10D : les autres villes
	JourneyVillageDay(World);                                  // phase 10D : qui part, qui rentre
	AdventureVillageDay(World);                                // apres : les gardes sont rentres avec lui
	PlayerTradeDay(World);                                     // phase 10E : prets, taches et ateliers des joueurs
	SchoolVillageDay(World, Date);                             // phase 10C : l'ecole
	RealmVillageDay(World, Date);                              // phase 11B : les cours, les lois, les voisins
	SocietyVillageDay(World, Date);                            // phase 11C : les groupes, l'assemblee, la servitude
	FaithVillageDay(World, Date);                              // phase 11A : la foi, le clerge, la ceremonie du jour de repos
	LegendVillageDay(World, Date);                             // phase 11D : apres la foi : elle lit l'energie et la foi de chacun
	FeastVillageDay(World, Date);                              // phase 11D : ce que l'on fete ce soir
	DisasterVillageDay(World, Date);                           // phase 12A : corps, disparus, blesses, fausses alertes
	OutlawVillageDay(World);                                   // phase 9C : haro, camps
	ConflictVillageDay(World);                                 // phase 9 : le premier du mois, envies et griefs
	TradeVillageDay(World, Date);                              // phase 10A : metiers, ateliers, projets
	CraftVillageDay(World);                                    // phase 10A : ce qui s'use, le feu, le manque
	EmptyDeadHomes(World);

	// La terre : chaque foyer y repense au debut de chaque saison (a son jour, dans les premieres semaines), et apres un choc.
	bool bShaken = false;
	for (const FSimParcel& P : World.Parcels) { bShaken |= P.HasFlag(ParcelFlag::Shaken); }
	if (Date.DayOfSeason < World.Tenure.SeasonSpreadDays) { ReconsiderLand(World, ELandTrigger::Season, Date.DayOfSeason); }
	else if (bShaken) { ReconsiderLand(World, ELandTrigger::Shock); }
	CountGrainToFind(World);

	FSimFarmYear& Stats = CurrentFarmYear(World);
	Stats.Mouths = World.MouthsTotal;
	Stats.GrainPrice = (int32)HallPrice(World, World.Eco.Crop[(int32)ECrop::Wheat]);
	ScheduleEvent(World, World.Now + SimTime::Day, ESimEventType::VillageDay, FNpcId());
}

// =====================================================================
//  Debug
// =====================================================================
const TCHAR* CropName(ECrop Crop)
{
	switch (Crop)
	{
	case ECrop::Wheat:   return TEXT("ble");
	case ECrop::Rye:     return TEXT("seigle");
	case ECrop::Oats:    return TEXT("avoine");
	case ECrop::Legumes: return TEXT("pois");
	default:             return TEXT("rien");
	}
}

const TCHAR* FarmStepName(EFarmStep Step)
{
	switch (Step)
	{
	case EFarmStep::Manure:  return TEXT("fumure");
	case EFarmStep::Plough:  return TEXT("labour");
	case EFarmStep::Harrow:  return TEXT("hersage");
	case EFarmStep::Sow:     return TEXT("semis");
	case EFarmStep::Weed:    return TEXT("desherbage");
	case EFarmStep::Harvest: return TEXT("moisson");
	case EFarmStep::Glean:   return TEXT("glanage");
	case EFarmStep::Thresh:  return TEXT("battage");
	case EFarmStep::Rest:    return TEXT("repos");
	case EFarmStep::Clear:   return TEXT("defrichage");
	case EFarmStep::Hay:     return TEXT("fenaison");
	default:                 return TEXT("?");
	}
}

FString FormatSole(const FSimWorld& World, const FSimParcel& Parcel, int32 Sole)
{
	const FSimSole& S = Parcel.Soles[Sole];
	const FFarmStageRule& Rule = World.Farm.Year[S.Stage];
	const FSimDate Begin = SimCalendar::ToDate((FSimTime)Rule.Begin * SimTime::Day);
	const FSimDate End = SimCalendar::ToDate((FSimTime)Rule.End * SimTime::Day);
	FString Text = FString::Printf(TEXT("sole %d (%.2f ha, sol %d, force %d) : %s, %s de %s fait a %d %% (du %d %s au %d %s)"), Sole + 1,
		SoleAreaM2(Parcel, Sole) / 10000.0, (int32)S.QualityPerMille, (int32)S.Soil, S.Sown > 0 ? CropName(S.Crop) : TEXT("rien sur pied"),
		FarmStepName(Rule.Step), Rule.bWinter ? TEXT("la cereale d'hiver") : TEXT("la culture de printemps"), S.Done / 10,
		Begin.DayOfMonth, SimCalendar::MonthName(Begin.Month), End.DayOfMonth, SimCalendar::MonthName(End.Month));
	if (S.Sown > 0)
	{
		Text += FString::Printf(TEXT(" ; seme a %d %%, soin %d, donnerait %d kg ; pertes : gel %d %%, secheresse %d %%, grele %d %%, crue %d %%"),
			S.Sown / 10, (int32)S.Care, SoleYieldKg(World.Farm, Parcel, Sole), S.Loss[0] / 10, S.Loss[1] / 10, S.Loss[2] / 10, S.Loss[3] / 10);
	}
	if (S.SheafKg > 0) { Text += FString::Printf(TEXT(" ; %d kg de %s en gerbes"), (int32)S.SheafKg, CropName(S.SheafCrop)); }
	return Text;
}

FString DescribeFarmYears(const FSimWorld& World, int32 MaxYears)
{
	FString Text = TEXT("annee | bouches | moisson kg | semences | gel | secheresse | grele | crue | greniers | semences mangees | ventres vides | morts de faim | entraide | prix du kilo");
	for (int32 i = FMath::Max(0, World.FarmYears.Num() - MaxYears); i < World.FarmYears.Num(); ++i)
	{
		const FSimFarmYear& Y = World.FarmYears[i];
		Text += FString::Printf(TEXT("\n%5d | %7d | %10d | %8d | %4d | %10d | %5d | %4d | %8d | %16d | %13d | %13d | %8d | %d"), Y.Year, Y.Mouths, Y.HarvestKg, Y.SeedKg,
			Y.LostKg[0], Y.LostKg[1], Y.LostKg[2], Y.LostKg[3], Y.StoreLossKg, Y.SeedEatenKg, Y.HungryDays, Y.HungerDeaths, Y.HelpSessions, Y.GrainPrice);
	}
	return Text;
}

// =====================================================================
//  Sauvegarde
// =====================================================================
FArchive& operator<<(FArchive& Ar, FSimSole& S)
{
	SimArchive::SerializeEnum(Ar, S.Crop);
	Ar << S.Stage;
	SimArchive::SerializeEnum(Ar, S.SheafCrop);
	Ar << S.Done << S.Soil << S.Sown << S.Care << S.SheafKg;
	for (uint16& L : S.Loss) { Ar << L; }
	if (Ar.IsLoading() && S.Stage >= FFarmRules::NumStages)    // fichier corrompu : jamais un indice hors de la table
	{
		Ar.SetError();
		S.Stage = 0;
	}
	return Ar;
}

FArchive& operator<<(FArchive& Ar, FSimFarmYear& Y)
{
	Ar << Y.Year << Y.HarvestKg << Y.SeedKg;
	for (int32& L : Y.LostKg) { Ar << L; }
	Ar << Y.StoreLossKg << Y.SeedEatenKg << Y.HungryDays << Y.HungerDeaths << Y.HelpSessions << Y.GrainPrice << Y.Mouths;
	return Ar;
}
