#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Encyclopedia.h"
#include "Film.h"
#include "KeyMap.h"
#include "Scalability.h"
#include "StatusBar.h"
#include "StrategyCamera.h"
#include "VideoSettings.h"
#include "MercatorGameMode.generated.h"

class AMercatorShip;
class AMercatorShowcase;
class UCameraComponent;

/**
 * Looks down at the station like in a strategy game. W A S D or arrows move, the wheel zooms to the mouse, the right button turns,
 * the middle button drags, Q and E turn, a click on a ship or its text follows it, Home goes back to the start.
 * It also works while time stands still.
 */
UCLASS()
class MERCATORUNREAL_API AMercatorPawn : public APawn
{
	GENERATED_BODY()

public:
	AMercatorPawn();
	virtual void Tick(float DeltaSeconds) override;

	FStrategyCamera View;
	/** A film moves it, not the player. */
	bool bHeld = false;
	/** So many stops more than the level has. */
	void Brighter(double Stops);

	UPROPERTY(BlueprintReadWrite, Category = "Camera")
	TObjectPtr<AActor> Followed;
	/** The place of it that stays in the middle of the picture. */
	FVector FollowedAt = FVector::ZeroVector;
	void Follow(AActor* Who, const FVector& At) { Followed = Who; FollowedAt = At; }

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

/** Moves the picture also while time stands still. */
UCLASS()
class MERCATORUNREAL_API AMercatorPlayer : public APlayerController
{
	GENERATED_BODY()

public:
	AMercatorPlayer() { bShouldPerformFullTickWhenPaused = true; }
};

/** The bar at the top with time, place, music, switches and frames per second, and for every ship its name and what it carries. H hides and shows it, Pause stops time. */
UCLASS()
class MERCATORUNREAL_API AMercatorHUD : public AHUD
{
	GENERATED_BODY()

public:
	AMercatorHUD();
	virtual void DrawHUD() override;
	virtual void PostRender() override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Why) override;

	/** What a film shows instead of the usual texts, see AMercatorFilm. */
	struct FShow
	{
		bool bOn = false, bNames = false, bList = false, bPointer = false;
		FFilmText Text;
		double Strength = 0, Dark = 0;
		/** A part of the picture. */
		FVector2D Pointer = FVector2D::ZeroVector;
	};
	FShow Film;

	/** The mouse is on the bar at the top or on the screen with keys and settings, so a click is not for what lies behind it. */
	bool OnBar(const FVector2D& Mouse) const { return !Film.bOn && ((bShow && Bar.Has(Mouse)) || (bMenu && MenuBox.IsInside(Mouse))); }

	/** Key O: all keys, and the settings of the picture. Time stands still while the keys are shown. */
	void Open(bool bOpen);
	/** Key C: the encyclopedia of all components. */
	void Read(const FString& Component = FString());
	/** It has the mouse and the keys now, the camera stays. */
	bool IsReading() const { return bMenu && Page == 2; }

	/** The ship at this place of the picture: the ship itself or its text. */
	AMercatorShip* ShipAt(const FVector2D& Mouse) const;

protected:
	/** The text of a film, its pointer and its black. */
	void DrawFilm();
	/** The line at the bottom. */
	virtual FString Help() const;
	/** What the bar at the top says: where the camera looks, something about this place, the music, and every switch. A name without text has no panel. */
	struct FNews
	{
		FString Place, Facts, Music;
		TArray<FSwitch> Switches;
	};
	virtual FNews News() const;
	void DrawBar();
	FStatusBar Bar;

	/** What the keys do in this level. */
	virtual TArray<FKeyText> Keys() const;
	void DrawMenu();
	/** What the pages of the screen use to draw, see MercatorMenu.cpp. */
	struct FPen;
	void DrawBook(FPen& Pen, const FBox2D& Into);
	/** Goes to a page and takes away what only the encyclopedia needs. */
	void Turn(int32 To);
	TUniquePtr<FEncyclopedia> Book;
	/** The component that it shows. */
	int32 Shows = INDEX_NONE;
	/** The mouse has taken the thing and turns it. */
	bool bTurns = false;
	FVector2D LastMouse = FVector2D::ZeroVector;
	UPROPERTY()
	TObjectPtr<AMercatorShowcase> Showcase;
	void LoadVideo();
	void UseVideo();
	/** Gives the engine back what it had before the game. */
	void LeaveVideo();
	/** Sets a value of the console and remembers what it was. */
	void Own(const TCHAR* Name, float Value);
	TMap<FString, FString> Owned;
	void HoldTime();
	/** Page 0 are the keys, 1 the settings, 2 the encyclopedia. */
	bool bMenu = false, bStopped = false;
	/** Shows every setting alone, not only all together. */
	bool bAdvanced = false;
	/** Milliseconds for a picture, smoothed. */
	double CardTime = 0, ProcessorTime = 0;
	int32 Page = 0;
	FBox2D MenuBox = FBox2D(ForceInit);
	FVideo Video;
	FScreenChoice Chosen;
	/** Makes the window as it is chosen. Only without the editor, and not when the command line says how large it is. */
	void UseScreen();
	/** What it is now: F11 changes it too. */
	FScreenChoice ScreenNow() const;
	void SaveVideo() const;
	/** Chooses the settings that suit this graphics card. */
	void MeasureCard();
	/** The quality that the engine had before ours. */
	Scalability::FQualityLevels Engine;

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
	/** Key V: as many frames as possible, or one for every picture of the screen (VSync). */
	void Wait(bool bForScreen);
	bool bWaits = false;
	/** How the editor had these settings before Play. */
	TArray<int32> Before;
	/** Frames and slowest frame of the current half second. */
	int32 Frames = 0;
	double Since = 0.0;
	double Slowest = 0.0;
	double Last = 0.0;
	FString Speed, Worst;
	double PerSecond = 0;
};

/** A picture of the camera of the player. Follow is the name of a ship, or nothing. */
struct FPlayerShot
{
	/** The folder for it. */
	FString Topic;
	FString Name;
	FVector Focus;
	double Distance, Yaw, Pitch;
	FString Follow;
	/** A key that is pressed for this picture. */
	FString Press;
	/** So long the picture settles, and the frames are counted. */
	double Seconds = 4.0;
};

/**
 * Debug tool: with -Shots=FOLDER on the command line the game saves a picture from every camera with the tag "Shot",
 * then some of the camera of the player, writes the frames per second to the log and quits. Every topic is a folder.
 * -Only=y3+Docking takes only these pictures or topics, -Clean leaves out all texts and the ways beside the ships, -Settle=2 waits twice as long.
 */
UCLASS()
class MERCATORUNREAL_API AMercatorGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AMercatorGameMode();
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;
	virtual TArray<FPlayerShot> PlayerShots() const;
	virtual void Show(const FPlayerShot& Shot, AMercatorPawn& Pawn);

private:
	void NextShot();
	void TakeShot();
	FString ShotName() const;
	/** The folder of the picture. */
	FString Topic() const;
	bool bClean = false;
	double Settle = 1;

	UPROPERTY()
	TArray<TObjectPtr<AActor>> Cameras;
	TArray<FPlayerShot> Shots;
	FString Folder;
	int32 Current = -1;
	uint64 FirstFrame = 0;
	double FirstTime = 0, FirstGameTime = 0;
	/** What comes next, and in how many seconds. The timers of the engine stop when the player stops time. */
	void (AMercatorGameMode::*Next)() = nullptr;
	double Wait = 0;
	void After(double Seconds, void (AMercatorGameMode::*What)()) { Wait = Seconds; Next = What; }
};
