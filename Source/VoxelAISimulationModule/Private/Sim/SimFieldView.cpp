#include "Sim/SimFieldView.h"
#include "Sim/SimWorld.h"
#include "Sim/SimLand.h"
#include "Sim/SimCalendar.h"
#include "Sim/SimDailyLife.h"
#include "Misc/Crc.h"
#include "Algo/BinarySearch.h"

// =====================================================================
//  Outils prives. Noms prefixes "FieldView" : uniques dans le build unity.
// =====================================================================
namespace
{
	// La pousse d'une culture semee : du milieu des semailles (0) au premier jour de moisson (1000).
	uint16 FieldViewGrowth(const FFarmRules& Rules, const FSimSole& S, int32 Day)
	{
		const FFarmStageRule& Stage = Rules.Year[S.Stage];
		if (S.Sown == 0 || (Stage.Step != EFarmStep::Weed && Stage.Step != EFarmStep::Harvest)) { return 0; }
		int32 SowDay = INDEX_NONE, RipeDay = INDEX_NONE;
		for (const FFarmStageRule& R : Rules.Year)
		{
			if (R.bWinter != Stage.bWinter) { continue; }
			if (R.Step == EFarmStep::Sow) { SowDay = (R.Begin + R.End) / 2; }
			if (R.Step == EFarmStep::Harvest) { RipeDay = R.Begin; }
		}
		if (SowDay == INDEX_NONE || RipeDay == INDEX_NONE) { return 1000; }
		// Le ble d'hiver est seme en octobre et coupe en juillet : on compte les jours en passant le 1er janvier.
		const int32 Year = SimCalendar::DaysPerYear;
		const int32 Span = FMath::Max(1, (RipeDay - SowDay + Year) % Year);
		const int32 Since = (Day - SowDay + Year) % Year;
		return (uint16)(Since >= Span ? 1000 : Since * 1000 / Span);
	}

	// Ce que l'on voit avant et apres l'etape en cours.
	void FieldViewLooks(const FFarmRules& Rules, const FSimSole& S, EFieldLook& OutBefore, EFieldLook& OutAfter)
	{
		const EFarmStep Step = Rules.Year[S.Stage].Step;
		const bool bSown = S.Sown > 0;
		const EFieldLook Cut = S.SheafKg > 0 ? EFieldLook::Sheaves : EFieldLook::Reaped;
		switch (Step)
		{
		case EFarmStep::Manure:  OutBefore = EFieldLook::Grass;    OutAfter = EFieldLook::Dunged;   break;
		case EFarmStep::Plough:
			// Le labour d'automne suit le fumier, sur la jachere ; celui du printemps retourne le chaume du ble.
			OutBefore = S.Stage > 0 && Rules.Year[S.Stage - 1].Step == EFarmStep::Manure ? EFieldLook::Dunged : EFieldLook::Stubble;
			OutAfter = EFieldLook::Ploughed;
			break;
		case EFarmStep::Harrow:  OutBefore = EFieldLook::Ploughed; OutAfter = EFieldLook::Harrowed; break;
		case EFarmStep::Sow:     OutBefore = EFieldLook::Harrowed; OutAfter = EFieldLook::Sown;     break;
		case EFarmStep::Weed:
			OutBefore = bSown ? EFieldLook::CropWeedy : EFieldLook::Grass;   // rien de seme : rien n'a leve, l'herbe vient
			OutAfter = bSown ? EFieldLook::Crop : EFieldLook::Grass;
			break;
		case EFarmStep::Harvest:
			OutBefore = bSown ? EFieldLook::Crop : EFieldLook::Grass;
			OutAfter = bSown ? Cut : EFieldLook::Grass;
			break;
		case EFarmStep::Glean:   OutBefore = Cut; OutAfter = Cut; break;
		case EFarmStep::Rest:
		default:
			OutBefore = S.SheafKg > 0 ? EFieldLook::Sheaves : EFieldLook::Stubble;
			OutAfter = OutBefore;
			break;
		}
	}

	// Vrai si les deux vues ont les memes seances sur cette sole (meme ordre : les deux listes sont triees pareil).
	bool FieldViewSameWorkers(const FSimFieldView& A, const FSimFieldView& B, uint32 Place, int32 Sole)
	{
		int32 i = 0, j = 0;
		for (;;)
		{
			while (i < A.Workers.Num() && (A.Workers[i].Place != Place || A.Workers[i].Sole != Sole)) { ++i; }
			while (j < B.Workers.Num() && (B.Workers[j].Place != Place || B.Workers[j].Sole != Sole)) { ++j; }
			const bool bEndA = i >= A.Workers.Num(), bEndB = j >= B.Workers.Num();
			if (bEndA || bEndB) { return bEndA && bEndB; }
			if (!(A.Workers[i] == B.Workers[j])) { return false; }
			++i;
			++j;
		}
	}

	void FieldViewMix(uint32& Crc, int64 Value) { Crc = FCrc::MemCrc32(&Value, sizeof(Value), Crc); }
}

// =====================================================================
//  La vue, cote serveur
// =====================================================================
bool UpdateFieldView(const FSimWorld& World, FSimFieldView& View)
{
	FSimFieldView New;
	const FFarmRules& Rules = World.Farm;
	const int32 Day = (int32)((World.Now / SimTime::Day) % SimCalendar::DaysPerYear);

	// Les seances au champ : en cours, ou en chemin (elles finissent apres maintenant).
	for (const FNpcRecord& R : World.Population)
	{
		const FNpcActivity& A = R.State.Activity;
		if (!IsSimulatedNpc(R) || A.Type != ENpcActivity::Work || A.End <= World.Now || !A.RecipeIndex.IsValid()) { continue; }
		EFarmStep Step;
		if (!FindFarmStep(World, A.RecipeIndex, Step)) { continue; }
		const FSimParcel* P = ::FindParcel(World, A.Location);
		if (!P) { continue; }
		const int32 Sole = Step == EFarmStep::Clear || Step == EFarmStep::Hay ? 0 : FarmSoleFor(World, *P, Step, Day);
		if (Sole == INDEX_NONE) { continue; }               // plus rien a faire la-bas : la seance finira sans rien changer
		FSimFieldWorkerView& W = New.Workers.AddDefaulted_GetRef();
		W.Arrive = A.Arrive;
		W.End = A.End;
		W.Npc = R.Identity.Id.Value;
		W.Place = P->Place.Value;
		W.Look = R.Identity.AppearanceSeed;
		W.Rate = (int32)((int64)FarmWorkRatePerMinute(World, R, A.RecipeIndex, *P, Sole, Step) * FieldSkillPerMille(World, R) / 1000);   // un vieux paysan va plus vite
		if (Step == EFarmStep::Hay) { W.Rate = 0; }            // phase 10A : il fauche le pre commun. Sans cela, son ble paraissait moissonne en juin
		W.Step = Step;
		W.Sole = (uint8)Sole;
		W.Sex = R.Identity.Sex;
		W.HeightCm = R.Identity.AdultHeightCm > 0 ? R.Identity.AdultHeightCm : 170;
	}
	New.Workers.Sort([](const FSimFieldWorkerView& A, const FSimFieldWorkerView& B)
		{ return A.Arrive != B.Arrive ? A.Arrive < B.Arrive : A.Npc < B.Npc; });

	// Semer use le sac : les semences ne partent qu'a la fin de chaque seance, donc le stock d'aujourd'hui est partage
	// entre toutes les seances prevues, dans l'ordre. Celle qui le videra ne seme que ce qui reste.
	TBitArray<> Counted(false, New.Workers.Num());
	for (int32 i = 0; i < New.Workers.Num(); ++i)
	{
		const FSimFieldWorkerView& First = New.Workers[i];
		if (First.Step != EFarmStep::Sow || Counted[i]) { continue; }
		const FSimParcel* P = ::FindParcel(World, FLocationId{ First.Place });
		int64 Left = P ? FarmSowableMillionths(World, *P, First.Sole) : 0;
		for (int32 j = i; j < New.Workers.Num(); ++j)
		{
			FSimFieldWorkerView& W = New.Workers[j];
			if (W.Step != EFarmStep::Sow || W.Place != First.Place || W.Sole != First.Sole) { continue; }
			const int64 Minutes = FMath::Max<int64>(1, (W.End - W.Arrive) / 60);
			const int64 Wanted = (int64)W.Rate * Minutes;
			if (Wanted > Left) { W.Rate = (int32)(Left / Minutes); }
			Left = FMath::Max<int64>(0, Left - Wanted);
			Counted[j] = true;
		}
	}

	// Les parcelles, dans l'ordre de leur champ : le meme sur toutes les machines, quel que soit l'ordre de World.Parcels.
	New.Parcels.Reserve(World.Parcels.Num());
	for (const FSimParcel& P : World.Parcels)
	{
		FSimFieldParcelView& V = New.Parcels.AddDefaulted_GetRef();
		V.Place = P.Place.Value;
		V.CellX = P.CellX;
		V.CellY = P.CellY;
		V.SizeX = P.SizeX;
		V.SizeY = P.SizeY;
		V.Flags = (P.HasFlag(ParcelFlag::RowSoles) ? FieldViewFlag::RowSoles : 0) | (P.PrepMinutesLeft > 0 ? FieldViewFlag::Clearing : 0);
	}
	New.Parcels.Sort([](const FSimFieldParcelView& A, const FSimFieldParcelView& B) { return A.Place < B.Place; });

	for (FSimFieldParcelView& V : New.Parcels)
	{
		const FSimParcel* P = ::FindParcel(World, FLocationId{ V.Place });
		if (!P) { continue; }                                  // impossible : l'index des parcelles suit World.Parcels
		const int32 Old = FieldView::FindParcel(View, V.Place);
		for (int32 s = 0; s < FFarmRules::NumSoles; ++s)
		{
			FSimFieldSoleView& NS = V.Soles[s];
			const FSimSole& S = P->Soles[s];
			if (V.Flags & FieldViewFlag::Clearing)
			{
				NS.Step = EFarmStep::Clear;                    // une terre neuve : de l'herbe, des souches
			}
			else
			{
				NS.Step = Rules.Year[S.Stage].Step;
				FieldViewLooks(Rules, S, NS.Before, NS.After);
				NS.Crop = S.Crop;
				NS.Growth = FieldViewGrowth(Rules, S, Day);
			}
			const int64 Real = (int64)S.Done * 1000;
			NS.Base = (uint32)FMath::Clamp<int64>(Real, 0, FieldView::Million);
			NS.Since = World.Now;
			if (Old == INDEX_NONE || View.Parcels[Old].Soles[s].Step != NS.Step) { continue; }   // nouvelle etape : on repart de la sole

			// La meme etape : on ne recule jamais. Si les memes paysans y sont et que la sole n'a pas depasse la prevision,
			// la prevision tient : Base et Since restent, rien a renvoyer.
			const FSimFieldSoleView& OS = View.Parcels[Old].Soles[s];
			const int64 Shown = FieldView::WorkAt(View, Old, s, World.Now);
			if (Real <= Shown && FieldViewSameWorkers(View, New, V.Place, s))
			{
				NS.Base = OS.Base;
				NS.Since = OS.Since;
			}
			else
			{
				NS.Base = (uint32)FMath::Clamp<int64>(FMath::Max(Real, Shown), 0, FieldView::Million);
			}
		}
	}

	if (New.Parcels == View.Parcels && New.Workers == View.Workers) { return false; }
	New.Version = View.Version + 1;
	View = MoveTemp(New);
	return true;
}

// =====================================================================
//  Lecture : la meme sur toutes les machines
// =====================================================================
int32 FieldView::FindParcel(const FSimFieldView& View, uint32 Place)
{
	const int32 Index = Algo::LowerBound(View.Parcels, Place, [](const FSimFieldParcelView& P, uint32 Key) { return P.Place < Key; });
	return View.Parcels.IsValidIndex(Index) && View.Parcels[Index].Place == Place ? Index : INDEX_NONE;
}

int64 FieldView::WorkAt(const FSimFieldView& View, int32 Parcel, int32 Sole, FSimTime Time)
{
	const FSimFieldParcelView& P = View.Parcels[Parcel];
	const FSimFieldSoleView& S = P.Soles[Sole];
	int64 Work = S.Base;
	for (const FSimFieldWorkerView& W : View.Workers)
	{
		if (W.Place != P.Place || W.Sole != Sole || W.Rate <= 0) { continue; }
		const FSimTime From = FMath::Max(W.Arrive, S.Since);
		const FSimTime To = FMath::Min(W.End, Time);
		// Arrondi au-dessus : quand la vue se recale sur cette valeur, elle ne passe jamais sous ce que DoneAt montrait.
		if (To > From) { Work += ((int64)W.Rate * (To - From) + 59) / 60; }
	}
	return FMath::Clamp<int64>(Work, 0, Million);
}

double FieldView::DoneAt(const FSimFieldView& View, int32 Parcel, int32 Sole, double TimeSeconds)
{
	const FSimFieldParcelView& P = View.Parcels[Parcel];
	const FSimFieldSoleView& S = P.Soles[Sole];
	double Work = S.Base;
	for (const FSimFieldWorkerView& W : View.Workers)
	{
		if (W.Place != P.Place || W.Sole != Sole || W.Rate <= 0) { continue; }
		const double From = (double)FMath::Max(W.Arrive, S.Since);
		const double To = FMath::Min((double)W.End, TimeSeconds);
		if (To > From) { Work += W.Rate * (To - From) / 60.0; }
	}
	return FMath::Clamp(Work / Million, 0.0, 1.0);
}

int32 FieldView::RankAt(const FSimFieldView& View, int32 Worker, double TimeSeconds, int32& OutCount)
{
	const FSimFieldWorkerView& Me = View.Workers[Worker];
	int32 Rank = 0;
	OutCount = 0;
	for (int32 i = 0; i < View.Workers.Num(); ++i)
	{
		const FSimFieldWorkerView& W = View.Workers[i];
		if (W.Place != Me.Place || W.Sole != Me.Sole || W.Step != Me.Step || TimeSeconds < (double)W.Arrive || TimeSeconds >= (double)W.End) { continue; }
		if (i < Worker) { ++Rank; }
		++OutCount;
	}
	return Rank;
}

uint32 FieldView::Checksum(const FSimFieldView& View)
{
	// Champ par champ, jamais la memoire brute : les octets de bourrage n'ont pas la meme valeur partout.
	uint32 Crc = 0;
	for (const FSimFieldParcelView& P : View.Parcels)
	{
		FieldViewMix(Crc, P.Place);
		FieldViewMix(Crc, P.CellX);
		FieldViewMix(Crc, P.CellY);
		FieldViewMix(Crc, P.SizeX | (P.SizeY << 8) | (P.Flags << 16));
		for (const FSimFieldSoleView& S : P.Soles)
		{
			FieldViewMix(Crc, S.Since);
			FieldViewMix(Crc, S.Base);
			FieldViewMix(Crc, S.Growth | ((int64)S.Step << 16) | ((int64)S.Before << 24) | ((int64)S.After << 32) | ((int64)S.Crop << 40));
		}
	}
	for (const FSimFieldWorkerView& W : View.Workers)
	{
		FieldViewMix(Crc, W.Arrive);
		FieldViewMix(Crc, W.End);
		FieldViewMix(Crc, W.Npc | ((int64)W.Place << 32));
		FieldViewMix(Crc, W.Look | ((int64)(uint32)W.Rate << 32));
		FieldViewMix(Crc, (int64)W.Step | ((int64)W.Sole << 8) | ((int64)W.Sex << 16) | ((int64)W.HeightCm << 24));
	}
	return Crc;
}

// =====================================================================
//  Les sillons
// =====================================================================
FieldView::FRows FieldView::SoleRows(const FSimFieldParcelView& Parcel, int32 Sole)
{
	// Le decoupage des soles est celui de la simulation (SoleCells) : on lui passe une parcelle qui a la meme forme.
	FSimParcel Shape;
	Shape.CellX = Parcel.CellX;
	Shape.CellY = Parcel.CellY;
	Shape.SizeX = Parcel.SizeX;
	Shape.SizeY = Parcel.SizeY;
	const bool bRowSoles = (Parcel.Flags & FieldViewFlag::RowSoles) != 0;
	Shape.Flags = bRowSoles ? ParcelFlag::RowSoles : 0;
	const FIntRect C = SoleCells(Shape, Sole);
	const double CellCm = SimLand::CellMeters * 100.0;
	const FVector2D Min(C.Min.X * CellCm, C.Min.Y * CellCm), Max(C.Max.X * CellCm, C.Max.Y * CellCm);

	FRows R;
	R.Origin = Min;
	R.Pass = PassRows(Parcel.Soles[Sole].Step);
	if (bRowSoles)
	{
		R.Along = FVector2D(1.0, 0.0);
		R.Across = FVector2D(0.0, 1.0);
		R.LengthCm = Max.X - Min.X;
		R.Rows = FMath::FloorToInt32((Max.Y - Min.Y) / RowCm);
	}
	else
	{
		R.Along = FVector2D(0.0, 1.0);
		R.Across = FVector2D(1.0, 0.0);
		R.LengthCm = Max.Y - Min.Y;
		R.Rows = FMath::FloorToInt32((Max.X - Min.X) / RowCm);
	}
	return R;
}

void FieldView::Frontier(const FRows& R, double Done, int32& OutPass, double& OutDoneCm)
{
	const int32 Passes = R.Passes();
	if (Passes <= 0) { OutPass = 0; OutDoneCm = 0.0; return; }
	const double Total = FMath::Clamp(Done, 0.0, 1.0) * Passes;
	OutPass = FMath::Min(FMath::FloorToInt32(Total), Passes - 1);
	OutDoneCm = FMath::Clamp((Total - OutPass) * R.LengthCm, 0.0, R.LengthCm);
}

bool FieldView::IsDone(const FRows& R, double Done, int32 Row, double AlongCm)
{
	int32 Front = 0;
	double DoneCm = 0.0;
	Frontier(R, Done, Front, DoneCm);
	const int32 Pass = Row / FMath::Max(R.Pass, 1);
	if (Pass != Front) { return Pass < Front; }
	return IsReturnPass(Pass) ? AlongCm > R.LengthCm - DoneCm : AlongCm < DoneCm;
}

int32 FieldView::PassRows(EFarmStep Step)
{
	switch (Step)
	{
	case EFarmStep::Manure:  return 4;    // le fumier s'etale a la fourche, de part et d'autre de la charrette
	case EFarmStep::Harrow:  return 3;    // la herse
	case EFarmStep::Sow:     return 6;    // a la volee : la poignee part loin
	case EFarmStep::Harvest: return 2;    // l'andain de la faucille
	case EFarmStep::Glean:   return 3;
	default:                 return 1;    // charrue, houe
	}
}

bool FieldView::WorksRows(EFarmStep Step)
{
	switch (Step)
	{
	case EFarmStep::Manure:
	case EFarmStep::Plough:
	case EFarmStep::Harrow:
	case EFarmStep::Sow:
	case EFarmStep::Weed:
	case EFarmStep::Harvest:
	case EFarmStep::Glean:
		return true;
	default:
		return false;
	}
}

const TCHAR* FieldView::LookName(EFieldLook Look)
{
	switch (Look)
	{
	case EFieldLook::Grass:     return TEXT("herbe");
	case EFieldLook::Stubble:   return TEXT("chaume");
	case EFieldLook::Dunged:    return TEXT("fumier");
	case EFieldLook::Ploughed:  return TEXT("labour");
	case EFieldLook::Harrowed:  return TEXT("hersage");
	case EFieldLook::Sown:      return TEXT("semis");
	case EFieldLook::CropWeedy: return TEXT("culture et herbes");
	case EFieldLook::Crop:      return TEXT("culture");
	case EFieldLook::Reaped:    return TEXT("coupe");
	case EFieldLook::Sheaves:   return TEXT("gerbes");
	default:                    return TEXT("?");
	}
}
