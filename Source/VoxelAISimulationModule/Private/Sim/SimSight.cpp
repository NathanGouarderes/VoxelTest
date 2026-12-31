#include "Sim/SimSight.h"
#include "Sim/SimWorld.h"
#include "Sim/SimConflict.h"
#include "Sim/SimInjury.h"
#include "Sim/SimJustice.h"
#include "Sim/SimMind.h"
#include "Sim/SimOutlaw.h"
#include "Sim/SimSocial.h"
#include "Random/SimSeed.h"

// Phase 9B : temoins et indices. Noms prefixes "Sgt".
namespace
{
	int32 SgtDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
	{
		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Justice), 100 + Use);
		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(SimSeed::Combine(Key, A), B), (uint64)World.Now));
		return (int32)Rng.RangeInt(0, FMath::Max(0, Max));
	}

	int32 SgtDistance(FIntPoint A, FIntPoint B)
	{
		const int32 X = FMath::Abs(A.X - B.X), Y = FMath::Abs(A.Y - B.Y);
		return FMath::Max(X, Y) + FMath::Min(X, Y) * 2 / 5;      // sans racine : 4 % d'erreur au plus
	}

	// Quelqu'un qu'il connait, de meme sexe et de taille proche ; plutot quelqu'un dont il se mefie.
	FNpcId SgtMistake(const FSimWorld& World, FNpcId Watcher, const FNpcRecord& Real, FNpcId Victim)
	{
		FNpcId Best;
		int32 BestScore = MIN_int32;
		const int32 Height = Real.GetHeightCm(World.Now);
		for (const FNpcRecord& R : World.Population)
		{
			const FNpcId Id = R.Identity.Id;
			if (!IsSimulatedNpc(R) || Id == Watcher || Id == Real.Identity.Id || Id == Victim || R.Identity.Sex != Real.Identity.Sex || R.GetAgeYears(World.Now) < 16) { continue; }
			if (FMath::Abs(R.GetHeightCm(World.Now) - Height) > World.Justice.Sight.HeightCm || FamiliarityPerMille(World, Watcher, Id) < 800) { continue; }
			const int32 Score = SgtDraw(World, 1, SimSeed::Combine(Watcher.Value, Id.Value), 0, 100) - 2 * GetOpinion(World, Watcher, Id, World.Now);
			if (Score > BestScore) { BestScore = Score; Best = Id; }
		}
		return Best;
	}

	void SgtClue(FSimWorld& World, EClueKind Kind, int32 Value, int32 Strength, FIntPoint Meters)
	{
		FSimClue C;
		C.Day = (int32)(World.Now / SimTime::Day);
		C.Meters = Meters;
		C.Value = (uint16)Value;
		C.Kind = (uint8)Kind;
		C.Strength = (uint8)Strength;
		World.Clues.Add(C);
		++World.SightStats.Clues;
	}
}

int32 RecognisePerMille(const FSightRules& Rules, int32 Distance, int32 Light, int32 Familiarity, bool bHidden, bool bKnownScar)
{
	const int32 Range = Rules.RangeDark + Rules.RangeDay * Light / 1000;
	const int64 Near = FMath::Max(0, 1000 - Distance * 1000 / FMath::Max(1, Range));
	const int64 Value = Near * Familiarity / 1000 * (bHidden ? Rules.FaceHidden : 1000) / 1000;
	return (int32)FMath::Clamp<int64>(Value + (bKnownScar && Near > 0 ? Rules.ScarBonus : 0), 0, 1000);
}

int32 LightAt(const FSimWorld& World, FSimTime Time)
{
	const FSightRules& R = World.Justice.Sight;
	const int32 Hour = (int32)((Time % SimTime::Day) / 3600);
	if (Hour >= 7 && Hour < 19) { return R.LightDay; }
	if (Hour == 6 || Hour == 19) { return R.LightDusk; }
	const int32 Moon = (int32)((Time / SimTime::Day) % 29);     // pleine lune au milieu du cycle
	return Moon >= 9 && Moon <= 20 ? R.LightMoon : R.LightNight;
}

int32 FamiliarityPerMille(const FSimWorld& World, FNpcId Holder, FNpcId Other)
{
	const FNpcRecord* H = World.FindNpc(Holder);
	const FNpcRecord* O = World.FindNpc(Other);
	if (!H || !O) { return 100; }
	if (H->State.Home == O->State.Home) { return 1000; }
	const int32 HomeAt = (int32)H->State.Home.Value - 1, OtherAt = (int32)O->State.Home.Value - 1;
	if (World.NeighboursOfLocation.IsValidIndex(HomeAt) && World.NeighboursOfLocation[HomeAt].Contains(OtherAt)) { return 1000; }
	if (World.OpinionsByPair.Contains(MakeOpinionPairKey(Holder, Other))) { return 800; }
	return 400;                                                  // un village de sept cents ames : deja vu
}

int32 FootprintClass(const FSimWorld& World, const FNpcRecord& R)
{
	const int32 Size = FMath::Clamp((R.GetHeightCm(World.Now) - 140) / 8, 0, 7);
	return Size + ((GetVisibleMarks(World, R.Identity.Id) & BodyMark::Limp) ? 16 : 0);
}

int32 ClothColour(const FSimWorld& World, FNpcId Npc)
{
	const FNpcRecord* R = World.FindNpc(Npc);
	return R ? (int32)(R->Identity.AppearanceSeed % 8) : 0;      // huit teintures : un homme sur huit porte la meme
}

int32 SightAct(FSimWorld& World, const FSimAct& Act)
{
	const FNpcRecord* A = World.FindNpc(Act.Author);
	if (!JusticeOn(World) || !A) { return 0; }
	const FSightRules& Rules = World.Justice.Sight;
	FSightStats& S = World.SightStats;
	++S.Acts;
	const int32 Light = LightAt(World, World.Now), Range = Rules.RangeDark + Rules.RangeDay * Light / 1000;
	const uint32 Marks = GetVisibleMarks(World, Act.Author);

	struct FSgtWatcher { FNpcId Id; int32 Distance; };
	TArray<FSgtWatcher, TInlineAllocator<32>> Seen;
	for (const FNpcRecord& R : World.Population)
	{
		const FNpcId Id = R.Identity.Id;
		if (!IsSimulatedNpc(R) || Id == Act.Author || Id == Act.Victim || R.GetAgeYears(World.Now) < 7 || R.State.Activity.Type == ENpcActivity::Sleep || R.State.Activity.Type == ENpcActivity::None) { continue; }
		const bool bArrived = R.State.Activity.Arrive <= World.Now;
		if (bArrived && Act.Where.IsValid() && R.State.Activity.Location == Act.Where) { Seen.Add({ Id, 4 }); continue; }
		if (Act.bInsideOnly) { continue; }
		const int32 D = SgtDistance(NpcPositionMeters(World, R, World.Now), Act.Meters);
		if (D > Range) { continue; }
		const FSimLocation* L = bArrived ? FindLocation(World, R.State.Activity.Location) : nullptr;
		if (L && L->Kind == ELocationKind::House && SgtDraw(World, 2, Id.Value, Act.Author.Value) >= Rules.IndoorsSeesOut) { continue; }
		if (D > 20 && SgtDraw(World, 3, Id.Value, Act.Author.Value) >= Rules.ClearView) { continue; }
		Seen.Add({ Id, D });
	}
	// Le guet : deux adultes, une maison chacun son tour, de 21 h a 3 h.
	const int32 Hour = (int32)((World.Now % SimTime::Day) / 3600);
	if (!Act.bInsideOnly && (Hour >= 21 || Hour < 3))
	{
		for (int32 k = 0, N = WatchersTonight(World); k < N; ++k)   // deux, et ceux que le village paie (phase 11C)
		{
			const FNpcId W = NightWatch(World, k);
			const int32 D = SgtDraw(World, 4, W.Value, (uint64)k, World.Justice.WatchRoundMeters);
			if (W.IsValid() && W != Act.Author && W != Act.Victim && D <= Range && !Seen.ContainsByPredicate([W](const FSgtWatcher& X) { return X.Id == W; })) { Seen.Add({ W, D }); }
		}
	}
	Seen.StableSort([](const FSgtWatcher& X, const FSgtWatcher& Y) { return X.Distance < Y.Distance; });
	if (Seen.Num() > Rules.MaxWatchers) { Seen.SetNum(Rules.MaxWatchers); }

	int32 Known = 0;
	for (const FSgtWatcher& W : Seen)
	{
		++S.Watchers;
		const int32 Rec = RecognisePerMille(Rules, W.Distance, Light, FamiliarityPerMille(World, W.Id, Act.Author), Act.bHidden, (Marks & (BodyMark::ScarFace | BodyMark::LostEye | BodyMark::Limp)) != 0);
		if (Rec < Rules.Believes) { ++S.Shapes; continue; }       // une silhouette : un acte, pas un visage
		FNpcId Named = Act.Author;
		if (Rec >= Rules.Sure) { ++S.Recognised; }
		else
		{
			++S.Believed;
			if (SgtDraw(World, 5, W.Id.Value, Act.Author.Value) < (Rules.Sure - Rec) * 1000 / 800)
			{
				Named = SgtMistake(World, W.Id, *A, Act.Victim);
				if (!Named.IsValid()) { continue; }
				++S.Mistaken;
			}
		}
		// Il est aussi sur de lui quand il se trompe : c'est tout le probleme.
		WitnessFact(World, W.Id, Act.Fact, Named, Act.Victim.Value, FMath::Max(Rec, 400));
		++Known;
	}

	if (Known > 0) { OutlawSeen(World, Act.Author); }            // un hors-la-loi reconnu : le haro

	// Ce qui reste sur place.
	const bool bRain = World.Weather.IsValid() && World.Weather->DayAt(World.Now / SimTime::Day).RainMm > 0;
	if (Act.Weapon > 0) { SgtClue(World, EClueKind::Wound, Act.Weapon, 95, Act.Meters); }
	if (SgtDraw(World, 6, Act.Author.Value, 0) < (bRain ? Rules.FootprintPerMille * 3 / 2 : Rules.FootprintPerMille)) { SgtClue(World, EClueKind::Footprint, FootprintClass(World, *A), 60, Act.Meters); }
	if (SgtDraw(World, 7, Act.Author.Value, 0) < Rules.ClothPerMille) { SgtClue(World, EClueKind::Cloth, ClothColour(World, Act.Author), 50, Act.Meters); }
	return Known;
}

int32 SightAt(FSimWorld& World, EFactType Fact, FNpcId Author, FNpcId Victim, FLocationId Where)
{
	const FSimLocation* L = JusticeOn(World) ? FindLocation(World, Where) : nullptr;
	if (!L || !Victim.IsValid()) { return 0; }
	FSimAct Act;
	Act.Fact = Fact;
	Act.Author = Author;
	Act.Victim = Victim;
	Act.Where = Where;
	Act.Meters = FIntPoint(L->PositionMeters.X, L->PositionMeters.Y);
	return SightAct(World, Act);
}

void SightVillageDay(FSimWorld& World)
{
	const FSightRules& R = World.Justice.Sight;
	const int32 Today = (int32)(World.Now / SimTime::Day);
	const bool bRain = World.Clues.Num() > 0 && World.Weather.IsValid() && World.Weather->DayAt(Today).RainMm > 0;
	World.Clues.RemoveAll([&](const FSimClue& C)
	{
		const int32 Age = Today - C.Day;
		return C.Kind == (uint8)EClueKind::Footprint ? Age > R.FootprintDays || (bRain && Age >= 1) : Age > (C.Kind == (uint8)EClueKind::Cloth ? R.ClothDays : R.OtherDays);
	});
}

FArchive& operator<<(FArchive& Ar, FSimClue& C) { Ar << C.Day; Ar << C.Meters.X; Ar << C.Meters.Y; Ar << C.Value; Ar << C.Kind; Ar << C.Strength; return Ar; }
