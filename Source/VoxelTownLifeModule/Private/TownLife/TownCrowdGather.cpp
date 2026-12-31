#include "TownLife/TownCrowd.h"

#include "ChunckManager.h"
#include "Sim/SimFeast.h"
#include "Sim/SimGather.h"
#include "TownLife/TownCharacterSet.h"
#include "TownLife/TownGather.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInstanceDynamic.h"

// =====================================================================
//  PNJ, phase 11E : une ceremonie, une assemblee, une fete, dehors.
//
//  Le serveur donne a chacun sa place ; ici on l'y conduit a pied. Les 40 plus proches sont des personnages, les autres des
//  silhouettes de la couleur de leur tenue. Les mains levees se voient AUSSI sur les silhouettes : leur nombre est le vote.
// =====================================================================
namespace
{
	// Noms prefixes "Gth" : uniques dans le build unity de ce module.
	constexpr double GthWalkCmS = 150.0;
	constexpr double GthBudgetMs = 0.6;      // au-dela, les nouveaux personnages attendent l'image suivante
	constexpr double GthArriveCm = 700.0;     // celui qui arrive entre par le bord
	constexpr double GthLeaveS = 7.0;
	constexpr double GthRunCmS = 430.0;       // celui qui court : le temps du jeu va vingt-quatre fois plus vite que ses jambes
	constexpr double GthRunS = 20.0;          // au-dela, il est loin

	void GthAct(const FTownGatherView& V, const FTownGatherPerson& P, const FTownGatherSpot& S, FTownAct& Act)
	{
		Act.bSit = S.bSit;
		switch ((EGatherPose)P.Pose)
		{
		case EGatherPose::Lead:      Act.Gesture = ETownGesture::Preach; break;
		case EGatherPose::PrayKi:    Act.Gesture = ETownGesture::PrayKi; break;
		case EGatherPose::PrayMana:  Act.Gesture = ETownGesture::PrayMana; break;
		case EGatherPose::PrayFruit: Act.Gesture = ETownGesture::PrayFruit; break;
		case EGatherPose::HandUp:    Act.Gesture = ETownGesture::HandUp; break;
		case EGatherPose::Dance:     Act.Gesture = ETownGesture::Dance; break;
		case EGatherPose::EatDrink:  if (P.Npc % 3 == 0) { Act.bMug = true; } else { Act.Gesture = ETownGesture::Eat; } break;
		case EGatherPose::Contest:   Act.Gesture = V.Contest == (uint8)EContest::Riddles ? ETownGesture::Speak : V.Contest == (uint8)EContest::Race ? ETownGesture::Pant : V.Contest == (uint8)EContest::Joust ? ETownGesture::SpearReady : ETownGesture::Spar; break;
		case EGatherPose::Mourn:     Act.Gesture = ETownGesture::Mourn; break;
		// Phase 12A.
		case EGatherPose::Run:       Act.Gesture = P.Npc % 3 == 0 ? ETownGesture::CoverHead : ETownGesture::None; break;
		case EGatherPose::Frozen:    Act.Gesture = P.Npc % 2 == 0 ? ETownGesture::Cower : ETownGesture::None; break;
		case EGatherPose::Beg:       Act.Gesture = ETownGesture::PrayMana; break;
		case EGatherPose::Fight:     Act.Gesture = ETownGesture::Spar; break;
		case EGatherPose::Dig:       Act.Gesture = ETownGesture::Hoe; break;
		case EGatherPose::Tend:      Act.Gesture = ETownGesture::Nurse; break;
		case EGatherPose::Call:      Act.Gesture = ETownGesture::Speak; break;
		case EGatherPose::Body:      Act.bLie = true; break;
		default:                     Act.Gesture = ETownGesture::Listen; break;
		}
	}
	FLinearColor GthColor(const FOutfitDef& D) { return FLinearColor(D.Color); }
}

UMaterialInstanceDynamic* ATownCrowdActor::OutfitFor(int32 Outfit)
{
	const TArray<FOutfitDef>& Table = DefaultOutfits();
	if (!Characters || !Characters->ClothMaterial || !Table.IsValidIndex(Outfit)) { return nullptr; }
	if (OutfitCloths.Num() != Table.Num()) { OutfitCloths.SetNum(Table.Num()); }
	TObjectPtr<UMaterialInstanceDynamic>& MID = OutfitCloths[Outfit];
	if (!MID)
	{
		// Le materiau de l'utilisateur, s'il en a mis un dans la table ; sinon le tissu, a la couleur de la tenue.
		UMaterialInterface* Mine = Table[Outfit].Material.IsEmpty() ? nullptr : LoadObject<UMaterialInterface>(nullptr, *Table[Outfit].Material);
		MID = UMaterialInstanceDynamic::Create(Mine ? Mine : Characters->ClothMaterial.Get(), this);
		if (MID && !Mine) { MID->SetVectorParameterValue(TEXT("Color"), GthColor(Table[Outfit])); }
	}
	return MID;
}

void ATownCrowdActor::Dress(ATownResidentActor& Actor, uint32 Look, float HeightCm, uint8 Cloth, uint8 Badge)
{
	const TArray<FOutfitDef>& Table = DefaultOutfits();
	Actor.Assign(INDEX_NONE, Look, HeightCm, Cloth > 0 && Table.IsValidIndex(Cloth) ? OutfitFor(Cloth) : ClothFor(ETownTrade::Peasant), Characters->ClothSlot);
	const FOutfitDef* D = Badge > 0 && Table.IsValidIndex(Badge) ? &Table[Badge] : nullptr;
	Actor.SetEmblem(D ? D->Emblem : FString(), D ? OutfitFor(Badge) : nullptr, D && !D->Mesh.IsEmpty() ? LoadObject<UStaticMesh>(nullptr, *D->Mesh) : nullptr);
}

void ATownCrowdActor::EnsureGather()
{
	if (GatherProps.Num() > 0 || !PropLook.Cube) { return; }
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	auto Tint = [&](const FLinearColor& C) { UMaterialInstanceDynamic* M = Base ? UMaterialInstanceDynamic::Create(Base, this) : nullptr; if (M) { M->SetVectorParameterValue(TEXT("Color"), C); } return M; };
	auto Make = [&](const FString& Name, UStaticMesh* Mesh, UMaterialInterface* Look, bool bShadow)
	{
		UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this, *Name);
		C->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetGenerateOverlapEvents(false);
		C->SetCanEverAffectNavigation(false);
		C->SetCastShadow(bShadow);
		C->SetStaticMesh(Mesh);
		C->SetMaterial(0, Look);
		C->SetupAttachment(RootComponent);
		C->RegisterComponent();
		return C;
	};
	GatherBanner = Tint(FLinearColor(0.3f, 0.2f, 0.1f));
	UMaterialInterface* Looks[8] = { PropLook.Wood, PropLook.Metal, PropLook.Straw, Tint(FLinearColor(0.16f, 0.155f, 0.145f)), PropLook.Wood, GatherBanner, Tint(FLinearColor(1.f, 0.32f, 0.04f)), Tint(FLinearColor(0.52f, 0.49f, 0.43f)) };
	UStaticMesh* Round = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));   // le drap
	for (int32 k = 0; k < 8; ++k) { GatherProps.Add(Make(FString::Printf(TEXT("Rassemblement_%d"), k), k == 4 ? PropLook.Cylinder : k == 6 ? PropLook.Cone : k == 7 ? Round : PropLook.Cube, Looks[k], k != 6)); }
	const TArray<FOutfitDef>& Table = DefaultOutfits();
	for (int32 k = 0; k < Table.Num(); ++k) { GatherCrowd.Add(Make(FString::Printf(TEXT("Assistance_%d"), k), PropLook.Cylinder, Tint(GthColor(Table[k])), false)); }
	UMaterialInterface* Skin = Tint(FLinearColor(0.55f, 0.36f, 0.26f));
	GatherHeads = Make(TEXT("Assistance_tetes"), LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere")), Skin, false);
	GatherArms = Make(TEXT("Assistance_mains"), PropLook.Cylinder, Skin, false);
	GatherFire = NewObject<UPointLightComponent>(this, TEXT("Rassemblement_feu"));
	GatherFire->SetupAttachment(RootComponent);
	GatherFire->RegisterComponent();
	GatherFire->SetLightColor(FLinearColor(1.f, 0.55f, 0.22f));
	GatherFire->SetAttenuationRadius(1800.f);
	GatherFire->SetCastShadows(false);
	GatherFire->SetVisibility(false);
}

void ATownCrowdActor::ReleaseGather()
{
	for (TPair<uint32, FGatherBody>& P : GatherBodies) { if (P.Value.Actor) { P.Value.Actor->GetBody()->bPauseAnims = false; P.Value.Actor->GetBody()->SetComponentTickInterval(0.f); P.Value.Actor->SetEmblem(FString(), nullptr, nullptr); GiveBack(P.Value.Actor); } }
	GatherBodies.Reset();
	GatherActors.Reset();
	GatherKnown.Reset();
	GatherSince.Reset();
	GatherLeads.Reset();
	for (UInstancedStaticMeshComponent* C : GatherProps) { if (C) { C->ClearInstances(); } }
	for (UInstancedStaticMeshComponent* C : GatherCrowd) { if (C) { C->ClearInstances(); } }
	if (GatherHeads) { GatherHeads->ClearInstances(); }
	if (GatherArms) { GatherArms->ClearInstances(); }
	if (GatherFire) { GatherFire->SetVisibility(false); }
	GatherPropKey = GatherCrowdKey = 0;
}

void ATownCrowdActor::UpdateGather(const TArray<FTownGatherView>& Views, const AChunckManager& Manager, double GameSeconds, double TimeScale, const TArray<FVector>& ViewersCm)
{
	const double T0 = FPlatformTime::Seconds();
	const float Dt = GatherLastReal > 0.0 ? (float)FMath::Clamp(T0 - GatherLastReal, 0.0, 0.25) : 0.f;
	GatherLastReal = T0;
	GatherStats.People = GatherStats.Simple = GatherStats.Hands = GatherStats.Scenes = 0;
	if (Characters && !bGatherWarm && ViewersCm.Num() > 0)
	{
		// Au chargement, une image longue ne se voit pas : on y cree les corps de la premiere foule.
		bGatherWarm = true;
		TArray<ATownResidentActor*> New;
		for (int32 i = 0; i < TownGather::MaxPeople * 2; ++i) { if (ATownResidentActor* A = TakeActor(i % 2 == 0)) { New.Add(A); } }
		for (ATownResidentActor* A : New) { GiveBack(A); }
	}
	if (!Characters || ViewersCm.Num() == 0 || (Views.Num() == 0 && GatherBodies.Num() == 0))
	{
		if (GatherBodies.Num() > 0 || GatherPropKey != 0) { ReleaseGather(); }
		GatherKnown.Reset();
		return;
	}
	EnsureGather();
	if (GatherProps.Num() == 0) { return; }
	const double Real = GameSeconds / FMath::Max(TimeScale, 1.0);
	const FVector2D Eye(ViewersCm[0]);

	// 1) Qui est la, et ou est sa place. Les plus proches d'abord ; celui qui a deja un corps le garde un peu plus longtemps.
	struct FPick { const FTownGatherView* View; const FTownGatherPerson* Who; FTownGatherSpot Spot; double Dist; bool bRuns = false; FVector2D Goal = FVector2D::ZeroVector; };
	TArray<FPick> Picks;
	const FTownGatherView* Near = nullptr;
	double NearCm = TownGather::ShowCm;
	for (const FTownGatherView& V : Views)
	{
		const double D = FVector2D::Distance(V.CenterCm, Eye);
		const bool bDanger = V.Kind == EGatherKind::Danger;
		if (D > TownGather::ShowCm * (bDanger ? 4.0 : 1.0)) { continue; }
		++GatherStats.Scenes;
		if (D < NearCm) { NearCm = D; Near = &V; }
		for (const FTownGatherPerson& P : V.People)
		{
			if (TalkBodies.Contains(P.Npc) || SimBodies.Contains(P.Npc) || P.Pose == (uint8)EGatherPose::Covered) { continue; }
			FPick K{ &V, &P, bDanger ? TownGather::DangerSpot(P) : TownGather::Spot(V.Kind, V.bMourn, TownGather::SeatOf((EGatherPose)P.Pose), P.Slot, Real), 0.0 };
			K.Spot.Cm += V.CenterCm;
			if (bDanger && P.Pose == (uint8)EGatherPose::Run)
			{
				// Sans corps, il court quand meme : du depart vers l'arrivee, a la vitesse d'un homme.
				const double* Seen = GatherSince.Find(P.Npc);
				const double Since = T0 - (Seen ? *Seen : GatherSince.Add(P.Npc, T0));
				const FVector2D From = V.CenterCm + FVector2D(P.FromX, P.FromY) * 10.0;
				const double Way = FVector2D::Distance(From, K.Spot.Cm);
				const FGatherBody* Has = GatherBodies.Find(P.Npc);
				K.Goal = K.Spot.Cm;
				K.Spot.Cm = Has ? Has->Cm : FMath::Lerp(From, K.Spot.Cm, Way > 1.0 ? FMath::Min(1.0, Since * GthRunCmS / Way) : 1.0);
				K.Spot.SpeedCmS = (float)GthRunCmS;
				K.bRuns = true;
			}
			if (bDanger && FVector2D::Distance(K.Spot.Cm, Eye) > TownGather::ShowCm) { continue; }
			K.Dist = FVector2D::Distance(K.Spot.Cm, Eye) - (GatherBodies.Contains(P.Npc) ? 200.0 : 0.0);
			if (P.Pose == (uint8)EGatherPose::Lead) { K.Dist -= 1000.0; }     // celui que l'on ecoute se voit toujours en vrai
			GatherStats.Hands += P.Pose == (uint8)EGatherPose::HandUp ? 1 : 0;
			Picks.Add(K);
		}
	}
	Picks.StableSort([](const FPick& A, const FPick& B) { return A.Dist < B.Dist; });

	// 2) Les personnages.
	TSet<uint32> Kept, Now;
	const bool bFirst = GatherKnown.Num() == 0;
	GatherLeads.Reset();
	uint32 CrowdKey = 1;
	bool bMoving = false;
	const int32 Room = TownGather::MaxPeople;
	int32 Fresh = 0, Changed = 0;
	bool bWaiting = false;                                       // un corps vient d'etre cree : la suite a l'image suivante
	double OneMs = 0.0;                                          // la plus longue arrivee de cette image
	for (int32 i = 0; i < Picks.Num(); ++i)
	{
		const FPick& K = Picks[i];
		const FTownGatherPerson& Who = *K.Who;
		Now.Add(Who.Npc);
		if (Who.Pose == (uint8)EGatherPose::Lead) { GatherLeads.Add(Who.Npc, FVector(K.Spot.Cm, GroundZ(Manager, K.Spot.Cm) + Who.HeightCm)); }
		if (Kept.Num() >= Room)
		{
			CrowdKey = HashCombineFast(CrowdKey, HashCombineFast(Who.Npc, (uint32)Who.Pose * 65536u + Who.Slot));
			bMoving |= K.Spot.SpeedCmS > 0.f;
			continue;
		}
		FGatherBody* Body = GatherBodies.Find(Who.Npc);
		if (!Body)
		{
			// Quarante personnages d'un coup coutaient douze millisecondes. On les sort tant qu'il reste du temps ; les autres
			// attendent l'image suivante, en silhouette.
			if (bWaiting || (Fresh > 0 && (FPlatformTime::Seconds() - T0) * 1000.0 > GthBudgetMs))
			{
				CrowdKey = HashCombineFast(CrowdKey, HashCombineFast(Who.Npc, (uint32)Who.Pose * 65536u + Who.Slot));
				continue;
			}
			++Fresh;
			const double One = FPlatformTime::Seconds();
			// Creer un corps coute jusqu'a deux millisecondes, et ne se coupe pas. Une image pour le creer, la suivante pour l'habiller.
			TArray<TObjectPtr<ATownResidentActor>>& Free = Who.Sex == (uint8)ENpcSex::Female ? FreeWomen : FreeMen;
			if (Free.Num() == 0)
			{
				if (Fresh > 1) { --Fresh; }
				else if (ATownResidentActor* New = TakeActor(Who.Sex == (uint8)ENpcSex::Female)) { GiveBack(New); OneMs = FMath::Max(OneMs, (FPlatformTime::Seconds() - One) * 1000.0); }
				CrowdKey = HashCombineFast(CrowdKey, HashCombineFast(Who.Npc, (uint32)Who.Pose * 65536u + Who.Slot));
				bWaiting = true;
				continue;
			}
			ATownResidentActor* Actor = TakeActor(Who.Sex == (uint8)ENpcSex::Female);
			if (!Actor) { continue; }
			Body = &GatherBodies.Add(Who.Npc);
			Body->Actor = Actor;
			GatherActors.Add(Who.Npc, Actor);
			Dress(*Actor, Who.Look, (float)Who.HeightCm, Who.Cloth, Who.Badge);
			Body->Cloth = Who.Cloth;
			Body->Badge = Who.Badge;
			Body->Cm = K.Spot.Cm;
			Body->Yaw = K.Spot.Yaw;
			OneMs = FMath::Max(OneMs, (FPlatformTime::Seconds() - One) * 1000.0);
			if (!bFirst && K.View->Kind != EGatherKind::Danger && !GatherKnown.Contains(Who.Npc))        // il vient d'arriver : il entre par le bord, a pied
			{
				const FVector2D Out = (K.Spot.Cm - K.View->CenterCm).GetSafeNormal();
				Body->Cm += (Out.IsNearlyZero() ? FVector2D(-1.0, 0.0) : Out) * GthArriveCm;
			}
		}
		// Se changer coute autant qu'arriver : meme budget. Celui qui attend garde son ancien habit une image de plus.
		else if ((Body->Cloth != Who.Cloth || Body->Badge != Who.Badge) && (Changed == 0 || (FPlatformTime::Seconds() - T0) * 1000.0 <= GthBudgetMs))
		{
			++Changed;
			Dress(*Body->Actor, Who.Look, (float)Who.HeightCm, Who.Cloth, Who.Badge);
			Body->Cloth = Who.Cloth;
			Body->Badge = Who.Badge;
		}
		Kept.Add(Who.Npc);
		Body->LeaveAt = 0.0;
		Body->Away = K.View->CenterCm;
		FTownAct Act;
		GthAct(*K.View, Who, K.Spot, Act);
		Body->bRuns = K.bRuns;
		Body->Goal = K.Goal;
		Body->Actor->GetBody()->bPauseAnims = Act.bLie;               // immobile : il ne respire pas
		if (K.bRuns)
		{
			const FVector2D Way = K.Goal - Body->Cm;
			const double Far = Way.Size();
			if (Far > 30.0) { Body->Cm += Way / Far * FMath::Min(Far, GthRunCmS * Dt); Body->Yaw = (float)FMath::RadiansToDegrees(FMath::Atan2(Way.Y, Way.X)); }
			Body->Actor->GetBody()->SetComponentTickInterval(K.Dist > 2000.0 ? 0.1f : 0.f);
			Body->Actor->Place(FVector(Body->Cm, GroundZ(Manager, Body->Cm)), Body->Yaw, Far > 30.0 ? (float)GthRunCmS : 0.f, Act, Real, Dt);
			continue;
		}
		if (Act.bLie)
		{
			Body->Cm = K.Spot.Cm;
			const FVector2D Front(FRotator(0.f, K.Spot.Yaw, 0.f).Vector());
			Body->Actor->Place(FVector(Body->Cm + Front * (0.5 * Who.HeightCm), GroundZ(Manager, Body->Cm) + 14.0), K.Spot.Yaw, 0.f, Act, Real, Dt);
			continue;
		}
		const FVector2D To = K.Spot.Cm - Body->Cm;
		const double Left = To.Size();
		float Speed = K.Spot.SpeedCmS;
		const double Reach = K.Spot.SpeedCmS > 0.f ? 60.0 : 4.0;      // un danseur suit sa place qui tourne
		if (Left > Reach && Left < 4000.0)
		{
			const double Step = FMath::Min(Left, (GthWalkCmS + K.Spot.SpeedCmS) * Dt);
			Body->Cm += To / Left * Step;
			Body->Yaw = (float)FMath::RadiansToDegrees(FMath::Atan2(To.Y, To.X));
			Speed = (float)GthWalkCmS;
			Act = FTownAct();
		}
		else
		{
			Body->Cm = K.Spot.Cm;
			Body->Yaw = Dt > 0.f ? FMath::FixedTurn(Body->Yaw, K.Spot.Yaw, 240.f * Dt) : K.Spot.Yaw;
			// On regarde celui qui parle.
			if (Who.Pose == (uint8)EGatherPose::Listen || Who.Pose == (uint8)EGatherPose::HandUp) { Act.bLook = true; Act.LookAt = FVector(K.View->CenterCm, GroundZ(Manager, K.View->CenterCm) + 160.0); }
		}
		Body->Actor->GetBody()->SetComponentTickInterval(K.Dist > 2000.0 ? 0.1f : 0.f);
		Body->Actor->Place(FVector(Body->Cm, GroundZ(Manager, Body->Cm)), Body->Yaw, Speed, Act, Real, Dt);
	}

	// 3) Ceux qui s'en vont marchent quelques secondes vers le dehors. Redevenir une silhouette est immediat.
	for (auto It = GatherBodies.CreateIterator(); It; ++It)
	{
		FGatherBody& B = It.Value();
		if (Kept.Contains(It.Key())) { continue; }
		if (B.LeaveAt == 0.0 && !Now.Contains(It.Key()) && !TalkBodies.Contains(It.Key())) { B.LeaveAt = T0 + (B.bRuns ? GthRunS : GthLeaveS); }
		if (B.LeaveAt > T0 && B.bRuns)
		{
			// Le serveur le dit deja a l'abri. Ici, on le voit finir sa course, puis entrer.
			const FVector2D Way = B.Goal - B.Cm;
			const double Far = Way.Size();
			if (Far > 60.0)
			{
				B.Cm += Way / Far * FMath::Min(Far, GthRunCmS * Dt);
				B.Yaw = (float)FMath::RadiansToDegrees(FMath::Atan2(Way.Y, Way.X));
				B.Actor->Place(FVector(B.Cm, GroundZ(Manager, B.Cm)), B.Yaw, (float)GthRunCmS, FTownAct(), Real, Dt);
				continue;
			}
		}
		else if (B.LeaveAt > T0)
		{
			FVector2D Out = (B.Cm - B.Away).GetSafeNormal();
			if (Out.IsNearlyZero()) { Out = FVector2D(1.0, 0.0); }
			B.Cm += Out * GthWalkCmS * Dt;
			B.Yaw = (float)FMath::RadiansToDegrees(FMath::Atan2(Out.Y, Out.X));
			B.Actor->Place(FVector(B.Cm, GroundZ(Manager, B.Cm)), B.Yaw, (float)GthWalkCmS, FTownAct(), Real, Dt);
			continue;
		}
		B.Actor->GetBody()->SetComponentTickInterval(0.f);
		B.Actor->GetBody()->bPauseAnims = false;
		B.Actor->SetEmblem(FString(), nullptr, nullptr);
		GiveBack(B.Actor);
		GatherActors.Remove(It.Key());
		It.RemoveCurrent();
	}
	GatherKnown = MoveTemp(Now);
	if (GatherSince.Num() > 0) { for (auto It = GatherSince.CreateIterator(); It; ++It) { if (!GatherKnown.Contains(It.Key())) { It.RemoveCurrent(); } } }
	GatherStats.People = Kept.Num();
	GatherStats.Simple = Picks.Num() - Kept.Num();

	// 4) Les silhouettes : refaites si quelqu'un change, ou dix fois par seconde s'il y a des danseurs parmi elles.
	const double T1 = FPlatformTime::Seconds();
	if (T0 >= GatherNextCrowd && Fresh == 0 && (CrowdKey != GatherCrowdKey || bMoving))
	{
		GatherCrowdKey = CrowdKey;
		GatherNextCrowd = T0 + 0.1;
		TArray<TArray<FTransform>> Far;
		Far.SetNum(GatherCrowd.Num());
		TArray<FTransform> HeadXfs, Arms;
		for (const FPick& K : Picks)
		{
			if (Kept.Contains(K.Who->Npc) || K.Who->Pose == (uint8)EGatherPose::Body) { continue; }   // un corps n'est jamais une silhouette debout
			const double H = K.Who->HeightCm, Z = GroundZ(Manager, K.Spot.Cm) - (K.Spot.bSit ? 0.24 * H : 0.0);
			const int32 Look = Far.IsValidIndex(K.Who->Cloth) ? K.Who->Cloth : 0;
			const int32 Tint = Look == 0 && Far.IsValidIndex(K.Who->Badge) ? K.Who->Badge : Look;    // de loin, la couleur de son ecole
			Far[Tint].Add(FTransform(FRotator::ZeroRotator, FVector(K.Spot.Cm, Z + 0.42 * H), FVector(0.0021 * H, 0.0021 * H, 0.0084 * H)));
			HeadXfs.Add(FTransform(FRotator::ZeroRotator, FVector(K.Spot.Cm, Z + 0.93 * H), FVector(0.0013 * H)));
			if (K.Who->Pose == (uint8)EGatherPose::HandUp)
			{
				const FVector2D Side = FVector2D(FRotator(0.f, K.Spot.Yaw + 90.f, 0.f).Vector()) * (0.13 * H);
				Arms.Add(FTransform(FRotator::ZeroRotator, FVector(K.Spot.Cm + Side, Z + 1.02 * H), FVector(0.0005 * H, 0.0005 * H, 0.0038 * H)));
			}
		}
		for (int32 k = 0; k < GatherCrowd.Num(); ++k)
		{
			if (GatherCrowd[k]->GetInstanceCount() > 0) { GatherCrowd[k]->ClearInstances(); }
			if (Far[k].Num() > 0) { GatherCrowd[k]->AddInstances(Far[k], false, true); }
		}
		GatherHeads->ClearInstances();
		if (HeadXfs.Num() > 0) { GatherHeads->AddInstances(HeadXfs, false, true); }
		GatherArms->ClearInstances();
		if (Arms.Num() > 0) { GatherArms->AddInstances(Arms, false, true); }
	}

	const double T2 = FPlatformTime::Seconds();
	// 5) Le decor de la scene la plus proche, et les autres : il ne change qu'avec la scene.
	uint32 PropKey = 1;
	for (const FTownGatherView& V : Views) { 
		PropKey = HashCombineFast(PropKey, HashCombineFast((uint32)V.Kind * 16u + (V.bMourn ? 1u : 0u), GetTypeHash(V.CenterCm) + (uint32)V.People.Num() / 20u));
		if (V.Kind == EGatherKind::Danger) { for (const FTownGatherPerson& P : V.People) { if (P.Pose == (uint8)EGatherPose::Covered) { PropKey = HashCombineFast(PropKey, P.Npc); } } }
	}
	if (PropKey != GatherPropKey)
	{
		GatherPropKey = PropKey;
		TArray<FTransform> Xf[8];
		for (const FTownGatherView& V : Views)
		{
			if (V.Kind == EGatherKind::Danger)
			{
				for (const FTownGatherPerson& P : V.People)
				{
					if (P.Pose != (uint8)EGatherPose::Covered) { continue; }
					const FTownGatherSpot S = TownGather::DangerSpot(P);
					const FVector2D At = V.CenterCm + S.Cm;
					Xf[7].Add(FTransform(FRotator(0.f, S.Yaw, 0.f), FVector(At, GroundZ(Manager, At) + 9.0), FVector(P.HeightCm * 0.0112, 0.62, 0.36)));
				}
				continue;
			}
			const double Z = GroundZ(Manager, V.CenterCm);
			TArray<TownGather::FPiece> Pieces;
			TownGather::Pieces(V.Kind, V.bMourn, TownGather::RadiusFor(V.Kind, V.bMourn, V.People.Num()), Pieces);
			for (const TownGather::FPiece& P : Pieces)
			{
				const FVector2D At = V.CenterCm + FVector2D(P.Center);
				const double Ground = FVector2D(P.Center).Size() > 250.0 ? GroundZ(Manager, At) : Z;
				Xf[P.Look].Add(FTransform(FRotator(0.f, P.Yaw, 0.f), FVector(At, Ground + P.Center.Z), P.Size / 100.0));
			}
			for (const FTownGatherPerson& P : V.People)
			{
				const FTownGatherSpot S = TownGather::Spot(V.Kind, V.bMourn, TownGather::SeatOf((EGatherPose)P.Pose), P.Slot, 0.0);
				if (!S.bSit) { continue; }
				const FVector2D At = V.CenterCm + S.Cm;
				const double G = GroundZ(Manager, At), Stool = FMath::Min(45.0, 0.26 * P.HeightCm);
				Xf[4].Add(FTransform(FRotator::ZeroRotator, FVector(At, G + 0.5 * Stool), FVector(0.36, 0.36, Stool / 100.0)));
				if (!S.bTable) { continue; }
				const FVector2D Front = At + FVector2D(FRotator(0.f, S.Yaw, 0.f).Vector()) * 62.0;
				Xf[0].Add(FTransform(FRotator(0.f, S.Yaw, 0.f), FVector(Front, G + 72.0), FVector(0.55, 1.6, 0.05)));
				Xf[0].Add(FTransform(FRotator(0.f, S.Yaw, 0.f), FVector(Front, G + 35.0), FVector(0.10, 1.1, 0.70)));
			}
		}
		for (int32 k = 0; k < 8; ++k) { GatherProps[k]->ClearInstances(); if (Xf[k].Num() > 0) { GatherProps[k]->AddInstances(Xf[k], false, true); } }
	}
	if (GatherBanner && Near)
	{
		const FLinearColor Colors[] = { FLinearColor(0.25f, 0.16f, 0.08f), FLinearColor(0.42f, 0.06f, 0.04f), FLinearColor(0.05f, 0.09f, 0.36f), FLinearColor(0.03f, 0.27f, 0.29f) };
		GatherBanner->SetVectorParameterValue(TEXT("Color"), Colors[Near->Power < UE_ARRAY_COUNT(Colors) ? Near->Power : 0]);
	}
	const bool bFire = Near && Near->Kind == EGatherKind::Feast && !Near->bMourn;
	if (GatherFire->IsVisible() != bFire) { GatherFire->SetVisibility(bFire); }
	if (bFire)
	{
		GatherFire->SetWorldLocation(FVector(Near->CenterCm, GroundZ(Manager, Near->CenterCm) + 170.0));
		GatherFire->SetIntensity(9000.f + 1800.f * (float)FMath::Sin(T0 * 9.0) + 900.f * (float)FMath::Sin(T0 * 23.0));   // il vacille
	}
	const double T3 = FPlatformTime::Seconds(), Ms = (T3 - T0) * 1000.0;
	GatherStats.BodiesMs = FMath::Max(GatherStats.BodiesMs, (T1 - T0) * 1000.0);
	GatherStats.CrowdMs = FMath::Max(GatherStats.CrowdMs, (T2 - T1) * 1000.0);
	GatherStats.PropsMs = FMath::Max(GatherStats.PropsMs, (T3 - T2) * 1000.0);
	GatherStats.AvgMs = GatherStats.AvgMs <= 0.0 ? Ms : FMath::Lerp(GatherStats.AvgMs, Ms, 0.02);
	if (Ms > GatherStats.WorstMs) { GatherStats.WorstMs = Ms; GatherStats.WorstFresh = Fresh; GatherStats.WorstChanged = Changed; GatherStats.OneMs = OneMs; }
}

FString ATownCrowdActor::DescribeGather() const
{
	const FGatherStats& S = GatherStats;
	return FString::Printf(TEXT("RASSEMBLEMENTS | %d scenes visibles ; %d personnages, %d silhouettes, %d mains levees dessinees ; %.3f ms en moyenne, %.3f ms au pire (%d arrivees, la plus longue %.2f, %d changes ; personnages %.2f, silhouettes %.2f, decor %.2f)"), S.Scenes, S.People, S.Simple, S.Hands, S.AvgMs, S.WorstMs, S.WorstFresh, S.OneMs, S.WorstChanged, S.BodiesMs, S.CrowdMs, S.PropsMs);
}
