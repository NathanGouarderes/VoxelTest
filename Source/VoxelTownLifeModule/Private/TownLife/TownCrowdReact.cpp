// =====================================================================
//  VIE DES VILLES, phase 7 : les REACTIONS de la foule (suite de TownCrowd.cpp).
//
//  L'emploi du temps dit ou chacun DEVRAIT etre (meme reponse partout). Une reaction l'en ecarte un moment :
//   - il pleut : ceux qui flanent (enfants, clients, buveurs en terrasse, voisins qui discutent) s'abritent derriere la
//     porte la plus proche ; sous une forte pluie, paysans et marchands aussi. Les gardes et les passants continuent ;
//   - un danger (explosion, terrain creuse par un coup) : on court vers une porte a l'abri du danger, on y attend, puis
//     on revient. Un garde ne fuit pas : il s'arrete et regarde ;
//   - un joueur ou un autre habitant sur son chemin : on fait un pas de cote, et on regarde le joueur qui s'approche.
//
//  Une reaction a un etat (contrairement au reste) : elle est propre a chaque machine et jamais repliquee. Elle part
//  d'evenements que toutes les machines recoivent (meteo, terrain creuse), donc elles montrent a peu pres la meme scene.
//  Elle finit toujours par rendre l'habitant a son emploi du temps : un trajet interrompu reprend ou il s'etait arrete
//  (FTrip::Pause).
// =====================================================================
#include "TownLife/TownCrowd.h"

#include "TownLife/TownSchedule.h"
#include "VoxelTownLifeModule.h"
#include "ChunckManager.h"
#include "Settlement/FSettlementPlan.h"
#include "Weather/WeatherClientComponent.h"
#include "Weather/WeatherRenderSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

using namespace SettlementHash;

static TAutoConsoleVariable<int32> CVarTownLifeReact(
	TEXT("TownLife.React"), 1,
	TEXT("Vie des villes : 1 = les habitants reagissent (pluie, danger, joueur proche), 0 = ils suivent seulement leur emploi du temps."));

namespace
{
	// Pluie (mm/h) : seuils d'entree et de sortie differents, pour ne pas hesiter autour d'une valeur.
	constexpr float WetOnMmH = 0.8f;
	constexpr float WetOffMmH = 0.4f;
	constexpr float HeavyOnMmH = 6.f;
	constexpr float HeavyOffMmH = 4.f;
	constexpr float SnowWeight = 0.3f;          // la neige mouille moins : il en faut trois fois plus
	constexpr float RainDelayS = 12.f;          // chacun se decide entre 0 et 12 s (ils ne partent pas tous d'un coup)
	constexpr double RainOldS = 15.0;           // pluie plus ancienne : celui qu'on decouvre dehors est deja a l'abri

	constexpr float RunCmS = 380.f;             // fuite
	constexpr float HurryCmS = 230.f;           // vers un abri, sous la pluie
	constexpr float StrollCmS = 140.f;          // retour
	constexpr double DangerMemoryS = 2.0;       // apres, l'evenement ne fait plus fuir personne de nouveau
	constexpr double ShelterMinCm = 4500.0;     // portes cherchees jusqu'a 45 m
	constexpr double ShelterRouteMaxCm = 12000.0;
	constexpr double OpenFleeCm = 2000.0;       // pas de porte proche : 20 m droit a l'oppose du danger
	constexpr double PathBudgetS = 0.001;       // recherches de chemin : 1 ms par image au plus (au moins une)
	constexpr float RejoinCm = 40.f;            // assez pres de sa place : l'ecart restant se referme tout seul

	constexpr float AvoidRadiusCm = 4000.f;     // pas de cote : seulement ceux qu'on voit bien
	constexpr float PlayerCoreCm = 75.f;        // personne a moins de 75 cm du joueur...
	constexpr float PlayerReachCm = 170.f;      // ... et l'on commence a s'ecarter a 1,7 m
	constexpr float PersonalCm = 62.f;          // entre habitants
	constexpr float SidestepCmS = 160.f;
	constexpr float GreetCm = 320.f;            // un habitant arrete regarde le joueur a moins de 3,2 m
	constexpr float MaxHeightGapCm = 250.f;     // joueur au-dessus (vol, toit) : il ne gene personne
	constexpr float TurnDegS = 300.f;

	FVector2D XY(const FVector& V) { return FVector2D(V.X, V.Y); }
	float YawTo(const FVector2D& Dir) { return (float)FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X)); }
}

// ---------------------------------------------------------------------
//  Ce qui se passe autour : pluie et dangers
// ---------------------------------------------------------------------
void ATownCrowdActor::UpdateRain(double Now, double GameSeconds, const FVector& ViewerCm)
{
	if (Now < NextRainReal) return;
	NextRainReal = Now + 0.5;
	UWorld* World = GetWorld();
	FWeatherCell Cell;
	bool bKnown = false;
	// Comme le brouillard : la meteo imposee (Weather.Force), sinon celle recue du serveur.
	if (const UWeatherRenderSubsystem* Render = UWeatherRenderSubsystem::Get(World))
	{
		if (const FWeatherCell* Forced = Render->GetForcedCell())
		{
			Cell = *Forced;
			bKnown = true;
		}
	}
	const APlayerController* PC = World->GetFirstPlayerController();
	if (!bKnown && PC && PC->IsLocalController())
	{
		const UWeatherClientComponent* Comp = PC->FindComponentByClass<UWeatherClientComponent>();
		bKnown = Comp && Comp->HasData() && Comp->SampleAt(ViewerCm, GameSeconds, Cell);
	}
	if (!bKnown) return;   // rien recu : on garde le dernier etat connu

	const float Wet = Cell.PrecipMmH * FMath::Lerp(1.f, SnowWeight, FMath::Clamp(Cell.Snow, 0.f, 1.f));
	const bool bWasWet = bWet, bWasHeavy = bHeavyRain;
	bWet = Wet > (bWet ? WetOffMmH : WetOnMmH);
	bHeavyRain = Wet > (bHeavyRain ? HeavyOffMmH : HeavyOnMmH);
	// Il pleuvait deja avant la premiere mesure : tout le monde est deja a l'abri.
	const double Since = bRainKnown ? Now : Now - 1000.0;
	if (bWet != bWasWet || !bRainKnown) RainChangedReal = Since;
	if (bHeavyRain != bWasHeavy || !bRainKnown) HeavyChangedReal = Since;
	bRainKnown = true;
	if (bWet != bWasWet || bHeavyRain != bWasHeavy)
	{
		UE_LOG(LogTownLife, Log, TEXT("VIE DES VILLES | pluie : %.1f mm/h, %s"), Cell.PrecipMmH,
			bHeavyRain ? TEXT("forte : les paysans et les marchands s'abritent aussi") : bWet ? TEXT("ceux qui flanent s'abritent") : TEXT("finie : ils ressortent"));
	}
}

void ATownCrowdActor::Scare(const FVector& Cm, float RadiusCm)
{
	const double Now = FPlatformTime::Seconds();
	Dangers.RemoveAll([Now](const FDanger& D) { return Now - D.Real > DangerMemoryS; });
	// Un rayon creuse a chaque image : c'est le meme danger tant qu'il reste a peu pres au meme endroit.
	for (const FDanger& D : Dangers)
	{
		if (Now - D.Real < 0.5 && RadiusCm <= D.RadiusCm * 1.2f && FVector::Dist(D.Cm, Cm) < D.RadiusCm * 0.4f) return;
	}
	if (Dangers.Num() >= 16) Dangers.RemoveAt(0);
	Dangers.Add({ Cm, RadiusCm, Now });
}

bool ATownCrowdActor::WantsShelter(const FTownResident& R, ETownActivity Activity, double Now) const
{
	if (!bRainKnown) return false;
	// Qui s'abrite : ceux qui flanent des la pluie, ceux qui travaillent dehors sous une forte pluie, jamais les gardes.
	bool bOnlyHeavy = false;
	switch (Activity)
	{
	case ETownActivity::Work: if (R.Trade == ETownTrade::Guard) return false; bOnlyHeavy = true; break;
	case ETownActivity::Play:
	case ETownActivity::Market:
	case ETownActivity::Chat:
	case ETownActivity::Tavern: break;
	default: return false;
	}
	const bool bRaining = bOnlyHeavy ? bHeavyRain : bWet;
	const double Changed = bOnlyHeavy ? HeavyChangedReal : RainChangedReal;
	// Chacun a son delai, au debut comme a la fin : pendant ce delai, il fait encore comme avant.
	const double Delay = ToFloat01(Hash3(R.Seed, 0x9A13u, 0u)) * RainDelayS;
	return (Now - Changed >= Delay) ? bRaining : !bRaining;
}

// ---------------------------------------------------------------------
//  Chemins de reaction
// ---------------------------------------------------------------------
void ATownCrowdActor::SetPath(FReact& X, const TArray<FVector2D>& Points)
{
	X.Path = Points;
	X.Cum.SetNum(Points.Num());
	X.Cum[0] = 0.f;
	for (int32 k = 1; k < Points.Num(); ++k) X.Cum[k] = X.Cum[k - 1] + (float)FVector2D::Distance(Points[k - 1], Points[k]);
}

bool ATownCrowdActor::FindShelter(const FTownPopulation& Pop, const FSettlementPlan& Plan, double VoxCm, const FVector2D& From,
	const FDanger* Danger, FReact& X) const
{
	// Les portes proches, les meilleures d'abord : pres de lui, et pas plus pres du danger que lui.
	struct FDoor { double Score; FVector2D Cm; };
	TArray<FDoor, TInlineAllocator<32>> Doors;
	const double CellCm = PlaceCellSizeM * 100.0;
	const int32 CX = FMath::FloorToInt32(From.X / CellCm), CY = FMath::FloorToInt32(From.Y / CellCm);
	const double FromDanger = Danger ? FVector2D::Distance(From, XY(Danger->Cm)) : 0.0;
	for (int32 dy = -1; dy <= 1; ++dy)
	{
		for (int32 dx = -1; dx <= 1; ++dx)
		{
			const TArray<int32>* Cell = PlaceCells.Find(FIntPoint(CX + dx, CY + dy));
			if (!Cell) continue;
			for (const int32 p : *Cell)
			{
				const FTownPlace& P = Pop.Places[p];
				if (!P.bIndoor) continue;
				const FVector2D Cm = FVector2D(P.SpotVox.X, P.SpotVox.Y) * VoxCm;
				const double D = FVector2D::Distance(Cm, From);
				if (D > ShelterMinCm) continue;
				double Score = D;
				if (Danger) Score += 2.0 * FMath::Max(0.0, FromDanger - FVector2D::Distance(Cm, XY(Danger->Cm)));
				Doors.Add({ Score, Cm });
			}
		}
	}
	Doors.Sort([](const FDoor& A, const FDoor& B) { return A.Score < B.Score; });

	// En ligne droite si possible ; sinon par les rues jusqu'a la meilleure.
	TArray<FVector2D> Points;
	const int32 N = FMath::Min(Doors.Num(), 6);
	for (int32 k = 0; k < N; ++k)
	{
		if (!TownIdle::IsClearLine(Plan, VoxCm, From, Doors[k].Cm, 60.0)) continue;
		Points = { From, Doors[k].Cm };
		SetPath(X, Points);
		X.bDoor = true;
		return true;
	}
	if (N > 0)
	{
		TArray<FIntVector> Corners;
		const FVector2D To = Doors[0].Cm;
		if (Plan.FindStreetRoute(FIntPoint(FMath::RoundToInt32(From.X / VoxCm), FMath::RoundToInt32(From.Y / VoxCm)),
			FIntPoint(FMath::RoundToInt32(To.X / VoxCm), FMath::RoundToInt32(To.Y / VoxCm)), Corners))
		{
			Points.Add(From);
			for (const FIntVector& C : Corners) Points.Add(FVector2D(C.X, C.Y) * VoxCm);
			Points.Add(To);
			SetPath(X, Points);
			X.bDoor = true;
			if (X.Cum.Last() <= ShelterRouteMaxCm) return true;
		}
	}
	X.Path.Reset();
	X.Cum.Reset();
	X.bDoor = false;
	if (!Danger) return false;

	// Aux champs, loin de toute porte : droit a l'oppose du danger, en contournant ce qui gene.
	FVector2D Away = (From - XY(Danger->Cm)).GetSafeNormal();
	if (Away.IsNearlyZero()) Away = FVector2D(1.0, 0.0);
	for (const double Turn : { 0.0, 35.0, -35.0, 70.0, -70.0 })
	{
		const FVector2D To = From + Away.GetRotated(Turn) * OpenFleeCm;
		if (!TownIdle::IsClearLine(Plan, VoxCm, From, To)) continue;
		Points = { From, To };
		SetPath(X, Points);
		return true;
	}
	return false;
}

// ---------------------------------------------------------------------
//  Une image de la reaction d'un habitant
// ---------------------------------------------------------------------
bool ATownCrowdActor::ApplyReaction(const FTownPopulation& Pop, const FSettlementPlan& Plan, const AChunckManager& Manager,
	int32 r, ETownActivity Activity, double Now, float Dt, bool bVisible, FShown& S)
{
	FReact* X = Reacts.Find(r);
	if (CVarTownLifeReact.GetValueOnGameThread() == 0)
	{
		if (X) Reacts.Remove(r);
		return bVisible;
	}
	const FTownResident& R = Pop.Residents[r];
	const double VoxCm = FMath::Max((double)Manager.VoxelSize, 1.0);
	auto CanSearch = [this]() { return PathSeconds < PathBudgetS; };
	auto Search = [&](const FVector2D& From, const FDanger* Danger, FReact& Into)
	{
		const double T0 = FPlatformTime::Seconds();
		const bool bFound = FindShelter(Pop, Plan, VoxCm, From, Danger, Into);
		PathSeconds += FPlatformTime::Seconds() - T0;
		return bFound;
	};

	// ---- 1) Un danger vient d'eclater pres de lui ----
	const double Startle = 0.1 + 0.5 * ToFloat01(Hash3(R.Seed, 0x5CA2u, 0u));   // le temps de comprendre
	const double StayS = 20.0 + 25.0 * ToFloat01(Hash3(R.Seed, 0x5CA2u, 1u));
	const FVector Here = X ? FVector(X->Pos, S.Feet.Z) : S.Feet;
	for (const FDanger& D : Dangers)
	{
		const double Age = Now - D.Real;
		if (Age < Startle || Age > DangerMemoryS || (X && X->ScaredReal >= D.Real)) continue;
		if (!bVisible && !X) continue;                                   // chez lui : il n'en sort pas
		if (FVector::DistSquared(Here, D.Cm) > FMath::Square((double)D.RadiusCm)) continue;
		if (X && X->bDoor)
		{
			// Deja a l'abri, en route pour l'abri ou en revenant : il (re)part s'abriter au meme endroit.
			X->ScaredReal = Now;
			X->Until = Now + StayS;
			if (X->Mode != EReactMode::Wait) { X->Mode = EReactMode::Go; X->Speed = RunCmS; }
			break;
		}
		const bool bGuard = R.Trade == ETownTrade::Guard;
		if (!bGuard && !CanSearch()) break;                              // a l'image suivante
		FReact New;
		New.Pos = XY(Here);
		New.Yaw = S.Yaw;
		New.ScaredReal = Now;
		New.Until = Now + (bGuard ? 12.0 : StayS);
		New.LookAt = XY(D.Cm);
		New.Speed = RunCmS;
		// Un garde, ou quelqu'un qui n'a nulle part ou aller : il reste la et regarde le danger.
		New.Mode = (!bGuard && Search(New.Pos, &D, New)) ? EReactMode::Go : EReactMode::Wait;
		++(bGuard ? Stats.Alerted : Stats.Fled);
		X = &Reacts.Add(r, MoveTemp(New));
		break;
	}

	// ---- 2) La pluie ----
	const bool bShelter = bVisible && !S.bWalking && WantsShelter(R, Activity, Now);
	if (!X && bShelter)
	{
		FReact New;
		New.Pos = XY(S.Feet);
		New.Yaw = S.Yaw;
		New.Speed = HurryCmS;
		if (!LastSeen.Contains(r) && Now - RainChangedReal > RainOldS)
		{
			// On le decouvre alors qu'il pleut depuis un moment : il est deja a l'abri. Son chemin sera cherche a la sortie.
			New.Mode = EReactMode::Wait;
			New.bDoor = true;
			Reacts.Add(r, MoveTemp(New));
			++Stats.Sheltered;
			return false;
		}
		if (CanSearch() && Now >= NextShelterTry.FindRef(r))
		{
			if (Search(New.Pos, nullptr, New))
			{
				New.Mode = EReactMode::Go;
				X = &Reacts.Add(r, MoveTemp(New));
				++Stats.Sheltered;
			}
			else
			{
				NextShelterTry.Add(r, Now + 20.0);   // aucune porte proche : il reste sous la pluie
			}
		}
	}
	if (!X) return bVisible;

	// ---- 3) Ou en est-il ? ----
	const FVector2D Before = X->Pos;
	float FaceYaw = X->Yaw;
	auto At = [X](float Along) -> FVector2D
	{
		int32 k = 0;
		while (k + 2 < X->Path.Num() && X->Cum[k + 1] < Along) ++k;
		const float Seg = X->Cum[k + 1] - X->Cum[k];
		return FMath::Lerp(X->Path[k], X->Path[k + 1], Seg > 0.f ? FMath::Clamp((Along - X->Cum[k]) / Seg, 0.f, 1.f) : 1.f);
	};
	switch (X->Mode)
	{
	case EReactMode::Go:
		X->Along = FMath::Min(X->Along + X->Speed * Dt, X->Cum.Last());
		X->Pos = At(X->Along);
		if (X->Along >= X->Cum.Last()) X->Mode = EReactMode::Wait;
		break;

	case EReactMode::Wait:
		if (X->bDoor && !bVisible)
		{
			Reacts.Remove(r);   // son emploi du temps le met a l'interieur : la reaction n'a plus d'objet
			return false;
		}
		if (!X->bDoor) FaceYaw = YawTo(X->LookAt - X->Pos);
		if (Now < X->Until || (X->bDoor && bShelter)) break;
		if (X->bDoor && X->Path.Num() == 0)
		{
			// Il etait a l'abri avant qu'on le voie : par quelle porte sort-il ?
			if (!CanSearch()) return false;
			if (!Search(XY(S.Feet), nullptr, *X))
			{
				Reacts.Remove(r);
				return bVisible;
			}
			X->Along = X->Cum.Last();
			X->Pos = X->Path.Last();
		}
		X->Mode = EReactMode::Back;
		if (X->Path.Num() > 1) FaceYaw = YawTo(X->Path.Last(1) - X->Path.Last());   // il sort deja tourne vers la rue
		break;

	case EReactMode::Back:
	{
		if (!bVisible)
		{
			if (!X->bDoor) { Reacts.Remove(r); return false; }
			X->Mode = EReactMode::Go;   // l'emploi du temps le met a l'interieur : il y retourne par la meme porte
			X->Speed = StrollCmS;
			break;
		}
		if (X->Along > 0.f && X->Path.Num() > 1)
		{
			X->Along = FMath::Max(X->Along - StrollCmS * Dt, 0.f);
			X->Pos = At(X->Along);
			break;
		}
		// Le bout du chemin : sa place a pu changer un peu (il fait sa ronde, il joue). Il la rejoint.
		const FVector2D Gap = XY(S.Feet) - X->Pos;
		const float Left = (float)Gap.Size();
		if (Left <= RejoinCm)
		{
			FSeen& Seen = LastSeen.FindOrAdd(r);   // l'ecart qui reste se referme en quelques dixiemes de seconde
			Seen.Offset = -Gap;
			Reacts.Remove(r);
			return true;
		}
		X->Pos += Gap / Left * FMath::Min(Left, FMath::Max(StrollCmS, S.SpeedCmS + 60.f) * Dt);
		break;
	}
	}

	if (X->Mode == EReactMode::Wait && X->bDoor) return false;   // derriere la porte

	// ---- 4) Ce qu'on voit ----
	const FVector2D Moved = X->Pos - Before;
	const float Step = (float)Moved.Size();
	const bool bMoving = Step > 0.05f && Dt > 0.f;
	if (bMoving) FaceYaw = YawTo(Moved);
	X->Yaw = FaceYaw;
	X->Walked += Step;
	S.Feet = FVector(X->Pos.X, X->Pos.Y, GroundZ(Manager, X->Pos));
	S.Yaw = FaceYaw;
	S.SpeedCmS = bMoving ? Step / Dt : 0.f;
	S.Step = X->Walked / 70.f * UE_PI;
	S.bWalking = bMoving;
	S.bLate = false;
	S.bReacting = true;
	S.bScared = X->ScaredReal > 0.0;
	S.bFleeing = X->Mode == EReactMode::Go;
	S.DangerCm = X->LookAt;
	return true;
}

// ---------------------------------------------------------------------
//  Pas de cote, regards, et rotation en douceur
// ---------------------------------------------------------------------
void ATownCrowdActor::SettleShown(const FSettlementPlan& Plan, double VoxCm, float Dt, const TArray<FVector>& PlayersCm)
{
	const bool bReact = CVarTownLifeReact.GetValueOnGameThread() != 0;
	TArray<int32, TInlineAllocator<128>> Near;
	for (int32 i = 0; i < Shown.Num(); ++i)
	{
		if (bReact && Shown[i].Dist < AvoidRadiusCm) Near.Add(i);
	}

	// Les ecarts voulus se calculent sur les places SANS ecart : ils ne dependent pas de l'image precedente, donc
	// personne ne tremble.
	TArray<FVector2D, TInlineAllocator<128>> Push;
	Push.Init(FVector2D::ZeroVector, Near.Num());
	for (int32 a = 0; a < Near.Num(); ++a)
	{
		const FShown& A = Shown[Near[a]];
		for (int32 b = a + 1; b < Near.Num(); ++b)
		{
			const FShown& B = Shown[Near[b]];
			const double DX = A.Feet.X - B.Feet.X, DY = A.Feet.Y - B.Feet.Y;
			const double D2 = DX * DX + DY * DY;
			if (D2 >= PersonalCm * PersonalCm) continue;
			const double D = FMath::Sqrt(D2);
			// Exactement au meme endroit : une direction tiree de leurs numeros.
			const double Ang = ToFloat01(Hash3((uint32)A.Resident, (uint32)B.Resident, 3u)) * UE_DOUBLE_TWO_PI;
			const FVector2D Dir = D > 1.0 ? FVector2D(DX, DY) / D : FVector2D(FMath::Cos(Ang), FMath::Sin(Ang));
			Push[a] += Dir * (0.5 * (PersonalCm - D));
			Push[b] -= Dir * (0.5 * (PersonalCm - D));
		}
	}
	TArray<float, TInlineAllocator<128>> Greet;   // direction du joueur a regarder ; MAX_flt : aucun
	Greet.Init(MAX_flt, Near.Num());
	for (int32 a = 0; a < Near.Num(); ++a)
	{
		const FShown& A = Shown[Near[a]];
		for (const FVector& P : PlayersCm)
		{
			if (FMath::Abs(P.Z - A.Feet.Z) > MaxHeightGapCm) continue;
			const FVector2D From = XY(A.Feet) - XY(P);
			const double D = From.Size();
			if (D < GreetCm && !A.bReacting) Greet[a] = YawTo(-From);
			if (D >= PlayerReachCm) continue;
			const FVector2D Dir = D > 1.0 ? From / D : FVector2D(1.0, 0.0);
			// De 0..1,7 m a 0,75..1,7 m : personne ne reste dans le joueur, et l'ecart s'ouvre peu a peu.
			Push[a] += Dir * (PlayerCoreCm + D * (PlayerReachCm - PlayerCoreCm) / PlayerReachCm - D);
		}
		if (Push[a].SizeSquared() > 25.0 && TownIdle::IsOutside(Plan, VoxCm, XY(A.Feet), 15.0)
			&& !TownIdle::IsOutside(Plan, VoxCm, XY(A.Feet) + Push[a], 15.0))
		{
			Push[a] = FVector2D::ZeroVector;   // il ne recule pas dans un mur
		}
	}

	Stats.NearPlayerM = -1.f;
	int32 n = 0;
	for (int32 i = 0; i < Shown.Num(); ++i)
	{
		FShown& S = Shown[i];
		FVector2D Want = FVector2D::ZeroVector;
		float Look = MAX_flt;
		if (n < Near.Num() && Near[n] == i)
		{
			Want = Push[n];
			Look = Greet[n];
			++n;
		}
		const FSeen* Prev = LastSeen.Find(S.Resident);
		const FVector2D Old = Prev ? Prev->Offset : FVector2D::ZeroVector;
		FVector2D Delta = Want - Old;
		const double Max = SidestepCmS * Dt;
		if (Delta.SizeSquared() > Max * Max) Delta = Delta.GetSafeNormal() * Max;
		S.Offset = Old + Delta;
		S.Feet.X += S.Offset.X;
		S.Feet.Y += S.Offset.Y;
		for (const FVector& P : PlayersCm)
		{
			const float M = (float)FVector2D::Distance(XY(S.Feet), XY(P)) / 100.f;
			if (M < 10.f && FMath::Abs(P.Z - S.Feet.Z) <= MaxHeightGapCm && (Stats.NearPlayerM < 0.f || M < Stats.NearPlayerM)) Stats.NearPlayerM = M;
		}
		const bool bStill = S.SpeedCmS <= 5.f;
		if (bStill && Look != MAX_flt) S.Yaw = Look;
		if (bStill && Dt > 0.f && Delta.Size() / Dt > 25.0) S.SpeedCmS = (float)(Delta.Size() / Dt);   // il fait vraiment un pas
		// Tourner prend du temps (deja affiche a l'image precedente : il part de son regard d'alors).
		if (Prev && Prev->bValid) S.Yaw = FMath::FixedTurn(Prev->Yaw, S.Yaw, TurnDegS * Dt);
	}
}
