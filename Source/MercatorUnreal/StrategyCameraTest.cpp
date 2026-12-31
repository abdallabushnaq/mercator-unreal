#include "Misc/AutomationTest.h"
#include "StrategyCamera.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStrategyCameraTest, "Mercator.StrategyCamera",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FStrategyCameraTest::RunTest(const FString&)
{
	const double Frame = 1.0 / 60;
	auto Run = [&](FStrategyCamera& C, const FVector* Follow = nullptr) { for (int32 I = 0; I < 120; ++I) C.Tick(Frame, Follow); };
	// where a place is in the picture, as an angle to the right and up
	auto Seen = [](const FStrategyCamera& C, const FVector& P)
	{
		const FVector L = C.Rotation().UnrotateVector(P - C.Eye());
		return FVector2D(L.Y / L.X, L.Z / L.X);
	};

	FStrategyCamera C;
	TestTrue("looks from above", C.Eye().Z > C.Focus.Z);
	const FVector At(20000, -9000, FStrategyCamera::Plane);
	const FVector2D Before = Seen(C, At);
	C.Zoom(5, At);
	for (int32 I = 0; I < 120; ++I)
	{
		C.Tick(Frame, nullptr);
		if (FVector2D::Distance(Seen(C, At), Before) > 1e-4)
		{
			AddError("the place below the mouse moves while zooming");
			break;
		}
	}
	TestEqual("5 clicks of the wheel", C.Distance, 132000.0 / FMath::Pow(1.2, 5.0), 1.0);
	C.Zoom(100, At);
	Run(C);
	TestEqual("nearest", C.Distance, C.Nearest, 1.0);
	C.Zoom(-100, At);
	Run(C);
	TestEqual("farthest", C.Distance, FStrategyCamera::Farthest, 10.0);

	C = FStrategyCamera();
	C.Pan(FVector2D(1, 0), 0.5);
	TestTrue("up in the picture", Seen(C, FVector(0, 0, FStrategyCamera::Plane)).Y < -0.01);
	C = FStrategyCamera();
	C.Pan(FVector2D(0, 1), 0.5);
	TestTrue("right in the picture", Seen(C, FVector(0, 0, FStrategyCamera::Plane)).X < -0.01);
	for (int32 I = 0; I < 1000; ++I)
		C.Pan(FVector2D(0, 1), 1);
	TestEqual("the border", FVector2D(C.Focus).Size(), FStrategyCamera::Border, 1.0);

	C = FStrategyCamera();
	C.Turn(0, -90);
	Run(C);
	TestEqual("not too flat", C.Pitch, FStrategyCamera::Flattest, 0.01);
	C.Turn(0, 180);
	Run(C);
	TestEqual("not over the top", C.Pitch, FStrategyCamera::Steepest, 0.01);

	C = FStrategyCamera();
	FVector Ship(50000, 0, 20000);
	Run(C, &Ship);
	double Lost = 0;
	for (int32 I = 0; I < 600; ++I)
	{
		Ship.X += 9000 * Frame;
		C.Tick(Frame, &Ship);
		Lost = FMath::Max(Lost, FVector::Dist(C.Focus, Ship));
	}
	TestTrue("a ship with 90 m/s stays in the middle", Lost < 1.0);
	Run(C);
	TestEqual("goes back to the plane of the docks", C.Focus.Z, FStrategyCamera::Plane, 1.0);
	const FVector Hit = FStrategyCamera::OnPlane(C.Eye(), C.Rotation().Vector(), C.Focus.Z);
	TestTrue("the middle of the picture is the focus", FVector::Dist(Hit, C.Focus) < 1.0);

	TestTrue("it sees what it looks at", C.Sees(C.Focus, 1));
	TestFalse("and nothing behind it", C.Sees(C.Eye() * 2 - C.Focus, C.Distance * 0.5));
	TestTrue("a big thing beside the picture reaches into it", C.Sees(C.Focus + C.Rotation().Quaternion().GetRightVector() * C.Distance, C.Distance * 0.7));
	TestFalse("a small one does not", C.Sees(C.Focus + C.Rotation().Quaternion().GetRightVector() * C.Distance, C.Distance * 0.3));
	TestEqual("a pixel in the middle", C.PixelAt(C.Focus), C.Pixel(), 0.001);

	// texts: many at the same place, some outside
	const FVector2D Screen(1920, 1080);
	TArray<FBox2D> Wanted;
	for (int32 I = 0; I < 8; ++I)
		Wanted.Add(FBox2D(FVector2D(900 + I * 20, 100 + I * 3), FVector2D(1150 + I * 20, 150 + I * 3)));
	Wanted.Add(FBox2D(FVector2D(1900, -40), FVector2D(2150, 10)));
	TestTrue("the first text keeps its place", FLabels::Place(Wanted, Screen, 4)[0].Min.Equals(Wanted[0].Min));
	const FBox2D Small(FVector2D(1000, 120), FVector2D(1030, 140));
	const TArray<FBox2D> Placed = FLabels::Place(Wanted, Screen, 4, {Small});
	TestEqual("one place for every text", Placed.Num(), Wanted.Num());
	for (const FBox2D& Box : Placed)
		TestFalse("a small ship is not covered", Box.Intersect(Small));
	for (int32 I = 0; I < Placed.Num(); ++I)
	{
		TestTrue("text is inside of the picture", Placed[I].Min.X >= 0 && Placed[I].Min.Y >= 0 && Placed[I].Max.X <= Screen.X && Placed[I].Max.Y <= Screen.Y);
		for (int32 K = 0; K < I; ++K)
			TestFalse("texts do not cover each other", Placed[I].Intersect(Placed[K]));
	}
	return true;
}

#endif
