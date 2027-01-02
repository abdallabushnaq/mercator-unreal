#pragma once

#include "CoreMinimal.h"

/**
 * The settings of the picture, without the engine: what one can choose, and how it is saved. AMercatorHUD gives them to the engine as its quality levels.
 * Every one can be set alone, because on another computer another one may cost the most. On an RTX 2080 Ti at Halden the lowest option saves, of 11 ms on the graphics card:
 * shadows 2.3, edges 1.8, sharpness 1.3, soft light 0.5, light cones 0.4, glow 0.3, reflections 0.3; textures and the light of hot things nothing that one can measure.
 * Every option must change something that one can see: where the levels of the engine do not, AMercatorHUD::UseVideo switches what this game made itself.
 * Foliage, landscape and hair of the engine are left out: the game has none.
 */
struct FVideo
{
	enum EWhat : int32 { Sharpness, Shadows, Light, Lamps, Mirrors, Effects, Glow, Edges, Textures, Num };
	struct FItem
	{
		/** Id is its name in the file. */
		const TCHAR* Id;
		const TCHAR* Name;
		const TCHAR* Says;
		TArray<const TCHAR*> Options;
		/** The quality level of the engine for every option; for the sharpness percent of the screen, where 0 is what the engine finds right for this screen. The last one is the best. */
		TArray<int32> Levels;
		/** The option of every preset. */
		int32 Preset[4];
	};
	static constexpr int32 Presets = 4;
	static TConstArrayView<const TCHAR*> PresetNames()
	{
		static const TCHAR* const Names[Presets] = {TEXT("fast"), TEXT("medium"), TEXT("good"), TEXT("best")};
		return Names;
	}
	static const TArray<FItem>& All()
	{
		static const TArray<FItem> Items = {
			{TEXT("Sharpness"), TEXT("Sharpness"), TEXT("points that are really calculated"), {TEXT("50 %"), TEXT("60 %"), TEXT("75 %"), TEXT("100 %"), TEXT("auto")}, {50, 60, 75, 100, 0}, {0, 1, 4, 4}},
			{TEXT("Shadows"), TEXT("Shadows"), TEXT("of the sun"), {TEXT("none"), TEXT("low"), TEXT("medium"), TEXT("best")}, {0, 1, 2, 3}, {1, 2, 2, 3}},
			{TEXT("Light"), TEXT("Soft light"), TEXT("that comes back from walls"), {TEXT("none"), TEXT("low"), TEXT("medium"), TEXT("best")}, {0, 1, 2, 3}, {0, 1, 2, 3}},
			{TEXT("Lamps"), TEXT("Light of hot things"), TEXT("of jets and radiators on what is near"), {TEXT("none"), TEXT("best")}, {0, 1}, {0, 1, 1, 1}},
			{TEXT("Reflections"), TEXT("Reflections"), TEXT("on the glass of a bridge and on metal"), {TEXT("none"), TEXT("blurry"), TEXT("best")}, {0, 2, 3}, {0, 1, 1, 2}},
			{TEXT("Effects"), TEXT("Light cones"), TEXT("of searchlights in the dust"), {TEXT("none"), TEXT("best")}, {0, 3}, {0, 1, 1, 1}},
			{TEXT("Glow"), TEXT("Glow and stars"), TEXT("around lamps, jets and sun flashes"), {TEXT("none"), TEXT("best")}, {0, 3}, {0, 1, 1, 1}},
			{TEXT("Edges"), TEXT("Smooth edges"), TEXT("fine lines flicker less"), {TEXT("low"), TEXT("medium"), TEXT("high"), TEXT("best")}, {0, 1, 2, 3}, {1, 2, 3, 3}},
			{TEXT("Textures"), TEXT("Textures"), TEXT("fine structure of stone and metal"), {TEXT("low"), TEXT("medium"), TEXT("high"), TEXT("best")}, {0, 1, 2, 3}, {1, 2, 3, 3}}};
		return Items;
	}

	/** Which option of every setting is chosen. */
	int32 Value[Num];
	FVideo() { Take(Presets - 1); }
	void Take(int32 Preset) { for (int32 I = 0; I < Num; ++I) Value[I] = All()[I].Preset[Preset]; }
	/** INDEX_NONE for own choices. */
	int32 Preset() const
	{
		for (int32 P = Presets - 1; P >= 0; --P)
		{
			FVideo V;
			V.Take(P);
			if (V == *this)
				return P;
		}
		return INDEX_NONE;
	}
	/** The preset for a computer that plays the first time: the best one that should reach 60 frames per second also close to a bridge, where a frame costs the most.
	 *  Card is how fast the graphics card is, as the engine measures it. What a preset costs was measured on an RTX 2080 Ti in Full HD, 2560 x 1440 and 4K (medium only in the middle one). */
	static int32 Suits(double Card, const FIntPoint& Screen)
	{
		// milliseconds: always, and for the points of 2560 x 1440
		static constexpr double Costs[Presets][2] = {{3.4, 2.8}, {5.6, 4.0}, {6.5, 4.6}, {11.4, 3.9}}, Here = 510;
		if (Card <= 0)
			return 1;  // it could not be measured
		const double Points = double(Screen.X) * Screen.Y / (2560 * 1440);
		for (int32 P = Presets - 1; P > 0; --P)
			if ((Costs[P][0] + Costs[P][1] * Points) * Here / Card < 1000.0 / 58)
				return P;
		return 0;
	}
	bool operator==(const FVideo& V) const { return FMemory::Memcmp(Value, V.Value, sizeof(Value)) == 0; }

	/** Frames per second: 0 is bad (below 40), 1 is so-so (below 60), 2 is good. 59.9 with VSync is good. */
	static int32 Grade(double PerSecond) { const int32 N = FMath::RoundToInt(PerSecond); return N < 40 ? 0 : N < 60 ? 1 : 2; }

	/** One line for every setting: Shadows=2. */
	FString Text() const
	{
		FString T;
		for (int32 I = 0; I < Num; ++I)
			T += FString::Printf(TEXT("%s=%d\n"), All()[I].Id, Value[I]);
		return T;
	}
	static FVideo Read(const FString& Text)
	{
		FVideo V;
		TArray<FString> Lines;
		Text.ParseIntoArrayLines(Lines);
		for (const FString& L : Lines)
			if (FString Id, Number; L.Split(TEXT("="), &Id, &Number) && Number.IsNumeric())
				for (int32 I = 0; I < Num; ++I)
					if (Id == All()[I].Id && All()[I].Options.IsValidIndex(FCString::Atoi(*Number)))
						V.Value[I] = FCString::Atoi(*Number);
		return V;
	}
};

/** How the game starts: on the full screen, or in a window of some size. It stays out of the presets, because it is no question of speed. */
struct FScreenChoice
{
	/** Zero is the full screen. */
	FIntPoint Window = FIntPoint::ZeroValue;
	bool IsFull() const { return Window.X <= 0; }

	/** The windows that fit on this screen with their frame: the four largest. */
	static TArray<FIntPoint> Windows(const FIntPoint& Screen)
	{
		TArray<FIntPoint> Sizes;
		for (const FIntPoint& S : {FIntPoint(1280, 720), FIntPoint(1600, 900), FIntPoint(1920, 1080), FIntPoint(2560, 1440), FIntPoint(3200, 1800), FIntPoint(3840, 2160)})
			if (S.X < Screen.X && S.Y < Screen.Y)
				Sizes.Add(S);
		while (Sizes.Num() > 4)
			Sizes.RemoveAt(0);
		return Sizes;
	}
	static FString Name(const FIntPoint& Size) { return Size.X <= 0 ? FString(TEXT("full")) : FString::Printf(TEXT("%dx%d"), Size.X, Size.Y); }
	FString Text() const { return TEXT("Screen=") + Name(Window) + TEXT("\n"); }
	/** A window that is not possible is the full screen. */
	static FScreenChoice Read(const FString& Text)
	{
		FScreenChoice C;
		TArray<FString> Lines;
		Text.ParseIntoArrayLines(Lines);
		for (const FString& L : Lines)
			if (FString Id, Size, X, Y; L.Split(TEXT("="), &Id, &Size) && Id == TEXT("Screen"))
				C.Window = Size.Split(TEXT("x"), &X, &Y) && X.IsNumeric() && Y.IsNumeric() && FCString::Atoi(*X) >= 640 && FCString::Atoi(*Y) >= 360 ? FIntPoint(FCString::Atoi(*X), FCString::Atoi(*Y)) : FIntPoint::ZeroValue;
		return C;
	}
};
