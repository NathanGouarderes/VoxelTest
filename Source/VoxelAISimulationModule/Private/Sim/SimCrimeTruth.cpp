#include "Sim/SimCrimeTruth.h"
#include "Sim/SimWorld.h"
#include "Sim/SimArchive.h"
#include "Algo/BinarySearch.h"

uint32 FCrimeTruth::Record(FSimWorld& World, FSimCrime Crime)
{
	Crime.Id = ++World.Crimes.LastId;
	Crime.Minute = (int32)(World.Now / 60);
	World.Crimes.Rows.Add(Crime);
	return Crime.Id;
}

const TArray<FSimCrime>& FCrimeTruth::Rows(const FSimWorld& World) { return World.Crimes.Rows; }
TArray<FSimCrime>& FCrimeTruth::MutableRows(FSimWorld& World) { return World.Crimes.Rows; }

int32 FCrimeTruth::ThiefCount(const FSimWorld& World, FNpcId Npc)
{
	const TArray<FSimThiefHabit>& H = World.Crimes.Habits;
	const int32 At = Algo::LowerBoundBy(H, Npc.Value, [](const FSimThiefHabit& X) { return X.Npc.Value; });
	return H.IsValidIndex(At) && H[At].Npc == Npc ? H[At].Count : 0;
}

int32 FCrimeTruth::ThiefLastDay(const FSimWorld& World, FNpcId Npc)
{
	const TArray<FSimThiefHabit>& H = World.Crimes.Habits;
	const int32 At = Algo::LowerBoundBy(H, Npc.Value, [](const FSimThiefHabit& X) { return X.Npc.Value; });
	return H.IsValidIndex(At) && H[At].Npc == Npc ? H[At].LastDay : MIN_int32 / 2;
}

void FCrimeTruth::ThiefScared(FSimWorld& World, FNpcId Npc, int32 UntilDay)
{
	TArray<FSimThiefHabit>& H = World.Crimes.Habits;
	const int32 At = Algo::LowerBoundBy(H, Npc.Value, [](const FSimThiefHabit& X) { return X.Npc.Value; });
	if (!H.IsValidIndex(At) || H[At].Npc != Npc) { FSimThiefHabit New; New.Npc = Npc; H.Insert(New, At); }
	H[At].LastDay = FMath::Max(H[At].LastDay, UntilDay);          // Count ne bouge pas : une main vide n'use pas le frein moral
}

void FCrimeTruth::ThiefSucceeded(FSimWorld& World, FNpcId Npc)
{
	TArray<FSimThiefHabit>& H = World.Crimes.Habits;
	const int32 At = Algo::LowerBoundBy(H, Npc.Value, [](const FSimThiefHabit& X) { return X.Npc.Value; });
	if (!H.IsValidIndex(At) || H[At].Npc != Npc) { FSimThiefHabit New; New.Npc = Npc; H.Insert(New, At); }
	++H[At].Count;
	H[At].LastDay = (int32)(World.Now / SimTime::Day);
}

static FArchive& operator<<(FArchive& Ar, FSimCrime& C)
{
	Ar << C.Id; Ar << C.Author; Ar << C.Helper; Ar << C.Victim; Ar << C.Where; Ar << C.Minute; Ar << C.Amount; SimArchive::SerializeName(Ar, C.Good); Ar << C.Kind; Ar << C.Cause;
	return Ar;
}
static FArchive& operator<<(FArchive& Ar, FSimThiefHabit& H) { return Ar << H.Npc << H.LastDay << H.Count; }

void FCrimeTruth::Serialize(FArchive& Ar, FSimCrimeBook& Book) { Ar << Book.Rows; Ar << Book.Habits; Ar << Book.LastId; }
FArchive& operator<<(FArchive& Ar, FSimCrimeBook& Book) { FCrimeTruth::Serialize(Ar, Book); return Ar; }

const TCHAR* CrimeKindName(ECrimeKind Kind)
{
	static const TCHAR* Names[] = { TEXT("?"), TEXT("vol"), TEXT("sabotage"), TEXT("incendie"), TEXT("agression"), TEXT("meurtre"), TEXT("tromperie"), TEXT("destruction") };
	static_assert(UE_ARRAY_COUNT(Names) == (int32)ECrimeKind::Count, "un nom par crime");
	return (int32)Kind < (int32)ECrimeKind::Count ? Names[(int32)Kind] : TEXT("?");
}

FString FCrimeTruth::Describe(const FSimWorld& World, int32 MaxLines)
{
	int32 ByKind[(int32)ECrimeKind::Count] = {};
	for (const FSimCrime& C : World.Crimes.Rows) { ++ByKind[FMath::Min<int32>(C.Kind, (int32)ECrimeKind::Count - 1)]; }
	FString Text = TEXT("Crimes (verite) :");
	for (int32 k = 1; k < (int32)ECrimeKind::Count; ++k) { Text += FString::Printf(TEXT(" %s %d ;"), CrimeKindName((ECrimeKind)k), ByKind[k]); }
	for (int32 i = FMath::Max(0, World.Crimes.Rows.Num() - MaxLines); i < World.Crimes.Rows.Num(); ++i)
	{
		const FSimCrime& C = World.Crimes.Rows[i];
		Text += FString::Printf(TEXT("\n  %u, jour %d : %s par %u contre %u, %d %s"), C.Id, C.Minute / (24 * 60), CrimeKindName((ECrimeKind)C.Kind), C.Author.Value, C.Victim.Value, C.Amount,
			C.Good.IsNone() ? TEXT("") : *C.Good.ToString());
	}
	return Text;
}
