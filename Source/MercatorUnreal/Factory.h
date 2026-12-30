#pragma once

#include "Assembly.h"

/** What a ship must be able to do. */
struct FShipPlan
{
	FString Name;
	int32 Containers = 20, Crew = 4, Passengers = 0;
	/** Containers of every good. */
	TArray<int32> Cargo;
};

/** What a station must be able to do. */
struct FStationPlan
{
	FString Name;
	int32 People = 1000;
	/** The part of its own food that it grows. */
	double Food = 1.0;
	int32 Berths = 4;
	/** Length of a pier in containers. */
	int32 Pier = 26;
	/** Its asteroid has ice. */
	bool bIce = false;
	TArray<int32> Stock;
	/** Names of the ships that lie at the berths. */
	TArray<FString> Docked;
};

struct FDesigns
{
	TArray<FShipPlan> Ships;
	TArray<FStationPlan> Stations;
	static FDesigns Load();
};

/**
 * Builds ships and stations. A plan says what it must be able to do, the factory works in three steps:
 * 1. the bill: which components does that need, 2. the arrangement: rules that put slice after slice along the axis,
 * 3. the check, see FAssembly::Check. The same plan always gives the same result.
 */
struct FFactory
{
	const FCatalogue& Catalogue;

	FAssembly Ship(const FShipPlan& Plan) const;
	FAssembly Station(const FStationPlan& Plan) const;

	/** A drive engine can move this many tons, with water and cargo. */
	static constexpr double TonsPerEngine = 300.0;
	/** Water for speeding up and braking, for every ton that arrives: 10 km/s twice with 50 km/s exhaust. */
	static double WaterPerTon() { return FMath::Exp(0.4) - 1.0; }
	static constexpr double WaterInTank = 130.0;
	static constexpr double ThrustPerEngine = 40.0;  // kN: 1 GW at 50 km/s
	/** Weight in the living rings, 1 is Earth. */
	static constexpr double RingWeight = 0.5;
	/** Turns per minute. Only the small ring of an outpost is that fast. */
	static constexpr double FastestRing = 1.8;
	/** A ring is never filled more than this, so that a station can grow. */
	static constexpr double RingFilled = 0.75;
	/** Cells between two rings, about 100 m: whoever looks out of a window sees the neighbour as a distant row of lights. */
	static constexpr int32 BetweenRings = 18;
	/** Distance of two ships at the docks, and half the width of the widest ship. In units. */
	static constexpr int32 BerthPitch = 52, HalfShip = 18;

	/** Metres per second squared at the start of a trip. */
	double Acceleration(const FAssembly& Ship) const;
};
