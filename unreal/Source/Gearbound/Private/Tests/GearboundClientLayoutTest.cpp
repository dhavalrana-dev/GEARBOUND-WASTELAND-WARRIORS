// Gearbound.Client.Layout (GB-008, task 6.6): the HUD layout (FGearboundHudLayout, the rectangles
// UGearboundHud::Relayout places its widgets in) measured on phone, tablet and desktop screens.
//
// Units: the project keeps Unreal's default DPI curve (UIScaleRule ShortestSide, 1080 -> 1.0, linear), so the
// HUD's Slate size is the screen with its shortest side scaled to 1080 units. One Slate unit is therefore
// shortestSideDp / 1080 dp. The touch rules come from shared/art/ui_tokens.json (UI_UX_SPECIFICATION.md §9):
// 48 dp minimum targets with 8 dp between them.
// Run headless: UnrealEditor-Cmd Gearbound.uproject -ExecCmds="Automation RunTests Gearbound.Client; Quit" -unattended -nullrhi
#include "GearboundHudLayout.h"

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	struct FScreenProfile
	{
		const TCHAR* Name;
		/// Screen size in dp (desktop: pixels at 100% scaling).
		double WidthDp;
		double HeightDp;
		/// The touch rule is required (phones and tablets of 19.5:9 or taller and tablets); otherwise only reported.
		bool bTouch;
	};

	struct FTarget
	{
		FString Name;
		FBox2D Rect;
	};

	constexpr int32 RouteNodes = 12;
	constexpr int32 Claims = 4;
	constexpr double MinTargetDp = 48;
	constexpr double MinGapDp = 8;

	/// Tap targets shown together on one screen.
	TArray<TArray<FTarget>> Screens(const FGearboundHudLayout& H)
	{
		TArray<FTarget> Workshop;
		Workshop.Add({ TEXT("vanguard"), H.Vanguard });
		for (int32 I = 0; I < 3; ++I) Workshop.Add({ FString::Printf(TEXT("lane %d"), I), H.Lanes[I] });
		Workshop.Add({ TEXT("special"), H.Special });
		for (int32 Y = 0; Y < FGearboundHudLayout::BoardSide; ++Y)
			for (int32 X = 0; X < FGearboundHudLayout::BoardSide; ++X) Workshop.Add({ FString::Printf(TEXT("cell %d,%d"), X, Y), H.Cell(X, Y) });
		for (int32 I = 0; I < FGearboundHudLayout::ShopSlots; ++I)
		{
			Workshop.Add({ FString::Printf(TEXT("offer %d"), I), H.Offers[I] });
			Workshop.Add({ FString::Printf(TEXT("hold %d"), I), H.Holds[I] });
		}
		Workshop.Add({ TEXT("reroll"), H.Reroll });
		Workshop.Add({ TEXT("map"), H.Map });
		Workshop.Add({ TEXT("undo"), H.Undo });
		Workshop.Add({ TEXT("sell"), H.Sell });
		Workshop.Add({ TEXT("start"), H.Start });
		TArray<FTarget> Result = { { TEXT("retry"), H.Retry }, { TEXT("continue"), H.Continue } };
		TArray<FTarget> Pause = { { TEXT("pause primary"), H.PausePrimary }, { TEXT("pause secondary"), H.PauseSecondary } };
		TArray<FTarget> Campaign;
		for (int32 I = 0; I < H.Levels.Num(); ++I) Campaign.Add({ FString::Printf(TEXT("node %d"), I + 1), H.Levels[I] });
		Campaign.Add({ TEXT("resume"), H.Resume });
		Campaign.Add({ TEXT("abandon"), H.Abandon });
		for (int32 I = 0; I < H.Claims.Num(); ++I) Campaign.Add({ FString::Printf(TEXT("claim %d"), I), H.Claims[I] });
		return { Workshop, Result, Pause, Campaign };
	}

	bool Inside(const FBox2D& Inner, const FBox2D& Outer, double Slack = 0.01)
	{
		return Inner.Min.X >= Outer.Min.X - Slack && Inner.Min.Y >= Outer.Min.Y - Slack && Inner.Max.X <= Outer.Max.X + Slack && Inner.Max.Y <= Outer.Max.Y + Slack;
	}

	/// The empty space between two rectangles (0 when they touch or overlap; negative depth when they overlap).
	double Separation(const FBox2D& A, const FBox2D& B)
	{
		const double Dx = FMath::Max(A.Min.X - B.Max.X, B.Min.X - A.Max.X);
		const double Dy = FMath::Max(A.Min.Y - B.Max.Y, B.Min.Y - A.Max.Y);
		return FMath::Max(Dx, Dy);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGearboundClientLayoutTest, "Gearbound.Client.Layout",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGearboundClientLayoutTest::RunTest(const FString& Parameters)
{
	const FScreenProfile Profiles[] = {
		{ TEXT("compact phone 360x800 dp"), 360, 800, true },
		{ TEXT("phone 411x914 dp"), 411, 914, true },
		{ TEXT("Xiaomi 14 400x890 dp"), 400, 890, true },
		// A 16:9 phone gets a 295 dp column (the column is never wider than 9:19.5), so its targets are reported, not required.
		{ TEXT("short 16:9 phone 360x640 dp"), 360, 640, false },
		{ TEXT("small tablet 600x960 dp"), 600, 960, true },
		{ TEXT("tablet 800x1280 dp"), 800, 1280, true },
		{ TEXT("autoplay window 540x1170 px"), 540, 1170, false },
		{ TEXT("desktop window 1600x900 px"), 1600, 900, false },
	};
	for (const FScreenProfile& P : Profiles)
	{
		const double ShortestDp = FMath::Min(P.WidthDp, P.HeightDp);
		const double UnitsPerDp = 1080.0 / ShortestDp;
		const FVector2D Size(P.WidthDp * UnitsPerDp, P.HeightDp * UnitsPerDp);
		const FGearboundHudLayout H = FGearboundHudLayout::Compute(Size, RouteNodes, Claims);
		const FBox2D& C = H.Screen.Column;
		const FBox2D ScreenBox(FVector2D::ZeroVector, Size);
		const double ColumnW = C.Max.X - C.Min.X;
		const FString Where = P.Name;

		// The portrait column: on screen, centred, never wider than a 9:19.5 phone.
		TestTrue(Where + TEXT(": the column is on screen"), Inside(C, ScreenBox));
		TestTrue(Where + TEXT(": the column is centred"), FMath::IsNearlyEqual(C.Min.X, Size.X - C.Max.X, 0.5));
		TestTrue(Where + TEXT(": the column is portrait"), ColumnW <= Size.Y * FGearboundLayout::MaxColumnAspect + 0.5);
		TestTrue(Where + TEXT(": the battlefield, strips, board and action bar stack inside the column"),
			Inside(H.Screen.TopBar, C) && Inside(H.Screen.Battlefield, C) && Inside(H.Screen.HeroStrip, C) && Inside(H.Screen.ShopStrip, C)
			&& Inside(H.Screen.Board, C) && Inside(H.Screen.ActionBar, C) && H.Screen.ShopStrip.Max.Y <= H.Screen.Board.Min.Y + 0.01
			&& H.Screen.Board.Max.Y <= H.Screen.ActionBar.Min.Y + 0.01);
		TestTrue(Where + TEXT(": the board frame fits its area"), Inside(H.BoardFrame, H.Screen.Board) && Inside(H.BoardTitle, C));

		FString Small, Close;
		double SmallestDp = TNumericLimits<double>::Max();
		for (const TArray<FTarget>& Group : Screens(H))
		{
			for (int32 I = 0; I < Group.Num(); ++I)
			{
				const FTarget& T = Group[I];
				TestTrue(Where + TEXT(": ") + T.Name + TEXT(" is inside the column"), Inside(T.Rect, C));
				const FVector2D Dp = (T.Rect.Max - T.Rect.Min) / UnitsPerDp;
				SmallestDp = FMath::Min(SmallestDp, FMath::Min(Dp.X, Dp.Y));
				if (FMath::Min(Dp.X, Dp.Y) < MinTargetDp - 0.05) Small += FString::Printf(TEXT(" %s %.0fx%.0f;"), *T.Name, Dp.X, Dp.Y);
				for (int32 J = I + 1; J < Group.Num(); ++J)
				{
					const double SeparationDp = Separation(T.Rect, Group[J].Rect) / UnitsPerDp;
					// Board cells are one target split in a grid; their tiles are inset, so they only must not overlap.
					const bool bCells = T.Name.StartsWith(TEXT("cell")) && Group[J].Name.StartsWith(TEXT("cell"));
					TestTrue(Where + TEXT(": ") + T.Name + TEXT(" and ") + Group[J].Name + TEXT(" do not overlap"), SeparationDp > -0.01);
					if (!bCells && SeparationDp < MinGapDp - 0.05) Close += FString::Printf(TEXT(" %s|%s %.1f;"), *T.Name, *Group[J].Name, SeparationDp);
				}
			}
		}
		AddInfo(FString::Printf(TEXT("%s: column %.0f dp wide, smallest target %.0f dp"), *Where, ColumnW / UnitsPerDp, SmallestDp));
		if (P.bTouch)
		{
			if (!Small.IsEmpty()) AddError(Where + TEXT(": targets under 48 dp:") + Small);
			if (!Close.IsEmpty()) AddError(Where + TEXT(": targets closer than 8 dp:") + Close);
		}
	}
	return !HasAnyErrors();
}

#endif
