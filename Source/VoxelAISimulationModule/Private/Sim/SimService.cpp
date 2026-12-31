#include "Sim/SimCouple.h"
#include "Sim/SimWorld.h"
#include "Sim/SimBond.h"
#include "Sim/SimEmotion.h"
#include "Sim/SimArchive.h"
#include "Sim/SimCalendar.h"

// =====================================================================
//  Phase 8A : les services rendus, et les demandes d'aide du village.
//  Noms prefixes "Serv" : uniques dans le build unity.
// =====================================================================
namespace
{
	int32 ServToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }

	// Ce qui reste d'un service, en pour mille : ligne droite sur Fade annees.
	int32 ServLeftPerMille(const FSimService& S, FSimTime Now)
	{
		const int32 Total = FMath::Max(1, (int32)S.Fade * SimCalendar::DaysPerYear);
		const int32 Left = Total - ((int32)(Now / SimTime::Day) - S.Day);
		return S.Weight == 0 ? 0 : (int32)((int64)FMath::Clamp(Left, 0, Total) * 1000 / Total);
	}

	// Les chefs de foyer, trouves au plus une fois par passage : chaque recherche parcourt la population.
	struct FServHeads
	{
		const FSimWorld& World;
		TMap<uint32, FNpcId> Known;                            // recherches seulement
		explicit FServHeads(const FSimWorld& InWorld) : World(InWorld) {}
		FNpcId Of(FLocationId Home)
		{
			if (const FNpcId* Found = Known.Find(Home.Value)) { return *Found; }
			const FNpcId Head = HouseholdHead(World, Home);
			Known.Add(Home.Value, Head);
			return Head;
		}
	};

	// Les maisons a qui l'on peut demander : famille, amis, six voisins. Rien d'autre : on ne voit pas tout le village.
	void ServHomesToAsk(const FSimWorld& World, const FNpcRecord& Asker, TArray<FLocationId>& Out)
	{
		Out.Reset();
		const FLocationId Mine = Asker.State.Home;
		auto AddPerson = [&](FNpcId Id)
		{
			const FNpcRecord* O = Id.IsValid() ? World.FindNpc(Id) : nullptr;
			if (O && IsBelievedNpc(World, *O) && O->State.Home.IsValid() && O->State.Home != Mine) { Out.AddUnique(O->State.Home); }
		};
		AddPerson(Asker.Identity.Father);
		AddPerson(Asker.Identity.Mother);
		if (const TArray<uint32>* Children = World.ChildrenByParent.Find(Asker.Identity.Id.Value)) { for (const uint32 C : *Children) { AddPerson(FNpcId(C)); } }
		if (const TArray<uint32>* Siblings = Asker.Identity.Mother.IsValid() ? World.ChildrenByParent.Find(Asker.Identity.Mother.Value) : nullptr)
		{
			for (const uint32 C : *Siblings) { AddPerson(FNpcId(C)); }
		}
		TArray<FNpcId> Friends;
		FriendsOf(World, Asker.Identity.Id, Friends);
		for (const FNpcId F : Friends) { AddPerson(F); }
		const int32 L = (int32)Mine.Value - 1;
		if (World.NeighboursOfLocation.IsValidIndex(L))
		{
			for (const int32 N : World.NeighboursOfLocation[L]) { Out.AddUnique(World.Locations[N].Id); }
		}
	}

	// Refus recent : on ne redemande pas tout de suite a la meme personne.
	bool ServRefusedLately(const FSimWorld& World, FNpcId Asker, FNpcId Giver)
	{
		const TArray<int32>* Positions = World.OpinionsByPair.Find(MakeOpinionPairKey(Asker, Giver));
		if (!Positions) { return false; }
		for (const int32 P : *Positions)
		{
			const FOpinionModifier& M = World.Opinions[P];
			if (M.Reason == EOpinionReason::RefusedHelp && !M.IsExpired(World.Now)
				&& World.Now - M.Start < (FSimTime)World.Service.AskAgainDays * SimTime::Day) { return true; }
		}
		return false;
	}

	void ServAskFood(FSimWorld& World, const FSimHelpRequest& Request, FServHeads& Heads)
	{
		const FServiceRules& S = World.Service;
		const FNpcRecord* Asker = World.FindNpc(Request.Asker);
		if (!Asker) { return; }
		TArray<FLocationId> Homes;
		ServHomesToAsk(World, *Asker, Homes);
		struct FGiver { FNpcId Head; FLocationId Home; int32 Opinion; };
		TArray<FGiver> Givers;
		for (const FLocationId Home : Homes)
		{
			const FNpcId Head = Heads.Of(Home);
			if (!Head.IsValid() || Head == Request.Asker || ServRefusedLately(World, Request.Asker, Head)) { continue; }
			Givers.Add({ Head, Home, GetOpinion(World, Request.Asker, Head, World.Now) });
		}
		// On va d'abord chez ceux que l'on aime ; a egalite, le plus petit Id.
		Givers.Sort([](const FGiver& A, const FGiver& B) { return A.Opinion != B.Opinion ? A.Opinion > B.Opinion : A.Head.Value < B.Head.Value; });
		for (const FGiver& G : Givers)
		{
			const FNpcRecord* Head = World.FindNpc(G.Head);
			FSimLocation* From = SimStock::Find(World, G.Home);
			FSimLocation* To = SimStock::Find(World, Request.Place);
			if (!Head || !From || !To) { continue; }
			const FHomeFood Food = CountHomeFood(World, *From);
			const int32 Want = S.GiftKgPerMouth * FMath::Max<int32>(1, To->Mouths);
			// Un refus ne compte que si l'aide etait possible : de quoi donner, ni affame, ni en plein deuil. Sinon, on passe au suivant.
			const int32 KeepKg = (int32)((int64)Food.Mouths * World.Economy.FoodGramsPerDay * S.GiverKeepsDays / 1000);
			const bool bPossible = Food.TotalFreeKg - Want >= KeepKg && Head->Needs[(int32)ENeed::Hunger].ValueAt(World.Now) < 800
				&& EmotionLevel(World, *Head, EEmotion::Grief) < 500;
			if (!bPossible) { continue; }
			++World.CoupleStats.FoodAsked;
			const int32 Will = 500 + 8 * GetOpinion(World, G.Head, Request.Asker, World.Now)
				+ 3 * PersonalityAt(World, *Head, EPersonalityAxis::Loyalty)
				+ 3 * (ValueAt(World, *Head, ESimValue::Faith) - 50) - 4 * (ValueAt(World, *Head, ESimValue::Money) - 50) + TabooCost(World, *Head, ETaboo::RefuseHelp);
			if (Will < 500)
			{
				TabooBroken(World, G.Head, ETaboo::RefuseHelp);
				++World.CoupleStats.FoodRefused;
				MergeOpinion(World, Request.Asker, G.Head, EOpinionReason::RefusedHelp, S.RefusedValue, S.RefusedCap, (FSimTime)S.RefusedYears * SimTime::Year);
				const FLocationId Homes2[2] = { Request.Place, G.Home };
				for (const FLocationId& H : Homes2) { WitnessHome(World, H, EFactType::RefusedHelp, G.Head, Request.Asker.Value); }
				return;                                           // une demande par foyer et par nuit
			}
			int32 Given = 0;
			for (int32 c = 1; c < (int32)ECrop::Count && Given < Want; ++c)
			{
				Given += SimStock::Move(World, *From, *To, World.Eco.Crop[c], FMath::Min(Want - Given, Food.FreeKg[c]));
			}
			if (Given <= 0) { continue; }
			++World.CoupleStats.FoodGiven;
			World.CoupleStats.FoodKg += Given;
			const FLocationId Place = Request.Place;
			AddService(World, Request.Asker, G.Head, EServiceKind::Food, Given / 2 + (Request.Urgency >= 500 ? S.DangerWeight : 0));
			EmotionHelped(World, Place, G.Head);
			return;
		}
	}
}

void HomesToAsk(const FSimWorld& World, const FNpcRecord& Asker, TArray<FLocationId>& Out) { ServHomesToAsk(World, Asker, Out); }

bool ServicesOn(const FSimWorld& World) { return World.Bond.bEnabled && World.Bond.bServices && World.bDailyLifeEnabled; }

int32 ServiceImportance(const FSimService& S, FSimTime Now) { return (int32)S.Weight * 4 * ServLeftPerMille(S, Now) / 1000; }

static uint64 ServBit(FNpcId Id) { return 1ull << ((Id.Value * 0x9E3779B1u) >> 26); }
static void ServMark(FSimWorld& World, const FSimService& S)
{
	const int32* At = World.IndexById.Find(S.Owner.Value);
	if (!At) { return; }
	if (World.ServiceMask.Num() < World.Population.Num()) { World.ServiceMask.SetNumZeroed(World.Population.Num()); }
	World.ServiceMask[*At] |= ServBit(S.Helper);
}

int32 HelpedValue(const FSimWorld& World, FNpcId Owner, FNpcId Helper, FSimTime Now)
{
	if (World.Services.Num() == 0) { return 0; }
	const int32* At = World.IndexById.Find(Owner.Value);
	if (!At || !World.ServiceMask.IsValidIndex(*At) || !(World.ServiceMask[*At] & ServBit(Helper))) { return 0; }   // presque toujours
	const TArray<int32>* Mine = World.ServicesByOwner.Find(Owner.Value);
	if (!Mine) { return 0; }
	int32 Sum = 0;                                             // en milliemes de point
	for (const int32 P : *Mine)
	{
		const FSimService& S = World.Services[P];
		if (S.Helper == Helper) { Sum += (int32)S.Weight * 300 * ServLeftPerMille(S, Now) / 1000; }
	}
	return FMath::Min(World.Service.HelpedMax, Sum / 1000);
}

int32 CountServices(const FSimWorld& World, FNpcId Owner, int32& OutWeakest, int32& OutImportance)
{
	OutWeakest = INDEX_NONE;
	OutImportance = 0;
	int32 Count = 0;
	const TArray<int32>* Mine = World.ServicesByOwner.Find(Owner.Value);
	if (!Mine) { return 0; }
	for (const int32 P : *Mine)                                // ordre des ajouts : a egalite, le plus ancien sort
	{
		if (World.Services[P].Weight == 0) { continue; }
		++Count;
		const int32 I = ServiceImportance(World.Services[P], World.Now);
		if (OutWeakest == INDEX_NONE || I < OutImportance) { OutWeakest = P; OutImportance = I; }
	}
	return Count;
}

void ForgetService(FSimWorld& World, int32 Position)
{
	if (!World.Services.IsValidIndex(Position)) { return; }
	World.Services[Position].Weight = 0;
	if (TArray<int32>* Mine = World.ServicesByOwner.Find(World.Services[Position].Owner.Value)) { Mine->Remove(Position); }   // stable
}

void AddService(FSimWorld& World, FNpcId Owner, FNpcId Helper, EServiceKind Kind, int32 Weight)
{
	Weight = FMath::Clamp(Weight, 0, 100);
	if (!ServicesOn(World) || !Owner.IsValid() || !Helper.IsValid() || Owner == Helper || Weight == 0) { return; }
	if (Kind == EServiceKind::Food && World.Legends.bSeeded && GrainPlenty(World) < World.FeastRules.DearthBelow) { NoteExploit(World, Helper, EExploit::FedTheHungry); }   // phase 11D : il partage quand personne n'a rien
	const FServiceRules& Rules = World.Service;
	const int32 Today = ServToday(World);
	if (const TArray<int32>* Mine = World.ServicesByOwner.Find(Owner.Value))
	{
		for (const int32 P : *Mine)
		{
			FSimService& S = World.Services[P];
			if (S.Weight > 0 && S.Helper == Helper && S.Kind == (uint8)Kind && Today - S.Day <= Rules.MergeDays)
			{
				S.Weight = (uint8)FMath::Min(100, S.Weight + Weight);   // la meme moisson : un seul souvenir, plus fort
				S.Day = Today;
				return;
			}
		}
	}
	FSimService New;
	New.Owner = Owner;
	New.Helper = Helper;
	New.Day = Today;
	New.Kind = (uint8)Kind;
	New.Weight = (uint8)Weight;
	New.Fade = (uint8)FMath::Clamp(Rules.FadeYears, 1, 255);

	// Les places sont communes aux souvenirs : le plus faible des deux sort.
	int32 WeakService = INDEX_NONE, ServiceI = 0;
	int32 Count = CountServices(World, Owner, WeakService, ServiceI);
	int32 WeakMemory = INDEX_NONE, MemoryI = 0;
	if (const TArray<int32>* Memories = World.MemoriesByOwner.Find(Owner.Value))
	{
		for (const int32 P : *Memories)
		{
			if (World.Memories[P].bForgotten) { continue; }
			++Count;
			const int32 I = World.Memories[P].ImportanceAt(World.Now);
			if (WeakMemory == INDEX_NONE || I < MemoryI) { WeakMemory = P; MemoryI = I; }
		}
	}
	if (Count >= Rules.MemoryCapacity)
	{
		const bool bService = WeakService != INDEX_NONE && (WeakMemory == INDEX_NONE || ServiceI <= MemoryI);
		if (ServiceImportance(New, World.Now) < (bService ? ServiceI : MemoryI)) { return; }
		if (bService) { ForgetService(World, WeakService); }
		else if (WeakMemory != INDEX_NONE) { World.Memories[WeakMemory].bForgotten = true; }
	}
	const int32 Position = World.Services.Add(New);
	World.ServicesByOwner.FindOrAdd(Owner.Value).Add(Position);
	ServMark(World, New);
	++World.CoupleStats.Services;
	TalkOnService(World, Owner, Helper, Weight);                 // phase 8C : on pardonne un peu, et un grand service fait parler
}

void RebuildServiceIndex(FSimWorld& World)
{
	World.ServicesByOwner.Reset();
	World.ServiceMask.Reset();
	for (int32 P = 0; P < World.Services.Num(); ++P)
	{
		if (World.Services[P].Weight > 0) { World.ServicesByOwner.FindOrAdd(World.Services[P].Owner.Value).Add(P); ServMark(World, World.Services[P]); }
	}
}

void CompactServices(FSimWorld& World)
{
	const FSimTime Now = World.Now;
	World.Services.RemoveAll([&World, Now](const FSimService& S)     // stable
		{
			const FNpcRecord* Owner = World.FindNpc(S.Owner);
			return ServLeftPerMille(S, Now) == 0 || !Owner || !Owner->State.bAlive;
		});
	RebuildServiceIndex(World);
}

void ServiceFieldHelp(FSimWorld& World, FLocationId FieldHome, FNpcId Helper, int32 Minutes)
{
	if (!ServicesOn(World) || Minutes <= 0) { return; }
	const FSimLocation* Home = FindLocation(World, FieldHome);
	const FNpcId Head = HouseholdHead(World, FieldHome);
	if (!Home || !Head.IsValid()) { return; }
	const bool bDanger = World.Eco.IsReady() && CountHomeFood(World, *Home).DaysLeft < World.Service.DangerFoodDays;
	AddService(World, Head, Helper, EServiceKind::Harvest, FMath::Max(1, Minutes * World.Service.WeightPerHour / 60) + (bDanger ? World.Service.DangerWeight : 0));
}

void ServicesVillageDay(FSimWorld& World)
{
	World.HelpRequests.Reset();
	if (!ServicesOn(World) || !World.Eco.IsReady()) { return; }
	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_Services);
	const FServiceRules& S = World.Service;
	FServHeads Heads(World);
	const int64 GrainPrice = HallPrice(World, World.Eco.Crop[(int32)ECrop::Wheat]);
	for (const FSimLocation& L : World.Locations)
	{
		if (L.Kind != ELocationKind::House || L.Mouths == 0) { continue; }
		const int32 Want = S.GiftKgPerMouth * L.Mouths;
		if (L.Money >= Want * GrainPrice) { continue; }          // il peut acheter : il n'est pas dans le besoin
		const FHomeFood Food = CountHomeFood(World, L);
		if (Food.DaysLeft >= S.FoodRequestDays) { continue; }
		FSimHelpRequest R;
		R.Kind = EServiceKind::Food;
		R.Asker = Heads.Of(L.Id);
		R.Place = L.Id;
		R.Urgency = 1000 * (S.FoodRequestDays - Food.DaysLeft) / FMath::Max(1, S.FoodRequestDays);
		if (R.Asker.IsValid()) { World.HelpRequests.Add(R); }
	}
	// Les moissons en retard : le choix d'aider reste celui de FindFarmTask et de BondHelpPerMille ; la liste sert a les voir.
	const int32 Day = SimCalendar::ToDate(World.Now).DayOfYear;
	for (const FSimParcel& P : World.Parcels)
	{
		const FSimLocation* L = FindLocation(World, P.Home);
		if (!L || L->Mouths == 0 || FarmSoleFor(World, P, EFarmStep::Harvest, Day) == INDEX_NONE) { continue; }
		FSimHelpRequest R;
		R.Kind = EServiceKind::Harvest;
		R.Asker = Heads.Of(P.Home);
		R.Place = P.Place;
		R.Urgency = 500;
		if (R.Asker.IsValid()) { World.HelpRequests.Add(R); }
	}
	World.HelpRequests.Sort([](const FSimHelpRequest& A, const FSimHelpRequest& B)
		{
			return A.Kind != B.Kind ? A.Kind < B.Kind : A.Asker.Value != B.Asker.Value ? A.Asker.Value < B.Asker.Value : A.Place.Value < B.Place.Value;
		});
	const TArray<FSimHelpRequest> Requests = World.HelpRequests;   // copie : donner change le monde
	for (const FSimHelpRequest& R : Requests) { if (R.Kind == EServiceKind::Food) { ServAskFood(World, R, Heads); } }
}

const TCHAR* ServiceKindName(EServiceKind Kind)
{
	static const TCHAR* Names[] = { TEXT("moisson"), TEXT("nourriture"), TEXT("soin"), TEXT("hebergement"), TEXT("mediation"),
		TEXT("garde d'enfant"), TEXT("defense"), TEXT("recherche") };
	static_assert(UE_ARRAY_COUNT(Names) == (int32)EServiceKind::Count, "un nom par service");
	return (int32)Kind < (int32)EServiceKind::Count ? Names[(int32)Kind] : TEXT("?");
}

FArchive& operator<<(FArchive& Ar, FSimService& S)
{
	Ar << S.Owner; Ar << S.Helper; Ar << S.Day; Ar << S.Kind; Ar << S.Weight; Ar << S.Fade;
	return Ar;
}
