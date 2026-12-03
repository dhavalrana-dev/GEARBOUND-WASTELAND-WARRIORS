// The ART-B battlefield as 3D cards (RENDERING_ARCHITECTURE.md 5a): painted Copperwash layers, props, actors,
// projectiles, health bars and flipbook effects on unlit quads, seen by one fixed orthographic camera. The world
// is 1600 x 900 units (Y right, Z up) to match the 16:9 art; X is depth, larger is further back.
// The actor owns the benchmark mission and steps it at 30 Hz; the cards only read its state.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "GearboundBattlefield.generated.h"

class ACameraActor;
class UGearboundArt;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UProceduralMeshComponent;
class UTexture2D;
struct FGearboundBattleState;

UCLASS()
class AGearboundBattlefield : public AActor
{
	GENERATED_BODY()

public:
	AGearboundBattlefield();
	virtual ~AGearboundBattlefield() override;

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

	/// Null until BeginPlay has loaded the mission. Read-only for the HUD except through its command methods.
	FGearboundBattleState* State() const { return BattleState.Get(); }
	const FString& LoadError() const { return Error; }
	UGearboundArt* Art() const { return ArtLibrary; }

private:
	/// The app went to the background (Android onPause): combat pauses, as Flutter's onAppBackgrounded.
	void HandleAppBackground();
	FDelegateHandle BackgroundHandle;

	struct FCardSpec
	{
		UTexture2D* Texture = nullptr;
		FVector2D Center = FVector2D::ZeroVector;
		FVector2D Size = FVector2D(100, 100);
		float Depth = 0;
		int32 Sort = 0;
		FLinearColor Tint = FLinearColor::White;
		/// UV scale (X, Y) and offset (Z, W); a negative X scale with offset 1 mirrors the card.
		FVector4 Frame = FVector4(1, 1, 0, 0);
	};

	void BuildStaticCards();
	void DrawDynamicCards();
	/// Shows card Index with the given spec, creating it on first use.
	void ShowCard(int32 Index, const FCardSpec& Spec);
	UProceduralMeshComponent* MakeCard();

	UPROPERTY(Transient)
	TObjectPtr<UGearboundArt> ArtLibrary;

	UPROPERTY(Transient)
	TObjectPtr<ACameraActor> Camera;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> CardMaterial;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UProceduralMeshComponent>> StaticCards;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UProceduralMeshComponent>> DynamicCards;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> DynamicMaterials;

	// Shared pointer so the reflected header can hold the plain C++ state as an incomplete type.
	TSharedPtr<FGearboundBattleState> BattleState;
	FString Error;
	int32 UsedDynamicCards = 0;
	/// Reused each frame: lane cards keyed by the shared projection sort key.
	TArray<TPair<int64, FCardSpec>> LaneCards;
};
