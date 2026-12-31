#include "CollapseScene.h"
#include "ChunckManager.h"
#include "Collapse/CollapseResolve.h"
#include "Components/BoxComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "RealtimeMeshComponent.h"
#include "RealtimeMeshSimple.h"
#include "UObject/ConstructorHelpers.h"

ACollapseSceneActor::ACollapseSceneActor()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	static ConstructorHelpers::FObjectFinderOptional<UParticleSystem> SmokeFinder(TEXT("/Game/StarterContent/Particles/P_Smoke.P_Smoke"));
	Smoke = SmokeFinder.Get();
}

void ACollapseSceneActor::EndPlay(const EEndPlayReason::Type Reason)
{
	for (FCollapseBlock& B : Blocks) { B.Task.Wait(); }
	Super::EndPlay(Reason);
}

int32 ACollapseSceneActor::NumMoving() const
{
	int32 N = 0;
	for (const FCollapseBlock& B : Blocks) { N += B.bBusy; }
	return N;
}

bool ACollapseSceneActor::IsNear(const FVector& At) const
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PC = It->Get();
		if (!PC || !PC->IsLocalController()) { continue; }
		FVector Eye;
		FRotator Look;
		PC->GetPlayerViewPoint(Eye, Look);
		if (FVector::DistSquared(Eye, At) < SeeCm * SeeCm) { return true; }
	}
	return false;
}

FCollapseBlock* ACollapseSceneActor::Free()
{
	for (FCollapseBlock& B : Blocks) { if (!B.bBusy) { return &B; } }
	if (Blocks.Num() == 0) { Blocks.Reserve(MaxBlocks); }     // jamais deplaces : un calcul en cours ne pointe que sur son propre resultat
	return Blocks.Num() < MaxBlocks ? &Blocks.AddDefaulted_GetRef() : nullptr;
}

void ACollapseSceneActor::Dust(const FVector& At, double SizeCm)
{
	if (!Smoke) { return; }
	const double Now = GetWorld()->GetTimeSeconds();
	int32 Slot = INDEX_NONE;
	for (int32 i = 0; i < Dusts.Num() && Slot == INDEX_NONE; ++i) { if (Now >= DustEnds[i] + 3.0) { Slot = i; } }
	if (Slot == INDEX_NONE)
	{
		if (Dusts.Num() >= MaxDust) { return; }
		UParticleSystemComponent* P = NewObject<UParticleSystemComponent>(this);
		P->bAutoDestroy = false;
		P->SetTemplate(Smoke);
		P->SetupAttachment(RootComponent);
		P->RegisterComponent();
		Slot = Dusts.Add(P);
		DustEnds.Add(0.0);
	}
	Dusts[Slot]->SetWorldLocation(At);
	Dusts[Slot]->SetWorldScale3D(FVector(FMath::Clamp(SizeCm / 150.0, 1.5, 10.0)));
	Dusts[Slot]->ActivateSystem(true);
	DustEnds[Slot] = Now + 2.0;
}

void ACollapseSceneActor::Crack(const FCollapsePart& Part, AChunckManager& Manager)
{
	for (const FCollapsePiece& P : Part.Pieces)
	{
		const FVector At = FVector(P.Min + P.Max) * 0.5 * Manager.VoxelSize;
		if (IsNear(At)) { Dust(FVector(At.X, At.Y, P.Min.Z * (double)Manager.VoxelSize), 200.0); }
	}
}

void ACollapseSceneActor::Show(const FCollapsePart& Part, AChunckManager& Manager)
{
	const double Vox = Manager.VoxelSize;
	for (int32 i = 0; i < Part.Pieces.Num(); ++i)
	{
		const FCollapsePiece& P = Part.Pieces[i];
		const FVector Lo = FVector(P.Min) * Vox, Hi = FVector(P.Max + FIntVector(1)) * Vox, Mid = (Lo + Hi) * 0.5;
		const double Size = (Hi - Lo).GetMax();
		if (!IsNear(Mid)) { ++Direct; continue; }
		FCollapseBlock* B = P.Shape.Num() > 0 ? Free() : nullptr;
		if (!B) { ++Direct; Dust(Mid, Size); continue; }                 // trop de morceaux : les gravats, sous la poussiere
		++Shown;
		if (!B->Mesh)
		{
			B->Mesh = NewObject<URealtimeMeshComponent>(this);
			B->Mesh->SetMobility(EComponentMobility::Movable);
			B->Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			B->Mesh->bVisibleInRayTracing = false;
			B->Mesh->SetCanEverAffectNavigation(false);
			B->Mesh->SetupAttachment(RootComponent);
			B->Mesh->RegisterComponent();
			if (URealtimeMeshSimple* M = B->Mesh->InitializeRealtimeMesh<URealtimeMeshSimple>()) { M->SetupMaterialSlot(0, TEXT("Piece"), Manager.VoxelMaterial); }
			B->Box = NewObject<UBoxComponent>(this);
			B->Box->SetMobility(EComponentMobility::Movable);
			B->Box->SetupAttachment(RootComponent);
			B->Box->SetCollisionProfileName(TEXT("BlockAllDynamic"));
			B->Box->SetCanEverAffectNavigation(false);
			B->Box->RegisterComponent();
		}
		B->bBusy = true;
		B->Start = Lo;
		B->Half = (Hi - Lo) * 0.5;
		B->Drop = FMath::Clamp(P.DropVox * Vox + FMath::Min(B->Half.Z * 0.8, 400.0), 50.0, 40000.0);   // il s'enfonce dans ses propres gravats
		B->Born = GetWorld()->GetTimeSeconds();
		const uint32 H = HashCombineFast((uint32)Part.Ticket.ToSeq * 31u + (uint32)i, (uint32)Part.Ticket.Part);
		B->Tilt = FRotator((int32)(H % 21) - 10, 0, (int32)((H >> 8) % 21) - 10);
		B->Mesh->SetVisibility(false);
		B->Mesh->SetWorldLocationAndRotation(Lo, FRotator::ZeroRotator);
		B->Box->SetBoxExtent(B->Half * 0.8);
		B->Box->SetWorldLocation(Mid);
		B->Box->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Dust(FVector(Mid.X, Mid.Y, Lo.Z), Size);

		TSharedPtr<FChunckMeshData, ESPMode::ThreadSafe> Out = MakeShared<FChunckMeshData, ESPMode::ThreadSafe>();
		B->Ready = Out;
		B->Task = UE::Tasks::Launch(TEXT("Voxel.Collapse.Piece"), [Out, Shape = P.Shape, S = P.ShapeSize, Cell = P.ShapeVox, Vox]
		{
			TArray<FVoxelDataStructure> Pad;
			Pad.SetNumZeroed((S.X + 2) * (S.Y + 2) * (S.Z + 2));
			for (int32 z = 0; z < S.Z; ++z) { for (int32 y = 0; y < S.Y; ++y) { for (int32 x = 0; x < S.X; ++x) { Pad[(x + 1) + (S.X + 2) * ((y + 1) + (S.Y + 2) * (z + 1))].Material.Id = Shape[x + S.X * (y + S.Y * z)]; } } }
			AChunckManager::GenerateGreedyMeshVolume(*Out, Pad, TArray<uint8>(), S.X, S.Y, S.Z, (float)(Cell * Vox));
		});
	}
}

void ACollapseSceneActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	TRACE_CPUPROFILER_EVENT_SCOPE(Voxel_Collapse_Scene);
	const double T0 = FPlatformTime::Seconds(), Now = GetWorld()->GetTimeSeconds();
	for (FCollapseBlock& B : Blocks)
	{
		if (!B.bBusy) { continue; }
		if (B.Ready.IsValid() && B.Task.IsCompleted() && (FPlatformTime::Seconds() - T0) * 1000.0 < 1.0)
		{
			URealtimeMeshSimple* M = Cast<URealtimeMeshSimple>(B.Mesh->GetRealtimeMesh());
			if (M && !B.Ready->bIsEmpty)
			{
				static const FRealtimeMeshSectionGroupKey Key = FRealtimeMeshSectionGroupKey::Create(0, FName(TEXT("Piece")));
				if (B.bHasGroup) { M->UpdateSectionGroup(Key, MoveTemp(B.Ready->Streams)); }
				else { M->CreateSectionGroup(Key, MoveTemp(B.Ready->Streams)); B.bHasGroup = true; }
				B.Mesh->SetVisibility(true);
			}
			B.Ready.Reset();
		}
		const double T = Now - B.Born, Fell = 490.0 * T * T;             // chute libre
		const double Share = FMath::Clamp(Fell / FMath::Max(1.0, B.Drop), 0.0, 1.0);
		const FQuat Q = FQuat::Slerp(FQuat::Identity, B.Tilt.Quaternion(), Share);
		const FVector Mid = B.Start + B.Half - FVector(0, 0, FMath::Min(Fell, B.Drop));
		B.Mesh->SetWorldLocationAndRotation(Mid - Q.RotateVector(B.Half), Q);
		B.Box->SetWorldLocationAndRotation(Mid, Q);
		if (Share < 1.0) { continue; }
		// Arrive : les vrais gravats sont deja la, sous la poussiere.
		Dust(FVector(Mid.X, Mid.Y, Mid.Z - B.Half.Z * 0.5), B.Half.GetMax() * 2.0);
		B.Mesh->SetVisibility(false);
		B.Box->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		B.bBusy = false;
		B.Ready.Reset();
	}
	for (int32 i = 0; i < Dusts.Num(); ++i) { if (Now >= DustEnds[i] && Dusts[i]->IsActive()) { Dusts[i]->DeactivateSystem(); } }
	WorstMs = FMath::Max(WorstMs, (FPlatformTime::Seconds() - T0) * 1000.0);
}
