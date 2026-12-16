#include "TownLife/TownFields.h"

#include "TownLife/TownSchedule.h"

using namespace SettlementHash;

namespace
{
	constexpr double PloughDays = 2.0, SowDays = 1.0, GrowDays = 7.0, ReapDays = 2.0;
	constexpr int32 CycleDays = 12;
	constexpr double WorkFromS = 6.0 * 3600.0;    // le travail avance de 6 h a 20 h (apres 19 h 45 il n'y a plus personne aux champs)
	constexpr double WorkHoursS = 14.0 * 3600.0;
	constexpr int32 PlotStrips = 3;               // trois lopins voisins sont au meme point du cycle

	constexpr double TurnM = TownFields::RowM;    // pas de cote au bout d'un rang
	constexpr double LegM = TownFields::RowLengthM + TurnM;
	constexpr double StepM = 0.6;                 // labour, moisson : il avance par pas de 60 cm
	constexpr double StepS = 0.9;
	constexpr double WeedStepM = 1.2;             // sarclage : d'une touffe a la suivante
	constexpr double WeedS = 9.0;
	constexpr double WeedStepS = 1.7;
	constexpr double SowSpeedM = 0.6;             // semeur : un pas lent et regulier

	// Jours de travail ecoules, avec la part de la journee en cours. Le dimanche, rien n'avance.
	double WorkClock(double GameSeconds, bool& bOutWorking)
	{
		const int64 Day = (int64)FMath::FloorToDouble(GameSeconds / TownTime::Day);
		const int64 Week = (int64)FMath::FloorToDouble((double)Day / 7.0);
		const double T = GameSeconds - (double)Day * TownTime::Day;
		const bool bSunday = Day - Week * 7 == 6;
		const double Part = bSunday ? 0.0 : FMath::Clamp((T - WorkFromS) / WorkHoursS, 0.0, 1.0);
		bOutWorking = !bSunday && Part > 0.0 && Part < 1.0;
		return (double)(Day - Week) + Part;
	}

	float YawOfDir(const FVector2D& Dir) { return (float)FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X)); }

	// Aller et retour dans ses rangs : apres DoneM metres, ou est-il ? Continu, y compris au bout des rangs.
	void Serpentine(double DoneM, int32 FirstRow, int32 NumRows, double& OutRow, double& OutAlong, int32& OutDir)
	{
		const int32 Leg = FMath::Clamp((int32)FMath::FloorToDouble(DoneM / LegM), 0, NumRows - 1);
		const double In = DoneM - Leg * LegM;
		const bool bBack = (Leg & 1) != 0;
		const double Along = FMath::Min(In, TownFields::RowLengthM);
		OutAlong = bBack ? TownFields::RowLengthM - Along : Along;
		OutRow = FirstRow + Leg;
		OutDir = bBack ? -1 : 1;
		if (In > TownFields::RowLengthM && Leg + 1 < NumRows)
		{
			OutRow += (In - TownFields::RowLengthM) / TurnM;   // il passe au rang suivant
			OutDir = 0;
		}
	}
}

const TCHAR* TownFields::WorkName(ETownFieldWork Work)
{
	switch (Work)
	{
	case ETownFieldWork::Plough: return TEXT("labour");
	case ETownFieldWork::Sow:    return TEXT("semis");
	case ETownFieldWork::Grow:   return TEXT("pousse");
	case ETownFieldWork::Reap:   return TEXT("moisson");
	default:                     return TEXT("jachere");
	}
}

const TCHAR* TownFields::CropName(ETownCrop Crop)
{
	switch (Crop)
	{
	case ETownCrop::Wheat: return TEXT("ble");
	case ETownCrop::Beans: return TEXT("feves");
	case ETownCrop::Oats:  return TEXT("avoine");
	default:               return TEXT("choux");
	}
}

FTownStripState TownFields::StateOf(const FSettlementField& Field, int32 Strip, int32 Workers, double GameSeconds)
{
	FTownStripState S;
	const uint32 Plot = (uint32)(Strip / FMath::Max(Field.Strips, 1)) * 64u + (uint32)(Strip % FMath::Max(Field.Strips, 1)) / PlotStrips;
	// Les parcelles voisines sont decalees de 5 jours : jamais au meme travail cote a cote (5 et 12 premiers entre eux).
	const int32 Shift = (int32)((Hash3(Field.Seed, 0u, 0x5EA5u) + Plot * 5u) % (uint32)CycleDays);
	bool bWorking = false;
	const double Clock = WorkClock(GameSeconds, bWorking) + Shift;
	const double Cycle = FMath::FloorToDouble(Clock / CycleDays);
	const double At = Clock - Cycle * CycleDays;   // 0 .. 12
	const int64 Turn = (int64)Cycle + (int64)(Hash3(Field.Seed, Plot, 0xC209u) % (uint32)ETownCrop::Count);
	constexpr int64 NumCrops = (int64)ETownCrop::Count;
	S.Crop = (ETownCrop)(((Turn % NumCrops) + NumCrops) % NumCrops);
	S.LastCrop = (ETownCrop)((((Turn - 1) % NumCrops) + NumCrops) % NumCrops);
	if (Workers <= 0) return S;   // jachere

	if (At < PloughDays)
	{
		S.Work = ETownFieldWork::Plough;
		S.Progress = At / PloughDays;
	}
	else if (At < PloughDays + SowDays)
	{
		S.Work = ETownFieldWork::Sow;
		S.Progress = (At - PloughDays) / SowDays;
	}
	else if (At < PloughDays + SowDays + GrowDays)
	{
		S.Work = ETownFieldWork::Grow;
		S.Progress = (At - PloughDays - SowDays) / GrowDays;
		S.Growth = (float)S.Progress;
	}
	else
	{
		S.Work = ETownFieldWork::Reap;
		S.Progress = (At - PloughDays - SowDays - GrowDays) / ReapDays;
		S.Growth = 1.f;
	}
	return S;
}

double TownFields::RowDoneM(const FTownStripState& State, int32 Row, int32 Workers, bool& bOutFromEnd)
{
	const int32 N = FMath::Clamp(Workers, 1, Rows);
	int32 Rank = 0;
	while (Rank + 1 < N && Row >= FirstRowOf(Rank + 1, N)) ++Rank;
	const int32 First = FirstRowOf(Rank, N), Num = FirstRowOf(Rank + 1, N) - First;
	bOutFromEnd = ((Row - First) & 1) != 0;
	const double Total = State.Progress * (Num * LegM - TurnM);
	return FMath::Clamp(Total - (Row - First) * LegM, 0.0, RowLengthM);
}

FTownFieldPose TownFields::WorkerPose(const FSettlementField& Field, int32 Strip, int32 Rank, int32 Workers, uint32 Seed,
	double VoxCm, double GameSeconds, double TimeScale)
{
	FTownFieldPose Out;
	const int32 N = FMath::Clamp(Workers, 1, Rows);
	Rank = FMath::Clamp(Rank, 0, N - 1);
	const int32 First = FirstRowOf(Rank, N), Num = FirstRowOf(Rank + 1, N) - First;
	const double TotalM = Num * LegM - TurnM;
	const double Real = GameSeconds / FMath::Max(TimeScale, 1.0) + 100.0 * ToFloat01(Hash3(Seed, 0x5107u, 0u));
	const FTownStripState S = StateOf(Field, Strip, Workers, GameSeconds);
	bool bWorking = false;
	WorkClock(GameSeconds, bWorking);

	double Row = First, Along = 0.0;
	int32 Dir = 1;
	bool bBeside = true;   // il marche dans le sillon, a cote du rang qu'il travaille
	switch (S.Work)
	{
	case ETownFieldWork::Plough:
	case ETownFieldWork::Reap:
	{
		// Le rang avance avec la journee ; lui avance d'un pas chaque fois que ce qu'il a devant lui est fait.
		const double Days = S.Work == ETownFieldWork::Plough ? PloughDays : ReapDays;
		const double DoneM = S.Progress * TotalM;
		const double MPerS = TotalM / (Days * WorkHoursS / FMath::Max(TimeScale, 1.0));
		const double Share = FMath::Clamp(StepS * MPerS / StepM, 0.05, 1.0);   // part du temps passee a faire ce pas
		const double K = FMath::FloorToDouble(DoneM / StepM);
		const double In = DoneM / StepM - K;
		const double Move = FMath::SmoothStep(1.0 - Share, 1.0, In);
		Serpentine((K + Move) * StepM, First, Num, Row, Along, Dir);
		if (bWorking && In > 1.0 - Share) Out.SpeedCmS = (float)(100.0 * MPerS / Share);
		Out.Gesture = S.Work == ETownFieldWork::Plough ? ETownGesture::Hoe : ETownGesture::Reap;
		break;
	}
	case ETownFieldWork::Sow:
	case ETownFieldWork::Grow:
	case ETownFieldWork::Fallow:
	default:
	{
		// Aller jusqu'au dernier rang, puis revenir. Semis : sans s'arreter. Sarclage : d'un endroit au suivant.
		double M = 0.0;
		if (S.Work == ETownFieldWork::Sow)
		{
			M = Real * SowSpeedM;
			Out.SpeedCmS = (float)(100.0 * SowSpeedM);
			Out.Gesture = ETownGesture::Sow;
		}
		else
		{
			const double K = FMath::FloorToDouble(Real / WeedS);
			const double In = Real - K * WeedS;
			const double From = WeedS - WeedStepS;
			M = (K + FMath::SmoothStep(From, WeedS, In)) * WeedStepM;
			if (In > From) Out.SpeedCmS = (float)(100.0 * WeedStepM / WeedStepS);
			Out.Gesture = ETownGesture::Weed;
		}
		const double Loop = FMath::Fmod(M, 2.0 * TotalM);
		const bool bReturn = Loop > TotalM;
		Serpentine(bReturn ? 2.0 * TotalM - Loop : Loop, First, Num, Row, Along, Dir);
		if (bReturn) Dir = -Dir;
		if (S.Work == ETownFieldWork::Sow) bBeside = false;
		break;
	}
	}
	// Entre le rang d'avant et le sien ; pour le tout premier, de l'autre cote (avant lui, c'est l'herbe du bord).
	const double Feet = bBeside ? FMath::Max(Row - 0.5, 0.5) : Row;
	Out.Cm = RowPoint(Field, Strip, Feet, Along, VoxCm);
	const FVector2D Ahead = RowPoint(Field, Strip, Feet, Along + 1.0, VoxCm) - Out.Cm;
	const FVector2D Side = RowPoint(Field, Strip, Feet + 1.0, Along, VoxCm) - Out.Cm;
	FVector2D Look = Dir == 0 ? Side : Ahead * (double)Dir;
	// A l'ouvrage, il se tourne a demi vers son rang.
	if (bBeside && Dir != 0 && Out.SpeedCmS <= 0.f) Look += Side * (Row >= Feet ? 0.7 : -0.7);
	Out.Yaw = YawOfDir(Look);
	return Out;
}
