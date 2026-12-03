#include "GearboundGameMode.h"

#include "Blueprint/UserWidget.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GearboundBattlefield.h"
#include "GearboundHud.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

DEFINE_LOG_CATEGORY_STATIC(LogGearbound, Log, All);

AGearboundGameMode::AGearboundGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	DefaultPawnClass = nullptr;
}

void AGearboundGameMode::StartPlay()
{
	Super::StartPlay();
	const TCHAR* CommandLine = FCommandLine::Get();
	float Seconds = 0;
	if (FParse::Value(CommandLine, TEXT("GearboundShot="), Seconds)) ShotAt = Seconds;
	FParse::Value(CommandLine, TEXT("GearboundShotName="), ShotName);
	bQuitAfterShot = FParse::Param(CommandLine, TEXT("GearboundQuitAfterShot"));

	Battlefield = GetWorld()->SpawnActor<AGearboundBattlefield>();
	APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	if (Controller == nullptr) return;
	Hud = CreateWidget<UGearboundHud>(Controller, UGearboundHud::StaticClass());
	Hud->SetBattlefield(Battlefield);
	Hud->AddToViewport();
	Controller->bShowMouseCursor = true;
	FInputModeGameAndUI Mode;
	Mode.SetHideCursorDuringCapture(false);
	Controller->SetInputMode(Mode);
}

void AGearboundGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Elapsed += DeltaSeconds;

	// Skip the first two seconds (loading and the first texture uploads).
	if (Elapsed > 2.0)
	{
		WindowSeconds += DeltaSeconds;
		++WindowFrames;
		WindowWorst = FMath::Max(WindowWorst, double(DeltaSeconds));
		if (DeltaSeconds > 0.020) ++WindowOver20Ms;
		if (WindowSeconds >= 10.0)
		{
			FVector2D Size = FVector2D::ZeroVector;
			if (GEngine && GEngine->GameViewport) GEngine->GameViewport->GetViewportSize(Size);
			UE_LOG(LogGearbound, Display, TEXT("Gearbound frame stats: %.0fx%.0f, %d frames in %.1f s, avg %.2f ms (%.1f fps), worst %.2f ms, %d over 20 ms"),
				Size.X, Size.Y, WindowFrames, WindowSeconds, 1000.0 * WindowSeconds / WindowFrames, WindowFrames / WindowSeconds,
				1000.0 * WindowWorst, WindowOver20Ms);
			WindowSeconds = 0;
			WindowFrames = 0;
			WindowWorst = 0;
			WindowOver20Ms = 0;
		}
	}

	if (ShotAt >= 0 && !bShotTaken && Elapsed >= ShotAt)
	{
		bShotTaken = true;
		const FString Path = FPaths::ProjectSavedDir() / TEXT("Screenshots") / (ShotName + TEXT(".png"));
		FScreenshotRequest::RequestScreenshot(Path, true, false);
		UE_LOG(LogGearbound, Display, TEXT("Gearbound capture requested: %s"), *Path);
	}
	if (bShotTaken && bQuitAfterShot && Elapsed >= ShotAt + 2.0)
	{
		bQuitAfterShot = false;
		if (APlayerController* Controller = GetWorld()->GetFirstPlayerController()) Controller->ConsoleCommand(TEXT("quit"));
	}
}
