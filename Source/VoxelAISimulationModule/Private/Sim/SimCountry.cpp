#include "Sim/SimCountry.h"
#include "Sim/SimWorld.h"
#include "Sim/SimCalendar.h"
#include "Sim/SimArchive.h"
#include "Sim/SimDailyLife.h"
#include "Sim/SimUtility.h"
#include "Catalog/SimCatalog.h"
#include "Random/SimSeed.h"
#include "Algo/BinarySearch.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

DEFINE_LOG_CATEGORY_STATIC(LogSimCountry, Log, All);

// Phase 10C : le pays, la monnaie, l'ecole. Noms prefixes "Cty".
namespace
{
	constexpr int32 CtyOne = 1000;
	int32 CtyToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }

	int32 CtyDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
	{
		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Lord), 100 + Use);
		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
		return (int32)Rng.RangeInt(0, Max);
	}

	int32 CtyPupilAt(const FSimWorld& World, FNpcId Npc) { return Algo::LowerBoundBy(World.Pupils, Npc.Value, [](const FSimPupil& P) { return P.Npc.Value; }); }
	FSimPupil* CtyPupil(FSimWorld& World, FNpcId Npc)
	{
		const int32 At = CtyPupilAt(World, Npc);
		return World.Pupils.IsValidIndex(At) && World.Pupils[At].Npc == Npc ? &World.Pupils[At] : nullptr;
	}
	FSimPupil& CtyMakePupil(FSimWorld& World, FNpcId Npc)
	{
		if (FSimPupil* P = CtyPupil(World, Npc)) { return *P; }
		FSimPupil New;
		New.Npc = Npc;
		const int32 At = CtyPupilAt(World, Npc);
		World.Pupils.Insert(New, At);
		return World.Pupils[At];
	}

	bool CtyIsTeacher(const FSimWorld& World, const FNpcRecord& R)
	{
		const FSimJobDef* Job = IsSimulatedNpc(R) ? FindJob(World, R.State.Job) : nullptr;
		return Job && Job->PlaceType == FName(TEXT("School"));
	}
	FLocationId CtySchool(const FSimWorld& World)
	{
		for (const FSimLocation& L : World.Locations) { if (L.PlaceType == FName(TEXT("School"))) { return L.Id; } }
		return FLocationId();
	}
}

// =====================================================================
//  Le pays
// =====================================================================
bool ParseCountries(const FString& Json, FCountryBook& Out, TArray<FString>& OutErrors)
{
	const int32 Before = OutErrors.Num();
	TArray<TSharedPtr<FJsonValue>> Rows;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
	if (!FJsonSerializer::Deserialize(Reader, Rows)) { OutErrors.Add(TEXT("Countries.json : JSON illisible")); return false; }
	for (int32 i = 0; i < Rows.Num(); ++i)
	{
		const TSharedPtr<FJsonObject>* Obj = nullptr;
		if (!Rows[i].IsValid() || !Rows[i]->TryGetObject(Obj)) { OutErrors.Add(FString::Printf(TEXT("Pays %d : une fiche est attendue"), i)); continue; }
		FCountryDef C;
		FString Id, School;
		(*Obj)->TryGetStringField(TEXT("Id"), Id);
		C.Id = FName(*Id);
		if (Id.IsEmpty() || Out.List.ContainsByPredicate([&](const FCountryDef& X) { return X.Id == C.Id; })) { OutErrors.Add(FString::Printf(TEXT("Pays %d : Id vide ou en double"), i)); }
		(*Obj)->TryGetStringField(TEXT("Name"), C.Name);
		(*Obj)->TryGetStringField(TEXT("Money"), C.Money);
		if ((*Obj)->TryGetStringField(TEXT("School"), School))
		{
			C.bSchoolForAll = School == TEXT("WinterForAll");
			if (!C.bSchoolForAll && School != TEXT("FamilyChoice")) { OutErrors.Add(FString::Printf(TEXT("Pays '%s' : School vaut WinterForAll ou FamilyChoice"), *Id)); }
		}
		(*Obj)->TryGetBoolField(TEXT("bAdventurerGuild"), C.bAdventurerGuild);
		FString Regime;
		if ((*Obj)->TryGetStringField(TEXT("Regime"), Regime))
		{
			static const TCHAR* Keys[(int32)ERegime::Count] = { TEXT("Kingdom"), TEXT("Council"), TEXT("Theocracy"), TEXT("Clans") };
			int32 k = 0;
			while (k < (int32)ERegime::Count && Regime != Keys[k]) { ++k; }
			if (k == (int32)ERegime::Count) { OutErrors.Add(FString::Printf(TEXT("Pays '%s' : Regime vaut Kingdom, Council, Theocracy ou Clans"), *Id)); } else { C.Regime = (ERegime)k; }
		}
		auto Read = [&](const TCHAR* Field, int32& Value, int32 Min, int32 Max)
		{
			if (!(*Obj)->HasField(Field)) { return; }
			double V = 0;
			if (!(*Obj)->TryGetNumberField(Field, V) || V != FMath::FloorToDouble(V) || V < Min || V > Max) { OutErrors.Add(FString::Printf(TEXT("Pays '%s' : %s doit etre un entier de %d a %d"), *Id, Field, Min, Max)); return; }
			Value = (int32)V;
		};
		Read(TEXT("Rent"), C.Rent, 0, 300);
		Read(TEXT("MarketTax"), C.MarketTax, 0, 200);
		Read(TEXT("Mill"), C.Mill, 0, 200);
		Read(TEXT("Oven"), C.Oven, 0, 200);
		Read(TEXT("HomeTax"), C.HomeTax, 0, 200);
		Read(TEXT("Tithe"), C.Tithe, 0, 100);
		Read(TEXT("Learning"), C.Learning, 0, 100);
		Read(TEXT("Tolerance"), C.Tolerance, 0, 100);
		Read(TEXT("Law"), C.Law, 0, 100);
		Read(TEXT("UsuryTolerance"), C.UsuryTolerance, 0, 100);
		Read(TEXT("Toll"), C.Toll, 0, 200);
		Read(TEXT("Measure"), C.Measure, 500, 2000);
		Read(TEXT("MarketDay"), C.MarketDay, 0, 6);
		Read(TEXT("RestDay"), C.RestDay, 0, 6);
		if (C.MarketDay == C.RestDay) { OutErrors.Add(FString::Printf(TEXT("Pays '%s' : le marche tombe le jour de repos"), *Id)); }
		Out.List.Add(C);
	}
	if (Out.List.Num() == 0) { OutErrors.Add(TEXT("Countries.json : aucun pays")); }
	return OutErrors.Num() == Before;
}

TSharedPtr<const FCountryBook> LoadDefaultCountries()
{
	static TSharedPtr<const FCountryBook> Cached;
	if (Cached.IsValid()) { return Cached; }
	TSharedPtr<FCountryBook> Book = MakeShared<FCountryBook>();
	FString Text;
	TArray<FString> Errors;
	const FString Path = FPaths::Combine(GetDefaultSimCatalogDirectory(), TEXT("Countries.json"));
	if (!FFileHelper::LoadFileToString(Text, *Path) || !ParseCountries(Text, *Book, Errors))
	{
		for (const FString& E : Errors) { UE_LOG(LogSimCountry, Error, TEXT("%s"), *E); }
		UE_LOG(LogSimCountry, Warning, TEXT("%s absent ou refuse : un seul pays, les regles d'avant"), *Path);
		Book->List.Reset();
		Book->List.AddDefaulted_GetRef().Id = TEXT("Default");
	}
	Cached = Book;
	return Cached;
}

ERole WhoDecides(ERegime Regime, EMatter Matter)
{
	//                                          souverain         terre et taxes      justice grave   maire            loi du village
	static const ERole Table[(int32)ERegime::Count][(int32)EMatter::Count] = {
		/* royaume           */ { ERole::Heir,     ERole::Lord,        ERole::Lord,    ERole::Lord,     ERole::Lord },
		/* cite, conseil     */ { ERole::Notables, ERole::Council,     ERole::Judges,  ERole::Assembly, ERole::Assembly },
		/* pouvoir religieux */ { ERole::Clergy,   ERole::Clergy,      ERole::Clergy,  ERole::Clergy,   ERole::Clergy },
		/* clans             */ { ERole::Elders,   ERole::FamilyHeads, ERole::Elders,  ERole::Elders,   ERole::Assembly },
	};
	return Table[FMath::Clamp((int32)Regime, 0, (int32)ERegime::Count - 1)][FMath::Clamp((int32)Matter, 0, (int32)EMatter::Count - 1)];
}

const TCHAR* RegimeName(ERegime Regime)
{
	static const TCHAR* Names[(int32)ERegime::Count] = { TEXT("royaume"), TEXT("cite"), TEXT("pouvoir religieux"), TEXT("clans") };
	return Names[(int32)Regime < (int32)ERegime::Count ? (int32)Regime : 0];
}

const TCHAR* RoleName(ERole Role)
{
	static const TCHAR* Names[(int32)ERole::Count] = { TEXT("l'heritier"), TEXT("les notables"), TEXT("le clerge"), TEXT("les anciens"), TEXT("le seigneur"), TEXT("le conseil"), TEXT("les chefs de famille"), TEXT("les juges"), TEXT("l'assemblee") };
	return Names[(int32)Role < (int32)ERole::Count ? (int32)Role : 0];
}

int32 CountryOfTown(const FCountryBook& Book, uint64 WorldSeed, FIntPoint Town, bool bRealm)
{
	const int32 Num = bRealm ? Book.List.Num() : FMath::Min(2, Book.List.Num());   // les deux premieres fiches sont celles de la phase 10
	if (Num <= 1) { return 0; }
	// Une frontiere droite tous les BandMeters, dans une direction tiree de la graine : chaque pays est d'un seul tenant pour N bandes.
	constexpr int64 BandMeters = 12000;
	FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(WorldSeed, (uint64)ESeedDomain::Lord), 99));
	static const FIntPoint Ways[8] = { {1000, 0}, {924, 383}, {707, 707}, {383, 924}, {0, 1000}, {-383, 924}, {-707, 707}, {-924, 383} };
	const FIntPoint W = Ways[Rng.RangeInt(0, 7)];
	const int64 Shift = Rng.RangeInt(0, (int32)BandMeters - 1);
	const int64 Along = ((int64)Town.X * W.X + (int64)Town.Y * W.Y) / 1000 + Shift + BandMeters * (Num / 2);
	// Au-dela de la derniere bande, c'est encore le dernier pays : pas de second morceau.
	const int32 Band = (int32)FMath::Clamp<int64>(FMath::FloorToInt64((double)Along / (double)BandMeters), 0, Num - 1);
	// Sans ce decalage, un village a l'origine tomberait dans le meme pays pour toutes les graines.
	return bRealm ? (Band + Rng.RangeInt(0, Num - 1)) % Num : Band;
}

const FCountryDef& CountryOf(const FSimWorld& World)
{
	static const FCountryDef None;
	if (World.Realm.bSeeded) { return World.Realm.Here.Def; }       // phase 11B : la loi SUIVIE ici, pas celle de la capitale
	if (!World.Countries.IsValid()) { return None; }
	const FCountryDef* C = World.Countries->List.FindByPredicate([&World](const FCountryDef& X) { return X.Id == World.Country; });
	return C ? *C : World.Countries->List.Num() > 0 ? World.Countries->List[0] : None;
}

void ApplyCountry(FSimWorld& World)
{
	if (!World.Domain.Barn.IsValid()) { return; }                  // 10C coupee : les regles d'avant
	if (!World.Countries.IsValid()) { World.Countries = LoadDefaultCountries(); }
	if (World.Country.IsNone()) { World.Country = World.Countries->List[CountryOfTown(*World.Countries, World.WorldSeed, FIntPoint(World.Town.OriginMeters.X, World.Town.OriginMeters.Y), RealmRuled(World))].Id; }
	const FCountryDef& C = CountryOf(World);
	World.Tenure.RentPerMille = C.Rent;
	World.Market.MarketDay = C.MarketDay;
	World.Market.RestDay = C.RestDay;
	for (FSimJobDef& J : World.Jobs) { if (J.PlaceType == FName(TEXT("School"))) { J.bEssential = C.bSchoolForAll; } }   // obligatoire : le pays envoie un maitre
	World.Market.Debt.PiousFrom = FDebtRules().PiousFrom + C.UsuryTolerance / 4;
}

// =====================================================================
//  La monnaie
// =====================================================================
void MintAdd(FSimWorld& World, FSimLocation& To, int64 Deniers)
{
	if (Deniers <= 0) { return; }
	To.Money += Deniers;
	World.Mint.Minted += Deniers;
	World.InitialMoneyTotal += Deniers;
}

void MintLose(FSimWorld& World, FSimLocation& From, int64 Deniers)
{
	Deniers = FMath::Clamp<int64>(Deniers, 0, FMath::Max<int64>(0, From.Money));
	From.Money -= Deniers;
	World.Mint.Lost += Deniers;
	World.InitialMoneyTotal -= Deniers;
}

int64 HoardedMoney(const FSimWorld& World)
{
	int64 Sum = 0;
	for (const FSimHoard& H : World.Hoards) { Sum += H.Money; }
	return Sum;
}

void MintOreFound(FSimWorld& World, FNpcId Miner, FLocationId Mine)
{
	if (!LordOn(World) || !World.MintRules.bEnabled) { return; }
	if (CtyDraw(World, 1, Miner.Value, (uint64)(World.Now / SimTime::Hour)) >= World.MintRules.OrePerThousand) { return; }
	const FGoodIndex Ore = World.Catalog->FindGood(TEXT("MineraiArgent"));
	FSimLocation* Barn = SimStock::Find(World, World.Domain.Barn);
	if (Ore.IsValid() && Barn) { SimStock::Produce(World, *Barn, Ore, 1); }   // l'argent du sol est au seigneur
}

int64 MoneyWithoutMint(const FSimWorld& World) { return TotalMoney(World) - World.Mint.Minted - World.Mint.FromDungeons + World.Mint.Lost; }

void MintVillageDay(FSimWorld& World, const FSimDate& Date)
{
	if (!LordOn(World) || !World.MintRules.bEnabled || Date.DayOfMonth != 1) { return; }
	const FMintRules& M = World.MintRules;
	const int32 Today = CtyToday(World);
	FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
	FSimLocation* Barn = SimStock::Find(World, World.Domain.Barn);
	// 1) Le minerai part a l'atelier du pays, et revient en pieces.
	if (Hall && Barn)
	{
		const int32 Ore = SimStock::Consume(World, *Barn, World.Catalog->FindGood(TEXT("MineraiArgent")), MAX_int32);
		if (Ore > 0) { MintAdd(World, *Hall, (int64)Ore * M.DeniersPerOre); }
	}
	// Le porte-parole de chaque maison, en un seul parcours.
	TArray<int32> Eldest;
	Eldest.Init(INDEX_NONE, World.Locations.Num());
	for (int32 i = 0; i < World.Population.Num(); ++i)
	{
		const FNpcRecord& R = World.Population[i];
		const int32 At = (int32)R.State.Home.Value - 1;
		if (!IsSimulatedNpc(R) || !Eldest.IsValidIndex(At) || R.GetAgeYears(World.Now) < 16) { continue; }
		if (Eldest[At] == INDEX_NONE || R.Identity.BirthTime < World.Population[Eldest[At]].Identity.BirthTime) { Eldest[At] = i; }
	}
	const int64 Batch = (int64)World.Economy.CookBatchKg * GoingPrice(World, World.Eco.Crop[(int32)ECrop::Wheat]);
	for (int32 k = 0; k < World.Locations.Num(); ++k)
	{
		FSimLocation& L = World.Locations[k];
		if (L.Kind != ELocationKind::House || L.Mouths == 0 || Eldest[k] == INDEX_NONE) { continue; }
		const FNpcRecord& R = World.Population[Eldest[k]];
		const FNpcId Id = R.Identity.Id;
		const int64 Usual = (int64)World.Economy.StartPursePerMouth * L.Mouths * World.MarketLevel / CtyOne;
		// 2) Il reprend son tresor quand il en a besoin.
		const int32 Mine = World.Hoards.IndexOfByPredicate([Id](const FSimHoard& H) { return H.Owner == Id && !H.bLost; });
		if (Mine != INDEX_NONE)
		{
			if (L.Money < Batch) { L.Money += World.Hoards[Mine].Money; World.Hoards.RemoveAt(Mine); ++World.MintStats.DugUp; }
			continue;
		}
		// 3) Enterrer : l'inquiet et l'avare, quand la bourse est pleine.
		const int32 Money = ValueAt(World, R, ESimValue::Money), Fear = -PersonalityAt(World, R, EPersonalityAxis::Courage);
		const int32 Chance = M.HoardChance * (FMath::Max(0, Money - 50) + FMath::Max(0, Fear) / 2) / 50;
		if (L.Money > 2 * Usual && CtyDraw(World, 2, Id.Value, (uint64)Today) < Chance)
		{
			FSimHoard H;
			H.Owner = Id;
			H.Money = (int32)FMath::Min<int64>(L.Money * M.HoardPerMille / CtyOne, M.HoardMax);
			H.Day = Today;
			const int32 Away = 15 + CtyDraw(World, 3, Id.Value, (uint64)Today, 45);
			static const FIntPoint Ways[8] = { {10, 0}, {7, 7}, {0, 10}, {-7, 7}, {-10, 0}, {-7, -7}, {0, -10}, {7, -7} };
			const FIntPoint W = Ways[CtyDraw(World, 4, Id.Value, (uint64)Today, 7)];
			H.MeterX = L.PositionMeters.X + W.X * Away / 10;
			H.MeterY = L.PositionMeters.Y + W.Y * Away / 10;
			// Le dit-il ? A son conjoint, s'il lui fait confiance.
			const FNpcRecord* S = R.State.Spouse.IsValid() ? World.FindNpc(R.State.Spouse) : nullptr;
			if (S && IsSimulatedNpc(*S) && GetOpinion(World, Id, S->Identity.Id, World.Now) >= 40 && Money < 80) { H.Told = S->Identity.Id; }
			if (H.Money > 0) { L.Money -= H.Money; World.Hoards.Add(H); ++World.MintStats.Buried; }
			continue;
		}
		// 4) Des bijoux, une fois l'an, chez les tres riches.
		if (Date.Month == 11 && L.Money > (int64)M.JewelFromMouths * Usual) { MintLose(World, L, L.Money * M.JewelPerMilleYear / CtyOne); }
	}
	// Le domaine aussi : la vaisselle, les bagues, les dots.
	if (Date.Month == 11 && Hall) { MintLose(World, *Hall, Hall->Money * M.JewelPerMilleYear / CtyOne); }
}

void HoardOnDeath(FSimWorld& World, FNpcId Dead)
{
	for (int32 i = World.Hoards.Num() - 1; i >= 0; --i)
	{
		FSimHoard& H = World.Hoards[i];
		if (H.Owner != Dead || H.bLost) { continue; }
		const FNpcRecord* T = H.Told.IsValid() ? World.FindNpc(H.Told) : nullptr;
		FSimLocation* Home = T && IsSimulatedNpc(*T) ? SimStock::Find(World, T->State.Home) : nullptr;
		if (Home) { Home->Money += H.Money; World.Hoards.RemoveAt(i); ++World.MintStats.DugUp; continue; }
		H.bLost = 1;                                                // il reste dans le sol, a sa place
		++World.MintStats.LostHoards;
		World.MintStats.Story = FString::Printf(TEXT("%u est mort sans dire ou il avait enterre %d deniers, en (%d, %d)."), Dead.Value, H.Money, H.MeterX, H.MeterY);
	}
}

int64 DigUpHoards(FSimWorld& World, FNpcId Player, FIntPoint Center, int32 Radius)
{
	FNpcRecord* P = World.FindNpc(Player);
	if (!P || P->Identity.Kind != ENpcKind::PlayerCharacter || Radius <= 0) { return 0; }
	Radius = FMath::Min(Radius, 10);
	int64 Found = 0;
	for (int32 i = World.Hoards.Num() - 1; i >= 0; --i)
	{
		const FSimHoard& H = World.Hoards[i];
		const int64 DX = H.MeterX - Center.X, DY = H.MeterY - Center.Y;
		if (DX * DX + DY * DY > (int64)Radius * Radius) { continue; }
		Found += H.Money;
		World.Hoards.RemoveAt(i);
		++World.MintStats.FoundByPlayers;
	}
	P->State.Money += Found;
	return Found;
}

FString DescribeMint(const FSimWorld& World)
{
	const FCountryDef& C = CountryOf(World);
	int32 Lost = 0;
	int64 InSoil = 0;
	for (const FSimHoard& H : World.Hoards) { Lost += H.bLost; InSoil += H.bLost ? H.Money : 0; }
	return FString::Printf(TEXT("Pays %s (%s) : champart %d, marche %d, moulin %d, four %d, impot %d. Monnaie : frappe %lld, donjons %lld, perdu %lld. Tresors : %d enterres en tout, %d repris, %d oublies dans le sol (%lld deniers), %d trouves par des joueurs. %s"),
		*C.Name, C.bSchoolForAll ? TEXT("ecole pour tous") : TEXT("ecole au choix"), C.Rent, C.MarketTax, C.Mill, C.Oven, C.HomeTax,
		World.Mint.Minted, World.Mint.FromDungeons, World.Mint.Lost, World.MintStats.Buried, World.MintStats.DugUp, Lost, InSoil, World.MintStats.FoundByPlayers, *World.MintStats.Story);
}

// =====================================================================
//  L'ecole
// =====================================================================
int32 LettersOf(const FSimWorld& World, FNpcId Npc)
{
	const int32 At = CtyPupilAt(World, Npc);
	return World.Pupils.IsValidIndex(At) && World.Pupils[At].Npc == Npc ? World.Pupils[At].Tenths / 10 : 0;
}

bool IsSchoolDay(const FSimWorld& World, int64 Day)
{
	const int32 Month = SimCalendar::ToDate(Day * SimTime::Day).Month;
	return (Month == 11 || Month <= 1) && !IsRestDay(World, Day) && !IsMarketDay(World, Day);   // cinq jours sur sept
}

bool GoesToSchool(const FSimWorld& World, FNpcId Npc)
{
	const int32 At = CtyPupilAt(World, Npc);
	return World.Pupils.IsValidIndex(At) && World.Pupils[At].Npc == Npc && World.Pupils[At].bGoes;
}

void AddSchoolOptions(const FSimWorld& World, const FNpcRecord& R, FActivityOptions& Options)
{
	if (!LordOn(World) || !World.School.bEnabled || World.Pupils.Num() == 0) { return; }
	const int32 Minute = (int32)((World.Now % SimTime::Day) * 1440 / SimTime::Day);
	if (Minute < World.School.FromMinute || Minute > World.School.ToMinute || !IsSchoolDay(World, World.Now / SimTime::Day)) { return; }
	const int32 At = CtyPupilAt(World, R.Identity.Id);
	if (!World.Pupils.IsValidIndex(At) || World.Pupils[At].Npc != R.Identity.Id || !World.Pupils[At].bGoes || World.Pupils[At].LastDay == (uint8)CtyToday(World)) { return; }
	const FLocationId School = CtySchool(World);
	if (!School.IsValid()) { return; }
	const int32 Fatigue = R.Needs[(int32)ENeed::Fatigue].ValueAt(World.Now);
	const int32 C[] = { 850, SimUtility::InvQuadratic(Fatigue) };
	FActivityOption& O = Options.AddDefaulted_GetRef();
	O.Option = EActivityOption::School;
	O.Choice.Type = ENpcActivity::School;
	O.Choice.Location = School;
	O.Choice.DurationMinutes = World.School.Minutes;
	O.Score = SimUtility::Combine(C, UE_ARRAY_COUNT(C));
	O.AddTerm(EScoreTerm::Urgency, C[0]);
	O.AddTerm(EScoreTerm::Fatigue, C[1]);
}

void SchoolLessonEnd(FSimWorld& World, FNpcId Npc, int32 Minutes)
{
	FSimPupil* P = CtyPupil(World, Npc);
	const FNpcRecord* R = World.FindNpc(Npc);
	if (!P || !R || P->LastDay == (uint8)CtyToday(World)) { return; }
	const FSchoolRules& S = World.School;
	P->LastDay = (uint8)CtyToday(World);
	P->WinterDays = (uint8)FMath::Min(255, P->WinterDays + 1);
	// Un hiver complet vaut 12 points, selon sa curiosite et sa discipline. La somme des jours ne perd rien a l'arrondi.
	const int32 Gift = CtyOne + 2 * PersonalityAt(World, *R, EPersonalityAxis::Curiosity) + 2 * PersonalityAt(World, *R, EPersonalityAxis::Discipline);
	const int32 Total = S.GainPerWinter * 10 * FMath::Clamp(Gift, 500, 1500) / CtyOne * FMath::Clamp(Minutes, 0, S.Minutes) / FMath::Max(1, S.Minutes);
	const int32 D = FMath::Min<int32>(P->WinterDays, S.WinterDays);
	const int32 Gain = P->WinterDays <= S.WinterDays ? Total * D / S.WinterDays - Total * (D - 1) / S.WinterDays : 0;
	P->Tenths = (uint16)FMath::Min(1000, P->Tenths + Gain);
	++World.SchoolStats.Days;
	if (!CountryOf(World).bSchoolForAll)
	{
		FSimLocation* Home = SimStock::Find(World, R->State.Home);
		FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
		const int64 Fee = Home && Hall ? FMath::Clamp<int64>((int64)S.FeePerDay * World.MarketLevel / CtyOne, 0, FMath::Max<int64>(0, Home->Money)) : 0;
		if (Fee > 0) { PayMoney(*Home, *Hall, Fee); World.SchoolStats.Fees += Fee; }
	}
}

namespace
{
	// Les familles comparent. Filles et garcons a egalite : le sexe n'est lu nulle part ici.
	bool CtyFamilySends(const FSimWorld& World, const FNpcRecord& Child, const FNpcRecord* Head)
	{
		const FSimLocation* Home = FindLocation(World, Child.State.Home);
		if (!Home || !Head) { return false; }
		const int64 Price = FMath::Max<int64>(1, (int64)World.School.FeePerDay * World.School.WinterDays * World.MarketLevel / CtyOne);
		const int32 Ease = (int32)FMath::Clamp<int64>(Home->Money * 100 / Price - 150, -300, 300);
		const int32 Hands = FindParcel(World, Home->Id) ? 60 * FMath::Max(0, Child.GetAgeYears(World.Now) - 9) : 0;   // l'hiver, un petit ne manque pas
		const int32 Hope = 2 * PersonalityAt(World, *Head, EPersonalityAxis::Ambition) + 3 * (ValueAt(World, *Head, ESimValue::Family) - 50) + LettersOf(World, Head->Identity.Id);
		const int32 Taste = PersonalityAt(World, Child, EPersonalityAxis::Curiosity) + PersonalityAt(World, Child, EPersonalityAxis::Discipline) / 2;
		return Ease + Hope + Taste - Hands > 0;
	}
}

void SchoolVillageDay(FSimWorld& World, const FSimDate& Date)
{
	if (!LordOn(World) || !World.School.bEnabled) { return; }
	const FSchoolRules& S = World.School;
	// Au premier jour, ceux dont le metier demande de lire savent lire. Les autres, un peu, parfois.
	if (!World.bSchoolSeeded)
	{
		World.bSchoolSeeded = true;
		for (int32 i = 0; i < World.Population.Num(); ++i)
		{
			const FNpcRecord& R = World.Population[i];
			if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 16) { continue; }
			const FSimJobDef* Job = FindJob(World, R.State.Job);
			const bool bLearned = (Job && (Job->PlaceType == FName(TEXT("School")) || Job->PlaceType == FName(TEXT("Market")))) || IsNoble(World, R);
			const int32 Know = bLearned ? 700 + CtyDraw(World, 10, R.Identity.Id.Value, 0, 250) : CtyDraw(World, 11, R.Identity.Id.Value, 0, 999) < 150 ? 200 + CtyDraw(World, 12, R.Identity.Id.Value, 0, 350) : 0;
			if (Know > 0) { CtyMakePupil(World, R.Identity.Id).Tenths = (uint16)Know; }
		}
	}
	if (Date.DayOfMonth != 1) { return; }
	const FNpcRecord* Teacher = nullptr;
	int32 Teachers = 0;
	for (const FNpcRecord& R : World.Population) { if (CtyIsTeacher(World, R)) { ++Teachers; if (!Teacher) { Teacher = &R; } } }

	if (Date.Month == 11)                                          // la rentree
	{
		for (FSimPupil& P : World.Pupils) { P.bGoes = 0; P.WinterDays = 0; P.Told = 0; }
		if (Teachers == 0 || !CtySchool(World).IsValid()) { return; }   // ni maitre ni salle : pas d'ecole, meme obligatoire
		const bool bAll = CountryOf(World).bSchoolForAll;
		TArray<const FNpcRecord*> Eldest;
		if (!bAll)
		{
			Eldest.Init(nullptr, World.Locations.Num());
			for (const FNpcRecord& R : World.Population)
			{
				const int32 At = (int32)R.State.Home.Value - 1;
				if (IsSimulatedNpc(R) && Eldest.IsValidIndex(At) && (!Eldest[At] || R.Identity.BirthTime < Eldest[At]->Identity.BirthTime)) { Eldest[At] = &R; }
			}
		}
		int32 Room = Teachers * S.PupilsPerTeacher;
		TArray<FNpcId> Go;
		for (const FNpcRecord& R : World.Population)
		{
			const int32 Age = IsSimulatedNpc(R) ? R.GetAgeYears(World.Now) : 0;
			if (Age < S.MinAge || Age > S.MaxAge || Room <= 0) { continue; }
			const int32 At = (int32)R.State.Home.Value - 1;
			if (!bAll && !CtyFamilySends(World, R, Eldest.IsValidIndex(At) ? Eldest[At] : nullptr)) { ++World.SchoolStats.Refused; continue; }
			Go.Add(R.Identity.Id);
			--Room;
		}
		for (const FNpcId Id : Go) { CtyMakePupil(World, Id).bGoes = 1; }
		World.SchoolStats.Enrolled += Go.Num();
		return;
	}
	if (!Teacher || (Date.Month > 2)) { return; }
	const FNpcId TeacherId = Teacher->Identity.Id;
	TArray<FNpcId> Class;
	for (const FSimPupil& P : World.Pupils) { if (P.bGoes && P.WinterDays >= 5) { Class.Add(P.Npc); } }

	// Janvier et fevrier : le maitre raconte ce qu'il croit. Vrai ou faux, l'enfant le croit fort.
	if (Date.Month <= 1)
	{
		const TArray<FSimFact> Knows(FactsOf(World, TeacherId));
		if (Knows.Num() == 0) { return; }
		const FSimFact F = Knows[CtyDraw(World, 13, TeacherId.Value, (uint64)CtyToday(World), Knows.Num() - 1)];
		for (const FNpcId Id : Class)
		{
			FSimPupil* P = CtyPupil(World, Id);
			if (!P || P->Told >= S.BeliefsPerWinter || F.Subject == Id) { continue; }
			++P->Told;
			WitnessFact(World, Id, F.Type, F.Subject, F.Object, FMath::Max(700, F.Certainty()));   // « le maitre l'a dit »
			++World.SchoolStats.Beliefs;
			if (World.SchoolStats.Story.IsEmpty()) { World.SchoolStats.Story = FString::Printf(TEXT("%u, le maitre, dit a sa classe que %u %s ; l'enfant %u le croit."), TeacherId.Value, F.Subject.Value, FactDef(F.Type).Name, Id.Value); }
		}
		return;
	}
	// Mars : l'ecole ferme. Un point de caractere, vers celui du maitre.
	const FNpcRecord* T = World.FindNpc(TeacherId);
	const int32 Want[2] = { PersonalityAt(World, *T, EPersonalityAxis::Curiosity), PersonalityAt(World, *T, EPersonalityAxis::Discipline) };
	for (const FNpcId Id : Class)
	{
		const EPersonalityAxis Axes[2] = { EPersonalityAxis::Curiosity, EPersonalityAxis::Discipline };
		for (int32 k = 0; k < 2; ++k)
		{
			const FNpcRecord* R = World.FindNpc(Id);
			const int32 Gap = R && IsSimulatedNpc(*R) ? Want[k] - PersonalityAt(World, *R, Axes[k]) : 0;
			if (FMath::Abs(Gap) > S.TraitGap) { DriftPersonality(World, Id, Axes[k], Gap > 0 ? 1 : -1); }
		}
	}
	for (FSimPupil& P : World.Pupils) { P.bGoes = 0; }
}

FString DescribeSchool(const FSimWorld& World)
{
	int32 Read = 0, Count = 0, Adults = 0;
	for (const FNpcRecord& R : World.Population)
	{
		if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 16) { continue; }
		++Adults;
		const int32 L = LettersOf(World, R.Identity.Id);
		Read += L >= World.School.ReadFrom ? 1 : 0;
		Count += L >= World.School.CountFrom ? 1 : 0;
	}
	const FSchoolStats& S = World.SchoolStats;
	return FString::Printf(TEXT("Ecole : %d inscriptions, %d refus des familles, %lld jours de classe, %lld deniers. Sur %d adultes, %d savent lire et %d tiennent des comptes. %d croyances du maitre. %s"),
		S.Enrolled, S.Refused, S.Days, S.Fees, Adults, Read, Count, S.Beliefs, *S.Story);
}

// =====================================================================
//  Sauvegarde
// =====================================================================
static FArchive& operator<<(FArchive& Ar, FSimHoard& H) { return Ar << H.Owner << H.Money << H.MeterX << H.MeterY << H.Day << H.Told << H.bLost; }
static FArchive& operator<<(FArchive& Ar, FSimPupil& P) { return Ar << P.Npc << P.Tenths << P.WinterDays << P.bGoes << P.Told << P.LastDay; }

void SerializeCountryBlock(FArchive& Ar, FSimWorld& World)
{
	SimArchive::SerializeName(Ar, World.Country);                  // le NOM, jamais le rang
	Ar << World.Mint.Minted << World.Mint.FromDungeons << World.Mint.Lost;
	Ar << World.Hoards << World.Pupils << World.bSchoolSeeded;
}

bool ValidateCountry(const FSimWorld& World, FString& OutError)
{
	for (const FSimHoard& H : World.Hoards) { if (H.Money <= 0) { OutError = TEXT("Tresor vide"); return false; } }
	for (int32 i = 0; i < World.Pupils.Num(); ++i)
	{
		if (World.Pupils[i].Tenths > 1000 || (i > 0 && World.Pupils[i - 1].Npc.Value >= World.Pupils[i].Npc.Value)) { OutError = TEXT("Eleves : ordre, doublon ou savoir impossible"); return false; }
	}
	return World.Mint.Lost >= 0 && World.Mint.Minted >= 0;
}
