#include "KeyMap.h"
#include "VideoSettings.h"
#include "HAL/FileManager.h"
#include "Internationalization/Regex.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKeyMapTest, "Mercator.KeyMap", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FKeyMapTest::RunTest(const FString&)
{
	TArray<FKeyText> All = FKeyMap::Common();
	All.Append(FKeyMap::Yard());
	const TArray<FKeyMap::FPlace> Places = FKeyMap::Places();
	TSet<FString> Told;
	for (const FKeyText& K : All)
	{
		TestFalse(K.Key + " is explained once", Told.Contains(K.Key));
		Told.Add(K.Key);
		TestTrue(K.Key + " is on the keyboard", Places.ContainsByPredicate([&](const FKeyMap::FPlace& P) { return P.Key == K.Key; }));
	}
	for (int32 I = 0; I < Places.Num(); ++I)
	{
		TestTrue(Places[I].Key + " is inside", Places[I].Box.Min.X >= 0 && Places[I].Box.Max.X <= FKeyMap::Wide && Places[I].Box.Max.Y <= FKeyMap::High);
		for (int32 K = 0; K < I; ++K)
			TestFalse(Places[I].Key + " covers " + Places[K].Key, Places[I].Box.ExpandBy(-0.01).Intersect(Places[K].Box));
	}

	// what the code asks for: nothing is forgotten on the screen, and nothing on it is invented
	TSet<FString> Used;
	TArray<FString> Files;
	const FString Folder = FPaths::ProjectDir() / TEXT("Source/MercatorUnreal");
	IFileManager::Get().FindFiles(Files, *(Folder / TEXT("*.cpp")), true, false);
	for (const FString& File : Files)
	{
		FString Text;
		FFileHelper::LoadFileToString(Text, *(Folder / File));
		if (File.EndsWith(TEXT("Test.cpp")))
			continue;
		FRegexMatcher Find(FRegexPattern(TEXT("EKeys::([A-Za-z0-9]+)")), Text);
		while (Find.FindNext())
			if (const FString Key = Find.GetCaptureGroup(1); !Key.Contains(TEXT("Mouse")))
				Used.Add(Key);
	}
	TestTrue("the code was found", Used.Num() > 15);
	for (const FString& Key : Used)
		TestTrue("key " + Key + " is explained", Told.Contains(Key));
	for (const FString& Key : Told)
		TestTrue("key " + Key + " does something", Used.Contains(Key) || Key == TEXT("F11"));  // that one belongs to the engine

	// the settings of the picture
	FVideo V;
	TestEqual("without a choice the picture is the best", V.Preset(), FVideo::Presets - 1);
	V.Value[FVideo::Shadows] = 0;
	TestEqual("own choices are no preset", V.Preset(), int32(INDEX_NONE));
	TestTrue("they are the same after saving", FVideo::Read(V.Text()) == V);
	TestTrue("nonsense in the file changes nothing", FVideo::Read(TEXT("Shadows=77\nSomething=1\nShadows\n")) == FVideo());
	TestTrue("red below 40, orange below 60, then green", FVideo::Grade(39) == 0 && FVideo::Grade(40) == 1 && FVideo::Grade(59) == 1 && FVideo::Grade(59.9) == 2 && FVideo::Grade(120) == 2);
	for (const FVideo::FItem& I : FVideo::All())
		TestEqual(FString(I.Name) + " has a level for every option", I.Levels.Num(), I.Options.Num());
	for (int32 P = 0; P < FVideo::Presets; ++P)
	{
		V.Take(P);
		TestEqual("a preset is known again", V.Preset(), P);
	}

	// the first start
	const FIntPoint Hd(1920, 1080), Middle(2560, 1440), Large(3840, 2160);
	TestEqual("the card that everything was measured on takes the best", FVideo::Suits(510, Middle), 3);
	TestEqual("but not in 4K", FVideo::Suits(510, Large), 2);
	TestEqual("a card with half its speed takes the medium one in Full HD", FVideo::Suits(255, Hd), 1);
	TestEqual("a slow card takes the fastest", FVideo::Suits(60, Hd), 0);
	TestEqual("a card that cannot be measured takes the medium one", FVideo::Suits(0, Hd), 1);
	for (double Card = 20; Card < 2000; Card *= 1.2)
		TestTrue("a faster card never gets less, a larger screen never more", FVideo::Suits(Card * 1.2, Middle) >= FVideo::Suits(Card, Middle) && FVideo::Suits(Card, Large) <= FVideo::Suits(Card, Hd));

	// the window
	FScreenChoice C;
	TestTrue("without a choice the game takes the full screen", C.IsFull() && FScreenChoice::Read(FVideo().Text()).IsFull());
	C.Window = FIntPoint(1600, 900);
	TestEqual("a window is the same after saving", FScreenChoice::Read(V.Text() + C.Text()).Window, C.Window);
	TestTrue("and the settings beside it too", FVideo::Read(V.Text() + C.Text()) == V);
	TestTrue("nonsense is the full screen", FScreenChoice::Read(TEXT("Screen=axb")).IsFull() && FScreenChoice::Read(TEXT("Screen=3x2")).IsFull() && FScreenChoice::Read(TEXT("Screen=")).IsFull());
	TestEqual("windows are smaller than the screen", FScreenChoice::Windows(FIntPoint(2560, 1440)).Last(), FIntPoint(1920, 1080));
	TestEqual("never more than four", FScreenChoice::Windows(FIntPoint(7680, 4320)).Num(), 4);
	return true;
}

#endif
