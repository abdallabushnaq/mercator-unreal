#pragma once

#include "CoreMinimal.h"

/**
 * The camera of a strategy game, without anything of the engine: it looks down at a point and moves around it.
 * Lengths in cm, angles in degrees. What the player wants is reached softly.
 */
struct FStrategyCamera
{
	double Nearest = 9000.0;
	static constexpr double Farthest = 12000000.0;
	/** Never flatter than this, so that every place of the picture lies on the plane below. */
	static constexpr double Flattest = 25.0;
	static constexpr double Steepest = 88.0;
	/** The point the camera looks at stays this close to the station. */
	static constexpr double Border = 6000000.0;
	/** Farther away than this the game becomes a map: names lie on the plane, the labels are gone. */
	static constexpr double Map = 400000.0;
	/** Metres of one pixel in the middle of a picture 1920 pixels wide, with the 40 degrees of the camera. */
	double Pixel() const { return Distance / 100 * 0.728 / 1920; }
	/** One click of the wheel. */
	static constexpr double Step = 1.2;
	/** Height of the plane the camera moves on: the docks. */
	static constexpr double Plane = -8800.0;

	FVector Focus = FVector(0, 0, Plane);
	double Distance = 132000.0;
	double Yaw = 60.0;
	double Pitch = 52.0;

	/** Where distance and angles are going to. */
	double WantedDistance = Distance;
	double WantedYaw = Yaw;
	double WantedPitch = Pitch;

	/** Metres of one pixel at this place. */
	double PixelAt(const FVector& At) const { return FMath::Max(100.0, FVector::Dist(At, Eye())) / 100 * 0.728 / 1920; }
	/** Whether a ball could be in the picture. The picture is measured from its middle to a corner, with some space. */
	bool Sees(const FVector& Middle, double Radius) const
	{
		const FVector To = Middle - Eye();
		const double Along = To | Rotation().Vector(), Side = FMath::Sqrt(FMath::Max(0.0, To.SizeSquared() - Along * Along));
		return Along > -Radius && Side * FMath::Cos(Corner) - Along * FMath::Sin(Corner) < Radius;
	}
	static constexpr double Corner = 0.45;

	FRotator Rotation() const { return FRotator(-Pitch, Yaw, 0); }
	FVector Eye() const { return Focus - Rotation().Vector() * Distance; }

	/** Positive steps go closer. The place At stays where it is in the picture. */
	void Zoom(double Steps, const FVector& At)
	{
		WantedDistance = FMath::Clamp(WantedDistance * FMath::Pow(Step, -Steps), Nearest, Farthest);
		ZoomAt = At;
		bZoomAt = true;
	}

	void Turn(double AddYaw, double AddPitch)
	{
		WantedYaw += AddYaw;
		WantedPitch = FMath::Clamp(WantedPitch + AddPitch, Flattest, Steepest);
	}

	/** Moves with the picture: X is up in the picture, Y is right, 1 is full speed. Farther away is faster. */
	void Pan(const FVector2D& Way, double Seconds)
	{
		Shift(FRotator(0, Yaw, 0).RotateVector(FVector(Way.X, Way.Y, 0)) * (Distance * 0.7 * Seconds));
	}

	void Shift(const FVector& By)
	{
		Focus += FVector(By.X, By.Y, 0);
		bZoomAt = false;
		Limit();
	}

	/** Jumps, without a soft movement. */
	void Set(const FVector& NewFocus, double NewDistance, double NewYaw, double NewPitch)
	{
		Focus = NewFocus;
		WantedDistance = Distance = FMath::Clamp(NewDistance, Nearest, Farthest);
		WantedYaw = Yaw = NewYaw;
		WantedPitch = Pitch = FMath::Clamp(NewPitch, Flattest, Steepest);
		bZoomAt = false;
	}

	/** Follow is the place of a ship that stays in the middle, or nothing. */
	void Tick(double Seconds, const FVector* Follow)
	{
		const double Part = 1.0 - FMath::Exp(-9.0 * Seconds);
		const double Before = Distance;
		Distance *= FMath::Pow(WantedDistance / Distance, Part);
		Yaw += (WantedYaw - Yaw) * Part;
		Pitch += (WantedPitch - Pitch) * Part;
		if (Follow)
		{
			// the way to the ship is soft, but a ship that flies away is not lost
			if (bFollowed)
				Focus += *Follow - LastFollow;
			Focus = FMath::Lerp(Focus, *Follow, Part);
			LastFollow = *Follow;
			bFollowed = true;
			bZoomAt = false;
			return;
		}
		bFollowed = false;
		if (bZoomAt)
		{
			const FVector To = ZoomAt + (Focus - ZoomAt) * (Distance / Before);
			Focus.X = To.X;
			Focus.Y = To.Y;
			Limit();
		}
		Focus.Z += (Plane - Focus.Z) * Part;
	}

	/** Where a line of sight meets the plane the camera moves on. */
	static FVector OnPlane(const FVector& From, const FVector& Direction, double Height)
	{
		return From + Direction * ((Height - From.Z) / FMath::Min(Direction.Z, -0.01));
	}

private:
	void Limit()
	{
		const FVector2D Flat = FVector2D(Focus).GetClampedToMaxSize(Border);
		Focus.X = Flat.X;
		Focus.Y = Flat.Y;
	}

	FVector ZoomAt = FVector::ZeroVector;
	FVector LastFollow = FVector::ZeroVector;
	bool bZoomAt = false;
	bool bFollowed = false;
};

/** Places the texts of the ships so that none of them covers another one. In pixels. */
struct FLabels
{
	/** Wanted is the box that a text would like to have; the ones that come first keep their place, the others go up, or down at the border. Keep are places that no text may cover. */
	static TArray<FBox2D> Place(const TArray<FBox2D>& Wanted, const FVector2D& Screen, double Gap, const TArray<FBox2D>& Keep = {})
	{
		TArray<FBox2D> Done = Keep;
		for (const FBox2D& Box : Wanted)
		{
			const FVector2D Size = Box.GetSize();
			const FVector2D Start(FMath::Clamp(Box.Min.X, 0.0, FMath::Max(0.0, Screen.X - Size.X)), FMath::Clamp(Box.Min.Y, 0.0, FMath::Max(0.0, Screen.Y - Size.Y)));
			FBox2D Best(Start, Start + Size);
			double BestWay = TNumericLimits<double>::Max();
			// free places touch the start or one of the other boxes
			TArray<double> Heights = {Start.Y};
			for (const FBox2D& Other : Done)
			{
				Heights.Add(Other.Min.Y - Gap - Size.Y);
				Heights.Add(Other.Max.Y + Gap);
			}
			for (const double Y : Heights)
			{
				const FBox2D Try(FVector2D(Start.X, Y), FVector2D(Start.X, Y) + Size);
				// a little better upwards, there it does not cover its own ship
				const double Way = Y <= Start.Y ? Start.Y - Y : (Y - Start.Y) * 2.5;
				if (Y < 0 || Y + Size.Y > Screen.Y || Way >= BestWay)
					continue;
				const bool bFree = !Done.ContainsByPredicate([&](const FBox2D& Other)
				{
					return Try.Min.X < Other.Max.X + Gap && Other.Min.X < Try.Max.X + Gap && Try.Min.Y < Other.Max.Y + Gap - 0.01 && Other.Min.Y < Try.Max.Y + Gap - 0.01;
				});
				if (bFree)
				{
					Best = Try;
					BestWay = Way;
				}
			}
			Done.Add(Best);
		}
		Done.RemoveAt(0, Keep.Num());
		return Done;
	}
};
