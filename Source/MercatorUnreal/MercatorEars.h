#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ShipSound.h"
#include "MercatorEars.generated.h"

/** Plays what the crew of the chosen ship hears: FShipSound says what, /Game/Sounds/MS_Ship makes the sound (Tools/build_sounds.py). Key M. */
UCLASS()
class MERCATORUNREAL_API AMercatorEars : public AActor
{
	GENERATED_BODY()

public:
	AMercatorEars();
	virtual void Tick(float DeltaSeconds) override;
	/** Something hit this ship. */
	void Hit(const class AMercatorBlocks* Ship, double Speed);
	bool bOn = true;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY()
	TObjectPtr<class UAudioComponent> Voice;
	UPROPERTY()
	TObjectPtr<class AMercatorYard> Yard;
	FShipSound Sound;
	/** The ship that is heard now, in the traffic. Another one is heard only after this one has become silent. */
	int32 Ship = INDEX_NONE;
	FVector Crew = FVector::ZeroVector;
	double Volume = 0;
	/** Half of the length of this ship, and how fast it turned in the last frame. */
	double HalfShip = 0, Spin = 0;

	/** -Sounds=folder: records some moments of a voyage as WAV files, without a loudspeaker. See Tools/build.sh listen. */
	void Record(double Seconds);
	/** -Noises=folder: every noise alone, one file for each. */
	void RecordNoise(double Seconds);
	void Finish();
	bool bNoises = false;
	FString Folder;
	int32 Scene = INDEX_NONE;
	double Left = 0;
	bool bHit = false;
};
