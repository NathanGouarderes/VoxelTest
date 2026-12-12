#include "World/WorldMapRegistry.h"

#include "Engine/World.h"
#include "UObject/WeakObjectPtr.h"

namespace WorldMapRegistryDetail
{
    struct FEntry
    {
        TWeakObjectPtr<const UWorld> World;
        FWorldMapPtr Map;
    };

    /** Quelques entrees au plus (une par fenetre de PIE) : un tableau suffit. */
    TArray<FEntry>& Entries()
    {
        static TArray<FEntry> Instance;
        return Instance;
    }

    /** Oublie les mondes detruits (fin de PIE, changement de niveau) : leur carte est alors liberee. */
    void Prune()
    {
        TArray<FEntry>& E = Entries();
        for (int32 K = E.Num() - 1; K >= 0; --K)
        {
            if (!E[K].World.IsValid())
            {
                E.RemoveAtSwap(K);
            }
        }
    }
}

void FWorldMapRegistry::Publish(const UWorld* World, const FWorldMapPtr& Map)
{
    using namespace WorldMapRegistryDetail;
    check(IsInGameThread());
    Prune();
    for (FEntry& Entry : Entries())
    {
        if (Entry.World.Get() == World)
        {
            Entry.Map = Map;
            return;
        }
    }
    Entries().Add(FEntry{ World, Map });
}

FWorldMapPtr FWorldMapRegistry::Find(const UWorld* World)
{
    using namespace WorldMapRegistryDetail;
    check(IsInGameThread());
    for (const FEntry& Entry : Entries())
    {
        if (Entry.World.Get() == World)
        {
            return Entry.Map;
        }
    }
    return FWorldMapPtr();
}
