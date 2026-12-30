#include "Player/NpcTrade.h"
#include "ChunckManager.h"
#include "DrawDebugHelpers.h"
#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "InputCoreTypes.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "NpcLandSubsystem.h"
#include "Sim/SimPlayerShop.h"
#include "Sim/SimWorld.h"
#include "Styling/CoreStyle.h"
#include "Talk/LlamaServer.h"
#include "VoxelAIModule.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Text/STextBlock.h"

// Phase 10E, section 25.5 : la fenetre du joueur. Elle ne decide de rien : chaque bouton est une demande au serveur.
class SNpcTrade : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SNpcTrade) {}
	SLATE_END_ARGS()

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& G, const FKeyEvent& Key) override
	{
		if (Key.GetKey() == EKeys::Escape && Trade.IsValid()) { Trade->CloseWindow(); return FReply::Handled(); }
		return SCompoundWidget::OnKeyDown(G, Key);
	}

	void Construct(const FArguments&, UNpcTradeSubsystem* In)
	{
		Trade = In;
		const FSlateFontInfo Big = FCoreStyle::GetDefaultFontStyle("Bold", 15);
		const TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
		auto Add = [&Rows](const TSharedRef<SWidget>& W, float Above = 5.f) { Rows->AddSlot().AutoHeight().Padding(0.f, Above, 0.f, 0.f)[W]; };
		auto Line = [](std::initializer_list<TSharedRef<SWidget>> Parts)
		{
			const TSharedRef<SHorizontalBox> H = SNew(SHorizontalBox);
			for (const TSharedRef<SWidget>& P : Parts) { H->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0.f, 0.f, 4.f, 0.f)[P]; }
			return H;
		};

		Add(Label([this]()
		{
			const ANpcTradeActor* D = Desk();
			return Trade.IsValid() ? FString::Printf(TEXT("%s     (tu as %d deniers)"), *Trade->Screen.Title, D ? D->Money : 0) : FString();
		}, Big));
		Add(SNew(SBox).HeightOverride(230.f)[ SAssignNew(List, SScrollBox) ]);
		Add(Label([this]() { return Trade.IsValid() ? Trade->Screen.Said : FString(); }, Big));
		Add(Line({ SNew(SBox).WidthOverride(780.f)
			[
				SAssignNew(Phrase, SEditableTextBox).HintText(FText::FromString(TEXT("Dis-le : « Je te prends deux faux pour trente deniers »")))
				.OnTextCommitted_Lambda([this](const FText&, ETextCommit::Type How) { if (How == ETextCommit::OnEnter) { Say(); } })
			], Button(TEXT("Dire"), [this]() { Say(); }) }));

		const TSharedRef<SWidget> Confirm = Line({ Label([this]() { return Trade.IsValid() ? TEXT("Compris : ") + Trade->Screen.Understood : FString(); }, Big),
			Button(TEXT("Oui, c'est ça"), [this]() { if (ANpcTradeActor* D = Desk()) { Trade->Screen.Understood.Reset(); D->ServerConfirm(); } }),
			Button(TEXT("Non"), [this]() { if (Trade.IsValid()) { Trade->Screen.Understood.Reset(); } }) });
		Confirm->SetVisibility(TAttribute<EVisibility>::CreateLambda([this]() { return Trade.IsValid() && !Trade->Screen.Understood.IsEmpty() ? EVisibility::Visible : EVisibility::Collapsed; }));
		Add(Confirm);

		Add(Line({ Label([this]() { return (bSell ? TEXT("Vendre ") : TEXT("Acheter ")) + (Good.IsNone() ? FString(TEXT("(choisis un bien)")) : GoodText) + TEXT(", quantité"); }),
			SNew(SBox).WidthOverride(70.f)[ SAssignNew(Quantity, SEditableTextBox).Text(FText::FromString(TEXT("1"))) ],
			Label([]() { return FString(TEXT("prix pour le tout")); }),
			SNew(SBox).WidthOverride(110.f)[ SAssignNew(Price, SEditableTextBox).Text(FText::FromString(TEXT("0"))) ] }), 10.f);
		Add(Line({ Deal(TEXT("Combien ?"), ETradeAct::Ask), Deal(TEXT("Je propose"), ETradeAct::Offer), Deal(TEXT("Trop cher"), ETradeAct::Refuse), Deal(TEXT("J'accepte"), ETradeAct::Accept), Deal(TEXT("Commander"), ETradeAct::Order),
			Button(TEXT("Je m'en vais"), [this]() { if (Trade.IsValid()) { Trade->CloseWindow(); } }) }));
		Add(Line({ Wish(TEXT("Porter un sac"), ENpcTradeWish::Carry), Wish(TEXT("Prêter"), ENpcTradeWish::Lend), Wish(TEXT("Emprunter"), ENpcTradeWish::Borrow), Wish(TEXT("Rembourser"), ENpcTradeWish::Repay),
			Wish(TEXT("Que vaut-il ailleurs ?"), ENpcTradeWish::AskPrice), Button(TEXT("Mon carnet de prix"), [this]() { bNotebook = !bNotebook; Seen = 0; }) }));
		Add(Line({ Wish(TEXT("Acheter cet atelier"), ENpcTradeWish::BuyShop, 1), Wish(TEXT("Fabriquer ceci (prix en pour mille)"), ENpcTradeWish::ShopOrders, 2), Wish(TEXT("Caisse (+ prendre, - mettre)"), ENpcTradeWish::ShopCash, 2),
			Wish(TEXT("Compte rendu"), ENpcTradeWish::ShopReport, 2), Wish(TEXT("Le rendre"), ENpcTradeWish::LeaveShop, 2) }));

		ChildSlot.HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0.02f, 0.015f, 0.01f, 0.93f)).Padding(18.f)
			[ SNew(SBox).WidthOverride(900.f)[ Rows ] ]
		];
	}

	virtual void Tick(const FGeometry& G, const double Now, const float Dt) override
	{
		SCompoundWidget::Tick(G, Now, Dt);
		if (!Trade.IsValid() || Seen == Trade->Screen.Version) { return; }
		Seen = Trade->Screen.Version;
		List->ClearChildren();
		if (bNotebook)
		{
			for (const UNpcTradeSubsystem::FSeenPrice& P : Trade->Notebook)
			{
				const int32 Ago = Trade->Screen.Day - P.Day;
				const FString When = Ago <= 0 ? FString(TEXT("aujourd'hui")) : FString::Printf(TEXT("il y a %d jours"), Ago);
				const FString Text = FString::Printf(TEXT("%s : %d deniers, chez %s, %s"), *P.Good, P.Price, *P.Where, *When);
				List->AddSlot()[ Label([Text]() { return Text; }) ];
			}
			return;
		}
		for (const FNpcShelfRow& R : Trade->Screen.Rows)
		{
			const FString Text = R.bMine ? FString::Printf(TEXT("Dans ton sac : %d × %s"), R.Quantity, *R.Text) : R.Quantity > 0 ? FString::Printf(TEXT("%s : %d à vendre, %d deniers l'un"), *R.Text, R.Quantity, R.Price) : FString::Printf(TEXT("%s : sur commande"), *R.Text);
			List->AddSlot()[ Button(Text, [this, R]() { Choose(R); }) ];
			if (Good.IsNone()) { Choose(R); }
		}
	}

private:
	TWeakObjectPtr<UNpcTradeSubsystem> Trade;
	TSharedPtr<SScrollBox> List;
	TSharedPtr<SEditableTextBox> Phrase, Quantity, Price;
	FName Good;
	FString GoodText;
	bool bSell = false, bNotebook = false;
	uint32 Seen = 0;

	void Choose(const FNpcShelfRow& R) { Good = R.Good; GoodText = R.Text; bSell = R.bMine; }
	ANpcTradeActor* Desk() const { return Trade.IsValid() ? Trade->MyDesk() : nullptr; }
	int32 Count() const { return FMath::Clamp(FCString::Atoi(*Quantity->GetText().ToString()), 0, 100000); }
	int64 Coins() const { return FMath::Clamp<int64>(FCString::Atoi64(*Price->GetText().ToString()), -1000000000, 1000000000); }
	void Say()
	{
		const FString T = Phrase->GetText().ToString().Left(TradeWords::MaxChars);
		if (ANpcTradeActor* D = T.IsEmpty() ? nullptr : Desk()) { D->ServerSay(T, Good, bSell); Phrase->SetText(FText::GetEmpty()); }
	}
	TSharedRef<SWidget> Deal(const TCHAR* Text, ETradeAct What)
	{
		return Button(Text, [this, What]()
		{
			ANpcTradeActor* D = Desk();
			if (!D) { return; }
			if (Good.IsNone()) { Trade->Screen.Said = TEXT("Choisis d'abord un bien dans la liste."); return; }
			D->ServerAct((uint8)What, Good, Count(), What == ETradeAct::Offer || What == ETradeAct::Order ? FMath::Max<int64>(0, Coins()) : 0, bSell);
		});
	}
	TSharedRef<SWidget> Wish(const TCHAR* Text, ENpcTradeWish What, uint8 ForShop = 0)
	{
		return Button(Text, [this, What]() { if (ANpcTradeActor* D = Desk()) { D->ServerWish(What, Good, Count(), Coins()); } }, ForShop);
	}
	TSharedRef<SWidget> Label(TFunction<FString()> Text, const FSlateFontInfo& Font = FCoreStyle::GetDefaultFontStyle("Regular", 12))
	{
		return SNew(STextBlock).Font(Font).ColorAndOpacity(FLinearColor(0.92f, 0.88f, 0.78f)).WrapTextAt(880.f).Text_Lambda([Text]() { return FText::FromString(Text()); });
	}
	TSharedRef<SWidget> Button(const FString& Text, TFunction<void()> Do, uint8 ForShop = 0)
	{
		return SNew(SButton).ContentPadding(FMargin(8.f, 4.f))
			.Visibility_Lambda([this, ForShop]() { return ForShop == 0 || (Trade.IsValid() && Trade->Screen.Shop == ForShop) ? EVisibility::Visible : EVisibility::Collapsed; })
			.OnClicked_Lambda([Do]() { Do(); return FReply::Handled(); })
			[ SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 12)).Text(FText::FromString(Text)) ];
	}
};

ANpcTradeActor* UNpcTradeSubsystem::MyDesk() const
{
	const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!PC || !PC->IsLocalController()) { return nullptr; }
	for (TActorIterator<ANpcTradeActor> It(GetWorld()); It; ++It) { if (It->GetOwner() == PC) { return *It; } }
	return nullptr;
}

void UNpcTradeSubsystem::CloseWindow()
{
	const bool bWas = Screen.bOpen;
	Screen.bOpen = false;
	Screen.Understood.Reset();
	if (Window.IsValid())
	{
		if (UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr) { Viewport->RemoveViewportWidgetContent(Window.ToSharedRef()); }
		Window.Reset();
		if (APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr) { PC->SetInputMode(FInputModeGameOnly()); PC->SetShowMouseCursor(false); }
	}
	if (ANpcTradeActor* D = bWas ? MyDesk() : nullptr) { D->ServerClose(); }
}

void UNpcTradeSubsystem::TickScreen()
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	ANpcTradeActor* Desk = MyDesk();
	UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
	if (!Desk || !Viewport) { return; }
	if (Screen.bOpen && !Window.IsValid())
	{
		Window = SNew(SNpcTrade, this);
		Viewport->AddViewportWidgetContent(Window.ToSharedRef(), 8);
		FInputModeUIOnly Mode;
		Mode.SetWidgetToFocus(Window);
		PC->SetInputMode(Mode);
		PC->SetShowMouseCursor(true);
	}
	if (!Screen.bOpen && !Desk->Near.IsEmpty() && PC->WasInputKeyJustPressed(EKeys::T)) { Desk->ServerOpen(); }
	if (!Hint.IsValid())
	{
		SAssignNew(HintBox, SBox).HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(FMargin(0.f, 0.f, 0.f, 60.f)).Visibility(EVisibility::Collapsed)
		[
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.55f)).Padding(FMargin(12.f, 8.f))
			[ SAssignNew(Hint, STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 13)).ColorAndOpacity(FLinearColor::White).WrapTextAt(700.f) ]
		];
		Viewport->AddViewportWidgetContent(HintBox.ToSharedRef(), 5);
	}
	FString Text;
	if (!Screen.bOpen)
	{
		auto Add = [&Text](const FString& Line) { if (!Line.IsEmpty()) { Text += (Text.IsEmpty() ? TEXT("") : TEXT("\n")) + Line; } };
		if (!Desk->Near.IsEmpty()) { Add(TEXT("T  Commercer avec ") + Desk->Near); }
		Add(Desk->Reminder);
		if (FPlatformTime::Seconds() < Screen.SaidUntil) { Add(Screen.Said); }
	}
	if (Hint->GetText().ToString() != Text) { Hint->SetText(FText::FromString(Text)); }
	HintBox->SetVisibility(Text.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible);
}

void UNpcTradeSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	TRACE_CPUPROFILER_EVENT_SCOPE(Npc_Trade);
	UWorld* World = GetWorld();
	if (!World) { return; }
	const double Now = World->GetTimeSeconds();
	if (World->GetNetMode() != NM_Client && Now >= NextTick)
	{
		NextTick = Now + 0.5;
		UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(World);
		if (Land && Land->IsReady() && PlayerTradeOn(*Land->GetVillage())) { TickServer(*Land, Now); }
	}
	if (World->GetNetMode() != NM_DedicatedServer) { TickScreen(); }
}

void UNpcTradeSubsystem::Deinitialize()
{
	if (UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr)
	{
		if (Window.IsValid()) { Viewport->RemoveViewportWidgetContent(Window.ToSharedRef()); }
		if (HintBox.IsValid()) { Viewport->RemoveViewportWidgetContent(HintBox.ToSharedRef()); }
	}
	Window.Reset();
	Hint.Reset();
	HintBox.Reset();
	Reader.Reset();
	Super::Deinitialize();
}

FString UNpcTradeSubsystem::CheckWorkshop()
{
	UNpcLandSubsystem* Land = UNpcLandSubsystem::Get(GetWorld());
	AChunckManager* M = Land ? Land->GetManager() : nullptr;
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!M || !Pawn) { return TEXT("pas de monde, ou pas de joueur"); }
	const FWorkshopRules Rules;
	const double Vox = FMath::Max((double)M->VoxelSize, 1.0), Cell = Rules.CellCm;
	const FVector Feet = Pawn->GetActorLocation() - FVector(0, 0, Pawn->GetSimpleCollisionHalfHeight() - 5.0);
	const FIntVector Start(FMath::FloorToInt32(Feet.X / Cell), FMath::FloorToInt32(Feet.Y / Cell), FMath::FloorToInt32(Feet.Z / Cell));
	TMap<FIntVector, bool> Read;                             // lecture seule ; chaque cellule une fois
	const double T0 = FPlatformTime::Seconds();
	const FWorkshopZone Z = WorkshopCheck(Rules, Start, [&](const FIntVector& C)
	{
		if (const bool* K = Read.Find(C)) { return *K; }
		uint8 Material = 0;
		const FVector Cm = (FVector(C) + 0.5) * Cell;
		return Read.Add(C, M->IsSolidWorld(FIntVector(FMath::FloorToInt32(Cm.X / Vox), FMath::FloorToInt32(Cm.Y / Vox), FMath::FloorToInt32(Cm.Z / Vox)), Material));
	});
	const double Ms = (FPlatformTime::Seconds() - T0) * 1000.0;
	if (Z.Fault != EWorkshopFault::None) { DrawDebugSphere(GetWorld(), (FVector(Z.Where) + 0.5) * Cell, 40.f, 12, FColor::Red, false, 20.f); }
	for (int32 k = 0; k < Z.Cells.Num(); k += FMath::Max(1, Z.Cells.Num() / 300)) { DrawDebugPoint(GetWorld(), (FVector(Z.Cells[k]) + 0.5) * Cell, 8.f, FColor::Green, false, 20.f); }
	return FString::Printf(TEXT("%s ; %.1f m2, %d cellules de bord dont %d ouvertes, %d lectures, %.1f ms"), WorkshopFaultText(Z.Fault), Z.SquareMeters, Z.Edge, Z.Open, Read.Num(), Ms);
}

#if !UE_BUILD_SHIPPING
static FAutoConsoleCommandWithWorldAndArgs GNpcTradeCommand(TEXT("VoxelAI.TradeDesk"), TEXT("Phase 10E : guichet et marche affiche. aller : devant un vendeur. dans <s> <commande>, photo <nom>, trou <rayon>. dire ... : comme si le premier joueur parlait (serveur)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (!World) { return; }
		// « dans 20 <commande> » : plus tard. « photo nom » : l'ecran, fenetre comprise.
		if (Args.Num() > 2 && Args[0] == TEXT("dans"))
		{
			const FString Command = FString::Join(TArray<FString>(Args.GetData() + 2, Args.Num() - 2), TEXT(" "));
			const TWeakObjectPtr<UWorld> Weak = World;
			FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Weak, Command](float)
			{
				UWorld* W = Weak.Get();                            // un client a pu changer de monde en rejoignant son hote
				if (!W || !W->GetFirstPlayerController())
				{
					for (const FWorldContext& C : GEngine->GetWorldContexts()) { if (C.World() && C.World()->IsGameWorld() && C.World()->GetFirstPlayerController()) { W = C.World(); } }
				}
				if (W) { UE_LOG(LogVoxelAI, Display, TEXT("COMMERCE | > %s"), *Command); GEngine->Exec(W, *Command); }
				return false;
			}), FMath::Clamp(FCString::Atof(*Args[1]), 0.f, 3600.f));
			return;
		}
		if (Args.Num() > 1 && Args[0] == TEXT("photo")) { FScreenshotRequest::RequestScreenshot(FPaths::MakeValidFileName(Args[1]) + TEXT(".png"), true, false); return; }
		if (Args.Num() > 0 && Args[0] == TEXT("ouvrir"))         // la touche T, chez un client aussi
		{
			const UNpcTradeSubsystem* T = UNpcTradeSubsystem::Get(World);
			ANpcTradeActor* D = T ? T->MyDesk() : nullptr;
			UE_LOG(LogVoxelAI, Display, TEXT("COMMERCE | guichet %d, pres de « %s », fenetre %d (%d lignes) : %s"), D != nullptr, D ? *D->Near : TEXT(""), T && T->Screen.bOpen, T ? T->Screen.Rows.Num() : 0, T ? *T->Screen.Said : TEXT(""));
			if (D && !T->Screen.bOpen) { D->ServerOpen(); }
			return;
		}
		UNpcLandSubsystem* Land = World->GetNetMode() != NM_Client ? UNpcLandSubsystem::Get(World) : nullptr;
		if (!Land) { return; }
		Land->RunWhenReady([Args](UNpcLandSubsystem& Ready)
		{
			UNpcTradeSubsystem* T = UNpcTradeSubsystem::Get(Ready.GetWorld());
			if (!T) { return; }
			if (Args.Num() > 1 && Args[1] == TEXT("charrette")) { UE_LOG(LogVoxelAI, Display, TEXT("COMMERCE | %s"), T->GoToCart() ? TEXT("pres d'une charrette") : TEXT("aucune charrette")); return; }
			if (Args.Num() > 0 && Args[0] == TEXT("aller")) { UE_LOG(LogVoxelAI, Display, TEXT("COMMERCE | %s"), T->GoToSeller(Args.Num() > 1) ? TEXT("devant un vendeur") : TEXT("aucun vendeur")); return; }
			if (Args.Num() > 1 && Args[0] == TEXT("trou"))       // un trou la ou se tient le premier joueur, rayon en voxels
			{
				const APlayerController* PC = Ready.GetWorld()->GetFirstPlayerController();
				AChunckManager* M = Ready.GetManager();
				if (PC && PC->GetPawn() && M) { M->CarveSphereVoxels(FIntVector(PC->GetPawn()->GetActorLocation() / FMath::Max(1.0, (double)M->VoxelSize)), FMath::Clamp(FCString::Atoi(*Args[1]), 1, 200)); }
				return;
			}
			if (Args.Num() > 1 && Args[0] == TEXT("dire")) { T->SayAsFirst(FString::Join(TArray<FString>(Args.GetData() + 1, Args.Num() - 1), TEXT(" "))); }
			UE_LOG(LogVoxelAI, Display, TEXT("COMMERCE | %s"), *T->Describe());
		});
	}));
static FAutoConsoleCommandWithWorld GNpcCheckWorkshopCommand(TEXT("VoxelAI.CheckWorkshop"), TEXT("Phase 10E : le batiment autour du joueur ferait-il un atelier ? Lecture seule (serveur)."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		UNpcTradeSubsystem* T = World && World->GetNetMode() != NM_Client ? UNpcTradeSubsystem::Get(World) : nullptr;
		if (T) { UE_LOG(LogVoxelAI, Display, TEXT("ATELIER | %s"), *T->CheckWorkshop()); }
	}));
#endif
