#include "ShipRoute.h"

namespace
{
	/** Part of the time in which the ship speeds up, and also in which it brakes. */
	constexpr double Push = 0.3;

	/** From 0 to 1 in the time from 0 to 1: speed up, drift, brake. */
	void Glide(double T, double& Way, double& Acceleration)
	{
		const double Fastest = 1.0 / (1.0 - Push);
		const double A = Fastest / Push;
		if (T < Push)
		{
			Way = 0.5 * A * T * T;
			Acceleration = A;
		}
		else if (T <= 1.0 - Push)
		{
			Way = Fastest * (T - Push / 2);
			Acceleration = 0.0;
		}
		else
		{
			Way = 1.0 - 0.5 * A * (1.0 - T) * (1.0 - T);
			Acceleration = -A;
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
			Glide(Left / Flight, Way, Acceleration);
			State.Position = FMath::Lerp(From, To, Way);
			State.Acceleration = (To - From) * (Acceleration / (Flight * Flight));
			return State;
		}
		Left -= Flight;
	}
	return State;
}
