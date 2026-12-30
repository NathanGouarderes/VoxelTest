# Cours — phase 9D : l'intérieur des bâtiments, le cachot

## 1. Le modèle mental, avec un exemple suivi

Tu passes la porte de la taverne à 20 h.

1. **Serveur : qui.** `InteriorView::CollectInside` lit la simulation et donne la liste de ceux qui sont là, **triée par numéro**, avec une posture.
2. **Serveur : à qui le dire.** `ANpcInsideActor` n'existe que chez toi. Un bâtiment à plus de 60 m n'y est pas. Un client triché ne peut pas le lire : l'information n'est jamais partie.
3. **Partout : où.** `TownInterior::BuildRoom` cherche les places dans le **plan** du bâtiment, le même sur chaque machine. La personne numéro *i* prend la place *i*.
   On n'envoie donc aucune position.
4. **Écran : qui mérite d'être dessiné.** Ta pièce d'abord, puis les voisines qui se **voient** (un rayon par image). 40 personnages au plus, puis des silhouettes.
5. **Posture.** Assis, le bassin descend et une cinématique inverse garde les pieds au sol. Couché, tout le corps bascule.

## 2. Trouver une place sans la dessiner à la main

`FindSpots` est pure : on lui donne une fonction « cette case est-elle pleine ? ». Elle demande un sol, 2 m d'air, 60 cm de large, et des murs sur trois côtés. Puis elle prend la place la
plus centrale, et chaque fois **la plus loin de toutes les autres**. La pièce se remplit partout, sans hasard.

Le plan ne connaît pas les trous des joueurs. Chaque place est donc vérifiée une fois avec le vrai sol, et recalculée quand un trou touche le bâtiment.

## 3. Le voleur debout

La simulation sait que quelqu'un vole ici. L'écran, lui, montre une personne debout, rien de plus. Ajouter une posture « vole » aurait dit la vérité au joueur, et à tout client triché.

## 4. Les scènes dures

Chaque joueur choisit : `TownLife.HardScenes montre`, `suggere` ou `masque`. Le réglage est chez lui, il ne change ni la simulation ni ce que voient les autres.

| Niveau | Interrogatoire, pilori, exécution | Prisonnier |
|---|---|---|
| montré | visible, sans détail | visible |
| suggéré | une porte fermée et une ligne de texte | visible, après |
| masqué | une ligne de texte | une ligne de texte |

Des adultes seulement, dans la scène comme parmi ceux qui regardent. Une exécution n'est jamais jouée : on voit un corps **sous un drap** et des gens autour.
**Avant une vente :** ces scènes pèsent sur la classification d'âge, et certaines boutiques demandent de les décrire précisément.

## 5. Le corps voxel

`TownLife.VoxelWounds 1` montre un blessé avec un vrai corps voxel. Mesuré en phase 4 : 25 à 70 ms par image pour **un** corps. Éteint par défaut, un seul à la fois. Le bandage de tissu
donne la même information pour presque rien.

## 6. Choix écartés

- **Une pièce décorée à la main par type de bâtiment.** Le générateur a des dizaines de plans : la première modification les aurait cassées.
- **Dessiner tout ce qui est à moins de 50 m.** Un village entier derrière des murs opaques.
- **Envoyer les positions.** Le plan est déjà partout : la liste triée suffit.

## 7. Un écart avec la simulation

Dans la simulation, une exécution a lieu au changement de jour. L'écran montre la foule et le corps couvert vers midi, ce jour-là.

## 8. Trois défauts que seules les images ont montrés

Tous les tests passaient. Les captures ont pourtant montré :

- **la prison dans la rivière** : le plan du village connaît les rues et les maisons, pas les cours d'eau. `FindSite` reçoit maintenant la liste des lits à éviter ;
- **pas de taverne** : un petit village n'a pas de bâtiment de ce type. On boit alors dans la maison libre la plus proche ;
- **un enfant enfoncé dans son tabouret** : la hauteur du siège dépend maintenant de la taille de la personne.

Un test vérifie ce que l'on a pensé à vérifier. Une image montre le reste.

## 9. Chaque fichier, sa raison, son diff

### `Source/VoxelAIModule/Private/NpcInside.cpp` (nouveau fichier)

Relier les lieux aux bâtiments, choisir ce que chaque joueur reçoit, les commandes.

```diff
--- avant
+++ apres
@@ -0,0 +1,445 @@
+#include "NpcInside.h"
+
+#include "ChunckManager.h"
+#include "NpcFieldViewActor.h"
+#include "NpcLandSubsystem.h"
+#include "VoxelAIModule.h"
+#include "Components/UVoxelBodyComponent.h"
+#include "Components/SkeletalMeshComponent.h"
+#include "Engine/Engine.h"
+#include "Engine/GameViewportClient.h"
+#include "Engine/World.h"
+#include "GameFramework/Pawn.h"
+#include "GameFramework/PlayerController.h"
+#include "HAL/IConsoleManager.h"
+#include "HAL/PlatformTime.h"
+#include "Net/UnrealNetwork.h"
+#include "Settlement/FSettlementPlan.h"
+#include "Sim/SimDailyLife.h"
+#include "Sim/SimJustice.h"
+#include "Sim/SimOutlaw.h"
+#include "Sim/SimWorld.h"
+#include "TownLife/TownCrowd.h"
+#include "TownLife/TownFighter.h"
+#include "TownLife/TownLifeSubsystem.h"
+#include "Widgets/Layout/SBox.h"
+#include "Widgets/Text/STextBlock.h"
+
+namespace
+{
+	// Noms prefixes "NpcIns" : uniques dans le build unity.
+	constexpr double NpcInsPeriod = 0.5;
+	constexpr int32  NpcInsMaxRooms = 24;
+
+	TAutoConsoleVariable<int32> CVarVoxelWounds(TEXT("TownLife.VoxelWounds"), 0,
+		TEXT("1 : le blesse le plus proche est montre avec un corps voxel (ATownFighter). Un seul a la fois. Mesure : 25 a 70 ms par image."));
+
+	bool NpcInsFits(EBuildingType T, ELocationKind Kind, FName Place)
+	{
+		if (Kind == ELocationKind::House) { return T == EBuildingType::House || T == EBuildingType::Farm; }
+		if (Place == TEXT("Tavern")) { return T == EBuildingType::Tavern; }
+		if (Place == TEXT("Market")) { return T == EBuildingType::MarketHall; }
+		if (Place == TEXT("Mill")) { return T == EBuildingType::Mill; }
+		if (Place == TEXT("Forge")) { return T == EBuildingType::Workshop; }
+		return false;                                            // champ, mine, coupe de bois, camp : dehors
+	}
+}
+
+// =====================================================================
+//  L'acteur d'un joueur
+// =====================================================================
+ANpcInsideActor::ANpcInsideActor()
+{
+	PrimaryActorTick.bCanEverTick = false;
+	bReplicates = true;
+	bOnlyRelevantToOwner = true;
+	SetNetUpdateFrequency(2.f);
+	SetCanBeDamaged(false);
+	SetActorEnableCollision(false);
+	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Racine"));
+}
+
+bool ANpcInsideActor::IsNetRelevantFor(const AActor* RealViewer, const AActor* ViewTarget, const FVector& SrcLocation) const
+{
+	return RealViewer && RealViewer == GetOwner();
+}
+
+void ANpcInsideActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
+{
+	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
+	DOREPLIFETIME_CONDITION(ANpcInsideActor, Rooms, COND_OwnerOnly);
+}
+
+void ANpcInsideActor::SetRooms(const TArray<FTownRoomView>& In)
+{
+	Rooms.SetNum(In.Num());
+	for (int32 i = 0; i < In.Num(); ++i)
+	{
+		FNpcRoomRep& R = Rooms[i];
+		R.Building = In[i].BuildingId;
+		R.Kind = In[i].Kind;
+		R.Type = In[i].Type;
+		R.People.SetNum(In[i].People.Num());
+		for (int32 k = 0; k < In[i].People.Num(); ++k)
+		{
+			const FSimInsideView& V = In[i].People[k];
+			FNpcInsideRep& P = R.People[k];
+			P.Npc = V.Npc; P.Look = V.Look; P.HeightCm = V.HeightCm; P.Sex = V.Sex; P.Posture = V.Posture; P.Wounds = V.Wounds; P.Weak = V.Weak;
+		}
+	}
+	const APlayerController* PC = Cast<APlayerController>(GetOwner());
+	if (PC && PC->IsLocalController()) { Publish(); }
+}
+
+void ANpcInsideActor::OnRep_Rooms() { Publish(); }
+
+void ANpcInsideActor::Publish()
+{
+	UTownLifeSubsystem* Town = UTownLifeSubsystem::Get(GetWorld());
+	if (!Town) { return; }
+	TArray<FTownRoomView> Out;
+	for (const FNpcRoomRep& R : Rooms)
+	{
+		FTownRoomView& V = Out.AddDefaulted_GetRef();
+		V.BuildingId = R.Building;
+		V.Kind = R.Kind;
+		V.Type = R.Type;
+		for (const FNpcInsideRep& P : R.People)
+		{
+			FSimInsideView& X = V.People.AddDefaulted_GetRef();
+			X.Npc = P.Npc; X.Look = P.Look; X.HeightCm = FMath::Clamp<uint16>(P.HeightCm, 50, 230); X.Sex = P.Sex; X.Posture = P.Posture; X.Wounds = P.Wounds; X.Weak = P.Weak;
+		}
+	}
+	Town->SetSimRooms(Out);
+}
+
+// =====================================================================
+//  Le sous-systeme
+// =====================================================================
+UNpcInsideSubsystem* UNpcInsideSubsystem::Get(const UWorld* World) { return World ? World->GetSubsystem<UNpcInsideSubsystem>() : nullptr; }
+bool UNpcInsideSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const { return WorldType == EWorldType::Game || WorldType == EWorldType::PIE; }
+TStatId UNpcInsideSubsystem::GetStatId() const { RETURN_QUICK_DECLARE_CYCLE_STAT(UNpcInsideSubsystem, STATGROUP_Tickables); }
+
+void UNpcInsideSubsystem::Deinitialize()
+{
+	HiddenText.Reset();
+	Super::Deinitialize();
+}
+
+void UNpcInsideSubsystem::Tick(float DeltaTime)
+{
+	Super::Tick(DeltaTime);
+	UWorld* World = GetWorld();
+	const double Now = FPlatformTime::Seconds();
+	if (!World || Now < NextTick) { return; }
+	NextTick = Now + NpcInsPeriod;
+	if (World->GetNetMode() != NM_Client)
+	{
+		UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(World);
+		if (Land && Land->IsReady()) { TickServer(*Land); WorstMs = FMath::Max(WorstMs, (FPlatformTime::Seconds() - Now) * 1000.0); }
+	}
+	if (World->GetNetMode() != NM_DedicatedServer) { TickScreen(); }
+}
+
+void UNpcInsideSubsystem::MapBuildings(UNpcLandSubsystem& Land)
+{
+	const FSimWorld& Village = *Land.GetVillage();
+	const AChunckManager* M = Land.GetManager();
+	const ANpcFieldViewActor* Fields = Land.GetFieldActor();
+	if (!M || !M->SettlementPlan.IsValid() || !Fields) { return; }
+	const FSettlementPlan& Plan = *M->SettlementPlan;
+	if (BuiltFor == &Plan && BuiltPlaces == Village.Locations.Num()) { return; }
+	BuiltFor = &Plan;
+	BuiltPlaces = Village.Locations.Num();
+	Buildings.Reset();
+	const double Vox = FMath::Max(1.0, (double)M->VoxelSize);
+	TSet<int32> Taken;
+	for (int32 Pass = 0; Pass < 2; ++Pass)                       // les maisons d'abord : elles sont exactement a leur place
+	{
+		for (const FSimLocation& L : Village.Locations)
+		{
+			if ((L.Kind == ELocationKind::House) != (Pass == 0)) { continue; }
+			int32 Best = INDEX_NONE;
+			double BestCm = Pass == 0 ? 300.0 : 1.0e9;
+			const FVector2D At(L.PositionMeters.X * 100.0, L.PositionMeters.Y * 100.0);
+			for (const FBuildingDesc& B : Plan.Buildings)
+			{
+				if (B.SettlementId != Fields->GetSiteId() || !NpcInsFits(B.Type, L.Kind, L.PlaceType) || Taken.Contains(B.Id)) { continue; }
+				const double D = FVector2D::Distance(FVector2D(BuildingCenterXY(B)) * Vox, At);
+				if (D < BestCm) { BestCm = D; Best = B.Id; }
+			}
+			// Un petit village n'a pas de batiment de ce type : on boit, ou l'on forge, dans la maison libre la plus proche.
+			if (Best == INDEX_NONE && Pass == 1 && (L.PlaceType == TEXT("Tavern") || L.PlaceType == TEXT("Forge")))
+			{
+				for (const FBuildingDesc& B : Plan.Buildings)
+				{
+					if (B.SettlementId != Fields->GetSiteId() || Taken.Contains(B.Id) || !(B.Type == EBuildingType::House || B.Type == EBuildingType::Farm || B.Type == EBuildingType::Workshop)) { continue; }
+					const double D = FVector2D::Distance(FVector2D(BuildingCenterXY(B)) * Vox, At);
+					if (D < BestCm) { BestCm = D; Best = B.Id; }
+				}
+			}
+			if (Best != INDEX_NONE) { Buildings.Add(L.Id.Value, Best); Taken.Add(Best); }
+		}
+	}
+	UE_LOG(LogVoxelAI, Display, TEXT("INTERIEURS | %d lieux simules dans un batiment du plan, sur %d"), Buildings.Num(), Village.Locations.Num());
+}
+
+int32 UNpcInsideSubsystem::BuildingOf(FLocationId Place) const
+{
+	const int32* B = Buildings.Find(Place.Value);
+	return B ? *B : INDEX_NONE;
+}
+
+bool UNpcInsideSubsystem::SpotOf(UNpcLandSubsystem& Land, FNpcId Npc, FVector& OutFeetCm) const
+{
+	const FSimWorld& Village = *Land.GetVillage();
+	const FNpcRecord* R = Village.FindNpc(Npc);
+	UTownLifeSubsystem* Town = UTownLifeSubsystem::Get(GetWorld());
+	const int32 B = R ? BuildingOf(R->State.Activity.Location) : INDEX_NONE;
+	const FTownRoom* Room = Town && B != INDEX_NONE ? Town->GetRoom(B) : nullptr;
+	if (!Room) { return false; }
+	TArray<FSimInsideView> People;
+	InteriorView::CollectInside(Village, R->State.Activity.Location, People);
+	const int32 Rank = People.IndexOfByPredicate([Npc](const FSimInsideView& V) { return V.Npc == Npc.Value; });
+	if (!Room->Spots.IsValidIndex(Rank) || People[Rank].Posture == (uint8)EInsidePosture::Sleep) { return false; }
+	OutFeetCm = Room->Spots[Rank].Cm;
+	return true;
+}
+
+void UNpcInsideSubsystem::TickServer(UNpcLandSubsystem& Land)
+{
+	const FSimWorld& Village = *Land.GetVillage();
+	UTownLifeSubsystem* Town = UTownLifeSubsystem::Get(GetWorld());
+	const AChunckManager* M = Land.GetManager();
+	const ANpcFieldViewActor* Fields = Land.GetFieldActor();
+	if (!Town || !Town->GetPlan() || !M || !M->SettlementPlan.IsValid() || !Fields) { return; }
+	MapBuildings(Land);
+	const FSettlementPlan& Plan = *M->SettlementPlan;
+	const double Vox = FMath::Max(1.0, (double)M->VoxelSize);
+	const TownPrison::FSite& Prison = Town->GetPrison(Fields->GetSiteId());
+
+	TArray<FViewer> Old = MoveTemp(Viewers);
+	Viewers.Reset();
+	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
+	{
+		APlayerController* PC = It->Get();
+		const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
+		if (!Pawn) { continue; }
+		FViewer V;
+		V.PC = PC;
+		if (const FViewer* K = Old.FindByPredicate([PC](const FViewer& X) { return X.PC == PC; })) { V = *K; }
+		if (!V.Actor.IsValid())
+		{
+			FActorSpawnParameters Params;
+			Params.Owner = PC;
+			Params.ObjectFlags |= RF_Transient;
+			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
+			V.Actor = GetWorld()->SpawnActor<ANpcInsideActor>(ANpcInsideActor::StaticClass(), FTransform::Identity, Params);
+		}
+		if (!V.Actor.IsValid()) { continue; }
+
+		// La position du personnage, jamais celle qu'un client annonce pour sa camera.
+		const FVector Eye = Pawn->GetPawnViewLocation();
+		struct FNear { uint32 Place; int32 Building; uint8 Type; double Dist; };
+		TArray<FNear> Near;
+		for (const TPair<uint32, int32>& P : Buildings)
+		{
+			const int32 At = Plan.FindBuildingIndex(P.Value);
+			if (At == INDEX_NONE) { continue; }
+			const FBuildingDesc& B = Plan.Buildings[At];
+			const double Reach = 0.5 * FVector2D(B.SizeXY).Size() * Vox;
+			const double D = FMath::Max(0.0, FVector2D::Distance(FVector2D(BuildingCenterXY(B)) * Vox, FVector2D(Eye)) - Reach);
+			if (D <= TownInterior::SendCm) { Near.Add({ P.Key, P.Value, (uint8)B.Type, D }); }
+		}
+		Near.Sort([](const FNear& A, const FNear& B) { return A.Dist != B.Dist ? A.Dist < B.Dist : A.Building < B.Building; });
+		TArray<FTownRoomView> Rooms;
+		if (Prison.bFound && FVector2D::Distance(FVector2D(Prison.Cm), FVector2D(Eye)) <= TownInterior::SendCm)
+		{
+			FTownRoomView& R = Rooms.AddDefaulted_GetRef();
+			R.Kind = 1;
+			R.BuildingId = -1;
+			InteriorView::CollectPrison(Village, R.People);
+		}
+		for (const FNear& N : Near)
+		{
+			if (Rooms.Num() >= NpcInsMaxRooms) { break; }
+			FTownRoomView R;
+			R.BuildingId = N.Building;
+			R.Type = N.Type;
+			InteriorView::CollectInside(Village, FLocationId{ N.Place }, R.People);
+			if (R.People.Num() > 0) { Rooms.Add(MoveTemp(R)); }
+		}
+		if (Viewers.Num() == 0) { TickWounded(Rooms); }
+		if (Wounded.IsValid()) { for (FTownRoomView& R : Rooms) { for (FSimInsideView& P : R.People) { if (P.Npc == WoundedNpc) { P.Npc = 0; } } } }
+		V.Actor->SetRooms(Rooms);
+		Viewers.Add(V);
+	}
+	for (const FViewer& X : Old) { if (!X.PC.IsValid() && X.Actor.IsValid()) { X.Actor->Destroy(); } }
+}
+
+void UNpcInsideSubsystem::TickWounded(const TArray<FTownRoomView>& Rooms)
+{
+	UTownLifeSubsystem* Town = UTownLifeSubsystem::Get(GetWorld());
+	const FSimInsideView* Best = nullptr;
+	FVector Feet = FVector::ZeroVector;
+	float Yaw = 0.f;
+	if (CVarVoxelWounds.GetValueOnGameThread() == 1)
+	{
+		for (const FTownRoomView& R : Rooms)
+		{
+			const FTownRoom* Room = R.Kind == 0 ? Town->GetRoom(R.BuildingId) : nullptr;
+			for (int32 i = 0; Room && !Best && i < R.People.Num() && i < Room->Spots.Num(); ++i)
+			{
+				bool bStrong = false;
+				for (int32 p = 0; p < 4; ++p) { bStrong |= InteriorView::WoundAt(R.People[i].Wounds, p) >= 2; }
+				if (bStrong) { Best = &R.People[i]; Feet = Room->Spots[i].Cm; Yaw = Room->Spots[i].Yaw; }
+			}
+		}
+	}
+	if (Wounded.IsValid() && (!Best || Best->Npc != WoundedNpc)) { Wounded->Destroy(); Wounded.Reset(); }
+	if (!Best) { WoundedNpc = 0; return; }
+	const double Now = FPlatformTime::Seconds();
+	if (!Wounded.IsValid())
+	{
+		FTownResident Who;
+		Who.Seed = Best->Look;
+		Who.bFemale = Best->Sex == (uint8)ENpcSex::Female;
+		Who.HeightCm = (uint8)FMath::Min<int32>(Best->HeightCm, 220);
+		Who.Trade = ETownTrade::Peasant;
+		const FTransform At(FRotator(0.f, Yaw, 0.f), Feet + FVector(0.0, 0.0, 0.5 * Who.HeightCm));
+		ATownFighter* F = GetWorld()->SpawnActorDeferred<ATownFighter>(ATownFighter::StaticClass(), At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
+		if (!F) { return; }
+		F->InitResident(Who);
+		F->FinishSpawning(At);
+		Wounded = F;
+		WoundedNpc = Best->Npc;
+		WoundedMask = Best->Wounds;
+		WoundedAt = Now;
+		bCarved = false;
+		return;
+	}
+	if (bCarved || Now - WoundedAt < 1.0) { return; }            // le temps que ses os soient poses
+	bCarved = true;
+	static const FName Bones[4] = { "head", "spine_03", "lowerarm_l", "calf_l" };
+	UVoxelBodyComponent* Body = Wounded->GetVoxelBody();
+	for (int32 p = 0; Body && p < 4; ++p)
+	{
+		const int32 S = InteriorView::WoundAt(WoundedMask, p);
+		if (S < 1) { continue; }
+		const FVector Bone = Wounded->GetMesh()->GetSocketLocation(Bones[p]), Fwd = Wounded->GetActorForwardVector();
+		int32 Energy = S == 1 ? 2000 : S == 2 ? 60000 : 200000;    // la table des coups, a l'envers
+		FVoxelBodyEditEntry Entry;
+		Body->BeginStrikeEntry(Entry, 4.f, 5000, Energy);
+		bool bBlocked = false;
+		if (Body->DecideStrikeSegment(Bone + Fwd * 30.f, Bone, 4.f, 0, Entry) > 0) { Body->SubmitStrike(Entry, Energy, bBlocked); }
+	}
+}
+
+// Masque ou suggere : une ligne de texte dit ce qui se passe, sans le montrer.
+void UNpcInsideSubsystem::TickScreen()
+{
+	const UTownLifeSubsystem* Town = UTownLifeSubsystem::Get(GetWorld());
+	const EHardScenes Level = TownInterior::GetHardScenes();
+	FString Text;
+	if (Town && Level != EHardScenes::Shown)
+	{
+		for (const FTownRoomView& R : Town->GetSimRooms())
+		{
+			if (R.Kind != 1) { continue; }
+			auto Has = [&R](EInsidePosture P) { return R.People.ContainsByPredicate([P](const FSimInsideView& V) { return V.Posture == (uint8)P; }); };
+			if (Has(EInsidePosture::Covered)) { Text = TEXT("La justice du seigneur est passée ce matin. Le village se tait."); }
+			else if (Has(EInsidePosture::Questioned)) { Text = TEXT("Derrière la porte fermée, le prévôt interroge quelqu'un."); }
+			else if (Has(EInsidePosture::Pillory)) { Text = TEXT("Quelqu'un est exposé au pilori."); }
+			else if (Level == EHardScenes::Hidden && Has(EInsidePosture::Held)) { Text = TEXT("Il y a quelqu'un au cachot."); }
+		}
+	}
+	if (!HiddenText.IsValid())
+	{
+		UGameViewportClient* Viewport = Text.IsEmpty() ? nullptr : GetWorld()->GetGameViewport();
+		if (!Viewport) { return; }
+		HiddenText = SNew(STextBlock).Margin(FMargin(0.f, 0.f, 0.f, 90.f)).Justification(ETextJustify::Center).ShadowOffset(FVector2D(1.0, 1.0));
+		Viewport->AddViewportWidgetContent(SNew(SBox).HAlign(HAlign_Center).VAlign(VAlign_Bottom).Visibility(EVisibility::HitTestInvisible)[HiddenText.ToSharedRef()], 4);
+	}
+	HiddenText->SetText(FText::FromString(Text));
+}
+
+FString UNpcInsideSubsystem::Describe() const
+{
+	const UTownLifeSubsystem* Town = UTownLifeSubsystem::Get(GetWorld());
+	FString Out = Town && Town->GetCrowd() ? Town->GetCrowd()->DescribeInside() : FString(TEXT("INTERIEURS | rien a l'ecran"));
+	Out += FString::Printf(TEXT("\n  %d lieux relies a un batiment, %d joueurs, serveur %.3f ms au pire, niveau %d"), Buildings.Num(), Viewers.Num(), WorstMs, (int32)TownInterior::GetHardScenes());
+	if (Town)
+	{
+		for (const FTownRoomView& R : Town->GetSimRooms())
+		{
+			Out += FString::Printf(TEXT("\n  %s %d :"), R.Kind == 1 ? TEXT("prevot") : TEXT("batiment"), R.BuildingId);
+			for (const FSimInsideView& P : R.People) { Out += FString::Printf(TEXT(" %u %s ;"), P.Npc, InteriorView::PostureName((EInsidePosture)P.Posture)); }
+		}
+	}
+	return Out;
+}
+
+bool UNpcInsideSubsystem::GoTo(const FString& What)
+{
+	UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(GetWorld());
+	UTownLifeSubsystem* Town = UTownLifeSubsystem::Get(GetWorld());
+	APlayerController* PC = GetWorld()->GetFirstPlayerController();
+	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
+	if (!Land || !Land->IsReady() || !Town || !Pawn || GetWorld()->GetNetMode() == NM_Client || Buildings.Num() == 0 || !Land->GetFieldActor()) { return false; }
+	const FSimWorld& Village = *Land->GetVillage();
+	FVector At, Look;
+	if (What.StartsWith(TEXT("prev")))
+	{
+		const TownPrison::FSite& P = Town->GetPrison(Land->GetFieldActor()->GetSiteId());
+		if (!P.bFound) { return false; }
+		float Z = 0.f;
+		const AChunckManager* M = Land->GetManager();
+		const double Ground = M && M->FindVoxelGroundZ(FVector(P.Cm.X, P.Cm.Y, Pawn->GetActorLocation().Z), 4000, 4000, Z) ? (double)Z : Pawn->GetActorLocation().Z;
+		Look = FVector(P.Cm.X, P.Cm.Y, Ground + 100.0);
+		At = Look + FVector(250.0, 900.0, 60.0);
+	}
+	else
+	{
+		FLocationId Place = What.StartsWith(TEXT("tav")) ? Village.RelaxLocation : FLocationId();
+		int32 Most = 0;
+		if (!Place.IsValid()) { for (const FSimLocation& L : Village.Locations) { TArray<FSimInsideView> In; if (L.Kind == ELocationKind::House) { InteriorView::CollectInside(Village, L.Id, In); } if (In.Num() > Most) { Most = In.Num(); Place = L.Id; } } }
+		const FTownRoom* Room = Town->GetRoom(BuildingOf(Place));
+		if (!Room || Room->Spots.Num() < 2)                          // en calcul : recommencer
+		{
+			UE_LOG(LogVoxelAI, Display, TEXT("INTERIEURS | lieu %d, batiment %d, %d places"), (int32)Place.Value, BuildingOf(Place), Room ? Room->Spots.Num() : -1);
+			return false;
+		}
+		At = Room->Spots.Last().Cm + FVector(0.0, 0.0, 100.0);
+		Look = Room->Spots[0].Cm + FVector(0.0, 0.0, 100.0);
+	}
+	Pawn->SetActorLocation(At, false, nullptr, ETeleportType::TeleportPhysics);
+	PC->SetControlRotation((Look - At).Rotation());
+	return true;
+}
+
+namespace
+{
+	FAutoConsoleCommandWithWorldAndArgs GNpcInteriors(TEXT("VoxelAI.Interiors"), TEXT("Interieurs affiches et temps. « aller taverne|prevot|maison », « cachot n »."),
+		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
+		{
+			UNpcInsideSubsystem* Inside = UNpcInsideSubsystem::Get(World);
+			UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(World);
+			if (!Inside) { return; }
+			if (Args.Num() > 1 && Args[0] == TEXT("aller")) { UE_LOG(LogVoxelAI, Display, TEXT("INTERIEURS | aller %s : %s"), *Args[1], Inside->GoTo(Args[1]) ? TEXT("fait") : TEXT("pas encore possible")); return; }
+			if (Args.Num() > 1 && Args[0] == TEXT("cachot") && Land && Land->IsReady())
+			{
+				FSimWorld& V = *Land->GetVillage();
+				int32 Left = FMath::Clamp(FCString::Atoi(*Args[1]), 1, 8);
+				for (const FNpcRecord& R : V.Population) { if (Left > 0 && IsSimulatedNpc(R) && R.GetAgeYears(V.Now) >= 20 && !FindHeld(V, R.Identity.Id)) { HoldNpc(V, R.Identity.Id, Left == 1 ? ESentence::Pillory : ESentence::Jail, 30, 0); --Left; } }
+			}
+			UE_LOG(LogVoxelAI, Display, TEXT("%s"), *Inside->Describe());
+		}));
+
+	FAutoConsoleCommandWithWorldAndArgs GNpcHardScenes(TEXT("TownLife.HardScenes"), TEXT("Scenes dures, pour ce joueur : montre, suggere ou masque."),
+		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld*)
+		{
+			if (Args.Num() > 0) { TownInterior::SetHardScenes(Args[0].StartsWith(TEXT("mas")) ? EHardScenes::Hidden : Args[0].StartsWith(TEXT("sug")) ? EHardScenes::Suggested : EHardScenes::Shown); }
+			static const TCHAR* Names[] = { TEXT("masque"), TEXT("suggere"), TEXT("montre") };
+			UE_LOG(LogVoxelAI, Display, TEXT("SCENES DURES | %s"), Names[(int32)TownInterior::GetHardScenes()]);
+		}));
+}
```

### `Source/VoxelAIModule/Private/Talk/NpcTalkSubsystem.cpp` (modifié)

Une conversation peut avoir lieu dedans, chacun à sa place.

```diff
--- avant
+++ apres
@@ -1,3 +1,4 @@
 #include "Talk/NpcTalkSubsystem.h"
+#include "NpcInside.h"
 #include "Talk/DialogueWriter.h"
 #include "Talk/LlamaServer.h"
@@ -345,5 +346,21 @@
 			if (Worker[w] != INDEX_NONE && !ATownCrowdActor::GetSimWorkerPose(FieldView, Worker[w], GameSeconds, Scale, From[w], Yaw)) { Worker[w] = INDEX_NONE; }
 		}
-		if (Worker[0] == INDEX_NONE || Worker[1] == INDEX_NONE) { OutWhy = TEXT("a l'interieur"); return false; }    // [D] on ne voit pas dans les maisons
+		if (Worker[0] == INDEX_NONE || Worker[1] == INDEX_NONE)
+		{
+			// Phase 9D : sous le meme toit, chacun a sa place. Ils se parlent de la ; un mur empeche toujours d'entendre.
+			const UNpcInsideSubsystem* Inside = UNpcInsideSubsystem::Get(GetWorld());
+			FVector Seat[2];
+			if (!Inside || R[0]->State.Activity.Location != R[1]->State.Activity.Location || !Inside->SpotOf(Land, Source.A, Seat[0]) || !Inside->SpotOf(Land, Source.B, Seat[1])) { OutWhy = TEXT("a l'interieur"); return false; }
+			for (int32 w = 0; w < 2; ++w) { V.Who[w].In = { FVector2D(Seat[w]) }; V.Who[w].Out = { FVector2D(Seat[w]) }; }
+			Talk.FloorZ = Seat[0].Z;
+			V.Meet = (FSimTime)(GameSeconds + 2.0 * Scale);
+			V.End = V.Meet + (FSimTime)V.Slot * V.Lines;
+			Talk.Voices.Init(TalkHearing::EVoice::Normal, V.Lines);
+			Live.Add(MoveTemp(Talk));
+			++Shown;
+			if (bForced && !Ready) { AskModel(Live.Last(), Live.Last().View.Who[0].In.Last()); }
+			PublishViews(Land);
+			return true;
+		}
 		const double Apart = FVector2D::Distance(From[0], From[1]);
 		if (Apart > 2.0 * NpcTalkWalkCm) { OutWhy = TEXT("trop loin l'un de l'autre"); return false; }
@@ -495,4 +512,5 @@
 		Talk.MouthLine = Line;
 		Talk.MouthZ = Manager->TerrainGenerator.ComputeHeight((float)(Spot[L.Who].X / VoxCm), (float)(Spot[L.Who].Y / VoxCm)) * VoxCm + 155.0;
+		if (Talk.FloorZ > -1.0e8) { Talk.MouthZ = Talk.FloorZ + 120.0; }     // le plancher de la maison, pas le terrain
 	}
 	const double MouthZ = Talk.MouthZ;
```

### `Source/VoxelAIModule/Public/NpcInside.h` (nouveau fichier)

L'acteur envoyé à son seul propriétaire.

```diff
--- avant
+++ apres
@@ -0,0 +1,109 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "GameFramework/Actor.h"
+#include "Subsystems/WorldSubsystem.h"
+#include "Sim/SimInteriorView.h"
+#include "TownLife/TownInterior.h"
+#include "NpcInside.generated.h"
+
+class APlayerController;
+class ATownFighter;
+class STextBlock;
+class UNpcLandSubsystem;
+
+USTRUCT()
+struct FNpcInsideRep
+{
+	GENERATED_BODY()
+
+	UPROPERTY() uint32 Npc = 0;
+	UPROPERTY() uint32 Look = 0;
+	UPROPERTY() uint16 HeightCm = 170;
+	UPROPERTY() uint8 Sex = 0;
+	UPROPERTY() uint8 Posture = 0;
+	UPROPERTY() uint8 Wounds = 0;
+	UPROPERTY() uint8 Weak = 0;
+};
+
+USTRUCT()
+struct FNpcRoomRep
+{
+	GENERATED_BODY()
+
+	UPROPERTY() int32 Building = 0;
+	UPROPERTY() uint8 Kind = 0;
+	UPROPERTY() uint8 Type = 0;
+	UPROPERTY() TArray<FNpcInsideRep> People;
+};
+
+/** PNJ, phase 9D : ce qu'UN joueur a le droit de voir dans les batiments. Il n'existe que chez lui et sur le serveur.
+ *  Un batiment a plus de 60 m n'y est pas : un client triche ne peut pas savoir qui s'y trouve. */
+UCLASS(NotPlaceable, Transient)
+class VOXELAIMODULE_API ANpcInsideActor : public AActor
+{
+	GENERATED_BODY()
+
+public:
+	ANpcInsideActor();
+	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
+	virtual bool IsNetRelevantFor(const AActor* RealViewer, const AActor* ViewTarget, const FVector& SrcLocation) const override;
+	void SetRooms(const TArray<FTownRoomView>& In);          // serveur
+
+	UPROPERTY(ReplicatedUsing = OnRep_Rooms) TArray<FNpcRoomRep> Rooms;
+
+private:
+	UFUNCTION() void OnRep_Rooms();
+	void Publish();
+};
+
+/**
+ * Qui est dans quel batiment, pour chaque joueur. PNJ, phase 9D.
+ *
+ *   VoxelAI.Interiors                 personnages affiches, temps, batiments envoyes
+ *   VoxelAI.Interiors aller taverne   (ou prevot, maison) : y emmene le premier joueur, pour regarder
+ *   VoxelAI.Interiors cachot n        enferme n adultes trente jours, pour regarder
+ *   TownLife.HardScenes montre|suggere|masque
+ *   TownLife.VoxelWounds 1            un seul blesse a la fois en corps voxel (tres cher : 25 a 70 ms par image)
+ */
+UCLASS()
+class VOXELAIMODULE_API UNpcInsideSubsystem : public UTickableWorldSubsystem
+{
+	GENERATED_BODY()
+
+public:
+	static UNpcInsideSubsystem* Get(const UWorld* World);
+	virtual void Tick(float DeltaTime) override;
+	virtual TStatId GetStatId() const override;
+	virtual void Deinitialize() override;
+
+	/** Le batiment du plan ou vit ce lieu simule. INDEX_NONE : aucun. */
+	int32 BuildingOf(FLocationId Place) const;
+	/** Serveur : la place de cet habitant, s'il est dans un batiment aux places connues. */
+	bool SpotOf(UNpcLandSubsystem& Land, FNpcId Npc, FVector& OutFeetCm) const;
+	FString Describe() const;
+	bool GoTo(const FString& What);
+
+protected:
+	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
+
+private:
+	struct FViewer { TWeakObjectPtr<APlayerController> PC; TWeakObjectPtr<ANpcInsideActor> Actor; };
+	TArray<FViewer> Viewers;
+	TMap<uint32, int32> Buildings;                          // FLocationId -> FBuildingDesc::Id
+	const void* BuiltFor = nullptr;                          // le plan de cette table
+	int32 BuiltPlaces = 0;
+	double NextTick = 0.0;
+	double WorstMs = 0.0;
+	TWeakObjectPtr<ATownFighter> Wounded;                    // TownLife.VoxelWounds
+	uint32 WoundedNpc = 0;
+	uint8 WoundedMask = 0;
+	double WoundedAt = 0.0;
+	bool bCarved = false;
+	TSharedPtr<STextBlock> HiddenText;
+
+	void MapBuildings(UNpcLandSubsystem& Land);
+	void TickServer(UNpcLandSubsystem& Land);
+	void TickWounded(const TArray<FTownRoomView>& Rooms);
+	void TickScreen();
+};
```

### `Source/VoxelAIModule/Public/Talk/NpcTalkSubsystem.h` (modifié)

La hauteur du plancher.

```diff
--- avant
+++ apres
@@ -104,4 +104,5 @@
 		int32  MouthLine = INDEX_NONE;       // la replique pour laquelle MouthZ est calcule
 		double MouthZ = 0.0;
+		double FloorZ = -1.0e9;              // a l'interieur : le plancher (phase 9D)
 	};
 
```

### `Source/VoxelAISimulationModule/Private/Sim/SimInteriorView.cpp` (nouveau fichier)

Qui est dedans, dans quelle posture. Lecture seule. Un voleur est montré debout.

```diff
--- avant
+++ apres
@@ -0,0 +1,119 @@
+#include "Sim/SimInteriorView.h"
+
+#include "Sim/SimWorld.h"
+#include "Sim/SimDailyLife.h"
+#include "Sim/SimHealth.h"
+#include "Sim/SimInjury.h"
+#include "Sim/SimJustice.h"
+#include "Sim/SimSocial.h"
+
+namespace
+{
+	int32 InsHour(const FSimWorld& World) { return (int32)((World.Now % SimTime::Day) / 3600); }
+
+	FSimInsideView InsBody(const FSimWorld& World, const FNpcRecord& R, EInsidePosture Posture)
+	{
+		FSimInsideView V;
+		V.Npc = R.Identity.Id.Value;
+		V.Look = R.Identity.AppearanceSeed;
+		const int32 Adult = R.Identity.AdultHeightCm > 0 ? R.Identity.AdultHeightCm : 170;
+		const int32 Age = R.GetAgeYears(World.Now);
+		V.HeightCm = (uint16)(Age >= 16 ? Adult : Adult * (45 + Age * 55 / 16) / 100);   // un enfant est petit
+		V.Sex = (uint8)R.Identity.Sex;
+		V.Posture = (uint8)Posture;
+		V.Wounds = InteriorView::WoundsOf(World, R.Identity.Id);
+		V.Weak = (uint8)FMath::Clamp(R.State.HungryDays * 15, 0, 100);
+		return V;
+	}
+
+	EInsidePosture InsPosture(const FSimWorld& World, const FNpcRecord& R)
+	{
+		if (IsBedridden(World, R.Identity.Id)) { return EInsidePosture::SickBed; }
+		switch (R.State.Activity.Type)
+		{
+		case ENpcActivity::Sleep:    return EInsidePosture::Sleep;
+		case ENpcActivity::Collapse: return EInsidePosture::SickBed;
+		case ENpcActivity::Eat:      return EInsidePosture::Eat;
+		case ENpcActivity::Relax:
+		case ENpcActivity::Binge:    return EInsidePosture::Drink;
+		case ENpcActivity::Work:     return EInsidePosture::Work;
+		case ENpcActivity::Care:     return EInsidePosture::Care;
+		case ENpcActivity::Idle:
+		case ENpcActivity::Visit:    return EInsidePosture::Sit;
+		default:                     return EInsidePosture::Stand;                      // y compris un voleur
+		}
+	}
+}
+
+uint8 InteriorView::WoundsOf(const FSimWorld& World, FNpcId Npc)
+{
+	int32 Worst[4] = {};
+	for (const FSimInjury& I : World.Injuries) { if (I.Npc == Npc && I.Part < 4) { Worst[I.Part] = FMath::Max<int32>(Worst[I.Part], I.Severity & 3); } }
+	return (uint8)(Worst[0] | Worst[1] << 2 | Worst[2] << 4 | Worst[3] << 6);
+}
+
+void InteriorView::CollectInside(const FSimWorld& World, FLocationId Where, TArray<FSimInsideView>& Out)
+{
+	Out.Reset();
+	if (!Where.IsValid()) { return; }
+	for (const FNpcRecord& R : World.Population)                 // Population est triee par numero : l'ordre est le meme partout
+	{
+		const FNpcActivity& A = R.State.Activity;
+		if (A.Location != Where || !IsSimulatedNpc(R) || A.Arrive > World.Now || A.Type == ENpcActivity::None) { continue; }
+		if (JusticeOn(World) && FindHeld(World, R.Identity.Id)) { continue; }          // il est chez le prevot
+		if (Out.Num() >= MaxPerRoom) { break; }
+		Out.Add(InsBody(World, R, InsPosture(World, R)));
+	}
+}
+
+void InteriorView::CollectPrison(const FSimWorld& World, TArray<FSimInsideView>& Out)
+{
+	Out.Reset();
+	if (!JusticeOn(World)) { return; }
+	const int32 Hour = InsHour(World), Today = (int32)(World.Now / SimTime::Day);
+	const bool bDay = Hour >= 8 && Hour < 18;
+	const FNpcId Provost = FindOffice(World, EOffice::Provost);
+	bool bQuestion = false, bCrowd = false;
+	auto Adult = [&World](const FNpcRecord* R) { return R && R->GetAgeYears(World.Now) >= 16; };
+	for (const FSimSentence& S : World.Sentences)
+	{
+		const FNpcRecord* R = World.FindNpc(S.Npc);
+		if (!Adult(R) || !R->State.bAlive) { continue; }
+		EInsidePosture P = Hour >= 21 || Hour < 6 ? EInsidePosture::Sleep : EInsidePosture::Held;
+		if (S.Kind == (uint8)ESentence::Pillory && bDay) { P = EInsidePosture::Pillory; bCrowd = true; }
+		const FSimCase* C = World.Cases.FindByPredicate([&S](const FSimCase& X) { return X.Accused == S.Npc && X.Stage == (uint8)ECaseStage::Pressure; });
+		if (C && !bQuestion && Hour >= 10 && Hour < 12) { P = EInsidePosture::Questioned; bQuestion = true; }   // un seul a la fois
+		FSimInsideView V = InsBody(World, *R, P);
+		V.Weak = (uint8)FMath::Clamp(V.Weak + (Today - S.SinceDay) * 2, 0, 100);      // le cachot use
+		Out.Add(V);
+	}
+	if (const FNpcRecord* R = World.FindNpc(Provost); bQuestion && Adult(R) && R->State.bAlive) { Out.Add(InsBody(World, *R, EInsidePosture::Questioner)); }
+	// Une execution a lieu au passage du jour dans la simulation : a midi, la foule est autour d'un corps couvert.
+	for (const FSimCase& C : World.Cases)
+	{
+		const FNpcRecord* R = World.FindNpc(C.Accused);
+		if (C.Verdict != (uint8)EVerdict::Guilty || C.CloseDay != Today || !Adult(R) || R->State.bAlive || Hour < 11 || Hour >= 14) { continue; }
+		FSimInsideView V = InsBody(World, *R, EInsidePosture::Covered);
+		V.Wounds = 0;
+		Out.Add(V);
+		bCrowd = true;
+	}
+	if (!bCrowd || Hour < 11 || Hour >= 14) { return; }
+	int32 Crowd = 0;
+	for (const FNpcRecord& R : World.Population)                 // ceux qui sont libres a cette heure ; jamais un enfant
+	{
+		if (Crowd >= 14 || Out.Num() >= MaxPerRoom) { break; }
+		const ENpcActivity T = R.State.Activity.Type;
+		if (!IsSimulatedNpc(R) || !Adult(&R) || (T != ENpcActivity::Idle && T != ENpcActivity::Visit && T != ENpcActivity::Relax) || FindHeld(World, R.Identity.Id) || R.Identity.Id == Provost) { continue; }
+		Out.Add(InsBody(World, R, EInsidePosture::Watch));
+		++Crowd;
+	}
+}
+
+const TCHAR* InteriorView::PostureName(EInsidePosture P)
+{
+	static const TCHAR* Names[] = { TEXT("debout"), TEXT("dort"), TEXT("assis"), TEXT("mange"), TEXT("boit"), TEXT("travaille"), TEXT("soigne"), TEXT("alite"),
+		TEXT("enferme"), TEXT("au pilori"), TEXT("interroge"), TEXT("interroge les autres"), TEXT("sous un drap"), TEXT("regarde") };
+	static_assert(UE_ARRAY_COUNT(Names) == (int32)EInsidePosture::Count);
+	return P < EInsidePosture::Count ? Names[(int32)P] : TEXT("?");
+}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimNpcSheet.cpp` (modifié)

Le casier **tel que connu**, le projet, la peine en cours. La vérité reste dans `VoxelAI.Truth`.

```diff
--- avant
+++ apres
@@ -5,4 +5,7 @@
 #include "Sim/SimUtility.h"
 #include "Sim/SimCalendar.h"
+#include "Sim/SimJustice.h"
+#include "Sim/SimOutlaw.h"
+#include "Sim/SimPlot.h"
 
 namespace
@@ -133,4 +136,21 @@
 }
 
+// Le casier TEL QUE CONNU : les affaires jugees. La verite n'est pas ici, elle est dans VoxelAI.Truth.
+static FString SheetRecord(const FSimWorld& World, FNpcId Id)
+{
+	FString Text;
+	if (const FSimPlot* P = FindPlot(World, Id)) { Text += FString::Printf(TEXT("  Projet : contre %u, etape %d, %d essais, depuis le jour %d\n"), P->Target.Value, (int32)P->Stage, P->Tries, P->StartDay); }
+	int32 Guilty = 0, Freed = 0, Open = 0;
+	for (const FSimCase& C : World.Cases)
+	{
+		if (C.Verdict == (uint8)EVerdict::Open) { Open += C.Suspects.ContainsByPredicate([Id](const FSimSuspect& S) { return S.Npc == Id; }) ? 1 : 0; }
+		else if (C.Accused == Id) { (C.Verdict == (uint8)EVerdict::Guilty ? Guilty : Freed) += 1; }
+	}
+	if (Guilty + Freed + Open > 0) { Text += FString::Printf(TEXT("  Casier connu : %d condamnations, %d relaxes, suspect dans %d affaires ouvertes\n"), Guilty, Freed, Open); }
+	if (const FSimSentence* S = FindHeld(World, Id)) { Text += FString::Printf(TEXT("  Peine en cours : %s, jusqu'au jour %d\n"), S->Kind == (uint8)ESentence::Pillory ? TEXT("pilori") : TEXT("cachot"), S->UntilDay); }
+	if (const FSimOutlaw* O = FindOutlaw(World, Id)) { Text += FString::Printf(TEXT("  Hors-la-loi depuis le jour %d%s\n"), O->SinceDay, O->bKilled ? TEXT(", pour un meurtre") : TEXT("")); }
+	return Text;
+}
+
 FString BuildNpcSheet(FSimWorld& World, FNpcId Id)
 {
@@ -167,5 +187,5 @@
 	if (HealthOn(World)) { Text += FormatHealthSheet(World, Id) + TEXT("\n"); }
 	if (TalkOn(World)) { Text += FormatTalkSheet(World, Id) + TEXT("\n"); }
-	if (ConflictOn(World)) { Text += FormatConflictSheet(World, Id) + TEXT("\n") + FormatInjurySheet(World, Id); }   // phase 9
+	if (ConflictOn(World)) { Text += FormatConflictSheet(World, Id) + TEXT("\n") + FormatInjurySheet(World, Id) + SheetRecord(World, Id); }   // phase 9
 	SheetAppendHousehold(World, *R, Text);
 	SheetAppendLand(World, *R, Text);
```

### `Source/VoxelAISimulationModule/Private/Test/SimInteriorViewTest.cpp` (nouveau fichier)

Personne à deux endroits, adultes seulement au cachot, regarder ne change rien.

```diff
--- avant
+++ apres
@@ -0,0 +1,80 @@
+#include "Misc/AutomationTest.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimDailyLife.h"
+#include "Sim/SimInjury.h"
+#include "Sim/SimInteriorView.h"
+#include "Sim/SimJustice.h"
+#include "Sim/SimOutlaw.h"
+
+#if WITH_DEV_AUTOMATION_TESTS
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimInteriorTest, "VoxelSim.Interior.WhoIsInside", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimInteriorTest::RunTest(const FString&)
+{
+	FSimWorld World;
+	FPopulationGenParams P;
+	P.WorldSeed = 1400;
+	P.TownId = 9;
+	P.Culture.Value = 1;
+	P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
+	FSimWorldConfig Config;
+	Config.Catalog = LoadDefaultSimCatalog();
+	Config.DailyLife.bUseUtility = true;
+	CreateSimWorld(World, P, FSimRules(), 60, Config);
+	EnableDailyLife(World);
+	AdvanceSimTo(World, (World.Now / SimTime::Day + 3) * SimTime::Day + 2 * 3600);
+	const uint64 Before = ComputeSimWorldFingerprint(World);
+
+	// La nuit : chacun est quelque part, une seule fois, et presque tous dorment.
+	int32 In = 0, Asleep = 0, Living = 0, Travelling = 0;
+	TSet<uint32> Seen;
+	TArray<FSimInsideView> People;
+	for (const FSimLocation& L : World.Locations)
+	{
+		InteriorView::CollectInside(World, L.Id, People);
+		uint32 Last = 0;
+		for (const FSimInsideView& V : People)
+		{
+			bool bTwice = false;
+			Seen.Add(V.Npc, &bTwice);
+			TestTrue(TEXT("une seule maison, dans l'ordre des numeros"), !bTwice && V.Npc > Last);
+			Last = V.Npc;
+			++In;
+			Asleep += V.Posture == (uint8)EInsidePosture::Sleep;
+		}
+	}
+	for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R)) { ++Living; Travelling += R.State.Activity.Arrive > World.Now; } }
+	AddInfo(FString::Printf(TEXT("a 2 h : %d vivants, %d dans un lieu dont %d endormis, %d en chemin"), Living, In, Asleep, Travelling));
+	TestTrue(TEXT("tous comptes"), In + Travelling >= Living - 2 && Asleep * 10 >= In * 8);
+
+	// Un prisonnier n'est plus chez lui ; il est au cachot. Jamais un enfant, ni parmi les prisonniers, ni parmi ceux qui regardent.
+	FNpcId Jailed, Shamed;
+	for (const FNpcRecord& R : World.Population)
+	{
+		if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 20) { continue; }
+		if (!Jailed.IsValid()) { Jailed = R.Identity.Id; } else if (!Shamed.IsValid()) { Shamed = R.Identity.Id; }
+	}
+	AddInjury(World, Jailed, EFightPart::Arm, EWoundSeverity::Strong, EFightWeapon::Knife);
+	HoldNpc(World, Jailed, ESentence::Jail, 30, 0);
+	HoldNpc(World, Shamed, ESentence::Pillory, 5, 0);
+	AdvanceSimTo(World, World.Now + 10 * 3600);                  // midi
+	InteriorView::CollectPrison(World, People);
+	int32 Held = 0, Pillory = 0, Watching = 0;
+	for (const FSimInsideView& V : People)
+	{
+		TestTrue(TEXT("adultes seulement"), World.FindNpc(FNpcId{ V.Npc })->GetAgeYears(World.Now) >= 16);
+		Held += V.Posture == (uint8)EInsidePosture::Held;
+		Pillory += V.Posture == (uint8)EInsidePosture::Pillory;
+		Watching += V.Posture == (uint8)EInsidePosture::Watch;
+		if (V.Npc == Jailed.Value) { TestEqual(TEXT("sa plaie se voit"), (int32)InteriorView::WoundAt(V.Wounds, (int32)EFightPart::Arm), 2); }
+	}
+	AddInfo(FString::Printf(TEXT("a midi : %d en cellule, %d au pilori, %d qui regardent"), Held, Pillory, Watching));
+	TestTrue(TEXT("un en cellule, un au pilori, du monde"), Held == 1 && Pillory == 1 && Watching > 0);
+	for (const FSimLocation& L : World.Locations) { InteriorView::CollectInside(World, L.Id, People); TestFalse(TEXT("pas a deux endroits"), People.ContainsByPredicate([&](const FSimInsideView& V) { return V.Npc == Jailed.Value; })); }
+	const uint64 Now = ComputeSimWorldFingerprint(World);
+	InteriorView::CollectPrison(World, People);
+	TestTrue(TEXT("regarder ne change rien"), Now == ComputeSimWorldFingerprint(World) && Before != Now);
+	return true;
+}
+
+#endif
```

### `Source/VoxelAISimulationModule/Public/Sim/SimInteriorView.h` (nouveau fichier)

La vue, 16 octets par personne à peu près.

```diff
--- avant
+++ apres
@@ -0,0 +1,50 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "Npc/NpcRecord.h"
+
+struct FSimWorld;
+
+// =====================================================================
+//  PNJ, phase 9D : qui est dans ce batiment, et dans quelle posture.
+//
+//  Lecture seule : rien n'est sauvegarde, rien ne change dans la simulation. Le serveur appelle CollectInside pour les SEULS
+//  batiments proches d'un joueur, et n'envoie le resultat qu'a lui.
+//  Un voleur est montre debout, comme un visiteur : la vue ne dit jamais qu'il vole.
+// =====================================================================
+enum class EInsidePosture : uint8
+{
+	Stand = 0, Sleep, Sit, Eat, Drink, Work, Care, SickBed,
+	Held,          // en cellule : assis, abattu
+	Pillory,       // expose sur la place
+	Questioned,    // dans la salle d'interrogatoire
+	Questioner,    // le prevot, en face
+	Covered,       // un corps sous un drap, sur l'estrade
+	Watch,         // dans la foule qui regarde (adultes seulement)
+	Count
+};
+
+struct FSimInsideView
+{
+	uint32 Npc = 0;
+	uint32 Look = 0;               // FNpcIdentity::AppearanceSeed
+	uint16 HeightCm = 170;
+	uint8  Sex = 0;
+	uint8  Posture = 0;            // EInsidePosture
+	uint8  Wounds = 0;             // 2 bits par partie du corps (EFightPart) : la gravite la plus forte
+	uint8  Weak = 0;               // 0..100 : affaibli par le cachot, la faim ou la maladie
+	bool operator==(const FSimInsideView& O) const { return Npc == O.Npc && Look == O.Look && HeightCm == O.HeightCm && Sex == O.Sex && Posture == O.Posture && Wounds == O.Wounds && Weak == O.Weak; }
+};
+
+namespace InteriorView
+{
+	constexpr int32 MaxPerRoom = 40;
+
+	/** Ceux qui sont ARRIVES a ce lieu, par numero croissant : le rang donne la place. Les enfermes n'y sont pas. */
+	VOXELAISIMULATIONMODULE_API void CollectInside(const FSimWorld& World, FLocationId Where, TArray<FSimInsideView>& Out);
+	/** Le batiment du prevot : cellules, interrogatoire, pilori, estrade. Adultes seulement. */
+	VOXELAISIMULATIONMODULE_API void CollectPrison(const FSimWorld& World, TArray<FSimInsideView>& Out);
+	VOXELAISIMULATIONMODULE_API uint8 WoundsOf(const FSimWorld& World, FNpcId Npc);
+	inline uint8 WoundAt(uint8 Wounds, int32 Part) { return (Wounds >> (2 * Part)) & 3; }
+	VOXELAISIMULATIONMODULE_API const TCHAR* PostureName(EInsidePosture P);
+}
```

### `Source/VoxelTownLifeModule/Private/Test/TownInteriorTest.cpp` (nouveau fichier)

Personne dans un mur, et les trois niveaux de scènes.

```diff
--- avant
+++ apres
@@ -0,0 +1,66 @@
+#include "Misc/AutomationTest.h"
+#include "TownLife/TownInterior.h"
+
+#if WITH_DEV_AUTOMATION_TESTS
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTownInteriorTest, "TownLife.Interior.NobodyInAWall", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FTownInteriorTest::RunTest(const FString&)
+{
+	using namespace TownInterior;
+	// Une piece de 6 x 5 m, des murs de 30 cm, une porte, un pilier au milieu ; cases de 10 cm.
+	auto Solid = [](int32 X, int32 Y, int32 Z)
+	{
+		if (X < 0 || Y < 0 || X >= 60 || Y >= 50) { return -1; }
+		if (Z == 7) { return 1; }                                  // le sol
+		const bool bWall = X < 3 || Y < 3 || X >= 57 || Y >= 47;
+		if (bWall && !(Y < 3 && X >= 25 && X < 35 && Z < 28)) { return 1; }
+		return X >= 28 && X < 32 && Y >= 23 && Y < 27 ? 1 : 0;
+	};
+	TArray<FRawSpot> A, B;
+	FindSpots(FIntPoint(0, 0), FIntPoint(60, 50), 7, 10, Solid, A);
+	FindSpots(FIntPoint(0, 0), FIntPoint(60, 50), 7, 10, Solid, B);
+	int32 Lie = 0;
+	for (int32 i = 0; i < A.Num(); ++i)
+	{
+		const FIntVector V = A[i].Vox;
+		Lie += A[i].bLieX || A[i].bLieY;
+		TestTrue(TEXT("sol plein, 2 m d'air"), Solid(V.X, V.Y, 7) == 1 && V.Z == 8);
+		for (int32 z = 8; z <= 27; ++z) { for (int32 d = -3; d <= 3; ++d) { if (Solid(V.X + d, V.Y, z) != 0 || Solid(V.X, V.Y + d, z) != 0) { AddError(TEXT("dans un mur")); } } }
+		for (int32 k = 0; k < i; ++k) { TestTrue(TEXT("80 cm entre deux"), FMath::Square(V.X - A[k].Vox.X) + FMath::Square(V.Y - A[k].Vox.Y) >= 64); }
+		TestTrue(TEXT("toujours le meme ordre"), B.IsValidIndex(i) && B[i].Vox == V);
+	}
+	AddInfo(FString::Printf(TEXT("%d places, %d ou l'on peut s'allonger"), A.Num(), Lie));
+	TestTrue(TEXT("au moins douze places"), A.Num() >= 12 && A.Num() <= MaxSpots && Lie >= 4);
+	FindSpots(FIntPoint(0, 0), FIntPoint(60, 50), 7, 10, [&](int32 X, int32 Y, int32 Z) { return Z == 7 ? Solid(X, Y, Z) : Z < 20 ? 0 : 1; }, A);
+	TestEqual(TEXT("plafond a 1,3 m : personne"), A.Num(), 0);
+	FindSpots(FIntPoint(0, 0), FIntPoint(60, 50), 7, 10, [](int32, int32, int32 Z) { return Z == 7 ? 1 : 0; }, A);
+	TestEqual(TEXT("sans mur : ce n'est pas une piece"), A.Num(), 0);
+	return true;
+}
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTownHardScenesTest, "TownLife.Interior.HardScenes", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FTownHardScenesTest::RunTest(const FString&)
+{
+	using namespace TownInterior;
+	for (const EInsidePosture P : { EInsidePosture::Questioned, EInsidePosture::Pillory, EInsidePosture::Covered, EInsidePosture::Watch })
+	{
+		TestTrue(TEXT("seulement si montre"), IsShown(P, EHardScenes::Shown) && !IsShown(P, EHardScenes::Suggested) && !IsShown(P, EHardScenes::Hidden));
+	}
+	TestTrue(TEXT("suggere : on voit le prisonnier, apres"), IsShown(EInsidePosture::Held, EHardScenes::Suggested) && !IsShown(EInsidePosture::Held, EHardScenes::Hidden));
+	TestTrue(TEXT("la vie ordinaire se voit toujours"), IsShown(EInsidePosture::Eat, EHardScenes::Hidden));
+	// Les cellules : quatre places distinctes ; personne dans un barreau.
+	TArray<TownPrison::FPiece> Pieces;
+	TownPrison::Pieces(false, Pieces);
+	for (int32 r = 0; r < 8; ++r)
+	{
+		const FTownSpot S = TownPrison::Anchor(EInsidePosture::Held, r);
+		for (const TownPrison::FPiece& B : Pieces)
+		{
+			const FVector D = (S.Cm + FVector(0.0, 0.0, 100.0) - B.Center).GetAbs(), H = B.Size * 0.5 + FVector(20.0, 20.0, 60.0);
+			if (B.Size.Z > 100.0 && D.X < H.X && D.Y < H.Y && D.Z < H.Z) { AddError(FString::Printf(TEXT("prisonnier %d dans un mur"), r)); }
+		}
+	}
+	return true;
+}
+
+#endif
```

### `Source/VoxelTownLifeModule/Private/TownLife/TownAnimInstance.cpp` (modifié)

S'asseoir : le bassin descend, les pieds restent au sol.

```diff
--- avant
+++ apres
@@ -16,4 +16,6 @@
 	constexpr int32 NumSpine = 4;
 	const FName SpineNames[NumSpine] = { "spine_01", "spine_02", "spine_03", "spine_04" };
+	const FName LegNames[2][3] = { { "thigh_r", "calf_r", "foot_r" }, { "thigh_l", "calf_l", "foot_l" } };
+	constexpr float SeatCm = 45.f;       // le tabouret (TownCrowdInside.cpp)
 	const FName NeckNames[2] = { "neck_01", "head" };
 	const FName ArmNames[2][3] = { { "upperarm_r", "lowerarm_r", "hand_r" }, { "upperarm_l", "lowerarm_l", "hand_l" } };
@@ -67,4 +69,5 @@
 	// Os utiles, cherches par leur nom une fois par maillage (indices dans le squelette de reference).
 	TWeakObjectPtr<const USkeletalMesh> CachedFor;
+	int32 Pelvis = INDEX_NONE, Legs[2][3];
 	int32 Spine[NumSpine], Neck[2], Arms[2][3], Fingers[2][4][3];
 
@@ -77,6 +80,8 @@
 		for (int32 k = 0; k < NumSpine; ++k) Spine[k] = Find(SpineNames[k]);
 		for (int32 k = 0; k < 2; ++k) Neck[k] = Find(NeckNames[k]);
+		Pelvis = Find("pelvis");
 		for (int32 s = 0; s < 2; ++s)
 		{
+			for (int32 k = 0; k < 3; ++k) Legs[s][k] = Find(LegNames[s][k]);
 			for (int32 k = 0; k < 3; ++k) Arms[s][k] = Find(ArmNames[s][k]);
 			for (int32 f = 0; f < 4; ++f)
@@ -92,5 +97,5 @@
 		const bool bBody = FMath::Abs(G.Bend) > 0.1f || FMath::Abs(G.Twist) > 0.1f || FMath::Abs(G.HeadYaw) > 0.1f || FMath::Abs(G.HeadPitch) > 0.1f;
 		const bool bHands = G.HandAlpha[0] > 0.01f || G.HandAlpha[1] > 0.01f;
-		if (!bBody && !bHands) return;
+		if (!bBody && !bHands && G.Sit <= 0.01f) return;
 
 		const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
@@ -118,4 +123,28 @@
 			CS.SetComponentSpaceTransform(Bone, Xf);
 		};
+		// Assis : le bassin descend sur le siege, les pieds restent au sol, un peu devant. Avant tout le reste : le dos suit.
+		const FCompactPoseBoneIndex Hip = Compact(Pelvis);
+		if (G.Sit > 0.01f && Hip != INDEX_NONE)
+		{
+			FTransform P = CS.GetComponentSpaceTransform(Hip);
+			FVector At = P.GetLocation();
+			At.Z = FMath::Lerp(At.Z, (double)SeatCm + 12.0, (double)G.Sit);
+			P.SetLocation(At);
+			CS.SetComponentSpaceTransform(Hip, P);
+			for (int32 s = 0; s < 2; ++s)
+			{
+				const FCompactPoseBoneIndex L0 = Compact(Legs[s][0]), L1 = Compact(Legs[s][1]), L2 = Compact(Legs[s][2]);
+				if (L0 == INDEX_NONE || L1 == INDEX_NONE || L2 == INDEX_NONE) continue;
+				FTransform Thigh = CS.GetComponentSpaceTransform(L0), Knee = CS.GetComponentSpaceTransform(L1), Foot = CS.GetComponentSpaceTransform(L2);
+				const FQuat FootTurn = Foot.GetRotation();
+				const FVector Ground = Fwd * 44.f + Right * (s == 0 ? 13.f : -13.f) + Up * 9.f;
+				const FVector Effector = FMath::Lerp(Foot.GetLocation(), Ground, (double)G.Sit);
+				AnimationCore::SolveTwoBoneIK(Thigh, Knee, Foot, Thigh.GetLocation() + Fwd * 80.f + Up * 25.f, Effector, false, 1.0, 1.0);
+				Foot.SetRotation(FootTurn);
+				CS.SetComponentSpaceTransform(L0, Thigh);
+				CS.SetComponentSpaceTransform(L1, Knee);
+				CS.SetComponentSpaceTransform(L2, Foot);
+			}
+		}
 		if (bBody)
 		{
```

### `Source/VoxelTownLifeModule/Private/TownLife/TownCrowdInside.cpp` (nouveau fichier)

Choisir les pièces, poser les gens et les meubles, mesurer.

```diff
--- avant
+++ apres
@@ -0,0 +1,295 @@
+#include "TownLife/TownCrowd.h"
+
+#include "ChunckManager.h"
+#include "Settlement/SettlementTypes.h"
+#include "Sim/SimFight.h"
+#include "Sim/SimTalkView.h"
+#include "TownLife/TownCharacterSet.h"
+#include "TownLife/TownInterior.h"
+#include "Components/InstancedStaticMeshComponent.h"
+#include "Components/SkeletalMeshComponent.h"
+#include "Engine/CollisionProfile.h"
+#include "Engine/World.h"
+#include "HAL/PlatformTime.h"
+#include "Materials/MaterialInstanceDynamic.h"
+
+// =====================================================================
+//  PNJ, phase 9D : les gens dans les batiments, et le batiment du prevot.
+//
+//  Le serveur dit QUI est dedans et dans quelle posture (moins de 60 m) ; les places viennent du plan, les memes partout.
+//  Ordre : le batiment ou se trouve le joueur, puis les autres du plus proche au plus lointain, s'ils se VOIENT (un rayon par
+//  image, et une seconde de memoire). Les 40 premiers sont des personnages ; au-dela, des silhouettes.
+// =====================================================================
+namespace
+{
+	// Noms prefixes "Ins" : uniques dans le build unity.
+	constexpr double InsSeenS = 1.0;          // vu il y a moins d'une seconde : toujours affiche
+	constexpr double InsFarCm = 1500.0;       // au-dela : animation 10 fois par seconde
+	constexpr double InsStoolCm = 45.0;
+
+	void InsAct(EInsidePosture P, FTownAct& Act)
+	{
+		switch (P)
+		{
+		case EInsidePosture::Sleep:
+		case EInsidePosture::SickBed:
+		case EInsidePosture::Covered:    Act.bLie = true; break;
+		case EInsidePosture::Sit:        Act.bSit = true; break;
+		case EInsidePosture::Eat:        Act.bSit = true; Act.Gesture = ETownGesture::Eat; break;
+		case EInsidePosture::Drink:      Act.bSit = true; Act.bMug = true; break;
+		case EInsidePosture::Work:       Act.Gesture = ETownGesture::Craft; break;
+		case EInsidePosture::Care:       Act.Gesture = ETownGesture::Nurse; break;
+		case EInsidePosture::Held:       Act.bSit = true; Act.Gesture = ETownGesture::Slump; break;
+		case EInsidePosture::Questioned: Act.bSit = true; Act.Gesture = ETownGesture::Slump; break;
+		case EInsidePosture::Questioner: Act.Gesture = ETownGesture::Speak; break;
+		case EInsidePosture::Pillory:    Act.Gesture = ETownGesture::Pilloried; break;
+		case EInsidePosture::Watch:      Act.Gesture = ETownGesture::Listen; break;
+		default: break;
+		}
+	}
+}
+
+void ATownCrowdActor::EnsureFurniture()
+{
+	if (Furniture.Num() > 0 || !PropLook.Cube) { return; }
+	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
+	UMaterialInstanceDynamic* Stone = Base ? UMaterialInstanceDynamic::Create(Base, this) : nullptr;
+	if (Stone) { Stone->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.16f, 0.155f, 0.145f)); }
+	UMaterialInterface* Looks[4] = { PropLook.Wood, PropLook.Metal, PropLook.Straw, Stone };
+	// 0 a 3 : cubes en bois, fer, paille, pierre ; 4 : cylindres en bois ; 5 : drap ; 6 : silhouettes.
+	for (int32 k = 0; k < 7; ++k)
+	{
+		UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this, *FString::Printf(TEXT("Meubles_%d"), k));
+		C->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
+		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);      // [D] ils ne bloquent rien
+		C->SetGenerateOverlapEvents(false);
+		C->SetCanEverAffectNavigation(false);
+		C->SetStaticMesh(k == 4 || k == 6 ? PropLook.Cylinder : PropLook.Cube);
+		C->SetMaterial(0, k < 4 ? Looks[k] : k == 4 ? PropLook.Wood : PropLook.Cloth);
+		C->SetupAttachment(RootComponent);
+		C->RegisterComponent();
+		Furniture.Add(C);
+	}
+}
+
+void ATownCrowdActor::ReleaseInside()
+{
+	for (TPair<uint32, TObjectPtr<ATownResidentActor>>& P : InsideBodies) { if (P.Value) { P.Value->GetBody()->SetComponentTickInterval(0.f); P.Value->SetWounds(0); GiveBack(P.Value); } }
+	InsideBodies.Reset();
+	InsideHeads.Reset();
+	for (UInstancedStaticMeshComponent* C : Furniture) { if (C) { C->ClearInstances(); } }
+	FurnitureKey = 0;
+}
+
+void ATownCrowdActor::ShowWound(uint32 Npc, uint8 Part, uint8 Severity, uint8 Weapon)
+{
+	if (Part > 3) { return; }
+	uint8& W = ShownWounds.FindOrAdd(Npc);
+	W = (uint8)((W & ~(3 << (2 * Part))) | ((Severity & 3) << (2 * Part)));
+	if (TObjectPtr<ATownResidentActor>* A = InsideBodies.Find(Npc)) { if (*A) { (*A)->SetWounds(W); } }
+}
+
+void ATownCrowdActor::UpdateInside(const TArray<FTownRoomView>& Rooms, TFunctionRef<const FTownRoom*(int32)> RoomOf, const TownPrison::FSite& Prison, const TArray<FSimTalkView>& Talks,
+	const AChunckManager& Manager, double GameSeconds, double TimeScale, const TArray<FVector>& ViewersCm)
+{
+	const double T0 = FPlatformTime::Seconds();
+	const float Dt = InsideLastReal > 0.0 ? (float)FMath::Clamp(T0 - InsideLastReal, 0.0, 0.25) : 0.f;
+	InsideLastReal = T0;
+	if (!Characters || ViewersCm.Num() == 0 || Rooms.Num() == 0)
+	{
+		if (InsideBodies.Num() > 0 || FurnitureKey != 0) { ReleaseInside(); }
+		InsideStats = FInsideStats();
+		return;
+	}
+	EnsureFurniture();
+	const EHardScenes Level = TownInterior::GetHardScenes();
+	const FVector Eye = ViewersCm[0];
+	const FTransform PrisonXf(FRotator(0.f, Prison.Yaw, 0.f), Prison.bFound ? FVector(Prison.Cm.X, Prison.Cm.Y, GroundZ(Manager, FVector2D(Prison.Cm))) : FVector::ZeroVector);
+
+	// 1) Les pieces : la mienne, puis les proches.
+	struct FPick { const FTownRoomView* View; const FTownRoom* Room; double Dist; bool bMine; };
+	TArray<FPick> Picks;
+	for (const FTownRoomView& V : Rooms)
+	{
+		FPick P{ &V, nullptr, 0.0, false };
+		if (V.Kind == 1)
+		{
+			if (!Prison.bFound) { continue; }
+			P.Dist = FVector::Dist(PrisonXf.GetLocation(), Eye);
+		}
+		else
+		{
+			P.Room = RoomOf(V.BuildingId);
+			if (!P.Room || P.Room->Spots.Num() == 0) { continue; }
+			P.bMine = P.Room->BoxCm.IsInsideOrOn(Eye);
+			P.Dist = P.bMine ? 0.0 : FMath::Sqrt(P.Room->BoxCm.ComputeSquaredDistanceToPoint(Eye));
+		}
+		if (P.Dist <= TownInterior::ShowCm) { Picks.Add(P); }
+	}
+	Picks.StableSort([](const FPick& A, const FPick& B) { return A.bMine != B.bMine ? A.bMine : A.Dist < B.Dist; });
+
+	// 2) Se voient-ils ? Un seul batiment verifie par image, chacun son tour.
+	if (Picks.Num() > 0)
+	{
+		const FPick& P = Picks[(int32)(InsideTurn++ % (uint32)Picks.Num())];
+		if (P.Room && !P.bMine)
+		{
+			FCollisionObjectQueryParams Objects(ECC_WorldStatic);
+			Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
+			const FCollisionQueryParams Params(SCENE_QUERY_STAT(TownInside), false);
+			const int32 N = FMath::Min(P.View->People.Num(), P.Room->Spots.Num());
+			for (int32 k = 0; k < FMath::Min(3, N); ++k)
+			{
+				const FVector Head = P.Room->Spots[(int32)((InsideTurn + k) % (uint32)N)].Cm + FVector(0.0, 0.0, 110.0);
+				if (!GetWorld()->LineTraceTestByObjectType(Eye, Head, Objects, Params)) { InsideSeen.Add(P.View->BuildingId, T0 + InsSeenS); break; }
+			}
+		}
+	}
+
+	// 3) Les gens et leurs meubles.
+	TSet<uint32> Kept;
+	TArray<FTransform> Xf[7];
+	auto Put = [&Xf](int32 Which, const FVector& Center, float Yaw, const FVector& Size) { Xf[Which].Add(FTransform(FRotator(0.f, Yaw, 0.f), Center, Size / 100.0)); };
+	uint32 Key = (uint32)Level + 1;
+	InsideHeads.Reset();
+	int32 Simple = 0, Hidden = 0, RoomsShown = 0;
+	for (const FPick& P : Picks)
+	{
+		const double* Seen = InsideSeen.Find(P.View->BuildingId);
+		if (P.Room && !P.bMine && (!Seen || *Seen < T0)) { continue; }
+		++RoomsShown;
+		int32 Ranks[(int32)EInsidePosture::Count] = {};
+		bool bQuestion = false;
+		for (int32 i = 0; i < P.View->People.Num(); ++i)
+		{
+			const FSimInsideView& Who = P.View->People[i];
+			EInsidePosture Posture = (EInsidePosture)FMath::Min<uint8>(Who.Posture, (uint8)EInsidePosture::Count - 1);
+			if (Who.Npc == 0) { continue; }                         // montre en corps voxel (TownLife.VoxelWounds)
+			bQuestion |= Posture == EInsidePosture::Questioned;
+			if (!TownInterior::IsShown(Posture, Level)) { ++Hidden; continue; }
+			FTownSpot Spot;
+			if (P.Room)
+			{
+				if (!P.Room->Spots.IsValidIndex(i)) { ++Hidden; continue; }     // pas de place : il reste cache
+				Spot = P.Room->Spots[i];
+			}
+			else
+			{
+				Spot = TownPrison::Anchor(Posture, Ranks[(int32)Posture]++);
+				Spot.Cm = PrisonXf.TransformPosition(Spot.Cm);
+				if (Posture == EInsidePosture::Watch) { Spot.Cm.Z = GroundZ(Manager, FVector2D(Spot.Cm)); }
+				Spot.Yaw += Prison.Yaw;
+				Spot.LieYaw += Prison.Yaw;
+			}
+			FTownAct Act;
+			InsAct(Posture, Act);
+			if (Act.bLie && !Spot.bCanLie) { Act.bLie = false; Act.bSit = true; }
+			// Une conversation : ils se levent pas, mais ils se regardent.
+			for (const FSimTalkView& T : Talks)
+			{
+				const int32 Me = T.Who[0].Npc == Who.Npc ? 0 : T.Who[1].Npc == Who.Npc ? 1 : INDEX_NONE;
+				if (Me == INDEX_NONE || T.Who[Me].In.Num() != 1 || GameSeconds < (double)T.Meet || GameSeconds > (double)T.End) { continue; }
+				const int32 Line = TalkView::LineAt(T, GameSeconds);
+				Act.bLie = false;
+				Act.Gesture = Line != INDEX_NONE && ((T.SpokenByB >> Line) & 1) == Me ? ETownGesture::Speak : ETownGesture::Listen;
+				if (T.Who[1 - Me].In.Num() == 1) { Act.bLook = true; Act.LookAt = FVector(T.Who[1 - Me].In[0], Spot.Cm.Z + (Act.bSit ? 110.0 : 155.0)); }
+				InsideHeads.Add(Who.Npc, Spot.Cm + FVector(0.0, 0.0, Act.bSit ? Who.HeightCm * 0.72 : (double)Who.HeightCm));
+			}
+			// Les meubles suivent la posture ; ils ne changent que si quelqu'un change.
+			const float Yaw = Act.bLie ? Spot.LieYaw : Spot.Yaw;
+			const FVector Front = FRotator(0.f, Yaw, 0.f).Vector();
+			const double Stool = FMath::Min(InsStoolCm, 0.26 * Who.HeightCm);      // un petit a un tabouret a sa taille
+			if (P.Room)
+			{
+				if (Act.bLie) { Put(2, Spot.Cm + FVector(0.0, 0.0, 6.0), Yaw, FVector(190.0, 75.0, 12.0)); }
+				else if (Act.bSit)
+				{
+					Put(4, Spot.Cm + FVector(0.0, 0.0, 0.5 * Stool), Yaw, FVector(36.0, 36.0, Stool));
+					if (Posture == EInsidePosture::Eat || Posture == EInsidePosture::Drink) { Put(0, Spot.Cm + Front * 62.0 + FVector(0.0, 0.0, 72.0), Yaw, FVector(50.0, 80.0, 5.0)); Put(0, Spot.Cm + Front * 62.0 + FVector(0.0, 0.0, 35.0), Yaw, FVector(10.0, 10.0, 70.0)); }
+				}
+				else if (Posture == EInsidePosture::Work) { Put(0, Spot.Cm + Front * 55.0 + FVector(0.0, 0.0, 42.0), Yaw, FVector(45.0, 90.0, 84.0)); }
+			}
+			else if (Act.bSit) { Put(4, Spot.Cm + FVector(0.0, 0.0, 0.5 * Stool), Yaw, FVector(36.0, 36.0, Stool)); }
+			if (Posture == EInsidePosture::Covered) { Put(5, Spot.Cm + FVector(0.0, 0.0, 16.0), Yaw, FVector(195.0, 70.0, 32.0)); Key = HashCombineFast(Key, Who.Npc); continue; }   // un drap : on ne voit pas le corps
+			Key = HashCombineFast(Key, HashCombineFast(Who.Npc, (uint32)i * 8u + (Act.bLie ? 1u : Act.bSit ? 2u : 0u) + (uint32)Posture * 1024u));
+
+			const FVector2D Cm(Spot.Cm);
+			if (Kept.Num() >= TownInterior::MaxPeople)
+			{
+				Put(6, Spot.Cm + FVector(0.0, 0.0, Act.bLie ? 25.0 : 0.35 * Who.HeightCm), Yaw, FVector(38.0, 38.0, Act.bLie ? 40.0 : 0.7 * Who.HeightCm));
+				++Simple;
+				continue;
+			}
+			if (TalkBodies.Contains(Who.Npc) || SimBodies.Contains(Who.Npc)) { continue; }     // deja dessine dehors
+			TObjectPtr<ATownResidentActor>& Actor = InsideBodies.FindOrAdd(Who.Npc);
+			if (!Actor)
+			{
+				Actor = TakeActor(Who.Sex == (uint8)ENpcSex::Female);
+				if (!Actor) { InsideBodies.Remove(Who.Npc); continue; }
+				Actor->Assign(INDEX_NONE, Who.Look, (float)Who.HeightCm, ClothFor(ETownTrade::Peasant), Characters->ClothSlot);
+			}
+			Kept.Add(Who.Npc);
+			for (int32 Part = 0; Part < 4; ++Part)
+			{
+				const uint8 S = InteriorView::WoundAt(Who.Wounds, Part);
+				const uint8* Now = ShownWounds.Find(Who.Npc);
+				if (((Now ? *Now : 0) >> (2 * Part) & 3) != S) { ShowWound(Who.Npc, (uint8)Part, S, 0); }
+			}
+			if (const uint8* W = ShownWounds.Find(Who.Npc)) { Actor->SetWounds(*W); }
+			Actor->GetBody()->SetComponentTickInterval(P.Dist > InsFarCm ? 0.1f : 0.f);
+			FVector Feet = Spot.Cm;
+			if (Act.bLie) { Feet += Front * (0.5 * Who.HeightCm) + FVector(0.0, 0.0, 24.0); }   // les pieds au bout de la paillasse
+			Actor->Place(Feet, Yaw, 0.f, Act, GameSeconds / FMath::Max(TimeScale, 1.0), Dt);
+		}
+		if (P.Room)
+		{
+			// Un coffre et un tonneau aux deux dernieres places, si personne ne les prend.
+			for (int32 k = 0; k < 2; ++k)
+			{
+				const int32 At = P.Room->Spots.Num() - 1 - k;
+				if (At < 4 || At < P.View->People.Num()) { continue; }
+				const FTownSpot& S = P.Room->Spots[At];
+				if (k == 0) { Put(4, S.Cm + FVector(0.0, 0.0, 45.0), 0.f, FVector(60.0, 60.0, 90.0)); }
+				else { Put(0, S.Cm + FVector(0.0, 0.0, 25.0), S.Yaw + 90.f, FVector(95.0, 48.0, 50.0)); }
+			}
+			Key = HashCombineFast(Key, (uint32)P.View->BuildingId);
+		}
+		else
+		{
+			TArray<TownPrison::FPiece> Pieces;
+			TownPrison::Pieces(bQuestion && Level != EHardScenes::Shown, Pieces);
+			for (const TownPrison::FPiece& B : Pieces) { Put(B.Look, PrisonXf.TransformPosition(B.Center), Prison.Yaw, B.Size); }
+			Key = HashCombineFast(Key, bQuestion ? 77u : 78u);
+		}
+	}
+	for (auto It = InsideBodies.CreateIterator(); It; ++It)
+	{
+		if (Kept.Contains(It.Key())) { continue; }
+		if (It.Value()) { It.Value()->GetBody()->SetComponentTickInterval(0.f); It.Value()->SetWounds(0); GiveBack(It.Value()); }
+		ShownWounds.Remove(It.Key());
+		It.RemoveCurrent();
+	}
+	if (Key != FurnitureKey)
+	{
+		FurnitureKey = Key;
+		for (int32 k = 0; k < Furniture.Num(); ++k)
+		{
+			Furniture[k]->ClearInstances();
+			if (Xf[k].Num() > 0) { Furniture[k]->AddInstances(Xf[k], false, true); }
+		}
+	}
+	const double Ms = (FPlatformTime::Seconds() - T0) * 1000.0;
+	InsideStats.Rooms = RoomsShown;
+	InsideStats.Known = Rooms.Num();
+	InsideStats.People = Kept.Num();
+	InsideStats.Simple = Simple;
+	InsideStats.Hidden = Hidden;
+	InsideStats.AvgMs = InsideStats.AvgMs <= 0.0 ? Ms : FMath::Lerp(InsideStats.AvgMs, Ms, 0.02);
+	InsideStats.WorstMs = FMath::Max(InsideStats.WorstMs, Ms);
+}
+
+FString ATownCrowdActor::DescribeInside() const
+{
+	const FInsideStats& S = InsideStats;
+	return FString::Printf(TEXT("INTERIEURS | %d batiments recus, %d visibles ; %d personnages, %d silhouettes, %d caches ; %.3f ms en moyenne, %.3f ms au pire"), S.Known, S.Rooms, S.People, S.Simple, S.Hidden, S.AvgMs, S.WorstMs);
+}
```

### `Source/VoxelTownLifeModule/Private/TownLife/TownCrowdTalk.cpp` (modifié)

Ceux qui parlent à l'intérieur sont dessinés ailleurs ; leur tête se trouve aussi.

```diff
--- avant
+++ apres
@@ -28,4 +28,5 @@
 			for (int32 w = 0; w < 2; ++w)
 			{
+				if (V.Who[w].In.Num() == 1) { continue; }        // a l'interieur : TownCrowdInside.cpp
 				FPick Pick;
 				if (!TalkView::PoseAt(V, w, GameSeconds, TimeScale, Pick.Pose)) { continue; }
@@ -73,4 +74,5 @@
 {
 	const FVector* Head = TalkFeet.Find(Npc);
+	if (!Head) { Head = InsideHeads.Find(Npc); }
 	if (Head) { OutCm = *Head; }
 	return Head != nullptr;
```

### `Source/VoxelTownLifeModule/Private/TownLife/TownGesture.cpp` (modifié)

Cinq gestes : manger, travailler, soigner, abattu, au pilori.

```diff
--- avant
+++ apres
@@ -54,4 +54,9 @@
 	case ETownGesture::Reap:       return TEXT("moissonne");
 	case ETownGesture::SheafCarry: return TEXT("rentre une gerbe");
+	case ETownGesture::Eat:        return TEXT("mange");
+	case ETownGesture::Craft:      return TEXT("travaille a l'etabli");
+	case ETownGesture::Nurse:      return TEXT("soigne");
+	case ETownGesture::Slump:      return TEXT("abattu");
+	case ETownGesture::Pilloried:  return TEXT("au pilori");
 	default:                       return TEXT("?");
 	}
@@ -210,4 +215,38 @@
 		SetHand(P, 1, FVector(27.f, -13.f, 74.f), 0.3f);
 		P.HeadPitch = 24.f;
+		break;
+
+	case ETownGesture::Eat:
+	{
+		const float Up = FMath::Clamp(1.6f * Wave01(T, 0.22, 0.f), 0.f, 1.f);   // une bouchee, puis il mache
+		SetHand(P, 0, FMath::Lerp(FVector(40.f, 14.f, 104.f), FVector(17.f, 4.f, 150.f), Up), 0.6f);
+		SetHand(P, 1, FVector(38.f, -16.f, 104.f), 0.3f);
+		P.Bend = 9.f;
+		P.HeadPitch = -8.f * (1.f - Up);
+		break;
+	}
+	case ETownGesture::Craft:
+		SetHand(P, 0, FVector(42.f + 9.f * Wave01(T, 0.9, 0.f), 12.f, 104.f + 6.f * Wave01(T, 1.8, 0.2f)), 0.8f);
+		SetHand(P, 1, FVector(44.f, -14.f + 4.f * Wave01(T, 0.31, 0.5f), 102.f), 0.6f);
+		P.Bend = 16.f;
+		P.HeadPitch = -16.f;
+		break;
+	case ETownGesture::Nurse:
+		SetHand(P, 0, FVector(48.f, 10.f + 6.f * Wave01(T, 0.27, 0.f), 88.f));
+		SetHand(P, 1, FVector(46.f, -12.f, 86.f));
+		P.Bend = 32.f;
+		P.HeadPitch = -14.f;
+		break;
+	case ETownGesture::Slump:
+		SetHand(P, 0, FVector(34.f, 9.f, 78.f), 0.3f);
+		SetHand(P, 1, FVector(34.f, -9.f, 78.f), 0.3f);
+		P.Bend = 26.f + 1.5f * Wave01(T, 0.24, 0.f);                            // il respire
+		P.HeadPitch = -26.f;
+		break;
+	case ETownGesture::Pilloried:
+		SetHand(P, 0, FVector(20.f, 38.f, 142.f), 0.7f);
+		SetHand(P, 1, FVector(20.f, -38.f, 142.f), 0.7f);
+		P.Bend = 14.f;
+		P.HeadPitch = -24.f + 4.f * Wave01(T, 0.13, 0.f);
 		break;
 
```

### `Source/VoxelTownLifeModule/Private/TownLife/TownInterior.cpp` (nouveau fichier)

Les places, le réglage des scènes, le décor du prévôt.

```diff
--- avant
+++ apres
@@ -0,0 +1,239 @@
+#include "TownLife/TownInterior.h"
+
+#include "Settlement/FSettlementPlan.h"
+#include "Misc/ConfigCacheIni.h"
+
+namespace
+{
+	// Noms prefixes "Inr" : uniques dans le build unity.
+	const TCHAR* InrSection = TEXT("/Script/VoxelTownLifeModule.HardScenes");
+
+	int32 InrDist2(const FIntVector& A, const FIntVector& B) { return (A.X - B.X) * (A.X - B.X) + (A.Y - B.Y) * (A.Y - B.Y); }
+}
+
+void TownInterior::FindSpots(const FIntPoint& Min, const FIntPoint& Size, int32 FloorZ, int32 VoxCm, TFunctionRef<int32(int32, int32, int32)> Solid, TArray<FRawSpot>& Out)
+{
+	Out.Reset();
+	const int32 Head = FMath::DivideAndRoundUp(200, VoxCm);            // 2 m
+	const int32 Apart = FMath::DivideAndRoundUp(80, VoxCm);            // 80 cm
+	const int32 Half = FMath::DivideAndRoundUp(30, VoxCm);             // la moitie d'un corps
+	const int32 Lie = FMath::DivideAndRoundUp(95, VoxCm);
+	const int32 Step = FMath::Max(1, FMath::DivideAndRoundUp(40, VoxCm));
+	const FIntPoint Max = Min + Size;
+	// Tout ce rectangle est-il libre, sol compris ?
+	auto Free = [&](int32 X, int32 Y, int32 HX, int32 HY, int32 Height)
+	{
+		for (int32 y = Y - HY; ; y = FMath::Min(y + 2, Y + HY))
+		{
+			for (int32 x = X - HX; ; x = FMath::Min(x + 2, X + HX))
+			{
+				if (Solid(x, y, FloorZ) != 1) { return false; }
+				for (int32 z = 1; z <= Height; z += 3) { if (Solid(x, y, FloorZ + z) != 0) { return false; } }
+				if (x == X + HX) { break; }
+			}
+			if (y == Y + HY) { break; }
+		}
+		return Solid(X, Y, FloorZ + Height) == 0;
+	};
+	// Des murs autour : au moins trois cotes sur quatre (le quatrieme peut etre une porte).
+	auto Enclosed = [&](int32 X, int32 Y)
+	{
+		static const FIntPoint Dirs[4] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
+		int32 Walls = 0;
+		for (const FIntPoint& D : Dirs)
+		{
+			for (int32 k = 1; ; ++k)
+			{
+				const int32 x = X + D.X * k, y = Y + D.Y * k;
+				if (x < Min.X || y < Min.Y || x >= Max.X || y >= Max.Y) { break; }
+				if (Solid(x, y, FloorZ + 5) == 1) { ++Walls; break; }
+			}
+		}
+		return Walls >= 3;
+	};
+	TArray<FIntVector> All;
+	for (int32 y = Min.Y + Half; y < Max.Y - Half; y += Step)
+	{
+		for (int32 x = Min.X + Half; x < Max.X - Half; x += Step)
+		{
+			if (Free(x, y, Half, Half, Head) && Enclosed(x, y)) { All.Emplace(x, y, FloorZ + 1); }
+		}
+	}
+	if (All.Num() == 0) { return; }
+	// La plus centrale, puis chaque fois la plus loin de toutes celles deja prises : la piece se remplit partout.
+	const FIntVector Middle(Min.X + Size.X / 2, Min.Y + Size.Y / 2, 0);
+	int32 Next = 0;
+	for (int32 i = 1; i < All.Num(); ++i) { if (InrDist2(All[i], Middle) < InrDist2(All[Next], Middle)) { Next = i; } }
+	TArray<int32> Near;
+	Near.Init(MAX_int32, All.Num());
+	while (Out.Num() < MaxSpots)
+	{
+		FRawSpot& S = Out.AddDefaulted_GetRef();
+		S.Vox = All[Next];
+		S.bLieX = Free(S.Vox.X, S.Vox.Y, Lie, Half, 4);
+		S.bLieY = Free(S.Vox.X, S.Vox.Y, Half, Lie, 4);
+		int32 Best = INDEX_NONE;
+		for (int32 i = 0; i < All.Num(); ++i)
+		{
+			Near[i] = FMath::Min(Near[i], InrDist2(All[i], S.Vox));
+			if (Near[i] >= Apart * Apart && (Best == INDEX_NONE || Near[i] > Near[Best])) { Best = i; }
+		}
+		if (Best == INDEX_NONE) { break; }
+		Next = Best;
+	}
+}
+
+void TownInterior::BuildRoom(const FSettlementPlan& Plan, int32 BuildingIndex, int32 VoxCm, FTownRoom& Out)
+{
+	Out.Spots.Reset();
+	if (!Plan.Buildings.IsValidIndex(BuildingIndex)) { return; }
+	const FBuildingDesc& B = Plan.Buildings[BuildingIndex];
+	Out.BuildingId = B.Id;
+	FIntPoint Lo, Hi;
+	BuildingBoundsXY(B, Lo, Hi);
+	Out.BoxCm = FBox(FVector(Lo.X, Lo.Y, B.BaseZ) * VoxCm, FVector(Hi.X + 1, Hi.Y + 1, B.BaseZ + FMath::Max(1, B.Floors) * B.FloorHeightVox) * VoxCm);
+	if (B.BuildStage != BuildStages::Done) { return; }                 // un chantier : personne dedans
+	const auto Frame = BuildingFrame(B);
+	auto Solid = [&](int32 X, int32 Y, int32 Z)
+	{
+		const FIntPoint W = Frame.PlanToWorld(X, Y);
+		uint8 Mat = 0;
+		return !Plan.MaterialAt(FIntVector(W.X, W.Y, Z), 0, Mat) ? -1 : Mat != 0 ? 1 : 0;
+	};
+	TArray<FRawSpot> Raw;
+	FindSpots(B.MinXY, B.SizeXY, B.BaseZ, VoxCm, Solid, Raw);
+	const FVector2D Middle = FVector2D(BuildingCenterXY(B)) * VoxCm;
+	for (const FRawSpot& R : Raw)
+	{
+		const FIntPoint W = Frame.PlanToWorld(R.Vox.X, R.Vox.Y);
+		FTownSpot& S = Out.Spots.AddDefaulted_GetRef();
+		S.Cm = FVector((W.X + 0.5) * VoxCm, (W.Y + 0.5) * VoxCm, (double)R.Vox.Z * VoxCm);
+		const FVector2D To = Middle - FVector2D(S.Cm);
+		S.Yaw = To.IsNearlyZero(10.0) ? 0.f : (float)FMath::RadiansToDegrees(FMath::Atan2(To.Y, To.X));
+		S.bCanLie = R.bLieX || R.bLieY;
+		const FVector2D Along = Frame.DirToWorld(R.bLieX ? 1.0 : 0.0, R.bLieX ? 0.0 : 1.0);
+		S.LieYaw = (float)FMath::RadiansToDegrees(FMath::Atan2(Along.Y, Along.X));
+	}
+}
+
+bool TownInterior::IsShown(EInsidePosture Posture, EHardScenes Level)
+{
+	switch (Posture)
+	{
+	case EInsidePosture::Questioned:
+	case EInsidePosture::Questioner:
+	case EInsidePosture::Covered:
+	case EInsidePosture::Pillory:
+	case EInsidePosture::Watch:   return Level == EHardScenes::Shown;
+	case EInsidePosture::Held:    return Level != EHardScenes::Hidden;   // suggere : son etat, apres
+	default:                      return true;
+	}
+}
+
+// Lu une fois : l'afficheur le demande a chaque image.
+static int32 GInrLevel = -1;
+
+EHardScenes TownInterior::GetHardScenes()
+{
+	if (GInrLevel < 0)
+	{
+		int32 Value = (int32)EHardScenes::Shown;                       // [P] montre
+		if (GConfig) { GConfig->GetInt(InrSection, TEXT("Level"), Value, GGameUserSettingsIni); }
+		GInrLevel = FMath::Clamp(Value, 0, 2);
+	}
+	return (EHardScenes)GInrLevel;
+}
+
+void TownInterior::SetHardScenes(EHardScenes Level)
+{
+	GInrLevel = (int32)Level;
+	if (!GConfig) { return; }
+	GConfig->SetInt(InrSection, TEXT("Level"), GInrLevel, GGameUserSettingsIni);
+	GConfig->Flush(false, GGameUserSettingsIni);
+}
+
+// =====================================================================
+//  Le batiment du prevot
+// =====================================================================
+TownPrison::FSite TownPrison::FindSite(const FSettlementPlan& Plan, int32 SiteId, int32 VoxCm, TConstArrayView<FVector> WetCm)
+{
+	FSite Out;
+	// Le centre du village : le milieu de ses batiments. Puis des anneaux de plus en plus larges.
+	int64 SX = 0, SY = 0, N = 0;
+	for (const FBuildingDesc& B : Plan.Buildings) { if (B.SettlementId == SiteId) { const FIntPoint C = BuildingCenterXY(B); SX += C.X; SY += C.Y; ++N; } }
+	if (N == 0) { return Out; }
+	const FIntPoint Centre((int32)(SX / N), (int32)(SY / N));
+	const FIntPoint Size((int32)(WidthCm / VoxCm), (int32)(DepthCm / VoxCm));
+	const int32 Ring = FMath::Max(1, 400 / VoxCm);
+	for (int32 r = 0; r <= 50; ++r)
+	{
+		for (int32 y = -r; y <= r; ++y)
+		{
+			for (int32 x = -r; x <= r; ++x)
+			{
+				if (FMath::Max(FMath::Abs(x), FMath::Abs(y)) != r) { continue; }
+				const FIntPoint Min = Centre + FIntPoint(x * Ring, y * Ring) - FIntPoint(Size.X / 2, Size.Y / 2);
+				if (!Plan.IsFootprintFree(Min, Size, 100 / VoxCm)) { continue; }
+				const FVector2D MidCm((Min.X + Size.X / 2) * (double)VoxCm, (Min.Y + Size.Y / 2) * (double)VoxCm);
+				if (WetCm.ContainsByPredicate([&MidCm](const FVector& W) { return FVector2D::DistSquared(MidCm, FVector2D(W)) < FMath::Square(W.Z); })) { continue; }
+				bool bStreet = false;                              // ni sur une rue, ni sur un champ
+				for (int32 sy = 0; !bStreet && sy <= Size.Y; sy += FMath::Max(1, 100 / VoxCm)) { for (int32 sx = 0; !bStreet && sx <= Size.X; sx += FMath::Max(1, 100 / VoxCm)) { bStreet = Plan.StreetCellAt(Min.X + sx, Min.Y + sy) != 0; } }
+				if (bStreet) { continue; }
+				Out.bFound = true;
+				Out.Cm = FVector((Min.X + Size.X / 2) * (double)VoxCm, (Min.Y + Size.Y / 2) * (double)VoxCm, 0.0);   // le sol : l'afficheur le cherche
+				return Out;
+			}
+		}
+	}
+	return Out;
+}
+
+FTownSpot TownPrison::Anchor(EInsidePosture Posture, int32 Rank)
+{
+	FTownSpot S;
+	S.bCanLie = true;
+	S.LieYaw = 90.f;
+	switch (Posture)
+	{
+	case EInsidePosture::Questioned: S.Cm = FVector(250.0, -260.0, 10.0); S.Yaw = 0.f; break;
+	case EInsidePosture::Questioner: S.Cm = FVector(400.0, -260.0, 10.0); S.Yaw = 180.f; break;
+	case EInsidePosture::Pillory:    S.Cm = FVector(-300.0 + 180.0 * (Rank % 2), 300.0, 60.0); S.Yaw = 90.f; break;
+	case EInsidePosture::Covered:    S.Cm = FVector(60.0, 300.0, 60.0); S.Yaw = 90.f; S.LieYaw = 0.f; break;
+	case EInsidePosture::Watch:
+	{
+		const double A = FMath::DegreesToRadians(35.0 + 110.0 * (Rank % 7) / 6.0), R = 330.0 + 110.0 * (Rank / 7);
+		S.Cm = FVector(-120.0 + R * FMath::Cos(A), 330.0 + R * FMath::Sin(A), 0.0);
+		S.Yaw = (float)FMath::RadiansToDegrees(A) + 180.f;
+		break;
+	}
+	default:                         // en cellule : quatre, deux personnes au plus chacune
+		S.Cm = FVector(-535.0 + 180.0 * (Rank % NumCells) + (Rank / NumCells % 2) * 60.0, -330.0, 10.0);
+		S.Yaw = 90.f;
+		break;
+	}
+	return S;
+}
+
+void TownPrison::Pieces(bool bClosed, TArray<FPiece>& Out)
+{
+	Out.Reset();
+	auto Box = [&Out](double X, double Y, double Z, double SX, double SY, double SZ, uint8 Look) { Out.Add({ FVector(X, Y, Z), FVector(SX, SY, SZ), Look }); };
+	Box(0.0, -240.0, 5.0, 1200.0, 420.0, 10.0, 3);                      // la dalle
+	Box(0.0, -445.0, 130.0, 1200.0, 10.0, 250.0, 3);                    // mur du fond
+	for (int32 c = 0; c <= NumCells; ++c) { Box(-590.0 + 180.0 * c, -330.0, 130.0, 10.0, 220.0, 250.0, 3); }
+	for (int32 c = 0; c < NumCells; ++c)
+	{
+		for (int32 k = 0; k < 11; ++k) { Box(-590.0 + 180.0 * c + 15.0 + 15.0 * k, -222.0, 130.0, 3.0, 3.0, 250.0, 1); }   // les barreaux
+		Box(-500.0 + 180.0 * c, -385.0, 16.0, 80.0, 90.0, 12.0, 2);     // la paille
+	}
+	Box(590.0, -330.0, 130.0, 10.0, 220.0, 250.0, 3);                   // la salle d'interrogatoire
+	Box(325.0, -260.0, 85.0, 50.0, 110.0, 6.0, 0);                      // sa table
+	Box(325.0, -260.0, 45.0, 10.0, 80.0, 80.0, 0);
+	if (bClosed) { Box(360.0, -222.0, 130.0, 450.0, 6.0, 250.0, 0); }   // porte fermee : on n'y voit rien
+	Box(-60.0, 300.0, 30.0, 700.0, 220.0, 60.0, 0);                     // l'estrade
+	for (int32 p = 0; p < 2; ++p)
+	{
+		Box(-300.0 + 180.0 * p, 330.0, 150.0, 14.0, 14.0, 180.0, 0);     // le pilori : un poteau et sa planche
+		Box(-300.0 + 180.0 * p, 330.0, 195.0, 100.0, 8.0, 24.0, 0);
+	}
+}
```

### `Source/VoxelTownLifeModule/Private/TownLife/TownLifeSubsystem.cpp` (modifié)

Calculer une pièce à la fois hors du fil principal, et la refaire si on y creuse.

```diff
--- avant
+++ apres
@@ -24,4 +24,5 @@
 #include "GameFramework/CharacterMovementComponent.h"
 #include "Engine/World.h"
+#include "Tasks/Task.h"
 #include "EngineUtils.h"
 #include "HAL/IConsoleManager.h"
@@ -133,4 +134,10 @@
 	const float HoleM = Op.RadiusVoxels * VoxelSizeCm / 100.f;
 	if (FieldsView) FieldsView->NoteDig(Population, FVector(Op.CenterVoxel) * (double)VoxelSizeCm, HoleM * 100.f);
+	// Un trou touche ce batiment : ses places se recalculent (phase 9D).
+	const FVector HoleCm = FVector(Op.CenterVoxel) * (double)VoxelSizeCm;
+	for (auto It = RoomCache.CreateIterator(); It; ++It)
+	{
+		if (It.Value().BoxCm.IsValid && It.Value().BoxCm.ComputeSquaredDistanceToPoint(HoleCm) <= FMath::Square(HoleM * 100.0 + 50.0)) It.RemoveCurrent();
+	}
 	if (HoleM <= DangerMinHoleM) return;
 	ReportDanger(FVector(Op.CenterVoxel) * (double)VoxelSizeCm, FMath::Min(DangerBaseCm + DangerPerHoleMCm * HoleM, DangerMaxCm));
@@ -577,4 +584,5 @@
 	Crowd->UpdateSimTalks(SimTalks, *M, GameSeconds, Population.TimeScale, Viewers);   // d'abord : un paysan qui parle quitte son sillon
 	Crowd->UpdateSimWorkers(SimView, *M, GameSeconds, Population.TimeScale, Viewers);
+	Crowd->UpdateInside(SimRooms, [this](int32 Id) { return GetRoom(Id); }, GetPrison(SimSiteId), SimTalks, *M, GameSeconds, Population.TimeScale, Viewers);
 }
 
@@ -590,4 +598,63 @@
 	SimView = FSimFieldView();
 	SimTalks.Reset();
+	SimRooms.Reset();
+}
+
+const FTownRoom* UTownLifeSubsystem::GetRoom(int32 BuildingId)
+{
+	if (!BuiltFrom.IsValid()) return nullptr;
+	if (RoomPlan != BuiltFrom.Get()) { RoomPlan = BuiltFrom.Get(); RoomCache.Reset(); RoomJob.Reset(); }
+	if (RoomJob.IsValid() && RoomJob->bDone)
+	{
+		FTownRoom Done = MoveTemp(RoomJob->Room);
+		UE_LOG(LogTownLife, Verbose, TEXT("INTERIEURS | batiment %d : %d places, %.2f ms hors du fil principal"), Done.BuildingId, Done.Spots.Num(), RoomJob->Ms);
+		const int32 Planned = Done.Spots.Num();
+		RoomJob.Reset();
+		// Le plan ne connait pas les trous des joueurs : une place sans sol ne sert plus.
+		if (const AChunckManager* M = Manager.Get())
+		{
+			Done.Spots.RemoveAll([M](const FTownSpot& S) { float Z = 0.f; return !M->FindVoxelGroundZ(S.Cm + FVector(0.0, 0.0, 5.0), 3, 6, Z) || FMath::Abs(Z - S.Cm.Z) > 25.0; });
+		}
+		if (Planned > 0 && Done.Spots.Num() < Planned) UE_LOG(LogTownLife, Display, TEXT("INTERIEURS | batiment %d : %d places sur %d gardent leur sol"), Done.BuildingId, Done.Spots.Num(), Planned);
+		RoomCache.Add(Done.BuildingId, MoveTemp(Done));
+	}
+	if (const FTownRoom* R = RoomCache.Find(BuildingId)) return R;
+	const int32 Index = BuiltFrom->FindBuildingIndex(BuildingId);
+	if (RoomJob.IsValid() || Index == INDEX_NONE) return nullptr;
+	RoomJob = MakeShared<FRoomJob, ESPMode::ThreadSafe>();
+	RoomJob->Room.BuildingId = BuildingId;
+	UE::Tasks::Launch(UE_SOURCE_LOCATION, [Job = RoomJob, Plan = BuiltFrom, Index, Vox = VoxelSizeCm]()
+	{
+		const double T0 = FPlatformTime::Seconds();
+		TownInterior::BuildRoom(*Plan, Index, Vox, Job->Room);
+		Job->Ms = (FPlatformTime::Seconds() - T0) * 1000.0;
+		Job->bDone = true;
+	});
+	return nullptr;
+}
+
+const TownPrison::FSite& UTownLifeSubsystem::GetPrison(int32 SiteId)
+{
+	if (SiteId != PrisonFor && BuiltFrom.IsValid())
+	{
+		PrisonFor = SiteId;
+		// Les rivieres : le plan des rues ne les connait pas, et le decor se posait dans l'eau.
+		TArray<FVector> Wet;
+		if (const AChunckManager* M = Manager.Get())
+		{
+			const double Half = 0.5 * FMath::Max(TownPrison::WidthCm, TownPrison::DepthCm) * UE_SQRT_2;
+			for (const FRiverTrace& R : M->GetGeneratedRivers())
+			{
+				for (int32 k = 0; k < R.Points.Num(); ++k)
+				{
+					const double Bed = R.WidthM.IsValidIndex(k) ? R.WidthM[k] * 50.0 : 500.0;
+					Wet.Emplace(R.Points[k].X * (double)VoxelSizeCm, R.Points[k].Y * (double)VoxelSizeCm, Bed + Half + 600.0);
+				}
+			}
+		}
+		PrisonSite = SiteId == INDEX_NONE ? TownPrison::FSite() : TownPrison::FindSite(*BuiltFrom, SiteId, VoxelSizeCm, Wet);
+		if (PrisonSite.bFound) UE_LOG(LogTownLife, Display, TEXT("INTERIEURS | decor du prevot en (%.0f m, %.0f m)"), PrisonSite.Cm.X / 100.0, PrisonSite.Cm.Y / 100.0);
+	}
+	return PrisonSite;
 }
 
```

### `Source/VoxelTownLifeModule/Private/TownLife/TownResidentActor.cpp` (modifié)

Se coucher, s'asseoir, porter un bandage.

```diff
--- avant
+++ apres
@@ -109,5 +109,7 @@
 void ATownResidentActor::Place(const FVector& Feet, float Yaw, float SpeedCmS, const FTownAct& Act, double RealSeconds, float Dt)
 {
-	SetActorTransform(FTransform(FRotator(0.f, Yaw + MeshYaw, 0.f), Feet, FVector(Scale)), false, nullptr, ETeleportType::TeleportPhysics);
+	// Couche : le corps bascule sur le dos, la tete a l'oppose de Yaw.
+	const FQuat Turn = Act.bLie ? FRotator(90.f, Yaw, 0.f).Quaternion() * FRotator(0.f, MeshYaw, 0.f).Quaternion() : FRotator(0.f, Yaw + MeshYaw, 0.f).Quaternion();
+	SetActorTransform(FTransform(Turn, Feet, FVector(Scale)), false, nullptr, ETeleportType::TeleportPhysics);
 
 	// Un petit personnage fait de plus petits pas : pour lui, la meme vitesse est deja une course.
@@ -125,4 +127,9 @@
 
 	FTownGesturePose Target = TownGesture::Sample(Act.Gesture, RealSeconds, Seed, Act.bMug);
+	if (Act.bSit)
+	{
+		Target.Sit = 1.f;
+		for (int32 s = 0; s < 2; ++s) Target.Hand[s].Z -= 38.0;   // les gestes sont decrits debout
+	}
 	if (Act.bLook)
 	{
@@ -154,4 +161,5 @@
 	Pose.Bend = FMath::Lerp(Pose.Bend, Want.Bend, KBody);
 	Pose.Twist = FMath::Lerp(Pose.Twist, Want.Twist, KBody);
+	Pose.Sit = FMath::Lerp(Pose.Sit, Want.Sit, KBody);
 	Pose.HeadYaw = FMath::Lerp(Pose.HeadYaw, Want.HeadYaw, KBody);
 	Pose.HeadPitch = FMath::Lerp(Pose.HeadPitch, Want.HeadPitch, KBody);
@@ -166,4 +174,30 @@
 	Pose.PropDir = (Pose.Prop == Want.Prop) ? FMath::Lerp(Pose.PropDir, Want.PropDir, (double)KHand).GetSafeNormal(UE_SMALL_NUMBER, Want.PropDir) : Want.PropDir;
 	Pose.Prop = Want.Prop;
+}
+
+void ATownResidentActor::SetWounds(uint8 Wounds)
+{
+	if (Wounds == WoundsShown) return;
+	WoundsShown = Wounds;
+	// Tete, torse, bras, jambe (EFightPart) : une bande de toile autour de l'os. Une egratignure ne se voit pas.
+	static const FName Bones[4] = { "head", "spine_03", "lowerarm_l", "calf_l" };
+	static const FVector Sizes[4] = { FVector(19.0, 21.0, 5.0), FVector(34.0, 40.0, 13.0), FVector(11.0, 11.0, 12.0), FVector(14.0, 14.0, 15.0) };
+	for (int32 k = 0; k < 4; ++k)
+	{
+		const int32 Severity = (Wounds >> (2 * k)) & 3;
+		if (Severity >= 2 && !Bandages[k] && Body->GetBoneIndex(Bones[k]) != INDEX_NONE)
+		{
+			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
+			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
+			C->SetStaticMesh(PropLook.Cylinder);
+			C->SetMaterial(0, PropLook.Cloth);
+			C->SetupAttachment(Body, Bones[k]);
+			C->RegisterComponent();
+			// Les os d'Unreal ont leur longueur sur X : la bande tourne autour.
+			C->SetRelativeTransform(FTransform(FRotator(90.f, 0.f, 0.f), FVector(k == 0 ? 11.0 : 8.0, 0.0, 0.0), Sizes[k] / 100.0));
+			Bandages[k] = C;
+		}
+		if (Bandages[k]) Bandages[k]->SetVisibility(Severity >= 2);
+	}
 }
 
```

### `Source/VoxelTownLifeModule/Public/TownLife/TownCrowd.h` (modifié)

L'afficheur des pièces, et les meubles.

```diff
--- avant
+++ apres
@@ -4,4 +4,5 @@
 #include "GameFramework/Actor.h"
 #include "TownLife/TownIdle.h"
+#include "TownLife/TownInterior.h"
 #include "TownLife/TownPopulation.h"
 #include "TownLife/TownResidentActor.h"
@@ -73,5 +74,5 @@
 
 UCLASS(NotPlaceable, Transient)
-class VOXELTOWNLIFEMODULE_API ATownCrowdActor : public AActor
+class VOXELTOWNLIFEMODULE_API ATownCrowdActor : public AActor, public IBodyWoundView
 {
 	GENERATED_BODY()
@@ -110,4 +111,11 @@
 	void UpdateSimTalks(const TArray<FSimTalkView>& Talks, const AChunckManager& Manager, double GameSeconds, double TimeScale, const TArray<FVector>& ViewersCm);
 	int32 NumSimTalkersShown() const { return TalkBodies.Num(); }
+	// PNJ, phase 9D (TownCrowdInside.cpp) : ceux qui sont dans les batiments proches, et le batiment du prevot.
+	void UpdateInside(const TArray<FTownRoomView>& Rooms, TFunctionRef<const FTownRoom*(int32)> RoomOf, const TownPrison::FSite& Prison, const TArray<FSimTalkView>& Talks,
+		const AChunckManager& Manager, double GameSeconds, double TimeScale, const TArray<FVector>& ViewersCm);
+	void ReleaseInside();
+	virtual void ShowWound(uint32 Npc, uint8 Part, uint8 Severity, uint8 Weapon) override;
+	FString DescribeInside() const;
+	void ResetInsideWorst() { InsideStats.WorstMs = 0.0; }
 	// Le haut de la tete de celui qui parle, sur cette machine (faux s'il n'est pas dessine) : pour y ecrire ce qu'il dit.
 	bool GetTalkerHead(uint32 Npc, FVector& OutCm) const;
@@ -247,4 +255,15 @@
 	TMap<uint32, FVector> TalkFeet;                                      // le haut de sa tete, cm
 	double TalkLastReal = 0.0;
+	// Phase 9D : dans les batiments.
+	struct FInsideStats { int32 Known = 0, Rooms = 0, People = 0, Simple = 0, Hidden = 0; double AvgMs = 0.0, WorstMs = 0.0; };
+	UPROPERTY() TMap<uint32, TObjectPtr<ATownResidentActor>> InsideBodies;
+	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Furniture;
+	TMap<uint32, FVector> InsideHeads;                                   // ceux qui se parlent a l'interieur : haut de la tete
+	TMap<uint32, uint8> ShownWounds;
+	TMap<int32, double> InsideSeen;                                      // batiment -> visible jusqu'a (secondes reelles)
+	FInsideStats InsideStats;
+	uint32 FurnitureKey = 0, InsideTurn = 0;
+	double InsideLastReal = 0.0;
+	void EnsureFurniture();
 	void GiveBack(ATownResidentActor* Actor);                           // rendu a la reserve de son sexe
 	bool bCharactersLoaded = false;
```

### `Source/VoxelTownLifeModule/Public/TownLife/TownGesture.h` (modifié)

Leurs noms, et `Sit`.

```diff
--- avant
+++ apres
@@ -35,4 +35,10 @@
 	Reap,        // moissonne a la faucille, courbe
 	SheafCarry,  // rentre de la moisson, une gerbe sur l'epaule
+	// Phase 9D, dans les batiments :
+	Eat,         // assis, porte le pain a sa bouche
+	Craft,       // travaille sur un etabli
+	Nurse,       // penche sur un malade
+	Slump,       // assis, abattu
+	Pilloried,   // debout, les mains a hauteur du cou, tete basse
 };
 
@@ -43,4 +49,5 @@
 	float Bend = 0.f;        // degres : dos penche en avant
 	float Twist = 0.f;       // degres : buste tourne vers la droite
+	float Sit = 0.f;         // 1 : assis sur un tabouret de 45 cm
 	float HeadYaw = 0.f;     // degres, vers la droite
 	float HeadPitch = 0.f;   // degres, vers le haut
```

### `Source/VoxelTownLifeModule/Public/TownLife/TownInterior.h` (nouveau fichier)

Les données, et `IBodyWoundView`.

```diff
--- avant
+++ apres
@@ -0,0 +1,85 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "Sim/SimInteriorView.h"
+
+struct FBuildingDesc;
+struct FSettlementPlan;
+
+// =====================================================================
+//  PNJ, phase 9D : ou se tenir dans un batiment.
+//
+//  Les places se lisent dans les voxels du PLAN (FSettlementPlan::MaterialAt, lecture seule, hors du fil principal) : sol
+//  plein, 2 m d'air au-dessus, des murs autour, 80 cm entre deux places, 24 au plus, toujours dans le meme ordre. La place
+//  d'une personne est son rang parmi les occupants. Sans place, elle reste cachee : jamais personne dans un mur.
+// =====================================================================
+struct FTownSpot
+{
+	FVector Cm = FVector::ZeroVector;   // les pieds
+	float   Yaw = 0.f;                  // il regarde vers le milieu de la piece
+	float   LieYaw = 0.f;               // couche : la direction de ses pieds
+	bool    bCanLie = false;            // 1,8 m libres
+};
+
+struct FTownRoom
+{
+	int32 BuildingId = 0;
+	FBox  BoxCm = FBox(ForceInit);
+	TArray<FTownSpot> Spots;
+};
+
+// Une piece et ses occupants, telle que le serveur la donne a CE joueur. Kind : 0 un batiment, 1 celui du prevot.
+struct FTownRoomView
+{
+	int32 BuildingId = 0;
+	uint8 Kind = 0;
+	uint8 Type = 0;                     // EBuildingType : quels meubles
+	TArray<FSimInsideView> People;
+};
+
+// Le batiment du prevot : un decor provisoire, sans un seul voxel modifie. Tailles et noms : Docs/PNJ_phase9_prevote.md.
+namespace TownPrison
+{
+	constexpr int32 NumCells = 4;
+	constexpr double WidthCm = 1200.0, DepthCm = 900.0;      // X, Y du decor
+
+	struct FSite { bool bFound = false; FVector Cm = FVector::ZeroVector; float Yaw = 0.f; };
+	/** Un emplacement libre pres du centre du village. Le meme sur toutes les machines : il ne depend que du plan. */
+	VOXELTOWNLIFEMODULE_API FSite FindSite(const FSettlementPlan& Plan, int32 SiteId, int32 VoxCm, TConstArrayView<FVector> WetCm = {});   // WetCm : X, Y, rayon a eviter (rivieres)
+	/** Points d'ancrage, dans le repere du decor (cm). Rank : quel prisonnier, quel spectateur. */
+	VOXELTOWNLIFEMODULE_API FTownSpot Anchor(EInsidePosture Posture, int32 Rank);
+	/** Boites du decor : centre, taille, materiau (0 bois, 1 fer, 2 paille, 3 pierre). bClosed : la porte de la salle. */
+	struct FPiece { FVector Center, Size; uint8 Look; };
+	VOXELTOWNLIFEMODULE_API void Pieces(bool bClosed, TArray<FPiece>& Out);
+}
+
+enum class EHardScenes : uint8 { Hidden = 0, Suggested = 1, Shown = 2 };
+
+namespace TownInterior
+{
+	constexpr int32  MaxSpots = 24;         // une taverne pleine un soir de fete
+	constexpr int32  MaxPeople = 40;         // [D]
+	constexpr double ShowCm = 5000.0;        // [D] 50 m
+	constexpr double SendCm = 6000.0;        // [D] le serveur n'envoie rien au-dela
+
+	/** Pur. Solid(x, y, z) dans le repere du plan : 1 plein, 0 air du batiment, -1 dehors. Places en voxels du plan. */
+	struct FRawSpot { FIntVector Vox; bool bLieX = false, bLieY = false; };
+	VOXELTOWNLIFEMODULE_API void FindSpots(const FIntPoint& Min, const FIntPoint& Size, int32 FloorZ, int32 VoxCm, TFunctionRef<int32(int32, int32, int32)> Solid, TArray<FRawSpot>& Out);
+	/** Le meme calcul pour un batiment du plan. Peut tourner hors du fil principal : le plan est constant. */
+	VOXELTOWNLIFEMODULE_API void BuildRoom(const FSettlementPlan& Plan, int32 BuildingIndex, int32 VoxCm, FTownRoom& Out);
+	/** Pur : cette scene dure se montre-t-elle a ce niveau ? */
+	VOXELTOWNLIFEMODULE_API bool IsShown(EInsidePosture Posture, EHardScenes Level);
+	/** Le reglage de CE joueur, garde dans ses reglages de jeu. Il ne change ni la simulation, ni ce que voient les autres. */
+	VOXELTOWNLIFEMODULE_API EHardScenes GetHardScenes();
+	VOXELTOWNLIFEMODULE_API void SetHardScenes(EHardScenes Level);
+}
+
+/** Phase 9D : montrer une plaie sur un habitant. Le futur combat s'y branchera. Chaque machine, a l'ecran seulement.
+ *  Npc : FNpcId. Part : EFightPart (0 tete, 1 torse, 2 bras, 3 jambe). Severity : 0 rien, 1 legere, 2 forte, 3 grave.
+ *  Weapon : EFightWeapon, 0 si inconnue. */
+class IBodyWoundView
+{
+public:
+	virtual ~IBodyWoundView() = default;
+	virtual void ShowWound(uint32 Npc, uint8 Part, uint8 Severity, uint8 Weapon) = 0;
+};
```

### `Source/VoxelTownLifeModule/Public/TownLife/TownLifeSubsystem.h` (modifié)

Ce cache.

```diff
--- avant
+++ apres
@@ -6,4 +6,5 @@
 #include "Sim/SimFieldView.h"
 #include "Sim/SimTalkView.h"
+#include "TownLife/TownInterior.h"
 #include "TownLifeSubsystem.generated.h"
 
@@ -90,4 +91,11 @@
 	void SetSimTalks(const TArray<FSimTalkView>& Talks) { SimTalks = Talks; }
 	int32 GetSimSiteId() const { return SimSiteId; }
+	// Phase 9D : les batiments proches de CE joueur et ceux qui y sont (ANpcInsideActor).
+	void SetSimRooms(const TArray<FTownRoomView>& Rooms) { SimRooms = Rooms; }
+	const TArray<FTownRoomView>& GetSimRooms() const { return SimRooms; }
+	// Les places d'un batiment. Nul tant qu'elles se calculent (hors du fil principal, un batiment a la fois). Marche aussi
+	// sur un serveur sans ecran : c'est la qu'il choisit qui se parle ou.
+	const FTownRoom* GetRoom(int32 BuildingId);
+	const TownPrison::FSite& GetPrison(int32 SiteId);
 	const FSimFieldView& GetSimView() const { return SimView; }
 
@@ -134,4 +142,11 @@
 	TArray<FSimTalkView> SimTalks;
 	int32 SimSiteId = INDEX_NONE;
+	TArray<FTownRoomView> SimRooms;
+	struct FRoomJob { FTownRoom Room; double Ms = 0.0; TAtomic<bool> bDone{ false }; };
+	TSharedPtr<FRoomJob, ESPMode::ThreadSafe> RoomJob;
+	TMap<int32, FTownRoom> RoomCache;
+	const FSettlementPlan* RoomPlan = nullptr;               // le plan d'ou viennent ces places
+	TownPrison::FSite PrisonSite;
+	int32 PrisonFor = INDEX_NONE;
 	TArray<uint32> SimClaimed;                               // paysans du site caches par nous (pas ceux d'un combattant)
 	int32 SimClaimedSite = INDEX_NONE;
```

### `Source/VoxelTownLifeModule/Public/TownLife/TownResidentActor.h` (modifié)

Les trois options.

```diff
--- avant
+++ apres
@@ -19,4 +19,6 @@
 	ETownGesture Gesture = ETownGesture::None;
 	bool bMug = false;                       // une chope a la main
+	bool bSit = false;                       // assis sur un tabouret (phase 9D)
+	bool bLie = false;                       // couche sur le dos : Feet = ses pieds, Yaw = ou ils pointent
 	bool bLook = false;                      // il tourne la tete vers LookAt
 	FVector LookAt = FVector::ZeroVector;    // cm, monde
@@ -59,4 +61,6 @@
 	UFUNCTION(BlueprintPure, Category = "Vie des villes") int32 GetResidentIndex() const { return ResidentIndex; }
 	USkeletalMeshComponent* GetBody() const { return Body; }
+	// Phase 9D : un bandage par partie du corps blessee (2 bits par EFightPart). 0 : aucun.
+	void SetWounds(uint8 Wounds);
 
 private:
@@ -64,4 +68,7 @@
 	UPROPERTY() TObjectPtr<UStaticMeshComponent> PropShaft;   // le manche, la hampe ou la chope
 	UPROPERTY() TObjectPtr<UStaticMeshComponent> PropTip;     // le fer
+
+	UPROPERTY() TObjectPtr<UStaticMeshComponent> Bandages[4];
+	uint8 WoundsShown = 0;
 
 	enum class EGait : uint8 { Idle, Walk, Run };   // dans l'ordre des animations de UTownAnimInstance
```
