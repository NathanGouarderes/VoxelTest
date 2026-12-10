#pragma once

#include "CoreMinimal.h"
#include "Net/Serialization/FastArraySerializer.h"
#include "FTerrainZones.h"
#include "FTerrainZoneJournal.generated.h"

/**
 * Journal REPLIQUE des zones d'influence (meme principe que le journal des pinceaux).
 *
 * Le serveur est le seul a ajouter / modifier / retirer des lignes. Chaque client recoit les deltas
 * (FFastArraySerializer : seules les lignes changees voyagent) et reconstruit SA liste de zones a
 * partir du journal entier. Un client qui arrive en cours de partie recoit tout le journal.
 *
 * Les zones de la generation du monde (rivieres, sites proposes...) n'ont PAS besoin d'y etre :
 * elles se recalculent a l'identique depuis la graine. Le journal ne porte que ce qui nait en jeu
 * (ville fondee par la simulation, route construite, zones de test).
 */

/** Une zone, sous une forme que le reseau sait serialiser (UPROPERTY). */
USTRUCT()
struct FTerrainZoneNet
{
    GENERATED_BODY()

    UPROPERTY() uint8  Type = 0;
    UPROPERTY() int32  Id = 0;
    UPROPERTY() int32  Priority = 0;
    UPROPERTY() double CenterX = 0.0;
    UPROPERTY() double CenterY = 0.0;
    UPROPERTY() float  Radius = 0.0f;
    UPROPERTY() float  TargetZ = 0.0f;
    UPROPERTY() TArray<FVector> Points;   // X, Y, Z en voxels (FVector = doubles en UE5)
    UPROPERTY() float  HalfWidth = 0.0f;
    UPROPERTY() float  Falloff = 100.0f;
    UPROPERTY() float  BankSlope = 0.5f;
    UPROPERTY() uint8  SurfaceMaterial = 0;

    static FTerrainZoneNet FromZone(const FTerrainZone& Z)
    {
        FTerrainZoneNet N;
        N.Type = (uint8)Z.Type;
        N.Id = Z.Id;
        N.Priority = Z.Priority;
        N.CenterX = Z.CenterX;
        N.CenterY = Z.CenterY;
        N.Radius = Z.Radius;
        N.TargetZ = Z.TargetZ;
        N.Points.Reserve(Z.Points.Num());
        for (const FTerrainZonePoint& P : Z.Points)
        {
            N.Points.Add(FVector(P.X, P.Y, (double)P.Z));
        }
        N.HalfWidth = Z.HalfWidth;
        N.Falloff = Z.Falloff;
        N.BankSlope = Z.BankSlope;
        N.SurfaceMaterial = Z.SurfaceMaterial;
        return N;
    }

    FTerrainZone ToZone() const
    {
        FTerrainZone Z;
        Z.Type = (ETerrainZoneType)FMath::Min<uint8>(Type, (uint8)ETerrainZoneType::RiverBed);
        Z.Id = Id;
        Z.Priority = Priority;
        Z.CenterX = CenterX;
        Z.CenterY = CenterY;
        Z.Radius = Radius;
        Z.TargetZ = TargetZ;
        Z.Points.Reserve(Points.Num());
        for (const FVector& P : Points)
        {
            Z.Points.Add(FTerrainZonePoint(P.X, P.Y, (float)P.Z));
        }
        Z.HalfWidth = HalfWidth;
        Z.Falloff = Falloff;
        Z.BankSlope = BankSlope;
        Z.SurfaceMaterial = SurfaceMaterial;
        return Z;
    }
};

struct FTerrainZoneJournal;

USTRUCT()
struct FTerrainZoneJournalEntry : public FFastArraySerializerItem
{
    GENERATED_BODY()

    UPROPERTY()
    FTerrainZoneNet Zone;

    // Cote client : chaque changement recu previent le proprietaire, qui reconstruit au Tick suivant.
    void PostReplicatedAdd(const FTerrainZoneJournal& InArraySerializer);
    void PostReplicatedChange(const FTerrainZoneJournal& InArraySerializer);
    void PreReplicatedRemove(const FTerrainZoneJournal& InArraySerializer);
};

USTRUCT()
struct FTerrainZoneJournal : public FFastArraySerializer
{
    GENERATED_BODY()

    UPROPERTY()
    TArray<FTerrainZoneJournalEntry> Items;

    /** Prevenu a chaque ligne recue / modifiee / retiree. NON replique (lie dans le constructeur du manager). */
    FSimpleDelegate OnChanged;

    bool NetDeltaSerialize(FNetDeltaSerializeInfo& DeltaParms)
    {
        return FFastArraySerializer::FastArrayDeltaSerialize<FTerrainZoneJournalEntry, FTerrainZoneJournal>(Items, DeltaParms, *this);
    }
};

template<>
struct TStructOpsTypeTraits<FTerrainZoneJournal> : public TStructOpsTypeTraitsBase2<FTerrainZoneJournal>
{
    enum { WithNetDeltaSerializer = true };
};

inline void FTerrainZoneJournalEntry::PostReplicatedAdd(const FTerrainZoneJournal& InArraySerializer)
{
    InArraySerializer.OnChanged.ExecuteIfBound();
}

inline void FTerrainZoneJournalEntry::PostReplicatedChange(const FTerrainZoneJournal& InArraySerializer)
{
    InArraySerializer.OnChanged.ExecuteIfBound();
}

inline void FTerrainZoneJournalEntry::PreReplicatedRemove(const FTerrainZoneJournal& InArraySerializer)
{
    InArraySerializer.OnChanged.ExecuteIfBound();
}
