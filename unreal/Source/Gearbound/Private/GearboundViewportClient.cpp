#include "GearboundViewportClient.h"

#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "GearboundLayout.h"
#include "InputCoreTypes.h"

void UGearboundViewportClient::LayoutPlayers()
{
	Super::LayoutPlayers();
	FVector2D Size;
	GetViewportSize(Size);
	if (Size.X <= 0 || Size.Y <= 0) return;
	const FBox2D Field = FGearboundLayout::Compute(Size).Battlefield;
	for (ULocalPlayer* Player : GetOuterUEngine()->GetGamePlayers(this))
	{
		if (Player == nullptr || Player->GetViewportClient() != this) continue;
		Player->Origin = Field.Min / Size;
		Player->Size = (Field.Max - Field.Min) / Size;
	}
}

void UGearboundViewportClient::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	LayoutPlayers();
}

bool UGearboundViewportClient::RouteTap(const FVector2D& PixelPosition)
{
	FVector2D Size;
	GetViewportSize(Size);
	if (!TapHandler || Size.X <= 0 || Size.Y <= 0) return false;
	return TapHandler(PixelPosition / Size);
}

bool UGearboundViewportClient::RoutePointerUp(const FVector2D& PixelPosition)
{
	FVector2D Size;
	GetViewportSize(Size);
	if (!PointerUpHandler || Size.X <= 0 || Size.Y <= 0) return false;
	return PointerUpHandler(PixelPosition / Size);
}

bool UGearboundViewportClient::InputKey(const FInputKeyEventArgs& EventArgs)
{
	if (EventArgs.Key == EKeys::LeftMouseButton)
	{
		FVector2D Mouse;
		const bool bHasMousePosition = GetMousePosition(Mouse);
		if (EventArgs.Event == IE_Pressed && bHasMousePosition)
		{
			bCapturedMouse = RouteTap(Mouse);
			if (bCapturedMouse) return true;
		}
		else if (EventArgs.Event == IE_Released && bCapturedMouse)
		{
			bCapturedMouse = false;
			if (bHasMousePosition) RoutePointerUp(Mouse);
			return true;
		}
	}
	return Super::InputKey(EventArgs);
}

bool UGearboundViewportClient::InputTouch(FViewport* const InViewport, const FTouchId TouchId, const ETouchType::Type Type, const FVector2D& TouchLocation,
	const float Force, const uint64 Timestamp)
{
	if (Type == ETouchType::Began)
	{
		if (bCapturedTouch) return Super::InputTouch(InViewport, TouchId, Type, TouchLocation, Force, Timestamp);
		bCapturedTouch = RouteTap(TouchLocation);
		CapturedTouchId = TouchId;
		if (bCapturedTouch) return true;
	}
	else if (bCapturedTouch && TouchId == CapturedTouchId)
	{
		if (Type == ETouchType::Ended)
		{
			bCapturedTouch = false;
			RoutePointerUp(TouchLocation);
			return true;
		}
		return true;
	}
	return Super::InputTouch(InViewport, TouchId, Type, TouchLocation, Force, Timestamp);
}
