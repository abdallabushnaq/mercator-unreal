#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/Pawn.h"
#include "StrategyCamera.h"
#include "MercatorGameMode.generated.h"

class AMercatorShip;
class UCameraComponent;

/**
 * Looks down at the station like in a strategy game. W A S D or arrows move, the wheel zooms to the mouse, the right button turns,
 * the middle button drags, Q and E turn, a click on a ship or its text follows it, Home goes back to the start.
 */
UCLASS()
class MERCATORUNREAL_API AMercatorPawn : public APawn
{
	GENERATED_BODY()

public:
	AMercatorPawn();
	virtual void Tick(float DeltaSeconds) override;

	FStrategyCamera View;

	UPROPERTY(BlueprintReadWrite, Category = "Camera")
	TObjectPtr<AMercatorShip> Followed;

	/** For tests: the same as a real key. */
	UFUNCTION(BlueprintCallable, Category = "Test")
	void PressKey(const FString& Key, bool bDown);

	/** For tests: x, y, z of the point in the middle, and the distance. */
	UFUNCTION(BlueprintPure, Category = "Test")
	FVector4 Where() const { return FVector4(View.Focus, View.Distance); }

protected:
	virtual void BeginPlay() override;

private:
	void Input(APlayerController& Player, float DeltaSeconds);
	bool Below(APlayerController& Player, const FVector2D& Mouse, FVector& Place) const;

	UPROPERTY(VisibleAnywhere, Category = "Camera")
	TObjectPtr<UCameraComponent> Camera;

	FVector2D LastMouse = FVector2D::ZeroVector;
	bool bHadMouse = false;
};

/** Shows the frames per second, and for every ship its name and what it carries. H hides and shows it. */
UCLASS()
class MERCATORUNREAL_API AMercatorHUD : public AHUD
{
	GENERATED_BODY()

public:
	AMercatorHUD();
	virtual void DrawHUD() override;

	/** The ship at this place of the picture: the ship itself or its text. */
	AMercatorShip* ShipAt(const FVector2D& Mouse) const;

protected:
	/** The line at the bottom. */
	virtual FString Help() const;

	struct FShown
	{
		TWeakObjectPtr<AMercatorShip> Ship;
		FBox2D Text;
		FBox2D Body;
	};
	TArray<FShown> Shown;

	UPROPERTY()
	TObjectPtr<UFont> Letters;

	bool bShow = true;
	/** Frames and slowest frame of the current half second. */
	int32 Frames = 0;
	double Since = 0.0;
	double Slowest = 0.0;
	double Last = 0.0;
	FString Speed;
};

/** A picture of the camera of the player. Follow is the name of a ship, or nothing. */
struct FPlayerShot
{
	FString Name;
	FVector Focus;
	double Distance, Yaw, Pitch;
	FString Follow;
};

/**
 * Debug tool: with -Shots=FOLDER on the command line the game saves a picture from every camera with the tag "Shot",
 * then some of the camera of the player, writes the frames per second to the log and quits.
 */
UCLASS()
class MERCATORUNREAL_API AMercatorGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AMercatorGameMode();

protected:
	virtual void BeginPlay() override;
	virtual TArray<FPlayerShot> PlayerShots() const;
	virtual void Show(const FPlayerShot& Shot, AMercatorPawn& Pawn);

private:
	void NextShot();
	void TakeShot();
	FString ShotName() const;

	UPROPERTY()
	TArray<TObjectPtr<AActor>> Cameras;
	TArray<FPlayerShot> Shots;
	FString Folder;
	int32 Current = -1;
	uint64 FirstFrame = 0;
	double FirstTime = 0;
	FTimerHandle Timer;
};
