#include "Sim/SimEvent.h"
#include "Sim/SimArchive.h"

FArchive& operator<<(FArchive& Ar, FSimEvent& Event)
{
	Ar << Event.Time;
	Ar << Event.Seq;
	SimArchive::SerializeEnum(Ar, Event.Type);
	Ar << Event.Primary;
	Ar << Event.Secondary;
	return Ar;
}

FArchive& operator<<(FArchive& Ar, FChronicleEntry& Entry)
{
	Ar << Entry.Time;
	SimArchive::SerializeEnum(Ar, Entry.Type);
	Ar << Entry.A;
	Ar << Entry.B;
	return Ar;
}