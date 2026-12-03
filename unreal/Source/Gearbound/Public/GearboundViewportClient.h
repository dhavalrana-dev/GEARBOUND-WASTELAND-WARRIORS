// Renders the 3D battlefield into its 16:9 rectangle of the screen (FGearboundLayout); UMG fills the rest.
// Presses that reach the game viewport (a mouse click or a touch the UMG layer did not take) go to the HUD's tap
// handler as a fraction of the viewport, so HUD panels and the board answer whichever path Slate routes them by.
#pragma once

#include "CoreMinimal.h"
#include "Engine/GameViewportClient.h"

#include "GearboundViewportClient.generated.h"

UCLASS()
class UGearboundViewportClient : public UGameViewportClient
{
	GENERATED_BODY()

public:
	virtual void LayoutPlayers() override;
	/// The layout depends on the screen size, so it is refreshed every frame to follow window resizes.
	virtual void Tick(float DeltaTime) override;
	virtual bool InputKey(const FInputKeyEventArgs& EventArgs) override;
	virtual bool InputTouch(FViewport* const InViewport, const FTouchId TouchId, const ETouchType::Type Type, const FVector2D& TouchLocation,
		const float Force, const uint64 Timestamp) override;

	/// Set by the HUD: takes a press position as a fraction (0..1) of the viewport; true when it hit a target.
	TFunction<bool(const FVector2D& Fraction)> TapHandler;
	/// Completes a HUD pointer gesture at a viewport fraction. Used for board drops.
	TFunction<bool(const FVector2D& Fraction)> PointerUpHandler;

private:
	bool RouteTap(const FVector2D& PixelPosition);
	bool RoutePointerUp(const FVector2D& PixelPosition);
	bool bCapturedMouse = false;
	bool bCapturedTouch = false;
	FTouchId CapturedTouchId;
};
