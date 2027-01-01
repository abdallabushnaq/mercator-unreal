#pragma once

#include "CoreMinimal.h"

/**
 * Heavy metal that groans under stress, like the hull of a ship, calculated without the engine.
 * A beam is pulled over another one. Friction drags it along, it vibrates in its own notes, and this vibration acts back on the friction. Nothing says how it has to sound:
 * that comes out of how hard the metal presses, compared with how fast it is pulled.
 *   pressed a little: the beam finds one of its notes and sings by itself (self resonance)
 *   pressed hard: it sticks and tears loose about 150 times a second, all notes at once, rough (bending)
 * The notes and both ends were measured in recordings of metal under stress; a search over 1500 settings of this model found the two ends.
 * Friction that falls with speed: Avanzini, Serafin, Rocchesso, Interactive simulation of rigid body interaction with friction-induced sound generation, 2005.
 */
struct FGroan
{
	/** Press from 0 to 1 is this pressure for the speed of the pull. */
	static constexpr double Sings = 60, Bends = 11000;
	static constexpr double Pull = 0.056;
	static constexpr int32 Modes = 18;

	/** Seconds of this one. */
	double Long = 0;

	/** Force 0 to 1: louder and longer. Heavy 0 to 1: the mass that hangs on the beams makes them deeper. Press 0 to 1: sings or bends. */
	void Start(double Force, double Heavy, double InPress, double SampleRate, int32 Seed)
	{
		static constexpr double Hertz[Modes] = {76, 146, 217, 305, 363, 428, 562, 609, 709, 762, 861, 967, 1014, 1172, 1295, 1576, 1900, 2350};
		static constexpr double Share[Modes] = {0.543, 0.618, 0.901, 0.791, 0.547, 0.717, 0.740, 0.580, 0.867, 0.557, 0.696, 0.417, 0.393, 0.436, 0.478, 0.538, 0.353, 0.453};
		static constexpr double Ring[Modes] = {0.509, 0.388, 0.300, 0.829, 0.545, 0.552, 0.795, 0.666, 0.618, 0.745, 0.433, 0.717, 0.577, 0.458, 0.697, 0.811, 0.507, 0.685};
		Rate = SampleRate;
		Chance.Initialize(Seed);
		Time = Silent = Slow = Fast = 0;
		Loud = Force;
		Press = InPress;
		Long = (1.9 + 1.7 * Force) * Chance.FRandRange(0.85, 1.25);
		for (double& C : Course)
			C = Chance.FRandRange(-1.0, 1.0);
		const double Size = FMath::Lerp(1.0, 0.62, Heavy) * Chance.FRandRange(0.94, 1.06);
		for (int32 I = 0; I < Modes; ++I)
		{
			FMode& M = Beam[I];
			M.Turn = FMath::Square(UE_DOUBLE_TWO_PI * Hertz[I] * Size);
			M.Keep = FMath::Exp(-6.9 / (Ring[I] * Rate));
			// where the other beam touches this one is another place each time
			M.Share = Share[I] * Chance.FRandRange(0.85, 1.15);
			M.At = M.Speed = 0;
		}
		static constexpr double Ways[4] = {0.0371, 0.0533, 0.0719, 0.0977};
		for (int32 I = 0; I < 4; ++I)
		{
			Rooms[I].Line.Init(0, FMath::CeilToInt32(Ways[I] * Rate));
			Rooms[I].At = 0;
			Rooms[I].Soft = 0;
			Rooms[I].Keep = FMath::Exp(-6.9 * Ways[I] / 1.5);
		}
		bPlays = true;
	}

	bool IsSilent() const { return !bPlays; }

	/** Adds the next part of it. */
	void Render(TArrayView<float> Out)
	{
		if (!bPlays)
			return;
		const double Step = 1 / Rate, Dull = 1 - FMath::Exp(-UE_DOUBLE_TWO_PI * 1400 / Rate);
		double Loudest = 0;
		for (float& Sample : Out)
		{
			double Drag = 0;
			if (Time < Long)
			{
				const double Part = Time / Long, Place = Part * 3.999;
				const int32 I = int32(Place);
				const double Bend = FMath::Lerp(Course[I], Course[I + 1], FMath::SmoothStep(0.0, 1.0, Place - I));
				const double Swell = FMath::Pow(FMath::Sin(UE_DOUBLE_PI * FMath::Pow(Part, 0.8)), 0.6);
				// the pull trembles slowly, and the surface is rough
				Slow += (Normal() - Slow) * Step * 30;
				Fast += (Normal() - Fast) * Step * 3000;
				const double Now = FMath::Clamp(Press + 0.13 * Bend, 0.0, 1.05);
				const double Pressure = Pull * Sings * FMath::Pow(Bends / Sings, Now) * Swell * FMath::Max(0.0, 1 + 0.15 * (4 * Fast + 6 * Slow));
				double Moves = 0;
				for (const FMode& M : Beam)
					Moves += M.Share * M.Speed;
				const double Slides = Pull * (0.4 + 0.6 * Swell) * (1 + 2 * Slow) - Moves;
				// the faster it slides the less it holds
				const double Fall = Slides / (Pull * FMath::Lerp(0.75, 1.8, Now));
				Drag = Pressure * FMath::Tanh(Slides / (Pull * 0.08)) * (0.25 + 0.75 / (1 + Fall * Fall));
			}
			double Sum = 0;
			for (int32 I = 0; I < Modes; ++I)
			{
				FMode& M = Beam[I];
				M.Speed = (M.Speed + Step * (M.Share * Drag - M.Turn * M.At)) * M.Keep;
				M.At += Step * M.Speed;
				Sum += I % 3 ? M.Speed : -M.Speed;
			}
			Sum *= Loud * Level(Press);
			// the hollow hull: four ways for an echo that feed each other
			double Echo[4], All = 0;
			for (int32 I = 0; I < 4; ++I)
			{
				FRoom& R = Rooms[I];
				R.Soft += (R.Line[R.At] - R.Soft) * Dull;
				All += Echo[I] = R.Soft * R.Keep;
			}
			for (int32 I = 0; I < 4; ++I)
			{
				FRoom& R = Rooms[I];
				R.Line[R.At] = float(Sum * 0.5 + Echo[I] - All / 2);
				R.At = (R.At + 1) % R.Line.Num();
			}
			const double Heard = Sum + 0.4 * All;
			Sample += float(Heard);
			Loudest = FMath::Max(Loudest, FMath::Abs(Heard));
			Time += Step;
		}
		Silent = Time > Long && Loudest < 1e-4 ? Silent + Out.Num() * Step : 0;
		bPlays = Silent < 0.1;
	}

private:
	/** Makes all of them about equally loud for ears. */
	static double Level(double Press) { return 2.2 * FMath::Pow(0.2, Press); }
	double Normal() { return (Chance.FRand() + Chance.FRand() + Chance.FRand() + Chance.FRand() - 2) * 1.732; }

	struct FMode { double Turn = 0, Keep = 0, Share = 0, At = 0, Speed = 0; };
	struct FRoom { TArray<float> Line; int32 At = 0; double Soft = 0, Keep = 0; };
	FMode Beam[Modes];
	FRoom Rooms[4];
	FRandomStream Chance;
	double Course[5] = {};
	double Rate = 48000, Time = 0, Silent = 0, Slow = 0, Fast = 0, Loud = 1, Press = 1;
	bool bPlays = false;
};
