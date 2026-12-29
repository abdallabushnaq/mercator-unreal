#include "Cargo.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCargoTest, "Mercator.Cargo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCargoTest::RunTest(const FString&)
{
	FCargoHold Hold;
	for (int32 I = 0; I < 12; ++I)
		Hold.Put(2);
	TArray<int32> Stock = {5, 30, 0, 7};
	const int32 All = 12 + 5 + 30 + 7;

	auto Run = [&](int32 Good, int32 Wanted)
	{
		FCargoExchange Visit;
		Visit.Good = Good;
		Visit.Wanted = Wanted;
		int32 Steps = 0;
		while (Visit.Step(Hold, Stock) && ++Steps < 1000)
			TestEqual("no container appears or vanishes", Hold.Places.Num() + Stock[0] + Stock[1] + Stock[2] + Stock[3], All);
		return Steps;
	};

	TestEqual("12 off and 14 on", Run(1, 14), 26);
	TestEqual("exactly what was bought", Hold.Count(1), 14);
	TestEqual("the media stay at the dock", Stock[2], 12);
	TestEqual("the dock has less medicine", Stock[1], 16);

	Run(0, 9);
	TestEqual("not more than the dock has", Hold.Count(0), 5);
	TestEqual("an empty stock is empty, not negative", Stock[0], 0);

	Run(1, 99);
	TestEqual("not more than fits", Hold.Places.Num(), FCargoHold::Size);
	return true;
}

#endif
