#include "Sim/SimFire.h"
#include "Sim/SimWorld.h"
#include "Sim/SimConflict.h"
#include "Sim/SimInjury.h"
#include "Sim/SimHealth.h"
#include "Sim/SimBond.h"
#include "Sim/SimCouple.h"
#include "Sim/SimEmotion.h"
#include "Sim/SimTenure.h"
#include "Random/SimSeed.h"
#include "Algo/BinarySearch.h"

// Phase 9A : le feu. Noms prefixes "Fir".
namespace
{
	int32 FirToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }

	int32 FirDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
	{
		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Conflict), 300 + Use);
		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
		return (int32)Rng.RangeInt(0, Max);
	}

	int32 FirLower(const FSimWorld& World, FLocationId Home) { return Algo::LowerBoundBy(World.BurntHouses, Home.Value, [](const FSimBurntHouse& H) { return H.Home.Value; }); }

	int32 FirMeters(const FSimLocation& A, const FSimLocation& B)
	{
		return FMath::Abs(A.PositionMeters.X - B.PositionMeters.X) + FMath::Abs(A.PositionMeters.Y - B.PositionMeters.Y);
	}

	// Chez qui ? Le foyer voisin ou proche que le chef aime le plus. Jamais une maison brulee.
	FLocationId FirHost(const FSimWorld& World, FLocationId Home, FNpcId Head)
	{
		FLocationId Best;
		int32 BestOpinion = MIN_int32;
		for (const FNpcRecord& R : World.Population)
		{
			if (!IsSimulatedNpc(R) || R.State.Home == Home || !R.State.Home.IsValid() || R.GetAgeYears(World.Now) < 18 || FindBurntHouse(World, R.State.Home)) { continue; }
			const FSimLocation* L = FindLocation(World, R.State.Home);
			if (!L || L->Kind != ELocationKind::House) { continue; }
			const int32 O = GetOpinion(World, Head, R.Identity.Id, World.Now);
			if (O > BestOpinion || (O == BestOpinion && R.State.Home.Value < Best.Value)) { BestOpinion = O; Best = R.State.Home; }
		}
		return Best;
	}

	bool FirBurn(FSimWorld& World, FLocationId Home, bool bPeopleInside, int32 Depth)
	{
		const FFireRules& F = World.Conflict.Fire;
		FSimLocation* L = SimStock::Find(World, Home);
		if (!L || L->Kind != ELocationKind::House || FindBurntHouse(World, Home)) { return false; }
		const uint64 Key = Home.Value, Day = (uint64)FirToday(World);
		const FNpcId Head = HouseholdHead(World, Home);

		// Les seaux : ceux d'a cote, s'ils ne detestent pas ce foyer.
		TArray<FNpcId, TInlineAllocator<16>> Helpers;
		for (const FNpcRecord& R : World.Population)
		{
			if (Helpers.Num() >= F.MaxHelpers) { break; }
			if (!IsSimulatedNpc(R) || R.State.Home == Home || R.GetAgeYears(World.Now) < 16 || R.GetAgeYears(World.Now) > 65 || IsBedridden(World, R.Identity.Id)) { continue; }
			const FSimLocation* Near = FindLocation(World, R.State.Home);
			if (!Near || FirMeters(*Near, *L) > F.HelpMeters || (Head.IsValid() && GetOpinion(World, R.Identity.Id, Head, World.Now) < F.HelpOpinion)) { continue; }
			Helpers.Add(R.Identity.Id);
		}
		World.FireStats.Helpers += Helpers.Num();
		int64 Loss = F.LossMin + FirDraw(World, 1, Key, Day, F.LossMax - F.LossMin);
		int64 Days = F.MinDays + FirDraw(World, 2, Key, Day, F.MaxDays - F.MinDays);
		const int32 Saved = FMath::Min(700, F.HelpPerMille * Helpers.Num());
		Loss = FMath::Max<int64>(F.LossMin, Loss * (1000 - Saved) / 1000);
		Days = FMath::Max<int64>(F.MinDays, Days * (1000 - Saved) / 1000);

		// Le stock. Les betes sortent, l'argent est en metal.
		TArray<TPair<FGoodIndex, int32>, TInlineAllocator<24>> Lost;
		for (const FSimStockLine& S : L->Stock)
		{
			const int32 N = (int32)((int64)S.Quantity * Loss / 1000);
			if (N > 0 && S.GoodIndex != World.Eco.Team) { Lost.Emplace(S.GoodIndex, N); }
		}
		for (const TPair<FGoodIndex, int32>& X : Lost) { World.FireStats.LostUnits += SimStock::Destroy(World, *L, X.Key, X.Value); }

		// Ceux qui dormaient dedans.
		if (bPeopleInside)
		{
			TArray<FNpcId, TInlineAllocator<12>> Inside;
			for (const FNpcRecord& R : World.Population)
			{
				if (IsInPlace(R, Home, World.Now)) { Inside.Add(R.Identity.Id); }
			}
			if (Inside.Num() > 0 && Helpers.Num() > 0)             // phase 11D : le plus courageux de ceux qui sont venus
			{
				FNpcId Bold = Helpers[0];
				for (const FNpcId H : Helpers) { if (PersonalityAt(World, *World.FindNpc(H), EPersonalityAxis::Courage) > PersonalityAt(World, *World.FindNpc(Bold), EPersonalityAxis::Courage)) { Bold = H; } }
				NoteExploit(World, Bold, EExploit::SavedFromFire);
			}
			for (const FNpcId Id : Inside)
			{
				const FNpcRecord* R = World.FindNpc(Id);
				const bool bFrail = R->GetAgeYears(World.Now) < 7 || IsBedridden(World, Id) || FindVisibleIllness(World, Id) != nullptr;
				if (bFrail && FirDraw(World, 3, Id.Value, Day) < F.KillFrailPerMille)
				{
					++World.FireStats.Dead;
					KillNpc(World, Id, EChronicleType::Fire);
					continue;
				}
				if (FirDraw(World, 4, Id.Value, Day) < (bFrail ? F.BurnFrailPerMille : F.BurnPerMille))
				{
					++World.FireStats.Burnt;
					AddInjury(World, Id, (EFightPart)FirDraw(World, 5, Id.Value, Day, 3), FirDraw(World, 6, Id.Value, Day) < 250 ? EWoundSeverity::Strong : EWoundSeverity::Light, EFightWeapon::Fire);
				}
			}
		}

		FSimBurntHouse H;
		H.Home = Home;
		H.StartMinute = (int32)(World.Now / 60);
		H.UntilDay = FirToday(World) + (int32)Days;
		H.LossPerMille = (int32)Loss;
		World.BurntHouses.Insert(H, FirLower(World, Home));      // d'abord : une maison brulee n'heberge personne
		const FNpcId NewHead = HouseholdHead(World, Home);       // le chef a pu mourir
		if (NewHead.IsValid())
		{
			const FLocationId Host = FirHost(World, Home, NewHead);
			World.BurntHouses[FirLower(World, Home)].Host = Host;
			if (Host.IsValid()) { AddService(World, NewHead, HouseholdHead(World, Host), EServiceKind::Hosting, 30); }
			for (const FNpcId Id : Helpers) { AddService(World, NewHead, Id, EServiceKind::Defence, 10); }
			AddFeeling(World, NewHead, EEmotion::Grief, 400, EFeelingCause::HouseBurnt, 0);
		}

		if (Depth < F.MaxSpread)
		{
			for (int32 i = 0; i < World.Locations.Num(); ++i)
			{
				if (World.Locations[i].Id == Home || World.Locations[i].Kind != ELocationKind::House || FirMeters(World.Locations[i], World.Locations[(int32)Home.Value - 1]) > F.SpreadMeters) { continue; }
				if (FirDraw(World, 7, SimSeed::Combine(Key, World.Locations[i].Id.Value), Day) >= F.SpreadPerMille) { continue; }
				if (FirBurn(World, World.Locations[i].Id, bPeopleInside, Depth + 1)) { ++World.FireStats.Spread; }   // feu volontaire : les cris ont fait sortir les voisins
			}
		}
		return true;
	}
}

const FSimBurntHouse* FindBurntHouse(const FSimWorld& World, FLocationId Home)
{
	if (World.BurntHouses.Num() == 0) { return nullptr; }
	const int32 At = FirLower(World, Home);
	return World.BurntHouses.IsValidIndex(At) && World.BurntHouses[At].Home == Home ? &World.BurntHouses[At] : nullptr;
}

bool IsHouseEmpty(const FSimWorld& World, FLocationId Home)
{
	for (const FNpcRecord& R : World.Population) { if (IsInPlace(R, Home, World.Now)) { return false; } }
	return true;
}

bool StartFire(FSimWorld& World, FLocationId Home, bool bPeopleInside) { return ConflictOn(World) && FirBurn(World, Home, bPeopleInside, 0); }

void LoseHome(FSimWorld& World, FLocationId Home, int32 UntilDay, int32 LossPerMille)
{
	const int32 At = FirLower(World, Home);
	if (World.BurntHouses.IsValidIndex(At) && World.BurntHouses[At].Home == Home)
	{
		World.BurntHouses[At].UntilDay = FMath::Max(World.BurntHouses[At].UntilDay, UntilDay);
		World.BurntHouses[At].LossPerMille = FMath::Max(World.BurntHouses[At].LossPerMille, LossPerMille);
		return;
	}
	FSimBurntHouse H;
	H.Home = Home;
	H.StartMinute = (int32)(World.Now / 60);
	H.UntilDay = UntilDay;
	H.LossPerMille = LossPerMille;
	World.BurntHouses.Insert(H, At);                             // d'abord : une maison par terre n'heberge personne
	const FNpcId Head = HouseholdHead(World, Home);
	if (!Head.IsValid()) { return; }
	const FLocationId Host = FirHost(World, Home, Head);
	World.BurntHouses[FirLower(World, Home)].Host = Host;
	if (Host.IsValid()) { AddService(World, Head, HouseholdHead(World, Host), EServiceKind::Hosting, 30); }
	AddFeeling(World, Head, EEmotion::Grief, 400, EFeelingCause::HomeLost, 0);
}

void FireVillageDay(FSimWorld& World)
{
	if (!ConflictOn(World)) { return; }
	const FFireRules& F = World.Conflict.Fire;
	const int32 Today = FirToday(World);
	World.FireStats.HomelessDays += World.BurntHouses.Num();
	World.BurntHouses.RemoveAll([Today](const FSimBurntHouse& H) { return Today >= H.UntilDay; });
	for (int32 k = 0; k < World.BurntHouses.Num(); ++k)
	{
		FSimBurntHouse& H = World.BurntHouses[k];
		const FSimLocation* Host = FindLocation(World, H.Host);
		if (Host && Host->Mouths > 0 && !FindBurntHouse(World, H.Host)) { continue; }
		const FNpcId Head = HouseholdHead(World, H.Home);
		H.Host = Head.IsValid() ? FirHost(World, H.Home, Head) : FLocationId();
	}
	if (!F.bAccidents) { return; }
	for (int32 i = 0; i < World.Locations.Num(); ++i)              // rien n'ajoute de lieu ici
	{
		if (World.Locations[i].Kind != ELocationKind::House || World.Locations[i].Mouths == 0) { continue; }
		if (FirDraw(World, 8, World.Locations[i].Id.Value, (uint64)Today, 365000000 - 1) >= F.AccidentPerHouseYear) { continue; }
		if (StartFire(World, World.Locations[i].Id, true)) { ++World.FireStats.Accidents; }
	}
}

bool ValidateFires(const FSimWorld& World, FString& OutError)
{
	for (int32 k = 0; k < World.BurntHouses.Num(); ++k)
	{
		const FSimBurntHouse& H = World.BurntHouses[k];
		if (!FindLocation(World, H.Home) || H.Home == H.Host || (k > 0 && World.BurntHouses[k - 1].Home.Value >= H.Home.Value)) { OutError = TEXT("maison brulee incoherente"); return false; }
	}
	return true;
}

FString DescribeFires(const FSimWorld& World)
{
	const FFireStats& S = World.FireStats;
	return FString::Printf(TEXT("Feux : %lld accidents, %lld volontaires, %lld gagnes par le voisin ; %lld brules, %lld morts, %lld sauveteurs ; %lld unites perdues ; %lld jours de maison perdue ; %d maisons inutilisables"),
		(long long)S.Accidents, (long long)S.Arsons, (long long)S.Spread, (long long)S.Burnt, (long long)S.Dead, (long long)S.Helpers, (long long)S.LostUnits, (long long)S.HomelessDays, World.BurntHouses.Num());
}

FArchive& operator<<(FArchive& Ar, FSimBurntHouse& H) { Ar << H.Home; Ar << H.Host; Ar << H.StartMinute; Ar << H.UntilDay; Ar << H.LossPerMille; return Ar; }
