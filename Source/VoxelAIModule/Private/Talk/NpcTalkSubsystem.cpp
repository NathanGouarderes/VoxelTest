#include "Talk/NpcTalkSubsystem.h"
#include "NpcInside.h"
#include "Talk/DialogueWriter.h"
#include "Talk/LlamaServer.h"
#include "Talk/NpcEarActor.h"
#include "Talk/SNpcSpeech.h"
#include "NpcFieldViewActor.h"
#include "NpcLandSubsystem.h"
#include "VoxelAIModule.h"
#include "ChunckManager.h"
#include "Clock/WorldClockSubsystem.h"
#include "Settlement/FSettlementPlan.h"
#include "Sim/SimMind.h"
#include "Sim/SimWorld.h"
#include "Sim/SimSocial.h"
#include "Sim/SimDailyLife.h"
#include "Algo/Reverse.h"
#include "TownLife/TownCrowd.h"
#include "TownLife/TownLifeSubsystem.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"
#include "Internationalization/Culture.h"
#include "Internationalization/Internationalization.h"

static TAutoConsoleVariable<int32> CVarNpcTalks(TEXT("VoxelAI.TalksShown"), 3,
	TEXT("Serveur : conversations montrees en meme temps pres des joueurs. 0 : aucune."));
static TAutoConsoleVariable<FString> CVarTalkLanguage(TEXT("VoxelAI.TalkLanguage"), TEXT("auto"),
	TEXT("Langue des habitants pour ce joueur : auto (celle du jeu, sinon du systeme), fr ou en."));

namespace
{
	// Noms prefixes "NpcTalk" : uniques dans le build unity.
	constexpr double NpcTalkShowCm = 6000.0;         // une conversation se montre si un joueur est a 60 m au plus
	constexpr double NpcTalkAheadCm = 4000.0;        // [D] importante : ecrite d'avance a 40 m
	constexpr double NpcTalkNearCm = 1500.0;         // il pourrait entendre avant la fin
	constexpr double NpcTalkWalkCm = 3500.0;         // on les voit marcher sur 35 m au plus
	constexpr double NpcTalkLeadSeconds = 20.0;      // reelles : le temps d'arriver, et pour le modele d'ecrire
	constexpr double NpcTalkWriteSeconds = 60.0;     // reelles : on attend le texte du modele jusque-la avant de les mettre en route
	constexpr double NpcTalkSlotSeconds = 5.5;       // [D] une replique : 4 s au moins
	constexpr double NpcTalkMinRead = 4.0;
	constexpr double NpcTalkApartCm = 75.0;          // chacun a 75 cm du milieu : 1,5 m entre eux (4 m au plus)
	constexpr int32  NpcTalkSecret = 600;            // [D] au-dela, il se tait ; en dessous, il baisse la voix

	FIntPoint NpcTalkMeters(const FVector& Cm) { return FIntPoint(FMath::FloorToInt(Cm.X / 100.0), FMath::FloorToInt(Cm.Y / 100.0)); }

	bool NpcTalkLocation(const FSimWorld& World, FLocationId Id, FIntPoint& Out)
	{
		const int32 i = (int32)Id.Value - 1;
		if (!World.Locations.IsValidIndex(i)) { return false; }
		Out = FIntPoint(World.Locations[i].PositionMeters.X, World.Locations[i].PositionMeters.Y);
		return true;
	}

	FSimTalkerView NpcTalkBody(const FNpcRecord& R)
	{
		FSimTalkerView V;
		V.Npc = R.Identity.Id.Value;
		V.Look = R.Identity.AppearanceSeed;
		V.Sex = R.Identity.Sex;
		V.HeightCm = R.Identity.AdultHeightCm > 0 ? R.Identity.AdultHeightCm : 168;
		return V;
	}

	// Un nom de joueur s'affiche, rien de plus : pas de retour a la ligne, pas de roman.
	FString NpcTalkCleanName(const FString& Name)
	{
		FString Out;
		for (const TCHAR C : Name) { if (C >= 0x20 && C != 0x7F && C != TEXT('{') && C != TEXT('}')) { Out.AppendChar(C); } }
		return Out.TrimStartAndEnd().Left(24);
	}
}

// =====================================================================
//  Les regles d'ecoute (testees sans jeu)
// =====================================================================
bool TalkHearing::CanHear(const FVector& Mouth, const FVector& Ear, EVoice Voice, TFunctionRef<bool()> Wall)
{
	const double Range = Voice == EVoice::Low ? LowCm : NormalCm;
	return FVector::DistSquared(Mouth, Ear) <= Range * Range && !Wall();
}

bool TalkHearing::IsNoticed(const FVector2D& A, const FVector2D& B, const FVector2D& Player)
{
	const FVector2D Bodies[2] = { A, B };
	for (int32 i = 0; i < 2; ++i)
	{
		const FVector2D To = Player - Bodies[i];
		const double Distance = To.Size();
		if (Distance > NormalCm) { continue; }
		if (Distance < 200.0) { return true; }
		// Chacun regarde l'autre : 60 degres de part et d'autre de ce regard.
		const FVector2D Look = (Bodies[1 - i] - Bodies[i]).GetSafeNormal();
		if (FVector2D::DotProduct(Look, To / Distance) > 0.5) { return true; }
	}
	return false;
}

// =====================================================================
//  Le sous-systeme
// =====================================================================
UNpcTalkSubsystem* UNpcTalkSubsystem::Get(const UWorld* World) { return World ? World->GetSubsystem<UNpcTalkSubsystem>() : nullptr; }
bool UNpcTalkSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const { return WorldType == EWorldType::Game || WorldType == EWorldType::PIE; }
TStatId UNpcTalkSubsystem::GetStatId() const { RETURN_QUICK_DECLARE_CYCLE_STAT(UNpcTalkSubsystem, STATGROUP_Tickables); }

ETalkLanguage UNpcTalkSubsystem::LocalLanguage()
{
	const FString Wanted = CVarTalkLanguage.GetValueOnGameThread().ToLower();
	if (Wanted == TEXT("fr")) { return ETalkLanguage::French; }
	if (Wanted == TEXT("en")) { return ETalkLanguage::English; }
	// Le jeu n'a pas encore de traductions : le moteur peut rester en anglais sur un PC francais. On regarde donc aussi le systeme.
	const FString Game = FInternationalization::Get().GetCurrentLanguage()->GetTwoLetterISOLanguageName();
	const FString System = FPlatformMisc::GetDefaultLanguage();
	return Game == TEXT("fr") || System.StartsWith(TEXT("fr")) ? ETalkLanguage::French : ETalkLanguage::English;
}

void UNpcTalkSubsystem::Deinitialize()
{
	if (Speech.IsValid())
	{
		if (UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr) { Viewport->RemoveViewportWidgetContent(Speech.ToSharedRef()); }
		Speech.Reset();
	}
	Writer.Reset();
	Server.Reset();                          // le dernier a le tenir arrete le processus
	Super::Deinitialize();
}

void UNpcTalkSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	TRACE_CPUPROFILER_EVENT_SCOPE(Npc_Talks);
	UWorld* World = GetWorld();
	const double NowReal = FPlatformTime::Seconds();
	if (!World) { return; }
	if (World->GetNetMode() != NM_DedicatedServer) { TickScreen(NowReal); }
	if (World->GetNetMode() != NM_Client)
	{
		UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(World);
		const UWorldClockSubsystem* Clock = UWorldClockSubsystem::Get(World);
		const UTownLifeSubsystem* Town = UTownLifeSubsystem::Get(World);
		if (Land && Land->IsReady() && Clock && Clock->IsReady())
		{
			TickServer(*Land, Clock->GetGameSeconds(), Town ? FMath::Max(Town->GetPopulation().TimeScale, 1.0) : 24.0);
			WorstMs = FMath::Max(WorstMs, (FPlatformTime::Seconds() - NowReal) * 1000.0);
		}
	}
	if (Writer.IsValid()) { Writer->Tick(NowReal); }
}

void UNpcTalkSubsystem::EnsureModel()
{
	if (Writer.IsValid()) { return; }
	Server = FLlamaServer::Shared();
	Writer = MakeShared<FModelWriter>(Server.ToSharedRef());
}

// =====================================================================
//  Serveur
// =====================================================================
void UNpcTalkSubsystem::RefreshListeners(UNpcLandSubsystem& Land)
{
	FSimWorld& Village = *Land.GetVillage();
	TArray<FListener> Old = MoveTemp(Listeners);
	Listeners.Reset();
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
		if (!Pawn) { continue; }
		FListener L;
		L.PC = PC;
		if (const FListener* Known = Old.FindByPredicate([PC](const FListener& X) { return X.PC == PC; })) { L = *Known; }
		if (!L.Ear.IsValid())
		{
			FActorSpawnParameters Params;
			Params.Owner = PC;
			Params.ObjectFlags |= RF_Transient;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			L.Ear = GetWorld()->SpawnActor<ANpcEarActor>(ANpcEarActor::StaticClass(), FTransform::Identity, Params);
		}
		L.HeadCm = Pawn->GetPawnViewLocation();
		if (!L.Npc.IsValid() && PC->PlayerState)
		{
			// Il entre dans le village : les habitants peuvent desormais le connaitre. Le meme dossier que pour ses trous.
			const FIntPoint D = NpcTalkMeters(L.HeadCm) - FIntPoint(Village.Town.OriginMeters.X, Village.Town.OriginMeters.Y);
			if (FMath::Max(FMath::Abs(D.X), FMath::Abs(D.Y)) < 400) { L.Npc = Land.NpcOfPlayer(*PC); }
		}
		if (L.Npc.IsValid() && PC->PlayerState) { PlayerNames.Add(L.Npc.Value, NpcTalkCleanName(PC->PlayerState->GetPlayerName())); }
		Listeners.Add(L);
	}
	// L'oreille d'un joueur parti disparait avec lui.
	for (const FListener& X : Old)
	{
		if (!X.PC.IsValid() && X.Ear.IsValid()) { X.Ear->Destroy(); }
	}
	TArray<FSimSeenPlayer> Near;
	for (const FListener& L : Listeners) { if (L.Npc.IsValid()) { Near.Add({ L.Npc, NpcTalkMeters(L.HeadCm) }); } }
	SetPlayersNear(Village, Near);
}

double UNpcTalkSubsystem::NearestListenerCm(const FVector2D& Cm) const
{
	double Best = TNumericLimits<double>::Max();
	for (const FListener& L : Listeners) { Best = FMath::Min(Best, FVector2D::Distance(Cm, FVector2D(L.HeadCm))); }
	return Best;
}

bool UNpcTalkSubsystem::IsWallBetween(const FVector& A, const FVector& B, const APlayerController* PC) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(NpcTalkWall), false);
	if (PC && PC->GetPawn()) { Params.AddIgnoredActor(PC->GetPawn()); }
	FCollisionObjectQueryParams Objects(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	return GetWorld()->LineTraceTestByObjectType(A, B, Objects, Params);
}

bool UNpcTalkSubsystem::ListenerOf(const APlayerController& PC, ETalkLanguage& OutLanguage, FNpcId& OutNpc) const
{
	const FListener* L = Listeners.FindByPredicate([&PC](const FListener& X) { return X.PC == &PC; });
	if (!L) { return false; }
	OutNpc = L->Npc;
	OutLanguage = L->Ear.IsValid() ? L->Ear->Language : LocalLanguage();
	return true;
}

void UNpcTalkSubsystem::WriteSpeech(const FTalkScene& Scene, ETalkLanguage Language, TFunction<void(const TArray<FString>& Lines, const FString& Why)> OnLines)
{
	EnsureModel();
	if (Writer->IsReady()) { Writer->RequestLines(Scene, Language, MoveTemp(OnLines)); }
}

void UNpcTalkSubsystem::TickServer(UNpcLandSubsystem& Land, double GameSeconds, double Scale)
{
	const double NowReal = FPlatformTime::Seconds();
	FSimWorld& Village = *Land.GetVillage();
	Village.Talk.bRecordScenes = CVarNpcTalks.GetValueOnGameThread() > 0;
	if (NowReal >= NextSlowTick)
	{
		NextSlowTick = NowReal + 0.25;
		RefreshListeners(Land);
		if (Listeners.Num() > 0) { EnsureModel(); }
		TakeScenes(Land, GameSeconds, Scale);
		PlanWaiting(Land, GameSeconds, Scale);
		bool bEnded = false;
		for (int32 i = Live.Num() - 1; i >= 0; --i)
		{
			double First, Last;
			TalkView::Window(Live[i].View, Scale, First, Last);
			// Une horloge reglee a la main peut aussi laisser une conversation loin dans le futur.
			if (GameSeconds > Last || GameSeconds < First - 3600.0) { Live.RemoveAt(i); bEnded = true; continue; }
			const double Near = NearestListenerCm(Live[i].View.Who[0].In.Last());
			if (Live[i].Asked.Num() == 0 && Live[i].Line == INDEX_NONE && Near < (Live[i].Scene.IsImportant() ? NpcTalkAheadCm : NpcTalkNearCm)) { AskModel(Live[i], Live[i].View.Who[0].In.Last()); }
			else if (Near > NpcTalkAheadCm && Live[i].Asked.Num() > 0 && Live[i].Written.Num() == 0 && Writer.IsValid()) { Writer->Cancel(Live[i].Scene.Serial); Live[i].Asked.Reset(); }
		}
		if (bEnded) { PublishViews(Land); }
	}
	else
	{
		for (FListener& L : Listeners) { if (L.PC.IsValid() && L.PC->GetPawn()) { L.HeadCm = L.PC->GetPawn()->GetPawnViewLocation(); } }
	}
	for (FLive& Talk : Live)
	{
		const int32 Line = TalkView::LineAt(Talk.View, GameSeconds);
		if (Line != INDEX_NONE) { SpeakLine(Land, Talk, Line, GameSeconds, Scale); }
	}
}

void UNpcTalkSubsystem::TakeScenes(UNpcLandSubsystem& Land, double GameSeconds, double Scale)
{
	FSimWorld& Village = *Land.GetVillage();
	if (Village.Scenes.Num() == 0) { return; }
	const TArray<FSimScene> Scenes = MoveTemp(Village.Scenes);
	Village.Scenes.Reset();
	// Les plus riches d'abord : trois places seulement, autant voir celles ou il se dit quelque chose.
	TArray<int32> Order;
	for (int32 i = 0; i < Scenes.Num(); ++i) { Order.Add(i); }
	Order.StableSort([&Scenes](int32 A, int32 B) { return Scenes[A].Lines.Num() > Scenes[B].Lines.Num(); });
	for (const int32 i : Order)
	{
		const FSimScene& S = Scenes[i];
		if (Live.Num() + Waiting.Num() >= CVarNpcTalks.GetValueOnGameThread()) { break; }
		if (GameSeconds - (double)S.Time > 1800.0) { continue; }           // le village rattrape l'horloge : c'est du passe
		if (NearestListenerCm(FVector2D(S.Meters) * 100.0) > NpcTalkShowCm) { continue; }
		FString Why;
		// Un joueur est assez pres pour entendre : le texte d'abord. Un petit modele met de cinq a trente secondes.
		if (Writer.IsValid() && Writer->IsReady() && NearestListenerCm(FVector2D(S.Meters) * 100.0) < NpcTalkAheadCm)
		{
			Skipped += WriteFirst(Land, S, false) ? 0 : 1;
			continue;
		}
		if (!PlanTalk(Land, S, GameSeconds, Scale, false, Why)) { ++Skipped; UE_LOG(LogVoxelAI, Verbose, TEXT("DIALOGUE | conversation %u pas montree : %s"), S.Serial, *Why); }
	}
}

bool UNpcTalkSubsystem::WriteFirst(UNpcLandSubsystem& Land, const FSimScene& Source, bool bForced)
{
	FWaiting W;
	W.Source = Source;
	W.Since = FPlatformTime::Seconds();
	W.Talk.bForced = bForced;
	auto NameOf = [this](uint32 Id) { const FString* N = PlayerNames.Find(Id); return N ? *N : FString(); };
	if (!TalkScene::Build(*Land.GetVillage(), Source, NameOf, W.Talk.Scene)) { return false; }
	Waiting.Add(MoveTemp(W));
	AskModel(Waiting.Last().Talk, FVector2D(Source.Meters) * 100.0);
	return true;
}

void UNpcTalkSubsystem::PlanWaiting(UNpcLandSubsystem& Land, double GameSeconds, double Scale)
{
	for (int32 i = 0; i < Waiting.Num(); ++i)
	{
		const bool bWritten = Waiting[i].Talk.Written.Num() >= Waiting[i].Talk.Asked.Num();
		if (!bWritten && !Waiting[i].bDone && FPlatformTime::Seconds() - Waiting[i].Since < NpcTalkWriteSeconds) { continue; }
		const FWaiting W = MoveTemp(Waiting[i]);
		Waiting.RemoveAt(i--);
		FString Why;
		if (!PlanTalk(Land, W.Source, GameSeconds, Scale, W.Talk.bForced, Why, &W.Talk)) { ++Skipped; UE_LOG(LogVoxelAI, Verbose, TEXT("DIALOGUE | conversation %u pas montree : %s"), W.Source.Serial, *Why); }
	}
}

bool UNpcTalkSubsystem::PlanTalk(UNpcLandSubsystem& Land, const FSimScene& Source, double GameSeconds, double Scale, bool bForced, FString& OutWhy, const FLive* Ready)
{
	const FSimWorld& Village = *Land.GetVillage();
	const AChunckManager* Manager = Land.GetManager();
	const ANpcFieldViewActor* Fields = Land.GetFieldActor();
	const FNpcRecord* R[2] = { Village.FindNpc(Source.A), Village.FindNpc(Source.B) };
	if (!R[0] || !R[1] || !Manager || !Manager->SettlementPlan.IsValid()) { OutWhy = TEXT("pas pret"); return false; }
	for (const FLive& L : Live)
	{
		for (const FSimTalkerView& W : L.View.Who) { if (W.Npc == Source.A.Value || W.Npc == Source.B.Value) { OutWhy = TEXT("deja en conversation"); return false; } }
	}

	FLive Talk;
	if (Ready) { Talk = *Ready; }
	Talk.bForced = bForced;
	auto NameOf = [this](uint32 Id) { const FString* N = PlayerNames.Find(Id); return N ? *N : FString(); };
	if (!Ready && !TalkScene::Build(Village, Source, NameOf, Talk.Scene)) { OutWhy = TEXT("scene vide"); return false; }
	Talk.Facts = Source.Lines;
	FSimTalkView& V = Talk.View;
	V.Serial = Source.Serial;
	V.Who[0] = NpcTalkBody(*R[0]);
	V.Who[1] = NpcTalkBody(*R[1]);
	V.Lines = (uint8)Talk.Scene.Lines.Num();
	for (int32 i = 0; i < Talk.Scene.Lines.Num(); ++i) { V.SpokenByB |= (uint8)(Talk.Scene.Lines[i].Who << i); }
	V.Slot = (int32)(NpcTalkSlotSeconds * Scale);

	// Au champ, tous les deux au travail : ils quittent leur sillon un moment et y reviennent.
	int32 Worker[2] = { INDEX_NONE, INDEX_NONE };
	FVector2D From[2];
	float Yaw = 0.f;
	if (Fields && Source.Where.IsValid())
	{
		const FSimFieldView& FieldView = Fields->GetView();
		for (int32 w = 0; w < 2; ++w)
		{
			Worker[w] = FieldView.Workers.IndexOfByPredicate([&](const FSimFieldWorkerView& X) { return X.Npc == V.Who[w].Npc && GameSeconds >= (double)X.Arrive && GameSeconds < (double)X.End; });
			if (Worker[w] != INDEX_NONE && !ATownCrowdActor::GetSimWorkerPose(FieldView, Worker[w], GameSeconds, Scale, From[w], Yaw)) { Worker[w] = INDEX_NONE; }
		}
		if (Worker[0] == INDEX_NONE || Worker[1] == INDEX_NONE)
		{
			// Phase 9D : sous le meme toit, chacun a sa place. Ils se parlent de la ; un mur empeche toujours d'entendre.
			const UNpcInsideSubsystem* Inside = UNpcInsideSubsystem::Get(GetWorld());
			FVector Seat[2];
			if (!Inside || R[0]->State.Activity.Location != R[1]->State.Activity.Location || !Inside->SpotOf(Land, Source.A, Seat[0]) || !Inside->SpotOf(Land, Source.B, Seat[1])) { OutWhy = TEXT("a l'interieur"); return false; }
			for (int32 w = 0; w < 2; ++w) { V.Who[w].In = { FVector2D(Seat[w]) }; V.Who[w].Out = { FVector2D(Seat[w]) }; }
			Talk.FloorZ = Seat[0].Z;
			V.Meet = (FSimTime)(GameSeconds + 2.0 * Scale);
			V.End = V.Meet + (FSimTime)V.Slot * V.Lines;
			Talk.Voices.Init(TalkHearing::EVoice::Normal, V.Lines);
			Live.Add(MoveTemp(Talk));
			++Shown;
			if (bForced && !Ready) { AskModel(Live.Last(), Live.Last().View.Who[0].In.Last()); }
			PublishViews(Land);
			return true;
		}
		const double Apart = FVector2D::Distance(From[0], From[1]);
		if (Apart > 2.0 * NpcTalkWalkCm) { OutWhy = TEXT("trop loin l'un de l'autre"); return false; }
		const FVector2D Middle = (From[0] + From[1]) * 0.5;
		const FVector2D Side = Apart > 1.0 ? (From[0] - From[1]) / Apart : FVector2D(1.0, 0.0);
		const double Lead = FMath::Max(3.0, Apart * 0.5 / TalkView::WalkCmS) + 1.0;
		// Ils partent quand la vue arrive chez les clients ; la pose de depart est celle de cet instant-la.
		for (int32 w = 0; w < 2; ++w)
		{
			const FVector2D Stand = Middle + Side * (w == 0 ? NpcTalkApartCm : -NpcTalkApartCm);
			const double Leave = GameSeconds + (Lead - FVector2D::Distance(From[w], Stand) / TalkView::WalkCmS) * Scale;
			ATownCrowdActor::GetSimWorkerPose(FieldView, Worker[w], Leave, Scale, From[w], Yaw);
			V.Who[w].In = { From[w], Stand };
		}
		V.Meet = (FSimTime)(GameSeconds + Lead * Scale);
		V.End = V.Meet + (FSimTime)V.Slot * V.Lines;
		for (int32 w = 0; w < 2; ++w)
		{
			const FVector2D Stand = V.Who[w].In.Last();
			FVector2D Back = From[w];
			ATownCrowdActor::GetSimWorkerPose(FieldView, Worker[w], (double)V.End + (FVector2D::Distance(From[w], Stand) / TalkView::WalkCmS + 2.0) * Scale, Scale, Back, Yaw);
			V.Who[w].Out = { Stand, Back };
		}
	}
	else
	{
		// Dans la rue : chacun arrive de chez lui par les rues, et repart vers ou il allait.
		const FSettlementPlan& Plan = *Manager->SettlementPlan;
		const int32 VoxCm = FMath::Max(1, (int32)Manager->VoxelSize);
		auto ToVox = [VoxCm](const FIntPoint& M) { return FIntPoint(M.X * 100 / VoxCm, M.Y * 100 / VoxCm); };
		FIntVector Spot;
		if (!Plan.FindNearestStreet(ToVox(Source.Meters), 3200 / VoxCm, Spot)) { OutWhy = TEXT("pas de rue a moins de 32 m"); return false; }
		const FVector2D SpotCm((double)Spot.X * VoxCm, (double)Spot.Y * VoxCm);
		for (const FLive& L : Live) { if (FVector2D::Distance(L.View.Who[0].In.Last(), SpotCm) < 500.0) { OutWhy = TEXT("la place est prise"); return false; } }
		if (!bForced && NearestListenerCm(SpotCm) < 200.0) { OutWhy = TEXT("un joueur est a cette place"); return false; }
		TArray<FVector2D> In[2], Out[2];
		for (int32 w = 0; w < 2; ++w)
		{
			auto Route = [&](FLocationId Place, TArray<FVector2D>& Path)
			{
				FIntPoint Meters;
				TArray<FIntVector> Points;
				if (!NpcTalkLocation(Village, Place, Meters) || !Plan.FindStreetRoute(FIntPoint(Spot.X, Spot.Y), ToVox(Meters), Points)) { return false; }
				Path.Reset();
				for (const FIntVector& P : Points) { Path.Add(FVector2D((double)P.X * VoxCm, (double)P.Y * VoxCm)); }
				if (Path.Num() == 0) { Path.Add(SpotCm); }
				TalkView::ClipPath(Path, NpcTalkWalkCm, false);
				return true;
			};
			if (!Route(R[w]->State.Home, In[w])) { OutWhy = TEXT("pas de chemin"); return false; }
			Algo::Reverse(In[w]);
			const FLocationId Goal = R[w]->State.Activity.Location;
			if (!Route(Goal.IsValid() ? Goal : R[w]->State.Home, Out[w])) { Out[w] = In[w]; Algo::Reverse(Out[w]); }
		}
		// Face a face, dans l'axe d'ou vient A : B est de l'autre cote.
		FVector2D Side = In[0].Num() >= 2 ? (In[0].Last(1) - In[0].Last()).GetSafeNormal() : FVector2D(1.0, 0.0);
		if (Side.IsNearlyZero()) { Side = FVector2D(1.0, 0.0); }
		double Longest = 0.0;
		for (int32 w = 0; w < 2; ++w)
		{
			const FVector2D Stand = SpotCm + Side * (w == 0 ? NpcTalkApartCm : -NpcTalkApartCm);
			In[w].Last() = Stand;
			Out[w][0] = Stand;
			V.Who[w].In = MoveTemp(In[w]);
			V.Who[w].Out = MoveTemp(Out[w]);
			Longest = FMath::Max(Longest, TalkView::PathLength(V.Who[w].In));
		}
		V.Meet = (FSimTime)(GameSeconds + FMath::Max(Ready ? 3.0 : NpcTalkLeadSeconds, Longest / TalkView::WalkCmS + 1.0) * Scale);
		V.End = V.Meet + (FSimTime)V.Slot * V.Lines;
	}
	Talk.Voices.Init(TalkHearing::EVoice::Normal, V.Lines);
	Live.Add(MoveTemp(Talk));
	++Shown;
	if (bForced && !Ready) { AskModel(Live.Last(), Live.Last().View.Who[0].In.Last()); }
	PublishViews(Land);
	return true;
}

void UNpcTalkSubsystem::PublishViews(UNpcLandSubsystem& Land)
{
	TArray<FSimTalkView> Views;
	for (const FLive& L : Live) { Views.Add(L.View); }
	if (ANpcFieldViewActor* Actor = Land.GetFieldActor()) { Actor->SetTalks(Views); }
}

void UNpcTalkSubsystem::AskModel(FLive& Talk, const FVector2D& Spot)
{
	if (!Writer.IsValid() || !Writer->IsReady()) { return; }
	const double Ahead = NpcTalkAheadCm;
	for (const FListener& L : Listeners)
	{
		if (!L.Ear.IsValid() || FVector2D::Distance(Spot, FVector2D(L.HeadCm)) > Ahead) { continue; }
		const ETalkLanguage Language = L.Ear->Language;
		if (Talk.Asked.Contains(Language)) { continue; }             // [D] une ecriture par conversation et par langue
		Talk.Asked.Add(Language);
		const TWeakObjectPtr<UNpcTalkSubsystem> Weak(this);
		const uint32 Serial = Talk.Scene.Serial;
		Writer->RequestLines(Talk.Scene, Language, [Weak, Serial, Language](const TArray<FString>& Lines, const FString&)
		{
			UNpcTalkSubsystem* Me = Weak.Get();
			if (!Me) { return; }
			if (FWaiting* W = Me->Waiting.FindByPredicate([Serial](const FWaiting& X) { return X.Talk.Scene.Serial == Serial; }))
			{
				if (Lines.Num() > 0) { W->Talk.Written.Add(Language, Lines); }
				else { W->bDone = true; }                            // il n'ecrira rien : phrases simples, sans attendre
				return;
			}
			FLive* Mine = Lines.Num() > 0 ? Me->Live.FindByPredicate([Serial](const FLive& X) { return X.Scene.Serial == Serial; }) : nullptr;
			if (Mine) { Mine->Written.Add(Language, Lines); }        // ne change que les repliques pas encore dites
		});
	}
}

void UNpcTalkSubsystem::SpeakLine(UNpcLandSubsystem& Land, FLive& Talk, int32 Line, double GameSeconds, double Scale)
{
	using TalkHearing::EVoice;
	FSimWorld& Village = *Land.GetVillage();
	const FTalkLine& L = Talk.Scene.Lines[Line];
	const FVector2D Spot[2] = { Talk.View.Who[0].In.Last(), Talk.View.Who[1].In.Last() };
	if (Talk.Line != Line)
	{
		// La replique commence : qui a-t-il vu autour de lui ? Rien de ce qui a deja ete dit ne change.
		Talk.Line = Line;
		Talk.Served.Reset();
		EVoice Voice = EVoice::Normal;
		if (L.Topic == ETalkTopic::Fact && Talk.Scene.Facts.IsValidIndex(L.Fact) && !Talk.Scene.Facts[L.Fact].bDenied)
		{
			const FTalkFact& Told = Talk.Scene.Facts[L.Fact];
			const FSimSceneLine* Said = Talk.Facts.FindByPredicate([&](const FSimSceneLine& X) { return (uint8)X.Fact.Type == Told.Type && X.Fact.Subject.Value == Told.Subject.Id && X.bFromA == (Told.Speaker == 0); });
			for (const FListener& P : Listeners)
			{
				if (!Said || !P.Npc.IsValid() || !TalkHearing::IsNoticed(Spot[0], Spot[1], FVector2D(P.HeadCm))) { continue; }
				if (MaySayBefore(Village, FNpcId(Talk.View.Who[L.Who].Npc), P.Npc, Said->Fact)) { continue; }
				const EVoice Then = FactDef(Said->Fact.Type).Sensitivity >= NpcTalkSecret ? EVoice::Changed : EVoice::Low;
				Voice = (EVoice)FMath::Max((uint8)Voice, (uint8)Then);
			}
		}
		else if (L.Topic == ETalkTopic::React && Line > 0) { Voice = Talk.Voices[Line - 1]; }     // on repond sur le meme ton
		Talk.Voices[Line] = Voice;
	}
	const EVoice Voice = Talk.Voices[Line];
	const double Left = ((double)Talk.View.Meet + (double)Talk.View.Slot * (Line + 1) - GameSeconds) / Scale;
	if (Left < NpcTalkMinRead) { return; }                            // [D] une phrase reste 4 s, ou ne s'affiche pas
	// Le sol sous celui qui parle, une fois par replique : le calcul du terrain n'est pas gratuit.
	const AChunckManager* Manager = Land.GetManager();
	if (Talk.MouthLine != Line && Manager)
	{
		const double VoxCm = FMath::Max((double)Manager->VoxelSize, 1.0);
		Talk.MouthLine = Line;
		Talk.MouthZ = Manager->TerrainGenerator.ComputeHeight((float)(Spot[L.Who].X / VoxCm), (float)(Spot[L.Who].Y / VoxCm)) * VoxCm + 155.0;
		if (Talk.FloorZ > -1.0e8) { Talk.MouthZ = Talk.FloorZ + 120.0; }     // le plancher de la maison, pas le terrain
	}
	const double MouthZ = Talk.MouthZ;
	for (const FListener& P : Listeners)
	{
		ANpcEarActor* Ear = P.Ear.Get();
		if (!Ear || Talk.Served.Contains(Ear) || FVector2D::Distance(Spot[L.Who], FVector2D(P.HeadCm)) > TalkHearing::NormalCm) { continue; }
		const FVector Mouth(Spot[L.Who], MouthZ);
		if (!TalkHearing::CanHear(Mouth, P.HeadCm, Voice, [&]() { return IsWallBetween(Mouth, P.HeadCm, P.PC.Get()); })) { continue; }
		Talk.Served.Add(Ear);
		FString Text;
		const TArray<FString>* Written = Talk.Written.Find(Ear->Language);
		if (Voice == EVoice::Changed)
		{
			FTalkScene Other = Talk.Scene;                           // il parle du temps qu'il fait
			Other.Lines[Line].Topic = ETalkTopic::Small;
			Text = TalkText::SimpleLine(Other, Line, Ear->Language);
		}
		else if (Written && Written->IsValidIndex(Line) && !(*Written)[Line].IsEmpty()) { Text = (*Written)[Line]; }
		else
		{
			Text = TalkText::SimpleLine(Talk.Scene, Line, Ear->Language);
			// Le serveur n'a pas de modele : ce joueur peut ecrire la suite avec le sien. Seulement si rien ne doit lui etre cache.
			if (Ear->bHasModel && !(Writer.IsValid() && Writer->IsReady()) && !(P.PC.IsValid() && P.PC->IsLocalController()) && !Talk.Given.Contains(Ear))
			{
				bool bAll = true;
				for (const FSimSceneLine& F : Talk.Facts) { bAll &= P.Npc.IsValid() && MaySayBefore(Village, F.bFromA ? FNpcId(Talk.View.Who[0].Npc) : FNpcId(Talk.View.Who[1].Npc), P.Npc, F.Fact); }
				if (bAll) { Talk.Given.Add(Ear); Ear->ClientScene(Talk.Scene); }
			}
		}
		++Sent;
		++Ear->LinesSent;
		// Phase 11E : ce qu'il entend dire de la foi entre dans sa page, vrai ou faux. Rien s'ils ont change de sujet devant lui.
		if (Voice != EVoice::Changed && P.Npc.IsValid() && L.Topic == ETalkTopic::Fact && Talk.Scene.Facts.IsValidIndex(L.Fact) && Heard::IsAboutFaith(Talk.Scene.Facts[L.Fact].Type))
		{
			const FTalkFact& Told = Talk.Scene.Facts[L.Fact];
			FSimHeard H;
			H.Player = P.Npc; H.Who = FNpcId(Talk.View.Who[L.Who].Npc); H.About = FNpcId(Told.Subject.Id);
			H.Kind = (uint8)EHeard::Fact; H.Subject = Told.Type; H.Degree = Told.Degree; H.Side = Told.bDenied ? -1 : 1;
			Heard::Keep(Village, H);
		}
		Ear->ClientHear(Talk.Scene.Serial, (uint8)Line, Talk.View.Who[L.Who].Npc, TalkText::FirstName(Talk.Scene.Who[L.Who].Name), Text, (float)Left, Voice == EVoice::Low, Voice == EVoice::Changed);
	}
}

bool UNpcTalkSubsystem::TalkHere(FNpcId A, FNpcId B, FString& OutWhy)
{
	UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(GetWorld());
	const UWorldClockSubsystem* Clock = UWorldClockSubsystem::Get(GetWorld());
	const UTownLifeSubsystem* Town = UTownLifeSubsystem::Get(GetWorld());
	if (!Land || !Land->IsReady() || !Clock || !Clock->IsReady()) { OutWhy = TEXT("le village n'est pas pret"); return false; }
	RefreshListeners(*Land);
	if (Listeners.Num() == 0) { OutWhy = TEXT("aucun joueur"); return false; }
	EnsureModel();
	FSimWorld& Village = *Land->GetVillage();
	const APlayerController* PC = Listeners[0].PC.Get();
	const FVector Ahead = Listeners[0].HeadCm + (PC ? FRotator(0.0, PC->GetControlRotation().Yaw, 0.0).Vector() * 500.0 : FVector::ZeroVector);
	if (!A.IsValid() || !B.IsValid())
	{
		// Sans numeros : celui qui a le plus a raconter, et un adulte d'une autre maison, chacun des deux tenant un carnet.
		int32 Best = -1;
		for (const FNpcRecord& R : Village.Population)
		{
			const int32 N = IsSimulatedNpc(R) && R.GetAgeYears(Village.Now) >= 16 ? FactsOf(Village, R.Identity.Id).Num() : -1;
			if (N > Best) { Best = N; A = R.Identity.Id; }
		}
		const FNpcRecord* RA = Village.FindNpc(A);
		int32 BestLike = -1000;
		for (const FNpcRecord& R : Village.Population)
		{
			if (!RA || !IsSimulatedNpc(R) || R.Identity.Id == A || R.State.Home == RA->State.Home || R.GetAgeYears(Village.Now) < 16) { continue; }
			const int32 Like = GetOpinion(Village, A, R.Identity.Id, Village.Now);
			if (Like > BestLike) { BestLike = Like; B = R.Identity.Id; }
		}
	}
	const TArray<FSimScene> Before = MoveTemp(Village.Scenes);
	Village.Scenes.Reset();
	const bool bWas = Village.Talk.bRecordScenes;
	Village.Talk.bRecordScenes = true;
	const bool bTalked = ForceTalk(Village, A, B, NpcTalkMeters(Ahead));
	Village.Talk.bRecordScenes = bWas;
	const TArray<FSimScene> Mine = MoveTemp(Village.Scenes);
	Village.Scenes = Before;
	if (!bTalked || Mine.Num() == 0) { OutWhy = TEXT("ces deux-la ne peuvent pas se parler"); return false; }
	Land->NoteVillageChanged();
	if (Writer->IsReady() && WriteFirst(*Land, Mine.Last(), true)) { return true; }      // ils se mettent en route quand le texte est pret
	return PlanTalk(*Land, Mine.Last(), Clock->GetGameSeconds(), Town ? FMath::Max(Town->GetPopulation().TimeScale, 1.0) : 24.0, true, OutWhy);
}

// =====================================================================
//  Chez le joueur
// =====================================================================
void UNpcTalkSubsystem::WriteHere(const FTalkScene& Scene)
{
	EnsureModel();                           // le premier appel lance son modele ; les conversations suivantes en profitent
	if (!Writer->IsReady() || Scene.Lines.Num() < TalkScene::MinLines || Scene.Lines.Num() > TalkScene::MaxLines) { return; }
	const TWeakObjectPtr<UNpcTalkSubsystem> Weak(this);
	const uint32 Serial = Scene.Serial;
	Writer->RequestLines(Scene, LocalLanguage(), [Weak, Serial](const TArray<FString>& Lines, const FString&)
	{
		UNpcTalkSubsystem* Me = Weak.Get();
		if (!Me || Lines.Num() == 0) { return; }
		if (Me->WrittenHere.Num() > 16) { Me->WrittenHere.Reset(); }
		Me->WrittenHere.Add(Serial, Lines);
	});
}

void UNpcTalkSubsystem::Hear(uint32 Serial, uint8 Line, uint32 Npc, const FString& Speaker, const FString& Text, float Seconds, bool bLow, bool bFinal)
{
	Spoken.RemoveAll([Serial](const FSpokenLine& X) { return X.Serial == Serial; });     // [D] une ligne a la fois
	FSpokenLine& S = Spoken.AddDefaulted_GetRef();
	S.Serial = Serial;
	S.Line = Line;
	S.Npc = Npc;
	S.Speaker = Speaker.Left(48);
	const TArray<FString>* Mine = bFinal ? nullptr : WrittenHere.Find(Serial);
	S.Text = (Mine && Mine->IsValidIndex(Line) && !(*Mine)[Line].IsEmpty() ? (*Mine)[Line] : Text).Left(TalkScene::MaxChars + 40);
	S.Until = FPlatformTime::Seconds() + FMath::Clamp((double)Seconds, NpcTalkMinRead, 15.0);
	S.bLow = bLow;
	UE_LOG(LogVoxelAI, Log, TEXT("DIALOGUE | entendu %u.%d %s%s : %s"), Serial, Line, *S.Speaker, bLow ? TEXT(" (tout bas)") : TEXT(""), *S.Text);
}

void UNpcTalkSubsystem::TickScreen(double NowReal)
{
	Spoken.RemoveAll([NowReal](const FSpokenLine& X) { return NowReal > X.Until; });
	if (!Speech.IsValid() && Spoken.Num() > 0)
	{
		if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
		{
			Speech = SNew(SNpcSpeech, this);
			Viewport->AddViewportWidgetContent(Speech.ToSharedRef(), 5);
		}
	}
}

// =====================================================================
//  Commandes
// =====================================================================
FString UNpcTalkSubsystem::Describe() const
{
	FString Out = FString::Printf(TEXT("CONVERSATIONS | %d en cours, %d dont le texte s'ecrit, %d montrees, %d ecartees, %d repliques envoyees, %d joueurs | pire frame %.3f ms"), Live.Num(), Waiting.Num(), Shown, Skipped, Sent, Listeners.Num(), WorstMs);
	for (const FListener& L : Listeners)
	{
		if (L.Ear.IsValid()) { Out += FString::Printf(TEXT("\n  joueur %u : %d repliques recues, langue %s"), L.Npc.Value, L.Ear->LinesSent, L.Ear->Language == ETalkLanguage::French ? TEXT("fr") : TEXT("en")); }
	}
	for (const FLive& L : Live)
	{
		const FVector2D S = L.View.Who[0].In.Last() / 100.0;
		Out += FString::Printf(TEXT("\n  %u : %s et %s en (%.0f m, %.0f m), %d faits, %d repliques, %s"), L.Scene.Serial, *TalkText::FullName(L.Scene.Who[0].Name), *TalkText::FullName(L.Scene.Who[1].Name), S.X, S.Y,
			L.Scene.Facts.Num(), L.Scene.Lines.Num(), L.Written.Num() > 0 ? TEXT("ecrite par le modele") : TEXT("phrases simples"));
		for (int32 i = 0; i < L.Scene.Lines.Num(); ++i) { Out += FString::Printf(TEXT("\n      %d. %s"), L.Scene.Lines[i].Who, *TalkText::SimpleLine(L.Scene, i, LocalLanguage())); }
	}
	return Out;
}

FString UNpcTalkSubsystem::DescribeModel() const
{
	return Writer.IsValid() ? TEXT("DIALOGUE | ") + Writer->Describe() : FString(TEXT("DIALOGUE | modele pas encore demande (aucune conversation pres d'un joueur)"));
}

void UNpcTalkSubsystem::TurnModelOff()
{
	EnsureModel();
	Server->TurnOff(TEXT("arrete par VoxelAI.Llm.Off"));
}

static FAutoConsoleCommandWithWorldAndArgs CmdNpcTalkHere(TEXT("VoxelAI.TalkHere"), TEXT("Deux habitants viennent se parler pres du premier joueur. VoxelAI.TalkHere [a b]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(World);
		if (!Land || World->GetNetMode() == NM_Client) { UE_LOG(LogVoxelAI, Display, TEXT("DIALOGUE | sur le serveur seulement")); return; }
		const FNpcId A(Args.Num() > 1 ? (uint32)FCString::Atoi(*Args[0]) : 0), B(Args.Num() > 1 ? (uint32)FCString::Atoi(*Args[1]) : 0);
		Land->RunWhenReady([World, A, B](UNpcLandSubsystem&)
		{
			UNpcTalkSubsystem* Talk = UNpcTalkSubsystem::Get(World);
			FString Why;
			const bool bOk = Talk && Talk->TalkHere(A, B, Why);
			UE_LOG(LogVoxelAI, Display, TEXT("%s"), bOk ? *Talk->Describe() : *(TEXT("DIALOGUE | impossible : ") + Why));
		});
	}));

static FAutoConsoleCommandWithWorldAndArgs CmdNpcTalks(TEXT("VoxelAI.Talks"), TEXT("Les conversations que l'on peut voir en ce moment (serveur)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
	{
		if (const UNpcTalkSubsystem* Talk = UNpcTalkSubsystem::Get(World)) { UE_LOG(LogVoxelAI, Display, TEXT("%s"), *Talk->Describe()); }
	}));

static FAutoConsoleCommandWithWorldAndArgs CmdNpcLlm(TEXT("VoxelAI.Llm"), TEXT("Le modele de langage : etat, temps moyen, echecs."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
	{
		if (const UNpcTalkSubsystem* Talk = UNpcTalkSubsystem::Get(World)) { UE_LOG(LogVoxelAI, Display, TEXT("%s"), *Talk->DescribeModel()); }
	}));

static FAutoConsoleCommandWithWorldAndArgs CmdNpcLlmOff(TEXT("VoxelAI.Llm.Off"), TEXT("Arrete le modele jusqu'au prochain demarrage : phrases simples."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
	{
		if (UNpcTalkSubsystem* Talk = UNpcTalkSubsystem::Get(World)) { Talk->TurnModelOff(); UE_LOG(LogVoxelAI, Display, TEXT("%s"), *Talk->DescribeModel()); }
	}));
