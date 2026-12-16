#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "TownLife/TownGesture.h"
#include "TownAnimInstance.generated.h"

class UAnimSequence;

// =====================================================================
//  L'animation d'un habitant proche, entierement en C++ (pas de graphe) : fondu entre arret, marche et course, puis le
//  geste par-dessus (TownGesture.h). Les noms d'os sont ceux du mannequin d'Unreal ; un os absent est ignore.
//  Le calcul de la pose se fait hors du fil principal, comme toutes les animations d'Unreal.
// =====================================================================
UCLASS(Transient, NotBlueprintable)
class VOXELTOWNLIFEMODULE_API UTownAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	static constexpr int32 NumClips = 3;   // arret, marche, course

	void SetClips(UAnimSequence* Idle, UAnimSequence* Walk, UAnimSequence* Run, float InMeshYaw);
	// Nouvel habitant : pas de fondu depuis le precedent. Start01 : ou commencent ses animations.
	void Restart(float InStart01);
	// A chaque image : quelle animation, a quelle cadence, et le geste (deja adouci).
	void SetPose(int32 InClip, float InRate, const FTownGesturePose& InGesture);

protected:
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;

private:
	UPROPERTY() TObjectPtr<UAnimSequence> Clips[NumClips];
	float Weights[NumClips] = { 1.f, 0.f, 0.f };
	double Times[NumClips] = { 0.0, 0.0, 0.0 };
	int32 Clip = 0;
	float Rate = 1.f;
	float Start01 = 0.f;
	float MeshYaw = -90.f;
	FTownGesturePose Gesture;
};
