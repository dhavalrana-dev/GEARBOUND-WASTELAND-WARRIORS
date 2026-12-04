// Screen layout shared by the 3D battlefield view (the local player's view rectangle) and the UMG HUD.
// The game is portrait only (owner decision, 2026-12-03): top bar, the 16:9 battlefield across the full
// width, then the hero strip, the workshop shop strip, the gear board and the action bar. On a screen wider than a phone (a desktop window), the
// layout keeps a centred portrait column and the sides stay empty.
// Every rectangle is in the units of the size passed in (pixels or Slate units), origin top-left.
#pragma once

#include "CoreMinimal.h"

struct FGearboundLayout
{
	/// The portrait column everything else sits in.
	FBox2D Column;
	FBox2D TopBar;
	FBox2D Battlefield;
	FBox2D HeroStrip;
	/// Shop offers and reroll, between the hero strip and the board.
	FBox2D ShopStrip;
	FBox2D Board;
	/// Workshop actions (sell, undo, start wave) at the bottom of the column.
	FBox2D ActionBar;

	/// Widest column, as width / height (a 9:19.5 phone).
	static constexpr double MaxColumnAspect = 9.0 / 19.5;

	static FGearboundLayout Compute(const FVector2D& Size)
	{
		FGearboundLayout L;
		const double H = FMath::Max(Size.Y, 1.0);
		const double W = FMath::Min(FMath::Max(Size.X, 1.0), H * MaxColumnAspect);
		const double X = (FMath::Max(Size.X, 1.0) - W) * 0.5;
		L.Column = FBox2D(FVector2D(X, 0), FVector2D(X + W, H));
		const double Bar = FMath::Max(48.0, H * 0.05);
		L.TopBar = FBox2D(FVector2D(X, 0), FVector2D(X + W, Bar));
		L.Battlefield = FBox2D(FVector2D(X, Bar), FVector2D(X + W, Bar + W * 9.0 / 16.0));
		const double StripTop = L.Battlefield.Max.Y;
		// Strips keep room for 48 dp buttons: 144 of the 1080 reference units (48 dp on a 360 dp column).
		const double Unit = W / 1080.0;
		const double StripHeight = FMath::Max3(64.0, H * 0.08, 184 * Unit);
		L.HeroStrip = FBox2D(FVector2D(X, StripTop), FVector2D(X + W, StripTop + StripHeight));
		// Offers above their hold toggles, both 48 dp tall.
		const double ShopHeight = FMath::Max3(96.0, H * 0.105, 344 * Unit);
		L.ShopStrip = FBox2D(FVector2D(X, L.HeroStrip.Max.Y), FVector2D(X + W, L.HeroStrip.Max.Y + ShopHeight));
		const double ActionHeight = FMath::Max3(56.0, H * 0.065, 184 * Unit);
		L.ActionBar = FBox2D(FVector2D(X, H - ActionHeight), FVector2D(X + W, H));
		const double Free = L.ActionBar.Min.Y - L.ShopStrip.Max.Y;
		const double Side = FMath::Min(W * 0.92, Free * 0.96);
		const double Left = X + (W - Side) * 0.5;
		const double Top = L.ShopStrip.Max.Y + (Free - Side) * 0.5;
		L.Board = FBox2D(FVector2D(Left, Top), FVector2D(Left + Side, Top + Side));
		return L;
	}
};
