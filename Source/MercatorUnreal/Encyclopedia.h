#pragma once

#include "Factory.h"

/** What the encyclopedia says about the components, calculated from the same rules and designs that build the ships and stations. */
struct FEncyclopedia
{
	/** So many of it are in one ship or station. */
	struct FUse { FString Name; bool bStation = false; int32 Count = 0; };
	struct FChapter { FString Title; TArray<int32> Types; };

	FCatalogue Catalogue;
	/** The order of the list on the screen. */
	TArray<FChapter> Chapters;
	/** For every component, ships first, only where there is at least one. */
	TArray<TArray<FUse>> Uses;
	/** One ring with a connector: a connector has no shape without its ring. */
	FAssemblyFrame Ring;
	FPart RingPart;

	static FEncyclopedia Make(const FCatalogue& Catalogue, const FDesigns& Designs);

	/** The components that give this line, or need it. Those that nobody builds yet are left out. */
	TArray<int32> Givers(int32 Line) const;
	TArray<int32> Takers(int32 Line) const;
	/** Some names, or how many it are when there are too many to read. */
	FString Names(const TArray<int32>& Types, int32 Most) const;
	/** Number, size and weight. */
	FString Measures(int32 Type) const;
	/** The component before or after this one in the list, and around its ends. */
	int32 Beside(int32 Type, int32 Step) const;
	/** One of it alone, as an assembly that can be drawn. */
	FAssembly Exhibit(int32 Type) const;
};

/** Turns a thing to look at it from all sides. Angles in degrees. Everything that the player wants is reached softly. */
struct FTurntable
{
	static constexpr double Steepest = 85.0, Nearest = 0.35, Farthest = 1.6, Step = 1.15;
	double Yaw = 145, Pitch = 24, Away = 1;
	double WantedYaw = Yaw, WantedPitch = Pitch, WantedAway = Away;
	/** It turns slowly by itself until somebody touches it. */
	bool bAlone = true;

	void Turn(double AddYaw, double AddPitch)
	{
		bAlone = false;
		WantedYaw += AddYaw;
		WantedPitch = FMath::Clamp(WantedPitch + AddPitch, -Steepest, Steepest);
	}
	/** Positive steps go closer. */
	void Zoom(double Steps) { WantedAway = FMath::Clamp(WantedAway * FMath::Pow(Step, -Steps), Nearest, Farthest); }
	void Tick(double Seconds)
	{
		if (bAlone)
			WantedYaw += 9.0 * Seconds;
		const double Part = 1.0 - FMath::Exp(-10.0 * Seconds);
		Yaw += (WantedYaw - Yaw) * Part;
		Pitch += (WantedPitch - Pitch) * Part;
		Away *= FMath::Pow(WantedAway / Away, Part);
	}
	FRotator Rotation() const { return FRotator(-Pitch, Yaw, 0); }
	/** From the middle of a ball with this radius, for a camera with this angle: at Away 1 the whole ball is in the picture. */
	FVector Eye(double Radius, double Angle) const { return -Rotation().Vector() * (Radius / FMath::Sin(FMath::DegreesToRadians(Angle / 2)) * Away); }
};
