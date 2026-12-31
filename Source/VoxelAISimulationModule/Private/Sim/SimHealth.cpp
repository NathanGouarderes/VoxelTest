#include "Sim/SimHealth.h"
#include "Sim/SimWorld.h"
#include "Sim/SimBond.h"
#include "Sim/SimUtility.h"
#include "Sim/SimMind.h"
#include "Sim/SimCouple.h"
#include "Sim/SimEmotion.h"
#include "Sim/SimArchive.h"
#include "Sim/SimCalendar.h"
#include "Random/SimSeed.h"
#include "Algo/BinarySearch.h"

// Phase 8B : maladies et soins. Noms prefixes "Hea" : uniques dans le build unity.
namespace
{
	int32 HeaToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
	int32 HeaMinute(const FSimWorld& World) { return (int32)(World.Now / 60); }

	// Un tirage a cle : la meme question le meme jour donne toujours la meme reponse.
	int32 HeaDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
	{
		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Health), Use);
		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
		return (int32)Rng.RangeInt(0, Max);
	}

	int32 HeaLowerBound(const FSimWorld& World, FNpcId Id)
	{
		return Algo::LowerBoundBy(World.Illnesses, Id.Value, [](const FSimIllness& I) { return I.Npc.Value; });
	}

	int32 HeaIndex(const FSimWorld& World, FNpcId Id)
	{
		const int32 At = HeaLowerBound(World, Id);
		return World.Illnesses.IsValidIndex(At) && World.Illnesses[At].Npc == Id ? At : INDEX_NONE;
	}

	uint64 HeaImmuneKey(const FSimImmunity& I) { return ((uint64)I.Npc.Value << 8) | I.Disease; }

	void HeaImmunise(FSimWorld& World, FNpcId Id, int32 Disease, int32 Days)
	{
		if (Days == 0) { return; }
		FSimImmunity New;
		New.Npc = Id;
		New.Disease = (uint8)Disease;
		New.UntilDay = Days < 0 ? MAX_int32 : HeaToday(World) + Days;
		const int32 At = Algo::LowerBoundBy(World.Immunities, HeaImmuneKey(New), HeaImmuneKey);
		if (World.Immunities.IsValidIndex(At) && HeaImmuneKey(World.Immunities[At]) == HeaImmuneKey(New)) { World.Immunities[At].UntilDay = New.UntilDay; }
		else { World.Immunities.Insert(New, At); }
	}

	bool HeaVisible(const FSimWorld& World, const FSimIllness& I)
	{
		return HeaMinute(World) >= I.StartMinute + World.Health.Diseases[I.Disease].IncubationDays * 24 * 60;
	}

	bool HeaInSeason(const FDiseaseDef& D, int32 Day)
	{
		return D.SeasonFirstDay <= D.SeasonLastDay ? Day >= D.SeasonFirstDay && Day <= D.SeasonLastDay : Day >= D.SeasonFirstDay || Day <= D.SeasonLastDay;
	}

	int32 HeaSeasonDays(const FDiseaseDef& D)
	{
		const int32 N = D.SeasonLastDay - D.SeasonFirstDay + 1;
		return FMath::Max(1, N > 0 ? N : N + SimCalendar::DaysPerYear);
	}

	bool HeaIsKin(const FNpcRecord& A, const FNpcRecord& B)
	{
		const FNpcId IA = A.Identity.Id, IB = B.Identity.Id;
		return A.Identity.Father == IB || A.Identity.Mother == IB || B.Identity.Father == IA || B.Identity.Mother == IA || A.State.Spouse == IB
			|| (A.Identity.Mother.IsValid() && A.Identity.Mother == B.Identity.Mother) || (A.Identity.Father.IsValid() && A.Identity.Father == B.Identity.Father);
	}

	void HeaExpose(FSimWorld& World, FNpcId Healthy, FNpcId Sick, uint64 Use, bool bHome, int32 Scale)
	{
		const FSimIllness* I = FindIllness(World, Sick);
		if (!I || FindIllness(World, Healthy) || !HeaVisible(World, *I)) { return; }   // [P] contagieux quand la maladie se voit
		const int32 Disease = I->Disease;
		const FDiseaseDef& D = World.Health.Diseases[Disease];
		if (!HeaInSeason(D, SimCalendar::ToDate(World.Now).DayOfYear)) { return; }   // la dysenterie s'arrete avec l'ete, la grippe avec l'hiver
		int32 Chance = (bHome ? D.HomePerMille : D.MeetPerMille) * Scale / 1000;
		if (Disease == 0) { Chance = Chance * CraftFluPerMille(World, *World.FindNpc(Healthy)) / 1000; }   // phase 10A : la grippe aime ceux qui n'ont pas d'habits
		if (HeaDraw(World, Use, SimSeed::Combine(Healthy.Value, Sick.Value), (uint64)HeaToday(World)) < Chance) { CatchDisease(World, Healthy, Disease, Sick); }
	}
}

FHealthRules::FHealthRules()
{
	auto Add = [this](const TCHAR* Name, int32 Incubation, int32 Duration, int32 Home, int32 Meet, int32 Child, int32 Adult, int32 Immunity, int32 Arrival, int32 First, int32 Last)
	{
		FDiseaseDef D;
		D.Name = Name;
		D.IncubationDays = Incubation;
		D.DurationDays = Duration;
		D.HomePerMille = Home;
		D.MeetPerMille = Meet;
		D.LethalChildPerMille = Child;
		D.LethalAdultPerMille = Adult;
		D.bLethalityByAge = Child != Adult;
		D.ImmunityDays = Immunity;
		D.ArrivalEveryDays = Arrival;
		D.SeasonFirstDay = First;
		D.SeasonLastDay = Last;
		Diseases.Add(D);
	};
	const int32 Year = SimCalendar::DaysPerYear;
	Add(TEXT("grippe"),     2,  6,  80, 40,  10,  10, Year, Year,      335, 59);
	Add(TEXT("dysenterie"), 2, 10,  40, 20,  80,  80, 0,    2 * Year,  213, 273);
	Add(TEXT("variole"),   12, 18, 120, 80, 100, 300, -1,   10 * Year, 0,   Year - 1);
	Add(TEXT("peste"),      4,  8,  60, 25, 600, 600, -1,   43 * Year, 152, 334);
	Diseases.Last().bPlague = true;
}

bool HealthOn(const FSimWorld& World) { return World.Health.bEnabled && World.bDailyLifeEnabled; }

const FSimIllness* FindIllness(const FSimWorld& World, FNpcId Id)
{
	const int32 At = World.Illnesses.Num() > 0 ? HeaIndex(World, Id) : INDEX_NONE;
	return At != INDEX_NONE ? &World.Illnesses[At] : nullptr;
}

const FSimIllness* FindVisibleIllness(const FSimWorld& World, FNpcId Id)
{
	const FSimIllness* I = FindIllness(World, Id);
	return I && HeaVisible(World, *I) ? I : nullptr;
}

bool IsImmune(const FSimWorld& World, FNpcId Id, int32 Disease)
{
	const uint64 Key = ((uint64)Id.Value << 8) | (uint64)Disease;
	const int32 At = Algo::LowerBoundBy(World.Immunities, Key, HeaImmuneKey);
	return World.Immunities.IsValidIndex(At) && HeaImmuneKey(World.Immunities[At]) == Key && World.Immunities[At].UntilDay > HeaToday(World);
}

bool CatchDisease(FSimWorld& World, FNpcId Id, int32 Disease, FNpcId From)
{
	const FNpcRecord* R = World.FindNpc(Id);
	if (!HealthOn(World) || !World.Health.Diseases.IsValidIndex(Disease) || !R || !IsSimulatedNpc(*R) || IsImmune(World, Id, Disease)) { return false; }
	const FDiseaseDef& D = World.Health.Diseases[Disease];
	const int32 Old = HeaIndex(World, Id);
	if (Old != INDEX_NONE)
	{
		// Une seule a la fois : la plus meurtriere gagne. L'ancien IllnessEnd ne reconnaitra plus sa date.
		if (World.Health.Diseases[World.Illnesses[Old].Disease].LethalAdultPerMille >= D.LethalAdultPerMille) { return false; }
		World.Illnesses.RemoveAt(Old);
	}
	const int32 Draw = HeaDraw(World, 1, Id.Value, (uint64)HeaMinute(World));
	FSimIllness I;
	I.Npc = Id;
	I.Disease = (uint8)Disease;
	// Plus une maladie tue, plus elle couche de monde.
	const int32 Grave = 100 + D.LethalAdultPerMille / 2;
	I.Severity = (uint8)(Draw < Grave ? EIllnessSeverity::Grave : Draw < Grave + 350 ? EIllnessSeverity::Strong : EIllnessSeverity::Light);
	I.StartMinute = HeaMinute(World);
	I.EndMinute = I.StartMinute + (D.IncubationDays + D.DurationDays) * 24 * 60;
	World.Illnesses.Insert(I, HeaLowerBound(World, Id));
	ScheduleEvent(World, (FSimTime)I.EndMinute * 60, ESimEventType::IllnessEnd, Id);
	World.HealthStats.Infections.Add({ Id, From, HeaMinute(World), Disease });
	for (int32 k = World.HealthStats.Outbreaks.Num() - 1; k >= 0; --k)
	{
		if (World.HealthStats.Outbreaks[k].Disease == Disease) { ++World.HealthStats.Outbreaks[k].Cases; break; }
	}
	return true;
}

int32 IllnessLethality(const FHealthRules& Rules, const FDiseaseDef& Def, int32 AgeYears, bool bHungry, int32 CareHours, int32 NeedHours)
{
	int64 L = AgeYears < 15 ? Def.LethalChildPerMille : Def.LethalAdultPerMille;
	if (!Def.bLethalityByAge && (AgeYears < 5 || AgeYears > 60)) { L = L * Rules.FrailPerMille / 1000; }
	if (bHungry) { L = L * Rules.HungryPerMille / 1000; }
	const int64 Need = FMath::Max(1, NeedHours);
	const int64 Got = FMath::Clamp<int64>(CareHours, 0, Need);
	L = L * (1000 - (1000 - Rules.CaredPerMille) * Got / Need) / 1000;   // un soin partiel compte en ligne droite
	return (int32)FMath::Clamp<int64>(L, 0, Rules.LethalMaxPerMille);
}

int32 HealthWorkPerMille(const FSimWorld& World, FNpcId Id)
{
	const FSimIllness* I = FindVisibleIllness(World, Id);
	return I ? World.Health.WorkPerMille[FMath::Min<int32>(I->Severity, 2)] : 1000;
}

bool HealthAvoids(FSimWorld& World, FNpcId A, FNpcId B)
{
	if (World.Illnesses.Num() == 0 || (!FindVisibleIllness(World, A) && !FindVisibleIllness(World, B))) { return false; }
	const FNpcRecord* RA = World.FindNpc(A);
	const FNpcRecord* RB = World.FindNpc(B);
	if (!RA || !RB || HeaIsKin(*RA, *RB)) { return false; }      // on n'evite pas les siens
	if (HeaDraw(World, 2, SimSeed::Combine(A.Value, B.Value), (uint64)HeaToday(World)) >= World.Health.AvoidPerMille) { return false; }
	++World.HealthStats.Avoided;
	return true;
}

void HealthOnEncounter(FSimWorld& World, FNpcId A, FNpcId B)
{
	if (World.Illnesses.Num() == 0) { return; }
	HeaExpose(World, A, B, 3, false, 1000);
	HeaExpose(World, B, A, 3, false, 1000);
}

bool IsSickHome(const FSimWorld& World, FLocationId Home)
{
	for (const FSimIllness& I : World.Illnesses)                 // la liste des malades : vide presque toujours
	{
		const FNpcRecord* R = World.FindNpc(I.Npc);
		if (R && R->State.Home == Home && HeaVisible(World, I)) { return true; }
	}
	return false;
}

void HealthVillageDay(FSimWorld& World)
{
	if (!HealthOn(World)) { return; }
	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_Health);
	const int32 Today = HeaToday(World);
	const int32 DayOfYear = SimCalendar::ToDate(World.Now).DayOfYear;

	// 1) A la maison. Les malades d'hier soir seulement : une chaine ne traverse pas la maison en une nuit.
	if (World.Illnesses.Num() > 0)
	{
		const TArray<FSimIllness> Sick = World.Illnesses;
		TMap<uint32, TArray<FNpcId>> Homes;                       // rempli dans l'ordre de Population, lu par cle
		for (const FSimIllness& I : Sick) { if (const FNpcRecord* R = World.FindNpc(I.Npc)) { Homes.FindOrAdd(R->State.Home.Value); } }
		for (const FNpcRecord& R : World.Population)
		{
			TArray<FNpcId>* List = IsSimulatedNpc(R) ? Homes.Find(R.State.Home.Value) : nullptr;
			if (List) { List->Add(R.Identity.Id); }
		}
		for (const FSimIllness& I : Sick)
		{
			const FNpcRecord* R = World.FindNpc(I.Npc);
			const TArray<FNpcId>* List = R ? Homes.Find(R->State.Home.Value) : nullptr;
			if (!List) { continue; }
			for (const FNpcId& Other : *List) { if (Other != I.Npc) { HeaExpose(World, Other, I.Npc, 4, true, 1000); } }
		}
		for (FSimIllness& I : World.Illnesses) { I.CareToday = 0; }
	}

	// Phase 10D : une maladie tiree attend un voyageur rentre cette semaine ; soixante jours au plus.
	for (int32 i = World.SickWaits.Num() - 1; i >= 0; --i)
	{
		const FSimSickWait W = World.SickWaits[i];
		const FNpcId By = TravellerBack(World, 7);
		const bool bGood = World.Health.Diseases.IsValidIndex(W.Disease);
		const bool bBrings = bGood && By.IsValid() && !IsImmune(World, By, W.Disease) && !FindIllness(World, By);
		if (!bBrings && bGood && Today - W.Day < World.JourneyRules.SickWaitDays) { continue; }
		World.SickWaits.RemoveAt(i);
		if (!bBrings) { ++World.JourneyStats.SickLost; continue; }
		FSimOutbreak O;
		O.Disease = W.Disease;
		O.Day = Today;
		World.HealthStats.Outbreaks.Add(O);
		++World.JourneyStats.SickBrought;
		CatchDisease(World, By, W.Disease);
	}

	// 2) Un voyageur l'apporte : la meme chance chaque jour de sa saison.
	for (int32 d = 0; d < World.Health.Diseases.Num() && World.Population.Num() > 0; ++d)
	{
		const FDiseaseDef& D = World.Health.Diseases[d];
		if (D.ArrivalEveryDays <= 0 || (D.bPlague && !World.Health.bPlagueArrives) || !HeaInSeason(D, DayOfYear)) { continue; }
		const int32 Days = (int32)((int64)D.ArrivalEveryDays * HeaSeasonDays(D) / SimCalendar::DaysPerYear);
		const bool bDrawn = HeaDraw(World, 5, (uint64)d, (uint64)Today, FMath::Max(1, Days) - 1) == 0;
		if (bDrawn && JourneysOn(World))                           // phase 10D : la date reste celle du tirage, mais il faut quelqu'un pour l'apporter
		{
			FSimSickWait W;
			W.Disease = d;
			W.Day = Today;
			World.SickWaits.Add(W);
			continue;
		}
		if (!bDrawn) { continue; }
		// Le premier malade : un adulte au hasard, vingt essais au plus.
		for (int32 Try = 0; Try < 20; ++Try)
		{
			const FNpcRecord& R = World.Population[HeaDraw(World, 6 + Try, (uint64)d, (uint64)Today, World.Population.Num() - 1)];
			if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 14 || IsImmune(World, R.Identity.Id, d) || FindIllness(World, R.Identity.Id)) { continue; }
			FSimOutbreak O;
			O.Disease = d;
			O.Day = Today;
			World.HealthStats.Outbreaks.Add(O);
			CatchDisease(World, R.Identity.Id, d);
			break;
		}
	}
	if (DayOfYear == 0) { World.Immunities.RemoveAll([Today](const FSimImmunity& I) { return I.UntilDay <= Today; }); }
}

void HealthOnDailyLifeEnabled(FSimWorld& World)
{
	if (!HealthOn(World)) { return; }
	// Une maladie qui immunise a vie a deja circule parmi les plus de 15 ans, sauf la peste.
	for (int32 d = 0; d < World.Health.Diseases.Num(); ++d)
	{
		const FDiseaseDef& D = World.Health.Diseases[d];
		if (D.ImmunityDays >= 0 || D.bPlague) { continue; }
		for (const FNpcRecord& R : World.Population)
		{
			if (IsSimulatedNpc(R) && R.GetAgeYears(World.Now) > 15 && HeaDraw(World, 30, R.Identity.Id.Value, (uint64)d) < World.Health.StartImmunePerMille)
			{
				HeaImmunise(World, R.Identity.Id, d, -1);
			}
		}
	}
}

void ExecuteIllnessEnd(FSimWorld& World, FNpcId Id)
{
	const int32 At = HeaIndex(World, Id);
	const FNpcRecord* R = World.FindNpc(Id);
	if (At == INDEX_NONE || !R || !IsSimulatedNpc(*R) || World.Illnesses[At].EndMinute != HeaMinute(World)) { return; }   // elle a change : ce n'est plus la bonne fin
	const FSimIllness I = World.Illnesses[At];
	const FDiseaseDef& D = World.Health.Diseases[I.Disease];
	const int32 L = FMath::Min(World.Health.LethalMaxPerMille, CraftFrailPerMille(World, *R)   // phase 10A : le froid, une nourriture pauvre
		* IllnessLethality(World.Health, D, R->GetAgeYears(World.Now), R->State.HungryDays > 0, I.CareHours, D.DurationDays * World.Health.CareHoursPerDay) / 1000);
	if (HeaDraw(World, 31, Id.Value, (uint64)I.StartMinute) < L)
	{
		for (int32 k = World.HealthStats.Outbreaks.Num() - 1; k >= 0; --k)
		{
			if (World.HealthStats.Outbreaks[k].Disease == I.Disease) { ++World.HealthStats.Outbreaks[k].Deaths; break; }
		}
		KillNpc(World, Id, EChronicleType::Illness);              // retire la ligne (HealthOnDeath)
		return;
	}
	World.Illnesses.RemoveAt(At);
	HeaImmunise(World, Id, I.Disease, D.ImmunityDays);
	if (I.Severity == (uint8)EIllnessSeverity::Grave && I.CareHours == 0) { NoteExploit(World, Id, EExploit::SurvivedAlone); }   // phase 11D
}

void HealthOnLeave(FSimWorld& World, FNpcId Id)
{
	const int32 At = HeaIndex(World, Id);
	if (At != INDEX_NONE) { World.Illnesses.RemoveAt(At); }
}

void HealthOnDeath(FSimWorld& World, FNpcId Id)
{
	HealthOnLeave(World, Id);
	World.Immunities.RemoveAll([Id](const FSimImmunity& I) { return I.Npc == Id; });
}

void AddHealthOptions(const FSimWorld& World, const FNpcRecord& R, FActivityOptions& Options)
{
	using namespace SimUtility;
	if (World.Illnesses.Num() == 0 || !HealthOn(World)) { return; }
	const FHealthRules& H = World.Health;
	// Grave : au lit. Manger et dormir restent possibles.
	if (const FSimIllness* Mine = FindVisibleIllness(World, R.Identity.Id); Mine && Mine->Severity == (uint8)EIllnessSeverity::Grave)
	{
		Options.RemoveAll([](const FActivityOption& O)
		{
			return O.Option != EActivityOption::Eat && O.Option != EActivityOption::Sleep && O.Option != EActivityOption::Idle && O.Option != EActivityOption::Collapse;
		});
		return;
	}
	if (R.GetAgeYears(World.Now) < 12) { return; }
	const FSimLocation* Home = FindLocation(World, R.State.Home);
	if (!Home || !HealerCanVisit(World, R)) { return; }          // phase 10A : six malades par jour, pas plus
	const bool bHealer = IsHealer(World, R);
	const int32 N = World.Illnesses.Num();
	const int32 Start = (int32)(SimSeed::Combine(R.Identity.Id.Value, (uint64)HeaToday(World)) % (uint64)N);
	int32 BestPull = 0;
	FLocationId Where;
	for (int32 k = 0; k < FMath::Min(N, H.CareMaxReads); ++k)
	{
		const FSimIllness& I = World.Illnesses[(Start + k) % N];
		const FNpcRecord* S = World.FindNpc(I.Npc);
		if (!S || I.Npc == R.Identity.Id || I.CareToday >= H.CareHoursPerDay || !HeaVisible(World, I) || I.Severity == (uint8)EIllnessSeverity::Light) { continue; }
		if (!bHealer && TalkOn(World) && S->State.Home != R.State.Home && !KnowsSick(World, R.Identity.Id, I.Npc)) { continue; }   // phase 8C : on ne soigne que ce que l'on sait
		const FSimLocation* At = FindLocation(World, S->State.Home);
		const int32 Opinion = GetOpinion(World, R.Identity.Id, I.Npc, World.Now);
		if (!At || (Opinion <= 0 && !bHealer)) { continue; }          // le guerisseur, on vient le chercher
		// Aucun ordre « famille, puis voisins » : l'opinion et la distance suffisent.
		const FIntVector D = At->PositionMeters - Home->PositionMeters;
		const int32 Meters = FMath::Abs(D.X) + FMath::Abs(D.Y);
		int64 Pull = bHealer ? One : FMath::Min(One, Opinion * H.CarePerOpinion);
		if (I.Severity == (uint8)EIllnessSeverity::Strong) { Pull = Pull * 700 / 1000; }
		Pull = Pull * H.CareDistanceMeters / (H.CareDistanceMeters + Meters);
		if (Pull > BestPull) { BestPull = (int32)Pull; Where = S->State.Home; }
	}
	if (!Where.IsValid()) { return; }
	const int32 Values = ValueAt(World, R, ESimValue::Family) + ValueAt(World, R, ESimValue::Faith) - 100;   // -100..100
	const int32 Fear = EmotionLevel(World, R, EEmotion::Fear);
	const int32 C[] = { BestPull, InvQuadratic(R.Needs[(int32)ENeed::Fatigue].ValueAt(World.Now)), FMath::Max(300, Daylight(World.Now)) };
	FActivityOption& O = Options.AddDefaulted_GetRef();
	O.Option = EActivityOption::Care;
	O.Choice.Type = ENpcActivity::Care;
	O.Choice.Location = Where;
	O.Choice.DurationMinutes = H.CareMinutes;
	O.Score = (int32)((int64)Combine(C, UE_ARRAY_COUNT(C)) * (One + 3 * Values) / One * (One - FMath::Clamp(Fear, 0, One) / 2) / One);
	O.AddTerm(EScoreTerm::Bond, C[0]);
	O.AddTerm(EScoreTerm::Fatigue, C[1]);
	O.AddTerm(EScoreTerm::Emotion, One - FMath::Clamp(Fear, 0, One) / 2);
}

// Le malade de cette maison qu'il vient veiller. bFree : seulement ceux a qui personne n'a promis sa veille aujourd'hui.
static int32 HeaPatientAt(const FSimWorld& World, FNpcId Carer, FLocationId Where, bool bFree)
{
	int32 Best = INDEX_NONE;
	for (int32 k = 0; k < World.Illnesses.Num(); ++k)
	{
		const FSimIllness& I = World.Illnesses[k];
		const FNpcRecord* S = World.FindNpc(I.Npc);
		if (!S || S->State.Home != Where || I.Npc == Carer || !HeaVisible(World, I) || (bFree && I.CareToday >= World.Health.CareHoursPerDay)) { continue; }
		if (Best == INDEX_NONE || I.Severity > World.Illnesses[Best].Severity) { Best = k; }
	}
	return Best;
}

void HealthCareStart(FSimWorld& World, FNpcId Carer, FLocationId Where)
{
	const int32 At = HeaPatientAt(World, Carer, Where, true);
	if (At != INDEX_NONE) { World.Illnesses[At].CareToday = (uint8)FMath::Min(24, World.Illnesses[At].CareToday + FMath::Max(1, World.Health.CareMinutes / 60)); }
}

bool HealthCareEnd(FSimWorld& World, FNpcId Carer, FLocationId Where)
{
	const FNpcRecord* C = World.FindNpc(Carer);
	if (!C || !HealthOn(World)) { return false; }
	// Le plus mal en point de la maison ; a egalite, le plus petit Id (ordre de la liste).
	const int32 Best = HeaPatientAt(World, Carer, Where, false);
	if (Best == INDEX_NONE) { return false; }                    // gueri ou mort entre-temps
	const int32 Hours = FMath::Max(1, World.Health.CareMinutes / 60);
	FSimIllness& I = World.Illnesses[Best];
	const FNpcId Patient = I.Npc;

	// Un repas porte au malade : chez lui, sinon apporte de chez le soignant. Sans repas, la veille compte moitie.
	FNpcRecord* S = World.FindNpc(Patient);
	FNpcNeed& Hunger = S->Needs[(int32)ENeed::Hunger];
	bool bFed = Hunger.ValueAt(World.Now) < World.DailyLife.HungerPerPortion;
	const FLocationId Larders[2] = { Where, C->State.Home };
	for (const FLocationId& L : Larders)
	{
		FSimLocation* Larder = bFed ? nullptr : SimStock::Find(World, L);
		for (const FGoodIndex Food : World.Eco.Foods)
		{
			if (bFed || !Larder || SimStock::Consume(World, *Larder, Food, 1) == 0) { continue; }
			Hunger.SetValue(Hunger.ValueAt(World.Now) - World.DailyLife.HungerPerPortion, World.Now);
			S->State.HungryDays = S->State.HungryDays > 0 ? S->State.HungryDays - 1 : 0;
			bFed = true;
		}
	}
	{ World.Illnesses[Best].CareHours = (uint8)FMath::Min(255, World.Illnesses[Best].CareHours + (bFed ? Hours : Hours / 2) * (IsHealer(World, *C) ? World.Trade.HealerCarePerMille : 1000) / 1000); }
	const bool bHealer = IsHealer(World, *C);
	NoteHealerVisit(World, *C, S->State.Home);

	++World.HealthStats.CareGiven;
	World.HealthStats.CareByKin += HeaIsKin(*C, *S) ? 1 : 0;
	World.HealthStats.CareByFriend += !HeaIsKin(*C, *S) && AreFriends(World, Carer, Patient) ? 1 : 0;
	World.HealthStats.CareByHousemate += C->State.Home == S->State.Home ? 1 : 0;
	const bool bGuest = C->State.Home != S->State.Home;
	AddService(World, Patient, Carer, EServiceKind::Care, 10);
	// Une visite de deux heures est une rencontre. Au taux « meme maison », les parents qui soignent portaient la peste de maison
	// en maison : 32 % de morts dans un cas sur dix, meme avec 6 pour mille par rencontre. Ceux de la maison sont deja exposes la nuit.
	if (bGuest) { HeaExpose(World, Carer, Patient, 32, false, bHealer ? World.Trade.HealerExposePerMille : 1000); }
	return true;
}

bool ValidateHealth(const FSimWorld& World, FString& OutError)
{
	for (int32 k = 0; k < World.Illnesses.Num(); ++k)
	{
		const FSimIllness& I = World.Illnesses[k];
		const FNpcRecord* R = World.FindNpc(I.Npc);
		if (!R || !IsSimulatedNpc(*R) || !World.Health.Diseases.IsValidIndex(I.Disease) || I.Severity > 2 || I.EndMinute < HeaMinute(World)
			|| (k > 0 && World.Illnesses[k - 1].Npc.Value >= I.Npc.Value))
		{
			OutError = FString::Printf(TEXT("Malade %u : mort, inconnu, en retard ou mal trie"), I.Npc.Value);
			return false;
		}
	}
	for (int32 k = 1; k < World.Immunities.Num(); ++k)
	{
		if (HeaImmuneKey(World.Immunities[k - 1]) >= HeaImmuneKey(World.Immunities[k])) { OutError = TEXT("Immunites mal triees"); return false; }
	}
	return true;
}

FString DescribeHealth(const FSimWorld& World)
{
	const FHealthStats& S = World.HealthStats;
	FString Text = FString::Printf(TEXT("Sante : %d malades, %d immunites en memoire ; soins %lld, dont %lld par la famille, %lld par des amis et %lld sous le meme toit ; %lld rencontres evitees"),
		World.Illnesses.Num(), World.Immunities.Num(), (long long)S.CareGiven, (long long)S.CareByKin, (long long)S.CareByFriend, (long long)S.CareByHousemate, (long long)S.Avoided);
	for (int32 d = 0; d < World.Health.Diseases.Num(); ++d)
	{
		int32 Arrivals = 0, Cases = 0, Deaths = 0, Worst = 0;
		for (const FSimOutbreak& O : S.Outbreaks)
		{
			if (O.Disease != d) { continue; }
			++Arrivals;
			Cases += O.Cases;
			Deaths += O.Deaths;
			Worst = FMath::Max(Worst, O.Deaths);
		}
		Text += FString::Printf(TEXT("\n  %s : %d arrivees, %d malades, %d morts (pire arrivee : %d)"), World.Health.Diseases[d].Name, Arrivals, Cases, Deaths, Worst);
	}
	return Text;
}

FString FormatHealthSheet(const FSimWorld& World, FNpcId Id)
{
	static const TCHAR* const Severity[] = { TEXT("legere"), TEXT("forte"), TEXT("grave") };
	FString Text = TEXT("  Sante : ");
	if (const FSimIllness* I = FindIllness(World, Id))
	{
		Text += FString::Printf(TEXT("%s, %s%s, encore %d jours, %d heures de soins"), World.Health.Diseases[I->Disease].Name, Severity[FMath::Min<int32>(I->Severity, 2)],
			HeaVisible(World, *I) ? TEXT("") : TEXT(" (en incubation, personne ne le sait)"), (I->EndMinute - HeaMinute(World)) / (24 * 60), (int32)I->CareHours);
	}
	else { Text += TEXT("bonne"); }
	for (int32 d = 0; d < World.Health.Diseases.Num(); ++d) { if (IsImmune(World, Id, d)) { Text += FString::Printf(TEXT(" ; immunise : %s"), World.Health.Diseases[d].Name); } }
	return Text;
}

FArchive& operator<<(FArchive& Ar, FSimIllness& I)
{
	Ar << I.Npc; Ar << I.Disease; Ar << I.Severity; Ar << I.CareHours; Ar << I.CareToday; Ar << I.StartMinute; Ar << I.EndMinute;
	return Ar;
}

FArchive& operator<<(FArchive& Ar, FSimImmunity& I)
{
	Ar << I.Npc; Ar << I.Disease; Ar << I.UntilDay;
	return Ar;
}
