#include "Sim/SimGroup.h"
#include "Sim/SimWorld.h"
#include "Sim/SimArchive.h"
#include "Algo/BinarySearch.h"

// Phase 11C : la donnee des groupes, et rien de ce qu'ils font (SimSociety.cpp). Noms prefixes "Grp".
namespace
{
	int32 GrpAt(const FSimWorld& World, uint32 Id) { return Algo::BinarySearchBy(World.Groups, Id, [](const FSimGroup& G) { return G.Id; }); }
	int32 GrpFirst(const FSimWorld& World, FNpcId Npc) { return Algo::LowerBoundBy(World.Members, Npc.Value, [](const FSimMember& M) { return M.Npc.Value; }); }
	bool GrpBefore(const FSimMember& A, const FSimMember& B) { return A.Npc.Value != B.Npc.Value ? A.Npc.Value < B.Npc.Value : A.Group < B.Group; }

	void GrpClose(FSimWorld& World, uint32 Id, FNpcId Last)
	{
		const int32 At = GrpAt(World, Id);
		if (At == INDEX_NONE) { return; }
		FSimGroup& G = World.Groups[At];
		if (G.Money > 0)
		{
			const FNpcRecord* R = World.FindNpc(Last);
			FSimLocation* To = R ? SimStock::Find(World, R->State.Home) : nullptr;
			if (!To) { To = SimStock::Find(World, World.Eco.Hall); }
			if (To) { To->Money += G.Money; G.Money = 0; }
			else { return; }                                       // personne a qui le rendre : la caisse attend
		}
		++World.GroupStats.Ended[FMath::Min<int32>(G.Kind, (int32)EGroupKind::Count - 1)];
		World.Groups.RemoveAt(At);
	}
}

const TCHAR* GroupKindName(EGroupKind Kind)
{
	static const TCHAR* Names[] = { TEXT("guilde de metier"), TEXT("confrerie"), TEXT("ecole de pensee"), TEXT("societe secrete"), TEXT("bande"), TEXT("aventuriers"), TEXT("guilde d'aventuriers"), TEXT("compagnie de batisseurs"), TEXT("branche") };
	static_assert(UE_ARRAY_COUNT(Names) == (int32)EGroupKind::Count, "un nom par sorte de groupe");
	return Names[(int32)Kind < (int32)EGroupKind::Count ? (int32)Kind : 0];
}

FSimGroup* FindGroup(FSimWorld& World, uint32 Id) { const int32 At = GrpAt(World, Id); return At != INDEX_NONE ? &World.Groups[At] : nullptr; }
const FSimGroup* FindGroup(const FSimWorld& World, uint32 Id) { const int32 At = GrpAt(World, Id); return At != INDEX_NONE ? &World.Groups[At] : nullptr; }
const FSimGroup* FindGroupAt(const FSimWorld& World, EGroupKind Kind, FLocationId Place) { return World.Groups.FindByPredicate([Kind, Place](const FSimGroup& G) { return G.Kind == (uint8)Kind && G.Place == Place; }); }
const FSimGroup* FindGroupOfKind(const FSimWorld& World, EGroupKind Kind) { return World.Groups.FindByPredicate([Kind](const FSimGroup& G) { return G.Kind == (uint8)Kind; }); }

TArrayView<const FSimMember> MembershipsOf(const FSimWorld& World, FNpcId Npc)
{
	const int32 From = GrpFirst(World, Npc);
	int32 To = From;
	while (To < World.Members.Num() && World.Members[To].Npc == Npc) { ++To; }
	return TArrayView<const FSimMember>(World.Members.GetData() + From, To - From);
}

uint32 GroupOf(const FSimWorld& World, FNpcId Npc, EGroupKind Kind)
{
	for (const FSimMember& M : MembershipsOf(World, Npc)) { const FSimGroup* G = FindGroup(World, M.Group); if (G && G->Kind == (uint8)Kind) { return G->Id; } }
	return 0;
}

void MembersOf(const FSimWorld& World, uint32 Group, TArray<FNpcId>& Out) { for (const FSimMember& M : World.Members) { if (M.Group == Group) { Out.Add(M.Npc); } } }

uint32 NewGroupId(FSimWorld& World)
{
	// Les groupes d'aventuriers portent le numero d'une personne, toujours grand : les autres comptent a partir de un.
	do { ++World.LastGroup; } while (GrpAt(World, World.LastGroup) != INDEX_NONE);
	return World.LastGroup;
}

FSimGroup& AddGroup(FSimWorld& World, uint32 Id, EGroupKind Kind, FNpcId Head, FLocationId Place)
{
	const int32 Old = GrpAt(World, Id);
	if (Old != INDEX_NONE) { return World.Groups[Old]; }
	FSimGroup G;
	G.Id = Id; G.Kind = (uint8)Kind; G.Head = Head; G.Place = Place;
	G.SinceDay = (int32)(World.Now / SimTime::Day);
	const int32 At = Algo::LowerBoundBy(World.Groups, Id, [](const FSimGroup& X) { return X.Id; });
	World.Groups.Insert(G, At);
	++World.GroupStats.Founded[(int32)Kind];
	return World.Groups[At];
}

bool JoinGroup(FSimWorld& World, FNpcId Npc, uint32 Group, EGroupRole Role, int32 Loyalty)
{
	FSimGroup* G = FindGroup(World, Group);
	if (!G || !Npc.IsValid() || MembershipsOf(World, Npc).ContainsByPredicate([Group](const FSimMember& M) { return M.Group == Group; })) { return false; }
	FSimMember M;
	M.Npc = Npc; M.Group = Group; M.Role = (uint8)Role;
	M.SinceDay = (int32)(World.Now / SimTime::Day);
	M.Loyalty = (uint8)FMath::Clamp(Loyalty, 0, 100);
	World.Members.Insert(M, Algo::LowerBound(World.Members, M, &GrpBefore));
	++G->Members;
	if (!G->Head.IsValid() && G->Kind != (uint8)EGroupKind::AdventurerGuild) { G->Head = Npc; }
	++World.GroupStats.Joined;
	return true;
}

void LeaveGroup(FSimWorld& World, FNpcId Npc, uint32 Group)
{
	for (int32 i = GrpFirst(World, Npc); i < World.Members.Num() && World.Members[i].Npc == Npc; ++i)
	{
		if (World.Members[i].Group != Group) { continue; }
		World.Members.RemoveAt(i);
		++World.GroupStats.Left;
		FSimGroup* G = FindGroup(World, Group);
		if (!G) { return; }
		G->Members = (uint16)FMath::Max(0, (int32)G->Members - 1);
		if (G->Members == 0) { GrpClose(World, Group, Npc); return; }
		if (G->Head == Npc)                                        // le plus ancien prend la suite
		{
			const FSimMember* Next = nullptr;
			for (const FSimMember& M : World.Members) { if (M.Group == Group && (!Next || M.SinceDay < Next->SinceDay)) { Next = &M; } }
			G->Head = Next ? Next->Npc : FNpcId();
		}
		return;
	}
}

int64 GroupMoney(const FSimWorld& World)
{
	int64 Sum = 0;
	for (const FSimGroup& G : World.Groups) { Sum += G.Money; }
	return Sum;
}

void SerializeGroupBlock(FArchive& Ar, FSimWorld& World)
{
	static const FName GrpMany(TEXT("+"));                        // aucune ecole ne peut porter ce nom
	int32 Num = World.Groups.Num(), People = World.Members.Num();
	Ar << World.LastGroup << Num << People;
	if (Num < 0 || Num > 100000 || People < 0 || People > 1000000) { Ar.SetError(); return; }
	if (Ar.IsLoading()) { World.Groups.Reset(); World.Groups.SetNum(Num); World.Members.Reset(); World.Members.SetNum(People); }
	for (FSimGroup& G : World.Groups)
	{
		// Une ecole ou un metier est un rang en memoire, une cle sur le disque.
		FName Key;
		if (Ar.IsSaving())
		{
			if (G.Kind == (uint8)EGroupKind::Craft) { Key = World.Jobs.IsValidIndex((int32)G.School - 1) ? FName(*World.Jobs[G.School - 1].Name) : FName(); }
			else if (G.School == FaithSchool::Many) { Key = GrpMany; }     // ceux qui honorent plusieurs ecoles : un rang a part, sans fiche
			else if (const FSchoolDef* S = SchoolDef(World, G.School)) { Key = S->Id; }
		}
		Ar << G.Id << G.Head << G.Place << G.Money << G.SinceDay << G.Kind << G.Members;
		SimArchive::SerializeName(Ar, Key);
		if (Ar.IsLoading())
		{
			if (G.Kind >= (uint8)EGroupKind::Count) { Ar.SetError(); return; }
			G.School = Key.IsNone() ? 0 : Key == GrpMany ? FaithSchool::Many : G.Kind == (uint8)EGroupKind::Craft ? (uint8)(1 + World.Jobs.IndexOfByPredicate([Key](const FSimJobDef& J) { return FName(*J.Name) == Key; })) : SchoolByName(World, Key);
		}
	}
	for (FSimMember& M : World.Members) { Ar << M.Npc << M.Group << M.SinceDay << M.Role << M.Loyalty; }
}

bool ValidateGroups(const FSimWorld& World, FString& OutError)
{
	TArray<int32> Count;
	Count.SetNumZeroed(World.Groups.Num());
	for (int32 i = 0; i < World.Members.Num(); ++i)
	{
		const FSimMember& M = World.Members[i];
		if (i > 0 && !GrpBefore(World.Members[i - 1], M)) { OutError = TEXT("Groupes : membres en desordre, ou en double"); return false; }
		const int32 At = GrpAt(World, M.Group);
		if (At == INDEX_NONE || !World.FindNpc(M.Npc)) { OutError = FString::Printf(TEXT("Groupes : %u est membre de %u, qui n'existe pas"), M.Npc.Value, M.Group); return false; }
		++Count[At];
	}
	for (int32 g = 0; g < World.Groups.Num(); ++g)
	{
		const FSimGroup& G = World.Groups[g];
		if (g > 0 && World.Groups[g - 1].Id >= G.Id) { OutError = TEXT("Groupes : ordre ou doublon"); return false; }
		if (G.Money < 0) { OutError = FString::Printf(TEXT("Groupe %u : caisse sous zero"), G.Id); return false; }
		if (Count[g] != G.Members) { OutError = FString::Printf(TEXT("Groupe %u (%s) : %d membres comptes, %d ecrits"), G.Id, GroupKindName((EGroupKind)G.Kind), Count[g], G.Members); return false; }
	}
	// Les bandes : celui qui vit dans un camp est dans la bande de ce camp, et personne d'autre.
	int32 Outlaws = 0, Banded = 0;
	for (const FSimOutlaw& O : World.Outlaws)
	{
		if (!O.Camp.IsValid()) { continue; }
		++Outlaws;
		const FSimGroup* G = FindGroup(World, GroupOf(World, O.Npc, EGroupKind::Band));
		if (!G || G->Place != O.Camp) { OutError = FString::Printf(TEXT("Bande : %u vit au camp %u sans en etre"), O.Npc.Value, O.Camp.Value); return false; }
	}
	for (const FSimGroup& G : World.Groups) { Banded += G.Kind == (uint8)EGroupKind::Band ? G.Members : 0; }
	if (Banded != Outlaws) { OutError = FString::Printf(TEXT("Bandes : %d membres pour %d hors-la-loi"), Banded, Outlaws); return false; }
	return true;
}

FString DescribeGroups(const FSimWorld& World)
{
	const FGroupStats& S = World.GroupStats;
	FString Text = FString::Printf(TEXT("Groupes : %d, %d adhesions ; entrees %d, sorties %d, refus %d, le seigneur passe outre %d fois ; cotisations %lld, aides %lld ; loyautes opposees %d ; trahis %d, fuites aidees %d"),
		World.Groups.Num(), World.Members.Num(), S.Joined, S.Left, S.Refused, S.Overruled, (long long)S.Dues, (long long)S.Helped, S.Conflicts, S.Betrayed, S.HelpedFlee);
	for (int32 k = 0; k < (int32)EGroupKind::Count; ++k)
	{
		int32 Now = 0, People = 0;
		for (const FSimGroup& G : World.Groups) { if (G.Kind == k) { ++Now; People += G.Members; } }
		if (Now + S.Founded[k] > 0) { Text += FString::Printf(TEXT("\n  %s : %d (%d membres), nes %d, finis %d"), GroupKindName((EGroupKind)k), Now, People, S.Founded[k], S.Ended[k]); }
	}
	return Text + (S.Story.IsEmpty() ? FString() : TEXT("\n  ") + S.Story) + (S.Conflict.IsEmpty() ? FString() : TEXT("\n  ") + S.Conflict);
}
