#pragma once

#include "Factory.h"

/**
 * Asteroids below the stations, and the stones that float around them. Without the engine. All places are in metres of the world.
 * Everything small moves in closed ellipses, as things do that go around an asteroid together: seen from one of them the others go around it.
 * In truth one ellipse takes as long as one way around the asteroid, some hours. Here it is minutes, so that one sees it.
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
	/** It turns around this axis, so many degrees in a second. */
	FVector Axis = FVector::UpVector;
	double Spin = 0;
	/** At is the middle of a closed ellipse with these two half axes; once around takes so many seconds. */
	FVector Wide = FVector::ZeroVector, Narrow = FVector::ZeroVector;
	double Period = 600, Phase = 0;

	FVector Where(double Seconds) const
	{
		const double A = UE_DOUBLE_TWO_PI * (Seconds / Period + Phase);
		return At + Wide * FMath::Cos(A) + Narrow * FMath::Sin(A);
	}
	FQuat Faces(double Seconds) const { return FQuat(Axis, FMath::DegreesToRadians(FMath::Fmod(Spin * Seconds, 360.0))) * Turn.Quaternion(); }
	/** No point of it moves faster, in m/s. */
	double Fastest() const { return UE_DOUBLE_TWO_PI / Period * FMath::Max(Wide.Size(), Narrow.Size()) * UE_DOUBLE_SQRT_2 + FMath::DegreesToRadians(FMath::Abs(Spin)) * Size * 0.6; }
	/** It never comes farther from At than this. */
	double Strays() const { return FMath::Sqrt(Wide.SizeSquared() + Narrow.SizeSquared()); }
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
	/** Lets these stones turn and drift, each one only as far as it has room: never into a station, an asteroid or the ways of ships. */
	static void Stir(TArray<FStone>& Stones, TConstArrayView<FStone> Asteroids, TConstArrayView<FBox> Stations, double Top, int32 Seed);
	/** Stones for every station between it and the sun. The sun is low, so they are far to the side, and only their shadows wander over it. */
	static TArray<FStone> Sunward(TConstArrayView<FStone> Asteroids, TConstArrayView<FBox> Stations, const FVector& ToSun, double Top, int32 Seed);
	static constexpr int32 Shadows = 36;
	/** Stones towards the sun stay so many metres above the docks: higher than all rings and ships. */
	static constexpr double High = 520.0;
	/** 1 is a stone that one sees, 0 one that would be in the picture in front of what the camera looks at. Tangent is that of half the picture. */
	static double Seen(const FVector& Stone, double Size, const FVector& Eye, const FVector& Focus, double Tangent = 0.40);
	/** Hours for one way around an asteroid so far from its middle. Density in t/m3. */
	static double HoursAround(double Size, double Distance, double Density = 2.0);
};
