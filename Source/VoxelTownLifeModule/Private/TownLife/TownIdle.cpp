#include "TownLife/TownIdle.h"

#include "Settlement/FSettlementPlan.h"

using namespace SettlementHash;

namespace
{
	constexpr double BeatHalfCm = 400.0;       // ronde d'un garde : 4 m de part et d'autre de son poste
	constexpr double BeatMinHalfCm = 120.0;    // trop court : il reste sur place
	constexpr double ChaseRunS = 26.0;         // les enfants courent 26 s...
	constexpr double ChaseRestS = 11.0;        // ... puis soufflent 11 s
	constexpr double ClearStepCm = 50.0;       // pas de controle d'une ligne droite

	float YawOf(const FVector2D& Dir)
	{
		return Dir.IsNearlyZero() ? 0.f : (float)FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X));
	}

	// Tirage 0..1 de l'etape N d'un habitant (N peut etre negatif : avant le jour 0).
	float IdleRoll(uint32 Seed, int64 N, uint32 K)
	{
		return ToFloat01(Hash3(Seed, (uint32)(N & 0xffffffff), K));
	}

	// Boucle des enfants : un huit couche, parcouru une fois quand A avance de 2 pi.
	FVector2D Loop(double A, double R)
	{
		return FVector2D(FMath::Sin(A) * R, FMath::Sin(2.0 * A) * R * 0.5);
	}
	constexpr double LoopLengthPerR = 6.1;   // longueur d'un huit / demi-grand axe (approche)
}

bool TownIdle::IsOutside(const FSettlementPlan& Plan, double VoxCm, const FVector2D& Cm, double MarginCm)
{
	return Plan.IsFootprintFree(FIntPoint(FMath::FloorToInt32(Cm.X / VoxCm), FMath::FloorToInt32(Cm.Y / VoxCm)), FIntPoint(1, 1),
		FMath::Max(1, FMath::RoundToInt32(MarginCm / VoxCm)));
}

bool TownIdle::IsClearLine(const FSettlementPlan& Plan, double VoxCm, const FVector2D& A, const FVector2D& B, double SkipEndCm)
{
	const double Len = FVector2D::Distance(A, B);
	const double To = Len - SkipEndCm;
	for (double D = ClearStepCm; D < To; D += ClearStepCm)
	{
		if (!IsOutside(Plan, VoxCm, FMath::Lerp(A, B, D / Len), 20.0)) return false;
	}
	return true;
}

FTownIdleSpots TownIdle::BuildSpots(const FTownPopulation& Pop, const FSettlementPlan& Plan, double VoxCm, int32 Resident, int32 Place, bool bTalk)
{
	const FTownResident& R = Pop.Residents[Resident];
	const FTownPlace& P = Pop.Places[Place];
	FTownIdleSpots S;
	S.Seed = Hash3(R.Seed, (uint32)Place, 0x5717u);
	S.Center = FVector2D(P.SpotVox.X, P.SpotVox.Y) * VoxCm;
	S.PhaseS = ToFloat01(Hash3(S.Seed, 7u, 0u)) * 60.f;

	if (P.bIndoor)
	{
		// Terrasse de taverne (seul cas ou l'on est visible a un lieu interieur) : 1,5 m devant la porte, cote rue.
		const FVector2D Out = FVector2D(P.StreetVox.X - P.SpotVox.X, P.StreetVox.Y - P.SpotVox.Y).GetSafeNormal();
		S.Center += Out * 150.0;
	}

	// Un point au hasard autour du milieu, hors des murs. Le lieu lui-meme est toujours dehors : dernier recours.
	auto Around = [&](uint32 K, double MinCm, double MaxCm) -> FVector2D
	{
		for (uint32 Try = 0; Try < 6; ++Try)
		{
			const double Ang = ToFloat01(Hash3(S.Seed, K, 2u * Try)) * UE_DOUBLE_TWO_PI;
			const double Rad = FMath::Lerp(MinCm, MaxCm, (double)ToFloat01(Hash3(S.Seed, K, 2u * Try + 1u)));
			const FVector2D Pt = S.Center + FVector2D(FMath::Cos(Ang), FMath::Sin(Ang)) * Rad;
			if (IsClearLine(Plan, VoxCm, S.Center, Pt) && IsOutside(Plan, VoxCm, Pt)) return Pt;
		}
		return S.Center;
	};

	if (bTalk)
	{
		S.Style = ETownIdleStyle::Talk;
		S.PeriodS = 5.f + 5.f * ToFloat01(Hash3(S.Seed, 8u, 0u));
		// Le cercle grandit avec le nombre de voisins attendus (environ 40 % des habitues une veillee, 6 % en terrasse),
		// et chacun y a sa part : son rang parmi les habitues, tourne de l'angle d'or, repartit aussi bien 3 que 15 personnes.
		const TArray<int32>& Users = Pop.UsersOfPlace[Place];
		const double Expected = Users.Num() * (P.bIndoor ? 0.06 : 0.4);
		const double Radius = FMath::Clamp(Expected * 13.0, 75.0, 230.0);
		const int32 Rank = FMath::Max(Users.IndexOfByKey(Resident), 0);
		const double Ang = FMath::Frac(Rank * 0.6180339887) * UE_DOUBLE_TWO_PI;
		const double Rad = Radius * (0.85 + 0.3 * ToFloat01(Hash3(S.Seed, 10u, 0u)));
		for (double Try = Rad; Try > 40.0 && S.Points.Num() == 0; Try -= 40.0)   // contre un mur : plus pres du milieu
		{
			const FVector2D Pt = S.Center + FVector2D(FMath::Cos(Ang), FMath::Sin(Ang)) * Try;
			if (IsClearLine(Plan, VoxCm, S.Center, Pt) && IsOutside(Plan, VoxCm, Pt)) S.Points.Add(Pt);
		}
		if (S.Points.Num() == 0) S.Points.Add(Around(10u, 50.0, 130.0));
		return S;
	}
	// Les clients du marche (les vendeurs y « travaillent » et restent a leur etal).
	if (Place == R.Market && Place != R.Work)
	{
		S.Style = ETownIdleStyle::Wander;
		S.bFaceCenter = true;
		S.PeriodS = 12.f + 8.f * ToFloat01(Hash3(S.Seed, 8u, 0u));
		for (uint32 k = 0; k < 4; ++k) S.Points.Add(Around(10u + k, 120.0, 420.0));
		return S;
	}
	switch (R.Trade)
	{
	case ETownTrade::Merchant:
		S.Style = ETownIdleStyle::Wander;
		S.PeriodS = 22.f + 16.f * ToFloat01(Hash3(S.Seed, 8u, 0u));
		S.SpeedCmS = 70.f;
		for (uint32 k = 0; k < 3; ++k) S.Points.Add(Around(10u + k, 30.0, 110.0));
		break;
	case ETownTrade::Guard:
	{
		// Les cent pas dans l'axe de la rue (au travers de la porte de ville). Son poste peut etre DANS l'emprise de la
		// porte (le passage, qui est une cellule de rue) : il marche dans la rue, ou hors des murs, jamais ailleurs.
		FVector2D Dir;
		FIntVector Unused;
		if (!Plan.StreetViewAt(FIntPoint(P.SpotVox.X, P.SpotVox.Y), 12 * Pop.VoxPerM, 6, Unused, Dir) || Dir.IsNearlyZero())
		{
			const double Ang = ToFloat01(Hash3(P.BuildingId, 9u, 0u)) * UE_DOUBLE_TWO_PI;
			Dir = FVector2D(FMath::Cos(Ang), FMath::Sin(Ang));
		}
		Dir = Dir.GetSafeNormal();
		const FVector2D Post = S.Center + FVector2D(-Dir.Y, Dir.X) * ((ToFloat01(Hash3(S.Seed, 9u, 0u)) - 0.5) * 120.0);
		auto CanStand = [&](const FVector2D& Cm)
		{
			const int32 GX = FMath::FloorToInt32(Cm.X / VoxCm), GY = FMath::FloorToInt32(Cm.Y / VoxCm);
			return (Plan.StreetCellAt(GX, GY) & StreetCell::KindMask) != 0 || IsOutside(Plan, VoxCm, Cm);
		};
		double Reach[2] = { 0.0, 0.0 };
		for (int32 Side = 0; Side < 2; ++Side)
		{
			// 40 cm de plus que la ou il s'arrete : il ne finit pas le nez contre un mur.
			const FVector2D Way = Dir * (Side == 0 ? -1.0 : 1.0);
			while (Reach[Side] < BeatHalfCm && CanStand(Post + Way * (Reach[Side] + 50.0 + 40.0))) Reach[Side] += 50.0;
		}
		if (Reach[0] + Reach[1] < 2.0 * BeatMinHalfCm)
		{
			S.Points.Add(Post);
			break;
		}
		S.Style = ETownIdleStyle::Beat;
		S.SpeedCmS = 85.f;
		S.PeriodS = 7.f + 8.f * ToFloat01(Hash3(S.Seed, 8u, 0u));
		S.Points.Add(Post - Dir * Reach[0]);
		S.Points.Add(Post + Dir * Reach[1]);
		break;
	}
	case ETownTrade::Child:
	{
		// Toute la fratrie joue au meme lieu : meme boucle, meme horloge, chacun un peu derriere l'autre. La plus grande
		// boucle qui ne traverse pas une maison.
		S.Style = ETownIdleStyle::Chase;
		S.SpeedCmS = 165.f;
		S.LoopCm = 80.f;
		for (const double R0 : { 300.0, 230.0, 160.0 })
		{
			bool bFree = true;
			for (int32 k = 0; k < 16 && bFree; ++k) bFree = IsOutside(Plan, VoxCm, S.Center + Loop(k / 16.0 * UE_DOUBLE_TWO_PI, R0));
			if (bFree) { S.LoopCm = (float)R0; break; }
		}
		// L'horloge du jeu est celle du lieu ; le rang (1er, 2e, 3e poursuivant) est celui de l'enfant.
		S.PhaseS = ToFloat01(Hash3((uint32)Place, 0xC4A5u, 0u)) * 60.f;
		const TArray<int32>& Users = Pop.UsersOfPlace[Place];
		S.PeriodS = 0.75f * (float)FMath::Max(Users.IndexOfByKey(Resident), 0);   // retard sur le premier (secondes)
		break;
	}
	default:
		S.PeriodS = 9.f + 8.f * ToFloat01(Hash3(S.Seed, 8u, 0u));
		S.Points.Add(Around(10u, 40.0, 150.0));
		break;
	}
	return S;
}

FTownIdlePose TownIdle::Evaluate(const FTownIdleSpots& S, double RealSeconds)
{
	FTownIdlePose Out;
	Out.Cm = S.Points.Num() > 0 ? S.Points[0] : S.Center;
	const double T = RealSeconds + S.PhaseS;
	switch (S.Style)
	{
	case ETownIdleStyle::Wander:
	{
		// Etape N : il marche du point de l'etape N-1 a celui de l'etape N, puis y reste jusqu'a la suivante. Le point
		// d'une etape ne depend que de son numero : la position est continue d'une etape a l'autre.
		const double U = T / S.PeriodS;
		const int64 N = (int64)FMath::FloorToDouble(U);
		const double In = (U - (double)N) * S.PeriodS;
		auto PointOf = [&S](int64 K) { return S.Points[FMath::Min((int32)(IdleRoll(S.Seed, K, 20u) * S.Points.Num()), S.Points.Num() - 1)]; };
		const FVector2D A = PointOf(N - 1);
		const FVector2D B = PointOf(N);
		const double WalkS = FVector2D::Distance(A, B) / S.SpeedCmS;
		if (In < WalkS)
		{
			Out.Cm = FMath::Lerp(A, B, In / WalkS);
			Out.Yaw = YawOf(B - A);
			Out.SpeedCmS = S.SpeedCmS;
		}
		else
		{
			Out.Cm = B;
			Out.Yaw = S.bFaceCenter ? YawOf(S.Center - B) : IdleRoll(S.Seed, N, 21u) * 360.f - 180.f;
		}
		break;
	}
	case ETownIdleStyle::Beat:
	{
		// Aller, pause, retour, pause. Pendant la pause il regarde au loin, puis se retourne pour repartir.
		const FVector2D A = S.Points[0];
		const FVector2D B = S.Points[1];
		const double WalkS = FVector2D::Distance(A, B) / S.SpeedCmS;
		const double Leg = WalkS + S.PeriodS;
		const double In = FMath::Fmod(FMath::Fmod(T, 2.0 * Leg) + 2.0 * Leg, 2.0 * Leg);
		const bool bBack = In >= Leg;
		const double K = bBack ? In - Leg : In;
		const FVector2D From = bBack ? B : A;
		const FVector2D To = bBack ? A : B;
		Out.Cm = FMath::Lerp(From, To, FMath::Clamp(K / WalkS, 0.0, 1.0));
		Out.Yaw = YawOf(To - From);
		if (K < WalkS) Out.SpeedCmS = S.SpeedCmS;
		break;
	}
	case ETownIdleStyle::Chase:
	{
		// Le temps de course avance pendant ChaseRunS, puis s'arrete pendant ChaseRestS. Celui qui poursuit a PeriodS
		// secondes de retard sur le premier : il passe aux memes endroits juste apres lui.
		const double Cycle = ChaseRunS + ChaseRestS;
		const double N = FMath::FloorToDouble(T / Cycle);
		const double In = T - N * Cycle;
		const double Run = N * ChaseRunS + FMath::Min(In, ChaseRunS) - S.PeriodS;
		const double Rate = S.SpeedCmS / (LoopLengthPerR * S.LoopCm);   // tours par seconde
		// Modulo un tour avant le sinus : T depasse vite le million de secondes.
		const double A = FMath::Frac(Run * Rate) * UE_DOUBLE_TWO_PI;
		const FVector2D At = Loop(A, S.LoopCm);
		Out.Cm = S.Center + At;
		if (In < ChaseRunS)
		{
			Out.Yaw = YawOf(Loop(A + 0.05, S.LoopCm) - At);
			Out.SpeedCmS = S.SpeedCmS;
		}
		else
		{
			Out.Yaw = YawOf(-At);   // ils soufflent, tournes les uns vers les autres
		}
		break;
	}
	case ETownIdleStyle::Talk:
	{
		// Face au milieu du cercle ; son regard passe d'un voisin a l'autre.
		const int64 N = (int64)FMath::FloorToDouble(T / S.PeriodS);
		Out.Yaw = YawOf(S.Center - Out.Cm) + (IdleRoll(S.Seed, N, 22u) - 0.5f) * 80.f;
		break;
	}
	default:
	{
		const int64 N = (int64)FMath::FloorToDouble(T / S.PeriodS);
		Out.Yaw = ToFloat01(Hash3(S.Seed, 2u, 0u)) * 360.f - 180.f + (IdleRoll(S.Seed, N, 23u) - 0.5f) * 100.f;
		break;
	}
	}
	return Out;
}
