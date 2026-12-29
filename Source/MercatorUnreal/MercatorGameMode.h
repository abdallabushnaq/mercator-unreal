#pragma once

#include "CoreMinimal.h"
#include "GameFramework/DefaultPawn.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "MercatorGameMode.generated.h"

/** Free flight, fast enough for a station of 600 m. Mouse to look, WASD to fly, E and Q for up and down. */
UCLASS()
class MERCATORUNREAL_API AMercatorPawn : public ADefaultPawn
{
	GENERATED_BODY()

public:
	AMercatorPawn(const FObjectInitializer& ObjectInitializer);
};

/** Shows the frames per second and what every ship near the camera carries. H hides and shows it. */
UCLASS()
class MERCATORUNREAL_API AMercatorHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	bool bShow = true;
	/** Frames and slowest frame of the current half second. */
	int32 Frames = 0;
	double Since = 0.0;
	double Slowest = 0.0;
	double Last = 0.0;
	FString Speed;
};

/**
 * Debug tool: with -Shots=FOLDER on the command line the game saves a picture from every camera with the tag "Shot",
 * writes the frames per second to the log and quits.
 */
UCLASS()
class MERCATORUNREAL_API AMercatorGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AMercatorGameMode();

protected:
	virtual void BeginPlay() override;

private:
	void NextShot();
	void TakeShot();

	UPROPERTY()
	TArray<TObjectPtr<AActor>> Cameras;
	FString Folder;
	int32 Current = -1;
	uint64 FirstFrame = 0;
	double FirstTime = 0;
	FTimerHandle Timer;
};
