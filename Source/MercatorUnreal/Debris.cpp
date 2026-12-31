#include "Debris.h"

FStone FDebris::Asteroid(const FStationPlan& Plan, const FVector& Middle, int32 Number)
{
	FStone S;
	S.Size = Plan.AsteroidSize;
	S.Colour = Plan.AsteroidColour;
	S.At = Middle - FVector(0, 0, Deep + Reach * S.Size);
	// everybody sees another side of the same shape
	S.Turn = FRotator(12.0 * (Number % 3 - 1), 75.0 + 110.0 * Number, 9.0 * (Number % 2));
	return S;
}

FBox FDebris::Around(const FAssembly& Station, const FVector& At)
{
	const FBox B = Station.Bounds();
	const double Wide = FMath::Max(FVector(0, B.Min.Y, B.Min.Z).GetAbsMax(), FVector(0, B.Max.Y, B.Max.Z).GetAbsMax()) * MercatorGrid::Metres;
	return FBox(At + FVector(B.Min.X * MercatorGrid::Metres, -Wide, -Wide), At + FVector(B.Max.X * MercatorGrid::Metres, Wide, Wide)).ExpandBy(50);
}

TArray<FStone> FDebris::Scatter(TConstArrayView<FStone> Asteroids, TConstArrayView<FBox> Stations, double Top, int32 Count, int32 Seed)
{
	TArray<FStone> Result;
	if (Asteroids.IsEmpty())
		return Result;
	const FRandomStream Dice(Seed);
	FBox Field(ForceInit);
	for (const FStone& A : Asteroids)
		Field += FBox(A.At - FVector(A.Size * 1.8), A.At + FVector(A.Size * 1.8));
	for (int32 Tries = 0; Result.Num() < Count && Tries < Count * 50; ++Tries)
	{
		FStone S;
		S.Shape = 1 + Dice.RandHelper(Shapes);
		S.Turn = FRotator(Dice.FRandRange(-90.0, 90.0), Dice.FRandRange(0.0, 360.0), Dice.FRandRange(0.0, 360.0));
		// many small ones and few big ones, as when stones break
		S.Size = FMath::Min(2.5 * FMath::Pow(FMath::Max(1e-4, (double)Dice.FRand()), -0.65), 260.0);
		const FStone& Near = Asteroids[Dice.RandHelper(Asteroids.Num())];
		const double Where = Dice.FRand();
		if (Where < 0.5)  // half of them float between a station and its asteroid, that is where one looks
		{
			const double Angle = Dice.FRandRange(0.0, 360.0), Out = Near.Size * 0.8 * FMath::Sqrt((double)Dice.FRand());
			S.At = FVector(Near.At.X, Near.At.Y, Top) + FVector(Out, 0, 0).RotateAngleAxis(Angle, FVector::UpVector) - FVector(0, 0, Dice.FRandRange(Clear, Deep + Near.Size * 0.6));
		}
		else if (Where < 0.85)  // others stay near an asteroid
			S.At = Near.At + FVector(Dice.GetUnitVector()) * Near.Size * (Reach + 0.7 * FMath::Square(Dice.FRand()));
		else
			S.At = FVector(Dice.FRandRange(Field.Min.X, Field.Max.X), Dice.FRandRange(Field.Min.Y, Field.Max.Y), Dice.FRandRange(Field.Min.Z, Top));
		// big ones only deep below, where they do not hide anything
		if (S.At.Z + S.Size > Top - Clear - FMath::Max(0.0, S.Size - 8) * 5)
			continue;
		bool bFree = true;
		for (const FStone& A : Asteroids)
			bFree &= FVector::Dist(S.At, A.At) > A.Size * Reach + S.Size;
		for (const FBox& B : Stations)
			bFree &= B.ComputeSquaredDistanceToPoint(S.At) > S.Size * S.Size;
		if (!bFree)
			continue;
		const float Light = Dice.FRandRange(0.7f, 1.35f);
		S.Colour = Near.Colour * Light;
		Result.Add(S);
	}
	return Result;
}

double FDebris::HoursAround(double Size, double Distance, double Density)
{
	const double Mass = UE_DOUBLE_PI / 6 * Size * Size * Size * Density * 1000;
	return UE_DOUBLE_TWO_PI * FMath::Sqrt(Distance * Distance * Distance / (6.674e-11 * Mass)) / 3600;
}
