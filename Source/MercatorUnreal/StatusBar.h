#pragma once

#include "CoreMinimal.h"

/** The bar at the top of the screen, without the engine: what the clock says, how fast time runs, and where the panels are. AMercatorHUD draws it. */

/** Time of the world. The game begins on 1 January 2357 at eight, and the calendar is ours. */
struct FGameClock
{
	static FDateTime At(double Seconds) { return FDateTime(2357, 1, 1, 8) + FTimespan::FromSeconds(Seconds); }
	static FString Time(const FDateTime& T) { return FString::Printf(TEXT("%02d:%02d"), T.GetHour(), T.GetMinute()); }
	static FString Weekday(const FDateTime& T)
	{
		static const TCHAR* const Names[] = {TEXT("MON"), TEXT("TUE"), TEXT("WED"), TEXT("THU"), TEXT("FRI"), TEXT("SAT"), TEXT("SUN")};
		return FString::Printf(TEXT("%s %d"), Names[int32(T.GetDayOfWeek())], T.GetDay());
	}
	static FString Month(const FDateTime& T)
	{
		static const TCHAR* const Names[] = {TEXT("JANUARY"), TEXT("FEBRUARY"), TEXT("MARCH"), TEXT("APRIL"), TEXT("MAY"), TEXT("JUNE"), TEXT("JULY"), TEXT("AUGUST"), TEXT("SEPTEMBER"), TEXT("OCTOBER"), TEXT("NOVEMBER"), TEXT("DECEMBER")};
		return Names[T.GetMonth() - 1];
	}
};

/** The speeds of time: key T goes through all but the first, which is the Pause key. */
struct FTimeSpeed
{
	static constexpr int32 Num = 4;
	static constexpr float Of[Num] = {0, 1, 5, 20};
	static int32 Now(float Dilation, bool bPaused) { return bPaused ? 0 : Dilation < 2 ? 1 : Dilation < 10 ? 2 : 3; }
	static float Next(float Dilation) { return Of[Now(Dilation, false) % (Num - 1) + 1]; }
	static FString Name(int32 Speed) { return Speed == 0 ? TEXT("STANDS STILL") : Speed == 1 ? TEXT("NORMAL") : FString::Printf(TEXT("%.0f x FASTER"), Of[Speed]); }
};

/** A switch of the game: its key, what it does, and how it is now. */
struct FSwitch
{
	FString Key, Name, State;
	bool bOn = true;
};

/** Where the three panels are, in pixels. */
struct FStatusBar
{
	static constexpr double Edge = 10, Height = 52;
	FBox2D Left, Middle, Right;

	/** The middle panel is in the middle of the screen. When there is too little room it moves, and then gets narrower. */
	static FStatusBar Place(double Screen, double Scale, double LeftWide, double MiddleWide, double RightWide)
	{
		auto Box = [&](double X, double Wide) { return FBox2D(FVector2D(X, Edge * Scale), FVector2D(X + Wide, (Edge + Height) * Scale)); };
		const double E = Edge * Scale;
		FStatusBar B;
		B.Left = Box(E, LeftWide);
		B.Right = Box(Screen - E - RightWide, RightWide);
		const double From = B.Left.Max.X + E, To = B.Right.Min.X - E, Wide = FMath::Clamp(MiddleWide, 0.0, FMath::Max(0.0, To - From));
		B.Middle = Box(FMath::Clamp((Screen - Wide) / 2, From, FMath::Max(From, To - Wide)), Wide);
		return B;
	}
	bool Has(const FVector2D& Mouse) const { return Left.IsInside(Mouse) || Middle.IsInside(Mouse) || Right.IsInside(Mouse); }
	/** 83 as 1:23. */
	static FString Minutes(double Seconds) { const int32 S = FMath::Max(0, FMath::FloorToInt32(Seconds)); return FString::Printf(TEXT("%d:%02d"), S / 60, S % 60); }
};
