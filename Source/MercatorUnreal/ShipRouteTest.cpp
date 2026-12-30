#include "LandingGear.h"
#include "Misc/AutomationTest.h"
#include "ShipRoute.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FShipRouteTest, "Mercator.ShipRoute",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FShipRouteTest::RunTest(const FString&)
{
	FShipRoute Route;
	TestEqual("no stops: no trip", Route.RoundTripSeconds(), 0.0);
	TestEqual("no stops: stays at the origin", Route.At(5).Position, FVector::ZeroVector);

	Route.Stops = {FVector(0, 0, 0), FVector(1000, 0, 0)};
	Route.Waits = {5, 5};
	Route.Speed = 100;
	Route.TurnSeconds = 4;
	TestEqual("two ways of 10 s and two stops of 5 s", Route.RoundTripSeconds(), 30.0);
	TestEqual("waits at the start", Route.At(4).Position, Route.Stops[0]);
	TestEqual("knows where it waits", Route.At(4).Stop, 0);
	TestEqual("knows how long", Route.At(4).WaitLeft, 1.0);
	TestTrue("speeds up", Route.At(6).Acceleration.X > 0);
	TestEqual("half way", Route.At(10).Position, FVector(500, 0, 0));
	TestEqual("drifts half way", Route.At(10).Acceleration, FVector::ZeroVector);
	TestEqual("flies, waits nowhere", Route.At(10).Stop, int32(INDEX_NONE));
	TestTrue("brakes", Route.At(14).Acceleration.X < 0);
	TestEqual("waits at the other end", Route.At(17).Position, Route.Stops[1]);
	TestEqual("has not turned yet", FMath::Abs(FMath::FindDeltaAngleDegrees(Route.At(15.5).Yaw, 0.0)), 0.0);
	TestEqual("half turned", FMath::Abs(FMath::FindDeltaAngleDegrees(Route.At(18).Yaw, 0.0)), 90.0, 0.001);
	TestEqual("turned before it leaves", FMath::Abs(FMath::FindDeltaAngleDegrees(Route.At(20.1).Yaw, 0.0)), 180.0, 0.001);
	TestEqual("the trip repeats", Route.At(40).Position, Route.At(10).Position);
	Route.TurnSeconds = 20;
	TestEqual("does not leave before it has turned", Route.RoundTripSeconds(), 60.0);

	// dock, rise, far away, back above the dock, sink
	Route.Stops = {FVector(0, 0, 0), FVector(0, 0, 30), FVector(1000, 0, 200), FVector(0, 0, 30)};
	Route.Waits = {10, 5, 5, 1};
	Route.TurnSeconds = 14;
	const double Total = Route.RoundTripSeconds();
	const double Step = 0.01;
	double Largest = 0, WrongMove = 0, WrongTurn = 0, Turned = 0;
	int32 Kinks = 0;
	for (double T = Step; T < Total; T += Step)
	{
		const FShipRoute::FState A = Route.At(T - Step), B = Route.At(T), C = Route.At(T + Step);
		Largest = FMath::Max(Largest, FVector::Dist(A.Position, B.Position));
		Turned = FMath::Max(Turned, FMath::Abs(FMath::FindDeltaAngleDegrees(A.Yaw, B.Yaw)));
		// where the engines change, the difference is halfway between two values
		if (!A.Acceleration.Equals(C.Acceleration, 1e-6) || !FMath::IsNearlyEqual(A.YawAcceleration, C.YawAcceleration, 1e-6))
		{
			++Kinks;
			continue;
		}
		WrongMove = FMath::Max(WrongMove, ((C.Position - B.Position * 2 + A.Position) / (Step * Step) - B.Acceleration).Size());
		WrongTurn = FMath::Max(WrongTurn, FMath::Abs((FMath::FindDeltaAngleDegrees(B.Yaw, C.Yaw) - FMath::FindDeltaAngleDegrees(A.Yaw, B.Yaw)) / (Step * Step) - B.YawAcceleration));
	}
	TestTrue("a ship never jumps", Largest <= 1.44);
	TestTrue("a ship never turns suddenly", Turned <= 180.0 / 14 * 1.44 * Step);
	TestTrue("the engines explain every movement", WrongMove < 0.01);
	TestTrue("the engines explain every turn", WrongTurn < 0.01);
	TestTrue("the engines change only a few times", Kinks < 60);

	// the same with legs, in cm: 34 m above the dock, 4.9 m/s
	for (const double Load : {0.0, 0.5, 1.0})
	{
		Route.Stops = {FVector(0, 0, 0), FVector(0, 0, 3400), FVector(100000, 0, 20000), FVector(0, 0, 3400)};
		Route.Speed = 7000;
		Route.bLands = true;
		Route.Load = Load;
		const FString With = FString::Printf(TEXT(" (load %.1f)"), Load);
		const double Trip = Route.RoundTripSeconds();
		const double Small = 0.001;
		double Lowest = 1000, Jump = 0, SpeedJump = 0;
		FVector Speed = (Route.At(-0.999).Position - Route.At(-1).Position) / Small;
		// from one second before the landing until long after the start
		for (double T = -0.999; T < 25; T += Small)
		{
			const FShipRoute::FState A = Route.At(T), B = Route.At(T + Small);
			const FVector Now = (B.Position - A.Position) / Small;
			Jump = FMath::Max(Jump, FVector::Dist(A.Position, B.Position));
			SpeedJump = FMath::Max(SpeedJump, FVector::Dist(Now, Speed));
			Speed = Now;
			Lowest = FMath::Min(Lowest, B.Position.Z);
		}
		TestTrue("lands without a jump" + With, Jump < 1.0);
		// from 387 cm/s to 0 in 0.15 s is the hardest moment, that is 3 to 5 cm/s in a millisecond
		TestTrue("lands without a sudden stop" + With, SpeedJump < 12.0);
		TestTrue("the legs are never pushed in more than they can" + With, Lowest >= FLandingGear::Height(FLandingGear::Longest));
		TestEqual("the feet touch the ground when the wait begins" + With, Route.At(Trip - 1e-6).Position.Z, FLandingGear::Standing, 0.01);
		TestTrue("the thrusters brake before the landing" + With, Route.At(Trip - 0.5).Acceleration.Z > 0);
		TestTrue("the legs do the rest" + With, Route.At(0.2).bOnLegs && Route.At(0.2).Acceleration.IsZero());
		TestEqual("a heavy ship stands lower" + With, FMath::Sign(FMath::RoundToDouble(Route.At(8).Position.Z)), 1.0 - 2 * Load);
	}
	return true;
}

#endif
