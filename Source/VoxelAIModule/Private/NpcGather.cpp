#include "NpcGather.h"

#include "ChunckManager.h"
#include "NpcInside.h"
#include "NpcLandSubsystem.h"
#include "Clock/WorldClockSubsystem.h"
#include "VoxelAIModule.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Net/UnrealNetwork.h"
#include "Settlement/FSettlementPlan.h"
#include "Sim/SimAssembly.h"
#include "Sim/SimFaith.h"
#include "Sim/SimFeast.h"
#include "Sim/SimGather.h"
#include "Sim/SimTalk.h"
#include "Sim/SimWorld.h"
#include "Talk/NpcTalkSubsystem.h"
#include "TownLife/TownCrowd.h"
#include "TownLife/TownLifeSubsystem.h"

namespace
{
	// Noms prefixes "NpcGat" : uniques dans le build unity.
	constexpr double NpcGatPeriod = 0.5;
	constexpr int64  NpcGatLate = 30 * 60;                     // secondes de jeu : au-dela, le village rattrape son retard
	constexpr double NpcGatLineS = 10.0;         // une phrase toutes les dix secondes
	constexpr double NpcGatReadS = 9.0;          // elle reste neuf secondes
	constexpr double NpcGatLeadS = 3.0;          // le temps que le modele commence a ecrire
	constexpr double NpcGatStayS = 10.0;         // reste dix secondes : on l'a remarque
	constexpr int32  NpcGatRows = 40;

	bool NpcGatMourn(const FSimGatherView& V) { return V.Kind == EGatherKind::Feast && V.Sub == (uint8)EFeast::Funeral; }

	// Combien viendront : la place est choisie une fois, au debut, quand presque personne n'est la.
	int32 NpcGatExpected(const FSimWorld& World, const FSimGatherView& V)
	{
		int32 Living = 0;
		for (const FNpcRecord& R : World.Population) { Living += IsSimulatedNpc(R) ? 1 : 0; }
		// Un vote par foyer, mais toute la maison vient : sept habitants sur dix etaient a l'assemblee de mai.
		int32 Come = V.Kind == EGatherKind::Assembly ? Living * 7 / 10 : Living / 2;
		if (World.Feasts.Tonight.Guests.Num() > 0 && V.Kind == EGatherKind::Feast) { Come = World.Feasts.Tonight.Guests.Num(); }
		return FMath::Min(FMath::Max(V.Total, Come), GatherView::MaxPeople);      // on n'en place jamais davantage
	}

}

// =====================================================================
//  L'acteur d'un joueur
// =====================================================================
ANpcGatherActor::ANpcGatherActor()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bOnlyRelevantToOwner = true;
	SetNetUpdateFrequency(2.f);
	SetCanBeDamaged(false);
	SetActorEnableCollision(false);
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Racine"));
}

bool ANpcGatherActor::IsNetRelevantFor(const AActor* RealViewer, const AActor* ViewTarget, const FVector& SrcLocation) const
{
	return RealViewer && RealViewer == GetOwner();
}

void ANpcGatherActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ANpcGatherActor, Scenes, COND_OwnerOnly);
}

void ANpcGatherActor::SetScenes(const TArray<FTownGatherView>& In)
{
	Scenes.SetNum(In.Num());
	for (int32 i = 0; i < In.Num(); ++i)
	{
		FNpcGatherScene& S = Scenes[i];
		const FTownGatherView& V = In[i];
		S.Kind = (uint8)V.Kind; S.Sub = V.Sub; S.Power = V.Power; S.Contest = V.Contest; S.bMourn = V.bMourn; S.bVoted = V.bVoted;
		S.Yes = V.Yes; S.No = V.No; S.Total = V.Total; S.Center = V.CenterCm;
		S.People.SetNum(V.People.Num());
		for (int32 k = 0; k < V.People.Num(); ++k)
		{
			const FTownGatherPerson& P = V.People[k];
			FNpcGatherRep& R = S.People[k];
			R.Npc = P.Npc; R.Look = P.Look; R.HeightCm = P.HeightCm; R.Slot = P.Slot; R.Sex = P.Sex; R.Pose = P.Pose; R.Cloth = P.Cloth; R.Badge = P.Badge; R.X = P.X; R.Y = P.Y; R.FromX = P.FromX; R.FromY = P.FromY;
		}
	}
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (PC && PC->IsLocalController()) { Publish(); }
}

void ANpcGatherActor::OnRep_Scenes() { Publish(); }

void ANpcGatherActor::Publish()
{
	UTownLifeSubsystem* Town = UTownLifeSubsystem::Get(GetWorld());
	if (!Town) { return; }
	TArray<FTownGatherView> Out;
	for (const FNpcGatherScene& S : Scenes)
	{
		FTownGatherView& V = Out.AddDefaulted_GetRef();
		V.Kind = S.Kind < (uint8)EGatherKind::Count ? (EGatherKind)S.Kind : EGatherKind::None;
		V.Sub = S.Sub; V.Power = S.Power; V.Contest = S.Contest; V.bMourn = S.bMourn; V.bVoted = S.bVoted; V.Yes = S.Yes; V.No = S.No; V.Total = S.Total; V.CenterCm = S.Center;
		for (const FNpcGatherRep& R : S.People)
		{
			FTownGatherPerson& P = V.People.AddDefaulted_GetRef();
			P.Npc = R.Npc; P.Look = R.Look; P.HeightCm = FMath::Clamp<uint16>(R.HeightCm, 50, 230); P.Sex = R.Sex;
			P.Pose = R.Pose < (uint8)EGatherPose::Count ? R.Pose : 0; P.Cloth = R.Cloth; P.Badge = R.Badge; P.Slot = R.Slot; P.X = R.X; P.Y = R.Y; P.FromX = R.FromX; P.FromY = R.FromY;
		}
	}
	Town->SetSimGathers(Out);
}

void ANpcGatherActor::ClientSpeech_Implementation(const FTalkScene& Speech, uint8 Line, uint32 Npc, const FString& Written, float Seconds)
{
	UNpcTalkSubsystem* Talk = UNpcTalkSubsystem::Get(GetWorld());
	if (!Talk || !Speech.Lines.IsValidIndex(Line)) { return; }
	const FString Text = Written.IsEmpty() ? TalkText::SimpleLine(Speech, Line, UNpcTalkSubsystem::LocalLanguage()) : Written;
	Talk->Hear(Speech.Serial, Line, Npc, TalkText::FirstName(Speech.Who[0].Name), Text, FMath::Clamp(Seconds, 1.f, 30.f), false, true);
}

void ANpcGatherActor::ServerAskPage_Implementation()
{
	const double Now = FPlatformTime::Seconds();
	if (Now < NextPage) { return; }
	NextPage = Now + 1.0;
	if (UNpcGatherSubsystem* Gather = UNpcGatherSubsystem::Get(GetWorld())) { Gather->SendPage(*this); }
}

void ANpcGatherActor::ClientPage_Implementation(bool bFirst, bool bLast, const TArray<FNpcHeardRow>& Rows)
{
	if (UNpcGatherSubsystem* Gather = UNpcGatherSubsystem::Get(GetWorld())) { Gather->TakePage(bFirst, bLast, Rows); }
}

// =====================================================================
//  La page
// =====================================================================
FSimHeard FNpcHeardRow::Sim() const
{
	FSimHeard H;
	H.Who = FNpcId(Who.Id); H.About = FNpcId(About.Id); H.Day = Day; H.School = FName(*School); H.Kind = Kind; H.Subject = Subject; H.Variant = Variant; H.Degree = Degree; H.Side = Side;
	return H;
}

FString FNpcHeardRow::Text(ETalkLanguage Language) const
{
	FTalkScene S;
	S.Who[0].Name = S.Who[1].Name = Who;
	S.Lines.AddDefaulted();
	if (Kind != (uint8)EHeard::Fact)
	{
		S.Speech.Add(Heard::SpeechKey(Sim()));
		return TalkText::SimpleLine(S, 0, Language);
	}
	FTalkFact& F = S.Facts.AddDefaulted_GetRef();
	F.DaysAgo = FTalkFact::NoDate;
	F.Type = Subject; F.Degree = Degree; F.Subject = About;      // un dementi se dit ailleurs : la phrase « ce n'est pas vrai » seule ne dirait pas de quoi l'on parle
	S.Lines[0].Topic = ETalkTopic::Fact;
	S.Lines[0].Fact = 0;
	FString T = TalkText::SimpleLine(S, 0, Language);
	if (Side < 0) { T = (Language == ETalkLanguage::French ? TEXT("« Ce n'est pas vrai », à propos de : ") : TEXT("\"That is not true\", about: ")) + T; }
	return T;
}

void UNpcGatherSubsystem::SendPage(ANpcGatherActor& Actor)
{
	UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(GetWorld());
	UNpcTalkSubsystem* Talk = UNpcTalkSubsystem::Get(GetWorld());
	const APlayerController* PC = Cast<APlayerController>(Actor.GetOwner());
	if (!Land || !Land->IsReady() || !Talk || !PC) { return; }
	const FSimWorld& Village = *Land->GetVillage();
	ETalkLanguage Language = ETalkLanguage::French;
	FNpcId Me;
	Talk->ListenerOf(*PC, Language, Me);
	TArray<FSimHeard> Mine;
	if (Me.IsValid()) { Heard::Of(Village, Me, Mine); }
	auto Names = [Talk](uint32 Id) { return Talk->PlayerNameOf(Id); };
	TArray<FNpcHeardRow> Rows;
	bool bFirst = true;
	for (int32 k = Mine.Num() - 1; k >= 0; --k)                  // la plus recente d'abord
	{
		FNpcHeardRow R;
		if (!TalkScene::NameOf(Village, Mine[k].Who.Value, Names, R.Who)) { continue; }
		if (Mine[k].About.IsValid()) { TalkScene::NameOf(Village, Mine[k].About.Value, Names, R.About); }
		R.Day = Mine[k].Day; R.School = Mine[k].School.IsNone() ? FString() : Mine[k].School.ToString();
		R.Kind = Mine[k].Kind; R.Subject = Mine[k].Subject; R.Variant = Mine[k].Variant; R.Degree = Mine[k].Degree; R.Side = Mine[k].Side;
		Rows.Add(MoveTemp(R));
		if (Rows.Num() == NpcGatRows) { Actor.ClientPage(bFirst, false, Rows); bFirst = false; Rows.Reset(); }
	}
	Actor.ClientPage(bFirst, true, Rows);
}

// =====================================================================
//  Le sous-systeme
// =====================================================================
UNpcGatherSubsystem* UNpcGatherSubsystem::Get(const UWorld* World) { return World ? World->GetSubsystem<UNpcGatherSubsystem>() : nullptr; }
bool UNpcGatherSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const { return WorldType == EWorldType::Game || WorldType == EWorldType::PIE; }
TStatId UNpcGatherSubsystem::GetStatId() const { RETURN_QUICK_DECLARE_CYCLE_STAT(UNpcGatherSubsystem, STATGROUP_Tickables); }

void UNpcGatherSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UWorld* World = GetWorld();
	if (!World) { return; }
	if (World->GetNetMode() != NM_DedicatedServer) { TickScreen(); }
	const double Now = FPlatformTime::Seconds();
	if (Now < NextTick || World->GetNetMode() == NM_Client) { return; }
	NextTick = Now + NpcGatPeriod;
	UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(World);
	if (Land && Land->IsReady())
	{
		TRACE_CPUPROFILER_EVENT_SCOPE(Npc_Gather);
		TickServer(*Land);
		WorstMs = FMath::Max(WorstMs, (FPlatformTime::Seconds() - Now) * 1000.0);
	}
}

void UNpcGatherSubsystem::GiveSlots(TMap<uint32, uint32>& Slots, TArray<FTownGatherPerson>& People)
{
	TSet<uint32> Used;
	TMap<uint32, uint32> Kept;
	for (const FTownGatherPerson& P : People)
	{
		const uint32* S = Slots.Find(P.Npc);
		if (S && (*S >> 16) == (uint32)TownGather::SeatOf((EGatherPose)P.Pose)) { Kept.Add(P.Npc, *S); Used.Add(*S); }
	}
	uint32 Next[(int32)EGatherSeat::Count] = {};
	for (FTownGatherPerson& P : People)
	{
		const uint32 Seat = (uint32)TownGather::SeatOf((EGatherPose)P.Pose);
		uint32* S = Kept.Find(P.Npc);
		if (!S)
		{
			while (Used.Contains(Seat << 16 | Next[Seat])) { ++Next[Seat]; }
			S = &Kept.Add(P.Npc, Seat << 16 | Next[Seat]);
			Used.Add(*S);
		}
		P.Slot = (uint16)(*S & 0xffff);
	}
	Slots = MoveTemp(Kept);
}

void UNpcGatherSubsystem::PlanSpeech(UNpcLandSubsystem& Land, FStage& Stage, int32 Minute, double Now)
{
	const FSimWorld& Village = *Land.GetVillage();
	UNpcTalkSubsystem* Talk = UNpcTalkSubsystem::Get(GetWorld());
	const bool bAssembly = Stage.Kind == EGatherKind::Assembly;
	// L'assemblee : le meme tour de dix minutes que la vue. La ceremonie : trois fois, au plus.
	const int32 Turn = bAssembly ? Minute / 10 : (Minute - Village.FaithRules.CeremonyFrom) / 40;
	const FTownGatherPerson* Lead = Stage.View.People.FindByPredicate([](const FTownGatherPerson& P) { return P.Pose == (uint8)EGatherPose::Lead; });
	if (!Talk || !Lead || Stage.View.bVoted || Turn < 0 || (!bAssembly && Turn > 2)) { Stage.Speech = FTalkScene(); Stage.Lines.Reset(); Stage.Turn = INDEX_NONE; return; }
	if (Turn == Stage.Turn && Lead->Npc == Stage.Speaker) { return; }
	Stage.Turn = Turn;
	Stage.TurnAt = Now + NpcGatLeadS;
	Stage.Speaker = Lead->Npc;
	Stage.Speech = FTalkScene();
	Stage.Lines.Reset();
	Stage.Written.Reset();
	Stage.Asked.Reset();
	Stage.Served.Reset();

	const FNpcId Who(Lead->Npc);
	const FNpcRecord* R = Village.FindNpc(Who);
	if (!R) { return; }
	const FSimFaith* F = FaithOf(Village, *R);
	const FSchoolDef* School = F ? SchoolDef(Village, F->Has(FaithFlag::Pretends) ? Village.Cult.Dominant : F->School) : nullptr;   // celle qu'il MONTRE
	const FSimFact* Said = nullptr;
	auto Add = [&](EHeard Kind, uint8 Subject, int32 Variant, int32 Side = 0)
	{
		FSimHeard H;
		H.Who = Who; H.Kind = (uint8)Kind; H.Subject = Subject; H.Variant = (uint8)(1 + (Variant % 3)); H.Side = (int8)Side;
		H.School = School ? School->Id : NAME_None;
		Stage.Lines.Add(H);
	};
	if (bAssembly)
	{
		TArray<FNpcId> Speakers;
		TArray<int32> Sides;
		AssemblySpeakers(Village, Speakers, &Sides);
		const int32 At = Speakers.IndexOfByKey(Who);
		if (At == INDEX_NONE || !Sides.IsValidIndex(At)) { return; }
		// Trois textes par camp : deux orateurs du meme avis ne disent pas la meme chose l'un apres l'autre.
		int32 Before = 0;
		for (int32 k = 0; k < At; ++k) { Before += Sides[k] == Sides[At] ? 1 : 0; }
		Add(EHeard::Assembly, Village.Assembly.Topic, Before + Turn / FMath::Max(1, Speakers.Num()), Sides[At]);
	}
	else if (School)
	{
		const FSermonPlan Sermon = PlanSermon(Village);
		const int32 V = Stage.Day + Turn;
		Add(EHeard::Opening, 0, V);
		Add(EHeard::Sermon, (uint8)Sermon.Kind, V);
		if (Turn == 0 && Sermon.Said) { Said = Sermon.Said; Add(EHeard::Fact, (uint8)Said->Type, 0, 1); Stage.Lines.Last().About = Said->Subject; Stage.Lines.Last().Degree = Said->Source == Who || Said->Subject == Who ? 0 : 1; }
		Add(EHeard::Prayer, 0, V);
	}
	if (Stage.Lines.Num() == 0) { return; }
	const uint32 Serial = HashCombineFast(HashCombineFast((uint32)Stage.Day, 0x11E0u + (uint32)Stage.Kind), HashCombineFast((uint32)Turn, Who.Value)) | 0x80000000u;
	if (!TalkScene::BuildSpeech(Village, Who, Said, Stage.Lines, Stage.View.Total, [Talk](uint32 Id) { return Talk->PlayerNameOf(Id); }, Serial, Stage.Speech)) { Stage.Speech = FTalkScene(); Stage.Lines.Reset(); return; }
	const AChunckManager* Manager = Land.GetManager();
	const double Vox = Manager ? FMath::Max((double)Manager->VoxelSize, 1.0) : 1.0;
	Stage.MouthZ = Manager ? Manager->TerrainGenerator.ComputeHeight((float)(Stage.Center.X / Vox), (float)(Stage.Center.Y / Vox)) * Vox + 155.0 : 0.0;
}

void UNpcGatherSubsystem::Speak(UNpcLandSubsystem& Land, FStage& Stage, double Now)
{
	if (Stage.Lines.Num() == 0) { return; }
	UNpcTalkSubsystem* Talk = UNpcTalkSubsystem::Get(GetWorld());
	FSimWorld& Village = *Land.GetVillage();
	const FVector Mouth(Stage.Center, Stage.MouthZ);
	const double Since = Now - Stage.TurnAt;
	const int32 Line = Since < 0.0 ? INDEX_NONE : (int32)(Since / NpcGatLineS);
	const double Left = NpcGatReadS - FMath::Fmod(FMath::Max(Since, 0.0), NpcGatLineS);
	for (const FViewer& V : Viewers)
	{
		const APlayerController* PC = V.PC.Get();
		const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
		ANpcGatherActor* Actor = V.Actor.Get();
		if (!Pawn || !Actor) { continue; }
		const FVector Ear = Pawn->GetPawnViewLocation();
		const double Dist = FVector::Dist(Ear, Mouth);
		ETalkLanguage Language = ETalkLanguage::French;
		FNpcId Me;
		Talk->ListenerOf(*PC, Language, Me);
		if (Dist < 2.0 * SpeechCm && !Stage.Asked.Contains(Language))
		{
			Stage.Asked.Add(Language);
			const TWeakObjectPtr<UNpcGatherSubsystem> Weak(this);
			const uint32 Serial = Stage.Speech.Serial;
			Talk->WriteSpeech(Stage.Speech, Language, [Weak, Serial, Language](const TArray<FString>& Lines, const FString&)
			{
				UNpcGatherSubsystem* Self = Weak.Get();
				FStage* Mine = Self && Lines.Num() > 0 ? Self->Stages.FindByPredicate([Serial](const FStage& X) { return X.Speech.Serial == Serial; }) : nullptr;
				if (Mine) { Mine->Written.Add(Language, Lines); }        // ne change que les phrases pas encore dites
			});
		}
		if (!Stage.Lines.IsValidIndex(Line) || Left < 4.0 || Dist > SpeechCm) { continue; }
		const TPair<uint32, uint8> Key(Actor->GetUniqueID(), (uint8)Line);
		if (Stage.Served.Contains(Key)) { continue; }
		if (Dist > BehindWallCm && Talk->IsWallBetween(Mouth, Ear, PC)) { continue; }
		Stage.Served.Add(Key);
		const TArray<FString>* Written = Stage.Written.Find(Language);
		Actor->ClientSpeech(Stage.Speech, (uint8)Line, Stage.Speaker, Written && Written->IsValidIndex(Line) ? (*Written)[Line] : FString(), (float)Left);
		++Sent;
		const FSimHeard& Said = Stage.Lines[Line];
		if (Me.IsValid() && (Said.Kind != (uint8)EHeard::Fact || Heard::IsAboutFaith(Said.Subject)))
		{
			FSimHeard H = Said;
			H.Player = Me;
			Heard::Keep(Village, H);
		}
	}
}

void UNpcGatherSubsystem::TickServer(UNpcLandSubsystem& Land)
{
	FSimWorld& Village = *Land.GetVillage();
	UTownLifeSubsystem* Town = UTownLifeSubsystem::Get(GetWorld());
	const UNpcInsideSubsystem* Inside = UNpcInsideSubsystem::Get(GetWorld());
	UNpcTalkSubsystem* Talk = UNpcTalkSubsystem::Get(GetWorld());
	const AChunckManager* M = Land.GetManager();
	if (!Town || !Town->GetPlan() || !Inside || !Talk || !M || !M->SettlementPlan.IsValid()) { return; }
	const double Now = FPlatformTime::Seconds();
	const int32 Today = (int32)(Village.Now / SimTime::Day), Minute = (int32)((Village.Now % SimTime::Day) / 60);

	// Apres un saut d'horloge, le village rattrape son retard : ce qu'il traverse alors n'est pas maintenant.
	const UWorldClockSubsystem* Clock = UWorldClockSubsystem::Get(GetWorld());
	const bool bLate = Clock && Clock->IsReady() && Clock->GetSimTime() - Village.Now > NpcGatLate;
	TArray<FSimGatherView> Views;
	if (!bLate)
	{
		GatherView::Collect(Village, Views);
		FSimGatherView Danger;
		if (GatherView::CollectDanger(Village, Danger)) { Views.Add(MoveTemp(Danger)); }   // phase 12A
	}
	TArray<FStage> Old = MoveTemp(Stages);
	Stages.Reset();
	for (const FSimGatherView& V : Views)
	{
		const bool bMourn = NpcGatMourn(V);
		const int32 Had = Old.IndexOfByPredicate([&](const FStage& X) { return X.Kind == V.Kind && X.Day == Today && X.Place == V.Place.Value && X.bMourn == bMourn; });
		FStage& S = Had != INDEX_NONE ? Stages.Add_GetRef(MoveTemp(Old[Had])) : Stages.AddDefaulted_GetRef();
		if (V.Kind == EGatherKind::Danger)
		{
			S.Kind = V.Kind; S.Day = Today; S.Place = V.Place.Value;
			S.Center = FVector2D(V.MiddleMeters) * 100.0;
			S.RadiusCm = 20000.0;
			S.bReady = S.bFound = true;
		}
		else if (Had == INDEX_NONE)
		{
			S.Kind = V.Kind; S.Day = Today; S.Place = V.Place.Value; S.bMourn = bMourn;
			S.RadiusCm = TownGather::RadiusFor(V.Kind, bMourn, NpcGatExpected(Village, V));
			const FSimLocation* L = FindLocation(Village, V.Place);
			FVector2D Near = L ? FVector2D(L->PositionMeters.X, L->PositionMeters.Y) * 100.0 : FVector2D::ZeroVector;
			const int32 At = M->SettlementPlan->FindBuildingIndex(Inside->BuildingOf(V.Place));
			if (At != INDEX_NONE) { Near = FVector2D(BuildingCenterXY(M->SettlementPlan->Buildings[At])) * FMath::Max(1.0, (double)M->VoxelSize); }
			S.Near = Near;
		}
		if (!S.bReady)                                           // l'endroit se cherche hors du fil principal : la scene parait quand il est la
		{
			const EGatherSite Site = Town->GetGatherSite(S.Near, S.RadiusCm, S.Center);
			if (Site == EGatherSite::Searching) { continue; }
			S.bReady = true;
			S.bFound = Site == EGatherSite::Found;
			if (!S.bFound) { S.Center = S.Near; }                    // village sans place libre : autour du batiment, plutot que rien
		}
		FTownGatherView& W = S.View;
		W.Kind = V.Kind; W.Sub = V.Sub; W.Power = V.Power; W.Contest = V.Contest; W.bMourn = bMourn; W.bVoted = V.bVoted; W.Yes = V.Yes; W.No = V.No; W.Total = V.Total; W.CenterCm = S.Center;
		W.People.SetNum(V.People.Num());
		for (int32 k = 0; k < V.People.Num(); ++k) { static_cast<FSimGatherPerson&>(W.People[k]) = V.People[k]; }
		if (S.Kind == EGatherKind::Danger) { continue; }
		GiveSlots(S.Slots, W.People);
		if (S.Kind != EGatherKind::Feast) { PlanSpeech(Land, S, Minute, Now); }
	}

	TArray<FViewer> Before = MoveTemp(Viewers);
	Viewers.Reset();
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
		if (!Pawn) { continue; }
		FViewer V;
		V.PC = PC;
		if (const FViewer* K = Before.FindByPredicate([PC](const FViewer& X) { return X.PC == PC; })) { V = *K; }
		if (!V.Actor.IsValid())
		{
			FActorSpawnParameters Params;
			Params.Owner = PC;
			Params.ObjectFlags |= RF_Transient;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			V.Actor = GetWorld()->SpawnActor<ANpcGatherActor>(ANpcGatherActor::StaticClass(), FTransform::Identity, Params);
		}
		if (!V.Actor.IsValid()) { continue; }
		const FVector2D At(Pawn->GetPawnViewLocation());               // la position du personnage, jamais celle de sa camera
		TArray<FTownGatherView> Near;
		bool bPraying = false;
		for (const FStage& S : Stages)
		{
			if (!S.bReady) { continue; }
			const double D = FVector2D::Distance(At, S.Center) - S.RadiusCm;
			if (D <= TownGather::SendCm) { Near.Add(S.View); }
			bPraying |= S.Kind == EGatherKind::Ceremony && D < 300.0;
		}
		V.Actor->SetScenes(Near);
		// Un etranger au fond de la ceremonie est un fait. Il n'a rien d'autre a faire : il regarde.
		if (!bPraying) { V.Since = 0.0; }
		else if (V.Since == 0.0) { V.Since = Now; }
		else if (Now - V.Since > NpcGatStayS && V.NoticedDay != Today)
		{
			ETalkLanguage Language = ETalkLanguage::French;
			FNpcId Me;
			if (Talk->ListenerOf(*PC, Language, Me) && Me.IsValid()) { V.NoticedDay = Today; Heard::NoticeStranger(Village, Me); }
		}
		Viewers.Add(V);
	}
	for (const FViewer& X : Before) { if (!X.PC.IsValid() && X.Actor.IsValid()) { X.Actor->Destroy(); } }
	for (FStage& S : Stages) { Speak(Land, S, Now); }
}

FString UNpcGatherSubsystem::Describe() const
{
	FString Out = FString::Printf(TEXT("RASSEMBLEMENTS | %d scenes, %d joueurs, %d phrases envoyees, serveur %.3f ms au pire"), Stages.Num(), Viewers.Num(), Sent, WorstMs);
	for (const FStage& S : Stages)
	{
		Out += FString::Printf(TEXT("\n  %s en (%.0f m, %.0f m)%s : %d presents, %d envoyes"), GatherView::KindName(S.Kind), S.Center.X / 100.0, S.Center.Y / 100.0, S.bFound ? TEXT("") : TEXT(", sans place libre"), S.View.Total, S.View.People.Num());
		if (S.View.bVoted) { Out += FString::Printf(TEXT(", vote : %d mains pour, %d contre"), S.View.Yes, S.View.No); }
		for (int32 k = 0; k < S.Speech.Lines.Num(); ++k) { Out += FString::Printf(TEXT("\n    %s : %s"), *TalkText::FirstName(S.Speech.Who[0].Name), *TalkText::SimpleLine(S.Speech, k, UNpcTalkSubsystem::LocalLanguage())); }
	}
	const UTownLifeSubsystem* Town = UTownLifeSubsystem::Get(GetWorld());
	if (Town && Town->GetCrowd()) { Out += TEXT("\n") + Town->GetCrowd()->DescribeGather(); }   // ce que l'ecran a coute, sur cette machine
	return Out;
}

void UNpcGatherSubsystem::WhereTheyStand(TArray<TPair<FLocationId, FIntPoint>>& Out) const
{
	for (const FStage& S : Stages)
	{
		if (S.Kind != EGatherKind::Danger && S.bReady) { Out.Emplace(FLocationId(S.Place), FIntPoint(FMath::FloorToInt32(S.Center.X / 100.0), FMath::FloorToInt32(S.Center.Y / 100.0))); }
	}
}

bool UNpcGatherSubsystem::GoTo(bool bBody)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(GetWorld());
	const AChunckManager* M = Land ? Land->GetManager() : nullptr;
	if (!Pawn || !M || Stages.Num() == 0 || GetWorld()->GetNetMode() == NM_Client) { return false; }
	const FStage& S = Stages[0];
	if (!S.bReady) { return false; }
	const double Vox = FMath::Max(1.0, (double)M->VoxelSize);
	auto Ground = [&](const FVector2D& P) { return FVector(P, M->TerrainGenerator.ComputeHeight((float)(P.X / Vox), (float)(P.Y / Vox)) * Vox); };
	// Du cote des arcs, un peu en hauteur, tourne vers celui qui parle.
	FVector To = Ground(S.Center) + FVector(0.0, 0.0, 120.0), From = Ground(S.Center + FVector2D(S.Kind == EGatherKind::Danger ? 3200.0 : S.RadiusCm + 350.0, 0.0)) + FVector(0.0, 0.0, S.Kind == EGatherKind::Danger ? 2100.0 : 380.0);
	if (bBody && S.Kind == EGatherKind::Danger)
	{
		const FSimWorld* V = Land->GetVillage();
		if (!V || V->Bodies.Num() == 0) { return false; }
		// Le plus proche du centre : le fond du trou, sans mur entre lui et le regard.
		const FSimBody* Best = nullptr;
		double BestSq = 0.0;
		for (const FSimBody& B : V->Bodies)
		{
			const double D = (FVector2D(B.X, B.Y) * 100.0 - S.Center).SizeSquared();
			if (!Best || D < BestSq) { Best = &B; BestSq = D; }
		}
		To = Ground(FVector2D(Best->X, Best->Y) * 100.0) - FVector(0.0, 0.0, 500.0);
		From = To + FVector(500.0, 0.0, 750.0);
	}
	Pawn->SetActorLocation(From, false, nullptr, ETeleportType::TeleportPhysics);
	PC->SetControlRotation((To - From).Rotation());
	// Au-dessus d'un danger, on regarde de haut : sans cela, le joueur retombe dans une maison.
	if (ACharacter* C = S.Kind == EGatherKind::Danger ? Cast<ACharacter>(Pawn) : nullptr) { C->GetCharacterMovement()->StopMovementImmediately(); C->GetCharacterMovement()->SetMovementMode(MOVE_Flying); }
	return true;
}

namespace
{
	FAutoConsoleCommandWithWorldAndArgs GNpcGather(TEXT("VoxelAI.Gather"), TEXT("Ceremonies, assemblees et fetes en cours. « aller » : y emmene le joueur, pour regarder."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UNpcGatherSubsystem* Gather = UNpcGatherSubsystem::Get(World);
			if (!Gather) { return; }
			if (Args.Num() > 0 && (Args[0] == TEXT("aller") || Args[0] == TEXT("corps"))) { UE_LOG(LogVoxelAI, Display, TEXT("RASSEMBLEMENTS | aller : %s"), Gather->GoTo(Args[0] == TEXT("corps")) ? TEXT("fait") : TEXT("aucune scene en ce moment")); }
			UE_LOG(LogVoxelAI, Display, TEXT("%s"), *Gather->Describe());
		}));

	FAutoConsoleCommandWithWorldAndArgs GNpcHeard(TEXT("VoxelAI.Heard"), TEXT("La page « ce que j'ai entendu » de ce joueur."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
		{
			if (UNpcGatherSubsystem* Gather = UNpcGatherSubsystem::Get(World)) { Gather->TogglePage(); }
		}));
}
