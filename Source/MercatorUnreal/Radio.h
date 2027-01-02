#pragma once

#include "Traffic.h"

/**
 * What music plays in which ship, without the engine. Every crew has one album that it likes, in an order of its own, and it plays on while nobody listens:
 * the track is calculated from the time alone. More about when the crew wants music comes with traffic control.
 */
struct FRadio
{
	struct FTrack { FString Title, File; double Seconds = 0; };
	struct FAlbum { FString Name; TArray<FTrack> Tracks; };
	TArray<FAlbum> Albums;
	/** Seconds of silence between two tracks. */
	static constexpr double Gap = 4.0;

	/** Data/music.json, made by Tools/make_music.py. */
	static FRadio Load();

	struct FNow
	{
		const FTrack* Track = nullptr;
		/** So many seconds of it have been played. In the gap it is more than it has. */
		double From = 0;
	};
	/** How loud the crew has it, 1 is normal: turned down while the ship docks or undocks, because then they work. */
	static double Level(EStage Stage)
	{
		switch (Stage)
		{
		case EStage::Held:
		case EStage::Pushing:
		case EStage::Letting:
		case EStage::Backing:
		case EStage::Berthing:
		case EStage::Grabbing:
		case EStage::Pulling:
			return 0.35;
		default:
			return 1;
		}
	}
	/** What this ship plays at this time. */
	FNow Now(int32 Ship, double Clock) const
	{
		if (Albums.IsEmpty() || Ship < 0)
			return {};
		// neighbours in the list of ships do not get neighbours in the list of albums
		int32 Step = 5;
		while (Step > 1 && Albums.Num() % Step == 0)
			--Step;
		const FAlbum& Album = Albums[(Ship * Step + 1) % Albums.Num()];
		TArray<int32> Order;
		double All = 0;
		for (int32 I = 0; I < Album.Tracks.Num(); ++I)
		{
			Order.Add(I);
			All += Album.Tracks[I].Seconds + Gap;
		}
		if (All <= 0)
			return {};
		FRandomStream Chance(Ship * 7919 + 17);
		for (int32 I = Order.Num() - 1; I > 0; --I)
			Order.Swap(I, Chance.RandRange(0, I));
		// not every ship begins with a first note at the same moment
		double At = FMath::Fmod(Clock + Chance.FRand() * All, All);
		for (int32 I : Order)
		{
			const double Long = Album.Tracks[I].Seconds + Gap;
			if (At < Long)
				return {&Album.Tracks[I], At};
			At -= Long;
		}
		return {&Album.Tracks[Order.Last()], Album.Tracks[Order.Last()].Seconds};
	}
};

/** A track in the memory, as numbers from -1 to 1. */
struct FMusic
{
	TArray<int16> Samples;
	double Rate = 16000;
	/** Reads and unpacks an ogg file in mono. Nothing when it is not there or is no music, for example when git lfs has not loaded it. */
	static TSharedPtr<const FMusic, ESPMode::ThreadSafe> Load(const FString& File);
	/** One sentence from its recorded parts. Nothing when one of them cannot be read. */
	static TSharedPtr<const FMusic, ESPMode::ThreadSafe> Join(const TArray<FPiece>& Pieces);
	/**
	 * Makes a small radio of it: a narrow sound that is pushed too hard. Strength 0 changes nothing, 1 is usual.
	 * A station is far away: it sounds still narrower, and one also hears its transmitter: a click before it speaks, noise as long as it is on, and a short hiss when it goes off. FTalk leaves the time for that.
	 */
	void ThroughRadio(double Strength, bool bStation);

	/** The sound at this second, with a smooth curve between the samples. */
	float At(double Seconds) const
	{
		const double Place = Seconds * Rate;
		const int64 I = FMath::FloorToInt64(Place);
		if (I < 1 || I + 2 >= Samples.Num())
			return 0;
		const float T = float(Place - I), A = Samples[I - 1], B = Samples[I], C = Samples[I + 1], D = Samples[I + 2];
		return (B + 0.5f * T * (C - A + T * (2 * A - 5 * B + 4 * C - D + T * (3 * (B - C) + D - A)))) / 32768.0f;
	}
};

/** How loud a recording is at every moment, to draw the voice of somebody who talks. */
struct FWave
{
	static constexpr double PerSecond = 25;
	/** So many bars, the newest sound in the middle: it runs to both sides. */
	static constexpr int32 Bars = 9;
	/** Its size on the screen, in points. */
	static constexpr double Wide = Bars * 4, High = 18;
	/** From 0 to 1, the loudest moment is 1. */
	TArray<float> Loud;

	static FWave Of(const FMusic& Music)
	{
		FWave W;
		const int32 Step = FMath::Max(1, FMath::RoundToInt(Music.Rate / PerSecond));
		float Most = 0;
		for (int32 From = 0; From < Music.Samples.Num(); From += Step)
		{
			const int32 To = FMath::Min(From + Step, Music.Samples.Num());
			double Sum = 0;
			for (int32 I = From; I < To; ++I)
				Sum += FMath::Square(Music.Samples[I] / 32768.0);
			Most = FMath::Max(Most, W.Loud.Add_GetRef(float(FMath::Sqrt(Sum / (To - From)))));
		}
		for (float& L : W.Loud)
			L = Most > 0 ? L / Most : 0;
		return W;
	}
	/** Nothing before its beginning and after its end. */
	float At(double Seconds) const
	{
		const int32 I = FMath::FloorToInt32(Seconds * PerSecond);
		return Loud.IsValidIndex(I) ? Loud[I] : 0;
	}
	/** This bar, when the recording has been running for so many seconds. */
	float Bar(int32 I, double Gone) const { return At(Gone - FMath::Abs(I - Bars / 2) / PerSecond); }
};

/** Gives a track from the game to the sound, which runs at its own time. Channel 0 is the music, 1 is what is said on the radio. */
struct FLoudspeaker
{
	static constexpr int32 Channels = 2;
	static void Give(const TSharedPtr<const FMusic, ESPMode::ThreadSafe>& Music, int32 Channel = 0);
	static TSharedPtr<const FMusic, ESPMode::ThreadSafe> Take(int32 Channel = 0);
};
