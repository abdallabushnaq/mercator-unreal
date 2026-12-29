#include "MercatorGameMode.h"

#include "Camera/CameraActor.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/FloatingPawnMovement.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "MercatorShip.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "TimerManager.h"
#include "UnrealClient.h"

DEFINE_LOG_CATEGORY_STATIC(LogMercator, Log, All);

AMercatorPawn::AMercatorPawn(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	if (UFloatingPawnMovement* Movement = Cast<UFloatingPawnMovement>(GetMovementComponent()))
	{
		Movement->MaxSpeed = 15000.0f;
		Movement->Acceleration = 12000.0f;
		Movement->Deceleration = 12000.0f;
	}
}

AMercatorGameMode::AMercatorGameMode()
{
	DefaultPawnClass = AMercatorPawn::StaticClass();
	HUDClass = AMercatorHUD::StaticClass();
}

void AMercatorHUD::DrawHUD()
{
	Super::DrawHUD();
	const double Now = FPlatformTime::Seconds();
	if (Last > 0.0)
		Slowest = FMath::Max(Slowest, Now - Last);
	Last = Now;
	++Frames;
	if (Now - Since > 0.5)
	{
		if (Since > 0.0)
			Speed = FString::Printf(TEXT("%.0f FPS   slowest frame %.1f ms"), Frames / (Now - Since), Slowest * 1000.0);
		Since = Now;
		Frames = 0;
		Slowest = 0.0;
	}
	if (PlayerOwner && PlayerOwner->WasInputKeyJustPressed(EKeys::H))
		bShow = !bShow;
	if (!bShow || !Canvas)
		return;

	UFont* Font = GEngine->GetMediumFont();
	const float Scale = FMath::Max(1.0f, Canvas->ClipY / 1080.0f);
	auto Write = [&](const FString& Text, float X, float Y, const FLinearColor& Color)
	{
		float W, H;
		GetTextSize(Text, W, H, Font, Scale);
		DrawRect(FLinearColor(0, 0, 0, 0.45f), X - 6 * Scale, Y - 3 * Scale, W + 12 * Scale, H + 6 * Scale);
		DrawText(Text, Color, X, Y, Font, Scale);
	};
	Write(Speed, 16 * Scale, 14 * Scale, FLinearColor(0.75f, 1.0f, 0.75f));

	FVector Eye;
	FRotator Look;
	PlayerOwner->GetPlayerViewPoint(Eye, Look);
	for (TActorIterator<AMercatorShip> Ship(GetWorld()); Ship; ++Ship)
	{
		const FVector Top = Ship->GetActorLocation() + FVector(0, 0, 3000);
		if (FVector::Dist(Eye, Top) > 150000.0 || FVector::DotProduct(Top - Eye, Look.Vector()) < 0)
			continue;
		const FVector P = Project(Top);
		const FString Text = Ship->Describe();
		float W, H;
		GetTextSize(Text, W, H, Font, Scale);
		Write(Text, P.X - W / 2, P.Y - H, FLinearColor(1.0f, 0.9f, 0.7f));
	}
}

void AMercatorGameMode::BeginPlay()
{
	Super::BeginPlay();
	if (!FParse::Value(FCommandLine::Get(), TEXT("Shots="), Folder))
		return;
	TArray<AActor*> Found;
	UGameplayStatics::GetAllActorsOfClassWithTag(this, ACameraActor::StaticClass(), "Shot", Found);
	Found.Sort([](const AActor& A, const AActor& B) { return A.Tags.Last().LexicalLess(B.Tags.Last()); });
	Cameras.Append(Found);
	// shaders and textures need a moment at the start
	GetWorldTimerManager().SetTimer(Timer, this, &AMercatorGameMode::NextShot, 6.0f);
}

void AMercatorGameMode::NextShot()
{
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (++Current >= Cameras.Num() || !Player)
	{
		UE_LOG(LogMercator, Display, TEXT("SHOTS finished: %d of %d"), Current, Cameras.Num());
		FPlatformMisc::RequestExit(false);
		return;
	}
	Player->SetViewTarget(Cameras[Current]);
	FirstFrame = GFrameCounter;
	FirstTime = FPlatformTime::Seconds();
	GetWorldTimerManager().SetTimer(Timer, this, &AMercatorGameMode::TakeShot, 4.0f);
}

void AMercatorGameMode::TakeShot()
{
	const FString Name = Cameras[Current]->Tags.Last().ToString();
	UE_LOG(LogMercator, Display, TEXT("SHOT %s: %.0f frames per second"), *Name,
		(GFrameCounter - FirstFrame) / (FPlatformTime::Seconds() - FirstTime));
	FScreenshotRequest::RequestScreenshot(Folder / Name + TEXT(".png"), true, false);
	GetWorldTimerManager().SetTimer(Timer, this, &AMercatorGameMode::NextShot, 1.0f);
}
