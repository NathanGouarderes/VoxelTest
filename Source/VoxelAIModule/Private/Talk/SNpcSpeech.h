#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "UObject/WeakObjectPtr.h"

class UNpcTalkSubsystem;
class STextBlock;
class SWidget;

// PNJ, phase 8D : ce que le joueur entend, ecrit au-dessus de la tete de celui qui parle (VoxelAI.Subtitles).
class SNpcSpeech : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SNpcSpeech) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs, UNpcTalkSubsystem* InTalk);
	virtual void Tick(const FGeometry& Geometry, const double CurrentTime, const float DeltaTime) override;

private:
	static constexpr int32 MaxBubbles = 3;
	struct FBubble { TSharedPtr<SWidget> Box; TSharedPtr<STextBlock> Text; FVector2D At = FVector2D::ZeroVector; };
	TWeakObjectPtr<UNpcTalkSubsystem> Talk;
	FBubble Bubbles[MaxBubbles];
	TSharedPtr<SWidget> Bottom;
	TSharedPtr<STextBlock> BottomText;
};
