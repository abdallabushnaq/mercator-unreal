#pragma once

#include "CoreMinimal.h"

/**
 * Ships and stations are made of components, and every component is a box on a grid. Nothing here knows how it is drawn.
 * One unit is a quarter of a container, 1.375 m. X is forward for a ship, and along the spine for a station.
 */
namespace MercatorGrid
{
	inline constexpr int32 Cell = 4;          // one container
	inline constexpr double Metres = 1.375;   // one unit
}

/** What runs through beams, passages and spokes. */
namespace MercatorLines
{
	inline const TCHAR* const Names[] = {TEXT("power"), TEXT("water"), TEXT("air"), TEXT("fuel"), TEXT("gas"), TEXT("cooling")};
	inline constexpr int32 Num = UE_ARRAY_COUNT(Names);
	/** What gets over the bearing of a ring: only power, through sliding contacts. No turning seal holds water, gas, cooling or even air for years. People cross in a closed cabin. */
	inline constexpr uint8 Crossing = 1 << 0;
	/** The names of all lines in a set. */
	FString List(uint8 Lines);
}

/** One kind of component, from Data/components.json. */
struct FComponentType
{
	FString Id, Name, Group;
	/** What the encyclopedia says about it. */
	FString About;
	/** To talk about it. It never changes and is never used again. */
	int32 Number = 0;
	/** A: nothing works without it, B: probably important soon, C: not known when. */
	FString Category = TEXT("A");
	FIntVector Size = FIntVector(4);
	/** Tons, empty. */
	double Mass = 0;
	FLinearColor Color = FLinearColor::Gray;
	/** The least number that a ship or a station needs. */
	int32 OnShip = 0, OnStation = 0;
	/** Lines, one bit for each: what it uses, what it makes or stores, and what runs through it to its neighbours. */
	uint8 Needs = 0, Gives = 0, Leads = 0;
	/** How it stands on what holds it: a thin plate lies flat on it, except with bEdge, and bLong lies along it. */
	bool bEdge = false, bLong = false;
	/** It is put together from pieces, and its neighbours decide which: frame, tube, home, dark, grow, shield. bridge has its own shape. Empty for everything else. */
	FString Look;
	/** People can go in. */
	bool bWalk = false;
	/** An eighth of a block. It passes every line on to others like it, so they can be grouped freely. */
	bool bJoins = false;
};

/** Something that is traded, from Data/goods.json. */
struct FGoodType
{
	FString Name;
	FLinearColor Color = FLinearColor::Gray;
	/** So many people use one container in FFactory::Reserve days, 0 if people do not use it themselves. */
	int32 People = 0;
	/** What a factory needs to make it. Empty: it comes from greenhouse, ice melter, mine or refinery. */
	TArray<int32> From;
	/** Liquid or gas: it travels in tank containers. */
	bool bTank = false;
};

struct FCatalogue
{
	TArray<FComponentType> Types;
	/** The categories that the factory uses. The others stay in the catalogue and wait. */
	FString Build = TEXT("ABC");
	bool Builds(int32 Type) const { return Build.Contains(Types[Type].Category); }
	TArray<FGoodType> Goods;
	/** Lines that nothing on a ship or on a station gives yet, because all components that do so wait. Nobody can miss them. */
	uint8 Waiting(bool bStation) const;

	/** The number of a good. */
	int32 FindGood(const FString& Name) const;

	/** The number of a component. A name that does not exist is a mistake in the program. */
	int32 Find(const TCHAR* Id) const;
	static FCatalogue FromJson(const FString& Text);
	static FCatalogue Load();
};

/** One component at its place. */
struct FPart
{
	int32 Type = 0;
	/** The corner with the smallest numbers, and the size, which may be turned. */
	FIntVector At = FIntVector::ZeroValue, Size = FIntVector(4);
	int32 Frame = 0;
	/** In the living ring X is along the axis, Y goes around (4 units are one slot) and Z is outwards from the ceiling. */
	bool bInRing = false;
	/** What is in a container, INDEX_NONE for everything else. */
	int32 Good = INDEX_NONE;
	/** A place for a container on the pier of this berth. Ships bring and take what is there. */
	int32 Berth = INDEX_NONE;
	/** The place is empty now: it has no mass and nobody sees anything. */
	bool bGone = false;
	/** A container, or the free place for one. */
	bool IsCargo() const { return Good != INDEX_NONE || bGone; }
	/** What a factory makes, INDEX_NONE for everything else. */
	int32 Makes = INDEX_NONE;
	/** Where a lamp shines, in the grid of the station. Zero for everything else. */
	FVector Aim = FVector::ZeroVector;
	/** The shape is turned around, so that what leans to +X leans to -X. */
	bool bTurned = false;
	/** Tons of water in a tank on the rim of a ring. */
	double Ballast = 0;
	/** Small components that share the space of one container share their connection too. INDEX_NONE for a component alone. */
	int32 Room = INDEX_NONE;
};

/** A group of parts that moves together. The first one stands still, every other one is a ring that turns around the X axis. */
struct FAssemblyFrame
{
	/** Middle on the X axis, in units. */
	int32 X = 0;
	/**
	 * A ring is made of straight parts with a connector before each of them. Inside of a part the blocks touch each other, the connector takes the whole angle.
	 * How many parts go around, how many cells one has, and how far the ceiling is from the axis in the middle of a part, in units.
	 */
	int32 Straight = 0, Cells = 0, Ceiling = 0;
	/** Slots of the grid that goes around: the first one of every part is its connector. */
	int32 Slots() const { return Straight * (Cells + 1); }
	bool IsConnector(int32 Slot) const { return Slot % (Cells + 1) == 0; }
	/** The angle of one part, in radians. The middle of part 0 is at angle 0, its connector half a part before. */
	double Turn() const { return UE_DOUBLE_TWO_PI / Straight; }
	/** Where a connector meets its part, at a height below the ceiling: X is half of its width, Y is the distance from the axis, in units. */
	FVector2D Edge(double Height) const;
	/** Slots where a spoke arrives: always the middle of a part. */
	TArray<int32> Spokes;
	double TurnsPerMinute = 0;
	/** Weight on the floor, 1 is Earth. */
	double Gravity = 0;
};

struct FAssembly
{
	FString Name;
	bool bStation = false;
	TArray<FPart> Parts;
	TArray<FAssemblyFrame> Frames = {FAssemblyFrame()};

	/** Tons of water in the tanks and of cargo in every container. */
	double Water = 0;
	static constexpr double CargoTons = 50.0;

	/** Where ships dock: the place of the nose and the direction to the spine, +1 or -1 on Y. Only stations. */
	struct FBerth
	{
		FIntVector Nose;
		int32 Side = 1;
		/** The middle of the top of the last cell of its pier, there its number is painted. In units. */
		FVector Plate = FVector::ZeroVector;
	};
	TArray<FBerth> Berths;

	FPart& Add(const FCatalogue& Catalogue, const TCHAR* Id, FIntVector At, int32 Frame = 0, bool bInRing = false);
	/** The same with a size that is turned. */
	FPart& Add(const FCatalogue& Catalogue, const TCHAR* Id, FIntVector At, FIntVector Turned, int32 Frame = 0);

	int32 Count(const FCatalogue& Catalogue, const TCHAR* Id) const;
	TArray<int32> Counts(const FCatalogue& Catalogue) const;
	/** Middle, direction and size (as scale) of a part inside of its frame, in units. */
	FTransform Place(const FPart& Part) const;
	/**
	 * For every beam the direction in which it runs: 0 is X, 1 is Y, 2 is Z, INDEX_NONE for everything else. It is the direction of the longest row of beams
	 * that it belongs to, so a pier ends at the spine and does not cut through it.
	 * A single beam points to the beam that it touches.
	 */
	TArray<int32> Runs(const FCatalogue& Catalogue) const;
	/** How a part stands: Out is the way from what holds it to the free side, Run is along the beam. Both are axes of the grid of the part, 0 to 2. */
	struct FStand
	{
		int32 Out = 2, Way = 1, Run = 0;
		/** How good the holder is: 4 a beam, 3 something else that leads all lines, 2 some lines, 1 anything, 0 nothing. */
		int32 Holder = 0;
	};
	/** For every part. Tools/make_shapes.py has the same rule for the size of the shapes. */
	TArray<FStand> Stands(const FCatalogue& Catalogue) const;
	/** Turns a shape that stands on its foot, Z out and X along the beam, to its place. */
	FTransform Place(const FPart& P, const FStand& Stand) const;
	/** Where the ceiling of a room is: a ship pushes its people towards the drive, always, because it turns around to brake. In a ring down is outwards. */
	FVector Up(const FPart& P) const;
	/** A room as people stand in it: Z is up and X looks away from what holds it. */
	FTransform Upright(const FPart& P, const FStand& Stand) const;
	/** One piece of a block, Models/piece_<Shape>.glb, at the middle of its part, in units. */
	struct FPiece { int32 Part; FString Shape; FTransform At; };
	/** All pieces of beams, passages, rooms and small components. The neighbours of a block decide which ones it gets, see Pieces.cpp. */
	TArray<FPiece> Pieces(const FCatalogue& Catalogue) const;
	/** Whether nothing is attached to a side of a part: axis 0 to 2, and -1 or 1. There is room for labels and small things. */
	bool IsFree(int32 Part, int32 Axis, int32 Way) const;
	/** Turns a model that lies along X into a direction of Runs. */
	static FQuat Along(int32 Axis);
	/** Everything, in units, without the ring turning. */
	FBox Bounds() const;
	/** Tons, with cargo and water if it is full. */
	double Mass(const FCatalogue& Catalogue, bool bFull) const;
	/** Centre of mass of one frame in units, seen from the middle of the frame. */
	FVector Balance(const FCatalogue& Catalogue, int32 Frame, bool bFull) const;

	/** The part that a ray meets first, INDEX_NONE if there is none. Angles: how far every frame has turned, in degrees. In units. */
	int32 Hit(const FVector& From, const FVector& Direction, TConstArrayView<double> Angles, double* Distance = nullptr) const;

	/** The lines that arrive at every part. A line starts at the first component that gives it, in the part that stands still and in every ring, and runs only through components that lead it. */
	TArray<uint8> Served(const FCatalogue& Catalogue) const;

	/** What is wrong with it: parts inside of each other, parts that touch nothing or miss a line, missing components, no balance. Empty is good. */
	TArray<FString> Check(const FCatalogue& Catalogue) const;

private:
	/** For every part the parts that share a side with it, also through the bearing and from a spoke into the ring. */
	TArray<TArray<int32>> Touching(const FCatalogue& Catalogue) const;
	/** The direction of an axis of the grid before a ring is turned. */
	static FVector Axis(const FPart& P, int32 A);
	double PartMass(const FCatalogue& Catalogue, const FPart& Part, bool bFull, int32 Tanks) const;
};
