#include "HaulerData.h"
#include "LandingGear.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLandingGearTest, "Mercator.LandingGear",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FLandingGearTest::RunTest(const FString&)
{
	// the numbers of the design, with half of the cargo
	TestEqual("in flight", FLandingGear::Piston(0, 0.5), 0.0);
	TestEqual("deepest point", FLandingGear::Piston(0.35, 0.5), 105.0, 0.01);
	TestEqual("rebound", FLandingGear::Piston(0.85, 0.5), 50.0, 0.01);
	TestEqual("standing", FLandingGear::Piston(1.45, 0.5), 60.13, 0.01);
	TestTrue("a full ship does not hit the end", FLandingGear::Piston(0.35, 1) < FLandingGear::Longest);
	TestTrue("an empty ship goes in less", FLandingGear::Piston(0.35, 0) < FLandingGear::Piston(0.35, 1));
	TestEqual("brace, extended", FLandingGear::Brace(0), 0.0, 0.02);
	TestEqual("brace, compressed", FLandingGear::Brace(FLandingGear::Longest), 31.27, 0.02);

	// the braces of the real model: does Unreal turn them the right way?
	const TSharedPtr<FJsonObject> Data = LoadHaulerData();
	if (!TestTrue("the data of the hauler can be read", Data.IsValid()))
		return false;
	const TArray<TSharedPtr<FJsonValue>>& Legs = Data->GetArrayField(TEXT("legs"));
	TestEqual("four legs", Legs.Num(), 4);
	for (const TSharedPtr<FJsonValue>& Value : Legs)
	{
		const TSharedPtr<FJsonObject> Leg = Value->AsObject();
		const FString Name = Leg->GetStringField(TEXT("name"));
		for (const bool bFront : {true, false})
		{
			const FString Brace = bFront ? TEXT("brace_front_") : TEXT("brace_back_");
			const double Side = bFront ? 1.0 : -1.0;
			const FVector Hinge = JsonVector(Leg, Brace + TEXT("upper"));
			const FVector Knee = JsonVector(Leg, Brace + TEXT("lower")) - Hinge;
			// both halves are equal, so the lower one ends exactly below the hinge
			const FVector End(-Knee.X, Knee.Y, Knee.Z);
			double Wrong = 0, Before = -1;
			bool bOutwards = true;
			for (double Z = 0; Z <= FLandingGear::Longest; Z += 1)
			{
				const double A = FLandingGear::Brace(Z) * Side;
				const FVector KneeNow = FRotator(A, 0, 0).RotateVector(Knee);
				const FVector EndNow = KneeNow + FRotator(A - 2 * A, 0, 0).RotateVector(End);
				Wrong = FMath::Max(Wrong, FVector::Dist(EndNow, Knee + End + FVector(0, 0, Z)));
				bOutwards &= KneeNow.X * Side > Before;
				Before = KneeNow.X * Side;
			}
			TestTrue(Name + " " + Brace + "stays connected to the piston, less than 1 cm away", Wrong < 1.0);
			TestTrue(Name + " " + Brace + "bends its knee away from the leg", bOutwards);
		}
	}
	return true;
}

#endif
