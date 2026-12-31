#include "NpcGather.h"

#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Sim/SimFaith.h"
#include "Sim/SimNames.h"
#include "Sim/SimCalendar.h"
#include "Styling/CoreStyle.h"
#include "Talk/NpcTalkSubsystem.h"
#include "UObject/UObjectIterator.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Text/STextBlock.h"

// Phase 11E : la page « ce que j'ai entendu ». Elle rapporte, elle ne corrige pas : vrai ou faux, avec qui l'a dit et quand.
// Elle n'ajoute rien que le joueur n'ait entendu. Deux versions contraires restent cote a cote.
class SNpcHeard : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SNpcHeard) {}
	SLATE_END_ARGS()

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& G, const FKeyEvent& Key) override
	{
		if ((Key.GetKey() == EKeys::Escape || Key.GetKey() == EKeys::N) && Gather.IsValid()) { Gather->TogglePage(); return FReply::Handled(); }
		return SCompoundWidget::OnKeyDown(G, Key);
	}

	void Construct(const FArguments&, UNpcGatherSubsystem* In)
	{
		Gather = In;
		ChildSlot.HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0.02f, 0.018f, 0.015f, 0.93f)).Padding(FMargin(22.f, 16.f))
			[
				SNew(SBox).WidthOverride(860.f).HeightOverride(560.f)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()[ Line(English() ? TEXT("What I have heard") : TEXT("Ce que j'ai entendu"), 18, FLinearColor::White, true) ]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 2.f, 0.f, 8.f)[ Line(English() ? TEXT("True or false: only what was said, who said it, and when.") : TEXT("Vrai ou faux : seulement ce qui a été dit, par qui, et quand."), 11, FLinearColor(0.65f, 0.62f, 0.55f), false) ]
					+ SVerticalBox::Slot().FillHeight(1.f)[ SAssignNew(Rows, SScrollBox) ]
				]
			]
		];
		Fill();
	}

	void Fill()
	{
		if (!Rows.IsValid() || !Gather.IsValid()) { return; }
		Rows->ClearChildren();
		const TArray<FNpcHeardRow>& Page = Gather->GetPage();
		if (Page.Num() == 0) { Add(Line(English() ? TEXT("Nothing yet. Go and listen: a ceremony, an assembly, two people talking.") : TEXT("Rien encore. Va écouter : une cérémonie, une assemblée, deux personnes qui parlent."), 13, FLinearColor(0.8f, 0.8f, 0.8f), false)); return; }
		// Une partie par ecole, dans l'ordre du catalogue ; puis ce que l'on raconte ; puis les assemblees.
		TArray<FString> Schools;
		if (const TSharedPtr<const FSchoolBook> Book = LoadDefaultSchools()) { for (const FSchoolDef& S : Book->List) { Schools.Add(S.Id.ToString()); } }
		const TCHAR* Code = English() ? TEXT("en") : TEXT("fr");
		for (const FString& S : Schools)
		{
			Part(Page, SimNameTextIn(Code, FString::Printf(TEXT("School.%s.The"), *S)), [&S](const FNpcHeardRow& R) { return R.School == S && R.Kind != (uint8)EHeard::Fact && R.Kind != (uint8)EHeard::Assembly; });
		}
		Part(Page, English() ? TEXT("What people say") : TEXT("Ce que l'on raconte"), [](const FNpcHeardRow& R) { return R.Kind == (uint8)EHeard::Fact; });
		Part(Page, English() ? TEXT("At the assembly") : TEXT("À l'assemblée"), [](const FNpcHeardRow& R) { return R.Kind == (uint8)EHeard::Assembly; });
	}

private:
	TWeakObjectPtr<UNpcGatherSubsystem> Gather;
	TSharedPtr<SScrollBox> Rows;

	static bool English() { return UNpcTalkSubsystem::LocalLanguage() == ETalkLanguage::English; }

	static TSharedRef<SWidget> Line(const FString& Text, int32 Size, const FLinearColor& Color, bool bBold)
	{
		return SNew(STextBlock).Text(FText::FromString(Text)).Font(FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size)).ColorAndOpacity(Color).AutoWrapText(true);
	}
	void Add(const TSharedRef<SWidget>& W, float Above = 4.f) { Rows->AddSlot().Padding(0.f, Above, 12.f, 0.f)[W]; }

	static TSharedRef<SWidget> Said(const FNpcHeardRow& R)
	{
		const FSimDate D = SimCalendar::ToDate((FSimTime)R.Day * SimTime::Day);
		const FString By = FString::Printf(TEXT("%s, %s %d/%d/%lld"), *TalkText::FullName(R.Who), English() ? TEXT("on") : TEXT("le"), D.DayOfMonth, D.Month + 1, D.Year);
		return SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()[ Line(TEXT("« ") + R.Text(UNpcTalkSubsystem::LocalLanguage()) + TEXT(" »"), 13, FLinearColor(0.95f, 0.93f, 0.88f), false) ]
			+ SVerticalBox::Slot().AutoHeight()[ Line(By, 10, FLinearColor(0.6f, 0.57f, 0.5f), false) ];
	}

	void Part(const TArray<FNpcHeardRow>& Page, const FString& Title, TFunctionRef<bool(const FNpcHeardRow&)> Keep)
	{
		TArray<const FNpcHeardRow*> Mine;
		for (const FNpcHeardRow& R : Page) { if (Keep(R)) { Mine.Add(&R); } }
		if (Mine.Num() == 0) { return; }
		Add(Line(Title.Left(1).ToUpper() + Title.Mid(1), 15, FLinearColor(0.85f, 0.7f, 0.4f), true), 14.f);
		TSet<int32> Done;
		for (int32 k = 0; k < Mine.Num(); ++k)
		{
			if (Done.Contains(k)) { continue; }
			int32 Other = INDEX_NONE;
			for (int32 o = k + 1; o < Mine.Num() && Other == INDEX_NONE; ++o) { if (!Done.Contains(o) && Heard::Contrary(Mine[k]->Sim(), Mine[o]->Sim())) { Other = o; } }
			if (Other == INDEX_NONE) { Add(Said(*Mine[k])); continue; }
			Done.Add(Other);
			Add(SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f).Padding(0.f, 0.f, 14.f, 0.f)[ Said(*Mine[k]) ]
				+ SHorizontalBox::Slot().FillWidth(1.f)[ Said(*Mine[Other]) ]);
		}
	}
};

void UNpcGatherSubsystem::TakePage(bool bFirst, bool bLast, const TArray<FNpcHeardRow>& Rows)
{
	if (bFirst) { Coming.Reset(); }
	if (Coming.Num() < 2 * Heard::MaxPerPlayer) { Coming.Append(Rows); }
	if (!bLast) { return; }
	Page = MoveTemp(Coming);
	Coming.Reset();
	if (Window.IsValid()) { Window->Fill(); }
}

void UNpcGatherSubsystem::ClosePage()
{
	if (!Window.IsValid()) { return; }
	if (UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr) { Viewport->RemoveViewportWidgetContent(Window.ToSharedRef()); }
	Window.Reset();
	if (APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr) { PC->SetInputMode(FInputModeGameOnly()); PC->SetShowMouseCursor(false); }
}

void UNpcGatherSubsystem::TogglePage()
{
	if (Window.IsValid()) { ClosePage(); return; }
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	if (!PC || !PC->IsLocalController() || !Viewport) { return; }
	for (TObjectIterator<ANpcGatherActor> It; It; ++It) { if (It->GetWorld() == GetWorld() && !It->IsTemplate() && It->GetOwner() == PC) { It->ServerAskPage(); break; } }
	Window = SNew(SNpcHeard, this);
	Viewport->AddViewportWidgetContent(Window.ToSharedRef(), 9);
	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(Window);
	PC->SetInputMode(Mode);
	PC->SetShowMouseCursor(true);
}

void UNpcGatherSubsystem::TickScreen()
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (PC && PC->IsLocalController() && !Window.IsValid() && PC->WasInputKeyJustPressed(EKeys::N)) { TogglePage(); }
}

void UNpcGatherSubsystem::Deinitialize()
{
	ClosePage();
	Super::Deinitialize();
}
