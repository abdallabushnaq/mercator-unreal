#include "MercatorDust.h"

#include "Components/ExponentialHeightFogComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "MercatorGameMode.h"
#include "MercatorYard.h"

static TAutoConsoleVariable<float> CVarDust(TEXT("mercator.Dust"), 1.0f, TEXT("How thick the dust is, 1 is normal"));
static TAutoConsoleVariable<float> CVarDustLight(TEXT("mercator.DustLight"), 1.0f, TEXT("How bright the sun shines in the dust, 1 is what is right for stone dust"));
static TAutoConsoleVariable<float> CVarDustFar(TEXT("mercator.DustFar"), 0.02f, TEXT("Brightness of the dust behind the layers. It must be the same as in them, or there is an edge"));

AMercatorDust::AMercatorDust()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>("Fog");
	RootComponent = Fog;
	Fog->FogHeightFalloff = 0.0001f;  // no ground: the same everywhere
	Fog->FogMaxOpacity = Most;
	Fog->SetFogInscatteringColor(FLinearColor::Black);
	Fog->bEnableVolumetricFog = true;
	Fog->VolumetricFogScatteringDistribution = 0.1f;
	Fog->VolumetricFogAlbedo = FColor(248, 240, 230);  // grey stone dust
}

void AMercatorDust::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	const AMercatorPawn* Pawn = Player ? Cast<AMercatorPawn>(Player->GetPawn()) : nullptr;
	if (!Pawn)
		return;
	if (Player->WasInputKeyJustPressed(EKeys::F))
	{
		// as it is at this station, twice as thick, none
		Step = (Step + 1) % 3;
		Fog->SetVisibility(Step < 2);
		ShownBright = -1;
	}
	// every asteroid has its own dust; between two stations it changes slowly
	FLinearColor Colour(0, 0, 0);
	double All = 0, Thick = 0;
	for (TActorIterator<AMercatorBlocks> B(GetWorld()); B; ++B)
		if (B->Thick > 0)
		{
			const double Near = 1.0 / FMath::Pow(FVector::Dist2D(B->GetActorTransform().TransformPosition(B->Assembly.Bounds().GetCenter() * AMercatorBlocks::Unit), Pawn->View.Focus) + 3000.0, 4);
			Colour += B->Dust * Near;
			Thick += B->Thick * Near;
			All += Near;
		}
	Colour = All > 0 ? Colour * (1.0 / All) : FLinearColor(1.0f, 0.95f, 0.88f);
	Thick = All > 0 ? Thick / All : 1;
	const float Bright = CVarDustLight.GetValueOnGameThread();
	if (!Colour.Equals(Shown, 0.003f) || FMath::Abs(Bright - ShownBright) > 0.01f)
	{
		Shown = Colour;
		ShownBright = Bright;
		Fog->SetVolumetricFogAlbedo(Colour.ToFColor(false));
		Fog->SetFogInscatteringColor(Colour * (CVarDustFar.GetValueOnGameThread() * Bright));
		for (TActorIterator<ADirectionalLight> Sun(GetWorld()); Sun; ++Sun)
			if (UDirectionalLightComponent* Light = Cast<UDirectionalLightComponent>(Sun->GetLightComponent()))
			{
				Light->SetVolumetricScatteringIntensity(Bright);
				// the light comes through the dust, so it takes a part of its colour
				Light->SetLightColor(FMath::Lerp(FLinearColor(1.0f, 0.97f, 0.93f), Colour, Step < 2 ? 0.45f : 0.0f));
			}
	}
	const double Distance = Pawn->View.Distance, Much = CVarDust.GetValueOnGameThread() * Thick * (Step == 1 ? 2.0 : 1.0);
	if (FMath::Abs(Distance - Set) < Set * 0.01 && FMath::Abs(Much - SetMuch) < 0.005)
		return;
	Set = Distance;
	SetMuch = Much;
	Fog->SetVolumetricFogDistance(Distance * 1.7 + 6000.0);
	Fog->SetVolumetricFogStartDistance(Distance * 0.05);
	// the engine loses half of the light after 1000 / density cm
	Fog->SetFogDensity(Much * 1000.0 / (Sight * 100.0 * FMath::Loge(2.0)));
}
