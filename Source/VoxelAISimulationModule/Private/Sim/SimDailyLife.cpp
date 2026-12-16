#include "Sim/SimDailyLife.h"
#include "Sim/SimWorld.h"
#include "Sim/SimUtility.h"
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

	FSimLocation* DLLocation(FSimWorld& W, FLocationId Id)
	{
		const int32 Index = (int32)Id.Value - 1;
		return (Id.IsValid() && W.Locations.IsValidIndex(Index)) ? &W.Locations[Index] : nullptr;
	}

	// Les activites qui OCCUPENT une place du lieu (capacite). Dormir chez soi ou attendre n'en prennent pas.
	bool DLOccupiesPlace(ENpcActivity Type)
	{
		return Type == ENpcActivity::Work || Type == ENpcActivity::Relax;
	}

	const int32* DLRatesFor(const FDailyLifeRules& Rules, ENpcActivity Type)
	{
		switch (Type)
		{
		case ENpcActivity::Sleep: return Rules.RatesSleep;
		case ENpcActivity::Work:  return Rules.RatesWork;
		case ENpcActivity::Eat:   return Rules.RatesEat;
		case ENpcActivity::Relax: return Rules.RatesRelax;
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

	// --- Stocks ---
	FSimGoodLedger* DLLedger(FSimWorld& W, FGoodIndex Good)
	{
		if (!Good.IsValid() || !W.LedgerByGood.IsValidIndex(Good.Value)) { return nullptr; }
		const int32 Index = W.LedgerByGood[Good.Value];
		return W.Ledger.IsValidIndex(Index) ? &W.Ledger[Index] : nullptr;
	}

	/** Ajoute Quantity unites. Un OUTIL (MaxDurability > 0) = une ligne par unite, durabilite pleine. */
	void DLAddStock(FSimWorld& W, FSimLocation& Loc, FGoodIndex Good, int32 Quantity)
	{
		if (!W.Catalog.IsValid() || !Good.IsValid() || Quantity <= 0) { return; }
		const FSimGoodDef& Def = W.Catalog->Good(Good);
		if (Def.MaxDurability > 0)
		{
			for (int32 i = 0; i < Quantity; ++i)
			{
				FSimStockLine& Line = Loc.Stock.AddDefaulted_GetRef();
				Line.Good = Def.Id;
				Line.GoodIndex = Good;
				Line.Quantity = 1;
				Line.Durability = Def.MaxDurability;
			}
			return;
		}
		for (FSimStockLine& Line : Loc.Stock)          // ordre du tableau : deterministe
		{
			if (Line.GoodIndex == Good)
			{
				Line.Quantity += Quantity;
				return;
			}
		}
		FSimStockLine& Line = Loc.Stock.AddDefaulted_GetRef();
		Line.Good = Def.Id;
		Line.GoodIndex = Good;
		Line.Quantity = Quantity;
	}

	/** Retire jusqu'a Quantity unites ; renvoie ce qui a vraiment ete retire. Les lignes vides disparaissent. */
	int32 DLTakeStock(FSimLocation& Loc, FGoodIndex Good, int32 Quantity)
	{
		int32 Taken = 0;
		for (int32 i = 0; i < Loc.Stock.Num() && Taken < Quantity; )
		{
			FSimStockLine& Line = Loc.Stock[i];
			if (Line.GoodIndex != Good) { ++i; continue; }
			const int32 Take = FMath::Min(Line.Quantity, Quantity - Taken);
			Line.Quantity -= Take;
			Taken += Take;
			if (Line.Quantity <= 0) { Loc.Stock.RemoveAt(i); }   // RemoveAt garde l'ordre des autres lignes
			else { ++i; }
		}
		return Taken;
	}

	/** Premiere ligne d'outil qui porte le bit demande (ordre du tableau). */
	int32 DLFindTool(const FSimWorld& W, const FSimLocation& Loc, int32 TagBit)
	{
		const uint64 Bit = uint64(1) << TagBit;
		for (int32 i = 0; i < Loc.Stock.Num(); ++i)
		{
			const FSimStockLine& Line = Loc.Stock[i];
			if (Line.GoodIndex.IsValid() && Line.Quantity > 0 && (W.Catalog->Good(Line.GoodIndex).ToolMask & Bit) != 0)
			{
				return i;
			}
		}
		return INDEX_NONE;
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
		A.Arrive = W.Now + TravelTime(W, A.From, A.Location);
		const int32 Minutes = FMath::Max(Choice.DurationMinutes, W.DailyLife.MinActivityMinutes);
		A.End = A.Arrive + Minutes * DLMinute;

		// Travail : les ENTREES sont prises tout de suite (c'est une reservation : deux forgerons ne peuvent pas
		// compter sur le meme fer). Les SORTIES arriveront a la fin. Les compteurs suivent ce qui a VRAIMENT ete pris.
		if (A.Type == ENpcActivity::Work && Choice.Recipe.IsValid() && W.Catalog.IsValid())
		{
			const FSimRecipeDef& Recipe = W.Catalog->Recipe(Choice.Recipe);
			A.Recipe = Recipe.Id;
			A.RecipeIndex = Choice.Recipe;
			if (FSimLocation* Loc = DLLocation(W, A.Location))
			{
				for (const FSimQuantity& In : Recipe.Inputs)
				{
					const int32 Taken = DLTakeStock(*Loc, In.Good, In.Quantity);
					if (FSimGoodLedger* L = DLLedger(W, In.Good)) { L->Consumed += Taken; }
				}
			}
		}
		if (DLOccupiesPlace(A.Type))
		{
			if (FSimLocation* Loc = DLLocation(W, A.Location)) { ++Loc->Occupants; }
		}

		// Les besoins changent de RYTHME : la valeur continue d'etre calculee a la lecture (tuto 0.5, etape 3).
		const int32* Rates = DLRatesFor(W.DailyLife, A.Type);
		for (int32 n = 0; n < (int32)ENeed::Count; ++n)
		{
			R.Needs[n].SetRate(Rates[n], W.Now);
		}

		A.EndEventSeq = ScheduleEvent(W, A.End, ESimEventType::ActivityEnd, R.Identity.Id);
		++W.DailyActions[(int32)A.Type];
		DLLog(W, ESimLogKind::Start, R, 0);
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
bool IsSimulatedNpc(const FNpcRecord& Record)
{
	return Record.State.bAlive && Record.Identity.Kind == ENpcKind::Npc;
}

bool IsInWorld(const FNpcRecord& Record)
{
	if (!Record.State.bAlive) { return false; }
	return Record.Identity.Kind == ENpcKind::Npc || Record.State.bPresent;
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
	if (!Loc) { return 0; }
	int32 Total = 0;
	for (const FSimStockLine& Line : Loc->Stock)
	{
		if (Line.GoodIndex == Good) { Total += Line.Quantity; }
	}
	return Total;
}

int32 FreePlaces(const FSimWorld& World, FLocationId Location)
{
	const FSimLocation* Loc = FindLocation(World, Location);
	if (!Loc) { return 0; }
	if (!World.Catalog.IsValid() || !Loc->PlaceTypeIndex.IsValid()) { return MAX_int32; }
	const int32 Capacity = World.Catalog->PlaceType(Loc->PlaceTypeIndex).Capacity;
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
		if (DLFindTool(World, *Loc, Tool.TagBit) == INDEX_NONE) { return false; }
	}
	return true;
}

FRecipeIndex FindRunnableRecipe(const FSimWorld& World, const FNpcRecord& Record, FLocationId& OutWorkplace)
{
	OutWorkplace = FLocationId();
	if (!World.Catalog.IsValid()) { return FRecipeIndex(); }
	const FSimJobDef* Job = FindJob(World, Record.State.Job);
	if (!Job || !Job->CatalogJobIndex.IsValid()) { return FRecipeIndex(); }
	OutWorkplace = FindWorkplaceOf(World, Record);
	if (!OutWorkplace.IsValid() || FreePlaces(World, OutWorkplace) <= 0) { return FRecipeIndex(); }
	const FSimParcel* Parcel = Job->bWorksLand ? FindParcel(World, OutWorkplace) : nullptr;
	for (const FRecipeIndex R : World.Catalog->Job(Job->CatalogJobIndex).Recipes)   // ordre du fichier : deterministe
	{
		// Cultiver une terre qui a deja recu tout son travail du jour ne rapporterait rien : l'action n'existe pas.
		const FSimRecipeDef& Recipe = World.Catalog->Recipe(R);
		if (Parcel && Recipe.bExtraction && !HasParcelWork(World, *Parcel, Recipe.DurationMinutes)) { continue; }
		if (CanRunRecipe(World, OutWorkplace, R)) { return R; }
	}
	return FRecipeIndex();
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
	// 2) Sinon il mange s'il a faim (chez lui).
	if (Record.Needs[(int32)ENeed::Hunger].ValueAt(Now) >= Rules.HungryThreshold)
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
	const FSimActivityChoice Choice = World.DailyLife.bUseUtility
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

	// Etape 2 : appliquer les effets de l'activite terminee.
	FNpcActivity& A = R->State.Activity;
	R->State.CurrentLocation = A.Location;                     // il est arrive, et il y est encore
	FSimLocation* Loc = DLLocation(World, A.Location);
	int32 Detail = 0;

	switch (A.Type)
	{
	case ENpcActivity::Work:
		if (Loc && A.RecipeIndex.IsValid() && World.Catalog.IsValid())
		{
			const FSimRecipeDef& Recipe = World.Catalog->Recipe(A.RecipeIndex);
			// Sur une parcelle, ce qu'on tire du sol depend de la TERRE, du travail et de la saison (SimLand.h), pas du catalogue.
			// Partout ailleurs, la recette donne ses quantites.
			const bool bFromLand = Recipe.bExtraction && FindParcel(World, A.Location) != nullptr;
			const int32 Harvest = bFromLand ? HarvestParcel(World, A.Location, (int32)((A.End - A.Arrive) / DLMinute)) : 0;
			for (const FSimQuantity& Out : Recipe.Outputs)
			{
				const int32 Quantity = bFromLand ? Harvest : Out.Quantity;
				DLAddStock(World, *Loc, Out.Good, Quantity);
				if (FSimGoodLedger* L = DLLedger(World, Out.Good)) { L->Produced += Quantity; }
			}
			// Outils uses, PAS consommes. Use jusqu'a zero : casse (compte comme "detruit").
			for (const FSimToolNeed& Tool : Recipe.Tools)
			{
				const int32 Line = DLFindTool(World, *Loc, Tool.TagBit);
				if (Line == INDEX_NONE) { continue; }        // l'outil a disparu pendant le travail (casse par un autre)
				FSimStockLine& T = Loc->Stock[Line];
				T.Durability -= Tool.WearPerUse;
				if (T.Durability <= 0)
				{
					if (FSimGoodLedger* L = DLLedger(World, T.GoodIndex)) { L->Destroyed += T.Quantity; }
					Loc->Stock.RemoveAt(Line);
				}
			}
			++World.DailyRecipes;
			Detail = 1;
		}
		break;

	case ENpcActivity::Eat:
		if (Loc && World.FoodGood.IsValid() && DLTakeStock(*Loc, World.FoodGood, 1) == 1)
		{
			if (FSimGoodLedger* L = DLLedger(World, World.FoodGood)) { L->Consumed += 1; }
			R->Needs[(int32)ENeed::Hunger].SetValue(World.DailyLife.HungerAfterMeal, World.Now);
			Detail = 1;                                        // 0 = rien a manger : la faim reste
		}
		break;

	case ENpcActivity::Relax:
		if (Loc && World.DrinkGood.IsValid() && DLTakeStock(*Loc, World.DrinkGood, 1) == 1)
		{
			if (FSimGoodLedger* L = DLLedger(World, World.DrinkGood)) { L->Consumed += 1; }
			FNpcNeed& Stress = R->Needs[(int32)ENeed::Stress];
			Stress.SetValue(Stress.ValueAt(World.Now) - World.DailyLife.StressAfterBeer, World.Now);
			Detail = 1;
		}
		break;

	default:
		break;                                                 // dormir, attendre : les rythmes ont fait le travail
	}

	if (Loc && DLOccupiesPlace(A.Type))
	{
		Loc->Occupants = FMath::Max(0, Loc->Occupants - 1);   // la place se libere
	}
	DLLog(World, ESimLogKind::End, *R, Detail);

	// Etapes 3 et 4 : choisir et demarrer la suite.
	StartNextActivity(World, Event.Primary, Rng);
}

void LeaveDailyLife(FSimWorld& World, FNpcId Id)
{
	FNpcRecord* R = World.FindNpc(Id);
	if (!R) { return; }
	FNpcActivity& A = R->State.Activity;
	if (DLOccupiesPlace(A.Type))
	{
		if (FSimLocation* Loc = DLLocation(World, A.Location)) { Loc->Occupants = FMath::Max(0, Loc->Occupants - 1); }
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
	World.bDailyLifeEnabled = true;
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
	struct FSeedLine { const TCHAR* PlaceType; const TCHAR* Good; int32 Quantity; };
	static const FSeedLine Scenario[] =
	{
		{ TEXT("Forge"),    TEXT("Fer"),     6 },  { TEXT("Forge"), TEXT("Charbon"), 10 },
		{ TEXT("Forge"),    TEXT("Marteau"), 1 },  { TEXT("Forge"), TEXT("Pince"),    1 },
		{ TEXT("Mine"),     TEXT("Pioche"),  2 },
		{ TEXT("WoodCamp"), TEXT("Hache"),   2 },
		{ TEXT("Farm"),     TEXT("Faux"),    3 },  { TEXT("Farm"),  TEXT("Ble"),     20 },
		{ TEXT("Farm"),     TEXT("Bois"),   10 },
		{ TEXT("Tavern"),   TEXT("Ble"),    10 },  { TEXT("Tavern"), TEXT("Biere"),  10 },
		{ TEXT("House"),    TEXT("Pain"),    6 },
	};

	RebuildDailyLifeDerived(World);                            // indices resolus, compteurs prets
	for (FSimLocation& Loc : World.Locations)
	{
		for (const FSeedLine& S : Scenario)
		{
			if (Loc.PlaceType != FName(S.PlaceType)) { continue; }
			const FGoodIndex Good = World.Catalog->FindGood(FName(S.Good));
			if (!Good.IsValid())
			{
				UE_LOG(LogSimDailyLife, Warning, TEXT("Scenario : marchandise '%s' absente du catalogue"), S.Good);
				continue;
			}
			DLAddStock(World, Loc, Good, S.Quantity);
			if (FSimGoodLedger* L = DLLedger(World, Good)) { L->Initial += S.Quantity; }
		}
	}
	World.bStocksSeeded = true;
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
	for (FSimLocation& Loc : World.Locations)
	{
		Loc.Occupants = 0;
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
		World.FoodGood = Cat->FindGood(TEXT("Pain"));
		World.DrinkGood = Cat->FindGood(TEXT("Biere"));
	}
	else
	{
		World.FoodGood = FGoodIndex();
		World.DrinkGood = FGoodIndex();
	}

	// Activites en cours : indice de recette, places occupees.
	for (FNpcRecord& R : World.Population)
	{
		FNpcActivity& A = R.State.Activity;
		A.RecipeIndex = (Cat && !A.Recipe.IsNone()) ? Cat->FindRecipe(A.Recipe) : FRecipeIndex();
		if (IsSimulatedNpc(R) && DLOccupiesPlace(A.Type))
		{
			if (FSimLocation* Loc = DLLocation(World, A.Location)) { ++Loc->Occupants; }
		}
	}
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

	// 2) L'argent total ne change pas : sans marche, rien ne le cree ni ne le detruit.
	int64 Money = 0;
	for (const FNpcRecord& R : World.Population) { Money += R.State.Money; }
	if (Money != World.InitialMoneyTotal)
	{
		OutError = FString::Printf(TEXT("Argent : total %lld, attendu %lld"), Money, World.InitialMoneyTotal);
		return false;
	}

	// 3) Poignees valides, un seul endroit a la fois, une activite pour chaque PNJ quand la vie quotidienne tourne.
	TArray<int32> Occupants;
	Occupants.SetNumZeroed(World.Locations.Num());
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
		if (World.Catalog.IsValid() && Loc.PlaceTypeIndex.IsValid())
		{
			const int32 Cap = World.Catalog->PlaceType(Loc.PlaceTypeIndex).Capacity;
			if (Cap > 0 && Occupants[i] > Cap)
			{
				OutError = FString::Printf(TEXT("Lieu %u (%s) : %d occupants pour %d places"), Loc.Id.Value, *Loc.PlaceType.ToString(), Occupants[i], Cap);
				return false;
			}
		}
	}

	// 5) Une terre par foyer, aucune cellule a deux foyers.
	if (!ValidateParcels(World, OutError)) { return false; }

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
	int64 Money = 0;
	for (const FNpcRecord& R : World.Population)
	{
		Alive += IsSimulatedNpc(R) ? 1 : 0;
		Money += R.State.Money;
	}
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
