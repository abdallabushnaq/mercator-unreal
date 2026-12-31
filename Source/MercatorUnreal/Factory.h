#pragma once

#include "Assembly.h"

/** What a ship must be able to do. */
struct FShipPlan
{
	FString Name;
	int32 Containers = 20, Crew = 4, Passengers = 0;
	/** Containers of every good. */
	TArray<int32> Cargo;
	/** Blocks of thrusters: 4, or 8 for a heavy ship. */
	int32 Thrusters = 4;
};

/** What a station must be able to do. */
struct FStationPlan
{
	FString Name;
	int32 People = 1000;
	/** Colour of the dust from its asteroid, and how thick it is. */
	FLinearColor Dust = FLinearColor(1.0f, 0.95f, 0.88f);
	double Thick = 1;
	/** The asteroid below it. It is small, so it has only a designation as today: the year of its discovery, a letter for the half of the month, and letters and digits in the order they were found. */
	FString AsteroidName;
	/** Its diameter in metres, and its colour. */
	double AsteroidSize = 2000;
	FLinearColor AsteroidColour = FLinearColor(0.05f, 0.045f, 0.04f);
	/** The part of its own food that it grows. */
	double Food = 1.0;
	int32 Berths = 4;
	/** Length of a pier in containers. */
	int32 Pier = 26;
	/** Its asteroid has ice. */
	bool bIce = false;
	/** The names of the goods that it makes for sale. */
	TArray<FString> Makes;
	/** Names of the ships that lie at the berths. */
	TArray<FString> Docked;
};

/** What a station keeps, in containers of every good, and its water. */
struct FStores
{
	/** For sale on the piers, near the ships. */
	TArray<int32> Sale;
	/** For its own people. On the outer rim of the rings, because nothing but power gets over the bearing. */
	TArray<int32> Own;
	/** What refineries and factories work with. They stand still, so it is in the racks below the spine. */
	TArray<int32> Work;
	/** Water tanks for the people, on the rings, and for the ships, on the spine. */
	int32 PeopleTanks = 0, ShipTanks = 0;
	int32 Containers() const { int32 N = 0; for (int32 I : Sale) N += I; for (int32 I : Own) N += I; for (int32 I : Work) N += I; return N; }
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

	/** What a ship or station has of energy: kW from the reactors and from the sun, and MWh in the batteries. */
	struct FEnergy { double Reactors = 0, Sun = 0, Stored = 0; };
	FEnergy Energy(const FAssembly& A) const;
	static constexpr double ReactorKilowatts = 5000.0;
	/** One solar panel: 30 m2, a fifth of the light at Earth, half of it becomes power, and the sun shines on it from the side. */
	static constexpr double PanelKilowatts = 2.0;
	/** One battery of 5 t, half a kWh for every kg. */
	static constexpr double BatteryMegawattHours = 2.5;
	/** What a person needs to stay alive: air, water, some light and heat, the radio. The sun gives that when all reactors are off. */
	static constexpr double AliveKilowatts = 0.2;
	/** What a person needs for a normal life, without the lamps over the plants. */
	static constexpr double LifeKilowatts = 2.0;
	/** Hours that the batteries keep everybody alive when neither reactor nor sun gives power, and hours of normal life from those in a ring when its bearing gives none. */
	static constexpr double AliveHours = 72.0, RingHours = 24.0;

	FAssembly Ship(const FShipPlan& Plan) const;
	FAssembly Station(const FStationPlan& Plan) const;
	/** The rule how much a station has to store. */
	FStores Stores(const FStationPlan& Plan) const;
	/** Refineries and factories of a station. */
	static int32 Refineries(const FStationPlan& Plan);
	int32 Factories(const FStationPlan& Plan) const;

	/** Days that people can live from the stores: about one harvest, and much longer than help needs. */
	static constexpr int32 Reserve = 90;
	/** Containers for sale at every berth: a full hauler. */
	static constexpr int32 SalePerBerth = 20;
	/** Water tanks at every berth, enough to fill a hauler. */
	static constexpr int32 TanksPerBerth = 8;
	/** The part of the places in the racks that is taken. The others are free for deliveries. */
	static constexpr double RackFilled = 0.75;

	/** A drive engine can move this many tons, with water and cargo. */
	static constexpr double TonsPerEngine = 300.0;
	/** Water for speeding up and braking, for every ton that arrives: 10 km/s twice with 50 km/s exhaust. */
	static double WaterPerTon() { return FMath::Exp(0.4) - 1.0; }
	static constexpr double WaterInTank = 130.0;
	/** How full the tanks of a ring are. The rest is space to pump water around. */
	static constexpr double RingFill = 0.85;
	/** Tons of hydrogen and oxygen in one block of bottles, at 300 bar. */
	static constexpr double GasInBottles = 12.0;
	/** So many people breathe for 90 days from one air tank, and there is some more for leaks. */
	static constexpr int32 PeoplePerAirTank = 200;
	static constexpr double ThrustPerEngine = 40.0;  // kN: 1 GW at 50 km/s
	/** Weight in the living rings, 1 is Earth. */
	static constexpr double RingWeight = 0.5;
	/** Turns per minute. */
	static constexpr double FastestRing = 1.7;
	/** The rings hang so many units below their lowest floor: stores, and thrusters on masts below them. */
	static constexpr int32 RingStores = 9;
	/** Cells in a straight part of a ring. Odd, so that a spoke stands on the middle of a part. */
	static constexpr int32 RingCells = 1;
	/** Floors in a ring, each has two storeys. A ring is five blocks wide: home, street, garden, street, home. */
	static constexpr int32 RingFloors = 2;
	/** A ring is never filled more than this, so that a station can grow. */
	static constexpr double RingFilled = 0.9;
	/** Cells between two rings, about 100 m: whoever looks out of a window sees the neighbour as a distant row of lights. */
	static constexpr int32 BetweenRings = 18;
	/** Distance of two ships at the docks, and half the width of the widest ship. In units. */
	static constexpr int32 BerthPitch = 60, HalfShip = 18;

	/** Metres per second squared at the start of a trip. */
	double Acceleration(const FAssembly& Ship) const;
};
