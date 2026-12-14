#include "TownLife/TownSchedule.h"

using namespace SettlementHash;

const TCHAR* ActivityName(ETownActivity Activity)
{
	switch (Activity)
	{
	case ETownActivity::Home:   return TEXT("chez lui");
	case ETownActivity::Work:   return TEXT("au travail");
	case ETownActivity::Tavern: return TEXT("a la taverne");
	case ETownActivity::Church: return TEXT("a l'eglise");
	case ETownActivity::Play:   return TEXT("joue dehors");
	default:                    return TEXT("?");
	}
}

namespace
{
	constexpr int32 H(int32 Hours, int32 Minutes = 0) { return Hours * 3600 + Minutes * 60; }

	// Tirages d'une journee : tous derives de (graine de l'habitant, jour, numero du tirage). Jamais deux fois le meme
	// numero dans une journee, sinon deux decisions seraient liees.
	struct FDayDice
	{
		uint32 Seed = 0;
		uint32 Day = 0;
		float Chance(uint32 K) const { return ToFloat01(Hash3(Seed, Day, K)); }
		// Ecart de -Range a +Range minutes, en secondes.
		int32 Jitter(uint32 K, int32 RangeMinutes) const
		{
			return ((int32)(Hash3(Seed, Day, K) % (uint32)(2 * RangeMinutes + 1)) - RangeMinutes) * 60;
		}
	};

	// Construit une journee arret par arret. Go(lieu, arrivee voulue, depart voulu) : on quitte l'arret precedent a
	// l'heure de depart qu'il avait prevue, ou plus tard s'il faut attendre pour arriver a l'heure voulue (jamais
	// avant d'y etre reste MinStaySeconds). Le premier arret n'a pas d'heure de depart prevue (End = 0) : on en part
	// juste a temps. Un arret qui ne tiendrait plus avant minuit est abandonne : on reste ou l'on est.
	struct FDayBuilder
	{
		const FTownPopulation& Pop;
		FTownDay& Day;

		void Start(int32 Place, ETownActivity Activity)
		{
			Day.Stops.Reset();
			Day.Stops.Add({ Place, 0, 0, Activity });
		}

		void Go(int32 Place, ETownActivity Activity, int32 Arrive, int32 Leave)
		{
			if (Place == INDEX_NONE) return;
			FTownStop& Prev = Day.Stops.Last();
			if (Place == Prev.Place && Activity == Prev.Activity) return;   // deja la, a faire la meme chose
			const int32 Travel = TownSchedule::TravelSeconds(Pop, Prev.Place, Place);
			const int32 Depart = FMath::Max3(Prev.Start + TownTime::MinStaySeconds, Prev.End, Arrive - Travel);
			const int32 StartAt = Depart + Travel;
			if (StartAt > TownTime::Day - TownTime::MinStaySeconds) return;
			const int32 EndAt = FMath::Clamp(Leave, StartAt + TownTime::MinStaySeconds, TownTime::Day);
			Prev.End = Depart;
			Day.Stops.Add({ Place, StartAt, EndAt, Activity });
		}

		// Le dernier arret dure jusqu'a minuit : la journee suivante commence la.
		void Finish()
		{
			Day.Stops.Last().End = TownTime::Day;
		}
	};
}

int32 TownSchedule::TravelSeconds(const FTownPopulation& Pop, int32 FromPlace, int32 ToPlace)
{
	if (FromPlace == ToPlace || !Pop.Places.IsValidIndex(FromPlace) || !Pop.Places.IsValidIndex(ToPlace)) return 0;
	const FIntVector& A = Pop.Places[FromPlace].SpotVox;
	const FIntVector& B = Pop.Places[ToPlace].SpotVox;
	const double DX = (double)A.X - B.X, DY = (double)A.Y - B.Y;
	const double Meters = FMath::Sqrt(DX * DX + DY * DY) / FMath::Max(Pop.VoxPerM, 1);
	if (Meters < 1.0) return 0;   // deux lieux sur la meme cellule : aucun trajet
	return FMath::Max(30, FMath::RoundToInt(Meters * TownTime::StreetDetour / TownTime::WalkSpeedMps));
}

void TownSchedule::BuildDay(const FTownPopulation& Pop, int32 Resident, int64 DayIndex, FTownDay& Out)
{
	Out.Stops.Reset();
	if (!Pop.Residents.IsValidIndex(Resident)) return;
	const FTownResident& R = Pop.Residents[Resident];
	const FDayDice Dice{ R.Seed, (uint32)DayIndex };
	const bool bSunday = (((DayIndex % 7) + 7) % 7) == 6;
	const bool bFriday = (((DayIndex % 7) + 7) % 7) == 4;   // veille de marche : plus de monde a la taverne
	FDayBuilder B{ Pop, Out };

	switch (R.Trade)
	{
	case ETownTrade::Child:
	{
		B.Start(R.Home, ETownActivity::Home);
		if (bSunday && Dice.Chance(1) < 0.8f) B.Go(R.Church, ETownActivity::Church, H(9), H(10, 30));
		// En semaine, un enfant sur trois aide a la maison le matin ; l'apres-midi, presque tous sortent.
		if (!bSunday && Dice.Chance(5) < 0.65f)
		{
			B.Go(R.Play, ETownActivity::Play, H(8) + Dice.Jitter(2, 40), H(12));
			B.Go(R.Home, ETownActivity::Home, H(12, 10), H(13, 30) + Dice.Jitter(3, 20));
		}
		if (Dice.Chance(6) < 0.85f) B.Go(R.Play, ETownActivity::Play, H(14), H(18, 30) + Dice.Jitter(4, 45));
		B.Go(R.Home, ETownActivity::Home, 0, TownTime::Day);
		break;
	}
	case ETownTrade::Guard:
	{
		if (R.bNightShift)
		{
			// De nuit : a son poste de 18 h a 6 h. La journee commence et finit donc au poste.
			B.Start(R.Work, ETownActivity::Work);
			B.Go(R.Home, ETownActivity::Home, H(6, 15), H(17, 30));
			B.Go(R.Work, ETownActivity::Work, H(18), TownTime::Day);
		}
		else
		{
			B.Start(R.Home, ETownActivity::Home);
			B.Go(R.Work, ETownActivity::Work, H(6), H(18));
			if (Dice.Chance(5) < 0.3f) B.Go(R.Tavern, ETownActivity::Tavern, H(18, 30), H(21) + Dice.Jitter(6, 45));
			B.Go(R.Home, ETownActivity::Home, 0, TownTime::Day);
		}
		break;
	}
	case ETownTrade::Innkeeper:
	case ETownTrade::Miller:
	case ETownTrade::Priest:
	{
		// Ils vivent la ou ils travaillent : on ne les voit dehors que pour la messe du dimanche (aubergiste, meunier).
		const int32 WorkFrom = (R.Trade == ETownTrade::Innkeeper) ? H(9) : H(6);
		const int32 WorkTo = (R.Trade == ETownTrade::Innkeeper) ? H(23, 45) : (R.Trade == ETownTrade::Priest ? H(21) : H(19));
		B.Start(R.Home, ETownActivity::Home);
		if (bSunday && R.Trade != ETownTrade::Priest && Dice.Chance(1) < 0.7f) B.Go(R.Church, ETownActivity::Church, H(9), H(10, 30));
		B.Go(R.Work, ETownActivity::Work, FMath::Max(WorkFrom, bSunday ? H(10, 45) : 0), WorkTo);
		B.Go(R.Home, ETownActivity::Home, WorkTo, TownTime::Day);
		break;
	}
	default:   // paysan, artisan, marchand
	{
		B.Start(R.Home, ETownActivity::Home);
		if (bSunday)
		{
			if (Dice.Chance(1) < 0.8f) B.Go(R.Church, ETownActivity::Church, H(9), H(10, 30));
			B.Go(R.Home, ETownActivity::Home, 0, H(14) + Dice.Jitter(7, 60));
			if (Dice.Chance(8) < 0.45f) B.Go(R.Tavern, ETownActivity::Tavern, H(15) + Dice.Jitter(9, 60), H(19) + Dice.Jitter(10, 60));
			B.Go(R.Home, ETownActivity::Home, 0, TownTime::Day);   // arrivee 0 : des que l'arret precedent est fini
			break;
		}
		int32 WorkFrom = H(7), WorkTo = H(18);
		switch (R.Trade)
		{
		case ETownTrade::Peasant:  WorkFrom = H(6);     WorkTo = H(19);     break;   // aux champs du lever au coucher
		case ETownTrade::Merchant: WorkFrom = H(7, 30); WorkTo = H(17, 30); break;   // le marche ferme avant le soir
		default: break;
		}
		WorkFrom += Dice.Jitter(11, 30);
		WorkTo += Dice.Jitter(12, 45);
		// Dejeuner chez soi si le travail est a moins de 8 minutes, une fois sur deux ; sinon on mange sur place.
		const int32 Commute = TownSchedule::TravelSeconds(Pop, R.Home, R.Work);
		if (R.Work != R.Home && Commute <= 8 * 60 && Dice.Chance(13) < 0.5f)
		{
			B.Go(R.Work, ETownActivity::Work, WorkFrom, H(12) + Dice.Jitter(14, 15));
			B.Go(R.Home, ETownActivity::Home, H(12, 15), H(13, 15));
			B.Go(R.Work, ETownActivity::Work, H(13, 30), WorkTo);
		}
		else
		{
			B.Go(R.Work, ETownActivity::Work, WorkFrom, WorkTo);
		}
		// Le soir, la taverne : une fois sur quatre (paysans : une sur six), plus la veille du marche.
		const float TavernChance = (R.Trade == ETownTrade::Peasant ? 0.17f : 0.25f) + (bFriday ? 0.2f : 0.f);
		if (Dice.Chance(15) < TavernChance)
		{
			B.Go(R.Tavern, ETownActivity::Tavern, WorkTo + H(0, 20), H(21, 30) + Dice.Jitter(16, 75));
		}
		B.Go(R.Home, ETownActivity::Home, 0, TownTime::Day);   // arrivee 0 : des que l'arret precedent est fini
		break;
	}
	}
	B.Finish();
}

FTownWhere TownSchedule::WhereAt(const FTownPopulation& Pop, int32 Resident, double GameSeconds)
{
	FTownWhere W;
	const int64 DayIndex = (int64)FMath::FloorToDouble(GameSeconds / TownTime::Day);
	const double DayStart = (double)DayIndex * TownTime::Day;
	const double T = GameSeconds - DayStart;
	FTownDay Day;
	BuildDay(Pop, Resident, DayIndex, Day);
	if (Day.Stops.Num() == 0) return W;
	for (int32 k = 0; k < Day.Stops.Num(); ++k)
	{
		const FTownStop& S = Day.Stops[k];
		if (T < S.Start)
		{
			// Avant l'arrivee a cet arret : en chemin depuis le precedent (k > 0 : le premier commence a 0).
			const FTownStop& P = Day.Stops[k - 1];
			W.Activity = S.Activity;
			W.Place = S.Place;
			W.FromPlace = P.Place;
			W.bTraveling = true;
			W.TripStart = DayStart + P.End;
			W.TripEnd = DayStart + S.Start;
			return W;
		}
		if (T < S.End || k == Day.Stops.Num() - 1)
		{
			W.Activity = S.Activity;
			W.Place = S.Place;
			return W;
		}
	}
	return W;
}

FString TownSchedule::FormatClock(int32 SecondsOfDay)
{
	const int32 S = FMath::Clamp(SecondsOfDay, 0, TownTime::Day);
	return FString::Printf(TEXT("%02d:%02d"), S / 3600, (S / 60) % 60);
}
