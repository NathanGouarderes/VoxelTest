#include "Sim/SimInjury.h"
#include "Sim/SimWorld.h"
#include "Sim/SimConflict.h"
#include "Sim/SimHealth.h"
#include "Sim/SimBond.h"
#include "Sim/SimCouple.h"
#include "Sim/SimEmotion.h"
#include "Sim/SimUtility.h"
#include "Sim/SimMind.h"
#include "Sim/SimArchive.h"
#include "Random/SimSeed.h"
#include "Algo/BinarySearch.h"

// Phase 9A, section 8 : blessures, sequelles, et le pont entre un combat et le monde. Noms prefixes "Inj".
namespace
{
	const FInjuryDef InjTable[(int32)EFightPart::Count][3] =
	{
		//  legere                    forte                       grave
		{ { 3, 1000, 1000, false }, { 15, 700, 800, false },  { 45, 100, 300, true } },    // tete (forte : etourdi [P])
		{ { 5, 1000, 1000, false }, { 25, 300, 800, false },  { 60, 100, 300, true } },    // torse
		{ { 5, 800, 1000, false },  { 40, 400, 1000, false }, { 70, 200, 1000, false } },  // bras
		{ { 5, 1000, 800, false },  { 40, 700, 400, false },  { 70, 100, 300, true } },    // jambe
	};

	int32 InjMinute(const FSimWorld& World) { return (int32)(World.Now / 60); }

	int32 InjDraw(const FSimWorld& World, uint64 Use, const FSimInjury& I)
	{
		uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Conflict), 100 + Use);
		Key = SimSeed::Combine(SimSeed::Combine(Key, I.Npc.Value), (uint64)I.StartMinute);
		FSimRandom Rng(SimSeed::Combine(Key, I.Part));
		return (int32)Rng.RangeInt(0, 999);
	}

	int32 InjLower(const FSimWorld& World, FNpcId Id) { return Algo::LowerBoundBy(World.Injuries, Id.Value, [](const FSimInjury& I) { return I.Npc.Value; }); }

	uint32 InjMarks(const FSimWorld& World, FNpcId Id)
	{
		const int32 At = Algo::LowerBoundBy(World.BodyMarks, Id.Value, [](const FSimBodyMarks& M) { return M.Npc.Value; });
		return World.BodyMarks.IsValidIndex(At) && World.BodyMarks[At].Npc == Id ? World.BodyMarks[At].Bits : 0;
	}

	void InjAddMark(FSimWorld& World, FNpcId Id, uint32 Bit)
	{
		const int32 At = Algo::LowerBoundBy(World.BodyMarks, Id.Value, [](const FSimBodyMarks& M) { return M.Npc.Value; });
		if (!World.BodyMarks.IsValidIndex(At) || World.BodyMarks[At].Npc != Id) { World.BodyMarks.Insert({ Id, 0 }, At); }
		World.BodyMarks[At].Bits |= Bit;
		++World.InjuryStats.Marks;
	}

	uint32 InjMarkFor(const FSimInjury& I, int32 Draw)
	{
		const bool bGrave = I.Severity == (uint8)EWoundSeverity::Grave;
		switch ((EFightPart)I.Part)
		{
		case EFightPart::Head: return bGrave && Draw < 300 ? BodyMark::LostEye : BodyMark::ScarFace;
		case EFightPart::Arm:  return !bGrave ? BodyMark::ScarArm : Draw < 200 ? BodyMark::LostHand : BodyMark::WeakArm;
		case EFightPart::Leg:  return BodyMark::Limp;
		default:               return 0;                         // le torse est couvert : rien a voir
		}
	}

	// Ce que le monde retient d'un combat : des plaies, un vainqueur. Pas un nom dans la plaie.
	struct FInjFight : IFightListener
	{
		struct FBlow { FNpcId To; EFightPart Part; EWoundSeverity Severity; EFightWeapon Weapon; };
		FNpcId A, B;
		EFightWeapon WeaponA = EFightWeapon::Fists, WeaponB = EFightWeapon::Fists;
		TArray<FBlow, TInlineAllocator<8>> Blows;
		int32 Exchanges = 0;
		EFightEnd Result = EFightEnd::None;

		virtual void OnExchange(uint32, int32 Index, FNpcId Author, EFightPart Part, EWoundSeverity Severity) override
		{
			Exchanges = Index + 1;
			if (Severity == EWoundSeverity::None) { return; }
			const EFightWeapon W = Author == A ? WeaponA : WeaponB;
			Blows.Add({ Author == A ? B : A, Part, Severity, W == EFightWeapon::Bow && Index > 0 ? EFightWeapon::Fists : W });
		}
		virtual void EndFight(uint32, EFightEnd End) override { Result = End; }
	};

	int32 InjPower(const FNpcRecord& R) { return (int32)R.State.Attributes[(int32)EPhysicalAttribute::Strength] + R.State.Attributes[(int32)EPhysicalAttribute::Agility]; }
}

const FInjuryDef& InjuryDef(EFightPart Part, EWoundSeverity Severity)
{
	return InjTable[FMath::Clamp((int32)Part, 0, (int32)EFightPart::Count - 1)][FMath::Clamp((int32)Severity - 1, 0, 2)];
}

bool AddInjury(FSimWorld& World, FNpcId Npc, EFightPart Part, EWoundSeverity Severity, EFightWeapon Weapon)
{
	const FNpcRecord* R = World.FindNpc(Npc);
	if (!R || !IsSimulatedNpc(*R) || Severity == EWoundSeverity::None || (int32)Part >= (int32)EFightPart::Count) { return false; }
	const int32 First = InjLower(World, Npc);
	int32 End = First, Mildest = INDEX_NONE;
	for (; World.Injuries.IsValidIndex(End) && World.Injuries[End].Npc == Npc; ++End)
	{
		if (Mildest == INDEX_NONE || World.Injuries[End].Severity < World.Injuries[Mildest].Severity) { Mildest = End; }
	}
	if (End - First >= World.Conflict.Injury.MaxPerNpc)
	{
		if (World.Injuries[Mildest].Severity >= (uint8)Severity) { return false; }
		World.Injuries.RemoveAt(Mildest);                        // une egratignure ne compte plus. Son evenement ne trouvera rien.
		--End;
	}
	FSimInjury I;
	I.Npc = Npc;
	I.Part = (uint8)Part;
	I.Severity = (uint8)Severity;
	I.Weapon = (uint8)Weapon;
	I.StartMinute = InjMinute(World);
	I.EndMinute = I.StartMinute + InjuryDef(Part, Severity).Days * 24 * 60;
	World.Injuries.Insert(I, End);
	++World.InjuryStats.Wounds[(int32)Severity];
	ScheduleEvent(World, (FSimTime)I.EndMinute * 60 + World.Now % 60, ESimEventType::InjuryEnd, Npc);
	return true;
}

void ExecuteInjuryEnd(FSimWorld& World, FNpcId Npc)
{
	const FInjuryRules& Rules = World.Conflict.Injury;
	const FNpcRecord* R = World.FindNpc(Npc);
	if (!R || !IsSimulatedNpc(*R)) { return; }
	const int32 Now = InjMinute(World);
	for (int32 k = InjLower(World, Npc); World.Injuries.IsValidIndex(k) && World.Injuries[k].Npc == Npc; )
	{
		const FSimInjury I = World.Injuries[k];
		if (I.EndMinute != Now) { ++k; continue; }
		const bool bGrave = I.Severity == (uint8)EWoundSeverity::Grave, bStrong = I.Severity == (uint8)EWoundSeverity::Strong;
		const int32 Lethal = bGrave ? (I.Care >= Rules.CareSessions ? Rules.LethalGraveCared : Rules.LethalGrave) : bStrong ? Rules.LethalStrong : 0;
		const bool bBlade = I.Weapon == (uint8)EFightWeapon::Knife || I.Weapon == (uint8)EFightWeapon::Blade;
		if (InjDraw(World, 1, I) < (bBlade ? Lethal * Rules.LethalBladePerMille / 1000 : Lethal))
		{
			++World.InjuryStats.DiedOfWounds;
			DyingOfWounds(World, Npc, I.StartMinute / (24 * 60));
			KillNpc(World, Npc, EChronicleType::Wounds);         // retire toutes ses blessures (InjuryOnDeath)
			return;
		}
		World.Injuries.RemoveAt(k);
		++World.InjuryStats.Healed;
		if (InjDraw(World, 2, I) < (bGrave ? Rules.MarkGrave : bStrong ? Rules.MarkStrong : 0))
		{
			if (const uint32 Bit = InjMarkFor(I, InjDraw(World, 3, I))) { InjAddMark(World, Npc, Bit); }
		}
	}
}

void InjuryOnDeath(FSimWorld& World, FNpcId Npc)
{
	// Les marques restent : un corps se reconnait a ses cicatrices.
	const int32 At = InjLower(World, Npc);
	while (World.Injuries.IsValidIndex(At) && World.Injuries[At].Npc == Npc) { World.Injuries.RemoveAt(At); }
}

int32 InjuryWorkPerMille(const FSimWorld& World, FNpcId Npc)
{
	if (World.Injuries.Num() == 0 && World.BodyMarks.Num() == 0) { return 1000; }
	const FInjuryRules& Rules = World.Conflict.Injury;
	int32 Work = 1000;                                           // la pire des plaies, pas leur produit
	for (int32 k = InjLower(World, Npc); World.Injuries.IsValidIndex(k) && World.Injuries[k].Npc == Npc; ++k)
	{
		Work = FMath::Min(Work, InjuryDef((EFightPart)World.Injuries[k].Part, (EWoundSeverity)World.Injuries[k].Severity).WorkPerMille);
	}
	const uint32 M = InjMarks(World, Npc);
	if (M & BodyMark::LostHand) { Work = Work * Rules.LostHandWork / 1000; }
	else if (M & BodyMark::WeakArm) { Work = Work * Rules.WeakArmWork / 1000; }
	if (M & BodyMark::LostEye) { Work = Work * Rules.LostEyeWork / 1000; }
	return Work;
}

int32 InjuryWalkPerMille(const FSimWorld& World, FNpcId Npc)
{
	if (World.Injuries.Num() == 0 && World.BodyMarks.Num() == 0) { return 1000; }
	int32 Walk = 1000;
	for (int32 k = InjLower(World, Npc); World.Injuries.IsValidIndex(k) && World.Injuries[k].Npc == Npc; ++k)
	{
		Walk = FMath::Min(Walk, InjuryDef((EFightPart)World.Injuries[k].Part, (EWoundSeverity)World.Injuries[k].Severity).WalkPerMille);
	}
	return (InjMarks(World, Npc) & BodyMark::Limp) ? Walk * World.Conflict.Injury.LimpWalk / 1000 : Walk;
}

bool IsBedridden(const FSimWorld& World, FNpcId Npc)
{
	for (int32 k = InjLower(World, Npc); World.Injuries.IsValidIndex(k) && World.Injuries[k].Npc == Npc; ++k)
	{
		if (InjuryDef((EFightPart)World.Injuries[k].Part, (EWoundSeverity)World.Injuries[k].Severity).bBed) { return true; }
	}
	return false;
}

uint32 GetVisibleMarks(const FSimWorld& World, FNpcId Npc) { return InjMarks(World, Npc); }

void AddInjuryOptions(const FSimWorld& World, const FNpcRecord& R, FActivityOptions& Options)
{
	using namespace SimUtility;
	if (World.Injuries.Num() == 0) { return; }
	if (IsBedridden(World, R.Identity.Id))
	{
		Options.RemoveAll([](const FActivityOption& O)
		{
			return O.Option != EActivityOption::Eat && O.Option != EActivityOption::Sleep && O.Option != EActivityOption::Idle && O.Option != EActivityOption::Collapse;
		});
		return;
	}
	if (!HealthOn(World) || R.GetAgeYears(World.Now) < 12) { return; }
	if (Options.ContainsByPredicate([](const FActivityOption& O) { return O.Option == EActivityOption::Care; })) { return; }   // un malade l'attend deja
	const FHealthRules& H = World.Health;
	const FSimLocation* Home = FindLocation(World, R.State.Home);
	if (!Home) { return; }
	const int32 N = World.Injuries.Num();
	const int32 Start = (int32)(SimSeed::Combine(R.Identity.Id.Value, (uint64)(World.Now / SimTime::Day)) % (uint64)N);
	int32 BestPull = 0;
	FLocationId Where;
	for (int32 k = 0; k < FMath::Min(N, H.CareMaxReads); ++k)
	{
		const FSimInjury& I = World.Injuries[(Start + k) % N];
		const FNpcRecord* S = World.FindNpc(I.Npc);
		if (!S || I.Npc == R.Identity.Id || I.Severity < (uint8)EWoundSeverity::Strong || I.Care >= World.Conflict.Injury.CareSessions) { continue; }
		const FSimLocation* At = FindLocation(World, S->State.Home);
		const int32 Opinion = GetOpinion(World, R.Identity.Id, I.Npc, World.Now);
		if (!At || Opinion <= 0) { continue; }
		const FIntVector D = At->PositionMeters - Home->PositionMeters;
		int64 Pull = FMath::Min(One, Opinion * H.CarePerOpinion);
		if (I.Severity == (uint8)EWoundSeverity::Strong) { Pull = Pull * 700 / 1000; }
		Pull = Pull * H.CareDistanceMeters / (H.CareDistanceMeters + FMath::Abs(D.X) + FMath::Abs(D.Y));
		if (Pull > BestPull) { BestPull = (int32)Pull; Where = S->State.Home; }
	}
	if (!Where.IsValid()) { return; }
	const int32 Values = ValueAt(World, R, ESimValue::Family) + ValueAt(World, R, ESimValue::Faith) - 100;
	const int32 C[] = { BestPull, InvQuadratic(R.Needs[(int32)ENeed::Fatigue].ValueAt(World.Now)), FMath::Max(300, Daylight(World.Now)) };
	FActivityOption& O = Options.AddDefaulted_GetRef();
	O.Option = EActivityOption::Care;
	O.Choice.Type = ENpcActivity::Care;
	O.Choice.Location = Where;
	O.Choice.DurationMinutes = H.CareMinutes;
	O.Score = (int32)((int64)Combine(C, UE_ARRAY_COUNT(C)) * (One + 3 * Values) / One);
	O.AddTerm(EScoreTerm::Bond, C[0]);
	O.AddTerm(EScoreTerm::Fatigue, C[1]);
}

bool InjuryCareEnd(FSimWorld& World, FNpcId Carer, FLocationId Where)
{
	int32 Best = INDEX_NONE;
	for (int32 k = 0; k < World.Injuries.Num(); ++k)
	{
		const FSimInjury& I = World.Injuries[k];
		const FNpcRecord* S = World.FindNpc(I.Npc);
		if (!S || I.Npc == Carer || S->State.Home != Where || I.Severity < (uint8)EWoundSeverity::Strong || I.Care >= World.Conflict.Injury.CareSessions) { continue; }
		if (Best == INDEX_NONE || I.Severity > World.Injuries[Best].Severity) { Best = k; }
	}
	if (Best == INDEX_NONE) { return false; }
	++World.Injuries[Best].Care;
	++World.InjuryStats.CareGiven;
	const FNpcId Patient = World.Injuries[Best].Npc;
	AddService(World, Patient, Carer, EServiceKind::Care, 10);
	return true;
}

EFightEnd FightNow(FSimWorld& World, FNpcId A, FNpcId B, FLocationId Where, EFightIntent Intent, EFightWeapon WeaponA, EFightWeapon WeaponB, bool bSurprise, int32 MaxExchanges)
{
	const FNpcRecord* RA = World.FindNpc(A);
	const FNpcRecord* RB = World.FindNpc(B);
	const EViolenceKind Kind = Intent == EFightIntent::Kill ? EViolenceKind::Kill : Intent == EFightIntent::Rob ? EViolenceKind::Robbery : EViolenceKind::Assault;
	if (!RA || !RB || !IsSimulatedNpc(*RA) || !IsSimulatedNpc(*RB)) { return EFightEnd::None; }
	if (!IsAllowedTarget(World, A, B, Kind)) { ++World.ConflictStats.Refused; return EFightEnd::None; }

	FSimFight F;
	F.Id = (uint32)SimSeed::Combine(World.WorldSeed, ++World.LastFightNumber);   // deux villages n'ont pas les memes combats
	F.A = A;
	F.B = B;
	F.Where = Where;
	F.StartMinute = InjMinute(World);
	const int32 PA = InjPower(*RA), PB = InjPower(*RB);
	F.EdgeA = (int16)FMath::Clamp((PA - PB) * 300 / FMath::Max(1, PA + PB), -World.Conflict.Fight.HitEdgeMax, World.Conflict.Fight.HitEdgeMax);
	if (World.Legends.Branches.Num() > 0)                      // phase 11D : un heros que l'on prie
	{
		const int32 Hero = HeroFightEdge(World, A) - HeroFightEdge(World, B);
		F.EdgeA = (int16)(F.EdgeA + Hero);
		World.LegendStats.HeroFights += Hero != 0 ? 1 : 0;
	}
	F.CourageA = (int8)FMath::Clamp(PersonalityAt(World, *RA, EPersonalityAxis::Courage), -100, 100);
	F.CourageB = (int8)FMath::Clamp(PersonalityAt(World, *RB, EPersonalityAxis::Courage), -100, 100);
	F.Intent = (uint8)Intent;
	F.WeaponA = (uint8)WeaponA;
	F.WeaponB = (uint8)WeaponB;
	F.Surprise = bSurprise ? 1 : 0;

	FInjFight Heard;
	Heard.A = A;
	Heard.B = B;
	Heard.WeaponA = WeaponA;
	Heard.WeaponB = WeaponB;
	FCalculatedFight Resolver;
	Resolver.StartFight(World.Conflict.Fight, F, Heard);
	for (int32 k = 0; Resolver.Step(World.Conflict.Fight, F, Heard); ) { if (++k >= MaxExchanges) { break; } }
	if (Heard.Result == EFightEnd::None) { Heard.Result = EFightEnd::Stopped; }
	FInjuryStats& S = World.InjuryStats;
	++S.Fights;
	S.Exchanges += Heard.Exchanges;
	++S.ByEnd[(int32)Heard.Result];
	for (const FInjFight::FBlow& W : Heard.Blows) { AddInjury(World, W.To, W.Part, W.Severity, W.Weapon); }
	if (Heard.Result == EFightEnd::ADead || Heard.Result == EFightEnd::BDead)
	{
		++S.KilledOnSpot;
		KillNpc(World, Heard.Result == EFightEnd::ADead ? A : B, EChronicleType::Killing, false);   // personne ne le sait encore
	}
	return Heard.Result;
}

bool ValidateInjuries(const FSimWorld& World, FString& OutError)
{
	int32 Same = 0;
	for (int32 k = 0; k < World.Injuries.Num(); ++k)
	{
		const FSimInjury& I = World.Injuries[k];
		const FNpcRecord* R = World.FindNpc(I.Npc);
		if (!R || !R->State.bAlive) { OutError = FString::Printf(TEXT("blessure de %u, qui n'est pas vivant"), I.Npc.Value); return false; }
		if (k > 0 && World.Injuries[k - 1].Npc.Value > I.Npc.Value) { OutError = TEXT("blessures mal triees"); return false; }
		Same = k > 0 && World.Injuries[k - 1].Npc == I.Npc ? Same + 1 : 1;
		if (Same > World.Conflict.Injury.MaxPerNpc) { OutError = FString::Printf(TEXT("%u a trop de blessures"), I.Npc.Value); return false; }
		if (I.Severity < 1 || I.Severity > 3 || I.Part >= (uint8)EFightPart::Count || I.EndMinute <= I.StartMinute) { OutError = TEXT("blessure hors des valeurs"); return false; }
	}
	for (int32 k = 1; k < World.BodyMarks.Num(); ++k)
	{
		if (World.BodyMarks[k - 1].Npc.Value >= World.BodyMarks[k].Npc.Value) { OutError = TEXT("marques mal triees"); return false; }
	}
	return true;
}

FString DescribeInjuries(const FSimWorld& World)
{
	const FInjuryStats& S = World.InjuryStats;
	FString Text = FString::Printf(TEXT("Combats : %lld, %.1f echanges en moyenne ; plaies %lld legeres, %lld fortes, %lld graves ; morts %lld sur place, %lld de leurs blessures ; %lld gueries, %lld marques, %lld soins ; blesses %d ; issues :"),
		(long long)S.Fights, S.Fights > 0 ? (double)S.Exchanges / S.Fights : 0.0, (long long)S.Wounds[1], (long long)S.Wounds[2], (long long)S.Wounds[3],
		(long long)S.KilledOnSpot, (long long)S.DiedOfWounds, (long long)S.Healed, (long long)S.Marks, (long long)S.CareGiven, World.Injuries.Num());
	for (int32 e = 1; e < (int32)EFightEnd::Count; ++e) { if (S.ByEnd[e] > 0) { Text += FString::Printf(TEXT(" %s %lld,"), FightEndName((EFightEnd)e), (long long)S.ByEnd[e]); } }
	return Text;
}

FString FormatInjurySheet(const FSimWorld& World, FNpcId Npc)
{
	static const TCHAR* Severity[] = { TEXT("?"), TEXT("legere"), TEXT("forte"), TEXT("grave") };
	static const TCHAR* Marks[] = { TEXT("boiterie"), TEXT("bras faible"), TEXT("main perdue"), TEXT("oeil perdu"), TEXT("cicatrice au visage"), TEXT("cicatrice au bras"), TEXT("marque de justice") };
	FString Text;
	for (int32 k = InjLower(World, Npc); World.Injuries.IsValidIndex(k) && World.Injuries[k].Npc == Npc; ++k)
	{
		const FSimInjury& I = World.Injuries[k];
		Text += FString::Printf(TEXT("  Blessure %s : %s, faite par %s, encore %d jours, %d soins\n"), Severity[FMath::Min<int32>(3, I.Severity)], FightPartName((EFightPart)I.Part),
			FightWeaponDef((EFightWeapon)I.Weapon).Name, FMath::Max(0, (I.EndMinute - InjMinute(World)) / (24 * 60)), (int32)I.Care);
	}
	const uint32 M = InjMarks(World, Npc);
	for (int32 b = 0; b < UE_ARRAY_COUNT(Marks); ++b) { if (M & (1u << b)) { Text += FString::Printf(TEXT("  Marque : %s\n"), Marks[b]); } }
	return Text;
}

FArchive& operator<<(FArchive& Ar, FSimInjury& I)
{
	Ar << I.Npc; Ar << I.Part; Ar << I.Severity; Ar << I.Weapon; Ar << I.Care; Ar << I.StartMinute; Ar << I.EndMinute;
	return Ar;
}

FArchive& operator<<(FArchive& Ar, FSimBodyMarks& M) { Ar << M.Npc; Ar << M.Bits; return Ar; }
