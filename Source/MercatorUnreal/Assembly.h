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
	/** The names of all lines in a set. */
	FString List(uint8 Lines);
}

/** One kind of component, from Data/components.json. */
struct FComponentType
{
	FString Id, Name, Group;
	FIntVector Size = FIntVector(4);
	/** Tons, empty. */
	double Mass = 0;
	FLinearColor Color = FLinearColor::Gray;
	/** The least number that a ship or a station needs. */
	int32 OnShip = 0, OnStation = 0;
	/** Lines, one bit for each: what it uses, what it makes or stores, and what runs through it to its neighbours. */
	uint8 Needs = 0, Gives = 0, Leads = 0;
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
};

struct FCatalogue
{
	TArray<FComponentType> Types;
	TArray<FGoodType> Goods;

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
	/** What a factory makes, INDEX_NONE for everything else. */
	int32 Makes = INDEX_NONE;
	/** The kind of room behind a window, INDEX_NONE for everything else. */
	int32 Behind = INDEX_NONE;
	/** Tons of water in a balance tank. */
	double Ballast = 0;
	/** Small components that share the space of one container share their connection too. INDEX_NONE for a component alone. */
	int32 Room = INDEX_NONE;
};

/** A group of parts that moves together. The first one stands still, every other one is a ring that turns around the X axis. */
struct FAssemblyFrame
{
	/** Middle on the X axis, in units. */
	int32 X = 0;
	/** How many slots go around, and how far the ceiling is from the axis in units. */
	int32 Slots = 0, Ceiling = 0;
	/** Slots where a spoke arrives. */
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
	struct FBerth { FIntVector Nose; int32 Side = 1; };
	TArray<FBerth> Berths;

	FPart& Add(const FCatalogue& Catalogue, const TCHAR* Id, FIntVector At, int32 Frame = 0, bool bInRing = false);
	/** The same with a size that is turned. */
	FPart& Add(const FCatalogue& Catalogue, const TCHAR* Id, FIntVector At, FIntVector Turned, int32 Frame = 0);

	int32 Count(const FCatalogue& Catalogue, const TCHAR* Id) const;
	TArray<int32> Counts(const FCatalogue& Catalogue) const;
	/** Middle, direction and size (as scale) of a part inside of its frame, in units. */
	FTransform Place(const FPart& Part) const;
	/** Everything, in units, without the ring turning. */
	FBox Bounds() const;
	/** Tons, with cargo and water if it is full. */
	double Mass(const FCatalogue& Catalogue, bool bFull) const;
	/** Centre of mass of one frame in units, seen from the middle of the frame. */
	FVector Balance(const FCatalogue& Catalogue, int32 Frame, bool bFull) const;

	/** The part that a ray meets first, INDEX_NONE if there is none. Angles: how far every frame has turned, in degrees. In units. */
	int32 Hit(const FVector& From, const FVector& Direction, TConstArrayView<double> Angles, double* Distance = nullptr) const;

	/** The lines that arrive at every part. A line starts at the first component that gives it and runs only through components that lead it. */
	TArray<uint8> Served(const FCatalogue& Catalogue) const;

	/** What is wrong with it: parts inside of each other, parts that touch nothing or miss a line, missing components, no balance. Empty is good. */
	TArray<FString> Check(const FCatalogue& Catalogue) const;

private:
	/** For every part the parts that share a side with it, also through the bearing and from a spoke into the ring. */
	TArray<TArray<int32>> Touching(const FCatalogue& Catalogue) const;
	double PartMass(const FCatalogue& Catalogue, const FPart& Part, bool bFull, int32 Tanks) const;
};
