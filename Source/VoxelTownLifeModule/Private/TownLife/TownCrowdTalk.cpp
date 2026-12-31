#include "TownLife/TownCrowd.h"

#include "ChunckManager.h"
#include "Sim/SimTalkView.h"
#include "TownLife/TownCharacterSet.h"
#include "Components/SkeletalMeshComponent.h"
#include "HAL/PlatformTime.h"

// =====================================================================
//  PNJ, phase 8D : les habitants du village simule qui se parlent.
//
//  La vue (Sim/SimTalkView.h) dit qui, ou et quand ; TalkView::PoseAt en deduit ou est chacun a cet instant. Ici on ne fait
//  que prendre deux personnages dans la reserve de la foule et les placer. Celui qui parle bouge les mains, l'autre ecoute ;
//  la tete se tourne tout de suite vers l'autre, le corps suit.
// =====================================================================
void ATownCrowdActor::UpdateSimTalks(const TArray<FSimTalkView>& Talks, const AChunckManager& Manager, double GameSeconds, double TimeScale, const TArray<FVector>& ViewersCm)
{
	const double NowReal = FPlatformTime::Seconds();
	const float Dt = TalkLastReal > 0.0 ? (float)FMath::Clamp(NowReal - TalkLastReal, 0.0, 0.25) : 0.f;
	TalkLastReal = NowReal;
	constexpr double RadiusCm = 15000.0;
	struct FPick { const FSimTalkerView* Who = nullptr; TalkView::FPose Pose; FVector2D Other = FVector2D::ZeroVector; };
	TMap<uint32, FPick> Picks;
	if (Characters && ViewersCm.Num() > 0)
	{
		for (const FSimTalkView& V : Talks)
		{
			for (int32 w = 0; w < 2; ++w)
			{
				if (V.Who[w].In.Num() == 1) { continue; }        // a l'interieur : TownCrowdInside.cpp
				FPick Pick;
				if (!TalkView::PoseAt(V, w, GameSeconds, TimeScale, Pick.Pose)) { continue; }
				double Dist = TNumericLimits<double>::Max();
				for (const FVector& E : ViewersCm) { Dist = FMath::Min(Dist, FVector2D::Distance(Pick.Pose.Cm, FVector2D(E))); }
				if (Dist > RadiusCm) { continue; }
				Pick.Who = &V.Who[w];
				Pick.Other = V.Who[1 - w].In.Num() > 0 ? V.Who[1 - w].In.Last() : Pick.Pose.Cm;
				Picks.Add(Pick.Who->Npc, Pick);
			}
		}
	}
	for (auto It = TalkBodies.CreateIterator(); It; ++It)
	{
		if (Picks.Contains(It.Key())) { continue; }
		GiveBack(It.Value());
		TalkFeet.Remove(It.Key());
		It.RemoveCurrent();
	}
	const double Real = GameSeconds / FMath::Max(TimeScale, 1.0);
	for (const TPair<uint32, FPick>& Pair : Picks)
	{
		const FPick& Pick = Pair.Value;
		TObjectPtr<ATownResidentActor>& Actor = TalkBodies.FindOrAdd(Pair.Key);
		if (!Actor)
		{
			Actor = TakeActor(Pick.Who->Sex == ENpcSex::Female);
			if (!Actor) { TalkBodies.Remove(Pair.Key); continue; }
			Actor->Assign(INDEX_NONE, Pick.Who->Look, (float)Pick.Who->HeightCm, ClothFor(ETownTrade::Peasant), Characters->ClothSlot);
		}
		FTownAct Act;
		if (Pick.Pose.bTalking)
		{
			Act.Gesture = Pick.Pose.bSpeaking ? ETownGesture::Speak : ETownGesture::Listen;
			Act.bLook = true;
			Act.LookAt = FVector(Pick.Other, GroundZ(Manager, Pick.Other) + 155.0);
		}
		const FVector Feet(Pick.Pose.Cm.X, Pick.Pose.Cm.Y, GroundZ(Manager, Pick.Pose.Cm));
		Actor->Place(Feet, Pick.Pose.Yaw, Pick.Pose.SpeedCmS, Act, Real, Dt);
		TalkFeet.Add(Pair.Key, FVector(Feet.X, Feet.Y, Feet.Z + Pick.Who->HeightCm));
	}
}

bool ATownCrowdActor::GetTalkerHead(uint32 Npc, FVector& OutCm) const
{
	const FVector* Head = TalkFeet.Find(Npc);
	if (!Head) { Head = InsideHeads.Find(Npc); }
	if (!Head) { Head = GatherLeads.Find(Npc); }
	if (Head) { OutCm = *Head; }
	return Head != nullptr;
}
