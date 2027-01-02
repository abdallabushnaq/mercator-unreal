#pragma once

#include "Factory.h"
#include "Flight.h"
#include "Tug.h"
#include "Talk.h"

/**
 * Ships that come to stations, change their containers and leave again. Without the engine: a test flies whole voyages, and the level only draws what happens here.
 * All places are in metres of the world. The spine of a station is parallel to X, its asteroid is deep below it. Ships come from -X and leave to there.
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
	/** The same places for a tug. */
	TArray<FTugSpot> Spots;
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
	/** Its channels on the radio begin with this: 20 is 21, 22 and so on, one for every lane. */
	int32 Channels = 10;
	/** What it makes and sells. */
	TArray<int32> Makes;
	TArray<FPortBerth> Berths;
	/** So far from the spine reach the piers and the longest ships at the docks, in metres. Farther out a ship may turn and fly sideways. */
	double Clear = 0;
	/** The main drive burns only at smaller X. */
	double Safe = 0;
};

enum class EStage : uint8 { Trading, Waiting, Held, Pushing, Letting, Backing, Leaving, Burning, Away, Braking, Arriving, Berthing, Grabbing, Pulling };

/** One moment of a voyage that has not happened yet. */
struct FPathPoint
{
	FVector At;
	double Time = 0;
	EStage Stage = EStage::Trading;
};

struct FVoyage
{
	/** Hauler Heron; the radio calls it only Heron. */
	FString Name, Called;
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
	/** Seconds in this stage, and until the tugs begin. */
	double Time = 0, Next = 0;
	/** Where the arm of a station holds it, in its own metres. */
	FVector Grip = FVector::ZeroVector;
	/** Where it comes from and goes to, seen from its station. */
	double Course = 0;
	FVector Ahead() const { return FVector(FMath::Cos(Course), FMath::Sin(Course), 0); }
	/** Every way out and every way in has a number, and Flown are the seconds since it began. */
	int32 Leg = 0;
	double Flown = 0;
	/** Where it really was since then, about once a second. */
	TArray<FPathPoint> Trail;
	/** The reactors, 0 is off. A docked ship gets its power from the station. */
	double Reactor = 0;
	/** Its nose has passed the piers, it may turn. */
	bool bOutside = false;
	int32 Containers() const { int32 N = 0; for (int32 G : Goods) N += G != INDEX_NONE; return N; }
	bool IsAway() const { return Stage == EStage::Away; }
	/** What it says to its station, and hears. */
	FTalk Talk;
};

struct FTraffic
{
	/** Speed limits in m/s: on the lane, and when it touches the port. */
	static constexpr double OnLane = 18.0, Touch = 0.15;
	/** The part of the push of the thrusters that is planned for a curve. The rest is for mistakes. */
	static constexpr double Planned = 0.6;
	/** The arm moves a ship so far, with at most this force in kN and this speed. No thruster burns there. */
	static constexpr double ArmWay = 30.0, ArmForce = 200.0, ArmSpeed = 2.0;
	/** Seconds to unfold the arm, and how fast its carriage is. */
	static constexpr double Unfold = 8.0, Carriage = 2.0;
	/** The main drive burns only so far from the station, and ships that arrive fly so much higher than those that leave. A lane is so much higher than the one before it. */
	static constexpr double DriveAway = 1000.0, Higher = 240.0, Storey = 40.0;
	/** Farther than this nobody sees a ship. */
	static constexpr double Far = 40000.0;
	/** So many metres before its gate a ship may begin the curve into its course, and the same for the way in. The wider, the faster, but in still wider ones the lanes come too near each other. */
	static constexpr double Curve = 550.0, CurveIn = 450.0;
	/** The nearest lane is so much farther out than a ship needs to turn. Nearer ones would make it stop in its curve. */
	static constexpr double Room = 220.0;
	/** Seconds to start the reactors, and to fill the tanks at the dock. */
	static constexpr double WarmUp = 45.0, Filling = 60.0;
	/** Seconds far away. A real voyage takes days. */
	static constexpr double Gone = 60.0;
	static constexpr double Tick = 1.0 / 30.0;

	const FCatalogue* Catalogue = nullptr;
	TArray<FPort> Ports;
	TArray<FVoyage> Ships;
	TArray<FTug> Tugs;

	/** Longest is the longest ship that may come, in metres. */
	int32 AddPort(const FStationPlan& Plan, const FAssembly& Station, const FVector& At, double Longest);
	int32 AddShip(const FAssembly& Ship, int32 Port, int32 Berth, double Delay);

	/** Where the stations of Data/designs.json are, in metres. */
	static FVector Place(int32 Station, const FAssembly& A);

	/** Moves everything on, in steps that are always the same, so the speed of time changes nothing. */
	void Advance(double Seconds);
	/** The part of a step that is left, to draw smoothly. */
	double Rest = 0;

	/** Something hits a ship: its speed changes at once, and it spins. An arm that holds it lets go. False for a ship that is at the dock or far away. */
	bool Hit(int32 Ship, const FVector& Speed, double Spin);

	/** Metres from where the drive starts. */
	double Away(const FVoyage& Ship) const { return FVector::Dist2D(Ship.Flight.Position, Gate(Ship)); }
	/** For pictures and tests: goes on until this ship begins this stage, and then some seconds more. */
	bool Skip(int32 Ship, EStage Stage, double More);

	/** The rest of its way until it is far away or docked, calculated with the same physics. It changes nothing. */
	TArray<FPathPoint> Predict(int32 Ship) const;
	/** Metres between a ship and the place where this prediction expects it now. */
	static double Off(const TArray<FPathPoint>& Way, const FVoyage& Ship);
	/** The whole way of this leg: what the ship has really flown, and then this prediction. */
	static TArray<FPathPoint> Whole(const FVoyage& Ship, const TArray<FPathPoint>& Ahead);
	/** Where the arm holds this ship, or would hold it. In the world. */
	static FVector GripAt(const FVoyage& Ship) { return Ship.Flight.Nose(Ship.Body) + Ship.Flight.Turned(Ship.Grip); }

	/** How a container lies on a ship or a pier: its lid looks away from what holds it, and its row runs to the nose or to the spine. In the coordinates of the assembly. */
	static FTugSpot Lid(const FAssembly& A, const FPart& P);
	/** The same for a hold of a docked ship, in metres of the world. */
	FTugSpot HoldSpot(const FVoyage& Ship, int32 Hold) const;

	/** A ship that comes or leaves near its station lights the port with its searchlights. False: they are off. At is in the world. */
	bool Lights(const FVoyage& Ship, FVector& At) const;

	/** Tugs of its dock are not at home yet. The arm does not move before. */
	bool HasTugs(const FVoyage& Ship) const;

	/** One line for the player: what the ship does now. */
	FString Tell(const FVoyage& Ship) const;
	/** What is said now on the frequency of this ship, or was said last, and who says it. */
	FString Words(const FVoyage& Ship) const;
	/** Every lane has a channel of its own, and every station its own ten: Lantern 11 and 12, Halden 21 to 24. Tools/join_voices.py has the same. */
	int32 Channel(const FVoyage& Ship) const;
	/** The hour of the day, for "Good morning". */
	int32 Hour = 8;
	FString Speaker(const FVoyage& Ship) const;
	/** Metres above the lane of its dock. */
	double AboveLane(const FVoyage& Ship) const { return Ship.Flight.Position.Z - Gate(Ship).Z; }

private:
	void Step();
	void Trade(int32 Index);
	/** A new stage has begun: what there is to say about it. */
	static void Talk(FVoyage& Ship, EStage Before);
	/** The numbers for what is said now. */
	void Measure(FVoyage& Ship) const;
	/** A call has begun: chooses a sentence that is true, puts in the numbers and perhaps a hesitation. */
	void Speak(FVoyage& Ship) const;
	/** One part of a sentence with its numbers, in words. */
	FString Filled(const FVoyage& Ship, const FString& Part) const;
	void Restock(FPort& Port, FPortBerth& Berth);
	void Fly(int32 Index);
	/** The arm moves the ship towards To. When it lets go there the ship keeps its speed, else it rests there. True when it is there. */
	bool ByArm(FVoyage& Ship, const FVector& To, double Yaw, bool bLetGo);
	/** The speed at which the arm catches a ship. The arm can stop it before the port. */
	static double Catch(const FVoyage& Ship);
	/** The speed at the gate: a heavy ship needs a wide curve into its course, so it flies slower. */
	double AtGate(const FVoyage& Ship, bool bComes) const;
	/** The way that it needs to turn its speed from the lane to its course, for 1 m/s. */
	static double Bend(const FVoyage& Ship);
	/** Metres from the spine, on the side of its berth. */
	double Out(const FVoyage& Ship) const { const FPort& P = Ports[Ship.Port]; return (Ship.Flight.Position.Y - P.At.Y) * P.Berths[Ship.Berth].Side; }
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
	/** Finds work for a tug that waits, or sends it home. */
	void Direct(FTug& Tug);
	bool Order(FTug& Tug, int32 Ship, bool bToShip);
	/** Lets it fly on the shortest way on which it meets no other tug. False if there is none now. */
	bool Send(FTug& Tug, const FTugSpot& To, bool bLoaded);
	/** Out of the row, above or below everything, and into the other row. */
	TArray<FTugWay> Roads(const FTug& Tug, const FTugSpot& To, bool bLoaded) const;
};
