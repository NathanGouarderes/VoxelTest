// =====================================================================
//  VIE DES VILLES, phase 8 : quel GESTE fait chaque habitant proche, et qui il regarde (suite de TownCrowd.cpp).
//
//  Le geste se deduit de ce qu'il fait deja (lieu, metier, trajet, reaction) : rien de neuf a decider ni a repliquer.
//  Les conversations aussi : parmi ceux qu'on voit ensemble, celui qui parle est tire du lieu et de l'heure, donc le
//  meme sur toutes les machines qui voient ce groupe ; les autres tournent la tete vers lui.
//  Seul le salut au joueur a un etat (Greetings) : il est propre a cette machine.
// =====================================================================
#include "TownLife/TownCrowd.h"

#include "TownLife/TownSchedule.h"
#include "TownLife/TownFields.h"
#include "VoxelTownLifeModule.h"
#include "Settlement/FSettlementPlan.h"
#include "HAL/IConsoleManager.h"

using namespace SettlementHash;

static TAutoConsoleVariable<int32> CVarTownLifeGestures(
	TEXT("TownLife.Gestures"), 1,
	TEXT("Vie des villes : 1 = les personnages proches font des gestes (parler, becher, boire, saluer...), 0 = marche et arret seulement."));

static TAutoConsoleVariable<int32> CVarTownLifeForceGesture(
	TEXT("TownLife.ForceGesture"), -1,
	TEXT("Vie des villes (debug) : impose ce geste a tous ceux qui sont arretes (numero dans ETownGesture : 1 parle, 2 ecoute, 3 beche, 6 alerte, 10 peur, 12 salut...). -1 : non."));

namespace
{
	constexpr float ActRadiusCm = 7500.f;        // au-dela, ce sont des silhouettes
	constexpr double TurnS = 5.5;                // duree d'une prise de parole
	constexpr double LookPlayerCm = 500.0;       // on regarde le joueur a moins de 5 m...
	constexpr double WaveMaxCm = 650.0;          // ... et on peut le saluer entre 1,2 et 6,5 m
	constexpr double WaveMinCm = 120.0;
	constexpr double WaveS = 1.9;
	constexpr double WaveAgainS = 50.0;
	constexpr float WaveChance = 0.45f;
	constexpr double PassCm = 380.0;             // deux passants qui se croisent se regardent
	constexpr double EyesCm = 155.0;

	FVector EyesOf(const FVector& Feet) { return Feet + FVector(0.0, 0.0, EyesCm); }
	FVector2D HeadingOf(float Yaw) { const float A = FMath::DegreesToRadians(Yaw); return FVector2D(FMath::Cos(A), FMath::Sin(A)); }
}

void ATownCrowdActor::ChooseActs(const FTownPopulation& Pop, double Real, double Now, const TArray<FVector>& PlayersCm)
{
	if (CVarTownLifeGestures.GetValueOnGameThread() == 0) return;

	TMap<int32, TArray<int32, TInlineAllocator<8>>> Talks;   // lieu -> ceux qui y discutent (indices dans Shown)
	TArray<int32, TInlineAllocator<64>> Passers;
	for (int32 i = 0; i < Shown.Num(); ++i)
	{
		FShown& S = Shown[i];
		if (S.Dist > ActRadiusCm) continue;
		const FTownResident& R = Pop.Residents[S.Resident];
		const bool bMoving = S.SpeedCmS > 5.f;
		// L'outil du metier : au travail, et sur le chemin pour y aller ou en revenir.
		const bool bTool = R.Work != INDEX_NONE && (S.Place == R.Work || S.TripTo == R.Work || S.TripFrom == R.Work);

		if (S.bReacting)
		{
			if (R.Trade == ETownTrade::Guard)
			{
				if (S.bScared && !bMoving)
				{
					S.Act.bLook = true;
					S.Act.LookAt = FVector(S.DangerCm, S.Feet.Z + 100.0);
				}
				if (bTool) S.Act.Gesture = S.bScared && !bMoving ? ETownGesture::SpearReady : ETownGesture::Spear;
			}
			else if (S.bScared && !bMoving) S.Act.Gesture = ETownGesture::Cower;
			else if (!S.bScared && S.bFleeing && ToFloat01(Hash3(R.Seed, 0xC0FEu, 0u)) < 0.6f) S.Act.Gesture = ETownGesture::CoverHead;
			continue;
		}
		if (R.Trade == ETownTrade::Guard && bTool) S.Act.Gesture = ETownGesture::Spear;
		else if (R.Trade == ETownTrade::Peasant && bTool && Pop.Places[R.Work].Field != INDEX_NONE)
		{
			if (S.Place == R.Work) S.Act.Gesture = S.FieldGesture;
			else
			{
				// En chemin : l'outil du jour. Le soir d'une moisson de cereales, il rentre une gerbe ; s'il a seme, les mains vides.
				const FTownPlace& At = Pop.Places[R.Work];
				const FTownStripState St = TownFields::StateOf(Pop.Fields[At.Field], At.Strip, Pop.UsersOfPlace[R.Work].Num(), Real * FMath::Max(Pop.TimeScale, 1.0));
				const bool bHome = S.TripFrom == R.Work;
				if (St.Work == ETownFieldWork::Plough || St.Work == ETownFieldWork::Grow) S.Act.Gesture = ETownGesture::HoeCarry;
				else if (St.Work == ETownFieldWork::Reap && bHome && TownFields::IsGrain(St.Crop)) S.Act.Gesture = ETownGesture::SheafCarry;
				else if (S.bWalking) Passers.Add(i);
			}
		}
		else if (S.Place == INDEX_NONE) { if (S.bWalking) Passers.Add(i); }
		else if (S.Place == R.Gather || Pop.Places[S.Place].bIndoor)
		{
			S.Act.bMug = Pop.Places[S.Place].bIndoor;   // dehors devant une porte : la terrasse d'une taverne
			S.Act.Gesture = ETownGesture::Listen;
			Talks.FindOrAdd(S.Place).Add(i);
		}
		else if (bMoving) {}
		else if (R.Trade == ETownTrade::Child) S.Act.Gesture = ETownGesture::Pant;
		else if (S.Place == R.Work && R.Trade == ETownTrade::Merchant) S.Act.Gesture = ETownGesture::Sell;
		else if (S.Place == R.Market) S.Act.Gesture = ETownGesture::Browse;
	}

	// Conversations : un seul parle, les autres l'ecoutent.
	for (TPair<int32, TArray<int32, TInlineAllocator<8>>>& T : Talks)
	{
		TArray<int32, TInlineAllocator<8>>& Who = T.Value;
		const int32 Num = Who.Num();
		if (Num < 2) continue;
		Who.Sort([this](int32 A, int32 B) { return Shown[A].Resident < Shown[B].Resident; });
		const double U = Real / TurnS + ToFloat01(Hash3((uint32)T.Key, 0x7A1Cu, 0u));
		const uint32 Turn = (uint32)(int64)FMath::FloorToDouble(U);
		const int32 Speaker = (int32)(Hash3((uint32)T.Key, Turn, 0x7A1Du) % (uint32)Num);
		// Il s'adresse a l'un, puis a un autre.
		const uint32 Half = FMath::Frac(U) < 0.5 ? 0u : 1u;
		const int32 To = (Speaker + 1 + (int32)(Hash3((uint32)T.Key, Turn, 0x7A1Eu + Half) % (uint32)(Num - 1))) % Num;
		for (int32 k = 0; k < Num; ++k)
		{
			FShown& S = Shown[Who[k]];
			if (k == Speaker) S.Act.Gesture = ETownGesture::Speak;
			S.Act.bLook = true;
			S.Act.LookAt = EyesOf(Shown[Who[k == Speaker ? To : Speaker]].Feet);
		}
	}

	// Deux passants qui se croisent : un regard.
	for (int32 a = 0; a < Passers.Num(); ++a)
	{
		for (int32 b = a + 1; b < Passers.Num(); ++b)
		{
			FShown& A = Shown[Passers[a]];
			FShown& B = Shown[Passers[b]];
			const FVector2D AB(B.Feet.X - A.Feet.X, B.Feet.Y - A.Feet.Y);
			if (AB.SizeSquared() > PassCm * PassCm) continue;
			const FVector2D HA = HeadingOf(A.Yaw), HB = HeadingOf(B.Yaw);
			if ((HA | HB) > -0.3 || (HA | AB) < 0.0 || (HB | -AB) < 0.0) continue;   // pas face a face
			A.Act.bLook = B.Act.bLook = true;
			A.Act.LookAt = EyesOf(B.Feet);
			B.Act.LookAt = EyesOf(A.Feet);
		}
	}

	// Le joueur passe avant tout le reste (sauf une frayeur) : on le regarde, et certains le saluent.
	for (FShown& S : Shown)
	{
		if (S.bReacting || S.Dist > ActRadiusCm) continue;
		for (const FVector& P : PlayersCm)
		{
			const FVector2D To(P.X - S.Feet.X, P.Y - S.Feet.Y);
			const double D = To.Size();
			if (D > WaveMaxCm || FMath::Abs(P.Z - S.Feet.Z) > 250.0) continue;
			const bool bAhead = (HeadingOf(S.Yaw) | To) > 0.25 * D;
			if (D < LookPlayerCm && bAhead)
			{
				S.Act.bLook = true;
				S.Act.LookAt = P + FVector(0.0, 0.0, 60.0);
			}
			// Les deux mains prises (houe, lance) : un regard suffit.
			const bool bFree = S.Act.Gesture != ETownGesture::Hoe && S.Act.Gesture != ETownGesture::HoeCarry && S.Act.Gesture < ETownGesture::Sow && S.Act.Gesture != ETownGesture::Spear
				&& S.Act.Gesture != ETownGesture::Pant && S.Act.Gesture != ETownGesture::Speak;
			FGreeting& G = Greetings.FindOrAdd(S.Resident);
			if (bFree && bAhead && D > WaveMinCm && Now >= G.NextTry)
			{
				const bool bWave = ToFloat01(Hash3(Pop.Residents[S.Resident].Seed, (uint32)(int64)Now, 0x3A1Eu)) < WaveChance;
				G.NextTry = Now + WaveAgainS;
				if (bWave)
				{
					G.WaveUntil = Now + WaveS;
					++Stats.Waved;
				}
			}
			if (bFree && Now < G.WaveUntil)
			{
				S.Act.Gesture = ETownGesture::Wave;
				S.Act.bLook = true;
				S.Act.LookAt = P + FVector(0.0, 0.0, 60.0);
			}
		}
	}
	if (Greetings.Num() > 2000) Greetings.Reset();

	const int32 Forced = CVarTownLifeForceGesture.GetValueOnGameThread();
	if (Forced >= 0 && Forced <= (int32)ETownGesture::SheafCarry)
	{
		for (FShown& S : Shown)
		{
			if (S.SpeedCmS <= 5.f) S.Act.Gesture = (ETownGesture)Forced;
		}
	}
}
