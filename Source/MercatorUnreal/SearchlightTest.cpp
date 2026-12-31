#include "Misc/AutomationTest.h"
#include "Searchlight.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSearchlightTest, "Mercator.Searchlight", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSearchlightTest::RunTest(const FString&)
{
	FSearchlight L;
	L.Set(FVector(1, 0, 0), 60, 30);
	const FVector Side = FVector(1, 1, 0).GetSafeNormal();
	L.Turn(Side, 1);
	TestTrue("it turns only so fast", FMath::IsNearlyEqual(FSearchlight::Angle(FVector(1, 0, 0), L.Aim), 30.0, 0.01));
	L.Turn(Side, 1);
	TestTrue("and stops when it sees it", FSearchlight::Angle(Side, L.Aim) < 0.01);

	FRandomStream Random(5);
	bool bInside = true, bSteady = true;
	for (int32 I = 0; I < 5000; ++I)
	{
		const FVector Before = L.Aim;
		L.Turn(I % 50 ? Random.GetUnitVector() * 100 : FVector(-1, 0, 0), 0.05);
		bInside &= FSearchlight::Angle(L.Axis, L.Aim) < 60.01;
		bSteady &= FSearchlight::Angle(Before, L.Aim) < 1.51 && FMath::IsNearlyEqual(L.Aim.Size(), 1.0, 1e-6);
	}
	TestTrue("it never turns farther than its mount allows", bInside);
	TestTrue("and never jumps, also when its goal is behind it", bSteady);
	const FVector Kept = L.Aim;
	L.Turn(FVector(0, 0, 1), 0);
	TestTrue("it stands still while time does", FSearchlight::Angle(Kept, L.Aim) < 1e-6);
	return true;
}

#endif
