#include "Sim/SimMind.h"
#include "Sim/SimWorld.h"
#include "Sim/SimArchive.h"
#include "Sim/SimUtility.h"
#include "Algo/BinarySearch.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

// =====================================================================
//  Outils prives. Noms prefixes "Mind" : uniques dans le build unity.
// =====================================================================
namespace
{
	constexpr int32 MindTenMinutesPerDay = 144;

	int32 MindToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }

	// Le « jour » d'une habitude. Pour le sommeil, une nuit va de midi a midi : sinon le premier coucher du jour serait
	// celui d'apres minuit, et l'habitude apprendrait l'heure des insomnies au lieu de celle du coucher.
	uint8 MindHabitDayOf(FSimTime Now, int32 Slot)
	{
		const FSimTime Shift = Slot == MindHabit::Sleep ? 12 * SimTime::Hour : 0;
		return (uint8)(((Now - Shift) / SimTime::Day) & 0xFF);
	}

	// La case d'habitude d'une activite, INDEX_NONE si elle n'en a pas.
	int32 MindHabitSlotOf(ENpcActivity Type)
	{
		switch (Type)
		{
		case ENpcActivity::Sleep: return MindHabit::Sleep;
		case ENpcActivity::Work:  return MindHabit::Work;
		case ENpcActivity::Relax: return MindHabit::Relax;
		default:                  return INDEX_NONE;
		}
	}

	// Ecart d'heure sur un cercle de 24 h, en dizaines de minutes, de -72 a +71.
	int32 MindCircularDiff(int32 A, int32 B)
	{
		int32 D = (A - B) % MindTenMinutesPerDay;
		if (D < -MindTenMinutesPerDay / 2) { D += MindTenMinutesPerDay; }
		if (D >= MindTenMinutesPerDay / 2) { D -= MindTenMinutesPerDay; }
		return D;
	}

	int64 MindDistanceSq(FIntPoint A, FIntPoint B)
	{
		const int64 DX = (int64)A.X - B.X, DY = (int64)A.Y - B.Y;
		return DX * DX + DY * DY;
	}

	FIntPoint MindLocationMeters(const FSimWorld& World, FLocationId Id)
	{
		const FSimLocation* L = FindLocation(World, Id);
		return L ? FIntPoint(L->PositionMeters.X, L->PositionMeters.Y) : FIntPoint::ZeroValue;
	}

	// La maison de la famille a visiter : parents, enfants, freres et soeurs qui vivent ailleurs. Celui qu'il aime le plus,
	// puis le plus petit Id (departage fixe). Peu de lectures : quelques Find dans les index, aucun parcours de TMap.
	FLocationId MindFindKinHome(const FSimWorld& World, const FNpcRecord& R)
	{
		TArray<FNpcId, TInlineAllocator<16>> Kin;
		if (R.Identity.Father.IsValid()) { Kin.Add(R.Identity.Father); }
		if (R.Identity.Mother.IsValid()) { Kin.Add(R.Identity.Mother); }
		if (const TArray<uint32>* Children = World.ChildrenByParent.Find(R.Identity.Id.Value))
		{
			for (const uint32 C : *Children) { FNpcId Id; Id.Value = C; Kin.Add(Id); }
		}
		// Freres et soeurs : les enfants de sa mere (un parent en commun suffit).
		if (const TArray<uint32>* Siblings = R.Identity.Mother.IsValid() ? World.ChildrenByParent.Find(R.Identity.Mother.Value) : nullptr)
		{
			for (const uint32 C : *Siblings) { if (C != R.Identity.Id.Value) { FNpcId Id; Id.Value = C; Kin.Add(Id); } }
		}
		FLocationId Best;
		int32 BestOpinion = MIN_int32;
		uint32 BestId = MAX_uint32;
		for (const FNpcId K : Kin)
		{
			const FNpcRecord* O = World.FindNpc(K);
			if (!O || !IsBelievedNpc(World, *O) || !O->State.Home.IsValid() || O->State.Home == R.State.Home) { continue; }
			const int32 Opinion = GetOpinion(World, R.Identity.Id, K, World.Now);
			if (Opinion > BestOpinion || (Opinion == BestOpinion && K.Value < BestId))
			{
				Best = O->State.Home;
				BestOpinion = Opinion;
				BestId = K.Value;
			}
		}
		return Best;
	}

	// Un abri : sa maison si elle est hors de la zone menacee, sinon le lieu hors zone le plus proche de lui.
	FLocationId MindFindShelter(const FSimWorld& World, const FNpcRecord& R, FIntPoint From, FIntPoint Center, int64 ZoneSq)
	{
		if (R.State.Home.IsValid() && MindDistanceSq(MindLocationMeters(World, R.State.Home), Center) > ZoneSq) { return R.State.Home; }
		FLocationId Best;
		int64 BestSq = MAX_int64;
		for (const FSimLocation& L : World.Locations)
		{
			const FIntPoint P(L.PositionMeters.X, L.PositionMeters.Y);
			if (MindDistanceSq(P, Center) <= ZoneSq) { continue; }
			const int64 D = MindDistanceSq(P, From);
			if (D < BestSq) { BestSq = D; Best = L.Id; }      // a egalite, le premier lieu (le plus petit Id) reste
		}
		return Best.IsValid() ? Best : R.State.Home;          // nulle part hors zone : il rentre quand meme
	}

	bool MindPausedLess(const FSimPausedWork& A, const FSimPausedWork& B) { return A.Npc.Value < B.Npc.Value; }
}

// =====================================================================
//  L'esprit
// =====================================================================
const FSimMind* FindMind(const FSimWorld& World, FNpcId Id)
{
	const int32* Index = World.IndexById.Find(Id.Value);
	return Index && World.Minds.IsValidIndex(*Index) ? &World.Minds[*Index] : nullptr;
}

FSimMind& MindOf(FSimWorld& World, FNpcId Id)
{
	const int32* Index = World.IndexById.Find(Id.Value);
	check(Index);
	if (World.Minds.Num() < World.Population.Num()) { World.Minds.SetNum(World.Population.Num()); }   // naissances : des esprits neufs
	return World.Minds[*Index];
}

const FSimProject* FindProject(const FSimMind& Mind, EProjectType Type)
{
	for (const FSimProject& P : Mind.Projects) { if (P.Type == Type) { return &P; } }
	return nullptr;
}

void NoteActivityStart(FSimWorld& World, FNpcId Id, ENpcActivity Type)
{
	const int32 Slot = MindHabitSlotOf(Type);
	if (Slot == INDEX_NONE || !World.IndexById.Contains(Id.Value)) { return; }
	FSimMind& M = MindOf(World, Id);
	const uint8 Today = MindHabitDayOf(World.Now, Slot);
	if (M.HabitDay[Slot] == Today && M.HabitStrength[Slot] > 0) { return; }   // seul le premier debut du jour forge l'habitude
	M.HabitDay[Slot] = Today;
	const FMindRules& Rules = World.Mind;
	const int32 Now10 = (int32)(TimeOfDay(World.Now) / 600);
	if (M.HabitSlot[Slot] == 255 || M.HabitStrength[Slot] == 0)
	{
		M.HabitSlot[Slot] = (uint8)Now10;                    // une habitude nait de la premiere fois
		M.HabitStrength[Slot] = (uint8)Rules.HabitGainPerUse;
		return;
	}
	const int32 D = MindCircularDiff(Now10, M.HabitSlot[Slot]);
	if (FMath::Abs(D) * 10 <= Rules.HabitWindowMinutes)
	{
		// A son heure : l'habitude se renforce, et l'heure glisse un peu vers celle d'aujourd'hui.
		M.HabitStrength[Slot] = (uint8)FMath::Min(255, M.HabitStrength[Slot] + Rules.HabitGainPerUse);
		const int32 Shifted = M.HabitSlot[Slot] + D / (1 << Rules.HabitLearnShift);
		M.HabitSlot[Slot] = (uint8)((Shifted + MindTenMinutesPerDay) % MindTenMinutesPerDay);
	}
	else
	{
		// Pas a son heure : l'habitude s'use. Usee jusqu'au bout, une nouvelle prend sa place au prochain debut.
		M.HabitStrength[Slot] = (uint8)FMath::Max(0, M.HabitStrength[Slot] - Rules.HabitLossOffHour);
	}
}

int32 HabitBonus(const FSimWorld& World, const FSimMind* Mind, ENpcActivity Type, FSimTime Now)
{
	const int32 Slot = MindHabitSlotOf(Type);
	if (!Mind || Slot == INDEX_NONE || Mind->HabitSlot[Slot] == 255 || Mind->HabitStrength[Slot] == 0) { return 0; }
	if (Mind->HabitDay[Slot] == MindHabitDayOf(Now, Slot)) { return 0; }   // deja fait aujourd'hui : plus d'appel de l'heure
	const FMindRules& Rules = World.Mind;
	const int32 Minutes = FMath::Abs(MindCircularDiff((int32)(TimeOfDay(Now) / 600), Mind->HabitSlot[Slot])) * 10;
	if (Minutes > Rules.HabitWindowMinutes) { return 0; }
	return Rules.HabitBonusMax * (int32)Mind->HabitStrength[Slot] / 255 * (Rules.HabitWindowMinutes - Minutes) / FMath::Max(1, Rules.HabitWindowMinutes);
}

void RefreshProjects(FSimWorld& World, FNpcId Id)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_RefreshProjects);
	const FNpcRecord* R = World.FindNpc(Id);
	if (!R || !IsSimulatedNpc(*R)) { return; }
	const FMindRules& Rules = World.Mind;
	const int32 Today = MindToday(World);
	FSimMind& M = MindOf(World, Id);
	if (M.LastVisitDay == 0)
	{
		// Personne n'a « jamais » vu sa famille : on etale les premieres visites, sinon tout le village sortirait le meme soir.
		M.LastVisitDay = Today - (int32)(R->Identity.Seed % (uint64)FMath::Max(1, Rules.VisitEveryDays));
	}

	// Chaque projet ecrit : sa condition, relue maintenant. Force 0 = il dort.
	struct FCandidate { EProjectType Type; int32 Strength; FLocationId Target; };
	TArray<FCandidate, TInlineAllocator<(int32)EProjectType::Count>> Wake;
	const FSimLocation* Home = FindLocation(World, R->State.Home);
	const FSimJobDef* Job = FindJob(World, R->State.Job);
	const int32 Age = R->GetAgeYears(World.Now);
	if (Home && World.Eco.IsReady() && Age >= 12)
	{
		const FHomeFood Food = CountHomeFood(World, *Home);
		const int32 ReserveDays = ReserveGrainDaysFor(World, *R, Rules.ReserveGrainDays);   // la peur de la faim l'eveille plus tot (phase 7)
		if (Food.DaysLeft < ReserveDays)
		{
			Wake.Add({ EProjectType::ReserveGrain, FMath::Max(32, 255 * (ReserveDays - Food.DaysLeft) / FMath::Max(1, ReserveDays)), FLocationId() });
		}
		if (Job && !Job->bWorksLand && Home->Money < Rules.SaveMoneyBelowDeniers)
		{
			const int32 Lack = 255 * (int32)(Rules.SaveMoneyBelowDeniers - FMath::Max<int64>(0, Home->Money)) / FMath::Max(1, Rules.SaveMoneyBelowDeniers);
			const int32 Ambition = SimUtility::PersonalityWeight((int8)PersonalityAt(World, *R, EPersonalityAxis::Ambition));
			Wake.Add({ EProjectType::SaveMoney, FMath::Clamp(Lack * Ambition / 1000, 16, 255), FLocationId() });
		}
	}
	if (Age >= 14)
	{
		// Le sociable a besoin des siens plus souvent : de la moitie au double du delai.
		const int32 Sociability = PersonalityAt(World, *R, EPersonalityAxis::Sociability);
		const int32 Every = FMath::Max(3, Rules.VisitEveryDays * (1000 - Sociability * 5) / 1000);
		const int32 Overdue = Today - M.LastVisitDay - Every;
		if (Overdue >= 0)
		{
			const FLocationId Target = MindFindKinHome(World, *R);
			if (Target.IsValid()) { Wake.Add({ EProjectType::VisitFamily, FMath::Clamp(128 + 128 * Overdue / Every, 128, 255), Target }); }
		}
		// Phase 7 : le chagrin d'un mort ramene sur sa tombe, un jour sur trois.
		const int32 Grave = VisitGraveStrength(World, *R);
		if (Grave > 0) { Wake.Add({ EProjectType::VisitGrave, Grave, World.Cemetery }); }
		const FLocationId Beloved = CourtshipVisitTarget(World, *R);   // phase 8
		if (Beloved.IsValid()) { Wake.Add({ EProjectType::Courtship, 255, Beloved }); }
	}
	{
		const int32 Fatigue = R->Needs[(int32)ENeed::Fatigue].ValueAt(World.Now);
		if (Fatigue >= Rules.RestFatigue)
		{
			Wake.Add({ EProjectType::Rest, FMath::Max(64, 255 * (Fatigue - Rules.RestFatigue) / FMath::Max(1, 1000 - Rules.RestFatigue)), FLocationId() });
		}
	}

	// Les 3 plus forts restent actifs ; a egalite, l'ordre d'ecriture ci-dessus. Un projet deja actif garde sa date.
	Wake.StableSort([](const FCandidate& A, const FCandidate& B) { return A.Strength > B.Strength; });
	FSimProject Next[3];
	for (int32 i = 0; i < Wake.Num() && i < 3; ++i)
	{
		const FSimProject* Old = FindProject(M, Wake[i].Type);
		Next[i].Type = Wake[i].Type;
		Next[i].Strength = (uint8)FMath::Clamp(Wake[i].Strength, 1, 255);
		Next[i].SinceDay = Old ? Old->SinceDay : Today;
		Next[i].Target = Wake[i].Target;
	}
	for (int32 i = 0; i < 3; ++i) { M.Projects[i] = Next[i]; }
}

// =====================================================================
//  Interruptions
// =====================================================================
FIntPoint NpcPositionMeters(const FSimWorld& World, const FNpcRecord& R, FSimTime Now)
{
	const FNpcActivity& A = R.State.Activity;
	if (A.Type == ENpcActivity::None || Now >= A.Arrive || A.Arrive <= A.Start)
	{
		return MindLocationMeters(World, A.Type == ENpcActivity::None ? R.State.CurrentLocation : A.Location);
	}
	// En chemin : sur la ligne droite du depart a l'arrivee (le detour d'une course par la halle est ignore).
	const FIntPoint From = MindLocationMeters(World, A.From), To = MindLocationMeters(World, A.Location);
	const int64 Done = Now - A.Start, Total = A.Arrive - A.Start;
	return FIntPoint((int32)(From.X + (int64)(To.X - From.X) * Done / Total), (int32)(From.Y + (int64)(To.Y - From.Y) * Done / Total));
}

bool ReconsiderActivity(FSimWorld& World, FNpcId Id, EReconsiderReason Reason, FSimRandom& Rng)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_Reconsider);
	const FNpcRecord* R = World.FindNpc(Id);
	if (!R || !IsSimulatedNpc(*R) || !World.bDailyLifeEnabled) { return false; }
	if (Reason == EReconsiderReason::Danger)
	{
		// Sans lieu de danger connu : il rentre chez lui, tout de suite.
		FSimActivityChoice Flee;
		Flee.Type = ENpcActivity::Flee;
		Flee.Location = R->State.Home;
		Flee.DurationMinutes = World.Mind.FleeMinutes;
		InterruptActivity(World, Id);
		BeginChosenActivity(World, Id, Flee);
		return true;
	}
	// L'hysteresis a deux crans. D'abord le temps : dans la premiere heure d'une activite, une nouvelle ne change rien.
	const FNpcActivity& A = R->State.Activity;
	if (A.Type == ENpcActivity::Sleep) { return false; }           // qui dort n'entend pas les nouvelles ; un danger, si
	if (A.Type != ENpcActivity::None && World.Now < A.Start + (FSimTime)World.Mind.NewsMinDwellMinutes * 60) { return false; }
	FActivityOptions Options;
	ScoreActivityOptions(World, *R, Options);
	const int32 Current = FindCurrentOption(*R, Options);
	// Une tache commencee qui n'est plus une option l'est souvent PARCE QU'il la fait (la course est prise, le sommeil a
	// deja repose) : il la finit. Seul le temps libre (attendre) se laisse interrompre sans comparaison.
	if (Current == INDEX_NONE && A.Type != ENpcActivity::None && A.Type != ENpcActivity::Idle) { return false; }
	int32 Best = 0;
	for (int32 i = 1; i < Options.Num(); ++i) { if (Options[i].Score > Options[Best].Score) { Best = i; } }   // le premier des meilleurs
	if (Best == Current) { return false; }
	// La marge : continuer ce qu'on fait ne coute rien, changer coute. Sans elle, il hesiterait sans fin entre deux options proches.
	const int64 Keep = Current == INDEX_NONE ? 0 : (int64)Options[Current].Score * (1000 + World.Mind.SwitchMargin);
	if ((int64)Options[Best].Score * 1000 <= Keep) { return false; }
	const FSimActivityChoice Choice = Options[Best].Choice;
	InterruptActivity(World, Id);
	BeginChosenActivity(World, Id, Choice);
	return true;
}

int32 PerceiveDanger(FSimWorld& World, FIntPoint Center, int32 RadiusMeters, int32 HeardMeters)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_PerceiveDanger);
	if (!World.bDailyLifeEnabled) { return 0; }
	const int64 HeardSq = (int64)HeardMeters * HeardMeters;
	const int64 Zone = (int64)FMath::Max(RadiusMeters, 1) * 3;   // la zone menacee : trois fois le rayon du trou
	const int64 ZoneSq = Zone * Zone;
	// D'abord QUI fuit, sans rien changer ; ensuite on les fait fuir, dans l'ordre des Id (Population est stable).
	TArray<FNpcId> Fleeing;
	for (const FNpcRecord& R : World.Population)
	{
		if (!IsSimulatedNpc(R)) { continue; }
		const int64 D = MindDistanceSq(NpcPositionMeters(World, R, World.Now), Center);
		if (D <= HeardSq && D <= ZoneSq) { Fleeing.Add(R.Identity.Id); }
	}
	for (const FNpcId Id : Fleeing)
	{
		const FNpcRecord* R = World.FindNpc(Id);
		if (!R) { continue; }
		const FIntPoint Here = NpcPositionMeters(World, *R, World.Now);
		FSimActivityChoice Flee;
		Flee.Type = ENpcActivity::Flee;
		Flee.Location = MindFindShelter(World, *R, Here, Center, ZoneSq);
		Flee.DurationMinutes = World.Mind.FleeMinutes;
		InterruptActivity(World, Id);
		if (FNpcRecord* Rw = World.FindNpc(Id))
		{
			FNpcNeed& Stress = Rw->Needs[(int32)ENeed::Stress];
			Stress.SetValue(Stress.ValueAt(World.Now) + World.Mind.FleeStress, World.Now);   // la peur
		}
		BeginChosenActivity(World, Id, Flee);
	}
	// Phase 7 : la rupture des fuyards s'arrete, ceux qui ont laisse un petit s'en veulent ; la peur vient une minute apres, par paquets.
	EmotionAfterFlight(World, Fleeing, Center, (int32)Zone);
	QueueDangerShock(World, Center, RadiusMeters, HeardMeters);
	return Fleeing.Num();
}

// =====================================================================
//  Travail laisse en plan
// =====================================================================
const FSimPausedWork* FindPausedWork(const FSimWorld& World, FNpcId Id)
{
	FSimPausedWork Key;
	Key.Npc = Id;
	const int32 i = Algo::LowerBound(World.PausedWork, Key, &MindPausedLess);
	return World.PausedWork.IsValidIndex(i) && World.PausedWork[i].Npc == Id ? &World.PausedWork[i] : nullptr;
}

void AddPausedWork(FSimWorld& World, const FSimPausedWork& Work)
{
	RemovePausedWork(World, Work.Npc);                        // un seul travail en plan par personne : le dernier
	const int32 i = Algo::LowerBound(World.PausedWork, Work, &MindPausedLess);
	World.PausedWork.Insert(Work, i);
}

void RemovePausedWork(FSimWorld& World, FNpcId Id)
{
	FSimPausedWork Key;
	Key.Npc = Id;
	const int32 i = Algo::LowerBound(World.PausedWork, Key, &MindPausedLess);
	if (World.PausedWork.IsValidIndex(i) && World.PausedWork[i].Npc == Id) { World.PausedWork.RemoveAt(i); }
}

void ExpirePausedWork(FSimWorld& World)
{
	const int32 Oldest = MindToday(World) - World.Mind.PausedWorkKeepDays;
	// Les entrees deja prises sont perdues : le compteur les a notees consommees, la conservation tient.
	World.PausedWork.RemoveAll([Oldest](const FSimPausedWork& W) { return W.Day < Oldest; });
}

// =====================================================================
//  Debug
// =====================================================================
const TCHAR* ActivityOptionName(EActivityOption Option)
{
	static const TCHAR* Names[] = { TEXT("Atelier"), TEXT("Champ"), TEXT("Aider"), TEXT("Cuisiner"), TEXT("Porter"), TEXT("Dormir"),
		TEXT("Manger"), TEXT("Taverne"), TEXT("Attendre"), TEXT("Visite"), TEXT("Fuir"), TEXT("Cimetiere"), TEXT("Boire"), TEXT("Dispute"),
		TEXT("Fuguer"), TEXT("Effondre"), TEXT("Jouer"), TEXT("Soigner"), TEXT("Voler"), TEXT("Marche"), TEXT("Embauche"), TEXT("Servir"), TEXT("Ecole"), TEXT("Ceremonie"), TEXT("Assemblee"), TEXT("Fete"), TEXT("Secours") };
	static_assert(UE_ARRAY_COUNT(Names) == (int32)EActivityOption::Count, "un nom par option");
	return (int32)Option < (int32)EActivityOption::Count ? Names[(int32)Option] : TEXT("?");
}

const TCHAR* ScoreTermName(EScoreTerm Term)
{
	static const TCHAR* Names[] = { TEXT("-"), TEXT("capable"), TEXT("zele"), TEXT("gout"), TEXT("urgence"), TEXT("vivres"), TEXT("faim"),
		TEXT("fatigue"), TEXT("nuit"), TEXT("stress"), TEXT("soir"), TEXT("place"), TEXT("elan"), TEXT("habitude"), TEXT("projet"),
		TEXT("sociable"), TEXT("famille"), TEXT("danger"), TEXT("emotion"), TEXT("phobie"), TEXT("rupture"), TEXT("chagrin"), TEXT("amitie"), TEXT("il l'evite"), TEXT("conscience"), TEXT("jour de repos"), TEXT("foi") };
	static_assert(UE_ARRAY_COUNT(Names) == (int32)EScoreTerm::Count, "un nom par terme");
	return (int32)Term < (int32)EScoreTerm::Count ? Names[(int32)Term] : TEXT("?");
}

const TCHAR* ProjectName(EProjectType Type)
{
	static const TCHAR* Names[] = { TEXT("aucun"), TEXT("faire des reserves"), TEXT("epargner"), TEXT("voir la famille"), TEXT("se reposer"), TEXT("aller sur la tombe"), TEXT("faire sa cour") };
	static_assert(UE_ARRAY_COUNT(Names) == (int32)EProjectType::Count, "un nom par projet");
	return (int32)Type < (int32)EProjectType::Count ? Names[(int32)Type] : TEXT("?");
}

FString FormatActivityOptions(const FActivityOptions& Options, int32 Chosen)
{
	TArray<int32, TInlineAllocator<16>> Order;
	for (int32 i = 0; i < Options.Num(); ++i) { Order.Add(i); }
	Order.StableSort([&Options](int32 A, int32 B) { return Options[A].Score > Options[B].Score; });
	FString Text;
	for (const int32 i : Order)
	{
		const FActivityOption& O = Options[i];
		Text += FString::Printf(TEXT("%s%s=%d"), i == Chosen ? TEXT("->") : TEXT(""), ActivityOptionName(O.Option), O.Score);
		if (O.NumTerms > 0)
		{
			Text += TEXT(" (");
			for (int32 t = 0; t < O.NumTerms; ++t) { Text += FString::Printf(TEXT("%s%s %d"), t > 0 ? TEXT(", ") : TEXT(""), ScoreTermName(O.Terms[t].Term), (int32)O.Terms[t].Value); }
			Text += TEXT(")");
		}
		Text += TEXT(" ; ");
	}
	return Text;
}

FString FormatMind(const FSimWorld& World, FNpcId Id)
{
	const FSimMind* M = FindMind(World, Id);
	if (!M) { return TEXT("pas encore d'habitudes ni de projets"); }
	static const TCHAR* HabitNames[MindHabit::Count] = { TEXT("dormir"), TEXT("travailler"), TEXT("taverne") };
	FString Text = TEXT("habitudes :");
	for (int32 h = 0; h < MindHabit::Count; ++h)
	{
		if (M->HabitSlot[h] == 255) { continue; }
		Text += FString::Printf(TEXT(" %s vers %02dh%02d (force %d)"), HabitNames[h], M->HabitSlot[h] / 6, (M->HabitSlot[h] % 6) * 10, (int32)M->HabitStrength[h]);
	}
	Text += TEXT(" | projets actifs :");
	int32 N = 0;
	for (const FSimProject& P : M->Projects)
	{
		if (P.Type == EProjectType::None) { continue; }
		Text += FString::Printf(TEXT(" %s (force %d, depuis le jour %d%s)"), ProjectName(P.Type), (int32)P.Strength, P.SinceDay,
			P.Target.IsValid() ? *FString::Printf(TEXT(", maison %u"), P.Target.Value) : TEXT(""));
		++N;
	}
	if (N == 0) { Text += TEXT(" aucun"); }
	return Text + FString::Printf(TEXT(" | derniere visite a la famille : jour %d"), M->LastVisitDay);
}

// =====================================================================
//  Sauvegarde : champ par champ, dans l'ordre de la structure.
// =====================================================================
FArchive& operator<<(FArchive& Ar, FSimProject& P)
{
	SimArchive::SerializeEnum(Ar, P.Type);
	Ar << P.Strength << P.SinceDay << P.Target;
	return Ar;
}

FArchive& operator<<(FArchive& Ar, FSimMind& M)
{
	for (int32 h = 0; h < MindHabit::Count; ++h) { Ar << M.HabitSlot[h] << M.HabitStrength[h] << M.HabitDay[h]; }
	for (FSimProject& P : M.Projects) { Ar << P; }
	Ar << M.LastVisitDay;
	return Ar;
}

FArchive& operator<<(FArchive& Ar, FSimPausedWork& W)
{
	Ar << W.Npc << W.Location;
	SimArchive::SerializeName(Ar, W.Recipe);                 // par son nom : l'indice change avec le catalogue
	Ar << W.MinutesLeft << W.Day;
	return Ar;
}
