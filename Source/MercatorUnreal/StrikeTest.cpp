#include "Misc/AutomationTest.h"
#include "ShipRoom.h"
#include "Strike.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStrikeTest, "Mercator.Strike", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStrikeTest::RunTest(const FString&)
{
	struct FHeard { double Peak = 0, Long = 0, Crossings = 0; bool bGood = true; TArray<double> Parts; };
	auto Listen = [&](FStrike::EKind Kind, double Force, double Middle, int32 Seed)
	{
		FStrike S;
		FHeard H;
		S.Start(Kind, Force, Middle, 48000, Seed);
		TArray<float> All;
		while (!S.IsSilent() && All.Num() < 480000)
			S.Render(MakeArrayView(&All[All.AddZeroed(480)], 480));
		TestTrue("it ends", S.IsSilent());
		for (float V : All)
			H.Peak = FMath::Max(H.Peak, double(FMath::Abs(V)));
		for (int32 I = 0; I < All.Num(); ++I)
		{
			H.bGood &= FMath::IsFinite(All[I]);
			if (FMath::Abs(All[I]) > H.Peak * 0.05)
				H.Long = I / 48000.0;
			H.Crossings += I && All[I] * All[I - 1] < 0;
		}
		H.Crossings /= All.Num() / 48000.0;
		UE_LOG(LogTemp, Display, TEXT("STRIKE %s, force %.1f, middle %.2f: peak %.3f, rings %.2f s, %.0f crossings"), Kind == FStrike::Box ? TEXT("box") : TEXT("claws"), Force, S.Middle, H.Peak, H.Long, H.Crossings);
		return H;
	};
	double Edge = 0, Centre = 0;
	for (FStrike::EKind Kind : {FStrike::Box, FStrike::Claws})
	{
		double Shortest = 100, Longest = 0;
		for (int32 Seed = 1; Seed <= 6; ++Seed)
		{
			const FHeard H = Listen(Kind, 1, -1, Seed * 7);
			TestTrue("a blow is sound, and neither silent nor too loud", H.bGood && H.Peak > 0.1 && H.Peak < 1.5);
			Shortest = FMath::Min(Shortest, H.Long);
			Longest = FMath::Max(Longest, H.Long);
		}
		TestTrue("they differ", Longest > 1.3 * Shortest);
		TestTrue("less force is quieter", Listen(Kind, 0.3, 0.3, 5).Peak < 0.4 * Listen(Kind, 1, 0.3, 5).Peak);
	}
	for (int32 Seed = 1; Seed <= 4; ++Seed)
	{
		Edge += Listen(FStrike::Box, 1, 0, Seed).Long;
		Centre += Listen(FStrike::Box, 1, 1, Seed).Long;
	}
	TestTrue("a wall that is hit in the middle rings much longer", Centre > 2 * Edge);

	// a click in the room: the walls answer, it fades away and is different for both ears
	FShipRoom Room;
	Room.Start(48000);
	TArray<float> In, L, R;
	In.Init(0, 48000 * 4);
	In[0] = 1;
	L.Init(0, In.Num());
	R.Init(0, In.Num());
	Room.Render(In, L, R);
	auto Energy = [](const TArray<float>& V, double From, double To) { double E = 0; for (int32 I = From * 48000; I < To * 48000; ++I) E += V[I] * V[I]; return E; };
	const double Early = Energy(L, 0, 0.1), Middle = Energy(L, 0.45, 0.55), Late = Energy(L, 3.4, 3.5);
	UE_LOG(LogTemp, Display, TEXT("ROOM %.4f, after 0.5 s %.1f dB, after 3.5 s %.1f dB"), Early, 10 * FMath::LogX(10.0, Middle / Early), 10 * FMath::LogX(10.0, Late / Early));
	double Same = 0;
	for (int32 I = 0; I < L.Num(); ++I)
		Same += L[I] * R[I];
	TestTrue("the walls answer", Early > 1e-4);
	TestTrue("the hall is heard half a second later, and then fades away", Middle > Early * 1e-3 && Late < Early * 1e-5);
	TestTrue("both ears hear something else", FMath::Abs(Same) < 0.5 * FMath::Sqrt(Energy(L, 0, 4) * Energy(R, 0, 4)));
	// a steady sound at every height may not grow
	double Loudest = 0;
	for (double Hertz = 90; Hertz < 3000; Hertz *= 1.19)
	{
		Room.Start(48000);
		for (int32 I = 0; I < In.Num(); ++I)
			In[I] = float(FMath::Sin(UE_DOUBLE_TWO_PI * Hertz * I / 48000));
		Room.Render(In, L, R);
		for (int32 I = 0; I < L.Num(); ++I)
			Loudest = FMath::Max(Loudest, double(FMath::Abs(L[I])));
	}
	UE_LOG(LogTemp, Display, TEXT("ROOM loudest %.2f"), Loudest);
	TestTrue("no note gets louder than it was by much", Loudest < 3);
	return true;
}

#endif
