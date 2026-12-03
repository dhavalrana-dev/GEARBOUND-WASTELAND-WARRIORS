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
#include "Styling/CoreStyle.h"

using namespace gearbound::core;

namespace
{
	FLinearColor Hex(uint32 Rgb, float Alpha = 1.f)
	{
		FLinearColor Color = FLinearColor(FColor((Rgb >> 16) & 0xFF, (Rgb >> 8) & 0xFF, Rgb & 0xFF));
		Color.A = Alpha;
		return Color;
	}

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
}

template <typename T>
T* UGearboundHud::Add(T* Widget, int32 ZOrder)
{
	UCanvasPanelSlot* CanvasSlot = Root->AddChildToCanvas(Widget);
	CanvasSlot->SetZOrder(ZOrder);
	return Widget;
}

UTextBlock* UGearboundHud::MakeText(int32 Size, uint32 Rgb, bool bBold)
{
	UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>();
	Text->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size));
	ScaledTexts.Add(Text);
	BaseFontSizes.Add(Size);
	Text->SetColorAndOpacity(FSlateColor(Hex(Rgb)));
	Text->SetShadowOffset(FVector2D(1, 1));
	Text->SetShadowColorAndOpacity(Hex(0x000000, 0.6f));
	return Text;
}

UBorder* UGearboundHud::MakePanel(uint32 Rgb, float Alpha)
{
	UBorder* Panel = WidgetTree->ConstructWidget<UBorder>();
	Panel->SetBrushColor(Hex(Rgb, Alpha));
	Panel->SetPadding(FMargin(0));
	return Panel;
}

UButton* UGearboundHud::MakeButton(const FString& Label, UTextBlock*& OutText)
{
	UButton* Button = WidgetTree->ConstructWidget<UButton>();
	OutText = MakeText(28, 0xFFE8C8);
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
	for (int32 I = 0; I < 3; ++I) Backdrops.Add(Add(MakePanel(I == 0 ? 0x161C20 : 0x1F2427), 0));

	TitleText = Add(MakeText(34, 0xFFE8C8), 10);
	TitleText->SetText(FText::FromString(TEXT("COPPERWASH PASS")));
	ScrapText = Add(MakeText(34, 0xF4BF4F), 10);
	ScrapText->SetJustification(ETextJustify::Right);
	PhaseText = Add(MakeText(30, 0xFFE8C8), 10);
	FortressText = Add(MakeText(30, 0xFFE8C8), 10);
	FortressText->SetJustification(ETextJustify::Right);

	HeroText = Add(MakeText(30, 0xFFB447), 10);
	HeroText->SetText(FText::FromString(TEXT("RIVET")));
	HeroHealth = Add(WidgetTree->ConstructWidget<UProgressBar>(), 10);
	HeroHealth->SetFillColorAndOpacity(Hex(0xFFB447));
	HeroSp = Add(WidgetTree->ConstructWidget<UProgressBar>(), 10);
	HeroSp->SetFillColorAndOpacity(Hex(0x4AABB3));

	UTextBlock* Label = nullptr;
	for (int32 Lane = 0; Lane < 3; ++Lane)
	{
		UButton* Button = Add(MakeButton(FString::Printf(TEXT("LANE %d"), Lane + 1), Label), 10);
		LaneButtons.Add(Button);
	}
	LaneButtons[0]->OnClicked.AddDynamic(this, &UGearboundHud::OnLane0);
	LaneButtons[1]->OnClicked.AddDynamic(this, &UGearboundHud::OnLane1);
	LaneButtons[2]->OnClicked.AddDynamic(this, &UGearboundHud::OnLane2);
	UTextBlock* Special = nullptr;
	SpecialButton = Add(MakeButton(TEXT("QUAKE"), Special), 10);
	SpecialText = Special;
	SpecialButton->OnClicked.AddDynamic(this, &UGearboundHud::OnSpecial);

	BoardFrame = Add(MakePanel(0x3A2C22), 1);
	BoardTitle = Add(MakeText(28, 0xC9B79C), 10);
	BoardTitle->SetText(FText::FromString(TEXT("WORKSHOP")));
	for (int32 I = 0; I < BoardSide * BoardSide; ++I)
	{
		Cells.Add(Add(MakePanel(0x1D262B), 2));
		UImage* Gear = Add(WidgetTree->ConstructWidget<UImage>(), 4);
		Gear->SetVisibility(ESlateVisibility::Hidden);
		GearImages.Add(Gear);
		UImage* Overlay = Add(WidgetTree->ConstructWidget<UImage>(), 5);
		Overlay->SetVisibility(ESlateVisibility::Hidden);
		OverlayImages.Add(Overlay);
	}
	for (int32 I = 0; I < MaxLinks; ++I)
	{
		UBorder* Link = Add(MakePanel(0x5B666B), 3);
		Link->SetVisibility(ESlateVisibility::Hidden);
		Links.Add(Link);
	}
}

void UGearboundHud::Relayout(const FVector2D& Size)
{
	const FGearboundLayout L = FGearboundLayout::Compute(Size);
	// Font sizes are authored for a 1080-unit-wide column (a phone at the default DPI curve).
	const float FontScale = float((L.Column.Max.X - L.Column.Min.X) / 1080.0);
	for (int32 I = 0; I < ScaledTexts.Num(); ++I)
	{
		FSlateFontInfo Font = ScaledTexts[I]->GetFont();
		Font.Size = FMath::Max(8.f, BaseFontSizes[I] * FontScale);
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
	for (int32 Lane = 0; Lane < 3; ++Lane) Place(LaneButtons[Lane], Box(ButtonsLeft + Lane * (LaneW + Gap), ButtonTop, LaneW, ButtonH));
	Place(SpecialButton, Box(ButtonsLeft + 3 * (LaneW + Gap), ButtonTop, ButtonsW - 3 * (LaneW + Gap), ButtonH));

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
}

void UGearboundHud::Refresh()
{
	AGearboundBattlefield* Field = Battlefield.Get();
	FGearboundBattleState* State = Field != nullptr ? Field->State() : nullptr;
	if (State == nullptr || !State->Session)
	{
		PhaseText->SetText(FText::FromString(Field != nullptr && !Field->LoadError().IsEmpty() ? Field->LoadError() : TEXT("LOADING")));
		return;
	}
	const BattleSession& Session = *State->Session;
	const CombatSimulation& Combat = Session.Combat();
	const int Waves = static_cast<int>(Session.Waves().size());

	FString Phase;
	switch (Session.Phase())
	{
	case BattlePhase::Preparation: Phase = FString::Printf(TEXT("WAVE 1/%d%sREADY"), Waves, Dot); break;
	case BattlePhase::Combat: Phase = FString::Printf(TEXT("WAVE %d/%d%sTICK %d"), Session.WaveIndex() + 1, Waves, Dot, Session.ElapsedTicks()); break;
	case BattlePhase::Intermission: Phase = FString::Printf(TEXT("WAVE %d CLEAR%s+%d SCRAP%sNEXT WAVE"), Session.WaveIndex() + 1, Dot, Session.LastWaveReward(), Dot); break;
	case BattlePhase::Victory: Phase = FString::Printf(TEXT("MISSION CLEAR%s+%d SCRAP"), Dot, Session.ScrapReward()); break;
	case BattlePhase::Defeat: Phase = TEXT("WAYFARER DISABLED"); break;
	}
	PhaseText->SetText(FText::FromString(Phase));
	ScrapText->SetText(FText::FromString(FString::Printf(TEXT("+%d SCRAP%sRUN %d"), Session.ScrapReward(), Dot, State->Attempt)));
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
		LaneButtons[Lane]->SetBackgroundColor(bHere ? Hex(0xFFB447) : Hex(0x4A5A62));
		LaneButtons[Lane]->SetIsEnabled(bCombat && bHeroUp);
	}
	const bool bReady = Session.SpecialReady();
	SpecialButton->SetIsEnabled(bReady);
	SpecialButton->SetBackgroundColor(bReady ? Hex(0xD16A50) : Hex(0x4A5A62));

	// Board: gear art by definition and tier, rotated by quarter turns, with the network state on top.
	UGearboundArt* Art = Field->Art();
	const GearBoard& Board = Session.Board();
	const GearNetworkResult& Network = Session.Network();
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
			const TCHAR* StateName = Result == nullptr ? TEXT("unpowered")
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
		Link->SetBrushColor(bPowered ? Hex(0xFFC05B, 0.9f) : Hex(0x5B666B, 0.9f));
		Link->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	for (int32 I = Used; I < MaxLinks; ++I) Links[I]->SetVisibility(ESlateVisibility::Hidden);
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
