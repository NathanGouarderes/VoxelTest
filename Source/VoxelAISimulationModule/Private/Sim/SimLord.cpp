#include "Sim/SimLord.h"
#include "Sim/SimWorld.h"
#include "Sim/SimCalendar.h"
#include "Sim/SimCraft.h"
#include "Sim/SimDailyLife.h"
#include "Sim/SimJustice.h"
#include "Sim/SimWeather.h"
#include "Random/SimSeed.h"

// Phase 10C : le seigneur. Noms prefixes "Lrd".
namespace
{
	constexpr int32 LrdOne = 1000;
	int32 LrdToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }

	int32 LrdDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
	{
		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Lord), Use);
		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
		return (int32)Rng.RangeInt(0, Max);
	}

	FLocationId LrdAddPlace(FSimWorld& World, const TCHAR* Type, FIntVector Position)
	{
		FSimLocation& L = World.Locations.AddDefaulted_GetRef();       // A LA FIN : l'Id d'un lieu est sa position
		L.Id.Value = (uint32)World.Locations.Num();
		L.Kind = ELocationKind::Workplace;
		L.PositionMeters = Position;
		L.PlaceType = FName(Type);
		L.PlaceTypeIndex = World.Catalog.IsValid() ? World.Catalog->FindPlaceType(L.PlaceType) : FPlaceTypeIndex();
		return L.Id;
	}

	// L'aine des adultes de la maison ; a defaut l'aine tout court.
	FNpcId LrdHeadOf(const FSimWorld& World, FLocationId Home)
	{
		const FNpcRecord* Best = nullptr;
		for (const FNpcRecord& R : World.Population)
		{
			if (IsSimulatedNpc(R) && R.State.Home == Home && R.GetAgeYears(World.Now) >= 16 && (!Best || R.Identity.BirthTime < Best->Identity.BirthTime)) { Best = &R; }
		}
		return Best ? Best->Identity.Id : FNpcId();
	}

	// Plus personne au donjon : un heritier du dernier seigneur, sinon le prevot, sinon l'aine du village.
	void LrdSucceed(FSimWorld& World)
	{
		FSimLord& D = World.Domain;
		TArray<FNpcId> Heirs;
		TArray<int32> Weights;
		HeirsOf(World, D.Head, Heirs, Weights);
		const FNpcRecord* Next = nullptr;
		for (const FNpcId Id : Heirs)
		{
			const FNpcRecord* R = World.FindNpc(Id);
			if (R && IsSimulatedNpc(*R) && R->GetAgeYears(World.Now) >= 16 && R->State.Home.IsValid()) { Next = R; break; }
		}
		if (!Next)
		{
			const FNpcRecord* P = World.FindNpc(FindOffice(World, EOffice::Provost));
			if (P && IsSimulatedNpc(*P)) { Next = P; }
		}
		if (!Next)
		{
			for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && R.State.Home.IsValid() && R.GetAgeYears(World.Now) >= 20 && (!Next || R.Identity.BirthTime < Next->Identity.BirthTime)) { Next = &R; } }
		}
		if (!Next) { return; }
		D.Home = Next->State.Home;
		D.Head = Next->Identity.Id;
		D.SinceDay = LrdToday(World);
		++World.LordStats.Successions;
	}

	// Ses gens rentrent les gerbes. Ce qui attend encore prend la pluie.
	void LrdCarry(FSimWorld& World)
	{
		FSimLocation* Cart = SimStock::Find(World, World.Domain.Cart);
		FSimLocation* Barn = SimStock::Find(World, World.Domain.Barn);
		if (!Cart || !Barn || Cart->Stock.Num() == 0) { return; }
		const FLordRules& Rules = World.Lord;
		int32 Carters = Rules.ServantCarts;
		for (const FNpcRecord& R : World.Population)
		{
			const FSimJobDef* Job = IsSimulatedNpc(R) ? FindJob(World, R.State.Job) : nullptr;
			Carters += Job && Job->PlaceType == FName(TEXT("Stable")) ? 1 : 0;
		}
		int32 Room = Carters * Rules.CartTrips * Rules.CartKg;
		const int32 Rain = World.Weather.IsValid() ? World.Weather->DayAt(World.Now / SimTime::Day).RainMm : 0;
		for (int32 c = 1; c < (int32)ECrop::Count; ++c)
		{
			const FGoodIndex Good = World.Eco.Crop[c];
			if (Rain >= Rules.WetFromMm)
			{
				const int32 Wet = (int32)((int64)SimStock::Count(*Cart, Good) * FMath::Min(LrdOne, Rain * Rules.WetLossPerMm) / LrdOne);
				if (Wet > 0) { World.LordStats.WetKg += SimStock::Destroy(World, *Cart, Good, Wet); }
			}
			const int32 Moved = SimStock::Move(World, *Cart, *Barn, Good, Room);
			Room -= Moved;
			World.LordStats.CarriedKg += Moved;
		}
	}

	int64 LrdLandlessKg(const FSimWorld& World, int32 Days) { return (int64)World.MouthsWithoutLand * World.Economy.FoodGramsPerDay * Days / 1000; }

	int32 LrdReserveDays(const FSimWorld& World)
	{
		const FNpcRecord* H = World.FindNpc(World.Domain.Head);
		if (!H) { return World.Lord.ReserveDays; }
		// Le prudent garde, l'ambitieux vend.
		const int32 Trait = PersonalityAt(World, *H, EPersonalityAxis::Discipline) - PersonalityAt(World, *H, EPersonalityAxis::Ambition);
		return FMath::Max(World.Lord.OnSaleDays, World.Lord.ReserveDays + FMath::Clamp(Trait * World.Lord.ReserveSpread / 100, -World.Lord.ReserveSpread, World.Lord.ReserveSpread));
	}

	// La halle est l'etal du seigneur : trois semaines pour ceux qui n'ont pas de terre, et tout ce qui depasse sa reserve.
	void LrdSell(FSimWorld& World)
	{
		FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
		FSimLocation* Barn = SimStock::Find(World, World.Domain.Barn);
		if (!Hall || !Barn) { return; }
		int64 InHall = 0, InBarn = 0;
		for (int32 c = 1; c < (int32)ECrop::Count; ++c) { InHall += SimStock::Count(*Hall, World.Eco.Crop[c]); InBarn += SimStock::Count(*Barn, World.Eco.Crop[c]); }
		const int64 Want = FMath::Max(LrdLandlessKg(World, World.Lord.OnSaleDays), InHall + InBarn - LrdLandlessKg(World, LrdReserveDays(World)));
		// Une petite marge : on ne deplace pas trois sacs chaque nuit.
		const int64 Gap = Want - InHall;
		if (FMath::Abs(Gap) < 100) { return; }
		FSimLocation& From = Gap > 0 ? *Barn : *Hall;
		FSimLocation& To = Gap > 0 ? *Hall : *Barn;
		const int64 Total = FMath::Max<int64>(1, Gap > 0 ? InBarn : InHall);
		const int64 Kg = FMath::Min<int64>(FMath::Abs(Gap), Total);
		for (int32 c = 1; c < (int32)ECrop::Count; ++c)
		{
			const FGoodIndex Good = World.Eco.Crop[c];
			SimStock::Move(World, From, To, Good, (int32)(SimStock::Count(From, Good) * Kg / Total));
		}
	}

	void LrdTable(FSimWorld& World)
	{
		FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
		FSimLocation* Home = SimStock::Find(World, World.Domain.Home);
		const FNpcRecord* H = World.FindNpc(World.Domain.Head);
		if (!Hall || !Home || !H || Home->Mouths == 0) { return; }
		// Le depensier vit mieux que l'avare.
		const int32 Style = LrdOne + 5 * (50 - ValueAt(World, *H, ESimValue::Money));
		const int64 Want = (int64)Home->Mouths * World.Lord.TableDays * World.Economy.TownWagePerDay * World.MarketLevel / LrdOne * World.Lord.TablePerMille / LrdOne * Style / LrdOne;
		const int64 Paid = FMath::Clamp<int64>(Want - Home->Money, 0, FMath::Max<int64>(0, Hall->Money) * World.Lord.TableMaxPerMille / LrdOne);
		if (Paid > 0) { PayMoney(*Hall, *Home, Paid); World.LordStats.TableMoney += Paid; }
	}

	// Une tour a refaire, un pont, une grange : des journees payees au salaire ordinaire, d'abord a ceux qui n'ont pas de terre.
	void LrdWorks(FSimWorld& World)
	{
		FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
		const FNpcRecord* H = World.FindNpc(World.Domain.Head);
		if (!Hall || !H) { return; }
		const FLordRules& Rules = World.Lord;
		const int32 Money = FMath::Clamp(ValueAt(World, *H, ESimValue::Money), 0, 100);
		const int64 Day = FMath::Max<int64>(1, (int64)World.Economy.TownWagePerDay * World.MarketLevel / LrdOne);
		int32 Paid = 0;
		TArray<int32> Hands[2];
		Hands[0].SetNumZeroed(World.Locations.Num());
		Hands[1].SetNumZeroed(World.Locations.Num());
		for (const FNpcRecord& R : World.Population)
		{
			const int32 At = (int32)R.State.Home.Value - 1;
			if (!IsSimulatedNpc(R) || !World.Locations.IsValidIndex(At) || IsNoble(World, R)) { continue; }
			const FSimJobDef* Job = FindJob(World, R.State.Job);
			Paid += Job && Job->bTownPaid ? 1 : 0;
			const int32 Age = R.GetAgeYears(World.Now);
			if (Age < 16 || Age > 60 || (Job && Job->bTownPaid) || IsBedridden(World, R.Identity.Id)) { continue; }
			++Hands[FindParcel(World, R.State.Home) ? 1 : 0][At];
		}
		const int64 Keep = (int64)FMath::Max(4, Paid) * 30 * Day * Rules.KeepMonths * (Money < 50 ? 333 + 667 * Money / 50 : 1000 + 2000 * (Money - 50) / 50) / LrdOne;
		int64 Budget = FMath::Max<int64>(0, Hall->Money - Keep) * Rules.WorksPerMille / LrdOne;
		for (const TArray<int32>& Who : Hands)
		{
			int64 Total = 0;
			for (const int32 N : Who) { Total += N; }
			if (Total == 0 || Budget < Total) { continue; }
			const int64 Each = FMath::Min<int64>(Budget / Total, Day * Rules.WorksDays);
			for (int32 k = 0; k < Who.Num(); ++k)
			{
				if (Who[k] > 0) { PayMoney(*Hall, World.Locations[k], Each * Who[k]); Budget -= Each * Who[k]; World.LordStats.WorksMoney += Each * Who[k]; }
			}
		}
	}

	void LrdDecide(FSimWorld& World)
	{
		FSimLord& D = World.Domain;
		const FNpcRecord* H = World.FindNpc(D.Head);
		if (!H) { D.Choice = (uint8)EAlmsChoice::Give; return; }        // personne : l'intendant fait comme avant
		const int32 Today = LrdToday(World);

		// Un porte-parole par maison, en un seul parcours : l'aine.
		TArray<int32> Eldest;
		Eldest.Init(INDEX_NONE, World.Locations.Num());
		for (int32 i = 0; i < World.Population.Num(); ++i)
		{
			const FNpcRecord& R = World.Population[i];
			const int32 At = (int32)R.State.Home.Value - 1;
			if (!IsSimulatedNpc(R) || !Eldest.IsValidIndex(At)) { continue; }
			if (Eldest[At] == INDEX_NONE || R.Identity.BirthTime < World.Population[Eldest[At]].Identity.BirthTime) { Eldest[At] = i; }
		}
		TArray<FNpcId> Poor;
		int32 Homes = 0, Asked = 0;
		int64 Opinion = 0;
		const int64 Batch = (int64)World.Economy.CookBatchKg * GoingPrice(World, World.Eco.Crop[(int32)ECrop::Wheat]);
		for (const FSimLocation& L : World.Locations)
		{
			if (L.Kind != ELocationKind::House || L.Mouths == 0 || L.Id == D.Home) { continue; }
			++Homes;
			const int32 E = Eldest[(int32)L.Id.Value - 1];
			if (E != INDEX_NONE && (L.Id.Value + (uint32)Today / 7) % 8 == 0) { Opinion += GetOpinion(World, World.Population[E].Identity.Id, D.Head, World.Now); ++Asked; }
			if (L.Money >= Batch || CountHomeFood(World, L).DaysLeft >= World.Economy.FoodLowDays) { continue; }
			if (E != INDEX_NONE) { Poor.Add(World.Population[E].Identity.Id); }
		}
		D.Needy = Poor.Num();
		// Il ne compte pas lui-meme : son prevot lui rapporte, et un prevot peu honnete flatte.
		int32 Bias = 0;
		if (const FNpcRecord* P = World.FindNpc(FindOffice(World, EOffice::Provost)))
		{
			Bias = LrdDraw(World, 1, P->Identity.Id.Value, (uint64)Today, World.Lord.ReportBias) - World.Lord.ReportBias / 2 + FMath::Min(0, PersonalityAt(World, *P, EPersonalityAxis::Honesty)) * World.Lord.ReportBias / 200;
		}
		D.Reported = FMath::Max(0, D.Needy * (LrdOne + Bias) / LrdOne);
		if (D.Reported == 0) { D.Choice = (uint8)EAlmsChoice::None; D.Give = D.Keep = 0; ++World.LordStats.Weeks[0]; return; }

		FAlmsView V;
		V.Money = ValueAt(World, *H, ESimValue::Money);
		V.Faith = ValueAt(World, *H, ESimValue::Faith);
		V.Loyalty = PersonalityAt(World, *H, EPersonalityAxis::Loyalty);
		V.Courage = PersonalityAt(World, *H, EPersonalityAxis::Courage);
		V.NeedyPerMille = D.Reported * LrdOne / FMath::Max(1, Homes);
		V.PeopleOpinion = Asked > 0 ? (int32)(Opinion / Asked) : 0;
		V.MissingPerMille = (int32)FMath::Clamp<int64>(LrdOne - DomainGrainKg(World) * LrdOne / FMath::Max<int64>(1, LrdLandlessKg(World, LrdReserveDays(World))), 0, LrdOne);
		const FGoodIndex Wheat = World.Eco.Crop[(int32)ECrop::Wheat];
		V.PriceOverPerMille = (int32)FMath::Clamp<int64>((int64)GoingPrice(World, Wheat) * 1000000 / FMath::Max<int64>(1, World.Eco.BasePrice[Wheat.Value] * World.MarketLevel) - LrdOne, 0, 2000);
		const EAlmsChoice Choice = ChooseAlms(World.Lord, V, D.Give, D.Keep);
		D.Choice = (uint8)Choice;
		++World.LordStats.Weeks[(int32)Choice];

		// Le village en parle : ceux qui attendaient l'ont vu.
		const bool bNews = Choice != (EAlmsChoice)D.ToldChoice || Today - D.ToldDay >= World.Lord.TellDays;
		if (!bNews || (Choice != EAlmsChoice::Give && Choice != EAlmsChoice::Refuse)) { return; }
		D.ToldChoice = D.Choice;
		D.ToldDay = Today;
		for (const FNpcId Id : Poor) { WitnessFact(World, Id, Choice == EAlmsChoice::Give ? EFactType::LordGave : EFactType::LordRefused, D.Head, 0); }
		if (Choice == EAlmsChoice::Refuse || World.LordStats.Story.IsEmpty())
		{
			World.LordStats.Story = FString::Printf(TEXT("%u, jour %d : son prevot lui rapporte %d foyers dans le besoin (il y en a %d sur %d). Donner %d, garder %d : %s."),
				D.Head.Value, Today, D.Reported, D.Needy, Homes, D.Give, D.Keep, AlmsChoiceName(Choice));
		}
	}
}

const TCHAR* AlmsChoiceName(EAlmsChoice Choice)
{
	static const TCHAR* Names[(int32)EAlmsChoice::Count] = { TEXT("rien a decider"), TEXT("il donne"), TEXT("il vend moins cher"), TEXT("il prete"), TEXT("il refuse") };
	return Names[(int32)Choice < (int32)EAlmsChoice::Count ? (int32)Choice : 0];
}

EAlmsChoice ChooseAlms(const FLordRules& Rules, const FAlmsView& V, int32& OutGive, int32& OutKeep)
{
	// Donner = Generosite + Foi + PeurEmeute + OpinionDuPeuple
	const int32 Fear = FMath::Min(400, V.NeedyPerMille) * (100 - V.Courage) / 100;
	OutGive = FMath::Max(0, 50 - V.Money) * 4 + V.Loyalty + FMath::Max(0, V.Faith) * 3 + Fear + V.PeopleOpinion;
	// Garder = Avarice + ReserveManquante + GainAttendu
	OutKeep = FMath::Max(0, V.Money - 50) * 6 + V.MissingPerMille * 3 / 10 + FMath::Min(1000, V.PriceOverPerMille) * V.Money / 250;
	const int32 Lean = OutGive - OutKeep;
	return Lean >= Rules.GiveFrom ? EAlmsChoice::Give : Lean >= Rules.CheapFrom ? EAlmsChoice::Cheap : Lean >= Rules.LendFrom ? EAlmsChoice::Lend : EAlmsChoice::Refuse;
}

bool LordOn(const FSimWorld& World) { return World.Lord.bEnabled && World.Domain.Barn.IsValid() && MarketOn(World); }
bool IsNoble(const FSimWorld& World, const FNpcRecord& Record) { return World.Domain.Home.IsValid() && Record.State.Home == World.Domain.Home; }
bool IsDomainPlace(const FSimWorld& World, FLocationId Place) { return Place.IsValid() && (Place == World.Eco.Hall || Place == World.Domain.Barn || Place == World.Domain.Cart); }

void EnsureLord(FSimWorld& World, FLocationId NobleHome)
{
	const bool bWanted = World.Lord.bEnabled && World.Market.bEnabled && World.Market.bStalls && CraftOn(World) && World.Catalog.IsValid();
	if (!bWanted || World.Domain.Barn.IsValid()) { return; }
	const FSimLocation* Hall = World.Locations.FindByPredicate([](const FSimLocation& L) { return L.PlaceType == FName(TEXT("Market")); });
	if (!Hall) { return; }
	const FIntVector At = Hall->PositionMeters;
	World.Domain.Barn = LrdAddPlace(World, TEXT("LordBarn"), At + FIntVector(0, -40, 0));
	World.Domain.Cart = LrdAddPlace(World, TEXT("LordCart"), At + FIntVector(20, -40, 0));
	World.Domain.SinceDay = LrdToday(World);
	World.Domain.Home = NobleHome;
	World.Domain.Head = LrdHeadOf(World, NobleHome);
	if (!World.Domain.Head.IsValid()) { LrdSucceed(World); World.LordStats.Successions = 0; }   // ancienne sauvegarde : le village se choisit un seigneur
}

bool ReplaceLord(FSimWorld& World, FNpcId Next)
{
	FSimLord& D = World.Domain;
	const FNpcId Old = D.Head;
	const FNpcRecord* R = Next.IsValid() && Next != Old ? World.FindNpc(Next) : nullptr;
	if (!R || !IsSimulatedNpc(*R) || R->State.Home == D.Home)
	{
		// Personne de designe : le plus estime des adultes qui ne sont pas de sa maison.
		R = nullptr;
		for (const FNpcRecord& O : World.Population)
		{
			const int32 Age = IsSimulatedNpc(O) ? O.GetAgeYears(World.Now) : 0;
			if (Age < 25 || Age > 65 || O.State.Home == D.Home || !O.State.Home.IsValid() || FindOutlaw(World, O.Identity.Id) || FindHeld(World, O.Identity.Id)) { continue; }
			if (!R || PersonalityAt(World, O, EPersonalityAxis::Ambition) > PersonalityAt(World, *R, EPersonalityAxis::Ambition)) { R = &O; }
		}
	}
	if (!R) { return false; }
	D.Home = R->State.Home;
	D.Head = R->Identity.Id;
	D.SinceDay = LrdToday(World);
	++World.LordStats.Successions;
	return true;
}

void LordRent(FSimWorld& World, FGoodIndex Crop, int32 Kg)
{
	FSimLocation* To = SimStock::Find(World, LordOn(World) ? World.Domain.Cart : World.Eco.Hall);
	if (To) { SimStock::Produce(World, *To, Crop, Kg); }
}

int64 DomainGrainKg(const FSimWorld& World)
{
	int64 Kg = 0;
	for (const FLocationId Id : { World.Eco.Hall, World.Domain.Barn, World.Domain.Cart })
	{
		const FSimLocation* L = FindLocation(World, Id);
		for (int32 c = 1; L && c < (int32)ECrop::Count; ++c) { Kg += SimStock::Count(*L, World.Eco.Crop[c]); }
	}
	return Kg;
}

void LordVillageDay(FSimWorld& World)
{
	if (!LordOn(World)) { return; }
	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_Lord);
	FSimLord& D = World.Domain;
	const FNpcRecord* H = World.FindNpc(D.Head);
	if (!H || !IsSimulatedNpc(*H) || H->State.Home != D.Home)
	{
		const FNpcId Next = LrdHeadOf(World, D.Home);
		if (Next.IsValid()) { D.Head = Next; D.SinceDay = LrdToday(World); }
		else { LrdSucceed(World); }
	}
	LrdCarry(World);
	LrdSell(World);
	if (SimCalendar::ToDate(World.Now).DayOfMonth == 2) { LrdWorks(World); }
	if (LrdToday(World) % 7 != 0) { return; }
	LrdTable(World);
	LrdDecide(World);
}

FArchive& operator<<(FArchive& Ar, FSimLord& L)
{
	return Ar << L.Home << L.Barn << L.Cart << L.Head << L.SinceDay << L.ToldDay << L.Give << L.Keep << L.Reported << L.Needy << L.Choice << L.ToldChoice;
}

bool ValidateLord(const FSimWorld& World, FString& OutError)
{
	const FSimLord& D = World.Domain;
	if (!D.Barn.IsValid()) { return true; }
	if (!FindLocation(World, D.Barn) || !FindLocation(World, D.Cart) || !FindLocation(World, D.Home)) { OutError = TEXT("Domaine : lieu inconnu"); return false; }
	if (D.Choice >= (uint8)EAlmsChoice::Count) { OutError = TEXT("Domaine : choix inconnu"); return false; }
	return true;
}

FString DescribeLord(const FSimWorld& World)
{
	const FSimLord& D = World.Domain;
	if (!D.Barn.IsValid()) { return TEXT("Seigneur : aucun"); }
	const FLordStats& S = World.LordStats;
	const FSimLocation* Hall = FindLocation(World, World.Eco.Hall);
	const FSimLocation* Home = FindLocation(World, D.Home);
	return FString::Printf(TEXT("Seigneur %u, maison %u (%d personnes, bourse %lld) ; domaine %lld deniers, %lld kg de grain. Semaines : rien %lld, donne %lld, vend moins cher %lld, prete %lld, refuse %lld ; aumone %lld kg ; champart porte %lld kg, mouille %lld kg ; train de vie %lld, chantiers %lld ; successions %d. %s"),
		D.Head.Value, D.Home.Value, Home ? Home->Mouths : 0, Home ? Home->Money : 0, Hall ? Hall->Money : 0, DomainGrainKg(World),
		S.Weeks[0], S.Weeks[1], S.Weeks[2], S.Weeks[3], S.Weeks[4], S.AlmsKg, S.CarriedKg, S.WetKg, S.TableMoney, S.WorksMoney, S.Successions, *S.Story);
}
