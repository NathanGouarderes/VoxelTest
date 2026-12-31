#include "Sim/SimDisaster.h"
#include "Sim/SimWorld.h"
#include "Sim/SimUtility.h"
#include "Sim/SimFire.h"
#include "Sim/SimInjury.h"
#include "Sim/SimFight.h"
#include "Sim/SimCrimeTruth.h"          // permis : ce fichier EXECUTE l'acte
#include "Sim/SimLegend.h"
#include "Sim/SimPlayerTrade.h"
#include "Random/SimSeed.h"
#include "Algo/BinarySearch.h"

// Phase 12A : le danger. Noms prefixes "Dis".
namespace
{
	constexpr int32 DisOne = 1000;

	int32 DisMinute(const FSimWorld& World) { return (int32)(World.Now / 60); }
	int32 DisToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }

	int32 DisDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
	{
		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Disaster), Use);
		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
		return (int32)Rng.RangeInt(0, Max);
	}

	int64 DisISqrt(int64 N)              // racine entiere : le meme resultat sur toutes les machines
	{
		if (N < 2) { return FMath::Max<int64>(0, N); }
		int64 X = N, Y = (X + 1) / 2;
		while (Y < X) { X = Y; Y = (X + N / X) / 2; }
		return X;
	}
	int64 DisSq(FIntPoint A, FIntPoint B) { const int64 X = (int64)A.X - B.X, Y = (int64)A.Y - B.Y; return X * X + Y * Y; }
	int32 DisMeters(FIntPoint A, FIntPoint B) { return (int32)DisISqrt(DisSq(A, B)); }
	int64 DisFloor(int64 A, int64 B) { return A >= 0 ? A / B : -((-A + B - 1) / B); }
	FIntPoint DisAt(const FSimLocation& L) { return FIntPoint(L.PositionMeters.X, L.PositionMeters.Y); }

	int32 DisLowerBuild(const FSimWorld& World, FLocationId Place) { return Algo::LowerBoundBy(World.BuildStates, Place.Value, [](const FSimBuildState& B) { return B.Place.Value; }); }
	int32 DisLowerBuried(const FSimWorld& World, FNpcId Npc) { return Algo::LowerBoundBy(World.BuriedPeople, Npc.Value, [](const FSimBuried& B) { return B.Npc.Value; }); }
	int32 DisLowerReaction(const FSimWorld& World, FNpcId Npc) { return Algo::LowerBoundBy(World.Reactions, Npc.Value, [](const FSimReaction& R) { return R.Npc.Value; }); }

	const int32* DisBox(const FDisasterRules& X, const FSimLocation& L) { return L.Kind == ELocationKind::House ? X.HouseHalfCm : X.WorkHalfCm; }

	bool DisIsBuilding(const FSimWorld& World, const FSimLocation& L)
	{
		return L.Kind == ELocationKind::House || (L.Kind == ELocationKind::Workplace && !FindParcel(World, L.Id));   // un champ n'a pas de murs
	}

	// Dans un batiment : il y est arrive, et ce n'est pas un champ ni une assemblee dehors.
	const FSimLocation* DisInside(const FSimWorld& World, const FNpcRecord& R)
	{
		const FNpcActivity& A = R.State.Activity;
		if (A.Type != ENpcActivity::None && World.Now < A.Arrive) { return nullptr; }
		if (A.Type == ENpcActivity::Ceremony || A.Type == ENpcActivity::Assembly || A.Type == ENpcActivity::Feast) { return nullptr; }
		const FSimLocation* L = FindLocation(World, A.Type == ENpcActivity::None ? R.State.CurrentLocation : A.Location);
		return L && DisIsBuilding(World, *L) ? L : nullptr;
	}

	// L'epaisseur pleine entre lui et le centre, lue sur 16 points de la ligne : les murs des batiments, et la terre.
	int32 DisProtection(const FSimWorld& World, const FInt64Vector& From, const FInt64Vector& To, const FSimLocation* Inside, TConstArrayView<const FSimLocation*> Near)
	{
		const FDisasterRules& X = World.Disaster;
		const int64 DX = To.X - From.X, DY = To.Y - From.Y, DZ = To.Z - From.Z;
		const int64 Length = DisISqrt(DX * DX + DY * DY + DZ * DZ);
		int64 Cm = 0;
		TArray<uint32, TInlineAllocator<8>> Crossed;
		// D'abord ceux que la ligne peut toucher : sinon, chacun des 16 points relirait tous les batiments.
		TArray<const FSimLocation*, TInlineAllocator<32>> Along;
		for (const FSimLocation* L : Near)
		{
			const int32* Half = DisBox(X, *L);
			const int64 LX = (int64)L->PositionMeters.X * 100, LY = (int64)L->PositionMeters.Y * 100;
			if (LX + Half[0] >= FMath::Min(From.X, To.X) && LX - Half[0] <= FMath::Max(From.X, To.X) && LY + Half[1] >= FMath::Min(From.Y, To.Y) && LY - Half[1] <= FMath::Max(From.Y, To.Y)) { Along.Add(L); }
		}
		for (int32 k = 0; k < 16; ++k)
		{
			const int64 PX = From.X + DX * (2 * k + 1) / 32, PY = From.Y + DY * (2 * k + 1) / 32, PZ = From.Z + DZ * (2 * k + 1) / 32;
			const FSimLandCell* C = World.Land.IsValid() ? World.Land->Find(SimLand::CellOfMeters((int32)DisFloor(PX, 100), (int32)DisFloor(PY, 100))) : nullptr;
			if (C && PZ < (int64)C->AltitudeM * 100 - 100) { Cm += Length / 16 * X.CellarFactor; continue; }   // sous la terre : une cave, une butte
			for (const FSimLocation* L : Along)
			{
				const int32* Half = DisBox(X, *L);
				if (FMath::Abs(PX - (int64)L->PositionMeters.X * 100) > Half[0] || FMath::Abs(PY - (int64)L->PositionMeters.Y * 100) > Half[1]
					|| PZ > (int64)L->PositionMeters.Z * 100 + Half[2] || Crossed.Contains(L->Id.Value)) { continue; }
				Crossed.Add(L->Id.Value);
				Cm += L == Inside ? X.WallCm : 2 * X.WallCm;       // un mur s'il est dedans, deux s'il est derriere
			}
		}
		return (int32)FMath::Min<int64>(X.MaxProtectionCm, Cm);
	}

	// Une foule n'est pas un point. Une assemblee de cinq cents personnes couvre douze metres : l'attaque doit le savoir.
	struct FDisCrowd { FLocationId Place; int32 Num = 0; };
	bool DisInCrowd(const FNpcRecord& R, FSimTime Now)
	{
		const FNpcActivity& A = R.State.Activity;
		return Now >= A.Arrive && (A.Type == ENpcActivity::Ceremony || A.Type == ENpcActivity::Assembly || A.Type == ENpcActivity::Feast);
	}
	void DisCrowds(const FSimWorld& World, TArray<FDisCrowd, TInlineAllocator<4>>& Out)
	{
		for (const FNpcRecord& R : World.Population)
		{
			if (!IsSimulatedNpc(R) || !DisInCrowd(R, World.Now)) { continue; }
			FDisCrowd* C = Out.FindByPredicate([&R](const FDisCrowd& Q) { return Q.Place == R.State.Activity.Location; });
			if (!C) { C = &Out.AddDefaulted_GetRef(); C->Place = R.State.Activity.Location; }
			++C->Num;
		}
	}
	FIntPoint DisStands(const FSimWorld& World, const FSimAttack& A, TConstArrayView<FDisCrowd> Crowds, const FNpcRecord& R)
	{
		FIntPoint P = NpcPositionMeters(World, R, World.Now);
		const FLocationId Place = R.State.Activity.Location;
		int32 Spread = 0;
		if (DisInCrowd(R, World.Now))
		{
			for (const FDisCrowd& C : Crowds) { if (C.Place == Place) { Spread = (int32)DisISqrt(16 + (int64)C.Num * 29 / 100); } }   // quatre metres vides au milieu, puis 0,9 m2 chacun
			for (const TPair<FLocationId, FIntPoint>& G : A.Gathered) { if (G.Key == Place) { P = G.Value; } }
		}
		else if (World.Now >= R.State.Activity.Arrive && R.State.Activity.Type != ENpcActivity::None)
		{
			const FSimLocation* L = FindLocation(World, Place);
			if (L && L->Kind == ELocationKind::Workplace && FindParcel(World, L->Id)) { Spread = World.Disaster.FieldSpreadM; }
		}
		// Sa place dans la foule vient de son numero : la meme pour deux trous a la meme minute.
		for (int32 Try = 0; Spread > 0 && Try < 8; ++Try)
		{
			const int32 X = DisDraw(World, 28, R.Identity.Id.Value, (uint64)Place.Value * 16 + Try, 2 * Spread) - Spread, Y = DisDraw(World, 29, R.Identity.Id.Value, (uint64)Place.Value * 16 + Try, 2 * Spread) - Spread;
			if (X * X + Y * Y <= Spread * Spread) { return P + FIntPoint(X, Y); }
		}
		return P;
	}

	// Ceux qu'il irait chercher : conjoint, enfants, parents.
	void DisKin(const FSimWorld& World, const FNpcRecord& R, TArray<FNpcId, TInlineAllocator<16>>& Out)
	{
		if (R.State.Spouse.IsValid()) { Out.Add(R.State.Spouse); }
		if (const TArray<uint32>* Children = World.ChildrenByParent.Find(R.Identity.Id.Value)) { for (const uint32 C : *Children) { Out.Add(FNpcId(C)); } }
		if (R.Identity.Mother.IsValid()) { Out.Add(R.Identity.Mother); }
		if (R.Identity.Father.IsValid()) { Out.Add(R.Identity.Father); }
	}

	// Ou il le CROIT, pas ou il est : la nuit chez lui, le jour a son travail, un petit a la maison.
	FLocationId DisSupposedPlace(const FSimWorld& World, const FNpcRecord& O)
	{
		const int32 Hour = (int32)(TimeOfDay(World.Now) / SimTime::Hour);
		const FLocationId Work = O.GetAgeYears(World.Now) >= 14 ? FindWorkplaceOf(World, O) : FLocationId();
		return Hour >= 8 && Hour < 18 && Work.IsValid() ? Work : O.State.Home;
	}

	bool DisCanMove(const FSimWorld& World, const FNpcRecord& R)
	{
		return !IsBedridden(World, R.Identity.Id) && !FindBuried(World, R.Identity.Id) && !(World.Sentences.Num() > 0 && FindHeld(World, R.Identity.Id));
	}

	FSimReaction& DisReactionOf(FSimWorld& World, FNpcId Npc)
	{
		const int32 At = DisLowerReaction(World, Npc);
		if (!World.Reactions.IsValidIndex(At) || World.Reactions[At].Npc != Npc) { FSimReaction R; R.Npc = Npc; World.Reactions.Insert(R, At); }
		return World.Reactions[At];
	}

	// Le plus sur qu'il CONNAISSE : le refuge du village, sa maison, sinon le lieu solide le plus proche hors du danger.
	FLocationId DisShelter(const FSimWorld& World, const FNpcRecord& R, FIntPoint Here, FIntPoint Center, int64 ZoneSq)
	{
		int32 Seen = 0, Hit = 0;
		if (World.BuildStates.Num() > 0)
		{
			for (const FSimLocation& L : World.Locations)
			{
				if (L.Kind != ELocationKind::House || DisSq(DisAt(L), Here) > 100 * 100) { continue; }
				++Seen;
				Hit += IsPlaceUsable(World, L.Id) ? 0 : 1;
			}
		}
		const bool bLeaves = Seen >= 4 && Hit * 2 > Seen;        // plus de la moitie des maisons qu'il voit : il quitte le village
		const FLocationId HomeId = EffectiveHome(World, R);
		if (!bLeaves)
		{
			for (const FLocationId Known : { World.Refuge.Place, HomeId })
			{
				const FSimLocation* L = FindLocation(World, Known);
				if (L && DisSq(DisAt(*L), Center) > ZoneSq && IsPlaceUsable(World, Known)) { return Known; }
			}
		}
		FLocationId Best;
		int64 BestSq = MAX_int64;
		for (const FSimLocation& L : World.Locations)
		{
			const int64 Away = DisSq(DisAt(L), Center);
			if (Away <= ZoneSq || L.Kind == ELocationKind::Cart || !IsPlaceUsable(World, L.Id)) { continue; }
			const int64 D = bLeaves ? -Away : DisSq(DisAt(L), Here);
			if (D < BestSq) { BestSq = D; Best = L.Id; }          // a egalite, le plus petit numero
		}
		return Best.IsValid() ? Best : HomeId;
	}

	bool DisIsCalm(const FSimWorld& World, const FNpcRecord& R)
	{
		const FSimJobDef* Job = FindJob(World, R.State.Job);
		return R.Identity.Id == World.Assembly.Mayor || (Job && Job->bClergy) || World.Offices.ContainsByPredicate([&R](const FSimOffice& O) { return O.Npc == R.Identity.Id; })
			|| World.Legends.Exploits.ContainsByPredicate([&R](const FSimExploit& E) { return E.Hero == R.Identity.Id; });
	}

	bool DisIsDeaf(const FSimWorld& World, FNpcId Npc) { const FSimReaction* Q = FindReaction(World, Npc); return Q && Q->DeafUntil > DisMinute(World); }

	struct FDisVoice { FNpcId Npc; FIntPoint At; };

	// Ceux que l'on ecoute, et qui ne fuient pas eux-memes : maire, clerge, sergents, heros.
	void DisVoices(const FSimWorld& World, FIntPoint Center, int32 Meters, TArray<FDisVoice>& Out)
	{
		for (const FNpcRecord& R : World.Population)
		{
			if (!IsSimulatedNpc(R) || R.State.Activity.Type == ENpcActivity::Flee || R.State.Activity.Type == ENpcActivity::Sleep || !DisIsCalm(World, R) || !DisCanMove(World, R)) { continue; }
			const FIntPoint P = NpcPositionMeters(World, R, World.Now);
			if (DisSq(P, Center) <= (int64)Meters * Meters) { Out.Add({ R.Identity.Id, P }); }
		}
	}

	int32 DisVoice(const FSimWorld& World, FNpcId Me, FIntPoint Here, TConstArrayView<FDisVoice> Voices)
	{
		const int64 M = World.Disaster.CalmMeters;
		for (const FDisVoice& V : Voices)
		{
			if (V.Npc != Me && DisSq(V.At, Here) <= M * M && GetOpinion(World, Me, V.Npc, World.Now) >= -10) { return World.Disaster.CalmFear; }
		}
		return 0;
	}

	bool DisAuthorAt(const FSimWorld& World, FNpcId Author, FIntPoint& Out)
	{
		if (!Author.IsValid()) { return false; }
		for (const FSimSeenPlayer& P : World.PlayersNear) { if (P.Npc == Author) { Out = P.Meters; return true; } }
		const FNpcRecord* A = World.FindNpc(Author);
		if (!A || !IsSimulatedNpc(*A)) { return false; }
		Out = NpcPositionMeters(World, *A, World.Now);
		return true;
	}

	void DisScheduleCrowd(FSimWorld& World, int32 Minutes)
	{
		World.CrowdUntilMinute = FMath::Max(World.CrowdUntilMinute, DisMinute(World) + Minutes);
		if (World.CrowdAt != 0) { return; }                      // une seule vague par minute, quoi qu'il arrive
		World.CrowdAt = World.Now + 60;
		ScheduleEvent(World, World.CrowdAt, ESimEventType::Rescue, FNpcId());
	}

	// ---------- Choisir, vite ----------
	void DisReact(FSimWorld& World, const FSimPendingReaction& P)
	{
		const FDisasterRules& X = World.Disaster;
		const FNpcRecord* R = World.FindNpc(P.Npc);
		if (!R || !IsSimulatedNpc(*R) || !DisCanMove(World, *R)) { return; }
		const FIntPoint Here = NpcPositionMeters(World, *R, World.Now), Center(P.X, P.Y);
		const int32 Age = R->GetAgeYears(World.Now), Courage = PersonalityAt(World, *R, EPersonalityAxis::Courage);
		const FSimReaction* Before = FindReaction(World, P.Npc);
		const bool bJustFroze = Before && Before->FrozeMinute != 0 && Before->FrozeMinute >= DisMinute(World) - X.FreezeRestMinutes;
		const int32 First = Before && Before->Times > 0 ? 0 : 100;
		const int32 Voice = P.Voice;
		const int32 Fear = FMath::Clamp(P.Fear + First + Voice - Courage * 3 - (World.Refuge.Place.IsValid() ? 80 : 0), 0, DisOne);
		const uint64 Key = P.Npc.Value, When = (uint64)DisMinute(World);
		int32 S[(int32)EReaction::Count] = {};
		int32 T[(int32)EReaction::Count][(int32)EReactTerm::Count] = {};
		auto Add = [&S, &T](EReaction Choice, EReactTerm Term, int32 V) { S[(int32)Choice] += V; T[(int32)Choice][(int32)Term] += V; };

		// Fuir.
		Add(EReaction::Flee, EReactTerm::Fear, Fear);
		Add(EReaction::Flee, EReactTerm::Exit, DisInside(World, *R) ? 60 : 160);
		// Se cacher : un abri debout, a moins de 40 m.
		FLocationId Hole;
		int64 HoleSq = 40 * 40 + 1;
		for (const FSimLocation& L : World.Locations)
		{
			const int64 D = DisSq(DisAt(L), Here);
			if (D < HoleSq && DisIsBuilding(World, L) && IsPlaceUsable(World, L.Id)) { HoleSq = D; Hole = L.Id; }
		}
		if (Hole.IsValid())
		{
			Add(EReaction::Hide, EReactTerm::Fear, Fear * 7 / 10);
			Add(EReaction::Hide, EReactTerm::Shelter, 240 - 5 * (int32)DisISqrt(HoleSq));
		}
		// Chercher les siens : le lien x le danger SUPPOSE. Il peut courir vers une maison vide.
		FNpcId Sought;
		FLocationId SoughtAt;
		int32 BestPull = 0, BestSupposed = 0;
		TArray<FNpcId, TInlineAllocator<16>> Kin;
		DisKin(World, *R, Kin);
		for (const FNpcId K : Kin)
		{
			const FNpcRecord* O = World.FindNpc(K);
			if (!O || !IsBelievedNpc(World, *O)) { continue; }
			const FLocationId At = DisSupposedPlace(World, *O);
			const FSimLocation* L = FindLocation(World, At);
			if (!L || DisSq(DisAt(*L), Here) < 15 * 15) { continue; }   // il est la, sous ses yeux
			const int32 Zone = FMath::Max(1, P.RadiusM * 3 + X.SightMeters);
			const int32 Supposed = FMath::Clamp(DisOne - DisOne * DisMeters(DisAt(*L), Center) / Zone, 0, DisOne);
			const int32 OAge = O->GetAgeYears(World.Now);
			const int32 Bond = FMath::Clamp(GetOpinion(World, P.Npc, K, World.Now), 0, 100) * 6 + (OAge < 8 ? 1300 : OAge < 16 ? 900 : 350);
			const int32 Pull = Bond * Supposed / DisOne;
			if (Pull > BestPull) { BestPull = Pull; BestSupposed = Supposed; Sought = K; SoughtAt = At; }
		}
		if (Sought.IsValid() && Age >= 12)
		{
			Add(EReaction::SeekKin, EReactTerm::Bond, BestPull);
			Add(EReaction::SeekKin, EReactTerm::Supposed, BestSupposed / 10);
			Add(EReaction::SeekKin, EReactTerm::Courage, Courage);
		}
		else if (Sought.IsValid()) { Add(EReaction::SeekKin, EReactTerm::Bond, 700); }   // un petit court vers ses parents
		// Aider un blesse que l'on voit.
		FNpcId Wounded;
		if (Age >= 14)
		{
			int32 Best = MIN_int32;
			for (const FSimInjury& I : World.Injuries)
			{
				if (I.StartMinute < DisMinute(World) - 60 || I.Severity < (uint8)EWoundSeverity::Strong || I.Npc == P.Npc) { continue; }
				const FNpcRecord* O = World.FindNpc(I.Npc);
				if (!O || !IsSimulatedNpc(*O) || FindBuried(World, I.Npc) || DisSq(NpcPositionMeters(World, *O, World.Now), Here) > (int64)X.HelpMeters * X.HelpMeters) { continue; }
				const int32 Pull = GetOpinion(World, P.Npc, I.Npc, World.Now) * 3 + I.Severity * 60;
				if (Pull > Best) { Best = Pull; Wounded = I.Npc; }
			}
			if (Wounded.IsValid())
			{
				Add(EReaction::Help, EReactTerm::Kindness, 520 + PersonalityAt(World, *R, EPersonalityAxis::Loyalty) + PersonalityAt(World, *R, EPersonalityAxis::Sociability) + ValueAt(World, *R, ESimValue::Family));
				Add(EReaction::Help, EReactTerm::Bond, Best);
				Add(EReaction::Help, EReactTerm::Courage, Courage * 2);
			}
		}
		// L'auteur est tout pres.
		FIntPoint AuthorAt;
		if (P.Author != P.Npc && DisAuthorAt(World, P.Author, AuthorAt) && DisSq(AuthorAt, Here) <= (int64)X.AuthorMeters * X.AuthorMeters)
		{
			Add(EReaction::Beg, EReactTerm::Fear, Fear * 8 / 10);
			Add(EReaction::Beg, EReactTerm::Exit, DisInside(World, *R) ? 250 : 60);
			if (Age >= 18)
			{
				const FSimFaith* F = FaithOf(World, *R);
				Add(EReaction::Fight, EReactTerm::Courage, Courage * 7);
				Add(EReaction::Fight, EReactTerm::School, F && PowerOfSchool(World, F->School) == EPowerSource::Ki ? 200 : 0);
				Add(EReaction::Fight, EReactTerm::Bond, Wounded.IsValid() ? 200 : 0);
			}
		}
		// Rester fige, une minute au plus.
		if (Fear > 800 && !bJustFroze)
		{
			Add(EReaction::Freeze, EReactTerm::Fear, 350 + (Fear - 800) * 3);
			Add(EReaction::Freeze, EReactTerm::FirstTime, First * 2);
			Add(EReaction::Freeze, EReactTerm::Courage, -Courage * 3);
		}

		int32 Best = (int32)EReaction::Flee;
		for (int32 k = 1; k < (int32)EReaction::Count; ++k)
		{
			if (S[k] <= 0) { continue; }
			Add((EReaction)k, EReactTerm::Chance, DisDraw(World, 20 + k, Key, When, 90));
			if (S[k] > S[Best]) { Best = k; }
		}
		if (Fear < 250 && S[Best] < 450) { return; }             // il a entendu, il leve la tete, il reprend

		const EReaction Choice = (EReaction)Best;
		FSimActivityChoice C;
		C.Type = ENpcActivity::React;
		C.Location = R->State.Activity.Type != ENpcActivity::None && World.Now >= R->State.Activity.Arrive ? R->State.Activity.Location : R->State.CurrentLocation;
		FNpcId For;
		switch (Choice)
		{
		case EReaction::Flee:
		{
			const int64 Zone = (int64)FMath::Max(1, P.RadiusM) * 3;
			C.Type = ENpcActivity::Flee;
			C.Location = DisShelter(World, *R, Here, Center, Zone * Zone);
			C.DurationMinutes = P.bFalse ? X.FalseMinutes : World.Mind.FleeMinutes;
			break;
		}
		case EReaction::Hide:    C.Location = Hole; C.DurationMinutes = P.bFalse ? X.FalseMinutes / 2 : 60; break;
		case EReaction::SeekKin: C.Location = SoughtAt; C.DurationMinutes = 20; For = Sought; break;
		case EReaction::Help:    C.DurationMinutes = 45; For = Wounded; break;
		case EReaction::Beg:
		case EReaction::Fight:   C.DurationMinutes = 5; For = P.Author; break;
		default:                 C.DurationMinutes = 1; break;
		}
		const FLocationId Home = R->State.Home;
		InterruptActivity(World, P.Npc);
		if (FNpcRecord* Rw = World.FindNpc(P.Npc))
		{
			FNpcNeed& Stress = Rw->Needs[(int32)ENeed::Stress];
			Stress.SetValue(Stress.ValueAt(World.Now) + World.Mind.FleeStress * Fear / DisOne, World.Now);
		}
		FSimReaction& Row = DisReactionOf(World, P.Npc);
		Row.Minute = DisMinute(World);
		Row.Where = C.Location;
		Row.For = For;
		Row.Choice = (uint8)Choice;
		Row.Times = (uint8)FMath::Min(255, Row.Times + 1);
		Row.bFalse = P.bFalse;
		if (Choice == EReaction::Freeze) { Row.FrozeMinute = Row.Minute; }
		for (int32 k = 0; k < (int32)EReaction::Count; ++k) { Row.Score[k] = (int16)FMath::Clamp(S[k], -32000, 32000); }
		for (int32 k = 0; k < (int32)EReactTerm::Count; ++k) { Row.Terms[k] = (int16)FMath::Clamp(T[Best][k], -32000, 32000); }
		++World.DisasterStats.Reactions[Best];
		if (Voice != 0) { ++World.DisasterStats.Calmed; }
		if (P.bFalse) { ++World.DisasterStats.FalseFled; }
		BeginChosenActivity(World, P.Npc, C);
		if (Choice == EReaction::Flee) { DisScheduleCrowd(World, X.CrowdMinutes); }
		if (Choice == EReaction::SeekKin && World.DisasterStats.Parent.IsEmpty())
		{
			const FNpcRecord* O = World.FindNpc(For);
			const FSimLocation* L = FindLocation(World, SoughtAt);
			if (O && O->GetAgeYears(World.Now) < 16 && Age >= 18 && L)
			{
				World.DisasterStats.Parent = FString::Printf(TEXT("jour %d : %u (%d ans) court vers le danger chercher %u (%d ans). Il le croit %s, a %d m. Sa peur valait %d, ce lien %d."),
					DisToday(World), P.Npc.Value, Age, For.Value, O->GetAgeYears(World.Now), SoughtAt == Home ? TEXT("a la maison") : TEXT("ailleurs"), DisMeters(DisAt(*L), Here), Fear, BestPull);
			}
		}
	}

	// Une fois par minute : voir au moins trois personnes fuir vaut un danger de moitie. Par case de 16 m, jamais par paire.
	void DisCrowd(FSimWorld& World)
	{
		const FDisasterRules& X = World.Disaster;
		const int32 Now = DisMinute(World);
		auto CellOf = [&X](FIntPoint P) { return FIntPoint((int32)DisFloor(P.X, X.CrowdCell), (int32)DisFloor(P.Y, X.CrowdCell)); };
		TMap<FIntPoint, int32> Fleers;                         // recherche seulement
		int32 Num = 0;
		bool bFalse = false;
		for (const FSimReaction& Q : World.Reactions)
		{
			if (Q.Choice != (uint8)EReaction::Flee || Q.Minute < Now - X.CrowdMinutes) { continue; }
			const FNpcRecord* R = World.FindNpc(Q.Npc);
			if (!R || R->State.Activity.Type != ENpcActivity::Flee) { continue; }
			++Fleers.FindOrAdd(CellOf(NpcPositionMeters(World, *R, World.Now)));
			bFalse |= Q.bFalse != 0;
			++Num;
		}
		if (Num < X.FleersNeeded) { return; }
		for (const FNpcRecord& R : World.Population)
		{
			const ENpcActivity Type = R.State.Activity.Type;
			if (!IsSimulatedNpc(R) || Type == ENpcActivity::Flee || Type == ENpcActivity::Sleep || Type == ENpcActivity::React || Type == ENpcActivity::Trapped) { continue; }
			const FSimReaction* Mine = FindReaction(World, R.Identity.Id);
			if (Mine && Mine->Minute >= Now - 30) { continue; }    // il a deja choisi
			const FIntPoint Cell = CellOf(NpcPositionMeters(World, R, World.Now));
			int32 Seen = 0;
			for (int32 dy = -1; dy <= 1; ++dy) { for (int32 dx = -1; dx <= 1; ++dx) { Seen += Fleers.FindRef(Cell + FIntPoint(dx, dy)); } }
			if (Seen < X.FleersNeeded) { continue; }
			FSimPendingReaction Q;
			Q.Npc = R.Identity.Id;
			Q.X = World.LastDanger.X; Q.Y = World.LastDanger.Y;
			Q.RadiusM = 5;
			Q.Fear = X.SecondHand * FMath::Min(Seen, X.FleersMax) / X.FleersMax;
			Q.bFalse = bFalse ? 1 : 0;
			World.PendingReactions.Add(Q);
			++World.DisasterStats.Contagion;
		}
	}

	// ---------- Les batiments ----------
	void DisHit(FSimWorld& World, int32 Index, FAttackResult& Out, int32 Known = -1, bool bOld = false, EBuildState AtLeast = EBuildState::Intact)
	{
		const FDisasterRules& X = World.Disaster;
		const FLocationId Id = World.Locations[Index].Id;
		const int32 At = DisLowerBuild(World, Id);
		const bool bHad = World.BuildStates.IsValidIndex(At) && World.BuildStates[At].Place == Id;
		const int32 Old = bHad ? World.BuildStates[At].Missing : 0;
		const int32 Missing = Known >= 0 ? FMath::Min(DisOne, Known) : MissingPerMille(World, World.Locations[Index], bHad ? World.BuildStates[At].Repaired : 0);
		const uint8 OldState = bHad ? World.BuildStates[At].State : 0;
		if (Missing <= Old && (uint8)AtLeast <= OldState) { return; }
		if (!bHad) { FSimBuildState New; New.Place = Id; World.BuildStates.Insert(New, At); }
		FSimBuildState& B = World.BuildStates[At];
		const EBuildState Now = (EBuildState)FMath::Max3((uint8)BuildStateOf(X, Missing), (uint8)AtLeast, OldState);
		const bool bWasUsable = B.State < (uint8)EBuildState::Uninhabitable;
		B.Missing = (uint16)FMath::Max(Missing, Old);
		B.State = (uint8)Now;
		B.ReadyDay = Now >= EBuildState::Damaged ? DisToday(World) + X.RepairDays + Missing * X.RepairDaysPerMille / DisOne : 0;
		const int32 Ready = B.ReadyDay;
		++Out.Buildings;
		// Ce qui etait dedans : la part de ce qui tenait encore debout. L'argent, en metal, reste sous les pierres.
		if (!bOld && Missing > Old) { BreakStock(World, Id, (Missing - Old) * DisOne / FMath::Max(1, DisOne - Old)); }   // un vieux trou a deja casse ce qu'il devait casser
		if (Now >= EBuildState::Uninhabitable && World.Locations[Index].Kind == ELocationKind::House)
		{
			Out.Homes += bWasUsable ? 1 : 0;
			LoseHome(World, Id, Ready, Missing);
		}
	}

	void DisBury(FSimWorld& World, FNpcId Npc, FLocationId Building, bool bDead, EWoundSeverity Severity, uint32 Crater, int32 Depth = 0)
	{
		const FDisasterRules& X = World.Disaster;
		const int32 At = DisLowerBuried(World, Npc);
		if (World.BuriedPeople.IsValidIndex(At) && World.BuriedPeople[At].Npc == Npc) { return; }
		FSimBuried B;
		B.Npc = Npc;
		B.Building = Building;
		B.SinceMinute = DisMinute(World);
		B.DepthCm = (uint16)(Depth > 0 ? FMath::Clamp(Depth, X.DepthMinCm / 2, 1000) : X.DepthMinCm + DisDraw(World, 5, Npc.Value, Crater, X.DepthMaxCm - X.DepthMinCm));
		B.NeedLitres = (int32)B.DepthCm * X.LitresPerMetre / 100;
		B.Severity = (uint8)Severity;
		B.bDead = bDead ? 1 : 0;
		B.DeathMinute = bDead ? B.SinceMinute : B.SinceMinute + BuriedMinutes(DisDraw(World, 6, Npc.Value, Crater, 9999), Severity == EWoundSeverity::Grave);
		if (!bDead) { InterruptActivity(World, Npc); }
		World.BuriedPeople.Insert(B, At);
		if (bDead) { return; }
		ScheduleEvent(World, (FSimTime)B.DeathMinute * 60 + World.Now % 60, ESimEventType::Rescue, Npc);
		BeginChosenActivity(World, Npc, TrappedActivity(World, *World.FindNpc(Npc)));
	}

	void DisAddBody(FSimWorld& World, FNpcId Npc, FIntPoint P, bool bSeen)
	{
		FSimBody B;
		B.Npc = Npc;
		B.X = P.X; B.Y = P.Y;
		B.Minute = DisMinute(World);
		B.CoveredMinute = B.Minute + (bSeen ? 3 + DisDraw(World, 7, Npc.Value, (uint64)B.Minute, 12) : 24 * 60);
		World.Bodies.Add(B);
	}

	void DisFree(FSimWorld& World, int32 At, FNpcId By)
	{
		const FSimBuried B = World.BuriedPeople[At];
		World.BuriedPeople.RemoveAt(At);
		const FSimLocation* L = FindLocation(World, B.Building);
		const FIntPoint P = L ? DisAt(*L) : FIntPoint::ZeroValue;
		if (B.bDead) { DisAddBody(World, B.Npc, P, true); RevealDeath(World, B.Npc, By); return; }
		++World.DisasterStats.Freed;
		const int32 Hours = (DisMinute(World) - B.SinceMinute) / 60;
		// Tous ceux qui creusent la, pas seulement le dernier.
		TArray<FNpcId, TInlineAllocator<8>> Diggers;
		for (const FNpcRecord& R : World.Population)
		{
			if (IsSimulatedNpc(R) && R.State.Activity.Type == ENpcActivity::Rescue && R.State.Activity.Location == B.Building && World.Now >= R.State.Activity.Arrive) { Diggers.Add(R.Identity.Id); }
		}
		if (By.IsValid()) { Diggers.AddUnique(By); }
		const FLocationId Home = World.FindNpc(B.Npc)->State.Home;
		for (const FNpcId D : Diggers)
		{
			AddService(World, B.Npc, D, EServiceKind::Defence, 60);
			WitnessFact(World, B.Npc, EFactType::SavedLife, D, B.Npc.Value);
			WitnessHome(World, Home, EFactType::SavedLife, D, B.Npc.Value);
		}
		if (By.IsValid()) { NoteExploit(World, By, EExploit::SavedFromRubble); }
		if (Hours >= 48) { NoteExploit(World, B.Npc, EExploit::SurvivedAlone); }
		if (World.DisasterStats.Freeing.IsEmpty() || Hours > World.DisasterStats.FreeingHours)
		{
			World.DisasterStats.FreeingHours = Hours;
			World.DisasterStats.Freeing = FString::Printf(TEXT("jour %d : %u (%d ans) sort vivant apres %d heures sous %d cm de gravats, degage par %d personnes."),
				DisToday(World), B.Npc.Value, World.FindNpc(B.Npc)->GetAgeYears(World.Now), Hours, (int32)B.DepthCm, Diggers.Num());
		}
		AddFeeling(World, B.Npc, EEmotion::Fear, 700, EFeelingCause::Buried, 0);
		AddPhobia(World, B.Npc, EPhobiaKind::Place, SimLand::CellOfMeters(P.X, P.Y), 1, 150);
		InterruptActivity(World, B.Npc);
		if (B.Severity != 0) { AddInjury(World, B.Npc, (EFightPart)DisDraw(World, 8, B.Npc.Value, (uint64)B.SinceMinute, 3), (EWoundSeverity)B.Severity, EFightWeapon::Rubble); }
		if (!World.FindNpc(B.Npc)->State.bAlive) { return; }
		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Disaster), SimSeed::Combine(B.Npc.Value, (uint64)DisMinute(World))));
		StartNextActivity(World, B.Npc, Rng);
	}

	// Ou CE chercheur croit que l'on est enseveli. Les appels, les voisins et les heures qui passent finissent par le dire.
	FLocationId DisWhereToDig(const FSimWorld& World, const FNpcRecord& R, const FSimBuried& B, const FNpcRecord& O)
	{
		const int32 Hours = FMath::Max(0, DisMinute(World) - B.SinceMinute) / 60;
		const int32 Knows = 550 + Hours * 25 - (B.bDead ? 200 : 0);
		if (DisDraw(World, 9, SimSeed::Combine(R.Identity.Id.Value, B.Npc.Value), (uint64)(Hours / 3)) < Knows) { return B.Building; }
		const FLocationId Guess = O.State.Home != B.Building ? O.State.Home : FindWorkplaceOf(World, O);
		return Guess.IsValid() && !IsPlaceUsable(World, Guess) ? Guess : B.Building;
	}

	void DisWitness(FSimWorld& World, const FSimAttack& A, FIntPoint Center, TConstArrayView<int32> Seeing)
	{
		if (!A.Author.IsValid()) { return; }
		const FDisasterRules& X = World.Disaster;
		FIntPoint From;
		const bool bThere = DisAuthorAt(World, A.Author, From);
		const int32 Light = SimUtility::Daylight(TimeOfDay(World.Now));
		const uint32 Cell = PackFactCell(Center);
		for (const int32 i : Seeing)
		{
			const FNpcRecord& R = World.Population[i];
			const FNpcId Me = R.Identity.Id;
			if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 5 || Me == A.Author || FindBuried(World, Me)) { continue; }
			const int32 D = bThere ? DisMeters(NpcPositionMeters(World, R, World.Now), From) : MAX_int32;
			if (D <= 150)
			{
				// Lumiere, distance, habitude, tenue, aura : une grande energie trahit meme un masque.
				const bool bHeardOf = FactsOf(World, Me).ContainsByPredicate([&A](const FSimFact& F) { return F.Subject == A.Author; });
				const int32 Habit = FMath::Min(250, FMath::Abs(GetOpinion(World, Me, A.Author, World.Now)) * 5 + (bHeardOf ? 100 : 0));
				const int32 Score = Light / 4 + 300 * (150 - D) / 150 + Habit + ((A.Flags & AttackFlag::Masked) ? 0 : 150) + FMath::Min(350, A.Energy / 10);
				if (Score >= X.RecogniseFrom) { WitnessFact(World, Me, EFactType::Razed, A.Author, Cell, FMath::Min(DisOne, Score)); ++World.DisasterStats.Recognised; continue; }
			}
			// Il n'a rien reconnu. Certains nomment celui qu'ils detestent deja ; ils peuvent se tromper.
			if (DisDraw(World, 10, Me.Value, Cell) >= 60) { continue; }
			const FSimGrievance* Worst = nullptr;
			for (const FSimGrievance& G : World.Grievances) { if (G.Holder == Me && G.Target != Me && (!Worst || G.Force > Worst->Force)) { Worst = &G; } }
			if (!Worst) { continue; }
			const FNpcId Suspect = Worst->Target;
			const FNpcRecord* Sus = World.FindNpc(Suspect);
			if (!Sus || Sus->GetAgeYears(World.Now) < 16) { continue; }   // personne n'accuse un enfant
			WitnessFact(World, Me, EFactType::Razed, Suspect, Cell, 320);
			World.DisasterStats.Wrong += Suspect != A.Author ? 1 : 0;
		}
	}
}

// =====================================================================
//  Fonctions pures
// =====================================================================
int32 AttackRow(const FDisasterRules& X, int64 D, int32 Radius)
{
	const int64 R = FMath::Max(1, Radius);
	return D <= R ? 0 : D * DisOne <= R * X.GraveUpTo ? 1 : D * DisOne <= R * X.WoundUpTo ? 2 : 3;
}

int32 BuriedMinutes(int32 Draw, bool bGrave)
{
	// Part encore vivante (sur 10 000) a chaque heure ; entre deux points, une droite.
	static const int32 Hour[] = { 0, 6, 24, 48, 72, 120 }, Alive[] = { 10000, 7000, 4500, 2000, 500, 0 };
	int32 k = 0;
	while (k < 4 && Draw < Alive[k + 1]) { ++k; }
	const int32 Minutes = Hour[k] * 60 + (Alive[k] - Draw) * (Hour[k + 1] - Hour[k]) * 60 / FMath::Max(1, Alive[k] - Alive[k + 1]);
	return FMath::Max(1, bGrave ? Minutes / 2 : Minutes);
}

int32 MissingPerMille(const FSimWorld& World, const FSimLocation& L, uint32 After)
{
	const int32* Half = DisBox(World.Disaster, L);
	const int64 CX = (int64)L.PositionMeters.X * 100, CY = (int64)L.PositionMeters.Y * 100, CZ = (int64)L.PositionMeters.Z * 100;
	TArray<const FSimCrater*, TInlineAllocator<16>> Near;
	for (const FSimCrater& C : World.Craters)
	{
		const int64 Reach = (int64)C.RadiusCm + FMath::Max(Half[0], Half[1]);
		if (C.Id > After && !(C.Flags & AttackFlag::OnlyHole) && FMath::Abs(C.X - CX) <= Reach && FMath::Abs(C.Y - CY) <= Reach) { Near.Add(&C); }
	}
	if (Near.Num() == 0) { return 0; }
	int32 Gone = 0;
	for (int32 z = 0; z < 4; ++z)
	{
		for (int32 y = 0; y < 5; ++y)
		{
			for (int32 x = 0; x < 6; ++x)
			{
				const int64 PX = CX - Half[0] + (2 * x + 1) * Half[0] / 6, PY = CY - Half[1] + (2 * y + 1) * Half[1] / 5, PZ = CZ + (2 * z + 1) * Half[2] / 8;
				for (const FSimCrater* C : Near)
				{
					const int64 DX = PX - C->X, DY = PY - C->Y, DZ = PZ - C->Z;
					if (DX * DX + DY * DY + DZ * DZ <= (int64)C->RadiusCm * C->RadiusCm) { ++Gone; break; }
				}
			}
		}
	}
	return Gone * DisOne / 120;
}

EBuildState BuildStateOf(const FDisasterRules& X, int32 Missing)
{
	return Missing >= X.DestroyedFrom ? EBuildState::Destroyed : Missing >= X.UninhabitableFrom ? EBuildState::Uninhabitable : Missing >= X.DamagedFrom ? EBuildState::Damaged : EBuildState::Intact;
}

EBuildState StateFromVoxels(const FDisasterRules& X, int32 Margin, int32 Roof)
{
	return Roof >= X.RoofOpenFrom ? EBuildState::Uninhabitable : Margin < X.DangerousMargin ? EBuildState::Dangerous : EBuildState::Intact;
}

bool NoteOldDamage(FSimWorld& World, FLocationId Place, int32 MissingPerMille, EBuildState AtLeast)
{
	const int32 Index = World.Locations.IndexOfByPredicate([Place](const FSimLocation& L) { return L.Id == Place; });
	if (!DisasterOn(World) || !World.Locations.IsValidIndex(Index) || !DisIsBuilding(World, World.Locations[Index]) || (MissingPerMille <= 0 && AtLeast == EBuildState::Intact)) { return false; }
	FAttackResult Out;
	DisHit(World, Index, Out, MissingPerMille, true, AtLeast);
	return Out.Buildings > 0;
}

// =====================================================================
//  Lire
// =====================================================================
bool DisasterOn(const FSimWorld& World) { return World.Disaster.bEnabled && World.bDailyLifeEnabled; }

const FSimBuildState* FindBuildState(const FSimWorld& World, FLocationId Place)
{
	if (World.BuildStates.Num() == 0) { return nullptr; }
	const int32 At = DisLowerBuild(World, Place);
	return World.BuildStates.IsValidIndex(At) && World.BuildStates[At].Place == Place ? &World.BuildStates[At] : nullptr;
}

bool IsPlaceUsable(const FSimWorld& World, FLocationId Place)
{
	const FSimBuildState* B = FindBuildState(World, Place);
	return !B || B->State < (uint8)EBuildState::Uninhabitable;
}

const FSimBuried* FindBuried(const FSimWorld& World, FNpcId Npc)
{
	if (World.BuriedPeople.Num() == 0) { return nullptr; }
	const int32 At = DisLowerBuried(World, Npc);
	return World.BuriedPeople.IsValidIndex(At) && World.BuriedPeople[At].Npc == Npc ? &World.BuriedPeople[At] : nullptr;
}

const FSimReaction* FindReaction(const FSimWorld& World, FNpcId Npc)
{
	if (World.Reactions.Num() == 0) { return nullptr; }
	const int32 At = DisLowerReaction(World, Npc);
	return World.Reactions.IsValidIndex(At) && World.Reactions[At].Npc == Npc ? &World.Reactions[At] : nullptr;
}

FSimActivityChoice TrappedActivity(const FSimWorld& World, const FNpcRecord& R)
{
	FSimActivityChoice C;
	const FSimBuried* B = FindBuried(World, R.Identity.Id);
	C.Type = ENpcActivity::Trapped;
	C.Location = B ? B->Building : R.State.CurrentLocation;
	C.DurationMinutes = 6 * 60;
	return C;
}

// =====================================================================
//  L'attaque
// =====================================================================
FAttackResult ApplyAttack(FSimWorld& World, const FSimAttack& A)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_Attack);
	FAttackResult Out;
	const FDisasterRules& X = World.Disaster;
	const int32 Radius = X.MaxAttackRadiusCm > 0 ? FMath::Min(A.RadiusCm, X.MaxAttackRadiusCm) : A.RadiusCm;
	if (Radius <= 0) { return Out; }

	// 1. Le trou.
	ApplyCrater(World, A.CenterCm, Radius);
	if (!DisasterOn(World)) { return Out; }
	if (Radius >= X.MinCraterCm)
	{
		FSimCrater C;
		C.X = A.CenterCm.X; C.Y = A.CenterCm.Y; C.Z = (int32)A.CenterCm.Z;
		C.RadiusCm = Radius;
		C.Minute = DisMinute(World);
		C.Kind = A.Kind;
		C.Flags = A.Flags & AttackFlag::OnlyHole;
		// Creuser longtemps au meme endroit : un trou contenu dans un autre n'ajoute rien.
		const bool bInside = World.Craters.ContainsByPredicate([&C](const FSimCrater& O)
		{
			const int64 Room = (int64)O.RadiusCm - C.RadiusCm, DX = O.X - C.X, DY = O.Y - C.Y, DZ = (int64)O.Z - C.Z;
			return Room >= 0 && O.FilledCm == 0 && O.Flags <= C.Flags && DX * DX + DY * DY + DZ * DZ <= Room * Room;
		});
		// Mais si l'on a repare la depuis, il compte de nouveau.
		if (!bInside || World.BuildStates.ContainsByPredicate([](const FSimBuildState& B) { return B.Repaired != 0; }))
		{
			if (World.Craters.Num() >= X.KeepCraters)              // le plus petit s'oublie ; les batiments ont deja garde leur etat
			{
				int32 Least = 0;
				for (int32 k = 1; k < World.Craters.Num(); ++k) { if (World.Craters[k].RadiusCm < World.Craters[Least].RadiusCm) { Least = k; } }
				World.Craters.RemoveAt(Least);
			}
			C.Id = ++World.LastCrater;
			World.Craters.Add(C);
			Out.Crater = C.Id;
		}
	}
	if (A.Flags & AttackFlag::OnlyHole) { return Out; }
	++World.DisasterStats.Attacks;
	const FIntPoint Center((int32)DisFloor(A.CenterCm.X, 100), (int32)DisFloor(A.CenterCm.Y, 100));
	const int32 RadiusM = FMath::Max(1, Radius / 100);
	const uint64 Key = SimSeed::Combine(SimSeed::Combine((uint64)World.Now, (uint64)A.CenterCm.X), SimSeed::Combine((uint64)A.CenterCm.Y, (uint64)Radius));
	const uint32 Key32 = (uint32)(Key ^ (Key >> 32));
	World.LastDanger = Center;

	// 2. Les victimes. D'abord on regarde, sans rien changer.
	const int64 Reach = (int64)RadiusM * X.WoundUpTo / DisOne + 12;
	TArray<const FSimLocation*> Near;
	for (const FSimLocation& L : World.Locations) { if (DisIsBuilding(World, L) && DisSq(DisAt(L), Center) <= Reach * Reach) { Near.Add(&L); } }
	struct FVictim { FNpcId Npc; FIntPoint At; FLocationId Building; int32 Row; };
	TArray<FVictim> Victims;
	TArray<int32> Seeing;
	TArray<FSimPendingReaction> React;
	const int64 Heard = (int64)World.Mind.DangerHeardBaseMeters + (int64)World.Mind.DangerHeardPerMeter * RadiusM, Zone = (int64)RadiusM * 3 + X.SightMeters;
	const int64 Look = FMath::Max3<int64>(Heard, Zone, Reach);
	TArray<FDisCrowd, TInlineAllocator<4>> Crowds;
	DisCrowds(World, Crowds);
	for (int32 i = 0; i < World.Population.Num(); ++i)
	{
		const FNpcRecord& R = World.Population[i];
		if (!IsSimulatedNpc(R)) { continue; }
		const FIntPoint P = DisStands(World, A, Crowds, R);
		const int64 Sq = DisSq(P, Center);
		if (Sq > Look * Look) { continue; }
		Out.Heard += Sq <= Heard * Heard ? 1 : 0;
		if (Sq <= FMath::Square((int64)150 + RadiusM)) { Seeing.Add(i); }
		if (Sq <= Reach * Reach && !FindBuried(World, R.Identity.Id))
		{
			const FSimLocation* In = DisInside(World, R);
			const FSimLocation* Ground = In ? In : FindLocation(World, World.Now >= R.State.Activity.Arrive ? R.State.Activity.Location : R.State.Activity.From);
			const FInt64Vector Body((int64)P.X * 100, (int64)P.Y * 100, (Ground ? (int64)Ground->PositionMeters.Z * 100 : A.CenterCm.Z) + 100);
			const int64 DX = Body.X - A.CenterCm.X, DY = Body.Y - A.CenterCm.Y, DZ = Body.Z - A.CenterCm.Z;
			int32 Row = AttackRow(X, DisISqrt(DX * DX + DY * DY + DZ * DZ), Radius);
			if (Row < 3)
			{
				// Chaque metre plein entre lui et le centre fait descendre d'une ligne ; le reste est une chance.
				const int32 Cm = DisProtection(World, Body, A.CenterCm, In, Near);
				Row = FMath::Min(3, Row + Cm / 100 + (DisDraw(World, 1, R.Identity.Id.Value, Key, 99) < Cm % 100 ? 1 : 0));
			}
			if (Row < 3 || In) { Victims.Add({ R.Identity.Id, P, In ? In->Id : FLocationId(), Row }); }
		}
		if (Sq <= FMath::Max(Zone, Heard) * FMath::Max(Zone, Heard))
		{
			FSimPendingReaction Q;
			Q.Npc = R.Identity.Id;
			Q.X = Center.X; Q.Y = Center.Y;
			Q.RadiusM = RadiusM;
			Q.Fear = FMath::Clamp((int32)(1100 - 850 * DisISqrt(Sq) / FMath::Max<int64>(1, Zone)), 200, 1100);
			if (Sq > Zone * Zone) { Q.Fear = X.FarFear; }      // au loin : il entend, et pense aux siens
			Q.Author = A.Author;
			React.Add(Q);
		}
	}
	const FLocationId Where = Near.Num() > 0 ? Near[0]->Id : FLocationId();

	// 3. Les batiments, avant les morts : on doit savoir qui est dessous.
	if (A.Flags & AttackFlag::Measured)
	{
		for (const TPair<FLocationId, int32>& M : A.Missing)
		{
			const int32 i = (int32)M.Key.Value - 1;
			if (World.Locations.IsValidIndex(i) && DisIsBuilding(World, World.Locations[i])) { DisHit(World, i, Out, M.Value); }
		}
	}
	for (int32 i = 0; i < World.Locations.Num() && !(A.Flags & AttackFlag::Measured); ++i)
	{
		if (DisSq(DisAt(World.Locations[i]), Center) <= FMath::Square((int64)RadiusM + 12) && DisIsBuilding(World, World.Locations[i])) { DisHit(World, i, Out); }
	}

	// 4. Morts, blesses, ensevelis. La mort passe toujours par KillNpc.
	FNpcId FirstDead;
	TArray<FVictim> Dead;
	for (const FVictim& V : Victims)
	{
		const FNpcRecord* R = World.FindNpc(V.Npc);
		if (!R || !R->State.bAlive) { continue; }
		const FSimBuildState* B = V.Building.IsValid() ? FindBuildState(World, V.Building) : nullptr;
		const bool bFell = B && B->State >= (uint8)EBuildState::Uninhabitable;
		const bool bUnder = bFell && !(A.Flags & AttackFlag::Collapses) && DisDraw(World, 4, V.Npc.Value, Key) < (int32)B->Missing * X.BuryPerMille / DisOne;
		const bool bDead = V.Row == 0 || (V.Row == 1 && DisDraw(World, 2, V.Npc.Value, Key) < X.GraveDies);
		const EWoundSeverity Severity = V.Row == 1 ? EWoundSeverity::Grave
			: V.Row == 2 ? (DisDraw(World, 3, V.Npc.Value, Key) < X.StrongPerMille ? EWoundSeverity::Strong : EWoundSeverity::Light)
			: bUnder && DisDraw(World, 11, V.Npc.Value, Key) < 400 ? EWoundSeverity::Strong : EWoundSeverity::None;
		if (bDead)
		{
			if (!FirstDead.IsValid()) { FirstDead = V.Npc; }
			++Out.Dead;
			KillNpc(World, V.Npc, EChronicleType::Disaster, false);    // personne ne le sait encore
			if (bUnder) { DisBury(World, V.Npc, V.Building, true, EWoundSeverity::None, Key32); } else { Dead.Add(V); }
			continue;
		}
		if (bUnder) { ++Out.Buried; DisBury(World, V.Npc, V.Building, false, Severity, Key32); continue; }
		if (V.Row == 2) { DisReactionOf(World, V.Npc).DeafUntil = DisMinute(World) + X.DeafMinutes; }
		if (Severity == EWoundSeverity::None) { continue; }
		(Severity == EWoundSeverity::Grave ? Out.Grave : Severity == EWoundSeverity::Strong ? Out.Strong : Out.Light) += 1;
		AddInjury(World, V.Npc, (EFightPart)DisDraw(World, 12, V.Npc.Value, Key, 3), Severity, A.Kind == (uint8)EAttackKind::Fire ? EFightWeapon::Fire : A.Kind == (uint8)EAttackKind::Cut ? EFightWeapon::Blade : EFightWeapon::Blast);
	}
	World.DisasterStats.Dead += Out.Dead;
	World.DisasterStats.Buried += Out.Buried;

	// 5. La verite, dans le registre ferme. Puis ce que chacun a VU.
	if (A.Author.IsValid() && (Out.Dead > 0 || Out.Homes > 0))
	{
		FSimCrime Crime;
		Crime.Author = A.Author;
		Crime.Victim = FirstDead;
		Crime.Amount = Out.Dead;
		Crime.Kind = (uint8)ECrimeKind::Disaster;
		Crime.Where = Where;
		FCrimeTruth::Record(World, Crime);
	}
	DisWitness(World, A, Center, Seeing);
	// Les corps que quelqu'un voit : on les couvre, et les proches l'apprennent. Les autres, au matin.
	for (const FVictim& V : Dead)
	{
		FNpcId Finder;
		for (const int32 i : Seeing)
		{
			const FNpcRecord& W = World.Population[i];
			if (!IsSimulatedNpc(W) || W.GetAgeYears(World.Now) < 12 || FindBuried(World, W.Identity.Id) || DisSq(NpcPositionMeters(World, W, World.Now), V.At) > (int64)X.SightMeters * X.SightMeters) { continue; }
			Finder = W.Identity.Id;
			break;
		}
		DisAddBody(World, V.Npc, V.At, Finder.IsValid());
		if (Finder.IsValid()) { RevealDeath(World, V.Npc, Finder); }
	}

	// 6. La peur. Les choix ont l'heure du danger : les etaler sur plusieurs images ne change rien.
	QueueDangerShock(World, Center, RadiusM, (int32)Heard);
	for (const FSimPendingReaction& Q : React)
	{
		const FNpcRecord* R = World.FindNpc(Q.Npc);
		if (R && R->State.bAlive && !FindBuried(World, Q.Npc)) { World.PendingReactions.Add(Q); ++Out.Reacting; }
	}
	return Out;
}

// Phase 12B. L'heure est celle de l'attaque : le jeu retient le village pendant la recherche.
FAttackResult ApplyCollapse(FSimWorld& World, TConstArrayView<FSimFallen> Fallen, FNpcId Author, bool bAlarm)
{
	FAttackResult Out;
	if (!DisasterOn(World)) { return Out; }
	const FDisasterRules& X = World.Disaster;
	TArray<const FSimFallen*> Sorted;                            // l'ordre des morceaux ne change rien
	for (const FSimFallen& F : Fallen) { Sorted.Add(&F); }
	Sorted.StableSort([](const FSimFallen& A, const FSimFallen& B) { return A.Place.Value < B.Place.Value; });
	FNpcId FirstDead;
	FLocationId Where;
	for (const FSimFallen* F : Sorted)
	{
		const int32 Index = (int32)F->Place.Value - 1;
		if (!World.Locations.IsValidIndex(Index) || !DisIsBuilding(World, World.Locations[Index])) { continue; }
		if (!Where.IsValid()) { Where = F->Place; }
		// Qui est la ? Avant de changer l'etat : apres, ils auront deja un autre toit.
		TArray<FNpcId> In;
		for (const FNpcRecord& R : World.Population)
		{
			const FSimLocation* L = IsSimulatedNpc(R) && !FindBuried(World, R.Identity.Id) ? DisInside(World, R) : nullptr;
			if (L && L->Id == F->Place) { In.Add(R.Identity.Id); }
		}
		DisHit(World, Index, Out, F->Missing, false, StateFromVoxels(X, F->Margin, F->Roof));
		if (!F->bFell) { continue; }
		const uint32 Key = (uint32)SimSeed::Combine((uint64)World.Now, (uint64)F->Place.Value);
		for (const FNpcId Id : In)
		{
			const FNpcRecord* R = World.FindNpc(Id);
			if (!R || !R->State.bAlive) { continue; }
			// L'etage : en haut pour dormir, sinon ou il veut.
			const int32 Floors = FMath::Clamp<int32>(F->Floors, 1, 4);
			const bool bSleeps = R->State.Activity.Type == ENpcActivity::Sleep;
			const int32 Floor = Floors == 1 ? 0 : bSleeps ? Floors - 1 : DisDraw(World, 30, Id.Value, Key, Floors - 1);
			if (F->WarnSeconds > 0 && !bSleeps)
			{
				const int32 Age = R->GetAgeYears(World.Now), Pace = Age < 8 || Age > 65 ? X.StepCmPerSecond / 2 : X.StepCmPerSecond;
				if (DisDraw(World, 31, Id.Value, Key, X.ExitCm) + Floor * X.StairsCm <= F->WarnSeconds * Pace) { ++World.DisasterStats.GotOut; continue; }
			}
			if (DisDraw(World, 32, Id.Value, Key) >= F->Under[Floor]) { continue; }
			const int32 Depth = FMath::Max<int32>(1, F->DepthCm[Floor]);
			// Sous plus d'un metre, une fois sur dix, c'est fini tout de suite ; trois fois sur dix sous trois metres.
			const bool bDead = DisDraw(World, 33, Id.Value, Key) < FMath::Clamp(Depth, 0, 300);
			const EWoundSeverity Severity = DisDraw(World, 34, Id.Value, Key) < 400 ? EWoundSeverity::Strong : EWoundSeverity::None;
			if (bDead)
			{
				if (!FirstDead.IsValid()) { FirstDead = Id; }
				++Out.Dead;
				KillNpc(World, Id, EChronicleType::Disaster, false);
				DisBury(World, Id, F->Place, true, EWoundSeverity::None, Key, Depth);
				continue;
			}
			++Out.Buried;
			DisBury(World, Id, F->Place, false, Severity, Key, Depth);
		}
		if (!bAlarm) { continue; }
		// Personne ne l'attendait : ceux qui sont pres ont peur, comme d'un petit trou.
		const FIntPoint Center = DisAt(World.Locations[Index]);
		const int32 Zone = 15 + X.SightMeters;
		for (const FNpcRecord& R : World.Population)
		{
			if (!IsSimulatedNpc(R) || FindBuried(World, R.Identity.Id)) { continue; }
			const int64 Sq = DisSq(NpcPositionMeters(World, R, World.Now), Center);
			if (Sq > (int64)Zone * Zone) { continue; }
			FSimPendingReaction Q;
			Q.Npc = R.Identity.Id;
			Q.X = Center.X; Q.Y = Center.Y;
			Q.RadiusM = 5;
			Q.Fear = FMath::Clamp((int32)(1100 - 850 * DisISqrt(Sq) / Zone), 200, 1100);
			Q.Author = Author;
			World.PendingReactions.Add(Q);
			++Out.Reacting;
		}
	}
	World.DisasterStats.Dead += Out.Dead;
	World.DisasterStats.Buried += Out.Buried;
	if (Author.IsValid() && (Out.Dead > 0 || Out.Homes > 0))
	{
		FSimCrime Crime;
		Crime.Author = Author;
		Crime.Victim = FirstDead;
		Crime.Amount = Out.Dead;
		Crime.Kind = (uint8)ECrimeKind::Disaster;
		Crime.Where = Where;
		FCrimeTruth::Record(World, Crime);
	}
	return Out;
}

int32 PumpReactions(FSimWorld& World, int32 Max)
{
	if (World.PendingReactions.Num() == 0) { return 0; }
	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_Reactions);
	while (Max > 0 && World.PendingReactions.Num() > 0)
	{
		if (World.PendingReactions[0].Voice > 0)
		{
			// Une vague : on lit les voix UNE fois, pour tous. Lues a chaque morceau, elles changeraient avec le decoupage.
			TArray<FDisVoice> Voices;
			DisVoices(World, World.LastDanger, 400, Voices);
			for (FSimPendingReaction& P : World.PendingReactions)
			{
				const FNpcRecord* R = World.FindNpc(P.Npc);
				P.Voice = R && !DisIsDeaf(World, P.Npc) ? (int16)DisVoice(World, P.Npc, NpcPositionMeters(World, *R, World.Now), Voices) : 0;
			}
		}
		int32 N = 0;
		while (N < Max && N < World.PendingReactions.Num() && World.PendingReactions[N].Voice <= 0)
		{
			const FSimPendingReaction P = World.PendingReactions[N++];   // copie : une reaction peut en ajouter
			DisReact(World, P);
		}
		World.PendingReactions.RemoveAt(0, N);
		Max -= N;
	}
	return World.PendingReactions.Num();
}

int32 FalseAlarm(FSimWorld& World, FNpcId Crier, FIntPoint Meters)
{
	if (!DisasterOn(World)) { return 0; }
	const FDisasterRules& X = World.Disaster;
	PumpReactions(World);
	++World.DisasterStats.FalseAlarms;
	World.LastDanger = Meters;
	int32 Num = 0;
	for (const FNpcRecord& R : World.Population)
	{
		if (!IsSimulatedNpc(R) || R.Identity.Id == Crier || R.State.Activity.Type == ENpcActivity::Sleep || DisIsDeaf(World, R.Identity.Id)) { continue; }
		const int32 D = DisMeters(NpcPositionMeters(World, R, World.Now), Meters);
		if (D > 2 * X.SightMeters) { continue; }
		FSimPendingReaction Q;
		Q.Npc = R.Identity.Id;
		Q.X = Meters.X; Q.Y = Meters.Y;
		Q.RadiusM = 10;
		Q.Fear = 650 - D * 3 + (Crier.IsValid() ? FMath::Clamp(GetOpinion(World, R.Identity.Id, Crier, World.Now), -60, 60) * 3 : 0);
		if (Crier.IsValid() && FactsOf(World, R.Identity.Id).ContainsByPredicate([Crier](const FSimFact& F) { return F.Type == EFactType::CriedWolf && F.Subject == Crier; })) { Q.Fear -= 400; }   // il a deja menti
		Q.bFalse = 1;
		World.PendingReactions.Add(Q);
		++Num;
	}
	const int32 Before = World.DisasterStats.FalseFled;
	PumpReactions(World);
	const int32 Believed = World.DisasterStats.FalseFled - Before;
	if (Crier.IsValid())
	{
		// Ceux qui ont couru pour rien le diront : sa parole vaut moins.
		TArray<FNpcId> Fooled;
		for (const FSimReaction& Q : World.Reactions) { if (Q.bFalse && Q.Minute == DisMinute(World)) { Fooled.Add(Q.Npc); } }
		for (const FNpcId Id : Fooled) { WitnessFact(World, Id, EFactType::CriedWolf, Crier, PackFactCell(Meters)); }
	}
	if (Believed > 0 && World.DisasterStats.False.IsEmpty())
	{
		const FString Cause = Crier.IsValid() ? FString::Printf(TEXT("%u crie au danger"), Crier.Value) : FString(TEXT("un coup de tonnerre ressemble trop a l'autre bruit"));
		World.DisasterStats.False = FString::Printf(TEXT("jour %d : %s. %d personnes l'entendent, %d laissent leur travail. Il n'y avait rien."), DisToday(World), *Cause, Num, Believed);
	}
	return Believed;
}

void ExecuteRescue(FSimWorld& World, FNpcId Npc)
{
	if (!DisasterOn(World)) { return; }
	if (!Npc.IsValid())
	{
		if (World.FalseAlarmAt == World.Now)
		{
			World.FalseAlarmAt = 0;
			const FNpcId Crier = World.FalseAlarmBy;
			const FNpcRecord* R = World.FindNpc(Crier);
			if (Crier.IsValid() && (!R || !IsSimulatedNpc(*R))) { return; }
			const FIntPoint At = R ? NpcPositionMeters(World, *R, World.Now) : World.LastDanger;
			FalseAlarm(World, Crier, At);
			return;
		}
		if (World.CrowdAt != World.Now) { return; }
		World.CrowdAt = 0;
		DisCrowd(World);
		PumpReactions(World);
		if (World.CrowdUntilMinute > DisMinute(World)) { DisScheduleCrowd(World, 0); }
		return;
	}
	const int32 At = DisLowerBuried(World, Npc);
	if (!World.BuriedPeople.IsValidIndex(At) || World.BuriedPeople[At].Npc != Npc || World.BuriedPeople[At].bDead || World.BuriedPeople[At].DeathMinute != DisMinute(World)) { return; }   // on l'a sorti
	World.BuriedPeople[At].bDead = 1;
	++World.DisasterStats.DiedUnder;
	KillNpc(World, Npc, EChronicleType::Disaster, false);
}

void BuriedDied(FSimWorld& World, FNpcId Npc)
{
	if (World.BuriedPeople.Num() == 0) { return; }
	const int32 At = DisLowerBuried(World, Npc);
	if (World.BuriedPeople.IsValidIndex(At) && World.BuriedPeople[At].Npc == Npc) { World.BuriedPeople[At].bDead = 1; }
}

void ReactionEnd(FSimWorld& World, FNpcId Id, FLocationId Where)
{
	const FSimReaction* Found = FindReaction(World, Id);
	if (!Found) { return; }
	const FSimReaction Q = *Found;
	switch ((EReaction)Q.Choice)
	{
	case EReaction::Freeze:                                     // il se reveille : maintenant, il choisit
	{
		FSimPendingReaction P;
		P.Npc = Id;
		P.X = World.LastDanger.X; P.Y = World.LastDanger.Y;
		P.RadiusM = 10;
		P.Fear = 700;
		World.PendingReactions.Add(P);
		break;
	}
	case EReaction::Help:
	{
		FSimInjury* Worst = nullptr;
		for (FSimInjury& I : World.Injuries) { if (I.Npc == Q.For && (!Worst || I.Severity > Worst->Severity)) { Worst = &I; } }
		if (!Worst) { break; }
		Worst->Care = (uint8)FMath::Min(255, Worst->Care + 1);
		++World.InjuryStats.CareGiven;
		AddService(World, Q.For, Id, EServiceKind::Care, 25);
		break;
	}
	case EReaction::Fight:
	{
		const FNpcRecord* A = World.FindNpc(Q.For);
		if (A && IsSimulatedNpc(*A) && IsAllowedTarget(World, Id, Q.For, EViolenceKind::Assault) && IsInPlace(*A, Where, World.Now))
		{
			FightNow(World, Id, Q.For, Where, EFightIntent::Arrest, EFightWeapon::Tool, EFightWeapon::Fists, false);
		}
		break;
	}
	default: break;
	}
}

// =====================================================================
//  Les secours
// =====================================================================
void AddRescueOptions(const FSimWorld& World, const FNpcRecord& R, FActivityOptions& Options)
{
	using namespace SimUtility;
	if (World.BuriedPeople.Num() == 0) { return; }
	const FDisasterRules& X = World.Disaster;
	const int32 Age = R.GetAgeYears(World.Now);
	if (Age < 16 || Age > 65 || IsBedridden(World, R.Identity.Id)) { return; }
	const FIntPoint Here = NpcPositionMeters(World, R, World.Now);
	const FSimJobDef* Job = FindJob(World, R.State.Job);
	const bool bDuty = (Job && Job->bClergy) || World.Offices.ContainsByPredicate([&R](const FSimOffice& O) { return O.Npc == R.Identity.Id; });
	FLocationId Best;
	int32 BestPull = 0;
	for (const FSimBuried& B : World.BuriedPeople)
	{
		const FNpcRecord* O = World.FindNpc(B.Npc);
		const FSimLocation* L = FindLocation(World, B.Building);
		if (!O || !L) { continue; }
		const int32 Days = (DisMinute(World) - B.SinceMinute) / (24 * 60);
		const bool bKin = O->State.Home == R.State.Home || O->Identity.Mother == R.Identity.Id || O->Identity.Father == R.Identity.Id || O->State.Spouse == R.Identity.Id
			|| R.Identity.Mother == B.Npc || R.Identity.Father == B.Npc;
		if (Days >= (bKin ? 10 : 3) || (!bKin && DisSq(DisAt(*L), Here) > (int64)X.SearchMeters * X.SearchMeters)) { continue; }   // l'espoir s'use ; celui des siens, moins vite
		const FLocationId Where = DisWhereToDig(World, R, B, *O);
		const FSimLocation* At = FindLocation(World, Where);
		if (!At || At->Occupants >= X.MaxDiggers) { continue; }
		const int32 Pull = FMath::Clamp((bKin ? 1400 : bDuty ? 900 : 620) + GetOpinion(World, R.Identity.Id, B.Npc, World.Now) * 4 - Days * 120 - DisMeters(DisAt(*At), Here) / 4, 0, 1800);
		if (Pull > BestPull) { BestPull = Pull; Best = Where; }
	}
	if (!Best.IsValid()) { return; }
	const int32 C[] = { InvQuadratic(R.Needs[(int32)ENeed::Fatigue].ValueAt(World.Now)), FMath::Max(700, Daylight(TimeOfDay(World.Now))) };
	FActivityOption& O = Options.AddDefaulted_GetRef();
	O.Option = EActivityOption::Rescue;
	O.Choice.Type = ENpcActivity::Rescue;
	O.Choice.Location = Best;
	O.Choice.DurationMinutes = X.DigMinutes;
	O.Score = (int32)((int64)Combine(C, UE_ARRAY_COUNT(C)) * BestPull / One);
	O.AddTerm(EScoreTerm::Fatigue, C[0]);
	O.AddTerm(EScoreTerm::Night, C[1]);
	O.AddTerm(EScoreTerm::Kin, BestPull);
}

int32 ClearRubble(FSimWorld& World, FLocationId Building, int32 Litres, FNpcId By)
{
	int32 Freed = 0;
	while (Litres > 0)
	{
		// Celui qui est le plus pres d'etre degage ; a egalite, le plus petit numero.
		int32 At = INDEX_NONE;
		for (int32 k = 0; k < World.BuriedPeople.Num(); ++k)
		{
			const FSimBuried& B = World.BuriedPeople[k];
			if (B.Building == Building && (At == INDEX_NONE || B.NeedLitres - B.DugLitres < World.BuriedPeople[At].NeedLitres - World.BuriedPeople[At].DugLitres)) { At = k; }
		}
		if (At == INDEX_NONE) { break; }
		FSimBuried& B = World.BuriedPeople[At];
		const int32 Used = FMath::Min(Litres, B.NeedLitres - B.DugLitres);
		B.DugLitres += Used;
		Litres -= Used;
		if (B.DugLitres < B.NeedLitres) { break; }
		Freed += B.bDead ? 0 : 1;
		DisFree(World, At, By);
	}
	return Freed;
}

int32 RescueEnd(FSimWorld& World, FNpcId Id, FLocationId Where, int32 Minutes)
{
	const bool bSomeone = World.BuriedPeople.ContainsByPredicate([Where](const FSimBuried& B) { return B.Building == Where; });
	if (!bSomeone) { ++World.DisasterStats.WrongPlace; return 0; }
	return ClearRubble(World, Where, (int32)((int64)World.Disaster.DigLitresPerHour * Minutes / 60 * InjuryWorkPerMille(World, Id) / DisOne), Id);
}

FLocationId PickRefuge(const FSimWorld& World)
{
	FIntPoint Middle = World.LastDanger;
	int64 SX = 0, SY = 0, N = 0;
	for (const FSimLocation& L : World.Locations) { if (L.Kind == ELocationKind::House && L.Mouths > 0) { SX += L.PositionMeters.X; SY += L.PositionMeters.Y; ++N; } }
	if (N > 0) { Middle = FIntPoint((int32)(SX / N), (int32)(SY / N)); }
	FLocationId Best;
	int32 BestScore = MIN_int32;
	for (const FSimLocation& L : World.Locations)
	{
		if (L.Kind != ELocationKind::Workplace || !DisIsBuilding(World, L) || !IsPlaceUsable(World, L.Id)) { continue; }
		int32 Near = 300;
		for (const FSimCrater& C : World.Craters) { Near = FMath::Min(Near, DisMeters(DisAt(L), FIntPoint((int32)DisFloor(C.X, 100), (int32)DisFloor(C.Y, 100))) - C.RadiusCm / 100); }
		const int32 Score = Near * 2 - DisMeters(DisAt(L), Middle);
		if (Score > BestScore) { BestScore = Score; Best = L.Id; }
	}
	return Best;
}

// =====================================================================
//  Chaque nuit
// =====================================================================
void DisasterVillageDay(FSimWorld& World, const FSimDate& Date)
{
	if (!DisasterOn(World)) { return; }
	const FDisasterRules& X = World.Disaster;
	const int32 Today = DisToday(World), Minute = DisMinute(World);

	// Les corps que personne n'avait vus sont trouves ; ceux de la veille sont enterres.
	for (int32 k = 0; k < World.Bodies.Num(); ++k)
	{
		RevealDeath(World, World.Bodies[k].Npc);
		World.Bodies[k].CoveredMinute = FMath::Min(World.Bodies[k].CoveredMinute, Minute);
	}
	World.Bodies.RemoveAll([Minute](const FSimBody& B) { return Minute - B.Minute > 24 * 60; });
	// Les disparus : l'espoir, puis le deuil sans corps.
	for (int32 k = World.BuriedPeople.Num() - 1; k >= 0; --k)
	{
		const FSimBuried B = World.BuriedPeople[k];
		if (Minute - B.SinceMinute < X.MissingDays * 24 * 60) { continue; }
		World.BuriedPeople.RemoveAt(k);
		++World.DisasterStats.Missing;
		RevealDeath(World, B.Npc);
	}
	// Ce qui est repare. En phase 12D, de vrais ouvriers et de vraies pierres remplacent cette attente.
	for (FSimBuildState& B : World.BuildStates)
	{
		if (B.ReadyDay == 0 || Today < B.ReadyDay) { continue; }
		B.Missing = 0; B.State = 0; B.ReadyDay = 0;
		B.Repaired = World.LastCrater;
	}

	// Phase 12B. La pluie et les crues achevent un batiment dangereux. Avec des voxels, le jeu dira ce qui tombe ; sinon, on l'estime.
	if (World.Weather.IsValid() && (World.Weather->DayAt(Today).RainMm >= X.YieldRainMm || World.Weather->DayAt(Today).FloodDm > 0))
	{
		TArray<FSimFallen> Yield;
		for (const FSimBuildState& B : World.BuildStates)
		{
			if (B.State != (uint8)EBuildState::Dangerous || DisDraw(World, 35, B.Place.Value, (uint64)Today) >= X.YieldPerMille) { continue; }
			++World.DisasterStats.Yielded;
			if (X.bVoxelsTell) { World.YieldAsked.AddUnique(B.Place); continue; }
			FSimFallen& F = Yield.AddDefaulted_GetRef();
			F.Place = B.Place;
			F.Missing = FMath::Max<int32>(B.Missing, X.YieldMissing);
			F.bFell = 1;
			F.WarnSeconds = (uint8)(DisDraw(World, 36, B.Place.Value, (uint64)Today) < 400 ? 2 + DisDraw(World, 37, B.Place.Value, (uint64)Today, 4) : 0);
			F.Under[0] = (int16)FMath::Min(1000, F.Missing * X.BuryPerMille / DisOne);
			F.DepthCm[0] = (int16)((X.DepthMinCm + X.DepthMaxCm) / 2);
		}
		if (Yield.Num() > 0) { ApplyCollapse(World, Yield, FNpcId(), true); }
	}

	// Plus de blesses que de soins : le guerisseur choisit, et ce choix se voit.
	const bool bBlasted = World.Injuries.ContainsByPredicate([](const FSimInjury& I) { return I.Weapon == (uint8)EFightWeapon::Blast || I.Weapon == (uint8)EFightWeapon::Rubble; });
	if (bBlasted)
	{
		static const FName HealerJob(TEXT("Healer"));
		TArray<FNpcId> Healers;
		for (const FNpcRecord& R : World.Population)
		{
			const FSimJobDef* Job = IsSimulatedNpc(R) ? FindJob(World, R.State.Job) : nullptr;
			if (Job && Job->CatalogJob == HealerJob && DisCanMove(World, R)) { Healers.Add(R.Identity.Id); }
		}
		struct FCase { int32 At; int32 Note; };
		TArray<FCase> Cases;
		for (int32 k = 0; k < World.Injuries.Num(); ++k)
		{
			const FSimInjury& I = World.Injuries[k];
			const FNpcRecord* R = World.FindNpc(I.Npc);
			if (!R || I.Severity < (uint8)EWoundSeverity::Strong || I.Care >= World.Conflict.Injury.CareSessions || (I.Weapon != (uint8)EFightWeapon::Blast && I.Weapon != (uint8)EFightWeapon::Rubble)) { continue; }
			const int32 Bond = Healers.Num() > 0 ? GetOpinion(World, Healers[0], I.Npc, World.Now) : 0;
			Cases.Add({ k, I.Severity * 300 + Bond * 2 + (int32)RankOf(World, *R) * 80 });
		}
		Cases.StableSort([](const FCase& A, const FCase& B) { return A.Note > B.Note; });
		const int32 Room = Healers.Num() * X.HealerPatients;
		for (int32 k = 0; k < Cases.Num(); ++k)
		{
			FSimInjury& I = World.Injuries[Cases[k].At];
			if (k < Room) { I.Care = (uint8)(I.Care + 1); ++World.InjuryStats.CareGiven; continue; }
			++World.DisasterStats.Untreated;
			const FNpcId Patient = I.Npc;
			if (Healers.Num() > 0 && I.Severity == (uint8)EWoundSeverity::Grave) { WitnessHome(World, World.FindNpc(Patient)->State.Home, EFactType::RefusedHelp, Healers[0], Patient.Value); }
		}
	}

	// Une fausse alerte : seulement chez des gens qui ont connu un vrai danger dans l'annee.
	if (World.Craters.Num() > 0 && Minute - World.Craters.Last().Minute < 365 * 24 * 60 && World.FalseAlarmAt == 0
		&& World.Weather.IsValid() && World.Weather->DayAt(Today).RainMm >= 15 && DisDraw(World, 13, (uint64)Today, 0) < X.FalsePerMille)
	{
		FNpcId Crier;
		if (DisDraw(World, 14, (uint64)Today, 0) < 500)            // une fois sur deux, c'est quelqu'un qui crie
		{
			TArray<FNpcId> Fearful;
			for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= 16 && EmotionLevel(World, R, EEmotion::Fear) >= 150) { Fearful.Add(R.Identity.Id); } }
			if (Fearful.Num() > 0) { Crier = Fearful[DisDraw(World, 15, (uint64)Today, 0, Fearful.Num() - 1)]; }
		}
		World.FalseAlarmBy = Crier;
		World.FalseAlarmAt = (FSimTime)Today * SimTime::Day + (9 + DisDraw(World, 16, (uint64)Today, 0, 6)) * SimTime::Hour + 7;   // 7 s : jamais la seconde d'une foule
		ScheduleEvent(World, World.FalseAlarmAt, ESimEventType::Rescue, FNpcId());
	}
	const int32 Oldest = Minute - X.KeepReactionDays * 24 * 60;
	if (World.Refuge.Place.IsValid() && !IsPlaceUsable(World, World.Refuge.Place)) { World.Refuge = FSimRefuge(); }   // il a ete touche : l'assemblee en reparlera
	World.Reactions.RemoveAll([Oldest](const FSimReaction& Q) { return Q.Minute < Oldest; });
}

// =====================================================================
//  Dire, verifier, garder
// =====================================================================
const TCHAR* ReactionName(EReaction Reaction)
{
	static const TCHAR* Names[] = { TEXT("rien"), TEXT("fuir"), TEXT("se cacher"), TEXT("chercher les siens"), TEXT("aider un blesse"), TEXT("supplier"), TEXT("se battre"), TEXT("rester fige") };
	static_assert(UE_ARRAY_COUNT(Names) == (int32)EReaction::Count, "un nom par reaction");
	return (int32)Reaction < (int32)EReaction::Count ? Names[(int32)Reaction] : TEXT("?");
}

const TCHAR* BuildStateName(EBuildState State)
{
	static const TCHAR* Names[] = { TEXT("intact"), TEXT("abime"), TEXT("dangereux"), TEXT("inhabitable"), TEXT("detruit") };
	static_assert(UE_ARRAY_COUNT(Names) == (int32)EBuildState::Count, "un nom par etat");
	return (int32)State < (int32)EBuildState::Count ? Names[(int32)State] : TEXT("?");
}

FString FormatDisasterSheet(const FSimWorld& World, FNpcId Npc)
{
	FString Text;
	if (const FSimBuried* B = FindBuried(World, Npc)) { Text += FString::Printf(TEXT("Sous les gravats depuis %d h, a %d cm.\n"), (DisMinute(World) - B->SinceMinute) / 60, (int32)B->DepthCm); }
	if (const FSimReaction* Q = FindReaction(World, Npc))
	{
		static const TCHAR* Terms[] = { TEXT("peur"), TEXT("issue"), TEXT("abri"), TEXT("lien"), TEXT("danger suppose"), TEXT("courage"), TEXT("bonte"), TEXT("premiere fois"), TEXT("ecole"), TEXT("hasard") };
		static_assert(UE_ARRAY_COUNT(Terms) == (int32)EReactTerm::Count, "un nom par terme");
		Text += FString::Printf(TEXT("Au danger, il y a %d jours%s : %s"), (DisMinute(World) - Q->Minute) / (24 * 60), Q->bFalse ? TEXT(" (une fausse alerte)") : TEXT(""), ReactionName((EReaction)Q->Choice));
		for (int32 k = 0; k < (int32)EReactTerm::Count; ++k) { if (Q->Terms[k] != 0) { Text += FString::Printf(TEXT(" ; %s %d"), Terms[k], (int32)Q->Terms[k]); } }
		Text += TEXT("\n  sinon :");
		for (int32 k = 1; k < (int32)EReaction::Count; ++k) { if (k != Q->Choice && Q->Score[k] > 0) { Text += FString::Printf(TEXT(" %s %d ;"), ReactionName((EReaction)k), (int32)Q->Score[k]); } }
		Text += TEXT("\n");
	}
	const FNpcRecord* R = World.FindNpc(Npc);
	const FSimBuildState* B = R ? FindBuildState(World, R->State.Home) : nullptr;
	if (B && B->State != 0) { Text += FString::Printf(TEXT("Sa maison : %s, il en manque %d pour mille.\n"), BuildStateName((EBuildState)B->State), (int32)B->Missing); }
	return Text;
}

FString DescribeDisasters(const FSimWorld& World)
{
	const FDisasterStats& S = World.DisasterStats;
	FString Text = FString::Printf(TEXT("Dangers : %d attaques, %d morts, %d ensevelis, %d sortis vivants, %d morts dessous, %d jamais retrouves, %d encore dessous."),
		S.Attacks, S.Dead, S.Buried, S.Freed, S.DiedUnder, S.Missing, World.BuriedPeople.Num());
	Text += TEXT("\n  Reactions :");
	for (int32 k = 1; k < (int32)EReaction::Count; ++k) { Text += FString::Printf(TEXT(" %s %d ;"), ReactionName((EReaction)k), S.Reactions[k]); }
	Text += FString::Printf(TEXT("\n  Gagnes par la foule : %d ; calmes par une voix : %d ; fausses alertes : %d (%d ont couru) ; auteur reconnu %d fois, un autre accuse %d fois ; fouilles au mauvais endroit : %d ; soins refuses faute de bras : %d."),
		S.Contagion, S.Calmed, S.FalseAlarms, S.FalseFled, S.Recognised, S.Wrong, S.WrongPlace, S.Untreated);
	int32 States[(int32)EBuildState::Count] = {};
	for (const FSimBuildState& B : World.BuildStates) { ++States[B.State]; }
	Text += FString::Printf(TEXT("\n  Trous : %d. Batiments : %d abimes, %d dangereux, %d inhabitables, %d detruits ; %d ont cede sous la pluie, %d personnes sorties pendant les craquements."), World.Craters.Num(), States[1], States[2], States[3], States[4], S.Yielded, S.GotOut);
	for (const FString* Story : { &S.Parent, &S.False, &S.Freeing }) { if (!Story->IsEmpty()) { Text += TEXT("\n  ") + *Story; } }
	return Text;
}

bool ValidateDisasters(const FSimWorld& World, FString& OutError)
{
	for (int32 k = 0; k < World.Craters.Num(); ++k)
	{
		if (World.Craters[k].RadiusCm <= 0 || World.Craters[k].Id > World.LastCrater || (k > 0 && World.Craters[k - 1].Id >= World.Craters[k].Id)) { OutError = TEXT("trou incoherent"); return false; }
	}
	for (int32 k = 0; k < World.BuildStates.Num(); ++k)
	{
		const FSimBuildState& B = World.BuildStates[k];
		if (!FindLocation(World, B.Place) || B.Missing > 1000 || B.State >= (uint8)EBuildState::Count || (k > 0 && World.BuildStates[k - 1].Place.Value >= B.Place.Value)) { OutError = TEXT("etat de batiment incoherent"); return false; }
	}
	for (int32 k = 0; k < World.BuriedPeople.Num(); ++k)
	{
		const FSimBuried& B = World.BuriedPeople[k];
		const FNpcRecord* R = World.FindNpc(B.Npc);
		if (!R || !FindLocation(World, B.Building) || (k > 0 && World.BuriedPeople[k - 1].Npc.Value >= B.Npc.Value)) { OutError = TEXT("enseveli incoherent"); return false; }
		if (R->State.bAlive == (B.bDead != 0)) { OutError = FString::Printf(TEXT("%u : sous les gravats, %s"), B.Npc.Value, R->State.bAlive ? TEXT("note mort alors qu'il vit") : TEXT("mort sans etre note")); return false; }
		if (R->State.bAlive && R->State.Activity.Type != ENpcActivity::Trapped) { OutError = FString::Printf(TEXT("%u est sous les gravats et fait autre chose (%d)"), B.Npc.Value, (int32)R->State.Activity.Type); return false; }
	}
	for (int32 k = 1; k < World.Reactions.Num(); ++k) { if (World.Reactions[k - 1].Npc.Value >= World.Reactions[k].Npc.Value) { OutError = TEXT("reactions en desordre"); return false; } }
	return true;
}

static FArchive& operator<<(FArchive& Ar, FSimCrater& C) { return Ar << C.X << C.Y << C.Z << C.RadiusCm << C.Minute << C.Id << C.FilledCm << C.Kind << C.Flags; }
static FArchive& operator<<(FArchive& Ar, FSimBuildState& B) { return Ar << B.Place << B.Missing << B.State << B.Flags << B.ReadyDay << B.Repaired; }
static FArchive& operator<<(FArchive& Ar, FSimBuried& B) { return Ar << B.Npc << B.Building << B.SinceMinute << B.DeathMinute << B.NeedLitres << B.DugLitres << B.DepthCm << B.Severity << B.bDead; }
static FArchive& operator<<(FArchive& Ar, FSimBody& B) { return Ar << B.Npc << B.X << B.Y << B.Minute << B.CoveredMinute; }
static FArchive& operator<<(FArchive& Ar, FSimPendingReaction& P) { return Ar << P.Npc << P.X << P.Y << P.RadiusM << P.Fear << P.Author << P.bFalse << P.Voice; }
static FArchive& operator<<(FArchive& Ar, FSimReaction& R)
{
	Ar << R.Npc << R.Minute << R.Where << R.For << R.Choice << R.Times << R.bFalse << R.FrozeMinute << R.DeafUntil;
	for (int16& S : R.Score) { Ar << S; }
	for (int16& T : R.Terms) { Ar << T; }
	return Ar;
}

void SerializeDisasters(FArchive& Ar, FSimWorld& World)
{
	Ar << World.Craters << World.LastCrater << World.BuildStates << World.BuriedPeople << World.Bodies << World.Reactions << World.PendingReactions;
	Ar << World.Refuge.Place << World.Refuge.Day << World.Refuge.bWatch;
	Ar << World.LastDanger.X << World.LastDanger.Y << World.CrowdUntilMinute << World.CrowdAt << World.FalseAlarmBy << World.FalseAlarmAt;
}
