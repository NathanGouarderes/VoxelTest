#include "Sim/SimBondage.h"
#include "Sim/SimSociety.h"
#include "Sim/SimWorld.h"
#include "Sim/SimCalendar.h"
#include "Sim/SimCraft.h"
#include "Sim/SimCrisis.h"
#include "Sim/SimTalk.h"
#include "Sim/SimDebt.h"
#include "Sim/SimInjury.h"
#include "Sim/SimJustice.h"
#include "Sim/SimRealm.h"
#include "Random/SimSeed.h"

// Phase 11C : la servitude. Noms prefixes "Bdg".
// Aucun enfant n'a de ligne. Il vit avec le parent qui l'eleve, et part avec lui.
namespace
{
	constexpr int32 BdgOne = 1000;
	int32 BdgToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
	int32 BdgDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B, int32 Max = 999)
	{
		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Society), 300 + Use);
		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
		return (int32)Rng.RangeInt(0, FMath::Max(0, Max));
	}
	int32 BdgLower(const FSimWorld& World, FNpcId Person) { return Algo::LowerBoundBy(World.Bonds, Person.Value, [](const FSimBond& B) { return B.Person.Value; }); }
	int64 BdgWage(const FSimWorld& World) { return FMath::Max<int64>(1, (int64)World.Economy.TownWagePerDay * PriceLevel(World) / BdgOne); }
	const FNpcRecord* BdgLive(const FSimWorld& World, FNpcId Id) { const FNpcRecord* R = World.FindNpc(Id); return R && IsSimulatedNpc(*R) ? R : nullptr; }

	int32 BdgChildren(const FSimWorld& World, const FNpcRecord& R)
	{
		int32 N = 0;
		for (const FNpcRecord& C : World.Population) { N += IsSimulatedNpc(C) && C.State.Home == R.State.Home && C.GetAgeYears(World.Now) < World.Society.Bond.AdultYears ? 1 : 0; }
		return N;
	}

	// ---------- Partir ----------
	bool BdgFlee(FSimWorld& World, const FSimBond B, bool bPlayer = false)
	{
		const FBondageRules& X = World.Society.Bond;
		const FNpcRecord* R = BdgLive(World, B.Person);
		if (!R || IsBedridden(World, B.Person) || FindHeld(World, B.Person)) { return false; }
		const FNpcId Helper = SecretHelper(World, B.Person);
		FFleeView V;
		V.Courage = PersonalityAt(World, *R, EPersonalityAxis::Courage);
		V.Harshness = FMath::Clamp(-GetOpinion(World, B.Person, B.Holder, World.Now), -100, 100);
		V.Family = BdgChildren(World, *R);
		V.Hope = FMath::Clamp(50 + PersonalityAt(World, *R, EPersonalityAxis::Curiosity) / 4, 0, 100);
		V.bHelped = bPlayer || Helper.IsValid();
		V.Years = (BdgToday(World) - B.SinceDay) / 365;
		const int32 Need = B.Kind == (uint8)EBondKind::Serf ? X.FleeFrom + 120 : X.FleeFrom;   // il a une maison a perdre
		if (FleeNote(V) + BdgDraw(World, 1, B.Person.Value, (uint64)BdgToday(World), 200) < Need) { return false; }
		++World.BondStats.Tried;
		World.BondStats.Helped += V.bHelped ? 1 : 0;
		const int32 Risk = X.CaughtPerMille - (V.bHelped ? X.HelpedLess : 0) + 40 * V.Family;
		const int32 At = BdgLower(World, B.Person);
		if (BdgDraw(World, 2, B.Person.Value, (uint64)BdgToday(World)) >= Risk)
		{
			World.Bonds[At].State = (uint8)EBondState::Fleeing;     // il marche la nuit ; la frontiere est a quelques jours
			World.Bonds[At].Ransom = BdgToday(World) + X.FleeDays;  // le prix n'a plus de sens : on y garde le jour d'arrivee
			return true;
		}
		// Repris. Il en veut davantage a celui qui le tient, et tout le monde a vu qu'il avait essaye.
		++World.BondStats.Caught;
		MergeOpinion(World, B.Person, B.Holder, EOpinionReason::BadBoss, -20, 60, 5 * 365 * SimTime::Day);
		World.Bonds[At].SinceDay = BdgToday(World);
		World.BondStats.Taken = FString::Printf(TEXT("jour %d : %u (%d ans) tente de fuir%s. On le reprend avant la frontiere."), BdgToday(World), B.Person.Value, R->GetAgeYears(World.Now), V.bHelped ? TEXT(", avec de l'aide") : TEXT(", sans aide"));
		return false;
	}

	void BdgArrive(FSimWorld& World, FNpcId Person)
	{
		const FNpcRecord* R = BdgLive(World, Person);
		const int32 At = BdgLower(World, Person);
		if (!R) { FreePerson(World, Person, EBondEnd::Death); return; }
		const int32 Children = BdgChildren(World, *R), Age = R->GetAgeYears(World.Now);
		const FLocationId Home = R->State.Home;
		TArray<FNpcId> Kin;                                         // un conjoint lie lui aussi passe la frontiere avec lui
		for (const FSimBond& B : World.Bonds) { const FNpcRecord* K = B.Person != Person ? BdgLive(World, B.Person) : nullptr; if (K && K->State.Home == Home) { Kin.Add(B.Person); } }
		if (!FamilyLeaves(World, Home)) { World.Bonds[At].Ransom = BdgToday(World) + 2; return; }   // l'un des siens est sur la route : il l'attend, cache
		World.BondStats.Escape = FString::Printf(TEXT("jour %d : %u (%d ans) passe la frontiere%s. Libre."), BdgToday(World), Person.Value, Age, Children > 0 ? *FString::Printf(TEXT(" avec sa maison, dont %d enfants"), Children) : TEXT(""));
		FreePerson(World, Person, EBondEnd::Fled);
		for (const FNpcId K : Kin) { FreePerson(World, K, EBondEnd::Fled); }
	}

	/** Celui qui tient quelqu'un doit au moins le nourrir. Ce n'est pas un salaire : le tiers, et seulement si la maison est vide. */
	void BdgUpkeep(FSimWorld& World)
	{
		for (const FSimBond& B : World.Bonds)
		{
			const FNpcRecord* R = B.Kind == (uint8)EBondKind::Slave && B.State == (uint8)EBondState::Held ? BdgLive(World, B.Person) : nullptr;
			if (!R) { continue; }
			FSimLocation* Home = SimStock::Find(World, R->State.Home);
			FSimLocation* From = SimStock::Find(World, PaidTo(World, *R));
			if (!Home || !From || From == Home || Home->Money > 14 * BdgWage(World)) { continue; }
			const int64 Food = FMath::Clamp<int64>(7 * BdgWage(World) / 3, 0, FMath::Max<int64>(0, From->Money));
			PayMoney(*From, *Home, Food);
			World.BondStats.Upkeep += Food;
		}
	}

	/** A seize ans, l'enfant d'une personne liee decide pour lui-meme. Rien ne l'a jamais lie : partir libre ne demande aucun rachat. */
	void BdgComeOfAge(FSimWorld& World)
	{
		struct FBdgChild { FNpcId Id, Holder; uint8 Kind; };
		TArray<FBdgChild> Turn;
		for (const FNpcRecord& R : World.Population)
		{
			if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) != World.Society.Bond.AdultYears || R.GetAgeYears(World.Now - 31 * SimTime::Day) >= World.Society.Bond.AdultYears) { continue; }
			const FSimBond* Parent = FindBond(World, R.Identity.Mother);
			Parent = Parent ? Parent : FindBond(World, R.Identity.Father);
			const FNpcRecord* P = Parent ? BdgLive(World, Parent->Person) : nullptr;
			if (!P || P->State.Home != R.State.Home) { continue; }
			// Rester pres des siens, au prix de leur statut, ou partir libre.
			const int32 Stay = 40 + ValueAt(World, R, ESimValue::Family) + PersonalityAt(World, R, EPersonalityAxis::Loyalty) / 2;
			const int32 Go = 60 + PersonalityAt(World, R, EPersonalityAxis::Courage) + PersonalityAt(World, R, EPersonalityAxis::Ambition) / 2 - GetOpinion(World, R.Identity.Id, Parent->Holder, World.Now) / 2;
			if (Stay > Go) { Turn.Add({ R.Identity.Id, Parent->Holder, Parent->Kind }); }
		}
		for (const FBdgChild& C : Turn) { BindPerson(World, C.Id, C.Holder, (EBondKind)C.Kind, EBondCause::ComingOfAge); }
	}

	// ---------- Une fois par mois ----------
	void BdgMonth(FSimWorld& World)
	{
		const FBondageRules& X = World.Society.Bond;
		const TArray<FSimBond> All = World.Bonds;                   // des copies : la liste bouge pendant la boucle
		for (const FSimBond& B : All)
		{
			const FNpcRecord* R = BdgLive(World, B.Person);
			if (!R || B.State != (uint8)EBondState::Held) { continue; }
			FSimBond& Mine = World.Bonds[BdgLower(World, B.Person)];
			// Un pecule cache : quelques deniers gagnes le soir. Ils viennent de sa propre maison.
			if (FSimLocation* Home = SimStock::Find(World, R->State.Home))
			{
				const int32 Save = (int32)FMath::Clamp<int64>(Home->Money / 20, 0, FMath::Min<int64>(2 * BdgWage(World), MAX_uint16 - Mine.Hidden));
				Home->Money -= Save;
				Mine.Hidden = (uint16)(Mine.Hidden + Save);
				// Se racheter.
				const FNpcRecord* H = BdgLive(World, B.Holder);
				FSimLocation* To = H ? SimStock::Find(World, H->State.Home) : SimStock::Find(World, World.Eco.Hall);
				if (To && To != Home && Home->Money + Mine.Hidden >= (int64)B.Ransom + 10 * BdgWage(World))
				{
					Home->Money += Mine.Hidden;
					Mine.Hidden = 0;
					PayMoney(*Home, *To, B.Ransom);
					FreePerson(World, B.Person, EBondEnd::Ransom);
					continue;
				}
			}
			// Celui qui le tient peut le liberer : par foi, par honneur, par affection.
			if (const FNpcRecord* H = BdgLive(World, B.Holder))
			{
				const int32 Heart = (ValueAt(World, *H, ESimValue::Honour) + ValueAt(World, *H, ESimValue::Faith)) / 2 - ValueAt(World, *H, ESimValue::Money) / 2 + GetOpinion(World, B.Holder, B.Person, World.Now);
				if (Heart > 0 && BdgDraw(World, 3, B.Person.Value, (uint64)BdgToday(World)) < X.FreePerMille * Heart / 50) { FreePerson(World, B.Person, EBondEnd::Freed); continue; }
			}
			BdgFlee(World, B);
		}
		// La dette, en dernier recours : plus rien a saisir, et plus d'un an de journees dues.
		TArray<TPair<FNpcId, FNpcId>> Fall;
		for (const FSimDebt& D : World.Debts)
		{
			const FNpcRecord* R = BdgLive(World, D.Debtor);
			const FSimLocation* Home = R && D.Creditor.IsValid() ? FindLocation(World, R->State.Home) : nullptr;
			if (Home && Home->Money <= 0 && DebtOfHome(World, Home->Id, false) >= (int64)X.DebtDays * BdgWage(World)) { Fall.Add({ D.Debtor, D.Creditor }); }
		}
		for (const TPair<FNpcId, FNpcId>& F : Fall) { BindPerson(World, F.Key, F.Value, EBondKind::Slave, EBondCause::Debt); }
	}
}

// =====================================================================
//  Les regles pures
// =====================================================================
bool MayBind(const FBondageRules& X, const FBindView& V) { return X.bEnabled && V.bBarbarous && !V.bSelf && !V.bAlreadyBound && !V.bPersonIsPlayer && V.PersonAge >= X.AdultYears; }

int32 FleeNote(const FFleeView& V)
{
	// L'espoir et la colere poussent ; la peur et ceux qu'il faut emmener retiennent.
	return 250 + 2 * V.Courage + 2 * V.Harshness + 2 * V.Hope + (V.bHelped ? 200 : 0) - 40 * V.Family + FMath::Min(60, 6 * V.Years);
}

// =====================================================================
//  API
// =====================================================================
bool BondageAllowed(const FSimWorld& World) { return World.Society.Bond.bEnabled && SocietyOn(World) && IsBarbarous(CountryOf(World)); }

const FSimBond* FindBond(const FSimWorld& World, FNpcId Person)
{
	const int32 At = BdgLower(World, Person);
	return World.Bonds.IsValidIndex(At) && World.Bonds[At].Person == Person ? &World.Bonds[At] : nullptr;
}
bool IsThrall(const FSimWorld& World, FNpcId Person) { return FindBond(World, Person) != nullptr; }

bool BindPerson(FSimWorld& World, FNpcId Person, FNpcId Holder, EBondKind Kind, EBondCause Cause)
{
	const FNpcRecord* R = World.FindNpc(Person);
	const FNpcRecord* H = World.FindNpc(Holder);
	if (!R || !H || !IsSimulatedNpc(*R) || !H->State.bAlive || IsNoble(World, *R)) { return false; }
	FBindView V;
	V.PersonAge = R->GetAgeYears(World.Now);
	V.bBarbarous = BondageAllowed(World);
	V.bSelf = Person == Holder || R->State.Home == H->State.Home;
	V.bAlreadyBound = FindBond(World, Person) != nullptr;
	V.bPersonIsPlayer = R->Identity.Kind != ENpcKind::Npc;
	if (H->Identity.Kind != ENpcKind::Npc && !World.Society.Bond.bPlayerCanHoldBond) { return false; }
	if (!MayBind(World.Society.Bond, V)) { ++World.BondStats.Refused; return false; }
	FSimBond B;
	B.Person = Person; B.Holder = Holder; B.Kind = (uint8)Kind; B.SinceDay = BdgToday(World);
	B.Ransom = (int32)FMath::Min<int64>(MAX_int32 / 2, World.Society.Bond.RansomDays * BdgWage(World));
	World.Bonds.Insert(B, BdgLower(World, Person));
	if (Kind == EBondKind::Slave && LabourerJob(World) != INDEX_NONE) { World.FindNpc(Person)->State.Job = World.Jobs[LabourerJob(World)].Id; }   // le travail qu'on lui impose
	++World.BondStats.Fell[(int32)Cause];
	MergeOpinion(World, Person, Holder, EOpinionReason::BadBoss, Kind == EBondKind::Slave ? -50 : -15, 60, 20 * 365 * SimTime::Day);
	return true;
}

bool FreePerson(FSimWorld& World, FNpcId Person, EBondEnd How)
{
	const int32 At = BdgLower(World, Person);
	if (!World.Bonds.IsValidIndex(At) || World.Bonds[At].Person != Person) { return false; }
	const int32 Hidden = World.Bonds[At].Hidden;
	World.Bonds.RemoveAt(At);
	++World.BondStats.Out[(int32)How];
	const FNpcRecord* R = World.FindNpc(Person);
	if (R && !R->State.bPresent) { World.MoneyAway += Hidden; }      // il l'emporte
	else if (FSimLocation* Home = R ? SimStock::Find(World, R->State.Home) : nullptr) { Home->Money += Hidden; }
	else { SimStock::Find(World, World.Eco.Hall)->Money += Hidden; }
	return true;
}

int32 ThrallWorkPerMille(const FSimWorld& World, const FNpcRecord& R)
{
	const FSimBond* B = FindBond(World, R.Identity.Id);
	if (!B || B->Kind != (uint8)EBondKind::Slave) { return BdgOne; }
	// Il ralentit, selon sa rancune et son courage. C'est son choix ; aucune regle ne le force.
	return FMath::Clamp(850 + 3 * GetOpinion(World, R.Identity.Id, B->Holder, World.Now) - PersonalityAt(World, R, EPersonalityAxis::Courage), 350, BdgOne);
}

void BondageOnDeath(FSimWorld& World, FNpcId Dead)
{
	FreePerson(World, Dead, EBondEnd::Death);
	TArray<FNpcId> Heirs;
	TArray<int32> Weights;
	TArray<FNpcId> Held;
	for (const FSimBond& B : World.Bonds) { if (B.Holder == Dead) { Held.Add(B.Person); } }
	if (Held.Num() == 0) { return; }
	const FNpcRecord* D = World.FindNpc(Dead);
	HeirsOf(World, Dead, Heirs, Weights);
	const FNpcRecord* Next = nullptr;
	for (const FNpcId H : Heirs) { const FNpcRecord* R = BdgLive(World, H); if (R && R->GetAgeYears(World.Now) >= World.Society.Bond.AdultYears) { Next = R; break; } }
	const bool bWill = D && ValueAt(World, *D, ESimValue::Honour) + ValueAt(World, *D, ESimValue::Faith) >= 120;
	for (const FNpcId P : Held)
	{
		if (bWill || !Next || Next->Identity.Id == P) { FreePerson(World, P, EBondEnd::Will); }
		else { World.Bonds[BdgLower(World, P)].Holder = Next->Identity.Id; }
	}
}

void BondageLawChanged(FSimWorld& World)
{
	if (World.Bonds.Num() == 0 || BondageAllowed(World)) { return; }
	while (World.Bonds.Num() > 0) { FreePerson(World, World.Bonds.Last().Person, EBondEnd::LawChanged); }
}

void BondageVillageDay(FSimWorld& World, const FSimDate& Date)
{
	BondageLawChanged(World);
	if (!BondageAllowed(World)) { return; }
	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_Bondage);
	TArray<FNpcId> There;
	for (const FSimBond& B : World.Bonds) { if (B.State == (uint8)EBondState::Fleeing && BdgToday(World) >= B.Ransom) { There.Add(B.Person); } }
	for (const FNpcId P : There) { BdgArrive(World, P); }
	if (BdgToday(World) % 7 == 2) { BdgUpkeep(World); }
	if (Date.DayOfMonth == 3) { BdgMonth(World); BdgComeOfAge(World); }
}

FLocationId PaidTo(const FSimWorld& World, const FNpcRecord& R)
{
	const FSimBond* B = World.Bonds.Num() > 0 ? FindBond(World, R.Identity.Id) : nullptr;
	const FNpcRecord* H = B && B->Kind == (uint8)EBondKind::Slave && B->State == (uint8)EBondState::Held ? World.FindNpc(B->Holder) : nullptr;
	return H && H->State.bAlive && H->State.Home.IsValid() ? H->State.Home : R.State.Home;
}

void BondOnMarriage(FSimWorld& World, FNpcId Person)
{
	const FSimBond* B = World.Bonds.Num() > 0 ? FindBond(World, Person) : nullptr;
	const FNpcRecord* R = B ? BdgLive(World, Person) : nullptr;
	const FNpcRecord* H = B ? BdgLive(World, B->Holder) : nullptr;
	FSimLocation* From = R ? SimStock::Find(World, R->State.Home) : nullptr;
	FSimLocation* To = H ? SimStock::Find(World, H->State.Home) : nullptr;
	if (!From || !To || From == To) { return; }
	const int64 Price = (GetOpinion(World, B->Holder, Person, World.Now) < -30 ? 10 : 5) * BdgWage(World);
	PayMoney(*From, *To, FMath::Clamp<int64>(Price, 0, FMath::Max<int64>(0, From->Money)));
}

bool CaptureTraveller(FSimWorld& World, FNpcId Traveller, FLocationId Camp)
{
	if (!BondageAllowed(World) || BdgDraw(World, 4, Traveller.Value, (uint64)BdgToday(World)) >= World.Society.Bond.CapturePerMille) { return false; }
	const FNpcRecord* T = BdgLive(World, Traveller);
	if (!T) { return false; }
	// Qui paie ces gens-la ? Une maison riche, sans scrupule.
	const FNpcRecord* Buyer = nullptr;
	int64 Most = 60 * BdgWage(World);
	for (const FNpcRecord& R : World.Population)
	{
		if (!IsSimulatedNpc(R) || R.GetAgeYears(World.Now) < 25 || R.State.Home == T->State.Home || FindOutlaw(World, R.Identity.Id) || FindBond(World, R.Identity.Id)) { continue; }
		if (ValueAt(World, R, ESimValue::Honour) + ValueAt(World, R, ESimValue::Faith) > ValueAt(World, R, ESimValue::Money) + 40 || HouseholdHead(World, R.State.Home) != R.Identity.Id) { continue; }
		const FSimLocation* Home = FindLocation(World, R.State.Home);
		if (Home && Home->Money > Most) { Most = Home->Money; Buyer = &R; }
	}
	if (!Buyer) { return false; }
	const FNpcId BuyerId = Buyer->Identity.Id;
	const FLocationId From = Buyer->State.Home;
	if (!BindPerson(World, Traveller, BuyerId, EBondKind::Slave, EBondCause::Capture)) { return false; }
	FSimLocation* Purse = SimStock::Find(World, From);
	FSimLocation* Den = SimStock::Find(World, Camp);
	if (Purse && Den) { PayMoney(*Purse, *Den, FMath::Min<int64>(Purse->Money, 30 * BdgWage(World))); }   // ce que touche la bande. Un crime, meme ici, aux yeux des siens
	for (const FNpcRecord& R : World.Population)
	{
		if (IsSimulatedNpc(R) && R.State.Home == World.FindNpc(Traveller)->State.Home && R.Identity.Id != Traveller && R.GetAgeYears(World.Now) >= 16) { AddGrievance(World, R.Identity.Id, BuyerId, EGrievanceCause::Threat, 700); }
	}
	return true;
}

// =====================================================================
//  Le joueur
// =====================================================================
EBondDeal PlayerRansoms(FSimWorld& World, FNpcId Player, FNpcId Person, bool bFree)
{
	FNpcRecord* Me = World.FindNpc(Player);
	const FNpcRecord* R = BdgLive(World, Person);
	if (!Me || Me->Identity.Kind == ENpcKind::Npc || !Me->State.bAlive || !R || !SocietyOn(World)) { return EBondDeal::Unknown; }
	const FBondageRules& X = World.Society.Bond;
	if (R->GetAgeYears(World.Now) < X.AdultYears) { return EBondDeal::Refused; }
	const FSimBond* B = FindBond(World, Person);
	if (!B)
	{
		if (bFree) { return EBondDeal::Unknown; }                  // deja libre
		// Vouloir tenir une personne libre : un crime partout. Il ne la tient pas ; elle porte plainte.
		MergeOpinion(World, Person, Player, EOpinionReason::BadBoss, X.HolderOpinion, 100, 5 * SimTime::Year);
		OpenCase(World, EFactType::Threatened, Person, Person, R->State.Home, FIntPoint::ZeroValue, BdgToday(World), 0, true);
		return EBondDeal::Crime;
	}
	if (B->Holder == Player)
	{
		if (!bFree) { return EBondDeal::Unknown; }
		FreePerson(World, Person, EBondEnd::Freed);
		return EBondDeal::Done;
	}
	if (B->State != (uint8)EBondState::Held || (!bFree && !X.bPlayerCanHoldBond)) { return EBondDeal::Refused; }
	const int32 Price = B->Ransom;
	if (Me->State.Money < Price) { return EBondDeal::NoMoney; }
	const FNpcRecord* H = BdgLive(World, B->Holder);
	FSimLocation* To = SimStock::Find(World, H ? H->State.Home : World.Eco.Hall);
	if (!To) { return EBondDeal::Unknown; }
	Me->State.Money -= Price;
	To->Money += Price;
	if (bFree)
	{
		FreePerson(World, Person, EBondEnd::Ransom);
		MergeOpinion(World, Person, Player, EOpinionReason::Helped, 40, 60, 10 * SimTime::Year);   // la sienne seulement : aucune recompense du village
		return EBondDeal::Done;
	}
	World.Bonds[BdgLower(World, Person)].Holder = Player;
	MergeOpinion(World, Person, Player, EOpinionReason::BadBoss, X.HolderOpinion, 100, 20 * SimTime::Year);
	for (const FNpcRecord& O : World.Population)                   // les gens l'apprennent, et presque tous le meprisent
	{
		if (!IsSimulatedNpc(O) || O.Identity.Id == Person || O.GetAgeYears(World.Now) < 12) { continue; }
		if (ValueAt(World, O, ESimValue::Money) - ValueAt(World, O, ESimValue::Honour) > 60) { continue; }
		MergeOpinion(World, O.Identity.Id, Player, EOpinionReason::BadBoss, X.HolderOpinion, 100, 5 * SimTime::Year);
	}
	return EBondDeal::Done;
}

EBondDeal PlayerHelpsFlee(FSimWorld& World, FNpcId Player, FNpcId Person)
{
	const FNpcRecord* Me = World.FindNpc(Player);
	const FSimBond* B = FindBond(World, Person);
	if (!Me || Me->Identity.Kind == ENpcKind::Npc || !B || B->State != (uint8)EBondState::Held) { return EBondDeal::Unknown; }
	const FNpcId Holder = B->Holder;
	const int32 Caught = World.BondStats.Caught;
	const bool bAway = BdgFlee(World, *B, true);
	if (bAway) { MergeOpinion(World, Person, Player, EOpinionReason::Helped, 30, 60, 10 * SimTime::Year); return EBondDeal::Done; }
	if (World.BondStats.Caught > Caught && Holder.IsValid()) { MergeOpinion(World, Holder, Player, EOpinionReason::BadBoss, -40, 100, 5 * SimTime::Year); }   // on les a vus ensemble
	return EBondDeal::Refused;
}

int64 HiddenMoney(const FSimWorld& World)
{
	int64 Sum = 0;
	for (const FSimBond& B : World.Bonds) { Sum += B.Hidden; }
	return Sum;
}

bool ValidateBonds(const FSimWorld& World, FString& OutError)
{
	for (int32 i = 0; i < World.Bonds.Num(); ++i)
	{
		const FSimBond& B = World.Bonds[i];
		const FNpcRecord* R = World.FindNpc(B.Person);
		if (i > 0 && World.Bonds[i - 1].Person.Value >= B.Person.Value) { OutError = TEXT("Servitude : liens non tries"); return false; }
		if (!R || R->GetAgeYears(World.Now) < 16) { OutError = FString::Printf(TEXT("Servitude : %u a moins de 16 ans"), B.Person.Value); return false; }
		if (!IsBarbarous(CountryOf(World)))
		{
			const FCountryDef& C = CountryOf(World);
			OutError = FString::Printf(TEXT("Servitude : un lien dans un pays qui l'interdit (%s : savoir %d, tolerance %d ; %d liens, celui de %u depuis le jour %d, nous sommes le %d ; phase %d)"),
				*C.Id.ToString(), C.Learning, C.Tolerance, World.Bonds.Num(), B.Person.Value, B.SinceDay, BdgToday(World), SocietyOn(World) ? 1 : 0);
			return false;
		}
	}
	return true;
}

FString DescribeBondage(const FSimWorld& World)
{
	const FBondStats& S = World.BondStats;
	int32 Serfs = 0;
	for (const FSimBond& B : World.Bonds) { Serfs += B.Kind == (uint8)EBondKind::Serf ? 1 : 0; }
	return FString::Printf(TEXT("Servitude : %s. %d serfs, %d esclaves. Tombes : peine %d, dette %d, capture %d, a 16 ans %d. Sortis : fuite %d, rachat %d, liberes %d, testament %d, loi %d, mort %d. Fuites tentees %d (aidees %d), reprises %d.\n  %s\n  %s"),
		BondageAllowed(World) ? TEXT("permise par ce pays") : TEXT("interdite ici"), Serfs, World.Bonds.Num() - Serfs, S.Fell[0], S.Fell[1], S.Fell[2], S.Fell[3], S.Out[0], S.Out[1], S.Out[2], S.Out[3], S.Out[4], S.Out[5], S.Tried, S.Helped, S.Caught, *S.Escape, *S.Taken);
}

FArchive& operator<<(FArchive& Ar, FSimBond& B) { return Ar << B.Person << B.Holder << B.SinceDay << B.Ransom << B.Kind << B.State << B.Hidden; }
