#include "NpcInside.h"

#include "ChunckManager.h"
#include "NpcFieldViewActor.h"
#include "NpcLandSubsystem.h"
#include "VoxelAIModule.h"
#include "Components/UVoxelBodyComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Net/UnrealNetwork.h"
#include "Player/NpcTrade.h"
#include "Settlement/FSettlementPlan.h"
#include "Sim/SimDailyLife.h"
#include "Sim/SimFaith.h"
#include "Sim/SimJustice.h"
#include "Sim/SimOutlaw.h"
#include "Sim/SimWorld.h"
#include "TownLife/TownCrowd.h"
#include "TownLife/TownFighter.h"
#include "TownLife/TownLifeSubsystem.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	// Noms prefixes "NpcIns" : uniques dans le build unity.
	constexpr double NpcInsPeriod = 0.5;
	constexpr int32  NpcInsMaxRooms = 24;

	TAutoConsoleVariable<int32> CVarVoxelWounds(TEXT("TownLife.VoxelWounds"), 0,
		TEXT("1 : le blesse le plus proche est montre avec un corps voxel (ATownFighter). Un seul a la fois. Mesure : 25 a 70 ms par image."));

	bool NpcInsFits(EBuildingType T, ELocationKind Kind, FName Place)
	{
		if (Kind == ELocationKind::House) { return T == EBuildingType::House || T == EBuildingType::Farm; }
		if (Place == TEXT("Tavern")) { return T == EBuildingType::Tavern; }
		if (Place == TEXT("Market")) { return T == EBuildingType::MarketHall; }
		if (Place == TEXT("Mill")) { return T == EBuildingType::Mill; }
		if (Place == TEXT("Forge")) { return T == EBuildingType::Workshop; }
		if (Place == TEXT("Church")) { return T == EBuildingType::Church; }
		return false;                                            // champ, mine, coupe de bois, camp : dehors
	}
}

// =====================================================================
//  L'acteur d'un joueur
// =====================================================================
ANpcInsideActor::ANpcInsideActor()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bOnlyRelevantToOwner = true;
	SetNetUpdateFrequency(2.f);
	SetCanBeDamaged(false);
	SetActorEnableCollision(false);
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Racine"));
}

bool ANpcInsideActor::IsNetRelevantFor(const AActor* RealViewer, const AActor* ViewTarget, const FVector& SrcLocation) const
{
	return RealViewer && RealViewer == GetOwner();
}

void ANpcInsideActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ANpcInsideActor, Rooms, COND_OwnerOnly);
}

void ANpcInsideActor::SetRooms(const TArray<FTownRoomView>& In)
{
	Rooms.SetNum(In.Num());
	for (int32 i = 0; i < In.Num(); ++i)
	{
		FNpcRoomRep& R = Rooms[i];
		R.Building = In[i].BuildingId;
		R.Kind = In[i].Kind;
		R.Type = In[i].Type;
		R.Decor = In[i].Decor;
		R.People.SetNum(In[i].People.Num());
		for (int32 k = 0; k < In[i].People.Num(); ++k)
		{
			const FSimInsideView& V = In[i].People[k];
			FNpcInsideRep& P = R.People[k];
			P.Npc = V.Npc; P.Look = V.Look; P.HeightCm = V.HeightCm; P.Sex = V.Sex; P.Posture = V.Posture; P.Wounds = V.Wounds; P.Weak = V.Weak;
		}
	}
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	if (PC && PC->IsLocalController()) { Publish(); }
}

void ANpcInsideActor::OnRep_Rooms() { Publish(); }

void ANpcInsideActor::Publish()
{
	UTownLifeSubsystem* Town = UTownLifeSubsystem::Get(GetWorld());
	if (!Town) { return; }
	TArray<FTownRoomView> Out;
	for (const FNpcRoomRep& R : Rooms)
	{
		FTownRoomView& V = Out.AddDefaulted_GetRef();
		V.BuildingId = R.Building;
		V.Kind = R.Kind;
		V.Type = R.Type;
		V.Decor = R.Decor;
		for (const FNpcInsideRep& P : R.People)
		{
			FSimInsideView& X = V.People.AddDefaulted_GetRef();
			X.Npc = P.Npc; X.Look = P.Look; X.HeightCm = FMath::Clamp<uint16>(P.HeightCm, 50, 230); X.Sex = P.Sex; X.Posture = P.Posture; X.Wounds = P.Wounds; X.Weak = P.Weak;
		}
	}
	Town->SetSimRooms(Out);
}

// =====================================================================
//  Le sous-systeme
// =====================================================================
UNpcInsideSubsystem* UNpcInsideSubsystem::Get(const UWorld* World) { return World ? World->GetSubsystem<UNpcInsideSubsystem>() : nullptr; }
bool UNpcInsideSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const { return WorldType == EWorldType::Game || WorldType == EWorldType::PIE; }
TStatId UNpcInsideSubsystem::GetStatId() const { RETURN_QUICK_DECLARE_CYCLE_STAT(UNpcInsideSubsystem, STATGROUP_Tickables); }

void UNpcInsideSubsystem::Deinitialize()
{
	HiddenText.Reset();
	Super::Deinitialize();
}

void UNpcInsideSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UWorld* World = GetWorld();
	const double Now = FPlatformTime::Seconds();
	if (!World || Now < NextTick) { return; }
	NextTick = Now + NpcInsPeriod;
	if (World->GetNetMode() != NM_Client)
	{
		UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(World);
		if (Land && Land->IsReady()) { TickServer(*Land); WorstMs = FMath::Max(WorstMs, (FPlatformTime::Seconds() - Now) * 1000.0); }
	}
	if (World->GetNetMode() != NM_DedicatedServer) { TickScreen(); }
}

void UNpcInsideSubsystem::MapBuildings(UNpcLandSubsystem& Land)
{
	const FSimWorld& Village = *Land.GetVillage();
	const AChunckManager* M = Land.GetManager();
	const ANpcFieldViewActor* Fields = Land.GetFieldActor();
	if (!M || !M->SettlementPlan.IsValid() || !Fields) { return; }
	const FSettlementPlan& Plan = *M->SettlementPlan;
	if (BuiltFor == &Plan && BuiltPlaces == Village.Locations.Num()) { return; }
	BuiltFor = &Plan;
	BuiltPlaces = Village.Locations.Num();
	Buildings.Reset();
	const double Vox = FMath::Max(1.0, (double)M->VoxelSize);
	TSet<int32> Taken;
	for (int32 Pass = 0; Pass < 2; ++Pass)                       // les maisons d'abord : elles sont exactement a leur place
	{
		for (const FSimLocation& L : Village.Locations)
		{
			if ((L.Kind == ELocationKind::House) != (Pass == 0)) { continue; }
			int32 Best = INDEX_NONE;
			double BestCm = Pass == 0 ? 300.0 : 1.0e9;
			const FVector2D At(L.PositionMeters.X * 100.0, L.PositionMeters.Y * 100.0);
			for (const FBuildingDesc& B : Plan.Buildings)
			{
				if (B.SettlementId != Fields->GetSiteId() || !NpcInsFits(B.Type, L.Kind, L.PlaceType) || Taken.Contains(B.Id)) { continue; }
				const double D = FVector2D::Distance(FVector2D(BuildingCenterXY(B)) * Vox, At);
				if (D < BestCm) { BestCm = D; Best = B.Id; }
			}
			// Un petit village n'a pas de batiment de ce type : on boit, ou l'on forge, dans la maison libre la plus proche.
			if (Best == INDEX_NONE && Pass == 1 && (L.PlaceType == TEXT("Tavern") || L.PlaceType == TEXT("Forge") || L.PlaceType == TEXT("Church")))
			{
				for (const FBuildingDesc& B : Plan.Buildings)
				{
					if (B.SettlementId != Fields->GetSiteId() || Taken.Contains(B.Id) || !(B.Type == EBuildingType::House || B.Type == EBuildingType::Farm || B.Type == EBuildingType::Workshop)) { continue; }
					const double D = FVector2D::Distance(FVector2D(BuildingCenterXY(B)) * Vox, At);
					if (D < BestCm) { BestCm = D; Best = B.Id; }
				}
			}
			if (Best != INDEX_NONE) { Buildings.Add(L.Id.Value, Best); Taken.Add(Best); }
		}
	}
	UE_LOG(LogVoxelAI, Display, TEXT("INTERIEURS | %d lieux simules dans un batiment du plan, sur %d"), Buildings.Num(), Village.Locations.Num());
	Land.ReadOldDamage();
}

int32 UNpcInsideSubsystem::BuildingOf(FLocationId Place) const
{
	const int32* B = Buildings.Find(Place.Value);
	return B ? *B : INDEX_NONE;
}

bool UNpcInsideSubsystem::SpotOf(UNpcLandSubsystem& Land, FNpcId Npc, FVector& OutFeetCm) const
{
	const FSimWorld& Village = *Land.GetVillage();
	const FNpcRecord* R = Village.FindNpc(Npc);
	UTownLifeSubsystem* Town = UTownLifeSubsystem::Get(GetWorld());
	const int32 B = R ? BuildingOf(R->State.Activity.Location) : INDEX_NONE;
	const FTownRoom* Room = Town && B != INDEX_NONE ? Town->GetRoom(B) : nullptr;
	if (!Room) { return false; }
	TArray<FSimInsideView> People;
	InteriorView::CollectInside(Village, R->State.Activity.Location, People);
	const int32 Rank = People.IndexOfByPredicate([Npc](const FSimInsideView& V) { return V.Npc == Npc.Value; });
	if (!Room->Spots.IsValidIndex(Rank) || People[Rank].Posture == (uint8)EInsidePosture::Sleep) { return false; }
	OutFeetCm = Room->Spots[Rank].Cm;
	return true;
}

void UNpcInsideSubsystem::TickServer(UNpcLandSubsystem& Land)
{
	const FSimWorld& Village = *Land.GetVillage();
	UTownLifeSubsystem* Town = UTownLifeSubsystem::Get(GetWorld());
	const AChunckManager* M = Land.GetManager();
	const ANpcFieldViewActor* Fields = Land.GetFieldActor();
	if (!Town || !Town->GetPlan() || !M || !M->SettlementPlan.IsValid() || !Fields) { return; }
	MapBuildings(Land);
	const FSettlementPlan& Plan = *M->SettlementPlan;
	const double Vox = FMath::Max(1.0, (double)M->VoxelSize);
	const TownPrison::FSite& Prison = Town->GetPrison(Fields->GetSiteId());
	const UNpcTradeSubsystem* Trade = UNpcTradeSubsystem::Get(GetWorld());

	TArray<FViewer> Old = MoveTemp(Viewers);
	Viewers.Reset();
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
		if (!Pawn) { continue; }
		FViewer V;
		V.PC = PC;
		if (const FViewer* K = Old.FindByPredicate([PC](const FViewer& X) { return X.PC == PC; })) { V = *K; }
		if (!V.Actor.IsValid())
		{
			FActorSpawnParameters Params;
			Params.Owner = PC;
			Params.ObjectFlags |= RF_Transient;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			V.Actor = GetWorld()->SpawnActor<ANpcInsideActor>(ANpcInsideActor::StaticClass(), FTransform::Identity, Params);
		}
		if (!V.Actor.IsValid()) { continue; }

		// La position du personnage, jamais celle qu'un client annonce pour sa camera.
		const FVector Eye = Pawn->GetPawnViewLocation();
		struct FNear { uint32 Place; int32 Building; uint8 Type; double Dist; };
		TArray<FNear> Near;
		for (const TPair<uint32, int32>& P : Buildings)
		{
			const int32 At = Plan.FindBuildingIndex(P.Value);
			if (At == INDEX_NONE) { continue; }
			const FBuildingDesc& B = Plan.Buildings[At];
			const double Reach = 0.5 * FVector2D(B.SizeXY).Size() * Vox;
			const double D = FMath::Max(0.0, FVector2D::Distance(FVector2D(BuildingCenterXY(B)) * Vox, FVector2D(Eye)) - Reach);
			if (D <= TownInterior::SendCm) { Near.Add({ P.Key, P.Value, (uint8)B.Type, D }); }
		}
		Near.Sort([](const FNear& A, const FNear& B) { return A.Dist != B.Dist ? A.Dist < B.Dist : A.Building < B.Building; });
		TArray<FTownRoomView> Rooms;
		if (Prison.bFound && FVector2D::Distance(FVector2D(Prison.Cm), FVector2D(Eye)) <= TownInterior::SendCm)
		{
			FTownRoomView& R = Rooms.AddDefaulted_GetRef();
			R.Kind = 1;
			R.BuildingId = -1;
			InteriorView::CollectPrison(Village, R.People);
		}
		for (const FNear& N : Near)
		{
			if (Rooms.Num() >= NpcInsMaxRooms) { break; }
			FTownRoomView R;
			R.BuildingId = N.Building;
			R.Type = N.Type;
			InteriorView::CollectInside(Village, FLocationId{ N.Place }, R.People);
			if (Trade) { R.People.RemoveAll([Trade](const FSimInsideView& P) { return Trade->IsOutside(P.Npc); }); }   // phase 10E : il est derriere son etal, dehors
			if (Village.Cult.Place.Value == N.Place && Village.Cult.Place.IsValid()) { R.Decor = (uint8)PowerOfSchool(Village, Village.Cult.Dominant); }   // phase 11E
			if (R.People.Num() > 0 || R.Decor != 0) { Rooms.Add(MoveTemp(R)); }
		}
		if (Viewers.Num() == 0) { TickWounded(Rooms); }
		if (Wounded.IsValid()) { for (FTownRoomView& R : Rooms) { for (FSimInsideView& P : R.People) { if (P.Npc == WoundedNpc) { P.Npc = 0; } } } }
		V.Actor->SetRooms(Rooms);
		Viewers.Add(V);
	}
	for (const FViewer& X : Old) { if (!X.PC.IsValid() && X.Actor.IsValid()) { X.Actor->Destroy(); } }
}

void UNpcInsideSubsystem::TickWounded(const TArray<FTownRoomView>& Rooms)
{
	UTownLifeSubsystem* Town = UTownLifeSubsystem::Get(GetWorld());
	const FSimInsideView* Best = nullptr;
	FVector Feet = FVector::ZeroVector;
	float Yaw = 0.f;
	if (CVarVoxelWounds.GetValueOnGameThread() == 1)
	{
		for (const FTownRoomView& R : Rooms)
		{
			const FTownRoom* Room = R.Kind == 0 ? Town->GetRoom(R.BuildingId) : nullptr;
			for (int32 i = 0; Room && !Best && i < R.People.Num() && i < Room->Spots.Num(); ++i)
			{
				bool bStrong = false;
				for (int32 p = 0; p < 4; ++p) { bStrong |= InteriorView::WoundAt(R.People[i].Wounds, p) >= 2; }
				if (bStrong) { Best = &R.People[i]; Feet = Room->Spots[i].Cm; Yaw = Room->Spots[i].Yaw; }
			}
		}
	}
	if (Wounded.IsValid() && (!Best || Best->Npc != WoundedNpc)) { Wounded->Destroy(); Wounded.Reset(); }
	if (!Best) { WoundedNpc = 0; return; }
	const double Now = FPlatformTime::Seconds();
	if (!Wounded.IsValid())
	{
		FTownResident Who;
		Who.Seed = Best->Look;
		Who.bFemale = Best->Sex == (uint8)ENpcSex::Female;
		Who.HeightCm = (uint8)FMath::Min<int32>(Best->HeightCm, 220);
		Who.Trade = ETownTrade::Peasant;
		const FTransform At(FRotator(0.f, Yaw, 0.f), Feet + FVector(0.0, 0.0, 0.5 * Who.HeightCm));
		ATownFighter* F = GetWorld()->SpawnActorDeferred<ATownFighter>(ATownFighter::StaticClass(), At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!F) { return; }
		F->InitResident(Who);
		F->FinishSpawning(At);
		Wounded = F;
		WoundedNpc = Best->Npc;
		WoundedMask = Best->Wounds;
		WoundedAt = Now;
		bCarved = false;
		return;
	}
	if (bCarved || Now - WoundedAt < 1.0) { return; }            // le temps que ses os soient poses
	bCarved = true;
	static const FName Bones[4] = { "head", "spine_03", "lowerarm_l", "calf_l" };
	UVoxelBodyComponent* Body = Wounded->GetVoxelBody();
	for (int32 p = 0; Body && p < 4; ++p)
	{
		const int32 S = InteriorView::WoundAt(WoundedMask, p);
		if (S < 1) { continue; }
		const FVector Bone = Wounded->GetMesh()->GetSocketLocation(Bones[p]), Fwd = Wounded->GetActorForwardVector();
		int32 Energy = S == 1 ? 2000 : S == 2 ? 60000 : 200000;    // la table des coups, a l'envers
		FVoxelBodyEditEntry Entry;
		Body->BeginStrikeEntry(Entry, 4.f, 5000, Energy);
		bool bBlocked = false;
		if (Body->DecideStrikeSegment(Bone + Fwd * 30.f, Bone, 4.f, 0, Entry) > 0) { Body->SubmitStrike(Entry, Energy, bBlocked); }
	}
}

// Masque ou suggere : une ligne de texte dit ce qui se passe, sans le montrer.
void UNpcInsideSubsystem::TickScreen()
{
	const UTownLifeSubsystem* Town = UTownLifeSubsystem::Get(GetWorld());
	const EHardScenes Level = TownInterior::GetHardScenes();
	FString Text;
	if (Town && Level != EHardScenes::Shown)
	{
		for (const FTownRoomView& R : Town->GetSimRooms())
		{
			if (R.Kind != 1) { continue; }
			auto Has = [&R](EInsidePosture P) { return R.People.ContainsByPredicate([P](const FSimInsideView& V) { return V.Posture == (uint8)P; }); };
			if (Has(EInsidePosture::Covered)) { Text = TEXT("La justice du seigneur est passée ce matin. Le village se tait."); }
			else if (Has(EInsidePosture::Questioned)) { Text = TEXT("Derrière la porte fermée, le prévôt interroge quelqu'un."); }
			else if (Has(EInsidePosture::Pillory)) { Text = TEXT("Quelqu'un est exposé au pilori."); }
			else if (Level == EHardScenes::Hidden && Has(EInsidePosture::Held)) { Text = TEXT("Il y a quelqu'un au cachot."); }
		}
	}
	if (!HiddenText.IsValid())
	{
		UGameViewportClient* Viewport = Text.IsEmpty() ? nullptr : GetWorld()->GetGameViewport();
		if (!Viewport) { return; }
		HiddenText = SNew(STextBlock).Margin(FMargin(0.f, 0.f, 0.f, 90.f)).Justification(ETextJustify::Center).ShadowOffset(FVector2D(1.0, 1.0));
		Viewport->AddViewportWidgetContent(SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Bottom).Visibility(EVisibility::HitTestInvisible)[HiddenText.ToSharedRef()], 4);
	}
	HiddenText->SetText(FText::FromString(Text));
}

FString UNpcInsideSubsystem::Describe() const
{
	const UTownLifeSubsystem* Town = UTownLifeSubsystem::Get(GetWorld());
	FString Out = Town && Town->GetCrowd() ? Town->GetCrowd()->DescribeInside() : FString(TEXT("INTERIEURS | rien a l'ecran"));
	Out += FString::Printf(TEXT("\n  %d lieux relies a un batiment, %d joueurs, serveur %.3f ms au pire, niveau %d"), Buildings.Num(), Viewers.Num(), WorstMs, (int32)TownInterior::GetHardScenes());
	if (Town)
	{
		for (const FTownRoomView& R : Town->GetSimRooms())
		{
			Out += FString::Printf(TEXT("\n  %s %d :"), R.Kind == 1 ? TEXT("prevot") : TEXT("batiment"), R.BuildingId);
			for (const FSimInsideView& P : R.People) { Out += FString::Printf(TEXT(" %u %s ;"), P.Npc, InteriorView::PostureName((EInsidePosture)P.Posture)); }
		}
	}
	return Out;
}

bool UNpcInsideSubsystem::GoTo(const FString& What)
{
	UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(GetWorld());
	UTownLifeSubsystem* Town = UTownLifeSubsystem::Get(GetWorld());
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Land || !Land->IsReady() || !Town || !Pawn || GetWorld()->GetNetMode() == NM_Client || Buildings.Num() == 0 || !Land->GetFieldActor()) { return false; }
	const FSimWorld& Village = *Land->GetVillage();
	FVector At, Look;
	if (What.StartsWith(TEXT("prev")))
	{
		const TownPrison::FSite& P = Town->GetPrison(Land->GetFieldActor()->GetSiteId());
		if (!P.bFound) { return false; }
		float Z = 0.f;
		const AChunckManager* M = Land->GetManager();
		const double Ground = M && M->FindVoxelGroundZ(FVector(P.Cm.X, P.Cm.Y, Pawn->GetActorLocation().Z), 4000, 4000, Z) ? (double)Z : Pawn->GetActorLocation().Z;
		Look = FVector(P.Cm.X, P.Cm.Y, Ground + 100.0);
		At = Look + FVector(250.0, 900.0, 60.0);
	}
	else
	{
		FLocationId Place = What.StartsWith(TEXT("tav")) ? Village.RelaxLocation : FLocationId();
		int32 Most = 0;
		if (!Place.IsValid()) { for (const FSimLocation& L : Village.Locations) { TArray<FSimInsideView> In; if (L.Kind == ELocationKind::House) { InteriorView::CollectInside(Village, L.Id, In); } if (In.Num() > Most) { Most = In.Num(); Place = L.Id; } } }
		const FTownRoom* Room = Town->GetRoom(BuildingOf(Place));
		if (!Room || Room->Spots.Num() < 2)                          // en calcul : recommencer
		{
			UE_LOG(LogVoxelAI, Display, TEXT("INTERIEURS | lieu %d, batiment %d, %d places"), (int32)Place.Value, BuildingOf(Place), Room ? Room->Spots.Num() : -1);
			return false;
		}
		At = Room->Spots.Last().Cm + FVector(0.0, 0.0, 100.0);
		Look = Room->Spots[0].Cm + FVector(0.0, 0.0, 100.0);
	}
	Pawn->SetActorLocation(At, false, nullptr, ETeleportType::TeleportPhysics);
	PC->SetControlRotation((Look - At).Rotation());
	return true;
}

namespace
{
	FAutoConsoleCommandWithWorldAndArgs GNpcInteriors(TEXT("VoxelAI.Interiors"), TEXT("Interieurs affiches et temps. « aller taverne|prevot|maison », « cachot n »."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UNpcInsideSubsystem* Inside = UNpcInsideSubsystem::Get(World);
			UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(World);
			if (!Inside) { return; }
			if (Args.Num() > 1 && Args[0] == TEXT("aller")) { UE_LOG(LogVoxelAI, Display, TEXT("INTERIEURS | aller %s : %s"), *Args[1], Inside->GoTo(Args[1]) ? TEXT("fait") : TEXT("pas encore possible")); return; }
			if (Args.Num() > 1 && Args[0] == TEXT("cachot") && Land && Land->IsReady())
			{
				FSimWorld& V = *Land->GetVillage();
				int32 Left = FMath::Clamp(FCString::Atoi(*Args[1]), 1, 8);
				for (const FNpcRecord& R : V.Population) { if (Left > 0 && IsSimulatedNpc(R) && R.GetAgeYears(V.Now) >= 20 && !FindHeld(V, R.Identity.Id)) { HoldNpc(V, R.Identity.Id, Left == 1 ? ESentence::Pillory : ESentence::Jail, 30, 0); --Left; } }
			}
			UE_LOG(LogVoxelAI, Display, TEXT("%s"), *Inside->Describe());
		}));

	FAutoConsoleCommandWithWorldAndArgs GNpcHardScenes(TEXT("TownLife.HardScenes"), TEXT("Scenes dures, pour ce joueur : montre, suggere ou masque."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld*)
		{
			if (Args.Num() > 0) { TownInterior::SetHardScenes(Args[0].StartsWith(TEXT("mas")) ? EHardScenes::Hidden : Args[0].StartsWith(TEXT("sug")) ? EHardScenes::Suggested : EHardScenes::Shown); }
			static const TCHAR* Names[] = { TEXT("masque"), TEXT("suggere"), TEXT("montre") };
			UE_LOG(LogVoxelAI, Display, TEXT("SCENES DURES | %s"), Names[(int32)TownInterior::GetHardScenes()]);
		}));
}
