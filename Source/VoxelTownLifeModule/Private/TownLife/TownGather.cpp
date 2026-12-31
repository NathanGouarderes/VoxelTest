#include "TownLife/TownGather.h"
#include "Random/SimSeed.h"

#include "Settlement/FSettlementPlan.h"

// Noms prefixes "Gat" : uniques dans le build unity.
namespace
{
	constexpr double GatFireDanceCm = 300.0, GatTablesCm = 650.0, GatTableStepCm = 190.0, GatTableArc = 1.5 * UE_DOUBLE_PI;
	constexpr double GatDanceCmS = 70.0;
	const FVector2D GatArena(-850.0, 0.0);       // le concours : dans l'ouverture laissee par les tables
}

EGatherSeat TownGather::SeatOf(EGatherPose Pose)
{
	return Pose == EGatherPose::Lead ? EGatherSeat::Lead : Pose == EGatherPose::Dance ? EGatherSeat::Dance : Pose == EGatherPose::Contest ? EGatherSeat::Contest : EGatherSeat::Crowd;
}

void TownGather::RingSlot(int32 Slot, double R0, double StepCm, double Spacing, double ArcRad, double& OutR, double& OutAngle)
{
	Slot = FMath::Max(0, Slot);
	double R = R0;
	for (int32 Ring = 0; ; ++Ring, R += StepCm)
	{
		const int32 Room = FMath::Max(1, FMath::FloorToInt32(ArcRad * R / Spacing));
		if (Slot >= Room) { Slot -= Room; continue; }
		OutR = R;
		// Un rang sur deux decale : on voit entre deux epaules.
		OutAngle = ((Slot + 0.5 + 0.25 * (Ring & 1 ? 1.0 : -1.0)) / Room - 0.5) * ArcRad;
		return;
	}
}

FTownGatherSpot TownGather::Spot(EGatherKind Kind, bool bMourn, EGatherSeat Seat, int32 Slot, double RealSeconds)
{
	FTownGatherSpot S;
	double R = 0.0, A = 0.0;
	auto Facing = [&S](double Angle) { S.Yaw = (float)FMath::RadiansToDegrees(Angle) + 180.f; };
	if (Seat == EGatherSeat::Lead)
	{
		if (Kind == EGatherKind::Assembly) { S.Yaw = (float)(FMath::Frac(RealSeconds / 40.0) * 360.0); }   // il parle a tout le cercle
		return S;
	}
	if (Kind == EGatherKind::Feast && !bMourn)
	{
		if (Seat == EGatherSeat::Contest)
		{
			// Deux par deux, face a face, un peu plus loin pour chaque paire.
			S.Cm = GatArena + FVector2D(Slot % 2 == 0 ? -70.0 : 70.0, 260.0 * (Slot / 2));
			S.Yaw = Slot % 2 == 0 ? 0.f : 180.f;
			return S;
		}
		if (Seat == EGatherSeat::Dance)
		{
			RingSlot(Slot, GatFireDanceCm, 110.0, 130.0, UE_DOUBLE_TWO_PI, R, A);
			// Chaque cercle tourne, un sur deux dans l'autre sens.
			const double Way = FMath::RoundToInt32((R - GatFireDanceCm) / 110.0) % 2 == 0 ? 1.0 : -1.0;
			A += Way * FMath::Fmod(RealSeconds * GatDanceCmS / R, UE_DOUBLE_TWO_PI);
			S.Cm = FVector2D(FMath::Cos(A), FMath::Sin(A)) * R;
			S.Yaw = (float)FMath::RadiansToDegrees(A) + (Way > 0.0 ? 90.f : -90.f);
			S.SpeedCmS = GatDanceCmS;
			return S;
		}
		RingSlot(Slot, GatTablesCm, GatTableStepCm, 85.0, GatTableArc, R, A);
		S.Cm = FVector2D(FMath::Cos(A), FMath::Sin(A)) * R;
		S.bSit = true;
		S.bTable = Slot % 2 == 0;
		Facing(A);
		return S;
	}
	if (Kind == EGatherKind::Ceremony) { RingSlot(Slot, 300.0, 100.0, SpacingCm, UE_DOUBLE_PI, R, A); }     // des arcs devant celui qui preche
	else { RingSlot(Slot, bMourn ? 250.0 : FirstRingCm, 100.0, SpacingCm, UE_DOUBLE_TWO_PI, R, A); }        // des cercles
	S.Cm = FVector2D(FMath::Cos(A), FMath::Sin(A)) * R;
	Facing(A);
	return S;
}

double TownGather::RadiusFor(EGatherKind Kind, bool bMourn, int32 People)
{
	double R = 0.0, A = 0.0;
	const int32 Last = FMath::Max(0, People - 1);
	if (Kind == EGatherKind::Feast && !bMourn) { RingSlot(Last, GatTablesCm, GatTableStepCm, 85.0, GatTableArc, R, A); return FMath::Max(R + 60.0, 950.0); }
	if (Kind == EGatherKind::Ceremony) { RingSlot(Last, 300.0, 100.0, SpacingCm, UE_DOUBLE_PI, R, A); }
	else { RingSlot(Last, bMourn ? 250.0 : FirstRingCm, 100.0, SpacingCm, UE_DOUBLE_TWO_PI, R, A); }
	return R + 60.0;
}

bool TownGather::FindSite(const FSettlementPlan& Plan, const FVector2D& NearCm, double RadiusCm, int32 VoxCm, TConstArrayView<FVector> WetCm, FVector2D& OutCm)
{
	VoxCm = FMath::Max(1, VoxCm);
	// Des points de controle dans le disque : tous les 3 m, et le tour.
	TArray<FVector2D> Probe;
	for (double Y = -RadiusCm; Y <= RadiusCm; Y += 300.0) { for (double X = -RadiusCm; X <= RadiusCm; X += 300.0) { if (X * X + Y * Y <= RadiusCm * RadiusCm) { Probe.Add(FVector2D(X, Y)); } } }
	for (int32 k = 0; k < 16; ++k) { const double A = UE_DOUBLE_TWO_PI * k / 16.0; Probe.Add(FVector2D(FMath::Cos(A), FMath::Sin(A)) * RadiusCm); }
	const FIntPoint Box(FMath::Max(1, 150 / VoxCm), FMath::Max(1, 150 / VoxCm));
	const int32 Allowed = Probe.Num() / 25;                        // quelques bords pris : les places bloquees resteront vides
	int32 Best = MAX_int32;
	for (int32 r = 0; r <= 18; ++r)
	{
		for (int32 y = -r; y <= r; ++y)
		{
			for (int32 x = -r; x <= r; ++x)
			{
				if (FMath::Max(FMath::Abs(x), FMath::Abs(y)) != r) { continue; }
				const FVector2D C = NearCm + FVector2D(x, y) * 500.0;
				if (WetCm.ContainsByPredicate([&](const FVector& W) { return FVector2D::DistSquared(C, FVector2D(W)) < FMath::Square(W.Z + RadiusCm); })) { continue; }
				int32 Bad = 0;
				for (const FVector2D& P : Probe)
				{
					const FIntPoint At(FMath::FloorToInt32((C.X + P.X) / VoxCm) - Box.X / 2, FMath::FloorToInt32((C.Y + P.Y) / VoxCm) - Box.Y / 2);
					Bad += Plan.IsFootprintFree(At, Box, 0) ? 0 : 1;
					if (Bad >= Best) { break; }
				}
				if (Bad < Best) { Best = Bad; OutCm = C; }
				if (Best <= Allowed) { return true; }
			}
		}
	}
	return Best < Probe.Num() / 2;
}

// =====================================================================
//  Les objets
// =====================================================================
FTownGatherSpot TownGather::DangerSpot(const FSimGatherPerson& P)
{
	FTownGatherSpot S;
	S.Cm = FVector2D(P.X, P.Y) * 10.0;
	const EGatherPose Pose = (EGatherPose)P.Pose;
	if (Pose == EGatherPose::Dig || Pose == EGatherPose::Tend)     // il fait face au tas : l'oppose de sa place dans l'anneau
	{
		S.Yaw = (float)(180 + 45 * (((uint32)SimSeed::Combine(P.Npc, 0xD16u)) % 8));
	}
	else { S.Yaw = (float)(P.Npc * 97u % 360u); }
	return S;
}

void TownGather::Pieces(EGatherKind Kind, bool bMourn, double RadiusCm, TArray<FPiece>& Out)
{
	Out.Reset();
	if (Kind == EGatherKind::Danger) { return; }                   // rien n'est installe : la terre est ouverte
	auto Box = [&Out](double X, double Y, double Z, double SX, double SY, double SZ, uint8 Look, float Yaw = 0.f) { Out.Add({ FVector(X, Y, Z), FVector(SX, SY, SZ), Yaw, Look }); };
	auto Banner = [&Box](double X, double Y, float Yaw)
	{
		Box(X, Y, 190.0, 10.0, 10.0, 380.0, 4);
		Box(X, Y, 285.0, 6.0, 95.0, 150.0, 5, Yaw);
	};
	switch (Kind)
	{
	case EGatherKind::Ceremony:
		Banner(-160.0, -220.0, 0.f);
		Banner(-160.0, 220.0, 0.f);
		Box(-20.0, 0.0, 8.0, 180.0, 260.0, 16.0, 3);               // un seuil de pierre sous celui qui preche
		break;
	case EGatherKind::Assembly:
		Box(0.0, 0.0, 10.0, 200.0, 200.0, 20.0, 0);                // une estrade basse
		break;
	case EGatherKind::Feast:
		if (bMourn) { Box(0.0, 0.0, 35.0, 200.0, 75.0, 10.0, 0); Box(0.0, 0.0, 15.0, 160.0, 50.0, 30.0, 0); Box(0.0, 0.0, 52.0, 185.0, 60.0, 24.0, 5); break; }   // un drap, rien d'autre
		for (int32 k = 0; k < 5; ++k) { Box(0.0, 0.0, 18.0, 150.0, 18.0, 18.0, 4, 36.f * k); }
		for (int32 k = 0; k < 6; ++k) { const double A = UE_DOUBLE_TWO_PI * k / 6.0; Box(30.0 * FMath::Cos(A), 30.0 * FMath::Sin(A), 70.0, 45.0, 45.0, 110.0 + 25.0 * (k % 3), 6); }
		for (int32 k = 0; k < 6; ++k)
		{
			const double A = FMath::DegreesToRadians(-125.0 + 50.0 * k);
			Banner((RadiusCm + 120.0) * FMath::Cos(A), (RadiusCm + 120.0) * FMath::Sin(A), (float)FMath::RadiansToDegrees(A));
		}
		break;
	default: break;
	}
}

void TownGather::ChurchPieces(EPowerSource Power, int32 Rank, TArray<FPiece>& Out)
{
	Out.Reset();
	auto Box = [&Out](double X, double Y, double Z, double SX, double SY, double SZ, uint8 Look, float Yaw = 0.f) { Out.Add({ FVector(X, Y, Z), FVector(SX, SY, SZ), Yaw, Look }); };
	switch (Power)
	{
	case EPowerSource::Ki:                                          // un mannequin d'entrainement, ou un ratelier de batons
		if (Rank % 3 != 2)
		{
			Box(0.0, 0.0, 80.0, 12.0, 12.0, 160.0, 4);
			Box(0.0, 0.0, 115.0, 34.0, 40.0, 60.0, 2);
			Box(0.0, 0.0, 130.0, 10.0, 120.0, 8.0, 4);
			Box(0.0, 0.0, 165.0, 24.0, 24.0, 26.0, 2);
		}
		else
		{
			Box(0.0, 0.0, 60.0, 12.0, 120.0, 8.0, 0);
			for (int32 k = 0; k < 4; ++k) { Box(6.0, -45.0 + 30.0 * k, 90.0, 5.0, 5.0, 180.0, 4); }
		}
		break;
	case EPowerSource::Mana:                                        // une etagere de livres et de bocaux, une lampe
		Box(0.0, 0.0, 95.0, 4.0, 110.0, 190.0, 0);
		for (int32 k = 0; k < 4; ++k) { Box(16.0, 0.0, 25.0 + 45.0 * k, 32.0, 110.0, 4.0, 0); }
		for (int32 k = 0; k < 9; ++k) { Box(16.0, -46.0 + 11.0 * k, 84.0 + 45.0 * (k % 2), 20.0, 6.0, 24.0, (uint8)(k % 3 == 0 ? 5 : 2)); }
		Box(16.0, 38.0, 172.0, 10.0, 10.0, 14.0, 6);
		break;
	case EPowerSource::Fruit:                                       // un bassin bas et des coquillages
		if (Rank % 2 == 0)
		{
			Box(0.0, 0.0, 18.0, 120.0, 120.0, 36.0, 3);
			Box(0.0, 0.0, 36.0, 100.0, 100.0, 3.0, 5);
		}
		else { for (int32 k = 0; k < 7; ++k) { const double A = 0.9 * k; Box(38.0 * FMath::Cos(A), 38.0 * FMath::Sin(A), 5.0, 14.0, 20.0, 9.0, 3, 51.f * k); } }
		break;
	default: break;
	}
}
