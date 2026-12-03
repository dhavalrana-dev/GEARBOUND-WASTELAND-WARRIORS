// The ART-B HUD in UMG, built in C++ (RENDERING_ARCHITECTURE.md 5a): top bar, battlefield captions, the hero
// strip with lane and special commands, and the live 5x5 gear board with network links and state overlays.
// It follows FGearboundLayout (portrait only). It reads the battle state and
// sends commands; it never changes balances or gameplay state directly.
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"

#include "GearboundHud.generated.h"

class AGearboundBattlefield;
class UBorder;
class UButton;
class UCanvasPanel;
class UImage;
class UProgressBar;
class UTextBlock;
class UWidget;

UCLASS()
class UGearboundHud : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetBattlefield(AGearboundBattlefield* InBattlefield) { Battlefield = InBattlefield; }

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UFUNCTION()
	void OnLane0();
	UFUNCTION()
	void OnLane1();
	UFUNCTION()
	void OnLane2();
	UFUNCTION()
	void OnSpecial();

	void CommandLane(int32 Lane);
	void Relayout(const FVector2D& Size);
	void Refresh();

	UTextBlock* MakeText(int32 Size, uint32 Rgb, bool bBold = true);
	UBorder* MakePanel(uint32 Rgb, float Alpha = 1.f);
	UButton* MakeButton(const FString& Label, UTextBlock*& OutText);
	template <typename T> T* Add(T* Widget, int32 ZOrder);

	UPROPERTY(Transient)
	TWeakObjectPtr<AGearboundBattlefield> Battlefield;

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> Root;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> Backdrops;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ScrapText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PhaseText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> FortressText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HeroText;

	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> HeroHealth;

	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> HeroSp;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UButton>> LaneButtons;

	UPROPERTY(Transient)
	TObjectPtr<UButton> SpecialButton;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SpecialText;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> BoardFrame;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> BoardTitle;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> Cells;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> GearImages;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UImage>> OverlayImages;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UBorder>> Links;

	/// Every text and its font size at a 1080-unit column, rescaled on relayout.
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> ScaledTexts;
	TArray<int32> BaseFontSizes;

	FVector2D LastSize = FVector2D::ZeroVector;
	FBox2D BoardRect;
	float CellSize = 0;
};
