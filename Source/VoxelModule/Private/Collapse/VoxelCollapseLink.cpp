#include "Collapse/VoxelCollapseLink.h"
#include "Collapse/VoxelCollapseSubsystem.h"
#include "ChunckManager.h"
#include "GameFramework/PlayerController.h"
#include "Serialization/MemoryWriter.h"

UVoxelCollapseLink::UVoxelCollapseLink()
{
	PrimaryComponentTick.bCanEverTick = true;
	SetIsReplicatedByDefault(true);
}

void UVoxelCollapseLink::BeginPlay()
{
	Super::BeginPlay();
	const APlayerController* PC = Cast<APlayerController>(GetOwner());
	UVoxelCollapseSubsystem* S = UVoxelCollapseSubsystem::Get(this);
	if (!S || !PC || !PC->IsLocalController() || PC->HasAuthority()) { return; }
	S->AskServer = [Weak = TWeakObjectPtr<UVoxelCollapseLink>(this)](int32 Seq) { if (Weak.IsValid()) { Weak->ServerAskPatch(Seq); } };
}

void UVoxelCollapseLink::ServerAskPatch_Implementation(int32 Seq)
{
	UVoxelCollapseSubsystem* S = UVoxelCollapseSubsystem::Get(this);
	AChunckManager* M = S ? S->Manager() : nullptr;
	if (!M || !M->BrushIndex.IsValid() || Budget <= 0 || Sending.Num() >= 8) { return; }   // un client ne peut pas faire travailler le serveur sans fin
	for (int32 i = M->BrushIndex->Num() - 1; i >= 0; --i)
	{
		const FVoxelBrushOp& Op = M->BrushIndex->GetOp(i);
		if (Op.Seq != Seq) { continue; }
		if (Op.Type != EVoxelBrushType::Patch || !Op.Patch.IsValid()) { return; }
		--Budget;
		FSending& Out = Sending.AddDefaulted_GetRef();
		Out.Seq = Seq;
		FVoxelPatch Copy = *Op.Patch;
		FMemoryWriter W(Out.Bytes);
		Copy.Serialize(W);
		return;
	}
}

void UVoxelCollapseLink::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!GetOwner() || !GetOwner()->HasAuthority()) { return; }
	const double Now = FPlatformTime::Seconds();
	if (Now - LastGain >= 1.0) { LastGain = Now; Budget = FMath::Min(64, Budget + 1); }
	if (Sending.Num() == 0) { return; }
	FSending& Out = Sending[0];
	const int32 Parts = FMath::DivideAndRoundUp(Out.Bytes.Num(), PartBytes), At = Out.Next * PartBytes;
	ClientPatchPart(Out.Seq, Out.Next, Parts, TArray<uint8>(Out.Bytes.GetData() + At, FMath::Min(PartBytes, Out.Bytes.Num() - At)));
	if (++Out.Next >= Parts) { Sending.RemoveAt(0); }
}

void UVoxelCollapseLink::ClientPatchPart_Implementation(int32 Seq, int32 Part, int32 Parts, const TArray<uint8>& Bytes)
{
	if (Part == 0) { Getting = Seq; Got = 0; Buffer.Reset(); }
	if (Seq != Getting || Part != Got) { return; }
	Buffer.Append(Bytes);
	if (++Got < Parts) { return; }
	if (UVoxelCollapseSubsystem* S = UVoxelCollapseSubsystem::Get(this)) { S->ReceivePatch(Seq, Buffer); }
	Getting = -1;
	Buffer.Empty();
}
