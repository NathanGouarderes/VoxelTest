#include "Components/UVoxelBodyComponent.h"
#include "UVoxelBodyAsset.h"
#include "AnimationRuntime.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Animation/Skeleton.h"
#include "DebugMacro.h"
#include "Net/UnrealNetwork.h"


DEFINE_LOG_CATEGORY_STATIC(LogVoxelBody, Log, All);

namespace
{
	// Boite a parcourir = boite de la capsule (A,B en cellules, rayon R en cellules) ∩ boite de l'os.
	// Partagee par la decision ET l'application : meme formule, memes entrees -> meme reponse.
	bool ComputeSlotBox(const FVector& A, const FVector& B, double R,
		const FIntVector& SlotLo, const FIntVector& SlotHi, FIntVector& OutLo, FIntVector& OutHi)
	{
		OutLo.X = FMath::Max(FMath::FloorToInt32(FMath::Min(A.X, B.X) - R), SlotLo.X);
		OutHi.X = FMath::Min(FMath::CeilToInt32(FMath::Max(A.X, B.X) + R), SlotHi.X);
		OutLo.Y = FMath::Max(FMath::FloorToInt32(FMath::Min(A.Y, B.Y) - R), SlotLo.Y);
		OutHi.Y = FMath::Min(FMath::CeilToInt32(FMath::Max(A.Y, B.Y) + R), SlotHi.Y);
		OutLo.Z = FMath::Max(FMath::FloorToInt32(FMath::Min(A.Z, B.Z) - R), SlotLo.Z);
		OutHi.Z = FMath::Min(FMath::CeilToInt32(FMath::Max(A.Z, B.Z) + R), SlotHi.Z);
		return OutLo.X <= OutHi.X && OutLo.Y <= OutHi.Y && OutLo.Z <= OutHi.Z;   // vide = la capsule ne recoupe pas l'os
	}
}

UVoxelBodyComponent::UVoxelBodyComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
	SetIsReplicatedByDefault(true);
	VoxelBodyJournalEdit.TargetVoxelBody = this;
	NathanDebug(TEXT("UVoxelBodyComponent"));
}

bool UVoxelBodyComponent::SetBody(UVoxelBodyAsset* NewBody)
{
	if (Body == NewBody)
	{
		return true;   // rien à faire : appeler deux fois = appeler une fois
	}
	if (HasBegunPlay())
	{
		// BeginPlay a déjà tout lu (os, grille, ISM). Changer Body maintenant laisserait
		// des données qui ne correspondent plus à l'asset : on refuse, bruyamment.
		UE_LOG(LogVoxelBody, Error, TEXT("%s : SetBody(%s) refusé, BeginPlay a déjà eu lieu (Body actuel : %s)"),
			*GetNameSafe(GetOwner()), *GetNameSafe(NewBody), *GetNameSafe(Body));
		return false;
	}
	Body = NewBody;
	return true;
}

void UVoxelBodyComponent::BeginPlay()
{
	Super::BeginPlay();

	if (!Body)
	{
		UE_LOG(LogTemp, Error, TEXT("UVoxelBodyComponent::BeginPlay() --> !Body"));
		return;
	}

	// 1) DONNÉES (client ET serveur)
	Target = ResolveSkeletalTarget();
	if (!Target)
	{
		UE_LOG(LogTemp, Error, TEXT("UVoxelBodyComponent::BeginPlay() --> !Target"));

		return;   // la raison est déjà loguée
	}

	if (!BuildInstanceData())
	{
		UE_LOG(LogTemp, Error, TEXT("UVoxelBodyComponent::BeginPlay() --> !BuildInstanceData"));

		return;
	}

	// 2) GARDE RÉSEAU : un serveur dédié n'affiche rien.
	// C'est le cas NORMAL, pas une erreur : niveau Verbose, sinon 300 PNJ = 300 fausses erreurs
	// qui noient les vraies. (Pour le voir : "log LogVoxelBody Verbose" dans la console.)
	if (GetNetMode() == NM_DedicatedServer)
	{
		UE_LOG(LogVoxelBody, Verbose, TEXT("%s : serveur dédié, données construites, aucun ISM"), *GetNameSafe(GetOwner()));
		return;
	}

	// 3) AFFICHAGE
	BuildVisuals();
}

void UVoxelBodyComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	FlushReplicatedStrikes();
	int32 RebuildCountThisFrame = 0;
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	for (int32 Slot = 0; Slot < Body->BoneNames.Num(); Slot++)
	{
		if (DirtyBones[Slot] == true)
		{
			RebuildBoneVisual(Slot);
			DirtyBones[Slot] = false;
			RebuildCountThisFrame++;
		}
	}
	if (RebuildCountThisFrame != 0)
	{
		NathanDebug(TEXT("RebuildCountThisFrame : %d"), RebuildCountThisFrame);
	}
	if (PendingStrikes.Num() == 0)
	{
		SetComponentTickEnabled(false); //sera remis à true à la prochaine destruction
	}
}

void UVoxelBodyComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);    // garde les proprietes repliquees d'AActor
	DOREPLIFETIME(UVoxelBodyComponent, VoxelBodyJournalEdit);             // le journal est envoye a tous les clients
}



bool UVoxelBodyComponent::AreArraysCoherent() const
{
	if (!Body)
	{
		return false;
	}
	int32 NumSlots = Body->BoneNames.Num();
	const bool bOk = SlotMin.Num() == NumSlots && SlotMax.Num() == NumSlots && BoneCSPerSlot.Num() == NumSlots
		&& DirtyBones.Num() == NumSlots && CellsMaxIntegrity.Num() == NumSlots
		&& InstanceGrid.Num() == Body->GetSlotGrid().Num() && InstanceGrid.Num() > 0;   // > 0 : grille construite
	if (!bOk)
	{
		UE_LOG(LogVoxelBody, Error, TEXT("%s : tableaux incoherents ou grille non construite"), *GetNameSafe(GetOwner()));
	}
	return bOk;
}

void UVoxelBodyComponent::BeginStrikeEntry(FVoxelBodyEditEntry& Entry, float RadiusCm, int32 Pressure, int32 EnergyIn) const
{
	Entry = FVoxelBodyEditEntry();
	Entry.EnergyIn = EnergyIn;
	Entry.StrikePressure = Pressure;
	const double CellSize = Body ? Body->CellSize : 0.0;
	Entry.HitRadius = (CellSize > 0.0) ? FMath::Max(1, FMath::RoundToInt32(RadiusCm / CellSize * 16)) : 0;
}

int32 UVoxelBodyComponent::DecideStrikeSegment(const FVector& AWorld, const FVector& BWorld, float RadiusCm, int32 Step, FVoxelBodyEditEntry& Entry) const
{
	const AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority())             // seul le serveur decide
	{
		UE_LOG(LogTemp, Error, TEXT("UVoxelBodyComponent::DecideStrikeSegment --> !Owner || !Owner->HasAuthority()"));
		return 0;
	}
	if (!Target || Entry.HitRadius <= 0 || !AreArraysCoherent())
	{
		UE_LOG(LogTemp, Error, TEXT("UVoxelBodyComponent::DecideStrikeSegment --> !Target || Entry.HitRadius <= 0 || !AreArraysCoherent()"));

		return 0;
	}
	const FBoxSphereBounds& Bounds = Target->Bounds;
	if (FMath::PointDistToSegment(Bounds.Origin, AWorld, BWorld) > Bounds.SphereRadius + RadiusCm)
	{
		return 0;
	}
	const double CellSize = Body->CellSize;
	const double Q = (double)16;
	const double R = Entry.HitRadius / Q;             // rayon QUANTIFIE, en cellules : le meme que l'application
	int32 Added = 0;

	for (int32 Slot = 0; Slot < SlotToBoneIndex.Num(); ++Slot)
	{
		if (SlotToBoneIndex[Slot] == INDEX_NONE || SlotMin[Slot].X > SlotMax[Slot].X)
		{
			continue;                                 // os non resolu, ou sans cellule
		}

		// Transport : monde -> repere de l'os -> pose de repos -> cellules. SEULE lecture de la pose.
		const FTransform BoneWorld = Target->GetBoneTransform(SlotToBoneIndex[Slot]);
		const FVector A = (BoneCSPerSlot[Slot].TransformPosition(BoneWorld.InverseTransformPosition(AWorld)) - Body->Origin) / CellSize;
		const FVector B = (BoneCSPerSlot[Slot].TransformPosition(BoneWorld.InverseTransformPosition(BWorld)) - Body->Origin) / CellSize;

		// Quantification : ce sont CES entiers qui seront appliques, ici comme chez les clients.
		const FIntVector Aq(FMath::RoundToInt32(A.X * Q), FMath::RoundToInt32(A.Y * Q), FMath::RoundToInt32(A.Z * Q));
		const FIntVector Bq(FMath::RoundToInt32(B.X * Q), FMath::RoundToInt32(B.Y * Q), FMath::RoundToInt32(B.Z * Q));

		// Test de la boite sur les valeurs quantifiees : meme reponse que l'application.
		FIntVector Lo, Hi;
		if (!ComputeSlotBox(FVector(Aq) / Q, FVector(Bq) / Q, R, SlotMin[Slot], SlotMax[Slot], Lo, Hi))
		{
			continue;                                 // la capsule ne recoupe pas cet os
		}

		FVoxelBodySegment Seg;
		Seg.A = Aq;
		Seg.B = Bq;
		Seg.Slot = Slot;                              // os dans lequel rejouer
		Seg.Step = Step;                              // segment monde d'origine
		Entry.VoxelBodySegments.Add(Seg);              // ajoutes par Step croissant : groupes contigus
		++Added;
	}
	return Added;
}

int32 UVoxelBodyComponent::SubmitStrike(FVoxelBodyEditEntry& Entry, int32& OutEnergy, bool& bOutBlocked)
{
	Entry.EnergyIn = OutEnergy;
	bOutBlocked = false;
	AActor* Owner = GetOwner();
	if (!Owner || !Owner->HasAuthority() || Entry.VoxelBodySegments.Num() == 0)
	{
		UE_LOG(LogTemp, Error, TEXT("UVoxelBodyComponent::SubmitStrike --> !Owner || !Owner->HasAuthority() || Entry.VoxelBodySegments.Num() == 0"));
		return 0;
	}
	Entry.Seq = NextBodySeq++;
	const int32 Removed = ApplyStrikeEntry(Entry, OutEnergy, bOutBlocked);
	FVoxelBodyEditEntry& Line = VoxelBodyJournalEdit.Items.Add_GetRef(Entry);
	VoxelBodyJournalEdit.MarkItemDirty(Line);
	return Removed;
}

void UVoxelBodyComponent::CollectStrikeHits(const FVoxelBodySegment& Seg, double R, double R2, TArray<FCellHit>& OutHits) const
{
	int32 Slot = Seg.Slot;
	if (!SlotMin.IsValidIndex(Slot) || SlotMin[Slot].X > SlotMax[Slot].X)
	{
		return;                                       // slot invalide (ligne corrompue) ou os sans cellule
	}
	const double Q = (double)16;
	const FVector A = FVector(Seg.A) / Q;
	const FVector B = FVector(Seg.B) / Q;
	FIntVector Lo, Hi;
	if (!ComputeSlotBox(A, B, R, SlotMin[Slot], SlotMax[Slot], Lo, Hi))
	{
		UE_LOG(LogTemp, Error, TEXT("UVoxelBodyComponent::CollectStrikeHits --> !ComputeSlotBox(A, B, R, SlotMin[Slot], SlotMax[Slot], Lo, Hi)"));
		return;
	}
	const TArray<uint8>& SlotGrid = Body->GetSlotGrid();
	FVector AB = B - A;
	const double AB2 = AB.SizeSquared();
	for (int32 K = Lo.Z; K <= Hi.Z; ++K)
		for (int32 J = Lo.Y; J <= Hi.Y; ++J)
			for (int32 I = Lo.X; I <= Hi.X; ++I)
			{
				const int32 Index = Body->CellIndex(I, J, K);
				if (SlotGrid[Index] != Slot || InstanceGrid[Index].Material.Id == 0)
				{
					continue;                         // autre os, air, ou deja detruite
				}
				const FVector P(I + 0.5, J + 0.5, K + 0.5);   // centre de la cellule
				const double T = (AB2 > 0.0) ? FMath::Clamp(FVector::DotProduct(P - A, AB) / AB2, 0.0, 1.0) : 0.0;
				const double Dist2 = FVector::DistSquared(P, A + T * AB);
				if (Dist2 > R2)
				{
					continue;                         // hors de la capsule
				}
				FCellHit Hit;
				Hit.Index = Index;
				Hit.Slot = Slot;
				Hit.Cell = FIntVector(I, J, K);
				Hit.T = T;
				Hit.W = 1.0 - FMath::Sqrt(Dist2) / R;
				OutHits.Add(Hit);
			}
}

int32 UVoxelBodyComponent::ApplyStrikeEntry(const FVoxelBodyEditEntry& Entry, int32& OutEnergy, bool& bOutBlocked)
{
	OutEnergy = Entry.EnergyIn;
	bOutBlocked = false;
	if (!AreArraysCoherent() || Entry.HitRadius <= 0)
	{
		return 0;
	}
	const double R = Entry.HitRadius / (double)16;   // meme rayon que la decision
	const double R2 = R * R;
	const TArray<FVoxelBodySegment>& Segs = Entry.VoxelBodySegments;
	int32 NumRemoved = 0;
	bool bAnyChange = false;
	TArray<FCellHit> Hits;
	Hits.Reserve(1024);

	int32 First = 0;
	while (First < Segs.Num() && OutEnergy > 0 && !bOutBlocked)  // un tour = un Step, dans l'ordre
	{
		const int32 Step = Segs[First].Step;
		int32 Last = First;
		while (Last < Segs.Num() && Segs[Last].Step == Step)
		{
			++Last;                                   // [First, Last) = tous les os de ce Step
		}

		Hits.Reset();                                 // le tri par T ne vaut qu'A L'INTERIEUR d'un Step
		for (int32 s = First; s < Last; ++s)
		{
			CollectStrikeHits(Segs[s], R, R2, Hits);
		}
		First = Last;
		if (Hits.IsEmpty())
		{
			continue;
		}

		// De l'avant vers l'arriere. Depart par l'index : ordre total, identique partout.
		Hits.Sort([](const FCellHit& L, const FCellHit& Rh)
			{
				return (L.T != Rh.T) ? (L.T < Rh.T) : (L.Index < Rh.Index);
			});

		for (const FCellHit& H : Hits)                // ta boucle d'origine, sur l'energie de la ligne
		{
			FVoxelDataStructure& Cell = InstanceGrid[H.Index];
			const int32 MaxIntegrity = CellsMaxIntegrity[H.Slot];
			const int32 Damage = Cell.Flags;
			const int32 Remaining = MaxIntegrity * (255 - Damage) / 255;
			const int32 Want = FMath::FloorToInt32(Entry.StrikePressure * H.W);
			const int32 Absorbed = FMath::Min3(Want, Remaining, OutEnergy);

			if (Absorbed <= 0)
			{
				if (H.W >= 0.5)
				{
					bOutBlocked = true;               // le coeur du poing n'a rien entame : arret
					break;
				}
				continue;                             // bord du poing : on passe
			}

			OutEnergy -= Absorbed;
			DirtyBones[H.Slot] = true;
			bAnyChange = true;

			if (Absorbed >= Remaining)
			{
				Cell.Material.Id = 0;                 // detruite
				Cell.Flags = 0;
				++NumRemoved;

				// Debug seulement : lit la pose, mais n'influence aucune donnee.
				if (bDebugDrawRemovedCells && Target && GetNetMode() != NM_DedicatedServer)
				{
					const FVector RestPos = Body->Origin + FVector(H.Cell.X + 0.5, H.Cell.Y + 0.5, H.Cell.Z + 0.5) * Body->CellSize;
					const FTransform BoneWorld = Target->GetBoneTransform(SlotToBoneIndex[H.Slot]);
					const FVector WorldPos = BoneWorld.TransformPosition(BoneCSPerSlot[H.Slot].InverseTransformPosition(RestPos));
					DrawDebugPoint(GetWorld(), WorldPos, 6.f, FColor::Yellow, false, 5.f, SDPG_Foreground);
				}
			}
			else
			{
				Cell.Flags = (uint8)FMath::Min(254, Damage + FMath::Max(1, Absorbed * 255 / MaxIntegrity));
				if (H.W >= 0.5)
				{
					bOutBlocked = true;               // la cellule a tenu
					break;
				}
			}

			if (OutEnergy <= 0)
			{
				break;                                // plus d'energie
			}
		}
	}

	NumAlive -= NumRemoved;
	if (bAnyChange && GetNetMode() != NM_DedicatedServer)
	{
		SetComponentTickEnabled(true);                // reconstruction visuelle en fin de frame
	}
	return NumRemoved;
}

void UVoxelBodyComponent::ReceiveReplicatedStrike(const FVoxelBodyEditEntry& Entry)
{
	const AActor* Owner = GetOwner();
	if (Owner && Owner->HasAuthority())
	{
		return;                                       // le serveur a deja applique dans SubmitStrike
	}
	if (Entry.Seq < NextStrikeSeqToApply)
	{
		return;                                       // doublon
	}
	PendingStrikes.Add(Entry.Seq, Entry);             // rangee par Seq
	SetComponentTickEnabled(true);                    // le flush se fait dans le tick
}

void UVoxelBodyComponent::FlushReplicatedStrikes()
{
	if (PendingStrikes.Num() == 0 || InstanceGrid.Num() == 0)
	{
		return;                                       // rien en attente, ou grille pas encore construite (BeginPlay)
	}
	int32 Applied = 0;
	while (Applied < MaxReplicatedStrikesPerFrame)
	{
		FVoxelBodyEditEntry Entry;
		if (!PendingStrikes.RemoveAndCopyValue(NextStrikeSeqToApply, Entry))
		{
			break;                                    // trou : la suivante n'est pas arrivee
		}
		int32 Energy = 0;
		bool bBlocked = false;
		ApplyStrikeEntry(Entry, Energy, bBlocked);    // memes entrees que le serveur -> meme corps
		++NextStrikeSeqToApply;
		++Applied;
	}
}


USkeletalMeshComponent* UVoxelBodyComponent::ResolveSkeletalTarget()
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return nullptr;
	}

	const int32 NumSlots = Body->BoneNames.Num();
	SlotToBoneIndex.Init(INDEX_NONE, NumSlots);   // AVANT les boucles

	// a) Choisir le skeletal mesh construit sur le squelette du corps voxel
	TArray<USkeletalMeshComponent*> MeshComponents;
	Owner->GetComponents<USkeletalMeshComponent>(MeshComponents);

	USkeletalMeshComponent* Kept = nullptr;
	for (USkeletalMeshComponent* Candidate : MeshComponents)
	{
		const USkeletalMesh* SkeletalMesh = Candidate ? Candidate->GetSkeletalMeshAsset() : nullptr;
		if (!SkeletalMesh)
		{
			continue;   // composant sans mesh : pas de squelette
		}
		if (SkeletalMesh->GetSkeleton() == Body->Skeleton.Get())
		{
			Kept = Candidate;
			break;
		}
	}

	if (!Kept)
	{
		UE_LOG(LogVoxelBody, Error, TEXT("%s : aucun skeletal mesh n'utilise le squelette %s"),
			*GetNameSafe(Owner), *GetNameSafe(Body->Skeleton.Get()));
		return nullptr;
	}

	// b) Nom d'os -> indice dans le mesh actuel
	int32 NumResolved = 0;
	for (int32 Slot = 0; Slot < NumSlots; ++Slot)
	{
		const FName BoneName = Body->BoneNames[Slot];
		const int32 BoneIndex = Kept->GetBoneIndex(BoneName);
		SlotToBoneIndex[Slot] = BoneIndex;

		if (BoneIndex == INDEX_NONE)
		{
			UE_LOG(LogVoxelBody, Warning, TEXT("%s : l'os '%s' (slot %d) n'existe pas dans ce mesh"),
				*GetNameSafe(Owner), *BoneName.ToString(), Slot);
		}
		else
		{
			++NumResolved;
		}
	}

	UE_LOG(LogVoxelBody, Log, TEXT("%s : %d/%d os résolus"), *GetNameSafe(Owner), NumResolved, NumSlots);
	return Kept;
}

bool UVoxelBodyComponent::BuildInstanceData()
{
	// a) Données partagées de l'asset (construites une seule fois par machine)
	Body->BuildRuntimeDataIfNeeded();
	if (!Body->IsRuntimeDataBuilt())
	{
		UE_LOG(LogTemp, Error, TEXT("UVoxelBodyComponent::BuildInstanceData() --> !Body->IsRuntimeDataBuilt()"));
		return false;   // l'asset a logué la raison
	}
	
	int32 NumSlots = Body->BoneNames.Num();
	CellsMaxIntegrity.SetNum(NumSlots);
	if (CellsMaxIntegrity.Num() != NumSlots)
	{
		UE_LOG(LogTemp, Error, TEXT("UVoxelBodyComponent::BuildInstanceData() --> CellsMaxIntegrity.Num() != NumSlots"));
		return false;
	}
	DirtyBones.Init(false, NumSlots);
	SlotMin.Init(FIntVector(MAX_int32), NumSlots);
	SlotMax.Init(FIntVector(MIN_int32), NumSlots);
	SlotToughness.Init(1.0f, NumSlots);
	const double CellVolume = FMath::Pow(Body->CellSize, 3.0);
	for (const FVoxelBodyCell& Cell : Body->Cells)
	{
		FIntVector& Low = SlotMin[Cell.BoneSlot];
		FIntVector& High = SlotMax[Cell.BoneSlot];
		Low.X = FMath::Min(Low.X, (int32)Cell.I);
		High.X = FMath::Max(High.X, (int32)Cell.I);
		Low.Y = FMath::Min(Low.Y, (int32)Cell.J);
		High.Y = FMath::Max(High.Y, (int32)Cell.J);
		Low.Z = FMath::Min(Low.Z, (int32)Cell.K);
		High.Z = FMath::Max(High.Z, (int32)Cell.K);
	}
	// b) Copie propre à ce personnage, déduite de SlotGrid -> cohérente par construction
	const TArray<uint8>& SlotGrid = Body->GetSlotGrid();
	InstanceGrid.Init(FVoxelDataStructure(), SlotGrid.Num());   // tout vide : Id = 0, Flags = 0
	

	int32 NumSolid = 0;
	for (int32 GridIndex = 0; GridIndex < SlotGrid.Num(); ++GridIndex)
	{
		if (SlotGrid[GridIndex] == UVoxelBodyAsset::EmptySlot)
		{
			continue;   // case vide : le cas NORMAL, pas une erreur
		}
		InstanceGrid[GridIndex].Material.Id = 1;   // plus tard : vrai identifiant de matériau
		++NumSolid;
	}
	NumAlive = NumSolid;

	if (NumSolid != Body->Cells.Num())
	{
		UE_LOG(LogVoxelBody, Error, TEXT("%s : InstanceGrid incohérente, %d cases pleines pour %d cellules"),
			*GetNameSafe(GetOwner()), NumSolid, Body->Cells.Num());
		return false;
	}

	// c) Matrices de bind (l'ancien "bloc 2") : le serveur en aura besoin pour les impacts
	const USkeletalMesh* SkeletalMesh = Target->GetSkeletalMeshAsset();
	if (!SkeletalMesh)
	{
		return false;
	}
	const FReferenceSkeleton& RefSkeleton = SkeletalMesh->GetRefSkeleton();

	BoneCSPerSlot.Init(FTransform::Identity, NumSlots);   // AVANT la boucle
	for (int32 Slot = 0; Slot < NumSlots; ++Slot)
	{
		if (SlotToBoneIndex[Slot] == INDEX_NONE)
		{
			continue;
		}
		CellsMaxIntegrity[Slot] = FMath::Max(1, FMath::RoundToInt32(FleshResistancePerCm3 * CellVolume * SlotToughness[Slot]));
		BoneCSPerSlot[Slot] = FAnimationRuntime::GetComponentSpaceTransformRefPose(RefSkeleton, SlotToBoneIndex[Slot]);
	}

	UE_LOG(LogVoxelBody, Log, TEXT("%s : InstanceGrid prête, %d cases pleines sur %d"),
		*GetNameSafe(GetOwner()), NumSolid, InstanceGrid.Num());
	if (Body->Cells.Num() > 0)
	{
		const FVoxelBodyCell& TestCell = Body->Cells[Body->Cells.Num() / 2];
		UE_LOG(LogVoxelBody, Log, TEXT("Cellule test : %d %d %d"), TestCell.I, TestCell.J, TestCell.K);
	}
	return true;
}

void UVoxelBodyComponent::BuildVisuals()
{
	if (!MeshCube)
	{
		// Avant, ce cas sortait en silence : données prêtes, rien à l'écran, aucun message.
		UE_LOG(LogVoxelBody, Error, TEXT("%s : MeshCube non assigné, aucun cube affiché"), *GetNameSafe(GetOwner()));
		return;
	}

	// Échelle calculée une seule fois. BoxExtent = DEMI-taille du cube.
	const double CubeSize = MeshCube->GetBounds().BoxExtent.X * 2.0;
	if (CubeSize <= UE_KINDA_SMALL_NUMBER)
	{
		UE_LOG(LogVoxelBody, Error, TEXT("%s : MeshCube de taille nulle"), *GetNameSafe(GetOwner()));
		return;
	}
	CubeScale = Body->CellSize / CubeSize;

	AActor* Owner = GetOwner();
	const int32 NumSlots = Body->BoneNames.Num();
	MeshCubeComponents.Init(nullptr, NumSlots);   // AVANT la boucle

	int32 NumCreated = 0;
	for (int32 Slot = 0; Slot < NumSlots; ++Slot)
	{
		if (SlotToBoneIndex[Slot] == INDEX_NONE)
		{
			continue;
		}

		const FName BoneName = Body->BoneNames[Slot];
		UInstancedStaticMeshComponent* ISM =
			NewObject<UInstancedStaticMeshComponent>(Owner, FName(TEXT("VoxelISM_") + BoneName.ToString()));
		ISM->SetStaticMesh(MeshCube);
		ISM->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		ISM->SetMobility(EComponentMobility::Movable);   // AVANT RegisterComponent : il suit un os animé
		ISM->SetupAttachment(Target, BoneName);           // repère de l'ISM = repère de l'os
		ISM->RegisterComponent();

		MeshCubeComponents[Slot] = ISM;
		++NumCreated;
	}

	UE_LOG(LogVoxelBody, Log, TEXT("%s : %d ISM créés"), *GetNameSafe(Owner), NumCreated);
	FillInstance();
}

void UVoxelBodyComponent::FillInstance()
{
	int32 TotalInstances = 0;
	for (int32 Slot = 0; Slot < MeshCubeComponents.Num(); ++Slot)
	{
		TotalInstances += RebuildBoneVisual(Slot);
	}

	// Seules les cellules visibles ont un cube (voir RebuildBoneVisual) : moins que de cellules, c'est normal.
	UE_LOG(LogVoxelBody, Log, TEXT("%s : %d cubes visibles pour %d cellules"),
		*GetNameSafe(GetOwner()), TotalInstances, Body->Cells.Num());
}

int32 UVoxelBodyComponent::RebuildBoneVisual(const int32 Slot)
{
	NathanDebug(TEXT("RebuildBoneVisual"));
	// IsValidIndex teste l'INDICE ; Contains chercherait une VALEUR dans le tableau.
	if (!MeshCubeComponents.IsValidIndex(Slot) || !SlotToBoneIndex.IsValidIndex(Slot))
	{
		UE_LOG(LogVoxelBody, Error, TEXT("UVoxelBodyComponent::CarveSphere(int32 I0, int32 J0, int32 K0, int32 Radius) -->InstanceGrid.Num() == 0"));
		return 0;   // ex. serveur dédié : aucun ISM
	}
	UInstancedStaticMeshComponent* ISM = MeshCubeComponents[Slot];
	if (!ISM || SlotToBoneIndex[Slot] == INDEX_NONE)
	{
		UE_LOG(LogVoxelBody, Error, TEXT("UVoxelBodyComponent::CarveSphere(int32 I0, int32 J0, int32 K0, int32 Radius) -->InstanceGrid.Num() == 0"));
		return 0;
	}

	const TArray<int32>& CellsOfBone = Body->GetCellsOfSlot(Slot);   // indices dans Body->Cells

	TArray<FTransform> Transforms;
	Transforms.Reserve(CellsOfBone.Num());   // maximum connu d'avance

	// Une cellule dont les six voisines sont du meme os ET vivantes ne peut pas se voir : on ne l'affiche pas.
	// Voisine d'un autre os : on l'affiche, car les deux os s'ecartent quand l'articulation plie.
	const TArray<uint8>& SlotGrid = Body->GetSlotGrid();
	const auto CoversFace = [this, &SlotGrid, Slot](int32 I, int32 J, int32 K)
	{
		if (!Body->IsInside(I, J, K))
		{
			return false;
		}
		const int32 Index = Body->CellIndex(I, J, K);
		return SlotGrid[Index] == Slot && InstanceGrid[Index].Material.Id != 0;
	};

	for (const int32 CellIdx : CellsOfBone)
	{
		const FVoxelBodyCell& Cell = Body->Cells[CellIdx];   // const : l'asset est partagé, lecture seule
		const int32 GridIndex = Body->CellIndex(Cell.I, Cell.J, Cell.K);

		if (InstanceGrid[GridIndex].Material.Id == 0)
		{
			continue;   // cellule détruite
		}

		if (CoversFace(Cell.I + 1, Cell.J, Cell.K) && CoversFace(Cell.I - 1, Cell.J, Cell.K)
			&& CoversFace(Cell.I, Cell.J + 1, Cell.K) && CoversFace(Cell.I, Cell.J - 1, Cell.K)
			&& CoversFace(Cell.I, Cell.J, Cell.K + 1) && CoversFace(Cell.I, Cell.J, Cell.K - 1))
		{
			continue;   // entierement enfermee
		}

		// FVector(...) indispensable : sans lui, opérateur virgule
		const FVector CellCenter = Body->Origin
			+ FVector(Cell.I + 0.5, Cell.J + 0.5, Cell.K + 0.5) * Body->CellSize;

		const FTransform CellMeshSpace(FQuat::Identity, CellCenter, FVector(CubeScale));
		Transforms.Add(CellMeshSpace.GetRelativeTransform(BoneCSPerSlot[Slot]));   // "bind inverse"
	}

	// Une seule reconstruction, APRÈS la boucle.
	ISM->ClearInstances();
	if (Transforms.Num() > 0)
	{
		ISM->AddInstances(Transforms, /*bShouldReturnIndices*/ false, /*bWorldSpace*/ false, /*bUpdateNavigation*/ false);
	}

	// Mesure indépendante : ce que l'ISM contient réellement.
	return ISM->GetInstanceCount();
}

int32 UVoxelBodyComponent::CarveSphere(int32 I0, int32 J0, int32 K0, int32 Radius)
{
	NathanDebug(TEXT("CarveSphere début"));
	if (InstanceGrid.Num() == 0)
	{
		UE_LOG(LogVoxelBody, Error, TEXT("UVoxelBodyComponent::CarveSphere(int32 I0, int32 J0, int32 K0, int32 Radius) -->InstanceGrid.Num() == 0"));
		return 0;
	}
	if (Radius < 0 || Radius > 100)
	{
		UE_LOG(LogVoxelBody, Error, TEXT("UVoxelBodyComponent::CarveSphere(int32 I0, int32 J0, int32 K0, int32 Radius) --> Radius < 0 || Radius > 100"));
		return 0;
	}
	int32 NumRemoved = 0;
	float SquaredRadius = Radius * Radius;
	for(int32 K = K0 - Radius; K <= K0 + Radius; K++)
		for (int32 J = J0 - Radius; J <= J0 + Radius; J++)
			for (int32 I = I0 - Radius; I <= I0 + Radius; I++)
			{
				if (!Body->IsInside(I, J, K))
				{
					continue;
				}
				int32 Dx = I - I0;
				int32 Dy = J - J0;
				int32 Dz = K - K0;
				if ((Dx * Dx + Dy * Dy + Dz * Dz) > SquaredRadius	)
				{
					continue;
				}
				int32 Index = Body->CellIndex(I, J, K);
				if (InstanceGrid[Index].Material.Id == 0)
				{
					continue;
				}
				InstanceGrid[Index].Material.Id = 0;
				NumRemoved++;
				DirtyBones[Body->GetSlotGrid()[Index]] = true;

			}
	NathanDebug(TEXT("CarveSphere sortie du for"));
	NumAlive -= NumRemoved;
	if (GetNetMode() != ENetMode::NM_DedicatedServer)
	{
		SetComponentTickEnabled(true);
	}
	/*La boucle de recontructoin doit aller dans un worker
	for (int32 Slot = 0; Slot < NumSlots; ++Slot)
	{
		if (DirtyBones[Slot])
		{
			RebuildBoneVisual(Slot);
		}
	}*
	*/
	NathanDebug(TEXT("NumAlive = %d GridInstance.Num() = %d, NumRemoved : %d"), NumAlive, InstanceGrid.Num(), NumRemoved);
	DrawCarveDebugSphere(I0, J0, K0, Radius);
	return NumRemoved;
}



void UVoxelBodyComponent::DrawCarveDebugSphere(int32 I0, int32 J0, int32 K0, int32 Radius)
{
	const FVector CenterRest = Body->Origin + FVector(I0 + 0.5, J0 + 0.5, K0 + 0.5) * Body->CellSize;
	const float RadiusWorld = Radius * Body->CellSize;

	// Par défaut : position en pose de référence, approximative si le corps est animé
	FVector CenterWorld = Target->GetComponentTransform().TransformPosition(CenterRest);

	if (Body->IsInside(I0, J0, K0))
	{
		const int32 Bone = Body->GetSlotGrid()[Body->CellIndex(I0, J0, K0)];
		if (Bone != UVoxelBodyAsset::EmptySlot && SlotToBoneIndex[Bone] != INDEX_NONE)
		{
			const FTransform BoneWorld = Target->GetBoneTransform(SlotToBoneIndex[Bone]);
			CenterWorld = BoneWorld.TransformPosition(BoneCSPerSlot[Bone].InverseTransformPosition(CenterRest));
		}
	}

	DrawDebugSphere(GetWorld(), CenterWorld, RadiusWorld, 16, FColor::Blue, false, 10.f, SDPG_Foreground, 1.f);
}

