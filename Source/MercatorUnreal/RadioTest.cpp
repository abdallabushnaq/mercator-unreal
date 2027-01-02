#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "Radio.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRadioTest, "Mercator.Radio", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRadioTest::RunTest(const FString&)
{
	const FRadio Radio = FRadio::Load();
	TestTrue("there is music", Radio.Albums.Num() > 5);
	for (const FRadio::FAlbum& A : Radio.Albums)
		for (const FRadio::FTrack& T : A.Tracks)
			TestTrue(T.File + " is there", FPaths::FileExists(FPaths::ProjectDir() / T.File) && T.Seconds > 10);

	TSet<FString> Liked;
	for (int32 Ship = 0; Ship < 8; ++Ship)
	{
		const FRadio::FNow Now = Radio.Now(Ship, 100), Later = Radio.Now(Ship, 100.5);
		TestTrue("every ship plays something", Now.Track && Now.From >= 0 && Now.From <= Now.Track->Seconds + FRadio::Gap);
		TestTrue("it goes on", Later.Track != Now.Track || FMath::IsNearlyEqual(Later.From, Now.From + 0.5, 1e-6));
		TestTrue("and is the same when one asks again", Radio.Now(Ship, 100).Track == Now.Track && Radio.Now(Ship, 100).From == Now.From);
		if (Now.Track)
			Liked.Add(FPaths::GetPath(Now.Track->File));
		// a whole album, every track once
		TArray<const FRadio::FTrack*> Heard;
		double All = 0;
		const FRadio::FAlbum* Album = Radio.Albums.FindByPredicate([&](const FRadio::FAlbum& A) { return Now.Track >= A.Tracks.GetData() && Now.Track < A.Tracks.GetData() + A.Tracks.Num(); });
		if (!TestNotNull("it is from an album", Album))
			return false;
		for (const FRadio::FTrack& T : Album->Tracks)
			All += T.Seconds + FRadio::Gap;
		for (double Clock = 0; Clock < All; Clock += 2)
			Heard.AddUnique(Radio.Now(Ship, Clock).Track);
		TestEqual("every track of the album is heard", Heard.Num(), Album->Tracks.Num());
	}
	TestEqual("these ships have different albums", Liked.Num(), FMath::Min(8, Radio.Albums.Num()));
	// half a second of silence, then half a second of sound
	FMusic Voice;
	for (int32 I = 0; I < 16000; ++I)
		Voice.Samples.Add(I < 8000 ? 0 : I % 2 ? 9000 : -9000);
	const FWave Wave = FWave::Of(Voice);
	TestTrue("the wave is silent when the voice is, and full when it is loudest", Wave.At(0.3) == 0 && Wave.At(0.7) > 0.99f);
	TestTrue("nothing before and after it", Wave.At(-0.1) == 0 && Wave.At(1.1) == 0);
	TestTrue("it runs from the middle to both sides", Wave.Bar(FWave::Bars / 2, 0.55) > 0.99f && Wave.Bar(0, 0.55) == 0 && Wave.Bar(FWave::Bars - 1, 0.55) == 0 && Wave.Bar(0, 0.9) > 0.99f);

	TestTrue("the crew turns it down to dock and undock", FRadio::Level(EStage::Pulling) < 0.5 && FRadio::Level(EStage::Backing) < 0.5 && FRadio::Level(EStage::Trading) == 1 && FRadio::Level(EStage::Braking) == 1);
	TestTrue("without music it is silent", FRadio().Now(3, 50).Track == nullptr);

	const FRadio::FTrack& First = Radio.Albums[0].Tracks[0];
	const TSharedPtr<const FMusic, ESPMode::ThreadSafe> Music = FMusic::Load(First.File);
	if (!TestTrue("a track can be unpacked", Music.IsValid()))
		return false;
	TestTrue("it is as long as the list says", FMath::Abs(Music->Samples.Num() / Music->Rate - First.Seconds) < 0.5);
	double Energy = 0, Loudest = 0;
	for (double T = 20; T < 40; T += 1 / 48000.0)
	{
		const double V = Music->At(T);
		Energy += V * V;
		Loudest = FMath::Max(Loudest, FMath::Abs(V));
	}
	TestTrue("and is sound", FMath::Sqrt(Energy / (20 * 48000)) > 0.02 && Loudest < 1.3);
	TestTrue("after its end it is silent", Music->At(First.Seconds + 5) == 0 && Music->At(-1) == 0);
	TestFalse("a file that is no music is nothing", FMusic::Load(TEXT("README.md")).IsValid());
	TestFalse("nor is one that is not there", FMusic::Load(TEXT("Music/nothing.ogg")).IsValid());
	return true;
}

#endif
