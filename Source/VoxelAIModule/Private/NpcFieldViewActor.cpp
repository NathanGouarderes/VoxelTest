#include "NpcFieldViewActor.h"
#include "VoxelAIModule.h"
#include "TownLife/TownLifeSubsystem.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Net/UnrealNetwork.h"

static_assert(FFarmRules::NumSoles == 3, "FNpcFieldParcelRep::Soles : autant de soles que la simulation");

static TAutoConsoleVariable<int32> CVarFieldViewLog(
	TEXT("VoxelAI.FieldViewLog"), 0,
	TEXT("Village simule : 1 = chaque machine ecrit une ligne CHAMPS SIMULES a chaque nouvelle vue des champs (version et somme)."));

ANpcFieldViewActor::ANpcFieldViewActor()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bAlwaysRelevant = true;                                  // un joueur loin du village recoit deja la vue : rien a rattraper en arrivant
	SetNetUpdateFrequency(2.f);                              // ForceNetUpdate a chaque changement : ce rythme n'est qu'un filet
	SetCanBeDamaged(false);
	SetActorEnableCollision(false);
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Racine"));
}

void ANpcFieldViewActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ANpcFieldViewActor, SiteId);
	DOREPLIFETIME(ANpcFieldViewActor, Version);
	DOREPLIFETIME(ANpcFieldViewActor, Parcels);
	DOREPLIFETIME(ANpcFieldViewActor, Workers);
	DOREPLIFETIME(ANpcFieldViewActor, Talks);
}

void ANpcFieldViewActor::SetView(int32 InSiteId, const FSimFieldView& InView)
{
	View = InView;
	SiteId = InSiteId;
	Version = InView.Version;
	Parcels.SetNum(InView.Parcels.Num());
	for (int32 i = 0; i < InView.Parcels.Num(); ++i)
	{
		const FSimFieldParcelView& P = InView.Parcels[i];
		FNpcFieldParcelRep& R = Parcels[i];
		R.Place = P.Place;
		R.CellX = P.CellX;
		R.CellY = P.CellY;
		R.SizeX = P.SizeX;
		R.SizeY = P.SizeY;
		R.Flags = P.Flags;
		for (int32 s = 0; s < FFarmRules::NumSoles; ++s)
		{
			const FSimFieldSoleView& S = P.Soles[s];
			FNpcFieldSoleRep& RS = R.Soles[s];
			RS.Since = S.Since;
			RS.Base = S.Base;
			RS.Growth = S.Growth;
			RS.Step = (uint8)S.Step;
			RS.Before = (uint8)S.Before;
			RS.After = (uint8)S.After;
			RS.Crop = (uint8)S.Crop;
		}
	}
	Workers.SetNum(InView.Workers.Num());
	for (int32 i = 0; i < InView.Workers.Num(); ++i)
	{
		const FSimFieldWorkerView& W = InView.Workers[i];
		FNpcFieldWorkerRep& R = Workers[i];
		R.Arrive = W.Arrive;
		R.End = W.End;
		R.Npc = W.Npc;
		R.Place = W.Place;
		R.Look = W.Look;
		R.Rate = W.Rate;
		R.Step = (uint8)W.Step;
		R.Sole = W.Sole;
		R.Sex = (uint8)W.Sex;
		R.HeightCm = W.HeightCm;
	}
	ForceNetUpdate();
	LogVersion();
	Publish();                                               // serveur d'ecoute ou partie seule : il a un ecran aussi
}

void ANpcFieldViewActor::SetTalks(const TArray<FSimTalkView>& InTalks)
{
	Talks.SetNum(InTalks.Num());
	for (int32 i = 0; i < InTalks.Num(); ++i)
	{
		const FSimTalkView& V = InTalks[i];
		FNpcTalkRep& R = Talks[i];
		R.Serial = V.Serial;
		R.Meet = V.Meet;
		R.End = V.End;
		R.Slot = V.Slot;
		R.Lines = V.Lines;
		R.SpokenByB = V.SpokenByB;
		for (int32 w = 0; w < 2; ++w)
		{
			R.Who[w].Npc = V.Who[w].Npc;
			R.Who[w].Look = V.Who[w].Look;
			R.Who[w].Sex = (uint8)V.Who[w].Sex;
			R.Who[w].HeightCm = V.Who[w].HeightCm;
			R.Who[w].In.Reset();
			R.Who[w].Out.Reset();
			for (const FVector2D& P : V.Who[w].In) { R.Who[w].In.Add(FIntPoint(FMath::RoundToInt(P.X), FMath::RoundToInt(P.Y))); }
			for (const FVector2D& P : V.Who[w].Out) { R.Who[w].Out.Add(FIntPoint(FMath::RoundToInt(P.X), FMath::RoundToInt(P.Y))); }
		}
	}
	ForceNetUpdate();
	OnRep_Talks();                                           // le serveur a peut-etre un ecran
}

void ANpcFieldViewActor::OnRep_Talks()
{
	UWorld* World = GetWorld();
	UTownLifeSubsystem* Town = World && World->GetNetMode() != NM_DedicatedServer ? World->GetSubsystem<UTownLifeSubsystem>() : nullptr;
	if (!Town) { return; }
	TArray<FSimTalkView> Views;
	for (const FNpcTalkRep& R : Talks)
	{
		FSimTalkView& V = Views.AddDefaulted_GetRef();
		V.Serial = R.Serial;
		V.Meet = R.Meet;
		V.End = R.End;
		V.Slot = R.Slot;
		V.Lines = R.Lines;
		V.SpokenByB = R.SpokenByB;
		for (int32 w = 0; w < 2; ++w)
		{
			V.Who[w].Npc = R.Who[w].Npc;
			V.Who[w].Look = R.Who[w].Look;
			V.Who[w].Sex = (ENpcSex)FMath::Min<uint8>(R.Who[w].Sex, (uint8)ENpcSex::Count - 1);
			V.Who[w].HeightCm = R.Who[w].HeightCm;
			for (const FIntPoint& P : R.Who[w].In) { V.Who[w].In.Add(FVector2D(P.X, P.Y)); }
			for (const FIntPoint& P : R.Who[w].Out) { V.Who[w].Out.Add(FVector2D(P.X, P.Y)); }
		}
	}
	Town->SetSimTalks(Views);
}

void ANpcFieldViewActor::OnRep_View()
{
	// Les quatre proprietes arrivent ensemble ; chacune appelle cette fonction. Refaire la vue est bon marche (quelques Ko).
	RebuildFromReplicated();
}

void ANpcFieldViewActor::RebuildFromReplicated()
{
	View.Version = Version;
	View.Parcels.SetNum(Parcels.Num());
	for (int32 i = 0; i < Parcels.Num(); ++i)
	{
		const FNpcFieldParcelRep& R = Parcels[i];
		FSimFieldParcelView& P = View.Parcels[i];
		P.Place = R.Place;
		P.CellX = R.CellX;
		P.CellY = R.CellY;
		P.SizeX = R.SizeX;
		P.SizeY = R.SizeY;
		P.Flags = R.Flags;
		for (int32 s = 0; s < FFarmRules::NumSoles; ++s)
		{
			const FNpcFieldSoleRep& RS = R.Soles[s];
			FSimFieldSoleView& S = P.Soles[s];
			S.Since = RS.Since;
			S.Base = RS.Base;
			S.Growth = RS.Growth;
			S.Step = (EFarmStep)FMath::Min<uint8>(RS.Step, (uint8)EFarmStep::Count - 1);
			S.Before = (EFieldLook)FMath::Min<uint8>(RS.Before, (uint8)EFieldLook::Count - 1);
			S.After = (EFieldLook)FMath::Min<uint8>(RS.After, (uint8)EFieldLook::Count - 1);
			S.Crop = (ECrop)FMath::Min<uint8>(RS.Crop, (uint8)ECrop::Count - 1);
		}
	}
	View.Workers.SetNum(Workers.Num());
	for (int32 i = 0; i < Workers.Num(); ++i)
	{
		const FNpcFieldWorkerRep& R = Workers[i];
		FSimFieldWorkerView& W = View.Workers[i];
		W.Arrive = R.Arrive;
		W.End = R.End;
		W.Npc = R.Npc;
		W.Place = R.Place;
		W.Look = R.Look;
		W.Rate = R.Rate;
		W.Step = (EFarmStep)FMath::Min<uint8>(R.Step, (uint8)EFarmStep::Count - 1);
		W.Sole = (uint8)FMath::Min<uint8>(R.Sole, (uint8)(FFarmRules::NumSoles - 1));
		W.Sex = (ENpcSex)FMath::Min<uint8>(R.Sex, (uint8)ENpcSex::Count - 1);
		W.HeightCm = R.HeightCm;
	}
	// Les quatre proprietes appellent chacune OnRep_View : une seule publication par vue.
	const uint32 Sum = FieldView::Checksum(View);
	if (View.Version == PublishedVersion && Sum == PublishedSum) { return; }
	PublishedVersion = View.Version;
	PublishedSum = Sum;
	LogVersion();
	Publish();
}

void ANpcFieldViewActor::Publish()
{
	UWorld* World = GetWorld();
	if (!World || World->GetNetMode() == NM_DedicatedServer || SiteId == INDEX_NONE) { return; }   // pas d'ecran
	if (UTownLifeSubsystem* Town = World->GetSubsystem<UTownLifeSubsystem>()) { Town->SetSimVillage(SiteId, View); }
}

void ANpcFieldViewActor::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UWorld* World = GetWorld())
	{
		if (UTownLifeSubsystem* Town = World->GetSubsystem<UTownLifeSubsystem>()) { Town->ClearSimVillage(); }
	}
	Super::EndPlay(Reason);
}

void ANpcFieldViewActor::LogVersion() const
{
	if (CVarFieldViewLog.GetValueOnGameThread() == 0) { return; }
	const UWorld* World = GetWorld();
	const TCHAR* Machine = !World ? TEXT("?") : World->GetNetMode() == NM_Client ? TEXT("client")
		: World->GetNetMode() == NM_DedicatedServer ? TEXT("serveur dedie") : TEXT("serveur");
	UE_LOG(LogVoxelAI, Display, TEXT("CHAMPS SIMULES | %s | %s"), Machine, *Describe());
}

FString ANpcFieldViewActor::Describe() const
{
	return FString::Printf(TEXT("site %d, vue %u, somme %08x : %d parcelles, %d seances au champ"),
		SiteId, View.Version, FieldView::Checksum(View), View.Parcels.Num(), View.Workers.Num());
}
