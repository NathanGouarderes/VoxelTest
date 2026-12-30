#include "Sim/SimDebt.h"
#include "Sim/SimWorld.h"
#include "Sim/SimCraft.h"
#include "Sim/SimCalendar.h"
#include "Sim/SimDailyLife.h"
#include "Algo/BinarySearch.h"

// =====================================================================
//  Outils prives. Noms prefixes "Deb" : uniques dans le build unity.
// =====================================================================
namespace
{
	constexpr int32 DebOne = 1000;

	int32 DebToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
	int32 DebDraw(const FSimWorld& World, uint64 A, uint64 B, int32 Range = DebOne)
	{
		uint64 Key = SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Debt);
		Key = SimSeed::Combine(SimSeed::Combine(Key, A), SimSeed::Combine(B, (uint64)DebToday(World)));
		return (int32)(Key % (uint64)Range);
	}
	const FNpcRecord* DebLive(const FSimWorld& World, FNpcId Id)
	{
		const FNpcRecord* R = Id.IsValid() ? World.FindNpc(Id) : nullptr;
		return R && IsSimulatedNpc(*R) ? R : nullptr;
	}
	bool DebAdult(const FSimWorld& World, const FNpcRecord* R) { return R && R->GetAgeYears(World.Now) >= World.Market.Debt.MinAge; }

	// Une valeur en deniers, au prix du jour ; a defaut, la moitie de celle du catalogue.
	int64 DebWorth(const FSimWorld& World, FGoodIndex Good)
	{
		const int64 Price = HallPrice(World, Good);
		return Price > 0 ? Price : FMath::Max<int64>(1, (int64)World.Catalog->Good(Good).ReferenceValue * World.Economy.DeniersPerValue * PriceLevel(World) / DebOne / 2);
	}
	int64 DebGrainPrice(const FSimWorld& World) { return FMath::Max<int64>(1, HallPrice(World, World.Eco.Crop[(int32)ECrop::Wheat])); }
	int64 DebDayWage(const FSimWorld& World) { return FMath::Max<int64>(1, (int64)World.Economy.TownWagePerDay * PriceLevel(World) / DebOne); }
	int64 DebInDeniers(const FSimWorld& World, const FSimDebt& D)
	{
		return D.Unit == (uint8)EDebtUnit::GrainKg ? D.Amount * DebGrainPrice(World) : D.Unit == (uint8)EDebtUnit::WorkDays ? D.Amount * DebDayWage(World) : D.Amount;
	}

	// Celui qui signe : le chef du foyer, ou le premier de l'atelier.
	FNpcId DebSigner(const FSimWorld& World, const FSimLocation& Place)
	{
		if (Place.Kind == ELocationKind::House)
		{
			const FNpcId Head = HouseholdHead(World, Place.Id);
			return DebAdult(World, DebLive(World, Head)) ? Head : FNpcId();
		}
		for (const FNpcRecord& R : World.Population)              // ordre des Ids
		{
			if (IsSimulatedNpc(R) && DebAdult(World, &R) && FindWorkplaceOf(World, R) == Place.Id) { return R.Identity.Id; }
		}
		return FNpcId();
	}

	bool DebGoodEnd(EDebtOutcome O) { return O == EDebtOutcome::Repaid || O == EDebtOutcome::Forgiven || O == EDebtOutcome::Honour; }
	void DebStory(FSimWorld& World, const FSimDebt& D, EDebtOutcome Outcome)
	{
		FDebtStats& S = World.DebtStats;
		++S.Outcomes[(int32)Outcome];
		if (Outcome == EDebtOutcome::Delay || Outcome == EDebtOutcome::Erased || !D.Creditor.IsValid()) { return; }
		int32 Same = 0;
		for (const FSimDebtStory& X : S.Log) { Same += DebGoodEnd(X.Outcome) == DebGoodEnd(Outcome) ? 1 : 0; }
		if (Same >= 20) { return; }
		FSimDebtStory& X = S.Log.AddDefaulted_GetRef();
		X.Debtor = D.Debtor; X.Creditor = D.Creditor; X.StartDay = D.StartDay; X.Day = DebToday(World);
		X.Amount = D.Amount; X.Received = D.Received; X.Unit = D.Unit; X.Outcome = Outcome; X.Delays = (uint8)FMath::Min<int32>(D.State, 2);
	}

	int32 DebIndex(const FSimWorld& World, FNpcId Debtor, FNpcId Creditor, int32 StartDay, uint8 Unit)
	{
		return World.Debts.IndexOfByPredicate([&](const FSimDebt& D) { return D.Debtor == Debtor && D.Creditor == Creditor && D.StartDay == StartDay && D.Unit == Unit; });
	}
	void DebRemove(FSimWorld& World, int32 At)
	{
		const FSimDebt D = World.Debts[At];
		if (D.PledgeQuantity > 0) { World.Pledges.RemoveAll([&D](const FSimPledge& P) { return P.Debtor == D.Debtor && P.Creditor == D.Creditor && P.StartDay == D.StartDay; }); }
		World.Debts.RemoveAt(At);
	}

	// Ou va l'argent du preteur : sa maison, ou la halle.
	FSimLocation* DebCreditorPlace(FSimWorld& World, const FSimDebt& D)
	{
		if (!D.Creditor.IsValid()) { return SimStock::Find(World, World.Eco.Hall); }
		const FNpcRecord* C = DebLive(World, D.Creditor);
		return C ? SimStock::Find(World, C->State.Home) : nullptr;
	}

	int64 DebKeep(const FSimWorld& World, const FSimLocation& L)
	{
		return L.Kind == ELocationKind::House ? (int64)World.Market.Debt.KeepPerMouth * L.Mouths * PriceLevel(World) / DebOne : World.Economy.StartShopBox / 2;
	}
	int32 DebGrainSpare(const FSimWorld& World, const FHomeFood& Food)
	{
		const int64 Need = (int64)Food.Mouths * World.Economy.FoodGramsPerDay * (DaysToNewGrain(World.Farm, World.Now) + World.Economy.HomeSafetyDays / 2) / 1000;
		return (int32)FMath::Max<int64>(0, Food.TotalFreeKg - Need);
	}
	int32 DebMoveGrain(FSimWorld& World, FSimLocation& From, FSimLocation& To, int32 Kg)
	{
		const FHomeFood Food = CountHomeFood(World, From);         // les semences ne partent jamais
		int32 Moved = 0;
		for (int32 c = 1; c < (int32)ECrop::Count && Moved < Kg; ++c) { Moved += SimStock::Move(World, From, To, World.Eco.Crop[c], FMath::Min(Kg - Moved, Food.FreeKg[c])); }
		return Moved;
	}

	// Rend ce qu'il peut. bAll : le jour dit, il vide presque sa bourse. Renvoie vrai si la dette est eteinte.
	bool DebPay(FSimWorld& World, int32 At, bool bAll)
	{
		FSimDebt& D = World.Debts[At];
		const FNpcRecord* R = DebLive(World, D.Debtor);
		FSimLocation* To = DebCreditorPlace(World, D);
		if (!R || !To) { return false; }
		if (D.Unit == (uint8)EDebtUnit::GrainKg)
		{
			FSimLocation* Home = SimStock::Find(World, R->State.Home);
			if (Home && Home != To)
			{
				const FHomeFood Food = CountHomeFood(World, *Home);
				const int32 Spare = bAll ? FMath::Max(0, Food.TotalFreeKg - (int32)((int64)Food.Mouths * World.Economy.FoodGramsPerDay * 60 / 1000)) : DebGrainSpare(World, Food);
				D.Amount -= DebMoveGrain(World, *Home, *To, FMath::Min(D.Amount, Spare));
			}
		}
		else if (D.Unit == (uint8)EDebtUnit::Deniers)
		{
			for (const FLocationId Where : { R->State.Home, FindWorkplaceOf(World, *R) })
			{
				FSimLocation* From = SimStock::Find(World, Where);
				if (!From || From == To || From->Id == World.Eco.Hall || D.Amount <= 0) { continue; }
				if (From->Kind != ELocationKind::House && FindParcel(World, From->Id)) { continue; }
				const int64 Keep = bAll ? DebKeep(World, *From) / 4 : DebKeep(World, *From);
				const int64 Pay = FMath::Clamp<int64>(From->Money - Keep, 0, D.Amount);
				if (Pay <= 0) { continue; }
				PayMoney(*From, *To, Pay);
				World.DebtStats.PaidBack += Pay;
				D.Amount -= (int32)Pay;
			}
		}
		return D.Amount <= 0;
	}

	void DebClose(FSimWorld& World, int32 At, const FSimDebt& Was, EDebtOutcome Outcome)
	{
		DebStory(World, Was, Outcome);
		if (Outcome == EDebtOutcome::Repaid && Was.Creditor.IsValid())
		{
			MergeOpinion(World, Was.Creditor, Was.Debtor, EOpinionReason::DebtPaid, 6, 15, 5 * SimTime::Year);
			// Il a rendu plus qu'il n'a recu. S'il est amer, il le dira.
			if (Was.Amount > Was.Received && DebDraw(World, Was.Debtor.Value, Was.Creditor.Value) < World.Market.Debt.TellPerMille)
			{
				if (const FNpcRecord* R = DebLive(World, Was.Debtor)) { WitnessHome(World, R->State.Home, EFactType::Usury, Was.Creditor, Was.Debtor.Value); ++World.DebtStats.UsuryTold; }
			}
		}
		DebRemove(World, At);
	}

	int32 DebWorkPerMille(const FSimWorld& World, const FNpcRecord& R)
	{
		return (int32)((int64)FamilyWorkPerMille(World, R) * HealthWorkPerMille(World, R.Identity.Id) / DebOne * InjuryWorkPerMille(World, R.Identity.Id) / DebOne);
	}

	// Le jour dit, et il ne peut pas. Le debiteur propose, le preteur compare.
	void DebDue(FSimWorld& World, FNpcId Debtor, FNpcId Creditor, int32 StartDay, uint8 Unit)
	{
		const int32 At = DebIndex(World, Debtor, Creditor, StartDay, Unit);
		if (At == INDEX_NONE) { return; }
		const FDebtRules& Rules = World.Market.Debt;
		const FSimDebt Was = World.Debts[At];
		const FNpcRecord* R = DebLive(World, Debtor);
		if (!R) { World.DebtStats.Written += DebInDeniers(World, Was); DebClose(World, At, Was, EDebtOutcome::Erased); return; }   // parti : personne ne paiera
		if (DebPay(World, At, true)) { DebClose(World, At, Was, EDebtOutcome::Repaid); return; }
		FSimDebt& D = World.Debts[At];

		// Le garant paie, et devient creancier.
		if (const FNpcRecord* G = DebLive(World, D.Guarantor))
		{
			FSimLocation* From = SimStock::Find(World, G->State.Home);
			FSimLocation* To = DebCreditorPlace(World, D);
			if (D.Unit == (uint8)EDebtUnit::Deniers && From && To && From != To && From->Money - DebKeep(World, *From) / 2 >= D.Amount)
			{
				const FNpcId Payer = D.Guarantor;
				const int32 Rest = D.Amount;
				PayMoney(*From, *To, Rest);
				DebClose(World, At, Was, EDebtOutcome::Guarantor);
				AddDebt(World, Debtor, Payer, Rest, Rest, EDebtUnit::Deniers, NextDueDay(World));
				MergeOpinion(World, Payer, Debtor, EOpinionReason::UnpaidDebt, Rules.GuarantorLoss, 60, 10 * SimTime::Year);
				return;
			}
		}

		const FNpcRecord* C = DebLive(World, Creditor);
		const FNpcRecord* Judge = DebLive(World, FindOffice(World, EOffice::Judge));
		const FNpcRecord* Decides = C ? C : Judge;                    // pour le domaine : l'homme du seigneur
		const int32 Opinion = C ? GetOpinion(World, Creditor, Debtor, World.Now) : 0;
		const int32 Hard = Decides ? 2 * PersonalityAt(World, *Decides, EPersonalityAxis::Aggressiveness) + 3 * (ValueAt(World, *Decides, ESimValue::Money) - 50) : 0;
		const int32 Soft = Decides ? 3 * (ValueAt(World, *Decides, ESimValue::Faith) - 50) + PersonalityAt(World, *Decides, EPersonalityAxis::Loyalty) : 0;
		const int64 Value = DebInDeniers(World, D);
		const int32 Known = C && FindFact(World, Creditor, EFactType::DoesNotPay, Debtor) ? 200 : 0;

		// Les notes : la plus haute gagne. A egalite, l'ordre de cette liste, du plus doux au plus dur.
		enum { Forget = 0, Wait = 1, Work = 2, Pledge = 3, Court = 4, NumWays = 5 };
		int32 Score[NumWays] = { MIN_int32, MIN_int32, MIN_int32, MIN_int32, MIN_int32 };
		Score[Forget] = (Value <= Rules.ForgiveBelow ? 450 : -40) + 8 * Opinion + Soft - Hard;   // un ami, surtout s'il a deja attendu une fois
		if (D.State < (uint8)EDebtState::DelayedTwice) { Score[Wait] = 360 - 250 * D.State + 3 * Opinion + Soft - Hard - Known; }
		// Travailler : il faut des bras a donner, et quelque chose a faire chez le preteur.
		const FSimLocation* Boss = C ? FindLocation(World, C->State.Home) : nullptr;
		const int64 Days = Value / DebDayWage(World) + 1;
		if (HiresOn(World) && Boss && FindParcel(World, Boss->Id) && Days <= Rules.WorkMaxDays && DebWorkPerMille(World, *R) >= 700 && Boss->Id != R->State.Home) { Score[Work] = 380 + 2 * Opinion + Soft / 2; }
		const FSimPledge* P = D.PledgeQuantity > 0 ? World.Pledges.FindByPredicate([&Was](const FSimPledge& X) { return X.Debtor == Was.Debtor && X.Creditor == Was.Creditor && X.StartDay == Was.StartDay; }) : nullptr;
		if (P) { Score[Pledge] = 460 + Hard / 2; }
		Score[Court] = 180 + Hard - 4 * Opinion - Soft + 120 * D.State + Known;
		int32 Best = 0;
		for (int32 k = 1; k < NumWays; ++k) { if (Score[k] > Score[Best]) { Best = k; } }

		FSimLocation* Home = SimStock::Find(World, R->State.Home);
		FSimLocation* To = DebCreditorPlace(World, D);
		if (Best != Forget) { TabooBroken(World, Debtor, ETaboo::BreakContract); }   // phase 11A
		if (Best != Forget && C) { WitnessHome(World, C->State.Home, EFactType::DoesNotPay, Debtor, Creditor.Value); }
		if (Best == Forget)
		{
			World.DebtStats.Written += Value;
			DebClose(World, At, Was, EDebtOutcome::Forgiven);
			if (C) { AddService(World, Debtor, Creditor, EServiceKind::Food, (int32)FMath::Clamp<int64>(Value / 600, 5, 60)); }   // un service rendu, dont on se souvient
		}
		else if (Best == Wait)
		{
			++D.State;
			D.DueDay = NextDueDay(World);
			DebStory(World, Was, EDebtOutcome::Delay);
			if (C) { MergeOpinion(World, Creditor, Debtor, EOpinionReason::UnpaidDebt, -8, 40, 5 * SimTime::Year); }
		}
		else if (Best == Work)
		{
			D.State = (uint8)EDebtState::Working;
			D.Unit = (uint8)EDebtUnit::WorkDays;
			D.Amount = (int32)Days;
			D.DueDay = DebToday(World) + SimCalendar::DaysPerYear;
			DebStory(World, Was, EDebtOutcome::Work);
		}
		else if (Best == Pledge)
		{
			const FGoodIndex Good = World.Catalog->FindGood(P->Good);
			int64 Got = 0;
			if (Home && To && Home != To && IsSeizable(World, *Home, Good, D.PledgeQuantity)) { Got = SimStock::Move(World, *Home, *To, Good, D.PledgeQuantity) * DebWorth(World, Good); }
			World.DebtStats.Written += FMath::Max<int64>(0, Value - Got);
			DebClose(World, At, Was, EDebtOutcome::Pledge);
			if (C) { MergeOpinion(World, Debtor, Creditor, EOpinionReason::UnpaidDebt, -10, 40, 5 * SimTime::Year); }
		}
		else
		{
			// Le contrat est ecrit : pas d'enquete. Le juge ecoute, puis on saisit ce que la loi permet. Le reste est perdu.
			int64 Owed = Value;
			if (C && Judge && Was.Unit != (uint8)EDebtUnit::WorkDays && D.Amount > D.Received && D.Guarantor.IsValid() && ValueAt(World, *Judge, ESimValue::Faith) >= 50)
			{
				Owed = Owed * D.Received / FMath::Max(1, D.Amount);     // le garant a vu les pieces : l'usure est prouvee
				WitnessHome(World, R->State.Home, EFactType::Usury, Creditor, Debtor.Value);
				++World.DebtStats.UsuryTold;
			}
			const int64 Got = Home && To && Home != To && Judge ? SeizeGoods(World, Home->Id, To->Id, Owed) : 0;
			World.DebtStats.Seized += Got;
			World.DebtStats.Written += FMath::Max<int64>(0, Value - Got);
			DebClose(World, At, Was, EDebtOutcome::Court);
			if (C)
			{
				MergeOpinion(World, Debtor, Creditor, EOpinionReason::UnpaidDebt, -25, 60, 10 * SimTime::Year);
				MergeOpinion(World, Creditor, Debtor, EOpinionReason::UnpaidDebt, -20, 60, 10 * SimTime::Year);
			}
			AddFeeling(World, Debtor, EEmotion::Shame, 300, EFeelingCause::Danger, 0);
		}
	}

	bool DebKin(const FNpcRecord& A, const FNpcRecord& B)
	{
		return A.Identity.Father == B.Identity.Id || A.Identity.Mother == B.Identity.Id || B.Identity.Father == A.Identity.Id || B.Identity.Mother == A.Identity.Id
			|| (A.Identity.Mother.IsValid() && A.Identity.Mother == B.Identity.Mother);
	}

	struct FDebLender { FNpcId Id; FLocationId Home; int32 Opinion = 0; };

	// Une maison bientot sans pain, et que le seigneur n'aide plus. Elle demande a quatre maisons qu'elle connait.
	// Deniers > 0 : pas pour manger, pour remplacer ce qui est use. Alors seulement de l'argent.
	void DebAsk(FSimWorld& World, FLocationId HomeId, int64 Deniers = 0)
	{
		const FDebtRules& Rules = World.Market.Debt;
		const FNpcId Asker = HouseholdHead(World, HomeId);
		const FNpcRecord* A = DebLive(World, Asker);
		if (!DebAdult(World, A) || DebtsOf(World, Asker).Num() >= Rules.MaxPerPerson) { return; }
		const int32 WantKg = (int32)((int64)FindLocation(World, HomeId)->Mouths * World.Economy.FoodGramsPerDay * Rules.LoanDays / 1000) + 1;
		const int64 Price = DebGrainPrice(World);
		const FSimLocation* Hall = FindLocation(World, World.Eco.Hall);
		int32 OnSale = 0;
		for (int32 c = 1; Hall && c < (int32)ECrop::Count; ++c) { OnSale += SimStock::Count(*Hall, World.Eco.Crop[c]); }
		TArray<FLocationId> Homes;
		HomesToAsk(World, *A, Homes);
		TArray<FDebLender> Lenders;
		for (const FLocationId H : Homes)
		{
			const FNpcId Head = HouseholdHead(World, H);
			if (!DebAdult(World, DebLive(World, Head)) || Head == Asker) { continue; }
			FDebLender& X = Lenders.AddDefaulted_GetRef();
			X.Id = Head; X.Home = H; X.Opinion = GetOpinion(World, Asker, Head, World.Now);
		}
		Lenders.Sort([](const FDebLender& X, const FDebLender& Y) { return X.Opinion != Y.Opinion ? X.Opinion > Y.Opinion : X.Id.Value < Y.Id.Value; });
		int32 Visits = 0;
		for (const FDebLender& Lender : Lenders)
		{
			if (Visits >= Rules.AskHomes) { return; }
			const FNpcRecord& L = *World.FindNpc(Lender.Id);
			FSimLocation* From = SimStock::Find(World, Lender.Home);
			FSimLocation* To = SimStock::Find(World, HomeId);
			if (!From || !To || From->Mouths == 0) { continue; }
			// De quoi : du grain s'il en a de trop, sinon des pieces si la halle vend encore.
			const bool bGrain = Deniers <= 0 && DebGrainSpare(World, CountHomeFood(World, *From)) >= WantKg;
			if (Deniers > 0 && From->Money - 2 * DebKeep(World, *From) < Deniers) { continue; }
			if (!bGrain && Deniers <= 0 && (OnSale < WantKg || From->Money - 2 * DebKeep(World, *From) < WantKg * Price)) { continue; }   // il ne peut pas : ce n'est pas un refus
			++Visits;
			++World.DebtStats.Asked;
			const int32 Opinion = GetOpinion(World, Lender.Id, Asker, World.Now);
			const bool bKin = DebKin(*A, L);
			const bool bFree = bKin || Opinion >= Rules.FriendFrom;
			// Le risque CRU : ce qu'il sait de lui, et ce qui se voit.
			int32 Risk = 60 + (FindParcel(World, HomeId) ? 0 : 60) - Opinion;
			for (const FSimFact& F : FactsOf(World, Lender.Id)) { Risk += F.Subject != Asker ? 0 : F.Type == EFactType::DoesNotPay ? 120 : F.Type == EFactType::Owes ? 40 : 0; }
			Risk = FMath::Clamp(Risk, 0, Rules.HiddenRiskMax);
			FNpcId Guarantor;
			if (!bFree && Risk >= Rules.GuarantorRisk)
			{
				int32 BestTrust = 29;
				for (const FDebLender& G : Lenders)
				{
					const int32 Trust = GetOpinion(World, G.Id, Asker, World.Now);
					if (G.Id == Lender.Id || Trust <= BestTrust || FindLocation(World, G.Home)->Money < 2 * (Deniers > 0 ? Deniers : WantKg * Price)) { continue; }
					BestTrust = Trust;
					Guarantor = G.Id;
				}
				if (Guarantor.IsValid()) { Risk /= 2; }
			}
			const bool bGain = !bFree && LendsForGain(World, L);
			const int32 Will = 480 + 5 * Opinion + (bKin ? 150 : 0) + 2 * PersonalityAt(World, L, EPersonalityAxis::Loyalty)
				+ (bGain ? 100 + 3 * (ValueAt(World, L, ESimValue::Money) - 50) : 3 * (ValueAt(World, L, ESimValue::Faith) - 50)) - Risk;
			if (Will < 500)
			{
				++World.DebtStats.Refused;
				MergeOpinion(World, Asker, Lender.Id, EOpinionReason::RefusedHelp, World.Service.RefusedValue / 2, World.Service.RefusedCap, (FSimTime)World.Service.RefusedYears * SimTime::Year);
				continue;
			}
			const int32 Want = bGrain ? WantKg : (int32)FMath::Min<int64>(MAX_int32 / 2, Deniers > 0 ? Deniers : WantKg * Price);
			const int32 Written = bGain ? (int32)((int64)Want * (DebOne + Rules.HiddenBase + Risk) / DebOne) : Want;
			const EDebtUnit Unit = bGrain ? EDebtUnit::GrainKg : EDebtUnit::Deniers;
			if (!AddDebt(World, Asker, Lender.Id, Written, Want, Unit, NextDueDay(World), Guarantor)) { return; }
			if (bGain) { TabooBroken(World, Lender.Id, ETaboo::LendForGain); }
			if (bGrain) { World.DebtStats.GrainLent += DebMoveGrain(World, *From, *To, Want); }
			else { PayMoney(*From, *To, Want); World.DebtStats.PrivateLent += Want; }
			++World.DebtStats.PrivateLoans;
			World.DebtStats.ForGoods += Deniers > 0 ? 1 : 0;
			World.DebtStats.HiddenGain += Written - Want;
			World.DebtStats.WithGuarantor += Guarantor.IsValid() ? 1 : 0;
			WitnessHome(World, Lender.Home, EFactType::Owes, Asker, Lender.Id.Value);
			// Le gage : une vache, si le preteur n'est pas un proche.
			if (!bFree && AnimalsOn(World))
			{
				const FGoodIndex Cow = World.Eco.BeastGood[EBeast::Cow];
				const int32 At = DebIndex(World, Asker, Lender.Id, DebToday(World), (uint8)Unit);
				if (At != INDEX_NONE && World.Debts[At].PledgeQuantity == 0 && IsSeizable(World, *To, Cow, 1))
				{
					World.Debts[At].PledgeQuantity = 1;
					FSimPledge& P = World.Pledges.AddDefaulted_GetRef();
					P.Debtor = Asker; P.Creditor = Lender.Id; P.StartDay = DebToday(World); P.Good = World.Catalog->Good(Cow).Id;
				}
			}
			return;
		}
	}

	const TCHAR* DebOutcomeName(EDebtOutcome O)
	{
		static const TCHAR* Names[] = { TEXT("rendue"), TEXT("un delai"), TEXT("en travail"), TEXT("le gage"), TEXT("la justice"), TEXT("effacee"),
			TEXT("payee par le garant"), TEXT("morte avec lui"), TEXT("rendue par honneur") };
		static_assert(UE_ARRAY_COUNT(Names) == (int32)EDebtOutcome::Count, "un nom par issue");
		return Names[(int32)O];
	}
	const TCHAR* DebUnitName(uint8 Unit) { return Unit == (uint8)EDebtUnit::GrainKg ? TEXT("kg de grain") : Unit == (uint8)EDebtUnit::WorkDays ? TEXT("jours") : TEXT("deniers"); }
}

bool DebtsOn(const FSimWorld& World) { return World.Market.bEnabled && CraftOn(World) && World.Market.Debt.bEnabled && World.bDailyLifeEnabled && World.Eco.IsReady(); }

int32 NextDueDay(const FSimWorld& World)
{
	int32 Days = DaysToNewGrain(World.Farm, World.Now) + World.Market.Debt.AfterHarvestDays;
	if (Days < 90) { Days += SimCalendar::DaysPerYear; }           // une dette de l'ete attend la moisson d'apres
	return DebToday(World) + Days;
}

TConstArrayView<FSimDebt> DebtsOf(const FSimWorld& World, FNpcId Debtor)
{
	const int32 From = Algo::LowerBoundBy(World.Debts, Debtor.Value, [](const FSimDebt& D) { return D.Debtor.Value; });
	int32 To = From;
	while (To < World.Debts.Num() && World.Debts[To].Debtor == Debtor) { ++To; }
	return TConstArrayView<FSimDebt>(World.Debts.GetData() + From, To - From);
}

int64 DebtOfHome(const FSimWorld& World, FLocationId Home, bool bDomainOnly)
{
	int64 Sum = 0;
	for (const FSimDebt& D : World.Debts)
	{
		if (bDomainOnly && D.Creditor.IsValid()) { continue; }
		const FNpcRecord* R = World.FindNpc(D.Debtor);
		if (R && R->State.Home == Home) { Sum += DebInDeniers(World, D); }
	}
	return Sum;
}

int64 CreditLeft(const FSimWorld& World, const FSimLocation& Place, int32 Mouths)
{
	const bool bHouse = Place.Kind == ELocationKind::House;
	const int64 Full = bHouse ? HomeCredit(World, Mouths) : World.Economy.ShopCredit;
	if (!DebtsOn(World)) { return Full; }
	if (bHouse && LordOn(World) && World.Domain.Choice == (uint8)EAlmsChoice::Refuse) { return 0; }   // phase 10C : il a ferme sa porte
	const FSimLocation* Hall = FindLocation(World, World.Eco.Hall);
	if (!Hall || Hall->Money <= 0) { return 0; }
	int64 Owed = 0;
	if (bHouse) { Owed = DebtOfHome(World, Place.Id, true); }
	else
	{
		for (const FSimDebt& D : World.Debts)
		{
			const FNpcRecord* R = D.Creditor.IsValid() ? nullptr : World.FindNpc(D.Debtor);
			if (R && FindWorkplaceOf(World, *R) == Place.Id) { Owed += D.Amount; }
		}
	}
	return FMath::Clamp<int64>(Full - Owed, 0, Hall->Money);
}

bool AddDebt(FSimWorld& World, FNpcId Debtor, FNpcId Creditor, int32 Amount, int32 Received, EDebtUnit Unit, int32 DueDay, FNpcId Guarantor)
{
	if (!DebAdult(World, DebLive(World, Debtor)) || Amount <= 0 || Debtor == Creditor) { return false; }
	const int32 From = Algo::LowerBoundBy(World.Debts, Debtor.Value, [](const FSimDebt& D) { return D.Debtor.Value; });
	int32 To = From;
	for (; To < World.Debts.Num() && World.Debts[To].Debtor == Debtor; ++To)
	{
		FSimDebt& D = World.Debts[To];
		if (D.Creditor == Creditor && D.Unit == (uint8)Unit && D.State != (uint8)EDebtState::Working && D.Amount <= MAX_int32 / 2)
		{
			D.Amount += Amount;                                      // le meme livre, une ligne de plus ; le jour dit ne bouge pas
			D.Received += Received;
			return true;
		}
	}
	if (To - From >= World.Market.Debt.MaxPerPerson) { return false; }
	FSimDebt D;
	D.Debtor = Debtor; D.Creditor = Creditor; D.Guarantor = Guarantor;
	D.Amount = Amount; D.Received = Received; D.DueDay = DueDay; D.StartDay = DebToday(World); D.Unit = (uint8)Unit;
	World.Debts.Insert(D, To);
	return true;
}

int64 DomainLend(FSimWorld& World, FLocationId PlaceId, int64 Deniers)
{
	FSimLocation* Place = SimStock::Find(World, PlaceId);
	FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
	if (!DebtsOn(World) || !Place || !Hall || Place == Hall) { return 0; }
	const int64 Lent = FMath::Clamp<int64>(FMath::Min<int64>(Deniers, Hall->Money), 0, MAX_int32 / 2);
	if (Lent <= 0 || !AddDebt(World, DebSigner(World, *Place), FNpcId(), (int32)Lent, (int32)Lent, EDebtUnit::Deniers, NextDueDay(World))) { return 0; }
	PayMoney(*Hall, *Place, Lent);
	++World.DebtStats.DomainLoans;
	World.DebtStats.DomainLent += Lent;
	return Lent;
}

bool IsSeizable(const FSimWorld& World, const FSimLocation& Home, FGoodIndex Good, int32 Quantity)
{
	if (!World.Catalog.IsValid() || !Good.IsValid() || Quantity <= 0) { return false; }
	const int32 Have = SimStock::Count(Home, Good);
	if (Have < Quantity) { return false; }
	const ECrop Crop = World.Eco.CropOf(Good);
	if (Crop != ECrop::None)
	{
		const FHomeFood Food = CountHomeFood(World, Home);            // FreeKg ne compte deja plus les semences
		const int32 Week = (int32)((int64)Food.Mouths * World.Economy.FoodGramsPerDay * 7 / 1000) + World.Economy.CookBatchKg;
		return Quantity <= Food.FreeKg[(int32)Crop] && Food.TotalFreeKg - Quantity >= Week;
	}
	if (World.Eco.Foods.Contains(Good)) { return Have - Quantity >= 14 * FMath::Max<int32>(1, Home.Mouths); }
	if (Good == World.Eco.LackGood[0] || Good == World.Eco.LackGood[1]) { return false; }   // les habits, les chaussures
	if (Good == World.Eco.Hay || Good == World.Eco.Straw) { return false; }                 // sans foin, les betes meurent : personne n'y gagne
	if (World.Catalog->Good(Good).ToolMask != 0) { return Have - Quantity >= 1; }           // le dernier outil du metier, et le dernier attelage
	return true;
}

int64 SeizeGoods(FSimWorld& World, FLocationId FromId, FLocationId ToId, int64 Deniers)
{
	FSimLocation* From = SimStock::Find(World, FromId);
	FSimLocation* To = SimStock::Find(World, ToId);
	if (!From || !To || From == To || Deniers <= 0) { return 0; }
	int64 Got = FMath::Clamp<int64>(From->Money - DebKeep(World, *From) / 4, 0, Deniers);     // les pieces d'abord
	if (Got > 0) { PayMoney(*From, *To, Got); }
	for (int32 g = 0; g < World.Catalog->Goods.Num() && Got < Deniers; ++g)
	{
		const FGoodIndex Good = FGoodIndex::Make(g);
		const int32 Have = SimStock::Count(*From, Good);
		if (Have <= 0) { continue; }
		const int64 Unit = DebWorth(World, Good);
		int32 Low = 0, High = (int32)FMath::Min<int64>(Have, (Deniers - Got) / Unit);          // jamais plus que du : pas une vache pour trois sous
		while (Low < High)
		{
			const int32 Mid = (Low + High + 1) / 2;
			if (IsSeizable(World, *From, Good, Mid)) { Low = Mid; } else { High = Mid - 1; }
		}
		if (Low > 0) { Got += SimStock::Move(World, *From, *To, Good, Low) * Unit; }
	}
	return Got;
}

bool DebtFromFine(FSimWorld& World, FNpcId Accused, FNpcId Victim, int64 Deniers)
{
	if (!DebtsOn(World) || Deniers <= 0 || Deniers > MAX_int32 / 2) { return false; }
	const FNpcId Creditor = DebLive(World, Victim) ? Victim : FNpcId();
	return AddDebt(World, Accused, Creditor, (int32)Deniers, (int32)Deniers, EDebtUnit::Deniers, NextDueDay(World));
}

void DebtsOnDeath(FSimWorld& World, FNpcId Dead, TConstArrayView<FNpcId> Heirs)
{
	const FDebtRules& Rules = World.Market.Debt;
	for (int32 i = World.Debts.Num() - 1; i >= 0; --i)
	{
		const FSimDebt D = World.Debts[i];
		if (D.Guarantor == Dead) { World.Debts[i].Guarantor = FNpcId(); }
		if (D.Debtor != Dead && D.Creditor != Dead) { continue; }
		// La dette d'honneur : rien ne l'y oblige.
		bool bPaid = false;
		if (D.Debtor == Dead && DebtsOn(World) && D.Unit == (uint8)EDebtUnit::Deniers && DebLive(World, D.Creditor))
		{
			for (const FNpcId H : Heirs)
			{
				const FNpcRecord* R = DebLive(World, H);
				FSimLocation* From = DebAdult(World, R) ? SimStock::Find(World, R->State.Home) : nullptr;
				FSimLocation* To = DebCreditorPlace(World, D);
				if (!From || !To || From == To || From->Money - DebKeep(World, *From) < D.Amount) { continue; }
				const int32 Score = 5 * (ValueAt(World, *R, ESimValue::Honour) - 50) + 2 * GetOpinion(World, H, D.Creditor, World.Now) - 2 * (ValueAt(World, *R, ESimValue::Money) - 50);
				if (Score < Rules.HonourFrom) { continue; }
				PayMoney(*From, *To, D.Amount);
				World.DebtStats.PaidBack += D.Amount;
				MergeOpinion(World, D.Creditor, H, EOpinionReason::DebtPaid, 30, 40, 20 * SimTime::Year);
				bPaid = true;
				break;
			}
		}
		if (!bPaid) { World.DebtStats.Written += DebInDeniers(World, D); }
		DebStory(World, D, bPaid ? EDebtOutcome::Honour : EDebtOutcome::Erased);
		DebRemove(World, i);
	}
}

void AdoptNegativePurses(FSimWorld& World)
{
	FSimLocation* Hall = SimStock::Find(World, World.Eco.Hall);
	if (!DebtsOn(World) || !Hall) { return; }
	const int32 Due = NextDueDay(World);
	for (FNpcRecord& R : World.Population) { if (R.State.Money < 0) { Hall->Money += R.State.Money; R.State.Money = 0; } }
	for (FSimLocation& L : World.Locations)
	{
		// La halle rend l'argent qui n'a jamais existe. Si elle ne l'a plus, il est chez ceux qui lui ont vendu : les plus riches deviennent creanciers.
		const FNpcId Signer = L.Money < 0 && L.Id != Hall->Id ? DebSigner(World, L) : FNpcId();
		while (L.Money < 0)
		{
			FSimLocation* From = &L != Hall && Hall->Money > 0 ? Hall : nullptr;
			if (!From) { for (FSimLocation& X : World.Locations) { if (X.Money > 0 && (!From || X.Money > From->Money)) { From = &X; } } }
			if (!From) { return; }                                    // plus un denier au village
			const int64 Part = FMath::Min(-L.Money, FMath::Min<int64>(From->Money, MAX_int32 / 2));
			const FNpcId Creditor = From == Hall ? FNpcId() : DebSigner(World, *From);
			PayMoney(*From, L, Part);
			// Sans signataire (maison vide), ou deja trois dettes : le contrat est perdu, l'argent non.
			if (!AddDebt(World, Signer, Creditor, (int32)Part, (int32)Part, EDebtUnit::Deniers, Due)) { World.DebtStats.Written += Part; }
		}
	}
}

void DebtVillageDay(FSimWorld& World, const FSimDate& Date)
{
	if (!DebtsOn(World)) { return; }
	TRACE_CPUPROFILER_EVENT_SCOPE(Sim_Debts);
	const int32 Today = DebToday(World);
	// 1) On rend d'avance ce que l'on a de trop : chacun son jour de la semaine.
	for (int32 i = World.Debts.Num() - 1; i >= 0; --i)
	{
		const FSimDebt Was = World.Debts[i];
		if ((Was.Debtor.Value + (uint32)Today) % 7 != 0 || Was.Unit == (uint8)EDebtUnit::WorkDays) { continue; }
		if (DebPay(World, i, false)) { DebClose(World, i, Was, EDebtOutcome::Repaid); }
	}
	// 2) Le jour dit. Une copie : une issue peut ajouter ou retirer des lignes.
	TArray<FSimDebt> Due;
	for (const FSimDebt& D : World.Debts) { if (D.DueDay <= Today) { Due.Add(D); } }
	for (const FSimDebt& D : Due) { DebDue(World, D.Debtor, D.Creditor, D.StartDay, D.Unit); }
	// 3) Emprunter pour manger. Une fois par semaine et par maison.
	const int64 Batch = World.Economy.CookBatchKg * DebGrainPrice(World);
	for (int32 i = 0; i < World.Locations.Num(); ++i)
	{
		const FSimLocation& L = World.Locations[i];
		if (L.Kind != ELocationKind::House || L.Mouths == 0 || (L.Id.Value + (uint32)Today) % 7 != 0) { continue; }
		// Les habits en loques et la bourse vide : il emprunte a un voisin. Une dette de ce genre a la fois.
		if (const FSimHomeNeeds* N = CraftOn(World) ? FindHomeNeeds(World, L.Id) : nullptr; N && N->Lack != 0)
		{
			int64 Price = 0;
			for (int32 k = 0; k < 2; ++k) { if (N->Lack & (1 << k)) { Price = GoingPrice(World, World.Eco.LackGood[k]) * 5 / 4; break; } }
			const int64 Miss = Price - L.Money;
			const FNpcId Head = HouseholdHead(World, L.Id);
			const bool bOwes = DebtsOf(World, Head).ContainsByPredicate([](const FSimDebt& D) { return D.Creditor.IsValid(); });
			if (Miss > 0 && Miss <= (int64)World.Market.Debt.GoodsMaxDays * World.Economy.TownWagePerDay * World.MarketLevel / DebOne && !bOwes) { DebAsk(World, L.Id, Miss); continue; }
		}
		if (L.Money >= Batch) { continue; }
		if (CountHomeFood(World, L).DaysLeft >= World.Market.Debt.NeedDays || CreditLeft(World, L, L.Mouths) >= Batch) { continue; }
		DebAsk(World, L.Id);
	}
}

bool ValidateDebts(const FSimWorld& World, FString& OutError)
{
	const int32 Max = World.Market.Debt.MaxPerPerson;
	for (int32 i = 0; i < World.Debts.Num(); ++i)
	{
		const FSimDebt& D = World.Debts[i];
		const FNpcRecord* R = World.FindNpc(D.Debtor);
		if (i > 0 && World.Debts[i - 1].Debtor.Value > D.Debtor.Value) { OutError = TEXT("Dettes mal triees"); return false; }
		if (!R || D.Amount <= 0 || D.Unit >= (uint8)EDebtUnit::Count || D.State >= (uint8)EDebtState::Count) { OutError = FString::Printf(TEXT("Dette de %u invalide"), D.Debtor.Value); return false; }
		if (R->GetAgeYears(World.Now) < World.Market.Debt.MinAge) { OutError = FString::Printf(TEXT("%u a une dette avant l'age"), D.Debtor.Value); return false; }
		if (i >= Max && World.Debts[i - Max].Debtor == D.Debtor) { OutError = FString::Printf(TEXT("%u a trop de dettes"), D.Debtor.Value); return false; }
	}
	if (!DebtsOn(World)) { return true; }
	for (const FSimLocation& L : World.Locations)
	{
		if (L.Money < 0) { OutError = FString::Printf(TEXT("La bourse du lieu %u est a %lld"), L.Id.Value, L.Money); return false; }
	}
	return true;
}

FString DescribeDebts(const FSimWorld& World)
{
	if (!DebtsOn(World)) { return TEXT("Dettes : coupees"); }
	int64 Domain = 0, Between = 0;
	TSet<uint32> Homes;
	int32 Roofs = 0;
	for (const FSimDebt& D : World.Debts)
	{
		(D.Creditor.IsValid() ? Between : Domain) += DebInDeniers(World, D);
		if (const FNpcRecord* R = World.FindNpc(D.Debtor)) { Homes.Add(R->State.Home.Value); }
	}
	for (const FSimLocation& L : World.Locations) { Roofs += L.Kind == ELocationKind::House && L.Mouths > 0 ? 1 : 0; }
	const FDebtStats& S = World.DebtStats;
	FString Text = FString::Printf(TEXT("Dettes : %d contrats, %d foyers sur %d (%d pour mille) ; au seigneur %lld, entre voisins %lld deniers\n"),
		World.Debts.Num(), Homes.Num(), Roofs, Homes.Num() * 1000 / FMath::Max(1, Roofs), Domain, Between);
	Text += FString::Printf(TEXT("Prets : %lld du seigneur (%lld deniers) ; %lld entre voisins (%lld deniers, %lld kg, gain cache %lld), %lld demandes, %lld refus, %lld garants, usure racontee %lld\nIssues :"),
		S.DomainLoans, S.DomainLent, S.PrivateLoans, S.PrivateLent, S.GrainLent, S.HiddenGain, S.Asked, S.Refused, S.WithGuarantor, S.UsuryTold);
	for (int32 k = 0; k < (int32)EDebtOutcome::Count; ++k) { Text += FString::Printf(TEXT(" %s %lld ;"), DebOutcomeName((EDebtOutcome)k), S.Outcomes[k]); }
	Text += FString::Printf(TEXT(" rendu %lld, saisi %lld, perdu %lld"), S.PaidBack, S.Seized, S.Written);
	for (const FSimDebtStory& X : S.Log)
	{
		Text += FString::Printf(TEXT("\nHistoire dette : %u doit %d %s a %u depuis le jour %d (recu : %d) ; jour %d, %s apres %d delais"),
			X.Debtor.Value, X.Amount, DebUnitName(X.Unit), X.Creditor.Value, X.StartDay, X.Received, X.Day, DebOutcomeName(X.Outcome), X.Delays);
	}
	return Text;
}

FString FormatDebtSheet(const FSimWorld& World, FNpcId Id)
{
	FString Text;
	for (const FSimDebt& D : World.Debts)
	{
		if (D.Debtor != Id && D.Creditor != Id) { continue; }
		const bool bOwes = D.Debtor == Id;
		const FNpcId Other = bOwes ? D.Creditor : D.Debtor;
		const FString Who = Other.IsValid() ? FString::Printf(TEXT("%u"), Other.Value) : FString(TEXT("son seigneur"));
		Text += FString::Printf(TEXT("%s : %d %s %s %s, jour dit %d%s [verite : recu %d]\n"), bOwes ? TEXT("Dette") : TEXT("Creance"), D.Amount, DebUnitName(D.Unit), bOwes ? TEXT("a") : TEXT("de"),
			*Who, D.DueDay, D.PledgeQuantity > 0 ? TEXT(", avec un gage") : TEXT(""), D.Received);
	}
	return Text;
}

FArchive& operator<<(FArchive& Ar, FSimDebt& D)
{
	return Ar << D.Creditor << D.Debtor << D.Guarantor << D.Amount << D.Received << D.DueDay << D.StartDay << D.PledgeQuantity << D.Unit << D.State;
}
FArchive& operator<<(FArchive& Ar, FSimPledge& P) { return Ar << P.Debtor << P.Creditor << P.StartDay << P.Good; }
