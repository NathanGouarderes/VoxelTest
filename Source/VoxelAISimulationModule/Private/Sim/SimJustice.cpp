#include "Sim/SimJustice.h"
#include "Sim/SimWorld.h"
#include "Sim/SimBond.h"
#include "Sim/SimConflict.h"
#include "Sim/SimDailyLife.h"
#include "Sim/SimEconomy.h"
#include "Sim/SimEmotion.h"
#include "Sim/SimInjury.h"
#include "Sim/SimPlaces.h"
#include "Sim/SimPlot.h"
#include "Sim/SimSocial.h"
#include "Sim/SimTalk.h"
#include "Random/SimSeed.h"

// Phase 9B : la justice. Noms prefixes "Jst". Ce fichier n'inclut PAS la verite des crimes.
namespace
{
	constexpr int32 JstAdult = 16;

	int32 JstToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }

	int32 JstDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
	{
		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Justice), 500 + Use);
		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(SimSeed::Combine(Key, A), B), (uint64)JstToday(World)));
		return (int32)Rng.RangeInt(0, FMath::Max(0, Max));
	}

	const FNpcRecord* JstLive(const FSimWorld& World, FNpcId Id)
	{
		const FNpcRecord* R = World.FindNpc(Id);
		return R && IsSimulatedNpc(*R) ? R : nullptr;
	}

	bool JstAdultLive(const FSimWorld& World, FNpcId Id)
	{
		const FNpcRecord* R = JstLive(World, Id);
		return R && R->GetAgeYears(World.Now) >= JstAdult;
	}

	// Phase 9C : un joueur peut etre soupconne et juge, meme deconnecte. Il n'est jamais interroge ni enferme.
	bool JstPlayer(const FSimWorld& World, FNpcId Id)
	{
		const FNpcRecord* R = PlayersOn(World) ? World.FindNpc(Id) : nullptr;
		return R && R->State.bAlive && R->Identity.Kind == ENpcKind::PlayerCharacter;
	}
	bool JstAccusable(const FSimWorld& World, FNpcId Id) { return JstAdultLive(World, Id) || JstPlayer(World, Id); }

	FSimCase* JstCase(FSimWorld& World, uint32 Id) { return World.Cases.FindByPredicate([Id](const FSimCase& C) { return C.Id == Id; }); }

	int32 JstNoteOf(const FSimWorld& World, const FNpcRecord& R)
	{
		return 2 * PersonalityAt(World, R, EPersonalityAxis::Discipline) + PersonalityAt(World, R, EPersonalityAxis::Courage) + 2 * ValueAt(World, R, ESimValue::Honour);
	}

	bool JstKin(const FNpcRecord& A, const FNpcRecord& B)
	{
		return A.State.Home == B.State.Home || A.State.Spouse == B.Identity.Id || A.Identity.Mother == B.Identity.Id || A.Identity.Father == B.Identity.Id
			|| B.Identity.Mother == A.Identity.Id || B.Identity.Father == A.Identity.Id || (A.Identity.Mother.IsValid() && A.Identity.Mother == B.Identity.Mother);
	}

	void JstDeposit(FSimWorld& World, FSimCase& C, FNpcId By, FNpcId Against, EDepositionKind Kind, int32 Weight)
	{
		FSimDeposition D;
		D.By = By;
		D.Against = Against;
		D.Day = JstToday(World);
		D.Kind = (uint8)Kind;
		D.Weight = (int16)FMath::Clamp(Weight, -30000, 30000);
		C.Deposits.Add(D);
	}

	// Ajoute du poids a un suspect. Un septieme remplace le plus faible. Un moins de 16 ans n'est jamais accuse.
	FSimSuspect* JstSuspect(FSimWorld& World, FSimCase& C, FNpcId Npc, int32 Weight)
	{
		if (!JstAccusable(World, Npc) || Npc == C.Victim) { return nullptr; }
		int32 At = C.Suspects.IndexOfByPredicate([Npc](const FSimSuspect& S) { return S.Npc == Npc; });
		if (At == INDEX_NONE)
		{
			if (C.Suspects.Num() >= World.Justice.MaxSuspects)
			{
				int32 Weakest = 0;
				for (int32 k = 1; k < C.Suspects.Num(); ++k) { if (C.Suspects[k].Weight < C.Suspects[Weakest].Weight) { Weakest = k; } }
				if (C.Suspects[Weakest].Weight >= Weight) { return nullptr; }
				C.Suspects.RemoveAt(Weakest);
			}
			FSimSuspect S;
			S.Npc = Npc;
			At = C.Suspects.Add(S);
		}
		C.Suspects[At].Weight += Weight;
		return &C.Suspects[At];
	}

	void JstDirect(FSimWorld& World, FSimCase& C, FNpcId By, FNpcId Against, int32 Trust)
	{
		const int32 Weight = World.Justice.WeightDirect * Trust / 1000;
		JstDeposit(World, C, By, Against, EDepositionKind::Direct, Weight);
		if (FSimSuspect* X = JstSuspect(World, C, Against, Weight)) { X->Direct = (uint8)FMath::Min(250, X->Direct + 1); }
	}

	void JstAskLater(FSimCase& C, FNpcId Who)
	{
		if (Who.IsValid() && !C.Asked.Contains(Who) && !C.ToAsk.Contains(Who) && C.ToAsk.Num() < 60) { C.ToAsk.Add(Who); }
	}

	// Un habitant devant le prevot. Il ne donne que ce qui est dans SON carnet ; ou il se tait ; ou il ment.
	void JstAsk(FSimWorld& World, FSimCase& C, FNpcId Who, FNpcId Provost)
	{
		const FJusticeRules& J = World.Justice;
		FJusticeStats& S = World.JusticeStats;
		C.Asked.Add(Who);
		const FNpcRecord* R = JstLive(World, Who);
		const FNpcRecord* Victim = World.FindNpc(C.Victim);
		if (!R || !Victim || R->GetAgeYears(World.Now) < JstAdult) { return; }
		++S.Asked;
		const int32 Trust = FMath::Clamp(TrustPerMille(World, Provost, Who) + (GetOpinion(World, Provost, Who, World.Now) > 40 ? 100 : 0), 200, 1000);
		const int32 Honour = ValueAt(World, *R, ESimValue::Honour), Faith = ValueAt(World, *R, ESimValue::Faith);

		// Accuser a tort, expres : rare, et contre quelqu'un qu'il hait. Le prevot croit entendre un temoin.
		if (Honour <= J.LieHonour)
		{
			for (const FSimGrievance& G : World.Grievances)
			{
				if (G.Holder != Who || G.Force < J.LieForce || !JstAdultLive(World, G.Target) || G.Target == C.Victim || JstDraw(World, 1, Who.Value, C.Id) >= J.LiePerMille * (1000 - FMath::Min(900, TabooCost(World, *R, ETaboo::FalseWitness))) / 1000) { continue; }
				++S.Lies;
				TabooBroken(World, Who, ETaboo::FalseWitness);
				JstDirect(World, C, Who, G.Target, Trust);
				return;
			}
		}

		const int32 At = (int32)(R - World.Population.GetData());
		if (!World.Facts.IsValidIndex(At)) { return; }
		for (const FSimFact& F : World.Facts[At])
		{
			if (F.Object != C.Victim.Value || F.Subject == Who) { continue; }
			const bool bAct = (F.Type == C.Fact || (C.Fact == EFactType::Killed && F.Type == EFactType::Struck)) && FMath::Abs(FactDay(*R, F) - C.EventDay) <= 2;
			const bool bOld = !bAct && (F.Type == EFactType::Threatened || F.Type == EFactType::Struck || F.Type == EFactType::Stole);
			const bool bDirect = bAct && F.Source == Who && F.Relays() == 0;
			const FNpcRecord* Named = JstAccusable(World, F.Subject) ? World.FindNpc(F.Subject) : nullptr;
			if ((!bAct && !bOld) || !Named || (!bDirect && F.Certainty() < J.HearsayFrom)) { continue; }

			// Parler ou se taire : honneur, foi, confiance dans le prevot ; contre le lien avec le coupable, et la peur de lui.
			const bool bNamedKin = JstKin(*R, *Named);
			const bool bFriend = GetOpinion(World, Who, F.Subject, World.Now) >= 40;   // phase 11A
			const int32 Speak = 500 + 3 * Honour + 2 * Faith + 2 * GetOpinion(World, Who, Provost, World.Now) + (JstKin(*R, *Victim) ? 400 : 0);
			const int32 Silence = 300 + 4 * FMath::Max(0, GetOpinion(World, Who, F.Subject, World.Now)) + (bNamedKin ? 600 : 0)
				+ 2 * FMath::Max(0, PersonalityAt(World, *Named, EPersonalityAxis::Aggressiveness)) - 2 * PersonalityAt(World, *R, EPersonalityAxis::Courage)
				+ (bFriend ? TabooCost(World, *R, ETaboo::InformOnFriend) : 0);
			if (Silence > Speak)
			{
				++S.Silent;
				// Se taire peut rapporter.
				if (bDirect && Honour <= 20 && !bNamedKin && ValueAt(World, *R, ESimValue::Money) >= 60 && JstDraw(World, 2, Who.Value, F.Subject.Value) < J.BlackmailPerMille
					&& !World.Blackmails.ContainsByPredicate([&](const FSimBlackmail& B) { return B.By == Who && B.Payer == F.Subject; }))
				{
					World.Blackmails.Add({ Who, F.Subject, JstToday(World) + 1, JstToday(World) + 1 + 30 * J.BlackmailMonths });
					++S.Blackmails;
				}
				continue;
			}
			if (bFriend) { TabooBroken(World, Who, ETaboo::InformOnFriend); }
			if (bDirect) { JstDirect(World, C, Who, F.Subject, Trust); }
			else if (bAct)
			{
				JstDeposit(World, C, Who, F.Subject, EDepositionKind::Hearsay, J.WeightHearsay * Trust / 1000);
				JstSuspect(World, C, F.Subject, J.WeightHearsay * Trust / 1000);
				JstAskLater(C, F.Source);                         // « qui te l'a dit ? » : on remonte la rumeur
			}
			else if (!C.Deposits.ContainsByPredicate([&F](const FSimDeposition& D) { return D.Kind == (uint8)EDepositionKind::KnownConflict && D.Against == F.Subject; }))
			{
				JstDeposit(World, C, Who, F.Subject, EDepositionKind::KnownConflict, J.WeightConflict);
				JstSuspect(World, C, F.Subject, J.WeightConflict);
			}
		}
	}

	// Les indices contre ce que le prevot VOIT d'un suspect.
	void JstCompareClues(FSimWorld& World, FSimCase& C, FNpcId Provost)
	{
		for (FSimSuspect& X : C.Suspects)
		{
			const FNpcRecord* R = JstLive(World, X.Npc);
			if (!R) { continue; }
			X.Clues = 0;
			for (const FSimClue& K : C.Clues)
			{
				int32 W = 0;                                      // une plaie seule n'accuse personne : tout le monde a un couteau
				if (K.Kind == (uint8)EClueKind::Footprint) { W = FootprintClass(World, *R) == K.Value ? (K.Value >= 16 ? 150 : 50) : -50; }
				else if (K.Kind == (uint8)EClueKind::Cloth) { W = ClothColour(World, X.Npc) == K.Value ? 100 : -50; }
				if (W == 0) { continue; }
				X.Weight += W;
				X.Clues += W >= 100 ? 1 : 0;
				JstDeposit(World, C, Provost, X.Npc, EDepositionKind::Clue, W);
			}
			// Une plaie fraiche, sans explication.
			if (C.Fact == EFactType::Killed || C.Fact == EFactType::Struck)
			{
				for (const FSimInjury& I : World.Injuries)
				{
					if (I.Npc != X.Npc || FMath::Abs(I.StartMinute / (24 * 60) - C.EventDay) > 1) { continue; }
					X.Weight += 150;
					++X.Clues;
					JstDeposit(World, C, Provost, X.Npc, EDepositionKind::Clue, 150);
					break;
				}
			}
			// « Il etait a la maison. » Un proche le dit s'il l'aime, meme si c'est faux. Le prevot le croit a moitie.
			for (const FNpcRecord& O : World.Population)
			{
				if (O.State.Home != R->State.Home || O.Identity.Id == X.Npc || !IsSimulatedNpc(O) || O.GetAgeYears(World.Now) < JstAdult) { continue; }
				const bool bKnows = FindFact(World, O.Identity.Id, C.Fact, X.Npc, C.Victim.Value) != nullptr;
				if ((bKnows && ValueAt(World, O, ESimValue::Honour) > 50) || GetOpinion(World, O.Identity.Id, X.Npc, World.Now) < 0) { continue; }
				const int32 W = World.Justice.WeightAlibi * TrustPerMille(World, Provost, O.Identity.Id) / 2000;
				X.Weight += W;
				JstDeposit(World, C, O.Identity.Id, X.Npc, EDepositionKind::Alibi, W);
				break;
			}
		}
	}

	void JstHold(FSimWorld& World, FNpcId Npc, ESentence Kind, int32 Days, uint32 Case)
	{
		World.Sentences.RemoveAll([Npc](const FSimSentence& S) { return S.Npc == Npc; });
		FSimSentence S;
		S.Npc = Npc;
		S.Case = Case;
		S.SinceDay = JstToday(World);
		S.UntilDay = S.SinceDay + FMath::Clamp(Days, 1, 90);
		S.Kind = (uint8)Kind;
		World.Sentences.Add(S);
		const FNpcRecord* R = JstLive(World, Npc);
		if (!R || R->State.Activity.Type == ENpcActivity::None) { return; }
		InterruptActivity(World, Npc);
		R = World.FindNpc(Npc);
		if (R && R->State.Activity.Type == ENpcActivity::None) { BeginChosenActivity(World, Npc, HeldActivity(World, *R)); }
	}

	void JstRelease(FSimWorld& World, FNpcId Npc)
	{
		if (World.Sentences.RemoveAll([Npc](const FSimSentence& S) { return S.Npc == Npc; }) == 0) { return; }
		const FNpcRecord* R = JstLive(World, Npc);
		if (!R || R->State.Activity.Type != ENpcActivity::Held) { return; }   // il dort : il choisira au reveil
		InterruptActivity(World, Npc);
		R = World.FindNpc(Npc);
		if (!R || R->State.Activity.Type != ENpcActivity::None) { return; }
		FSimActivityChoice Home;
		Home.Location = R->State.Home;
		Home.DurationMinutes = 30;
		BeginChosenActivity(World, Npc, Home);
	}

	// Ceux qui l'apprennent tout de suite : la maison, les voisins, le plaignant, et la foule. Les autres par la rumeur.
	void JstProclaim(FSimWorld& World, const FSimCase& C, bool bCrowd)
	{
		const FNpcRecord* A = World.FindNpc(C.Accused);
		if (!A) { return; }
		TArray<FNpcId> Crowd;
		for (const FNpcRecord& R : World.Population)
		{
			if (Crowd.Num() >= World.Justice.CrowdMax) { break; }
			const FNpcId Id = R.Identity.Id;
			if (!IsSimulatedNpc(R) || Id == C.Accused || R.GetAgeYears(World.Now) < JstAdult) { continue; }   // aucun enfant n'est amene
			if (Id == C.Plaintiff || FamiliarityPerMille(World, Id, C.Accused) >= 1000 || (bCrowd && JstDraw(World, 3, Id.Value, C.Id) < 150)) { Crowd.Add(Id); }
		}
		for (const FNpcId Id : Crowd)
		{
			WitnessFact(World, Id, EFactType::JudgedGuilty, C.Accused, 0, 900);
			if (!bCrowd) { continue; }
			AddFeeling(World, Id, EEmotion::Fear, 150, EFeelingCause::Danger, 0);
			if (GetOpinion(World, Id, C.Accused, World.Now) > 20) { AddFeeling(World, Id, EEmotion::Grief, 200, EFeelingCause::Danger, 0); }
		}
	}

	void JstClose(FSimWorld& World, FSimCase& C, EVerdict Verdict)
	{
		C.Stage = (uint8)ECaseStage::Closed;
		C.Verdict = (uint8)Verdict;
		C.CloseDay = JstToday(World);
		if (Verdict == EVerdict::Guilty) { return; }
		(Verdict == EVerdict::Freed ? World.JusticeStats.Freed : World.JusticeStats.Unsolved) += 1;
		if (C.Accused.IsValid()) { JstRelease(World, C.Accused); }
		// La justice a echoue : la famille n'oublie pas celui qu'ELLE croit coupable.
		if (!C.Grave) { return; }
		if (C.Fact == EFactType::Killed && C.Accused.IsValid()) { BlameForDeath(World, C.Victim, C.Accused); }   // acquitte, mais pas a leurs yeux
		const FNpcRecord* V = World.FindNpc(C.Victim);
		for (FSimGrievance& G : World.Grievances)
		{
			const FNpcRecord* H = JstLive(World, G.Holder);
			if (V && H && C.Suspects.ContainsByPredicate([&G](const FSimSuspect& X) { return X.Npc == G.Target; }) && (G.Holder == C.Victim || JstKin(*H, *V))) { G.Force = (int16)FMath::Min(1000, G.Force + 200); }
		}
	}

	int64 JstPriceDays(const FSimWorld& World, int32 Days) { return (int64)Days * World.Economy.TownWagePerDay * PriceLevel(World) / 1000; }

	// Section 13 : 0 a 1000.
	int32 JstSeverity(const FSimWorld& World, const FSimCase& C, const FNpcRecord& Judge, const FNpcRecord& A)
	{
		int32 Mercy = A.State.HungryDays > 0 ? 300 : 0;
		for (const FNpcRecord& R : World.Population) { if (R.State.Home == A.State.Home && IsSimulatedNpc(R) && R.GetAgeYears(World.Now) < 14) { Mercy += 200; break; } }
		int32 Again = 0;
		for (const FSimCase& X : World.Cases) { Again += X.Id != C.Id && X.Accused == C.Accused && X.Verdict == (uint8)EVerdict::Guilty && !X.bOverturned ? 1 : 0; }
		int32 Severity = 500 + 2 * PersonalityAt(World, Judge, EPersonalityAxis::Discipline) - Mercy + 150 * Again
			- 2 * GetOpinion(World, Judge.Identity.Id, C.Accused, World.Now) + (GetOpinion(World, Judge.Identity.Id, C.Victim, World.Now) >= 40 ? 200 : 0);
		if (C.Grave)                                             // le seigneur ecoute quelques habitants
		{
			int32 Sum = 0, Heard = 0;
			for (const FSimOffice& O : World.Offices) { if (O.Npc != Judge.Identity.Id && O.Npc != C.Accused) { Sum -= GetOpinion(World, O.Npc, C.Accused, World.Now); ++Heard; } }
			Severity += Heard > 0 ? Sum / Heard : 0;
		}
		return FMath::Clamp(Severity, 0, 1000);
	}

	// La victime d'abord, la halle ensuite. Renvoie false s'il n'a rien : il ira au pilori.
	bool JstFine(FSimWorld& World, const FSimCase& C, int64 Amount)
	{
		const FNpcRecord* A = World.FindNpc(C.Accused);
		const FNpcRecord* V = World.FindNpc(C.Victim);
		FSimLocation* From = A ? SimStock::Find(World, A->State.Home) : nullptr;
		FSimLocation* To = V ? SimStock::Find(World, V->State.Home) : nullptr;
		FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
		if (!From || From->Money <= 0) { return false; }
		Amount = FMath::Min(Amount, From->Money);
		World.JusticeStats.FinesPaid += Amount;
		const int64 Back = To && To != From ? FMath::Min<int64>(Amount, C.Value) : 0;
		if (Back > 0) { PayMoney(*From, *To, Back); }
		if (Hall && Hall != From && Amount > Back) { PayMoney(*From, *Hall, Amount - Back); }
		return true;
	}

	void JstExecute(FSimWorld& World, uint32 CaseId, int32 Days);

	void JstSentence(FSimWorld& World, uint32 CaseId)
	{
		FSimCase* C = JstCase(World, CaseId);
		const FNpcRecord* A = C ? JstLive(World, C->Accused) : nullptr;
		if (!C) { return; }
		if (JstPlayer(World, C->Accused))                        // phase 9C : il est somme, et il choisira
		{
			++World.JusticeStats.Guilty;
			JstClose(World, *C, EVerdict::Guilty);
			C->Sentence = (uint8)(C->Fact == EFactType::Killed ? ESentence::Banish : ESentence::Fine);
			JstProclaim(World, *C, false);
			SummonPlayer(World, C->Accused, *C);
			return;
		}
		if (!A) { JstClose(World, *C, EVerdict::Unsolved); return; }
		FJusticeStats& S = World.JusticeStats;
		const FNpcRecord* Judge = JstLive(World, FindOffice(World, EOffice::Judge));
		const int32 Severity = Judge ? JstSeverity(World, *C, *Judge, *A) : 500;
		const bool bHungry = A->State.HungryDays > 0;
		ESentence Kind = ESentence::Fine;
		int32 Days = 0;
		switch (C->Fact)
		{
		case EFactType::Stole:
			Kind = bHungry && Severity < 500 ? ESentence::Restore : Severity < 600 ? ESentence::Fine : ESentence::Pillory;
			Days = 1 + Severity / 400;
			break;
		case EFactType::Cheated:                                // phase 10B : il rend, il paie, ou on l'expose avec sa balance
			Kind = Severity < 350 ? ESentence::Restore : Severity < 700 ? ESentence::Fine : ESentence::Pillory;
			Days = 1;
			break;
		case EFactType::Killed:
			Kind = Severity < 500 ? ESentence::Banish : ESentence::Death;
			break;
		case EFactType::SetFire:
			Kind = Severity < 500 ? ESentence::Jail : Severity < 850 ? ESentence::Banish : ESentence::Death;
			Days = 90;
			break;
		case EFactType::Heresy:                                 // phase 11B : la mort seulement pour qui a deja ete condamne deux fois
		{
			int32 Before = 0;
			for (const FSimCase& O : World.Cases) { Before += O.Fact == EFactType::Heresy && O.Accused == C->Accused && O.Verdict == (uint8)EVerdict::Guilty ? 1 : 0; }
			Kind = Before >= 2 && Severity >= 900 ? ESentence::Death : Severity < 350 ? ESentence::Warning : Severity < 600 ? ESentence::Penance : Severity < 850 ? ESentence::Fine : ESentence::Banish;
			World.RealmStats.HeresyWrong += IsHunted(World, *A) ? 0 : 1;
			break;
		}
		default:
			Kind = C->Grave || Severity >= 600 ? ESentence::Jail : ESentence::Fine;
			Days = C->Grave ? 90 : 30;
			break;
		}
		if ((Kind == ESentence::Jail || Kind == ESentence::Banish) && BondageAllowed(World)) { Kind = ESentence::Bondage; }   // phase 11C : la, et la seulement
		const FNpcId Accused = C->Accused;
		++S.Guilty;
		JstClose(World, *C, EVerdict::Guilty);
		if (Kind == ESentence::Restore || Kind == ESentence::Fine)
		{
			const int64 Fine = Kind == ESentence::Restore ? C->Value : C->Value + JstPriceDays(World, 10 + Severity / 50);
			// Phase 10B : pas un sou aujourd'hui. Un juge sans durete accepte une dette, au lieu du pilori.
			if (!JstFine(World, *C, Fine) && !(Severity < 600 && DebtFromFine(World, Accused, C->Victim, Fine))) { Kind = ESentence::Pillory; Days = 1; }
			else { JstRelease(World, Accused); }
		}
		C->Sentence = (uint8)Kind;
		++S.Sentences[C->Sentence];
		AddFeeling(World, Accused, EEmotion::Shame, Kind == ESentence::Pillory ? 700 : 350, EFeelingCause::Danger, 0);
		for (FSimGrievance& G : World.Grievances) { if ((G.Holder == C->Victim || G.Holder == C->Plaintiff) && G.Target == Accused) { G.Force = (int16)(G.Force * 6 / 10); } }   // il a obtenu quelque chose
		JstProclaim(World, *C, Kind == ESentence::Pillory || Kind == ESentence::Death);
		if (Kind == ESentence::Warning || Kind == ESentence::Penance) { JstRelease(World, Accused); return; }
		if (Kind != ESentence::Restore && Kind != ESentence::Fine && SeekAsylum(World, Accused, CaseId)) { return; }   // phase 11A
		JstExecute(World, CaseId, Days);
	}

	// La peine ecrite dans l'affaire. Days : pilori ou cachot.
	void JstExecute(FSimWorld& World, uint32 CaseId, int32 Days)
	{
		const FSimCase* C = JstCase(World, CaseId);
		if (!C || !JstLive(World, C->Accused)) { return; }
		const FNpcId Accused = C->Accused;
		ESentence Kind = (ESentence)C->Sentence;
		if (Kind == ESentence::Death && IsAllowedTarget(World, FindOffice(World, EOffice::Provost), Accused, EViolenceKind::Execute))
		{
			World.Sentences.RemoveAll([Accused](const FSimSentence& X) { return X.Npc == Accused; });
			KillNpc(World, Accused, EChronicleType::Execution);
			return;
		}
		if (Kind == ESentence::Bondage)                           // erreurs judiciaires comprises. Moins de seize ans : BindPerson refuse
		{
			if (BindPerson(World, Accused, World.Domain.Head, C->Grave ? EBondKind::Slave : EBondKind::Serf, EBondCause::Sentence)) { JstRelease(World, Accused); return; }
			Days = 30; Kind = ESentence::Jail;
		}
		if (Kind == ESentence::Banish && BanishNpc(World, Accused, C->Fact == EFactType::Killed)) { return; }
		if (Kind == ESentence::Death || Kind == ESentence::Banish) { Days = 90; Kind = ESentence::Jail; }   // hors-la-loi coupes : le cachot
		if (Kind == ESentence::Pillory || Kind == ESentence::Jail) { JstHold(World, Accused, Kind, Days, CaseId); }
	}

	// Il a cede : il dit oui, et parfois il donne un nom, au hasard de ses haines.
	void JstYield(FSimWorld& World, FSimCase& C)
	{
		C.Confessed = 1;
		JstDeposit(World, C, C.Accused, C.Accused, EDepositionKind::Confession, 0);
		if (!C.Grave || C.Means < 1 || JstDraw(World, 5, C.Id, C.Sessions) >= 300) { return; }
		const FSimGrievance* Worst = nullptr;
		for (const FSimGrievance& G : World.Grievances) { if (G.Holder == C.Accused && G.Target != C.Victim && JstAdultLive(World, G.Target) && (!Worst || G.Force > Worst->Force)) { Worst = &G; } }
		if (!Worst) { return; }
		JstDeposit(World, C, C.Accused, Worst->Target, EDepositionKind::NamedByAccused, World.Justice.WeightHearsay);
		JstSuspect(World, C, Worst->Target, World.Justice.WeightHearsay);
	}

	void JstPressure(FSimWorld& World, uint32 CaseId)
	{
		FSimCase* C = JstCase(World, CaseId);
		const FJusticeRules& J = World.Justice;
		FJusticeStats& S = World.JusticeStats;
		const int32 Today = JstToday(World);
		const FNpcRecord* A = JstLive(World, C->Accused);
		const FNpcRecord* Judge = JstLive(World, FindOffice(World, EOffice::Judge));
		if (!A || !Judge) { JstClose(World, *C, EVerdict::Unsolved); return; }

		if (C->Confessed == 1)                                   // le lendemain, hors de la salle : le repete-t-il ?
		{
			const int32 Recant = 350 + 3 * PersonalityAt(World, *A, EPersonalityAxis::Courage) - EmotionLevel(World, *A, EEmotion::Guilt) / 2;
			if (JstDraw(World, 6, C->Accused.Value, C->Id) >= Recant)
			{
				C->Confessed = 2;
				++S.ByConfession;
				JstSentence(World, CaseId);
				return;
			}
			++S.Recanted;
			C->Confessed = 0;
			JstDeposit(World, *C, C->Accused, C->Accused, EDepositionKind::Denial, 0);
			if (PersonalityAt(World, *Judge, EPersonalityAxis::Aggressiveness) < 0) { JstClose(World, *C, EVerdict::Freed); return; }
		}
		if (C->Sessions >= J.MaxSessions) { JstClose(World, *C, EVerdict::Freed); return; }

		// Le moyen : le juge choisit. Son honneur ou sa foi peut refuser la torture.
		int32 Means = FMath::Min<int32>(C->Sessions, 1);
		if (C->Sessions == 2 && C->Grave)
		{
			const int32 Hard = 200 + 2 * PersonalityAt(World, *Judge, EPersonalityAxis::Aggressiveness) + PersonalityAt(World, *Judge, EPersonalityAxis::Discipline);
			const int32 Soft = 2 * ValueAt(World, *Judge, ESimValue::Honour) + ValueAt(World, *Judge, ESimValue::Faith);
			if (Hard > Soft && IsAllowedTarget(World, Judge->Identity.Id, C->Accused, EViolenceKind::Torture)) { Means = 2; }
			else { ++S.TortureRefused; }
		}
		C->Means = (uint8)Means;
		++C->Sessions;
		++S.Sessions;
		AddFeeling(World, C->Accused, EEmotion::Fear, 150 + 150 * Means, EFeelingCause::Danger, 0);
		if (Means == 2)
		{
			++S.Tortures;
			AddInjury(World, C->Accused, JstDraw(World, 7, C->Id, 1, 1) ? EFightPart::Arm : EFightPart::Leg, JstDraw(World, 7, C->Id, 2) < 300 ? EWoundSeverity::Strong : EWoundSeverity::Light, EFightWeapon::Stick);
			if (JstDraw(World, 7, C->Id, 3) < J.TortureDeath)
			{
				++S.DiedInRoom;
				const FNpcId Dead = C->Accused;
				JstClose(World, *C, EVerdict::Unsolved);
				KillNpc(World, Dead, EChronicleType::Wounds);
				return;
			}
		}
		A = World.FindNpc(C->Accused);
		const FSimSentence* Held = FindHeld(World, C->Accused);
		const int32 Res = ResistanceOf(PersonalityAt(World, *A, EPersonalityAxis::Courage), PersonalityAt(World, *A, EPersonalityAxis::Discipline),
			EmotionLevel(World, *A, EEmotion::Fear), EmotionLevel(World, *A, EEmotion::Guilt), J.Pressure[Means], Held ? Today - Held->SinceDay : 0, J.JailDaySoftens);
		C->NextDay = Today + (Res < 0 ? 1 : 2);                  // un jour de repos entre deux seances
		if (Res < 0) { JstYield(World, *C); }
	}

	// Vieux, malade ou blesse : le proche le plus attache se bat pour lui.
	FNpcId JstChampion(const FSimWorld& World, FNpcId Id)
	{
		const FNpcRecord* R = JstLive(World, Id);
		if (!R) { return FNpcId(); }
		const int32 Age = R->GetAgeYears(World.Now);
		if (Age >= 18 && Age < 60 && !IsBedridden(World, Id)) { return Id; }
		FNpcId Best;
		int32 Most = 49;
		for (const FNpcRecord& O : World.Population)
		{
			const int32 Years = IsSimulatedNpc(O) ? O.GetAgeYears(World.Now) : 0;
			if (Years < 18 || Years > 50 || O.Identity.Id == Id || IsBedridden(World, O.Identity.Id) || FindHeld(World, O.Identity.Id)) { continue; }
			const int32 Likes = GetOpinion(World, O.Identity.Id, Id, World.Now);
			if (Likes > Most) { Most = Likes; Best = O.Identity.Id; }
		}
		return Best;
	}

	void JstDuel(FSimWorld& World, uint32 CaseId)
	{
		FSimCase* C = JstCase(World, CaseId);
		FJusticeStats& S = World.JusticeStats;
		const FNpcRecord* Accused = JstLive(World, C->Accused);
		const FNpcId A = JstChampion(World, C->Plaintiff), B = JstChampion(World, C->Accused);
		if (!Accused || !A.IsValid() || !B.IsValid() || A == B || !IsAllowedTarget(World, A, B, EViolenceKind::Assault)) { JstClose(World, *C, EVerdict::Freed); return; }
		// Section 12.4 : saboter l'arme de l'autre. L'inspection le voit une fois sur deux, et c'est perdu d'avance.
		const bool bCheat = ValueAt(World, *Accused, ESimValue::Honour) <= 20 && JstDraw(World, 8, CaseId, 0) < 200;
		const bool bCaught = bCheat && JstDraw(World, 8, CaseId, 1) < 500;
		S.Cheats += bCheat ? 1 : 0;
		bool bLost = true;
		if (!bCaught)
		{
			++S.Duels;
			const EFightEnd End = FightNow(World, A, B, C->Where, EFightIntent::Duel, bCheat ? EFightWeapon::Stick : EFightWeapon::Blade, EFightWeapon::Blade, false);
			bLost = End == EFightEnd::BFled || End == EFightEnd::BYielded || End == EFightEnd::BDown || End == EFightEnd::BDead;
		}
		C = JstCase(World, CaseId);
		if (bLost) { ++S.ByDuel; JstSentence(World, CaseId); return; }
		const FNpcId Winner = C->Accused, Loser = C->Plaintiff;
		JstClose(World, *C, EVerdict::Freed);                    // aux yeux de tous, il a dit vrai, et l'autre a menti
		if (!JstLive(World, Winner) || !JstLive(World, Loser)) { return; }
		WitnessFact(World, Winner, EFactType::FalseWitness, Loser, Winner.Value, 900);
		AddGrievance(World, Winner, Loser, EGrievanceCause::Threat, 400);
	}

	void JstDecide(FSimWorld& World, uint32 CaseId, FNpcId Provost)
	{
		FSimCase* C = JstCase(World, CaseId);
		const FJusticeRules& J = World.Justice;
		FJusticeStats& S = World.JusticeStats;
		JstCompareClues(World, *C, Provost);
		FSimSuspect* Best = nullptr;
		for (FSimSuspect& X : C->Suspects)
		{
			if (JstAccusable(World, X.Npc) && (!Best || X.Weight > Best->Weight || (X.Weight == Best->Weight && X.Npc.Value < Best->Npc.Value))) { Best = &X; }
		}
		if (!Best || Best->Weight <= 0) { JstClose(World, *C, EVerdict::Unsolved); return; }
		C->Accused = Best->Npc;

		// Un joueur : la meme preuve, rien d'autre. Ni salle, ni duel, ni argent sous la table.
		if (JstPlayer(World, C->Accused))
		{
			if (IsProven(Best->Direct, false)) { ++S.ByWitness; JstSentence(World, CaseId); } else { JstClose(World, *C, EVerdict::Unsolved); }
			return;
		}

		// Un pot-de-vin : il en a les moyens, et le prevot est de ceux qui prennent. Un temoin est « oublie ».
		const FNpcRecord* A = World.FindNpc(C->Accused);
		const FNpcRecord* P = JstLive(World, Provost);
		FSimLocation* From = SimStock::Find(World, A->State.Home);
		FSimLocation* To = P ? SimStock::Find(World, P->State.Home) : nullptr;
		const int64 Price = JstPriceDays(World, C->Grave ? 60 : 15);
		if (From && To && From != To && From->Money > 2 * Price && ValueAt(World, *A, ESimValue::Honour) <= 50 && ValueAt(World, *P, ESimValue::Honour) <= J.BribeHonour
			&& ValueAt(World, *P, ESimValue::Money) >= J.BribeMoney && JstDraw(World, 9, CaseId, C->Accused.Value) < J.BribePerMille)
		{
			PayMoney(*From, *To, Price);
			++S.Bribes;
			S.BribeMoney += Price;
			JstDeposit(World, *C, C->Accused, Provost, EDepositionKind::Bribe, 0);
			Best->Direct = Best->Direct > 0 ? Best->Direct - 1 : 0;
			Best->Clues = 0;
		}

		if (IsProven(Best->Direct, false)) { ++S.ByWitness; CheckPlayerWitnesses(World, CaseId); JstSentence(World, CaseId); return; }
		if (!IsHalfProof(Best->Direct, Best->Clues)) { JstClose(World, *C, EVerdict::Unsolved); return; }

		// Demi-preuve : le duel si l'affaire est grave et que les parties le veulent ; sinon, la salle.
		const bool bPair = JstAdultLive(World, C->Plaintiff) && C->Plaintiff != C->Accused && IsAllowedTarget(World, C->Plaintiff, C->Accused, EViolenceKind::Assault);
		const bool bDuel = C->Grave && bPair && JstDraw(World, 10, CaseId, C->Plaintiff.Value) < J.DuelPerMille;
		C->Stage = (uint8)(bDuel ? ECaseStage::Duel : ECaseStage::Pressure);
		C->NextDay = JstToday(World) + (bDuel ? 7 + JstDraw(World, 11, CaseId, 0, 7) : 1);
		if (C->Grave) { JstHold(World, C->Accused, ESentence::Custody, 20, CaseId); }
	}

	void JstInquiry(FSimWorld& World, uint32 CaseId, FNpcId Provost)
	{
		FSimCase* C = JstCase(World, CaseId);
		const FJusticeRules& J = World.Justice;
		if (!C->bSearched)
		{
			C->bSearched = 1;
			for (int32 k = 0; k < World.Clues.Num() && C->Clues.Num() < 4; ++k)
			{
				const FSimClue& K = World.Clues[k];
				if (FMath::Abs(K.Day - C->EventDay) > 1 || FMath::Max(FMath::Abs(K.Meters.X - C->Meters.X), FMath::Abs(K.Meters.Y - C->Meters.Y)) > 40) { continue; }
				if (JstDraw(World, 12, CaseId, (uint64)k, 99) < K.Strength) { C->Clues.Add(K); }
			}
		}
		for (int32 k = 0; k < J.AskPerDay && C->ToAsk.Num() > 0; ++k)
		{
			const FNpcId Who = C->ToAsk[0];
			C->ToAsk.RemoveAt(0);
			JstAsk(World, *C, Who, Provost);                      // le prevot compris : il peut avoir vu lui-meme
		}
		const bool bProof = C->Suspects.ContainsByPredicate([](const FSimSuspect& X) { return IsProven(X.Direct, false); });
		if (bProof || C->ToAsk.Num() == 0 || JstToday(World) - C->OpenDay >= J.InquiryDays) { JstDecide(World, CaseId, Provost); }
	}

	// Un aveu libre (phase 9A). Si un autre avait ete condamne, l'erreur est connue de tous.
	void JstHearConfessions(FSimWorld& World)
	{
		const TArray<FSimConfession> Said = World.Confessions;    // copie : une peine peut tuer
		for (const FSimConfession& X : Said)
		{
			FSimCase* C = World.Cases.FindByPredicate([&X](const FSimCase& K) { return K.Victim == X.Victim && K.Fact == EFactType::Killed; });
			if (!C || !JstAdultLive(World, X.Npc) || C->Confessed == 2) { continue; }
			if (C->Verdict == (uint8)EVerdict::Guilty && C->Accused != X.Npc)
			{
				C->bOverturned = 1;
				++World.JusticeStats.Overturned;
				const FNpcId Wrong = C->Accused, Judge = FindOffice(World, EOffice::Judge);
				JstRelease(World, Wrong);
				const FNpcRecord* W = World.FindNpc(Wrong);
				TArray<FNpcId> Kin;
				for (const FNpcRecord& R : World.Population) { if (W && Judge.IsValid() && IsSimulatedNpc(R) && R.Identity.Id != Wrong && R.Identity.Id != Judge && R.GetAgeYears(World.Now) >= JstAdult && JstKin(R, *W)) { Kin.Add(R.Identity.Id); } }
				for (const FNpcId K : Kin) { AddGrievance(World, K, Judge, W->State.bAlive ? EGrievanceCause::Threat : EGrievanceCause::KinKilled, W->State.bAlive ? 400 : 800); }
			}
			else if (C->Verdict == (uint8)EVerdict::Guilty) { continue; }
			C->Accused = X.Npc;
			C->Confessed = 2;
			JstDeposit(World, *C, X.Npc, X.Npc, EDepositionKind::Confession, 0);
			++World.JusticeStats.ByConfession;
			JstSentence(World, C->Id);
		}
	}

	void JstBlackmailDay(FSimWorld& World)
	{
		const int32 Today = JstToday(World);
		for (int32 k = World.Blackmails.Num() - 1; k >= 0; --k)
		{
			FSimBlackmail& B = World.Blackmails[k];
			const FNpcRecord* By = JstLive(World, B.By);
			const FNpcRecord* Payer = JstLive(World, B.Payer);
			if (!By || !Payer || Today >= B.UntilDay || By->State.Home == Payer->State.Home) { World.Blackmails.RemoveAt(k); continue; }
			if (Today < B.NextDay) { continue; }
			B.NextDay = Today + 30;
			FSimLocation* From = SimStock::Find(World, Payer->State.Home);
			FSimLocation* To = SimStock::Find(World, By->State.Home);
			const int64 Coins = From && To ? FMath::Min<int64>(JstPriceDays(World, 5), From->Money) : 0;
			if (Coins <= 0) { World.Blackmails.RemoveAt(k); continue; }
			PayMoney(*From, *To, Coins);
			World.JusticeStats.BlackmailMoney += Coins;
			AddGrievance(World, B.Payer, B.By, EGrievanceCause::Threat, 120);   // chaque mois un peu plus
		}
	}
}

void HoldNpc(FSimWorld& World, FNpcId Npc, ESentence Kind, int32 Days, uint32 Case)
{
	JstHold(World, Npc, Kind, Days, Case);
	const FNpcRecord* R = JstLive(World, Npc);
	if (R && R->State.Activity.Type == ENpcActivity::None) { BeginChosenActivity(World, Npc, HeldActivity(World, *R)); }
}

void CarryOutSentence(FSimWorld& World, uint32 Case)
{
	const FSimCase* C = JstCase(World, Case);
	if (!C) { return; }
	JstRelease(World, C->Accused);
	JstExecute(World, Case, C->Sentence == (uint8)ESentence::Pillory ? 1 : C->Grave || C->Fact == EFactType::SetFire ? 90 : 30);
}

bool JusticeOn(const FSimWorld& World) { return World.Justice.bEnabled && ConflictOn(World); }
bool IsProven(int32 Direct, bool bConfessedTwice) { return Direct >= 2 || bConfessedTwice; }
bool IsHalfProof(int32 Direct, int32 SeriousClues) { return Direct == 1 || SeriousClues >= 2; }

int32 ResistanceOf(int32 Courage, int32 Discipline, int32 Fear, int32 Guilt, int32 Pressure, int32 JailDays, int32 SoftensPerDay)
{
	return 600 + 3 * Courage + 2 * Discipline - Fear / 4 - Guilt / 4 - Pressure - SoftensPerDay * JailDays;
}

FNpcId FindOffice(const FSimWorld& World, EOffice Office)
{
	for (const FSimOffice& O : World.Offices) { if (O.Office == (uint8)Office) { return O.Npc; } }
	return FNpcId();
}

FNpcId NightWatch(const FSimWorld& World, int32 Which)
{
	const int32 Num = World.Locations.Num();
	if (Num == 0) { return FNpcId(); }
	const int64 Night = (World.Now - 6 * 3600) / SimTime::Day;   // de 21 h a 3 h, c'est la meme nuit
	for (int32 k = 0; k < Num; ++k)
	{
		const FSimLocation& L = World.Locations[(int32)((Night * 2 + Which + k) % Num)];
		if (L.Kind != ELocationKind::House || L.Mouths == 0) { continue; }
		for (const FNpcRecord& R : World.Population)
		{
			if (R.State.Home != L.Id || !IsSimulatedNpc(R)) { continue; }
			const int32 Age = R.GetAgeYears(World.Now);
			if (Age >= 18 && Age <= 60 && !IsBedridden(World, R.Identity.Id) && !FindHeld(World, R.Identity.Id)) { return R.Identity.Id; }
		}
	}
	return FNpcId();
}

void AppointWatch(FSimWorld& World)
{
	if (!JusticeOn(World)) { return; }
	World.Offices.RemoveAll([&World](const FSimOffice& O) { const FNpcRecord* R = JstLive(World, O.Npc); return !R || R->GetAgeYears(World.Now) > 70 || FindHeld(World, O.Npc) != nullptr; });
	auto Fill = [&World](EOffice Office, bool bGuards)
	{
		const FNpcRecord* Best = nullptr;
		int32 Note = MIN_int32;
		for (int32 Pass = bGuards ? 0 : 1; Pass < 2 && !Best; ++Pass)   // d'abord les gardes ; s'il n'y en a pas, un adulte
		{
			for (const FNpcRecord& R : World.Population)
			{
				const int32 Age = IsSimulatedNpc(R) ? R.GetAgeYears(World.Now) : 0;
				const FNpcId Id = R.Identity.Id;
				if (Age < 20 || Age > 65 || FindHeld(World, Id) || World.Offices.ContainsByPredicate([Id](const FSimOffice& O) { return O.Npc == Id; })) { continue; }
				const FSimJobDef* Job = FindJob(World, R.State.Job);
				const bool bGuard = Job && Job->PlaceType == FName(TEXT("Barracks"));
				if (Pass == 0 ? !bGuard : bGuard) { continue; }
				const int32 N = JstNoteOf(World, R) + (Office == EOffice::Judge ? 4 * Age : 0);
				if (N > Note) { Note = N; Best = &R; }           // a egalite, le plus petit Id : l'ordre du tableau
			}
		}
		if (!Best) { return; }
		FSimOffice O;
		O.Npc = Best->Identity.Id;
		O.Office = (uint8)Office;
		O.SinceDay = JstToday(World);
		World.Offices.Add(O);
	};
	if (!FindOffice(World, EOffice::Provost).IsValid()) { Fill(EOffice::Provost, true); }
	if (RealmOn(World) && !FindOffice(World, EOffice::Judge).IsValid())   // phase 11B : le regime designe le juge
	{
		const FNpcId Named = RoleHolder(World, WhoDecides(CountryOf(World).Regime, EMatter::HighJustice));
		const FNpcRecord* N = JstLive(World, Named);
		if (N && N->GetAgeYears(World.Now) >= 20 && N->GetAgeYears(World.Now) <= 70 && !FindHeld(World, Named) && !World.Offices.ContainsByPredicate([Named](const FSimOffice& O) { return O.Npc == Named; }))
		{
			FSimOffice O;
			O.Npc = Named;
			O.Office = (uint8)EOffice::Judge;
			O.SinceDay = JstToday(World);
			World.Offices.Add(O);
		}
	}
	if (!FindOffice(World, EOffice::Judge).IsValid()) { Fill(EOffice::Judge, false); }
	int32 Have = 0;
	for (const FSimOffice& O : World.Offices) { Have += O.Office == (uint8)EOffice::Sergeant ? 1 : 0; }
	const int32 Need = FMath::Clamp(World.MouthsTotal / FMath::Max(1, World.Justice.PerSergeant), 1, World.Justice.MaxSergeants);
	for (; Have < Need; ++Have) { Fill(EOffice::Sergeant, true); }
}

const FSimCase* FindCase(const FSimWorld& World, uint32 Id) { return World.Cases.FindByPredicate([Id](const FSimCase& C) { return C.Id == Id; }); }

uint32 OpenCase(FSimWorld& World, EFactType Fact, FNpcId Victim, FNpcId Plaintiff, FLocationId Where, FIntPoint Meters, int32 EventDay, int32 Value, bool bGrave)
{
	const FNpcRecord* V = World.FindNpc(Victim);
	if (!JusticeOn(World) || !V || !FindOffice(World, EOffice::Provost).IsValid()) { return 0; }
	int32 Open = 0;
	for (const FSimCase& C : World.Cases)
	{
		if (C.Victim == Victim && C.Fact == Fact && (Fact == EFactType::Killed || FMath::Abs(C.EventDay - EventDay) <= 1)) { return 0; }
		Open += C.Stage != (uint8)ECaseStage::Closed ? 1 : 0;
	}
	if (Open >= World.Justice.MaxOpen && !bGrave) { return 0; }
	FSimCase C;
	C.Id = ++World.LastCaseId;
	C.Fact = Fact;
	C.Victim = Victim;
	C.Plaintiff = Plaintiff;
	C.Where = Where;
	C.Meters = Meters;
	C.EventDay = EventDay;
	C.OpenDay = JstToday(World);
	C.NextDay = C.OpenDay + 1;
	C.Value = FMath::Max(0, Value);
	C.Grave = bGrave ? 1 : 0;

	// Qui interroger : la victime, le plaignant, leurs maisons, les voisins, ceux du lieu, les amis, le guet.
	JstAskLater(C, Victim);
	JstAskLater(C, Plaintiff);
	TArray<FLocationId, TInlineAllocator<16>> Homes;
	auto Around = [&World, &Homes](FLocationId L)
	{
		Homes.AddUnique(L);
		const int32 i = (int32)L.Value - 1;
		if (!World.NeighboursOfLocation.IsValidIndex(i)) { return; }
		for (const int32 N : World.NeighboursOfLocation[i]) { Homes.AddUnique(World.Locations[N].Id); }
	};
	Around(V->State.Home);
	int64 Near = MAX_int64;
	FLocationId Closest;
	for (const FSimLocation& L : World.Locations)
	{
		if (L.Kind != ELocationKind::House || L.Mouths == 0) { continue; }
		const int64 X = L.PositionMeters.X - Meters.X, Y = L.PositionMeters.Y - Meters.Y;
		if (X * X + Y * Y < Near) { Near = X * X + Y * Y; Closest = L.Id; }
	}
	if (Closest.IsValid()) { Around(Closest); }
	for (const FLocationId H : Homes) { for (const FNpcRecord& R : World.Population) { if (R.State.Home == H && IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= JstAdult) { JstAskLater(C, R.Identity.Id); } } }
	const int32 At = (int32)(V - World.Population.GetData());
	if (World.CloseOfIndex.IsValidIndex(At)) { for (const FSimLinkRef& L : World.CloseOfIndex[At].Link) { if (World.Population.IsValidIndex(L.Target)) { JstAskLater(C, World.Population[L.Target].Identity.Id); } } }
	for (const FSimOffice& O : World.Offices) { JstAskLater(C, O.Npc); }
	World.Cases.Add(MoveTemp(C));
	++World.JusticeStats.Opened;
	if (Fact != EFactType::Heresy) { ++World.JusticeStats.ByKind[Fact == EFactType::Killed ? 0 : Fact == EFactType::SetFire ? 1 : Fact == EFactType::Struck ? 2 : Fact == EFactType::Sabotaged ? 3 : 4]; }
	return World.LastCaseId;
}

uint32 Complain(FSimWorld& World, EFactType Fact, FNpcId Victim, FNpcId Plaintiff, FLocationId Where, FIntPoint Meters, int32 EventDay, int32 Value, bool bGrave, int32 PerMille)
{
	const FNpcRecord* P = JusticeOn(World) ? JstLive(World, Plaintiff) : nullptr;
	const FNpcId Provost = P ? FindOffice(World, EOffice::Provost) : FNpcId();
	if (!Provost.IsValid()) { return 0; }
	const int32 Chance = PerMille + 2 * GetOpinion(World, Plaintiff, Provost, World.Now) + PersonalityAt(World, *P, EPersonalityAxis::Discipline);
	return JstDraw(World, 13, Plaintiff.Value, (uint64)Fact) < Chance ? OpenCase(World, Fact, Victim, Plaintiff, Where, Meters, EventDay, Value, bGrave) : 0;
}

void JusticeVillageDay(FSimWorld& World)
{
	if (!JusticeOn(World)) { return; }
	const int32 Today = JstToday(World);
	AppointWatch(World);
	SightVillageDay(World);
	TArray<FNpcId> Out;
	for (const FSimSentence& S : World.Sentences) { if (Today >= S.UntilDay || !JstLive(World, S.Npc)) { Out.Add(S.Npc); } }
	for (const FNpcId Npc : Out)
	{
		const FSimSentence* Held = FindHeld(World, Npc);
		const uint32 Asylum = Held && Held->Kind == (uint8)ESentence::Asylum ? Held->Case : 0;
		JstRelease(World, Npc);
		if (Asylum != 0) { AsylumEnd(World, Npc, Asylum); }          // phase 11A : se rendre, ou partir
	}
	JstBlackmailDay(World);
	JstHearConfessions(World);
	const FNpcId Provost = FindOffice(World, EOffice::Provost);
	TArray<uint32> Open;
	for (const FSimCase& C : World.Cases) { if (C.Stage != (uint8)ECaseStage::Closed && Today >= C.NextDay) { Open.Add(C.Id); } }
	for (const uint32 Id : Open)
	{
		const FSimCase* C = FindCase(World, Id);
		if (!C || C->Stage == (uint8)ECaseStage::Closed) { continue; }
		if (C->Stage == (uint8)ECaseStage::Inquiry) { if (JstLive(World, Provost)) { JstInquiry(World, Id, Provost); } }
		else if (C->Stage == (uint8)ECaseStage::Pressure) { JstPressure(World, Id); }
		else { JstDuel(World, Id); }
	}
	World.Cases.RemoveAll([&](const FSimCase& C) { return C.Stage == (uint8)ECaseStage::Closed && C.Fact != EFactType::Killed && Today - C.CloseDay > World.Justice.KeepDays; });
}

const FSimSentence* FindHeld(const FSimWorld& World, FNpcId Npc)
{
	for (const FSimSentence& S : World.Sentences) { if (S.Npc == Npc) { return &S; } }   // vide presque toujours
	return nullptr;
}

FSimActivityChoice HeldActivity(const FSimWorld& World, const FNpcRecord& R)
{
	const FSimSentence* S = FindHeld(World, R.Identity.Id);
	const int32 Hour = (int32)((World.Now % SimTime::Day) / 3600);
	const bool bDay = Hour >= 6 && Hour < 21;
	FLocationId Cell = World.Eco.Hall.IsValid() ? World.Eco.Hall : R.State.Home;
	for (const FSimLocation& L : World.Locations) { if (L.PlaceType == FName(TEXT("Barracks"))) { Cell = L.Id; break; } }
	if (S && S->Kind == (uint8)ESentence::Asylum && World.Cult.Place.IsValid()) { Cell = World.Cult.Place; }   // phase 11A
	FSimActivityChoice C;
	C.Type = bDay ? ENpcActivity::Held : ENpcActivity::Sleep;
	C.Location = bDay && S && S->Kind == (uint8)ESentence::Pillory && World.Eco.Hall.IsValid() ? World.Eco.Hall : Cell;
	C.DurationMinutes = bDay ? 300 : (Hour >= 21 ? 30 - Hour : 6 - Hour) * 60;
	return C;
}

void HeldActivityEnd(FSimWorld& World, FNpcId Npc)
{
	FNpcRecord* R = World.FindNpc(Npc);
	if (!R) { return; }
	for (const FLocationId Where : { R->State.Home, World.Eco.Hall })   // les siens lui portent son repas ; sinon la ration du seigneur
	{
		FSimLocation* L = SimStock::Find(World, Where);
		if (!L) { continue; }
		for (const FGoodIndex Food : World.Eco.Foods)
		{
			if (SimStock::Consume(World, *L, Food, 2) <= 0) { continue; }
			R->Needs[(int32)ENeed::Hunger].ValueAtStamp = 0;
			R->Needs[(int32)ENeed::Hunger].Stamp = World.Now;
			R->State.HungryDays = 0;
			return;
		}
	}
}

int32 BelievedPunishment(const FSimWorld& World, const FNpcRecord& R, int32 Base)
{
	if (!JusticeOn(World)) { return Base; }
	const int32 At = (int32)(&R - World.Population.GetData());
	int32 Fear = Base;
	if (World.Facts.IsValidIndex(At)) { for (const FSimFact& F : World.Facts[At]) { Fear += F.Type == EFactType::JudgedGuilty ? World.Justice.FearPerSentence * F.Certainty() / 1000 : 0; } }
	return FMath::Min(Fear, World.Justice.FearMax);
}

bool ValidateJustice(const FSimWorld& World, FString& OutError)
{
	for (const FSimCase& C : World.Cases)
	{
		if (!World.FindNpc(C.Victim) || C.Suspects.Num() > World.Justice.MaxSuspects || C.Stage >= (uint8)ECaseStage::Count) { OutError = TEXT("affaire incoherente"); return false; }
		if (C.Verdict == (uint8)EVerdict::Guilty && !World.FindNpc(C.Accused)) { OutError = TEXT("coupable inconnu"); return false; }
	}
	for (int32 k = 0; k < World.Sentences.Num(); ++k)
	{
		const FNpcRecord* R = World.FindNpc(World.Sentences[k].Npc);
		if (!R || (R->State.bAlive && R->GetAgeYears(World.Now) < JstAdult)) { OutError = TEXT("enferme : inconnu ou trop jeune"); return false; }
		for (int32 j = 0; j < k; ++j) { if (World.Sentences[j].Npc == World.Sentences[k].Npc) { OutError = TEXT("deux peines a la fois"); return false; } }
	}
	return true;
}

FString DescribeJustice(const FSimWorld& World)
{
	const FJusticeStats& S = World.JusticeStats;
	const FSightStats& E = World.SightStats;
	FString Text = FString::Printf(TEXT("Justice : %lld affaires (meurtre %lld, feu %lld, coups %lld, saccage %lld, vol %lld) ; coupables %lld (temoins %lld, aveux %lld, duels %lld), relaches %lld, sans preuve %lld, erreurs reconnues %lld\n"),
		(long long)S.Opened, (long long)S.ByKind[0], (long long)S.ByKind[1], (long long)S.ByKind[2], (long long)S.ByKind[3], (long long)S.ByKind[4],
		(long long)S.Guilty, (long long)S.ByWitness, (long long)S.ByConfession, (long long)S.ByDuel, (long long)S.Freed, (long long)S.Unsolved, (long long)S.Overturned);
	Text += FString::Printf(TEXT("Justice, vus : %lld actes, %lld regards, %lld reconnus, %lld croient, %lld se trompent, %lld silhouettes, %lld indices ; interroges %lld, silences %lld, mensonges %lld, pots-de-vin %lld, chantages %lld\n"),
		(long long)E.Acts, (long long)E.Watchers, (long long)E.Recognised, (long long)E.Believed, (long long)E.Mistaken, (long long)E.Shapes, (long long)E.Clues,
		(long long)S.Asked, (long long)S.Silent, (long long)S.Lies, (long long)S.Bribes, (long long)S.Blackmails);
	Text += FString::Printf(TEXT("Justice, salle : %lld seances, %lld tortures (%lld refusees), %lld morts, %lld retractations ; duels %lld, triches %lld ; peines : rendre %lld, amende %lld, pilori %lld, cachot %lld, bannis %lld, mort %lld ; amendes %lld deniers ; enfermes %d"),
		(long long)S.Sessions, (long long)S.Tortures, (long long)S.TortureRefused, (long long)S.DiedInRoom, (long long)S.Recanted, (long long)S.Duels, (long long)S.Cheats,
		(long long)S.Sentences[1], (long long)S.Sentences[2], (long long)S.Sentences[3], (long long)S.Sentences[4], (long long)S.Sentences[5], (long long)S.Sentences[6], (long long)S.FinesPaid, World.Sentences.Num());
	return Text;
}

FString FormatCase(const FSimWorld& World, uint32 Id)
{
	static const TCHAR* Kinds[] = { TEXT("temoin direct"), TEXT("oui-dire"), TEXT("indice"), TEXT("conflit connu"), TEXT("alibi"), TEXT("nomme par l'accuse"), TEXT("aveu"), TEXT("se retracte"), TEXT("pot-de-vin") };
	static const TCHAR* Verdicts[] = { TEXT("en cours"), TEXT("coupable"), TEXT("relache"), TEXT("sans preuve") };
	static const TCHAR* Penalties[] = { TEXT("aucune"), TEXT("rendre"), TEXT("amende"), TEXT("pilori"), TEXT("cachot"), TEXT("bannissement"), TEXT("mort"), TEXT("garde"), TEXT("asile"), TEXT("avertissement"), TEXT("penitence"), TEXT("servitude") };
	static_assert(UE_ARRAY_COUNT(Kinds) == (int32)EDepositionKind::Count && UE_ARRAY_COUNT(Verdicts) == (int32)EVerdict::Count && UE_ARRAY_COUNT(Penalties) == (int32)ESentence::Count, "un nom par valeur");
	const FSimCase* C = FindCase(World, Id);
	if (!C) { return FString::Printf(TEXT("Affaire %u : inconnue"), Id); }
	FString Text = FString::Printf(TEXT("Affaire %u : fait %d, victime %u, plaignant %u, jour %d ; %s%s, accuse %u, peine : %s\n"), Id, (int32)C->Fact, C->Victim.Value, C->Plaintiff.Value, C->EventDay,
		Verdicts[C->Verdict], C->bOverturned ? TEXT(" (un autre avait ete condamne a tort)") : TEXT(""), C->Accused.Value, Penalties[C->Sentence]);
	int32 Direct = 0, Clues = 0;
	for (const FSimSuspect& S : C->Suspects)
	{
		Text += FString::Printf(TEXT("  Suspect %u : poids %d, %d temoins directs, %d indices serieux\n"), S.Npc.Value, S.Weight, (int32)S.Direct, (int32)S.Clues);
		if (S.Npc == C->Accused) { Direct = S.Direct; Clues = S.Clues; }
	}
	for (const FSimDeposition& D : C->Deposits) { Text += FString::Printf(TEXT("  Jour %d : %u, %s, contre %u (%+d)\n"), D.Day, D.By.Value, Kinds[D.Kind], D.Against.Value, (int32)D.Weight); }
	Text += IsProven(Direct, C->Confessed == 2) ? TEXT("  Preuve complete.") : IsHalfProof(Direct, Clues) ? TEXT("  Demi-preuve : il manque un temoin direct, ou un aveu repete.") : TEXT("  Aucune preuve : il faut deux temoins directs, ou un aveu repete.");
	return Text;
}

static FArchive& operator<<(FArchive& Ar, FSimOffice& O) { Ar << O.Npc; Ar << O.Office; Ar << O.SinceDay; return Ar; }
static FArchive& operator<<(FArchive& Ar, FSimSuspect& S) { Ar << S.Npc; Ar << S.Weight; Ar << S.Direct; Ar << S.Clues; return Ar; }
static FArchive& operator<<(FArchive& Ar, FSimDeposition& D) { Ar << D.By; Ar << D.Against; Ar << D.Day; Ar << D.Weight; Ar << D.Kind; return Ar; }
static FArchive& operator<<(FArchive& Ar, FSimSentence& S) { Ar << S.Npc; Ar << S.Case; Ar << S.SinceDay; Ar << S.UntilDay; Ar << S.Kind; return Ar; }
static FArchive& operator<<(FArchive& Ar, FSimBlackmail& B) { Ar << B.By; Ar << B.Payer; Ar << B.NextDay; Ar << B.UntilDay; return Ar; }
static FArchive& operator<<(FArchive& Ar, FSimCase& C)
{
	Ar << C.Id; Ar << C.Victim; Ar << C.Plaintiff; Ar << C.Accused; Ar << C.Where; Ar << C.Meters.X; Ar << C.Meters.Y;
	Ar << C.EventDay; Ar << C.OpenDay; Ar << C.NextDay; Ar << C.CloseDay; Ar << C.Value;
	Ar << C.Fact; Ar << C.Stage; Ar << C.Verdict; Ar << C.Sentence; Ar << C.Grave; Ar << C.Sessions; Ar << C.Means; Ar << C.Confessed; Ar << C.bSearched; Ar << C.bOverturned;
	Ar << C.Suspects; Ar << C.ToAsk; Ar << C.Asked; Ar << C.Clues; Ar << C.Deposits;
	return Ar;
}

void SerializeJustice(FArchive& Ar, FSimWorld& World)
{
	Ar << World.Clues; Ar << World.Offices; Ar << World.Cases; Ar << World.LastCaseId; Ar << World.Sentences; Ar << World.Blackmails;
}
