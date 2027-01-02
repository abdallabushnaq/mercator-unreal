#include "MercatorEars.h"
#include "Async/Async.h"
#include "AudioMixerBlueprintLibrary.h"
#include "Components/AudioComponent.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "MercatorYard.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Sound/SoundBase.h"

DEFINE_LOG_CATEGORY_STATIC(LogMercatorEars, Log, All);

static TAutoConsoleVariable<float> CVarVolume(TEXT("mercator.Volume"), 1.0f, TEXT("How loud the sounds in a ship are, 1 is normal"));

static TAutoConsoleVariable<float> CVarMusic(TEXT("mercator.Music"), 1.0f, TEXT("How loud the music in a ship is, 1 is normal, 0 is off"));
static TAutoConsoleVariable<float> CVarTalk(TEXT("mercator.Talk"), 1.0f, TEXT("How loud the voices on the radio are, 1 is normal, 0 is off"));
static TAutoConsoleVariable<float> CVarRadio(TEXT("mercator.Radio"), 1.0f, TEXT("How much the voices sound like a small radio: 0 clean, 1 as designed, 2 very much"));
static TAutoConsoleVariable<float> CVarBass(TEXT("mercator.Bass"), 1.5f, TEXT("How much bass the hull adds to its groaning, 0 is none"));
static TAutoConsoleVariable<float> CVarRoom(TEXT("mercator.Room"), 1.0f, TEXT("How much hall and echo the inside of the ship has: 0 none, 1 as designed"));
static TAutoConsoleVariable<int32> CVarCreak(TEXT("mercator.Groan"), 1, TEXT("How the hull groans: 0 not at all, 1 mostly half bending and half singing and one of four times only singing, 2 never only singing, 3 always only singing"));

/** A moment of a voyage that is recorded: the stage, seconds into it, how long, and whether something hits the ship. */
struct FMoment
{
	const TCHAR* Name;
	EStage Stage;
	double After, Seconds;
	bool bHit = false;
};
static const FMoment Moments[] = {
	{TEXT("1-docked"), EStage::Trading, 9, 20}, {TEXT("2-unloading-and-loading"), EStage::Trading, 4, 60}, {TEXT("3-undocking"), EStage::Held, 4, 45},
	{TEXT("3b-curve-on-the-way-out"), EStage::Leaving, 2, 30}, {TEXT("4-drive-starts"), EStage::Burning, 0, 20}, {TEXT("5-braking"), EStage::Braking, 60, 6}, {TEXT("6-arriving"), EStage::Arriving, 20, 12}, {TEXT("7-docking"), EStage::Grabbing, 0, 45},
	{TEXT("8-radio-arriving"), EStage::Braking, 0, 70}, {TEXT("9-radio-into-the-lane"), EStage::Arriving, 0, 40}, {TEXT("10-radio-leaving"), EStage::Waiting, 0, 45}};

AMercatorEars::AMercatorEars()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;  // the ships have moved already
	Voice = CreateDefaultSubobject<UAudioComponent>("Voice");
	RootComponent = Voice;
	Voice->bAutoActivate = false;
	Voice->bAllowSpatialization = false;  // one hears it inside the ship, not from where the camera is
}

void AMercatorEars::BeginPlay()
{
	Super::BeginPlay();
	for (TActorIterator<AMercatorYard> It(GetWorld()); It; ++It)
		Yard = *It;
	USoundBase* Look = LoadObject<USoundBase>(nullptr, TEXT("/Game/Sounds/MS_Ship"));
	if (!ensureMsgf(Look, TEXT("no MS_Ship, run Tools/build.sh sounds")) || !Yard)
	{
		SetActorTickEnabled(false);
		return;
	}
	Voice->SetSound(Look);
	Radio = FRadio::Load();
	bNoises = FParse::Value(FCommandLine::Get(), TEXT("Noises="), Folder);
	if (bNoises || FParse::Value(FCommandLine::Get(), TEXT("Sounds="), Folder))
	{
		FApp::SetUseFixedTimeStep(true);
		FApp::SetFixedDeltaTime(1.0 / 30);  // the silent device of the engine always makes so much sound for a frame
		Left = 1;
	}
}

void AMercatorEars::Hit(const AMercatorBlocks* What, double Speed)
{
	if (Ship != INDEX_NONE && Yard && Yard->ShipOf(What) == Ship)
		Sound.Hit(Speed);
}

void AMercatorEars::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bNoises)
	{
		RecordNoise(DeltaSeconds);
		return;
	}
	if (!Folder.IsEmpty())
		Record(DeltaSeconds);
	if (const APlayerController* Player = GetWorld()->GetFirstPlayerController(); Player && Player->WasInputKeyJustPressed(EKeys::M))
		bOn = !bOn;
	if (const APlayerController* Player = GetWorld()->GetFirstPlayerController(); Player && Player->WasInputKeyJustPressed(EKeys::R))
	{
		const float Now = CVarRoom.GetValueOnGameThread();
		CVarRoom->Set(Now <= 0 ? 1.0f : Now < 1.5f ? 2.0f : 0.0f, ECVF_SetByConsole);
	}
	// time may run 20 times faster, but a sound fades as always
	const double Seconds = DeltaSeconds / FMath::Max(0.01, GetActorTimeDilation());
	Clock += Seconds;
	const int32 Wanted = bOn ? Yard->ShipOf(Yard->Chosen.Get()) : INDEX_NONE;
	const bool bHeard = Wanted != INDEX_NONE && Wanted == Ship && !Yard->Traffic.Ships[Ship].IsAway() && GetActorTimeDilation() < 1.5;  // in fast time it would only be a mess
	bHears = bHeard;
	Volume = FMath::FInterpConstantTo(Volume, bHeard ? 1.0 : 0.0, Seconds, 2.5);
	if (Ship != Wanted && Volume <= 0)
	{
		Ship = Wanted;
		Sound.Forget();
		if (Ship != INDEX_NONE)
		{
			const FAssembly& A = Yard->Traffic.Ships[Ship].Assembly;
			const int32 Bridge = Yard->Catalogue.Find(TEXT("bridge"));
			Crew = FVector::ZeroVector;
			Spin = Yard->Traffic.Ships[Ship].Flight.Spin;
			double Tail = 0;
			for (const FPart& P : A.Parts)
				Tail = FMath::Max(Tail, FMath::Abs(P.At.X) * MercatorGrid::Metres);
			HalfShip = Tail / 2;
			for (const FPart& P : A.Parts)
				if (P.Type == Bridge)
					Crew = (FVector(P.At) + FVector(P.Size) / 2) * MercatorGrid::Metres;
		}
	}
	if (Ship == INDEX_NONE || (Volume <= 0 && !bHeard))
	{
		if (Voice->IsPlaying())
			Voice->Stop();
		return;
	}
	if (!Voice->IsPlaying())
	{
		Voice->Play();
		Tuned = nullptr;
		Said = INDEX_NONE;
		Playing = 0;
	}
	PlayMusic(Seconds);
	const FVoyage& V = Yard->Traffic.Ships[Ship];
	PlayTalk(V);
	double Near = 1;
	if (const APlayerController* Player = GetWorld()->GetFirstPlayerController(); Player && Folder.IsEmpty())
		if (const AMercatorPawn* Pawn = Cast<AMercatorPawn>(Player->GetPawn()))
			Near = FShipSound::Zoomed(FShipSound::Away(Pawn->View.Eye() / 100, V.Flight, V.Body, HalfShip * 2), FStrategyCamera::Map / 100);
	Sound.Watch(Yard->Traffic.Tugs, Ship, [&](int32 Hold)
	{
		const FPart& P = V.Assembly.Parts[V.Holds[Hold]];
		return FVector::Dist((FVector(P.At) + FVector(P.Size) / 2) * MercatorGrid::Metres, Crew);
	});
	Sound.Dock(V, Crew, Seconds);
	// several steps of the traffic may have gone by, or none
	Sound.Listen(V.Body, V.Flight.Power, V.Reactor, Crew, Seconds, FShipSound::Load(V.Flight, Spin, HalfShip, DeltaSeconds));
	Spin = V.Flight.Spin;
	auto Set = [&](const TCHAR* Name, double Value) { Voice->SetFloatParameter(Name, float(Value)); };
	Set(TEXT("Volume"), FMath::SmoothStep(0.0, 1.0, Volume) * CVarVolume.GetValueOnGameThread() * Near);
	Set(TEXT("Bass"), CVarBass.GetValueOnGameThread());
	Set(TEXT("Music"), CVarMusic.GetValueOnGameThread() * (V.Talk.IsQuiet() ? FRadio::Level(V.Stage) : 0));  // the crew turns it off to talk
	Set(TEXT("Talk"), CVarTalk.GetValueOnGameThread());
	Set(TEXT("Room"), CVarRoom.GetValueOnGameThread());
	Set(TEXT("Reactor"), FMath::Sqrt(Sound.Reactor));  // heard when it idles, and not too loud at full power
	Set(TEXT("Drive"), Sound.Drive);
	Set(TEXT("Hiss"), Sound.Lifted());
	Set(TEXT("Air"), Sound.Vents());
	Set(TEXT("Heavy"), (V.Body.Mass - 900) / 6000);
	Set(TEXT("HissTone"), FMath::Lerp(220.0, 900.0, Sound.Bright));
	auto Once = [&](const TCHAR* Name, const TCHAR* Force, double Value)
	{
		if (Value <= 0)
			return;
		Set(Force, Value);
		Voice->SetTriggerParameter(Name);
	};
	Once(TEXT("Click"), TEXT("ClickForce"), Sound.Click);
	if (Sound.Creak > 0)
	{
		const int32 Kind = CVarCreak.GetValueOnGameThread();
		const bool bSings = Kind == 3 || (Kind == 1 && FMath::FRand() < 0.25f);
		Set(TEXT("Press"), bSings ? FMath::FRandRange(0.0, 0.2) : FMath::FRandRange(0.4, 0.62));
	}
	Once(TEXT("Creak"), TEXT("CreakForce"), CVarCreak.GetValueOnGameThread() > 0 ? Sound.Creak : 0);
	static const TCHAR* const Blows[] = {TEXT("Tug"), TEXT("Box"), TEXT("Claws"), TEXT("Latch")};
	for (int32 I = 0; I < FShipSound::Kinds; ++I)
		Once(Blows[I], *(FString(Blows[I]) + TEXT("Force")), Sound.Blows[I]);
	if (!Folder.IsEmpty() && Scene >= 0)
	{
		auto Tell = [&](const TCHAR* What, double Value)
		{
			if (Value > 0)
				UE_LOG(LogMercatorEars, Display, TEXT("HEARD %s at %.1f s: %s %.2f"), Moments[Scene].Name, Moments[Scene].Seconds - Left, What, Value);
		};
		for (int32 I = 0; I < FShipSound::Kinds; ++I)
			Tell(Blows[I], Sound.Blows[I]);
		Tell(TEXT("groan"), Sound.Creak);
		Tell(TEXT("bang"), Sound.Bang);
	}
	Once(TEXT("Bang"), TEXT("BangForce"), Sound.Bang);
}

FString AMercatorEars::Song() const
{
	if (!bHears || CVarMusic.GetValueOnGameThread() <= 0)
		return FString();
	const FRadio::FNow Now = Radio.Now(Ship, Clock);
	if (!Now.Track || Now.From > Now.Track->Seconds)
		return FString();
	const FRadio::FAlbum* Album = Radio.Albums.FindByPredicate([&](const FRadio::FAlbum& A) { return Now.Track >= A.Tracks.GetData() && Now.Track < A.Tracks.GetData() + A.Tracks.Num(); });
	return FString::Printf(TEXT("%s    %s    %s / %s"), *Now.Track->Title, Album ? *Album->Name : TEXT(""), *FStatusBar::Minutes(Now.From), *FStatusBar::Minutes(Now.Track->Seconds));
}

void AMercatorEars::PlayMusic(double Seconds)
{
	Playing += Seconds;
	const FRadio::FNow Now = Radio.Now(Ship, Clock);
	if (!Now.Track || Now.Track == Tuned || Now.From > Now.Track->Seconds || Playing < 0.2)
		return;
	if (Loading != Now.Track)
	{
		if (Unpacked.IsValid() && !Unpacked.IsReady())
			return;  // one after the other
		Loading = Now.Track;
		Unpacked = Async(EAsyncExecution::ThreadPool, [File = Now.Track->File] { return FMusic::Load(File); });
	}
	// a recording runs faster than a watch
	if (!Unpacked.IsReady() && Folder.IsEmpty())
		return;
	const TSharedPtr<const FMusic, ESPMode::ThreadSafe> Music = Unpacked.Get();
	UE_CLOG(!Music, LogMercatorEars, Warning, TEXT("cannot play %s. Has git lfs loaded it?"), *Now.Track->File);
	UE_CLOG(Music.IsValid(), LogMercatorEars, Display, TEXT("MUSIC in %s: %s, from %.0f s"), *Yard->Traffic.Ships[Ship].Name, *Now.Track->Title, Now.From);
	FLoudspeaker::Give(Music);
	Voice->SetFloatParameter(TEXT("MusicFrom"), float(Now.From));
	Voice->SetTriggerParameter(TEXT("Tune"));
	Tuned = Now.Track;
}

void AMercatorEars::PlayTalk(const FVoyage& V)
{
	if (!V.Talk.bSpeaks || V.Talk.Number == Said || Playing < 0.2)
		return;
	Said = V.Talk.Number;
	// a sentence is short, so it is unpacked at once
	TSharedPtr<const FMusic, ESPMode::ThreadSafe> Words = FMusic::Join(V.Talk.Pieces);
	if (Words)
	{
		const TSharedRef<FMusic, ESPMode::ThreadSafe> Heard = MakeShared<FMusic, ESPMode::ThreadSafe>(*Words);
		Heard->ThroughRadio(CVarRadio.GetValueOnGameThread(), FTalkBook::Get().Calls[int32(V.Talk.Call)].Who != ESpeaker::Ship);
		Words = Heard;
	}
	UE_CLOG(!V.Talk.Pieces.IsEmpty() && !Words, LogMercatorEars, Warning, TEXT("cannot play %s and the rest of it. Has git lfs loaded it?"), *V.Talk.Pieces[0].File);
	UE_LOG(LogMercatorEars, Display, TEXT("RADIO %s from %.1f s: %s"), Words ? TEXT("spoken") : TEXT("only written"), V.Talk.Gone, *Yard->Traffic.Words(V));
	FLoudspeaker::Give(Words, 1);
	Voice->SetFloatParameter(TEXT("TalkFrom"), float(V.Talk.Gone));
	Voice->SetTriggerParameter(TEXT("Speak"));
}

void AMercatorEars::Finish()
{
	UE_LOG(LogMercatorEars, Display, TEXT("SOUNDS finished"));
	Folder.Empty();
	SetActorTickEnabled(false);
	// the files are written beside the game
	FTimerHandle Later;
	GetWorldTimerManager().SetTimer(Later, [] { FPlatformMisc::RequestExit(false); }, 2.0f, false);
}

/** One noise alone: an input that goes up, stays and goes down again, or something that happens every two or four seconds, each time with another force. */
struct FNoise
{
	const TCHAR* Name;
	double Seconds;
	/** Goes on all the time, with this value at most, and how clear it is. */
	const TCHAR* Level = nullptr;
	double Most = 0, Tone = 0;
	/** Happens, with the input of its force. */
	const TCHAR* Trigger = nullptr;
	const TCHAR* Force = nullptr;
	double Every = 0;
	TArray<double> Forces;
	/** How heavy the ship is that groans. */
	double Heavy = 0;
	/** How hard the metal presses: 0 it sings, 1 it bends. And how loud the vents are beside it. */
	double Press = 0;
	double Vents = 0;
};

/** Seconds of silence before and after every noise, so that one can judge it better. */
static constexpr double Silence = 1.5;

static const TArray<FNoise>& Noises()
{
	static const TArray<FNoise> All = {
		{TEXT("01-vents"), 8, TEXT("Air"), 1}, {TEXT("02-reactor-and-pumps"), 10, TEXT("Reactor"), 1}, {TEXT("03-main-drive"), 14, TEXT("Drive"), 0.5},
		{TEXT("03b-main-drive-with-vents"), 14, TEXT("Drive"), 0.5, 0, nullptr, nullptr, 0, {}, 0, 0, 0.25},
		{TEXT("04-thruster-near"), 8, TEXT("Hiss"), 0.6, 0.8}, {TEXT("05-thruster-far"), 8, TEXT("Hiss"), 0.6, 0.05},
		{TEXT("05b-thruster-far-with-vents"), 8, TEXT("Hiss"), 0.6, 0.05, nullptr, nullptr, 0, {}, 0, 0, 0.8},
		{TEXT("06-valve"), 8, nullptr, 0, 0, TEXT("Click"), TEXT("ClickForce"), 2, {0.9, 0.5, 0.2}},
		{TEXT("07b-groan-light-ship"), 24, nullptr, 0, 0, TEXT("Creak"), TEXT("CreakForce"), 8, {0.5, 0.75, 1}, 0, 0.5},
		{TEXT("07b-groan-heavy-ship"), 24, nullptr, 0, 0, TEXT("Creak"), TEXT("CreakForce"), 8, {0.5, 0.75, 1}, 0.9, 0.5},
		{TEXT("07c-sings-light-ship"), 24, nullptr, 0, 0, TEXT("Creak"), TEXT("CreakForce"), 8, {0.5, 0.75, 1}, 0, 0},
		{TEXT("07c-sings-heavy-ship"), 24, nullptr, 0, 0, TEXT("Creak"), TEXT("CreakForce"), 8, {0.5, 0.75, 1}, 0.9, 0},
		{TEXT("08-tug-sits-down-on-container"), 9, nullptr, 0, 0, TEXT("Tug"), TEXT("TugForce"), 3, {0.4, 0.3, 0.2}},
		{TEXT("09-container-leaves-and-arrives"), 24, nullptr, 0, 0, TEXT("Box"), TEXT("BoxForce"), 3, {0.5, 0.5, 0.5, 0.5, 0.5, 0.5, 0.5, 0.5}},
		{TEXT("10-claws-of-the-arm"), 18, nullptr, 0, 0, TEXT("Claws"), TEXT("ClawsForce"), 3, {0.6, 0.6, 0.6, 0.6, 0.6, 0.6}},
		{TEXT("12-latches-of-the-port"), 4, nullptr, 0, 0, TEXT("Latch"), TEXT("LatchForce"), 0.8, {0.95, 0.5, 0.6}},
		{TEXT("14-thud-of-a-hit"), 17, nullptr, 0, 0, TEXT("Bang"), TEXT("BangForce"), 4, {0.5, 0.7, 0.85, 1}}};
	return All;
}

void AMercatorEars::RecordNoise(double Seconds)
{
	auto Set = [&](const TCHAR* Name, double Value) { Voice->SetFloatParameter(Name, float(Value)); };
	const double Before = Left;
	Left -= Seconds;
	if (Scene >= 0)
	{
		const FNoise& N = Noises()[Scene];
		const double Now = N.Seconds + Silence - Left, Last = N.Seconds + Silence - Before;
		if (N.Level)
		{
			const double Part = FMath::Clamp(FMath::Min(Now, Left - Silence) / (N.Seconds > 12 ? 4.0 : 0.5), 0.0, 1.0);
			Set(N.Level, N.Most * Part);
		}
		const int32 Number = N.Trigger ? FMath::FloorToInt32(Now / N.Every) : INDEX_NONE;
		if (N.Forces.IsValidIndex(Number) && N.Forces[Number] > 0 && Number != FMath::FloorToInt32(Last / N.Every))
		{
			Set(N.Force, N.Forces[Number]);
			Voice->SetTriggerParameter(N.Trigger);
		}
	}
	if (Left > 0)
		return;
	if (Scene >= 0)
		UAudioMixerBlueprintLibrary::StopRecordingOutputToAnyPath(this, EAudioRecordingExportType::WavFile, Noises()[Scene].Name, Folder);
	if (++Scene >= Noises().Num())
	{
		Finish();
		return;
	}
	const FNoise& N = Noises()[Scene];
	Voice->Stop();
	for (const TCHAR* Silent : {TEXT("Air"), TEXT("Reactor"), TEXT("Drive"), TEXT("Hiss")})
		Set(Silent, 0);
	Set(TEXT("Volume"), 1);
	Set(TEXT("Air"), N.Vents);
	Set(TEXT("Press"), N.Press);
	Set(TEXT("Heavy"), N.Heavy);
	Set(TEXT("HissTone"), FMath::Lerp(220.0, 900.0, N.Tone));
	Voice->Play();
	Left = N.Seconds + 2 * Silence;
	UAudioMixerBlueprintLibrary::StartRecordingOutput(this, Left);
}

void AMercatorEars::Record(double Seconds)
{
	Left -= Seconds;
	if (Scene >= 0 && Moments[Scene].bHit && !bHit && Left < Moments[Scene].Seconds - 3)
	{
		bHit = true;
		Yard->Hit(Yard->Chosen.Get());
	}
	if (Left > 0)
		return;
	if (Scene >= 0)
		UAudioMixerBlueprintLibrary::StopRecordingOutputToAnyPath(this, EAudioRecordingExportType::WavFile, Moments[Scene].Name, Folder);
	// -Moments=8+10 only these
	FString Only;
	TArray<FString> Numbers;
	if (FParse::Value(FCommandLine::Get(), TEXT("Moments="), Only))
		Only.ParseIntoArray(Numbers, TEXT("+"));
	auto IsWanted = [&](const FMoment& One) { return Numbers.IsEmpty() || Numbers.ContainsByPredicate([&](const FString& N) { return FString(One.Name).StartsWith(N + TEXT("-")); }); };
	do
		++Scene;
	while (Scene < UE_ARRAY_COUNT(Moments) && !IsWanted(Moments[Scene]));
	if (Scene >= UE_ARRAY_COUNT(Moments))
	{
		Finish();
		return;
	}
	const FMoment& M = Moments[Scene];
	AMercatorBlocks* Found = Yard->Skip(TEXT("Hauler Heron"), M.Stage, M.After);
	Yard->Chosen = Found;
	Sound.Forget();  // a jump in time makes no noise
	if (Ship != INDEX_NONE)
		Spin = Yard->Traffic.Ships[Ship].Flight.Spin;
	if (APlayerController* Player = GetWorld()->GetFirstPlayerController())
		if (AMercatorYardHUD* HUD = Cast<AMercatorYardHUD>(Player->GetHUD()))
			HUD->Selected = Found;
	Left = M.Seconds;
	bHit = false;
	UAudioMixerBlueprintLibrary::StartRecordingOutput(this, M.Seconds);
}
