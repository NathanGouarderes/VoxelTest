#include "Sim/SimLegend.h"
#include "Sim/SimWorld.h"
#include "Sim/SimCalendar.h"
#include "Sim/SimArchive.h"
#include "Sim/SimBond.h"
#include "Sim/SimHealth.h"
#include "Catalog/SimCatalog.h"
#include "Random/SimSeed.h"
#include "Algo/BinarySearch.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

DEFINE_LOG_CATEGORY_STATIC(LogSimLegend, Log, All);

// Phase 11D : les legendes. Noms prefixes "Leg". La vraie force n'est pas ici : SimLegendTruth.cpp.
namespace
{
	constexpr int32 LegOne = 1000;
	int32 LegToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
	int32 LegRoll(uint64 Key, int32 Max) { FSimRandom Rng(Key); return (int32)Rng.RangeInt(0, FMath::Max(0, Max)); }
	int32 LegDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
	{
		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Legend), Use);
		return LegRoll(SimSeed::Combine(SimSeed::Combine(Key, A), B), Max);
	}
	const FNpcRecord* LegLive(const FSimWorld& World, FNpcId Id) { const FNpcRecord* R = Id.IsValid() ? World.FindNpc(Id) : nullptr; return R && IsSimulatedNpc(*R) ? R : nullptr; }
	bool LegAdult(const FSimWorld& World, const FNpcRecord& R) { return IsSimulatedNpc(R) && R.GetAgeYears(World.Now) >= 16; }
	bool LegHolds(const FSimWorld& World, FNpcId Who, FNpcId Hero)
	{
		for (const FSimFact& F : FactsOf(World, Who)) { if (F.Type == EFactType::Exploit && F.Subject == Hero) { return true; } }
		return false;
	}
	const FSimDrained* LegDrained(const FSimWorld& World, FNpcId Id)
	{
		const int32 At = Algo::LowerBoundBy(World.Legends.Drained, Id.Value, [](const FSimDrained& D) { return D.Npc.Value; });
		return World.Legends.Drained.IsValidIndex(At) && World.Legends.Drained[At].Npc == Id ? &World.Legends.Drained[At] : nullptr;
	}

	bool LegRead(const FString& Json, const TCHAR* File, TFunctionRef<void(const FJsonObject&, FName)> Row, TArray<FString>& OutErrors)
	{
		const int32 Before = OutErrors.Num();
		TArray<TSharedPtr<FJsonValue>> Rows;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
		if (!FJsonSerializer::Deserialize(Reader, Rows)) { OutErrors.Add(FString::Printf(TEXT("%s : JSON illisible"), File)); return false; }
		TSet<FName> Seen;
		for (const TSharedPtr<FJsonValue>& V : Rows)
		{
			const TSharedPtr<FJsonObject>* Obj = nullptr;
			FString Key;
			if (!V.IsValid() || !V->TryGetObject(Obj) || !(*Obj)->TryGetStringField(TEXT("Key"), Key) || Key.IsEmpty() || Seen.Contains(FName(*Key))) { OutErrors.Add(FString::Printf(TEXT("%s : cle vide ou en double"), File)); continue; }
			Seen.Add(FName(*Key));
			Row(**Obj, FName(*Key));
		}
		return OutErrors.Num() == Before;
	}

	// ---------- Prier l'un d'eux ----------
	void LegDevotion(FSimWorld& World)
	{
		FSimLegends& L = World.Legends;
		L.Devotion.SetNumZeroed(World.Population.Num());
		const TArray<FLegendDef>& Defs = World.LegendBook->Legends;
		TArray<int32> Of[(int32)EPowerSource::Count];
		for (int32 k = 0; k < Defs.Num(); ++k) { if (Defs[k].IsActive()) { Of[(int32)Defs[k].Power].Add(k); } }
		for (int32 i = 0; i < World.Population.Num() && i < World.Faiths.Num(); ++i)
		{
			const FNpcRecord& R = World.Population[i];
			if (!IsSimulatedNpc(R)) { L.Devotion[i] = 0; continue; }
			const FSimFaith& F = World.Faiths[i];
			const int32 Had = (int32)L.Devotion[i] - 1;
			const EPowerSource P = PowerOfSchool(World, F.School);
			const bool bKeeps = Defs.IsValidIndex(Had) && Defs[Had].IsActive() && Defs[Had].Power == P && F.Faith >= World.LegendRules.PrayFrom - 10;
			if (bKeeps) { continue; }
			L.Devotion[i] = 0;
			const TArray<int32>& Mine = Of[(int32)P];
			if (F.Faith < World.LegendRules.PrayFrom || Mine.Num() == 0) { continue; }
			// Celui de sa mere, le plus souvent. Sinon le sien.
			const int32* M = R.Identity.Mother.IsValid() ? World.IndexById.Find(R.Identity.Mother.Value) : nullptr;
			const int32 Hers = M ? (int32)L.Devotion[*M] - 1 : INDEX_NONE;
			const bool bHers = Mine.Contains(Hers) && LegDraw(World, 1, R.Identity.Seed, 0) < 700;
			L.Devotion[i] = (uint8)(1 + (bHers ? Hers : Mine[LegDraw(World, 2, R.Identity.Seed, 0, Mine.Num() - 1)]));
		}
	}

	void LegCountPrayer(FSimWorld& World)
	{
		FSimLegends& L = World.Legends;
		for (int64& P : L.Prayer) { P = 0; }
		for (int32 i = 0; i < L.Devotion.Num() && i < World.Faiths.Num(); ++i)
		{
			if (L.Devotion[i] == 0 || !L.Prayer.IsValidIndex(L.Devotion[i] - 1) || !IsSimulatedNpc(World.Population[i])) { continue; }
			L.Prayer[L.Devotion[i] - 1] += (int64)World.Faiths[i].Potential * World.Faiths[i].Faith / 100;
		}
	}

	// L'energie revient en un mois ; puis la ligne s'efface.
	void LegRecover(FSimWorld& World)
	{
		TArray<FSimDrained>& Rows = World.Legends.Drained;
		const int32 Today = LegToday(World), Back = World.LegendRules.DrainBack;
		for (const FSimDrained& D : Rows)
		{
			const int32* i = World.IndexById.Find(D.Npc.Value);
			if (i && World.Faiths.IsValidIndex(*i)) { World.Faiths[*i].Potential = (uint8)((int32)D.Before * FMath::Clamp(Today - D.Day, 0, Back) / Back); }
		}
		Rows.RemoveAll([&World, Today, Back](const FSimDrained& D) { return Today - D.Day >= Back || !LegLive(World, D.Npc); });
	}

	// ---------- Une religion nait ----------
	/** Ce qui le pousse : une perte, ou il n'a rien. */
	bool LegLacks(const FSimWorld& World, const FNpcRecord& R)
	{
		if (EmotionLevel(World, R, EEmotion::Grief) >= 150 || RankOf(World, R) == ERank::Destitute) { return true; }
		for (int32 k = World.Explanations.Num() - 1; k >= 0 && LegToday(World) - World.Explanations[k].Day < 2 * 365; --k)
		{
			if (World.Explanations[k].Npc == R.Identity.Id && World.Explanations[k].Event <= (uint8)EFaithEvent::DeathOfParent) { return true; }
		}
		return false;
	}

	bool LegMayFollow(const FSimWorld& World, FNpcId Id, uint8 Base)
	{
		const FNpcRecord* R = LegLive(World, Id);
		const FSimFaith* F = R ? FaithOf(World, *R) : nullptr;
		if (!F || R->GetAgeYears(World.Now) < 16 || F->Has(FaithFlag::Pretends) || FindOutlaw(World, Id) || MembershipsOf(World, Id).Num() >= World.Society.Groups.MaxPerNpc) { return false; }
		const FSimJobDef* Job = FindJob(World, R->State.Job);
		return PowerOfSchool(World, F->School) == PowerOfSchool(World, Base) && !(Job && Job->bClergy) && !BranchOf(World, Id);
	}

	bool LegFound(FSimWorld& World, const FSimExploit& E, FNpcId Preacher)
	{
		const FLegendRules& X = World.LegendRules;
		const FNpcRecord* P = LegLive(World, Preacher);
		const FSimFaith* F = P ? FaithOf(World, *P) : nullptr;
		if (!F) { return false; }
		const uint8 Base = F->School;
		// Douze qui se CONNAISSENT : ses amis, puis les amis de ceux qui le suivent. Jamais un tirage dans tout le village.
		TArray<FNpcId> Twelve = { Preacher };
		for (int32 k = 0; k < Twelve.Num() && Twelve.Num() < X.Twelve; ++k)
		{
			TArray<FNpcId> Known, More;
			FriendsOf(World, Twelve[k], Known);
			FriendCandidates(World, Twelve[k], More);
			for (const FNpcId N : More) { Known.AddUnique(N); }
			for (const FNpcId N : Known)
			{
				if (Twelve.Num() >= X.Twelve) { break; }
				if (Twelve.Contains(N) || !LegMayFollow(World, N, Base) || GetOpinion(World, N, Twelve[k], World.Now) < 5) { continue; }
				if (LegHolds(World, N, E.Hero) || N == E.Hero || LegDraw(World, 11, N.Value, E.Hero.Value) < 250) { Twelve.Add(N); }
			}
		}
		if (Twelve.Num() < X.Twelve) { ++World.LegendStats.Failed; return false; }

		FSimBranch B;
		B.Hero = E.Hero;
		B.Preacher = Preacher;
		B.BornDay = LegToday(World);
		B.Base = Base;
		B.Kind = E.Kind;
		B.Most = Twelve.Num();
		// Une ou deux regles changent, jamais plus : elle reste une branche.
		const FSchoolDef* S = SchoolDef(World, Base);
		for (int32 t = 1; t < (int32)ETaboo::Count; ++t) { if (S->TabooWeight[t] > (B.Dropped ? S->TabooWeight[B.Dropped] : 0)) { B.Dropped = (uint8)t; } }
		TArray<uint8> Free;
		for (int32 t = 1; t < (int32)ETaboo::Count; ++t) { if (S->TabooWeight[t] == 0 && t != (int32)ETaboo::WelcomeBearer) { Free.Add((uint8)t); } }
		if (Free.Num() > 0 && (B.Dropped == 0 || LegDraw(World, 12, E.Hero.Value, Preacher.Value) < 500)) { B.Added = Free[LegDraw(World, 13, E.Hero.Value, Preacher.Value, Free.Num() - 1)]; }
		if (const FNpcRecord* H = LegLive(World, E.Hero))
		{
			const int32 Proud = PersonalityAt(World, *H, EPersonalityAxis::Ambition) - PersonalityAt(World, *H, EPersonalityAxis::Honesty);
			B.Mood = Proud >= 60 ? 2 : PersonalityAt(World, *H, EPersonalityAxis::Courage) < -10 ? 1 : 0;
			AddFeeling(World, E.Hero, B.Mood == 1 ? EEmotion::Fear : EEmotion::Pride, 200, EFeelingCause::Prayed, Preacher.Value);
		}
		B.Group = NewGroupId(World);
		AddGroup(World, B.Group, EGroupKind::Branch, Preacher, World.Cult.Place).School = Base;
		for (const FNpcId N : Twelve) { JoinGroup(World, N, B.Group, N == Preacher ? EGroupRole::Head : EGroupRole::Member, 70); }
		World.Legends.Branches.Add(B);
		++World.LegendStats.Born;
		FString Rule;
		if (B.Dropped) { Rule += FString::Printf(TEXT(" n'interdit plus : %s."), TabooName((ETaboo)B.Dropped)); }
		if (B.Added) { Rule += FString::Printf(TEXT(" interdit en plus : %s."), TabooName((ETaboo)B.Added)); }
		World.LegendStats.Birth = FString::Printf(TEXT("jour %d : %u (%d ans) preche au nom de %u, qui %s le jour %d. Douze le suivent. C'est une branche de %s ; elle%s"), B.BornDay, Preacher.Value,
			World.FindNpc(Preacher)->GetAgeYears(World.Now), E.Hero.Value, ExploitName((EExploit)E.Kind), E.Day, *S->Id.ToString(), *Rule);
		return true;
	}

	void LegExploitsMonth(FSimWorld& World)
	{
		const FLegendRules& X = World.LegendRules;
		const int32 Today = LegToday(World);
		TArray<FSimExploit>& Rows = World.Legends.Exploits;
		Rows.RemoveAll([Today, &X](const FSimExploit& E) { return Today - E.Day > X.TalkedDays; });
		for (int32 e = 0; e < Rows.Num(); ++e)
		{
			const FSimExploit E = Rows[e];
			if (E.bTried || World.Legends.Branches.ContainsByPredicate([&E](const FSimBranch& B) { return B.Hero == E.Hero; })) { continue; }
			TArray<int32> Know;
			int32 Living = 0;
			for (int32 i = 0; i < World.Population.Num(); ++i)
			{
				if (!LegAdult(World, World.Population[i])) { continue; }
				++Living;
				if (LegHolds(World, World.Population[i].Identity.Id, E.Hero)) { Know.Add(i); }
			}
			if (Know.Num() < FMath::Max(X.KnowLeast, Living * X.KnowPerMille / LegOne)) { continue; }
			for (const int32 i : Know)
			{
				const FNpcRecord& R = World.Population[i];
				const FNpcId Id = R.Identity.Id;
				const FSimFaith* F = FaithOf(World, R);
				if (!F || Id == E.Hero || !SchoolDef(World, F->School) || F->Faith < X.PreachFaith || PersonalityAt(World, R, EPersonalityAxis::Sociability) < 10) { continue; }
				if (!LegLacks(World, R) || !LegMayFollow(World, Id, F->School) || LegDraw(World, 10, Id.Value, (uint64)Today) >= X.PreachPerMille) { continue; }
				Rows[e].bTried = 1;
				LegFound(World, E, Id);
				break;
			}
		}
	}

	void LegBranchesMonth(FSimWorld& World)
	{
		const FLegendRules& X = World.LegendRules;
		const int32 Today = LegToday(World);
		for (int32 b = 0; b < World.Legends.Branches.Num(); ++b)
		{
			const FSimBranch B = World.Legends.Branches[b];
			if (B.EndDay != 0) { continue; }
			TArray<FNpcId> Who;
			MembersOf(World, B.Group, Who);
			const bool bHero = LegLive(World, B.Hero) != nullptr;
			// Les signes d'un heros vivant : plus on le prie, plus il en montre.
			if (bHero && Who.Num() > 1 && LegDraw(World, 14, B.Hero.Value, (uint64)Today) < HeroForce(World, B.Hero))
			{
				const FNpcId Sees = Who[LegDraw(World, 15, B.Hero.Value, (uint64)Today, Who.Num() - 1)];
				if (Sees != B.Hero && LegLive(World, Sees)) { FaithProof(World, Sees, B.Hero); ++World.LegendStats.HeroSigns; }
			}
			for (const FNpcId N : Who)
			{
				// Partir : la ferveur passe, deux fois plus vite sans heros.
				const FNpcRecord* R = LegLive(World, N);
				const FSimFaith* F = R ? FaithOf(World, *R) : nullptr;
				const bool bStill = F && PowerOfSchool(World, F->School) == PowerOfSchool(World, B.Base);
				const int32 Fade = X.LeavePerMille * (150 - (F ? F->Faith : 0)) / 100 * (bHero ? 1 : 2);
				if (!bStill || LegDraw(World, 16, N.Value, (uint64)Today) < Fade) { LeaveGroup(World, N, B.Group); continue; }
				if (LegDraw(World, 17, N.Value, (uint64)Today) >= X.JoinPerMille * (bHero ? 2 : 1)) { continue; }
				TArray<FNpcId> Friends;
				FriendsOf(World, N, Friends);
				for (const FNpcId Kin : { R->State.Spouse, R->Identity.Mother, R->Identity.Father }) { if (Kin.IsValid()) { Friends.AddUnique(Kin); } }
				if (Friends.Num() == 0) { continue; }
				const FNpcId To = Friends[LegDraw(World, 18, N.Value, (uint64)Today, Friends.Num() - 1)];
				if (LegMayFollow(World, To, B.Base)) { JoinGroup(World, To, B.Group, EGroupRole::Member, 55); }
			}
			const FSimGroup* G = FindGroup(World, B.Group);
			const int32 Now = G ? G->Members : 0;
			World.Legends.Branches[b].Most = FMath::Max(B.Most, Now);
			if (Now >= 5) { continue; }
			// Elle finit : les derniers rentrent dans l'ecole dont elle venait.
			Who.Reset();
			if (G) { MembersOf(World, B.Group, Who); }
			for (const FNpcId N : Who) { LeaveGroup(World, N, B.Group); }
			World.Legends.Branches[b].EndDay = Today;
			++World.LegendStats.Ended;
			const FSchoolDef* S = SchoolDef(World, B.Base);
			World.LegendStats.End = FString::Printf(TEXT("jour %d : la branche nee le jour %d autour de %u s'eteint apres %d ans. Elle a compte %d fideles ; les %d derniers retournent a %s."), Today, B.BornDay, B.Hero.Value,
				(Today - B.BornDay) / SimCalendar::DaysPerYear, B.Most, Now, S ? *S->Id.ToString() : TEXT("rien"));
		}
	}
}

// =====================================================================
//  Fonctions pures
// =====================================================================
int32 BornPotential(const FLegendRules& X, int32 Mother, int32 Father, uint64 Seed)
{
	FSimRandom Rng(Seed);
	int32 V = ((Mother + Father) / 2 + X.Pull) / 2 + (int32)Rng.RangeInt(-X.Spread, X.Spread);
	while (V < 100 && (int32)Rng.RangeInt(0, 999) < X.GiftPerMille) { V += X.Gift; }
	return FMath::Clamp(V, 0, 100);
}

int32 SettledPotential(const FLegendRules& X, uint64 Seed)
{
	// Seize ancetres a la moyenne du monde, puis les generations qui suivent.
	int32 P[16];
	for (int32& V : P) { V = X.Pull + 5; }
	int32 Step = 0;
	for (int32 n = 16; n > 1; n /= 2)
	{
		for (int32 k = 0; k < n / 2; ++k) { P[k] = BornPotential(X, P[2 * k], P[2 * k + 1], SimSeed::Combine(Seed, (uint64)(1 + Step++))); }
	}
	return P[0];
}

int64 IntegerCubeRoot(int64 Value)
{
	if (Value <= 0) { return 0; }
	int64 Root = 0;
	for (int32 Bit = 20; Bit >= 0; --Bit)                          // 2^21 au cube est hors d'un int64 : la reponse tient sur 21 bits
	{
		const int64 Try = Root | ((int64)1 << Bit);
		if (Try * Try <= Value / Try) { Root = Try; }              // sans jamais deborder
	}
	return Root;
}

int64 PrayerForce(int64 Prayer)
{
	const FLegendRules X;
	return FMath::Min<int64>(X.PrayerCap, X.PrayerFactor * IntegerCubeRoot(Prayer));
}

bool MasterBornCorrupt(uint64 WorldSeed, uint64 Appearance)
{
	return LegRoll(SimSeed::Combine(SimSeed::Combine(SimSeed::Combine(WorldSeed, (uint64)ESeedDomain::Legend), 90), Appearance), 99999) == 0;
}

// =====================================================================
//  Les tables
// =====================================================================
bool ParseLegends(const FString& Json, FLegendBook& Out, TArray<FString>& OutErrors)
{
	return LegRead(Json, TEXT("Legends.json"), [&Out, &OutErrors](const FJsonObject& O, FName Key)
	{
		FLegendDef& L = Out.Legends.AddDefaulted_GetRef();
		L.Key = Key;
		FString Power;
		O.TryGetStringField(TEXT("Name"), L.Name); O.TryGetStringField(TEXT("Domain"), L.Domain); O.TryGetStringField(TEXT("Story"), L.Story);
		O.TryGetStringField(TEXT("Place"), L.Place); O.TryGetStringField(TEXT("Symbol"), L.Symbol); O.TryGetStringField(TEXT("Power"), Power);
		for (uint8 p = 1; p < (uint8)EPowerSource::Count; ++p) { if (Power == PowerKey((EPowerSource)p)) { L.Power = (EPowerSource)p; } }
		if (!L.Name.IsEmpty() && L.Power == EPowerSource::None) { OutErrors.Add(FString::Printf(TEXT("Legends.json : '%s' a un nom, mais sa religion manque ou est inconnue"), *Key.ToString())); }
		if (O.HasField(TEXT("Force"))) { OutErrors.Add(FString::Printf(TEXT("Legends.json : '%s' porte une force. Elle va dans LegendSecrets.json, jamais ici"), *Key.ToString())); }
	}, OutErrors) && Out.Legends.Num() <= 200;
}

bool ParseMasters(const FString& Json, FLegendBook& Out, TArray<FString>& OutErrors)
{
	return LegRead(Json, TEXT("Masters.json"), [&Out, &OutErrors](const FJsonObject& O, FName Key)
	{
		FMasterDef& M = Out.Masters.AddDefaulted_GetRef();
		M.Key = Key;
		double Rank = 0;
		O.TryGetStringField(TEXT("Name"), M.Name);
		O.TryGetNumberField(TEXT("Rank"), Rank);
		O.TryGetBoolField(TEXT("bCanFall"), M.bCanFall);
		M.Rank = (int32)Rank;
		if (M.Rank < 1 || M.Rank > 7) { OutErrors.Add(FString::Printf(TEXT("Masters.json : '%s' : un rang de 1 a 7"), *Key.ToString())); }
		if (O.HasField(TEXT("Force"))) { OutErrors.Add(FString::Printf(TEXT("Masters.json : '%s' porte une force. Elle va dans LegendSecrets.json, jamais ici"), *Key.ToString())); }
	}, OutErrors) && Out.Masters.Num() <= 7;
}

TSharedPtr<const FLegendBook> LoadDefaultLegends()
{
	static TSharedPtr<const FLegendBook> Cached;
	if (Cached.IsValid()) { return Cached; }
	TSharedPtr<FLegendBook> Book = MakeShared<FLegendBook>();
	TArray<FString> Errors;
	FString Text;
	if (FFileHelper::LoadFileToString(Text, *FPaths::Combine(GetDefaultSimCatalogDirectory(), TEXT("Legends.json"))) && !ParseLegends(Text, *Book, Errors)) { Book->Legends.Reset(); }
	if (FFileHelper::LoadFileToString(Text, *FPaths::Combine(GetDefaultSimCatalogDirectory(), TEXT("Masters.json"))) && !ParseMasters(Text, *Book, Errors)) { Book->Masters.Reset(); }
	for (const FString& E : Errors) { UE_LOG(LogSimLegend, Error, TEXT("%s"), *E); }
	Cached = Book;
	return Cached;
}

// =====================================================================
//  Lire
// =====================================================================
bool LegendOn(const FSimWorld& World) { return World.LegendRules.bEnabled && World.LegendBook.IsValid() && World.Faiths.Num() > 0 && SocietyOn(World) && FaithOn(World); }

int32 FindLegend(const FSimWorld& World, FName Key) { return World.LegendBook.IsValid() ? World.LegendBook->Legends.IndexOfByPredicate([Key](const FLegendDef& L) { return L.Key == Key; }) : INDEX_NONE; }
int32 FindMaster(const FSimWorld& World, FName Key) { return World.LegendBook.IsValid() ? World.LegendBook->Masters.IndexOfByPredicate([Key](const FMasterDef& M) { return M.Key == Key; }) : INDEX_NONE; }

int64 LegendPrayer(const FSimWorld& World, int32 Legend)
{
	if (!World.LegendBook.IsValid() || !World.LegendBook->Legends.IsValidIndex(Legend) || !World.LegendBook->Legends[Legend].IsActive()) { return 0; }
	const int64 Here = World.Legends.Prayer.IsValidIndex(Legend) ? World.Legends.Prayer[Legend] : 0;
	// Les autres villes : on ne connait que leur nombre d'habitants. Un tiers par religion, la moitie prie, energie 34, foi 60.
	int32 Same = 0;
	for (const FLegendDef& L : World.LegendBook->Legends) { Same += L.IsActive() && L.Power == World.LegendBook->Legends[Legend].Power ? 1 : 0; }
	int64 Away = 0;
	for (const FSimTown& T : World.Towns) { Away += (int64)T.People * 34 * 60 / 100 / 6 / FMath::Max(1, Same); }
	const int32 Emptied = World.Legends.DrainDay.IsValidIndex(Legend) ? World.Legends.DrainDay[Legend] : 0;
	const int32 Back = World.LegendRules.DrainBack, Since = Emptied != 0 ? FMath::Clamp(LegToday(World) - Emptied, 0, Back) : Back;
	return Here + Away * Since / FMath::Max(1, Back);
}

int32 LegendWorkPerMille(const FSimWorld& World, FNpcId Npc)
{
	const FSimDrained* D = LegDrained(World, Npc);
	return D && LegToday(World) - D->Day < D->WorkDays ? World.LegendRules.TiredWork : LegOne;
}

const FSimBranch* BranchOf(const FSimWorld& World, FNpcId Npc)
{
	for (const FSimBranch& B : World.Legends.Branches)
	{
		if (B.EndDay != 0) { continue; }
		for (const FSimMember& M : MembershipsOf(World, Npc)) { if (M.Group == B.Group) { return &B; } }
	}
	return nullptr;
}

int32 BranchTabooWeight(const FSimWorld& World, FNpcId Npc, ETaboo Act, int32 SchoolWeight)
{
	const FSimBranch* B = World.Legends.Branches.Num() > 0 ? BranchOf(World, Npc) : nullptr;
	return !B ? SchoolWeight : B->Dropped == (uint8)Act ? 0 : B->Added == (uint8)Act ? 400 : SchoolWeight;
}

int32 HeroForce(const FSimWorld& World, FNpcId Npc)
{
	constexpr int32 Ordinary = 5;                                  // un habitant : 1 a 10
	if (!LegLive(World, Npc)) { return 0; }                        // mort, il est toujours prie, mais ne gagne plus rien
	int64 Sum = 0;
	for (const FSimBranch& B : World.Legends.Branches)
	{
		if (B.Hero != Npc || B.EndDay != 0) { continue; }
		TArray<FNpcId> Who;
		MembersOf(World, B.Group, Who);
		for (const FNpcId N : Who)
		{
			const FNpcRecord* R = N != Npc ? LegLive(World, N) : nullptr;
			const FSimFaith* F = R ? FaithOf(World, *R) : nullptr;
			Sum += F ? (int64)F->Potential * F->Faith / 100 : 0;
		}
	}
	return Ordinary + (int32)PrayerForce(Sum);
}

int32 HeroFightEdge(const FSimWorld& World, FNpcId Npc)
{
	if (!World.Legends.Branches.ContainsByPredicate([Npc](const FSimBranch& B) { return B.Hero == Npc && B.EndDay == 0; })) { return 0; }
	return FMath::Clamp((HeroForce(World, Npc) - 5) * World.LegendRules.HeroFightPerForce, 0, World.LegendRules.HeroFightMax);
}

int32 KiRankOf(const FSimWorld& World, const FNpcRecord& R)
{
	const FSimFaith* F = FaithOf(World, R);
	if (!F || PowerOfSchool(World, F->School) != EPowerSource::Ki) { return 0; }
	const FSimJobDef* Job = FindJob(World, R.State.Job);
	return Job && Job->bClergy ? 2 : World.Cult.Pupil == R.Identity.Id ? 1 : 0;
}

const TCHAR* ExploitName(EExploit Kind)
{
	static const TCHAR* Names[] = { TEXT("n'a rien fait"), TEXT("a sauve des gens du feu"), TEXT("a vaincu une bande"), TEXT("a nourri des affames"), TEXT("a survecu, seul, a ce qui tue"), TEXT("a sorti quelqu'un des gravats") };
	static_assert(UE_ARRAY_COUNT(Names) == (int32)EExploit::Count, "un nom par exploit");
	return Names[(int32)Kind < (int32)EExploit::Count ? (int32)Kind : 0];
}

// =====================================================================
//  Agir
// =====================================================================
void NoteExploit(FSimWorld& World, FNpcId Hero, EExploit Kind)
{
	const FNpcRecord* R = LegLive(World, Hero);
	if (!LegendOn(World) || !World.Legends.bSeeded || !R || R->GetAgeYears(World.Now) < 16 || Kind == EExploit::None) { return; }
	const int32 Today = LegToday(World);
	if (World.Legends.Exploits.ContainsByPredicate([Hero, Today](const FSimExploit& E) { return E.Hero == Hero && Today - E.Day < 365; })) { return; }
	FSimExploit E;
	E.Hero = Hero;
	E.Day = Today;
	E.Kind = (uint8)Kind;
	World.Legends.Exploits.Add(E);
	++World.LegendStats.Exploits[(int32)Kind];
	// Sa maison et ses amis l'ont vu. Le reste, ce sont les conversations.
	const FLocationId Home = R->State.Home;
	TArray<FNpcId> Friends;
	FriendsOf(World, Hero, Friends);
	WitnessHome(World, Home, EFactType::Exploit, Hero, (uint32)Kind);
	for (const FNpcId N : Friends) { if (LegLive(World, N)) { WitnessFact(World, N, EFactType::Exploit, Hero, (uint32)Kind); } }
	AddFeeling(World, Hero, EEmotion::Pride, 250, EFeelingCause::Prayed, 0);
}

int32 DrainFaithful(FSimWorld& World, int32 Legend)
{
	if (!LegendOn(World) || !World.LegendBook->Legends.IsValidIndex(Legend) || !World.LegendBook->Legends[Legend].IsActive() || !World.Legends.DrainDay.IsValidIndex(Legend)) { return 0; }
	const FLegendRules& X = World.LegendRules;
	const int32 Today = LegToday(World);
	World.Legends.DrainDay[Legend] = Today;
	TArray<FSimDrained>& Rows = World.Legends.Drained;
	TArray<FNpcId> Dead, Lost;
	int32 Emptied = 0;
	for (int32 i = 0; i < World.Population.Num() && i < World.Legends.Devotion.Num() && i < World.Faiths.Num(); ++i)
	{
		const FNpcRecord& R = World.Population[i];
		if (World.Legends.Devotion[i] != Legend + 1 || !IsSimulatedNpc(R)) { continue; }
		const FNpcId Id = R.Identity.Id;
		FSimFaith& F = World.Faiths[i];
		++Emptied;
		const int32 At = Algo::LowerBoundBy(Rows, Id.Value, [](const FSimDrained& D) { return D.Npc.Value; });
		if (!Rows.IsValidIndex(At) || Rows[At].Npc != Id)
		{
			FSimDrained New;
			New.Npc = Id;
			New.Before = F.Potential;
			Rows.Insert(New, At);
		}
		Rows[At].Day = Today;                                      // deja vide : le compte repart, son energie d'avant reste la meme
		Rows[At].WorkDays = (uint8)(X.TiredMin + LegDraw(World, 20, Id.Value, (uint64)Today, X.TiredMax - X.TiredMin));
		F.Potential = 0;
		const int32 Age = R.GetAgeYears(World.Now);
		const FSimIllness* Ill = FindVisibleIllness(World, Id);
		const bool bFrail = Age > X.DrainOldFrom || (Ill && Ill->Severity == (uint8)EIllnessSeverity::Grave);
		if (bFrail && Age >= 16 && LegDraw(World, 21, Id.Value, (uint64)Today) < X.DrainDeath) { Dead.Add(Id); }
		else { Lost.Add(Id); }
	}
	// Peu comprennent. Certains y voient un miracle, d'autres perdent la foi.
	for (const FNpcId Id : Lost)
	{
		const FSimFaith* F = FaithOf(World, *World.FindNpc(Id));
		const int32 Miracle = 300 + 4 * ((int32)F->Faith - 50) - LettersOf(World, Id) * 2;
		const bool bMiracle = LegDraw(World, 22, Id.Value, (uint64)Today) < Miracle;
		AddFeeling(World, Id, bMiracle ? EEmotion::Hope : EEmotion::Fear, 220, EFeelingCause::Emptied, 0);
		DriftFaith(World, Id, bMiracle ? 6 : -14);
	}
	// Ce que l'on raconte : quelqu'un est tombe, sans fievre ni blessure. Trois maisons l'ont vu, le reste se dira.
	for (int32 k = 0; k < FMath::Min(3, Lost.Num()); ++k)
	{
		const FNpcId Fell = Lost[LegDraw(World, 23, (uint64)k, (uint64)Today, Lost.Num() - 1)];
		WitnessHome(World, World.FindNpc(Fell)->State.Home, EFactType::Emptied, Fell, 0);
	}
	for (const FNpcId Id : Dead)
	{
		World.LegendStats.YoungDead += World.FindNpc(Id)->GetAgeYears(World.Now) < 16 ? 1 : 0;   // doit rester a zero
		KillNpc(World, Id, EChronicleType::Illness);
	}
	++World.LegendStats.Drains;
	World.LegendStats.Emptied += Emptied;
	World.LegendStats.DrainDead += Dead.Num();
	World.LegendStats.Drain = FString::Printf(TEXT("jour %d : tous ceux qui prient %s tombent au meme instant. %d personnes videes au village, %d mortes ; travail a %d pour mille pendant %d a %d jours."), Today,
		*World.LegendBook->Legends[Legend].Key.ToString(), Emptied, Dead.Num(), X.TiredWork, X.TiredMin, X.TiredMax);
	return Emptied;
}

bool MasterFall(FSimWorld& World, FName Key)
{
	const int32 M = FindMaster(World, Key);
	if (M == INDEX_NONE || !World.LegendBook->Masters[M].IsActive() || !World.Legends.Masters.IsValidIndex(M) || World.Legends.Masters[M].bFallen) { return false; }
	World.Legends.Masters[M].bFallen = true;
	World.Legends.Masters[M].FallDay = LegToday(World);
	if (!LegendOn(World)) { return true; }
	// Des recits, de la peur, des fideles qui s'en vont. Le reste attend le combat.
	int32 Shaken = 0;
	FNpcId First;
	TArray<FNpcId> All;
	for (const FNpcRecord& R : World.Population) { if (LegAdult(World, R)) { All.Add(R.Identity.Id); } }
	for (const FNpcId Id : All)
	{
		const FSimFaith* F = FaithOf(World, *World.FindNpc(Id));
		const bool bKi = F && PowerOfSchool(World, F->School) == EPowerSource::Ki;
		AddFeeling(World, Id, EEmotion::Fear, bKi ? 350 : 150, EFeelingCause::MasterFell, 0);
		if (!First.IsValid() && PersonalityAt(World, *World.FindNpc(Id), EPersonalityAxis::Sociability) >= 20) { First = Id; }
		if (!bKi) { continue; }
		++Shaken;
		DriftFaith(World, Id, -(10 + LegDraw(World, 30, Id.Value, (uint64)M, 20)));
	}
	if (First.IsValid()) { WitnessHome(World, World.FindNpc(First)->State.Home, EFactType::SaysMasterFell, First, 0); }
	World.LegendStats.Fall = FString::Printf(TEXT("jour %d : un grand maitre est tombe (%s). %d croyants du ki ebranles au village."), LegToday(World), *Key.ToString(), Shaken);
	return true;
}

void SeedLegends(FSimWorld& World)
{
	FSimLegends& L = World.Legends;
	const FLegendRules& X = World.LegendRules;
	// L'energie : la meme repartition que si le monde etait vieux. Les parents d'abord : ils sont plus haut dans le tableau.
	for (int32 i = 0; i < World.Population.Num() && i < World.Faiths.Num(); ++i)
	{
		const FNpcRecord& R = World.Population[i];
		const uint64 Seed = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Legend), R.Identity.Seed);
		const int32* M = R.Identity.Mother.IsValid() ? World.IndexById.Find(R.Identity.Mother.Value) : nullptr;
		const int32* D = R.Identity.Father.IsValid() ? World.IndexById.Find(R.Identity.Father.Value) : nullptr;
		FSimFaith& F = World.Faiths[i];
		F.Potential = (uint8)(M && D && *M < i && *D < i ? BornPotential(X, World.Faiths[*M].Potential, World.Faiths[*D].Potential, Seed) : SettledPotential(X, Seed));
		if (F.Faith >= World.FaithRules.BearerFaith && R.GetAgeYears(World.Now) >= 20 && LegDraw(World, 3, R.Identity.Seed, 0) < X.SawAtStart) { F.Flags |= FaithFlag::SawProof; }
	}
	L.Prayer.SetNumZeroed(World.LegendBook->Legends.Num());
	L.DrainDay.SetNumZeroed(World.LegendBook->Legends.Num());
	L.Masters.SetNum(World.LegendBook->Masters.Num());
	for (int32 m = 0; m < L.Masters.Num(); ++m)
	{
		const FMasterDef& M = World.LegendBook->Masters[m];
		if (M.IsActive() && M.bCanFall && MasterBornCorrupt(World.WorldSeed, (uint64)m)) { L.Masters[m].bFallen = true; L.Masters[m].FallDay = LegToday(World); }
	}
	L.bSeeded = true;
	LegDevotion(World);
	LegCountPrayer(World);
}

void LegendVillageDay(FSimWorld& World, const FSimDate& Date)
{
	if (!LegendOn(World)) { return; }
	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_Legend);
	FSimLegends& L = World.Legends;
	if (!L.bSeeded) { SeedLegends(World); }
	L.Devotion.SetNumZeroed(World.Population.Num());               // les nouveau-nes de la nuit
	if (L.Drained.Num() > 0) { LegRecover(World); }
	if (Date.DayOfMonth == 3) { LegExploitsMonth(World); LegBranchesMonth(World); }
	if (World.LegendBook->Legends.ContainsByPredicate([](const FLegendDef& D) { return D.IsActive(); }))
	{
		if (Date.DayOfMonth == 3) { LegDevotion(World); }
		LegCountPrayer(World);
		// Un jour au hasard de l'annee, une chance sur deux cents. Sans rapport avec sa force : sinon, l'observer la revelerait.
		for (int32 k = 0; k < World.LegendBook->Legends.Num(); ++k)
		{
			if (!World.LegendBook->Legends[k].IsActive() || LegDraw(World, 24, (uint64)k, (uint64)Date.Year, World.LegendRules.DrainOneIn - 1) != 0) { continue; }
			if (LegDraw(World, 25, (uint64)k, (uint64)Date.Year, SimCalendar::DaysPerYear - 1) == Date.DayOfYear) { DrainFaithful(World, k); }
		}
	}
	// Un maitre de village a pu etre l'eleve d'un grand : il sait que les « dieux » sont des gens. On ne le croit guere.
	if (Date.DayOfYear == 40)
	{
		const FNpcId Priest = FindClergy(World);
		const FNpcRecord* R = LegLive(World, Priest);
		if (R && KiRankOf(World, *R) == 2 && LegDraw(World, 26, Priest.Value, 0) < 200 && World.LegendBook->Masters.ContainsByPredicate([](const FMasterDef& M) { return M.IsActive(); }))
		{
			TArray<FNpcId> Friends;
			FriendsOf(World, Priest, Friends);
			if (LegLive(World, World.Cult.Pupil)) { Friends.AddUnique(World.Cult.Pupil); }
			for (const FNpcId N : Friends) { if (LegLive(World, N)) { WitnessFact(World, N, EFactType::GodsAreMen, Priest, 0); } }
		}
	}
}

// =====================================================================
//  Sauver, verifier, montrer
// =====================================================================
void SerializeLegendBlock(FArchive& Ar, FSimWorld& World)
{
	// Les fiches s'ecrivent par leur CLE. La vraie force n'est JAMAIS dans une sauvegarde : elle est relue du fichier du serveur.
	FSimLegends& L = World.Legends;
	if (Ar.IsLoading()) { L = FSimLegends(); if (!World.LegendBook.IsValid()) { World.LegendBook = LoadDefaultLegends(); } }
	Ar << L.bSeeded;
	TArray<FName> Gods, Masters;
	if (Ar.IsSaving() && World.LegendBook.IsValid() && L.bSeeded)
	{
		for (const FLegendDef& D : World.LegendBook->Legends) { Gods.Add(D.Key); }
		for (const FMasterDef& M : World.LegendBook->Masters) { Masters.Add(M.Key); }
	}
	int32 NumGods = Gods.Num(), NumMasters = Masters.Num();
	Ar << NumGods << NumMasters;
	if (NumGods < 0 || NumGods > 200 || NumMasters < 0 || NumMasters > 7) { Ar.SetError(); return; }
	Gods.SetNum(NumGods);
	Masters.SetNum(NumMasters);
	uint8 Now[256] = {};
	if (Ar.IsLoading() && World.LegendBook.IsValid())
	{
		L.Prayer.SetNumZeroed(World.LegendBook->Legends.Num());
		L.DrainDay.SetNumZeroed(World.LegendBook->Legends.Num());
		L.Masters.SetNum(World.LegendBook->Masters.Num());
	}
	for (int32 k = 0; k < NumGods; ++k)
	{
		SimArchive::SerializeName(Ar, Gods[k]);
		int64 Prayer = Ar.IsSaving() ? L.Prayer[k] : 0;
		int32 Day = Ar.IsSaving() ? L.DrainDay[k] : 0;
		Ar << Prayer << Day;
		const int32 At = Ar.IsLoading() ? FindLegend(World, Gods[k]) : INDEX_NONE;
		if (At != INDEX_NONE) { Now[k + 1] = World.LegendBook->Legends[At].IsActive() ? (uint8)(At + 1) : 0; L.Prayer[At] = Prayer; L.DrainDay[At] = Day; }
	}
	for (int32 k = 0; k < NumMasters; ++k)
	{
		SimArchive::SerializeName(Ar, Masters[k]);
		FSimMasterState S = Ar.IsSaving() ? L.Masters[k] : FSimMasterState();
		Ar << S.bFallen << S.FallDay;
		const int32 At = Ar.IsLoading() ? FindMaster(World, Masters[k]) : INDEX_NONE;
		if (At != INDEX_NONE) { L.Masters[At] = S; }
	}
	Ar << L.Devotion;
	if (Ar.IsLoading()) { for (uint8& D : L.Devotion) { D = Now[D]; } }   // une fiche retiree ou videe : on ne le prie plus
	auto Count = [&Ar](int32 Num) { Ar << Num; if (Num < 0 || Num > 1000000) { Ar.SetError(); Num = 0; } return Num; };
	L.Drained.SetNum(Count(L.Drained.Num()));
	for (FSimDrained& D : L.Drained) { Ar << D.Npc; Ar << D.Day; Ar << D.Before; Ar << D.WorkDays; }
	L.Exploits.SetNum(Count(L.Exploits.Num()));
	for (FSimExploit& E : L.Exploits) { Ar << E.Hero; Ar << E.Day; Ar << E.Kind; Ar << E.bTried; }
	L.Branches.SetNum(Count(L.Branches.Num()));
	for (FSimBranch& B : L.Branches)
	{
		FName School = Ar.IsSaving() && SchoolDef(World, B.Base) ? SchoolDef(World, B.Base)->Id : NAME_None;
		Ar << B.Group; Ar << B.Hero; Ar << B.Preacher; Ar << B.BornDay; Ar << B.EndDay; Ar << B.Most; Ar << B.Dropped; Ar << B.Added; Ar << B.Kind; Ar << B.Mood;
		SimArchive::SerializeName(Ar, School);
		if (Ar.IsLoading()) { B.Base = SchoolByName(World, School); }
	}
}

bool ValidateLegends(const FSimWorld& World, FString& OutError)
{
	const FSimLegends& L = World.Legends;
	if (!L.bSeeded) { return true; }
	const int32 Gods = World.LegendBook.IsValid() ? World.LegendBook->Legends.Num() : 0;
	if (L.Prayer.Num() != Gods || L.DrainDay.Num() != Gods || L.Devotion.Num() > World.Population.Num()) { OutError = TEXT("Legendes : un tableau n'a pas la bonne taille"); return false; }
	for (int32 i = 0; i < L.Devotion.Num(); ++i)
	{
		if (L.Devotion[i] == 0) { continue; }
		if (L.Devotion[i] > Gods || !World.LegendBook->Legends[L.Devotion[i] - 1].IsActive()) { OutError = FString::Printf(TEXT("%u prie une fiche vide"), World.Population[i].Identity.Id.Value); return false; }
	}
	for (int32 k = 0; k < L.Drained.Num(); ++k)
	{
		if ((k > 0 && L.Drained[k - 1].Npc.Value >= L.Drained[k].Npc.Value) || L.Drained[k].Before > 100) { OutError = TEXT("Legendes : les vides ne sont pas tries"); return false; }
	}
	for (const FSimBranch& B : L.Branches)
	{
		if ((B.Dropped == 0 && B.Added == 0) || B.Dropped >= (uint8)ETaboo::Count || B.Added >= (uint8)ETaboo::Count || (B.EndDay != 0 && B.EndDay < B.BornDay)) { OutError = FString::Printf(TEXT("Branche %u : elle ne change rien, ou ses jours sont faux"), B.Group); return false; }
	}
	if (World.LegendStats.YoungDead > 0) { OutError = TEXT("Un moins de 16 ans est mort vide de son energie"); return false; }
	return true;
}

FString DescribeLegends(const FSimWorld& World)
{
	const FLegendStats& S = World.LegendStats;
	int32 Living = 0, Sum = 0, High = 0, Top = 0, Bearers = 0, ByPower[(int32)EPowerSource::Count] = {}, Active = 0, Pray = 0, Alive = 0;
	for (int32 i = 0; i < World.Population.Num() && i < World.Faiths.Num(); ++i)
	{
		if (!IsSimulatedNpc(World.Population[i])) { continue; }
		const FSimFaith& F = World.Faiths[i];
		++Living;
		Sum += F.Potential;
		High += F.Potential >= 60 ? 1 : 0;
		Top = FMath::Max(Top, (int32)F.Potential);
		if (F.Has(FaithFlag::Bearer)) { ++Bearers; ++ByPower[(int32)PowerOfSchool(World, F.School)]; }
		Pray += World.Legends.Devotion.IsValidIndex(i) && World.Legends.Devotion[i] != 0 ? 1 : 0;
	}
	if (World.LegendBook.IsValid()) { for (const FLegendDef& L : World.LegendBook->Legends) { Active += L.IsActive() ? 1 : 0; } }
	for (const FSimBranch& B : World.Legends.Branches) { Alive += B.EndDay == 0 ? 1 : 0; }
	FString Text = FString::Printf(TEXT("Legendes : energie moyenne %d, %d au-dessus de 60, la plus haute %d ; %d porteurs (ki %d, mana %d, fruits %d) sur %d habitants. %d fiches remplies, %d personnes en prient une."),
		Living > 0 ? Sum / Living : 0, High, Top, Bearers, ByPower[(int32)EPowerSource::Ki], ByPower[(int32)EPowerSource::Mana], ByPower[(int32)EPowerSource::Fruit], Living, Active, Pray);
	Text += FString::Printf(TEXT("\n  Exploits : %d du feu, %d contre une bande, %d en nourrissant, %d en survivant. Branches : %d nees, %d vivantes, %d finies, %d preches sans suite. Signes d'un heros : %d ; ses combats : %d."),
		S.Exploits[1], S.Exploits[2], S.Exploits[3], S.Exploits[4], S.Born, Alive, S.Ended, S.Failed, S.HeroSigns, S.HeroFights);
	for (const FString* Story : { &S.Birth, &S.End, &S.Drain, &S.Fall }) { if (!Story->IsEmpty()) { Text += TEXT("\n  ") + *Story; } }
	return Text;
}

FString DescribeLegend(const FSimWorld& World, FName Key)
{
	if (const int32 L = FindLegend(World, Key); L != INDEX_NONE)
	{
		const FLegendDef& D = World.LegendBook->Legends[L];
		if (!D.IsActive()) { return FString::Printf(TEXT("%s : fiche vide. Personne ne le prie."), *Key.ToString()); }
		int32 Faithful = 0;
		for (const uint8 V : World.Legends.Devotion) { Faithful += V == L + 1 ? 1 : 0; }
		return FString::Printf(TEXT("%s, %s. Domaine : %s. On raconte : %s. On le dit a : %s. Symbole : %s. %d fideles au village."), *D.Name, *PowerName(D.Power), *D.Domain, *D.Story, *D.Place, *D.Symbol, Faithful);
	}
	if (const int32 M = FindMaster(World, Key); M != INDEX_NONE)
	{
		const FMasterDef& D = World.LegendBook->Masters[M];
		if (!D.IsActive()) { return FString::Printf(TEXT("%s : place vide."), *Key.ToString()); }
		const bool bFallen = World.Legends.Masters.IsValidIndex(M) && World.Legends.Masters[M].bFallen;
		return FString::Printf(TEXT("%s, grand maitre du ki.%s"), *D.Name, bFallen ? TEXT(" Il est tombe.") : TEXT(""));
	}
	return FString::Printf(TEXT("%s : cle inconnue."), *Key.ToString());
}
