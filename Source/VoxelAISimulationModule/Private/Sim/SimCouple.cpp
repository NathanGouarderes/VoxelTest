#include "Sim/SimCouple.h"
#include "Sim/SimWorld.h"
#include "Sim/SimBond.h"
#include "Sim/SimEmotion.h"
#include "Sim/SimArchive.h"
#include "Sim/SimCalendar.h"
#include "Random/SimSeed.h"
#include "Algo/BinarySearch.h"

// =====================================================================
//  Phase 8A : le couple. Que des adultes de 18 ans et plus.
//  Noms prefixes "Couple" ou "Cpl" : uniques dans le build unity.
// =====================================================================
namespace
{
	int32 CplToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }

	FSimRandom CplRng(const FSimWorld& World, uint64 Use, uint64 A, uint64 B)
	{
		uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Couple), Use);
		return FSimRandom(SimSeed::Combine(SimSeed::Combine(Key, A), B));
	}

	int32 CplPerMille(uint64 Seed) { FSimRandom Rng(Seed); return (int32)Rng.RangeInt(0, 999); }

	bool CplHasLivingSpouse(const FSimWorld& World, const FNpcRecord& R)
	{
		const FNpcRecord* S = R.State.Spouse.IsValid() ? World.FindNpc(R.State.Spouse) : nullptr;
		return S && IsBelievedAlive(World, *S);
	}

	int32 CplCourtshipIndex(const FSimWorld& World, FNpcId Id)
	{
		// Quelques dizaines de lignes au plus : une recherche simple suffit.
		return World.Courtships.IndexOfByPredicate([Id](const FSimCourtship& C) { return C.A == Id || C.B == Id; });
	}

	int32 CplStrainIndex(const FSimWorld& World, FNpcId Id)
	{
		const int32 At = Algo::LowerBoundBy(World.Strains, Id.Value, [](const FSimCoupleStrain& S) { return S.Npc.Value; });
		return World.Strains.IsValidIndex(At) && World.Strains[At].Npc == Id ? At : INDEX_NONE;
	}

	void CplRemoveStrain(FSimWorld& World, FNpcId Id)
	{
		const int32 At = CplStrainIndex(World, Id);
		if (At != INDEX_NONE) { World.Strains.RemoveAt(At); }
	}

	void CplAddStrain(FSimWorld& World, FNpcId Id, FNpcId Other, EStrainStage Stage)
	{
		CplRemoveStrain(World, Id);
		FSimCoupleStrain S;
		S.Npc = Id;
		S.Other = Other;
		S.SinceDay = CplToday(World);
		S.Stage = (uint8)Stage;
		World.Strains.Insert(S, Algo::LowerBoundBy(World.Strains, Id.Value, [](const FSimCoupleStrain& X) { return X.Npc.Value; }));
	}

	// Une recherche deja dans la file ? Le parcours ne rend qu'un oui ou un non : l'ordre du tas ne compte pas.
	bool CplHasAttempt(const FSimWorld& World, FNpcId Id)
	{
		return World.EventHeap.ContainsByPredicate([Id](const FSimEvent& E) { return E.Type == ESimEventType::MarriageAttempt && E.Primary == Id; });
	}

	bool CplAgeOk(const FSimWorld& World, const FNpcRecord& R)
	{
		const int32 Age = R.GetAgeYears(World.Now);
		return Age >= FMath::Max(18, World.Rules.MinMarriageAgeYears) && Age <= World.Rules.MaxMarriageAgeYears;
	}

	void CplScheduleSeek(FSimWorld& World, FNpcId Id, int32 MinDays, int32 MaxDays)
	{
		const FNpcRecord* R = World.FindNpc(Id);
		if (!R || !IsSimulatedNpc(*R) || R->GetAgeYears(World.Now) > World.Rules.MaxMarriageAgeYears || CplHasLivingSpouse(World, *R) || CplHasAttempt(World, Id)) { return; }
		FSimRandom Rng = CplRng(World, 1, Id.Value, (uint64)World.Now);
		ScheduleEvent(World, World.Now + (FSimTime)Rng.RangeInt(MinDays, FMath::Max(MinDays, MaxDays)) * SimTime::Day, ESimEventType::MarriageAttempt, Id);
	}

	// Fin d'une frequentation. Grief : le chagrin de chacun (0 = c'est lui qui a choisi).
	void CplEnd(FSimWorld& World, int32 Index, int32 GriefA, int32 GriefB)
	{
		const FSimCourtship C = World.Courtships[Index];
		World.Courtships.RemoveAt(Index);
		++World.CoupleStats.Ended;
		CplScheduleSeek(World, C.A, World.Rules.RetryMinDays, World.Rules.RetryMaxDays);
		CplScheduleSeek(World, C.B, World.Rules.RetryMinDays, World.Rules.RetryMaxDays);
		AddFeeling(World, C.A, EEmotion::Grief, GriefA, EFeelingCause::LoveLost, C.B.Value);   // en dernier : peut declencher une rupture
		AddFeeling(World, C.B, EEmotion::Grief, GriefB, EFeelingCause::LoveLost, C.A.Value);
	}

	// Ce que possede un foyer, en deniers : sa bourse et son grain. Mesure simple : la terre n'est pas a lui, il la tient.
	int64 CplWealth(const FSimWorld& World, FLocationId Home)
	{
		const FSimLocation* L = FindLocation(World, Home);
		if (!L) { return 0; }
		int64 Wealth = FMath::Max<int64>(0, L->Money);
		if (World.Eco.IsReady())
		{
			const int64 Price = HallPrice(World, World.Eco.Crop[(int32)ECrop::Wheat]);
			for (int32 c = 1; c < (int32)ECrop::Count; ++c) { Wealth += SimStock::Count(*L, World.Eco.Crop[c]) * Price; }
		}
		return Wealth;
	}

	int64 CplMedianWealth(const FSimWorld& World)
	{
		TArray<int64> All;
		for (const FSimLocation& L : World.Locations) { if (L.Kind == ELocationKind::House && L.Mouths > 0) { All.Add(CplWealth(World, L.Id)); } }
		if (All.Num() == 0) { return 0; }
		All.Sort();
		return All[All.Num() / 2];
	}

	int32 CplBandKey(const FNpcRecord& R, int32 BandOffset, ENpcSex Sex)
	{
		return ((int32)(R.Identity.BirthTime / (5 * SimTime::Year)) + BandOffset) * 2 + (Sex == ENpcSex::Male ? 0 : 1);
	}

	void CplAncestors(const FSimWorld& World, const FNpcRecord& R, TArray<FNpcId, TInlineAllocator<7>>& Out)
	{
		Out.Add(R.Identity.Id);
		const FNpcId Parents[2] = { R.Identity.Father, R.Identity.Mother };
		for (const FNpcId& P : Parents)
		{
			if (!P.IsValid()) { continue; }
			Out.Add(P);
			const FNpcRecord* PR = World.FindNpc(P);
			if (!PR) { continue; }
			if (PR->Identity.Father.IsValid()) { Out.Add(PR->Identity.Father); }
			if (PR->Identity.Mother.IsValid()) { Out.Add(PR->Identity.Mother); }
		}
	}

	// L'accord d'un cote : celui qui decide pour X, sur le pretendant S.
	int32 CplAccordFor(const FSimWorld& World, const FNpcRecord& X, const FNpcRecord& S, int64 Median, FNpcId& OutDecider)
	{
		OutDecider = FamilyDecider(World, X.Identity.Id);
		if (!OutDecider.IsValid() || OutDecider == S.Identity.Id) { OutDecider = FNpcId(); return 1000; }   // il decide pour lui-meme
		const int32 OnSuitor = GetOpinion(World, OutDecider, S.Identity.Id, World.Now);
		const FNpcId Head = HouseholdHead(World, S.State.Home);
		const int32 OnHead = Head == OutDecider ? 100 : (!Head.IsValid() || Head == S.Identity.Id) ? OnSuitor : GetOpinion(World, OutDecider, Head, World.Now);
		const FNpcRecord* D = World.FindNpc(OutDecider);
		return FamilyAccord(OnSuitor, OnHead, CplWealth(World, X.State.Home), CplWealth(World, S.State.Home), Median) + (D ? FaithAccord(World, *D, X, S) : 0);   // phase 11A
	}

	// La dot : 10 % de la bourse et du grain au-dela de la prochaine moisson, jamais les semences. Une avance sur l'heritage.
	void CplDowry(FSimWorld& World, FNpcId Id, FLocationId OldHome)
	{
		const FNpcRecord* R = World.FindNpc(Id);
		FSimLocation* From = SimStock::Find(World, OldHome);
		FSimLocation* To = R ? SimStock::Find(World, R->State.Home) : nullptr;
		if (!From || !To || From == To || From->Mouths == 0) { return; }
		const int32 Share = World.Couple.DowryPerMille;
		const int64 Money = FMath::Max<int64>(0, From->Money) * Share / 1000;
		PayMoney(*From, *To, Money);
		int32 Kg = 0;
		if (World.Eco.IsReady())
		{
			const FHomeFood Food = CountHomeFood(World, *From);
			const int64 Need = (int64)Food.Mouths * World.Economy.FoodGramsPerDay * DaysToNewGrain(World.Farm, World.Now) / 1000;
			const int64 Gift = FMath::Max<int64>(0, Food.TotalFreeKg - Need) * Share / 1000;
			for (int32 c = 1; c < (int32)ECrop::Count && Food.TotalFreeKg > 0; ++c)
			{
				Kg += SimStock::Move(World, *From, *To, World.Eco.Crop[c], (int32)(Gift * Food.FreeKg[c] / Food.TotalFreeKg));
			}
		}
		if (Money == 0 && Kg == 0) { return; }
		World.CoupleStats.DowryMoney += Money;
		World.CoupleStats.DowryKg += Kg;
		const int32 At = Algo::LowerBoundBy(World.Advances, Id.Value, [](const FSimAdvance& A) { return A.Npc.Value; });
		if (!(World.Advances.IsValidIndex(At) && World.Advances[At].Npc == Id))
		{
			FSimAdvance A;
			A.Npc = Id;
			World.Advances.Insert(A, At);
		}
		World.Advances[At].Money = (int32)FMath::Min<int64>(MAX_int32, World.Advances[At].Money + Money);
		World.Advances[At].GrainKg += Kg;
	}

	// Les noces. bRefused : la famille de A, de B, a dit non (ils passent outre).
	void CplMarry(FSimWorld& World, const FSimCourtship C, const bool (&bRefused)[2], const FNpcId (&Deciders)[2])
	{
		const FNpcId Pair[2] = { C.A, C.B };
		const FCoupleRules& Rules = World.Couple;
		const int32 Row = CplCourtshipIndex(World, C.A);
		if (Row != INDEX_NONE) { World.Courtships.RemoveAt(Row); }
		const FLocationId Old[2] = { World.FindNpc(C.A)->State.Home, World.FindNpc(C.B)->State.Home };
		const FNpcId Heads[2] = { HouseholdHead(World, Old[0]), HouseholdHead(World, Old[1]) };

		FSimRandom Rng = CplRng(World, 2, SimSeed::Combine(C.A.Value, C.B.Value), (uint64)World.Now);
		for (const FNpcId P : Pair) { BondOnMarriage(World, P); }      // phase 11C : l'accord d'un serf se paie
		MarryCouple(World, C.A, C.B, Rng);
		for (int32 i = 0; i < 2; ++i)
		{
			if (!bRefused[i]) { CplDowry(World, Pair[i], Old[i]); continue; }
			if (Deciders[i].IsValid())
			{
				MergeOpinion(World, Deciders[i], Pair[i], EOpinionReason::Defiance, Rules.DefianceValue, FMath::Abs(Rules.DefianceValue), (FSimTime)Rules.DefianceYears * SimTime::Year);
				const FLocationId Homes[2] = { Old[i], World.FindNpc(Pair[i])->State.Home };
				for (const FLocationId& H : Homes) { WitnessHome(World, H, EFactType::DefiedFamily, Pair[i], Deciders[i].Value); }
			}
		}
		if (!bRefused[0] && !bRefused[1] && Heads[0].IsValid() && Heads[1].IsValid() && Heads[0] != Heads[1])
		{
			const FSimTime Long = (FSimTime)Rules.AllianceYears * SimTime::Year;
			MergeOpinion(World, Heads[0], Heads[1], EOpinionReason::FamilyAlliance, Rules.AllianceValue, Rules.AllianceValue, Long);
			MergeOpinion(World, Heads[1], Heads[0], EOpinionReason::FamilyAlliance, Rules.AllianceValue, Rules.AllianceValue, Long);
			Forgive(World, Heads[0], Heads[1], World.Talk.ForgiveAlliance);   // phase 8C : les noces effacent une part des vieilles rancunes
			Forgive(World, Heads[1], Heads[0], World.Talk.ForgiveAlliance);
		}
		++World.CoupleStats.Married;
		World.CoupleStats.Defied += bRefused[0] || bRefused[1] ? 1 : 0;
		World.CoupleStats.CourtDays.Add(CplToday(World) - C.StartDay);
	}

	// La demande est refusee : les amoureux comparent quatre options. Me est celui dont la famille a dit non.
	void CplAfterRefusal(FSimWorld& World, int32 Index, const bool (&bRefused)[2], const FNpcId (&Deciders)[2], const int32 (&Accord)[2])
	{
		const FCoupleRules& Rules = World.Couple;
		const FSimCourtship C = World.Courtships[Index];
		const int32 Side = bRefused[0] ? 0 : 1;
		const FNpcId Me = Side == 0 ? C.A : C.B, Other = Side == 0 ? C.B : C.A, Decider = Deciders[Side];
		const FNpcRecord& R = *World.FindNpc(Me);
		const int32 Loyalty = PersonalityAt(World, R, EPersonalityAxis::Loyalty), Family = ValueAt(World, R, ESimValue::Family) - 50;
		const int32 Love = GetOpinion(World, Me, Other, World.Now);

		// L'ami qui parlera : un ami de l'un des deux, celui que le parent estime le plus.
		FNpcId Friend;
		int32 FriendOpinion = MIN_int32;
		TArray<FNpcId> Friends, More;
		FriendsOf(World, C.A, Friends);
		FriendsOf(World, C.B, More);
		Friends.Append(More);
		for (const FNpcId& F : Friends)
		{
			if (F == Decider || F == C.A || F == C.B) { continue; }
			const int32 O = GetOpinion(World, Decider, F, World.Now);
			if (O > FriendOpinion || (O == FriendOpinion && F.Value < Friend.Value)) { Friend = F; FriendOpinion = O; }
		}

		FSimCoupleChoice Why;
		Why.Npc = Me;
		Why.Other = Other;
		Why.Day = CplToday(World);
		Why.Accord = (int16)FMath::Clamp(Accord[Side], -32000, 32000);
		const bool bCanInsist = Friend.IsValid() && C.Stage != (uint8)ECourtshipStage::Insisted && !(bRefused[0] && bRefused[1]);
		Why.Scores[(int32)ECoupleOption::GiveUp] = (int16)FMath::Max(0, 300 + 2 * Loyalty + 2 * Family + 100 * C.Refusals);
		Why.Scores[(int32)ECoupleOption::Wait] = (int16)FMath::Max(0, 600 + 2 * PersonalityAt(World, R, EPersonalityAxis::Discipline) - 200 * C.Refusals);
		Why.Scores[(int32)ECoupleOption::Insist] = (int16)(bCanInsist ? FMath::Max(0, 650 + 2 * PersonalityAt(World, R, EPersonalityAxis::Sociability)) : -1);
		Why.Scores[(int32)ECoupleOption::Defy] = (int16)FMath::Max(0, 200 + 6 * Love + 3 * PersonalityAt(World, R, EPersonalityAxis::Courage)
			- 3 * Family - 2 * Loyalty - 2 * GetOpinion(World, Me, Decider, World.Now) + 100 * C.Refusals);
		int32 Best = 0;
		for (int32 o = 1; o < (int32)ECoupleOption::Count; ++o) { if (Why.Scores[o] > Why.Scores[Best]) { Best = o; } }   // a egalite, l'ordre de l'enum
		Why.Option = (uint8)Best;
		World.CoupleChoices.Add(Why);
		++World.CoupleStats.Options[Best];

		FSimCourtship& Row = World.Courtships[Index];
		Row.Refusals = (uint8)FMath::Min(255, Row.Refusals + 1);
		switch ((ECoupleOption)Best)
		{
		case ECoupleOption::GiveUp:
			CplEnd(World, Index, Rules.GiveUpGrief, Rules.GiveUpGrief);
			break;
		case ECoupleOption::Wait:
			if (Row.Stage == (uint8)ECourtshipStage::Courting) { Row.Stage = (uint8)ECourtshipStage::Waiting; }
			Row.Wait = (uint8)Rules.WaitMonths;
			break;
		case ECoupleOption::Insist:
			Row.Stage = (uint8)ECourtshipStage::Insisted;
			AddService(World, Me, Friend, EServiceKind::Mediation, 30);
			if (Accord[Side] + FMath::Clamp(100 + FriendOpinion / 2, 50, 150) >= 0)
			{
				const bool bNone[2] = { false, false };
				CplMarry(World, C, bNone, Deciders);
			}
			else { World.Courtships[Index].Wait = (uint8)Rules.WaitMonths; }
			break;
		default:
			CplMarry(World, C, bRefused, Deciders);
			break;
		}
	}

	// ---------- Liaisons (phase 8C) : rares, par choix, et secretes ----------
	void CplReviewAffair(FSimWorld& World, int32 Index)
	{
		const FSimCourtship C = World.Courtships[Index];
		const FNpcRecord* A = World.FindNpc(C.A);
		const FNpcRecord* B = World.FindNpc(C.B);
		const bool bGone = !A || !B || !IsSimulatedNpc(*A) || !IsSimulatedNpc(*B);
		if (!bGone && !CplHasLivingSpouse(World, *A) && !CplHasLivingSpouse(World, *B))
		{
			World.Courtships[Index].Kind = (uint8)ECourtshipKind::Courting;   // libres tous les deux : ils se frequentent au grand jour
			World.Courtships[Index].StartDay = CplToday(World);
			return;
		}
		const int32 End = World.Talk.AffairEndOpinion;
		if (bGone || GetOpinion(World, C.A, C.B, World.Now) < End || GetOpinion(World, C.B, C.A, World.Now) < End)
		{
			++World.TalkStats.AffairsEnded;
			CplEnd(World, Index, bGone ? 0 : World.Couple.LoveLostGrief, bGone ? 0 : World.Couple.LoveLostGrief);
		}
	}

	// Ce qu'il pense de son conjoint SANS la ligne « c'est mon conjoint » : le lien du mariage n'est pas de l'affection.
	// Avec cette ligne, l'opinion la plus basse entre epoux est de 25 en vingt ans : le seuil de 10 n'arriverait jamais.
	int32 CplAffection(const FSimWorld& World, const FNpcRecord& R)
	{
		return GetOpinionExcept(World, R.Identity.Id, R.State.Spouse, World.Now, EOpinionReason::Spouse);
	}

	// Ce qui retient : loyaute, honneur, famille, foi, affection pour le conjoint, risque d'etre vu.
	int32 CplAffairScore(const FSimWorld& World, const FNpcRecord& R, FNpcId Lover)
	{
		const int32 Spouse = R.State.Spouse.IsValid() && CplHasLivingSpouse(World, R) ? CplAffection(World, R) : 0;
		const FSimLocation* Home = FindLocation(World, R.State.Home);
		return 10 * (GetOpinion(World, R.Identity.Id, Lover, World.Now) - Spouse) - 3 * PersonalityAt(World, R, EPersonalityAxis::Loyalty)
			- 3 * (ValueAt(World, R, ESimValue::Honour) - 50) - 3 * (ValueAt(World, R, ESimValue::Family) - 50) - 3 * (ValueAt(World, R, ESimValue::Faith) - 50)
			- 20 * (Home ? Home->Mouths : 0);
	}

	void CplSeekAffairs(FSimWorld& World)
	{
		const FTalkRules& T = World.Talk;
		if (!TalkOn(World) || !T.bAffairs) { return; }
		for (int32 i = 0; i < World.Population.Num(); ++i)
		{
			const FNpcRecord& R = World.Population[i];
			if (!IsSimulatedNpc(R) || !CplHasLivingSpouse(World, R)) { continue; }
			World.TalkStats.CoupleMonths += R.Identity.Id.Value < R.State.Spouse.Value ? 1 : 0;
			const FNpcId Me = R.Identity.Id;
			if (R.GetAgeYears(World.Now) < 18 || !World.LinksOfIndex.IsValidIndex(i) || CplAffection(World, R) >= T.AffairSpouseOpinion || FindCourtship(World, Me)) { continue; }
			++World.TalkStats.Temptation[0];
			bool bDrawn = false, bEsteem = false;
			FNpcId Best;
			int32 BestScore = T.AffairScore - 1;
			for (const FSimLinkRef& L : World.LinksOfIndex[i])       // seulement ceux qu'il frequente
			{
				if (!World.Population.IsValidIndex(L.Target)) { continue; }
				const FNpcRecord& O = World.Population[L.Target];
				const FNpcId Id = O.Identity.Id;
				if (!IsSimulatedNpc(O) || Id == R.State.Spouse || O.GetAgeYears(World.Now) < 18 || O.State.Home == R.State.Home || !AreAttracted(World, R, O) || AreNearKin(World, R, O) || FindCourtship(World, Id)) { continue; }
				bDrawn = true;
				const int32 Mutual = FMath::Min(GetOpinion(World, Me, Id, World.Now), GetOpinion(World, Id, Me, World.Now));
				World.TalkStats.TemptationBest = FMath::Max(World.TalkStats.TemptationBest, Mutual);
				if (Mutual < T.AffairOpinion) { continue; }
				bEsteem = true;
				const int32 Mine = CplAffairScore(World, R, Id), Theirs = CplAffairScore(World, O, Me);
				if (Theirs >= T.AffairScore && (Mine > BestScore || (Mine == BestScore && Best.IsValid() && Id.Value < Best.Value))) { Best = Id; BestScore = Mine; }
			}
			World.TalkStats.Temptation[1] += bDrawn ? 1 : 0;
			World.TalkStats.Temptation[2] += bEsteem ? 1 : 0;
			World.TalkStats.Temptation[3] += Best.IsValid() ? 1 : 0;
			if (!Best.IsValid()) { continue; }
			check(World.FindNpc(Best)->GetAgeYears(World.Now) >= 18);   // regle absolue
			FSimCourtship C;
			C.A = Me;
			C.B = Best;
			C.StartDay = CplToday(World);
			C.Kind = (uint8)ECourtshipKind::Affair;
			World.Courtships.Insert(C, Algo::LowerBoundBy(World.Courtships, Me.Value, [](const FSimCourtship& X) { return X.A.Value; }));
			++World.TalkStats.Affairs;
			WitnessFact(World, Me, EFactType::Affair, Me, Best.Value);   // eux deux le savent, et personne d'autre
			WitnessFact(World, Best, EFactType::Affair, Me, Best.Value);
		}
	}

	void CplReviewCourtship(FSimWorld& World, int32 Index, int64 Median)
	{
		if (World.Courtships[Index].Kind == (uint8)ECourtshipKind::Affair) { CplReviewAffair(World, Index); return; }
		const FCoupleRules& Rules = World.Couple;
		const FSimCourtship C = World.Courtships[Index];
		const FNpcRecord* A = World.FindNpc(C.A);
		const FNpcRecord* B = World.FindNpc(C.B);
		if (A && B && World.HiddenDeaths.Num() > 0 && (IsDeathHidden(World, C.A) || IsDeathHidden(World, C.B))) { return; }   // phase 9 : l'autre attend encore
		if (!A || !B || !IsSimulatedNpc(*A) || !IsSimulatedNpc(*B) || CplHasLivingSpouse(World, *A) || CplHasLivingSpouse(World, *B))
		{
			CplEnd(World, Index, 0, 0);
			return;
		}
		const int32 OpA = GetOpinion(World, C.A, C.B, World.Now), OpB = GetOpinion(World, C.B, C.A, World.Now);
		if (OpA < 0 || OpB < 0)                                 // l'un des deux n'en veut plus
		{
			CplEnd(World, Index, OpA < 0 ? 0 : Rules.LoveLostGrief, OpB < 0 ? 0 : Rules.LoveLostGrief);
			return;
		}
		if (C.Kind == (uint8)ECourtshipKind::Unrecognised) { return; }
		if (C.Wait > 0) { --World.Courtships[Index].Wait; return; }
		const int32 Days = CplToday(World) - C.StartDay;
		if (Days < Rules.MinCourtDays) { return; }
		if (OpA < Rules.AskOpinion || OpB < Rules.AskOpinion)
		{
			// Trop longtemps sans se decider : le moins epris s'en va.
			if (Days > Rules.MaxCourtDays) { const bool bA = OpA <= OpB; CplEnd(World, Index, bA ? 0 : Rules.LoveLostGrief, bA ? Rules.LoveLostGrief : 0); }
			return;
		}
		if (A->Identity.Sex == B->Identity.Sex && !SameSexMarriageAllowed(Rules, World.WorldSeed))
		{
			World.Courtships[Index].Kind = (uint8)ECourtshipKind::Unrecognised;   // un couple, sans mariage
			++World.CoupleStats.Unrecognised;
			WitnessFact(World, C.A, EFactType::UnrecognisedCouple, C.A, C.B.Value);
			WitnessFact(World, C.B, EFactType::UnrecognisedCouple, C.A, C.B.Value);
			return;
		}
		++World.CoupleStats.Asked;
		FNpcId Deciders[2];
		const int32 Accord[2] = { CplAccordFor(World, *A, *B, Median, Deciders[0]), CplAccordFor(World, *B, *A, Median, Deciders[1]) };
		const bool bRefused[2] = { Accord[0] < 0, Accord[1] < 0 };
		if (!bRefused[0] && !bRefused[1]) { CplMarry(World, C, bRefused, Deciders); return; }
		++World.CoupleStats.Refused;
		CplAfterRefusal(World, Index, bRefused, Deciders, Accord);
	}

	// Ou aller si l'on part : chez un parent, sinon chez un ami ; le plus aime, puis le plus petit Id.
	FLocationId CplHostFor(const FSimWorld& World, const FNpcRecord& R)
	{
		TArray<FNpcId> People;
		FriendsOf(World, R.Identity.Id, People);
		if (R.Identity.Father.IsValid()) { People.Add(R.Identity.Father); }
		if (R.Identity.Mother.IsValid()) { People.Add(R.Identity.Mother); }
		FLocationId Best;
		int32 BestOpinion = MIN_int32;
		uint32 BestId = 0;
		for (const FNpcId& Id : People)
		{
			const FNpcRecord* O = World.FindNpc(Id);
			if (!O || !IsSimulatedNpc(*O) || !O->State.Home.IsValid() || O->State.Home == R.State.Home) { continue; }
			const int32 Op = GetOpinion(World, R.Identity.Id, Id, World.Now);
			if (Op > BestOpinion || (Op == BestOpinion && Id.Value < BestId)) { Best = O->State.Home; BestOpinion = Op; BestId = Id.Value; }
		}
		return Best;
	}

	void CplTryLeave(FSimWorld& World, FNpcId Id, FNpcId Other)
	{
		const FCoupleRules& Rules = World.Couple;
		const FNpcRecord& R = *World.FindNpc(Id);
		const FLocationId Home = R.State.Home, Host = CplHostFor(World, R);
		if (!Host.IsValid()) { return; }                         // personne pour l'accueillir : il reste
		TArray<FNpcId> Young;
		if (const TArray<uint32>* Children = World.ChildrenByParent.Find(Id.Value))
		{
			for (const uint32 V : *Children)
			{
				const FNpcRecord* K = World.FindNpc(FNpcId(V));
				if (K && IsSimulatedNpc(*K) && K->State.Home == Home && K->GetAgeYears(World.Now) < 14) { Young.Add(FNpcId(V)); }
			}
		}
		const int32 Opinion = GetOpinion(World, Id, Other, World.Now);
		const int32 Leave = 300 + 4 * (Rules.StrainOpinion - Opinion) + 2 * PersonalityAt(World, R, EPersonalityAxis::Courage);
		const int32 Stay = 300 + 100 * FMath::Min(3, Young.Num()) + 2 * PersonalityAt(World, R, EPersonalityAxis::Loyalty) + 3 * (ValueAt(World, R, ESimValue::Family) - 50);
		if (Leave <= Stay || !LeaveVillage(World, Id, Host)) { return; }
		// Les enfants restent, sauf si celui qui part les nourrira mieux ET qu'ils le preferent.
		const FSimLocation* From = FindLocation(World, Home);
		const FSimLocation* To = FindLocation(World, Host);
		if (World.Eco.IsReady() && From && To && CountHomeFood(World, *To).DaysLeft > CountHomeFood(World, *From).DaysLeft)
		{
			for (const FNpcId& K : Young)
			{
				if (GetOpinion(World, K, Id, World.Now) > GetOpinion(World, K, Other, World.Now)) { SetHome(World, *World.FindNpc(K), Host); }
			}
		}
		CplRemoveStrain(World, Other);
		CplAddStrain(World, Id, Other, EStrainStage::Left);
		++World.CoupleStats.Left;
		MergeOpinion(World, Other, Id, EOpinionReason::Separation, Rules.SeparationValue, FMath::Abs(Rules.SeparationValue), (FSimTime)Rules.SeparationYears * SimTime::Year);
		AddFeeling(World, Other, EEmotion::Loneliness, Rules.SeparationGrief, EFeelingCause::Separated, Id.Value);
		AddFeeling(World, Other, EEmotion::Grief, Rules.SeparationGrief, EFeelingCause::Separated, Id.Value);
	}

	void CplReviewStrains(FSimWorld& World)
	{
		const FCoupleRules& Rules = World.Couple;
		const int32 Today = CplToday(World);
		// 1) Ceux qui n'en peuvent plus, ceux a qui c'est passe.
		for (int32 i = 0; i < World.Population.Num(); ++i)
		{
			const FNpcRecord& R = World.Population[i];
			if (!IsSimulatedNpc(R) || !CplHasLivingSpouse(World, R)) { continue; }
			if (World.FindNpc(R.State.Spouse)->State.Home != R.State.Home) { continue; }
			const FNpcId Id = R.Identity.Id;
			const int32 At = CplStrainIndex(World, Id);
			const bool bBad = GetOpinion(World, Id, R.State.Spouse, World.Now) < Rules.StrainOpinion;
			if (bBad && At == INDEX_NONE) { CplAddStrain(World, Id, R.State.Spouse, EStrainStage::Strained); }
			else if (!bBad && At != INDEX_NONE && World.Strains[At].Stage == (uint8)EStrainStage::Strained) { World.Strains.RemoveAt(At); }
		}
		// 2) Partir, revenir, demander l'annulation. Copie : la liste change.
		const TArray<FSimCoupleStrain> All = World.Strains;
		for (const FSimCoupleStrain& S : All)
		{
			if (CplStrainIndex(World, S.Npc) == INDEX_NONE) { continue; }
			const FNpcRecord* R = World.FindNpc(S.Npc);
			const FNpcRecord* O = World.FindNpc(S.Other);
			if (O && World.HiddenDeaths.Num() > 0 && IsDeathHidden(World, S.Other)) { continue; }   // phase 9 : il le croit vivant
			if (!R || !O || !IsSimulatedNpc(*R) || !IsSimulatedNpc(*O) || R->State.Spouse != S.Other) { CplRemoveStrain(World, S.Npc); continue; }
			if (S.Stage == (uint8)EStrainStage::Strained)
			{
				if (Today - S.SinceDay >= Rules.StrainDays) { CplTryLeave(World, S.Npc, S.Other); }
				continue;
			}
			const int32 Mine = GetOpinion(World, S.Npc, S.Other, World.Now), Theirs = GetOpinion(World, S.Other, S.Npc, World.Now);
			if (R->State.Home == O->State.Home || (Mine >= 0 && Theirs >= 0))
			{
				if (R->State.Home != O->State.Home) { SetHome(World, *World.FindNpc(S.Npc), O->State.Home); }
				CplRemoveStrain(World, S.Npc);
				++World.CoupleStats.Returned;
				continue;
			}
			// Celui qui RESTE peut aller voir l'autorite (WhoDecides, EMatter::Mayor) : une option, pas un automatisme.
			if (S.Stage == (uint8)EStrainStage::Left)
			{
				if (Today - S.SinceDay >= Rules.AnnulAfterDays && Theirs < 0) { CplAddStrain(World, S.Npc, S.Other, EStrainStage::Asked); }
			}
			else { AnnulMarriage(World, S.Npc, S.Other); }          // la reponse, le mois suivant : l'autre n'est pas revenu
		}
	}
}

// =====================================================================
//  Attirance et parente
// =====================================================================
bool CoupleOn(const FSimWorld& World) { return World.Bond.bEnabled && World.Couple.bEnabled && World.bDailyLifeEnabled; }

int32 SameSexRatePerMille(const FCoupleRules& Rules, uint64 RegionSeed)
{
	// Rien d'autre que la graine de la region : ni le culte, ni la loi locale n'entrent dans ce calcul.
	FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(RegionSeed, (uint64)ESeedDomain::Couple), 100));
	if (Rules.bUnderFive) { return 50 - (int32)Rng.RangeInt(0, 20); }   // phase 11A : jamais plus de cinq pour cent
	return FMath::Clamp(Rules.SameSexPerMille + (int32)Rng.RangeInt(-Rules.SameSexSpread, Rules.SameSexSpread), 0, Rules.SameSexMax);
}

bool IsDrawnToSameSex(const FCoupleRules& Rules, uint64 RegionSeed, const FNpcRecord& R)
{
	return CplPerMille(SimSeed::Combine(SimSeed::Combine(R.Identity.Seed, (uint64)ESeedDomain::Couple), 101)) < SameSexRatePerMille(Rules, RegionSeed);
}

bool SameSexMarriageAllowed(const FCoupleRules& Rules, uint64 RegionSeed)
{
	return CplPerMille(SimSeed::Combine(SimSeed::Combine(RegionSeed, (uint64)ESeedDomain::Couple), 102)) < Rules.SameSexMarriagePerMille;
}

bool AreAttracted(const FSimWorld& World, const FNpcRecord& A, const FNpcRecord& B)
{
	const bool bSame = A.Identity.Sex == B.Identity.Sex;
	return IsDrawnToSameSex(World.Couple, World.WorldSeed, A) == bSame && IsDrawnToSameSex(World.Couple, World.WorldSeed, B) == bSame;
}

void NearAncestors(const FSimWorld& World, const FNpcRecord& R, TArray<FNpcId, TInlineAllocator<7>>& Out) { CplAncestors(World, R, Out); }

bool AreNearKin(const FSimWorld& World, const FNpcRecord& A, const FNpcRecord& B)
{
	// Un ancetre commun jusqu'aux grands-parents (soi compris) : freres, oncles et nieces, cousins germains.
	TArray<FNpcId, TInlineAllocator<7>> Of[2];
	CplAncestors(World, A, Of[0]);
	CplAncestors(World, B, Of[1]);
	for (const FNpcId& X : Of[0]) { if (Of[1].Contains(X)) { return true; } }
	return false;
}

const FSimCourtship* FindCourtship(const FSimWorld& World, FNpcId Id)
{
	const int32 At = CplCourtshipIndex(World, Id);
	return At != INDEX_NONE ? &World.Courtships[At] : nullptr;
}

bool CanCourt(const FSimWorld& World, const FNpcRecord& A, const FNpcRecord& B)
{
	if (A.Identity.Id == B.Identity.Id || !IsSimulatedNpc(A) || !IsSimulatedNpc(B)) { return false; }
	if (!CplAgeOk(World, A) || !CplAgeOk(World, B)) { return false; }
	if (FMath::Abs(A.Identity.BirthTime - B.Identity.BirthTime) > (FSimTime)World.Couple.MaxAgeGapYears * SimTime::Year) { return false; }
	if (CplHasLivingSpouse(World, A) || CplHasLivingSpouse(World, B)) { return false; }
	if (FindCourtship(World, A.Identity.Id) || FindCourtship(World, B.Identity.Id)) { return false; }
	return AreAttracted(World, A, B) && !AreNearKin(World, A, B);
}

// =====================================================================
//  Chercher et frequenter
// =====================================================================
bool CoupleStart(FSimWorld& World, FNpcId IdA, FNpcId IdB)
{
	const FNpcRecord* A = World.FindNpc(IdA);
	const FNpcRecord* B = World.FindNpc(IdB);
	if (!A || !B || !CanCourt(World, *A, *B)) { return false; }
	check(A->GetAgeYears(World.Now) >= 18 && B->GetAgeYears(World.Now) >= 18);   // regle absolue
	FSimCourtship C;
	C.A = IdA;
	C.B = IdB;
	C.StartDay = CplToday(World);
	World.Courtships.Insert(C, Algo::LowerBoundBy(World.Courtships, IdA.Value, [](const FSimCourtship& X) { return X.A.Value; }));
	++World.CoupleStats.Started;
	return true;
}

void CoupleSeek(FSimWorld& World, FNpcId Seeker, FSimRandom& Rng)
{
	const FCoupleRules& Rules = World.Couple;
	const int32* Found = World.IndexById.Find(Seeker.Value);
	if (!Found) { return; }
	const int32 MyIndex = *Found;
	const FNpcRecord& Me = World.Population[MyIndex];
	if (!IsSimulatedNpc(Me) || !CplAgeOk(World, Me) || CplHasLivingSpouse(World, Me) || FindCourtship(World, Seeker)) { return; }   // caduc ; CplEnd reprogramme
	int32 MinDays = World.Rules.RetryMinDays, MaxDays = World.Rules.RetryMaxDays;
	if (EmotionLevel(World, Me, EEmotion::Grief) >= Rules.WidowGrief) { MinDays = MaxDays = 30; }   // encore en deuil
	else
	{
		TArray<int32> Candidates;
		// 1) Ceux qu'il frequente deja (les voisins salues en font partie).
		if (World.LinksOfIndex.IsValidIndex(MyIndex))
		{
			for (const FSimLinkRef& L : World.LinksOfIndex[MyIndex]) { if (L.Target != INDEX_NONE) { Candidates.AddUnique(L.Target); } }
		}
		// 2) Au plus 12 celibataires de son age, lus dans l'index par sexe et tranche de cinq ans. Jamais toute la population.
		const bool bSame = IsDrawnToSameSex(Rules, World.WorldSeed, Me);
		const ENpcSex Wanted = (Me.Identity.Sex == ENpcSex::Male) == bSame ? ENpcSex::Male : ENpcSex::Female;
		const int32 Offsets[] = { 0, 1, -1, 2, -2 };
		int32 Strangers = 0;
		for (const int32 Offset : Offsets)
		{
			const TArray<int32>* Band = World.PeopleByBirth.Find(CplBandKey(Me, Offset, Wanted));
			if (!Band || Band->Num() == 0) { continue; }
			const int32 Start = (int32)Rng.RangeInt(0, Band->Num() - 1);
			const int32 Reads = FMath::Min(Band->Num(), Rules.MaxStrangerReads / (int32)UE_ARRAY_COUNT(Offsets));
			for (int32 k = 0; k < Reads && Strangers < Rules.MaxStrangers; ++k)
			{
				const int32 P = (*Band)[(Start + k) % Band->Num()];
				if (Candidates.Contains(P) || !CanCourt(World, Me, World.Population[P])) { continue; }
				Candidates.Add(P);
				++Strangers;
			}
		}
		const FSimLocation* MyHome = FindLocation(World, Me.State.Home);
		FNpcId Best;
		int32 BestScore = MIN_int32;
		for (const int32 P : Candidates)
		{
			const FNpcRecord& O = World.Population[P];
			if (!CanCourt(World, Me, O)) { continue; }
			const int32 Opinion = GetOpinion(World, Seeker, O.Identity.Id, World.Now);
			if (Opinion < 0 || GetOpinion(World, O.Identity.Id, Seeker, World.Now) < 0) { continue; }
			int32 Score = 10 * Opinion + (int32)FMath::Min<int64>(200, CplWealth(World, O.State.Home) / 50);
			if (const FSimLocation* Home = MyHome ? FindLocation(World, O.State.Home) : nullptr)
			{
				const FIntVector D = Home->PositionMeters - MyHome->PositionMeters;
				Score -= FMath::Min(Rules.DistanceMax, Rules.DistanceWeight * (FMath::Abs(D.X) + FMath::Abs(D.Y)));
			}
			if (Score > BestScore || (Score == BestScore && O.Identity.Id.Value < Best.Value)) { Best = O.Identity.Id; BestScore = Score; }
		}
		if (Best.IsValid() && CoupleStart(World, Seeker, Best)) { return; }
		// Un foyer sans autre adulte manque de bras : il cherche plus souvent.
		const FSimLocation* Home = FindLocation(World, Me.State.Home);
		if (Home && Home->Mouths <= 1) { MaxDays = FMath::Max(MinDays, MaxDays * 1000 / (1000 + Rules.LoneHomePerMille)); }
	}
	ScheduleEvent(World, World.Now + (FSimTime)Rng.RangeInt(MinDays, MaxDays) * SimTime::Day, ESimEventType::MarriageAttempt, Seeker);
}

FLocationId CourtshipVisitTarget(const FSimWorld& World, const FNpcRecord& R)
{
	if (!CoupleOn(World) || World.Courtships.Num() == 0) { return FLocationId(); }
	const FSimCourtship* C = FindCourtship(World, R.Identity.Id);
	if (!C || C->Kind == (uint8)ECourtshipKind::Affair) { return FLocationId(); }   // une liaison ne se montre pas a la porte
	const bool bFirst = C->A == R.Identity.Id;
	const int32 Every = FMath::Max(2, World.Couple.VisitEveryDays);
	if ((CplToday(World) + (int32)(C->A.Value % 97)) % Every != (bFirst ? 0 : 1)) { return FLocationId(); }   // chacun son jour
	const FNpcRecord* O = World.FindNpc(bFirst ? C->B : C->A);
	return O && IsSimulatedNpc(*O) && O->State.Home != R.State.Home ? O->State.Home : FLocationId();
}

void CoupleVisitEnd(FSimWorld& World, FNpcId Visitor, FLocationId Where)
{
	const FSimCourtship* C = CoupleOn(World) ? FindCourtship(World, Visitor) : nullptr;
	if (!C) { return; }
	const FNpcId Other = C->A == Visitor ? C->B : C->A;
	const FNpcRecord* O = World.FindNpc(Other);
	if (!O || !IsSimulatedNpc(*O) || O->State.Activity.Location != Where || World.Now < O->State.Activity.Arrive) { return; }   // absent : visite pour rien
	BondShareTime(World, Visitor, Other, World.Bond.GainVisit);
}

// =====================================================================
//  Les familles
// =====================================================================
int32 FamilyAccord(int32 OnSuitor, int32 OnHead, int64 Mine, int64 Theirs, int64 Median)
{
	Mine = FMath::Max<int64>(0, Mine);
	Theirs = FMath::Max<int64>(0, Theirs);
	const int64 Stake = FMath::Clamp<int64>(500 * Mine / FMath::Max<int64>(1, Median), 0, 1000);
	const int64 Gap = FMath::Clamp<int64>((Mine - Theirs) * 1000 / FMath::Max<int64>(1, Mine), 0, 1000);
	return (int32)(200 + 5 * (int64)OnSuitor + 3 * (int64)OnHead - 600 * Stake * Gap / 1000000);
}

FNpcId FamilyDecider(const FSimWorld& World, FNpcId Id)
{
	const FNpcRecord* R = World.FindNpc(Id);
	if (!R) { return FNpcId(); }
	// Un parent vivant : celui de la maison d'abord, puis le plus age.
	const FNpcId Parents[2] = { R->Identity.Father, R->Identity.Mother };
	const FNpcRecord* Best = nullptr;
	for (const FNpcId& P : Parents)
	{
		const FNpcRecord* O = P.IsValid() ? World.FindNpc(P) : nullptr;
		if (!O || !IsSimulatedNpc(*O)) { continue; }
		const bool bHere = O->State.Home == R->State.Home, bBestHere = Best && Best->State.Home == R->State.Home;
		if (!Best || (bHere != bBestHere ? bHere : O->Identity.BirthTime < Best->Identity.BirthTime)) { Best = O; }
	}
	if (Best) { return Best->Identity.Id; }
	const FNpcId Head = HouseholdHead(World, R->State.Home);
	return Head == Id ? FNpcId() : Head;
}

// =====================================================================
//  Branchements
// =====================================================================
void CoupleVillageDay(FSimWorld& World)
{
	if (!CoupleOn(World)) { return; }
	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_Couple);
	const FCoupleRules& Rules = World.Couple;
	const int32 Today = CplToday(World);
	// Disputes de couple, sans rupture : une par semaine au plus, si l'opinion est negative et la colere forte.
	for (int32 i = 0; i < World.Population.Num(); ++i)
	{
		const FNpcRecord& R = World.Population[i];
		const FNpcId A = R.Identity.Id, B = R.State.Spouse;
		if (!B.IsValid() || B.Value < A.Value || (Today + (int32)(A.Value % 7)) % 7 != 0 || !IsSimulatedNpc(R)) { continue; }
		const FNpcRecord* S = World.FindNpc(B);
		if (!S || !IsSimulatedNpc(*S) || S->State.Home != R.State.Home) { continue; }
		const bool bA = (EmotionLevel(World, R, EEmotion::Anger) > Rules.QuarrelAnger && GetOpinion(World, A, B, World.Now) < 0) || EmotionLevel(World, R, EEmotion::Jealousy) > Rules.QuarrelAnger;
		const bool bB = (EmotionLevel(World, *S, EEmotion::Anger) > Rules.QuarrelAnger && GetOpinion(World, B, A, World.Now) < 0) || EmotionLevel(World, *S, EEmotion::Jealousy) > Rules.QuarrelAnger;
		if (!bA && !bB) { continue; }
		const FSimTime Long = (FSimTime)World.Emotion.QuarrelOpinionDays * SimTime::Day;
		AddOpinion(World, A, B, EOpinionReason::Quarrel, Rules.QuarrelOpinion, Long);
		AddOpinion(World, B, A, EOpinionReason::Quarrel, Rules.QuarrelOpinion, Long);
		++World.CoupleStats.Quarrels;
	}
	if (SimCalendar::ToDate(World.Now).DayOfMonth == 1) { CoupleMonthly(World); }
}

void CoupleMonthly(FSimWorld& World)
{
	const int64 Median = CplMedianWealth(World);
	TArray<FNpcId> Firsts;
	for (const FSimCourtship& C : World.Courtships) { Firsts.Add(C.A); }
	for (const FNpcId& A : Firsts)
	{
		const int32 At = CplCourtshipIndex(World, A);            // un mariage ou une fin a pu changer la liste
		if (At != INDEX_NONE) { CplReviewCourtship(World, At, Median); }
	}
	CplSeekAffairs(World);
	CplReviewStrains(World);
	const int32 Oldest = CplToday(World) - 10 * SimCalendar::DaysPerYear;
	World.CoupleChoices.RemoveAll([Oldest](const FSimCoupleChoice& C) { return C.Day < Oldest; });
}

void CoupleOnDailyLifeEnabled(FSimWorld& World)
{
	RebuildCoupleDerived(World);
	if (!CoupleOn(World)) { return; }
	// La frequentation retarde les noces : les recherches deja prevues par l'histoire avancent d'autant, jamais avant 18 ans.
	for (FSimEvent& E : World.EventHeap)
	{
		if (E.Type != ESimEventType::MarriageAttempt) { continue; }
		const FNpcRecord* R = World.FindNpc(E.Primary);
		if (!R) { continue; }
		const FSimTime Adult = R->Identity.BirthTime + (FSimTime)World.Rules.MinMarriageAgeYears * SimTime::Year;
		E.Time = FMath::Min(E.Time, FMath::Max3(World.Now, Adult, E.Time - (FSimTime)World.Couple.LeadDays * SimTime::Day));
	}
	World.EventHeap.Heapify(FSimEventEarlier());
	// Les veufs et les celibataires que l'histoire a oublies cherchent de nouveau, dans l'annee.
	for (int32 i = 0; i < World.Population.Num(); ++i)
	{
		const FNpcRecord& R = World.Population[i];
		if (IsSimulatedNpc(R) && CplAgeOk(World, R)) { CplScheduleSeek(World, R.Identity.Id, 1, 365); }
	}
}

void CoupleOnDeath(FSimWorld& World, FNpcId Dead, FNpcId Spouse)
{
	if (!CoupleOn(World)) { return; }
	const int32 At = CplCourtshipIndex(World, Dead);
	if (At != INDEX_NONE)
	{
		const bool bA = World.Courtships[At].A == Dead;
		CplEnd(World, At, bA ? 0 : World.Couple.GiveUpGrief, bA ? World.Couple.GiveUpGrief : 0);
	}
	CplRemoveStrain(World, Dead);
	if (Spouse.IsValid()) { CplRemoveStrain(World, Spouse); CplScheduleSeek(World, Spouse, 30, 90); }
}

bool CoupleMayHaveChild(const FSimWorld& World, const FNpcRecord& Mother, const FNpcRecord& Father)
{
	return !CoupleOn(World) || (Mother.State.Spouse == Father.Identity.Id && Father.State.Spouse == Mother.Identity.Id && Mother.State.Home == Father.State.Home);
}

bool AnnulMarriage(FSimWorld& World, FNpcId IdA, FNpcId IdB)
{
	FNpcRecord* A = World.FindNpc(IdA);
	FNpcRecord* B = World.FindNpc(IdB);
	if (!A || !B || A->State.Spouse != IdB || B->State.Spouse != IdA) { return false; }
	// Une annulation n'est pas un veuvage : plus aucun lien, d'aucun cote. FormerSpouse ne s'en deduit donc pas.
	A->State.Spouse = FNpcId();
	B->State.Spouse = FNpcId();
	CplRemoveStrain(World, IdA);
	CplRemoveStrain(World, IdB);
	FChronicleEntry Entry;
	Entry.Time = World.Now;
	Entry.Type = EChronicleType::Annulment;
	Entry.A = IdA;
	Entry.B = IdB;
	World.Chronicle.Add(Entry);
	++World.CoupleStats.Annulled;
	if (CoupleOn(World))
	{
		CplScheduleSeek(World, IdA, World.Rules.RetryMinDays, World.Rules.RetryMaxDays);
		CplScheduleSeek(World, IdB, World.Rules.RetryMinDays, World.Rules.RetryMaxDays);
	}
	return true;
}

void CoupleNoteBorn(FSimWorld& World, int32 PopIndex)
{
	const FNpcRecord& R = World.Population[PopIndex];
	if (R.Identity.Kind == ENpcKind::Npc) { World.PeopleByBirth.FindOrAdd(CplBandKey(R, 0, R.Identity.Sex)).Add(PopIndex); }
}

void RebuildCoupleDerived(FSimWorld& World)
{
	RebuildServiceIndex(World);
	World.PeopleByBirth.Reset();
	for (int32 i = 0; i < World.Population.Num(); ++i) { CoupleNoteBorn(World, i); }   // ordre de Population = ordre des naissances
}

bool ValidateCouples(const FSimWorld& World, FString& OutError)
{
	TSet<uint32> Seen;
	for (int32 i = 0; i < World.Courtships.Num(); ++i)
	{
		const FSimCourtship& C = World.Courtships[i];
		const FNpcRecord* A = World.FindNpc(C.A);
		const FNpcRecord* B = World.FindNpc(C.B);
		const bool bTwice = Seen.Contains(C.A.Value) || Seen.Contains(C.B.Value) || C.A == C.B;
		Seen.Add(C.A.Value);
		Seen.Add(C.B.Value);
		const FSimTime Start = ((FSimTime)C.StartDay + 1) * SimTime::Day;   // le jour ou elle a commence
		if (!A || !B || bTwice || (i > 0 && World.Courtships[i - 1].A.Value >= C.A.Value) || A->GetAgeYears(Start) < 18 || B->GetAgeYears(Start) < 18)
		{
			OutError = FString::Printf(TEXT("Frequentation %d (%u, %u) : inconnu, en double, mal triee ou mineur"), i, C.A.Value, C.B.Value);
			return false;
		}
	}
	for (int32 i = 1; i < World.Strains.Num(); ++i)
	{
		if (World.Strains[i - 1].Npc.Value >= World.Strains[i].Npc.Value) { OutError = TEXT("Couples en difficulte : liste mal triee"); return false; }
	}
	return true;
}

// =====================================================================
//  Debug et sauvegarde
// =====================================================================
FString DescribeCouples(const FSimWorld& World)
{
	const FCoupleStats& S = World.CoupleStats;
	int32 Unrecognised = 0;
	for (const FSimCourtship& C : World.Courtships) { Unrecognised += C.Kind == (uint8)ECourtshipKind::Unrecognised ? 1 : 0; }
	TArray<int32> Days = S.CourtDays;
	Days.Sort();
	int32 Free = 0, Married = 0;
	for (const FNpcRecord& R : World.Population)
	{
		if (!IsSimulatedNpc(R) || !CplAgeOk(World, R)) { continue; }
		(CplHasLivingSpouse(World, R) ? Married : Free) += 1;
	}
	// Comment les epoux s'entendent : sans cela, on ne sait pas si l'absence de separations est normale.
	TArray<int32> Between, Affection;
	int32 Below = 0, Angry = 0;
	for (const FNpcRecord& R : World.Population)
	{
		if (!IsSimulatedNpc(R) || !CplHasLivingSpouse(World, R)) { continue; }
		Between.Add(GetOpinion(World, R.Identity.Id, R.State.Spouse, World.Now));
		Affection.Add(CplAffection(World, R));
		Below += Between.Last() < 0 ? 1 : 0;
		Angry += EmotionLevel(World, R, EEmotion::Anger) > World.Couple.QuarrelAnger ? 1 : 0;
	}
	Between.Sort();
	Affection.Sort();
	const auto Rank = [&Affection](int32 PerMille) { return Affection.Num() ? Affection[(int64)(Affection.Num() - 1) * PerMille / 1000] : 0; };
	FString Text = FString::Printf(TEXT("Affection entre epoux, sans le lien du mariage : plus basse %d, un sur cent %d, un sur dix %d, mediane %d\n"), Rank(0), Rank(10), Rank(100), Rank(500));
	Text += FString::Printf(TEXT("Entre epoux : opinion la plus basse %d, mediane %d, %d sous 0 ; %d en colere\n"),
		Between.Num() > 0 ? Between[0] : 0, Between.Num() > 0 ? Between[Between.Num() / 2] : 0, Below, Angry);
	Text += FString::Printf(TEXT("Couples : %d maries et %d libres (18-50 ans) ; %d frequentations en cours, dont %d couples non reconnus ; %d couples vont mal ou vivent separes\n"),
		Married, Free, World.Courtships.Num(), Unrecognised, World.Strains.Num());
	Text += FString::Printf(TEXT("  Depuis le debut : %d frequentations, %d finies sans noces, %d demandes, %d refus des familles, %d mariages (duree mediane %d jours), %d contre l'avis\n"),
		S.Started, S.Ended, S.Asked, S.Refused, S.Married, Days.Num() > 0 ? Days[Days.Num() / 2] : 0, S.Defied);
	Text += FString::Printf(TEXT("  Apres un refus : renoncer %d, attendre %d, insister %d, passer outre %d ; dots %lld deniers et %lld kg\n"),
		S.Options[0], S.Options[1], S.Options[2], S.Options[3], (long long)S.DowryMoney, (long long)S.DowryKg);
	Text += FString::Printf(TEXT("  Disputes %d, departs %d, retours %d, annulations %d ; meme sexe : %d pour mille, mariage %s\n"),
		S.Quarrels, S.Left, S.Returned, S.Annulled, SameSexRatePerMille(World.Couple, World.WorldSeed), SameSexMarriageAllowed(World.Couple, World.WorldSeed) ? TEXT("reconnu") : TEXT("non reconnu"));
	Text += FString::Printf(TEXT("Services : %d notes, %d en memoire (%d octets chacun) ; nourriture : %d demandes, %d dons (%lld kg), %d refus ; demandes d'aide ce matin : %d"),
		S.Services, World.Services.Num(), (int32)sizeof(FSimService), S.FoodAsked, S.FoodGiven, (long long)S.FoodKg, S.FoodRefused, World.HelpRequests.Num());
	return Text;
}

FString FormatCoupleSheet(const FSimWorld& World, FNpcId Id)
{
	const FNpcRecord* R = World.FindNpc(Id);
	if (!R) { return TEXT("  Couple : inconnu"); }
	FString Text = TEXT("  Couple : ");
	if (CplHasLivingSpouse(World, *R))
	{
		Text += FString::Printf(TEXT("marie a %u (opinion %+d)%s"), R->State.Spouse.Value, GetOpinion(World, Id, R->State.Spouse, World.Now),
			World.FindNpc(R->State.Spouse)->State.Home != R->State.Home ? TEXT(", ils vivent separes") : TEXT(""));
	}
	else if (const FSimCourtship* C = FindCourtship(World, Id))
	{
		const FNpcId Other = C->A == Id ? C->B : C->A;
		Text += FString::Printf(TEXT("%s %u depuis %d jours (opinion %+d, %d refus)"), C->Kind == (uint8)ECourtshipKind::Unrecognised ? TEXT("en couple avec") : TEXT("frequente"),
			Other.Value, CplToday(World) - C->StartDay, GetOpinion(World, Id, Other, World.Now), (int32)C->Refusals);
	}
	else { Text += R->State.Spouse.IsValid() ? TEXT("veuf ou veuve") : TEXT("personne"); }
	static const TCHAR* const Options[] = { TEXT("renonce"), TEXT("attend"), TEXT("insiste"), TEXT("passe outre") };
	for (const FSimCoupleChoice& C : World.CoupleChoices)
	{
		if (C.Npc != Id) { continue; }
		Text += FString::Printf(TEXT("\n    jour %d, pour %u : la famille refuse (accord %d) ; choix : %s (renoncer %d, attendre %d, insister %d, passer outre %d)"),
			C.Day, C.Other.Value, (int32)C.Accord, Options[FMath::Min<int32>(C.Option, 3)], (int32)C.Scores[0], (int32)C.Scores[1], (int32)C.Scores[2], (int32)C.Scores[3]);
	}
	Text += TEXT("\n  Services recus :");
	int32 Shown = 0;
	if (const TArray<int32>* Mine = World.ServicesByOwner.Find(Id.Value))
	{
		for (int32 k = Mine->Num() - 1; k >= 0 && Shown < 8; --k, ++Shown)
		{
			const FSimService& S = World.Services[(*Mine)[k]];
			Text += FString::Printf(TEXT(" %s de %u (jour %d, poids %d)"), ServiceKindName((EServiceKind)S.Kind), S.Helper.Value, S.Day, (int32)S.Weight);
		}
	}
	return Text + (Shown == 0 ? TEXT(" aucun") : TEXT(""));
}

FArchive& operator<<(FArchive& Ar, FSimCourtship& C)
{
	Ar << C.A; Ar << C.B; Ar << C.StartDay; Ar << C.Kind; Ar << C.Stage; Ar << C.Refusals; Ar << C.Wait;
	return Ar;
}

FArchive& operator<<(FArchive& Ar, FSimAdvance& A)
{
	Ar << A.Npc; Ar << A.Money; Ar << A.GrainKg;
	return Ar;
}

FArchive& operator<<(FArchive& Ar, FSimCoupleStrain& S)
{
	Ar << S.Npc; Ar << S.Other; Ar << S.SinceDay; Ar << S.Stage;
	return Ar;
}

FArchive& operator<<(FArchive& Ar, FSimCoupleChoice& C)
{
	Ar << C.Npc; Ar << C.Other; Ar << C.Day; Ar << C.Accord;
	for (int16& S : C.Scores) { Ar << S; }
	Ar << C.Option;
	return Ar;
}
