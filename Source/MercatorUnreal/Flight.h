#pragma once

#include "Assembly.h"

/**
 * How a ship flies, after Newton: only jets that burn change its speed or turn it, and it keeps both when they stop.
 * Metres, seconds, tons, kN and radians. X is forward, a positive yaw turns X to Y. A ship stays level: it moves in all three directions but turns only around Z.
 */

/** An opening where something is thrown out. The ship is pushed the other way. */
struct FJet
{
	/** In the coordinates of the ship, from the nose. */
	FVector At = FVector::ZeroVector, Out = -FVector::ForwardVector;
	double Radius = 0.8, Force = 0;
	/** An engine of the main drive. They swivel a little, so their push always goes through the centre of mass. */
	bool bMain = false;
};

/** What a ship weighs, where, and which jets it has. */
struct FShipBody
{
	/** One bell of a thruster block: hot gas at 3 km/s. */
	static constexpr double ThrusterForce = 100.0;
	/** Speed of what the main drive throws out: water, very hot. */
	static constexpr double MainExhaust = 50000.0;

	double Mass = 1, Inertia = 1;
	FVector Centre = FVector::ZeroVector;
	TArray<FJet> Jets;

	/** Holds are the parts that are places for containers, Goods what is in them, INDEX_NONE for nothing. Water in tons. */
	static FShipBody Make(const FCatalogue& Catalogue, const FAssembly& Ship, TConstArrayView<int32> Holds, TConstArrayView<int32> Goods, double Water);

	/** The five bells of a thruster block, in metres: four around its foot and one on top, see Tools/make_shapes.py. */
	static TArray<FJet> Bells(const FAssembly& Of, const FPart& P, const FAssembly::FStand& Stand);
	double MainForce() const;
	/** The largest push of the thrusters along an axis of the ship without tilting it, in kN: the weaker one of both ways. */
	FVector Push() const { return MostPush; }
	/** The largest torque to one side without a push, in kNm. */
	double Twist() const { return MostTwist; }

	/**
	 * How strong every thruster burns, 0 to 1, for a push and a torque around Z in the coordinates of the ship. It never lets the ship roll or pitch.
	 * If they are not strong enough, it is as near as possible.
	 */
	TArray<double> Mix(const FVector& Force, double Torque) const;
	/** What burning jets really do. */
	void Sum(TConstArrayView<double> Power, FVector& Force, FVector& Torque) const;

private:
	/** Tries out what the thrusters can do. */
	void Measure();
	FVector MostPush = FVector::ZeroVector;
	double MostTwist = 0;
};

/** Where a ship is and how it moves. */
struct FFlight
{
	/** The centre of mass. */
	FVector Position = FVector::ZeroVector, Velocity = FVector::ZeroVector, Acceleration = FVector::ZeroVector;
	double Yaw = 0, Spin = 0;
	/** How strong every jet burns now, 0 to 1. */
	TArray<double> Power;
	double Water = 0;
	/** What pushed the ship in the last step and is no jet, in kN: the arm of a station. */
	FVector Outside = FVector::ZeroVector;

	FVector Turned(const FVector& InShip) const;
	FVector Back(const FVector& InWorld) const;
	/** The nose of the ship. */
	FVector Nose(const FShipBody& Body) const { return Position - Turned(Body.Centre); }

	/** Valves open and close in a moment, the main drive needs longer. Then the jets push. */
	void Step(const FShipBody& Body, TConstArrayView<double> Wanted, double Seconds, const FVector& Push = FVector::ZeroVector, double Twist = 0);
};

/** Decides which jets burn, so that the ship arrives somewhere and stops there. It only sees where the ship is and how fast. */
struct FAutopilot
{
	/** The part of the possible push that is used to brake. The rest is for mistakes. */
	static constexpr double Careful = 0.5;

	/** How fast it can speed up in this direction of the world without turning, in m/s2. */
	static double Can(const FShipBody& Body, const FFlight& Now, const FVector& Along);
	/** The speed to ask for when the thrusters are too weak for both: first this part of the change, then as much as possible of the other one. */
	static FVector Fit(const FShipBody& Body, const FFlight& Now, const FVector& First, const FVector& Then);
	/** The fastest that it may turn, in radians per second. */
	static constexpr double Turning = 0.04;
	/** Flies to a place with at most this speed and stops there. Yaw is the direction of the nose. Main: how strong the main drive burns. */
	static TArray<double> Fly(const FShipBody& Body, const FFlight& Now, const FVector& To, double Yaw, double Fastest, double Main = 0);
	/** Keeps a speed and a direction. */
	static TArray<double> Keep(const FShipBody& Body, const FFlight& Now, const FVector& Velocity, double Yaw, double Main = 0);

private:
	static TArray<double> Burn(const FShipBody& Body, const FFlight& Now, const FVector& WantedSpeed, double Yaw, double Main);
};
