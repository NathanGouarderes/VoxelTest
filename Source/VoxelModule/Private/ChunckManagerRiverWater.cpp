#include "ChunckManager.h"
#include "Structs/FRiverWaterMesh.h"
#include "RealtimeMeshComponent.h"
#include "RealtimeMeshSimple.h"
#include "Interface/Core/RealtimeMeshBuilder.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "EngineUtils.h"   // TActorIterator

void AChunckManager::ClearRiverWater()
{
    for (URealtimeMeshComponent* C : RiverWaterComponents)
    {
        if (IsValid(C))
        {
            C->DestroyComponent();
        }
    }
    RiverWaterComponents.Reset();
}

void AChunckManager::BuildRiverWater()
{
    // Une regeneration ne doit pas empiler une deuxieme couche d'eau sur la premiere.
    ClearRiverWater();

    // Un serveur dedie n'affiche rien. Les clients calculent eux-memes les rivieres (aucune replication).
    if (GetNetMode() == NM_DedicatedServer)
    {
        UE_LOG(LogTemp, Display, TEXT("RIVER WATER | serveur dedie : pas de rendu"));
        return;
    }
    if (!bRiverWater || GeneratedRivers.Num() == 0)
    {
        return;
    }
    if (!RiverWaterMaterial)
    {
        UE_LOG(LogTemp, Warning, TEXT("RIVER WATER | RiverWaterMaterial non assigne : materiau par defaut"));
    }

    const double T0 = FPlatformTime::Seconds();

    // 1) Donnees pures : les rubans de toutes les rivieres.
    TArray<FRiverWaterStrip> Strips;
    for (const FRiverTrace& R : GeneratedRivers)
    {
        BuildRiverWaterStrips(R, RiverParams, VoxelSize, RiverWaterBankMarginM, RiverWaterUVTileM, Strips);
    }

    // 2) Representation : un composant RMC par ruban, meme motif que ApplyClusterVolumeMesh.
    using namespace RealtimeMesh;
    const FRealtimeMeshSectionGroupKey GroupKey =
        FRealtimeMeshSectionGroupKey::Create(FRealtimeMeshLODKey(0), FName(TEXT("RiverWater")));

    int32 NumVertices = 0;
    int32 NumTriangles = 0;
    for (const FRiverWaterStrip& S : Strips)
    {
        const int32 NumPts = S.Tangents.Num();
        if (NumPts < 2 || S.Positions.Num() != 2 * NumPts || S.UVs.Num() != S.Positions.Num())
        {
            continue;   // garanti par BuildRiverWaterStrips, mais on ne lit jamais hors tableau
        }

        URealtimeMeshComponent* RMC = NewObject<URealtimeMeshComponent>(this);
        // Mobility AVANT RegisterComponent : un composant Static deja enregistre ne peut plus etre deplace.
        RMC->SetMobility(EComponentMobility::Movable);
        RMC->SetCollisionEnabled(ECollisionEnabled::NoCollision);   // la nage passera par GetWaterSurface
        RMC->SetCastShadow(false);                                  // une surface d'eau ne projette pas d'ombre
        RMC->RegisterComponent();
        RMC->AttachToComponent(RootComponent, FAttachmentTransformRules::KeepWorldTransform);
        RMC->SetWorldLocation(S.Origin);                            // sommets relatifs a l'origine du ruban

        URealtimeMeshSimple* Mesh = RMC->InitializeRealtimeMesh<URealtimeMeshSimple>();
        if (!Mesh)
        {
            RMC->DestroyComponent();
            continue;
        }
        Mesh->SetupMaterialSlot(0, TEXT("RiverWater"), RiverWaterMaterial);

        // UV en FVector2f (32 bits) : U atteint plusieurs milliers, la demi-precision ferait des sauts.
        FRealtimeMeshStreamSet Streams;
        TRealtimeMeshBuilderLocal<uint32, FPackedNormal, FVector2f, 1> Builder(Streams);
        Builder.EnableTangents();
        Builder.EnableTexCoords();

        // Sommets dans l'ordre des tableaux : l'indice du sommet vaut 2p + s (0 = gauche, 1 = droite).
        const FVector3f Up(0.0f, 0.0f, 1.0f);
        for (int32 p = 0; p < NumPts; ++p)
        {
            for (int32 s = 0; s < 2; ++s)
            {
                Builder.AddVertex(S.Positions[2 * p + s])
                    .SetNormalAndTangent(Up, S.Tangents[p])
                    .SetTexCoord(S.UVs[2 * p + s]);
            }
        }

        // Deux triangles par paire de points. Sens horaire vu du dessus = face avant dans UE.
        // Si l'eau n'est visible QUE par-dessous : echange les deux derniers indices de chaque triangle.
        for (int32 p = 0; p < NumPts - 1; ++p)
        {
            const uint32 L0 = 2 * p;
            const uint32 R0 = 2 * p + 1;
            const uint32 L1 = 2 * p + 2;
            const uint32 R1 = 2 * p + 3;
            Builder.AddTriangle(L0, L1, R0);
            Builder.AddTriangle(R0, L1, R1);
        }

        Mesh->CreateSectionGroup(GroupKey, MoveTemp(Streams));
        RiverWaterComponents.Add(RMC);

        NumVertices += 2 * NumPts;
        NumTriangles += 2 * (NumPts - 1);
    }

    UE_LOG(LogTemp, Display, TEXT("RIVER WATER | %d riviere(s) -> %d ruban(s), %d sommets, %d triangles, %.1f ms"),
        GeneratedRivers.Num(), RiverWaterComponents.Num(), NumVertices, NumTriangles,
        (FPlatformTime::Seconds() - T0) * 1000.0);
}

// Voxel.River.Water : reconstruit l'eau sans relancer la generation (pour regler la marge, le materiau...).
static FAutoConsoleCommandWithWorld GRiverWaterCommand(
    TEXT("Voxel.River.Water"),
    TEXT("Reconstruit les rubans d'eau des rivieres a partir des rivieres deja generees."),
    FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
        {
            if (!World)
            {
                return;
            }
            for (TActorIterator<AChunckManager> It(World); It; ++It)
            {
                It->BuildRiverWater();
                return;   // un seul manager (les doublons s'auto-detruisent au BeginPlay)
            }
            UE_LOG(LogTemp, Warning, TEXT("RIVER WATER | aucun ChunckManager dans ce monde"));
        }));