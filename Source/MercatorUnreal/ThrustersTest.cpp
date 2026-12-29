#include "Dom/JsonObject.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Thrusters.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FThrustersTest, "Mercator.Thrusters",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Uses the real thrusters of the hauler. */
bool FThrustersTest::RunTest(const FString&)
{
	FString Text;
	TArray<TSharedPtr<FJsonValue>> Data;
	if (!TestTrue("the file with the thrusters can be read", FFileHelper::LoadFileToString(Text, *(FPaths::ProjectDir() / "Data/hauler-thrusters.json"))
			&& FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Data)))
		return false;
	auto Vector = [](const TSharedPtr<FJsonValue>& V, const TCHAR* Name)
	{
		const TArray<TSharedPtr<FJsonValue>>& A = V->AsObject()->GetArrayField(Name);
		return FVector(A[0]->AsNumber(), A[1]->AsNumber(), A[2]->AsNumber());
	};
	TArray<FThruster> All;
	for (const TSharedPtr<FJsonValue>& V : Data)
	{
		FThruster T;
		T.At = Vector(V, TEXT("at"));
		T.Jet = Vector(V, TEXT("jet"));
		All.Add(T);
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
		// the design is 1 cm unequal between left and right
		TestTrue(FString(What) + ": turns only if wanted, and to the right side", Spin == 0 ? FMath::Abs(Turn) < 0.1 : Turn * Spin > 10);
	};
	Check(TEXT("nothing"), FVector::ZeroVector, 0, 0);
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

	FThruster Main;
	Main.bMain = true;
	All.Add(Main);
	TestEqual("the big engine speeds up", FThrusterControl::Mix(All, FVector(1, 0, 0), 0).Last(), 1.0f);
	TestEqual("the big engine does not brake", FThrusterControl::Mix(All, FVector(-1, 0, 0), 0).Last(), 0.0f);
	return true;
}

#endif
