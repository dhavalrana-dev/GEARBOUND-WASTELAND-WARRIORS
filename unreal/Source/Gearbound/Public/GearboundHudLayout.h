// Where every HUD control sits, computed from the screen size alone (GB-008), so the layout can be checked
// without widgets: UGearboundHud::Relayout places its widgets from this, and Gearbound.Client.Layout measures it
// on phone, tablet and desktop sizes. Every rectangle is in the units of the size passed in, origin top-left.
// Sizes are authored for the tokens' 1080-unit reference column and scale with the column width (FontScale).
#pragma once

#include "CoreMinimal.h"
#include "GearboundLayout.h"

struct FGearboundHudLayout
{
	static constexpr int32 ShopSlots = 3;
	static constexpr int32 BoardSide = 5;

	FGearboundLayout Screen;
	/// Column width / 1080: the scale of every authored size and type size.
	double FontScale = 1;

	// Top bar and battlefield.
	FBox2D Title, Scrap, Phase, Fortress, Notice;
	/// Opening-soldier toggle, top-left of the empty battlefield before wave 1.
	FBox2D Vanguard;

	// Hero strip.
	FBox2D HeroText, HeroHealth, HeroSp;
	FBox2D Lanes[3];
	FBox2D Special;

	// Board: the frame, its title and the 5 x 5 cells inside BoardRect.
	FBox2D BoardFrame, BoardTitle, BoardRect;
	double CellSize = 0;
	/// Cell X, Y as a tap target (the whole cell; the drawn tile is inset).
	FBox2D Cell(int32 X, int32 Y) const
	{
		const FVector2D Min = BoardRect.Min + FVector2D(X * CellSize, Y * CellSize);
		return FBox2D(Min, Min + FVector2D(CellSize, CellSize));
	}

	// Shop strip and action bar.
	FBox2D Offers[ShopSlots];
	FBox2D Holds[ShopSlots];
	FBox2D Reroll;
	FBox2D Map, Undo, Sell, Start;

	// Result panel and pause menu (the same panel).
	FBox2D ResultBox, ResultTitle, ResultDetail, ResultRewards;
	FBox2D Retry, Continue, PausePrimary, PauseSecondary;

	// Campaign screen.
	FBox2D CampaignBox, CampaignTitle, RewardsTitle;
	TArray<FBox2D> Levels;
	FBox2D Resume, Abandon;
	TArray<FBox2D> Claims;

	static FBox2D Box(double X, double Y, double W, double H) { return FBox2D(FVector2D(X, Y), FVector2D(X + W, Y + H)); }

	/// ReferenceColumnWidth is the tokens' referenceColumnWidth (shared/art/ui_tokens.json).
	static FGearboundHudLayout Compute(const FVector2D& Size, int32 LevelCount, int32 ClaimCount, double ReferenceColumnWidth = 1080)
	{
		FGearboundHudLayout H;
		const FGearboundLayout& L = H.Screen = FGearboundLayout::Compute(Size);
		const FBox2D& F = L.Battlefield;
		const FBox2D& C = L.Column;
		const double ColumnW = C.Max.X - C.Min.X;
		H.FontScale = ColumnW / FMath::Max(1.0, ReferenceColumnWidth);
		const double Pad = 24 * H.FontScale;
		const double BarH = L.TopBar.Max.Y;
		const double Line = 48 * H.FontScale;
		// Touch rule (UI_UX_SPECIFICATION.md §9): 48 dp targets 8 dp apart. A phone column is at least 360 dp wide,
		// so 48 dp is at most 144 and 8 dp at most 24 of the 1080 reference units.
		const double Target = 144 * H.FontScale;
		const double Gap = 24 * H.FontScale;
		H.Title = Box(C.Min.X + Pad, (BarH - Line) * 0.5, ColumnW * 0.5, Line);
		H.Scrap = Box(C.Min.X + ColumnW * 0.45, (BarH - Line) * 0.5, ColumnW * 0.55 - Pad, Line);
		H.Phase = Box(F.Min.X + Pad, F.Max.Y - Line - 6, (F.Max.X - F.Min.X) * 0.7, Line);
		H.Fortress = Box(F.Max.X - ColumnW * 0.45, F.Min.Y + 6, ColumnW * 0.45 - Pad, Line);
		H.Vanguard = Box(F.Min.X + Pad, F.Min.Y + Pad, ColumnW * 0.46, Target);
		H.Notice = Box(F.Min.X + Pad, F.Max.Y - Line * 2 - 6, (F.Max.X - F.Min.X) - Pad * 2, Line);

		// Hero strip: name and bars on the left, lane and special commands on the right.
		const FBox2D& S = L.HeroStrip;
		const double StripW = S.Max.X - S.Min.X;
		const double StripH = S.Max.Y - S.Min.Y;
		const double InfoW = StripW * 0.32;
		H.HeroText = Box(S.Min.X + Pad, S.Min.Y + StripH * 0.08, InfoW, Line);
		H.HeroHealth = Box(S.Min.X + Pad, S.Min.Y + StripH * 0.48, InfoW - Pad, StripH * 0.16);
		H.HeroSp = Box(S.Min.X + Pad, S.Min.Y + StripH * 0.72, InfoW - Pad, StripH * 0.12);
		const double ButtonsLeft = S.Min.X + InfoW + Pad;
		const double ButtonsW = S.Max.X - Pad - ButtonsLeft;
		const double LaneW = FMath::Max((ButtonsW - Gap * 3) * 0.2, Target);
		const double ButtonH = FMath::Min(StripH, FMath::Max(StripH * 0.62, Target));
		const double ButtonTop = S.Min.Y + (StripH - ButtonH) * 0.5;
		for (int32 Lane = 0; Lane < 3; ++Lane) H.Lanes[Lane] = Box(ButtonsLeft + Lane * (LaneW + Gap), ButtonTop, LaneW, ButtonH);
		H.Special = Box(ButtonsLeft + 3 * (LaneW + Gap), ButtonTop, ButtonsW - 3 * (LaneW + Gap), ButtonH);

		// Board: a title line, then a square frame and the cells.
		const double TitleH = Line;
		const FBox2D Inner(L.Board.Min + FVector2D(0, TitleH), L.Board.Max);
		const double Side = FMath::Min(Inner.Max.X - Inner.Min.X, Inner.Max.Y - Inner.Min.Y);
		const double Frame = Side * 0.04;
		H.BoardRect = Box(Inner.Min.X + (Inner.Max.X - Inner.Min.X - Side) * 0.5 + Frame, Inner.Min.Y + Frame, Side - Frame * 2, Side - Frame * 2);
		H.CellSize = (H.BoardRect.Max.X - H.BoardRect.Min.X) / BoardSide;
		H.BoardFrame = FBox2D(H.BoardRect.Min - FVector2D(Frame, Frame), H.BoardRect.Max + FVector2D(Frame, Frame));
		H.BoardTitle = Box(H.BoardRect.Min.X - Frame, L.Board.Min.Y, ColumnW * 0.6, TitleH);

		// Shop strip: three offers with a hold toggle under each, and the reroll button.
		const FBox2D& Shop = L.ShopStrip;
		const double ShopH = Shop.Max.Y - Shop.Min.Y;
		const double ShopMargin = ShopH * 0.04;
		const double ChipH = FMath::Max(ShopH * 0.26, Target);
		const double CardTop = Shop.Min.Y + ShopMargin;
		const double CardH = ShopH - ChipH - Gap - ShopMargin * 2;
		const double ChipTop = CardTop + CardH + Gap;
		const double RerollW = ColumnW * 0.17;
		const double CardW = (ColumnW - Pad * 2 - Gap * ShopSlots - RerollW) / ShopSlots;
		for (int32 Slot = 0; Slot < ShopSlots; ++Slot)
		{
			const double Left = C.Min.X + Pad + Slot * (CardW + Gap);
			H.Offers[Slot] = Box(Left, CardTop, CardW, CardH);
			H.Holds[Slot] = Box(Left, ChipTop, CardW, ChipH);
		}
		H.Reroll = Box(C.Max.X - Pad - RerollW, CardTop, RerollW, ChipTop + ChipH - CardTop);

		// Action bar: map, undo, sell (or cancel the gear in hand), start wave.
		const FBox2D& Act = L.ActionBar;
		const double ActH = FMath::Min(Act.Max.Y - Act.Min.Y, FMath::Max((Act.Max.Y - Act.Min.Y) * 0.78, Target));
		const double ActTop = Act.Min.Y + (Act.Max.Y - Act.Min.Y - ActH) * 0.4;
		const double Usable = ColumnW - Pad * 2 - Gap * 3;
		double ActionX = C.Min.X + Pad;
		auto PutAction = [&](FBox2D& Out, double Share)
		{
			Out = Box(ActionX, ActTop, Usable * Share, ActH);
			ActionX += Usable * Share + Gap;
		};
		PutAction(H.Map, 0.17);
		PutAction(H.Undo, 0.19);
		PutAction(H.Sell, 0.27);
		PutAction(H.Start, 0.37);

		// Result panel over the battlefield and hero strip; the pause menu reuses it with wider buttons.
		H.ResultBox = FBox2D(FVector2D(C.Min.X, F.Min.Y), FVector2D(C.Max.X, S.Max.Y));
		const double ResultH = H.ResultBox.Max.Y - H.ResultBox.Min.Y;
		H.ResultTitle = Box(C.Min.X, H.ResultBox.Min.Y + ResultH * 0.14, ColumnW, Line * 1.2);
		H.ResultDetail = Box(C.Min.X, H.ResultBox.Min.Y + ResultH * 0.3, ColumnW, Line * 1.2);
		H.ResultRewards = Box(C.Min.X + Pad, H.ResultBox.Min.Y + ResultH * 0.41, ColumnW - Pad * 2, ResultH * 0.3);
		const double ResultButtonW = ColumnW * 0.34;
		const double ResultButtonH = FMath::Max(ResultH * 0.18, Target);
		const double ResultButtonTop = H.ResultBox.Min.Y + ResultH * 0.74;
		H.Retry = Box(C.Min.X + ColumnW * 0.5 - ResultButtonW - Gap, ResultButtonTop, ResultButtonW, ResultButtonH);
		H.Continue = Box(C.Min.X + ColumnW * 0.5 + Gap, ResultButtonTop, ResultButtonW, ResultButtonH);
		const double PauseButtonW = ColumnW * 0.42;
		H.PausePrimary = Box(C.Min.X + ColumnW * 0.5 - PauseButtonW - Gap, ResultButtonTop, PauseButtonW, ResultButtonH);
		H.PauseSecondary = Box(C.Min.X + ColumnW * 0.5 + Gap, ResultButtonTop, PauseButtonW, ResultButtonH);

		// Campaign: the route list, the resume row and the claims.
		H.CampaignBox = FBox2D(FVector2D(C.Min.X, L.TopBar.Max.Y), C.Max);
		H.CampaignTitle = Box(C.Min.X + Pad, H.CampaignBox.Min.Y + Pad, ColumnW - Pad * 2, Line);
		const double ListTop = H.CampaignBox.Min.Y + Pad * 2 + Line;
		// Route nodes in two columns, so twelve nodes, the resume row and the claims fit at 48 dp.
		const double RowH = Target + Gap;
		const double NodeW = (ColumnW - Pad * 2 - Gap) * 0.5;
		const int32 Rows = (LevelCount + 1) / 2;
		for (int32 I = 0; I < LevelCount; ++I) H.Levels.Add(Box(C.Min.X + Pad + (I % 2) * (NodeW + Gap), ListTop + (I / 2) * RowH, NodeW, Target));
		const double ResumeTop = ListTop + Rows * RowH - Gap + Pad;
		const double ResumeH = Target;
		const double ResumeW = (ColumnW - Pad * 2 - Gap) * 0.68;
		H.Resume = Box(C.Min.X + Pad, ResumeTop, ResumeW, ResumeH);
		H.Abandon = Box(C.Min.X + Pad + ResumeW + Gap, ResumeTop, ColumnW - Pad * 2 - Gap - ResumeW, ResumeH);
		const double RewardsTop = ResumeTop + ResumeH + Pad;
		H.RewardsTitle = Box(C.Min.X + Pad, RewardsTop, ColumnW - Pad * 2, Line);
		const double ClaimTop = RewardsTop + Line + Gap;
		for (int32 I = 0; I < ClaimCount; ++I) H.Claims.Add(Box(C.Min.X + Pad, ClaimTop + I * RowH, ColumnW - Pad * 2, Target));
		return H;
	}
};
