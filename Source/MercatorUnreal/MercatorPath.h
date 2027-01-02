#pragma once

#include "CoreMinimal.h"
#include "Components/TextRenderComponent.h"
#include "GameFramework/Actor.h"
#include "Traffic.h"
#include "MercatorPath.generated.h"

namespace MercatorLetters
{
	/** Letters painted on something, lit like paint. They look along X of the place and stand upright along its Z. Size in cm. */
	UTextRenderComponent* Paint(AActor* Owner, USceneComponent* On, const FString& Text, double Size, const FTransform& At);
}

/**
 * The way of one ship, drawn on a plane below it: what it will really fly, from FTraffic::Predict. A dash in the middle is 10 seconds long, a line across
 * is a minute. Teal: thrusters, orange: main drive, white: the arm of a station.
 */
UCLASS()
class AMercatorPath : public AActor
{
	GENERATED_BODY()

public:
	AMercatorPath();
	/** So far below the docks lies the plane, in cm. */
	static constexpr double Below = 2200.0;
	/** Length and width of the ship in metres. */
	void Show(const TArray<FPathPoint>& Points, double Length, double Width);
	/** bChosen: strong, and with texts. Ship is the middle of it in cm. */
	void Move(double Now, bool bChosen, const FVector& Ship, bool bMoves, double Yaw, const struct FStrategyCamera& View);

private:
	struct FEvent { FString Name; FVector At; double Time = 0; FVector Along; FColor Color; double Aside = 0; };
	struct FPiece { FVector From, To; double T0 = 0, T1 = 0; int32 Kind = 0; };
	/** Draws all pieces again. The squares are wider than the line, in every zoom. */
	void Draw();
	TArray<FPiece> Pieces;
	double Fat = 0;

	UPROPERTY()
	TObjectPtr<class UInstancedStaticMeshComponent> Way;
	/** The ring around the ship and the line up to it. */
	UPROPERTY()
	TObjectPtr<class UInstancedStaticMeshComponent> Mark;
	UPROPERTY()
	TObjectPtr<class UInstancedStaticMeshComponent> Height;
	UPROPERTY()
	TObjectPtr<class UMaterialInstanceDynamic> Look;
	UPROPERTY()
	TArray<TObjectPtr<class UTextRenderComponent>> Texts;
	TArray<FEvent> Events;
	double Wide = 0;
};

/**
 * Arrows beside a ship at the height of its middle: along the ship, sideways, and up or down. White is its speed, yellow how the speed changes.
 * A white arrow gets one step longer when the speed doubles. The yellow one has a pale full length: all that the thrusters, the drive or the arm can do, and the bright part is what they do now.
 * They are only there while the ship moves or something pushes it. A ship that brakes has them on opposite sides.
 */
UCLASS()
class AMercatorArrows : public AActor
{
	GENERATED_BODY()

public:
	AMercatorArrows();
	/** Metres of the white arrow. Slow ships still have one, and fast ones do not cross the whole picture. */
	static double Long(double Speed) { return FMath::Min(110.0, 6 + 16 * FMath::Log2(1 + FMath::Abs(Speed) / 2)); }
	/** Metres of the yellow arrow for everything that is possible. */
	static constexpr double Full = 60;
	/** Middle in cm. Half is half the size of the ship in metres. Speed and Change along the axes of the ship, in m/s and m/s2. Most is the largest change that is possible, By says what makes it. */
	void Show(const FVector& Middle, double Yaw, const FVector& Half, const FVector& Speed, const FVector& Change, const FVector& Most, const FString (&By)[3], const struct FStrategyCamera& View);

private:
	UPROPERTY()
	TObjectPtr<class UInstancedStaticMeshComponent> Signs;
	UPROPERTY()
	TArray<TObjectPtr<class UTextRenderComponent>> Texts;
	/** Valves open and close all the time, so the eye gets a mean value. */
	FVector Smooth = FVector::ZeroVector;
};

/** What the map shows when the camera is far away: names and circles of stations, arrows and names of ships, and how far things are. All of it lies on the plane. */
UCLASS()
class AMercatorMap : public AActor
{
	GENERATED_BODY()

public:
	AMercatorMap();
	struct FThing
	{
		FString Name, Below;
		/** On the plane, in cm. */
		FVector At;
		double Yaw = 0;
		/** A ship that stands still has no direction. */
		bool bMoves = true;
		bool bStation = false, bChosen = false;
		/** Diameter of the circle around an asteroid in metres. It lies as deep as the middle of the rock. */
		double Asteroid = 0;
	};
	void Show(const TArray<FThing>& Things, const struct FStrategyCamera& View);
	/** 0 near, 1 far away. */
	static double Part(const struct FStrategyCamera& View);
	/** Height of the letters in cm. They get smaller in the picture when one zooms out, but more slowly than the stations. */
	/** Metres of one square of the grid. */
	static double Square(const struct FStrategyCamera& View);
	static double Letters(const struct FStrategyCamera& View, bool bStation);

private:
	UPROPERTY()
	TObjectPtr<class UInstancedStaticMeshComponent> Signs;
	UPROPERTY()
	TObjectPtr<class UInstancedStaticMeshComponent> Ground;
	/** Circles of the asteroids, far below the plane. */
	UPROPERTY()
	TObjectPtr<class UInstancedStaticMeshComponent> Deep;
	UPROPERTY()
	TObjectPtr<class UMaterialInstanceDynamic> Look;
	UPROPERTY()
	TArray<TObjectPtr<class UTextRenderComponent>> Texts;
	TArray<FString> Written;
	/** On which side of its sign a name was in the last picture, so it does not jump. */
	TMap<FString, int32> Sides;
};
