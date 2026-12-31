#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MercatorDust.generated.h"

class UExponentialHeightFogComponent;

/**
 * Fine dust from the mine around the asteroid. It makes the light of the sun visible, and the shadows of a station become dark beams in it.
 * It is equally thick everywhere, as water is: whatever is farther from the camera is paler, and a ship that leaves disappears in it.
 * The engine divides the near dust into 128 layers with shadows in them. They reach a little farther than the camera looks, behind them the dust is calculated without shadows.
 */
UCLASS()
class AMercatorDust : public AActor
{
	GENERATED_BODY()

public:
	AMercatorDust();
	virtual void Tick(float DeltaSeconds) override;

	/** After so many metres only a third of the light is left. */
	UPROPERTY(EditAnywhere, Category = "Dust")
	float Sight = 2600.0f;

	/** How much of the stars the dust hides: it is a cloud around the asteroid and ends somewhere behind the station. */
	UPROPERTY(EditAnywhere, Category = "Dust")
	float Most = 0.85f;

private:
	UPROPERTY(VisibleAnywhere, Category = "Dust")
	TObjectPtr<UExponentialHeightFogComponent> Fog;
	int32 Step = 0;
	FLinearColor Shown = FLinearColor::Black;
	float ShownBright = -1;
	double Set = 0, SetMuch = 0;
};
