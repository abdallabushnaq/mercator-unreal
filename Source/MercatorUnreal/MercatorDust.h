#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MercatorDust.generated.h"

class UExponentialHeightFogComponent;

/**
 * Fine dust from the mine around the asteroid. It makes the light of the sun visible, and the shadows of a station become dark beams in it.
 * It drifts in clouds: M_DustCloud makes it thicker and thinner, M_DustShade is what such a cloud leaves of the sunlight, so soft shadows and beams
 * wander with it. Both ask the same calculated pattern, see DUST in Tools/build_yard.py. It never swirls, there is no air.
 * It is always as thick as looks best: a cloud around what the camera looks at, which hides nothing.
 * What is far away is hidden by M_Distance instead: it loses its colour, then its light, and a ship that leaves becomes black. The stars stay.
 */
UCLASS()
class AMercatorDust : public AActor
{
	GENERATED_BODY()

public:
	AMercatorDust();
	virtual void Tick(float DeltaSeconds) override;
	virtual void BeginPlay() override;
	/** Key F: 0 as it is at this station, 1 twice as thick, 2 none. */
	int32 Thickness() const { return Step; }
	/** The dust in the light of searchlights: its colour, and how thick it is. Black: none. See FBeam. */
	static inline FLinearColor InBeams = FLinearColor::Black;

	/** The part of the light that the whole cloud takes. */
	UPROPERTY(EditAnywhere, Category = "Dust")
	float Haze = 0.22f;

	/** So far the cloud reaches behind the middle of the picture, in cm. */
	UPROPERTY(EditAnywhere, Category = "Dust")
	float Behind = 35000.0f;

	/** How large a cloud is, in metres. */
	UPROPERTY(EditAnywhere, Category = "Dust")
	float Cloud = 260.0f;

	/** The clouds drift so fast, in m/s. */
	UPROPERTY(EditAnywhere, Category = "Dust")
	FVector Drift = FVector(5.0, 3.0, 0.6);

	/** In metres: where things begin to lose their colour, where they are grey, and where they are black. */
	UPROPERTY(EditAnywhere, Category = "Distance")
	FVector Fade = FVector(1200, 4000, 8000);

private:
	UPROPERTY(VisibleAnywhere, Category = "Dust")
	TObjectPtr<UExponentialHeightFogComponent> Fog;
	UPROPERTY(VisibleAnywhere, Category = "Distance")
	TObjectPtr<class UPostProcessComponent> Picture;
	UPROPERTY()
	TObjectPtr<class UMaterialInstanceDynamic> Distance;
	/** A box around what the camera looks at, with the clouds. */
	UPROPERTY(VisibleAnywhere, Category = "Dust")
	TObjectPtr<class UStaticMeshComponent> Clouds;
	UPROPERTY()
	TObjectPtr<class UMaterialInstanceDynamic> Thicker;
	UPROPERTY()
	TObjectPtr<class UMaterialInstanceDynamic> Shade;
	/** On the far map everything is black, so there is nothing that a light could shine on. See M_Distance. */
	bool bDark = false;
	int32 Step = 0;
	FLinearColor Shown = FLinearColor::Black;
	float ShownBright = -1;
	double Set = 0, SetMuch = 0;
};
