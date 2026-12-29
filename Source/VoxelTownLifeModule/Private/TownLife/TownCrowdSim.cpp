#include "TownLife/TownCrowd.h"

#include "ChunckManager.h"
#include "Sim/SimFieldView.h"
#include "Settlement/SettlementTypes.h"
#include "TownLife/TownCharacterSet.h"
#include "Components/SkeletalMeshComponent.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"

// =====================================================================
//  PNJ, phase 5 : les paysans du VILLAGE SIMULE, au travail dans leurs champs.
//
//  Qui travaille, ou, a quelle vitesse : la vue des champs (Sim/SimFieldView.h), la meme sur toutes les machines.
//  Ou il se tient : au passage en cours de sa sole, la ou le travail en est a cet instant de l'horloge ; le premier
//  arrive mene, les autres suivent dans les passages juste faits. Le geste est celui de l'etape.
//  Un joueur qui arrive voit donc le bon paysan, au bon sillon, avec le bon geste : rien n'est garde d'une image a l'autre
//  que le personnage lui-meme.
// =====================================================================

static TAutoConsoleVariable<float> CVarSimWorkersRadius(
	TEXT("TownLife.SimWorkersRadius"), 150.f,
	TEXT("Village simule : distance (metres) jusqu'ou ses paysans au travail sont dessines."));
static TAutoConsoleVariable<int32> CVarSimWorkersMax(
	TEXT("TownLife.SimWorkersMax"), 40,
	TEXT("Village simule : nombre maximal de paysans au travail dessines (les plus proches). 0 : aucun."));

namespace
{
	// Noms prefixes "SimWorker" : uniques dans le build unity.
	struct FSimWorkerPose
	{
		FVector2D Cm = FVector2D::ZeroVector;
		float Yaw = 0.f;
		float SpeedCmS = 0.f;          // au sol, en temps reel
		ETownGesture Gesture = ETownGesture::None;
	};

	ETownGesture SimWorkerGesture(EFarmStep Step)
	{
		switch (Step)
		{
		case EFarmStep::Manure:  return ETownGesture::Sow;    // le fumier se jette a la fourche, comme la semence a la volee
		case EFarmStep::Sow:     return ETownGesture::Sow;
		case EFarmStep::Harrow:  return ETownGesture::Weed;   // petits coups au ras du sol
		case EFarmStep::Weed:    return ETownGesture::Weed;
		case EFarmStep::Glean:   return ETownGesture::Weed;   // courbe, on ramasse les epis oublies
		case EFarmStep::Harvest: return ETownGesture::Reap;
		default:                 return ETownGesture::Hoe;    // labour, battage, defrichement
		}
	}

	float SimWorkerYaw(const FVector2D& Dir) { return (float)FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X)); }

	// Ou se tient le paysan numero Worker de la vue a l'instant T. Faux si sa parcelle n'est pas (encore) dans la vue.
	bool SimWorkerPoseAt(const FSimFieldView& View, int32 Worker, double T, double TimeScale, FSimWorkerPose& Out)
	{
		const FSimFieldWorkerView& W = View.Workers[Worker];
		const int32 p = FieldView::FindParcel(View, W.Place);
		if (p == INDEX_NONE) return false;
		const FSimFieldParcelView& P = View.Parcels[p];
		const FieldView::FRows R = FieldView::SoleRows(P, W.Sole);
		if (R.Rows <= 0 || R.LengthCm <= 0.0) return false;
		int32 Count = 0;
		const int32 Rank = FieldView::RankAt(View, Worker, T, Count);
		const double Scale = FMath::Max(TimeScale, 1.0);
		Out.Gesture = SimWorkerGesture(W.Step);

		if (FieldView::WorksRows(W.Step) && P.Soles[W.Sole].Step == W.Step)
		{
			// Le travail en est la : passage Front, FrontCm de fait. Vitesse : tout ce que les presents font ensemble.
			const double Done = FieldView::DoneAt(View, p, W.Sole, T);
			int32 Front = 0;
			double FrontCm = 0.0;
			FieldView::Frontier(R, Done, Front, FrontCm);
			double Rates = 0.0;
			for (const FSimFieldWorkerView& X : View.Workers)
			{
				if (X.Place == W.Place && X.Sole == W.Sole && T >= (double)X.Arrive && T < (double)X.End) Rates += X.Rate;
			}
			const double CmPerRealS = Rates / FieldView::Million / 60.0 * R.Passes() * R.LengthCm * Scale;
			const bool bDone = Done >= 1.0;
			const int32 Pass = FMath::Max(Front - Rank, 0);           // les suivants, dans les passages juste faits
			double Along = FrontCm;
			const bool bWalks = W.Step == EFarmStep::Sow || W.Step == EFarmStep::Manure;
			if (bDone)
			{
				Out.SpeedCmS = 0.f;
			}
			else if (bWalks)
			{
				Out.SpeedCmS = (float)CmPerRealS;                    // a la volee : on seme en marchant
			}
			else
			{
				// A la houe ou a la faucille : il travaille sur place, puis fait un pas quand ce qu'il a devant lui est fait.
				constexpr double StepCm = 60.0, StepRealS = 0.8;
				const double Share = FMath::Clamp(StepRealS * CmPerRealS / StepCm, 0.05, 1.0);   // part du temps a marcher
				const double K = FMath::FloorToDouble(FrontCm / StepCm), In = FrontCm / StepCm - K;
				Along = (K + FMath::SmoothStep(1.0 - Share, 1.0, In)) * StepCm;
				Out.SpeedCmS = In > 1.0 - Share ? (float)(CmPerRealS / Share) : 0.f;
			}
			const bool bReturn = FieldView::IsReturnPass(Pass);
			const double AlongAbs = bReturn ? R.LengthCm - Along : Along;
			// Sur un passage d'un sillon, il marche dans la raie, a cote du sillon qu'il travaille.
			const double Row = FieldView::PassMiddleRow(R, Pass) - (R.Pass == 1 ? 0.5 : 0.0);
			Out.Cm = FieldView::RowPoint(R, Row, AlongAbs);
			FVector2D Look = R.Along * (bReturn ? -1.0 : 1.0);
			if (!bWalks && Out.SpeedCmS <= 0.f && R.Pass == 1) Look += R.Across * 0.7;   // a l'ouvrage, il se tourne a demi vers son sillon
			Out.Yaw = SimWorkerYaw(Look);
			return true;
		}

		// Battre, defricher, ou une etape qui n'a pas encore commence ici : un coin de la sole, chacun a sa place.
		const uint32 Spot = SettlementHash::Hash3(W.Npc, (uint32)(W.Arrive / 60), 0xF1A1u);
		const bool bThresh = W.Step == EFarmStep::Thresh;
		const double Row = bThresh ? 1.0 + 2.0 * Rank : SettlementHash::ToFloat01(Spot) * (R.Rows - 1);
		const double Along = bThresh ? 200.0 : SettlementHash::ToFloat01(SettlementHash::Hash3(Spot, 1u, 0u)) * R.LengthCm;
		Out.Cm = FieldView::RowPoint(R, Row, Along);
		Out.Yaw = SimWorkerYaw(R.Across) + 180.f * SettlementHash::ToFloat01(SettlementHash::Hash3(Spot, 2u, 0u));
		Out.SpeedCmS = 0.f;
		return true;
	}
}

void ATownCrowdActor::UpdateSimWorkers(const FSimFieldView& View, const AChunckManager& Manager, double GameSeconds, double TimeScale, const TArray<FVector>& ViewersCm)
{
	const double NowReal = FPlatformTime::Seconds();
	const float Dt = SimLastReal > 0.0 ? (float)FMath::Clamp(NowReal - SimLastReal, 0.0, 0.25) : 0.f;
	SimLastReal = NowReal;
	const int32 MaxShown = CVarSimWorkersMax.GetValueOnGameThread();
	if (!Characters || ViewersCm.Num() == 0 || MaxShown <= 0)
	{
		ReleaseSimWorkers();
		return;
	}

	// Les paysans au champ a cet instant, pres d'un point de vue : les plus proches d'abord.
	struct FPick { int32 Worker = 0; double Dist = 0.0; FSimWorkerPose Pose; };
	TArray<FPick> Picks;
	const double Radius = 100.0 * CVarSimWorkersRadius.GetValueOnGameThread();
	for (int32 w = 0; w < View.Workers.Num(); ++w)
	{
		const FSimFieldWorkerView& W = View.Workers[w];
		if (GameSeconds < (double)W.Arrive || GameSeconds >= (double)W.End) continue;
		if (TalkBodies.Contains(W.Npc)) continue;                      // phase 8D : il parle a quelqu'un, il est dessine la-bas
		FPick Pick;
		Pick.Worker = w;
		if (!SimWorkerPoseAt(View, w, GameSeconds, TimeScale, Pick.Pose)) continue;
		Pick.Dist = TNumericLimits<double>::Max();
		for (const FVector& V : ViewersCm) Pick.Dist = FMath::Min(Pick.Dist, FVector2D::Distance(Pick.Pose.Cm, FVector2D(V)));
		if (Pick.Dist <= Radius) Picks.Add(Pick);
	}
	Picks.Sort([&View](const FPick& A, const FPick& B)
		{ return A.Dist != B.Dist ? A.Dist < B.Dist : View.Workers[A.Worker].Npc < View.Workers[B.Worker].Npc; });
	if (Picks.Num() > MaxShown) Picks.SetNum(MaxShown);

	// Ceux qui ne sont plus au champ, ou trop loin, rendent leur personnage.
	TSet<uint32> Keep;
	for (const FPick& Pick : Picks) Keep.Add(View.Workers[Pick.Worker].Npc);
	for (auto It = SimBodies.CreateIterator(); It; ++It)
	{
		if (Keep.Contains(It.Key())) continue;
		GiveBack(It.Value());
		It.RemoveCurrent();
	}

	const double Real = GameSeconds / FMath::Max(TimeScale, 1.0);
	for (const FPick& Pick : Picks)
	{
		const FSimFieldWorkerView& W = View.Workers[Pick.Worker];
		TObjectPtr<ATownResidentActor>& Actor = SimBodies.FindOrAdd(W.Npc);
		if (!Actor)
		{
			Actor = TakeActor(W.Sex == ENpcSex::Female);
			if (!Actor)
			{
				SimBodies.Remove(W.Npc);
				continue;
			}
			// Pas un habitant de la foule : INDEX_NONE. Sa graine d'apparence : le meme visage a chaque visite.
			Actor->Assign(INDEX_NONE, W.Look, (float)W.HeightCm, ClothFor(ETownTrade::Peasant), Characters->ClothSlot);
		}
		FTownAct Act;
		Act.Gesture = Pick.Pose.Gesture;
		const FVector Feet(Pick.Pose.Cm.X, Pick.Pose.Cm.Y, GroundZ(Manager, Pick.Pose.Cm));
		Actor->Place(Feet, Pick.Pose.Yaw, Pick.Pose.SpeedCmS, Act, Real, Dt);
	}
}

int32 ATownCrowdActor::NumSimWomenShown() const
{
	int32 Women = 0;
	for (const TPair<uint32, TObjectPtr<ATownResidentActor>>& Pair : SimBodies)
	{
		Women += Characters && Pair.Value && Pair.Value->GetBody()->GetSkeletalMeshAsset() == Characters->Female.Mesh ? 1 : 0;
	}
	return Women;
}

void ATownCrowdActor::ReleaseSimWorkers()
{
	for (const TPair<uint32, TObjectPtr<ATownResidentActor>>& Pair : SimBodies) GiveBack(Pair.Value);
	SimBodies.Reset();
}

void ATownCrowdActor::GiveBack(ATownResidentActor* Actor)
{
	if (!Actor) return;
	// Le sexe d'un personnage se lit a son maillage, comme dans ReleaseAllAnimated.
	const bool bFemale = Characters && Actor->GetBody()->GetSkeletalMeshAsset() == Characters->Female.Mesh;
	Actor->Release();
	(bFemale ? FreeWomen : FreeMen).Add(Actor);
}

bool ATownCrowdActor::GetSimWorkerPose(const FSimFieldView& View, int32 Worker, double GameSeconds, double TimeScale, FVector2D& OutCm, float& OutYaw)
{
	FSimWorkerPose Pose;
	if (!View.Workers.IsValidIndex(Worker) || !SimWorkerPoseAt(View, Worker, GameSeconds, TimeScale, Pose)) return false;
	OutCm = Pose.Cm;
	OutYaw = Pose.Yaw;
	return true;
}
