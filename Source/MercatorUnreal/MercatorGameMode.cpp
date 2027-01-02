#include "MercatorGameMode.h"
#include "Engine/PostProcessVolume.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/App.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "MercatorShip.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Styling/CoreStyle.h"
#include "UObject/ConstructorHelpers.h"
#include "UnrealClient.h"

DEFINE_LOG_CATEGORY_STATIC(LogMercator, Log, All);

AMercatorPawn::AMercatorPawn()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;  // after the ships
	PrimaryActorTick.bTickEvenWhenPaused = true;
	Camera = CreateDefaultSubobject<UCameraComponent>("Camera");
	RootComponent = Camera;
	// a narrow view from far away has little perspective, almost like a drawing
	Camera->SetFieldOfView(40.0f);
	Camera->bConstrainAspectRatio = false;
	bUseControllerRotationYaw = false;
}

void AMercatorPawn::BeginPlay()
{
	Super::BeginPlay();
	SetActorLocationAndRotation(View.Eye(), View.Rotation());
	GetWorld()->bIsCameraMoveableWhenPaused = true;  // otherwise all edges are rough while time stands still
	if (APlayerController* Player = GetWorld()->GetFirstPlayerController())
	{
		Player->bShowMouseCursor = true;
		FInputModeGameAndUI Mode;
		Mode.SetHideCursorDuringCapture(false);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Player->SetInputMode(Mode);
#if WITH_EDITOR
		// The editor has its own use for the Pause key: it takes the keyboard away from the game. Here the game gets the key first.
		if (UGameViewportClient* Window = GetWorld()->GetGameViewport(); Window && Window->OnGameViewportInputKey().IsBound())
		{
			const FOnGameViewportInputKey Editor = Window->OnGameViewportInputKey();
			Window->OnGameViewportInputKey().BindWeakLambda(Player, [Player, Editor](FKey Key, FModifierKeysState Modifiers, EInputEvent Event)
			{
				if (Key != EKeys::Pause)
					return Editor.IsBound() && Editor.Execute(Key, Modifiers, Event);
				if (Event == IE_Pressed)
					Player->SetPause(!Player->IsPaused());
				return true;
			});
		}
#endif
	}
}

void AMercatorPawn::Brighter(double Stops)
{
	double Level = 0;
	for (TActorIterator<APostProcessVolume> V(GetWorld()); V; ++V)
		if (V->Settings.bOverride_AutoExposureBias)
			Level = V->Settings.AutoExposureBias;
	Camera->PostProcessSettings.bOverride_AutoExposureBias = Stops != 0;
	Camera->PostProcessSettings.AutoExposureBias = Level + Stops;
}

void AMercatorPawn::PressKey(const FString& Key, bool bDown)
{
#if WITH_EDITOR
	// the way of a real key: the editor may keep it
	if (UGameViewportClient* Window = GetWorld()->GetGameViewport(); Window && Window->OnGameViewportInputKey().IsBound()
		&& Window->OnGameViewportInputKey().Execute(FKey(*Key), FModifierKeysState(), bDown ? IE_Pressed : IE_Released))
		return;
#endif
	if (APlayerController* Player = Cast<APlayerController>(GetController()))
		Player->InputKey(FInputKeyEventArgs::CreateSimulated(FKey(*Key), bDown ? IE_Pressed : IE_Released, bDown ? 1.0f : 0.0f));
}

bool AMercatorPawn::Below(APlayerController& Player, const FVector2D& Mouse, FVector& Place) const
{
	FVector From, Direction;
	if (!Player.DeprojectScreenPositionToWorld(Mouse.X, Mouse.Y, From, Direction))
		return false;
	Place = FStrategyCamera::OnPlane(From, Direction, View.Focus.Z);
	return true;
}

void AMercatorPawn::Input(APlayerController& Player, float DeltaSeconds)
{
	if (const AMercatorHUD* HUD = Cast<AMercatorHUD>(Player.GetHUD()); HUD && HUD->IsReading())
	{
		bHadMouse = false;
		return;
	}
	auto Down = [&](const FKey& A, const FKey& B) { return Player.IsInputKeyDown(A) || Player.IsInputKeyDown(B) ? 1.0 : 0.0; };
	const FVector2D Way(Down(EKeys::W, EKeys::Up) - Down(EKeys::S, EKeys::Down), Down(EKeys::D, EKeys::Right) - Down(EKeys::A, EKeys::Left));
	if (!Way.IsZero())
	{
		Followed = nullptr;
		View.Pan(Way.GetSafeNormal() * (Down(EKeys::LeftShift, EKeys::RightShift) > 0 ? 2.5 : 1.0), DeltaSeconds);
	}
	View.Turn((Down(EKeys::E, EKeys::PageDown) - Down(EKeys::Q, EKeys::PageUp)) * 80.0 * DeltaSeconds, 0);
	if (Player.WasInputKeyJustPressed(EKeys::Home))
	{
		Followed = nullptr;
		View = FStrategyCamera();
	}

	FVector2D Mouse;
	const bool bMouse = Player.GetMousePosition(Mouse.X, Mouse.Y);
	const double Steps = (Player.WasInputKeyJustPressed(EKeys::MouseScrollUp) ? 1.0 : 0.0) - (Player.WasInputKeyJustPressed(EKeys::MouseScrollDown) ? 1.0 : 0.0);
	if (Steps != 0.0)
	{
		FVector At = View.Focus;
		if (bMouse)
			Below(Player, Mouse, At);
		View.Zoom(Steps, At);
	}
	if (bMouse && bHadMouse)
	{
		const FVector2D Moved = Mouse - LastMouse;
		if (Player.IsInputKeyDown(EKeys::RightMouseButton))
			View.Turn(Moved.X * 0.25, Moved.Y * 0.2);
		FVector Old, New;
		if (Player.IsInputKeyDown(EKeys::MiddleMouseButton) && !Moved.IsZero() && Below(Player, LastMouse, Old) && Below(Player, Mouse, New))
		{
			Followed = nullptr;
			View.Shift(Old - New);
		}
	}
	if (bMouse && Player.WasInputKeyJustPressed(EKeys::LeftMouseButton))
		if (const AMercatorHUD* HUD = Cast<AMercatorHUD>(Player.GetHUD()))
			if (AMercatorShip* Ship = HUD->ShipAt(Mouse))
				Follow(Ship, FVector(0, 0, 1200));
	LastMouse = Mouse;
	bHadMouse = bMouse;
}

void AMercatorPawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bHeld)
		return;
	DeltaSeconds = FApp::GetDeltaTime();  // the camera is as fast as always when time runs faster
	if (APlayerController* Player = Cast<APlayerController>(GetController()))
		Input(*Player, DeltaSeconds);
	const FVector Middle = Followed ? Followed->GetActorTransform().TransformPosition(FollowedAt) : FVector::ZeroVector;
	View.Tick(DeltaSeconds, Followed ? &Middle : nullptr);
	SetActorLocationAndRotation(View.Eye(), View.Rotation());
}

AMercatorGameMode::AMercatorGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	DefaultPawnClass = AMercatorPawn::StaticClass();
	PlayerControllerClass = AMercatorPlayer::StaticClass();
	HUDClass = AMercatorHUD::StaticClass();
}

FString AMercatorHUD::Help() const
{
	return TEXT("W A S D move    wheel zoom    right button turn    middle button drag    click a ship to follow it    C all components    O all keys and settings");
}

AMercatorHUD::AMercatorHUD()
{
	static ConstructorHelpers::FObjectFinder<UFont> Found(TEXT("/Engine/EngineFonts/Roboto"));
	Letters = Found.Object;
}

/** The game, the windows of the editor, and the limit of frames. */
static const TCHAR* const Waiting[] = {TEXT("r.VSync"), TEXT("r.VSyncEditor"), TEXT("t.MaxFPS")};

void AMercatorHUD::BeginPlay()
{
	Super::BeginPlay();
	for (const TCHAR* Name : Waiting)
		if (const IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(Name))
			Before.Add(V->GetInt());
		else
			Before.Add(0);
	Wait(false);
	LoadVideo();
}

void AMercatorHUD::EndPlay(const EEndPlayReason::Type Why)
{
	for (int32 I = 0; I < Before.Num(); ++I)
		if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(Waiting[I]))
			V->Set(Before[I], ECVF_SetByCode);
	LeaveVideo();  // the editor goes on with its own
	Super::EndPlay(Why);
}

void AMercatorHUD::Wait(bool bForScreen)
{
	bWaits = bForScreen;
	// without a limit of our own the editor never makes more than 120 frames, see UEditorEngine::GetMaxTickRate
	const int32 Now[] = {bForScreen, bForScreen, 1000};
	for (int32 I = 0; I < 3; ++I)
		if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(Waiting[I]))
			V->Set(Now[I], ECVF_SetByCode);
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
		{
			PerSecond = Frames / (Now - Since);
			Speed = FString::Printf(TEXT("%.0f FPS"), PerSecond);
			Worst = FString::Printf(TEXT("max %.0f ms"), Slowest * 1000.0);
		}
		Since = Now;
		Frames = 0;
		Slowest = 0.0;
	}
	if (PlayerOwner && PlayerOwner->WasInputKeyJustPressed(EKeys::H))
		bShow = !bShow;
	if (PlayerOwner && PlayerOwner->WasInputKeyJustPressed(EKeys::Pause))
		PlayerOwner->SetPause(!PlayerOwner->IsPaused());
	if (PlayerOwner && PlayerOwner->WasInputKeyJustPressed(EKeys::V))
		Wait(!bWaits);
	Shown.Reset();
	if (!bShow || !Canvas || !PlayerOwner)
		return;

	// real letters of the wanted size, a stretched picture of small letters is hard to read
	const float Scale = FMath::Max(0.8f, Canvas->ClipY / 1080.0f);
	const FSlateFontInfo Small = FCoreStyle::GetDefaultFontStyle("Regular", FMath::RoundToInt(11 * Scale));
	const FSlateFontInfo Name = FCoreStyle::GetDefaultFontStyle("Bold", FMath::RoundToInt(16 * Scale));
	const FSlateFontInfo Goods = FCoreStyle::GetDefaultFontStyle("Bold", FMath::RoundToInt(12 * Scale));
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	auto Write = [&](const FString& Text, const FSlateFontInfo& Font, const FVector2D& At, const FLinearColor& Color)
	{
		FCanvasTextItem Item(At, FText::FromString(Text), Letters, Color);
		Item.SlateFontInfo = Font;  // without the UFont nothing is drawn
		Item.EnableShadow(FLinearColor(0, 0, 0, 0.8f));
		Canvas->DrawItem(Item);
	};
	auto Line = [&](const FString& Text, float Y)
	{
		const FVector2D Size(Measure->Measure(Text, Small));
		DrawRect(FLinearColor(0, 0, 0, 0.45f), 10 * Scale, Y - 3 * Scale, Size.X + 12 * Scale, Size.Y + 6 * Scale);
		Write(Text, Small, FVector2D(16 * Scale, Y), FLinearColor(0.75f, 1.0f, 0.75f));
	};
	if (!Film.bOn)
	{
		DrawBar();
		Line(Help(), Canvas->ClipY - 32 * Scale);
	}

	FVector Eye;
	FRotator Look;
	PlayerOwner->GetPlayerViewPoint(Eye, Look);
	const AMercatorPawn* Pawn = Cast<AMercatorPawn>(GetOwningPawn());
	const FVector2D Screen(Canvas->ClipX, Canvas->ClipY);
	const FVector2D Pad(9 * Scale, 5 * Scale);
	struct FText2 { FString Title, Cargo; double TitleHeight; };
	TArray<FText2> Texts;
	TArray<FBox2D> Wanted, Tiny;
	for (TActorIterator<AMercatorShip> Ship(GetWorld()); Ship; ++Ship)
	{
		// the ship in the picture
		FBox2D Body(ForceInit);
		bool bBehind = false;
		for (int32 I = 0; I < 8; ++I)
		{
			const FVector Corner = Ship->GetActorTransform().TransformPosition(FVector(I & 1 ? 4100 : -3900, I & 2 ? 1700 : -1700, I & 4 ? 2300 : 0));
			bBehind |= FVector::DotProduct(Corner - Eye, Look.Vector()) < 100.0;
			if (bBehind)
				break;
			const FVector P = Project(Corner, false);
			Body += FVector2D(P.X, P.Y);
		}
		if (bBehind || Body.Max.X < 0 || Body.Max.Y < 0 || Body.Min.X > Screen.X || Body.Min.Y > Screen.Y)
			continue;
		FText2 T;
		T.Title = FString::Printf(TEXT("%s   %d of %d"), *Ship->TraderName, Ship->Containers(), FCargoHold::Size);
		T.Cargo = Ship->Describe();
		const FVector2D A(Measure->Measure(T.Title, Name)), B(Measure->Measure(T.Cargo, Goods));
		T.TitleHeight = A.Y;
		const FVector2D Size = FVector2D(FMath::Max(A.X, B.X), A.Y + (T.Cargo.IsEmpty() ? 0 : B.Y)) + Pad * 2;
		const FVector2D At(Body.GetCenter().X - Size.X / 2, Body.Min.Y - 16 * Scale - Size.Y);
		Texts.Add(T);
		if (Body.GetSize().GetMax() < 40 * Scale)
			Tiny.Add(Body);
		Wanted.Add(FBox2D(At, At + Size));
		Shown.Add({*Ship, FBox2D(ForceInit), Body});
	}
	const TArray<FBox2D> Places = FLabels::Place(Wanted, Screen, 4 * Scale, Tiny);
	for (int32 I = 0; I < Places.Num(); ++I)
	{
		const FBox2D& Box = Places[I];
		const FBox2D& Body = Shown[I].Body;
		Shown[I].Text = Box;
		const bool bFollowed = Pawn && Pawn->Followed == Shown[I].Ship.Get();
		const FLinearColor Color = bFollowed ? FLinearColor(0.08f, 0.65f, 1.0f) : FLinearColor(1.0f, 0.45f, 0.06f);
		// a line from the text to the ship
		const double From = Box.Max.Y <= Body.GetCenter().Y ? Box.Max.Y : Box.Min.Y;
		const double To = Box.Max.Y <= Body.Min.Y ? Body.Min.Y : Body.GetCenter().Y;
		DrawLine(FMath::Clamp(Body.GetCenter().X, Box.Min.X, Box.Max.X), From, Body.GetCenter().X, To, Color, 1.5f * Scale);
		// a ship that is too small to see gets a frame, and so does the one that the camera follows
		if (bFollowed || Body.GetSize().GetMax() < 40 * Scale)
		{
			const FVector2D Half = FVector2D::Max(Body.GetExtent() + FVector2D(4 * Scale), FVector2D(9 * Scale));
			const FVector2D M = Body.GetCenter();
			for (int32 K = 0; K < 4; ++K)
			{
				const FVector2D Side(K & 1 ? 1 : -1, K & 2 ? 1 : -1);
				const FVector2D Corner = M + Half * Side, Arm = FVector2D::Min(Half * 0.6, FVector2D(18 * Scale)) * Side;
				DrawLine(Corner.X, Corner.Y, Corner.X - Arm.X, Corner.Y, Color, 2 * Scale);
				DrawLine(Corner.X, Corner.Y, Corner.X, Corner.Y - Arm.Y, Color, 2 * Scale);
			}
		}
		DrawRect(FLinearColor(0.01f, 0.015f, 0.025f, 0.78f), Box.Min.X, Box.Min.Y, Box.GetSize().X, Box.GetSize().Y);
		DrawRect(Color, Box.Min.X, Box.Min.Y, 3 * Scale, Box.GetSize().Y);
		Write(Texts[I].Title, Name, Box.Min + Pad, Color);
		Write(Texts[I].Cargo, Goods, Box.Min + Pad + FVector2D(0, Texts[I].TitleHeight), FLinearColor::White);
	}
}

void AMercatorHUD::DrawFilm()
{
	if (!Film.bOn || !Canvas)
		return;
	const double Scale = Canvas->ClipY / 1080.0;
	const FVector2D Screen(Canvas->ClipX, Canvas->ClipY);
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	if (Film.bPointer)
	{
		// the usual arrow of a mouse
		const FVector2D At = Film.Pointer * Screen;
		auto Arrow = [&](double Size, const FLinearColor& Color, const FVector2D& By)
		{
			const FVector2D A = At + By * Scale, B = A + FVector2D(0, 27) * Size * Scale, C = A + FVector2D(19, 19) * Size * Scale;
			FCanvasTriangleItem Item(A, B, C, GWhiteTexture);
			Item.SetColor(Color);
			Canvas->DrawItem(Item);
		};
		Arrow(1.25, FLinearColor::Black, FVector2D(-2, -3.5));
		Arrow(1.0, FLinearColor::White, FVector2D::ZeroVector);
	}
	auto Black = [&](double Much)
	{
		FCanvasTileItem Item(FVector2D::ZeroVector, Screen, FLinearColor(0, 0, 0, Much));
		Item.BlendMode = SE_BLEND_Translucent;
		if (Much > 0)
			Canvas->DrawItem(Item);
	};
	const FFilmText& T = Film.Text;
	if (!T.bCard)
		Black(FMath::SmoothStep(0.0, 1.0, Film.Dark));
	if (Film.Strength > 0)
	{
		const FSlateFontInfo Large = FCoreStyle::GetDefaultFontStyle("Bold", FMath::RoundToInt((T.bCard ? 62 : 24) * Scale));
		const FSlateFontInfo Small = FCoreStyle::GetDefaultFontStyle("Regular", FMath::RoundToInt((T.bCard ? 23 : 17) * Scale));
		const double Gap = 7 * Scale;
		TArray<FVector2D> Sizes = {FVector2D(Measure->Measure(T.Title, Large))};
		for (const FString& L : T.Lines)
			Sizes.Add(FVector2D(Measure->Measure(L, Small)));
		FVector2D Size = FVector2D::ZeroVector;
		for (const FVector2D& S : Sizes)
			Size = FVector2D(FMath::Max(Size.X, S.X), Size.Y + S.Y + Gap);
		if (T.bCard)
			Black(FMath::Max(FMath::SmoothStep(0.0, 1.0, Film.Dark), 0.35 * Film.Strength));
		const FVector2D Pad(26 * Scale, 18 * Scale), From = T.bCard ? (Screen - Size) / 2 : FVector2D(70 * Scale, Screen.Y - 70 * Scale - Size.Y - Pad.Y);
		if (!T.bCard)
		{
			FCanvasTileItem Back(From - Pad, Size + Pad * 2 - FVector2D(0, Gap), FLinearColor(0.008f, 0.012f, 0.02f, 0.72 * Film.Strength));
			Back.BlendMode = SE_BLEND_Translucent;
			Canvas->DrawItem(Back);
			FCanvasTileItem Edge(From - Pad, FVector2D(4 * Scale, Size.Y + Pad.Y * 2 - Gap), FLinearColor(1.0f, 0.45f, 0.06f, Film.Strength));
			Edge.BlendMode = SE_BLEND_Translucent;
			Canvas->DrawItem(Edge);
		}
		FVector2D At = From;
		for (int32 I = 0; I < Sizes.Num(); ++I)
		{
			FCanvasTextItem Item(FVector2D(T.bCard ? (Screen.X - Sizes[I].X) / 2 : At.X, At.Y), FText::FromString(I ? T.Lines[I - 1] : T.Title), Letters, FLinearColor(I ? 0.86f : 1.0f, I ? 0.9f : 1.0f, I ? 0.94f : 1.0f, Film.Strength));
			Item.SlateFontInfo = I ? Small : Large;
			Item.BlendMode = SE_BLEND_Translucent;
			Canvas->DrawItem(Item);
			At.Y += Sizes[I].Y + Gap;
		}
	}
}

AMercatorHUD::FNews AMercatorHUD::News() const
{
	return {FString(), FString(), FString(), {{TEXT("V"), TEXT("VSync"), bWaits ? TEXT("on") : TEXT("off"), bWaits}}};
}

void AMercatorHUD::DrawBar()
{
	const double Scale = FMath::Max(0.8, Canvas->ClipY / 1080.0);
	auto Font = [&](const char* Weight, double Size) { return FCoreStyle::GetDefaultFontStyle(Weight, FMath::RoundToInt(Size * Scale)); };
	const FSlateFontInfo Tiny = Font("Regular", 9), Small = Font("Regular", 10), Bold = Font("Bold", 10), Large = Font("Bold", 19);
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	auto Wide = [&](const FString& Text, const FSlateFontInfo& F) { return double(Measure->Measure(Text, F).X); };
	const FLinearColor Back(0.01f, 0.015f, 0.025f, 0.78f), Blue(0.08f, 0.65f, 1.0f), White(0.9f, 0.93f, 0.96f), Dim(0.42f, 0.48f, 0.55f), Key(0.05f, 0.075f, 0.11f, 0.95f);
	// At is the left end of the text, and the middle of its height
	auto Write = [&](const FString& Text, const FSlateFontInfo& F, double X, double Y, const FLinearColor& Color)
	{
		FCanvasTextItem Item(FVector2D(X, Y - Measure->Measure(Text, F).Y / 2), FText::FromString(Text), Letters, Color);
		Item.SlateFontInfo = F;
		Canvas->DrawItem(Item);
	};
	const FNews What = News();
	const FDateTime Date = FGameClock::At(GetWorld()->GetTimeSeconds());
	const double Pad = 12 * Scale, Button = 24 * Scale, Cell = 120 * Scale;
	// the widths do not change with every minute
	const FString Day = FGameClock::Weekday(Date), Month = FGameClock::Month(Date);
	const double ClockWide = Wide(TEXT("00:00"), Large), DateWide = FMath::Max(Wide(Month, Bold), Wide(TEXT("WED 30"), Bold)), YearWide = Wide(TEXT("0000"), Large);
	const double TimeWide = FMath::Max(FTimeSpeed::Num * (Button + 3 * Scale), Wide(FTimeSpeed::Name(0), Tiny));
	const int32 Columns = (What.Switches.Num() + 2) / 2;  // one more for the frames per second
	const double NameWide = Wide(What.Place, Large), FactsWide = FMath::Max(Wide(What.Facts, Small), Wide(TEXT("MUSIC  ") + What.Music, Small) + 4 * Scale);
	Bar = FStatusBar::Place(Canvas->ClipX, Scale, ClockWide + DateWide + YearWide + TimeWide + 5 * Pad, What.Place.IsEmpty() ? 0 : NameWide + FactsWide + 3 * Pad, Columns * Cell + Pad);
	const double Y = Bar.Left.GetCenter().Y, Up = Y - 11 * Scale, Down = Y + 11 * Scale;
	auto Panel = [&](const FBox2D& B)
	{
		DrawRect(Back, B.Min.X, B.Min.Y, B.GetSize().X, B.GetSize().Y);
		DrawRect(Blue * 0.6f, B.Min.X, B.Max.Y - 2 * Scale, B.GetSize().X, 2 * Scale);
	};
	FVector2D Mouse(-1, -1);
	if (!PlayerOwner->GetMousePosition(Mouse.X, Mouse.Y))
		Mouse = FVector2D(-1, -1);
	const bool bClick = PlayerOwner->WasInputKeyJustPressed(EKeys::LeftMouseButton);

	// time, date and how fast time runs
	Panel(Bar.Left);
	double X = Bar.Left.Min.X + Pad;
	Write(FGameClock::Time(Date), Large, X, Y, White);
	X += ClockWide + Pad;
	Write(Day, Bold, X + DateWide - Wide(Day, Bold), Up, White);
	Write(Month, Bold, X + DateWide - Wide(Month, Bold), Down, Dim);
	X += DateWide + Pad;
	Write(FString::FromInt(Date.GetYear()), Large, X, Y, White);
	X += YearWide + Pad;
	const int32 Now = FTimeSpeed::Now(GetWorldSettings()->TimeDilation, PlayerOwner->IsPaused());
	Write(FTimeSpeed::Name(Now), Tiny, X, Up - 2 * Scale, Now == 1 ? Dim : Blue);
	for (int32 I = 0; I < FTimeSpeed::Num; ++I)
	{
		const FBox2D B(FVector2D(X + I * (Button + 3 * Scale), Down - 9 * Scale), FVector2D(X + I * (Button + 3 * Scale) + Button, Down + 9 * Scale));
		const bool bOver = B.IsInside(Mouse);
		DrawRect(I == Now ? Blue : bOver ? Dim : Key, B.Min.X, B.Min.Y, Button, B.GetSize().Y);
		const FLinearColor Ink = I == Now ? FLinearColor(0.005f, 0.01f, 0.02f) : White;
		const FVector2D M = B.GetCenter();
		const double S = 4.5 * Scale;
		if (I == 0)
			for (const double Side : {-1.0, 1.0})
				DrawRect(Ink, M.X + Side * 3 * Scale - 1.25 * Scale, M.Y - S, 2.5 * Scale, 2 * S);
		for (int32 K = 0; K < I; ++K)
		{
			const double At = M.X + (K - I / 2.0) * 6 * Scale;
			FCanvasTriangleItem Arrow(FVector2D(At, M.Y - S), FVector2D(At + 6 * Scale, M.Y), FVector2D(At, M.Y + S), GWhiteTexture);
			Arrow.SetColor(Ink);
			Canvas->DrawItem(Arrow);
		}
		if (bOver && bClick)
		{
			PlayerOwner->SetPause(I == 0 && Now != 0);
			if (I > 0)
				GetWorldSettings()->SetTimeDilation(FTimeSpeed::Of[I]);
		}
	}

	// where we are, and the music
	if (!What.Place.IsEmpty())
	{
		Panel(Bar.Middle);
		X = Bar.Middle.Min.X + Pad;
		Write(What.Place, Large, X, Y, White);
		X += NameWide + Pad;
		// a long title ends before the panel does
		auto Fit = [&](FString Text, double Room)
		{
			if (Wide(Text, Small) <= Room)
				return Text;
			while (!Text.IsEmpty() && Wide(Text + TEXT("..."), Small) > Room)
				Text.LeftChopInline(1);
			return Text.TrimEnd() + TEXT("...");
		};
		const double Room = Bar.Middle.Max.X - Pad / 2 - X, Title = Wide(TEXT("MUSIC  "), Small);
		Write(Fit(What.Facts, Room), Small, X, Up, White);
		Write(TEXT("MUSIC"), Small, X, Down, Dim);
		Write(Fit(What.Music.IsEmpty() ? TEXT("none") : What.Music, Room - Title), Small, X + Title, Down, What.Music.IsEmpty() ? Dim : Blue);
	}

	// every switch with its key, and the frames per second
	Panel(Bar.Right);
	for (int32 I = 0; I <= What.Switches.Num(); ++I)
	{
		const FVector2D At(Bar.Right.Min.X + Pad / 2 + I / 2 * Cell, I % 2 ? Down : Up);
		if (I == What.Switches.Num())
		{
			Write(Speed, Bold, At.X + 4 * Scale, At.Y, White);
			Write(Worst, Tiny, At.X + 8 * Scale + Wide(TEXT("000 FPS"), Bold), At.Y, Dim);
			break;
		}
		const FSwitch& S = What.Switches[I];
		const FBox2D B(At + FVector2D(0, -10 * Scale), At + FVector2D(Cell - 4 * Scale, 10 * Scale));
		const bool bOver = B.IsInside(Mouse);
		if (bOver)
			DrawRect(Key, B.Min.X, B.Min.Y, B.GetSize().X, B.GetSize().Y);
		DrawRect(S.bOn ? Blue : Key, At.X + 2 * Scale, At.Y - 8 * Scale, 16 * Scale, 16 * Scale);
		Write(S.Key, Bold, At.X + 10 * Scale - Wide(S.Key, Bold) / 2, At.Y, S.bOn ? FLinearColor(0.005f, 0.01f, 0.02f) : White);
		Write(S.Name, Small, At.X + 24 * Scale, At.Y, bOver ? White : Dim);
		Write(S.State, Small, At.X + 30 * Scale + Wide(S.Name, Small), At.Y, S.bOn ? White : Dim);
		// a click is the same as the key
		if (bOver && bClick)
			if (AMercatorPawn* Pawn = Cast<AMercatorPawn>(GetOwningPawn()))
			{
				Pawn->PressKey(S.Key, true);
				Pawn->PressKey(S.Key, false);
			}
	}
}

AMercatorShip* AMercatorHUD::ShipAt(const FVector2D& Mouse) const
{
	if (OnBar(Mouse))
		return nullptr;
	for (const FShown& S : Shown)
		if (S.Text.IsInside(Mouse))
			return S.Ship.Get();
	AMercatorShip* Best = nullptr;
	double Nearest = TNumericLimits<double>::Max();
	for (const FShown& S : Shown)
	{
		const double Way = FVector2D::Distance(S.Body.GetCenter(), Mouse);
		if (S.Body.ExpandBy(10).IsInside(Mouse) && Way < Nearest)
		{
			Best = S.Ship.Get();
			Nearest = Way;
		}
	}
	return Best;
}

/** The cameras of the older level have only names. */
static FString CameraTopic(const FString& Name)
{
	return Name.Contains(TEXT("landing")) || Name.Contains(TEXT("leg")) ? TEXT("Landing") : Name.Contains(TEXT("dock")) ? TEXT("Docks") : Name.Contains(TEXT("ship")) ? TEXT("Ships") : TEXT("Station");
}

TArray<FPlayerShot> AMercatorGameMode::PlayerShots() const
{
	return {
		{TEXT("Station"), TEXT("a1-start"), FVector(0, 0, FStrategyCamera::Plane), 132000, 60, 52, TEXT("")},
		{TEXT("Station"), TEXT("a2-far"), FVector(0, 0, FStrategyCamera::Plane), 800000, 60, 60, TEXT("")},
		{TEXT("Docks"), TEXT("a3-dock"), FVector(0, 29200, FStrategyCamera::Plane), 30000, 60, 52, TEXT("")},
		{TEXT("Ships"), TEXT("a4-follow"), FVector::ZeroVector, 26000, 60, 52, TEXT("Trader 5")},
		{TEXT("Station"), TEXT("a5-top"), FVector(0, 0, FStrategyCamera::Plane), 140000, 60, 88, TEXT("")},
		{TEXT("Ships"), TEXT("a6-stopped"), FVector::ZeroVector, 26000, 120, 40, TEXT("Trader 5"), TEXT("Pause")},
	};
}

void AMercatorGameMode::Show(const FPlayerShot& Shot, AMercatorPawn& Pawn)
{
	Pawn.View.Set(Shot.Focus, Shot.Distance, Shot.Yaw, Shot.Pitch);
	Pawn.Followed = nullptr;
	for (TActorIterator<AMercatorShip> Ship(GetWorld()); Ship; ++Ship)
		if (!Shot.Follow.IsEmpty() && Ship->TraderName == Shot.Follow)
			Pawn.Follow(*Ship, FVector(0, 0, 1200));
	if (const APlayerController* Player = Cast<APlayerController>(Pawn.GetController()))
		if (AMercatorHUD* HUD = Cast<AMercatorHUD>(Player->GetHUD()))
			HUD->Open(false);
	// O+Tab are two keys
	TArray<FString> Press;
	Shot.Press.ParseIntoArray(Press, TEXT("+"));
	for (const FString& Key : Press)
	{
		// =reactor opens the encyclopedia there
		if (const APlayerController* Player = Cast<APlayerController>(Pawn.GetController()); Key.StartsWith(TEXT("=")) && Player)
		{
			if (AMercatorHUD* HUD = Cast<AMercatorHUD>(Player->GetHUD()))
				HUD->Read(Key.Mid(1));
			continue;
		}
		Pawn.PressKey(Key, true);
		Pawn.PressKey(Key, false);
	}
}

void AMercatorGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Next && (Wait -= FApp::GetDeltaTime()) <= 0)
	{
		auto Now = Next;
		Next = nullptr;
		(this->*Now)();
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
	Shots = PlayerShots();
	// -Only=y3+y8c takes only the pictures whose names start like this
	if (FString Only; FParse::Value(FCommandLine::Get(), TEXT("Only="), Only))
	{
		TArray<FString> Names;
		Only.ParseIntoArray(Names, TEXT("+"));
		auto Wanted = [&](const FString& Shot, const FString& Of) { return Names.ContainsByPredicate([&](const FString& Name) { return Shot.StartsWith(Name + TEXT("-")) || Shot == Name || Of == Name; }); };
		Shots.RemoveAll([&](const auto& Shot) { return !Wanted(Shot.Name, Shot.Topic); });
		Cameras.RemoveAll([&](const auto& Camera) { return !Wanted(Camera->Tags.Last().ToString(), CameraTopic(Camera->Tags.Last().ToString())); });
	}
	bClean = FParse::Param(FCommandLine::Get(), TEXT("Clean"));
	FParse::Value(FCommandLine::Get(), TEXT("Settle="), Settle);
	if (bClean)
		GAreScreenMessagesEnabled = false;
	// shaders and textures need a moment at the start
	After(6.0, &AMercatorGameMode::NextShot);
}

void AMercatorGameMode::NextShot()
{
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	const int32 All = Cameras.Num() + Shots.Num();
	if (++Current >= All || !Player)
	{
		UE_LOG(LogMercator, Display, TEXT("SHOTS finished: %d of %d"), Current, All);
		FPlatformMisc::RequestExit(false);
		return;
	}
	if (Cameras.IsValidIndex(Current))
	{
		Player->SetViewTarget(Cameras[Current]);
		// a tag like "Trader 4@0.35" shows this ship 0.35 seconds after it has touched the ground
		for (const FName& Tag : Cameras[Current]->Tags)
		{
			FString Who, When;
			if (Tag.ToString().Split(TEXT("@"), &Who, &When))
				for (TActorIterator<AMercatorShip> Ship(GetWorld()); Ship; ++Ship)
					if (Ship->TraderName == Who)
						Ship->FreezeAt(FCString::Atod(*When));
		}
	}
	else if (AMercatorPawn* Pawn = Cast<AMercatorPawn>(Player->GetPawn()))
	{
		Show(Shots[Current - Cameras.Num()], *Pawn);
		Player->SetViewTarget(Pawn);
	}
	if (AMercatorPawn* Pawn = Cast<AMercatorPawn>(Player->GetPawn()); Pawn && bClean && Current == 0)
	{
		Pawn->PressKey(TEXT("H"), true);
		Pawn->PressKey(TEXT("H"), false);
	}
	FirstFrame = GFrameCounter;
	FirstTime = FPlatformTime::Seconds();
	FirstGameTime = GetWorld()->GetTimeSeconds();
	After(Shots.IsValidIndex(Current - Cameras.Num()) ? Shots[Current - Cameras.Num()].Seconds * Settle : 4.0 * Settle, &AMercatorGameMode::TakeShot);
}

FString AMercatorGameMode::ShotName() const
{
	return Cameras.IsValidIndex(Current) ? Cameras[Current]->Tags.Last().ToString() : Shots[Current - Cameras.Num()].Name;
}

FString AMercatorGameMode::Topic() const { return Cameras.IsValidIndex(Current) ? CameraTopic(ShotName()) : Shots[Current - Cameras.Num()].Topic; }

void AMercatorGameMode::TakeShot()
{
	const FString Name = ShotName();
	UE_LOG(LogMercator, Display, TEXT("SHOT %s: %.0f frames per second, the game moved on by %.2f seconds"), *Name,
		(GFrameCounter - FirstFrame) / (FPlatformTime::Seconds() - FirstTime), GetWorld()->GetTimeSeconds() - FirstGameTime);
	FScreenshotRequest::RequestScreenshot(Folder / Topic() / Name + TEXT(".png"), true, false);
	After(1.0, &AMercatorGameMode::NextShot);
}
