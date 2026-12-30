#pragma once

#include "CoreMinimal.h"

/**
 * Where a ship is on its round trip, calculated only from the time, so that it can be tested without a world.
 * Every way and every turn has three parts: speed up, drift without engines, brake.
 */
struct FShipRoute
{
	TArray<FVector> Stops;
	/** How long the ship waits at every stop, missing entries are 0. If it has to turn there, it waits at least that long. */
	TArray<double> Waits;
	/** Average speed of a way. */
	double Speed = 1.0;
	/** Time to turn around by 180 degrees. */
	double TurnSeconds = 14.0;

	/** The ship has legs and lands on the first stop: it touches the ground with some speed and the legs catch it. */
	bool bLands = false;
	/** How full the ship is, 0 to 1. */
	double Load = 0.5;

	struct FState
	{
		FVector Position = FVector::ZeroVector;
		/** Direction of the bow in degrees. The ship is always level. */
		double Yaw = 0.0;
		/** Real acceleration in the world, units/s^2. The thrusters have to make it. */
		FVector Acceleration = FVector::ZeroVector;
		/** Degrees/s^2 */
		double YawAcceleration = 0.0;
		/** The stop where the ship waits, INDEX_NONE while it flies. */
		int32 Stop = INDEX_NONE;
		/** The legs carry the ship, its movement is not made by thrusters. */
		bool bOnLegs = false;
		/** Time until it leaves the stop. */
		double WaitLeft = 0.0;
	};

	FState At(double Seconds) const;

	/** Time of a whole round trip, 0 if there is nowhere to go. */
	double RoundTripSeconds() const;

private:
	double Turn(int32 Stop) const;
	double TurnTime(int32 Stop) const;
	double Wait(int32 Stop) const;
	double LegSeconds(int32 Leg) const;
	bool IsSteep(int32 Leg) const;
	double Heading(int32 Leg) const;
};
