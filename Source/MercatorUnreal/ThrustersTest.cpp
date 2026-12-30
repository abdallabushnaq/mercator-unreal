#include "HaulerData.h"
#include "Misc/AutomationTest.h"
#include "Thrusters.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FThrustersTest, "Mercator.Thrusters",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Uses the real thrusters of the hauler. */
bool FThrustersTest::RunTest(const FString&)
{
	const TSharedPtr<FJsonObject> Data = LoadHaulerData();
	if (!TestTrue("the data of the hauler can be read", Data.IsValid()))
		return false;
	TArray<FThruster> All;
	for (const TSharedPtr<FJsonValue>& V : Data->GetArrayField(TEXT("thrusters")))
	{
		FThruster T;
		T.At = JsonVector(V->AsObject(), TEXT("at")) / 100;
		T.Jet = JsonVector(V->AsObject(), TEXT("jet"));
		All.Add(T);
		// the name in the design says where the flame goes
		const FString Name = V->AsObject()->GetStringField(TEXT("name"));
		const FVector Told = Name.EndsWith("_up") ? FVector(0, 0, 1) : Name.EndsWith("_down") ? FVector(0, 0, -1) : Name.EndsWith("_forward") ? FVector(1, 0, 0)
			: Name.EndsWith("_aft") ? FVector(-1, 0, 0) : FVector(0, Name.Contains("_left_") ? -1 : 1, 0);
		TestEqual(Name, T.Jet, Told);
		TestTrue(Name + " is on its side", T.At.X * (Name.Contains("_front_") ? 1 : -1) > 0 && T.At.Y * (Name.Contains("_right_") ? 1 : -1) > 0);
	}
	TestEqual("4 groups of 5", All.Num(), 20);

	auto Check = [&](const TCHAR* What, const FVector& Push, double Spin, int32 Burning)
	{
		const TArray<float> Power = FThrusterControl::Mix(All, Push, Spin);
		FVector Force = FVector::ZeroVector;
		double Turn = 0;
		int32 N = 0;
		for (int32 I = 0; I < All.Num(); ++I)
		{
			const FVector F = -All[I].Jet * Power[I];
			Force += F;
			Turn += All[I].At.X * F.Y - All[I].At.Y * F.X;
			N += Power[I] > 0;
		}
		TestEqual(FString(What) + ": number of burning thrusters", N, Burning);
		TestTrue(FString(What) + ": pushes only in the wanted direction", Force.GetSafeNormal().Equals(Push.GetSafeNormal(), 0.001));
		TestTrue(FString(What) + ": turns only if wanted, and to the right side", Spin == 0 ? FMath::Abs(Turn) < 0.1 : Turn * Spin > 10);
	};
	Check(TEXT("nothing"), FVector::ZeroVector, 0, 0);
	Check(TEXT("speed up"), FVector(1, 0, 0), 0, 4);
	Check(TEXT("brake"), FVector(-1, 0, 0), 0, 4);
	Check(TEXT("right"), FVector(0, 1, 0), 0, 2);
	Check(TEXT("left"), FVector(0, -1, 0), 0, 2);
	Check(TEXT("up"), FVector(0, 0, 1), 0, 4);
	Check(TEXT("down"), FVector(0, 0, -1), 0, 4);
	Check(TEXT("turn right"), FVector::ZeroVector, 1, 2);
	Check(TEXT("turn left"), FVector::ZeroVector, -1, 2);

	// a thruster of 1.31 m radius: the tip of its flame is 14.4 m away, in the direction of the jet
	for (FThruster T : All)
	{
		T.Radius = 131;
		const FVector Tip = FFlame::Place(T, 1.0).TransformPosition(FVector(-100, 0, 0)) - T.At;
		TestTrue("the flame has the right size and direction", Tip.Equals(T.Jet * 1441, 0.1));
	}
	return true;
}

#endif
