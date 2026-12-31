#include "Sim/SimPlot.h"
#include "Sim/SimOutlaw.h"
#include "Sim/SimWorld.h"
#include "Sim/SimConflict.h"
#include "Sim/SimCrimeTruth.h"          // permis : ce fichier EXECUTE les actes
#include "Sim/SimBond.h"
#include "Sim/SimCouple.h"
#include "Sim/SimEmotion.h"
#include "Sim/SimInjury.h"
#include "Sim/SimMind.h"
#include "Sim/SimTalk.h"
#include "Sim/SimTenure.h"
#include "Random/SimSeed.h"
#include "Algo/BinarySearch.h"

// Phase 9A : projets de meurtre, bagarres, corps. Noms prefixes "Plt".
namespace
{
	int32 PltToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
	int32 PltMinute(const FSimWorld& World) { return (int32)(World.Now / 60); }

	int32 PltDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
	{
		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Conflict), 400 + Use);
		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
		return (int32)Rng.RangeInt(0, Max);
	}

	int32 PltLower(const FSimWorld& World, FNpcId Author) { return Algo::LowerBoundBy(World.Plots, Author.Value, [](const FSimPlot& P) { return P.Author.Value; }); }
	int32 PltAt(const FSimWorld& World, FNpcId Author)
	{
		const int32 At = PltLower(World, Author);
		return World.Plots.IsValidIndex(At) && World.Plots[At].Author == Author ? At : INDEX_NONE;
	}

	void PltSchedule(FSimWorld& World, FSimPlot& P, FSimTime When)
	{
		P.Next = FMath::Max<FSimTime>(When, World.Now + 1);
		ScheduleEvent(World, P.Next, ESimEventType::PlotStep, P.Author);
	}

	FSimTime PltTomorrow(const FSimWorld& World, int32 Hour) { return ((FSimTime)PltToday(World) + 1) * SimTime::Day + (FSimTime)Hour * 3600; }

	bool PltWalking(const FSimWorld& World, const FNpcRecord& R)
	{
		const FNpcActivity& A = R.State.Activity;
		return A.Type != ENpcActivity::None && A.Arrive > World.Now && A.Start <= World.Now && A.From != A.Location;
	}

	FIntPoint PltCell(const FSimWorld& World, FIntPoint M)
	{
		const int32 C = FMath::Max(8, World.Bond.TripCellMeters);
		auto Floor = [C](int32 V) { return V >= 0 ? V / C : -((-V + C - 1) / C); };
		return FIntPoint(Floor(M.X), Floor(M.Y));
	}

	// Un passant dans la meme cellule, maintenant ?
	bool PltSomeonePasses(const FSimWorld& World, FIntPoint Cell, FNpcId A, FNpcId B)
	{
		const TArray<FSimTrip>* List = World.TripsByCell.Find(Cell);
		if (!List) { return false; }
		for (const FSimTrip& T : *List)
		{
			if (T.Id == A || T.Id == B || T.In > World.Now || T.Out < World.Now || !World.Population.IsValidIndex(T.Index)) { continue; }
			const FNpcRecord& R = World.Population[T.Index];
			if (IsSimulatedNpc(R) && R.State.Activity.Start == T.Start && R.State.Activity.Arrive > World.Now) { return true; }
		}
		return false;
	}

	EFightWeapon PltWeapon(const FSimWorld& World, const FNpcRecord& R, bool bKill, int32 Draw)
	{
		const FSimLocation* Home = FindLocation(World, R.State.Home);
		bool bTool = false, bBlade = false;
		if (Home && World.Catalog.IsValid())
		{
			static const FName Sword(TEXT("Epee"));
			for (const FSimStockLine& L : Home->Stock)
			{
				if (L.Quantity <= 0) { continue; }
				bBlade |= L.Good == Sword;
				bTool |= L.Durability > 0 && L.GoodIndex != World.Eco.Team;
			}
		}
		if (bKill) { return bBlade ? EFightWeapon::Blade : bTool && Draw < 400 ? EFightWeapon::Tool : EFightWeapon::Knife; }   // un couteau, chaque maison en a un
		if (Draw >= 1000 - World.Conflict.Plot.KnifePerMille * (RealmOn(World) ? World.Realm.Here.Weapons : 50) / 50 * FMath::Max(0, 100 + PersonalityAt(World, R, EPersonalityAxis::Aggressiveness)) / 100) { return EFightWeapon::Knife; }   // chacun en a un ; le violent le sort plus vite
		return Draw < 700 ? EFightWeapon::Fists : Draw < 950 || !bTool ? EFightWeapon::Stick : EFightWeapon::Tool;
	}

	void PltRemove(FSimWorld& World, FNpcId Author)
	{
		const int32 At = PltAt(World, Author);
		if (At != INDEX_NONE) { World.Plots.RemoveAt(At); }
	}

	const FNpcRecord* PltFriend(const FSimWorld& World, const FNpcRecord& R, FNpcId Not)
	{
		const int32 i = (int32)(&R - World.Population.GetData());
		if (!World.CloseOfIndex.IsValidIndex(i)) { return nullptr; }
		for (const FSimLinkRef& L : World.CloseOfIndex[i].Link)
		{
			if (!World.Population.IsValidIndex(L.Target)) { continue; }
			const FNpcRecord& F = World.Population[L.Target];
			if (F.Identity.Id != Not && F.Identity.Id != R.Identity.Id && IsSimulatedNpc(F) && F.GetAgeYears(World.Now) >= 18 && F.State.Spouse != Not
				&& GetOpinion(World, R.Identity.Id, F.Identity.Id, World.Now) >= World.Conflict.Plot.AskOpinion) { return &F; }
		}
		return nullptr;
	}

	void PltAct(FSimWorld& World, const FSimPlot& P, FIntPoint Meters, FIntPoint Cell)
	{
		FPlotStats& S = World.PlotStats;
		const FPlotRules& Rules = World.Conflict.Plot;
		++S.Attempts;
		InterruptActivity(World, P.Author);                      // il y est alle
		const EFightWeapon Weapon = PltWeapon(World, *World.FindNpc(P.Author), true, PltDraw(World, 1, P.Author.Value, (uint64)P.StartDay));
		EFightEnd End = FightNow(World, P.Author, P.Target, FLocationId(), EFightIntent::Kill, Weapon, EFightWeapon::Fists, true);
		const FNpcRecord* Helper = P.Helper.IsValid() ? World.FindNpc(P.Helper) : nullptr;
		if (Helper && IsSimulatedNpc(*Helper) && World.FindNpc(P.Target)->State.bAlive && End != EFightEnd::None)   // le complice s'en mele
		{
			End = FightNow(World, P.Helper, P.Target, FLocationId(), EFightIntent::Kill, EFightWeapon::Stick, EFightWeapon::Fists, false);
		}
		const bool bDead = !World.FindNpc(P.Target)->State.bAlive;
		if (End != EFightEnd::None)
		{
			FSimCrime C;
			C.Author = P.Author;
			C.Helper = P.Helper;
			C.Victim = P.Target;
			C.Amount = 1;
			C.Kind = (uint8)(bDead ? ECrimeKind::Murder : ECrimeKind::Assault);
			C.Cause = P.Motive;
			FCrimeTruth::Record(World, C);
		}
		if (bDead)
		{
			++S.Murders;
			++S.MurdersByMotive[P.Motive & 15];
			FSimCorpse B;
			B.Npc = P.Target;
			B.Cell = Cell;
			B.CellMeters = Meters;
			B.Day = PltToday(World);
			B.Hidden = PltDraw(World, 2, P.Author.Value, (uint64)B.Day) < Rules.HidePerMille ? 1 : 0;
			World.Corpses.Add(B);
			FSimAct Act;                                          // qui a vu, et ce qui reste : ensuite, personne ne sait plus rien
			Act.Fact = EFactType::Killed;
			Act.Author = P.Author;
			Act.Victim = P.Target;
			Act.Meters = Meters;
			Act.Weapon = (uint8)Weapon;
			SightAct(World, Act);
			if (const FNpcRecord* A = World.FindNpc(P.Author); A && A->State.bAlive)
			{
				const int32 Virtue = ValueAt(World, *A, ESimValue::Honour) + ValueAt(World, *A, ESimValue::Faith);
				AddFeeling(World, P.Author, EEmotion::Guilt, FMath::Clamp(300 + 4 * Virtue, 0, 1000), EFeelingCause::TookLife, P.Target.Value);
				AddFeeling(World, P.Author, EEmotion::Fear, 500, EFeelingCause::TookLife, P.Target.Value);
			}
		}
		else if (End != EFightEnd::None)
		{
			// Il a survecu : c'est le meilleur temoin.
			++S.Survived;
			WitnessFact(World, P.Target, EFactType::Struck, P.Author, P.Target.Value);
			AddGrievance(World, P.Target, P.Author, EGrievanceCause::Blows, 2 * World.Conflict.BlowsForce);
			AddFeeling(World, P.Target, EEmotion::Fear, 800, EFeelingCause::Threatened, P.Author.Value);
			Complain(World, EFactType::Struck, P.Target, P.Target, FLocationId(), Meters, PltToday(World), 0, true, World.Justice.ComplainGrave);
		}
		if (const FNpcRecord* A = World.FindNpc(P.Author); A && IsSimulatedNpc(*A) && A->State.Activity.Type == ENpcActivity::None)
		{
			FSimActivityChoice Home;                              // il rentre chez lui
			Home.Type = ENpcActivity::Idle;
			Home.Location = A->State.Home;
			Home.DurationMinutes = 30;
			BeginChosenActivity(World, P.Author, Home);
		}
	}

	// Le chagrin avait un mort ; il a maintenant un coupable.
	void PltShock(FSimWorld& World, FNpcId Kin, FNpcId Presumed)
	{
		if (!OutlawsOn(World)) { return; }                         // -nooutlaw : exactement la 9B
		AddFeeling(World, Kin, EEmotion::Anger, 850, EFeelingCause::Wronged, Presumed.Value);
		AddFeeling(World, Kin, EEmotion::Grief, 500, EFeelingCause::Wronged, Presumed.Value);
	}

	// Il porte cette mort : il l'a tue, et il y pense encore.
	bool PltHaunted(const FSimWorld& World, FNpcId Npc, FNpcId Dead)
	{
		const FSimMoodRecord* M = FindMood(World, Npc);
		if (!M) { return false; }
		for (const FSimFeeling& F : M->Slots) { if (F.Peak > 0 && F.Cause == EFeelingCause::TookLife && F.CauseId == Dead.Value) { return true; } }
		return false;
	}

	// Qui en voulait au mort ? Ce que CETTE personne sait, dans son carnet. Jamais la verite.
	FNpcId PltPresumed(const FSimWorld& World, const FNpcRecord& Kin, FNpcId Dead)
	{
		const int32 i = (int32)(&Kin - World.Population.GetData());
		FNpcId Best;
		int32 BestSure = 0;
		if (!World.Facts.IsValidIndex(i)) { return Best; }
		for (const FSimFact& F : World.Facts[i])
		{
			const bool bAgainst = F.Object == Dead.Value && (F.Type == EFactType::Threatened || F.Type == EFactType::Struck || F.Type == EFactType::Killed);
			const int32 Sure = F.Certainty() + (F.Type == EFactType::Killed ? 1000 : 0);
			if (bAgainst && F.Subject != Kin.Identity.Id && Sure > BestSure) { BestSure = Sure; Best = F.Subject; }
		}
		return Best;
	}
}

const FSimPlot* FindPlot(const FSimWorld& World, FNpcId Author)
{
	const int32 At = PltAt(World, Author);
	return At == INDEX_NONE ? nullptr : &World.Plots[At];
}

bool StartPlot(FSimWorld& World, FNpcId Author, FNpcId Target, uint8 Motive)
{
	if (!ConflictOn(World) || FindPlot(World, Author)) { return false; }
	if (!IsAllowedTarget(World, Author, Target, EViolenceKind::Kill)) { ++World.ConflictStats.Refused; return false; }
	FSimPlot P;
	P.Author = Author;
	P.Target = Target;
	P.StartDay = PltToday(World);
	P.Motive = Motive;
	const int32 At = PltLower(World, Author);
	World.Plots.Insert(P, At);
	++World.PlotStats.Started;
	PltSchedule(World, World.Plots[At], PltTomorrow(World, 8 + PltDraw(World, 3, Author.Value, (uint64)P.StartDay, 11)));
	return true;
}

void ExecutePlotStep(FSimWorld& World, FNpcId Author)
{
	const int32 At = PltAt(World, Author);
	if (At == INDEX_NONE || World.Plots[At].Next != World.Now) { return; }   // perime
	FPlotStats& S = World.PlotStats;
	const FPlotRules& Rules = World.Conflict.Plot;
	const FSimPlot P = World.Plots[At];
	const FNpcRecord* A = World.FindNpc(Author);
	const FNpcRecord* T = World.FindNpc(P.Target);
	if (!ConflictOn(World) || !A || !IsSimulatedNpc(*A) || FindHeld(World, Author) || !T || !T->State.bAlive || !IsAllowedTarget(World, Author, P.Target, EViolenceKind::Kill)) { PltRemove(World, Author); ++S.Abandoned; return; }
	const int32 Today = PltToday(World);

	// Une fois par jour, il repense a ce qu'il va faire.
	const bool bFirstToday = P.Stage != (uint8)EPlotStage::Wait || P.Tries % Rules.WaitStepsPerDay == 0;
	if (bFirstToday)
	{
		const FSimGrievance* G = FindGrievance(World, Author, P.Target);
		const int32 Nerve = Rules.NervePerMille + ValueAt(World, *A, ESimValue::Honour) - PersonalityAt(World, *A, EPersonalityAxis::Courage) / 2 + EmotionLevel(World, *A, EEmotion::Fear) / 10;
		const bool bStill = G && WeighConflict(World, *G).Act == EConflictAct::Murder;
		if (!bStill || Today - P.StartDay > Rules.MaxDays || IsBedridden(World, Author) || PltDraw(World, 4, Author.Value, (uint64)Today) < Nerve)
		{
			PltRemove(World, Author);
			++S.Abandoned;
			return;
		}
	}

	FSimPlot& Mine = World.Plots[At];
	if (P.Stage == (uint8)EPlotStage::Observe)
	{
		// Il le voit partir de quelque part : il retient l'heure.
		const FNpcActivity& X = T->State.Activity;
		if (X.Type != ENpcActivity::None && X.From != X.Location && X.Arrive > X.Start && Today == (int32)(X.Start / SimTime::Day))
		{
			++Mine.Sightings;
			Mine.Hour = (uint8)((X.Start % SimTime::Day) / 3600);
		}
		if (Mine.Sightings >= Rules.Sightings) { Mine.Stage = (uint8)EPlotStage::Prepare; }
		PltSchedule(World, Mine, PltTomorrow(World, 8 + PltDraw(World, 3, Author.Value, (uint64)Today, 11)));
		return;
	}
	if (P.Stage == (uint8)EPlotStage::Prepare)
	{
		// Il en parle, parfois, a quelqu'un de confiance. Dans tous les cas, l'autre SAIT qu'il lui en veut.
		const FNpcRecord* F = PltDraw(World, 5, Author.Value, (uint64)Today) < Rules.AskFriendPerMille ? PltFriend(World, *A, P.Target) : nullptr;
		if (F)
		{
			const FNpcId Friend = F->Identity.Id;
			const int32 Aggressive = PersonalityAt(World, *F, EPersonalityAxis::Aggressiveness), Honour = ValueAt(World, *F, ESimValue::Honour);
			const bool bYes = Aggressive >= 20 && Honour <= 40 && IsAllowedTarget(World, Friend, P.Target, EViolenceKind::Kill);
			WitnessFact(World, Friend, EFactType::Threatened, Author, P.Target.Value);
			if (bYes) { World.Plots[PltAt(World, Author)].Helper = Friend; ++S.Helped; }
			else if (Honour >= 60)
			{
				const int32 Row = World.Grievances.IndexOfByPredicate([&P](const FSimGrievance& G) { return G.Holder == P.Author && G.Target == P.Target; });
				if (Row != INDEX_NONE) { World.Grievances[Row].Force = (int16)(World.Grievances[Row].Force * 6 / 10); }
				PltRemove(World, Author);
				++S.Dissuaded;
				++S.Abandoned;
				return;
			}
		}
		FSimPlot& Now = World.Plots[PltAt(World, Author)];
		Now.Stage = (uint8)EPlotStage::Wait;
		PltSchedule(World, Now, PltTomorrow(World, Now.Hour));
		return;
	}

	// Attendre : la cible passe-t-elle, seule ?
	const FIntPoint Meters = NpcPositionMeters(World, *T, World.Now);
	const FIntPoint Cell = PltCell(World, Meters);
	if (PltWalking(World, *T) && !PltSomeonePasses(World, Cell, Author, P.Target))
	{
		const int32 Row = World.Grievances.IndexOfByPredicate([&P](const FSimGrievance& G) { return G.Holder == P.Author && G.Target == P.Target; });
		if (Row != INDEX_NONE) { World.Grievances[Row].Stage = 5; World.Grievances[Row].LastDay = Today; }
		++World.ConflictStats.Acts[(int32)EConflictAct::Murder];
		PltRemove(World, Author);
		PltAct(World, P, Meters, Cell);
		return;
	}
	++Mine.Tries;
	if (Mine.Tries >= 5 * Rules.WaitStepsPerDay) { PltRemove(World, Author); ++S.NoChance; ++S.Abandoned; return; }
	// Il guette pres de la : la cible finira par sortir. Cinq secondes apres la fin de ce qu'elle fait, elle est dehors, ou deja a autre chose.
	const FSimTime Out = T->State.Activity.Type != ENpcActivity::None ? T->State.Activity.End + 5 : World.Now + 600;
	const bool bToday = Mine.Tries % Rules.WaitStepsPerDay != 0 && Out > World.Now && Out - (FSimTime)Today * SimTime::Day < (FSimTime)(Mine.Hour + Rules.WaitHours) * 3600;
	if (!bToday) { Mine.Tries += Rules.WaitStepsPerDay - 1 - (Mine.Tries - 1) % Rules.WaitStepsPerDay; }   // la journee est perdue
	PltSchedule(World, Mine, bToday ? Out : PltTomorrow(World, Mine.Hour));
}

EFightEnd ExecuteBrawl(FSimWorld& World, FNpcId A, FNpcId B, FLocationId Where)
{
	const FPlotRules& Rules = World.Conflict.Plot;
	const FNpcRecord* RA = World.FindNpc(A);
	const FNpcRecord* RB = World.FindNpc(B);
	if (!RA || !RB || !IsAllowedTarget(World, A, B, EViolenceKind::Assault)) { ++World.ConflictStats.Refused; return EFightEnd::None; }
	const uint64 Pair = SimSeed::Combine(A.Value, B.Value), When = (uint64)PltMinute(World);

	// Ceux qui sont la, huit au plus. Un seul suffit pour les separer.
	TArray<FNpcId, TInlineAllocator<8>> Seen;
	const int32 L = (int32)Where.Value - 1;
	if (Where.IsValid() && World.OccupantsOfLocation.IsValidIndex(L))
	{
		for (const FSimOccupant& O : World.OccupantsOfLocation[L])
		{
			if (O.Id == A || O.Id == B || Seen.Num() >= Rules.MaxBystanders || !World.Population.IsValidIndex(O.Index)) { continue; }
			const FNpcRecord& X = World.Population[O.Index];
			if (IsSharingPlace(X, Where, World.Now) && X.State.Activity.Arrive <= World.Now && X.State.Activity.Type != ENpcActivity::Sleep && X.GetAgeYears(World.Now) >= 7) { Seen.Add(O.Id); }
		}
	}
	bool bStopped = false;
	for (const FNpcId X : Seen)
	{
		const FNpcRecord* R = World.FindNpc(X);
		if (R->GetAgeYears(World.Now) < 16) { continue; }        // un enfant regarde, ou s'enfuit
		const int32 Brave = Rules.BystanderStops * (1000 + 5 * PersonalityAt(World, *R, EPersonalityAxis::Courage)) / 1000;
		if (PltDraw(World, 6, SimSeed::Combine(Pair, X.Value), When) < Brave)
		{
			bStopped = true;
			AddService(World, B, X, EServiceKind::Defence, 20);
			break;
		}
	}
	const EFightWeapon WA = PltWeapon(World, *RA, false, PltDraw(World, 7, Pair, When)), WB = PltWeapon(World, *RB, false, PltDraw(World, 8, Pair, When));
	const EFightEnd End = FightNow(World, A, B, Where, EFightIntent::Brawl, WA, WB, false, bStopped ? 1 : MAX_int32);
	if (End == EFightEnd::None) { return End; }
	++World.PlotStats.Brawls;
	World.PlotStats.Separated += End == EFightEnd::Stopped ? 1 : 0;
	FSimCrime C;
	C.Author = A;
	C.Victim = B;
	C.Where = Where;
	C.Amount = 1;
	C.Kind = (uint8)ECrimeKind::Assault;
	if (const FSimGrievance* G = FindGrievance(World, A, B)) { C.Cause = (uint8)G->Cause(); }
	FCrimeTruth::Record(World, C);
	WitnessFact(World, B, EFactType::Struck, A, B.Value);
	for (const FNpcId X : Seen) { WitnessFact(World, X, EFactType::Struck, A, B.Value); }
	AddGrievance(World, B, A, EGrievanceCause::Blows, World.Conflict.BlowsForce);
	const bool bHurt = World.Injuries.ContainsByPredicate([&](const FSimInjury& I) { return I.Npc == B && I.StartMinute == PltMinute(World) && I.Severity >= (uint8)EWoundSeverity::Strong; });
	Complain(World, EFactType::Struck, B, B, Where, NpcPositionMeters(World, *World.FindNpc(B), World.Now), PltToday(World), 0, false, bHurt ? World.Justice.ComplainStrong : World.Justice.ComplainBlows);
	return End;
}

bool TavernBlows(FSimWorld& World, FNpcId A, FNpcId B, FLocationId Where)
{
	if (!Where.IsValid() || Where != World.RelaxLocation) { return false; }
	const int32 Hour = (int32)((World.Now % SimTime::Day) / 3600);
	if (Hour < 17 && Hour > 1) { return false; }
	const FNpcRecord* RA = World.FindNpc(A);
	const FNpcRecord* RB = World.FindNpc(B);
	if (!RA || !RB) { return false; }
	// Le caractere des deux, la rancune ; et la biere, pour tout le monde.
	const int32 PA = PersonalityAt(World, *RA, EPersonalityAxis::Aggressiveness), PB = PersonalityAt(World, *RB, EPersonalityAxis::Aggressiveness);
	const int32 Opinion = FMath::Min(GetOpinion(World, A, B, World.Now), GetOpinion(World, B, A, World.Now));
	const int64 Chance = (int64)World.Conflict.Plot.TavernBlowsPerMillion * FMath::Max(0, 100 + PA + PB) / 100 * (Opinion < 0 ? 100 - 5 * Opinion : FMath::Max(20, 100 - 2 * Opinion)) / 100;
	const uint64 Pair = SimSeed::Combine(FMath::Min(A.Value, B.Value), FMath::Max(A.Value, B.Value));
	if (PltDraw(World, 14, Pair, (uint64)PltMinute(World), 999999) >= Chance || !IsAllowedTarget(World, A, B, EViolenceKind::Assault)) { return false; }
	++World.PlotStats.Tavern;
	const bool bFirst = PA > PB || (PA == PB && A.Value < B.Value);
	return ExecuteBrawl(World, bFirst ? A : B, bFirst ? B : A, Where) != EFightEnd::None;
}

void BlameForDeath(FSimWorld& World, FNpcId Dead, FNpcId Presumed)
{
	if (!OutlawsOn(World)) { return; }
	const FNpcRecord* D = World.FindNpc(Dead);
	if (!ConflictOn(World) || !D) { return; }
	TArray<FNpcId, TInlineAllocator<16>> Kin;
	for (const FNpcRecord& R : World.Population)
	{
		const FNpcIdentity& I = R.Identity;
		if (!IsSimulatedNpc(R) || I.Id == Presumed || R.GetAgeYears(World.Now) < 16) { continue; }
		if (I.Mother != Dead && I.Father != Dead && D->Identity.Mother != I.Id && D->Identity.Father != I.Id && (!I.Mother.IsValid() || I.Mother != D->Identity.Mother)) { continue; }
		const FSimGrievance* G = FindGrievance(World, I.Id, Presumed);
		if (G && G->Cause() == EGrievanceCause::KinKilled) { continue; }   // il le croyait deja
		Kin.Add(I.Id);
	}
	for (const FNpcId K : Kin) { AddGrievance(World, K, Presumed, EGrievanceCause::KinKilled, World.Conflict.KinForce); PltShock(World, K, Presumed); }
}

void DyingOfWounds(FSimWorld& World, FNpcId Npc, int32 WoundDay)
{
	const FNpcRecord* D = World.FindNpc(Npc);
	const int32 At = D ? (int32)(D - World.Population.GetData()) : INDEX_NONE;
	if (!ConflictOn(World) || !World.Facts.IsValidIndex(At)) { return; }
	FNpcId Striker;                                              // ce que LE BLESSE sait
	for (const FSimFact& F : World.Facts[At]) { if (F.Type == EFactType::Struck && F.Object == Npc.Value && FMath::Abs(FactDay(*D, F) - WoundDay) <= 1) { Striker = F.Subject; } }
	if (!Striker.IsValid()) { return; }
	++World.PlotStats.WoundDeaths;
	FNpcId Plaintiff;
	TArray<FNpcId, TInlineAllocator<16>> Kin;
	for (const FNpcRecord& R : World.Population)
	{
		if (!IsSimulatedNpc(R) || R.Identity.Id == Npc || R.Identity.Id == Striker || R.GetAgeYears(World.Now) < 16) { continue; }
		const FNpcIdentity& I = R.Identity;
		if (R.State.Home == D->State.Home || R.State.Spouse == Npc || I.Mother == Npc || I.Father == Npc || D->Identity.Mother == I.Id || D->Identity.Father == I.Id) { Kin.Add(I.Id); }
	}
	for (const FNpcId K : Kin)
	{
		if (!Plaintiff.IsValid()) { Plaintiff = K; WitnessFact(World, K, EFactType::Killed, Striker, Npc.Value, 900); }   // les autres l'apprendront de lui
		AddGrievance(World, K, Striker, EGrievanceCause::KinKilled, World.Conflict.KinForce);
	}
	for (const FNpcId K : Kin) { PltShock(World, K, Striker); }
	const FNpcRecord* S = World.FindNpc(Striker);
	if (S && IsSimulatedNpc(*S)) { AddFeeling(World, Striker, EEmotion::Guilt, FMath::Clamp(200 + 4 * (ValueAt(World, *S, ESimValue::Honour) + ValueAt(World, *S, ESimValue::Faith)), 0, 1000), EFeelingCause::TookLife, Npc.Value); }
	if (!Plaintiff.IsValid()) { Plaintiff = FindOffice(World, EOffice::Provost); }
	OpenCase(World, EFactType::Killed, Npc, Plaintiff, FLocationId(), NpcPositionMeters(World, *World.FindNpc(Npc), World.Now), WoundDay, 0, true);
}

void QuarrelMayTurnToBlows(FSimWorld& World, FNpcId A, FNpcId B)
{
	if (!ConflictOn(World) || !IsAllowedTarget(World, A, B, EViolenceKind::Assault)) { return; }
	if (PltDraw(World, 13, SimSeed::Combine(A.Value, B.Value), (uint64)PltMinute(World)) < World.Conflict.Plot.QuarrelBlowsPerMille) { ScheduleEvent(World, World.Now + 60, ESimEventType::Brawl, A, B); }
}

void CorpsesOnTrip(FSimWorld& World, FNpcId Walker, FIntPoint Cell, FSimTime When)
{
	const FPlotRules& Rules = World.Conflict.Plot;
	for (const FSimCorpse& C : World.Corpses)                    // vide presque toujours ; quelques lignes au pire
	{
		if (C.Cell != Cell || C.Npc == Walker) { continue; }
		if (PltHaunted(World, Walker, C.Npc)) { continue; }        // celui qui l'a laisse la ne donne pas l'alerte
		if (PltDraw(World, 9, SimSeed::Combine(Walker.Value, C.Npc.Value), (uint64)(When / 60)) >= (C.Hidden ? Rules.FoundHidden : Rules.FoundVisible)) { continue; }
		ScheduleEvent(World, FMath::Max(When, World.Now + 1), ESimEventType::CorpseFound, Walker, C.Npc);
	}
}

void ExecuteCorpseFound(FSimWorld& World, FNpcId Finder, FNpcId Dead)
{
	const int32 At = World.Corpses.IndexOfByPredicate([Dead](const FSimCorpse& C) { return C.Npc == Dead; });
	const FNpcRecord* F = World.FindNpc(Finder);
	if (At == INDEX_NONE || !F || !IsSimulatedNpc(*F)) { return; }   // deja trouve
	const FSimCorpse Body = World.Corpses[At];
	World.Corpses.RemoveAt(At);
	++World.PlotStats.Found;
	AddFeeling(World, Finder, EEmotion::Fear, 500, EFeelingCause::Danger, 0);
	const FNpcRecord* D = World.FindNpc(Dead);
	TArray<FNpcId, TInlineAllocator<16>> Kin;                    // avant la mort connue : le conjoint sera efface
	if (D)
	{
		for (const FNpcRecord& R : World.Population)
		{
			if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 16) { continue; }
			const FNpcIdentity& I = R.Identity;
			const bool bKin = R.State.Spouse == Dead || I.Mother == Dead || I.Father == Dead || D->Identity.Mother == I.Id || D->Identity.Father == I.Id
				|| (I.Mother.IsValid() && I.Mother == D->Identity.Mother);
			if (bKin) { Kin.Add(I.Id); }
		}
	}
	RevealDeath(World, Dead, Finder);
	for (const FNpcId K : Kin)
	{
		const FNpcRecord* R = World.FindNpc(K);
		const FNpcId Presumed = R ? PltPresumed(World, *R, Dead) : FNpcId();
		if (Presumed.IsValid()) { AddGrievance(World, K, Presumed, EGrievanceCause::KinKilled, World.Conflict.KinForce); PltShock(World, K, Presumed); }
	}
	OpenCase(World, EFactType::Killed, Dead, Kin.Num() > 0 ? Kin[0] : Finder, FLocationId(), Body.CellMeters, Body.Day, 0, true);
}

// Pour le banc : les jugements d'hier etaient-ils justes ? Personne dans le village ne lit cette reponse.
static void PltCheckVerdicts(FSimWorld& World, int32 Today)
{
	for (const FSimCase& C : World.Cases)
	{
		if (C.Verdict != (uint8)EVerdict::Guilty || C.CloseDay != Today - 1) { continue; }
		bool bRight = C.Fact == EFactType::Stole && C.Value == 0 && C.Deposits.ContainsByPredicate([&C](const FSimDeposition& D) { return D.By == C.Victim && D.Against == C.Accused && D.Kind == (uint8)EDepositionKind::Direct; });   // surpris les mains vides : aucun vol au registre
		const bool bCheat = C.Fact == EFactType::Cheated;           // une tromperie se decouvre des semaines apres la vente
		for (const FSimCrime& X : FCrimeTruth::MutableRows(World)) { bRight |= (X.Victim == C.Victim || (bCheat && X.Where == C.Where)) && (X.Kind == (uint8)ECrimeKind::Fraud) == bCheat && FMath::Abs(X.Minute / (24 * 60) - C.EventDay) <= (bCheat ? 200 : 2) && (X.Author == C.Accused || X.Helper == C.Accused); }
		++(bRight ? World.PlotStats.RightVerdicts : World.PlotStats.WrongVerdicts);
		World.PlotStats.WrongCheats += !bRight && bCheat ? 1 : 0;
	}
}

void PlotVillageDay(FSimWorld& World)
{
	if (!ConflictOn(World)) { return; }
	const FPlotRules& Rules = World.Conflict.Plot;
	const int32 Today = PltToday(World);
	PltCheckVerdicts(World, Today);
	World.PlotStats.FoundLate += World.Corpses.RemoveAll([&World](const FSimCorpse& C) { return !IsDeathHidden(World, C.Npc); });   // cru mort apres une longue absence

	// La maison s'inquiete des la premiere nuit : on cherche trois jours.
	for (int32 k = 0; k < World.Corpses.Num(); ++k)
	{
		const FSimCorpse C = World.Corpses[k];
		const FNpcRecord* D = World.FindNpc(C.Npc);
		if (!D || Today - C.Day < 1 || Today - C.Day > Rules.SearchDays) { continue; }
		const FNpcId Asker = HouseholdHead(World, D->State.Home);
		if (!Asker.IsValid()) { continue; }                      // il vivait seul : personne ne s'inquiete
		TArray<FNpcId, TInlineAllocator<10>> Team;
		for (const FNpcRecord& R : World.Population)
		{
			if (Team.Num() >= Rules.SearchMax) { break; }
			if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 16 || R.GetAgeYears(World.Now) > 65 || IsBedridden(World, R.Identity.Id)) { continue; }
			if (R.State.Home == D->State.Home || GetOpinion(World, R.Identity.Id, C.Npc, World.Now) >= 20) { Team.Add(R.Identity.Id); }
		}
		if (Team.Num() == 0) { continue; }
		for (const FNpcId X : Team) { if (X != Asker) { AddService(World, Asker, X, EServiceKind::Search, 10); } }
		const int32 Chance = (C.Hidden ? Rules.SearchHidden : Rules.SearchVisible) * Team.Num() / Rules.SearchMax;
		if (PltDraw(World, 10, C.Npc.Value, (uint64)Today) < Chance)
		{
			++World.PlotStats.FoundBySearch;
			ScheduleEvent(World, World.Now + 6 * 3600, ESimEventType::CorpseFound, Team[PltDraw(World, 11, C.Npc.Value, (uint64)Today, Team.Num() - 1)], C.Npc);
		}
	}

	// Le remords : il peut avouer seul. On part de ce qu'IL ressent, jamais du registre.
	TArray<TPair<FNpcId, FNpcId>, TInlineAllocator<8>> Sorry;
	for (const FSimMoodRecord& M : World.Moods) for (const FSimFeeling& F : M.Slots)
	{
		if (F.Peak > 0 && F.Type == EEmotion::Guilt && F.Cause == EFeelingCause::TookLife) { Sorry.Add({ M.Npc, FNpcId(F.CauseId) }); }
	}
	for (const TPair<FNpcId, FNpcId>& X : Sorry)
	{
		const FNpcId Killer = X.Key, Victim = X.Value;
		const FNpcRecord* A = World.FindNpc(Killer);
		if (!A || !IsSimulatedNpc(*A) || EmotionLevel(World, *A, EEmotion::Guilt) < Rules.ConfessGuilt) { continue; }
		if (FMath::Max(ValueAt(World, *A, ESimValue::Honour), ValueAt(World, *A, ESimValue::Faith)) < Rules.ConfessValue) { continue; }
		if (World.Confessions.ContainsByPredicate([&](const FSimConfession& C) { return C.Npc == Killer && C.Victim == Victim; })) { continue; }
		if (PltDraw(World, 12, Killer.Value, (uint64)Today) >= Rules.ConfessPerMille) { continue; }
		World.Confessions.Add({ Killer, Victim, Today });
		++World.PlotStats.Confessed;
		const FNpcRecord* D = World.FindNpc(Victim);
		const FNpcId Head = D ? HouseholdHead(World, D->State.Home) : FNpcId();
		if (!Head.IsValid() || Head == Killer) { continue; }
		WitnessFact(World, Head, EFactType::Killed, Killer, Victim.Value);
		if (World.Corpses.ContainsByPredicate([Victim](const FSimCorpse& C) { return C.Npc == Victim; })) { ExecuteCorpseFound(World, Head, Victim); }   // il a dit ou
	}
	TArray<FSimCrime>& Rows = FCrimeTruth::MutableRows(World);
	Rows.RemoveAll([Today, &Rules](const FSimCrime& C) { return C.Kind != (uint8)ECrimeKind::Murder && Today - C.Minute / (24 * 60) > Rules.KeepSmallCrimeDays; });
}

bool ValidatePlots(const FSimWorld& World, FString& OutError)
{
	for (int32 k = 0; k < World.Plots.Num(); ++k)
	{
		const FSimPlot& P = World.Plots[k];
		if (P.Author == P.Target || !World.FindNpc(P.Author) || !World.FindNpc(P.Target) || P.Stage >= (uint8)EPlotStage::Count || (k > 0 && World.Plots[k - 1].Author.Value >= P.Author.Value)) { OutError = TEXT("projet incoherent"); return false; }
	}
	for (const FSimCorpse& C : World.Corpses)
	{
		const FNpcRecord* R = World.FindNpc(C.Npc);
		if (!R || R->State.bAlive) { OutError = TEXT("le corps d'un vivant"); return false; }
	}
	return true;
}

FString DescribePlots(const FSimWorld& World)
{
	const FPlotStats& S = World.PlotStats;
	FString Text = FString::Printf(TEXT("Meurtres : %lld projets, %lld abandonnes (%lld dissuades, %lld sans occasion), %lld tentatives, %lld morts, %lld survivants ; %lld complices ; corps : %lld trouves dont %lld par la recherche, %lld jamais ; %lld aveux ; %d caches ; bagarres %lld dont %lld separees ; motifs :"),
		(long long)S.Started, (long long)S.Abandoned, (long long)S.Dissuaded, (long long)S.NoChance, (long long)S.Attempts, (long long)S.Murders, (long long)S.Survived, (long long)S.Helped,
		(long long)S.Found, (long long)S.FoundBySearch, (long long)S.FoundLate, (long long)S.Confessed, World.Corpses.Num(), (long long)S.Brawls, (long long)S.Separated);
	for (int32 c = 0; c < (int32)EGrievanceCause::Count && c < 16; ++c) { if (S.MurdersByMotive[c] > 0) { Text += FString::Printf(TEXT(" %s %lld,"), GrievanceCauseName((EGrievanceCause)c), (long long)S.MurdersByMotive[c]); } }
	return Text;
}

FArchive& operator<<(FArchive& Ar, FSimPlot& P)
{
	Ar << P.Author; Ar << P.Target; Ar << P.Helper; Ar << P.StartDay; Ar << P.Motive; Ar << P.Stage; Ar << P.Hour; Ar << P.Sightings; Ar << P.Tries; Ar << P.Next;
	return Ar;
}
FArchive& operator<<(FArchive& Ar, FSimCorpse& C)
{
	Ar << C.Npc; Ar << C.Cell.X; Ar << C.Cell.Y; Ar << C.CellMeters.X; Ar << C.CellMeters.Y; Ar << C.Day; Ar << C.Hidden;
	return Ar;
}
FArchive& operator<<(FArchive& Ar, FSimConfession& C) { Ar << C.Npc; Ar << C.Victim; Ar << C.Day; return Ar; }
