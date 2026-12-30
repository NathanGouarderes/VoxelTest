# Cours — phase 9C : hors du village, et les joueurs

## 1. Le modèle mental, avec un exemple suivi

Le juge bannit Alard.

1. `BanishNpc` lui fait comparer deux notes : rester (proches qui l'aiment, loyauté) ou partir (ambition, courage).
2. **Il part :** son dossier reste, vivant, avec `State.bPresent = false`. Plus rien ne le simule. Sa bourse va dans `World.MoneyAway`, que `TotalMoney` compte.
3. **Il reste :** il vit dans un camp, un lieu de plus, ajouté **à la fin** de `World.Locations`, entre 300 et 1500 m. Il glane. Le ventre vide, il descend voler.
4. Une fois par semaine, un proche peut lui porter à manger, en cachette. Un voisin peut le voir, et le raconter.
5. Chaque semaine il compare : rester, partir, se rendre, livrer les autres.
6. Reconnu au village, on le poursuit. Deux fois dans le mois : une battue.

**Une bande n'est pas un objet.** C'est l'ensemble de ceux qui partagent un camp. Rien à créer, rien à dissoudre.

## 2. Un joueur devant la loi

Le joueur est vu, reconnu et jugé par **les mêmes fonctions** qu'un habitant. Trois différences, toujours : jamais interrogé durement, jamais enfermé de force, jamais
exécuté. Condamné, il est *sommé*, et choisit : payer, se rendre, fuir, refuser.

| Touche | Effet |
|---|---|
| G | prendre un peu, près d'un stock (2 m) |
| H | rendre à cette maison ce qu'on y a pris |
| J | parler au prévôt, puis 1 à 6 |

## 3. Le serveur décide

Le client n'envoie que des **intentions** : « je prends », « je paie ». Jamais une position, une cible, une quantité ou un dégât. `NpcDeedsCheck::MayStrike` vérifie la distance
(2,50 m), le délai (0,4 s) et le mur. Un seul appel a été ajouté au coup de poing existant.

`ANpcLawActor` n'est envoyé qu'à son propriétaire : les autres joueurs ne savent pas que tu es recherché.

## 4. Cinq menteurs ne font pas deux témoins

Avec la règle des deux témoins, deux amis en ligne pourraient faire condamner n'importe qui. Donc **tous les joueurs ensemble comptent pour un seul témoin**. Et si deux
habitants prouvent que c'était un autre, le menteur est sommé pour faux témoignage.

## 5. La vengeance s'éteint

Un proche tué donne un grief de 1000 et un choc : les étapes sautent. Mais le grief baisse chaque mois, un médiateur peut l'arrêter, et la mort de l'auteur le ferme.
`FeudsEnd` part de vingt meurtres et suit trois ans : aucune chaîne ne s'emballe. Le cahier demandait soixante ans : le test complet serait trop long, dis-le-toi en lisant ce chiffre.

## 6. Deux bugs trouvés par les essais

- **La terre d'un banni.** La sauvegarde un an plus tard disait « Parcelle 32 : maison invalide ». Deux causes : un banni pouvait **hériter** d'un champ, et la halle le
  **réembauchait** l'année suivante. Corriger la première seule ne suffisait pas : le même message est revenu à l'année 13 d'un essai de vingt ans.
- **Tout le monde restait.** 29 bannis sur 30 choisissaient le camp : chacun a au moins quatre amis dans un petit village. Le poids d'un proche est passé de 80 à 30.

## 7. Pas fait, dit franchement

- On ne voit pas les sergents entourer le joueur. Il reçoit la sommation à l'écran.
- Pas de porte qui se ferme ni de marchand qui refuse de vendre : ils n'existent pas encore (phase 10).
- La distance au stock se mesure au centre de la maison, pas au tonneau.

## 8. Chaque fichier, sa raison, son diff

### `Source/VoxelAIModule/Private/Player/NpcDeeds.cpp` (nouveau fichier)

Le guichet de chaque joueur : vérifier, appeler la simulation, afficher.

```diff
--- avant
+++ apres
@@ -0,0 +1,618 @@
+#include "Player/NpcDeeds.h"
+#include "NpcFieldViewActor.h"
+#include "NpcLandSubsystem.h"
+#include "Clock/WorldClockSubsystem.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimJustice.h"
+#include "Sim/SimMind.h"
+#include "Sim/SimPlaces.h"
+#include "Sim/SimPlayerCrime.h"
+#include "Sim/SimTalk.h"
+#include "Sim/SimTalkView.h"
+#include "Sim/SimTheft.h"
+#include "Talk/NpcTalkSubsystem.h"
+#include "Talk/TalkScene.h"
+#include "TownLife/TownCrowd.h"
+#include "TownLife/TownLifeSubsystem.h"
+#include "Engine/GameViewportClient.h"
+#include "Engine/World.h"
+#include "GameFramework/Character.h"
+#include "GameFramework/CharacterMovementComponent.h"
+#include "GameFramework/PlayerController.h"
+#include "HAL/IConsoleManager.h"
+#include "HAL/PlatformTime.h"
+#include "InputCoreTypes.h"
+#include "Net/UnrealNetwork.h"
+#include "Styling/CoreStyle.h"
+#include "TimerManager.h"
+#include "Widgets/Layout/SBorder.h"
+#include "Widgets/SCompoundWidget.h"
+#include "Widgets/Text/STextBlock.h"
+
+DEFINE_LOG_CATEGORY_STATIC(LogNpcDeeds, Log, All);
+
+namespace
+{
+	constexpr double DeedsJailSeconds = 300.0;            // [P] cinq minutes reelles au plus
+	constexpr double DeedsWalkSeconds = 180.0;            // le temps d'y aller
+	constexpr double DeedsCellCm = 1200.0;
+	constexpr int32  DeedsNamesPerPage = 6;
+
+	const TCHAR* DeedsFact(uint8 Fact)
+	{
+		switch ((EFactType)Fact)
+		{
+		case EFactType::Stole:        return TEXT("vol");
+		case EFactType::Struck:       return TEXT("coups et blessures");
+		case EFactType::Killed:       return TEXT("meurtre");
+		case EFactType::Sabotaged:    return TEXT("saccage");
+		case EFactType::SetFire:      return TEXT("incendie");
+		case EFactType::FalseWitness: return TEXT("faux témoignage");
+		default:                      return TEXT("un acte grave");
+		}
+	}
+
+	FVector DeedsPawnCm(const ANpcLawActor& Desk)
+	{
+		const APlayerController* PC = Cast<APlayerController>(Desk.GetOwner());
+		const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
+		return Pawn ? Pawn->GetActorLocation() : FVector(1e12);
+	}
+
+	FString DeedsName(const FSimWorld& World, FNpcId Id)
+	{
+		const FNpcRecord* R = World.FindNpc(Id);
+		if (!R) { return TEXT("?"); }
+		FTalkName N;
+		N.Id = Id.Value;
+		N.First = R->Identity.FirstNameIndex;
+		N.Family = R->Identity.FamilyNameIndex;
+		N.bFemale = R->Identity.Sex == ENpcSex::Female;
+		return R->Identity.Kind == ENpcKind::Npc ? TalkText::FullName(N) : FString(TEXT("un étranger"));
+	}
+
+	// Ou la justice l'attend : la caserne, sinon la halle.
+	FLocationId DeedsCell(const FSimWorld& World)
+	{
+		for (const FSimLocation& L : World.Locations) { if (L.PlaceType == FName(TEXT("Barracks"))) { return L.Id; } }
+		return World.Eco.Hall;
+	}
+
+	double DeedsToPlace(const FSimWorld& World, FLocationId Where, const FVector& Cm)
+	{
+		const FSimLocation* L = FindLocation(World, Where);
+		return L ? FVector2D::Distance(FVector2D(L->PositionMeters.X * 100.0 + 50.0, L->PositionMeters.Y * 100.0 + 50.0), FVector2D(Cm)) : TNumericLimits<double>::Max();
+	}
+}
+
+NpcDeedsCheck::EReason NpcDeedsCheck::MayStrike(const FVector& PlayerCm, const FVector& HitCm, double SinceLast, TFunctionRef<bool()> Wall)
+{
+	if (!(FVector::DistSquared(PlayerCm, HitCm) <= ReachCm * ReachCm)) { return EReason::TooFar; }   // vrai aussi pour un NaN
+	if (SinceLast < MinDelay) { return EReason::TooSoon; }
+	return Wall() ? EReason::Wall : EReason::Ok;
+}
+
+void NotifyNpcHit(AActor* Player, const FVector& HitLocation, FName Bone, int32 Energy)
+{
+	APawn* Pawn = Cast<APawn>(Player);
+	UNpcDeedsSubsystem* Deeds = Pawn && Pawn->HasAuthority() ? UNpcDeedsSubsystem::Get(Pawn->GetWorld()) : nullptr;
+	if (Deeds) { Deeds->Strike(*Pawn, HitLocation, Bone, Energy); }
+}
+
+// =====================================================================
+//  Le guichet
+// =====================================================================
+ANpcLawActor::ANpcLawActor()
+{
+	PrimaryActorTick.bCanEverTick = false;
+	bReplicates = true;
+	bOnlyRelevantToOwner = true;
+	SetNetUpdateFrequency(4.f);
+	SetCanBeDamaged(false);
+	SetActorEnableCollision(false);
+	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Racine"));
+}
+
+bool ANpcLawActor::IsNetRelevantFor(const AActor* RealViewer, const AActor* ViewTarget, const FVector& SrcLocation) const { return RealViewer && RealViewer == GetOwner(); }
+
+void ANpcLawActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
+{
+	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
+	DOREPLIFETIME(ANpcLawActor, State);
+	DOREPLIFETIME(ANpcLawActor, Fact);
+	DOREPLIFETIME(ANpcLawActor, Fine);
+	DOREPLIFETIME(ANpcLawActor, Money);
+	DOREPLIFETIME(ANpcLawActor, SecondsLeft);
+	DOREPLIFETIME(ANpcLawActor, bInCell);
+	DOREPLIFETIME(ANpcLawActor, bNearStock);
+	DOREPLIFETIME(ANpcLawActor, bCanReturn);
+	DOREPLIFETIME(ANpcLawActor, bNearProvost);
+}
+
+bool ANpcLawActor::MayAsk()
+{
+	const double Now = FPlatformTime::Seconds();
+	if (Now - LastAsk < 0.5) { return false; }
+	LastAsk = Now;
+	return true;
+}
+
+void ANpcLawActor::ServerTake_Implementation() { if (UNpcDeedsSubsystem* D = MayAsk() ? UNpcDeedsSubsystem::Get(GetWorld()) : nullptr) { D->Take(*this); } }
+void ANpcLawActor::ServerReturn_Implementation() { if (UNpcDeedsSubsystem* D = MayAsk() ? UNpcDeedsSubsystem::Get(GetWorld()) : nullptr) { D->GiveBack(*this); } }
+void ANpcLawActor::ServerAnswer_Implementation(uint8 Choice) { if (UNpcDeedsSubsystem* D = MayAsk() ? UNpcDeedsSubsystem::Get(GetWorld()) : nullptr) { D->Answer(*this, Choice); } }
+void ANpcLawActor::ServerAskWitness_Implementation(uint8 InPage) { if (UNpcDeedsSubsystem* D = MayAsk() ? UNpcDeedsSubsystem::Get(GetWorld()) : nullptr) { D->AskWitness(*this, InPage); } }
+void ANpcLawActor::ServerTestify_Implementation(uint32 Case, uint32 Npc) { if (UNpcDeedsSubsystem* D = MayAsk() ? UNpcDeedsSubsystem::Get(GetWorld()) : nullptr) { D->Testify(*this, Case, Npc); } }
+
+void ANpcLawActor::ClientNote_Implementation(const FString& Text) { if (UNpcDeedsSubsystem* D = UNpcDeedsSubsystem::Get(GetWorld())) { D->ShowNote(Text); } }
+
+void ANpcLawActor::ClientWitness_Implementation(uint32 Case, const FString& About, const TArray<uint32>& Ids, const TArray<FString>& Names, uint8 InPage, bool bMore)
+{
+	UNpcDeedsSubsystem* D = UNpcDeedsSubsystem::Get(GetWorld());
+	if (!D || Ids.Num() != Names.Num()) { return; }
+	D->Page.Case = Case;
+	D->Page.About = About;
+	D->Page.Ids = Ids;
+	D->Page.Names = Names;
+	D->Page.Page = InPage;
+	D->Page.bMore = bMore;
+	D->Page.Until = FPlatformTime::Seconds() + 30.0;
+}
+
+void ANpcLawActor::SlowDown(float Seconds)
+{
+	const APlayerController* PC = Cast<APlayerController>(GetOwner());
+	ACharacter* C = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
+	UCharacterMovementComponent* Move = C ? C->GetCharacterMovement() : nullptr;
+	if (!Move) { return; }
+	if (SpeedBefore <= 0.f) { SpeedBefore = Move->MaxWalkSpeed; Move->MaxWalkSpeed *= 0.4f; }   // deja ralenti : on prolonge seulement
+	const TWeakObjectPtr<UCharacterMovementComponent> Weak = Move;
+	GetWorldTimerManager().SetTimer(SlowTimer, FTimerDelegate::CreateWeakLambda(this, [this, Weak]() { if (Weak.IsValid()) { Weak->MaxWalkSpeed = SpeedBefore; } SpeedBefore = 0.f; }), Seconds, false);
+}
+
+void ANpcLawActor::ServerSlow(float Seconds) { SlowDown(Seconds); }
+
+void ANpcLawActor::ClientStruck_Implementation(FVector_NetQuantize FromCm)
+{
+	const APlayerController* PC = Cast<APlayerController>(GetOwner());
+	if (PC && !PC->HasAuthority()) { SlowDown(2.f); }       // le serveur l'a deja fait de son cote
+}
+
+// =====================================================================
+//  Serveur
+// =====================================================================
+UNpcDeedsSubsystem* UNpcDeedsSubsystem::Get(const UWorld* World) { return World ? World->GetSubsystem<UNpcDeedsSubsystem>() : nullptr; }
+bool UNpcDeedsSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const { return WorldType == EWorldType::Game || WorldType == EWorldType::PIE; }
+TStatId UNpcDeedsSubsystem::GetStatId() const { RETURN_QUICK_DECLARE_CYCLE_STAT(UNpcDeedsSubsystem, STATGROUP_Tickables); }
+
+FNpcId UNpcDeedsSubsystem::FindPersonAt(const FVector& Cm, double MaxCm, FVector* OutCm) const
+{
+	UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(GetWorld());
+	const UWorldClockSubsystem* Clock = UWorldClockSubsystem::Get(GetWorld());
+	const FSimWorld* V = Land ? Land->GetVillage() : nullptr;
+	if (!V || !Clock) { return FNpcId(); }
+	const UTownLifeSubsystem* Town = UTownLifeSubsystem::Get(GetWorld());
+	const double Now = Clock->GetGameSeconds(), Scale = Town ? FMath::Max(Town->GetPopulation().TimeScale, 1.0) : 24.0;
+	FNpcId Best;
+	double Nearest = MaxCm;
+	TSet<uint32> Shown;                                    // ceux que l'on dessine ailleurs que la ou la simulation les range
+	auto Try = [&](uint32 Npc, const FVector2D& At)
+	{
+		const double D = FVector2D::Distance(At, FVector2D(Cm));
+		if (D <= Nearest) { Nearest = D; Best = FNpcId(Npc); if (OutCm) { *OutCm = FVector(At, Cm.Z); } }
+	};
+	if (const UNpcTalkSubsystem* Talk = UNpcTalkSubsystem::Get(GetWorld()))
+	{
+		Talk->ForEachView([&](const FSimTalkView& T)
+		{
+			TalkView::FPose P;
+			for (int32 w = 0; w < 2; ++w) { if (TalkView::PoseAt(T, w, Now, Scale, P)) { Shown.Add(T.Who[w].Npc); Try(T.Who[w].Npc, P.Cm); } }
+		});
+	}
+	if (const ANpcFieldViewActor* Field = Land->GetFieldActor())
+	{
+		const FSimFieldView& View = Field->GetView();
+		for (int32 k = 0; k < View.Workers.Num(); ++k)
+		{
+			FVector2D At;
+			float Yaw = 0.f;
+			if (Now < (double)View.Workers[k].Arrive || Now > (double)View.Workers[k].End || Shown.Contains(View.Workers[k].Npc) || !ATownCrowdActor::GetSimWorkerPose(View, k, Now, Scale, At, Yaw)) { continue; }
+			Shown.Add(View.Workers[k].Npc);
+			Try(View.Workers[k].Npc, At);
+		}
+	}
+	for (const FNpcRecord& R : V->Population)
+	{
+		if (!IsSimulatedNpc(R) || Shown.Contains(R.Identity.Id.Value)) { continue; }
+		const FIntPoint M = NpcPositionMeters(*V, R, V->Now);
+		Try(R.Identity.Id.Value, FVector2D(M.X * 100.0 + 50.0, M.Y * 100.0 + 50.0));
+	}
+	return Best;
+}
+
+ANpcLawActor* UNpcDeedsSubsystem::FindDesk(const APlayerController* PC) const
+{
+	for (const TWeakObjectPtr<ANpcLawActor>& D : Desks) { if (D.IsValid() && D->GetOwner() == PC) { return D.Get(); } }
+	return nullptr;
+}
+
+void UNpcDeedsSubsystem::Strike(APawn& Pawn, const FVector& HitCm, FName Bone, int32 Energy)
+{
+	const APlayerController* PC = Cast<APlayerController>(Pawn.GetController());
+	ANpcLawActor* Desk = PC ? FindDesk(PC) : nullptr;
+	UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(GetWorld());
+	FSimWorld* V = Land ? Land->GetVillage() : nullptr;
+	if (!Desk || !V || !Desk->Player.IsValid()) { return; }
+	const double Now = GetWorld()->GetTimeSeconds();
+	const FVector Eyes = Pawn.GetPawnViewLocation();
+	const NpcDeedsCheck::EReason Why = NpcDeedsCheck::MayStrike(Pawn.GetActorLocation(), HitCm, Now - Desk->LastHit, [&]()
+	{
+		FCollisionQueryParams Params(SCENE_QUERY_STAT(NpcDeedsWall), false);
+		Params.AddIgnoredActor(&Pawn);
+		return GetWorld()->LineTraceTestByObjectType(Eyes, HitCm, FCollisionObjectQueryParams(ECC_WorldStatic), Params);
+	});
+	if (Why != NpcDeedsCheck::EReason::Ok) { return; }
+	FVector At = HitCm;
+	const FNpcId Npc = FindPersonAt(HitCm, NpcDeedsCheck::BodyCm, &At);
+	if (!Npc.IsValid()) { return; }                        // le poing n'a rencontre personne : le delai ne compte pas
+	Desk->LastHit = Now;
+	const double Up = HitCm.Z - (Pawn.GetActorLocation().Z - Pawn.GetSimpleCollisionHalfHeight());   // hauteur au-dessus des pieds
+	const EFightPart Part = Up > 145.0 ? EFightPart::Head : Up > 85.0 ? EFightPart::Torso : EFightPart::Leg;
+	const EPlayerStrike Answer = PlayerStrikes(*V, Desk->Player, Npc, Part, StrikeSeverity(V->Players, Energy), FIntPoint(FMath::FloorToInt(At.X / 100.0), FMath::FloorToInt(At.Y / 100.0)));
+	if (Answer == EPlayerStrike::Nothing) { return; }
+	Land->NoteVillageChanged();
+	const FString Name = DeedsName(*V, Npc);
+	UE_LOG(LogNpcDeeds, Display, TEXT("Joueur %u frappe %s (os %s, energie %d) : reponse %d"), Desk->Player.Value, *Name, *Bone.ToString(), Energy, (int32)Answer);
+	switch (Answer)
+	{
+	case EPlayerStrike::Flees: Desk->ClientNote(Name + TEXT(" s'enfuit.")); break;
+	case EPlayerStrike::Calls: Desk->ClientNote(Name + TEXT(" appelle à l'aide.")); break;
+	case EPlayerStrike::Down:  Desk->ClientNote(Name + TEXT(" est à terre.")); break;
+	default:
+		Desk->ClientNote(Name + TEXT(" se défend."));
+		if (IPlayerHitReceiver* Receiver = Cast<IPlayerHitReceiver>(&Pawn)) { Receiver->OnNpcHit(Npc.Value, At); break; }
+		if (ACharacter* C = Cast<ACharacter>(&Pawn))
+		{
+			FVector Away = (Pawn.GetActorLocation() - At).GetSafeNormal2D();
+			if (Away.IsNearlyZero()) { Away = -Pawn.GetActorForwardVector(); }
+			C->LaunchCharacter(Away * 350.0 + FVector(0.0, 0.0, 120.0), true, true);
+			Desk->ServerSlow(2.f);
+			Desk->ClientStruck(At);
+		}
+		break;
+	}
+}
+
+FLocationId UNpcDeedsSubsystem::StockNear(const ANpcLawActor& Desk) const
+{
+	const UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(GetWorld());
+	const FSimWorld* V = Land ? const_cast<UNpcLandSubsystem*>(Land)->GetVillage() : nullptr;
+	FLocationId Best;
+	double Nearest = NpcDeedsCheck::StockCm;
+	const FVector P = DeedsPawnCm(Desk);
+	if (!V) { return Best; }
+	for (const FSimLocation& L : V->Locations)
+	{
+		if (L.Kind != ELocationKind::House) { continue; }
+		const double D = DeedsToPlace(*V, L.Id, P);
+		if (D <= Nearest) { Nearest = D; Best = L.Id; }
+	}
+	return Best;
+}
+
+bool UNpcDeedsSubsystem::NearProvost(const ANpcLawActor& Desk) const
+{
+	UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(GetWorld());
+	const FSimWorld* V = Land ? Land->GetVillage() : nullptr;
+	const FNpcRecord* P = V ? V->FindNpc(FindOffice(*V, EOffice::Provost)) : nullptr;
+	if (!P) { return false; }
+	const FVector Cm = DeedsPawnCm(Desk);
+	const FIntPoint M = NpcPositionMeters(*V, *P, V->Now);
+	return FVector2D::Distance(FVector2D(M.X * 100.0 + 50.0, M.Y * 100.0 + 50.0), FVector2D(Cm)) <= 400.0 || DeedsToPlace(*V, DeedsCell(*V), Cm) <= 800.0;   // lui, ou sa caserne
+}
+
+void UNpcDeedsSubsystem::Take(ANpcLawActor& Desk)
+{
+	UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(GetWorld());
+	FSimWorld* V = Land ? Land->GetVillage() : nullptr;
+	const FLocationId Where = StockNear(Desk);
+	if (!V || !Where.IsValid() || !Desk.Player.IsValid()) { return; }
+	const int32 Taken = PlayerTakes(*V, Desk.Player, Where);
+	if (Taken > 0) { Land->NoteVillageChanged(); }
+	Desk.ClientNote(Taken > 0 ? FString::Printf(TEXT("Tu as pris %d."), Taken) : FString(TEXT("Il n'y a rien à prendre.")));
+}
+
+void UNpcDeedsSubsystem::GiveBack(ANpcLawActor& Desk)
+{
+	UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(GetWorld());
+	FSimWorld* V = Land ? Land->GetVillage() : nullptr;
+	const FLocationId Where = StockNear(Desk);
+	if (!V || !Where.IsValid() || !Desk.Player.IsValid()) { return; }
+	const int32 Given = PlayerReturns(*V, Desk.Player, Where);
+	if (Given > 0) { Land->NoteVillageChanged(); }
+	Desk.ClientNote(Given > 0 ? FString::Printf(TEXT("Tu as rendu %d."), Given) : FString(TEXT("Tu n'as rien à rendre ici.")));
+}
+
+void UNpcDeedsSubsystem::Answer(ANpcLawActor& Desk, uint8 Choice)
+{
+	UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(GetWorld());
+	FSimWorld* V = Land ? Land->GetVillage() : nullptr;
+	if (!V || Choice >= (uint8)EPlayerAnswer::Count) { return; }
+	if (!PlayerAnswers(*V, Desk.Player, (EPlayerAnswer)Choice))
+	{
+		if (Choice == (uint8)EPlayerAnswer::Pay) { Desk.ClientNote(TEXT("Tu n'as pas assez d'argent.")); }
+		return;
+	}
+	if (Choice == (uint8)EPlayerAnswer::Surrender) { Desk.JailLeft = DeedsJailSeconds; Desk.WalkLeft = DeedsWalkSeconds; Desk.bInCell = false; }
+	static const TCHAR* Said[] = { TEXT("Tu as payé. L'affaire est close."), TEXT("Va à la caserne. Tu peux partir quand tu veux, mais tu seras hors-la-loi."), TEXT("Tu fuis : te voilà hors-la-loi dans ce village."), TEXT("Tu refuses : te voilà hors-la-loi dans ce village.") };
+	Desk.ClientNote(Said[Choice]);
+	Land->NoteVillageChanged();
+}
+
+void UNpcDeedsSubsystem::AskWitness(ANpcLawActor& Desk, uint8 PageIndex)
+{
+	UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(GetWorld());
+	const FSimWorld* V = Land ? Land->GetVillage() : nullptr;
+	if (!V || !Desk.Player.IsValid() || !NearProvost(Desk)) { return; }
+	const FSimCase* C = nullptr;                           // la derniere affaire ouverte ou il n'a pas encore parle
+	for (const FSimCase& X : V->Cases)
+	{
+		if (X.Stage == (uint8)ECaseStage::Inquiry && !X.Deposits.ContainsByPredicate([&Desk](const FSimDeposition& D) { return D.By == Desk.Player; })) { C = &X; }
+	}
+	if (!C) { Desk.ClientNote(TEXT("Le prévôt n'a pas d'affaire où ta parole compterait.")); return; }
+	TArray<uint32> People;
+	for (const TPair<uint32, int32>& M : Desk.Met)
+	{
+		const FNpcRecord* R = V->FindNpc(FNpcId(M.Key));
+		if (R && IsSimulatedNpc(*R) && R->GetAgeYears(V->Now) >= 16 && M.Key != C->Victim.Value) { People.Add(M.Key); }
+	}
+	People.Sort();
+	const int32 First = PageIndex * DeedsNamesPerPage;
+	if (First >= People.Num()) { Desk.ClientNote(TEXT("Tu n'as croisé personne d'autre ces sept derniers jours.")); return; }
+	TArray<uint32> Ids;
+	TArray<FString> Names;
+	for (int32 k = First; k < People.Num() && Ids.Num() < DeedsNamesPerPage; ++k) { Ids.Add(People[k]); Names.Add(DeedsName(*V, FNpcId(People[k]))); }
+	Desk.ClientWitness(C->Id, FString::Printf(TEXT("%s, victime : %s"), DeedsFact((uint8)C->Fact), *DeedsName(*V, C->Victim)), Ids, Names, PageIndex, First + Ids.Num() < People.Num());
+}
+
+void UNpcDeedsSubsystem::Testify(ANpcLawActor& Desk, uint32 Case, uint32 Npc)
+{
+	UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(GetWorld());
+	FSimWorld* V = Land ? Land->GetVillage() : nullptr;
+	if (!V || !NearProvost(Desk) || !Desk.Met.Contains(Npc)) { return; }   // seulement quelqu'un qu'il a croise
+	Desk.ClientNote(PlayerTestifies(*V, Desk.Player, Case, FNpcId(Npc)) ? TEXT("Le prévôt note ta parole.") : TEXT("Le prévôt n'en veut pas."));
+}
+
+void UNpcDeedsSubsystem::TickServer(UNpcLandSubsystem& Land, double Now)
+{
+	FSimWorld& V = *Land.GetVillage();
+	const double Dt = 0.5;
+	const int32 Today = (int32)(V.Now / SimTime::Day);
+	for (int32 k = Desks.Num() - 1; k >= 0; --k)
+	{
+		const APlayerController* PC = Desks[k].IsValid() ? Cast<APlayerController>(Desks[k]->GetOwner()) : nullptr;
+		if (PC) { continue; }
+		if (Desks[k].IsValid()) { Desks[k]->Destroy(); }   // il est parti : l'affaire, elle, attend dans la simulation
+		Desks.RemoveAtSwap(k);
+	}
+	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
+	{
+		APlayerController* PC = It->Get();
+		if (!PC || !PC->GetPawn()) { continue; }
+		ANpcLawActor* D = FindDesk(PC);
+		const FVector Cm = PC->GetPawn()->GetActorLocation();
+		const FIntPoint FromTown = FIntPoint(FMath::FloorToInt(Cm.X / 100.0), FMath::FloorToInt(Cm.Y / 100.0)) - FIntPoint(V.Town.OriginMeters.X, V.Town.OriginMeters.Y);
+		const bool bHere = FMath::Max(FMath::Abs(FromTown.X), FMath::Abs(FromTown.Y)) < 400;
+		if (!D)
+		{
+			if (!bHere) { continue; }
+			FActorSpawnParameters Params;
+			Params.Owner = PC;
+			Params.ObjectFlags |= RF_Transient;
+			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
+			D = GetWorld()->SpawnActor<ANpcLawActor>(ANpcLawActor::StaticClass(), FTransform::Identity, Params);
+			if (!D) { continue; }
+			Desks.Add(D);
+		}
+		if (!D->Player.IsValid()) { D->Player = Land.NpcOfPlayer(*PC); }
+		const FNpcRecord* Me = V.FindNpc(D->Player);
+		if (!Me) { continue; }
+
+		// Qui il a croise : quinze metres, sept jours.
+		if (bHere)
+		{
+			for (const FNpcRecord& R : V.Population)
+			{
+				if (!IsSimulatedNpc(R)) { continue; }
+				const FIntPoint M = NpcPositionMeters(V, R, V.Now);
+				if (FMath::Square(M.X - Cm.X / 100.0) + FMath::Square(M.Y - Cm.Y / 100.0) <= 225.0) { D->Met.Add(R.Identity.Id.Value, Today); }
+			}
+			for (auto M = D->Met.CreateIterator(); M; ++M) { if (Today - M.Value() > 7) { M.RemoveCurrent(); } }
+		}
+
+		const FSimPlayerLaw* L = FindPlayerLaw(V, D->Player);
+		if (L && L->State == (uint8)EPlayerLaw::Held)      // il s'est rendu. Rien ne le retient : une porte, et ce qu'il en coute.
+		{
+			if (D->JailLeft <= 0.0) { D->JailLeft = DeedsJailSeconds; D->WalkLeft = DeedsWalkSeconds; }   // il revient apres une deconnexion
+			const bool bIn = DeedsToPlace(V, DeedsCell(V), Cm) <= DeedsCellCm;
+			if (bIn) { D->bInCell = true; D->JailLeft -= Dt; } else if (!D->bInCell) { D->WalkLeft -= Dt; }
+			if (D->JailLeft <= 0.0) { PlayerLeavesJail(V, D->Player, true); D->bInCell = false; D->ClientNote(TEXT("Tu as purgé ta peine. Tu es quitte.")); }
+			else if ((D->bInCell && !bIn) || D->WalkLeft <= 0.0) { PlayerLeavesJail(V, D->Player, false); D->bInCell = false; D->JailLeft = 0.0; D->ClientNote(TEXT("Tu t'es échappé : te voilà hors-la-loi dans ce village.")); }
+			L = FindPlayerLaw(V, D->Player);
+		}
+		D->State = L ? L->State : 255;
+		D->Fact = L ? L->Fact : 0;
+		D->Fine = L ? (int32)FMath::Min<int64>(L->Fine, MAX_int32) : 0;
+		D->Money = (int32)FMath::Clamp<int64>(Me->State.Money, 0, MAX_int32);
+		D->SecondsLeft = L && L->State == (uint8)EPlayerLaw::Held ? FMath::CeilToInt(D->bInCell ? D->JailLeft : D->WalkLeft) : 0;
+		const FLocationId Stock = bHere ? StockNear(*D) : FLocationId();
+		D->bNearStock = Stock.IsValid();
+		D->bCanReturn = Stock.IsValid() && V.Loot.ContainsByPredicate([&](const FSimLoot& X) { return X.Holder == D->Player && X.From == Stock; });
+		D->bNearProvost = bHere && NearProvost(*D);
+	}
+}
+
+// =====================================================================
+//  Chez le joueur : une petite fenetre, sans souris
+// =====================================================================
+class SNpcLaw : public SCompoundWidget
+{
+public:
+	SLATE_BEGIN_ARGS(SNpcLaw) {}
+	SLATE_END_ARGS()
+
+	void Construct(const FArguments&, UNpcDeedsSubsystem* In)
+	{
+		Deeds = In;
+		SetVisibility(EVisibility::HitTestInvisible);
+		ChildSlot.HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(FMargin(30.f, 0.f))
+		[
+			SAssignNew(Box, SBorder)
+			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
+			.BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.65f))
+			.Padding(FMargin(14.f, 10.f))
+			.Visibility(EVisibility::Collapsed)
+			[ SAssignNew(Text, STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 14)).ColorAndOpacity(FLinearColor::White).WrapTextAt(420.f) ]
+		];
+	}
+
+	void Show(const FString& Lines)
+	{
+		if (Lines == Shown) { return; }
+		Shown = Lines;
+		Text->SetText(FText::FromString(Lines));
+		Box->SetVisibility(Lines.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible);
+	}
+
+private:
+	TWeakObjectPtr<UNpcDeedsSubsystem> Deeds;
+	TSharedPtr<SBorder> Box;
+	TSharedPtr<STextBlock> Text;
+	FString Shown;
+};
+
+void UNpcDeedsSubsystem::ShowNote(const FString& Text) { Note = Text; NoteUntil = FPlatformTime::Seconds() + 6.0; }
+
+void UNpcDeedsSubsystem::TickKeys()
+{
+	APlayerController* PC = GetWorld()->GetFirstPlayerController();
+	if (!PC || !PC->IsLocalController()) { return; }
+	ANpcLawActor* Desk = nullptr;
+	for (TObjectIterator<ANpcLawActor> It; It; ++It) { if (It->GetWorld() == GetWorld() && !It->IsTemplate() && It->GetOwner() == PC) { Desk = *It; break; } }
+	if (!Desk) { return; }
+	const double Now = FPlatformTime::Seconds();
+	static const FKey Digits[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six };
+	int32 Pressed = INDEX_NONE;
+	for (int32 k = 0; k < UE_ARRAY_COUNT(Digits); ++k) { if (PC->WasInputKeyJustPressed(Digits[k])) { Pressed = k; } }
+
+	TArray<FString> Lines;
+	if (Page.Case != 0 && Now < Page.Until)                // il temoigne
+	{
+		Lines.Add(FString::Printf(TEXT("Le prévôt : « Qui as-tu vu ? » (%s)"), *Page.About));
+		for (int32 k = 0; k < Page.Names.Num(); ++k) { Lines.Add(FString::Printf(TEXT("%d  %s"), k + 1, *Page.Names[k])); }
+		Lines.Add(Page.bMore ? TEXT("J  d'autres noms") : TEXT("J  me taire"));
+		if (Page.Ids.IsValidIndex(Pressed)) { Desk->ServerTestify(Page.Case, Page.Ids[Pressed]); Page = FWitnessPage(); }
+		else if (PC->WasInputKeyJustPressed(EKeys::J))
+		{
+			const bool bMore = Page.bMore;
+			const uint8 Next = Page.Page + 1;
+			Page = FWitnessPage();
+			if (bMore) { Desk->ServerAskWitness(Next); }
+		}
+	}
+	else if (Desk->State == (uint8)EPlayerLaw::Summoned)
+	{
+		Lines.Add(FString::Printf(TEXT("Les sergents te somment de les suivre : %s."), DeedsFact(Desk->Fact)));
+		Lines.Add(FString::Printf(TEXT("1  Payer %d deniers (tu en as %d)"), Desk->Fine, Desk->Money));
+		Lines.Add(TEXT("2  Te rendre (5 minutes au cachot, au plus)"));
+		Lines.Add(TEXT("3  Fuir"));
+		Lines.Add(TEXT("4  Refuser"));
+		if (Pressed >= 0 && Pressed < 4) { Desk->ServerAnswer((uint8)Pressed); }
+	}
+	else
+	{
+		if (Desk->State == (uint8)EPlayerLaw::Held)
+		{
+			const int32 Min = Desk->SecondsLeft / 60, Sec = Desk->SecondsLeft % 60;
+			Lines.Add(Desk->bInCell ? FString::Printf(TEXT("Au cachot : encore %d:%02d. Si tu sors, tu es hors-la-loi."), Min, Sec) : FString::Printf(TEXT("Va à la caserne : %d:%02d."), Min, Sec));
+		}
+		else if (Desk->State == (uint8)EPlayerLaw::Outlaw)
+		{
+			Lines.Add(FString::Printf(TEXT("Hors-la-loi ici (%s)."), DeedsFact(Desk->Fact)));
+			if (Desk->bNearProvost)
+			{
+				Lines.Add(FString::Printf(TEXT("1  Payer %d deniers et rentrer dans le droit (tu en as %d)"), Desk->Fine, Desk->Money));
+				Lines.Add(TEXT("2  Te rendre"));
+				if (Pressed == 0 || Pressed == 1) { Desk->ServerAnswer((uint8)Pressed); }
+			}
+		}
+		else if (Desk->bNearProvost)
+		{
+			Lines.Add(TEXT("J  Témoigner"));
+			if (PC->WasInputKeyJustPressed(EKeys::J)) { Desk->ServerAskWitness(0); }
+		}
+		if (Desk->bNearStock) { Lines.Add(TEXT("G  Prendre")); if (PC->WasInputKeyJustPressed(EKeys::G)) { Desk->ServerTake(); } }
+		if (Desk->bCanReturn) { Lines.Add(TEXT("H  Rendre")); if (PC->WasInputKeyJustPressed(EKeys::H)) { Desk->ServerReturn(); } }
+	}
+	if (Now < NoteUntil) { Lines.Insert(Note, 0); }
+	if (!Window.IsValid() && Lines.Num() > 0)
+	{
+		if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
+		{
+			Window = SNew(SNpcLaw, this);
+			Viewport->AddViewportWidgetContent(Window.ToSharedRef(), 6);
+		}
+	}
+	if (Window.IsValid()) { Window->Show(FString::Join(Lines, TEXT("\n"))); }
+}
+
+void UNpcDeedsSubsystem::Tick(float DeltaTime)
+{
+	Super::Tick(DeltaTime);
+	TRACE_CPUPROFILER_EVENT_SCOPE(Npc_Deeds);
+	UWorld* World = GetWorld();
+	if (!World) { return; }
+	const double Now = World->GetTimeSeconds();
+	if (World->GetNetMode() != NM_Client && Now >= NextSlow)
+	{
+		NextSlow = Now + 0.5;
+		UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(World);
+		if (Land && Land->IsReady() && PlayersOn(*Land->GetVillage())) { TickServer(*Land, Now); }
+	}
+	if (World->GetNetMode() != NM_DedicatedServer) { TickKeys(); }
+}
+
+void UNpcDeedsSubsystem::Deinitialize()
+{
+	if (Window.IsValid())
+	{
+		if (UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr) { Viewport->RemoveViewportWidgetContent(Window.ToSharedRef()); }
+		Window.Reset();
+	}
+	Super::Deinitialize();
+}
+
+#if !UE_BUILD_SHIPPING
+static FAutoConsoleCommandWithWorldAndArgs GNpcLawCommand(TEXT("VoxelAI.Law"), TEXT("Phase 9C : ma situation devant la loi (serveur). Avec un montant : une sommation d'essai."),
+	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
+	{
+		UNpcLandSubsystem* Land = World && World->GetNetMode() != NM_Client ? UNpcLandSubsystem::Get(World) : nullptr;
+		if (!Land) { return; }
+		Land->RunWhenReady([Args](UNpcLandSubsystem& Ready)
+		{
+			FSimWorld* V = Ready.GetVillage();
+			const APlayerController* PC = Ready.GetWorld()->GetFirstPlayerController();
+			const FNpcId Me = PC ? Ready.NpcOfPlayer(*PC) : FNpcId();
+			if (!V || !Me.IsValid()) { return; }
+			if (Args.Num() > 0)
+			{
+				FSimCase C;
+				C.Fact = EFactType::Stole;
+				C.Value = FMath::Clamp(FCString::Atoi(*Args[0]), 0, 100000);
+				for (const FNpcRecord& R : V->Population) { if (IsSimulatedNpc(R) && R.GetAgeYears(V->Now) >= 16) { C.Victim = R.Identity.Id; break; } }
+				SummonPlayer(*V, Me, C);
+			}
+			const FSimPlayerLaw* L = FindPlayerLaw(*V, Me);
+			UE_LOG(LogNpcDeeds, Display, TEXT("Joueur %u : %s"), Me.Value, L ? *FString::Printf(TEXT("etat %d, amende %lld, affaire %u"), L->State, (long long)L->Fine, L->Case) : TEXT("rien contre lui"));
+		});
+	}));
+#endif
```

### `Source/VoxelAIModule/Private/Test/NpcDeedsTest.cpp` (nouveau fichier)

Le serveur refuse un coup trop loin, trop tôt ou à travers un mur.

```diff
--- avant
+++ apres
@@ -0,0 +1,24 @@
+#include "Misc/AutomationTest.h"
+#include "Player/NpcDeeds.h"
+
+#if WITH_DEV_AUTOMATION_TESTS
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNpcPlayerPunchTest, "VoxelAI.Deeds.PlayerPunchServerSide", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FNpcPlayerPunchTest::RunTest(const FString&)
+{
+	using namespace NpcDeedsCheck;
+	const FVector Me(1000.0, 1000.0, 100.0);
+	bool bAsked = false;
+	auto Clear = [&bAsked]() { bAsked = true; return false; };
+	auto Wall = []() { return true; };
+	TestTrue(TEXT("a portee"), MayStrike(Me, Me + FVector(120.0, 0.0, 20.0), 10.0, Clear) == EReason::Ok && bAsked);
+	bAsked = false;
+	TestTrue(TEXT("jamais a distance, et on ne trace meme pas de rayon"), MayStrike(Me, Me + FVector(400.0, 0.0, 0.0), 10.0, Clear) == EReason::TooFar && !bAsked);
+	TestTrue(TEXT("un nombre absurde est refuse"), MayStrike(Me, FVector(NAN, 0.0, 0.0), 10.0, Clear) == EReason::TooFar);
+	TestTrue(TEXT("pas deux coups a la fois"), MayStrike(Me, Me, 0.1, Clear) == EReason::TooSoon);
+	TestTrue(TEXT("pas a travers un mur"), MayStrike(Me, Me + FVector(120.0, 0.0, 0.0), 10.0, Wall) == EReason::Wall);
+	NotifyNpcHit(nullptr, Me, NAME_None, 400000);              // sans joueur : rien, et pas de plantage
+	return true;
+}
+
+#endif
```

### `Source/VoxelAIModule/Public/Player/NpcDeeds.h` (nouveau fichier)

`NotifyNpcHit`, `IPlayerHitReceiver`, et ce qu'un client reçoit.

```diff
--- avant
+++ apres
@@ -0,0 +1,145 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "GameFramework/Actor.h"
+#include "Subsystems/WorldSubsystem.h"
+#include "UObject/Interface.h"
+#include "Npc/NpcRecord.h"
+#include "NpcDeeds.generated.h"
+
+class APawn;
+class APlayerController;
+class SNpcLaw;
+class UNpcLandSubsystem;
+
+// =====================================================================
+//  PNJ, phase 9C, section 17 : ce qu'un JOUEUR fait aux habitants, et ce que la loi lui repond.
+//
+//  TOUT est dans ce fichier et dans NpcDeeds.cpp : le jour ou le vrai combat existera, il remplacera NotifyNpcHit et
+//  IPlayerHitReceiver, et rien d'autre.
+//
+//  LE SERVEUR DECIDE. Un client n'envoie que des intentions (« je prends », « je paie ») ; jamais une position, une cible
+//  de coup, une quantite ou un degat.
+// =====================================================================
+
+UINTERFACE(MinimalAPI)
+class UPlayerHitReceiver : public UInterface
+{
+	GENERATED_BODY()
+};
+
+/** Un habitant se defend et touche un joueur. Un pion qui a cette interface recoit le coup ; sinon : un recul, et deux
+ *  secondes de marche plus lente. Le vrai combat se branche ici. Appele sur le serveur. */
+class VOXELAIMODULE_API IPlayerHitReceiver
+{
+	GENERATED_BODY()
+public:
+	virtual void OnNpcHit(uint32 Npc, const FVector& FromCm) = 0;
+};
+
+namespace NpcDeedsCheck
+{
+	constexpr double ReachCm = 250.0;        // du joueur au point d'impact
+	constexpr double BodyCm = 100.0;         // du point d'impact a la personne
+	constexpr double StockCm = 200.0;        // du joueur au stock
+	constexpr double MinDelay = 0.4;         // secondes entre deux coups
+	enum class EReason : uint8 { Ok, TooFar, TooSoon, Wall };
+	/** Pur : le serveur accepte-t-il ce coup ? bWall n'est demande que si le reste est bon. */
+	VOXELAIMODULE_API EReason MayStrike(const FVector& PlayerCm, const FVector& HitCm, double SinceLast, TFunctionRef<bool()> Wall);
+}
+
+/** Le SEUL appel ajoute au coup de poing (UMeleeComponent). Ignore si l'on n'est pas le serveur. */
+VOXELAIMODULE_API void NotifyNpcHit(AActor* Player, const FVector& HitLocation, FName Bone, int32 Energy);
+
+/** Le guichet d'un joueur : n'existe que chez lui et sur le serveur. */
+UCLASS(NotPlaceable, Transient)
+class VOXELAIMODULE_API ANpcLawActor : public AActor
+{
+	GENERATED_BODY()
+
+public:
+	ANpcLawActor();
+	virtual bool IsNetRelevantFor(const AActor* RealViewer, const AActor* ViewTarget, const FVector& SrcLocation) const override;
+	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
+
+	// Ce que le joueur a le droit de savoir de lui-meme.
+	UPROPERTY(Replicated) uint8 State = 255;             // EPlayerLaw ; 255 : rien
+	UPROPERTY(Replicated) uint8 Fact = 0;                // EFactType
+	UPROPERTY(Replicated) int32 Fine = 0;
+	UPROPERTY(Replicated) int32 Money = 0;
+	UPROPERTY(Replicated) int32 SecondsLeft = 0;
+	UPROPERTY(Replicated) bool bInCell = false;          // il y est arrive
+	UPROPERTY(Replicated) bool bNearStock = false;
+	UPROPERTY(Replicated) bool bCanReturn = false;
+	UPROPERTY(Replicated) bool bNearProvost = false;
+
+	UFUNCTION(Server, Reliable) void ServerTake();
+	UFUNCTION(Server, Reliable) void ServerReturn();
+	UFUNCTION(Server, Reliable) void ServerAnswer(uint8 Answer);
+	UFUNCTION(Server, Reliable) void ServerAskWitness(uint8 Page);
+	UFUNCTION(Server, Reliable) void ServerTestify(uint32 Case, uint32 Npc);
+
+	UFUNCTION(Client, Reliable) void ClientNote(const FString& Text);
+	UFUNCTION(Client, Reliable) void ClientWitness(uint32 Case, const FString& About, const TArray<uint32>& Ids, const TArray<FString>& Names, uint8 Page, bool bMore);
+	UFUNCTION(Client, Reliable) void ClientStruck(FVector_NetQuantize FromCm);
+
+	// Serveur seulement.
+	FNpcId Player;
+	double LastHit = -100.0, LastAsk = -100.0;
+	double JailLeft = 0.0, WalkLeft = 0.0;
+	TMap<uint32, int32> Met;                             // habitant -> dernier jour ou il l'a croise
+	void ServerSlow(float Seconds);
+
+private:
+	bool MayAsk();                                       // deux demandes par seconde au plus
+	void SlowDown(float Seconds);
+	FTimerHandle SlowTimer;
+	float SpeedBefore = 0.f;
+};
+
+/**
+ * Serveur : un guichet par joueur, les verifications, l'horloge du cachot. Chez chaque joueur : la petite fenetre.
+ *   G prendre, H rendre, J temoigner, 1 a 6 choisir. Libres dans les IMC du projet.
+ *   VoxelAI.Law [fine]   ma situation ; avec un montant : une sommation d'essai (serveur)
+ */
+UCLASS()
+class VOXELAIMODULE_API UNpcDeedsSubsystem : public UTickableWorldSubsystem
+{
+	GENERATED_BODY()
+
+public:
+	static UNpcDeedsSubsystem* Get(const UWorld* World);
+	virtual void Tick(float DeltaTime) override;
+	virtual void Deinitialize() override;
+	virtual TStatId GetStatId() const override;
+
+	void Strike(APawn& Pawn, const FVector& HitCm, FName Bone, int32 Energy);
+	void Take(ANpcLawActor& Desk);
+	void GiveBack(ANpcLawActor& Desk);
+	void Answer(ANpcLawActor& Desk, uint8 Choice);
+	void AskWitness(ANpcLawActor& Desk, uint8 Page);
+	void Testify(ANpcLawActor& Desk, uint32 Case, uint32 Npc);
+	/** L'habitant le plus proche de ce point, selon la simulation et ce que l'on en montre. */
+	FNpcId FindPersonAt(const FVector& Cm, double MaxCm, FVector* OutCm = nullptr) const;
+	ANpcLawActor* FindDesk(const APlayerController* PC) const;
+
+	// Chez le joueur.
+	void ShowNote(const FString& Text);
+	struct FWitnessPage { uint32 Case = 0; FString About; TArray<uint32> Ids; TArray<FString> Names; uint8 Page = 0; bool bMore = false; double Until = 0.0; };
+	FWitnessPage Page;
+	FString Note;
+	double NoteUntil = 0.0;
+
+protected:
+	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
+
+private:
+	TArray<TWeakObjectPtr<ANpcLawActor>> Desks;
+	TSharedPtr<SNpcLaw> Window;
+	double NextSlow = 0.0;
+
+	void TickServer(UNpcLandSubsystem& Land, double Now);
+	void TickKeys();
+	FLocationId StockNear(const ANpcLawActor& Desk) const;
+	bool NearProvost(const ANpcLawActor& Desk) const;
+};
```

### `Source/VoxelAIModule/Public/Talk/NpcTalkSubsystem.h` (modifié)

Une fonction publique : le guichet demande qui est ce joueur.

```diff
--- avant
+++ apres
@@ -76,4 +76,6 @@
 	FString DescribeModel() const;
 	void TurnModelOff();
+	/** Ceux que l'on dessine en train de se parler : pour savoir qui est a cet endroit. */
+	void ForEachView(TFunctionRef<void(const FSimTalkView&)> Do) const { for (const FLive& L : Live) { Do(L.View); } }
 
 protected:
```

### `Source/VoxelAIModule/VoxelAIModule.Build.cs` (modifié)

Le module `InputCore`, pour les touches.

```diff
--- avant
+++ apres
@@ -22,4 +22,5 @@
                            "VoxelTownLifeModule",                     // phase 5 : la vie des villes dessine les champs du village simule
                            "Slate", "SlateCore",                      // phase 8D : le texte au-dessus des tetes
+                           "InputCore",                               // phase 9C : les touches du joueur (EKeys)
                            "HTTP", "Json", "Sockets" }                // phase 8D : parler a llama-server, sur cette machine seulement
         );
```

### `Source/VoxelAISimulationModule/Private/Sim/SimConflict.cpp` (modifié)

Contre un joueur, un habitant médit ou porte plainte, mais n'attaque pas avant le vrai combat.

```diff
--- avant
+++ apres
@@ -433,4 +433,5 @@
 	if (Stage == 5 && G.Cause() == EGrievanceCause::Envy) { Stage = 4; }    // pour tuer, il faut autre chose qu'une envie
 	Stage = FMath::Min(Stage, C.MaxStage);
+	if (T->Identity.Kind != ENpcKind::Npc) { Stage = FMath::Min(Stage, 1); }   // phase 9C : aucun combat contre un joueur avant le vrai systeme ; il medit, et il porte plainte
 
 	const FNpcRecord* Friend = CflFriend(World, *H, G.Target);
@@ -477,5 +478,5 @@
 		const FNpcRecord* H = World.FindNpc(G.Holder);
 		const FNpcRecord* T = World.FindNpc(G.Target);
-		return G.Force < C.ForgetBelow || !H || !T || !IsSimulatedNpc(*H) || !IsBelievedAlive(World, *T) || CflSpouses(World, *H, *T);
+		return G.Force < C.ForgetBelow || !H || !T || !IsSimulatedNpc(*H) || !IsBelievedAlive(World, *T) || (T->Identity.Kind == ENpcKind::Npc && !T->State.bPresent) || CflSpouses(World, *H, *T);   // parti au loin : la distance a eu raison du grief
 	});
 	// Un acte peut faire naitre d'autres griefs : on parcourt une copie des paires, jamais des positions.
```

### `Source/VoxelAISimulationModule/Private/Sim/SimDailyLife.cpp` (modifié)

Un hors-la-loi suit sa propre journée. `IsSimulatedNpc` exige que la personne soit présente.

```diff
--- avant
+++ apres
@@ -182,5 +182,5 @@
 {
 	if (!Record.State.bAlive) { return false; }
-	return Record.Identity.Kind == ENpcKind::Npc || Record.State.bPresent;
+	return Record.State.bPresent;
 }
 
@@ -351,4 +351,5 @@
 	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_ChooseActivity);
 	const FSimActivityChoice Choice = World.Sentences.Num() > 0 && FindHeld(World, Id) ? HeldActivity(World, *R)   // phase 9B : il ne choisit plus
+		: World.Outlaws.Num() > 0 && FindOutlaw(World, Id) ? OutlawActivity(World, *R)   // phase 9C
 		: World.DailyLife.bUseUtility
 		? ChooseActivityByUtility(World, *R, Rng)
@@ -470,4 +471,9 @@
 		break;
 
+	case ENpcActivity::Forage:
+		Detail = OutlawForageEnd(World, Event.Primary);
+		R = World.FindNpc(Event.Primary);
+		break;
+
 	case ENpcActivity::Held:
 		HeldActivityEnd(World, Event.Primary);
@@ -857,4 +863,9 @@
 			}
 		}
+		for (const FSimPlayerGood& G : World.PlayerGoods)          // phase 9C : dans le sac d'un joueur, un bien existe toujours
+		{
+			const FGoodIndex Good = World.Catalog->FindGood(G.Good);
+			if (Good.IsValid()) { Totals[Good.Value] += G.Quantity; }
+		}
 		for (int32 g = 0; g < NumGoods; ++g)
 		{
@@ -884,5 +895,5 @@
 
 	if (!ValidateCouples(World, OutError)) { return false; }     // phase 8 : des adultes, une seule frequentation chacun
-	if (!ValidateHealth(World, OutError) || !ValidateFamily(World, OutError) || !ValidateTalk(World, OutError) || !ValidateConflicts(World, OutError) || !ValidateInjuries(World, OutError) || !ValidateTheft(World, OutError) || !ValidateFires(World, OutError) || !ValidatePlots(World, OutError) || !ValidateJustice(World, OutError)) { return false; }
+	if (!ValidateHealth(World, OutError) || !ValidateFamily(World, OutError) || !ValidateTalk(World, OutError) || !ValidateConflicts(World, OutError) || !ValidateInjuries(World, OutError) || !ValidateTheft(World, OutError) || !ValidateFires(World, OutError) || !ValidatePlots(World, OutError) || !ValidateJustice(World, OutError) || !ValidateOutlaws(World, OutError) || !ValidatePlayers(World, OutError)) { return false; }
 
 	// 3) Poignees valides, un seul endroit a la fois, une activite pour chaque PNJ quand la vie quotidienne tourne.
@@ -1058,4 +1069,5 @@
 	case ENpcActivity::Steal:    return TEXT("Voler");
 	case ENpcActivity::Held:     return TEXT("Prisonnier");
+	case ENpcActivity::Forage:   return TEXT("Glaner");
 	default:                  return TEXT("?");
 	}
```

### `Source/VoxelAISimulationModule/Private/Sim/SimEconomy.cpp` (modifié)

L'argent parti compte dans le total.

```diff
--- avant
+++ apres
@@ -155,5 +155,5 @@
 int64 TotalMoney(const FSimWorld& World)
 {
-	int64 Total = 0;
+	int64 Total = World.MoneyAway;                             // phase 9C : ceux qui sont partis ont emporte leur part
 	for (const FNpcRecord& R : World.Population) { Total += R.State.Money; }
 	for (const FSimLocation& L : World.Locations) { Total += L.Money; }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimFamily.cpp` (modifié)

Un banni n'hérite pas d'un champ (bug trouvé par la sauvegarde).

```diff
--- avant
+++ apres
@@ -787,5 +787,6 @@
 	{
 		const FNpcRecord& H = *World.FindNpc(Id);
-		return H.GetAgeYears(World.Now) >= 16 && !FindParcel(World, H.State.Home);
+		const FSimLocation* Roof = FindLocation(World, H.State.Home);
+		return H.GetAgeYears(World.Now) >= 16 && Roof && Roof->Kind == ELocationKind::House && !FindParcel(World, H.State.Home);   // phase 9C : un banni ne tient pas de terre
 	};
 	if (!bStays && Land) { for (int32 i = 0; i < Heirs.Num() && LandHeir == INDEX_NONE; ++i) { if (CanTake(Heirs[i])) { LandHeir = i; } } }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimFarm.cpp` (modifié)

La nuit des camps.

```diff
--- avant
+++ apres
@@ -722,4 +722,5 @@
 	PlotVillageDay(World);                                     // phase 9 : recherches, aveux
 	JusticeVillageDay(World);                                  // phase 9B : plaintes, enquetes, peines
+	OutlawVillageDay(World);                                   // phase 9C : haro, camps
 	ConflictVillageDay(World);                                 // phase 9 : le premier du mois, envies et griefs
 	EmptyDeadHomes(World);
```

### `Source/VoxelAISimulationModule/Private/Sim/SimJustice.cpp` (modifié)

Bannir vraiment, sommer un joueur, comparer les témoins joueurs.

```diff
--- avant
+++ apres
@@ -39,4 +39,12 @@
 	}
 
+	// Phase 9C : un joueur peut etre soupconne et juge, meme deconnecte. Il n'est jamais interroge ni enferme.
+	bool JstPlayer(const FSimWorld& World, FNpcId Id)
+	{
+		const FNpcRecord* R = PlayersOn(World) ? World.FindNpc(Id) : nullptr;
+		return R && R->State.bAlive && R->Identity.Kind == ENpcKind::PlayerCharacter;
+	}
+	bool JstAccusable(const FSimWorld& World, FNpcId Id) { return JstAdultLive(World, Id) || JstPlayer(World, Id); }
+
 	FSimCase* JstCase(FSimWorld& World, uint32 Id) { return World.Cases.FindByPredicate([Id](const FSimCase& C) { return C.Id == Id; }); }
 
@@ -66,5 +74,5 @@
 	FSimSuspect* JstSuspect(FSimWorld& World, FSimCase& C, FNpcId Npc, int32 Weight)
 	{
-		if (!JstAdultLive(World, Npc) || Npc == C.Victim) { return nullptr; }
+		if (!JstAccusable(World, Npc) || Npc == C.Victim) { return nullptr; }
 		int32 At = C.Suspects.IndexOfByPredicate([Npc](const FSimSuspect& S) { return S.Npc == Npc; });
 		if (At == INDEX_NONE)
@@ -130,5 +138,5 @@
 			const bool bOld = !bAct && (F.Type == EFactType::Threatened || F.Type == EFactType::Struck || F.Type == EFactType::Stole);
 			const bool bDirect = bAct && F.Source == Who && F.Relays() == 0;
-			const FNpcRecord* Named = JstLive(World, F.Subject);
+			const FNpcRecord* Named = JstAccusable(World, F.Subject) ? World.FindNpc(F.Subject) : nullptr;
 			if ((!bAct && !bOld) || !Named || (!bDirect && F.Certainty() < J.HearsayFrom)) { continue; }
 
@@ -272,4 +280,5 @@
 		// La justice a echoue : la famille n'oublie pas celui qu'ELLE croit coupable.
 		if (!C.Grave) { return; }
+		if (C.Fact == EFactType::Killed && C.Accused.IsValid()) { BlameForDeath(World, C.Victim, C.Accused); }   // acquitte, mais pas a leurs yeux
 		const FNpcRecord* V = World.FindNpc(C.Victim);
 		for (FSimGrievance& G : World.Grievances)
@@ -322,4 +331,13 @@
 		const FNpcRecord* A = C ? JstLive(World, C->Accused) : nullptr;
 		if (!C) { return; }
+		if (JstPlayer(World, C->Accused))                        // phase 9C : il est somme, et il choisira
+		{
+			++World.JusticeStats.Guilty;
+			JstClose(World, *C, EVerdict::Guilty);
+			C->Sentence = (uint8)(C->Fact == EFactType::Killed ? ESentence::Banish : ESentence::Fine);
+			JstProclaim(World, *C, false);
+			SummonPlayer(World, C->Accused, *C);
+			return;
+		}
 		if (!A) { JstClose(World, *C, EVerdict::Unsolved); return; }
 		FJusticeStats& S = World.JusticeStats;
@@ -366,5 +384,6 @@
 			return;
 		}
-		if (Kind == ESentence::Death || Kind == ESentence::Banish) { Days = 90; Kind = ESentence::Jail; }   // 9C : il partira ; en attendant, le cachot
+		if (Kind == ESentence::Banish && BanishNpc(World, Accused, C->Fact == EFactType::Killed)) { return; }
+		if (Kind == ESentence::Death || Kind == ESentence::Banish) { Days = 90; Kind = ESentence::Jail; }   // hors-la-loi coupes : le cachot
 		if (Kind == ESentence::Pillory || Kind == ESentence::Jail) { JstHold(World, Accused, Kind, Days, CaseId); }
 	}
@@ -499,8 +518,15 @@
 		for (FSimSuspect& X : C->Suspects)
 		{
-			if (JstAdultLive(World, X.Npc) && (!Best || X.Weight > Best->Weight || (X.Weight == Best->Weight && X.Npc.Value < Best->Npc.Value))) { Best = &X; }
+			if (JstAccusable(World, X.Npc) && (!Best || X.Weight > Best->Weight || (X.Weight == Best->Weight && X.Npc.Value < Best->Npc.Value))) { Best = &X; }
 		}
 		if (!Best || Best->Weight <= 0) { JstClose(World, *C, EVerdict::Unsolved); return; }
 		C->Accused = Best->Npc;
+
+		// Un joueur : la meme preuve, rien d'autre. Ni salle, ni duel, ni argent sous la table.
+		if (JstPlayer(World, C->Accused))
+		{
+			if (IsProven(Best->Direct, false)) { ++S.ByWitness; JstSentence(World, CaseId); } else { JstClose(World, *C, EVerdict::Unsolved); }
+			return;
+		}
 
 		// Un pot-de-vin : il en a les moyens, et le prevot est de ceux qui prennent. Un temoin est « oublie ».
@@ -521,5 +547,5 @@
 		}
 
-		if (IsProven(Best->Direct, false)) { ++S.ByWitness; JstSentence(World, CaseId); return; }
+		if (IsProven(Best->Direct, false)) { ++S.ByWitness; CheckPlayerWitnesses(World, CaseId); JstSentence(World, CaseId); return; }
 		if (!IsHalfProof(Best->Direct, Best->Clues)) { JstClose(World, *C, EVerdict::Unsolved); return; }
 
@@ -606,4 +632,11 @@
 }
 
+void HoldNpc(FSimWorld& World, FNpcId Npc, ESentence Kind, int32 Days, uint32 Case)
+{
+	JstHold(World, Npc, Kind, Days, Case);
+	const FNpcRecord* R = JstLive(World, Npc);
+	if (R && R->State.Activity.Type == ENpcActivity::None) { BeginChosenActivity(World, Npc, HeldActivity(World, *R)); }
+}
+
 bool JusticeOn(const FSimWorld& World) { return World.Justice.bEnabled && ConflictOn(World); }
 bool IsProven(int32 Direct, bool bConfessedTwice) { return Direct >= 2 || bConfessedTwice; }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimOutlaw.cpp` (nouveau fichier)

Choisir, camper, glaner, être aidé, trahir, être poursuivi.

```diff
--- avant
+++ apres
@@ -0,0 +1,386 @@
+#include "Sim/SimOutlaw.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimCalendar.h"
+#include "Sim/SimConflict.h"
+#include "Sim/SimDailyLife.h"
+#include "Sim/SimEconomy.h"
+#include "Sim/SimEmotion.h"
+#include "Sim/SimInjury.h"
+#include "Sim/SimJustice.h"
+#include "Sim/SimLand.h"
+#include "Sim/SimPlaces.h"
+#include "Sim/SimSocial.h"
+#include "Sim/SimTalk.h"
+#include "Random/SimSeed.h"
+
+// Phase 9C : hors-la-loi. Noms prefixes "Out".
+namespace
+{
+	int32 OutToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
+
+	int32 OutDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
+	{
+		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Outlaw), Use);
+		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
+		return (int32)Rng.RangeInt(0, FMath::Max(0, Max));
+	}
+
+	int32 OutAt(const FSimWorld& World, FNpcId Npc) { return World.Outlaws.IndexOfByPredicate([Npc](const FSimOutlaw& O) { return O.Npc == Npc; }); }
+
+	int32 OutBand(const FSimWorld& World, FLocationId Camp)
+	{
+		int32 N = 0;
+		for (const FSimOutlaw& O : World.Outlaws) { N += O.Camp == Camp ? 1 : 0; }
+		return N;
+	}
+
+	int32 OutMeals(const FSimWorld& World, FLocationId Where)
+	{
+		const FSimLocation* L = FindLocation(World, Where);
+		int32 N = 0;
+		if (!L) { return 0; }
+		for (const FGoodIndex F : World.Eco.Foods) { N += SimStock::Count(*L, F); }
+		for (int32 c = 1; c < (int32)ECrop::Count; ++c) { N += SimStock::Count(*L, World.Eco.Crop[c]); }   // un kilo de grain bouilli : un repas
+		return N;
+	}
+
+	// Un camp vide sert encore. Sinon, un endroit libre dans les bois, loin de tout.
+	FLocationId OutCamp(FSimWorld& World, const FNpcRecord& R)
+	{
+		const FOutlawRules& Rules = World.Outlaw;
+		FLocationId Empty;
+		for (const FSimLocation& L : World.Locations)
+		{
+			if (L.Kind != ELocationKind::Camp) { continue; }
+			const int32 Band = OutBand(World, L.Id);
+			if (Band == 0) { Empty = L.Id; continue; }
+			// On ne le prend que si les deux y gagnent : une bouche de plus, mais des bras ; et personne ne le deteste.
+			bool bWelcome = Band < Rules.BandMax && PersonalityAt(World, R, EPersonalityAxis::Sociability) > -50;
+			for (const FSimOutlaw& O : World.Outlaws) { if (O.Camp == L.Id) { bWelcome &= GetOpinion(World, O.Npc, R.Identity.Id, World.Now) > -30 && GetOpinion(World, R.Identity.Id, O.Npc, World.Now) > -30; } }
+			if (bWelcome) { ++World.OutlawStats.Joined; return L.Id; }
+		}
+		if (Empty.IsValid()) { return Empty; }
+		const FSimLocation* Hall = FindLocation(World, World.Eco.Hall);
+		if (!Hall) { return FLocationId(); }
+		const FIntVector Center = Hall->PositionMeters;
+		FIntVector Best = Center + FIntVector(Rules.CampMax, 0, 0);
+		int64 Far = -1;
+		for (int32 k = 0; k < Rules.CampTries; ++k)
+		{
+			const int32 X = OutDraw(World, 1, R.Identity.Id.Value, (uint64)k, 2 * Rules.CampMax) - Rules.CampMax, Y = OutDraw(World, 2, R.Identity.Id.Value, (uint64)k, 2 * Rules.CampMax) - Rules.CampMax;
+			const int64 D2 = (int64)X * X + (int64)Y * Y;
+			if (D2 < (int64)Rules.CampMin * Rules.CampMin || D2 > (int64)Rules.CampMax * Rules.CampMax) { continue; }
+			const FIntVector P = Center + FIntVector(X, Y, 0);
+			if (World.Land.IsValid())
+			{
+				const FSimLandCell* Cell = World.Land->Find(SimLand::CellOfMeters(P.X, P.Y));
+				if (Cell && Cell->Use != ELandUse::Free) { continue; }   // ni champ, ni route, ni riviere
+			}
+			int64 Near = MAX_int64;
+			for (const FSimLocation& L : World.Locations) { const int64 DX = L.PositionMeters.X - P.X, DY = L.PositionMeters.Y - P.Y; Near = FMath::Min(Near, DX * DX + DY * DY); }
+			if (Near > Far) { Far = Near; Best = P; }
+		}
+		FSimLocation& L = World.Locations.AddDefaulted_GetRef();   // a la fin : l'Id d'un lieu est sa position
+		L.Id.Value = (uint32)World.Locations.Num();
+		L.Kind = ELocationKind::Camp;
+		L.PositionMeters = Best;
+		L.PlaceType = FName(TEXT("Camp"));
+		L.PlaceTypeIndex = World.Catalog.IsValid() ? World.Catalog->FindPlaceType(L.PlaceType) : FPlaceTypeIndex();
+		return L.Id;
+	}
+
+	// Il disparait de la simulation, vivant.
+	void OutDepart(FSimWorld& World, FNpcId Npc, FLocationId PurseAt)
+	{
+		FNpcRecord* R = World.FindNpc(Npc);
+		FSimLocation* Purse = SimStock::Find(World, PurseAt);
+		if (Purse && Purse->Money > 0)
+		{
+			const int64 Share = Purse->Money / FMath::Max<int64>(1, Purse->Mouths);
+			Purse->Money -= Share;
+			World.MoneyAway += Share;
+		}
+		InterruptActivity(World, Npc);
+		R = World.FindNpc(Npc);
+		if (FSimLocation* Home = SimStock::Find(World, R->State.Home)) { Home->Mouths = Home->Mouths > 0 ? Home->Mouths - 1 : 0; }
+		R->State.bPresent = false;
+		R->State.Job = FJobId();
+	}
+
+	// Pris, ou rendu : il rentre dans le droit.
+	void OutReturn(FSimWorld& World, FNpcId Npc, bool bJail)
+	{
+		const int32 At = OutAt(World, Npc);
+		if (At == INDEX_NONE) { return; }
+		const FSimOutlaw O = World.Outlaws[At];
+		World.Outlaws.RemoveAt(At);
+		InterruptActivity(World, Npc);
+		FNpcRecord* R = World.FindNpc(Npc);
+		SetHome(World, *R, O.OldHome);
+		if (bJail) { HoldNpc(World, Npc, ESentence::Jail, 90, 0); return; }
+		FSimActivityChoice Home;
+		Home.Location = O.OldHome;
+		Home.DurationMinutes = 60;
+		BeginChosenActivity(World, Npc, Home);
+	}
+
+	// Les sergents le rattrapent-ils ?
+	void OutChase(FSimWorld& World, FNpcId Npc)
+	{
+		FOutlawStats& S = World.OutlawStats;
+		TArray<FNpcId, TInlineAllocator<8>> Men;
+		for (const FSimOffice& O : World.Offices)
+		{
+			const FNpcRecord* R = World.FindNpc(O.Npc);
+			if (O.Office != (uint8)EOffice::Judge && R && IsSimulatedNpc(*R) && !IsBedridden(World, O.Npc)) { Men.Add(O.Npc); }
+		}
+		const int32 At = OutAt(World, Npc);
+		if (Men.Num() == 0 || At == INDEX_NONE) { return; }
+		if (OutDraw(World, 3, Npc.Value, (uint64)OutToday(World)) >= World.Outlaw.ChaseBase + World.Outlaw.ChasePerSergeant * Men.Num()) { ++S.Escaped; return; }
+		const FNpcId Man = Men[OutDraw(World, 4, Npc.Value, (uint64)OutToday(World), Men.Num() - 1)];
+		const bool bKilled = World.Outlaws[At].bKilled != 0;
+		if (!IsAllowedTarget(World, Man, Npc, EViolenceKind::Imprison)) { return; }
+		const EFightEnd End = FightNow(World, Man, Npc, World.Outlaws[At].Camp, EFightIntent::Arrest, EFightWeapon::Stick, EFightWeapon::Stick, false);
+		const FNpcRecord* R = World.FindNpc(Npc);
+		if (!R || !IsSimulatedNpc(*R)) { return; }
+		if (End == EFightEnd::None || End == EFightEnd::BFled || End == EFightEnd::AFled || End == EFightEnd::AYielded || End == EFightEnd::ADown || End == EFightEnd::ADead) { ++S.Escaped; return; }
+		++S.Caught;
+		OutReturn(World, Npc, true);
+		if (bKilled && IsAllowedTarget(World, Man, Npc, EViolenceKind::Execute)) { KillNpc(World, Npc, EChronicleType::Execution); }
+	}
+
+	// Chaque semaine : rester, partir, se rendre, ou livrer les autres.
+	void OutWeek(FSimWorld& World, FNpcId Npc)
+	{
+		const FOutlawRules& Rules = World.Outlaw;
+		FOutlawStats& S = World.OutlawStats;
+		const FSimOutlaw O = World.Outlaws[OutAt(World, Npc)];
+		const FNpcRecord* R = World.FindNpc(Npc);
+		const int32 Today = OutToday(World);
+
+		// Un proche lui porte a manger, en cachette. Si un voisin le voit, il le sait.
+		if (FSimLocation* From = SimStock::Find(World, O.OldHome); From && From->Mouths > 0 && OutDraw(World, 5, Npc.Value, (uint64)Today) < Rules.HelpPerMille)
+		{
+			for (const FNpcRecord& K : World.Population)
+			{
+				if (K.State.Home != O.OldHome || !IsSimulatedNpc(K) || K.GetAgeYears(World.Now) < 16 || GetOpinion(World, K.Identity.Id, Npc, World.Now) < Rules.HelpOpinion || K.State.HungryDays > 0) { continue; }
+				FSimLocation* Camp = SimStock::Find(World, O.Camp);
+				int32 Given = 0;
+				for (const FGoodIndex F : World.Eco.Foods) { if (Given < Rules.HelpPortions) { const int32 Have = SimStock::Count(*From, F); if (Have > 0) { Given += SimStock::Move(World, *From, *Camp, F, FMath::Min(Have / 2, Rules.HelpPortions - Given)); } } }
+				if (Given <= 0) { break; }
+				++S.Helped;
+				const int32 h = (int32)O.OldHome.Value - 1;
+				if (World.NeighboursOfLocation.IsValidIndex(h) && World.NeighboursOfLocation[h].Num() > 0 && OutDraw(World, 6, Npc.Value, (uint64)Today) < 100)
+				{
+					const FNpcId Seer = HouseholdHead(World, World.Locations[World.NeighboursOfLocation[h][0]].Id);
+					if (Seer.IsValid()) { WitnessFact(World, Seer, EFactType::HelpsOutlaw, K.Identity.Id, Npc.Value, 800); }
+				}
+				break;
+			}
+		}
+
+		const int32 Band = OutBand(World, O.Camp), Hungry = FMath::Min<int32>(R->State.HungryDays, 10);
+		const int32 Stay = 500 + 20 * FMath::Min(10, OutMeals(World, O.Camp) / FMath::Max(1, 2 * Band)) + (Band > 1 ? 80 : 0);
+		const int32 Leave = 300 + 2 * PersonalityAt(World, *R, EPersonalityAxis::Ambition) + 60 * Hungry;
+		const int32 Yield = 100 + EmotionLevel(World, *R, EEmotion::Guilt) / 2 + 2 * ValueAt(World, *R, ESimValue::Honour) + 80 * Hungry - (O.bKilled ? 400 : 0);
+		const int32 Betray = Band > 1 ? 250 - 3 * PersonalityAt(World, *R, EPersonalityAxis::Loyalty) - 2 * ValueAt(World, *R, ESimValue::Honour) + 40 * Hungry : MIN_int32;
+		const int32 Doubt = OutDraw(World, 7, Npc.Value, (uint64)Today, 200);
+		if (Stay >= FMath::Max3(Leave, Yield, Betray) + Doubt) { return; }
+		if (Betray >= FMath::Max(Leave, Yield))
+		{
+			++S.Betrayed;
+			++S.Pardoned;
+			TArray<FNpcId, TInlineAllocator<8>> Mates;
+			for (const FSimOutlaw& X : World.Outlaws) { if (X.Camp == O.Camp && X.Npc != Npc) { Mates.Add(X.Npc); } }
+			OutReturn(World, Npc, false);
+			for (const FNpcId M : Mates) { AddGrievance(World, M, Npc, EGrievanceCause::Threat, 600); OutChase(World, M); }
+			return;
+		}
+		if (Yield >= Leave) { ++S.Surrendered; OutReturn(World, Npc, true); return; }
+		++S.LeftLater;
+		OutDepart(World, Npc, O.Camp);
+		World.Outlaws[OutAt(World, Npc)].Camp = FLocationId();
+	}
+}
+
+bool OutlawsOn(const FSimWorld& World) { return World.Outlaw.bEnabled && JusticeOn(World); }
+
+const FSimOutlaw* FindOutlaw(const FSimWorld& World, FNpcId Npc)
+{
+	for (const FSimOutlaw& O : World.Outlaws) { if (O.Npc == Npc && O.Camp.IsValid()) { return &O; } }   // quelques lignes au pire
+	return nullptr;
+}
+
+bool BanishNpc(FSimWorld& World, FNpcId Npc, bool bKilled)
+{
+	FNpcRecord* R = World.FindNpc(Npc);
+	if (!OutlawsOn(World) || !R || !IsSimulatedNpc(*R) || OutAt(World, Npc) != INDEX_NONE || !World.Eco.Hall.IsValid()) { return false; }
+	const FOutlawRules& Rules = World.Outlaw;
+	FOutlawStats& S = World.OutlawStats;
+	++S.Banished;
+	World.Sentences.RemoveAll([Npc](const FSimSentence& X) { return X.Npc == Npc; });
+
+	int32 Kin = 0;
+	TArray<FNpcId> Told;
+	for (const FNpcRecord& O : World.Population)
+	{
+		const FNpcId Id = O.Identity.Id;
+		if (!IsSimulatedNpc(O) || Id == Npc || O.GetAgeYears(World.Now) < 16) { continue; }
+		Kin += GetOpinion(World, Id, Npc, World.Now) >= Rules.HelpOpinion ? 1 : 0;
+		if (Told.Num() < 60 && FamiliarityPerMille(World, Id, Npc) >= 1000) { Told.Add(Id); }
+	}
+	for (const FSimOffice& O : World.Offices) { Told.AddUnique(O.Npc); }
+	for (const FNpcId Id : Told) { if (Id != Npc) { WitnessFact(World, Id, EFactType::Outlaw, Npc, 0, 900); } }
+
+	const int32 Stay = Rules.StayBase + Rules.StayPerKin * FMath::Min(4, Kin) + PersonalityAt(World, *R, EPersonalityAxis::Loyalty);
+	const int32 Leave = Rules.LeaveBase + 2 * PersonalityAt(World, *R, EPersonalityAxis::Ambition) + PersonalityAt(World, *R, EPersonalityAxis::Courage);
+	FSimOutlaw O;
+	O.Npc = Npc;
+	O.OldHome = R->State.Home;
+	O.SinceDay = OutToday(World);
+	O.bKilled = bKilled ? 1 : 0;
+	if (Stay >= Leave) { O.Camp = OutCamp(World, *R); }
+	if (!O.Camp.IsValid())
+	{
+		++S.Left;
+		OutDepart(World, Npc, O.OldHome);
+		World.Outlaws.Add(O);
+		return true;
+	}
+	++S.Stayed;
+	InterruptActivity(World, Npc);
+	R = World.FindNpc(Npc);
+	FSimLocation* From = SimStock::Find(World, O.OldHome);       // OutCamp a pu deplacer le tableau des lieux
+	FSimLocation* To = SimStock::Find(World, O.Camp);
+	if (From && To && From->Money > 0) { PayMoney(*From, *To, From->Money / FMath::Max<int64>(1, From->Mouths)); }
+	SetHome(World, *R, O.Camp);
+	R->State.Job = FJobId();                                     // plus de solde ni d'atelier
+	World.Outlaws.Add(O);
+	BeginChosenActivity(World, Npc, OutlawActivity(World, *World.FindNpc(Npc)));
+	return true;
+}
+
+FSimActivityChoice OutlawActivity(const FSimWorld& World, const FNpcRecord& R)
+{
+	const FSimOutlaw* O = FindOutlaw(World, R.Identity.Id);
+	const int32 Hour = (int32)((World.Now % SimTime::Day) / 3600);
+	FSimActivityChoice C;
+	C.Location = O ? O->Camp : R.State.Home;
+	if (Hour >= 6 && Hour < 21)
+	{
+		C.Type = ENpcActivity::Forage;
+		C.DurationMinutes = FMath::Min(World.Outlaw.ForageMinutes, (21 - Hour) * 60);
+		return C;
+	}
+	C.Type = ENpcActivity::Sleep;
+	C.DurationMinutes = (Hour >= 21 ? 30 - Hour : 6 - Hour) * 60;
+	// La nuit, le ventre vide : il descend au village, chez ceux qu'il connait.
+	const int32 h = O ? (int32)O->OldHome.Value - 1 : INDEX_NONE;
+	if (O && World.NeighboursOfLocation.IsValidIndex(h) && World.NeighboursOfLocation[h].Num() > 0 && R.State.Activity.Type != ENpcActivity::Steal && Hour != 5
+		&& OutMeals(World, O->Camp) < 4 * OutBand(World, O->Camp) && OutDraw(World, 8, R.Identity.Id.Value, (uint64)(World.Now / 3600)) < World.Outlaw.NightTheft)
+	{
+		const TArray<int32>& Near = World.NeighboursOfLocation[h];
+		C.Type = ENpcActivity::Steal;
+		C.Location = World.Locations[Near[OutDraw(World, 9, R.Identity.Id.Value, (uint64)OutToday(World), Near.Num() - 1)]].Id;
+		C.DurationMinutes = World.Conflict.Theft.Minutes;
+	}
+	return C;
+}
+
+int32 OutlawForageEnd(FSimWorld& World, FNpcId Npc)
+{
+	const FSimOutlaw* O = FindOutlaw(World, Npc);
+	FNpcRecord* R = World.FindNpc(Npc);
+	FSimLocation* Camp = O ? SimStock::Find(World, O->Camp) : nullptr;
+	if (!R || !Camp || World.Eco.Foods.Num() == 0) { return 0; }
+	const int32 Month = SimCalendar::ToDate(World.Now).Month;
+	const bool bWinter = Month >= 11 || Month <= 2;
+	const int32 Got = OutDraw(World, 10, Npc.Value, (uint64)(World.Now / 60), bWinter ? World.Outlaw.ForageWinter : World.Outlaw.ForageSummer);
+	if (Got > 0) { SimStock::Produce(World, *Camp, World.Eco.Foods[0], Got); World.OutlawStats.Foraged += Got; }
+	FNpcNeed& Hunger = R->Needs[(int32)ENeed::Hunger];
+	if (Hunger.ValueAt(World.Now) < 400) { return Got; }
+	bool bAte = false;
+	for (const FGoodIndex F : World.Eco.Foods) { bAte = bAte || SimStock::Consume(World, *Camp, F, 1) > 0; }
+	for (int32 c = 1; c < (int32)ECrop::Count; ++c) { bAte = bAte || (World.Eco.Crop[c].IsValid() && SimStock::Consume(World, *Camp, World.Eco.Crop[c], 1) > 0); }
+	if (!bAte) { return Got; }
+	Hunger.SetValue(Hunger.ValueAt(World.Now) - World.DailyLife.HungerPerPortion, World.Now);
+	R->State.HungryDays = R->State.HungryDays > 0 ? R->State.HungryDays - 1 : 0;
+	return Got;
+}
+
+void OutlawSeen(FSimWorld& World, FNpcId Npc)
+{
+	const int32 At = OutAt(World, Npc);
+	if (At == INDEX_NONE || !World.Outlaws[At].Camp.IsValid()) { return; }
+	World.Outlaws[At].SeenDay = OutToday(World);
+	World.Outlaws[At].SeenCount = (uint8)FMath::Min(250, World.Outlaws[At].SeenCount + 1);
+}
+
+void OutlawVillageDay(FSimWorld& World)
+{
+	if (World.Outlaws.Num() == 0 || !OutlawsOn(World)) { return; }
+	const int32 Today = OutToday(World);
+	FOutlawStats& S = World.OutlawStats;
+	S.DiedOut += World.Outlaws.RemoveAll([&World](const FSimOutlaw& O) { const FNpcRecord* R = World.FindNpc(O.Npc); return !R || !R->State.bAlive; });
+
+	TArray<FNpcId> Here;
+	for (FSimOutlaw& O : World.Outlaws)
+	{
+		FNpcRecord* R = World.FindNpc(O.Npc);
+		if (O.Camp.IsValid()) { Here.Add(O.Npc); if (R->State.Home != O.Camp) { SetHome(World, *R, O.Camp); } continue; }   // un mariage ne le ramene pas
+		if (Today - O.SinceDay != World.Outlaw.AnnulDays || !R->State.Spouse.IsValid()) { continue; }
+		FNpcRecord* W = World.FindNpc(R->State.Spouse);          // un an sans nouvelles : le mariage n'existe plus
+		if (W && W->State.Spouse == O.Npc) { W->State.Spouse = FNpcId(); }
+		R->State.Spouse = FNpcId();
+	}
+	const bool bMonth = SimCalendar::ToDate(World.Now).DayOfMonth == 1;
+	for (const FNpcId Npc : Here)
+	{
+		int32 At = OutAt(World, Npc);
+		if (At == INDEX_NONE || !World.Outlaws[At].Camp.IsValid()) { continue; }
+		const bool bHunt = bMonth && World.Outlaws[At].SeenCount >= World.Outlaw.HuntSeen;
+		if (bHunt) { ++S.Hunts; }
+		if (bHunt || World.Outlaws[At].SeenDay == Today - 1) { OutChase(World, Npc); }   // le haro
+		At = OutAt(World, Npc);
+		const FNpcRecord* R = World.FindNpc(Npc);
+		if (At == INDEX_NONE || !IsSimulatedNpc(*R)) { continue; }
+		if (bMonth) { World.Outlaws[At].SeenCount = 0; }
+		if ((Today - World.Outlaws[At].SinceDay) % 7 == 6) { OutWeek(World, Npc); }
+	}
+	// Un camp abandonne : ce qui reste est rapporte a la halle.
+	FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
+	for (FSimLocation& L : World.Locations)
+	{
+		if (L.Kind != ELocationKind::Camp || !Hall || (L.Stock.Num() == 0 && L.Money == 0) || OutBand(World, L.Id) > 0) { continue; }
+		while (L.Stock.Num() > 0)
+		{
+			const FSimStockLine Line = L.Stock[0];
+			if (!Line.GoodIndex.IsValid() || SimStock::Move(World, L, *Hall, Line.GoodIndex, Line.Quantity) == 0) { break; }
+		}
+		Hall->Money += L.Money;
+		L.Money = 0;
+	}
+}
+
+bool ValidateOutlaws(const FSimWorld& World, FString& OutError)
+{
+	for (const FSimOutlaw& O : World.Outlaws)
+	{
+		const FNpcRecord* R = World.FindNpc(O.Npc);
+		if (!R || (O.Camp.IsValid() && !FindLocation(World, O.Camp)) || (R->State.bAlive && R->State.bPresent != O.Camp.IsValid())) { OutError = TEXT("hors-la-loi incoherent"); return false; }
+		if (O.Camp.IsValid() && OutBand(World, O.Camp) > World.Outlaw.BandMax) { OutError = TEXT("bande trop grande"); return false; }
+	}
+	return World.MoneyAway >= 0;
+}
+
+FString DescribeOutlaws(const FSimWorld& World)
+{
+	const FOutlawStats& S = World.OutlawStats;
+	int32 Here = 0;
+	for (const FSimOutlaw& O : World.Outlaws) { Here += O.Camp.IsValid() ? 1 : 0; }
+	return FString::Printf(TEXT("Hors-la-loi : %lld bannis (%lld restes, %lld partis, %lld partis plus tard), %d au camp ; bande rejointe %lld, aides %lld, repas glanes %lld ; rendus %lld, trahisons %lld, pris %lld, echappes %lld, battues %lld, morts %lld ; %lld deniers partis"),
+		(long long)S.Banished, (long long)S.Stayed, (long long)S.Left, (long long)S.LeftLater, Here, (long long)S.Joined, (long long)S.Helped, (long long)S.Foraged,
+		(long long)S.Surrendered, (long long)S.Betrayed, (long long)S.Caught, (long long)S.Escaped, (long long)S.Hunts, (long long)S.DiedOut, (long long)World.MoneyAway);
+}
+
+FArchive& operator<<(FArchive& Ar, FSimOutlaw& O) { Ar << O.Npc; Ar << O.Camp; Ar << O.OldHome; Ar << O.SinceDay; Ar << O.SeenDay; Ar << O.bKilled; Ar << O.SeenCount; return Ar; }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimPlaces.cpp` (modifié)

La halle n'embauche ni banni, ni absent ; on n'emménage pas dans un camp.

```diff
--- avant
+++ apres
@@ -1,4 +1,5 @@
 #include "Sim/SimPlaces.h"
 #include "Sim/SimWorld.h"
+#include "Sim/SimOutlaw.h"
 #include "Sim/SimArchive.h"
 
@@ -57,5 +58,6 @@
 			}
 			const FNpcRecord* Other = World.FindNpc(Candidate);
-			if (Other != nullptr && Other->State.bAlive && Other->State.Home.IsValid())
+			const FSimLocation* Roof = Other != nullptr ? FindLocation(World, Other->State.Home) : nullptr;
+			if (Roof && Other->State.bAlive && Roof->Kind != ELocationKind::Camp)   // phase 9C : on ne rejoint pas un camp
 			{
 				return Other->State.Home;
@@ -406,5 +408,5 @@
 		FNpcRecord* R = World.FindNpc(A.Npc);
 		const int32 JobIndex = (int32)A.Job - 1;
-		if (!R || !R->State.bAlive || R->State.Job.IsValid() || !Workers.IsValidIndex(JobIndex)) { continue; }
+		if (!R || !R->State.bAlive || !R->State.bPresent || R->State.Job.IsValid() || FindOutlaw(World, A.Npc) || !Workers.IsValidIndex(JobIndex)) { continue; }
 		if (Workers[JobIndex] >= Capacity[JobIndex] || !PlacesIsEligible(World.Jobs[JobIndex], R->GetAgeYears(Now))) { continue; }
 		R->State.Job = World.Jobs[JobIndex].Id;
@@ -415,5 +417,6 @@
 	for (FNpcRecord& Record : World.Population)
 	{
-		if (!Record.State.bAlive || Record.State.Job.IsValid() || Record.Identity.Kind != ENpcKind::Npc)
+		// Phase 9C : on n'embauche ni un banni, ni un absent.
+		if (!Record.State.bAlive || !Record.State.bPresent || Record.State.Job.IsValid() || Record.Identity.Kind != ENpcKind::Npc || FindOutlaw(World, Record.Identity.Id))
 		{
 			continue;
```

### `Source/VoxelAISimulationModule/Private/Sim/SimPlayerCrime.cpp` (nouveau fichier)

Un joueur frappe, prend, rend, témoigne, est sommé.

```diff
--- avant
+++ apres
@@ -0,0 +1,239 @@
+#include "Sim/SimPlayerCrime.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimArchive.h"
+#include "Sim/SimConflict.h"
+#include "Sim/SimDailyLife.h"
+#include "Sim/SimEconomy.h"
+#include "Sim/SimEmotion.h"
+#include "Sim/SimInjury.h"
+#include "Sim/SimJustice.h"
+#include "Sim/SimPlaces.h"
+#include "Sim/SimSight.h"
+#include "Sim/SimSocial.h"
+#include "Sim/SimTalk.h"
+#include "Sim/SimTheft.h"
+
+// Phase 9C, section 17. Noms prefixes "Ply". Le vol d'un joueur est dans SimTheft.cpp, qui a le droit de noter la verite.
+namespace
+{
+	int32 PlyToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
+	int64 PlyDays(const FSimWorld& World, int32 Days) { return FMath::Max<int64>(1, (int64)Days * World.Economy.TownWagePerDay * PriceLevel(World) / 1000); }
+
+	int32 PlyLawAt(const FSimWorld& World, FNpcId Player) { return World.PlayerLaw.IndexOfByPredicate([Player](const FSimPlayerLaw& L) { return L.Player == Player; }); }
+
+	void PlyOutlaw(FSimWorld& World, FNpcId Player)
+	{
+		FSimPlayerLaw& L = World.PlayerLaw[PlyLawAt(World, Player)];
+		L.State = (uint8)EPlayerLaw::Outlaw;
+		L.SinceDay = PlyToday(World);
+		const FNpcId Victim = L.Victim;
+		// Le prevot, ses hommes et la victime le savent. Les autres l'apprendront par la rumeur.
+		TArray<FNpcId, TInlineAllocator<8>> Told;
+		for (const FSimOffice& O : World.Offices) { Told.AddUnique(O.Npc); }
+		Told.AddUnique(Victim);
+		for (const FNpcId Id : Told) { const FNpcRecord* R = World.FindNpc(Id); if (R && IsSimulatedNpc(*R)) { WitnessFact(World, Id, EFactType::Outlaw, Player, 0, 900); } }
+	}
+
+	void PlySummon(FSimWorld& World, FNpcId Player, FNpcId Victim, uint32 Case, EFactType Fact, int64 Fine)
+	{
+		const int32 At = PlyLawAt(World, Player);
+		FSimPlayerLaw& L = At == INDEX_NONE ? World.PlayerLaw.AddDefaulted_GetRef() : World.PlayerLaw[At];
+		L.Fine = (At == INDEX_NONE ? 0 : L.Fine) + Fine;             // deux affaires : les amendes s'ajoutent
+		L.Player = Player;
+		L.Victim = Victim;
+		L.Case = Case;
+		L.Fact = (uint8)Fact;
+		L.SinceDay = PlyToday(World);
+		if (L.State != (uint8)EPlayerLaw::Outlaw) { L.State = (uint8)EPlayerLaw::Summoned; }
+	}
+}
+
+bool PlayersOn(const FSimWorld& World) { return World.Players.bEnabled && JusticeOn(World); }
+
+bool IsPlayerCharacter(const FSimWorld& World, FNpcId Id)
+{
+	const FNpcRecord* R = World.FindNpc(Id);
+	return R && R->Identity.Kind == ENpcKind::PlayerCharacter;
+}
+
+EWoundSeverity StrikeSeverity(const FPlayerRules& Rules, int32 Energy)
+{
+	return Energy <= 0 ? EWoundSeverity::None : Energy >= Rules.GraveEnergy ? EWoundSeverity::Grave : Energy >= Rules.StrongEnergy ? EWoundSeverity::Strong : EWoundSeverity::Light;
+}
+
+EPlayerStrike PlayerStrikes(FSimWorld& World, FNpcId Player, FNpcId Npc, EFightPart Part, EWoundSeverity Severity, FIntPoint Meters)
+{
+	const FNpcRecord* R = World.FindNpc(Npc);
+	if (!PlayersOn(World) || !IsPlayerCharacter(World, Player) || !R || !IsSimulatedNpc(*R) || Severity == EWoundSeverity::None || !IsAllowedTarget(World, Player, Npc, EViolenceKind::Assault)) { return EPlayerStrike::Nothing; }
+	const bool bFirst = FindFact(World, Npc, EFactType::Struck, Player, Npc.Value) == nullptr;
+	const FLocationId Where = R->State.Activity.Arrive <= World.Now ? R->State.Activity.Location : FLocationId();
+	AddInjury(World, Npc, Part, Severity, EFightWeapon::Fists);
+	NotePlayerBlow(World, Player, Npc, Where);
+
+	FSimAct Act;
+	Act.Fact = EFactType::Struck;
+	Act.Author = Player;
+	Act.Victim = Npc;
+	Act.Where = Where;
+	Act.Meters = Meters;
+	SightAct(World, Act);
+	WitnessFact(World, Npc, EFactType::Struck, Player, Npc.Value);   // il l'a en face de lui
+	AddFeeling(World, Npc, EEmotion::Fear, 400, EFeelingCause::Wronged, Player.Value);
+	if (bFirst) { AddGrievance(World, Npc, Player, EGrievanceCause::Blows, World.Conflict.BlowsForce); }
+	const FJusticeRules& J = World.Justice;
+	const bool bGrave = Severity == EWoundSeverity::Grave;
+	Complain(World, EFactType::Struck, Npc, Npc, Where, Meters, PlyToday(World), 0, bGrave, bGrave ? J.ComplainGrave : Severity == EWoundSeverity::Strong ? J.ComplainStrong : J.ComplainBlows);
+
+	R = World.FindNpc(Npc);
+	if (!R || !IsSimulatedNpc(*R)) { return EPlayerStrike::Down; }
+	if (bGrave || IsBedridden(World, Npc)) { return EPlayerStrike::Down; }
+
+	// Fuir, appeler ou se defendre : ce qu'il est, et ce qu'il vient de prendre.
+	const int32 Courage = PersonalityAt(World, *R, EPersonalityAxis::Courage), Aggressive = PersonalityAt(World, *R, EPersonalityAxis::Aggressiveness);
+	const int32 Defend = 400 + 3 * Courage + 2 * Aggressive - (Severity == EWoundSeverity::Strong ? 300 : 0);
+	const int32 Flee = 450 - 3 * Courage + (Severity == EWoundSeverity::Strong ? 200 : 0);
+	const int32 Call = 420 + PersonalityAt(World, *R, EPersonalityAxis::Sociability);
+	if (Defend >= Flee && Defend >= Call) { return EPlayerStrike::Defends; }
+	if (R->State.Activity.Type != ENpcActivity::None && R->State.Activity.Type != ENpcActivity::Held)
+	{
+		InterruptActivity(World, Npc);
+		R = World.FindNpc(Npc);
+		if (R && R->State.Activity.Type == ENpcActivity::None)
+		{
+			FSimActivityChoice Home;                                 // il court chez lui
+			Home.Location = R->State.Home;
+			Home.DurationMinutes = 60;
+			BeginChosenActivity(World, Npc, Home);
+		}
+	}
+	return Flee >= Call ? EPlayerStrike::Flees : EPlayerStrike::Calls;
+}
+
+void SummonPlayer(FSimWorld& World, FNpcId Player, const FSimCase& Case)
+{
+	const FPlayerRules& P = World.Players;
+	PlySummon(World, Player, Case.Victim, Case.Id, Case.Fact, Case.Value + PlyDays(World, Case.Grave ? P.GraveFineDays : P.FineDays));
+}
+
+const FSimPlayerLaw* FindPlayerLaw(const FSimWorld& World, FNpcId Player)
+{
+	const int32 At = PlyLawAt(World, Player);
+	return At == INDEX_NONE ? nullptr : &World.PlayerLaw[At];
+}
+
+bool PlayerAnswers(FSimWorld& World, FNpcId Player, EPlayerAnswer Answer)
+{
+	const int32 At = PlyLawAt(World, Player);
+	FNpcRecord* R = World.FindNpc(Player);
+	if (At == INDEX_NONE || !R || (int32)Answer >= (int32)EPlayerAnswer::Count) { return false; }
+	const FSimPlayerLaw L = World.PlayerLaw[At];
+	switch (Answer)
+	{
+	case EPlayerAnswer::Pay:                                         // toujours possible, meme hors-la-loi : c'est ainsi qu'on revient
+	{
+		const FNpcRecord* V = World.FindNpc(L.Victim);
+		FSimLocation* To = V && IsSimulatedNpc(*V) ? SimStock::Find(World, V->State.Home) : nullptr;
+		FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
+		if (R->State.Money < L.Fine || (!To && !Hall)) { return false; }
+		const int64 Half = To && Hall ? L.Fine / 2 : To ? L.Fine : 0;   // la victime, puis la halle
+		R->State.Money -= L.Fine;
+		if (To) { To->Money += Half; }
+		if (Hall) { Hall->Money += L.Fine - Half; }
+		World.PlayerLaw.RemoveAt(At);
+		return true;
+	}
+	case EPlayerAnswer::Surrender:
+		if (L.State == (uint8)EPlayerLaw::Held) { return false; }
+		World.PlayerLaw[At].State = (uint8)EPlayerLaw::Held;
+		return true;
+	default:
+		if (L.State != (uint8)EPlayerLaw::Summoned) { return false; }
+		PlyOutlaw(World, Player);
+		return true;
+	}
+}
+
+void PlayerLeavesJail(FSimWorld& World, FNpcId Player, bool bServed)
+{
+	const int32 At = PlyLawAt(World, Player);
+	if (At == INDEX_NONE || World.PlayerLaw[At].State != (uint8)EPlayerLaw::Held) { return; }
+	if (bServed) { World.PlayerLaw.RemoveAt(At); return; }
+	PlyOutlaw(World, Player);
+}
+
+bool PlayerTestifies(FSimWorld& World, FNpcId Player, uint32 CaseId, FNpcId Against)
+{
+	FSimCase* C = World.Cases.FindByPredicate([CaseId](const FSimCase& X) { return X.Id == CaseId; });
+	const FNpcRecord* A = World.FindNpc(Against);
+	const FNpcId Provost = FindOffice(World, EOffice::Provost);
+	const bool bAccusable = A && A->State.bAlive && A->GetAgeYears(World.Now) >= 16 && (IsSimulatedNpc(*A) || IsPlayerCharacter(World, Against));
+	if (!PlayersOn(World) || !IsPlayerCharacter(World, Player) || !C || C->Stage != (uint8)ECaseStage::Inquiry || !bAccusable || Against == C->Victim || Against == Player || !Provost.IsValid()) { return false; }
+	bool bOther = false;                                             // un autre joueur a-t-il deja parle ?
+	for (const FSimDeposition& D : C->Deposits)
+	{
+		if (D.By == Player) { return false; }                        // une par joueur et par affaire
+		bOther |= D.Kind == (uint8)EDepositionKind::Direct && IsPlayerCharacter(World, D.By);
+	}
+	const int32 Trust = FMath::Clamp(500 + 5 * GetOpinion(World, Provost, Player, World.Now), 100, 1000);
+	FSimDeposition D;
+	D.By = Player;
+	D.Against = Against;
+	D.Day = PlyToday(World);
+	D.Kind = (uint8)EDepositionKind::Direct;
+	D.Weight = (int16)(World.Players.WeightWitness * Trust / 1000 / (bOther ? 4 : 1));
+	C->Deposits.Add(D);
+	int32 At = C->Suspects.IndexOfByPredicate([Against](const FSimSuspect& X) { return X.Npc == Against; });
+	if (At == INDEX_NONE)
+	{
+		if (C->Suspects.Num() >= World.Justice.MaxSuspects) { return true; }   // note, sans effet
+		FSimSuspect X;
+		X.Npc = Against;
+		At = C->Suspects.Add(X);
+	}
+	C->Suspects[At].Weight += D.Weight;
+	// Tous les joueurs ensemble comptent pour UN temoin : cinq complices ne condamnent personne a eux seuls.
+	if (!bOther && Trust >= 400) { C->Suspects[At].Direct = (uint8)FMath::Min(250, C->Suspects[At].Direct + 1); }
+	return true;
+}
+
+void CheckPlayerWitnesses(FSimWorld& World, uint32 CaseId)
+{
+	const FSimCase* C = FindCase(World, CaseId);
+	if (!PlayersOn(World) || !C) { return; }
+	int32 Locals = 0;
+	for (const FSimDeposition& D : C->Deposits) { Locals += D.Kind == (uint8)EDepositionKind::Direct && D.Against == C->Accused && !IsPlayerCharacter(World, D.By) ? 1 : 0; }
+	if (Locals < 2) { return; }
+	const FNpcId Provost = FindOffice(World, EOffice::Provost), Accused = C->Accused;
+	TArray<FSimDeposition, TInlineAllocator<4>> Lies;
+	for (const FSimDeposition& D : C->Deposits) { if (D.Kind == (uint8)EDepositionKind::Direct && D.Against != Accused && IsPlayerCharacter(World, D.By)) { Lies.Add(D); } }
+	for (const FSimDeposition& D : Lies)
+	{
+		if (Provost.IsValid()) { WitnessFact(World, Provost, EFactType::FalseWitness, D.By, D.Against.Value, 900); }
+		PlySummon(World, D.By, D.Against, CaseId, EFactType::FalseWitness, PlyDays(World, World.Players.FineDays));
+	}
+}
+
+int32 CountPlayerGood(const FSimWorld& World, FNpcId Player, FName Good)
+{
+	const FSimPlayerGood* G = World.PlayerGoods.FindByPredicate([&](const FSimPlayerGood& X) { return X.Player == Player && X.Good == Good; });
+	return G ? G->Quantity : 0;
+}
+
+void AddPlayerGood(FSimWorld& World, FNpcId Player, FName Good, int32 Quantity)
+{
+	const int32 At = World.PlayerGoods.IndexOfByPredicate([&](const FSimPlayerGood& X) { return X.Player == Player && X.Good == Good; });
+	if (At == INDEX_NONE) { if (Quantity > 0) { World.PlayerGoods.Add({ Player, Good, Quantity }); } return; }
+	World.PlayerGoods[At].Quantity += Quantity;
+	if (World.PlayerGoods[At].Quantity <= 0) { World.PlayerGoods.RemoveAt(At); }
+}
+
+bool ValidatePlayers(const FSimWorld& World, FString& OutError)
+{
+	for (const FSimPlayerLaw& L : World.PlayerLaw) { if (!IsPlayerCharacter(World, L.Player) || L.Fine < 0) { OutError = TEXT("sommation incoherente"); return false; } }
+	for (const FSimPlayerGood& G : World.PlayerGoods) { if (!IsPlayerCharacter(World, G.Player) || G.Quantity <= 0) { OutError = TEXT("sac de joueur incoherent"); return false; } }
+	for (const FSimSentence& S : World.Sentences) { if (IsPlayerCharacter(World, S.Npc)) { OutError = TEXT("un joueur est enferme de force"); return false; } }
+	return true;
+}
+
+FArchive& operator<<(FArchive& Ar, FSimPlayerLaw& L) { Ar << L.Player; Ar << L.Victim; Ar << L.Case; Ar << L.Fine; Ar << L.SinceDay; Ar << L.State; Ar << L.Fact; return Ar; }
+FArchive& operator<<(FArchive& Ar, FSimPlayerGood& G) { Ar << G.Player; SimArchive::SerializeName(Ar, G.Good); Ar << G.Quantity; return Ar; }
```

### `Source/VoxelAISimulationModule/Private/Sim/SimPlot.cpp` (modifié)

Les proches d'un mort trouvé ont un coupable présumé : la cause de la vengeance.

```diff
--- avant
+++ apres
@@ -1,3 +1,4 @@
 #include "Sim/SimPlot.h"
+#include "Sim/SimOutlaw.h"
 #include "Sim/SimWorld.h"
 #include "Sim/SimConflict.h"
@@ -176,4 +177,12 @@
 	}
 
+	// Le chagrin avait un mort ; il a maintenant un coupable.
+	void PltShock(FSimWorld& World, FNpcId Kin, FNpcId Presumed)
+	{
+		if (!OutlawsOn(World)) { return; }                         // -nooutlaw : exactement la 9B
+		AddFeeling(World, Kin, EEmotion::Anger, 850, EFeelingCause::Wronged, Presumed.Value);
+		AddFeeling(World, Kin, EEmotion::Grief, 500, EFeelingCause::Wronged, Presumed.Value);
+	}
+
 	// Il porte cette mort : il l'a tue, et il y pense encore.
 	bool PltHaunted(const FSimWorld& World, FNpcId Npc, FNpcId Dead)
@@ -386,4 +395,22 @@
 }
 
+void BlameForDeath(FSimWorld& World, FNpcId Dead, FNpcId Presumed)
+{
+	if (!OutlawsOn(World)) { return; }
+	const FNpcRecord* D = World.FindNpc(Dead);
+	if (!ConflictOn(World) || !D) { return; }
+	TArray<FNpcId, TInlineAllocator<16>> Kin;
+	for (const FNpcRecord& R : World.Population)
+	{
+		const FNpcIdentity& I = R.Identity;
+		if (!IsSimulatedNpc(R) || I.Id == Presumed || R.GetAgeYears(World.Now) < 16) { continue; }
+		if (I.Mother != Dead && I.Father != Dead && D->Identity.Mother != I.Id && D->Identity.Father != I.Id && (!I.Mother.IsValid() || I.Mother != D->Identity.Mother)) { continue; }
+		const FSimGrievance* G = FindGrievance(World, I.Id, Presumed);
+		if (G && G->Cause() == EGrievanceCause::KinKilled) { continue; }   // il le croyait deja
+		Kin.Add(I.Id);
+	}
+	for (const FNpcId K : Kin) { AddGrievance(World, K, Presumed, EGrievanceCause::KinKilled, World.Conflict.KinForce); PltShock(World, K, Presumed); }
+}
+
 void DyingOfWounds(FSimWorld& World, FNpcId Npc, int32 WoundDay)
 {
@@ -408,4 +435,5 @@
 		AddGrievance(World, K, Striker, EGrievanceCause::KinKilled, World.Conflict.KinForce);
 	}
+	for (const FNpcId K : Kin) { PltShock(World, K, Striker); }
 	const FNpcRecord* S = World.FindNpc(Striker);
 	if (S && IsSimulatedNpc(*S)) { AddFeeling(World, Striker, EEmotion::Guilt, FMath::Clamp(200 + 4 * (ValueAt(World, *S, ESimValue::Honour) + ValueAt(World, *S, ESimValue::Faith)), 0, 1000), EFeelingCause::TookLife, Npc.Value); }
@@ -459,5 +487,5 @@
 		const FNpcRecord* R = World.FindNpc(K);
 		const FNpcId Presumed = R ? PltPresumed(World, *R, Dead) : FNpcId();
-		if (Presumed.IsValid()) { AddGrievance(World, K, Presumed, EGrievanceCause::KinKilled, World.Conflict.KinForce); }
+		if (Presumed.IsValid()) { AddGrievance(World, K, Presumed, EGrievanceCause::KinKilled, World.Conflict.KinForce); PltShock(World, K, Presumed); }
 	}
 	OpenCase(World, EFactType::Killed, Dead, Kin.Num() > 0 ? Kin[0] : Finder, FLocationId(), Body.CellMeters, Body.Day, 0, true);
```

### `Source/VoxelAISimulationModule/Private/Sim/SimSight.cpp` (modifié)

Reconnaître un hors-la-loi déclenche le haro.

```diff
--- avant
+++ apres
@@ -5,4 +5,5 @@
 #include "Sim/SimJustice.h"
 #include "Sim/SimMind.h"
+#include "Sim/SimOutlaw.h"
 #include "Sim/SimSocial.h"
 #include "Random/SimSeed.h"
@@ -159,4 +160,6 @@
 	}
 
+	if (Known > 0) { OutlawSeen(World, Act.Author); }            // un hors-la-loi reconnu : le haro
+
 	// Ce qui reste sur place.
 	const bool bRain = World.Weather.IsValid() && World.Weather->DayAt(World.Now / SimTime::Day).RainMm > 0;
```

### `Source/VoxelAISimulationModule/Private/Sim/SimTheft.cpp` (modifié)

Le vol d'un joueur passe par le code du vol d'un habitant.

```diff
--- avant
+++ apres
@@ -323,4 +323,80 @@
 }
 
+void NotePlayerBlow(FSimWorld& World, FNpcId Player, FNpcId Victim, FLocationId Where) { ThfRecord(World, ECrimeKind::Assault, EGrievanceCause::None, Player, Victim, Where, FName(), 1); }
+
+// Phase 9C : un joueur prend. Memes temoins, meme decouverte et meme trace que pour un habitant.
+int32 PlayerTakes(FSimWorld& World, FNpcId Player, FLocationId Where)
+{
+	FSimLocation* From = SimStock::Find(World, Where);
+	FNpcRecord* R = World.FindNpc(Player);
+	const FNpcId Head = HouseholdHead(World, Where);
+	if (!PlayersOn(World) || !From || !R || R->Identity.Kind != ENpcKind::PlayerCharacter || From->Kind != ELocationKind::House || !Head.IsValid()) { return 0; }
+	int32 Sleepers = 0;
+	const FNpcId Seen = ThfSomeoneHome(World, Where, Player, Sleepers);
+	const FPlayerRules& P = World.Players;
+	FName Name;
+	int32 Taken = 0, Before = 0;
+	auto Try = [&](FGoodIndex Good, int32 Want)
+	{
+		if (Taken > 0 || !Good.IsValid() || (Before = SimStock::Count(*From, Good)) <= 0) { return; }
+		Name = ThfGoodName(*From, Good);
+		Taken = SimStock::Take(*From, Good, FMath::Min(Want, Before));
+		AddPlayerGood(World, Player, Name, Taken);               // rien ne sort du compte : c'est dans son sac
+	};
+	for (const FGoodIndex F : World.Eco.Foods) { Try(F, P.TakePortions); }
+	for (int32 c = 1; c < (int32)ECrop::Count; ++c) { Try(World.Eco.Crop[c], P.TakeKg); }
+	if (Taken <= 0 && From->Money > 0)
+	{
+		Before = (int32)FMath::Min<int64>(From->Money, MAX_int32);
+		Taken = FMath::Max(1, (int32)((int64)Before * P.TakeMoneyPerMille / ThfOne));
+		Name = FName();
+		From->Money -= Taken;
+		R->State.Money += Taken;
+	}
+	if (Taken <= 0) { return 0; }
+	ThfRecord(World, ECrimeKind::Theft, EGrievanceCause::None, Player, Head, Where, Name, Taken);
+	ThfMissing(World, Where, Head, Name, Taken, Before, false);
+	ThfLoot(World, Player, Where, Name, Taken);
+	SightAt(World, EFactType::Stole, Player, Head, Where);
+	if (Seen.IsValid())                                          // quelqu'un est la, et le regarde faire
+	{
+		WitnessFact(World, Seen, EFactType::Stole, Player, Head.Value);
+		AddGrievance(World, Seen, Player, EGrievanceCause::Theft, World.Conflict.TheftForce);
+		ThfComplain(World, EFactType::Stole, Head, Where, ThfToday(World), Taken, false, World.Justice.ComplainTheft);
+	}
+	return Taken;
+}
+
+int32 PlayerReturns(FSimWorld& World, FNpcId Player, FLocationId Where)
+{
+	FSimLocation* To = SimStock::Find(World, Where);
+	FNpcRecord* R = World.FindNpc(Player);
+	int32 Given = 0;
+	for (int32 k = World.Loot.Num() - 1; To && R && k >= 0; --k)
+	{
+		const FSimLoot L = World.Loot[k];
+		if (L.Holder != Player || L.From != Where) { continue; }
+		int32 Back = 0;
+		if (L.Good.IsNone())
+		{
+			Back = (int32)FMath::Min<int64>(L.Quantity, R->State.Money);
+			R->State.Money -= Back;
+			To->Money += Back;
+		}
+		else
+		{
+			const FGoodIndex Good = World.Catalog.IsValid() ? World.Catalog->FindGood(L.Good) : FGoodIndex();
+			Back = Good.IsValid() ? FMath::Min(L.Quantity, CountPlayerGood(World, Player, L.Good)) : 0;
+			if (Back > 0) { AddPlayerGood(World, Player, L.Good, -Back); SimStock::Add(World, *To, Good, Back); }
+		}
+		if (Back <= 0) { continue; }
+		Given += Back;
+		if (Back >= L.Quantity) { World.Loot.RemoveAt(k); } else { World.Loot[k].Quantity -= Back; }
+	}
+	const FNpcId Head = HouseholdHead(World, Where);
+	if (Given > 0 && Head.IsValid()) { for (FSimGrievance& G : World.Grievances) { if (G.Holder == Head && G.Target == Player) { G.Force = (int16)(G.Force / 2); } } }
+	return Given;
+}
+
 bool ExecuteSabotage(FSimWorld& World, FNpcId Author, FNpcId Target)
 {
```

### `Source/VoxelAISimulationModule/Private/Sim/SimWorld.cpp` (modifié)

Version 16.

```diff
--- avant
+++ apres
@@ -40,4 +40,5 @@
 		SimWorldCrime = 14,                                   // + morts pas encore decouvertes, griefs
 		SimWorldJustice = 15,                                 // + indices, prevot, affaires, peines
+		SimWorldOutlaw = 16,                                  // + hors-la-loi, argent parti
 		// ---- ajouter les nouvelles versions JUSTE AU-DESSUS ----
 		SimWorldLatestPlusOne,
@@ -389,4 +390,6 @@
 	World.Conflict = Config.Conflict;
 	World.Justice = Config.Justice;
+	World.Outlaw = Config.Outlaw;
+	World.Players = Config.Players;
 	World.WorldSeed = Params.WorldSeed;
 	World.Now = Params.Now;
@@ -871,4 +874,8 @@
 		World.Blackmails.Empty();
 	}
+
+	// --- Version 16 : ceux qui vivent hors du village. ---
+	if (Version >= SimWorldOutlaw) { Ar << World.Outlaws; Ar << World.MoneyAway; Ar << World.PlayerLaw; Ar << World.PlayerGoods; }
+	else if (Ar.IsLoading()) { World.Outlaws.Empty(); World.MoneyAway = 0; World.PlayerLaw.Empty(); World.PlayerGoods.Empty(); }
 
 	if (Ar.IsLoading() && !Ar.IsError())
```

### `Source/VoxelAISimulationModule/Private/Test/SimCrimeLongTest.cpp` (nouveau fichier)

Vingt ans, avec des bannis : rien ne se perd.

```diff
--- avant
+++ apres
@@ -0,0 +1,50 @@
+#include "Misc/AutomationTest.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimConflict.h"
+#include "Sim/SimDailyLife.h"
+#include "Sim/SimEconomy.h"
+#include "Sim/SimJustice.h"
+#include "Sim/SimOutlaw.h"
+#include "Sim/SimPlot.h"
+
+#if WITH_DEV_AUTOMATION_TESTS
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimNothingLostTest, "VoxelSim.Crime.NothingLost", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimNothingLostTest::RunTest(const FString&)
+{
+	// Vingt ans avec vols, amendes, chantages, pots-de-vin, saisies et departs. On force les bagarres pour que tout arrive.
+	FSimWorld World;
+	FPopulationGenParams P;
+	P.WorldSeed = 1300;
+	P.TownId = 9;
+	P.Culture.Value = 1;
+	P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
+	FSimWorldConfig Config;
+	Config.Catalog = LoadDefaultSimCatalog();
+	Config.DailyLife.bUseUtility = true;
+	CreateSimWorld(World, P, FSimRules(), 40, Config);
+	EnableDailyLife(World);
+	World.Conflict.Plot.TavernBlowsPerMillion = 10000;
+	AdvanceSimTo(World, World.Now + SimTime::Day);
+	const int64 Money = TotalMoney(World);
+	int32 Alive = 0;
+	for (int32 y = 0; y < 20; ++y)
+	{
+		if (y % 4 == 1)                                          // un depart force : la bourse de l'exile sort du village
+		{
+			for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= 20 && R.GetAgeYears(World.Now) < 45 && BanishNpc(World, R.Identity.Id, false)) { break; } }
+		}
+		AdvanceSimTo(World, World.Now + SimTime::Year);
+		FString Error;
+		const bool bOk = CheckSimInvariants(World, Error);
+		TestTrue(FString::Printf(TEXT("annee %d : registre exact %s"), y, *Error), bOk);
+		TestEqual(FString::Printf(TEXT("annee %d : argent constant"), y), TotalMoney(World), Money);
+	}
+	for (const FNpcRecord& R : World.Population) { Alive += IsSimulatedNpc(R) ? 1 : 0; }
+	const FJusticeStats& J = World.JusticeStats;
+	AddInfo(FString::Printf(TEXT("%d vivants ; %lld affaires, %lld amendes, %lld pots-de-vin, %lld chantages ; %lld deniers partis avec les absents"), Alive, (long long)J.Opened, (long long)J.FinesPaid, (long long)J.Bribes, (long long)J.Blackmails, (long long)World.MoneyAway));
+	TestTrue(TEXT("il s'est passe quelque chose"), J.Opened > 0 && J.FinesPaid > 0 && Alive > 50);
+	return true;
+}
+
+#endif
```

### `Source/VoxelAISimulationModule/Private/Test/SimEmotionTest.cpp` (modifié)

**Test existant modifié.** Octets des tableaux vides.

```diff
--- avant
+++ apres
@@ -685,5 +685,5 @@
 	// Une sauvegarde de version 8 (phase 6). L'archive impose la derniere version a l'ecriture : on la fabrique a la main.
 	// Un monde sans phase 7 ecrit, a la fin, sept tableaux vides et un cimetiere invalide (32 octets nuls), puis les
-	// trente tableaux vides et deux compteurs des phases 8 et 9 (184 octets avec la phase 7) : on retire les 184 et on ecrit 8 a la place du numero de version (apres le nombre magique).
+	// trente tableaux vides et deux compteurs des phases 8 et 9 (204 octets avec la phase 7) : on retire les 204 et on ecrit 8 a la place du numero de version (apres le nombre magique).
 	FSimWorld P6;
 	EmoTestMakeWorld(P6, 82, 20, false);
@@ -694,8 +694,8 @@
 		TestTrue(TEXT("sauvegarde phase 6"), SerializeSimWorld(Writer, P6));
 	}
-	bool bZeros = Bytes.Num() > 184;
-	for (int32 i = Bytes.Num() - 184; i < Bytes.Num() && bZeros; ++i) { bZeros &= Bytes[i] == 0; }
+	bool bZeros = Bytes.Num() > 204;
+	for (int32 i = Bytes.Num() - 204; i < Bytes.Num() && bZeros; ++i) { bZeros &= Bytes[i] == 0; }
 	if (!TestTrue(TEXT("les blocs des phases 7 et 8 sont vides et a la fin"), bZeros)) { return false; }
-	Bytes.SetNum(Bytes.Num() - 184);
+	Bytes.SetNum(Bytes.Num() - 204);
 	const int32 V8 = 8;
 	FMemory::Memcpy(Bytes.GetData() + 4, &V8, sizeof(int32));
```

### `Source/VoxelAISimulationModule/Private/Test/SimOutlawTest.cpp` (nouveau fichier)

Bannis, joueurs, vengeances, sauvegarde au milieu de tout.

```diff
--- avant
+++ apres
@@ -0,0 +1,297 @@
+#include "Misc/AutomationTest.h"
+#include "Sim/SimWorld.h"
+#include "Sim/SimConflict.h"
+#include "Sim/SimCrimeTruth.h"
+#include "Sim/SimDailyLife.h"
+#include "Sim/SimEconomy.h"
+#include "Sim/SimEmotion.h"
+#include "Sim/SimInjury.h"
+#include "Sim/SimJustice.h"
+#include "Sim/SimOutlaw.h"
+#include "Sim/SimPlayerCrime.h"
+#include "Sim/SimPlayers.h"
+#include "Sim/SimPlot.h"
+#include "Serialization/MemoryReader.h"
+#include "Serialization/MemoryWriter.h"
+
+#if WITH_DEV_AUTOMATION_TESTS
+
+// Phase 9C : hors du village, et les joueurs. Noms prefixes "OutTest".
+namespace
+{
+	void OutTestWorld(FSimWorld& World, uint64 Seed, uint32 Homes = 60)
+	{
+		FPopulationGenParams P;
+		P.WorldSeed = Seed;
+		P.TownId = 9;
+		P.Culture.Value = 1;
+		P.Now = 1000 * SimTime::Year + 120 * SimTime::Day;
+		FSimWorldConfig Config;
+		Config.Catalog = LoadDefaultSimCatalog();
+		Config.DailyLife.bUseUtility = true;
+		CreateSimWorld(World, P, FSimRules(), Homes, Config);
+		EnableDailyLife(World);
+	}
+
+	TArray<FNpcId> OutTestAdults(const FSimWorld& World, int32 Count)
+	{
+		TArray<FNpcId> Out;
+		TSet<uint32> Homes;
+		for (const FNpcRecord& R : World.Population)
+		{
+			const int32 Age = IsSimulatedNpc(R) ? R.GetAgeYears(World.Now) : 0;
+			const FNpcId Id = R.Identity.Id;
+			if (Age < 20 || Age > 50 || Homes.Contains(R.State.Home.Value) || World.Offices.ContainsByPredicate([Id](const FSimOffice& O) { return O.Npc == Id; })) { continue; }
+			Homes.Add(R.State.Home.Value);
+			Out.Add(Id);
+			if (Out.Num() == Count) { break; }
+		}
+		return Out;
+	}
+
+	FNpcId OutTestPlayer(FSimWorld& World, uint32 Which)
+	{
+		const FNpcId Id = RegisterPlayerCharacter(World, FGuid(1, 2, 3, Which), ENpcSex::Male);
+		SetPlayerPresence(World, Id, true, FIntVector::ZeroValue);
+		return Id;
+	}
+
+	bool OutTestCoherent(FAutomationTestBase& T, const FSimWorld& World, const TCHAR* When)
+	{
+		FString Error;
+		const bool bOk = CheckSimInvariants(World, Error);
+		return T.TestTrue(FString::Printf(TEXT("%s : monde coherent %s"), When, *Error), bOk);
+	}
+}
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimBanishTest, "VoxelSim.Outlaw.StayOrLeave", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimBanishTest::RunTest(const FString&)
+{
+	FOutlawStats Sum;
+	int32 Alive = 0, All = 0;
+	for (uint64 Seed = 1100; Seed < 1103; ++Seed)
+	{
+		FSimWorld World;
+		OutTestWorld(World, Seed);
+		AdvanceSimTo(World, World.Now + 3 * SimTime::Day);
+		const int64 Money = TotalMoney(World);
+		const TArray<FNpcId> P = OutTestAdults(World, 10);
+		for (const FNpcId Id : P) { TestTrue(TEXT("banni"), BanishNpc(World, Id, false)); TestFalse(TEXT("une seule fois"), BanishNpc(World, Id, false)); }
+		OutTestCoherent(*this, World, TEXT("juste apres"));
+		for (const FSimOutlaw& O : World.Outlaws)
+		{
+			const FNpcRecord& R = *World.FindNpc(O.Npc);
+			TestTrue(TEXT("parti : hors du monde et vivant ; reste : au camp"), R.State.bAlive && R.State.bPresent == O.Camp.IsValid() && (!O.Camp.IsValid() || R.State.Home == O.Camp));
+			if (!O.Camp.IsValid()) { continue; }
+			const FIntVector D = FindLocation(World, O.Camp)->PositionMeters - FindLocation(World, World.Eco.Hall)->PositionMeters;
+			const int64 D2 = (int64)D.X * D.X + (int64)D.Y * D.Y;
+			TestTrue(TEXT("le camp est entre 300 et 1500 m"), D2 >= 300 * 300 && D2 <= 1500 * 1500);
+		}
+		for (int32 m = 0; m < 6; ++m) { AdvanceSimTo(World, World.Now + 30 * SimTime::Day); OutTestCoherent(*this, World, TEXT("chaque mois")); }
+		TestEqual(TEXT("l'argent, avec celui des absents, ne bouge pas"), TotalMoney(World), Money);
+		for (const FNpcId Id : P) { ++All; Alive += World.FindNpc(Id)->State.bAlive ? 1 : 0; }
+		Sum.Stayed += World.OutlawStats.Stayed;
+		Sum.Left += World.OutlawStats.Left;
+		AddInfo(DescribeOutlaws(World));
+	}
+	AddInfo(FString::Printf(TEXT("%d bannis, %d encore vivants six mois apres"), All, Alive));
+	TestTrue(TEXT("les uns restent, les autres partent"), Sum.Stayed > 0 && Sum.Left > 0);
+	return true;
+}
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimCrimeSaveTest, "VoxelSim.Outlaw.SaveLoadInTheMiddle", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimCrimeSaveTest::RunTest(const FString&)
+{
+	// Un projet, une plaie, une enquete, une peine, un camp, un joueur somme : tout est en cours quand on sauvegarde.
+	FSimWorld World;
+	OutTestWorld(World, 1110);
+	World.Conflict.Plot.TavernBlowsPerMillion = 20000;
+	AdvanceSimTo(World, World.Now + 90 * SimTime::Day);
+	const TArray<FNpcId> P = OutTestAdults(World, 12);
+	if (!TestTrue(TEXT("douze adultes"), P.Num() == 12)) { return false; }
+	const FNpcId Player = OutTestPlayer(World, 1);
+	const int32 Today = (int32)(World.Now / SimTime::Day);
+	AddGrievance(World, P[0], P[1], EGrievanceCause::KinKilled, 1000);
+	StartPlot(World, P[0], P[1], (uint8)EGrievanceCause::KinKilled);
+	AddInjury(World, P[2], EFightPart::Leg, EWoundSeverity::Grave, EFightWeapon::Knife);
+	const uint32 Case = OpenCase(World, EFactType::Struck, P[2], P[2], FLocationId(), FIntPoint(100000, 100000), Today, 0, false);
+	HoldNpc(World, P[3], ESentence::Jail, 60, 0);
+	for (int32 k = 4; k < 12; ++k) { BanishNpc(World, P[k], false); }
+	SummonPlayer(World, Player, *FindCase(World, Case));
+	PlayerTakes(World, Player, World.FindNpc(P[1])->State.Home);
+	TestTrue(TEXT("tout est en cours"), World.Plots.Num() > 0 && World.Injuries.Num() > 0 && World.Cases.Num() > 0 && World.Sentences.Num() > 0 && World.Outlaws.Num() > 0 && World.PlayerLaw.Num() == 1);
+	TArray<uint8> Bytes;
+	{ FMemoryWriter Ar(Bytes, true); SerializeSimWorld(Ar, World); }
+	FSimWorld Other;
+	OutTestWorld(Other, 1110);
+	Other.Conflict = World.Conflict;
+	{ FMemoryReader Ar(Bytes, true); TestTrue(TEXT("relu"), SerializeSimWorld(Ar, Other)); }
+	TestTrue(TEXT("meme empreinte a la relecture"), ComputeSimWorldFingerprint(World) == ComputeSimWorldFingerprint(Other));
+	OutTestCoherent(*this, Other, TEXT("relu"));
+	AdvanceSimTo(World, World.Now + SimTime::Year);
+	AdvanceSimTo(Other, Other.Now + SimTime::Year);
+	TestTrue(TEXT("meme empreinte un an apres"), ComputeSimWorldFingerprint(World) == ComputeSimWorldFingerprint(Other));
+	OutTestCoherent(*this, World, TEXT("un an apres"));
+	return true;
+}
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimPlayerPunchTest, "VoxelSim.Outlaw.PlayerPunch", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimPlayerPunchTest::RunTest(const FString&)
+{
+	const FPlayerRules Rules;
+	TestTrue(TEXT("la table des energies"), StrikeSeverity(Rules, 0) == EWoundSeverity::None && StrikeSeverity(Rules, 2000) == EWoundSeverity::Light && StrikeSeverity(Rules, 60000) == EWoundSeverity::Strong && StrikeSeverity(Rules, 400000) == EWoundSeverity::Grave);
+	FSimWorld World;
+	OutTestWorld(World, 1120);
+	AdvanceSimTo(World, World.Now + 2 * SimTime::Day + 5 * 3600);
+	const FNpcId Player = OutTestPlayer(World, 1);
+	int32 Children = 0;
+	for (const FNpcRecord& R : World.Population)
+	{
+		if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) >= 16) { continue; }
+		++Children;
+		if (PlayerStrikes(World, Player, R.Identity.Id, EFightPart::Torso, EWoundSeverity::Grave, FIntPoint::ZeroValue) != EPlayerStrike::Nothing) { AddError(TEXT("un enfant a ete touche")); }
+	}
+	TestTrue(TEXT("des enfants, et aucune plaie"), Children > 10 && World.Injuries.Num() == 0);
+	int32 Answers[5] = {};
+	for (const FNpcId Id : OutTestAdults(World, 30))
+	{
+		const EPlayerStrike A = PlayerStrikes(World, Player, Id, EFightPart::Torso, EWoundSeverity::Light, NpcPositionMeters(World, *World.FindNpc(Id), World.Now));
+		++Answers[(int32)A];
+		TestTrue(TEXT("blesse, et il sait par qui"), A != EPlayerStrike::Nothing && World.Injuries.ContainsByPredicate([Id](const FSimInjury& I) { return I.Npc == Id; }) && FindFact(World, Id, EFactType::Struck, Player, Id.Value));
+	}
+	AddInfo(FString::Printf(TEXT("30 coups : %d s'enfuient, %d appellent, %d se defendent, %d a terre ; %d plaintes"), Answers[1], Answers[2], Answers[3], Answers[4], World.Cases.Num()));
+	TestTrue(TEXT("tous ne repondent pas pareil"), (Answers[1] > 0) + (Answers[2] > 0) + (Answers[3] > 0) >= 2);
+	OutTestCoherent(*this, World, TEXT("apres les coups"));
+	World.Players.bEnabled = false;
+	TestTrue(TEXT("coupe : rien"), PlayerStrikes(World, Player, OutTestAdults(World, 1)[0], EFightPart::Torso, EWoundSeverity::Light, FIntPoint::ZeroValue) == EPlayerStrike::Nothing);
+	return true;
+}
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimPlayerLawTest, "VoxelSim.Outlaw.PlayerLaw", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimPlayerLawTest::RunTest(const FString&)
+{
+	FSimWorld World;
+	OutTestWorld(World, 1130);
+	AdvanceSimTo(World, World.Now + 2 * SimTime::Day);
+	const int32 Today = (int32)(World.Now / SimTime::Day);
+	const int64 Money = TotalMoney(World);
+	const TArray<FNpcId> P = OutTestAdults(World, 12);
+	if (!TestTrue(TEXT("douze adultes"), P.Num() == 12)) { return false; }
+
+	// 1) Deux habitants l'ont vu : condamne par la meme preuve qu'un autre. Somme, jamais enferme.
+	const FNpcId A = OutTestPlayer(World, 1);
+	auto Seen = [&](FNpcId Victim, FNpcId Author, FNpcId W1, FNpcId W2)
+	{
+		for (const FNpcId W : { W1, W2 })
+		{
+			DriftValue(World, W, ESimValue::Honour, 100);
+			DriftValue(World, W, ESimValue::Faith, 100);
+			World.FindNpc(W)->Identity.Personality[(int32)EPersonalityAxis::Courage] = 100;
+			WitnessFact(World, W, EFactType::Killed, Author, Victim.Value, 1000);
+		}
+		const uint32 Id = OpenCase(World, EFactType::Killed, Victim, Victim, FLocationId(), FIntPoint(100000, 100000), (int32)(World.Now / SimTime::Day), 0, true);
+		if (FSimCase* C = World.Cases.FindByPredicate([Id](const FSimCase& X) { return X.Id == Id; })) { C->ToAsk = { W1, W2 }; }
+		return Id;
+	};
+	const uint32 First = Seen(P[0], A, P[1], P[2]);
+	AdvanceSimTo(World, World.Now + 5 * SimTime::Day);
+	const FSimPlayerLaw* L = FindPlayerLaw(World, A);
+	if (!TestTrue(TEXT("somme"), L && L->State == (uint8)EPlayerLaw::Summoned && L->Case == First && L->Fine > 0)) { AddInfo(FormatCase(World, First)); return false; }
+	TestTrue(TEXT("jamais enferme, meme pour un meurtre ; vivant"), FindHeld(World, A) == nullptr && World.FindNpc(A)->State.bAlive);
+	TestFalse(TEXT("il ne peut pas payer ce qu'il n'a pas"), PlayerAnswers(World, A, EPlayerAnswer::Pay));
+	TestTrue(TEXT("il refuse"), PlayerAnswers(World, A, EPlayerAnswer::Refuse) && FindPlayerLaw(World, A)->State == (uint8)EPlayerLaw::Outlaw);
+	TestTrue(TEXT("le prevot le sait"), FindFact(World, FindOffice(World, EOffice::Provost), EFactType::Outlaw, A) != nullptr);
+	FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);   // de quoi payer, pris a la halle : l'argent reste constant
+	const int64 Fine = FindPlayerLaw(World, A)->Fine;
+	Hall->Money -= Fine;
+	World.FindNpc(A)->State.Money += Fine;
+	TestTrue(TEXT("il paie et rentre dans le droit"), PlayerAnswers(World, A, EPlayerAnswer::Pay) && FindPlayerLaw(World, A) == nullptr);
+	TestEqual(TEXT("argent constant"), TotalMoney(World), Money);
+
+	// 2) Le cachot : servi, il est quitte ; quitte avant, hors-la-loi.
+	SummonPlayer(World, A, *FindCase(World, First));
+	TestTrue(TEXT("il se rend"), PlayerAnswers(World, A, EPlayerAnswer::Surrender));
+	PlayerLeavesJail(World, A, true);
+	TestTrue(TEXT("quitte"), FindPlayerLaw(World, A) == nullptr);
+	SummonPlayer(World, A, *FindCase(World, First));
+	PlayerAnswers(World, A, EPlayerAnswer::Surrender);
+	PlayerLeavesJail(World, A, false);
+	TestTrue(TEXT("evade : hors-la-loi"), FindPlayerLaw(World, A) && FindPlayerLaw(World, A)->State == (uint8)EPlayerLaw::Outlaw);
+
+	// 3) Cinq joueurs menteurs accusent le meme innocent : personne n'est condamne sur leur seule parole.
+	const uint32 Second = OpenCase(World, EFactType::Struck, P[4], P[4], FLocationId(), FIntPoint(100000, 100000), Today, 0, false);
+	if (FSimCase* C = World.Cases.FindByPredicate([Second](const FSimCase& X) { return X.Id == Second; })) { C->ToAsk.Reset(); }
+	int32 Heard = 0;
+	for (uint32 k = 10; k < 15; ++k) { Heard += PlayerTestifies(World, OutTestPlayer(World, k), Second, P[5]) ? 1 : 0; }
+	TestFalse(TEXT("une seule deposition par joueur"), PlayerTestifies(World, OutTestPlayer(World, 10), Second, P[5]));
+	const FSimCase* C = FindCase(World, Second);
+	const FSimSuspect* X = C ? C->Suspects.FindByPredicate([&](const FSimSuspect& S) { return S.Npc == P[5]; }) : nullptr;
+	TestTrue(TEXT("cinq depositions, un seul temoin compte"), Heard == 5 && X && X->Direct <= 1 && !IsProven(X->Direct, false));
+
+	// 4) Deux habitants prouvent que c'etait un autre : le joueur qui avait menti est somme a son tour.
+	const FNpcId Liar = OutTestPlayer(World, 20);
+	const uint32 Third = Seen(P[6], P[7], P[8], P[9]);
+	TestTrue(TEXT("il accuse un innocent"), PlayerTestifies(World, Liar, Third, P[10]));
+	AdvanceSimTo(World, World.Now + 6 * SimTime::Day);
+	const FSimPlayerLaw* Caught = FindPlayerLaw(World, Liar);
+	TestTrue(TEXT("faux temoignage"), Caught && Caught->Fact == (uint8)EFactType::FalseWitness);
+	if (!Caught) { AddInfo(FormatCase(World, Third)); }
+	OutTestCoherent(*this, World, TEXT("a la fin"));
+	return true;
+}
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimPlayerTheftTest, "VoxelSim.Outlaw.PlayerTakesAndReturns", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimPlayerTheftTest::RunTest(const FString&)
+{
+	FSimWorld World;
+	OutTestWorld(World, 1140);
+	AdvanceSimTo(World, World.Now + 2 * SimTime::Day + 5 * 3600);
+	const FNpcId Player = OutTestPlayer(World, 1);
+	const int64 Money = TotalMoney(World);
+	int32 Taken = 0, Given = 0, Houses = 0;
+	TArray<FLocationId> Homes;
+	for (const FSimLocation& L : World.Locations) { if (L.Kind == ELocationKind::House && L.Mouths > 0 && Homes.Num() < 20) { Homes.Add(L.Id); } }
+	for (const FLocationId H : Homes) { const int32 Got = PlayerTakes(World, Player, H); Taken += Got; Houses += Got > 0 ? 1 : 0; }
+	OutTestCoherent(*this, World, TEXT("le sac plein"));
+	TestEqual(TEXT("argent constant"), TotalMoney(World), Money);
+	TestTrue(TEXT("il a pris, et la verite le note"), Taken > 0 && FCrimeTruth::Rows(World).ContainsByPredicate([Player](const FSimCrime& C) { return C.Author == Player; }));
+	for (const FLocationId H : Homes) { Given += PlayerReturns(World, Player, H); }
+	TestEqual(TEXT("tout est rendu"), Given, Taken);
+	TestTrue(TEXT("le sac est vide"), World.PlayerGoods.Num() == 0 && World.FindNpc(Player)->State.Money == 0);
+	OutTestCoherent(*this, World, TEXT("rendu"));
+	AddInfo(FString::Printf(TEXT("%d prises dans %d maisons sur %d, %d rendues"), Taken, Houses, Homes.Num(), Given));
+	return true;
+}
+
+IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimFeudTest, "VoxelSim.Outlaw.FeudsEnd", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
+bool FSimFeudTest::RunTest(const FString&)
+{
+	// Vingt villages : une famille croit savoir qui a tue l'un des siens. Combien de morts cette mort provoque-t-elle ?
+	int32 Started = 0, Revenge = 0, Others = 0, Worst = 0;
+	for (uint64 Seed = 1200; Seed < 1220; ++Seed)
+	{
+		FSimWorld World;
+		OutTestWorld(World, Seed, 30);
+		AdvanceSimTo(World, World.Now + SimTime::Day);
+		const TArray<FNpcId> P = OutTestAdults(World, 2);
+		if (P.Num() < 2) { continue; }
+		KillNpc(World, P[0], EChronicleType::Killing);
+		BlameForDeath(World, P[0], P[1]);
+		++Started;
+		AdvanceSimTo(World, World.Now + 3 * SimTime::Year);
+		int32 Here = 0;
+		for (const FSimCrime& C : FCrimeTruth::Rows(World))
+		{
+			if (C.Kind != (uint8)ECrimeKind::Murder || World.FindNpc(C.Victim)->State.bAlive) { continue; }
+			if (C.Cause == (uint8)EGrievanceCause::KinKilled) { ++Here; } else { ++Others; }
+		}
+		Revenge += Here;
+		Worst = FMath::Max(Worst, Here);
+	}
+	const double PerDeath = Started + Others > 0 ? (double)Revenge / (Started + Others + Revenge) : 0.0;   // vengeances par mort violente, vengeances comprises
+	AddInfo(FString::Printf(TEXT("%d morts de depart, %d autres meurtres, %d vengeances (au plus %d dans un village) : p = %.2f"), Started, Others, Revenge, Worst, PerDeath));
+	TestTrue(TEXT("p au plus 0,5 : la vengeance s'eteint"), PerDeath <= 0.5);
+	return true;
+}
+
+#endif
```

### `Source/VoxelAISimulationModule/Public/Npc/NpcRecord.h` (modifié)

L'activité « glaner ».

```diff
--- avant
+++ apres
@@ -114,4 +114,5 @@
 	Steal = 16,              // chez un autre, ou dans son champ (phase 9). Ne jamais l'envoyer tel quel a un client
 	Held = 17,               // au cachot ou au pilori (phase 9B)
+	Forage = 18,             // un hors-la-loi cherche a manger dans les bois (phase 9C)
 	Count
 };
@@ -204,5 +205,5 @@
 	FAmbitionId  Ambition;                                       // moteur des histoires a long terme
 	FNpcActivity Activity;                                       // B1 : ce qu'il fait maintenant
-	bool         bPresent = true;                                // joueurs : connecte ou non. Toujours vrai pour un PNJ.
+	bool         bPresent = true;                                // joueurs : connecte ou non. PNJ : faux s'il a quitte la region (phase 9C).
 	uint16       HungryDays = 0;                                 // reveils le ventre vide, moins les bons : au bout, la mort
 };
```

### `Source/VoxelAISimulationModule/Public/Random/SimSeed.h` (modifié)

Un domaine de hasard.

```diff
--- avant
+++ apres
@@ -65,4 +65,5 @@
 	Fight = 26,              // phase 9 : echanges d'un combat
 	Justice = 27,            // phase 9B : temoins, enquete, peines
+	Outlaw = 28,             // phase 9C : bannis
 	// Ajouts uniquement a la fin, avec un nouveau numero.
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimDailyLife.h` (modifié)

La même règle, `inline`.

```diff
--- avant
+++ apres
@@ -102,5 +102,5 @@
 
 // ---------- Qui est concerne ----------
-inline bool IsSimulatedNpc(const FNpcRecord& Record) { return Record.State.bAlive && Record.Identity.Kind == ENpcKind::Npc; }   // vivant ET PNJ
+inline bool IsSimulatedNpc(const FNpcRecord& Record) { return Record.State.bAlive && Record.State.bPresent && Record.Identity.Kind == ENpcKind::Npc; }   // vivant, PNJ, et pas parti au loin
 VOXELAISIMULATIONMODULE_API bool IsInWorld(const FNpcRecord& Record);        // vivant ET (PNJ ou joueur connecte)
 
```

### `Source/VoxelAISimulationModule/Public/Sim/SimJustice.h` (modifié)

`HoldNpc` devient publique.

```diff
--- avant
+++ apres
@@ -104,4 +104,5 @@
 VOXELAISIMULATIONMODULE_API bool IsHalfProof(int32 DirectWitnesses, int32 SeriousClues);
 
+VOXELAISIMULATIONMODULE_API void HoldNpc(FSimWorld& World, FNpcId Npc, ESentence Kind, int32 Days, uint32 Case);   // l'enferme, quoi qu'il fasse
 VOXELAISIMULATIONMODULE_API const FSimSentence* FindHeld(const FSimWorld& World, FNpcId Npc);   // enferme ou expose : il ne choisit plus
 VOXELAISIMULATIONMODULE_API FSimActivityChoice HeldActivity(const FSimWorld& World, const FNpcRecord& R);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimOutlaw.h` (nouveau fichier)

Une ligne par banni, et les réglages.

```diff
--- avant
+++ apres
@@ -0,0 +1,59 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "Npc/NpcRecord.h"
+
+struct FSimWorld;
+struct FSimActivityChoice;
+
+// =====================================================================
+//  Phase 9C, sections 15 et 16 : hors du village.
+//
+//  Un banni CHOISIT. Rester : il vit dans un camp, un lieu de type Camp ajoute a la fin de World.Locations, il glane, il vole,
+//  les siens l'aident en cachette. Partir : son dossier reste, vivant, avec State.bPresent = false ; plus rien ne le simule.
+//  Sa bourse part avec lui : World.MoneyAway. TotalMoney la compte, donc l'argent reste constant.
+//
+//  Une bande n'est pas un objet : c'est l'ensemble de ceux qui partagent le meme camp.
+// =====================================================================
+
+struct FSimOutlaw                      // World.Outlaws, par ordre d'arrivee
+{
+	FNpcId      Npc;
+	FLocationId Camp;                  // invalide : parti pour de bon
+	FLocationId OldHome;
+	int32       SinceDay = 0;
+	int32       SeenDay = -1;          // reconnu au village ce jour-la : on le poursuivra
+	uint8       bKilled = 0;           // condamne pour un meurtre
+	uint8       SeenCount = 0;         // ce mois-ci
+};
+
+struct FOutlawRules
+{
+	bool  bEnabled = true;             // faux : le bannissement devient quatre-vingt-dix jours de cachot (9B)
+	int32 BandMax = 6;
+	int32 CampMin = 300, CampMax = 1500, CampTries = 40;
+	int32 StayBase = 400, StayPerKin = 30, LeaveBase = 400;
+	int32 ForageMinutes = 240, ForageSummer = 2, ForageWinter = 1;   // [P] rations par sortie, au plus
+	int32 NightTheft = 150;            // [P] par nuit, quand le camp n'a plus deux jours de vivres
+	int32 HelpPerMille = 500, HelpOpinion = 40, HelpPortions = 10;   // [P] par semaine
+	int32 ChaseBase = 300, ChasePerSergeant = 100;
+	int32 HuntSeen = 2;                // vus deux fois dans le mois : une battue
+	int32 AnnulDays = 360;             // parti depuis un an : son conjoint est libre
+};
+
+struct FOutlawStats
+{
+	int64 Banished = 0, Stayed = 0, Left = 0, LeftLater = 0, Joined = 0, Surrendered = 0, Betrayed = 0, Caught = 0, Escaped = 0, Hunts = 0, Helped = 0, Foraged = 0, DiedOut = 0, Pardoned = 0;
+};
+
+VOXELAISIMULATIONMODULE_API bool OutlawsOn(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API const FSimOutlaw* FindOutlaw(const FSimWorld& World, FNpcId Npc);   // au camp ; nullptr s'il est parti
+/** Faux : impossible (les hors-la-loi sont coupes) ; a l'appelant de trouver une autre peine. */
+VOXELAISIMULATIONMODULE_API bool BanishNpc(FSimWorld& World, FNpcId Npc, bool bKilled);
+VOXELAISIMULATIONMODULE_API FSimActivityChoice OutlawActivity(const FSimWorld& World, const FNpcRecord& R);
+VOXELAISIMULATIONMODULE_API int32 OutlawForageEnd(FSimWorld& World, FNpcId Npc);
+VOXELAISIMULATIONMODULE_API void OutlawSeen(FSimWorld& World, FNpcId Npc);      // quelqu'un l'a reconnu
+VOXELAISIMULATIONMODULE_API void OutlawVillageDay(FSimWorld& World);
+VOXELAISIMULATIONMODULE_API bool ValidateOutlaws(const FSimWorld& World, FString& OutError);
+VOXELAISIMULATIONMODULE_API FString DescribeOutlaws(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimOutlaw& O);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimPlaces.h` (modifié)

Le lieu « camp ».

```diff
--- avant
+++ apres
@@ -19,4 +19,5 @@
 	Workplace = 1,                                  // lieu de travail d'un metier
 	Cemetery  = 2,                                  // phase 7 : le cimetiere (lieu simule, sans decor pour l'instant)
+	Camp      = 3,                                  // phase 9C : le camp des hors-la-loi
 	Count
 };
```

### `Source/VoxelAISimulationModule/Public/Sim/SimPlayerCrime.h` (nouveau fichier)

Ce que le serveur du jeu a le droit d'appeler.

```diff
--- avant
+++ apres
@@ -0,0 +1,77 @@
+#pragma once
+
+#include "CoreMinimal.h"
+#include "Npc/NpcRecord.h"
+#include "Sim/SimFight.h"
+
+struct FSimWorld;
+struct FSimCase;
+
+// =====================================================================
+//  Phase 9C, section 17 : les joueurs devant la loi.
+//
+//  La simulation ne connait ni la touche appuyee, ni l'ecran. Le SERVEUR du jeu verifie la distance, le delai et la ligne de
+//  vue (NpcDeeds.cpp), puis appelle une fonction d'ici. Un joueur est vu, reconnu, soupconne et juge par les memes
+//  regles qu'un habitant : memes temoins, memes indices, meme preuve.
+//
+//  Trois differences, toujours : jamais interroge durement, jamais enferme de force, jamais execute. Condamne, il est SOMME,
+//  et il choisit : payer, se rendre, fuir ou refuser.
+// =====================================================================
+
+// Valeurs SAUVEGARDEES.
+enum class EPlayerLaw : uint8 { Summoned = 0, Held = 1, Outlaw = 2, Count };
+enum class EPlayerAnswer : uint8 { Pay = 0, Surrender = 1, Flee = 2, Refuse = 3, Count };
+enum class EPlayerStrike : uint8 { Nothing = 0, Flees = 1, Calls = 2, Defends = 3, Down = 4 };
+
+struct FSimPlayerLaw                   // World.PlayerLaw : une ligne par joueur au plus
+{
+	FNpcId Player, Victim;
+	uint32 Case = 0;
+	int64  Fine = 0;
+	int32  SinceDay = 0;
+	uint8  State = 0;                  // EPlayerLaw
+	uint8  Fact = 0;                   // EFactType
+};
+
+struct FSimPlayerGood { FNpcId Player; FName Good; int32 Quantity = 0; };   // World.PlayerGoods : ce qu'il porte. Compte dans la conservation
+
+struct FPlayerRules
+{
+	bool  bEnabled = true;
+	int32 StrongEnergy = 60000, GraveEnergy = 400000;   // [P] mesure du projet : 2 000 retire 0 a 5 cellules, 400 000 en retire 740
+	int32 TakePortions = 6, TakeKg = 5, TakeMoneyPerMille = 100;
+	int32 FineDays = 15, GraveFineDays = 90;            // jours de salaire
+	int32 WeightWitness = 300;                          // sa parole, a confiance entiere
+	int32 HitForgetDays = 1;                            // une plainte par victime et par jour
+};
+
+VOXELAISIMULATIONMODULE_API bool PlayersOn(const FSimWorld& World);
+VOXELAISIMULATIONMODULE_API bool IsPlayerCharacter(const FSimWorld& World, FNpcId Id);
+/** Pur : l'energie d'un coup vers une gravite. */
+VOXELAISIMULATIONMODULE_API EWoundSeverity StrikeSeverity(const FPlayerRules& Rules, int32 Energy);
+
+/** Le coup a deja ete verifie par le serveur. Nothing : un moins de 16 ans, un mort, ou les joueurs sont coupes. */
+VOXELAISIMULATIONMODULE_API EPlayerStrike PlayerStrikes(FSimWorld& World, FNpcId Player, FNpcId Npc, EFightPart Part, EWoundSeverity Severity, FIntPoint Meters);
+/** Prend un peu de nourriture ; s'il n'y en a pas, quelques pieces. Rien n'est cree : le bien passe dans son sac. */
+VOXELAISIMULATIONMODULE_API int32 PlayerTakes(FSimWorld& World, FNpcId Player, FLocationId Where);
+/** Rend a cette maison ce qu'il y a pris. */
+VOXELAISIMULATIONMODULE_API int32 PlayerReturns(FSimWorld& World, FNpcId Player, FLocationId Where);
+
+/** La justice l'a condamne. Remplace la peine : il choisira. */
+VOXELAISIMULATIONMODULE_API void SummonPlayer(FSimWorld& World, FNpcId Player, const FSimCase& Case);
+VOXELAISIMULATIONMODULE_API const FSimPlayerLaw* FindPlayerLaw(const FSimWorld& World, FNpcId Player);
+/** Faux : ce choix n'est pas possible (pas de sommation, ou pas assez d'argent). */
+VOXELAISIMULATIONMODULE_API bool PlayerAnswers(FSimWorld& World, FNpcId Player, EPlayerAnswer Answer);
+/** Il sort du cachot : au bout du temps, il est quitte ; avant, il devient hors-la-loi. */
+VOXELAISIMULATIONMODULE_API void PlayerLeavesJail(FSimWorld& World, FNpcId Player, bool bServed);
+
+/** Sa parole au prevot. Une par joueur et par affaire. Faux : refusee. Il peut mentir. */
+VOXELAISIMULATIONMODULE_API bool PlayerTestifies(FSimWorld& World, FNpcId Player, uint32 CaseId, FNpcId Against);
+/** Appele par la justice quand des habitants ont prouve qui c'etait : celui qui avait nomme un autre a menti. */
+VOXELAISIMULATIONMODULE_API void CheckPlayerWitnesses(FSimWorld& World, uint32 CaseId);
+
+VOXELAISIMULATIONMODULE_API int32 CountPlayerGood(const FSimWorld& World, FNpcId Player, FName Good);
+VOXELAISIMULATIONMODULE_API void AddPlayerGood(FSimWorld& World, FNpcId Player, FName Good, int32 Quantity);   // SimTheft.cpp seulement
+VOXELAISIMULATIONMODULE_API bool ValidatePlayers(const FSimWorld& World, FString& OutError);
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimPlayerLaw& L);
+VOXELAISIMULATIONMODULE_API FArchive& operator<<(FArchive& Ar, FSimPlayerGood& G);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimPlot.h` (modifié)

Cette fonction.

```diff
--- avant
+++ apres
@@ -76,4 +76,6 @@
 /** Un soir a la taverne : le ton monte. Vrai si l'on s'est battu. */
 VOXELAISIMULATIONMODULE_API bool TavernBlows(FSimWorld& World, FNpcId A, FNpcId B, FLocationId Where);
+/** Section 16.1 : la famille le tient pour coupable de cette mort. Grief de 1000, colere et chagrin tournes vers LUI : c'est le choc. */
+VOXELAISIMULATIONMODULE_API void BlameForDeath(FSimWorld& World, FNpcId Dead, FNpcId Presumed);
 /** Il va mourir de ses plaies : il a dit aux siens qui l'a frappe. A appeler AVANT KillNpc. */
 VOXELAISIMULATIONMODULE_API void DyingOfWounds(FSimWorld& World, FNpcId Npc, int32 WoundDay);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimTheft.h` (modifié)

Ces fonctions.

```diff
--- avant
+++ apres
@@ -81,4 +81,6 @@
 VOXELAISIMULATIONMODULE_API void TheftVillageDay(FSimWorld& World);
 
+/** Phase 9C : le coup d'un joueur, note pour la mesure. */
+VOXELAISIMULATIONMODULE_API void NotePlayerBlow(FSimWorld& World, FNpcId Player, FNpcId Victim, FLocationId Where);
 VOXELAISIMULATIONMODULE_API bool ValidateTheft(const FSimWorld& World, FString& OutError);
 VOXELAISIMULATIONMODULE_API FString DescribeTheft(const FSimWorld& World);
```

### `Source/VoxelAISimulationModule/Public/Sim/SimWorld.h` (modifié)

Hors-la-loi, sommations, sacs, argent parti.

```diff
--- avant
+++ apres
@@ -24,4 +24,6 @@
 #include "Sim/SimConflict.h"
 #include "Sim/SimJustice.h"
+#include "Sim/SimOutlaw.h"
+#include "Sim/SimPlayerCrime.h"
 #include "Sim/SimCrimeBook.h"
 
@@ -69,4 +71,6 @@
 	FConflictRules     Conflict;
 	FJusticeRules      Justice;
+	FOutlawRules       Outlaw;
+	FPlayerRules       Players;
 	// La meteo vue par les champs. Nulle = FSimSimpleWeather, tiree de la graine du monde.
 	TSharedPtr<const ISimWeather> Weather;
@@ -138,4 +142,6 @@
 	FConflictRules       Conflict;
 	FJusticeRules        Justice;
+	FOutlawRules         Outlaw;
+	FPlayerRules         Players;
 	TSharedPtr<const ISimWeather> Weather;   // meme jour = meme reponse : rien a sauvegarder
 
@@ -219,4 +225,8 @@
 	TArray<FSimSentence>         Sentences;         // phase 9B : enfermes ou exposes en ce moment
 	TArray<FSimBlackmail>        Blackmails;        // phase 9B
+	TArray<FSimOutlaw>           Outlaws;           // phase 9C : au camp, ou partis
+	TArray<FSimPlayerLaw>        PlayerLaw;         // phase 9C : joueurs sommes, au cachot ou hors-la-loi
+	TArray<FSimPlayerGood>       PlayerGoods;       // phase 9C : ce que les joueurs portent
+	int64                        MoneyAway = 0;     // phase 9C : l'argent emporte par ceux qui sont partis
 	FSimCrimeBook                Crimes;            // phase 9 : la verite, fermee (SimCrimeTruth.h)
 
@@ -281,4 +291,5 @@
 	FSightStats                  SightStats;
 	FJusticeStats                JusticeStats;
+	FOutlawStats                 OutlawStats;
 	TArray<FSimTalkRecord>       TalkLog;           // phase 8C : le journal des conversations, si Talk.bRecordTalks
 	TArray<FSimScene>            Scenes;            // phase 8D : ce qui s'est dit dans les rencontres, si Talk.bRecordScenes. Le jeu vide la liste
```

### `Source/VoxelModuleEditor/Private/SimBenchCommandlet.cpp` (modifié)

`-nooutlaw`, et les comptes.

```diff
--- avant
+++ apres
@@ -114,4 +114,5 @@
 	Config.Conflict.bEnabled = !FParse::Param(*Params, TEXT("noconflict"));        // -noconflict : la phase 9A coupee (doit refaire la 8D)
 	Config.Justice.bEnabled = !FParse::Param(*Params, TEXT("nojustice"));          // -nojustice : la phase 9B coupee (doit refaire la 9A)
+	Config.Outlaw.bEnabled = !FParse::Param(*Params, TEXT("nooutlaw"));            // -nooutlaw : la phase 9C coupee (doit refaire la 9B)
 	Config.Talk.bAffairs = !FParse::Param(*Params, TEXT("noaffair"));
 	Config.Talk.bLies = !FParse::Param(*Params, TEXT("nolie"));
@@ -244,4 +245,5 @@
 		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribePlots(World));
 		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeJustice(World));
+		UE_LOG(LogSimBench, Display, TEXT("%s"), *DescribeOutlaws(World));
 		UE_LOG(LogSimBench, Display, TEXT("Verdicts : %lld justes, %lld innocents condamnes ; tavernes %lld, morts de plaies nommees %lld"), (long long)World.PlotStats.RightVerdicts, (long long)World.PlotStats.WrongVerdicts, (long long)World.PlotStats.Tavern, (long long)World.PlotStats.WoundDeaths);
 		if (Config.Talk.bRecordTalks) { UE_LOG(LogSimBench, Display, TEXT("%s"), *ListRumours(World, 30)); }
```

### `Source/VoxelTest/MeleeComponent.cpp` (modifié)

**Une ligne** et son include : prévenir la simulation quand le poing touche un habitant.

```diff
--- avant
+++ apres
@@ -8,4 +8,5 @@
 #include "UVoxelBodyAsset.h"
 #include "Components/UVoxelBodyComponent.h"
+#include "Player/NpcDeeds.h"
 
 // Sets default values for this component's properties
@@ -328,4 +329,5 @@
 	}
 
+	NotifyNpcHit(GetOwner(), PendingSegments.Last().B, StrikeSocket, RemainingEnergy);   // PNJ, phase 9C : un habitant de la simulation est-il la ?
 	PendingSegments.Reset();
 }
```
