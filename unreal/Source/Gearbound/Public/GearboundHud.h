// The Unreal client HUD in UMG, built in C++ (RENDERING_ARCHITECTURE.md 5a): the campaign route list, the top
// bar, battlefield captions, the hero strip with lane and special commands, the workshop shop strip, the live
// 5x5 gear board (tap to place, select and merge) with network links and state overlays, the action bar and the
// mission result. It follows FGearboundLayout (portrait only). It reads the client state and sends commands;
// it never changes balances or gameplay state directly.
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

/// A tappable panel: a colored backdrop, a label and an optional icon. An icon button shows its label's first line
/// across the top and the rest (Sub) beside the icon; both shrink to fit the card, never below the minimum type size. Taps are routed by rectangle in
/// UGearboundHud::NativeOnMouseButtonDown, which Slate also calls for touches.
USTRUCT()
struct FGearboundTapButton
{
	GENERATED_BODY()

	UPROPERTY(Transient)
	TObjectPtr<UBorder> Back;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Label;

	UPROPERTY(Transient)
	TObjectPtr<UImage> Icon;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Sub;

	int32 Action = 0;
	int32 Index = 0;
	FBox2D Rect = FBox2D(ForceInit);
	bool bShown = false;
	bool bEnabled = false;
};


UCLASS()
class UGearboundHud : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetBattlefield(AGearboundBattlefield* InBattlefield) { Battlefield = InBattlefield; }

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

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
	void RefreshCampaign();
	void RefreshWorkshop();
	void RefreshBoard();
	void HideMission();
	/// Runs the command of the tap target under a point in local coordinates; false when there is none.
	bool HandleTap(const FVector2D& Local);
	/// Completes a deferred workshop tap or drag from an initial pointer-down on the board.
	bool HandlePointerUp(const FVector2D& Local);

	/// -GearboundAutoplay: plays the first route node through synthetic Slate clicks on the HUD's own buttons and
	/// board cells (the same input path as a player's click or touch), logs each step, captures screenshots and quits.
	void AutoplayTick(float DeltaTime, const FGeometry& Geometry);
	void AutoplayClick(const FGeometry& Geometry, const FVector2D& Local, const TCHAR* What);
	void AutoplayShot(const TCHAR* Name);
	void AutoplayQuit();
	void AutoplayDrag(const FGeometry& Geometry, const FVector2D& FromLocal, const FVector2D& ToLocal, const TCHAR* What);
	FVector2D CellCenter(int32 X, int32 Y) const { return BoardRect.Min + FVector2D((X + 0.5) * CellSize, (Y + 0.5) * CellSize); }

	int32 MakeTapButton(int32 Action, int32 Index, int32 ZOrder, bool bIcon = false);
	void PlaceTapButton(int32 Button, const FBox2D& Rect);
	void ShowTapButton(int32 Button, bool bShown, bool bEnabled = true, const FString& Label = FString(), const char* ColorToken = "hud.buttonIdle");

	/// Text in a ui_tokens.json type size ("title", "body", "label") and color token.
	UTextBlock* MakeText(const char* TypeToken, const char* ColorToken, bool bBold = true);
	UBorder* MakePanel(const char* ColorToken);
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
	TArray<TObjectPtr<UTextBlock>> LaneLabels;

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
	float FontScale = 1.f;

	/// Sets a text's font to its scaled type size, reduced until the text fits Width (not below the minimum size).
	void FitText(UTextBlock* Text, double Width);

	UPROPERTY(Transient)
	TArray<FGearboundTapButton> TapButtons;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> CampaignBackdrop;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CampaignTitle;

	/// Campaign rewards header: streak level and Vanguard Drops owned.
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> RewardsTitle;
	/// The campaign title's width, and the width it was last fitted to.
	double CampaignTitleWidth = 0;
	double CampaignTitleFitWidth = -1;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> NoticeText;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> ResultBackdrop;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ResultTitle;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ResultDetail;

	/// The ledger grants this mission paid (first clear, contracts), one per line.
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ResultRewards;

	TArray<int32> LevelButtons;
	TArray<int32> ClaimButtons;
	TArray<int32> OfferButtons;
	TArray<int32> HoldButtons;
	int32 RerollButton = INDEX_NONE;
	int32 MapButton = INDEX_NONE;
	int32 UndoButton = INDEX_NONE;
	int32 SellButton = INDEX_NONE;
	int32 StartButton = INDEX_NONE;
	int32 VanguardButton = INDEX_NONE;
	int32 RetryButton = INDEX_NONE;
	int32 ContinueButton = INDEX_NONE;
	int32 ResumeButton = INDEX_NONE;
	int32 PausePrimaryButton = INDEX_NONE;
	int32 PauseSecondaryButton = INDEX_NONE;
	int32 AbandonButton = INDEX_NONE;

	bool bAutoplay = false;
	double AutoplayClock = 0;
	int32 AutoplayStep = 0;
	int32 AutoplayBuys = 0;
	bool bCombatShot = false;
	bool bMenuTested = false;
	int32 AutoplayPausedTicks = 0;
	int32 AutoplayClaims = 0;
	/// Where -GearboundAutoplayInterrupt quits: wave1, intermission or wave2; empty for no interrupt.
	FString AutoplayInterrupt;
	/// Autoplay drag-move check before wave 1: 0 not done, 1 moved (move back next), 2 done.
	int32 DragTest = 0;
	FIntPoint DragFrom = FIntPoint(-1, -1);
	FIntPoint DragTo = FIntPoint(-1, -1);
	FString DragBefore;
	bool bClaimShot = false;

	FVector2D LastSize = FVector2D::ZeroVector;
	FBox2D BoardRect;
	/// Lane and special button rectangles, for presses that reach the viewport instead of the UMG buttons.
	FBox2D LaneRects[3];
	FBox2D SpecialRect;
	FIntPoint PointerDownCell = FIntPoint(-1, -1);
	bool bBoardPointerPending = false;
	float CellSize = 0;
};
