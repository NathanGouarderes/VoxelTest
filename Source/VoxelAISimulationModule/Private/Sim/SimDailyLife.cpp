#include "Sim/SimDailyLife.h"
#include "Sim/SimEmotion.h"
#include "Sim/SimBond.h"
#include "Sim/SimWorld.h"
#include "Sim/SimCraft.h"
#include "Sim/SimUtility.h"
#include "Sim/SimMind.h"
#include "Sim/SimArchive.h"
#include "Serialization/MemoryWriter.h"
#include "Hash/CityHash.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"   // portees nommees, visibles dans Unreal Insights (tuto 0.7, etape 4)

DEFINE_LOG_CATEGORY_STATIC(LogSimDailyLife, Log, All);

// =====================================================================
//  Outils prives. Noms prefixes "DL" : uniques dans le build unity.
// =====================================================================
namespace
{
	constexpr FSimTime DLMinute = 60;

	// Les activites qui OCCUPENT une place du lieu (capacite). Dormir chez soi ou attendre n'en prennent pas.
	bool DLOccupiesPlace(ENpcActivity Type)
	{
		return Type == ENpcActivity::Work || Type == ENpcActivity::Relax || Type == ENpcActivity::Rescue;   // Rescue : six personnes au plus par tas
	}

	const int32* DLRatesFor(const FDailyLifeRules& Rules, ENpcActivity Type)
	{
		switch (Type)
		{
		case ENpcActivity::Sleep: return Rules.RatesSleep;
		case ENpcActivity::Work:  return Rules.RatesWork;
		case ENpcActivity::Eat:   return Rules.RatesEat;
		case ENpcActivity::Relax: return Rules.RatesRelax;
		case ENpcActivity::Serve: return Rules.RatesWork;
		case ENpcActivity::Ceremony: return Rules.RatesRelax;  // phase 11A
		case ENpcActivity::Assembly: return Rules.RatesRelax;  // phase 11C
		case ENpcActivity::Feast: return Rules.RatesRelax;     // phase 11D
		case ENpcActivity::School: return Rules.RatesRelax;    // phase 10C : assis, au chaud
		case ENpcActivity::Trade: return Rules.RatesRelax;     // phase 10B : debout, mais l'on parle
		case ENpcActivity::Carry: return Rules.RatesWork;      // porter quarante kilos est un travail
		case ENpcActivity::Visit: return Rules.RatesRelax;     // une soiree chez les siens
		case ENpcActivity::Flee:  return Rules.RatesWork;      // courir se mettre a l'abri
		case ENpcActivity::React: return Rules.RatesWork;      // phase 12A
		case ENpcActivity::Rescue: return Rules.RatesWork;     // creuser
		case ENpcActivity::Mourn: return Rules.RatesRelax;     // phase 7 : un moment au cimetiere
		case ENpcActivity::Play:  return Rules.RatesRelax;     // phase 8
		case ENpcActivity::Care:  return Rules.RatesWork;      // veiller fatigue
		case ENpcActivity::Steal: return Rules.RatesWork;
		case ENpcActivity::Binge: return Rules.RatesRelax;     // boire jusqu'a ne plus savoir
		case ENpcActivity::Quarrel: return Rules.RatesWork;    // une heure de cris use comme un travail
		default:                  return Rules.RatesIdle;
		}
	}

	// Racine carree ENTIERE (Newton) : pas de flottant, donc le meme resultat sur toutes les machines.
	uint64 DLISqrt(uint64 N)
	{
		if (N < 2) { return N; }
		uint64 X = N;
		uint64 Y = (X + 1) / 2;
		while (Y < X)
		{
			X = Y;
			Y = (X + N / X) / 2;
		}
		return X;
	}

	void DLLog(FSimWorld& W, ESimLogKind Kind, const FNpcRecord& R, int32 Detail)
	{
		if (!W.bRecordActionLog) { return; }
		FSimActionLogEntry& E = W.ActionLog.AddDefaulted_GetRef();
		E.Time = W.Now;
		E.Kind = Kind;
		E.Activity = R.State.Activity.Type;
		E.Npc = R.Identity.Id;
		E.Location = R.State.Activity.Location;
		E.Recipe = R.State.Activity.RecipeIndex;
		E.Detail = Detail;
	}

	// Etape 4 de l'ordre du tick : reserver le lieu, consommer les entrees, calculer la fin, remettre dans la file.
	void DLBeginActivity(FSimWorld& W, FNpcRecord& R, const FSimActivityChoice& Choice)
	{
		FNpcActivity& A = R.State.Activity;
		A = FNpcActivity();
		A.Type = Choice.Type;
		A.From = R.State.CurrentLocation;
		A.Location = Choice.Location.IsValid() ? Choice.Location : R.State.CurrentLocation;
		A.Start = W.Now;
		// Phase 7 : l'humeur fixe le pas au depart (le chagrin traine, la peur presse). 1000 = le pas de la phase 6, exactement.
		const int32 Walk = MoodWalkPerMille(W, R) * InjuryWalkPerMille(W, R.Identity.Id) / 1000;   // phase 9 : un blesse a la jambe boite
		auto Walked = [Walk](FSimTime T) { return Walk == 1000 ? T : T * 1000 / FMath::Max(1, Walk); };
		A.Arrive = W.Now + Walked(TravelTime(W, A.From, A.Location));
		if (A.Type == ENpcActivity::Trade)
		{
			A.Via = Choice.Via;
			MarketLeave(W, R.Identity.Id, A.Via);                  // il charge et il part
		}
		if (A.Type == ENpcActivity::Carry)
		{
			// Une course a deux trajets : jusqu'a ce qu'on charge, puis jusqu'a la maison ou l'atelier.
			A.Via = Choice.Via;
			A.Arrive = W.Now + Walked(TravelTime(W, A.From, A.Via)) + W.Economy.HandlingMinutes * DLMinute + Walked(TravelTime(W, A.Via, A.Location));
			if (FSimLocation* Loc = SimStock::Find(W, A.Location)) { ++Loc->Errands; }
		}
		bool bSeedsEaten = false;
		const int32 Minutes = A.Type == ENpcActivity::React ? FMath::Max(1, Choice.DurationMinutes)   // phase 12A : la stupeur dure une minute, pas un quart d'heure
			: FMath::Max(Choice.DurationMinutes, W.DailyLife.MinActivityMinutes);
		A.End = A.Arrive + Minutes * DLMinute;

		// Travail : les ENTREES sont prises tout de suite (c'est une reservation : deux forgerons ne peuvent pas
		// compter sur le meme fer). Les SORTIES arriveront a la fin. Les compteurs suivent ce qui a VRAIMENT ete pris.
		if (A.Type == ENpcActivity::Work && Choice.Recipe.IsValid() && W.Catalog.IsValid())
		{
			const FSimRecipeDef& Recipe = W.Catalog->Recipe(Choice.Recipe);
			A.Recipe = Recipe.Id;
			A.RecipeIndex = Choice.Recipe;
			if (Choice.bResume) { RemovePausedWork(W, R.Identity.Id); }   // il reprend : les entrees sont deja prises
			else if (FSimLocation* Loc = SimStock::Find(W, A.Location))
			{
				const bool bKitchen = Loc->Kind == ELocationKind::House;
				const FHomeFood Food = bKitchen ? CountHomeFood(W, *Loc) : FHomeFood();
				for (const FSimQuantity& In : Recipe.Inputs)
				{
					const int32 Taken = SimStock::Consume(W, *Loc, In.Good, In.Quantity);
					const ECrop Crop = bKitchen ? W.Eco.CropOf(In.Good) : ECrop::None;
					const int32 Seeds = Crop != ECrop::None ? FMath::Max(0, Taken - Food.FreeKg[(int32)Crop]) : 0;
					if (Crop != ECrop::None) { CurrentFarmYear(W).SeedEatenKg += Seeds; }
					bSeedsEaten |= Seeds > 0;
				}
			}
		}
		if (DLOccupiesPlace(A.Type))
		{
			if (FSimLocation* Loc = SimStock::Find(W, A.Location)) { ++Loc->Occupants; }
		}

		// Les besoins changent de RYTHME : la valeur continue d'etre calculee a la lecture (tuto 0.5, etape 3).
		const int32* Rates = DLRatesFor(W.DailyLife, A.Type);
		for (int32 n = 0; n < (int32)ENeed::Count; ++n)
		{
			R.Needs[n].SetRate(Rates[n], W.Now);
		}

		A.EndEventSeq = ScheduleEvent(W, A.End, ESimEventType::ActivityEnd, R.Identity.Id);
		BondOnActivityStart(W, R);                             // phase 8 : qui est deja la (rencontres)
		if (A.Type == ENpcActivity::Care) { HealthCareStart(W, R.Identity.Id, A.Location); }
		++W.DailyActions[(int32)A.Type];
		DLLog(W, ESimLogKind::Start, R, 0);
		NoteActivityStart(W, R.Identity.Id, A.Type);           // l'habitude de son heure (SimMind.h)
		if (bSeedsEaten)
		{
			// Le grain de l'an prochain vient d'aller au pot. Lui ne craquera qu'a la fin de ce qu'il commence.
			const FNpcId Cook = R.Identity.Id;
			const FNpcId PrevHold = W.EmotionHoldNpc;
			W.EmotionHoldNpc = Cook;
			EmotionSeedsEaten(W, Cook);
			W.EmotionHoldNpc = PrevHold;
		}
	}
}

// =====================================================================
//  Temps
// =====================================================================
FSimTime TimeOfDay(FSimTime Time)
{
	const FSimTime T = Time % SimTime::Day;
	return T < 0 ? T + SimTime::Day : T;                      // modulo positif meme avant l'origine
}

FSimTime NextTimeOfDay(FSimTime Now, FSimTime TimeOfDaySeconds)
{
	const FSimTime Wanted = TimeOfDay(TimeOfDaySeconds);
	const FSimTime DayStart = Now - TimeOfDay(Now);
	FSimTime Candidate = DayStart + Wanted;
	if (Candidate <= Now) { Candidate += SimTime::Day; }       // STRICTEMENT apres Now
	return Candidate;
}

bool IsInDailyWindow(FSimTime TimeOfDaySeconds, FSimTime WindowStart, FSimTime WindowEnd)
{
	const FSimTime T = TimeOfDay(TimeOfDaySeconds);
	const FSimTime S = TimeOfDay(WindowStart);
	const FSimTime E = TimeOfDay(WindowEnd);
	if (S == E) { return true; }                               // fenetre de 24 h
	return (S < E) ? (T >= S && T < E) : (T >= S || T < E);    // S > E : la fenetre traverse minuit
}

// =====================================================================
//  Qui est concerne
// =====================================================================
bool IsInWorld(const FNpcRecord& Record)
{
	if (!Record.State.bAlive) { return false; }
	return Record.State.bPresent;
}

// =====================================================================
//  Deplacements
// =====================================================================
FSimTime TravelTime(const FSimWorld& World, FLocationId From, FLocationId To)
{
	if (From == To) { return 0; }
	const FSimLocation* A = FindLocation(World, From);
	const FSimLocation* B = FindLocation(World, To);
	if (!A || !B) { return 0; }
	const FIntVector D = B->PositionMeters - A->PositionMeters;
	const uint64 D2 = uint64(int64(D.X) * D.X) + uint64(int64(D.Y) * D.Y) + uint64(int64(D.Z) * D.Z);
	const uint64 Meters = DLISqrt(D2);
	const uint64 Speed = (uint64)FMath::Max(1, World.DailyLife.WalkSpeedMmPerSecond);
	return (FSimTime)((Meters * 1000 + Speed - 1) / Speed);   // arrondi vers le haut : au moins 1 s si on bouge
}

// =====================================================================
//  Economie
// =====================================================================
int32 StockQuantity(const FSimWorld& World, FLocationId Location, FGoodIndex Good)
{
	const FSimLocation* Loc = FindLocation(World, Location);
	return Loc ? SimStock::Count(*Loc, Good) : 0;
}

int32 PlaceCapacity(const FSimWorld& World, const FSimLocation& Location)
{
	if (!World.Catalog.IsValid() || !Location.PlaceTypeIndex.IsValid()) { return 0; }
	const int32 Capacity = World.Catalog->PlaceType(Location.PlaceTypeIndex).Capacity;
	const bool bField = FindParcel(World, Location.Id) != nullptr;   // un champ, lui, est vraiment un seul champ
	return bField ? Capacity : Capacity * FMath::Max(1, (World.MouthsTotal + 99) / 100);
}

int32 FreePlaces(const FSimWorld& World, FLocationId Location)
{
	const FSimLocation* Loc = FindLocation(World, Location);
	if (!Loc || !IsPlaceUsable(World, Location)) { return 0; }   // phase 12A : on ne travaille pas dans une ruine
	const int32 Capacity = PlaceCapacity(World, *Loc);
	return Capacity <= 0 ? MAX_int32 : FMath::Max(0, Capacity - Loc->Occupants);
}

bool CanRunRecipe(const FSimWorld& World, FLocationId Location, FRecipeIndex RecipeIndex)
{
	if (!World.Catalog.IsValid() || !RecipeIndex.IsValid()) { return false; }
	const FSimLocation* Loc = FindLocation(World, Location);
	if (!Loc || !Loc->PlaceTypeIndex.IsValid()) { return false; }
	const FSimRecipeDef& Recipe = World.Catalog->Recipe(RecipeIndex);
	const FSimPlaceTypeDef& Place = World.Catalog->PlaceType(Loc->PlaceTypeIndex);
	if ((Place.EquipmentMask & Recipe.EquipmentMask) != Recipe.EquipmentMask)   // un ET logique (tuto 0.3, etape 4)
	{
		return false;
	}
	for (const FSimQuantity& In : Recipe.Inputs)
	{
		if (StockQuantity(World, Location, In.Good) < In.Quantity) { return false; }
	}
	for (const FSimToolNeed& Tool : Recipe.Tools)
	{
		if (SimStock::FindTool(World, *Loc, Tool.TagBit) == INDEX_NONE) { return false; }
	}
	return true;
}

FRecipeIndex FindRunnableRecipe(const FSimWorld& World, const FNpcRecord& Record, FLocationId& OutWorkplace)
{
	OutWorkplace = FLocationId();
	if (!World.Catalog.IsValid()) { return FRecipeIndex(); }
	const FSimJobDef* Job = FindJob(World, Record.State.Job);
	if (!Job || !Job->CatalogJobIndex.IsValid()) { return FRecipeIndex(); }
	if (Job->bWorksLand)
	{
		const FFarmTask Task = FindFarmTask(World, Record);
		OutWorkplace = Task.Place;                             // son champ, ou celui d'un voisin qui a besoin d'aide
		return Task.Recipe;
	}
	OutWorkplace = FindWorkplaceOf(World, Record);
	const FSimLocation* Shop = FindLocation(World, OutWorkplace);
	if (!Shop || FreePlaces(World, OutWorkplace) <= 0) { return FRecipeIndex(); }
	return FindShopRecipe(World, *Shop);
}

// =====================================================================
//  La regle bete (tuto 0.5, etape 8). Volontairement absurde : la phase B la remplace.
// =====================================================================
FSimActivityChoice ChooseActivityDumb(const FSimWorld& World, const FNpcRecord& Record)
{
	const FDailyLifeRules& Rules = World.DailyLife;
	const FSimTime Now = World.Now;
	FSimActivityChoice Choice;

	// 1) Un artisan qui a ses entrees et ses outils travaille (sauf s'il tombe de fatigue).
	if (Record.Needs[(int32)ENeed::Fatigue].ValueAt(Now) < Rules.ExhaustedThreshold)
	{
		FLocationId Workplace;
		const FRecipeIndex Recipe = FindRunnableRecipe(World, Record, Workplace);
		if (Recipe.IsValid())
		{
			Choice.Type = ENpcActivity::Work;
			Choice.Location = Workplace;
			Choice.Recipe = Recipe;
			Choice.DurationMinutes = World.Catalog->Recipe(Recipe).DurationMinutes;
			return Choice;
		}
	}
	// 2) Sinon il mange s'il a faim (chez lui) ; s'il n'y a rien de pret, il cuisine, ou il va chercher de quoi.
	const FSimLocation* Home = FindLocation(World, Record.State.Home);
	const bool bEconomy = World.Eco.IsReady() && Home != nullptr;
	const FHomeFood Food = bEconomy ? CountHomeFood(World, *Home) : FHomeFood();
	const bool bHungry = Record.Needs[(int32)ENeed::Hunger].ValueAt(Now) >= Rules.HungryThreshold;
	const bool bRested = Record.Needs[(int32)ENeed::Fatigue].ValueAt(Now) < Rules.TiredThreshold;
	if (bEconomy && (bHungry ? Food.Portions == 0 : bRested))
	{
		const FRecipeIndex Recipe = FindCooking(World, Record, Food);
		if (Recipe.IsValid())
		{
			Choice.Type = ENpcActivity::Work;
			Choice.Location = Home->Id;
			Choice.Recipe = Recipe;
			Choice.DurationMinutes = World.Catalog->Recipe(Recipe).DurationMinutes;
			return Choice;
		}
		const FSimErrand Errand = FindErrand(World, Record, Food);
		if (Errand.Via.IsValid())
		{
			Choice.Type = ENpcActivity::Carry;
			Choice.Via = Errand.Via;
			Choice.Location = Errand.Destination;
			Choice.DurationMinutes = Rules.MinActivityMinutes;
			return Choice;
		}
	}
	if (bHungry)
	{
		Choice.Type = ENpcActivity::Eat;
		Choice.Location = Record.State.Home;
		Choice.DurationMinutes = Rules.EatMinutes;
		return Choice;
	}
	// 3) Sinon il dort s'il est fatigue (chez lui).
	if (Record.Needs[(int32)ENeed::Fatigue].ValueAt(Now) >= Rules.TiredThreshold)
	{
		Choice.Type = ENpcActivity::Sleep;
		Choice.Location = Record.State.Home;
		Choice.DurationMinutes = Rules.SleepMinutes;
		return Choice;
	}
	// 4) Sinon il attend une heure, la ou il est.
	Choice.Type = ENpcActivity::Idle;
	Choice.Location = Record.State.CurrentLocation;
	Choice.DurationMinutes = Rules.IdleMinutes;
	return Choice;
}

// =====================================================================
//  Activites
// =====================================================================
void StartNextActivity(FSimWorld& World, FNpcId Id, FSimRandom& Rng)
{
	FNpcRecord* R = World.FindNpc(Id);
	if (!R || !IsSimulatedNpc(*R))
	{
		return;
	}
	// Etape 3 de l'ordre du tick : choisir. Ne lit que l'etat ecrit par les etapes precedentes.
	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_ChooseActivity);
	const FSimActivityChoice Choice = World.BuriedPeople.Num() > 0 && FindBuried(World, Id) ? TrappedActivity(World, *R)   // phase 12A : il attend
		: World.Sentences.Num() > 0 && FindHeld(World, Id) ? HeldActivity(World, *R)   // phase 9B : il ne choisit plus
		: World.Outlaws.Num() > 0 && FindOutlaw(World, Id) ? OutlawActivity(World, *R)   // phase 9C
		: World.Journeys.Num() > 0 && IsTravelling(World, Id) ? JourneyActivity(World, *R)   // phase 10D
		: World.DailyLife.bUseUtility
		? ChooseActivityByUtility(World, *R, Rng)
		: ChooseActivityDumb(World, *R);
	R = World.FindNpc(Id);                                     // par prudence : aucun Add n'a eu lieu, mais on ne garde rien
	DLBeginActivity(World, *R, Choice);
}

void ExecuteActivityEnd(FSimWorld& World, const FSimEvent& Event, FSimRandom& Rng)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_ActivityEnd);
	FNpcRecord* R = World.FindNpc(Event.Primary);
	// Evenement perime : le PNJ est mort, ou son activite a ete remplacee (un autre Seq est attendu).
	if (!R || !IsSimulatedNpc(*R) || R->State.Activity.EndEventSeq != Event.Seq)
	{
		return;
	}

	// Etape 2 : appliquer les effets de l'activite terminee. Ses emotions ne le font pas craquer au milieu (phase 7) : on verifie a la fin.
	const FNpcId PrevHold = World.EmotionHoldNpc;
	World.EmotionHoldNpc = Event.Primary;
	FNpcActivity& A = R->State.Activity;
	const ENpcActivity Finished = A.Type;
	const FLocationId FinishedAt = A.Location;
	R->State.CurrentLocation = A.Location;                     // il est arrive, et il y est encore
	FSimLocation* Loc = SimStock::Find(World, A.Location);
	int32 Detail = 0;

	switch (A.Type)
	{
	case ENpcActivity::Work:
		if (Loc && A.RecipeIndex.IsValid() && World.Catalog.IsValid())
		{
			const FSimRecipeDef& Recipe = World.Catalog->Recipe(A.RecipeIndex);
			EFarmStep Step;
			if (FindFarmStep(World, A.RecipeIndex, Step))
			{
				// La terre : le resultat depend de la sole, des outils et de la date (SimFarm.h), pas du catalogue.
				// Le lendemain d'une beuverie, les minutes comptent moitie (phase 7).
				int32 Minutes = EmotionWorkMinutes(World, *R, A.Start, (int32)((A.End - A.Arrive) / DLMinute));
				Minutes = (int32)((int64)Minutes * FamilyWorkPerMille(World, *R) / 1000);   // phase 8 : age, garde des petits, maladie
				Minutes = (int32)((int64)Minutes * FieldSkillPerMille(World, *R) / 1000);   // phase 10A : un vieux paysan va plus vite
				if (const FSimJobDef* Trade = FindJob(World, R->State.Job); Trade && Trade->bWorksLand)
				{
					TradePractice(World, *R, (int32)((A.End - A.Arrive) / DLMinute));
				}
				const FSimParcel* Field = FindParcel(World, A.Location);
				const FLocationId FieldHome = Field ? Field->Home : FLocationId();
				Detail = ApplyFarmWork(World, *R, A.RecipeIndex, Minutes) ? 1 : 0;
				World.DailyRecipes += Detail;
				if (Detail) { RestDaySeen(World, Event.Primary, A.RecipeIndex, FinishedAt); }
				if (Detail && FieldHome.IsValid() && FieldHome != R->State.Home && !IsHiredBy(World, Event.Primary, FieldHome))   // paye, ce n'est pas un service
				{
					EmotionHelped(World, FieldHome, Event.Primary);   // il a aide un voisin
					ServiceFieldHelp(World, FieldHome, Event.Primary, Minutes);   // phase 8 : le voisin s'en souviendra
				}
				R = World.FindNpc(Event.Primary);
				break;
			}
			const bool bShop = Loc->Kind == ELocationKind::Workplace && World.Eco.IsReady();
			const int64 Gain = bShop ? RecipeGain(World, *Loc, Recipe) : 0;   // avant de poser les sorties : elles pesent sur le prix
			for (const FSimQuantity& Out : Recipe.Outputs)
			{
				SimStock::ProduceMade(World, *Loc, Out.Good, Out.Quantity, bShop ? (uint8)CraftQuality(World, *Loc, *R, Recipe, Out.Good) : 0);
			}
			if (bShop) { TradePractice(World, *R, Recipe.DurationMinutes); TradeShopGain(World, Loc->Id); RestDaySeen(World, Event.Primary, A.RecipeIndex, Loc->Id); }
			if (bShop && CrisisOn(World))                          // phase 10C : le moulin et le four sont au seigneur
			{
				const ETaxKind Tax = Loc->PlaceType == FName(TEXT("Mill")) ? ETaxKind::Mill : Loc->PlaceType == FName(TEXT("Bakery")) ? ETaxKind::Oven : ETaxKind::Count;
				int64 Made = 0;
				for (const FSimQuantity& Out : Recipe.Outputs) { Made += Tax != ETaxKind::Count ? (int64)Out.Quantity * GoingPrice(World, Out.Good) : 0; }
				if (Made > 0) { LordTax(World, *Loc, Tax, Made); }
				if (Loc->PlaceType == FName(TEXT("Mine"))) { MintOreFound(World, Event.Primary, Loc->Id); }
			}
			for (const FSimToolNeed& Tool : Recipe.Tools)      // outils uses, PAS consommes. L'outil a pu casser entre-temps : rien a user.
			{
				const int32 Line = SimStock::FindTool(World, *Loc, Tool.TagBit);
				if (Line != INDEX_NONE) { SimStock::Wear(World, *Loc, Line, Tool.WearPerUse); }
			}
			if (FSimLocation* Home = bShop ? SimStock::Find(World, R->State.Home) : nullptr)
			{
				// Paye a la tache, sur la valeur qu'il vient de creer, dans la limite de la caisse.
				const FSimPlayerShop* Owned = FindPlayerShop(World, Loc->Id);   // phase 10E : un joueur paie jusqu'au dernier denier
				const int64 Wage = FMath::Clamp<int64>(Gain * World.Economy.WageSharePerMille / 1000, 0, FMath::Max<int64>(0, Loc->Money - (MarketOn(World) && !Owned ? (int64)World.Economy.StartShopBox * World.MarketLevel / 2000 : 0)));
				PayMoney(*Loc, *Home, Wage);
				if (Owned) { PlayerShopPaid(World, Loc->Id, Wage); }
			}
			++World.DailyRecipes;
			Detail = 1;
		}
		break;

	case ENpcActivity::Eat:
	{
		// Phase 10A : on varie quand on peut. Le reste de la liste sert si le premier choix manque.
		TArray<FGoodIndex, TInlineAllocator<8>> Menu;
		if (const FGoodIndex First = Loc && Loc->Kind == ELocationKind::House ? CraftChooseFood(World, *Loc) : FGoodIndex(); First.IsValid()) { Menu.Add(First); }
		Menu.Append(World.Eco.Foods);
		for (const FGoodIndex Food : Menu)                     // du pain, sinon du potage
		{
			if (!Loc || SimStock::Consume(World, *Loc, Food, 1) == 0) { continue; }
			FNpcNeed& Hunger = R->Needs[(int32)ENeed::Hunger];
			Hunger.SetValue(Hunger.ValueAt(World.Now) - World.DailyLife.HungerPerPortion, World.Now);
			// Un repas vaut un jour de moins a mourir de faim : une demi-ration ne tue qu'au bout de six mois, rien du tout en deux.
			R->State.HungryDays = R->State.HungryDays > 0 ? R->State.HungryDays - 1 : 0;
			Detail = 1;                                        // 0 = rien a manger : la faim reste
			CraftNoteFood(World, R->State.Home, FoodGroupOf(World, Food));
			break;
		}
		break;
	}

	case ENpcActivity::Relax:
		// A la taverne, on parle : de la terre, des crues, des voisins qui recoltent bien. Avec ou sans biere.
		if (Loc && Loc->Id == World.RelaxLocation) { BeliefTavernVisit(World, R->Identity.Id); TabooBroken(World, R->Identity.Id, ETaboo::Drink); }
		if (Loc && SimStock::Count(*Loc, World.DrinkGood) > 0)
		{
			FSimLocation* Home = SimStock::Find(World, R->State.Home);
			const int64 Price = World.Eco.IsReady() ? HallPrice(World, World.DrinkGood, SimStock::Count(*Loc, World.DrinkGood)) : 0;
			if (!Home || Home->Money < Price) { break; }       // bourse vide : il regarde les autres boire
			PayMoney(*Home, *Loc, Price);
			SimStock::Consume(World, *Loc, World.DrinkGood, 1);
			CraftNoteFood(World, R->State.Home, FoodGroup::Drink);
			FNpcNeed& Stress = R->Needs[(int32)ENeed::Stress];
			Stress.SetValue(Stress.ValueAt(World.Now) - World.DailyLife.StressAfterBeer, World.Now);
			Detail = 1;
		}
		break;

	case ENpcActivity::Carry:
		if (Loc) { Loc->Errands = Loc->Errands > 0 ? Loc->Errands - 1 : 0; }
		World.LastErrandAlmsKg = 0;
		Detail = ExecuteErrand(World, A.Via, A.Location);      // grammes deplaces ; 0 = le marche n'a pas pu se faire
		if (World.LastErrandAlmsKg > 0) { EmotionAlms(World, Event.Primary); }   // il est revenu avec l'aumone
		World.LastErrandAlmsKg = 0;
		break;

	case ENpcActivity::Trade:
		Detail = MarketShop(World, Event.Primary, A.Via);
		R = World.FindNpc(Event.Primary);
		break;

	case ENpcActivity::HireWait:
		Detail = HireAtDawn(World, Event.Primary) ? 1 : 0;
		R = World.FindNpc(Event.Primary);
		break;

	case ENpcActivity::School:
		SchoolLessonEnd(World, Event.Primary, (int32)((A.End - A.Arrive) / DLMinute));
		Detail = 1;
		R = World.FindNpc(Event.Primary);
		break;

	case ENpcActivity::Serve:
		Detail = ServeEnd(World, Event.Primary, FinishedAt);
		RestDaySeen(World, Event.Primary, FRecipeIndex(), FinishedAt);
		R = World.FindNpc(Event.Primary);
		break;

	case ENpcActivity::Care:
		Detail = HealthCareEnd(World, Event.Primary, FinishedAt) || InjuryCareEnd(World, Event.Primary, FinishedAt) ? 1 : 0;
		R = World.FindNpc(Event.Primary);
		break;

	case ENpcActivity::React:
		ReactionEnd(World, Event.Primary, FinishedAt);
		R = World.FindNpc(Event.Primary);
		if (!R->State.bAlive) { World.EmotionHoldNpc = PrevHold; return; }
		break;

	case ENpcActivity::Rescue:
		Detail = RescueEnd(World, Event.Primary, FinishedAt, (int32)((A.End - A.Arrive) / DLMinute));
		R = World.FindNpc(Event.Primary);
		break;

	case ENpcActivity::Steal:
		Detail = ExecuteStealEnd(World, Event.Primary, FinishedAt, false);
		R = World.FindNpc(Event.Primary);
		if (!R || !R->State.bAlive) { World.EmotionHoldNpc = PrevHold; return; }   // surpris, il s'est battu
		Loc = SimStock::Find(World, FinishedAt);
		break;

	case ENpcActivity::Travel:
		JourneyTravelEnd(World, Event.Primary);
		Detail = 1;
		break;

	case ENpcActivity::Forage:
		Detail = OutlawForageEnd(World, Event.Primary);
		R = World.FindNpc(Event.Primary);
		break;

	case ENpcActivity::Held:
		HeldActivityEnd(World, Event.Primary);
		R = World.FindNpc(Event.Primary);
		break;

	case ENpcActivity::Play:
		FamilyPlayEnd(World, Event.Primary, FinishedAt);
		R = World.FindNpc(Event.Primary);
		break;

	case ENpcActivity::Visit:
	{
		// Une soiree chez les siens : le stress baisse, et le manque est comble pour un temps (le projet s'endort).
		FNpcNeed& Stress = R->Needs[(int32)ENeed::Stress];
		Stress.SetValue(Stress.ValueAt(World.Now) - World.Mind.VisitStressRelief, World.Now);
		FSimMind& Mind = MindOf(World, Event.Primary);
		if (const FSimProject* Court = FindProject(Mind, EProjectType::Courtship); Court && Court->Target == FinishedAt)
		{
			// Phase 8 : il est alle voir la personne qu'il frequente, pas sa famille.
			for (FSimProject& P : Mind.Projects) { if (P.Type == EProjectType::Courtship) { P = FSimProject(); } }
			CoupleVisitEnd(World, Event.Primary, FinishedAt);
			R = World.FindNpc(Event.Primary);
			Detail = 2;
			break;
		}
		Mind.LastVisitDay = (int32)(World.Now / SimTime::Day);
		for (FSimProject& P : Mind.Projects) { if (P.Type == EProjectType::VisitFamily) { P = FSimProject(); } }
		R = World.FindNpc(Event.Primary);                      // MindOf a pu agrandir un tableau : on ne garde rien
		Detail = 1;
		break;
	}

	case ENpcActivity::Sleep:
		// Le corps tient des semaines a moitie nourri, pas des mois. Un reveil le ventre vide compte un jour, un bon en efface un.
		if (World.Eco.IsReady() && World.Economy.HungerDeathDays > 0)
		{
			const bool bStarving = R->Needs[(int32)ENeed::Hunger].ValueAt(World.Now) >= 1000;
			R->State.HungryDays = (uint16)FMath::Max(0, R->State.HungryDays + (bStarving ? 1 : -1));
			CurrentFarmYear(World).HungryDays += bStarving ? 1 : 0;
			if (R->State.HungryDays >= World.Economy.HungerDeathDays)
			{
				++CurrentFarmYear(World).HungerDeaths;
				if (const FSimLocation* Home = FindLocation(World, R->State.Home))
				{
					const FHomeFood Food = CountHomeFood(World, *Home);
					UE_LOG(LogSimDailyLife, Log, TEXT("Mort de faim : foyer %u, %u, %d ans, jour %lld ; foyer de %d, %d repas, %d kg libres, %d kg gardes, bois %d, bourse %lld, champ %d"),
						Home->Id.Value, R->Identity.Id.Value, R->GetAgeYears(World.Now), World.Now / SimTime::Day, (int32)Home->Mouths, Food.Portions, Food.TotalFreeKg, Food.ReservedKg,
						SimStock::Count(*Home, World.Eco.Wood), Home->Money, FindParcel(World, Home->Id) ? 1 : 0);
				}
				World.EmotionHoldNpc = PrevHold;
				KillNpc(World, Event.Primary, EChronicleType::Famine);
				RealmReport(World, EMail::Hunger, 1);
				return;                                        // plus rien a choisir
			}
		}
		// Au reveil, il repense a ses projets : leur condition est relue, les plus forts deviennent actifs.
		if (World.Eco.IsReady() && R->State.HungryDays > 0 && R->Needs[(int32)ENeed::Hunger].ValueAt(World.Now) >= 1000) { EmotionHungryWake(World, Event.Primary); }
		EmotionOnWake(World, Event.Primary);                   // la famille manque-t-elle ?
		RefreshProjects(World, Event.Primary);
		R = World.FindNpc(Event.Primary);
		break;

	default:
		break;                                                 // dormir, attendre : les rythmes ont fait le travail
	}

	if (Loc && DLOccupiesPlace(A.Type))
	{
		Loc->Occupants = FMath::Max(0, Loc->Occupants - 1);   // la place se libere
	}
	DLLog(World, ESimLogKind::End, *R, Detail);

	// Phase 7 : effets propres (tombe, beuverie, soulagement), fin de rupture, puis la rupture elle-meme. Si elle commence,
	// elle a deja donne son activite : rien d'autre a choisir.
	World.EmotionHoldNpc = PrevHold;
	if (EmotionOnActivityEnd(World, Event.Primary, Finished, FinishedAt, R)) { return; }   // R : le tableau n'a pas bouge depuis le debut

	// Etapes 3 et 4 : choisir et demarrer la suite.
	StartNextActivity(World, Event.Primary, Rng);
}

void BeginChosenActivity(FSimWorld& World, FNpcId Id, const FSimActivityChoice& Choice)
{
	FNpcRecord* R = World.FindNpc(Id);
	if (!R || !IsSimulatedNpc(*R)) { return; }
	DLBeginActivity(World, *R, Choice);
}

void InterruptActivity(FSimWorld& World, FNpcId Id)
{
	FNpcRecord* R = World.FindNpc(Id);
	if (!R || !IsSimulatedNpc(*R) || R->State.Activity.Type == ENpcActivity::None) { return; }
	const FNpcActivity A = R->State.Activity;                // copie : ApplyFarmWork peut agrandir des tableaux
	const bool bArrived = World.Now >= A.Arrive;
	if (A.Type == ENpcActivity::Work && A.RecipeIndex.IsValid() && World.Catalog.IsValid())
	{
		EFarmStep Step;
		if (FindFarmStep(World, A.RecipeIndex, Step))
		{
			// Le champ : la part deja faite est comptee, comme une seance plus courte.
			const int32 Done = bArrived ? (int32)((World.Now - A.Arrive) / DLMinute) : 0;
			if (Done > 0) { ApplyFarmWork(World, *R, A.RecipeIndex, (int32)((int64)Done * FamilyWorkPerMille(World, *R) / 1000)); }   // le meme rendement qu'une seance finie
		}
		else
		{
			// L'atelier ou la cuisine : les entrees sont prises, il reprendra plus tard la ou il en etait.
			FSimPausedWork Paused;
			Paused.Npc = Id;
			Paused.Location = A.Location;
			Paused.Recipe = A.Recipe;
			Paused.MinutesLeft = FMath::Max(1, (int32)((A.End - FMath::Max(World.Now, A.Arrive)) / DLMinute));
			Paused.Day = (int32)(World.Now / SimTime::Day);
			AddPausedWork(World, Paused);
		}
	}
	R = World.FindNpc(Id);
	if (!R) { return; }
	if (A.Type == ENpcActivity::Carry)
	{
		FSimLocation* Loc = SimStock::Find(World, A.Location);    // la course n'aura pas lieu : rien n'avait encore bouge
		if (Loc && Loc->Errands > 0) { --Loc->Errands; }
	}
	if (DLOccupiesPlace(A.Type))
	{
		if (FSimLocation* Loc = SimStock::Find(World, A.Location)) { Loc->Occupants = FMath::Max(0, Loc->Occupants - 1); }
	}
	R->State.CurrentLocation = bArrived ? A.Location : A.From;   // en chemin : il fait demi-tour
	DLLog(World, ESimLogKind::End, *R, 2);                      // 2 = interrompu
	R->State.Activity = FNpcActivity();                          // EndEventSeq = 0 : son evenement de fin sera ignore
}

void LeaveDailyLife(FSimWorld& World, FNpcId Id)
{
	FNpcRecord* R = World.FindNpc(Id);
	if (!R) { return; }
	FNpcActivity& A = R->State.Activity;
	if (A.Type == ENpcActivity::Carry)
	{
		FSimLocation* Loc = SimStock::Find(World, A.Location);    // la course n'aura pas lieu : rien n'avait encore bouge
		if (Loc && Loc->Errands > 0) { --Loc->Errands; }
	}
	if (DLOccupiesPlace(A.Type))
	{
		if (FSimLocation* Loc = SimStock::Find(World, A.Location)) { Loc->Occupants = FMath::Max(0, Loc->Occupants - 1); }
	}
	// Les entrees deja prises restent consommees : la conservation tient (le compteur l'a note).
	A = FNpcActivity();                                        // EndEventSeq = 0 : son evenement de fin sera ignore
}

void EnableDailyLife(FSimWorld& World)
{
	if (World.bDailyLifeEnabled)
	{
		return;
	}
	if (World.Catalog.IsValid())
	{
		if (World.StocksSeededAt != World.Now)
		{
			// « L'histoire » a fait passer des annees sans que personne mange ni seme. Les stocks de depart etaient ceux d'une autre saison
			// et les foyers ont change : on recommence, a la date d'aujourd'hui.
			for (FSimLocation& L : World.Locations) { L.Stock.Empty(); L.Money = 0; }
			World.Animals.Empty();
			World.Flocks.Empty();
			World.Commons = FSimCommons();
			World.bTradesSeeded = false;
			for (FSimGoodLedger& L : World.Ledger) { L.Initial = L.Produced = L.Consumed = L.Destroyed = 0; }
			for (FSimParcel& P : World.Parcels) { InitParcelSoles(World, P, true); }
			World.SoilWaterTenthMm = ReplaySoilWater(World);
			World.bStocksSeeded = false;
			SeedInitialStocks(World);
			World.InitialMoneyTotal = TotalMoney(World);
		}
		ScheduleEvent(World, NextTimeOfDay(World.Now, 3 * SimTime::Hour), ESimEventType::VillageDay, FNpcId());
	}
	World.bDailyLifeEnabled = true;
	BondOnDailyLifeEnabled(World);                             // phase 8 : liens de depart, AVANT les premieres activites
	CoupleOnDailyLifeEnabled(World);                           // phase 8 : les recherches de conjoint avancent
	HealthOnDailyLifeEnabled(World);                           // phase 8 : la variole a deja circule
	TownOnDailyLifeEnabled(World);                             // phase 10D : les villes de la region
	SeedFaiths(World);                                         // phase 11A : chacun garde la foi qu'il avait, et recoit une ecole
	// Ordre du TABLEAU ; un flux par PNJ, derive de son Id : ajouter un PNJ ne change pas les autres.
	for (int32 i = 0; i < World.Population.Num(); ++i)
	{
		const FNpcRecord& R = World.Population[i];
		if (!IsSimulatedNpc(R)) { continue; }
		const FNpcId Id = R.Identity.Id;
		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::DailyLifeStart), Id.Value));
		// Besoins de depart varies : sinon tout le village a faim a la meme minute.
		FNpcRecord& M = World.Population[i];
		M.Needs[(int32)ENeed::Hunger].SetValue((int32)Rng.RangeInt(0, 400), World.Now);
		M.Needs[(int32)ENeed::Fatigue].SetValue((int32)Rng.RangeInt(0, 500), World.Now);
		M.Needs[(int32)ENeed::Thirst].SetValue((int32)Rng.RangeInt(0, 300), World.Now);
		M.Needs[(int32)ENeed::Stress].SetValue((int32)Rng.RangeInt(0, 300), World.Now);
		StartNextActivity(World, Id, Rng);                     // aucun Add dans Population : M reste valide
	}
}

// =====================================================================
//  Stocks de depart (tuto 0.4, etape 7). Scenario PROVISOIRE ecrit ici ; il ira dans un fichier
//  de donnees comme le catalogue. Les noms ne sont cherches qu'ICI, a la creation, jamais pendant le tick.
// =====================================================================
void SeedInitialStocks(FSimWorld& World)
{
	if (World.bStocksSeeded || !World.Catalog.IsValid())
	{
		return;
	}
	RebuildDailyLifeDerived(World);                            // indices resolus, compteurs prets
	CountMouths(World);
	JoinKin(World);                                            // avant de partager : qui n'a ni terre ni metier vit chez les siens
	const FEconomyRules& E = World.Economy;
	auto Give = [&World](FSimLocation& L, FGoodIndex Good, int32 Quantity)
	{
		if (!Good.IsValid() || Quantity <= 0) { return; }
		SimStock::Add(World, L, Good, Quantity);
		if (FSimGoodLedger* Ledger = SimStock::Ledger(World, Good)) { Ledger->Initial += Quantity; }
	};

	// 1) Les ateliers : de quoi commencer, une caisse. Les marchandises absentes du catalogue sont signalees.
	struct FSeedLine { const TCHAR* PlaceType; const TCHAR* Good; int32 Quantity; };
	static const FSeedLine Scenario[] =
	{
		{ TEXT("Forge"),    TEXT("Fer"),     6 },  { TEXT("Forge"), TEXT("Charbon"), 10 },
		{ TEXT("Forge"),    TEXT("Marteau"), 1 },  { TEXT("Forge"), TEXT("Pince"),    1 },
		{ TEXT("Mine"),     TEXT("Pioche"),  2 },
		{ TEXT("WoodCamp"), TEXT("Hache"),   2 },
		{ TEXT("Farm"),     TEXT("Faux"),    2 },  { TEXT("Farm"),  TEXT("Charrue"),  1 },
		{ TEXT("Tavern"),   TEXT("Ble"),    12 },  { TEXT("Tavern"), TEXT("Biere"),  20 },
	};
	for (FSimLocation& Loc : World.Locations)
	{
		for (const FSeedLine& S : Scenario)
		{
			if (Loc.PlaceType != FName(S.PlaceType)) { continue; }
			const FGoodIndex Good = World.Catalog->FindGood(FName(S.Good));
			if (!Good.IsValid()) { UE_LOG(LogSimDailyLife, Warning, TEXT("Scenario : marchandise '%s' absente du catalogue"), S.Good); }
			Give(Loc, Good, S.Quantity);
		}
		if (Loc.Kind == ELocationKind::Workplace && Loc.Id != World.Eco.Hall && !FindParcel(World, Loc.Id)) { Loc.Money += E.StartShopBox; }
	}

	// 2) Les maisons. Un foyer paysan a le grain de sa derniere moisson : jusqu'a la prochaine, plus les semences et l'avoine des betes.
	const int32 HomeDays = DaysToNewGrain(World.Farm, World.Now) + E.HomeSafetyDays;
	const int32 Days = DaysToNewGrain(World.Farm, World.Now) + E.SafetyDays;
	const FGoodIndex Wheat = World.Eco.Crop[(int32)ECrop::Wheat];
	for (FSimLocation& Loc : World.Locations)
	{
		if (Loc.Kind != ELocationKind::House || Loc.Mouths == 0) { continue; }
		Loc.Money += (int64)E.StartPursePerMouth * Loc.Mouths;
		if (World.Eco.Foods.Num() > 0) { Give(Loc, World.Eco.Foods[0], 2 * Loc.Mouths); }
		Give(Loc, World.Eco.Wood, 3 + Loc.Mouths * E.WoodPer100MouthsDay * E.WoodHighDays / 100);
		const FSimParcel* Parcel = FindParcel(World, Loc.Id);
		const int32 GrainDays = Parcel ? HomeDays : FMath::Min(Days, E.FoodHighDays);
		const int32 GrainKg = (int32)((int64)Loc.Mouths * E.FoodGramsPerDay * GrainDays / 1000);
		Give(Loc, Wheat, GrainKg * 7 / 10);
		Give(Loc, World.Eco.Crop[(int32)ECrop::Legumes], GrainKg - GrainKg * 7 / 10);
		if (!Parcel) { continue; }
		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::FarmStart), Loc.Id.Value));
		if (World.Eco.Team.IsValid() && Rng.ChancePerMille(World.Farm.StartTeamPerMille))
		{
			// De tous les ages : sinon toutes les betes du village mourraient la meme annee.
			const int32 OldAge = FMath::Max(2, World.Catalog->Good(World.Eco.Team).MaxDurability);
			for (int32 k = 0; k < World.Farm.KeepAnimals; ++k) { SimStock::AddWorn(World, Loc, World.Eco.Team, 1, (int32)Rng.RangeInt(2, OldAge)); }
			if (FSimGoodLedger* Ledger = SimStock::Ledger(World, World.Eco.Team)) { Ledger->Initial += World.Farm.KeepAnimals; }
			Give(Loc, World.Eco.Crop[(int32)ECrop::Oats], FeedReserveKg(World, Loc));
		}
		for (int32 c = 1; c < (int32)ECrop::Count; ++c) { Give(Loc, World.Eco.Crop[c], SeedReserveKg(World, *Parcel, (ECrop)c)); }
	}

	SeedAnimals(World);                                        // phase 10A
	SeedTrades(World);

	// 3) La halle : de quoi mener les foyers sans terre jusqu'a la moisson, et de tout un peu.
	if (FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall))
	{
		Hall->Money += (int64)E.StartHallPerMouth * World.MouthsTotal;
		Give(*Hall, Wheat, (int32)((int64)World.MouthsWithoutLand * E.FoodGramsPerDay * Days / 1000 * E.StartHallReserves));
		for (int32 g = 0; g < World.Eco.HallTarget.Num(); ++g)
		{
			const int32 PerHundred = World.Eco.HallTarget[g];
			if (PerHundred > 0) { Give(*Hall, FGoodIndex::Make(g), FMath::Max(1, PerHundred * World.MouthsTotal / 100)); }
		}
	}
	CountGrainToFind(World);
	World.bStocksSeeded = true;
	World.StocksSeededAt = World.Now;
}

// =====================================================================
//  Derive : tout ce qui se recalcule depuis l'etat sauvegarde + le catalogue
// =====================================================================
void RebuildDailyLifeDerived(FSimWorld& World)
{
	const FSimCatalog* Cat = World.Catalog.Get();

	for (FSimJobDef& Job : World.Jobs)
	{
		Job.CatalogJobIndex = (Cat && !Job.CatalogJob.IsNone()) ? Cat->FindJob(Job.CatalogJob) : FCatalogJobIndex();
		if (Cat && !Job.CatalogJob.IsNone() && !Job.CatalogJobIndex.IsValid())
		{
			UE_LOG(LogSimDailyLife, Warning, TEXT("Metier %s : ligne '%s' absente du catalogue"), *Job.Name, *Job.CatalogJob.ToString());
		}
	}

	World.RelaxLocation = FLocationId();
	FIntVector Houses = FIntVector::ZeroValue;                 // X et Y : somme des positions, Z : nombre. Un village tient dans 32 bits
	for (FSimLocation& Loc : World.Locations)
	{
		Loc.Occupants = 0;
		Loc.Errands = 0;
		if (Loc.Kind == ELocationKind::House) { Houses += FIntVector(Loc.PositionMeters.X, Loc.PositionMeters.Y, 1); }
		Loc.PlaceTypeIndex = (Cat && !Loc.PlaceType.IsNone()) ? Cat->FindPlaceType(Loc.PlaceType) : FPlaceTypeIndex();
		if (!World.RelaxLocation.IsValid() && Loc.PlaceType == FName(TEXT("Tavern")))
		{
			World.RelaxLocation = Loc.Id;
		}
		for (FSimStockLine& Line : Loc.Stock)
		{
			Line.GoodIndex = Cat ? Cat->FindGood(Line.Good) : FGoodIndex();
			if (Cat && !Line.GoodIndex.IsValid())
			{
				UE_LOG(LogSimDailyLife, Warning, TEXT("Lieu %u : marchandise '%s' absente du catalogue actuel"), Loc.Id.Value, *Line.Good.ToString());
			}
		}
	}

	ResolveMarketGoods(World);

	// Compteurs : un par marchandise du catalogue, retrouves PAR NOM (la sauvegarde les range par nom).
	World.LedgerByGood.Reset();
	if (Cat)
	{
		World.LedgerByGood.Init(INDEX_NONE, Cat->Goods.Num());
		for (int32 g = 0; g < Cat->Goods.Num(); ++g)
		{
			int32 Found = World.Ledger.IndexOfByPredicate([&](const FSimGoodLedger& L) { return L.Good == Cat->Goods[g].Id; });
			if (Found == INDEX_NONE)
			{
				FSimGoodLedger L;
				L.Good = Cat->Goods[g].Id;
				Found = World.Ledger.Add(L);
			}
			World.LedgerByGood[g] = Found;
		}
		World.DrinkGood = Cat->FindGood(TEXT("Biere"));
	}
	else
	{
		World.DrinkGood = FGoodIndex();
	}

	// Activites en cours : indice de recette, places occupees.
	for (FNpcRecord& R : World.Population)
	{
		FNpcActivity& A = R.State.Activity;
		A.RecipeIndex = (Cat && !A.Recipe.IsNone()) ? Cat->FindRecipe(A.Recipe) : FRecipeIndex();
		if (IsSimulatedNpc(R) && DLOccupiesPlace(A.Type))
		{
			if (FSimLocation* Loc = SimStock::Find(World, A.Location)) { ++Loc->Occupants; }
		}
		if (IsSimulatedNpc(R) && A.Type == ENpcActivity::Carry)
		{
			if (FSimLocation* Loc = SimStock::Find(World, A.Location)) { ++Loc->Errands; }
		}
	}
	World.VillageCenterMeters = Houses.Z > 0 ? FIntPoint(Houses.X / Houses.Z, Houses.Y / Houses.Z) : FIntPoint::ZeroValue;
	RebuildEconomyIndex(World);
	SumMouths(World);
}

// =====================================================================
//  Invariants (tuto 0.7, etape 3) : la simulation se verifie elle-meme.
// =====================================================================
bool CheckSimInvariants(const FSimWorld& World, FString& OutError)
{
	// 1) Conservation : pour chaque marchandise, stock = initial + produit - consomme - detruit.
	if (World.Catalog.IsValid())
	{
		const int32 NumGoods = World.Catalog->Goods.Num();
		TArray<int64> Totals;
		Totals.SetNumZeroed(NumGoods);
		for (const FSimLocation& Loc : World.Locations)
		{
			for (const FSimStockLine& Line : Loc.Stock)
			{
				if (!Line.GoodIndex.IsValid())
				{
					OutError = FString::Printf(TEXT("Lieu %u : ligne de stock '%s' sans indice"), Loc.Id.Value, *Line.Good.ToString());
					return false;
				}
				if (Line.Quantity <= 0)
				{
					OutError = FString::Printf(TEXT("Lieu %u : ligne de stock '%s' vide ou negative (%d)"), Loc.Id.Value, *Line.Good.ToString(), Line.Quantity);
					return false;
				}
				Totals[Line.GoodIndex.Value] += Line.Quantity;
			}
		}
		for (const FSimStall& S : World.Stalls)                    // phase 10B : sur la place, ou dans un panier
		{
			for (const TArray<FSimStockLine>* Lines : { &S.Stock, &S.Basket }) { for (const FSimStockLine& Line : *Lines) { if (Line.GoodIndex.IsValid()) { Totals[Line.GoodIndex.Value] += Line.Quantity; } } }
		}
		for (const FSimPlayerGood& G : World.PlayerGoods)          // phase 9C : dans le sac d'un joueur, un bien existe toujours
		{
			const FGoodIndex Good = World.Catalog->FindGood(G.Good);
			if (Good.IsValid()) { Totals[Good.Value] += G.Quantity; }
		}
		for (const FSimTown& T : World.Towns) { for (int32 g = 0; g < FMath::Min(NumGoods, T.Stock.Num()); ++g) { Totals[g] += T.Stock[g]; } }   // phase 10D
		for (int32 g = 0; g < NumGoods; ++g)
		{
			if (!World.LedgerByGood.IsValidIndex(g) || !World.Ledger.IsValidIndex(World.LedgerByGood[g]))
			{
				OutError = FString::Printf(TEXT("Marchandise %s : pas de compteur"), *World.Catalog->Goods[g].Id.ToString());
				return false;
			}
			const FSimGoodLedger& L = World.Ledger[World.LedgerByGood[g]];
			const int64 Expected = L.Initial + L.Produced - L.Consumed - L.Destroyed;
			if (Totals[g] != Expected)
			{
				OutError = FString::Printf(TEXT("Conservation : %s en stock = %lld, attendu %lld (initial %lld + produit %lld - consomme %lld - detruit %lld)"),
					*L.Good.ToString(), Totals[g], Expected, L.Initial, L.Produced, L.Consumed, L.Destroyed);
				return false;
			}
		}
	}

	// 2) L'argent total ne change pas : il passe d'une bourse a l'autre, rien ne le cree ni ne le detruit.
	const int64 Money = TotalMoney(World);
	if (Money != World.InitialMoneyTotal)
	{
		OutError = FString::Printf(TEXT("Argent : total %lld, attendu %lld"), Money, World.InitialMoneyTotal);
		return false;
	}

	if (!ValidateCouples(World, OutError)) { return false; }     // phase 8 : des adultes, une seule frequentation chacun
	if (!ValidateHeard(World, OutError) || !ValidateFaith(World, OutError) || !ValidateRealm(World, OutError) || !ValidateSociety(World, OutError) || !ValidateLegends(World, OutError) || !ValidateFeasts(World, OutError) || !ValidateDisasters(World, OutError)) { return false; }
	if (!ValidateHealth(World, OutError) || !ValidateFamily(World, OutError) || !ValidateTalk(World, OutError) || !ValidateConflicts(World, OutError) || !ValidateInjuries(World, OutError) || !ValidateTheft(World, OutError) || !ValidateFires(World, OutError) || !ValidatePlots(World, OutError) || !ValidateJustice(World, OutError) || !ValidateOutlaws(World, OutError) || !ValidateCraft(World, OutError) || !ValidateAnimals(World, OutError) || !ValidateTrades(World, OutError) || !ValidateDebts(World, OutError) || !ValidateMarket(World, OutError) || !ValidateHires(World, OutError) || !ValidateOrders(World, OutError) || !ValidateLord(World, OutError) || !ValidateCrisis(World, OutError) || !ValidateCountry(World, OutError) || !ValidateTowns(World, OutError) || !ValidateJourneys(World, OutError) || !ValidateAdventure(World, OutError) || !ValidatePlayers(World, OutError) || !ValidatePlayerTrade(World, OutError)) { return false; }

	// 3) Poignees valides, un seul endroit a la fois, une activite pour chaque PNJ quand la vie quotidienne tourne.
	TArray<int32> Occupants;
	Occupants.SetNumZeroed(World.Locations.Num());
	TArray<int32> Errands;
	Errands.SetNumZeroed(World.Locations.Num());
	for (const FNpcRecord& R : World.Population)
	{
		const uint32 Id = R.Identity.Id.Value;
		const FNpcId Links[3] = { R.Identity.Father, R.Identity.Mother, R.State.Spouse };
		for (const FNpcId& Link : Links)
		{
			if (Link.IsValid() && World.FindNpc(Link) == nullptr)
			{
				OutError = FString::Printf(TEXT("%u : lien vers %u, dossier introuvable"), Id, Link.Value);
				return false;
			}
		}
		if (!IsSimulatedNpc(R)) { continue; }
		if (!FindLocation(World, R.State.Home) || !FindLocation(World, R.State.CurrentLocation))
		{
			OutError = FString::Printf(TEXT("%u : maison ou position invalide"), Id);
			return false;
		}
		if (R.State.Job.IsValid() && FindJob(World, R.State.Job) == nullptr)
		{
			OutError = FString::Printf(TEXT("%u : metier %u inconnu"), Id, R.State.Job.Value);
			return false;
		}
		if (World.bDailyLifeEnabled)
		{
			const FNpcActivity& A = R.State.Activity;
			if (A.Type == ENpcActivity::None || A.EndEventSeq == 0)
			{
				OutError = FString::Printf(TEXT("%u : vivant sans activite"), Id);
				return false;
			}
			if (!FindLocation(World, A.Location) || A.End < World.Now || A.Arrive < A.Start || A.End < A.Arrive)
			{
				OutError = FString::Printf(TEXT("%u : activite incoherente (%s)"), Id, *FormatActivity(World, R.Identity.Id));
				return false;
			}
			if (DLOccupiesPlace(A.Type)) { ++Occupants[(int32)A.Location.Value - 1]; }
			if (A.Type == ENpcActivity::Carry) { ++Errands[(int32)A.Location.Value - 1]; }
		}
	}

	// 4) Aucun lieu ne depasse sa capacite ; le compteur derive est juste.
	for (int32 i = 0; i < World.Locations.Num(); ++i)
	{
		const FSimLocation& Loc = World.Locations[i];
		if (Loc.Occupants != Occupants[i])
		{
			OutError = FString::Printf(TEXT("Lieu %u : compteur d'occupants %d, recompte %d"), Loc.Id.Value, Loc.Occupants, Occupants[i]);
			return false;
		}
		if ((int32)Loc.Errands != Errands[i])
		{
			OutError = FString::Printf(TEXT("Lieu %u : compteur de courses %d, recompte %d"), Loc.Id.Value, (int32)Loc.Errands, Errands[i]);
			return false;
		}
		if (World.Catalog.IsValid() && Loc.PlaceTypeIndex.IsValid())
		{
			const int32 Cap = PlaceCapacity(World, Loc);
			// Les ateliers retrecissent avec la ville : ceux qui y sont finissent leur seance. Seul un champ a une limite stricte.
			if (Cap > 0 && Occupants[i] > Cap && FindParcel(World, Loc.Id))
			{
				OutError = FString::Printf(TEXT("Lieu %u (%s) : %d occupants pour %d places"), Loc.Id.Value, *Loc.PlaceType.ToString(), Occupants[i], Cap);
				return false;
			}
		}
	}

	// 5) Une terre par foyer, aucune cellule a deux foyers.
	if (!ValidateParcels(World, OutError)) { return false; }
	if (!ValidateTenure(World, OutError)) { return false; }                // ni friche sous un champ, ni champ mal marque
	if (!ValidateBeliefs(World, OutError)) { return false; }               // une seule case de croyances par maison

	// 6) La file ne designe que des dossiers existants.
	for (const FSimEvent& E : World.EventHeap)
	{
		if ((E.Primary.IsValid() && !World.FindNpc(E.Primary)) || (E.Secondary.IsValid() && !World.FindNpc(E.Secondary)))
		{
			OutError = FString::Printf(TEXT("Evenement %llu : personnage introuvable"), E.Seq);
			return false;
		}
	}
	return true;
}

// =====================================================================
//  Empreinte et resume quotidien (tuto 0.6)
// =====================================================================
uint64 ComputeSimWorldFingerprint(FSimWorld& World)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_Fingerprint);
	TArray<uint8> Bytes;
	FMemoryWriter Writer(Bytes, /*bIsPersistent*/ true);
	SerializeSimWorld(Writer, World);                          // le MEME format que la sauvegarde : un champ oublie se voit
	return CityHash64(reinterpret_cast<const char*>(Bytes.GetData()), (uint32)Bytes.Num());
}

void ResetDailyStats(FSimWorld& World)
{
	FMemory::Memzero(World.DailyActions, sizeof(World.DailyActions));
	World.DailyRecipes = 0;
}

FString DailySummaryCsvHeader(const FSimWorld& World)
{
	FString H = TEXT("Jour;Vivants;Argent;Recettes");
	for (int32 a = 1; a < (int32)ENpcActivity::Count; ++a)
	{
		H += FString::Printf(TEXT(";%s"), ActivityName((ENpcActivity)a));
	}
	if (World.Catalog.IsValid())
	{
		for (const FSimGoodDef& G : World.Catalog->Goods) { H += TEXT(";") + G.Id.ToString(); }
	}
	return H;
}

FString DailySummaryCsvRow(const FSimWorld& World, int64 Day)
{
	int32 Alive = 0;
	const int64 Money = TotalMoney(World);
	for (const FNpcRecord& R : World.Population) { Alive += IsSimulatedNpc(R) ? 1 : 0; }
	FString Row = FString::Printf(TEXT("%lld;%d;%lld;%d"), Day, Alive, Money, World.DailyRecipes);
	for (int32 a = 1; a < (int32)ENpcActivity::Count; ++a)
	{
		Row += FString::Printf(TEXT(";%d"), World.DailyActions[a]);
	}
	if (World.Catalog.IsValid())
	{
		TArray<int64> Totals;
		Totals.SetNumZeroed(World.Catalog->Goods.Num());
		for (const FSimLocation& Loc : World.Locations)
		{
			for (const FSimStockLine& Line : Loc.Stock)
			{
				if (Line.GoodIndex.IsValid()) { Totals[Line.GoodIndex.Value] += Line.Quantity; }
			}
		}
		for (const int64 T : Totals) { Row += FString::Printf(TEXT(";%lld"), T); }
	}
	return Row;
}

// =====================================================================
//  Debug
// =====================================================================
const TCHAR* ActivityName(ENpcActivity Activity)
{
	switch (Activity)
	{
	case ENpcActivity::None:  return TEXT("Aucune");
	case ENpcActivity::Idle:  return TEXT("Attendre");
	case ENpcActivity::Sleep: return TEXT("Dormir");
	case ENpcActivity::Work:  return TEXT("Travailler");
	case ENpcActivity::Eat:   return TEXT("Manger");
	case ENpcActivity::Relax: return TEXT("Detente");
	case ENpcActivity::Carry: return TEXT("Porter");
	case ENpcActivity::Visit: return TEXT("Visite");
	case ENpcActivity::Flee:  return TEXT("Fuir");
	case ENpcActivity::Mourn:    return TEXT("Cimetiere");
	case ENpcActivity::Binge:    return TEXT("Boire");
	case ENpcActivity::Quarrel:  return TEXT("Dispute");
	case ENpcActivity::RunAway:  return TEXT("Fuguer");
	case ENpcActivity::Collapse: return TEXT("Effondre");
	case ENpcActivity::Play:     return TEXT("Jouer");
	case ENpcActivity::Care:     return TEXT("Soigner");
	case ENpcActivity::Steal:    return TEXT("Voler");
	case ENpcActivity::Held:     return TEXT("Prisonnier");
	case ENpcActivity::Forage:   return TEXT("Glaner");
	case ENpcActivity::Trade:    return TEXT("Marche");
	case ENpcActivity::HireWait: return TEXT("Attendre un patron");
	case ENpcActivity::Travel:   return TEXT("Voyager");
	case ENpcActivity::School:   return TEXT("Ecole");
	case ENpcActivity::Serve:    return TEXT("Servir");
	case ENpcActivity::Ceremony: return TEXT("Ceremonie");
	case ENpcActivity::Assembly: return TEXT("Assemblee");
	case ENpcActivity::Feast:    return TEXT("Fete");
	case ENpcActivity::React:    return TEXT("Reagir au danger");
	case ENpcActivity::Rescue:   return TEXT("Creuser dans les gravats");
	case ENpcActivity::Trapped:  return TEXT("Sous les gravats");
	default:                  return TEXT("?");
	}
}

FString FormatActivity(const FSimWorld& World, FNpcId Id)
{
	const FNpcRecord* R = World.FindNpc(Id);
	if (!R) { return FString::Printf(TEXT("%u : inconnu"), Id.Value); }
	const FNpcActivity& A = R->State.Activity;
	const FSimTime EndOfDay = TimeOfDay(A.End);
	FString Text = FString::Printf(TEXT("%u : %s au lieu %u jusqu'au jour %lld a %02lld:%02lld"),
		Id.Value, ActivityName(A.Type), A.Location.Value, A.End / SimTime::Day, EndOfDay / SimTime::Hour, (EndOfDay % SimTime::Hour) / 60);
	if (A.Via.IsValid()) { Text += FString::Printf(TEXT(", en passant par le lieu %u"), A.Via.Value); }
	if (!A.Recipe.IsNone()) { Text += FString::Printf(TEXT(" (%s)"), *A.Recipe.ToString()); }
	return Text;
}

FArchive& operator<<(FArchive& Ar, FSimGoodLedger& Ledger)
{
	SimArchive::SerializeName(Ar, Ledger.Good);                // par NOM, jamais par indice
	Ar << Ledger.Initial;
	Ar << Ledger.Produced;
	Ar << Ledger.Consumed;
	Ar << Ledger.Destroyed;
	return Ar;
}
