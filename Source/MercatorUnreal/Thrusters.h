#pragma once

#include "CoreMinimal.h"
#include "Thrusters.generated.h"

/** A thruster in the coordinates of the ship. */
USTRUCT(BlueprintType)
struct FThruster
{
	GENERATED_BODY()

	/** The middle of the opening. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ship")
	FVector At = FVector::ZeroVector;

	/** Where the flame points. The ship is pushed the other way. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ship")
	FVector Jet = -FVector::ForwardVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ship")
	double Radius = 100.0;

	/** The big engines push only forward and do not steer. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ship")
	bool bMain = false;
};

/** The flame of a thruster. The mesh is 1 m long to -X and has a radius of 1 m. */
struct FFlame
{
	/** Longest flame, in radii of the opening. */
	static constexpr double Longest = 13.0;

	static FTransform Place(const FThruster& T, double Power)
	{
		if (Power <= 0.01)
			return FTransform(FQuat::Identity, T.At, FVector(0.001));
		const double Radius = T.Radius / 100.0;
		const double Length = Radius * (T.bMain ? Longest : 11.0) * (0.35 + 0.65 * Power);
		return FTransform(FQuat::FindBetweenNormals(-FVector::ForwardVector, T.Jet), T.At, FVector(Length, Radius, Radius));
	}
};

/** Decides which thrusters burn for a movement. */
struct FThrusterControl
{
	/**
	 * Push: wanted acceleration in the coordinates of the ship, Spin: wanted turning to the right (positive yaw). 1 is full power.
	 * Returns how strong every thruster burns, 0 to 1.
	 */
	static TArray<float> Mix(const TArray<FThruster>& Thrusters, const FVector& Push, double Spin)
	{
		TArray<float> Power;
		for (const FThruster& T : Thrusters)
		{
			double P = 0.0;
			if (T.bMain)
				P = FMath::Max(0.0, Push.X);
			else
			{
				const FVector Force = -T.Jet;
				// speeding up is the work of the big engines
				P = FMath::Max(0.0, FVector::DotProduct(Force, FVector(FMath::Min(Push.X, 0.0), Push.Y, Push.Z)));
				// only the thrusters at the sides turn the ship, they have the long lever
				P += FMath::Max(0.0, FMath::Sign(T.At.X) * Force.Y * Spin);
			}
			Power.Add(FMath::Clamp(P, 0.0, 1.0));
		}
		return Power;
	}
};
