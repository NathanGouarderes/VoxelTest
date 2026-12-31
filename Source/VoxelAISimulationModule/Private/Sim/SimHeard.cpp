#include "Sim/SimHeard.h"
#include "Sim/SimWorld.h"
#include "Sim/SimTalk.h"

// Phase 11E : la page du joueur. Noms prefixes "Hrd".
namespace
{
	int32 HrdToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
}

bool Heard::IsAboutFaith(uint8 FactType)
{
	switch ((EFactType)FactType)
	{
	case EFactType::BrokeTaboo: case EFactType::Unbeliever: case EFactType::SawSign: case EFactType::BrokeAsylum: case EFactType::ChangedFaith: case EFactType::Heresy:
	case EFactType::Exploit: case EFactType::GodsAreMen: case EFactType::Emptied: case EFactType::SaysMasterFell: case EFactType::StrangerAtPrayer: return true;
	default: return false;
	}
}

void Heard::Keep(FSimWorld& World, const FSimHeard& Line)
{
	const FNpcRecord* P = World.FindNpc(Line.Player);
	if (!P || P->Identity.Kind == ENpcKind::Npc || !World.FindNpc(Line.Who) || Line.Kind == 0 || Line.Kind >= (uint8)EHeard::Count) { return; }
	const int32 Had = World.Heard.IndexOfByPredicate([&Line](const FSimHeard& X) { return X.Same(Line); });
	if (Had != INDEX_NONE) { World.Heard.RemoveAt(Had); }           // il revient a la fin, avec la date du jour
	int32 Mine = 0, Oldest = INDEX_NONE;
	for (int32 k = 0; k < World.Heard.Num(); ++k) { if (World.Heard[k].Player == Line.Player) { Oldest = Oldest == INDEX_NONE ? k : Oldest; ++Mine; } }
	if (Mine >= MaxPerPlayer) { World.Heard.RemoveAt(Oldest); }
	FSimHeard& L = World.Heard.Add_GetRef(Line);
	L.Day = HrdToday(World);
}

void Heard::Of(const FSimWorld& World, FNpcId Player, TArray<FSimHeard>& Out)
{
	Out.Reset();
	for (const FSimHeard& L : World.Heard) { if (L.Player == Player) { Out.Add(L); } }
}

bool Heard::Contrary(const FSimHeard& A, const FSimHeard& B)
{
	if (A.Kind != B.Kind) { return false; }
	if (A.Kind == (uint8)EHeard::Assembly) { return A.Subject == B.Subject && A.Side * B.Side < 0; }
	if (A.Kind != (uint8)EHeard::Fact) { return false; }
	if (A.Subject == B.Subject) { return A.About == B.About && A.Side * B.Side < 0; }   // l'un l'affirme, l'autre le nie
	// « J'ai vu un prodige » contre « ces dieux sont des gens ».
	auto Wonder = [](const FSimHeard& X) { return X.Side > 0 && (X.Subject == (uint8)EFactType::SawSign || X.Subject == (uint8)EFactType::Exploit); };
	auto Doubt = [](const FSimHeard& X) { return X.Side > 0 && X.Subject == (uint8)EFactType::GodsAreMen; };
	return (Wonder(A) && Doubt(B)) || (Doubt(A) && Wonder(B));
}

FString Heard::SpeechKey(const FSimHeard& L)
{
	switch ((EHeard)L.Kind)
	{
	case EHeard::Opening:  return FString::Printf(TEXT("Speech.Open.%s.%d"), *L.School.ToString(), L.Variant);
	case EHeard::Prayer:   return FString::Printf(TEXT("Speech.Pray.%s.%d"), *L.School.ToString(), L.Variant);
	case EHeard::Sermon:   return FString::Printf(TEXT("Speech.Sermon.%d.%d"), L.Subject, L.Variant);
	case EHeard::Assembly: return FString::Printf(TEXT("Speech.Assembly.%d.%s.%d"), L.Subject, L.Side >= 0 ? TEXT("For") : TEXT("Against"), L.Variant);
	default:               return FString();
	}
}

int32 Heard::NoticeStranger(FSimWorld& World, FNpcId Player)
{
	const FNpcRecord* P = World.FindNpc(Player);
	if (!P || P->Identity.Kind == ENpcKind::Npc) { return 0; }
	TArray<FNpcId> Here;
	for (const FNpcRecord& R : World.Population)
	{
		if (IsSimulatedNpc(R) && R.State.Activity.Type == ENpcActivity::Ceremony && R.State.Activity.Arrive <= World.Now && R.GetAgeYears(World.Now) >= 14) { Here.Add(R.Identity.Id); }
	}
	const int32 Num = FMath::Min(3, Here.Num());
	// Les memes pour tout le monde : repartis dans l'assistance, sans tirage.
	for (int32 k = 0; k < Num; ++k) { WitnessFact(World, Here[(k * Here.Num() + HrdToday(World)) / Num % Here.Num()], EFactType::StrangerAtPrayer, Player, 0); }
	return Num;
}

void SerializeHeard(FArchive& Ar, FSimWorld& World)
{
	int32 Num = World.Heard.Num();
	Ar << Num;
	if (Num < 0 || Num > 100000) { Ar.SetError(); return; }
	World.Heard.SetNum(Num);
	for (FSimHeard& L : World.Heard)
	{
		FString School = Ar.IsSaving() ? L.School.ToString() : FString();   // par son nom : le catalogue peut changer
		Ar << L.Player; Ar << L.Who; Ar << L.About; Ar << L.Day; Ar << School; Ar << L.Kind; Ar << L.Subject; Ar << L.Variant; Ar << L.Degree; Ar << L.Side;
		if (Ar.IsLoading()) { L.School = FName(*School.Left(64)); }
	}
}

bool ValidateHeard(const FSimWorld& World, FString& OutError)
{
	for (const FSimHeard& L : World.Heard) { if (L.Kind == 0 || L.Kind >= (uint8)EHeard::Count || !L.Player.IsValid()) { OutError = TEXT("Page du joueur : ligne inconnue"); return false; } }
	return true;
}
