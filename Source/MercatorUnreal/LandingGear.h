#pragma once

#include "CoreMinimal.h"

/**
 * The hydraulic legs of the hauler, all lengths in cm. The numbers come from its design, see Design/Cargo_Hauler_joints.json.
 * A leg is described by one number: how far the piston is pushed in. 0 is fully extended, as in flight.
 */
struct FLandingGear
{
	/** Pushed in when the ship stands with half of its cargo. Then its origin is on the ground. */
	static constexpr double Standing = 60.13;
	static constexpr double Longest = 120.27;
	/** Deepest point of the landing and of the rebound after it. */
	static constexpr double Deepest = 105.0;
	static constexpr double Rebound = 50.0;
	/** Seconds for: compress, rebound, settle. */
	static constexpr double CompressSeconds = 0.35;
	static constexpr double ReboundSeconds = 0.5;
	static constexpr double SettleSeconds = 0.6;
	/** Speed in cm/s with which the feet touch the ground. */
	static constexpr double TouchSpeed = 250.0;

	/** A full ship pushes its legs in deeper than an empty one. Load is 0 to 1, the result is 1 with half of the cargo. */
	static double Weight(double Load) { return 0.86 + 0.28 * FMath::Clamp(Load, 0.0, 1.0); }

	/** How far the pistons are pushed in, this long after the feet have touched the ground. */
	static double Piston(double Seconds, double Load)
	{
		const double W = Weight(Load);
		if (Seconds <= 0.0)
			return 0.0;
		if (Seconds < CompressSeconds)
		{
			// starts with the speed of the ship, stops at the deepest point
			const double T = Seconds / CompressSeconds;
			return FMath::CubicInterp(0.0, TouchSpeed * CompressSeconds, Deepest * W, 0.0, T);
		}
		Seconds -= CompressSeconds;
		if (Seconds < ReboundSeconds)
			return W * FMath::InterpEaseInOut(Deepest, Rebound, Seconds / ReboundSeconds, 2.0);
		Seconds -= ReboundSeconds;
		if (Seconds < SettleSeconds)
			return W * FMath::InterpEaseInOut(Rebound, Standing, Seconds / SettleSeconds, 2.0);
		return W * Standing;
	}

	/** Height of the origin of the ship above the ground while the feet are on it. */
	static double Height(double Piston) { return Standing - Piston; }

	/** The other way around: what the pistons do if the ship is at this height. In the air they are extended. */
	static double PistonAt(double Height) { return FMath::Clamp(Standing - Height, 0.0, Longest); }

	/** Pitch in degrees of the upper half of the front brace. The lower half turns by -2 times as much, the back brace the other way. */
	static double Brace(double Piston) { return FMath::RadiansToDegrees(FMath::Acos((324.13 - Piston) / 353.47)) - 23.51; }
};
