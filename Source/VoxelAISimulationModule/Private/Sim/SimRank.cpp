#include "Sim/SimRank.h"
#include "Sim/SimSociety.h"
#include "Sim/SimWorld.h"
#include "Sim/SimBond.h"
#include "Sim/SimDebt.h"
#include "Sim/SimJustice.h"
#include "Sim/SimLord.h"
#include "Sim/SimRealm.h"

// Phase 11C : monter et tomber. Noms prefixes "Rnk". Une fois par an, une boucle sur les adultes.
namespace
{
	int32 RnkToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
	int32 RnkLower(const FSimWorld& World, FNpcId Id) { return Algo::LowerBoundBy(World.Ranks, Id.Value, [](const FSimRank& R) { return R.Npc.Value; }); }
	const FSimRank* RnkFind(const FSimWorld& World, FNpcId Id) { const int32 At = RnkLower(World, Id); return World.Ranks.IsValidIndex(At) && World.Ranks[At].Npc == Id ? &World.Ranks[At] : nullptr; }
	FSimRank& RnkLine(FSimWorld& World, FNpcId Id)
	{
		const int32 At = RnkLower(World, Id);
		if (!World.Ranks.IsValidIndex(At) || World.Ranks[At].Npc != Id) { FSimRank R; R.Npc = Id; R.SinceDay = RnkToday(World); World.Ranks.Insert(R, At); }
		return World.Ranks[At];
	}
	int64 RnkPurse(const FSimWorld& World, const FSimLocation& L) { return FMath::Max<int64>(1, (int64)World.Economy.StartPursePerMouth * FMath::Max(1, (int32)L.Mouths) * PriceLevel(World) / 1000); }

	bool RnkSentenced(const FSimWorld& World, FNpcId Id)
	{
		return World.Cases.ContainsByPredicate([&World, Id](const FSimCase& C) { return C.Accused == Id && C.Verdict == (uint8)EVerdict::Guilty && RnkToday(World) - C.OpenDay < 400; });
	}

	/** Par quelle voie il a les moyens cette annee. Le mariage n'en est pas une : on regarde ce que LUI fait, ou sa maison s'il la tient. */
	ERankPath RnkMeans(const FSimWorld& World, const FNpcRecord& R)
	{
		const FNpcId Id = R.Identity.Id;
		const FSimJobDef* Job = FindJob(World, R.State.Job);
		if (Job && Job->bClergy) { return ERankPath::Service; }
		if (World.Offices.ContainsByPredicate([Id](const FSimOffice& O) { return O.Npc == Id; }) || World.Assembly.Mayor == Id) { return ERankPath::Service; }
		const FSimLocation* Home = FindLocation(World, R.State.Home);
		if (Home && HouseholdHead(World, Home->Id) == Id && Home->Money >= World.Society.Rank.RichTimes * RnkPurse(World, *Home)) { return ERankPath::Fortune; }
		for (const FSimMember& M : MembershipsOf(World, Id)) { if (M.Role == (uint8)EGroupRole::Head) { const FSimGroup* G = FindGroup(World, M.Group); if (G && G->Kind <= (uint8)EGroupKind::School && G->Members >= 6) { return ERankPath::Merit; } } }
		return ERankPath::None;
	}

	EFallCause RnkBad(const FSimWorld& World, const FNpcRecord& R, bool bNotable)
	{
		const FNpcId Id = R.Identity.Id;
		const FSimLocation* Home = FindLocation(World, R.State.Home);
		if (RnkSentenced(World, Id)) { return EFallCause::Sentence; }
		if (!Home) { return EFallCause::None; }
		const int64 Purse = RnkPurse(World, *Home);
		if (DebtOfHome(World, Home->Id, false) > 2 * Purse) { return EFallCause::Debt; }
		if (bNotable) { if (Home->Money < Purse / 2 && CountHomeFood(World, *Home).DaysLeft < World.Society.Rank.RuinFoodDays) { return EFallCause::Ruin; } }
		// Sans rien : ni argent, ni terre, ni de quoi manger. Qui a son grain au grenier n'est pas demuni.
		else if (Home->Money < Purse * World.Society.Rank.PoorPerMille / 1000 && !FindParcel(World, Home->Id) && CountHomeFood(World, *Home).DaysLeft < World.Society.Rank.PoorFoodDays) { return EFallCause::Ruin; }
		if (bNotable && World.Domain.Head.IsValid() && World.Domain.Head != Id && GetOpinion(World, World.Domain.Head, Id, World.Now) <= -50) { return EFallCause::Disgrace; }
		return EFallCause::None;
	}

	void RnkFell(FSimWorld& World, const FNpcRecord& R, ERank From, EFallCause Why)
	{
		static const TCHAR* Causes[(int32)EFallCause::Count] = { TEXT("?"), TEXT("ses dettes"), TEXT("une condamnation"), TEXT("la ruine"), TEXT("la disgrace"), TEXT("aucun heritage") };
		++World.RankStats.FallBy[(int32)Why];
		if (From != ERank::Notable) { return; }
		++World.RankStats.Falls;
		++World.RankStats.NotableFallBy[(int32)Why];
		World.RankStats.Fall = FString::Printf(TEXT("jour %d : %u (%d ans) n'est plus %s. Cause : %s."), RnkToday(World), R.Identity.Id.Value, R.GetAgeYears(World.Now), RankName(World, ERank::Notable), Causes[(int32)Why]);
	}
}

ERank NextRank(const FRankRules& X, const FRankView& V)
{
	if (V.Rank > ERank::Notable) { return V.Rank; }                // gouverner ne vient pas d'ici : c'est une charge
	if (V.Bad >= X.FallYears) { return V.Rank == ERank::Notable ? ERank::Common : ERank::Destitute; }
	if (V.Rank == ERank::Destitute) { return V.Bad == 0 ? ERank::Common : V.Rank; }
	return V.Rank == ERank::Common && V.Good >= X.RiseYears && V.bFreePlace && V.bAgreed ? ERank::Notable : V.Rank;
}

ERank RankOf(const FSimWorld& World, const FNpcRecord& R)
{
	if (R.Identity.Id == World.Domain.Head) { return ERank::Ruling; }
	// Un enfant a le rang du parent le plus haut, tant que ce parent le tient.
	if (R.GetAgeYears(World.Now) < 16)
	{
		ERank Best = ERank::Destitute;
		bool bAny = false;
		for (const FNpcId P : { R.Identity.Father, R.Identity.Mother })
		{
			const FNpcRecord* PR = P.IsValid() ? World.FindNpc(P) : nullptr;
			if (PR && PR->State.bAlive && PR->GetAgeYears(World.Now) >= 16) { Best = FMath::Max(Best, RankOf(World, *PR)); bAny = true; }
		}
		return bAny ? Best : ERank::Common;
	}
	if (IsNoble(World, R)) { return ERank::Notable; }
	const FSimRank* L = RnkFind(World, R.Identity.Id);
	return L ? (ERank)L->Rank : ERank::Common;
}

void RankNewYear(FSimWorld& World)
{
	if (!SocietyOn(World)) { return; }
	const FRankRules& X = World.Society.Rank;
	World.Ranks.RemoveAll([&World](const FSimRank& L)
	{
		const FNpcRecord* R = World.FindNpc(L.Npc);
		if (R && IsSimulatedNpc(*R)) { return false; }
		World.RankStats.Died += L.Rank == (uint8)ERank::Notable ? 1 : 0;
		return true;
	});
	int32 Adults = 0, Notables = 0;
	for (const FNpcRecord& R : World.Population)
	{
		if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 16) { continue; }
		++Adults;
		Notables += RankOf(World, R) >= ERank::Notable ? 1 : 0;
	}
	World.RankStats.NotableYears += Notables;
	World.RankStats.CommonYears += Adults - Notables;
	const int32 Places = Adults * X.NotablePerMille / 1000;
	const FNpcId Judge = RoleHolder(World, WhoDecides(CountryOf(World).Regime, EMatter::LandAndTax));
	TArray<FNpcId> Old;
	for (const FSimRank& L : World.Ranks) { if (L.Rank == (uint8)ERank::Notable) { Old.Add(L.Npc); } }
	const bool bFirst = World.RankYear == 0;                       // la premiere annee, les places se remplissent sans attendre trois ans
	World.RankYear = RnkToday(World);
	for (const FNpcRecord& R : World.Population)
	{
		const FNpcId Id = R.Identity.Id;
		const int32 Age = IsSimulatedNpc(R) ? R.GetAgeYears(World.Now) : 0;
		if (Age < 16 || IsNoble(World, R)) { continue; }
		const FSimRank* Had = RnkFind(World, Id);
		const ERank Now = Had ? (ERank)Had->Rank : ERank::Common;
		const ERankPath Path = RnkMeans(World, R);
		EFallCause Why = RnkBad(World, R, Now == ERank::Notable);
		// Un cadet de bonne famille, sans terre, sans atelier, sans charge a 25 ans : il glisse.
		if (Why == EFallCause::None && Now == ERank::Notable && Had->Path == (uint8)ERankPath::Birth && Age >= X.YoungestAt && Path == ERankPath::None && HouseholdHead(World, R.State.Home) != Id) { Why = EFallCause::NoInheritance; }
		// A 16 ans, l'enfant d'un notable l'est encore, par naissance.
		bool bBorn = false;
		if (!Had && Age == 16)
		{
			for (const FNpcId P : { R.Identity.Father, R.Identity.Mother }) { const FNpcRecord* PR = P.IsValid() ? World.FindNpc(P) : nullptr; bBorn |= PR && IsSimulatedNpc(*PR) && RankOf(World, *PR) >= ERank::Notable; }
		}
		if (bBorn) { FSimRank& L = RnkLine(World, Id); L.Rank = (uint8)ERank::Notable; L.Path = (uint8)ERankPath::Birth; ++Notables; ++World.RankStats.Born; continue; }
		if (!Had && Path == ERankPath::None && Why == EFallCause::None) { continue; }   // le cas de presque tous : aucune ligne
		FSimRank& L = RnkLine(World, Id);
		L.Good = Path != ERankPath::None ? (uint8)FMath::Min(200, L.Good + 1) : 0;
		L.Bad = Why != EFallCause::None ? (uint8)FMath::Min(200, L.Bad + 1) : 0;
		FRankView V;
		V.Rank = Now;
		V.Good = bFirst && L.Good > 0 ? X.RiseYears : L.Good;
		V.Bad = L.Bad;
		V.bFreePlace = Notables < Places;
		V.bAgreed = !Judge.IsValid() || Judge == Id || GetOpinion(World, Judge, Id, World.Now) >= 0;
		const ERank Next = NextRank(X, V);
		if (Next != Now)
		{
			L.Rank = (uint8)Next; L.SinceDay = RnkToday(World); L.Bad = 0;
			if (Next < Now) { L.Good = 0; Notables -= Now == ERank::Notable ? 1 : 0; RnkFell(World, R, Now, Why); }
			else if (Next == ERank::Notable)
			{
				L.Path = (uint8)Path;
				++Notables;
				if (!bFirst)
				{
					++World.RankStats.Rises;
					static const TCHAR* Ways[(int32)ERankPath::Count] = { TEXT("?"), TEXT("la fortune"), TEXT("le merite"), TEXT("une charge"), TEXT("la naissance") };
					World.RankStats.Rise = FString::Printf(TEXT("jour %d : %u (%d ans) devient %s par %s, apres %d ans."), RnkToday(World), Id.Value, Age, RankName(World, ERank::Notable), Ways[(int32)Path], (int32)L.Good);
					for (const FNpcId O : Old) { if (O != Id && AreFriends(World, O, Id) == false) { MergeOpinion(World, O, Id, EOpinionReason::Envy, X.Scorn, FMath::Abs(X.Scorn), X.ScornDays * SimTime::Day); } }
				}
			}
		}
		if (L.Rank == (uint8)ERank::Common && L.Good == 0 && L.Bad == 0) { World.Ranks.RemoveAt(RnkLower(World, Id)); }
	}
}

const TCHAR* RankName(const FSimWorld& World, ERank Rank)
{
	// Le nom vient de qui decide des terres, jamais d'une comparaison de regime.
	const ERole By = WhoDecides(CountryOf(World).Regime, EMatter::LandAndTax);
	switch (Rank)
	{
	case ERank::Destitute: return TEXT("sans rien");
	case ERank::Notable:   return By == ERole::Council ? TEXT("conseiller") : By == ERole::Clergy ? TEXT("prelat") : By == ERole::FamilyHeads ? TEXT("chef de famille") : TEXT("notable");
	case ERank::Ruling:    return TEXT("maitre du lieu");
	case ERank::Sovereign: return TEXT("souverain");
	default:               return TEXT("du commun");
	}
}

FString FormatRankSheet(const FSimWorld& World, FNpcId Id)
{
	const FNpcRecord* R = World.FindNpc(Id);
	if (!R || !SocietyOn(World)) { return FString(); }
	const FRankRules& X = World.Society.Rank;
	const ERank Rank = RankOf(World, *R);
	const FSimRank* L = RnkFind(World, Id);
	FString Text = FString::Printf(TEXT("Rang : %s"), RankName(World, Rank));
	if (R->GetAgeYears(World.Now) < 16) { Text += TEXT(", celui de ses parents"); }
	else if (Rank == ERank::Common)
	{
		const ERankPath Path = RnkMeans(World, *R);
		const FSimLocation* Home = FindLocation(World, R->State.Home);
		if (Path == ERankPath::None && Home) { Text += FString::Printf(TEXT(" ; pour monter, il lui faut une charge, un groupe a mener, ou une bourse de %lld deniers (sa maison en a %lld)"), (long long)(X.RichTimes * RnkPurse(World, *Home)), (long long)Home->Money); }
		else { Text += FString::Printf(TEXT(" ; il en a les moyens depuis %d ans sur %d. Il faut aussi une place libre, et l'accord de qui decide"), L ? (int32)L->Good : 0, X.RiseYears); }
	}
	else if (Rank == ERank::Notable && RnkBad(World, *R, true) != EFallCause::None) { Text += TEXT(" ; il est en train de le perdre"); }
	Text += TEXT("\n");
	for (const FSimMember& M : MembershipsOf(World, Id))
	{
		const FSimGroup* G = FindGroup(World, M.Group);
		if (G) { Text += FString::Printf(TEXT("  Groupe %u : %s, %d membres ; loyaute %d%s\n"), G->Id, GroupKindName((EGroupKind)G->Kind), (int32)G->Members, (int32)M.Loyalty, G->Head == Id ? TEXT(" ; il le mene") : TEXT("")); }
	}
	return Text;
}

FString DescribeRanks(const FSimWorld& World)
{
	const FRankStats& S = World.RankStats;
	int32 Count[(int32)ERank::Count] = {};
	for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= 16) { ++Count[(int32)RankOf(World, R)]; } }
	return FString::Printf(TEXT("Rangs (adultes) : sans rien %d, commun %d, %s %d. Montees %d (%.2f pour 1000 communs par an), chutes %d (%.1f pour 1000 notables par an) : dette %d, peine %d, ruine %d, disgrace %d, sans heritage %d. Des seuls notables : dette %d, peine %d, ruine %d, disgrace %d, sans heritage %d ; %d le sont devenus a 16 ans, %d sont morts ou partis.\n  %s\n  %s"),
		Count[0], Count[1], RankName(World, ERank::Notable), Count[2], S.Rises, 1000.0 * S.Rises / FMath::Max<int64>(1, S.CommonYears), S.Falls, 1000.0 * S.Falls / FMath::Max<int64>(1, S.NotableYears),
		S.FallBy[1], S.FallBy[2], S.FallBy[3], S.FallBy[4], S.FallBy[5], S.NotableFallBy[1], S.NotableFallBy[2], S.NotableFallBy[3], S.NotableFallBy[4], S.NotableFallBy[5], S.Born, S.Died, *S.Rise, *S.Fall);
}

bool ValidateRanks(const FSimWorld& World, FString& OutError)
{
	for (int32 i = 0; i < World.Ranks.Num(); ++i)
	{
		if (World.Ranks[i].Rank > (uint8)ERank::Notable) { OutError = TEXT("Rangs : une charge ne s'ecrit pas ici"); return false; }
		if (i > 0 && World.Ranks[i - 1].Npc.Value >= World.Ranks[i].Npc.Value) { OutError = TEXT("Rangs : non tries"); return false; }
	}
	return true;
}

FArchive& operator<<(FArchive& Ar, FSimRank& R) { return Ar << R.Npc << R.SinceDay << R.Rank << R.Path << R.Good << R.Bad; }
