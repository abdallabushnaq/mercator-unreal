#pragma once

#include "CoreMinimal.h"
#include "Factory.h"
#include "GameFramework/Actor.h"
#include "MercatorGameMode.h"
#include "MercatorYard.generated.h"

class UInstancedStaticMeshComponent;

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
	void SetRingAngle(double Degrees);
	double RingAngle() const { return Angles.Num() > 1 ? Angles[1] : 0.0; }
	/** In units. */
	FBox Bounds = FBox(ForceInit);

	/** Centimetres of one unit. */
	static constexpr double Unit = MercatorGrid::Metres * 100.0;

private:
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Drawn;
	TArray<double> Angles;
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
