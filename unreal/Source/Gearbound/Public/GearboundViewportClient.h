// Renders the 3D battlefield into its 16:9 rectangle of the screen (FGearboundLayout); UMG fills the rest.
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
};
