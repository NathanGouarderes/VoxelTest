#include "Sim/SimOutlaw.h"
#include "Sim/SimWorld.h"
#include "Sim/SimHealth.h"
#include "Sim/SimCalendar.h"
#include "Sim/SimConflict.h"
#include "Sim/SimDailyLife.h"
#include "Sim/SimEconomy.h"
#include "Sim/SimEmotion.h"
#include "Sim/SimInjury.h"
#include "Sim/SimJustice.h"
#include "Sim/SimLand.h"
#include "Sim/SimPlaces.h"
#include "Sim/SimSocial.h"
#include "Sim/SimTalk.h"
#include "Random/SimSeed.h"

// Phase 9C : hors-la-loi. Noms prefixes "Out".
namespace
{
	int32 OutToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }

	int32 OutDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
	{
		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Outlaw), Use);
		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
		return (int32)Rng.RangeInt(0, FMath::Max(0, Max));
	}

	int32 OutAt(const FSimWorld& World, FNpcId Npc) { return World.Outlaws.IndexOfByPredicate([Npc](const FSimOutlaw& O) { return O.Npc == Npc; }); }

	int32 OutBand(const FSimWorld& World, FLocationId Camp)
	{
		int32 N = 0;
		for (const FSimOutlaw& O : World.Outlaws) { N += O.Camp == Camp ? 1 : 0; }
		return N;
	}

	int32 OutMeals(const FSimWorld& World, FLocationId Where)
	{
		const FSimLocation* L = FindLocation(World, Where);
		int32 N = 0;
		if (!L) { return 0; }
		for (const FGoodIndex F : World.Eco.Foods) { N += SimStock::Count(*L, F); }
		for (int32 c = 1; c < (int32)ECrop::Count; ++c) { N += SimStock::Count(*L, World.Eco.Crop[c]); }   // un kilo de grain bouilli : un repas
		return N;
	}

	// Un camp vide sert encore. Sinon, un endroit libre dans les bois, loin de tout.
	FLocationId OutCamp(FSimWorld& World, const FNpcRecord& R)
	{
		const FOutlawRules& Rules = World.Outlaw;
		FLocationId Empty;
		for (const FSimLocation& L : World.Locations)
		{
			if (L.Kind != ELocationKind::Camp) { continue; }
			const int32 Band = OutBand(World, L.Id);
			if (Band == 0) { Empty = L.Id; continue; }
			// On ne le prend que si les deux y gagnent : une bouche de plus, mais des bras ; et personne ne le deteste.
			bool bWelcome = Band < Rules.BandMax && PersonalityAt(World, R, EPersonalityAxis::Sociability) > -50;
			for (const FSimOutlaw& O : World.Outlaws) { if (O.Camp == L.Id) { bWelcome &= GetOpinion(World, O.Npc, R.Identity.Id, World.Now) > -30 && GetOpinion(World, R.Identity.Id, O.Npc, World.Now) > -30; } }
			if (bWelcome) { ++World.OutlawStats.Joined; return L.Id; }
		}
		if (Empty.IsValid()) { return Empty; }
		const FSimLocation* Hall = FindLocation(World, World.Eco.Hall);
		if (!Hall) { return FLocationId(); }
		const FIntVector Center = Hall->PositionMeters;
		FIntVector Best = Center + FIntVector(Rules.CampMax, 0, 0);
		int64 Far = -1;
		for (int32 k = 0; k < Rules.CampTries; ++k)
		{
			const int32 X = OutDraw(World, 1, R.Identity.Id.Value, (uint64)k, 2 * Rules.CampMax) - Rules.CampMax, Y = OutDraw(World, 2, R.Identity.Id.Value, (uint64)k, 2 * Rules.CampMax) - Rules.CampMax;
			const int64 D2 = (int64)X * X + (int64)Y * Y;
			if (D2 < (int64)Rules.CampMin * Rules.CampMin || D2 > (int64)Rules.CampMax * Rules.CampMax) { continue; }
			const FIntVector P = Center + FIntVector(X, Y, 0);
			if (World.Land.IsValid())
			{
				const FSimLandCell* Cell = World.Land->Find(SimLand::CellOfMeters(P.X, P.Y));
				if (Cell && Cell->Use != ELandUse::Free) { continue; }   // ni champ, ni route, ni riviere
			}
			int64 Near = MAX_int64;
			for (const FSimLocation& L : World.Locations) { const int64 DX = L.PositionMeters.X - P.X, DY = L.PositionMeters.Y - P.Y; Near = FMath::Min(Near, DX * DX + DY * DY); }
			if (Near > Far) { Far = Near; Best = P; }
		}
		FSimLocation& L = World.Locations.AddDefaulted_GetRef();   // a la fin : l'Id d'un lieu est sa position
		L.Id.Value = (uint32)World.Locations.Num();
		L.Kind = ELocationKind::Camp;
		L.PositionMeters = Best;
		L.PlaceType = FName(TEXT("Camp"));
		L.PlaceTypeIndex = World.Catalog.IsValid() ? World.Catalog->FindPlaceType(L.PlaceType) : FPlaceTypeIndex();
		return L.Id;
	}

	// Il disparait de la simulation, vivant.
	void OutDepart(FSimWorld& World, FNpcId Npc, FLocationId PurseAt)
	{
		FNpcRecord* R = World.FindNpc(Npc);
		FSimLocation* Purse = SimStock::Find(World, PurseAt);
		if (Purse && Purse->Money > 0)
		{
			const int64 Share = Purse->Money / FMath::Max<int64>(1, Purse->Mouths);
			Purse->Money -= Share;
			World.MoneyAway += Share;
		}
		InterruptActivity(World, Npc);
		R = World.FindNpc(Npc);
		if (FSimLocation* Home = SimStock::Find(World, R->State.Home)) { Home->Mouths = Home->Mouths > 0 ? Home->Mouths - 1 : 0; }
		HealthOnLeave(World, R->Identity.Id);
		R->State.bPresent = false;
		R->State.Job = FJobId();
	}

	// Pris, ou rendu : il rentre dans le droit.
	void OutReturn(FSimWorld& World, FNpcId Npc, bool bJail)
	{
		const int32 At = OutAt(World, Npc);
		if (At == INDEX_NONE) { return; }
		const FSimOutlaw O = World.Outlaws[At];
		World.Outlaws.RemoveAt(At);
		SyncBands(World);                                          // phase 11C : il n'est plus de la bande
		InterruptActivity(World, Npc);
		FNpcRecord* R = World.FindNpc(Npc);
		SetHome(World, *R, O.OldHome);
		if (bJail) { HoldNpc(World, Npc, ESentence::Jail, 90, 0); return; }
		FSimActivityChoice Home;
		Home.Location = O.OldHome;
		Home.DurationMinutes = 60;
		BeginChosenActivity(World, Npc, Home);
	}

	// Les sergents le rattrapent-ils ?
	void OutChase(FSimWorld& World, FNpcId Npc)
	{
		FOutlawStats& S = World.OutlawStats;
		TArray<FNpcId, TInlineAllocator<8>> Men;
		for (const FSimOffice& O : World.Offices)
		{
			const FNpcRecord* R = World.FindNpc(O.Npc);
			if (O.Office != (uint8)EOffice::Judge && R && IsSimulatedNpc(*R) && !IsBedridden(World, O.Npc)) { Men.Add(O.Npc); }
		}
		const int32 At = OutAt(World, Npc);
		if (Men.Num() == 0 || At == INDEX_NONE) { return; }
		if (OutDraw(World, 3, Npc.Value, (uint64)OutToday(World)) >= World.Outlaw.ChaseBase + World.Outlaw.ChasePerSergeant * Men.Num()) { ++S.Escaped; return; }
		const FNpcId Man = Men[OutDraw(World, 4, Npc.Value, (uint64)OutToday(World), Men.Num() - 1)];
		const bool bKilled = World.Outlaws[At].bKilled != 0;
		if (!IsAllowedTarget(World, Man, Npc, EViolenceKind::Imprison)) { return; }
		const EFightEnd End = FightNow(World, Man, Npc, World.Outlaws[At].Camp, EFightIntent::Arrest, EFightWeapon::Stick, EFightWeapon::Stick, false);
		const FNpcRecord* R = World.FindNpc(Npc);
		if (!R || !IsSimulatedNpc(*R)) { return; }
		if (End == EFightEnd::None || End == EFightEnd::BFled || End == EFightEnd::AFled || End == EFightEnd::AYielded || End == EFightEnd::ADown || End == EFightEnd::ADead) { ++S.Escaped; return; }
		++S.Caught;
		OutReturn(World, Npc, true);
		if (bKilled) { NoteExploit(World, Man, EExploit::BeatBand); }   // phase 11D : il a ramene un tueur
		if (bKilled && IsAllowedTarget(World, Man, Npc, EViolenceKind::Execute)) { KillNpc(World, Npc, EChronicleType::Execution); }
	}

	// Chaque semaine : rester, partir, se rendre, ou livrer les autres.
	void OutWeek(FSimWorld& World, FNpcId Npc)
	{
		const FOutlawRules& Rules = World.Outlaw;
		FOutlawStats& S = World.OutlawStats;
		const FSimOutlaw O = World.Outlaws[OutAt(World, Npc)];
		const FNpcRecord* R = World.FindNpc(Npc);
		const int32 Today = OutToday(World);

		// Un proche lui porte a manger, en cachette. Si un voisin le voit, il le sait.
		if (FSimLocation* From = SimStock::Find(World, O.OldHome); From && From->Mouths > 0 && OutDraw(World, 5, Npc.Value, (uint64)Today) < Rules.HelpPerMille)
		{
			for (const FNpcRecord& K : World.Population)
			{
				if (K.State.Home != O.OldHome || !IsSimulatedNpc(K) || K.GetAgeYears(World.Now) < 16 || GetOpinion(World, K.Identity.Id, Npc, World.Now) < Rules.HelpOpinion || K.State.HungryDays > 0) { continue; }
				FSimLocation* Camp = SimStock::Find(World, O.Camp);
				int32 Given = 0;
				for (const FGoodIndex F : World.Eco.Foods) { if (Given < Rules.HelpPortions) { const int32 Have = SimStock::Count(*From, F); if (Have > 0) { Given += SimStock::Move(World, *From, *Camp, F, FMath::Min(Have / 2, Rules.HelpPortions - Given)); } } }
				if (Given <= 0) { break; }
				++S.Helped;
				const int32 h = (int32)O.OldHome.Value - 1;
				if (World.NeighboursOfLocation.IsValidIndex(h) && World.NeighboursOfLocation[h].Num() > 0 && OutDraw(World, 6, Npc.Value, (uint64)Today) < 100)
				{
					const FNpcId Seer = HouseholdHead(World, World.Locations[World.NeighboursOfLocation[h][0]].Id);
					if (Seer.IsValid()) { WitnessFact(World, Seer, EFactType::HelpsOutlaw, K.Identity.Id, Npc.Value, 800); }
				}
				break;
			}
		}

		const int32 Band = OutBand(World, O.Camp), Hungry = FMath::Min<int32>(R->State.HungryDays, 10);
		const int32 Stay = 500 + 20 * FMath::Min(10, OutMeals(World, O.Camp) / FMath::Max(1, 2 * Band)) + (Band > 1 ? 80 : 0);
		const int32 Leave = 300 + 2 * PersonalityAt(World, *R, EPersonalityAxis::Ambition) + 60 * Hungry;
		const int32 Yield = 100 + EmotionLevel(World, *R, EEmotion::Guilt) / 2 + 2 * ValueAt(World, *R, ESimValue::Honour) + 80 * Hungry - (O.bKilled ? 400 : 0);
		const int32 Betray = Band > 1 ? 250 - 3 * PersonalityAt(World, *R, EPersonalityAxis::Loyalty) - 2 * ValueAt(World, *R, ESimValue::Honour) + 40 * Hungry : MIN_int32;
		const int32 Doubt = OutDraw(World, 7, Npc.Value, (uint64)Today, 200);
		if (Stay >= FMath::Max3(Leave, Yield, Betray) + Doubt) { return; }
		if (Betray >= FMath::Max(Leave, Yield))
		{
			++S.Betrayed;
			++S.Pardoned;
			TArray<FNpcId, TInlineAllocator<8>> Mates;
			for (const FSimOutlaw& X : World.Outlaws) { if (X.Camp == O.Camp && X.Npc != Npc) { Mates.Add(X.Npc); } }
			OutReturn(World, Npc, false);
			for (const FNpcId M : Mates) { AddGrievance(World, M, Npc, EGrievanceCause::Threat, 600); OutChase(World, M); }
			return;
		}
		if (Yield >= Leave) { ++S.Surrendered; OutReturn(World, Npc, true); return; }
		++S.LeftLater;
		OutDepart(World, Npc, O.Camp);
		World.Outlaws[OutAt(World, Npc)].Camp = FLocationId();
		SyncBands(World);
	}
}

bool OutlawsOn(const FSimWorld& World) { return World.Outlaw.bEnabled && JusticeOn(World); }

const FSimOutlaw* FindOutlaw(const FSimWorld& World, FNpcId Npc)
{
	for (const FSimOutlaw& O : World.Outlaws) { if (O.Npc == Npc && O.Camp.IsValid()) { return &O; } }   // quelques lignes au pire
	return nullptr;
}

bool BanishNpc(FSimWorld& World, FNpcId Npc, bool bKilled)
{
	FNpcRecord* R = World.FindNpc(Npc);
	if (!OutlawsOn(World) || !R || !IsSimulatedNpc(*R) || OutAt(World, Npc) != INDEX_NONE || !World.Eco.Hall.IsValid()) { return false; }
	const FOutlawRules& Rules = World.Outlaw;
	FOutlawStats& S = World.OutlawStats;
	++S.Banished;
	World.Sentences.RemoveAll([Npc](const FSimSentence& X) { return X.Npc == Npc; });

	int32 Kin = 0;
	TArray<FNpcId> Told;
	for (const FNpcRecord& O : World.Population)
	{
		const FNpcId Id = O.Identity.Id;
		if (!IsSimulatedNpc(O) || Id == Npc || O.GetAgeYears(World.Now) < 16) { continue; }
		Kin += GetOpinion(World, Id, Npc, World.Now) >= Rules.HelpOpinion ? 1 : 0;
		if (Told.Num() < 60 && FamiliarityPerMille(World, Id, Npc) >= 1000) { Told.Add(Id); }
	}
	for (const FSimOffice& O : World.Offices) { Told.AddUnique(O.Npc); }
	for (const FNpcId Id : Told) { if (Id != Npc) { WitnessFact(World, Id, EFactType::Outlaw, Npc, 0, 900); } }

	const int32 Stay = Rules.StayBase + Rules.StayPerKin * FMath::Min(4, Kin) + PersonalityAt(World, *R, EPersonalityAxis::Loyalty);
	const int32 Leave = Rules.LeaveBase + 2 * PersonalityAt(World, *R, EPersonalityAxis::Ambition) + PersonalityAt(World, *R, EPersonalityAxis::Courage);
	FSimOutlaw O;
	O.Npc = Npc;
	O.OldHome = R->State.Home;
	O.SinceDay = OutToday(World);
	O.bKilled = bKilled ? 1 : 0;
	if (Stay >= Leave) { O.Camp = OutCamp(World, *R); }
	if (!O.Camp.IsValid())
	{
		++S.Left;
		OutDepart(World, Npc, O.OldHome);
		World.Outlaws.Add(O);
		return true;
	}
	++S.Stayed;
	InterruptActivity(World, Npc);
	R = World.FindNpc(Npc);
	FSimLocation* From = SimStock::Find(World, O.OldHome);       // OutCamp a pu deplacer le tableau des lieux
	FSimLocation* To = SimStock::Find(World, O.Camp);
	if (From && To && From->Money > 0) { PayMoney(*From, *To, From->Money / FMath::Max<int64>(1, From->Mouths)); }
	SetHome(World, *R, O.Camp);
	R->State.Job = FJobId();                                     // plus de solde ni d'atelier
	World.Outlaws.Add(O);
	SyncBands(World);
	BeginChosenActivity(World, Npc, OutlawActivity(World, *World.FindNpc(Npc)));
	return true;
}

FSimActivityChoice OutlawActivity(const FSimWorld& World, const FNpcRecord& R)
{
	const FSimOutlaw* O = FindOutlaw(World, R.Identity.Id);
	const int32 Hour = (int32)((World.Now % SimTime::Day) / 3600);
	FSimActivityChoice C;
	C.Location = O ? O->Camp : R.State.Home;
	if (Hour >= 6 && Hour < 21)
	{
		C.Type = ENpcActivity::Forage;
		C.DurationMinutes = FMath::Min(World.Outlaw.ForageMinutes, (21 - Hour) * 60);
		return C;
	}
	C.Type = ENpcActivity::Sleep;
	C.DurationMinutes = (Hour >= 21 ? 30 - Hour : 6 - Hour) * 60;
	// La nuit, le ventre vide : il descend au village, chez ceux qu'il connait.
	const int32 h = O ? (int32)O->OldHome.Value - 1 : INDEX_NONE;
	if (O && World.NeighboursOfLocation.IsValidIndex(h) && World.NeighboursOfLocation[h].Num() > 0 && R.State.Activity.Type != ENpcActivity::Steal && Hour != 5
		&& OutMeals(World, O->Camp) < 4 * OutBand(World, O->Camp) && OutDraw(World, 8, R.Identity.Id.Value, (uint64)(World.Now / 3600)) < World.Outlaw.NightTheft)
	{
		const TArray<int32>& Near = World.NeighboursOfLocation[h];
		C.Type = ENpcActivity::Steal;
		C.Location = World.Locations[Near[OutDraw(World, 9, R.Identity.Id.Value, (uint64)OutToday(World), Near.Num() - 1)]].Id;
		C.DurationMinutes = World.Conflict.Theft.Minutes;
	}
	return C;
}

int32 OutlawForageEnd(FSimWorld& World, FNpcId Npc)
{
	const FSimOutlaw* O = FindOutlaw(World, Npc);
	FNpcRecord* R = World.FindNpc(Npc);
	FSimLocation* Camp = O ? SimStock::Find(World, O->Camp) : nullptr;
	if (!R || !Camp || World.Eco.Foods.Num() == 0) { return 0; }
	const int32 Month = SimCalendar::ToDate(World.Now).Month;
	const bool bWinter = Month >= 11 || Month <= 2;
	const int32 Got = OutDraw(World, 10, Npc.Value, (uint64)(World.Now / 60), bWinter ? World.Outlaw.ForageWinter : World.Outlaw.ForageSummer);
	if (Got > 0) { SimStock::Produce(World, *Camp, World.Eco.Foods[0], Got); World.OutlawStats.Foraged += Got; }
	FNpcNeed& Hunger = R->Needs[(int32)ENeed::Hunger];
	if (Hunger.ValueAt(World.Now) < 400) { return Got; }
	bool bAte = false;
	for (const FGoodIndex F : World.Eco.Foods) { bAte = bAte || SimStock::Consume(World, *Camp, F, 1) > 0; }
	for (int32 c = 1; c < (int32)ECrop::Count; ++c) { bAte = bAte || (World.Eco.Crop[c].IsValid() && SimStock::Consume(World, *Camp, World.Eco.Crop[c], 1) > 0); }
	if (!bAte) { return Got; }
	Hunger.SetValue(Hunger.ValueAt(World.Now) - World.DailyLife.HungerPerPortion, World.Now);
	R->State.HungryDays = R->State.HungryDays > 0 ? R->State.HungryDays - 1 : 0;
	return Got;
}

void OutlawSeen(FSimWorld& World, FNpcId Npc)
{
	const int32 At = OutAt(World, Npc);
	if (At == INDEX_NONE || !World.Outlaws[At].Camp.IsValid()) { return; }
	World.Outlaws[At].SeenDay = OutToday(World);
	World.Outlaws[At].SeenCount = (uint8)FMath::Min(250, World.Outlaws[At].SeenCount + 1);
}

void OutlawCaught(FSimWorld& World, FNpcId Npc)
{
	if (OutAt(World, Npc) == INDEX_NONE) { return; }
	++World.OutlawStats.Caught;
	OutReturn(World, Npc, true);
}

void OutlawVillageDay(FSimWorld& World)
{
	if (World.Outlaws.Num() == 0 || !OutlawsOn(World)) { return; }
	const int32 Today = OutToday(World);
	FOutlawStats& S = World.OutlawStats;
	S.DiedOut += World.Outlaws.RemoveAll([&World](const FSimOutlaw& O) { const FNpcRecord* R = World.FindNpc(O.Npc); return !R || !R->State.bAlive; });
	SyncBands(World);

	TArray<FNpcId> Here;
	for (FSimOutlaw& O : World.Outlaws)
	{
		FNpcRecord* R = World.FindNpc(O.Npc);
		if (O.Camp.IsValid()) { Here.Add(O.Npc); if (R->State.Home != O.Camp) { SetHome(World, *R, O.Camp); } continue; }   // un mariage ne le ramene pas
		if (Today - O.SinceDay != World.Outlaw.AnnulDays || !R->State.Spouse.IsValid()) { continue; }
		FNpcRecord* W = World.FindNpc(R->State.Spouse);          // un an sans nouvelles : le mariage n'existe plus
		if (W && W->State.Spouse == O.Npc) { W->State.Spouse = FNpcId(); }
		R->State.Spouse = FNpcId();
	}
	const bool bMonth = SimCalendar::ToDate(World.Now).DayOfMonth == 1;
	for (const FNpcId Npc : Here)
	{
		int32 At = OutAt(World, Npc);
		if (At == INDEX_NONE || !World.Outlaws[At].Camp.IsValid()) { continue; }
		const bool bHunt = bMonth && World.Outlaws[At].SeenCount >= World.Outlaw.HuntSeen;
		if (bHunt) { ++S.Hunts; }
		if (bHunt || World.Outlaws[At].SeenDay == Today - 1) { OutChase(World, Npc); }   // le haro
		At = OutAt(World, Npc);
		const FNpcRecord* R = World.FindNpc(Npc);
		if (At == INDEX_NONE || !IsSimulatedNpc(*R)) { continue; }
		if (bMonth) { World.Outlaws[At].SeenCount = 0; }
		if ((Today - World.Outlaws[At].SinceDay) % 7 == 6) { OutWeek(World, Npc); }
	}
	// Un camp abandonne : ce qui reste est rapporte a la halle.
	FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
	for (FSimLocation& L : World.Locations)
	{
		if (L.Kind != ELocationKind::Camp || !Hall || (L.Stock.Num() == 0 && L.Money == 0) || OutBand(World, L.Id) > 0) { continue; }
		while (L.Stock.Num() > 0)
		{
			const FSimStockLine Line = L.Stock[0];
			if (!Line.GoodIndex.IsValid() || SimStock::Move(World, L, *Hall, Line.GoodIndex, Line.Quantity) == 0) { break; }
		}
		Hall->Money += L.Money;
		L.Money = 0;
	}
}

bool ValidateOutlaws(const FSimWorld& World, FString& OutError)
{
	for (const FSimOutlaw& O : World.Outlaws)
	{
		const FNpcRecord* R = World.FindNpc(O.Npc);
		if (!R || (O.Camp.IsValid() && !FindLocation(World, O.Camp)) || (R->State.bAlive && R->State.bPresent != O.Camp.IsValid())) { OutError = TEXT("hors-la-loi incoherent"); return false; }
		if (O.Camp.IsValid() && OutBand(World, O.Camp) > World.Outlaw.BandMax) { OutError = TEXT("bande trop grande"); return false; }
	}
	return World.MoneyAway >= 0;
}

FString DescribeOutlaws(const FSimWorld& World)
{
	const FOutlawStats& S = World.OutlawStats;
	int32 Here = 0;
	for (const FSimOutlaw& O : World.Outlaws) { Here += O.Camp.IsValid() ? 1 : 0; }
	return FString::Printf(TEXT("Hors-la-loi : %lld bannis (%lld restes, %lld partis, %lld partis plus tard), %d au camp ; bande rejointe %lld, aides %lld, repas glanes %lld ; rendus %lld, trahisons %lld, pris %lld, echappes %lld, battues %lld, morts %lld ; %lld deniers partis"),
		(long long)S.Banished, (long long)S.Stayed, (long long)S.Left, (long long)S.LeftLater, Here, (long long)S.Joined, (long long)S.Helped, (long long)S.Foraged,
		(long long)S.Surrendered, (long long)S.Betrayed, (long long)S.Caught, (long long)S.Escaped, (long long)S.Hunts, (long long)S.DiedOut, (long long)World.MoneyAway);
}

FArchive& operator<<(FArchive& Ar, FSimOutlaw& O) { Ar << O.Npc; Ar << O.Camp; Ar << O.OldHome; Ar << O.SinceDay; Ar << O.SeenDay; Ar << O.bKilled; Ar << O.SeenCount; return Ar; }
