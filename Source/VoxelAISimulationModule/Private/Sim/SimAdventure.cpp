#include "Sim/SimAdventure.h"
#include "Sim/SimWorld.h"
#include "Sim/SimCalendar.h"
#include "Sim/SimArchive.h"
#include "Sim/SimConflict.h"
#include "Sim/SimCountry.h"
#include "Sim/SimCraft.h"
#include "Sim/SimEmotion.h"
#include "Sim/SimHire.h"
#include "Sim/SimInjury.h"
#include "Sim/SimJourney.h"
#include "Sim/SimJustice.h"
#include "Sim/SimLand.h"
#include "Sim/SimMarket.h"
#include "Sim/SimOutlaw.h"
#include "Sim/SimPlot.h"
#include "Sim/SimSocial.h"
#include "Sim/SimTown.h"
#include "Random/SimSeed.h"
#include "Algo/BinarySearch.h"

// Phase 10D : les aventuriers. Noms prefixes "Adv".
namespace
{
	constexpr int32 AdvOne = 1000;
	int32 AdvToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }

	int32 AdvDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
	{
		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Journey), 500 + Use);
		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
		return (int32)Rng.RangeInt(0, Max);
	}

	int32 AdvAt(const FSimWorld& World, FNpcId Npc) { return Algo::BinarySearchBy(World.Adventurers, Npc.Value, [](const FSimAdventurer& A) { return A.Npc.Value; }); }
	const FSimJobDef* AdvJob(const FSimWorld& World) { return World.Jobs.FindByPredicate([](const FSimJobDef& J) { return J.Name == TEXT("Adventurer"); }); }
	int64 AdvPrice(const FSimWorld& World, int32 Reference) { return FMath::Max<int64>(1, (int64)Reference * World.MarketLevel / AdvOne); }

	bool AdvReady(const FSimWorld& World, FNpcId Npc)
	{
		const FNpcRecord* R = World.FindNpc(Npc);
		return R && IsSimulatedNpc(*R) && !IsTravelling(World, Npc) && !FindHire(World, Npc) && !IsBedridden(World, Npc) && !FindHeld(World, Npc) && !FindOutlaw(World, Npc);
	}

	// Phase 11C : le groupe d'un aventurier est une ligne de World.Members, comme pour tous les autres groupes.
	uint32 AdvGroupOf(const FSimWorld& World, FNpcId Npc) { return GroupOf(World, Npc, EGroupKind::Adventurers); }
	void AdvEnter(FSimWorld& World, FNpcId Npc, uint32 Group)
	{
		const uint32 Old = AdvGroupOf(World, Npc);
		if (Old == Group) { return; }
		if (Old != 0) { LeaveGroup(World, Npc, Old); }
		FNpcId Founder;
		Founder.Value = Group;                                     // il porte le numero de celui qui l'a forme
		AddGroup(World, Group, EGroupKind::Adventurers, Founder, FLocationId());
		JoinGroup(World, Npc, Group);
	}
	int64 AdvGuildMoney(const FSimWorld& World) { const FSimGroup* G = FindGroupOfKind(World, EGroupKind::AdventurerGuild); return G ? G->Money : 0; }
	void AdvGuildAdd(FSimWorld& World, int64 Deniers)
	{
		const FSimGroup* G = FindGroupOfKind(World, EGroupKind::AdventurerGuild);
		const uint32 Id = G ? G->Id : AddGroup(World, NewGroupId(World), EGroupKind::AdventurerGuild, FNpcId(), FLocationId()).Id;
		FindGroup(World, Id)->Money += (int32)Deniers;
	}

	// Qui, dans ce groupe, peut y aller maintenant.
	TArray<FNpcId> AdvReadyOf(const FSimWorld& World, uint32 Group)
	{
		TArray<FNpcId> Out;
		for (const FSimAdventurer& A : World.Adventurers) { if (AdvGroupOf(World, A.Npc) == Group && AdvReady(World, A.Npc)) { Out.Add(A.Npc); } }
		return Out;
	}

	// Les groupes, le mieux vu d'abord : ce qu'ils ont tenu, moins ce qu'ils ont manque.
	TArray<uint32> AdvGroups(const FSimWorld& World)
	{
		TMap<uint32, int32> Name;
		TArray<uint32> Out;
		for (const FSimAdventurer& A : World.Adventurers)
		{
			const uint32 Mine = AdvGroupOf(World, A.Npc);
			Out.AddUnique(Mine);
			Name.FindOrAdd(Mine) += (int32)A.Kept - 2 * (int32)A.Failed;
		}
		Out.Sort([&Name](uint32 A, uint32 B) { const int32 NA = Name[A], NB = Name[B]; return NA != NB ? NA > NB : A < B; });
		return Out;
	}

	bool AdvBusy(const FSimWorld& World, uint32 Group) { return World.Contracts.ContainsByPredicate([Group](const FSimContract& C) { return C.Group == Group; }); }

	// De l'argent passe d'une caisse a une bourse. La guilde prend sa part.
	void AdvPay(FSimWorld& World, FLocationId From, FNpcId To, int64 Deniers)
	{
		const FNpcRecord* R = World.FindNpc(To);
		FSimLocation* A = SimStock::Find(World, From);
		FSimLocation* B = R ? SimStock::Find(World, R->State.Home) : nullptr;
		if (!A || !B || A == B) { return; }
		int64 Sum = FMath::Min(Deniers, FMath::Max<int64>(0, A->Money));
		if (Sum <= 0) { return; }
		World.AdventureStats.Paid += Sum;
		if (!World.Guild.Country.IsNone())
		{
			const int64 Share = Sum * World.Adventure.GuildShare / AdvOne;
			A->Money -= Share;
			AdvGuildAdd(World, Share);
			World.AdventureStats.GuildTook += Share;
			Sum -= Share;
		}
		PayMoney(*A, *B, Sum);
	}

	void AdvNote(FSimWorld& World, uint32 Group, EContract Kind, bool bKept)
	{
		(bKept ? World.AdventureStats.Kept : World.AdventureStats.Failed)[(int32)Kind]++;
		for (FSimAdventurer& A : World.Adventurers)
		{
			if (AdvGroupOf(World, A.Npc) != Group) { continue; }
			A.LastDay = AdvToday(World);
			uint16& Count = bKept ? A.Kept : A.Failed;
			Count = (uint16)FMath::Min<int32>(MAX_uint16, Count + 1);
		}
	}

	FLocationId AdvHomeOf(const FSimWorld& World, FNpcId Npc) { const FNpcRecord* R = World.FindNpc(Npc); return R ? R->State.Home : FLocationId(); }

	void AdvStory(FSimWorld& World, const FString& Text) { if (World.AdventureStats.Story.Len() < 700) { World.AdventureStats.Story += TEXT(" ") + Text; } }

	bool AdvHasSmallChild(const FSimWorld& World, FNpcId Npc)
	{
		const TArray<uint32>* Children = World.ChildrenByParent.Find(Npc.Value);
		if (!Children) { return false; }
		for (const uint32 C : *Children)
		{
			FNpcId Id;
			Id.Value = C;
			const FNpcRecord* R = World.FindNpc(Id);
			if (R && R->State.bAlive && R->GetAgeYears(World.Now) < 16) { return true; }
		}
		return false;
	}

	// Des metiers dont le village n'a qu'un ou deux.
	bool AdvIsNeeded(const FString& Job)
	{
		static const TCHAR* Names[] = { TEXT("Teacher"), TEXT("Healer"), TEXT("Priest"), TEXT("Innkeeper"), TEXT("Guard"), TEXT("Merchant"), TEXT("Miller"), TEXT("Smith") };
		for (const TCHAR* N : Names) { if (Job == N) { return true; } }
		return false;
	}

	// Rien ne le retient : ni charge, ni atelier a lui, ni terre a lui, ni petit enfant.
	bool AdvMay(const FSimWorld& World, FNpcId Npc)
	{
		const FNpcRecord* R = World.FindNpc(Npc);
		if (!R || !AdvReady(World, Npc) || FindAdventurer(World, Npc)) { return false; }
		const int32 Age = R->GetAgeYears(World.Now);
		if (Age < FMath::Max(16, World.Adventure.MinAge) || Age > World.Adventure.MaxAge) { return false; }
		// Un valet quitte sa place ; un maitre d'atelier, le prevot, ses gens, le seigneur, le maitre d'ecole, non.
		if (World.Shops.ContainsByPredicate([Npc](const FSimShop& S) { return S.Owner == Npc; })) { return false; }
		for (int32 o = 1; o < (int32)EOffice::Count; ++o) { if (FindOffice(World, (EOffice)o) == Npc) { return false; } }
		const FNpcRecord* Lord = World.FindNpc(World.Domain.Head);
		if (Lord && Lord->State.Home == R->State.Home) { return false; }
		const int32 At = (int32)R->State.Job.Value - 1;
		if (World.Jobs.IsValidIndex(At) && AdvIsNeeded(World.Jobs[At].Name)) { return false; }
		// La terre est au chef du foyer et a son conjoint. Le cadet de la ferme, lui, n'aura rien.
		const FNpcId Head = HouseholdHead(World, R->State.Home);
		if (FindParcel(World, R->State.Home) && (Npc == Head || R->State.Spouse == Head)) { return false; }
		return !AdvHasSmallChild(World, Npc);
	}

	// Avec qui ? Un groupe ou il reste de la place, et ou personne ne lui deplait.
	uint32 AdvPickGroup(const FSimWorld& World, FNpcId Npc)
	{
		uint32 Best = Npc.Value;                                   // personne : il commence seul
		int32 Most = 0;
		for (const uint32 Group : AdvGroups(World))
		{
			int32 Count = 0, Sum = 0, Worst = 0;
			for (const FSimAdventurer& A : World.Adventurers)
			{
				if (AdvGroupOf(World, A.Npc) != Group || A.Npc == Npc) { continue; }
				const int32 Like = FMath::Min(GetOpinion(World, Npc, A.Npc, World.Now), GetOpinion(World, A.Npc, Npc, World.Now));
				++Count;
				Sum += Like;
				Worst = FMath::Min(Worst, Like);
			}
			if (Count == 0 || Count >= World.Adventure.GroupMax || Worst < -10) { continue; }
			const int32 Score = 30 + Sum / Count;                  // a plusieurs, on trouve plus d'ouvrage
			if (Score > Most) { Most = Score; Best = Group; }
		}
		return Best;
	}

	// ---------- Les contrats du village ----------
	void AdvOfferHunt(FSimWorld& World, uint32 Group)
	{
		const TArray<FNpcId> Men = AdvReadyOf(World, Group);
		const FSimLocation* Hall = FindLocation(World, World.Eco.Hall);
		if (Men.Num() < World.Adventure.HuntGroupMin || !Hall) { return; }
		for (const FSimLocation& L : World.Locations)
		{
			if (L.Kind != ELocationKind::Camp) { continue; }
			int32 Band = 0, Seen = 0;
			for (const FSimOutlaw& O : World.Outlaws) { if (O.Camp == L.Id) { ++Band; Seen += O.SeenCount; } }
			const int64 Prize = AdvPrice(World, World.Adventure.HuntPrize) * Band;
			if (Band == 0 || Seen == 0 || Band > Men.Num() + 1 || Hall->Money < 4 * Prize) { continue; }   // on ne chasse que ce qu'on a vu, et pas a un contre deux
			if (World.Contracts.ContainsByPredicate([&L](const FSimContract& C) { return C.Kind == EContract::Hunt && C.Camp == L.Id; })) { continue; }
			FSimContract C;
			C.Kind = EContract::Hunt;
			C.Group = Group;
			C.Camp = L.Id;
			C.Price = (int32)Prize;
			C.Advance = (int32)(Prize * World.Adventure.AdvancePerMille / AdvOne);
			C.Day = AdvToday(World);
			C.DueDay = C.Day + 1 + AdvDraw(World, 1, Group, (uint64)C.Day, 5);
			World.Contracts.Add(C);
			++World.AdventureStats.Offered[(int32)EContract::Hunt];
			AdvPay(World, World.Eco.Hall, Men[0], C.Advance);
			return;
		}
	}

	void AdvOfferFind(FSimWorld& World, uint32 Group)
	{
		const TArray<FNpcId> Men = AdvReadyOf(World, Group);
		if (Men.Num() == 0) { return; }
		for (const FSimHiddenDeath& H : World.HiddenDeaths)       // pour le village : quelqu'un qui n'est pas rentre
		{
			const FNpcRecord* Lost = World.FindNpc(H.Npc);
			if (!Lost || AdvToday(World) - H.Day < 3) { continue; }
			if (World.Contracts.ContainsByPredicate([&H](const FSimContract& C) { return C.Kind == EContract::Find && C.Target == H.Npc; })) { continue; }
			const FNpcId Giver = HouseholdHead(World, Lost->State.Home);
			const FSimLocation* Home = FindLocation(World, Lost->State.Home);
			const int64 Prize = AdvPrice(World, World.Adventure.FindPrize);
			if (!Giver.IsValid() || Giver == H.Npc || !Home || Home->Money < 2 * Prize) { continue; }
			FSimContract C;
			C.Kind = EContract::Find;
			C.Group = Group;
			C.Giver = Giver;
			C.Target = H.Npc;
			C.Price = (int32)Prize;
			C.Advance = (int32)(Prize * World.Adventure.AdvancePerMille / AdvOne);
			C.Day = AdvToday(World);
			C.DueDay = C.Day + World.Adventure.FindDays;
			World.Contracts.Add(C);
			++World.AdventureStats.Offered[(int32)EContract::Find];
			AdvPay(World, Home->Id, Men[0], C.Advance);
			return;
		}
	}

	void AdvOfferLetter(FSimWorld& World, uint32 Group)
	{
		const TArray<FNpcId> Men = AdvReadyOf(World, Group);
		if (Men.Num() == 0 || World.Towns.Num() == 0 || !JourneysOn(World)) { return; }
		const int64 Price = AdvPrice(World, World.Adventure.LetterPrice);
		FNpcId Giver;
		for (const FNpcRecord& R : World.Population)
		{
			if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 18 || (int32)(R.Identity.Id.Value % 7) != AdvToday(World) % 7) { continue; }
			const FSimLocation* Home = FindLocation(World, R.State.Home);
			if (!Home || Home->Money < 10 * Price || FindAdventurer(World, R.Identity.Id)) { continue; }
			if (AdvDraw(World, 2, R.Identity.Id.Value, (uint64)AdvToday(World)) < World.Adventure.LettersPerMille) { Giver = R.Identity.Id; break; }
		}
		if (!Giver.IsValid()) { return; }
		const int32 Town = World.Towns[AdvDraw(World, 3, Giver.Value, (uint64)AdvToday(World), World.Towns.Num() - 1)].Id;
		if (!SendWalker(World, Men[0], Town)) { return; }
		FSimContract C;
		C.Kind = EContract::Letter;
		C.Group = Group;
		C.Giver = Giver;
		C.Target = Men[0];
		C.Price = (int32)Price;
		C.Advance = (int32)(Price * World.Adventure.AdvancePerMille / AdvOne);
		C.Day = AdvToday(World);
		C.DueDay = C.Day + 60;
		World.Contracts.Add(C);
		++World.AdventureStats.Offered[(int32)EContract::Letter];
		AdvPay(World, AdvHomeOf(World, Giver), Men[0], C.Advance);
	}

	// ---------- Le jour venu. Vrai : le contrat est fini ----------
	bool AdvHunt(FSimWorld& World, const FSimContract& C)
	{
		if (AdvToday(World) < C.DueDay) { return false; }
		TArray<FNpcId> Prey;
		for (const FSimOutlaw& O : World.Outlaws) { if (O.Camp == C.Camp) { Prey.Add(O.Npc); } }
		int32 Caught = 0;
		for (const FNpcId Man : AdvReadyOf(World, C.Group))
		{
			if (Prey.Num() == 0) { break; }
			const FNpcId Wanted = Prey.Pop();
			if (!IsAllowedTarget(World, Man, Wanted, EViolenceKind::Imprison)) { continue; }
			const EFightEnd End = FightNow(World, Man, Wanted, C.Camp, EFightIntent::Arrest, EFightWeapon::Knife, EFightWeapon::Stick, false);
			const FNpcRecord* R = World.FindNpc(Wanted);
			if (!R || !IsSimulatedNpc(*R)) { ++Caught; continue; }
			if (End == EFightEnd::BYielded || End == EFightEnd::BDown) { OutlawCaught(World, Wanted); ++Caught; }
		}
		World.AdventureStats.Outlaws += Caught;
		const int64 Won = FMath::Min<int64>(C.Price, AdvPrice(World, World.Adventure.HuntPrize) * Caught) - C.Advance;
		const TArray<FNpcId> After = AdvReadyOf(World, C.Group);
		for (const FNpcId Man : After) { AdvPay(World, World.Eco.Hall, Man, Won / After.Num()); }
		AdvNote(World, C.Group, EContract::Hunt, Caught > 0);
		if (Caught > 0 && After.Num() > 0) { NoteExploit(World, After[0], EExploit::BeatBand); }   // phase 11D
		AdvStory(World, FString::Printf(TEXT("Jour %d : le groupe de %u chasse la bande du camp %u pour %d deniers et ramene %d hors-la-loi."), AdvToday(World), C.Group, C.Camp.Value, C.Price, Caught));
		return true;
	}

	bool AdvFind(FSimWorld& World, const FSimContract& C)
	{
		const TArray<FNpcId> Men = AdvReadyOf(World, C.Group);
		if (!IsDeathHidden(World, C.Target)) { AdvNote(World, C.Group, EContract::Find, false); return true; }   // un autre l'a trouve
		if (Men.Num() > 0 && AdvDraw(World, 4, C.Target.Value, (uint64)AdvToday(World)) < World.Adventure.FindPerMille * Men.Num())
		{
			const FLocationId Purse = AdvHomeOf(World, C.Giver);
			if (World.Corpses.ContainsByPredicate([&C](const FSimCorpse& B) { return B.Npc == C.Target; })) { ExecuteCorpseFound(World, Men[0], C.Target); }
			else { RevealDeath(World, C.Target, Men[0]); }
			for (const FNpcId Man : Men) { AdvPay(World, Purse, Man, (C.Price - C.Advance) / Men.Num()); }
			AdvNote(World, C.Group, EContract::Find, true);
			AdvStory(World, FString::Printf(TEXT("Jour %d : %u demandait des nouvelles de %u ; %u retrouve son corps."), AdvToday(World), C.Giver.Value, C.Target.Value, Men[0].Value));
			return true;
		}
		if (AdvToday(World) < C.DueDay) { return false; }
		AdvNote(World, C.Group, EContract::Find, false);
		return true;
	}

	bool AdvLetter(FSimWorld& World, const FSimContract& C)
	{
		const FNpcRecord* R = World.FindNpc(C.Target);
		const FSimJourney* J = FindJourney(World, C.Target);
		const bool bLost = !R || !IsSimulatedNpc(*R);
		if (!bLost && J && J->State != EJourneyState::Selling) { return false; }
		if (!bLost) { AdvPay(World, AdvHomeOf(World, C.Giver), C.Target, C.Price - C.Advance); }
		AdvNote(World, C.Group, EContract::Letter, !bLost);
		return true;
	}

	void AdvGuild(FSimWorld& World)
	{
		FSimGuild& G = World.Guild;
		if (G.Country.IsNone())
		{
			if (!CountryOf(World).bAdventurerGuild || AdventurersInCountry(World) < World.Adventure.GuildFrom) { return; }
			int32 Best = INDEX_NONE;
			for (int32 i = 0; i < World.Towns.Num(); ++i) { if (World.Towns[i].Country == World.Country && (Best == INDEX_NONE || World.Towns[i].People > World.Towns[Best].People)) { Best = i; } }
			if (Best == INDEX_NONE) { return; }                    // pas de grande ville ou poser sa maison
			G.Country = World.Country;
			G.Town = World.Towns[Best].Id;
			G.SinceDay = AdvToday(World);
			AdvStory(World, FString::Printf(TEXT("Jour %d : %d aventuriers dans le pays ; la guilde ouvre sa maison a la ville %d."), G.SinceDay, AdventurersInCountry(World), G.Town));
		}
		// Les blesses : de quoi vivre pendant qu'ils sont couches.
		for (const FSimAdventurer& A : World.Adventurers)
		{
			if (!IsBedridden(World, A.Npc)) { continue; }
			FSimLocation* Home = SimStock::Find(World, AdvHomeOf(World, A.Npc));
			const int64 Help = FMath::Min(AdvGuildMoney(World), AdvPrice(World, World.Adventure.GuildHelp));
			if (!Home || Help <= 0 || Home->Money > 2 * Help) { continue; }
			AdvGuildAdd(World, -Help);
			Home->Money += Help;
			World.AdventureStats.GuildGave += Help;
		}
	}
}

// =====================================================================
//  Le devenir
// =====================================================================
bool AdventureOn(const FSimWorld& World) { return World.Adventure.bEnabled && TownsOn(World) && LabourerJob(World) != INDEX_NONE; }

const FSimAdventurer* FindAdventurer(const FSimWorld& World, FNpcId Npc)
{
	const int32 At = World.Adventurers.Num() > 0 ? AdvAt(World, Npc) : INDEX_NONE;
	return At != INDEX_NONE ? &World.Adventurers[At] : nullptr;
}

int32 AdventureScore(const FSimWorld& World, const FNpcRecord& R)
{
	const FSimLocation* Home = FindLocation(World, R.State.Home);
	int32 Score = 3 * FMath::Clamp(PersonalityAt(World, R, EPersonalityAxis::Courage), -100, 100);
	Score += !R.State.Spouse.IsValid() ? 100 : 0;                 // celibataire ou veuf
	Score += Home && Home->Mouths <= 1 ? 100 : 0;                 // et seul chez lui
	Score += EmotionLevel(World, R, EEmotion::Grief) >= 300 ? 200 : 0;
	Score += !World.ChildrenByParent.Contains(R.Identity.Id.Value) ? 80 : 0;
	return Score;
}

bool BecomeAdventurer(FSimWorld& World, FNpcId Npc)
{
	FNpcRecord* R = World.FindNpc(Npc);
	const FSimJobDef* Job = AdvJob(World);
	if (!Job || !AdvMay(World, Npc)) { return false; }
	FSimAdventurer A;
	A.Npc = Npc;
	const uint32 Group = AdvPickGroup(World, Npc);
	A.SinceDay = A.LastDay = AdvToday(World);
	World.Adventurers.Insert(A, Algo::LowerBoundBy(World.Adventurers, Npc.Value, [](const FSimAdventurer& X) { return X.Npc.Value; }));
	AdvEnter(World, Npc, Group);
	R->State.Job = Job->Id;
	++World.AdventureStats.Joined;
	return true;
}

int32 AdventurersInCountry(const FSimWorld& World)
{
	int64 People = 0;
	for (const FSimTown& T : World.Towns) { People += T.Country == World.Country ? T.People : 0; }
	return World.Adventurers.Num() + (int32)(People * World.Adventure.TownPerThousand / AdvOne);
}

// =====================================================================
//  L'escorte
// =====================================================================
void HireEscort(FSimWorld& World, FSimJourney& J, int32 Days)
{
	if (!AdventureOn(World) || World.Adventurers.Num() == 0) { return; }
	const FSimLocation* Cart = FindLocation(World, J.Cart);
	if (!Cart) { return; }
	int64 Worth = Cart->Money;
	for (const FSimStockLine& L : Cart->Stock) { if (L.GoodIndex.IsValid()) { Worth += (int64)L.Quantity * GoingPrice(World, L.GoodIndex); } }
	const int64 PerGuard = AdvPrice(World, World.Adventure.EscortPerDay) * Days;
	const int32 Want = (int32)FMath::Min<int64>(2, Worth * World.Adventure.EscortPerMille / AdvOne / FMath::Max<int64>(1, PerGuard));
	if (Want <= 0 || Cart->Money < PerGuard * Want / 2) { return; }
	for (const uint32 Group : AdvGroups(World))
	{
		const TArray<FNpcId> Men = AdvReadyOf(World, Group);
		if (Men.Num() == 0 || Men.Contains(J.Npc) || AdvBusy(World, Group)) { continue; }
		const int32 Count = FMath::Min(Want, Men.Num());
		FSimContract C;
		C.Kind = EContract::Escort;
		C.Group = Group;
		C.Giver = C.Target = J.Npc;
		C.Price = (int32)(PerGuard * Count);
		C.Advance = (int32)((int64)C.Price * World.Adventure.AdvancePerMille / AdvOne);
		C.Day = AdvToday(World);
		C.DueDay = C.Day + Days;
		World.Contracts.Add(C);
		++World.AdventureStats.Offered[(int32)EContract::Escort];
		for (int32 i = 0; i < Count; ++i)
		{
			J.Guards[i] = Men[i];
			AdvPay(World, J.Cart, Men[i], C.Advance / Count);
		}
		AdvStory(World, FString::Printf(TEXT("Jour %d : %u engage %d garde(s) du groupe de %u pour %d deniers, dont %d d'avance."), C.Day, J.Npc.Value, Count, Group, C.Price, C.Advance));
		return;
	}
}

void EndEscort(FSimWorld& World, const FSimJourney& J, bool bSafe)
{
	const int32 At = World.Contracts.IndexOfByPredicate([&J](const FSimContract& C) { return C.Kind == EContract::Escort && C.Target == J.Npc; });
	if (At == INDEX_NONE) { return; }
	const FSimContract C = World.Contracts[At];
	World.Contracts.RemoveAt(At);
	if (bSafe)
	{
		const int32 Count = FMath::Max(1, (J.Guards[0].IsValid() ? 1 : 0) + (J.Guards[1].IsValid() ? 1 : 0));
		const int64 Each = (C.Price - C.Advance) / Count;
		const FLocationId Home = AdvHomeOf(World, J.Npc);
		for (const FNpcId G : J.Guards)
		{
			const FNpcRecord* R = World.FindNpc(G);
			if (!R || !IsSimulatedNpc(*R)) { continue; }
			const FSimLocation* Cart = FindLocation(World, J.Cart);
			const int64 There = FMath::Clamp<int64>((Cart ? Cart->Money : 0) - J.HallMoney, 0, Each);   // jamais avec l'argent du domaine
			AdvPay(World, J.Cart, G, There);
			AdvPay(World, Home, G, Each - There);
		}
	}
	AdvNote(World, C.Group, EContract::Escort, bSafe);
}

// =====================================================================
//  Chaque nuit
// =====================================================================
void AdventureVillageDay(FSimWorld& World)
{
	if (!AdventureOn(World)) { return; }
	const int32 Today = AdvToday(World);
	const FSimJobDef* Job = AdvJob(World);
	if (!Job) { return; }
	// 1) Les morts, les partis, et ceux qui ont pris un autre metier.
	for (int32 i = World.Adventurers.Num() - 1; i >= 0; --i)
	{
		const FSimAdventurer A = World.Adventurers[i];
		FNpcRecord* R = World.FindNpc(A.Npc);
		const bool bGone = !R || !IsSimulatedNpc(*R) || FindOutlaw(World, A.Npc);
		const bool bTired = !bGone && !IsTravelling(World, A.Npc) && (Today - A.LastDay > World.Adventure.IdleDays || R->GetAgeYears(World.Now) > World.Adventure.MaxAge);
		if (!bGone && !bTired && R->State.Job == Job->Id) { continue; }
		if (bGone && R && !R->State.bAlive)
		{
			++World.AdventureStats.Dead;
			FSimLocation* Home = SimStock::Find(World, R->State.Home);   // la guilde aide la veuve
			const int64 Help = FMath::Min(AdvGuildMoney(World), 2 * AdvPrice(World, World.Adventure.GuildHelp));
			if (Home && Home->Mouths > 0 && Help > 0) { AdvGuildAdd(World, -Help); Home->Money += Help; World.AdventureStats.GuildGave += Help; }
		}
		else { ++World.AdventureStats.LeftIt; }
		if (bTired && R->State.Job == Job->Id) { R->State.Job = World.Jobs[LabourerJob(World)].Id; }
		LeaveGroup(World, A.Npc, AdvGroupOf(World, A.Npc));
		World.Adventurers.RemoveAt(i);
	}
	// 2) Une fois par mois, l'envie de partir.
	if (SimCalendar::ToDate(World.Now).DayOfMonth == 1)
	{
		TArray<FNpcId> Who;
		for (const FNpcRecord& R : World.Population)
		{
			if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 18 || AdventureScore(World, R) < World.Adventure.JoinScore) { continue; }
			if (AdvDraw(World, 5, R.Identity.Id.Value, (uint64)Today) < World.Adventure.JoinPerMille) { Who.Add(R.Identity.Id); }
		}
		for (const FNpcId Id : Who) { BecomeAdventurer(World, Id); }
		// Celui qui est reste seul regarde de nouveau autour de lui.
		for (int32 i = 0; i < World.Adventurers.Num(); ++i)
		{
			const FSimAdventurer A = World.Adventurers[i];
			const uint32 Mine = AdvGroupOf(World, A.Npc);
			const bool bAlone = !World.Adventurers.ContainsByPredicate([&World, &A, Mine](const FSimAdventurer& B) { return B.Npc != A.Npc && AdvGroupOf(World, B.Npc) == Mine; });
			if (bAlone && !AdvBusy(World, Mine)) { AdvEnter(World, A.Npc, AdvPickGroup(World, A.Npc)); }
		}
	}
	// 3) Les contrats en cours.
	for (int32 i = 0; i < World.Contracts.Num(); )
	{
		const FSimContract C = World.Contracts[i];
		const bool bNobody = !World.Adventurers.ContainsByPredicate([&World, &C](const FSimAdventurer& A) { return AdvGroupOf(World, A.Npc) == C.Group; });
		bool bDone = bNobody;                                      // plus personne pour le tenir : l'avance est perdue
		if (bNobody) { ++World.AdventureStats.Failed[(int32)C.Kind]; }
		else if (C.Kind == EContract::Escort) { if (!FindJourney(World, C.Target)) { AdvNote(World, C.Group, C.Kind, false); bDone = true; } }   // regle par le voyage lui-meme
		else { bDone = C.Kind == EContract::Hunt ? AdvHunt(World, C) : C.Kind == EContract::Find ? AdvFind(World, C) : AdvLetter(World, C); }
		if (bDone) { World.Contracts.RemoveAt(i); } else { ++i; }
	}
	// 4) Les groupes libres cherchent de l'ouvrage. Un contrat a la fois.
	for (const uint32 Group : AdvGroups(World))
	{
		if (!AdvBusy(World, Group)) { AdvOfferHunt(World, Group); }
		if (!AdvBusy(World, Group)) { AdvOfferFind(World, Group); }
		if (!AdvBusy(World, Group)) { AdvOfferLetter(World, Group); }
	}
	if (Today % 7 == 0) { AdvGuild(World); }
}

// =====================================================================
//  Texte, controle, sauvegarde
// =====================================================================
const TCHAR* ContractName(EContract Kind)
{
	static const TCHAR* Names[] = { TEXT("escorte"), TEXT("chasse"), TEXT("recherche"), TEXT("lettre") };
	return (int32)Kind < (int32)EContract::Count ? Names[(int32)Kind] : TEXT("?");
}

FString DescribeAdventure(const FSimWorld& World)
{
	const FAdventureStats& S = World.AdventureStats;
	FString Text = FString::Printf(TEXT("Aventuriers : %d ici en %d groupe(s), %d dans le pays ; engages %lld, partis %lld, morts %lld ; contrats"),
		World.Adventurers.Num(), AdvGroups(World).Num(), AdventurersInCountry(World), (long long)S.Joined, (long long)S.LeftIt, (long long)S.Dead);
	for (int32 k = 0; k < (int32)EContract::Count; ++k)
	{
		Text += FString::Printf(TEXT(" %s %lld (tenus %lld, manques %lld)"), ContractName((EContract)k), (long long)S.Offered[k], (long long)S.Kept[k], (long long)S.Failed[k]);
	}
	Text += FString::Printf(TEXT(" ; paye %lld deniers, %lld hors-la-loi pris. "), (long long)S.Paid, (long long)S.Outlaws);
	Text += World.Guild.Country.IsNone() ? FString(TEXT("Pas de guilde.")) : FString::Printf(TEXT("Guilde de %s a la ville %d : caisse %lld, pris %lld, donne %lld."),
		*World.Guild.Country.ToString(), World.Guild.Town, (long long)AdvGuildMoney(World), (long long)S.GuildTook, (long long)S.GuildGave);
	int32 Free = 0, Tempted = 0, Best = -1000;
	for (const FNpcRecord& R : World.Population)
	{
		if (!IsSimulatedNpc(R) || !AdvMay(World, R.Identity.Id)) { continue; }
		const int32 Score = AdventureScore(World, R);
		++Free;
		Tempted += Score >= World.Adventure.JoinScore ? 1 : 0;
		Best = FMath::Max(Best, Score);
	}
	Text += FString::Printf(TEXT(" Rien ne retient %d personnes ; %d y pensent (il faut %d ; le plus tente : %d)."), Free, Tempted, World.Adventure.JoinScore, Best);
	return Text + S.Story;
}

bool ValidateAdventure(const FSimWorld& World, FString& OutError)
{
	for (int32 i = 0; i < World.Adventurers.Num(); ++i)
	{
		const FNpcRecord* R = World.FindNpc(World.Adventurers[i].Npc);
		if (i > 0 && World.Adventurers[i - 1].Npc.Value >= World.Adventurers[i].Npc.Value) { OutError = TEXT("Aventuriers : ordre ou doublon"); return false; }
		if (!R || (R->State.bAlive && R->GetAgeYears(World.Now) < 16)) { OutError = TEXT("Aventuriers : inconnu, ou moins de seize ans"); return false; }
	}
	for (const FSimContract& C : World.Contracts) { if (C.Price < C.Advance || C.Advance < 0 || C.Kind >= EContract::Count) { OutError = TEXT("Contrat impossible"); return false; } }
	if (AdvGuildMoney(World) < 0) { OutError = TEXT("La caisse de la guilde est sous zero"); return false; }
	return true;
}

void SerializeAdventureBlock(FArchive& Ar, FSimWorld& World)
{
	int32 People = World.Adventurers.Num(), Num = World.Contracts.Num(), Allies = World.Guild.Allies.Num();
	Ar << People << Num << Allies;
	if (Ar.IsLoading())
	{
		if (People < 0 || People > 1000000 || Num < 0 || Num > 100000 || Allies < 0 || Allies > 1000) { Ar.SetError(); return; }
		World.Adventurers.Reset();
		World.Adventurers.SetNum(People);
		World.Contracts.Reset();
		World.Contracts.SetNum(Num);
		World.Guild = FSimGuild();
		World.Guild.Allies.SetNum(Allies);
	}
	// Le format de la phase 10 ne change pas. Une ancienne partie retrouve donc ses groupes ici ; une partie de la 11C les relit ensuite dans son bloc.
	if (Ar.IsLoading()) { ResetSociety(World); }
	for (FSimAdventurer& A : World.Adventurers)
	{
		uint32 Group = Ar.IsSaving() ? AdvGroupOf(World, A.Npc) : 0;
		Ar << A.Npc << Group << A.SinceDay << A.LastDay << A.Kept << A.Failed;
		if (Ar.IsLoading() && !Ar.IsError() && Group != 0) { AdvEnter(World, A.Npc, Group); }
	}
	for (FSimContract& C : World.Contracts)
	{
		uint8 Kind = (uint8)C.Kind;
		Ar << Kind << C.Group << C.Giver << C.Target << C.Camp << C.Price << C.Advance << C.Day << C.DueDay;
		if (Ar.IsLoading()) { C.Kind = (EContract)Kind; }
	}
	SimArchive::SerializeName(Ar, World.Guild.Country);
	int64 GuildMoney = AdvGuildMoney(World);
	Ar << World.Guild.Town << World.Guild.SinceDay << GuildMoney;
	if (Ar.IsLoading() && !Ar.IsError() && GuildMoney > 0) { AdvGuildAdd(World, GuildMoney); }
	for (FName& N : World.Guild.Allies) { SimArchive::SerializeName(Ar, N); }
}
