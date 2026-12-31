#pragma once

#include "Flight.h"

/**
 * What keeps a station where it is and its rings in balance. Without the engine. Metres, tons, seconds, kN.
 * All water of a ring is in tanks on its outer rim. Pumps move it, so the centre of mass stays on the axis whatever is used or lost.
 */

/** A tank on the rim, seen along the axis. */
struct FRingTank
{
	/** Its number in FAssembly::Parts. */
	int32 Part = 0;
	FVector2D At = FVector2D::ZeroVector;
	double Water = 0;
};

/** What the sensors of a ring know: how far the centre of mass is beside the axis, and on which side. */
struct FRingBalance
{
	/** Everything except the water in the tanks: tons, and tons times metres. */
	double Mass = 0;
	FVector2D Moment = FVector2D::ZeroVector;
	TArray<FRingTank> Tanks;

	static FRingBalance Make(const FCatalogue& Catalogue, const FAssembly& Station, int32 Frame);
	FVector2D Sum() const;
	double Total() const;
	/** Metres from the axis to the centre of mass. */
	FVector2D Offset() const { return Sum() / FMath::Max(1.0, Total()); }
	/** Moves up to so many tons from the heavy side to the light one. Returns how many it moved. */
	double Pump(double Tons);
	/** Takes water for the people, always where it helps the balance most. Returns what it got. */
	double Use(double Tons);
};

enum class ERing : uint8 { Turning, Braking, Still, Starting };

/** One ring: its balance, and the thrusters at the ends of its spokes that stop it and start it again. */
struct FRingKeeper
{
	/** Farther than this beside the axis the bearing cannot hold the ring any more. */
	static constexpr double Limit = 0.5;
	/** Near enough: then the pumps rest, and a ring may start again. */
	static constexpr double Good = 0.02;
	/** All pumps of a ring together, tons per second. */
	static constexpr double PumpRate = 0.2;
	/** Tons per second that a broken tank loses. */
	static constexpr double LeakRate = 2.0;
	/** Water that one person needs, tons per second: 10 kg a day, the rest is cleaned and used again. */
	static constexpr double PerPerson = 0.010 / 86400;
	/** Speed of the gas of a thruster in m/s, the same as for ships. */
	static constexpr double Exhaust = 3000;

	FRingBalance Balance;
	/** Tons times square metres, and radians per second when everything is normal. */
	double Inertia = 1, Normal = 0;
	/** How fast it turns, 1 is normal. */
	double Speed = 1;
	/** Tons of gas in the bottles. */
	double Gas = 0, FullGas = 0;
	/** The thrusters at the ends of the spokes, five jets each, in the coordinates of the ring before it has turned. */
	TArray<FJet> Jets;
	/** How strong every jet burns, 0 to 1. */
	TArray<double> Power;
	ERing State = ERing::Turning;
	bool bPumping = false;
	/** The tank that is broken, INDEX_NONE for none. */
	int32 Leak = INDEX_NONE;
	double People = 0;

	static FRingKeeper Make(const FCatalogue& Catalogue, const FAssembly& Station, int32 Frame, double People);
	void Step(double Seconds);
	/** Burns jets for so long and uses their gas. The torque around the axis in kNm. */
	double Twist() const;
	/** A tank breaks: the fullest one. */
	void Break();
};

/** All rings of a station, and its drift. */
struct FStationKeeper
{
	/** The thrusters answer when the station drifts faster than this, m/s. */
	static constexpr double Slow = 0.005;
	/** What the uneven gravity of the asteroid leaves over in the orbit, m/s2. */
	static constexpr double Pull = 2e-7;

	TArray<FRingKeeper> Rings;
	/** Tons of the whole station. */
	double Mass = 1;
	/** How fast it moves away from its place, m/s. */
	FVector Drift = FVector::ZeroVector;
	bool bCorrecting = false;

	static FStationKeeper Make(const FCatalogue& Catalogue, const FAssembly& Station, double People);
	/** Push: what the arms of the station get back when they move ships, in kN. Angles: how far every ring has turned, in radians. */
	void Step(double Seconds, const FVector& Push, TConstArrayView<double> Angles);
	/** For the text of the station. */
	FString Tell() const;
};
