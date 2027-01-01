#pragma once

#include "CoreMinimal.h"

/**
 * The inside of a ship: what one sound becomes between walls of metal. Without the engine. It gives only what comes back from the walls, not the sound itself.
 *   the near walls answer at once, and two bare walls that face each other throw the sound to and fro: the faint metallic echo
 *   the corridor is long, and its closed hatch answers later, twice, dull
 *   all rooms and ducts together are the hall that fades away slowly
 */
struct FShipRoom
{
	/** Seconds until the hall is silent, 60 dB down. */
	static constexpr double Hall = 1.9;

	void Start(double SampleRate)
	{
		// lengths in seconds; none is a multiple of another one, or it would sing
		static constexpr double Ways[Lines] = {0.0297, 0.0371, 0.0411, 0.0437, 0.0533, 0.0617, 0.0719, 0.0833};
		static constexpr double Walls[2] = {0.0113, 0.0149};
		static constexpr double Smears[3] = {0.0051, 0.0077, 0.0101};
		Rate = SampleRate;
		for (int32 I = 0; I < Lines; ++I)
		{
			Rooms[I].Start(Ways[I], Rate);
			Keep[I] = FMath::Exp(-6.9 * Ways[I] / Hall);
		}
		for (int32 I = 0; I < 2; ++I)
			Flutter[I].Start(Walls[I], Rate);
		for (int32 I = 0; I < 3; ++I)
			Smear[I].Start(Smears[I], Rate);
		Corridor.Start(0.43, Rate);
		Dull = 1 - FMath::Exp(-UE_DOUBLE_TWO_PI * 2600 / Rate);
		Hatch = 1 - FMath::Exp(-UE_DOUBLE_TWO_PI * 1300 / Rate);
		Deep = 1 - FMath::Exp(-UE_DOUBLE_TWO_PI * 180 / Rate);
		Mud = Far = 0;
	}

	void Render(TConstArrayView<float> In, TArrayView<float> Left, TArrayView<float> Right)
	{
		for (int32 S = 0; S < In.Num(); ++S)
		{
			// deep notes would only hum in a hall
			Mud += (In[S] - Mud) * Deep;
			const double Dry = In[S] - 0.75 * Mud;

			double Metal[2];
			for (int32 I = 0; I < 2; ++I)
			{
				const double Back = Flutter[I].Get();
				Flutter[I].Soft += (Back - Flutter[I].Soft) * Dull * 1.6;
				Flutter[I].Put(Dry + 0.80 * Flutter[I].Soft);
				Metal[I] = Back;
			}

			Far += (Corridor.Get(0.19) + 0.55 * Corridor.Get(0.41) - Far) * Hatch;
			Corridor.Put(Dry);

			double Sent = Dry * 0.5 + 0.2 * (Metal[0] - Metal[1]) + 0.3 * Far;
			for (FLine& L : Smear)
			{
				const double Old = L.Get(), New = Sent + 0.6 * Old;
				L.Put(New);
				Sent = Old - 0.6 * New;
			}
			double All = 0;
			for (int32 I = 0; I < Lines; ++I)
			{
				Rooms[I].Soft += (Rooms[I].Get() - Rooms[I].Soft) * Dull;
				All += Rooms[I].Soft * Keep[I];
			}
			double Ear[2] = {};
			for (int32 I = 0; I < Lines; ++I)
			{
				const double Back = Rooms[I].Soft * Keep[I];
				Rooms[I].Put(Back - All * 2 / Lines + (I % 3 ? Sent : -Sent));
				Ear[I % 2] += I % 4 < 2 ? Back : -Back;
			}
			Left[S] = float(0.42 * Ear[0] + 0.16 * Metal[0] + 0.35 * Far);
			Right[S] = float(0.42 * Ear[1] + 0.16 * Metal[1] + 0.28 * Far);
		}
	}

private:
	static constexpr int32 Lines = 8;
	struct FLine
	{
		void Start(double Seconds, double InRate) { Rate = InRate; Kept.Init(0, FMath::RoundToInt32(Seconds * Rate)); At = 0; Soft = 0; }
		/** What went in as long ago as the line is long, or so many seconds ago. */
		double Get() const { return Kept[At]; }
		double Get(double Seconds) const { return Kept[(At + Kept.Num() - FMath::RoundToInt32(Seconds * Rate)) % Kept.Num()]; }
		void Put(double V) { Kept[At] = float(V); At = (At + 1) % Kept.Num(); }
		TArray<float> Kept;
		double Rate = 48000, Soft = 0;
		int32 At = 0;
	};
	FLine Rooms[Lines], Flutter[2], Smear[3], Corridor;
	double Keep[Lines] = {}, Rate = 48000, Dull = 0, Hatch = 0, Deep = 0, Mud = 0, Far = 0;
};
