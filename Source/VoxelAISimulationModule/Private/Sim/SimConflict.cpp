#include "Sim/SimConflict.h"
#include "Sim/SimWorld.h"
#include "Sim/SimBond.h"
#include "Sim/SimBelief.h"
#include "Sim/SimCouple.h"
#include "Sim/SimEmotion.h"
#include "Sim/SimTalk.h"
#include "Sim/SimUtility.h"
#include "Sim/SimCalendar.h"
#include "Random/SimSeed.h"
#include "Algo/BinarySearch.h"

// Phase 9A : envie, griefs, escalade. Noms prefixes "Cfl" : uniques dans le build unity.
namespace
{
	constexpr int32 CflOne = 1000;
	constexpr int32 CflAdult = 16;
	constexpr int32 CflMaxChoices = 4000;

	int32 CflToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }

	int32 CflDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max)
	{
		uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Conflict), Use);
		Key = SimSeed::Combine(SimSeed::Combine(SimSeed::Combine(Key, A), B), (uint64)CflToday(World));
		FSimRandom Rng(Key);
		return (int32)Rng.RangeInt(0, FMath::Max(0, Max));
	}

	uint64 CflKey(const FSimGrievance& G) { return MakeOpinionPairKey(G.Holder, G.Target); }
	int32 CflLowerKey(const FSimWorld& World, uint64 Key) { return Algo::LowerBoundBy(World.Grievances, Key, [](const FSimGrievance& G) { return CflKey(G); }); }
	int32 CflLower(const FSimWorld& World, FNpcId Holder, FNpcId Target) { return CflLowerKey(World, MakeOpinionPairKey(Holder, Target)); }
	int32 CflFirstOf(const FSimWorld& World, FNpcId Holder) { return CflLowerKey(World, (uint64)Holder.Value << 32); }

	int32 CflAxis(const FSimWorld& World, const FNpcRecord& R, EPersonalityAxis Axis) { return PersonalityAt(World, R, Axis); }

	// Maries, ou lies par une frequentation, une vie commune ou une liaison : la regle est large expres.
	bool CflSpouses(const FSimWorld& World, const FNpcRecord& A, const FNpcRecord& B)
	{
		if (A.State.Spouse == B.Identity.Id || B.State.Spouse == A.Identity.Id) { return true; }
		const FSimCourtship* C = World.Courtships.Num() > 0 ? FindCourtship(World, A.Identity.Id) : nullptr;
		return C && (C->A == B.Identity.Id || C->B == B.Identity.Id);
	}

	// Chagrin et colere dus a cette personne.
	int32 CflShock(const FSimWorld& World, const FNpcRecord& R, FNpcId Because)
	{
		const FSimMoodRecord* M = FindMood(World, R.Identity.Id);
		if (!M) { return 0; }
		int32 Sum = 0;
		for (const FSimFeeling& F : M->Slots)
		{
			if (F.Peak > 0 && F.CauseId == Because.Value && (F.Type == EEmotion::Grief || F.Type == EEmotion::Anger)) { Sum += FeelingIntensity(World, R, F, World.Now); }
		}
		return Sum;
	}

	// Ceux qui dependent de lui : ses enfants de moins de 16 ans sous son toit.
	int32 CflDependants(const FSimWorld& World, const FNpcRecord& R)
	{
		int32 Count = 0;
		if (const TArray<uint32>* Children = World.ChildrenByParent.Find(R.Identity.Id.Value))
		{
			for (const uint32 C : *Children)
			{
				const FNpcRecord* Child = World.FindNpc(FNpcId(C));
				Count += Child && IsBelievedNpc(World, *Child) && Child->State.Home == R.State.Home && Child->GetAgeYears(World.Now) < CflAdult ? 1 : 0;
			}
		}
		return Count;
	}

	// Son proche le plus fort, hors la cible. Nul s'il n'a personne.
	const FNpcRecord* CflFriend(const FSimWorld& World, const FNpcRecord& R, FNpcId Not)
	{
		const int32 At = (int32)(&R - World.Population.GetData());
		if (!World.CloseOfIndex.IsValidIndex(At)) { return nullptr; }
		for (const FSimLinkRef& L : World.CloseOfIndex[At].Link)
		{
			if (!World.Population.IsValidIndex(L.Target)) { continue; }
			const FNpcRecord& F = World.Population[L.Target];
			if (F.Identity.Id == Not || !IsSimulatedNpc(F) || F.GetAgeYears(World.Now) < CflAdult) { continue; }
			return &F;
		}
		return nullptr;
	}

	// Ce que l'on voit de la reussite d'un foyer, par bouche.
	struct FCflWealth { int32 Harvest = 0, Land = 0, Beasts = 0; };
	FCflWealth CflWealthOf(const FSimWorld& World, const FSimLocation& Home)
	{
		FCflWealth W;
		const int32 Mouths = FMath::Max(1, (int32)Home.Mouths);
		if (const FSimParcel* P = FindParcel(World, Home.Id)) { W.Harvest = P->LastHarvest / Mouths; W.Land = P->AreaM2() / Mouths; }
		if (World.Eco.Team.IsValid()) { W.Beasts = AnimalsOn(World) ? ManureBeasts(World, Home) : SimStock::Count(Home, World.Eco.Team); }
		return W;
	}

	// Le chef de chaque maison, en un seul passage : la meme definition que HouseholdHead.
	void CflHeads(const FSimWorld& World, TArray<int32>& Out)
	{
		TArray<int32> Any;
		Out.Init(INDEX_NONE, World.Locations.Num());
		Any.Init(INDEX_NONE, World.Locations.Num());
		FJobId Land;
		for (const FSimJobDef& J : World.Jobs) { if (J.bWorksLand) { Land = J.Id; break; } }
		auto Older = [&World](int32 I, int32 Than) { return Than == INDEX_NONE || World.Population[I].Identity.BirthTime < World.Population[Than].Identity.BirthTime; };
		for (int32 i = 0; i < World.Population.Num(); ++i)
		{
			const FNpcRecord& R = World.Population[i];
			const int32 H = (int32)R.State.Home.Value - 1;
			if (!IsSimulatedNpc(R) || !Any.IsValidIndex(H)) { continue; }
			if (Older(i, Any[H])) { Any[H] = i; }
			if (Land.IsValid() && R.State.Job == Land && Older(i, Out[H])) { Out[H] = i; }
		}
		for (int32 h = 0; h < Out.Num(); ++h) { if (Out[h] == INDEX_NONE) { Out[h] = Any[h]; } }
	}

	void CflEnvy(FSimWorld& World)
	{
		const FConflictRules& C = World.Conflict;
		TArray<int32> Heads;
		CflHeads(World, Heads);
		for (int32 h = 0; h < Heads.Num(); ++h)
		{
			if (Heads[h] == INDEX_NONE || !World.NeighboursOfLocation.IsValidIndex(h)) { continue; }
			const FNpcRecord& Me = World.Population[Heads[h]];
			const FSimJobDef* Job = FindJob(World, Me.State.Job);
			if (!Job || !Job->bWorksLand || Me.GetAgeYears(World.Now) < CflAdult) { continue; }   // un forgeron ne se compare pas a une moisson
			// Ceux qu'il connait : ses proches d'abord, puis ses voisins. Six maisons au plus.
			TArray<int32, TInlineAllocator<8>> Homes;
			auto Add = [&](int32 Home) { if (Home != h && Heads.IsValidIndex(Home) && Heads[Home] != INDEX_NONE && Homes.Num() < C.EnvyHomes) { Homes.AddUnique(Home); } };
			if (World.CloseOfIndex.IsValidIndex(Heads[h]))
			{
				for (const FSimLinkRef& L : World.CloseOfIndex[Heads[h]].Link) { if (World.Population.IsValidIndex(L.Target)) { Add((int32)World.Population[L.Target].State.Home.Value - 1); } }
			}
			for (const int32 N : World.NeighboursOfLocation[h]) { Add(N); }

			int8 P[(int32)EPersonalityAxis::Count];
			for (int32 a = 0; a < (int32)EPersonalityAxis::Count; ++a) { P[a] = (int8)CflAxis(World, Me, (EPersonalityAxis)a); }
			const FCflWealth Mine = CflWealthOf(World, World.Locations[h]);
			int32 Best = 0;
			FNpcId BestId;
			for (const int32 N : Homes)
			{
				const FNpcId Other = World.Population[Heads[N]].Identity.Id;
				const FCflWealth Theirs = CflWealthOf(World, World.Locations[N]);
				const int32 Opinion = GetOpinion(World, Me.Identity.Id, Other, World.Now);
				auto One = [&](int32 T, int32 M) { return EnvyFrom(T, M, P[(int32)EPersonalityAxis::Ambition], P[(int32)EPersonalityAxis::Loyalty], Opinion); };
				const int32 Envy = (2 * One(Theirs.Harvest, Mine.Harvest) + One(Theirs.Land, Mine.Land) + One(Theirs.Beasts, Mine.Beasts)) / 4;   // la moisson se voit le plus
				if (Envy > Best || (Envy == Best && Envy > 0 && Other.Value < BestId.Value)) { Best = Envy; BestId = Other; }
			}
			if (Best < C.EnvyMin) { continue; }
			const FNpcId Id = Me.Identity.Id;
			++World.ConflictStats.EnvyRaised;
			// AddFeeling renforce : on ne donne que ce qui manque pour atteindre cette force.
			const int32 Level = EmotionLevel(World, Me, EEmotion::Envy);
			if (Best > Level) { AddFeeling(World, Id, EEmotion::Envy, (Best - Level) * CflOne / FMath::Max(1, CflOne - Level), EFeelingCause::Envied, BestId.Value); }
			if (EnvySpurs(P, World.Conflict.SpurBias))
			{
				++World.ConflictStats.EnvySpur;
				World.ConflictStats.SpurPeople.Add(Id.Value);
				BeliefTalk(World, Id, BestId);                   // il va lui demander comment il fait
			}
			else
			{
				++World.ConflictStats.EnvySour;
				World.ConflictStats.SourPeople.Add(Id.Value);
				MergeOpinion(World, Id, BestId, EOpinionReason::Envy, -1, C.SourOpinionCap, 2 * SimTime::Year);
				AddGrievance(World, Id, BestId, EGrievanceCause::Envy, C.SourPerMonth);
			}
		}
	}

	// Il en dit du mal a ses proches. Une opinion, pas un fait : il ne raconte aucun acte.
	void CflSlander(FSimWorld& World, const FNpcRecord& Holder, FNpcId Target)
	{
		const FConflictRules& C = World.Conflict;
		const int32 At = (int32)(&Holder - World.Population.GetData());
		if (!World.CloseOfIndex.IsValidIndex(At)) { return; }
		TArray<FNpcId, TInlineAllocator<4>> To;
		for (const FSimLinkRef& L : World.CloseOfIndex[At].Link)
		{
			if (!World.Population.IsValidIndex(L.Target) || To.Num() >= C.SlanderListeners) { continue; }
			const FNpcRecord& F = World.Population[L.Target];
			if (F.Identity.Id == Target || F.State.Home == Holder.State.Home || !IsSimulatedNpc(F) || F.State.Spouse == Target) { continue; }
			To.Add(F.Identity.Id);
		}
		const FNpcId Me = Holder.Identity.Id;                    // MergeOpinion peut deplacer les liens : on a deja la liste
		for (const FNpcId Listener : To)
		{
			const int32 Delta = C.SlanderOpinion * TrustPerMille(World, Listener, Me) / CflOne;
			if (Delta > 0) { MergeOpinion(World, Listener, Target, EOpinionReason::Slander, -Delta, C.SlanderCap, (FSimTime)C.SlanderDays * SimTime::Day); }
		}
	}

	// La menace, face a face. La cible compare ceder, repondre, ignorer.
	void CflThreaten(FSimWorld& World, int32 Row)
	{
		const FConflictRules& C = World.Conflict;
		const FSimGrievance G = World.Grievances[Row];
		const FNpcRecord* H = World.FindNpc(G.Holder);
		const FNpcRecord* T = World.FindNpc(G.Target);
		if (!H || !T) { return; }
		const int32 Courage = CflAxis(World, *T, EPersonalityAxis::Courage), Anger = CflAxis(World, *T, EPersonalityAxis::Aggressiveness);
		const int32 Fear = FMath::Clamp(350 + (CflAxis(World, *H, EPersonalityAxis::Aggressiveness) - Courage) * 3 / 2, C.ThreatFearMin, C.ThreatFearMax);
		const int32 Yield = Fear + 2 * GetOpinion(World, G.Target, G.Holder, World.Now), Reply = 250 + 2 * Anger + 2 * Courage, Ignore = 300 + CflAxis(World, *T, EPersonalityAxis::Discipline);
		AddFeeling(World, G.Target, EEmotion::Fear, Fear, EFeelingCause::Threatened, G.Holder.Value);
		WitnessFact(World, G.Target, EFactType::Threatened, G.Holder, G.Target.Value);
		if (Yield >= Reply && Yield >= Ignore)
		{
			++World.ConflictStats.ThreatYield;                   // des excuses, un pas en arriere : l'autre a obtenu quelque chose
			World.Grievances[Row].Force = (int16)(G.Force - G.Force * C.ThreatYieldPerMille / CflOne);
		}
		else if (Reply >= Ignore)
		{
			++World.ConflictStats.ThreatReply;
			AddGrievance(World, G.Target, G.Holder, EGrievanceCause::Threat, C.ThreatForce);   // peut deplacer les lignes : en dernier
		}
		else { ++World.ConflictStats.ThreatIgnored; }
	}

	// Un ancien que les deux respectent : parmi les proches de l'un et de l'autre.
	const FNpcRecord* CflMediator(const FSimWorld& World, const FNpcRecord& A, const FNpcRecord& B)
	{
		const FNpcRecord* Best = nullptr;
		int32 BestOpinion = 0;
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const int32 At = (int32)((Side == 0 ? &A : &B) - World.Population.GetData());
			if (!World.LinksOfIndex.IsValidIndex(At)) { continue; }
			for (const FSimLinkRef& L : World.LinksOfIndex[At])
			{
				if (!World.Population.IsValidIndex(L.Target)) { continue; }
				const FNpcRecord& M = World.Population[L.Target];
				if (&M == &A || &M == &B || !IsSimulatedNpc(M) || M.GetAgeYears(World.Now) < World.Conflict.MediatorAge) { continue; }
				const int32 Both = FMath::Min(GetOpinion(World, A.Identity.Id, M.Identity.Id, World.Now), GetOpinion(World, B.Identity.Id, M.Identity.Id, World.Now));
				if (Both < World.Conflict.MediatorOpinion) { continue; }
				if (!Best || Both > BestOpinion || (Both == BestOpinion && M.Identity.Id.Value < Best->Identity.Id.Value)) { Best = &M; BestOpinion = Both; }
			}
		}
		return Best;
	}

	// Personne d'autre autour d'eux ? En chemin, ils sont seuls.
	bool CflAlone(const FSimWorld& World, FNpcId A, FNpcId B, FLocationId Where)
	{
		const int32 L = (int32)Where.Value - 1;
		if (!Where.IsValid() || !World.OccupantsOfLocation.IsValidIndex(L)) { return true; }
		for (const FSimOccupant& O : World.OccupantsOfLocation[L])
		{
			if (O.Id == A || O.Id == B || !World.Population.IsValidIndex(O.Index)) { continue; }
			const FNpcRecord& X = World.Population[O.Index];
			if (IsSharingPlace(X, Where, World.Now) && X.State.Activity.Arrive <= World.Now) { return false; }
		}
		return true;
	}

	void CflMediate(FSimWorld& World, int32 Row)
	{
		FSimGrievance& G = World.Grievances[Row];
		const FNpcRecord* H = World.FindNpc(G.Holder);
		const FNpcRecord* T = World.FindNpc(G.Target);
		const FNpcRecord* M = H && T ? CflMediator(World, *H, *T) : nullptr;
		// L'autre vient-il ? Un homme agressif, ou qui le deteste, refuse ; le respect du mediateur compte double.
		const bool bAccepts = M && 2 * GetOpinion(World, G.Target, M->Identity.Id, World.Now) + GetOpinion(World, G.Target, G.Holder, World.Now)
			>= CflAxis(World, *T, EPersonalityAxis::Aggressiveness);
		if (!bAccepts) { ++World.ConflictStats.MediationFailed; return; }
		++World.ConflictStats.Mediated;
		G.Force = (int16)(G.Force / 2);
		G.Stage = FMath::Min<uint8>(G.Stage, 1);
		const int32 Back = CflLower(World, G.Target, G.Holder);  // l'autre aussi, s'il en voulait
		if (World.Grievances.IsValidIndex(Back) && World.Grievances[Back].Holder == G.Target && World.Grievances[Back].Target == G.Holder)
		{
			World.Grievances[Back].Force = (int16)(World.Grievances[Back].Force / 2);
		}
	}

	void CflDecide(FSimWorld& World, int32 Row)
	{
		const FConflictRules& C = World.Conflict;
		FSimGrievance& G = World.Grievances[Row];
		const FNpcRecord* H = World.FindNpc(G.Holder);
		const FNpcRecord* T = World.FindNpc(G.Target);
		if (!H || !T) { return; }
		if (World.Sentences.Num() > 0 && FindHeld(World, G.Holder)) { return; }   // phase 9B : au cachot
		const bool bMissed = G.Has(GrievanceBit::Pending);
		if (bMissed) { ++World.ConflictStats.Lost; }   // l'occasion n'est pas venue : il y repense a neuf
		G.Clear(GrievanceBit::Pending | GrievanceBit::Avoids);

		// Il en parle a son meilleur ami, qui le calme ou l'attise.
		if (CflDraw(World, 1, G.Holder.Value, G.Target.Value, 999) < C.ConfidePerMille)
		{
			if (const FNpcRecord* F = CflFriend(World, *H, G.Target))
			{
				if (CflAxis(World, *F, EPersonalityAxis::Aggressiveness) >= C.FriendAggressive)
				{
					G.Force = (int16)FMath::Min(CflOne, G.Force + G.Force * C.StirPerMille / CflOne);
					++World.ConflictStats.Stirred;
				}
				else
				{
					const int32 Calm = C.CalmMin + (C.CalmMax - C.CalmMin) * TrustPerMille(World, G.Holder, F->Identity.Id) / CflOne;
					G.Force = (int16)(G.Force - G.Force * Calm / CflOne);
					++World.ConflictStats.Calmed;
				}
			}
		}
		if (G.Force < C.StageForce[1]) { return; }

		const FSimConflictChoice Choice = WeighConflict(World, G);
		if (World.ConflictStats.Choices.Num() >= CflMaxChoices) { World.ConflictStats.Choices.RemoveAt(0, CflMaxChoices / 2); }
		World.ConflictStats.Choices.Add(Choice);
		switch (Choice.Act)
		{
		case EConflictAct::None:    break;
		case EConflictAct::Mediate: ++World.ConflictStats.Acts[(int32)EConflictAct::Mediate]; CflMediate(World, Row); break;
		case EConflictAct::Avoid:   ++World.ConflictStats.Acts[(int32)EConflictAct::Avoid]; G.Set(GrievanceBit::Avoids); break;
		case EConflictAct::Slander:
			++World.ConflictStats.Acts[(int32)EConflictAct::Slander];
			G.Stage = FMath::Max<uint8>(G.Stage, 1);
			G.LastDay = CflToday(World);
			CflSlander(World, *H, G.Target);
			break;
		case EConflictAct::Sabotage:
			// La nuit, sans rencontre : il n'a besoin de personne.
			++World.ConflictStats.Acts[(int32)EConflictAct::Sabotage];
			G.Stage = FMath::Max<uint8>(G.Stage, 3);
			G.LastDay = CflToday(World);
			ExecuteSabotage(World, G.Holder, G.Target);          // n'ajoute aucun grief : G reste valide
			break;
		case EConflictAct::Threaten:
			if (!bMissed) { G.Set((int32)Choice.Act > (int32)G.Stage ? GrievanceBit::Next : GrievanceBit::Again); break; }
			// Un mois sans le croiser seul : il va le trouver.
			G.Stage = FMath::Max<uint8>(G.Stage, 2);
			G.LastDay = CflToday(World);
			++World.ConflictStats.Acts[(int32)EConflictAct::Threaten];
			CflThreaten(World, Row);                             // G n'est plus valide apres
			break;
		case EConflictAct::Murder: StartPlot(World, G.Holder, G.Target, (uint8)G.Cause()); break;   // les paliers comptent a l'acte, pas au projet
		default: G.Set((int32)Choice.Act > (int32)G.Stage ? GrievanceBit::Next : GrievanceBit::Again); break;   // il faut une occasion
		}
	}
}

bool ConflictOn(const FSimWorld& World) { return World.Conflict.bEnabled && World.bDailyLifeEnabled && World.Bond.bEnabled && World.Emotion.bEnabled; }

bool IsAllowedTarget(const FSimWorld& World, FNpcId Author, FNpcId Target, EViolenceKind Kind)
{
	if (Author == Target || (int32)Kind >= (int32)EViolenceKind::Count) { return false; }         // jamais contre soi
	const FNpcRecord* A = World.FindNpc(Author);
	const FNpcRecord* T = World.FindNpc(Target);
	if (!A || !T || !A->State.bAlive || !T->State.bAlive) { return false; }
	if (A->GetAgeYears(World.Now) < CflAdult || T->GetAgeYears(World.Now) < CflAdult) { return false; }
	if (CflSpouses(World, *A, *T)) { return false; }
	const bool bPlayer = T->Identity.Kind != ENpcKind::Npc;
	return !(bPlayer && (Kind == EViolenceKind::Imprison || Kind == EViolenceKind::Torture || Kind == EViolenceKind::Execute));
}

const FSimGrievance* FindGrievance(const FSimWorld& World, FNpcId Holder, FNpcId Target)
{
	const int32 At = CflLower(World, Holder, Target);
	return World.Grievances.IsValidIndex(At) && World.Grievances[At].Holder == Holder && World.Grievances[At].Target == Target ? &World.Grievances[At] : nullptr;
}

void AddGrievance(FSimWorld& World, FNpcId Holder, FNpcId Target, EGrievanceCause Cause, int32 Amount)
{
	if (!ConflictOn(World) || Amount <= 0 || Holder == Target) { return; }
	const FNpcRecord* H = World.FindNpc(Holder);
	const FNpcRecord* T = World.FindNpc(Target);
	if (!H || !T || !IsSimulatedNpc(*H) || !IsBelievedAlive(World, *T)) { return; }
	if (H->GetAgeYears(World.Now) < CflAdult || T->GetAgeYears(World.Now) < CflAdult || CflSpouses(World, *H, *T)) { return; }
	++World.ConflictStats.Raised[(int32)Cause];
	const int32 At = CflLower(World, Holder, Target);
	if (!World.Grievances.IsValidIndex(At) || World.Grievances[At].Holder != Holder || World.Grievances[At].Target != Target)
	{
		FSimGrievance G;
		G.Holder = Holder;
		G.Target = Target;
		G.LastDay = CflToday(World);
		G.Force = (int16)FMath::Min(Amount, CflOne);
		G.CauseBits = (uint8)Cause;
		World.Grievances.Insert(G, At);
		return;
	}
	FSimGrievance& G = World.Grievances[At];
	if (Amount > G.Force || (G.Cause() == EGrievanceCause::Envy && Cause != EGrievanceCause::Envy)) { G.Clear(GrievanceBit::CauseMask); G.Set((uint8)Cause); }
	G.Force = (int16)FMath::Min(CflOne, G.Force + Amount);
}

int32 EnvyFrom(int32 Theirs, int32 Mine, int32 Ambition, int32 Loyalty, int32 Opinion)
{
	const int64 Gap = FMath::Clamp<int64>(((int64)Theirs - Mine) * CflOne / FMath::Max(1, Mine), 0, CflOne);
	return (int32)FMath::Clamp<int64>(Gap * (CflOne + 3 * Ambition - 2 * Loyalty) / CflOne * (CflOne - 5 * FMath::Max(0, Opinion)) / CflOne, 0, CflOne);
}

bool EnvySpurs(const int8* P, int32 Bias)
{
	const int32 Spur = SimUtility::PersonalityWeight(P[(int32)EPersonalityAxis::Ambition]) + SimUtility::PersonalityWeight(P[(int32)EPersonalityAxis::Discipline]);
	const int32 Sour = SimUtility::PersonalityWeight(P[(int32)EPersonalityAxis::Aggressiveness]) + SimUtility::PersonalityWeight((int8)-P[(int32)EPersonalityAxis::Honesty]);
	return Spur + Bias >= Sour;
}

int32 EnvyZealPerMille(const FSimWorld& World, const int8* P, int32 EnvyLevel)
{
	if (EnvyLevel <= 0 || !ConflictOn(World) || !EnvySpurs(P, World.Conflict.SpurBias)) { return CflOne; }
	return CflOne + World.Conflict.SpurWorkPerMille * EnvyLevel / CflOne;
}

FSimConflictChoice WeighConflict(const FSimWorld& World, const FSimGrievance& G)
{
	const FConflictRules& C = World.Conflict;
	FSimConflictChoice Out;
	Out.Holder = G.Holder;
	Out.Target = G.Target;
	Out.Day = CflToday(World);
	Out.Force = G.Force;
	const FNpcRecord* H = World.FindNpc(G.Holder);
	const FNpcRecord* T = World.FindNpc(G.Target);
	if (!H || !T || G.Force < C.StageForce[1]) { return Out; }

	const int32 Aggressive = CflAxis(World, *H, EPersonalityAxis::Aggressiveness), Sociable = CflAxis(World, *H, EPersonalityAxis::Sociability);
	const int32 Opinion = GetOpinion(World, G.Holder, G.Target, World.Now);
	Out.Mediate = 120 + G.Force / 5 + CflAxis(World, *H, EPersonalityAxis::Loyalty) + Sociable - Aggressive;
	Out.Avoid = 150 + G.Force / 6 - CflAxis(World, *H, EPersonalityAxis::Courage) - Sociable - Opinion / 2;
	Out.Nothing = 150 + CflAxis(World, *H, EPersonalityAxis::Discipline) + Opinion;

	// La plus haute etape a laquelle il peut penser : la suivante s'il a essaye celle d'avant il y a un mois, toutes apres un choc.
	Out.bShock = G.Cause() != EGrievanceCause::Envy && CflShock(World, *H, G.Target) >= C.ShockForce;
	int32 Stage = G.Stage;
	if (Out.bShock) { while (Stage < 5 && G.Force >= C.StageForce[Stage + 1]) { ++Stage; } }
	else if (Stage < 5 && G.Force >= C.StageForce[Stage + 1] && (Stage == 0 || Out.Day - G.LastDay >= C.StageWaitDays)) { ++Stage; }
	if (Stage == 5 && G.Cause() == EGrievanceCause::Envy) { Stage = 4; }    // pour tuer, il faut autre chose qu'une envie
	Stage = FMath::Min(Stage, C.MaxStage);
	if (T->Identity.Kind != ENpcKind::Npc) { Stage = FMath::Min(Stage, 1); }   // phase 9C : aucun combat contre un joueur avant le vrai systeme ; il medit, et il porte plainte

	const FNpcRecord* Friend = CflFriend(World, *H, G.Target);
	const int32 FriendCalm = Friend && CflAxis(World, *Friend, EPersonalityAxis::Aggressiveness) < C.FriendAggressive ? 300 * TrustPerMille(World, G.Holder, Friend->Identity.Id) / CflOne : 0;
	const int32 Virtue = ValueAt(World, *H, ESimValue::Honour) + ValueAt(World, *H, ESimValue::Faith);
	const int32 Children = FMath::Min(C.DependantMax, C.DependantWeight * CflDependants(World, *H));
	const int32 Best = FMath::Max3(Out.Mediate, Out.Avoid, Out.Nothing);
	const int32 Bar = FMath::Max(0, Best) * (CflOne + World.Mind.SwitchMargin) / CflOne;

	// L'etape nouvelle d'abord ; s'il la refuse, refaire la derniere.
	for (int32 S = Stage; S >= FMath::Max(1, (int32)G.Stage); --S)
	{
		Out.Tried = (EConflictAct)S;
		Out.Gain = G.Cause() == EGrievanceCause::Land && S >= 2 ? FMath::Clamp(3 * ValueAt(World, *H, ESimValue::Money), 0, C.LandGainMax) : 0;
		Out.Attraction = G.Force * SimUtility::PersonalityWeight((int8)Aggressive) / CflOne + Out.Gain;
		Out.Morale = C.StageGravity[S] * Virtue / 200 + (S >= 4 ? TabooCost(World, *H, ETaboo::StrikeFirst) : 0);   // phase 11A
		// Medire n'est puni par personne : ni peur, ni souci des siens.
		Out.Fear = S >= 2 ? BelievedPunishment(World, *H, C.FearOfPunishment) * C.StageRisk[S] / CflOne : 0;
		Out.Dependants = S >= 2 ? Children : 0;
		Out.Calm = FriendCalm * S / 5;
		const EViolenceKind Kind = S == 5 ? EViolenceKind::Kill : S == 4 ? EViolenceKind::Assault : EViolenceKind::Threat;
		if (Out.Attraction - Out.Morale - Out.Fear - Out.Dependants - Out.Calm > Bar && (S < 2 || IsAllowedTarget(World, G.Holder, G.Target, Kind)))
		{
			Out.Act = (EConflictAct)S;
			return Out;
		}
	}
	Out.Act = Best == Out.Nothing ? EConflictAct::None : Best == Out.Avoid ? EConflictAct::Avoid : EConflictAct::Mediate;
	return Out;
}

void ConflictVillageDay(FSimWorld& World)
{
	if (!ConflictOn(World) || SimCalendar::ToDate(World.Now).DayOfMonth != 1) { return; }
	const FConflictRules& C = World.Conflict;
	CflEnvy(World);
	for (FSimGrievance& G : World.Grievances)
	{
		const int32 Fade = G.Has(GrievanceBit::Avoids) ? C.FadeAvoidPerMille : C.FadePerMille;
		G.Force = (int16)FMath::Max(0, G.Force - FMath::Max(1, G.Force * Fade / CflOne));
	}
	World.Grievances.RemoveAll([&World, &C](const FSimGrievance& G)
	{
		const FNpcRecord* H = World.FindNpc(G.Holder);
		const FNpcRecord* T = World.FindNpc(G.Target);
		return G.Force < C.ForgetBelow || !H || !T || !IsSimulatedNpc(*H) || !IsBelievedAlive(World, *T) || (T->Identity.Kind == ENpcKind::Npc && !T->State.bPresent) || CflSpouses(World, *H, *T);   // parti au loin : la distance a eu raison du grief
	});
	// Un acte peut faire naitre d'autres griefs : on parcourt une copie des paires, jamais des positions.
	TArray<uint64> Keys;
	for (const FSimGrievance& G : World.Grievances) { if (G.Force >= C.StageForce[1]) { Keys.Add(CflKey(G)); } }
	for (const uint64 Key : Keys)
	{
		const int32 At = CflLowerKey(World, Key);
		if (World.Grievances.IsValidIndex(At) && CflKey(World.Grievances[At]) == Key) { CflDecide(World, At); }
	}
}

void ConflictOnEncounter(FSimWorld& World, FNpcId A, FNpcId B, FLocationId Where)
{
	if (!ConflictOn(World) || TavernBlows(World, A, B, Where) || World.Grievances.Num() == 0) { return; }
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const FNpcId Holder = Side == 0 ? A : B, Target = Side == 0 ? B : A;
		const int32 At = CflLower(World, Holder, Target);
		if (!World.Grievances.IsValidIndex(At) || World.Grievances[At].Holder != Holder || World.Grievances[At].Target != Target) { continue; }
		FSimGrievance& G = World.Grievances[At];
		if (!G.Has(GrievanceBit::Pending)) { continue; }
		const int32 Act = FMath::Min(5, (int32)G.Stage + (G.Has(GrievanceBit::Next) ? 1 : 0));
		if (Act == (int32)EConflictAct::Assault)                  // devant tout le monde ou non : la colere ne choisit pas
		{
			G.Clear(GrievanceBit::Pending);
			G.Stage = FMath::Max<uint8>(G.Stage, 4);
			G.LastDay = CflToday(World);
			++World.ConflictStats.Acts[(int32)EConflictAct::Assault];
			TabooBroken(World, Holder, ETaboo::StrikeFirst);    // phase 11A
			ExecuteBrawl(World, Holder, Target, Where);         // G n'est plus valide apres
			return;
		}
		if (Act != (int32)EConflictAct::Threaten || !CflAlone(World, A, B, Where)) { continue; }   // pas devant tout le monde : une autre fois
		G.Clear(GrievanceBit::Pending);
		if (!IsAllowedTarget(World, Holder, Target, EViolenceKind::Threat)) { ++World.ConflictStats.Refused; continue; }
		G.Stage = FMath::Max<uint8>(G.Stage, 2);
		G.LastDay = CflToday(World);
		++World.ConflictStats.Acts[(int32)EConflictAct::Threaten];
		CflThreaten(World, At);
		return;
	}
}

void ConflictOnLandLost(FSimWorld& World, FNpcId Loser, FNpcId Winner)
{
	if (!ConflictOn(World) || !Loser.IsValid() || !Winner.IsValid()) { return; }
	AddFeeling(World, Loser, EEmotion::Envy, World.Conflict.EnvyLoss, EFeelingCause::Envied, Winner.Value);
	AddGrievance(World, Loser, Winner, EGrievanceCause::Land, World.Conflict.LandForce);
}

void ConflictOnRival(FSimWorld& World, FNpcId Betrayed, FNpcId Rival)
{
	AddGrievance(World, Betrayed, Rival, EGrievanceCause::Love, World.Conflict.LoveForce);
}

void ConflictOnMarriage(FSimWorld& World, FNpcId A, FNpcId B)
{
	if (!ConflictOn(World)) { return; }
	// Quelqu'un pleure encore l'un des maries : l'autre est son rival.
	struct FRival { FNpcId Who, Rival; };
	TArray<FRival, TInlineAllocator<4>> Rivals;
	for (const FSimMoodRecord& M : World.Moods)
	{
		if (M.Npc == A || M.Npc == B) { continue; }
		for (const FSimFeeling& F : M.Slots)
		{
			if (F.Peak == 0 || F.Cause != EFeelingCause::LoveLost || (F.CauseId != A.Value && F.CauseId != B.Value)) { continue; }
			Rivals.Add({ M.Npc, F.CauseId == A.Value ? B : A });
			break;
		}
	}
	for (const FRival& R : Rivals)
	{
		AddFeeling(World, R.Who, EEmotion::Envy, World.Conflict.EnvyLoss, EFeelingCause::Envied, R.Rival.Value);
		AddGrievance(World, R.Who, R.Rival, EGrievanceCause::Love, World.Conflict.LoveForce);
	}
}

void ConflictOnInheritance(FSimWorld& World, FNpcId Loser, FNpcId Winner)
{
	if (!ConflictOn(World)) { return; }
	AddFeeling(World, Loser, EEmotion::Envy, World.Conflict.EnvyLoss, EFeelingCause::Envied, Winner.Value);
	AddGrievance(World, Loser, Winner, EGrievanceCause::Inheritance, World.Conflict.LandForce);
}

int32 ConflictPlacePerMille(const FSimWorld& World, FNpcId Id, FLocationId Where)
{
	if (World.Grievances.Num() == 0 || !Where.IsValid() || !ConflictOn(World)) { return CflOne; }
	for (int32 i = CflFirstOf(World, Id); i < World.Grievances.Num() && World.Grievances[i].Holder == Id; ++i)
	{
		if (!World.Grievances[i].Has(GrievanceBit::Avoids)) { continue; }
		const FNpcRecord* T = World.FindNpc(World.Grievances[i].Target);
		if (T && T->State.bAlive && T->State.Activity.Location == Where) { return World.Conflict.AvoidPlacePerMille; }
	}
	return CflOne;
}

bool ValidateConflicts(const FSimWorld& World, FString& OutError)
{
	for (int32 i = 0; i < World.Grievances.Num(); ++i)
	{
		const FSimGrievance& G = World.Grievances[i];
		if ((i > 0 && CflKey(World.Grievances[i - 1]) >= CflKey(G)) || G.Force < 0 || G.Force > CflOne || G.Stage > 5 || G.Holder == G.Target
			|| !World.FindNpc(G.Holder) || !World.FindNpc(G.Target) || G.Cause() == EGrievanceCause::None || (int32)G.Cause() >= (int32)EGrievanceCause::Count)
		{
			OutError = FString::Printf(TEXT("Griefs : ligne %d fausse (%u envers %u, force %d, etape %d)"), i, G.Holder.Value, G.Target.Value, (int32)G.Force, (int32)G.Stage);
			return false;
		}
	}
	return true;
}

const TCHAR* GrievanceCauseName(EGrievanceCause Cause)
{
	static const TCHAR* Names[] = { TEXT("rien"), TEXT("envie"), TEXT("terre perdue"), TEXT("vol"), TEXT("rival en amour"), TEXT("coups"), TEXT("sabotage"),
		TEXT("proche tue"), TEXT("menace"), TEXT("heritage"), TEXT("commande"), TEXT("tromperie") };
	static_assert(UE_ARRAY_COUNT(Names) == (int32)EGrievanceCause::Count, "un nom par cause");
	return (int32)Cause < (int32)EGrievanceCause::Count ? Names[(int32)Cause] : TEXT("?");
}

const TCHAR* ConflictActName(EConflictAct Act)
{
	static const TCHAR* Names[] = { TEXT("ne rien faire"), TEXT("medire"), TEXT("menacer"), TEXT("saboter"), TEXT("agresser"), TEXT("tuer"), TEXT("chercher un mediateur"), TEXT("eviter") };
	static_assert(UE_ARRAY_COUNT(Names) == (int32)EConflictAct::Count, "un nom par acte");
	return (int32)Act < (int32)EConflictAct::Count ? Names[(int32)Act] : TEXT("?");
}

FString DescribeConflicts(const FSimWorld& World)
{
	const FConflictStats& S = World.ConflictStats;
	if (!World.Conflict.bEnabled) { return TEXT("Conflits : coupes"); }
	int32 ByStage[6] = {};
	for (const FSimGrievance& G : World.Grievances) { ++ByStage[FMath::Min<int32>(G.Stage, 5)]; }
	FString Text = FString::Printf(TEXT("Conflits : %d griefs (16 octets chacun), etapes 0 a 5 : %d %d %d %d %d %d ; envies : %lld, dont %lld en elan (%d pour cent) et %lld aigries, soit %d personnes en elan et %d aigries\n  Griefs nes de :"),
		World.Grievances.Num(), ByStage[0], ByStage[1], ByStage[2], ByStage[3], ByStage[4], ByStage[5], (long long)S.EnvyRaised, (long long)S.EnvySpur,
		(int32)(S.EnvyRaised > 0 ? S.EnvySpur * 100 / S.EnvyRaised : 0), (long long)S.EnvySour, S.SpurPeople.Num(), S.SourPeople.Num());
	for (int32 c = 1; c < (int32)EGrievanceCause::Count; ++c) { if (S.Raised[c] > 0) { Text += FString::Printf(TEXT(" %s %lld ;"), GrievanceCauseName((EGrievanceCause)c), (long long)S.Raised[c]); } }
	Text += TEXT("\n  Actes :");
	for (int32 a = 1; a < (int32)EConflictAct::Count; ++a) { Text += FString::Printf(TEXT(" %s %lld ;"), ConflictActName((EConflictAct)a), (long long)S.Acts[a]); }
	Text += FString::Printf(TEXT("\n  Calmes par un ami %lld, attises %lld ; mediations reussies %lld, refusees %lld ; menaces : cede %lld, repond %lld, ignore %lld ; occasions manquees %lld ; interdits %lld"),
		(long long)S.Calmed, (long long)S.Stirred, (long long)S.Mediated, (long long)S.MediationFailed, (long long)S.ThreatYield, (long long)S.ThreatReply,
		(long long)S.ThreatIgnored, (long long)S.Lost, (long long)S.Refused);
	return Text;
}

FString FormatConflictSheet(const FSimWorld& World, FNpcId Id)
{
	const FNpcRecord* R = World.FindNpc(Id);
	if (!R) { return FString(); }
	int8 P[(int32)EPersonalityAxis::Count];
	for (int32 a = 0; a < (int32)EPersonalityAxis::Count; ++a) { P[a] = (int8)CflAxis(World, *R, (EPersonalityAxis)a); }
	FString Text = FString::Printf(TEXT("  Conflits : envie %d, qui %s ; griefs :"), EmotionLevel(World, *R, EEmotion::Envy), EnvySpurs(P, World.Conflict.SpurBias) ? TEXT("le fait travailler") : TEXT("l'aigrit"));
	bool bAny = false;
	for (int32 i = CflFirstOf(World, Id); i < World.Grievances.Num() && World.Grievances[i].Holder == Id; ++i)
	{
		const FSimGrievance& G = World.Grievances[i];
		bAny = true;
		Text += FString::Printf(TEXT("\n    envers %u : force %d (%s), etape %d%s%s"), G.Target.Value, (int32)G.Force, GrievanceCauseName(G.Cause()), (int32)G.Stage,
			G.Has(GrievanceBit::Avoids) ? TEXT(", il l'evite") : TEXT(""), G.Has(GrievanceBit::Pending) ? TEXT(", il attend l'occasion") : TEXT(""));
		const FSimConflictChoice C = WeighConflict(World, G);
		if (C.Tried != EConflictAct::None)
		{
			Text += FString::Printf(TEXT("\n      %s : attrait %d (gain %d) contre morale %d, peine crainte %d, enfants %d, proches %d ; mediateur %d, eviter %d, rien %d => %s"),
				ConflictActName(C.Tried), C.Attraction, C.Gain, C.Morale, C.Fear, C.Dependants, C.Calm, C.Mediate, C.Avoid, C.Nothing, ConflictActName(C.Act));
		}
	}
	return bAny ? Text : Text + TEXT(" aucun");
}

FArchive& operator<<(FArchive& Ar, FSimGrievance& G)
{
	Ar << G.Holder; Ar << G.Target; Ar << G.LastDay; Ar << G.Force; Ar << G.Stage; Ar << G.CauseBits;
	return Ar;
}
