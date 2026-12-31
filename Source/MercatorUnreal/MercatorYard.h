#pragma once

#include "CoreMinimal.h"
#include "Factory.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "GameFramework/Actor.h"
#include "MercatorGameMode.h"
#include "MercatorYard.generated.h"

/** Copies that never move against each other. The engine measures all of them again whenever a ring turns, this one remembers how large they are together. */
UCLASS()
class UMercatorCopies : public UInstancedStaticMeshComponent
{
	GENERATED_BODY()

public:
	virtual FBoxSphereBounds CalcBounds(const FTransform& To) const override
	{
		if (Measured != GetInstanceCount())
		{
			Measured = GetInstanceCount();
			Around = Super::CalcBounds(FTransform::Identity);
		}
		return Around.TransformBy(To);
	}

private:
	mutable int32 Measured = INDEX_NONE;
	mutable FBoxSphereBounds Around;
};

/** Draws a ship or a station of the factory: every component is one coloured block, and the rings turn. */
UCLASS()
class MERCATORUNREAL_API AMercatorBlocks : public AActor
{
	GENERATED_BODY()

public:
	AMercatorBlocks();
	virtual void Tick(float DeltaSeconds) override;

	void Build(const FCatalogue& Catalogue, const FAssembly& What);
	/** The part under a ray of the world, INDEX_NONE if it hits nothing. */
	int32 Hit(const FVector& From, const FVector& Direction, double& Distance) const;

	FAssembly Assembly;
	/** The lines that arrive at every part. */
	TArray<uint8> Served;
	/** Shows only one line, or everything with INDEX_NONE. */
	void ShowLine(const FCatalogue& Catalogue, int32 Line);
	/** The second line of its text. A docked ship has none. */
	FString Facts;
	/** Colour of the dust around it and how thick it is, 0 for a ship: it has none of its own. */
	FLinearColor Dust = FLinearColor::White;
	double Thick = 0;
	/** Its position lamps blink. On the sheet of all components they shine all the time. */
	bool bBlinks = true;
	void SetRingAngle(double Degrees);
	double RingAngle() const { return Angles.Num() > 1 ? Angles[1] : 0.0; }
	/** In units. */
	FBox Bounds = FBox(ForceInit);

	/** Centimetres of one unit. */
	static constexpr double Unit = MercatorGrid::Metres * 100.0;

private:
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Drawn;
	/** Components that have a model already, and their blocks, which are only seen when a line is shown. */
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Models;
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Hidden;
	/** The connectors of the rings, their shape is made here. */
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Wedges;
	/** Everything of one frame hangs on its pivot. */
	UPROPERTY()
	TArray<TObjectPtr<USceneComponent>> Pivots;
	/** Which of Drawn has a part, and its number there. */
	TArray<FIntPoint> Where;
	TArray<double> Angles;
	/** Position lamps: what shines, and its light. */
	UPROPERTY()
	TArray<TObjectPtr<class UMaterialInstanceDynamic>> Beacons;
	UPROPERTY()
	TArray<TObjectPtr<class UPointLightComponent>> Flashes;
	double Late = 0;
	int32 Lit = -1;
};

/** Builds everything from Data/designs.json when the game starts: the stations with their docked ships, and one of every ship. */
UCLASS()
class MERCATORUNREAL_API AMercatorYard : public AActor
{
	GENERATED_BODY()

public:
	AMercatorYard();
	FCatalogue Catalogue;

protected:
	virtual void BeginPlay() override;
};

/** Texts of ships and stations, the name of the component under the mouse, and a list of all components of what was clicked. */
UCLASS()
class MERCATORUNREAL_API AMercatorYardHUD : public AMercatorHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

	UPROPERTY()
	TObjectPtr<AMercatorBlocks> Selected;
	/** The line that is shown, INDEX_NONE for the normal colours. */
	int32 Line = INDEX_NONE;

protected:
	virtual FString Help() const override;
};

UCLASS()
class MERCATORUNREAL_API AMercatorYardMode : public AMercatorGameMode
{
	GENERATED_BODY()

public:
	AMercatorYardMode();

protected:
	virtual TArray<FPlayerShot> PlayerShots() const override;
	virtual void Show(const FPlayerShot& Shot, AMercatorPawn& Pawn) override;
};
