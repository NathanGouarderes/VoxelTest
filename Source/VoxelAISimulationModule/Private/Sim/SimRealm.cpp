#include "Sim/SimRealm.h"
#include "Sim/SimWorld.h"
#include "Sim/SimArchive.h"
#include "Sim/SimCalendar.h"
#include "Catalog/SimCatalog.h"
#include "Random/SimSeed.h"

DEFINE_LOG_CATEGORY_STATIC(LogSimRealm, Log, All);

// Phase 11B : les pays, leurs lois, leurs voisins. Noms prefixes "Rlm".
namespace
{
	constexpr int32 RlmOne = 1000;
	int32 RlmToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }

	int32 RlmDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
	{
		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Realm), Use);
		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
		return (int32)Rng.RangeInt(0, FMath::Max(0, Max));
	}

	const FNpcRecord* RlmLive(const FSimWorld& World, FNpcId Id)
	{
		const FNpcRecord* R = Id.IsValid() ? World.FindNpc(Id) : nullptr;
		return R && IsSimulatedNpc(*R) ? R : nullptr;
	}

	// LE curseur d'un sujet. Le meme code sert a la loi decidee (FSimCountryState) et a la loi suivie (FSimHere).
	template <typename T>
	int32& RlmSlider(T& S, ELaw Law)
	{
		switch (Law)
		{
		case ELaw::Tax:         return S.Def.HomeTax;
		case ELaw::School:      return S.Def.Learning;
		case ELaw::Tolerance:   return S.Def.Tolerance;
		case ELaw::Guilds:      return S.Guilds;
		case ELaw::Bondage:     return S.Bond;
		case ELaw::Asylum:      return S.Asylum;
		case ELaw::Tolls:       return S.Def.Toll;
		case ELaw::Weapons:     return S.Weapons;
		default:                return S.Hunted;
		}
	}

	struct FRlmBounds { int32 Min, Max; bool bActive; };
	FRlmBounds RlmBounds(ELaw Law)
	{
		switch (Law)
		{
		case ELaw::Tax:         return { 0, 120, true };
		case ELaw::Asylum:      return { 0, 40, true };
		case ELaw::Tolls:       return { 0, 100, true };
		case ELaw::Persecution: return { Persecute::None, Persecute::Heresy, true };
		case ELaw::Guilds:      return { 0, 100, false };      // sans effet avant la 11C : jamais propose
		case ELaw::Bondage:     return { 0, 100, false };
		default:                return { 0, 100, true };
		}
	}

	template <typename T>
	void RlmSetSlider(const FRealmRules& Rules, T& S, ELaw Law, int32 To, uint8 Target)
	{
		RlmSlider(S, Law) = To;
		if (Law == ELaw::School) { S.Def.bSchoolForAll = To >= Rules.SchoolForAllFrom; }
		if (Law == ELaw::Persecution) { S.Target = To > 0 ? Target : 0; }
	}

	// La coutume du pays : sa fiche. S'en eloigner coute.
	int32 RlmCustom(const FSimWorld& World, const FSimCountryState& S, ELaw Law)
	{
		FSimCountryState Base;
		const FCountryDef* Def = World.Countries.IsValid() ? World.Countries->List.FindByPredicate([&S](const FCountryDef& X) { return X.Id == S.Def.Id; }) : nullptr;
		if (Def) { Base.Def = *Def; }
		return RlmSlider(Base, Law);
	}

	bool RlmMayHunt(const FSimWorld& World, const FSimCountryState& S)
	{
		const uint8 School = SchoolByName(World, S.School);
		return School != FaithSchool::None && MayStartReligiousHostility(World, School);   // le ki ne commence jamais
	}

	void RlmApplyHere(FSimWorld& World, FSimLaw& L)
	{
		// Une loi cachee, retrouvee apres une plus recente du meme sujet, ne vaut plus rien.
		L.KnownDay = RlmToday(World);
		L.Hidden = 0;
		for (const FSimLaw& O : World.Realm.Laws) { if (O.Country == L.Country && O.Subject == L.Subject && O.Id > L.Id && O.KnownDay >= 0) { return; } }
		const ELaw Law = (ELaw)L.Subject;
		const int32 Was = RlmSlider(World.Realm.Here, Law);
		RlmSetSlider(World.RealmRules, World.Realm.Here, Law, L.To, L.Target);
		ApplyCountry(World);
		ApplyFaithRules(World);
		BondageLawChanged(World);                                  // le messager arrive en plein jour : personne n'attend la nuit pour etre libre
		++World.RealmStats.LawsHere;
		World.RealmStats.Law = LawText(World, L);
		if (Law == ELaw::Persecution) { PersecutionLaw(World, Was, L.To); }
	}

	// Le seigneur lit la lettre avant le crieur. Il peut la garder, ou refuser.
	void RlmLordReads(FSimWorld& World, FSimLaw& L)
	{
		const FSimRealm& M = World.Realm;
		const FNpcRecord* Lord = RlmLive(World, RoleHolder(World, WhoDecides(M.Here.Def.Regime, EMatter::LandAndTax)));
		const FRealmRules& X = World.RealmRules;
		if (Lord && L.Reason != (uint8)ELawReason::Command)
		{
			const int32 Honour = ValueAt(World, *Lord, ESimValue::Honour), Money = ValueAt(World, *Lord, ESimValue::Money);
			if (L.Subject == (uint8)ELaw::Tax && L.To < L.From && Money >= 60 && Honour <= 50 && RlmDraw(World, 10, L.Id, 0) < X.HidePerMille)
			{
				L.Hidden = 1;
				++World.RealmStats.Hidden;
				return;
			}
			const FSimFaith* F = FaithOf(World, *Lord);
			const bool bHis = F && (uint8)PowerOfSchool(World, F->School) == L.Target;
			if (L.Subject == (uint8)ELaw::Persecution && L.To > L.From && (bHis || Honour >= 60) && RlmDraw(World, 10, L.Id, 1) < X.IgnorePerMille)
			{
				L.Hidden = 2;
				++World.RealmStats.Ignored;
				return;
			}
		}
		RlmApplyHere(World, L);
	}

	// Un colporteur, un soldat, un cousin : un jour, on apprend que la loi existait.
	void RlmFoundOut(FSimWorld& World)
	{
		for (int32 k = 0; k < World.Realm.Laws.Num(); ++k)
		{
			if (World.Realm.Laws[k].Hidden == 0 || RlmDraw(World, 11, World.Realm.Laws[k].Id, (uint64)RlmToday(World)) >= World.RealmRules.FoundOutPerMille) { continue; }
			const uint8 Was = World.Realm.Laws[k].Hidden;
			++World.RealmStats.FoundOut;
			const FNpcId Lord = RoleHolder(World, WhoDecides(World.Realm.Here.Def.Regime, EMatter::LandAndTax));
			if (Was == 1 && Lord.IsValid())                        // il a leve un impot qui n'existait plus
			{
				TArray<FNpcId> Heads;
				TSet<uint32> Seen;                                 // recherche seulement
				for (const FNpcRecord& R : World.Population)
				{
					if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 18 || R.Identity.Id == Lord || Seen.Contains(R.State.Home.Value)) { continue; }
					Seen.Add(R.State.Home.Value);
					Heads.Add(R.Identity.Id);
				}
				for (const FNpcId H : Heads) { AddOpinion(World, H, Lord, EOpinionReason::CheatedMe, -15, 3 * SimTime::Year); }
			}
			FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
			const int64 Fine = Hall ? FMath::Clamp<int64>((int64)World.RealmRules.FineDays * World.Economy.TownWagePerDay * PriceLevel(World) / RlmOne, 0, FMath::Max<int64>(0, Hall->Money / 4)) : 0;
			if (Fine > 0) { Hall->Money -= Fine; World.InitialMoneyTotal -= Fine; }
			RealmReport(World, EMail::Disobeyed, Was, Fine);
			RlmApplyHere(World, World.Realm.Laws[k]);
		}
	}

	struct FRlmIdea { ELaw Law = ELaw::Count; int32 To = 0; ELawReason Why = ELawReason::Command; int32 Score = 0; uint8 Target = 0; };

	// Le souverain y pense une fois par mois. Il ne sait que ce qu'on lui a dit, et il le sait en retard.
	void RlmGovern(FSimWorld& World, int32 c)
	{
		FSimCountryState& S = World.Realm.States[c];
		const FRealmRules& X = World.RealmRules;
		const int32 Today = RlmToday(World);
		const FSimWorld* Court = CourtOf(World, c);
		const FNpcRecord* R = Court ? RlmLive(*Court, S.Ruler) : nullptr;
		if (!R || Today - S.LastLawDay < X.LawEveryDays) { return; }
		const int32 Faith = ValueAt(*Court, *R, ESimValue::Faith), Honour = ValueAt(*Court, *R, ESimValue::Honour);
		const int32 Money = ValueAt(*Court, *R, ESimValue::Money), Family = ValueAt(*Court, *R, ESimValue::Family);
		const int32 Hard = PersonalityAt(*Court, *R, EPersonalityAxis::Aggressiveness), Honest = PersonalityAt(*Court, *R, EPersonalityAxis::Honesty);
		const int32 Curious = PersonalityAt(*Court, *R, EPersonalityAxis::Curiosity);

		FRlmIdea Best;
		auto Think = [&](ELaw Law, int32 Move, ELawReason Why, int32 Score, uint8 Target = 0)
		{
			const FRlmBounds B = RlmBounds(Law);
			if (!B.bActive) { return; }
			const int32 Now = RlmSlider(S, Law), To = FMath::Clamp(Now + Move, B.Min, B.Max);
			if (To == Now) { return; }
			const int32 Custom = RlmCustom(World, S, Law);
			const int32 Away = FMath::Abs(To - Custom), Was = FMath::Abs(Now - Custom);
			const int32 PerPoint = Law == ELaw::Persecution ? 20 : X.HabitPerPoint;
			Score += Away > Was ? -PerPoint * Away : PerPoint * Was / 3;
			for (int32 k = World.Realm.Laws.Num() - 1; k >= 0; --k)   // la derniere loi du pays sur ce sujet
			{
				const FSimLaw& Last = World.Realm.Laws[k];
				if (Last.Country != c || Last.Subject != (uint8)Law) { continue; }
				if (Today - Last.Day < X.BackDays && (Last.To > Last.From) != (To > Now) && Why != ELawReason::Revolt) { Score -= X.BackCost; }
				break;
			}
			Score += RlmDraw(World, 20 + (uint64)Law, (uint64)c * 100 + (uint64)Why, (uint64)Today, X.LawDraw);
			if (Score > Best.Score) { Best.Law = Law; Best.To = To; Best.Why = Why; Best.Score = Score; Best.Target = Target; }
		};

		const int32 Coffer = TreasuryPerMille(*Court);
		if (Coffer < X.PoorPerMille) { Think(ELaw::Tax, X.Step, ELawReason::Debt, 440 + (X.PoorPerMille - Coffer) / 3 + Money); }
		if (Today - S.HeardRiot < 365)
		{
			Think(ELaw::Tax, -X.Step, ELawReason::Revolt, 560 - 2 * Hard + Honour);
			Think(ELaw::Weapons, -X.Step, ELawReason::Revolt, 560 + 3 * Hard);
		}
		if (Today - S.HeardHunger < 365) { Think(ELaw::Tax, -X.Step, ELawReason::Promise, 480 + 2 * Family - Money); }
		const int32 Zeal = 6 * (Faith - 50) + 3 * Hard + 4 * (50 - S.Def.Tolerance);
		if (RlmMayHunt(World, S) && Zeal > 0)
		{
			if (S.Def.Tolerance >= X.HuntBelow) { Think(ELaw::Tolerance, -X.Step, ELawReason::Faith, 300 + Zeal); }
			else if (X.bPersecution)
			{
				// La religion visee : une autre que la sienne, toujours la meme sous un regne.
				const uint8 Mine = (uint8)PowerOfSchool(World, SchoolByName(World, S.School));
				uint8 Target = S.Target;
				if (Target == 0) { Target = (uint8)(1 + (Mine + RlmDraw(World, 2, (uint64)c, (uint64)S.Reigns, 1)) % 3); }
				Think(ELaw::Persecution, 1, ELawReason::Faith, 200 + Zeal, Target);
			}
		}
		if (S.Hunted > 0) { Think(ELaw::Persecution, -1, ELawReason::Promise, 420 + 3 * (55 - Faith) + 2 * Honour - 2 * Hard, S.Target); }
		else { Think(ELaw::Tolerance, X.Step, ELawReason::Faith, 260 + 4 * (50 - Faith) + 2 * Curious); }
		if (Today - S.RulerSince < 400) { Think(ELaw::Tax, -X.Step, ELawReason::Promise, 470 + 2 * Honest - Money / 2); }

		// Son conseiller : celui qu'il aime le plus. Il pousse son propre gout.
		const FNpcRecord* Friend = nullptr;
		int32 Likes = 39;
		for (const FNpcRecord& O : Court->Population)
		{
			if (!IsSimulatedNpc(O) || O.Identity.Id == S.Ruler || O.GetAgeYears(Court->Now) < 20) { continue; }
			const int32 L = GetOpinion(*Court, S.Ruler, O.Identity.Id, Court->Now);
			if (L > Likes) { Likes = L; Friend = &O; }
		}
		if (Friend)
		{
			Think(ELaw::School, X.Step, ELawReason::Advisor, 340 + 3 * PersonalityAt(*Court, *Friend, EPersonalityAxis::Curiosity) + Likes);
			Think(ELaw::School, -X.Step, ELawReason::Advisor, 280 - 3 * PersonalityAt(*Court, *Friend, EPersonalityAxis::Curiosity) + Likes);
			Think(ELaw::Asylum, X.Step, ELawReason::Advisor, 260 + 3 * ValueAt(*Court, *Friend, ESimValue::Honour) + Likes / 2);
			Think(ELaw::Tolls, X.Step, ELawReason::Advisor, 220 + 4 * ValueAt(*Court, *Friend, ESimValue::Money) + Likes / 2);
		}
		int32 Low = 0, High = 0;
		for (int32 k = 0; k < S.Relation.Num(); ++k) { if (k != c) { Low = FMath::Min<int32>(Low, S.Relation[k]); High = FMath::Max<int32>(High, S.Relation[k]); } }
		if (Low <= -30) { Think(ELaw::Tolls, X.Step, ELawReason::Neighbour, 340 - 4 * Low + Hard); }
		if (High >= 40) { Think(ELaw::Tolls, -X.Step, ELawReason::Neighbour, 380 + 2 * High - Hard); }

		if (Best.Law != ELaw::Count && Best.Score >= X.LawFrom) { DecideLaw(World, c, Best.Law, Best.To, Best.Why, Best.Score, Best.Target); }
	}

	// Une fois par an : religion, voisinage, peages, incidents. La note n'avance que d'un quart du chemin.
	void RlmRelations(FSimWorld& World)
	{
		TArray<FSimCountryState>& All = World.Realm.States;
		const int32 N = All.Num();
		for (int32 a = 0; a < N; ++a)
		{
			for (int32 b = a + 1; b < N; ++b)
			{
				FSimCountryState& A = All[a];
				FSimCountryState& B = All[b];
				const uint8 Pa = (uint8)PowerOfSchool(World, SchoolByName(World, A.School)), Pb = (uint8)PowerOfSchool(World, SchoolByName(World, B.School));
				const int32 Narrow = 100 - (A.Def.Tolerance + B.Def.Tolerance) / 2;
				int32 Want = 10 + (Pa == Pb ? 40 : 40 - 70 * Narrow / 100);   // 10 : on se vend du sel et des outils
				Want -= (A.Def.Toll + B.Def.Toll) / 4;             // un peage cher se remarque
				if (A.Hunted > 0 && A.Target == Pb) { Want -= 12 * A.Hunted; }
				if (B.Hunted > 0 && B.Target == Pa) { Want -= 12 * B.Hunted; }
				Want -= A.Incident + B.Incident;
				Want += RlmDraw(World, 3, (uint64)(a * 16 + b), (uint64)RlmToday(World), 30) - 15;
				const int32 Now = A.Relation[b];
				const int32 Step = (FMath::Clamp(Want, -100, 100) - Now) / 4;
				A.Relation[b] = B.Relation[a] = (int16)FMath::Clamp(Now + Step, -100, 100);
			}
		}
		for (FSimCountryState& S : All) { S.Incident = 0; }
	}

	// La justice grave revient a celui que le regime designe. Un tableau, pas un regime.
	void RlmJudge(FSimWorld& World)
	{
		if (!JusticeOn(World)) { return; }
		const FNpcId Now = FindOffice(World, EOffice::Judge);
		const FNpcId Want = RoleHolder(World, WhoDecides(World.Realm.Here.Def.Regime, EMatter::HighJustice));
		if (Want.IsValid() && Want != Now)
		{
			World.Offices.RemoveAll([](const FSimOffice& O) { return O.Office == (uint8)EOffice::Judge; });
			AppointWatch(World);
		}
	}

	void RlmReadMail(FSimWorld& World)
	{
		const int32 Today = RlmToday(World), Mine = World.Realm.Mine;
		while (World.Realm.Mail.Num() > 0 && World.Realm.Mail[0].ArriveDay <= Today)
		{
			const FSimMail L = World.Realm.Mail[0];
			World.Realm.Mail.RemoveAt(0);
			if (!World.Realm.States.IsValidIndex(Mine)) { continue; }
			FSimCountryState& S = World.Realm.States[Mine];
			if (L.Kind == (uint8)EMail::Riot) { S.HeardRiot = Today; }
			if (L.Kind == (uint8)EMail::Hunger) { S.HeardHunger = Today; }
			if (L.Money <= 0) { continue; }
			FSimWorld* Court = World.Realm.Courts.IsValidIndex(Mine) && World.Realm.Courts[Mine].IsValid() ? World.Realm.Courts[Mine]->World.Get() : nullptr;
			FSimLocation* Hall = Court ? SimStock::Find(*Court, Court->Eco.Hall) : nullptr;
			if (Hall) { Hall->Money += L.Money; Court->InitialMoneyTotal += L.Money; World.RealmStats.Crown += L.Money; continue; }
			// Pas de cour simulee : l'argent reste dans la ville du souverain.
			FSimTown* T = World.Towns.FindByPredicate([&S](const FSimTown& O) { return O.Id == S.Capital; });
			(T ? T->Money : World.MoneyAway) += L.Money;
			World.InitialMoneyTotal += L.Money;
		}
	}
}

// =====================================================================
//  Lire
// =====================================================================
bool RealmRuled(const FSimWorld& World) { return World.RealmRules.bEnabled && FaithRuled(World); }
bool RealmOn(const FSimWorld& World) { return World.Realm.bSeeded && RealmRuled(World) && World.Realm.States.IsValidIndex(World.Realm.Mine); }

int32 FindCountryState(const FSimWorld& World, FName Id) { return World.Realm.States.IndexOfByPredicate([Id](const FSimCountryState& S) { return S.Def.Id == Id; }); }

int32 TollInto(const FSimWorld& World, FName Country)
{
	const int32 At = RealmOn(World) ? FindCountryState(World, Country) : INDEX_NONE;
	if (At == INDEX_NONE)
	{
		const TSharedPtr<const FCountryBook> Book = World.Countries.IsValid() ? World.Countries : LoadDefaultCountries();
		const FCountryDef* Def = Book.IsValid() ? Book->List.FindByPredicate([Country](const FCountryDef& C) { return C.Id == Country; }) : nullptr;
		return Def ? Def->Toll : 0;
	}
	// A +100, on paie la moitie ; a -100, une fois et demie.
	return World.Realm.States[At].Def.Toll * (RlmOne - 5 * World.Realm.States[World.Realm.Mine].Relation[At]) / RlmOne;
}

int32 WelcomePerMille(const FSimWorld& World, FName Country)
{
	const int32 At = RealmOn(World) && Country != World.Country ? FindCountryState(World, Country) : INDEX_NONE;
	return At == INDEX_NONE ? RlmOne : FMath::Clamp(RlmOne + 2 * World.Realm.States[World.Realm.Mine].Relation[At], 800, RlmOne);
}

int32 AsylumDays(const FSimWorld& World) { return RealmOn(World) ? World.Realm.Here.Asylum : World.FaithRules.AsylumDays; }

int32 MessengerDays(const FSimWorld& World, int32 TownId)
{
	const FSimTown* T = World.Towns.FindByPredicate([TownId](const FSimTown& O) { return O.Id == TownId; });
	const int32 PerDay = FMath::Max(1, World.RealmRules.KmPerDay * 1000);
	return FMath::Max(1, ((T ? T->RoadM : PerDay) + PerDay - 1) / PerDay);
}

FNpcId RoleHolder(const FSimWorld& World, ERole Role)
{
	switch (Role)
	{
	case ERole::Lord:   return World.Domain.Head;
	case ERole::Clergy: return FindClergy(World);
	case ERole::Elders:
	case ERole::FamilyHeads:
	{
		const FNpcRecord* Best = nullptr;
		for (const FNpcRecord& R : World.Population)
		{
			const int32 Age = IsSimulatedNpc(R) ? R.GetAgeYears(World.Now) : 0;
			if (Age < 40 || Age > 70 || IsBedridden(World, R.Identity.Id) || FindHeld(World, R.Identity.Id)) { continue; }
			if (!Best || R.Identity.BirthTime < Best->Identity.BirthTime) { Best = &R; }   // le plus vieux encore debout
		}
		return Best ? Best->Identity.Id : FNpcId();
	}
	default: return FNpcId();                                      // un groupe : personne en particulier
	}
}

int64 RealmMoney(const FSimWorld& World)
{
	int64 Sum = 0;
	for (const FSimMail& L : World.Realm.Mail) { Sum += L.Money; }
	return Sum;
}

int64 MoneyOfAllWorlds(const FSimWorld& World)
{
	WaitCourts(World);
	int64 Sum = MoneyWithoutMint(World) + RealmMoney(World);
	for (const TSharedPtr<FSimCourt>& C : World.Realm.Courts) { if (C.IsValid() && C->World.IsValid()) { Sum += MoneyWithoutMint(*C->World); } }
	return Sum;
}

const TCHAR* LawName(ELaw Law)
{
	static const TCHAR* Names[] = { TEXT("l'impot"), TEXT("l'ecole"), TEXT("la tolerance"), TEXT("les guildes"), TEXT("la servitude"), TEXT("l'asile"), TEXT("les peages"), TEXT("les armes"), TEXT("la persecution") };
	static_assert(UE_ARRAY_COUNT(Names) == (int32)ELaw::Count, "un nom par sujet");
	return Names[(int32)Law < (int32)ELaw::Count ? (int32)Law : 0];
}

const TCHAR* LawReasonName(ELawReason Reason)
{
	static const TCHAR* Names[] = { TEXT("un coffre vide"), TEXT("une revolte"), TEXT("sa foi"), TEXT("un conseiller"), TEXT("une promesse"), TEXT("un voisin"), TEXT("une commande") };
	static_assert(UE_ARRAY_COUNT(Names) == (int32)ELawReason::Count, "un nom par raison");
	return Names[(int32)Reason < (int32)ELawReason::Count ? (int32)Reason : 0];
}

FString LawText(const FSimWorld& World, const FSimLaw& L)
{
	const FString Country = World.Realm.States.IsValidIndex(L.Country) ? World.Realm.States[L.Country].Def.Name : TEXT("?");
	FString Text = FString::Printf(TEXT("loi %u, %s : %s, de %d a %d (raison : %s) ; decidee le jour %d"), L.Id, *Country, LawName((ELaw)L.Subject), L.From, L.To, LawReasonName((ELawReason)L.Reason), L.Day);
	if (L.ArrivesDay > 0) { Text += FString::Printf(TEXT(", arrivee le jour %d"), L.ArrivesDay); }
	if (L.KnownDay > L.ArrivesDay) { Text += FString::Printf(TEXT(", suivie seulement le jour %d"), L.KnownDay); }
	if (L.Hidden) { Text += L.Hidden == 1 ? TEXT(" ; le seigneur la cache") : TEXT(" ; le seigneur refuse de l'appliquer"); }
	return Text;
}

// =====================================================================
//  Vivre
// =====================================================================
void SeedRealm(FSimWorld& World)
{
	if (!RealmRuled(World) || World.Realm.bSeeded || !TownsOn(World) || !World.Countries.IsValid() || !World.Schools.IsValid() || World.Schools->List.Num() == 0) { return; }
	FSimRealm& M = World.Realm;
	const int32 Today = RlmToday(World), N = World.Countries->List.Num();
	M.States.SetNum(N);
	M.Courts.SetNum(N);
	for (int32 c = 0; c < N; ++c)
	{
		FSimCountryState& S = M.States[c];
		S.Def = World.Countries->List[c];
		S.Relation.SetNumZeroed(N);
		S.Asylum = World.FaithRules.AsylumDays;
		S.School = World.Schools->List[RlmDraw(World, 1, (uint64)c, 0, World.Schools->List.Num() - 1)].Id;
		S.LastLawDay = Today - RlmDraw(World, 4, (uint64)c, 0, World.RealmRules.LawEveryDays - 1);   // sinon, quatre lois le meme mois
		int32 People = 0;                                          // la capitale : la plus peuplee des villes connues du pays
		for (const FSimTown& T : World.Towns) { if (T.Country == S.Def.Id && T.People > People) { People = T.People; S.Capital = T.Id; } }
	}
	M.Mine = FindCountryState(World, World.Country);
	if (M.Mine == INDEX_NONE) { M.States.Reset(); M.Courts.Reset(); return; }
	FSimCountryState& Mine = M.States[M.Mine];
	if (Mine.Capital == 0) { Mine.Capital = World.Towns[TownNearest(World)].Id; }   // aucune ville du pays sur la carte : la plus proche sert de relais
	M.Here.Def = Mine.Def;
	M.Here.Asylum = Mine.Asylum;
	M.bSeeded = true;
	RlmRelations(World);
	for (int32 k = 0; k < 6; ++k) { RlmRelations(World); }          // ils se connaissent depuis longtemps
	if (World.RealmRules.bCourts) { for (int32 c = 0; c < N; ++c) { if (M.States[c].Capital != 0) { CreateCourt(World, c); } } }
	RlmJudge(World);
}

uint32 DecideLaw(FSimWorld& World, int32 Country, ELaw Subject, int32 To, ELawReason Reason, int32 Score, uint8 Target)
{
	if (!RealmOn(World) || !World.Realm.States.IsValidIndex(Country) || (int32)Subject >= (int32)ELaw::Count) { return 0; }
	FSimCountryState& S = World.Realm.States[Country];
	const FRealmRules& X = World.RealmRules;
	const int32 Today = RlmToday(World), From = RlmSlider(S, Subject);
	if (Reason != ELawReason::Command && Today - S.LastLawDay < X.LawEveryDays) { return 0; }   // une par an
	const FRlmBounds B = RlmBounds(Subject);
	const int32 Step = Subject == ELaw::Persecution ? 1 : X.Step;
	To = FMath::Clamp(FMath::Clamp(To, From - Step, From + Step), B.Min, B.Max);                // cinq points au plus, meme sur commande
	if (To == From) { return 0; }
	if (Subject == ELaw::Persecution && To > From)
	{
		const uint8 His = (uint8)PowerOfSchool(World, SchoolByName(World, S.School));
		if (S.Hunted > 0) { Target = S.Target; }
		// La regle du ki, ecrite une seule fois, garde aussi les lois.
		if (!X.bPersecution || !RlmMayHunt(World, S) || S.Def.Tolerance >= X.HuntBelow || Target == 0 || Target == His || Target >= (uint8)EPowerSource::Count) { return 0; }
	}
	FSimLaw L;
	L.Id = ++World.Realm.LastLaw;
	L.Country = (uint8)Country;
	L.Subject = (uint8)Subject;
	L.Reason = (uint8)Reason;
	L.Target = Subject == ELaw::Persecution ? (Target ? Target : S.Target) : 0;
	L.From = From; L.To = To;
	L.Day = Today;
	L.Score = Score;
	RlmSetSlider(X, S, Subject, To, L.Target);
	S.LastLawDay = Today;
	if (Subject == ELaw::Tolls && To > From) { S.Incident += 4; }
	if (Country == World.Realm.Mine)
	{
		L.ArrivesDay = Today + MessengerDays(World, S.Capital);
		ScheduleEvent(World, (FSimTime)L.ArrivesDay * SimTime::Day + 9 * SimTime::Hour, ESimEventType::LawArrives, FNpcId());
	}
	++World.RealmStats.Laws[(int32)Subject];
	World.Realm.Laws.Add(L);
	while (World.Realm.Laws.Num() > X.KeepLaws)
	{
		const int32 Old = World.Realm.Laws.IndexOfByPredicate([&World](const FSimLaw& O) { return O.Country != World.Realm.Mine || (O.KnownDay >= 0 && O.Hidden == 0); });
		if (Old == INDEX_NONE) { break; }
		World.Realm.Laws.RemoveAt(Old);
	}
	return L.Id;
}

void ExecuteLawArrives(FSimWorld& World)
{
	if (!RealmOn(World)) { return; }
	const int32 Today = RlmToday(World);
	for (int32 k = 0; k < World.Realm.Laws.Num(); ++k)
	{
		FSimLaw& L = World.Realm.Laws[k];
		if (L.Country == World.Realm.Mine && L.KnownDay < 0 && L.Hidden == 0 && L.ArrivesDay <= Today) { RlmLordReads(World, L); }
	}
}

void RealmTaxed(FSimWorld& World, int64 Paid) { if (RealmOn(World)) { World.Realm.TaxYear += FMath::Max<int64>(0, Paid); } }

void RealmReport(FSimWorld& World, EMail Kind, int32 Value, int64 Money)
{
	if (!RealmOn(World)) { return; }
	FSimMail L;
	L.Seq = ++World.Realm.LastMail;
	L.Kind = (uint8)Kind;
	L.Value = Value;
	L.Money = Money;
	L.SentDay = RlmToday(World);
	L.ArriveDay = L.SentDay + MessengerDays(World, World.Realm.States[World.Realm.Mine].Capital);
	int32 At = World.Realm.Mail.Num();
	while (At > 0 && World.Realm.Mail[At - 1].ArriveDay > L.ArriveDay) { --At; }   // a jour egal, l'ordre d'envoi
	World.Realm.Mail.Insert(L, At);
}

void RealmVillageDay(FSimWorld& World, const FSimDate& Date)
{
	if (!RealmRuled(World)) { return; }
	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_Realm);
	if (!World.Realm.bSeeded) { SeedRealm(World); }
	if (!RealmOn(World)) { return; }
	// 1) Les cours ont fini la journee d'hier. A partir d'ici, ce fil est seul a les lire.
	WaitCourts(World);
	RlmReadMail(World);
	const int32 N = World.Realm.States.Num();
	for (int32 c = 0; c < N; ++c) { CourtDay(World, c, Date); }
	// 2) Une fois par an : les voisins, la part de la couronne, le juge.
	if (Date.DayOfYear == 0)
	{
		RlmRelations(World);
		RlmJudge(World);
		FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
		const int64 Part = Hall ? FMath::Clamp<int64>(World.Realm.TaxYear * World.RealmRules.CrownPerMille / RlmOne, 0, FMath::Max<int64>(0, Hall->Money / 2)) : 0;
		World.Realm.TaxYear = 0;
		if (Part > 0)
		{
			Hall->Money -= Part;
			World.InitialMoneyTotal -= Part;                       // il part ; il est compte dans RealmMoney tant qu'il est sur la route
			RealmReport(World, EMail::Tax, 0, Part);
		}
	}
	// 3) Une fois par mois : chaque souverain y pense, chacun a son jour.
	if (Date.DayOfMonth <= N) { RlmGovern(World, Date.DayOfMonth - 1); }
	if (Date.DayOfMonth == 1) { RlmFoundOut(World); PersecutionMonth(World); }
	// 4) Elles repartent pour un jour, pendant que le village vit le sien.
	LaunchCourts(World);
}

// =====================================================================
//  Sauver, verifier, montrer
// =====================================================================
namespace
{
	// Seulement ce qu'une loi peut changer : le reste de la fiche vient du fichier, et il peut avoir ete corrige.
	template <typename T>
	void RlmSerializeSliders(FArchive& Ar, T& S)
	{
		Ar << S.Def.HomeTax; Ar << S.Def.Learning; Ar << S.Def.bSchoolForAll; Ar << S.Def.Tolerance; Ar << S.Def.Toll;
		Ar << S.Bond; Ar << S.Guilds; Ar << S.Weapons; Ar << S.Asylum; Ar << S.Hunted; Ar << S.Target;
	}
}

void SerializeRealmBlock(FArchive& Ar, FSimWorld& World)
{
	WaitCourts(World);
	FSimRealm& M = World.Realm;
	if (Ar.IsLoading()) { M = FSimRealm(); }
	Ar << M.bSeeded;
	if (!M.bSeeded) { return; }
	Ar << M.LastLaw; Ar << M.LastMail; Ar << M.TaxYear;
	if (Ar.IsLoading() && !World.Countries.IsValid()) { World.Countries = LoadDefaultCountries(); }
	int32 Num = M.States.Num();
	Ar << Num;
	if (Num <= 0 || Num > 64) { Ar.SetError(); return; }
	TArray<FSimCountryState> Read;
	TArray<TSharedPtr<FSimCourt>> Courts;
	if (Ar.IsLoading()) { Read.SetNum(Num); Courts.SetNum(Num); }
	TArray<FSimCountryState>& States = Ar.IsLoading() ? Read : M.States;
	for (int32 c = 0; c < Num; ++c)
	{
		FSimCountryState& S = States[c];
		FName Id = S.Def.Id;
		SimArchive::SerializeName(Ar, Id);
		if (Ar.IsLoading())
		{
			const FCountryDef* Def = World.Countries->List.FindByPredicate([Id](const FCountryDef& X) { return X.Id == Id; });
			if (Def) { S.Def = *Def; }
			S.Def.Id = Id;                                         // une fiche retiree du fichier : le pays garde son nom et des regles moyennes
		}
		RlmSerializeSliders(Ar, S);
		SimArchive::SerializeName(Ar, S.School);
		Ar << S.Capital; Ar << S.Ruler; Ar << S.RulerSince; Ar << S.NextVote; Ar << S.Reigns; Ar << S.LastLawDay; Ar << S.HeardRiot; Ar << S.HeardHunger; Ar << S.Incident;
		Ar << S.Relation;
		if (S.Relation.Num() != Num) { Ar.SetError(); return; }
	}
	if (Ar.IsLoading()) { M.States = MoveTemp(Read); }
	int32 NumLaws = M.Laws.Num();
	Ar << NumLaws;
	if (NumLaws < 0 || NumLaws > 100000) { Ar.SetError(); return; }
	if (Ar.IsLoading()) { M.Laws.SetNum(NumLaws); }
	for (FSimLaw& L : M.Laws)
	{
		Ar << L.Id; Ar << L.Country; Ar << L.Subject; Ar << L.Reason; Ar << L.Target; Ar << L.From; Ar << L.To; Ar << L.Day; Ar << L.ArrivesDay; Ar << L.KnownDay; Ar << L.Hidden; Ar << L.Score;
		if (L.Country >= Num || L.Subject >= (uint8)ELaw::Count) { Ar.SetError(); return; }
	}
	int32 NumMail = M.Mail.Num();
	Ar << NumMail;
	if (NumMail < 0 || NumMail > 100000) { Ar.SetError(); return; }
	if (Ar.IsLoading()) { M.Mail.SetNum(NumMail); }
	for (FSimMail& L : M.Mail) { Ar << L.ArriveDay; Ar << L.Seq; Ar << L.Money; Ar << L.Value; Ar << L.SentDay; Ar << L.Kind; }
	if (Ar.IsLoading())
	{
		M.Mine = FindCountryState(World, World.Country);
		if (M.Mine == INDEX_NONE) { Ar.SetError(); return; }
		M.Here.Def = M.States[M.Mine].Def;
	}
	RlmSerializeSliders(Ar, M.Here);
	for (int32 c = 0; c < Num; ++c)                                // les cours en dernier : chacune est une sauvegarde complete
	{
		bool bHas = Ar.IsSaving() && M.Courts.IsValidIndex(c) && M.Courts[c].IsValid();
		Ar << bHas;
		if (!bHas) { continue; }
		if (Ar.IsLoading())
		{
			Courts[c] = MakeShared<FSimCourt>();
			Courts[c]->World = MakeUnique<FSimWorld>();
			CourtRules(World, c, *Courts[c]->World);
		}
		FSimCourt& Court = Ar.IsLoading() ? *Courts[c] : *M.Courts[c];
		if (!SerializeSimWorld(Ar, *Court.World)) { Ar.SetError(); return; }
	}
	if (Ar.IsLoading()) { M.Courts = MoveTemp(Courts); }
}

bool ValidateRealm(const FSimWorld& World, FString& OutError)
{
	const FSimRealm& M = World.Realm;
	if (!M.bSeeded) { return true; }
	WaitCourts(World);
	if (World.RealmStats.KiHunts > 0) { OutError = TEXT("Une ecole du ki a persecute quelqu'un"); return false; }
	for (int32 c = 0; c < M.States.Num(); ++c)
	{
		const FSimCountryState& S = M.States[c];
		if (S.Hunted < 0 || S.Hunted > Persecute::Heresy || (S.Hunted > 0 && (S.Target == 0 || !RlmMayHunt(World, S)))) { OutError = FString::Printf(TEXT("%s : persecution %d interdite"), *S.Def.Name, S.Hunted); return false; }
		for (const int16 R : S.Relation) { if (R < -100 || R > 100) { OutError = TEXT("Relation hors bornes"); return false; } }
		if (!M.Courts.IsValidIndex(c) || !M.Courts[c].IsValid()) { continue; }
		FString Inner;
		if (!CheckSimInvariants(*M.Courts[c]->World, Inner)) { OutError = FString::Printf(TEXT("Cour de %s : %s"), *S.Def.Name, *Inner); return false; }
	}
	for (int32 k = 1; k < M.Mail.Num(); ++k) { if (M.Mail[k].ArriveDay < M.Mail[k - 1].ArriveDay) { OutError = TEXT("Lettres en desordre"); return false; } }
	return true;
}

FString DescribeCountry(const FSimWorld& World, FName Id)
{
	const int32 c = FindCountryState(World, Id);
	if (c == INDEX_NONE) { return FString::Printf(TEXT("Pays inconnu : %s"), *Id.ToString()); }
	const FSimCountryState& S = World.Realm.States[c];
	FString Text = FString::Printf(TEXT("%s (%s) : ecole officielle %s, impot %d, savoir %d%s, tolerance %d, peage %d, armes %d, asile %d jours, persecution %d%s ; %d regnes, capitale %d"),
		*S.Def.Name, RegimeName(S.Def.Regime), *S.School.ToString(), S.Def.HomeTax, S.Def.Learning, S.Def.bSchoolForAll ? TEXT(" (ecole obligatoire)") : TEXT(""), S.Def.Tolerance, S.Def.Toll, S.Weapons, S.Asylum, S.Hunted,
		S.Hunted > 0 ? *FString::Printf(TEXT(" contre la religion %d"), S.Target) : TEXT(""), S.Reigns, S.Capital);
	Text += TEXT(" ; voisins :");
	for (int32 k = 0; k < S.Relation.Num(); ++k) { if (k != c) { Text += FString::Printf(TEXT(" %s %+d"), *World.Realm.States[k].Def.Name, S.Relation[k]); } }
	return Text;
}

FString DescribeRealm(const FSimWorld& World)
{
	if (!World.Realm.bSeeded) { return TEXT("Pays : pas de souverain dans ce monde"); }
	const FRealmStats& S = World.RealmStats;
	int32 Laws = 0;
	for (const int32 L : S.Laws) { Laws += L; }
	FString Text = FString::Printf(TEXT("Royaumes : %d lois (impot %d, ecole %d, tolerance %d, asile %d, peages %d, armes %d, persecution %d), %d suivies ici, %d cachees, %d refusees, %d decouvertes ; %d regnes, %d votes, %d defis"),
		Laws, S.Laws[0], S.Laws[1], S.Laws[2], S.Laws[5], S.Laws[6], S.Laws[7], S.Laws[8], S.LawsHere, S.Hidden, S.Ignored, S.FoundOut, S.Reigns, S.Votes, S.Duels);
	Text += FString::Printf(TEXT("\n  Argent : couronne %lld, leve en ville %lld, depense en ville %lld, sur la route %lld"), (long long)S.Crown, (long long)S.Levy, (long long)S.Spent, (long long)RealmMoney(World));
	Text += FString::Printf(TEXT("\n  Persecution ici : degre %d ; impot %lld, metiers perdus %d, se cachent %d, denoncent %d, aident a fuir %d, en profitent %d ; convertis %d, tiennent bon %d, exiles %d, proces %d dont %d contre un innocent"),
		World.Realm.Here.Hunted, (long long)S.HuntTax, S.LostJobs, S.Hid, S.Denounced, S.HelpedFlee, S.Profited, S.Converted, S.Stood, S.Exiled, S.Heresy, S.HeresyWrong);
	for (const FSimCountryState& C : World.Realm.States) { Text += TEXT("\n  ") + DescribeCountry(World, C.Def.Id); Text += TEXT("\n    ") + DescribeCourt(World, C.Def.Id); }
	for (const FString* Life : { &S.Reign, &S.Law, &S.Hunt }) { if (!Life->IsEmpty()) { Text += TEXT("\n  ") + *Life; } }
	int32 Shown = 0;
	for (int32 k = World.Realm.Laws.Num() - 1; k >= 0 && Shown < 12; --k, ++Shown) { Text += TEXT("\n  ") + LawText(World, World.Realm.Laws[k]); }
	return Text;
}
