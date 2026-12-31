#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Async/Future.h"
#include "Film.h"
#include "MercatorFilm.generated.h"

class AMercatorBlocks;
class AMercatorYard;

/**
 * Debug tool: with -Film=FOLDER on the command line the game plays the scenes of Data/film.json and sends every picture to ffmpeg, one file for every scene, and quits.
 * Between two pictures always passes the same time, however long the computer needs for them, so the film never stutters.
 * -Scenes=dock+map takes only these, -Rate=30 the pictures in a second, -Ffmpeg= is the program.
 */
UCLASS()
class MERCATORUNREAL_API AMercatorFilm : public AActor
{
	GENERATED_BODY()

public:
	AMercatorFilm();
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Why) override;
	virtual void Tick(float DeltaSeconds) override;

private:
	bool Begin(const FFilmScene& Scene);
	/** Puts camera, texts and pointer where they are at this moment. */
	void Pose(const FFilmScene& Scene, double Time);
	void Picture(int32 Width, int32 Height, const TArray<FColor>& Pixels);
	void Close();
	/** Goes on until a tug has flown for After seconds with a container of this ship, and still flies long enough. */
	bool FindTug(const FFilmScene& Scene);

	FFilm Film;
	FString Folder, Program;
	double Rate = 60;
	int32 Now = -1, Frame = 0, Warm = 0, Tug = INDEX_NONE;
	double Began = 0, SceneBegan = 0;
	bool bWants = false;
	UPROPERTY()
	TObjectPtr<AMercatorYard> Yard;
	UPROPERTY()
	TObjectPtr<AMercatorBlocks> Seen;
	FVector LastTug = FVector::ZeroVector;
	/** ffmpeg, and the pipe to it. Another thread writes, one picture at a time. */
	FProcHandle Encoder;
	void* PipeRead = nullptr;
	void* PipeWrite = nullptr;
	TFuture<bool> Writing;
	FDelegateHandle Captured;
};
