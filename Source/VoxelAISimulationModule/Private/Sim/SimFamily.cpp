#include "Sim/SimFamily.h"
#include "Sim/SimWorld.h"
#include "Sim/SimUtility.h"
#include "Sim/SimBond.h"
#include "Sim/SimCouple.h"
#include "Sim/SimHealth.h"
#include "Sim/SimEmotion.h"
#include "Sim/SimMind.h"
#include "Sim/SimTenure.h"
#include "Sim/SimArchive.h"
#include "Sim/SimCalendar.h"
#include "Npc/PopulationGenerator.h"
#include "Random/SimSeed.h"
#include "Algo/BinarySearch.h"

// Phase 8B : la famille. Noms prefixes "Fam" : uniques dans le build unity.
namespace
{
	int32 FamToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
	int32 FamDecade(int32 Age) { return FMath::Clamp(Age / 10, 0, 10); }

	int32 FamDraw(uint64 Seed, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
	{
		const uint64 Key = SimSeed::Combine(SimSeed::Combine(Seed, (uint64)ESeedDomain::Family), Use);
		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
		return (int32)Rng.RangeInt(0, Max);
	}

	bool FamAlive(const FSimWorld& World, FNpcId Id)
	{
		const FNpcRecord* R = Id.IsValid() ? World.FindNpc(Id) : nullptr;
		return R && IsSimulatedNpc(*R);
	}

	bool FamHungry(const FNpcRecord& R) { return R.State.HungryDays > 0; }

	int32 FamDelayIndex(const FSimWorld& World, FNpcId Mother)
	{
		return World.BirthDelays.IndexOfByPredicate([Mother](const FSimBirthDelay& D) { return D.Mother == Mother; });
	}

	const FSimFiliation* FamFiliation(const FSimWorld& World, FNpcId Child)
	{
		return World.Filiations.FindByPredicate([Child](const FSimFiliation& F) { return F.Child == Child; });
	}

	int32 FamApprenticeAt(const FSimWorld& World, FNpcId Id)
	{
		return Algo::LowerBoundBy(World.Apprentices, Id.Value, [](const FSimApprentice& A) { return A.Npc.Value; });
	}

	const FSimCarer* FamCarer(const FSimWorld& World, FNpcId Id)
	{
		const int32 At = Algo::LowerBoundBy(World.Carers, Id.Value, [](const FSimCarer& C) { return C.Npc.Value; });
		return World.Carers.IsValidIndex(At) && World.Carers[At].Npc == Id ? &World.Carers[At] : nullptr;
	}

	// Une femme d'experience pres d'elle : une parente de la maison, sa mere, une amie, qui a deja eu un enfant.
	bool FamMidwife(const FSimWorld& World, const FNpcRecord& Mother)
	{
		auto Knows = [&World](const FNpcRecord* R)
		{
			return R && IsSimulatedNpc(*R) && R->Identity.Sex == ENpcSex::Female && World.ChildrenByParent.Contains(R->Identity.Id.Value);
		};
		if (Knows(World.FindNpc(Mother.Identity.Mother))) { return true; }
		if (const TArray<uint32>* Sisters = World.ChildrenByParent.Find(Mother.Identity.Mother.Value))
		{
			for (const uint32 S : *Sisters) { if (S != Mother.Identity.Id.Value && Knows(World.FindNpc(FNpcId(S)))) { return true; } }
		}
		TArray<FNpcId> Friends;
		FriendsOf(World, Mother.Identity.Id, Friends);
		for (const FNpcId& F : Friends) { if (Knows(World.FindNpc(F))) { return true; } }
		return false;
	}

	// ---------- Garde ----------
	void FamChooseCarers(FSimWorld& World, const TArray<TArray<int32>>& Living)
	{
		World.Carers.Reset();
		if (!World.Family.bCare) { return; }
		const FFamilyRules& F = World.Family;
		for (int32 h = 0; h < World.Locations.Num(); ++h)
		{
			FNpcId Child;
			for (const int32 P : Living[h])
			{
				const FNpcRecord& R = World.Population[P];
				if (R.GetAgeYears(World.Now) < F.CareBelowAge) { Child = R.Identity.Id; break; }
			}
			if (!Child.IsValid()) { continue; }
			// Le score : qui perd le moins a rester. A egalite, l'ordre de Population.
			int32 Best = INDEX_NONE, BestScore = 0;
			auto Consider = [&](int32 P, int32 Score) { if (Score > BestScore) { Best = P; BestScore = Score; } };
			const FNpcRecord& C = *World.FindNpc(Child);
			for (const int32 P : Living[h])
			{
				const FNpcRecord& R = World.Population[P];
				const int32 Age = R.GetAgeYears(World.Now);
				if (HealthWorkPerMille(World, R.Identity.Id) == 0) { continue; }
				if (Age > 60) { Consider(P, 900 - FMath::Max(0, Age - 75) * 40); }
				else if (R.Identity.Id == C.Identity.Mother || R.Identity.Id == C.Identity.Father) { Consider(P, R.State.Job.IsValid() ? 300 : 400); }
				else if (Age >= 16) { Consider(P, R.State.Job.IsValid() ? 250 : 700); }
				else if (Age >= F.CareSiblingAge) { Consider(P, 600 - (Age - F.CareSiblingAge) * 40); }
			}
			// Un voisin ami, trop vieux pour travailler, si personne de la maison n'est libre.
			if (BestScore < 500 && World.NeighboursOfLocation.IsValidIndex(h))
			{
				const FNpcId Head = HouseholdHead(World, World.Locations[h].Id);
				for (const int32 N : World.NeighboursOfLocation[h])
				{
					if (!Living.IsValidIndex(N)) { continue; }
					for (const int32 P : Living[N])
					{
						const FNpcRecord& R = World.Population[P];
						if (Head.IsValid() && R.GetAgeYears(World.Now) > 60 && R.GetAgeYears(World.Now) < 75 && AreFriends(World, Head, R.Identity.Id)) { Consider(P, 500); }
					}
				}
			}
			if (Best == INDEX_NONE) { continue; }
			const FNpcRecord& R = World.Population[Best];
			const bool bGuest = R.State.Home != World.Locations[h].Id;
			const int32 At = Algo::LowerBoundBy(World.Carers, R.Identity.Id.Value, [](const FSimCarer& X) { return X.Npc.Value; });
			if (World.Carers.IsValidIndex(At) && World.Carers[At].Npc == R.Identity.Id) { continue; }   // un voisin ne garde qu'une maison
			FSimCarer New;
			New.Npc = R.Identity.Id;
			New.Home = World.Locations[h].Id;
			World.Carers.Insert(New, At);
			FFamilyStats& S = World.FamilyStats;
			++(bGuest ? S.CareByFriend : R.GetAgeYears(World.Now) > 60 ? S.CareByElder : R.GetAgeYears(World.Now) < 16 ? S.CareBySibling : S.CareByParent);
			if (bGuest) { AddService(World, HouseholdHead(World, New.Home), R.Identity.Id, EServiceKind::ChildCare, 4); }
		}
	}

	// ---------- Orphelins ----------
	void FamAdopt(FSimWorld& World, FNpcId Id, bool bFirst)
	{
		const FFamilyRules& F = World.Family;
		const FNpcRecord& Child = *World.FindNpc(Id);
		const FLocationId Old = Child.State.Home;
		TArray<FLocationId> Homes;
		TArray<uint8> Kin;
		auto Add = [&](FNpcId Who, uint8 bKin)
		{
			const FNpcRecord* R = Homes.Num() < F.OrphanMaxHomes && Who.IsValid() ? World.FindNpc(Who) : nullptr;
			if (!R || !IsSimulatedNpc(*R) || R->GetAgeYears(World.Now) < 16 || R->State.Home == Old || Homes.Contains(R->State.Home)) { return; }
			Homes.Add(R->State.Home);
			Kin.Add(bKin);
		};
		const FNpcId Parents[2] = { Child.Identity.Mother, Child.Identity.Father };
		for (const FNpcId& P : Parents) { if (const TArray<uint32>* S = World.ChildrenByParent.Find(P.Value)) { for (const uint32 V : *S) { Add(FNpcId(V), 1); } } }
		for (const FNpcId& P : Parents)
		{
			const FNpcRecord* PR = P.IsValid() ? World.FindNpc(P) : nullptr;
			if (!PR) { continue; }
			const FNpcId Grand[2] = { PR->Identity.Mother, PR->Identity.Father };
			for (const FNpcId& G : Grand)
			{
				Add(G, 1);
				if (const TArray<uint32>* S = G.IsValid() ? World.ChildrenByParent.Find(G.Value) : nullptr) { for (const uint32 V : *S) { Add(FNpcId(V), 1); } }
			}
		}
		for (const FNpcId& P : Parents)
		{
			TArray<FNpcId> Friends;
			if (P.IsValid()) { FriendsOf(World, P, Friends); }
			for (const FNpcId& X : Friends) { Add(X, 0); }
		}
		const int32 h = (int32)Old.Value - 1;
		if (World.NeighboursOfLocation.IsValidIndex(h))
		{
			for (const int32 N : World.NeighboursOfLocation[h]) { if (World.Locations.IsValidIndex(N)) { Add(HouseholdHead(World, World.Locations[N].Id), 0); } }
		}
		FLocationId Best;
		int32 BestScore = F.OrphanAccept - 1;
		for (int32 k = 0; k < Homes.Num(); ++k)
		{
			const FNpcId Head = HouseholdHead(World, Homes[k]);
			const FNpcRecord* H = World.FindNpc(Head);
			const FSimLocation* L = FindLocation(World, Homes[k]);
			if (!H || !L) { continue; }
			int32 Parent = 0;
			for (const FNpcId& P : Parents) { if (P.IsValid()) { Parent = FMath::Max(Parent, GetOpinion(World, Head, P, World.Now)); } }
			int32 Score = 450 + 4 * GetOpinion(World, Head, Id, World.Now) + 3 * Parent + 4 * (ValueAt(World, *H, ESimValue::Family) - 50) + (Kin[k] ? 150 : 0);
			Score -= 30 * FMath::Max(0, (int32)L->Mouths - 3);
			if (World.Eco.IsReady())
			{
				const int32 Days = CountHomeFood(World, *L).DaysLeft;
				Score -= Days < 10 ? 500 : Days < 30 ? 200 : 0;
			}
			if (Score > BestScore) { BestScore = Score; Best = Homes[k]; }
		}
		World.FamilyStats.Orphans += bFirst ? 1 : 0;
		if (!Best.IsValid()) { return; }                          // personne n'accepte : il reste seul, et sa demande de nourriture se voit
		// Le dernier emporte ce qui se mange. La bourse le suit, sur lui : elle est a lui.
		FSimLocation* From = SimStock::Find(World, Old);
		FSimLocation* To = SimStock::Find(World, Best);
		if (From && To && From->Mouths <= 1 && World.Eco.IsReady())
		{
			const FHomeFood Food = CountHomeFood(World, *From);
			for (int32 c = 1; c < (int32)ECrop::Count; ++c) { SimStock::Move(World, *From, *To, World.Eco.Crop[c], Food.FreeKg[c]); }
			const int64 Purse = FMath::Max<int64>(0, From->Money);
			From->Money -= Purse;
			World.FindNpc(Id)->State.Money += Purse;
		}
		SetHome(World, *World.FindNpc(Id), Best);
		++World.FamilyStats.Adopted;
	}

	// ---------- Metier ----------
	EInterest FamInterestOf(const FSimJobDef& Job)
	{
		if (Job.bWorksLand || Job.Name == TEXT("Woodcutter")) { return EInterest::Nature; }
		if (Job.Name == TEXT("Merchant")) { return EInterest::Trade; }
		if (Job.Name == TEXT("Guard")) { return EInterest::Combat; }
		if (Job.Name == TEXT("Innkeeper")) { return EInterest::Festivity; }
		return EInterest::Craft;
	}

	FNpcId FamFindMaster(const FSimWorld& World, const FNpcRecord& R, int32 JobIndex, int32 MaxMeters)
	{
		const FSimLocation* Home = FindLocation(World, R.State.Home);
		FNpcId Best;
		int32 BestScore = MIN_int32;
		for (const FNpcRecord& M : World.Population)             // une fois dans la vie, au Nouvel An
		{
			if (!IsSimulatedNpc(M) || M.State.Job != World.Jobs[JobIndex].Id || M.GetAgeYears(World.Now) < 20) { continue; }
			const FSimLocation* L = FindLocation(World, M.State.Home);
			if (!Home || !L) { continue; }
			const FIntVector D = L->PositionMeters - Home->PositionMeters;
			const int32 Meters = FMath::Abs(D.X) + FMath::Abs(D.Y);
			const int32 Opinion = GetOpinion(World, M.Identity.Id, R.Identity.Id, World.Now);
			if (Meters > MaxMeters || Opinion < 0) { continue; }
			int32 Taken = 0;
			for (const FSimApprentice& A : World.Apprentices) { Taken += A.Master == M.Identity.Id && A.Npc != R.Identity.Id ? 1 : 0; }
			if (Taken >= World.Family.MaxApprentices) { continue; }
			const int32 Score = Opinion * 20 - Meters / 10;
			if (Score > BestScore) { BestScore = Score; Best = M.Identity.Id; }
		}
		return Best;
	}

	void FamTrade(FSimWorld& World, FNpcId Id)
	{
		const FFamilyRules& F = World.Family;
		const FNpcRecord& R = *World.FindNpc(Id);
		const int32 Age = R.GetAgeYears(World.Now);
		int32 At = FamApprenticeAt(World, Id);
		if (!(World.Apprentices.IsValidIndex(At) && World.Apprentices[At].Npc == Id))
		{
			// A 12 ans : le metier d'un de ses parents, celui qui lui plait le plus. A defaut, la terre de la maison.
			int32 Job = INDEX_NONE;
			FNpcId Master;
			const FNpcId Parents[2] = { R.Identity.Father, R.Identity.Mother };
			for (const FNpcId& P : Parents)
			{
				const FNpcRecord* PR = P.IsValid() ? World.FindNpc(P) : nullptr;
				const int32 J = PR && IsSimulatedNpc(*PR) && PR->State.Job.IsValid() ? (int32)PR->State.Job.Value - 1 : INDEX_NONE;
				if (World.Jobs.IsValidIndex(J) && (Job == INDEX_NONE || TradeTaste(World, R, J) > TradeTaste(World, R, Job))) { Job = J; Master = P; }
			}
			if (Job == INDEX_NONE && FindParcel(World, R.State.Home))
			{
				Job = World.Jobs.IndexOfByPredicate([](const FSimJobDef& J) { return J.bWorksLand; });
				Master = HouseholdHead(World, R.State.Home);
			}
			if (Job == INDEX_NONE) { return; }
			FSimApprentice A;
			A.Npc = Id;
			A.Master = Master;
			A.SinceDay = FamToday(World);
			A.Job = (uint8)(Job + 1);
			World.Apprentices.Insert(A, At);
		}
		const int32 Passion = PassionJob(World, R);
		FSimApprentice A = World.Apprentices[At];
		if (Age < 14 || ((A.Flags & ApprenticeFlag::Decided) && (Passion == INDEX_NONE || Passion == A.Job - 1))) { return; }
		if (!(A.Flags & ApprenticeFlag::Decided))
		{
			++World.FamilyStats.Decided;
			World.FamilyStats.Passionate += Passion != INDEX_NONE ? 1 : 0;
		}
		A.Flags |= ApprenticeFlag::Decided | (Passion != INDEX_NONE ? ApprenticeFlag::Passion : 0);
		const int32 Now = TradeTaste(World, R, A.Job - 1);
		// Sa passion est celle de ses parents, ou son metier lui plait assez : il y reste.
		if (Passion != A.Job - 1 && (Passion != INDEX_NONE || Now < F.TasteThreshold))
		{
			int32 Job = INDEX_NONE, BestTaste = Now;
			FNpcId Master;
			for (int32 J = 0; J < NumOpenJobs(World); ++J)
			{
				const int32 Taste = TradeTaste(World, R, J) * (J == Passion ? 3 : 1);
				if (J == A.Job - 1 || Taste <= BestTaste || (Passion != INDEX_NONE && J != Passion)) { continue; }
				const FNpcId M = FamFindMaster(World, R, J, J == Passion ? F.PassionMasterMeters : F.MasterMeters);
				if (M.IsValid()) { Job = J; Master = M; BestTaste = Taste; }
			}
			if (Job != INDEX_NONE)
			{
				World.FamilyStats.Changed += (A.Flags & ApprenticeFlag::Changed) ? 0 : 1;
				A.Job = (uint8)(Job + 1);
				A.Master = Master;
				A.SinceDay = FamToday(World);
				A.Flags |= ApprenticeFlag::Changed;
			}
			else if (Passion != INDEX_NONE)
			{
				++World.FamilyStats.Refused;                       // il reessaiera l'an prochain
				World.Apprentices[At] = A;
				AddFeeling(World, Id, EEmotion::Grief, F.PassionGrief, EFeelingCause::DreamRefused, 0);
				return;
			}
		}
		World.Apprentices[At] = A;
	}

	// ---------- Heritage ----------
	void FamPay(FSimWorld& World, FSimLocation& From, FNpcId Heir, int64 Money)
	{
		FNpcRecord& H = *World.FindNpc(Heir);
		if (Money <= 0) { return; }
		if (H.GetAgeYears(World.Now) < 18) { From.Money -= Money; H.State.Money += Money; return; }   // un mineur garde son argent sur lui
		if (FSimLocation* To = SimStock::Find(World, H.State.Home)) { if (To != &From) { PayMoney(From, *To, Money); } }
	}

	bool FamDefied(const FSimWorld& World, FNpcId Parent, FNpcId Child)
	{
		for (const FOpinionLine& L : ExplainOpinion(World, Parent, Child, World.Now)) { if (L.Reason == EOpinionReason::Defiance && L.Value < 0) { return true; } }
		return false;
	}
}

bool FamilyOn(const FSimWorld& World) { return World.Family.bEnabled && World.bDailyLifeEnabled; }

// =====================================================================
//  Naissances
// =====================================================================
bool FamilyBirthNow(FSimWorld& World, FNpcId IdM, FNpcId IdF)
{
	if (!FamilyOn(World)) { return true; }
	const FNpcRecord& M = *World.FindNpc(IdM);
	const FNpcRecord& F = *World.FindNpc(IdF);
	const FSimIllness* IM = FindVisibleIllness(World, IdM);
	const FSimIllness* IF = FindVisibleIllness(World, IdF);
	const bool bWait = GetOpinion(World, IdM, IdF, World.Now) < 0 || GetOpinion(World, IdF, IdM, World.Now) < 0 || FamHungry(M) || FamHungry(F)
		|| (IM && IM->Severity == (uint8)EIllnessSeverity::Grave) || (IF && IF->Severity == (uint8)EIllnessSeverity::Grave);
	int32 At = FamDelayIndex(World, IdM);
	if (!bWait)
	{
		if (At != INDEX_NONE) { World.BirthDelays.RemoveAt(At); }
		return true;
	}
	if (At == INDEX_NONE)
	{
		FSimBirthDelay D;
		D.Mother = IdM;
		At = World.BirthDelays.Add(D);
	}
	if (++World.BirthDelays[At].Count >= World.Family.MaxDelays)
	{
		World.BirthDelays.RemoveAt(At);                          // la suivante est deja dans la file
		++World.FamilyStats.Cancelled;
		return false;
	}
	++World.FamilyStats.Delayed;
	const int32 Span = World.Family.DelayMaxDays - World.Family.DelayMinDays;
	const int32 Days = World.Family.DelayMinDays + FamDraw(World.WorldSeed, 1, IdM.Value, (uint64)World.Now, FMath::Max(0, Span));
	ScheduleEvent(World, World.Now + (FSimTime)Days * SimTime::Day, ESimEventType::Birth, IdM, IdF);
	return false;
}

bool FamilyIsRecognised(const FSimWorld& World, FNpcId Child, FNpcId Father)
{
	const FSimFiliation* F = World.Filiations.Num() > 0 ? FamFiliation(World, Child) : nullptr;
	return !F || F->LegalFather == Father;
}

void FamilyRecognise(FSimWorld& World, FNpcId Child, FNpcId Father, bool bAccept)
{
	FSimFiliation* F = World.Filiations.FindByPredicate([Child](const FSimFiliation& X) { return X.Child == Child; });
	if (!F) { F = &World.Filiations.AddDefaulted_GetRef(); F->Child = Child; }
	F->LegalFather = bAccept ? Father : FNpcId();              // une reconnaissance tardive reste possible
	F->Flags = bAccept ? 0 : 1;
}

void FamilyAfterBirth(FSimWorld& World, FNpcId IdChild)
{
	if (!FamilyOn(World)) { return; }
	const FNpcRecord& C = *World.FindNpc(IdChild);
	const FNpcId IdM = C.Identity.Mother, IdF = C.Identity.Father;
	const FNpcRecord* M = World.FindNpc(IdM);
	const FNpcRecord* F = World.FindNpc(IdF);
	if (M && F && M->State.Spouse != IdF)
	{
		// Hors mariage. Il compare : son honneur, sa famille, son affection pour elle, et ce qu'il risque chez lui.
		const FNpcRecord* Wife = F->State.Spouse.IsValid() ? World.FindNpc(F->State.Spouse) : nullptr;
		const int32 Yes = 400 + 4 * (ValueAt(World, *F, ESimValue::Honour) - 50) + 5 * (ValueAt(World, *F, ESimValue::Family) - 50) + 4 * GetOpinion(World, IdF, IdM, World.Now);
		const int32 No = 300 + (Wife && Wife->State.bAlive ? 300 + 2 * GetOpinion(World, IdF, F->State.Spouse, World.Now) : 0);
		FamilyRecognise(World, IdChild, IdF, Yes >= No);
		if (Yes < No) { WitnessHome(World, M->State.Home, EFactType::UnrecognisedChild, IdF, IdChild.Value); }
	}
	if (!M || !IsSimulatedNpc(*M)) { return; }
	int32 Risk = World.Family.MotherDeathPerMille * 1000;       // en millioniemes
	if (FamHungry(*M)) { Risk = Risk / 1000 * World.Family.MotherHungryPerMille; }
	if (FamMidwife(World, *M)) { Risk = Risk / 1000 * World.Family.MidwifePerMille; }
	if (HasHealer(World)) { Risk = Risk / 1000 * World.Trade.HealerBirthPerMille; }   // phase 10A
	if (FamDraw(World.WorldSeed, 2, IdM.Value, IdChild.Value, 999999) < Risk)
	{
		++World.FamilyStats.MothersDead;
		KillNpc(World, IdM, EChronicleType::Childbirth);
	}
}

bool FamilySpare(FSimWorld& World, FNpcId Id, uint8& OutCause)
{
	OutCause = (uint8)EChronicleType::Death;
	const FNpcRecord* R = World.FindNpc(Id);
	if (!FamilyOn(World) || !R || !IsSimulatedNpc(*R)) { return false; }
	if (World.Now - R->Identity.BirthTime < (FSimTime)World.Family.NewbornDays * SimTime::Day)
	{
		OutCause = (uint8)EChronicleType::Childbirth;
		++World.FamilyStats.NewbornDead;
	}
	const int32 Decade = FamDecade(R->GetAgeYears(World.Now));
	if (FamDraw(World.WorldSeed, 3, Id.Value, (uint64)World.Now) >= World.Family.SparedPerMille[Decade]) { return false; }
	// Une autre date, tiree avec la meme table depuis aujourd'hui. Graine neuve : l'ancien flux redonnerait la meme mort.
	const FSimTime When = DrawFutureDeath(World.Params, SimSeed::Combine(R->Identity.Seed, (uint64)World.Now), R->Identity.BirthTime, World.Now + 1);
	ScheduleEvent(World, When, ESimEventType::Death, Id);
	++World.FamilyStats.Spared;
	return true;
}

// =====================================================================
//  Chaque jour, chaque annee
// =====================================================================
void FamilyVillageDay(FSimWorld& World)
{
	if (!FamilyOn(World)) { World.Carers.Reset(); return; }
	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_Family);
	TArray<TArray<int32>> Living;
	Living.SetNum(World.Locations.Num());
	for (int32 i = 0; i < World.Population.Num(); ++i)
	{
		const FNpcRecord& R = World.Population[i];
		const int32 h = (int32)R.State.Home.Value - 1;
		if (IsSimulatedNpc(R) && Living.IsValidIndex(h)) { Living[h].Add(i); }
	}
	// Les orphelins : aucun grand dans la maison. Tout de suite la premiere nuit, puis tous les trente jours.
	const int32 Today = FamToday(World);
	TArray<FNpcId> Alone;
	for (const TArray<int32>& House : Living)
	{
		bool bAdult = House.Num() == 0;
		for (const int32 P : House) { bAdult |= World.Population[P].GetAgeYears(World.Now) >= World.Family.OrphanAge; }
		if (!bAdult) { for (const int32 P : House) { Alone.Add(World.Population[P].Identity.Id); } }
	}
	TArray<FNpcId> Still;
	for (const FNpcId& Id : Alone)
	{
		const bool bFirst = !World.OrphansAlone.Contains(Id);
		if (bFirst || (Today + (int32)(Id.Value % 97)) % World.Family.OrphanRetryDays == 0) { FamAdopt(World, Id, bFirst); }
		Still.Add(Id);
	}
	World.OrphansAlone = Still;
	FamChooseCarers(World, Living);
}

void FamilyNewYear(FSimWorld& World)
{
	if (!FamilyOn(World)) { return; }
	const FFamilyRules& F = World.Family;
	TArray<FNpcId> Young;
	TMap<uint32, TArray<int32>> Adults;                          // maison -> positions ; lu par cle
	for (int32 i = 0; i < World.Population.Num(); ++i)
	{
		FNpcRecord& R = World.Population[i];
		if (!IsSimulatedNpc(R)) { continue; }
		const int32 Age = R.GetAgeYears(World.Now);
		if (Age < 18) { Young.Add(R.Identity.Id); }
		else
		{
			Adults.FindOrAdd(R.State.Home.Value).Add(i);
			// Majeur : l'heritage qu'il portait sur lui rejoint la bourse de sa maison.
			if (FSimLocation* Home = R.State.Money > 0 ? SimStock::Find(World, R.State.Home) : nullptr) { Home->Money += R.State.Money; R.State.Money = 0; }
		}
	}
	for (const FNpcId& Id : Young)
	{
		const FNpcRecord& R = *World.FindNpc(Id);
		if (R.GetAgeYears(World.Now) >= 12 && !R.State.Job.IsValid()) { FamTrade(World, Id); }
		// Les valeurs de la maison ou il grandit : un point par an, si l'ecart se voit.
		const TArray<int32>* House = Adults.Find(World.FindNpc(Id)->State.Home.Value);
		for (int32 v = 0; House && v < (int32)ESimValue::Count; ++v)
		{
			int32 Sum = 0;
			for (const int32 P : *House) { Sum += ValueAt(World, World.Population[P], (ESimValue)v); }
			const int32 Gap = Sum / House->Num() - ValueAt(World, *World.FindNpc(Id), (ESimValue)v);
			if (FMath::Abs(Gap) > F.ValueGap) { DriftValue(World, Id, (ESimValue)v, Gap > 0 ? F.ValueStep : -F.ValueStep); }
		}
	}
	// Forme, ou mort : la ligne d'apprenti ne sert plus.
	World.Apprentices.RemoveAll([&World](const FSimApprentice& A)
	{
		const FNpcRecord* R = World.FindNpc(A.Npc);
		return !R || !IsSimulatedNpc(*R) || R->GetAgeYears(World.Now) >= 24;
	});
	const int32 Oldest = FamToday(World) - F.LogYears * SimCalendar::DaysPerYear;
	World.Inheritances.RemoveAll([Oldest](const FSimInheritance& I) { return I.Day < Oldest; });
}

int32 ChildWorkPerMille(int32 Age)
{
	if (Age < 7) { return 0; }
	if (Age < 12) { return 200 + (Age - 7) * 60; }
	return FMath::Min(1000, 500 + (Age - 12) * 125);
}

int32 FamilyWorkPerMille(const FSimWorld& World, const FNpcRecord& R)
{
	int32 Work = HealthOn(World) ? HealthWorkPerMille(World, R.Identity.Id) : 1000;
	Work = Work * InjuryWorkPerMille(World, R.Identity.Id) / 1000;   // phase 9
	if (World.Bonds.Num() > 0) { Work = Work * ThrallWorkPerMille(World, R) / 1000; }   // phase 11C : il ralentit, s'il le veut
	if (World.Legends.Drained.Num() > 0) { Work = Work * LegendWorkPerMille(World, R.Identity.Id) / 1000; }   // phase 11D : vide de son energie
	if (!FamilyOn(World)) { return Work; }
	const int32 Age = R.GetAgeYears(World.Now);
	Work = Work * ChildWorkPerMille(Age) / 1000;
	if (Age >= 16 && Age <= 60 && FamCarer(World, R.Identity.Id)) { Work = Work * World.Family.CarerWorkPerMille / 1000; }
	if (Age >= 16 && Age < 24)
	{
		const FSimApprentice* A = FindApprentice(World, R.Identity.Id);
		if (A && R.State.Job.Value == A->Job)
		{
			// 800 + 50 par annee de formation jusqu'a 16 ans, puis 100 par an.
			const int32 Years = (FamToday(World) - A->SinceDay) / SimCalendar::DaysPerYear;
			const int32 Since16 = FMath::Min(Years, Age - 16);
			Work = Work * FMath::Min(1000, 800 + 50 * (Years - Since16) + 100 * Since16) / 1000;
		}
	}
	return Work;
}

bool IsLightWorker(const FSimWorld& World, const FNpcRecord& R)
{
	if (!FamilyOn(World)) { return false; }
	const int32 Age = R.GetAgeYears(World.Now), Hour = (int32)(TimeOfDay(World.Now) / SimTime::Hour);
	return Age >= 7 && Age < 12 && Hour >= World.Family.ChildWorkFromHour && Hour < World.Family.ChildWorkFromHour + World.Family.ChildWorkHours;
}

void AddFamilyOptions(const FSimWorld& World, const FNpcRecord& R, FActivityOptions& Options)
{
	using namespace SimUtility;
	if (!FamilyOn(World)) { return; }
	const FFamilyRules& F = World.Family;
	const int32 Age = R.GetAgeYears(World.Now);
	// Le gardien reste a la maison. Un adulte en age de travailler garde en travaillant moins bien (FamilyWorkPerMille).
	if ((Age < 16 || Age > 60) && FamCarer(World, R.Identity.Id))
	{
		Options.RemoveAll([](const FActivityOption& O)
		{
			return O.Option == EActivityOption::Field || O.Option == EActivityOption::Help || O.Option == EActivityOption::Craft || O.Option == EActivityOption::Relax;
		});
		return;
	}
	const int32 Hour = (int32)(TimeOfDay(World.Now) / SimTime::Hour);   // l'apres-midi, une fois les petites taches finies
	if (Age < F.PlayMinAge || Age > F.PlayMaxAge || Hour < F.PlayFromHour || Hour >= F.PlayFromHour + F.PlayHours) { return; }
	const FSimLocation* Home = FindLocation(World, R.State.Home);
	if (!Home) { return; }
	// Un camarade de son age : douze lectures dans l'index des naissances. Le plus aime, le plus proche, puis l'ordre de Population.
	const int32 Band = (int32)(R.Identity.BirthTime / (5 * SimTime::Year));
	const uint64 Turn = SimSeed::Combine(R.Identity.Id.Value, (uint64)FamToday(World));
	int32 BestScore = MIN_int32;
	FLocationId Where;
	for (int32 k = 0; k < 6; ++k)
	{
		const TArray<int32>* List = World.PeopleByBirth.Find((Band + k / 2 - 1) * 2 + k % 2);
		if (!List || List->Num() == 0) { continue; }
		for (int32 n = 0; n < FMath::Min(2, List->Num()); ++n)
		{
			const FNpcRecord& O = World.Population[(*List)[(int32)((Turn + (uint64)n) % (uint64)List->Num())]];
			const FSimLocation* L = IsSimulatedNpc(O) && O.State.Home != R.State.Home ? FindLocation(World, O.State.Home) : nullptr;
			const int32 Other = O.GetAgeYears(World.Now);
			if (!L || Other < F.PlayMinAge || Other > F.PlayMaxAge || FMath::Abs(Other - Age) > F.PlayAgeGap || FindVisibleIllness(World, O.Identity.Id)) { continue; }
			const FIntVector D = L->PositionMeters - Home->PositionMeters;
			const int32 Meters = FMath::Abs(D.X) + FMath::Abs(D.Y);
			if (Meters > 600 || 10 * 100 - Meters / 2 <= BestScore) { continue; }      // meme adore, il ne passerait pas devant
			const int32 Score = 10 * GetOpinion(World, R.Identity.Id, O.Identity.Id, World.Now) - Meters / 2;
			if (Score > BestScore) { BestScore = Score; Where = O.State.Home; }
		}
	}
	if (!Where.IsValid()) { return; }
	const int32 C[] = { F.PlayScore, InvQuadratic(R.Needs[(int32)ENeed::Fatigue].ValueAt(World.Now)), Daylight(World.Now) };
	FActivityOption& O = Options.AddDefaulted_GetRef();
	O.Option = EActivityOption::Play;
	O.Choice.Type = ENpcActivity::Play;
	O.Choice.Location = Where;
	O.Choice.DurationMinutes = F.PlayMinutes;
	O.Score = Combine(C, UE_ARRAY_COUNT(C));
	O.AddTerm(EScoreTerm::Sociability, C[0]);
	O.AddTerm(EScoreTerm::Fatigue, C[1]);
}

void FamilyPlayEnd(FSimWorld& World, FNpcId Child, FLocationId Where)
{
	const FNpcRecord* R = World.FindNpc(Child);
	if (!R || !FamilyOn(World)) { return; }
	const int32 Age = R->GetAgeYears(World.Now);
	const int32 Band = (int32)(R->Identity.BirthTime / (5 * SimTime::Year));
	FNpcId Friend;
	int32 Best = MIN_int32;
	for (int32 k = 0; k < 6; ++k)
	{
		const TArray<int32>* List = World.PeopleByBirth.Find((Band + k / 2 - 1) * 2 + k % 2);
		for (int32 n = 0; List && n < List->Num(); ++n)
		{
			const FNpcRecord& O = World.Population[(*List)[n]];
			if (Best >= 100) { break; }                             // personne ne peut faire mieux : inutile de lire les autres
			if (O.State.Home != Where || !IsSimulatedNpc(O) || O.Identity.Id == Child || FMath::Abs(O.GetAgeYears(World.Now) - Age) > World.Family.PlayAgeGap) { continue; }
			const int32 Opinion = GetOpinion(World, Child, O.Identity.Id, World.Now);
			if (Opinion > Best) { Best = Opinion; Friend = O.Identity.Id; }
		}
	}
	if (!Friend.IsValid()) { return; }
	++World.FamilyStats.Played;
	// On joue a ce qu'on aime : un peu plus de gout pour son interet le plus fort.
	FNpcRecord& Me = *World.FindNpc(Child);
	int32 Top = 0;
	for (int32 i = 1; i < (int32)EInterest::Count; ++i) { if (Me.State.Interests[i] > Me.State.Interests[Top]) { Top = i; } }
	if ((FamToday(World) + (int32)(Child.Value % 7)) % 30 == 0) { Me.State.Interests[Top] = (uint8)FMath::Min(255, Me.State.Interests[Top] + 1); }
	BondShareTime(World, Child, Friend, World.Family.PlayGain);
	AddFeeling(World, Child, EEmotion::Joy, World.Family.PlayJoy, EFeelingCause::Play, Friend.Value);
}

// =====================================================================
//  Metier
// =====================================================================
int32 TradeTaste(const FSimWorld& World, const FNpcRecord& R, int32 J)
{
	if (!World.Jobs.IsValidIndex(J)) { return 0; }
	const int32 Interest = (int32)R.State.Interests[(int32)FamInterestOf(World.Jobs[J])] * 600 / 255;
	const int32 Zeal = World.Jobs[J].Name == TEXT("Guard") ? PersonalityAt(World, R, EPersonalityAxis::Courage)
		: World.Jobs[J].Name == TEXT("Merchant") || World.Jobs[J].Name == TEXT("Innkeeper") ? PersonalityAt(World, R, EPersonalityAxis::Sociability)
		: PersonalityAt(World, R, EPersonalityAxis::Discipline);
	return FMath::Clamp(Interest + Zeal + FamDraw(R.Identity.Seed, 4, (uint64)J, 0, 400), 0, 1000);
}

int32 PassionJob(const FSimWorld& World, const FNpcRecord& R)
{
	if (NumOpenJobs(World) == 0 || FamDraw(R.Identity.Seed, 5, 0, 0) >= World.Family.PassionPerMille) { return INDEX_NONE; }
	return FamDraw(R.Identity.Seed, 6, 0, 0, NumOpenJobs(World) - 1);
}

const FSimApprentice* FindApprentice(const FSimWorld& World, FNpcId Id)
{
	const int32 At = FamApprenticeAt(World, Id);
	return World.Apprentices.IsValidIndex(At) && World.Apprentices[At].Npc == Id ? &World.Apprentices[At] : nullptr;
}

// =====================================================================
//  Heritage
// =====================================================================
EInheritanceCustom RegionCustom(const FSimWorld& World)
{
	const int32 C = World.Family.Custom >= 0 ? World.Family.Custom : FamDraw(World.WorldSeed, 7, 0, 0, (int32)EInheritanceCustom::Count - 1);
	return (EInheritanceCustom)FMath::Clamp(C, 0, (int32)EInheritanceCustom::Count - 1);
}

void HeirsOf(const FSimWorld& World, FNpcId Dead, TArray<FNpcId>& Heirs, TArray<int32>& Weights)
{
	Heirs.Reset();
	Weights.Reset();
	const FNpcRecord* D = World.FindNpc(Dead);
	if (!D) { return; }
	const bool bYoungest = RegionCustom(World) == EInheritanceCustom::YoungestFirst;
	// Filles et garcons a egalite, par age.
	auto ByAge = [&World, bYoungest](TArray<FNpcId>& List)
	{
		List.StableSort([&World, bYoungest](const FNpcId& A, const FNpcId& B)
		{
			const FSimTime TA = World.FindNpc(A)->Identity.BirthTime, TB = World.FindNpc(B)->Identity.BirthTime;
			return TA != TB ? (bYoungest ? TA > TB : TA < TB) : A.Value < B.Value;
		});
	};
	auto ChildrenOf = [&World, &ByAge](FNpcId Parent, FNpcId Except)
	{
		TArray<FNpcId> Out;
		if (const TArray<uint32>* List = Parent.IsValid() ? World.ChildrenByParent.Find(Parent.Value) : nullptr)
		{
			for (const uint32 V : *List)
			{
				const FNpcRecord* C = World.FindNpc(FNpcId(V));
				if (C && FNpcId(V) != Except && (C->Identity.Father != Parent || FamilyIsRecognised(World, FNpcId(V), Parent))) { Out.AddUnique(FNpcId(V)); }
			}
		}
		ByAge(Out);
		return Out;
	};
	// Une branche : la personne, ou ses enfants a sa place si elle est morte.
	auto AddBranch = [&](FNpcId Id)
	{
		if (FamAlive(World, Id)) { if (!Heirs.Contains(Id)) { Heirs.Add(Id); Weights.Add(1200); } return; }
		TArray<FNpcId> Alive;
		for (const FNpcId& G : ChildrenOf(Id, FNpcId())) { if (FamAlive(World, G) && !Heirs.Contains(G)) { Alive.Add(G); } }
		for (const FNpcId& G : Alive) { Heirs.Add(G); Weights.Add(FMath::Max(1, 1200 / Alive.Num())); }
	};
	for (const FNpcId& C : ChildrenOf(Dead, FNpcId())) { AddBranch(C); }
	if (Heirs.Num() > 0) { return; }
	const FNpcId Parents[2] = { D->Identity.Father, D->Identity.Mother };
	for (const FNpcId& P : Parents) { if (FamAlive(World, P)) { Heirs.Add(P); Weights.Add(1200); } }
	if (Heirs.Num() > 0) { return; }
	for (const FNpcId& P : Parents) { for (const FNpcId& S : ChildrenOf(P, Dead)) { AddBranch(S); } }
}

void ShareOut(int64 Pool, const TArray<int32>& Weights, const TArray<int64>& Advances, TArray<int64>& Out)
{
	const int32 N = Weights.Num();
	Out.Init(0, N);
	if (N == 0 || Pool <= 0) { return; }
	int64 Sum = 0, All = Pool;
	for (int32 i = 0; i < N; ++i) { Sum += FMath::Max(0, Weights[i]); All += Advances.IsValidIndex(i) ? FMath::Max<int64>(0, Advances[i]) : 0; }
	if (Sum <= 0) { Out[0] = Pool; return; }
	// Rapport : la dot deja recue rejoint le tas, puis se retire de la part de celui qui l'a eue. Jamais sous zero.
	int64 Wanted = 0;
	for (int32 i = 0; i < N; ++i)
	{
		const int64 Full = All / Sum * Weights[i] + All % Sum * Weights[i] / Sum;
		Out[i] = FMath::Max<int64>(0, Full - (Advances.IsValidIndex(i) ? Advances[i] : 0));
		Wanted += Out[i];
	}
	int64 Given = 0;
	for (int64& V : Out) { V = Wanted > 0 ? (Wanted <= Pool ? V : V * Pool / Wanted) : 0; Given += V; }
	Out[0] += Pool - Given;                                      // l'arrondi va au premier heritier de la coutume
}

void FamilyOnDeath(FSimWorld& World, FNpcId Dead, uint8 Cause)
{
	if (!FamilyOn(World)) { return; }
	FNpcRecord& D = *World.FindNpc(Dead);
	const int32 Decade = FamDecade(D.GetAgeYears(World.Now));
	const bool bAdded = Cause == (uint8)EChronicleType::Illness || (Cause == (uint8)EChronicleType::Childbirth && Decade > 0);
	if (Cause != (uint8)EChronicleType::Famine) { ++(bAdded ? World.FamilyStats.AddedByDecade : World.FamilyStats.NaturalByDecade)[Decade]; }
	World.BirthDelays.RemoveAll([Dead](const FSimBirthDelay& X) { return X.Mother == Dead; });
	const int32 Trade = FamApprenticeAt(World, Dead);
	if (World.Apprentices.IsValidIndex(Trade) && World.Apprentices[Trade].Npc == Dead) { World.Apprentices.RemoveAt(Trade); }
	const int32 Care = Algo::LowerBoundBy(World.Carers, Dead.Value, [](const FSimCarer& C) { return C.Npc.Value; });
	if (World.Carers.IsValidIndex(Care) && World.Carers[Care].Npc == Dead) { World.Carers.RemoveAt(Care); }
	FSimLocation* House = SimStock::Find(World, D.State.Home);
	TArray<FNpcId> Heirs;
	TArray<int32> Weights;
	if (World.Family.bInheritance && House) { HeirsOf(World, Dead, Heirs, Weights); }
	DebtsOnDeath(World, Dead, Heirs);                          // phase 10B : jamais heritees, parfois rendues par honneur
	if (!World.Family.bInheritance || !House) { return; }
	const FLocationId HouseId = House->Id;

	// 1) Son argent a lui : partage tout de suite. Il passe par la bourse de la maison, donc rien ne se perd.
	const int64 Own = FMath::Max<int64>(0, D.State.Money);
	if (Own > 0)
	{
		D.State.Money = 0;
		House->Money += Own;
		TArray<int64> Parts;
		ShareOut(Own, Weights, {}, Parts);
		for (int32 i = 0; i < Heirs.Num(); ++i) { FamPay(World, *House, Heirs[i], Parts[i]); }
	}

	// 2) La maison : seulement a la mort de celui qui la menait, et si son conjoint n'y vit plus. La bourse et le grain nourrissent ceux qui restent.
	const FNpcRecord* Spouse = D.State.Spouse.IsValid() ? World.FindNpc(D.State.Spouse) : nullptr;
	if (Spouse && IsSimulatedNpc(*Spouse) && Spouse->State.Home == HouseId) { return; }
	int32 Left = 0;
	bool bElder = false;
	TArray<FNpcId> HeirsHere;
	for (const FNpcRecord& R : World.Population)
	{
		if (!IsSimulatedNpc(R) || R.State.Home != HouseId) { continue; }
		++Left;
		bElder |= R.Identity.BirthTime < D.Identity.BirthTime;
	}
	if (bElder || D.GetAgeYears(World.Now) < 18) { return; }
	++World.FamilyStats.Inheritances;
	if (Heirs.Num() == 0) { World.FamilyStats.ToLord += Left == 0 ? 1 : 0; return; }   // maison vide : la halle du seigneur (EmptyDeadHomes)

	// 3) La terre et la maison : un seul. Ceux qui y vivent d'abord ; sinon le premier de la coutume qui n'a pas deja un champ.
	const EInheritanceCustom Custom = RegionCustom(World);
	const FSimParcel* Land = FindParcel(World, HouseId);
	int32 LandHeir = INDEX_NONE;
	for (int32 i = 0; i < Heirs.Num() && LandHeir == INDEX_NONE; ++i)
	{
		const FNpcRecord& H = *World.FindNpc(Heirs[i]);
		if (H.State.Home == HouseId && H.GetAgeYears(World.Now) >= 14) { LandHeir = i; }
	}
	const bool bStays = LandHeir != INDEX_NONE || Left > 0;      // quelqu'un vit encore la : la terre nourrit la maison
	auto CanTake = [&World](FNpcId Id)
	{
		const FNpcRecord& H = *World.FindNpc(Id);
		const FSimLocation* Roof = FindLocation(World, H.State.Home);
		return H.GetAgeYears(World.Now) >= 16 && Roof && Roof->Kind == ELocationKind::House && !FindParcel(World, H.State.Home);   // phase 9C : un banni ne tient pas de terre
	};
	if (!bStays && Land) { for (int32 i = 0; i < Heirs.Num() && LandHeir == INDEX_NONE; ++i) { if (CanTake(Heirs[i])) { LandHeir = i; } } }

	// 4) L'argent et le grain en trop. Jamais les semences, ni de quoi manger jusqu'a la moisson pour ceux qui restent.
	const FHomeFood Food = World.Eco.IsReady() ? CountHomeFood(World, *House) : FHomeFood();
	const int64 Need = Left > 0 ? (int64)Left * World.Economy.FoodGramsPerDay * DaysToNewGrain(World.Farm, World.Now) / 1000 : 0;
	const int64 Grain = FMath::Max<int64>(0, Food.TotalFreeKg - Need);
	const int64 Purse = FMath::Max<int64>(0, House->Money - (int64)Left * World.Economy.StartPursePerMouth);
	TArray<int32> W = Weights;
	TArray<int64> AdvMoney, AdvGrain;
	for (int32 i = 0; i < Heirs.Num(); ++i)
	{
		if (FamDefied(World, Dead, Heirs[i])) { W[i] /= 2; }
		if (i == LandHeir && Heirs.Num() > 1) { W[i] = Custom == EInheritanceCustom::EqualShares ? W[i] / 2 : 0; }   // il a la terre : les autres ont plus d'argent
		const FSimAdvance* A = World.Advances.FindByPredicate([&](const FSimAdvance& X) { return X.Npc == Heirs[i]; });
		AdvMoney.Add(A ? A->Money : 0);
		AdvGrain.Add(A ? A->GrainKg : 0);
	}
	TArray<int64> Money, Kg;
	ShareOut(Purse, W, AdvMoney, Money);
	ShareOut(Grain, W, AdvGrain, Kg);
	for (int32 i = 0; i < Heirs.Num(); ++i)
	{
		const FLocationId To = World.FindNpc(Heirs[i])->State.Home;
		if (To == HouseId) { continue; }                          // sa part reste dans la maison ou il vit
		FamPay(World, *SimStock::Find(World, HouseId), Heirs[i], Money[i]);
		World.FamilyStats.MoneyShared += Money[i];
		FSimLocation* Dest = SimStock::Find(World, To);
		for (int32 c = 1; c < (int32)ECrop::Count && Dest && Food.TotalFreeKg > 0; ++c)
		{
			World.FamilyStats.GrainShared += SimStock::Move(World, *SimStock::Find(World, HouseId), *Dest, World.Eco.Crop[c], (int32)(Kg[i] * Food.FreeKg[c] / Food.TotalFreeKg));
		}
	}

	// 5) Qui se sent lese ? Il compare a une part egale : argent, ambition, moins l'affection et la famille.
	FNpcId Contester;
	const int32 First = LandHeir != INDEX_NONE ? LandHeir : 0;
	for (int32 i = 0; i < Heirs.Num() && Land && Heirs.Num() > 1; ++i)
	{
		const FNpcRecord& H = *World.FindNpc(Heirs[i]);
		const FNpcId Rival = Heirs[First];
		if (i == First || H.GetAgeYears(World.Now) < 16) { continue; }
		const int64 LandWorth = (int64)Land->LastHarvest * 2, Mine = Purse > 0 ? Money[i] : 0;
		const int64 Fair = (Purse + LandWorth) / Heirs.Num();
		const int32 Wronged = (int32)FMath::Clamp<int64>((Fair - Mine) * 1000 / FMath::Max<int64>(1, Fair), 0, 1000);
		const int32 Score = Wronged + 4 * (ValueAt(World, H, ESimValue::Money) - 50) + 2 * PersonalityAt(World, H, EPersonalityAxis::Ambition)
			- 4 * GetOpinion(World, Heirs[i], Rival, World.Now) - 4 * (ValueAt(World, H, ESimValue::Family) - 50);
		if (Score < World.Family.ContestScore) { continue; }
		Contester = Heirs[i];
		++World.FamilyStats.Contested;
		const FSimTime Long = (FSimTime)World.Family.HeirGrudgeYears * SimTime::Year;
		bool bWins = false;
		// La terre part de toute facon : la negociation et l'arbitrage de la phase 3 disent a qui. Si la maison est habitee, elle y reste.
		if (!bStays && LandHeir != INDEX_NONE && CanTake(Heirs[i]))
		{
			bWins = ArbitrateHeirs(World, (int32)(Land - World.Parcels.GetData()), World.FindNpc(Heirs[LandHeir])->State.Home, Heirs[LandHeir], H.State.Home, Heirs[i]);
		}
		// Phase 8C : les deux maisons parleront de cette dispute. Subject : celui qui a la terre ; Object : celui qui conteste.
		const FNpcId Has = bWins ? Heirs[i] : Rival, Wants = bWins ? Rival : Heirs[i];
		WitnessHome(World, World.FindNpc(Has)->State.Home, EFactType::HeirQuarrel, Has, Wants.Value);
		WitnessHome(World, World.FindNpc(Wants)->State.Home, EFactType::HeirQuarrel, Has, Wants.Value);
		if (bWins) { MergeOpinion(World, Rival, Heirs[i], EOpinionReason::Inheritance, World.Family.HeirGrudge, FMath::Abs(World.Family.HeirGrudge), Long); LandHeir = i; break; }
		MergeOpinion(World, Heirs[i], Rival, EOpinionReason::Inheritance, World.Family.HeirGrudge, FMath::Abs(World.Family.HeirGrudge), Long);
		ConflictOnInheritance(World, Heirs[i], Rival);             // phase 9
	}

	// 6) Le champ change de maison, avec ses outils, son grain et ses cultures.
	if (!bStays && LandHeir != INDEX_NONE && Land)
	{
		TransferParcel(World, (int32)(Land - World.Parcels.GetData()), World.FindNpc(Heirs[LandHeir])->State.Home, Heirs[LandHeir]);
		++World.FamilyStats.LandMoved;
	}
	FSimInheritance I;
	I.Dead = Dead;
	I.LandHeir = LandHeir != INDEX_NONE ? Heirs[LandHeir] : FNpcId();
	I.Contester = Contester;
	I.Day = FamToday(World);
	I.Money = (int32)FMath::Min<int64>(MAX_int32, Purse);
	I.GrainKg = (int32)Grain;
	I.Heirs = (uint8)FMath::Min(255, Heirs.Num());
	I.Custom = (uint8)Custom;
	World.Inheritances.Add(I);
	World.Advances.RemoveAll([&World](const FSimAdvance& A) { const FNpcRecord* R = World.FindNpc(A.Npc); return !R || !R->State.bAlive; });
}

// =====================================================================
//  Verification, debug, sauvegarde
// =====================================================================
bool ValidateFamily(const FSimWorld& World, FString& OutError)
{
	for (int32 i = 1; i < World.Apprentices.Num(); ++i)
	{
		if (World.Apprentices[i - 1].Npc.Value >= World.Apprentices[i].Npc.Value) { OutError = TEXT("Apprentis mal tries"); return false; }
	}
	for (int32 i = 1; i < World.Carers.Num(); ++i)
	{
		if (World.Carers[i - 1].Npc.Value >= World.Carers[i].Npc.Value) { OutError = TEXT("Gardiens mal tries"); return false; }
	}
	for (const FSimApprentice& A : World.Apprentices)
	{
		if (!World.FindNpc(A.Npc) || !World.Jobs.IsValidIndex((int32)A.Job - 1)) { OutError = FString::Printf(TEXT("Apprenti %u : inconnu ou sans metier"), A.Npc.Value); return false; }
	}
	return true;
}

FString DescribeFamily(const FSimWorld& World)
{
	static const TCHAR* const Customs[] = { TEXT("parts egales"), TEXT("aine d'abord"), TEXT("dernier-ne d'abord") };
	const FFamilyStats& S = World.FamilyStats;
	FString Text = FString::Printf(TEXT("Famille : naissances repoussees %d, annulees %d ; meres mortes en couches %d, nouveau-nes %d ; morts naturelles evitees %d\n"),
		S.Delayed, S.Cancelled, S.MothersDead, S.NewbornDead, S.Spared);
	Text += TEXT("  Morts naturelles / nouvelles par decennie d'age :");
	for (int32 d = 0; d < 11; ++d) { Text += FString::Printf(TEXT(" %d/%d"), S.NaturalByDecade[d], S.AddedByDecade[d]); }
	Text += FString::Printf(TEXT("\n  Garde (jours) : vieux %lld, aines %lld, voisins amis %lld, parents %lld ; parties de jeu %d\n"),
		(long long)S.CareByElder, (long long)S.CareBySibling, (long long)S.CareByFriend, (long long)S.CareByParent, S.Played);
	Text += FString::Printf(TEXT("  Metier a 14 ans : %d choix, %d changements (%d pour cent), %d passionnes, %d refus de maitre\n"),
		S.Decided, S.Changed, S.Decided > 0 ? S.Changed * 100 / S.Decided : 0, S.Passionate, S.Refused);
	Text += FString::Printf(TEXT("  Orphelins %d, accueillis %d ; heritages %d (%s), dont %d au seigneur, %d contestes, %d champs transmis ; %lld deniers et %lld kg partages"),
		S.Orphans, S.Adopted, S.Inheritances, Customs[(int32)RegionCustom(World)], S.ToLord, S.Contested, S.LandMoved, (long long)S.MoneyShared, (long long)S.GrainShared);
	return Text;
}

FString FormatFamilySheet(const FSimWorld& World, FNpcId Id)
{
	const FNpcRecord* R = World.FindNpc(Id);
	if (!R) { return FString(); }
	FString Text = TEXT("  Famille :");
	if (const FSimCarer* C = FamCarer(World, Id)) { Text += FString::Printf(TEXT(" garde les petits de la maison %u ;"), C->Home.Value); }
	if (const FSimApprentice* A = FindApprentice(World, Id))
	{
		const FSimJobDef* Job = World.Jobs.IsValidIndex((int32)A->Job - 1) ? &World.Jobs[(int32)A->Job - 1] : nullptr;
		Text += FString::Printf(TEXT(" apprend %s aupres de %u depuis le jour %d%s%s ;"), Job ? *Job->Name : TEXT("?"), A->Master.Value, A->SinceDay,
			(A->Flags & ApprenticeFlag::Changed) ? TEXT(", il a change de voie") : TEXT(""), (A->Flags & ApprenticeFlag::Passion) ? TEXT(", c'est un passionne") : TEXT(""));
	}
	if (const FSimFiliation* F = FamFiliation(World, Id)) { Text += F->LegalFather.IsValid() ? TEXT(" ne hors mariage, reconnu ;") : TEXT(" non reconnu par son pere ;"); }
	Text += FString::Printf(TEXT(" rendement %d pour mille"), FamilyWorkPerMille(World, *R));
	for (const FSimInheritance& I : World.Inheritances)
	{
		if (I.LandHeir != Id && I.Dead != Id && I.Contester != Id) { continue; }
		Text += FString::Printf(TEXT("\n    Heritage de %u, jour %d : %d heritiers, %d deniers, %d kg%s%s"), I.Dead.Value, I.Day, (int32)I.Heirs, I.Money, I.GrainKg,
			I.LandHeir.IsValid() ? *FString::Printf(TEXT(", la terre a %u"), I.LandHeir.Value) : TEXT(""), I.Contester.IsValid() ? *FString::Printf(TEXT(", conteste par %u"), I.Contester.Value) : TEXT(""));
	}
	return Text;
}

FArchive& operator<<(FArchive& Ar, FSimBirthDelay& D) { Ar << D.Mother; Ar << D.Count; return Ar; }
FArchive& operator<<(FArchive& Ar, FSimFiliation& F) { Ar << F.Child; Ar << F.LegalFather; Ar << F.Flags; return Ar; }
FArchive& operator<<(FArchive& Ar, FSimCarer& C) { Ar << C.Npc; Ar << C.Home; return Ar; }
FArchive& operator<<(FArchive& Ar, FSimApprentice& A) { Ar << A.Npc; Ar << A.Master; Ar << A.SinceDay; Ar << A.Job; Ar << A.Flags; return Ar; }
FArchive& operator<<(FArchive& Ar, FSimInheritance& I)
{
	Ar << I.Dead; Ar << I.LandHeir; Ar << I.Contester; Ar << I.Day; Ar << I.Money; Ar << I.GrainKg; Ar << I.Heirs; Ar << I.Custom;
	return Ar;
}
