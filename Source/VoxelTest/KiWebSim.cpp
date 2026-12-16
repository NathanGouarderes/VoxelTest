#include "KiWebSim.h"

namespace KiWebSim
{

void WakeWeb(FKiWeb& Web)
{
	Web.bSleeping = false;
	Web.CalmSteps = 0;
	Web.RecheckStepsLeft = 0;
}

void PutToSleep(FKiWeb& Web, const FKiWebSimSettings& S)
{
	Web.bSleeping = true;
	// Intervalle etale entre 0,75 et 1,25 fois le reglage : des centaines de toiles endormies au meme moment
	// ne doivent pas toutes faire leur controle dans la meme frame (pic de cout). Pseudo-aleatoire deterministe.
	double Jitter = 0.5;
	if (Web.WebParticles.Num() > 0)
	{
		const FVector& P0 = Web.WebParticles[0].CurrentLocationOfParticle;
		const double H = FMath::Abs(P0.X * 0.0137 + P0.Y * 0.0291 + P0.Z * 0.0113 + Web.WebParticles.Num() * 0.618);
		Jitter = H - FMath::FloorToDouble(H);
	}
	Web.SleepRecheckTimer = S.SleepRecheckInterval * (0.75 + 0.5 * Jitter);
	Web.RecheckStepsLeft = 0;
	Web.CalmSteps = 0;
	// Vitesse remise a zero : au reveil, la toile ne repart pas avec l'elan residuel d'il y a une minute.
	for (FKiWebParticle& P : Web.WebParticles)
	{
		P.PreviousLocationOfParticle = P.CurrentLocationOfParticle;
		P.SleepLocation = P.CurrentLocationOfParticle;
	}
}

void DetachEnd(FKiWeb& Web)
{
	Web.End.Type = EKiWebBindingType::None;
	Web.End.Component = nullptr;
	Web.WebState = EKiWebState::Loose;
	if (Web.WebParticles.Num() > 0)
	{
		// Libre, mais sans vitesse inventee : x_prev reste ou il est.
		Web.WebParticles[0].InvMass = 1.f;
	}
	WakeWeb(Web);
}

void DetachStart(FKiWeb& Web)
{
	Web.Start.Type = EKiWebBindingType::None;
	Web.Start.Component = nullptr;
	Web.bStartTraveling = false;
	if (Web.WebParticles.Num() > 0)
	{
		FKiWebParticle& Last = Web.WebParticles.Last();
		// Une toile d'une seule particule dont la pointe est epinglee : cette particule reste epinglee.
		const bool bIsPinnedTip = (Web.WebParticles.Num() == 1 && Web.IsAttached());
		if (!bIsPinnedTip)
		{
			Last.InvMass = 1.f;
		}
	}
	WakeWeb(Web);
}

double CurrentRestLength(const FKiWeb& Web)
{
	const int32 Num = Web.WebParticles.Num();
	if (Num == 0)
	{
		return 0.0;
	}
	return (Num - 1) * Web.ParticleRestLength + (Web.IsHeld() ? Web.WristRestLength : 0.0);
}

// ---------------------------------------------------------------------------
//  Ancres mobiles
// ---------------------------------------------------------------------------

bool UpdateMovingAnchors(FKiWeb& Web, IKiWebEnvironment& Env)
{
	TArray<FKiWebParticle>& P = Web.WebParticles;
	if (P.Num() == 0)
	{
		return false;
	}
	bool bMoved = false;

	// --- Cote pointe (index 0) ---
	if (Web.End.IsMovingType())
	{
		FVector Now;
		if (!Env.ResolveEndpoint(Web.End, Now))
		{
			// Acteur detruit. Epinglee : la pointe retombe. En vol : tir rate.
			if (Web.IsAttached())
			{
				DetachEnd(Web);
				bMoved = true;
			}
			else
			{
				Web.End.Type = EKiWebBindingType::None;
			}
		}
		else
		{
			Web.End.Location = Now;
			if (Web.IsAttached())
			{
				FKiWebParticle& Tip = P[0];
				if (FVector::DistSquared(Now, Tip.CurrentLocationOfParticle) > 0.01)
				{
					bMoved = true;
				}
				Tip.PreviousLocationOfParticle = Tip.CurrentLocationOfParticle;
				Tip.CurrentLocationOfParticle = Now;
			}
		}
	}

	// --- Cote poignet (dernier index), quand il est accroche a un acteur ---
	if (Web.Start.IsMovingType())
	{
		FVector Now;
		if (!Env.ResolveEndpoint(Web.Start, Now))
		{
			if (Web.IsStartPinned())
			{
				DetachStart(Web);
				bMoved = true;
			}
			else
			{
				Web.Start.Type = EKiWebBindingType::None;   // en vol : le bout retombera a l'arrivee
			}
		}
		else
		{
			Web.Start.Location = Now;
			if (Web.IsStartPinned())
			{
				FKiWebParticle& Last = P.Last();
				if (FVector::DistSquared(Now, Last.CurrentLocationOfParticle) > 0.01)
				{
					bMoved = true;
				}
				Last.PreviousLocationOfParticle = Last.CurrentLocationOfParticle;
				Last.CurrentLocationOfParticle = Now;
			}
		}
	}
	return bMoved;
}

// ---------------------------------------------------------------------------
//  Vol des deux bouts
// ---------------------------------------------------------------------------

void AdvanceTip(FKiWeb& Web, IKiWebEnvironment& Env, double Dt)
{
	FKiWebParticle& Tip = Web.WebParticles[0];
	const FVector Target = Web.End.Location;

	// Cible mobile : la pointe se re-oriente a chaque pas (tete chercheuse), a vitesse constante.
	if (Web.End.IsMovingType())
	{
		const FVector ToTarget = Target - Tip.CurrentLocationOfParticle;
		const double Dist = ToTarget.Size();
		if (Dist > KINDA_SMALL_NUMBER)
		{
			Web.TipVelocity = ToTarget / Dist * Web.TipVelocity.Size();
		}
	}

	const double Remaining = FVector::Dist(Tip.CurrentLocationOfParticle, Target);
	const double StepLength = Web.TipVelocity.Size() * Dt;

	if (Remaining > StepLength)
	{
		Tip.PreviousLocationOfParticle = Tip.CurrentLocationOfParticle;
		Tip.CurrentLocationOfParticle += Web.TipVelocity * Dt;
		return;
	}

	// --- Arrivee ---
	Tip.PreviousLocationOfParticle = Tip.CurrentLocationOfParticle;
	Tip.CurrentLocationOfParticle = Target;

	if (Web.End.IsPinnedType())
	{
		// Epinglee sur l'ancre : vitesse nulle, masse infinie.
		Web.WebState = EKiWebState::Attached;
		Tip.InvMass = 0.f;
		Tip.PreviousLocationOfParticle = Target;
	}
	else
	{
		// Ratee : la pointe devient libre et garde son elan (x_prev inchange).
		Web.WebState = EKiWebState::Loose;
		Tip.InvMass = 1.f;
	}

	// La longueur de la toile est figee MAINTENANT : c'est la longueur du balancement.
	// Elle vaut la longueur REELLE du chemin pointe -> poignet (voir ResampleAlongPath).
	if (Web.IsHeld())
	{
		const FVector Wrist = Env.GetWristLocation(Web.Arm);
		ResampleAlongPath(Web, &Wrist);
	}
	else
	{
		ResampleAlongPath(Web, nullptr);
	}
}

void AdvanceStartTip(FKiWeb& Web, double Dt, double Slack)
{
	FKiWebParticle& Tip = Web.WebParticles.Last();
	const FVector Target = Web.Start.Location;

	if (Web.Start.IsMovingType())
	{
		const FVector ToTarget = Target - Tip.CurrentLocationOfParticle;
		const double Dist = ToTarget.Size();
		if (Dist > KINDA_SMALL_NUMBER)
		{
			Web.StartTipVelocity = ToTarget / Dist * Web.StartTipVelocity.Size();
		}
	}

	const double Remaining = FVector::Dist(Tip.CurrentLocationOfParticle, Target);
	const double StepLength = Web.StartTipVelocity.Size() * Dt;

	if (Remaining > StepLength)
	{
		Tip.PreviousLocationOfParticle = Tip.CurrentLocationOfParticle;
		Tip.CurrentLocationOfParticle += Web.StartTipVelocity * Dt;
		return;
	}

	Tip.PreviousLocationOfParticle = Tip.CurrentLocationOfParticle;
	Tip.CurrentLocationOfParticle = Target;
	Web.bStartTraveling = false;

	if (Web.Start.IsPinnedType())
	{
		// Le bout B est pose : la toile relie maintenant deux points du monde.
		Tip.InvMass = 0.f;
		Tip.PreviousLocationOfParticle = Target;
		if (Web.IsAttached())
		{
			TightenBetweenEnds(Web, Slack);   // comme une toile de Spider-Man : elle se tend d'un coup
		}
	}
	else
	{
		// Rien sous la visee : le bout retombe, la toile pend depuis A.
		Web.Start.Type = EKiWebBindingType::None;
		Tip.InvMass = 1.f;
		ResampleAlongPath(Web, nullptr);
	}
}

void ResampleAlongPath(FKiWeb& Web, const FVector* Wrist)
{
	TArray<FKiWebParticle>& P = Web.WebParticles;
	const int32 Num = P.Num();
	const double L0 = Web.ParticleRestLength;
	if (Num < 1 || L0 <= KINDA_SMALL_NUMBER)
	{
		return;
	}

	// Chemin actuel (et chemin du pas precedent, pour garder la vitesse de chaque point).
	TArray<FVector> Cur, Prev;
	TArray<double> Arc;
	Cur.Reserve(Num + 1);
	Prev.Reserve(Num + 1);
	Arc.Reserve(Num + 1);
	for (const FKiWebParticle& Q : P)
	{
		Cur.Add(Q.CurrentLocationOfParticle);
		Prev.Add(Q.PreviousLocationOfParticle);
	}
	if (Wrist)
	{
		Cur.Add(*Wrist);
		Prev.Add(*Wrist);
	}
	Arc.Add(0.0);
	for (int32 i = 1; i < Cur.Num(); ++i)
	{
		Arc.Add(Arc.Last() + FVector::Dist(Cur[i - 1], Cur[i]));
	}
	const double Total = Arc.Last();

	// K troncons complets de L0 ; le reste (< L0) devient le troncon du poignet.
	const int32 K = FMath::Min(static_cast<int32>(Total / L0), FMath::Max(0, Web.MaxParticleNumber - 1));
	const float TipInvMass = P[0].InvMass;

	TArray<FKiWebParticle> NewP;
	NewP.Reserve(K + 1);
	int32 Seg = 0;
	for (int32 k = 0; k <= K; ++k)
	{
		const double S = k * L0;
		while (Seg + 1 < Arc.Num() - 1 && Arc[Seg + 1] < S)
		{
			++Seg;
		}
		const double SegLen = (Seg + 1 < Arc.Num()) ? Arc[Seg + 1] - Arc[Seg] : 0.0;
		const double T = (SegLen > KINDA_SMALL_NUMBER) ? FMath::Clamp((S - Arc[Seg]) / SegLen, 0.0, 1.0) : 0.0;
		const int32 Next = FMath::Min(Seg + 1, Cur.Num() - 1);

		FKiWebParticle Q;
		Q.CurrentLocationOfParticle = FMath::Lerp(Cur[Seg], Cur[Next], T);
		Q.PreviousLocationOfParticle = FMath::Lerp(Prev[Seg], Prev[Next], T);
		Q.InvMass = (k == 0) ? TipInvMass : 1.f;
		NewP.Add(Q);
	}
	P = MoveTemp(NewP);

	Web.WristRestLength = Wrist ? FMath::Max(0.0, Total - K * L0) : 0.0;
	Web.TargetLength = K * L0 + Web.WristRestLength;
	Web.SegmentLambdas.Reset();
}

void TightenBetweenEnds(FKiWeb& Web, double Slack)
{
	TArray<FKiWebParticle>& P = Web.WebParticles;
	if (P.Num() < 2)
	{
		return;
	}
	const double L0 = Web.ParticleRestLength;
	const FVector A = P[0].CurrentLocationOfParticle;
	const FVector B = P.Last().CurrentLocationOfParticle;
	const double Span = FVector::Dist(A, B);

	// ceil : K * L0 >= Span * (1 + Slack) >= Span, la toile n'est jamais trop courte (elle tirerait sur ses ancres).
	const int32 K = FMath::Max(1, FMath::CeilToInt(Span * (1.0 + FMath::Max(Slack, 0.0)) / L0));
	Web.MaxParticleNumber = FMath::Max(Web.MaxParticleNumber, K + 1);

	TArray<FKiWebParticle> NewP;
	NewP.Reserve(K + 1);
	for (int32 k = 0; k <= K; ++k)
	{
		FKiWebParticle Q;
		Q.CurrentLocationOfParticle = FMath::Lerp(A, B, static_cast<double>(k) / K);
		Q.PreviousLocationOfParticle = Q.CurrentLocationOfParticle;   // immobile : le mou se creuse tout seul sous la gravite
		Q.InvMass = (k == 0 || k == K) ? 0.f : 1.f;
		NewP.Add(Q);
	}
	P = MoveTemp(NewP);
	Web.WristRestLength = 0.0;
	Web.TargetLength = K * L0;
	Web.SegmentLambdas.Reset();
}

// ---------------------------------------------------------------------------
//  Verlet
// ---------------------------------------------------------------------------

void IntegrateParticles(FKiWeb& Web, double Dt, const FVector& Gravity, const FKiWebSimSettings& S)
{
	const FVector GravityStep = Gravity * (Dt * Dt);
	const double Damping = Web.IsHeld() ? S.DampingPerSecond : S.IdleDampingPerSecond;
	const double DampingFactor = FMath::Pow(FMath::Clamp(Damping, 0.0, 1.0), Dt);

	for (FKiWebParticle& P : Web.WebParticles)
	{
		if (P.InvMass <= 0.f)
		{
			continue;   // epinglee / cinematique
		}
		// x_new = x + (x - x_prev) * amortissement + a * dt^2
		const FVector Velocity = (P.CurrentLocationOfParticle - P.PreviousLocationOfParticle) * DampingFactor;
		P.PreviousLocationOfParticle = P.CurrentLocationOfParticle;
		P.CurrentLocationOfParticle += Velocity + GravityStep;
	}
}

// ---------------------------------------------------------------------------
//  Molette (ta fonction, inchangee sauf l'acces au poignet)
// ---------------------------------------------------------------------------

void ReelWebParticles(FKiWeb& Web, IKiWebEnvironment& Env, double Dt, const FKiWebSimSettings& S)
{
	if (!Web.IsAttached() || !Web.IsHeld() || Web.WebParticles.Num() == 0 || Dt <= KINDA_SMALL_NUMBER)
	{
		return;
	}

	const double L0 = Web.ParticleRestLength;

	// Rapprocher la longueur de la cible, d'au plus ReelSpeed * Dt
	const double CurrentLength = (Web.WebParticles.Num() - 1) * L0 + Web.WristRestLength;
	const double Gap = Web.TargetLength - CurrentLength;   // + = derouler, - = rembobiner
	const double MaxStep = S.ReelSpeed * Dt;
	Web.WristRestLength += FMath::Clamp(Gap, -MaxStep, MaxStep);

	const FVector WristPosition = Env.GetWristLocation(Web.Arm);
	const FVector WristVelocity = Env.GetHolderVelocity();

	// Derouler : le dernier troncon depasse un segment -> on insere une particule
	while (Web.WristRestLength > L0 && Web.WebParticles.Num() < Web.MaxParticleNumber)
	{
		const FVector LastPosition = Web.WebParticles.Last().CurrentLocationOfParticle;
		const FVector ToWrist = WristPosition - LastPosition;
		const double DistToWrist = ToWrist.Size();

		// Poignet colle a la derniere particule : direction de secours vers le bas.
		const FVector Direction = (DistToWrist > 1.0) ? ToWrist / DistToWrist : FVector::DownVector;
		const FVector NewPosition = LastPosition + Direction * FMath::Min(L0, FMath::Max(DistToWrist, 1.0));

		FKiWebParticle NewParticle;
		NewParticle.CurrentLocationOfParticle = NewPosition;
		NewParticle.PreviousLocationOfParticle = NewPosition - WristVelocity * Dt;
		NewParticle.InvMass = 1.0f;
		Web.WebParticles.Add(NewParticle);

		Web.WristRestLength -= L0;
	}

	// Rembobiner : le dernier troncon est negatif -> on retire la derniere particule (jamais l'ancre)
	while (Web.WristRestLength < 0.0 && Web.WebParticles.Num() > 1)
	{
		Web.WebParticles.Pop(EAllowShrinking::No);
		Web.WristRestLength += L0;
	}
	Web.WristRestLength = FMath::Max(Web.WristRestLength, 0.0);
}

// ---------------------------------------------------------------------------
//  Contraintes (XPBD)
// ---------------------------------------------------------------------------

void SolveDistanceConstraint(FKiWebParticle& A, FKiWebParticle& B, double RestLength, double AlphaTilde, double& Lambda)
{
	const double WSum = static_cast<double>(A.InvMass) + B.InvMass;
	if (WSum + AlphaTilde <= 0.0)
	{
		return;
	}
	const FVector Delta = A.CurrentLocationOfParticle - B.CurrentLocationOfParticle;
	const double Length = Delta.Size();
	if (Length < KINDA_SMALL_NUMBER)
	{
		return;
	}
	const double Error = Length - RestLength;
	const FVector Normal = Delta / Length;

	const double DeltaLambda = (-Error - AlphaTilde * Lambda) / (WSum + AlphaTilde);
	Lambda += DeltaLambda;

	A.CurrentLocationOfParticle += Normal * (A.InvMass * DeltaLambda);
	B.CurrentLocationOfParticle -= Normal * (B.InvMass * DeltaLambda);
}

void SolvePinConstraint(FKiWebParticle& P, const FVector& PinLocation, double RestLength)
{
	if (P.InvMass <= 0.f)
	{
		return;
	}
	const FVector Delta = PinLocation - P.CurrentLocationOfParticle;
	const double Length = Delta.Size();

	// UNILATERALE : une toile retient, elle ne pousse pas.
	if (Length <= RestLength || Length < KINDA_SMALL_NUMBER)
	{
		return;
	}
	P.CurrentLocationOfParticle += (Delta / Length) * (Length - RestLength);
}

void SolveContactConstraint(FKiWebParticle& P, double Radius)
{
	if (!P.bHasContact || P.InvMass <= 0.f)
	{
		return;
	}
	const double Constraint = FVector::DotProduct(P.ContactNormal, P.CurrentLocationOfParticle - P.ContactPoint) - Radius;
	if (Constraint < 0.0)
	{
		P.CurrentLocationOfParticle -= Constraint * P.ContactNormal;
	}
}

void SolveConstraints(FKiWeb& Web, IKiWebEnvironment& Env, double Dt, const FKiWebSimSettings& S)
{
	TArray<FKiWebParticle>& P = Web.WebParticles;
	const int32 Num = P.Num();
	const double Rest = Web.ParticleRestLength;

	// Pendant le vol de la pointe, le troncon poignet -> derniere particule est de la toile qui SORT : non contraint.
	const bool bWristConstraint = Web.IsHeld() && Web.WebState != EKiWebState::Traveling && Num > 0;
	const FVector Wrist = bWristConstraint ? Env.GetWristLocation(Web.Arm) : FVector::ZeroVector;

	const bool bEndPinned = Web.IsAttached() && Num > 1 && P[0].InvMass <= 0.f;
	const bool bStartPinned = Web.IsStartPinned() && Num > 1 && P[Num - 1].InvMass <= 0.f;

	const double AlphaTilde = S.WebCompliance / (Dt * Dt);
	Web.SegmentLambdas.Init(0.0, FMath::Max(0, Num - 1));

	// La toile tenue est celle qu'on regarde : precision maximale. Les autres sont nombreuses : moins d'iterations.
	const int32 Iterations = FMath::Max(1, Web.IsHeld() ? S.SolverIterations : S.IdleSolverIterations);
	for (int32 It = 0; It < Iterations; ++It)
	{
		// Sens alterne : l'information se propage plus vite le long de la corde.
		if ((It & 1) == 0)
		{
			for (int32 i = 0; i < Num - 1; ++i)
			{
				SolveDistanceConstraint(P[i], P[i + 1], Rest, AlphaTilde, Web.SegmentLambdas[i]);
			}
		}
		else
		{
			for (int32 i = Num - 2; i >= 0; --i)
			{
				SolveDistanceConstraint(P[i], P[i + 1], Rest, AlphaTilde, Web.SegmentLambdas[i]);
			}
		}
		// Contraintes a longue portee (LRA) : une particule ne peut pas etre plus loin d'un bout fixe que
		// la longueur de toile qui l'en separe. Sans elles, Gauss-Seidel avec peu d'iterations laisse une longue
		// toile s'etirer (x1,05 a x1,30 mesure) et vibrer sans jamais s'endormir. Avec elles, une toile tendue
		// est droite, et une toile molle garde sa longueur. Cout : une passe de plus par iteration.
		if (bEndPinned)
		{
			const FVector Anchor = P[0].CurrentLocationOfParticle;
			for (int32 i = 1; i < Num; ++i)
			{
				SolvePinConstraint(P[i], Anchor, i * Rest);
			}
		}
		if (bStartPinned)
		{
			const FVector StartPin = P[Num - 1].CurrentLocationOfParticle;
			for (int32 i = 0; i < Num - 1; ++i)
			{
				SolvePinConstraint(P[i], StartPin, (Num - 1 - i) * Rest);
			}
		}
		else if (bWristConstraint)
		{
			for (int32 i = 0; i < Num; ++i)
			{
				SolvePinConstraint(P[i], Wrist, (Num - 1 - i) * Rest + Web.WristRestLength);
			}
		}
		// Contacts en dernier : une toile un peu etiree se voit moins qu'une toile qui traverse le sol.
		for (FKiWebParticle& Particle : P)
		{
			SolveContactConstraint(Particle, S.WebRadius);
		}
	}
}

void ApplyFriction(FKiWeb& Web, const FKiWebSimSettings& S)
{
	for (FKiWebParticle& P : Web.WebParticles)
	{
		if (P.bHasContact && P.InvMass > 0.f)
		{
			const FVector Displacement = P.CurrentLocationOfParticle - P.PreviousLocationOfParticle;
			const FVector Tangential = Displacement - FVector::DotProduct(Displacement, P.ContactNormal) * P.ContactNormal;
			P.CurrentLocationOfParticle -= Tangential * S.WebFriction;
		}
	}
}

// ---------------------------------------------------------------------------
//  Deroule : depuis le poignet (premier tir) et derriere le bout B (toile A -> B)
// ---------------------------------------------------------------------------

void FillFromWrist(FKiWeb& Web, IKiWebEnvironment& Env, double Dt)
{
	if (Web.WebState != EKiWebState::Traveling || !Web.IsHeld() || Web.WebParticles.Num() == 0 || Dt <= KINDA_SMALL_NUMBER)
	{
		return;
	}

	const double Spacing = Web.ParticleRestLength;
	const FVector WristPosition = Env.GetWristLocation(Web.Arm);
	const FVector WristVelocity = Env.GetHolderVelocity();

	// COPIE volontaire : Add() peut reallouer le tableau.
	const FKiWebParticle LastParticle = Web.WebParticles.Last();
	const FVector LastPosition = LastParticle.CurrentLocationOfParticle;
	const FVector LastVelocity = (LastParticle.CurrentLocationOfParticle - LastParticle.PreviousLocationOfParticle) / Dt;

	const FVector ToWrist = WristPosition - LastPosition;
	const double InitialGap = ToWrist.Size();
	if (InitialGap <= Spacing)
	{
		return;
	}
	const FVector Direction = ToWrist / InitialGap;

	double Gap = InitialGap;
	int32 EmittedCount = 0;
	while (Gap > Spacing && Web.WebParticles.Num() < Web.MaxParticleNumber)
	{
		++EmittedCount;
		const double DistanceFromLast = EmittedCount * Spacing;
		const FVector NewPosition = LastPosition + Direction * DistanceFromLast;
		const double T = DistanceFromLast / InitialGap;
		const FVector NewVelocity = FMath::Lerp(LastVelocity, WristVelocity, T);

		FKiWebParticle NewParticle;
		NewParticle.CurrentLocationOfParticle = NewPosition;
		NewParticle.PreviousLocationOfParticle = NewPosition - NewVelocity * Dt;
		NewParticle.InvMass = 1.0f;
		Web.WebParticles.Add(NewParticle);

		Gap -= Spacing;
	}
}

void FillBehindStartTip(FKiWeb& Web, double Dt)
{
	if (!Web.bStartTraveling || Web.WebParticles.Num() < 2 || Dt <= KINDA_SMALL_NUMBER)
	{
		return;
	}

	const double Spacing = Web.ParticleRestLength;
	const int32 TipIndex = Web.WebParticles.Num() - 1;

	// COPIES : Insert() peut reallouer et decaler le tableau.
	const FKiWebParticle Tip = Web.WebParticles[TipIndex];
	const FKiWebParticle Behind = Web.WebParticles[TipIndex - 1];

	const FVector ToTip = Tip.CurrentLocationOfParticle - Behind.CurrentLocationOfParticle;
	const double InitialGap = ToTip.Size();
	if (InitialGap <= Spacing)
	{
		return;
	}
	const FVector Direction = ToTip / InitialGap;
	const FVector BehindVelocity = (Behind.CurrentLocationOfParticle - Behind.PreviousLocationOfParticle) / Dt;

	double Gap = InitialGap;
	int32 EmittedCount = 0;
	while (Gap > Spacing && Web.WebParticles.Num() < Web.MaxParticleNumber)
	{
		++EmittedCount;
		const double DistanceFromBehind = EmittedCount * Spacing;
		const FVector NewPosition = Behind.CurrentLocationOfParticle + Direction * DistanceFromBehind;
		const FVector NewVelocity = FMath::Lerp(BehindVelocity, Web.StartTipVelocity, DistanceFromBehind / InitialGap);

		FKiWebParticle NewParticle;
		NewParticle.CurrentLocationOfParticle = NewPosition;
		NewParticle.PreviousLocationOfParticle = NewPosition - NewVelocity * Dt;
		NewParticle.InvMass = 1.0f;

		// Toujours juste AVANT le bout qui vole : l'ordre reste ancre A ... -> bout B.
		Web.WebParticles.Insert(NewParticle, Web.WebParticles.Num() - 1);
		Gap -= Spacing;
	}
}

// ---------------------------------------------------------------------------
//  Resistance et sommeil
// ---------------------------------------------------------------------------

void MeasureTension(FKiWeb& Web, double Dt, const FKiWebSimSettings& S)
{
	// XPBD : lambda est l'impulsion de position de la contrainte sur ce pas ;
	// force = lambda * masse / dt^2 (kg.cm/s^2), / 100 pour des Newtons.
	double MaxLambda = 0.0;
	for (const double L : Web.SegmentLambdas)
	{
		MaxLambda = FMath::Max(MaxLambda, FMath::Abs(L));
	}
	const double InternalN = MaxLambda * S.ParticleMassKg / (Dt * Dt) / 100.0;

	// Le personnage pese bien plus que la toile : c'est lui qui la met a l'epreuve.
	const double RawN = FMath::Max(InternalN, Web.PawnTensionN);

	// Lissage exponentiel : le pic d'une frame quand la toile rattrape le personnage (36 kN mesures pour
	// 100 kg, contre 4 kN pendant le balancement) ne casse rien ; une charge qui DURE, si.
	const double Alpha = 1.0 - FMath::Exp(-Dt / FMath::Max(S.TensionFilterTime, 0.001));
	Web.FilteredTensionN += (RawN - Web.FilteredTensionN) * Alpha;
	Web.LastTensionMag = Web.FilteredTensionN;

	if (Web.FilteredTensionN > Web.BreakForceN)
	{
		Web.OverloadTime += Dt;
		if (Web.OverloadTime >= S.BreakHoldTime)
		{
			Web.bBreakRequested = true;
		}
	}
	else
	{
		Web.OverloadTime = FMath::Max(0.0, Web.OverloadTime - Dt);
	}
}

void UpdateSleep(FKiWeb& Web, double Dt, const FKiWebSimSettings& S)
{
	// Jamais endormie : tenue (le poignet bouge), en vol, ou chargee par un personnage.
	const bool bEligible = !Web.IsHeld() && Web.WebState != EKiWebState::Traveling && !Web.bStartTraveling && Web.PawnTensionN <= 0.0;
	if (!bEligible)
	{
		Web.CalmSteps = 0;
		Web.RecheckStepsLeft = 0;
		return;
	}

	// Controle d'une toile qui dormait : a-t-elle BOUGE depuis qu'elle s'est endormie ?
	// On compare un deplacement, pas une vitesse : le petit fremissement du solveur (~5 cm/s, mesure)
	// ne deplace rien en moyenne, alors qu'une toile dont le support a disparu tombe de ~5 cm en 0,1 s.
	if (Web.RecheckStepsLeft > 0)
	{
		if (--Web.RecheckStepsLeft > 0)
		{
			return;
		}
		const double WakeSq = FMath::Square(S.RecheckWakeDistance);
		for (const FKiWebParticle& P : Web.WebParticles)
		{
			if (P.InvMass > 0.f && FVector::DistSquared(P.CurrentLocationOfParticle, P.SleepLocation) > WakeSq)
			{
				Web.CalmSteps = 0;   // elle bouge vraiment : elle reste eveillee
				return;
			}
		}
		// Rien n'a bouge : retour exact a la position de sommeil (le fremissement ne s'accumule pas d'un controle a l'autre).
		for (FKiWebParticle& P : Web.WebParticles)
		{
			if (P.InvMass > 0.f)
			{
				P.CurrentLocationOfParticle = P.SleepLocation;
			}
		}
		PutToSleep(Web, S);
		return;
	}

	const double MaxDispSq = FMath::Square(S.SleepSpeed * Dt);
	for (const FKiWebParticle& P : Web.WebParticles)
	{
		if (P.InvMass > 0.f && FVector::DistSquared(P.CurrentLocationOfParticle, P.PreviousLocationOfParticle) > MaxDispSq)
		{
			Web.CalmSteps = 0;
			return;
		}
	}
	if (++Web.CalmSteps >= S.SleepSteps)
	{
		PutToSleep(Web, S);
	}
}

// ---------------------------------------------------------------------------
//  Le pas complet
// ---------------------------------------------------------------------------

void StepWeb(FKiWeb& Web, IKiWebEnvironment& Env, const FKiWebSimSettings& S, double Dt, const FVector& Gravity)
{
	if (Web.WebParticles.Num() == 0)
	{
		return;
	}

	// 1) Les ancres mobiles avancent, meme pendant le sommeil : c'est ce qui reveille la toile.
	const bool bAnchorMoved = UpdateMovingAnchors(Web, Env);

	if (Web.bSleeping)
	{
		if (bAnchorMoved)
		{
			WakeWeb(Web);
		}
		else
		{
			Web.SleepRecheckTimer -= Dt;
			if (Web.SleepRecheckTimer > 0.0)
			{
				return;   // endormie : aucun calcul
			}
			// Controle : quelques pas ; si rien n'a bouge (le decor sous elle est toujours la), elle se rendort.
			Web.bSleeping = false;
			Web.CalmSteps = 0;
			Web.RecheckStepsLeft = FMath::Max(1, S.RecheckSteps);
		}
	}

	// 2) Ordre : vols -> Verlet -> contacts -> molette -> contraintes -> frottement -> deroule -> tension.
	//    Le deroule en DERNIER mesure l'ecart reel apres resolution.
	if (Web.WebState == EKiWebState::Traveling)
	{
		AdvanceTip(Web, Env, Dt);
	}
	if (Web.bStartTraveling)
	{
		AdvanceStartTip(Web, Dt, S.AnchoredSlack);
	}
	IntegrateParticles(Web, Dt, Gravity, S);
	Env.DetectContacts(Web);
	ReelWebParticles(Web, Env, Dt, S);
	SolveConstraints(Web, Env, Dt, S);
	ApplyFriction(Web, S);
	FillFromWrist(Web, Env, Dt);
	FillBehindStartTip(Web, Dt);
	MeasureTension(Web, Dt, S);
	UpdateSleep(Web, Dt, S);
}

// ---------------------------------------------------------------------------
//  Balancement et rupture
// ---------------------------------------------------------------------------

bool ComputeTether(const FKiWeb& Web, const FKiWebSimSettings& S, FVector& OutPivot, double& OutLength)
{
	const TArray<FKiWebParticle>& P = Web.WebParticles;
	const int32 Num = P.Num();
	if (!Web.ConstrainsPawn() || Num == 0)
	{
		return false;
	}

	// Les particules trop proches du poignet ne comptent pas : sinon, frotter la toile contre un mur
	// juste devant soi ramenerait le pivot dans la main et collerait le personnage au mur.
	const int32 SkipNearWrist = FMath::CeilToInt(S.MinWrapDistance / FMath::Max(Web.ParticleRestLength, 1.0));
	int32 PivotIndex = 0;
	for (int32 i = Num - 1 - SkipNearWrist; i >= 1; --i)
	{
		if (P[i].bHasContact)
		{
			PivotIndex = i;
			break;
		}
	}
	OutPivot = P[PivotIndex].CurrentLocationOfParticle;
	OutLength = (Num - 1 - PivotIndex) * Web.ParticleRestLength + Web.WristRestLength;
	return true;
}

int32 ChooseBreakSegment(const FKiWeb& Web)
{
	const TArray<FKiWebParticle>& P = Web.WebParticles;
	const int32 NumSegments = P.Num() - 1;
	if (NumSegments < 1)
	{
		return INDEX_NONE;
	}

	int32 Best = INDEX_NONE;
	double BestScore = 0.0;
	for (int32 i = 0; i < NumSegments; ++i)
	{
		double Score = Web.SegmentLambdas.IsValidIndex(i) ? FMath::Abs(Web.SegmentLambdas[i]) : 0.0;
		// Une toile cede la ou elle frotte : une arete l'use.
		if (P[i].bHasContact || P[i + 1].bHasContact)
		{
			Score *= 2.0;
		}
		if (Score > BestScore)
		{
			BestScore = Score;
			Best = i;
		}
	}
	// Aucune information (tension entierement portee par le personnage) : au milieu.
	return (Best == INDEX_NONE) ? (NumSegments - 1) / 2 : Best;
}

void SplitAt(FKiWeb& Web, int32 Segment, FKiWeb& OutHandPiece)
{
	TArray<FKiWebParticle>& P = Web.WebParticles;
	const int32 Num = P.Num();
	check(Segment >= 0 && Segment < Num - 1);

	OutHandPiece = FKiWeb();
	OutHandPiece.Arm = Web.Arm;
	OutHandPiece.ParticleRestLength = Web.ParticleRestLength;
	OutHandPiece.MaxParticleNumber = Web.MaxParticleNumber;
	OutHandPiece.MinLength = Web.MinLength;
	OutHandPiece.BreakForceN = Web.BreakForceN;
	OutHandPiece.Start = Web.Start;
	OutHandPiece.bStartTraveling = Web.bStartTraveling;
	OutHandPiece.StartTipVelocity = Web.StartTipVelocity;
	OutHandPiece.WristRestLength = Web.WristRestLength;
	OutHandPiece.End.Type = EKiWebBindingType::None;
	OutHandPiece.WebState = EKiWebState::Loose;

	OutHandPiece.WebParticles.Reserve(Num - Segment - 1);
	for (int32 i = Segment + 1; i < Num; ++i)
	{
		OutHandPiece.WebParticles.Add(P[i]);
	}
	// Le bout coupe est libre, sauf s'il est aussi le bout B epingle (morceau d'une seule particule).
	const bool bSingleStartPinned = (OutHandPiece.WebParticles.Num() == 1 && (OutHandPiece.IsStartPinned() || OutHandPiece.bStartTraveling));
	if (!bSingleStartPinned)
	{
		OutHandPiece.WebParticles[0].InvMass = 1.f;
	}
	OutHandPiece.TargetLength = (OutHandPiece.WebParticles.Num() - 1) * OutHandPiece.ParticleRestLength + OutHandPiece.WristRestLength;

	// Le cote ancre garde [0..Segment] et perd l'attache du poignet.
	P.SetNum(Segment + 1, EAllowShrinking::No);
	Web.Start = FKiEndpoint();
	Web.bStartTraveling = false;
	Web.StartTipVelocity = FVector::ZeroVector;
	Web.WristRestLength = 0.0;
	if (!(Segment == 0 && Web.IsAttached()))
	{
		P.Last().InvMass = 1.f;
	}

	for (FKiWeb* W : { &Web, &OutHandPiece })
	{
		W->LastTensionMag = 0.0;
		W->FilteredTensionN = 0.0;
		W->OverloadTime = 0.0;
		W->bBreakRequested = false;
		W->PawnTensionN = 0.0;
		W->SegmentLambdas.Reset();
		WakeWeb(*W);
	}
}

} // namespace KiWebSim
