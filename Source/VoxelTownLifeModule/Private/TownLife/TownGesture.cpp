#include "TownLife/TownGesture.h"

#include "Settlement/FSettlementPlan.h"

using namespace SettlementHash;

namespace
{
	// 0..1, different a chaque etape N du meme habitant.
	float Roll(uint32 Seed, int64 N, uint32 K) { return ToFloat01(Hash3(Seed, (uint32)N, 0x6E57u + K)); }

	// Etape en cours d'un geste qui se repete : son numero, et ou l'on en est (0..1).
	int64 Cycle(double T, double PeriodS, float& Out01)
	{
		const double U = T / PeriodS;
		const double N = FMath::FloorToDouble(U);
		Out01 = (float)(U - N);
		return (int64)N;
	}

	float Smooth(float A, float B, float X) { return FMath::SmoothStep(A, B, X); }
	// 0 -> 1 -> 0 : monte entre A et B, redescend entre C et D.
	float Pulse(float A, float B, float C, float D, float X) { return Smooth(A, B, X) * (1.f - Smooth(C, D, X)); }
	// Sinus d'un temps qui depasse le million de secondes : modulo un tour d'abord.
	float Wave01(double T, double Hz, float Phase) { return (float)FMath::Sin((FMath::Frac(T * Hz) + Phase) * UE_DOUBLE_TWO_PI); }

	void SetHand(FTownGesturePose& P, int32 Side, const FVector& Where, float Grip = 0.f)
	{
		P.Hand[Side] = Where;
		P.HandAlpha[Side] = 1.f;
		P.Grip[Side] = Grip;
	}
}

const TCHAR* TownGesture::Name(ETownGesture Gesture)
{
	switch (Gesture)
	{
	case ETownGesture::None:       return TEXT("aucun");
	case ETownGesture::Speak:      return TEXT("parle");
	case ETownGesture::Listen:     return TEXT("ecoute");
	case ETownGesture::Hoe:        return TEXT("beche");
	case ETownGesture::HoeCarry:   return TEXT("porte sa houe");
	case ETownGesture::Spear:      return TEXT("monte la garde");
	case ETownGesture::SpearReady: return TEXT("en alerte");
	case ETownGesture::Sell:       return TEXT("vend");
	case ETownGesture::Browse:     return TEXT("regarde l'etal");
	case ETownGesture::Pant:       return TEXT("souffle");
	case ETownGesture::Cower:      return TEXT("se protege");
	case ETownGesture::CoverHead:  return TEXT("s'abrite de la pluie");
	case ETownGesture::Wave:       return TEXT("salue");
	case ETownGesture::Sow:        return TEXT("seme");
	case ETownGesture::Weed:       return TEXT("sarcle");
	case ETownGesture::Reap:       return TEXT("moissonne");
	case ETownGesture::SheafCarry: return TEXT("rentre une gerbe");
	case ETownGesture::Eat:        return TEXT("mange");
	case ETownGesture::Craft:      return TEXT("travaille a l'etabli");
	case ETownGesture::Nurse:      return TEXT("soigne");
	case ETownGesture::Slump:      return TEXT("abattu");
	case ETownGesture::Pilloried:  return TEXT("au pilori");
	case ETownGesture::Preach:     return TEXT("parle a tous");
	case ETownGesture::PrayKi:     return TEXT("prie, le souffle lent");
	case ETownGesture::PrayMana:   return TEXT("prie, les mains ouvertes");
	case ETownGesture::PrayFruit:  return TEXT("prie, la main sur la poitrine");
	case ETownGesture::HandUp:     return TEXT("leve la main");
	case ETownGesture::Dance:      return TEXT("danse");
	case ETownGesture::Spar:       return TEXT("se mesure");
	case ETownGesture::Mourn:      return TEXT("se recueille");
	default:                       return TEXT("?");
	}
}

FTownGesturePose TownGesture::Sample(ETownGesture Gesture, double RealSeconds, uint32 Seed, bool bMug)
{
	FTownGesturePose P;
	const double T = RealSeconds + 60.0 * Roll(Seed, 0, 0u);   // chacun son horloge
	float X = 0.f;

	switch (Gesture)
	{
	case ETownGesture::Speak:
	{
		// Deux mains qui battent la mesure, jamais ensemble ; la tete appuie les mots.
		const float Big = 0.6f + 0.4f * Wave01(T, 0.23, 0.f);
		SetHand(P, 0, FVector(30.f + 8.f * Wave01(T, 0.71, 0.1f), 20.f + 9.f * Wave01(T, 0.47, 0.3f), 112.f + 12.f * Big * Wave01(T, 0.93, 0.f)));
		SetHand(P, 1, FVector(27.f + 7.f * Wave01(T, 0.63, 0.6f), -20.f - 8.f * Wave01(T, 0.53, 0.8f), 106.f + 10.f * Big * Wave01(T, 0.81, 0.4f)));
		P.HeadPitch = 5.f * Wave01(T, 1.1, 0.f);
		P.Twist = 6.f * Wave01(T, 0.31, 0.2f);
		P.Bend = 3.f;
		break;
	}
	case ETownGesture::Listen:
	{
		// Sa facon de se tenir, gardee une vingtaine de secondes ; il hoche la tete par moments.
		const int64 N = Cycle(T, 22.0, X);
		const float Way = Roll(Seed, N, 1u);
		if (Way < 0.35f)
		{
			SetHand(P, 0, FVector(22.f, -13.f, 116.f), 0.4f);   // bras croises
			SetHand(P, 1, FVector(26.f, 13.f, 110.f), 0.4f);
		}
		else if (Way < 0.6f)
		{
			SetHand(P, 0, FVector(6.f, 25.f, 97.f), 0.5f);      // mains sur les hanches
			SetHand(P, 1, FVector(6.f, -25.f, 97.f), 0.5f);
		}
		else if (Way < 0.75f)
		{
			SetHand(P, 0, FVector(20.f, 3.f, 147.f), 0.6f);     // la main au menton, l'autre bras la soutient
			SetHand(P, 1, FVector(22.f, 12.f, 112.f), 0.4f);
		}
		float Y = 0.f;
		const int64 M = Cycle(T, 4.5, Y);
		if (Roll(Seed, M, 2u) < 0.4f) P.HeadPitch = -9.f * FMath::Max(0.f, FMath::Sin(Y * 4.f * UE_TWO_PI)) * Pulse(0.f, 0.1f, 0.5f, 0.6f, Y);
		break;
	}
	case ETownGesture::Hoe:
	{
		// Six coups, puis il souffle, appuye sur le manche.
		float Y = 0.f;
		const double Stroke = 1.9 + 0.5 * Roll(Seed, 0, 3u);
		Cycle(T, Stroke * 8.0, Y);
		P.Prop = ETownProp::Hoe;
		if (Y > 0.75f)
		{
			SetHand(P, 0, FVector(34.f, 5.f, 119.f), 1.f);
			SetHand(P, 1, FVector(33.f, -4.f, 125.f), 0.8f);
			P.PropDir = FVector(0.06, 0.0, -1.0);
			P.Bend = 9.f;
			P.HeadPitch = 6.f;
			break;
		}
		X = FMath::Frac(Y * 8.f);
		const float Up = Pulse(0.f, 0.45f, 0.52f, 0.68f, X);   // monte lentement, tombe vite, tire la terre
		const float Pull = Pulse(0.68f, 0.9f, 0.95f, 1.f, X);
		P.Bend = FMath::Lerp(40.f, 10.f, Up) + 4.f * Pull;
		const float Angle = FMath::DegreesToRadians(FMath::Lerp(-50.f, 72.f, Up));
		P.PropDir = FVector(FMath::Cos(Angle), -0.12, FMath::Sin(Angle)).GetSafeNormal();
		const FVector Right = FMath::Lerp(FVector(26.f, 13.f, 99.f), FVector(27.f, 13.f, 113.f), Up) - FVector(8.f * Pull, 0.f, 0.f);
		SetHand(P, 0, Right, 1.f);
		SetHand(P, 1, Right + P.PropDir * 27.f, 1.f);
		P.HeadPitch = FMath::Lerp(-6.f, -14.f, Up);
		break;
	}
	case ETownGesture::HoeCarry:
		P.Prop = ETownProp::Hoe;
		SetHand(P, 0, FVector(24.f, 17.f, 122.f), 1.f);
		P.PropDir = FVector(-0.80, 0.04, 0.60).GetSafeNormal();
		break;

	case ETownGesture::Spear:
	{
		P.Prop = ETownProp::Spear;
		SetHand(P, 0, FVector(25.f, 25.f, 112.f), 1.f);
		P.PropDir = FVector(0.03, 0.03, 1.0).GetSafeNormal();
		// Il balaie la rue du regard.
		const int64 N = Cycle(T, 5.0, X);
		P.HeadYaw = FMath::Lerp(Roll(Seed, N - 1, 4u), Roll(Seed, N, 4u), Smooth(0.f, 0.15f, X)) * 90.f - 45.f;
		break;
	}
	case ETownGesture::SpearReady:
		P.Prop = ETownProp::Spear;
		P.PropDir = FVector(0.95, -0.24, 0.16).GetSafeNormal();
		SetHand(P, 0, FVector(10.f, 22.f, 102.f), 1.f);
		SetHand(P, 1, FVector(10.f, 22.f, 102.f) + P.PropDir * 35.f, 1.f);
		P.Twist = 22.f;
		P.Bend = 10.f;
		break;

	case ETownGesture::Sell:
	{
		const int64 N = Cycle(T, 5.0, X);
		const float Way = Roll(Seed, N, 5u);
		const float On = Pulse(0.f, 0.15f, 0.75f, 0.95f, X);
		if (Way < 0.3f)        // « approchez ! » : le bras leve
		{
			SetHand(P, 0, FVector(24.f, 30.f, 150.f + 8.f * Wave01(T, 1.4, 0.f)));
			P.HandAlpha[0] = On;
			P.HeadPitch = 8.f * On;
		}
		else if (Way < 0.7f)   // il montre sa marchandise
		{
			SetHand(P, 0, FVector(40.f, 30.f, 108.f + 4.f * Wave01(T, 0.6, 0.f)));
			SetHand(P, 1, FVector(40.f, -28.f, 106.f + 4.f * Wave01(T, 0.6, 0.4f)));
			P.HandAlpha[0] = P.HandAlpha[1] = On;
			P.Bend = 8.f * On;
		}
		else                   // il range devant lui
		{
			SetHand(P, 0, FVector(36.f + 6.f * Wave01(T, 0.8, 0.f), 12.f, 96.f));
			SetHand(P, 1, FVector(36.f, -12.f + 6.f * Wave01(T, 0.7, 0.3f), 96.f));
			P.Bend = 16.f;
			P.HeadPitch = -14.f;
		}
		break;
	}
	case ETownGesture::Browse:
	{
		const int64 N = Cycle(T, 4.5, X);
		const float Way = Roll(Seed, N, 6u);
		const float On = Pulse(0.f, 0.15f, 0.75f, 0.95f, X);
		P.HeadPitch = -16.f;
		if (Way < 0.3f)        // « celui-la »
		{
			SetHand(P, 0, FVector(50.f, 14.f, 112.f), 0.5f);
			P.HandAlpha[0] = On;
			P.Bend = 8.f * On;
		}
		else if (Way < 0.55f)  // il hesite
		{
			SetHand(P, 0, FVector(20.f, 3.f, 147.f), 0.6f);
			SetHand(P, 1, FVector(22.f, 12.f, 112.f), 0.4f);
		}
		else if (Way < 0.75f)  // il se penche pour voir
		{
			P.Bend = 24.f * On;
		}
		break;
	}
	case ETownGesture::Pant:
		P.Bend = 46.f + 3.f * Wave01(T, 0.9, 0.f);
		SetHand(P, 0, FVector(27.f, 13.f, 74.f), 0.3f);
		SetHand(P, 1, FVector(27.f, -13.f, 74.f), 0.3f);
		P.HeadPitch = 24.f;
		break;

	case ETownGesture::Eat:
	{
		const float Up = FMath::Clamp(1.6f * Wave01(T, 0.22, 0.f), 0.f, 1.f);   // une bouchee, puis il mache
		SetHand(P, 0, FMath::Lerp(FVector(40.f, 14.f, 104.f), FVector(17.f, 4.f, 150.f), Up), 0.6f);
		SetHand(P, 1, FVector(38.f, -16.f, 104.f), 0.3f);
		P.Bend = 9.f;
		P.HeadPitch = -8.f * (1.f - Up);
		break;
	}
	case ETownGesture::Craft:
		SetHand(P, 0, FVector(42.f + 9.f * Wave01(T, 0.9, 0.f), 12.f, 104.f + 6.f * Wave01(T, 1.8, 0.2f)), 0.8f);
		SetHand(P, 1, FVector(44.f, -14.f + 4.f * Wave01(T, 0.31, 0.5f), 102.f), 0.6f);
		P.Bend = 16.f;
		P.HeadPitch = -16.f;
		break;
	case ETownGesture::Nurse:
		SetHand(P, 0, FVector(48.f, 10.f + 6.f * Wave01(T, 0.27, 0.f), 88.f));
		SetHand(P, 1, FVector(46.f, -12.f, 86.f));
		P.Bend = 32.f;
		P.HeadPitch = -14.f;
		break;
	case ETownGesture::Slump:
		SetHand(P, 0, FVector(34.f, 9.f, 78.f), 0.3f);
		SetHand(P, 1, FVector(34.f, -9.f, 78.f), 0.3f);
		P.Bend = 26.f + 1.5f * Wave01(T, 0.24, 0.f);                            // il respire
		P.HeadPitch = -26.f;
		break;
	case ETownGesture::Pilloried:
		SetHand(P, 0, FVector(20.f, 38.f, 142.f), 0.7f);
		SetHand(P, 1, FVector(20.f, -38.f, 142.f), 0.7f);
		P.Bend = 14.f;
		P.HeadPitch = -24.f + 4.f * Wave01(T, 0.13, 0.f);
		break;

	case ETownGesture::Preach:
	{
		// Un bras monte sur les mots forts, puis redescend ; l'autre s'ouvre vers la foule.
		const int64 N = Cycle(T, 6.0, X);
		const float Up = Pulse(0.05f, 0.25f, 0.55f, 0.85f, X);
		const int32 Side = Roll(Seed, N, 9u) < 0.6f ? 0 : 1;
		const float Y = Side == 0 ? 1.f : -1.f;
		SetHand(P, Side, FMath::Lerp(FVector(30.f, 22.f * Y, 108.f), FVector(34.f, 30.f * Y, 176.f), Up));
		SetHand(P, 1 - Side, FVector(36.f + 5.f * Wave01(T, 0.4, 0.f), -34.f * Y, 112.f + 6.f * Wave01(T, 0.55, 0.3f)));
		P.HeadYaw = 32.f * Wave01(T, 0.09, 0.f);
		P.HeadPitch = 6.f * Up;
		P.Twist = 8.f * Wave01(T, 0.09, 0.f);
		break;
	}
	case ETownGesture::PrayKi:
	{
		const float Breath = Wave01(RealSeconds, 0.14, 0.f);              // tous respirent ensemble
		SetHand(P, 0, FVector(26.f + 3.f * Breath, 9.f, 104.f + 9.f * Breath), 0.2f);
		SetHand(P, 1, FVector(26.f + 3.f * Breath, -9.f, 104.f + 9.f * Breath), 0.2f);
		P.Bend = 2.f - 2.f * Breath;
		P.HeadPitch = -5.f;
		break;
	}
	case ETownGesture::PrayMana:
		SetHand(P, 0, FVector(36.f, 17.f, 122.f + 3.f * Wave01(T, 0.17, 0.f)));
		SetHand(P, 1, FVector(36.f, -17.f, 122.f + 3.f * Wave01(T, 0.17, 0.f)));
		P.HeadPitch = -14.f + 4.f * Wave01(T, 0.11, 0.2f);                // il lit
		P.HeadYaw = 5.f * Wave01(T, 0.2, 0.f);
		break;
	case ETownGesture::PrayFruit:
		SetHand(P, 0, FVector(17.f, -5.f, 131.f), 0.3f);
		P.HeadPitch = 7.f;
		P.HeadYaw = 10.f * Wave01(T, 0.05, 0.f);                          // l'horizon
		break;
	case ETownGesture::HandUp:
		SetHand(P, 0, FVector(12.f, 24.f + 2.f * Wave01(T, 0.3, 0.f), 200.f));
		P.HeadPitch = 5.f;
		break;
	case ETownGesture::Dance:
	{
		const float Beat = Wave01(RealSeconds, 1.0, 0.f);                 // une seule mesure pour tous
		SetHand(P, 0, FVector(18.f, 46.f, 132.f + 14.f * Beat));
		SetHand(P, 1, FVector(18.f, -46.f, 132.f - 14.f * Beat));
		P.Twist = 13.f * Beat;
		P.Bend = 4.f + 3.f * Wave01(RealSeconds, 2.0, 0.f);
		P.HeadPitch = 6.f;
		break;
	}
	case ETownGesture::Spar:
	{
		const int64 N = Cycle(T, 1.8, X);
		const float Hit = Roll(Seed, N, 10u) < 0.55f ? Pulse(0.1f, 0.22f, 0.26f, 0.45f, X) : 0.f;
		const int32 Side = Roll(Seed, N, 11u) < 0.5f ? 0 : 1;
		FVector Guard[2] = { FVector(30.f, 13.f, 138.f), FVector(36.f, -13.f, 134.f) };
		Guard[Side] = FMath::Lerp(Guard[Side], FVector(58.f, Side == 0 ? 5.f : -5.f, 142.f), Hit);
		SetHand(P, 0, Guard[0], 1.f);
		SetHand(P, 1, Guard[1], 1.f);
		P.Bend = 12.f + 4.f * Hit;
		P.Twist = (Side == 0 ? -16.f : 16.f) * Hit;
		break;
	}
	case ETownGesture::Mourn:
		SetHand(P, 0, FVector(23.f, 3.f, 96.f), 0.4f);
		SetHand(P, 1, FVector(24.f, -3.f, 94.f), 0.4f);
		P.Bend = 7.f;
		P.HeadPitch = -22.f + 2.f * Wave01(T, 0.12, 0.f);
		break;

	case ETownGesture::Cower:
		P.Bend = 48.f + 1.5f * Wave01(T, 3.1, 0.f);   // il tremble
		SetHand(P, 0, FVector(50.f, 9.f, 146.f), 0.4f);
		SetHand(P, 1, FVector(50.f, -9.f, 146.f), 0.4f);
		P.HeadPitch = -20.f;
		break;

	case ETownGesture::CoverHead:
	{
		const int32 Side = Roll(Seed, 0, 7u) < 0.5f ? 0 : 1;
		SetHand(P, Side, FVector(20.f, Side == 0 ? 6.f : -6.f, 181.f));
		P.Bend = 12.f;
		P.HeadPitch = -10.f;
		break;
	}
	case ETownGesture::Sow:
	{
		// La main gauche tient le sac ouvert sur la hanche ; la droite y puise, puis lance en eventail, un pas sur deux.
		Cycle(T, 1.7, X);
		const float Throw = Smooth(0.3f, 0.62f, X) * (1.f - Smooth(0.78f, 1.f, X));
		const float Wide = Smooth(0.3f, 0.7f, X) * (1.f - Smooth(0.78f, 1.f, X));
		SetHand(P, 1, FVector(17.f, -22.f, 101.f), 0.8f);
		SetHand(P, 0, FMath::Lerp(FVector(20.f, -14.f, 103.f), FVector(48.f, 8.f, 118.f), Throw) + FVector(-14.f * Wide, 34.f * Wide, 4.f * Wide), 1.f - 0.8f * Throw);
		P.Twist = -12.f + 26.f * Wide;
		P.Bend = 5.f;
		P.HeadPitch = -10.f;
		P.Prop = ETownProp::SeedBag;
		break;
	}
	case ETownGesture::Weed:
	{
		// La houe reste basse : il gratte la terre entre les rangs, par petits coups ; il se redresse de temps en temps.
		float Y = 0.f;
		Cycle(T, 11.0, Y);
		const float Rest = Pulse(0.80f, 0.86f, 0.95f, 1.f, Y);
		const float Scrape = 0.5f + 0.5f * Wave01(T, 0.85, 0.f);
		P.Prop = ETownProp::Hoe;
		P.Bend = FMath::Lerp(34.f + 5.f * Scrape, 8.f, Rest);
		const float Angle = FMath::DegreesToRadians(FMath::Lerp(-54.f + 9.f * Scrape, -62.f, Rest));
		P.PropDir = FVector(FMath::Cos(Angle), -0.10, FMath::Sin(Angle)).GetSafeNormal();
		const FVector Right = FVector(30.f - 12.f * (1.f - Scrape) * (1.f - Rest), 14.f, 102.f + 8.f * Rest);
		SetHand(P, 0, Right, 1.f);
		SetHand(P, 1, Right + P.PropDir * 30.f, 1.f);
		P.HeadPitch = FMath::Lerp(-8.f, 8.f, Rest);
		break;
	}
	case ETownGesture::Reap:
	{
		// La gauche empoigne les tiges, la droite passe la faucille vers soi ; toutes les six coupes il se redresse.
		float Y = 0.f;
		Cycle(T, 13.0, Y);
		const float Rest = Pulse(0.82f, 0.88f, 0.95f, 1.f, Y);
		X = FMath::Frac(FMath::Min(Y / 0.82f, 0.999f) * 6.f);
		const float Cut = Pulse(0.25f, 0.6f, 0.7f, 1.f, X);
		P.Prop = ETownProp::Sickle;
		P.Bend = FMath::Lerp(56.f, 14.f, Rest);
		P.Twist = FMath::Lerp(10.f - 16.f * Cut, 0.f, Rest);
		const FVector Low = FMath::Lerp(FVector(62.f, 30.f, 66.f), FVector(50.f, -4.f, 62.f), Cut);
		SetHand(P, 0, FMath::Lerp(Low, FVector(24.f, 24.f, 96.f), Rest), 1.f);
		SetHand(P, 1, FMath::Lerp(FVector(60.f - 8.f * Cut, -14.f, 72.f), FVector(22.f, -22.f, 98.f), Rest), 0.9f);
		P.PropDir = FMath::Lerp(FVector(0.75, -0.62, -0.12), FVector(0.1, -0.95, -0.12), Cut).GetSafeNormal();
		P.HeadPitch = FMath::Lerp(-4.f, 8.f, Rest);
		break;
	}
	case ETownGesture::SheafCarry:
		P.Prop = ETownProp::Sheaf;
		SetHand(P, 0, FVector(16.f, 21.f, 148.f), 0.8f);
		P.PropDir = FVector(1.0, 0.06, 0.12).GetSafeNormal();
		P.Bend = 7.f;
		P.HeadYaw = -8.f;
		break;

	case ETownGesture::Wave:
		SetHand(P, 0, FVector(20.f, 34.f + 9.f * Wave01(RealSeconds, 2.0, 0.f), 170.f));
		break;

	default:
		break;
	}

	if (bMug)
	{
		// La chope est dans la main droite : elle remplace ce que cette main faisait. Une gorgee de temps en temps ; s'il
		// salue, il leve sa chope.
		float Y = 0.f;
		const int64 N = Cycle(T, 9.0, Y);
		const float Sip = (Gesture != ETownGesture::Speak && Gesture != ETownGesture::Wave && Roll(Seed, N, 8u) < 0.6f) ? Pulse(0.f, 0.12f, 0.3f, 0.42f, Y) : 0.f;
		FVector Hold = FVector(27.f, 14.f, 112.f) + FVector(0.f, 0.f, 3.f * Wave01(T, 0.5, 0.f));
		if (Gesture == ETownGesture::Wave) Hold = FVector(36.f, 20.f, 152.f);
		P.Hand[0] = FMath::Lerp(Hold, FVector(23.f, 6.f, 150.f), Sip);
		P.HandAlpha[0] = 1.f;
		P.Grip[0] = 1.f;
		// Bras croises ou main au menton : la gauche seule n'aurait pas de sens.
		if (Gesture == ETownGesture::Listen && P.Hand[1].Y > 0.0) P.HandAlpha[1] = 0.f;
		P.Prop = ETownProp::Mug;
		P.PropDir = FMath::Lerp(FVector::UpVector, FVector(-0.75, -0.1, 0.65), Sip).GetSafeNormal();
		P.HeadPitch = FMath::Lerp(P.HeadPitch, 14.f, Sip);
	}
	return P;
}
