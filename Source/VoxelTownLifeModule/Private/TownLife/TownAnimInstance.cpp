#include "TownLife/TownAnimInstance.h"

#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "AnimationRuntime.h"
#include "BonePose.h"
#include "TwoBoneIK.h"

namespace
{
	constexpr float FadeS = 0.2f;        // fondu entre arret, marche et course
	constexpr float PalmCm = 9.f;        // du poignet au creux de la main
	constexpr float CurlDeg = 58.f;      // flexion de chaque phalange, main fermee

	constexpr int32 NumSpine = 4;
	const FName SpineNames[NumSpine] = { "spine_01", "spine_02", "spine_03", "spine_04" };
	const FName LegNames[2][3] = { { "thigh_r", "calf_r", "foot_r" }, { "thigh_l", "calf_l", "foot_l" } };
	constexpr float SeatCm = 45.f;       // le tabouret (TownCrowdInside.cpp)
	const FName NeckNames[2] = { "neck_01", "head" };
	const FName ArmNames[2][3] = { { "upperarm_r", "lowerarm_r", "hand_r" }, { "upperarm_l", "lowerarm_l", "hand_l" } };
	const TCHAR* FingerNames[4] = { TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky") };
}

struct FTownAnimProxy : public FAnimInstanceProxy
{
	explicit FTownAnimProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	// Copie faite sur le fil principal (NativeUpdateAnimation), lue pendant le calcul de la pose.
	const UAnimSequence* Clips[UTownAnimInstance::NumClips] = {};
	float Weights[UTownAnimInstance::NumClips] = {};
	double Times[UTownAnimInstance::NumClips] = {};
	float MeshYaw = -90.f;
	FTownGesturePose Gesture;

	virtual bool Evaluate(FPoseContext& Output) override
	{
		float Sum = 0.f;
		for (int32 k = 0; k < UTownAnimInstance::NumClips; ++k)
		{
			if (Weights[k] <= 0.001f || !Clips[k]) continue;
			const FAnimExtractContext Extract(Times[k], false, {}, true);
			if (Sum <= 0.f)
			{
				FAnimationPoseData Data(Output);
				Clips[k]->GetAnimationPose(Data, Extract);
			}
			else
			{
				FPoseContext Other(Output), Mixed(Output);
				FAnimationPoseData OtherData(Other), MixedData(Mixed);
				const FAnimationPoseData OutputData(Output);
				Clips[k]->GetAnimationPose(OtherData, Extract);
				FAnimationRuntime::BlendTwoPosesTogether(OutputData, OtherData, Sum / (Sum + Weights[k]), MixedData);
				Output = Mixed;
			}
			Sum += Weights[k];
		}
		if (Sum <= 0.f)
		{
			Output.ResetToRefPose();
			return true;
		}
		ApplyGesture(Output);
		return true;
	}

private:
	// Os utiles, cherches par leur nom une fois par maillage (indices dans le squelette de reference).
	TWeakObjectPtr<const USkeletalMesh> CachedFor;
	int32 Pelvis = INDEX_NONE, Legs[2][3];
	int32 Spine[NumSpine], Neck[2], Arms[2][3], Fingers[2][4][3];

	void CacheIndices(const FBoneContainer& Bones)
	{
		const USkeletalMesh* Mesh = Bones.GetSkeletalMeshAsset();
		if (CachedFor == Mesh && Mesh) return;
		CachedFor = Mesh;
		auto Find = [&Bones](const FName& Name) { return Bones.GetPoseBoneIndexForBoneName(Name); };
		for (int32 k = 0; k < NumSpine; ++k) Spine[k] = Find(SpineNames[k]);
		for (int32 k = 0; k < 2; ++k) Neck[k] = Find(NeckNames[k]);
		Pelvis = Find("pelvis");
		for (int32 s = 0; s < 2; ++s)
		{
			for (int32 k = 0; k < 3; ++k) Legs[s][k] = Find(LegNames[s][k]);
			for (int32 k = 0; k < 3; ++k) Arms[s][k] = Find(ArmNames[s][k]);
			for (int32 f = 0; f < 4; ++f)
			{
				for (int32 j = 0; j < 3; ++j) Fingers[s][f][j] = Find(FName(*FString::Printf(TEXT("%s_0%d_%s"), FingerNames[f], j + 1, s == 0 ? TEXT("r") : TEXT("l"))));
			}
		}
	}

	void ApplyGesture(FPoseContext& Output)
	{
		const FTownGesturePose& G = Gesture;
		const bool bBody = FMath::Abs(G.Bend) > 0.1f || FMath::Abs(G.Twist) > 0.1f || FMath::Abs(G.HeadYaw) > 0.1f || FMath::Abs(G.HeadPitch) > 0.1f;
		const bool bHands = G.HandAlpha[0] > 0.01f || G.HandAlpha[1] > 0.01f;
		if (!bBody && !bHands && G.Sit <= 0.01f) return;

		const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
		CacheIndices(Bones);
		auto Compact = [&Bones](int32 MeshIndex)
		{
			return MeshIndex == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(MeshIndex));
		};

		// Le repere du corps vu depuis le maillage (il regarde vers +Y chez les mannequins d'Unreal).
		const FQuat ToMesh = FRotator(0.f, -MeshYaw, 0.f).Quaternion();
		const FVector Fwd = ToMesh.GetForwardVector();
		const FVector Right = ToMesh.GetRightVector();
		const FVector Up = FVector::UpVector;

		FCSPose<FCompactPose> CS;
		CS.InitPose(Output.Pose);

		// Du bassin vers la tete : un os n'est lu qu'une fois ses parents poses.
		auto Turn = [&CS](FCompactPoseBoneIndex Bone, const FQuat& By)
		{
			if (Bone == INDEX_NONE) return;
			FTransform Xf = CS.GetComponentSpaceTransform(Bone);
			Xf.SetRotation((By * Xf.GetRotation()).GetNormalized());
			CS.SetComponentSpaceTransform(Bone, Xf);
		};
		// Assis : le bassin descend sur le siege, les pieds restent au sol, un peu devant. Avant tout le reste : le dos suit.
		const FCompactPoseBoneIndex Hip = Compact(Pelvis);
		if (G.Sit > 0.01f && Hip != INDEX_NONE)
		{
			FTransform P = CS.GetComponentSpaceTransform(Hip);
			FVector At = P.GetLocation();
			At.Z = FMath::Lerp(At.Z, (double)SeatCm + 12.0, (double)G.Sit);
			P.SetLocation(At);
			CS.SetComponentSpaceTransform(Hip, P);
			for (int32 s = 0; s < 2; ++s)
			{
				const FCompactPoseBoneIndex L0 = Compact(Legs[s][0]), L1 = Compact(Legs[s][1]), L2 = Compact(Legs[s][2]);
				if (L0 == INDEX_NONE || L1 == INDEX_NONE || L2 == INDEX_NONE) continue;
				FTransform Thigh = CS.GetComponentSpaceTransform(L0), Knee = CS.GetComponentSpaceTransform(L1), Foot = CS.GetComponentSpaceTransform(L2);
				const FQuat FootTurn = Foot.GetRotation();
				const FVector Ground = Fwd * 44.f + Right * (s == 0 ? 13.f : -13.f) + Up * 9.f;
				const FVector Effector = FMath::Lerp(Foot.GetLocation(), Ground, (double)G.Sit);
				AnimationCore::SolveTwoBoneIK(Thigh, Knee, Foot, Thigh.GetLocation() + Fwd * 80.f + Up * 25.f, Effector, false, 1.0, 1.0);
				Foot.SetRotation(FootTurn);
				CS.SetComponentSpaceTransform(L0, Thigh);
				CS.SetComponentSpaceTransform(L1, Knee);
				CS.SetComponentSpaceTransform(L2, Foot);
			}
		}
		if (bBody)
		{
			const FQuat BackStep = FQuat(Up, FMath::DegreesToRadians(G.Twist / NumSpine)) * FQuat(Right, FMath::DegreesToRadians(G.Bend / NumSpine));
			for (int32 k = 0; k < NumSpine; ++k) Turn(Compact(Spine[k]), BackStep);
			// La tete : moitie par le cou, moitie par elle-meme. Lever = tourner autour de la gauche.
			const FQuat HeadStep = FQuat(Up, FMath::DegreesToRadians(G.HeadYaw * 0.5f)) * FQuat(Right, FMath::DegreesToRadians(-G.HeadPitch * 0.5f));
			for (int32 k = 0; k < 2; ++k) Turn(Compact(Neck[k]), HeadStep);
		}
		for (int32 s = 0; s < 2; ++s)
		{
			const FCompactPoseBoneIndex B0 = Compact(Arms[s][0]), B1 = Compact(Arms[s][1]), B2 = Compact(Arms[s][2]);
			if (G.HandAlpha[s] <= 0.01f || B0 == INDEX_NONE || B1 == INDEX_NONE || B2 == INDEX_NONE) continue;
			FTransform Shoulder = CS.GetComponentSpaceTransform(B0);
			FTransform Elbow = CS.GetComponentSpaceTransform(B1);
			FTransform Hand = CS.GetComponentSpaceTransform(B2);
			const FQuat HandInForearm = Elbow.GetRotation().Inverse() * Hand.GetRotation();
			const FVector Palm = Fwd * G.Hand[s].X + Right * G.Hand[s].Y + Up * G.Hand[s].Z;
			const FVector Wrist = Palm - (Palm - Shoulder.GetLocation()).GetSafeNormal() * PalmCm;
			const FVector Effector = FMath::Lerp(Hand.GetLocation(), Wrist, G.HandAlpha[s]);
			// Le coude part vers l'exterieur, en bas et un peu en arriere.
			const FVector Pole = Shoulder.GetLocation() - Fwd * 15.f + Right * (s == 0 ? 45.f : -45.f) - Up * 45.f;
			AnimationCore::SolveTwoBoneIK(Shoulder, Elbow, Hand, Pole, Effector, false, 1.0, 1.0);
			Hand.SetRotation((Elbow.GetRotation() * HandInForearm).GetNormalized());
			CS.SetComponentSpaceTransform(B0, Shoulder);
			CS.SetComponentSpaceTransform(B1, Elbow);
			CS.SetComponentSpaceTransform(B2, Hand);
		}
		FCSPose<FCompactPose>::ConvertComponentPosesToLocalPosesSafe(CS, Output.Pose);

		for (int32 s = 0; s < 2; ++s)
		{
			const float Curl = G.Grip[s] * G.HandAlpha[s];
			if (Curl <= 0.01f) continue;
			const FQuat Bend(FVector::ZAxisVector, FMath::DegreesToRadians(-CurlDeg * Curl));
			for (int32 f = 0; f < 4; ++f)
			{
				for (int32 j = 0; j < 3; ++j)
				{
					const FCompactPoseBoneIndex B = Compact(Fingers[s][f][j]);
					if (B == INDEX_NONE) continue;
					Output.Pose[B].SetRotation((Output.Pose[B].GetRotation() * Bend).GetNormalized());
				}
			}
		}
	}
};

void UTownAnimInstance::SetClips(UAnimSequence* Idle, UAnimSequence* Walk, UAnimSequence* Run, float InMeshYaw)
{
	Clips[0] = Idle;
	Clips[1] = Walk;
	Clips[2] = Run;
	MeshYaw = InMeshYaw;
}

void UTownAnimInstance::Restart(float InStart01)
{
	Start01 = InStart01;
	Clip = INDEX_NONE;   // le prochain SetPose choisira sans fondu
	Gesture = FTownGesturePose();
}

void UTownAnimInstance::SetPose(int32 InClip, float InRate, const FTownGesturePose& InGesture)
{
	InClip = FMath::Clamp(InClip, 0, NumClips - 1);
	if (Clip == INDEX_NONE)
	{
		for (int32 k = 0; k < NumClips; ++k) Weights[k] = k == InClip ? 1.f : 0.f;
	}
	if (InClip != Clip && Clips[InClip] && (Clip == INDEX_NONE || Weights[InClip] <= 0.f)) Times[InClip] = Start01 * Clips[InClip]->GetPlayLength();
	Clip = InClip;
	Rate = InRate;
	Gesture = InGesture;
}

void UTownAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	FTownAnimProxy& Proxy = GetProxyOnGameThread<FTownAnimProxy>();
	for (int32 k = 0; k < NumClips; ++k)
	{
		Weights[k] = FMath::FInterpConstantTo(Weights[k], k == Clip ? 1.f : 0.f, DeltaSeconds, 1.f / FadeS);
		const float Length = Clips[k] ? Clips[k]->GetPlayLength() : 0.f;
		if (Length > 0.f && Weights[k] > 0.f) Times[k] = FMath::Fmod(Times[k] + DeltaSeconds * (k == 0 ? 1.f : Rate), (double)Length);
		Proxy.Clips[k] = Clips[k];
		Proxy.Weights[k] = Weights[k];
		Proxy.Times[k] = Times[k];
	}
	Proxy.MeshYaw = MeshYaw;
	Proxy.Gesture = Gesture;
}

FAnimInstanceProxy* UTownAnimInstance::CreateAnimInstanceProxy()
{
	return new FTownAnimProxy(this);
}
