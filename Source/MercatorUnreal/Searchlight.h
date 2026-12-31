#pragma once

#include "CoreMinimal.h"

/** A lamp on a mount with two joints, that looks for something. It turns only so fast, and only as far as its mount allows. All directions as its ship or tug sees them. */
struct FSearchlight
{
	/** The direction in which it rests, and so many degrees it can turn away from it, at most 90. */
	FVector Axis = FVector::ForwardVector;
	double Reach = 75;
	/** Degrees in a second. */
	double Speed = 20;
	FVector Aim = FVector::ForwardVector;
	bool bOn = false;

	void Set(const FVector& NewAxis, double NewReach, double NewSpeed)
	{
		Axis = Aim = NewAxis.GetSafeNormal();
		Reach = NewReach;
		Speed = NewSpeed;
	}
	static double Angle(const FVector& A, const FVector& B) { return FMath::RadiansToDegrees(FMath::Atan2((A ^ B).Size(), A | B)); }
	/** From one direction towards another, but not farther than so many degrees. */
	static FVector Towards(const FVector& From, const FVector& To, double Most)
	{
		if (Angle(From, To) <= Most)
			return To;
		FVector Around = From ^ To;
		if (!Around.Normalize())
			Around = From.GetSafeNormal() ^ (FMath::Abs(From.Z) < 0.9 ? FVector::UpVector : FVector::ForwardVector);  // behind it: any way is right
		return FQuat(Around.GetSafeNormal(), FMath::DegreesToRadians(Most)).RotateVector(From);
	}
	/** Where it would look, if it had the time. */
	FVector Nearest(const FVector& Wanted) const { return Towards(Axis, Wanted.GetSafeNormal(UE_SMALL_NUMBER, Axis), Reach); }
	void Turn(const FVector& Wanted, double Seconds) { Aim = Towards(Aim, Nearest(Wanted), Speed * Seconds).GetSafeNormal(); }
};
