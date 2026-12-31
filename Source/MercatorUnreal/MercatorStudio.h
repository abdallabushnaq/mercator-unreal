#pragma once

#include "CoreMinimal.h"
#include "Factory.h"
#include "MercatorGameMode.h"
#include "MercatorStudio.generated.h"

/** The names of the variants in the level Studio. They are actors with the tags "Variant" and their name. */
UCLASS()
class MERCATORUNREAL_API AMercatorStudioHUD : public AMercatorHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

protected:
	virtual FString Help() const override;
};

/** The level Studio: variants of one component side by side, to choose how it looks. The camera comes closer than in the game. */
UCLASS()
class MERCATORUNREAL_API AMercatorStudioMode : public AMercatorGameMode
{
	GENERATED_BODY()

public:
	AMercatorStudioMode();

protected:
	virtual void BeginPlay() override;
	virtual TArray<FPlayerShot> PlayerShots() const override;
	virtual void Show(const FPlayerShot& Shot, AMercatorPawn& Pawn) override;

private:
	/** Builds the blocks above the names, with the same rules as ships and stations. */
	void Fill();
	/** Some blocks beside each other, to see how they change: the names begin with n_. */
	static FAssembly Sample(const FCatalogue& Catalogue, const FString& Name);
	static void Come(AMercatorPawn& Pawn);
};
