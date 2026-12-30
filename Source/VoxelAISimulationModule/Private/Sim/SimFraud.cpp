#include "Sim/SimFraud.h"
#include "Sim/SimWorld.h"
#include "Sim/SimConflict.h"
#include "Sim/SimJustice.h"
#include "Sim/SimCrimeTruth.h"          // permis : ce fichier EXECUTE l'acte. La victime, elle, n'en sait rien
#include "Sim/SimDailyLife.h"
#include "Random/SimSeed.h"
#include "Algo/BinarySearch.h"

// Phase 10B : tromper sur le poids et la qualite. Noms prefixes "Frd".
namespace
{
	constexpr int32 FrdOne = 1000;
	int32 FrdToday(const FSimWorld& World) { return (int32)(World.Now / SimTime::Day); }
	int64 FrdWage(const FSimWorld& World) { return FMath::Max<int64>(1, (int64)World.Economy.TownWagePerDay * World.MarketLevel / FrdOne); }
	int32 FrdDraw(const FSimWorld& World, uint64 Use, uint64 A, uint64 B)
	{
		const uint64 Key = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::Debt), 700 + Use);
		FSimRandom Rng(SimSeed::Combine(SimSeed::Combine(Key, A), B));
		return (int32)Rng.RangeInt(0, FrdOne - 1);
	}
	uint64 FrdKey(FLocationId Place, FGoodIndex Good) { return ((uint64)Place.Value << 32) | (uint32)Good.Value; }

	// Il se croit trompe. Vrai ou faux, la suite est la meme.
	void FrdAccuse(FSimWorld& World, FNpcId Victim, FNpcId Suspect, FLocationId Place, int32 Value, int32 Certainty, EFraudMeans Means)
	{
		const FFraudRules& Rules = World.Market.Fraud;
		const int32 Today = FrdToday(World);
		MergeOpinion(World, Victim, Suspect, EOpinionReason::CheatedMe, Rules.Opinion, 45, 5 * SimTime::Year);
		if (ConflictOn(World)) { AddGrievance(World, Victim, Suspect, EGrievanceCause::Cheated, Rules.Grievance); }
		WitnessFact(World, Victim, EFactType::Cheated, Suspect, Victim.Value, Certainty);
		const FSimLocation* L = FindLocation(World, Place);
		if (!L || Complain(World, EFactType::Cheated, Victim, Victim, Place, FIntPoint(L->PositionMeters.X, L->PositionMeters.Y), Today, Value, false, Rules.Complain) == 0) { return; }
		++World.MarketStats.Fraud.Cases;
		if (Means == EFraudMeans::BadAsGood) { return; }
		// Le prevot verifie la balance. C'est un objet : s'il est faux, il l'est encore quelques semaines apres.
		const FNpcId Provost = FindOffice(World, EOffice::Provost);
		if (!Provost.IsValid() || Provost == Suspect) { return; }
		for (const FSimCrime& C : FCrimeTruth::Rows(World))
		{
			if (C.Kind != (uint8)ECrimeKind::Fraud || C.Author != Suspect || Today - C.Minute / (24 * 60) > Rules.ScaleDays || FrdDraw(World, 4, Suspect.Value, (uint64)Today) >= Rules.ScalePerMille) { continue; }
			WitnessFact(World, Provost, EFactType::Cheated, Suspect, Victim.Value, 1000);
			World.Cases.Last().ToAsk.Insert(Provost, 0);
			++World.MarketStats.Fraud.Scales;
			break;
		}
	}
}

int32 FraudPull(const FFraudRules& Rules, int64 Gain, int64 Wage, int32 MoneyValue, int32 Virtue, int32 Fear, int32 SeenPerMille, int32 Honesty, int32 Opinion)
{
	const int64 Attraction = FMath::Min<int64>(Rules.GainMax, Gain * Rules.GainWeight / FMath::Max<int64>(1, Wage)) * MoneyValue / 50;
	const int64 Morale = (int64)Rules.Gravity * Virtue / 200;
	// Ce qu'il risque : la peine, et la honte devant tout le marche.
	const int64 Risk = (int64)(Fear + 300) * SeenPerMille / FrdOne;
	return (int32)(Attraction - Morale - Risk - FMath::Max(0, Rules.Honest + Honesty + Opinion));
}

int32 FraudSeen(const FSimWorld& World, const FNpcRecord& Buyer, FGoodIndex Good, EFraudMeans Means)
{
	const FFraudRules& Rules = World.Market.Fraud;
	int32 Seen = Rules.SeePerMille + FMath::Min(140, 3 * FMath::Max(0, Buyer.GetAgeYears(World.Now) - 16));   // l'age apprend
	const FSimJobDef* Job = FindJob(World, Buyer.State.Job);
	if (Job && Job->CatalogJobIndex.IsValid() && World.Catalog.IsValid())
	{
		for (const FRecipeIndex RI : World.Catalog->Job(Job->CatalogJobIndex).Recipes)
		{
			const FSimRecipeDef& R = World.Catalog->Recipe(RI);
			if (R.Outputs.ContainsByPredicate([Good](const FSimQuantity& Q) { return Q.Good == Good; })) { return Rules.SeeExpert; }
			if (R.Inputs.ContainsByPredicate([Good](const FSimQuantity& Q) { return Q.Good == Good; })) { Seen = FMath::Max(Seen, Rules.SeeUser); }
			for (const FSimToolNeed& T : R.Tools) { if (World.Catalog->Good(Good).ToolMask & (uint64(1) << T.TagBit)) { Seen = FMath::Max(Seen, Rules.SeeUser); } }
		}
	}
	if (Job && Job->bWorksLand && World.Eco.CropOf(Good) != ECrop::None) { Seen = FMath::Max(Seen, Means == EFraudMeans::Wet ? 600 : Rules.SeeUser); }   // du grain, il en a dans les mains depuis toujours
	return FMath::Min(FrdOne, Seen);
}

FFraudTry TryFraud(FSimWorld& World, FNpcId SellerId, FNpcId BuyerId, FLocationId Place, FGoodIndex Good, int32 Quantity, int64 Unit, int64 FullUnit, int64 Purse)
{
	FFraudTry Out;
	const FFraudRules& Rules = World.Market.Fraud;
	const FNpcRecord* S = Rules.bEnabled ? World.FindNpc(SellerId) : nullptr;
	const FNpcRecord* B = World.FindNpc(BuyerId);
	if (!S || !B || S == B || !IsSimulatedNpc(*S) || !IsSimulatedNpc(*B) || S->State.Home == B->State.Home || S->GetAgeYears(World.Now) < 16) { return Out; }
	const FSimGoodDef& Def = World.Catalog->Good(Good);
	const int64 Wage = FrdWage(World);
	const uint64 Key = ((uint64)SellerId.Value << 32) | BuyerId.Value;
	const uint64 When = SimSeed::Combine((uint64)(World.Now / (SimTime::Day / 1440)), (uint64)Good.Value);

	// Un objet mal fait, au prix d'un ordinaire. Sinon le poids, pour ce qui se pese.
	EFraudMeans Means = EFraudMeans::Weight;
	int64 Gain = 0;
	if (FullUnit > Unit && Quantity * FullUnit <= Purse) { Means = EFraudMeans::BadAsGood; Gain = Quantity * (FullUnit - Unit); }
	else if (Quantity >= Rules.BulkFrom && Def.WeightG > 0 && Def.WeightG <= 1000)
	{
		Means = World.Eco.CropOf(Good) != ECrop::None && FrdDraw(World, 0, Key, When) < 500 ? EFraudMeans::Wet : EFraudMeans::Weight;
		const int32 Share = Rules.WeightMin + FrdDraw(World, 1, Key, When) * (Rules.WeightMax - Rules.WeightMin) / FrdOne;
		Out.Short = Quantity * Share / FrdOne;
		Gain = Out.Short * Unit;
	}
	const int32 Short = Out.Short;
	Out.Short = 0;
	if (Gain * 20 < Wage) { return Out; }                        // pour si peu, personne n'y songe
	++World.MarketStats.Fraud.Weighed;
	const int32 Seen = FraudSeen(World, *B, Good, Means);
	const int32 Opinion = GetOpinion(World, SellerId, BuyerId, World.Now);
	const int32 Virtue = ValueAt(World, *S, ESimValue::Honour) + ValueAt(World, *S, ESimValue::Faith);
	if (FraudPull(Rules, Gain, Wage, ValueAt(World, *S, ESimValue::Money), Virtue, BelievedPunishment(World, *S, World.Conflict.FearOfPunishment), Seen, PersonalityAt(World, *S, EPersonalityAxis::Honesty), Opinion) <= 0) { return Out; }

	FFraudStats& Stats = World.MarketStats.Fraud;
	++Stats.Done[(int32)Means];
	const int32 Value = (int32)FMath::Min<int64>(Gain, MAX_int32);
	FSimCrime C;
	C.Author = SellerId;
	C.Victim = BuyerId;
	C.Where = Place;
	C.Amount = Value;
	C.Good = Def.Id;
	C.Kind = (uint8)ECrimeKind::Fraud;
	FCrimeTruth::Record(World, C);
	const bool bCaught = FrdDraw(World, 2, Key, When) < Seen;
	if (Stats.Story.IsEmpty() && Gain > Wage / 2)
	{
		Stats.Story = FString::Printf(TEXT("%u vend %d %s a %u et le trompe (%s) pour %d deniers. %s"), SellerId.Value, Quantity, *Def.Id.ToString(), BuyerId.Value,
			Means == EFraudMeans::Weight ? TEXT("balance faussee") : Means == EFraudMeans::Wet ? TEXT("grain mouille") : TEXT("mauvais objet dit bon"), Value, bCaught ? TEXT("L'acheteur le voit aussitot.") : TEXT("L'acheteur ne voit rien."));
	}
	if (bCaught)
	{
		++Stats.Caught;
		Out.bCaught = true;
		FrdAccuse(World, BuyerId, SellerId, Place, Value, 1000, Means);
		return Out;
	}
	Stats.Money += Gain;
	Out.Short = Means == EFraudMeans::BadAsGood ? 0 : Short;
	Out.Unit = Means == EFraudMeans::BadAsGood ? FullUnit : Unit;
	FSimFault& F = World.Faults.AddDefaulted_GetRef();
	F.Place = Place;
	F.Day = FrdToday(World);
	F.Value = Value;
	F.Good = Good;
	F.Means = (uint8)Means;
	return Out;
}

void NoteBought(FSimWorld& World, FLocationId Place, FGoodIndex Good, FNpcId Seller)
{
	const uint64 Key = FrdKey(Place, Good);
	int32 At = Algo::LowerBoundBy(World.Bought, Key, [](const FSimBought& B) { return FrdKey(B.Place, B.Good); });
	if (!World.Bought.IsValidIndex(At) || FrdKey(World.Bought[At].Place, World.Bought[At].Good) != Key)
	{
		World.Bought.InsertDefaulted(At);
		World.Bought[At].Place = Place;
		World.Bought[At].Good = Good;
	}
	World.Bought[At].Seller = Seller;
	World.Bought[At].Day = FrdToday(World);
}

void FraudVillageDay(FSimWorld& World)
{
	const FFraudRules& Rules = World.Market.Fraud;
	const int32 Today = FrdToday(World);
	if (Today % 7 == 0) { World.Bought.RemoveAll([&](const FSimBought& B) { return Today - B.Day > Rules.FaultDays; }); }
	for (int32 i = 0; i < World.Faults.Num(); ++i)
	{
		const FSimFault F = World.Faults[i];
		const FNpcRecord* Head = World.FindNpc(HouseholdHead(World, F.Place));
		const FSimLocation* L = FindLocation(World, F.Place);
		if (L && L->Kind == ELocationKind::Workplace)            // l'atelier : le premier qui y travaille
		{
			Head = nullptr;
			for (const FNpcRecord& R : World.Population) { if (IsSimulatedNpc(R) && FindWorkplaceOf(World, R) == F.Place) { Head = &R; break; } }
		}
		if (Today - F.Day > Rules.FaultDays || !Head || !IsSimulatedNpc(*Head)) { ++World.MarketStats.Fraud.Never; World.Faults.RemoveAt(i--); continue; }
		if (Today - F.Day < 2) { continue; }
		const int32 Chance = Rules.LaterPerMille + Rules.LaterPerMille * FraudSeen(World, *Head, F.Good, (EFraudMeans)F.Means) / FrdOne;
		if (FrdDraw(World, 3, FrdKey(F.Place, F.Good), SimSeed::Combine((uint64)Today, (uint64)F.Day)) >= Chance) { continue; }
		// Il s'en apercoit. A qui en a-t-il achete en dernier ?
		const int32 At = Algo::BinarySearchBy(World.Bought, FrdKey(F.Place, F.Good), [](const FSimBought& B) { return FrdKey(B.Place, B.Good); });
		const FNpcId Suspect = At != INDEX_NONE ? World.Bought[At].Seller : FNpcId();
		const FNpcId Victim = Head->Identity.Id;
		World.Faults.RemoveAt(i--);
		const FNpcRecord* S = World.FindNpc(Suspect);
		++World.MarketStats.Fraud.Later;
		if (!S || !IsSimulatedNpc(*S) || S->State.Home == Head->State.Home) { continue; }
		// Pour le releve seulement : avait-il raison ? Lui n'en saura rien.
		const bool bRight = FCrimeTruth::Rows(World).ContainsByPredicate([&](const FSimCrime& C) { return C.Kind == (uint8)ECrimeKind::Fraud && C.Author == Suspect && C.Where == F.Place && C.Minute / (24 * 60) == F.Day; });
		++(bRight ? World.MarketStats.Fraud.Right : World.MarketStats.Fraud.Wrong);
		FrdAccuse(World, Victim, Suspect, F.Place, F.Value, 600, (EFraudMeans)F.Means);
	}
}

FString DescribeFraud(const FSimWorld& World)
{
	const FFraudStats& S = World.MarketStats.Fraud;
	return FString::Printf(TEXT("Tromperies : %lld occasions pesees, %lld poids fausses, %lld grains mouilles, %lld mauvais objets dits bons ; %lld vues aussitot, %lld decouvertes plus tard (%lld fois le bon coupable, %lld fois un innocent), %lld jamais ; %lld plaintes, %lld balances saisies ; %lld deniers gagnes. %s"),
		(long long)S.Weighed, (long long)S.Done[0], (long long)S.Done[1], (long long)S.Done[2], (long long)S.Caught, (long long)S.Later, (long long)S.Right, (long long)S.Wrong, (long long)S.Never, (long long)S.Cases, (long long)S.Scales, (long long)S.Money, *S.Story);
}
