#include "Sim/SimTalkView.h"
#include "Algo/Reverse.h"

namespace
{
	// Noms prefixes "TalkView" : uniques dans le build unity.
	FVector2D TalkViewAlong(const TArray<FVector2D>& P, double Cm, FVector2D& OutDir)
	{
		OutDir = FVector2D(1.0, 0.0);
		if (P.Num() == 0) { return FVector2D::ZeroVector; }
		for (int32 i = 0; i + 1 < P.Num(); ++i)
		{
			const FVector2D D = P[i + 1] - P[i];
			const double L = D.Size();
			if (L < 0.01) { continue; }
			OutDir = D / L;
			if (Cm <= L) { return P[i] + OutDir * FMath::Max(Cm, 0.0); }
			Cm -= L;
		}
		return P.Last();
	}

	double TalkViewYaw(const FVector2D& D) { return FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X)); }

	// La direction de marche, adoucie aux coins : entre un point 40 cm derriere et un point 40 cm devant.
	double TalkViewWalkYaw(const TArray<FVector2D>& P, double Cm)
	{
		FVector2D Dir, Unused;
		TalkViewAlong(P, Cm, Dir);
		const FVector2D D = TalkViewAlong(P, Cm + 40.0, Unused) - TalkViewAlong(P, FMath::Max(Cm - 40.0, 0.0), Unused);
		return TalkViewYaw(D.SizeSquared() > 1.0 ? D : Dir);
	}

	double TalkViewTurn(double From, double To, double RealSeconds)
	{
		const double Delta = FMath::FindDeltaAngleDegrees(From, To);
		return From + FMath::Clamp(Delta, -TalkView::TurnDegS * RealSeconds, TalkView::TurnDegS * RealSeconds);
	}

	// L'angle a faire avant de repartir : il se tourne, puis marche.
	double TalkViewLeaveTurn(const FSimTalkView& V, int32 Who, double Facing)
	{
		return V.Who[Who].Out.Num() >= 2 ? FMath::Abs(FMath::FindDeltaAngleDegrees(Facing, TalkViewWalkYaw(V.Who[Who].Out, 0.0))) / TalkView::TurnDegS : 0.0;
	}
}

double TalkView::PathLength(const TArray<FVector2D>& Path)
{
	double L = 0.0;
	for (int32 i = 0; i + 1 < Path.Num(); ++i) { L += FVector2D::Distance(Path[i], Path[i + 1]); }
	return L;
}

void TalkView::ClipPath(TArray<FVector2D>& Path, double MaxCm, bool bFromEnd)
{
	const double Length = PathLength(Path);
	if (Length <= MaxCm || Path.Num() < 2) { return; }
	if (bFromEnd) { Algo::Reverse(Path); }
	double Left = MaxCm;
	for (int32 i = 0; i + 1 < Path.Num(); ++i)
	{
		const double L = FVector2D::Distance(Path[i], Path[i + 1]);
		if (L >= Left)
		{
			Path[i + 1] = FMath::Lerp(Path[i], Path[i + 1], L > 0.0 ? Left / L : 0.0);
			Path.SetNum(i + 2);
			break;
		}
		Left -= L;
	}
	if (bFromEnd) { Algo::Reverse(Path); }
}

int32 TalkView::LineAt(const FSimTalkView& V, double T)
{
	if (V.Slot <= 0 || T < (double)V.Meet || T >= (double)V.End) { return INDEX_NONE; }
	const int32 i = (int32)((T - (double)V.Meet) / V.Slot);
	return i < V.Lines ? i : INDEX_NONE;
}

bool TalkView::PoseAt(const FSimTalkView& V, int32 Who, double T, double Scale, FPose& Out)
{
	const FSimTalkerView& Me = V.Who[Who];
	const FSimTalkerView& Other = V.Who[1 - Who];
	if (Me.In.Num() == 0 || Other.In.Num() == 0) { return false; }
	Scale = FMath::Max(Scale, 1.0);
	Out = FPose();
	const double InLength = PathLength(Me.In);
	const double ToMeet = ((double)V.Meet - T) / Scale;                  // secondes reelles
	if (ToMeet > 0.0)
	{
		const double Left = ToMeet * WalkCmS;
		if (Left > InLength && InLength > 1.0) { return false; }         // pas encore parti
		FVector2D Dir;
		Out.Cm = TalkViewAlong(Me.In, InLength - Left, Dir);
		Out.Yaw = (float)TalkViewWalkYaw(Me.In, InLength - Left);
		Out.SpeedCmS = InLength > 1.0 ? (float)WalkCmS : 0.f;
		return true;
	}
	const FVector2D Here = Me.In.Last();
	const double Face = TalkViewYaw(Other.In.Last() - Here);
	const double Came = InLength > 1.0 ? TalkViewWalkYaw(Me.In, InLength) : Face;
	const double SinceEnd = (T - (double)V.End) / Scale;
	Out.Cm = Here;
	if (SinceEnd < 0.0)
	{
		Out.Yaw = (float)TalkViewTurn(Came, Face, -ToMeet);
		Out.bTalking = true;
		const int32 Line = LineAt(V, T);
		Out.bSpeaking = Line != INDEX_NONE && ((V.SpokenByB >> Line) & 1) == Who;
		return true;
	}
	// Il se tourne vers son chemin, puis s'en va.
	const double Facing = TalkViewTurn(Came, Face, ((double)V.End - (double)V.Meet) / Scale);
	const double Turn = TalkViewLeaveTurn(V, Who, Facing);
	const double OutLength = PathLength(Me.Out);
	if (SinceEnd < Turn)
	{
		Out.Yaw = (float)TalkViewTurn(Facing, TalkViewWalkYaw(Me.Out, 0.0), SinceEnd);
		return true;
	}
	const double Done = (SinceEnd - Turn) * WalkCmS;
	if (Done >= OutLength) { return false; }
	FVector2D Dir;
	Out.Cm = TalkViewAlong(Me.Out, Done, Dir);
	Out.Yaw = (float)TalkViewWalkYaw(Me.Out, Done);
	Out.SpeedCmS = (float)WalkCmS;
	return true;
}

void TalkView::Window(const FSimTalkView& V, double Scale, double& OutFirst, double& OutLast)
{
	Scale = FMath::Max(Scale, 1.0);
	const double In = FMath::Max(PathLength(V.Who[0].In), PathLength(V.Who[1].In));
	const double Leave = FMath::Max(PathLength(V.Who[0].Out), PathLength(V.Who[1].Out));
	OutFirst = (double)V.Meet - In / WalkCmS * Scale;
	OutLast = (double)V.End + (Leave / WalkCmS + 180.0 / TurnDegS) * Scale;
}
