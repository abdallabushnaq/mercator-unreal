#include "Misc/AutomationTest.h"
#include "Groan.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGroanTest, "Mercator.Groan", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGroanTest::RunTest(const FString&)
{
	/** Low: the part of the energy below about 200 Hz. Crossings: how often it changes its sign in a second, so how high it is. */
	struct FHeard { double Peak = 0, Long = 0, Mean = 0, Low = 0, Crossings = 0; bool bGood = true, bEnds = false; };
	auto Listen = [&](double Press, double Force, double Heavy, int32 Seed)
	{
		FGroan G;
		FHeard H;
		G.Start(Force, Heavy, Press, 48000, Seed);
		double Energy = 0, Deep = 0, A = 0, B = 0, Before = 0;
		int32 Count = 0;
		for (int32 Block = 0; Block < 1500 && !G.IsSilent(); ++Block)
		{
			float Part[480] = {};
			G.Render(Part);
			for (float V : Part)
			{
				H.bGood &= FMath::IsFinite(V);
				H.Peak = FMath::Max(H.Peak, double(FMath::Abs(V)));
				A += (V - A) * 0.026;
				B += (A - B) * 0.026;
				Energy += V * V;
				Deep += B * B;
				H.Crossings += V * Before < 0;
				Before = V;
				++Count;
			}
		}
		H.bEnds = G.IsSilent();
		H.Long = G.Long;
		H.Low = Deep / FMath::Max(Energy, 1e-12);
		H.Mean = FMath::Sqrt(Energy / FMath::Max(1, Count));
		H.Crossings /= Count / 48000.0;
		UE_LOG(LogTemp, Display, TEXT("GROAN press %.1f, force %.1f, heavy %.1f: %.1f of %.1f s, peak %.3f, mean %.3f, low %.0f%%, %.0f crossings"), Press, Force, Heavy, H.Long, Count / 48000.0, H.Peak, H.Mean, 100 * H.Low, H.Crossings);
		return H;
	};
	double Low[3] = {}, High[2] = {};
	for (int32 I = 0; I < 3; ++I)
	{
		const double Press = I / 2.0;
		const FString Name = FString::Printf(TEXT("press %.1f"), Press);
		for (int32 Seed = 1; Seed <= 4; ++Seed)
		{
			const FHeard H = Listen(Press, 1, 0, Seed), Deep = Listen(Press, 1, 1, Seed);
			TestTrue(Name + " is sound and ends", H.bGood && Deep.bGood && H.bEnds && Deep.bEnds);
			TestTrue(Name + " is as loud as the others", H.Peak > 0.1 && H.Peak < 1 && H.Mean > 0.015 && H.Mean < 0.15);
			Low[I] += H.Low / 4;
			High[0] += H.Crossings;
			High[1] += Deep.Crossings;
		}
		const FHeard Strong = Listen(Press, 1, 0, 5), Weak = Listen(Press, 0.4, 0, 5), Again = Listen(Press, 1, 0, 6);
		TestTrue(Name + " is quieter and shorter with less force", Weak.Peak < Strong.Peak * 0.7 && Weak.Long < Strong.Long);
		TestTrue(Name + " is never twice the same", Again.Long != Strong.Long && Again.Peak != Strong.Peak);
	}
	TestTrue("metal that is pressed hard shakes the deep notes too", Low[2] > 0.05 && Low[2] > 1.5 * Low[0]);
	TestTrue("a heavy ship groans deeper", High[1] < 0.85 * High[0]);
	return true;
}

#endif
