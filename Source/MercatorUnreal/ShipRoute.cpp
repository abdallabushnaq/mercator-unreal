#include "ShipRoute.h"

#include "LandingGear.h"

namespace
{
	/** Part of the time in which the ship speeds up, and also in which it brakes. */
	constexpr double Push = 0.3;

	/** From 0 to 1 in the time from 0 to 1: speed up, drift, brake. EndSpeed is what is left of the speed at the end, 1 is the average speed. */
	void Glide(double T, double& Way, double& Acceleration, double EndSpeed = 0.0)
	{
		const double Fastest = (1.0 - EndSpeed * Push / 2) / (1.0 - Push);
		if (T < Push)
		{
			Acceleration = Fastest / Push;
			Way = 0.5 * Acceleration * T * T;
		}
		else if (T <= 1.0 - Push)
		{
			Way = Fastest * (T - Push / 2);
			Acceleration = 0.0;
		}
		else
		{
			Acceleration = (EndSpeed - Fastest) / Push;
			Way = 1.0 - EndSpeed * (1.0 - T) + 0.5 * Acceleration * (1.0 - T) * (1.0 - T);
		}
	}
}

double FShipRoute::Turn(int32 Stop) const
{
	const int32 Before = (Stop - 1 + Stops.Num()) % Stops.Num();
	return FMath::FindDeltaAngleDegrees(Heading(Before), Heading(Stop));
}

double FShipRoute::TurnTime(int32 Stop) const
{
	const double Angle = FMath::Abs(Turn(Stop));
	return Angle < 0.01 ? 0.0 : TurnSeconds * FMath::Sqrt(Angle / 180.0);
}

double FShipRoute::Wait(int32 Stop) const
{
	return FMath::Max(Waits.IsValidIndex(Stop) ? Waits[Stop] : 0.0, TurnTime(Stop));
}

double FShipRoute::LegSeconds(int32 Leg) const
{
	const double Way = FVector::Dist(Stops[Leg], Stops[(Leg + 1) % Stops.Num()]);
	// rising and sinking is slow and careful
	return Way / (IsSteep(Leg) ? Speed * 0.07 : Speed);
}

bool FShipRoute::IsSteep(int32 Leg) const
{
	const FVector Way = Stops[(Leg + 1) % Stops.Num()] - Stops[Leg];
	return FMath::Abs(Way.Z) > Way.Size2D();
}

double FShipRoute::Heading(int32 Leg) const
{
	const int32 N = Stops.Num();
	for (int32 I = 0; I < N; ++I)
	{
		// while it rises or sinks, the ship keeps the direction in which it came
		const int32 L = (Leg - I + N) % N;
		const FVector Way = Stops[(L + 1) % N] - Stops[L];
		if (!IsSteep(L) && Way.Size2D() > 0.0)
			return FMath::RadiansToDegrees(FMath::Atan2(Way.Y, Way.X));
	}
	return 0.0;
}

double FShipRoute::RoundTripSeconds() const
{
	if (Stops.Num() < 2 || Speed <= 0.0)
		return 0.0;
	double Sum = 0.0;
	for (int32 Leg = 0; Leg < Stops.Num(); ++Leg)
		Sum += Wait(Leg) + LegSeconds(Leg);
	return Sum;
}

FShipRoute::FState FShipRoute::At(double Seconds) const
{
	FState State;
	if (Stops.Num() > 0)
		State.Position = Stops[0];
	const double Total = RoundTripSeconds();
	if (Total <= 0.0)
		return State;

	double Left = FMath::Fmod(Seconds, Total);
	if (Left < 0.0)
		Left += Total;
	for (int32 Leg = 0; Leg < Stops.Num(); ++Leg)
	{
		const FVector From = Stops[Leg];
		const FVector To = Stops[(Leg + 1) % Stops.Num()];
		const double Flight = LegSeconds(Leg);
		State = FState();
		State.Position = From;
		State.Yaw = Heading(Leg);
		double Way = 0.0, Acceleration = 0.0;
		if (Left < Wait(Leg))
		{
			State.Stop = Leg;
			State.WaitLeft = Wait(Leg) - Left;
			if (bLands && Leg == 0)
			{
				State.bOnLegs = true;
				State.Position.Z += FLandingGear::Height(FLandingGear::Piston(Left, Load));
			}
			const double Time = TurnTime(Leg);
			if (State.WaitLeft < Time)
			{
				Glide(1.0 - State.WaitLeft / Time, Way, Acceleration);
				State.Yaw -= Turn(Leg) * (1.0 - Way);
				State.YawAcceleration = Turn(Leg) * Acceleration / (Time * Time);
			}
			else
				State.Yaw -= Turn(Leg);
			return State;
		}
		Left -= Wait(Leg);
		if (Left < Flight)
		{
			// the feet touch the ground before the ship is at its place
			const FVector Goal = bLands && Leg == Stops.Num() - 1 ? To + FVector(0, 0, FLandingGear::Standing) : To;
			const double Length = FVector::Dist(From, Goal);
			Glide(Left / Flight, Way, Acceleration, Goal == To || Length <= 0.0 ? 0.0 : FMath::Min(1.0, FLandingGear::TouchSpeed * Flight / Length));
			State.Position = FMath::Lerp(From, Goal, Way);
			State.Acceleration = (Goal - From) * (Acceleration / (Flight * Flight));
			if (bLands && Leg == 0)
			{
				// a heavy ship starts a little lower, that is gone when the legs are free
				const double Risen = (State.Position - From).Size();
				if (Risen < FLandingGear::Standing)
				{
					State.bOnLegs = true;
					State.Position.Z += (1.0 - FLandingGear::Weight(Load)) * FLandingGear::Standing * FMath::Square(1.0 - Risen / FLandingGear::Standing);
				}
			}
			return State;
		}
		Left -= Flight;
	}
	return State;
}
