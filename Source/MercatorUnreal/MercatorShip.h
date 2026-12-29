#pragma once

#include "Cargo.h"
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ShipRoute.h"
#include "Thrusters.h"
#include "MercatorShip.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPointLightComponent;
class USpotLightComponent;
class UStaticMesh;
class UStaticMeshComponent;

/** Something that shows containers, one drawn container for every real one. */
UCLASS(Abstract)
class MERCATORUNREAL_API AMercatorCargoActor : public AActor
{
	GENERATED_BODY()

public:
	AMercatorCargoActor();

	/** The containers of one good. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cargo")
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Boxes;

	UFUNCTION(BlueprintCallable, Category = "Cargo")
	void SetLook(int32 Good, UStaticMesh* Mesh, UMaterialInterface* Material);

protected:
	/** Shows the containers of a good at these places. */
	void Show(int32 Good, const TArray<FTransform>& Places);
};

/** A landing pad with its stock. The origin is where the ship lands, X points away from the station. */
UCLASS()
class MERCATORUNREAL_API AMercatorDock : public AMercatorCargoActor
{
	GENERATED_BODY()

public:
	AMercatorDock();
	virtual void OnConstruction(const FTransform& Transform) override;
	/** Made up until the economy is connected: the station uses and makes goods until the stock is as usual again. */
	virtual void Tick(float DeltaSeconds) override;

	/** Number of containers of every good. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cargo")
	TArray<int32> Stock;

	void Refresh();

protected:
	virtual void BeginPlay() override;

private:
	TArray<int32> Usual;
};

/** A trader's ship that flies a fixed round trip and exchanges containers at its dock. Later the economy decides. */
UCLASS()
class MERCATORUNREAL_API AMercatorShip : public AMercatorCargoActor
{
	GENERATED_BODY()

public:
	AMercatorShip();
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UStaticMeshComponent> Hull;

	/** One flame for every thruster. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<UInstancedStaticMeshComponent> Flames;

	/** The light of the flames: the four groups, then the big engines. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TArray<TObjectPtr<UPointLightComponent>> FlameLights;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ship")
	TArray<FThruster> Thrusters;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Ship")
	TObjectPtr<USpotLightComponent> LandingLight;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ship")
	FString TraderName;

	/** World positions, visited in this order and then again from the first. With a dock, the first is the dock. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ship")
	TArray<FVector> Stops;

	/** Seconds at every stop. At the dock the ship waits longer if the exchange is not finished. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ship")
	TArray<double> Waits;

	/** Average speed in cm/s. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ship")
	double Speed = 5000.0;

	/** Where in the round trip the ship is when the game starts. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ship")
	double StartSeconds = 0.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cargo")
	TObjectPtr<AMercatorDock> Dock;

	/** The good in every container at the start. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cargo")
	TArray<int32> Cargo;

	/** What it buys at the dock, and what it brings from far away. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cargo")
	int32 BuysGood = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cargo")
	int32 BuysCount = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cargo")
	int32 BringsGood = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cargo")
	int32 BringsCount = 0;

	/** Seconds to move one container. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cargo")
	double SecondsPerContainer = 0.5;

	/** Like "Trader 1   14 of 20   Food 8, Media 6". */
	FString Describe() const;

protected:
	virtual void BeginPlay() override;

private:
	void Refresh();
	void Burn(const FShipRoute::FState& State, float DeltaSeconds);
	void Trade(const FShipRoute::FState& State, double DeltaSeconds);
	FShipRoute Route() const;

	FCargoHold Hold;
	FCargoExchange Visit;
	bool bVisiting = false;
	bool bTradedFarAway = false;
	double UntilNextMove = 0.0;
	double Clock = 0.0;
	/** How strong every thruster burns now. */
	TArray<float> Power;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> EngineGlow;
};
