#include "GearboundHud.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "GearboundArt.h"
#include "GearboundBattlefield.h"
#include "GearboundBattleState.h"
#include "GearboundLayout.h"
#include "GearboundUiTokens.h"
#include "GearboundViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "Fonts/FontMeasure.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/Paths.h"
#include "Styling/CoreStyle.h"
#include "UnrealClient.h"

DEFINE_LOG_CATEGORY_STATIC(LogGearboundHud, Log, All);

using namespace gearbound::core;

namespace
{
	using GearboundUi::Color;
	using GearboundUi::Tokens;

	/// The smallest readable size; also the fallback when a type token is missing.
	int32 MinimumTypeSize() { return FMath::Max(8, Tokens().TypeSize("minimum")); }

	void Place(UWidget* Widget, const FBox2D& Rect)
	{
		if (UCanvasPanelSlot* CanvasSlot = Cast<UCanvasPanelSlot>(Widget->Slot))
		{
			CanvasSlot->SetAutoSize(false);
			CanvasSlot->SetPosition(Rect.Min);
			CanvasSlot->SetSize(Rect.Max - Rect.Min);
		}
	}

	FBox2D Box(double X, double Y, double W, double H) { return FBox2D(FVector2D(X, Y), FVector2D(X + W, Y + H)); }

	const TCHAR* Dot = TEXT("  ·  ");

	constexpr int32 BoardSide = 5;
	constexpr int32 MaxLinks = 40;
	constexpr int32 ShopSlots = 3;

	enum ETapAction : int32
	{
		TapLevel,
		TapOffer,
		TapHold,
		TapReroll,
		TapMap,
		TapUndo,
		TapSell,
		TapStart,
		TapRetry,
		TapContinue,
		TapResume,
		TapAbandon,
		/// Pause menu: RESUME, or ABANDON MISSION while confirming.
		TapPausePrimary,
		/// Pause menu: ABANDON MISSION..., or KEEP PLAYING while confirming.
		TapPauseSecondary,
		/// Before wave 1: equip or unequip a Vanguard Drop.
		TapVanguard,
		/// Campaign rewards: Index is an FGearboundBattleState::EClaim.
		TapClaim,
	};

	/// One line per ledger grant this mission paid, e.g. "+7 SCRAP · FIRST CLEAR"; never battle scrap.
	FString GrantSummary(const TArray<FGearboundBattleState::FGrant>& Grants)
	{
		if (Grants.IsEmpty()) return TEXT("NO NEW REWARDS");
		// More than four lines do not fit the panel: show the scrap total and the number of rewards instead.
		if (Grants.Num() > 4)
		{
			int64 Scrap = 0;
			for (const FGearboundBattleState::FGrant& Grant : Grants) Scrap += Grant.Asset == TEXT("workshop_scrap") ? Grant.Amount : 0;
			return FString::Printf(TEXT("+%lld SCRAP%s%d REWARDS"), Scrap, Dot, Grants.Num());
		}
		auto Words = [](FString Id)
		{
			Id.RemoveFromStart(TEXT("booster."));
			return Id.Replace(TEXT("_"), TEXT(" ")).Replace(TEXT("-"), TEXT(" ")).Replace(TEXT("."), TEXT(" ")).ToUpper();
		};
		FString Text;
		for (const FGearboundBattleState::FGrant& Grant : Grants)
		{
			const FString Asset = Grant.Asset == TEXT("workshop_scrap") ? FString(TEXT("SCRAP")) : Words(Grant.Asset) + TEXT(" BOOSTER");
			const FString Source = Grant.Source == TEXT("campaign") ? FString(TEXT("FIRST CLEAR")) : Grant.Source == TEXT("weekly_rule_set") ? FString(TEXT("WEEKLY RULE BONUS")) : Words(Grant.Source);
			if (!Text.IsEmpty()) Text += TEXT("\n");
			Text += FString::Printf(TEXT("+%lld %s%s%s"), Grant.Amount, *Asset, Dot, *Source);
		}
		return Text;
	}

	/// "copperwash-01" -> "COPPERWASH 01".
	FString LevelName(const std::string& Id) { return FString(UTF8_TO_TCHAR(Id.c_str())).Replace(TEXT("-"), TEXT(" ")).ToUpper(); }

	FString GearName(const GearDefinition* Gear) { return Gear == nullptr ? FString(TEXT("?")) : FString(UTF8_TO_TCHAR(Gear->name.c_str())).ToUpper(); }

	/// The first word of a gear name ("RIVETGUARD"), short enough for a shop card.
	FString ShortGearName(const GearDefinition* Gear)
	{
		FString Name = GearName(Gear);
		FString First;
		return Name.Split(TEXT(" "), &First, nullptr) ? First : Name;
	}
}

template <typename T>
T* UGearboundHud::Add(T* Widget, int32 ZOrder)
{
	UCanvasPanelSlot* CanvasSlot = Root->AddChildToCanvas(Widget);
	CanvasSlot->SetZOrder(ZOrder);
	return Widget;
}

UTextBlock* UGearboundHud::MakeText(const char* TypeToken, const char* ColorToken, bool bBold)
{
	const int32 Size = FMath::Max(MinimumTypeSize(), Tokens().TypeSize(TypeToken));
	UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>();
	Text->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size));
	ScaledTexts.Add(Text);
	BaseFontSizes.Add(Size);
	Text->SetColorAndOpacity(FSlateColor(Color(ColorToken)));
	Text->SetShadowOffset(FVector2D(1, 1));
	Text->SetShadowColorAndOpacity(Color("hud.textShadow"));
	return Text;
}

UBorder* UGearboundHud::MakePanel(const char* ColorToken)
{
	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>();
	Panel->SetBrushColor(Color(ColorToken));
	Panel->SetPadding(FMargin(0));
	return Panel;
}

UButton* UGearboundHud::MakeButton(const FString& Label, UTextBlock*& OutText)
{
	UButton* Button = WidgetTree->ConstructWidget<UButton>();
	OutText = MakeText("label", "hud.textPrimary");
	OutText->SetText(FText::FromString(Label));
	OutText->SetJustification(ETextJustify::Center);
	Button->AddChild(OutText);
	return Button;
}

void UGearboundHud::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	Root = WidgetTree->ConstructWidget<UCanvasPanel>();
	WidgetTree->RootWidget = Root;

	// Backdrops cover the portrait column outside the battlefield rectangle: the top bar and the area below.
	for (int32 I = 0; I < 3; ++I) Backdrops.Add(Add(MakePanel(I == 0 ? "hud.topBar" : "hud.column"), 0));

	TitleText = Add(MakeText("title", "hud.textPrimary"), 10);
	TitleText->SetText(FText::FromString(TEXT("COPPERWASH PASS")));
	ScrapText = Add(MakeText("title", "hud.textCurrency"), 10);
	ScrapText->SetJustification(ETextJustify::Right);
	PhaseText = Add(MakeText("body", "hud.textPrimary"), 10);
	FortressText = Add(MakeText("body", "hud.textPrimary"), 10);
	FortressText->SetJustification(ETextJustify::Right);

	HeroText = Add(MakeText("body", "hud.textHero"), 10);
	HeroText->SetText(FText::FromString(TEXT("RIVET")));
	HeroHealth = Add(WidgetTree->ConstructWidget<UProgressBar>(), 10);
	HeroHealth->SetFillColorAndOpacity(Color("hud.heroHealth"));
	HeroSp = Add(WidgetTree->ConstructWidget<UProgressBar>(), 10);
	HeroSp->SetFillColorAndOpacity(Color("hud.heroSp"));

	UTextBlock* Label = nullptr;
	for (int32 Lane = 0; Lane < 3; ++Lane)
	{
		UButton* Button = Add(MakeButton(FString::Printf(TEXT("LANE %d"), Lane + 1), Label), 10);
		LaneButtons.Add(Button);
		LaneLabels.Add(Label);
	}
	LaneButtons[0]->OnClicked.AddDynamic(this, &UGearboundHud::OnLane0);
	LaneButtons[1]->OnClicked.AddDynamic(this, &UGearboundHud::OnLane1);
	LaneButtons[2]->OnClicked.AddDynamic(this, &UGearboundHud::OnLane2);
	UTextBlock* Special = nullptr;
	SpecialButton = Add(MakeButton(TEXT("QUAKE"), Special), 10);
	SpecialText = Special;
	SpecialButton->OnClicked.AddDynamic(this, &UGearboundHud::OnSpecial);

	BoardFrame = Add(MakePanel("board.frame"), 1);
	BoardTitle = Add(MakeText("label", "hud.textMuted"), 10);
	BoardTitle->SetText(FText::FromString(TEXT("WORKSHOP")));
	for (int32 I = 0; I < BoardSide * BoardSide; ++I)
	{
		Cells.Add(Add(MakePanel("board.cell"), 2));
		UImage* Gear = Add(WidgetTree->ConstructWidget<UImage>(), 4);
		Gear->SetVisibility(ESlateVisibility::Hidden);
		GearImages.Add(Gear);
		UImage* Overlay = Add(WidgetTree->ConstructWidget<UImage>(), 5);
		Overlay->SetVisibility(ESlateVisibility::Hidden);
		OverlayImages.Add(Overlay);
	}
	for (int32 I = 0; I < MaxLinks; ++I)
	{
		UBorder* Link = Add(MakePanel("board.linkIdle"), 3);
		Link->SetVisibility(ESlateVisibility::Hidden);
		Links.Add(Link);
	}

	// Workshop: shop offers with a hold chip each, reroll, and the action bar.
	NoticeText = Add(MakeText("label", "hud.textCurrency"), 10);
	for (int32 ShopSlot = 0; ShopSlot < ShopSlots; ++ShopSlot)
	{
		OfferButtons.Add(MakeTapButton(TapOffer, ShopSlot, 10, true));
		HoldButtons.Add(MakeTapButton(TapHold, ShopSlot, 12));
	}
	RerollButton = MakeTapButton(TapReroll, 0, 10);
	MapButton = MakeTapButton(TapMap, 0, 10);
	UndoButton = MakeTapButton(TapUndo, 0, 10);
	SellButton = MakeTapButton(TapSell, 0, 10);
	StartButton = MakeTapButton(TapStart, 0, 10);
	VanguardButton = MakeTapButton(TapVanguard, 0, 10);

	// Mission result over the battlefield and hero strip.
	ResultBackdrop = Add(MakePanel("hud.topBar"), 40);
	ResultTitle = Add(MakeText("title", "hud.textCurrency"), 41);
	ResultTitle->SetJustification(ETextJustify::Center);
	ResultDetail = Add(MakeText("body", "hud.textPrimary"), 41);
	ResultRewards = Add(MakeText("label", "hud.textCurrency"), 41);
	ResultRewards->SetJustification(ETextJustify::Center);
	ResultDetail->SetJustification(ETextJustify::Center);
	RetryButton = MakeTapButton(TapRetry, 0, 42);
	ContinueButton = MakeTapButton(TapContinue, 0, 42);
	PausePrimaryButton = MakeTapButton(TapPausePrimary, 0, 42);
	PauseSecondaryButton = MakeTapButton(TapPauseSecondary, 0, 42);

	// Campaign route list, covering the column under the top bar.
	CampaignBackdrop = Add(MakePanel("hud.column"), 30);
	CampaignTitle = Add(MakeText("title", "hud.textMuted"), 31);
	ResumeButton = MakeTapButton(TapResume, 0, 32);
	AbandonButton = MakeTapButton(TapAbandon, 0, 32);
	CampaignTitle->SetText(FText::FromString(TEXT("CAMPAIGN ROUTE")));
	for (int32 Level = 0; Level < 12; ++Level) LevelButtons.Add(MakeTapButton(TapLevel, Level, 31));
	RewardsTitle = Add(MakeText("label", "hud.textMuted"), 31);
	for (int32 Claim = 0; Claim < FGearboundBattleState::ClaimCount; ++Claim) ClaimButtons.Add(MakeTapButton(TapClaim, Claim, 31));

	// Taps on panels and the board reach NativeOnMouseButtonDown (Slate falls back to it for touches).
	SetVisibility(ESlateVisibility::Visible);
	if (UGearboundViewportClient* Viewport = Cast<UGearboundViewportClient>(GetWorld() != nullptr ? GetWorld()->GetGameViewport() : nullptr))
	{
		TWeakObjectPtr<UGearboundHud> WeakHud(this);
		Viewport->TapHandler = [WeakHud](const FVector2D& Fraction)
		{
			UGearboundHud* Hud = WeakHud.Get();
			if (Hud == nullptr || Hud->LastSize.X <= 0) return false;
			const bool bHandled = Hud->HandleTap(Fraction * Hud->LastSize);
			if (Hud->bAutoplay) UE_LOG(LogGearboundHud, Display, TEXT("Viewport tap: %s"), bHandled ? TEXT("handled") : TEXT("no target"));
			return bHandled;
		};
		Viewport->PointerUpHandler = [WeakHud](const FVector2D& Fraction)
		{
			UGearboundHud* Hud = WeakHud.Get();
			return Hud != nullptr && Hud->LastSize.X > 0 && Hud->HandlePointerUp(Fraction * Hud->LastSize);
		};
	}
	bAutoplay = FParse::Param(FCommandLine::Get(), TEXT("GearboundAutoplay"));
	// -GearboundAutoplayInterrupt[=wave1|intermission|wave2]: quit at that point, as when the OS closes the app.
	if (!FParse::Value(FCommandLine::Get(), TEXT("GearboundAutoplayInterrupt="), AutoplayInterrupt) && FParse::Param(FCommandLine::Get(), TEXT("GearboundAutoplayInterrupt")))
		AutoplayInterrupt = TEXT("wave2");
}

int32 UGearboundHud::MakeTapButton(int32 Action, int32 Index, int32 ZOrder, bool bIcon)
{
	FGearboundTapButton Button;
	Button.Action = Action;
	Button.Index = Index;
	Button.Back = Add(MakePanel("hud.buttonIdle"), ZOrder);
	if (bIcon)
	{
		Button.Icon = Add(WidgetTree->ConstructWidget<UImage>(), ZOrder + 1);
		Button.Icon->SetVisibility(ESlateVisibility::Hidden);
		Button.Sub = Add(MakeText("label", "hud.textPrimary"), ZOrder + 1);
		Button.Sub->SetJustification(ETextJustify::Left);
		Button.Sub->SetVisibility(ESlateVisibility::Hidden);
	}
	Button.Label = Add(MakeText("label", "hud.textPrimary"), ZOrder + 1);
	Button.Label->SetJustification(ETextJustify::Center);
	Button.Back->SetVisibility(ESlateVisibility::Hidden);
	Button.Label->SetVisibility(ESlateVisibility::Hidden);
	return TapButtons.Add(Button);
}

void UGearboundHud::PlaceTapButton(int32 Index, const FBox2D& Rect)
{
	FGearboundTapButton& Button = TapButtons[Index];
	Button.Rect = Rect;
	Place(Button.Back, Rect);
	const double H = Rect.Max.Y - Rect.Min.Y;
	if (Button.Icon != nullptr)
	{
		// The name across the top at full card width; the icon and the price share the row below it.
		const double IconSize = H * 0.5;
		Place(Button.Label, FBox2D(FVector2D(Rect.Min.X + 4, Rect.Min.Y + H * 0.06), FVector2D(Rect.Max.X - 4, Rect.Min.Y + H * 0.48)));
		Place(Button.Icon, Box(Rect.Min.X + H * 0.06, Rect.Max.Y - IconSize - H * 0.04, IconSize, IconSize));
		Place(Button.Sub, FBox2D(FVector2D(Rect.Min.X + H * 0.1 + IconSize, Rect.Max.Y - IconSize * 0.5 - H * 0.04 - H * 0.16), FVector2D(Rect.Max.X - 4, Rect.Max.Y)));
	}
	else
	{
		// Vertically centred text: a label line is about 0.45 of a 1080-column line height.
		Place(Button.Label, FBox2D(FVector2D(Rect.Min.X + 4, Rect.Min.Y + H * 0.5 - H * 0.24), FVector2D(Rect.Max.X - 4, Rect.Max.Y)));
	}
}

void UGearboundHud::FitText(UTextBlock* Text, double Width)
{
	const int32 Index = ScaledTexts.IndexOfByKey(Text);
	if (Index == INDEX_NONE || Width <= 0) return;
	FSlateFontInfo Font = Text->GetFont();
	const float Minimum = float(MinimumTypeSize());
	Font.Size = FMath::Max(Minimum, BaseFontSizes[Index] * FontScale);
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	const FString String = Text->GetText().ToString();
	while (Font.Size > Minimum && Measure->Measure(String, Font).X > Width) Font.Size = FMath::Max(Minimum, Font.Size - 1.f);
	if (!FMath::IsNearlyEqual(Text->GetFont().Size, Font.Size)) Text->SetFont(Font);
}

void UGearboundHud::ShowTapButton(int32 Index, bool bShown, bool bEnabled, const FString& Label, const char* ColorToken)
{
	FGearboundTapButton& Button = TapButtons[Index];
	Button.bShown = bShown;
	Button.bEnabled = bShown && bEnabled;
	const ESlateVisibility BackVisibility = bShown ? ESlateVisibility::Visible : ESlateVisibility::Hidden;
	Button.Back->SetVisibility(BackVisibility);
	Button.Label->SetVisibility(bShown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	if (Button.Sub != nullptr) Button.Sub->SetVisibility(bShown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	if (!bShown)
	{
		if (Button.Icon != nullptr) Button.Icon->SetVisibility(ESlateVisibility::Hidden);
		return;
	}
	const double Width = Button.Rect.Max.X - Button.Rect.Min.X - 8;
	if (Button.Sub != nullptr)
	{
		FString Top = Label;
		FString Rest;
		Label.Split(TEXT("\n"), &Top, &Rest);
		Button.Label->SetText(FText::FromString(Top));
		Button.Sub->SetText(FText::FromString(Rest));
		FitText(Button.Label, Width);
		const double H = Button.Rect.Max.Y - Button.Rect.Min.Y;
		FitText(Button.Sub, Width - H * 0.56);
		Button.Sub->SetRenderOpacity(bEnabled ? 1.f : Tokens().disabledOpacityPercent / 100.f);
	}
	else
	{
		Button.Label->SetText(FText::FromString(Label));
	}
	FLinearColor Back = Color(ColorToken);
	if (!bEnabled) Back.A *= Tokens().disabledOpacityPercent / 100.f;
	Button.Back->SetBrushColor(Back);
	Button.Label->SetRenderOpacity(bEnabled ? 1.f : Tokens().disabledOpacityPercent / 100.f);
}

void UGearboundHud::Relayout(const FVector2D& Size)
{
	const FGearboundLayout L = FGearboundLayout::Compute(Size);
	// Type sizes are authored for the tokens' reference column (1080 units: a phone at the default DPI curve).
	FontScale = float((L.Column.Max.X - L.Column.Min.X) / FMath::Max(1, Tokens().referenceColumnWidth));
	for (int32 I = 0; I < ScaledTexts.Num(); ++I)
	{
		FSlateFontInfo Font = ScaledTexts[I]->GetFont();
		Font.Size = FMath::Max(float(MinimumTypeSize()), BaseFontSizes[I] * FontScale);
		ScaledTexts[I]->SetFont(Font);
	}
	const FBox2D& F = L.Battlefield;
	const FBox2D& C = L.Column;
	const double ColumnW = C.Max.X - C.Min.X;
	Place(Backdrops[0], L.TopBar);
	Place(Backdrops[1], FBox2D(FVector2D(C.Min.X, F.Max.Y), C.Max));
	Place(Backdrops[2], FBox2D(FVector2D::ZeroVector, FVector2D::ZeroVector));

	const double Pad = 24 * FontScale;
	const double BarH = L.TopBar.Max.Y;
	const double Line = 48 * FontScale;
	Place(TitleText, Box(C.Min.X + Pad, (BarH - Line) * 0.5, ColumnW * 0.5, Line));
	Place(ScrapText, Box(C.Min.X + ColumnW * 0.45, (BarH - Line) * 0.5, ColumnW * 0.55 - Pad, Line));
	Place(PhaseText, Box(F.Min.X + Pad, F.Max.Y - Line - 6, (F.Max.X - F.Min.X) * 0.7, Line));
	Place(FortressText, Box(F.Max.X - ColumnW * 0.45, F.Min.Y + 6, ColumnW * 0.45 - Pad, Line));
	// Before wave 1 the empty battlefield's top-left holds the opening-soldier toggle (Flutter _OpeningSoldiersRow).
	PlaceTapButton(VanguardButton, Box(F.Min.X + Pad, F.Min.Y + Pad, ColumnW * 0.46, Line * 2.2));

	// Hero strip: name and bars on the left, lane and special commands on the right.
	const FBox2D& S = L.HeroStrip;
	const double StripW = S.Max.X - S.Min.X;
	const double StripH = S.Max.Y - S.Min.Y;
	const double InfoW = StripW * 0.32;
	Place(HeroText, Box(S.Min.X + Pad, S.Min.Y + StripH * 0.08, InfoW, Line));
	Place(HeroHealth, Box(S.Min.X + Pad, S.Min.Y + StripH * 0.48, InfoW - Pad, StripH * 0.16));
	Place(HeroSp, Box(S.Min.X + Pad, S.Min.Y + StripH * 0.72, InfoW - Pad, StripH * 0.12));
	const double ButtonsLeft = S.Min.X + InfoW + Pad;
	const double ButtonsW = S.Max.X - Pad - ButtonsLeft;
	const double Gap = 10;
	const double LaneW = (ButtonsW - Gap * 3) * 0.2;
	const double ButtonH = StripH * 0.62;
	const double ButtonTop = S.Min.Y + (StripH - ButtonH) * 0.5;
	for (int32 Lane = 0; Lane < 3; ++Lane)
	{
		LaneRects[Lane] = Box(ButtonsLeft + Lane * (LaneW + Gap), ButtonTop, LaneW, ButtonH);
		Place(LaneButtons[Lane], LaneRects[Lane]);
		FitText(LaneLabels[Lane], LaneW - 8);
	}
	SpecialRect = Box(ButtonsLeft + 3 * (LaneW + Gap), ButtonTop, ButtonsW - 3 * (LaneW + Gap), ButtonH);
	Place(SpecialButton, SpecialRect);

	// Board: a frame, then 5 x 5 cells with gear art and the network-state overlay on top.
	const double Title = Line;
	const FBox2D Inner(L.Board.Min + FVector2D(0, Title), L.Board.Max);
	const double Side = FMath::Min(Inner.Max.X - Inner.Min.X, Inner.Max.Y - Inner.Min.Y);
	const double Frame = Side * 0.04;
	BoardRect = Box(Inner.Min.X + (Inner.Max.X - Inner.Min.X - Side) * 0.5 + Frame, Inner.Min.Y + Frame, Side - Frame * 2, Side - Frame * 2);
	CellSize = (BoardRect.Max.X - BoardRect.Min.X) / BoardSide;
	Place(BoardFrame, FBox2D(BoardRect.Min - FVector2D(Frame, Frame), BoardRect.Max + FVector2D(Frame, Frame)));
	Place(BoardTitle, Box(BoardRect.Min.X - Frame, L.Board.Min.Y, ColumnW * 0.6, Title));
	const double Inset = CellSize * 0.04;
	for (int32 Y = 0; Y < BoardSide; ++Y)
	{
		for (int32 X = 0; X < BoardSide; ++X)
		{
			const int32 I = Y * BoardSide + X;
			const FBox2D CellBox = Box(BoardRect.Min.X + X * CellSize, BoardRect.Min.Y + Y * CellSize, CellSize, CellSize);
			Place(Cells[I], FBox2D(CellBox.Min + FVector2D(Inset, Inset), CellBox.Max - FVector2D(Inset, Inset)));
			Place(GearImages[I], CellBox);
			Place(OverlayImages[I], CellBox);
		}
	}

	// Battlefield notice line above the phase caption.
	Place(NoticeText, Box(F.Min.X + Pad, F.Max.Y - Line * 2 - 6, (F.Max.X - F.Min.X) - Pad * 2, Line));

	// Shop strip: three offers and the reroll button; each offer has a hold chip in its top-right corner.
	const FBox2D& Shop = L.ShopStrip;
	const double ShopH = Shop.Max.Y - Shop.Min.Y;
	const double CardH = ShopH * 0.6;
	const double CardTop = Shop.Min.Y + ShopH * 0.06;
	const double ChipH = ShopH * 0.26;
	const double ChipTop = CardTop + CardH + ShopH * 0.04;
	const double RerollW = ColumnW * 0.17;
	const double CardW = (ColumnW - Pad * 2 - Gap * ShopSlots - RerollW) / ShopSlots;
	for (int32 ShopSlot = 0; ShopSlot < ShopSlots; ++ShopSlot)
	{
		const double Left = C.Min.X + Pad + ShopSlot * (CardW + Gap);
		PlaceTapButton(OfferButtons[ShopSlot], Box(Left, CardTop, CardW, CardH));
		// The hold toggle sits in its own row under the card, so it never covers the gear name or price.
		PlaceTapButton(HoldButtons[ShopSlot], Box(Left, ChipTop, CardW, ChipH));
	}
	PlaceTapButton(RerollButton, Box(C.Max.X - Pad - RerollW, CardTop, RerollW, ChipTop + ChipH - CardTop));

	// Action bar: map, undo, sell (or cancel the gear in hand), start wave.
	const FBox2D& Act = L.ActionBar;
	const double ActH = (Act.Max.Y - Act.Min.Y) * 0.78;
	const double ActTop = Act.Min.Y + (Act.Max.Y - Act.Min.Y - ActH) * 0.4;
	const double Usable = ColumnW - Pad * 2 - Gap * 3;
	double ActionX = C.Min.X + Pad;
	auto PutAction = [&](int32 Button, double Share)
	{
		PlaceTapButton(Button, Box(ActionX, ActTop, Usable * Share, ActH));
		ActionX += Usable * Share + Gap;
	};
	PutAction(MapButton, 0.17);
	PutAction(UndoButton, 0.19);
	PutAction(SellButton, 0.27);
	PutAction(StartButton, 0.37);

	// Result panel over the battlefield and hero strip.
	const FBox2D ResultBox(FVector2D(C.Min.X, F.Min.Y), FVector2D(C.Max.X, S.Max.Y));
	Place(ResultBackdrop, ResultBox);
	const double ResultH = ResultBox.Max.Y - ResultBox.Min.Y;
	Place(ResultTitle, Box(C.Min.X, ResultBox.Min.Y + ResultH * 0.14, ColumnW, Line * 1.2));
	Place(ResultDetail, Box(C.Min.X, ResultBox.Min.Y + ResultH * 0.3, ColumnW, Line * 1.2));
	// Up to four grant lines between the detail and the buttons.
	Place(ResultRewards, Box(C.Min.X + Pad, ResultBox.Min.Y + ResultH * 0.41, ColumnW - Pad * 2, ResultH * 0.3));
	const double ResultButtonW = ColumnW * 0.34;
	const double ResultButtonH = ResultH * 0.18;
	const double ResultButtonTop = ResultBox.Min.Y + ResultH * 0.74;
	PlaceTapButton(RetryButton, Box(C.Min.X + ColumnW * 0.5 - ResultButtonW - Gap, ResultButtonTop, ResultButtonW, ResultButtonH));
	PlaceTapButton(ContinueButton, Box(C.Min.X + ColumnW * 0.5 + Gap, ResultButtonTop, ResultButtonW, ResultButtonH));
	// Pause menu: the same panel, with wider buttons for its longer labels.
	const double PauseButtonW = ColumnW * 0.42;
	PlaceTapButton(PausePrimaryButton, Box(C.Min.X + ColumnW * 0.5 - PauseButtonW - Gap, ResultButtonTop, PauseButtonW, ResultButtonH));
	PlaceTapButton(PauseSecondaryButton, Box(C.Min.X + ColumnW * 0.5 + Gap, ResultButtonTop, PauseButtonW, ResultButtonH));

	// Campaign list.
	const FBox2D CampaignBox(FVector2D(C.Min.X, L.TopBar.Max.Y), C.Max);
	Place(CampaignBackdrop, CampaignBox);
	CampaignTitleWidth = ColumnW - Pad * 2;
	Place(CampaignTitle, Box(C.Min.X + Pad, CampaignBox.Min.Y + Pad, CampaignTitleWidth, Line));
	const double ListTop = CampaignBox.Min.Y + Pad * 2 + Line;
	const double RowH = FMath::Min(Line * 2.0, (C.Max.Y - ListTop - Pad) / LevelButtons.Num());
	for (int32 I = 0; I < LevelButtons.Num(); ++I)
		PlaceTapButton(LevelButtons[I], Box(C.Min.X + Pad, ListTop + I * RowH, ColumnW - Pad * 2, RowH - Gap));
	// An interrupted mission: resume or abandon it, under the route list.
	const double ResumeTop = ListTop + LevelButtons.Num() * RowH + Pad;
	const double ResumeH = RowH * 1.4;
	const double ResumeW = (ColumnW - Pad * 2 - Gap) * 0.68;
	PlaceTapButton(ResumeButton, Box(C.Min.X + Pad, ResumeTop, ResumeW, ResumeH));
	PlaceTapButton(AbandonButton, Box(C.Min.X + Pad + ResumeW + Gap, ResumeTop, ColumnW - Pad * 2 - Gap - ResumeW, ResumeH));
	// Rewards to claim, under the resume row (the space stays reserved when no mission is waiting).
	const double RewardsTop = ResumeTop + ResumeH + Pad;
	Place(RewardsTitle, Box(C.Min.X + Pad, RewardsTop, ColumnW - Pad * 2, Line));
	const double ClaimTop = RewardsTop + Line + Gap;
	const double ClaimH = FMath::Min(RowH * 1.2, (C.Max.Y - ClaimTop - Pad) / FMath::Max(1, ClaimButtons.Num()));
	for (int32 I = 0; I < ClaimButtons.Num(); ++I)
		PlaceTapButton(ClaimButtons[I], Box(C.Min.X + Pad, ClaimTop + I * ClaimH, ColumnW - Pad * 2, ClaimH - Gap));
}

void UGearboundHud::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const FVector2D Size = MyGeometry.GetLocalSize();
	if (!Size.Equals(LastSize, 0.5))
	{
		LastSize = Size;
		Relayout(Size);
	}
	Refresh();
	if (bAutoplay) AutoplayTick(InDeltaTime, MyGeometry);
}

void UGearboundHud::AutoplayClick(const FGeometry& Geometry, const FVector2D& Local, const TCHAR* What)
{
	const FVector2D Screen = Geometry.LocalToAbsolute(Local);
	UE_LOG(LogGearboundHud, Display, TEXT("Autoplay click: %s at (%.0f, %.0f)"), What, Screen.X, Screen.Y);
	FSlateApplication& Slate = FSlateApplication::Get();
	const TSet<FKey> NoKeys;
	FPointerEvent Down(0, Screen, Screen, NoKeys, EKeys::LeftMouseButton, 0, FModifierKeysState());
	Slate.ProcessMouseButtonDownEvent(nullptr, Down);
	FPointerEvent Up(0, Screen, Screen, NoKeys, EKeys::LeftMouseButton, 0, FModifierKeysState());
	Slate.ProcessMouseButtonUpEvent(Up);
}

void UGearboundHud::AutoplayDrag(const FGeometry& Geometry, const FVector2D& FromLocal, const FVector2D& ToLocal, const TCHAR* What)
{
	// The same Slate route a mouse or touch drag takes: press, moves with the button held, release elsewhere.
	const FVector2D From = Geometry.LocalToAbsolute(FromLocal);
	const FVector2D To = Geometry.LocalToAbsolute(ToLocal);
	UE_LOG(LogGearboundHud, Display, TEXT("Autoplay drag: %s from (%.0f, %.0f) to (%.0f, %.0f)"), What, From.X, From.Y, To.X, To.Y);
	FSlateApplication& Slate = FSlateApplication::Get();
	const TSet<FKey> NoKeys;
	const TSet<FKey> Held = { EKeys::LeftMouseButton };
	FPointerEvent Down(0, From, From, NoKeys, EKeys::LeftMouseButton, 0, FModifierKeysState());
	Slate.ProcessMouseButtonDownEvent(nullptr, Down);
	FVector2D Last = From;
	for (int32 Step = 1; Step <= 4; ++Step)
	{
		const FVector2D Point = FMath::Lerp(From, To, Step / 4.0);
		FPointerEvent Move(0, Point, Last, Held, EKeys::Invalid, 0, FModifierKeysState());
		Slate.ProcessMouseMoveEvent(Move);
		Last = Point;
	}
	FPointerEvent Up(0, To, To, NoKeys, EKeys::LeftMouseButton, 0, FModifierKeysState());
	Slate.ProcessMouseButtonUpEvent(Up);
}

/// Sorted "gear@x,y tN rN" entries, to compare a board before and after a drag.
static FString BoardSignature(const GearBoard& Board)
{
	TArray<FString> Parts;
	for (const GearNode& Node : Board.Nodes())
		Parts.Add(FString::Printf(TEXT("%s@%d,%d t%d r%d"), UTF8_TO_TCHAR(Node.definitionId.c_str()), Node.x, Node.y, Node.tier, Node.rotationQuarterTurns));
	Parts.Sort();
	return FString::Join(Parts, TEXT("; "));
}

void UGearboundHud::AutoplayQuit()
{
	bAutoplay = false;
	if (APlayerController* Controller = GetOwningPlayer()) UKismetSystemLibrary::QuitGame(this, Controller, EQuitPreference::Quit, false);
}

void UGearboundHud::AutoplayShot(const TCHAR* Name)
{
	const FString Path = FPaths::ProjectSavedDir() / TEXT("Screenshots") / (FString(Name) + TEXT(".png"));
	FScreenshotRequest::RequestScreenshot(Path, true, false);
	UE_LOG(LogGearboundHud, Display, TEXT("Autoplay screenshot: %s"), *Path);
}

void UGearboundHud::AutoplayTick(float DeltaTime, const FGeometry& Geometry)
{
	AutoplayClock += DeltaTime;
	if (AutoplayClock < 0.5) return;
	AutoplayClock = 0;
	FGearboundBattleState* State = Battlefield.Get() != nullptr ? Battlefield->State() : nullptr;
	if (State == nullptr) return;
	auto Center = [this](int32 Button) { return TapButtons[Button].Rect.GetCenter(); };

	if (AutoplayStep == 0)
	{
		// Claim every ready reward first (Supply Log, star chest, Scrapstorm, weekly chest), one per tick.
		if (!State->Notice.IsEmpty() && AutoplayClaims > 0)
			UE_LOG(LogGearboundHud, Display, TEXT("Autoplay claim result: %s (scrap %lld, Vanguard x%lld)"), *State->Notice,
				static_cast<int64>(State->Progress ? State->Progress->Scrap() : 0), State->VanguardOwned());
		for (const int32 Button : ClaimButtons)
		{
			if (AutoplayClaims >= 8 || !TapButtons[Button].bShown || !TapButtons[Button].bEnabled) continue;
			++AutoplayClaims;
			State->Notice.Reset();
			AutoplayClick(Geometry, Center(Button), *TapButtons[Button].Label->GetText().ToString());
			return;
		}
		if (AutoplayClaims > 0 && !bClaimShot)
		{
			bClaimShot = true;
			AutoplayShot(TEXT("autoplay-1-campaign-claims"));
			return;
		}
		UE_LOG(LogGearboundHud, Display, TEXT("Autoplay boot: save %s, sequence %lld, %lld stars, node 2 %s"), *State->SaveLoadNote, State->SaveSequence,
			State->Progress ? State->Progress->TotalStars() : 0, State->IsUnlocked(1) ? TEXT("unlocked") : TEXT("locked"));
		if (State->PendingCheckpoint())
		{
			UE_LOG(LogGearboundHud, Display, TEXT("Autoplay boot: checkpoint %s wave %d (%s)"), UTF8_TO_TCHAR(State->PendingCheckpoint()->levelId.c_str()),
				State->PendingCheckpoint()->waveIndex + 1, State->PendingCheckpoint()->atIntermission ? TEXT("intermission") : TEXT("mid-wave"));
			AutoplayShot(TEXT("autoplay-1-campaign-resume"));
			AutoplayStep = 5;
			return;
		}
		AutoplayShot(TEXT("autoplay-1-campaign"));
		AutoplayClick(Geometry, Center(LevelButtons[0]), TEXT("route node 1"));
		AutoplayStep = 1;
		return;
	}
	if (State->Screen == EGearboundScreen::Campaign)
	{
		if (AutoplayStep == 5)
		{
			AutoplayClick(Geometry, Center(ResumeButton), TEXT("resume"));
			return;
		}
		if (AutoplayStep == 1)
		{
			AutoplayClick(Geometry, Center(LevelButtons[0]), TEXT("route node 1 (retry)"));
			return;
		}
		// Screenshots are written at the end of the frame, so each capture gets a tick before the next step.
		if (AutoplayStep == 3)
		{
			UE_LOG(LogGearboundHud, Display, TEXT("Autoplay back on the campaign: %lld stars, node 2 %s"), State->Progress ? State->Progress->TotalStars() : 0,
				State->IsUnlocked(1) ? TEXT("unlocked") : TEXT("locked"));
			AutoplayShot(TEXT("autoplay-5-campaign-after"));
			AutoplayStep = 4;
		}
		else if (AutoplayStep == 4)
		{
			bAutoplay = false;
			if (APlayerController* Controller = GetOwningPlayer()) UKismetSystemLibrary::QuitGame(this, Controller, EQuitPreference::Quit, false);
		}
		return;
	}
	if (!State->Session || !State->Workshop) return;
	const BattleSession& Session = *State->Session;
	const WorkshopController& Workshop = *State->Workshop;
	const BattlePhase Phase = Session.Phase();

	if (Phase == BattlePhase::Victory || Phase == BattlePhase::Defeat)
	{
		if (AutoplayStep != 30) UE_LOG(LogGearboundHud, Display, TEXT("Autoplay result: %s, %d stars, fortress %d, waves %d/%d"), Phase == BattlePhase::Victory ? TEXT("victory") : TEXT("defeat"),
			State->ResultStars, Session.Combat().FortressHealth(), Session.WaveIndex() + 1, static_cast<int>(Session.Waves().size()));
		if (AutoplayStep != 30)
		{
			for (const FGearboundBattleState::FGrant& Grant : State->ResultGrants)
			UE_LOG(LogGearboundHud, Display, TEXT("Autoplay grant: +%lld %s from %s"), Grant.Amount, *Grant.Asset, *Grant.Source);
		UE_LOG(LogGearboundHud, Display, TEXT("Autoplay result grants: %d, workshop scrap %lld"), State->ResultGrants.Num(), State->Progress ? State->Progress->Save().Scrap() : 0);
		AutoplayShot(TEXT("autoplay-4-result"));
			AutoplayStep = 30;
			return;
		}
		AutoplayClick(Geometry, Center(ContinueButton), TEXT("continue"));
		AutoplayStep = 3;
		return;
	}
	if (Phase == BattlePhase::Combat)
	{
		// The pause menu: after a mid-wave resume (5-7) and from MENU in wave 1 (8). Each step checks that no tick ran.
		if (AutoplayStep == 5)
		{
			int OpeningAlive = 0;
			for (const Combatant& Unit : Session.Combat().Combatants())
				if (Unit.id >= OpeningSoldierFirstId && Unit.faction == CombatFaction::Friendly && Unit.state != CombatState::Dead) ++OpeningAlive;
			UE_LOG(LogGearboundHud, Display, TEXT("Autoplay resumed: wave %d/%d in combat, fortress %d, %d gears, %d scrap, %s at tick %d, %d opening soldiers on the field"), Session.WaveIndex() + 1,
				static_cast<int>(Session.Waves().size()), Session.Combat().FortressHealth(), static_cast<int>(Workshop.Board().Nodes().size()), Workshop.BattleScrapBalance(),
				State->bPaused ? TEXT("paused") : TEXT("running"), Session.ElapsedTicks(), OpeningAlive);
			AutoplayPausedTicks = Session.ElapsedTicks();
			AutoplayShot(TEXT("autoplay-resumed-paused"));
			AutoplayStep = 51;
			return;
		}
		if (AutoplayStep == 51)
		{
			AutoplayClick(Geometry, Center(PauseSecondaryButton), TEXT("abandon mission..."));
			AutoplayStep = 6;
			return;
		}
		if (AutoplayStep == 6)
		{
			UE_LOG(LogGearboundHud, Display, TEXT("Autoplay pause menu: confirming abandon %s, ticks %d -> %d"), State->bConfirmAbandon ? TEXT("yes") : TEXT("no"),
				AutoplayPausedTicks, Session.ElapsedTicks());
			AutoplayShot(TEXT("autoplay-confirm-abandon"));
			AutoplayStep = 61;
			return;
		}
		if (AutoplayStep == 61)
		{
			AutoplayClick(Geometry, Center(PauseSecondaryButton), TEXT("keep playing"));
			AutoplayStep = 7;
			return;
		}
		if (AutoplayStep == 7 || AutoplayStep == 8)
		{
			UE_LOG(LogGearboundHud, Display, TEXT("Autoplay pause menu: %s, still paused %s, ticks %d -> %d"), AutoplayStep == 8 ? TEXT("from MENU") : TEXT("kept playing"),
				State->bPaused ? TEXT("yes") : TEXT("no"), AutoplayPausedTicks, Session.ElapsedTicks());
			AutoplayClick(Geometry, Center(PausePrimaryButton), TEXT("resume play"));
			AutoplayStep = 2;
			return;
		}
		const bool bInterruptWave1 = AutoplayInterrupt == TEXT("wave1") && Session.WaveIndex() == 0 && Session.ElapsedTicks() > 0;
		const bool bInterruptWave2 = AutoplayInterrupt == TEXT("wave2") && Session.WaveIndex() == 1 && Session.ElapsedTicks() > 0;
		if (bInterruptWave1 || bInterruptWave2)
		{
			UE_LOG(LogGearboundHud, Display, TEXT("Autoplay interrupts wave %d with %d opening soldiers (checkpoint %s)"), Session.WaveIndex() + 1, State->OpeningSoldiers(),
				State->PendingCheckpoint() ? TEXT("saved") : TEXT("missing"));
			AutoplayQuit();
			return;
		}
		if (AutoplayStep == 2 && !bMenuTested && Session.WaveIndex() == 0 && Session.ElapsedTicks() > 90)
		{
			bMenuTested = true;
			AutoplayPausedTicks = Session.ElapsedTicks();
			AutoplayClick(Geometry, Center(MapButton), TEXT("menu"));
			AutoplayStep = 8;
			return;
		}
		if (AutoplayStep == 2 && Session.ElapsedTicks() > 240 && !bCombatShot)
		{
			AutoplayShot(TEXT("autoplay-3-combat"));
			bCombatShot = true;
			AutoplayStep = 21;
		}
		// Steer the hero toward the enemy nearest the fortress, as a player would, through the lane buttons.
		const Combatant* Target = nullptr;
		for (const Combatant& Unit : Session.Combat().Combatants())
			if (Unit.faction == CombatFaction::Enemy && Unit.IsAlive() && (Target == nullptr || Unit.positionMm < Target->positionMm)) Target = &Unit;
		const Combatant* Hero = Session.Combat().Find(Session.HeroId());
		if (Target != nullptr && Hero != nullptr && Hero->IsAlive() && Hero->lane != Target->lane)
		{
			AutoplayClick(Geometry, LaneRects[Target->lane].GetCenter(), TEXT("lane button"));
		}
		else if (Session.SpecialReady())
		{
			AutoplayClick(Geometry, SpecialRect.GetCenter(), TEXT("quake"));
		}
		return;
	}
	if (!State->CanEdit()) return;
	if (Phase == BattlePhase::Intermission && AutoplayStep == 5)
	{
		UE_LOG(LogGearboundHud, Display, TEXT("Autoplay resumed at intermission after wave %d: fortress %d, %d gears, %d scrap, can edit %s"), Session.WaveIndex() + 1,
			Session.Combat().FortressHealth(), static_cast<int>(Workshop.Board().Nodes().size()), Workshop.BattleScrapBalance(), State->CanEdit() ? TEXT("yes") : TEXT("no"));
		AutoplayShot(TEXT("autoplay-resumed-intermission"));
		AutoplayStep = 52;
		return;
	}
	if (Phase == BattlePhase::Intermission && AutoplayInterrupt == TEXT("intermission") && State->PendingCheckpoint() && State->PendingCheckpoint()->atIntermission)
	{
		UE_LOG(LogGearboundHud, Display, TEXT("Autoplay interrupts the intermission after wave %d: fortress %d, %d gears, %d scrap"), Session.WaveIndex() + 1,
			Session.Combat().FortressHealth(), static_cast<int>(Workshop.Board().Nodes().size()), Workshop.BattleScrapBalance());
		AutoplayQuit();
		return;
	}

	// Building: place the gear in hand on an empty cell where it would be powered.
	if (Workshop.Hand())
	{
		// Rows feed lanes (gear_rules.json outputLaneByRow 0,0,1,2,2): try the rows of each lane in turn.
		// Rows of lanes no press covers yet come first.
		bool bCovered[3] = { false, false, false };
		for (const GearNode& Node : Workshop.Board().Nodes())
			if (Node.definitionId == "unit.rivetguard") bCovered[Node.y <= 1 ? 0 : Node.y == 2 ? 1 : 2] = true;
		TArray<int> RowOrder = { 3, 1, 2, 4, 0 };
		RowOrder.StableSort([&bCovered](int A, int B) { return !bCovered[A <= 1 ? 0 : A == 2 ? 1 : 2] && bCovered[B <= 1 ? 0 : B == 2 ? 1 : 2]; });
		for (const int Y : RowOrder)
			for (int X = 0; X < 5; ++X)
			{
				if (Workshop.Board().At(X, Y) != nullptr) continue;
				const PlacementPreview Preview = Workshop.PreviewAt(X, Y);
				if (!Preview.valid || !Preview.state || *Preview.state != NetworkState::Powered) continue;
				AutoplayClick(Geometry, BoardRect.Min + FVector2D((X + 0.5) * CellSize, (Y + 0.5) * CellSize), TEXT("board cell"));
				if (++AutoplayBuys == 1) AutoplayShot(TEXT("autoplay-2-workshop"));
				return;
			}
		AutoplayClick(Geometry, Center(SellButton), TEXT("cancel buy (no powered cell)"));
		return;
	}
	// Once per run before wave 1, ahead of merging so nothing changes between the two drags: drag a gear to an empty cell, then drag it back, and check the board is as before.
	if (Session.Phase() == BattlePhase::Preparation && DragTest < 2)
	{
		if (DragTest == 0)
		{
			for (const GearNode& Node : Workshop.Board().Nodes())
			{
				if (Node.kind == GearKind::Core) continue;
				for (int Y = 0; Y < 5 && DragTest == 0; ++Y)
					for (int X = 0; X < 5 && DragTest == 0; ++X)
					{
						if (Workshop.Board().At(X, Y) != nullptr) continue;
						DragBefore = BoardSignature(Workshop.Board());
						DragFrom = FIntPoint(Node.x, Node.y);
						DragTo = FIntPoint(X, Y);
						AutoplayDrag(Geometry, CellCenter(Node.x, Node.y), CellCenter(X, Y), TEXT("move gear"));
						const GearNode* Moved = State->Workshop->Board().At(X, Y);
						UE_LOG(LogGearboundHud, Display, TEXT("Autoplay drag-move (%d,%d) -> (%d,%d): %s, source cell %s"), DragFrom.X, DragFrom.Y, X, Y,
							Moved != nullptr ? *FString(UTF8_TO_TCHAR(Moved->definitionId.c_str())) : TEXT("target empty"),
							State->Workshop->Board().At(DragFrom.X, DragFrom.Y) == nullptr ? TEXT("empty") : TEXT("still filled"));
						AutoplayShot(TEXT("autoplay-drag-moved"));
						DragTest = 1;
					}
				if (DragTest == 1) return;
			}
			DragTest = 2;
		}
		else
		{
			AutoplayDrag(Geometry, CellCenter(DragTo.X, DragTo.Y), CellCenter(DragFrom.X, DragFrom.Y), TEXT("move gear back"));
			const FString After = BoardSignature(State->Workshop->Board());
			UE_LOG(LogGearboundHud, Display, TEXT("Autoplay drag-move back: board %s"), After == DragBefore ? TEXT("matches the board before the drag") : *(TEXT("differs: ") + After));
			DragTest = 2;
			return;
		}
	}
	// Merge: drag a gear onto an identical twin (same gear, same tier).
	const std::vector<GearNode>& Nodes = Workshop.Board().Nodes();
	for (const GearNode& A : Nodes)
		for (const GearNode& B : Nodes)
		{
			// Only twins that feed the same lane (rows 0,0,1,2,2 to lanes), so a merge never uncovers a lane.
			auto LaneOf = [](int Row) { return Row <= 1 ? 0 : Row == 2 ? 1 : 2; };
			if (&A == &B || A.definitionId != B.definitionId || A.tier != B.tier || A.tier >= 3 || LaneOf(A.y) != LaneOf(B.y)) continue;
			// Drag one twin onto the other (press, move, release), the drag-merge a player makes.
			const int MergesBefore = Workshop.MergesThisMission();
			const size_t GearsBefore = Nodes.size();
			const FString Name = UTF8_TO_TCHAR(A.definitionId.c_str());
			const int FromX = A.x, FromY = A.y, ToX = B.x, ToY = B.y, Tier = A.tier;
			AutoplayDrag(Geometry, CellCenter(FromX, FromY), CellCenter(ToX, ToY), TEXT("merge twin"));
			// The merged gear keeps the top-left of the two cells and stays selected.
			const auto& Sel = State->Workshop->Selected();
			const GearNode* Merged = Sel ? State->Workshop->Board().At(Sel->first, Sel->second) : nullptr;
			UE_LOG(LogGearboundHud, Display, TEXT("Autoplay drag-merge %s t%d (%d,%d) onto (%d,%d): merges %d -> %d, gears %d -> %d, merged gear t%d at (%d,%d)"), *Name, Tier,
				FromX, FromY, ToX, ToY, MergesBefore, State->Workshop->MergesThisMission(), static_cast<int>(GearsBefore),
				static_cast<int>(State->Workshop->Board().Nodes().size()), Merged != nullptr ? Merged->tier : 0, Merged != nullptr ? Merged->x : -1, Merged != nullptr ? Merged->y : -1);
			return;
		}
	// Cover all three lanes with rivetguard presses first (mission_balance_test.dart: covering both side lanes
	// clears node 1), rerolling for one when it is not offered; then buy any affordable offer.
	int32 Presses = 0;
	for (const GearNode& Node : Nodes) Presses += Node.definitionId == "unit.rivetguard" ? 1 : 0;
	const bool bNeedPress = Presses < 3;
	for (int32 I = 0; I < OfferButtons.Num(); ++I)
	{
		if (!TapButtons[OfferButtons[I]].bEnabled || I >= static_cast<int32>(Workshop.Offers().size()) || !Workshop.Offers()[I]) continue;
		if (bNeedPress && *Workshop.Offers()[I] != "unit.rivetguard") continue;
		AutoplayClick(Geometry, Center(OfferButtons[I]), TEXT("shop offer"));
		return;
	}
	if (bNeedPress && RerollButton != INDEX_NONE && TapButtons[RerollButton].bEnabled && Workshop.BattleScrapBalance() - Workshop.RerollPrice() >= 5)
	{
		AutoplayClick(Geometry, Center(RerollButton), TEXT("reroll for a press"));
		return;
	}
	// Equip a Vanguard Drop when one is owned, so wave 1 shows its three soldiers.
	const bool bFirstWave = Session.Phase() == BattlePhase::Preparation;
	if (bFirstWave && !State->bUseVanguard && TapButtons[VanguardButton].bEnabled)
	{
		AutoplayClick(Geometry, Center(VanguardButton), TEXT("equip Vanguard"));
		return;
	}
	UE_LOG(LogGearboundHud, Display, TEXT("Autoplay starts wave %d with %d gears and %d scrap"), Session.Phase() == BattlePhase::Intermission ? Session.WaveIndex() + 2 : 1,
		static_cast<int>(Workshop.Board().Nodes().size()), Workshop.BattleScrapBalance());
	const int64 VanguardBefore = State->VanguardOwned();
	AutoplayClick(Geometry, Center(StartButton), TEXT("start wave"));
	if (bFirstWave)
		UE_LOG(LogGearboundHud, Display, TEXT("Autoplay wave 1 opening soldiers: %d (streak %lld, Vanguard %s, owned %lld -> %lld)"), State->OpeningSoldiers(),
			State->WinStreak(), State->bUseVanguard ? TEXT("used") : TEXT("not used"), VanguardBefore, State->VanguardOwned());
	AutoplayStep = 2;
}

void UGearboundHud::Refresh()
{
	AGearboundBattlefield* Field = Battlefield.Get();
	FGearboundBattleState* State = Field != nullptr ? Field->State() : nullptr;
	if (State == nullptr)
	{
		PhaseText->SetText(FText::FromString(Field != nullptr && !Field->LoadError().IsEmpty() ? Field->LoadError() : TEXT("LOADING")));
		HideMission();
		return;
	}
	if (State->Screen == EGearboundScreen::Campaign || !State->Session)
	{
		HideMission();
		RefreshCampaign();
		return;
	}
	CampaignBackdrop->SetVisibility(ESlateVisibility::Hidden);
	CampaignTitle->SetVisibility(ESlateVisibility::Hidden);
	for (const int32 Button : LevelButtons) ShowTapButton(Button, false);
	ShowTapButton(ResumeButton, false);
	ShowTapButton(AbandonButton, false);
	for (const int32 Button : ClaimButtons) ShowTapButton(Button, false);
	RewardsTitle->SetVisibility(ESlateVisibility::Hidden);

	const BattleSession& Session = *State->Session;
	const CombatSimulation& Combat = Session.Combat();
	const int Waves = static_cast<int>(Session.Waves().size());

	FString Phase;
	switch (Session.Phase())
	{
	case BattlePhase::Preparation: Phase = FString::Printf(TEXT("WAVE 1/%d%sBUILD"), Waves, Dot); break;
	case BattlePhase::Combat: Phase = FString::Printf(TEXT("WAVE %d/%d%sTICK %d"), Session.WaveIndex() + 1, Waves, Dot, Session.ElapsedTicks()); break;
	case BattlePhase::Intermission: Phase = FString::Printf(TEXT("WAVE %d CLEAR%s+%d SCRAP%sBUILD"), Session.WaveIndex() + 1, Dot, Session.LastWaveReward(), Dot); break;
	// Battle scrap is spent inside the mission; the result panel lists what the ledger actually granted.
	case BattlePhase::Victory: Phase = TEXT("MISSION CLEAR"); break;
	case BattlePhase::Defeat: Phase = TEXT("WAYFARER DISABLED"); break;
	}
	PhaseText->SetText(FText::FromString(Phase));
	NoticeText->SetText(FText::FromString(State->Notice));
	NoticeText->SetVisibility(State->Notice.IsEmpty() ? ESlateVisibility::Hidden : ESlateVisibility::HitTestInvisible);
	if (State->bDemo)
	{
		TitleText->SetText(FText::FromString(TEXT("COPPERWASH PASS")));
		ScrapText->SetText(FText::FromString(FString::Printf(TEXT("+%d SCRAP%sRUN %d"), Session.ScrapReward(), Dot, State->Attempt)));
	}
	else
	{
		TitleText->SetText(FText::FromString(LevelName(State->Levels[State->LevelIndex].Id)));
		ScrapText->SetText(FText::FromString(FString::Printf(TEXT("%d SCRAP"), State->Workshop ? State->Workshop->BattleScrapBalance() : 0)));
	}
	FortressText->SetText(FText::FromString(FString::Printf(TEXT("FORTRESS %d/%d"), FMath::Max(0, Combat.FortressHealth()), Combat.FortressMaxHealth())));

	const Combatant* Hero = Combat.Find(Session.HeroId());
	const bool bHeroUp = Hero != nullptr && Hero->IsAlive();
	HeroHealth->SetPercent(bHeroUp ? float(Hero->health) / FMath::Max(1, Hero->maxHealth) : 0.f);
	HeroSp->SetPercent(float(Session.HeroSp()) / FMath::Max(1, Session.Special().spMax));
	HeroText->SetText(FText::FromString(bHeroUp ? TEXT("RIVET")
		: FString::Printf(TEXT("RIVET%sBACK IN %.1fs"), Dot, Session.HeroRecoveryRemaining() / float(FGearboundBattleState::TicksPerSecond))));
	const bool bCombat = Session.Phase() == BattlePhase::Combat;
	for (int32 Lane = 0; Lane < 3; ++Lane)
	{
		const bool bHere = bHeroUp && Hero->lane == Lane;
		LaneButtons[Lane]->SetBackgroundColor(Color(bHere ? "hud.buttonSelected" : "hud.buttonIdle"));
		LaneButtons[Lane]->SetIsEnabled(bCombat && bHeroUp);
	}
	const bool bReady = Session.SpecialReady();
	SpecialButton->SetIsEnabled(bReady);
	SpecialButton->SetBackgroundColor(Color(bReady ? "hud.buttonSpecial" : "hud.buttonIdle"));

	RefreshWorkshop();
	RefreshBoard();

	// Result panel once the mission ends (not in the unattended demo, which restarts by itself); the pause menu
	// uses the same panel.
	const bool bEnded = !State->bDemo && (Session.Phase() == BattlePhase::Victory || Session.Phase() == BattlePhase::Defeat);
	const bool bPauseMenu = State->bPaused && !bEnded;
	const bool bPanel = bEnded || bPauseMenu;
	ResultBackdrop->SetVisibility(bPanel ? ESlateVisibility::Visible : ESlateVisibility::Hidden);
	ResultTitle->SetVisibility(bPanel ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	ResultDetail->SetVisibility(bPanel ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	ResultRewards->SetVisibility(bEnded ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	if (bPauseMenu)
	{
		ResultTitle->SetText(FText::FromString(State->bConfirmAbandon ? TEXT("ABANDON THIS MISSION?") : TEXT("PAUSED")));
		ResultDetail->SetText(FText::FromString(State->bConfirmAbandon
			? FString(TEXT("YOUR OVERCLOCK STREAK RESETS.\nSTARS, SCRAP AND BOOSTERS YOU OWN ARE KEPT."))
			: FString::Printf(TEXT("WAVE %d/%d%sFORTRESS %d/%d"), Session.WaveIndex() + 1, Waves, Dot, Combat.FortressHealth(), Combat.FortressMaxHealth())));
	}
	ShowTapButton(PausePrimaryButton, bPauseMenu, true, State->bConfirmAbandon ? TEXT("ABANDON MISSION") : TEXT("RESUME"),
		State->bConfirmAbandon ? "hud.buttonIdle" : "hud.buttonSelected");
	ShowTapButton(PauseSecondaryButton, bPauseMenu, true, State->bConfirmAbandon ? TEXT("KEEP PLAYING") : TEXT("ABANDON MISSION..."),
		State->bConfirmAbandon ? "hud.buttonSelected" : "hud.buttonIdle");
	if (bEnded)
	{
		const bool bWon = Session.Phase() == BattlePhase::Victory;
		ResultTitle->SetText(FText::FromString(bWon ? TEXT("MISSION CLEAR") : TEXT("WAYFARER DISABLED")));
		ResultDetail->SetText(FText::FromString(bWon
			? FString::Printf(TEXT("%d/3 STARS%sFORTRESS %d/%d"), State->ResultStars, Dot, FMath::Max(0, Combat.FortressHealth()), Combat.FortressMaxHealth())
			: FString::Printf(TEXT("WAVE %d/%d%sREBUILD AND TRY AGAIN"), Session.WaveIndex() + 1, Waves, Dot)));
		ResultRewards->SetText(FText::FromString(GrantSummary(State->ResultGrants)));
	}
	ShowTapButton(RetryButton, bEnded, true, TEXT("RETRY"));
	ShowTapButton(ContinueButton, bEnded, true, TEXT("CONTINUE"), "hud.buttonSelected");
}

void UGearboundHud::HideMission()
{
	for (const int32 Button : OfferButtons) ShowTapButton(Button, false);
	for (const int32 Button : HoldButtons) ShowTapButton(Button, false);
	for (const int32 Button : { RerollButton, MapButton, UndoButton, SellButton, StartButton, VanguardButton, RetryButton, ContinueButton, PausePrimaryButton, PauseSecondaryButton })
		ShowTapButton(Button, false);
	ResultBackdrop->SetVisibility(ESlateVisibility::Hidden);
	ResultTitle->SetVisibility(ESlateVisibility::Hidden);
	ResultDetail->SetVisibility(ESlateVisibility::Hidden);
	ResultRewards->SetVisibility(ESlateVisibility::Hidden);
	NoticeText->SetVisibility(ESlateVisibility::Hidden);
}

void UGearboundHud::RefreshCampaign()
{
	AGearboundBattlefield* Field = Battlefield.Get();
	FGearboundBattleState* State = Field != nullptr ? Field->State() : nullptr;
	CampaignBackdrop->SetVisibility(ESlateVisibility::Visible);
	CampaignTitle->SetVisibility(ESlateVisibility::HitTestInvisible);
	TitleText->SetText(FText::FromString(TEXT("GEARBOUND")));
	const int64 TotalStars = State != nullptr && State->Progress ? State->Progress->TotalStars() : 0;
	ScrapText->SetText(FText::FromString(FString::Printf(TEXT("%lld STARS"), TotalStars)));
	// A save from a newer game version is never overwritten; say so, since nothing this session will be kept.
	const FString Title = State != nullptr && !State->Notice.IsEmpty() ? State->Notice
		: State != nullptr && State->bSaveBlocked ? FString(TEXT("NEWER SAVE FOUND: PROGRESS NOT SAVED"))
		: FString(TEXT("CAMPAIGN ROUTE"));
	// Notices can be longer than the column: shrink to fit, never below the minimum type size.
	if (!CampaignTitle->GetText().ToString().Equals(Title, ESearchCase::CaseSensitive) || CampaignTitleFitWidth != CampaignTitleWidth)
	{
		CampaignTitle->SetText(FText::FromString(Title));
		FitText(CampaignTitle, CampaignTitleWidth);
		CampaignTitleFitWidth = CampaignTitleWidth;
	}
	for (int32 I = 0; I < LevelButtons.Num(); ++I)
	{
		if (State == nullptr || I >= static_cast<int32>(State->Levels.size()))
		{
			ShowTapButton(LevelButtons[I], false);
			continue;
		}
		const bool bUnlocked = State->IsUnlocked(I);
		const int Stars = State->BestStars(I);
		const FString Label = LevelName(State->Levels[I].Id) + Dot
			+ (!bUnlocked ? FString(TEXT("LOCKED")) : Stars > 0 ? FString::Printf(TEXT("%d/3 STARS"), Stars) : FString(TEXT("NEW")));
		ShowTapButton(LevelButtons[I], true, bUnlocked, Label, bUnlocked && Stars == 0 ? "hud.buttonSelected" : "hud.buttonIdle");
	}
	const auto& Pending = State != nullptr ? State->PendingCheckpoint() : std::optional<MissionCheckpoint>();
	if (Pending)
	{
		const FString Where = Pending->atIntermission ? FString::Printf(TEXT("WAVE %d CLEAR"), Pending->waveIndex + 1) : FString::Printf(TEXT("WAVE %d"), Pending->waveIndex + 1);
		ShowTapButton(ResumeButton, true, true, FString::Printf(TEXT("RESUME %s%s%s"), *LevelName(Pending->levelId), Dot, *Where), "hud.buttonSelected");
		ShowTapButton(AbandonButton, true, true, TEXT("ABANDON"));
	}
	else
	{
		ShowTapButton(ResumeButton, false);
		ShowTapButton(AbandonButton, false);
	}
	// Rewards: the streak and boosters on the header, then one claim per row (Flutter _RewardsCard and _EventCard).
	const bool bRewards = State != nullptr && State->Progress && !State->bDemo;
	RewardsTitle->SetVisibility(bRewards ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	if (bRewards)
		RewardsTitle->SetText(FText::FromString(FString::Printf(TEXT("REWARDS%sSTREAK %lld/%d%sVANGUARD x%lld"), Dot, State->WinStreak(),
			CampaignSave::WinStreakMaxLevel, Dot, State->VanguardOwned())));
	for (int32 I = 0; I < ClaimButtons.Num(); ++I)
	{
		if (!bRewards)
		{
			ShowTapButton(ClaimButtons[I], false);
			continue;
		}
		const FGearboundBattleState::FClaimRow Row = State->ClaimRow(static_cast<FGearboundBattleState::EClaim>(I));
		ShowTapButton(ClaimButtons[I], true, Row.bReady, Row.Label, Row.bReady ? "hud.buttonSelected" : "hud.buttonIdle");
	}
}

void UGearboundHud::RefreshWorkshop()
{
	FGearboundBattleState* State = Battlefield.Get() != nullptr ? Battlefield->State() : nullptr;
	const bool bWorkshop = State != nullptr && State->Workshop && !State->bDemo;
	if (!bWorkshop)
	{
		HideMission();
		return;
	}
	const WorkshopController& Workshop = *State->Workshop;
	const bool bEdit = State->CanEdit();
	UGearboundArt* Art = Battlefield->Art();
	const std::vector<ShopOffer>& Offers = Workshop.Offers();
	for (int32 ShopSlot = 0; ShopSlot < ShopSlots; ++ShopSlot)
	{
		const bool bOffer = ShopSlot < static_cast<int32>(Offers.size()) && Offers[ShopSlot].has_value();
		const GearDefinition* Gear = bOffer ? Workshop.Definition(*Offers[ShopSlot]) : nullptr;
		const bool bHeld = ShopSlot < static_cast<int32>(Workshop.Held().size()) && Workshop.Held()[ShopSlot];
		const FString Label = Gear == nullptr ? FString(TEXT("SOLD")) : FString::Printf(TEXT("%s\n%d SCRAP"), *ShortGearName(Gear), Gear->cost);
		const bool bAfford = Gear != nullptr && Workshop.BattleScrapBalance() >= Gear->cost;
		ShowTapButton(OfferButtons[ShopSlot], true, bEdit && Gear != nullptr && bAfford && !Workshop.Hand(), Label, bHeld ? "board.frame" : "hud.buttonIdle");
		UImage* Icon = TapButtons[OfferButtons[ShopSlot]].Icon;
		UTexture2D* GearArt = Gear == nullptr ? nullptr : Art->Get(FString::Printf(TEXT("gears/%s_t01_v001"), UTF8_TO_TCHAR(Gear->id.c_str())));
		Icon->SetVisibility(GearArt != nullptr ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
		if (GearArt != nullptr) Icon->SetBrushFromTexture(GearArt);
		ShowTapButton(HoldButtons[ShopSlot], Gear != nullptr, bEdit, bHeld ? TEXT("HELD") : TEXT("HOLD"), bHeld ? "hud.buttonSelected" : "hud.column");
	}
	ShowTapButton(RerollButton, true, bEdit && !Workshop.AllHeld() && Workshop.BattleScrapBalance() >= Workshop.RerollPrice(),
		FString::Printf(TEXT("REROLL\n%d"), Workshop.RerollPrice()));
	// During a mission MAP opens the pause menu (abandoning needs a confirmation); before the first wave it leaves.
	ShowTapButton(MapButton, true, !State->bPaused, State->MissionActive() ? TEXT("MENU") : TEXT("MAP"));
	ShowTapButton(UndoButton, true, Workshop.CanUndo(), TEXT("UNDO"));
	if (Workshop.Hand())
		ShowTapButton(SellButton, true, bEdit, TEXT("CANCEL BUY"));
	else
		ShowTapButton(SellButton, true, bEdit && Workshop.Selected().has_value(),
			Workshop.Selected() ? FString::Printf(TEXT("SELL +%d"), Workshop.SelectedSellValue()) : FString(TEXT("SELL")));
	const BattleSession& Session = *State->Session;
	const int NextWave = Session.Phase() == BattlePhase::Intermission ? Session.WaveIndex() + 2 : Session.WaveIndex() + 1;
	ShowTapButton(StartButton, true, bEdit && !Workshop.Hand(), bEdit ? FString::Printf(TEXT("START WAVE %d"), NextWave) : FString(TEXT("WAVE RUNNING")),
		bEdit && !Workshop.Hand() ? "hud.buttonSpecial" : "hud.buttonIdle");
	// Opening soldiers: the streak's free soldiers and the Vanguard choice, shown only before wave 1.
	if (Session.Phase() == BattlePhase::Preparation)
	{
		const int64 Streak = State->WinStreak();
		const int64 Owned = State->VanguardOwned();
		const bool bAllowed = State->VanguardAllowed();
		const FString StreakLine = Streak > 0 ? FString::Printf(TEXT("STREAK %lld: +%lld SOLDIER%s"), Streak, Streak, Streak == 1 ? TEXT("") : TEXT("S"))
			: FString(TEXT("NO STREAK SOLDIERS"));
		const FString VanguardLine = !bAllowed ? FString(TEXT("VANGUARD: WEEKLY LOCK"))
			: FString::Printf(TEXT("VANGUARD x%lld: %s"), Owned, State->bUseVanguard ? TEXT("ON") : TEXT("OFF"));
		ShowTapButton(VanguardButton, true, bEdit && bAllowed && (Owned > 0 || State->bUseVanguard), VanguardLine + TEXT("\n") + StreakLine,
			State->bUseVanguard ? "hud.buttonSelected" : "hud.buttonIdle");
	}
	else
		ShowTapButton(VanguardButton, false);
	BoardTitle->SetText(FText::FromString(!bEdit ? TEXT("WORKSHOP  ·  LOCKED") : Workshop.Hand()
		? FString::Printf(TEXT("PLACE %s"), *GearName(Workshop.Definition(*Workshop.Hand())))
		: FString(TEXT("WORKSHOP"))));
}

void UGearboundHud::RefreshBoard()
{
	AGearboundBattlefield* Field = Battlefield.Get();
	FGearboundBattleState* State = Field != nullptr ? Field->State() : nullptr;
	const GearBoard* BoardPtr = State != nullptr ? State->DisplayBoard() : nullptr;
	if (BoardPtr == nullptr) return;
	// Board: gear art by definition and tier, rotated by quarter turns, with the network state on top.
	UGearboundArt* Art = Field->Art();
	const GearBoard& Board = *BoardPtr;
	const GearNetworkResult& Network = State->DisplayNetwork;
	const std::optional<Cell> Selected = State->Workshop && State->CanEdit() ? State->Workshop->Selected() : std::nullopt;
	for (int32 Y = 0; Y < BoardSide; ++Y)
	{
		for (int32 X = 0; X < BoardSide; ++X)
		{
			const int32 I = Y * BoardSide + X;
			const GearNode* Node = Board.At(X, Y);
			UTexture2D* GearArt = Node == nullptr ? nullptr
				: Art->Get(FString::Printf(TEXT("gears/%s_t0%d_v001"), UTF8_TO_TCHAR(Node->definitionId.c_str()), Node->tier));
			if (GearArt == nullptr)
			{
				GearImages[I]->SetVisibility(ESlateVisibility::Hidden);
				OverlayImages[I]->SetVisibility(ESlateVisibility::Hidden);
				continue;
			}
			GearImages[I]->SetBrushFromTexture(GearArt);
			GearImages[I]->SetRenderTransformAngle(Node->rotationQuarterTurns * 90.f);
			GearImages[I]->SetVisibility(ESlateVisibility::HitTestInvisible);
			const GearNodeResult* Result = Network.Find(Node->id);
			const bool bSelected = Selected && Selected->first == X && Selected->second == Y;
			const TCHAR* StateName = bSelected ? TEXT("selected") : Result == nullptr ? TEXT("unpowered")
				: Result->state == NetworkState::Powered ? TEXT("powered")
				: Result->state == NetworkState::Jammed ? TEXT("jammed")
				: Result->state == NetworkState::Conflicted ? TEXT("conflicted") : TEXT("unpowered");
			UTexture2D* Overlay = Art->Get(FString::Printf(TEXT("gears/overlay_%s_v001"), StateName));
			OverlayImages[I]->SetVisibility(Overlay != nullptr ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
			if (Overlay != nullptr) OverlayImages[I]->SetBrushFromTexture(Overlay);
		}
	}

	// Network links between connected gears: amber when both ends are powered.
	int32 Used = 0;
	auto CellOf = [&Board](const std::string& Id) -> const GearNode*
	{
		for (const GearNode& Node : Board.Nodes())
			if (Node.id == Id) return &Node;
		return nullptr;
	};
	for (const auto& Edge : Network.edges)
	{
		if (Used >= MaxLinks) break;
		const GearNode* A = CellOf(Edge.first);
		const GearNode* B = CellOf(Edge.second);
		if (A == nullptr || B == nullptr) continue;
		const GearNodeResult* RA = Network.Find(A->id);
		const GearNodeResult* RB = Network.Find(B->id);
		const bool bPowered = RA != nullptr && RB != nullptr && RA->state == NetworkState::Powered && RB->state == NetworkState::Powered;
		const FVector2D CA = BoardRect.Min + FVector2D((A->x + 0.5) * CellSize, (A->y + 0.5) * CellSize);
		const FVector2D CB = BoardRect.Min + FVector2D((B->x + 0.5) * CellSize, (B->y + 0.5) * CellSize);
		const double Thick = CellSize * 0.12;
		const FVector2D Min(FMath::Min(CA.X, CB.X) - Thick / 2, FMath::Min(CA.Y, CB.Y) - Thick / 2);
		const FVector2D Max(FMath::Max(CA.X, CB.X) + Thick / 2, FMath::Max(CA.Y, CB.Y) + Thick / 2);
		UBorder* Link = Links[Used++];
		Place(Link, FBox2D(Min, Max));
		Link->SetBrushColor(Color(bPowered ? "board.linkPowered" : "board.linkIdle"));
		Link->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	for (int32 I = Used; I < MaxLinks; ++I) Links[I]->SetVisibility(ESlateVisibility::Hidden);
}

FReply UGearboundHud::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	const bool bHandled = HandleTap(InGeometry.AbsoluteToLocal(InMouseEvent.GetScreenSpacePosition()));
	if (bAutoplay) UE_LOG(LogGearboundHud, Display, TEXT("HUD pointer down: %s"), bHandled ? TEXT("handled") : TEXT("no target"));
	if (bHandled) return FReply::Handled().CaptureMouse(TakeWidget());
	return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

FReply UGearboundHud::NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	const bool bHandled = HandlePointerUp(InGeometry.AbsoluteToLocal(InMouseEvent.GetScreenSpacePosition()));
	return bHandled ? FReply::Handled().ReleaseMouseCapture() : Super::NativeOnMouseButtonUp(InGeometry, InMouseEvent);
}

bool UGearboundHud::HandleTap(const FVector2D& Local)
{
	bBoardPointerPending = false;
	AGearboundBattlefield* Field = Battlefield.Get();
	FGearboundBattleState* State = Field != nullptr ? Field->State() : nullptr;
	if (State == nullptr) return false;
	// Later buttons sit on top (hold chips over offers, the result over the mission), so search back to front.
	for (int32 I = TapButtons.Num() - 1; I >= 0; --I)
	{
		const FGearboundTapButton& Button = TapButtons[I];
		if (!Button.bShown || !Button.Rect.IsInside(Local)) continue;
		if (!Button.bEnabled) return true;
		switch (Button.Action)
		{
		case TapLevel: State->StartMission(Button.Index); break;
		case TapOffer: State->Buy(Button.Index); break;
		case TapHold: State->ToggleHold(Button.Index); break;
		case TapReroll: State->Reroll(); break;
		case TapMap:
			if (!State->Pause()) State->ReturnToCampaign();
			break;
		case TapUndo: State->Undo(); break;
		case TapSell:
			if (State->Workshop && State->Workshop->Hand()) State->CancelHand();
			else State->SellSelected();
			break;
		case TapStart: State->StartWave(); break;
		case TapVanguard: State->ToggleVanguard(); break;
		case TapClaim: State->ClaimReward(static_cast<FGearboundBattleState::EClaim>(Button.Index)); break;
		case TapRetry: State->RetryMission(); break;
		case TapContinue: State->ReturnToCampaign(); break;
		case TapResume: State->ResumeMission(); break;
		case TapAbandon: State->AbandonCheckpoint(); break;
		case TapPausePrimary:
			if (State->bConfirmAbandon) State->AbandonMission();
			else State->ResumePlay();
			break;
		case TapPauseSecondary: State->bConfirmAbandon = !State->bConfirmAbandon; break;
		default: break;
		}
		return true;
	}
	// Hero commands, when the press did not land on the UMG buttons themselves.
	if (State->Screen == EGearboundScreen::Mission && State->Session)
	{
		for (int32 Lane = 0; Lane < 3; ++Lane)
		{
			if (!LaneRects[Lane].IsInside(Local)) continue;
			if (LaneButtons[Lane]->GetIsEnabled()) CommandLane(Lane);
			return true;
		}
		if (SpecialRect.IsInside(Local))
		{
			if (SpecialButton->GetIsEnabled()) State->CommandSpecial();
			return true;
		}
	}
	// The board: place the gear in hand, select a gear, or merge the selection into a matching gear.
	if (State->Screen == EGearboundScreen::Mission && State->CanEdit() && CellSize > 0 && BoardRect.IsInside(Local))
	{
		const int32 X = FMath::Clamp(int32((Local.X - BoardRect.Min.X) / CellSize), 0, BoardSide - 1);
		const int32 Y = FMath::Clamp(int32((Local.Y - BoardRect.Min.Y) / CellSize), 0, BoardSide - 1);
		PointerDownCell = FIntPoint(X, Y);
		bBoardPointerPending = true;
		return true;
	}
	return false;
}

bool UGearboundHud::HandlePointerUp(const FVector2D& Local)
{
	if (!bBoardPointerPending) return false;
	bBoardPointerPending = false;
	AGearboundBattlefield* Field = Battlefield.Get();
	FGearboundBattleState* State = Field != nullptr ? Field->State() : nullptr;
	if (State == nullptr || State->Screen != EGearboundScreen::Mission || !State->CanEdit() || CellSize <= 0 || !BoardRect.IsInside(Local))
		return true;

	const FIntPoint Target(
		FMath::Clamp(int32((Local.X - BoardRect.Min.X) / CellSize), 0, BoardSide - 1),
		FMath::Clamp(int32((Local.Y - BoardRect.Min.Y) / CellSize), 0, BoardSide - 1));
	if (Target == PointerDownCell)
	{
		State->TapCell(Target.X, Target.Y);
		return true;
	}

	const GearBoard* Board = State->DisplayBoard();
	const GearNode* Source = Board != nullptr ? Board->At(PointerDownCell.X, PointerDownCell.Y) : nullptr;
	if (Source != nullptr) State->DropCell(PointerDownCell.X, PointerDownCell.Y, Target.X, Target.Y);
	else State->TapCell(Target.X, Target.Y);
	return true;
}

void UGearboundHud::CommandLane(int32 Lane)
{
	if (AGearboundBattlefield* Field = Battlefield.Get())
		if (FGearboundBattleState* State = Field->State()) State->CommandHeroLane(Lane);
}

void UGearboundHud::OnLane0() { CommandLane(0); }
void UGearboundHud::OnLane1() { CommandLane(1); }
void UGearboundHud::OnLane2() { CommandLane(2); }

void UGearboundHud::OnSpecial()
{
	if (AGearboundBattlefield* Field = Battlefield.Get())
		if (FGearboundBattleState* State = Field->State()) State->CommandSpecial();
}
