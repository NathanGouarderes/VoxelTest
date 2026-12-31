#include "Sim/SimFight.h"
#include "Random/SimSeed.h"

// Phase 9A, section 7 : le combat calcule. Il ne lit PAS le monde : seulement FSimFight. Noms prefixes "Fgt".
namespace
{
	const FFightWeaponDef FgtWeapons[(int32)EFightWeapon::Count] =
	{
		//  nom               forte grave (pour mille, par coup qui porte)
		{ TEXT("poings"),       60,   0 },
		{ TEXT("baton"),       180,  10 },
		{ TEXT("outil"),       330,  45 },   // fourche, marteau, hache
		{ TEXT("couteau"),     330,  60 },
		{ TEXT("epee"),        450, 100 },   // epee, lance
		{ TEXT("arc"),         330,  60 },   // [P] le premier echange seulement ; ensuite les poings
		{ TEXT("feu"),            0,   0 },   // jamais dans un combat
		{ TEXT("souffle"),        0,   0 },   // phase 12A, idem
		{ TEXT("gravats"),        0,   0 },
	};

	enum class EFgtUse : uint64 { Hit = 1, Severity = 2, Part = 3, GoOn = 4, Stop = 5, Die = 6 };

	// (combat, echange, personne, usage). Jamais l'heure.
	int32 FgtDraw(const FSimFight& F, FNpcId Who, EFgtUse Use)
	{
		uint64 Key = SimSeed::Combine(SimSeed::Combine((uint64)ESeedDomain::Fight, F.Id), F.Index);
		Key = SimSeed::Combine(SimSeed::Combine(Key, Who.Value), (uint64)Use);
		FSimRandom Rng(Key);
		return (int32)Rng.RangeInt(0, 999);
	}

	EFightWeapon FgtWeaponNow(const FSimFight& F, bool bA)
	{
		const EFightWeapon W = (EFightWeapon)(bA ? F.WeaponA : F.WeaponB);
		return W == EFightWeapon::Bow && F.Index > 0 ? EFightWeapon::Fists : W;
	}

	EWoundSeverity FgtStrike(const FFightRules& Rules, FSimFight& F, bool bA, IFightListener& Listener)
	{
		const FNpcId Who = bA ? F.A : F.B;
		const int32 Hit = FightHitPerMille(Rules, bA ? F.WoundsA : F.WoundsB, bA ? F.EdgeA : -F.EdgeA, bA && F.Surprise && F.Index == 0);
		EWoundSeverity S = EWoundSeverity::None;
		EFightPart Part = EFightPart::Torso;
		if (FgtDraw(F, Who, EFgtUse::Hit) < Hit)
		{
			const FFightWeaponDef& W = FightWeaponDef(FgtWeaponNow(F, bA));
			const int32 D = FgtDraw(F, Who, EFgtUse::Severity);
			S = D < W.GravePerMille ? EWoundSeverity::Grave : D < W.GravePerMille + W.StrongPerMille ? EWoundSeverity::Strong : EWoundSeverity::Light;
			int32 P = FgtDraw(F, Who, EFgtUse::Part);
			for (int32 k = 0; k < (int32)EFightPart::Count; ++k)
			{
				Part = (EFightPart)k;
				if (P < Rules.PartPerMille[k]) { break; }
				P -= Rules.PartPerMille[k];
			}
			if ((uint8)S >= (uint8)EWoundSeverity::Strong) { uint8& Taken = bA ? F.WoundsB : F.WoundsA; Taken = (uint8)FMath::Min(255, Taken + 1); }
		}
		Listener.OnExchange(F.Id, F.Index, Who, Part, S);
		return S;
	}

	bool FgtFinish(FSimFight& F, EFightEnd End, IFightListener& Listener)
	{
		F.End = (uint8)End;
		Listener.EndFight(F.Id, End);
		return false;
	}

	// Il veut tuer et l'autre ne se defend plus.
	bool FgtHelpless(const FFightRules& Rules, FSimFight& F, bool bVictimIsA, EFightEnd Otherwise, IFightListener& Listener)
	{
		if (FgtDraw(F, bVictimIsA ? F.A : F.B, EFgtUse::Die) < Rules.DownDiesPerMille) { return FgtFinish(F, bVictimIsA ? EFightEnd::ADead : EFightEnd::BDead, Listener); }
		return FgtFinish(F, Otherwise, Listener);              // laisse pour mort : le meilleur temoin
	}
}

const FFightWeaponDef& FightWeaponDef(EFightWeapon Weapon) { return FgtWeapons[(int32)Weapon < (int32)EFightWeapon::Count ? (int32)Weapon : 0]; }

int32 FightHitPerMille(const FFightRules& Rules, int32 AttackerWounds, int32 Edge, bool bSurprise)
{
	const int32 Hit = Rules.HitBase - Rules.HitPerWound * AttackerWounds + FMath::Clamp(Edge, -Rules.HitEdgeMax - Rules.HeroEdgeMax, Rules.HitEdgeMax + Rules.HeroEdgeMax) + (bSurprise ? Rules.HitSurprise : 0);
	return FMath::Clamp(Hit, Rules.HitMin, Rules.HitMax);
}

int32 FightGoOnPerMille(const FFightRules& Rules, int32 Courage, int32 WoundsTaken, int32 WoundsDealt)
{
	return FMath::Clamp(Rules.GoOnBase + Rules.GoOnPerCourage * Courage - Rules.GoOnPerWound * WoundsTaken + Rules.GoOnPerDealt * WoundsDealt, 0, Rules.GoOnMax);
}

void FCalculatedFight::StartFight(const FFightRules& Rules, FSimFight& Fight, IFightListener& Listener)
{
	Fight.Index = 0;
	Fight.End = (uint8)EFightEnd::None;
	Fight.WoundsA = Fight.WoundsB = 0;
}

bool FCalculatedFight::Step(const FFightRules& Rules, FSimFight& F, IFightListener& Listener)
{
	if (F.End != (uint8)EFightEnd::None) { return false; }
	if (F.Index >= Rules.MaxExchanges) { return FgtFinish(F, EFightEnd::Spent, Listener); }
	const bool bKill = F.Intent == (uint8)EFightIntent::Kill;

	// Chacun frappe. Les deux coups partent ensemble : celui qui tombe a frappe aussi.
	const EWoundSeverity OnB = FgtStrike(Rules, F, true, Listener);
	const bool bBReacts = !(F.Surprise && F.Index == 0);           // surpris : il n'a pas encore rendu de coup
	const EWoundSeverity OnA = bBReacts ? FgtStrike(Rules, F, false, Listener) : EWoundSeverity::None;
	if (OnA == EWoundSeverity::Grave) { return FgtFinish(F, EFightEnd::ADown, Listener); }
	if (OnB == EWoundSeverity::Grave) { return bKill ? FgtHelpless(Rules, F, false, EFightEnd::BDown, Listener) : FgtFinish(F, EFightEnd::BDown, Listener); }

	// Puis chacun compare continuer, fuir ou se rendre. Celui qui a ete attaque d'abord.
	const bool bBGoesOn = FgtDraw(F, F.B, EFgtUse::GoOn) < FightGoOnPerMille(Rules, F.CourageB, F.WoundsB, F.WoundsA);
	if (!bBGoesOn)
	{
		if (FgtDraw(F, F.B, EFgtUse::Stop) < Rules.FleePerMille) { return FgtFinish(F, EFightEnd::BFled, Listener); }
		return bKill ? FgtHelpless(Rules, F, false, EFightEnd::BYielded, Listener) : FgtFinish(F, EFightEnd::BYielded, Listener);
	}
	const int32 AGoOn = bKill ? Rules.GoOnMax - Rules.GoOnPerWound * F.WoundsA : FightGoOnPerMille(Rules, F.CourageA, F.WoundsA, F.WoundsB);
	if (FgtDraw(F, F.A, EFgtUse::GoOn) >= AGoOn)
	{
		return FgtFinish(F, bKill || FgtDraw(F, F.A, EFgtUse::Stop) < Rules.FleePerMille ? EFightEnd::AFled : EFightEnd::AYielded, Listener);
	}
	++F.Index;
	return true;
}

void FCalculatedFight::Run(const FFightRules& Rules, FSimFight& Fight, IFightListener& Listener)
{
	StartFight(Rules, Fight, Listener);
	while (Step(Rules, Fight, Listener)) {}
}

FFightMeasure MeasureFights(IFightResolver& Resolver, const FFightRules& Rules, EFightIntent Intent, EFightWeapon WeaponA, EFightWeapon WeaponB, bool bSurprise, int32 Count)
{
	struct FCounter : IFightListener
	{
		bool bStrong = false, bGrave = false;
		int32 Last = 0;
		EFightEnd Result = EFightEnd::None;
		virtual void OnExchange(uint32, int32 Index, FNpcId, EFightPart, EWoundSeverity Severity) override
		{
			Last = Index;
			bStrong |= (uint8)Severity >= (uint8)EWoundSeverity::Strong;
			bGrave |= Severity == EWoundSeverity::Grave;
		}
		virtual void EndFight(uint32, EFightEnd End) override { Result = End; }
	};
	FFightMeasure M;
	for (int32 i = 0; i < Count; ++i)
	{
		FSimFight F;
		F.Id = (uint32)i + 1;
		F.A.Value = 1;
		F.B.Value = 2;
		F.Intent = (uint8)Intent;
		F.WeaponA = (uint8)WeaponA;
		F.WeaponB = (uint8)WeaponB;
		F.Surprise = bSurprise ? 1 : 0;
		FCounter C;
		Resolver.StartFight(Rules, F, C);
		while (Resolver.Step(Rules, F, C)) {}
		++M.Fights;
		M.Exchanges += C.Last + 1;
		M.StrongWounded += C.bStrong ? 1 : 0;
		M.Grave += C.bGrave ? 1 : 0;
		M.Killed += C.Result == EFightEnd::ADead || C.Result == EFightEnd::BDead ? 1 : 0;
		M.Fled += C.Result == EFightEnd::AFled || C.Result == EFightEnd::BFled ? 1 : 0;
		M.Yielded += C.Result == EFightEnd::AYielded || C.Result == EFightEnd::BYielded ? 1 : 0;
		M.Down += C.Result == EFightEnd::ADown || C.Result == EFightEnd::BDown ? 1 : 0;
		M.Spent += C.Result == EFightEnd::Spent ? 1 : 0;
	}
	return M;
}

const TCHAR* FightEndName(EFightEnd End)
{
	static const TCHAR* Names[] = { TEXT("dure encore"), TEXT("l'auteur a fui"), TEXT("la cible a fui"), TEXT("l'auteur s'est rendu"), TEXT("la cible s'est rendue"),
		TEXT("l'auteur est a terre"), TEXT("la cible est a terre"), TEXT("l'auteur est mort"), TEXT("la cible est morte"), TEXT("epuises"), TEXT("separes") };
	static_assert(UE_ARRAY_COUNT(Names) == (int32)EFightEnd::Count, "un nom par issue");
	return (int32)End < (int32)EFightEnd::Count ? Names[(int32)End] : TEXT("?");
}

const TCHAR* FightPartName(EFightPart Part)
{
	static const TCHAR* Names[] = { TEXT("tete"), TEXT("torse"), TEXT("bras"), TEXT("jambe") };
	static_assert(UE_ARRAY_COUNT(Names) == (int32)EFightPart::Count, "un nom par partie");
	return (int32)Part < (int32)EFightPart::Count ? Names[(int32)Part] : TEXT("?");
}

FArchive& operator<<(FArchive& Ar, FSimFight& F)
{
	Ar << F.Id; Ar << F.A; Ar << F.B; Ar << F.Where; Ar << F.StartMinute; Ar << F.EdgeA; Ar << F.CourageA; Ar << F.CourageB; Ar << F.Intent;
	Ar << F.WeaponA; Ar << F.WeaponB; Ar << F.Index; Ar << F.WoundsA; Ar << F.WoundsB; Ar << F.Surprise; Ar << F.End;
	return Ar;
}
