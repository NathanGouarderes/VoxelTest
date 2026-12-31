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
	static_assert((int32)EGatherKind::Count == 5, "une scene par sorte de rassemblement");   // le danger : CollectDanger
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

bool GatherView::CollectDanger(const FSimWorld& World, FSimGatherView& Out)
{
	if (!DisasterOn(World) || World.Reactions.Num() + World.BuriedPeople.Num() + World.Bodies.Num() == 0) { return false; }
	const int32 Now = (int32)(World.Now / 60);
	Out = FSimGatherView();
	Out.Kind = EGatherKind::Danger;
	Out.MiddleMeters = World.LastDanger;
	auto Dm = [&Out](int32 Meters, int32 Middle, int32 Extra) { return (int16)FMath::Clamp((Meters - Middle) * 10 + Extra, -32000, 32000); };
	auto Put = [&](FSimGatherPerson& P, FIntPoint To, FIntPoint From, int32 RingDm)
	{
		// Autour du lieu, pas les uns sur les autres : la place vient de son numero.
		static const int32 CosK[8] = { 1000, 707, 0, -707, -1000, -707, 0, 707 };
		const uint32 H = GthMix(P.Npc, 0xD16u);
		const int32 k = H % 8, Reach = RingDm + (int32)(H / 8 % 14);
		P.X = Dm(To.X, Out.MiddleMeters.X, CosK[k] * Reach / 1000);
		P.Y = Dm(To.Y, Out.MiddleMeters.Y, CosK[(k + 6) % 8] * Reach / 1000);
		P.FromX = Dm(From.X, Out.MiddleMeters.X, CosK[k] * Reach / 1000);
		P.FromY = Dm(From.Y, Out.MiddleMeters.Y, CosK[(k + 6) % 8] * Reach / 1000);
	};
	for (const FNpcRecord& R : World.Population)
	{
		const FNpcActivity& A = R.State.Activity;
		if (!IsSimulatedNpc(R) || (A.Type != ENpcActivity::React && A.Type != ENpcActivity::Flee && A.Type != ENpcActivity::Rescue)) { continue; }
		const FSimReaction* Q = FindReaction(World, R.Identity.Id);
		if (A.Type != ENpcActivity::Rescue && (!Q || Now - Q->Minute > 4 * 60)) { continue; }
		++Out.Total;
		if (Out.People.Num() >= MaxPeople) { continue; }
		const bool bOnTheWay = World.Now < A.Arrive;
		const EReaction Choice = Q ? (EReaction)Q->Choice : EReaction::None;
		EGatherPose Pose = EGatherPose::Run;
		if (A.Type == ENpcActivity::Rescue) { Pose = bOnTheWay ? EGatherPose::Run : EGatherPose::Dig; }
		else if (Choice == EReaction::Freeze) { Pose = EGatherPose::Frozen; }
		else if (!bOnTheWay)
		{
			if (A.Type == ENpcActivity::Flee || Choice == EReaction::Hide || Choice == EReaction::Flee) { continue; }   // a l'abri, dedans
			Pose = Choice == EReaction::Help ? EGatherPose::Tend : Choice == EReaction::Beg ? EGatherPose::Beg : Choice == EReaction::Fight ? EGatherPose::Fight : EGatherPose::Call;
		}
		const FSimLocation* To = FindLocation(World, A.Location);
		const FSimLocation* From = FindLocation(World, A.From);
		if (!To) { continue; }
		const FIntPoint ToAt(To->PositionMeters.X, To->PositionMeters.Y), FromAt = From ? FIntPoint(From->PositionMeters.X, From->PositionMeters.Y) : ToAt;
		FSimGatherPerson P = GthBody(World, R);
		P.Pose = (uint8)Pose;
		Put(P, ToAt, FromAt, Pose == EGatherPose::Dig ? 45 : 65);
		Out.People.Add(P);
	}
	for (const FSimBody& B : World.Bodies)
	{
		const FNpcRecord* R = World.FindNpc(B.Npc);
		if (!R || Now - B.Minute > 24 * 60 || (!World.Disaster.bShowChildBodies && R->GetAgeYears(R->State.DeathTime) < 16)) { continue; }
		++Out.Total;
		FSimGatherPerson P = GthBody(World, *R);
		if (R->GetAgeYears(R->State.DeathTime) < 16) { P.Cloth = P.Badge = 0; }
		P.Pose = (uint8)(Now >= B.CoveredMinute ? EGatherPose::Covered : EGatherPose::Body);
		Put(P, FIntPoint(B.X, B.Y), FIntPoint(B.X, B.Y), 8);
		Out.People.Add(P);
	}
	return Out.People.Num() > 0;
}

const TCHAR* GatherView::PoseName(EGatherPose Pose)
{
	static const TCHAR* Names[] = { TEXT("ecoute"), TEXT("mene"), TEXT("prie, debout, le souffle lent"), TEXT("prie, les mains ouvertes"), TEXT("prie, la main sur la poitrine"), TEXT("leve la main"), TEXT("danse"), TEXT("mange et boit"), TEXT("concourt"), TEXT("se recueille"), TEXT("court"), TEXT("reste fige"), TEXT("supplie"), TEXT("se bat"), TEXT("creuse"), TEXT("soigne"), TEXT("appelle les siens"), TEXT("un corps"), TEXT("un corps sous un drap") };
	static_assert(UE_ARRAY_COUNT(Names) == (int32)EGatherPose::Count, "un nom par posture");
	return Names[(int32)Pose < (int32)EGatherPose::Count ? (int32)Pose : 0];
}
const TCHAR* GatherView::KindName(EGatherKind Kind)
{
	static const TCHAR* Names[] = { TEXT("rien"), TEXT("ceremonie"), TEXT("assemblee"), TEXT("fete"), TEXT("danger") };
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
