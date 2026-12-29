#include "SNpcSpeech.h"
#include "Talk/NpcTalkSubsystem.h"
#include "TownLife/TownCrowd.h"
#include "TownLife/TownLifeSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SConstraintCanvas.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

static TAutoConsoleVariable<int32> CVarSubtitles(TEXT("VoxelAI.Subtitles"), 1,
	TEXT("Ce que disent les habitants : 0 = rien, 1 = au-dessus des tetes, 2 = aussi en bas de l'ecran, avec le nom."));

void SNpcSpeech::Construct(const FArguments& InArgs, UNpcTalkSubsystem* InTalk)
{
	Talk = InTalk;
	SetVisibility(EVisibility::HitTestInvisible);          // ne prend jamais un clic
	const TSharedRef<SConstraintCanvas> Canvas = SNew(SConstraintCanvas);
	auto MakeBox = [](TSharedPtr<STextBlock>& OutText, int32 Size, float Wrap)
	{
		return SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.6f))
			.Padding(FMargin(10.f, 6.f))
			.Visibility(EVisibility::Collapsed)
			[
				SAssignNew(OutText, STextBlock)
				.Font(FCoreStyle::GetDefaultFontStyle("Regular", Size))
				.ColorAndOpacity(FLinearColor::White)
				.Justification(ETextJustify::Center)
				.WrapTextAt(Wrap)
			];
	};
	for (int32 i = 0; i < MaxBubbles; ++i)
	{
		FBubble* B = &Bubbles[i];
		const TSharedRef<SBorder> Box = MakeBox(B->Text, 13, 340.f);
		B->Box = Box;
		Canvas->AddSlot()
			.Anchors(FAnchors(0.f, 0.f))
			.Alignment(FVector2D(0.5, 1.0))                 // le bas de la bulle est au-dessus de la tete
			.AutoSize(true)
			.Offset(TAttribute<FMargin>::CreateLambda([this, i]() { return FMargin((float)Bubbles[i].At.X, (float)Bubbles[i].At.Y, 0.f, 0.f); }))
			[ Box ];
	}
	const TSharedRef<SBorder> Low = MakeBox(BottomText, 16, 760.f);
	Bottom = Low;
	ChildSlot
	[
		SNew(SOverlay)
		+ SOverlay::Slot() [ Canvas ]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(FMargin(0.f, 0.f, 0.f, 70.f)) [ Low ]
	];
}

void SNpcSpeech::Tick(const FGeometry& Geometry, const double CurrentTime, const float DeltaTime)
{
	SCompoundWidget::Tick(Geometry, CurrentTime, DeltaTime);
	const UNpcTalkSubsystem* T = Talk.Get();
	const UWorld* World = T ? T->GetWorld() : nullptr;
	const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	const UTownLifeSubsystem* Town = World ? UTownLifeSubsystem::Get(World) : nullptr;
	const ATownCrowdActor* Crowd = Town ? Town->GetCrowd() : nullptr;
	const int32 Mode = CVarSubtitles.GetValueOnGameThread();
	int32 Used = 0;
	FString Below;
	if (PC && Crowd && Mode > 0)
	{
		int32 SizeX = 0, SizeY = 0;
		PC->GetViewportSize(SizeX, SizeY);
		const FVector2D Local = Geometry.GetLocalSize();
		for (const FSpokenLine& S : T->GetSpoken())
		{
			// « Un joueur n'entend que ce qu'il voit » : pas de personnage dessine sur cette machine, pas de texte.
			FVector Head;
			if (Used >= MaxBubbles || !Crowd->GetTalkerHead(S.Npc, Head)) { continue; }
			if (Mode >= 2) { Below += (Below.IsEmpty() ? TEXT("") : TEXT("\n")) + S.Speaker + TEXT(" : ") + S.Text; }
			FVector2D Pixel;
			if (SizeX <= 0 || SizeY <= 0 || !UGameplayStatics::ProjectWorldToScreen(PC, Head + FVector(0.0, 0.0, 22.0), Pixel, false)) { continue; }   // derriere la camera
			FBubble& B = Bubbles[Used++];
			B.At = FVector2D(Pixel.X * Local.X / SizeX, Pixel.Y * Local.Y / SizeY);
			B.Text->SetText(FText::FromString(S.Text));
			B.Text->SetFont(FCoreStyle::GetDefaultFontStyle(S.bLow ? "Italic" : "Regular", 13));
			B.Box->SetVisibility(EVisibility::HitTestInvisible);
		}
	}
	for (int32 i = Used; i < MaxBubbles; ++i) { Bubbles[i].Box->SetVisibility(EVisibility::Collapsed); }
	Bottom->SetVisibility(Below.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible);
	if (!Below.IsEmpty()) { BottomText->SetText(FText::FromString(Below)); }
}
