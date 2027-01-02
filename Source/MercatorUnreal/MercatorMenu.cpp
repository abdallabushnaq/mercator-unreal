#include "MercatorGameMode.h"

#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Font.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "DynamicRHI.h"
#include "Misc/App.h"
#include "RenderTimer.h"
#include "Scalability.h"
#include "Styling/CoreStyle.h"
#include "Engine/TextureRenderTarget2D.h"
#include "MercatorShowcase.h"

/** The screen behind key O: all keys on a keyboard, the settings of the picture, and the encyclopedia of all components. */

static FString SettingsFile() { return FPaths::ProjectSavedDir() / TEXT("Video.txt"); }

/** Pictures, films and sounds always have the best picture, whatever the player has chosen. */
static bool IsRecorded()
{
	FString Folder;
	for (const TCHAR* Name : {TEXT("Shots="), TEXT("Film="), TEXT("Sounds="), TEXT("Noises=")})
		if (FParse::Value(FCommandLine::Get(), Name, Folder))
			return true;
	return false;
}

TArray<FKeyText> AMercatorHUD::Keys() const { return FKeyMap::Common(); }

void AMercatorHUD::UseScreen()
{
	UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr;
	FString Size;
	if (!Settings || GIsEditor || IsRecorded() || FParse::Param(FCommandLine::Get(), TEXT("ForceRes")) || FParse::Param(FCommandLine::Get(), TEXT("Windowed")) || FParse::Value(FCommandLine::Get(), TEXT("ResX="), Size))
		return;
	// without a frame and as large as the screen: changing to another program stays quick, and the sharpness does what a smaller resolution would
	Settings->SetFullscreenMode(Chosen.IsFull() ? EWindowMode::WindowedFullscreen : EWindowMode::Windowed);
	Settings->SetScreenResolution(Chosen.IsFull() ? Settings->GetDesktopResolution() : Chosen.Window);
	Settings->ApplyResolutionSettings(false);
}

FScreenChoice AMercatorHUD::ScreenNow() const
{
	const FViewport* V = GEngine && GEngine->GameViewport ? GEngine->GameViewport->Viewport : nullptr;
	if (!V || IsRecorded())
		return Chosen;
	FScreenChoice Now;
	if (V->GetWindowMode() == EWindowMode::Windowed)
		Now.Window = V->GetSizeXY();
	return Now;
}

void AMercatorHUD::MeasureCard()
{
	const UGameUserSettings* Settings = GEngine->GetGameUserSettings();
	const FIntPoint Size = Chosen.IsFull() && Settings ? Settings->GetDesktopResolution() : Chosen.Window;
	const double Began = FPlatformTime::Seconds();
	const double Card = Scalability::BenchmarkQualityLevels().GPUBenchmarkResults;
	Video.Take(FVideo::Suits(Card, Size));
	UE_LOG(LogTemp, Display, TEXT("CARD %.1f measured in %.1f s, for %d x %d: %s"), Card, FPlatformTime::Seconds() - Began, Size.X, Size.Y, FVideo::PresetNames()[Video.Preset()]);
}

void AMercatorHUD::SaveVideo() const
{
	if (!IsRecorded())
		FFileHelper::SaveStringToFile(Video.Text() + Chosen.Text(), *SettingsFile());
}

void AMercatorHUD::LoadVideo()
{
	Engine = Scalability::GetQualityLevels();
	FString Text;
	if (FFileHelper::LoadFileToString(Text, *SettingsFile(), FFileHelper::EHashOptions::None, FILEREAD_Silent))
		Chosen = FScreenChoice::Read(Text);
	// -Screen=full or -Screen=1600x900 only for this time
	if (FParse::Value(FCommandLine::Get(), TEXT("-Screen="), Text))
		Chosen = FScreenChoice::Read(TEXT("Screen=") + Text);
	UseScreen();
	Text.Empty();
	// -Video=Shadows=0+Light=1 is for measuring: it is not saved. -Video=auto chooses as at the first start
	if (FParse::Value(FCommandLine::Get(), TEXT("Video="), Text))
	{
		if (Text == TEXT("auto"))
			MeasureCard();
		else
			Video = FVideo::Read(Text.Replace(TEXT("+"), TEXT("\n")));
	}
	else if (!IsRecorded() && FFileHelper::LoadFileToString(Text, *SettingsFile(), FFileHelper::EHashOptions::None, FILEREAD_Silent))
		Video = FVideo::Read(Text);
	else if (!IsRecorded() && !GIsEditor)
	{
		// the first start on this computer
		MeasureCard();
		SaveVideo();
	}
	bAdvanced = Video.Preset() == INDEX_NONE;
	// also without any choice: the engine saves the levels of the last game, and a picture must not depend on them
	UseVideo();
}

void AMercatorHUD::UseVideo()
{
	// what they were before, also if the levels below change them
	for (const TCHAR* Name : {TEXT("r.VolumetricFog"), TEXT("r.Lumen.TranslucencyReflections.FrontLayer.Enable")})
		if (const IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(Name); V && !Owned.Contains(Name))
			Owned.Add(Name, V->GetString());
	Scalability::FQualityLevels Q = Engine;
	Q.SetFromSingleQualityLevel(3);
	auto Level = [&](FVideo::EWhat What) { return FVideo::All()[What].Levels[Video.Value[What]]; };
	Q.ResolutionQuality = Level(FVideo::Sharpness);
	Q.SetShadowQuality(Level(FVideo::Shadows));
	Q.SetGlobalIlluminationQuality(Level(FVideo::Light));
	Q.SetReflectionQuality(Level(FVideo::Mirrors));
	Q.SetEffectsQuality(Level(FVideo::Effects));
	Q.SetPostProcessQuality(Level(FVideo::Glow));
	Q.SetTextureQuality(Level(FVideo::Textures));
	Q.SetAntiAliasingQuality(Level(FVideo::Edges));
	Scalability::SetQualityLevels(Q, true);
	// for the engine low shadows are also no dust, but that one has a key of its own
	Own(TEXT("r.VolumetricFog"), 1);
	// what the levels of the engine do not reach in this game: its jets, lamps and glass are made here
	Own(TEXT("mercator.Lamps"), Level(FVideo::Lamps));
	Own(TEXT("mercator.Beams"), Level(FVideo::Effects) ? 10 : 0);
	Own(TEXT("mercator.Glow"), Level(FVideo::Glow) ? 1 : 0);
	Own(TEXT("r.Lumen.TranslucencyReflections.FrontLayer.Enable"), Level(FVideo::Mirrors) > 0);  // or glass mirrors only a blur
	// rays in both cases; what they hit gets its light from a coarse store, or it is calculated there, and only then one sees what it is
	Own(TEXT("r.Lumen.HardwareRayTracing.LightingMode"), Level(FVideo::Mirrors) == 3 ? 2 : 0);
	// the engine makes textures smaller only when the memory is full, and never in the editor. This works while it draws; the materials of stone and hull plates read it too
	static const float Coarser[] = {3.7f, 2.5f, 1.3f, -0.3f};
	Own(TEXT("r.ViewTextureMipBias.Offset"), Coarser[Level(FVideo::Textures)]);
}

void AMercatorHUD::LeaveVideo()
{
	for (const auto& [Name, Value] : Owned)
		if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(*Name))
			V->Set(*Value, ECVF_SetByCode);
	Owned.Empty();
	Scalability::SetQualityLevels(Engine, true);
}

void AMercatorHUD::Own(const TCHAR* Name, float Value)
{
	if (IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(Name))
	{
		if (!Owned.Contains(Name))
			Owned.Add(Name, V->GetString());
		V->Set(Value, ECVF_SetByCode);
	}
}

void AMercatorHUD::Open(bool bOpen)
{
	if (bOpen == bMenu || !PlayerOwner)
		return;
	bMenu = bOpen;
	Turn(Page);
}

void AMercatorHUD::Turn(int32 To)
{
	Page = To;
	bTurns = false;
	if (Showcase && !IsReading())
	{
		Showcase->Destroy();
		Showcase = nullptr;
	}
	HoldTime();
}

void AMercatorHUD::Read(const FString& Component)
{
	if (!PlayerOwner)
		return;
	if (!Book)
	{
		const double Began = FPlatformTime::Seconds();
		Book = MakeUnique<FEncyclopedia>(FEncyclopedia::Make(FCatalogue::Load(), FDesigns::Load()));
		UE_LOG(LogTemp, Display, TEXT("The encyclopedia is ready after %.0f ms"), (FPlatformTime::Seconds() - Began) * 1000);
	}
	const int32 Earlier = Shows;
	if (!Component.IsEmpty())
		Shows = Book->Catalogue.Find(*Component);
	else if (Shows == INDEX_NONE)
		Shows = Book->Chapters[0].Types[0];
	bMenu = true;
	Turn(2);
	if (!Showcase)
		Showcase = AMercatorShowcase::Make(GetWorld());
	else if (Shows == Earlier)
		return;
	Showcase->Show(*Book, Shows);
}

void AMercatorHUD::HoldTime()
{
	// for the settings time goes on, or the frames per second would be better than in the game
	const bool bHold = bMenu && Page != 1;
	if (bHold && !PlayerOwner->IsPaused())
		bStopped = PlayerOwner->SetPause(true);
	else if (!bHold && bStopped)
	{
		PlayerOwner->SetPause(false);
		bStopped = false;
	}
}

void AMercatorHUD::PostRender()
{
	Super::PostRender();
	// every five seconds one line for the log: how fast it is, and what limits. So one can see afterwards why a game was slow
	static double Told = 0;
	if (const double Now = FPlatformTime::Seconds(); !IsRecorded() && Now - Told > 5)
	{
		if (Told > 0)
			UE_LOG(LogTemp, Display, TEXT("SPEED %.0f frames per second. Milliseconds: game %.1f, drawing %.1f, graphics card %.1f. %s %.0f x %.0f%s. %s"), PerSecond, FPlatformTime::ToMilliseconds(GGameThreadTime), FPlatformTime::ToMilliseconds(GRenderThreadTime),
				FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()), ScreenNow().IsFull() ? TEXT("Full screen") : TEXT("Window"), Canvas ? Canvas->SizeX : 0.0, Canvas ? Canvas->SizeY : 0.0, FApp::HasFocus() ? TEXT("") : TEXT(", not in front"), *Video.Text().Replace(TEXT("\n"), TEXT(" ")));
		Told = Now;
	}
	// -Then=Shadows=3+Light=3 or -Then=best: changes the settings three seconds after the start, like a player who clicks; -Then=exit leaves the game
	static bool bThen = false;
	if (FString Text; !bThen && GetWorld()->GetRealTimeSeconds() > 3 && FParse::Value(FCommandLine::Get(), TEXT("Then="), Text))
	{
		bThen = true;
		if (Text == TEXT("exit"))
		{
			PlayerOwner->ConsoleCommand(TEXT("quit"));
			return;
		}
		const int32 P = FVideo::PresetNames().IndexOfByPredicate([&](const TCHAR* N) { return Text == N; });
		Video = FVideo::Read(Text.Replace(TEXT("+"), TEXT("\n")));
		if (P != INDEX_NONE)
			Video.Take(P);
		UseVideo();
	}
	if (!PlayerOwner || Film.bOn)
		return;
	if (PlayerOwner->WasInputKeyJustPressed(EKeys::O) || PlayerOwner->WasInputKeyJustPressed(EKeys::Escape))
	{
		// the encyclopedia has its own key, this one always shows keys or settings
		if (!bMenu && Page == 2)
			Page = 0;
		Open(!bMenu);
	}
	if (bMenu && PlayerOwner->WasInputKeyJustPressed(EKeys::Tab))
	{
		if (Page == 1)
			Read();
		else
			Turn(Page == 0 ? 1 : 0);
	}
	if (PlayerOwner->WasInputKeyJustPressed(EKeys::C))
	{
		if (IsReading())
			Open(false);
		else
			Read();
	}
	if (bMenu && Canvas)
		DrawMenu();
}

struct AMercatorHUD::FPen
{
	double Scale;
	TFunctionRef<FSlateFontInfo(const char*, double)> Font;
	TFunctionRef<double(const FString&, const FSlateFontInfo&)> Wide;
	TFunctionRef<void(const FString&, const FSlateFontInfo&, double, double, const FLinearColor&)> Write;
	FVector2D Mouse;
	bool bClick;
};

void AMercatorHUD::DrawBook(FPen& Pen, const FBox2D& Into)
{
	const double S = Pen.Scale;
	const FLinearColor Blue(0.08f, 0.65f, 1.0f), Orange(1.0f, 0.45f, 0.06f), White(0.9f, 0.93f, 0.96f), Dim(0.42f, 0.48f, 0.55f), Ink(0.005f, 0.01f, 0.02f);
	const FSlateFontInfo Small = Pen.Font("Regular", 10), Text = Pen.Font("Regular", 12), Bold = Pen.Font("Bold", 10), Name = Pen.Font("Bold", 20);
	int32 Wanted = Shows;
	if (PlayerOwner->WasInputKeyJustPressed(EKeys::Down))
		Wanted = Book->Beside(Shows, 1);
	if (PlayerOwner->WasInputKeyJustPressed(EKeys::Up))
		Wanted = Book->Beside(Shows, -1);

	// the list in two columns: what only stations have is as long as the rest of ships in parts
	const double Column = 196 * S, Line = 20.5 * S;
	double X = Into.Min.X, Y = Into.Min.Y;
	for (int32 C = 0; C < Book->Chapters.Num(); ++C)
	{
		if (C == 4)
		{
			X += Column + 6 * S;
			Y = Into.Min.Y;
		}
		Pen.Write(Book->Chapters[C].Title.ToUpper(), Bold, X + 6 * S, Y + 2 * S, Orange);
		Y += Line;
		for (const int32 T : Book->Chapters[C].Types)
		{
			const FBox2D Row(FVector2D(X, Y), FVector2D(X + Column, Y + Line));
			const bool bOver = Row.IsInside(Pen.Mouse) && !bTurns;
			if (T == Shows || bOver)
				DrawRect(T == Shows ? Blue : FLinearColor(0.07f, 0.1f, 0.14f), Row.Min.X, Row.Min.Y, Column, Line);
			// grey is what no ship and no station has yet
			Pen.Write(Book->Catalogue.Types[T].Name, Small, X + 6 * S, Y + 2 * S, T == Shows ? Ink : Book->Uses[T].IsEmpty() ? Dim : White);
			if (bOver && Pen.bClick)
				Wanted = T;
			Y += Line;
		}
		Y += 9 * S;
	}
	const double Left = Into.Min.X + 2 * Column + 24 * S, Side = Into.GetSize().Y, Right = Left + Side + 24 * S;

	// the thing itself
	const FBox2D Window(FVector2D(Left, Into.Min.Y), FVector2D(Left + Side, Into.Min.Y + Side));
	if (Showcase)
	{
		const bool bIn = Window.IsInside(Pen.Mouse);
		const bool bHeld = PlayerOwner->IsInputKeyDown(EKeys::LeftMouseButton) || PlayerOwner->IsInputKeyDown(EKeys::RightMouseButton);
		if (bIn && (Pen.bClick || PlayerOwner->WasInputKeyJustPressed(EKeys::RightMouseButton)))
			bTurns = true;
		else if (bTurns && bHeld && Pen.Mouse.X >= 0)
			Showcase->Table.Turn((Pen.Mouse.X - LastMouse.X) * 0.3 / S, (Pen.Mouse.Y - LastMouse.Y) * 0.3 / S);
		if (!bHeld)
			bTurns = false;
		if (bIn)
			Showcase->Table.Zoom((PlayerOwner->WasInputKeyJustPressed(EKeys::MouseScrollUp) ? 1 : 0) - (PlayerOwner->WasInputKeyJustPressed(EKeys::MouseScrollDown) ? 1 : 0));
		const int32 Points = FMath::Max(64, FMath::RoundToInt(Side));
		DrawTexture(Showcase->Picture(FIntPoint(Points)), Window.Min.X, Window.Min.Y, Side, Side, 0, 0, 1, 1, FLinearColor::White, BLEND_Opaque);
		Pen.Write(TEXT("drag to turn     wheel zooms     Up and Down go through the list     the person is 1.8 m tall"), Small, Window.Min.X + 10 * S, Window.Max.Y - 24 * S, Dim);
	}
	LastMouse = Pen.Mouse;

	// what there is to say about it
	const FComponentType& T = Book->Catalogue.Types[Shows];
	const double Width = Into.Max.X - Right;
	Y = Into.Min.Y - 4 * S;
	auto Lines = [&](const FString& Says, const FSlateFontInfo& F, double At, double High, const FLinearColor& Color)
	{
		TArray<FString> Words;
		Says.ParseIntoArray(Words, TEXT(" "));
		FString Row;
		for (const FString& W : Words)
		{
			if (!Row.IsEmpty() && Pen.Wide(Row + TEXT(" ") + W, F) > Into.Max.X - At)
			{
				Pen.Write(Row, F, At, Y, Color);
				Y += High;
				Row.Empty();
			}
			Row += (Row.IsEmpty() ? TEXT("") : TEXT(" ")) + W;
		}
		Pen.Write(Row, F, At, Y, Color);
		Y += High;
	};
	auto Title = [&](const FString& Says)
	{
		Y += 15 * S;
		Pen.Write(Says, Bold, Right, Y, Orange);
		DrawRect(Dim * 0.4f, Right, Y + 19 * S, Width, FMath::Max(1.0, S));
		Y += 25 * S;
	};
	Lines(T.Name, Name, Right, 31 * S, White);
	Y += 2 * S;
	Pen.Write(Book->Measures(Shows), Small, Right, Y, Dim);
	Y += 28 * S;
	Lines(T.About, Text, Right, 21 * S, White);
	auto Supply = [&](const TCHAR* Head, uint8 Set, bool bNeeds)
	{
		Title(Head);
		if (!Set)
			Lines(TEXT("nothing"), Small, Right, 19 * S, Dim);
		for (int32 L = 0; L < MercatorLines::Num; ++L)
			if (Set >> L & 1)
			{
				Pen.Write(MercatorLines::Names[L], Bold, Right, Y, Blue);
				TArray<int32> Others = bNeeds ? Book->Givers(L) : Book->Takers(L);
				Others.Remove(Shows);
				Lines(Others.IsEmpty() ? FString(bNeeds ? TEXT("nothing makes it yet") : TEXT("nothing needs it yet")) : (bNeeds ? TEXT("from ") : TEXT("for ")) + Book->Names(Others, 6), Small, Right + 68 * S, 19 * S, White);
			}
	};
	Supply(TEXT("NEEDS"), T.Needs, true);
	Supply(TEXT("PROVIDES"), T.Gives, false);
	if (T.Leads)
	{
		Title(TEXT("PASSES ON"));
		Lines(MercatorLines::List(T.Leads), Small, Right, 19 * S, White);
	}
	Title(TEXT("USED IN"));
	if (Book->Uses[Shows].IsEmpty())
		Lines(TEXT("No ship and no station has one yet."), Small, Right, 19 * S, Dim);
	else
		for (const bool bStation : {false, true})
		{
			double At = Y;
			const double X0 = Right + (bStation ? Width / 2 : 0);
			for (const FEncyclopedia::FUse& U : Book->Uses[Shows])
				if (U.bStation == bStation)
				{
					const FString Number = FString::FromInt(U.Count);
					Pen.Write(Number, Bold, X0 + 34 * S - Pen.Wide(Number, Bold), At, Blue);
					Pen.Write(U.Name, Small, X0 + 44 * S, At, White);
					At += 19 * S;
				}
		}
	if (Wanted != Shows)
		Read(Book->Catalogue.Types[Wanted].Id);
}

void AMercatorHUD::DrawMenu()
{
	// as large as it can be, but never larger than the texts of the rest
	const double Scale = FMath::Min(FMath::Max(0.8, Canvas->ClipY / 1080.0), Canvas->ClipX / 1640.0);
	auto Font = [&](const char* Weight, double Size) { return FCoreStyle::GetDefaultFontStyle(Weight, FMath::Max(7, FMath::RoundToInt(Size * Scale))); };
	const FSlateFontInfo Tiny = Font("Regular", 9), Small = Font("Regular", 11), Bold = Font("Bold", 11), Large = Font("Bold", 17);
	const TSharedRef<FSlateFontMeasure> Measure = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	auto Wide = [&](const FString& Text, const FSlateFontInfo& F) { return double(Measure->Measure(Text, F).X); };
	const FLinearColor Back(0.01f, 0.015f, 0.025f, 0.9f), Blue(0.08f, 0.65f, 1.0f), White(0.9f, 0.93f, 0.96f), Dim(0.42f, 0.48f, 0.55f), Key(0.05f, 0.075f, 0.11f, 0.95f), Ink(0.005f, 0.01f, 0.02f);
	auto Write = [&](const FString& Text, const FSlateFontInfo& F, double X, double Y, const FLinearColor& Color)
	{
		FCanvasTextItem Item(FVector2D(X, Y), FText::FromString(Text), Letters, Color);
		Item.SlateFontInfo = F;
		Canvas->DrawItem(Item);
	};
	auto Fill = [&](const FBox2D& B, const FLinearColor& Color) { DrawRect(Color, B.Min.X, B.Min.Y, B.GetSize().X, B.GetSize().Y); };
	FVector2D Mouse(-1, -1);
	if (!PlayerOwner->GetMousePosition(Mouse.X, Mouse.Y))
		Mouse = FVector2D(-1, -1);
	const bool bClick = PlayerOwner->WasInputKeyJustPressed(EKeys::LeftMouseButton);
	auto Box = [](double X, double Y, double W, double H) { return FBox2D(FVector2D(X, Y), FVector2D(X + W, Y + H)); };
	// true when it is clicked
	auto Button = [&](const FBox2D& B, const FString& Text, const FSlateFontInfo& F, bool bOn)
	{
		const bool bOver = B.IsInside(Mouse);
		Fill(B, bOn ? Blue : bOver ? Dim : Key);
		Write(Text, F, B.GetCenter().X - Wide(Text, F) / 2, B.GetCenter().Y - Measure->Measure(Text, F).Y / 2, bOn ? Ink : White);
		return bOver && bClick;
	};

	const double Pad = 18 * Scale, Head = 62 * Scale, Unit = 84 * Scale, Row = 54 * Scale;
	const TArray<FVideo::FItem>& Items = FVideo::All();
	// the keyboard is in the middle. The settings are at the left edge, so one sees what they change
	const FVector2D Size = Page == 2 ? FVector2D(1590 * Scale, Head + 768 * Scale) : Page == 0 ? FVector2D(FKeyMap::Wide * Unit + 2 * Pad, Head + FKeyMap::High * Unit + 92 * Scale) : FVector2D(690 * Scale, Head + ((bAdvanced ? Items.Num() + 1 : 1) + (GIsEditor ? 0 : 1)) * Row + 196 * Scale);
	const double Top = (2 * FStatusBar::Edge + FStatusBar::Height) * FMath::Max(0.8, Canvas->ClipY / 1080.0);
	const FVector2D At = Page != 1 ? FVector2D((Canvas->ClipX - Size.X) / 2, FMath::Max(Top, (Canvas->ClipY - Size.Y) / 2)) : FVector2D(FStatusBar::Edge * Scale, Top);
	MenuBox = FBox2D(At, At + Size);
	Fill(MenuBox, Back);
	Fill(Box(At.X, At.Y + Size.Y - 2 * Scale, Size.X, 2 * Scale), Blue * 0.6f);
	double X = At.X + Pad;
	for (int32 P = 0; P < 3; ++P)
	{
		const FString Title = P == 0 ? TEXT("KEYS") : P == 1 ? TEXT("PICTURE") : TEXT("COMPONENTS");
		const double W = Wide(Title, Bold) + 30 * Scale;
		if (Button(Box(X, At.Y + 16 * Scale, W, 28 * Scale), Title, Bold, Page == P))
		{
			if (P == 2)
				Read();
			else
				Turn(P);
		}
		X += W + 6 * Scale;
	}
	const FString Close = Page == 2 ? TEXT("C  back to the game") : TEXT("O  back to the game"), Time = bStopped ? TEXT("Time stands still") : TEXT("");
	const double CloseWide = Wide(Close, Small) + 24 * Scale;
	Write(Time, Small, X + 12 * Scale, At.Y + 21 * Scale, Dim);
	if (Button(Box(At.X + Size.X - Pad - CloseWide, At.Y + 16 * Scale, CloseWide, 28 * Scale), Close, Small, false))
	{
		Open(false);
		return;
	}
	// in the editor its own Stop does that
	if (const FString Exit = TEXT("Exit the game"); !GIsEditor)
		if (const double W = Wide(Exit, Small) + 24 * Scale; Button(Box(At.X + Size.X - Pad - CloseWide - 6 * Scale - W, At.Y + 16 * Scale, W, 28 * Scale), Exit, Small, false))
		{
			PlayerOwner->ConsoleCommand(TEXT("quit"));
			return;
		}
	const FVector2D From = At + FVector2D(Pad, Head);
	if (Page == 2 && Book)
	{
		FPen Pen{Scale, Font, Wide, Write, Mouse, bClick};
		DrawBook(Pen, FBox2D(From, At + Size - FVector2D(Pad, 16 * Scale)));
		return;
	}

	if (Page == 0)
	{
		const FLinearColor Kinds[] = {FLinearColor(0.02f, 0.16f, 0.30f), FLinearColor(0.30f, 0.16f, 0.01f), FLinearColor(0.03f, 0.20f, 0.09f), FLinearColor(0.17f, 0.07f, 0.28f), FLinearColor(0.28f, 0.04f, 0.10f)};
		static_assert(UE_ARRAY_COUNT(Kinds) == int32(EKeyKind::Num));
		const TArray<FKeyText> All = Keys();
		const double Gap = 2 * Scale;
		for (const FKeyMap::FPlace& P : FKeyMap::Places())
		{
			const FBox2D B(From + P.Box.Min * Unit + FVector2D(Gap), From + P.Box.Max * Unit - FVector2D(Gap));
			const FKeyText* T = All.FindByPredicate([&](const FKeyText& K) { return K.Key == P.Key; });
			if (!T)
			{
				// without a letter: on a keyboard of another country it may be another one
				Fill(B, FLinearColor(0.02f, 0.028f, 0.042f));
				continue;
			}
			if (PlayerOwner->IsInputKeyDown(FKey(*P.Key)))
				Fill(B.ExpandBy(Gap), White);
			Fill(B, Kinds[int32(T->Kind)]);
			Write(P.Label, Bold, B.Min.X + 7 * Scale, B.Min.Y + 5 * Scale, White);
			// the words below each other, from the bottom
			TArray<FString> Words, Lines;
			T->Says.ParseIntoArray(Words, TEXT(" "));
			for (const FString& W : Words)
				if (!Lines.IsEmpty() && Wide(Lines.Last() + TEXT(" ") + W, Tiny) < B.GetSize().X - 12 * Scale)
					Lines.Last() += TEXT(" ") + W;
				else
					Lines.Add(W);
			const double High = Measure->GetMaxCharacterHeight(Tiny) * 0.95;
			for (int32 I = 0; I < Lines.Num(); ++I)
				Write(Lines[I], Tiny, B.Min.X + 7 * Scale, B.Max.Y - 5 * Scale - (Lines.Num() - I) * High, FLinearColor(0.75f, 0.8f, 0.86f));
		}
		double Y = From.Y + FKeyMap::High * Unit + 14 * Scale;
		X = From.X;
		for (int32 K = 0; K < int32(EKeyKind::Num); ++K)
		{
			if (!All.ContainsByPredicate([&](const FKeyText& T) { return int32(T.Kind) == K; }))
				continue;
			Fill(Box(X, Y + 2 * Scale, 14 * Scale, 14 * Scale), Kinds[K]);
			Write(FKeyMap::Kind(EKeyKind(K)), Small, X + 21 * Scale, Y, White);
			X += Wide(FKeyMap::Kind(EKeyKind(K)), Small) + 48 * Scale;
		}
		Y += 32 * Scale;
		X = From.X;
		Write(TEXT("MOUSE"), Bold, X, Y, Dim);
		X += Wide(TEXT("MOUSE"), Bold) + 24 * Scale;
		for (const FKeyText& M : FKeyMap::Mouse())
		{
			Write(M.Key, Bold, X, Y, White);
			X += Wide(M.Key, Bold) + 8 * Scale;
			Write(M.Says, Small, X, Y, Dim);
			X += Wide(M.Says, Small) + 30 * Scale;
		}
		return;
	}

	// a row: its name, what it means, and its choices. Gives the one that is clicked
	auto Choose = [&](double Y, const FString& Name, const FString& Says, TConstArrayView<const TCHAR*> Options, int32 Now)
	{
		Write(Name, Bold, From.X, Y + 6 * Scale, White);
		Write(Says, Tiny, From.X, Y + 27 * Scale, Dim);
		const double W = 82 * Scale, Gap = 4 * Scale;
		int32 Clicked = INDEX_NONE;
		for (int32 I = 0; I < Options.Num(); ++I)
			if (Button(Box(At.X + Size.X - Pad - (Options.Num() - I) * (W + Gap) + Gap, Y + 10 * Scale, W, 26 * Scale), Options[I], Small, I == Now))
				Clicked = I;
		return Clicked;
	};
	FVideo Wanted = Video;
	double Y = From.Y;
	if (!GIsEditor)
	{
		const UGameUserSettings* Settings = GEngine->GetGameUserSettings();
		TArray<FIntPoint> Sizes = FScreenChoice::Windows(IsRecorded() || !Settings ? FIntPoint(2560, 1440) : Settings->GetDesktopResolution());
		Sizes.Insert(FIntPoint::ZeroValue, 0);
		TArray<FString> Names;
		for (const FIntPoint& S : Sizes)
			Names.Add(S.X ? FScreenChoice::Name(S) : FString(TEXT("full screen")));
		TArray<const TCHAR*> Options;
		for (const FString& N : Names)
			Options.Add(*N);
		if (const int32 O = Choose(Y, TEXT("Window"), TEXT("the next start is the same"), Options, Sizes.IndexOfByKey(ScreenNow().Window)); O != INDEX_NONE)
		{
			Chosen.Window = Sizes[O];
			UseScreen();
			SaveVideo();
		}
		Y += Row;
	}
	if (const int32 P = Choose(Y, TEXT("All together"), Video.Preset() == INDEX_NONE ? TEXT("your own choice") : TEXT("from fast to best"), FVideo::PresetNames(), Video.Preset()); P != INDEX_NONE)
		Wanted.Take(P);
	Y += Row;
	if (bAdvanced)
	{
		Fill(Box(From.X, Y - 3 * Scale, Size.X - 2 * Pad, Scale), Dim * 0.5f);
		for (int32 I = 0; I < Items.Num(); ++I, Y += Row)
			if (const int32 O = Choose(Y, Items[I].Name, Items[I].Says, Items[I].Options, Video.Value[I]); O != INDEX_NONE)
				Wanted.Value[I] = O;
	}
	const FString More = bAdvanced ? TEXT("simple") : TEXT("advanced: every setting alone");
	if (Button(Box(From.X, Y + 8 * Scale, Wide(More, Small) + 24 * Scale, 26 * Scale), More, Small, false))
		bAdvanced = !bAdvanced;
	Y += 48 * Scale;
	// what limits this computer. Smoothed, or nobody can read it
	const double Card = FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()), Processor = FPlatformTime::ToMilliseconds(FMath::Max(GGameThreadTime, GRenderThreadTime));
	CardTime = CardTime > 0 ? FMath::Lerp(CardTime, Card, 0.03) : Card;
	ProcessorTime = ProcessorTime > 0 ? FMath::Lerp(ProcessorTime, Processor, 0.03) : Processor;
	const bool bCard = CardTime > ProcessorTime;
	const FSlateFontInfo Huge = Font("Bold", 34);
	static const FLinearColor Grades[] = {FLinearColor(0.9f, 0.03f, 0.02f), FLinearColor(1.0f, 0.35f, 0.02f), FLinearColor(0.05f, 0.7f, 0.12f)};
	const FString Number = FString::FromInt(FMath::RoundToInt(PerSecond));
	Write(Number, Huge, From.X, Y - 6 * Scale, Grades[FVideo::Grade(PerSecond)]);
	Write(TEXT("frames per second"), Small, From.X + Wide(Number, Huge) + 12 * Scale, Y + 20 * Scale, White);
	Y += 58 * Scale;
	X = From.X;
	for (const auto& [Text, bLimits] : {TPair<FString, bool>(FString::Printf(TEXT("graphics card %.1f ms"), CardTime), bCard), TPair<FString, bool>(FString::Printf(TEXT("processor %.1f ms"), ProcessorTime), !bCard)})
	{
		Write(Text, Bold, X, Y, bLimits ? FLinearColor(1.0f, 0.45f, 0.06f) : White);
		X += Wide(Text, Bold) + 24 * Scale;
	}
	Write(bWaits ? TEXT("VSync is on and holds the picture back: key V.") : TEXT("The orange one limits this computer."), Tiny, From.X, Y + 22 * Scale, Dim);
	Write(TEXT("More to switch is in the bar at the top: VSync, dust, stars of light."), Tiny, From.X, Y + 40 * Scale, Dim);
	if (!(Wanted == Video))
	{
		Video = Wanted;
		UseVideo();
		SaveVideo();
	}
}
