#include "MercatorFilm.h"
#include "MercatorGameMode.h"
#include "MercatorYard.h"
#include "Async/Async.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/FileManager.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

DEFINE_LOG_CATEGORY_STATIC(LogMercatorFilm, Log, All);

AMercatorFilm::AMercatorFilm()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;  // everything has moved already, the camera follows it exactly
}

void AMercatorFilm::BeginPlay()
{
	Super::BeginPlay();
	FString Json, Only;
	FParse::Value(FCommandLine::Get(), TEXT("Film="), Folder);
	FParse::Value(FCommandLine::Get(), TEXT("Rate="), Rate);
	if (!FParse::Value(FCommandLine::Get(), TEXT("Ffmpeg="), Program))
		Program = TEXT("ffmpeg");
	FString Script = FPaths::ProjectDir() / TEXT("Data/film.json");
	FParse::Value(FCommandLine::Get(), TEXT("Script="), Script);  // another film, for a try
	FFileHelper::LoadFileToString(Json, *Script);
	const FString Wrong = Film.Load(Json);
	if (FParse::Value(FCommandLine::Get(), TEXT("Scenes="), Only))
	{
		TArray<FString> Names;
		Only.ParseIntoArray(Names, TEXT("+"));
		Film.Scenes.RemoveAll([&](const FFilmScene& C) { return !Names.Contains(C.Name); });
	}
	for (TActorIterator<AMercatorYard> It(GetWorld()); It; ++It)
		Yard = *It;
	if (!Wrong.IsEmpty() || !Yard)
	{
		UE_LOG(LogMercatorFilm, Error, TEXT("FILM %s"), Yard ? *Wrong : TEXT("needs the level Yard"));
		FPlatformMisc::RequestExit(false);
		SetActorTickEnabled(false);
		return;
	}
	IFileManager::Get().MakeDirectory(*Folder, true);
	GAreScreenMessagesEnabled = false;
	FApp::SetUseFixedTimeStep(true);
	FApp::SetFixedDeltaTime(1 / Rate);
	Captured = UGameViewportClient::OnScreenshotCaptured().AddUObject(this, &AMercatorFilm::Picture);
	Began = FPlatformTime::Seconds();
}

void AMercatorFilm::EndPlay(const EEndPlayReason::Type Why)
{
	Close();
	UGameViewportClient::OnScreenshotCaptured().Remove(Captured);
	FApp::SetUseFixedTimeStep(false);
	Super::EndPlay(Why);
}

bool AMercatorFilm::FindTug(const FFilmScene& Scene)
{
	Tug = INDEX_NONE;
	for (double Gone = 0; Gone < 900; Gone += 0.1)
	{
		Yard->Traffic.Advance(0.1);
		for (int32 I = 0; I < Yard->Traffic.Tugs.Num(); ++I)
		{
			const FTug& T = Yard->Traffic.Tugs[I];
			if (T.Good != INDEX_NONE && T.Flies() && T.Time >= Scene.After && T.Time < Scene.After + 0.3 && T.Way.Seconds - T.Time > Scene.Seconds * Scene.Fast * 0.9 && Yard->Traffic.Ships.IsValidIndex(T.Ship) && Yard->Traffic.Ships[T.Ship].Name == Scene.Ship)
			{
				Tug = I;
				LastTug = T.Lid() * 100;
				UE_LOG(LogMercatorFilm, Display, TEXT("FILM %s: tug %d after %.0f s, its way takes %.0f s"), *Scene.Name, I, Gone, T.Way.Seconds);
				return true;
			}
		}
	}
	return false;
}

bool AMercatorFilm::Begin(const FFilmScene& Scene)
{
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	AMercatorPawn* Pawn = Player ? Cast<AMercatorPawn>(Player->GetPawn()) : nullptr;
	AMercatorYardHUD* HUD = Player ? Cast<AMercatorYardHUD>(Player->GetHUD()) : nullptr;
	if (!Pawn || !HUD)
		return false;
	if (!Scene.Stage.IsEmpty() && Scene.After < 0)
	{
		// a copy finds out when it is
		const EStage Stage = EStage(FFilm::StageOf(Scene.Stage));
		FTraffic Ahead = Yard->Traffic;
		const FVoyage* Ship = Ahead.Ships.FindByPredicate([&](const FVoyage& V) { return V.Name == Scene.Ship; });
		if (!Ship)
			return false;
		double Gone = 0;
		for (EStage Before = Ship->Stage; Gone < 3 * 3600 && (Ship->Stage != Stage || Before == Stage); Gone += 0.1)
		{
			Before = Ship->Stage;
			Ahead.Advance(0.1);
		}
		for (double Time = 0; Time < Gone + Scene.After; Time += 0.1)
			Yard->Traffic.Advance(0.1);
		UE_LOG(LogMercatorFilm, Display, TEXT("FILM %s: %s begins after %.0f s"), *Scene.Name, *Scene.Stage, Gone);
	}
	else if (!Scene.Stage.IsEmpty() && !Yard->Skip(Scene.Ship, EStage(FFilm::StageOf(Scene.Stage)), Scene.After))
		return false;
	if (Scene.Look == TEXT("tug") && !FindTug(Scene))
		return false;
	Yard->bJumped = true;
	Seen = HUD->Selected = nullptr;
	int32 Line = INDEX_NONE;
	for (int32 I = 0; I < MercatorLines::Num; ++I)
		if (Scene.Line == MercatorLines::Names[I])
			Line = I;
	for (TActorIterator<AMercatorBlocks> B(GetWorld()); B; ++B)
	{
		if (B->Assembly.Name == Scene.Look || TEXT("bridge of ") + B->Assembly.Name == Scene.Look)
			Seen = *B;
		if (B->Assembly.Name == Scene.Selected)
			HUD->Selected = *B;
		if (HUD->Line != Line)
			B->ShowLine(Yard->Catalogue, Line);
	}
	HUD->Line = Line;
	if (!Seen && Tug == INDEX_NONE)
		return false;
	// for whoever writes the next scene: where things are, in metres beside the middle
	if (Seen)
	{
		const FBox Box(Seen->Bounds.Min * MercatorGrid::Metres, Seen->Bounds.Max * MercatorGrid::Metres);
		FString Rings;
		for (int32 I = 1; I < Seen->Assembly.Frames.Num(); ++I)
			Rings += FString::Printf(TEXT(", ring at x %.0f with radius %.0f"), Seen->Assembly.Frames[I].X * MercatorGrid::Metres - Box.GetCenter().X, Seen->Assembly.Frames[I].Ceiling * MercatorGrid::Metres);
		UE_LOG(LogMercatorFilm, Display, TEXT("FILM %s: %s is %.0f x %.0f x %.0f m, turned by %.0f degrees%s"), *Scene.Name, *Scene.Look, Box.GetSize().X, Box.GetSize().Y, Box.GetSize().Z, Seen->GetActorRotation().Yaw, *Rings);
	}
	Yard->Paths = Scene.bWay ? 1 : 0;
	GetWorldSettings()->SetTimeDilation(Scene.Fast);
	HUD->Film.bOn = true;
	HUD->Film.bNames = Scene.bNames;
	HUD->Film.bList = Scene.bList;
	Pawn->bHeld = true;
	Pawn->Followed = nullptr;
	Pawn->Brighter(Scene.Stops);
	Player->SetViewTarget(Pawn);
	Player->PlayerCameraManager->SetGameCameraCutThisFrame();
	return true;
}

void AMercatorFilm::Pose(const FFilmScene& Scene, double Time)
{
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	AMercatorPawn* Pawn = Cast<AMercatorPawn>(Player->GetPawn());
	AMercatorYardHUD* HUD = Cast<AMercatorYardHUD>(Player->GetHUD());
	const FFilmView V = Scene.View(Time);
	FVector Middle;
	if (Scene.Look == TEXT("tug"))
	{
		if (FVector At; Yard->TugAt(Tug, At))
			LastTug = At;
		Middle = LastTug + V.At * 100;
	}
	else if (const FPart* Bridge = Scene.Look.StartsWith(TEXT("bridge of ")) ? Seen->Assembly.Parts.FindByPredicate([&](const FPart& P) { return Yard->Catalogue.Types[P.Type].Look == TEXT("bridge"); }) : nullptr)
		Middle = Seen->GetActorTransform().TransformPosition(Seen->Assembly.Place(*Bridge).GetLocation() * AMercatorBlocks::Unit + V.At * 100);
	else if (Seen->Assembly.bStation)
		Middle = Seen->GetActorTransform().TransformPosition(FVector(Seen->Bounds.GetCenter().X, 0, 0) * AMercatorBlocks::Unit + V.At * 100);
	else
		Middle = Seen->GetActorTransform().TransformPosition(Seen->Bounds.GetCenter() * AMercatorBlocks::Unit + V.At * 100);
	FStrategyCamera& View = Pawn->View;
	View.Focus = Middle;
	View.Distance = View.WantedDistance = V.Far * 100;
	View.Yaw = View.WantedYaw = V.Yaw;
	View.Pitch = View.WantedPitch = V.Pitch;
	Pawn->SetActorLocationAndRotation(View.Eye(), View.Rotation());

	HUD->Film.Dark = Scene.Dark(Time);
	HUD->Film.Text = FFilmText();
	HUD->Film.Strength = 0;
	for (const FFilmText& T : Scene.Texts)
		if (T.Strength(Time) > 0)
		{
			HUD->Film.Text = T;
			HUD->Film.Strength = T.Strength(Time);
		}
	FVector2D Place;
	HUD->Film.bPointer = Scene.PointerAt(Time, Place);
	HUD->Film.Pointer = Place;
}

void AMercatorFilm::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// shaders and textures need a moment at the start
	if (FPlatformTime::Seconds() - Began < 8)
		return;
	if (Now < 0 || Frame >= FMath::RoundToInt(Film.Scenes[Now].Seconds * Rate))
	{
		if (Now >= 0)
		{
			Close();
			UE_LOG(LogMercatorFilm, Display, TEXT("FILM %s: %d pictures in %.0f s"), *Film.Scenes[Now].Name, Frame, FPlatformTime::Seconds() - SceneBegan);
		}
		if (++Now >= Film.Scenes.Num())
		{
			UE_LOG(LogMercatorFilm, Display, TEXT("FILM finished: %d scenes, %.0f seconds"), Film.Scenes.Num(), Film.Seconds());
			FPlatformMisc::RequestExit(false);
			SetActorTickEnabled(false);
			return;
		}
		if (!Begin(Film.Scenes[Now]))
		{
			UE_LOG(LogMercatorFilm, Error, TEXT("FILM %s: its ship, station or tug is not there"), *Film.Scenes[Now].Name);
			FPlatformMisc::RequestExit(false);
			SetActorTickEnabled(false);
			return;
		}
		SceneBegan = FPlatformTime::Seconds();
		Frame = 0;
		Warm = 50;  // light and shadows collect several pictures before they are good
	}
	const FFilmScene& Scene = Film.Scenes[Now];
	Pose(Scene, Warm > 0 ? 0 : Frame / Rate);
	if (Warm > 0)
	{
		--Warm;
		return;
	}
	++Frame;
	bWants = true;
	FScreenshotRequest::RequestScreenshot(false);
}

void AMercatorFilm::Picture(int32 Width, int32 Height, const TArray<FColor>& Pixels)
{
	if (!bWants)
		return;
	bWants = false;
	const FString& Name = Film.Scenes[Now].Name;
	if (!Encoder.IsValid())
	{
		FPlatformProcess::CreatePipe(PipeRead, PipeWrite, true);
		const FString How = FString::Printf(TEXT("-y -loglevel error -f rawvideo -pix_fmt bgra -s %dx%d -r %g -i pipe:0 -vf scale=out_color_matrix=bt709:out_range=tv,format=yuv420p -c:v libx264 -preset medium -crf 18 -aq-mode 3 -colorspace bt709 -color_primaries bt709 -color_trc bt709 \"%s\""),
			Width, Height, Rate, *(Folder / Name + TEXT(".mp4")));
		Encoder = FPlatformProcess::CreateProc(*Program, *How, false, true, true, nullptr, 0, nullptr, nullptr, PipeRead);
		if (!Encoder.IsValid())
		{
			UE_LOG(LogMercatorFilm, Error, TEXT("FILM cannot start %s"), *Program);
			FPlatformMisc::RequestExit(false);
			return;
		}
	}
	if (Writing.IsValid() && !Writing.Get())
		UE_LOG(LogMercatorFilm, Error, TEXT("FILM %s: ffmpeg does not take picture %d"), *Name, Frame);
	Writing = Async(EAsyncExecution::ThreadPool, [Pipe = PipeWrite, Copy = Pixels]()
	{
		const uint8* Data = reinterpret_cast<const uint8*>(Copy.GetData());
		for (int64 Left = int64(Copy.Num()) * 4; Left > 0;)
		{
			int32 Done = 0;
			if (!FPlatformProcess::WritePipe(Pipe, Data, int32(FMath::Min<int64>(Left, 1 << 20)), &Done) && Done <= 0)
				return false;
			Data += Done;
			Left -= Done;
		}
		return true;
	});
}

void AMercatorFilm::Close()
{
	if (Writing.IsValid())
		Writing.Get();
	Writing.Reset();
	if (!Encoder.IsValid())
		return;
	FPlatformProcess::ClosePipe(PipeRead, PipeWrite);
	PipeRead = PipeWrite = nullptr;
	FPlatformProcess::WaitForProc(Encoder);
	int32 Code = 0;
	if (!FPlatformProcess::GetProcReturnCode(Encoder, &Code) || Code != 0)
		UE_LOG(LogMercatorFilm, Error, TEXT("FILM ffmpeg ended with %d"), Code);
	FPlatformProcess::CloseProc(Encoder);
	Encoder.Reset();
}
