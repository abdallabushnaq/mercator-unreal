#include "Misc/AutomationTest.h"
#include "StatusBar.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStatusBarTest, "Mercator.StatusBar",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStatusBarTest::RunTest(const FString&)
{
	auto Tell = [](double Seconds) { const FDateTime T = FGameClock::At(Seconds); return FString::Printf(TEXT("%s %s %s %d"), *FGameClock::Time(T), *FGameClock::Weekday(T), *FGameClock::Month(T), T.GetYear()); };
	// the calendar repeats after 400 years, and 1 January 1957 was a Tuesday
	TestEqual("the beginning", Tell(0), FString(TEXT("08:00 TUE 1 JANUARY 2357")));
	TestEqual("a minute is not over before its end", Tell(59.9), FString(TEXT("08:00 TUE 1 JANUARY 2357")));
	TestEqual("midnight", Tell(16 * 3600), FString(TEXT("00:00 WED 2 JANUARY 2357")));
	TestEqual("2357 has no 29 February", Tell((31 + 28) * 86400.0), FString(TEXT("08:00 FRI 1 MARCH 2357")));
	TestEqual("a year", Tell(365 * 86400.0), FString(TEXT("08:00 WED 1 JANUARY 2358")));

	TestEqual("T: normal to 5", FTimeSpeed::Next(1), 5.0f);
	TestEqual("T: 5 to 20", FTimeSpeed::Next(5), 20.0f);
	TestEqual("T: 20 to normal", FTimeSpeed::Next(20), 1.0f);
	for (int32 I = 1; I < FTimeSpeed::Num; ++I)
		TestEqual("every speed is known again", FTimeSpeed::Now(FTimeSpeed::Of[I], false), I);
	TestEqual("paused is paused at every speed", FTimeSpeed::Now(20, true), 0);

	for (const double Wide : {1280.0, 1920.0, 2560.0, 3840.0})
		for (const double Middle : {0.0, 300.0, 700.0, 3000.0})
		{
			const double Scale = FMath::Max(0.8, Wide / 1920);
			const FStatusBar B = FStatusBar::Place(Wide, Scale, 400 * Scale, Middle * Scale, 480 * Scale);
			TestTrue("no panel covers another one", B.Left.Max.X < B.Middle.Min.X && B.Middle.Max.X < B.Right.Min.X);
			TestTrue("all are on the screen", B.Left.Min.X > 0 && B.Right.Max.X < Wide);
			if (Middle == 300 && Wide > 1280)
				TestTrue("the place is in the middle", FMath::IsNearlyEqual(B.Middle.GetCenter().X, Wide / 2, 0.01));
		}
	TestEqual("minutes", FStatusBar::Minutes(83.9), FString(TEXT("1:23")));
	return true;
}

#endif
