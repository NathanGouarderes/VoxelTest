#include "Sim/SimUtility.h"
#include "Sim/SimWorld.h"

// =====================================================================
//  Courbes et combinaison
// =====================================================================
int32 SimUtility::Daylight(FSimTime TimeOfDaySeconds)
{
	using namespace SimUtility;     // local a la fonction : rien ne fuit dans le build unity
	// En minutes depuis minuit. Aube 5 h -> 8 h, plein jour 8 h -> 17 h, crepuscule 17 h -> 21 h, nuit ensuite.
	const int32 M = (int32)(TimeOfDay(TimeOfDaySeconds) / 60);
	if (M < 5 * 60 || M >= 21 * 60) { return 0; }
	if (M < 8 * 60)  { return Ramp(M, 5 * 60, 8 * 60); }
	if (M < 17 * 60) { return One; }
	return Ramp(M, 21 * 60, 17 * 60);                         // descendante
}

int32 SimUtility::Combine(const int32* Considerations, int32 Count)
{
	using namespace SimUtility;
	if (Count <= 0) { return 0; }
	// Correction de Dave Mark : chaque facteur < 1 est un peu "remonte", d'autant plus qu'il y a de facteurs.
	//   ModificationFactor = 1 - 1/n ; MakeUp = (1 - s) * ModificationFactor ; s' = s + MakeUp * s
	const int64 Modification = One - One / Count;
	int64 Score = One;
	for (int32 i = 0; i < Count; ++i)
	{
		const int64 S = Linear(Considerations[i]);
		if (S == 0) { return 0; }                             // veto : une consideration a zero tue l'action (QB.2)
		const int64 MakeUp = (One - S) * Modification / One;
		const int64 Corrected = S + MakeUp * S / One;
		Score = Score * Corrected / One;
	}
	return (int32)Score;
}

// =====================================================================
//  Les actions et leurs considerations
// =====================================================================
namespace
{
	struct FUtilityOption
	{
		FSimActivityChoice Choice;
		int32 Score = 0;
		const TCHAR* Label = TEXT("");
	};

	// Applique un poids (pour mille) puis borne a [0, 1000 * 2] : un poids peut faire depasser 1, c'est voulu.
	int32 UtilWeighted(int32 Score, int32 Weight)
	{
		return FMath::Clamp((int32)((int64)Score * Weight / SimUtility::One), 0, 2 * SimUtility::One);
	}

	int32 UtilInterest(const FNpcRecord& R, EInterest Interest)
	{
		return SimUtility::One + (int32)R.State.Interests[(int32)Interest] * 300 / 255;   // passion : jusqu'a +30 %
	}
}

FSimActivityChoice ChooseActivityByUtility(FSimWorld& World, const FNpcRecord& R, FSimRandom& Rng)
{
	using namespace SimUtility;
	const FDailyLifeRules& Rules = World.DailyLife;
	const FSimTime Now = World.Now;
	const int32 Hunger  = R.Needs[(int32)ENeed::Hunger].ValueAt(Now);
	const int32 Fatigue = R.Needs[(int32)ENeed::Fatigue].ValueAt(Now);
	const int32 Stress  = R.Needs[(int32)ENeed::Stress].ValueAt(Now);
	const int32 Light   = Daylight(Now);
	const int32 Night   = One - Light;
	const int32 MinuteOfDay = (int32)(TimeOfDay(Now) / 60);
	// Le soir : de 17 h a 23 h ; un peu le reste du temps (on peut boire une biere a midi).
	const int32 Evening = (MinuteOfDay >= 17 * 60 && MinuteOfDay < 23 * 60) ? One : 200;
	const int8* P = R.Identity.Personality;

	TArray<FUtilityOption, TInlineAllocator<10>> Options;

	const FSimLocation* Home = FindLocation(World, R.State.Home);
	const bool bEconomy = World.Eco.IsReady() && Home != nullptr;
	const FHomeFood Food = bEconomy ? CountHomeFood(World, *Home) : FHomeFood();
	// Ce que tout travail demande : etre repose, pas affame, y voir clair. La nuit est presque un veto, pas tout a fait (urgence).
	// La faim freine le travail sans l'interdire : sinon, sans pain, plus personne ne produit (vu dans le banc d'essai).
	const int32 Able[] = { InvQuadratic(Fatigue), FMath::Max(250, InvQuadratic(Hunger)), FMath::Max(50, Light) };
	const int32 AbleScore = Combine(Able, UE_ARRAY_COUNT(Able));
	// Personnalite : un travailleur discipline et ambitieux survalorise le travail.
	const int32 Zeal = (PersonalityWeight(P[(int32)EPersonalityAxis::Discipline]) + PersonalityWeight(P[(int32)EPersonalityAxis::Ambition])) / 2;

	// --- Son atelier : une recette faisable ET rentable, sinon l'action n'existe pas ---
	const FSimJobDef* Job = FindJob(World, R.State.Job);
	if (Job && !Job->bWorksLand)
	{
		FLocationId Workplace;
		const FRecipeIndex Recipe = FindRunnableRecipe(World, R, Workplace);
		if (Recipe.IsValid())
		{
			FUtilityOption& O = Options.AddDefaulted_GetRef();
			O.Choice.Type = ENpcActivity::Work;
			O.Choice.Location = Workplace;
			O.Choice.Recipe = Recipe;
			O.Choice.DurationMinutes = World.Catalog->Recipe(Recipe).DurationMinutes;
			O.Score = UtilWeighted(UtilWeighted(AbleScore, Zeal), UtilInterest(R, EInterest::Craft));
			O.Label = TEXT("Travailler");
		}
	}

	// --- La terre : la sienne ou celle d'un voisin. Plus l'etape est en retard, plus elle l'emporte sur le reste. ---
	// Personne ne dit a un forgeron d'aller moissonner : il y va quand le champ de son foyer presse plus que sa forge.
	{
		const FFarmTask Task = FindFarmTask(World, R);
		if (Task.Place.IsValid())
		{
			FUtilityOption& O = Options.AddDefaulted_GetRef();
			O.Choice.Type = ENpcActivity::Work;
			O.Choice.Location = Task.Place;
			O.Choice.Recipe = Task.Recipe;
			O.Choice.DurationMinutes = Task.Minutes;
			O.Score = UtilWeighted(UtilWeighted(UtilWeighted(AbleScore, Zeal), UtilInterest(R, EInterest::Nature)), 600 + Task.Urgency * 6 / 10);
			O.Label = Task.bHelp ? TEXT("Aider") : TEXT("Champ");
		}
	}

	// --- Cuisiner : quand il ne reste presque plus rien de pret ---
	if (bEconomy)
	{
		const FRecipeIndex Recipe = FindCooking(World, R, Food);
		if (Recipe.IsValid())
		{
			const int32 C[] = {
				400 + 600 * Ramp(Food.Portions * 10 / Food.Mouths, World.Economy.CookBelowTenths, 0) / One,
				InvQuadratic(Fatigue),
			};
			FUtilityOption& O = Options.AddDefaulted_GetRef();
			O.Choice.Type = ENpcActivity::Work;
			O.Choice.Location = R.State.Home;
			O.Choice.Recipe = Recipe;
			O.Choice.DurationMinutes = World.Catalog->Recipe(Recipe).DurationMinutes;
			O.Score = UtilWeighted(Combine(C, UE_ARRAY_COUNT(C)), One + Hunger / 2);   // le ventre vide, on s'y met plus vite
			O.Label = TEXT("Cuisiner");
		}
		const FSimErrand Errand = FindErrand(World, R, Food);
		if (Errand.Via.IsValid())
		{
			const int32 C[] = { Errand.Urgency, AbleScore };
			FUtilityOption& O = Options.AddDefaulted_GetRef();
			O.Choice.Type = ENpcActivity::Carry;
			O.Choice.Via = Errand.Via;
			O.Choice.Location = Errand.Destination;
			O.Choice.DurationMinutes = Rules.MinActivityMinutes;
			O.Score = UtilWeighted(Combine(C, UE_ARRAY_COUNT(C)), 1400);
			O.Label = TEXT("Porter");
		}
	}

	// --- Dormir : fatigue (courbe en S) et obscurite ---
	{
		const int32 C[] = {
			SmoothStep(Fatigue),
			FMath::Max(100, Night),                            // on peut dormir le jour, mais seulement si on tombe de fatigue
		};
		FUtilityOption& O = Options.AddDefaulted_GetRef();
		O.Choice.Type = ENpcActivity::Sleep;
		O.Choice.Location = R.State.Home;
		O.Choice.DurationMinutes = Rules.SleepMinutes;
		O.Score = Combine(C, UE_ARRAY_COUNT(C));
		O.Label = TEXT("Dormir");
	}

	// --- Manger : faim, et y a-t-il quelque chose de pret a la maison ? ---
	{
		const bool bFood = Food.Portions > 0;
		// Disette : un seul repas, le soir. On tient un mois et demi de plus avec le meme sac.
		const bool bWait = bEconomy && MinuteOfDay < 16 * 60 && IsRationing(World, Food);
		const int32 C[] = {
			Ramp(Hunger, World.DailyLife.HungerPerPortion - 80, 950),   // tant qu'une portion serait en partie gaspillee, on attend
			bFood && !bWait ? One : 0,                         // sans pain : veto. Sinon il "mange du vide" en boucle
			                                                   // (3 000 repas vides par jour vus dans le banc d'essai)
		};
		FUtilityOption& O = Options.AddDefaulted_GetRef();
		O.Choice.Type = ENpcActivity::Eat;
		O.Choice.Location = R.State.Home;
		O.Choice.DurationMinutes = Rules.EatMinutes;
		O.Score = Combine(C, UE_ARRAY_COUNT(C));
		O.Label = TEXT("Manger");
	}

	// --- Se detendre a la taverne : stress, le soir, pas epuise, une place libre (veto sinon) ---
	if (World.RelaxLocation.IsValid())
	{
		const int32 Free = FreePlaces(World, World.RelaxLocation);
		const int32 C[] = {
			FMath::Max(150, Linear(Stress)),                   // meme detendu, on aime la taverne un peu
			Evening,
			InvQuadratic(Fatigue),
			Free > 0 ? One : 0,                                // la taverne est pleine : l'action disparait (QB.4)
		};
		int32 S = Combine(C, UE_ARRAY_COUNT(C));
		S = UtilWeighted(S, PersonalityWeight(P[(int32)EPersonalityAxis::Sociability]));
		S = UtilWeighted(S, UtilInterest(R, EInterest::Festivity));
		FUtilityOption& O = Options.AddDefaulted_GetRef();
		O.Choice.Type = ENpcActivity::Relax;
		O.Choice.Location = World.RelaxLocation;
		O.Choice.DurationMinutes = Rules.RelaxMinutes;
		O.Score = S;
		O.Label = TEXT("Detente");
	}

	// --- Ne rien faire : le plancher ---
	{
		FUtilityOption& O = Options.AddDefaulted_GetRef();
		O.Choice.Type = ENpcActivity::Idle;
		O.Choice.Location = R.State.CurrentLocation;
		O.Choice.DurationMinutes = Rules.IdleMinutes;
		O.Score = Rules.IdleScore;
		O.Label = TEXT("Attendre");
	}

	// --- Inertie : bonus a l'activite qu'on vient de faire (QB.3) ---
	for (FUtilityOption& O : Options)
	{
		if (O.Choice.Type == R.State.Activity.Type)
		{
			O.Score = UtilWeighted(O.Score, One + Rules.InertiaBonus);
		}
	}

	// --- Hasard dirige : tirage pondere parmi les meilleures ---
	// Tri STABLE par score decroissant : a egalite, l'ordre d'ecriture ci-dessus departage (deterministe).
	TArray<int32, TInlineAllocator<10>> Order;
	for (int32 i = 0; i < Options.Num(); ++i) { Order.Add(i); }
	Order.StableSort([&Options](int32 A, int32 B) { return Options[A].Score > Options[B].Score; });

	const int32 Best = Options[Order[0]].Score;
	const int32 Threshold = (int32)((int64)Best * Rules.TopFraction / One);
	int32 NumCandidates = 0;
	int64 Sum = 0;
	for (int32 k = 0; k < Order.Num() && NumCandidates < FMath::Max(1, Rules.MaxCandidates); ++k)
	{
		const int32 S = Options[Order[k]].Score;
		if (k > 0 && (S < Threshold || S <= 0)) { break; }
		Sum += FMath::Max(1, S);
		++NumCandidates;
	}
	int64 Pick = Rng.RangeInt(0, Sum - 1);
	int32 Chosen = Order[0];
	for (int32 k = 0; k < NumCandidates; ++k)
	{
		const int64 W = FMath::Max(1, Options[Order[k]].Score);
		if (Pick < W) { Chosen = Order[k]; break; }
		Pick -= W;
	}

	// --- Journal des decisions : le tableau des scores, relisible (etape 7) ---
	if (World.bRecordDecisions)
	{
		const FSimTime T = TimeOfDay(Now);
		FString Line = FString::Printf(TEXT("J%lld %02lld:%02lld %u [faim %d, fatigue %d, stress %d, lumiere %d] "),
			Now / SimTime::Day, T / SimTime::Hour, (T % SimTime::Hour) / 60, R.Identity.Id.Value, Hunger, Fatigue, Stress, Light);
		for (const int32 i : Order)
		{
			Line += FString::Printf(TEXT("%s=%d "), Options[i].Label, Options[i].Score);
		}
		Line += FString::Printf(TEXT("-> %s"), Options[Chosen].Label);
		World.DecisionLog.Add(MoveTemp(Line));
	}
	return Options[Chosen].Choice;
}
