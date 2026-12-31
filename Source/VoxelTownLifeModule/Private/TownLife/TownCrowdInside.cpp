#include "TownLife/TownCrowd.h"

#include "ChunckManager.h"
#include "Settlement/SettlementTypes.h"
#include "Sim/SimFight.h"
#include "Sim/SimTalkView.h"
#include "TownLife/TownCharacterSet.h"
#include "TownLife/TownGather.h"
#include "TownLife/TownInterior.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInstanceDynamic.h"

// =====================================================================
//  PNJ, phase 9D : les gens dans les batiments, et le batiment du prevot.
//
//  Le serveur dit QUI est dedans et dans quelle posture (moins de 60 m) ; les places viennent du plan, les memes partout.
//  Ordre : le batiment ou se trouve le joueur, puis les autres du plus proche au plus lointain, s'ils se VOIENT (un rayon par
//  image, et une seconde de memoire). Les 40 premiers sont des personnages ; au-dela, des silhouettes.
// =====================================================================
namespace
{
	// Noms prefixes "Ins" : uniques dans le build unity.
	constexpr double InsSeenS = 1.0;          // vu il y a moins d'une seconde : toujours affiche
	constexpr double InsFarCm = 1500.0;       // au-dela : animation 10 fois par seconde
	constexpr double InsStoolCm = 45.0;

	void InsAct(EInsidePosture P, FTownAct& Act)
	{
		switch (P)
		{
		case EInsidePosture::Sleep:
		case EInsidePosture::SickBed:
		case EInsidePosture::Covered:    Act.bLie = true; break;
		case EInsidePosture::Sit:        Act.bSit = true; break;
		case EInsidePosture::Eat:        Act.bSit = true; Act.Gesture = ETownGesture::Eat; break;
		case EInsidePosture::Drink:      Act.bSit = true; Act.bMug = true; break;
		case EInsidePosture::Work:       Act.Gesture = ETownGesture::Craft; break;
		case EInsidePosture::Care:       Act.Gesture = ETownGesture::Nurse; break;
		case EInsidePosture::Held:       Act.bSit = true; Act.Gesture = ETownGesture::Slump; break;
		case EInsidePosture::Questioned: Act.bSit = true; Act.Gesture = ETownGesture::Slump; break;
		case EInsidePosture::Questioner: Act.Gesture = ETownGesture::Speak; break;
		case EInsidePosture::Pillory:    Act.Gesture = ETownGesture::Pilloried; break;
		case EInsidePosture::Watch:      Act.Gesture = ETownGesture::Listen; break;
		case EInsidePosture::PrayKi:     Act.Gesture = ETownGesture::PrayKi; break;
		case EInsidePosture::PrayMana:   Act.Gesture = ETownGesture::PrayMana; break;
		case EInsidePosture::PrayFruit:  Act.Gesture = ETownGesture::PrayFruit; break;
		default: break;
		}
	}
}

void ATownCrowdActor::EnsureFurniture()
{
	if (Furniture.Num() > 0 || !PropLook.Cube) { return; }
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	UMaterialInstanceDynamic* Stone = Base ? UMaterialInstanceDynamic::Create(Base, this) : nullptr;
	if (Stone) { Stone->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.16f, 0.155f, 0.145f)); }
	UMaterialInterface* Looks[4] = { PropLook.Wood, PropLook.Metal, PropLook.Straw, Stone };
	// 0 a 3 : cubes en bois, fer, paille, pierre ; 4 : cylindres en bois ; 5 : drap ; 6 : silhouettes.
	for (int32 k = 0; k < 7; ++k)
	{
		UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this, *FString::Printf(TEXT("Meubles_%d"), k));
		C->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);      // [D] ils ne bloquent rien
		C->SetGenerateOverlapEvents(false);
		C->SetCanEverAffectNavigation(false);
		C->SetStaticMesh(k == 4 || k == 6 ? PropLook.Cylinder : PropLook.Cube);
		C->SetMaterial(0, k < 4 ? Looks[k] : k == 4 ? PropLook.Wood : PropLook.Cloth);
		C->SetupAttachment(RootComponent);
		C->RegisterComponent();
		Furniture.Add(C);
	}
}

void ATownCrowdActor::ReleaseInside()
{
	for (TPair<uint32, TObjectPtr<ATownResidentActor>>& P : InsideBodies) { if (P.Value) { P.Value->GetBody()->SetComponentTickInterval(0.f); P.Value->SetWounds(0); GiveBack(P.Value); } }
	InsideBodies.Reset();
	InsideHeads.Reset();
	for (UInstancedStaticMeshComponent* C : Furniture) { if (C) { C->ClearInstances(); } }
	FurnitureKey = 0;
}

void ATownCrowdActor::ShowWound(uint32 Npc, uint8 Part, uint8 Severity, uint8 Weapon)
{
	if (Part > 3) { return; }
	uint8& W = ShownWounds.FindOrAdd(Npc);
	W = (uint8)((W & ~(3 << (2 * Part))) | ((Severity & 3) << (2 * Part)));
	if (TObjectPtr<ATownResidentActor>* A = InsideBodies.Find(Npc)) { if (*A) { (*A)->SetWounds(W); } }
}

void ATownCrowdActor::UpdateInside(const TArray<FTownRoomView>& Rooms, TFunctionRef<const FTownRoom*(int32)> RoomOf, const TownPrison::FSite& Prison, const TArray<FSimTalkView>& Talks,
	const AChunckManager& Manager, double GameSeconds, double TimeScale, const TArray<FVector>& ViewersCm)
{
	const double T0 = FPlatformTime::Seconds();
	const float Dt = InsideLastReal > 0.0 ? (float)FMath::Clamp(T0 - InsideLastReal, 0.0, 0.25) : 0.f;
	InsideLastReal = T0;
	if (!Characters || ViewersCm.Num() == 0 || Rooms.Num() == 0)
	{
		if (InsideBodies.Num() > 0 || FurnitureKey != 0) { ReleaseInside(); }
		InsideStats = FInsideStats();
		return;
	}
	EnsureFurniture();
	const EHardScenes Level = TownInterior::GetHardScenes();
	const FVector Eye = ViewersCm[0];
	const FTransform PrisonXf(FRotator(0.f, Prison.Yaw, 0.f), Prison.bFound ? FVector(Prison.Cm.X, Prison.Cm.Y, GroundZ(Manager, FVector2D(Prison.Cm))) : FVector::ZeroVector);

	// 1) Les pieces : la mienne, puis les proches.
	struct FPick { const FTownRoomView* View; const FTownRoom* Room; double Dist; bool bMine; };
	TArray<FPick> Picks;
	for (const FTownRoomView& V : Rooms)
	{
		FPick P{ &V, nullptr, 0.0, false };
		if (V.Kind == 1)
		{
			if (!Prison.bFound) { continue; }
			P.Dist = FVector::Dist(PrisonXf.GetLocation(), Eye);
		}
		else
		{
			P.Room = RoomOf(V.BuildingId);
			if (!P.Room || P.Room->Spots.Num() == 0) { continue; }
			P.bMine = P.Room->BoxCm.IsInsideOrOn(Eye);
			P.Dist = P.bMine ? 0.0 : FMath::Sqrt(P.Room->BoxCm.ComputeSquaredDistanceToPoint(Eye));
		}
		if (P.Dist <= TownInterior::ShowCm) { Picks.Add(P); }
	}
	Picks.StableSort([](const FPick& A, const FPick& B) { return A.bMine != B.bMine ? A.bMine : A.Dist < B.Dist; });

	// 2) Se voient-ils ? Un seul batiment verifie par image, chacun son tour.
	if (Picks.Num() > 0)
	{
		const FPick& P = Picks[(int32)(InsideTurn++ % (uint32)Picks.Num())];
		if (P.Room && !P.bMine)
		{
			FCollisionObjectQueryParams Objects(ECC_WorldStatic);
			Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
			const FCollisionQueryParams Params(SCENE_QUERY_STAT(TownInside), false);
			const int32 N = FMath::Min(P.View->People.Num(), P.Room->Spots.Num());
			for (int32 k = 0; k < FMath::Min(3, N); ++k)
			{
				const FVector Head = P.Room->Spots[(int32)((InsideTurn + k) % (uint32)N)].Cm + FVector(0.0, 0.0, 110.0);
				if (!GetWorld()->LineTraceTestByObjectType(Eye, Head, Objects, Params)) { InsideSeen.Add(P.View->BuildingId, T0 + InsSeenS); break; }
			}
		}
	}

	// 3) Les gens et leurs meubles.
	TSet<uint32> Kept;
	TArray<FTransform> Xf[7];
	auto Put = [&Xf](int32 Which, const FVector& Center, float Yaw, const FVector& Size) { Xf[Which].Add(FTransform(FRotator(0.f, Yaw, 0.f), Center, Size / 100.0)); };
	uint32 Key = (uint32)Level + 1;
	InsideHeads.Reset();
	int32 Simple = 0, Hidden = 0, RoomsShown = 0;
	for (const FPick& P : Picks)
	{
		const double* Seen = InsideSeen.Find(P.View->BuildingId);
		if (P.Room && !P.bMine && (!Seen || *Seen < T0)) { continue; }
		++RoomsShown;
		int32 Ranks[(int32)EInsidePosture::Count] = {};
		bool bQuestion = false;
		for (int32 i = 0; i < P.View->People.Num(); ++i)
		{
			const FSimInsideView& Who = P.View->People[i];
			EInsidePosture Posture = (EInsidePosture)FMath::Min<uint8>(Who.Posture, (uint8)EInsidePosture::Count - 1);
			if (Who.Npc == 0) { continue; }                         // montre en corps voxel (TownLife.VoxelWounds)
			bQuestion |= Posture == EInsidePosture::Questioned;
			if (!TownInterior::IsShown(Posture, Level)) { ++Hidden; continue; }
			FTownSpot Spot;
			if (P.Room)
			{
				if (!P.Room->Spots.IsValidIndex(i)) { ++Hidden; continue; }     // pas de place : il reste cache
				Spot = P.Room->Spots[i];
			}
			else
			{
				Spot = TownPrison::Anchor(Posture, Ranks[(int32)Posture]++);
				Spot.Cm = PrisonXf.TransformPosition(Spot.Cm);
				if (Posture == EInsidePosture::Watch) { Spot.Cm.Z = GroundZ(Manager, FVector2D(Spot.Cm)); }
				Spot.Yaw += Prison.Yaw;
				Spot.LieYaw += Prison.Yaw;
			}
			FTownAct Act;
			InsAct(Posture, Act);
			if (Act.bLie && !Spot.bCanLie) { Act.bLie = false; Act.bSit = true; }
			// Une conversation : ils se levent pas, mais ils se regardent.
			for (const FSimTalkView& T : Talks)
			{
				const int32 Me = T.Who[0].Npc == Who.Npc ? 0 : T.Who[1].Npc == Who.Npc ? 1 : INDEX_NONE;
				if (Me == INDEX_NONE || T.Who[Me].In.Num() != 1 || GameSeconds < (double)T.Meet || GameSeconds > (double)T.End) { continue; }
				const int32 Line = TalkView::LineAt(T, GameSeconds);
				Act.bLie = false;
				Act.Gesture = Line != INDEX_NONE && ((T.SpokenByB >> Line) & 1) == Me ? ETownGesture::Speak : ETownGesture::Listen;
				if (T.Who[1 - Me].In.Num() == 1) { Act.bLook = true; Act.LookAt = FVector(T.Who[1 - Me].In[0], Spot.Cm.Z + (Act.bSit ? 110.0 : 155.0)); }
				InsideHeads.Add(Who.Npc, Spot.Cm + FVector(0.0, 0.0, Act.bSit ? Who.HeightCm * 0.72 : (double)Who.HeightCm));
			}
			// Les meubles suivent la posture ; ils ne changent que si quelqu'un change.
			const float Yaw = Act.bLie ? Spot.LieYaw : Spot.Yaw;
			const FVector Front = FRotator(0.f, Yaw, 0.f).Vector();
			const double Stool = FMath::Min(InsStoolCm, 0.26 * Who.HeightCm);      // un petit a un tabouret a sa taille
			if (P.Room)
			{
				if (Act.bLie) { Put(2, Spot.Cm + FVector(0.0, 0.0, 6.0), Yaw, FVector(190.0, 75.0, 12.0)); }
				else if (Act.bSit)
				{
					Put(4, Spot.Cm + FVector(0.0, 0.0, 0.5 * Stool), Yaw, FVector(36.0, 36.0, Stool));
					if (Posture == EInsidePosture::Eat || Posture == EInsidePosture::Drink) { Put(0, Spot.Cm + Front * 62.0 + FVector(0.0, 0.0, 72.0), Yaw, FVector(50.0, 80.0, 5.0)); Put(0, Spot.Cm + Front * 62.0 + FVector(0.0, 0.0, 35.0), Yaw, FVector(10.0, 10.0, 70.0)); }
				}
				else if (Posture == EInsidePosture::Work) { Put(0, Spot.Cm + Front * 55.0 + FVector(0.0, 0.0, 42.0), Yaw, FVector(45.0, 90.0, 84.0)); }
			}
			else if (Act.bSit) { Put(4, Spot.Cm + FVector(0.0, 0.0, 0.5 * Stool), Yaw, FVector(36.0, 36.0, Stool)); }
			if (Posture == EInsidePosture::Covered) { Put(5, Spot.Cm + FVector(0.0, 0.0, 16.0), Yaw, FVector(195.0, 70.0, 32.0)); Key = HashCombineFast(Key, Who.Npc); continue; }   // un drap : on ne voit pas le corps
			Key = HashCombineFast(Key, HashCombineFast(Who.Npc, (uint32)i * 8u + (Act.bLie ? 1u : Act.bSit ? 2u : 0u) + (uint32)Posture * 1024u));

			const FVector2D Cm(Spot.Cm);
			if (Kept.Num() >= TownInterior::MaxPeople)
			{
				Put(6, Spot.Cm + FVector(0.0, 0.0, Act.bLie ? 25.0 : 0.35 * Who.HeightCm), Yaw, FVector(38.0, 38.0, Act.bLie ? 40.0 : 0.7 * Who.HeightCm));
				++Simple;
				continue;
			}
			if (TalkBodies.Contains(Who.Npc) || SimBodies.Contains(Who.Npc)) { continue; }     // deja dessine dehors
			TObjectPtr<ATownResidentActor>& Actor = InsideBodies.FindOrAdd(Who.Npc);
			if (!Actor)
			{
				Actor = TakeActor(Who.Sex == (uint8)ENpcSex::Female);
				if (!Actor) { InsideBodies.Remove(Who.Npc); continue; }
				Actor->Assign(INDEX_NONE, Who.Look, (float)Who.HeightCm, ClothFor(ETownTrade::Peasant), Characters->ClothSlot);
			}
			Kept.Add(Who.Npc);
			for (int32 Part = 0; Part < 4; ++Part)
			{
				const uint8 S = InteriorView::WoundAt(Who.Wounds, Part);
				const uint8* Now = ShownWounds.Find(Who.Npc);
				if (((Now ? *Now : 0) >> (2 * Part) & 3) != S) { ShowWound(Who.Npc, (uint8)Part, S, 0); }
			}
			if (const uint8* W = ShownWounds.Find(Who.Npc)) { Actor->SetWounds(*W); }
			Actor->GetBody()->SetComponentTickInterval(P.Dist > InsFarCm ? 0.1f : 0.f);
			FVector Feet = Spot.Cm;
			if (Act.bLie) { Feet += Front * (0.5 * Who.HeightCm) + FVector(0.0, 0.0, 24.0); }   // les pieds au bout de la paillasse
			Actor->Place(Feet, Yaw, 0.f, Act, GameSeconds / FMath::Max(TimeScale, 1.0), Dt);
		}
		if (P.Room)
		{
			// Un coffre et un tonneau aux deux dernieres places, si personne ne les prend.
			for (int32 k = 0; k < 2; ++k)
			{
				const int32 At = P.Room->Spots.Num() - 1 - k;
				if (At < 4 || At < P.View->People.Num() || P.View->Decor > 0) { continue; }
				const FTownSpot& S = P.Room->Spots[At];
				if (k == 0) { Put(4, S.Cm + FVector(0.0, 0.0, 45.0), 0.f, FVector(60.0, 60.0, 90.0)); }
				else { Put(0, S.Cm + FVector(0.0, 0.0, 25.0), S.Yaw + 90.f, FVector(95.0, 48.0, 50.0)); }
			}
			// Le lieu sacre : des objets de sa religion, aux places que personne ne prend (les dernieres d'abord).
			for (int32 k = 0; P.View->Decor > 0 && k < 6; ++k)
			{
				const int32 At = P.Room->Spots.Num() - 1 - k;
				if (At < P.View->People.Num() || At < 0) { break; }
				const FTownSpot& S = P.Room->Spots[At];
				TArray<TownGather::FPiece> Pieces;
				TownGather::ChurchPieces((EPowerSource)P.View->Decor, k, Pieces);
				const FRotator Turn(0.f, S.Yaw, 0.f);
				static const int32 Slot[7] = { 0, 1, 2, 3, 4, 5, 1 };       // la flamme d'une lampe : du metal clair
				for (const TownGather::FPiece& B : Pieces) { Put(Slot[FMath::Min<int32>(B.Look, 6)], S.Cm + Turn.RotateVector(B.Center), S.Yaw + B.Yaw, B.Size); }
				Key = HashCombineFast(Key, (uint32)At + 500u * P.View->Decor);
			}
			Key = HashCombineFast(Key, (uint32)P.View->BuildingId);
		}
		else
		{
			TArray<TownPrison::FPiece> Pieces;
			TownPrison::Pieces(bQuestion && Level != EHardScenes::Shown, Pieces);
			for (const TownPrison::FPiece& B : Pieces) { Put(B.Look, PrisonXf.TransformPosition(B.Center), Prison.Yaw, B.Size); }
			Key = HashCombineFast(Key, bQuestion ? 77u : 78u);
		}
	}
	for (auto It = InsideBodies.CreateIterator(); It; ++It)
	{
		if (Kept.Contains(It.Key())) { continue; }
		if (It.Value()) { It.Value()->GetBody()->SetComponentTickInterval(0.f); It.Value()->SetWounds(0); GiveBack(It.Value()); }
		ShownWounds.Remove(It.Key());
		It.RemoveCurrent();
	}
	if (Key != FurnitureKey)
	{
		FurnitureKey = Key;
		for (int32 k = 0; k < Furniture.Num(); ++k)
		{
			Furniture[k]->ClearInstances();
			if (Xf[k].Num() > 0) { Furniture[k]->AddInstances(Xf[k], false, true); }
		}
	}
	const double Ms = (FPlatformTime::Seconds() - T0) * 1000.0;
	InsideStats.Rooms = RoomsShown;
	InsideStats.Known = Rooms.Num();
	InsideStats.People = Kept.Num();
	InsideStats.Simple = Simple;
	InsideStats.Hidden = Hidden;
	InsideStats.AvgMs = InsideStats.AvgMs <= 0.0 ? Ms : FMath::Lerp(InsideStats.AvgMs, Ms, 0.02);
	InsideStats.WorstMs = FMath::Max(InsideStats.WorstMs, Ms);
}

FString ATownCrowdActor::DescribeInside() const
{
	const FInsideStats& S = InsideStats;
	return FString::Printf(TEXT("INTERIEURS | %d batiments recus, %d visibles ; %d personnages, %d silhouettes, %d caches ; %.3f ms en moyenne, %.3f ms au pire"), S.Known, S.Rooms, S.People, S.Simple, S.Hidden, S.AvgMs, S.WorstMs);
}
