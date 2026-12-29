#include "Talk/NpcEarActor.h"
#include "Talk/LlamaServer.h"
#include "Talk/NpcTalkSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformTime.h"

ANpcEarActor::ANpcEarActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.5f;
	bReplicates = true;
	bOnlyRelevantToOwner = true;
	SetNetUpdateFrequency(1.f);                            // rien n'est replique : seulement des appels
	SetCanBeDamaged(false);
	SetActorEnableCollision(false);
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Racine"));
}

bool ANpcEarActor::IsNetRelevantFor(const AActor* RealViewer, const AActor* ViewTarget, const FVector& SrcLocation) const
{
	return RealViewer && RealViewer == GetOwner();
}

void ANpcEarActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	const double Now = FPlatformTime::Seconds();
	if (!PC || !PC->IsLocalController() || Now < NextTell) { return; }
	NextTell = Now + 1.0;
	if (!bLocalModelKnown) { bLocalModelKnown = true; bLocalModel = FLlmConfig::Load(FLlmConfig::DefaultRoot()).bEnabled; }
	const ETalkLanguage Mine = UNpcTalkSubsystem::LocalLanguage();
	const int32 Tell = (int32)Mine * 2 + (bLocalModel ? 1 : 0);
	if (Tell == Told) { return; }
	Told = Tell;
	ServerSetListener(Mine, bLocalModel);
}

void ANpcEarActor::ServerSetListener_Implementation(ETalkLanguage InLanguage, bool bInHasModel)
{
	Language = InLanguage == ETalkLanguage::English ? ETalkLanguage::English : ETalkLanguage::French;
	bHasModel = bInHasModel;
}

void ANpcEarActor::ClientHear_Implementation(uint32 Serial, uint8 Line, uint32 Npc, const FString& Speaker, const FString& Text, float Seconds, bool bLow, bool bFinal)
{
	if (UNpcTalkSubsystem* Talk = UNpcTalkSubsystem::Get(GetWorld())) { Talk->Hear(Serial, Line, Npc, Speaker, Text, Seconds, bLow, bFinal); }
}

void ANpcEarActor::ClientScene_Implementation(const FTalkScene& Scene)
{
	if (UNpcTalkSubsystem* Talk = UNpcTalkSubsystem::Get(GetWorld())) { Talk->WriteHere(Scene); }
}
