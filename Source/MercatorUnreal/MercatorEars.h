#pragma once

#include "CoreMinimal.h"
#include "Async/Future.h"
#include "GameFramework/Actor.h"
#include "Radio.h"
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
	/** The title that the crew of the chosen ship hears now, its album and how far it is. Empty when one hears none. */
	FString Song() const;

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
	bool bHears = false;
	/** Half of the length of this ship, and how fast it turned in the last frame. */
	double HalfShip = 0, Spin = 0;

	/** -Sounds=folder: records some moments of a voyage as WAV files, without a loudspeaker. See Tools/build.sh listen. */
	void Record(double Seconds);
	/** -Noises=folder: every noise alone, one file for each. */
	void RecordNoise(double Seconds);
	void Finish();
	/** The music of this ship goes to the loudspeaker. A track is unpacked beside the game, so it begins a moment later. */
	void PlayMusic(double Seconds);
	/** What is said on the radio of this ship. Somebody who chooses the ship in the middle of a sentence hears the rest. */
	void PlayTalk(const struct FVoyage& Ship);
	/** The number of the call that is played. */
	int32 Said = INDEX_NONE;
	FRadio Radio;
	/** Seconds since the game began, as on a watch of the player, and how long the voice has been playing. */
	double Clock = 0, Playing = 0;
	/** What the loudspeaker plays, and what is being unpacked. */
	const FRadio::FTrack* Tuned = nullptr;
	const FRadio::FTrack* Loading = nullptr;
	TFuture<TSharedPtr<const FMusic, ESPMode::ThreadSafe>> Unpacked;
	bool bNoises = false;
	FString Folder;
	int32 Scene = INDEX_NONE;
	double Left = 0;
	bool bHit = false;
};
