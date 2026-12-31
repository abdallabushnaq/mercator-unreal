#pragma once

#include "Factory.h"

/**
 * Asteroids below the stations, and the stones that float around them. Without the engine. All places are in metres of the world.
 * A station is not fixed to its asteroid, it goes around it: at 2 km the gravity is so small that one turn takes hours, so nobody sees it move.
 */
struct FStone
{
	FVector At = FVector::ZeroVector;
	FRotator Turn = FRotator::ZeroRotator;
	/** The mean diameter. */
	double Size = 1;
	/** 0 is the big asteroid, 1 to 7 are the rocks. */
	int32 Shape = 0;
	FLinearColor Colour = FLinearColor(0.05f, 0.045f, 0.04f);
};

struct FDebris
{
	static constexpr int32 Shapes = 7;
	/** Stones around three asteroids. */
	static constexpr int32 Many = 9000;
	/** From the spine of a station down to the highest point of its asteroid. The rings reach 230 m down. */
	static constexpr double Deep = 450.0;
	/** No part of the measured asteroid is farther from its middle than so many diameters. */
	static constexpr double Reach = 0.60;
	/** Nothing floats higher than so many metres below the docks: there ships fly. */
	static constexpr double Clear = 60.0;

	/** The asteroid below a station that is at At, Middle is the middle of the station. */
	static FStone Asteroid(const FStationPlan& Plan, const FVector& Middle, int32 Number);
	/** Where no stone may be: a station at At, whichever way its rings are turned, and some space around it. */
	static FBox Around(const FAssembly& Station, const FVector& At);
	/** Stones around these asteroids, outside of the boxes, always the same ones for the same seed. Top is the height of the docks. */
	static TArray<FStone> Scatter(TConstArrayView<FStone> Asteroids, TConstArrayView<FBox> Stations, double Top, int32 Count, int32 Seed);
	/** Hours for one way around an asteroid so far from its middle. Density in t/m3. */
	static double HoursAround(double Size, double Distance, double Density = 2.0);
};
