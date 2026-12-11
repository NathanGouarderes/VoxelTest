#include "Settlement/SettlementJournal.h"
#include "ChunckManager.h"

void FSettlementEditEntry::PostReplicatedAdd(const FSettlementEditArray& InArraySerializer)
{
	if (InArraySerializer.Owner)
	{
		InArraySerializer.Owner->OnSettlementEditReceived(*this);
	}
}
