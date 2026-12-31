#pragma once

#include "Flight.h"

/**
 * A cargo tug: a flat machine that holds one container at its lid. Without the engine.
 * Its own coordinates: the lid is the plane Z = 0, +Z looks away from the container, and X runs along the row in which containers stand.
 * It has four small thrusters at each of its four corners, beside the container, so that it can push and turn to all sides while it carries one.
 * Newton's laws move it: only its jets change its speed and its spin, and near the rows, where no jet may burn, the clamp that pushes it off and the clamp that catches it.
 */

/** A place for a container or for a tug: where its lid is, which way the lid looks, and which way the row runs. */
struct FTugSpot
{
	FVector At = FVector::ZeroVector, Out = FVector::UpVector, Row = FVector::RightVector;
	FQuat Turn() const { return FRotationMatrix::MakeFromZX(Out, Row).ToQuat(); }
};

/** What has to be moved: a tug alone, or with a container. */
struct FTugBody
{
	double Mass = 1;
	/** The centre of mass and how hard it is to turn around the three axes. */
	FVector Centre = FVector::ZeroVector, Inertia = FVector::OneVector;
	/** Tons of gas in its bottles and of what it carries. */
	static FTugBody Make(double Gas, double Load);
	/** How strong every jet burns for this force in kN and this torque in kNm. If that is too much, all of them burn less, so the directions stay right. */
	TStaticArray<double, 16> Mix(const FVector& Force, const FVector& Torque) const;
	/** What these jets really do. */
	void Sum(const TStaticArray<double, 16>& Power, FVector& Force, FVector& Torque) const;
};

/** A straight part of a way. It may begin and end with a drift without any jet; between them the tug speeds up, flies and brakes. */
struct FTugLeg
{
	FVector Way = FVector::ForwardVector;
	double Length = 0, Begins = 0;
	/** Metres of drift at the start and at the end. */
	double Drift = 0, Glide = 0;
	double Fast = 0, Hard = 1;
	/** Seconds: of each drift, to speed up, to fly and to brake. */
	double T[5] = {};
	void Plan(double Most);
	double Seconds() const { return T[0] + T[1] + T[2] + T[3] + T[4]; }
	/** Metres, m/s and m/s2 at this moment. */
	FVector At(double Time) const;
	bool operator==(const FTugLeg&) const = default;
};

/** Where a tug wants to be at every moment. */
struct FTugWay
{
	FTugSpot From, To;
	FTugBody Body;
	TArray<FTugLeg> Legs;
	/** It turns around its row by this angle. */
	double Angle = 0, TurnBegins = 0, TurnTakes = 1, Seconds = 0;
	bool bLoaded = false;

	/** Through these points; the first and the last leg are those out of the row and into it. The points are places of the lid. */
	static FTugWay Plan(const FTugSpot& From, const FTugSpot& To, TConstArrayView<FVector> Corners, double Gas, bool bLoaded);
	struct FWish
	{
		/** The centre of mass. Spin and Twist are around its own X. */
		FVector At, Speed, Push;
		FQuat Turn;
		double Spin = 0, Twist = 0;
		/** Too near to the rows: no jet may burn. */
		bool bQuiet = false;
	};
	FWish Wish(double Time) const;
	/** The gas in tons that this way needs, about. */
	double Needs() const;
};

struct FTug
{
	/** Tons: empty, gas when it is full, and when it has to go home. Full is enough for four containers in one go. */
	static constexpr double Dry = 3.0, Full = 3.6, Low = 1.0;
	/** kN of one jet and m/s of its gas. It burns hydrogen and oxygen, like the thrusters of a ship. */
	static constexpr double Force = 18.0, Exhaust = 3000.0;
	/** Metres from the middle to the jets, and their height above the lid. A container ends at 2.75 m. */
	static constexpr double Corner = 3.5, High = 1.0, Bell = 0.24;
	/** The middle of a container is so far below its lid. */
	static constexpr double Half = 2.75;
	/** A clamp pushes it off with this speed and another one catches it with the same speed, m/s. */
	static constexpr double Kick = 1.2;
	/** So many metres from its place no jet burns: a container has to be out of its row, a tug only away from the lids. */
	static constexpr double Quiet = 6.5, QuietAlone = 3.0;
	/** m/s and m/s2, with a container and without. */
	static constexpr double Fast = 5.0, Hard = 0.42, FastAlone = 7.0, HardAlone = 1.1;
	/** Tons of gas in a second from the pier, and seconds to lock or to open its hooks. */
	static constexpr double Fill = 0.2, Lock = 1.5;

	/** The jets: for every corner one to its side along X, one along Y, one away from the container and one past it. */
	static const TStaticArray<FJet, 16>& Jets();
	/** Where a tug is, for the question who touches whom: its lid, where that looks, and whether there is a container. */
	struct FPose { FVector At, Out; bool bLoaded = false; };
	/** Two tugs would come nearer than so many metres. A resting tug is 1.4 m away from the containers beside its dock, they must not count. All of them turn only around Y, along which the rows run. */
	static bool TooNear(const FPose& A, const FPose& B, double Free = 1.2);
	static FPose Sits(const FTugSpot& S, bool bLoaded) { return {S.At, S.Out, bLoaded}; }

	int32 Port = 0, Berth = 0, Part = 0;
	FTugSpot Home;
	/** Where it sits, or where it is going to. */
	FTugSpot Spot;
	enum class EDoes : uint8 { Rests, Flies } Does = EDoes::Rests;
	bool bHome = true;
	/** Seconds until its hooks are ready, and since it wants to start and cannot. */
	double Wait = 0, Stuck = 0;
	double Gas = Full;

	/** Its order: bring a container from the ship to the pier or back. Good is what it carries, or INDEX_NONE. */
	int32 Good = INDEX_NONE, Hold = INDEX_NONE, Place = INDEX_NONE, Ship = INDEX_NONE;
	bool bToShip = false, bOrder = false;
	/** Its container is out of the row, the place that it has left can be used again. */
	bool bOut = false;
	/** It has brought something and still sits on it. */
	bool bOnShip = false;
	int32 On = INDEX_NONE;

	FTugWay Way;
	double Time = 0;
	FVector Position = FVector::ZeroVector, Velocity = FVector::ZeroVector, Spin = FVector::ZeroVector;
	FQuat Turn = FQuat::Identity;
	TStaticArray<double, 16> Power{InPlace, 0.0};
	/** How far from its place and how fast it was when the last clamp caught it, in metres, radians and m/s. */
	double Missed = 0, Tilted = 0, Touched = 0;

	bool Flies() const { return Does == EDoes::Flies; }
	/** Its lid. */
	FVector Lid() const { return Flies() ? Position - Turn.RotateVector(Way.Body.Centre) : Spot.At; }
	FQuat Facing() const { return Flies() ? Turn : Spot.Turn(); }
	/** Where it is in so many seconds. */
	FPose Pose(double Later) const;
	void Start(const FTugWay& NewWay);
	/** One step of its flight. True when a clamp has caught it. */
	bool Step(double Seconds);
};
