#include "Sim/SimUtility.h"
#include "Sim/SimWorld.h"
#include "Sim/SimMind.h"
#include "Sim/SimEmotion.h"
#include "Sim/SimBond.h"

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
	// Applique un poids (pour mille) puis borne a [0, 1000 * 2] : un poids peut faire depasser 1, c'est voulu.
	int32 UtilWeighted(int32 Score, int32 Weight)
	{
		return FMath::Clamp((int32)((int64)Score * Weight / SimUtility::One), 0, 2 * SimUtility::One);
	}

	int32 UtilInterest(const FNpcRecord& R, EInterest Interest)
	{
		return SimUtility::One + (int32)R.State.Interests[(int32)Interest] * 300 / 255;   // passion : jusqu'a +30 %
	}

	// Poids d'un projet actif sur une option : 1000 + Boost x force. Negatif : il freine. 1000 si le projet dort.
	int32 UtilProject(const FSimWorld& World, const FSimMind* Mind, EProjectType Type, int32 Sign)
	{
		const FSimProject* P = Mind ? FindProject(*Mind, Type) : nullptr;
		if (!P) { return SimUtility::One; }
		return SimUtility::One + Sign * World.Mind.ProjectBoost * (int32)P->Strength / 255;
	}

	// Ajoute un poids a l'option, et le note s'il change quelque chose.
	void UtilApply(FActivityOption& O, EScoreTerm Term, int32 Weight)
	{
		if (Weight == SimUtility::One) { return; }
		O.Score = UtilWeighted(O.Score, Weight);
		O.AddTerm(Term, Weight);
	}
}

void ScoreActivityOptions(const FSimWorld& World, const FNpcRecord& R, FActivityOptions& Options)
{
	using namespace SimUtility;
	Options.Reset();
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
	// Le caractere de MAINTENANT : naissance + ce que la vie a change (phase 7). Sans marque de vie, exactement la naissance.
	// Phase 7 : lu une fois pour toute la decision (caractere, rupture, maison effective, emotions).
	const FEmotionView EmoView = MakeEmotionView(World, R);
	const int8* P = EmoView.PNow;
	const FSimMind* Mind = FindMind(World, R.Identity.Id);

	const FSimLocation* Home = FindLocation(World, R.State.Home);
	const bool bEconomy = World.Eco.IsReady() && Home != nullptr;
	const FHomeFood Food = bEconomy ? CountHomeFood(World, *Home) : FHomeFood();
	// Ce que tout travail demande : etre repose, pas affame, y voir clair. La nuit est presque un veto, pas tout a fait (urgence).
	// La faim freine le travail sans l'interdire : sinon, sans pain, plus personne ne produit (vu dans le banc d'essai).
	const int32 Able[] = { InvQuadratic(Fatigue), FMath::Max(250, InvQuadratic(Hunger)), FMath::Max(50, Light) };
	const int32 AbleScore = Combine(Able, UE_ARRAY_COUNT(Able));
	// Personnalite : un travailleur discipline et ambitieux survalorise le travail.
	// Phase 9 : l'envie d'un voisin qui reussit fait travailler, si son caractere s'y prete.
	const int32 Zeal = (PersonalityWeight(P[(int32)EPersonalityAxis::Discipline]) + PersonalityWeight(P[(int32)EPersonalityAxis::Ambition])) / 2
		* EnvyZealPerMille(World, P, EmoView.Levels[(int32)EEmotion::Envy]) / One;

	// --- Son atelier : une recette faisable ET rentable, ou le travail laisse en plan. Sinon l'action n'existe pas ---
	const FSimJobDef* Job = FindJob(World, R.State.Job);
	if (Job && !Job->bWorksLand)
	{
		FActivityOption O;
		O.Option = EActivityOption::Craft;
		const FSimPausedWork* Paused = FindPausedWork(World, R.Identity.Id);
		const FRecipeIndex PausedRecipe = Paused && World.Catalog.IsValid() ? World.Catalog->FindRecipe(Paused->Recipe) : FRecipeIndex();
		if (PausedRecipe.IsValid())
		{
			// Reprendre : les entrees sont deja prises, il ne reste que les minutes.
			O.Choice.Type = ENpcActivity::Work;
			O.Choice.Location = Paused->Location;
			O.Choice.Recipe = PausedRecipe;
			O.Choice.DurationMinutes = Paused->MinutesLeft;
			O.Choice.bResume = true;
		}
		else
		{
			FLocationId Workplace;
			const FRecipeIndex Recipe = FindRunnableRecipe(World, R, Workplace);
			if (Recipe.IsValid())
			{
				O.Choice.Type = ENpcActivity::Work;
				O.Choice.Location = Workplace;
				O.Choice.Recipe = Recipe;
				// Phase 8 : malade, apprenti ou de garde, il met plus longtemps a faire la meme chose.
				O.Choice.DurationMinutes = World.Catalog->Recipe(Recipe).DurationMinutes * One / FMath::Max(200, FamilyWorkPerMille(World, R) * TradeSpeedOf(World, R) / One);   // phase 10A : et la main
			}
		}
		if (O.Choice.Type == ENpcActivity::Work)
		{
			O.Score = AbleScore;
			O.AddTerm(EScoreTerm::Able, AbleScore);
			UtilApply(O, EScoreTerm::Zeal, Zeal);
			UtilApply(O, EScoreTerm::Interest, UtilInterest(R, EInterest::Craft));
			UtilApply(O, EScoreTerm::Project, UtilProject(World, Mind, EProjectType::SaveMoney, +1) * UtilProject(World, Mind, EProjectType::Rest, -1) / One);
			Options.Add(O);
		}
	}

	// --- La terre : la sienne ou celle d'un voisin. Plus l'etape est en retard, plus elle l'emporte sur le reste. ---
	// Personne ne dit a un forgeron d'aller moissonner : il y va quand le champ de son foyer presse plus que sa forge.
	{
		const FFarmTask Task = FindFarmTask(World, R);
		if (Task.Place.IsValid())
		{
			FActivityOption& O = Options.AddDefaulted_GetRef();
			O.Option = Task.bHelp ? EActivityOption::Help : EActivityOption::Field;
			O.Choice.Type = ENpcActivity::Work;
			O.Choice.Location = Task.Place;
			O.Choice.Recipe = Task.Recipe;
			O.Choice.DurationMinutes = Task.Minutes;
			O.Score = AbleScore;
			O.AddTerm(EScoreTerm::Able, AbleScore);
			UtilApply(O, EScoreTerm::Zeal, Zeal);
			UtilApply(O, EScoreTerm::Interest, UtilInterest(R, EInterest::Nature));
			UtilApply(O, EScoreTerm::Urgency, 600 + Task.Urgency * 6 / 10);
			UtilApply(O, EScoreTerm::Project, UtilProject(World, Mind, EProjectType::ReserveGrain, +1) * UtilProject(World, Mind, EProjectType::Rest, -1) / One);
			if (Task.bHelp) { UtilApply(O, EScoreTerm::Bond, BondHelpPerMille(World, R, Task.Owner)); }   // phase 8 : on aide plus volontiers un proche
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
			FActivityOption& O = Options.AddDefaulted_GetRef();
			O.Option = EActivityOption::Cook;
			O.Choice.Type = ENpcActivity::Work;
			O.Choice.Location = R.State.Home;
			O.Choice.Recipe = Recipe;
			O.Choice.DurationMinutes = (int32)((int64)World.Catalog->Recipe(Recipe).DurationMinutes * CraftCookPerMille(World, R.State.Home) / One);
			O.Score = Combine(C, UE_ARRAY_COUNT(C));
			O.AddTerm(EScoreTerm::Food, C[0]);
			O.AddTerm(EScoreTerm::Fatigue, C[1]);
			UtilApply(O, EScoreTerm::Hunger, One + Hunger / 2);   // le ventre vide, on s'y met plus vite
		}
		const FSimErrand Errand = FindErrand(World, R, Food);
		if (Errand.Via.IsValid())
		{
			const int32 C[] = { Errand.Urgency, AbleScore };
			FActivityOption& O = Options.AddDefaulted_GetRef();
			O.Option = EActivityOption::Carry;
			O.Choice.Type = ENpcActivity::Carry;
			O.Choice.Via = Errand.Via;
			O.Choice.Location = Errand.Destination;
			O.Choice.DurationMinutes = Rules.MinActivityMinutes;
			O.Score = Combine(C, UE_ARRAY_COUNT(C));
			O.AddTerm(EScoreTerm::Urgency, C[0]);
			O.AddTerm(EScoreTerm::Able, C[1]);
			UtilApply(O, EScoreTerm::Zeal, 1400);
			UtilApply(O, EScoreTerm::Project, UtilProject(World, Mind, EProjectType::ReserveGrain, +1));
		}
	}

	// --- Dormir : fatigue (courbe en S) et obscurite ---
	{
		const int32 C[] = {
			SmoothStep(Fatigue),
			FMath::Max(100, Night),                            // on peut dormir le jour, mais seulement si on tombe de fatigue
		};
		FActivityOption& O = Options.AddDefaulted_GetRef();
		O.Option = EActivityOption::Sleep;
		O.Choice.Type = ENpcActivity::Sleep;
		O.Choice.Location = EmoView.Home;                    // chez son hote pendant une fuite courte
		O.Choice.DurationMinutes = Rules.SleepMinutes;
		O.Score = Combine(C, UE_ARRAY_COUNT(C));
		O.AddTerm(EScoreTerm::Fatigue, C[0]);
		O.AddTerm(EScoreTerm::Night, C[1]);
		UtilApply(O, EScoreTerm::Project, UtilProject(World, Mind, EProjectType::Rest, +1));
	}

	// --- Manger : faim, et y a-t-il quelque chose de pret a la maison ? ---
	{
		// Pendant une fuite courte, il mange chez son hote : c'est la que l'on compte le pain.
		const FLocationId EatHome = EmoView.Home;
		const FSimLocation* EatAt = EatHome == R.State.Home ? nullptr : FindLocation(World, EatHome);
		const FHomeFood EatFood = EatAt && bEconomy ? CountHomeFood(World, *EatAt) : Food;
		const bool bFood = EatFood.Portions > 0;
		// Disette : un seul repas, le soir. On tient un mois et demi de plus avec le meme sac.
		const bool bWait = bEconomy && MinuteOfDay < 16 * 60 && IsRationing(World, EatFood);
		const int32 C[] = {
			Ramp(Hunger, World.DailyLife.HungerPerPortion - 80, 950),   // tant qu'une portion serait en partie gaspillee, on attend
			bFood && !bWait ? One : 0,                         // sans pain : veto. Sinon il "mange du vide" en boucle
			                                                   // (3 000 repas vides par jour vus dans le banc d'essai)
		};
		FActivityOption& O = Options.AddDefaulted_GetRef();
		O.Option = EActivityOption::Eat;
		O.Choice.Type = ENpcActivity::Eat;
		O.Choice.Location = EatHome;
		O.Choice.DurationMinutes = Rules.EatMinutes;
		O.Score = Combine(C, UE_ARRAY_COUNT(C));
		O.AddTerm(EScoreTerm::Hunger, C[0]);
		O.AddTerm(EScoreTerm::Food, C[1]);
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
		FActivityOption& O = Options.AddDefaulted_GetRef();
		O.Option = EActivityOption::Relax;
		O.Choice.Type = ENpcActivity::Relax;
		O.Choice.Location = World.RelaxLocation;
		O.Choice.DurationMinutes = Rules.RelaxMinutes;
		O.Score = Combine(C, UE_ARRAY_COUNT(C));
		O.AddTerm(EScoreTerm::Stress, C[0]);
		O.AddTerm(EScoreTerm::Evening, C[1]);
		O.AddTerm(EScoreTerm::FreePlace, C[3]);
		UtilApply(O, EScoreTerm::Sociability, PersonalityWeight(P[(int32)EPersonalityAxis::Sociability]));
		UtilApply(O, EScoreTerm::Interest, UtilInterest(R, EInterest::Festivity));
		UtilApply(O, EScoreTerm::Project, UtilProject(World, Mind, EProjectType::SaveMoney, -1));   // la biere coute
		UtilApply(O, EScoreTerm::Bond, BondRelaxPerMille(World, R));   // phase 8 : des proches y sont deja
	}

	// --- Rendre visite a la famille : le temps libre d'un sociable. Seulement si le projet est actif ---
	const FSimProject* Court = Mind ? FindProject(*Mind, EProjectType::Courtship) : nullptr;   // phase 8 : la personne qu'il frequente passe d'abord
	if (const FSimProject* Visit = Court ? Court : Mind ? FindProject(*Mind, EProjectType::VisitFamily) : nullptr;
		Visit && !(TalkOn(World) ? KnowsSickHome(World, R, Visit->Target) : IsSickHome(World, Visit->Target)))       // phase 8 : on evite la maison d'un malade
	{
		const int32 C[] = {
			World.Mind.VisitBaseScore + (One - World.Mind.VisitBaseScore) * (int32)Visit->Strength / 255,
			FMath::Max(300, Evening),                          // surtout le soir, possible le jour
			InvQuadratic(Fatigue),
			FMath::Max(100, Light),                            // on ne frappe pas chez les gens en pleine nuit
		};
		FActivityOption& O = Options.AddDefaulted_GetRef();
		O.Option = EActivityOption::Visit;
		O.Choice.Type = ENpcActivity::Visit;
		O.Choice.Location = Visit->Target;
		O.Choice.DurationMinutes = World.Mind.VisitMinutes;
		O.Score = Combine(C, UE_ARRAY_COUNT(C));
		O.AddTerm(EScoreTerm::Kin, C[0]);
		O.AddTerm(EScoreTerm::Evening, C[1]);
		O.AddTerm(EScoreTerm::Fatigue, C[2]);
		UtilApply(O, EScoreTerm::Sociability, PersonalityWeight(P[(int32)EPersonalityAxis::Sociability]));
		if (Court) { UtilApply(O, EScoreTerm::Bond, One + World.Couple.VisitBonus); }
		if (const int32 W = ContemptPerMille(World, R, Visit->Target); W != One) { UtilApply(O, EScoreTerm::Emotion, W); }
	}

	// --- Phase 7 : aller sur la tombe, rester dans sa rupture ---
	AddEmotionOptions(World, R, EmoView, Mind, Options);

	// --- Phase 8 : garder les petits, jouer, veiller un malade (ou rester au lit) ---
	AddFamilyOptions(World, R, Options);
	AddHealthOptions(World, R, Options);
	AddInjuryOptions(World, R, Options);                       // phase 9 : blesse au lit, ou veiller un blesse
	if (!IsBedridden(World, R.Identity.Id)) { AddTheftOptions(World, R, Food, Options); }
	if (MarketOn(World) && !IsBedridden(World, R.Identity.Id)) { AddMarketOptions(World, R, Food, Options); }
	if (HiresOn(World) && !IsBedridden(World, R.Identity.Id)) { AddHireOptions(World, R, Options); }
	if (LordOn(World) && !IsBedridden(World, R.Identity.Id)) { AddSchoolOptions(World, R, Options); }
	const bool bFaith = World.Faiths.Num() > 0 && FaithOn(World);
	if (bFaith && !IsBedridden(World, R.Identity.Id)) { AddFaithOptions(World, R, Options); }
	if (World.Assembly.Day != 0) { AddAssemblyOptions(World, R, Options); }   // phase 11C
	if (World.Feasts.Tonight.Day != 0 && !IsBedridden(World, R.Identity.Id)) { AddFeastOptions(World, R, Options); }   // phase 11D
	if (World.BuriedPeople.Num() > 0) { AddRescueOptions(World, R, Options); }   // phase 12A

	// --- Ne rien faire : le plancher ---
	{
		FActivityOption& O = Options.AddDefaulted_GetRef();
		O.Option = EActivityOption::Idle;
		O.Choice.Type = ENpcActivity::Idle;
		O.Choice.Location = R.State.CurrentLocation;
		O.Choice.DurationMinutes = Rules.IdleMinutes;
		O.Score = Rules.IdleScore;
	}

	// --- Rupture : en fuite ou effondre, il ne travaille pas (ni atelier, ni champ, ni cuisine, ni course) ---
	const EBreakdownKind Breakdown = EmoView.Breakdown;
	if (Breakdown == EBreakdownKind::RunAway || Breakdown == EBreakdownKind::Collapse)
	{
		Options.RemoveAll([](const FActivityOption& O)
		{
			return O.Option == EActivityOption::Craft || O.Option == EActivityOption::Field || O.Option == EActivityOption::Help
				|| O.Option == EActivityOption::Cook || O.Option == EActivityOption::Carry || O.Option == EActivityOption::Trade
				|| O.Option == EActivityOption::HireWait || O.Option == EActivityOption::Serve || O.Option == EActivityOption::School || O.Option == EActivityOption::Ceremony
				|| O.Option == EActivityOption::Assembly || O.Option == EActivityOption::Feast || O.Option == EActivityOption::Rescue;
		});
	}

	// --- Inertie et habitude : refaire la meme chose, ou la faire a son heure, demande moins de raisons ---
	for (FActivityOption& O : Options)
	{
		ApplyEmotionToOption(World, R, EmoView, O);          // emotions et phobies d'abord (sans elles : rien ne change)
		if (O.Choice.Type == R.State.Activity.Type) { UtilApply(O, EScoreTerm::Inertia, One + Rules.InertiaBonus); }
		const int32 Habit = HabitBonus(World, Mind, O.Choice.Type, Now);
		if (Habit > 0) { UtilApply(O, EScoreTerm::Habit, One + Habit); }
		if (const int32 Rest = RestDayPerMille(World, R, O); Rest != One) { UtilApply(O, EScoreTerm::Rest, Rest); }
		if (bFaith) { if (const int32 W = FaithOptionPerMille(World, R, O); W != One) { UtilApply(O, EScoreTerm::Faith, W); } }
		if (World.Grievances.Num() > 0) { UtilApply(O, EScoreTerm::Avoid, ConflictPlacePerMille(World, R.Identity.Id, O.Choice.Location)); }   // phase 9 : celui qu'il evite y est
	}
}

int32 FindCurrentOption(const FNpcRecord& R, const FActivityOptions& Options)
{
	const FNpcActivity& A = R.State.Activity;
	for (int32 i = 0; i < Options.Num(); ++i)
	{
		const FSimActivityChoice& C = Options[i].Choice;
		if (C.Type != A.Type) { continue; }
		// Meme genre d'activite au meme endroit : c'est la poursuite de ce qu'il fait (la recette peut differer d'un sac).
		if (C.Type == ENpcActivity::Idle || C.Location == A.Location) { return i; }
	}
	return INDEX_NONE;
}

FSimActivityChoice ChooseActivityByUtility(FSimWorld& World, const FNpcRecord& R, FSimRandom& Rng)
{
	using namespace SimUtility;
	const FDailyLifeRules& Rules = World.DailyLife;
	FActivityOptions Options;
	ScoreActivityOptions(World, R, Options);

	// --- Hasard dirige : tirage pondere parmi les meilleures ---
	// Tri STABLE par score decroissant : a egalite, l'ordre d'ecriture ci-dessus departage (deterministe).
	TArray<int32, TInlineAllocator<16>> Order;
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
		const FSimTime Now = World.Now;
		const FSimTime T = TimeOfDay(Now);
		FString Line = FString::Printf(TEXT("J%lld %02lld:%02lld %u [faim %d, fatigue %d, stress %d, lumiere %d] "),
			Now / SimTime::Day, T / SimTime::Hour, (T % SimTime::Hour) / 60, R.Identity.Id.Value,
			R.Needs[(int32)ENeed::Hunger].ValueAt(Now), R.Needs[(int32)ENeed::Fatigue].ValueAt(Now), R.Needs[(int32)ENeed::Stress].ValueAt(Now), Daylight(Now));
		Line += FormatActivityOptions(Options, Chosen);
		World.DecisionLog.Add(MoveTemp(Line));
	}
	{
		// Il pouvait aider le voisin et ne l'a pas fait. S'il craque, ce sera a la fin de ce qu'il vient de choisir, pas au milieu du choix.
		const FNpcId PrevHold = World.EmotionHoldNpc;
		World.EmotionHoldNpc = R.Identity.Id;
		EmotionAfterChoice(World, R, Options, Chosen);
		World.EmotionHoldNpc = PrevHold;
	}
	return Options[Chosen].Choice;
}
