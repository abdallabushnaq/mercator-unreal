#pragma once

#include "CoreMinimal.h"

/**
 * Something heavy of metal that touches the ship, calculated without the engine. No two are the same, as in the real world:
 *   a container is a box of thin walls. One to three of its corners touch down, one shortly after the other. A wall that is hit in its middle rings long and deep, near its edge it only clacks.
 *   the claws of an arm are thick beams. Three to five of them reach the frame one after the other, every one at another place.
 * Every note of a wall or beam is a spring that the blow pushes; how much it moves depends on the place of the blow.
 */
struct FStrike
{
	enum EKind { Box, Claws };
	/** Where the wall was hit: 0 at the edge, 1 in the middle. */
	double Middle = 0;

	/** Force 0 to 1. InMiddle below 0: by chance, mostly near the edge, because the corners touch first. */
	void Start(EKind Kind, double Force, double InMiddle, double SampleRate, int32 Seed)
	{
		Rate = SampleRate;
		FRandomStream Chance(Seed);
		Rough.Initialize(Seed + 1);
		Notes.Reset();
		Touches.Reset();
		Time = 0;
		const double Any = Chance.FRand();
		Middle = InMiddle < 0 ? Any * Any : InMiddle;
		const int32 Count = Kind == Box ? Chance.RandRange(1, 3) : Chance.RandRange(3, 5);
		const double Base = Chance.FRandRange(15, 20), Flat = Chance.FRandRange(1.05, 1.35), Size = Chance.FRandRange(0.75, 1.3);
		double At = 0;
		for (int32 T = 0; T < Count; ++T)
		{
			FTouch Touch;
			Touch.From = At;
			Touch.Long = Kind == Box ? Chance.FRandRange(0.002, 0.006) : Chance.FRandRange(0.002, 0.007);
			// a pulse of this length has to push as much as a longer one
			Touch.Force = Force * (Kind == Box ? 0.33 * (T ? Chance.FRandRange(0.25, 0.8) : 1.0) : 0.34 * Chance.FRandRange(0.3, 1.0)) * 2 / (Touch.Long * Rate);
			Touch.First = Notes.Num();
			At += Kind == Box ? Chance.FRandRange(0.018, 0.13) : Chance.FRandRange(0.03, 0.24);
			if (Kind == Box)
			{
				const double X = 0.5 - 0.5 * (1 - Middle) * Chance.FRandRange(0.75, 0.97), Y = 0.5 - 0.5 * (1 - Middle) * Chance.FRandRange(0.6, 0.97);
				for (int32 M = 1; M < 10; ++M)
					for (int32 N = 1; N < 10; ++N)
					{
						const double Hertz = Base * (M * M + Flat * N * N) * Chance.FRandRange(0.985, 1.015);
						Add(Hertz, FMath::Sin(UE_DOUBLE_PI * M * X) * FMath::Sin(UE_DOUBLE_PI * N * Y) / (1 + FMath::Pow(Hertz / 1300, 1.2)),
							(0.3 + 2.4 * FMath::Pow(Middle, 1.5)) * FMath::Pow(150 / Hertz, 0.45) * Chance.FRandRange(0.7, 1.2));
					}
			}
			else
			{
				const double X = Chance.FRandRange(0.05, 0.95);
				for (int32 Beam = 0; Beam < 3; ++Beam)
				{
					const double Thick = Size * Chance.FRandRange(0.75, 1.35) * 31;
					for (int32 K = 1; K < 9; ++K)
					{
						const double Hertz = Thick * FMath::Square(K + 0.5) * Chance.FRandRange(0.98, 1.02);
						Add(Hertz, FMath::Sin(UE_DOUBLE_PI * (K + 0.5) * (X + 0.11 * Beam)) / (1 + FMath::Pow(Hertz / 1300, 1.3)), Chance.FRandRange(0.18, 0.5) * FMath::Pow(200 / Hertz, 0.35));
					}
				}
			}
			Touch.Last = Notes.Num();
			Touches.Add(Touch);
		}
		bPlays = true;
	}

	bool IsSilent() const { return !bPlays; }

	/** Adds the next part of it. */
	void Render(TArrayView<float> Out)
	{
		if (!bPlays)
			return;
		double Loudest = 0;
		for (float& Sample : Out)
		{
			double Sum = 0;
			for (const FTouch& T : Touches)
			{
				const double Gone = Time - T.From;
				if (Gone < 0)
					continue;
				const double Push = Gone < T.Long ? T.Force * FMath::Square(FMath::Sin(UE_DOUBLE_PI * Gone / T.Long)) * (1 + 1.5 * (2 * Rough.FRand() - 1)) : 0;
				for (int32 I = T.First; I < T.Last; ++I)
				{
					FNote& N = Notes[I];
					const double Next = N.A * N.Last - N.B * N.Before + N.Share * Push;
					N.Before = N.Last;
					N.Last = Next;
					Sum += Next;
				}
			}
			Sample += float(Sum);
			Loudest = FMath::Max(Loudest, FMath::Abs(Sum));
			Time += 1 / Rate;
		}
		bPlays = Time < Touches.Last().From + 0.1 || (Loudest > 1e-4 && Time < 8);
	}

private:
	void Add(double Hertz, double Share, double Ring)
	{
		if (Hertz < 50 || Hertz > 2200)
			return;
		const double Keep = FMath::Exp(-6.9 / (Ring * Rate)), Turn = UE_DOUBLE_TWO_PI * Hertz / Rate;
		Notes.Add({2 * Keep * FMath::Cos(Turn), Keep * Keep, Share * FMath::Sin(Turn)});
	}
	struct FNote { double A, B, Share, Last = 0, Before = 0; };
	struct FTouch { double From = 0, Long = 0, Force = 0; int32 First = 0, Last = 0; };
	TArray<FNote> Notes;
	TArray<FTouch> Touches;
	FRandomStream Rough;
	double Rate = 48000, Time = 0;
	bool bPlays = false;
};
