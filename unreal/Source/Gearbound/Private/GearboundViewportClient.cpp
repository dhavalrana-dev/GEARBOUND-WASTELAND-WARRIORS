#include "GearboundViewportClient.h"

#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "GearboundLayout.h"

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
