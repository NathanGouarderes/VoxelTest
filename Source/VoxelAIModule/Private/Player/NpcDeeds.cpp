#include "Player/NpcDeeds.h"
#include "NpcFieldViewActor.h"
#include "NpcLandSubsystem.h"
#include "Clock/WorldClockSubsystem.h"
#include "Sim/SimWorld.h"
#include "Sim/SimBondage.h"
#include "Sim/SimJustice.h"
#include "Sim/SimMind.h"
#include "Sim/SimPlaces.h"
#include "Sim/SimPlayerCrime.h"
#include "Sim/SimTalk.h"
#include "Sim/SimTalkView.h"
#include "Sim/SimTheft.h"
#include "Talk/NpcTalkSubsystem.h"
#include "Talk/TalkScene.h"
#include "TownLife/TownCrowd.h"
#include "TownLife/TownLifeSubsystem.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "InputCoreTypes.h"
#include "Net/UnrealNetwork.h"
#include "Styling/CoreStyle.h"
#include "TimerManager.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Text/STextBlock.h"

DEFINE_LOG_CATEGORY_STATIC(LogNpcDeeds, Log, All);

namespace
{
	constexpr double DeedsJailSeconds = 300.0;            // [P] cinq minutes reelles au plus
	constexpr double DeedsWalkSeconds = 180.0;            // le temps d'y aller
	constexpr double DeedsCellCm = 1200.0;
	constexpr double DeedsThrallCm = 300.0;               // phase 11C : a portee de voix
	constexpr int32  DeedsNamesPerPage = 6;

	const TCHAR* DeedsFact(uint8 Fact)
	{
		switch ((EFactType)Fact)
		{
		case EFactType::Stole:        return TEXT("vol");
		case EFactType::Struck:       return TEXT("coups et blessures");
		case EFactType::Killed:       return TEXT("meurtre");
		case EFactType::Sabotaged:    return TEXT("saccage");
		case EFactType::SetFire:      return TEXT("incendie");
		case EFactType::DoesNotPay:   return TEXT("dette impayée");
		case EFactType::FalseWitness: return TEXT("faux témoignage");
		default:                      return TEXT("un acte grave");
		}
	}

	FVector DeedsPawnCm(const ANpcLawActor& Desk)
	{
		const APlayerController* PC = Cast<APlayerController>(Desk.GetOwner());
		const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
		return Pawn ? Pawn->GetActorLocation() : FVector(1e12);
	}

	FString DeedsName(const FSimWorld& World, FNpcId Id)
	{
		const FNpcRecord* R = World.FindNpc(Id);
		if (!R) { return TEXT("?"); }
		FTalkName N;
		N.Id = Id.Value;
		N.First = R->Identity.FirstNameIndex;
		N.Family = R->Identity.FamilyNameIndex;
		N.bFemale = R->Identity.Sex == ENpcSex::Female;
		return R->Identity.Kind == ENpcKind::Npc ? TalkText::FullName(N) : FString(TEXT("un étranger"));
	}

	// Ou la justice l'attend : la caserne, sinon la halle.
	FLocationId DeedsCell(const FSimWorld& World)
	{
		for (const FSimLocation& L : World.Locations) { if (L.PlaceType == FName(TEXT("Barracks"))) { return L.Id; } }
		return World.Eco.Hall;
	}

	double DeedsToPlace(const FSimWorld& World, FLocationId Where, const FVector& Cm)
	{
		const FSimLocation* L = FindLocation(World, Where);
		return L ? FVector2D::Distance(FVector2D(L->PositionMeters.X * 100.0 + 50.0, L->PositionMeters.Y * 100.0 + 50.0), FVector2D(Cm)) : TNumericLimits<double>::Max();
	}
}

NpcDeedsCheck::EReason NpcDeedsCheck::MayStrike(const FVector& PlayerCm, const FVector& HitCm, double SinceLast, TFunctionRef<bool()> Wall)
{
	if (!(FVector::DistSquared(PlayerCm, HitCm) <= ReachCm * ReachCm)) { return EReason::TooFar; }   // vrai aussi pour un NaN
	if (SinceLast < MinDelay) { return EReason::TooSoon; }
	return Wall() ? EReason::Wall : EReason::Ok;
}

void NotifyNpcHit(AActor* Player, const FVector& HitLocation, FName Bone, int32 Energy)
{
	APawn* Pawn = Cast<APawn>(Player);
	UNpcDeedsSubsystem* Deeds = Pawn && Pawn->HasAuthority() ? UNpcDeedsSubsystem::Get(Pawn->GetWorld()) : nullptr;
	if (Deeds) { Deeds->Strike(*Pawn, HitLocation, Bone, Energy); }
}

// =====================================================================
//  Le guichet
// =====================================================================
ANpcLawActor::ANpcLawActor()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bOnlyRelevantToOwner = true;
	SetNetUpdateFrequency(4.f);
	SetCanBeDamaged(false);
	SetActorEnableCollision(false);
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Racine"));
}

bool ANpcLawActor::IsNetRelevantFor(const AActor* RealViewer, const AActor* ViewTarget, const FVector& SrcLocation) const { return RealViewer && RealViewer == GetOwner(); }

void ANpcLawActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ANpcLawActor, State);
	DOREPLIFETIME(ANpcLawActor, Fact);
	DOREPLIFETIME(ANpcLawActor, Fine);
	DOREPLIFETIME(ANpcLawActor, Money);
	DOREPLIFETIME(ANpcLawActor, SecondsLeft);
	DOREPLIFETIME(ANpcLawActor, bInCell);
	DOREPLIFETIME(ANpcLawActor, bNearStock);
	DOREPLIFETIME(ANpcLawActor, bCanReturn);
	DOREPLIFETIME(ANpcLawActor, bNearProvost);
	DOREPLIFETIME(ANpcLawActor, ThrallName);
	DOREPLIFETIME(ANpcLawActor, ThrallRansom);
	DOREPLIFETIME(ANpcLawActor, bThrallMine);
	DOREPLIFETIME(ANpcLawActor, bMayHold);
}

bool ANpcLawActor::MayAsk()
{
	const double Now = FPlatformTime::Seconds();
	if (Now - LastAsk < 0.5) { return false; }
	LastAsk = Now;
	return true;
}

void ANpcLawActor::ServerTake_Implementation() { if (UNpcDeedsSubsystem* D = MayAsk() ? UNpcDeedsSubsystem::Get(GetWorld()) : nullptr) { D->Take(*this); } }
void ANpcLawActor::ServerReturn_Implementation() { if (UNpcDeedsSubsystem* D = MayAsk() ? UNpcDeedsSubsystem::Get(GetWorld()) : nullptr) { D->GiveBack(*this); } }
void ANpcLawActor::ServerAnswer_Implementation(uint8 Choice) { if (UNpcDeedsSubsystem* D = MayAsk() ? UNpcDeedsSubsystem::Get(GetWorld()) : nullptr) { D->Answer(*this, Choice); } }
void ANpcLawActor::ServerAskWitness_Implementation(uint8 InPage) { if (UNpcDeedsSubsystem* D = MayAsk() ? UNpcDeedsSubsystem::Get(GetWorld()) : nullptr) { D->AskWitness(*this, InPage); } }
void ANpcLawActor::ServerTestify_Implementation(uint32 Case, uint32 Npc) { if (UNpcDeedsSubsystem* D = MayAsk() ? UNpcDeedsSubsystem::Get(GetWorld()) : nullptr) { D->Testify(*this, Case, Npc); } }

void ANpcLawActor::ServerBond_Implementation(uint8 What) { if (UNpcDeedsSubsystem* D = MayAsk() ? UNpcDeedsSubsystem::Get(GetWorld()) : nullptr) { D->Bond(*this, What); } }

void ANpcLawActor::ClientNote_Implementation(const FString& Text) { if (UNpcDeedsSubsystem* D = UNpcDeedsSubsystem::Get(GetWorld())) { D->ShowNote(Text); } }

void ANpcLawActor::ClientWitness_Implementation(uint32 Case, const FString& About, const TArray<uint32>& Ids, const TArray<FString>& Names, uint8 InPage, bool bMore)
{
	UNpcDeedsSubsystem* D = UNpcDeedsSubsystem::Get(GetWorld());
	if (!D || Ids.Num() != Names.Num()) { return; }
	D->Page.Case = Case;
	D->Page.About = About;
	D->Page.Ids = Ids;
	D->Page.Names = Names;
	D->Page.Page = InPage;
	D->Page.bMore = bMore;
	D->Page.Until = FPlatformTime::Seconds() + 30.0;
}

void ANpcLawActor::SlowDown(float Seconds)
{
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	ACharacter* C = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
	UCharacterMovementComponent* Move = C ? C->GetCharacterMovement() : nullptr;
	if (!Move) { return; }
	if (SpeedBefore <= 0.f) { SpeedBefore = Move->MaxWalkSpeed; Move->MaxWalkSpeed *= 0.4f; }   // deja ralenti : on prolonge seulement
	const TWeakObjectPtr<UCharacterMovementComponent> Weak = Move;
	GetWorldTimerManager().SetTimer(SlowTimer, FTimerDelegate::CreateWeakLambda(this, [this, Weak]() { if (Weak.IsValid()) { Weak->MaxWalkSpeed = SpeedBefore; } SpeedBefore = 0.f; }), Seconds, false);
}

void ANpcLawActor::ServerSlow(float Seconds) { SlowDown(Seconds); }

void ANpcLawActor::ClientStruck_Implementation(FVector_NetQuantize FromCm)
{
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (PC && !PC->HasAuthority()) { SlowDown(2.f); }       // le serveur l'a deja fait de son cote
}

// =====================================================================
//  Serveur
// =====================================================================
UNpcDeedsSubsystem* UNpcDeedsSubsystem::Get(const UWorld* World) { return World ? World->GetSubsystem<UNpcDeedsSubsystem>() : nullptr; }
bool UNpcDeedsSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const { return WorldType == EWorldType::Game || WorldType == EWorldType::PIE; }
TStatId UNpcDeedsSubsystem::GetStatId() const { RETURN_QUICK_DECLARE_CYCLE_STAT(UNpcDeedsSubsystem, STATGROUP_Tickables); }

// Phase 11C, section 16.5. Aucune de ces trois actions ne rapporte rien : ni argent, ni succes, ni bonus.
void UNpcDeedsSubsystem::Bond(ANpcLawActor& Desk, uint8 What)
{
	UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(GetWorld());
	FSimWorld* V = Land ? Land->GetVillage() : nullptr;
	const APlayerController* PC = Cast<APlayerController>(Desk.GetOwner());
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!V || !Pawn || !Desk.Player.IsValid() || !Desk.Thrall.IsValid() || What < 1 || What > 3) { return; }
	const FNpcId Who = FindPersonAt(Pawn->GetActorLocation(), DeedsThrallCm);
	if (Who != Desk.Thrall) { Desk.ClientNote(TEXT("Cette personne s'est éloignée.")); return; }
	const double Now = FPlatformTime::Seconds();
	if (What == 3 && Now - Desk.HoldAsked > 8.0)
	{
		Desk.HoldAsked = Now;
		Desk.ClientNote(TEXT("Tenir quelqu'un de force : presque tous te mépriseront, on refusera de te vendre et de te loger, et cette personne gardera toutes ses raisons de fuir. U encore une fois, si c'est vraiment ce que tu veux."));
		return;
	}
	const EBondDeal Deal = What == 2 ? PlayerHelpsFlee(*V, Desk.Player, Who) : PlayerRansoms(*V, Desk.Player, Who, What == 1);
	Land->NoteVillageChanged();
	static const TCHAR* Done[] = { TEXT(""), TEXT("C'est fait : cette personne est libre."), TEXT("Le départ a réussi : cette nuit, par le chemin que tu as montré."), TEXT("C'est fait. Tout le village le saura demain.") };
	static const TCHAR* Not[(int32)EBondDeal::Count] = { TEXT(""), TEXT("Ce n'est plus possible."), TEXT("Tu n'as pas assez d'argent."), TEXT("Non : trop de peur, ou on ne te laissera pas faire."), TEXT("C'est un crime, et la plainte est déjà déposée.") };
	Desk.ClientNote(Deal == EBondDeal::Done ? Done[What] : Not[(int32)Deal]);
	Desk.HoldAsked = -100.0;
}

FNpcId UNpcDeedsSubsystem::FindPersonAt(const FVector& Cm, double MaxCm, FVector* OutCm) const
{
	UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(GetWorld());
	const UWorldClockSubsystem* Clock = UWorldClockSubsystem::Get(GetWorld());
	const FSimWorld* V = Land ? Land->GetVillage() : nullptr;
	if (!V || !Clock) { return FNpcId(); }
	const UTownLifeSubsystem* Town = UTownLifeSubsystem::Get(GetWorld());
	const double Now = Clock->GetGameSeconds(), Scale = Town ? FMath::Max(Town->GetPopulation().TimeScale, 1.0) : 24.0;
	FNpcId Best;
	double Nearest = MaxCm;
	TSet<uint32> Shown;                                    // ceux que l'on dessine ailleurs que la ou la simulation les range
	auto Try = [&](uint32 Npc, const FVector2D& At)
	{
		const double D = FVector2D::Distance(At, FVector2D(Cm));
		if (D <= Nearest) { Nearest = D; Best = FNpcId(Npc); if (OutCm) { *OutCm = FVector(At, Cm.Z); } }
	};
	if (const UNpcTalkSubsystem* Talk = UNpcTalkSubsystem::Get(GetWorld()))
	{
		Talk->ForEachView([&](const FSimTalkView& T)
		{
			TalkView::FPose P;
			for (int32 w = 0; w < 2; ++w) { if (TalkView::PoseAt(T, w, Now, Scale, P)) { Shown.Add(T.Who[w].Npc); Try(T.Who[w].Npc, P.Cm); } }
		});
	}
	if (const ANpcFieldViewActor* Field = Land->GetFieldActor())
	{
		const FSimFieldView& View = Field->GetView();
		for (int32 k = 0; k < View.Workers.Num(); ++k)
		{
			FVector2D At;
			float Yaw = 0.f;
			if (Now < (double)View.Workers[k].Arrive || Now > (double)View.Workers[k].End || Shown.Contains(View.Workers[k].Npc) || !ATownCrowdActor::GetSimWorkerPose(View, k, Now, Scale, At, Yaw)) { continue; }
			Shown.Add(View.Workers[k].Npc);
			Try(View.Workers[k].Npc, At);
		}
	}
	for (const FNpcRecord& R : V->Population)
	{
		if (!IsSimulatedNpc(R) || Shown.Contains(R.Identity.Id.Value)) { continue; }
		const FIntPoint M = NpcPositionMeters(*V, R, V->Now);
		Try(R.Identity.Id.Value, FVector2D(M.X * 100.0 + 50.0, M.Y * 100.0 + 50.0));
	}
	return Best;
}

ANpcLawActor* UNpcDeedsSubsystem::FindDesk(const APlayerController* PC) const
{
	for (const TWeakObjectPtr<ANpcLawActor>& D : Desks) { if (D.IsValid() && D->GetOwner() == PC) { return D.Get(); } }
	return nullptr;
}

void UNpcDeedsSubsystem::Strike(APawn& Pawn, const FVector& HitCm, FName Bone, int32 Energy)
{
	const APlayerController* PC = Cast<APlayerController>(Pawn.GetController());
	ANpcLawActor* Desk = PC ? FindDesk(PC) : nullptr;
	UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(GetWorld());
	FSimWorld* V = Land ? Land->GetVillage() : nullptr;
	if (!Desk || !V || !Desk->Player.IsValid()) { return; }
	const double Now = GetWorld()->GetTimeSeconds();
	const FVector Eyes = Pawn.GetPawnViewLocation();
	const NpcDeedsCheck::EReason Why = NpcDeedsCheck::MayStrike(Pawn.GetActorLocation(), HitCm, Now - Desk->LastHit, [&]()
	{
		FCollisionQueryParams Params(SCENE_QUERY_STAT(NpcDeedsWall), false);
		Params.AddIgnoredActor(&Pawn);
		return GetWorld()->LineTraceTestByObjectType(Eyes, HitCm, FCollisionObjectQueryParams(ECC_WorldStatic), Params);
	});
	if (Why != NpcDeedsCheck::EReason::Ok) { return; }
	FVector At = HitCm;
	const FNpcId Npc = FindPersonAt(HitCm, NpcDeedsCheck::BodyCm, &At);
	if (!Npc.IsValid()) { return; }                        // le poing n'a rencontre personne : le delai ne compte pas
	Desk->LastHit = Now;
	const double Up = HitCm.Z - (Pawn.GetActorLocation().Z - Pawn.GetSimpleCollisionHalfHeight());   // hauteur au-dessus des pieds
	const EFightPart Part = Up > 145.0 ? EFightPart::Head : Up > 85.0 ? EFightPart::Torso : EFightPart::Leg;
	const EPlayerStrike Answer = PlayerStrikes(*V, Desk->Player, Npc, Part, StrikeSeverity(V->Players, Energy), FIntPoint(FMath::FloorToInt(At.X / 100.0), FMath::FloorToInt(At.Y / 100.0)));
	if (Answer == EPlayerStrike::Nothing) { return; }
	Land->NoteVillageChanged();
	const FString Name = DeedsName(*V, Npc);
	UE_LOG(LogNpcDeeds, Display, TEXT("Joueur %u frappe %s (os %s, energie %d) : reponse %d"), Desk->Player.Value, *Name, *Bone.ToString(), Energy, (int32)Answer);
	switch (Answer)
	{
	case EPlayerStrike::Flees: Desk->ClientNote(Name + TEXT(" s'enfuit.")); break;
	case EPlayerStrike::Calls: Desk->ClientNote(Name + TEXT(" appelle à l'aide.")); break;
	case EPlayerStrike::Down:  Desk->ClientNote(Name + TEXT(" est à terre.")); break;
	default:
		Desk->ClientNote(Name + TEXT(" se défend."));
		if (IPlayerHitReceiver* Receiver = Cast<IPlayerHitReceiver>(&Pawn)) { Receiver->OnNpcHit(Npc.Value, At); break; }
		if (ACharacter* C = Cast<ACharacter>(&Pawn))
		{
			FVector Away = (Pawn.GetActorLocation() - At).GetSafeNormal2D();
			if (Away.IsNearlyZero()) { Away = -Pawn.GetActorForwardVector(); }
			C->LaunchCharacter(Away * 350.0 + FVector(0.0, 0.0, 120.0), true, true);
			Desk->ServerSlow(2.f);
			Desk->ClientStruck(At);
		}
		break;
	}
}

FLocationId UNpcDeedsSubsystem::StockNear(const ANpcLawActor& Desk) const
{
	const UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(GetWorld());
	const FSimWorld* V = Land ? const_cast<UNpcLandSubsystem*>(Land)->GetVillage() : nullptr;
	FLocationId Best;
	double Nearest = NpcDeedsCheck::StockCm;
	const FVector P = DeedsPawnCm(Desk);
	if (!V) { return Best; }
	for (const FSimLocation& L : V->Locations)
	{
		if (L.Kind != ELocationKind::House) { continue; }
		const double D = DeedsToPlace(*V, L.Id, P);
		if (D <= Nearest) { Nearest = D; Best = L.Id; }
	}
	return Best;
}

bool UNpcDeedsSubsystem::NearProvost(const ANpcLawActor& Desk) const
{
	UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(GetWorld());
	const FSimWorld* V = Land ? Land->GetVillage() : nullptr;
	const FNpcRecord* P = V ? V->FindNpc(FindOffice(*V, EOffice::Provost)) : nullptr;
	if (!P) { return false; }
	const FVector Cm = DeedsPawnCm(Desk);
	const FIntPoint M = NpcPositionMeters(*V, *P, V->Now);
	return FVector2D::Distance(FVector2D(M.X * 100.0 + 50.0, M.Y * 100.0 + 50.0), FVector2D(Cm)) <= 400.0 || DeedsToPlace(*V, DeedsCell(*V), Cm) <= 800.0;   // lui, ou sa caserne
}

void UNpcDeedsSubsystem::Take(ANpcLawActor& Desk)
{
	UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(GetWorld());
	FSimWorld* V = Land ? Land->GetVillage() : nullptr;
	const FLocationId Where = StockNear(Desk);
	if (!V || !Where.IsValid() || !Desk.Player.IsValid()) { return; }
	const int32 Taken = PlayerTakes(*V, Desk.Player, Where);
	if (Taken > 0) { Land->NoteVillageChanged(); }
	Desk.ClientNote(Taken > 0 ? FString::Printf(TEXT("Tu as pris %d."), Taken) : FString(TEXT("Il n'y a rien à prendre.")));
}

void UNpcDeedsSubsystem::GiveBack(ANpcLawActor& Desk)
{
	UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(GetWorld());
	FSimWorld* V = Land ? Land->GetVillage() : nullptr;
	const FLocationId Where = StockNear(Desk);
	if (!V || !Where.IsValid() || !Desk.Player.IsValid()) { return; }
	const int32 Given = PlayerReturns(*V, Desk.Player, Where);
	if (Given > 0) { Land->NoteVillageChanged(); }
	Desk.ClientNote(Given > 0 ? FString::Printf(TEXT("Tu as rendu %d."), Given) : FString(TEXT("Tu n'as rien à rendre ici.")));
}

void UNpcDeedsSubsystem::Answer(ANpcLawActor& Desk, uint8 Choice)
{
	UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(GetWorld());
	FSimWorld* V = Land ? Land->GetVillage() : nullptr;
	if (!V || Choice >= (uint8)EPlayerAnswer::Count) { return; }
	if (!PlayerAnswers(*V, Desk.Player, (EPlayerAnswer)Choice))
	{
		if (Choice == (uint8)EPlayerAnswer::Pay) { Desk.ClientNote(TEXT("Tu n'as pas assez d'argent.")); }
		return;
	}
	if (Choice == (uint8)EPlayerAnswer::Surrender) { Desk.JailLeft = DeedsJailSeconds; Desk.WalkLeft = DeedsWalkSeconds; Desk.bInCell = false; }
	static const TCHAR* Said[] = { TEXT("Tu as payé. L'affaire est close."), TEXT("Va à la caserne. Tu peux partir quand tu veux, mais tu seras hors-la-loi."), TEXT("Tu fuis : te voilà hors-la-loi dans ce village."), TEXT("Tu refuses : te voilà hors-la-loi dans ce village.") };
	Desk.ClientNote(Said[Choice]);
	Land->NoteVillageChanged();
}

void UNpcDeedsSubsystem::AskWitness(ANpcLawActor& Desk, uint8 PageIndex)
{
	UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(GetWorld());
	const FSimWorld* V = Land ? Land->GetVillage() : nullptr;
	if (!V || !Desk.Player.IsValid() || !NearProvost(Desk)) { return; }
	const FSimCase* C = nullptr;                           // la derniere affaire ouverte ou il n'a pas encore parle
	for (const FSimCase& X : V->Cases)
	{
		if (X.Stage == (uint8)ECaseStage::Inquiry && !X.Deposits.ContainsByPredicate([&Desk](const FSimDeposition& D) { return D.By == Desk.Player; })) { C = &X; }
	}
	if (!C) { Desk.ClientNote(TEXT("Le prévôt n'a pas d'affaire où ta parole compterait.")); return; }
	TArray<uint32> People;
	for (const TPair<uint32, int32>& M : Desk.Met)
	{
		const FNpcRecord* R = V->FindNpc(FNpcId(M.Key));
		if (R && IsSimulatedNpc(*R) && R->GetAgeYears(V->Now) >= 16 && M.Key != C->Victim.Value) { People.Add(M.Key); }
	}
	People.Sort();
	const int32 First = PageIndex * DeedsNamesPerPage;
	if (First >= People.Num()) { Desk.ClientNote(TEXT("Tu n'as croisé personne d'autre ces sept derniers jours.")); return; }
	TArray<uint32> Ids;
	TArray<FString> Names;
	for (int32 k = First; k < People.Num() && Ids.Num() < DeedsNamesPerPage; ++k) { Ids.Add(People[k]); Names.Add(DeedsName(*V, FNpcId(People[k]))); }
	Desk.ClientWitness(C->Id, FString::Printf(TEXT("%s, victime : %s"), DeedsFact((uint8)C->Fact), *DeedsName(*V, C->Victim)), Ids, Names, PageIndex, First + Ids.Num() < People.Num());
}

void UNpcDeedsSubsystem::Testify(ANpcLawActor& Desk, uint32 Case, uint32 Npc)
{
	UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(GetWorld());
	FSimWorld* V = Land ? Land->GetVillage() : nullptr;
	if (!V || !NearProvost(Desk) || !Desk.Met.Contains(Npc)) { return; }   // seulement quelqu'un qu'il a croise
	Desk.ClientNote(PlayerTestifies(*V, Desk.Player, Case, FNpcId(Npc)) ? TEXT("Le prévôt note ta parole.") : TEXT("Le prévôt n'en veut pas."));
}

void UNpcDeedsSubsystem::TickServer(UNpcLandSubsystem& Land, double Now)
{
	FSimWorld& V = *Land.GetVillage();
	const double Dt = 0.5;
	const int32 Today = (int32)(V.Now / SimTime::Day);
	for (int32 k = Desks.Num() - 1; k >= 0; --k)
	{
		const APlayerController* PC = Desks[k].IsValid() ? Cast<APlayerController>(Desks[k]->GetOwner()) : nullptr;
		if (PC) { continue; }
		if (Desks[k].IsValid()) { Desks[k]->Destroy(); }   // il est parti : l'affaire, elle, attend dans la simulation
		Desks.RemoveAtSwap(k);
	}
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (!PC || !PC->GetPawn()) { continue; }
		ANpcLawActor* D = FindDesk(PC);
		const FVector Cm = PC->GetPawn()->GetActorLocation();
		const FIntPoint FromTown = FIntPoint(FMath::FloorToInt(Cm.X / 100.0), FMath::FloorToInt(Cm.Y / 100.0)) - FIntPoint(V.Town.OriginMeters.X, V.Town.OriginMeters.Y);
		const bool bHere = FMath::Max(FMath::Abs(FromTown.X), FMath::Abs(FromTown.Y)) < 400;
		if (!D)
		{
			if (!bHere) { continue; }
			FActorSpawnParameters Params;
			Params.Owner = PC;
			Params.ObjectFlags |= RF_Transient;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			D = GetWorld()->SpawnActor<ANpcLawActor>(ANpcLawActor::StaticClass(), FTransform::Identity, Params);
			if (!D) { continue; }
			Desks.Add(D);
		}
		if (!D->Player.IsValid()) { D->Player = Land.NpcOfPlayer(*PC); }
		const FNpcRecord* Me = V.FindNpc(D->Player);
		if (!Me) { continue; }

		// Qui il a croise : quinze metres, sept jours.
		if (bHere)
		{
			for (const FNpcRecord& R : V.Population)
			{
				if (!IsSimulatedNpc(R)) { continue; }
				const FIntPoint M = NpcPositionMeters(V, R, V.Now);
				if (FMath::Square(M.X - Cm.X / 100.0) + FMath::Square(M.Y - Cm.Y / 100.0) <= 225.0) { D->Met.Add(R.Identity.Id.Value, Today); }
			}
			for (auto M = D->Met.CreateIterator(); M; ++M) { if (Today - M.Value() > 7) { M.RemoveCurrent(); } }
		}

		const FSimPlayerLaw* L = FindPlayerLaw(V, D->Player);
		if (L && L->State == (uint8)EPlayerLaw::Held)      // il s'est rendu. Rien ne le retient : une porte, et ce qu'il en coute.
		{
			if (D->JailLeft <= 0.0) { D->JailLeft = DeedsJailSeconds; D->WalkLeft = DeedsWalkSeconds; }   // il revient apres une deconnexion
			const bool bIn = DeedsToPlace(V, DeedsCell(V), Cm) <= DeedsCellCm;
			if (bIn) { D->bInCell = true; D->JailLeft -= Dt; } else if (!D->bInCell) { D->WalkLeft -= Dt; }
			if (D->JailLeft <= 0.0) { PlayerLeavesJail(V, D->Player, true); D->bInCell = false; D->ClientNote(TEXT("Tu as purgé ta peine. Tu es quitte.")); }
			else if ((D->bInCell && !bIn) || D->WalkLeft <= 0.0) { PlayerLeavesJail(V, D->Player, false); D->bInCell = false; D->JailLeft = 0.0; D->ClientNote(TEXT("Tu t'es échappé : te voilà hors-la-loi dans ce village.")); }
			L = FindPlayerLaw(V, D->Player);
		}
		D->State = L ? L->State : 255;
		D->Fact = L ? L->Fact : 0;
		D->Fine = L ? (int32)FMath::Min<int64>(L->Fine, MAX_int32) : 0;
		D->Money = (int32)FMath::Clamp<int64>(Me->State.Money, 0, MAX_int32);
		D->SecondsLeft = L && L->State == (uint8)EPlayerLaw::Held ? FMath::CeilToInt(D->bInCell ? D->JailLeft : D->WalkLeft) : 0;
		const FLocationId Stock = bHere ? StockNear(*D) : FLocationId();
		D->bNearStock = Stock.IsValid();
		D->bCanReturn = Stock.IsValid() && V.Loot.ContainsByPredicate([&](const FSimLoot& X) { return X.Holder == D->Player && X.From == Stock; });
		D->bNearProvost = bHere && NearProvost(*D);
		// Presque toujours personne : on ne cherche que la ou la servitude existe.
		const FNpcId Close = bHere && V.Bonds.Num() > 0 ? FindPersonAt(Cm, DeedsThrallCm) : FNpcId();
		const FSimBond* B = Close.IsValid() ? FindBond(V, Close) : nullptr;
		const FNpcRecord* Held = B && B->State == (uint8)EBondState::Held ? V.FindNpc(Close) : nullptr;
		D->Thrall = Held ? Close : FNpcId();
		D->ThrallName = Held ? DeedsName(V, Close) : FString();
		D->ThrallRansom = Held ? B->Ransom : 0;
		D->bThrallMine = Held && B->Holder == D->Player;
		D->bMayHold = V.Society.Bond.bPlayerCanHoldBond;
	}
}

// =====================================================================
//  Chez le joueur : une petite fenetre, sans souris
// =====================================================================
class SNpcLaw : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SNpcLaw) {}
	SLATE_END_ARGS()

	void Construct(const FArguments&, UNpcDeedsSubsystem* In)
	{
		Deeds = In;
		SetVisibility(EVisibility::HitTestInvisible);
		ChildSlot.HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(FMargin(30.f, 0.f))
		[
			SAssignNew(Box, SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.65f))
			.Padding(FMargin(14.f, 10.f))
			.Visibility(EVisibility::Collapsed)
			[ SAssignNew(Text, STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 14)).ColorAndOpacity(FLinearColor::White).WrapTextAt(420.f) ]
		];
	}

	void Show(const FString& Lines)
	{
		if (Lines == Shown) { return; }
		Shown = Lines;
		Text->SetText(FText::FromString(Lines));
		Box->SetVisibility(Lines.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible);
	}

private:
	TWeakObjectPtr<UNpcDeedsSubsystem> Deeds;
	TSharedPtr<SBorder> Box;
	TSharedPtr<STextBlock> Text;
	FString Shown;
};

void UNpcDeedsSubsystem::ShowNote(const FString& Text) { Note = Text; NoteUntil = FPlatformTime::Seconds() + 6.0; }

void UNpcDeedsSubsystem::TickKeys()
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !PC->IsLocalController()) { return; }
	ANpcLawActor* Desk = nullptr;
	for (TObjectIterator<ANpcLawActor> It; It; ++It) { if (It->GetWorld() == GetWorld() && !It->IsTemplate() && It->GetOwner() == PC) { Desk = *It; break; } }
	if (!Desk) { return; }
	const double Now = FPlatformTime::Seconds();
	static const FKey Digits[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six };
	int32 Pressed = INDEX_NONE;
	for (int32 k = 0; k < UE_ARRAY_COUNT(Digits); ++k) { if (PC->WasInputKeyJustPressed(Digits[k])) { Pressed = k; } }

	TArray<FString> Lines;
	if (Page.Case != 0 && Now < Page.Until)                // il temoigne
	{
		Lines.Add(FString::Printf(TEXT("Le prévôt : « Qui as-tu vu ? » (%s)"), *Page.About));
		for (int32 k = 0; k < Page.Names.Num(); ++k) { Lines.Add(FString::Printf(TEXT("%d  %s"), k + 1, *Page.Names[k])); }
		Lines.Add(Page.bMore ? TEXT("J  d'autres noms") : TEXT("J  me taire"));
		if (Page.Ids.IsValidIndex(Pressed)) { Desk->ServerTestify(Page.Case, Page.Ids[Pressed]); Page = FWitnessPage(); }
		else if (PC->WasInputKeyJustPressed(EKeys::J))
		{
			const bool bMore = Page.bMore;
			const uint8 Next = Page.Page + 1;
			Page = FWitnessPage();
			if (bMore) { Desk->ServerAskWitness(Next); }
		}
	}
	else if (Desk->State == (uint8)EPlayerLaw::Summoned)
	{
		Lines.Add(FString::Printf(TEXT("Les sergents te somment de les suivre : %s."), DeedsFact(Desk->Fact)));
		Lines.Add(FString::Printf(TEXT("1  Payer %d deniers (tu en as %d)"), Desk->Fine, Desk->Money));
		Lines.Add(TEXT("2  Te rendre (5 minutes au cachot, au plus)"));
		Lines.Add(TEXT("3  Fuir"));
		Lines.Add(TEXT("4  Refuser"));
		if (Pressed >= 0 && Pressed < 4) { Desk->ServerAnswer((uint8)Pressed); }
	}
	else
	{
		if (Desk->State == (uint8)EPlayerLaw::Held)
		{
			const int32 Min = Desk->SecondsLeft / 60, Sec = Desk->SecondsLeft % 60;
			Lines.Add(Desk->bInCell ? FString::Printf(TEXT("Au cachot : encore %d:%02d. Si tu sors, tu es hors-la-loi."), Min, Sec) : FString::Printf(TEXT("Va à la caserne : %d:%02d."), Min, Sec));
		}
		else if (Desk->State == (uint8)EPlayerLaw::Outlaw)
		{
			Lines.Add(FString::Printf(TEXT("Hors-la-loi ici (%s)."), DeedsFact(Desk->Fact)));
			if (Desk->bNearProvost)
			{
				Lines.Add(FString::Printf(TEXT("1  Payer %d deniers et rentrer dans le droit (tu en as %d)"), Desk->Fine, Desk->Money));
				Lines.Add(TEXT("2  Te rendre"));
				if (Pressed == 0 || Pressed == 1) { Desk->ServerAnswer((uint8)Pressed); }
			}
		}
		else if (Desk->bNearProvost)
		{
			Lines.Add(TEXT("J  Témoigner"));
			if (PC->WasInputKeyJustPressed(EKeys::J)) { Desk->ServerAskWitness(0); }
		}
		if (Desk->bNearStock) { Lines.Add(TEXT("G  Prendre")); if (PC->WasInputKeyJustPressed(EKeys::G)) { Desk->ServerTake(); } }
		if (Desk->bCanReturn) { Lines.Add(TEXT("H  Rendre")); if (PC->WasInputKeyJustPressed(EKeys::H)) { Desk->ServerReturn(); } }
	}
	if (Page.Case == 0 && !Desk->ThrallName.IsEmpty() && Desk->State != (uint8)EPlayerLaw::Summoned)
	{
		Lines.Add(FString::Printf(TEXT("%s vit en servitude."), *Desk->ThrallName));
		Lines.Add(Desk->bThrallMine ? FString(TEXT("R  Lui rendre sa liberté")) : FString::Printf(TEXT("R  Racheter sa liberté : %d deniers (tu en as %d)"), Desk->ThrallRansom, Desk->Money));
		if (!Desk->bThrallMine) { Lines.Add(TEXT("F  L'aider à fuir cette nuit")); }
		if (!Desk->bThrallMine && Desk->bMayHold) { Lines.Add(TEXT("U  Tenir cette personne")); }
		if (PC->WasInputKeyJustPressed(EKeys::R)) { Desk->ServerBond(1); }
		else if (!Desk->bThrallMine && PC->WasInputKeyJustPressed(EKeys::F)) { Desk->ServerBond(2); }
		else if (!Desk->bThrallMine && Desk->bMayHold && PC->WasInputKeyJustPressed(EKeys::U)) { Desk->ServerBond(3); }
	}
	if (Now < NoteUntil) { Lines.Insert(Note, 0); }
	if (!Window.IsValid() && Lines.Num() > 0)
	{
		if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
		{
			Window = SNew(SNpcLaw, this);
			Viewport->AddViewportWidgetContent(Window.ToSharedRef(), 6);
		}
	}
	if (Window.IsValid()) { Window->Show(FString::Join(Lines, TEXT("\n"))); }
}

void UNpcDeedsSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	TRACE_CPUPROFILER_EVENT_SCOPE(Npc_Deeds);
	UWorld* World = GetWorld();
	if (!World) { return; }
	const double Now = World->GetTimeSeconds();
	if (World->GetNetMode() != NM_Client && Now >= NextSlow)
	{
		NextSlow = Now + 0.5;
		UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(World);
		if (Land && Land->IsReady() && PlayersOn(*Land->GetVillage())) { TickServer(*Land, Now); }
	}
	if (World->GetNetMode() != NM_DedicatedServer) { TickKeys(); }
}

void UNpcDeedsSubsystem::Deinitialize()
{
	if (Window.IsValid())
	{
		if (UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr) { Viewport->RemoveViewportWidgetContent(Window.ToSharedRef()); }
		Window.Reset();
	}
	Super::Deinitialize();
}

#if !UE_BUILD_SHIPPING
static FAutoConsoleCommandWithWorldAndArgs GNpcLawCommand(TEXT("VoxelAI.Law"), TEXT("Phase 9C : ma situation devant la loi (serveur). Avec un montant : une sommation d'essai."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UNpcLandSubsystem* Land = World && World->GetNetMode() != NM_Client ? UNpcLandSubsystem::Get(World) : nullptr;
		if (!Land) { return; }
		Land->RunWhenReady([Args](UNpcLandSubsystem& Ready)
		{
			FSimWorld* V = Ready.GetVillage();
			const APlayerController* PC = Ready.GetWorld()->GetFirstPlayerController();
			const FNpcId Me = PC ? Ready.NpcOfPlayer(*PC) : FNpcId();
			if (!V || !Me.IsValid()) { return; }
			if (Args.Num() > 0)
			{
				FSimCase C;
				C.Fact = EFactType::Stole;
				C.Value = FMath::Clamp(FCString::Atoi(*Args[0]), 0, 100000);
				for (const FNpcRecord& R : V->Population) { if (IsSimulatedNpc(R) && R.GetAgeYears(V->Now) >= 16) { C.Victim = R.Identity.Id; break; } }
				SummonPlayer(*V, Me, C);
			}
			const FSimPlayerLaw* L = FindPlayerLaw(*V, Me);
			UE_LOG(LogNpcDeeds, Display, TEXT("Joueur %u : %s"), Me.Value, L ? *FString::Printf(TEXT("etat %d, amende %lld, affaire %u"), L->State, (long long)L->Fine, L->Case) : TEXT("rien contre lui"));
		});
	}));
#endif
