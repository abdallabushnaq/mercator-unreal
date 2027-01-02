#pragma once

#include "CoreMinimal.h"

/** What every key does, and where it is on a keyboard, without the engine: for the screen behind key O. A test compares it with the keys that the code really asks for. */

enum class EKeyKind : uint8 { Camera, Time, Ship, Picture, Sound, Num };

struct FKeyText
{
	/** The name that the engine has for this key, see EKeys. */
	FString Key, Says;
	EKeyKind Kind = EKeyKind::Camera;
};

struct FKeyMap
{
	static FString Kind(EKeyKind K)
	{
		static const TCHAR* const Names[] = {TEXT("Camera"), TEXT("Time"), TEXT("Ships and stations"), TEXT("Picture"), TEXT("Sound")};
		return Names[int32(K)];
	}

	/** In every level. */
	static TArray<FKeyText> Common()
	{
		using K = EKeyKind;
		return {
			{TEXT("W"), TEXT("forward"), K::Camera}, {TEXT("S"), TEXT("back"), K::Camera}, {TEXT("A"), TEXT("left"), K::Camera}, {TEXT("D"), TEXT("right"), K::Camera},
			{TEXT("Up"), TEXT("forward"), K::Camera}, {TEXT("Down"), TEXT("back"), K::Camera}, {TEXT("Left"), TEXT("left"), K::Camera}, {TEXT("Right"), TEXT("right"), K::Camera},
			{TEXT("Q"), TEXT("turn left"), K::Camera}, {TEXT("E"), TEXT("turn right"), K::Camera}, {TEXT("PageUp"), TEXT("turn left"), K::Camera}, {TEXT("PageDown"), TEXT("turn right"), K::Camera},
			{TEXT("LeftShift"), TEXT("move faster"), K::Camera}, {TEXT("RightShift"), TEXT("move faster"), K::Camera}, {TEXT("Home"), TEXT("to the start"), K::Camera},
			{TEXT("Pause"), TEXT("stop time"), K::Time},
			{TEXT("Escape"), TEXT("this screen"), K::Picture}, {TEXT("O"), TEXT("this screen"), K::Picture}, {TEXT("Tab"), TEXT("next page"), K::Picture},
			{TEXT("C"), TEXT("all components"), K::Ship},
			{TEXT("H"), TEXT("hide all texts"), K::Picture}, {TEXT("V"), TEXT("VSync"), K::Picture}, {TEXT("F11"), TEXT("window"), K::Picture}};
	}
	/** Only in the level with the ships and stations from the factory. */
	static TArray<FKeyText> Yard()
	{
		using K = EKeyKind;
		return {
			{TEXT("T"), TEXT("faster time"), K::Time},
			{TEXT("X"), TEXT("hit the ship"), K::Ship}, {TEXT("B"), TEXT("break a tank"), K::Ship}, {TEXT("L"), TEXT("power, water, air"), K::Ship}, {TEXT("P"), TEXT("ways of ships"), K::Ship},
			{TEXT("F"), TEXT("dust"), K::Picture}, {TEXT("G"), TEXT("stars of light"), K::Picture},
			{TEXT("M"), TEXT("sound"), K::Sound}, {TEXT("R"), TEXT("echo"), K::Sound}};
	}
	/** What the mouse does. */
	static TArray<FKeyText> Mouse()
	{
		using K = EKeyKind;
		return {{TEXT("Wheel"), TEXT("zoom"), K::Camera}, {TEXT("Right button"), TEXT("turn"), K::Camera}, {TEXT("Middle button"), TEXT("drag"), K::Camera}, {TEXT("Left button"), TEXT("choose and follow a ship"), K::Ship}};
	}

	struct FPlace { FString Key, Label; FBox2D Box; };
	/** The size of the keyboard; a normal key is 1. */
	static constexpr double Wide = 18.25, High = 6.5;
	static TArray<FPlace> Places()
	{
		TArray<FPlace> All;
		double X = 0, Y = 0;
		auto Put = [&](const TCHAR* Key, double W = 1, const TCHAR* Label = nullptr)
		{
			All.Add({Key, Label ? Label : Key, FBox2D(FVector2D(X, Y), FVector2D(X + W, Y + 1))});
			X += W;
		};
		auto Row = [&](double To, double From = 0) { Y = To; X = From; };
		auto Each = [&](const TCHAR* Letters)
		{
			for (const TCHAR* L = Letters; *L; ++L)
				Put(*FString::Chr(*L));
		};
		Put(TEXT("Escape"), 1, TEXT("Esc"));
		for (int32 F = 1; F <= 12; ++F)
		{
			if (F % 4 == 1)
				X += F == 1 ? 1 : 0.5;
			Put(*FString::Printf(TEXT("F%d"), F));
		}
		X = 15.25;
		Put(TEXT("PrintScreen")); Put(TEXT("ScrollLock")); Put(TEXT("Pause"));
		Row(1.5);
		Put(TEXT("Tilde")); Each(TEXT("1234567890")); Put(TEXT("Hyphen")); Put(TEXT("Equals")); Put(TEXT("BackSpace"), 2);
		X = 15.25;
		Put(TEXT("Insert")); Put(TEXT("Home")); Put(TEXT("PageUp"), 1, TEXT("PgUp"));
		Row(2.5);
		Put(TEXT("Tab"), 1.5); Each(TEXT("QWERTYUIOP")); Put(TEXT("LeftBracket")); Put(TEXT("RightBracket")); Put(TEXT("Backslash"), 1.5);
		X = 15.25;
		Put(TEXT("Delete")); Put(TEXT("End")); Put(TEXT("PageDown"), 1, TEXT("PgDn"));
		Row(3.5);
		Put(TEXT("CapsLock"), 1.75); Each(TEXT("ASDFGHJKL")); Put(TEXT("Semicolon")); Put(TEXT("Apostrophe")); Put(TEXT("Enter"), 2.25);
		Row(4.5);
		Put(TEXT("LeftShift"), 2.25, TEXT("Shift")); Each(TEXT("ZXCVBNM")); Put(TEXT("Comma")); Put(TEXT("Period")); Put(TEXT("Slash")); Put(TEXT("RightShift"), 2.75, TEXT("Shift"));
		X = 16.25;
		Put(TEXT("Up"));
		Row(5.5);
		Put(TEXT("LeftControl"), 1.25); Put(TEXT("LeftCommand"), 1.25); Put(TEXT("LeftAlt"), 1.25); Put(TEXT("SpaceBar"), 6.25); Put(TEXT("RightAlt"), 1.25); Put(TEXT("RightCommand"), 1.25); Put(TEXT("Menu"), 1.25); Put(TEXT("RightControl"), 1.25);
		X = 15.25;
		Put(TEXT("Left")); Put(TEXT("Down")); Put(TEXT("Right"));
		return All;
	}
};
