#pragma once

#include "Factory.h"
#include "Flight.h"

/**
 * Ships that come to stations, change their containers and leave again. Without the engine: a test flies whole voyages, and the level only draws what happens here.
 * All places are in metres of the world. The spine of a station is parallel to X, its asteroid is at the end of -X, so ships come from there and leave there.
 */

/** One side of a harbour berth: where a ship lies, and the places for containers on its pier. */
struct FPortBerth
{
	FVector Nose = FVector::ZeroVector;
	/** The station is at the other side of the ship: +1 if the berth is at +Y of the spine. */
	int32 Side = 1;
	/** Places on the pier: which part of the station, where, whether it hangs below the pier, and what is there. INDEX_NONE is nothing. */
	TArray<int32> Parts;
	TArray<FVector> At;
	TArray<bool> bLow;
	TArray<int32> Goods;
	/** Somebody is bringing or taking a container. */
	TArray<bool> bTaken;
	/** So many containers for sale the station keeps here. */
	int32 Usual = 0;
	double Restock = 0;
	/** The arm: its carriage runs along the pier at this X, now it is at ArmBase, and the arm is folded (0) or holds a ship (1). */
	double ArmX = 0, ArmBase = 0, ArmOut = 0;
	/** Y of the lane that belongs only to this berth. It runs parallel to the spine, so the jet of a drive never hits the station. */
	double Lane = 0;
	/** So many metres its lane is above the docks. */
	double Up = 0;
	double Yaw() const { return Side > 0 ? -UE_DOUBLE_HALF_PI : UE_DOUBLE_HALF_PI; }
};

struct FPort
{
	FString Name;
	FVector At = FVector::ZeroVector;
	/** What it makes and sells. */
	TArray<int32> Makes;
	TArray<FPortBerth> Berths;
	/** The main drive burns only at smaller X. */
	double Safe = 0;
};

enum class EStage : uint8 { Trading, Waiting, Held, Pushing, Letting, Backing, Turning, Leaving, Burning, Away, Braking, Arriving, TurningIn, Berthing, Grabbing, Pulling };

/** One moment of a voyage that has not happened yet. */
struct FPathPoint
{
	FVector At;
	double Time = 0;
	EStage Stage = EStage::Trading;
};

/** A container on its way between a ship and a pier. */
struct FMove
{
	int32 Ship = 0, Good = 0, Hold = 0, Place = 0;
	/** Every one has another number. */
	int32 Number = 0;
	bool bToShip = false;
	TArray<FVector> Way;
	double Length = 0, Time = 0, Seconds = 1;
	FVector Where() const;
	/** 0 at the start and 1 at the end. */
	double Done() const;
};

struct FVoyage
{
	FString Name;
	FAssembly Assembly;
	/** The parts that are places for containers, and what is in them. */
	TArray<int32> Holds;
	TArray<int32> Goods;
	TArray<bool> bTaken;
	/** What it brings from far away: one good for every place. */
	TArray<int32> Brings;
	int32 Port = 0, Berth = 0;
	EStage Stage = EStage::Trading;
	FShipBody Body;
	FFlight Flight;
	double FullWater = 0;
	/** Seconds in this stage, and until the next container. */
	double Time = 0, Next = 0;
	/** Where the arm of a station holds it, in its own metres. */
	FVector Grip = FVector::ZeroVector;
	/** Where it comes from and goes to, seen from its station. */
	double Course = 0;
	FVector Ahead() const { return FVector(FMath::Cos(Course), FMath::Sin(Course), 0); }
	/** Every way out and every way in has a number, and Flown are the seconds since it began. */
	int32 Leg = 0;
	double Flown = 0;
	/** The reactors, 0 is off. A docked ship gets its power from the station. */
	double Reactor = 0;
	int32 Containers() const { int32 N = 0; for (int32 G : Goods) N += G != INDEX_NONE; return N; }
	bool IsAway() const { return Stage == EStage::Away; }
};

struct FTraffic
{
	/** Speed limits in m/s: beside the station, on the lane, and when it touches the port. */
	static constexpr double Slow = 3.0, OnLane = 8.0, Touch = 0.15;
	/** The arm moves a ship so far, with at most this force in kN and this speed. No thruster burns there. */
	static constexpr double ArmWay = 30.0, ArmForce = 200.0, ArmSpeed = 0.8;
	/** Seconds to unfold the arm, and how fast its carriage is. */
	static constexpr double Unfold = 8.0, Carriage = 2.0;
	/** The main drive burns only so far from the asteroid, and ships that arrive fly so much higher than those that leave. A lane is so much higher than the one before it. */
	static constexpr double DriveAway = 1000.0, Higher = 240.0, Storey = 40.0;
	/** Farther than this nobody sees a ship. */
	static constexpr double Far = 40000.0;
	/** With this speed a ship that arrives switches off the drive. */
	static constexpr double Entry = 4.0;
	/** So many metres before its gate a ship may begin the curve into its course. */
	static constexpr double Curve = 200.0;
	/** Seconds to start the reactors, and between two containers. */
	static constexpr double WarmUp = 45.0, PerContainer = 4.0;
	/** Seconds far away. A real voyage takes days. */
	static constexpr double Gone = 60.0;
	static constexpr double Tick = 1.0 / 30.0;

	const FCatalogue* Catalogue = nullptr;
	TArray<FPort> Ports;
	TArray<FVoyage> Ships;
	TArray<FMove> Moves;

	/** Longest is the longest ship that may come, Rock how far the asteroid reaches from At to -X, both in metres. */
	int32 AddPort(const FStationPlan& Plan, const FAssembly& Station, const FVector& At, double Longest, double Rock);
	int32 AddShip(const FAssembly& Ship, int32 Port, int32 Berth, double Delay);

	/** Where the stations of Data/designs.json are, and how large their asteroids. In metres. */
	static FVector Place(int32 Station, const FAssembly& A);
	static double Rock(const FStationPlan& Plan) { return 40 + 0.6 * FMath::Sqrt((double)Plan.People); }

	/** Moves everything on, in steps that are always the same, so the speed of time changes nothing. */
	void Advance(double Seconds);
	/** The part of a step that is left, to draw smoothly. */
	double Rest = 0;

	/** Metres from where the drive starts. */
	double Away(const FVoyage& Ship) const { return FVector::Dist2D(Ship.Flight.Position, Gate(Ship)); }
	/** For pictures and tests: goes on until this ship begins this stage, and then some seconds more. */
	bool Skip(int32 Ship, EStage Stage, double More);

	/** The rest of its way until it is far away or docked, calculated with the same physics. It changes nothing. */
	TArray<FPathPoint> Predict(int32 Ship) const;
	/** Where the arm holds this ship, or would hold it. In the world. */
	static FVector GripAt(const FVoyage& Ship) { return Ship.Flight.Nose(Ship.Body) + Ship.Flight.Turned(Ship.Grip); }

	/** One line for the player: what the ship does now. */
	FString Tell(const FVoyage& Ship) const;

private:
	void Step();
	void Trade(int32 Index);
	void Restock(FPort& Port, FPortBerth& Berth);
	void Fly(int32 Index);
	/** The arm pushes until the ship rests at To. True when it does. */
	bool ByArm(FVoyage& Ship, const FVector& To, double Yaw);
	/** Moves the arm of its berth. True when it is where it should be: holds the ship, or is folded. */
	bool MoveArm(FVoyage& Ship);
	void Go(FVoyage& Ship, EStage Stage) { Ship.Stage = Stage; Ship.Time = 0; }
	/** Weighs the ship again and keeps its nose where it is. */
	void Weigh(FVoyage& Ship);
	FVector DockedCentre(const FVoyage& Ship) const;
	/** Where the drive starts, and near which it stops when the ship comes back. */
	FVector Gate(const FVoyage& Ship) const;
	/** The speed that keeps it on the line from its gate in the direction of its course, Along m/s outwards and Up metres above the gate. */
	FVector OnCourse(const FVoyage& Ship, double Along, double Up) const;
	/** Where the arm takes over. */
	FVector HoldCentre(const FVoyage& Ship) const;
	int32 Moved = 0;
	void StartMove(int32 Ship, bool bToShip, int32 Hold, int32 Place);
};
