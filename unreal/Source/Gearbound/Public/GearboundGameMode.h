// Starts the ART-B benchmark: spawns the battlefield and the HUD, and logs frame-time readings.
// Command line (for unattended captures):
//   -GearboundShot=<seconds>      write Saved/Screenshots/<name>.png (with the HUD) after that many seconds
//   -GearboundShotName=<name>     file name for the capture (default artb)
//   -GearboundQuitAfterShot       quit two seconds after the capture
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"

#include "GearboundGameMode.generated.h"

class AGearboundBattlefield;
class UGearboundHud;

UCLASS()
class AGearboundGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AGearboundGameMode();

	virtual void StartPlay() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY(Transient)
	TObjectPtr<AGearboundBattlefield> Battlefield;

	UPROPERTY(Transient)
	TObjectPtr<UGearboundHud> Hud;

	double Elapsed = 0;
	double ShotAt = -1;
	FString ShotName = TEXT("artb");
	bool bQuitAfterShot = false;
	bool bShotTaken = false;

	// Frame-time window, logged every ten seconds as "Gearbound frame stats".
	double WindowSeconds = 0;
	int32 WindowFrames = 0;
	double WindowWorst = 0;
	int32 WindowOver20Ms = 0;
};
