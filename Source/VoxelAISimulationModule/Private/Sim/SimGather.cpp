#include "Sim/SimGather.h"
#include "Sim/SimWorld.h"
#include "Sim/SimAssembly.h"
#include "Sim/SimFaith.h"
#include "Sim/SimFeast.h"
#include "Sim/SimGroup.h"
#include "Sim/SimRank.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

DEFINE_LOG_CATEGORY_STATIC(LogSimGather, Log, All);

// Phase 11E : ce que l'on voit d'un rassemblement. Noms prefixes "Gth".
namespace
{
	int32 GthToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
	int32 GthMinute(const FSimWorld& World) { return (int32)((World.Now % SimTime::Day) / 60); }
	uint32 GthMix(uint32 A, uint32 B) { return (uint32)SimSeed::Combine(A, B); }

	FSimGatherPerson GthBody(const FSimWorld& World, const FNpcRecord& R)
	{
		FSimGatherPerson P;
		P.Npc = R.Identity.Id.Value;
		P.Look = R.Identity.AppearanceSeed;
		const int32 Adult = R.Identity.AdultHeightCm > 0 ? R.Identity.AdultHeightCm : 170;
		const int32 Age = R.GetAgeYears(World.Now);
		P.HeightCm = (uint16)(Age >= 16 ? Adult : Adult * (45 + Age * 55 / 16) / 100);
		P.Sex = (uint8)R.Identity.Sex;
		GatherView::OutfitOf(World, R, P.Cloth, P.Badge);
		return P;
	}

	EGatherPose GthPrayer(EPowerSource Power)
	{
		return Power == EPowerSource::Ki ? EGatherPose::PrayKi : Power == EPowerSource::Mana ? EGatherPose::PrayMana : Power == EPowerSource::Fruit ? EGatherPose::PrayFruit : EGatherPose::Listen;
	}
}

// =====================================================================
//  La table des tenues
// =====================================================================
bool ParseOutfits(const FString& Json, TArray<FOutfitDef>& Out, TArray<FString>& OutErrors)
{
	Out.Reset();
	TArray<TSharedPtr<FJsonValue>> Rows;
	if (!FJsonSerializer::Deserialize(TJsonReaderFactory<TCHAR>::Create(Json), Rows)) { OutErrors.Add(TEXT("Outfits.json : illisible")); return false; }
	static const TCHAR* Shapes[] = { TEXT(""), TEXT("Disc"), TEXT("Bar"), TEXT("Ring"), TEXT("Diamond"), TEXT("Wave"), TEXT("Square") };
	for (const TSharedPtr<FJsonValue>& V : Rows)
	{
		const TSharedPtr<FJsonObject>* O = nullptr;
		FString Key;
		if (!V.IsValid() || !V->TryGetObject(O) || !(*O)->TryGetStringField(TEXT("Key"), Key) || Key.IsEmpty()) { OutErrors.Add(TEXT("Outfits.json : une ligne sans cle")); continue; }
		if (Out.ContainsByPredicate([&Key](const FOutfitDef& D) { return D.Key == FName(*Key); })) { OutErrors.Add(FString::Printf(TEXT("Outfits.json : '%s' en double"), *Key)); continue; }
		FOutfitDef D;
		D.Key = FName(*Key);
		const TArray<TSharedPtr<FJsonValue>>* C = nullptr;
		if ((*O)->TryGetArrayField(TEXT("Color"), C) && C->Num() == 3)
		{
			auto At = [C](int32 k) { double N = 0.0; (*C)[k]->TryGetNumber(N); return (uint8)FMath::Clamp((int32)N, 0, 255); };
			D.Color = FColor(At(0), At(1), At(2));
		}
		else { OutErrors.Add(FString::Printf(TEXT("Outfits.json : '%s', une couleur est faite de trois nombres"), *Key)); }
		(*O)->TryGetStringField(TEXT("Emblem"), D.Emblem);
		(*O)->TryGetStringField(TEXT("Mesh"), D.Mesh);
		(*O)->TryGetStringField(TEXT("Material"), D.Material);
		bool bKnown = false;
		for (const TCHAR* S : Shapes) { bKnown |= D.Emblem == S; }
		if (!bKnown) { OutErrors.Add(FString::Printf(TEXT("Outfits.json : '%s', forme '%s' inconnue"), *Key, *D.Emblem)); D.Emblem.Empty(); }
		if (Out.Num() < 255) { Out.Add(MoveTemp(D)); }
	}
	if (Out.Num() == 0 || Out[0].Key != FName(TEXT("None"))) { OutErrors.Add(TEXT("Outfits.json : la premiere ligne doit etre 'None'")); return false; }
	return OutErrors.Num() == 0;
}

const TArray<FOutfitDef>& DefaultOutfits()
{
	static TArray<FOutfitDef> Table = []()
	{
		TArray<FOutfitDef> T;
		TArray<FString> Errors;
		FString Text;
		const FString Path = FPaths::Combine(GetDefaultSimCatalogDirectory(), TEXT("Outfits.json"));
		if (!FFileHelper::LoadFileToString(Text, *Path) || !ParseOutfits(Text, T, Errors))
		{
			for (const FString& E : Errors) { UE_LOG(LogSimGather, Warning, TEXT("%s"), *E); }
			if (T.Num() == 0 || T[0].Key != FName(TEXT("None"))) { T.Reset(); FOutfitDef D; D.Key = TEXT("None"); T.Add(D); }   // tout le monde en tenue ordinaire
		}
		return T;
	}();
	return Table;
}

int32 FindOutfit(FName Key)
{
	const int32 At = DefaultOutfits().IndexOfByPredicate([Key](const FOutfitDef& D) { return D.Key == Key; });
	return FMath::Max(0, At);
}

// =====================================================================
//  Qui porte quoi
// =====================================================================
EPowerSource GatherView::ShownPower(const FSimWorld& World, const FNpcRecord& R)
{
	const FSimFaith* F = FaithOf(World, R);
	return F ? PowerOfSchool(World, F->Has(FaithFlag::Pretends) ? World.Cult.Dominant : F->School) : EPowerSource::None;
}

void GatherView::OutfitOf(const FSimWorld& World, const FNpcRecord& R, uint8& OutCloth, uint8& OutBadge)
{
	OutCloth = OutBadge = 0;
	const FSimFaith* F = FaithOf(World, R);
	// La foi affichee : qui se cache porte les couleurs de tout le monde. Une foi tiede ne se montre pas.
	const uint8 School = !F ? FaithSchool::None : F->Has(FaithFlag::Pretends) ? World.Cult.Dominant : F->School;
	const FSchoolDef* S = F && (F->Has(FaithFlag::Pretends) || F->Faith >= 40) ? SchoolDef(World, School) : nullptr;
	OutBadge = S ? (uint8)FindOutfit(S->Id) : 0;
	const FSimJobDef* Job = FindJob(World, R.State.Job);
	if (Job && Job->bClergy) { OutCloth = (uint8)FindOutfit(TEXT("Clergy")); return; }
	const ERank Rank = SocietyOn(World) ? RankOf(World, R) : ERank::Common;
	if (Rank == ERank::Ruling || Rank == ERank::Sovereign) { OutCloth = (uint8)FindOutfit(TEXT("Ruling")); return; }
	if (Rank == ERank::Notable) { OutCloth = (uint8)FindOutfit(TEXT("Notable")); return; }
	if (Rank == ERank::Destitute) { OutCloth = (uint8)FindOutfit(TEXT("Destitute")); return; }
	for (const FSimMember& M : MembershipsOf(World, R.Identity.Id))
	{
		const FSimGroup* G = FindGroup(World, M.Group);
		// Jamais une societe secrete, jamais une bande : la tenue ne trahit personne.
		if (!G) { continue; }
		if (G->Kind == (uint8)EGroupKind::Craft) { OutCloth = (uint8)FindOutfit(TEXT("Craft")); return; }
		if (G->Kind == (uint8)EGroupKind::Brotherhood) { OutCloth = (uint8)FindOutfit(TEXT("Brotherhood")); return; }
		if (G->Kind == (uint8)EGroupKind::Adventurers) { OutCloth = (uint8)FindOutfit(TEXT("Adventurers")); return; }
	}
}

// =====================================================================
//  Les scenes
// =====================================================================
void GatherView::Collect(const FSimWorld& World, TArray<FSimGatherView>& Out)
{
	Out.Reset();
	const int32 Today = GthToday(World), Minute = GthMinute(World);
	const FAssemblyStats& Vote = World.AssemblyStats;
	const bool bVoted = Vote.ShownDay == Today;
	static_assert((int32)EGatherKind::Count == 4, "une scene par sorte de rassemblement");
	FSimGatherView Views[(int32)EGatherKind::Count];
	const FNpcRecord* Leads[(int32)EGatherKind::Count] = {};
	if (FaithOn(World)) { const FNpcId P = FindClergy(World); Leads[(int32)EGatherKind::Ceremony] = P.IsValid() ? World.FindNpc(P) : nullptr; }

	TArray<FNpcId> Speakers;
	if (World.Assembly.Day == Today) { AssemblySpeakers(World, Speakers); }
	if (Speakers.Num() > 0 && !bVoted)                             // chacun son tour, dix minutes
	{
		Leads[(int32)EGatherKind::Assembly] = World.FindNpc(Speakers[(Minute / 10) % Speakers.Num()]);
	}
	const FSimFeast& T = World.Feasts.Tonight;
	// La fete est reglee dix minutes avant que l'on se quitte : on se souvient de laquelle c'etait.
	const uint8 FeastKind = T.Day == Today ? T.Kind : World.Feasts.LastDay == Today ? World.Feasts.LastKind : 0;
	TArray<FNpcId> Fighters;
	EContest Contest = EContest::None;
	if (T.Day == Today && Minute >= World.FeastRules.EndMinute - 40) { FeastContenders(World, Contest, Fighters); }

	for (const FNpcRecord& R : World.Population)                   // une seule boucle ; Population est triee par numero
	{
		const FNpcActivity& A = R.State.Activity;
		const EGatherKind Kind = A.Type == ENpcActivity::Ceremony ? EGatherKind::Ceremony : A.Type == ENpcActivity::Assembly ? EGatherKind::Assembly : A.Type == ENpcActivity::Feast ? EGatherKind::Feast : EGatherKind::None;
		if (Kind == EGatherKind::None || A.Arrive > World.Now || !IsSimulatedNpc(R)) { continue; }
		FSimGatherView& V = Views[(int32)Kind];
		const FNpcId Id = R.Identity.Id;
		++V.Total;
		V.Place = A.Location;
		const bool bLead = Leads[(int32)Kind] == &R;
		const bool bHand = Kind == EGatherKind::Assembly && bVoted && Algo::BinarySearch(Vote.Hands, Id.Value) != INDEX_NONE;
		// La liste est coupee a la fin, apres le tri. Ceux que l'on doit voir y entrent toujours.
		if (!bLead && !bHand && !(Kind == EGatherKind::Feast && Fighters.Contains(Id)) && V.People.Num() >= MaxPeople) { continue; }
		FSimGatherPerson P = GthBody(World, R);
		EGatherPose Pose = EGatherPose::Listen;
		switch (Kind)
		{
		case EGatherKind::Ceremony:
			// On prie au debut et a la fin ; entre les deux, on ecoute.
			if (Minute < World.FaithRules.CeremonyTo - 20 || Minute >= World.FaithRules.CeremonyEnd - 15) { Pose = GthPrayer(ShownPower(World, R)); }
			break;
		case EGatherKind::Assembly:
			if (bHand) { Pose = EGatherPose::HandUp; }
			break;
		default:
			if (FeastKind == (uint8)EFeast::Funeral) { Pose = EGatherPose::Mourn; break; }
			Pose = EGatherPose::EatDrink;
			// On danse par vagues : les plus sociables, jamais les tres vieux ni les tout petits.
			if (const int32 Age = R.GetAgeYears(World.Now); Age >= 7 && Age <= 60 && (GthMix(Id.Value, (uint32)(Minute / 30)) % 100) < (uint32)FMath::Clamp(30 + PersonalityAt(World, R, EPersonalityAxis::Sociability) / 3, 5, 65)) { Pose = EGatherPose::Dance; }
			break;
		}
		if (Fighters.Num() >= 2 && (Id == Fighters[(Minute / 10 * 2) % Fighters.Num()] || Id == Fighters[(Minute / 10 * 2 + 1) % Fighters.Num()])) { Pose = EGatherPose::Contest; }
		if (bLead) { Pose = EGatherPose::Lead; }
		P.Pose = (uint8)Pose;
		if (bLead) { V.People.Insert(P, 0); } else { V.People.Add(P); }
	}

	for (int32 k = 1; k < (int32)EGatherKind::Count; ++k)
	{
		FSimGatherView& V = Views[k];
		if (V.People.Num() == 0) { continue; }
		V.Kind = (EGatherKind)k;
		V.Power = (uint8)PowerOfSchool(World, World.Cult.Dominant);
		if (V.Kind == EGatherKind::Ceremony) { V.Sub = V.Power; V.StartMinute = World.FaithRules.CeremonyFrom; V.EndMinute = World.FaithRules.CeremonyEnd; }
		else if (V.Kind == EGatherKind::Assembly)
		{
			V.Sub = bVoted ? World.Assembly.LastTopic : World.Assembly.Topic;
			V.bVoted = bVoted;
			V.Yes = bVoted ? World.Assembly.Yes : 0;
			V.No = bVoted ? World.Assembly.No : 0;
			V.StartMinute = World.Society.Assembly.StartMinute; V.EndMinute = World.Society.Assembly.EndMinute;
		}
		else { V.Sub = FeastKind; V.Contest = Fighters.Num() >= 2 ? (uint8)Contest : 0; V.StartMinute = World.FeastRules.FromMinute; V.EndMinute = World.FeastRules.EndMinute; }
		// Ceux qui se battent et ceux qui votent oui ne doivent jamais manquer sur l'image : ils passent devant.
		V.People.StableSort([](const FSimGatherPerson& L, const FSimGatherPerson& R)
		{
			auto Rank = [](uint8 P) { return P == (uint8)EGatherPose::Lead ? 0 : P == (uint8)EGatherPose::Contest || P == (uint8)EGatherPose::HandUp ? 1 : 2; };
			return Rank(L.Pose) < Rank(R.Pose);
		});
		if (V.People.Num() > MaxPeople) { V.People.SetNum(MaxPeople); }      // apres le tri : une main levee ne se perd pas dans la foule
		Out.Add(MoveTemp(V));
	}
}

const TCHAR* GatherView::PoseName(EGatherPose Pose)
{
	static const TCHAR* Names[] = { TEXT("ecoute"), TEXT("mene"), TEXT("prie, debout, le souffle lent"), TEXT("prie, les mains ouvertes"), TEXT("prie, la main sur la poitrine"), TEXT("leve la main"), TEXT("danse"), TEXT("mange et boit"), TEXT("concourt"), TEXT("se recueille") };
	static_assert(UE_ARRAY_COUNT(Names) == (int32)EGatherPose::Count, "un nom par posture");
	return Names[(int32)Pose < (int32)EGatherPose::Count ? (int32)Pose : 0];
}
const TCHAR* GatherView::KindName(EGatherKind Kind)
{
	static const TCHAR* Names[] = { TEXT("rien"), TEXT("ceremonie"), TEXT("assemblee"), TEXT("fete") };
	return Names[(int32)Kind < (int32)EGatherKind::Count ? (int32)Kind : 0];
}

FString GatherView::Describe(const FSimWorld& World)
{
	TArray<FSimGatherView> Views;
	Collect(World, Views);
	FString Text = Views.Num() == 0 ? TEXT("Aucun rassemblement en ce moment") : FString();
	for (const FSimGatherView& V : Views)
	{
		int32 Of[(int32)EGatherPose::Count] = {};
		for (const FSimGatherPerson& P : V.People) { ++Of[P.Pose]; }
		Text += FString::Printf(TEXT("%s%s, %d presents :"), Text.IsEmpty() ? TEXT("") : TEXT("\n"), KindName(V.Kind), V.Total);
		for (int32 k = 0; k < (int32)EGatherPose::Count; ++k) { if (Of[k] > 0) { Text += FString::Printf(TEXT(" %s %d ;"), PoseName((EGatherPose)k), Of[k]); } }
		if (V.bVoted) { Text += FString::Printf(TEXT(" vote : pour %d, contre %d"), V.Yes, V.No); }
	}
	return Text;
}
