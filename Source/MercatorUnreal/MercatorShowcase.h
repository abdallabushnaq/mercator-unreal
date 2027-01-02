#pragma once

#include "CoreMinimal.h"
#include "Encyclopedia.h"
#include "GameFramework/Actor.h"
#include "MercatorShowcase.generated.h"

class AMercatorBlocks;
class UPointLightComponent;
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;

/**
 * Shows one component alone in a picture of its own, with a person beside it for its size. It stands far above the world, only its own camera sees it,
 * and its lamps hang on this camera: one turns the thing, not oneself. It also works while time stands still.
 */
UCLASS()
class MERCATORUNREAL_API AMercatorShowcase : public AActor
{
	GENERATED_BODY()

public:
	AMercatorShowcase();
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Why) override;
	static AMercatorShowcase* Make(UWorld* World);

	void Show(const FEncyclopedia& Book, int32 Type);
	/** The picture in this size, in pixels. */
	UTextureRenderTarget2D* Picture(const FIntPoint& Size);
	FTurntable Table;

private:
	void Mark(AActor& Who) const;

	UPROPERTY()
	TObjectPtr<USceneCaptureComponent2D> Camera;
	UPROPERTY()
	TArray<TObjectPtr<UPointLightComponent>> Lamps;
	UPROPERTY()
	TObjectPtr<AMercatorBlocks> Thing;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Person;
	UPROPERTY()
	TObjectPtr<UTextureRenderTarget2D> Target;
	FVector Middle = FVector::ZeroVector;
	double Radius = 100;
};
